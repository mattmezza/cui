/* SPDX-License-Identifier: MIT */
#include "../../src/base/cui_picker_composition_internal.h"
#include "../../src/components/cui_picker_paint_internal.h"
#include "cui/cui_components.h"
#include "cui/cui_date_time_picker.h"
#include "cui/cui_picker_events.h"
#include "cui/cui_software.h"
#include "date_semantic_details.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        checks++;                                                                                  \
        if (!(x)) {                                                                                \
            fprintf(stderr, "%s:%d %s\n", __FILE__, __LINE__, #x);                                 \
            abort();                                                                               \
        }                                                                                          \
    } while (0)
typedef struct {
    cui_context *ui;
    cui_theme theme;
    cui_date_time_picker_state s;
    cui_date_time_value v;
    cui_date_time_picker_options o;
    cui_date_time_preset p;
    cui_date_time_picker_result r;
    cui_date_time_picker_change last;
    size_t calls, change_count;
    bool events;
    cui_draw_list draw;
    cui_date_picker_popup_result popup;
    cui_date_picker_popup_event last_popup;
    size_t popups, selection_calls_at_popup;
    bool popup_events;
    const cui_text_defaults_v2 *defaults;
} fixture;
static void create(fixture *f) {
    *f = (fixture){.v = {{2024, 2, 15}, {9, 30, 45}},
                   .o = {.picker = {.viewport = {0, 0, 1000, 800}},
                         .precision = CUI_DATE_TIME_SECOND,
                         .default_time = {8, 15, 0},
                         .cleanable = true,
                         .clear_id = 33,
                         .clear_label = {"Clear", 5}}};
    f->ui = cui_create(
        (cui_config){.width = 1000, .height = 800, .max_elements = 2048, .max_commands = 4096});
    CHECK(f->ui);
    f->theme = cui_theme_light();
    f->p = (cui_date_time_preset){.id = 34, .label = {"Tomorrow", 8}, .date = {2024, 2, 16}};
    f->o.presets = &f->p;
    f->o.preset_count = 1;
    cui_date_time_picker_init(&f->s, 32, (cui_date){2024, 2, 1});
}
static void observe(void *user, const cui_date_time_picker_change *event) {
    fixture *f = user;
    CHECK(event->event.target == 31 && event->event.frame_sequence == cui_frame_sequence(f->ui));
    if (f->s.actions.picker.overlay.open)
        CHECK(f->s.time_submitted_frame == event->event.frame_sequence &&
              f->s.actions.submitted_frame == event->event.frame_sequence);
    CHECK(!cui_date_compare(event->value.date, f->v.date));
    f->last = *event;
    f->calls++;
}
static void observe_popup(void *user, const cui_date_picker_popup_event *event) {
    fixture *f = user;
    CHECK(event->event.kind == CUI_COMPONENT_EVENT_LIFECYCLE && event->event.target == 31);
    CHECK(event->event.frame_sequence == cui_frame_sequence(f->ui));
    CHECK(event->open == f->s.actions.picker.overlay.open);
    CHECK(event->event.flags ==
          (event->event.source == CUI_COMPONENT_EVENT_SOURCE_UNKNOWN
               ? CUI_COMPONENT_EVENT_HAS_FRAME
               : CUI_COMPONENT_EVENT_HAS_FRAME | CUI_COMPONENT_EVENT_HAS_INDEX |
                     CUI_COMPONENT_EVENT_HAS_SOURCE));
    f->last_popup = *event;
    f->popups++;
    f->selection_calls_at_popup = f->calls;
}
static void frame(fixture *f) {
    CHECK(cui_begin_frame(f->ui, 1000, 800, .016f));
    if (f->defaults) {
        cui_begin_box(f->ui, 0, (cui_box){.width = -1});
        CHECK(cui_set_text_defaults_v2(f->ui, *f->defaults));
    }
    if (f->popup_events) {
        cui_date_time_picker_handlers handlers = {.selection = {observe, f},
                                                  .popup = {observe_popup, f}};
        cui_date_time_picker_present_result result = cui_date_time_picker_present_events(
            f->ui, 31, &f->theme, cui_string("Date/time"), &f->s, &f->v, f->o,
            (cui_date_picker_presentation_v1){0}, handlers);
        f->r = result.selection.control;
        f->change_count = result.selection.change_count;
        f->popup = result.popup;
    } else if (f->events) {
        cui_date_time_picker_event_result event =
            cui_date_time_picker_events(f->ui, 31, &f->theme, cui_string("Date/time"), &f->s, &f->v,
                                        f->o, (cui_date_time_picker_handler){observe, f});
        f->r = event.control;
        f->change_count = event.change_count;
    } else {
        f->r =
            cui_date_time_picker(f->ui, 31, &f->theme, cui_string("Date/time"), &f->s, &f->v, f->o);
    }
    if (f->defaults)
        cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    CHECK(cui_last_error(f->ui) == CUI_OK);
    if (f->r.valid) {
        size_t count;
        const cui_semantic *nodes = cui_semantics(f->ui, &count);
        const bool open = f->s.actions.picker.overlay.open;
        CHECK(count && nodes[0].id == 31 && nodes[0].details.expanded == open);
        CHECK(cui_semantic_popup_v1(f->ui, 0) == CUI_SEMANTIC_POPUP_DIALOG);
        bool found_dialog = false;
        for (size_t i = 1; i < count; ++i) {
            if (nodes[i].id == f->o.clear_id)
                CHECK(!cui_semantic_expandable_v1(f->ui, i));
            if (nodes[i].id == 32) {
                CHECK(open && nodes[i].role == CUI_ROLE_DIALOG &&
                      cui_semantic_modal_state_v1(f->ui, i) == CUI_SEMANTIC_MODAL_ROOT);
                found_dialog = true;
            }
        }
        CHECK(found_dialog == open);
    }
}
static void activate(fixture *f, cui_id id) {
    CHECK(cui_queue_accessibility_action(f->ui, id, CUI_ACCESSIBILITY_ACTIVATE));
    frame(f);
}
static void click(fixture *f, cui_id id) {
    cui_rect bounds = cui_bounds(f->ui, id);
    CHECK(bounds.w > 0 && bounds.h > 0);
    cui_event pointer = {
        .type = CUI_EVENT_POINTER_DOWN, .x = bounds.x + bounds.w / 2, .y = bounds.y + bounds.h / 2};
    CHECK(cui_queue_event(f->ui, pointer));
    pointer.type = CUI_EVENT_POINTER_UP;
    CHECK(cui_queue_event(f->ui, pointer));
    frame(f);
}
static bool semantic(fixture *f, cui_id id) {
    size_t n;
    const cui_semantic *s = cui_semantics(f->ui, &n);
    for (size_t i = 0; i < n; i++)
        if (s[i].id == id)
            return true;
    return false;
}
static void inside(fixture *f, cui_id id) {
    cui_rect a = cui_bounds(f->ui, id), b = f->s.actions.picker.overlay.bounds;
    CHECK(a.w > 0 && a.h > 0 && isfinite(a.x) && isfinite(a.y));
    CHECK(a.x >= b.x - .01f && a.y >= b.y - .01f && a.x + a.w <= b.x + b.w + .01f &&
          a.y + a.h <= b.y + b.h + .01f);
}
static unsigned char *raster(cui_draw_list draw) {
    cui_draw_command *commands = malloc(draw.count * sizeof *commands);
    CHECK(commands);
    cui_draw_list filtered = draw;
    filtered.commands = commands;
    filtered.count = 0;
    for (size_t i = 0; i < draw.count; i++)
        if (draw.commands[i].type != CUI_DRAW_TEXT)
            commands[filtered.count++] = draw.commands[i];
    cui_software *sw = cui_software_create(1000, 800, NULL);
    CHECK(sw);
    CHECK(cui_software_render(sw, &filtered, (cui_color){0, 0, 0, 255}));
    unsigned w, h;
    const unsigned char *data = cui_software_pixels(sw, &w, &h);
    CHECK(w == 1000 && h == 800);
    unsigned char *copy = malloc(w * h * 4);
    CHECK(copy);
    memcpy(copy, data, w * h * 4);
    cui_software_destroy(sw);
    free(commands);
    return copy;
}
static void geometry(void) {
    for (unsigned months = 1; months <= 3; months++)
        for (unsigned mode = 0; mode < 4; mode++) {
            fixture f;
            create(&f);
            f.o.picker.calendar.months = months;
            f.o.precision = mode & 1 ? CUI_DATE_TIME_SECOND : CUI_DATE_TIME_MINUTE;
            f.o.twelve_hour = (mode & 2) != 0;
            frame(&f);
            CHECK(f.r.valid);
            activate(&f, 31);
            frame(&f);
            CHECK(f.s.actions.picker.overlay.open && f.r.valid);
            cui_id time = cui_date_time_picker_time_id(31);
            inside(&f, time);
            inside(&f, 34);
            for (unsigned i = 0; i < 4; i++) {
                bool shown = (i != 2 || (mode & 1)) && (i != 3 || (mode & 2));
                CHECK(semantic(&f, cui_time_segment_id(time, i)) == shown);
                if (shown)
                    inside(&f, cui_time_segment_id(time, i));
            }
            unsigned char *pixels = raster(f.draw);
            CHECK(pixels[3] == 255);
            free(pixels);
            cui_destroy(f.ui);
        }
    fixture f;
    create(&f);
    f.o.picker.viewport.w = 180;
    cui_date_time_picker_state before = f.s;
    cui_date_time_value value = f.v;
    frame(&f);
    CHECK(!f.r.valid && !memcmp(&before, &f.s, sizeof before) &&
          !memcmp(&value, &f.v, sizeof value));
    CHECK(!semantic(&f, 31));
    cui_destroy(f.ui);
}
static cui_size clock_measure(void *user, cui_str text, float size, cui_text_style style) {
    (void)user;
    const bool wide_number = style.family == 7 && text.length == 2 && !memcmp(text.data, "59", 2);
    return (cui_size){size * (wide_number ? 3 : text.length * .6f), size * 1.3f};
}

