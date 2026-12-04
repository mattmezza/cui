/* SPDX-License-Identifier: MIT */
#include "../base/cui_design_metrics.h"
#include "../core/cui_column_width_internal.h"
#include "../core/cui_scroll_focus_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui/cui_draw_v2.h"
#include "cui/cui_icon.h"
#include "cui/cui_settings_events.h"
#include "cui/cui_virtual.h"
#include "cui_scroll_private.h"
#include "cui_settings_appearance_internal.h"
#include "cui_text_defaults_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SETTINGS_GROUP_LIMIT = 256 };
typedef struct {
    cui_rect bounds;
    bool mounted;
} settings_group_sample;
typedef struct {
    cui_virtual_list *list;
    settings_group_sample *samples;
    uintptr_t groups;
    size_t count;
    float width, font_size;
    cui_settings_size size;
    cui_settings_variant variant;
    cui_design_size design_size;
    cui_text_defaults_v2 text_defaults;
    uint64_t metrics_revision;
    bool valid;
} settings_page_viewport;
struct cui_settings_virtual {
    settings_page_viewport *pages;
    cui_settings_virtual_config config;
    cui_scroll_state sidebar_scroll;
    size_t active_page, memory_bytes;
};

cui_settings_virtual *cui_settings_virtual_create(cui_settings_virtual_config config) {
    if (!config.page_capacity || config.page_capacity > 4096 || !config.groups_per_page ||
        config.groups_per_page > SETTINGS_GROUP_LIMIT || config.overscan > SETTINGS_GROUP_LIMIT ||
        !isfinite(config.estimated_group_height) || config.estimated_group_height < 0 ||
        config.estimated_group_height > 1000000)
        return NULL;
    if (config.estimated_group_height == 0)
        config.estimated_group_height = 112;
    cui_settings_virtual *workspace = calloc(1, sizeof(*workspace));
    if (!workspace)
        return NULL;
    workspace->config = config;
    workspace->active_page = CUI_SETTINGS_NO_GROUP;
    workspace->pages = calloc(config.page_capacity, sizeof(*workspace->pages));
    if (!workspace->pages) {
        free(workspace);
        return NULL;
    }
    workspace->memory_bytes = sizeof(*workspace) + config.page_capacity * sizeof(*workspace->pages);
    for (size_t p = 0; p < config.page_capacity; p++) {
        settings_page_viewport *page = &workspace->pages[p];
        page->list = cui_virtual_create(
            (cui_virtual_config){config.groups_per_page, config.estimated_group_height});
        page->samples = calloc(config.groups_per_page, sizeof(*page->samples));
        if (!page->list || !page->samples) {
            cui_settings_virtual_destroy(workspace);
            return NULL;
        }
        workspace->memory_bytes +=
            cui_virtual_memory_bytes(page->list) + config.groups_per_page * sizeof(*page->samples);
    }
    return workspace;
}
void cui_settings_virtual_destroy(cui_settings_virtual *workspace) {
    if (!workspace)
        return;
    for (size_t p = 0; p < workspace->config.page_capacity; p++) {
        cui_virtual_destroy(workspace->pages[p].list);
        free(workspace->pages[p].samples);
    }
    free(workspace->pages);
    free(workspace);
}
void cui_settings_omit_viewport_internal(cui_settings_state *state,
                                         cui_settings_virtual *workspace) {
    state->resize.active_handle = 0;
    state->resize.dragging = false;
    for (size_t p = 0; p < state->capacity; ++p)
        state->pages[p].scroll_state.dragging_x = state->pages[p].scroll_state.dragging_y = false;
    if (workspace)
        workspace->sidebar_scroll.dragging_x = workspace->sidebar_scroll.dragging_y = false;
}

size_t cui_settings_virtual_memory_bytes(const cui_settings_virtual *workspace) {
    return workspace ? workspace->memory_bytes : 0;
}
void cui_settings_virtual_invalidate_page(cui_settings_virtual *workspace, size_t page) {
    if (!workspace)
        return;
    if (page == CUI_SETTINGS_NO_GROUP) {
        for (size_t p = 0; p < workspace->config.page_capacity; p++)
            workspace->pages[p].valid = false;
    } else if (page < workspace->config.page_capacity) {
        workspace->pages[page].valid = false;
    }
}

