/* SPDX-License-Identifier: MIT */
#ifndef CUI_TABLE_H
#define CUI_TABLE_H
#include "cui.h"
#include "cui_icon.h"
#include "cui_scroll.h"
#include "cui_theme.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    cui_id key;
    cui_str label;
    bool disabled;
} cui_table_row;
typedef enum {
    CUI_TABLE_ALIGN_LEFT,
    CUI_TABLE_ALIGN_CENTER,
    CUI_TABLE_ALIGN_RIGHT
} cui_table_align;
typedef struct {
    cui_id key;
    cui_str label;
    float width, minimum, maximum;
    bool sortable, resizable, movable, disabled, fixed_left;
    cui_table_align align;
    bool nonselectable; /* Selection-only opt-out; sorting/resizing/children stay enabled. */
} cui_table_column;
/* Reference defaults; zero-initialized structs remain supported. */
cui_table_column cui_table_column_default(cui_id key, cui_str label);
typedef enum {
    CUI_TABLE_SORT_DEFAULT,
    CUI_TABLE_SORT_ASCENDING,
    CUI_TABLE_SORT_DESCENDING
} cui_table_sort;
typedef enum { CUI_TABLE_SORT_CYCLE_LEGACY, CUI_TABLE_SORT_CYCLE_SOURCE } cui_table_sort_cycle;
typedef enum {
    CUI_TABLE_SELECT_ROW,
    CUI_TABLE_SELECT_COLUMN,
    CUI_TABLE_SELECT_CELL
} cui_table_selection_mode;
typedef enum {
    CUI_TABLE_OK,
    CUI_TABLE_INVALID,
    CUI_TABLE_CAPACITY,
    CUI_TABLE_DUPLICATE_KEY
} cui_table_error;
typedef struct cui_table_model cui_table_model;
cui_table_model *cui_table_create(size_t row_capacity);
void cui_table_destroy(cui_table_model *);
/* Borrowed rows/columns; columns are caller controlled and moved/resized in place.
 * Binding is transactional. Keys must be nonzero, unique within their dimension. */
cui_table_error cui_table_bind(cui_table_model *, const cui_table_row *, size_t rows,
                               cui_table_column *, size_t columns);
#define CUI_TABLE_WINDOW_ROW_LIMIT_V1 100000u
typedef struct {
    const cui_table_row *rows;
    size_t logical_count, first, count;
} cui_table_row_window_v1;
/* Bind a borrowed window. count uses the model's capacity; logical_count
 * determines scroll geometry. A zeroed row or an index outside the window
 * represents unloaded data. Loaded keys are unique and stable within the
 * result set. Row arrays, column arrays and strings follow cui_table_bind's
 * borrowing rules. Rebind between submissions. Invalid binds leave the
 * old model active. A dense bind restores the original behavior. */
cui_table_error cui_table_bind_window_v1(cui_table_model *, cui_table_row_window_v1,
                                         cui_table_column *, size_t columns);
/* After submitting an indexed grid, report its pending keyboard focus
 * destination. The copied index is zero-based; false leaves out untouched.
 * Fetch a window containing that index. Arrival restores focus without
 * selecting or activating the row. The model holds one pending grid focus.
 * Cancel between frames when replacing the source without changing its count. */
bool cui_table_window_focus_index_v1(const cui_table_model *, size_t *out);
void cui_table_cancel_window_focus_v1(cui_table_model *);
/* Number of logical rows, regardless of how many are loaded. */
size_t cui_table_rows(const cui_table_model *);
size_t cui_table_columns(const cui_table_model *);
size_t cui_table_fixed_columns(const cui_table_model *);
float cui_table_fixed_width(const cui_table_model *);
/* The index is logical. Unloaded rows return false without writing out. */
bool cui_table_get_row(const cui_table_model *, size_t, cui_table_row *);
bool cui_table_get_column(const cui_table_model *, size_t, cui_table_column *);
/* Copy physical content insets for an existing column between submissions.
 * Each edge must be finite and in [0,4096]. NULL restores default padding.
 * Overrides survive moves and successful binds that retain the column key.
 * Failure leaves the old configuration in place. No input event is emitted. */