static const cui_draw_command *time_text(const fixture *f, const char *name, cui_rect inside) {
    const size_t length = strlen(name);
    for (size_t i = 0; i < f->draw.count; i++) {
        const cui_draw_command *cmd = &f->draw.commands[i];
        if (cmd->type == CUI_DRAW_TEXT && cmd->text.length == length &&
            !memcmp(cmd->text.data, name, length) && cmd->bounds.x >= inside.x - .01f &&
            cmd->bounds.y >= inside.y - .01f &&
            cmd->bounds.x + cmd->bounds.w <= inside.x + inside.w + .01f &&
            cmd->bounds.y +
                    cui_measure_text_ex(f->ui, cmd->text, cmd->font_size, cmd->text_style).height <=
                inside.y + inside.h + .01f)
            return cmd;
    }
    return NULL;
}

static void scoped_time(void) {
    fixture f;
    create(&f);
    cui_destroy(f.ui);
    f.ui = cui_create((cui_config){.width = 1000,
                                   .height = 800,
                                   .max_elements = 2048,
                                   .max_commands = 4096,
                                   .measure_styled = clock_measure});
    CHECK(f.ui);
    f.o.twelve_hour = true;
    f.o.time_label = cui_string("When");
    f.o.picker.viewport.w = 560;
    f.events = true;
    frame(&f);
    activate(&f, 31);
    cui_id hour = cui_time_segment_id(cui_date_time_picker_time_id(31), 0);
    cui_id minute = cui_time_segment_id(cui_date_time_picker_time_id(31), 1);
    cui_id period = cui_time_segment_id(cui_date_time_picker_time_id(31), 3);
    CHECK(f.s.actions.picker.overlay.open);
    cui_rect before = cui_bounds(f.ui, minute);
    cui_rect popup_before = f.s.actions.picker.overlay.bounds;
    const cui_text_defaults_v2 style = {.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                  CUI_TEXT_DEFAULT_LINE_HEIGHT |
                                                  CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT,
                                        .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                                        .font_size = 30,
                                        .line_height = 44};
    f.defaults = &style;
    frame(&f);
    CHECK(f.s.actions.picker.overlay.open && f.calls == 0 && f.change_count == 0);
    cui_rect popup = f.s.actions.picker.overlay.bounds;
    CHECK(popup.w > popup_before.w && popup.h > popup_before.h);
    cui_rect cell = cui_bounds(f.ui, minute);
    CHECK(cell.w >= 94 && cell.h == 48 && cell.w > before.w && cell.h > before.h);
    inside(&f, hour);
    inside(&f, minute);
    inside(&f, period);
    inside(&f, 34);
    const cui_draw_command *label = time_text(&f, "30", cell);
    CHECK(label && label->font_size == 30 && label->bounds.h == 44 &&
          label->text_style.family == 7 && label->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
    CHECK(fabsf(label->bounds.y + 39 * .5f - (cell.y + cell.h * .5f)) < .01f);
    label = time_text(&f, "AM", cui_bounds(f.ui, period));
    CHECK(label && label->text_style.family == 7);
    label = time_text(&f, "When", popup);
    CHECK(label && label->text_style.family == 7);
    const cui_rect button = cui_bounds(f.ui, 34);
    CHECK(button.h >= 44 && time_text(&f, "Tomorrow", button));
    click(&f, minute);
    CHECK(cui_focused(f.ui) == minute);
    CHECK(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_UP}));
    frame(&f);
    CHECK(f.v.time.minute == 31 && f.change_count == 1 && f.calls == 1 &&
          cui_bounds(f.ui, minute).w == cell.w);
    f.defaults = NULL;
    frame(&f);
    CHECK(cui_focused(f.ui) == minute && f.v.time.minute == 31 && f.calls == 1);
    CHECK(cui_bounds(f.ui, minute).w == before.w && cui_bounds(f.ui, minute).h == before.h);
    cui_destroy(f.ui);
}
static void supported_metrics(void) {
    const float cells[] = {20, 32, 64, 128};
    for (unsigned theme = 0; theme < 3; theme++)
        for (unsigned cell = 0; cell < 4; cell++) {
            fixture f;
            create(&f);
            f.theme = theme == 0   ? cui_theme_light()
                      : theme == 1 ? cui_theme_dark()
                                   : cui_theme_high_contrast();
            f.o.picker.calendar.cell_size = cells[cell];
            f.o.picker.calendar.months = 2;
            frame(&f);
            if (cell >= 3) {
                CHECK(!f.r.valid && !semantic(&f, 31));
            } else {
                CHECK(f.r.valid);
                activate(&f, 31);
                frame(&f);
                inside(&f, cui_date_time_picker_time_id(31));
                inside(&f, 34);
                inside(&f, cui_calendar_day_id(cui_date_picker_calendar_id(31), f.v.date));
                unsigned char *pixels = raster(f.draw);
                free(pixels);
            }
            cui_destroy(f.ui);
        }
    fixture f;
    create(&f);
    cui_date_time_preset presets[8];
    for (unsigned i = 0; i < 8; i++) {
        presets[i] = f.p;
        presets[i].id = 100 + i;
    }
    f.o.presets = presets;
    f.o.preset_count = 8;
    frame(&f);
    CHECK(f.r.valid);
    activate(&f, 31);
    frame(&f);
    for (unsigned i = 0; i < 8; i++)
        inside(&f, presets[i].id);
    cui_destroy(f.ui);
}
static void interactions(void) {
    fixture f;
    create(&f);
    frame(&f);
    activate(&f, 31);
    frame(&f);
    cui_id time = cui_date_time_picker_time_id(31), hour = cui_time_segment_id(time, 0);
    cui_focus(f.ui, hour);
    CHECK(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_TEXT, .text = {'1'}}));
    frame(&f);
    CHECK(f.s.time_field.digit_count == 1 && f.v.time.hour == 1);
    frame(&f);
    CHECK(f.s.time_field.digit_count == 1);
    CHECK(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_TEXT, .text = {'2'}}));
    frame(&f);
    CHECK(f.v.time.hour == 12 && f.s.time_field.digit_count == 0);
    CHECK(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    frame(&f);
    CHECK(cui_focused(f.ui) != 31 && cui_focused(f.ui) != 33);
    activate(&f, 34);
    CHECK(f.v.date.day == 16 && f.v.time.hour == 12 && !f.s.actions.picker.overlay.open);
    CHECK(cui_focused(f.ui) == 31);
    activate(&f, 33);
    CHECK(!cui_date_valid(f.v.date) && f.v.time.hour == 8 && !semantic(&f, 33));
    f.o.picker.disabled = true;
    frame(&f);
    CHECK(!f.s.actions.picker.overlay.open);
    cui_destroy(f.ui);
}
static void styled_observer(void) {
    fixture f, old;
    create(&f);
    create(&old);
    f.events = true;
    frame(&f);
    frame(&old);
    click(&f, 31);
    click(&old, 31);
    CHECK(f.calls == 0);
    cui_id next = cui_calendar_day_id(cui_date_picker_calendar_id(31), (cui_date){2024, 2, 16});
    click(&f, next);
    click(&old, next);
    CHECK(f.calls == 1 && f.change_count == 1 && f.last.previous.date.day == 15 &&
          f.last.value.date.day == 16);
    CHECK(f.r.source_change && old.r.source_change && f.r.value_changed && old.r.value_changed);
    CHECK(!cui_date_compare(f.v.date, old.v.date) && cui_focused(f.ui) == cui_focused(old.ui));
    CHECK(f.draw.count == old.draw.count);
    click(&f, next);
    click(&old, next);
    CHECK(f.r.confirmed && old.r.confirmed && !f.change_count && f.calls == 1);
    CHECK(!f.s.actions.picker.overlay.open && !old.s.actions.picker.overlay.open);

    CHECK(cui_queue_accessibility_action(f.ui, 33, CUI_ACCESSIBILITY_ACTIVATE));
    f.o.picker.disabled = true;
    frame(&f);
    CHECK(!f.r.source_change && !f.change_count && f.calls == 1 && f.v.date.day == 16);
    f.o.picker.disabled = false;
    frame(&f);
    CHECK(cui_queue_accessibility_action(f.ui, 33, CUI_ACCESSIBILITY_ACTIVATE));
    CHECK(cui_begin_frame(f.ui, 1000, 800, .016f));
    cui_begin_box(f.ui, 300, (cui_box){.inert = true});
    cui_date_time_picker_event_result passive =
        cui_date_time_picker_events(f.ui, 31, &f.theme, cui_string("Date/time"), &f.s, &f.v, f.o,
                                    (cui_date_time_picker_handler){observe, &f});
    CHECK(!passive.control.valid && !passive.change_count && f.calls == 1);
    cui_end_box(f.ui);
    (void)cui_end_frame(f.ui);
    CHECK(cui_begin_frame(f.ui, 1000, 800, .016f));
    (void)cui_end_frame(f.ui); /* Omit the picker and consume no queued callback. */
    frame(&f);
    CHECK(f.calls == 1 && f.v.date.day == 16);
    cui_destroy(f.ui);
    cui_destroy(old.ui);
}
static bool trigger_border(cui_draw_list draw, cui_rect bounds, cui_color color) {
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *cmd = &draw.commands[i];
        if (cmd->type == CUI_DRAW_BORDER && cmd->bounds.x == bounds.x &&
            cmd->bounds.y == bounds.y && cmd->bounds.w == bounds.w && cmd->bounds.h == bounds.h &&
            cmd->color.r == color.r && cmd->color.g == color.g && cmd->color.b == color.b &&
            cmd->color.a == color.a)
            return true;
    }
    return false;
}
static void styled_trigger_presentation(void) {
    for (unsigned mode = 0; mode < 3; ++mode) {
        fixture f;
        create(&f);
        f.theme.focus = (cui_color){31, 82, 216, 255};
        cui_date_picker_state simple;
        cui_date_picker_actions_state actions;
        cui_date_picker_init(&simple, 32, f.v.date);
        cui_date_picker_actions_init(&actions, 32, f.v.date);
        cui_date_picker_value value = {.dates = {.start = f.v.date}};
        cui_date_picker_presentation_v1 style = {.pattern = cui_string("%d %b %Y")};
        cui_date_picker_actions_options options = {
            .picker = f.o.picker, .cleanable = true, .clear_id = 33, .clear_label = {"Clear", 5}};
        bool *open = mode == 0   ? &simple.overlay.open
                     : mode == 1 ? &actions.picker.overlay.open
                                 : &f.s.actions.picker.overlay.open;
        for (unsigned step = 0; step < 7; ++step) {
            if (step == 1) {
                style.design_size = CUI_DESIGN_XS;
                style.minimal = true;
            } else if (step == 2) {
                style.design_size = CUI_DESIGN_LG;
                CHECK(cui_queue_event(f.ui,
                                      (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
            } else if (step == 3)
                style.hide_focus_ring = true;
            else if (step == 4)
                CHECK(cui_queue_accessibility_action(f.ui, 31, CUI_ACCESSIBILITY_ACTIVATE));
            else if (step == 5)
                style.design_size = CUI_DESIGN_2XL;
            CHECK(cui_begin_frame(f.ui, 1000, 800, .016f));
            if (mode == 0)
                (void)cui_date_picker_present_v1(f.ui, 31, &f.theme, cui_string("Appointment"),
                                                 &simple, &value.dates, f.o.picker,
                                                 (cui_date_picker_calendar_options){0}, style,
                                                 (cui_date_selection_handler){0});
            else if (mode == 1)
                CHECK(cui_date_picker_actions_present_v1(
                          f.ui, 31, &f.theme, cui_string("Appointment"), &actions, &value, options,
                          style, (cui_date_picker_actions_handler){0})
                          .control.valid);
            else
                CHECK(cui_date_time_picker_present_v1(f.ui, 31, &f.theme, cui_string("Appointment"),
                                                      &f.s, &f.v, f.o, style,
                                                      (cui_date_time_picker_handler){observe, &f})
                          .control.valid);
            f.draw = cui_end_frame(f.ui);
            CHECK(cui_last_error(f.ui) == CUI_OK && *open == (step >= 4) && !f.calls);
            cui_rect bounds = cui_bounds(f.ui, 31);
            float expected_height = step >= 5 ? 56 : step >= 2 ? 40 : step == 1 ? 20 : 32;
            CHECK(bounds.w == 240 && bounds.h == expected_height);
            if (mode)
                CHECK(cui_bounds(f.ui, 33).h == expected_height);
            if (step == 0 || step == 1)
                CHECK(trigger_border(f.draw, bounds, f.theme.border) == (step == 0));
            if (step == 2 || step == 3) {
                CHECK(cui_focused(f.ui) == 31);
                CHECK(trigger_border(f.draw, bounds, f.theme.focus) == (step == 2));
            }
            if (step >= 5) {
                float placed = cui_bounds(f.ui, 32).y;
                CHECK(placed == bounds.y + (step == 5 ? 40 : 56) + 4);
                CHECK(cui_needs_redraw(f.ui) == (step == 5));
            }
        }
        cui_destroy(f.ui);
    }
}
static void legacy_time_equivalence(void) {
    fixture a, b;
    create(&a);
    create(&b);
    cui_time_state states[2] = {{0}, {0}};
    cui_time times[2] = {{9, 30, 45}, {9, 30, 45}};
    for (unsigned stage = 0; stage < 2; stage++) {
        if (stage)
            for (unsigned i = 0; i < 2; i++) {
                cui_context *ui = i ? b.ui : a.ui;
                cui_focus(ui, cui_time_segment_id(51, 1));
                CHECK(cui_queue_event(ui,
                                      (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_UP}));
            }
        for (unsigned i = 0; i < 2; i++) {
            fixture *f = i ? &b : &a;
            CHECK(cui_begin_frame(f->ui, 1000, 800, .016f));
            cui_time_options o = {.seconds = true, .twelve_hour = true};
            if (i) {
                (void)cui_picker_time_reduce(f->ui, 51, cui_string("Time"), &states[i], &times[i],
                                             o);
                cui_picker_time_submit(f->ui, 51, cui_string("Time"), &states[i], &times[i], o);
                cui_picker_time_paint(f->ui, 51, &f->theme, &times[i], o);
            } else
                (void)cui_time_field(f->ui, 51, &f->theme, cui_string("Time"), &states[i],
                                     &times[i], o);
            f->draw = cui_end_frame(f->ui);
            CHECK(cui_last_error(f->ui) == CUI_OK);
        }
        CHECK(times[0].hour == times[1].hour && times[0].minute == times[1].minute &&
              times[0].second == times[1].second);
        size_t na, nb;
        const cui_semantic *sa = cui_semantics(a.ui, &na), *sb = cui_semantics(b.ui, &nb);
        CHECK(na == nb);
        for (size_t j = 0; j < na; j++) {
            CHECK(sa[j].id == sb[j].id && sa[j].role == sb[j].role &&
                  sa[j].disabled == sb[j].disabled);
            CHECK(sa[j].name.length == sb[j].name.length &&
                  !memcmp(sa[j].name.data, sb[j].name.data, sa[j].name.length));
            CHECK(sa[j].value == sb[j].value && sa[j].focused == sb[j].focused &&
                  sa[j].checked == sb[j].checked &&
                  sa[j].tab_stop_disabled == sb[j].tab_stop_disabled);
            CHECK(details_equal(&sa[j].details, &sb[j].details));
        }
        unsigned char *pa = raster(a.draw), *pb = raster(b.draw);
        CHECK(!memcmp(pa, pb, 1000 * 800 * 4));
        free(pa);
        free(pb);
    }
    cui_destroy(a.ui);
    cui_destroy(b.ui);
}
#ifdef CUI_DATETIME_GUIDE_AVAILABLE
void example_datetime_init(cui_date_time_picker_state *, cui_date_time_value *);
cui_date_time_picker_result example_datetime_frame(cui_context *, const cui_theme *,
                                                   cui_date_time_picker_state *,
                                                   cui_date_time_value *, cui_rect);
static void guide_example(void) {
    fixture f;
    create(&f);
    example_datetime_init(&f.s, &f.v);
    CHECK(cui_begin_frame(f.ui, 1000, 800, .016f));
    cui_date_time_picker_result r =
        example_datetime_frame(f.ui, &f.theme, &f.s, &f.v, (cui_rect){0, 0, 1000, 800});
    cui_end_frame(f.ui);
    CHECK(r.valid && cui_last_error(f.ui) == CUI_OK);
    CHECK(cui_queue_accessibility_action(f.ui, 701, CUI_ACCESSIBILITY_ACTIVATE));
    CHECK(cui_begin_frame(f.ui, 1000, 800, .016f));
    r = example_datetime_frame(f.ui, &f.theme, &f.s, &f.v, (cui_rect){0, 0, 1000, 800});
    cui_end_frame(f.ui);
    CHECK(r.valid && cui_last_error(f.ui) == CUI_OK && f.s.actions.picker.overlay.open);
    cui_destroy(f.ui);
}
#endif
static void popup_observer(void) {
    fixture f;
    create(&f);
    f.popup_events = true;
    frame(&f);
    click(&f, 31);
    CHECK(f.popup.open && f.popup.changed && f.popup.event_count == 1 &&
          f.last_popup.reason == CUI_DATE_PICKER_POPUP_TRIGGER);
    const cui_id day =
        cui_calendar_day_id(cui_date_picker_calendar_id(31), (cui_date){2024, 2, 16});
    click(&f, day);
    CHECK(f.popup.open && !f.popup.changed && f.change_count == 1);
    click(&f, day);
    CHECK(!f.popup.open && f.popup.event_count == 1 && !f.change_count &&
          f.last_popup.reason == CUI_DATE_PICKER_POPUP_SELECTION);
    click(&f, 31);
    activate(&f, 34);
    CHECK(!f.popup.open && f.popup.event_count == 1 && !f.change_count &&
          f.last_popup.reason == CUI_DATE_PICKER_POPUP_PRESET);
    click(&f, 31);
    f.o.picker.viewport = (cui_rect){0};
    frame(&f);
    CHECK(f.popup.open && !f.popup.changed && !f.r.valid);
    cui_destroy(f.ui);
}

int main(void) {
#ifdef CUI_DATETIME_GUIDE_AVAILABLE
    guide_example();
#endif
    geometry();
    supported_metrics();
    scoped_time();
    interactions();
    styled_observer();
    popup_observer();
    styled_trigger_presentation();
    legacy_time_equivalence();
    printf("PASS: %u Styled DateTime assertions\n", checks);
    return 0;
}
