/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#include "cui/cui_draw_v2.h"
#include "cui_background_valid_internal.h"
#include "cui_bidi_alignment.inc"
#include "cui_column_width_internal.h"
#include "cui_drop_shadow_bounds_internal.h"
#include "cui_edit_caret_internal.h"
#include "cui_focus_entry_internal.h"
#include "cui_layout_bounds_internal.h"
#include "cui_ordered_input_internal.h"
#include "cui_prepaint_bounds_internal.h"
#include "cui_redraw_internal.h"
#include "cui_scoped_numeric_internal.h"
#include "cui_scroll_focus_internal.h"
#include "cui_scroll_input_internal.h"
#include "cui_scroll_reveal_internal.h"
#include "cui_scroll_x_internal.h"
#include "cui_text_break_internal.h"
#include "cui_text_input_internal.h"
#include "cui_text_paint_internal.h"
#include "cui_unicode_grapheme.h"
#include "cui_virtual_capture_internal.h"
#include <float.h>
#include <inttypes.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wunused-variable"
#endif
#ifndef CLAY_IMPLEMENTATION
#define CLAY_IMPLEMENTATION
#define CUI_CORE_DEFINED_CLAY_IMPLEMENTATION
#endif
#define CLAY_CUSTOM_TEXT_MIN_WIDTH cui_core_custom_text_min_width
#define CLAY_CUSTOM_TEXT_WRAP cui_core_custom_text_wrap
#define CLAY_CUSTOM_LAYOUT_X cui_core_custom_layout_x
#define CLAY_CUSTOM_LAYOUT_Y cui_core_custom_layout_y
#define CLAY_CUSTOM_VERTICAL_CHILDREN cui_core_custom_vertical_children
#define CLAY_ENABLE_PERCENT_CAP
#include "clay.h"
#undef CLAY_ENABLE_PERCENT_CAP
#undef CLAY_CUSTOM_LAYOUT_X
#undef CLAY_CUSTOM_LAYOUT_Y
#undef CLAY_CUSTOM_VERTICAL_CHILDREN
#undef CLAY_CUSTOM_TEXT_MIN_WIDTH
#undef CLAY_CUSTOM_TEXT_WRAP
#ifdef CUI_CORE_DEFINED_CLAY_IMPLEMENTATION
#undef CLAY_IMPLEMENTATION
#undef CUI_CORE_DEFINED_CLAY_IMPLEMENTATION
#endif
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#define CUI_CORE_STACK_MAX 256
#define CUI_CORE_EVENT_MAX 256
#define CUI_CORE_DISPATCH_MAX (2 * CUI_CORE_EVENT_MAX)
#define CUI_CORE_HOVER_HITS_MAX 32
typedef struct {
    uint32_t clay_id, semantic_index_plus_one;
    cui_id id, edit_caret_owner, scroll_reveal_owner;
    size_t parent, focus_scope;
    float requested_width, requested_height, requested_max_width, requested_max_height;
    bool requested_fixed_width, requested_fixed_height, requested_width_percent,
        requested_height_percent;
    bool hover_hitbox, fit_vertical_children;
    size_t prepaint;
    bool clip, layout_only, inert, scrollbar_hidden;
    bool semantic_clip_root, semantic_clip_ancestors, within_semantic_clip;
    bool scroll_reveal_vertical_only;
    int16_t layer;
    float opacity;
    uint32_t paint_root;
    cui_bitmap_paint bitmap;
    cui_mesh_paint mesh;
    bool has_mesh;
    bool bitmap_underlay, has_underlay;
    float outline_width, outline_offset;
    cui_color outline_color;
    cui_corner_radii outline_radii;
    cui_box_shadow shadows[CUI_BOX_SHADOW_MAX];
    size_t shadow_count;
    cui_corner_radii shadow_radii;
    cui_rect underlay_bounds;
    cui_underlay_layout underlay_layout;
    cui_color underlay_color;
    cui_corner_radii underlay_radii;
} cui_core_box_node;
typedef struct {
    cui_id id, escape_trigger;
    size_t parent;
    bool modal, trap_focus, active, pass_escape, escape_self_only;
} cui_core_focus_scope;
typedef struct {
    size_t node, offset, count, budget;
    cui_prepaint_options options;
    cui_prepaint_info info;
    bool done, deferred_done, emitted_local, emitted_late;
} cui_core_prepaint;
typedef struct {
    cui_rect bounds, clip, visible;
    bool found, modal_allowed;
} cui_core_geometry;
typedef struct {
    size_t hits[CUI_CORE_HOVER_HITS_MAX];
    size_t count, foremost_focusable, overflow_start;
    float x, y;
    bool ready;
} cui_core_hover_cache;
struct cui_prepaint_writer {
    cui_context *ui;
    size_t registration;
};
typedef struct {
    cui_id id;
    cui_rect *retained;
} cui_core_bounds_track;
typedef struct {
    float size, line_height;
    cui_text_style style;
} cui_core_text_style;
typedef struct {
    cui_id owner, namespace_id;
    void *payload;
    size_t bytes;
    cui_resource_fn collect, destroy;
    bool touched;
} cui_core_resource;
typedef struct cui_core_scroll_x {
    struct cui_core_scroll_x *next;
    Clay_LayoutElement *viewport, *placeholder;
    cui_scroll_x_projection plan;
    uint64_t frame;
    float applied;
    bool manual, resolved;
} cui_core_scroll_x;
typedef struct cui_core_fitted_scroll_y {
    struct cui_core_fitted_scroll_y *next;
    cui_scroll_y_projection geometry;
    float applied_offset, applied_maximum;
    bool resolved, visible;
} cui_core_fitted_scroll_y;

typedef struct cui_core_collapsed_height {
    struct cui_core_collapsed_height *next;
    size_t first_box, past_box;
} cui_core_collapsed_height;

typedef struct cui_core_width_height {
    struct cui_core_width_height *next;
    Clay_LayoutElement *box;
    cui_width_height_fn measure;
    const void *payload;
    float width, minimum;
    bool resolved;
} cui_core_width_height;
typedef struct cui_core_vertical_fit {
    struct cui_core_vertical_fit *next;
    Clay_LayoutElement *parent;
    cui_core_vertical_measure measure;
    const void *payload;
    cui_core_vertical_slot *slots;
    size_t dividers[];
} cui_core_vertical_fit;
typedef struct {
    size_t start, end;
    float advance;
    uint32_t character;
} cui_core_wrap_cluster;
typedef struct {
    cui_core_wrap_cluster *clusters;
    size_t cluster_count;
    float line_width;
    bool measure_rows;
} cui_core_text_preparation;
typedef struct {
    const char *submitted;
    cui_text_line_source source;
    const void *paint_owner;
    const cui_text_color_span *colors;
    size_t color_count;
    const cui_core_wrap_cluster *wrap_clusters;
    size_t wrap_cluster_count;
    cui_text_align alignment;
    uint32_t alignment_box;
    cui_text_paint paint;
    cui_text_style style;
    float size, line_width, gradient_line_offset;
    cui_text_wrap_mode wrap;
    bool measure_rows;
    bool single_paragraph;
} cui_core_text_source;
typedef struct cui_core_scroll_layout_header cui_core_scroll_layout_header;
typedef struct {
    cui_id owner;
    cui_accessibility_scroll_placement placement;
} cui_core_reveal_request;
typedef struct {
    cui_id owner;
    float old_x, old_y, x, y;
} cui_core_reveal_move;
typedef struct {
    cui_core_reveal_request requests[CUI_CORE_EVENT_MAX];
    cui_core_reveal_move moves[CUI_CORE_STACK_MAX];
    size_t count;
    uint64_t apply_frame;
} cui_core_reveal;
typedef struct {
    double value;
    bool present;
} cui_core_numeric_slot;
typedef struct {
    size_t frame_origin_count;
    cui_core_numeric_slot queued[CUI_CORE_EVENT_MAX], frame[CUI_CORE_EVENT_MAX];
    uint32_t masks[]; /* current[max_elements], previous[max_elements] */
} cui_core_numeric_state;

typedef struct {
    cui_background brush;
    bool active;
} cui_core_background_owner;
typedef struct {
    cui_draw_command_v2 *commands;
    cui_core_background_owner *owners;
    uint32_t *map;
    void *background_storage;
    size_t command_capacity, owner_capacity, owner_count;
    size_t command_limit, owner_limit;
    uint64_t features;
} cui_core_v2;
struct cui_context {
    cui_core_v2 *v2;
    bool frame_v2, v2_failed;
    cui_core_numeric_state *numeric;
    bool numeric_snapshot_ready, numeric_frame_invalid;
    void *ordered_data;
    size_t ordered_bytes;
    cui_id ordered_roots[CUI_ORDERED_INPUT_MAX], previous_ordered_roots[CUI_ORDERED_INPUT_MAX],
        retired_ordered_roots[CUI_ORDERED_INPUT_MAX];
    size_t ordered_count, previous_ordered_count, retired_ordered_count;
    bool ordered_frame, ordered_observing;
    size_t ordered_queued_tab;
    cui_core_ordered_tab ordered_tab_result;
    const cui_core_scroll_layout_header *scroll_layout;
    cui_core_reveal *scroll_reveal;
    bool scroll_reveal_marked;
    cui_core_scroll_x *scroll_x;
    uint64_t scroll_x_ready_frame;
    int tab_path[32];
    size_t tab_depth;
    cui_core_focus_scope focus_scopes[CUI_CORE_STACK_MAX],
        previous_focus_scopes[CUI_CORE_STACK_MAX];
    size_t focus_stack[CUI_CORE_STACK_MAX], focus_depth, focus_scope_count,
        previous_focus_scope_count, top_modal, previous_top_modal, top_focus_trap,
        previous_top_focus_trap, semantic_modal;
    size_t *semantic_scopes, *previous_semantic_scopes;
    cui_scroll_gesture *scroll_gestures, *previous_scroll_gestures;
    Clay_Context *clay;
    void *arena;
    Clay__ScrollContainerDataInternal *clip_containers;
    cui_config config;
    cui_platform edit_clipboard;
    cui_text_line_baseline_fn text_line_baseline;
    cui_core_text_source *text_sources;
    size_t text_source_count;
    cui_core_text_style *text_styles;
    size_t text_style_count, text_style_capacity;
    uint64_t text_metrics_revision;
    cui_draw_command *commands;
    size_t count;
    cui_core_prepaint *prepaints;
    cui_core_geometry *geometry;
    cui_draw_command *prepaint_commands;
    bool *prepaint_deferred;
    size_t prepaint_count, prepaint_reserved;
    bool prepainting, prepaint_failed, prepaint_capacity;
    cui_prepaint_writer *prepaint_writer;
    cui_core_box_node *nodes;
    cui_core_bounds_track *bounds_tracks;
    size_t bounds_track_count;
    cui_core_width_height *width_heights;
    cui_core_vertical_fit *vertical_fits;
    cui_core_fitted_scroll_y *fitted_scroll_y;
    cui_core_collapsed_height *collapsed_heights;
    size_t *semantic_nodes, *previous_parents;
    size_t node_count, node_stack[CUI_CORE_STACK_MAX];
    bool ambiguous_box_ids;
    cui_rect *previous_hits;
    int16_t *previous_layers;
    uint64_t *previous_order;
    uint32_t paint_root_count;
    cui_semantic *semantics, *previous;
    cui_str *semantic_text_values;
    unsigned *semantic_column_spans;
    cui_id *semantic_active_options;
    uint8_t *semantic_control_flags;
    bool semantic_snapshot_ready, body_focus_revealed, frame_callback_borrowed;
    size_t semantic_count, previous_count;
    cui_core_hover_cache hover;
    uint32_t *box_ids;
    cui_id *activations;
    size_t activation_count;
    cui_event queued[CUI_CORE_EVENT_MAX], events[CUI_CORE_DISPATCH_MAX];
    uint64_t queued_host_text[(CUI_CORE_EVENT_MAX + 63) / 64];
    size_t queued_count, event_count;
    char *queued_text[CUI_CORE_EVENT_MAX], *frame_text[CUI_CORE_EVENT_MAX];
    size_t queued_text_bytes;
    bool event_consumed[CUI_CORE_DISPATCH_MAX];
    bool event_scroll_attempted[CUI_CORE_DISPATCH_MAX];
    unsigned char event_gesture_contacts[CUI_CORE_DISPATCH_MAX];
    cui_id event_targets[CUI_CORE_DISPATCH_MAX], event_activations[CUI_CORE_DISPATCH_MAX];
    cui_id event_touch_owners[CUI_CORE_DISPATCH_MAX];
    cui_id event_accepted_activations[CUI_CORE_DISPATCH_MAX];
    cui_id event_previous_focus[CUI_CORE_DISPATCH_MAX];
    size_t event_activation_slots[CUI_CORE_DISPATCH_MAX];
    size_t event_origin[CUI_CORE_DISPATCH_MAX], release_down_origin[CUI_CORE_EVENT_MAX];
    uint64_t release_slot_generation[CUI_CORE_EVENT_MAX], release_down_frame[CUI_CORE_EVENT_MAX];
    uint64_t focus_generation, release_pending_frame;
    cui_id release_pending_target;
    uint64_t release_pending_generation;
    size_t release_pending_origin;
    bool release_pending, release_generation_exhausted;
    cui_activation_snapshot activation_snapshots[CUI_CORE_EVENT_MAX];
    cui_pointer_activation_sample capture_start;
    bool capture_start_valid;
    struct {
        cui_id viewport, routed_row, routed_viewport;
        cui_cursor cursor;
        bool renewed;
    } virtual_capture;
    uint64_t scopes[CUI_CORE_STACK_MAX];
    size_t scope_count;
    bool opened[CUI_CORE_STACK_MAX];
    size_t depth, overflow_depth, element_count;
    char *strings;
    size_t string_used;
    cui_id focus, capture, space_capture;
    float pointer_x, pointer_y, dt;
    bool pointer_position_known, pointer_present;
    cui_pointer_type pointer_source;
    uint64_t pointer_contact, pointer_device;
    struct {
        uint64_t id, device;
        float x, y, start_x, start_y;
        cui_id owner, viewport;
        bool active, primary, dragging, blocked;
    } contacts[16];
    double frame_time, redraw_delay;
    uint64_t frame_sequence;
    struct {
        cui_id owner;
        uint64_t frame, focus;
        cui_edit_caret_activity activity;
        double started;
        bool reduced, suspended, visible;
    } edit_caret;
    size_t measuring_depth;
    bool resolving_layout, layout_failed;
    cui_id text_input_owner, composition_owner;
    cui_id text_input_focus, ordered_text_segment;
    uint64_t text_input_focus_generation;
    bool ordered_text_changed;
    cui_rect text_input_bounds;
    cui_text_input_state text_input_state;
    cui_text_input_value_v1 text_input_value;
    char *text_input_value_buffer;
    size_t text_input_value_capacity;
    size_t *text_input_lines;
    size_t text_input_line_count, text_input_line_capacity;
    cui_id text_input_value_owner;
    uint64_t text_input_value_focus_generation;
    cui_core_text_input_row *text_input_rows;
    size_t text_input_row_count, text_input_row_capacity;
    bool text_input_exhausted, text_input_value_replaceable;
    cui_id text_geometry_ime_owner;
    cui_rect text_geometry_ime_bounds;
    float text_geometry_ime_height;
    bool reduced_motion;
    cui_core_resource *resources;
    size_t resource_bytes;
    cui_diagnostic first_diagnostic, latest_diagnostic;
    cui_diagnostic_fn diagnostic_callback;
    void *diagnostic_user;
    bool reporting_diagnostic, layout_debug, layout_debug_ready;
    cui_error error;
    bool in_frame, focus_visible, dirty;
    cui_text_defaults_v2 text_defaults[CUI_CORE_STACK_MAX];
    cui_id submitted_focus_request;
    cui_id subtree_focus_source, subtree_focus_fallback;
    cui_id previous_focus_lookup;
    size_t previous_focus_lookup_index;
};
#if defined(__cplusplus)
static thread_local cui_context *cui_core_paint_context;
#elif defined(_MSC_VER)
static __declspec(thread) cui_context *cui_core_paint_context;
#else
static _Thread_local cui_context *cui_core_paint_context;
#endif
static bool cui_core_pointer_available(const cui_context *ui) {
    return ui && ui->pointer_position_known && ui->pointer_present && isfinite(ui->pointer_x) &&
           isfinite(ui->pointer_y);
}
static bool cui_core_layout_only(const cui_context *ui) {
    return ui && ui->in_frame && ui->depth && !ui->overflow_depth && ui->opened[ui->depth - 1] &&
           ui->nodes[ui->node_stack[ui->depth - 1]].layout_only;
}
static bool cui_core_inert(const cui_context *ui) {
    return ui && ui->in_frame && ui->depth && !ui->overflow_depth && ui->opened[ui->depth - 1] &&
           ui->nodes[ui->node_stack[ui->depth - 1]].inert;
}
void cui_report_diagnostic(cui_context *ui, const cui_diagnostic *source) {
    if (!ui || !source || source->error == CUI_OK || ui->reporting_diagnostic)
        return;
    cui_diagnostic d = *source;
    d.operation[CUI_DIAGNOSTIC_OPERATION_MAX - 1] = 0;
    d.message[CUI_DIAGNOSTIC_MESSAGE_MAX - 1] = 0;
    d.subsystem[CUI_DIAGNOSTIC_SUBSYSTEM_MAX - 1] = 0;
    d.frame_sequence = ui->frame_sequence;
    if (!d.message[0]) {
        const char *message =
            d.detail == CUI_DIAGNOSTIC_ZERO_ID  ? "This operation requires a nonzero ID"
            : d.error == CUI_ERROR_CAPACITY     ? "Capacity exceeded"
            : d.error == CUI_ERROR_DUPLICATE_ID ? "Duplicate element identity"
            : d.error == CUI_ERROR_LIFECYCLE    ? "Invalid operation or unbalanced scope"
            : d.error == CUI_ERROR_LAYOUT       ? "Layout resolution failed"
                                                : "Invalid action";
        snprintf(d.message, sizeof d.message, "%s", message);
    }
    if (!d.subsystem[0])
        snprintf(d.subsystem, sizeof d.subsystem, "%s", "core");
    d.path_count = 0;
    d.path_truncated = ui->depth > CUI_DIAGNOSTIC_PATH_MAX || ui->overflow_depth != 0;
    for (size_t i = 0; i < ui->depth && i < CUI_DIAGNOSTIC_PATH_MAX; ++i) {
        d.path[d.path_count++] = ui->opened[i] ? ui->nodes[ui->node_stack[i]].id : 0;
    }
    if (ui->prepainting) {
        ui->prepaint_failed = true;
        if (d.error == CUI_ERROR_CAPACITY)
            ui->prepaint_capacity = true;
    }
    if (ui->error == CUI_OK) {
        ui->error = d.error;
        ui->first_diagnostic = d;
    }
    if (ui->in_frame && d.error != CUI_OK) {
        ui->numeric_snapshot_ready = false;
        ui->numeric_frame_invalid = true;
    }
    ui->latest_diagnostic = d;
    if (ui->diagnostic_callback) {
        ui->reporting_diagnostic = true;
        ui->diagnostic_callback(ui->diagnostic_user, &d);
        ui->reporting_diagnostic = false;
    }
}
static void cui_core_fail_at(cui_context *ui, cui_error error, const char *operation) {
    cui_diagnostic d = {.error = error, .detail = (cui_diagnostic_detail)error};
    snprintf(d.operation, sizeof d.operation, "%s", operation);
    cui_report_diagnostic(ui, &d);
}
#define cui_core_fail(ui, error) cui_core_fail_at((ui), (error), __func__)
static void cui_core_detail(cui_context *ui, cui_error error, cui_diagnostic_detail detail,
                            const char *operation, cui_id id, size_t used, size_t requested,
                            size_t limit) {
    cui_diagnostic d = {.error = error,
                        .detail = detail,
                        .id = id,
                        .used = used,
                        .requested = requested,
                        .limit = limit};
    snprintf(d.operation, sizeof d.operation, "%s", operation);
    if (detail == CUI_DIAGNOSTIC_BOX_DEPTH || detail == CUI_DIAGNOSTIC_ELEMENTS)
        snprintf(d.subsystem, sizeof d.subsystem, "%s",
                 detail == CUI_DIAGNOSTIC_BOX_DEPTH ? "box stack" : "box elements");
    if (detail == CUI_DIAGNOSTIC_ZERO_ID)
        snprintf(d.message, sizeof d.message, "%s", "This operation requires a nonzero ID");
    cui_report_diagnostic(ui, &d);
}
static void cui_core_capacity_at(cui_context *ui, const char *subsystem, const char *operation,
                                 cui_id id, size_t used, size_t requested, size_t limit) {
    cui_diagnostic d = {.error = CUI_ERROR_CAPACITY,
                        .detail = CUI_DIAGNOSTIC_CAPACITY,
                        .id = id,
                        .used = used,
                        .requested = requested,
                        .limit = limit};
    snprintf(d.operation, sizeof d.operation, "%s", operation);
    snprintf(d.subsystem, sizeof d.subsystem, "%s", subsystem);
    snprintf(d.message, sizeof d.message, "%s capacity exceeded", subsystem);
    cui_report_diagnostic(ui, &d);
}
#define cui_core_capacity(ui, subsystem, id, used, requested, limit)                               \
    cui_core_capacity_at((ui), (subsystem), __func__, (id), (used), (requested), (limit))
static void cui_core_select_context(cui_context *ui) {
    Clay_SetCurrentContext(ui->clay);
}
static void cui_core_clear_capture(cui_context *ui) {
    ui->capture = 0;
    ui->capture_start_valid = false;
    ui->virtual_capture.viewport = 0;
    ui->virtual_capture.renewed = false;
}
static bool cui_core_mutation(cui_context *ui) {
    if (ui && (ui->reporting_diagnostic || ui->ordered_observing))
        return false;
    if (cui_core_paint_context) {
        cui_core_fail(cui_core_paint_context, CUI_ERROR_LIFECYCLE);
        return false;
    }
    if (ui && (ui->prepainting || ui->measuring_depth)) {
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        return false;
    }
    return true;
}
static bool cui_core_lifecycle_unborrowed(cui_context *ui) {
    if (ui && ui->frame_callback_borrowed) {
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        return false;
    }
    return true;
}
void cui_core_borrow_frame_for_callback(cui_context *ui, bool borrowed) {
    ui->frame_callback_borrowed = borrowed;
}
static bool cui_core_active(cui_context *ui) {
    if (!ui)
        return false;
    if (!cui_core_mutation(ui))
        return false;
    if (!ui->in_frame) {
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        return false;
    }
    cui_core_select_context(ui);
    return true;
}
static bool cui_core_text_style_valid(cui_text_style style) {
    return style.weight >= CUI_TEXT_WEIGHT_NORMAL && style.weight < CUI_TEXT_WEIGHT_COUNT &&
           isfinite(style.letter_spacing);
}
uint32_t cui_text_capabilities(const cui_context *ui) {
    return ui && ui->config.measure_styled && ui->config.text_geometry_line
               ? ui->config.text_capabilities
               : 0;
}
static bool cui_core_tracking_supported(const cui_context *ui, cui_text_style style) {
    return style.letter_spacing == 0 ||
           (ui && (ui->config.text_capabilities & CUI_TEXT_CAP_LETTER_SPACING) &&
            ui->config.measure_styled && ui->config.text_geometry_line);
}
cui_size cui_measure_text_ex(cui_context *ui, cui_str text, float size, cui_text_style style) {
    if (!ui || (!text.data && text.length) || !isfinite(size) || size <= 0 ||
        !cui_core_text_style_valid(style) || !cui_core_tracking_supported(ui, style))
        return (cui_size){0};
    size = fminf(size, 65535);
    ++ui->measuring_depth;
    cui_size result = ui->config.measure_styled
                          ? ui->config.measure_styled(ui->config.measure_user, text, size, style)
                      : ui->config.measure ? ui->config.measure(ui->config.measure_user, text, size)
                                           : (cui_size){text.length * size * .6f, size * 1.3f};
    --ui->measuring_depth;
    if (!isfinite(result.width) || !isfinite(result.height) || result.width < 0 ||
        result.height < 0)
        return (cui_size){0};
    return result;
}
static bool cui_core_text_scalar(cui_str text, size_t *offset, uint32_t *out) {
    size_t i = *offset;
    if (!text.data || i >= text.length)
        return false;
    uint32_t c = (unsigned char)text.data[i++], minimum = 0;
    unsigned extra = 0;
    if (c >= 0xc2 && c <= 0xdf) {
        c &= 31;
        extra = 1;
        minimum = 0x80;
    } else if (c >= 0xe0 && c <= 0xef) {
        c &= 15;
        extra = 2;
        minimum = 0x800;
    } else if (c >= 0xf0 && c <= 0xf4) {
        c &= 7;
        extra = 3;
        minimum = 0x10000;
    } else if (c >= 0x80)
        return false;
    if (extra > text.length - i)
        return false;
    while (extra--) {
        unsigned b = (unsigned char)text.data[i++];
        if ((b & 0xc0) != 0x80)
            return false;
        c = (c << 6) | (b & 63);
    }
    if (c < minimum || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
        return false;
    *offset = i;
    *out = c;
    return true;
}
static unsigned cui_core_bidi_strong_direction(uint32_t scalar) {
    const uint32_t key = (scalar << 2) | 3u;
    size_t begin = 0, end = sizeof cui_core_bidi_transitions / sizeof cui_core_bidi_transitions[0];
    while (end - begin > 1) {
        const size_t middle = begin + (end - begin) / 2;
        if (cui_core_bidi_transitions[middle] <= key)
            begin = middle;
        else
            end = middle;
    }
    return cui_core_bidi_transitions[begin] & 3u;
}
size_t cui_core_text_paragraph_end(cui_str text, size_t from, size_t *next, bool *directional) {
    size_t offset = from;
    *directional = false;
    for (size_t start = offset; start < text.length; start = offset) {
        uint32_t cp;
        if (!cui_core_text_scalar(text, &offset, &cp))
            break;
        if (cui_text_paragraph_separator(cp)) {
            *next = offset;
            return start;
        }
        if (!*directional && cp >= 0x80)
            *directional = (cp >= 0x202a && cp <= 0x202e) || (cp >= 0x2066 && cp <= 0x2069) ||
                           cui_core_bidi_strong_direction(cp) == 2;
    }
    *next = text.length;
    return text.length;
}
/* UAX #9 P2/P3, using the validated text of one hard paragraph. */
bool cui_core_paragraph_rtl(cui_str paragraph) {
    size_t offset = 0, isolate_depth = 0;
    uint32_t cp;
    while (cui_core_text_scalar(paragraph, &offset, &cp)) {
        if (cp >= 0x2066 && cp <= 0x2068)
            ++isolate_depth;
        else if (cp == 0x2069 && isolate_depth)
            --isolate_depth;
        else if (!isolate_depth) {
            const unsigned direction = cui_core_bidi_strong_direction(cp);
            if (direction)
                return direction == 2;
        }
    }
    return false;
}
bool cui_core_first_visual_line(cui_str text, cui_str *line, cui_str *first_paragraph) {
    if ((!text.data && text.length) || text.length > INT32_MAX)
        return false;
    size_t end = text.length, paragraph_end = text.length, offset = 0;
    while (offset < text.length) {
        const size_t start = offset;
        uint32_t cp;
        if (!cui_core_text_scalar(text, &offset, &cp))
            return false;
        if (end == text.length && cui_text_line_separator(cp))
            end = start;
        if (first_paragraph && paragraph_end == text.length && cui_text_paragraph_separator(cp))
            paragraph_end = start;
    }
    *line = (cui_str){text.data, end};
    if (first_paragraph)
        *first_paragraph = (cui_str){text.data, paragraph_end};
    return true;
}
bool cui_text_line_source_valid(cui_text_line_source source) {
    if ((!source.paragraph.data && source.paragraph.length) ||
        source.byte_start > source.byte_end || source.byte_end > source.paragraph.length)
        return false;
    bool start = source.byte_start == 0, end = source.byte_end == 0;
    size_t offset = 0;
    uint32_t cp;
    while (offset < source.paragraph.length) {
        if (!cui_core_text_scalar(source.paragraph, &offset, &cp) ||
            cui_text_paragraph_separator(cp))
            return false;
        start |= offset == source.byte_start;
        end |= offset == source.byte_end;
    }
    return start && end;
}
bool cui_frame_active(const cui_context *ui) {
    return ui && ui->in_frame;
}
bool cui_has_text_geometry_line(const cui_context *ui) {
    return ui && (ui->config.text_geometry_line || ui->config.text_geometry);
}
cui_text_layout_status cui_get_text_geometry_line(cui_context *ui, cui_text_line_source source,
                                                  float size, cui_text_style style,
                                                  cui_text_geometry *out) {
    if (!ui || !out || !cui_text_line_source_valid(source) || !isfinite(size) || size <= 0 ||
        !cui_core_text_style_valid(style))
        return CUI_TEXT_LAYOUT_INVALID;
    if (!cui_core_tracking_supported(ui, style))
        return CUI_TEXT_LAYOUT_UNAVAILABLE;
    if (!ui->config.text_geometry_line) {
        if (source.byte_start == 0 && source.byte_end == source.paragraph.length)
            return cui_get_text_geometry(ui, source.paragraph, size, style, out);
        return CUI_TEXT_LAYOUT_UNAVAILABLE;
    }
    cui_text_geometry result = {0};
    ++ui->measuring_depth;
    cui_text_layout_status status = ui->config.text_geometry_line(
        ui->config.measure_user, source, fminf(size, 65535), style, &result);
    --ui->measuring_depth;
    if (status != CUI_TEXT_LAYOUT_OK) {
        cui_release_text_geometry(&result);
        return status;
    }
    if (!result.ops || !result.ops->carets || !result.ops->hit_test || !result.ops->selection ||
        !result.ops->release || !isfinite(result.width) || !isfinite(result.height) ||
        result.width < 0 || result.height < 0 || result.byte_length != source.paragraph.length) {
        cui_release_text_geometry(&result);
        return CUI_TEXT_LAYOUT_INVALID;
    }
    *out = result;
    return CUI_TEXT_LAYOUT_OK;
}
bool cui_has_text_geometry(const cui_context *ui) {
    return ui && ui->config.text_geometry;
}
void cui_release_text_geometry(cui_text_geometry *geometry) {
    if (geometry && geometry->ops && geometry->ops->release)
        geometry->ops->release(geometry->session);
    if (geometry)
        *geometry = (cui_text_geometry){0};
}
cui_text_layout_status cui_get_text_geometry(cui_context *ui, cui_str text, float size,
                                             cui_text_style style, cui_text_geometry *out) {
    if (!ui || !out || (!text.data && text.length) || !isfinite(size) || size <= 0 ||
        !cui_core_text_style_valid(style))
        return CUI_TEXT_LAYOUT_INVALID;
    if (!cui_core_tracking_supported(ui, style))
        return CUI_TEXT_LAYOUT_UNAVAILABLE;
    if (!ui->config.text_geometry)
        return CUI_TEXT_LAYOUT_UNAVAILABLE;
    cui_text_geometry result = {0};
    ++ui->measuring_depth;
    cui_text_layout_status status =
        ui->config.text_geometry(ui->config.measure_user, text, fminf(size, 65535), style, &result);
    --ui->measuring_depth;
    if (status != CUI_TEXT_LAYOUT_OK) {
        cui_release_text_geometry(&result);
        return status;
    }
    if (!result.ops || !result.ops->carets || !result.ops->hit_test || !result.ops->selection ||
        !result.ops->release || !isfinite(result.width) || !isfinite(result.height) ||
        result.width < 0 || result.height < 0 || result.byte_length != text.length) {
        cui_release_text_geometry(&result);
        return CUI_TEXT_LAYOUT_INVALID;
    }
    *out = result;
    return CUI_TEXT_LAYOUT_OK;
}
bool cui_measure_font_metrics(cui_context *ui, float size, cui_text_style style,
                              cui_font_metrics *out) {
    if (!ui || !out || !ui->config.font_metrics || !isfinite(size) || size <= 0 ||
        !cui_core_text_style_valid(style))
        return false;
    cui_font_metrics result = {0};
    ++ui->measuring_depth;
    bool measured =
        ui->config.font_metrics(ui->config.measure_user, fminf(size, 65535), style, &result);
    --ui->measuring_depth;
    if (!measured || !isfinite(result.ascent) || !isfinite(result.descent) ||
        !isfinite(result.line_height) || result.ascent < 0 || result.descent < 0 ||
        result.line_height <= 0 || result.ascent + result.descent <= 0 ||
        !isfinite(result.ascent + result.descent))
        return false;
    *out = result;
    return true;
}
bool cui_set_text_line_baseline_provider(cui_context *ui, cui_text_line_baseline_fn provider) {
    if (!cui_core_mutation(ui) || !ui || ui->in_frame)
        return false;
    if (ui->text_line_baseline != provider) {
        ui->text_line_baseline = provider;
        cui_invalidate(ui);
    }
    return true;
}
bool cui_measure_text_line_baseline(cui_context *ui, cui_str text, float size, float line_height,
                                    cui_text_style style, float *out) {
    if (!ui || !out || !ui->text_line_baseline || !text.data || !text.length ||
        text.length > 65536 || !isfinite(size) || size <= 0 || size > 65535 ||
        !isfinite(line_height) || line_height < 0 || line_height > 65535 ||
        !cui_core_text_style_valid(style) || !cui_core_tracking_supported(ui, style))
        return false;
    size_t offset = 0;
    while (offset < text.length) {
        uint32_t cp;
        if (!cui_core_text_scalar(text, &offset, &cp) || cui_text_line_separator(cp))
            return false;
    }
    float baseline = 0;
    ++ui->measuring_depth;
    bool measured =
        ui->text_line_baseline(ui->config.measure_user, text, size, line_height, style, &baseline);
    --ui->measuring_depth;
    if (!measured || !isfinite(baseline) || fabsf(baseline) > 10000000)
        return false;
    *out = baseline;
    return true;
}
cui_size cui_measure_text(cui_context *ui, cui_str text, float size) {
    return cui_measure_text_ex(ui, text, size, (cui_text_style){0});
}
void cui_text_metrics_changed(cui_context *ui) {
    if (!cui_core_mutation(ui))
        return;
    if (!ui || ui->in_frame)
        return;
    cui_core_select_context(ui);
    Clay_ResetMeasureTextCache();
    if (++ui->text_metrics_revision == 0)
        ui->text_metrics_revision = 1;
    cui_invalidate(ui);
}
uint64_t cui_text_metrics_revision(const cui_context *ui) {
    return ui ? ui->text_metrics_revision : 0;
}
static Clay_Dimensions cui_core_measure(Clay_StringSlice s, Clay_TextElementConfig *c, void *u) {
    cui_context *ui = u;
    cui_core_text_style style = c->fontId && c->fontId <= ui->text_style_count
                                    ? ui->text_styles[c->fontId - 1]
                                    : (cui_core_text_style){c->fontSize, 0, {0}};
    cui_size z =
        cui_measure_text_ex(ui, (cui_str){s.chars, (size_t)s.length}, style.size, style.style);
    return (Clay_Dimensions){z.width, style.line_height > 0 ? style.line_height : z.height};
}

static void cui_core_clay_error(Clay_ErrorData e) {
    cui_error kind = CUI_ERROR_LAYOUT;
    if (e.errorType == CLAY_ERROR_TYPE_DUPLICATE_ID)
        kind = CUI_ERROR_DUPLICATE_ID;
    if (e.errorType == CLAY_ERROR_TYPE_ELEMENTS_CAPACITY_EXCEEDED ||
        e.errorType == CLAY_ERROR_TYPE_ARENA_CAPACITY_EXCEEDED ||
        e.errorType == CLAY_ERROR_TYPE_TEXT_MEASUREMENT_CAPACITY_EXCEEDED ||
        e.errorType == CLAY_ERROR_TYPE_HASH_MAP_CAPACITY_EXCEEDED)
        kind = CUI_ERROR_CAPACITY;
    cui_diagnostic d = {.error = kind, .detail = (cui_diagnostic_detail)kind};
    snprintf(d.operation, sizeof d.operation, "%s", __func__);
    const char *subsystem =
        e.errorType == CLAY_ERROR_TYPE_ELEMENTS_CAPACITY_EXCEEDED ? "layout elements"
        : e.errorType == CLAY_ERROR_TYPE_ARENA_CAPACITY_EXCEEDED  ? "layout arena"
        : e.errorType == CLAY_ERROR_TYPE_TEXT_MEASUREMENT_CAPACITY_EXCEEDED
            ? "text measurement cache"
        : e.errorType == CLAY_ERROR_TYPE_HASH_MAP_CAPACITY_EXCEEDED ? "layout hash map"
                                                                    : "layout engine";
    snprintf(d.subsystem, sizeof d.subsystem, "%s", subsystem);
    if (e.errorText.chars && e.errorText.length > 0) {
        size_t length = (size_t)e.errorText.length;
        if (length >= sizeof d.message)
            length = sizeof d.message - 1;
        memcpy(d.message, e.errorText.chars, length);
        d.message[length] = 0;
    }
    cui_report_diagnostic(e.userData, &d);
}
cui_str cui_string(const char *s) {
    return (cui_str){s, s ? strlen(s) : 0};
}
static float cui_core_linear_channel(uint8_t channel) {
    float x = channel / 255.0f;
    return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f);
}
static uint8_t cui_core_srgb_channel(float x) {
    x = x <= .0031308f ? 12.92f * x : 1.055f * powf(x, 1 / 2.4f) - .055f;
    return (uint8_t)lroundf(fmaxf(0, fminf(1, x)) * 255);
}
static void cui_core_color_lab(cui_color c, float lab[3]) {
    float r = cui_core_linear_channel(c.r), g = cui_core_linear_channel(c.g),
          b = cui_core_linear_channel(c.b);
    float l = cbrtf(.4122214708f * r + .5363325363f * g + .0514459929f * b),
          m = cbrtf(.2119034982f * r + .6806995451f * g + .1073969566f * b),
          s = cbrtf(.0883024619f * r + .2817188376f * g + .6299787005f * b);
    lab[0] = .2104542553f * l + .7936177850f * m - .0040720468f * s;
    lab[1] = 1.9779984951f * l - 2.4285922050f * m + .4505937099f * s;
    lab[2] = .0259040371f * l + .7827717662f * m - .8086757660f * s;
}
cui_color cui_color_mix_oklab(cui_color first, cui_color second, float amount) {
    if (!isfinite(amount) || amount <= 0)
        return first;
    if (amount >= 1)
        return second;
    float a = first.a * (1 - amount), b = second.a * amount, alpha = a + b;
    if (alpha <= 0)
        return (cui_color){0};
    float x[3], y[3];
    cui_core_color_lab(first, x);
    cui_core_color_lab(second, y);
    for (size_t i = 0; i < 3; i++)
        x[i] = (x[i] * a + y[i] * b) / alpha;
    float l = x[0] + .3963377774f * x[1] + .2158037573f * x[2],
          m = x[0] - .1055613458f * x[1] - .0638541728f * x[2],
          s = x[0] - .0894841775f * x[1] - 1.2914855480f * x[2];
    l = l * l * l;
    m = m * m * m;
    s = s * s * s;
    return (cui_color){
        cui_core_srgb_channel(4.0767416621f * l - 3.3077115913f * m + .2309699292f * s),
        cui_core_srgb_channel(-1.2684380046f * l + 2.6097574011f * m - .3413193965f * s),
        cui_core_srgb_channel(-.0041960863f * l - .7034186147f * m + 1.7076147010f * s),
        (uint8_t)lroundf(alpha)};
}

cui_context *cui_create(cui_config config) {
    if (cui_core_paint_context) {
        cui_core_fail(cui_core_paint_context, CUI_ERROR_LIFECYCLE);
        return NULL;
    }
    cui_context *ui = calloc(1, sizeof(*ui));
    if (!ui)
        return NULL;
    if (!config.max_elements)
        config.max_elements = 4096;
    if (!config.max_commands)
        config.max_commands = 8192;
    if (!config.frame_bytes)
        config.frame_bytes = 262144;
    if (!config.max_resources)
        config.max_resources = 128;
    if (!config.resource_bytes)
        config.resource_bytes = 1024 * 1024;
    /* Clay reports arena sizes through uint32_t, so retain a conservative
       supported element ceiling before its sizing or any allocations. */
    if (config.max_resources > 1000000 || config.resource_bytes > (size_t)PTRDIFF_MAX ||
        config.max_resources > SIZE_MAX / sizeof(cui_core_resource) ||
        config.frame_bytes > (size_t)PTRDIFF_MAX || config.max_elements > 1000000 ||
        config.max_commands > (size_t)PTRDIFF_MAX / sizeof(cui_draw_command) ||
        config.max_elements > SIZE_MAX / sizeof(cui_semantic) ||
        config.max_elements > SIZE_MAX / sizeof(cui_id) ||
        config.max_elements > SIZE_MAX / sizeof(cui_core_box_node) ||
        config.max_elements > SIZE_MAX / sizeof(cui_core_prepaint) ||
        config.max_elements > SIZE_MAX / sizeof(cui_core_geometry) ||
        config.max_elements > SIZE_MAX / sizeof(size_t) ||
        config.max_elements > SIZE_MAX / sizeof(cui_rect) ||
        config.max_elements > SIZE_MAX / sizeof(cui_core_bounds_track) ||
        config.max_elements > SIZE_MAX / sizeof(Clay__ScrollContainerDataInternal)) {
        free(ui);
        return NULL;
    }
    if (!config.event_text_bytes)
        config.event_text_bytes = 65536;
    ui->config = config;
    ui->text_metrics_revision = 1;
    ui->dirty = true;
    ui->top_modal = ui->previous_top_modal = SIZE_MAX;
    ui->top_focus_trap = ui->previous_top_focus_trap = SIZE_MAX;
    ui->text_style_capacity = config.max_elements > 32767 ? 65535 : config.max_elements * 2;
    ui->text_sources = calloc(config.max_elements, sizeof(*ui->text_sources));
    ui->text_styles = calloc(ui->text_style_capacity, sizeof(*ui->text_styles));
    ui->resources = calloc(config.max_resources, sizeof(*ui->resources));
    ui->commands = calloc(config.max_commands, sizeof(*ui->commands));
    ui->prepaints = calloc(config.max_elements, sizeof(*ui->prepaints));
    ui->geometry = calloc(config.max_elements, sizeof(*ui->geometry));
    ui->prepaint_commands = calloc(config.max_commands, sizeof(*ui->prepaint_commands));
    ui->prepaint_deferred = calloc(config.max_commands, sizeof(*ui->prepaint_deferred));
    ui->semantics = calloc(config.max_elements, sizeof(*ui->semantics));
    ui->previous = calloc(config.max_elements, sizeof(*ui->previous));
    ui->box_ids = calloc(2 * config.max_elements, sizeof(*ui->box_ids));
    ui->activations = calloc(CUI_CORE_EVENT_MAX, sizeof(*ui->activations));
    ui->semantic_scopes = calloc(config.max_elements, sizeof(*ui->semantic_scopes));
    ui->previous_semantic_scopes =
        calloc(config.max_elements, sizeof(*ui->previous_semantic_scopes));
    ui->scroll_gestures = calloc(config.max_elements, sizeof(*ui->scroll_gestures));
    ui->previous_scroll_gestures =
        calloc(config.max_elements, sizeof(*ui->previous_scroll_gestures));
    ui->strings = malloc(config.frame_bytes);
    ui->clip_containers = calloc(config.max_elements, sizeof(*ui->clip_containers));
    ui->nodes = calloc(config.max_elements, sizeof(*ui->nodes));
    ui->bounds_tracks = calloc(config.max_elements, sizeof(*ui->bounds_tracks));
    ui->semantic_nodes = calloc(config.max_elements, sizeof(*ui->semantic_nodes));
    ui->previous_parents = calloc(config.max_elements, sizeof(*ui->previous_parents));
    ui->previous_hits = calloc(config.max_elements, sizeof(*ui->previous_hits));
    ui->previous_layers = calloc(config.max_elements, sizeof(*ui->previous_layers));
    ui->previous_order = calloc(config.max_elements, sizeof(*ui->previous_order));
    Clay_Context *saved = Clay_GetCurrentContext();
    Clay_SetCurrentContext(NULL);
    /* Clay's ID map retains the prior layout until EndLayout retires old IDs.
     * Reserve both generations while CUI's own limits bound current elements. */
    Clay_SetMaxElementCount((int32_t)(config.max_elements * 2 + 32));
    size_t n = Clay_MinMemorySize();
    ui->arena = malloc(n);
    if (!ui->prepaints || !ui->geometry || !ui->prepaint_commands || !ui->prepaint_deferred ||
        !ui->text_sources || !ui->resources || !ui->text_styles || !ui->commands ||
        !ui->semantics || !ui->previous || !ui->box_ids || !ui->activations ||
        !ui->semantic_scopes || !ui->previous_semantic_scopes || !ui->scroll_gestures ||
        !ui->previous_scroll_gestures || !ui->strings || !ui->nodes || !ui->semantic_nodes ||
        !ui->previous_parents || !ui->previous_hits || !ui->bounds_tracks || !ui->previous_layers ||
        !ui->previous_order || !ui->clip_containers || !ui->arena) {
        Clay_SetCurrentContext(saved);
        cui_destroy(ui);
        return NULL;
    }
    ui->clay = Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(n, ui->arena),
                               (Clay_Dimensions){config.width, config.height},
                               (Clay_ErrorHandler){cui_core_clay_error, ui});
    if (ui->clay) {
        /* The pinned Clay version defaults to only 100 scroll/clip containers.
         * Replace its private array with bounded context-owned storage so clip
         * capacity obeys CUI's configured element budget. */
        ui->clay->scrollContainerDatas = (Clay__ScrollContainerDataInternalArray){
            .capacity = (int32_t)config.max_elements, .internalArray = ui->clip_containers};
        Clay_SetMeasureTextFunction(cui_core_measure, ui);
    }
    Clay_SetCurrentContext(saved);
    if (!ui->clay || ui->error) {
        cui_destroy(ui);
        return NULL;
    }
    return ui;
}
void cui_destroy(cui_context *ui) {
    if (!cui_core_mutation(ui) || !cui_core_lifecycle_unborrowed(ui))
        return;
    if (!ui)
        return;
    if (Clay_GetCurrentContext() == ui->clay)
        Clay_SetCurrentContext(NULL);
    if (ui->resources)
        for (size_t i = 0; i < ui->config.max_resources; ++i) {
            cui_core_resource *r = &ui->resources[i];
            if (r->payload && r->destroy)
                r->destroy(r->payload);
            free(r->payload);
        }
    for (size_t i = 0; i < CUI_CORE_EVENT_MAX; i++) {
        free(ui->queued_text[i]);
        free(ui->frame_text[i]);
    }
    if (ui->v2) {
        free(ui->v2->commands);
        free(ui->v2->background_storage);
        free(ui->v2);
    }
    free(ui->numeric);
    free(ui->scroll_gestures);
    free(ui->previous_scroll_gestures);
    free(ui->resources);
    free(ui->semantic_scopes);
    free(ui->previous_semantic_scopes);
    free(ui->text_sources);
    free(ui->text_styles);
    free(ui->nodes);
    free(ui->bounds_tracks);
    free(ui->semantic_nodes);
    free(ui->previous_parents);
    free(ui->previous_hits);
    free(ui->previous_layers);
    free(ui->previous_order);
    free(ui->prepaints);
    free(ui->geometry);
    free(ui->prepaint_commands);
    free(ui->prepaint_deferred);
    free(ui->commands);
    free(ui->semantics);
    free(ui->semantic_text_values);
    free(ui->semantic_column_spans);
    free(ui->semantic_active_options);
    free(ui->semantic_control_flags);
    free(ui->scroll_reveal);
    free(ui->text_input_value_buffer);
    free(ui->text_input_lines);
    free(ui->text_input_rows);
    free(ui->previous);
    free(ui->box_ids);
    free(ui->activations);
    free(ui->strings);
    free(ui->clip_containers);
    free(ui->ordered_data);
    free(ui->arena);
    free(ui);
}
static bool cui_core_inside(cui_rect r, float x, float y) {
    return r.w > 0 && r.h > 0 && x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}
static bool cui_core_focusable(const cui_semantic *s) {
    if (s->disabled || s->details.no_focus)
        return false;
    if (s->details.focusable)
        return true;
    switch (s->role) {
    case CUI_ROLE_BUTTON:
    case CUI_ROLE_LINK:
    case CUI_ROLE_CHECKBOX:
    case CUI_ROLE_SWITCH:
    case CUI_ROLE_RADIO:
    case CUI_ROLE_SCROLLBAR:
    case CUI_ROLE_SLIDER:
    case CUI_ROLE_TIME_INPUT:
    case CUI_ROLE_SPINBUTTON:
    case CUI_ROLE_TEXTBOX:
    case CUI_ROLE_TAB:
    case CUI_ROLE_OPTION:
    case CUI_ROLE_MENUITEM:
    case CUI_ROLE_MENUITEMCHECKBOX:
    case CUI_ROLE_MENUITEMRADIO:
    case CUI_ROLE_ROWHEADER:
    case CUI_ROLE_COLUMNHEADER:
    case CUI_ROLE_GRIDCELL:
    case CUI_ROLE_TREEITEM:
        return true;
    default:
        return false;
    }
}
static bool cui_core_scope_contains(const cui_core_focus_scope *scopes, size_t child,
                                    size_t ancestor) {
    if (ancestor == SIZE_MAX)
        return true;
    while (child != SIZE_MAX) {
        if (child == ancestor)
            return true;
        child = scopes[child].parent;
    }
    return false;
}
static size_t cui_core_resolve_semantic_modal(const cui_context *ui) {
    /* Choice popups can gate input while leaving their trigger relationship
     * available to assistive clients. Only a modal dialog confines that tree. */
    for (size_t scope = ui->top_modal; scope != SIZE_MAX; scope = ui->focus_scopes[scope].parent) {
        const cui_core_focus_scope *s = &ui->focus_scopes[scope];
        if (!s->modal)
            continue;
        for (size_t i = 0; i < ui->semantic_count; ++i)
            if (ui->semantic_scopes[i] == scope && ui->semantics[i].id == s->id &&
                (ui->semantics[i].role == CUI_ROLE_DIALOG ||
                 ui->semantics[i].role == CUI_ROLE_ALERTDIALOG))
                return scope;
    }
    return SIZE_MAX;
}
static bool cui_core_scope_passes_escape(const cui_core_focus_scope *scope, cui_id focus) {
    return scope->pass_escape || (scope->escape_self_only && scope->id != focus);
}
static bool cui_core_escape_owner(const cui_context *ui, size_t scope) {
    const cui_core_focus_scope *scopes = ui->previous_focus_scopes;
    return scopes[scope].active && !cui_core_scope_passes_escape(&scopes[scope], ui->focus) &&
           cui_core_scope_contains(scopes, scope, ui->previous_top_focus_trap);
}
static cui_id cui_core_escape_target(const cui_context *ui) {
    const cui_core_focus_scope *scopes = ui->previous_focus_scopes;
    size_t focused_scope = SIZE_MAX;
    if (ui->focus)
        for (size_t i = 0; i < ui->previous_count; i++)
            if (ui->previous[i].id == ui->focus) {
                focused_scope = ui->previous_semantic_scopes[i];
                break;
            }
    size_t owner = focused_scope;
    while (owner != SIZE_MAX && cui_core_scope_passes_escape(&scopes[owner], ui->focus))
        owner = scopes[owner].parent;

    if (ui->focus)
        for (size_t i = ui->previous_focus_scope_count; i > 0; i--) {
            size_t scope = i - 1;
            if (scopes[scope].escape_trigger == ui->focus && cui_core_escape_owner(ui, scope) &&
                cui_core_scope_contains(scopes, scope, owner))
                return scopes[scope].id;
        }
    if (owner != SIZE_MAX && cui_core_escape_owner(ui, owner))
        return scopes[owner].id;
    if (focused_scope == SIZE_MAX)
        for (size_t i = ui->previous_focus_scope_count; i > 0; i--)
            if (cui_core_escape_owner(ui, i - 1))
                return scopes[i - 1].id;
    return ui->focus;
}

static bool cui_core_ordered_retired(const cui_context *ui, cui_id id) {
    for (size_t i = 0; i < ui->retired_ordered_count; i++)
        if (ui->retired_ordered_roots[i] == id)
            return true;
    return false;
}
static bool cui_core_previous_allowed_in_scope(const cui_context *ui, size_t index, size_t scope) {
    const cui_semantic *s = &ui->previous[index];
    if (ui->retired_ordered_count && (cui_core_ordered_retired(ui, s->id) ||
                                      cui_core_ordered_retired(ui, s->details.focus_target)))
        return false;
    return cui_core_scope_contains(ui->previous_focus_scopes, ui->previous_semantic_scopes[index],
                                   scope);
}
static bool cui_core_previous_allowed(const cui_context *ui, size_t index) {
    return cui_core_previous_allowed_in_scope(ui, index, ui->previous_top_modal);
}
static bool cui_core_previous_keyboard_allowed(const cui_context *ui, size_t index) {
    return cui_core_previous_allowed_in_scope(ui, index, ui->previous_top_focus_trap);
}
static bool cui_core_previous_pointer_may_focus(const cui_context *ui, cui_id target) {
    if (ui->previous_top_focus_trap == ui->previous_top_modal)
        return true;
    for (size_t i = 0; target && i < ui->previous_count; i++)
        if (ui->previous[i].id == target)
            return cui_core_previous_keyboard_allowed(ui, i);
    return false;
}
bool cui_core_previous_pointer_region(const cui_context *ui, cui_id id) {
    for (size_t i = 0; i < ui->previous_count; ++i)
        if (ui->previous[i].id == id)
            return !ui->previous[i].disabled && cui_core_previous_allowed(ui, i) &&
                   ui->previous_hits[i].w > 0 && ui->previous_hits[i].h > 0;
    return false;
}
static cui_id cui_core_pointer_focus_target(cui_context *ui, size_t index) {
    const cui_semantic *s = &ui->previous[index];
    if (s->disabled || s->details.no_pointer_focus)
        return 0;
    if (!s->details.focus_target)
        return cui_core_focusable(s) ? s->id : 0;
    for (size_t i = 0; i < ui->previous_count; i++)
        if (ui->previous[i].id == s->details.focus_target && cui_core_focusable(&ui->previous[i]) &&
            cui_core_previous_allowed(ui, i))
            return ui->previous[i].id;
    return 0;
}
static bool cui_core_above(cui_context *ui, size_t candidate, size_t current) {
    return current == SIZE_MAX || ui->previous_layers[candidate] > ui->previous_layers[current] ||
           (ui->previous_layers[candidate] == ui->previous_layers[current] &&
            ui->previous_order[candidate] >= ui->previous_order[current]);
}
static cui_id cui_core_hit(cui_context *ui, float x, float y) {
    size_t hit = SIZE_MAX;
    for (size_t i = 0; i < ui->previous_count; i++)
        if ((ui->previous[i].details.blocks_pointer_activation ||
             cui_core_pointer_focus_target(ui, i) ||
             (!ui->previous[i].disabled && ui->previous[i].details.pointer_activatable)) &&
            cui_core_previous_allowed(ui, i) && cui_core_inside(ui->previous_hits[i], x, y) &&
            cui_core_above(ui, i, hit))
            hit = i;
    return hit == SIZE_MAX ? 0 : ui->previous[hit].id;
}
static bool cui_core_pointer_blocked(const cui_context *ui, cui_id hit) {
    for (size_t i = 0; hit && i < ui->previous_count; i++)
        if (ui->previous[i].id == hit)
            return ui->previous[i].details.blocks_pointer_activation;
    return false;
}
cui_cursor cui_pointer_cursor(cui_context *ui) {
    if (!ui)
        return CUI_CURSOR_DEFAULT;
    cui_id id = ui->capture;
    if (!id) {
        if (!cui_core_pointer_available(ui))
            return CUI_CURSOR_DEFAULT;
        size_t hit = SIZE_MAX;
        for (size_t i = 0; i < ui->previous_count; i++) {
            const cui_semantic *s = &ui->previous[i];
            if (!s->disabled && cui_core_previous_allowed(ui, i) &&
                (cui_core_focusable(s) || s->details.pointer_activatable ||
                 s->details.cursor != CUI_CURSOR_DEFAULT) &&
                cui_core_inside(ui->previous_hits[i], ui->pointer_x, ui->pointer_y) &&
                cui_core_above(ui, i, hit))
                hit = i;
        }
        if (hit != SIZE_MAX)
            id = ui->previous[hit].id;
    }
    for (size_t i = 0; i < ui->previous_count; i++) {
        const cui_semantic *s = &ui->previous[i];
        if (s->id == id && !s->disabled && cui_core_previous_allowed(ui, i) &&
            s->details.cursor >= CUI_CURSOR_DEFAULT && s->details.cursor <= CUI_CURSOR_HELP)
            return s->details.cursor;
    }
    return ui->virtual_capture.viewport ? ui->virtual_capture.cursor : CUI_CURSOR_DEFAULT;
}
static bool cui_core_previous_trap_panel(const cui_context *ui, size_t index) {
    size_t owner = ui->previous_semantic_scopes[index];
    const cui_semantic *node = &ui->previous[index];
    if (!node->details.blocks_pointer_activation || owner == SIZE_MAX)
        return false;
    const cui_core_focus_scope *scope = &ui->previous_focus_scopes[owner];
    return scope->trap_focus && scope->id == node->id;
}
static cui_id cui_core_scroll_hit(cui_context *ui, cui_event event, size_t from, bool gesture_probe,
                                  cui_id touch_owner_id) {
    cui_id hit = 0;
    size_t touch_owner = SIZE_MAX;
    if (event.pointer_type == CUI_POINTER_TOUCH) {
        for (size_t n = 0; n < ui->previous_count; n++)
            if (ui->previous[n].id == touch_owner_id && !ui->previous[n].disabled &&
                cui_core_previous_allowed(ui, n))
                touch_owner = n;
        if (touch_owner == SIZE_MAX)
            return 0;
    }
    int16_t layer = INT16_MIN, blocking_layer = INT16_MIN;
    for (size_t i = 0; i < ui->previous_count; ++i) {
        const cui_semantic *node = &ui->previous[i];
        if (!cui_core_previous_allowed(ui, i) ||
            !cui_core_inside(ui->previous_hits[i], event.x, event.y))
            continue;
        if ((cui_core_focusable(node) || (!node->disabled && node->details.pointer_activatable) ||
             cui_core_previous_trap_panel(ui, i)) &&
            ui->previous_layers[i] > blocking_layer)
            blocking_layer = ui->previous_layers[i];
        if (from != SIZE_MAX) {
            size_t parent = ui->previous_parents[from];
            while (parent != SIZE_MAX && parent != i)
                parent = ui->previous_parents[parent];
            if (parent == SIZE_MAX)
                continue;
        }
        if (touch_owner != SIZE_MAX && i != touch_owner) {
            size_t ancestor = ui->previous_parents[touch_owner];
            while (ancestor != SIZE_MAX && ancestor != i)
                ancestor = ui->previous_parents[ancestor];
            if (ancestor == SIZE_MAX)
                continue;
        }
        cui_semantic_details d = node->details;
        bool can_x =
            (event.dx > 0 && d.scroll_x > 0) || (event.dx < 0 && d.scroll_x < d.scroll_max_x);
        bool can_y =
            (event.dy > 0 && d.scroll_y > 0) || (event.dy < 0 && d.scroll_y < d.scroll_max_y);
        if (d.scroll_trap_horizontal && fabsf(event.dx) > fabsf(event.dy))
            can_x = true;
        if (gesture_probe) {
            can_x = d.scroll_gesture_lock;
            can_y = false;
        }
        if (d.scroll_axis_lock && !gesture_probe) {
            bool vertical = fabsf(event.dy) >= fabsf(event.dx);
            if (d.orientation == CUI_ORIENTATION_VERTICAL) {
                can_x = false;
                can_y = can_y && vertical;
            } else if (d.orientation == CUI_ORIENTATION_HORIZONTAL) {
                can_x = can_x && !vertical;
                can_y = false;
            }
        }
        if (!node->disabled && d.scrollable &&
            !(event.pointer_type == CUI_POINTER_TOUCH && d.touch_scroll_disabled) &&
            (can_x || can_y ||
             (i == touch_owner && event.scroll_precise &&
              (event.scroll_phase == CUI_SCROLL_PHASE_ENDED ||
               event.scroll_phase == CUI_SCROLL_PHASE_CANCELLED))) &&
            ui->previous_layers[i] >= layer) {
            hit = node->id;
            layer = ui->previous_layers[i];
        }
    }
    return layer >= blocking_layer ? hit : 0;
}
/* Touch contacts are bounded and retained across immediate-mode frames. Pan
 * reuses the same scroll event/reducer path as precise wheel input. */
static cui_id cui_core_touch_owner(cui_context *ui, cui_event e, bool viewport) {
    cui_id result = 0;
    int16_t layer = INT16_MIN, blocking = INT16_MIN;
    for (size_t i = 0; i < ui->previous_count; i++) {
        cui_semantic *s = &ui->previous[i];
        if (!cui_core_previous_allowed(ui, i) || !cui_core_inside(ui->previous_hits[i], e.x, e.y))
            continue;
        if ((cui_core_focusable(s) || s->details.pointer_activatable ||
             cui_core_previous_trap_panel(ui, i)) &&
            ui->previous_layers[i] > blocking)
            blocking = ui->previous_layers[i];
        bool eligible = viewport ? s->details.gesture_pan || s->details.gesture_zoom
                                 : s->details.scrollable && !s->details.touch_scroll_disabled;
        if (!s->disabled && eligible && ui->previous_layers[i] >= layer) {
            result = s->id;
            layer = ui->previous_layers[i];
        }
    }
    return layer >= blocking ? result : 0;
}
static float cui_core_touch_float(double value) {
    return (float)fmin((double)FLT_MAX, fmax(-(double)FLT_MAX, value));
}
static bool cui_core_touch(cui_context *ui, cui_event *e, cui_id *target, cui_id *scroll_owner,
                           unsigned char *gesture_contacts) {
    if (e->type == CUI_EVENT_CANCEL && e->pointer_type != CUI_POINTER_TOUCH) {
        memset(ui->contacts, 0, sizeof ui->contacts);
        return false;
    }
    if (e->pointer_type != CUI_POINTER_TOUCH ||
        (e->type != CUI_EVENT_POINTER_DOWN && e->type != CUI_EVENT_POINTER_MOVE &&
         e->type != CUI_EVENT_POINTER_UP && e->type != CUI_EVENT_CANCEL))
        return false;
    if (e->type != CUI_EVENT_CANCEL && (!isfinite(e->x) || !isfinite(e->y)))
        return true;
    size_t slot = 16, count = 0;
    for (size_t n = 0; n < 16; n++) {
        if (ui->contacts[n].active) {
            count++;
            if (ui->contacts[n].id == e->pointer_id && ui->contacts[n].device == e->pointer_device)
                slot = n;
        }
    }
    if (e->type == CUI_EVENT_POINTER_DOWN) {
        if (slot != 16)
            return true;
        for (size_t n = 0; n < 16; n++)
            if (!ui->contacts[n].active) {
                slot = n;
                break;
            }
        if (slot == 16)
            return true;
        for (size_t n = 0; n < 16; n++)
            if (n != slot && !ui->contacts[n].active && ui->contacts[n].id == e->pointer_id &&
                ui->contacts[n].device == e->pointer_device)
                memset(&ui->contacts[n], 0, sizeof ui->contacts[n]);
        ui->contacts[slot].id = e->pointer_id;
        ui->contacts[slot].device = e->pointer_device;
        ui->contacts[slot].x = ui->contacts[slot].start_x = e->x;
        ui->contacts[slot].y = ui->contacts[slot].start_y = e->y;
        ui->contacts[slot].owner = cui_core_touch_owner(ui, *e, false);
        ui->contacts[slot].viewport = cui_core_touch_owner(ui, *e, true);
        cui_id pointer_control = cui_core_hit(ui, e->x, e->y);
        for (size_t n = 0; n < ui->previous_count; n++)
            if (ui->previous[n].id == pointer_control &&
                (ui->previous[n].details.touch_drag_priority ||
                 ui->previous[n].role == CUI_ROLE_SLIDER ||
                 ui->previous[n].role == CUI_ROLE_SCROLLBAR ||
                 ui->previous[n].role == CUI_ROLE_SEPARATOR)) {
                ui->contacts[slot].owner = ui->contacts[slot].viewport = 0;
                break;
            }
        ui->contacts[slot].active = true;
        ui->contacts[slot].primary = count == 0;
        ui->contacts[slot].dragging = false;
        ui->contacts[slot].blocked = false;
        if (count) {
            cui_core_clear_capture(ui);
            for (size_t n = 0; n < 16; n++)
                if (ui->contacts[n].active)
                    ui->contacts[n].blocked = true;
            return true;
        }
        return false;
    }
    if (slot == 16)
        return true;
    bool cancelled = e->type == CUI_EVENT_CANCEL;
    float contact_x = e->x, contact_y = e->y;
    if (cancelled) {
        contact_x = ui->contacts[slot].x;
        contact_y = ui->contacts[slot].y;
        e->x = contact_x;
        e->y = contact_y;
        cui_core_clear_capture(ui);
    }
    float old_x = ui->contacts[slot].x, old_y = ui->contacts[slot].y;
    double dx = (double)e->x - old_x, dy = (double)e->y - old_y;
    double distance_x = (double)e->x - ui->contacts[slot].start_x;
    double distance_y = (double)e->y - ui->contacts[slot].start_y;
    bool ending = e->type == CUI_EVENT_POINTER_UP || e->type == CUI_EVENT_CANCEL;
    cui_id viewport = ui->contacts[slot].viewport;
    bool pan = false, zoom = false;
    cui_event anchor = *e;
    anchor.x = ui->contacts[slot].start_x;
    anchor.y = ui->contacts[slot].start_y;
    bool viewport_visible = viewport && cui_core_touch_owner(ui, anchor, true) == viewport;
    for (size_t n = 0; n < ui->previous_count; n++)
        if (viewport_visible && ui->previous[n].id == viewport && !ui->previous[n].disabled &&
            cui_core_previous_allowed(ui, n)) {
            pan = ui->previous[n].details.gesture_pan;
            zoom = ui->previous[n].details.gesture_zoom;
        }
    if (!ui->contacts[slot].owner && !viewport &&
        distance_x * distance_x + distance_y * distance_y >= 64)
        ui->contacts[slot].dragging = true;
    size_t partner = 16;
    for (size_t n = 0; n < 16; n++)
        if (n != slot && ui->contacts[n].active && ui->contacts[n].viewport == viewport) {
            partner = n;
            break;
        }
    bool pinch = zoom && viewport && count == 2 && partner != 16;
    if (pinch || (pan && count == 1 && !ui->contacts[slot].blocked)) {
        bool start = !ui->contacts[slot].dragging;
        if (pinch || distance_x * distance_x + distance_y * distance_y >= 64 || !start) {
            float scale = 1;
            float center_x = e->x, center_y = e->y;
            if (pinch) {
                float px = ui->contacts[partner].x, py = ui->contacts[partner].y;
                double previous = hypot((double)old_x - px, (double)old_y - py);
                if (previous > 0.001f && !ending)
                    scale = cui_core_touch_float(hypot((double)e->x - px, (double)e->y - py) /
                                                 previous);
                center_x = cui_core_touch_float(((double)e->x + px) * 0.5);
                center_y = cui_core_touch_float(((double)e->y + py) * 0.5);
                dx *= 0.5f;
                dy *= 0.5f;
                ui->contacts[partner].dragging = true;
            } else if (start) {
                /* The first pan includes movement inside the tap radius. */
                dx = distance_x;
                dy = distance_y;
            }
            ui->contacts[slot].dragging = true;
            cui_core_clear_capture(ui);
            e->type = CUI_EVENT_GESTURE;
            *gesture_contacts = pinch ? 2 : 1;
            e->dx = pan && !ending ? cui_core_touch_float(dx) : 0;
            e->dy = pan && !ending ? cui_core_touch_float(dy) : 0;
            e->gesture_scale = scale;
            e->x = center_x;
            e->y = center_y;
            e->scroll_phase =
                ending  ? (cancelled ? CUI_SCROLL_PHASE_CANCELLED : CUI_SCROLL_PHASE_ENDED)
                : start ? CUI_SCROLL_PHASE_STARTED
                        : CUI_SCROLL_PHASE_MOVED;
            *target = viewport;
        }
    } else if (count == 1 && !ui->contacts[slot].blocked) {
        bool start = !ui->contacts[slot].dragging;
        if (ui->contacts[slot].owner &&
            (distance_x * distance_x + distance_y * distance_y >= 64 || !start)) {
            ui->contacts[slot].dragging = true;
            cui_core_clear_capture(ui);
            e->type = CUI_EVENT_SCROLL;
            *scroll_owner = ui->contacts[slot].owner;
            e->dx = ending ? 0 : cui_core_touch_float(start ? distance_x : dx);
            e->dy = ending ? 0 : cui_core_touch_float(start ? distance_y : dy);
            e->x = ui->contacts[slot].start_x;
            e->y = ui->contacts[slot].start_y;
            e->scroll_precise = true;
            e->scroll_phase =
                ending  ? (cancelled ? CUI_SCROLL_PHASE_CANCELLED : CUI_SCROLL_PHASE_ENDED)
                : start ? CUI_SCROLL_PHASE_STARTED
                        : CUI_SCROLL_PHASE_MOVED;
        }
    }
    ui->contacts[slot].x = contact_x;
    ui->contacts[slot].y = contact_y;
    bool suppress = ui->contacts[slot].blocked || !ui->contacts[slot].primary;
    if (e->type == CUI_EVENT_GESTURE)
        suppress = false;
    if (ending) {
        ui->contacts[slot].active = false;
    }
    return suppress;
}
static cui_pointer_activation_sample cui_core_pointer_sample(cui_event e) {
    return (cui_pointer_activation_sample){.x = e.x,
                                           .y = e.y,
                                           .modifiers = e.modifiers,
                                           .click_count = e.click_count,
                                           .type = e.pointer_type,
                                           .button = e.pointer_button,
                                           .contact = e.pointer_id,
                                           .device = e.pointer_device};
}
static void cui_core_activation_evidence(cui_context *ui, size_t slot, cui_event e,
                                         bool has_press) {
    cui_activation_snapshot evidence = {
        .event_type = e.type, .key = e.key, .modifiers = e.modifiers};
    if (e.type == CUI_EVENT_POINTER_UP) {
        evidence.has_release = true;
        evidence.release = cui_core_pointer_sample(e);
        evidence.has_press = has_press && ui->capture_start_valid &&
                             ui->capture_start.type == e.pointer_type &&
                             ui->capture_start.contact == e.pointer_id &&
                             ui->capture_start.device == e.pointer_device &&
                             ui->capture_start.button == e.pointer_button;
        if (evidence.has_press)
            evidence.press = ui->capture_start;
    } else if (e.type == CUI_EVENT_KEY_DOWN || e.type == CUI_EVENT_KEY_UP) {
        for (size_t n = 0; n < ui->previous_count; ++n)
            if (ui->previous[n].id == ui->activations[slot]) {
                evidence.has_key_bounds = true;
                evidence.key_bounds = ui->previous_hits[n];
                break;
            }
    }
    ui->activation_snapshots[slot] = evidence;
}
static void cui_core_activate(cui_context *ui, cui_id id) {
    if (id && ui->activation_count < CUI_CORE_EVENT_MAX)
        ui->activations[ui->activation_count++] = id;
}
static void cui_core_set_focus(cui_context *ui, cui_id id) {
    if (ui->focus == id)
        return;
    ui->focus = id;
    ui->body_focus_revealed = false;
    ui->release_pending = false;
    if (ui->focus_generation == UINT64_MAX)
        ui->release_generation_exhausted = true;
    else
        ui->focus_generation++;
}
static bool cui_core_release_policy(const cui_context *ui, cui_id id) {
    if (!id)
        return false;
    for (size_t n = 0; n < ui->previous_count; n++)
        if (ui->previous[n].id == id)
            return ui->previous[n].details.release_key_activation &&
                   cui_core_focusable(&ui->previous[n]) &&
                   cui_core_previous_keyboard_allowed(ui, n);
    return false;
}
static bool cui_core_release_current_allowed(const cui_context *ui, size_t index) {
    const cui_semantic *s = &ui->semantics[index];
    if (ui->focus != s->id || !s->details.release_key_activation || !cui_core_focusable(s) ||
        !cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[index], ui->top_focus_trap))
        return false;
    for (size_t n = 0; n < ui->previous_count; n++)
        if (ui->previous[n].id == s->id)
            return ui->previous[n].role == s->role &&
                   ui->previous[n].details.release_key_activation &&
                   cui_core_focusable(&ui->previous[n]) &&
                   cui_core_previous_keyboard_allowed(ui, n);
    return false;
}
static bool cui_core_tab_stop(const cui_semantic *s) {
    return !s->tab_stop_disabled && (s->tab_ordered || s->tab_index >= 0);
}
/* GPUI TabStopNode orders signed group-prefix + leaf, then submission. */
static int cui_core_tab_compare(const cui_semantic *a, size_t ai, const cui_semantic *b,
                                size_t bi) {
    size_t an = a->tab_path_count + 1, bn = b->tab_path_count + 1;
    for (size_t n = 0; n < an && n < bn; ++n) {
        int av = n < a->tab_path_count ? a->tab_path[n] : a->tab_index;
        int bv = n < b->tab_path_count ? b->tab_path[n] : b->tab_index;
        if (av != bv)
            return av < bv ? -1 : 1;
    }
    if (an != bn)
        return an < bn ? -1 : 1;
    return ai == bi ? 0 : ai < bi ? -1 : 1;
}
static bool cui_core_tab(cui_context *ui, bool reverse, bool host_tab) {
    size_t found = SIZE_MAX, next = SIZE_MAX, wrap = SIZE_MAX;
    for (size_t i = 0; i < ui->previous_count; ++i)
        if (ui->previous[i].id == ui->focus)
            found = i;
    for (size_t i = 0; i < ui->previous_count; ++i) {
        const cui_semantic *s = &ui->previous[i];
        if (!cui_core_focusable(s) || !cui_core_tab_stop(s) ||
            !cui_core_previous_keyboard_allowed(ui, i))
            continue;
        if (wrap == SIZE_MAX ||
            (reverse ? cui_core_tab_compare(s, i, &ui->previous[wrap], wrap) > 0
                     : cui_core_tab_compare(s, i, &ui->previous[wrap], wrap) < 0))
            wrap = i;
        if (found != SIZE_MAX) {
            int order = cui_core_tab_compare(s, i, &ui->previous[found], found);
            if ((reverse ? order < 0 : order > 0) &&
                (next == SIZE_MAX ||
                 (reverse ? cui_core_tab_compare(s, i, &ui->previous[next], next) > 0
                          : cui_core_tab_compare(s, i, &ui->previous[next], next) < 0)))
                next = i;
        }
    }
    if (next == SIZE_MAX) {
        if (host_tab && ui->previous_top_focus_trap == SIZE_MAX &&
            (found != SIZE_MAX || wrap == SIZE_MAX)) {
            cui_core_set_focus(ui, 0);
            return true;
        }
        next = wrap;
    }
    if (next != SIZE_MAX)
        cui_core_set_focus(ui, ui->previous[next].id);
    ui->focus_visible = true;
    return false;
}
static bool cui_core_accessibility_activate(const cui_semantic *s) {
    if (s->disabled)
        return false;
    if (s->details.pointer_activatable)
        return true;
    if (s->details.no_focus)
        return false;
    switch (s->role) {
    case CUI_ROLE_BUTTON:
    case CUI_ROLE_LINK:
    case CUI_ROLE_CHECKBOX:
    case CUI_ROLE_SWITCH:
    case CUI_ROLE_RADIO:
    case CUI_ROLE_MENUITEM:
    case CUI_ROLE_MENUITEMCHECKBOX:
    case CUI_ROLE_MENUITEMRADIO:
        return true;
    default:
        return false;
    }
}
static uint32_t cui_core_numeric_bit(cui_accessibility_action action) {
    switch (action) {
    case CUI_ACCESSIBILITY_INCREMENT:
        return CUI_ACCESSIBILITY_NUMERIC_INCREMENT;
    case CUI_ACCESSIBILITY_DECREMENT:
        return CUI_ACCESSIBILITY_NUMERIC_DECREMENT;
    case CUI_ACCESSIBILITY_SET_VALUE:
        return CUI_ACCESSIBILITY_NUMERIC_SET_VALUE;
    default:
        return 0;
    }
}
static bool cui_core_accessibility_ordered_root(const cui_context *ui, cui_id id, bool previous);
static bool cui_core_delegated_spinbutton(const cui_semantic *s) {
    return s->role == CUI_ROLE_SPINBUTTON && s->details.no_focus && s->details.parent &&
           s->details.parent != s->id && s->details.parent == s->details.focus_target;
}
static bool cui_core_numeric_role(const cui_semantic *s) {
    return s->role == CUI_ROLE_SLIDER || s->role == CUI_ROLE_SCROLLBAR ||
           cui_core_delegated_spinbutton(s) ||
           (s->role == CUI_ROLE_SEPARATOR && s->details.focusable &&
            s->details.orientation != CUI_ORIENTATION_UNSPECIFIED);
}
static bool cui_core_numeric_eligible(const cui_context *ui, const cui_semantic *s, uint32_t mask,
                                      cui_accessibility_action action, bool previous) {
    return cui_core_numeric_role(s) && !s->disabled && !s->details.readonly &&
           (mask & cui_core_numeric_bit(action)) != 0 &&
           (s->role != CUI_ROLE_SPINBUTTON ||
            cui_core_accessibility_ordered_root(ui, s->details.focus_target, previous));
}
bool cui_accessibility_numeric_snapshot_ready(const cui_context *ui) {
    return ui && !ui->in_frame && ui->numeric_snapshot_ready && ui->error == CUI_OK;
}
bool cui_frame_input_snapshot_ready(const cui_context *ui) {
    return cui_frame_is_submitting(ui) && ui->numeric_snapshot_ready &&
           !ui->numeric_frame_invalid && ui->error == CUI_OK;
}
bool cui_set_accessibility_numeric_actions(cui_context *ui, cui_id id, uint32_t mask) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !cui_frame_is_submitting(ui)) {
        if (ui)
            cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        return false;
    }
    if (cui_core_inert(ui) || cui_core_layout_only(ui))
        return false;
    if (ui->error != CUI_OK)
        return false;
    if (!id || (mask & ~UINT32_C(7))) {
        cui_core_fail(ui, CUI_ERROR_INVALID_ACTION);
        return false;
    }
    for (size_t i = 0; i < ui->semantic_count; ++i) {
        if (ui->semantics[i].id != id)
            continue;
        const cui_semantic *s = &ui->semantics[i];
        if (!cui_core_numeric_role(s) ||
            ((s->role == CUI_ROLE_SEPARATOR || s->role == CUI_ROLE_SPINBUTTON) &&
             (mask & ~CUI_ACCESSIBILITY_NUMERIC_SET_VALUE)))
            break;
        size_t node = ui->semantic_nodes[i];
        if (node != SIZE_MAX && (ui->nodes[node].inert || ui->nodes[node].layout_only))
            return false;
        if (!ui->numeric && mask) {
            size_t n = ui->config.max_elements;
            if (n > (SIZE_MAX - sizeof(cui_core_numeric_state)) / (2 * sizeof(uint32_t))) {
                cui_core_capacity(ui, "numeric accessibility", id, 0, n, 0);
                return false;
            }
            cui_core_numeric_state *state = calloc(1, sizeof(*state) + 2 * n * sizeof(uint32_t));
            if (!state) {
                cui_core_capacity(ui, "numeric accessibility", id, 0, n, n);
                return false;
            }
            ui->numeric = state;
        }
        if (ui->numeric)
            ui->numeric->masks[i] = mask;
        return true;
    }
    cui_core_fail(ui, CUI_ERROR_INVALID_ACTION);
    return false;
}
static size_t cui_core_numeric_previous(const cui_context *ui, cui_id id,
                                        cui_accessibility_action action) {
    if (!ui->numeric || !ui->numeric_snapshot_ready || ui->error != CUI_OK)
        return SIZE_MAX;
    for (size_t p = 0; p < ui->previous_count; ++p)
        if (ui->previous[p].id == id && cui_core_previous_allowed(ui, p) &&
            cui_core_numeric_eligible(ui, &ui->previous[p],
                                      ui->numeric->masks[ui->config.max_elements + p], action,
                                      true))
            return p;
    return SIZE_MAX;
}
static bool cui_core_numeric_current(const cui_context *ui, cui_id id,
                                     cui_accessibility_action action) {
    const size_t p = cui_core_numeric_previous(ui, id, action);
    if (p == SIZE_MAX)
        return false;
    const cui_semantic *previous = &ui->previous[p];
    for (size_t n = 0; n < ui->semantic_count; ++n) {
        const cui_semantic *current = &ui->semantics[n];
        if (current->id == id && current->role == previous->role &&
            cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[n], ui->top_modal) &&
            cui_core_numeric_eligible(ui, current, ui->numeric->masks[n], action, false)) {
            if (current->role == CUI_ROLE_SEPARATOR)
                return current->details.orientation == previous->details.orientation &&
                       current->details.controls == previous->details.controls;
            if (current->role == CUI_ROLE_SPINBUTTON)
                return current->details.focus_target == previous->details.focus_target &&
                       current->details.minimum == previous->details.minimum &&
                       current->details.maximum == previous->details.maximum;
            return true;
        }
    }
    return false;
}
static bool cui_core_numeric_value(const cui_context *ui, size_t index, double *value) {
    size_t origin = ui->event_origin[index];
    if (!ui->numeric || origin >= ui->numeric->frame_origin_count ||
        !ui->numeric->frame[origin].present || !isfinite(ui->numeric->frame[origin].value))
        return false;
    *value = ui->numeric->frame[origin].value;
    return true;
}
static bool cui_core_read_numeric_input(cui_context *ui, cui_id id, size_t index,
                                        cui_accessibility_numeric_input_v1 *out) {
    if (!cui_core_mutation(ui) || !ui || !cui_frame_paint_enabled(ui) || cui_core_inert(ui) ||
        !ui->numeric || index >= ui->event_count || ui->event_consumed[index])
        return false;
    cui_event e = ui->events[index];
    if (e.type != CUI_EVENT_ACCESSIBILITY_ACTION || !cui_core_numeric_bit(e.accessibility_action) ||
        !id || e.accessibility_target != id || ui->event_targets[index] != id)
        return false;
    cui_accessibility_numeric_input_v1 value = {
        .version = 1, .action = (uint32_t)e.accessibility_action, .target = id};
    if (e.accessibility_action == CUI_ACCESSIBILITY_SET_VALUE) {
        if (!cui_core_numeric_value(ui, index, &value.value))
            return false;
        value.flags = CUI_ACCESSIBILITY_NUMERIC_HAS_VALUE;
    }
    *out = value;
    return true;
}
bool cui_claim_accessibility_numeric_input_v1(cui_context *ui, cui_id id, size_t index,
                                              uint32_t size,
                                              cui_accessibility_numeric_input_v1 *out) {
    cui_accessibility_numeric_input_v1 value;
    if (!out || size != sizeof(*out) || !cui_core_read_numeric_input(ui, id, index, &value) ||
        !cui_core_numeric_current(ui, id, (cui_accessibility_action)value.action) ||
        !cui_consume_event(ui, index))
        return false;
    *out = value;
    return true;
}
static bool cui_core_accessibility_ordered_root(const cui_context *ui, cui_id id, bool previous) {
    if (!id || (previous && !ui->numeric_snapshot_ready))
        return false;
    const cui_id *published = previous ? ui->previous_ordered_roots : ui->ordered_roots;
    size_t roots = previous ? ui->previous_ordered_count : ui->ordered_count;
    for (size_t r = 0; r < roots; ++r) {
        if (published[r] != id)
            continue;
        const cui_semantic *items = previous ? ui->previous : ui->semantics;
        size_t count = previous ? ui->previous_count : ui->semantic_count;
        for (size_t i = 0; i < count; ++i)
            if (items[i].id == id && items[i].role == CUI_ROLE_TIME_INPUT &&
                cui_core_focusable(&items[i]))
                return previous ? cui_core_previous_keyboard_allowed(ui, i)
                                : cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i],
                                                          ui->top_focus_trap);
        break;
    }
    return false;
}
static cui_id cui_core_accessibility_focus_owner(const cui_context *ui, const cui_semantic *s,
                                                 bool previous) {
    if (cui_core_focusable(s))
        return s->id;
    if (s->role == CUI_ROLE_SPINBUTTON && s->details.no_focus && !s->disabled &&
        s->details.parent == s->details.focus_target &&
        cui_core_accessibility_ordered_root(ui, s->details.focus_target, previous))
        return s->details.focus_target;
    return 0;
}
static cui_id cui_core_previous_accessibility_focus(const cui_context *ui, cui_id id) {
    for (size_t i = 0; i < ui->previous_count; ++i)
        if (ui->previous[i].id == id && cui_core_previous_keyboard_allowed(ui, i))
            return cui_core_accessibility_focus_owner(ui, &ui->previous[i], true);
    return 0;
}
static cui_id cui_core_scroll_reveal_nearest(const cui_context *ui, size_t index) {
    size_t n = ui->semantic_nodes[index];
    if (n == SIZE_MAX || ui->semantics[index].disabled ||
        ui->semantics[index].role == CUI_ROLE_SCROLLBAR)
        return 0;
    /* Absolute boxes still scroll with their layout parents. Detached portals end this chain. */
    for (n = ui->nodes[n].parent; n != SIZE_MAX; n = ui->nodes[n].parent)
        if (ui->nodes[n].scroll_reveal_owner)
            return ui->nodes[n].scroll_reveal_owner;
    return 0;
}
static bool cui_core_accessibility_supported(const cui_context *ui, cui_id id,
                                             cui_accessibility_action action) {
    if (!ui || !id)
        return false;
    if (action == CUI_ACCESSIBILITY_FOCUS)
        return cui_core_previous_accessibility_focus(ui, id) != 0;
    uint32_t numeric = cui_core_numeric_bit(action);
    const bool reveal = action == CUI_ACCESSIBILITY_SCROLL_INTO_VIEW;
    if (reveal && (!ui->scroll_reveal_marked || ui->in_frame || !ui->semantic_snapshot_ready ||
                   ui->error != CUI_OK || ui->ambiguous_box_ids || ui->v2_failed ||
                   (!ui->scroll_reveal &&
                    sizeof(cui_core_reveal) > ui->config.resource_bytes - ui->resource_bytes)))
        return false;
    if (!numeric && !reveal && action != CUI_ACCESSIBILITY_ACTIVATE)
        return false;
    if (numeric && (!ui->numeric || !ui->numeric_snapshot_ready || ui->error != CUI_OK))
        return false;
    for (size_t i = 0; i < ui->previous_count; i++)
        if (ui->previous[i].id == id && cui_core_previous_allowed(ui, i)) {
            if (reveal)
                return ui->previous[i].bounds.w > 0 && ui->previous[i].bounds.h > 0 &&
                       cui_core_scroll_reveal_nearest(ui, i) != 0;
            if (numeric)
                return cui_core_numeric_eligible(ui, &ui->previous[i],
                                                 ui->numeric->masks[ui->config.max_elements + i],
                                                 action, true);
            return cui_core_accessibility_activate(&ui->previous[i]);
        }
    return false;
}
bool cui_accessibility_action_supported(const cui_context *ui, cui_id id,
                                        cui_accessibility_action action) {
    return ui && !ui->in_frame && cui_core_accessibility_supported(ui, id, action);
}
bool cui_queue_accessibility_action(cui_context *ui, cui_id id, cui_accessibility_action action) {
    if (!cui_core_mutation(ui))
        return false;
    return cui_queue_event(ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                           .accessibility_target = id,
                                           .accessibility_action = action});
}
static bool cui_core_queue_event(cui_context *ui, cui_event e, const double *numeric_value,
                                 cui_str suffix, cui_accessibility_scroll_placement placement) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui)
        return false;
    if (ui->in_frame) {
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        return false;
    }
    if (e.type == CUI_EVENT_POINTER_ENTER || e.type == CUI_EVENT_POINTER_LEAVE)
        e = (cui_event){.type = e.type};
    if (e.type == CUI_EVENT_ACCESSIBILITY_ACTION) {
        if (placement < CUI_ACCESSIBILITY_SCROLL_NEAREST ||
            placement > CUI_ACCESSIBILITY_SCROLL_RIGHT_EDGE ||
            (e.accessibility_action == CUI_ACCESSIBILITY_SET_VALUE && !numeric_value) ||
            !cui_core_accessibility_supported(ui, e.accessibility_target, e.accessibility_action)) {
            cui_core_fail(ui, CUI_ERROR_INVALID_ACTION);
            return false;
        }
        e = (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                        .accessibility_target = e.accessibility_target,
                        .accessibility_action = e.accessibility_action};
    }
    if (ui->queued_count == CUI_CORE_EVENT_MAX) {
        cui_core_capacity(ui, "event queue", 0, ui->queued_count, 1, CUI_CORE_EVENT_MAX);
        return false;
    }
    if (e.type == CUI_EVENT_ACCESSIBILITY_ACTION &&
        e.accessibility_action == CUI_ACCESSIBILITY_SCROLL_INTO_VIEW) {
        if (!ui->scroll_reveal) {
            size_t bytes = sizeof(*ui->scroll_reveal);
            if (bytes > ui->config.resource_bytes - ui->resource_bytes ||
                !(ui->scroll_reveal = calloc(1, bytes))) {
                cui_core_capacity(ui, "accessibility scroll", 0, ui->resource_bytes, bytes,
                                  ui->config.resource_bytes);
                return false;
            }
            ui->resource_bytes += bytes;
        }
        for (size_t i = 0; i < ui->previous_count; ++i)
            if (ui->previous[i].id == e.accessibility_target) {
                ui->scroll_reveal->requests[ui->queued_count] =
                    (cui_core_reveal_request){cui_core_scroll_reveal_nearest(ui, i), placement};
                break;
            }
    }
    char *copy = NULL;
    const size_t separator =
        e.type == CUI_EVENT_TEXT_RANGE_REPLACE || cui_core_text_clipboard_event(e.type);
    if (e.text_data || e.text_length || suffix.length || separator) {
        size_t available = ui->config.event_text_bytes - ui->queued_text_bytes;
        if ((e.text_length && !e.text_data) || (suffix.length && !suffix.data) ||
            separator > available || e.text_length > available - separator ||
            suffix.length > available - separator - e.text_length) {
            const size_t prefix =
                e.text_length > SIZE_MAX - separator ? SIZE_MAX : e.text_length + separator;
            const size_t requested =
                prefix > SIZE_MAX - suffix.length ? SIZE_MAX : prefix + suffix.length;
            cui_core_capacity(ui, "event text bytes", 0, ui->queued_text_bytes, requested,
                              ui->config.event_text_bytes);
            return false;
        }
        size_t length = e.text_length + separator + suffix.length;
        if (length) {
            copy = malloc(length);
            if (!copy) {
                cui_core_capacity(ui, "event text allocation", 0, 0, length, 0);
                return false;
            }
            if (e.text_length)
                memcpy(copy, e.text_data, e.text_length);
            if (separator)
                copy[e.text_length] = '\0';
            if (suffix.length)
                memcpy(copy + e.text_length + separator, suffix.data, suffix.length);
        }
        e.text_data = copy;
        e.text_length = length;
        ui->queued_text_bytes += length;
    }
    if (ui->numeric)
        ui->numeric->queued[ui->queued_count] =
            (cui_core_numeric_slot){numeric_value ? *numeric_value : 0, numeric_value != NULL};
    ui->queued_text[ui->queued_count] = copy;
    ui->queued[ui->queued_count++] = e;
    ui->dirty = true;
    return true;
}
bool cui_queue_event(cui_context *ui, cui_event e) {
    return e.type != CUI_EVENT_TEXT_SELECTION && e.type != CUI_EVENT_TEXT_REPLACE &&
           e.type != CUI_EVENT_TEXT_RANGE_REPLACE && !cui_core_text_clipboard_event(e.type) &&
           cui_core_queue_event(ui, e, NULL, (cui_str){0}, CUI_ACCESSIBILITY_SCROLL_NEAREST);
}
bool cui_queue_accessibility_scroll_into_view_v1(cui_context *ui, cui_id id,
                                                 cui_accessibility_scroll_placement placement) {
    return cui_core_queue_event(
        ui,
        (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                    .accessibility_target = id,
                    .accessibility_action = CUI_ACCESSIBILITY_SCROLL_INTO_VIEW},
        NULL, (cui_str){0}, placement);
}
static void cui_core_tag_queued_text(cui_context *ui) {
    size_t i = ui->queued_count - 1;
    ui->queued_host_text[i / 64] |= UINT64_C(1) << (i % 64);
}
bool cui_queue_text_input_event_v1(cui_context *ui, uint64_t generation, cui_event event) {
    cui_text_input_state input;
    if ((event.type != CUI_EVENT_TEXT &&
         (event.type < CUI_EVENT_COMPOSITION_START || event.type > CUI_EVENT_COMPOSITION_CANCEL)) ||
        !event.composition_target || !cui_get_text_input_config(ui, &input) ||
        event.composition_target != input.owner || generation != input.generation ||
        !cui_queue_event(ui, event))
        return false;
    cui_core_tag_queued_text(ui);
    return true;
}
bool cui_queue_accessibility_set_value_v1(cui_context *ui, cui_id id, uint32_t size,
                                          const cui_accessibility_set_value_v1 *value) {
    if (!cui_core_mutation(ui) || !ui)
        return false;
    if (!value || size != sizeof(*value) || value->version != 1 || value->reserved ||
        !isfinite(value->value)) {
        cui_core_fail(ui, CUI_ERROR_INVALID_ACTION);
        return false;
    }
    return cui_core_queue_event(ui,
                                (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                            .accessibility_target = id,
                                            .accessibility_action = CUI_ACCESSIBILITY_SET_VALUE},
                                &value->value, (cui_str){0}, CUI_ACCESSIBILITY_SCROLL_NEAREST);
}
static const cui_semantic *cui_core_text_input_semantic_ex(const cui_context *ui, cui_id owner,
                                                           bool allow_readonly) {
    if (!owner || !ui->focus)
        return NULL;
    for (size_t i = 0; i < ui->semantic_count; i++) {
        const cui_semantic *s = &ui->semantics[i];
        bool delegated = owner != ui->focus && s->details.no_focus &&
                         s->details.focus_target == ui->focus && s->details.parent == ui->focus;
        if (s->id == owner && (s->role == CUI_ROLE_TEXTBOX || s->role == CUI_ROLE_SPINBUTTON) &&
            !s->disabled && (allow_readonly || !s->details.readonly) &&
            (delegated || (owner == ui->focus && cui_core_focusable(s))) &&
            (!s->details.text_input_configured ||
             (s->details.text_input_config.type >= CUI_TEXT_INPUT_TEXT &&
              s->details.text_input_config.type <= CUI_TEXT_INPUT_PASSWORD_VISIBLE &&
              s->details.text_input_config.purpose >= CUI_TEXT_INPUT_PURPOSE_UNSPECIFIED &&
              s->details.text_input_config.purpose <= CUI_TEXT_INPUT_PURPOSE_NEW_PASSWORD)) &&
            (!s->details.multiline || !s->details.text_input_configured ||
             (s->details.text_input_config.type == CUI_TEXT_INPUT_TEXT &&
              s->details.text_input_config.purpose == CUI_TEXT_INPUT_PURPOSE_UNSPECIFIED)) &&
            cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i], ui->top_focus_trap))
            return s;
    }
    return NULL;
}
static const cui_semantic *cui_core_text_input_semantic(const cui_context *ui, cui_id owner) {
    return cui_core_text_input_semantic_ex(ui, owner, false);
}
static void cui_core_finalize_text_input(cui_context *ui) {
    cui_text_input_state next = {0};
    const cui_semantic *s = cui_core_text_input_semantic(ui, ui->ordered_text_segment);
    if (!s)
        s = cui_core_text_input_semantic(ui, ui->focus);
    if (s) {
        next.owner = s->id;
        next.multiline = s->details.multiline;
        next.explicit_config = s->details.text_input_configured;
        next.config = s->details.text_input_configured ? s->details.text_input_config
                                                       : (cui_text_input_config){0};
    }
    cui_text_input_state old = ui->text_input_state;
    next.generation = old.generation;
    bool delegated = next.owner && next.owner != ui->focus;
    bool old_delegated = old.owner && old.owner != ui->text_input_focus;
    if (old.owner != next.owner || old.config.type != next.config.type ||
        old.config.purpose != next.config.purpose || old.explicit_config != next.explicit_config ||
        old.multiline != next.multiline ||
        ((delegated || old_delegated) &&
         (ui->ordered_text_changed || ui->text_input_focus_generation != ui->focus_generation))) {
        if (old.generation == UINT64_MAX)
            ui->text_input_exhausted = true;
        else
            next.generation++;
    }
    if (ui->text_input_exhausted)
        next.owner = 0;
    ui->text_input_focus = next.owner ? ui->focus : 0;
    ui->text_input_focus_generation = ui->focus_generation;
    ui->text_input_state = next;
}
#include "cui_draw_v2_internal.h"

static const cui_core_ordered_input *cui_core_ordered_find(const cui_core_ordered_input *inputs,
                                                           size_t count, cui_id root) {
    for (size_t i = 0; i < count; i++)
        if (inputs[i].root == root && !inputs[i].disabled)
            return &inputs[i];
    return NULL;
}
static void cui_core_ordered_check_text(cui_context *ui, const cui_core_ordered_input *input) {
    if (!ui->text_input_state.owner || ui->text_input_state.owner == ui->text_input_focus ||
        ui->ordered_text_changed)
        return;
    if (ui->focus != ui->text_input_focus ||
        ui->text_input_focus_generation != ui->focus_generation || !input || !input->text_owner ||
        input->text_owner(input->user) != ui->text_input_state.owner) {
        ui->ordered_text_changed = true;
        if (ui->composition_owner == ui->text_input_focus)
            ui->composition_owner = 0;
    }
}
static void cui_core_ordered_set_value(cui_context *ui, const cui_core_ordered_input *input,
                                       size_t index, const cui_semantic *segment) {
    double value;
    if (!input || !input->set_child_value || !cui_core_numeric_value(ui, index, &value) ||
        !input->set_child_value(input->user, segment, value))
        ui->event_targets[index] = 0;
    else if (ui->focus == input->root)
        cui_core_ordered_check_text(ui, input);
    ui->event_consumed[index] = true;
}
static void cui_core_ordered_blur(const cui_core_ordered_input *inputs, size_t count, cui_id before,
                                  cui_id after) {
    if (count && before && before != after) {
        const cui_core_ordered_input *input = cui_core_ordered_find(inputs, count, before);
        if (input && input->blur)
            input->blur(input->user);
    }
}
static bool cui_core_ordered_ready(const cui_context *ui, cui_id root) {
    if (!root || !cui_accessibility_numeric_snapshot_ready(ui))
        return false;
    for (size_t i = 0; i < ui->previous_count; ++i) {
        const cui_semantic *s = &ui->previous[i];
        if (s->id == root && cui_core_focusable(s) && cui_core_tab_stop(s) &&
            !s->details.handles_tab && cui_core_previous_keyboard_allowed(ui, i))
            return true;
    }
    return false;
}
static void cui_core_ordered_prepare(cui_context *ui, const cui_core_ordered_input *inputs,
                                     size_t count) {
    ui->ordered_count = ui->retired_ordered_count = 0;
    ui->ordered_frame = inputs != NULL;
    for (size_t i = 0; i < ui->previous_ordered_count; i++) {
        cui_id root = ui->previous_ordered_roots[i];
        if (!cui_core_ordered_find(inputs, count, root))
            ui->retired_ordered_roots[ui->retired_ordered_count++] = root;
    }
    if (cui_core_ordered_retired(ui, ui->focus))
        cui_core_set_focus(ui, 0);
}
void *cui_core_ordered_reserve(cui_context *ui, size_t bytes) {
    if (!cui_core_mutation(ui) || !ui || ui->in_frame || ui->error != CUI_OK || !bytes)
        return NULL;
    if (ui->ordered_data)
        return bytes == ui->ordered_bytes ? ui->ordered_data : NULL;
    if (bytes > ui->config.resource_bytes - ui->resource_bytes)
        return NULL;
    ui->ordered_data = calloc(1, bytes);
    if (ui->ordered_data) {
        ui->ordered_bytes = bytes;
        ui->resource_bytes += bytes;
    }
    return ui->ordered_data;
}
void *cui_core_ordered_data(cui_context *ui) {
    return ui && ui->in_frame && ui->ordered_frame && !ui->ordered_observing ? ui->ordered_data
                                                                             : NULL;
}
uint64_t cui_core_completed_sequence(const cui_context *ui) {
    return cui_accessibility_numeric_snapshot_ready(ui) ? ui->frame_sequence : 0;
}
void cui_core_ordered_publish(cui_context *ui, cui_id id) {
    if (ui->ordered_count < CUI_ORDERED_INPUT_MAX)
        ui->ordered_roots[ui->ordered_count++] = id;
}
void cui_core_ordered_observing(cui_context *ui, bool observing) {
    ui->ordered_observing = observing;
}
void cui_core_ordered_text_segment(cui_context *ui, cui_id root, cui_id segment) {
    if (cui_core_mutation(ui) && ui && ui->ordered_frame && cui_frame_sequence(ui) && root &&
        ui->focus == root)
        ui->ordered_text_segment = segment;
}
const void *cui_core_ordered_retained(const cui_context *ui, cui_id owner, cui_id namespace_id) {
    if (ui && !ui->in_frame)
        for (size_t i = 0; i < ui->config.max_resources; i++) {
            const cui_core_resource *resource = &ui->resources[i];
            if (resource->owner == owner && resource->namespace_id == namespace_id)
                return resource->payload;
        }
    return NULL;
}
bool cui_core_ordered_queue_tab(cui_context *ui, bool reverse) {
    if (!ui || ui->ordered_queued_tab || ui->in_frame || ui->error != CUI_OK)
        return false;
    ui->ordered_tab_result = CUI_ORDERED_TAB_UNRESOLVED;
    if (!cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                         .key = CUI_KEY_TAB,
                                         .modifiers = reverse ? CUI_MOD_SHIFT : 0}))
        return false;
    ui->ordered_queued_tab = ui->queued_count;
    return true;
}
cui_core_ordered_tab cui_core_ordered_tab_result(const cui_context *ui) {
    return ui && !ui->in_frame && cui_accessibility_numeric_snapshot_ready(ui)
               ? ui->ordered_tab_result
               : CUI_ORDERED_TAB_UNRESOLVED;
}
static bool cui_core_begin_frame(cui_context *ui, float w, float h, float dt, bool v2,
                                 const cui_core_ordered_input *inputs, size_t input_count) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui)
        return false;
    if (ui->in_frame) {
        cui_core_fail_at(ui, CUI_ERROR_LIFECYCLE, v2 ? "cui_begin_frame_v2" : "cui_begin_frame");
        return false;
    }
    if (!isfinite(w) || !isfinite(h) || w < 0 || h < 0 || !isfinite(dt) || dt < 0) {
        ui->numeric_snapshot_ready = false;
        cui_core_fail_at(ui, CUI_ERROR_LAYOUT, v2 ? "cui_begin_frame_v2" : "cui_begin_frame");
        return false;
    }
    cui_core_ordered_prepare(ui, inputs, input_count);
    cui_core_ordered_input active[CUI_ORDERED_INPUT_MAX];
    size_t active_count = 0;
    for (size_t i = 0; i < input_count; ++i)
        if (!inputs[i].disabled && inputs[i].step && cui_core_ordered_ready(ui, inputs[i].root))
            active[active_count++] = inputs[i];
    ui->ordered_text_segment = 0;
    ui->ordered_text_changed = false;
    cui_core_ordered_check_text(ui, cui_core_ordered_find(active, active_count, ui->focus));
    ui->frame_v2 = v2;
    ui->v2_failed = false;
    if (ui->v2) {
        ui->v2->owner_count = 0;
        if (ui->v2->map)
            memset(ui->v2->map, 0, ui->config.max_elements * sizeof(uint32_t));
    }
    ui->numeric_frame_invalid = false; /* A fresh admitted frame alone resets invalidity. */
    ui->scroll_layout = NULL;          /* Drop cached resource before collection/destruction. */
    ui->scroll_x = NULL;
    for (size_t i = 0; i < ui->config.max_resources; ++i) {
        cui_core_resource *r = &ui->resources[i];
        if (!r->payload)
            continue;
        if (!r->touched) {
            if (r->destroy)
                r->destroy(r->payload);
            ui->resource_bytes -= r->bytes;
            free(r->payload);
            *r = (cui_core_resource){0};
        } else {
            if (r->collect)
                r->collect(r->payload);
            r->touched = false;
        }
    }
    if (isfinite(ui->frame_time + (double)dt))
        ui->frame_time += dt;
    if (ui->previous_top_focus_trap != SIZE_MAX) {
        bool allowed = false;
        for (size_t i = 0; i < ui->previous_count; i++)
            if (ui->previous[i].id == ui->focus && cui_core_focusable(&ui->previous[i]) &&
                cui_core_previous_keyboard_allowed(ui, i))
                allowed = true;
        if (!allowed) {
            cui_core_set_focus(ui, 0);
            for (size_t i = 0; i < ui->previous_count; i++)
                if (cui_core_focusable(&ui->previous[i]) &&
                    cui_core_previous_keyboard_allowed(ui, i)) {
                    cui_core_set_focus(ui, ui->previous[i].id);
                    break;
                }
        }
    }
    memset(ui->event_consumed, 0, sizeof ui->event_consumed);
    memset(ui->event_scroll_attempted, 0, sizeof ui->event_scroll_attempted);
    memset(ui->event_gesture_contacts, 0, sizeof ui->event_gesture_contacts);
    for (size_t i = 0; i < CUI_CORE_EVENT_MAX; i++) {
        free(ui->frame_text[i]);
        ui->frame_text[i] = ui->queued_text[i];
        ui->queued_text[i] = NULL;
    }
    ui->queued_text_bytes = 0;
    if (ui->numeric) {
        memset(ui->numeric->frame, 0, sizeof(ui->numeric->frame));
        memcpy(ui->numeric->frame, ui->numeric->queued,
               ui->queued_count * sizeof(ui->numeric->queued[0]));
        memset(ui->numeric->queued, 0, sizeof(ui->numeric->queued));
        ui->numeric->frame_origin_count = ui->queued_count;
    }
    ui->virtual_capture.routed_viewport = ui->virtual_capture.viewport;
    ui->virtual_capture.routed_row = ui->virtual_capture.viewport ? ui->capture : 0;
    ui->virtual_capture.renewed = false;
    ui->event_count = ui->queued_count;
    memcpy(ui->events, ui->queued, ui->queued_count * sizeof(*ui->events));
    for (size_t i = 0; i < ui->event_count; i++)
        ui->event_origin[i] = i;
    size_t host_tab_origin = ui->ordered_frame ? ui->ordered_queued_tab : 0;
    ui->ordered_queued_tab = 0;
    ui->ordered_tab_result = CUI_ORDERED_TAB_UNRESOLVED;
    uint64_t host_text[sizeof(ui->queued_host_text) / sizeof(uint64_t)];
    memcpy(host_text, ui->queued_host_text, sizeof(host_text));
    memset(ui->queued_host_text, 0, sizeof(ui->queued_host_text));
    ui->queued_count = 0;
    ui->activation_count = 0;
    if (ui->release_pending && !cui_core_release_policy(ui, ui->focus))
        ui->release_pending = false;
    memset(ui->release_slot_generation, 0, sizeof ui->release_slot_generation);
    memset(ui->activation_snapshots, 0, sizeof ui->activation_snapshots);
    memset(ui->event_accepted_activations, 0, sizeof ui->event_accepted_activations);
    cui_id touch_cancellations[CUI_CORE_DISPATCH_MAX] = {0};
    for (size_t i = 0; i < ui->event_count; i++) {
        cui_event e = ui->events[i];
        ui->event_previous_focus[i] = ui->focus;
        if (e.type == CUI_EVENT_POINTER_ENTER || e.type == CUI_EVENT_POINTER_LEAVE) {
            ui->pointer_present = e.type == CUI_EVENT_POINTER_ENTER;
            ui->event_targets[i] = 0;
            ui->event_touch_owners[i] = 0;
            ui->event_activations[i] = 0;
            ui->event_activation_slots[i] = SIZE_MAX;
            ui->event_consumed[i] = true;
            continue;
        }
        if (e.pointer_type == CUI_POINTER_TOUCH &&
            (e.type == CUI_EVENT_POINTER_DOWN || e.type == CUI_EVENT_POINTER_MOVE ||
             e.type == CUI_EVENT_POINTER_UP) &&
            isfinite(e.x) && isfinite(e.y)) {
            ui->pointer_x = e.x;
            ui->pointer_y = e.y;
            ui->pointer_position_known = true;
            ui->pointer_present = true;
            ui->pointer_source = e.pointer_type;
            ui->pointer_contact = e.pointer_id;
            ui->pointer_device = e.pointer_device;
        }
        cui_id gesture_target = 0;
        cui_id before_capture = ui->capture;
        cui_id touch_owner = 0;
        bool suppressed =
            !touch_cancellations[i] &&
            cui_core_touch(ui, &e, &gesture_target, &touch_owner, &ui->event_gesture_contacts[i]);
        ui->event_touch_owners[i] = touch_owner;
        if (!touch_cancellations[i] && e.pointer_type == CUI_POINTER_TOUCH && before_capture &&
            !ui->capture && e.type != CUI_EVENT_CANCEL) {
            /* Notify the captured component's local pointer reducer before later
             * queued contacts. This handoff must not reset Core's touch stream. */
            if (ui->event_count < CUI_CORE_DISPATCH_MAX) {
                size_t next = i + 1, remaining = ui->event_count - next;
                memmove(ui->events + next + 1, ui->events + next, remaining * sizeof(*ui->events));
                memmove(ui->event_origin + next + 1, ui->event_origin + next,
                        remaining * sizeof(*ui->event_origin));
                memmove(touch_cancellations + next + 1, touch_cancellations + next,
                        remaining * sizeof(*touch_cancellations));
                ui->events[next] = (cui_event){.type = CUI_EVENT_CANCEL,
                                               .pointer_type = CUI_POINTER_TOUCH,
                                               .pointer_id = e.pointer_id,
                                               .pointer_device = e.pointer_device};
                ui->event_origin[next] = SIZE_MAX;
                touch_cancellations[next] = before_capture;
                ui->event_count++;
            } else {
                cui_core_capacity_at(ui, "event dispatch",
                                     v2 ? "cui_begin_frame_v2" : "cui_begin_frame", 0,
                                     ui->event_count, 1, CUI_CORE_DISPATCH_MAX);
            }
        }
        if (suppressed) {
            ui->event_consumed[i] = true;
            ui->event_targets[i] = 0;
            ui->event_activations[i] = 0;
            ui->event_activation_slots[i] = SIZE_MAX;
            continue;
        }
        ui->events[i] = e;
        size_t before_activation = ui->activation_count;
        ui->event_activations[i] = 0;
        ui->event_activation_slots[i] = SIZE_MAX;
        if (e.type == CUI_EVENT_ACCESSIBILITY_ACTION) {
            ui->event_targets[i] = 0;
            if (e.accessibility_action == CUI_ACCESSIBILITY_FOCUS) {
                cui_id owner = cui_core_previous_accessibility_focus(ui, e.accessibility_target);
                if (owner && owner != e.accessibility_target) {
                    const cui_core_ordered_input *input =
                        cui_core_ordered_find(active, active_count, owner);
                    if (!input || !input->focus_child ||
                        !input->focus_child(input->user, e.accessibility_target))
                        owner = 0;
                }
                if (!owner) {
                    ui->event_consumed[i] = true;
                    continue;
                }
                cui_id before = ui->focus;
                ui->event_targets[i] = e.accessibility_target;
                cui_core_set_focus(ui, owner);
                cui_core_ordered_blur(active, active_count, before, ui->focus);
                cui_core_ordered_check_text(ui, cui_core_ordered_find(active, active_count, owner));
                ui->focus_visible = true;
            } else if (e.accessibility_action == CUI_ACCESSIBILITY_SET_VALUE) {
                size_t p = cui_core_numeric_previous(ui, e.accessibility_target,
                                                     CUI_ACCESSIBILITY_SET_VALUE);
                if (p == SIZE_MAX) {
                    ui->event_consumed[i] = true;
                    continue;
                }
                ui->event_targets[i] = e.accessibility_target;
                const cui_semantic *segment = &ui->previous[p];
                if (segment->role == CUI_ROLE_SPINBUTTON) {
                    const cui_core_ordered_input *input =
                        active_count ? cui_core_ordered_find(active, active_count,
                                                             segment->details.focus_target)
                                     : NULL;
                    cui_core_ordered_set_value(ui, input, i, segment);
                }
            } else if (e.accessibility_action == CUI_ACCESSIBILITY_SCROLL_INTO_VIEW ||
                       cui_core_accessibility_supported(ui, e.accessibility_target,
                                                        e.accessibility_action)) {
                ui->event_targets[i] = e.accessibility_target;
                if (e.accessibility_action == CUI_ACCESSIBILITY_ACTIVATE) {
                    cui_core_activate(ui, e.accessibility_target);
                    ui->event_activations[i] = e.accessibility_target;
                    ui->event_activation_slots[i] = ui->activation_count - 1;
                    if (ui->activation_count > before_activation)
                        cui_core_activation_evidence(ui, ui->activation_count - 1, e, false);
                }
            } else {
                ui->event_consumed[i] = true;
            }
            continue;
        }
        cui_id cancellation_target = touch_cancellations[i];
        if (!cancellation_target && e.type == CUI_EVENT_CANCEL &&
            e.pointer_type == CUI_POINTER_TOUCH)
            cancellation_target = before_capture;
        ui->event_targets[i] = cancellation_target           ? cancellation_target
                               : e.type == CUI_EVENT_GESTURE ? gesture_target
                                                             : ui->focus;
        if (e.type == CUI_EVENT_POINTER_MOVE || e.type == CUI_EVENT_POINTER_UP)
            ui->event_targets[i] = ui->capture;
        if (e.type == CUI_EVENT_POINTER_DOWN ||
            (e.type == CUI_EVENT_POINTER_UP && e.pointer_button != CUI_POINTER_PRIMARY)) {
            ui->event_targets[i] = cui_core_hit(ui, e.x, e.y);
            if (!ui->event_targets[i] && ui->previous_top_modal != SIZE_MAX)
                ui->event_targets[i] = ui->previous_focus_scopes[ui->previous_top_modal].id;
        }
        if (e.type == CUI_EVENT_SCROLL) {
            cui_id owner = cui_core_scroll_hit(ui, e, SIZE_MAX, true, touch_owner);
            if (owner)
                for (size_t n = 0; n < ui->previous_count; n++)
                    if (ui->previous[n].id == owner) {
                        (void)cui_scroll_gesture_filter(&ui->previous_scroll_gestures[n], &e,
                                                        ui->frame_time);
                        break;
                    }
            ui->events[i] = e;
            ui->event_targets[i] = cui_core_scroll_hit(ui, e, SIZE_MAX, false, touch_owner);
        }
        const cui_core_ordered_input *ordered =
            active_count ? cui_core_ordered_find(active, active_count, ui->focus) : NULL;
        if (ui->text_input_state.owner != ui->text_input_focus)
            cui_core_ordered_check_text(ui, ordered);
        bool composition =
            e.type >= CUI_EVENT_COMPOSITION_START && e.type <= CUI_EVENT_COMPOSITION_CANCEL;
        size_t origin = ui->event_origin[i];
        bool tagged = origin < CUI_CORE_EVENT_MAX &&
                      (host_text[origin / 64] & (UINT64_C(1) << (origin % 64)));
        bool stale = tagged && (e.composition_target != ui->text_input_state.owner ||
                                ui->focus != ui->text_input_focus ||
                                ui->text_input_focus_generation != ui->focus_generation ||
                                ui->ordered_text_changed);
        bool public_edit_blocked =
            (e.type == CUI_EVENT_TEXT_SELECTION || e.type == CUI_EVENT_TEXT_REPLACE ||
             e.type == CUI_EVENT_TEXT_RANGE_REPLACE || cui_core_text_clipboard_event(e.type)) &&
            (!tagged || ui->composition_owner == ui->focus);
        if (stale || public_edit_blocked ||
            (composition && !tagged &&
             ((ordered && ordered->text_owner) ||
              (e.composition_target && e.composition_target != ui->focus)))) {
            ui->event_consumed[i] = true;
            ui->event_targets[i] = 0;
            continue;
        }
        if (e.type == CUI_EVENT_COMPOSITION_START || e.type == CUI_EVENT_COMPOSITION_UPDATE)
            ui->composition_owner = ui->focus;
        else if (e.type == CUI_EVENT_COMPOSITION_COMMIT || e.type == CUI_EVENT_COMPOSITION_CANCEL ||
                 e.type == CUI_EVENT_CANCEL ||
                 (e.type == CUI_EVENT_POINTER_DOWN &&
                  !cui_core_pointer_blocked(ui, cui_core_hit(ui, e.x, e.y))))
            ui->composition_owner = 0;
        if ((e.type == CUI_EVENT_KEY_DOWN || e.type == CUI_EVENT_KEY_UP) && ui->composition_owner &&
            ui->composition_owner == ui->focus) {
            e.ime_composing = true;
            ui->events[i] = e;
        }
        if ((e.type == CUI_EVENT_KEY_DOWN || e.type == CUI_EVENT_KEY_UP) &&
            (e.ime_composing || e.prefer_character_input)) {
            ui->release_pending = false;
            if (e.key == CUI_KEY_SPACE)
                ui->space_capture = 0;
            continue;
        }
        if (e.type == CUI_EVENT_KEY_DOWN && e.key != CUI_KEY_ENTER && e.key != CUI_KEY_SPACE)
            ui->release_pending = false;
        if (e.type == CUI_EVENT_KEY_UP && ui->release_pending &&
            !cui_core_release_policy(ui, ui->focus))
            ui->release_pending = false;
        if (e.type == CUI_EVENT_KEY_DOWN && e.key == CUI_KEY_ESCAPE &&
            ui->previous_focus_scope_count)
            ui->event_targets[i] = cui_core_escape_target(ui);
        if (e.type == CUI_EVENT_POINTER_MOVE || e.type == CUI_EVENT_POINTER_DOWN ||
            e.type == CUI_EVENT_POINTER_UP) {
            ui->pointer_x = e.x;
            ui->pointer_y = e.y;
            ui->pointer_position_known = true;
            ui->pointer_present = true;
            ui->pointer_source = e.pointer_type;
            ui->pointer_contact = e.pointer_id;
            ui->pointer_device = e.pointer_device;
        }
        bool ordered_tab_moved = false;
        if (ordered && ordered->step && ui->event_targets[i] == ui->focus) {
            bool tab = e.type == CUI_EVENT_KEY_DOWN && e.key == CUI_KEY_TAB;
            bool ordinary_tab = tab && !e.repeat && !(e.modifiers & ~CUI_MOD_SHIFT);
            if ((e.type == CUI_EVENT_KEY_DOWN && (!tab || ordinary_tab)) ||
                (e.type == CUI_EVENT_TEXT && ui->composition_owner != ordered->root) ||
                (composition && tagged) || e.type == CUI_EVENT_CANCEL) {
                cui_core_ordered_result step = ordered->step(ordered->user, &e, ordered->root);
                ui->event_consumed[i] = step.consume;
                ordered_tab_moved = ordinary_tab && step.tab_moved;
            }
        }
        cui_id focus_before_default = ui->focus;
        if (e.type == CUI_EVENT_POINTER_DOWN && e.pointer_button == CUI_POINTER_PRIMARY) {
            cui_id hit = cui_core_hit(ui, e.x, e.y), target = hit;
            bool blocked = cui_core_pointer_blocked(ui, hit);
            bool pointer_only = false, pointer_activation = false;
            for (size_t n = 0; n < ui->previous_count; n++)
                if (ui->previous[n].id == hit) {
                    target = cui_core_pointer_focus_target(ui, n);
                    pointer_activation = ui->previous[n].details.pointer_activatable;
                    pointer_only = !target && pointer_activation;
                    break;
                }
            const bool can_focus =
                !blocked && !pointer_only && cui_core_previous_pointer_may_focus(ui, target);
            const cui_core_ordered_input *touch_ordered =
                can_focus && e.pointer_type == CUI_POINTER_TOUCH && target != hit
                    ? cui_core_ordered_find(active, active_count, target)
                    : NULL;
            const bool capture_tap = touch_ordered && touch_ordered->touch_tap;
            if (blocked)
                ui->event_consumed[i] = true;
            else {
                cui_core_clear_capture(ui);
                ui->capture = pointer_activation || target == hit || capture_tap ? hit : 0;
                ui->capture_start_valid = ui->capture != 0;
                ui->capture_start = cui_core_pointer_sample(e);
            }
            if (can_focus) {
                if (hit || ui->previous_top_modal == SIZE_MAX)
                    cui_core_set_focus(ui, target);
                ui->focus_visible = false;
                ordered = cui_core_ordered_find(active, active_count, target);
                if (ordered && ordered->step) {
                    cui_core_ordered_result step = ordered->step(ordered->user, &e, hit);
                    ui->event_consumed[i] = step.consume;
                }
            }
        } else if (e.type == CUI_EVENT_POINTER_UP && e.pointer_button == CUI_POINTER_PRIMARY) {
            bool touch_drag = false;
            if (e.pointer_type == CUI_POINTER_TOUCH)
                for (size_t n = 0; n < 16; n++)
                    if (ui->contacts[n].id == e.pointer_id &&
                        ui->contacts[n].device == e.pointer_device)
                        touch_drag |= ui->contacts[n].dragging;
            cui_id hit = cui_core_hit(ui, e.x, e.y);
            if (!touch_drag && !cui_core_pointer_blocked(ui, hit) && ui->capture == hit)
                cui_core_activate(ui, ui->capture);
            if (ui->activation_count > before_activation) {
                cui_core_activation_evidence(ui, ui->activation_count - 1, e, true);
                if (e.pointer_type == CUI_POINTER_TOUCH && ordered && ordered->touch_tap &&
                    ordered->step && hit != ordered->root &&
                    ui->activation_snapshots[ui->activation_count - 1].has_press) {
                    const cui_core_ordered_result step = ordered->step(ordered->user, &e, hit);
                    ui->event_consumed[i] = step.consume;
                }
            }
            cui_core_clear_capture(ui);
        } else if (e.type == CUI_EVENT_CANCEL) {
            if (!touch_cancellations[i]) {
                cui_core_clear_capture(ui);
                ui->space_capture = 0;
            }
            ui->release_pending = false;
        } else if ((e.type == CUI_EVENT_KEY_UP ||
                    (e.type == CUI_EVENT_KEY_DOWN &&
                     (e.key == CUI_KEY_ENTER || e.key == CUI_KEY_SPACE))) &&
                   cui_core_release_policy(ui, ui->focus)) {
            bool activation_key = e.key == CUI_KEY_ENTER || e.key == CUI_KEY_SPACE;
            bool qualifying = activation_key && !e.modifiers && !ui->release_generation_exhausted;
            if (e.type == CUI_EVENT_KEY_DOWN) {
                ui->release_pending = qualifying;
                if (qualifying) {
                    ui->release_pending_target = ui->focus;
                    ui->release_pending_generation = ui->focus_generation;
                    ui->release_pending_origin = ui->event_origin[i];
                    ui->release_pending_frame =
                        ui->frame_sequence == UINT64_MAX ? 1 : ui->frame_sequence + 1;
                }
            } else {
                if (qualifying && ui->release_pending && ui->release_pending_target == ui->focus &&
                    ui->release_pending_generation == ui->focus_generation) {
                    cui_core_activate(ui, ui->focus);
                    if (ui->activation_count > before_activation) {
                        size_t slot = ui->activation_count - 1;
                        ui->release_down_origin[slot] = ui->release_pending_origin;
                        ui->release_down_frame[slot] = ui->release_pending_frame;
                        ui->release_slot_generation[slot] = ui->focus_generation;
                    }
                }
                ui->release_pending = false;
            }
        } else if (e.type == CUI_EVENT_KEY_DOWN && !e.repeat) {
            ui->release_pending = false;
            if (e.key == CUI_KEY_TAB) {
                bool handled = ordered_tab_moved;
                if (handled)
                    ui->focus_visible = true;
                else if (!(e.modifiers & (CUI_MOD_CTRL | CUI_MOD_META)))
                    for (size_t n = 0; n < ui->previous_count; n++)
                        if (ui->previous[n].id == ui->focus &&
                            ui->previous[n].details.handles_tab && !ui->previous[n].disabled &&
                            cui_core_previous_keyboard_allowed(ui, n)) {
                            handled = true;
                            break;
                        }
                bool host_tab = host_tab_origin && ui->event_origin[i] + 1 == host_tab_origin;
                bool leave =
                    !handled && cui_core_tab(ui, (e.modifiers & CUI_MOD_SHIFT) != 0, host_tab);
                if (host_tab)
                    ui->ordered_tab_result = leave ? CUI_ORDERED_TAB_LEAVE : CUI_ORDERED_TAB_INSIDE;
            } else if (e.key == CUI_KEY_ENTER)
                cui_core_activate(ui, ui->focus);
            else if (e.key == CUI_KEY_SPACE)
                ui->space_capture = ui->focus;
            else if (e.key == CUI_KEY_ESCAPE) {
                cui_core_clear_capture(ui);
                ui->space_capture = 0;
            }
        } else if (e.type == CUI_EVENT_KEY_UP && e.key == CUI_KEY_SPACE) {
            ui->release_pending = false;
            if (ui->space_capture == ui->focus)
                cui_core_activate(ui, ui->focus);
            ui->space_capture = 0;
        }
        cui_core_ordered_blur(active, active_count, focus_before_default, ui->focus);
        if (ui->activation_count > before_activation) {
            if (e.type != CUI_EVENT_POINTER_UP)
                cui_core_activation_evidence(ui, ui->activation_count - 1, e, false);
            ui->event_activations[i] = ui->activations[ui->activation_count - 1];
            ui->event_activation_slots[i] = ui->activation_count - 1;
        }
    }
    if (ui->text_input_state.owner != ui->text_input_focus)
        cui_core_ordered_check_text(ui, cui_core_ordered_find(active, active_count, ui->focus));
    /* Routing completes before ordinary component reducers run. Present capture loss
     * before the replacement scroll/gesture event, retaining every event's
     * target, ownership and activation metadata. Cancelling after STARTED would
     * otherwise clear the new owner's freshly created gesture state. */
    for (size_t i = 1; i < ui->event_count; ++i) {
        if (!touch_cancellations[i])
            continue;
        size_t previous = i - 1;
        cui_event event = ui->events[previous];
        ui->events[previous] = ui->events[i];
        ui->events[i] = event;
        size_t origin = ui->event_origin[previous];
        ui->event_origin[previous] = ui->event_origin[i];
        ui->event_origin[i] = origin;
        cui_id target = ui->event_targets[previous];
        ui->event_targets[previous] = ui->event_targets[i];
        ui->event_targets[i] = target;
        cui_id owner = ui->event_touch_owners[previous];
        ui->event_touch_owners[previous] = ui->event_touch_owners[i];
        ui->event_touch_owners[i] = owner;
        unsigned char gesture_contacts = ui->event_gesture_contacts[previous];
        ui->event_gesture_contacts[previous] = ui->event_gesture_contacts[i];
        ui->event_gesture_contacts[i] = gesture_contacts;
        cui_id previous_focus = ui->event_previous_focus[previous];
        ui->event_previous_focus[previous] = ui->event_previous_focus[i];
        ui->event_previous_focus[i] = previous_focus;
        cui_id activation = ui->event_activations[previous];
        ui->event_activations[previous] = ui->event_activations[i];
        ui->event_activations[i] = activation;
        size_t slot = ui->event_activation_slots[previous];
        ui->event_activation_slots[previous] = ui->event_activation_slots[i];
        ui->event_activation_slots[i] = slot;
        bool consumed = ui->event_consumed[previous];
        ui->event_consumed[previous] = ui->event_consumed[i];
        ui->event_consumed[i] = consumed;
    }
    ui->text_source_count = 0;
    ui->layout_failed = false;
    ui->node_count = 0;
    ui->scroll_reveal_marked = false;
    ui->ambiguous_box_ids = false;
    ui->paint_root_count = 0;
    ui->bounds_track_count = 0;
    ui->width_heights = NULL;
    ui->vertical_fits = NULL;
    ui->fitted_scroll_y = NULL;
    ui->collapsed_heights = NULL;
    ui->prepaint_count = ui->prepaint_reserved = 0;
    ui->prepaint_capacity = false;
    ui->overflow_depth = 0;
    ui->focus_depth = ui->focus_scope_count = 0;
    ui->tab_depth = 0;
    ui->top_modal = ui->top_focus_trap = SIZE_MAX;
    if (ui->element_count)
        memset(ui->box_ids, 0, 2 * ui->config.max_elements * sizeof(*ui->box_ids));
    ui->semantic_count = ui->element_count = ui->scope_count = ui->depth = ui->string_used = 0;
    ui->semantic_snapshot_ready = false;
    ui->text_input_value_owner = 0;
    ui->text_input_row_count = 0;
    ui->text_input_line_count = 0;
    ui->count = 0;
    cui_core_select_context(ui);
    Clay_SetLayoutDimensions((Clay_Dimensions){w, h});
    /* Clay retains clipping containers between layouts. Reap absent IDs before
     * its ephemeral element storage is reset; CUI owns scrolling through box
     * child offsets, so do not feed Clay wheel deltas or enable drag momentum. */
    Clay_UpdateScrollContainers(false, (Clay_Vector2){0, 0}, 0);
    /* CUI does not retain Clay scroll positions. Start registrations afresh so
     * changing every clipped ID cannot temporarily consume two frames' budget. */
    ui->clay->scrollContainerDatas.length = 0;
    /* IDs are stable while cached. Reclaim old style generations only between
     * frames, before Clay stores any references into its measurement cache. */
    if (ui->text_style_count > ui->text_style_capacity / 2) {
        Clay_ResetMeasureTextCache();
        ui->text_style_count = 0;
    }
    Clay_BeginLayout();
    ui->config.width = w;
    ui->config.height = h;
    ui->dt = dt;
    ui->in_frame = true;
    if (!++ui->frame_sequence)
        ++ui->frame_sequence;
    ui->submitted_focus_request = 0;
    ui->subtree_focus_source = ui->subtree_focus_fallback = ui->previous_focus_lookup = 0;
    ui->dirty = false;
    ui->redraw_delay = 0;
    return true;
}
bool cui_core_begin_ordered_frame(cui_context *ui, float w, float h, float dt,
                                  const cui_core_ordered_input *inputs, size_t count) {
    return inputs && count <= CUI_ORDERED_INPUT_MAX &&
           cui_core_begin_frame(ui, w, h, dt, false, inputs, count);
}
static uint32_t cui_core_folded(cui_id id) {
    /* Avalanche in a CUI domain: Clay auto IDs combine parent ID + child
       ordinal, so consecutive raw public IDs can alias auto text IDs. */
    uint64_t x = id ^ UINT64_C(0x4355492d454c454d);
    x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
    x ^= x >> 31;
    uint32_t out = (uint32_t)x ^ (uint32_t)(x >> 32);
    return out ? out : 1;
}
static uint32_t *cui_core_box_id_slot(cui_context *ui, uint32_t key) {
    /* Only accepted named boxes insert nonzero keys. At most half the slots
       can be occupied even when the frame reaches its element limit. */
    size_t capacity = 2 * ui->config.max_elements;
    size_t index = key % capacity;
    while (ui->box_ids[index] && ui->box_ids[index] != key) {
        if (++index == capacity)
            index = 0;
    }
    return &ui->box_ids[index];
}
static Clay_SizingAxis cui_core_axis(float n) {
    if (n > 0)
        return (Clay_SizingAxis){.size = {.minMax = {n, n}}, .type = CLAY__SIZING_TYPE_FIXED};
    return (Clay_SizingAxis){.size = {.minMax = {0, 0}},
                             .type = n < 0 ? CLAY__SIZING_TYPE_GROW : CLAY__SIZING_TYPE_FIT};
}
static Clay_SizingAxis cui_core_box_axis(float n, bool fixed, float maximum, bool percent) {
    if (percent)
        return (Clay_SizingAxis){.size = {.percent = isfinite(n) ? fminf(1, fmaxf(0, n)) : 0},
                                 .type = CLAY__SIZING_TYPE_PERCENT};
    if (!fixed) {
        Clay_SizingAxis axis = cui_core_axis(n);
        if (isfinite(maximum) && maximum > 0) {
            axis.size.minMax.max = maximum;
            axis.size.minMax.min = fminf(axis.size.minMax.min, maximum);
        }
        return axis;
    }
    n = isfinite(n) ? fmaxf(0, n) : 0;
    if (isfinite(maximum) && maximum > 0)
        n = fminf(n, maximum);
    /* Clay normalizes fixed max=0 to unbounded. Zero percent is exactly zero
     * for every parent extent and avoids an epsilon-sized collapsed panel. */
    if (n == 0)
        return (Clay_SizingAxis){.size = {.percent = 0}, .type = CLAY__SIZING_TYPE_PERCENT};
    return cui_core_axis(n);
}
static uint16_t cui_core_scalar(float x) {
    return !isfinite(x) || x < 0 ? 0 : x > 65535 ? 65535 : (uint16_t)x;
}
static float cui_core_layout_padding_x(const Clay_LayoutConfig *layout) {
    return (float)(layout->padding.left + layout->padding.right);
}
/* Negative means unresolved. Zero is a definite allocation and can pass
 * through a chain of percentage-width panes. */
static float cui_core_open_element_width(Clay_Context *clay, const Clay_LayoutElement *element,
                                         int32_t index) {
    const Clay_SizingAxis width = element->config.layout.sizing.width;
    if (width.type == CLAY__SIZING_TYPE_FIXED && isfinite(width.size.minMax.min) &&
        width.size.minMax.min == width.size.minMax.max)
        return width.size.minMax.min;
    if (width.type == CLAY__SIZING_TYPE_PERCENT && width.size.percent == 0)
        return 0;
    const Clay_FloatingAttachToElement attachment = element->config.floating.attachTo;
    if ((width.type != CLAY__SIZING_TYPE_PERCENT && width.type != CLAY__SIZING_TYPE_GROW) ||
        index <= 1 || (attachment != CLAY_ATTACH_TO_NONE && attachment != CLAY_ATTACH_TO_PARENT))
        return -1;

    int32_t parent_index = Clay__int32_tArray_GetValue(&clay->openLayoutElementStack, index - 1);
    const Clay_LayoutElement *parent =
        Clay_LayoutElementArray_Get(&clay->layoutElements, parent_index);
    const Clay_LayoutConfig *layout = &parent->config.layout;
    bool row = layout->layoutDirection == CLAY_LEFT_TO_RIGHT;
    if (row && width.type == CLAY__SIZING_TYPE_GROW && attachment == CLAY_ATTACH_TO_NONE)
        return -1; /* The row's final sibling allocations are unknown. */
    float outer = cui_core_open_element_width(clay, parent, index - 1);
    if (outer < 0)
        return -1;
    if (attachment == CLAY_ATTACH_TO_PARENT) {
        /* Clay sizes attached layers from their parent's outer rectangle,
         * independent of padding, gaps and in-flow siblings. */
        if (width.type == CLAY__SIZING_TYPE_PERCENT)
            return outer * width.size.percent;
        const float cap = width.size.minMax.max;
        return cap > 0 ? fminf(outer, cap) : outer;
    }
    float inner = fmaxf(0, outer - cui_core_layout_padding_x(layout));
    if (width.type == CLAY__SIZING_TYPE_PERCENT) {
        /* The gap count is unknown, but it cannot reduce a zero allocation. */
        if (row && layout->childGap && inner > 0)
            return -1;
        const float fraction = inner * width.size.percent;
        return element->percentCap.width > 0 ? fminf(fraction, element->percentCap.width)
                                             : fraction;
    }

    /* Column children grow across the layout axis. A fitting cap wins over
     * both the available width and any intrinsic minimum from later children. */
    float cap = width.size.minMax.max;
    if (cap > 0 && cap <= inner)
        return cap;
    /* A clipping child can shrink without its children's intrinsic widths.
     * Its own padding still matters, and a clipping parent can grow children
     * to match wider siblings instead of its viewport. */
    if (element->config.clip.horizontal && !parent->config.clip.horizontal &&
        cui_core_layout_padding_x(&element->config.layout) <= inner)
        return inner;
    return -1;
}
void cui_core_cap_percent_width(cui_context *ui, float cap) {
    if (!cui_frame_is_submitting(ui) || !ui->depth || ui->overflow_depth ||
        !ui->opened[ui->depth - 1] || ui->clay->booleanWarnings.maxElementsExceeded ||
        !isfinite(cap) || cap <= 0)
        return;
    cui_core_select_context(ui);
    Clay_LayoutElement *element = Clay__GetOpenLayoutElement();
    if (element->config.floating.attachTo == CLAY_ATTACH_TO_NONE &&
        element->config.layout.sizing.width.type == CLAY__SIZING_TYPE_PERCENT)
        element->percentCap.width = cap;
}
void cui_core_cap_percent_height(cui_context *ui, float cap) {
    if (!cui_frame_is_submitting(ui) || !ui->depth || ui->overflow_depth ||
        !ui->opened[ui->depth - 1] || ui->clay->booleanWarnings.maxElementsExceeded ||
        !isfinite(cap) || cap <= 0)
        return;
    cui_core_select_context(ui);
    Clay_LayoutElement *element = Clay__GetOpenLayoutElement();
    if (element->config.floating.attachTo == CLAY_ATTACH_TO_NONE &&
        element->config.layout.sizing.height.type == CLAY__SIZING_TYPE_PERCENT)
        element->percentCap.height = cap;
}
void cui_core_set_grow_min_height(cui_context *ui, float height) {
    if (!cui_frame_is_submitting(ui) || !ui->depth || ui->overflow_depth ||
        !ui->opened[ui->depth - 1] || ui->clay->booleanWarnings.maxElementsExceeded ||
        !isfinite(height) || height <= 0)
        return;
    cui_core_select_context(ui);
    Clay_LayoutElement *element = Clay__GetOpenLayoutElement();
    Clay_SizingAxis *axis = &element->config.layout.sizing.height;
    if (axis->type == CLAY__SIZING_TYPE_GROW)
        axis->size.minMax.min =
            axis->size.minMax.max > 0 ? fminf(height, axis->size.minMax.max) : height;
}
bool cui_core_query_column_inner_width(cui_context *ui, float *width) {
    if (!cui_frame_is_submitting(ui) || !ui->depth || ui->overflow_depth ||
        !ui->opened[ui->depth - 1] || ui->clay->booleanWarnings.maxElementsExceeded)
        return false;
    cui_core_select_context(ui);
    const Clay_LayoutElement *parent = Clay__GetOpenLayoutElement();
    const Clay_LayoutConfig *layout = &parent->config.layout;
    if (layout->layoutDirection != CLAY_TOP_TO_BOTTOM || parent->config.clip.horizontal)
        return false;
    /* The open stack is bounded by the CUI box-depth limit and Clay's root. */
    float outer =
        cui_core_open_element_width(ui->clay, parent, ui->clay->openLayoutElementStack.length - 1);
    if (outer < 0)
        return false;
    *width = fmaxf(0, outer - cui_core_layout_padding_x(layout));
    return true;
}
float cui_core_definite_column_inner_width(cui_context *ui) {
    float width;
    return cui_core_query_column_inner_width(ui, &width) ? width : 0;
}
float cui_core_fixed_row_inner_height(cui_context *ui) {
    if (!cui_frame_is_submitting(ui) || !ui->depth || ui->overflow_depth ||
        !ui->opened[ui->depth - 1] || ui->clay->booleanWarnings.maxElementsExceeded)
        return 0;
    cui_core_select_context(ui);
    const Clay_LayoutConfig *row = &Clay__GetOpenLayoutElement()->config.layout;
    Clay_SizingAxis height = row->sizing.height;
    if (row->layoutDirection != CLAY_LEFT_TO_RIGHT || height.type != CLAY__SIZING_TYPE_FIXED ||
        !isfinite(height.size.minMax.min) || height.size.minMax.min != height.size.minMax.max)
        return 0;
    return fmaxf(0, height.size.minMax.min - row->padding.top - row->padding.bottom);
}
float cui_core_inherited_width_limit(cui_context *ui) {
    if (!cui_frame_is_submitting(ui) || !ui->depth || ui->overflow_depth ||
        !ui->opened[ui->depth - 1] || ui->clay->booleanWarnings.maxElementsExceeded)
        return 0;
    cui_core_select_context(ui);
    float inset = 0, limit = INFINITY;
    for (int32_t i = ui->clay->openLayoutElementStack.length - 1; i > 0; --i) {
        int32_t element_index = Clay__int32_tArray_GetValue(&ui->clay->openLayoutElementStack, i);
        const Clay_LayoutElement *element =
            Clay_LayoutElementArray_Get(&ui->clay->layoutElements, element_index);
        inset += cui_core_layout_padding_x(&element->config.layout);
        float outer = cui_core_open_element_width(ui->clay, element, i);
        if (outer > 0)
            limit = fminf(limit, fmaxf(1, outer - inset));
        if (element->config.floating.attachTo != CLAY_ATTACH_TO_NONE)
            break;
    }
    return isfinite(limit) ? limit : 0;
}
static void cui_core_begin_box(cui_context *ui, cui_id id, cui_box b, const cui_rect *portal,
                               int16_t layer, bool absolute) {
    if (!cui_core_active(ui))
        return;
    if (ui->depth == CUI_CORE_STACK_MAX || ui->overflow_depth) {
        ui->overflow_depth++;
        cui_core_detail(ui, CUI_ERROR_CAPACITY, CUI_DIAGNOSTIC_BOX_DEPTH, __func__, id, ui->depth,
                        1, CUI_CORE_STACK_MAX);
        return;
    }
    bool ok = ui->element_count < ui->config.max_elements &&
              (ui->depth == 0 || ui->opened[ui->depth - 1]);
    uint32_t internal_id = id ? cui_core_folded(id) : 0;
    uint32_t *slot = id ? cui_core_box_id_slot(ui, internal_id) : NULL;
    if (slot && *slot) {
        ui->ambiguous_box_ids = true;
        cui_core_detail(ui, CUI_ERROR_DUPLICATE_ID, CUI_DIAGNOSTIC_DUPLICATE_ID, __func__, id, 0, 0,
                        0);
        ok = false;
    }
    ui->opened[ui->depth++] = ok;
    if (!ok) {
        if (ui->element_count >= ui->config.max_elements)
            cui_core_detail(ui, CUI_ERROR_CAPACITY, CUI_DIAGNOSTIC_ELEMENTS, __func__, id,
                            ui->element_count, 1, ui->config.max_elements);
        return;
    }
    ui->text_defaults[ui->depth - 1] =
        ui->depth > 1 ? ui->text_defaults[ui->depth - 2] : (cui_text_defaults_v2){0};
    ui->element_count++;
    if (slot)
        *slot = internal_id;
    else
        internal_id = cui_core_folded((cui_id)(ui->element_count + 0x80000000u));
    size_t parent = ui->depth > 1 ? ui->node_stack[ui->depth - 2] : SIZE_MAX;
    bool layout_only = b.layout_only || (parent != SIZE_MAX && ui->nodes[parent].layout_only);
    bool inert = layout_only || b.inert || (parent != SIZE_MAX && ui->nodes[parent].inert);
    uint32_t paint_root = portal               ? ++ui->paint_root_count
                          : parent != SIZE_MAX ? ui->nodes[parent].paint_root
                                               : 0;
    float opacity =
        b.custom_opacity ? (isfinite(b.opacity) ? fminf(1, fmaxf(0, b.opacity)) : 0) : 1;
    if (parent != SIZE_MAX)
        opacity *= ui->nodes[parent].opacity;
    if (portal && !absolute)
        parent = SIZE_MAX;
    else if (parent != SIZE_MAX)
        layer = ui->nodes[parent].layer;
    ui->nodes[ui->node_count] = (cui_core_box_node){
        .requested_width = b.width,
        .requested_height = b.height,
        .requested_max_width = b.max_width,
        .requested_max_height = b.max_height,
        .requested_fixed_width = b.fixed_width,
        .requested_fixed_height = b.fixed_height,
        .requested_width_percent = b.width_percent,
        .requested_height_percent = b.height_percent,
        .clay_id = internal_id,
        .id = id,
        .parent = parent,
        .focus_scope = ui->focus_depth ? ui->focus_stack[ui->focus_depth - 1] : SIZE_MAX,
        .prepaint = SIZE_MAX,
        .clip = b.clip,
        .within_semantic_clip = parent != SIZE_MAX && (ui->nodes[parent].semantic_clip_root ||
                                                       ui->nodes[parent].within_semantic_clip),
        .layout_only = layout_only,
        .inert = inert,
        .layer = layer,
        .opacity = opacity,
        .paint_root = paint_root};
    ui->node_stack[ui->depth - 1] = ui->node_count++;
    Clay__OpenElementWithId((Clay_ElementId){.id = internal_id});
    uint16_t bw = cui_core_scalar(b.border_width);
    cui_corner_radii cr = b.custom_corners
                              ? b.corner_radii
                              : (cui_corner_radii){b.radius, b.radius, b.radius, b.radius};
    float *radii[] = {&cr.top_left, &cr.top_right, &cr.bottom_left, &cr.bottom_right};
    for (size_t i = 0; i < 4; i++)
        *radii[i] = isfinite(*radii[i]) ? fmaxf(0, *radii[i]) : 0;
    Clay_BorderWidth edges = b.custom_border_edges
                                 ? (Clay_BorderWidth){cui_core_scalar(b.border_edges.left),
                                                      cui_core_scalar(b.border_edges.right),
                                                      cui_core_scalar(b.border_edges.top),
                                                      cui_core_scalar(b.border_edges.bottom), 0}
                                 : (Clay_BorderWidth){bw, bw, bw, bw, 0};
    Clay__ConfigureOpenElement((Clay_ElementDeclaration){
        .userData = layout_only ? (void *)ui : &ui->nodes[ui->node_count - 1],
        .layout = {.sizing = {cui_core_box_axis(b.width, b.fixed_width, b.max_width,
                                                b.width_percent),
                              cui_core_box_axis(b.height, b.fixed_height, b.max_height,
                                                b.height_percent)},
                   .padding = b.custom_padding
                                  ? (Clay_Padding){cui_core_scalar(b.padding_edges.left),
                                                   cui_core_scalar(b.padding_edges.right),
                                                   cui_core_scalar(b.padding_edges.top),
                                                   cui_core_scalar(b.padding_edges.bottom)}
                                  : CLAY_PADDING_ALL(cui_core_scalar(b.padding)),
                   .childGap = cui_core_scalar(b.gap),
                   .childAlignment = {.x = b.align_x == CUI_ALIGN_CENTER ? CLAY_ALIGN_X_CENTER
                                           : b.align_x == CUI_ALIGN_END  ? CLAY_ALIGN_X_RIGHT
                                                                         : CLAY_ALIGN_X_LEFT,
                                      .y = b.align_y == CUI_ALIGN_CENTER ? CLAY_ALIGN_Y_CENTER
                                           : b.align_y == CUI_ALIGN_END  ? CLAY_ALIGN_Y_BOTTOM
                                                                         : CLAY_ALIGN_Y_TOP},
                   .layoutDirection = b.row ? CLAY_LEFT_TO_RIGHT : CLAY_TOP_TO_BOTTOM},
        .backgroundColor = {b.background.r, b.background.g, b.background.b, b.background.a},
        .cornerRadius = {cr.top_left, cr.top_right, cr.bottom_left, cr.bottom_right},
        .floating = {.offset = portal ? (Clay_Vector2){portal->x, portal->y} : (Clay_Vector2){0},
                     .zIndex = layer,
                     .attachTo = absolute ? CLAY_ATTACH_TO_PARENT
                                 : portal ? CLAY_ATTACH_TO_ROOT
                                          : CLAY_ATTACH_TO_NONE,
                     .clipTo = absolute ? CLAY_CLIP_TO_ATTACHED_PARENT : CLAY_CLIP_TO_NONE},
        .clip = {.horizontal = b.clip,
                 .vertical = b.clip,
                 .childOffset = {isfinite(b.offset_x) ? b.offset_x : 0,
                                 isfinite(b.offset_y) ? b.offset_y : 0}},
        .border = {.color = {b.border.r, b.border.g, b.border.b, b.border.a}, .width = edges}});
}
bool cui_set_box_scroll_offset(cui_context *ui, cui_id id, float x, float y) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || !id || !isfinite(x) || !isfinite(y) || cui_core_inert(ui))
        return false;
    for (size_t i = 0; i < ui->node_count; ++i)
        if (ui->nodes[i].clay_id == cui_core_folded(id) && ui->nodes[i].clip &&
            !ui->nodes[i].inert) {
            Clay_SetCurrentContext(ui->clay);
            Clay_LayoutElementHashMapItem *item = Clay__GetHashMapItem(ui->nodes[i].clay_id);
            if (!item->layoutElement)
                return false;
            item->layoutElement->config.clip.childOffset = (Clay_Vector2){x, y};
            for (cui_core_scroll_x *scroll = ui->scroll_x; scroll; scroll = scroll->next)
                if (scroll->viewport == item->layoutElement) {
                    scroll->manual = true;
                    break;
                }
            return true;
        }
    return false;
}

/* A presentational resource, keyed by viewport and bounded by the context's
 * existing resource limits. Read the completed generation without touching it. */
#define CUI_SCROLL_X_NAMESPACE UINT64_C(0x8f9cd011fc90d7a3)
static const cui_core_scroll_x *cui_core_scroll_x_find(const cui_context *ui, cui_id id) {
    if (!ui || !id || !ui->scroll_x_ready_frame ||
        ui->scroll_x_ready_frame != ui->frame_sequence - (uint64_t)ui->in_frame)
        return NULL;
    for (size_t i = 0; i < ui->config.max_resources; i++) {
        const cui_core_resource *resource = &ui->resources[i];
        if (resource->owner == id && resource->namespace_id == CUI_SCROLL_X_NAMESPACE &&
            resource->payload && resource->bytes == sizeof(cui_core_scroll_x)) {
            const cui_core_scroll_x *scroll = resource->payload;
            return scroll->resolved && scroll->frame == ui->scroll_x_ready_frame ? scroll : NULL;
        }
    }
    return NULL;
}
bool cui_core_painted_scroll_x(const cui_context *ui, cui_id id, float *out) {
    if (!out || !ui || ui->in_frame)
        return false;
    const cui_core_scroll_x *scroll = cui_core_scroll_x_find(ui, id);
    if (!scroll)
        return false;
    *out = scroll->applied;
    return true;
}
float cui_core_prior_scroll_x(const cui_context *ui, cui_id id, float fallback) {
    const cui_core_scroll_x *scroll = cui_core_scroll_x_find(ui, id);
    return scroll && scroll->plan.submitted == fallback ? scroll->applied : fallback;
}
void cui_core_clip_semantic_descendants(cui_context *ui, cui_id id, bool ancestor_clips) {
    if (!cui_core_mutation(ui) || !cui_frame_is_submitting(ui) || !ui->depth ||
        ui->overflow_depth || !ui->opened[ui->depth - 1] || !id)
        return;
    cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
    if (node->id == id && (node->clip || ancestor_clips)) {
        node->semantic_clip_root = true;
        node->semantic_clip_ancestors = ancestor_clips;
    }
}

void cui_core_project_scroll_x(cui_context *ui, cui_id id, cui_scroll_x_projection plan) {
    if (!cui_core_mutation(ui) || !ui || !ui->in_frame || !ui->depth || ui->overflow_depth ||
        !ui->opened[ui->depth - 1] || !id || !isfinite(plan.seed) || !isfinite(plan.text_width) ||
        !isfinite(plan.caret) || !isfinite(plan.placeholder_width))
        return;
    const cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
    if (node->id != id || !node->clip || node->layout_only)
        return;
    cui_core_select_context(ui);
    Clay_LayoutElement *viewport = Clay__GetOpenLayoutElement();
    if (viewport->id != node->clay_id)
        return;
    Clay_LayoutElement *placeholder = NULL;
    if (plan.placeholder)
        placeholder = Clay__GetHashMapItem(cui_core_folded(plan.placeholder))->layoutElement;
    cui_core_scroll_x *scroll =
        cui_resource_get(ui, id, CUI_SCROLL_X_NAMESPACE, sizeof(*scroll), NULL, NULL);
    if (!scroll || scroll->frame == ui->frame_sequence)
        return;
    *scroll = (cui_core_scroll_x){.next = ui->scroll_x,
                                  .viewport = viewport,
                                  .placeholder = placeholder,
                                  .plan = plan,
                                  .frame = ui->frame_sequence};
    ui->scroll_x = scroll;
}
static void cui_core_resolve_box_heights(cui_context *ui) {
    if (ui->error != CUI_OK || ui->ambiguous_box_ids)
        return;
    for (cui_core_width_height *plan = ui->width_heights; plan; plan = plan->next) {
        float width = plan->box->dimensions.width;
        if (plan->resolved && width == plan->width)
            continue;
        ++ui->measuring_depth;
        float height = isfinite(width) && width >= 0 ? plan->measure(ui, width, plan->payload) : 0;
        --ui->measuring_depth;
        cui_core_select_context(ui);
        /* An attached overlay may resolve geometry without resizing its box.
         * The limit applies when introducing a new height during measurement. */
        if (ui->error != CUI_OK || !isfinite(height) || height < plan->minimum ||
            (height > 1000000 && height != plan->minimum)) {
            cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "resolve box height");
            ui->layout_failed = true;
            return;
        }
        plan->width = width;
        plan->resolved = true;
        plan->box->dimensions.height = plan->box->minDimensions.height = height;
        plan->box->config.layout.sizing.height.size.minMax.min = height;
        plan->box->config.layout.sizing.height.size.minMax.max = height;
    }
}

static void cui_core_custom_vertical_children(Clay_Context *clay, Clay_LayoutElement *parent,
                                              void *user) {
    cui_context *ui = user;
    if (!ui || !ui->vertical_fits || ui->clay != clay || ui->error != CUI_OK)
        return;
    const cui_core_box_node *node = parent->isTextElement ? NULL : parent->config.userData;
    if (!node || (const void *)node == ui || !node->fit_vertical_children)
        return;
    cui_core_vertical_fit *plan = ui->vertical_fits;
    while (plan && plan->parent != parent)
        plan = plan->next;
    if (!plan)
        return;
    const size_t count = (size_t)parent->children.length;
    const float height = parent->dimensions.height;
    plan->measure(height, plan->payload, plan->slots, count);
    double total = 0, minimum = 0;
    for (size_t i = 0; i < count; i++) {
        const cui_core_vertical_slot slot = plan->slots[i];
        if (!isfinite(slot.height) || !isfinite(slot.minimum) || slot.minimum < 0 ||
            slot.height < slot.minimum) {
            cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "resolve vertical children");
            ui->layout_failed = true;
            return;
        }
        total += slot.height;
        minimum += slot.minimum;
    }
    if (fabs(total - height) > fmax(.01, height * 1e-6)) {
        cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "resolve vertical child extent");
        ui->layout_failed = true;
        return;
    }
    double position = 0, leading_minimum = 0;
    for (size_t i = 0; i < count; i++) {
        const cui_core_vertical_slot slot = plan->slots[i];
        Clay_LayoutElement *child =
            Clay_LayoutElementArray_Get(&clay->layoutElements, parent->children.elements[i]);
        child->dimensions.height = child->minDimensions.height = slot.height;
        Clay_SizingAxis *sizing = &child->config.layout.sizing.height;
        if (sizing->type == CLAY__SIZING_TYPE_PERCENT)
            sizing->size.percent = height > 0 ? slot.height / height : 0;
        else
            *sizing = CLAY_SIZING_FIXED(slot.height);
        position += slot.height;
        leading_minimum += slot.minimum;
        if (i + 1 < count && plan->dividers[i] < ui->semantic_count) {
            cui_semantic *divider = &ui->semantics[plan->dividers[i]];
            divider->value = (float)position;
            divider->details.minimum = (float)leading_minimum;
            divider->details.maximum = (float)fmax(position, total - (minimum - leading_minimum));
        }
    }
}

static void cui_core_custom_layout_x(Clay_Context *clay, void *user) {
    cui_context *ui = user;
    if (!ui || ui->clay != clay)
        return;
    if (ui->width_heights)
        cui_core_resolve_box_heights(ui);
    for (cui_core_scroll_x *scroll = ui->scroll_x; scroll; scroll = scroll->next) {
        Clay_LayoutElement *viewport = scroll->viewport;
        const cui_scroll_x_projection *plan = &scroll->plan;
        float width = viewport->dimensions.width;
        float wrapper_width = fmaxf(1, plan->text_width);
        viewport->config.layout.childAlignment.x =
            width < wrapper_width             ? CLAY_ALIGN_X_LEFT
            : plan->align == CUI_ALIGN_CENTER ? CLAY_ALIGN_X_CENTER
            : plan->align == CUI_ALIGN_END    ? CLAY_ALIGN_X_RIGHT
                                              : CLAY_ALIGN_X_LEFT;
        /* A later explicit public offset wins. Otherwise every layout pass
         * resolves from the original copied seed. */
        if (!scroll->manual) {
            scroll->applied =
                cui_core_scroll_x_clamp(plan->seed, width, plan->text_width, plan->caret);
            viewport->config.clip.childOffset.x = -scroll->applied;
        } else
            scroll->applied = -viewport->config.clip.childOffset.x;
        if (scroll->placeholder)
            scroll->placeholder->config.floating.offset.x =
                cui_core_scroll_x_alignment(width, plan->placeholder_width, plan->align) -
                cui_core_scroll_x_alignment(width, wrapper_width, plan->align);
        scroll->resolved = true;
    }
}

bool cui_bitmap_valid(cui_bitmap b) {
    return b.pixels && b.width && b.height && b.width <= 16384 && b.height <= 16384 &&
           b.stride >= (size_t)b.width * 4 && b.stride <= SIZE_MAX / b.height;
}
static bool cui_core_bitmap_paint_valid(cui_bitmap_paint *paint) {
    if (!cui_bitmap_valid(paint->bitmap) || !isfinite(paint->opacity) || paint->opacity < 0 ||
        paint->opacity > 1)
        return false;
    cui_rect *s = &paint->source;
    if (!s->x && !s->y && !s->w && !s->h)
        *s = (cui_rect){0, 0, (float)paint->bitmap.width, (float)paint->bitmap.height};
    return isfinite(s->x) && isfinite(s->y) && isfinite(s->w) && isfinite(s->h) && s->x >= 0 &&
           s->y >= 0 && s->w > 0 && s->h > 0 && s->x + s->w <= paint->bitmap.width &&
           s->y + s->h <= paint->bitmap.height;
}
bool cui_paint_bitmap(cui_context *ui, cui_id id, cui_bitmap_paint paint, cui_box box) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || !cui_core_bitmap_paint_valid(&paint))
        return false;
    cui_rect *s = &paint.source;
    if (!box.width && !box.fixed_width)
        box.width = s->w;
    if (!box.height && !box.fixed_height)
        box.height = s->h;
    cui_core_begin_box(ui, id, box, NULL, 0, false);
    bool ok = !ui->overflow_depth && ui->depth && ui->opened[ui->depth - 1];
    if (ok) {
        cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
        node->bitmap = paint;
        Clay__GetOpenLayoutElement()->config.image.imageData = &node->bitmap;
    }
    cui_end_box(ui);
    return ok;
}
static bool cui_core_mesh_bounds(cui_mesh_paint paint, cui_rect *bounds) {
    if (!paint.vertices || !paint.vertex_count || paint.vertex_count % 3 ||
        paint.vertex_count > SIZE_MAX / sizeof(*paint.vertices) || !isfinite(paint.origin_x) ||
        !isfinite(paint.origin_y) || !isfinite(paint.scale) || paint.scale <= 0 ||
        !isfinite(paint.color.r) || !isfinite(paint.color.g) || !isfinite(paint.color.b) ||
        !isfinite(paint.color.a) || paint.color.a < 0 || paint.color.a > 1)
        return false;
    float left = INFINITY, top = INFINITY, right = -INFINITY, bottom = -INFINITY;
    for (size_t i = 0; i < paint.vertex_count; ++i) {
        cui_mesh_vertex vertex = paint.vertices[i];
        float x = vertex.x * paint.scale + paint.origin_x;
        float y = vertex.y * paint.scale + paint.origin_y;
        if (!isfinite(vertex.x) || !isfinite(vertex.y) || !isfinite(vertex.s) ||
            !isfinite(vertex.t) || !isfinite(x) || !isfinite(y))
            return false;
        left = fminf(left, x);
        top = fminf(top, y);
        right = fmaxf(right, x);
        bottom = fmaxf(bottom, y);
    }
    float width = right - left, height = bottom - top;
    if (!isfinite(width) || !isfinite(height))
        return false;
    if (bounds)
        *bounds = (cui_rect){left, top, width, height};
    return true;
}
bool cui_mesh_valid(cui_mesh_paint paint) {
    return cui_core_mesh_bounds(paint, NULL);
}
bool cui_paint_mesh(cui_context *ui, cui_id id, cui_mesh_paint paint, cui_box box) {
    if (!cui_core_mutation(ui))
        return false;
    cui_rect bounds;
    if (!ui || !ui->in_frame || !cui_core_mesh_bounds(paint, &bounds))
        return false;
    if (!box.width && !box.fixed_width)
        box.width = bounds.w;
    if (!box.height && !box.fixed_height)
        box.height = bounds.h;
    cui_core_begin_box(ui, id, box, NULL, 0, false);
    bool ok = !ui->overflow_depth && ui->depth && ui->opened[ui->depth - 1];
    if (ok) {
        cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
        node->mesh = paint;
        node->has_mesh = true;
        Clay__GetOpenLayoutElement()->config.custom.customData = node;
    }
    cui_end_box(ui);
    return ok;
}
bool cui_drop_shadow_bounds(cui_drop_shadow_paint p, cui_rect *out) {
    return cui_drop_shadow_bounds_checked(p, out);
}
bool cui_box_shadow_init(float x, float y, cui_color color, cui_box_shadow *out) {
    if (!out || !isfinite(x) || !isfinite(y) || fabsf(x) > 4096 || fabsf(y) > 4096)
        return false;
    *out = (cui_box_shadow){.layer = {.offset_x = x, .offset_y = y, .color = color},
                            .kind = CUI_BOX_SHADOW_DROP};
    return true;
}
bool cui_shadow_preset_layers(cui_shadow_preset preset, cui_drop_shadow *out, size_t capacity,
                              size_t *count) {
    if (!count || preset < CUI_SHADOW_NONE || preset > CUI_SHADOW_2XL ||
        capacity > SIZE_MAX / sizeof(*out))
        return false;
    size_t n = preset == CUI_SHADOW_NONE                            ? 0
               : preset >= CUI_SHADOW_SM && preset <= CUI_SHADOW_XL ? 2
                                                                    : 1;
    if (capacity < n || (n && !out))
        return false;
    if (n) {
        uintptr_t begin = (uintptr_t)out, output_count = (uintptr_t)count;
        size_t bytes = n * sizeof(*out);
        if (begin > UINTPTR_MAX - bytes || output_count > UINTPTR_MAX - sizeof(*count) ||
            (output_count < begin + bytes && begin < output_count + sizeof(*count)))
            return false;
    }
    cui_drop_shadow layers[CUI_SHADOW_PRESET_MAX] = {0};
    switch (preset) {
    case CUI_SHADOW_NONE:
        break;
    case CUI_SHADOW_2XS:
        layers[0] = (cui_drop_shadow){.offset_y = 1, .color = {0, 0, 0, 13}};
        break;
    case CUI_SHADOW_XS:
        layers[0] = (cui_drop_shadow){.offset_y = 1, .sigma = 2, .color = {0, 0, 0, 13}};
        break;
    case CUI_SHADOW_SM:
        layers[0] = (cui_drop_shadow){.offset_y = 1, .sigma = 3, .color = {0, 0, 0, 26}};
        layers[1] =
            (cui_drop_shadow){.offset_y = 1, .sigma = 2, .spread = -1, .color = {0, 0, 0, 26}};
        break;
    case CUI_SHADOW_MD:
        layers[0] =
            (cui_drop_shadow){.offset_y = 4, .sigma = 6, .spread = -1, .color = {0, 0, 0, 26}};
        layers[1] =
            (cui_drop_shadow){.offset_y = 2, .sigma = 4, .spread = -2, .color = {0, 0, 0, 26}};
        break;
    case CUI_SHADOW_LG:
        layers[0] =
            (cui_drop_shadow){.offset_y = 10, .sigma = 15, .spread = -3, .color = {0, 0, 0, 26}};
        layers[1] =
            (cui_drop_shadow){.offset_y = 4, .sigma = 6, .spread = -4, .color = {0, 0, 0, 26}};
        break;
    case CUI_SHADOW_XL:
        layers[0] =
            (cui_drop_shadow){.offset_y = 20, .sigma = 25, .spread = -5, .color = {0, 0, 0, 26}};
        layers[1] =
            (cui_drop_shadow){.offset_y = 8, .sigma = 10, .spread = -6, .color = {0, 0, 0, 26}};
        break;
    case CUI_SHADOW_2XL:
        layers[0] =
            (cui_drop_shadow){.offset_y = 25, .sigma = 50, .spread = -12, .color = {0, 0, 0, 64}};
        break;
    }
    if (n)
        memcpy(out, layers, n * sizeof(*out));
    *count = n;
    return true;
}
bool cui_set_box_shadows(cui_context *ui, const cui_box_shadow *layers, size_t count,
                         cui_corner_radii radii) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || !ui->depth || ui->overflow_depth || !ui->opened[ui->depth - 1] ||
        count > CUI_BOX_SHADOW_MAX || (count && !layers))
        return false;
    cui_rect ignored;
    for (size_t i = 0; i < count; i++)
        if ((layers[i].kind != CUI_BOX_SHADOW_DROP && layers[i].kind != CUI_BOX_SHADOW_INSET) ||
            !cui_drop_shadow_bounds((cui_drop_shadow_paint){.caster = {0, 0, 1, 1},
                                                            .radii = radii,
                                                            .layer = layers[i].layer},
                                    &ignored))
            return false;
    cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
    if (count)
        memcpy(node->shadows, layers, count * sizeof(*layers));
    node->shadow_count = count;
    node->shadow_radii = radii;
    Clay__GetOpenLayoutElement()->config.custom.customData = node;
    return true;
}
bool cui_box_shadow_from_css(float x, float y, float blur_radius, float spread, cui_color color,
                             cui_box_shadow_kind kind, cui_box_shadow *out) {
    if (!out || !isfinite(blur_radius) || blur_radius < 0 || blur_radius > 512 ||
        (kind != CUI_BOX_SHADOW_DROP && kind != CUI_BOX_SHADOW_INSET))
        return false;
    cui_box_shadow value = {.layer = {.offset_x = x,
                                      .offset_y = y,
                                      .sigma = blur_radius / 2,
                                      .spread = spread,
                                      .color = color},
                            .kind = kind};
    cui_rect ignored;
    if (!cui_drop_shadow_bounds(
            (cui_drop_shadow_paint){.caster = {0, 0, 1, 1}, .layer = value.layer}, &ignored))
        return false;
    *out = value;
    return true;
}
static size_t cui_core_paint_box_index(const cui_context *ui, cui_id id) {
    for (size_t i = 0; i < ui->node_count; ++i)
        if (ui->nodes[i].id == id)
            return ui->nodes[i].layout_only ? SIZE_MAX : i;
    return SIZE_MAX;
}

bool cui_core_has_paint_box(const cui_context *ui, cui_id id) {
    return id && cui_frame_paint_enabled(ui) && !ui->ambiguous_box_ids && !ui->overflow_depth &&
           (!ui->depth || ui->opened[ui->depth - 1]) &&
           cui_core_paint_box_index(ui, id) != SIZE_MAX;
}

bool cui_core_submitted_descendant_fixed_height(const cui_context *ui, cui_id id, float *out) {
    if (!id || !out || !cui_frame_is_submitting(ui) || ui->ambiguous_box_ids || !ui->depth ||
        ui->overflow_depth || !ui->opened[ui->depth - 1])
        return false;
    const size_t parent = ui->node_stack[ui->depth - 1];
    for (size_t i = ui->node_count; i > parent + 1; --i) {
        const cui_core_box_node *node = &ui->nodes[i - 1];
        if (node->id != id)
            continue;
        if (!node->requested_fixed_height || node->requested_height_percent ||
            !isfinite(node->requested_height) || node->requested_height < 0)
            return false;
        *out = isfinite(node->requested_max_height) && node->requested_max_height > 0
                   ? fminf(node->requested_height, node->requested_max_height)
                   : node->requested_height;
        return true;
    }
    return false;
}

bool cui_element_set_box_shadows(cui_context *ui, cui_id id, const cui_box_shadow *layers,
                                 size_t count, cui_corner_radii radii) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || ui->ambiguous_box_ids || cui_core_layout_only(ui) ||
        ui->overflow_depth || (ui->depth && !ui->opened[ui->depth - 1]))
        return false;
    if (!id) {
        cui_core_fail(ui, CUI_ERROR_INVALID_ACTION);
        return false;
    }
    size_t index = cui_core_paint_box_index(ui, id);
    if (index == SIZE_MAX) {
        cui_core_fail(ui, CUI_ERROR_INVALID_ACTION);
        return false;
    }
    cui_core_box_node *node = &ui->nodes[index];
    if (count > CUI_BOX_SHADOW_MAX || (count && !layers))
        return false;
    cui_rect ignored;
    for (size_t i = 0; i < count; ++i)
        if ((layers[i].kind != CUI_BOX_SHADOW_DROP && layers[i].kind != CUI_BOX_SHADOW_INSET) ||
            !cui_drop_shadow_bounds((cui_drop_shadow_paint){.caster = {0, 0, 1, 1},
                                                            .radii = radii,
                                                            .layer = layers[i].layer},
                                    &ignored))
            return false;
    cui_core_select_context(ui);
    Clay_LayoutElementHashMapItem *item = Clay__GetHashMapItem(node->clay_id);
    Clay_LayoutElement *element = item->layoutElement;
    if (!element || element->id != node->clay_id || element->isTextElement || element->exiting ||
        element->config.userData != node) {
        cui_core_fail(ui, CUI_ERROR_INVALID_ACTION);
        return false;
    }
    if (count)
        memcpy(node->shadows, layers, count * sizeof(*layers));
    node->shadow_count = count;
    node->shadow_radii = radii;
    if (count)
        element->config.custom.customData = node;
    return true;
}
bool cui_element_set_shadow_preset(cui_context *ui, cui_id id, cui_shadow_preset preset,
                                   cui_corner_radii radii) {
    cui_drop_shadow layers[CUI_SHADOW_PRESET_MAX];
    size_t count;
    if (!cui_shadow_preset_layers(preset, layers, CUI_SHADOW_PRESET_MAX, &count))
        return false;
    cui_box_shadow copied[CUI_SHADOW_PRESET_MAX];
    for (size_t i = 0; i < count; ++i)
        copied[i] = (cui_box_shadow){.layer = layers[i], .kind = CUI_BOX_SHADOW_DROP};
    return cui_element_set_box_shadows(ui, id, copied, count, radii);
}
bool cui_set_drop_shadows(cui_context *ui, const cui_drop_shadow *layers, size_t count,
                          cui_corner_radii radii) {
    if (!cui_core_mutation(ui))
        return false;
    if (count > CUI_DROP_SHADOW_MAX || (count && !layers))
        return false;
    cui_box_shadow copied[CUI_DROP_SHADOW_MAX];
    for (size_t i = 0; i < count; i++)
        copied[i] = (cui_box_shadow){.layer = layers[i]};
    return cui_set_box_shadows(ui, copied, count, radii);
}
bool cui_set_shadow_preset(cui_context *ui, cui_shadow_preset preset, cui_corner_radii radii) {
    cui_drop_shadow layers[CUI_SHADOW_PRESET_MAX];
    size_t count;
    if (!cui_shadow_preset_layers(preset, layers, CUI_SHADOW_PRESET_MAX, &count))
        return false;
    return cui_set_drop_shadows(ui, layers, count, radii);
}
bool cui_set_outline_offset(cui_context *ui, float width, float offset, cui_color color,
                            cui_corner_radii radii) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || !ui->depth || ui->overflow_depth || !ui->opened[ui->depth - 1] ||
        !isfinite(width) || width < 0 || !isfinite(offset) || !isfinite(width + offset) ||
        !isfinite(radii.top_left) || !isfinite(radii.top_right) || !isfinite(radii.bottom_left) ||
        !isfinite(radii.bottom_right) || radii.top_left < 0 || radii.top_right < 0 ||
        radii.bottom_left < 0 || radii.bottom_right < 0)
        return false;
    cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
    node->outline_width = width;
    node->outline_offset = offset;
    node->outline_color = color;
    node->outline_radii = radii;
    Clay__GetOpenLayoutElement()->config.custom.customData = node;
    return true;
}
bool cui_set_outline(cui_context *ui, float width, cui_color color, cui_corner_radii radii) {
    return cui_set_outline_offset(ui, width, 0, color, radii);
}
bool cui_set_underlay_ex(cui_context *ui, cui_underlay_layout layout, cui_color color,
                         cui_corner_radii radii) {
    if (!cui_core_mutation(ui))
        return false;
    cui_rect bounds = layout.bounds;
    if (!ui || !ui->in_frame || !ui->depth || ui->overflow_depth || !ui->opened[ui->depth - 1] ||
        !isfinite(bounds.x) || !isfinite(bounds.y) || !isfinite(bounds.w) || !isfinite(bounds.h) ||
        (!layout.grow_width && bounds.w < 0) || (!layout.grow_height && bounds.h < 0) ||
        layout.horizontal < CUI_ALIGN_START || layout.horizontal > CUI_ALIGN_END ||
        layout.vertical < CUI_ALIGN_START || layout.vertical > CUI_ALIGN_END ||
        !isfinite(radii.top_left) || !isfinite(radii.top_right) || !isfinite(radii.bottom_left) ||
        !isfinite(radii.bottom_right) || radii.top_left < 0 || radii.top_right < 0 ||
        radii.bottom_left < 0 || radii.bottom_right < 0)
        return false;
    cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
    node->has_underlay = true;
    node->bitmap_underlay = false;
    node->underlay_bounds = bounds;
    node->underlay_layout = layout;
    node->underlay_color = color;
    node->underlay_radii = radii;
    Clay__GetOpenLayoutElement()->config.custom.customData = node;
    return true;
}
bool cui_set_underlay(cui_context *ui, cui_rect bounds, cui_color color, cui_corner_radii radii) {
    return cui_set_underlay_ex(ui, (cui_underlay_layout){.bounds = bounds}, color, radii);
}
bool cui_set_bitmap_underlay(cui_context *ui, cui_underlay_layout layout, cui_bitmap_paint paint,
                             cui_corner_radii radii) {
    if (!cui_core_mutation(ui))
        return false;
    if (!cui_core_bitmap_paint_valid(&paint) ||
        !cui_set_underlay_ex(ui, layout, (cui_color){0}, radii))
        return false;
    cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
    node->bitmap = paint;
    node->bitmap_underlay = true;
    return true;
}
void cui_begin_box(cui_context *ui, cui_id id, cui_box b) {
    cui_core_begin_box(ui, id, b, NULL, 0, false);
}
void cui_begin_portal(cui_context *ui, cui_id id, cui_box box, cui_rect bounds, int16_t layer) {
    if (!isfinite(bounds.x) || !isfinite(bounds.y) || !isfinite(bounds.w) || !isfinite(bounds.h) ||
        bounds.w < 0 || bounds.h < 0 || layer <= 0) {
        /* Preserve the begin/end stack contract while suppressing malformed content. */
        if (!cui_core_active(ui))
            return;
        size_t previous_depth = ui->depth;
        cui_begin_box(ui, id, (cui_box){0});
        if (!ui->overflow_depth && ui->depth > previous_depth && ui->opened[ui->depth - 1]) {
            Clay__CloseElement();
            ui->opened[ui->depth - 1] = false;
        }
        cui_core_fail(ui, CUI_ERROR_LAYOUT);
        return;
    }
    box.width = bounds.w;
    box.height = bounds.h;
    box.width_percent = box.height_percent = false;
    cui_core_begin_box(ui, id, box, &bounds, layer, false);
}
void cui_begin_absolute_box(cui_context *ui, cui_id id, cui_box box, cui_rect bounds) {
    if (!ui || !ui->in_frame)
        return;
    if (!ui->depth || !isfinite(bounds.x) || !isfinite(bounds.y) || !isfinite(bounds.w) ||
        !isfinite(bounds.h) || (bounds.w < 0 && bounds.w != -1) ||
        (bounds.h < 0 && bounds.h != -1)) {
        /* Reuse the balanced malformed-portal suppression path. */
        cui_begin_portal(ui, id, box, (cui_rect){0, 0, -1, 0}, 1);
        return;
    }
    box.width = bounds.w;
    box.height = bounds.h;
    box.fixed_width = bounds.w >= 0;
    box.fixed_height = bounds.h >= 0;
    box.width_percent = box.height_percent = false;
    cui_core_begin_box(ui, id, box, &bounds, 0, true);
}
void cui_core_attach_open_box_bottom(cui_context *ui) {
    if (!cui_frame_is_submitting(ui) || !ui->depth || ui->overflow_depth ||
        !ui->opened[ui->depth - 1] || ui->clay->booleanWarnings.maxElementsExceeded)
        return;
    cui_core_select_context(ui);
    Clay_FloatingElementConfig *floating = &Clay__GetOpenLayoutElement()->config.floating;
    if (floating->attachTo == CLAY_ATTACH_TO_PARENT)
        floating->attachPoints = (Clay_FloatingAttachPoints){
            .element = CLAY_ATTACH_POINT_LEFT_BOTTOM, .parent = CLAY_ATTACH_POINT_LEFT_BOTTOM};
}
void cui_end_box(cui_context *ui) {
    if (!cui_core_active(ui))
        return;
    if (ui->overflow_depth) {
        ui->overflow_depth--;
        return;
    }
    if (!ui->depth) {
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        return;
    }
    if (ui->opened[--ui->depth])
        Clay__CloseElement();
}
static bool cui_core_text_defaults_available(const cui_context *ui) {
    return cui_frame_is_submitting(ui) && ui->depth && !ui->overflow_depth &&
           ui->opened[ui->depth - 1];
}
static cui_text_defaults_v2 cui_core_parent_text_defaults(const cui_context *ui) {
    return ui->depth > 1 ? ui->text_defaults[ui->depth - 2] : (cui_text_defaults_v2){0};
}
bool cui_set_text_defaults(cui_context *ui, cui_text_defaults defaults) {
    if (!cui_core_mutation(ui) || !cui_core_text_defaults_available(ui) ||
        !isfinite(defaults.font_size) || defaults.font_size < 0 || defaults.font_size > 4096)
        return false;
    const uint32_t legacy = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_COLOR;
    cui_text_defaults_v2 parent = cui_core_parent_text_defaults(ui);
    cui_text_defaults_v2 *current = &ui->text_defaults[ui->depth - 1];
    current->fields = (current->fields & ~legacy) | (parent.fields & legacy);
    current->font_size = parent.font_size;
    current->color = parent.color;
    if (defaults.font_size > 0) {
        current->fields |= CUI_TEXT_DEFAULT_FONT_SIZE;
        current->font_size = defaults.font_size;
    }
    if (defaults.custom_color) {
        current->fields |= CUI_TEXT_DEFAULT_COLOR;
        current->color = defaults.color;
    }
    return true;
}
cui_text_defaults cui_get_text_defaults(const cui_context *ui) {
    cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    return (cui_text_defaults){.font_size = defaults.font_size,
                               .color = defaults.color,
                               .custom_color = (defaults.fields & CUI_TEXT_DEFAULT_COLOR) != 0};
}
cui_text_defaults_v2 cui_core_merge_text_defaults(cui_text_defaults_v2 resolved,
                                                  cui_text_defaults_v2 o) {
    resolved.fields |= o.fields;
    if (o.fields & CUI_TEXT_DEFAULT_FONT_SIZE)
        resolved.font_size = o.font_size;
    if (o.fields & CUI_TEXT_DEFAULT_COLOR)
        resolved.color = o.color;
    if (o.fields & CUI_TEXT_DEFAULT_FAMILY)
        resolved.style.family = o.style.family;
    if (o.fields & CUI_TEXT_DEFAULT_WEIGHT)
        resolved.style.weight = o.style.weight;
    if (o.fields & CUI_TEXT_DEFAULT_ITALIC)
        resolved.style.italic = o.style.italic;
    if (o.fields & CUI_TEXT_DEFAULT_MONOSPACE)
        resolved.style.monospace = o.style.monospace;
    if (o.fields & CUI_TEXT_DEFAULT_LETTER_SPACING)
        resolved.style.letter_spacing = o.style.letter_spacing;
    if (o.fields & CUI_TEXT_DEFAULT_LINE_HEIGHT)
        resolved.line_height = o.line_height;
    return resolved;
}
bool cui_core_text_defaults_valid(const cui_context *ui, cui_text_defaults_v2 o) {
    const uint32_t known = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_COLOR |
                           CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                           CUI_TEXT_DEFAULT_ITALIC | CUI_TEXT_DEFAULT_MONOSPACE |
                           CUI_TEXT_DEFAULT_LETTER_SPACING | CUI_TEXT_DEFAULT_LINE_HEIGHT;
    return !(o.fields & ~known) &&
           (!(o.fields & CUI_TEXT_DEFAULT_FONT_SIZE) ||
            (o.font_size >= 0 && o.font_size <= 4096)) &&
           (!(o.fields & CUI_TEXT_DEFAULT_LINE_HEIGHT) ||
            (o.line_height >= 0 && o.line_height <= 65535)) &&
           (!(o.fields & CUI_TEXT_DEFAULT_WEIGHT) ||
            (o.style.weight >= CUI_TEXT_WEIGHT_NORMAL && o.style.weight < CUI_TEXT_WEIGHT_COUNT)) &&
           (!(o.fields & CUI_TEXT_DEFAULT_LETTER_SPACING) ||
            (isfinite(o.style.letter_spacing) && cui_core_tracking_supported(ui, o.style)));
}
bool cui_set_text_defaults_v2(cui_context *ui, cui_text_defaults_v2 o) {
    if (!cui_core_mutation(ui) || !cui_core_text_defaults_available(ui) ||
        !cui_core_text_defaults_valid(ui, o))
        return false;
    ui->text_defaults[ui->depth - 1] =
        cui_core_merge_text_defaults(cui_core_parent_text_defaults(ui), o);
    return true;
}
cui_text_defaults_v2 cui_get_text_defaults_v2(const cui_context *ui) {
    return cui_core_text_defaults_available(ui) ? ui->text_defaults[ui->depth - 1]
                                                : (cui_text_defaults_v2){0};
}
static cui_str cui_core_copy_string(cui_context *ui, cui_str s) {
    if (!s.length)
        return (cui_str){"", 0};
    if (!s.data || s.length > (size_t)INT32_MAX ||
        s.length >= ui->config.frame_bytes - ui->string_used) {
        cui_core_capacity(ui, "frame strings", 0, ui->string_used,
                          s.length == SIZE_MAX ? SIZE_MAX : s.length + 1, ui->config.frame_bytes);
        return (cui_str){"", 0};
    }
    char *p = ui->strings + ui->string_used;
    memcpy(p, s.data, s.length);
    p[s.length] = 0;
    ui->string_used += s.length + 1;
    return (cui_str){p, s.length};
}
static uint16_t cui_core_text_style_id(cui_context *ui, float size, float line_height,
                                       cui_text_style style) {
    for (size_t i = 0; i < ui->text_style_count; i++)
        if (ui->text_styles[i].size == size && ui->text_styles[i].line_height == line_height &&
            ui->text_styles[i].style.weight == style.weight &&
            ui->text_styles[i].style.italic == style.italic &&
            ui->text_styles[i].style.monospace == style.monospace &&
            ui->text_styles[i].style.family == style.family &&
            ui->text_styles[i].style.letter_spacing == style.letter_spacing)
            return (uint16_t)(i + 1);
    if (ui->text_style_count == ui->text_style_capacity) {
        cui_core_capacity(ui, "text styles", 0, ui->text_style_count, 1, ui->text_style_capacity);
        return 0;
    }
    ui->text_styles[ui->text_style_count++] = (cui_core_text_style){size, line_height, style};
    return (uint16_t)ui->text_style_count;
}
static bool cui_core_layout_text_style(cui_context *ui, float size, float line_height,
                                       cui_text_style type, Clay_TextElementConfig *config) {
    const bool styled = size != floorf(size) || line_height != floorf(line_height) || type.weight ||
                        type.italic || type.monospace || type.family || type.letter_spacing;
    const uint16_t style = styled ? cui_core_text_style_id(ui, size, line_height, type) : 0;
    if (styled && !style)
        return false;
    config->fontSize = cui_core_scalar(size);
    config->fontId = style;
    config->lineHeight = style ? 0 : cui_core_scalar(line_height);
    return true;
}

bool cui_core_fitting_text_widths(cui_context *ui, cui_str text, float size, float line_height,
                                  cui_text_style style, float *preferred, float *minimum) {
    /* Paragraph tracking builds a different text source before entering layout. */
    if (!cui_frame_is_submitting(ui) || (!text.data && text.length) || text.length > INT32_MAX ||
        !isfinite(size) || size <= 0 || !isfinite(line_height) || line_height < 0 ||
        !cui_core_text_style_valid(style) || style.letter_spacing != 0)
        return false;
    Clay_TextElementConfig config = {.wrapMode = CLAY_TEXT_WRAP_WORDS};
    if (!cui_core_layout_text_style(ui, fminf(size, 65535), fminf(line_height, 65535), style,
                                    &config))
        return false;
    cui_core_select_context(ui);
    Clay_String source = {false, (int32_t)text.length, text.data ? text.data : ""};
    const Clay__MeasureTextCacheItem *measured = Clay__MeasureTextCached(&source, &config);
    if (ui->error != CUI_OK || !isfinite(measured->unwrappedDimensions.width) ||
        measured->unwrappedDimensions.width < 0 ||
        (minimum && (!isfinite(measured->minWidth) || measured->minWidth < 0)))
        return false;
    if (preferred)
        *preferred = measured->unwrappedDimensions.width;
    if (minimum)
        *minimum = measured->minWidth;
    return true;
}

bool cui_core_preferred_text_width(cui_context *ui, cui_str text, float size, float line_height,
                                   cui_text_style style, float *width) {
    return cui_core_fitting_text_widths(ui, text, size, line_height, style, width, NULL);
}

bool cui_core_measure_fitting_text_height(cui_context *ui, cui_str text, float size,
                                          float line_height, cui_text_style style, float width,
                                          float *height) {
    if (!cui_frame_is_submitting(ui) || (!text.data && text.length) || text.length > INT32_MAX ||
        !isfinite(size) || size <= 0 || !isfinite(line_height) || line_height < 0 ||
        !isfinite(width) || width <= 0 || !cui_core_text_style_valid(style) ||
        style.letter_spacing != 0)
        return false;
    Clay_LayoutElement element = {.textConfig = {.wrapMode = CLAY_TEXT_WRAP_WORDS}};
    if (!cui_core_layout_text_style(ui, fminf(size, 65535), fminf(line_height, 65535), style,
                                    &element.textConfig))
        return false;
    cui_core_select_context(ui);
    Clay_String source = {false, (int32_t)text.length, text.data ? text.data : ""};
    const Clay__MeasureTextCacheItem *measured =
        Clay__MeasureTextCached(&source, &element.textConfig);
    if (ui->error != CUI_OK)
        return false;
    element.textElementData.text = source;
    element.textElementData.preferredDimensions = measured->unwrappedDimensions;
    /* Match the off-axis clamp of an intrinsic text box inside a Column. */
    element.dimensions.width =
        fmaxf(measured->minWidth, fminf(measured->unwrappedDimensions.width, width));
    const float row_height = element.textConfig.lineHeight > 0
                                 ? (float)element.textConfig.lineHeight
                                 : measured->unwrappedDimensions.height;
    element.dimensions.height = row_height;
    Clay__WrapMeasuredText(ui->clay, &element, measured, row_height, false);
    *height = element.dimensions.height;
    return true;
}

/* Exact gpui-pre 0.3.8 LineWrapper::is_word_char classifier. Policy adapted
 * from Copyright 2022-2025 Zed Industries, Inc., Apache-2.0; attribution and
 * full license in docs/UNICODE_WRAP.md. This is a source policy, not Unicode
 * default word breaking or CSS/UAX14 line breaking. */
static bool cui_core_wrap_word(uint32_t c) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
        (c >= 0xc0 && c <= 0x24f) || (c >= 0x400 && c <= 0x4ff) || (c >= 0x1e00 && c <= 0x1eff) ||
        (c >= 0x300 && c <= 0x36f) || (c >= 0x980 && c <= 0x9ff))
        return true;
    switch (c) {
    case '-':
    case '_':
    case '.':
    case '\'':
    case 0x2019:
    case 0x2018:
    case '$':
    case '%':
    case '@':
    case '#':
    case '^':
    case '~':
    case ',':
    case '=':
    case ':':
    case ';':
    case '!':
    case ')':
    case ']':
    case '}':
    case '"':
    case 0x201d:
    case 0xbb:
    case 0x2026:
    case 0x22ef:
    case 0x202f:
    case 0xa0:
    case 0x2011:
        return true;
    default:
        return false;
    }
}
static int cui_core_wrap_rect_compare(const void *a, const void *b) {
    const cui_text_selection_rect *left = a, *right = b;
    if (left->byte_start != right->byte_start)
        return left->byte_start < right->byte_start ? -1 : 1;
    if (left->byte_end != right->byte_end)
        return left->byte_end < right->byte_end ? -1 : 1;
    return 0;
}
static float cui_core_measure_wrap_slice(cui_context *ui, cui_str text, float size,
                                         cui_text_style style, float fallback) {
    cui_size measured = cui_measure_text_ex(ui, text, size, style);
    /* An unavailable host measurement returns zero in both dimensions. */
    return measured.width > 0 || measured.height > 0 ? measured.width : fallback;
}

static bool cui_core_wrap_prepare(cui_context *ui, cui_text_line_source source, float size,
                                  cui_text_style style, cui_core_text_preparation *out) {
    size_t capacity = 0, offset = source.byte_start;
    while (offset < source.byte_end) {
        size_t next = cui_core_grapheme_next_valid(source.paragraph, offset);
        if (next == SIZE_MAX || next <= offset || next > source.byte_end)
            return false;
        ++capacity;
        offset = next;
    }
    if (capacity > ui->config.frame_bytes / sizeof(cui_core_wrap_cluster)) {
        cui_core_fail(ui, CUI_ERROR_CAPACITY);
        return false;
    }
    cui_core_wrap_cluster *clusters = capacity ? malloc(capacity * sizeof(*clusters)) : NULL;
    if (capacity && !clusters)
        return false;
    cui_text_geometry geometry = {0};
    cui_text_selection_rect *rects = NULL;
    size_t rect_count = 0;
    ++ui->measuring_depth;
    const bool contextual =
        cui_has_text_geometry_line(ui) &&
        cui_get_text_geometry_line(ui, source, size, style, &geometry) == CUI_TEXT_LAYOUT_OK;
    bool shaped = contextual;
    if (shaped) {
        shaped = geometry.ops->selection(geometry.session, source.byte_start, source.byte_end, NULL,
                                         0, &rect_count) == CUI_TEXT_LAYOUT_OK;
        if (shaped && rect_count > ui->config.frame_bytes / sizeof(*rects)) {
            cui_core_fail(ui, CUI_ERROR_CAPACITY);
            free(clusters);
            cui_release_text_geometry(&geometry);
            --ui->measuring_depth;
            return false;
        }
        if (shaped && !rect_count && source.byte_start != source.byte_end)
            shaped = false;
        if (shaped && rect_count) {
            rects = malloc(rect_count * sizeof(*rects));
            if (!rects) {
                free(clusters);
                cui_release_text_geometry(&geometry);
                --ui->measuring_depth;
                return false;
            }
            size_t written = rect_count;
            shaped = geometry.ops->selection(geometry.session, source.byte_start, source.byte_end,
                                             rects, rect_count, &written) == CUI_TEXT_LAYOUT_OK &&
                     written == rect_count;
            if (shaped) {
                for (size_t i = 0; i < rect_count; ++i)
                    if (rects[i].byte_start < source.byte_start ||
                        rects[i].byte_end > source.byte_end ||
                        rects[i].byte_start >= rects[i].byte_end || !isfinite(rects[i].bounds.w) ||
                        rects[i].bounds.w < 0)
                        shaped = false;
                if (shaped)
                    qsort(rects, rect_count, sizeof(*rects), cui_core_wrap_rect_compare);
            }
        }
    }
    if (!shaped && style.letter_spacing != 0) {
        free(rects);
        free(clusters);
        cui_release_text_geometry(&geometry);
        --ui->measuring_depth;
        return false;
    }
    size_t n = 0, ri = 0;
    float accumulated = 0;
    offset = source.byte_start;
    while (offset < source.byte_end) {
        size_t end = cui_core_grapheme_next_valid(source.paragraph, offset);
        float advance = 0;
        if (shaped) {
            /* Union grapheme and shaped-cluster boundaries: a ligature, combining
             * sequence or emoji sequence can never be cut by fallback wrapping. */
            size_t r = ri;
            while (r < rect_count && rects[r].byte_start < end) {
                size_t wanted = rects[r].byte_end;
                while (end < wanted)
                    end = cui_core_grapheme_next_valid(source.paragraph, end);
                advance += rects[r].bounds.w;
                ++r;
            }
            ri = r;
        } else {
            cui_size measured = cui_measure_text_ex(
                ui, (cui_str){source.paragraph.data + offset, end - offset}, size, style);
            advance = measured.width;
        }
        size_t scalar_offset = offset;
        uint32_t character = 0;
        (void)cui_core_text_scalar(source.paragraph, &scalar_offset, &character);
        accumulated += advance;
        if (!isfinite(advance) || !isfinite(accumulated)) {
            free(rects);
            free(clusters);
            cui_release_text_geometry(&geometry);
            --ui->measuring_depth;
            return false;
        }
        clusters[n++] = (cui_core_wrap_cluster){offset, end, advance, character};
        offset = end;
    }
    const bool measure_rows = !contextual && (ui->config.measure_styled || ui->config.measure);
    float width = contextual ? geometry.width : accumulated;
    if (measure_rows && n > 1) {
        cui_str slice = {source.paragraph.data + source.byte_start,
                         source.byte_end - source.byte_start};
        width = cui_core_measure_wrap_slice(ui, slice, size, style, accumulated);
    }
    *out = (cui_core_text_preparation){.clusters = clusters,
                                       .cluster_count = n,
                                       .line_width = width,
                                       .measure_rows = measure_rows};
    free(rects);
    cui_release_text_geometry(&geometry);
    --ui->measuring_depth;
    return true;
}
static bool cui_core_measure_tracked_line(cui_context *ui, cui_text_line_source source, float size,
                                          cui_text_style style, float *width) {
    cui_text_geometry geometry = {0};
    if (cui_get_text_geometry_line(ui, source, size, style, &geometry) != CUI_TEXT_LAYOUT_OK)
        return false;
    *width = geometry.width;
    cui_release_text_geometry(&geometry);
    return true;
}

static bool cui_core_uses_custom_wrap(const cui_core_text_source *record) {
    return record && record->source.byte_start < record->source.byte_end &&
           (record->wrap_cluster_count || record->style.letter_spacing != 0);
}
/* Tracking must be resolved for this exact contextual line: a wrap removes
 * its final gap and may change joining at the new boundary. */
static float cui_core_wrap_width(cui_context *ui, const cui_core_text_source *record, size_t first,
                                 size_t last) {
    if (first == 0 && last == record->wrap_cluster_count)
        return record->line_width;
    if (record->style.letter_spacing != 0) {
        cui_text_line_source source = record->source;
        source.byte_start = record->wrap_clusters[first].start;
        source.byte_end = record->wrap_clusters[last - 1].end;
        float width;
        if (!cui_core_measure_tracked_line(ui, source, record->size, record->style, &width)) {
            cui_core_fail(ui, CUI_ERROR_LAYOUT);
            ui->layout_failed = true;
            return 0;
        }
        return width;
    }
    float width = 0;
    for (size_t i = first; i < last; ++i)
        width += record->wrap_clusters[i].advance;
    return width;
}
static float cui_core_measure_wrap_range(cui_context *ui, const cui_core_text_source *record,
                                         size_t first, size_t last, float estimate) {
    const size_t start = record->wrap_clusters[first].start;
    const size_t end = record->wrap_clusters[last - 1].end;
    const cui_str slice = {record->source.paragraph.data + start, end - start};
    return cui_core_measure_wrap_slice(ui, slice, record->size, record->style, estimate);
}
static float cui_core_custom_text_min_width(Clay_String *text, Clay_Dimensions *dimensions,
                                            void *user) {
    const cui_context *ui = user;
    if (ui->resolving_layout || !ui->text_source_count)
        return -1;
    /* Clay calls this while opening the element, just after Core appends its record. */
    const cui_core_text_source *record = &ui->text_sources[ui->text_source_count - 1];
    if (record->submitted != text->chars || !cui_core_uses_custom_wrap(record))
        return -1;
    dimensions->width = record->line_width;
    return record->wrap == CUI_TEXT_WRAP_NONE ? record->line_width : 0;
}
typedef struct {
    size_t first, last;
    float width;
} cui_core_wrap_row;
typedef struct {
    float width;
    size_t count, capacity;
    /* A height probe counts the same rows without emitting Clay lines. */
    Clay_Context *clay;
    Clay_String text;
    float line_height;
    /* A preview stops collecting rows once its caller has enough evidence. */
    cui_core_wrap_row *rows;
} cui_core_wrap_rows_output;

static bool cui_core_custom_wrap_emit(cui_context *ui, const cui_core_text_source *record,
                                      size_t first, size_t last,
                                      cui_core_wrap_rows_output *output) {
    if (output->count >= output->capacity) {
        if (output->rows)
            return true;
        cui_core_fail(ui, CUI_ERROR_CAPACITY);
        ui->layout_failed = true;
        return false;
    }
    float width = cui_core_wrap_width(ui, record, first, last);
    if (ui->layout_failed)
        return false;
    const bool slice = first != 0 || last != record->wrap_cluster_count;
    if (slice && record->measure_rows && last - first > 1)
        width = cui_core_measure_wrap_range(ui, record, first, last, width);
    if (record->measure_rows && record->wrap != CUI_TEXT_WRAP_NONE && last - first > 1 &&
        width > output->width) {
        /* A joined run can be wider than the sum of isolated graphemes. Subdivide
         * the estimated row, bounding recursion even for nonmonotonic advances. */
        size_t middle = first + (last - first + 1) / 2;
        return cui_core_custom_wrap_emit(ui, record, first, middle, output) &&
               cui_core_custom_wrap_emit(ui, record, middle, last, output);
    }
    if (output->clay) {
        Clay_String text = output->text;
        if (slice) {
            const cui_core_wrap_cluster *clusters = record->wrap_clusters;
            const size_t start = clusters[first].start - record->source.byte_start;
            const size_t end = clusters[last - 1].end - record->source.byte_start;
            text = (Clay_String){false, (int32_t)(end - start), record->submitted + start};
        }
        Clay__WrappedTextLine line = {{width, output->line_height}, text};
        Clay__WrappedTextLineArray_Add(&output->clay->wrappedTextLines, line);
    }
    if (output->rows)
        output->rows[output->count] = (cui_core_wrap_row){first, last, width};
    ++output->count;
    return true;
}
static bool cui_core_custom_wrap_rows(cui_context *ui, const cui_core_text_source *record,
                                      cui_core_wrap_rows_output *output) {
    /* Check the complete shaped line before trying isolated-cluster advances. */
    if (record->wrap == CUI_TEXT_WRAP_NONE || record->line_width <= output->width)
        return cui_core_custom_wrap_emit(ui, record, 0, record->wrap_cluster_count, output);
    const cui_core_wrap_cluster *clusters = record->wrap_clusters;
    size_t last = 0, candidate = SIZE_MAX;
    float row_advance = 0;
    unsigned rechecks = 0;
    bool first_nonspace = false;
    for (size_t i = 0; i < record->wrap_cluster_count;) {
        if (record->wrap == CUI_TEXT_WRAP_WORDS) {
            uint32_t c = clusters[i].character;
            if (i > last && first_nonspace && c != ' ' &&
                (clusters[i - 1].character == ' ' || !cui_core_wrap_word(c)))
                candidate = i;
            first_nonspace |= c != ' ';
        }
        float advance = row_advance + clusters[i].advance;
        if (i == last) {
            /* Even an oversized first cluster stays intact. Measure its final range. */
            row_advance = advance;
            ++i;
            continue;
        }
        const bool whole_line =
            record->measure_rows && last == 0 && i + 1 == record->wrap_cluster_count;
        float candidate_width = (record->style.letter_spacing != 0 || whole_line)
                                    ? cui_core_wrap_width(ui, record, last, i + 1)
                                    : advance;
        if (ui->layout_failed)
            return false;
        if (candidate_width > output->width) {
            if (record->measure_rows && !whole_line && rechecks < 2) {
                /* Kerning and joining can make an apparent overflow fit. Rebase
                 * the estimate on the shaped prefix. Bound each row to two
                 * checks so measuring growing prefixes stays affordable. */
                ++rechecks;
                const float measured =
                    cui_core_measure_wrap_range(ui, record, last, i + 1, candidate_width);
                if (measured <= output->width) {
                    row_advance = measured;
                    ++i;
                    continue;
                }
            }
            size_t next = candidate != SIZE_MAX ? candidate : i;
            if (!cui_core_custom_wrap_emit(ui, record, last, next, output))
                return false;
            if (output->rows && output->count == output->capacity)
                return true;
            /* A word moved to a new row can still be wider than the pane.
             * Revisit its clusters with the new line start and measurements. */
            last = next;
            i = next;
            row_advance = 0;
            candidate = SIZE_MAX;
            rechecks = 0;
            continue;
        }
        row_advance = advance;
        ++i;
    }
    return cui_core_custom_wrap_emit(ui, record, last, record->wrap_cluster_count, output);
}
static bool cui_core_custom_text_wrap(Clay_Context *context, Clay_LayoutElement *element,
                                      float height, void *user) {
    cui_context *ui = user;
    cui_core_text_source *record = element->textConfig.userData;
    if (record && element->textConfig.lineHeight > 0 &&
        record->paint.kind == CUI_TEXT_PAINT_LINEAR &&
        record->paint.anchor == CUI_TEXT_ANCHOR_LINE) {
        /* Clay shifts the draw origin to center ink in a line with explicit height. */
        record->gradient_line_offset =
            (height - element->textElementData.preferredDimensions.height) * .5f;
    }
    if (!cui_core_uses_custom_wrap(record))
        return false;
    const int32_t before = context->wrappedTextLines.length;
    cui_core_wrap_rows_output output = {
        .width = element->dimensions.width,
        .capacity = (size_t)(context->wrappedTextLines.capacity - before),
        .clay = context,
        .text = element->textElementData.text,
        .line_height = height,
    };
    if (!cui_core_custom_wrap_rows(ui, record, &output)) {
        /* The frame fails as a whole. Discard this element's partial rows. */
        context->wrappedTextLines.length = before;
        element->textElementData.wrappedLines.length = 0;
        return true;
    }
    element->textElementData.wrappedLines.length = (int32_t)output.count;
    element->dimensions.height = height * (float)output.count;
    return true;
}

static void cui_core_text(cui_context *ui, cui_str t, float size, cui_color c, float line_height,
                          cui_text_style text_style, cui_text_wrap_mode wrap,
                          const cui_text_line_source *source, const cui_text_color_span *colors,
                          size_t color_count, const cui_core_text_preparation *preparation) {
    if (!cui_core_active(ui))
        return;
    if (!cui_core_text_style_valid(text_style) || !cui_core_tracking_supported(ui, text_style))
        return;
    float line_width = preparation ? preparation->line_width : 0;
    const size_t wrap_count = preparation ? preparation->cluster_count : 0;
    if (!preparation && text_style.letter_spacing != 0) {
        cui_text_line_source line = source ? *source : (cui_text_line_source){t, 0, t.length};
        if (!cui_core_measure_tracked_line(ui, line, size, text_style, &line_width))
            return;
    }
    if (ui->overflow_depth || (ui->depth && !ui->opened[ui->depth - 1]))
        return;
    if (ui->element_count == ui->config.max_elements) {
        cui_core_capacity(ui, "text elements", 0, ui->element_count, 1, ui->config.max_elements);
        return;
    }
    size = isfinite(size) ? fminf(65535, fmaxf(0, size)) : 0;
    line_height = isfinite(line_height) ? fminf(65535, fmaxf(0, line_height)) : 0;
    cui_str original = source ? source->paragraph : t;
    cui_str retained_paragraph = {0};
    if (source)
        for (size_t i = 0; i < ui->text_source_count; i++) {
            cui_str candidate = ui->text_sources[i].source.paragraph;
            if (candidate.length == original.length &&
                (!original.length || !memcmp(candidate.data, original.data, original.length))) {
                retained_paragraph = candidate;
                break;
            }
        }
    size_t available = ui->config.frame_bytes - ui->string_used;
    size_t paragraph_bytes = retained_paragraph.data || !original.length ? 0 : original.length + 1;
    size_t line_bytes = source ? source->byte_end - source->byte_start + 1 : 0;
    size_t wrap_bytes = wrap_count * sizeof(cui_core_wrap_cluster);
    size_t wrap_padding =
        wrap_count
            ? (_Alignof(cui_core_wrap_cluster) -
               (ui->string_used + paragraph_bytes + line_bytes) % _Alignof(cui_core_wrap_cluster)) %
                  _Alignof(cui_core_wrap_cluster)
            : 0;
    if ((!original.data && original.length) || original.length > INT32_MAX ||
        paragraph_bytes > available || line_bytes > available - paragraph_bytes ||
        wrap_padding > available - paragraph_bytes - line_bytes ||
        wrap_bytes > available - paragraph_bytes - line_bytes - wrap_padding) {
        cui_core_capacity(ui, "text source bytes", 0, ui->string_used,
                          paragraph_bytes + line_bytes + wrap_padding + wrap_bytes,
                          ui->config.frame_bytes);
        return;
    }
    Clay_TextElementConfig config = {.wrapMode = wrap == CUI_TEXT_WRAP_NONE ? CLAY_TEXT_WRAP_NONE
                                                                            : CLAY_TEXT_WRAP_WORDS,
                                     .textColor = {c.r, c.g, c.b, c.a}};
    if (!cui_core_layout_text_style(ui, size, line_height, text_style, &config))
        return;
    ui->element_count++;
    original = retained_paragraph.data ? retained_paragraph : cui_core_copy_string(ui, original);
    cui_text_line_source retained =
        source ? *source : (cui_text_line_source){original, 0, original.length};
    retained.paragraph = original;
    if (source) {
        /* Unique slice storage gives Clay exact submission identity even when shared
         * paragraphs have the same start with different ranges/styles/colors. */
        char *slice = ui->strings + ui->string_used;
        size_t length = source->byte_end - source->byte_start;
        if (length)
            memcpy(slice, original.data + source->byte_start, length);
        slice[length] = 0;
        ui->string_used += length + 1;
        t = (cui_str){slice, length};
    } else
        t = original;
    const cui_core_wrap_cluster *retained_clusters = NULL;
    if (wrap_count) {
        cui_core_wrap_cluster *copy = (void *)(ui->strings + ui->string_used + wrap_padding);
        memcpy(copy, preparation->clusters, wrap_bytes);
        ui->string_used += wrap_padding + wrap_bytes;
        retained_clusters = copy;
    }
    const void *owner = ui->depth ? &ui->nodes[ui->node_stack[ui->depth - 1]] : NULL;
    cui_core_text_source *record = &ui->text_sources[ui->text_source_count++];
    *record = (cui_core_text_source){.submitted = t.data,
                                     .source = retained,
                                     .paint_owner = cui_core_layout_only(ui) ? ui : owner,
                                     .colors = colors,
                                     .color_count = color_count,
                                     .wrap_clusters = retained_clusters,
                                     .wrap_cluster_count = wrap_count,
                                     .style = text_style,
                                     .size = size,
                                     .line_width = line_width,
                                     .wrap = wrap,
                                     .measure_rows = preparation && preparation->measure_rows,
                                     .single_paragraph = source != NULL};
    config.userData = record;
    Clay__OpenTextElement((Clay_String){false, (int32_t)t.length, t.data}, config);
}
bool cui_text_context_line(cui_context *ui, cui_text_line_source source, float size,
                           cui_color color, float line_height, cui_text_style style) {
    if (!ui || !cui_text_line_source_valid(source) || !isfinite(size) || size <= 0 ||
        !isfinite(line_height) || line_height < 0 || !cui_core_text_style_valid(style))
        return false;
    size_t before = ui->text_source_count;
    cui_core_text(ui, (cui_str){0}, size, color, line_height, style, CUI_TEXT_WRAP_NONE, &source,
                  NULL, 0, NULL);
    return ui->text_source_count != before;
}
bool cui_text_context_line_colored(cui_context *ui, cui_text_line_source source, float size,
                                   cui_color color, float line_height, cui_text_style style,
                                   const cui_text_color_span *colors, size_t count) {
    if (!ui || !cui_frame_active(ui) || !cui_text_line_source_valid(source) || (!colors && count) ||
        !isfinite(size) || size <= 0 || !isfinite(line_height) || line_height < 0 ||
        !cui_core_text_style_valid(style))
        return false;
    size_t scan = source.byte_start;
    uint32_t cp;
    while (scan < source.byte_end)
        if (!cui_core_text_scalar(source.paragraph, &scan, &cp) || cp == 0x2028)
            return false;
    if (count > CUI_TEXT_COLOR_SPAN_MAX) {
        cui_core_capacity(ui, "text color spans", 0, 0, count, CUI_TEXT_COLOR_SPAN_MAX);
        return false;
    }
    if (!count)
        return cui_text_context_line(ui, source, size, color, line_height, style);
    size_t previous = source.byte_start;
    for (size_t i = 0; i < count; i++) {
        cui_text_line_source range = {source.paragraph, colors[i].byte_start, colors[i].byte_end};
        if (range.byte_start < previous || range.byte_end > source.byte_end ||
            !cui_text_line_source_valid(range))
            return false;
        previous = range.byte_end;
    }
    size_t padding =
        (_Alignof(cui_text_color_span) - ui->string_used % _Alignof(cui_text_color_span)) %
        _Alignof(cui_text_color_span);
    size_t available = ui->config.frame_bytes - ui->string_used;
    if (padding > available || count > (available - padding) / sizeof *colors) {
        cui_core_capacity(ui, "text color storage", 0, ui->string_used,
                          count * sizeof *colors + padding, ui->config.frame_bytes);
        return false;
    }
    size_t before_bytes = ui->string_used, before_count = ui->text_source_count;
    cui_text_color_span *copy = (void *)(ui->strings + ui->string_used + padding);
    if (count)
        memcpy(copy, colors, count * sizeof *colors);
    float opacity = ui->depth && !cui_core_layout_only(ui)
                        ? ui->nodes[ui->node_stack[ui->depth - 1]].opacity
                        : 1;
    for (size_t i = 0; i < count; i++)
        copy[i].color.a = (uint8_t)(copy[i].color.a * opacity);
    ui->string_used += padding + count * sizeof *colors;
    cui_core_text(ui, (cui_str){0}, size, color, line_height, style, CUI_TEXT_WRAP_NONE, &source,
                  copy, count, NULL);
    if (ui->text_source_count == before_count) {
        ui->string_used = before_bytes;
        return false;
    }
    return true;
}
typedef struct {
    size_t paragraph_start, paragraph_end, line_start, line_end;
    cui_core_text_preparation preparation;
} cui_core_paragraph_line;
static void cui_core_paragraph_lines_free(cui_core_paragraph_line *lines, size_t count) {
    if (lines)
        for (size_t i = 0; i < count; ++i)
            free(lines[i].preparation.clusters);
    free(lines);
}
typedef struct {
    cui_str text;
    size_t paragraph_start, paragraph_end, next_paragraph, next_line;
    bool new_paragraph;
} cui_core_paragraph_iterator;

static size_t cui_core_paragraph_line_count(cui_str text) {
    size_t offset = 0, count = 1;
    uint32_t previous = 0;
    while (offset < text.length) {
        uint32_t cp;
        if (!cui_core_text_scalar(text, &offset, &cp))
            return 0;
        if (cui_text_line_separator(cp) && !(cp == 10 && previous == 13))
            ++count;
        previous = cp;
    }
    return count;
}

/* Iterate after counting lines, propagating scalar decoding failures. */
static bool cui_core_next_paragraph_line(cui_core_paragraph_iterator *it,
                                         cui_core_paragraph_line *line) {
    if (it->new_paragraph) {
        it->paragraph_start = it->paragraph_end = it->next_line = it->next_paragraph;
        while (it->next_paragraph < it->text.length) {
            uint32_t cp;
            if (!cui_core_text_scalar(it->text, &it->next_paragraph, &cp))
                return false;
            if (cui_text_paragraph_separator(cp)) {
                if (cp == 13 && it->next_paragraph < it->text.length &&
                    it->text.data[it->next_paragraph] == '\n')
                    ++it->next_paragraph;
                break;
            }
            it->paragraph_end = it->next_paragraph;
        }
        it->new_paragraph = false;
    }
    *line = (cui_core_paragraph_line){.paragraph_start = it->paragraph_start,
                                      .paragraph_end = it->paragraph_end,
                                      .line_start = it->next_line,
                                      .line_end = it->paragraph_end};
    while (it->next_line < it->paragraph_end) {
        const size_t start = it->next_line;
        uint32_t cp;
        if (!cui_core_text_scalar(it->text, &it->next_line, &cp))
            return false;
        if (cp == 0x2028) {
            line->line_end = start;
            return true;
        }
    }
    it->new_paragraph = true;
    return true;
}

static cui_text_line_source cui_core_paragraph_source(cui_str text, cui_core_paragraph_line line) {
    return (cui_text_line_source){{text.length ? text.data + line.paragraph_start : "",
                                   line.paragraph_end - line.paragraph_start},
                                  line.line_start - line.paragraph_start,
                                  line.line_end - line.paragraph_start};
}

bool cui_core_preferred_paragraph_width(cui_context *ui, cui_str text, float size,
                                        float line_height, cui_text_style style, bool wrap,
                                        float *width) {
    if (!cui_frame_is_submitting(ui) || (!text.data && text.length) || text.length > INT32_MAX ||
        !isfinite(size) || size <= 0 || !isfinite(line_height) || line_height < 0 ||
        !cui_core_text_style_valid(style) || !cui_core_tracking_supported(ui, style))
        return false;
    const size_t count = cui_core_paragraph_line_count(text);
    if (!count || count >= ui->config.max_elements)
        return false;
    float preferred = 0;
    cui_core_paragraph_iterator iterator = {.text = text, .new_paragraph = true};
    for (size_t i = 0; i < count; ++i) {
        cui_core_paragraph_line line;
        if (!cui_core_next_paragraph_line(&iterator, &line))
            return false;
        if (line.line_start == line.line_end)
            continue;
        float line_width = 0;
        if (style.letter_spacing != 0) {
            if (!cui_core_measure_tracked_line(ui, cui_core_paragraph_source(text, line), size,
                                               style, &line_width))
                return false;
        } else if (wrap) {
            cui_core_text_preparation preparation = {0};
            if (!cui_core_wrap_prepare(ui, cui_core_paragraph_source(text, line), size, style,
                                       &preparation))
                return false;
            line_width = preparation.line_width;
            free(preparation.clusters);
        } else {
            const cui_str slice = {text.data + line.line_start, line.line_end - line.line_start};
            if (!cui_core_preferred_text_width(ui, slice, size, line_height, style, &line_width))
                return false;
        }
        preferred = fmaxf(preferred, line_width);
    }
    *width = preferred;
    return true;
}

static float cui_core_paragraph_empty_height(cui_context *ui, float size, float line_height,
                                             cui_text_style style) {
    return line_height > 0 ? line_height
                           : cui_measure_text_ex(ui, (cui_str){"", 0}, size, style).height;
}

bool cui_core_measure_paragraph_height(cui_context *ui, cui_str text, float size, float line_height,
                                       cui_text_style style, cui_text_wrap_mode wrap, float width,
                                       float *height) {
    if (!cui_frame_is_submitting(ui) || (!text.data && text.length) || text.length > INT32_MAX ||
        !isfinite(size) || size <= 0 || !isfinite(line_height) || line_height < 0 ||
        !isfinite(width) || width <= 0 || !cui_core_text_style_valid(style) ||
        !cui_core_tracking_supported(ui, style))
        return false;
    const size_t lines = cui_core_paragraph_line_count(text);
    if (!lines || lines >= ui->config.max_elements)
        return false;
    const float style_size = fminf(size, 65535);
    const float style_line_height = fminf(line_height, 65535);
    Clay_TextElementConfig config = {.wrapMode = wrap == CUI_TEXT_WRAP_NONE ? CLAY_TEXT_WRAP_NONE
                                                                            : CLAY_TEXT_WRAP_WORDS};
    if (!cui_core_layout_text_style(ui, style_size, style_line_height, style, &config))
        return false;
    cui_core_select_context(ui);
    cui_core_paragraph_iterator iterator = {.text = text, .new_paragraph = true};
    float extent = 0, empty_height = -1;
    for (size_t i = 0; i < lines; ++i) {
        cui_core_paragraph_line line;
        if (!cui_core_next_paragraph_line(&iterator, &line))
            return false;
        if (line.line_start == line.line_end) {
            if (empty_height < 0)
                empty_height =
                    cui_core_paragraph_empty_height(ui, style_size, style_line_height, style);
            extent += empty_height;
            continue;
        }
        Clay_String slice = {false, (int32_t)(line.line_end - line.line_start),
                             text.data + line.line_start};
        const float natural = Clay__MeasureTextCached(&slice, &config)->unwrappedDimensions.height;
        if (ui->error != CUI_OK)
            return false;
        const float row_height = config.lineHeight > 0 ? (float)config.lineHeight : natural;
        if (wrap == CUI_TEXT_WRAP_NONE) {
            extent += row_height;
            continue;
        }
        const cui_text_line_source source = cui_core_paragraph_source(text, line);
        cui_core_text_preparation prepared = {0};
        if (!cui_core_wrap_prepare(ui, source, size, style, &prepared))
            return false;
        cui_core_text_source record = {.source = source,
                                       .wrap_clusters = prepared.clusters,
                                       .wrap_cluster_count = prepared.cluster_count,
                                       .style = style,
                                       .size = style_size,
                                       .line_width = prepared.line_width,
                                       .wrap = wrap,
                                       .measure_rows = prepared.measure_rows};
        cui_core_wrap_rows_output output = {
            .width = width,
            .capacity = (size_t)ui->clay->wrappedTextLines.capacity,
        };
        const bool measured = cui_core_custom_wrap_rows(ui, &record, &output);
        free(prepared.clusters);
        if (!measured)
            return false;
        extent += row_height * (float)output.count;
    }
    *height = extent;
    return true;
}

typedef struct {
    size_t paragraph_start, paragraph_length, byte_start, byte_end;
    float width, height, natural_height;
    bool rtl;
} cui_core_clamp_row;

typedef struct {
    cui_text_clamp_options options;
    cui_text_gradient_stop stops[8];
    size_t count;
    float height, marker_width, marker_height;
    bool truncated;
} cui_core_clamp_header;

typedef struct {
    cui_core_clamp_header header;
    cui_core_clamp_row rows[CUI_TEXT_CLAMP_MAX_LINES];
} cui_core_clamp_plan;

static bool cui_core_make_clamp_plan(cui_context *ui, cui_str text, cui_text_clamp_options options,
                                     cui_core_clamp_plan *plan) {
    if (!cui_frame_is_submitting(ui) || (!text.data && text.length) || text.length > INT32_MAX ||
        !isfinite(options.width) || options.width <= 0 || !isfinite(options.font_size) ||
        options.font_size <= 0 || options.font_size > 65535 || !isfinite(options.line_height) ||
        options.line_height < 0 || options.line_height > 65535 ||
        options.alignment < CUI_TEXT_ALIGN_LEFT || options.alignment > CUI_TEXT_ALIGN_END ||
        (options.wrap != CUI_TEXT_WRAP_WORDS && options.wrap != CUI_TEXT_WRAP_ANYWHERE) ||
        !options.max_lines || options.max_lines > CUI_TEXT_CLAMP_MAX_LINES ||
        !cui_core_text_style_valid(options.style) ||
        !cui_core_tracking_supported(ui, options.style))
        return false;
    const size_t hard_lines = cui_core_paragraph_line_count(text);
    if (!hard_lines)
        return false;

    cui_core_paragraph_iterator iterator = {.text = text, .new_paragraph = true};
    for (size_t i = 0; i < hard_lines; ++i) {
        if (plan->header.count == options.max_lines) {
            plan->header.truncated = true;
            break;
        }
        cui_core_paragraph_line line;
        if (!cui_core_next_paragraph_line(&iterator, &line))
            return false;
        const cui_text_line_source source = cui_core_paragraph_source(text, line);
        const cui_str slice = {source.paragraph.data + source.byte_start,
                               source.byte_end - source.byte_start};
        const cui_size natural = cui_measure_text_ex(ui, slice, options.font_size, options.style);
        const float height = options.line_height > 0 ? options.line_height : natural.height;
        const cui_core_clamp_row base = {
            .paragraph_start = line.paragraph_start,
            .paragraph_length = source.paragraph.length,
            .byte_start = source.byte_start,
            .byte_end = source.byte_end,
            .height = height,
            .natural_height = natural.height,
            .rtl = cui_core_paragraph_rtl(source.paragraph),
        };
        if (!slice.length) {
            plan->rows[plan->header.count++] = base;
            plan->header.height += height;
            continue;
        }

        cui_core_text_preparation preparation;
        if (!cui_core_wrap_prepare(ui, source, options.font_size, options.style, &preparation))
            return false;
        const cui_core_text_source record = {
            .source = source,
            .wrap_clusters = preparation.clusters,
            .wrap_cluster_count = preparation.cluster_count,
            .style = options.style,
            .size = options.font_size,
            .line_width = preparation.line_width,
            .wrap = options.wrap,
            .measure_rows = preparation.measure_rows,
        };
        cui_core_wrap_row rows[CUI_TEXT_CLAMP_MAX_LINES + 1];
        cui_core_wrap_rows_output output = {
            .width = options.width,
            .capacity = options.max_lines - plan->header.count + 1,
            .rows = rows,
        };
        const bool wrapped = cui_core_custom_wrap_rows(ui, &record, &output);
        if (wrapped) {
            for (size_t j = 0; j < output.count; ++j) {
                if (plan->header.count == options.max_lines) {
                    plan->header.truncated = true;
                    break;
                }
                cui_core_clamp_row row = base;
                row.byte_start = preparation.clusters[rows[j].first].start;
                row.byte_end = preparation.clusters[rows[j].last - 1].end;
                row.width = rows[j].width;
                plan->rows[plan->header.count++] = row;
                plan->header.height += height;
            }
        }
        free(preparation.clusters);
        if (!wrapped)
            return false;
        if (plan->header.truncated)
            break;
    }
    return isfinite(plan->header.height);
}

bool cui_core_measure_clamped_height(cui_context *ui, cui_str text, cui_text_clamp_options options,
                                     float *height) {
    cui_core_clamp_plan plan = {0};
    if (!cui_core_make_clamp_plan(ui, text, options, &plan))
        return false;
    *height = plan.header.height;
    return true;
}

static cui_text_line_source cui_core_clamp_source(const char *text, cui_core_clamp_row row) {
    return (cui_text_line_source){
        {text + row.paragraph_start, row.paragraph_length}, row.byte_start, row.byte_end};
}

static bool cui_core_clamp_fit_marker(cui_context *ui, cui_str text, cui_core_clamp_plan *plan) {
    const cui_text_clamp_options options = plan->header.options;
    cui_core_clamp_row *row = &plan->rows[plan->header.count - 1];
    const cui_size marker =
        cui_measure_text_ex(ui, (cui_str)CUI_STR("…"), options.font_size, options.style);
    const float available = options.width - marker.width;
    if (available < 0) {
        row->byte_end = row->byte_start;
        row->width = 0;
        return true;
    }
    plan->header.marker_width = marker.width;
    plan->header.marker_height = marker.height;
    if (row->byte_start == row->byte_end)
        return true;
    cui_text_line_source source = cui_core_clamp_source(text.data, *row);
    cui_core_text_preparation preparation;
    if (!cui_core_wrap_prepare(ui, source, options.font_size, options.style, &preparation))
        return false;
    const bool contextual = cui_has_text_geometry_line(ui);
    size_t count = preparation.cluster_count;
    float taken = preparation.line_width;
    /* Skip expensive shaping for obviously oversized prefixes. Exact checks
     * near the wrap are bounded when a provider has unusual cluster advances. */
    unsigned attempts = 0;
    while (count) {
        source.byte_end = preparation.clusters[count - 1].end;
        if (taken <= available || count == preparation.cluster_count) {
            float width = taken;
            if (!contextual || !cui_core_measure_tracked_line(ui, source, options.font_size,
                                                              options.style, &width)) {
                const cui_str slice = {source.paragraph.data + source.byte_start,
                                       source.byte_end - source.byte_start};
                width =
                    cui_core_measure_wrap_slice(ui, slice, options.font_size, options.style, taken);
            }
            if (width <= available) {
                row->byte_end = source.byte_end;
                row->width = width;
                free(preparation.clusters);
                return true;
            }
            if (++attempts == 16)
                break;
        }
        taken -= preparation.clusters[--count].advance;
    }
    free(preparation.clusters);
    row->byte_end = row->byte_start;
    row->width = 0;
    return true;
}

static bool cui_core_clamp_paint(const cui_prepaint_info *info, const void *data,
                                 cui_prepaint_writer *writer) {
    const cui_core_clamp_header *header = data;
    const cui_text_clamp_options options = header->options;
    const cui_core_clamp_row *rows =
        (const void *)((const unsigned char *)data + offsetof(cui_core_clamp_plan, rows));
    const char *whole = (const char *)(rows + header->count);
    cui_text_paint paint = options.paint;
    if (paint.kind == CUI_TEXT_PAINT_LINEAR)
        paint.stops = header->stops;
    float y = info->bounds.y;
    for (size_t i = 0; i < header->count; ++i) {
        const cui_core_clamp_row row = rows[i];
        const float marker = i + 1 == header->count ? header->marker_width : 0;
        const float combined = row.width + marker;
        const bool right = options.alignment == CUI_TEXT_ALIGN_RIGHT ||
                           (options.alignment == CUI_TEXT_ALIGN_START && row.rtl) ||
                           (options.alignment == CUI_TEXT_ALIGN_END && !row.rtl);
        const float slack = info->bounds.w - combined;
        const float x = info->bounds.x + (options.alignment == CUI_TEXT_ALIGN_CENTER ? slack * .5f
                                          : right                                    ? slack
                                                                                     : 0);
        cui_draw_command command = {
            .type = CUI_DRAW_TEXT,
            .bounds = {x + (row.rtl ? marker : 0), y + (row.height - row.natural_height) * .5f,
                       row.width, row.height},
            .font_size = options.font_size,
            .text_style = options.style,
            .color =
                paint.kind == CUI_TEXT_PAINT_LINEAR ? (cui_color){255, 255, 255, 255} : paint.color,
        };
        if (paint.kind == CUI_TEXT_PAINT_LINEAR) {
            const cui_rect anchor = paint.anchor == CUI_TEXT_ANCHOR_LINE
                                        ? (cui_rect){x, y, combined, row.height}
                                        : info->bounds;
            command.text_paint = cui_text_paint_resolve_axis(paint, anchor);
        }
        if (row.byte_start != row.byte_end) {
            command.text_source = cui_core_clamp_source(whole, row);
            if (!cui_core_prepaint_frame_text(writer, &command))
                return false;
        }
        if (marker > 0) {
            command.text_source = (cui_text_line_source){0};
            command.text = (cui_str)CUI_STR("…");
            command.bounds.x = x + (row.rtl ? 0 : row.width);
            command.bounds.y = y + (row.height - header->marker_height) * .5f;
            command.bounds.w = marker;
            if (!cui_prepaint_emit(writer, &command, false))
                return false;
        }
        y += row.height;
    }
    return true;
}

bool cui_text_clamp(cui_context *ui, cui_id id, cui_str text, cui_text_clamp_options options) {
    cui_core_clamp_plan plan = {.header.options = options};
    if (!id || !cui_text_paint_valid(options.paint, false) ||
        !cui_core_make_clamp_plan(ui, text, options, &plan) ||
        (plan.header.truncated && !cui_core_clamp_fit_marker(ui, text, &plan)))
        return false;
    if (options.paint.kind == CUI_TEXT_PAINT_LINEAR) {
        memcpy(plan.header.stops, options.paint.stops,
               options.paint.stop_count * sizeof(*plan.header.stops));
        plan.header.options.paint.stops = NULL;
    }
    cui_begin_box(ui, id,
                  (cui_box){.width = options.width,
                            .height = plan.header.height,
                            .fixed_height = true,
                            .clip = true});
    cui_interact(ui, id, CUI_ROLE_LABEL, text, false, false, 0);
    cui_set_tab_stop(ui, id, false);
    const bool ok = cui_set_prepaint_parts(
        ui,
        (cui_prepaint_options){.callback = cui_core_clamp_paint,
                               .payload = &plan,
                               .payload_bytes = offsetof(cui_core_clamp_plan, rows) +
                                                plan.header.count * sizeof(*plan.rows),
                               .command_budget =
                                   plan.header.count + (plan.header.marker_width > 0) + 2},
        text.data, text.length);
    cui_end_box(ui);
    return ok;
}

static bool cui_core_paragraph_colored(cui_context *ui, cui_str text, float size, cui_color color,
                                       float line_height, cui_text_style style,
                                       cui_text_wrap_mode wrap, const cui_text_color_span *colors,
                                       size_t count, cui_text_align alignment, bool align_width,
                                       bool use_parent_width) {
    if (alignment < CUI_TEXT_ALIGN_LEFT || alignment > CUI_TEXT_ALIGN_END || !ui ||
        !cui_frame_active(ui) || (!text.data && text.length) || text.length > INT32_MAX ||
        !isfinite(size) || size <= 0 || !isfinite(line_height) || line_height < 0 ||
        !cui_core_text_style_valid(style) || !cui_core_tracking_supported(ui, style) ||
        (!colors && count) || count > CUI_TEXT_COLOR_SPAN_MAX)
        return false;
    const size_t line_count = cui_core_paragraph_line_count(text);
    if (!line_count)
        return false;
    size_t boundary = 0;
    for (size_t i = 0; i < count; ++i) {
        if (colors[i].byte_start < boundary || colors[i].byte_start >= colors[i].byte_end ||
            colors[i].byte_end > text.length)
            return false;
        size_t targets[2] = {colors[i].byte_start, colors[i].byte_end};
        for (size_t j = 0; j < 2; ++j)
            if (targets[j] < text.length && ((unsigned char)text.data[targets[j]] & 0xc0u) == 0x80u)
                return false;
        boundary = colors[i].byte_end;
    }
    if (!cui_core_active(ui) || ui->overflow_depth || (ui->depth && !ui->opened[ui->depth - 1]))
        return false;
    if (line_count >= ui->config.max_elements - ui->element_count ||
        ui->depth > CUI_CORE_STACK_MAX - 2 ||
        line_count > SIZE_MAX / sizeof(cui_core_paragraph_line)) {
        cui_core_capacity(ui, "paragraph preflight", 0, ui->element_count, line_count,
                          ui->config.max_elements);
        return false;
    }
    cui_core_paragraph_line *lines = calloc(line_count, sizeof(*lines));
    cui_text_color_span *selected = count ? malloc(count * sizeof(*selected)) : NULL;
    if (!lines || (count && !selected)) {
        cui_core_capacity(ui, "paragraph allocation", 0, 0, line_count * sizeof(*lines), 0);
        free(lines);
        free(selected);
        return false;
    }
    cui_core_paragraph_iterator iterator = {.text = text, .new_paragraph = true};
    for (size_t i = 0; i < line_count; ++i) {
        if (!cui_core_next_paragraph_line(&iterator, &lines[i])) {
            free(lines);
            free(selected);
            return false;
        }
    }
    /* Conservative reservation validates bounded frame storage before any layout
     * submission. Each paragraph is shared across its U+2028 visual lines. */
    size_t required = 0;
    for (size_t i = 0; i < line_count; ++i) {
        if (lines[i].line_end > lines[i].line_start) {
            const cui_text_line_source source = cui_core_paragraph_source(text, lines[i]);
            cui_core_text_preparation *preparation = &lines[i].preparation;
            const bool measured = wrap != CUI_TEXT_WRAP_NONE
                                      ? cui_core_wrap_prepare(ui, source, size, style, preparation)
                                      : style.letter_spacing == 0 ||
                                            cui_core_measure_tracked_line(ui, source, size, style,
                                                                          &preparation->line_width);
            if (!measured) {
                cui_core_paragraph_lines_free(lines, line_count);
                free(selected);
                return false;
            }
        }
        size_t bytes = lines[i].line_end - lines[i].line_start + 1;
        if (!i || lines[i].paragraph_start != lines[i - 1].paragraph_start) {
            size_t paragraph_bytes = lines[i].paragraph_end - lines[i].paragraph_start + 1;
            if (paragraph_bytes > SIZE_MAX - bytes) {
                cui_core_capacity(ui, "paragraph size overflow", 0, bytes, paragraph_bytes,
                                  SIZE_MAX);
                cui_core_paragraph_lines_free(lines, line_count);
                free(selected);
                return false;
            }
            bytes += paragraph_bytes;
        }
        size_t intersections = 0;
        for (size_t j = 0; j < count; ++j)
            if (colors[j].byte_start < lines[i].line_end &&
                colors[j].byte_end > lines[i].line_start)
                ++intersections;
        size_t color_bytes = intersections * sizeof(*colors) + _Alignof(cui_text_color_span) - 1;
        size_t cluster_bytes = lines[i].preparation.cluster_count * sizeof(cui_core_wrap_cluster) +
                               _Alignof(cui_core_wrap_cluster) - 1;
        if (cluster_bytes > SIZE_MAX - color_bytes) {
            cui_core_fail(ui, CUI_ERROR_CAPACITY);
            cui_core_paragraph_lines_free(lines, line_count);
            free(selected);
            return false;
        }
        color_bytes += cluster_bytes;
        if (color_bytes > SIZE_MAX - bytes ||
            bytes + color_bytes > ui->config.frame_bytes - ui->string_used - required) {
            cui_core_capacity(ui, "paragraph frame storage", 0, ui->string_used + required, bytes,
                              ui->config.frame_bytes);
            cui_core_paragraph_lines_free(lines, line_count);
            free(selected);
            return false;
        }
        required += bytes + color_bytes;
    }
    size = fminf(size, 65535);
    line_height = fminf(line_height, 65535);
    bool special = size != floorf(size) || line_height != floorf(line_height) || style.weight ||
                   style.italic || style.monospace || style.family || style.letter_spacing;
    if (special && !cui_core_text_style_id(ui, size, line_height, style)) {
        cui_core_paragraph_lines_free(lines, line_count);
        free(selected);
        return false;
    }
    const float empty_height = cui_core_paragraph_empty_height(ui, size, line_height, style);
    /* A growing child can exceed its parent when clipped or when its
     * minimum width exceeds the allocation. A percentage follows the extent. */
    cui_begin_box(ui, 0,
                  (cui_box){.width = use_parent_width ? 1
                                     : align_width    ? -1
                                                      : 0,
                            .width_percent = use_parent_width});
    uint32_t alignment_box = ui->depth ? ui->nodes[ui->node_stack[ui->depth - 1]].clay_id : 0;
    size_t aligned_paragraph = SIZE_MAX;
    cui_text_align physical_alignment = alignment;
    bool ok = true;
    for (size_t i = 0; i < line_count; ++i) {
        cui_core_paragraph_line line = lines[i];
        if (line.line_start == line.line_end) {
            cui_begin_box(ui, 0, (cui_box){.height = empty_height, .fixed_height = true});
            cui_end_box(ui);
            continue;
        }
        size_t selected_count = 0;
        for (size_t j = 0; j < count; ++j) {
            size_t start =
                colors[j].byte_start > line.line_start ? colors[j].byte_start : line.line_start;
            size_t end = colors[j].byte_end < line.line_end ? colors[j].byte_end : line.line_end;
            if (start < end)
                selected[selected_count++] = (cui_text_color_span){
                    start - line.paragraph_start, end - line.paragraph_start, colors[j].color};
        }
        const cui_text_line_source source = cui_core_paragraph_source(text, line);
        if (alignment >= CUI_TEXT_ALIGN_START && aligned_paragraph != line.paragraph_start) {
            const bool rtl = cui_core_paragraph_rtl(source.paragraph);
            physical_alignment = rtl == (alignment == CUI_TEXT_ALIGN_START) ? CUI_TEXT_ALIGN_RIGHT
                                                                            : CUI_TEXT_ALIGN_LEFT;
            aligned_paragraph = line.paragraph_start;
        }
        size_t before = ui->text_source_count;
        if (selected_count) {
            size_t padding =
                (_Alignof(cui_text_color_span) - ui->string_used % _Alignof(cui_text_color_span)) %
                _Alignof(cui_text_color_span);
            cui_text_color_span *copy = (void *)(ui->strings + ui->string_used + padding);
            memcpy(copy, selected, selected_count * sizeof(*copy));
            float opacity = ui->depth && !cui_core_layout_only(ui)
                                ? ui->nodes[ui->node_stack[ui->depth - 1]].opacity
                                : 1;
            for (size_t j = 0; j < selected_count; ++j)
                copy[j].color.a = (uint8_t)(copy[j].color.a * opacity);
            ui->string_used += padding + selected_count * sizeof(*copy);
            cui_core_text(ui, (cui_str){0}, size, color, line_height, style, wrap, &source, copy,
                          selected_count, &line.preparation);
        } else
            cui_core_text(ui, (cui_str){0}, size, color, line_height, style, wrap, &source, NULL, 0,
                          &line.preparation);
        if (before != ui->text_source_count && align_width) {
            ui->text_sources[before].alignment = physical_alignment;
            ui->text_sources[before].alignment_box = alignment_box;
        }
        if (before == ui->text_source_count) {
            ok = false;
            break;
        }
    }
    cui_end_box(ui);
    cui_core_paragraph_lines_free(lines, line_count);
    free(selected);
    return ok;
}

bool cui_text_paragraph_colored(cui_context *ui, cui_str text, float size, cui_color color,
                                float line_height, cui_text_style style, bool wrap,
                                const cui_text_color_span *colors, size_t count) {
    return cui_core_paragraph_colored(ui, text, size, color, line_height, style,
                                      wrap ? CUI_TEXT_WRAP_WORDS : CUI_TEXT_WRAP_NONE, colors,
                                      count, CUI_TEXT_ALIGN_LEFT, false, false);
}
bool cui_text_paragraph_colored_aligned(cui_context *ui, cui_str text, float size, cui_color color,
                                        float line_height, cui_text_style style, bool wrap,
                                        const cui_text_color_span *colors, size_t count,
                                        cui_text_align alignment) {
    return cui_core_paragraph_colored(ui, text, size, color, line_height, style,
                                      wrap ? CUI_TEXT_WRAP_WORDS : CUI_TEXT_WRAP_NONE, colors,
                                      count, alignment, true, false);
}
bool cui_core_text_paragraph_painted(cui_context *ui, cui_str text, float size, float line_height,
                                     cui_text_style style, cui_text_wrap_mode wrap,
                                     cui_text_align alignment, cui_text_paint paint,
                                     bool use_parent_width) {
    if (!cui_text_paint_valid(paint, false) || !ui || !cui_core_active(ui))
        return false;
    if (paint.kind == CUI_TEXT_PAINT_SOLID)
        return cui_core_paragraph_colored(ui, text, size, paint.color, line_height, style, wrap,
                                          NULL, 0, alignment, true, use_parent_width);
    size_t prior_bytes = ui->string_used;
    size_t padding =
        (_Alignof(cui_text_gradient_stop) - ui->string_used % _Alignof(cui_text_gradient_stop)) %
        _Alignof(cui_text_gradient_stop);
    size_t bytes = paint.stop_count * sizeof(cui_text_gradient_stop);
    size_t available = ui->config.frame_bytes - ui->string_used;
    if (padding > available || bytes > available - padding) {
        cui_core_capacity(ui, "text gradient stops", 0, ui->string_used, padding + bytes,
                          ui->config.frame_bytes);
        return false;
    }
    cui_text_gradient_stop *copy = (void *)(ui->strings + ui->string_used + padding);
    memcpy(copy, paint.stops, bytes);
    float opacity = ui->depth ? ui->nodes[ui->node_stack[ui->depth - 1]].opacity : 1;
    for (size_t i = 0; i < paint.stop_count; ++i)
        copy[i].color.a = (uint8_t)(copy[i].color.a * opacity);
    ui->string_used += padding + bytes;
    paint.stops = copy;
    size_t first = ui->text_source_count;
    bool ok =
        cui_core_paragraph_colored(ui, text, size, (cui_color){255, 255, 255, 255}, line_height,
                                   style, wrap, NULL, 0, alignment, true, use_parent_width);
    for (size_t i = first; i < ui->text_source_count; ++i)
        ui->text_sources[i].paint = paint;
    if (!ok && first == ui->text_source_count)
        ui->string_used = prior_bytes;
    return ok;
}
bool cui_text_paragraph_painted(cui_context *ui, cui_str text, float size, float line_height,
                                cui_text_style style, bool wrap, cui_text_align alignment,
                                cui_text_paint paint) {
    return cui_core_text_paragraph_painted(ui, text, size, line_height, style,
                                           wrap ? CUI_TEXT_WRAP_WORDS : CUI_TEXT_WRAP_NONE,
                                           alignment, paint, false);
}
bool cui_text_paragraph(cui_context *ui, cui_str text, cui_text_paragraph_options options) {
    if (options.wrap < CUI_TEXT_WRAP_WORDS || options.wrap > CUI_TEXT_WRAP_ANYWHERE)
        return false;
    if (options.paint.kind != CUI_TEXT_PAINT_SOLID) {
        if (options.color_count)
            return false;
        return cui_core_text_paragraph_painted(ui, text, options.font_size, options.line_height,
                                               options.style, options.wrap, options.alignment,
                                               options.paint, true);
    }
    if (options.paint.stop_count)
        return false;
    return cui_core_paragraph_colored(
        ui, text, options.font_size, options.paint.color, options.line_height, options.style,
        options.wrap, options.colors, options.color_count, options.alignment, true, true);
}
void cui_text_ex(cui_context *ui, cui_str t, float size, cui_color c, float line_height,
                 cui_text_style style) {
    if (style.letter_spacing != 0) {
        (void)cui_text_paragraph_colored(ui, t, size, c, line_height, style, true, NULL, 0);
        return;
    }
    cui_core_text(ui, t, size, c, line_height, style, CUI_TEXT_WRAP_WORDS, NULL, NULL, 0, NULL);
}
void cui_text_line(cui_context *ui, cui_str t, float size, cui_color c, float line_height,
                   cui_text_style style) {
    if (style.letter_spacing != 0) {
        (void)cui_text_paragraph_colored(ui, t, size, c, line_height, style, false, NULL, 0);
        return;
    }
    cui_core_text(ui, t, size, c, line_height, style, CUI_TEXT_WRAP_NONE, NULL, NULL, 0, NULL);
}
void cui_text_with_line_height(cui_context *ui, cui_str t, float size, cui_color c,
                               float line_height) {
    cui_text_ex(ui, t, size, c, line_height, (cui_text_style){0});
}
void cui_text(cui_context *ui, cui_str text, float size, cui_color color) {
    cui_text_with_line_height(ui, text, size, color, 0);
}
static uint64_t cui_core_hash(uint64_t h, const char *s) {
    if (s)
        while (*s) {
            h ^= (unsigned char)*s++;
            h *= 1099511628211ULL;
        }
    return h ? h : 1;
}
cui_id cui_id_from(cui_context *ui, const char *s) {
    return cui_core_hash(
        ui && ui->scope_count ? ui->scopes[ui->scope_count - 1] : 14695981039346656037ULL, s);
}
bool cui_push_id(cui_context *ui, const char *key) {
    if (!cui_core_active(ui))
        return false;
    if (ui->scope_count == CUI_CORE_STACK_MAX) {
        cui_core_capacity(ui, "ID scope stack", 0, ui->scope_count, 1, CUI_CORE_STACK_MAX);
        return false;
    }
    uint64_t h = cui_id_from(ui, key);
    h ^= 255;
    h *= 1099511628211ULL;
    ui->scopes[ui->scope_count++] = h;
    return true;
}
void cui_pop_id(cui_context *ui) {
    if (!cui_core_active(ui))
        return;
    if (!ui->scope_count)
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
    else
        ui->scope_count--;
}
static float cui_core_thumb_positive(float value, float fallback) {
    return isfinite(value) && value > 0 ? value : fallback;
}
static float cui_core_thumb_limit(float value, float maximum) {
    return isfinite(value) ? fminf(fmaxf(value, 0), maximum) : 0;
}
cui_rect cui_scrollbar_thumb_geometry(cui_rect track, float scroll, float viewport, float content,
                                      bool vertical, float minimum) {
    float length = vertical ? track.h : track.w;
    if (!isfinite(length) || length <= 0)
        return (cui_rect){0};
    viewport = cui_core_thumb_positive(viewport, length);
    content = cui_core_thumb_positive(content, viewport);
    float maximum = fmaxf(0, content - viewport);
    minimum = cui_core_thumb_positive(minimum, 12);
    float thumb =
        fminf(length, fmaxf(fminf(minimum, length), length * fminf(1, viewport / content)));
    float position =
        maximum > 0 ? cui_core_thumb_limit(scroll, maximum) / maximum * (length - thumb) : 0;
    if (vertical) {
        track.y += position;
        track.h = thumb;
    } else {
        track.x += position;
        track.w = thumb;
    }
    return track;
}
cui_rect cui_bounds(cui_context *ui, cui_id id) {
    if (!ui || !id)
        return (cui_rect){0};
    for (size_t i = 0; i < ui->previous_count; i++)
        if (ui->previous[i].id == id)
            return ui->previous[i].bounds;
    cui_core_select_context(ui);
    const uint32_t folded = cui_core_folded(id);
    if (!ui->in_frame) {
        const Clay_LayoutElementHashMapItem *item = Clay__GetHashMapItem(folded);
        if (item != &Clay_LayoutElementHashMapItem_DEFAULT && item->layoutElement) {
            const void *data = item->layoutElement->config.userData;
            if (data && data != ui && ((const cui_core_box_node *)data)->layout_only)
                return (cui_rect){0};
        }
    }
    Clay_ElementData d = Clay_GetElementData((Clay_ElementId){.id = folded});
    return (cui_rect){d.boundingBox.x, d.boundingBox.y, d.boundingBox.width, d.boundingBox.height};
}
bool cui_core_completed_box_bounds(cui_context *ui, cui_id id, cui_rect *out) {
    if (!ui || ui->in_frame || ui->error != CUI_OK || ui->ambiguous_box_ids || !id || !out)
        return false;
    uint32_t folded = cui_core_folded(id);
    if (*cui_core_box_id_slot(ui, folded) != folded)
        return false;
    cui_core_select_context(ui);
    Clay_LayoutElementHashMapItem *item = Clay__GetHashMapItem(folded);
    if (item == &Clay_LayoutElementHashMapItem_DEFAULT || !item->layoutElement)
        return false;
    const cui_core_box_node *node = item->layoutElement->config.userData;
    if (!node || (const void *)node == ui || node->id != id || node->inert || node->layout_only ||
        node->scrollbar_hidden)
        return false;
    Clay_BoundingBox b = item->boundingBox;
    *out = (cui_rect){b.x, b.y, b.width, b.height};
    return true;
}
bool cui_track_bounds(cui_context *ui, cui_id id, cui_rect *retained) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    if (!ui || !id || !retained || !cui_core_active(ui))
        return false;
    for (size_t i = 0; i < ui->bounds_track_count; i++) {
        cui_core_bounds_track track = ui->bounds_tracks[i];
        if (track.id == id && track.retained == retained)
            return true;
        if (track.id == id || track.retained == retained) {
            cui_core_fail(ui, CUI_ERROR_DUPLICATE_ID);
            return false;
        }
    }
    if (ui->bounds_track_count == ui->config.max_elements) {
        cui_core_capacity(ui, "bounds tracks", id, ui->bounds_track_count, 1,
                          ui->config.max_elements);
        return false;
    }
    ui->bounds_tracks[ui->bounds_track_count++] = (cui_core_bounds_track){id, retained};
    return true;
}
cui_interaction cui_interact(cui_context *ui, cui_id id, cui_role role, cui_str name, bool disabled,
                             bool checked, float value) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    cui_interaction out = {0};
    if (!cui_core_active(ui) || !id || cui_core_inert(ui))
        return out;
    if (ui->overflow_depth || (ui->depth && !ui->opened[ui->depth - 1]))
        return out;
    if (ui->focus_depth && !ui->focus_scopes[ui->focus_stack[ui->focus_depth - 1]].active)
        return out;
    for (size_t i = 0; i < ui->semantic_count; i++)
        if (ui->semantics[i].id == id) {
            cui_core_fail(ui, CUI_ERROR_DUPLICATE_ID);
            return out;
        }
    if (ui->semantic_count == ui->config.max_elements) {
        cui_core_capacity(ui, "semantics", id, ui->semantic_count, 1, ui->config.max_elements);
        return out;
    }
    if (disabled) {
        if (ui->focus == id) {
            cui_id restored = 0;
            for (size_t e = ui->event_count; e-- > 0;)
                if (ui->events[e].type == CUI_EVENT_ACCESSIBILITY_ACTION &&
                    ui->events[e].accessibility_action == CUI_ACCESSIBILITY_FOCUS &&
                    ui->events[e].accessibility_target == id && !ui->event_consumed[e]) {
                    restored = ui->event_previous_focus[e];
                    ui->event_consumed[e] = true;
                    ui->event_targets[e] = 0;
                    break;
                }
            cui_core_set_focus(ui, restored);
        }
        if (ui->capture == id)
            cui_core_clear_capture(ui);
        if (ui->space_capture == id)
            ui->space_capture = 0;
    }
    cui_rect bounds = cui_bounds(ui, id);
    if (!disabled) {
        out.hovered =
            cui_core_pointer_available(ui) && cui_core_inside(bounds, ui->pointer_x, ui->pointer_y);
        out.pressed = ui->capture == id || ui->space_capture == id;
        out.focused = ui->focus == id;
        out.focus_visible = out.focused && ui->focus_visible;
    }
    for (size_t i = 0; i < ui->activation_count; i++)
        if (ui->activations[i] == id) {
            bool allowed = !disabled && (!ui->release_slot_generation[i] ||
                                         ui->release_slot_generation[i] == ui->focus_generation);
            for (size_t e = 0; e < ui->event_count; e++)
                if (ui->events[e].type == CUI_EVENT_ACCESSIBILITY_ACTION &&
                    ui->event_activation_slots[e] == i) {
                    bool same_role = false;
                    for (size_t n = 0; n < ui->previous_count; n++)
                        same_role |= ui->previous[n].id == id && ui->previous[n].role == role;
                    size_t scope =
                        ui->focus_depth ? ui->focus_stack[ui->focus_depth - 1] : SIZE_MAX;
                    allowed &= same_role && !ui->event_consumed[e] &&
                               cui_core_scope_contains(ui->focus_scopes, scope, ui->top_modal);
                    if (!allowed) {
                        ui->event_consumed[e] = true;
                        ui->event_targets[e] = 0;
                        ui->event_activations[e] = 0;
                    }
                }
            out.activated |= allowed;
            if (allowed)
                for (size_t e = 0; e < ui->event_count; e++)
                    if (ui->event_activation_slots[e] == i)
                        ui->event_accepted_activations[e] = id;
            ui->activations[i] = 0;
        }
    ui->semantic_scopes[ui->semantic_count] =
        ui->focus_depth ? ui->focus_stack[ui->focus_depth - 1] : SIZE_MAX;
    ui->semantic_nodes[ui->semantic_count] =
        ui->depth && ui->opened[ui->depth - 1] ? ui->node_stack[ui->depth - 1] : SIZE_MAX;
    if (ui->numeric)
        ui->numeric->masks[ui->semantic_count] = 0;
    if (ui->semantic_text_values)
        ui->semantic_text_values[ui->semantic_count] = (cui_str){0};
    if (ui->semantic_column_spans)
        ui->semantic_column_spans[ui->semantic_count] = 0;
    if (ui->semantic_active_options)
        ui->semantic_active_options[ui->semantic_count] = 0;
    if (ui->semantic_control_flags)
        ui->semantic_control_flags[ui->semantic_count] = 0;
    ui->semantics[ui->semantic_count++] = (cui_semantic){.id = id,
                                                         .role = role,
                                                         .bounds = bounds,
                                                         .name = cui_core_copy_string(ui, name),
                                                         .disabled = disabled,
                                                         .checked = checked,
                                                         .focused = out.focused,
                                                         .value = value};
    cui_semantic *tab = &ui->semantics[ui->semantic_count - 1];
    tab->tab_path_count = ui->tab_depth;
    memcpy(tab->tab_path, ui->tab_path, ui->tab_depth * sizeof(*ui->tab_path));
    return out;
}
static cui_color cui_core_color(Clay_Color c) {
    return (cui_color){(uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b, (uint8_t)c.a};
}
/* Clay emits floating-root scissor commands with NULL userData and only the
 * nearest clipping ancestor. That root is painted outside its parent's draw
 * stack, so restore the complete CUI clip ancestry before renderer conversion.
 * Detached portals have parent == SIZE_MAX and retain their escape semantics. */
static bool cui_core_layout_only_owner(cui_context *ui, const void *owner) {
    return owner && (owner == ui || ((const cui_core_box_node *)owner)->layout_only);
}
static bool cui_core_layout_only_clip(cui_context *ui, const Clay_RenderCommand *command) {
    if (command->userData)
        return cui_core_layout_only_owner(ui, command->userData);
    for (int32_t i = 0; i < ui->clay->layoutElementTreeRoots.length; i++) {
        const Clay__LayoutElementTreeRoot *root =
            &ui->clay->layoutElementTreeRoots.internalArray[i];
        const Clay_LayoutElement *element =
            &ui->clay->layoutElements.internalArray[root->layoutElementIndex];
        if (root->clipElementId &&
            Clay__HashNumber(element->id, element->children.length + 10).id == command->id)
            return cui_core_layout_only_owner(ui, element->config.userData);
    }
    return false;
}
static cui_rect cui_core_ancestral_clip(cui_context *ui, const Clay_RenderCommand *command,
                                        cui_rect bounds) {
    uint32_t clip_id = command->id;
    if (!command->userData) {
        clip_id = 0;
        for (int32_t i = 0; i < ui->clay->layoutElementTreeRoots.length; i++) {
            const Clay__LayoutElementTreeRoot *root =
                &ui->clay->layoutElementTreeRoots.internalArray[i];
            const Clay_LayoutElement *element =
                &ui->clay->layoutElements.internalArray[root->layoutElementIndex];
            if (root->clipElementId &&
                Clay__HashNumber(element->id, element->children.length + 10).id == command->id) {
                clip_id = root->clipElementId;
                break;
            }
        }
    }
    for (size_t i = 0; i < ui->node_count; i++) {
        if (ui->nodes[i].clay_id != clip_id)
            continue;
        for (size_t n = i; n != SIZE_MAX; n = ui->nodes[n].parent) {
            if (!ui->nodes[n].clip)
                continue;
            Clay_ElementData data =
                Clay_GetElementData((Clay_ElementId){.id = ui->nodes[n].clay_id});
            if (!data.found)
                continue;
            float left = fmaxf(bounds.x, data.boundingBox.x);
            float top = fmaxf(bounds.y, data.boundingBox.y);
            float right = fminf(bounds.x + bounds.w, data.boundingBox.x + data.boundingBox.width);
            float bottom = fminf(bounds.y + bounds.h, data.boundingBox.y + data.boundingBox.height);
            bounds = (cui_rect){left, top, fmaxf(0, right - left), fmaxf(0, bottom - top)};
        }
        break;
    }
    return bounds;
}
/* MSVC's C11 stddef.h does not declare max_align_t. These scalar members
 * cover its fundamental payload alignments without adding a public ABI type. */
#if defined(_MSC_VER) && !defined(__cplusplus)
typedef union {
    long double real;
    long long integer;
    void *pointer;
    void (*function)(void);
} cui_core_max_alignment;
#endif
static void *cui_core_frame_reserve(cui_context *ui, size_t bytes) {
#if defined(__cplusplus)
    size_t alignment = alignof(max_align_t);
#elif defined(_MSC_VER)
    size_t alignment = _Alignof(cui_core_max_alignment);
#else
    size_t alignment = _Alignof(max_align_t);
#endif
    const size_t padding = (alignment - ui->string_used % alignment) % alignment;
    const size_t available = ui->config.frame_bytes - ui->string_used;
    if (padding > available || bytes > available - padding) {
        cui_core_capacity(ui, "frame allocation bytes", 0, ui->string_used, bytes,
                          ui->config.frame_bytes);
        return NULL;
    }
    void *storage = ui->strings + ui->string_used + padding;
    ui->string_used += padding + bytes;
    return storage;
}
static void *cui_core_frame_copy_parts(cui_context *ui, const void *data, size_t bytes,
                                       const void *tail, size_t tail_bytes) {
    if (tail_bytes > SIZE_MAX - bytes) {
        cui_core_capacity(ui, "frame allocation size", 0, bytes, tail_bytes, SIZE_MAX);
        return NULL;
    }
    void *copy = cui_core_frame_reserve(ui, bytes + tail_bytes);
    if (!copy)
        return NULL;
    if (bytes)
        memcpy(copy, data, bytes);
    if (tail_bytes)
        memcpy((unsigned char *)copy + bytes, tail, tail_bytes);
    return copy;
}
static void *cui_core_frame_copy(cui_context *ui, const void *data, size_t bytes) {
    return cui_core_frame_copy_parts(ui, data, bytes, NULL, 0);
}
void *cui_core_copy_layout_payload(cui_context *ui, const void *data, size_t bytes,
                                   const void *tail, size_t tail_bytes) {
    if (!cui_frame_is_submitting(ui) || (bytes && !data) || (tail_bytes && !tail))
        return NULL;
    return cui_core_frame_copy_parts(ui, data, bytes, tail, tail_bytes);
}
size_t cui_core_scroll_window_cursor(const cui_context *ui) {
    return ui->node_count;
}
cui_scroll_y_window_row *cui_core_scroll_window_reserve(cui_context *ui, size_t count) {
    if (!cui_frame_is_submitting(ui) || !count ||
        count > SIZE_MAX / sizeof(cui_scroll_y_window_row))
        return NULL;
    return cui_core_frame_reserve(ui, count * sizeof(cui_scroll_y_window_row));
}
bool cui_core_omit_collapsed_height(cui_context *ui, cui_id owner, size_t first_box) {
    if (!cui_frame_is_submitting(ui) || !owner || first_box >= ui->node_count ||
        ui->nodes[first_box].id != owner)
        return false;
    const cui_core_collapsed_height value = {
        .next = ui->collapsed_heights, .first_box = first_box, .past_box = ui->node_count};
    cui_core_collapsed_height *plan = cui_core_frame_copy(ui, &value, sizeof value);
    if (!plan)
        return false;
    ui->collapsed_heights = plan;
    return true;
}
float cui_core_scroll_y_anchor_offset(cui_scroll_y_anchor anchor, float offset, float height) {
    if (anchor.bottom <= anchor.top)
        return offset;
    const float bottom = anchor.bottom - height;
    return anchor.nearest
               ? fminf(fmaxf(offset, fminf(anchor.top, bottom)), fmaxf(anchor.top, bottom))
               : anchor.top + (bottom - anchor.top) * anchor.fraction;
}
bool cui_core_project_scroll_y(cui_context *ui, cui_scroll_y_projection geometry) {
    if (!cui_frame_is_submitting(ui) || !geometry.owner || !geometry.viewport ||
        !geometry.content || !geometry.offset || geometry.offset == geometry.maximum ||
        !isfinite(geometry.requested_offset) || !isfinite(geometry.thickness) ||
        geometry.thickness <= 0 || !isfinite(geometry.min_thumb) || geometry.min_thumb <= 0 ||
        (!!geometry.bar != !!geometry.thumb) || (!!geometry.panel != !!geometry.header) ||
        (!!geometry.horizontal_bar != !!geometry.horizontal_thumb) ||
        (geometry.horizontal_bar && !geometry.in_flow) || !isfinite(geometry.horizontal_offset) ||
        !isfinite(geometry.horizontal_maximum) || !isfinite(geometry.horizontal_origin) ||
        geometry.horizontal_origin < 0 || geometry.horizontal_origin > FLT_MAX ||
        geometry.horizontal_offset < 0 ||
        geometry.horizontal_offset > geometry.horizontal_maximum ||
        !isfinite(geometry.anchor.top) || !isfinite(geometry.anchor.bottom) ||
        !isfinite(geometry.anchor.fraction) || geometry.anchor.top < 0 ||
        geometry.anchor.bottom < geometry.anchor.top || geometry.anchor.fraction < 0 ||
        geometry.anchor.fraction > 1 ||
        (geometry.in_flow && (geometry.panel || !isfinite(geometry.content_height) ||
                              geometry.content_height < 0 || !isfinite(geometry.content_origin))) ||
        (geometry.allocation && (!geometry.in_flow || !isfinite(geometry.reserved_height) ||
                                 geometry.reserved_height < 0)) ||
        (geometry.omit_container && !geometry.omit_past_box) ||
        geometry.omit_first_box > geometry.omit_past_box ||
        geometry.omit_past_box > ui->node_count ||
        (geometry.row_count &&
         (!geometry.in_flow || !geometry.rows || geometry.row_count > ui->node_count ||
          geometry.row_count > SIZE_MAX / sizeof *geometry.rows)))
        return false;
    const cui_scroll_y_intrinsic_window *window = geometry.intrinsic_window;
    if (window &&
        (!geometry.row_count || geometry.content_origin < 0 || !isfinite(window->trailing_extent) ||
         window->trailing_extent < 0 || !isfinite(window->anchor_offset) ||
         window->anchor_offset < 0 || !isfinite(window->overdraw) || window->overdraw < 0 ||
         (window->anchor_row != SIZE_MAX && window->anchor_row >= geometry.row_count)))
        return false;
    size_t past = 0;
    for (size_t i = 0; i < geometry.row_count; ++i) {
        const cui_scroll_y_window_row *row = &geometry.rows[i];
        if (row->first_box < past || row->first_box >= row->past_box ||
            row->past_box > ui->node_count)
            return false;
        past = row->past_box;
    }
    cui_core_fitted_scroll_y value = {.next = ui->fitted_scroll_y, .geometry = geometry};
    if (window) {
        value.geometry.intrinsic_window = cui_core_frame_copy(ui, window, sizeof *window);
        if (!value.geometry.intrinsic_window)
            return false;
    }
    cui_core_fitted_scroll_y *plan = cui_core_frame_copy(ui, &value, sizeof value);
    if (!plan)
        return false;
    ui->fitted_scroll_y = plan;
    return true;
}

bool cui_core_measure_box_height(cui_context *ui, cui_width_height_fn measure, const void *payload,
                                 size_t size) {
    if (!cui_frame_is_submitting(ui) || !measure || (size && !payload) || !ui->depth ||
        ui->overflow_depth || !ui->opened[ui->depth - 1] || ui->error != CUI_OK)
        return false;
    const cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
    if (!node->id || node->layout_only)
        return false;
    cui_core_select_context(ui);
    Clay_LayoutElement *box = Clay__GetOpenLayoutElement();
    Clay_SizingAxis height = box->config.layout.sizing.height;
    if (box->id != node->clay_id || box->config.floating.attachTo != CLAY_ATTACH_TO_NONE ||
        height.type != CLAY__SIZING_TYPE_FIXED || height.size.minMax.min <= 0 ||
        height.size.minMax.min != height.size.minMax.max)
        return false;
    for (const cui_core_width_height *plan = ui->width_heights; plan; plan = plan->next)
        if (plan->box == box)
            return false;
    size_t used = ui->string_used;
    const void *copy = size ? cui_core_frame_copy(ui, payload, size) : NULL;
    cui_core_width_height registration = {.next = ui->width_heights,
                                          .box = box,
                                          .measure = measure,
                                          .payload = copy,
                                          .minimum = height.size.minMax.min};
    cui_core_width_height *plan =
        !size || copy ? cui_core_frame_copy(ui, &registration, sizeof registration) : NULL;
    if (!plan) {
        ui->string_used = used;
        ui->layout_failed = true;
        return false;
    }
    ui->width_heights = plan;
    return true;
}

static size_t cui_core_semantic_index(const cui_context *, cui_id);

bool cui_core_fit_vertical_children(cui_context *ui, cui_id id, cui_core_vertical_measure measure,
                                    const void *payload, size_t bytes, const cui_id *dividers,
                                    size_t count) {
    if (!cui_core_active(ui) || !id || !measure || !payload || !bytes || !dividers || count < 2 ||
        count > ui->config.max_elements)
        return false;
    const uint32_t folded = cui_core_folded(id);
    if (*cui_core_box_id_slot(ui, folded) != folded)
        return false;
    cui_core_select_context(ui);
    Clay_LayoutElementHashMapItem *item = Clay__GetHashMapItem(folded);
    if (item == &Clay_LayoutElementHashMapItem_DEFAULT || !item->layoutElement)
        return false;
    Clay_LayoutElement *parent = item->layoutElement;
    cui_core_box_node *node = parent->config.userData;
    const Clay_LayoutConfig *layout = &parent->config.layout;
    if (!node || (void *)node == ui || node->id != id || node->fit_vertical_children ||
        (size_t)parent->children.length != count || layout->layoutDirection != CLAY_TOP_TO_BOTTOM ||
        layout->padding.top || layout->padding.bottom || layout->childGap)
        return false;
    for (size_t i = 0; i < count; i++) {
        const Clay_LayoutElement *child =
            Clay_LayoutElementArray_Get(&ui->clay->layoutElements, parent->children.elements[i]);
        const Clay_SizingAxis sizing = child->config.layout.sizing.height;
        if (child->isTextElement ||
            (sizing.type != CLAY__SIZING_TYPE_FIXED &&
             (sizing.type != CLAY__SIZING_TYPE_PERCENT || sizing.size.percent != 0)))
            return false;
    }
    size_t used = ui->string_used;
    const void *copy = cui_core_frame_copy(ui, payload, bytes);
    cui_core_vertical_slot *slots =
        copy ? cui_core_frame_reserve(ui, count * sizeof(*slots)) : NULL;
    cui_core_vertical_fit *plan =
        slots ? cui_core_frame_reserve(ui, sizeof(*plan) + (count - 1) * sizeof(size_t)) : NULL;
    if (!plan) {
        ui->string_used = used;
        ui->layout_failed = true;
        return false;
    }
    plan->next = ui->vertical_fits;
    plan->parent = parent;
    plan->measure = measure;
    plan->payload = copy;
    plan->slots = slots;
    for (size_t i = 0; i + 1 < count; i++) {
        const size_t index = cui_core_semantic_index(ui, dividers[i]);
        plan->dividers[i] =
            index < ui->semantic_count && ui->semantics[index].role == CUI_ROLE_SEPARATOR
                ? index
                : SIZE_MAX;
    }
    ui->vertical_fits = plan;
    node->fit_vertical_children = true;
    return true;
}

bool cui_set_hover_hitbox(cui_context *ui, bool enabled) {
    if (!cui_core_active(ui) || !ui->depth || ui->overflow_depth || !ui->opened[ui->depth - 1])
        return false;
    cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
    if (!node->id)
        return false;
    node->hover_hitbox = enabled;
    return true;
}
bool cui_set_prepaint(cui_context *ui, cui_prepaint_options options) {
    return cui_set_prepaint_parts(ui, options, NULL, 0);
}
static bool cui_core_add_prepaint(cui_context *ui, cui_prepaint_options options, const void *tail,
                                  size_t tail_bytes, bool shared) {
    if (!cui_core_active(ui) || !ui->depth || ui->overflow_depth || !ui->opened[ui->depth - 1])
        return false;
    size_t n = ui->node_stack[ui->depth - 1];
    cui_core_box_node *node = &ui->nodes[n];
    if (!node->id || !options.callback || (!shared && !options.command_budget) ||
        (options.payload_bytes && !options.payload) || (tail_bytes && !tail))
        return false;
    if (node->prepaint != SIZE_MAX) {
        cui_core_fail(ui, CUI_ERROR_DUPLICATE_ID);
        return false;
    }
    if (options.deferred_layer == 0)
        options.deferred_layer = node->layer;
    if (options.deferred_layer < node->layer)
        return false;
    if (ui->prepaint_count == ui->config.max_elements ||
        options.command_budget > ui->config.max_commands - ui->prepaint_reserved) {
        ui->prepaint_capacity = true;
        cui_core_capacity(
            ui,
            ui->prepaint_count == ui->config.max_elements ? "prepaint registrations"
                                                          : "prepaint reserved commands",
            node->id,
            ui->prepaint_count == ui->config.max_elements ? ui->prepaint_count
                                                          : ui->prepaint_reserved,
            ui->prepaint_count == ui->config.max_elements ? 1 : options.command_budget,
            ui->prepaint_count == ui->config.max_elements ? ui->config.max_elements
                                                          : ui->config.max_commands);
        return false;
    }
    const void *payload = NULL;
    if (options.payload_bytes || tail_bytes) {
        payload =
            cui_core_frame_copy_parts(ui, options.payload, options.payload_bytes, tail, tail_bytes);
        if (!payload) {
            ui->prepaint_capacity = true;
            return false;
        }
    }
    options.payload = payload;
    options.payload_bytes += tail_bytes;
    node->prepaint = ui->prepaint_count;
    if (options.hover_hitbox)
        node->hover_hitbox = true;
    ui->prepaints[ui->prepaint_count++] = (cui_core_prepaint){.node = n,
                                                              .offset = ui->prepaint_reserved,
                                                              .budget = options.command_budget,
                                                              .options = options};
    ui->prepaint_reserved += options.command_budget;
    Clay__GetOpenLayoutElement()->config.custom.customData = node;
    return true;
}
bool cui_set_prepaint_parts(cui_context *ui, cui_prepaint_options options, const void *tail,
                            size_t tail_bytes) {
    return cui_core_add_prepaint(ui, options, tail, tail_bytes, false);
}
bool cui_core_set_prepaint_shared(cui_context *ui, cui_prepaint_fn callback, const void *payload,
                                  size_t bytes) {
    return cui_core_add_prepaint(
        ui,
        (cui_prepaint_options){.callback = callback, .payload = payload, .payload_bytes = bytes},
        NULL, 0, true);
}
static bool cui_core_writer(cui_prepaint_writer *writer) {
    return writer && writer->ui && writer->ui->prepainting &&
           writer->ui->prepaint_writer == writer &&
           writer->registration < writer->ui->prepaint_count;
}
static bool cui_core_prepaint_read_bounds(cui_prepaint_writer *writer, cui_id id, cui_rect *out,
                                          bool own_layer) {
    if (!cui_core_writer(writer) || !id || !out)
        return false;
    cui_context *ui = writer->ui;
    uint32_t folded = cui_core_folded(id);
    if (*cui_core_box_id_slot(ui, folded) != folded)
        return false;
    Clay_LayoutElementHashMapItem *item = Clay__GetHashMapItem(folded);
    if (item == &Clay_LayoutElementHashMapItem_DEFAULT || !item->layoutElement)
        return false;
    cui_core_box_node *node = item->layoutElement->config.userData;
    if (!node || (void *)node == ui || node->id != id ||
        (own_layer && node->layer != ui->nodes[ui->prepaints[writer->registration].node].layer))
        return false;
    const cui_core_geometry *geometry = &ui->geometry[node - ui->nodes];
    if (!geometry->found)
        return false;
    *out = geometry->bounds;
    return true;
}
bool cui_core_prepaint_bounds(cui_prepaint_writer *writer, cui_id id, cui_rect *out) {
    return cui_core_prepaint_read_bounds(writer, id, out, true);
}
bool cui_core_prepaint_layout_bounds(cui_prepaint_writer *writer, cui_id id, cui_rect *out) {
    return cui_core_prepaint_read_bounds(writer, id, out, false);
}
static bool cui_core_prepaint_rect(cui_rect r) {
    return isfinite(r.x) && isfinite(r.y) && isfinite(r.w) && isfinite(r.h) && r.w >= 0 &&
           r.h >= 0 && isfinite(r.x + r.w) && isfinite(r.y + r.h);
}
static bool cui_core_prepaint_command(cui_draw_command *c) {
    if (!cui_core_prepaint_rect(c->bounds) || c->type < CUI_DRAW_RECT ||
        c->type > CUI_DRAW_INSET_SHADOW || c->type == CUI_DRAW_CLIP_PUSH ||
        c->type == CUI_DRAW_CLIP_POP)
        return false;
    if (!isfinite(c->radius) || c->radius < 0 || !isfinite(c->stroke) || c->stroke < 0)
        return false;
    if (c->custom_corners) {
        const float radii[] = {c->corner_radii.top_left, c->corner_radii.top_right,
                               c->corner_radii.bottom_left, c->corner_radii.bottom_right};
        for (size_t i = 0; i < 4; i++)
            if (!isfinite(radii[i]) || radii[i] < 0)
                return false;
    }
    if (c->custom_border_edges) {
        const float edges[] = {c->border_edges.left, c->border_edges.right, c->border_edges.top,
                               c->border_edges.bottom};
        for (size_t i = 0; i < 4; i++)
            if (!isfinite(edges[i]) || edges[i] < 0)
                return false;
    }
    if (c->type == CUI_DRAW_DROP_SHADOW)
        return cui_drop_shadow_bounds(c->shadow, &c->bounds);
    if (c->type == CUI_DRAW_INSET_SHADOW)
        return cui_inset_shadow_bounds_checked(c->shadow, &c->bounds);
    if (c->type == CUI_DRAW_IMAGE)
        return cui_core_bitmap_paint_valid(&c->bitmap);
    if (c->type == CUI_DRAW_MESH)
        return cui_core_mesh_bounds(c->mesh, &c->bounds);
    if (c->type != CUI_DRAW_TEXT)
        return true;
    if (!isfinite(c->font_size) || c->font_size <= 0 || c->font_size > 65535 ||
        !cui_core_text_style_valid(c->text_style))
        return false;
    if (c->text_source.paragraph.length) {
        if (!cui_text_line_source_valid(c->text_source) ||
            c->text_color_count > CUI_TEXT_COLOR_SPAN_MAX ||
            (c->text_color_count && !c->text_colors))
            return false;
        size_t previous = c->text_source.byte_start;
        for (size_t i = 0; i < c->text_color_count; i++) {
            cui_text_line_source range = {c->text_source.paragraph, c->text_colors[i].byte_start,
                                          c->text_colors[i].byte_end};
            if (range.byte_start < previous || range.byte_end > c->text_source.byte_end ||
                !cui_text_line_source_valid(range))
                return false;
            previous = range.byte_end;
        }
    } else if ((c->text.length && !c->text.data) || c->text.length > INT32_MAX ||
               c->text_color_count)
        return false;
    return true;
}
bool cui_prepaint_inset_shadow(cui_prepaint_writer *writer, const cui_inset_shadow_paint *paint,
                               bool deferred) {
    if (!paint)
        return cui_prepaint_emit(writer, NULL, deferred);
    cui_draw_command command = {.type = CUI_DRAW_INSET_SHADOW, .shadow = *paint};
    return cui_prepaint_emit(writer, &command, deferred);
}
bool cui_prepaint_drop_shadow(cui_prepaint_writer *writer, const cui_drop_shadow_paint *paint,
                              bool deferred) {
    if (!paint)
        return cui_prepaint_emit(writer, NULL, deferred);
    cui_draw_command command = {.type = CUI_DRAW_DROP_SHADOW, .shadow = *paint};
    return cui_prepaint_emit(writer, &command, deferred);
}
static bool cui_core_prepaint_emit(cui_prepaint_writer *writer, const cui_draw_command *command,
                                   bool deferred, bool frame_text) {
    if (!cui_core_writer(writer))
        return false;
    cui_context *ui = writer->ui;
    cui_core_prepaint *p = &ui->prepaints[writer->registration];
    if (ui->prepaint_failed)
        return false;
    cui_draw_command c = command ? *command : (cui_draw_command){.type = (cui_draw_type)-1};
    if (!command ||
        (c.text_paint.kind == CUI_TEXT_PAINT_LINEAR &&
         (c.type != CUI_DRAW_TEXT || c.text_color_count)) ||
        !cui_text_paint_valid(c.text_paint, true) || !cui_core_prepaint_command(&c) ||
        (c.type == CUI_DRAW_TEXT && !cui_core_tracking_supported(ui, c.text_style)) ||
        (deferred && !p->info.modal_allowed)) {
        cui_core_fail(ui, CUI_ERROR_LAYOUT);
        return false;
    }
    bool local = p->emitted_local || !deferred;
    bool late = p->emitted_late || deferred;
    size_t needed = p->count + 1 + 2 * (local + late);
    if (needed > p->budget) {
        cui_core_capacity(ui, "prepaint writer commands", ui->nodes[p->node].id, p->count,
                          needed - p->count, p->budget);
        return false;
    }
    if (c.type == CUI_DRAW_TEXT) {
        if (c.text_source.paragraph.length) {
            if (!frame_text)
                c.text_source.paragraph = cui_core_copy_string(ui, c.text_source.paragraph);
            if (ui->prepaint_failed)
                return false;
            c.text = (cui_str){c.text_source.paragraph.data + c.text_source.byte_start,
                               c.text_source.byte_end - c.text_source.byte_start};
            if (c.text_color_count) {
                c.text_colors = cui_core_frame_copy(ui, c.text_colors,
                                                    c.text_color_count * sizeof(*c.text_colors));
                if (!c.text_colors)
                    return false;
            }
        } else if (!frame_text) {
            c.text = cui_core_copy_string(ui, c.text);
            if (ui->prepaint_failed)
                return false;
        }
        if (c.text_paint.kind == CUI_TEXT_PAINT_LINEAR) {
            cui_text_gradient_stop *stops = cui_core_frame_copy(
                ui, c.text_paint.stops, c.text_paint.stop_count * sizeof(*stops));
            if (!stops)
                return false;
            for (size_t i = 0; i < c.text_paint.stop_count; ++i)
                stops[i].color.a = (uint8_t)(stops[i].color.a * p->info.opacity);
            c.text_paint.stops = stops;
        }
    }
    ui->prepaint_commands[p->offset + p->count] = c;
    ui->prepaint_deferred[p->offset + p->count] = deferred;
    p->count++;
    p->emitted_local = local;
    p->emitted_late = late;
    return true;
}
bool cui_prepaint_emit(cui_prepaint_writer *writer, const cui_draw_command *command,
                       bool deferred) {
    return cui_core_prepaint_emit(writer, command, deferred, false);
}
bool cui_core_prepaint_frame_text(cui_prepaint_writer *writer, const cui_draw_command *command) {
    if (!cui_core_writer(writer) || !command || command->type != CUI_DRAW_TEXT ||
        command->text_color_count)
        return false;
    cui_context *ui = writer->ui;
    cui_str text =
        command->text_source.paragraph.length ? command->text_source.paragraph : command->text;
    uintptr_t start = (uintptr_t)ui->strings, data = (uintptr_t)text.data;
    if (data < start || data - start > ui->string_used ||
        text.length > ui->string_used - (size_t)(data - start))
        return false;
    return cui_core_prepaint_emit(writer, command, false, true);
}
void cui_core_prepaint_text_scroll(cui_prepaint_writer *writer, cui_id owner, cui_size offset,
                                   cui_size maximum) {
    if (!cui_core_writer(writer))
        return;
    cui_context *ui = writer->ui;
    for (size_t i = 0; i < ui->semantic_count; ++i) {
        cui_semantic *node = &ui->semantics[i];
        if (node->id == owner && node->details.multiline && node->details.scrollable) {
            node->details.scroll_x = offset.width;
            node->details.scroll_y = offset.height;
            node->details.scroll_max_x = maximum.width;
            node->details.scroll_max_y = maximum.height;
            return;
        }
    }
}
cui_size cui_prepaint_measure(cui_prepaint_writer *writer, cui_str text, float size,
                              cui_text_style style) {
    if (!cui_core_writer(writer))
        return (cui_size){0};
    return cui_measure_text_ex(writer->ui, text, size, style);
}
void cui_prepaint_request_frame(cui_prepaint_writer *writer) {
    if (cui_core_writer(writer))
        writer->ui->dirty = true;
}
static cui_rect cui_core_rect_intersection(cui_rect a, cui_rect b) {
    float x = fmaxf(a.x, b.x), y = fmaxf(a.y, b.y);
    return (cui_rect){x, y, fmaxf(0, fminf(a.x + a.w, b.x + b.w) - x),
                      fmaxf(0, fminf(a.y + a.h, b.y + b.h) - y)};
}
static bool cui_core_prepaint_scope(cui_context *ui, size_t scope) {
    for (size_t n = scope; n != SIZE_MAX; n = ui->focus_scopes[n].parent)
        if (!ui->focus_scopes[n].active)
            return false;
    return cui_core_scope_contains(ui->focus_scopes, scope, ui->top_modal);
}
static bool cui_core_prepaint_above(cui_context *ui, size_t candidate, size_t previous) {
    if (previous == SIZE_MAX)
        return true;
    cui_core_box_node *a = &ui->nodes[candidate], *b = &ui->nodes[previous];
    uint64_t ao = ((uint64_t)a->paint_root << 32) | (candidate + 1),
             bo = ((uint64_t)b->paint_root << 32) | (previous + 1);
    return a->layer > b->layer || (a->layer == b->layer && ao >= bo);
}
static void cui_core_prepaint_prepare(cui_context *ui, Clay_RenderCommandArray commands) {
    if (!ui->prepaint_count && !ui->layout_debug)
        return;
    cui_rect viewport = {0, 0, ui->config.width, ui->config.height};
    for (size_t i = 0; i < ui->node_count; i++) {
        Clay_ElementData d = Clay_GetElementData((Clay_ElementId){.id = ui->nodes[i].clay_id});
        cui_rect bounds = {d.boundingBox.x, d.boundingBox.y, d.boundingBox.width,
                           d.boundingBox.height};
        bool valid = cui_core_prepaint_rect(bounds);
        if (!valid) {
            bounds = (cui_rect){0};
            cui_core_fail(ui, CUI_ERROR_LAYOUT);
        }
        ui->geometry[i] = (cui_core_geometry){
            .bounds = bounds,
            .clip = viewport,
            .found = d.found && valid && !ui->nodes[i].scrollbar_hidden,
            .modal_allowed = cui_core_prepaint_scope(ui, ui->nodes[i].focus_scope)};
    }
    size_t hit = SIZE_MAX;
    cui_id hit_id = 0;
    for (size_t i = 0; i < ui->node_count; i++) {
        cui_core_geometry *g = &ui->geometry[i];
        size_t parent = ui->nodes[i].parent;
        if (parent != SIZE_MAX)
            g->clip = ui->geometry[parent].clip;
        if (ui->nodes[i].clip)
            g->clip = cui_core_rect_intersection(g->clip, g->bounds);
        g->visible = cui_core_rect_intersection(g->bounds, g->clip);
        if (g->found && g->modal_allowed && !ui->nodes[i].layout_only &&
            ui->nodes[i].hover_hitbox && cui_core_pointer_available(ui) &&
            cui_core_inside(g->visible, ui->pointer_x, ui->pointer_y) &&
            cui_core_prepaint_above(ui, i, hit)) {
            hit = i;
            hit_id = ui->nodes[i].id;
        }
    }
    for (size_t i = 0; i < ui->semantic_count; i++) {
        cui_semantic *s = &ui->semantics[i];
        if (s->disabled ||
            (!cui_core_focusable(s) && !s->details.pointer_activatable && !s->details.scrollable) ||
            !cui_core_prepaint_scope(ui, ui->semantic_scopes[i]))
            continue;
        Clay_LayoutElementHashMapItem *item = Clay__GetHashMapItem(cui_core_folded(s->id));
        if (item == &Clay_LayoutElementHashMapItem_DEFAULT || !item->layoutElement)
            continue;
        void *data = item->layoutElement->config.userData;
        if (!data || data == ui)
            continue; /* Layout-only nodes deliberately carry the context marker. */
        size_t n = (size_t)((cui_core_box_node *)data - ui->nodes);
        if (n >= ui->node_count || ui->nodes[n].id != s->id)
            continue;
        cui_core_geometry *g = &ui->geometry[n];
        if (g->found && !ui->nodes[n].inert && !ui->nodes[n].layout_only && g->modal_allowed &&
            cui_core_pointer_available(ui) &&
            cui_core_inside(g->visible, ui->pointer_x, ui->pointer_y) &&
            cui_core_prepaint_above(ui, n, hit)) {
            hit = n;
            hit_id = s->id;
        }
    }
    for (size_t i = 0; i < ui->prepaint_count; i++) {
        cui_core_prepaint *p = &ui->prepaints[i];
        cui_core_box_node *n = &ui->nodes[p->node];
        cui_core_geometry *g = &ui->geometry[p->node];
        p->info = (cui_prepaint_info){.owner = n->id,
                                      .bounds = g->bounds,
                                      .clip = g->clip,
                                      .visible_bounds = g->visible,
                                      .pointer_x = ui->pointer_x,
                                      .pointer_y = ui->pointer_y,
                                      .pointer_valid = cui_core_pointer_available(ui),
                                      .pointer_inside =
                                          cui_core_pointer_available(ui) && g->found &&
                                          cui_core_inside(g->visible, ui->pointer_x, ui->pointer_y),
                                      .modal_allowed = g->modal_allowed,
                                      .inert = n->inert || !g->found,
                                      .pointer_hit = hit_id,
                                      .capture = ui->capture,
                                      .opacity = n->opacity,
                                      .frame_time = ui->frame_time,
                                      .frame_delta = ui->dt,
                                      .pointer_present = ui->pointer_present};
        p->info.pointer_visible =
            p->info.pointer_inside && p->info.modal_allowed && !p->info.inert && hit == p->node;
    }
    (void)commands;
    size_t shared_offset = ui->prepaint_reserved;
    for (size_t iteration = 0; iteration < ui->prepaint_count; iteration++) {
        size_t selected = SIZE_MAX;
        for (size_t i = 0; i < ui->prepaint_count; i++)
            if (!ui->prepaints[i].done &&
                (selected == SIZE_MAX ||
                 cui_core_prepaint_above(ui, ui->prepaints[selected].node, ui->prepaints[i].node)))
                selected = i;
        if (selected == SIZE_MAX)
            break;
        cui_core_prepaint *p = &ui->prepaints[selected];
        p->done = true;
        if (ui->nodes[p->node].layout_only)
            continue;
        bool shared = p->options.command_budget == 0;
        if (shared) {
            p->offset = shared_offset;
            p->budget = ui->config.max_commands - shared_offset;
        }
        size_t bytes = ui->string_used;
        cui_prepaint_writer writer = {ui, selected};
        ui->prepaint_writer = &writer;
        ui->prepainting = true;
        ui->prepaint_failed = false;
        cui_core_paint_context = ui;
        bool ok = p->options.callback(&p->info, p->options.payload, &writer);
        if (!ok)
            cui_core_fail(ui, CUI_ERROR_LAYOUT);
        cui_core_paint_context = NULL;
        ui->prepainting = false;
        ui->prepaint_writer = NULL;
        cui_core_select_context(ui);
        if (ui->prepaint_failed) {
            p->count = 0;
            p->emitted_local = p->emitted_late = false;
            ui->string_used = bytes;
        } else if (shared) {
            shared_offset += p->count + 2 * (p->emitted_local + p->emitted_late);
        }
        if (ui->prepaint_capacity)
            break;
    }
}
static bool cui_core_prepaint_output(cui_context *ui, cui_core_prepaint *p, bool deferred) {
    if (!(deferred ? p->emitted_late : p->emitted_local))
        return true;
    size_t count = p->count;
    if (p->emitted_local && p->emitted_late) {
        count = 0;
        for (size_t i = 0; i < p->count; i++)
            count += ui->prepaint_deferred[p->offset + i] == deferred;
    }
    if (count + 2 > cui_core_command_limit(ui) - ui->count) {
        cui_core_capacity(ui, "prepaint output commands", 0, ui->count, count + 2,
                          cui_core_command_limit(ui));
        ui->count = 0;
        ui->prepaint_capacity = true;
        return false;
    }
    cui_core_emit(ui, (cui_draw_command){
                          .type = CUI_DRAW_CLIP_PUSH,
                          .bounds = deferred ? (cui_rect){0, 0, ui->config.width, ui->config.height}
                                             : p->info.visible_bounds});
    for (size_t i = 0; i < p->count; i++)
        if (ui->prepaint_deferred[p->offset + i] == deferred) {
            cui_draw_command c = ui->prepaint_commands[p->offset + i];
            if (c.type == CUI_DRAW_IMAGE)
                c.bitmap.opacity *= p->info.opacity;
            else if (c.type == CUI_DRAW_DROP_SHADOW || c.type == CUI_DRAW_INSET_SHADOW)
                c.shadow.layer.color.a = (uint8_t)(c.shadow.layer.color.a * p->info.opacity);
            else if (c.type == CUI_DRAW_MESH) {
                c.mesh.color.r *= p->info.opacity;
                c.mesh.color.g *= p->info.opacity;
                c.mesh.color.b *= p->info.opacity;
                c.mesh.color.a *= p->info.opacity;
            } else
                c.color.a = (uint8_t)(c.color.a * p->info.opacity);
            cui_core_emit(ui, c);
        }
    cui_core_emit(ui, (cui_draw_command){.type = CUI_DRAW_CLIP_POP});
    return true;
}
static bool cui_core_prepaint_defer(cui_context *ui, int32_t next_layer) {
    for (;;) {
        size_t selected = SIZE_MAX;
        for (size_t i = 0; i < ui->prepaint_count; i++) {
            cui_core_prepaint *p = &ui->prepaints[i];
            if (p->deferred_done || p->options.deferred_layer >= next_layer)
                continue;
            if (selected == SIZE_MAX ||
                p->options.deferred_layer < ui->prepaints[selected].options.deferred_layer ||
                (p->options.deferred_layer == ui->prepaints[selected].options.deferred_layer &&
                 cui_core_prepaint_above(ui, ui->prepaints[selected].node, p->node)))
                selected = i;
        }
        if (selected == SIZE_MAX)
            return true;
        cui_core_prepaint *p = &ui->prepaints[selected];
        p->deferred_done = true;
        if (!cui_core_prepaint_output(ui, p, true))
            return false;
    }
}

static const void *cui_core_command_paint_owner(const Clay_RenderCommand *command) {
    if (command->commandType == CLAY_RENDER_COMMAND_TYPE_TEXT && command->userData)
        return ((const cui_core_text_source *)command->userData)->paint_owner;
    return command->userData;
}

/* Clay's floating-root scissor wrappers omit zIndex. Resolve their root layer
 * from the first painted command before inserting a deferred stream. */
static int32_t cui_core_prepaint_layer(cui_context *ui, Clay_RenderCommandArray a, int32_t start) {
    for (int32_t i = start; i < a.length; i++) {
        Clay_RenderCommand *c = &a.internalArray[i];
        if (c->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_START ||
            c->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_END)
            continue;
        const void *owner = cui_core_command_paint_owner(c);
        if (owner && owner != ui)
            return ((const cui_core_box_node *)owner)->layer;
        return c->zIndex;
    }
    return INT32_MAX;
}
#include "cui_scroll_layout_internal.h"

void cui_core_mark_scroll_reveal_viewport(cui_context *ui, cui_id owner, bool vertical_only) {
    if (!cui_frame_is_submitting(ui) || !ui->depth || ui->overflow_depth ||
        !ui->opened[ui->depth - 1])
        return;
    cui_core_box_node *node = &ui->nodes[ui->node_stack[ui->depth - 1]];
    if (node->clip && !node->inert && !node->layout_only) {
        node->scroll_reveal_owner = owner;
        node->scroll_reveal_vertical_only = vertical_only;
        ui->scroll_reveal_marked = true;
    }
}
void cui_core_apply_scroll_reveal(cui_context *ui, cui_id owner, float *x, float *y) {
    const uint64_t sequence = cui_frame_sequence(ui);
    if (!sequence || !ui->scroll_reveal || ui->error != CUI_OK ||
        ui->scroll_reveal->apply_frame != sequence)
        return;
    cui_core_reveal *reveal = ui->scroll_reveal;
    for (size_t i = 0; i < reveal->count; ++i) {
        cui_core_reveal_move *move = &reveal->moves[i];
        if (move->owner != owner)
            continue;
        /* Preserve explicit application changes made after the action frame. */
        if (*x == move->old_x)
            *x = move->x;
        if (*y == move->old_y)
            *y = move->y;
        move->owner = 0;
        return;
    }
}
static cui_rect cui_core_scroll_reveal_bounds(uint32_t id) {
    Clay_ElementData d = Clay_GetElementData((Clay_ElementId){.id = id});
    return (cui_rect){d.boundingBox.x, d.boundingBox.y, d.boundingBox.width, d.boundingBox.height};
}
static float cui_core_scroll_reveal_axis(float start, float length, float viewport, float offset,
                                         float maximum, bool leading, bool trailing) {
    if (!(maximum > 0))
        return offset;
    float end = start + length;
    float next = offset;
    if (leading)
        next += start;
    else if (trailing)
        next += end - viewport;
    else if (length <= viewport)
        next += fminf(0, start) + fmaxf(0, end - viewport);
    else if (start > 0)
        next += start;
    else if (end < viewport)
        next += end - viewport;
    return fminf(maximum, fmaxf(0, next));
}
static bool cui_core_scroll_reveal_plan(cui_context *ui, size_t index,
                                        cui_accessibility_scroll_placement placement,
                                        cui_core_reveal_move *plan, size_t *count) {
    size_t n = ui->semantic_nodes[index];
    cui_rect area = cui_core_scroll_reveal_bounds(cui_core_folded(ui->semantics[index].id));
    const bool left = placement == CUI_ACCESSIBILITY_SCROLL_LEFT_EDGE ||
                      placement == CUI_ACCESSIBILITY_SCROLL_TOP_LEFT;
    const bool right = placement == CUI_ACCESSIBILITY_SCROLL_RIGHT_EDGE ||
                       placement == CUI_ACCESSIBILITY_SCROLL_BOTTOM_RIGHT;
    const bool top = placement == CUI_ACCESSIBILITY_SCROLL_TOP_EDGE ||
                     placement == CUI_ACCESSIBILITY_SCROLL_TOP_LEFT;
    const bool bottom = placement == CUI_ACCESSIBILITY_SCROLL_BOTTOM_EDGE ||
                        placement == CUI_ACCESSIBILITY_SCROLL_BOTTOM_RIGHT;
    if (!(area.w > 0 && area.h > 0))
        return false;
    for (n = ui->nodes[n].parent; n != SIZE_MAX; n = ui->nodes[n].parent) {
        const cui_core_box_node *node = &ui->nodes[n];
        if (!node->clip)
            continue;
        cui_rect viewport = cui_core_scroll_reveal_bounds(node->clay_id);
        if (node->scroll_reveal_owner) {
            for (size_t i = 0; i < ui->semantic_count; ++i) {
                const cui_semantic *owner = &ui->semantics[i];
                if (owner->id != node->scroll_reveal_owner || owner->disabled ||
                    !owner->details.scrollable ||
                    !cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i],
                                             ui->top_modal))
                    continue;
                cui_semantic_details d = owner->details;
                float x = d.scroll_x;
                if (!node->scroll_reveal_vertical_only)
                    x = cui_core_scroll_reveal_axis(area.x - viewport.x, area.w, viewport.w,
                                                    d.scroll_x, d.scroll_max_x, left, right);
                float y = cui_core_scroll_reveal_axis(area.y - viewport.y, area.h, viewport.h,
                                                      d.scroll_y, d.scroll_max_y, top, bottom);
                if (*count == CUI_CORE_STACK_MAX || !isfinite(x) || !isfinite(y))
                    return false;
                plan[(*count)++] = (cui_core_reveal_move){owner->id, d.scroll_x, d.scroll_y, x, y};
                area.x += d.scroll_x - x;
                area.y += d.scroll_y - y;
                break;
            }
        }
        area = cui_core_rect_intersection(area, viewport);
        if (!(area.w > 0 && area.h > 0))
            return false;
    }
    return *count != 0;
}
static bool cui_core_stage_scroll_reveal(cui_context *ui, size_t e) {
    const size_t origin = ui->event_origin[e];
    const cui_id target = ui->events[e].accessibility_target;
    if (ui->event_consumed[e] || !ui->event_targets[e] || origin >= CUI_CORE_EVENT_MAX ||
        ui->error != CUI_OK || ui->ambiguous_box_ids || ui->layout_failed || ui->v2_failed)
        return false;

    cui_core_reveal *reveal = ui->scroll_reveal;
    const cui_core_reveal_request request = reveal->requests[origin];
    for (size_t i = 0; i < ui->semantic_count; ++i) {
        const cui_semantic *s = &ui->semantics[i];
        if (s->id != target || !request.owner ||
            !cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i], ui->top_modal) ||
            cui_core_scroll_reveal_nearest(ui, i) != request.owner)
            continue;
        for (size_t old = 0; old < ui->previous_count; ++old)
            if (ui->previous[old].id == target && ui->previous[old].role == s->role) {
                cui_core_reveal_move plan[CUI_CORE_STACK_MAX];
                size_t count = 0, extra = 0;
                if (!cui_core_scroll_reveal_plan(ui, i, request.placement, plan, &count))
                    return false;
                /* Check capacity before changing any staged owner. */
                size_t slots[CUI_CORE_STACK_MAX];
                for (size_t j = 0; j < count; ++j) {
                    size_t slot = 0;
                    while (slot < reveal->count && reveal->moves[slot].owner != plan[j].owner)
                        ++slot;
                    slots[j] = slot == reveal->count ? reveal->count + extra++ : slot;
                }
                if (extra > CUI_CORE_STACK_MAX - reveal->count)
                    return false;
                for (size_t j = 0; j < count; ++j)
                    reveal->moves[slots[j]] = plan[j];
                reveal->count += extra;
                return true;
            }
        break;
    }
    return false;
}
static void cui_core_finalize_scroll_reveal(cui_context *ui) {
    cui_core_reveal *reveal = ui->scroll_reveal;
    if (!reveal)
        return;
    /* Unmounted or newly disabled owners cannot carry a move into a later frame. */
    reveal->count = 0;
    for (size_t e = 0; e < ui->event_count; ++e) {
        if (ui->events[e].type != CUI_EVENT_ACCESSIBILITY_ACTION ||
            ui->events[e].accessibility_action != CUI_ACCESSIBILITY_SCROLL_INTO_VIEW)
            continue;
        if (!cui_core_stage_scroll_reveal(ui, e))
            ui->event_targets[e] = 0;
        ui->event_consumed[e] = true;
    }
    size_t moved = 0;
    for (size_t i = 0; i < reveal->count; ++i) {
        cui_core_reveal_move move = reveal->moves[i];
        if (move.x != move.old_x || move.y != move.old_y)
            reveal->moves[moved++] = move;
    }
    reveal->count = moved;
    if (moved) {
        reveal->apply_frame = ui->frame_sequence == UINT64_MAX ? 1 : ui->frame_sequence + 1;
        ui->dirty = true;
    }
}

static bool cui_core_box_outline(const cui_core_box_node *node, cui_rect bounds, float opacity,
                                 cui_draw_command *out) {
    if (node->outline_width <= 0)
        return false;
    float expansion = node->outline_width + node->outline_offset;
    bounds.x -= expansion;
    bounds.y -= expansion;
    bounds.w += expansion * 2;
    bounds.h += expansion * 2;
    if (!isfinite(bounds.w) || !isfinite(bounds.h) || bounds.w <= 0 || bounds.h <= 0)
        return false;
    cui_color color = node->outline_color;
    color.a = (uint8_t)(color.a * opacity);
    cui_corner_radii radii = node->outline_radii;
    *out = (cui_draw_command){.type = CUI_DRAW_BORDER,
                              .bounds = bounds,
                              .color = color,
                              .stroke = node->outline_width,
                              .custom_corners = true,
                              .corner_radii = {fmaxf(0, radii.top_left + expansion),
                                               fmaxf(0, radii.top_right + expansion),
                                               fmaxf(0, radii.bottom_left + expansion),
                                               fmaxf(0, radii.bottom_right + expansion)}};
    return true;
}

static bool cui_core_edit_caret_current(const cui_context *ui) {
    return !ui->edit_caret.suspended && ui->edit_caret.owner && ui->edit_caret.owner == ui->focus &&
           ui->edit_caret.focus == ui->focus_generation &&
           ui->edit_caret.frame == ui->frame_sequence;
}

void cui_core_set_edit_caret_suspended(cui_context *ui, bool suspended) {
    if (!ui || !cui_core_mutation(ui) || ui->edit_caret.suspended == suspended)
        return;
    ui->edit_caret.suspended = suspended;
    ui->edit_caret.frame = 0;
    ui->dirty = true;
}

void cui_core_mark_edit_caret(cui_context *ui, cui_id owner, cui_edit_caret_activity activity,
                              double *started) {
    if (!cui_frame_paint_enabled(ui) || !owner || owner != ui->focus || !ui->depth ||
        ui->overflow_depth || !ui->opened[ui->depth - 1] || cui_core_inert(ui))
        return;
    ui->nodes[ui->node_stack[ui->depth - 1]].edit_caret_owner = owner;
    if (ui->edit_caret.suspended)
        return;
    uint64_t frame = ui->frame_sequence;
    if (!cui_core_edit_caret_current(ui)) {
        cui_edit_caret_activity previous = ui->edit_caret.activity;
        if (!ui->edit_caret.frame || frame - ui->edit_caret.frame != 1 ||
            ui->edit_caret.owner != owner || ui->edit_caret.focus != ui->focus_generation ||
            ui->edit_caret.reduced != ui->reduced_motion || activity.changed ||
            previous.revision != activity.revision || previous.cursor != activity.cursor ||
            previous.anchor != activity.anchor || previous.affinity != activity.affinity ||
            previous.composing != activity.composing)
            ui->edit_caret.started = ui->frame_time;
        ui->edit_caret.owner = owner;
        ui->edit_caret.frame = frame;
        ui->edit_caret.focus = ui->focus_generation;
        ui->edit_caret.reduced = ui->reduced_motion;
        ui->edit_caret.activity = activity;
        ui->edit_caret.visible = ui->reduced_motion || activity.composing ||
                                 fmod(ui->frame_time - ui->edit_caret.started, 1) < .5;
    }
    if (started)
        *started = ui->edit_caret.started;
}

bool cui_core_prepaint_edit_caret(cui_prepaint_writer *writer, cui_id owner, cui_rect bounds) {
    if (!cui_core_writer(writer) || !cui_core_prepaint_rect(bounds))
        return false;
    cui_context *ui = writer->ui;
    const cui_core_prepaint *p = &ui->prepaints[writer->registration];
    if (!owner || ui->focus != owner || p->info.inert || !p->info.modal_allowed)
        return false;
    ui->text_input_owner = owner;
    ui->text_input_bounds = bounds;
    ui->text_geometry_ime_owner = 0;
    return ui->nodes[p->node].edit_caret_owner == owner && cui_core_edit_caret_current(ui) &&
           ui->edit_caret.visible;
}

static void cui_core_scroll_omit_branch(cui_context *ui, cui_id id) {
    const size_t root = cui_core_sl_node(ui, id);
    for (size_t n = root; n < ui->node_count; ++n)
        if (cui_core_sl_descendant(ui, n, root))
            ui->nodes[n].inert = true;
}

static void cui_core_scroll_omit_box_range(cui_context *ui, size_t first, size_t past) {
    for (size_t n = first; n < past; ++n) {
        ui->nodes[n].inert = true;
        ui->nodes[n].layout_only = true;
    }
}

static bool cui_core_measure_intrinsic_scroll_window(cui_context *ui, Clay_LayoutElement *content,
                                                     const cui_scroll_y_projection *g,
                                                     float *extent, float *requested_offset) {
    const cui_scroll_y_intrinsic_window *window = g->intrinsic_window;
    const Clay_LayoutConfig *layout = &content->config.layout;
    if (layout->layoutDirection != CLAY_TOP_TO_BOTTOM || layout->childGap || layout->padding.top ||
        layout->padding.bottom || (size_t)content->children.length != g->row_count)
        return false;
    double y = g->content_origin;
    for (size_t i = 0; i < g->row_count; ++i) {
        cui_scroll_y_window_row *row = &g->rows[i];
        const Clay_LayoutElement *box = cui_core_sl_element_node(ui, row->first_box);
        if (!box || box != Clay_LayoutElementArray_Get(&ui->clay->layoutElements,
                                                       content->children.elements[i]))
            return false;
        const float height = box->dimensions.height;
        if (!isfinite(height) || height < 0)
            return false;
        if (i == window->anchor_row)
            *requested_offset = (float)(y + fmin(window->anchor_offset, height));
        row->begin = y;
        row->end = y + height;
        y = row->end;
    }
    const double total = y + window->trailing_extent;
    if (!isfinite(total) || total > FLT_MAX)
        return false;
    *extent = (float)total;
    return true;
}

static void cui_core_custom_layout_y(Clay_Context *clay, void *user) {
    cui_context *ui = user;
    if (!ui || ui->clay != clay || ui->error != CUI_OK || ui->ambiguous_box_ids)
        return;
    for (cui_core_fitted_scroll_y *plan = ui->fitted_scroll_y; plan; plan = plan->next) {
        const cui_scroll_y_projection *g = &plan->geometry;
        Clay_LayoutElement *owner = cui_core_sl_element(ui, g->owner);
        Clay_LayoutElement *viewport = cui_core_sl_element(ui, g->viewport);
        Clay_LayoutElement *content = cui_core_sl_element(ui, g->content);
        const Clay_LayoutElement *container =
            g->omit_container ? cui_core_sl_element(ui, g->omit_container) : NULL;
        if (!owner || !viewport || !content || !viewport->config.clip.vertical ||
            (g->omit_container && !container)) {
            cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "resolve vertical scroll viewport");
            ui->layout_failed = true;
            return;
        }
        if (g->panel) {
            Clay_LayoutElement *panel = cui_core_sl_element(ui, g->panel);
            Clay_LayoutElement *header = cui_core_sl_element(ui, g->header);
            if (!panel || !header || panel->children.length != 2 ||
                panel->config.layout.layoutDirection != CLAY_TOP_TO_BOTTOM ||
                Clay_LayoutElementArray_Get(&clay->layoutElements, panel->children.elements[0]) !=
                    header ||
                Clay_LayoutElementArray_Get(&clay->layoutElements, panel->children.elements[1]) !=
                    owner) {
                cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "fit vertical scroll column");
                ui->layout_failed = true;
                return;
            }
            const Clay_LayoutConfig *layout = &panel->config.layout;
            const float remaining = panel->dimensions.height - header->dimensions.height -
                                    layout->padding.top - layout->padding.bottom - layout->childGap;
            owner->dimensions.height = viewport->dimensions.height = fmaxf(0, remaining);
        } else if (g->in_flow) {
            if (owner->children.length < 1 || viewport->children.length != 1 ||
                Clay_LayoutElementArray_Get(&clay->layoutElements, owner->children.elements[0]) !=
                    viewport ||
                Clay_LayoutElementArray_Get(&clay->layoutElements,
                                            viewport->children.elements[0]) != content) {
                cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "resolve flow scroll viewport");
                ui->layout_failed = true;
                return;
            }
        } else if (owner != viewport ||
                   content->config.floating.attachTo != CLAY_ATTACH_TO_PARENT ||
                   content->config.floating.parentId != owner->id) {
            cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "resolve attached scroll content");
            ui->layout_failed = true;
            return;
        }

        const bool collapsed = container && container->dimensions.height < 1;
        const float height = collapsed || (g->omit_past_box && viewport->dimensions.height < 1)
                                 ? 0
                                 : viewport->dimensions.height;
        float extent = g->in_flow ? g->content_height : content->dimensions.height;
        float offset = g->requested_offset;
        if (height > 0 && g->intrinsic_window &&
            !cui_core_measure_intrinsic_scroll_window(ui, content, g, &extent, &offset)) {
            cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "measure visible scroll rows");
            ui->layout_failed = true;
            return;
        }
        const float maximum = height > 0 ? fmaxf(0, extent - height) : 0;
        if (g->in_flow) {
            const cui_id focus_root = g->focus_target ? g->focus_target : g->owner;
            if (g->focus_visible) {
                Clay_LayoutElement *focus = cui_core_sl_element(ui, focus_root);
                const uint16_t ring =
                    !g->disabled && (maximum > 0 || g->horizontal_maximum > 0) ? 2 : 0;
                if (focus)
                    focus->config.border.width = (Clay_BorderWidth){ring, ring, ring, ring, 0};
            }
            if (height <= 0 && !g->omit_past_box)
                cui_core_scroll_omit_branch(ui, focus_root);
        }
        if (height > 0) {
            offset = cui_core_scroll_y_anchor_offset(g->anchor, offset, height);
            offset = g->align_end ? maximum : fminf(fmaxf(0, offset), maximum);
        }
        const double overdraw = g->intrinsic_window ? g->intrinsic_window->overdraw : 0;
        for (size_t i = 0; i < g->row_count; ++i) {
            const cui_scroll_y_window_row *row = &g->rows[i];
            if (height > 0 && row->end + overdraw > offset &&
                row->begin - overdraw < (double)offset + height)
                continue;
            cui_core_scroll_omit_box_range(ui, row->first_box, row->past_box);
        }
        const float draw_offset = height > 0 ? (float)(g->content_origin - offset) : 0;
        if (g->in_flow)
            viewport->config.clip.childOffset.x =
                height > 0 ? (float)(g->horizontal_origin - g->horizontal_offset) : 0;
        if (g->panel || g->in_flow)
            viewport->config.clip.childOffset.y = draw_offset;
        else
            content->config.floating.offset.y = draw_offset;

        if (g->bar) {
            const bool gutter = (g->panel || g->in_flow) && !g->overlay_bar;
            const float bar_extent =
                gutter ? owner->dimensions.width : fminf(owner->dimensions.width, height);
            const float bar_width = fminf(g->thickness, bar_extent * .5f);
            const bool show = g->show_bar && height > 0 && bar_width > 0 &&
                              ((gutter && !g->bar_requires_range) || maximum > 0);
            const cui_rect track =
                show ? (cui_rect){owner->dimensions.width - bar_width, 0, bar_width, height}
                     : (cui_rect){0};
            const cui_rect thumb =
                show ? cui_scrollbar_thumb_geometry((cui_rect){0, 0, bar_width, height}, offset,
                                                    height, height + maximum, true, g->min_thumb)
                     : (cui_rect){0};
            ++ui->measuring_depth;
            const bool ok = cui_core_project_scrollbar(ui, g->bar, g->thumb, track, thumb,
                                                       height > 0 ? offset : 0, maximum,
                                                       g->disabled || maximum <= 0, true);
            --ui->measuring_depth;
            if (!ok) {
                cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "project vertical scroll bar");
                ui->layout_failed = true;
                return;
            }
            Clay_LayoutElement *handle = cui_core_sl_element(ui, g->thumb);
            const cui_color color =
                g->disabled || maximum <= 0 ? g->inactive_thumb : g->active_thumb;
            handle->config.backgroundColor = (Clay_Color){color.r, color.g, color.b, color.a};
        }
        if (g->horizontal_bar) {
            const float width = viewport->dimensions.width;
            const float thickness = owner->dimensions.height - height;
            const bool show = g->show_horizontal_bar && height > 0 && width > 0 && thickness > 0;
            const cui_rect track = show ? (cui_rect){0, height, width, thickness} : (cui_rect){0};
            const cui_rect thumb =
                show ? cui_scrollbar_thumb_geometry(
                           (cui_rect){0, 0, width, thickness}, g->horizontal_offset, width,
                           width + g->horizontal_maximum, false, g->min_thumb)
                     : (cui_rect){0};
            ++ui->measuring_depth;
            const bool ok = cui_core_project_scrollbar(
                ui, g->horizontal_bar, g->horizontal_thumb, track, thumb, g->horizontal_offset,
                g->horizontal_maximum, g->disabled || g->horizontal_maximum <= 0, false);
            --ui->measuring_depth;
            if (!ok) {
                cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "project horizontal scroll bar");
                ui->layout_failed = true;
                return;
            }
        }
        const bool omitted = container ? collapsed : height <= 0;
        if (omitted && g->omit_past_box)
            cui_core_scroll_omit_box_range(ui, g->omit_first_box, g->omit_past_box);
        plan->resolved = true;
        plan->visible = height > 0;
        plan->applied_offset = offset;
        plan->applied_maximum = maximum;
    }
    for (const cui_core_collapsed_height *plan = ui->collapsed_heights; plan; plan = plan->next) {
        const Clay_LayoutElement *owner = cui_core_sl_element_node(ui, plan->first_box);
        if (!owner) {
            cui_core_fail_at(ui, CUI_ERROR_LAYOUT, "resolve collapsible box height");
            ui->layout_failed = true;
            return;
        }
        if (owner->dimensions.height < 1)
            cui_core_scroll_omit_box_range(ui, plan->first_box, plan->past_box);
    }
}
static void cui_core_publish_fitted_scroll_y(cui_context *ui) {
    if (ui->error != CUI_OK || ui->layout_failed || ui->v2_failed || ui->prepaint_failed)
        return;
    for (cui_core_fitted_scroll_y *p = ui->fitted_scroll_y; p; p = p->next) {
        if (!p->resolved)
            continue;
        *p->geometry.offset = p->applied_offset;
        if (p->geometry.maximum)
            *p->geometry.maximum = p->applied_maximum;
        if (p->geometry.last_viewport && (p->visible || p->geometry.omit_past_box)) {
            const Clay_LayoutElement *viewport = cui_core_sl_element(ui, p->geometry.viewport);
            *p->geometry.last_viewport =
                p->visible ? (cui_size){viewport->dimensions.width, viewport->dimensions.height}
                           : (cui_size){0};
        }
        const cui_id owner_id =
            p->geometry.semantic_owner ? p->geometry.semantic_owner : p->geometry.owner;
        cui_semantic *owner = cui_core_sl_track_semantic(ui, owner_id);
        if (owner) {
            owner->details.scroll_y = p->visible ? p->applied_offset : 0;
            owner->details.scroll_max_y = p->applied_maximum;
            if (p->geometry.semantic_owner)
                owner->details.scrollable =
                    !p->geometry.disabled &&
                    (p->applied_maximum > 0 || owner->details.scroll_max_x > 0);
        }
        if (p->geometry.in_flow && !p->geometry.semantic_owner) {
            const cui_id target = p->geometry.focus_target;
            cui_semantic *focus = target && target != p->geometry.owner
                                      ? cui_core_sl_track_semantic(ui, target)
                                      : owner;
            const bool tab = target &&
                             (p->applied_maximum > 0 || p->geometry.horizontal_maximum > 0) &&
                             !p->geometry.disabled;
            if (focus) {
                focus->details.focusable = tab || p->geometry.selectable;
                focus->tab_stop_disabled = !tab;
                if (!focus->tab_ordered)
                    focus->tab_index = tab ? 0 : -1;
            }
        }
    }
}

static cui_draw_list cui_core_end_frame(cui_context *ui) {
    if (!cui_core_active(ui))
        return (cui_draw_list){0};
    ui->layout_debug_ready = false;
    ui->resolving_layout = true;
    const size_t unbalanced_counts[] = {ui->depth + ui->overflow_depth, ui->scope_count,
                                        ui->focus_depth, ui->tab_depth};
    const char *unbalanced_names[] = {"box scopes", "ID scopes", "focus scopes", "tab groups"};
    for (size_t i = 0; i < 4; ++i) {
        if (!unbalanced_counts[i])
            continue;
        cui_diagnostic d = {.error = CUI_ERROR_LIFECYCLE,
                            .detail = CUI_DIAGNOSTIC_UNBALANCED_SCOPE,
                            .used = unbalanced_counts[i]};
        if (i == 2)
            d.id = ui->focus_scopes[ui->focus_stack[ui->focus_depth - 1]].id;
        snprintf(d.operation, sizeof d.operation, "%s",
                 ui->frame_v2 ? "cui_end_frame_v2" : "cui_end_frame");
        snprintf(d.subsystem, sizeof d.subsystem, "%s", unbalanced_names[i]);
        snprintf(d.message, sizeof d.message, "Unclosed %s at end_frame", unbalanced_names[i]);
        cui_report_diagnostic(ui, &d);
    }
    ui->overflow_depth = 0;
    while (ui->depth)
        cui_end_box(ui);
    Clay_RenderCommandArray a = cui_core_scroll_layout_end(ui);
    if (!ui->prepaint_capacity && !ui->layout_failed)
        cui_core_prepaint_prepare(ui, a);
    ui->layout_debug_ready = ui->layout_debug && !ui->prepaint_capacity && !ui->layout_failed;
    ui->count = 0;
    uint32_t underlay_background_id = 0;
    size_t conversion_clip_depth = 0;
    size_t layout_clip_depth = 0;
    if (ui->prepaint_capacity || ui->layout_failed)
        goto cui_core_commands_done;
    for (int32_t i = 0; i < a.length; i++) {
        Clay_RenderCommand *c = &a.internalArray[i];
        if (!conversion_clip_depth && c->commandType != CLAY_RENDER_COMMAND_TYPE_SCISSOR_END &&
            !cui_core_prepaint_defer(ui, cui_core_prepaint_layer(ui, a, i)))
            goto cui_core_commands_done;
        if (c->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_START)
            conversion_clip_depth++;
        else if (c->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_END && conversion_clip_depth)
            conversion_clip_depth--;
        // Clay's closing scissor has no userData. Match suppressed starts by
        // nesting depth so layout-only descendants emit neither half of a clip.
        // Inert painted nodes retain ordinary clipping and their paint.
        if (c->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_START &&
            (layout_clip_depth || cui_core_layout_only_clip(ui, c))) {
            layout_clip_depth++;
            continue;
        }
        if (c->commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_END && layout_clip_depth) {
            layout_clip_depth--;
            continue;
        }
        const void *owner = cui_core_command_paint_owner(c);
        if (layout_clip_depth || cui_core_layout_only_owner(ui, owner))
            continue;
        const cui_core_box_node *paint_node = owner;
        float opacity = paint_node ? paint_node->opacity : 1;
        cui_draw_command d = {.bounds = {c->boundingBox.x, c->boundingBox.y, c->boundingBox.width,
                                         c->boundingBox.height}};
        switch (c->commandType) {
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
            /* The custom underlay already painted this element background. */
            if (c->id == underlay_background_id ||
                (paint_node && paint_node->edit_caret_owner &&
                 (paint_node->edit_caret_owner != ui->focus || !cui_core_edit_caret_current(ui) ||
                  !ui->edit_caret.visible ||
                  !cui_core_scope_contains(ui->focus_scopes, paint_node->focus_scope,
                                           ui->top_modal))))
                continue;
            d.type = CUI_DRAW_RECT;
            d.color = cui_core_color(c->renderData.rectangle.backgroundColor);
            d.radius = c->renderData.rectangle.cornerRadius.topLeft;
            d.corner_radii = (cui_corner_radii){c->renderData.rectangle.cornerRadius.topLeft,
                                                c->renderData.rectangle.cornerRadius.topRight,
                                                c->renderData.rectangle.cornerRadius.bottomLeft,
                                                c->renderData.rectangle.cornerRadius.bottomRight};
            d.custom_corners = true;
            break;
        case CLAY_RENDER_COMMAND_TYPE_IMAGE: {
            d.type = CUI_DRAW_IMAGE;
            d.bitmap = *(const cui_bitmap_paint *)c->renderData.image.imageData;
            Clay_CornerRadius radius = c->renderData.image.cornerRadius;
            d.corner_radii = (cui_corner_radii){radius.topLeft, radius.topRight, radius.bottomLeft,
                                                radius.bottomRight};
            d.custom_corners = true;
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_BORDER:
            d.type = CUI_DRAW_BORDER;
            d.color = cui_core_color(c->renderData.border.color);
            d.radius = c->renderData.border.cornerRadius.topLeft;
            d.stroke = c->renderData.border.width.left;
            d.corner_radii = (cui_corner_radii){c->renderData.border.cornerRadius.topLeft,
                                                c->renderData.border.cornerRadius.topRight,
                                                c->renderData.border.cornerRadius.bottomLeft,
                                                c->renderData.border.cornerRadius.bottomRight};
            d.border_edges = (cui_border_edges){
                c->renderData.border.width.left, c->renderData.border.width.right,
                c->renderData.border.width.top, c->renderData.border.width.bottom};
            d.custom_corners = d.custom_border_edges = true;
            break;
        case CLAY_RENDER_COMMAND_TYPE_CUSTOM: {
            underlay_background_id = c->id;
            const cui_core_box_node *node = c->renderData.custom.customData;
            cui_color background = cui_core_color(c->renderData.custom.backgroundColor);
            background.a = (uint8_t)(background.a * opacity);
            const cui_background *brush = cui_core_background_for(ui, node);
            cui_draw_command outline;
            bool has_outline = cui_core_box_outline(node, d.bounds, opacity, &outline);
            size_t needed = (node->has_underlay ? 3 : 0) + ((brush || background.a) ? 1 : 0) +
                            has_outline + (node->has_mesh ? 1 : 0) + node->shadow_count;
            if (needed > cui_core_command_limit(ui) - ui->count) {
                cui_core_capacity_at(ui, "box paint commands",
                                     ui->frame_v2 ? "cui_end_frame_v2" : "cui_end_frame", node->id,
                                     ui->count, needed, cui_core_command_limit(ui));
                ui->count = 0;
                goto cui_core_commands_done;
            }
            for (size_t shadow = 0; shadow < node->shadow_count; shadow++) {
                if (node->shadows[shadow].kind != CUI_BOX_SHADOW_DROP)
                    continue;
                cui_draw_command command = {.type = CUI_DRAW_DROP_SHADOW,
                                            .shadow = {.caster = d.bounds,
                                                       .radii = node->shadow_radii,
                                                       .layer = node->shadows[shadow].layer}};
                command.shadow.layer.color.a = (uint8_t)(command.shadow.layer.color.a * opacity);
                if (!cui_drop_shadow_bounds(command.shadow, &command.bounds)) {
                    cui_core_fail_at(ui, CUI_ERROR_LAYOUT,
                                     ui->frame_v2 ? "cui_end_frame_v2" : "cui_end_frame");
                    ui->count = 0;
                    goto cui_core_commands_done;
                }
                cui_core_emit(ui, command);
            }
            if (has_outline && node->outline_offset >= 0)
                cui_core_emit(ui, outline);
            if (brush) {
                cui_core_background_emit(ui, d.bounds, c->renderData.custom.cornerRadius, brush,
                                         opacity);
            } else if (background.a) {
                Clay_CornerRadius radius = c->renderData.custom.cornerRadius;
                cui_core_emit(ui, (cui_draw_command){
                                      .type = CUI_DRAW_RECT,
                                      .bounds = d.bounds,
                                      .color = background,
                                      .custom_corners = true,
                                      .corner_radii = {radius.topLeft, radius.topRight,
                                                       radius.bottomLeft, radius.bottomRight}});
            }
            for (size_t shadow = 0; shadow < node->shadow_count; shadow++) {
                if (node->shadows[shadow].kind != CUI_BOX_SHADOW_INSET)
                    continue;
                cui_draw_command command = {.type = CUI_DRAW_INSET_SHADOW,
                                            .shadow = {.caster = d.bounds,
                                                       .radii = node->shadow_radii,
                                                       .layer = node->shadows[shadow].layer}};
                command.shadow.layer.color.a = (uint8_t)(command.shadow.layer.color.a * opacity);
                if (!cui_inset_shadow_bounds_checked(command.shadow, &command.bounds)) {
                    cui_core_fail_at(ui, CUI_ERROR_LAYOUT,
                                     ui->frame_v2 ? "cui_end_frame_v2" : "cui_end_frame");
                    ui->count = 0;
                    goto cui_core_commands_done;
                }
                cui_core_emit(ui, command);
            }
            if (node->has_mesh) {
                cui_mesh_paint mesh = node->mesh;
                mesh.origin_x += d.bounds.x;
                mesh.origin_y += d.bounds.y;
                mesh.color.r *= opacity;
                mesh.color.g *= opacity;
                mesh.color.b *= opacity;
                mesh.color.a *= opacity;
                cui_rect mesh_bounds;
                if (!cui_core_mesh_bounds(mesh, &mesh_bounds)) {
                    cui_core_capacity_at(ui, "mesh bounds",
                                         ui->frame_v2 ? "cui_end_frame_v2" : "cui_end_frame",
                                         node->id, 0, 0, 0);
                    ui->count = 0;
                    goto cui_core_commands_done;
                }
                cui_core_emit(ui, (cui_draw_command){
                                      .type = CUI_DRAW_MESH, .bounds = mesh_bounds, .mesh = mesh});
            }
            if (node->has_underlay) {
                cui_core_emit(ui,
                              (cui_draw_command){.type = CUI_DRAW_CLIP_PUSH, .bounds = d.bounds});
                cui_underlay_layout layout = node->underlay_layout;
                cui_rect underlay = node->underlay_bounds;
                if (layout.grow_width)
                    underlay.w = fmaxf(0, d.bounds.w + underlay.w);
                if (layout.grow_height)
                    underlay.h = fmaxf(0, d.bounds.h + underlay.h);
                float align_x = layout.horizontal == CUI_ALIGN_END      ? 1
                                : layout.horizontal == CUI_ALIGN_CENTER ? .5f
                                                                        : 0;
                float align_y = layout.vertical == CUI_ALIGN_END      ? 1
                                : layout.vertical == CUI_ALIGN_CENTER ? .5f
                                                                      : 0;
                underlay.x += d.bounds.x + (d.bounds.w - underlay.w) * align_x;
                underlay.y += d.bounds.y + (d.bounds.h - underlay.h) * align_y;
                cui_color underlay_color = node->underlay_color;
                underlay_color.a = (uint8_t)(underlay_color.a * opacity);
                cui_bitmap_paint bitmap = node->bitmap;
                bitmap.opacity *= opacity;
                cui_core_emit(ui, (cui_draw_command){.type = node->bitmap_underlay ? CUI_DRAW_IMAGE
                                                                                   : CUI_DRAW_RECT,
                                                     .bitmap = bitmap,
                                                     .bounds = underlay,
                                                     .color = underlay_color,
                                                     .corner_radii = node->underlay_radii,
                                                     .custom_corners = true});
                cui_core_emit(ui, (cui_draw_command){.type = CUI_DRAW_CLIP_POP});
            }
            if (has_outline && node->outline_offset < 0)
                cui_core_emit(ui, outline);
            if (node->prepaint != SIZE_MAX &&
                !cui_core_prepaint_output(ui, &ui->prepaints[node->prepaint], false))
                goto cui_core_commands_done;
            continue;
        }
        case CLAY_RENDER_COMMAND_TYPE_TEXT: {
            d.type = CUI_DRAW_TEXT;
            d.text = (cui_str){c->renderData.text.stringContents.chars,
                               (size_t)c->renderData.text.stringContents.length};
            const cui_core_text_source *record = c->userData;
            const size_t length = record ? record->source.byte_end - record->source.byte_start : 0;
            const size_t offset =
                record && record->submitted == c->renderData.text.stringContents.baseChars
                    ? (size_t)(d.text.data - record->submitted)
                    : SIZE_MAX;
            if (offset <= length && d.text.length <= length - offset) {
                if (record->alignment_box) {
                    Clay_ElementData box =
                        Clay_GetElementData((Clay_ElementId){.id = record->alignment_box});
                    if (box.found) {
                        float spare = box.boundingBox.width - d.bounds.w;
                        float factor = record->alignment == CUI_TEXT_ALIGN_RIGHT    ? 1
                                       : record->alignment == CUI_TEXT_ALIGN_CENTER ? 0.5f
                                                                                    : 0;
                        d.bounds.x = box.boundingBox.x + spare * factor;
                    }
                }
                d.text_paint = record->paint;
                if (d.text_paint.kind == CUI_TEXT_PAINT_LINEAR) {
                    cui_rect anchor = d.bounds;
                    anchor.y -= record->gradient_line_offset;
                    if (record->paint.anchor == CUI_TEXT_ANCHOR_BLOCK) {
                        Clay_ElementData box =
                            Clay_GetElementData((Clay_ElementId){.id = record->alignment_box});
                        if (box.found)
                            anchor = (cui_rect){box.boundingBox.x, box.boundingBox.y,
                                                box.boundingBox.width, box.boundingBox.height};
                    }
                    d.text_paint = cui_text_paint_resolve_axis(d.text_paint, anchor);
                }
                d.text_source = record->source;
                d.text_colors = record->colors;
                d.text_color_count = record->color_count;
                d.text_source.byte_start += offset;
                d.text_source.byte_end = d.text_source.byte_start + d.text.length;
                /* Explicit sources are validated as one hard paragraph on submission.
                 * Only ordinary text needs to find its paragraph in a larger string. */
                size_t scan = 0, paragraph_start = 0,
                       paragraph_end = record->source.paragraph.length;
                uint32_t cp;
                while (!record->single_paragraph && scan < record->source.paragraph.length) {
                    size_t start = scan;
                    if (!cui_core_text_scalar(record->source.paragraph, &scan, &cp)) {
                        d.text_source = (cui_text_line_source){0};
                        break;
                    }
                    if (cui_text_paragraph_separator(cp)) {
                        if (start < d.text_source.byte_start)
                            paragraph_start = scan;
                        else {
                            paragraph_end = start;
                            break;
                        }
                    }
                }
                if (d.text_source.paragraph.data && d.text_source.byte_end > paragraph_end &&
                    paragraph_end >= d.text_source.byte_start) {
                    /* Clay splits LF but can retain a trailing CR. Trim only separator
                     * suffixes; never discard a later paragraph in the same command. */
                    size_t trailing = paragraph_end;
                    bool suffix = true;
                    while (trailing < d.text_source.byte_end) {
                        uint32_t separator;
                        if (!cui_core_text_scalar(record->source.paragraph, &trailing,
                                                  &separator) ||
                            !cui_text_paragraph_separator(separator)) {
                            suffix = false;
                            break;
                        }
                    }
                    if (suffix) {
                        d.text.length = paragraph_end - d.text_source.byte_start;
                        d.text_source.byte_end = paragraph_end;
                    }
                }
                if (d.text_source.paragraph.data && d.text_source.byte_end <= paragraph_end) {
                    d.text_source.paragraph.data += paragraph_start;
                    d.text_source.paragraph.length = paragraph_end - paragraph_start;
                    d.text_source.byte_start -= paragraph_start;
                    d.text_source.byte_end -= paragraph_start;
                } else
                    d.text_source = (cui_text_line_source){0};
                if (d.text_source.paragraph.data && d.text_color_count) {
                    size_t first = d.text_source.byte_start + paragraph_start;
                    size_t last = d.text_source.byte_end + paragraph_start;
                    size_t intersections = 0;
                    bool unchanged = paragraph_start == 0;
                    for (size_t i = 0; i < record->color_count; ++i) {
                        cui_text_color_span span = record->colors[i];
                        if (span.byte_start < last && span.byte_end > first) {
                            ++intersections;
                            unchanged &= span.byte_start >= first && span.byte_end <= last;
                        } else
                            unchanged = false;
                    }
                    if (!intersections) {
                        d.text_colors = NULL;
                        d.text_color_count = 0;
                    } else if (!unchanged) {
                        size_t padding = (_Alignof(cui_text_color_span) -
                                          ui->string_used % _Alignof(cui_text_color_span)) %
                                         _Alignof(cui_text_color_span);
                        size_t available = ui->config.frame_bytes - ui->string_used;
                        if (padding > available ||
                            intersections > (available - padding) / sizeof(cui_text_color_span)) {
                            cui_core_capacity_at(
                                ui, "resolved text colors",
                                ui->frame_v2 ? "cui_end_frame_v2" : "cui_end_frame", 0,
                                ui->string_used,
                                intersections * sizeof(cui_text_color_span) + padding,
                                ui->config.frame_bytes);
                            ui->count = 0;
                            goto cui_core_commands_done;
                        }
                        cui_text_color_span *copy =
                            (void *)(ui->strings + ui->string_used + padding);
                        size_t written = 0;
                        for (size_t i = 0; i < record->color_count; ++i) {
                            cui_text_color_span span = record->colors[i];
                            size_t start = span.byte_start > first ? span.byte_start : first;
                            size_t end = span.byte_end < last ? span.byte_end : last;
                            if (start < end)
                                copy[written++] = (cui_text_color_span){
                                    start - paragraph_start, end - paragraph_start, span.color};
                        }
                        ui->string_used += padding + written * sizeof(*copy);
                        d.text_colors = copy;
                        d.text_color_count = written;
                    }
                } else if (!d.text_source.paragraph.data) {
                    d.text_colors = NULL;
                    d.text_color_count = 0;
                }
            }
            d.font_size = c->renderData.text.fontSize;
            if (c->renderData.text.fontId && c->renderData.text.fontId <= ui->text_style_count) {
                cui_core_text_style style = ui->text_styles[c->renderData.text.fontId - 1];
                d.font_size = style.size;
                d.text_style = style.style;
                if (style.line_height > 0) {
                    float natural = cui_measure_text_ex(ui, d.text, style.size, style.style).height;
                    d.bounds.y += (style.line_height - natural) * .5f;
                }
            }
            d.color = cui_core_color(c->renderData.text.textColor);
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START:
            d.bounds = cui_core_ancestral_clip(ui, c, d.bounds);
            d.type = CUI_DRAW_CLIP_PUSH;
            break;
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END:
            d.type = CUI_DRAW_CLIP_POP;
            break;
        default:
            continue;
        }
        if (ui->count == cui_core_command_limit(ui)) {
            cui_core_capacity_at(ui, "draw commands",
                                 ui->frame_v2 ? "cui_end_frame_v2" : "cui_end_frame", 0, ui->count,
                                 1, cui_core_command_limit(ui));
            ui->count = 0;
            break;
        }
        if (d.type == CUI_DRAW_IMAGE)
            d.bitmap.opacity *= opacity;
        else if (d.type == CUI_DRAW_RECT || d.type == CUI_DRAW_BORDER || d.type == CUI_DRAW_TEXT)
            d.color.a = (uint8_t)(d.color.a * opacity);
        cui_core_emit(ui, d);
    }
    if (!cui_core_prepaint_defer(ui, INT32_MAX))
        goto cui_core_commands_done;
cui_core_commands_done:
    cui_core_publish_fitted_scroll_y(ui);
    for (size_t i = 0; i < ui->bounds_track_count && !(ui->scroll_layout && ui->error != CUI_OK);
         i++) {
        cui_core_bounds_track track = ui->bounds_tracks[i];
        uint32_t folded = cui_core_folded(track.id);
        cui_rect bounds = {0};
        for (size_t n = 0; n < ui->node_count; n++) {
            if (ui->nodes[n].clay_id == folded) {
                Clay_ElementData data = Clay_GetElementData((Clay_ElementId){.id = folded});
                bounds = (cui_rect){data.boundingBox.x, data.boundingBox.y, data.boundingBox.width,
                                    data.boundingBox.height};
                break;
            }
        }
        cui_rect previous = *track.retained;
        if (previous.x != bounds.x || previous.y != bounds.y || previous.w != bounds.w ||
            previous.h != bounds.h)
            ui->dirty = true;
        *track.retained = bounds;
    }
    /* Behavior may register before its own layout box. Bind to the actual
     * painted node so clipping, layers and hit order do not depend on API order. */
    size_t visible = 0;
    for (size_t i = 0; i < ui->semantic_count; i++) {
        uint32_t folded = cui_core_folded(ui->semantics[i].id);
        Clay_LayoutElementHashMapItem *item = Clay__GetHashMapItem(folded);
        size_t node = ui->semantic_nodes[i];
        if (item != &Clay_LayoutElementHashMapItem_DEFAULT && item->layoutElement) {
            void *data = item->layoutElement->config.userData;
            if (data && data != ui)
                node = (size_t)((cui_core_box_node *)data - ui->nodes);
            else if (data == ui)
                for (size_t n = 0; n < ui->node_count; n++)
                    if (ui->nodes[n].clay_id == folded) {
                        node = n;
                        break;
                    }
        }
        if (node != SIZE_MAX && (ui->nodes[node].inert || ui->nodes[node].layout_only ||
                                 ui->nodes[node].scrollbar_hidden))
            continue;
        if (node != SIZE_MAX && ui->nodes[node].within_semantic_clip) {
            Clay_BoundingBox box = Clay_GetElementData((Clay_ElementId){.id = folded}).boundingBox;
            cui_rect area = {box.x, box.y, box.width, box.height};
            for (size_t n = node; n != SIZE_MAX; n = ui->nodes[n].parent) {
                const cui_core_box_node *current = &ui->nodes[n];
                if (current->clip) {
                    Clay_BoundingBox clip =
                        Clay_GetElementData((Clay_ElementId){.id = current->clay_id}).boundingBox;
                    area = cui_core_rect_intersection(
                        area, (cui_rect){clip.x, clip.y, clip.width, clip.height});
                }
                if (current->semantic_clip_root && !current->semantic_clip_ancestors &&
                    !current->within_semantic_clip)
                    break;
            }
            if (!(area.w > 0 && area.h > 0))
                continue;
        }
        if (ui->numeric)
            ui->numeric->masks[visible] = ui->numeric->masks[i];
        if (ui->semantic_text_values)
            ui->semantic_text_values[visible] = ui->semantic_text_values[i];
        if (ui->semantic_column_spans)
            ui->semantic_column_spans[visible] = ui->semantic_column_spans[i];
        if (ui->semantic_active_options)
            ui->semantic_active_options[visible] = ui->semantic_active_options[i];
        if (ui->semantic_control_flags)
            ui->semantic_control_flags[visible] = ui->semantic_control_flags[i];
        ui->semantics[visible] = ui->semantics[i];
        ui->semantic_scopes[visible] = ui->semantic_scopes[i];
        /* Distinct semantic IDs can resolve to this same painted node.
           The first matching semantic owns the node for ancestry. */
        if (node != SIZE_MAX && ui->nodes[node].clay_id == folded &&
            !ui->nodes[node].semantic_index_plus_one)
            ui->nodes[node].semantic_index_plus_one = (uint32_t)(visible + 1);
        ui->semantic_nodes[visible++] = node;
    }
    ui->semantic_count = visible;
    cui_core_finalize_scroll_reveal(ui);
    /* Withdraw targeted actions whose widget disappeared or lost eligibility in
     * this frame. They never survive into a later frame or reused widget ID. */
    for (size_t e = ui->event_count; e-- > 0;) {
        if (ui->events[e].type != CUI_EVENT_ACCESSIBILITY_ACTION)
            continue;
        cui_accessibility_action action = ui->events[e].accessibility_action;
        if (action == CUI_ACCESSIBILITY_SCROLL_INTO_VIEW)
            continue;
        cui_id target = ui->events[e].accessibility_target;
        cui_id owner = action == CUI_ACCESSIBILITY_FOCUS && ui->event_targets[e]
                           ? cui_core_previous_accessibility_focus(ui, target)
                           : 0;
        size_t scope = action == CUI_ACCESSIBILITY_FOCUS ? ui->top_focus_trap : ui->top_modal;
        bool allowed = false;
        for (size_t n = 0; n < ui->semantic_count; n++)
            if (ui->semantics[n].id == target &&
                cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[n], scope))
                for (size_t p = 0; p < ui->previous_count; p++)
                    if (ui->previous[p].id == ui->semantics[n].id &&
                        ui->previous[p].role == ui->semantics[n].role)
                        allowed = action == CUI_ACCESSIBILITY_FOCUS
                                      ? owner && owner == cui_core_accessibility_focus_owner(
                                                              ui, &ui->semantics[n], false)
                                  : action == CUI_ACCESSIBILITY_ACTIVATE
                                      ? cui_core_accessibility_activate(&ui->semantics[n])
                                      : cui_core_numeric_current(ui, target, action);
        if (!allowed) {
            if (owner && ui->focus == owner &&
                (owner == target || !cui_core_accessibility_ordered_root(ui, owner, false)))
                cui_core_set_focus(ui, ui->event_previous_focus[e]);
            size_t slot = ui->event_activation_slots[e];
            if (slot < ui->activation_count)
                ui->activations[slot] = 0;
            ui->event_consumed[e] = true;
            ui->event_targets[e] = 0;
            ui->event_activations[e] = 0;
        }
    }
    bool retained = false, captured = false, space = false, viewport_captured = false;
    cui_id requested_focus = 0, fallback_focus = 0;
    for (size_t i = 0; i < ui->semantic_count; i++) {
        cui_semantic *s = &ui->semantics[i];
        Clay_ElementData d = Clay_GetElementData((Clay_ElementId){.id = cui_core_folded(s->id)});
        s->bounds =
            (cui_rect){d.boundingBox.x, d.boundingBox.y, d.boundingBox.width, d.boundingBox.height};
        ui->previous_parents[i] = SIZE_MAX;
        size_t ancestor = ui->semantic_nodes[i];
        if (ancestor != SIZE_MAX)
            ancestor = ui->nodes[ancestor].parent;
        for (; ancestor != SIZE_MAX; ancestor = ui->nodes[ancestor].parent) {
            uint32_t index = ui->nodes[ancestor].semantic_index_plus_one;
            if (index) {
                ui->previous_parents[i] = index - 1;
                break;
            }
        }
        cui_rect clipped = s->bounds;
        for (size_t n = ui->semantic_nodes[i]; n != SIZE_MAX; n = ui->nodes[n].parent) {
            if (ui->nodes[n].clip) {
                Clay_ElementData cd =
                    Clay_GetElementData((Clay_ElementId){.id = ui->nodes[n].clay_id});
                float left = fmaxf(clipped.x, cd.boundingBox.x),
                      top = fmaxf(clipped.y, cd.boundingBox.y);
                float right = fminf(clipped.x + clipped.w, cd.boundingBox.x + cd.boundingBox.width),
                      bottom =
                          fminf(clipped.y + clipped.h, cd.boundingBox.y + cd.boundingBox.height);
                clipped = (cui_rect){left, top, fmaxf(0, right - left), fmaxf(0, bottom - top)};
            }
        }
        ui->previous_hits[i] = clipped;
        ui->previous_layers[i] =
            ui->semantic_nodes[i] == SIZE_MAX ? 0 : ui->nodes[ui->semantic_nodes[i]].layer;
        size_t node = ui->semantic_nodes[i];
        ui->previous_order[i] =
            node == SIZE_MAX ? 0
                             : ((uint64_t)ui->nodes[node].paint_root << 32) | (uint64_t)(node + 1);
        if (cui_core_focusable(s)) {
            if ((s->id == ui->submitted_focus_request || s->id == ui->subtree_focus_fallback) &&
                clipped.w > 0 && clipped.h > 0 && clipped.x < ui->config.width &&
                clipped.x + clipped.w > 0 && clipped.y < ui->config.height &&
                clipped.y + clipped.h > 0 &&
                cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i],
                                        ui->top_focus_trap)) {
                if (s->id == ui->submitted_focus_request)
                    requested_focus = s->id;
                else
                    fallback_focus = s->id;
            }
            retained |= s->id == ui->focus;
            if (cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i],
                                        ui->top_focus_trap)) {
                space |= s->id == ui->space_capture;
            }
        }
        if (s->id == ui->capture && !s->disabled &&
            cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i], ui->top_modal)) {
            /* A delegated segment can complete a touch tap in a later frame. */
            captured = cui_core_focusable(s) || s->details.pointer_activatable ||
                       (ui->capture_start_valid && ui->capture_start.type == CUI_POINTER_TOUCH &&
                        s->details.focus_target == ui->focus && cui_core_delegated_spinbutton(s) &&
                        cui_core_accessibility_ordered_root(ui, s->details.focus_target, false));
        }
        if (ui->virtual_capture.renewed && s->id == ui->virtual_capture.viewport && !s->disabled &&
            node != SIZE_MAX && clipped.w > 0 && clipped.h > 0 &&
            cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i], ui->top_modal))
            viewport_captured = true;
        s->focused = s->id == ui->focus && !s->disabled;
    }
    if (!requested_focus && !retained && ui->focus == ui->subtree_focus_source)
        requested_focus = fallback_focus;
    if (requested_focus && ui->error == CUI_OK) {
        if (ui->focus != requested_focus || !ui->focus_visible)
            ui->dirty = true;
        cui_core_set_focus(ui, requested_focus);
        ui->focus_visible = true;
    } else if (!retained)
        cui_core_set_focus(ui, 0);
    if (ui->top_focus_trap != SIZE_MAX) {
        bool allowed = false;
        for (size_t i = 0; i < ui->semantic_count; i++)
            if (ui->semantics[i].id == ui->focus && cui_core_focusable(&ui->semantics[i]) &&
                cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i],
                                        ui->top_focus_trap))
                allowed = true;
        if (!allowed) {
            cui_core_set_focus(ui, 0);
            for (size_t i = 0; i < ui->semantic_count; i++)
                if (cui_core_focusable(&ui->semantics[i]) &&
                    cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i],
                                            ui->top_focus_trap)) {
                    cui_core_set_focus(ui, ui->semantics[i].id);
                    ui->focus_visible = true;
                    ui->dirty = true;
                    break;
                }
        }
    }
    for (size_t i = 0; i < ui->semantic_count; i++)
        ui->semantics[i].focused = ui->semantics[i].id == ui->focus && !ui->semantics[i].disabled;
    if (ui->release_pending) {
        bool allowed = false;
        for (size_t i = 0; i < ui->semantic_count; i++)
            if (ui->semantics[i].id == ui->release_pending_target)
                allowed = cui_core_release_current_allowed(ui, i);
        if (!allowed)
            ui->release_pending = false;
    }
    if (!viewport_captured)
        ui->virtual_capture.viewport = 0;
    if (!captured && !viewport_captured)
        cui_core_clear_capture(ui);
    if (!space)
        ui->space_capture = 0;
    memcpy(ui->previous_focus_scopes, ui->focus_scopes,
           ui->focus_scope_count * sizeof(*ui->focus_scopes));
    ui->previous_focus_scope_count = ui->focus_scope_count;
    ui->previous_top_modal = ui->top_modal;
    ui->previous_top_focus_trap = ui->top_focus_trap;
    ui->semantic_modal = cui_core_resolve_semantic_modal(ui);
    memcpy(ui->previous_semantic_scopes, ui->semantic_scopes,
           ui->semantic_count * sizeof(*ui->semantic_scopes));
    for (size_t n = 0; n < ui->semantic_count; n++) {
        ui->scroll_gestures[n] = (cui_scroll_gesture){0};
        if (ui->semantics[n].details.scroll_gesture_lock && !ui->semantics[n].disabled)
            for (size_t p = 0; p < ui->previous_count; p++)
                if (ui->previous[p].id == ui->semantics[n].id) {
                    ui->scroll_gestures[n] = ui->previous_scroll_gestures[p];
                    break;
                }
    }
    memcpy(ui->previous_scroll_gestures, ui->scroll_gestures,
           ui->semantic_count * sizeof(*ui->scroll_gestures));
    memcpy(ui->previous, ui->semantics, ui->semantic_count * sizeof(*ui->previous));
    if (ui->numeric) {
        if (ui->error == CUI_OK && !ui->numeric_frame_invalid)
            memcpy(ui->numeric->masks + ui->config.max_elements, ui->numeric->masks,
                   ui->semantic_count * sizeof(uint32_t));
        else {
            memset(ui->numeric->masks, 0, 2 * ui->config.max_elements * sizeof(uint32_t));
            memset(ui->numeric->frame, 0, sizeof(ui->numeric->frame));
            ui->numeric->frame_origin_count = 0;
        }
    }
    ui->numeric_snapshot_ready = ui->error == CUI_OK && !ui->numeric_frame_invalid;
    ui->previous_count = ui->semantic_count;
    ui->previous_ordered_count = ui->ordered_count;
    memcpy(ui->previous_ordered_roots, ui->ordered_roots,
           ui->ordered_count * sizeof(*ui->ordered_roots));
    ui->retired_ordered_count = 0;
    ui->hover.ready = false;
    if (ui->composition_owner != ui->focus)
        ui->composition_owner = 0;
    cui_core_finalize_text_input(ui);
    if (cui_core_edit_caret_current(ui) && !ui->edit_caret.reduced &&
        !ui->edit_caret.activity.composing) {
        double elapsed = ui->frame_time - ui->edit_caret.started;
        cui_core_schedule_redraw(ui, .5 - fmod(elapsed, .5));
    }
    if (ui->ordered_frame && ui->ordered_data)
        memset(ui->ordered_data, 0, ui->ordered_bytes);
    ui->ordered_frame = false;
    ui->semantic_snapshot_ready = ui->error == CUI_OK;
    if (!ui->semantic_snapshot_ready && ui->scroll_reveal)
        ui->scroll_reveal->count = 0;
    ui->scroll_x_ready_frame =
        ui->scroll_x && ui->error == CUI_OK && !ui->v2_failed ? ui->frame_sequence : 0;
    ui->in_frame = false;
    ui->resolving_layout = false;
    if (ui->scroll_layout && ui->error != CUI_OK)
        ui->count = 0;
    return ui->frame_v2
               ? (cui_draw_list){0}
               : (cui_draw_list){ui->commands, ui->count, ui->config.width, ui->config.height};
}
cui_draw_list cui_end_frame(cui_context *ui) {
    if (!cui_core_lifecycle_unborrowed(ui) || !cui_core_active(ui))
        return (cui_draw_list){0};
    if (ui->frame_v2) {
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        return (cui_draw_list){0};
    }
    return cui_core_end_frame(ui);
}
bool cui_end_frame_v2(cui_context *ui, cui_draw_list_v2 *out) {
    if (!cui_core_mutation(ui) || !ui || !cui_core_lifecycle_unborrowed(ui))
        return false;
    if (!out) {
        cui_core_fail(ui, CUI_ERROR_INVALID_ACTION);
        return false;
    }
    *out = (cui_draw_list_v2){.header_size = sizeof(*out),
                              .abi_version = CUI_DRAW_ABI_V2,
                              .command_stride = sizeof(cui_draw_command_v2),
                              .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1};
    if (!ui->in_frame || !ui->frame_v2) {
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        out->error = CUI_ERROR_LIFECYCLE;
        return false;
    }
    (void)cui_core_end_frame(ui);
    out->width = ui->config.width;
    out->height = ui->config.height;
    out->required_features = ui->v2->features;
    out->error = ui->error;
    if (out->error != CUI_OK || ui->v2_failed || ui->ambiguous_box_ids) {
        if (out->error == CUI_OK)
            out->error = CUI_ERROR_LAYOUT;
        return false;
    }
    out->commands = ui->v2->commands;
    out->count = ui->count;
    return true;
}
const cui_semantic *cui_semantics(cui_context *ui, size_t *count) {
    if (count)
        *count = ui ? ui->semantic_count : 0;
    return ui ? ui->semantics : NULL;
}
cui_str cui_semantic_text_value_v1(const cui_context *ui, size_t i) {
    if (!ui || !ui->semantic_snapshot_ready || ui->in_frame || ui->error != CUI_OK ||
        i >= ui->semantic_count || !ui->semantic_text_values || ui->semantics[i].details.secret ||
        ui->semantics[i].details.password)
        return (cui_str){0};
    return ui->semantic_text_values[i];
}
static bool cui_core_valid_column_span(const cui_semantic *cell, unsigned span) {
    unsigned start = cell->details.column_index;
    return (cell->role == CUI_ROLE_CELL || cell->role == CUI_ROLE_GRIDCELL ||
            cell->role == CUI_ROLE_COLUMNHEADER || cell->role == CUI_ROLE_ROWHEADER) &&
           (span == 1 || (span > 1 && start && start <= INT_MAX && span - 1 <= INT_MAX - start));
}
unsigned cui_semantic_column_span_v1(const cui_context *ui, size_t i) {
    if (!ui || !ui->semantic_snapshot_ready || ui->in_frame || ui->error != CUI_OK ||
        i >= ui->semantic_count || !ui->semantic_column_spans)
        return 0;
    unsigned span = ui->semantic_column_spans[i];
    return cui_core_valid_column_span(&ui->semantics[i], span) ? span : 0;
}
static size_t cui_core_semantic_index(const cui_context *ui, cui_id id) {
    for (size_t i = 0; id && i < ui->semantic_count; ++i)
        if (ui->semantics[i].id == id)
            return i;
    return SIZE_MAX;
}
static bool cui_core_popup_role(const cui_semantic *node, cui_semantic_popup popup) {
    const cui_role role = node->role;
    const bool public_textbox = role == CUI_ROLE_TEXTBOX && !node->details.secret &&
                                !node->details.password && !node->details.multiline;
    return popup == CUI_SEMANTIC_POPUP_NONE ||
           ((popup == CUI_SEMANTIC_POPUP_MENU || popup == CUI_SEMANTIC_POPUP_DIALOG) &&
            (role == CUI_ROLE_BUTTON || role == CUI_ROLE_LINK || role == CUI_ROLE_MENUITEM)) ||
           (popup == CUI_SEMANTIC_POPUP_LISTBOX && (role == CUI_ROLE_BUTTON || public_textbox));
}
enum {
    CUI_CORE_SEMANTIC_POPUP_MASK = 0x03,
    CUI_CORE_SEMANTIC_TOGGLE_BUTTON = 0x40,
    CUI_CORE_SEMANTIC_EXPANDABLE = 0x80
};
_Static_assert((int)CUI_SEMANTIC_POPUP_DIALOG <= CUI_CORE_SEMANTIC_POPUP_MASK,
               "semantic popup values must fit the control flags");

static bool cui_core_semantic_control_ready(const cui_context *ui, size_t i) {
    return ui && ui->semantic_snapshot_ready && !ui->in_frame && ui->error == CUI_OK &&
           i < ui->semantic_count && ui->semantic_control_flags;
}

cui_semantic_popup cui_semantic_popup_v1(const cui_context *ui, size_t i) {
    if (!cui_core_semantic_control_ready(ui, i))
        return CUI_SEMANTIC_POPUP_NONE;
    const cui_semantic *trigger = &ui->semantics[i];
    const cui_semantic_popup popup = ui->semantic_control_flags[i] & CUI_CORE_SEMANTIC_POPUP_MASK;
    const cui_id controls = trigger->details.controls;
    const bool optional_relation = popup == CUI_SEMANTIC_POPUP_DIALOG && !trigger->details.expanded;
    return controls != trigger->id && (controls || optional_relation) &&
                   cui_core_popup_role(trigger, popup)
               ? popup
               : CUI_SEMANTIC_POPUP_NONE;
}
static bool cui_core_expandable_role(cui_role role) {
    return role == CUI_ROLE_BUTTON || role == CUI_ROLE_LINK || role == CUI_ROLE_MENUITEM ||
           role == CUI_ROLE_TREEITEM;
}

bool cui_semantic_expandable_v1(const cui_context *ui, size_t i) {
    if (!cui_core_semantic_control_ready(ui, i))
        return false;
    return ((ui->semantic_control_flags[i] & CUI_CORE_SEMANTIC_EXPANDABLE) &&
            cui_core_expandable_role(ui->semantics[i].role)) ||
           cui_semantic_popup_v1(ui, i) != CUI_SEMANTIC_POPUP_NONE;
}
bool cui_semantic_toggle_button_v1(const cui_context *ui, size_t i) {
    return cui_core_semantic_control_ready(ui, i) && ui->semantics[i].role == CUI_ROLE_BUTTON &&
           (ui->semantic_control_flags[i] & CUI_CORE_SEMANTIC_TOGGLE_BUTTON);
}
static cui_id cui_core_semantic_parent_id(const cui_context *ui, size_t index) {
    if (ui->semantics[index].details.parent)
        return ui->semantics[index].details.parent;
    const size_t parent = ui->previous_parents[index];
    return parent < ui->semantic_count ? ui->semantics[parent].id : 0;
}
static bool cui_core_active_option_owner(const cui_semantic *node) {
    return (node->role == CUI_ROLE_TEXTBOX || node->role == CUI_ROLE_GROUP) &&
           cui_core_focusable(node);
}
static bool cui_core_active_option_visible(const cui_context *ui, size_t index) {
    if (index >= ui->semantic_count || ui->semantics[index].disabled ||
        !cui_core_previous_keyboard_allowed(ui, index))
        return false;
    const cui_rect r = ui->previous_hits[index];
    return r.w > 0 && r.h > 0 && r.x < ui->config.width && r.y < ui->config.height &&
           r.x + r.w > 0 && r.y + r.h > 0;
}
cui_id cui_semantic_active_option_v1(const cui_context *ui, size_t i) {
    if (!ui || !ui->semantic_snapshot_ready || ui->in_frame || ui->error != CUI_OK ||
        !ui->semantic_active_options || i >= ui->semantic_count || !ui->semantic_active_options[i])
        return 0;
    const cui_semantic *owner = &ui->semantics[i];
    if (!owner->focused || !cui_core_active_option_owner(owner) ||
        !cui_core_active_option_visible(ui, i))
        return 0;
    const cui_id list_id = owner->details.controls, option_id = ui->semantic_active_options[i];
    const size_t list = cui_core_semantic_index(ui, list_id);
    const size_t option = cui_core_semantic_index(ui, option_id);
    if (!cui_core_active_option_visible(ui, list) || ui->semantics[list].role != CUI_ROLE_LISTBOX ||
        !cui_core_active_option_visible(ui, option) ||
        ui->semantics[option].role != CUI_ROLE_OPTION ||
        cui_core_semantic_parent_id(ui, option) != list_id)
        return 0;
    if (owner->role == CUI_ROLE_TEXTBOX)
        return option_id;
    size_t ancestor = list;
    for (size_t depth = 0; ancestor < ui->semantic_count && depth < ui->semantic_count; ++depth) {
        const cui_id parent = cui_core_semantic_parent_id(ui, ancestor);
        if (parent == owner->id)
            return option_id;
        ancestor = cui_core_semantic_index(ui, parent);
    }
    return 0;
}
cui_id cui_semantic_parent(cui_context *ui, cui_id id) {
    if (!ui || !id || ui->in_frame)
        return 0;
    const size_t index = cui_core_semantic_index(ui, id);
    return index < ui->semantic_count ? cui_core_semantic_parent_id(ui, index) : 0;
}
cui_semantic_modal_state cui_semantic_modal_state_v1(const cui_context *ui, size_t index) {
    if (!ui || !ui->semantic_snapshot_ready || ui->in_frame || ui->error != CUI_OK ||
        index >= ui->semantic_count)
        return CUI_SEMANTIC_MODAL_UNAVAILABLE;
    const size_t modal = ui->semantic_modal;
    if (modal == SIZE_MAX)
        return CUI_SEMANTIC_MODAL_VISIBLE;
    if (!cui_core_scope_contains(ui->previous_focus_scopes, ui->previous_semantic_scopes[index],
                                 modal))
        return CUI_SEMANTIC_MODAL_BLOCKED;
    return ui->previous_focus_scopes[modal].id == ui->semantics[index].id
               ? CUI_SEMANTIC_MODAL_ROOT
               : CUI_SEMANTIC_MODAL_VISIBLE;
}
cui_id cui_focused(cui_context *ui) {
    return ui && !cui_core_inert(ui) ? ui->focus : 0;
}
void cui_core_retarget_space_capture(cui_context *ui, cui_id target, cui_id replacement) {
    if (cui_core_mutation(ui) && target && ui->in_frame && !cui_core_inert(ui) &&
        ui->space_capture == target)
        ui->space_capture = replacement;
}
static size_t cui_core_previous_new_focus(const cui_context *ui, bool allow_focused) {
    if (!ui || !ui->in_frame || !ui->focus || !ui->focus_visible || cui_core_inert(ui) ||
        cui_core_layout_only(ui))
        return SIZE_MAX;
    for (size_t i = 0; i < ui->previous_count; i++) {
        const cui_semantic *target = &ui->previous[i];
        if (target->id != ui->focus)
            continue;
        if ((!target->focused || allow_focused) && cui_core_focusable(target) &&
            cui_core_previous_keyboard_allowed(ui, i))
            return i;
        break;
    }
    return SIZE_MAX;
}
bool cui_core_new_focus_bounds(const cui_context *ui, cui_id viewport, cui_rect *out) {
    if (!viewport || !out)
        return false;
    size_t i = cui_core_previous_new_focus(ui, false);
    if (i == SIZE_MAX)
        return false;
    for (size_t p = ui->previous_parents[i]; p < ui->previous_count; p = ui->previous_parents[p])
        if (ui->previous[p].id == viewport) {
            *out = ui->previous[i].bounds;
            return true;
        }
    return false;
}
bool cui_core_reveal_body_focus(cui_context *ui, cui_id viewport, cui_rect content, float height,
                                float maximum, float *offset) {
    if (!cui_frame_input_snapshot_ready(ui) || ui->body_focus_revealed || !ui->depth ||
        ui->overflow_depth || !ui->opened[ui->depth - 1] || !(height > 0) || !(maximum > 0))
        return false;
    const cui_core_box_node *box = &ui->nodes[ui->node_stack[ui->depth - 1]];
    if (box->id != viewport || !box->clip ||
        !cui_core_scope_contains(ui->focus_scopes, box->focus_scope, ui->top_focus_trap))
        return false;
    /* Focus entered late in submission or during final scope reconciliation
     * is already published as focused by the next frame, but is still new here. */
    size_t i = cui_core_previous_new_focus(ui, true);
    if (i == SIZE_MAX)
        return false;
    const cui_semantic *focus = &ui->previous[i];
    if ((focus->role == CUI_ROLE_SCROLLBAR && focus->details.controls == viewport) ||
        !(focus->bounds.h > 0))
        return false;

    float top = focus->bounds.y, bottom = top + focus->bounds.h;
    size_t p = ui->previous_parents[i];
    for (; p < ui->previous_count && ui->previous[p].id != viewport; p = ui->previous_parents[p]) {
        const cui_semantic *ancestor = &ui->previous[p];
        if (!ancestor->details.scrollable || !(ancestor->bounds.h > 0))
            continue;
        float start = ancestor->bounds.y, end = start + ancestor->bounds.h;
        if (bottom <= start || top >= end) {
            top = start;
            bottom = end;
        } else {
            top = fmaxf(top, start);
            bottom = fminf(bottom, end);
        }
    }
    if (p >= ui->previous_count)
        return false;
    top -= content.y;
    bottom -= content.y;
    float next = fminf(maximum, fmaxf(0, fminf(top, fmaxf(*offset, bottom - height))));
    cui_core_select_context(ui);
    Clay_LayoutElement *element = Clay__GetOpenLayoutElement();
    if (element->id != box->clay_id || !isfinite(next))
        return false;
    ui->body_focus_revealed = true;
    if (next == *offset)
        return false;
    element->config.clip.childOffset.y = -next;
    *offset = next;
    return true;
}
bool cui_core_keyboard_trapped(const cui_context *ui) {
    return ui && !ui->in_frame && ui->error == CUI_OK && ui->semantic_snapshot_ready &&
           ui->previous_top_focus_trap != SIZE_MAX;
}
bool cui_core_previous_trap_within(const cui_context *ui, cui_id scope) {
    if (!ui || !scope || ui->previous_top_focus_trap == ui->previous_top_modal)
        return false;
    for (size_t owner = ui->previous_top_focus_trap; owner != SIZE_MAX;
         owner = ui->previous_focus_scopes[owner].parent)
        if (ui->previous_focus_scopes[owner].id == scope)
            return ui->previous_focus_scopes[owner].trap_focus;
    return false;
}
static bool cui_core_explicit_focus_allowed(const cui_context *ui, cui_id id, cui_id leaving) {
    if (ui->in_frame && ui->top_focus_trap != SIZE_MAX) {
        if (ui->top_focus_trap == ui->top_modal)
            return true;
        for (size_t i = 0; i < ui->semantic_count; i++)
            if (ui->semantics[i].id == id)
                return cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i],
                                               ui->top_focus_trap);
        size_t active = ui->focus_depth ? ui->focus_stack[ui->focus_depth - 1] : SIZE_MAX;
        return cui_core_scope_contains(ui->focus_scopes, active, ui->top_focus_trap);
    }
    if (ui->previous_top_focus_trap == ui->previous_top_modal ||
        cui_core_previous_trap_within(ui, leaving))
        return true;
    if (ui->in_frame) {
        cui_id old_trap = ui->previous_focus_scopes[ui->previous_top_focus_trap].id;
        for (size_t i = 0; i < ui->focus_scope_count; i++)
            if (ui->focus_scopes[i].id == old_trap && !ui->focus_scopes[i].active)
                return true;
    }
    return cui_core_previous_pointer_may_focus(ui, id);
}
void cui_focus(cui_context *ui, cui_id id) {
    if (!cui_core_mutation(ui))
        return;
    if (ui && !cui_core_inert(ui) && cui_core_explicit_focus_allowed(ui, id, 0)) {
        if (id) {
            const cui_semantic *items = ui->in_frame ? ui->semantics : ui->previous;
            size_t count = ui->in_frame ? ui->semantic_count : ui->previous_count;
            bool found = false;
            for (size_t i = 0; i < count; ++i)
                if (items[i].id == id) {
                    if (items[i].details.no_focus)
                        return;
                    found = true;
                    break;
                }
            if (ui->in_frame && !found)
                for (size_t i = 0; i < ui->previous_count; ++i)
                    if (ui->previous[i].id == id && ui->previous[i].details.no_focus)
                        return;
        }
        if (ui->focus != id) {
            ui->composition_owner = 0;
            if (!ui->in_frame) {
                if (ui->text_input_state.generation == UINT64_MAX)
                    ui->text_input_exhausted = true;
                else
                    ui->text_input_state.generation++;
                ui->text_input_state.owner = 0;
            }
        }
        cui_core_set_focus(ui, id);
        ui->focus_visible = true;
        ui->dirty = true;
    }
}
void cui_core_request_submitted_focus(cui_context *ui, cui_id target) {
    if (cui_frame_sequence(ui) && cui_core_mutation(ui))
        ui->submitted_focus_request = target;
}
void cui_core_request_subtree_focus_fallback(cui_context *ui, cui_id subtree, cui_id trigger) {
    if (!subtree || !trigger || !cui_frame_input_snapshot_ready(ui) ||
        !cui_frame_paint_enabled(ui) || !ui->focus || ui->focus == trigger || cui_core_inert(ui) ||
        !cui_core_mutation(ui))
        return;
    /* Several panels can be collapsed on one frame. Look up the focused
     * semantic once for each distinct focus value. */
    if (ui->previous_focus_lookup != ui->focus) {
        ui->previous_focus_lookup = ui->focus;
        size_t i = 0;
        while (i < ui->previous_count && ui->previous[i].id != ui->focus)
            ++i;
        ui->previous_focus_lookup_index = i;
    }
    if (ui->previous_focus_lookup_index == ui->previous_count)
        return;
    for (size_t i = ui->previous_parents[ui->previous_focus_lookup_index]; i < ui->previous_count;
         i = ui->previous_parents[i]) {
        if (ui->previous[i].id == subtree) {
            ui->subtree_focus_source = ui->focus;
            ui->subtree_focus_fallback = trigger;
            break;
        }
    }
}
const cui_event *cui_frame_events(cui_context *ui, size_t *count) {
    if (count)
        *count = ui ? ui->event_count : 0;
    return ui ? ui->events : NULL;
}
cui_error cui_last_error(cui_context *ui) {
    return ui ? ui->error : CUI_ERROR_LIFECYCLE;
}
void cui_clear_error(cui_context *ui) {
    if (!cui_core_mutation(ui))
        return;
    if (ui) {
        ui->error = CUI_OK;
        ui->first_diagnostic = (cui_diagnostic){0};
        ui->latest_diagnostic = (cui_diagnostic){0};
    }
}
void cui_core_schedule_redraw(cui_context *ui, double delay) {
    if (ui && ui->in_frame && isfinite(delay) && delay > 0 &&
        (ui->redraw_delay == 0 || delay < ui->redraw_delay))
        ui->redraw_delay = delay;
}
cui_redraw_schedule cui_get_redraw_schedule(const cui_context *ui) {
    return ui ? (cui_redraw_schedule){ui->dirty, ui->redraw_delay} : (cui_redraw_schedule){0};
}
bool cui_needs_redraw(cui_context *ui) {
    cui_redraw_schedule schedule = cui_get_redraw_schedule(ui);
    return schedule.immediate || schedule.delay_seconds > 0;
}
void cui_invalidate(cui_context *ui) {
    if (!cui_core_mutation(ui))
        return;
    if (ui)
        ui->dirty = true;
}

void *cui_resource_find(cui_context *ui, cui_id owner, cui_id namespace_id) {
    if (!ui || !ui->in_frame || !owner || !namespace_id || ui->reporting_diagnostic)
        return NULL;
    for (size_t i = 0; i < ui->config.max_resources; i++) {
        cui_core_resource *resource = &ui->resources[i];
        if (resource->payload && resource->owner == owner &&
            resource->namespace_id == namespace_id) {
            resource->touched = true;
            return resource->payload;
        }
    }
    return NULL;
}
void *cui_resource_get(cui_context *ui, cui_id owner, cui_id namespace_id, size_t bytes,
                       cui_resource_fn collect, cui_resource_fn destroy) {
    if (!cui_core_mutation(ui))
        return NULL;
    if (!ui || !ui->in_frame || !owner || !namespace_id || !bytes) {
        if (ui)
            cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        return NULL;
    }
    size_t free_slot = SIZE_MAX;
    for (size_t i = 0; i < ui->config.max_resources; ++i) {
        cui_core_resource *r = &ui->resources[i];
        if (!r->payload) {
            if (free_slot == SIZE_MAX)
                free_slot = i;
        } else if (r->owner == owner && r->namespace_id == namespace_id) {
            if (r->bytes != bytes || r->collect != collect || r->destroy != destroy) {
                cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
                return NULL;
            }
            r->touched = true;
            return r->payload;
        }
    }
    if (free_slot == SIZE_MAX || bytes > ui->config.resource_bytes - ui->resource_bytes) {
        cui_core_capacity(ui, free_slot == SIZE_MAX ? "resource slots" : "resource bytes", owner,
                          free_slot == SIZE_MAX ? ui->config.max_resources : ui->resource_bytes,
                          free_slot == SIZE_MAX ? 1 : bytes,
                          free_slot == SIZE_MAX ? ui->config.max_resources
                                                : ui->config.resource_bytes);
        return NULL;
    }
    void *payload = calloc(1, bytes);
    if (!payload) {
        cui_core_capacity(ui, "resource allocation", owner, ui->resource_bytes, bytes, 0);
        return NULL;
    }
    ui->resources[free_slot] =
        (cui_core_resource){owner, namespace_id, payload, bytes, collect, destroy, true};
    ui->resource_bytes += bytes;
    return payload;
}
float cui_frame_delta(cui_context *ui) {
    return ui ? ui->dt : 0;
}
double cui_frame_time(cui_context *ui) {
    return ui ? ui->frame_time : 0;
}
bool cui_reduced_motion(cui_context *ui) {
    return ui && ui->reduced_motion;
}
void cui_set_reduced_motion(cui_context *ui, bool reduced) {
    if (!cui_core_mutation(ui))
        return;
    if (ui && ui->reduced_motion != reduced) {
        ui->reduced_motion = reduced;
        cui_invalidate(ui);
    }
}

void cui_update_semantic(cui_context *ui, cui_id id, bool checked, float value) {
    if (!cui_core_mutation(ui))
        return;
    if (!cui_core_active(ui))
        return;
    for (size_t i = 0; i < ui->semantic_count; i++)
        if (ui->semantics[i].id == id) {
            ui->semantics[i].checked = checked;
            ui->semantics[i].value = value;
            return;
        }
}
cui_id cui_event_target(cui_context *ui, size_t index) {
    return ui && !cui_core_inert(ui) && index < ui->event_count ? ui->event_targets[index] : 0;
}

unsigned cui_event_gesture_contacts(const cui_context *ui, size_t index) {
    return ui && !cui_core_inert(ui) && index < ui->event_count ? ui->event_gesture_contacts[index]
                                                                : 0;
}

bool cui_core_begin_scroll_reduction(cui_context *ui, size_t index, cui_id target) {
    if (!cui_core_mutation(ui) || !ui || !ui->in_frame || !target ||
        cui_event_target(ui, index) != target || ui->events[index].type != CUI_EVENT_SCROLL ||
        ui->event_consumed[index] || ui->event_scroll_attempted[index])
        return false;
    ui->event_scroll_attempted[index] = true;
    return true;
}

bool cui_defer_scroll_event(cui_context *ui, size_t index, cui_id from) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || cui_core_inert(ui) || !from || index >= ui->event_count ||
        ui->event_consumed[index] || ui->events[index].type != CUI_EVENT_SCROLL ||
        ui->event_targets[index] != from)
        return false;
    for (size_t i = 0; i < ui->previous_count; ++i)
        if (ui->previous[i].id == from && cui_core_previous_allowed(ui, i)) {
            cui_id target =
                cui_core_scroll_hit(ui, ui->events[index], i, false, ui->event_touch_owners[index]);
            if (!target)
                return false;
            ui->event_targets[index] = target;
            ui->event_scroll_attempted[index] = false;
            return true;
        }
    return false;
}

cui_id cui_event_activation(cui_context *ui, size_t index) {
    return ui && !cui_core_inert(ui) && index < ui->event_count ? ui->event_activations[index] : 0;
}
uint64_t cui_frame_sequence(const cui_context *ui) {
    return cui_frame_is_submitting(ui) && !cui_core_inert(ui) && !cui_core_layout_only(ui)
               ? ui->frame_sequence
               : 0;
}
bool cui_frame_is_submitting(const cui_context *ui) {
    return ui && ui->in_frame && !ui->prepainting && !ui->resolving_layout &&
           !ui->measuring_depth && !cui_core_paint_context;
}
bool cui_frame_paint_enabled(const cui_context *ui) {
    return cui_frame_is_submitting(ui) && !cui_core_layout_only(ui);
}
cui_id cui_event_accepted_activation(const cui_context *ui, size_t index) {
    if (!cui_frame_sequence(ui) || index >= ui->event_count || ui->error != CUI_OK)
        return 0;
    cui_id id = ui->event_accepted_activations[index];
    size_t slot = ui->event_activation_slots[index];
    if (slot < ui->activation_count && ui->release_slot_generation[slot] &&
        ui->release_slot_generation[slot] != ui->focus_generation)
        return 0;
    for (size_t n = 0; id && n < ui->semantic_count; n++) {
        const cui_semantic *s = &ui->semantics[n];
        if (s->id != id || s->disabled)
            continue;
        if (!cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[n], ui->top_modal))
            return 0;
        if (slot < ui->activation_count && ui->release_slot_generation[slot] &&
            !cui_core_release_current_allowed(ui, n))
            return 0;
        if (ui->events[index].type != CUI_EVENT_ACCESSIBILITY_ACTION)
            return id;
        if (ui->event_consumed[index] || !cui_core_accessibility_activate(s) ||
            !cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[n], ui->top_modal))
            return 0;
        for (size_t p = 0; p < ui->previous_count; p++)
            if (ui->previous[p].id == id && ui->previous[p].role == s->role)
                return id;
    }
    return 0;
}

bool cui_event_activation_snapshot(const cui_context *ui, size_t index,
                                   cui_activation_snapshot *out) {
    cui_id target = cui_event_accepted_activation(ui, index);
    if (!target || !out)
        return false;
    size_t slot = ui->event_activation_slots[index];
    if (slot >= ui->activation_count || slot >= CUI_CORE_EVENT_MAX)
        return false;
    cui_activation_snapshot result = ui->activation_snapshots[slot];
    result.target = target;
    result.frame_sequence = ui->frame_sequence;
    result.event_index = index;
    *out = result;
    return true;
}

bool cui_event_consumed(cui_context *ui, size_t index) {
    return ui && index < ui->event_count && ui->event_consumed[index];
}
static void cui_core_invalidate_release_origin(cui_context *ui, size_t index) {
    size_t origin = ui->event_origin[index];
    if (origin == SIZE_MAX)
        return;
    if (ui->release_pending && ui->release_pending_frame == ui->frame_sequence &&
        ui->release_pending_origin == origin)
        ui->release_pending = false;
    for (size_t slot = 0; slot < ui->activation_count; slot++) {
        if (!ui->release_slot_generation[slot] ||
            ui->release_down_frame[slot] != ui->frame_sequence ||
            ui->release_down_origin[slot] != origin)
            continue;
        ui->activations[slot] = 0;
        for (size_t e = 0; e < ui->event_count; e++)
            if (ui->event_activation_slots[e] == slot) {
                ui->event_activations[e] = 0;
                ui->event_accepted_activations[e] = 0;
            }
    }
}
bool cui_consume_event(cui_context *ui, size_t index) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || cui_core_inert(ui) || index >= ui->event_count)
        return false;
    ui->event_consumed[index] = true;
    cui_core_invalidate_release_origin(ui, index);
    size_t release_slot = ui->event_activation_slots[index];
    if (release_slot < ui->activation_count && ui->release_slot_generation[release_slot]) {
        ui->activations[release_slot] = 0;
        ui->event_activations[index] = 0;
        ui->event_accepted_activations[index] = 0;
    }
    if (ui->events[index].type == CUI_EVENT_ACCESSIBILITY_ACTION) {
        (void)cui_cancel_event_activation(ui, index);
        ui->event_activations[index] = 0;
    }
    return true;
}
bool cui_cancel_event_activation(cui_context *ui, size_t index) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || cui_core_inert(ui) || index >= ui->event_count)
        return false;
    size_t slot = ui->event_activation_slots[index];
    if (slot >= ui->activation_count || !ui->activations[slot])
        return false;
    ui->activations[slot] = 0;
    cui_core_invalidate_release_origin(ui, index);
    ui->event_activations[index] = 0;
    return true;
}
static bool cui_core_event_target_in_scope(cui_context *ui, size_t index, cui_id scope,
                                           cui_id target) {
    if (!ui || !ui->in_frame || cui_core_inert(ui) || !scope || index >= ui->event_count)
        return false;
    bool active = false;
    for (size_t i = 0; i < ui->focus_scope_count; ++i)
        if (ui->focus_scopes[i].id == scope && ui->focus_scopes[i].active)
            active = true;
    if (!active || !cui_pointer_scope_allowed(ui, scope))
        return false;
    for (size_t i = 0; target && i < ui->previous_count; ++i) {
        if (ui->previous[i].id != target || !cui_core_previous_allowed(ui, i))
            continue;
        if (target == scope)
            return true;
        size_t parent = ui->previous_semantic_scopes[i];
        while (parent != SIZE_MAX) {
            if (!ui->previous_focus_scopes[parent].active)
                return false;
            if (ui->previous_focus_scopes[parent].id == scope)
                return true;
            parent = ui->previous_focus_scopes[parent].parent;
        }
    }
    return false;
}

bool cui_event_within_scope(cui_context *ui, size_t index, cui_id scope) {
    return ui && index < ui->event_count &&
           cui_core_event_target_in_scope(ui, index, scope, ui->event_targets[index]);
}
bool cui_event_hit_within_scope(cui_context *ui, size_t index, cui_id scope) {
    if (!ui || !ui->in_frame || index >= ui->event_count || cui_core_inert(ui))
        return false;
    cui_event e = ui->events[index];
    if (e.type != CUI_EVENT_SCROLL && e.type != CUI_EVENT_POINTER_DOWN &&
        e.type != CUI_EVENT_POINTER_MOVE && e.type != CUI_EVENT_POINTER_UP)
        return false;
    size_t hit = SIZE_MAX;
    for (size_t i = 0; i < ui->previous_count; ++i) {
        const cui_semantic *s = &ui->previous[i];
        if (((e.type != CUI_EVENT_SCROLL && s->details.blocks_pointer_activation) ||
             (!s->disabled && (cui_core_focusable(s) || s->details.pointer_activatable ||
                               s->details.scrollable))) &&
            cui_core_previous_allowed(ui, i) && cui_core_inside(ui->previous_hits[i], e.x, e.y) &&
            cui_core_above(ui, i, hit))
            hit = i;
    }
    return hit != SIZE_MAX &&
           cui_core_event_target_in_scope(ui, index, scope, ui->previous[hit].id);
}

static bool cui_core_previous_scope_owns(const cui_context *ui, size_t scope, cui_id id) {
    if (!id)
        return false;
    if (ui->previous_focus_scopes[scope].id == id)
        return true;
    for (size_t i = 0; i < ui->previous_count; ++i)
        if (ui->previous[i].id == id)
            return cui_core_scope_contains(ui->previous_focus_scopes,
                                           ui->previous_semantic_scopes[i], scope);
    /* Escape and modal barriers can route to a scope ID without a box. */
    for (size_t i = 0; i < ui->previous_focus_scope_count; ++i)
        if (ui->previous_focus_scopes[i].id == id && ui->previous_focus_scopes[i].active)
            return cui_core_scope_contains(ui->previous_focus_scopes, i, scope);
    return false;
}

static bool cui_core_discard_scope_input(cui_context *ui, size_t previous) {
    bool found = false;
    bool owns_routed_row =
        ui->virtual_capture.routed_row &&
        cui_core_previous_scope_owns(ui, previous, ui->virtual_capture.routed_viewport);
    for (size_t i = 0; i < ui->event_count; ++i) {
        if (!(owns_routed_row && ui->event_targets[i] == ui->virtual_capture.routed_row) &&
            !cui_core_previous_scope_owns(ui, previous, ui->event_targets[i]))
            continue;
        found |= cui_cancel_event_activation(ui, i);
        if (!cui_event_consumed(ui, i))
            found |= cui_consume_event(ui, i);
    }
    bool pointer = cui_core_previous_scope_owns(ui, previous, ui->capture) ||
                   cui_core_previous_scope_owns(ui, previous, ui->virtual_capture.viewport);
    bool pressed_touch =
        pointer && ui->capture_start_valid && ui->capture_start.type == CUI_POINTER_TOUCH;
    if (cui_core_previous_scope_owns(ui, previous, ui->space_capture)) {
        ui->space_capture = 0;
        found = true;
    }
    if (ui->release_pending &&
        cui_core_previous_scope_owns(ui, previous, ui->release_pending_target)) {
        ui->release_pending = false;
        found = true;
    }
    for (size_t i = 0; i < sizeof ui->contacts / sizeof ui->contacts[0]; ++i) {
        if (!ui->contacts[i].active)
            continue;
        bool same_press = pressed_touch && ui->contacts[i].id == ui->capture_start.contact &&
                          ui->contacts[i].device == ui->capture_start.device;
        if (same_press || cui_core_previous_scope_owns(ui, previous, ui->contacts[i].owner) ||
            cui_core_previous_scope_owns(ui, previous, ui->contacts[i].viewport)) {
            ui->contacts[i].blocked = true;
            ui->contacts[i].owner = 0;
            ui->contacts[i].viewport = 0;
            found = true;
        }
    }
    if (pointer)
        cui_core_clear_capture(ui);
    return found || pointer;
}

static size_t cui_core_previous_scope(const cui_context *ui, cui_id scope) {
    for (size_t i = 0; i < ui->previous_focus_scope_count; ++i)
        if (ui->previous_focus_scopes[i].id == scope && ui->previous_focus_scopes[i].active)
            return i;
    return SIZE_MAX;
}

void cui_core_discard_scope_scroll_reveals(cui_context *ui, cui_id scope) {
    if (!ui || !ui->scroll_reveal || !cui_core_mutation(ui))
        return;
    const size_t previous = cui_core_previous_scope(ui, scope);
    if (previous == SIZE_MAX)
        return;
    cui_core_reveal *reveal = ui->scroll_reveal;
    const cui_event *events = ui->in_frame ? ui->events : ui->queued;
    const size_t count = ui->in_frame ? ui->event_count : ui->queued_count;
    for (size_t i = 0; i < count; ++i)
        if (events[i].type == CUI_EVENT_ACCESSIBILITY_ACTION &&
            events[i].accessibility_action == CUI_ACCESSIBILITY_SCROLL_INTO_VIEW &&
            cui_core_previous_scope_owns(ui, previous, events[i].accessibility_target)) {
            const size_t origin = ui->in_frame ? ui->event_origin[i] : i;
            if (origin < CUI_CORE_EVENT_MAX)
                reveal->requests[origin].owner = 0;
        }
    for (size_t i = 0; i < reveal->count; ++i)
        if (cui_core_previous_scope_owns(ui, previous, reveal->moves[i].owner))
            reveal->moves[i].owner = 0;
}

bool cui_core_previous_event_target_in_scope(const cui_context *ui, size_t index, cui_id scope) {
    if (!cui_frame_sequence(ui) || !scope || index >= ui->event_count)
        return false;
    const size_t previous = cui_core_previous_scope(ui, scope);
    return previous != SIZE_MAX &&
           cui_core_previous_scope_owns(ui, previous, ui->event_targets[index]);
}

bool cui_discard_previous_scope_input(cui_context *ui, cui_id scope) {
    if (!cui_frame_sequence(ui) || !scope || !ui->focus_depth || !cui_core_mutation(ui))
        return false;
    const cui_core_focus_scope *active = &ui->focus_scopes[ui->focus_stack[ui->focus_depth - 1]];
    if (!active->active || active->id != scope)
        return false;
    size_t previous = cui_core_previous_scope(ui, scope);
    return previous != SIZE_MAX && cui_core_discard_scope_input(ui, previous);
}

bool cui_core_replace_unsubmitted_scope(cui_context *ui, cui_id outgoing, cui_id incoming,
                                        cui_id restore_focus) {
    if (!outgoing || !incoming || outgoing == incoming || !cui_frame_sequence(ui) ||
        !cui_frame_input_snapshot_ready(ui) || ui->frame_callback_borrowed ||
        !cui_core_mutation(ui))
        return false;
    for (size_t i = 0; i < ui->focus_scope_count; ++i)
        if (ui->focus_scopes[i].id == outgoing || ui->focus_scopes[i].id == incoming)
            return false;
    size_t previous = cui_core_previous_scope(ui, outgoing);
    if (previous == SIZE_MAX || cui_core_previous_scope(ui, incoming) != SIZE_MAX)
        return false;
    (void)cui_core_discard_scope_input(ui, previous);
    if (cui_core_previous_scope_owns(ui, previous, ui->composition_owner))
        ui->composition_owner = 0;
    bool owns_trap =
        cui_core_scope_contains(ui->previous_focus_scopes, ui->previous_top_focus_trap, previous);
    if (cui_core_previous_scope_owns(ui, previous, ui->focus) || (!ui->focus && owns_trap)) {
        cui_core_set_focus(ui, 0);
        if (restore_focus) {
            cui_id leaving =
                owns_trap ? ui->previous_focus_scopes[ui->previous_top_focus_trap].id : outgoing;
            (void)cui_core_restore_after_trap(ui, leaving, restore_focus);
        }
    }
    return true;
}

bool cui_pointer_scope_allowed(cui_context *ui, cui_id owned_scope) {
    if (!ui || !ui->in_frame || cui_core_inert(ui))
        return false;
    size_t current = ui->focus_depth ? ui->focus_stack[ui->focus_depth - 1] : SIZE_MAX;
    if (ui->top_modal != SIZE_MAX && ui->focus_scopes[ui->top_modal].active &&
        ui->focus_scopes[ui->top_modal].id != owned_scope &&
        !cui_core_scope_contains(ui->focus_scopes, current, ui->top_modal))
        return false;
    if (ui->previous_top_modal == SIZE_MAX)
        return true;
    cui_id previous = ui->previous_focus_scopes[ui->previous_top_modal].id;
    if (previous == owned_scope)
        return true;
    while (current != SIZE_MAX) {
        if (ui->focus_scopes[current].active && ui->focus_scopes[current].id == previous)
            return true;
        current = ui->focus_scopes[current].parent;
    }
    return false;
}
bool cui_begin_focus_scope(cui_context *ui, cui_id id, bool modal) {
    return cui_begin_focus_scope_v1(ui, id, (cui_focus_scope_options_v1){.modal = modal});
}
static void cui_core_track_focus_scope(cui_context *ui, size_t index) {
    const cui_core_focus_scope *scope = &ui->focus_scopes[index];
    if (!scope->active)
        return;
    if (scope->modal) {
        ui->top_modal = ui->top_focus_trap = index;
    } else if (scope->trap_focus &&
               cui_core_scope_contains(ui->focus_scopes, index, ui->top_modal)) {
        ui->top_focus_trap = index;
    }
}
static bool cui_core_focus_scope_id_used(const cui_context *ui, cui_id id) {
    for (size_t i = 0; i < ui->focus_scope_count; ++i)
        if (ui->focus_scopes[i].id == id)
            return true;
    return false;
}
static bool cui_core_scoped_numeric_ancestry(const cui_context *ui, size_t previous,
                                             cui_core_scoped_numeric_target target) {
    if (previous >= ui->previous_focus_scope_count)
        return false;
    const cui_core_focus_scope *owner = &ui->previous_focus_scopes[previous];
    if (!owner->active || owner->id != target.scope || owner->modal != target.modal ||
        owner->trap_focus != target.trap_focus)
        return false;
    previous = owner->parent;
    size_t current = ui->focus_depth ? ui->focus_stack[ui->focus_depth - 1] : SIZE_MAX;
    while (previous != SIZE_MAX && current != SIZE_MAX) {
        const cui_core_focus_scope *before = &ui->previous_focus_scopes[previous];
        const cui_core_focus_scope *now = &ui->focus_scopes[current];
        if (!before->active || !now->active || before->id != now->id ||
            before->modal != now->modal || before->trap_focus != now->trap_focus)
            return false;
        previous = before->parent;
        current = now->parent;
    }
    return previous == SIZE_MAX && current == SIZE_MAX;
}
static bool cui_core_scoped_numeric_room(cui_context *ui, cui_core_scoped_numeric_target target) {
    if (!target.scope || target.scope == target.handle || target.label == target.handle ||
        target.label == target.scope || ui->focus_depth == CUI_CORE_STACK_MAX ||
        ui->focus_scope_count == CUI_CORE_STACK_MAX || ui->depth == CUI_CORE_STACK_MAX ||
        ui->overflow_depth || ui->ambiguous_box_ids || (ui->depth && !ui->opened[ui->depth - 1]) ||
        ui->config.max_elements - ui->element_count < 2 ||
        ui->config.max_elements - ui->semantic_count < (target.label ? 3u : 2u) ||
        cui_core_focus_scope_id_used(ui, target.scope))
        return false;
    const uint32_t handle = cui_core_folded(target.handle), owner = cui_core_folded(target.scope);
    if (handle == owner || *cui_core_box_id_slot(ui, handle) || *cui_core_box_id_slot(ui, owner))
        return false;
    for (size_t i = 0; i < ui->semantic_count; ++i) {
        const cui_id id = ui->semantics[i].id;
        if (id == target.handle || id == target.scope || id == target.label)
            return false;
    }
    return true;
}
bool cui_core_claim_scoped_set_value(cui_context *ui, cui_core_scoped_numeric_target target,
                                     cui_rect handle, size_t index, double *out) {
    cui_accessibility_numeric_input_v1 input;
    if (!out || !cui_frame_input_snapshot_ready(ui) ||
        !cui_core_read_numeric_input(ui, target.handle, index, &input) ||
        input.action != CUI_ACCESSIBILITY_SET_VALUE ||
        (target.orientation != CUI_ORIENTATION_HORIZONTAL &&
         target.orientation != CUI_ORIENTATION_VERTICAL) ||
        !isfinite(handle.x) || !isfinite(handle.y) || !isfinite(handle.w) || !isfinite(handle.h) ||
        handle.w <= 0 || handle.h <= 0 || handle.x >= ui->config.width ||
        handle.y >= ui->config.height || handle.x + handle.w <= 0 || handle.y + handle.h <= 0 ||
        !cui_pointer_scope_allowed(ui, target.scope))
        return false;
    const size_t p = cui_core_numeric_previous(ui, target.handle, CUI_ACCESSIBILITY_SET_VALUE);
    if (p == SIZE_MAX)
        return false;
    const cui_semantic *before = &ui->previous[p];
    if (before->role != CUI_ROLE_SLIDER || before->details.orientation != target.orientation ||
        before->details.parent != target.scope || before->details.controls != target.scope ||
        !cui_core_scoped_numeric_ancestry(ui, ui->previous_semantic_scopes[p], target) ||
        !cui_core_scoped_numeric_room(ui, target) || !cui_consume_event(ui, index))
        return false;
    *out = input.value;
    return true;
}
static bool cui_core_begin_focus_scope(cui_context *ui, cui_id id,
                                       cui_focus_scope_options_v1 options, bool trap_focus) {
    if (!cui_core_active(ui) ||
        (options.escape_trigger && (options.pass_escape || options.escape_trigger == id)))
        return false;
    if (!id) {
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
        return false;
    }
    if (ui->focus_depth == CUI_CORE_STACK_MAX || ui->focus_scope_count == CUI_CORE_STACK_MAX) {
        cui_core_capacity(ui, "focus scopes", id, ui->focus_scope_count, 1, CUI_CORE_STACK_MAX);
        return false;
    }
    if (cui_core_focus_scope_id_used(ui, id)) {
        cui_core_fail(ui, CUI_ERROR_DUPLICATE_ID);
        return false;
    }
    size_t n = ui->focus_scope_count++;
    ui->focus_scopes[n] = (cui_core_focus_scope){
        .id = id,
        .escape_trigger = options.escape_trigger,
        .parent = ui->focus_depth ? ui->focus_stack[ui->focus_depth - 1] : SIZE_MAX,
        .modal = options.modal,
        .trap_focus = trap_focus,
        .active = !cui_core_inert(ui),
        .pass_escape = options.pass_escape};
    ui->focus_stack[ui->focus_depth++] = n;
    cui_core_track_focus_scope(ui, n);
    return true;
}
bool cui_begin_focus_scope_v1(cui_context *ui, cui_id id, cui_focus_scope_options_v1 options) {
    return cui_core_begin_focus_scope(ui, id, options, false);
}
bool cui_core_begin_trapped_focus_scope(cui_context *ui, cui_id id) {
    return cui_core_begin_focus_scope(ui, id, (cui_focus_scope_options_v1){0}, true);
}
void cui_core_focus_scope_own_escape_when_focused(cui_context *ui, cui_id id, bool enabled) {
    if (!cui_core_active(ui) || !ui->focus_depth)
        return;
    cui_core_focus_scope *scope = &ui->focus_scopes[ui->focus_stack[ui->focus_depth - 1]];
    if (scope->id != id || scope->modal || scope->escape_trigger)
        return;
    scope->pass_escape = !enabled;
    scope->escape_self_only = true;
}
void cui_end_focus_scope(cui_context *ui) {
    if (!cui_core_active(ui))
        return;
    if (!ui->focus_depth)
        cui_core_fail(ui, CUI_ERROR_LIFECYCLE);
    else
        ui->focus_depth--;
}
bool cui_focus_within(cui_context *ui, cui_id scope) {
    if (!ui || !scope || !ui->focus || cui_core_inert(ui))
        return false;
    for (size_t i = 0; i < ui->focus_scope_count; i++)
        if (ui->focus_scopes[i].id == scope && !ui->focus_scopes[i].active)
            return false;
    for (int pass = 0; pass < 2; pass++) {
        const cui_core_focus_scope *scopes = pass ? ui->previous_focus_scopes : ui->focus_scopes;
        size_t scope_count = pass ? ui->previous_focus_scope_count : ui->focus_scope_count;
        const cui_semantic *sem = pass ? ui->previous : ui->semantics;
        const size_t *owners = pass ? ui->previous_semantic_scopes : ui->semantic_scopes;
        size_t count = pass ? ui->previous_count : ui->semantic_count;
        for (size_t i = 0; i < count; i++)
            if (sem[i].id == ui->focus) {
                if (sem[i].disabled)
                    return false;
                size_t owner = owners[i];
                while (owner < scope_count) {
                    if (!scopes[owner].active)
                        return false;
                    if (scopes[owner].id == scope)
                        return true;
                    owner = scopes[owner].parent;
                }
                return false;
            }
    }
    return false;
}
static bool cui_core_scope_tab_candidate(cui_context *ui, size_t index, size_t owner) {
    const cui_semantic *candidate = &ui->semantics[index];
    size_t scope = ui->semantic_scopes[index];
    if (!cui_core_focusable(candidate) || !cui_core_tab_stop(candidate) ||
        !cui_core_scope_contains(ui->focus_scopes, scope, owner) ||
        !cui_core_scope_contains(ui->focus_scopes, scope, ui->top_focus_trap))
        return false;
    for (size_t n = scope; n != SIZE_MAX; n = ui->focus_scopes[n].parent)
        if (!ui->focus_scopes[n].active)
            return false;
    /* Behavior can be registered before its own inert paint box. */
    uint32_t folded = cui_core_folded(candidate->id);
    for (size_t n = 0; n < ui->node_count; ++n)
        if (ui->nodes[n].clay_id == folded && (ui->nodes[n].inert || ui->nodes[n].layout_only))
            return false;
    return true;
}

bool cui_core_focus_enter(cui_context *ui, cui_id scope, size_t first_semantic) {
    if (!cui_core_active(ui) || !scope || cui_core_inert(ui))
        return false;
    size_t owner = SIZE_MAX;
    for (size_t i = 0; i < ui->focus_scope_count; ++i)
        if (ui->focus_scopes[i].id == scope && ui->focus_scopes[i].active)
            owner = i;
    if (owner == SIZE_MAX)
        return false;
    size_t best = SIZE_MAX;
    for (size_t i = first_semantic; i < ui->semantic_count; ++i)
        if (cui_core_scope_tab_candidate(ui, i, owner) &&
            (best == SIZE_MAX ||
             cui_core_tab_compare(&ui->semantics[i], i, &ui->semantics[best], best) < 0))
            best = i;
    if (best == SIZE_MAX || !cui_core_explicit_focus_allowed(ui, ui->semantics[best].id, 0))
        return false;
    cui_focus(ui, ui->semantics[best].id);
    return true;
}

bool cui_focus_step_within(cui_context *ui, cui_id scope, bool forward) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || !scope || !ui->focus || cui_core_inert(ui))
        return false;
    size_t owner = SIZE_MAX, start = SIZE_MAX;
    for (size_t i = 0; i < ui->focus_scope_count; ++i)
        if (ui->focus_scopes[i].id == scope && ui->focus_scopes[i].active)
            owner = i;
    if (owner == SIZE_MAX)
        return false;
    for (size_t i = 0; i < ui->semantic_count; ++i)
        if (ui->semantics[i].id == ui->focus &&
            cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i], owner))
            start = i;
    if (start == SIZE_MAX)
        return false;
    size_t next = SIZE_MAX, wrap = SIZE_MAX;
    for (size_t i = 0; i < ui->semantic_count; ++i) {
        if (!cui_core_scope_tab_candidate(ui, i, owner))
            continue;
        cui_semantic *candidate = &ui->semantics[i];
        if (wrap == SIZE_MAX ||
            (forward ? cui_core_tab_compare(candidate, i, &ui->semantics[wrap], wrap) < 0
                     : cui_core_tab_compare(candidate, i, &ui->semantics[wrap], wrap) > 0))
            wrap = i;
        int order = cui_core_tab_compare(candidate, i, &ui->semantics[start], start);
        if ((forward ? order > 0 : order < 0) &&
            (next == SIZE_MAX ||
             (forward ? cui_core_tab_compare(candidate, i, &ui->semantics[next], next) < 0
                      : cui_core_tab_compare(candidate, i, &ui->semantics[next], next) > 0)))
            next = i;
    }
    if (next == SIZE_MAX)
        next = wrap;
    if (next != SIZE_MAX && cui_core_explicit_focus_allowed(ui, ui->semantics[next].id, 0)) {
        cui_focus(ui, ui->semantics[next].id);
        return true;
    }
    return false;
}

bool cui_hover_within(cui_context *ui, cui_id scope) {
    if (!ui || !scope || cui_core_inert(ui) || !cui_core_pointer_available(ui))
        return false;
    for (size_t i = 0; i < ui->focus_scope_count; i++)
        if (ui->focus_scopes[i].id == scope && !ui->focus_scopes[i].active)
            return false;
    size_t hit = SIZE_MAX;
    for (size_t i = 0; i < ui->previous_count; i++)
        if (cui_core_previous_allowed(ui, i) && cui_core_above(ui, i, hit) &&
            cui_core_inside(ui->previous_hits[i], ui->pointer_x, ui->pointer_y)) {
            hit = i;
        }
    if (hit == SIZE_MAX)
        return false;
    size_t owner = ui->previous_semantic_scopes[hit];
    while (owner < ui->previous_focus_scope_count) {
        const cui_core_focus_scope *s = &ui->previous_focus_scopes[owner];
        if (!s->active)
            return false;
        if (s->id == scope)
            return true;
        owner = s->parent;
    }
    return false;
}
bool cui_core_restore_after_trap(cui_context *ui, cui_id leaving, cui_id trigger) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !cui_core_explicit_focus_allowed(ui, trigger, leaving))
        return false;
    for (size_t i = 0; i < ui->previous_count; i++)
        if (ui->previous[i].id == trigger && cui_core_focusable(&ui->previous[i])) {
            cui_core_set_focus(ui, trigger);
            ui->focus_visible = true;
            ui->dirty = true;
            return true;
        }
    cui_core_set_focus(ui, 0);
    return false;
}

bool cui_focus_restore(cui_context *ui, cui_id trigger) {
    return cui_core_restore_after_trap(ui, 0, trigger);
}

bool cui_set_semantic_role(cui_context *ui, cui_id id, cui_role role) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    if (!cui_core_mutation(ui))
        return false;
    if (!cui_core_active(ui) || !id || cui_core_inert(ui) || role < CUI_ROLE_NONE ||
        role > CUI_ROLE_SPINBUTTON)
        return false;
    for (size_t i = 0; i < ui->semantic_count; i++)
        if (ui->semantics[i].id == id) {
            if (ui->release_pending_target == id && ui->semantics[i].role != role)
                ui->release_pending = false;
            ui->semantics[i].role = role;
            return true;
        }
    return false;
}
bool cui_set_cursor(cui_context *ui, cui_id id, cui_cursor cursor) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    if (!cui_core_mutation(ui))
        return false;
    if (!cui_core_active(ui) || cursor < CUI_CURSOR_DEFAULT || cursor > CUI_CURSOR_HELP)
        return false;
    for (size_t i = 0; i < ui->semantic_count; i++)
        if (ui->semantics[i].id == id) {
            ui->semantics[i].details.cursor = cursor;
            return true;
        }
    return false;
}
bool cui_set_touch_drag_priority(cui_context *ui, cui_id id, bool enabled) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    if (!cui_core_mutation(ui))
        return false;
    if (!cui_core_active(ui))
        return false;
    for (size_t i = 0; i < ui->semantic_count; i++)
        if (ui->semantics[i].id == id) {
            ui->semantics[i].details.touch_drag_priority = enabled;
            return true;
        }
    return false;
}
bool cui_set_gestures(cui_context *ui, cui_id id, bool pan, bool zoom) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    if (!cui_core_mutation(ui))
        return false;
    if (!cui_core_active(ui))
        return false;
    for (size_t i = 0; i < ui->semantic_count; i++)
        if (ui->semantics[i].id == id) {
            ui->semantics[i].details.gesture_pan = pan;
            ui->semantics[i].details.gesture_zoom = zoom;
            return true;
        }
    return false;
}
cui_interaction cui_interaction_state(const cui_context *ui, cui_id id) {
    cui_interaction result = {0};
    if (!ui || !id)
        return result;
    const cui_semantic *items = ui->in_frame ? ui->semantics : ui->previous;
    size_t count = ui->in_frame ? ui->semantic_count : ui->previous_count;
    for (size_t n = 0; n < count; n++)
        if (items[n].id == id && !items[n].disabled) {
            result.hovered = cui_hovered((cui_context *)ui, id);
            result.pressed = ui->capture == id || ui->space_capture == id;
            result.focused = ui->focus == id;
            result.focus_visible = result.focused && ui->focus_visible;
            for (size_t i = 0; i < ui->event_count; i++)
                if (ui->event_activations[i] == id)
                    result.activated = true;
            for (size_t i = 0; i < ui->activation_count; i++)
                if (ui->activations[i] == id)
                    result.activated = true;
            break;
        }
    return result;
}
void cui_set_semantic_details(cui_context *ui, cui_id id, cui_semantic_details details) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    if (!cui_core_mutation(ui))
        return;
    if (!cui_core_active(ui))
        return;
    for (size_t i = 0; i < ui->semantic_count; i++)
        if (ui->semantics[i].id == id) {
            details.description = cui_core_copy_string(ui, details.description);
            ui->semantics[i].details = details;
            if ((details.secret || details.password) && ui->semantic_text_values)
                ui->semantic_text_values[i] = (cui_str){0};
            if (ui->release_pending_target == id &&
                (!details.release_key_activation || !cui_core_focusable(&ui->semantics[i])))
                ui->release_pending = false;
            return;
        }
}
bool cui_set_semantic_text_value_v1(cui_context *ui, cui_id id, cui_str value) {
    if (!id || (value.length && !value.data) || !cui_core_active(ui) || cui_core_inert(ui))
        return false;
    for (size_t i = 0; i < ui->semantic_count; i++) {
        const cui_semantic *semantic = &ui->semantics[i];
        if (semantic->id != id)
            continue;
        if (semantic->details.secret || semantic->details.password)
            return false;
        if (!value.length) {
            if (ui->semantic_text_values)
                ui->semantic_text_values[i] = (cui_str){0};
            return true;
        }
        if (value.length < ui->config.frame_bytes && memchr(value.data, 0, value.length))
            return false;
        if (!ui->semantic_text_values) {
            size_t bytes = ui->config.max_elements * sizeof(*ui->semantic_text_values);
            if (bytes > ui->config.resource_bytes - ui->resource_bytes ||
                !(ui->semantic_text_values = calloc(1, bytes))) {
                cui_core_capacity(ui, "semantic text index", id, ui->resource_bytes, bytes,
                                  ui->config.resource_bytes);
                return false;
            }
            ui->resource_bytes += bytes;
        }
        cui_str copy = cui_core_copy_string(ui, value);
        if (!copy.length)
            return false;
        ui->semantic_text_values[i] = copy;
        return true;
    }
    return false;
}
bool cui_set_semantic_column_span_v1(cui_context *ui, cui_id id, unsigned span) {
    if (!id || !span || !cui_core_active(ui) || cui_core_inert(ui))
        return false;
    for (size_t i = 0; i < ui->semantic_count; i++) {
        if (ui->semantics[i].id != id)
            continue;
        if (!cui_core_valid_column_span(&ui->semantics[i], span))
            return false;
        if (span == 1) {
            if (ui->semantic_column_spans)
                ui->semantic_column_spans[i] = 0;
            return true;
        }
        if (!ui->semantic_column_spans) {
            size_t bytes = ui->config.max_elements * sizeof(*ui->semantic_column_spans);
            if (bytes > ui->config.resource_bytes - ui->resource_bytes ||
                !(ui->semantic_column_spans = calloc(1, bytes))) {
                cui_core_capacity(ui, "semantic column spans", id, ui->resource_bytes, bytes,
                                  ui->config.resource_bytes);
                return false;
            }
            ui->resource_bytes += bytes;
        }
        ui->semantic_column_spans[i] = span;
        return true;
    }
    return false;
}
bool cui_set_semantic_active_option_v1(cui_context *ui, cui_id id, cui_id option) {
    if (!id || id == option || !cui_core_active(ui) || cui_core_inert(ui) ||
        cui_core_layout_only(ui))
        return false;
    const size_t index = cui_core_semantic_index(ui, id);
    if (index >= ui->semantic_count || !cui_core_active_option_owner(&ui->semantics[index]))
        return false;
    if (!ui->semantic_active_options && option) {
        const size_t bytes = ui->config.max_elements * sizeof(*ui->semantic_active_options);
        if (bytes > ui->config.resource_bytes - ui->resource_bytes ||
            !(ui->semantic_active_options = calloc(1, bytes)))
            return false;
        ui->resource_bytes += bytes;
    }
    if (ui->semantic_active_options)
        ui->semantic_active_options[index] = option;
    return true;
}
static bool cui_core_semantic_set_control_flags(cui_context *ui, size_t i, uint8_t mask,
                                                uint8_t flags) {
    if (!ui->semantic_control_flags && flags) {
        const size_t bytes = ui->config.max_elements * sizeof(*ui->semantic_control_flags);
        if (bytes > ui->config.resource_bytes - ui->resource_bytes ||
            !(ui->semantic_control_flags = calloc(1, bytes)))
            return false;
        ui->resource_bytes += bytes;
    }
    if (ui->semantic_control_flags)
        ui->semantic_control_flags[i] = (ui->semantic_control_flags[i] & ~mask) | flags;
    return true;
}
bool cui_set_semantic_popup_v1(cui_context *ui, cui_id id, cui_semantic_popup popup) {
    if (!id || !cui_core_active(ui) || cui_core_inert(ui) || cui_core_layout_only(ui))
        return false;
    const size_t i = cui_core_semantic_index(ui, id);
    return i < ui->semantic_count && cui_core_popup_role(&ui->semantics[i], popup) &&
           cui_core_semantic_set_control_flags(ui, i, CUI_CORE_SEMANTIC_POPUP_MASK, (uint8_t)popup);
}
bool cui_set_semantic_expandable_v1(cui_context *ui, cui_id id, bool expandable) {
    if (!id || !cui_core_active(ui) || cui_core_inert(ui) || cui_core_layout_only(ui))
        return false;
    const size_t i = cui_core_semantic_index(ui, id);
    return i < ui->semantic_count &&
           (!expandable || cui_core_expandable_role(ui->semantics[i].role)) &&
           cui_core_semantic_set_control_flags(ui, i, CUI_CORE_SEMANTIC_EXPANDABLE,
                                               expandable ? CUI_CORE_SEMANTIC_EXPANDABLE : 0);
}
bool cui_set_semantic_toggle_button_v1(cui_context *ui, cui_id id, bool toggle_button) {
    if (!id || !cui_core_active(ui) || cui_core_inert(ui) || cui_core_layout_only(ui))
        return false;
    const size_t i = cui_core_semantic_index(ui, id);
    return i < ui->semantic_count && (!toggle_button || ui->semantics[i].role == CUI_ROLE_BUTTON) &&
           cui_core_semantic_set_control_flags(ui, i, CUI_CORE_SEMANTIC_TOGGLE_BUTTON,
                                               toggle_button ? CUI_CORE_SEMANTIC_TOGGLE_BUTTON : 0);
}
void cui_set_tab_stop(cui_context *ui, cui_id id, bool enabled) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    if (!cui_core_mutation(ui))
        return;
    if (!cui_core_active(ui))
        return;
    for (size_t i = 0; i < ui->semantic_count; i++)
        if (ui->semantics[i].id == id) {
            ui->semantics[i].tab_stop_disabled = !enabled;
            if (!ui->semantics[i].tab_ordered)
                ui->semantics[i].tab_index = enabled ? 0 : -1;
            return;
        }
}

void cui_set_tab_index(cui_context *ui, cui_id id, int index) {
    if (ui && !id) {
        cui_core_detail(ui, CUI_ERROR_INVALID_ACTION, CUI_DIAGNOSTIC_ZERO_ID, __func__, id, 0, 0,
                        0);
    }

    if (!cui_core_mutation(ui) || !cui_core_active(ui))
        return;
    for (size_t i = 0; i < ui->semantic_count; ++i)
        if (ui->semantics[i].id == id) {
            ui->semantics[i].tab_index = index;
            ui->semantics[i].tab_ordered = true;
            return;
        }
}
bool cui_begin_tab_group(cui_context *ui, int index) {
    if (!cui_core_mutation(ui) || !cui_core_active(ui) || ui->tab_depth == 32)
        return false;
    ui->tab_path[ui->tab_depth++] = index;
    return true;
}
void cui_end_tab_group(cui_context *ui) {
    if (cui_core_mutation(ui) && cui_core_active(ui) && ui->tab_depth)
        --ui->tab_depth;
}

bool cui_pressed(cui_context *ui, cui_id id) {
    return ui && id && !cui_core_inert(ui) && (ui->capture == id || ui->space_capture == id);
}

bool cui_core_has_pointer_capture(const cui_context *ui, cui_id id) {
    return id && cui_frame_sequence(ui) && ui->capture == id;
}

/* Indexed previous-frame pointer-region admission. No event mutation. */
static bool cui_core_event_hover_eligible(const cui_context *ui, size_t index) {
    if (!cui_core_previous_allowed(ui, index))
        return false;
    cui_id current_modal = 0;
    if (ui->top_modal != SIZE_MAX) {
        if (ui->top_modal >= ui->focus_scope_count || !ui->focus_scopes[ui->top_modal].active)
            return false;
        current_modal = ui->focus_scopes[ui->top_modal].id;
    }
    bool inside_current_modal = !current_modal;
    size_t scope = ui->previous_semantic_scopes[index];
    for (size_t steps = 0; scope != SIZE_MAX; ++steps) {
        if (scope >= ui->previous_focus_scope_count || steps >= ui->previous_focus_scope_count)
            return false;
        bool active = false;
        cui_id id = ui->previous_focus_scopes[scope].id;
        for (size_t i = 0; i < ui->focus_scope_count; ++i)
            if (ui->focus_scopes[i].id == id && ui->focus_scopes[i].active)
                active = true;
        inside_current_modal |= id == current_modal;
        if (!active)
            return false;
        scope = ui->previous_focus_scopes[scope].parent;
    }
    return inside_current_modal;
}
static bool cui_core_event_hover_descendant(const cui_context *ui, size_t child, size_t ancestor,
                                            bool *valid) {
    size_t parent = ui->previous_parents[child];
    for (size_t steps = 0; parent != SIZE_MAX; ++steps) {
        if (parent >= ui->previous_count || steps >= ui->previous_count) {
            *valid = false;
            return false;
        }
        if (parent == ancestor)
            return true;
        parent = ui->previous_parents[parent];
    }
    return false;
}
static bool cui_core_matches_capture(cui_context *ui, cui_id row,
                                     const cui_pointer_activation_sample *press) {
    if (!row || !cui_frame_sequence(ui) || !cui_frame_input_snapshot_ready(ui) ||
        ui->capture != row || !ui->capture_start_valid)
        return false;
    const cui_pointer_activation_sample *start = &ui->capture_start;
    return press->type == start->type && press->button == start->button &&
           press->contact == start->contact && press->device == start->device &&
           press->x == start->x && press->y == start->y;
}

bool cui_core_keep_virtual_capture(cui_context *ui, cui_id row, cui_id viewport,
                                   const cui_pointer_activation_sample *press, cui_cursor cursor) {
    if (!viewport || !cui_core_matches_capture(ui, row, press) || !cui_core_mutation(ui))
        return false;
    size_t owner = SIZE_MAX, source = SIZE_MAX;
    for (size_t i = 0; i < ui->previous_count; ++i) {
        if (ui->previous[i].id == viewport)
            owner = i;
        if (ui->previous[i].id == row)
            source = i;
    }
    if (owner == SIZE_MAX || ui->previous[owner].disabled ||
        !cui_core_event_hover_eligible(ui, owner))
        return false;
    if (source != SIZE_MAX) {
        bool valid = true;
        if (ui->previous[source].disabled ||
            !cui_core_event_hover_descendant(ui, source, owner, &valid))
            return false;
    } else if (ui->virtual_capture.viewport != viewport) {
        return false;
    }
    ui->virtual_capture.viewport = viewport;
    ui->virtual_capture.cursor = cursor;
    ui->virtual_capture.renewed = true;
    return true;
}

bool cui_core_captured_pointer(cui_context *ui, cui_id row,
                               const cui_pointer_activation_sample *press, float *x, float *y) {
    if (!cui_core_matches_capture(ui, row, press) || !cui_core_pointer_available(ui) ||
        ui->pointer_source != press->type || ui->pointer_contact != press->contact ||
        ui->pointer_device != press->device)
        return false;
    *x = ui->pointer_x;
    *y = ui->pointer_y;
    return true;
}

bool cui_core_capture_position(cui_context *ui, cui_id id, float *x, float *y) {
    return ui && !cui_core_inert(ui) && cui_core_captured_pointer(ui, id, &ui->capture_start, x, y);
}

bool cui_core_virtual_capture_position(cui_context *ui, cui_id row, float *x, float *y) {
    return ui && ui->virtual_capture.renewed &&
           cui_core_captured_pointer(ui, row, &ui->capture_start, x, y);
}

bool cui_core_completed_hit(cui_context *ui, cui_id id, cui_role role) {
    if (!ui || !id || ui->in_frame || !ui->semantic_snapshot_ready || ui->error != CUI_OK)
        return false;
    for (size_t i = 0; i < ui->previous_count; ++i)
        if (ui->previous[i].id == id && ui->previous[i].role == role && !ui->previous[i].disabled &&
            ui->previous_hits[i].w > 0 && ui->previous_hits[i].h > 0 &&
            cui_core_previous_allowed(ui, i))
            return true;
    return false;
}

cui_id cui_core_previous_child_at(cui_context *ui, cui_id owner, cui_role role, float x, float y) {
    size_t parent = SIZE_MAX;
    for (size_t i = 0; i < ui->previous_count; ++i)
        if (ui->previous[i].id == owner) {
            parent = i;
            break;
        }
    if (parent == SIZE_MAX)
        return 0;
    size_t hit = SIZE_MAX;
    for (size_t i = 0; i < ui->previous_count; ++i) {
        bool valid = true;
        if (ui->previous[i].role == role && cui_core_inside(ui->previous_hits[i], x, y) &&
            cui_core_above(ui, i, hit) && cui_core_event_hover_descendant(ui, i, parent, &valid))
            hit = i;
    }
    return hit == SIZE_MAX ? 0 : ui->previous[hit].id;
}

size_t cui_core_dispatch_capacity(void) {
    return CUI_CORE_DISPATCH_MAX;
}

bool cui_core_pointer_over(cui_context *ui, cui_id id, float x, float y, cui_rect *clip) {
    if (!id || !cui_frame_sequence(ui) || !cui_frame_input_snapshot_ready(ui) || !isfinite(x) ||
        !isfinite(y))
        return false;
    for (size_t i = 0; i < ui->previous_count; ++i) {
        if (ui->previous[i].id != id || ui->previous[i].disabled ||
            !cui_core_event_hover_eligible(ui, i) || !cui_core_inside(ui->previous_hits[i], x, y))
            continue;
        for (size_t j = 0; j < ui->previous_count; ++j) {
            const cui_semantic *s = &ui->previous[j];
            bool blocks =
                s->details.blocks_pointer_activation ||
                (!s->disabled && (cui_core_focusable(s) || s->details.pointer_activatable));
            if (!blocks || !cui_core_event_hover_eligible(ui, j) ||
                !cui_core_inside(ui->previous_hits[j], x, y))
                continue;
            bool same_layer = ui->previous_layers[j] == ui->previous_layers[i];
            uint64_t root_j = ui->previous_order[j] >> 32;
            uint64_t root_i = ui->previous_order[i] >> 32;
            if (ui->previous_layers[j] > ui->previous_layers[i] || (same_layer && root_j > root_i))
                return false;
            if (same_layer && root_j == root_i && ui->previous_order[j] > ui->previous_order[i]) {
                bool valid = true;
                bool descendant = cui_core_event_hover_descendant(ui, j, i, &valid);
                if (!valid || !descendant)
                    return false;
            }
        }
        if (clip)
            *clip = ui->previous_hits[i];
        return true;
    }
    return false;
}

bool cui_event_hovered(cui_context *ui, size_t event_index, cui_id id) {
    if (!ui || event_index >= ui->event_count)
        return false;
    const cui_event *event = &ui->events[event_index];
    return (event->type == CUI_EVENT_POINTER_DOWN || event->type == CUI_EVENT_POINTER_MOVE ||
            event->type == CUI_EVENT_POINTER_UP) &&
           cui_core_pointer_over(ui, id, event->x, event->y, NULL);
}

static bool cui_core_hover_hit(const cui_context *ui, size_t index) {
    return cui_core_inside(ui->previous_hits[index], ui->pointer_x, ui->pointer_y) &&
           cui_core_previous_allowed(ui, index);
}
static bool cui_core_hover_root_above(const cui_context *ui, size_t front, size_t back) {
    return ui->previous_layers[front] > ui->previous_layers[back] ||
           (ui->previous_layers[front] == ui->previous_layers[back] &&
            (ui->previous_order[front] >> 32) > (ui->previous_order[back] >> 32));
}
static void cui_core_hover_prepare(cui_context *ui) {
    cui_core_hover_cache *cache = &ui->hover;
    if (cache->ready && cache->x == ui->pointer_x && cache->y == ui->pointer_y)
        return;
    cache->x = ui->pointer_x;
    cache->y = ui->pointer_y;
    cache->count = 0;
    cache->foremost_focusable = SIZE_MAX;
    cache->overflow_start = SIZE_MAX;
    /* Only overlapping regions can match a query. Keep the foremost
       occluding root across all hits, including any beyond the cache. */
    for (size_t i = 0; i < ui->previous_count; i++) {
        if (!cui_core_hover_hit(ui, i))
            continue;
        if (cache->count < CUI_CORE_HOVER_HITS_MAX)
            cache->hits[cache->count++] = i;
        else if (cache->overflow_start == SIZE_MAX)
            cache->overflow_start = i;
        if (cui_core_focusable(&ui->previous[i]) &&
            (cache->foremost_focusable == SIZE_MAX ||
             cui_core_hover_root_above(ui, i, cache->foremost_focusable)))
            cache->foremost_focusable = i;
    }
    cache->ready = true;
}
bool cui_hovered(cui_context *ui, cui_id id) {
    if (!ui || !id || cui_core_inert(ui) || !cui_core_pointer_available(ui))
        return false;
    cui_core_hover_prepare(ui);
    const cui_core_hover_cache *cache = &ui->hover;
    size_t front = cache->foremost_focusable;
    for (size_t n = 0; n < cache->count; n++) {
        size_t i = cache->hits[n];
        if (ui->previous[i].id == id)
            return front == SIZE_MAX || !cui_core_hover_root_above(ui, front, i);
    }
    for (size_t i = cache->overflow_start; i < ui->previous_count; i++)
        if (ui->previous[i].id == id && cui_core_hover_hit(ui, i))
            return front == SIZE_MAX || !cui_core_hover_root_above(ui, front, i);
    return false;
}

bool cui_core_withdraw_focus_scope(cui_context *ui, cui_id scope) {
    if (!cui_core_mutation(ui))
        return false;
    if (!cui_core_active(ui) || cui_core_inert(ui))
        return false;
    size_t dismissed = SIZE_MAX;
    for (size_t i = 0; i < ui->focus_scope_count; i++)
        if (ui->focus_scopes[i].id == scope && ui->focus_scopes[i].active)
            dismissed = i;
    if (dismissed == SIZE_MAX)
        return false;
    for (size_t i = 0; i < ui->focus_scope_count; i++)
        if (cui_core_scope_contains(ui->focus_scopes, i, dismissed))
            ui->focus_scopes[i].active = false;
    size_t retained = 0;
    for (size_t i = 0; i < ui->semantic_count; i++) {
        if (cui_core_scope_contains(ui->focus_scopes, ui->semantic_scopes[i], dismissed))
            continue;
        if (ui->numeric)
            ui->numeric->masks[retained] = ui->numeric->masks[i];
        if (ui->semantic_text_values)
            ui->semantic_text_values[retained] = ui->semantic_text_values[i];
        if (ui->semantic_column_spans)
            ui->semantic_column_spans[retained] = ui->semantic_column_spans[i];
        if (ui->semantic_active_options)
            ui->semantic_active_options[retained] = ui->semantic_active_options[i];
        if (ui->semantic_control_flags)
            ui->semantic_control_flags[retained] = ui->semantic_control_flags[i];
        ui->semantics[retained] = ui->semantics[i];
        ui->semantic_scopes[retained] = ui->semantic_scopes[i];
        ui->semantic_nodes[retained] = ui->semantic_nodes[i];
        retained++;
    }
    ui->semantic_count = retained;
    ui->top_modal = ui->top_focus_trap = SIZE_MAX;
    for (size_t i = 0; i < ui->focus_scope_count; i++)
        cui_core_track_focus_scope(ui, i);
    ui->dirty = true;
    return true;
}

bool cui_dismiss_focus_scope(cui_context *ui, cui_id scope, cui_id trigger) {
    if (!cui_core_withdraw_focus_scope(ui, scope))
        return false;
    (void)cui_focus_restore(ui, trigger);
    return true;
}

cui_key cui_key_from_character(char character) {
    static const cui_key letters[] = {
        CUI_KEY_A, CUI_KEY_B, CUI_KEY_C, CUI_KEY_D, CUI_KEY_E, CUI_KEY_F, CUI_KEY_G,
        CUI_KEY_H, CUI_KEY_I, CUI_KEY_J, CUI_KEY_K, CUI_KEY_L, CUI_KEY_M, CUI_KEY_N,
        CUI_KEY_O, CUI_KEY_P, CUI_KEY_Q, CUI_KEY_R, CUI_KEY_S, CUI_KEY_T, CUI_KEY_U,
        CUI_KEY_V, CUI_KEY_W, CUI_KEY_X, CUI_KEY_Y, CUI_KEY_Z};
    if (character >= 'a' && character <= 'z')
        character = (char)(character - 'a' + 'A');
    if (character >= 'A' && character <= 'Z')
        return letters[character - 'A'];
    if (character >= '0' && character <= '9')
        return (cui_key)(CUI_KEY_0 + character - '0');
    if (character == '[')
        return CUI_KEY_LEFT_BRACKET;
    if (character == ']')
        return CUI_KEY_RIGHT_BRACKET;
    return CUI_KEY_NONE;
}
char cui_key_character(cui_key key) {
    if (key == CUI_KEY_LEFT_BRACKET)
        return '[';
    if (key == CUI_KEY_RIGHT_BRACKET)
        return ']';
    if (key >= CUI_KEY_0 && key <= CUI_KEY_9)
        return (char)('0' + key - CUI_KEY_0);
    for (char c = 'A'; c <= 'Z'; c++)
        if (cui_key_from_character(c) == key)
            return c;
    return 0;
}

bool cui_scroll_gesture_filter(cui_scroll_gesture *state, cui_event *event, double now) {
    if (!state || !event || event->type != CUI_EVENT_SCROLL || !isfinite(now) ||
        !isfinite(event->dx) || !isfinite(event->dy) ||
        event->scroll_phase < CUI_SCROLL_PHASE_NONE ||
        event->scroll_phase > CUI_SCROLL_PHASE_CANCELLED)
        return false;
    if (!event->scroll_precise || event->scroll_phase == CUI_SCROLL_PHASE_ENDED ||
        event->scroll_phase == CUI_SCROLL_PHASE_CANCELLED) {
        *state = (cui_scroll_gesture){0};
        return true;
    }
    float x = fabsf(event->dx), y = fabsf(event->dy);
    if (x == 0 && y == 0) {
        if (event->scroll_phase == CUI_SCROLL_PHASE_STARTED)
            *state = (cui_scroll_gesture){0};
        return true;
    }
    bool fresh = event->scroll_phase == CUI_SCROLL_PHASE_STARTED || !state->has_last ||
                 now < state->last_time || now - state->last_time >= .028;
    if (fresh) {
        state->locked = true;
        state->horizontal = x > y;
    } else if (fmaxf(x, y) >= 6 &&
               (state->horizontal ? y > x && y >= x * 1.9f : x > y && x >= y * 1.9f)) {
        state->locked = false;
    }
    state->last_time = now;
    state->has_last = true;
    if (state->locked) {
        if (state->horizontal)
            event->dy = 0;
        else
            event->dx = 0;
    }
    return true;
}

bool cui_pointer_source(const cui_context *ui, cui_pointer_type *out) {
    if (!out || !cui_core_pointer_available(ui))
        return false;
    if (ui->pointer_source != CUI_POINTER_MOUSE && ui->pointer_source != CUI_POINTER_TOUCH &&
        ui->pointer_source != CUI_POINTER_PEN)
        return false;
    *out = ui->pointer_source;
    return true;
}

bool cui_pointer_position(const cui_context *ui, float *x, float *y) {
    if (!ui || !x || !y || x == y || !isfinite(ui->pointer_x) || !isfinite(ui->pointer_y))
        return false;
    *x = ui->pointer_x;
    *y = ui->pointer_y;
    return true;
}

bool cui_set_text_input_config(cui_context *ui, cui_id owner, cui_text_input_config config) {
    if (!ui || !ui->in_frame || !owner || !cui_core_mutation(ui) ||
        config.type < CUI_TEXT_INPUT_TEXT || config.type > CUI_TEXT_INPUT_PASSWORD_VISIBLE ||
        config.purpose < CUI_TEXT_INPUT_PURPOSE_UNSPECIFIED ||
        config.purpose > CUI_TEXT_INPUT_PURPOSE_NEW_PASSWORD)
        return false;
    for (size_t i = 0; i < ui->semantic_count; i++)
        if (ui->semantics[i].id == owner && ui->semantics[i].role == CUI_ROLE_TEXTBOX) {
            if (ui->semantics[i].details.multiline &&
                (config.type != CUI_TEXT_INPUT_TEXT ||
                 config.purpose != CUI_TEXT_INPUT_PURPOSE_UNSPECIFIED))
                return false;
            ui->semantics[i].details.text_input_configured = true;
            ui->semantics[i].details.text_input_config = config;
            ui->semantics[i].details.secret = config.type == CUI_TEXT_INPUT_PASSWORD_HIDDEN ||
                                              config.purpose != CUI_TEXT_INPUT_PURPOSE_UNSPECIFIED;
            ui->semantics[i].details.password =
                config.purpose != CUI_TEXT_INPUT_PURPOSE_UNSPECIFIED;
            if ((ui->semantics[i].details.secret || ui->semantics[i].details.password) &&
                ui->semantic_text_values)
                ui->semantic_text_values[i] = (cui_str){0};
            return true;
        }
    return false;
}
bool cui_get_text_input_config(const cui_context *ui, cui_text_input_state *out) {
    if (!ui || !out || ui->in_frame || ui->text_input_exhausted || !ui->text_input_state.owner ||
        ui->focus != ui->text_input_focus ||
        (ui->text_input_state.owner != ui->focus &&
         !cui_accessibility_numeric_snapshot_ready(ui)) ||
        !cui_core_text_input_semantic(ui, ui->text_input_state.owner))
        return false;
    *out = ui->text_input_state;
    return true;
}
bool cui_set_edit_clipboard(cui_context *ui, const cui_platform *platform) {
    if (!ui || ui->in_frame || !cui_core_mutation(ui))
        return false;
    ui->edit_clipboard = platform ? *platform : (cui_platform){0};
    return true;
}
const cui_platform *cui_core_edit_clipboard(const cui_context *ui) {
    return ui && (ui->edit_clipboard.capabilities & CUI_PLATFORM_CLIPBOARD) ? &ui->edit_clipboard
                                                                            : NULL;
}
bool cui_set_text_input_value_capacity_v1(cui_context *ui, size_t bytes) {
    if (!ui || ui->in_frame || !cui_core_mutation(ui))
        return false;
    const size_t previous = ui->text_input_value_capacity;
    if (bytes == previous)
        return true;
    const size_t used = ui->resource_bytes - previous -
                        ui->text_input_line_capacity * sizeof(*ui->text_input_lines) -
                        ui->text_input_row_capacity * sizeof(*ui->text_input_rows);
    if (bytes > ui->config.resource_bytes - used)
        return false;
    char *buffer = bytes ? realloc(ui->text_input_value_buffer, bytes) : NULL;
    if (bytes && !buffer)
        return false;
    if (!bytes)
        free(ui->text_input_value_buffer);
    ui->text_input_value_buffer = buffer;
    ui->text_input_value_capacity = bytes;
    free(ui->text_input_lines);
    free(ui->text_input_rows);
    ui->text_input_lines = NULL;
    ui->text_input_line_count = ui->text_input_line_capacity = 0;
    ui->text_input_rows = NULL;
    ui->text_input_row_capacity = 0;
    ui->resource_bytes = used + bytes;
    ui->text_input_value_owner = 0;
    ui->text_input_row_count = 0;
    return true;
}
static bool cui_core_public_text_input(const cui_semantic *s) {
    return s && s->role == CUI_ROLE_TEXTBOX && !s->details.secret && !s->details.password &&
           (!s->details.text_input_configured ||
            (s->details.text_input_config.type == CUI_TEXT_INPUT_TEXT &&
             s->details.text_input_config.purpose == CUI_TEXT_INPUT_PURPOSE_UNSPECIFIED));
}
static bool cui_core_publish_text_value(cui_context *ui, cui_id owner,
                                        const cui_text_input_value_v1 *snapshot,
                                        bool allow_readonly, bool replaceable) {
    if (!ui || !ui->in_frame || !owner || owner != ui->focus || !ui->text_input_value_capacity ||
        !cui_core_mutation(ui) || cui_core_inert(ui) || cui_core_layout_only(ui))
        return false;
    ui->text_input_value_owner = 0;
    ui->text_input_row_count = 0;
    ui->text_input_line_count = 0;
    if (!snapshot)
        return false;
    cui_text_input_value_v1 input = *snapshot;
    const cui_str value = input.value;
    if (value.length > ui->text_input_value_capacity || input.anchor > value.length ||
        input.cursor > value.length || (value.length && !value.data) ||
        !cui_core_public_text_input(cui_core_text_input_semantic_ex(ui, owner, allow_readonly)))
        return false;
    const unsigned char *bytes = (const unsigned char *)value.data;
    for (size_t i = 0; i < value.length;) {
        size_t width;
        if (!bytes[i] || !cui_core_grapheme_decode(bytes + i, value.length - i, &width) ||
            (input.anchor > i && input.anchor < i + width) ||
            (input.cursor > i && input.cursor < i + width))
            return false;
        i += width;
    }
    if (value.length)
        memmove(ui->text_input_value_buffer, value.data, value.length);
    input.value.data = ui->text_input_value_buffer;
    ui->text_input_value = input;
    ui->text_input_value_owner = owner;
    ui->text_input_value_focus_generation = ui->focus_generation;
    ui->text_input_value_replaceable = replaceable;
    return true;
}
bool cui_publish_text_input_value_v1(cui_context *ui, cui_id owner, cui_text_input_value_v1 input) {
    return cui_core_publish_text_value(ui, owner, &input, false, true);
}
bool cui_core_publish_focused_text(cui_context *ui, cui_id owner, cui_text_input_value_v1 input) {
    return cui_core_publish_text_value(ui, owner, &input, true, true);
}
bool cui_core_publish_query_text(cui_context *ui, cui_id owner,
                                 const cui_text_input_value_v1 *snapshot) {
    size_t painted_rows = 0;
    /* Option activation can republish the query after its paint pass. Keep the
     * current geometry only when it still describes this focused value. */
    if (ui && snapshot && snapshot->value.data && ui->text_input_row_count &&
        ui->text_input_value_owner == owner &&
        ui->text_input_value_focus_generation == ui->focus_generation &&
        ui->text_input_value.value.length == snapshot->value.length &&
        !memcmp(ui->text_input_value.value.data, snapshot->value.data, snapshot->value.length))
        painted_rows = ui->text_input_row_count;
    if (!cui_core_publish_text_value(ui, owner, snapshot, false, true))
        return false;
    ui->text_input_row_count = painted_rows;
    return true;
}
bool cui_core_get_focused_text(const cui_context *ui, cui_text_input_value_v1 *out) {
    if (!ui || !out || ui->in_frame || !ui->semantic_snapshot_ready || ui->error != CUI_OK ||
        ui->focus != ui->text_input_value_owner ||
        ui->text_input_value_focus_generation != ui->focus_generation ||
        !cui_core_public_text_input(cui_core_text_input_semantic_ex(ui, ui->focus, true)))
        return false;
    *out = ui->text_input_value;
    return true;
}
bool cui_get_text_input_value_v1(const cui_context *ui, cui_text_input_value_v1 *out) {
    cui_text_input_state state;
    return cui_get_text_input_config(ui, &state) && state.owner == ui->text_input_value_owner &&
           cui_core_get_focused_text(ui, out);
}
bool cui_core_focused_text_can_replace(const cui_context *ui) {
    cui_text_input_value_v1 input;
    return ui && ui->text_input_value_replaceable && cui_get_text_input_value_v1(ui, &input);
}
void cui_core_track_text_input_row(cui_context *ui, cui_id owner, cui_core_text_input_row row) {
    const size_t projection_limit = 4096;
    if (!ui || !ui->in_frame || !owner || owner != ui->text_input_value_owner ||
        owner != ui->focus || ui->text_input_value.value.length > projection_limit ||
        ui->text_input_row_count == CUI_FOCUSED_TEXT_MAX_LINES ||
        (ui->text_input_row_count &&
         row.start < ui->text_input_rows[ui->text_input_row_count - 1].next) ||
        (!row.geometry && !cui_has_text_geometry_line(ui)))
        return;
    if (ui->prepainting) {
        if (row.band.h <= 0 || !cui_core_prepaint_rect(row.band))
            return;
        row.anchor = SIZE_MAX;
    } else {
        if (!cui_frame_paint_enabled(ui) || !ui->depth || ui->overflow_depth ||
            !ui->opened[ui->depth - 1] || cui_core_inert(ui))
            return;
        row.anchor = ui->node_stack[ui->depth - 1];
    }
    const cui_str value = ui->text_input_value.value;
    cui_text_line_source *source = &row.source;
    if (!source->paragraph.data || row.next > value.length || row.start >= row.next ||
        source->byte_start > row.start || source->byte_end <= source->byte_start ||
        source->byte_end > source->paragraph.length ||
        source->byte_end - source->byte_start > row.next - row.start ||
        (row.geometry &&
         (!row.geometry->ops || row.geometry->byte_length != source->paragraph.length)))
        return;
    const size_t base = row.start - source->byte_start;
    if (source->paragraph.length > value.length - base ||
        memcmp(source->paragraph.data, value.data + base, source->paragraph.length))
        return;
    if (ui->text_input_row_count == ui->text_input_row_capacity) {
        const size_t capacity = ui->text_input_row_capacity ? ui->text_input_row_capacity * 2 : 4;
        const size_t extra = (capacity - ui->text_input_row_capacity) * sizeof(row);
        if (extra > ui->config.resource_bytes - ui->resource_bytes)
            return;
        cui_core_text_input_row *rows = realloc(ui->text_input_rows, capacity * sizeof(row));
        if (!rows)
            return;
        ui->text_input_rows = rows;
        ui->text_input_row_capacity = capacity;
        ui->resource_bytes += extra;
    }
    source->paragraph.data = value.data + base;
    ui->text_input_rows[ui->text_input_row_count++] = row;
}

static cui_rect cui_core_text_input_row_band(const cui_context *ui, size_t index) {
    const cui_core_box_node *node = &ui->nodes[index];
    Clay_ElementData element = Clay_GetElementData((Clay_ElementId){.id = node->clay_id});
    const Clay_BoundingBox b = element.boundingBox;
    const cui_rect band = {b.x, b.y, b.width, b.height};
    if (!element.found || !cui_core_prepaint_rect(band))
        return (cui_rect){0};
    float top = 0, bottom = ui->config.height;
    for (size_t i = node->parent; i != SIZE_MAX; i = ui->nodes[i].parent) {
        const cui_core_box_node *parent = &ui->nodes[i];
        if (!parent->clip)
            continue;
        Clay_ElementData clip = Clay_GetElementData((Clay_ElementId){.id = parent->clay_id});
        if (!clip.found)
            return (cui_rect){0};
        top = fmaxf(top, clip.boundingBox.y);
        bottom = fminf(bottom, clip.boundingBox.y + clip.boundingBox.height);
    }
    return band.y < bottom && band.y + band.h > top ? band : (cui_rect){0};
}

const cui_core_text_input_row *cui_core_text_input_rows(cui_context *ui, size_t *count) {
    cui_text_input_value_v1 value;
    if (!ui || !count || ui->in_frame || ui->ambiguous_box_ids || !ui->text_input_row_count ||
        !cui_core_get_focused_text(ui, &value))
        return NULL;
    cui_core_select_context(ui);
    for (size_t i = 0; i < ui->text_input_row_count; ++i) {
        cui_core_text_input_row *row = &ui->text_input_rows[i];
        if (row->anchor != SIZE_MAX) {
            row->band = cui_core_text_input_row_band(ui, row->anchor);
            row->anchor = SIZE_MAX;
        }
    }
    *count = ui->text_input_row_count;
    return ui->text_input_rows;
}
size_t *cui_core_text_input_line_buffer(cui_context *ui, cui_id owner, cui_str text, size_t count) {
    if (!ui->in_frame || !owner || owner != ui->text_input_value_owner || owner != ui->focus)
        return NULL;
    ui->text_input_line_count = 0;
    cui_str value = ui->text_input_value.value;
    if (!count || count > CUI_FOCUSED_TEXT_MAX_LINES || value.length != text.length ||
        (text.length && (!text.data || memcmp(text.data, value.data, text.length))))
        return NULL;
    if (count > ui->text_input_line_capacity) {
        size_t extra = (count - ui->text_input_line_capacity) * sizeof(*ui->text_input_lines);
        if (extra > ui->config.resource_bytes - ui->resource_bytes)
            return NULL;
        size_t *lines = realloc(ui->text_input_lines, count * sizeof(*lines));
        if (!lines)
            return NULL;
        ui->text_input_lines = lines;
        ui->text_input_line_capacity = count;
        ui->resource_bytes += extra;
    }
    ui->text_input_line_count = count;
    return ui->text_input_lines;
}
static bool cui_core_text_input_line_starts(const cui_context *ui, const size_t **starts,
                                            size_t *count, bool allow_readonly) {
    cui_text_input_value_v1 value;
    if (!starts || !count ||
        !(allow_readonly ? cui_core_get_focused_text(ui, &value)
                         : cui_get_text_input_value_v1(ui, &value)) ||
        !ui->text_input_line_count)
        return false;
    *starts = ui->text_input_lines;
    *count = ui->text_input_line_count;
    return true;
}
bool cui_get_text_input_line_starts_v1(const cui_context *ui, const size_t **starts,
                                       size_t *count) {
    return cui_core_text_input_line_starts(ui, starts, count, false);
}
bool cui_core_focused_text_line_starts(const cui_context *ui, const size_t **starts,
                                       size_t *count) {
    return cui_core_text_input_line_starts(ui, starts, count, true);
}
static bool cui_core_selection_boundary(cui_str value, size_t offset) {
    size_t previous, next;
    bool boundary;
    return offset == 0 || offset == value.length ||
           (cui_core_grapheme_scan(value, offset, &previous, &next, &boundary, 0, true) &&
            boundary);
}
bool cui_queue_text_input_selection_v1(cui_context *ui, uint64_t generation, cui_id owner,
                                       size_t anchor, size_t cursor) {
    cui_text_input_value_v1 value;
    cui_text_input_state input;
    if (!owner || !cui_get_text_input_config(ui, &input) || owner != input.owner ||
        generation != input.generation || !cui_get_text_input_value_v1(ui, &value) ||
        !cui_core_selection_boundary(value.value, anchor) ||
        !cui_core_selection_boundary(value.value, cursor))
        return false;
    cui_event request = {.type = CUI_EVENT_TEXT_SELECTION,
                         .text_data = value.value.data,
                         .text_length = value.value.length,
                         .composition_target = owner,
                         .composition_anchor = anchor,
                         .composition_cursor = cursor};
    if (!cui_core_queue_event(ui, request, NULL, (cui_str){0}, CUI_ACCESSIBILITY_SCROLL_NEAREST))
        return false;
    cui_core_tag_queued_text(ui);
    return true;
}
static bool cui_core_queue_text_replace(cui_context *ui, uint64_t generation, cui_id owner,
                                        size_t start, size_t end, cui_str replacement,
                                        cui_event_type type) {
    cui_text_input_value_v1 current;
    cui_text_input_state input;
    if (!owner || !cui_get_text_input_config(ui, &input) || owner != input.owner ||
        generation != input.generation || !ui->text_input_value_replaceable ||
        !cui_get_text_input_value_v1(ui, &current) || (replacement.length && !replacement.data))
        return false;
    const bool range = type != CUI_EVENT_TEXT_REPLACE;
    if (range && (start > end || end > current.value.length ||
                  !cui_core_selection_boundary(current.value, start) ||
                  !cui_core_selection_boundary(current.value, end)))
        return false;
    const unsigned char *bytes = (const unsigned char *)replacement.data;
    for (size_t i = 0; i < replacement.length;) {
        size_t width;
        if (!bytes[i] || !cui_core_grapheme_decode(bytes + i, replacement.length - i, &width))
            return false;
        i += width;
    }
    cui_event request = {.type = type,
                         .text_data = current.value.data,
                         .text_length = current.value.length,
                         .composition_target = owner,
                         .composition_anchor = range ? start : current.value.length,
                         .composition_cursor = range ? end : 0};
    if (!cui_core_queue_event(ui, request, NULL, replacement, CUI_ACCESSIBILITY_SCROLL_NEAREST))
        return false;
    cui_core_tag_queued_text(ui);
    return true;
}
bool cui_queue_accessibility_text_replace_v1(cui_context *ui, uint64_t generation, cui_id owner,
                                             cui_str replacement) {
    return cui_core_queue_text_replace(ui, generation, owner, 0, 0, replacement,
                                       CUI_EVENT_TEXT_REPLACE);
}
bool cui_queue_accessibility_text_replace_range_v1(cui_context *ui, uint64_t generation,
                                                   cui_id owner, size_t start, size_t end,
                                                   cui_str replacement) {
    return cui_core_queue_text_replace(ui, generation, owner, start, end, replacement,
                                       CUI_EVENT_TEXT_RANGE_REPLACE);
}
bool cui_queue_accessibility_text_clipboard_v1(cui_context *ui, uint64_t generation, cui_id owner,
                                               cui_event_type operation, size_t start, size_t end) {
    if (!cui_core_text_clipboard_event(operation) ||
        (operation == CUI_EVENT_TEXT_PASTE && start != end))
        return false;
    return cui_core_queue_text_replace(ui, generation, owner, start, end, (cui_str){0}, operation);
}
void cui_set_text_input_rect(cui_context *ui, cui_id owner, cui_rect bounds) {
    if (!cui_core_mutation(ui))
        return;
    if (!ui || !owner || !isfinite(bounds.x) || !isfinite(bounds.y) || !isfinite(bounds.w) ||
        !isfinite(bounds.h) || bounds.w < 0 || bounds.h < 0)
        return;
    ui->text_input_owner = owner;
    ui->text_input_bounds = bounds;
    ui->text_geometry_ime_owner = 0;
}
bool cui_set_text_input_geometry_rect(cui_context *ui, cui_id owner, cui_id caret, float height) {
    if (!cui_core_mutation(ui))
        return false;
    if (!ui || !ui->in_frame || !owner || !caret || !isfinite(height) || height < 0)
        return false;
    /* Focus can transfer after an earlier text control painted in this frame.
     * Replace only our private retained destination, preserving generic tracking
     * alias checks and the previous owner on failure. */
    size_t previous = ui->bounds_track_count;
    for (size_t i = 0; i < ui->bounds_track_count; ++i) {
        cui_core_bounds_track track = ui->bounds_tracks[i];
        if (track.retained == &ui->text_geometry_ime_bounds)
            previous = i;
        else if (track.id == caret) {
            cui_core_fail(ui, CUI_ERROR_DUPLICATE_ID);
            return false;
        }
    }
    if (previous < ui->bounds_track_count)
        ui->bounds_tracks[previous].id = caret;
    else if (!cui_track_bounds(ui, caret, &ui->text_geometry_ime_bounds))
        return false;
    ui->text_input_owner = owner;
    ui->text_geometry_ime_owner = owner;
    ui->text_geometry_ime_height = height;
    return true;
}
bool cui_text_input_rect(const cui_context *ui, cui_rect *out) {
    if (!ui || !out || !ui->focus)
        return false;
    cui_id owner = ui->focus;
    if (!ui->in_frame && ui->text_input_focus == ui->focus && ui->text_input_state.owner)
        owner = ui->text_input_state.owner;
    if (owner != ui->text_input_owner)
        return false;
    if (ui->text_geometry_ime_owner == owner && !ui->in_frame) {
        cui_rect bounds = ui->text_geometry_ime_bounds;
        cui_rect result = {bounds.x, bounds.y - (ui->text_geometry_ime_height - bounds.h) * .5f, 1,
                           ui->text_geometry_ime_height};
        if (!isfinite(result.x) || !isfinite(result.y) || !isfinite(result.h))
            return false;
        *out = result;
    } else
        *out = ui->text_input_bounds;
    return true;
}

void cui_set_diagnostic_callback(cui_context *ui, cui_diagnostic_fn callback, void *user) {
    if (!ui || !cui_core_mutation(ui))
        return;
    ui->diagnostic_callback = callback;
    ui->diagnostic_user = user;
}
bool cui_first_diagnostic(const cui_context *ui, cui_diagnostic *out) {
    if (!ui || !out || ui->first_diagnostic.error == CUI_OK)
        return false;
    *out = ui->first_diagnostic;
    return true;
}
bool cui_latest_diagnostic(const cui_context *ui, cui_diagnostic *out) {
    if (!ui || !out || ui->latest_diagnostic.error == CUI_OK)
        return false;
    *out = ui->latest_diagnostic;
    return true;
}
void cui_set_layout_debug(cui_context *ui, bool enabled) {
    if (!ui || !cui_core_mutation(ui))
        return;
    ui->layout_debug = enabled;
    ui->layout_debug_ready = false;
}
/* Locale-independent JSON numbers without changing process locale. */
static void cui_core_debug_number(char out[48], float value) {
    if (!isfinite(value)) {
        snprintf(out, 48, "%s", "null");
        return;
    }
    snprintf(out, 48, "%.9g", (double)value);
    const char *decimal = localeconv()->decimal_point;
    if (decimal && decimal[0] && strcmp(decimal, ".")) {
        char *point = strstr(out, decimal);
        if (point) {
            size_t length = strlen(decimal);
            *point = '.';
            memmove(point + 1, point + length, strlen(point + length) + 1);
        }
    }
}
bool cui_debug_layout_export(cui_context *ui, cui_debug_layout_format format, char *buffer,
                             size_t capacity, size_t *required) {
    if (!ui || !required || ui->in_frame || !ui->layout_debug_ready ||
        (format != CUI_DEBUG_LAYOUT_TEXT && format != CUI_DEBUG_LAYOUT_JSON) ||
        (!buffer && capacity))
        return false;
    size_t total = 0;
    /* First pass measures so capacity failure leaves every buffer byte untouched. */
    for (unsigned pass = 0; pass < 2; ++pass) {
        size_t offset = 0;
        const char *head =
            format == CUI_DEBUG_LAYOUT_JSON ? "{\"boxes\":[\n" : "CUI layout boxes\n";
        size_t length = strlen(head);
        if (pass)
            memcpy(buffer + offset, head, length);
        offset += length;
        for (size_t i = 0; i < ui->node_count; ++i) {
            const cui_core_box_node *n = &ui->nodes[i];
            const cui_core_geometry *g = &ui->geometry[i];
            char numbers[12][48], row[1400];
            float values[] = {g->bounds.x,
                              g->bounds.y,
                              g->bounds.w,
                              g->bounds.h,
                              g->clip.x,
                              g->clip.y,
                              g->clip.w,
                              g->clip.h,
                              n->requested_width,
                              n->requested_height,
                              n->requested_max_width,
                              n->requested_max_height};
            for (size_t k = 0; k < 12; ++k)
                cui_core_debug_number(numbers[k], values[k]);
            int count;
            if (format == CUI_DEBUG_LAYOUT_JSON) {
                char parent[48];
                if (n->parent == SIZE_MAX)
                    snprintf(parent, sizeof parent, "null");
                else
                    snprintf(parent, sizeof parent, "%zu", n->parent);
                count = snprintf(row, sizeof row,
                                 "%s{\"index\":%zu,\"id\":\"%" PRIu64 "\",\"parent\":%s,"
                                 "\"bounds\":[%s,%s,%s,%s],\"clip\":[%s,%s,%s,%s],"
                                 "\"requested\":[%s,%s],\"max\":[%s,%s],"
                                 "\"fixed\":[%s,%s],\"percent\":[%s,%s],"
                                 "\"clips\":%s,\"found\":%s}\n",
                                 i ? "," : "", i, (uint64_t)n->id, parent, numbers[0], numbers[1],
                                 numbers[2], numbers[3], numbers[4], numbers[5], numbers[6],
                                 numbers[7], numbers[8], numbers[9], numbers[10], numbers[11],
                                 n->requested_fixed_width ? "true" : "false",
                                 n->requested_fixed_height ? "true" : "false",
                                 n->requested_width_percent ? "true" : "false",
                                 n->requested_height_percent ? "true" : "false",
                                 n->clip ? "true" : "false", g->found ? "true" : "false");
            } else {
                count = snprintf(
                    row, sizeof row,
                    "box %zu id=%" PRIu64 " parent=%zu bounds=[%s,%s,%s,%s] "
                    "clip=[%s,%s,%s,%s] requested=[%s,%s] max=[%s,%s] "
                    "fixed=[%d,%d] percent=[%d,%d] clips=%d found=%d\n",
                    i, (uint64_t)n->id, n->parent, numbers[0], numbers[1], numbers[2], numbers[3],
                    numbers[4], numbers[5], numbers[6], numbers[7], numbers[8], numbers[9],
                    numbers[10], numbers[11], n->requested_fixed_width, n->requested_fixed_height,
                    n->requested_width_percent, n->requested_height_percent, n->clip, g->found);
            }
            if (count < 0 || (size_t)count >= sizeof row || (size_t)count > SIZE_MAX - offset)
                return false;
            if (pass)
                memcpy(buffer + offset, row, (size_t)count);
            offset += (size_t)count;
        }
        const char *tail = format == CUI_DEBUG_LAYOUT_JSON ? "]}\n" : "";
        length = strlen(tail);
        if (offset > SIZE_MAX - length - 1)
            return false;
        if (pass) {
            memcpy(buffer + offset, tail, length);
            buffer[offset + length] = 0;
        }
        total = offset + length + 1;
        *required = total;
        if (!buffer || capacity < total)
            return false;
    }
    return true;
}
