/* SPDX-License-Identifier: MIT */
#include "cui/cui_picker_events.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
    cui_context *ui;
    cui_calendar_state state;
    cui_date_selection selection;
    cui_calendar_options options;
    cui_date_selection_change copies[16];
    size_t calls, policy_calls, policy_at_callback, semantic_at_callback;
    unsigned mode; /* Styled, Base, reduce-only with caller-owned submission. */
    bool inert, layout, omit, deny_weekends, request_omit, range_entry;
    cui_str date_entry_unavailable;
    cui_draw_list draw;
} fixture;
static bool policy(void *user, cui_date date) {
    fixture *f = user;
    ++f->policy_calls;
    return f->deny_weekends && (cui_date_weekday(date) == 0 || cui_date_weekday(date) == 6);
}
static void observe(void *user, const cui_date_selection_change *e) {
    fixture *f = user;
    assert(f->calls < 16);
    assert(e->event.kind == CUI_COMPONENT_EVENT_CHANGE && e->event.target == 10);
    assert(e->event.flags == CUI_COMPONENT_EVENT_HAS_FRAME && e->event.frame_sequence > 0);
    assert(e->event.source == CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
    assert(!cui_date_compare(e->value.start, f->selection.start));
    assert(!cui_date_compare(e->value.end, f->selection.end));
    f->copies[f->calls++] = *e;
    f->policy_at_callback = f->policy_calls;
    f->request_omit = true; /* Unrelated flag only; apply after outer return. */
    (void)cui_semantics(f->ui, &f->semantic_at_callback);
}
static cui_calendar_event_result frame(fixture *f, bool facade, bool observer) {
    assert(cui_begin_frame(f->ui, 1000, 700, .016f));
    cui_begin_box(f->ui, 1000, (cui_box){.inert = f->inert, .layout_only = f->layout});
    cui_calendar_event_result r = {0};
    cui_theme theme = cui_theme_light();
    cui_date_selection_handler h = {observer ? observe : NULL, f};
    if (!f->omit) {
        if (f->mode == 0) {
            if (facade)
                r = cui_calendar_events(f->ui, 10, &theme, &f->state, &f->selection, f->options, h);
            else
                r.control = cui_calendar(f->ui, 10, &theme, &f->state, &f->selection, f->options);
        } else if (f->mode == 1) {
            if (facade)
                r = cui_base_calendar_events(f->ui, 10, &f->state, &f->selection, f->options, h);
            else
                r.control = cui_base_calendar(f->ui, 10, &f->state, &f->selection, f->options);
        } else {
            if (facade)
                r = cui_calendar_reduce_events(f->ui, 10, &f->state, &f->selection, f->options, h);
            else
                r.control = cui_calendar_reduce(f->ui, 10, &f->state, &f->selection, f->options);
            if (r.change_count)
                assert(!f->semantic_at_callback);
            cui_calendar_submit(f->ui, 10, &f->state, f->selection, f->options);
        }
        if (r.change_count && f->mode != 2)
            assert(f->policy_at_callback == f->policy_calls);
        if (f->mode) {
            size_t n;
            const cui_semantic *s = cui_semantics(f->ui, &n);
            for (size_t i = 0; i < n; ++i) {
                cui_begin_box(f->ui, s[i].id, (cui_box){.width = 32, .height = 24});
                cui_end_box(f->ui);
            }
        }
    }
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
    return r;
}
static void init(fixture *f, unsigned mode) {
    memset(f, 0, sizeof *f);
    f->mode = mode;
    f->ui = cui_create((cui_config){.max_elements = 256, .max_commands = 512});
    assert(f->ui);
    f->selection.start = (cui_date){2024, 2, 15};
    cui_calendar_init(&f->state, f->selection.start);
    f->options = (cui_calendar_options){.is_disabled = policy, .disabled_user = f};
    frame(f, false, false);
    cui_focus(f->ui, cui_calendar_day_id(10, f->state.cursor));
}
static void finish(fixture *f) {
    cui_destroy(f->ui);
}
static void key(fixture *f, cui_key k) {
    assert(cui_queue_event(f->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = k}));
}
static void click(fixture *f, cui_id id) {
    cui_rect b = cui_bounds(f->ui, id);
    assert(b.w > 0 && b.h > 0);
    cui_event e = {.type = CUI_EVENT_POINTER_DOWN, .x = b.x + b.w / 2, .y = b.y + b.h / 2};
    assert(cui_queue_event(f->ui, e));
    e.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f->ui, e));
}
static void equal(fixture *a, fixture *b, cui_calendar_result x, cui_calendar_result y) {
    assert(x.changed == y.changed && x.activated == y.activated && x.navigated == y.navigated);
    assert(!cui_date_compare(a->selection.start, b->selection.start));
    assert(!cui_date_compare(a->selection.end, b->selection.end));
    /* Struct padding is unspecified after assignments, including calendar init. */
    assert(!cui_date_compare(a->state.month, b->state.month));
    assert(!cui_date_compare(a->state.cursor, b->state.cursor));
    assert(a->state.selecting_end == b->state.selecting_end && a->state.view == b->state.view);
    assert(a->state.year_page == b->state.year_page &&
           a->state.year_cursor == b->state.year_cursor &&
           a->state.month_cursor == b->state.month_cursor);
    assert(a->policy_calls == b->policy_calls && cui_focused(a->ui) == cui_focused(b->ui));
    assert(a->draw.count == b->draw.count);
    for (size_t i = 0; i < a->draw.count; ++i) {
        const cui_draw_command *p = a->draw.commands + i, *q = b->draw.commands + i;
        assert(p->type == q->type && !memcmp(&p->bounds, &q->bounds, sizeof p->bounds));
        assert(!memcmp(&p->color, &q->color, sizeof p->color) && p->text.length == q->text.length);
        if (p->text.length)
            assert(!memcmp(p->text.data, q->text.data, p->text.length));
    }
    size_t na, nb;
    const cui_semantic *sa = cui_semantics(a->ui, &na), *sb = cui_semantics(b->ui, &nb);
    assert(na == nb);
    for (size_t i = 0; i < na; ++i)
        assert(sa[i].id == sb[i].id && sa[i].role == sb[i].role &&
               sa[i].details.selected == sb[i].details.selected);
}
static cui_calendar_event_result paired(fixture *a, fixture *b, bool observer) {
    cui_calendar_event_result x = frame(a, false, false), y = frame(b, true, observer);
    equal(a, b, x.control, y.control);
    return y;
}
static void keyboard(unsigned mode) {
    fixture a, b;
    init(&a, mode);
    init(&b, mode);
    key(&a, CUI_KEY_RIGHT);
    key(&b, CUI_KEY_RIGHT);
    cui_calendar_event_result r = paired(&a, &b, true);
    assert(r.control.navigated && !r.change_count && b.selection.start.day == 15);
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    r = paired(&a, &b, true);
    assert(r.control.changed && r.change_count == 1 && b.selection.start.day == 16);
    if (mode != 2)
        assert(b.semantic_at_callback > 0);
    assert(b.request_omit && !b.omit);
    cui_date_selection_change saved = b.copies[0];
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    r = paired(&a, &b, true);
    assert(r.control.activated && !r.change_count);
    key(&a, CUI_KEY_RIGHT);
    key(&b, CUI_KEY_RIGHT);
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    key(&a, CUI_KEY_RIGHT);
    key(&b, CUI_KEY_RIGHT);
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    r = paired(&a, &b, true);
    assert(r.change_count == 1 && b.selection.start.day == 18);
    key(&a, CUI_KEY_LEFT);
    key(&b, CUI_KEY_LEFT);
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    key(&a, CUI_KEY_RIGHT);
    key(&b, CUI_KEY_RIGHT);
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    r = paired(&a, &b, true);
    assert(!r.change_count); /* Net-zero selection batch. */
    key(&a, CUI_KEY_RIGHT);
    key(&b, CUI_KEY_RIGHT);
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    r = paired(&a, &b, false);
    assert(r.control.changed && !r.change_count);
    assert(saved.previous.start.day == 15 && saved.value.start.day == 16);
    a.options.disabled = b.options.disabled = true;
    key(&a, CUI_KEY_RIGHT);
    key(&b, CUI_KEY_RIGHT);
    r = paired(&a, &b, true);
    assert(!r.change_count);
    a.options.disabled = b.options.disabled = false;
    a.inert = b.inert = true;
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    assert(!paired(&a, &b, true).change_count);
    a.inert = b.inert = false;
    a.layout = b.layout = true;
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    assert(!paired(&a, &b, true).change_count);
    a.layout = b.layout = false;
    /* Passive presentation repair, including disabled maintenance, is not selection. */
    a.state.month = b.state.month = (cui_date){0};
    a.state.cursor = b.state.cursor = (cui_date){0};
    a.options.disabled = b.options.disabled = true;
    assert(!paired(&a, &b, true).change_count && cui_date_valid(b.state.month));
    a.omit = b.omit = b.request_omit;
    assert(!paired(&a, &b, true).change_count);
    finish(&a);
    finish(&b);
    assert(saved.previous.start.day == 15 && saved.value.start.day == 16);
}
static void range_and_chooser(void) {
    fixture a, b;
    init(&a, 0);
    init(&b, 0);
    a.options.range = b.options.range = true;
    click(&a, cui_calendar_day_id(10, (cui_date){2024, 2, 20}));
    click(&b, cui_calendar_day_id(10, (cui_date){2024, 2, 20}));
    assert(paired(&a, &b, true).change_count == 1 && b.state.selecting_end);
    click(&a, cui_calendar_day_id(10, (cui_date){2024, 2, 10}));
    click(&b, cui_calendar_day_id(10, (cui_date){2024, 2, 10}));
    assert(paired(&a, &b, true).change_count == 1 && !b.state.selecting_end);
    assert(b.selection.start.day == 10 && b.selection.end.day == 20);
    click(&a, cui_calendar_navigation_id(10, 5));
    click(&b, cui_calendar_navigation_id(10, 5));
    assert(!paired(&a, &b, true).change_count && b.state.view == CUI_CALENDAR_YEARS);
    click(&a, cui_calendar_year_id(10, 2024));
    click(&b, cui_calendar_year_id(10, 2024));
    assert(!paired(&a, &b, true).change_count && b.state.view == CUI_CALENDAR_MONTHS);
    click(&a, cui_calendar_month_id(10, 3));
    click(&b, cui_calendar_month_id(10, 3));
    assert(!paired(&a, &b, true).change_count && b.state.month.month == 3);
    a.deny_weekends = b.deny_weekends = true;
    a.options.minimum = b.options.minimum = (cui_date){2024, 3, 1};
    a.options.maximum = b.options.maximum = (cui_date){2024, 3, 20};
    paired(&a, &b, true);
    click(&a, cui_calendar_day_id(10, (cui_date){2024, 3, 2}));
    click(&b, cui_calendar_day_id(10, (cui_date){2024, 3, 2}));
    assert(!paired(&a, &b, true).change_count && b.calls == 2);
    finish(&a);
    finish(&b);
}
static void admission(void) {
    fixture f;
    init(&f, 0);
    cui_calendar_state state = f.state;
    cui_date_selection value = f.selection;
    assert(cui_begin_frame(f.ui, 1000, 700, .016f));
    cui_date_selection_handler h = {observe, &f};
    assert(!cui_calendar_reduce_events(f.ui, 0, &f.state, &f.selection, f.options, h).change_count);
    assert(!cui_base_calendar_events(f.ui, 10, NULL, &f.selection, f.options, h).change_count);
    assert(!cui_calendar_events(f.ui, 10, NULL, &f.state, &f.selection, f.options, h).change_count);
    assert(!memcmp(&state, &f.state, sizeof state) && !memcmp(&value, &f.selection, sizeof value));
    assert(!f.calls);
    cui_end_frame(f.ui);
    finish(&f);
}
typedef struct {
    fixture f;
    cui_date_picker_state picker;
    cui_date_picker_options options;
    cui_date_picker_calendar_options extension;
    bool base, extended, open_at_callback, observe_popup;
    cui_date_picker_popup_result popup;
    cui_date_picker_popup_event popup_events[20];
    size_t popup_count, calls_at_popup;
    cui_id focus_at_callback;
} date_fixture;
static void date_observe(void *user, const cui_date_selection_change *e) {
    date_fixture *d = user;
    fixture *f = &d->f;
    assert(f->calls < 16);
    assert(e->event.target == 31 && e->event.kind == CUI_COMPONENT_EVENT_CHANGE);
    assert(e->event.flags == CUI_COMPONENT_EVENT_HAS_FRAME && e->event.frame_sequence > 0);
    assert(e->event.source == CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
    f->copies[f->calls++] = *e;
    f->request_omit = true;
    d->open_at_callback = d->picker.overlay.open;
    d->focus_at_callback = cui_focused(f->ui);
}
static void date_popup_observe(void *user, const cui_date_picker_popup_event *event) {
    date_fixture *d = user;
    assert(d->popup_count < sizeof d->popup_events / sizeof d->popup_events[0]);
    assert(event->event.kind == CUI_COMPONENT_EVENT_LIFECYCLE && event->event.target == 31);
    assert(event->event.flags & CUI_COMPONENT_EVENT_HAS_FRAME);
    assert(event->event.frame_sequence == cui_frame_sequence(d->f.ui));
    assert(event->open == d->picker.overlay.open);
    d->popup_events[d->popup_count++] = *event;
    d->calls_at_popup = d->f.calls;
}
static cui_calendar_event_result date_frame(date_fixture *d, bool facade, bool observer) {
    fixture *f = &d->f;
    assert(cui_begin_frame(f->ui, 1000, 700, .016f));
    cui_theme theme = cui_theme_light();
    cui_calendar_event_result r = {0};
    cui_date_selection_handler h = {observer ? date_observe : NULL, d};
    cui_date_picker_handlers handlers = {.selection = h,
                                         .popup = {observer ? date_popup_observe : NULL, d}};
    d->popup = (cui_date_picker_popup_result){0};
    cui_begin_box(f->ui, 1000, (cui_box){.inert = f->inert, .layout_only = f->layout});
    if (!f->omit) {
        if (d->base) {
            if (d->observe_popup && facade) {
                cui_base_date_picker_present_result presented = cui_base_date_picker_present_events(
                    f->ui, 31, 10, cui_string("Date"), &d->picker, &f->selection, d->options,
                    d->extension, handlers);
                r = presented.selection;
                d->popup = presented.popup;
            } else if (d->extended && facade)
                r = cui_base_date_picker_ex_events(f->ui, 31, 10, cui_string("Date"), &d->picker,
                                                   &f->selection, d->options, d->extension, h);
            else if (d->extended)
                r.control = cui_base_date_picker_ex(f->ui, 31, 10, cui_string("Date"), &d->picker,
                                                    &f->selection, d->options, d->extension);
            else if (facade)
                r = cui_base_date_picker_events(f->ui, 31, 10, cui_string("Date"), &d->picker,
                                                &f->selection, d->options, h);
            else
                r.control = cui_base_date_picker(f->ui, 31, 10, cui_string("Date"), &d->picker,
                                                 &f->selection, d->options);
            if (d->picker.overlay.open) {
                cui_overlay_set_bounds(&d->picker.overlay, (cui_rect){0, 30, 900, 600});
                if (cui_overlay_begin(f->ui, &d->picker.overlay)) {
                    if (d->extended)
                        cui_calendar_submit_ex(f->ui, 10, &d->picker.calendar, f->selection,
                                               d->options.calendar, d->extension.presentation);
                    else
                        cui_calendar_submit(f->ui, 10, &d->picker.calendar, f->selection,
                                            d->options.calendar);
                    cui_overlay_end(f->ui);
                }
            }
            size_t n;
            const cui_semantic *sem = cui_semantics(f->ui, &n);
            for (size_t i = 0; i < n; ++i) {
                cui_begin_box(f->ui, sem[i].id, (cui_box){.width = 32, .height = 24});
                cui_end_box(f->ui);
            }
        } else if (d->observe_popup && facade) {
            cui_date_picker_present_result presented = cui_date_picker_present_events(
                f->ui, 31, &theme, cui_string("Date"), &d->picker, &f->selection, d->options,
                d->extension, (cui_date_picker_presentation_v1){0}, handlers);
            r.control.changed = presented.selection.changed;
            r.change_count = presented.selection.change_count;
            d->popup = presented.popup;
        } else if (d->observe_popup) {
            r.control.changed =
                cui_date_picker_present_v1(f->ui, 31, &theme, cui_string("Date"), &d->picker,
                                           &f->selection, d->options, d->extension,
                                           (cui_date_picker_presentation_v1){0},
                                           (cui_date_selection_handler){0})
                    .changed;
        } else if (d->extended && facade) {
            cui_picker_event_result styled =
                cui_date_picker_ex_events(f->ui, 31, &theme, cui_string("Date"), &d->picker,
                                          &f->selection, d->options, d->extension, h);
            r.control.changed = styled.changed;
            r.change_count = styled.change_count;
        } else if (d->extended) {
            r.control.changed =
                cui_date_picker_ex(f->ui, 31, &theme, cui_string("Date"), &d->picker, &f->selection,
                                   d->options, d->extension);
        } else {
            if (facade) {
                cui_picker_event_result styled =
                    cui_date_picker_events(f->ui, 31, &theme, cui_string("Date"), &d->picker,
                                           &f->selection, d->options, h);
                r.control.changed = styled.changed;
                r.change_count = styled.change_count;
            } else
                r.control.changed = cui_date_picker(f->ui, 31, &theme, cui_string("Date"),
                                                    &d->picker, &f->selection, d->options);
        }
    }
    f->state = d->picker.calendar;
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
    return r;
}
static void date_init(date_fixture *d, bool base) {
    memset(d, 0, sizeof *d);
    d->base = base;
    fixture *f = &d->f;
    f->ui = cui_create((cui_config){.max_elements = 256, .max_commands = 512});
    assert(f->ui);
    f->selection.start = (cui_date){2024, 2, 15};
    cui_date_picker_init(&d->picker, 32, f->selection.start);
    d->options = (cui_date_picker_options){.calendar = {.is_disabled = policy, .disabled_user = f},
                                           .viewport = {0, 0, 1000, 700}};
    date_frame(d, false, false);
}
static cui_calendar_event_result date_pair(date_fixture *a, date_fixture *b, bool observer) {
    cui_calendar_event_result x = date_frame(a, false, false), y = date_frame(b, true, observer);
    equal(&a->f, &b->f, x.control, y.control);
    assert(a->picker.overlay.open == b->picker.overlay.open);
    return y;
}
static cui_id date_named(date_fixture *d, const char *iso) {
    fixture *f = &d->f;
    int year, month, day;
    assert(sscanf(iso, "%d-%d-%d", &year, &month, &day) == 3);
    char label[96];
    cui_date_format_locale((cui_date){year, month, day}, d->options.calendar.locale, label,
                           sizeof label);
    const char *name = label;
    size_t n;
    const cui_semantic *sem = cui_semantics(f->ui, &n);
    for (size_t i = 0; i < n; ++i)
        if (sem[i].name.length == strlen(name) && !memcmp(sem[i].name.data, name, strlen(name)))
            return sem[i].id;
    assert(false);
    return 0;
}
static void date_open(date_fixture *a, date_fixture *b) {
    click(&a->f, 31);
    click(&b->f, 31);
    assert(!date_pair(a, b, true).change_count);
    assert(a->picker.overlay.open && b->picker.overlay.open);
}
static void popup_edge(const date_fixture *d, cui_date_picker_popup_reason reason,
                       cui_component_event_source source, bool open) {
    assert(d->popup.changed && d->popup.open == open && d->popup.event_count == 1);
    cui_date_picker_popup_event event = d->popup_events[d->popup_count - 1];
    assert(event.reason == reason && event.open == open && event.event.source == source);
    unsigned flags = CUI_COMPONENT_EVENT_HAS_FRAME;
    if (source != CUI_COMPONENT_EVENT_SOURCE_UNKNOWN)
        flags |= CUI_COMPONENT_EVENT_HAS_INDEX | CUI_COMPONENT_EVENT_HAS_SOURCE;
    assert(event.event.flags == flags);
}
static void popup_dates(bool base) {
    date_fixture a, b;
    date_init(&a, base);
    date_init(&b, base);
    a.observe_popup = b.observe_popup = true;
    date_open(&a, &b);
    popup_edge(&b, CUI_DATE_PICKER_POPUP_TRIGGER, CUI_COMPONENT_EVENT_SOURCE_POINTER, true);
    assert(b.popup_events[0].event.event_index == 1);

    cui_id same = date_named(&b, "2024-02-15");
    assert(cui_queue_accessibility_action(a.f.ui, same, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(b.f.ui, same, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!date_pair(&a, &b, true).change_count);
    popup_edge(&b, CUI_DATE_PICKER_POPUP_SELECTION, CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY,
               false);
    assert(b.popup_events[1].event.event_index == 0);

    cui_focus(a.f.ui, 31);
    cui_focus(b.f.ui, 31);
    key(&a.f, CUI_KEY_ENTER);
    key(&b.f, CUI_KEY_ENTER);
    date_pair(&a, &b, true);
    popup_edge(&b, CUI_DATE_PICKER_POPUP_TRIGGER, CUI_COMPONENT_EVENT_SOURCE_KEYBOARD, true);
    a.picker.calendar.view = b.picker.calendar.view = CUI_CALENDAR_YEARS;
    key(&a.f, CUI_KEY_ESCAPE);
    key(&b.f, CUI_KEY_ESCAPE);
    date_pair(&a, &b, true);
    assert(!b.popup.changed && b.popup.open && b.picker.calendar.view == CUI_CALENDAR_DAYS);
    key(&a.f, CUI_KEY_ESCAPE);
    key(&b.f, CUI_KEY_ESCAPE);
    date_pair(&a, &b, true);
    popup_edge(&b, CUI_DATE_PICKER_POPUP_ESCAPE, CUI_COMPONENT_EVENT_SOURCE_KEYBOARD, false);

    date_open(&a, &b);
    cui_event outside = {.type = CUI_EVENT_POINTER_DOWN, .x = 999, .y = 699};
    assert(cui_queue_event(a.f.ui, outside));
    assert(cui_queue_event(b.f.ui, outside));
    date_pair(&a, &b, true);
    popup_edge(&b, CUI_DATE_PICKER_POPUP_OUTSIDE_PRESS, CUI_COMPONENT_EVENT_SOURCE_POINTER, false);
    outside.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(a.f.ui, outside));
    assert(cui_queue_event(b.f.ui, outside));
    date_pair(&a, &b, true);
    assert(!b.popup.event_count);

    a.options.calendar.range = b.options.calendar.range = true;
    date_open(&a, &b);
    cui_id first = date_named(&b, "2024-02-18");
    click(&a.f, first);
    click(&b.f, first);
    assert(date_pair(&a, &b, true).change_count == 1 && !b.popup.changed && b.popup.open);
    cui_id last = date_named(&b, "2024-02-20");
    click(&a.f, last);
    click(&b.f, last);
    assert(date_pair(&a, &b, true).change_count == 1);
    popup_edge(&b, CUI_DATE_PICKER_POPUP_SELECTION, CUI_COMPONENT_EVENT_SOURCE_POINTER, false);
    assert(b.calls_at_popup == 2 && b.f.request_omit);

    /* Two triggers with the same prior semantics admit both actions. The
     * final model equals its entry state and callback count stays unchanged. */
    size_t count = b.popup_count;
    for (unsigned i = 0; i < 2; i++) {
        assert(cui_queue_accessibility_action(a.f.ui, 31, CUI_ACCESSIBILITY_ACTIVATE));
        assert(cui_queue_accessibility_action(b.f.ui, 31, CUI_ACCESSIBILITY_ACTIVATE));
    }
    date_pair(&a, &b, true);
    assert(!b.popup.changed && !b.popup.open && b.popup_count == count);
    click(&a.f, 31);
    click(&b.f, 31);
    date_pair(&a, &b, false);
    assert(b.popup.changed && b.popup.open && !b.popup.event_count && b.popup_count == count);
    a.options.disabled = b.options.disabled = true;
    date_pair(&a, &b, true);
    popup_edge(&b, CUI_DATE_PICKER_POPUP_DISABLED, CUI_COMPONENT_EVENT_SOURCE_UNKNOWN, false);
    a.options.disabled = b.options.disabled = false;
    date_pair(&a, &b, true);

    date_open(&a, &b);
    if (!base) {
        a.options.viewport = b.options.viewport = (cui_rect){0};
        date_pair(&a, &b, true);
        popup_edge(&b, CUI_DATE_PICKER_POPUP_INVALID_VIEWPORT, CUI_COMPONENT_EVENT_SOURCE_UNKNOWN,
                   false);
        a.options.viewport = b.options.viewport = (cui_rect){0, 0, 1000, 700};
        date_open(&a, &b);
    }
    count = b.popup_count;
    a.f.inert = b.f.inert = true;
    key(&a.f, CUI_KEY_ESCAPE);
    key(&b.f, CUI_KEY_ESCAPE);
    date_pair(&a, &b, true);
    assert(!b.popup.changed && b.popup_count == count);
    a.f.inert = b.f.inert = false;
    a.f.layout = b.f.layout = true;
    key(&a.f, CUI_KEY_ESCAPE);
    key(&b.f, CUI_KEY_ESCAPE);
    date_pair(&a, &b, true);
    assert(!b.popup.changed && b.popup_count == count);
    a.f.layout = b.f.layout = false;
    cui_overlay_close(a.f.ui, &a.picker.overlay);
    cui_overlay_close(b.f.ui, &b.picker.overlay);
    date_pair(&a, &b, true);
    assert(!b.popup.changed && b.popup_count == count);
    a.f.omit = b.f.omit = b.f.request_omit;
    date_pair(&a, &b, true);
    assert(!b.popup.changed && b.popup_count == count);
    cui_date_picker_popup_event saved = b.popup_events[1];
    finish(&a.f);
    finish(&b.f);
    assert(saved.event.target == 31 && saved.event.event_index == 0 &&
           saved.reason == CUI_DATE_PICKER_POPUP_SELECTION);
}
static void dates(void) {
    date_fixture a, b;
    date_init(&a, false);
    date_init(&b, false);
    a.options.calendar.locale = b.options.calendar.locale =
        cui_date_locale_builtin(CUI_DATE_LOCALE_IT);
    date_open(&a, &b);
    cui_id id = date_named(&b, "2024-02-15");
    click(&a.f, id);
    click(&b.f, id);
    assert(!date_pair(&a, &b, true).change_count && !b.picker.overlay.open); /* Same-date close. */
    date_open(&a, &b);
    id = date_named(&b, "2024-02-20");
    click(&a.f, id);
    click(&b.f, id);
    assert(date_pair(&a, &b, true).change_count == 1);
    assert(!b.open_at_callback && b.focus_at_callback == 31);
    cui_date_selection_change saved = b.f.copies[0];
    a.options.calendar.range = b.options.calendar.range = true;
    date_open(&a, &b);
    id = date_named(&b, "2024-02-18");
    click(&a.f, id);
    click(&b.f, id);
    assert(date_pair(&a, &b, true).change_count == 1 && b.open_at_callback);
    id = date_named(&b, "2024-02-10");
    click(&a.f, id);
    click(&b.f, id);
    assert(date_pair(&a, &b, true).change_count == 1 && !b.open_at_callback);
    assert(b.f.selection.start.day == 10 && b.f.selection.end.day == 18);
    /* First range selection keeps popup open; late invalid viewport returns
     * legacy false after applied mutation and closes before observer. */
    date_open(&a, &b);
    id = date_named(&b, "2024-02-21");
    click(&a.f, id);
    click(&b.f, id);
    a.options.viewport = b.options.viewport = (cui_rect){0};
    cui_calendar_event_result r = date_pair(&a, &b, true);
    assert(!r.control.changed && r.change_count == 1 && b.f.selection.start.day == 21);
    assert(!b.open_at_callback && b.focus_at_callback == 31);
    a.options.viewport = b.options.viewport = (cui_rect){0, 0, 1000, 700};
    date_open(&a, &b);
    id = date_named(&b, "2024-02-22");
    click(&a.f, id);
    click(&b.f, id);
    assert(!date_pair(&a, &b, false).change_count && b.f.selection.end.day == 22);
    a.options.disabled = b.options.disabled = true;
    assert(!date_pair(&a, &b, true).change_count && !b.picker.overlay.open);
    a.options.disabled = b.options.disabled = false;
    a.f.inert = b.f.inert = true;
    key(&a.f, CUI_KEY_ENTER);
    key(&b.f, CUI_KEY_ENTER);
    assert(!date_pair(&a, &b, true).change_count);
    a.f.inert = b.f.inert = false;
    a.f.layout = b.f.layout = true;
    assert(!date_pair(&a, &b, true).change_count);
    a.f.layout = b.f.layout = false;
    a.f.omit = b.f.omit = b.f.request_omit;
    assert(!date_pair(&a, &b, true).change_count);
    finish(&a.f);
    finish(&b.f);
    assert(saved.previous.start.day == 15 && saved.value.start.day == 20);
    /* Base popup host owns layout; exact aggregate result and close/focus still
     * finalize before observer without a nested Calendar notification. */
    date_init(&a, true);
    date_init(&b, true);
    date_open(&a, &b);
    cui_focus(a.f.ui, cui_calendar_day_id(10, (cui_date){2024, 2, 15}));
    cui_focus(b.f.ui, cui_calendar_day_id(10, (cui_date){2024, 2, 15}));
    key(&a.f, CUI_KEY_RIGHT);
    key(&b.f, CUI_KEY_RIGHT);
    key(&a.f, CUI_KEY_ENTER);
    key(&b.f, CUI_KEY_ENTER);
    r = date_pair(&a, &b, true);
    assert(r.change_count == 1 && r.control.changed);
    assert(!b.open_at_callback && b.focus_at_callback == 31 && b.f.selection.start.day == 16);
    date_open(&a, &b);
    cui_focus(a.f.ui, cui_calendar_day_id(10, (cui_date){2024, 2, 16}));
    cui_focus(b.f.ui, cui_calendar_day_id(10, (cui_date){2024, 2, 16}));
    for (unsigned i = 0; i < 2; ++i) {
        key(&a.f, CUI_KEY_RIGHT);
        key(&b.f, CUI_KEY_RIGHT);
        key(&a.f, CUI_KEY_ENTER);
        key(&b.f, CUI_KEY_ENTER);
    }
    r = date_pair(&a, &b, true);
    assert(r.change_count == 1 && b.f.selection.start.day == 18);
    assert(b.f.calls == 2); /* Four inputs, one outer callback; no nested observer. */
    assert(cui_begin_frame(b.f.ui, 1000, 700, .016f));
    cui_date_picker_state before = b.picker;
    cui_date_selection value = b.f.selection;
    r = cui_base_date_picker_events(b.f.ui, 31, 0, cui_string("Date"), &b.picker, &b.f.selection,
                                    b.options, (cui_date_selection_handler){date_observe, &b});
    assert(!r.change_count && !memcmp(&before, &b.picker, sizeof before) &&
           !memcmp(&value, &b.f.selection, sizeof value));
    cui_end_frame(b.f.ui);
    finish(&a.f);
    finish(&b.f);
}
static void date_extensions(bool base) {
    date_fixture a, b;
    date_init(&a, base);
    date_init(&b, base);
    a.extended = b.extended = true;
    a.extension = b.extension = (cui_date_picker_calendar_options){
        .presentation = {.month_toggle = true, .neighboring_days = true}};
    date_open(&a, &b);
    cui_id day = date_named(&b, "2024-03-01");
    assert(cui_queue_accessibility_action(a.f.ui, day, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(b.f.ui, day, CUI_ACCESSIBILITY_ACTIVATE));
    assert(date_pair(&a, &b, true).change_count == 1);
    assert(!b.open_at_callback && b.focus_at_callback == 31);
    assert(b.f.copies[0].previous.start.month == 2 && b.f.copies[0].value.start.month == 3);
    assert(!date_pair(&a, &b, true).change_count && b.f.calls == 1);
    finish(&a.f);
    finish(&b.f);
}
typedef struct {
    fixture f;
    cui_color_state state;
    cui_color color, palette[2];
    cui_color_picker_options options;
    cui_color_change copies[16];
    size_t calls;
    bool base;
} color_fixture;
static bool rgba(cui_color a, cui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
static void color_observe(void *user, const cui_color_change *e) {
    color_fixture *c = user;
    assert(c->calls < 16);
    assert(e->event.target == 50 && e->event.kind == CUI_COMPONENT_EVENT_CHANGE);
    assert(e->event.flags == CUI_COMPONENT_EVENT_HAS_FRAME && e->event.frame_sequence > 0);
    assert(e->event.source == CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
    assert(rgba(e->value, c->color) && rgba(c->state.last_color, c->color));
    c->copies[c->calls++] = *e;
    c->f.request_omit = true;
}
static cui_picker_event_result color_frame(color_fixture *c, bool facade, bool handler) {
    fixture *f = &c->f;
    assert(cui_begin_frame(f->ui, 1000, 700, .016f));
    cui_begin_box(f->ui, 1000, (cui_box){.inert = f->inert, .layout_only = f->layout});
    cui_picker_event_result r = {0};
    cui_color_handler h = {handler ? color_observe : NULL, c};
    if (!f->omit) {
        cui_theme t = cui_theme_light();
        if (c->base) {
            if (facade)
                r = cui_base_color_picker_events(f->ui, 50, &c->state, &c->color, c->options, h);
            else
                r.changed = cui_base_color_picker(f->ui, 50, &c->state, &c->color, c->options);
            size_t n;
            const cui_semantic *sem = cui_semantics(f->ui, &n);
            for (size_t i = 0; i < n; ++i) {
                cui_begin_box(f->ui, sem[i].id, (cui_box){.width = 240, .height = 24});
                cui_end_box(f->ui);
            }
        } else {
            if (facade)
                r = cui_color_picker_events(f->ui, 50, &t, &c->state, &c->color, c->options, h);
            else
                r.changed = cui_color_picker(f->ui, 50, &t, &c->state, &c->color, c->options);
        }
    }
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
    return r;
}
static void color_init(color_fixture *c, bool base) {
    memset(c, 0, sizeof *c);
    c->base = base;
    c->f.ui = cui_create((cui_config){.max_elements = 256, .max_commands = 1024});
    assert(c->f.ui);
    c->color = (cui_color){255, 0, 0, 73};
    c->palette[0] = (cui_color){0, 0, 255, 10};
    c->palette[1] = (cui_color){0, 255, 0, 255};
    c->options =
        (cui_color_picker_options){.alpha = true, .palette = c->palette, .palette_count = 2};
    color_frame(c, false, false);
}
static cui_picker_event_result color_pair(color_fixture *a, color_fixture *b, bool handler) {
    cui_picker_event_result x = color_frame(a, false, false), y = color_frame(b, true, handler);
    equal(&a->f, &b->f, (cui_calendar_result){.changed = x.changed},
          (cui_calendar_result){.changed = y.changed});
    assert(rgba(a->color, b->color) && rgba(a->state.last_color, b->state.last_color));
    assert(a->state.hsv.hue == b->state.hsv.hue &&
           a->state.hsv.saturation == b->state.hsv.saturation &&
           a->state.hsv.value == b->state.hsv.value && a->state.hsv.alpha == b->state.hsv.alpha &&
           a->state.dragging == b->state.dragging);
    return y;
}
static void colors(bool base) {
    color_fixture a, b;
    color_init(&a, base);
    color_init(&b, base);
    cui_focus(a.f.ui, cui_color_part_id(50, 20));
    cui_focus(b.f.ui, cui_color_part_id(50, 20));
    key(&a.f, CUI_KEY_DOWN);
    key(&b.f, CUI_KEY_DOWN);
    assert(color_pair(&a, &b, true).change_count == 1 && b.color.r == 254);
    cui_color_change saved = b.copies[0];
    key(&a.f, CUI_KEY_DOWN);
    key(&b.f, CUI_KEY_DOWN);
    key(&a.f, CUI_KEY_UP);
    key(&b.f, CUI_KEY_UP);
    assert(!color_pair(&a, &b, true).change_count); /* Net-zero channel updates. */
    a.options.alpha = b.options.alpha = false;
    click(&a.f, cui_color_part_id(50, 100));
    click(&b.f, cui_color_part_id(50, 100));
    assert(color_pair(&a, &b, true).change_count == 1 && b.color.b == 255 && b.color.a == 73);
    a.color = b.color = (cui_color){0, 0, 0, 73};
    assert(!color_pair(&a, &b, true).change_count);
    cui_focus(a.f.ui, cui_color_part_id(50, 1));
    cui_focus(b.f.ui, cui_color_part_id(50, 1));
    float old = b.state.hsv.hue;
    key(&a.f, CUI_KEY_RIGHT);
    key(&b.f, CUI_KEY_RIGHT);
    assert(!color_pair(&a, &b, true).change_count && b.state.hsv.hue != old && b.color.r == 0);
    a.color = b.color = (cui_color){255, 0, 0, 73};
    assert(!color_pair(&a, &b, true).change_count);
    cui_rect plane = cui_bounds(b.f.ui, cui_color_part_id(50, 2));
    cui_event e = {
        .type = CUI_EVENT_POINTER_DOWN, .x = plane.x + plane.w / 2, .y = plane.y + plane.h / 2};
    assert(cui_queue_event(a.f.ui, e) && cui_queue_event(b.f.ui, e));
    assert(color_pair(&a, &b, true).change_count == 1 && b.state.dragging);
    e.type = CUI_EVENT_POINTER_UP;
    e.x = plane.x + plane.w;
    e.y = plane.y;
    assert(cui_queue_event(a.f.ui, e) && cui_queue_event(b.f.ui, e));
    assert(color_pair(&a, &b, false).changed && !b.state.dragging);
    assert(b.calls == 3); /* Null observer still applies pointer release. */
    a.state.dragging = b.state.dragging = 3;
    a.options.readonly = b.options.readonly = true;
    assert(!color_pair(&a, &b, true).change_count && !b.state.dragging);
    a.options.readonly = b.options.readonly = false;
    a.options.disabled = b.options.disabled = true;
    a.state.dragging = b.state.dragging = 3;
    assert(!color_pair(&a, &b, true).change_count && !b.state.dragging);
    a.options.disabled = b.options.disabled = false;
    a.f.inert = b.f.inert = true;
    key(&a.f, CUI_KEY_DOWN);
    key(&b.f, CUI_KEY_DOWN);
    assert(!color_pair(&a, &b, true).change_count);
    a.f.inert = b.f.inert = false;
    a.f.layout = b.f.layout = true;
    assert(!color_pair(&a, &b, true).change_count);
    a.f.layout = b.f.layout = false;
    a.f.omit = b.f.omit = b.f.request_omit;
    assert(!color_pair(&a, &b, true).change_count);
    finish(&a.f);
    finish(&b.f);
    assert(saved.previous.r == 255 && saved.value.r == 254 && saved.value.a == 73);
}
static bool text_is(cui_str text, const char *expected) {
    size_t length = strlen(expected);
    return text.length == length && (!length || !memcmp(text.data, expected, length));
}
static void check_picker_trigger(cui_context *ui, cui_draw_list draw, const char *name,
                                 const char *description, const char *label, bool open) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    const cui_semantic *trigger = NULL;
    for (size_t i = 0; i < count; i++)
        if (nodes[i].id == 10)
            trigger = &nodes[i];
    assert(trigger && trigger->role == CUI_ROLE_BUTTON);
    assert(text_is(trigger->name, name) && text_is(trigger->details.description, description));
    assert(trigger->details.controls == 11 && trigger->details.expanded == open);
    for (size_t i = 0; i < draw.count; i++)
        if (draw.commands[i].type == CUI_DRAW_TEXT && text_is(draw.commands[i].text, label))
            return;
    assert(false);
}
static void date_pattern_presentation(void) {
    fixture f = {0};
    f.ui = cui_create((cui_config){0});
    assert(f.ui);
    cui_date initial = {2024, 2, 15};
    f.selection = (cui_date_selection){initial, {2024, 2, 20}};
    cui_date_picker_state picker;
    cui_date_picker_init(&picker, 11, initial);
    cui_theme theme = cui_theme_light();
    cui_date_picker_options options = {
        .calendar = {.range = true, .locale = cui_date_locale_builtin(CUI_DATE_LOCALE_FR)},
        .viewport = {0, 0, 800, 600},
        .placeholder = {"Choose dates", 12},
        .width = 360};
    const char *const labels[] = {"15 févr. / 20 févr.",
                                  "15 février / 20 février",
                                  "15 février / 20 février",
                                  "16 février",
                                  "16/02/2024",
                                  "Choose dates"};
    const char *const patterns[] = {"%d %b", "%d %B", "%d %B", "%d %B", "%q", "%d %B"};
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; i++) {
        if (i == 2)
            click(&f, 10);
        if (i == 3) {
            assert(cui_queue_accessibility_action(
                f.ui, cui_calendar_day_id(cui_date_picker_calendar_id(10), (cui_date){2024, 2, 16}),
                CUI_ACCESSIBILITY_ACTIVATE));
        }
        if (i == 4)
            key(&f, CUI_KEY_ESCAPE);
        if (i == 5)
            f.selection = (cui_date_selection){0};
        assert(cui_begin_frame(f.ui, 800, 600, .016f));
        char pattern[16];
        strcpy(pattern, patterns[i]);
        cui_picker_event_result result =
            cui_date_picker_present(f.ui, 10, &theme, cui_string("Dates"), &picker, &f.selection,
                                    options, (cui_date_picker_calendar_options){0},
                                    cui_string(pattern), (cui_date_selection_handler){observe, &f});
        memset(pattern, 'x', sizeof pattern);
        cui_draw_list draw = cui_end_frame(f.ui);
        assert(cui_last_error(f.ui) == CUI_OK);
        assert(result.change_count == (i == 3) && f.calls == (i >= 3));
        check_picker_trigger(f.ui, draw, i == 4 ? labels[i] : "Dates", i < 4 ? labels[i] : "",
                             labels[i], i == 2 || i == 3);
    }
    assert(f.copies[0].previous.start.day == 15 && f.copies[0].value.start.day == 16);
    cui_destroy(f.ui);
}
static void date_entry_parser(void) {
    const cui_date leap = {1980, 2, 29};
    cui_date value = {2000, 1, 1};
    for (int i = -1; i <= CUI_DATE_LOCALE_JA; ++i) {
        const cui_date_locale *locale = cui_date_locale_builtin((cui_date_locale_kind)i);
        char buffer[41];
        size_t length = cui_date_format_locale(leap, locale, buffer, sizeof buffer);
        assert(cui_date_parse_locale((cui_str){buffer, length}, locale, &value));
        assert(!cui_date_compare(value, leap));
    }
    assert(cui_date_parse_locale(cui_string("0001-1-1"), NULL, &value));
    assert(value.year == 1 && value.month == 1 && value.day == 1);
    const char *invalid[] = {"",           "0000-1-1",   "1980-2-30", "1980-2-29 ",  " 1980-2-29",
                             "198-2-29",   "19800-2-29", "1980/2/29", "1980-002-29", "1980-2-",
                             "1980-2-29-", "1980-0-29"};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        assert(!cui_date_parse_locale(cui_string(invalid[i]), NULL, &value));
        assert(value.year == 1 && value.month == 1 && value.day == 1);
    }
    char embedded[] = {'1', '9', '8', '0', '-', '2', '-', '2', '9', '\0', '1'};
    assert(!cui_date_parse_locale((cui_str){embedded, sizeof embedded}, NULL, &value));
    cui_date_locale custom = {.order = CUI_DATE_DAY_MONTH_YEAR, .separator = " · "};
    assert(cui_date_parse_locale(cui_string("29 · 2 · 1980"), &custom, &value));
    assert(!cui_date_compare(value, leap));
    const char *bad_separators[] = {"", "0", "\xc0\xaf", "\n", "12345678901234567"};
    for (size_t i = 0; i < sizeof bad_separators / sizeof *bad_separators; ++i) {
        custom.separator = bad_separators[i];
        assert(!cui_date_parse_locale(cui_string("29 · 2 · 1980"), &custom, &value));
        assert(!cui_date_compare(value, leap));
    }
    custom.separator = "................";
    assert(cui_date_parse_locale(cui_string("31................12................9999"), &custom,
                                 &value));
    assert(value.year == 9999 && value.month == 12 && value.day == 31);
}

static void observe_date_entry(void *user, const cui_date_selection_change *event) {
    fixture *f = user;
    assert(f->calls < 16);
    assert(!cui_date_compare(event->value.start, f->selection.start));
    assert(!cui_date_compare(event->value.end, f->selection.end));
    f->copies[f->calls++] = *event;
    f->request_omit = true;
}

static cui_date_entry_result date_entry_frame(fixture *f, bool observer) {
    assert(cui_begin_frame(f->ui, 600, 500, .016f));
    cui_begin_box(f->ui, 300, (cui_box){.inert = f->inert, .layout_only = f->layout});
    cui_date_entry_result result = {0};
    if (!f->omit) {
        cui_theme theme = cui_theme_light();
        cui_date_entry_options options = {
            .calendar = f->options, .width = -1, .unavailable_message = f->date_entry_unavailable};
        cui_date_selection_handler handler = {observer ? observe_date_entry : NULL, f};
        cui_str name = cui_string("Date text");
        result =
            f->range_entry
                ? cui_date_range_entry(f->ui, 301, &theme, name, &f->selection, options, handler)
                : cui_date_entry(f->ui, 301, &theme, name, &f->selection.start, options, handler);
        assert(result.error == CUI_EDIT_OK);
    }
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
    return result;
}

static void date_entry_type(fixture *f, const char *text, bool submit) {
    assert(cui_queue_event(
        f->ui,
        (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_A, .modifiers = CUI_MOD_CTRL}));
    assert(cui_queue_event(
        f->ui,
        (cui_event){.type = CUI_EVENT_TEXT, .text_data = text, .text_length = strlen(text)}));
    if (submit)
        key(f, CUI_KEY_ENTER);
}

static void date_entry_semantic(fixture *f, const char *draft, const char *description) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(f->ui, &count);
    for (size_t i = 0; i < count; i++) {
        if (nodes[i].id != 301)
            continue;
        assert(nodes[i].role == CUI_ROLE_TEXTBOX && nodes[i].name.length == 9);
        assert(!memcmp(nodes[i].name.data, "Date text", 9));
        assert(nodes[i].details.invalid == (description != NULL));
        cui_str value = cui_semantic_text_value_v1(f->ui, i);
        assert(value.length == strlen(draft) &&
               (!value.length || !memcmp(value.data, draft, value.length)));
        if (description) {
            cui_str message = nodes[i].details.description;
            assert(message.length == strlen(description) &&
                   !memcmp(message.data, description, message.length));
        }
        return;
    }
    assert(!"Missing date entry textbox");
}

static void date_entry_editing(void) {
    fixture f = {.selection = {.start = {2024, 2, 15}}};
    f.ui = cui_create((cui_config){.max_elements = 256, .max_commands = 512});
    assert(f.ui);
    f.options = (cui_calendar_options){.locale = cui_date_locale_builtin(CUI_DATE_LOCALE_DE),
                                       .minimum = {1900, 1, 1},
                                       .maximum = {2030, 1, 1},
                                       .is_disabled = policy,
                                       .disabled_user = &f,
                                       .range = true};
    date_entry_frame(&f, true);
    date_entry_semantic(&f, "15.02.2024", NULL);
    cui_focus(f.ui, 301);
    date_entry_type(&f, "30.2.1980", true);
    cui_date_entry_result r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_INVALID && r.rejected_count == 1 && !r.changed &&
           !f.calls);
    date_entry_semantic(&f, "30.2.1980", "Enter a date like 31.12.2000");
    date_entry_type(&f, "29.2.1896", true);
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_UNAVAILABLE && r.rejected_count == 1 && !r.changed);
    date_entry_semantic(&f, "29.2.1896", "This date is unavailable");
    f.deny_weekends = true;
    f.date_entry_unavailable = cui_string("Datum nicht verfügbar");
    date_entry_type(&f, "23.2.1980", true); /* Saturday, disabled by policy. */
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_UNAVAILABLE && !r.changed);
    date_entry_semantic(&f, "23.2.1980", "Datum nicht verfügbar");
    assert(f.policy_calls == 1);
    f.deny_weekends = false;

    date_entry_type(&f, "18.2.1980", true);
    date_entry_type(&f, "29.2.1980", true);
    key(&f, CUI_KEY_ENTER);
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_ACCEPTED && r.accepted_count == 3 && !r.rejected_count);
    assert(r.changed && r.change_count == 1 && f.calls == 1 && f.request_omit);
    assert(f.copies[0].event.target == 301 && f.copies[0].event.kind == CUI_COMPONENT_EVENT_CHANGE);
    assert(f.copies[0].event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    assert(f.copies[0].event.flags ==
           (CUI_COMPONENT_EVENT_HAS_FRAME | CUI_COMPONENT_EVENT_HAS_INDEX |
            CUI_COMPONENT_EVENT_HAS_SOURCE));
    assert(f.copies[0].event.event_index == 5);
    assert(f.copies[0].previous.start.year == 2024 && f.copies[0].value.start.year == 1980);
    assert(f.copies[0].value.start.day == 29 && !f.copies[0].value.end.year);
    date_entry_semantic(&f, "29.2.1980", NULL);
    key(&f, CUI_KEY_ENTER);
    r = date_entry_frame(&f, true);
    assert(r.accepted_count == 1 && !r.changed && !r.change_count && f.calls == 1);
    date_entry_type(&f, "17.2.1980", true);
    date_entry_type(&f, "29.2.1980", true);
    r = date_entry_frame(&f, true);
    assert(r.accepted_count == 2 && !r.changed && f.calls == 1);

    date_entry_type(&f, "17.2.1980", false);
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_NONE && !r.changed);
    assert(f.selection.start.day == 29);
    f.selection.start = (cui_date){2000, 1, 1};
    assert(cui_queue_event(
        f.ui,
        (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_Z, .modifiers = CUI_MOD_CTRL}));
    date_entry_frame(&f, true);
    date_entry_semantic(&f, "01.01.2000", NULL);
    f.options.locale = NULL;
    date_entry_frame(&f, true);
    date_entry_semantic(&f, "2000-01-01", NULL);

    date_entry_type(&f, "1980-2-29", true);
    f.options.disabled = true;
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_NONE && f.selection.start.year == 2000);
    f.options.disabled = false;
    date_entry_frame(&f, true);
    cui_focus(f.ui, 301);
    date_entry_type(&f, "1980-2-29", true);
    f.inert = true;
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_NONE && f.selection.start.year == 2000);
    f.inert = false;
    date_entry_frame(&f, true);
    cui_focus(f.ui, 301);
    date_entry_type(&f, "1980-2-29", false);
    date_entry_frame(&f, true);
    f.omit = true;
    key(&f, CUI_KEY_ENTER);
    date_entry_frame(&f, true);
    f.omit = false;
    date_entry_frame(&f, true);
    date_entry_semantic(&f, "2000-01-01", NULL);
    cui_focus(f.ui, 301);
    date_entry_type(&f, "1980-2-29", true);
    r = date_entry_frame(&f, false);
    assert(r.changed && r.accepted_count == 1 && !r.change_count && f.calls == 1);
    assert(f.selection.start.year == 1980);
    cui_destroy(f.ui);
}

