/* SPDX-License-Identifier: MIT */
#ifndef CUI_MENU_PAINT_INTERNAL_H
#define CUI_MENU_PAINT_INTERNAL_H
#include "cui/cui_choice.h"

/* Width of a popup containing plain labels, before viewport clamping. */
float cui_choice_menu_label_width_internal(cui_context *, const cui_theme *, cui_menu_tree_options,
                                           const cui_menu_entry *, size_t count);
#endif