bool cui_table_set_column_padding(cui_table_model *, cui_id column, const cui_border_edges *);
/* Query an override by zero-based display index, before any layout clamping.
 * False leaves out untouched. Styled DataTable applies the override to the
 * leaf heading and its body cells without changing their dimensions. */
bool cui_table_get_column_padding(const cui_table_model *, size_t column, cui_border_edges *out);
bool cui_table_row_index(const cui_table_model *, cui_id, size_t *);
bool cui_table_resize(cui_table_model *, cui_id column, float width);
bool cui_table_move_column(cui_table_model *, cui_id column, size_t destination);
typedef struct {
    size_t begin, end;
    float before, after, total, scroll;
} cui_table_view;
cui_table_view cui_table_viewport(const cui_table_model *, float scroll, float height,
                                  float row_height, size_t overscan);
cui_table_view cui_table_column_viewport(const cui_table_model *, float scroll, float width,
                                         size_t overscan);
typedef struct {
    cui_id row, column;
} cui_table_selection;
typedef struct {
    cui_id row, column; /* Controlled selection; zero means none. */
    cui_id cursor_row, cursor_column, header_cursor;
    cui_id sort_column;
    cui_table_sort sort;
    float scroll_x, scroll_y;
    cui_id dragging;
    float drag_x;
    bool drag_active;
    cui_scroll_state scrollbar;
    cui_id resizing;
    float resize_x, resize_width;
    size_t visible_begin, visible_end, column_begin, column_end, previous_row_count;
    bool viewport_initialized, load_pending;
    cui_table_selection *selection;
    size_t selection_count, selection_capacity;
    cui_id anchor_row, anchor_column;
} cui_table_state;
typedef void (*cui_table_header_fn)(cui_context *, const cui_theme *, void *, cui_id column);
typedef void (*cui_table_row_header_fn)(cui_context *, const cui_theme *, void *, size_t row);
typedef void (*cui_table_placeholder_fn)(cui_context *, const cui_theme *, void *);
typedef struct {
    cui_str label;
    size_t span;
} cui_table_column_group;
typedef struct {
    const cui_table_column_group *groups;
    size_t count;
} cui_table_group_row;
typedef void (*cui_table_group_header_fn)(cui_context *, const cui_theme *, void *, size_t level,
                                          size_t group, cui_str label, size_t span, float width);
typedef void (*cui_table_row_fn)(cui_context *, const cui_theme *, void *, size_t row);
typedef void (*cui_table_trailing_fn)(cui_context *, const cui_theme *, void *, bool header,
                                      size_t row);
typedef struct {
    float width, height, row_height, header_height, row_header_width, bar_thickness, trailing_width;
    size_t overscan, column_overscan, load_more_threshold, group_header_count;
    /* Striped alternates unselected data cell fills by model row index.
       The alternate uses theme background, or muted_background when it equals surface. */
    bool disabled, striped, bordered, manual_selection, loop_selection, load_more,
        multiple_selection, row_header, loading, scrollbars;
    cui_table_header_fn render_header;
    cui_table_row_header_fn render_row_header;
    cui_table_group_header_fn render_group_header;
    cui_table_row_fn render_row;
    cui_table_trailing_fn render_trailing;
    cui_table_placeholder_fn render_empty, render_loading;
    const cui_table_group_row *group_headers;
    void *render_userdata;
    cui_table_selection_mode selection_mode;
    const cui_scrollbar_style *scrollbar_style;
    bool row_selection_disabled, column_selection_disabled, cell_selection_disabled;
    cui_table_sort_cycle sort_cycle; /* Zero preserves ascending-first legacy behavior. */
    cui_str accessible_name;
} cui_table_options;
cui_table_options cui_table_options_default(void);
typedef struct {
    cui_id key; /* Zero means no anchor. */
    size_t fallback_index;
    float within;
} cui_table_row_anchor;
/* Capture before mutating or replacing borrowed rows. Pass the same options
 * used to submit the table so the body viewport accounts for scrollbar gutters. */
