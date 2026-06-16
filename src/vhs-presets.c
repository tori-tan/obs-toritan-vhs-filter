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

#include "vhs-presets.h"
#include "vhs-params.h"
#include <plugin-support.h>

#include <util/platform.h>
#include <util/darray.h>
#include <util/dstr.h>
#include <util/bmem.h>

#include <string.h>

struct preset_kv {
	const char *key;
	double val;
};

struct preset {
	char *name;                  /* stored id (ASCII); also display name for user presets */
	const char *label_key;       /* locale key for the display label, or NULL to use `name` */
	struct preset_kv *kv;        /* owned for user presets, static for built-ins */
	size_t kv_count;
	bool dynamic;                /* true => name/kv must be freed */
};

/* clang-format off */
/* Built-in presets. See docs/SPECIFICATION.md section 8. */

/* NTSC/VHS look at three intensities (Weak / Medium / Strong). No glitch on
   Weak; light glitch grows with strength. */
/* Strong = user-tuned reference. Medium/Weak scale the degradation down from it
   (resolution_scale_x rises toward 1.0 as the look gets cleaner). */
static const struct preset_kv KV_NTSC_WEAK[] = {
	{"intensity", 1.0},
	{"resolution_enable", 1.0}, {"resolution_scale_x", 0.7}, {"blur_strength", 0.2},
	{"chroma_enable", 1.0},     {"chroma_offset", 0.25},     {"chroma_blur", 0.3},
	{"line_jitter_enable", 1.0},{"line_jitter_strength", 0.02}, {"line_jitter_speed", 2.5},
	{"frame_jitter_enable", 0.0}, {"frame_jitter_strength", 0.0}, {"frame_jitter_jump", 0.0},
	{"noise_enable", 1.0},      {"noise_amount", 0.08},      {"noise_speed", 0.1},
	{"scanline_enable", 1.0},   {"scanline_strength", 0.3}, {"scanline_size", 2.0},
	{"tracking_enable", 1.0},   {"tracking_noise_strength", 0.1}, {"tracking_height", 0.04},
	{"glitch_enable", 0.0},     {"glitch_probability", 0.0}, {"glitch_strength", 0.0},
	{"color_enable", 1.0},      {"brightness", 0.06}, {"contrast", 1.15}, {"saturation", 0.93},
};
static const struct preset_kv KV_NTSC_MID[] = {
	{"intensity", 1.0},
	{"resolution_enable", 1.0}, {"resolution_scale_x", 0.45}, {"blur_strength", 0.35},
	{"chroma_enable", 1.0},     {"chroma_offset", 0.45},      {"chroma_blur", 0.5},
	{"line_jitter_enable", 1.0},{"line_jitter_strength", 0.04}, {"line_jitter_speed", 3.0},
	{"frame_jitter_enable", 1.0}, {"frame_jitter_strength", 0.06}, {"frame_jitter_jump", 0.3},
	{"noise_enable", 1.0},      {"noise_amount", 0.18},      {"noise_speed", 0.1},
	{"scanline_enable", 1.0},   {"scanline_strength", 0.55}, {"scanline_size", 2.5},
	{"tracking_enable", 1.0},   {"tracking_noise_strength", 0.18}, {"tracking_height", 0.05},
	{"glitch_enable", 1.0},     {"glitch_probability", 0.1}, {"glitch_strength", 0.02},
	{"color_enable", 1.0},      {"brightness", 0.12}, {"contrast", 1.35}, {"saturation", 0.87},
};
static const struct preset_kv KV_NTSC_STRONG[] = {
	{"intensity", 1.0},
	{"resolution_enable", 1.0}, {"resolution_scale_x", 0.2}, {"blur_strength", 0.5},
	{"chroma_enable", 1.0},     {"chroma_offset", 0.65},     {"chroma_blur", 0.65},
	{"line_jitter_enable", 1.0},{"line_jitter_strength", 0.06}, {"line_jitter_speed", 3.5},
	{"frame_jitter_enable", 1.0}, {"frame_jitter_strength", 0.1}, {"frame_jitter_jump", 0.5},
	{"noise_enable", 1.0},      {"noise_amount", 0.3},       {"noise_speed", 0.1},
	{"scanline_enable", 1.0},   {"scanline_strength", 1.0}, {"scanline_size", 3.0},
	{"tracking_enable", 1.0},   {"tracking_noise_strength", 0.25}, {"tracking_height", 0.05},
	{"glitch_enable", 1.0},     {"glitch_probability", 0.2}, {"glitch_strength", 0.02},
	{"color_enable", 1.0},      {"brightness", 0.2}, {"contrast", 1.6}, {"saturation", 0.8},
};
/* Horror: NTSC Medium as the base, with the glitch boosted (occasional,
   unsettling) and a slightly darker / more desaturated "haunted tape" grade. */
