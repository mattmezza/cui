/* SPDX-License-Identifier: MIT */
#include "../core/cui_column_width_internal.h"
#include "../core/cui_scroll_reveal_internal.h"
#include "cui/cui_icon.h"
#include "cui/cui_scroll.h"
#include "cui/cui_tree_events.h"
#include "cui_text_defaults_internal.h"
#include "cui_tree_paint_internal.h"
#include <math.h>
static cui_id cui_tree_style_id(cui_id id, unsigned index) {
    return id ^ (UINT64_C(0x18d9f87aab972b61) + UINT64_C(0x9e3779b97f4a7c15) * index);
}
static bool cui_tree_fit_viewport(cui_context *ui, cui_tree_options *options,
                                  cui_tree_drop_state *drop) {
    if (options->width != -1 || !cui_core_query_column_inner_width(ui, &options->width))
        return true;
    if (options->width > 0)
        return true;
    if (drop)
        *drop = (cui_tree_drop_state){0};
    return false;
}
void cui_tree_paint_internal(cui_context *ui, cui_id id, const cui_theme *t, cui_tree_model *model,
                             cui_tree_state *state, cui_id selected,
                             const cui_tree_selection *multiple, cui_tree_options options,
                             cui_tree_presentation presentation,
                             cui_tree_row_content_predicate has_content, cui_tree_drop_options drop,
                             const cui_tree_drop_target *incoming) {
    float fallback = isfinite(options.row_height) && options.row_height > 0
                         ? fminf(options.row_height, 4096)
                         : 32;
    float height = isfinite(options.height) && options.height > 0 ? options.height : 240;
    float width = isfinite(options.width) && options.width > 0 ? options.width : 320;
    cui_tree_view view =
        cui_tree_viewport(model, state->scroll, height, fallback, options.overscan);
    const bool scrollable = !options.disabled && view.total > height;
    const bool tracking_drop = (drop.state && drop.state->source) || (incoming && incoming->anchor);
    float x = 0;
    if (scrollable && !tracking_drop) {
        float y = state->scroll;
        cui_core_apply_scroll_reveal(ui, id, &x, &y);
        if (y != state->scroll) {
            view = cui_tree_viewport(model, y, height, fallback, options.overscan);
            state->scroll = view.scroll;
        }
    }
    cui_scroll_options bars =
        cui_scroll_resolve(t, (cui_scroll_options){.width = width,
                                                   .height = height,
                                                   .vertical = true,
                                                   .disabled = options.disabled,
                                                   .wheel_step = fallback,
                                                   .scrollbar_style = options.scrollbar_style});
    bool bar_changed =
        cui_base_scrollbar_overlay(ui, id, &x, &state->scroll, (cui_rect){0, 0, width, height},
                                   (cui_size){width, view.total}, bars);
    if (bar_changed)
        view = cui_tree_viewport(model, state->scroll, height, fallback, options.overscan);
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const cui_control_label_type label =
        cui_control_label_typography(ui, defaults, t->font_size, 0, true);
    const cui_control_label_type status =
        cui_control_label_typography(ui, defaults, label.size * .8f, 0, false);
    const float scrollbar_space =
        view.total > height ? width - cui_scroll_layout(bars).viewport.width : 0;
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .height = height,
                            .clip = true,
                            .offset_y = view.before - view.scroll,
                            .background = t->surface,
                            .border = incoming && incoming->anchor == id ? t->focus : t->border,
                            .border_width = incoming && incoming->anchor == id ? 2 : 1,
                            .radius = t->radius});
    if (scrollable && !tracking_drop)
        cui_core_mark_scroll_reveal_viewport(ui, id, true);
    if (multiple)
        cui_tree_submit_multi(ui, id, model, state, multiple, options);
    else
        cui_tree_submit(ui, id, model, state, selected, options);
    cui_tree_submit_drop_targets(ui, id, model, state, options, drop);
    cui_tree_drop_target preview = {0};
    if (!bar_changed) {
        if (incoming && incoming->anchor)
            preview = *incoming;
        else if (drop.state)
            preview = drop.state->preview;
    }
    for (size_t p = view.begin; p < view.end; ++p) {
        size_t index;
        cui_tree_node node;
        float row;
        if (!cui_tree_visible_node(model, p, &index) || !cui_tree_get_node(model, index, &node) ||
            !cui_tree_row_metrics(model, p, fallback, NULL, &row))
            continue;
        cui_id row_id = cui_tree_row_id(id, node.key);
        bool disabled = options.disabled || node.disabled;
        bool active =
            multiple ? cui_tree_selection_contains(multiple, node.key) : selected == node.key;
        bool focused = cui_focused(ui) == row_id;
        bool branch = cui_tree_is_branch(model, index);
        bool expanded = cui_tree_effectively_expanded(model, index);
        bool destination = preview.anchor == node.key;
        cui_border_edges indicator = {0};
        if (destination) {
            if (preview.placement == CUI_TREE_DROP_INTO)
                indicator = (cui_border_edges){2, 2, 2, 2};
            else if (preview.placement == CUI_TREE_DROP_BEFORE)
                indicator.top = 2;
            else
                indicator.bottom = 2;
        }
        cui_color color = disabled ? t->muted : active ? t->on_primary : t->text;
        cui_begin_box(ui, row_id,
                      (cui_box){.width = width,
                                .height = row,
                                .row = true,
                                .clip = row != fallback,
                                .align_y = row == fallback ? CUI_ALIGN_START : CUI_ALIGN_CENTER,
                                .gap = 4,
                                .padding = 4,
                                .background = active ? t->primary : t->surface,
                                .border = focused || destination ? t->focus : t->border,
                                .border_width = focused ? 2 : 0,
                                .border_edges = indicator,
                                .custom_border_edges = destination});
        if (node.depth) {
            cui_begin_box(ui, cui_tree_style_id(id, 100 + (unsigned)index),
                          (cui_box){.width = node.depth * 16.f});
            cui_end_box(ui);
        }
        if (cui_tree_has_toggle(model, index)) {
            cui_begin_box(ui, cui_tree_toggle_id(id, node.key),
                          (cui_box){.width = 20, .height = fmaxf(1, row - 8)});
            (void)cui_icon_named(
                ui, cui_tree_toggle_id(id, node.key) ^ UINT64_C(0xd17a83c481e860f2), t,
                cui_string("chevron-right"),
                (cui_icon_options){.size = CUI_ICON_MEDIUM,
                                   .custom_color = true,
                                   .color = color,
                                   .custom_transform = true,
                                   .transform =
                                       cui_icon_rotation(expanded ? 1.57079632679489661923f : 0)});
            cui_end_box(ui);
        } else {
            cui_begin_box(ui, cui_tree_style_id(id, 200000 + (unsigned)index),
                          (cui_box){.width = 20});
            cui_end_box(ui);
        }
        if (multiple) {
            float edge = fminf(16, fmaxf(1, row - 8));
            cui_begin_box(ui, 0,
                          (cui_box){.width = 20,
                                    .height = fmaxf(1, row - 8),
                                    .align_x = CUI_ALIGN_CENTER,
                                    .align_y = CUI_ALIGN_CENTER,
                                    .inert = true});
            cui_begin_box(ui, 0,
                          (cui_box){.width = edge,
                                    .height = edge,
                                    .align_x = CUI_ALIGN_CENTER,
                                    .align_y = CUI_ALIGN_CENTER,
                                    .border = color,
                                    .border_width = 1,
                                    .radius = fminf(4, edge / 2)});
            if (active && edge > 4)
                (void)cui_icon_named(ui, row_id ^ UINT64_C(0x947d98efc7354eab), t,
                                     cui_string("check"),
                                     (cui_icon_options){.size = CUI_ICON_CUSTOM,
                                                        .custom_size = edge - 4,
                                                        .custom_color = true,
                                                        .color = color});
            cui_end_box(ui);
            cui_end_box(ui);
        }
        if (presentation.content && (!has_content || has_content(index, presentation.user))) {
            cui_tree_row_info info = {.node = node,
                                      .node_index = index,
                                      .row_id = row_id,
                                      .branch = branch,
                                      .expanded = expanded,
                                      .selected = active,
                                      .focused = focused,
                                      .disabled = disabled,
                                      .text_color = color};
            cui_begin_box(ui, 0,
                          (cui_box){.width = -1,
                                    .height = fmaxf(1, row - 8),
                                    .align_y = CUI_ALIGN_CENTER,
                                    .gap = 6,
                                    .row = true,
                                    .clip = true,
                                    .inert = true});
            presentation.content(ui, t, &info, presentation.user);
            cui_end_box(ui);
        } else {
            bool loading =
                expanded && cui_tree_branch_state_at(model, index) == CUI_TREE_BRANCH_LOADING;
            const float line_box = fmaxf(1, row - 8);
            cui_begin_box(ui, 0,
                          (cui_box){.width = -1,
                                    .height = line_box,
                                    .row = true,
                                    .align_y = CUI_ALIGN_CENTER,
                                    .gap = 4,
                                    .clip = true});
            if (loading)
                cui_begin_box(ui, 0,
                              (cui_box){.width = -1,
                                        .height = line_box,
                                        .align_y = CUI_ALIGN_CENTER,
                                        .clip = true});
            cui_text_line(ui, node.label, label.size, color, label.line_height, label.style);
            if (loading) {
                cui_end_box(ui);
                cui_text_line(ui, cui_string("Loading…"), status.size, active ? color : t->muted,
                              status.line_height, status.style);
            }
            cui_end_box(ui);
            if (scrollbar_space > 4) {
                cui_begin_box(ui, 0, (cui_box){.width = scrollbar_space - 4});
                cui_end_box(ui);
            }
        }
        cui_end_box(ui);
    }
    cui_scrollbar_overlay_paint(ui, id, t, 0, state->scroll, (cui_rect){0, 0, width, height},
                                (cui_size){width, view.total}, bars);
    cui_end_box(ui);
}