typedef struct {
    cui_context *ui;
    cui_id id;
    const cui_theme *theme;
    const cui_setting_page *pages;
    size_t count;
    cui_settings_state *state;
    cui_settings_options options;
    cui_settings_result *result;
    cui_str query;
    float content_width, height, height_limit;
    size_t first_box;
    const cui_theme *control_theme;
    cui_text_defaults_v2 text_defaults;
    cui_control_label_type title_type, label_type, description_type;
    bool stacked;
    cui_settings_handler handler;
    cui_settings_event_result *events;
    cui_settings_content content;
    cui_settings_virtual *workspace;
    cui_settings_virtual_result *virtual_result;
    cui_settings_backgrounds_fn_internal backgrounds;
    cui_settings_description_fn_internal internal_description;
    cui_settings_description_pane_internal description_pane;
} settings_frame;
typedef struct {
    settings_frame *frame;
    size_t page, group;
    cui_id trigger;
    size_t next_event;
} settings_navigation;
static cui_id part(settings_frame *f, size_t p, size_t g, size_t i, unsigned n) {
    return cui_settings_part_id(f->id, p, g, i, n);
}
static float density(settings_frame *f) {
    return f->theme->font_size / 16;
}
static cui_control_size control_size(cui_settings_size size) {
    switch (size) {
    case CUI_SETTINGS_XSMALL:
        return CUI_CONTROL_XSMALL;
    case CUI_SETTINGS_SMALL:
        return CUI_CONTROL_SMALL;
    case CUI_SETTINGS_LARGE:
        return CUI_CONTROL_LARGE;
    default:
        return CUI_CONTROL_MEDIUM;
    }
}
static cui_input_size input_size(cui_settings_size size) {
    switch (size) {
    case CUI_SETTINGS_XSMALL:
        return CUI_INPUT_XSMALL;
    case CUI_SETTINGS_SMALL:
        return CUI_INPUT_SMALL;
    case CUI_SETTINGS_LARGE:
        return CUI_INPUT_LARGE;
    default:
        return CUI_INPUT_MEDIUM;
    }
}
static cui_number_size number_size(cui_settings_size size) {
    switch (size) {
    case CUI_SETTINGS_XSMALL:
        return CUI_NUMBER_XSMALL;
    case CUI_SETTINGS_SMALL:
        return CUI_NUMBER_SMALL;
    case CUI_SETTINGS_LARGE:
        return CUI_NUMBER_LARGE;
    default:
        return CUI_NUMBER_MEDIUM;
    }
}
bool cui_settings_dropdown_init(cui_settings_dropdown_state *state, cui_id popup,
                                cui_menu_entry *entries, bool *checked, size_t capacity) {
    if (!state || !popup || (!entries && capacity) || (!checked && capacity))
        return false;
    *state =
        (cui_settings_dropdown_state){.entries = entries, .checked = checked, .capacity = capacity};
    cui_menu_tree_init(&state->menu, popup);
    return true;
}
typedef struct {
    settings_frame *frame;
    cui_id id;
    cui_str label;
    cui_control_size size;
    bool disabled;
} dropdown_content;
static void dropdown_label(cui_context *ui, void *user) {
    dropdown_content *content = user;
    const cui_theme *theme = content->frame->theme;
    float d = density(content->frame);
    float font = (content->size == CUI_CONTROL_XSMALL  ? 12
                  : content->size == CUI_CONTROL_LARGE ? 16
                                                       : 14) *
                 d;
    cui_theme_button_colors colors = theme->buttons[CUI_THEME_BUTTON_DEFAULT];
    cui_color foreground = content->disabled ? theme->muted : colors.outline_foreground;
    cui_color caret = foreground;
    caret.a = (uint8_t)lroundf(caret.a * .75f);
    cui_text_with_line_height(ui, content->label, font, foreground, font * 1.25f);
    cui_begin_box(ui, 0,
                  (cui_box){.width = (content->size == CUI_CONTROL_XSMALL ||
                                              content->size == CUI_CONTROL_SMALL
                                          ? 4
                                          : 8) *
                                     d});
    cui_end_box(ui);
    cui_icon_named(
        ui, content->id ^ UINT64_C(0xe6b789bf43ddf531), theme, cui_string("chevron-down"),
        (cui_icon_options){.size = content->size == CUI_CONTROL_XSMALL  ? CUI_ICON_XSMALL
                                   : content->size == CUI_CONTROL_SMALL ? CUI_ICON_SMALL
                                                                        : CUI_ICON_MEDIUM,
                           .custom_color = true,
                           .color = caret});
}
static bool dropdown(settings_frame *f, const cui_setting_item *item, cui_id id,
                     cui_settings_render_options render) {
    cui_settings_dropdown_state *state = item->dropdown_state;
    if (!item->choice || !state || !state->menu.overlay.id ||
        state->capacity < item->choice_count ||
        (item->choice_count && (!state->entries || !state->checked))) {
        f->result->invalid = true;
        return false;
    }
    cui_str selected = item->title;
    float widest = 0;
    float font = 14 * density(f);
    for (size_t i = 0; i < item->choice_count; i++) {
        state->checked[i] = item->choices[i].id == *item->choice;
        state->entries[i] = (cui_menu_entry){.id = item->choices[i].id,
                                             .label = item->choices[i].label,
                                             .disabled = item->choices[i].disabled,
                                             .kind = CUI_MENU_CHECK,
                                             .checked = &state->checked[i]};
        if (state->checked[i])
            selected = item->choices[i].label;
        widest = fmaxf(widest, cui_measure_text(f->ui, item->choices[i].label, font).width);
    }
    cui_id action = 0;
    state->menu.drag_scroll = item->dropdown_scrollable;
    bool activated =
        cui_base_menu_tree(f->ui, id, item->title, state->entries, item->choice_count, &action,
                           &state->menu, render.disabled, cui_frame_delta(f->ui), false);
    bool changed = activated && *item->choice != action;
    if (activated)
        *item->choice = action;
    for (size_t i = 0; i < item->choice_count; i++)
        state->checked[i] = state->entries[i].id == *item->choice;
    /* Source label is recomputed after the ordered reducer, including pointer actions. */
    for (size_t i = 0; i < item->choice_count; i++)
        if (state->checked[i])
            selected = state->entries[i].label;
    dropdown_content content = {f, id, selected, control_size(render.size), render.disabled};
    cui_button_paint(f->ui, id, f->theme, item->title,
                     (cui_button_options){.variant = CUI_BUTTON_OUTLINE,
                                          .size = content.size,
                                          .selected = state->menu.overlay.open,
                                          .disabled = render.disabled,
                                          .width = render.vertical ? -1 : 0,
                                          .content = dropdown_label,
                                          .content_user = &content});
    cui_update_semantic(f->ui, id, false, 0);
    cui_set_semantic_details(f->ui, id,
                             (cui_semantic_details){.expanded = state->menu.overlay.open,
                                                    .controls = state->menu.overlay.id});
    cui_rect viewport = f->state->bounds;
    if (viewport.w <= 0 || viewport.h <= 8)
        viewport = (cui_rect){0, 0, f->content_width + f->state->sidebar_width, f->height};
    cui_menu_popup_paint(f->ui, f->theme, item->title, state->entries, item->choice_count,
                         &state->menu, cui_bounds(f->ui, id),
                         (cui_menu_tree_options){
                             .popup = {.disabled = render.disabled,
                                       .viewport = viewport,
                                       .side = CUI_POPUP_BELOW,
                                       .align_end = true,
                                       .width = fmaxf(128 * density(f), widest + 48 * density(f))},
                             .max_height = item->dropdown_scrollable ? 0 : viewport.h - 8,
                             .drag_scroll = item->dropdown_scrollable});
    return changed;
}
/* Private Base seam shared with the explicit programmatic helper. */
extern cui_settings_reset_event_result
cui_settings_reset_page_events_internal(cui_id, size_t, const cui_setting_page *, cui_str,
                                        cui_settings_handler, const cui_component_event_metadata *);
