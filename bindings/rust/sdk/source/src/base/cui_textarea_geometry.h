/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXTAREA_GEOMETRY_H
#define CUI_TEXTAREA_GEOMETRY_H
#include "cui/cui_multiline_events.h"
/* Mix the row and small part tag before combining them with the owner.
 * Otherwise adjacent owner IDs can cancel a change in the part tag. */
static inline cui_id cui_multiline_part_id(cui_id owner, uint64_t domain, size_t row,
                                           unsigned part) {
    uint64_t key = domain + (((uint64_t)row << 8) | part);
    key = (key ^ (key >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    key = (key ^ (key >> 27)) * UINT64_C(0x94d049bb133111eb);
    cui_id id = owner ^ (key ^ (key >> 31));
    return id ? id : domain;
}

typedef enum {
    CUI_TEXTAREA_KEEP_VISIBLE_CARET,
    CUI_TEXTAREA_REVEAL_CARET,
    CUI_TEXTAREA_PRESERVE_SCROLL
} cui_textarea_view_intent;

/* Reduce input for a styled viewport, then publish rows at the requested size.
 * A zero width keeps the caller's Base viewport. */
cui_multiline_event_result cui_base_textarea_events_in_viewport(
    cui_context *, cui_id, cui_str, cui_edit *, cui_textarea_state *, cui_textarea_options,
    cui_textarea_metrics, cui_component_text_handler, cui_size viewport, cui_textarea_view_intent *,
    bool defer_rows);
/* Apply a resolved width. Wrapped rows rebuild from the submitted display,
 * token offsets and effective folds. Unwrapped rows keep their measurements. */
cui_textarea_error cui_textarea_project_width(cui_context *, cui_textarea_state *, cui_edit_content,
                                              const cui_textarea_fold *, size_t fold_count,
                                              float width);
void cui_textarea_project_viewport(cui_textarea_state *, cui_rect, bool reveal_caret,
                                   float caret_x);
/* Count visual rows up to limit, without allocating or retaining row data. */
bool cui_textarea_count_rows(cui_context *, cui_edit_content, cui_textarea_metrics, float width,
                             bool wrap, cui_text_style, size_t limit, size_t *count);
float cui_textarea_caret_x(cui_context *, cui_str, const cui_textarea_state *);
void cui_textarea_publish_lines(cui_context *, cui_id, cui_str, const cui_textarea_state *);
/* Cached handles are borrowed only until next begin_frame; owned is used outside frames. */
cui_text_layout_status cui_textarea_visual_geometry(cui_context *, cui_str, cui_textarea_line,
                                                    float, cui_text_style, cui_text_geometry *owned,
                                                    const cui_text_geometry **out);
float cui_textarea_visual_x(cui_context *, cui_str, cui_textarea_line, size_t, float,
                            cui_text_style, cui_text_affinity);
enum { CUI_TEXTAREA_SELECTION_RECTS = 64 };
bool cui_textarea_visual_selection(cui_context *, cui_str, cui_textarea_line, size_t, size_t, float,
                                   cui_text_style, cui_text_selection_rect *, size_t *);
bool cui_textarea_visual_paint_range(cui_context *, cui_id, cui_str, cui_textarea_line, size_t,
                                     size_t, float, cui_text_style, cui_color, float, float);
#endif