static cui_tree_result
cui_tree_common(cui_context *ui, cui_id id, const cui_theme *t, cui_tree_model *model,
                cui_tree_state *state, cui_id *selected, cui_tree_options options,
                cui_tree_presentation presentation, cui_tree_interaction_handler handler,
                cui_tree_event_result *out, cui_tree_interaction_result *interactions) {
    if (!ui || !id || !t || !state || !model || !selected ||
        (presentation.content && !cui_frame_active(ui)))
        return (cui_tree_result){.error = CUI_TREE_INVALID};
    if (!cui_tree_fit_viewport(ui, &options, NULL))
        return (cui_tree_result){0};
    cui_tree_result result;
    if (interactions) {
        *interactions =
            cui_tree_reduce_interactions(ui, id, model, state, selected, options, handler);
        result = interactions->events.result;
        if (result.error != CUI_TREE_OK)
            return result;
    } else if (out) {
        *out = cui_tree_reduce_events(ui, id, model, state, selected, options, handler.events);
        result = out->result;
    } else {
        result = cui_tree_reduce(ui, id, model, state, selected, options);
    }
    cui_tree_paint_internal(ui, id, t, model, state, *selected, NULL, options, presentation, NULL,
                            (cui_tree_drop_options){0}, NULL);
    return result;
}