static bool reset_evidence(settings_frame *f, cui_id trigger, cui_component_event_metadata *out) {
    uint64_t frame = cui_frame_sequence(f->ui);
    if (!f->events || !frame || !cui_frame_paint_enabled(f->ui))
        return false;
    (void)cui_component_event_init(out, CUI_COMPONENT_EVENT_CHANGE, f->id,
                                   CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
    out->frame_sequence = frame;
    out->flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
    size_t count, match = SIZE_MAX;
    (void)cui_frame_events(f->ui, &count);
    for (size_t e = 0; e < count; ++e) {
        if (cui_event_activation(f->ui, e) != trigger)
            continue;
        if (match != SIZE_MAX)
            return true; /* Aggregate button bool cannot identify one causal activation. */
        match = e;
    }
    cui_activation_snapshot snapshot;
    cui_component_event_metadata actual;
    if (match != SIZE_MAX && cui_event_activation_snapshot(f->ui, match, &snapshot) &&
        cui_component_event_from_activation(&actual, CUI_COMPONENT_EVENT_CHANGE, &snapshot)) {
        *out = actual;
        out->target = f->id;
    }
    return true;
}
static void reset_count_add(cui_settings_event_result *out, size_t *count, size_t amount) {
    if (amount > SIZE_MAX - *count) {
        *count = SIZE_MAX;
        out->count_overflow = true;
    } else
        *count += amount;
}
static bool reset_page(settings_frame *f, size_t page) {
    if (!f->events)
        return cui_settings_reset_page(&f->pages[page], f->query);
    cui_component_event_metadata evidence;
    bool observe = reset_evidence(f, part(f, page, 0, 0, 34), &evidence);
    cui_settings_reset_event_result result = cui_settings_reset_page_events_internal(
        f->id, page, &f->pages[page], f->query, f->handler, observe ? &evidence : NULL);
    reset_count_add(f->events, &f->events->boolean_count, result.boolean_count);
    reset_count_add(f->events, &f->events->number_count, result.number_count);
    reset_count_add(f->events, &f->events->choice_count, result.choice_count);
    reset_count_add(f->events, &f->events->text_count, result.text_count);
    f->events->count_overflow |= result.count_overflow;
    return result.reset;
}
static void label(settings_frame *f, cui_str text, cui_control_label_type type, cui_color color) {
    if (!text.length)
        return;
    if (f->text_defaults.fields) {
        cui_text_paint paint = {.kind = CUI_TEXT_PAINT_SOLID, .color = color};
        (void)cui_core_text_paragraph_painted(f->ui, text, type.size, type.line_height, type.style,
                                              CUI_TEXT_WRAP_WORDS, CUI_TEXT_ALIGN_LEFT, paint,
                                              true);
    } else {
        cui_text_with_line_height(f->ui, text, type.size, color, type.line_height);
    }
}
/* Sidebar invokes this descriptor synchronously for matching row activations in
 * ascending input order. Lookup only: never register, reduce or consume again. */
static bool navigation_evidence(settings_navigation *nav, cui_component_event_metadata *out) {
    cui_context *ui = nav->frame->ui;
    uint64_t frame = cui_frame_sequence(ui);
    if (!frame || !cui_frame_paint_enabled(ui))
        return false;
    if (!cui_component_event_init(out, CUI_COMPONENT_EVENT_CHANGE, nav->frame->id,
                                  CUI_COMPONENT_EVENT_SOURCE_UNKNOWN))
        return false;
    out->frame_sequence = frame;
    out->flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t e = nav->next_event; e < count; ++e) {
        if (cui_event_activation(ui, e) != nav->trigger)
            continue;
        nav->next_event = e + 1;
        cui_activation_snapshot snapshot;
        if (cui_event_activation_snapshot(ui, e, &snapshot) &&
            cui_component_event_from_activation(out, CUI_COMPONENT_EVENT_CHANGE, &snapshot)) {
            out->target = nav->frame->id;
            return true;
        }
        switch (events[e].type) {
        case CUI_EVENT_POINTER_UP:
            out->source = CUI_COMPONENT_EVENT_SOURCE_POINTER;
            break;
        case CUI_EVENT_KEY_DOWN:
        case CUI_EVENT_KEY_UP:
            out->source = CUI_COMPONENT_EVENT_SOURCE_KEYBOARD;
            break;
        case CUI_EVENT_ACCESSIBILITY_ACTION:
            out->source = CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY;
            break;
        default:
            break;
        }
        if (out->source != CUI_COMPONENT_EVENT_SOURCE_UNKNOWN)
            out->flags |= CUI_COMPONENT_EVENT_HAS_SOURCE;
        (void)cui_component_event_set_frame_index(out, frame, e);
        return true;
    }
    /* Unexpected callback/activation mismatch: proven frame only, no guessed cause. */
    nav->next_event = count;
    return true;
}
static void navigate(void *user) {
    settings_navigation *nav = user;
    cui_settings_state *s = nav->frame->state;
    size_t previous_page = s->selected_page, previous_group = s->selected_group;
    cui_component_event_metadata evidence;
    bool observe = nav->frame->events && nav->frame->handler.on_navigation &&
                   navigation_evidence(nav, &evidence);
    if (s->selected_page != nav->page || s->selected_group != nav->group)
        nav->frame->result->selection_changed = true;
    s->selected_page = nav->page;
    s->selected_group = nav->group;
    s->pending_group_scroll = nav->group != CUI_SETTINGS_NO_GROUP;
    cui_invalidate(nav->frame->ui);
    if (observe && (previous_page != s->selected_page || previous_group != s->selected_group)) {
        cui_settings_navigation_change change = {evidence, previous_page, previous_group,
                                                 s->selected_page, s->selected_group};
        nav->frame->handler.on_navigation(nav->frame->handler.user, &change);
        if (nav->frame->events->navigation_count == SIZE_MAX)
            nav->frame->events->count_overflow = true;
        else
            ++nav->frame->events->navigation_count;
    }
}
static void sidebar(cui_context *ui, void *user) {
    settings_frame *f = user;
    const float padding = 8 * density(f);
    const bool fitting = f->height_limit > 0;
    const bool fit_scroll = fitting && f->workspace;
    const cui_id panel = part(f, 0, 0, 0, 1);
    cui_begin_box(ui, panel,
                  (cui_box){.width = -1,
                            .height = fitting ? -1 : f->height,
                            .padding = padding,
                            .gap = fit_scroll && !f->state->search ? 0 : padding,
                            .clip = true});
    cui_id search_id = part(f, 0, 0, 0, 2);
    if (f->state->search) {
        cui_begin_box(
            ui, search_id,
            (cui_box){
                .width = -1, .row = true, .gap = 4 * density(f), .align_y = CUI_ALIGN_CENTER});
        cui_icon_named(
            ui, part(f, 0, 0, 0, 3), f->control_theme, cui_string("search"),
            (cui_icon_options){.size = CUI_ICON_SMALL, .design_size = f->options.design_size});
        cui_input_ex(ui, part(f, 0, 0, 0, 4), f->control_theme, f->options.search_placeholder,
                     f->state->search, &f->state->search_input,
                     (cui_input_options){.width = -1,
                                         .design_size = f->options.design_size,
                                         .placeholder = f->options.search_placeholder});
        cui_end_box(ui);
        /* Search is reduced before navigation/content, so same-frame text filters both. */
        f->query = cui_edit_get_text(f->state->search);
        cui_settings_result filter = cui_settings_filter(f->pages, f->count, f->state, f->options);
        f->result->selection_changed |= filter.selection_changed;
        f->result->visible_pages = filter.visible_pages;
        f->result->visible_groups = filter.visible_groups;
        f->result->visible_items = filter.visible_items;
    } else if (fit_scroll) {
        /* The fitted scroll pane expects a header followed by its viewport. */
        cui_begin_box(ui, search_id, (cui_box){.fixed_height = true});
        cui_end_box(ui);
    }
    cui_id scroll_id = part(f, 0, 0, 0, 51), menu_id = part(f, 0, 0, 0, 52);
    cui_scroll_options scroll = {0};
    bool scrolling = false;
    if (f->workspace) {
        float width = cui_core_definite_column_inner_width(ui);
        if (width <= 0)
            width = (f->stacked ? f->content_width : f->state->sidebar_width) - 2 * padding;
        float height = f->height - 2 * padding;
        if (f->state->search) {
            float measured = cui_bounds(ui, search_id).h;
            height -= padding + (measured > 0 ? measured : f->theme->control_height);
        }
        const float previous_height = cui_bounds(ui, scroll_id).h;
        if (fit_scroll && previous_height > 0)
            height = previous_height;
        scroll = (cui_scroll_options){.width = fmaxf(1, width),
                                      .height = fmaxf(1, height),
                                      .gap = padding,
                                      .vertical = true,
                                      .wheel_step = 20 * density(f),
                                      .bar_thickness = 8 * density(f),
                                      .auto_measure_content = true};
        cui_scroll_state *state = &f->workspace->sidebar_scroll;
        cui_rect target, menu = cui_bounds(ui, menu_id);
        if (menu.h > 0 && cui_focused(ui) != cui_scrollbar_id(scroll_id, true) &&
            cui_core_new_focus_bounds(ui, scroll_id, &target)) {
            float top = target.y - menu.y;
            state->y = fminf(top, fmaxf(state->y, top + target.h - scroll.height));
        }
        if (cui_bounds(ui, scroll_id).h <= 0)
            cui_invalidate(ui);
        if (fit_scroll) {
            cui_scroll_private_begin_fitted_y(ui, scroll_id, f->theme, state, scroll, true);
            scrolling = true;
        } else {
            scrolling =
                cui_scroll_private_begin_vertical_grow(ui, scroll_id, f->theme, state, scroll);
        }
        if (scrolling)
            cui_begin_box(ui, menu_id, (cui_box){.width = -1, .gap = padding});
    }
    for (size_t p = 0; p < f->count; p++) {
        const cui_setting_page *page = &f->pages[p];
        size_t visible = 0;
        for (size_t g = 0; g < page->count; g++)
            visible += cui_setting_group_matches(&page->groups[g], f->query);
        if (!visible)
            continue;
        cui_sidebar_menu_item children[256];
        settings_navigation nav[256];
        size_t child_count = 0;
        if (visible > 1)
            for (size_t g = 0; g < page->count; g++) {
                if (!page->groups[g].title.length ||
                    !cui_setting_group_matches(&page->groups[g], f->query))
                    continue;
                nav[child_count] = (settings_navigation){f, p, g, part(f, p, g, 0, 6), 0};
                children[child_count] = (cui_sidebar_menu_item){
                    .id = part(f, p, g, 0, 6),
                    .label = page->groups[g].title,
                    .active = f->state->selected_page == p && f->state->selected_group == g,
                    .on_activate = navigate,
                    .user = &nav[child_count]};
                child_count++;
            }
        settings_navigation page_nav = {f, p, CUI_SETTINGS_NO_GROUP, part(f, p, 0, 0, 5), 0};
        cui_sidebar_menu_item item = {
            .id = part(f, p, 0, 0, 5),
            .label = page->title,
            .icon = page->icon,
            .active = f->state->selected_page == p &&
                      (f->state->selected_group == CUI_SETTINGS_NO_GROUP || visible == 1),
            .default_open = page->default_open,
            .click_to_open = true,
            .state = &f->state->pages[p].menu,
            .children = children,
            .child_count = child_count,
            .on_activate = navigate,
            .user = &page_nav};
        cui_sidebar_menu(ui, part(f, p, 0, 0, 7), f->theme, &item, 1, false);
    }
    if (scrolling) {
        cui_end_box(ui);
        if (fit_scroll) {
            if (!cui_scroll_private_end_fitted_y(
                    ui, scroll_id, f->theme, &f->workspace->sidebar_scroll, scroll, false,
                    (cui_scroll_y_projection){.panel = panel,
                                              .header = search_id,
                                              .offset = &f->workspace->sidebar_scroll.y}))
                f->result->invalid = true;
        } else {
            cui_scrollable_end_ex(ui, scroll_id, f->theme, &f->workspace->sidebar_scroll, scroll);
        }
    }
    cui_end_box(ui);
}
typedef struct {
    bool boolean;
    double number;
    cui_id choice;
    cui_edit_state text;
} settings_scalar_before;
static void scalar_count(settings_frame *f, size_t *count) {
    if (*count == SIZE_MAX)
        f->events->count_overflow = true;
    else
        ++*count;
}
static void scalar_observe(settings_frame *f, const cui_setting_item *item, cui_id id,
                           cui_settings_render_options render, settings_scalar_before before,
                           uint64_t frame) {
    if (!frame)
        return;
    cui_component_event_metadata evidence;
    if (!cui_component_event_init(&evidence, CUI_COMPONENT_EVENT_CHANGE, f->id,
                                  CUI_COMPONENT_EVENT_SOURCE_UNKNOWN))
        return;
    evidence.frame_sequence = frame;
    evidence.flags |= CUI_COMPONENT_EVENT_HAS_FRAME;
    if ((item->kind == CUI_SETTING_SWITCH || item->kind == CUI_SETTING_CHECKBOX) && item->boolean &&
        f->handler.on_boolean && before.boolean != *item->boolean) {
        cui_settings_bool_change event = {evidence,       id,
                                          render.page,    render.group,
                                          render.item,    before.boolean,
                                          *item->boolean, CUI_SETTINGS_CHANGE_EDIT};
        f->handler.on_boolean(f->handler.user, &event);
        scalar_count(f, &f->events->boolean_count);
    } else if (item->kind == CUI_SETTING_NUMBER && item->number && item->number_state &&
               f->handler.on_number && before.number != *item->number &&
               !(isnan(before.number) && isnan(*item->number))) {
        cui_settings_number_change event = {evidence,
                                            id,
                                            render.page,
                                            render.group,
                                            render.item,
                                            before.number,
                                            *item->number,
                                            isfinite(before.number),
                                            isfinite(*item->number),
                                            CUI_SETTINGS_CHANGE_EDIT};
        f->handler.on_number(f->handler.user, &event);
        scalar_count(f, &f->events->number_count);
    } else if (item->kind == CUI_SETTING_DROPDOWN && item->choice && f->handler.on_choice &&
               before.choice != *item->choice) {
        cui_settings_choice_change event = {evidence,      id,
                                            render.page,   render.group,
                                            render.item,   before.choice,
                                            *item->choice, CUI_SETTINGS_CHANGE_EDIT};
        f->handler.on_choice(f->handler.user, &event);
        scalar_count(f, &f->events->choice_count);
    } else if (item->kind == CUI_SETTING_INPUT && item->edit && item->input_state &&
               f->handler.on_text) {
        cui_edit_state after = cui_edit_get_state(item->edit);
        if (before.text.revision != after.revision) {
            cui_settings_text_change event = {evidence,
                                              id,
                                              render.page,
                                              render.group,
                                              render.item,
                                              before.text.revision,
                                              after.revision,
                                              before.text.length,
                                              after.length,
                                              cui_edit_get_text(item->edit),
                                              CUI_SETTINGS_CHANGE_EDIT};
            f->handler.on_text(f->handler.user, &event);
            scalar_count(f, &f->events->text_count);
        }
    }
}
static bool field(settings_frame *f, const cui_setting_item *item, cui_id id,
                  cui_settings_render_options render) {
    if (item->render) {
        item->render(f->ui, id, f->control_theme, render, item->user);
        return false;
    }
    settings_scalar_before before = {0};
    uint64_t observer_frame = f->events && !render.disabled && cui_frame_paint_enabled(f->ui)
                                  ? cui_frame_sequence(f->ui)
                                  : 0;
    if (observer_frame) {
        if ((item->kind == CUI_SETTING_SWITCH || item->kind == CUI_SETTING_CHECKBOX) &&
            item->boolean && f->handler.on_boolean)
            before.boolean = *item->boolean;
        else if (item->kind == CUI_SETTING_NUMBER && item->number && item->number_state &&
                 f->handler.on_number)
            before.number = *item->number;
        else if (item->kind == CUI_SETTING_DROPDOWN && item->choice && f->handler.on_choice)
            before.choice = *item->choice;
        else if (item->kind == CUI_SETTING_INPUT && item->edit && item->input_state &&
                 f->handler.on_text)
            before.text = cui_edit_get_state(item->edit);
    }
    bool changed = false;
    cui_edit_result error = CUI_EDIT_OK;
    cui_control_size size = control_size(render.size);
    cui_settings_backgrounds_internal backgrounds;
    switch (item->kind) {
    case CUI_SETTING_SWITCH:
        if (item->boolean) {
            const cui_switch_options options = {.size = size,
                                                .design_size = render.design_size,
                                                .disabled = render.disabled,
                                                .accessibility_label = item->title,
                                                .now_seconds = cui_frame_time(f->ui),
                                                .reduced_motion = cui_reduced_motion(f->ui)};
            if (f->backgrounds && cui_frame_backgrounds_enabled(f->ui) &&
                f->backgrounds(item, &backgrounds)) {
                changed =
                    cui_switch_ex_v2(f->ui, id, f->control_theme, (cui_str){0}, item->boolean,
                                     item->switch_state, options, backgrounds.toggle_switch, NULL);
            } else {
                changed = cui_switch_ex(f->ui, id, f->control_theme, (cui_str){0}, item->boolean,
                                        item->switch_state, options);
            }
        }
        break;
    case CUI_SETTING_CHECKBOX:
        if (item->boolean) {
            cui_check_state value = *item->boolean ? CUI_CHECK_CHECKED : CUI_CHECK_UNCHECKED;
            const cui_checkbox_options options = {.size = size,
                                                  .design_size = render.design_size,
                                                  .disabled = render.disabled,
                                                  .accessibility_label = item->title};
            if (f->backgrounds && cui_frame_backgrounds_enabled(f->ui) &&
                f->backgrounds(item, &backgrounds)) {
                changed = cui_checkbox_ex_v2(
                    f->ui, id, f->control_theme, (cui_str){0}, &value, options,
                    (cui_checkbox_indicator_v2_options){.backgrounds = backgrounds.checkbox}, NULL);
            } else {
                changed =
                    cui_checkbox_ex(f->ui, id, f->control_theme, (cui_str){0}, &value, options);
            }
            if (changed)
                *item->boolean = value == CUI_CHECK_CHECKED;
        }
        break;
    case CUI_SETTING_INPUT:
        if (item->edit && item->input_state) {
            cui_input_result result = cui_input_ex(
                f->ui, id, f->control_theme, item->title, item->edit, item->input_state,
                (cui_input_options){.width = render.vertical ? -1 : 256 * density(f),
                                    .disabled = render.disabled,
                                    .size = input_size(render.size),
                                    .design_size = render.design_size});
            changed = result.changed;
            error = result.error;
        } else
            f->result->invalid = true;
        break;
    case CUI_SETTING_NUMBER:
        if (item->number && item->number_state) {
            cui_number_options options = item->number_options;
            options.disabled = render.disabled;
            if (options.step == 0)
                options.step = 1;
            options.width = render.vertical ? -1 : 128 * density(f);
            options.size = number_size(render.size);
            options.design_size = render.design_size;
            double before = *item->number;
            cui_number_result result = cui_number_input(f->ui, id, f->control_theme, item->title,
                                                        item->number_state, item->number, options);
            error = result.error;
            if (options.has_minimum && *item->number < options.minimum)
                *item->number = options.minimum;
            if (options.has_maximum && *item->number > options.maximum)
                *item->number = options.maximum;
            item->number_state->last_value = *item->number;
            changed = before != *item->number;
        }
        break;
    case CUI_SETTING_DROPDOWN:
        if (item->dropdown_state) {
            changed = dropdown(f, item, id, render);
        } else if (item->choice && item->popup) {
            cui_list_size list_size = render.size == CUI_SETTINGS_XSMALL  ? CUI_LIST_XSMALL
                                      : render.size == CUI_SETTINGS_SMALL ? CUI_LIST_SMALL
                                      : render.size == CUI_SETTINGS_LARGE ? CUI_LIST_LARGE
                                                                          : CUI_LIST_MEDIUM;
            changed = cui_select(
                f->ui, id, f->control_theme, item->title, (cui_str){0}, item->choices,
                item->choice_count, item->choice, item->popup,
                (cui_choice_popup_options){.disabled = render.disabled,
                                           .width = render.vertical ? -1 : 256 * density(f),
                                           .size = list_size,
                                           .design_size = render.design_size,
                                           .align_end = true,
                                           .viewport = {0, 0, 100000, 100000}});
        }
        break;
    default:
        break;
    }
    if (f->result->edit_error == CUI_EDIT_OK && error != CUI_EDIT_OK)
        f->result->edit_error = error;
    if (changed && item->on_change)
        item->on_change(item->user);
    scalar_observe(f, item, id, render, before, observer_frame);
    return changed;
}
static void render_description(settings_frame *f, const cui_setting_item *item,
                               cui_settings_render_options render, float font, float width) {
    if (f->content.item_description || f->internal_description) {
        cui_theme theme = *f->theme;
        theme.text = f->theme->muted;
        theme.font_size = font;
        cui_settings_description_context context = {render, item->description, width};
        cui_id id = part(f, render.page, render.group, render.item, 50);
        bool submitted =
            f->internal_description
                ? f->internal_description(f->ui, id, &theme, &context, &f->description_pane,
                                          f->content.user)
                : f->content.item_description(f->ui, id, &theme, &context, f->content.user);
        if (submitted)
            return;
    }
    label(f, item->description, f->description_type, f->theme->muted);
}

