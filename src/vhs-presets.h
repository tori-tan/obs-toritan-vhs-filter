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
 * PresetManager
 * -------------
 * Owns the list of available presets (built-in + user JSON files under
 * data/presets/) and applies a preset's values into an obs_data settings
 * object. "Custom" is a sentinel meaning "the user has edited values".
 */

#pragma once

#include <obs-module.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Stored value of the preset combo when the user has customised parameters. */
#define VHS_PRESET_CUSTOM "__custom__"

/* Load user presets from data/presets/*.json. Safe to call more than once. */
void vhs_presets_init(void);
void vhs_presets_free(void);

/* Populate an obs_property_list (the preset dropdown) with all presets. */
void vhs_presets_fill_list(obs_property_t *list);

/*
 * Apply the named preset's parameters into `settings`.
 * Returns true if the preset was found and applied.
 * VHS_PRESET_CUSTOM is a no-op that returns true.
 */
bool vhs_presets_apply(const char *name, obs_data_t *settings);

/*
 * Set the named preset's parameters as the *defaults* on `settings`
 * (uses obs_data_set_default_*). Used to make a preset the initial state.
 */
void vhs_presets_set_defaults(const char *name, obs_data_t *settings);

#ifdef __cplusplus
}
#endif
