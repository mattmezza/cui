/* SPDX-License-Identifier: MIT */
#ifndef CUI_CHOICE_INTERNAL_H
#define CUI_CHOICE_INTERNAL_H
#include "../base/cui_tabs_reorder_internal.h"

/* An optional retained focus snapshot adds reveal on focus entry/change before
 * painting, independently of selection and with explicit reveal priority. */
bool cui_tabs_retain_focus_reveal(cui_context *, cui_id container, const cui_theme *,
                                  const cui_choice_item *, size_t count, cui_id *selected,
                                  cui_tabs_options, cui_tab_panel_fn, void *, cui_id *last_focus,
                                  bool keyboard_reorder, cui_tab_drop *drop);
/* Measure either requested axis of the built-in trigger without submitting the popup. */
bool cui_choice_measure_trigger(cui_context *, const cui_theme *, cui_str, cui_design_size,
                                cui_text_defaults_v2, float *width, float *height);
bool cui_dropdown_measure_trigger(cui_context *, const cui_theme *, cui_str, cui_design_size,
                                  cui_text_defaults_v2, float *width, float *height);
bool cui_combobox_measure_query_height(cui_context *, const cui_theme *, cui_design_size,
                                       float height, cui_text_defaults_v2, float *out);
/* Fixed trigger bounds for in-flow compound controls. The popup is independent. */
bool cui_select_sized_internal(cui_context *, cui_id trigger, const cui_theme *, cui_str name,
                               cui_str placeholder, const cui_choice_item *, size_t count,
                               cui_id *selected, cui_choice_popup *, cui_choice_popup_options,
                               cui_size trigger_size);
cui_menu_command_result
cui_menu_sized_events_internal(cui_context *, cui_id trigger, const cui_theme *, cui_str name,
                               const cui_choice_item *, size_t count, cui_id *action,
                               cui_choice_popup *, cui_choice_popup_options,
                               cui_menu_command_handler, cui_size trigger_size);
/* A fitted, modeless pair with a list aligned to the entire control. */
cui_dropdown_event_result cui_dropdown_button_sized_events_internal(
    cui_context *, cui_id container, cui_id action, cui_id trigger, const cui_theme *, cui_str,
    cui_str, const cui_menu_entry *, size_t, cui_id *, cui_menu_tree_state *,
    cui_dropdown_button_options, cui_dropdown_event_handlers, float combined_width);
cui_combobox_result cui_combobox_sized_internal(cui_context *, cui_id input, const cui_theme *,
                                                cui_str name, cui_edit *query,
                                                const cui_choice_item *, size_t count,
                                                cui_choice_item *filtered, size_t capacity,
                                                cui_id *selected, cui_choice_popup *,
                                                cui_choice_popup_options, cui_size query_size);
#endif