static void settings_omit_field(const cui_setting_item *item) {
    if (item->kind != CUI_SETTING_DROPDOWN || item->render || item->custom_item)
        return;
    cui_overlay *overlay = item->dropdown_state ? &item->dropdown_state->menu.overlay
                           : item->popup        ? &item->popup->overlay
                                                : NULL;
    if (overlay) {
        /* An omitted trigger cannot take focus. Core retires the absent scope. */
        overlay->open = false;
        overlay->has_bounds = false;
    }
}

static void render_group(settings_frame *f, size_t p, size_t g, bool stacked) {
    const cui_setting_group *group = &f->pages[p].groups[g];
    cui_settings_variant variant = group->custom_variant ? group->variant : f->options.variant;
    float d = density(f), font = 14 * d;
    float row_width =
        fmaxf(0, f->content_width - 32 * d - (variant == CUI_SETTINGS_NORMAL ? 0 : 32 * d));
    cui_settings_render_options render = {.page = p,
                                          .group = g,
                                          .size = f->options.size,
                                          .design_size = f->options.design_size,
                                          .variant = variant,
                                          .vertical = stacked};
    cui_id id = part(f, p, g, 0, 20);
    cui_begin_box(f->ui, id, (cui_box){.width = -1});
    cui_begin_box(f->ui, part(f, p, g, 0, 44), (cui_box){.height = 16 * d});
    cui_end_box(f->ui);
    cui_begin_box(f->ui, part(f, p, g, 0, 43),
                  (cui_box){.width = -1, .gap = (variant == CUI_SETTINGS_NORMAL ? 16 : 12) * d});
    if (group->title.length) {
        cui_begin_box(f->ui, part(f, p, g, 0, 21), (cui_box){.width = -1, .gap = 4 * d});
        label(f, group->title, f->title_type, f->theme->muted);
        label(f, group->description, f->label_type, f->theme->muted);
        cui_end_box(f->ui);
    }
    cui_begin_box(f->ui, part(f, p, g, 0, 29), (cui_box){.width = -1, .gap = 8 * d});
    cui_begin_box(
        f->ui, part(f, p, g, 0, 22),
        (cui_box){.width = -1,
                  .gap = 16 * d,
                  .padding = variant == CUI_SETTINGS_NORMAL ? 0 : 16 * d,
                  .radius = f->theme->radius,
                  .border = variant == CUI_SETTINGS_OUTLINE ? f->theme->border : (cui_color){0},
                  .border_width = variant == CUI_SETTINGS_OUTLINE ? 1 : 0,
                  .background =
                      variant == CUI_SETTINGS_FILL ? f->theme->group_box : (cui_color){0}});
    for (size_t i = 0; i < group->count; i++) {
        const cui_setting_item *item = &group->items[i];
        if (!cui_setting_item_matches(item, f->query)) {
            if (f->virtual_result && f->virtual_result->virtualized)
                settings_omit_field(item);
            continue;
        }
        render.item = i;
        render.disabled = item->disabled;
        render.vertical = stacked || item->vertical;
        cui_begin_box(f->ui, part(f, p, g, i, 23),
                      (cui_box){.width = -1,
                                .row = !render.vertical && !item->custom_item,
                                .gap = 12 * d,
                                .align_y = CUI_ALIGN_CENTER,
                                .custom_opacity = item->disabled,
                                .opacity = .5f});
        if (item->custom_item) {
            if (item->render)
                item->render(f->ui, part(f, p, g, i, 24), f->theme, render, item->user);
        } else {
            float description_width = render.vertical ? row_width : row_width * .6f;
            cui_begin_box(
                f->ui, part(f, p, g, i, 25),
                (cui_box){.width = -1, .max_width = render.vertical ? 0 : description_width});
            label(f, item->title, f->label_type, f->theme->group_box_foreground);
            render_description(f, item, render, font, description_width);
            cui_end_box(f->ui);
            cui_begin_box(f->ui, part(f, p, g, i, 26),
                          (cui_box){.width = render.vertical ? -1 : 0});
            field(f, item, part(f, p, g, i, 24), render);
            cui_end_box(f->ui);
        }
        cui_end_box(f->ui);
    }
    cui_end_box(f->ui);
    if (group->footer) {
        cui_begin_box(f->ui, part(f, p, g, 0, 27), (cui_box){.width = -1, .padding = 0});
        cui_theme footer_theme = *f->theme;
        footer_theme.text = f->theme->muted;
        footer_theme.font_size = font;
        group->footer(f->ui, part(f, p, g, 0, 28), &footer_theme, render, group->footer_user);
        cui_end_box(f->ui);
    }
    cui_end_box(f->ui);
    cui_end_box(f->ui);
    cui_begin_box(f->ui, part(f, p, g, 0, 45), (cui_box){.height = 16 * d});
    cui_end_box(f->ui);
    cui_end_box(f->ui);
}

