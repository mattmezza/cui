/* SPDX-License-Identifier: MIT */
#ifndef CUI_MESSAGE_INTERNAL_H
#define CUI_MESSAGE_INTERNAL_H
#include "../core/cui_scroll_reveal_internal.h"
#include "cui/cui_message.h"
#include "cui/cui_virtual.h"

enum { CUI_MESSAGE_OVERDRAW = 400 };

typedef struct {
    uint64_t key;
    double raw_height;
    cui_rect bounds;
    float render_gap;
    bool measured;
} cui_message_private_row;
struct cui_message_scroller_state {
    cui_virtual_list *list;
    uint64_t *keys;
    double *heights;
    cui_message_private_row *rows;
    size_t capacity, count, memory_bytes;
    uint64_t next_key;
    double estimate, scroll;
    cui_message_scroller_metrics metrics;
    bool following;
    cui_scroll_state scrollbar;
    cui_rect viewport;
    float jump_opacity, fade_opacity, jump_start, fade_start, jump_target, fade_target;
    double jump_epoch, fade_epoch;
    bool transition_initialized;
    size_t previous_begin, previous_end;
};

/* Only the styled path has a viewport whose descendants can request reveal. */
cui_message_scroller_result cui_message_private_scroller(cui_context *, cui_id,
                                                         cui_message_scroller_state *,
                                                         cui_message_scroller_options,
                                                         bool reveal_viewport, bool fit_height);
cui_message_scroller_view cui_message_private_view(const cui_message_scroller_state *, double);
void cui_message_private_event_snapshot(const cui_message_scroller_state *, double *, bool *);

/* Frame-owned results for retained projection. Read only after a successful
 * frame while the mounted interval still describes the submitted model. */
typedef struct {
    const cui_scroll_y_window_row *rows;
    size_t begin, count;
} cui_message_flow_rows;
cui_message_scroller_result
cui_message_scroller_render_internal(cui_context *, cui_id, const cui_theme *,
                                     cui_message_scroller_state *, cui_message_row_render_fn,
                                     void *, cui_message_scroller_options,
                                     const cui_message_scroller_jump_style *, float height_limit,
                                     cui_message_flow_rows *);
bool cui_message_scroller_finish_fit(cui_message_scroller_state *, float height,
                                     double previous_offset, bool previous_following,
                                     const cui_message_flow_rows *, cui_message_scroller_view *);

/* Retire viewport-local interaction while keeping the history model. */
void cui_message_scroller_omit_viewport(cui_message_scroller_state *);

#endif
