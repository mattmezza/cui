/* SPDX-License-Identifier: MIT */
#ifndef CUI_EDIT_KEY_INTERNAL_H
#define CUI_EDIT_KEY_INTERNAL_H
#include "cui/cui_edit.h"
#include "cui/cui_platform.h"
#include <string.h>

typedef struct {
    size_t start, end;
    cui_str text;
    bool matches;
} cui_edit_host_replacement;

cui_edit_result cui_edit_decode_host_replacement(cui_edit *, cui_event,
                                                 cui_edit_host_replacement *);
/* An accepted cut or paste becomes a range edit. Free any returned paste storage
 * after processing it. */
cui_edit_result cui_edit_prepare_accessibility_clipboard(cui_edit *, const cui_platform *,
                                                         cui_event *, char **storage);

static inline bool cui_edit_apply_host_selection(cui_edit *edit, cui_event request) {
    cui_edit_content content = cui_edit_get_content(edit);
    size_t count = 0;
    (void)cui_edit_get_selections(edit, &count);
    if (content.token_count || count > 1 || content.text.length != request.text_length ||
        (content.text.length && memcmp(content.text.data, request.text_data, request.text_length)))
        return false;
    const cui_edit_state before = cui_edit_get_state(edit);
    if (before.anchor == request.composition_anchor && before.cursor == request.composition_cursor)
        return false;
    return cui_edit_select(edit, request.composition_anchor, request.composition_cursor) ==
           CUI_EDIT_OK;
}

static inline bool cui_edit_meta_only(unsigned modifiers) {
    return modifiers == CUI_MOD_META || modifiers == (CUI_MOD_META | CUI_MOD_SHIFT);
}

static inline bool cui_edit_clipboard_key(cui_event event) {
    return event.type == CUI_EVENT_KEY_DOWN && (event.modifiers & (CUI_MOD_CTRL | CUI_MOD_META)) &&
           (event.key == CUI_KEY_C || event.key == CUI_KEY_X || event.key == CUI_KEY_V);
}

static inline bool cui_edit_meta_line_edge(cui_event event) {
    return event.type == CUI_EVENT_KEY_DOWN && cui_edit_meta_only(event.modifiers) &&
           (event.key == CUI_KEY_LEFT || event.key == CUI_KEY_RIGHT);
}
#endif
