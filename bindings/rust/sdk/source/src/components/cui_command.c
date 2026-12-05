/* SPDX-License-Identifier: MIT */
#include "../base/cui_command_events_private.h"
#include "../base/cui_input_list_query_internal.h"
#include "../core/cui_column_width_internal.h"
#include "../core/cui_prepaint_bounds_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui/cui_components.h"
#include "cui/cui_content.h"
#include "cui/cui_icon.h"
#include "cui_input_private.h"
#include "cui_scroll_private.h"
#include "cui_state_backgrounds_internal.h"
#include "cui_text_defaults_internal.h"
#include "cui_text_overflow_internal.h"
#include <math.h>
#include <string.h>
static uint64_t cui_command_hash(cui_str q) {
    uint64_t h = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < q.length; ++i) {
        h ^= (unsigned char)q.data[i];
        h *= UINT64_C(1099511628211);
    }
    return h;
}
cui_id cui_command_input_id(cui_id id) {
    return id ^ UINT64_C(0x8f43ed519a5610fb);
}
cui_id cui_command_list_id(cui_id id) {
    return id ^ UINT64_C(0x46c36d9947ea5a61);
}
cui_id cui_command_row_id(cui_id id, cui_command_index i) {
    return id ^ UINT64_C(0xc8e5cc5217169bed) ^
           ((uint64_t)i.section * UINT64_C(0x9e3779b97f4a7c15)) ^
           ((uint64_t)i.row * UINT64_C(0xbf58476d1ce4e5b9));
}
void cui_command_focus(cui_context *ui, cui_id id, cui_command_options o) {
    cui_focus(ui, o.searchable ? cui_command_input_id(id) : id);
}
static cui_id cui_command_part_id(cui_id owner, uint64_t part) {
    /* Nearby owner IDs must not swap two part IDs through XOR. */
    uint64_t id = owner + part * UINT64_C(0x9e3779b97f4a7c15);
    id = (id ^ (id >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    id = (id ^ (id >> 27)) * UINT64_C(0x94d049bb133111eb);
    id ^= id >> 31;
    return id ? id : 1;
}
cui_id cui_command_search_surface_id(cui_id owner) {
    return cui_command_part_id(owner, 7);
}

bool cui_command_private_style_valid(const cui_command_part_style_v1 *style) {
    const uint32_t mask = CUI_COMMAND_STYLE_BACKGROUND_V1 | CUI_COMMAND_STYLE_BORDER_V1 |
                          CUI_COMMAND_STYLE_CORNERS_V1;
    if (style->fields & ~mask)
        return false;
    const cui_border_edges b = style->border_widths;
    const cui_corner_radii r = style->corners;
    const float widths[] = {b.left, b.right, b.top, b.bottom};
    const float corners[] = {r.top_left, r.top_right, r.bottom_left, r.bottom_right};
    for (size_t i = 0; i < 4; ++i) {
        if ((style->fields & CUI_COMMAND_STYLE_BORDER_V1) && !(widths[i] >= 0 && widths[i] <= 4096))
            return false;
        if ((style->fields & CUI_COMMAND_STYLE_CORNERS_V1) &&
            !(corners[i] >= 0 && corners[i] <= 4096))
            return false;
    }
    return true;
}

static void cui_command_style_box(cui_box *box, const cui_command_part_style_v1 *style,
                                  bool allow_fill) {
    if (!style)
        return;
    if (allow_fill && (style->fields & CUI_COMMAND_STYLE_BACKGROUND_V1))
        box->background = style->background;
    if (style->fields & CUI_COMMAND_STYLE_BORDER_V1) {
        box->custom_border_edges = true;
        box->border_edges = style->border_widths;
        box->border = style->border;
    }
    if (style->fields & CUI_COMMAND_STYLE_CORNERS_V1) {
        box->custom_corners = true;
        box->corner_radii = style->corners;
    }
}
static void cui_command_icon(cui_context *ui, cui_id id, const cui_theme *t, cui_str name,
                             float size, cui_color color) {
    (void)cui_icon_named(
        ui, id, t, name,
        (cui_icon_options){
            .size = CUI_ICON_CUSTOM, .custom_size = size, .custom_color = true, .color = color});
}
static void cui_command_scroll_selection(cui_command_state *s, float viewport, float total) {
    if (s->pending_scroll) {
        if (s->selected < s->row_count) {
            cui_command_row *r = &s->rows[s->selected];
            if (r->offset < s->scroll.y)
                s->scroll.y = r->offset;
            else if (r->offset + r->height > s->scroll.y + viewport)
                s->scroll.y = r->offset + r->height - viewport;
        } else
            s->scroll.y = 0;
        s->pending_scroll = false;
    }
    s->scroll.y = fminf(fmaxf(s->scroll.y, 0), fmaxf(0, total - viewport));
}
static void cui_command_apply_highlight(cui_command_state *s, cui_command_index index) {
    cui_command_index previous;
    if (cui_command_selected(s, &previous) && cui_command_index_equal(index, previous))
        s->pending_scroll = true;
    else if (!cui_command_select(s, index, true, (cui_command_options){0}))
        cui_command_clear_selection(s);
}
static bool cui_command_pending_row_activation(cui_context *ui, cui_command_state *s, cui_id id,
                                               cui_command_row_identity_fn identity) {
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        if (events[i].type != CUI_EVENT_POINTER_UP &&
            events[i].type != CUI_EVENT_ACCESSIBILITY_ACTION)
            continue;
        cui_id target = cui_event_activation(ui, i);
        if (!target)
            continue;
        for (size_t j = 0; j < s->row_count; ++j) {
            const cui_command_row *row = &s->rows[j];
            if (row->item && !row->item->disabled &&
                target == (identity ? identity(row->item) : cui_command_row_id(id, row->index)))
                return true;
        }
    }
    return false;
}

static cui_id cui_command_publish_selection(cui_context *ui, cui_id id, cui_id list,
                                            const cui_command_state *state,
                                            cui_command_row_identity_fn identity, size_t first,
                                            size_t past_end) {
    if (first >= past_end || !cui_command_selected(state, NULL))
        return 0;
    const cui_command_row *selected = &state->rows[state->selected];
    if (!selected->item || selected->item->disabled)
        return 0;
    const cui_id row =
        identity ? identity(selected->item) : cui_command_row_id(id, selected->index);
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    if (past_end > count)
        past_end = count;
    for (size_t i = past_end; i > first; --i) {
        const cui_semantic *option = &nodes[i - 1];
        if (option->id != row || option->role != CUI_ROLE_OPTION ||
            option->details.parent != list || option->disabled)
            continue;
        cui_semantic_details details = option->details;
        details.selected = true;
        cui_set_semantic_details(ui, row, details);
        return row;
    }
    return 0;
}
static void cui_command_link_active_option(cui_context *ui, cui_id owner, cui_id list,
                                           cui_id option) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].id != owner)
            continue;
        cui_semantic_details details = nodes[i].details;
        details.controls = list;
        cui_set_semantic_details(ui, owner, details);
        if (option)
            (void)cui_set_semantic_active_option_v1(ui, owner, option);
        return;
    }
}
typedef struct {
    cui_control_label_type text;
    cui_color color;
    bool scoped_geometry, custom_color;
} cui_command_type;

