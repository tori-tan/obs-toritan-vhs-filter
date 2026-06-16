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

#include "vhs-params.h"

#include <string.h>

/* clang-format off */
const struct vhs_pdesc vhs_params[] = {
	/* key                       type        min    max   step   def   section         label_key */
	/* --- Global --- */
	{"intensity",                VHS_FLOAT,  0.0,   1.0,  0.01,  1.0,  SEC_GLOBAL,     "Intensity"},

	/* --- Resolution (Pass1) --- */
	{"resolution_enable",        VHS_BOOL,   0.0,   1.0,  1.0,   1.0,  SEC_RESOLUTION, "ResolutionEnable"},
	{"resolution_scale_x",       VHS_FLOAT,  0.1,   1.0,  0.01,  0.5,  SEC_RESOLUTION, "ResolutionScaleX"},
	{"blur_strength",            VHS_FLOAT,  0.0,   1.0,  0.01,  0.3,  SEC_RESOLUTION, "BlurStrength"},

	/* --- Chroma bleed (Pass1) --- */
	{"chroma_enable",            VHS_BOOL,   0.0,   1.0,  1.0,   1.0,  SEC_CHROMA,     "ChromaEnable"},
	{"chroma_offset",            VHS_FLOAT,  0.0,   1.0,  0.01,  0.4,  SEC_CHROMA,     "ChromaOffset"},
	{"chroma_blur",              VHS_FLOAT,  0.0,   1.0,  0.01,  0.5,  SEC_CHROMA,     "ChromaBlur"},

	/* --- Jitter (Pass2) --- */
	{"line_jitter_enable",       VHS_BOOL,   0.0,   1.0,  1.0,   1.0,  SEC_JITTER,     "LineJitterEnable"},
	{"line_jitter_strength",     VHS_FLOAT,  0.0,   1.0,  0.01,  0.3,  SEC_JITTER,     "LineJitterStrength"},
	{"line_jitter_speed",        VHS_FLOAT,  0.0,  10.0,  0.1,   2.0,  SEC_JITTER,     "LineJitterSpeed"},
	{"frame_jitter_enable",      VHS_BOOL,   0.0,   1.0,  1.0,   0.0,  SEC_JITTER,     "FrameJitterEnable"},
	{"frame_jitter_strength",    VHS_FLOAT,  0.0,   1.0,  0.01,  0.2,  SEC_JITTER,     "FrameJitterStrength"},
	{"frame_jitter_jump",        VHS_FLOAT,  0.0,   1.0,  0.01,  0.3,  SEC_JITTER,     "FrameJitterJump"},

	/* --- Noise (Pass2) --- */
	{"noise_enable",             VHS_BOOL,   0.0,   1.0,  1.0,   1.0,  SEC_NOISE,      "NoiseEnable"},
	{"noise_amount",             VHS_FLOAT,  0.0,   1.0,  0.01,  0.2,  SEC_NOISE,      "NoiseAmount"},
	{"noise_speed",              VHS_FLOAT,  0.0,  10.0,  0.1,   5.0,  SEC_NOISE,      "NoiseSpeed"},
	{"scanline_enable",          VHS_BOOL,   0.0,   1.0,  1.0,   1.0,  SEC_NOISE,      "ScanlineEnable"},
	{"scanline_strength",        VHS_FLOAT,  0.0,   1.0,  0.01,  0.3,  SEC_NOISE,      "ScanlineStrength"},
	{"scanline_size",            VHS_FLOAT,  0.0,  10.0,  0.1,   2.5,  SEC_NOISE,      "ScanlineSize"},

	/* --- VHS specific (Pass2) --- */
	{"tracking_enable",          VHS_BOOL,   0.0,   1.0,  1.0,   1.0,  SEC_VHS,        "TrackingEnable"},
	{"tracking_noise_strength",  VHS_FLOAT,  0.0,   1.0,  0.01,  0.6,  SEC_VHS,        "TrackingNoiseStrength"},
	{"tracking_height",          VHS_FLOAT,  0.0,   0.5,  0.01,  0.1,  SEC_VHS,        "TrackingHeight"},
	{"glitch_enable",            VHS_BOOL,   0.0,   1.0,  1.0,   1.0,  SEC_VHS,        "GlitchEnable"},
	{"glitch_probability",       VHS_FLOAT,  0.0,   1.0,  0.01,  0.2,  SEC_VHS,        "GlitchProbability"},
	{"glitch_strength",          VHS_FLOAT,  0.0,   1.0,  0.01,  0.5,  SEC_VHS,        "GlitchStrength"},

	/* --- Color (Pass2) --- */
	{"color_enable",             VHS_BOOL,   0.0,   1.0,  1.0,   1.0,  SEC_COLOR,      "ColorEnable"},
	{"brightness",               VHS_FLOAT, -1.0,   1.0,  0.01,  0.0,  SEC_COLOR,      "Brightness"},
	{"contrast",                 VHS_FLOAT,  0.0,   2.0,  0.01,  1.0,  SEC_COLOR,      "Contrast"},
	{"saturation",               VHS_FLOAT,  0.0,   2.0,  0.01,  0.9,  SEC_COLOR,      "Saturation"},

	/* --- Advanced (rarely needed; kept at the bottom of the UI) --- */
	{"seed",                     VHS_FLOAT,  0.0,   1.0,  0.01,  0.0,  SEC_ADVANCED,   "Seed"},
};
/* clang-format on */

const size_t vhs_params_count = sizeof(vhs_params) / sizeof(vhs_params[0]);

const struct vhs_pdesc *vhs_params_find(const char *key)
{
	if (!key)
		return NULL;
	for (size_t i = 0; i < vhs_params_count; i++) {
		if (strcmp(vhs_params[i].key, key) == 0)
			return &vhs_params[i];
	}
	return NULL;
}

void vhs_params_set_defaults(obs_data_t *settings)
{
	for (size_t i = 0; i < vhs_params_count; i++) {
		const struct vhs_pdesc *p = &vhs_params[i];
		if (p->type == VHS_BOOL)
			obs_data_set_default_bool(settings, p->key, p->def_v != 0.0);
		else
			obs_data_set_default_double(settings, p->key, p->def_v);
	}
}