static void date_range_parser(void) {
    const cui_date start = {1980, 2, 18}, end = {1980, 2, 29};
    cui_date_selection value;
    for (int i = -1; i <= CUI_DATE_LOCALE_JA; ++i) {
        const cui_date_locale *locale = cui_date_locale_builtin((cui_date_locale_kind)i);
        char first[41], last[41], draft[85];
        assert(cui_date_format_locale(start, locale, first, sizeof first));
        assert(cui_date_format_locale(end, locale, last, sizeof last));
        int length = snprintf(draft, sizeof draft, "%s .. %s", first, last);
        assert(length > 0 && (unsigned)length < sizeof draft);
        assert(cui_date_range_parse_locale((cui_str){draft, (size_t)length}, locale, &value));
        assert(!cui_date_compare(value.start, start) && !cui_date_compare(value.end, end));
    }
    const char *invalid[] = {"",
                             "1980-02-18",
                             "1980-02-18 .. ",
                             " .. 1980-02-18",
                             "1980-02-29 .. 1980-02-18",
                             "1980-02-18 .. 1980-02-30",
                             "1980-02-18..1980-02-29",
                             "1980-02-18 .. 1980-02-29 ",
                             "1980-02-18 .. 1980-02-29 .. 1980-02-29"};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        assert(!cui_date_range_parse_locale(cui_string(invalid[i]), NULL, &value));
        assert(!cui_date_compare(value.start, start) && !cui_date_compare(value.end, end));
    }
    char embedded[] = "1980-02-18 .. 1980-02-29\0x";
    assert(!cui_date_range_parse_locale((cui_str){embedded, sizeof embedded - 1}, NULL, &value));
    assert(cui_date_range_parse_locale(cui_string("1980-2-29 .. 1980-2-29"), NULL, &value));
    assert(!cui_date_compare(value.start, end) && !cui_date_compare(value.end, end));

    const cui_date_locale custom = {.order = CUI_DATE_DAY_MONTH_YEAR, .separator = " .. "};
    assert(cui_date_range_parse_locale(cui_string("18 .. 2 .. 1980 .. 29 .. 2 .. 1980"), &custom,
                                       &value));
    assert(!cui_date_compare(value.start, start) && !cui_date_compare(value.end, end));

    const cui_date_locale maximum = {.order = CUI_DATE_DAY_MONTH_YEAR,
                                     .separator = "................"};
    const char max_text[] =
        "01................01................0001 .. 31................12................9999";
    assert(sizeof max_text - 1 == 84);
    assert(cui_date_range_parse_locale(cui_string(max_text), &maximum, &value));
    assert(value.start.year == 1 && value.end.year == 9999);
    assert(!cui_date_range_parse_locale((cui_str){max_text, sizeof max_text}, &maximum, &value));
    assert(value.start.year == 1 && value.end.year == 9999);
}