static void settings_omit_group(const cui_setting_group *group) {
    for (size_t i = 0; i < group->count; i++)
        settings_omit_field(&group->items[i]);
}

static void settings_leave_page(settings_frame *f) {
    size_t p = f->workspace->active_page;
    if (p == CUI_SETTINGS_NO_GROUP)
        return;
    settings_page_viewport *view = &f->workspace->pages[p];
    if (p < f->count && view->groups == (uintptr_t)f->pages[p].groups) {
        size_t count = f->pages[p].count < view->count ? f->pages[p].count : view->count;
        for (size_t g = 0; g < count; g++) {
            if (view->samples[g].mounted)
                settings_omit_group(&f->pages[p].groups[g]);
        }
    }
    for (size_t g = 0; g < view->count; g++)
        view->samples[g].mounted = false;
    f->workspace->active_page = CUI_SETTINGS_NO_GROUP;
}

static bool settings_typography_matches(cui_text_defaults_v2 a, cui_text_defaults_v2 b) {
    return a.fields == b.fields && a.font_size == b.font_size && a.line_height == b.line_height &&
           cui_text_style_matches(a.style, b.style);
}

static bool settings_sync_viewport(settings_frame *f, size_t p, const uint64_t *keys, size_t count,
                                   bool new_query, float height, float *scroll) {
    settings_page_viewport *view = &f->workspace->pages[p];
    const cui_setting_page *page = &f->pages[p];
    bool replaced = view->groups != (uintptr_t)page->groups || view->count != page->count;
    uint64_t metrics_revision = cui_text_metrics_revision(f->ui);
    bool typography_changed = view->metrics_revision != metrics_revision ||
                              !settings_typography_matches(view->text_defaults, f->text_defaults);
    bool remeasure = replaced || new_query || !view->valid || view->width != f->content_width ||
                     view->font_size != f->theme->font_size || view->size != f->options.size ||
                     view->variant != f->options.variant ||
                     view->design_size != f->options.design_size || typography_changed;
    cui_virtual_list *list = view->list;
    cui_virtual_anchor anchor =
        new_query || replaced ? (cui_virtual_anchor){0} : cui_virtual_capture_anchor(list, *scroll);
    bool changed = false;
    if (!remeasure) {
        for (size_t g = 0; g < page->count; g++) {
            const settings_group_sample *sample = &view->samples[g];
            size_t position;
            if (sample->mounted && sample->bounds.h > 0 && isfinite(sample->bounds.h) &&
                cui_virtual_index(list, g, &position) &&
                cui_virtual_height(list, position) != sample->bounds.h) {
                changed |=
                    cui_virtual_set_height(list, position, sample->bounds.h) == CUI_VIRTUAL_OK;
            }
        }
    }
    bool order_changed = cui_virtual_count(list) != count;
    for (size_t i = 0; !order_changed && i < count; i++) {
        uint64_t key;
        order_changed = !cui_virtual_key(list, i, &key) || key != keys[i];
    }
    if (remeasure || order_changed) {
        double estimates[SETTINGS_GROUP_LIMIT];
        if (remeasure)
            for (size_t i = 0; i < count; i++)
                estimates[i] = f->workspace->config.estimated_group_height;
        if (cui_virtual_rebuild(list, keys, remeasure ? estimates : NULL, count) != CUI_VIRTUAL_OK)
            return false;
        changed = true;
    }
    if (replaced)
        memset(view->samples, 0, f->workspace->config.groups_per_page * sizeof(*view->samples));
    view->groups = (uintptr_t)page->groups;
    view->count = page->count;
    view->width = f->content_width;
    view->font_size = f->theme->font_size;
    view->size = f->options.size;
    view->variant = f->options.variant;
    view->design_size = f->options.design_size;
    view->metrics_revision = metrics_revision;
    view->text_defaults = f->text_defaults;
    view->valid = true;
    if (f->state->pending_group_scroll) {
        size_t position;
        if (cui_virtual_index(list, f->state->selected_group, &position)) {
            double offset;
            if (cui_virtual_scroll_to(list, position, height, *scroll, CUI_VIRTUAL_ALIGN_TOP,
                                      &offset) == CUI_VIRTUAL_OK)
                *scroll = (float)offset;
        }
        f->state->pending_group_scroll = false;
    } else if (changed && anchor.valid) {
        const cui_settings_page_state *state = &f->state->pages[p];
        if (state->maximum > 0 && *scroll == state->maximum) {
            *scroll = (float)fmax(0, cui_virtual_total(list) - height);
            return true;
        }
        size_t position;
        /* An offset on the trailing edge would advance to the next group. */
        if (typography_changed && cui_virtual_index(list, anchor.key, &position) &&
            anchor.within >= cui_virtual_height(list, position))
            anchor.within = 0;
        *scroll = (float)cui_virtual_restore_anchor(list, anchor, height);
    }
    return true;
}