cui_table_row_anchor cui_table_capture_row_anchor(const cui_table_model *, float scroll_y,
                                                  cui_table_options);
/* After a successful bind, assign the returned offset to state.scroll_y before
 * submitting the table. Preserves the key and within-row offset when possible.
 * A removed key falls back to its former index, clamped to the remaining rows.
 * An offset that no longer fits the row aligns at its top. The result is
 * clamped to the new viewport. Empty models and absent anchors return zero. */
float cui_table_restore_row_anchor(const cui_table_model *, cui_table_row_anchor,
                                   cui_table_options);
typedef struct {
    bool selection_changed, sort_changed, columns_changed;
    bool visible_rows_changed, visible_columns_changed, load_more, context_requested;
    cui_id context_row, context_column;
    bool selection_mode_requested;
    cui_table_selection_mode requested_selection_mode;
    cui_table_view rows, columns;
    cui_id activated_row, activated_column;
    cui_table_error error;
} cui_table_result;
cui_scroll_geometry cui_table_scroll_layout(const cui_table_model *, cui_table_options);
bool cui_table_group_headers_valid(const cui_table_model *, cui_table_options);
cui_id cui_table_group_header_id(cui_id table, size_t level, size_t group);
cui_id cui_table_trailing_id(cui_id table, bool header, cui_id row);
float cui_table_row_header_width(cui_table_options);
cui_id cui_table_row_header_id(cui_id table, cui_id row);
bool cui_table_is_selected(const cui_table_state *, cui_table_options, cui_id row, cui_id column);
cui_id cui_table_row_id(cui_id table, cui_id row);
cui_id cui_table_cell_id(cui_id table, cui_id row, cui_id column);
/* Registered DataTable cell and row-header IDs accept targeted Focus and
 * Activate when enabled. Column-header Activate sorts or selects when eligible.
 * Focus reveals and moves the cursor without applying selection or sort. */
cui_id cui_table_header_id(cui_id table, cui_id column);
cui_id cui_table_resize_id(cui_id table, cui_id column);
cui_id cui_table_body_id(cui_id table);
typedef cui_str (*cui_table_label_fn)(void *, size_t row, cui_id column);
typedef void (*cui_table_cell_fn)(cui_context *, const cui_theme *, void *, size_t row,
                                  cui_id column);
/* Additive scalar, column, action/context and exact multi-set observers: include
 * cui_table_events.h. Ordinary wheel steps move 48 logical pixels. Hosts that
 * supply logical pixels set cui_event.scroll_precise. */
cui_table_result cui_table_reduce(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                                  cui_table_options);
/* The Grid semantic value is the current cui_table_sort direction even when
 * the sorted column is outside the viewport. Only its ColumnHeader shares it. */
void cui_table_submit_root(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                           cui_table_options);
void cui_table_submit_header(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                             cui_table_options);
void cui_table_submit_body(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                           cui_table_options, cui_table_label_fn, void *);
void cui_table_submit_header_column(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                                    cui_table_options, size_t column);
void cui_table_submit_body_root(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                                cui_table_options);
void cui_table_submit_row(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                          cui_table_options, size_t row);
void cui_table_submit_cell(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                           cui_table_options, size_t row, size_t column, cui_table_label_fn,
                           void *);
cui_table_result cui_base_data_table(cui_context *, cui_id, cui_table_model *, cui_table_state *,
                                     cui_table_options);
/* Callback runs only for the virtual window, inside a clipped fixed-size cell.
 * Provide a stable borrowed cell label for accessibility via label callback.
 * Built-in text inherits scoped typography while retaining table colors.
 * Immediate callers choose row, header and optional footer heights. */
cui_table_result cui_data_table(cui_context *, cui_id, const cui_theme *, cui_table_model *,
                                cui_table_state *, cui_table_options, cui_table_label_fn,
                                cui_table_cell_fn, void *userdata);
