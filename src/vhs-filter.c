/*
VHS Filter for OBS
Copyright (C) 2026 @toritan <m-torimasu@sunrex.co.jp>

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program. If not, see <https://www.gnu.org/licenses/>
*/

#include "vhs-filter.h"
#include "vhs-params.h"
#include "vhs-presets.h"
#include <plugin-support.h>

#include <graphics/vec2.h>
#include <graphics/vec4.h>

#include <math.h>

struct vhs_filter {
	obs_source_t *context;

	gs_effect_t *effect;
	gs_texrender_t *pre; /* intermediate target for Pass1 output */

	/* cached shader parameter handles */
	gs_eparam_t *p_uv_size;
	gs_eparam_t *p_elapsed;
	gs_eparam_t **p_handles; /* parallel to vhs_params[] */

	float *vals;    /* current values, parallel to vhs_params[] (bool -> 0/1) */
	float elapsed;  /* seconds since filter creation */
};

/* ------------------------------------------------------------------ */
/* Section metadata for the UI (ordered to match the desired layout)   */
/* ------------------------------------------------------------------ */
struct sec_info {
	enum vhs_section section;
	const char *group_key;
	const char *label_key;
};

static const struct sec_info sections[] = {
	{SEC_GLOBAL, "grp_global", "SectionGlobal"},
	{SEC_RESOLUTION, "grp_resolution", "SectionResolution"},
	{SEC_CHROMA, "grp_chroma", "SectionChroma"},
	{SEC_JITTER, "grp_jitter", "SectionJitter"},
	{SEC_NOISE, "grp_noise", "SectionNoise"},
	{SEC_VHS, "grp_vhs", "SectionVHS"},
	{SEC_COLOR, "grp_color", "SectionColor"},
	{SEC_ADVANCED, "grp_advanced", "SectionAdvanced"},
};
static const size_t sections_count = sizeof(sections) / sizeof(sections[0]);

/* ------------------------------------------------------------------ */
/* Properties UI                                                       */
/* ------------------------------------------------------------------ */

/* Show/hide the Custom-only UI: every parameter section plus the Random Set
 * button. These appear only when the "Custom" preset is selected; a named
 * preset hides them so the panel is just the preset dropdown.
 *
 * We toggle visibility rather than the enabled state because OBS's float-slider
 * widget leaves the slider track draggable even when disabled (only the spinbox
 * greys out); hiding is the only reliable lock. */
static void set_custom_ui_visible(obs_properties_t *props, bool visible)
{
	obs_property_t *rnd = obs_properties_get(props, "random_set");
	if (rnd)
		obs_property_set_visible(rnd, visible);
	obs_property_t *rst = obs_properties_get(props, "reset");
	if (rst)
		obs_property_set_visible(rst, visible);

	for (size_t s = 0; s < sections_count; s++) {
		obs_property_t *g = obs_properties_get(props, sections[s].group_key);
		if (g)
			obs_property_set_visible(g, visible);
	}
}

/*
 * Preset combo changed.
 *   - A named preset: apply its values and HIDE the parameter sections.
 *   - "Custom":       do NOT touch values (inherit whatever the previous preset
 *                     left) and SHOW the sections for editing.
 * Returns true to refresh the UI (this is a deliberate combo change, not a
 * mid-drag edit, so the rebuild is harmless and updates values + visibility).
 */
static bool preset_modified(obs_properties_t *props, obs_property_t *prop, obs_data_t *settings)
{
	UNUSED_PARAMETER(prop);
	const char *name = obs_data_get_string(settings, "preset");
	bool is_custom = (name && strcmp(name, VHS_PRESET_CUSTOM) == 0);

	if (!is_custom && name && *name)
		vhs_presets_apply(name, settings);

	set_custom_ui_visible(props, is_custom);
	return true;
}

static void add_param_prop(obs_properties_t *p, const struct vhs_pdesc *d)
{
	const char *label = obs_module_text(d->label_key);
	obs_property_t *pr;
	if (d->type == VHS_BOOL)
		pr = obs_properties_add_bool(p, d->key, label);
	else
		pr = obs_properties_add_float_slider(p, d->key, label, d->min_v, d->max_v, d->step_v);

	/* The noise seed is non-obvious; attach a hover explanation. */
	if (strcmp(d->key, "seed") == 0)
		obs_property_set_long_description(pr, obs_module_text("SeedDesc"));
}