static const struct preset_kv KV_HORROR[] = {
	{"intensity", 1.0},
	{"resolution_enable", 1.0}, {"resolution_scale_x", 0.45}, {"blur_strength", 0.35},
	{"chroma_enable", 1.0},     {"chroma_offset", 0.45},      {"chroma_blur", 0.5},
	{"line_jitter_enable", 1.0},{"line_jitter_strength", 0.04}, {"line_jitter_speed", 3.0},
	{"frame_jitter_enable", 1.0}, {"frame_jitter_strength", 0.06}, {"frame_jitter_jump", 0.4},
	{"noise_enable", 1.0},      {"noise_amount", 0.18},      {"noise_speed", 0.1},
	{"scanline_enable", 1.0},   {"scanline_strength", 0.55}, {"scanline_size", 2.5},
	{"tracking_enable", 1.0},   {"tracking_noise_strength", 0.18}, {"tracking_height", 0.05},
	{"glitch_enable", 1.0},     {"glitch_probability", 0.18}, {"glitch_strength", 0.45},
	{"color_enable", 1.0},      {"brightness", 0.05}, {"contrast", 1.4}, {"saturation", 0.7},
};
/* clang-format on */

#define BUILTIN(id, label, kvs)                                       \
	{                                                             \
		.name = (char *)(id), .label_key = (label),           \
		.kv = (struct preset_kv *)(kvs),                      \
		.kv_count = sizeof(kvs) / sizeof((kvs)[0]), .dynamic = false \
	}

static const struct preset builtin_presets[] = {
	BUILTIN("ntsc_weak", "PresetNtscWeak", KV_NTSC_WEAK),
	BUILTIN("ntsc_mid", "PresetNtscMid", KV_NTSC_MID),
	BUILTIN("ntsc_strong", "PresetNtscStrong", KV_NTSC_STRONG),
	BUILTIN("horror", "PresetHorror", KV_HORROR),
};
static const size_t builtin_count = sizeof(builtin_presets) / sizeof(builtin_presets[0]);

/* User presets loaded from disk. */
static DARRAY(struct preset) user_presets = {0};
static bool initialized = false;

static void load_user_preset_file(const char *path)
{
	obs_data_t *root = obs_data_create_from_json_file(path);
	if (!root) {
		obs_log(LOG_WARNING, "[vhs] failed to parse preset: %s", path);
		return;
	}

	const char *name = obs_data_get_string(root, "name");
	obs_data_t *params = obs_data_get_obj(root, "parameters");
	if (!name || !*name || !params) {
		obs_log(LOG_WARNING, "[vhs] preset missing name/parameters: %s", path);
		obs_data_release(params);
		obs_data_release(root);
		return;
	}

	struct preset p = {0};
	p.name = bstrdup(name);
	p.dynamic = true;

	DARRAY(struct preset_kv) kv;
	da_init(kv);

	for (obs_data_item_t *item = obs_data_first(params); item; obs_data_item_next(&item)) {
		const char *key = obs_data_item_get_name(item);
		const struct vhs_pdesc *desc = vhs_params_find(key);
		if (!desc) {
			obs_log(LOG_WARNING, "[vhs] preset '%s' has unknown param '%s' (ignored)", name, key);
			continue;
		}
		struct preset_kv entry = {.key = desc->key, .val = obs_data_item_get_double(item)};
		da_push_back(kv, &entry);
	}

	p.kv = kv.array;
	p.kv_count = kv.num;
	da_push_back(user_presets, &p);

	obs_log(LOG_INFO, "[vhs] loaded user preset '%s' (%zu params)", name, p.kv_count);

	obs_data_release(params);
	obs_data_release(root);
}