/* Opt in to a structured Grid projection with header rows and model-relative
 * body positions offset by the header count. The optional numbered lane is
 * semantic column one. Reducer results still describe model rows and columns.
 * A positive footer height (up to 4096) requires a nonempty accessible label.
 * It adds a passive summary below the scrollbars, outside the model viewport.
 * NULL render_footer paints the label. Callback and userdata are borrowed
 * during submission. NULL parts preserves the original presentation. */
typedef struct {
    bool custom_header_background;
    cui_color header_background;
    float footer_height;
    cui_str footer_label;
    cui_table_placeholder_fn render_footer;
} cui_data_table_parts_v1;
cui_table_result cui_data_table_with_parts_v1(cui_context *, cui_id, const cui_theme *,
                                              cui_table_model *, cui_table_state *,
                                              cui_table_options, const cui_data_table_parts_v1 *,
                                              cui_table_label_fn, cui_table_cell_fn,
                                              void *userdata);
#define CUI_TABLE_GRID_MAX_COLUMNS_V1 64u
#define CUI_TABLE_GRID_MAX_WIDTH_V1 65536.0f
typedef struct {
    float minimum, grow;
} cui_table_grid_column_v1;
typedef enum { CUI_TABLE_GRID_FIT_V1, CUI_TABLE_GRID_OVERFLOW_V1 } cui_table_grid_policy_v1;
/* Resolve one grid for all sections and rows. Logical width is [1,65536],
 * minimum [1,4096] and grow [0,4096]. Hold fixed and minimum-bound tracks,
 * then allocate the rest proportionally to grow. FIT shrinks minima together
 * if needed. OVERFLOW preserves them and reports the required Table width,
 * up to 65536. A fixed grid can leave trailing space within the Table width.
 * The input and output arrays have count entries and do not overlap each
 * other or table_width. Invalid input leaves both outputs unchanged. */
bool cui_table_resolve_grid_v1(float width, const cui_table_grid_column_v1 *columns, size_t count,
                               cui_table_grid_policy_v1, float *widths, float *table_width);
bool cui_table_span_width(const float *widths, size_t count, size_t start, size_t span,
                          float *width);
typedef enum {
    CUI_TABLE_SECTION_HEADER,
    CUI_TABLE_SECTION_BODY,
    CUI_TABLE_SECTION_FOOTER
} cui_table_section;
void cui_table_begin_section(cui_context *, cui_id, const cui_theme *, cui_table_section);
void cui_table_begin_head_cell(cui_context *, cui_id, float width, float height, cui_table_align,
                               cui_str name);
bool cui_table_begin_cell_span(cui_context *, cui_id, const float *widths, size_t count,
                               size_t start, size_t span, float height, cui_table_align);
void cui_table_caption(cui_context *, cui_id, const cui_theme *, cui_str);
/* Stateless composable Table: caller determines section/cell hierarchy and content. */
void cui_table_begin(cui_context *, cui_id, const cui_theme *, float width);
void cui_table_begin_row(cui_context *, cui_id, const cui_theme *, float height, bool header);
typedef struct {
    float height;
    bool header, custom_background;
    cui_color background;
    cui_str name;
    cui_id parent;
    unsigned row_index;          /* One based; zero means unspecified. */
    cui_design_size design_size; /* Height zero uses selected design control height. */
} cui_table_row_options;
/* Set the background independently for each header/body row. Alternating rows
 * are application-controlled: use the model row index, not the visible index. */
void cui_table_begin_row_ex(cui_context *, cui_id, const cui_theme *, cui_table_row_options);
void cui_table_begin_cell(cui_context *, cui_id, float width, float height, cui_table_align);
typedef struct {
    float width;
    cui_str accessible_name;
    unsigned row_count, column_count;
} cui_table_basic_options;
typedef struct {
    float width, height, padding;
    bool custom_padding, header;
    cui_table_align align;
    cui_str name;
    cui_id parent;
    unsigned row_index, column_index; /* One based; zero means unspecified. */
    cui_design_size design_size;
} cui_table_cell_options;
/* Names are copied synchronously into Core frame storage. Invalid inputs create no box or
 * semantic node. End only after a true return; zero size retains legacy FIT/4px
 * padding. Explicit dimensions/padding override the selected design metrics.
 * Metadata must fit INT_MAX. Design padding uses vertical control padding; child
 * typography stays host-owned (use cui_design_measure for font/line height). */
