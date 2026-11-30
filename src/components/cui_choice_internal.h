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
/* Fixed trigger bounds for in-flow compound controls. The popup is independent. */
bool cui_select_sized_internal(cui_context *, cui_id trigger, const cui_theme *, cui_str name,
                               cui_str placeholder, const cui_choice_item *, size_t count,
                               cui_id *selected, cui_choice_popup *, cui_choice_popup_options,
                               cui_size trigger_size);
cui_combobox_result cui_combobox_sized_internal(cui_context *, cui_id input, const cui_theme *,
                                                cui_str name, cui_edit *query,
                                                const cui_choice_item *, size_t count,
                                                cui_choice_item *filtered, size_t capacity,
                                                cui_id *selected, cui_choice_popup *,
                                                cui_choice_popup_options, cui_size query_size);
#endif
