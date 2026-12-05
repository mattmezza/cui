/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCROLL_REVEAL_INTERNAL_H
#define CUI_SCROLL_REVEAL_INTERNAL_H
#include "cui/cui.h"

/* Call before rendering the pane, then mark its open clipping viewport. */
void cui_core_apply_scroll_reveal(cui_context *, cui_id owner, float *x, float *y);
/* Retire requests and staged moves from the previous open surface. */
void cui_core_discard_scope_scroll_reveals(cui_context *, cui_id scope);
/* A vertically scrolling clip can share X offsets for wheel routing while
 * a separate inner clip owns horizontal reveal. */
void cui_core_mark_scroll_reveal_viewport(cui_context *, cui_id owner, bool vertical_only);
/* Current-frame, explicit target for a standalone vertical clamp. */
bool cui_core_layout_scroll_clamp_reveal(cui_context *, const cui_scroll_clamp_v1 *, float *,
                                         cui_id target, cui_id semantic_owner);

/* Valid main-axis span for a submitted row, including its overscan neighbors. */
typedef struct {
    double begin, end;
    size_t first_box, past_box;
} cui_scroll_y_window_row;

/* Consecutive submissions, including detached paint roots, belong to the row. */
size_t cui_core_scroll_window_cursor(const cui_context *);
/* Reserve frame-owned descriptors before submitting a block of virtual rows. */
cui_scroll_y_window_row *cui_core_scroll_window_reserve(cui_context *, size_t count);

/* A reveal aligns a content span by fraction or moves it the minimum distance. */
typedef struct {
    float top, bottom, fraction;
    bool nearest;
} cui_scroll_y_anchor;
float cui_core_scroll_y_anchor_offset(cui_scroll_y_anchor, float offset, float height);

/* Use the laid-out heights of a gapless Column's submitted rows. Nonmounted
 * rows keep their estimated extent. Anchor index is local to the window, or
 * SIZE_MAX to keep the requested offset. Resolved row spans are written into
 * frame-owned rows, before the content and scrollbar are positioned. */
typedef struct {
    double trailing_extent, anchor_offset;
    size_t anchor_row;
    float overdraw;
} cui_scroll_y_intrinsic_window;

typedef struct cui_scroll_y_projection {
    cui_id panel, header, owner, viewport, content, bar, thumb;
    float *offset, *maximum;
    cui_color active_thumb, inactive_thumb;
    float thickness, min_thumb, requested_offset;
    bool disabled, show_bar, align_end;
    cui_id focus_target;
    bool in_flow, selectable, focus_visible;
    float content_height;
    double content_origin;
    cui_size *last_viewport;
    cui_scroll_y_window_row *rows;
    size_t row_count;
    const cui_scroll_y_intrinsic_window *intrinsic_window;
    cui_id semantic_owner, allocation;
    float reserved_height;
    /* When set, omit the whole submitted range only if this container
     * collapses. A zero-height body can coexist with visible pinned chrome. */
    cui_id omit_container;
    size_t omit_first_box, omit_past_box;
    bool bar_requires_range, overlay_bar;
    cui_scroll_y_anchor anchor;
    /* In-flow scrollables can place a horizontal track below the final clip.
     * Its range has already been reduced against the allocated width. */
    cui_id horizontal_bar, horizontal_thumb;
    float horizontal_offset, horizontal_maximum;
    double horizontal_origin; /* Local coordinate origin of mounted items. */
    bool show_horizontal_bar;
} cui_scroll_y_projection;

/* Resolve scroll geometry from the current layout before paint. A Panel
 * and Header constrain a viewport below them. In-flow viewports and their
 * children have already been allocated by the enclosing layout. The other
 * path projects attached content. Destinations stay writable through
 * end_frame. The optional range and the offset publish on successful layout. */
bool cui_core_project_scroll_y(cui_context *, cui_scroll_y_projection);

#endif