bool cui_table_begin_ex(cui_context *, cui_id, const cui_theme *, cui_table_basic_options);
bool cui_table_begin_cell_ex(cui_context *, cui_id, const cui_theme *, cui_table_cell_options);
/* Begin a named cell covering adjacent columns within one row. Pass the
 * combined width and the one-based first column index for spans above one.
 * One behaves as begin_cell_ex. Invalid input creates no box; a resource
 * capacity error invalidates the frame and still requires a matching end. */
bool cui_table_begin_cell_spanning_v1(cui_context *, cui_id, const cui_theme *,
                                      cui_table_cell_options, unsigned column_span);
enum {
    CUI_TABLE_CELL_STYLE_PADDING_V1 = 1u << 0,
    CUI_TABLE_CELL_STYLE_BACKGROUND_V1 = 1u << 1,
    CUI_TABLE_CELL_STYLE_BORDER_V1 = 1u << 2,
    CUI_TABLE_CELL_STYLE_CORNERS_V1 = 1u << 3
};
typedef struct {
    uint32_t fields;
    cui_border_edges padding, border_widths;
    cui_color background, border;
    cui_corner_radii corners;
} cui_table_cell_style_v1;
/* NULL and zero fields preserve defaults. Unknown fields and active dimensions
 * outside finite [0,4096] are invalid. Inactive fields are ignored. */
bool cui_table_cell_style_valid_v1(const cui_table_cell_style_v1 *);
/* Apply optional paint and physical insets to the named cell, including a span.
 * Insets fit the positive assigned dimensions. Keep the same grid dimensions,
 * alignment, semantics and clipping. Child text/paint stays caller-owned.
 * Style is borrowed only during the call. End only after a true return. */
bool cui_table_begin_cell_styled_v1(cui_context *, cui_id, const cui_theme *,
                                    cui_table_cell_options, unsigned column_span,
                                    const cui_table_cell_style_v1 *);
/* Paint on the existing root, group, row or caption box. Padding is cell-only.
 * Style is borrowed during the call. NULL or zero fields preserves defaults.
 * Checked begins require cui_table_end only after a true return. A caption
 * opens and closes its own box and draws text in the supplied theme's muted color. */
typedef cui_table_cell_style_v1 cui_table_part_style_v1;
enum {
    CUI_TABLE_PART_STYLE_BACKGROUND_V1 = CUI_TABLE_CELL_STYLE_BACKGROUND_V1,
    CUI_TABLE_PART_STYLE_BORDER_V1 = CUI_TABLE_CELL_STYLE_BORDER_V1,
    CUI_TABLE_PART_STYLE_CORNERS_V1 = CUI_TABLE_CELL_STYLE_CORNERS_V1
};
bool cui_table_part_style_valid_v1(const cui_table_part_style_v1 *);
bool cui_table_begin_styled_v1(cui_context *, cui_id, const cui_theme *, cui_table_basic_options,
                               const cui_table_part_style_v1 *);
bool cui_table_begin_section_styled_v1(cui_context *, cui_id, const cui_theme *, cui_table_section,
                                       const cui_table_part_style_v1 *);
bool cui_table_begin_row_styled_v1(cui_context *, cui_id, const cui_theme *, cui_table_row_options,
                                   const cui_table_part_style_v1 *);
bool cui_table_caption_styled_v1(cui_context *, cui_id, const cui_theme *, cui_str,
                                 const cui_table_part_style_v1 *);
/* Checked row submission; legacy void row_ex retains its normalization contract. */
bool cui_table_begin_row_checked(cui_context *, cui_id, const cui_theme *, cui_table_row_options);
void cui_table_end(cui_context *);
#ifdef __cplusplus
}
#endif
#endif