static void date_range_editing(void) {
    fixture f = {.selection = {.start = {2024, 2, 15}, .end = {2024, 2, 20}}, .range_entry = true};
    f.ui = cui_create((cui_config){.max_elements = 256, .max_commands = 512});
    assert(f.ui);
    f.options = (cui_calendar_options){.locale = cui_date_locale_builtin(CUI_DATE_LOCALE_DE),
                                       .minimum = {1900, 1, 1},
                                       .maximum = {2030, 1, 1},
                                       .is_disabled = policy,
                                       .disabled_user = &f,
                                       .range = true};
    date_entry_frame(&f, true);
    date_entry_semantic(&f, "15.02.2024 .. 20.02.2024", NULL);
    cui_focus(f.ui, 301);

    date_entry_type(&f, "29.2.1980 .. 18.2.1980", true);
    cui_date_entry_result r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_INVALID && r.rejected_count == 1 && !r.changed &&
           !f.calls && !f.policy_calls);
    date_entry_semantic(&f, "29.2.1980 .. 18.2.1980",
                        "Enter a range like 01.12.2000 .. 31.12.2000");

    f.deny_weekends = true;
    date_entry_type(&f, "18.2.1980 .. 23.2.1980", true);
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_UNAVAILABLE && r.rejected_count == 1 && !r.changed);
    assert(f.policy_calls == 2 && f.selection.start.year == 2024 && f.selection.end.day == 20);
    date_entry_semantic(&f, "18.2.1980 .. 23.2.1980", "The start or end date is unavailable");
    f.deny_weekends = false;
    f.date_entry_unavailable = cui_string("Datum nicht verfügbar");
    date_entry_type(&f, "18.2.1980 .. 1.1.2031", true);
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_UNAVAILABLE && !r.changed && f.policy_calls == 3);
    date_entry_semantic(&f, "18.2.1980 .. 1.1.2031", "Datum nicht verfügbar");

    date_entry_type(&f, "18.2.1980 .. 19.2.1980", true);
    date_entry_type(&f, "18.2.1980 .. 29.2.1980", true);
    date_entry_type(&f, "20.2.1980", true);
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_INVALID && r.accepted_count == 2 &&
           r.rejected_count == 1);
    assert(r.changed && r.change_count == 1 && f.calls == 1 && f.request_omit);
    const cui_date_selection_change *change = &f.copies[0];
    assert(change->event.kind == CUI_COMPONENT_EVENT_CHANGE && change->event.target == 301 &&
           change->event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD &&
           change->event.event_index == 5);
    assert(change->previous.start.year == 2024 && change->previous.end.day == 20);
    assert(change->value.start.year == 1980 && change->value.start.day == 18 &&
           change->value.end.day == 29);
    date_entry_type(&f, "18.2.1980 .. 29.2.1980", true);
    r = date_entry_frame(&f, true);
    assert(r.accepted_count == 1 && !r.changed && !r.change_count && f.calls == 1);

    date_entry_type(&f, "17.2.1980", false);
    date_entry_frame(&f, true);
    f.selection.end = (cui_date){1980, 2, 20};
    date_entry_frame(&f, true);
    date_entry_semantic(&f, "18.02.1980 .. 20.02.1980", NULL);
    f.selection.end = (cui_date){0}; /* Calendar may select only the start. */
    f.options.locale = NULL;
    date_entry_frame(&f, true);
    date_entry_semantic(&f, "1980-02-18", NULL);

    date_entry_type(&f, "1980-02-18 .. 1980-02-29", true);
    f.options.disabled = true;
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_NONE && !f.selection.end.year && f.calls == 1);
    f.options.disabled = false;
    date_entry_frame(&f, true);
    cui_focus(f.ui, 301);
    date_entry_type(&f, "1980-02-18 .. 1980-02-29", true);
    f.inert = true;
    r = date_entry_frame(&f, true);
    assert(r.submission == CUI_DATE_ENTRY_NONE && !f.selection.end.year && f.calls == 1);
    f.inert = false;
    date_entry_frame(&f, true);
    cui_focus(f.ui, 301);
    date_entry_type(&f, "1980-02-18 .. 1980-02-29", false);
    date_entry_frame(&f, true);
    date_entry_semantic(&f, "1980-02-18 .. 1980-02-29", NULL);
    f.omit = true;
    key(&f, CUI_KEY_ENTER);
    date_entry_frame(&f, true);
    f.omit = false;
    date_entry_frame(&f, true);
    date_entry_semantic(&f, "1980-02-18", NULL);
    assert(!f.selection.end.year && f.calls == 1);

    cui_focus(f.ui, 301);
    date_entry_type(&f, "1980-02-18 .. 1980-02-29", true);
    r = date_entry_frame(&f, false);
    assert(r.changed && r.accepted_count == 1 && !r.change_count && f.calls == 1);
    assert(f.selection.end.day == 29);
    cui_destroy(f.ui);
}

int main(void) {
    for (unsigned mode = 0; mode < 3; ++mode)
        keyboard(mode);
    range_and_chooser();
    admission();
    dates();
    popup_dates(false);
    popup_dates(true);
    date_extensions(false);
    date_extensions(true);
    date_pattern_presentation();
    date_entry_parser();
    date_entry_editing();
    date_range_parser();
    date_range_editing();
    colors(false);
    colors(true);
    puts("PASS Calendar selection observers, legacy equivalence and navigation silence");
    return 0;
}
