/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXT_INPUT_INTERNAL_H
#define CUI_TEXT_INPUT_INTERNAL_H
#include "cui/cui_platform.h"

/* The default is immutable during frame submission. */
const cui_platform *cui_core_edit_clipboard(const cui_context *);
enum { CUI_ACCESSIBILITY_CLIPBOARD_MAX_BYTES = 4096 };
static inline bool cui_core_text_clipboard_event(cui_event_type type) {
    return type >= CUI_EVENT_TEXT_COPY && type <= CUI_EVENT_TEXT_PASTE;
}

typedef struct {
    cui_text_line_source source;
    size_t start, next; /* Committed-value offsets for this visual row. */
    cui_rect band;
    const cui_text_geometry *geometry;
    float font_size;
    cui_text_style style;
    size_t anchor; /* Core's box index for geometry resolved after submission. */
} cui_core_text_input_row;

/* Built-in public editors also publish their focused read-only presentation.
 * The public editable-value and IME APIs still require an editable owner. */
bool cui_core_publish_focused_text(cui_context *, cui_id owner, cui_text_input_value_v1);
/* Publish a query that accepts caret/selection requests, or withdraw it with
 * NULL. The control owns whole-value replacement and suggestion ordering. */
bool cui_core_publish_query_text(cui_context *, cui_id owner, const cui_text_input_value_v1 *);
bool cui_core_focused_text_can_replace(const cui_context *);
bool cui_core_get_focused_text(const cui_context *, cui_text_input_value_v1 *);
bool cui_core_focused_text_line_starts(const cui_context *, const size_t **starts, size_t *count);

/* Immediate paint uses the open box for the row origin. Prepaint passes a
 * resolved band. Paragraph bytes are checked against the committed value.
 * An optional geometry session is context-owned through the end of the frame. */
void cui_core_track_text_input_row(cui_context *, cui_id owner, cui_core_text_input_row);
/* Read on the context thread after end_frame. Rows and their sessions expire
 * at the next frame, value capacity change or context destruction. */
const cui_core_text_input_row *cui_core_text_input_rows(cui_context *, size_t *count);
#endif
