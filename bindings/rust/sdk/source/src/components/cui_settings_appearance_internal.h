/* SPDX-License-Identifier: MIT */
#ifndef CUI_SETTINGS_APPEARANCE_INTERNAL_H
#define CUI_SETTINGS_APPEARANCE_INTERNAL_H
#include "cui/cui_components.h"
#include "cui/cui_settings_events.h"

/* Resolve a mounted built-in control's palette during Settings submission.
 * The result member is selected by the item's existing kind. */
typedef union {
    cui_switch_backgrounds toggle_switch;
    cui_state_backgrounds checkbox;
} cui_settings_backgrounds_internal;
typedef bool (*cui_settings_backgrounds_fn_internal)(const cui_setting_item *,
                                                     cui_settings_backgrounds_internal *);

typedef struct cui_settings_description_pane_internal {
    cui_rect viewport;
    float scroll_delta;
    bool moved;
} cui_settings_description_pane_internal;

/* Bridge-only placement information after the Settings pane reduces input. */
typedef bool (*cui_settings_description_fn_internal)(cui_context *, cui_id, const cui_theme *,
                                                     const cui_settings_description_context *,
                                                     const cui_settings_description_pane_internal *,
                                                     void *);

/* End viewport gestures while keeping page selection and measured scroll positions. */
void cui_settings_omit_viewport_internal(cui_settings_state *, cui_settings_virtual *);

cui_settings_virtual_result cui_settings_virtualized_appearance_internal(
    cui_context *, cui_id, const cui_theme *, const cui_setting_page *, size_t,
    cui_settings_state *, cui_settings_options, cui_settings_virtual *, cui_settings_content,
    cui_settings_handler, cui_settings_backgrounds_fn_internal,
    cui_settings_description_fn_internal, float height_limit);
#endif
