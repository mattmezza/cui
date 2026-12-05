/* SPDX-License-Identifier: MIT */
#include "cui/cui_message.h"
#include "../base/cui_message_internal.h"
#include "../core/cui_layout_bounds_internal.h"
#include "../core/cui_scroll_reveal_internal.h"
#include "cui/cui_icon.h"
#include "cui/cui_message_events.h"
#include "cui/cui_virtual.h"
#include "cui_scroll_private.h"
#include <float.h>
#include <math.h>
#include <string.h>
/* Shared private Base derivation; no state copy or independent hash recipe. */
cui_id cui_message_private_paint_id(cui_id, size_t);

typedef struct {
    float width;
    bool fits_line;
} cui_message_slot_layout;

static cui_message_slot_layout
cui_message_component_measure_slot(cui_context *ui, cui_message_slot slot, cui_message_style style,
                                   cui_text_style face, float inset) {
    if (slot.width > 0)
        return (cui_message_slot_layout){.width = fminf(style.width, slot.width)};
    if (slot.render)
        return (cui_message_slot_layout){.width = style.width};
    float intrinsic = cui_measure_text_ex(ui, slot.text, style.font_size, face).width + 2 * inset;
    /* When full-line measurement fits, use that same shaping for layout. A
     * separate sum of word widths can round up and wrap the last word. */
    bool fits_line = slot.text.length && intrinsic <= style.width &&
                     !memchr(slot.text.data, '\n', slot.text.length) &&
                     !memchr(slot.text.data, '\r', slot.text.length);
    return (cui_message_slot_layout){fminf(style.width, intrinsic), fits_line};
}

