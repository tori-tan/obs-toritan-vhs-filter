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

/*
 * ParameterManager
 * ----------------
 * Single source of truth for every filter parameter. This table drives:
 *   - default values   (vhs_params_set_defaults)
 *   - shader binding    (vhs-filter.c, video_render)
 *   - preset application (vhs-presets.c)
 *   - the properties UI  (vhs-filter.c, get_properties)
 *
 * To add a new parameter: add one row here, reference it in the shader by the
 * same `key`, and (optionally) add it to a UI section in get_properties.
 */

#pragma once

#include <obs-module.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum vhs_ptype {
	VHS_FLOAT,
	VHS_BOOL,
};

enum vhs_section {
	SEC_GLOBAL,
	SEC_RESOLUTION,
	SEC_CHROMA,
	SEC_JITTER,
	SEC_NOISE,
	SEC_VHS,
	SEC_COLOR,
	SEC_ADVANCED,
};

struct vhs_pdesc {
	const char *key;       /* obs_data key AND shader uniform name */
	enum vhs_ptype type;
	double min_v;
	double max_v;
	double step_v;
	double def_v;          /* for VHS_BOOL: 0.0 / 1.0 */
	enum vhs_section section;
	const char *label_key; /* locale key for the UI label */
};

extern const struct vhs_pdesc vhs_params[];
extern const size_t vhs_params_count;

/* Find a parameter descriptor by key, or NULL if unknown. */
const struct vhs_pdesc *vhs_params_find(const char *key);

/* Apply every default value defined in the table to `settings`. */
void vhs_params_set_defaults(obs_data_t *settings);

#ifdef __cplusplus
}
#endif
