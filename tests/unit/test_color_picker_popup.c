/* SPDX-License-Identifier: MIT */
#include "cui/cui_color_picker_popup.h"
#include <assert.h>
#include <string.h>

enum { TRIGGER = 1, NEIGHBOR = 2 };
static const cui_color_hsla palette[] = {{0, 1, .5f, 1}, {0, 1, .5f, 1}, {.5f, .7f, .4f, .5f}};
typedef struct {
    cui_context *ui;
    cui_theme theme;
    cui_color_picker_popup_state state;
    cui_color_picker_popup_options options;
    cui_color_picker_popup_open_event lifecycle;
    cui_color_picker_popup_commit_event choice;
    size_t opens, closes, commits;
    cui_edit *edit_during_callback;
    bool omit, inert, layout;
} fixture;

static const cui_semantic *node(fixture *f, cui_id id) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(f->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].id == id)
            return &nodes[i];
    return NULL;
}

static cui_id role(fixture *f, cui_role role, unsigned position) {
    size_t count;
    const cui_semantic *nodes = cui_semantics(f->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].role == role && nodes[i].details.pos_in_set == position)
            return nodes[i].id;
    return 0;
}

static void open_change(void *user, const cui_color_picker_popup_open_event *event) {
    fixture *f = user;
    f->lifecycle = *event;
    assert(event->event.kind == CUI_COMPONENT_EVENT_LIFECYCLE);
    assert(event->open == f->state.overlay.open);
    const cui_semantic *trigger = node(f, TRIGGER);
    assert(trigger && trigger->details.expanded == event->open);
    if (event->open)
        ++f->opens;
    else {
        ++f->closes;
        assert(node(f, f->state.overlay.id) == NULL && cui_focused(f->ui) == TRIGGER);
        f->edit_during_callback = f->state.entry.edit;
    }
}

static void commit(void *user, const cui_color_picker_popup_commit_event *event) {
    fixture *f = user;
    ++f->commits;
    f->choice = *event;
    assert(!f->state.overlay.open && f->edit_during_callback == f->state.entry.edit);
    assert(f->lifecycle.cause == event->cause && f->closes == f->commits);
    assert(event->event.kind == CUI_COMPONENT_EVENT_COMMIT);
    assert(event->value.present && f->state.entry.committed.present);
    assert(event->value.color.h == f->state.entry.committed.color.h);
}

static void init(fixture *f) {
    f->ui = cui_create((cui_config){.max_elements = 256, .max_commands = 768});
    assert(f->ui);
    f->theme = cui_theme_light();
    f->options = (cui_color_picker_popup_options){
        .viewport = {0, 0, 420, 260}, .palette = palette, .palette_count = 3, .width = 170};
    assert(cui_color_hsla_entry_init(&f->state.entry, (cui_color_hsla_value){0}) ==
           CUI_COLOR_HSLA_ENTRY_OK);
}

static cui_color_picker_popup_result frame(fixture *f) {
    assert(cui_begin_frame(f->ui, 420, 260, .016f));
    cui_begin_box(f->ui, 3, (cui_box){.padding = 12, .inert = f->inert, .layout_only = f->layout});
    cui_color_picker_popup_result r = {0};
    if (!f->omit)
        r = cui_color_picker_popup(f->ui, TRIGGER, &f->theme, cui_string("Accent"), &f->state,
                                   f->options,
                                   (cui_color_picker_popup_handler){open_change, commit, f});
    cui_button(f->ui, NEIGHBOR, &f->theme, cui_string("Neighbor"), false);
    cui_end_box(f->ui);
    (void)cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
    assert(r.edit_error == CUI_EDIT_OK && r.outcome == CUI_COLOR_HSLA_ENTRY_OK);
    if (!f->omit && !f->inert && !f->layout) {
        const cui_semantic *trigger = node(f, TRIGGER);
        assert(trigger && trigger->details.expanded == r.open);
        assert((trigger->details.controls != 0) == r.open);
        assert((role(f, CUI_ROLE_TEXTBOX, 0) != 0) == r.open);
        if (r.open) {
            const cui_semantic *panel = node(f, trigger->details.controls);
            assert(panel && panel->role == CUI_ROLE_DIALOG);
            assert(panel->bounds.x >= 0 &&
                   panel->bounds.x + panel->bounds.w <= f->options.viewport.w);
            assert(panel->bounds.y >= 0 &&
                   panel->bounds.y + panel->bounds.h <= f->options.viewport.h);
        } else
            assert(!node(f, f->state.overlay.id) && !cui_bounds(f->ui, f->state.overlay.id).w);
    }
    return r;
}