static void cui_message_component_text(cui_context *ui, cui_str text, cui_message_style style,
                                       cui_text_defaults_v2 type, bool fits_line) {
    if (fits_line)
        cui_text_line(ui, text, style.font_size, style.color, type.line_height, type.style);
    else
        cui_text_ex(ui, text, style.font_size, style.color, type.line_height, type.style);
}
static void cui_message_component_space(cui_context *ui, cui_id id, float width, float height) {
    cui_begin_box(
        ui, id,
        (cui_box){.width = width, .height = height, .fixed_width = true, .fixed_height = true});
    cui_end_box(ui);
}
static void cui_message_component_render_slot(cui_context *ui, cui_id id, cui_message_slot slot,
                                              cui_message_style style, cui_text_defaults_v2 type,
                                              float inset, float gap) {
    const cui_message_slot_layout layout =
        cui_message_component_measure_slot(ui, slot, style, type.style, inset);
    float width = layout.width;
    cui_begin_box(ui, id,
                  (cui_box){.row = true,
                            .width = width,
                            .height = slot.height,
                            .gap = 0,
                            .align_y = CUI_ALIGN_CENTER});
    if (inset)
        cui_message_component_space(ui, cui_message_private_paint_id(id, 0), inset, 0);
    cui_begin_box(
        ui, cui_message_private_paint_id(id, 1),
        (cui_box){.row = true,
                  .width = fmaxf(0, width - 2 * inset),
                  .gap = gap,
                  .align_y = CUI_ALIGN_CENTER,
                  .align_x = style.alignment == CUI_MESSAGE_END ? CUI_ALIGN_END : CUI_ALIGN_START});
    style.width = fmaxf(0, width - 2 * inset);
    if (slot.render)
        slot.render(ui, cui_message_private_paint_id(id, 2), slot.user, style);
    else if (slot.text.length)
        cui_message_component_text(ui, slot.text, style, type, layout.fits_line);
    cui_end_box(ui);
    if (inset)
        cui_message_component_space(ui, cui_message_private_paint_id(id, 3), inset, 0);
    cui_end_box(ui);
}
static void cui_message_component_avatar(cui_context *ui, cui_id id, const cui_theme *t,
                                         cui_message_slot slot, cui_message_style style,
                                         cui_text_defaults_v2 type) {
    float width = fmaxf(32, slot.width);
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .height = slot.height,
                            .row = true,
                            .align_x = CUI_ALIGN_CENTER,
                            .align_y = CUI_ALIGN_CENTER,
                            .clip = true,
                            .radius = 100000,
                            .background = t->surface});
    style.width = width;
    if (slot.render)
        slot.render(ui, cui_message_private_paint_id(id, 0), slot.user, style);
    else if (slot.text.length)
        cui_text_ex(ui, slot.text, style.font_size, style.color, type.line_height, type.style);
    cui_end_box(ui);
}
bool cui_message(cui_context *ui, cui_id id, const cui_theme *t, cui_message_options o) {
    cui_message_plan p;
    if (!ui || !id || !t || !cui_base_message(o, &p))
        return false;
    const cui_text_defaults_v2 type = cui_get_text_defaults_v2(ui);
    const float font = type.font_size > 0 ? type.font_size : t->font_size;
    const cui_color ink = type.fields & CUI_TEXT_DEFAULT_COLOR ? type.color : t->text;
    const cui_message_style ordinary = {p.column_width, font, ink, o.alignment};
    const cui_message_style metadata = {p.column_width, font * (12.f / 14), t->muted, o.alignment};
    cui_align align = o.alignment == CUI_MESSAGE_END ? CUI_ALIGN_END : CUI_ALIGN_START;
    cui_begin_box(ui, id, (cui_box){.width = o.width, .gap = o.stack_gap, .align_x = align});
    if (o.role != CUI_ROLE_NONE) {
        cui_interact(ui, id, o.role, o.name, false, false, 0);
        cui_set_tab_stop(ui, id, false);
    }
    cui_begin_box(ui, cui_message_private_paint_id(id, 0),
                  (cui_box){.width = o.width,
                            .row = true,
                            .gap = o.row_gap,
                            .align_y = CUI_ALIGN_END,
                            .align_x = align});
    if (p.avatar && o.alignment == CUI_MESSAGE_START)
        cui_message_component_avatar(ui, cui_message_private_paint_id(id, 1), t, o.avatar, ordinary,
                                     type);
    cui_begin_box(ui, cui_message_private_paint_id(id, 2),
                  (cui_box){.width = p.column_width, .gap = o.stack_gap, .align_x = align});
    if (p.header)
        cui_message_component_render_slot(ui, cui_message_private_paint_id(id, 3), o.header,
                                          metadata, type, p.header_inset ? 12 : 0, o.metadata_gap);
    cui_begin_box(ui, cui_message_private_paint_id(id, 4),
                  (cui_box){.width = p.column_width, .gap = o.stack_gap, .align_x = align});
    for (size_t i = 0; i < o.body_count; i++) {
        const cui_message_body *body = &o.body[i];
        cui_id child = cui_message_private_paint_id(id, i + 20);
        if (body->typed_bubble) {
            float inset = body->bubble == CUI_BUBBLE_GHOST ? 0 : t->padding;
            const cui_message_slot_layout layout =
                cui_message_component_measure_slot(ui, body->slot, ordinary, type.style, inset);
            float width = layout.width;
            cui_begin_bubble(ui, child, t, body->bubble, width);
            cui_message_style style = ordinary;
            style.width = fmaxf(0, width - 2 * inset);
            if (body->bubble == CUI_BUBBLE_FILLED)
                style.color = t->on_primary;
            if (body->slot.render)
                body->slot.render(ui, cui_message_private_paint_id(child, 0), body->slot.user,
                                  style);
            else if (body->slot.text.length)
                cui_message_component_text(ui, body->slot.text, style, type, layout.fits_line);
            cui_end_bubble(ui);
        } else
            cui_message_component_render_slot(ui, child, body->slot, ordinary, type, 0, 0);
    }
    cui_end_box(ui);
    cui_end_box(ui);
    if (p.avatar && o.alignment == CUI_MESSAGE_END)
        cui_message_component_avatar(ui, cui_message_private_paint_id(id, 1), t, o.avatar, ordinary,
                                     type);
    cui_end_box(ui);
    if (p.footer) {
        cui_begin_box(ui, cui_message_private_paint_id(id, 5),
                      (cui_box){.width = o.width, .row = true, .align_x = align});
        if (p.avatar && o.alignment == CUI_MESSAGE_START)
            cui_message_component_space(ui, cui_message_private_paint_id(id, 6), p.footer_offset,
                                        0);
        cui_message_component_render_slot(ui, cui_message_private_paint_id(id, 7), o.footer,
                                          metadata, type, p.footer_inset ? 12 : 0, o.metadata_gap);
        if (p.avatar && o.alignment == CUI_MESSAGE_END)
            cui_message_component_space(ui, cui_message_private_paint_id(id, 6), p.footer_offset,
                                        0);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    return true;
}
void cui_begin_message_group(cui_context *ui, cui_id id, float width, float gap) {
    if (ui)
        cui_begin_box(ui, id, (cui_box){.width = width, .gap = gap});
}
void cui_end_message_group(cui_context *ui) {
    if (ui)
        cui_end_box(ui);
}
typedef struct {
    cui_message_slot slot;
    cui_message_style style;
    const cui_theme *theme;
    cui_id id;
} cui_message_component_jump;
static void cui_message_component_jump_content(cui_context *ui, void *user) {
    cui_message_component_jump *j = user;
    if (j->slot.render)
        j->slot.render(ui, j->id, j->slot.user, j->style);
    else if (j->slot.text.length)
        cui_text(ui, j->slot.text, j->style.font_size, j->style.color);
    else
        cui_icon_named(ui, j->id, j->theme, cui_string("arrow-down"),
                       (cui_icon_options){.size = CUI_ICON_CUSTOM,
                                          .custom_size = j->style.font_size,
                                          .custom_color = true,
                                          .color = j->style.color});
}
static void cui_message_component_paint_jump(cui_context *ui, cui_id id, const cui_theme *theme,
                                             cui_message_scroller_options o,
                                             const cui_message_scroller_jump_style *style,
                                             cui_size size, bool disabled) {
    float font_size = style->font_size > 0 ? style->font_size : theme->font_size;
    cui_message_component_jump custom = {
        .slot = o.jump_content,
        .theme = theme,
        .style = {size.width, font_size, theme->text, CUI_MESSAGE_START},
        .id = cui_message_private_paint_id(id, 601),
    };
    bool icon_only = !o.jump_content.text.length || o.jump_content.render;
    cui_str icon = style->icon;
    if (o.jump_content.render)
        icon = (cui_str){0};
    else if (icon_only && !icon.length)
        icon = cui_string("arrow-down");
    const cui_id target = cui_message_scroller_jump_id(id);
    (void)cui_set_cursor(ui, target, style->custom_cursor ? style->cursor : CUI_CURSOR_POINTER);
    float extent = fminf(size.width, size.height);
    cui_button_surface_paint_only_v2(
        ui, target, theme, o.jump_content.text,
        (cui_button_options){
            .variant = CUI_BUTTON_DEFAULT,
            .width = size.width,
            .height = size.height,
            .font_size = font_size,
            .icon_size = fminf(font_size, extent),
            .icon = icon,
            .icon_only = icon_only,
            .disabled = disabled,
            .rounding = CUI_BUTTON_ROUNDED_CUSTOM,
            .radius = fminf(extent * .5f, 16384),
            .content = o.jump_content.render ? cui_message_component_jump_content : NULL,
            .content_user = &custom,
        },
        style->surface, NULL);
}
static bool cui_message_component_jump_style_valid(const cui_message_scroller_jump_style *s) {
    return !s || (isfinite(s->font_size) && s->font_size >= 0 && s->font_size <= 4096 &&
                  (!s->icon.length || s->icon.data) &&
                  (!s->custom_cursor ||
                   (s->cursor >= CUI_CURSOR_DEFAULT && s->cursor <= CUI_CURSOR_HELP)) &&
                  s->surface.focus_mode >= CUI_BUTTON_FOCUS_LEGACY &&
                  s->surface.focus_mode <= CUI_BUTTON_FOCUS_OUTER_RING);
}

static void cui_message_begin_bottom_overlay(cui_context *ui, cui_id id, cui_box box,
                                             cui_rect bounds) {
    cui_begin_absolute_box(ui, id, box, bounds);
    cui_core_attach_open_box_bottom(ui);
}

static cui_message_scroller_view cui_message_component_window(const cui_message_scroller_state *s,
                                                              float height, size_t anchor) {
    cui_message_scroller_view view = cui_message_private_view(s, height);
    /* Even if every measured row shrinks, the gaps bound how many rows can
     * enter the clip. Include possible clamp destinations around the anchor. */
    const float gap = truncf((float)s->metrics.row_gap);
    const size_t reach = gap > 0 ? (size_t)fmin(s->count, ceil(height / gap) + 1) : s->count;
    const size_t start = anchor > reach ? anchor - reach : 0;
    const size_t end = anchor + reach < s->count ? anchor + reach : s->count;
    if (start < view.begin) {
        view.begin = start;
        view.before = s->metrics.padding_top + cui_virtual_offset(s->list, start);
    }
    if (end > view.end)
        view.end = end;
    return view;
}

cui_message_scroller_result cui_message_scroller_render_internal(
    cui_context *ui, cui_id id, const cui_theme *t, cui_message_scroller_state *s,
    cui_message_row_render_fn render, void *user, cui_message_scroller_options o,
    const cui_message_scroller_jump_style *jump_style, float height_limit,
    cui_message_flow_rows *flow) {
    cui_message_scroller_result r = {0};
    if (!ui || !t || !s || !render || !cui_message_scroller_validate_options(o) ||
        !cui_message_component_jump_style_valid(jump_style) ||
        (jump_style && (o.jump_width > 4096 || o.jump_height > 4096)))
        return r;
    cui_scrollbar_style scrollbar_skin = o.scrollbar_style ? *o.scrollbar_style : t->scrollbar;
    scrollbar_skin.reduced_motion |= o.reduced_motion;
    o.scrollbar_style = &scrollbar_skin;
    if (isfinite(o.scrollbar_style->thickness) && o.scrollbar_style->thickness > 0)
        o.bar_thickness = o.scrollbar_style->thickness;
    if (o.scrollbar_style->visibility == CUI_SCROLLBAR_HIDDEN)
        o.scrollbar = false;
    else if (o.scrollbar_style->visibility == CUI_SCROLLBAR_VISIBLE ||
             o.scrollbar_style->visibility == CUI_SCROLLBAR_AUTO_HIDE)
        o.scrollbar = true;
    const bool fitting = height_limit > 0;
    const bool projected = flow != NULL;
    r = cui_message_private_scroller(ui, id, s, o, true, fitting);
    if (r.view.end > s->count || !isfinite(o.width) || o.width <= 0 || !isfinite(o.height) ||
        o.height <= 0)
        return r;
    float bar = o.scrollbar ? fminf(o.bar_thickness, o.width * .5f) : 0, width = o.width - bar;
    const float window_height = fitting ? height_limit : o.height;
    const double reading_offset = r.view.scroll - s->metrics.padding_top;
    size_t anchor = s->count;
    if (projected && !r.view.following_tail)
        anchor = cui_virtual_lower_bound(s->list, fmax(0, reading_offset));
    const cui_message_scroller_view mounted =
        projected ? cui_message_component_window(s, window_height, anchor) : r.view;
    cui_scroll_y_window_row *window = NULL;
    if (projected && mounted.end > mounted.begin) {
        window = cui_core_scroll_window_reserve(ui, mounted.end - mounted.begin);
        if (!window)
            return (cui_message_scroller_result){0};
    }
    const size_t pane_start = fitting ? cui_core_scroll_window_cursor(ui) : 0;
    const cui_id viewport = cui_message_private_paint_id(id, 100);
    const cui_id content = cui_message_private_paint_id(id, 101);
    cui_begin_box(ui, id,
                  (cui_box){.width = o.width,
                            .height = fitting ? -1 : o.height,
                            .fixed_width = true,
                            .fixed_height = !fitting,
                            .row = true,
                            .clip = true});
    cui_begin_box(ui, viewport,
                  (cui_box){.width = width,
                            .height = projected ? 1 : o.height,
                            .height_percent = projected,
                            .clip = true,
                            .offset_y = projected ? 0 : (float)(r.view.before - r.view.scroll)});
    if (r.valid && r.view.total > (projected ? 0 : o.height))
        cui_core_mark_scroll_reveal_viewport(ui, id, true);
    if (projected)
        cui_begin_box(ui, content, (cui_box){.width = width});
    for (size_t i = mounted.begin; i < mounted.end; i++) {
        cui_id row = cui_message_private_paint_id(id, (size_t)s->rows[i].key + 200);
        const size_t first_box = projected ? cui_core_scroll_window_cursor(ui) : 0;
        cui_begin_box(ui, row, (cui_box){.width = width});
        if (!projected)
            cui_track_bounds(ui, row, &s->rows[i].bounds);
        cui_begin_box(ui, cui_message_private_paint_id(row, 0),
                      (cui_box){.row = true, .width = width});
        cui_message_component_space(ui, cui_message_private_paint_id(row, 1), o.inset_left, 0);
        float available = fmaxf(0, width - o.inset_left - o.inset_right);
        cui_begin_box(ui, cui_message_private_paint_id(row, 2), (cui_box){.width = available});
        render(ui, cui_message_private_paint_id(row, 3), i, user, available);
        cui_end_box(ui);
        cui_message_component_space(ui, cui_message_private_paint_id(row, 4), o.inset_right, 0);
        cui_end_box(ui);
        s->rows[i].render_gap = i + 1 < s->count ? o.row_gap : 0;
        if (s->rows[i].render_gap)
            cui_message_component_space(ui, cui_message_private_paint_id(row, 5), 0,
                                        s->rows[i].render_gap);
        cui_end_box(ui);
        if (projected)
            window[i - mounted.begin] = (cui_scroll_y_window_row){
                .first_box = first_box, .past_box = cui_core_scroll_window_cursor(ui)};
    }
    s->previous_begin = projected ? 0 : mounted.begin;
    s->previous_end = projected ? 0 : mounted.end;
    if (projected)
        cui_end_box(ui);
    cui_end_box(ui);
    cui_scroll_options scroll = {.width = o.width,
                                 .height = o.height,
                                 .vertical = o.scrollbar,
                                 .bar_thickness = o.bar_thickness,
                                 .content_height = (float)fmin(r.view.total, FLT_MAX),
                                 .wheel_step = o.wheel_step};
    scroll.scrollbar_style = o.scrollbar_style;
    cui_scroll_geometry geometry = {.viewport = {width, o.height},
                                    .maximum_y = (float)fmax(0, r.view.total - o.height)};
    s->scrollbar.y = (float)s->scroll;
    if (o.scrollbar && !projected)
        cui_scrollbar(ui, id, t, &s->scrollbar, geometry, scroll, true);
    cui_track_bounds(ui, id, &s->viewport);
    if (projected || (s->viewport.w > 0 && s->viewport.h > 0)) {
        const float overlay_height = window_height;
        if (o.bottom_fade && s->fade_opacity > 0) {
            float height = fminf(48, overlay_height);
            for (size_t strip = 0; strip < 32; strip++) {
                float y = height * (float)strip / 32, next = height * (float)(strip + 1) / 32;
                cui_color color = o.fade_color;
                color.a = (uint8_t)(color.a * s->fade_opacity * ((float)strip + .5f) / 32);
                const cui_id strip_id = cui_message_private_paint_id(id, strip + 500);
                const cui_box box = {
                    .width = width, .height = next - y, .background = color, .inert = true};
                if (projected)
                    cui_message_begin_bottom_overlay(ui, strip_id, box,
                                                     (cui_rect){0, next - height, width, next - y});
                else
                    cui_begin_portal(ui, strip_id, box,
                                     (cui_rect){s->viewport.x,
                                                s->viewport.y + o.height - height + y, width,
                                                next - y},
                                     2);
                cui_end_box(ui);
            }
        }
        if (o.jump_button && s->jump_opacity > 0) {
            float jump_width = fminf(o.jump_width, width),
                  jump_height = fminf(o.jump_height, overlay_height),
                  bottom = 8 + 8 * s->jump_opacity;
            const float x = (width - jump_width) / 2;
            const cui_id jump_container = cui_message_private_paint_id(id, 600);
            const cui_box box = {.width = jump_width,
                                 .height = jump_height,
                                 .custom_opacity = jump_style != NULL,
                                 .opacity = r.jump_opacity};
            if (projected)
                cui_message_begin_bottom_overlay(ui, jump_container, box,
                                                 (cui_rect){x, -bottom, jump_width, jump_height});
            else
                cui_begin_portal(ui, jump_container, box,
                                 (cui_rect){s->viewport.x + x,
                                            s->viewport.y + o.height - bottom - jump_height,
                                            jump_width, jump_height},
                                 3);
            if (jump_style) {
                cui_message_component_paint_jump(
                    ui, id, t, o, jump_style, (cui_size){jump_width, jump_height}, r.jump_disabled);
            } else {
                cui_theme theme = *t;
                theme.control_height = jump_height;
                theme.radius = 100000;
                theme.surface = t->background;
                theme.border.a = (uint8_t)(theme.border.a * s->jump_opacity);
                theme.text.a = (uint8_t)(theme.text.a * s->jump_opacity);
                theme.background.a = (uint8_t)(theme.background.a * s->jump_opacity);
                cui_message_component_jump jump = {
                    .slot = o.jump_content,
                    .theme = &theme,
                    .style = {jump_width, t->font_size, theme.text, CUI_MESSAGE_START},
                    .id = cui_message_private_paint_id(id, 601)};
                cui_begin_box(
                    ui, cui_message_scroller_jump_id(id),
                    (cui_box){.width = jump_width,
                              .height = jump_height,
                              .fixed_width = true,
                              .fixed_height = true,
                              .radius = 100000,
                              .background = theme.background,
                              .border = cui_focused(ui) == cui_message_scroller_jump_id(id)
                                            ? theme.focus
                                            : theme.border,
                              .border_width = 1,
                              .align_x = CUI_ALIGN_CENTER,
                              .align_y = CUI_ALIGN_CENTER});
                cui_message_component_jump_content(ui, &jump);
                cui_end_box(ui);
            }
            cui_end_box(ui);
        }
    }
    if (projected) {
        scroll.hide_scrollbars = !o.scrollbar;
        *flow = (cui_message_flow_rows){
            .rows = window, .begin = mounted.begin, .count = mounted.end - mounted.begin};
        const bool anchored =
            reading_offset >= 0 && anchor >= mounted.begin && anchor < mounted.end;
        const double unmounted_tail =
            cui_virtual_total(s->list) - cui_virtual_offset(s->list, mounted.end);
        const cui_scroll_y_intrinsic_window metrics = {
            .trailing_extent = fmax(0, unmounted_tail) + o.padding_bottom,
            .anchor_offset =
                anchored ? fmax(0, reading_offset - cui_virtual_offset(s->list, anchor)) : 0,
            .anchor_row = anchored ? anchor - mounted.begin : SIZE_MAX,
            .overdraw = CUI_MESSAGE_OVERDRAW,
        };
        if (!cui_scroll_private_project_y(
                ui, t, &s->scrollbar, scroll,
                (cui_scroll_y_projection){.owner = id,
                                          .semantic_owner = id,
                                          .viewport = viewport,
                                          .content = content,
                                          .offset = &s->scrollbar.y,
                                          .align_end = r.view.following_tail,
                                          .in_flow = true,
                                          .content_height = scroll.content_height,
                                          .content_origin = mounted.before,
                                          .rows = window,
                                          .row_count = flow->count,
                                          .intrinsic_window = flow->count ? &metrics : NULL,
                                          .omit_first_box = pane_start,
                                          .omit_past_box =
                                              fitting ? cui_core_scroll_window_cursor(ui) : 0}))
            r.valid = false;
    }
    cui_end_box(ui);
    return r;
}

cui_message_scroller_result cui_message_scroller_with_jump_style(
    cui_context *ui, cui_id id, const cui_theme *t, cui_message_scroller_state *s,
    cui_message_row_render_fn render, void *user, cui_message_scroller_options options,
    const cui_message_scroller_jump_style *style) {
    return cui_message_scroller_render_internal(ui, id, t, s, render, user, options, style, 0,
                                                NULL);
}

cui_message_scroller_result cui_message_scroller(cui_context *ui, cui_id id, const cui_theme *t,
                                                 cui_message_scroller_state *s,
                                                 cui_message_row_render_fn render, void *user,
                                                 cui_message_scroller_options options) {
    return cui_message_scroller_with_jump_style(ui, id, t, s, render, user, options, NULL);
}

cui_message_scroller_event_result cui_message_scroller_events_with_jump_style(
    cui_context *ui, cui_id id, const cui_theme *theme, cui_message_scroller_state *state,
    cui_message_row_render_fn render, void *user, cui_message_scroller_options options,
    const cui_message_scroller_jump_style *jump_style, cui_message_scroller_handler handler) {
    cui_message_scroller_event_result result = {0};
    if (!ui || !id || !state || !theme || !render || !cui_frame_is_submitting(ui))
        return result;
    double previous, value;
    bool previous_tail, tail;
    cui_message_private_event_snapshot(state, &previous, &previous_tail);
    uint64_t frame = cui_frame_sequence(ui);
    result.control_result = cui_message_scroller_with_jump_style(ui, id, theme, state, render, user,
                                                                 options, jump_style);
    cui_message_private_event_snapshot(state, &value, &tail);
    if (!result.control_result.valid || !isfinite(previous) || !isfinite(value))
        return result;
    result.valid = true;
    result.offset_changed = previous != value;
    result.tail_changed = previous_tail != tail;
    cui_message_offset_change offset_change = {.previous = previous, .value = value};
    cui_message_tail_change tail_change = {.previous = previous_tail, .value = tail};
    if (frame) {
        (void)cui_component_event_init(&offset_change.event, CUI_COMPONENT_EVENT_CHANGE, id,
                                       CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
        offset_change.event.flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
        offset_change.event.frame_sequence = frame;
        tail_change.event = offset_change.event;
        if (result.offset_changed && handler.on_offset_change) {
            result.offset_change_count = 1;
            handler.on_offset_change(handler.user, &offset_change);
        }
        if (result.tail_changed && handler.on_tail_change) {
            result.tail_change_count = 1;
            handler.on_tail_change(handler.user, &tail_change);
        }
    }
    return result;
}

cui_message_scroller_event_result
cui_message_scroller_events(cui_context *ui, cui_id id, const cui_theme *theme,
                            cui_message_scroller_state *state, cui_message_row_render_fn render,
                            void *user, cui_message_scroller_options options,
                            cui_message_scroller_handler handler) {
    return cui_message_scroller_events_with_jump_style(ui, id, theme, state, render, user, options,
                                                       NULL, handler);
}
