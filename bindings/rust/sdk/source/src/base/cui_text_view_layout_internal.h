/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXT_VIEW_LAYOUT_INTERNAL_H
#define CUI_TEXT_VIEW_LAYOUT_INTERNAL_H
#include "cui/cui_text_view.h"

/* Contextual layout can reorder cells even when a cell itself reads LTR. */
enum { CUI_TEXT_VIEW_GLYPH_SPAN_CONTEXT = 1u << 10, CUI_TEXT_VIEW_GLYPH_BLOCK_CONTEXT = 1u << 11 };

/* Omitted views stop routing input. Line anchoring can reuse the last measurement. */
static inline void cui_text_view_omit_geometry_internal(cui_text_view_state *state,
                                                        bool keep_measurement) {
    if (!keep_measurement || state->selecting || state->scroll.dragging_y) {
        state->glyph_count = 0;
        state->width = state->height = 0;
        state->viewport.w = state->viewport.h = 0;
        state->clamped = false;
    }
    state->selecting = state->dragged = state->multi_click_release = false;
    state->secondary_link = 0;
    state->scroll.dragging_x = state->scroll.dragging_y = false;
}

/* The styled presenter can route input against existing geometry after preflight
 * and before replacing the caller's glyph workspace. */
cui_text_view_error cui_text_view_validate_layout(const cui_text_view_state *,
                                                  cui_text_view_layout_options,
                                                  cui_text_view_measure_fn);
/* Refine glyph positions and return the compacted count before aligning table cells. */
typedef size_t (*cui_text_view_project_glyphs_fn)(void *, cui_str, cui_text_view_glyph *, size_t);
cui_text_view_error cui_text_view_layout_validated(cui_text_view_state *,
                                                   cui_text_view_layout_options,
                                                   cui_text_view_measure_fn, void *,
                                                   cui_text_view_project_glyphs_fn);
unsigned cui_text_view_block_flags(const cui_text_view_block *);
size_t cui_text_view_step_grapheme(cui_str, size_t offset, bool backwards);
size_t cui_text_view_nearest_glyph(const cui_text_view_state *, float x, float y);
void cui_text_view_project_document_drag(cui_text_view_state *, cui_text_view_table_mode,
                                         bool scrollable, float anchor_x, float anchor_y,
                                         float cursor_x, float cursor_y);
bool cui_text_view_project_shared_drag(cui_text_view_selection *, const cui_text_view_state *owner,
                                       float anchor_x, float anchor_y, float cursor_x,
                                       float cursor_y);
#endif
