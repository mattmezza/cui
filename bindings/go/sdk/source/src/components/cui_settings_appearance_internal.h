/* SPDX-License-Identifier: MIT */
#ifndef CUI_SETTINGS_APPEARANCE_INTERNAL_H
#define CUI_SETTINGS_APPEARANCE_INTERNAL_H
#include "cui/cui_components.h"
#include "cui/cui_settings_events.h"

/* Resolve a mounted built-in Switch's palettes during Settings submission. */
typedef bool (*cui_settings_switch_backgrounds_fn_internal)(const cui_setting_item *,
                                                            cui_switch_backgrounds *);

cui_settings_virtual_result cui_settings_virtualized_appearance_internal(
    cui_context *, cui_id, const cui_theme *, const cui_setting_page *, size_t,
    cui_settings_state *, cui_settings_options, cui_settings_virtual *, cui_settings_content,
    cui_settings_handler, cui_settings_switch_backgrounds_fn_internal);
#endif