static void settings_virtual_spacer(cui_context *ui, double height) {
    if (height > 0) {
        cui_begin_box(ui, 0, (cui_box){.height = (float)height});
        cui_end_box(ui);
    }
}

static cui_virtual_view settings_render_window(settings_frame *f, size_t p, float scroll,
                                               float height, bool stacked) {
    settings_page_viewport *page = &f->workspace->pages[p];
    cui_virtual_view view =
        cui_virtual_viewport(page->list, scroll, height, f->workspace->config.overscan);
    for (size_t g = 0; g < page->count; g++) {
        size_t i;
        if (page->samples[g].mounted &&
            (!cui_virtual_index(page->list, g, &i) || i < view.begin || i >= view.end)) {
            settings_omit_group(&f->pages[p].groups[g]);
            page->samples[g].mounted = false;
        }
    }
    settings_virtual_spacer(f->ui, view.before);
    for (size_t i = view.begin; i < view.end; i++) {
        uint64_t g;
        if (cui_virtual_key(page->list, i, &g)) {
            render_group(f, p, (size_t)g, stacked);
            settings_group_sample *sample = &page->samples[g];
            cui_track_bounds(f->ui, part(f, p, (size_t)g, 0, 20), &sample->bounds);
            sample->mounted = true;
        }
    }
    settings_virtual_spacer(f->ui, view.after);
    f->virtual_result->mounted_groups = view.end - view.begin;
    return view;
}