/* Params whose "no effect" (reset) value is 1.0 rather than 0.0. */
static bool is_unity_neutral(const char *key)
{
	return strcmp(key, "intensity") == 0 || strcmp(key, "resolution_scale_x") == 0 ||
	       strcmp(key, "contrast") == 0 || strcmp(key, "saturation") == 0;
}

/* The neutral / reset value a parameter takes when the filter is a passthrough. */
static double neutral_value(const struct vhs_pdesc *d)
{
	if (d->type == VHS_BOOL)
		return 0.0;
	return is_unity_neutral(d->key) ? 1.0 : 0.0;
}

/* Sections affected by the "Random Set" button: the VHS damage effects, but
 * NOT Global (intensity), Color, or Advanced (seed). */
static bool is_randomizable_section(enum vhs_section sec)
{
	return sec == SEC_RESOLUTION || sec == SEC_CHROMA || sec == SEC_JITTER || sec == SEC_NOISE ||
	       sec == SEC_VHS;
}

/*
 * Draw a random value across the FULL [min,max] range, but weighted toward the
 * parameter's neutral value (its reset value) using a triangular distribution
 * whose mode sits at that neutral. Values near neutral are common; the extremes
 * are rare but possible. (The triangular inverse-CDF is the sqrt of a quadratic,
 * matching the "quadratic weighting" idea.)
 */
static double random_toward_neutral(const struct vhs_pdesc *d)
{
	double range = d->max_v - d->min_v;
	if (range <= 0.0)
		return d->min_v;

	double mode = (neutral_value(d) - d->min_v) / range; /* mode position in [0,1] */
	if (mode < 0.0)
		mode = 0.0;
	else if (mode > 1.0)
		mode = 1.0;

	double u = (double)rand() / (double)RAND_MAX;
	double t;
	if (u < mode)
		t = sqrt(u * mode);
	else
		t = 1.0 - sqrt((1.0 - u) * (1.0 - mode));

	return d->min_v + t * range;
}

/*
 * "Random Set": give people who don't want to hand-tune a quick, usable look.
 * Randomises the damage-effect sliders across their full range but biased toward
 * the neutral values (so results lean subtle, with occasional bold rolls), and
 * resets the global intensity and color grade to neutral. Leaves only the noise
 * seed alone.
 */
static bool random_set_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(property);
	struct vhs_filter *f = data;
	if (!f)
		return false;

	obs_data_t *s = obs_source_get_settings(f->context);

	for (size_t i = 0; i < vhs_params_count; i++) {
		const struct vhs_pdesc *d = &vhs_params[i];

		if (is_randomizable_section(d->section)) {
			if (d->type == VHS_BOOL)
				obs_data_set_bool(s, d->key, true); /* enable so random values are visible */
			else
				obs_data_set_double(s, d->key, random_toward_neutral(d));
		} else if (d->section == SEC_GLOBAL || d->section == SEC_COLOR) {
			/* reset intensity and the color grade to neutral */
			if (d->type == VHS_BOOL)
				obs_data_set_bool(s, d->key, true);
			else
				obs_data_set_double(s, d->key, neutral_value(d));
		}
		/* Advanced (seed) is left untouched. */
	}

	obs_data_set_string(s, "preset", VHS_PRESET_CUSTOM);
	obs_source_update(f->context, s);
	obs_data_release(s);

	set_custom_ui_visible(props, true); /* now Custom -> reveal the sliders */
	return true;
}

/*
 * "Reset": return every parameter to a neutral state so the filter is an
 * effective passthrough (strengths zeroed, gain/scale at unity). Every effect's
 * enable is turned ON so the user can tweak a slider and see it immediately
 * without also toggling its checkbox.
 */
static bool reset_clicked(obs_properties_t *props, obs_property_t *property, void *data)
{
	UNUSED_PARAMETER(property);
	struct vhs_filter *f = data;
	if (!f)
		return false;

	obs_data_t *s = obs_source_get_settings(f->context);

	for (size_t i = 0; i < vhs_params_count; i++) {
		const struct vhs_pdesc *d = &vhs_params[i];
		if (d->type == VHS_BOOL)
			obs_data_set_bool(s, d->key, true);
		else
			obs_data_set_double(s, d->key, neutral_value(d));
	}

	obs_data_set_string(s, "preset", VHS_PRESET_CUSTOM);
	obs_source_update(f->context, s);
	obs_data_release(s);

	set_custom_ui_visible(props, true);
	return true;
}