static void send(fixture *f, cui_event event) {
    assert(cui_queue_event(f->ui, event));
}

static void key(fixture *f, cui_key key, unsigned modifiers) {
    send(f, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = key, .modifiers = modifiers});
}

static void activate(fixture *f, cui_id id) {
    assert(id);
    send(f, (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                        .accessibility_target = id,
                        .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE});
}

static void pointer(fixture *f, cui_id id, cui_event_type type, cui_pointer_type device) {
    cui_rect b = cui_bounds(f->ui, id);
    assert(b.w > 0 && b.h > 0);
    send(f, (cui_event){.type = type,
                        .x = b.x + b.w / 2,
                        .y = b.y + b.h / 2,
                        .pointer_type = device,
                        .pointer_id = 1});
}

static void replace(fixture *f, const char *draft) {
    key(f, CUI_KEY_A, CUI_MOD_CTRL);
    cui_event text = {.type = CUI_EVENT_TEXT};
    assert(strlen(draft) < sizeof text.text);
    strcpy(text.text, draft);
    send(f, text);
}

static void mixed(bool swatch_first) {
    fixture f = {0};
    init(&f);
    assert(!frame(&f).value.present);
    activate(&f, TRIGGER);
    assert(frame(&f).open);
    assert(f.opens == 1 && f.lifecycle.cause == CUI_COLOR_PICKER_POPUP_TRIGGER &&
           f.lifecycle.event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    cui_id hex = role(&f, CUI_ROLE_TEXTBOX, 0);
    cui_id duplicate = role(&f, CUI_ROLE_RADIO, 2);
    assert(hex && duplicate && cui_focused(f.ui) == hex &&
           duplicate != role(&f, CUI_ROLE_RADIO, 1));
    replace(&f, "#0F0");
    if (swatch_first)
        activate(&f, duplicate);
    key(&f, CUI_KEY_ENTER, 0);
    if (!swatch_first)
        activate(&f, duplicate);
    replace(&f, "#FFF"); /* A closing scope discards this trailing edit. */
    cui_color_picker_popup_result r = frame(&f);
    assert(!r.open && r.value.present && f.opens == 1 && f.closes == 1 && f.commits == 1);
    assert(r.commit.event.event_index == 2 && r.commit.value.color.h == f.choice.value.color.h);
    if (swatch_first) {
        assert(r.commit.cause == CUI_COLOR_PICKER_POPUP_SWATCH && r.commit.swatch == 1);
        assert(r.commit.event.target == duplicate && r.value.color.h == 0);
        assert(r.commit.event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
        assert(!strcmp(f.state.entry.draft, "#FF0000"));
    } else {
        assert(r.commit.cause == CUI_COLOR_PICKER_POPUP_HEX && r.commit.swatch == SIZE_MAX);
        assert(r.commit.event.target == hex &&
               r.commit.event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
        assert(!(r.commit.event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
        assert(!strcmp(f.state.entry.draft, "#0F0"));
    }
    assert(!frame(&f).commit.cause && f.commits == 1);
    const cui_color_picker_popup_commit_event copied = f.choice;
    /* Equal swatch selection is still an explicit commit. */
    if (swatch_first) {
        activate(&f, TRIGGER);
        assert(frame(&f).open);
        const cui_semantic *selected = node(&f, role(&f, CUI_ROLE_RADIO, 2));
        assert(selected && selected->checked);
        activate(&f, selected->id);
        assert(frame(&f).commit.cause == CUI_COLOR_PICKER_POPUP_SWATCH && f.commits == 2);
        assert(f.choice.previous.present && f.choice.previous.color.h == f.choice.value.color.h);
    }
    assert(cui_color_hsla_entry_sync(&f.state.entry, (cui_color_hsla_value){0}, true) ==
           CUI_COLOR_HSLA_ENTRY_OK);
    assert(!frame(&f).value.present && f.commits == (swatch_first ? 2u : 1u));
    cui_color_hsla_entry_destroy(&f.state.entry);
    cui_destroy(f.ui);
    assert(copied.event.event_index == 2); /* Copied evidence outlives the context. */
}

static void preview_and_dismiss(void) {
    fixture f = {0};
    init(&f);
    frame(&f);
    cui_focus(f.ui, TRIGGER);
    key(&f, CUI_KEY_ENTER, 0);
    assert(frame(&f).open);
    cui_id swatch = role(&f, CUI_ROLE_RADIO, 1);
    pointer(&f, swatch, CUI_EVENT_POINTER_MOVE, CUI_POINTER_MOUSE);
    cui_color_picker_popup_result r = frame(&f);
    assert(r.open && r.preview.present && !r.value.present && !f.commits);
    replace(&f, "#12");
    key(&f, CUI_KEY_ENTER, 0);
    r = frame(&f);
    assert(r.open && r.rejected_submits == 1 && !r.value.present && !f.commits);
    assert(!strcmp(f.state.entry.draft, "#12"));
    key(&f, CUI_KEY_TAB, 0);
    assert(frame(&f).open && cui_focused(f.ui) == swatch);
    key(&f, CUI_KEY_ESCAPE, 0);
    assert(frame(&f).transition.cause == CUI_COLOR_PICKER_POPUP_ESCAPE && f.closes == 1);
    pointer(&f, TRIGGER, CUI_EVENT_POINTER_DOWN, CUI_POINTER_TOUCH);
    pointer(&f, TRIGGER, CUI_EVENT_POINTER_UP, CUI_POINTER_TOUCH);
    r = frame(&f);
    assert(r.open && !r.preview.present && !f.state.entry.draft[0]);
    assert(r.transition.event.activation.release.type == CUI_POINTER_TOUCH);

    send(&f, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                         .x = 415,
                         .y = 255,
                         .click_count = 2,
                         .pointer_type = CUI_POINTER_PEN});
    r = frame(&f);
    assert(!r.open && r.transition.cause == CUI_COLOR_PICKER_POPUP_OUTSIDE);
    assert(r.transition.has_pointer_down && r.transition.pointer_down.type == CUI_POINTER_PEN &&
           r.transition.pointer_down.x == 415 && r.transition.pointer_down.click_count == 2);

    activate(&f, TRIGGER);
    assert(frame(&f).open);
    f.options.disabled = true;
    assert(!frame(&f).open && !f.state.overlay.open && f.closes == 2);
    assert(!cui_accessibility_action_supported(f.ui, TRIGGER, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!frame(&f).open && f.opens == 3);
    f.options.disabled = false;
    frame(&f);
    activate(&f, TRIGGER);
    assert(frame(&f).open);
    f.inert = true;
    assert(!frame(&f).open && !node(&f, TRIGGER));
    f.inert = false;
    assert(!frame(&f).open && !f.state.overlay.open);
    activate(&f, TRIGGER);
    assert(frame(&f).open);
    f.layout = true;
    assert(!frame(&f).open && !node(&f, TRIGGER));
    f.layout = false;
    assert(!frame(&f).open);
    activate(&f, TRIGGER);
    assert(frame(&f).open);
    f.omit = true;
    frame(&f);
    f.omit = false;
    assert(!frame(&f).open && f.opens == 6 && f.closes == 2);
    cui_color_hsla_entry_destroy(&f.state.entry);
    cui_destroy(f.ui);
}

int main(void) {
    mixed(false);
    mixed(true);
    preview_and_dismiss();
}