static cui_command_type cui_command_resolve_type(cui_context *ui, cui_text_defaults_v2 inherited,
                                                 const cui_command_typography_v1 *typography,
                                                 cui_command_text_part_v1 part, float density) {
    const cui_text_defaults_v2 override =
        typography ? typography->parts[part] : (cui_text_defaults_v2){0};
    const cui_text_defaults_v2 defaults = cui_core_merge_text_defaults(inherited, override);
    const bool secondary = part == CUI_COMMAND_TEXT_GROUP_V1 || part == CUI_COMMAND_TEXT_EMPTY_V1;
    const bool heading = part == CUI_COMMAND_TEXT_GROUP_V1;
    const uint32_t tint = secondary ? override.fields : defaults.fields;
    return (cui_command_type){
        .text = cui_control_label_typography(ui, defaults, (heading ? 12 : 14) * density,
                                             (heading ? 16 : 20) * density, true),
        .color = defaults.color,
        .scoped_geometry =
            defaults.font_size > 0 ||
            (defaults.fields & ~(CUI_TEXT_DEFAULT_COLOR | CUI_TEXT_DEFAULT_FONT_SIZE)),
        .custom_color = (tint & CUI_TEXT_DEFAULT_COLOR) != 0,
    };
}

static void cui_command_fit_label(cui_context *ui, cui_id id, cui_str text, float font,
                                  float line_height, float content_height, cui_text_style style,
                                  cui_color color, const cui_text_paint *paint) {
    cui_begin_box(
        ui, 0,
        (cui_box){
            .width = -1, .height = content_height, .align_y = CUI_ALIGN_CENTER, .clip = true});
    if (!text.length || !text.data || memchr(text.data, '\r', text.length) ||
        memchr(text.data, '\n', text.length)) {
        cui_text_ex(ui, text, font, color, line_height, style);
    } else {
        const cui_text_ellipsis_options options = {
            .width = -1, .font_size = font, .color = color, .text_style = style};
        if (paint)
            (void)cui_text_ellipsis_passive_painted(ui, id, text, options, line_height, *paint);
        else
            (void)cui_text_ellipsis_passive(ui, id, text, options, line_height);
    }
    cui_end_box(ui);
}

static bool cui_command_geometry(cui_context *ui, cui_command_state *s, float content,
                                 cui_command_type result, cui_command_type group, float density,
                                 float *out, bool *custom_measure) {
    *custom_measure = false;
    float total = 4 * density;
    for (size_t i = 0; i < s->row_count; ++i) {
        cui_command_row *r = &s->rows[i];
        float h;
        if (r->kind == CUI_COMMAND_ROW_SEPARATOR) {
            h = 9 * density;
        } else if (r->kind == CUI_COMMAND_ROW_HEADING) {
            float line = group.text.line_height;
            if (group.scoped_geometry)
                line = fmaxf(
                    line,
                    cui_measure_text_ex(ui, r->heading, group.text.size, group.text.style).height);
            h = line + 12 * density;
        } else if (r->item->measure) {
            *custom_measure = true;
            h = r->item->measure(content, result.text.size, r->item->content_user);
        } else {
            float measured =
                cui_measure_text_ex(ui, r->item->label, result.text.size, result.text.style).height;
            h = fmaxf(result.text.line_height, measured) + 12 * density;
        }
        if (!isfinite(h) || h <= 0 || h > 1000000)
            return false;
        r->offset = total;
        r->height = h;
        total += h;
        if (!isfinite(total))
            return false;
    }
    total += 4 * density;
    *out = total;
    return true;
}
typedef struct {
    cui_id palette;
    float width, fallback_width;
    bool initial_slots;
} cui_command_width_watch;

static float cui_command_allocated_width(cui_rect bounds, float fallback) {
    /* A width of zero can be the preceding allocation of a collapsed pane.
     * An absent box returns an empty rectangle from cui_bounds. */
    return bounds.w > 0 || bounds.h > 0 ? bounds.w : fallback;
}

