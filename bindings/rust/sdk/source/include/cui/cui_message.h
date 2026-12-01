/* SPDX-License-Identifier: MIT */
#ifndef CUI_MESSAGE_H
#define CUI_MESSAGE_H
#include "cui_button_styles.h"
#include "cui_content.h"
#include "cui_scroll.h"
#include "cui_virtual.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { CUI_MESSAGE_START, CUI_MESSAGE_END } cui_message_alignment;
typedef enum {
    CUI_MESSAGE_INSET_DEFAULT,
    CUI_MESSAGE_INSET_ON,
    CUI_MESSAGE_INSET_OFF
} cui_message_inset;
typedef struct {
    float width, font_size;
    cui_color color;
    cui_message_alignment alignment;
} cui_message_style;
typedef void (*cui_message_render_fn)(cui_context *, cui_id, void *, cui_message_style);
typedef struct {
    bool present;
    cui_str text;
    float width, height;
    cui_message_inset inset;
    cui_message_render_fn render;
    void *user;
} cui_message_slot;
typedef struct {
    cui_message_slot slot;
    bool typed_bubble;
    cui_bubble_variant bubble;
} cui_message_body;
typedef struct {
    float width, stack_gap, row_gap, metadata_gap;
    cui_message_alignment alignment;
    cui_role role;
    cui_str name;
    cui_message_slot avatar, header, footer;
    const cui_message_body *body;
    size_t body_count;
    /* Optional compact column cap; zero preserves the legacy available width.
     * Row alignment keeps outgoing content at the end of the full message row. */
    float max_bubble_width;
} cui_message_options;
typedef struct {
    bool avatar, header, footer, ghost, header_inset, footer_inset;
    float column_width, footer_offset;
} cui_message_plan;
cui_message_options cui_message_options_default(void);
/* Pure composition validation/geometry. No theme implementation dependency. */
bool cui_base_message(cui_message_options, cui_message_plan *);
/* Built-in text uses box typography. Metadata keeps muted ink and its
 * smaller scale, and a filled Bubble keeps its contrasting ink. Callbacks
 * render synchronously with the resolved slot width, size and color. */
bool cui_message(cui_context *, cui_id, const cui_theme *, cui_message_options);
/* Pure slot identities, not presence queries. Zero root/invalid part/index
 * returns 0. Metadata slots may be omitted; custom renderers own descendants.
 * A body ID names the actual surface only for typed_bubble; otherwise a slot row.
 * Positional body indices do not retain application identity after reordering. */
typedef enum {
    CUI_MESSAGE_PART_AVATAR = 0,
    CUI_MESSAGE_PART_HEADER = 1,
    CUI_MESSAGE_PART_FOOTER = 2
} cui_message_part;
cui_id cui_message_part_id(cui_id message, cui_message_part part);
cui_id cui_message_body_id(cui_id message, size_t body_index); /* < 256 */
void cui_begin_message_group(cui_context *, cui_id, float width, float gap);
void cui_end_message_group(cui_context *);
/* Retains only layout/scroll bookkeeping, never application message records. */
typedef struct cui_message_scroller_state cui_message_scroller_state;
typedef struct {
    size_t capacity, item_count;
    double estimated_height;
} cui_message_scroller_config;
typedef struct {
    double viewport_height, padding_top, padding_bottom, row_gap;
} cui_message_scroller_metrics;
typedef struct {
    size_t begin, end;
    double scroll, total, before;
    bool following_tail, scrolled_up;
} cui_message_scroller_view;
cui_message_scroller_state *cui_message_scroller_create(cui_message_scroller_config);
void cui_message_scroller_destroy(cui_message_scroller_state *);
size_t cui_message_scroller_count(const cui_message_scroller_state *);
size_t cui_message_scroller_memory_bytes(const cui_message_scroller_state *);
bool cui_message_scroller_following(const cui_message_scroller_state *);
bool cui_message_scroller_scrolled_up(const cui_message_scroller_state *);
bool cui_message_scroller_reset(cui_message_scroller_state *, size_t count);
bool cui_message_scroller_splice(cui_message_scroller_state *, size_t begin, size_t end,
                                 size_t count);
/* Move an existing row before a boundary in the pre-move order (count appends).
 * Preserves the row ID and measured height. Before self or the current successor
 * is a successful no-op. Retains the reader's anchor or tail following within
 * scroll limits. Reorder the caller's records to match between frames. */
