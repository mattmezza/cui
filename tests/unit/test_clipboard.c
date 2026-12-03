/* SPDX-License-Identifier: MIT */
#include "cui/cui_clipboard.h"
#include "cui/cui_components.h"
#include <assert.h>
#include <string.h>

typedef struct {
    cui_context *ui;
    cui_edit *edit;
    cui_input_state input;
    cui_clipboard_state state;
    cui_str value;
    cui_clipboard_event events[16];
    char written[64], copied[64];
    uint64_t ticket, request_frame;
    size_t supplies, writes, reports;
    bool deny;
} clipboard_fixture;

static bool supply(void *user, cui_str *value) {
    clipboard_fixture *f = user;
    ++f->supplies;
    *value = f->value;
    return true;
}
static bool write_text(void *user, cui_str value) {
    clipboard_fixture *f = user;
    ++f->writes;
    assert(value.length < sizeof f->written);
    memcpy(f->written, value.data, value.length);
    f->written[value.length] = '\0';
    return !f->deny;
}
static cui_clipboard_status defer(void *user, const cui_clipboard_request *request) {
    clipboard_fixture *f = user;
    assert(request->event.kind == CUI_COMPONENT_EVENT_REQUEST);
    assert(request->event.target == 2 && request->event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
    assert(request->ticket > f->ticket);
    f->ticket = request->ticket;
    f->request_frame = request->event.frame_sequence;
    assert(!cui_clipboard_complete(&f->state, f->ticket, true));
    cui_clipboard_cancel(&f->state);
    return write_text(f, request->value) ? CUI_CLIPBOARD_PENDING : CUI_CLIPBOARD_DENIED;
}
static void observe(void *user, const cui_clipboard_event *event) {
    clipboard_fixture *f = user;
    assert(f->reports < sizeof f->events / sizeof *f->events);
    assert(cui_frame_is_submitting(f->ui));
    assert(event->event.target == 2 && event->event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
    assert(event->event.kind == (event->status == CUI_CLIPBOARD_COPIED
                                     ? CUI_COMPONENT_EVENT_COMMIT
                                     : CUI_COMPONENT_EVENT_LIFECYCLE));
    f->events[f->reports] = *event;
    f->events[f->reports++].value = (cui_str){NULL, event->value.length};
    if (event->value.data) {
        assert(event->value.length < sizeof f->copied);
        memcpy(f->copied, event->value.data, event->value.length);
        f->copied[event->value.length] = '\0';
    }
}

static void activate(cui_context *ui) {
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                           .accessibility_target = 2,
                                           .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
}
static void click(cui_context *ui) {
    const cui_rect box = cui_bounds(ui, 2);
    assert(box.w > 0 && box.h > 0);
    cui_event event = {
        .type = CUI_EVENT_POINTER_DOWN, .x = box.x + box.w / 2, .y = box.y + box.h / 2};
    assert(cui_queue_event(ui, event));
    event.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, event));
}

static cui_clipboard_result frame(clipboard_fixture *f, cui_clipboard_behavior options, float dt,
                                  bool present, bool inert, bool styled) {
    cui_context *ui = f->ui;
    assert(cui_begin_frame(ui, 200, 100, dt));
    cui_begin_box(ui, 1, (cui_box){.width = 200, .height = 100, .inert = inert});
    cui_clipboard_result result = {0};
    if (present) {
        if (styled) {
            const cui_theme theme = cui_theme_dark();
            result = cui_clipboard(
                ui, 2, &theme, &f->state,
                (cui_clipboard_options){.copy = options, .design_size = CUI_DESIGN_BASE});
        } else {
            cui_begin_box(ui, 2, (cui_box){.width = 60, .height = 30});
            result = cui_base_clipboard(ui, 2, &f->state, options);
            if (!inert)
                assert(!cui_base_clipboard(ui, 2, &f->state, options).valid);
            cui_end_box(ui);
        }
        assert(result.valid);
    }
    if (f->edit) {
        const cui_theme theme = cui_theme_dark();
        assert(cui_input_ex(ui, 3, &theme, cui_string("Name"), f->edit, &f->input,
                            (cui_input_options){.width = 120})
                   .error == CUI_EDIT_OK);
    }
    cui_end_box(ui);
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}

