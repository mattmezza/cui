/* SPDX-License-Identifier: MIT */
#ifndef CUI_ROOT_INTERNAL_H
#define CUI_ROOT_INTERNAL_H
#include "cui/cui_root.h"
bool cui_root_dialog_stack_valid(const cui_root *);
bool cui_root_dialog_register(cui_root *, cui_root_surface);
bool cui_root_sheet_entry_valid(cui_root_surface);
bool cui_root_sheet_is_composed(const cui_root_surface *);
void cui_root_composed_sheet_v2_marker(cui_context *, void *);
void cui_root_release_composed_sheet(cui_root *);
#endif