static obs_properties_t *vhs_get_properties(void *data)
{
	struct vhs_filter *f = data;
	obs_properties_t *props = obs_properties_create();

	obs_property_t *preset = obs_properties_add_list(props, "preset", obs_module_text("Preset"),
							 OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_STRING);
	vhs_presets_fill_list(preset);
	obs_property_set_modified_callback(preset, preset_modified);

	obs_properties_add_button(props, "random_set", obs_module_text("RandomSet"), random_set_clicked);
	obs_properties_add_button(props, "reset", obs_module_text("Reset"), reset_clicked);

	for (size_t s = 0; s < sections_count; s++) {
		obs_properties_t *child = obs_properties_create();
		for (size_t i = 0; i < vhs_params_count; i++) {
			if (vhs_params[i].section == sections[s].section)
				add_param_prop(child, &vhs_params[i]);
		}
		obs_properties_add_group(props, sections[s].group_key, obs_module_text(sections[s].label_key),
					 OBS_GROUP_NORMAL, child);
	}

	/* Initial visibility: sections shown only when "Custom" is selected. */
	bool is_custom = true;
	if (f) {
		obs_data_t *s = obs_source_get_settings(f->context);
		const char *cur = obs_data_get_string(s, "preset");
		is_custom = (cur && strcmp(cur, VHS_PRESET_CUSTOM) == 0);
		obs_data_release(s);
	}
	set_custom_ui_visible(props, is_custom);

	return props;
}

/* Preset selected by default on a freshly added filter. */
#define VHS_DEFAULT_PRESET "ntsc_mid"

static void vhs_get_defaults(obs_data_t *settings)
{
	/* Baseline from the parameter table (covers params no preset sets, e.g. seed),
	   then overlay the default preset so the combo and the look agree on first use. */
	vhs_params_set_defaults(settings);
	vhs_presets_set_defaults(VHS_DEFAULT_PRESET, settings);
	obs_data_set_default_string(settings, "preset", VHS_DEFAULT_PRESET);
}

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

static const char *vhs_get_name(void *unused)
{
	UNUSED_PARAMETER(unused);
	return obs_module_text("VHSFilterName");
}

static void vhs_update(void *data, obs_data_t *settings)
{
	struct vhs_filter *f = data;
	for (size_t i = 0; i < vhs_params_count; i++) {
		const struct vhs_pdesc *d = &vhs_params[i];
		if (d->type == VHS_BOOL)
			f->vals[i] = obs_data_get_bool(settings, d->key) ? 1.0f : 0.0f;
		else
			f->vals[i] = (float)obs_data_get_double(settings, d->key);
	}
}

static void vhs_load_effect(struct vhs_filter *f)
{
	char *path = obs_module_file("effects/vhs.effect");
	char *errors = NULL;

	obs_enter_graphics();
	f->effect = path ? gs_effect_create_from_file(path, &errors) : NULL;
	if (f->effect) {
		f->p_uv_size = gs_effect_get_param_by_name(f->effect, "uv_size");
		f->p_elapsed = gs_effect_get_param_by_name(f->effect, "elapsed");
		for (size_t i = 0; i < vhs_params_count; i++)
			f->p_handles[i] = gs_effect_get_param_by_name(f->effect, vhs_params[i].key);
	}
	f->pre = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	obs_leave_graphics();

	if (!f->effect)
		obs_log(LOG_ERROR, "[vhs] failed to load effect '%s': %s", path ? path : "(null)",
			errors ? errors : "(unknown)");

	bfree(errors);
	bfree(path);
}

static void *vhs_create(obs_data_t *settings, obs_source_t *context)
{
	struct vhs_filter *f = bzalloc(sizeof(struct vhs_filter));
	f->context = context;
	f->vals = bzalloc(sizeof(float) * vhs_params_count);
	f->p_handles = bzalloc(sizeof(gs_eparam_t *) * vhs_params_count);

	vhs_load_effect(f);
	vhs_update(f, settings);
	return f;
}