static void synchronous_copy(void) {
    clipboard_fixture f = {.ui = cui_create((cui_config){0}), .value = cui_string("before")};
    assert(f.ui);
    const cui_platform platform = {
        .capabilities = CUI_PLATFORM_CLIPBOARD, .user = &f, .clipboard_set = write_text};
    assert(cui_set_edit_clipboard(f.ui, &platform));
    cui_clipboard_behavior options = {.user = &f, .get_value = supply, .on_result = observe};
    assert(!frame(&f, options, 0, true, false, true).attempts && f.supplies == 0);
    f.value = cui_string("Workspace – 42");
    click(f.ui);
    cui_clipboard_result result = frame(&f, options, 0, true, false, true);
    assert(result.attempts == 1 && result.completions == 1 && result.copied && !result.pending);
    assert(result.status == CUI_CLIPBOARD_COPIED && f.writes == 1 && f.reports == 1);
    assert(!strcmp(f.written, f.value.data) && !strcmp(f.written, f.copied));
    assert(f.events[0].event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    assert(cui_event_consumed(f.ui, 1));
    assert(cui_get_redraw_schedule(f.ui).delay_seconds == 2);
    size_t count = 0;
    const cui_semantic *semantics = cui_semantics(f.ui, &count);
    assert(count == 1 && semantics[0].details.description.length == sizeof("Copied") - 1);

    click(f.ui);
    result = frame(&f, options, .5f, true, false, true);
    assert(!result.attempts && result.copied && f.supplies == 1);
    assert(cui_get_redraw_schedule(f.ui).delay_seconds == 1.5);
    assert(!frame(&f, options, 2, true, false, true).copied);
    assert(cui_get_redraw_schedule(f.ui).delay_seconds == 0);

    f.deny = true;
    cui_focus(f.ui, 2);
    assert(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    result = frame(&f, options, 0, true, false, true);
    assert(result.status == CUI_CLIPBOARD_DENIED && !result.copied && f.reports == 2);
    assert(f.events[1].event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    assert(cui_event_consumed(f.ui, 0));

    f.value = (cui_str){.data = "a\0b", .length = 3};
    activate(f.ui);
    result = frame(&f, options, 0, true, false, true);
    assert(result.status == CUI_CLIPBOARD_INVALID_VALUE && f.writes == 2 && f.reports == 3);
    assert(f.events[2].event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);

    f.value = (cui_str){.data = "x", .length = CUI_CLIPBOARD_MAX_BYTES + 1};
    activate(f.ui);
    result = frame(&f, options, 0, true, false, true);
    assert(result.status == CUI_CLIPBOARD_INVALID_VALUE && f.writes == 2 && f.reports == 4);
    assert(cui_set_edit_clipboard(f.ui, NULL));
    activate(f.ui);
    result = frame(&f, options, 0, true, false, true);
    assert(result.status == CUI_CLIPBOARD_UNAVAILABLE && f.writes == 2 && f.supplies == 4);
    cui_destroy(f.ui);
}

static void deferred_copy(void) {
    clipboard_fixture f = {.ui = cui_create((cui_config){0}), .value = cui_string("borrowed")};
    const cui_clipboard_behavior options = {.user = &f,
                                            .get_value = supply,
                                            .write = defer,
                                            .on_result = observe,
                                            .feedback_seconds = .25};
    assert(f.ui);
    frame(&f, options, 0, true, false, false);
    activate(f.ui);
    activate(f.ui);
    cui_clipboard_result result = frame(&f, options, 0, true, false, false);
    assert(result.status == CUI_CLIPBOARD_PENDING && result.attempts == 1 && result.pending);
    assert(cui_event_consumed(f.ui, 0) && cui_event_consumed(f.ui, 1));
    assert(f.writes == 1 && f.reports == 0 && !strcmp(f.written, "borrowed"));
    assert(!cui_clipboard_complete(&f.state, f.ticket + 1, true));
    const uint64_t first = f.ticket, first_frame = f.request_frame;
    f.value = cui_string("changed");
    assert(cui_clipboard_complete(&f.state, first, false));
    assert(!cui_clipboard_complete(&f.state, first, true));
    activate(f.ui);
    result = frame(&f, options, 0, true, false, false);
    assert(result.pending && result.attempts == 1 && result.completions == 1 && f.reports == 1);
    assert(f.events[0].status == CUI_CLIPBOARD_DENIED && f.events[0].ticket == first);
    assert(f.events[0].bytes == 8 && f.events[0].value.length == 0);
    assert(f.events[0].event.frame_sequence == first_frame && first_frame < f.request_frame);
    assert(!strcmp(f.written, "changed") && f.ticket > first);

    assert(cui_clipboard_complete(&f.state, f.ticket, true));
    result = frame(&f, options, 0, true, false, false);
    assert(!result.attempts && result.completions == 1 && result.copied && f.reports == 2);
    assert(f.events[1].bytes == 7 && f.events[1].value.length == 0);
    assert(cui_get_redraw_schedule(f.ui).delay_seconds == .25);

    activate(f.ui);
    assert(frame(&f, options, .25f, true, false, false).pending);
    cui_clipboard_cancel(&f.state);
    assert(!cui_clipboard_complete(&f.state, f.ticket, true));
    for (int skipped = 0; skipped < 3; ++skipped) {
        frame(&f, options, 0, true, false, false);
        activate(f.ui);
        assert(frame(&f, options, 0, true, false, false).pending);
        assert(cui_clipboard_complete(&f.state, f.ticket, true));
        cui_clipboard_behavior other = options;
        other.disabled = skipped == 2;
        assert(!frame(&f, other, 0, skipped != 0, skipped == 1, false).completions);
        assert(!frame(&f, options, 0, true, false, false).copied && f.reports == 2);
    }
    cui_destroy(f.ui);
}

static void timed_visuals_share_deadline(void) {
    char input[32] = "Workspace";
    clipboard_fixture f = {
        .ui = cui_create((cui_config){0}),
        .edit = cui_edit_create((cui_edit_config){.buffer = input, .capacity = sizeof input}),
    };
    assert(f.ui && f.edit);
    const cui_platform platform = {
        .capabilities = CUI_PLATFORM_CLIPBOARD, .user = &f, .clipboard_set = write_text};
    cui_clipboard_behavior options = {
        .platform = &platform, .value = cui_string("Copy"), .feedback_seconds = .25};
    frame(&f, options, 0, true, false, true);
    cui_focus(f.ui, 3);
    activate(f.ui);
    assert(frame(&f, options, 0, true, false, true).copied);
    assert(cui_focused(f.ui) == 3 && cui_get_redraw_schedule(f.ui).delay_seconds == .25);
    assert(!frame(&f, options, .25f, true, false, true).copied);
    assert(cui_get_redraw_schedule(f.ui).delay_seconds == .25);

    options.feedback_seconds = 2;
    activate(f.ui);
    assert(frame(&f, options, 0, true, false, true).copied);
    assert(cui_get_redraw_schedule(f.ui).delay_seconds == .25);
    cui_edit_destroy(f.edit);
    cui_destroy(f.ui);
}

int main(void) {
    synchronous_copy();
    deferred_copy();
    timed_visuals_share_deadline();
    return 0;
}