static void content(cui_context *ui, void *user) {
    settings_frame *f = user;
    if (!f->stacked)
        f->content_width = fmaxf(1, f->state->resize.slots[1].size);
    size_t p = f->state->selected_page;
    if (p >= f->count) {
        if (f->workspace)
            settings_leave_page(f);
        return;
    }
    const cui_setting_page *page = &f->pages[p];
    bool virtualized = f->workspace && p < f->workspace->config.page_capacity &&
                       page->count <= f->workspace->config.groups_per_page;
    if (f->workspace && (!virtualized || f->workspace->active_page != p))
        settings_leave_page(f);
    uint64_t keys[SETTINGS_GROUP_LIMIT];
    size_t matching = 0;
    bool dirty = false;
    for (size_t g = 0; g < page->count; g++) {
        if (cui_setting_group_matches(&page->groups[g], f->query)) {
            if (virtualized)
                keys[matching] = g;
            matching++;
        }
        for (size_t i = 0; i < page->groups[g].count; i++) {
            const cui_setting_item *item = &page->groups[g].items[i];
            dirty |= cui_setting_item_matches(item, f->query) && cui_setting_item_dirty(item);
        }
    }
    if (!matching) {
        if (virtualized) {
            settings_leave_page(f);
            f->state->pending_group_scroll = false;
        }
        return;
    }
    float d = density(f);
    const cui_id panel_id = part(f, p, 0, 0, 30), header_id = part(f, p, 0, 0, 31);
    const bool fitting = f->height_limit > 0;
    cui_begin_box(ui, panel_id,
                  (cui_box){.width = -1, .height = fitting ? -1 : f->height, .clip = true});
    cui_begin_box(ui, header_id,
                  (cui_box){.width = -1,
                            .padding = 16 * d,
                            .gap = 12 * d,
                            .border = f->theme->border,
                            .border_width = 1,
                            .custom_border_edges = true,
                            .border_edges = {.bottom = 1}});
    cui_begin_box(ui, part(f, p, 0, 0, 32),
                  (cui_box){.width = -1, .row = true, .gap = 4 * d, .align_y = CUI_ALIGN_CENTER});
    if (f->text_defaults.fields && page->title.length)
        cui_begin_box(ui, 0, (cui_box){.width = -1, .clip = true});
    label(f, page->title, f->title_type, f->theme->text);
    if (f->text_defaults.fields && page->title.length)
        cui_end_box(ui);
    cui_settings_render_options render = {.page = p,
                                          .size = f->options.size,
                                          .design_size = f->options.design_size,
                                          .variant = f->options.variant};
    if (page->title_suffix)
        page->title_suffix(ui, part(f, p, 0, 0, 33), f->theme, render, page->suffix_user);
    if (!page->no_reset && dirty) {
        if (cui_button_ex(ui, part(f, p, 0, 0, 34), f->theme, f->options.reset_label,
                          (cui_button_options){.variant = CUI_BUTTON_GHOST,
                                               .size = CUI_CONTROL_SMALL,
                                               .icon = {"undo-2", 6},
                                               .icon_only = true})) {
            f->result->reset = reset_page(f, p);
        }
        cui_rect viewport = f->state->bounds;
        if (viewport.w <= 0 || viewport.h <= 8)
            viewport = (cui_rect){0, 0, f->content_width + f->state->sidebar_width, f->height};
        cui_tooltip(ui, part(f, p, 0, 0, 49), f->theme, &f->state->pages[p].reset_tooltip,
                    f->options.reset_label,
                    (cui_hover_options){.trigger = part(f, p, 0, 0, 34),
                                        .viewport = viewport,
                                        .side = CUI_POPUP_BELOW,
                                        .dt = cui_frame_delta(ui),
                                        .open_delay = .5f,
                                        .close_delay = .1f});
    } else {
        f->state->pages[p].reset_tooltip = (cui_hover_state){0};
    }
    cui_end_box(ui);
    label(f, page->description, f->label_type, f->theme->muted);
    cui_end_box(ui);
    cui_rect header = cui_bounds(ui, header_id);
    float available = fmaxf(1, f->height - (header.h > 0 ? header.h : 52 * d));
    cui_settings_page_state *state = &f->state->pages[p];
    if (fitting && state->viewport.h > 0)
        available = state->viewport.h;
    uint64_t hash = UINT64_C(1469598103934665603);
    for (size_t i = 0; i < f->query.length; i++)
        hash = (hash ^ (unsigned char)f->query.data[i]) * UINT64_C(1099511628211);
    bool new_query = !state->query_initialized || state->query_hash != hash;
    if (new_query) {
        state->scroll = 0;
        state->query_initialized = true;
        state->query_hash = hash;
        if (f->state->selected_group != CUI_SETTINGS_NO_GROUP)
            f->state->pending_group_scroll = true;
    }
    cui_scroll_state scroll = state->scroll_state;
    scroll.y = state->scroll;
    if (virtualized) {
        virtualized = settings_sync_viewport(f, p, keys, matching, new_query, available, &scroll.y);
        if (virtualized)
            f->workspace->active_page = p;
        else
            settings_leave_page(f);
    }
    if (!virtualized && f->state->pending_group_scroll) {
        cui_rect group = cui_bounds(ui, part(f, p, f->state->selected_group, 0, 20));
        if (group.h > 0 && state->content.h > 0) {
            scroll.y = fmaxf(0, group.y - state->content.y);
            f->state->pending_group_scroll = false;
        } else
            cui_invalidate(ui);
    }
    if (f->virtual_result) {
        f->virtual_result->virtualized = virtualized;
        f->virtual_result->mounted_groups = 0;
    }
    const cui_virtual_list *list = virtualized ? f->workspace->pages[p].list : NULL;
    const float content_height = virtualized ? (float)cui_virtual_total(list) : state->content.h;
    cui_scroll_options options = {
        .width = f->content_width,
        .height = available,
        .content_width = f->content_width,
        .content_height =
            fmaxf(fitting && state->viewport.h <= 0 ? available + state->scroll : available,
                  content_height),
        .vertical = true,
        .wheel_step = 20 * d,
        .bar_thickness = 8 * d};
    float previous = state->scroll;
    cui_id scroller = part(f, p, 0, 0, 35);
    cui_scroll_private_begin_fitted_y(ui, scroller, f->theme, &scroll, options, fitting);
    cui_virtual_view mounted = {0};
    if (f->internal_description) {
        const cui_rect previous_viewport = state->viewport;
        f->description_pane = (cui_settings_description_pane_internal){
            .viewport = {previous_viewport.x, previous_viewport.y, f->content_width, available},
            .scroll_delta = scroll.y - previous,
            .moved = new_query || scroll.y != previous ||
                     fabsf(previous_viewport.w - f->content_width) > .5f ||
                     fabsf(previous_viewport.h - available) > .5f,
        };
    }
    cui_track_bounds(ui, scroller, &state->viewport);
    cui_begin_box(ui, part(f, p, 0, 0, 36), (cui_box){.width = -1, .row = true});
    cui_track_bounds(ui, part(f, p, 0, 0, 36), &state->content);
    cui_begin_box(ui, part(f, p, 0, 0, 46), (cui_box){.width = 16 * d});
    cui_end_box(ui);
    cui_begin_box(ui, part(f, p, 0, 0, 47), (cui_box){.width = -1});
    bool stacked = f->content_width <= 480;
    if (virtualized) {
        /* The wrapped header can shrink on this frame. Mount enough for
         * the largest possible viewport and its earlier bottom clamp. */
        const float height_limit = fitting ? f->height_limit : f->height;
        const float start = fminf(scroll.y, fmaxf(0, content_height - height_limit));
        mounted = settings_render_window(f, p, start, scroll.y - start + height_limit, stacked);
    } else {
        for (size_t g = 0; g < page->count; g++)
            if (cui_setting_group_matches(&page->groups[g], f->query)) {
                render_group(f, p, g, stacked);
                if (f->virtual_result)
                    f->virtual_result->mounted_groups++;
            }
    }
    cui_end_box(ui);
    cui_begin_box(ui, part(f, p, 0, 0, 48), (cui_box){.width = 16 * d});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_scroll_y_projection projection = {.panel = panel_id,
                                          .header = header_id,
                                          .offset = &state->scroll,
                                          .maximum = &state->maximum};
    if (fitting) {
        projection.omit_container = f->id;
        projection.omit_first_box = f->first_box;
        projection.omit_past_box = cui_core_scroll_window_cursor(ui);
    }
    if (!cui_scroll_private_end_fitted_y(ui, scroller, f->theme, &scroll, options, virtualized,
                                         projection))
        f->result->invalid = true;
    if (virtualized) {
        cui_virtual_view updated =
            cui_virtual_viewport(list, scroll.y, available, f->workspace->config.overscan);
        if (updated.begin < mounted.begin || updated.end > mounted.end)
            cui_invalidate(ui);
    }
    state->scroll_state = scroll;
    f->result->scrolled |= previous != scroll.y;
    cui_end_box(ui);
}
static cui_settings_result
settings_common(cui_context *ui, cui_id id, const cui_theme *theme, const cui_setting_page *pages,
                size_t count, cui_settings_state *state, cui_settings_options options,
                cui_settings_handler handler, cui_settings_event_result *events,
                cui_settings_content content_options, cui_settings_virtual *workspace,
                cui_settings_virtual_result *virtual_result,
                cui_settings_backgrounds_fn_internal backgrounds,
                cui_settings_description_fn_internal internal_description, float height_limit) {
    if (!ui || !id || !theme || !state || !cui_design_valid(options.design_size) ||
        !isfinite(theme->font_size) || theme->font_size <= 0 || !isfinite(options.width) ||
        !isfinite(options.height) || options.height < 0 || options.height > 1000000 ||
        options.width > 1000000 || !isfinite(options.sidebar_width) ||
        !isfinite(options.sidebar_minimum) || !isfinite(options.sidebar_maximum) ||
        options.size < CUI_SETTINGS_MEDIUM || options.size > CUI_SETTINGS_LARGE ||
        options.variant < CUI_SETTINGS_NORMAL || options.variant > CUI_SETTINGS_OUTLINE)
        return (cui_settings_result){.invalid = true};
    const cui_theme *control_theme = theme;
    cui_theme scaled;
    if (options.design_size) {
        cui_design_metrics d;
        if (!cui_design_resolve(options.design_size, theme->font_size / 16, &d))
            return (cui_settings_result){.invalid = true};
        scaled = *theme;
        scaled.font_size = d.font_size;
        scaled.control_height = d.control_height;
        scaled.padding = d.padding_x;
        scaled.gap = d.gap;
        theme = &scaled;
        options.size = CUI_SETTINGS_MEDIUM;
    }
    cui_settings_result result = cui_settings_filter(pages, count, state, options);
    if (result.invalid)
        return result;
    for (size_t p = 0; p < count; p++)
        if (pages[p].count > SETTINGS_GROUP_LIMIT)
            return (cui_settings_result){.invalid = true};
    bool grow = options.width < 0;
    float width = grow ? cui_core_definite_column_inner_width(ui) : options.width;
    if (width <= 0)
        width = state->bounds.w > 0 ? state->bounds.w : 800;
    const bool fitting = height_limit > 0;
    float height = fitting || options.height > 0 ? options.height : 500;
    if (!state->resize.slots)
        cui_resizable_state_init(&state->resize, state->resize_slots, 2);
    float minimum = options.sidebar_minimum > 0 ? options.sidebar_minimum : 160;
    float maximum = options.sidebar_maximum > 0 ? options.sidebar_maximum : 360;
    if (maximum < minimum)
        return (cui_settings_result){.invalid = true};
    cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    defaults.fields &= ~CUI_TEXT_DEFAULT_COLOR;
    defaults.color = (cui_color){0};
    if (options.design_size) {
        defaults.fields &= ~CUI_TEXT_DEFAULT_FONT_SIZE;
        defaults.font_size = 0;
    }
    float title_size = defaults.font_size > 0 ? defaults.font_size : theme->font_size;
    float label_size = 14 * (title_size / 16);
    float line_height = 20 * (title_size / 16);
    settings_frame frame = {
        .ui = ui,
        .id = id,
        .theme = theme,
        .pages = pages,
        .count = count,
        .state = state,
        .options = options,
        .result = &result,
        .query = state->search ? cui_edit_get_text(state->search) : options.query,
        .content_width = fmaxf(1, width - state->sidebar_width),
        .height = height,
        .height_limit = height_limit,
        .first_box = fitting ? cui_core_scroll_window_cursor(ui) : 0,
        .control_theme = control_theme,
        .text_defaults = defaults,
        .title_type = cui_control_label_typography(ui, defaults, title_size, line_height, false),
        .label_type = cui_control_label_typography(ui, defaults, label_size, line_height, false),
        .description_type = cui_control_label_typography(ui, defaults, label_size,
                                                         label_size * 1.618033988749895f, false),
        .handler = handler,
        .events = events,
        .content = content_options,
        .workspace = workspace,
        .virtual_result = virtual_result,
        .backgrounds = backgrounds,
        .internal_description = internal_description,
    };
    if (!frame.options.search_placeholder.length)
        frame.options.search_placeholder = cui_string("Search settings");
    if (!frame.options.reset_label.length)
        frame.options.reset_label = cui_string("Reset All");
    /* Keep the desktop splitter state intact while presenting navigation above the content. */
    bool compact = width < minimum + fmaxf(240, theme->font_size * 12);
    /* The grow owner must be able to shrink while children use the measured width. */
    cui_begin_box(ui, id,
                  (cui_box){.width = grow ? -1 : width,
                            .height = fitting ? -1 : height,
                            .clip = grow || compact || fitting});
    cui_track_bounds(ui, id, &state->bounds);
    if (compact) {
        const float sidebar_cap = 220 * density(&frame);
        const float sidebar_height = fminf(height * .4f, sidebar_cap);
        frame.stacked = true;
        frame.content_width = width;
        frame.height = sidebar_height;
        cui_begin_box(ui, part(&frame, 0, 0, 0, 40),
                      (cui_box){.width = width,
                                .height = fitting ? .4f : sidebar_height,
                                .height_percent = fitting,
                                .clip = true});
        if (fitting)
            cui_core_cap_percent_height(ui, sidebar_cap);
        sidebar(ui, &frame);
        cui_end_box(ui);
        frame.height = fmaxf(1, height - sidebar_height);
        cui_begin_box(
            ui, part(&frame, 0, 0, 0, 41),
            (cui_box){.width = width, .height = fitting ? -1 : frame.height, .clip = true});
        content(ui, &frame);
        cui_end_box(ui);
        cui_end_box(ui);
        return result;
    }
    cui_resizable_panel panels[2] = {
        {.id = part(&frame, 0, 0, 0, 40),
         .initial_size = state->sidebar_width,
         .has_initial_size = true,
         .minimum = minimum,
         .maximum = maximum,
         .custom_range = true,
         .content = sidebar,
         .content_user = &frame},
        {.id = part(&frame, 0, 0, 0, 41), .content = content, .content_user = &frame}};
    float old_width = state->sidebar_width;
    cui_resizable_error error =
        cui_resizable(ui, part(&frame, 0, 0, 0, 42), theme, &state->resize, panels, 2,
                      (cui_resizable_options){.extent = width,
                                              .cross_size = fitting ? 0 : height,
                                              .now_seconds = cui_frame_time(ui),
                                              .key_step = 10});
    state->sidebar_width = state->resize.slots[0].size;
    result.resized = old_width != state->sidebar_width;
    result.invalid |= error == CUI_RESIZABLE_INVALID || error == CUI_RESIZABLE_CAPACITY;
    cui_end_box(ui);
    return result;
}

