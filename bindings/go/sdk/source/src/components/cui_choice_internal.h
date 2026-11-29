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
#endif