cui_tree_result cui_tree(cui_context *ui, cui_id id, const cui_theme *theme, cui_tree_model *model,
                         cui_tree_state *state, cui_id *selected, cui_tree_options options) {
    return cui_tree_present(ui, id, theme, model, state, selected, options,
                            (cui_tree_presentation){0});
}
cui_tree_event_result cui_tree_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                      cui_tree_model *model, cui_tree_state *state,
                                      cui_id *selected, cui_tree_options options,
                                      cui_tree_handler handler) {
    return cui_tree_present_events(ui, id, theme, model, state, selected, options,
                                   (cui_tree_presentation){0}, handler);
}
cui_tree_result cui_tree_present(cui_context *ui, cui_id id, const cui_theme *theme,
                                 cui_tree_model *model, cui_tree_state *state, cui_id *selected,
                                 cui_tree_options options, cui_tree_presentation presentation) {
    return cui_tree_common(ui, id, theme, model, state, selected, options, presentation,
                           (cui_tree_interaction_handler){0}, NULL, NULL);
}
cui_tree_event_result cui_tree_present_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                              cui_tree_model *model, cui_tree_state *state,
                                              cui_id *selected, cui_tree_options options,
                                              cui_tree_presentation presentation,
                                              cui_tree_handler handler) {
    cui_tree_event_result out = {0};
    if (!ui || !id || !theme || !model || !state || !selected) {
        out.result.error = CUI_TREE_INVALID;
        return out;
    }
    out.result = cui_tree_common(ui, id, theme, model, state, selected, options, presentation,
                                 (cui_tree_interaction_handler){.events = handler}, &out, NULL);
    return out;
}
cui_tree_interaction_result
cui_tree_present_interactions(cui_context *ui, cui_id id, const cui_theme *theme,
                              cui_tree_model *model, cui_tree_state *state, cui_id *selected,
                              cui_tree_options options, cui_tree_presentation presentation,
                              cui_tree_interaction_handler handler) {
    cui_tree_interaction_result out = {0};
    out.events.result = cui_tree_common(ui, id, theme, model, state, selected, options,
                                        presentation, handler, NULL, &out);
    return out;
}