static bool cui_command_remeasure_grow_width(const cui_prepaint_info *info, const void *payload,
                                             cui_prepaint_writer *writer) {
    (void)info;
    const cui_command_width_watch *watch = payload;
    cui_rect bounds;
    /* Mandatory list insets can overflow a narrow clip. Compare the palette
     * allocation used to derive the row width, not that of a list descendant. */
    if (cui_core_prepaint_layout_bounds(writer, watch->palette, &bounds) &&
        (watch->initial_slots ||
         fabsf(cui_command_allocated_width(bounds, watch->fallback_width) - watch->width) >= .01f))
        cui_prepaint_request_frame(writer);
    return true;
}
static cui_component_event_metadata cui_command_styled_events_frame(cui_context *ui, cui_id id) {
    cui_component_event_metadata event = {0};
    (void)cui_component_event_init(&event, CUI_COMPONENT_EVENT_CHANGE, id,
                                   CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
    event.frame_sequence = cui_frame_sequence(ui);
    if (event.frame_sequence)
        event.flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
    return event;
}
static void cui_command_styled_events_cause(cui_command_events_private_observer *observer,
                                            cui_component_event_metadata cause) {
    if (observer) {
        observer->cause = cause;
        observer->has_cause = true;
        observer->suppress = !(cause.flags & CUI_COMPONENT_EVENT_HAS_FRAME);
    }
}
static cui_component_event_metadata cui_command_styled_events_row(cui_context *ui, cui_id id,
                                                                  cui_id row) {
    cui_component_event_metadata cause = cui_command_styled_events_frame(ui, id);
    size_t count = 0, matches = 0;
    (void)cui_frame_events(ui, &count);
    cui_activation_snapshot snapshot = {0};
    for (size_t i = 0; i < count; ++i)
        if (cui_event_accepted_activation(ui, i) == row) {
            if (++matches == 1)
                (void)cui_event_activation_snapshot(ui, i, &snapshot);
        }
    if (matches == 1 &&
        cui_component_event_from_activation(&cause, CUI_COMPONENT_EVENT_ACTIVATE, &snapshot))
        cause.target = id;
    return cause;
}
static bool cui_command_draw_binding(cui_context *ui, cui_id hint, cui_id focus,
                                     const cui_theme *theme, const cui_command_row *row,
                                     const cui_command_action_host_v1 *host,
                                     cui_command_row_binding_fn row_binding) {
    if (row->item->content)
        return false;
    cui_kbd_stroke stroke;
    if (row_binding) {
        cui_kbd_options options = {0};
        return row_binding(row->item, &stroke, &options) &&
               cui_kbd_ex(ui, hint, theme, stroke, options);
    }
    if (!host || !host->bindings.lookup)
        return false;
    cui_id action = cui_command_host_action(host, row->index, row->item);
    if (!action)
        return false;
    const cui_kbd_binding_query scoped = {action, CUI_KBD_BINDING_FOCUS, focus};
    const cui_kbd_binding_query global = {action, CUI_KBD_BINDING_GLOBAL, 0};
    return (cui_kbd_binding_stroke(host->bindings, scoped, &stroke) ||
            cui_kbd_binding_stroke(host->bindings, global, &stroke)) &&
           cui_kbd_ex(ui, hint, theme, stroke, (cui_kbd_options){.mac_symbols = host->mac_symbols});
}
static bool cui_command_styled_events_common(cui_context *ui, cui_id id, const cui_theme *t,
                                             cui_command_state *s, const cui_command_entry *entries,
                                             size_t n, cui_command_options o,
                                             cui_command_events_private_observer *observer,
                                             cui_command_row_identity_fn row_identity,
                                             cui_command_row_binding_fn row_binding,
                                             cui_command_render_policy policy) {

    if (!ui || !id || !t || !s || !s->query || !isfinite(o.width) || !isfinite(o.max_height) ||
        o.max_height <= 0 || o.width == 0)
        return false;
    cui_str q = cui_edit_get_text(s->query);
    uint64_t hash = cui_command_hash(q);
    bool changed = s->initialized && hash != s->query_hash && !policy.silent_query_sync;
    bool grow_width = o.width < 0;
    cui_id list = cui_command_list_id(id);
    cui_command_index previous_selection = {0};
    float previous_bottom_in_view = 0;
    if (grow_width && !changed && s->initialized && s->rows && s->selected < s->row_count &&
        s->selected < s->capacity) {
        const cui_command_row *row = &s->rows[s->selected];
        if (row->height > 0 && row->offset >= s->scroll.y) {
            previous_bottom_in_view = row->offset - s->scroll.y + row->height;
            previous_selection = row->index;
        }
    }
    if (!cui_command_events_private_rebuild(s, entries, n, q, changed, o, observer))
        return false;
    s->query_hash = hash;
    float density = t->font_size / 16;
    if (!isfinite(density) || density <= 0)
        return false;
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const cui_command_type query_type = cui_command_resolve_type(
        ui, defaults, policy.typography, CUI_COMMAND_TEXT_SEARCH_V1, density);
    const cui_command_type result_type = cui_command_resolve_type(
        ui, defaults, policy.typography, CUI_COMMAND_TEXT_RESULT_V1, density);
    const cui_command_type group_type = cui_command_resolve_type(
        ui, defaults, policy.typography, CUI_COMMAND_TEXT_GROUP_V1, density);
    const cui_command_type empty_type = cui_command_resolve_type(
        ui, defaults, policy.typography, CUI_COMMAND_TEXT_EMPTY_V1, density);
    const cui_input_options query_options = {
        .width = -1,
        .placeholder =
            o.placeholder.length ? o.placeholder : cui_string("Type a command or search..."),
        .disabled = o.disabled,
        .clipboard = o.clipboard,
        .no_appearance = true,
        .delegate_up_down = true,
        .custom_padding = true,
        .hide_focus_ring = true};
    cui_input_presentation query = {.style = query_type.text.style,
                                    .foreground =
                                        query_type.custom_color ? query_type.color : t->text};
    if (o.searchable) {
        if (!cui_input_measure(query_options, t->font_size, &query.metrics))
            return false;
        query.metrics.font_size = query_type.text.size;
        query.metrics.line_height = query_type.text.line_height;
        query.metrics.height =
            fmaxf(query.metrics.height, query_type.text.line_height + 12 * density);
    }
    float inset = truncf(4 * density);
    cui_box frame = {.width = o.width,
                     .padding = o.bordered ? 1 : 0,
                     .inert = o.disabled,
                     .clip = true,
                     .background = t->popover,
                     .border = t->border,
                     .border_width = o.bordered ? 1 : 0,
                     .radius = o.bordered ? t->radius_lg : 0};
    cui_command_style_box(&frame, policy.frame_style, true);
    if (frame.custom_border_edges) {
        frame.custom_padding = true;
        frame.padding_edges = frame.border_edges;
    }
    const float frame_border =
        frame.custom_padding ? truncf(frame.padding_edges.left) + truncf(frame.padding_edges.right)
                             : 2 * frame.padding;
    float parent_width = 0;
    /* A definite column can have zero content width when its padding fills it. */
    bool definite_width = grow_width && cui_core_query_column_inner_width(ui, &parent_width);
    float fallback_width = 380 * density;
    const bool unresolved_width = grow_width && !definite_width;
    const cui_rect previous = unresolved_width ? cui_bounds(ui, id) : (cui_rect){0};
    const bool slot_width_known = !unresolved_width || previous.w > 0 || previous.h > 0;
    float width = definite_width ? parent_width
                  : grow_width   ? cui_command_allocated_width(previous, fallback_width)
                                 : o.width;
    const float frame_inner_width = fmaxf(0, width - frame_border);
    const float frame_slot_width = slot_width_known ? frame_inner_width : -1;
    cui_scroll_options scroll = {.width = fmaxf(1, frame_inner_width),
                                 .height = o.max_height,
                                 .vertical = true,
                                 .disabled = o.disabled};
    float content =
        fmaxf(0, cui_scroll_layout(cui_scroll_resolve(t, scroll)).viewport.width - 2 * inset);
    const cui_str empty_message =
        o.empty_message.length ? o.empty_message : cui_string("No results found.");
    const float empty_line_height = empty_type.scoped_geometry ? empty_type.text.line_height : 0;
    float empty_height = fmaxf(76 * density, empty_type.text.line_height + 2 * inset);
    if (policy.empty_slot_height > 0)
        empty_height = fmaxf(empty_height, policy.empty_slot_height + 2 * inset);
    const bool fit_empty_text = policy.typography &&
                                policy.typography->parts[CUI_COMMAND_TEXT_EMPTY_V1].fields &&
                                !o.empty && !policy.empty_slot;
    if (fit_empty_text && content > 0) {
        float wrapped;
        if (cui_core_measure_wrapped_text_height(ui, empty_message, empty_type.text.size,
                                                 empty_line_height, empty_type.text.style, content,
                                                 &wrapped))
            empty_height = fmaxf(empty_height, wrapped + 2 * inset);
    }
    float total;
    bool custom_measure;
    if (!cui_command_geometry(ui, s, content, result_type, group_type, density, &total,
                              &custom_measure))
        return false;
    float viewport = s->row_count ? fminf(total, o.max_height)
                     : s->loading ? 8 * density
                                  : empty_height;
    if (viewport > o.max_height)
        viewport = o.max_height;
    /* A selected row can move outside the virtual slice when custom heights
     * are recalculated. Preserve its visibility if it was fully in view. */
    if (custom_measure && previous_bottom_in_view > 0 && s->selected < s->row_count &&
        cui_command_index_equal(s->rows[s->selected].index, previous_selection) &&
        previous_bottom_in_view <= cui_bounds(ui, list).h)
        s->pending_scroll = true;
    cui_command_scroll_selection(s, viewport, total);
    if (!cui_begin_focus_scope(ui, id, false))
        return false;
    (void)cui_interact(ui, id, CUI_ROLE_GROUP, o.label, o.disabled, false, 0);
    cui_set_semantic_details(
        ui, id, (cui_semantic_details){.focusable = !o.searchable, .busy = s->loading});
    cui_begin_box(ui, id, frame);
    bool backgrounds_enabled = cui_frame_backgrounds_enabled(ui);
    if (backgrounds_enabled) {
        const cui_background *brush = cui_state_background_for_phase(
            policy.frame_backgrounds,
            o.disabled ? CUI_STATE_BACKGROUND_DISABLED : CUI_STATE_BACKGROUND_NORMAL);
        if (brush)
            (void)cui_set_background(ui, brush);
    }
    const cui_id query_id = cui_command_input_id(id);
    uint64_t painted_query_revision = 0;
    if (policy.replace_search) {
        if (!o.searchable) {
            /* The omitted editor no longer borrows its Core preedit resource. */
            s->input = (cui_input_behavior_state){0};
        }
        cui_id outgoing = o.searchable ? id : query_id;
        if (!o.disabled && cui_focused(ui) == outgoing)
            cui_command_focus(ui, id, o);
    }
    if (policy.render_slot && policy.header_slot)
        policy.render_slot(ui, frame_slot_width, policy.header_slot);
    else if (o.header)
        o.header(ui, t, s, o.header_user);
    if (o.searchable) {
        cui_box search = {.width = -1,
                          .height = query.metrics.height + density,
                          .row = true,
                          .align_y = CUI_ALIGN_CENTER,
                          .border = t->border,
                          .custom_border_edges = true,
                          .border_edges = {.bottom = 1}};
        cui_command_style_box(&search, policy.search_style, true);
        cui_begin_box(ui, cui_command_search_surface_id(id), search);
        if (backgrounds_enabled) {
            const cui_state_background_phase phase = o.disabled ? CUI_STATE_BACKGROUND_DISABLED
                                                     : cui_focused(ui) == query_id
                                                         ? CUI_STATE_BACKGROUND_FOCUSED
                                                         : CUI_STATE_BACKGROUND_NORMAL;
            const cui_background *brush =
                cui_state_background_for_phase(policy.search_backgrounds, phase);
            if (brush)
                (void)cui_set_background(ui, brush);
        }
        cui_begin_box(ui, 0, (cui_box){.width = 12 * density, .height = 1});
        cui_end_box(ui);
        cui_begin_box(
            ui, 0,
            (cui_box){.width = -1, .row = true, .align_y = CUI_ALIGN_CENTER, .gap = 8 * density});
        cui_command_icon(ui, cui_command_part_id(id, 1), t, cui_string("search"), 16 * density,
                         t->muted);
        cui_input_state input = {.behavior = s->input, .scroll_x = s->input_scroll_x};
        cui_input_list_query_edits query_edits = {0};
        cui_input_result result = cui_input_list_query(ui, query_id, t, o.label, s->query, &input,
                                                       query_options, &query, &query_edits);
        s->input = input.behavior;
        s->input_scroll_x = input.scroll_x;
        painted_query_revision = cui_edit_get_state(s->query).revision;
        if (s->loading)
            (void)cui_icon_spinner(
                ui, cui_command_part_id(id, 2), t,
                (cui_icon_options){.size = CUI_ICON_CUSTOM, .custom_size = 16 * density});
        cui_end_box(ui);
        cui_begin_box(ui, 0, (cui_box){.width = 12 * density, .height = 1});
        cui_end_box(ui);
        cui_end_box(ui);
        if (result.changed) {
            cui_component_event_metadata cause = cui_command_styled_events_frame(ui, id);
            if (query_edits.only_host_edit && (cause.flags & CUI_COMPONENT_EVENT_HAS_FRAME)) {
                (void)cui_component_event_set_frame_index(&cause, cause.frame_sequence,
                                                          query_edits.only_host_edit - 1);
                cause.source = CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY;
                cause.flags |= CUI_COMPONENT_EVENT_HAS_SOURCE;
            }
            cui_command_styled_events_cause(observer, cause);
            q = cui_edit_get_text(s->query);
            if (!cui_command_events_private_rebuild(s, entries, n, q, true, o, observer)) {
                cui_end_box(ui);
                cui_end_focus_scope(ui);
                return false;
            }
            s->query_hash = cui_command_hash(q);
            cui_invalidate(ui);
            if (!cui_command_geometry(ui, s, content, result_type, group_type, density, &total,
                                      &custom_measure)) {
                cui_end_box(ui);
                cui_end_focus_scope(ui);
                return false;
            }
            viewport = fminf(s->row_count ? total
                             : s->loading ? 8 * density
                                          : empty_height,
                             o.max_height);
            cui_command_scroll_selection(s, viewport, total);
        }
    }
    if (policy.update_highlight) {
        cui_command_apply_highlight(s, policy.highlight);
        /* Keep the current virtual slice available to a routed row activation.
         * If the activation is rejected, the pending reveal can run on a later frame. */
        if (s->pending_scroll && cui_command_pending_row_activation(ui, s, id, row_identity))
            cui_invalidate(ui);
        else
            cui_command_scroll_selection(s, viewport, total);
    }
    scroll.height = viewport;
    scroll.content_height = s->row_count ? total : viewport;
    bool list_open = unresolved_width
                         ? cui_scroll_private_begin_vertical_grow(ui, list, t, &s->scroll, scroll)
                         : cui_scrollable_begin(ui, list, t, &s->scroll, scroll);
    size_t first_result = 0, past_results = 0, event_count;
    const cui_event *events = cui_frame_events(ui, &event_count);
    if (list_open) {
        /* Renew hover from pointer input. Scrolling or reflow beneath a
         * stationary pointer should leave the highlight where it is. */
        bool pointer_input = false;
        cui_id hovered = s->hovered_row;
        if (!o.disabled && !policy.suppress_hover_highlight)
            for (size_t e = 0; e < event_count; ++e) {
                if (events[e].type == CUI_EVENT_POINTER_LEAVE) {
                    hovered = 0;
                    pointer_input = false;
                } else if ((events[e].type == CUI_EVENT_POINTER_DOWN ||
                            events[e].type == CUI_EVENT_POINTER_UP ||
                            (events[e].type == CUI_EVENT_POINTER_MOVE &&
                             events[e].pointer_type != CUI_POINTER_TOUCH)) &&
                           !cui_event_consumed(ui, e)) {
                    hovered = 0;
                    pointer_input = true;
                }
            }
        (void)cui_set_semantic_role(ui, list, CUI_ROLE_LISTBOX);
        if (!s->row_count && !s->loading) {
            cui_begin_box(ui, 0,
                          (cui_box){.width = -1,
                                    .height = viewport,
                                    .align_x = CUI_ALIGN_CENTER,
                                    .align_y = CUI_ALIGN_CENTER,
                                    .padding = inset});
            if (policy.render_slot && policy.empty_slot) {
                const float viewport_width =
                    cui_scroll_layout(cui_scroll_resolve(t, scroll)).viewport.width;
                const float slot_width =
                    slot_width_known ? fmaxf(0, viewport_width - 2 * inset) : -1;
                policy.render_slot(ui, slot_width, policy.empty_slot);
            } else if (o.empty)
                o.empty(ui, t, s, o.empty_user);
            else
                cui_text_ex(ui, empty_message, empty_type.text.size,
                            empty_type.custom_color ? empty_type.color : t->muted,
                            empty_line_height, empty_type.text.style);
            cui_end_box(ui);
        }
        float gutter_remainder = 0, row_width = -1;
        if (s->row_count) {
            /* Very short viewports can have a thinner track. Custom heights were measured
             * with the gutter at max_height. Keep that row width without enlarging the
             * viewport or track. A spacer preserves fractional widths. */
            float viewport_width = cui_scroll_layout(cui_scroll_resolve(t, scroll)).viewport.width;
            if (custom_measure)
                gutter_remainder = fmaxf(0, viewport_width - 2 * inset - content);
            /* Keep the laid-out width identical to the measured width whenever
             * the viewport is known, including when no content width remains. */
            if (!unresolved_width)
                row_width = fmaxf(0, viewport_width - 2 * inset - gutter_remainder);
            cui_begin_box(ui, 0,
                          (cui_box){.width = -1,
                                    .height = -1,
                                    .row = gutter_remainder > 0,
                                    .custom_padding = true,
                                    .padding_edges = {.left = inset, .right = inset}});
            cui_begin_box(ui, 0, (cui_box){.width = -1, .height = -1});
        }
        size_t position = 0;
        (void)cui_semantics(ui, &first_result);
        for (size_t i = 0; i < s->row_count; ++i) {
            cui_command_row *r = &s->rows[i];
            if (r->item)
                ++position;
            if (r->offset + r->height < s->scroll.y || r->offset > s->scroll.y + viewport)
                continue;
            cui_id row = 0;
            if (r->item)
                row = row_identity ? row_identity(r->item) : cui_command_row_id(id, r->index);
            bool selected = s->selected == i && r->item && !r->item->disabled;
            cui_interaction interaction = {0};
            cui_component_event_metadata row_cause = {0};
            cui_command_index interaction_index = r->index;
            if (r->item) {
                interaction = cui_interact(ui, row, CUI_ROLE_OPTION, r->item->label,
                                           o.disabled || r->item->disabled, selected, 0);
                cui_set_semantic_details(ui, row,
                                         (cui_semantic_details){.pointer_activatable = true,
                                                                .parent = list,
                                                                .pos_in_set = position,
                                                                .set_size = s->matched_count});
                cui_set_tab_stop(ui, row, false);
                if (observer && interaction.activated)
                    row_cause = cui_command_styled_events_row(ui, id, row);
                if (pointer_input && !r->item->disabled && cui_hovered(ui, row)) {
                    hovered = row;
                    if (s->hovered_row != row) {
                        cui_command_styled_events_cause(observer,
                                                        cui_command_styled_events_frame(ui, id));
                        (void)cui_command_events_private_select(s, r->index, false, o, observer);
                    }
                }
                selected = s->selected == i && !r->item->disabled;
            }
            if (r->kind == CUI_COMMAND_ROW_SEPARATOR) {
                cui_begin_absolute_box(ui, row, (cui_box){.align_y = CUI_ALIGN_CENTER},
                                       (cui_rect){0, r->offset, row_width, r->height});
                cui_begin_box(ui, 0, (cui_box){.width = -1, .height = 1, .background = t->border});
                cui_end_box(ui);
                cui_end_box(ui);
                continue;
            }
            cui_box result_box = {.row = true,
                                  .align_y = CUI_ALIGN_CENTER,
                                  .padding = 6 * density,
                                  .radius =
                                      o.bordered ? fmaxf(0, t->radius_lg - inset - 1) : t->radius,
                                  .background = selected ? t->accent : (cui_color){0}};
            if (r->item) {
                cui_command_style_box(&result_box, policy.result_style, !selected);
                if (policy.style_result)
                    cui_command_style_box(&result_box, policy.style_result(r->item), !selected);
            }
            cui_begin_absolute_box(ui, row, result_box,
                                   (cui_rect){0, r->offset, row_width, r->height});
            if (r->item && (policy.result_backgrounds || policy.paint_result)) {
                cui_state_background_phase phase = o.disabled || r->item->disabled
                                                       ? CUI_STATE_BACKGROUND_DISABLED
                                                   : selected ? CUI_STATE_BACKGROUND_SELECTED
                                                              : CUI_STATE_BACKGROUND_NORMAL;
                if (backgrounds_enabled) {
                    const cui_background *brush =
                        cui_state_background_for_phase(policy.result_backgrounds, phase);
                    if (brush)
                        (void)cui_set_background(ui, brush);
                }
                if (policy.paint_result)
                    policy.paint_result(ui, row, r->item, phase);
            }
            cui_begin_box(ui, 0, (cui_box){.width = 2 * density, .height = 1});
            cui_end_box(ui);
            cui_begin_box(
                ui, 0,
                (cui_box){
                    .width = -1, .row = true, .gap = 8 * density, .align_y = CUI_ALIGN_CENTER});
            cui_color color = selected                                  ? t->accent_foreground
                              : r->item && r->item->disabled            ? t->muted
                              : !o.disabled && result_type.custom_color ? result_type.color
                                                                        : t->popover_foreground;
            if (r->kind == CUI_COMMAND_ROW_HEADING)
                cui_command_fit_label(ui, cui_command_part_id(id, 16 + i), r->heading,
                                      group_type.text.size, group_type.text.line_height,
                                      r->height - 12 * density, group_type.text.style,
                                      group_type.custom_color ? group_type.color : t->muted, NULL);
            else if (r->item->content)
                r->item->content(ui, t, s, r->item->content_user);
            else {
                if (r->item->icon.length)
                    cui_command_icon(ui, cui_command_part_id(row, 4), t, r->item->icon,
                                     16 * density, selected ? t->accent_foreground : t->muted);
                const cui_command_result_text_phase phase =
                    o.disabled || r->item->disabled ? CUI_COMMAND_RESULT_TEXT_DISABLED
                    : selected                      ? CUI_COMMAND_RESULT_TEXT_SELECTED
                                                    : CUI_COMMAND_RESULT_TEXT_NORMAL;
                cui_command_fit_label(ui, cui_command_part_id(row, 8), r->item->label,
                                      result_type.text.size, result_type.text.line_height,
                                      r->height - 12 * density, result_type.text.style, color,
                                      policy.result_text[phase]);
            }
            if (r->item) {
                cui_id hint = cui_command_part_id(row, 5);
                cui_str binding = !r->item->content && r->item->action && r->item->binding
                                      ? r->item->binding(r->item->action_user)
                                      : (cui_str){0};
                if (binding.length)
                    cui_kbd(ui, hint, t, binding);
                else if (!cui_command_draw_binding(ui, hint, o.searchable ? query_id : id, t, r,
                                                   observer ? observer->host : NULL, row_binding) &&
                         r->item->checked)
                    cui_command_icon(ui, cui_command_part_id(row, 6), t, cui_string("check"),
                                     12 * density, color);
            }
            cui_end_box(ui);
            cui_begin_box(ui, 0, (cui_box){.width = 2 * density, .height = 1});
            cui_end_box(ui);
            cui_end_box(ui);
            if (interaction.activated && !o.disabled) {
                cui_command_styled_events_cause(observer, row_cause);
                (void)cui_command_events_private_select(s, r->index, false, o, observer);
                cui_command_index confirmed;
                if (observer && cui_command_selected(s, &confirmed) &&
                    !cui_command_index_equal(interaction_index, confirmed)) {
                    observer->cause.flags &= ~CUI_COMPONENT_EVENT_HAS_ACTIVATION;
                    memset(&observer->cause.activation, 0, sizeof observer->cause.activation);
                }
                (void)cui_command_events_private_confirm(s, o, observer);
                cui_command_focus(ui, id, o);
            }
        }
        (void)cui_semantics(ui, &past_results);
        s->hovered_row = o.disabled || policy.suppress_hover_highlight ? 0 : hovered;
        if (s->row_count) {
            cui_end_box(ui);
            if (gutter_remainder > 0) {
                cui_begin_box(ui, 0, (cui_box){.width = gutter_remainder, .height = 1});
                cui_end_box(ui);
            }
            cui_end_box(ui);
        }
        cui_scrollable_end_ex(ui, list, t, &s->scroll, scroll);
        cui_set_semantic_details(
            ui, list,
            (cui_semantic_details){.scrollable = !o.disabled,
                                   .orientation = CUI_ORIENTATION_VERTICAL,
                                   .busy = s->loading,
                                   .scroll_y = s->scroll.y,
                                   .scroll_max_y = fmaxf(0, total - viewport)});
    }
    if (policy.render_slot && policy.footer_slot)
        policy.render_slot(ui, frame_slot_width, policy.footer_slot);
    else if (o.footer)
        o.footer(ui, t, s, o.footer_user);
    const bool mounted_slots =
        policy.render_slot && (policy.header_slot || policy.footer_slot ||
                               (list_open && !s->row_count && !s->loading && policy.empty_slot));
    const bool mounted_empty_text = fit_empty_text && list_open && !s->row_count && !s->loading;
    if (unresolved_width && (custom_measure || mounted_slots || mounted_empty_text)) {
        const cui_command_width_watch watch = {.palette = id,
                                               .width = width,
                                               .fallback_width = fallback_width,
                                               .initial_slots = mounted_slots && !slot_width_known};
        /* Keep the width observation private to the palette and out of flow. */
        cui_begin_absolute_box(ui, cui_command_part_id(id, 3), (cui_box){0},
                               (cui_rect){0, 0, 1, 1});
        (void)cui_set_prepaint(ui,
                               (cui_prepaint_options){.callback = cui_command_remeasure_grow_width,
                                                      .payload = &watch,
                                                      .payload_bytes = sizeof watch,
                                                      .command_budget = 1});
        cui_end_box(ui);
    }
    if (!o.disabled && cui_focus_within(ui, id))
        for (size_t i = 0; i < event_count; ++i) {
            const cui_event *e = &events[i];
            if (cui_event_consumed(ui, i) || e->type != CUI_EVENT_KEY_DOWN || e->modifiers)
                continue;
            if (policy.search_keys_only || policy.replace_search) {
                cui_id target = cui_event_target(ui, i);
                bool palette_target = target == id || target == query_id;
                if ((policy.search_keys_only && !palette_target) ||
                    (policy.replace_search && palette_target))
                    continue;
            }
            cui_component_event_metadata cause = cui_command_styled_events_frame(ui, id);
            if (cause.flags & CUI_COMPONENT_EVENT_HAS_FRAME) {
                (void)cui_component_event_set_frame_index(&cause, cause.frame_sequence, i);
                cause.source = CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
                cause.flags |= CUI_COMPONENT_EVENT_HAS_SOURCE;
            }
            cui_command_styled_events_cause(observer, cause);
            if (e->key == CUI_KEY_UP || e->key == CUI_KEY_DOWN) {
                (void)cui_command_events_private_move(s, e->key == CUI_KEY_DOWN, o, observer);
                (void)cui_consume_event(ui, i);
                cui_invalidate(ui);
            } else if (e->key == CUI_KEY_ENTER) {
                (void)cui_command_events_private_confirm(s, o, observer);
                (void)cui_consume_event(ui, i);
            } else if (e->key == CUI_KEY_ESCAPE) {
                q = cui_edit_get_text(s->query);
                if (o.searchable && q.length) {
                    (void)cui_edit_select(s->query, 0, q.length);
                    (void)cui_edit_insert(s->query, cui_string(""));
                    (void)cui_command_events_private_rebuild(
                        s, entries, n, cui_edit_get_text(s->query), true, o, observer);
                    s->query_hash = cui_command_hash(cui_edit_get_text(s->query));
                    (void)cui_consume_event(ui, i);
                    cui_invalidate(ui);
                } else if (o.on_cancel || (observer && observer->handler.on_cancel)) {
                    cui_command_cancel_request request = {cause};
                    request.event.kind = CUI_COMPONENT_EVENT_REQUEST;
                    if (o.on_cancel)
                        o.on_cancel(o.user);
                    if (observer && !observer->suppress && observer->handler.on_cancel) {
                        if (observer->result.cancel_request_count == SIZE_MAX)
                            observer->result.count_overflow = true;
                        else
                            observer->result.cancel_request_count++;
                        observer->handler.on_cancel(observer->handler.user, &request);
                    }
                }
            }
        }
    /* Confirmation and late keyboard events can both change the final highlight. */
    if (!o.disabled && list_open) {
        const cui_id option = cui_command_publish_selection(ui, id, list, s, row_identity,
                                                            first_result, past_results);
        cui_command_link_active_option(ui, o.searchable ? query_id : id, list, option);
    }
    /* Escape and synchronous handlers can change the painted query. */
    if (o.searchable) {
        cui_base_publish_query_text(ui, query_id, s->query);
        if (painted_query_revision != cui_edit_get_state(s->query).revision)
            cui_invalidate(ui);
    }
    cui_end_box(ui);
    cui_end_focus_scope(ui);
    return true;
}

bool cui_command(cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
                 const cui_command_entry *entries, size_t count, cui_command_options options) {
    return cui_command_styled_events_common(ui, id, theme, state, entries, count, options, NULL,
                                            NULL, NULL, (cui_command_render_policy){0});
}
cui_command_event_result cui_command_events_private_render(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, cui_command_row_identity_fn row_identity,
    cui_command_row_binding_fn row_binding, cui_command_render_policy policy) {
    cui_command_events_private_observer observer = {.target = id, .handler = handler};
    observer.result.control =
        cui_command_styled_events_common(ui, id, theme, state, entries, count, options, &observer,
                                         row_identity, row_binding, policy);
    return observer.result;
}
cui_command_event_result cui_command_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                            cui_command_state *state,
                                            const cui_command_entry *entries, size_t count,
                                            cui_command_options options,
                                            cui_command_event_handler handler) {
    return cui_command_with_actions_v1(ui, id, theme, state, entries, count, options, handler,
                                       NULL);
}
static cui_command_event_result cui_command_render_hosted(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, const cui_command_action_host_v1 *host,
    cui_command_owner_current_fn owner_is_current, cui_command_render_policy policy) {
    cui_command_events_private_observer observer = {
        .target = id, .handler = handler, .host = host, .owner_is_current = owner_is_current};
    observer.result.control = cui_command_styled_events_common(
        ui, id, theme, state, entries, count, options, &observer, NULL, NULL, policy);
    return observer.result;
}
cui_command_event_result cui_command_with_actions_v1(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, const cui_command_action_host_v1 *host) {
    return cui_command_render_hosted(ui, id, theme, state, entries, count, options, handler, host,
                                     NULL, (cui_command_render_policy){0});
}
cui_command_event_result cui_command_with_actions_v2(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, const cui_command_action_host_v2 *host) {
    return cui_command_render_hosted(
        ui, id, theme, state, entries, count, options, handler, host ? &host->actions : NULL,
        host ? host->owner_is_current : NULL, (cui_command_render_policy){0});
}