cui_settings_result cui_settings(cui_context *ui, cui_id id, const cui_theme *theme,
                                 const cui_setting_page *pages, size_t count,
                                 cui_settings_state *state, cui_settings_options options) {
    return settings_common(ui, id, theme, pages, count, state, options, (cui_settings_handler){0},
                           NULL, (cui_settings_content){0}, NULL, NULL, NULL, NULL, 0);
}
cui_settings_event_result cui_settings_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                              const cui_setting_page *pages, size_t count,
                                              cui_settings_state *state,
                                              cui_settings_options options,
                                              cui_settings_handler handler) {
    return cui_settings_with_content(ui, id, theme, pages, count, state, options,
                                     (cui_settings_content){0}, handler);
}

cui_settings_event_result
cui_settings_with_content(cui_context *ui, cui_id id, const cui_theme *theme,
                          const cui_setting_page *pages, size_t count, cui_settings_state *state,
                          cui_settings_options options, cui_settings_content content_options,
                          cui_settings_handler handler) {
    cui_settings_event_result out = {0};
    if (!ui || !id || !theme || !state || (!pages && count)) {
        out.result.invalid = true;
        return out;
    }
    out.result = settings_common(ui, id, theme, pages, count, state, options, handler, &out,
                                 content_options, NULL, NULL, NULL, NULL, 0);
    return out;
}

cui_settings_virtual_result
cui_settings_virtualized(cui_context *ui, cui_id id, const cui_theme *theme,
                         const cui_setting_page *pages, size_t count, cui_settings_state *state,
                         cui_settings_options options, cui_settings_virtual *workspace,
                         cui_settings_content content_options, cui_settings_handler handler) {
    return cui_settings_virtualized_appearance_internal(ui, id, theme, pages, count, state, options,
                                                        workspace, content_options, handler, NULL,
                                                        NULL, 0);
}

cui_settings_virtual_result cui_settings_virtualized_appearance_internal(
    cui_context *ui, cui_id id, const cui_theme *theme, const cui_setting_page *pages, size_t count,
    cui_settings_state *state, cui_settings_options options, cui_settings_virtual *workspace,
    cui_settings_content content_options, cui_settings_handler handler,
    cui_settings_backgrounds_fn_internal backgrounds,
    cui_settings_description_fn_internal internal_description, float height_limit) {
    cui_settings_virtual_result out = {0};
    out.events.result = settings_common(ui, id, theme, pages, count, state, options, handler,
                                        &out.events, content_options, workspace, &out, backgrounds,
                                        internal_description, height_limit);
    return out;
}