static void vhs_destroy(void *data)
{
	struct vhs_filter *f = data;
	obs_enter_graphics();
	if (f->effect)
		gs_effect_destroy(f->effect);
	if (f->pre)
		gs_texrender_destroy(f->pre);
	obs_leave_graphics();

	bfree(f->p_handles);
	bfree(f->vals);
	bfree(f);
}

static void vhs_tick(void *data, float seconds)
{
	struct vhs_filter *f = data;
	f->elapsed += seconds;
	/* Wrap to keep float precision usable in the shader over long sessions. */
	if (f->elapsed > 100000.0f)
		f->elapsed -= 100000.0f;
}

/* ------------------------------------------------------------------ */
/* Render pipeline (2 passes)                                          */
/* ------------------------------------------------------------------ */

static void vhs_set_params(struct vhs_filter *f, uint32_t cx, uint32_t cy)
{
	if (f->p_uv_size) {
		struct vec2 uv;
		vec2_set(&uv, (float)cx, (float)cy);
		gs_effect_set_vec2(f->p_uv_size, &uv);
	}
	if (f->p_elapsed)
		gs_effect_set_float(f->p_elapsed, f->elapsed);

	for (size_t i = 0; i < vhs_params_count; i++) {
		if (f->p_handles[i])
			gs_effect_set_float(f->p_handles[i], f->vals[i]);
	}
}

static void vhs_video_render(void *data, gs_effect_t *unused)
{
	UNUSED_PARAMETER(unused);
	struct vhs_filter *f = data;

	obs_source_t *target = obs_filter_get_target(f->context);
	obs_source_t *parent = obs_filter_get_parent(f->context);
	if (!f->effect || !f->pre || !target || !parent) {
		obs_source_skip_video_filter(f->context);
		return;
	}

	uint32_t cx = obs_source_get_base_width(target);
	uint32_t cy = obs_source_get_base_height(target);
	if (!cx || !cy) {
		obs_source_skip_video_filter(f->context);
		return;
	}

	/* ---- Pass 1: PreProcess -> intermediate texture ---- */
	gs_texrender_reset(f->pre);
	if (!gs_texrender_begin(f->pre, cx, cy)) {
		obs_source_skip_video_filter(f->context);
		return;
	}

	struct vec4 clear;
	vec4_zero(&clear);
	gs_clear(GS_CLEAR_COLOR, &clear, 0.0f, 0);
	gs_ortho(0.0f, (float)cx, 0.0f, (float)cy, -100.0f, 100.0f);

	if (obs_source_process_filter_begin(f->context, GS_RGBA, OBS_NO_DIRECT_RENDERING)) {
		vhs_set_params(f, cx, cy);
		obs_source_process_filter_tech_end(f->context, f->effect, cx, cy, "PreProcess");
	} else {
		gs_texrender_end(f->pre);
		obs_source_skip_video_filter(f->context);
		return;
	}
	gs_texrender_end(f->pre);

	/* ---- Pass 2: MainProcess -> actual output ---- */
	gs_texture_t *pre_tex = gs_texrender_get_texture(f->pre);
	if (!pre_tex) {
		obs_source_skip_video_filter(f->context);
		return;
	}

	gs_eparam_t *image = gs_effect_get_param_by_name(f->effect, "image");
	gs_effect_set_texture(image, pre_tex);
	vhs_set_params(f, cx, cy);

	gs_blend_state_push();
	gs_reset_blend_state();
	gs_enable_blending(false);

	while (gs_effect_loop(f->effect, "MainProcess"))
		gs_draw_sprite(pre_tex, 0, cx, cy);

	gs_blend_state_pop();
}

/* ------------------------------------------------------------------ */

void vhs_filter_register(void)
{
	struct obs_source_info info = {0};
	info.id = "toritan_vhs_filter";
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_VIDEO;
	info.get_name = vhs_get_name;
	info.create = vhs_create;
	info.destroy = vhs_destroy;
	info.update = vhs_update;
	info.video_render = vhs_video_render;
	info.video_tick = vhs_tick;
	info.get_properties = vhs_get_properties;
	info.get_defaults = vhs_get_defaults;

	obs_register_source(&info);
}