static cui_command_background_status
cui_command_copy_backgrounds(cui_command_backgrounds brushes, cui_state_background_snapshot *frame,
                             cui_state_background_snapshot *result,
                             cui_command_render_policy *policy) {
    cui_command_background_status status = {
        .frame_rejected_phases = cui_copy_state_backgrounds(
            frame,
            (cui_state_backgrounds){.normal = brushes.frame, .disabled = brushes.frame_disabled}),
        .result_rejected_phases = cui_copy_state_backgrounds(
            result, (cui_state_backgrounds){.normal = brushes.result,
                                            .selected = brushes.result_selected,
                                            .disabled = brushes.result_disabled})};
    if (frame->present)
        policy->frame_backgrounds = frame;
    if (result->present)
        policy->result_backgrounds = result;
    return status;
}

cui_command_event_result cui_command_with_backgrounds_v1(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, const cui_command_action_host_v2 *host,
    cui_command_backgrounds backgrounds, cui_command_background_status *status) {
    cui_command_render_policy policy = {0};
    cui_state_background_snapshot frame, result;
    cui_command_background_status rejected = {0};
    if (ui && cui_frame_backgrounds_enabled(ui))
        rejected = cui_command_copy_backgrounds(backgrounds, &frame, &result, &policy);
    if (status)
        *status = rejected;
    return cui_command_render_hosted(ui, id, theme, state, entries, count, options, handler,
                                     host ? &host->actions : NULL,
                                     host ? host->owner_is_current : NULL, policy);
}

