/* SPDX-License-Identifier: MIT */
#include "cui/cui_color_picker_popup.h"
#include <assert.h>
#include <math.h>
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
    cui_color_picker_channels_change channels;
    size_t opens, closes, commits, channel_batches, ramps;
    uint64_t hue_revision;
    cui_edit *edit_during_callback;
    bool omit, inert, layout, consume_first;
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
    assert(f->lifecycle.cause == event->cause && !f->lifecycle.open);
    assert(event->event.kind == CUI_COMPONENT_EVENT_COMMIT);
    assert(event->value.present && f->state.entry.committed.present);
    assert(event->value.color.h == f->state.entry.committed.color.h);
}

static void channel_change(void *user, const cui_color_picker_channels_change *event) {
    fixture *f = user;
    assert(f->state.overlay.open && event->event.kind == CUI_COMPONENT_EVENT_CHANGE);
    assert(f->state.entry.committed.color.a == event->value.color.a);
    ++f->channel_batches;
    f->channels = *event;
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
    if (f->consume_first)
        assert(cui_consume_event(f->ui, 0));
    cui_begin_box(f->ui, 3, (cui_box){.padding = 12, .inert = f->inert, .layout_only = f->layout});
    cui_color_picker_popup_result r = {0};
    if (!f->omit)
        r = cui_color_picker_popup(
            f->ui, TRIGGER, &f->theme, cui_string("Accent"), &f->state, f->options,
            (cui_color_picker_popup_handler){.on_open_change = open_change,
                                             .on_commit = commit,
                                             .user = f,
                                             .on_channels_change = channel_change});
    cui_button(f->ui, NEIGHBOR, &f->theme, cui_string("Neighbor"), false);
    cui_end_box(f->ui);
    cui_draw_list draw = cui_end_frame(f->ui);
    f->ramps = 0;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *d = &draw.commands[i];
        cui_bitmap b = d->bitmap.bitmap;
        if (d->type != CUI_DRAW_IMAGE || b.width != 256 || b.height != 1)
            continue;
        if (f->ramps == 0) {
            assert(b.pixels[0] == 255 && b.pixels[1] == 0 && b.pixels[2] == 0);
            assert(!memcmp(b.pixels, b.pixels + 4 * 255, 4));
            f->hue_revision = b.revision;
        }
        if (f->ramps == 3)
            assert(b.pixels[3] == 0 && b.pixels[4 * 255 + 3] == 255);
        ++f->ramps;
    }
    assert(cui_last_error(f->ui) == CUI_OK);
    assert(r.edit_error == CUI_EDIT_OK && r.outcome == CUI_COLOR_HSLA_ENTRY_OK);
    if (!f->omit && !f->inert && !f->layout) {
        const cui_semantic *trigger = node(f, TRIGGER);
        assert(trigger && trigger->details.expanded == r.open);
        assert((trigger->details.controls != 0) == r.open);
        const size_t index = (size_t)(trigger - cui_semantics(f->ui, NULL));
        assert(cui_semantic_popup_v1(f->ui, index) == CUI_SEMANTIC_POPUP_DIALOG);
        assert(cui_semantic_expandable_v1(f->ui, index));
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
        assert(node(&f, role(&f, CUI_ROLE_RADIO, 1))->checked);
        assert(!node(&f, duplicate)->checked);
        activate(&f, duplicate);
        assert(frame(&f).commit.cause == CUI_COLOR_PICKER_POPUP_SWATCH && f.commits == 2);
        assert(f.choice.swatch == 1 && f.choice.event.target == duplicate);
        assert(f.choice.previous.present && f.choice.previous.color.h == f.choice.value.color.h);
    }
    assert(cui_color_hsla_entry_sync(&f.state.entry, (cui_color_hsla_value){0}, true) ==
           CUI_COLOR_HSLA_ENTRY_OK);
    assert(!frame(&f).value.present && f.commits == (swatch_first ? 2u : 1u));
    cui_color_hsla_entry_destroy(&f.state.entry);
    cui_destroy(f.ui);
    assert(copied.event.event_index == 2); /* Copied evidence outlives the context. */
}