cui_tree_multi_result cui_tree_present_multi(cui_context *ui, cui_id id, const cui_theme *theme,
                                             cui_tree_model *model, cui_tree_state *state,
                                             cui_tree_selection *selection,
                                             cui_tree_options options,
                                             cui_tree_presentation presentation,
                                             cui_tree_multi_handler handler) {
    if (!theme || (presentation.content && !cui_frame_active(ui)))
        return (cui_tree_multi_result){.interactions.events.result.error = CUI_TREE_INVALID};
    if (!cui_tree_fit_viewport(ui, &options, NULL))
        return (cui_tree_multi_result){0};
    cui_tree_multi_result result =
        cui_tree_reduce_multi(ui, id, model, state, selection, options, handler);
    if (result.interactions.events.result.error == CUI_TREE_OK)
        cui_tree_paint_internal(ui, id, theme, model, state, 0, selection, options, presentation,
                                NULL, (cui_tree_drop_options){0}, NULL);
    return result;
}

cui_tree_drop_result cui_tree_present_with_drop(cui_context *ui, cui_id id, const cui_theme *theme,
                                                cui_tree_model *model, cui_tree_state *state,
                                                cui_id *selected, cui_tree_options options,
                                                cui_tree_presentation presentation,
                                                cui_tree_interaction_handler handler,
                                                cui_tree_drop_options drop) {
    if (!theme)
        return (cui_tree_drop_result){.interactions.events.result.error = CUI_TREE_INVALID};
    if (!cui_tree_fit_viewport(ui, &options, drop.state))
        return (cui_tree_drop_result){0};
    cui_tree_drop_result result =
        cui_tree_reduce_with_drop(ui, id, model, state, selected, options, handler, drop);
    if (result.interactions.events.result.error == CUI_TREE_OK)
        cui_tree_paint_internal(ui, id, theme, model, state, *selected, NULL, options, presentation,
                                NULL, drop, NULL);
    return result;
}

cui_tree_multi_drop_result
cui_tree_present_multi_with_drop(cui_context *ui, cui_id id, const cui_theme *theme,
                                 cui_tree_model *model, cui_tree_state *state,
                                 cui_tree_selection *selection, cui_tree_options options,
                                 cui_tree_presentation presentation, cui_tree_multi_handler handler,
                                 cui_tree_drop_options drop) {
    if (!theme)
        return (cui_tree_multi_drop_result){.multi.interactions.events.result.error =
                                                CUI_TREE_INVALID};
    if (!cui_tree_fit_viewport(ui, &options, drop.state))
        return (cui_tree_multi_drop_result){0};
    cui_tree_multi_drop_result result =
        cui_tree_reduce_multi_with_drop(ui, id, model, state, selection, options, handler, drop);
    if (result.multi.interactions.events.result.error == CUI_TREE_OK)
        cui_tree_paint_internal(ui, id, theme, model, state, 0, selection, options, presentation,
                                NULL, drop, NULL);
    return result;
}