static cui_command_event_result cui_command_render_surfaces(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, const cui_command_action_host_v2 *host,
    const cui_command_surfaces_v1 *surfaces, const cui_text_paint *const *result_text,
    cui_command_surface_status_v1 *status, unsigned *text_status,
    const cui_command_typography_v1 *typography, unsigned *typography_status) {
    cui_command_typography_v1 type = {0};
    unsigned rejected_type = 0;
    if (typography) {
        for (unsigned i = 0; i < CUI_COMMAND_TEXT_PART_COUNT_V1; ++i) {
            const cui_text_defaults_v2 part = typography->parts[i];
            if (cui_core_text_defaults_valid(ui, part))
                type.parts[i] = part;
            else
                rejected_type |= 1u << i;
        }
    }
    if (typography_status)
        *typography_status = rejected_type;
    const cui_command_surfaces_v1 copy = surfaces ? *surfaces : (cui_command_surfaces_v1){0};
    cui_command_surface_status_v1 rejected = {0};
    cui_state_background_snapshot frame, search, result;
    cui_text_paint text_paints[CUI_COMMAND_RESULT_TEXT_DISABLED + 1];
    cui_text_gradient_stop text_stops[CUI_COMMAND_RESULT_TEXT_DISABLED + 1][8];
    cui_command_render_policy policy = {.typography = typography ? &type : NULL};
    const cui_command_part_style_v1 *parts[] = {&copy.frame, &copy.search, &copy.result};
    const cui_command_part_style_v1 **targets[] = {&policy.frame_style, &policy.search_style,
                                                   &policy.result_style};
    for (size_t i = 0; i < sizeof parts / sizeof *parts; ++i) {
        if (!cui_command_private_style_valid(parts[i]))
            rejected.rejected_parts |= 1u << i;
        else if (parts[i]->fields)
            *targets[i] = parts[i];
    }
    if (ui && cui_frame_backgrounds_enabled(ui)) {
        rejected.backgrounds =
            cui_command_copy_backgrounds(copy.backgrounds, &frame, &result, &policy);
        rejected.search_rejected_phases = cui_copy_state_backgrounds(
            &search, (cui_state_backgrounds){.normal = copy.search_normal,
                                             .focused = copy.search_focused,
                                             .disabled = copy.search_disabled});
        if (search.present)
            policy.search_backgrounds = &search;
    }
    if (status)
        *status = rejected;
    unsigned rejected_text = 0;
    if (result_text) {
        for (unsigned i = 0; i <= CUI_COMMAND_RESULT_TEXT_DISABLED; ++i) {
            if (!result_text[i])
                continue;
            cui_text_paint paint = *result_text[i];
            if (!cui_text_paint_valid(paint, false)) {
                rejected_text |= 1u << i;
                continue;
            }
            if (paint.kind == CUI_TEXT_PAINT_LINEAR) {
                memcpy(text_stops[i], paint.stops, paint.stop_count * sizeof(*paint.stops));
                paint.stops = text_stops[i];
            }
            text_paints[i] = paint;
            policy.result_text[i] = &text_paints[i];
        }
    }
    if (text_status)
        *text_status = rejected_text;
    return cui_command_render_hosted(ui, id, theme, state, entries, count, options, handler,
                                     host ? &host->actions : NULL,
                                     host ? host->owner_is_current : NULL, policy);
}