static void palette_grid(bool narrow) {
    fixture f = {0};
    init(&f);
    cui_color_hsla colors[10];
    for (size_t i = 0; i < sizeof colors / sizeof colors[0]; ++i)
        colors[i] = (cui_color_hsla){(float)i / 10, .7f, .45f, 1};
    f.options.palette = colors;
    f.options.palette_count = sizeof colors / sizeof colors[0];
    if (narrow)
        f.options.viewport = (cui_rect){0, 0, 180, 132};
    frame(&f);
    activate(&f, TRIGGER);
    assert(frame(&f).open);
    key(&f, CUI_KEY_TAB, 0);
    assert(frame(&f).open);
    const cui_id first = role(&f, CUI_ROLE_RADIO, 1);
    const cui_id second = role(&f, CUI_ROLE_RADIO, 2);
    const cui_id index = role(&f, CUI_ROLE_RADIO, narrow ? 6 : 8);
    const cui_id last = role(&f, CUI_ROLE_RADIO, 10);
    assert(first && second && index && last && cui_focused(f.ui) == first);

    key(&f, CUI_KEY_RIGHT, CUI_MOD_CTRL);
    send(&f, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_RIGHT, .ime_composing = true});
    assert(frame(&f).open && cui_focused(f.ui) == first);
    f.consume_first = true;
    key(&f, CUI_KEY_RIGHT, 0);
    assert(frame(&f).open && cui_focused(f.ui) == first);
    f.consume_first = false;
    key(&f, CUI_KEY_RIGHT, 0);
    key(&f, CUI_KEY_DOWN, 0);
    cui_color_picker_popup_result r = frame(&f);
    assert(r.open && !r.commit.cause && !r.value.present && cui_focused(f.ui) == index);
    if (narrow) {
        key(&f, CUI_KEY_DOWN, 0);
        key(&f, CUI_KEY_DOWN, 0);
        key(&f, CUI_KEY_RIGHT, 0);
        assert(frame(&f).open && cui_focused(f.ui) == last);
        const cui_rect panel = cui_bounds(f.ui, f.state.overlay.id);
        const cui_rect chip = cui_bounds(f.ui, last);
        assert(chip.y >= panel.y + 7.9f && chip.y + chip.h <= panel.y + panel.h - 7.9f);
        assert(f.state.scroll.y > 0);
    }
    key(&f, CUI_KEY_HOME, 0);
    assert(frame(&f).open && cui_focused(f.ui) == first);
    key(&f, CUI_KEY_END, 0);
    assert(frame(&f).open && cui_focused(f.ui) == last);
    key(&f, CUI_KEY_HOME, 0);
    assert(frame(&f).open && cui_focused(f.ui) == first);
    if (narrow) {
        for (unsigned position = 2; position <= 10; ++position) {
            key(&f, CUI_KEY_TAB, 0);
            assert(frame(&f).open && cui_focused(f.ui) == role(&f, CUI_ROLE_RADIO, position));
        }
        const cui_rect panel = cui_bounds(f.ui, f.state.overlay.id);
        const cui_rect chip = cui_bounds(f.ui, last);
        assert(chip.y >= panel.y + 7.9f && chip.y + chip.h <= panel.y + panel.h - 7.9f);
        key(&f, CUI_KEY_HOME, 0);
        assert(frame(&f).open && cui_focused(f.ui) == first);
    }

    key(&f, CUI_KEY_SPACE, 0);
    key(&f, CUI_KEY_RIGHT, 0);
    send(&f, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_SPACE});
    assert(frame(&f).open && cui_focused(f.ui) == second && f.commits == 0);
    key(&f, CUI_KEY_HOME, 0);
    assert(frame(&f).open && cui_focused(f.ui) == first);

    key(&f, CUI_KEY_SPACE, 0);
    assert(frame(&f).open);
    key(&f, CUI_KEY_RIGHT, 0);
    assert(frame(&f).open && cui_focused(f.ui) == second);
    key(&f, CUI_KEY_HOME, 0);
    assert(frame(&f).open && cui_focused(f.ui) == first);
    send(&f, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_SPACE});
    assert(frame(&f).open && f.commits == 0);

    key(&f, CUI_KEY_RIGHT, 0);
    key(&f, CUI_KEY_DOWN, 0);
    if (narrow) {
        key(&f, CUI_KEY_SPACE, 0);
        r = frame(&f);
        assert(r.open && !r.commit.cause && cui_focused(f.ui) == index);
        send(&f, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_SPACE});
    } else {
        key(&f, CUI_KEY_ENTER, 0);
    }
    r = frame(&f);
    assert(!r.open && r.commit.cause == CUI_COLOR_PICKER_POPUP_SWATCH && f.commits == 1);
    assert(r.commit.swatch == (narrow ? 5u : 7u) && r.commit.event.target == index);
    assert(r.commit.event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
    assert(r.commit.event.activation.target == (narrow ? index : first) &&
           r.commit.event.event_index == (narrow ? 0u : 2u));
    assert(r.value.color.h == colors[r.commit.swatch].h && cui_focused(f.ui) == TRIGGER);
    assert(!frame(&f).commit.cause && f.commits == 1);
    cui_color_hsla_entry_destroy(&f.state.entry);
    cui_destroy(f.ui);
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

static void live_channels(void) {
    fixture f = {0};
    init(&f);
    cui_color_hsla initial = {.2f, .713456f, .345678f, .8f};
    assert(cui_color_hsla_entry_sync(&f.state.entry, (cui_color_hsla_value){true, initial}, true) ==
           CUI_COLOR_HSLA_ENTRY_OK);
    frame(&f);
    activate(&f, TRIGGER);
    assert(frame(&f).open && !role(&f, CUI_ROLE_TAB, 0));
    f.options.hsla_tab = true;
    frame(&f);
    cui_id palette_tab = role(&f, CUI_ROLE_TAB, 1);
    cui_id hsla_tab = role(&f, CUI_ROLE_TAB, 2);
    assert(palette_tab && hsla_tab && node(&f, palette_tab)->details.selected);
    key(&f, CUI_KEY_TAB, CUI_MOD_SHIFT);
    frame(&f);
    assert(cui_focused(f.ui) == palette_tab);
    key(&f, CUI_KEY_RIGHT, 0);
    cui_color_picker_popup_result r = frame(&f);
    assert(r.open && r.tab == CUI_COLOR_PICKER_HSLA && f.ramps == 4);
    assert(node(&f, hsla_tab)->details.selected && !role(&f, CUI_ROLE_RADIO, 1));
    uint64_t ramp_revision = f.hue_revision;

    cui_id hue =
        cui_base_slider_model_part_id_v1(f.state.channels[0].owner, CUI_SLIDER_MODEL_END_THUMB);
    cui_id alpha =
        cui_base_slider_model_part_id_v1(f.state.channels[3].owner, CUI_SLIDER_MODEL_END_THUMB);
    assert(node(&f, hue)->role == CUI_ROLE_SLIDER && node(&f, alpha)->role == CUI_ROLE_SLIDER);
    cui_focus(f.ui, hue);
    key(&f, CUI_KEY_RIGHT, 0);
    key(&f, CUI_KEY_RIGHT, 0);
    cui_accessibility_set_value_v1 numeric = {1, 0, .42};
    assert(cui_queue_accessibility_set_value_v1(f.ui, alpha, sizeof numeric, &numeric));
    r = frame(&f);
    assert(r.open && !r.commit.cause && !f.commits && f.channel_batches == 1);
    assert(r.channels.applied_count == 3 &&
           r.channels.channel_mask == (CUI_COLOR_PICKER_HUE | CUI_COLOR_PICKER_ALPHA) &&
           r.channels.last_channel == CUI_COLOR_PICKER_ALPHA);
    assert(r.channels.event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY &&
           r.channels.event.event_index == 2 && r.channels.input.accessibility_value == .42);
    assert(r.channels.previous.color.s == initial.s && r.value.color.s == initial.s &&
           r.value.color.l == initial.l && fabsf(r.value.color.h - .22f) < .00001f &&
           fabsf(r.value.color.a - .42f) < .00001f);
    assert(f.channels.value.color.h == r.value.color.h);
    assert(!frame(&f).channels.applied_count && f.channel_batches == 1 &&
           f.hue_revision == ramp_revision);

    pointer(&f, cui_base_slider_model_part_id_v1(f.state.channels[3].owner, CUI_SLIDER_MODEL_TRACK),
            CUI_EVENT_POINTER_DOWN, CUI_POINTER_TOUCH);
    r = frame(&f);
    assert(r.open && r.channels.channel_mask == CUI_COLOR_PICKER_ALPHA &&
           r.channels.event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    pointer(&f, alpha, CUI_EVENT_POINTER_UP, CUI_POINTER_TOUCH);
    frame(&f);
    key(&f, CUI_KEY_ESCAPE, 0);
    assert(!frame(&f).open && f.closes == 1 && cui_focused(f.ui) == TRIGGER);
    activate(&f, TRIGGER);
    assert(frame(&f).tab == CUI_COLOR_PICKER_PALETTE);
    activate(&f, hsla_tab);
    assert(frame(&f).tab == CUI_COLOR_PICKER_HSLA && f.hue_revision > ramp_revision);

    /* A valid hex submit wins even over earlier channel input in this frame. */
    size_t before = f.channel_batches;
    cui_focus(f.ui, role(&f, CUI_ROLE_TEXTBOX, 0));
    assert(cui_queue_accessibility_set_value_v1(f.ui, alpha, sizeof numeric, &numeric));
    replace(&f, "#123456AA");
    key(&f, CUI_KEY_ENTER, 0);
    r = frame(&f);
    assert(!r.open && r.commit.cause == CUI_COLOR_PICKER_POPUP_HEX && !r.channels.applied_count);
    assert(f.channel_batches == before && f.closes == 2 && f.commits == 1);

    cui_color_hsla_entry_destroy(&f.state.entry);
    cui_destroy(f.ui);
}

int main(void) {
    live_channels();
    mixed(false);
    mixed(true);
    preview_and_dismiss();
    palette_grid(false);
    palette_grid(true);
}