bool cui_message_scroller_move_before(cui_message_scroller_state *, size_t row, size_t before);
bool cui_message_scroller_append(cui_message_scroller_state *, size_t count);
bool cui_message_scroller_prepend(cui_message_scroller_state *, size_t count);
bool cui_message_scroller_remeasure(cui_message_scroller_state *);
bool cui_message_scroller_remeasure_items(cui_message_scroller_state *, size_t begin, size_t end);
bool cui_message_scroller_to_item(cui_message_scroller_state *, size_t index);
void cui_message_scroller_to_end(cui_message_scroller_state *);
bool cui_message_scroller_scroll(cui_message_scroller_state *, double offset);
bool cui_message_scroller_measure(cui_message_scroller_state *, size_t index, double height);
bool cui_message_scroller_layout(cui_message_scroller_state *, cui_message_scroller_metrics,
                                 cui_message_scroller_view *);
/* Renderer is called only for visible rows plus 400px overdraw. Collection count
 * and state must agree; do not mutate either until cui_end_frame completes. */
typedef void (*cui_message_row_render_fn)(cui_context *, cui_id, size_t index, void *, float width);
typedef struct {
    float width, height, inset_left, inset_right, padding_top, padding_bottom, row_gap,
        bar_thickness, wheel_step;
    bool scrollbar, jump_button, bottom_fade, reduced_motion;
    double now_seconds, jump_transition;
    cui_color fade_color;
    cui_str name, jump_label;
    /* Adjust a configured button's appearance without replacing its action. */
    cui_message_slot jump_content;
    float jump_width, jump_height;
    const cui_scrollbar_style *scrollbar_style;
} cui_message_scroller_options;
typedef struct {
    cui_message_scroller_view view;
    bool valid, changed, jumped, jump_disabled;
    float jump_opacity, fade_opacity;
    double next_wake_seconds;
} cui_message_scroller_result;
cui_message_scroller_options cui_message_scroller_options_default(void);
bool cui_message_scroller_validate_options(cui_message_scroller_options);
cui_id cui_message_scroller_jump_id(cui_id);
/* Identity only: no painting/layout/model mutation or current-frame presence
 * check. Zero owner/invalid part/null state/out-of-range index returns 0.
 * Row identity follows existing retained keys across splice; index is only a
 * lookup coordinate. Reset/new rows use new keys. State must still be alive.
 * Offscreen rows and disabled/fully faded jump buttons may have no paint box. */
typedef enum {
    CUI_MESSAGE_SCROLLER_PART_VIEWPORT = 0,
    CUI_MESSAGE_SCROLLER_PART_JUMP = 1
} cui_message_scroller_part;
cui_id cui_message_scroller_part_id(cui_id scroller, cui_message_scroller_part part);
cui_id cui_message_scroller_row_id(cui_id scroller, const cui_message_scroller_state *,
                                   size_t index);

cui_message_scroller_result cui_base_message_scroller(cui_context *, cui_id,
                                                      cui_message_scroller_state *,
                                                      cui_message_scroller_options);
cui_message_scroller_result cui_message_scroller(cui_context *, cui_id, const cui_theme *,
                                                 cui_message_scroller_state *,
                                                 cui_message_row_render_fn, void *,
                                                 cui_message_scroller_options);
typedef struct {
    cui_button_surface_v2_options surface;
    cui_str icon;    /* Empty with no content uses arrow-down. */
    float font_size; /* Zero inherits the theme. */
    bool custom_cursor;
    cui_cursor cursor; /* The styled default is POINTER. */
} cui_message_scroller_jump_style;
/* Paint the existing conditional jump action with the shared Button surface.
 * Style and its borrowed data expire on return. Geometry and accessible name
 * use options.jump_width/height/label. jump_content.text supplies visible text.
 * A custom jump_content.render owns its content and ignores the configured icon.
 * Styled jump dimensions and font size are bounded to 4096 logical pixels.
 * Invalid size, cursor or focus mode rejects submission. Invalid surface
 * patches keep Button fallback rules. NULL keeps the legacy painter. */
cui_message_scroller_result
cui_message_scroller_with_jump_style(cui_context *, cui_id, const cui_theme *,
                                     cui_message_scroller_state *, cui_message_row_render_fn,
                                     void *, cui_message_scroller_options,
                                     const cui_message_scroller_jump_style *);
#ifdef __cplusplus
}
#endif
#endif