cui_command_event_result cui_command_with_surfaces_v1(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, const cui_command_action_host_v2 *host,
    const cui_command_surfaces_v1 *surfaces, cui_command_surface_status_v1 *status) {
    return cui_command_render_surfaces(ui, id, theme, state, entries, count, options, handler, host,
                                       surfaces, NULL, status, NULL, NULL, NULL);
}

static cui_command_event_result cui_command_render_surface_paint(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, const cui_command_action_host_v2 *host,
    const cui_command_surfaces_v2 *surfaces, cui_command_surface_status_v2 *status,
    const cui_command_typography_v1 *typography, unsigned *typography_status) {
    const cui_text_paint *text[] = {
        [CUI_COMMAND_RESULT_TEXT_NORMAL] = surfaces ? surfaces->result_text : NULL,
        [CUI_COMMAND_RESULT_TEXT_SELECTED] = surfaces ? surfaces->result_selected_text : NULL,
        [CUI_COMMAND_RESULT_TEXT_DISABLED] = surfaces ? surfaces->result_disabled_text : NULL,
    };
    return cui_command_render_surfaces(
        ui, id, theme, state, entries, count, options, handler, host,
        surfaces ? &surfaces->surfaces : NULL, text, status ? &status->surfaces : NULL,
        status ? &status->rejected_text_phases : NULL, typography, typography_status);
}

cui_command_event_result cui_command_with_surfaces_v2(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, const cui_command_action_host_v2 *host,
    const cui_command_surfaces_v2 *surfaces, cui_command_surface_status_v2 *status) {
    return cui_command_render_surface_paint(ui, id, theme, state, entries, count, options, handler,
                                            host, surfaces, status, NULL, NULL);
}

cui_command_event_result cui_command_with_surfaces_v3(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_command_state *state,
    const cui_command_entry *entries, size_t count, cui_command_options options,
    cui_command_event_handler handler, const cui_command_action_host_v2 *host,
    const cui_command_surfaces_v3 *surfaces, cui_command_surface_status_v3 *status) {
    return cui_command_render_surface_paint(
        ui, id, theme, state, entries, count, options, handler, host,
        surfaces ? &surfaces->surfaces : NULL, status ? &status->surfaces : NULL,
        surfaces ? &surfaces->typography : NULL, status ? &status->rejected_text_parts : NULL);
}
