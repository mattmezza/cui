/* SPDX-License-Identifier: MIT */
#ifndef CUI_EDIT_KEY_INTERNAL_H
#define CUI_EDIT_KEY_INTERNAL_H
#include "cui/cui.h"

static inline bool cui_edit_meta_only(unsigned modifiers) {
    return modifiers == CUI_MOD_META || modifiers == (CUI_MOD_META | CUI_MOD_SHIFT);
}

static inline bool cui_edit_meta_line_edge(cui_event event) {
    return event.type == CUI_EVENT_KEY_DOWN && cui_edit_meta_only(event.modifiers) &&
           (event.key == CUI_KEY_LEFT || event.key == CUI_KEY_RIGHT);
}
#endif