void vhs_presets_init(void)
{
	if (initialized)
		return;
	initialized = true;

	char *dir = obs_module_file("presets");
	if (!dir)
		return;

	struct dstr pattern = {0};
	dstr_printf(&pattern, "%s/*.json", dir);

	os_glob_t *glob = NULL;
	if (os_glob(pattern.array, 0, &glob) == 0) {
		for (size_t i = 0; i < glob->gl_pathc; i++) {
			if (!glob->gl_pathv[i].directory)
				load_user_preset_file(glob->gl_pathv[i].path);
		}
		os_globfree(glob);
	}

	dstr_free(&pattern);
	bfree(dir);
}

void vhs_presets_free(void)
{
	for (size_t i = 0; i < user_presets.num; i++) {
		struct preset *p = &user_presets.array[i];
		bfree(p->name);
		bfree(p->kv);
	}
	da_free(user_presets);
	initialized = false;
}

void vhs_presets_fill_list(obs_property_t *list)
{
	obs_property_list_add_string(list, obs_module_text("PresetCustom"), VHS_PRESET_CUSTOM);
	for (size_t i = 0; i < builtin_count; i++) {
		const struct preset *p = &builtin_presets[i];
		const char *disp = p->label_key ? obs_module_text(p->label_key) : p->name;
		obs_property_list_add_string(list, disp, p->name);
	}
	for (size_t i = 0; i < user_presets.num; i++)
		obs_property_list_add_string(list, user_presets.array[i].name, user_presets.array[i].name);
}

/* Find a preset's key/value array by stored id, or NULL. */
static const struct preset_kv *find_kv(const char *name, size_t *count)
{
	for (size_t i = 0; i < builtin_count; i++) {
		if (strcmp(name, builtin_presets[i].name) == 0) {
			*count = builtin_presets[i].kv_count;
			return builtin_presets[i].kv;
		}
	}
	for (size_t i = 0; i < user_presets.num; i++) {
		if (strcmp(name, user_presets.array[i].name) == 0) {
			*count = user_presets.array[i].kv_count;
			return user_presets.array[i].kv;
		}
	}
	return NULL;
}

bool vhs_presets_apply(const char *name, obs_data_t *settings)
{
	if (!name || !*name)
		return false;
	if (strcmp(name, VHS_PRESET_CUSTOM) == 0)
		return true;

	size_t count = 0;
	const struct preset_kv *kv = find_kv(name, &count);
	if (!kv)
		return false;

	for (size_t i = 0; i < count; i++) {
		const struct vhs_pdesc *desc = vhs_params_find(kv[i].key);
		if (!desc)
			continue;
		if (desc->type == VHS_BOOL)
			obs_data_set_bool(settings, desc->key, kv[i].val != 0.0);
		else
			obs_data_set_double(settings, desc->key, kv[i].val);
	}
	return true;
}

void vhs_presets_set_defaults(const char *name, obs_data_t *settings)
{
	if (!name || !*name)
		return;

	size_t count = 0;
	const struct preset_kv *kv = find_kv(name, &count);
	if (!kv)
		return;

	for (size_t i = 0; i < count; i++) {
		const struct vhs_pdesc *desc = vhs_params_find(kv[i].key);
		if (!desc)
			continue;
		if (desc->type == VHS_BOOL)
			obs_data_set_default_bool(settings, desc->key, kv[i].val != 0.0);
		else
			obs_data_set_default_double(settings, desc->key, kv[i].val);
	}
}
