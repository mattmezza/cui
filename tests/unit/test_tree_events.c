/* SPDX-License-Identifier: MIT */
#include "cui/cui_icon.h"
#include "cui/cui_tree_events.h"
#include <assert.h>
#include <string.h>
typedef struct {
    cui_context *ui;
    cui_tree_model *model;
    cui_tree_node nodes[5];
    bool expanded[5];
    cui_tree_state state;
    cui_id selected;
    cui_tree_options options;
    cui_tree_selection_change changes[32];
    size_t count;
    cui_tree_expansion_change expansions[32];
    size_t expansion_count;
    cui_tree_activation activations[32];
    size_t activation_count;
    char order[96];
    size_t order_count;
    cui_draw_list draw;
    bool legacy, base, pre_submit, passive, inert, consume;
} fixture;
static void selected(void *user, const cui_tree_selection_change *change) {
    fixture *f = user;
    assert(f->count < 32 && f->selected == change->value && change->previous != change->value);
    assert(change->event.target == 10 && change->event.kind == CUI_COMPONENT_EVENT_CHANGE);
    assert(change->node_index < 5 && f->nodes[change->node_index].key == change->value);
    assert(change->event.flags & CUI_COMPONENT_EVENT_HAS_FRAME);
    assert(change->event.flags & CUI_COMPONENT_EVENT_HAS_INDEX);
    f->changes[f->count++] = *change;
    assert(f->order_count < sizeof f->order);
    f->order[f->order_count++] = 'S';
}
static void expanded(void *user, const cui_tree_expansion_change *change) {
    fixture *f = user;
    assert(f->expansion_count < 32 && change->event.target == 10);
    assert(change->node_index == 0 && change->key == 1);
    assert(change->previous != change->expanded);
    assert(f->expanded[0] == change->expanded);
    assert(cui_tree_expanded(f->model, 0) == change->expanded);
    assert(cui_tree_visible_count(f->model) == (change->expanded ? 5 : 2));
    if (!f->pre_submit) {
        size_t count;
        const cui_semantic *sem = cui_semantics(f->ui, &count);
        for (size_t i = 0; i < count; ++i)
            assert(sem[i].role != CUI_ROLE_TREE);
    }
    f->expansions[f->expansion_count++] = *change;
    assert(f->order_count < sizeof f->order);
    f->order[f->order_count++] = 'E';
}
static void activated(void *user, const cui_tree_activation *event) {
    fixture *f = user;
    assert(f->activation_count < 32 && event->event.target == 10);
    assert(event->event.kind == CUI_COMPONENT_EVENT_ACTIVATE);
    assert(f->selected == event->key && f->state.cursor == event->key);
    assert(f->nodes[event->node_index].key == event->key);
    f->activations[f->activation_count++] = *event;
    assert(f->order_count < sizeof f->order);
    f->order[f->order_count++] = 'A';
}
static cui_tree_event_result frame(fixture *f, bool observe) {
    assert(cui_begin_frame(f->ui, 500, 300, .016f));
    cui_begin_box(f->ui, 1000, (cui_box){.layout_only = f->passive, .inert = f->inert});
    if (f->consume)
        assert(cui_consume_event(f->ui, 0));
    if (f->pre_submit)
        cui_tree_submit(f->ui, 10, f->model, &f->state, f->selected, f->options);
    cui_tree_event_result out = {0};
    cui_theme t = cui_theme_light();
    cui_tree_handler handler = {.on_selection_change = observe ? selected : NULL,
                                .on_expansion_change = observe ? expanded : NULL,
                                .on_activate = observe ? activated : NULL,
                                .user = f};
    if (f->pre_submit)
        out = cui_tree_reduce_events(f->ui, 10, f->model, &f->state, &f->selected, f->options,
                                     handler);
    else if (f->base) {
        if (f->legacy)
            out.result = cui_base_tree(f->ui, 10, f->model, &f->state, &f->selected, f->options);
        else
            out = cui_base_tree_events(f->ui, 10, f->model, &f->state, &f->selected, f->options,
                                       handler);
        size_t n;
        const cui_semantic *sem = cui_semantics(f->ui, &n);
        for (size_t i = 0; i < n; ++i) {
            cui_begin_box(f->ui, sem[i].id, (cui_box){.width = 200, .height = 24});
            cui_end_box(f->ui);
        }
    } else if (f->legacy)
        out.result = cui_tree(f->ui, 10, &t, f->model, &f->state, &f->selected, f->options);
    else
        out =
            cui_tree_events(f->ui, 10, &t, f->model, &f->state, &f->selected, f->options, handler);
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK && out.result.error == CUI_TREE_OK);
    return out;
}
static void init(fixture *f, bool legacy, bool base) {
    memset(f, 0, sizeof *f);
    f->legacy = legacy;
    f->base = base;
    f->ui = cui_create((cui_config){.max_elements = 128, .max_commands = 256});
    f->model = cui_tree_create(8);
    assert(f->ui && f->model);
    const cui_tree_node nodes[] = {{1, {"Root", 4}, 0, false},
                                   {2, {"Alpha", 5}, 1, false},
                                   {3, {"Disabled", 8}, 1, true},
                                   {4, {"Beta", 4}, 1, false},
                                   {5, {"Zulu", 4}, 0, false}};
    memcpy(f->nodes, nodes, sizeof nodes);
    f->expanded[0] = true;
    f->selected = 1;
    assert(cui_tree_rebuild(f->model, f->nodes, f->expanded, 5) == CUI_TREE_OK);
    f->options = (cui_tree_options){.width = 240, .height = 200, .row_height = 32, .dt = .016f};
    frame(f, true);
    cui_focus(f->ui, cui_tree_row_id(10, 1));
}
static void done(fixture *f) {
    cui_destroy(f->ui);
    cui_tree_destroy(f->model);
}
static void key(fixture *f, cui_key k) {
    assert(cui_queue_event(f->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = k}));
}
static void click(fixture *f, cui_id key) {
    cui_rect r = cui_bounds(f->ui, cui_tree_row_id(10, key));
    assert(r.w > 0 && r.h > 0);
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = r.x + r.w - 3, .y = r.y + 4}));
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = r.x + r.w - 3, .y = r.y + 4}));
}
static void equal(fixture *a, fixture *b, cui_tree_event_result x, cui_tree_event_result y) {
    assert(x.result.selection_changed == y.result.selection_changed &&
           x.result.expansion_changed == y.result.expansion_changed &&
           x.result.activated == y.result.activated && x.result.error == y.result.error);
    assert(a->selected == b->selected && !memcmp(a->expanded, b->expanded, sizeof a->expanded));
    assert(a->state.cursor == b->state.cursor && a->state.scroll == b->state.scroll &&
           a->state.search_length == b->state.search_length &&
           a->state.search_time == b->state.search_time);
    assert(!memcmp(a->state.search, b->state.search, sizeof a->state.search));
    assert(cui_focused(a->ui) == cui_focused(b->ui));
    assert(cui_tree_visible_count(a->model) == cui_tree_visible_count(b->model));
    size_t ne;
    cui_frame_events(a->ui, &ne);
    for (size_t e = 0; e < ne; ++e)
        assert(cui_event_consumed(a->ui, e) == cui_event_consumed(b->ui, e));
    assert(a->draw.count == b->draw.count);
    for (size_t i = 0; i < a->draw.count; ++i) {
        const cui_draw_command *p = a->draw.commands + i, *q = b->draw.commands + i;
        assert(p->type == q->type && !memcmp(&p->bounds, &q->bounds, sizeof p->bounds));
        assert(!memcmp(&p->color, &q->color, sizeof p->color));
        assert(p->text.length == q->text.length);
        if (p->text.length)
            assert(!memcmp(p->text.data, q->text.data, p->text.length));
    }
    size_t na, nb;
    const cui_semantic *sa = cui_semantics(a->ui, &na), *sb = cui_semantics(b->ui, &nb);
    assert(na == nb);
    for (size_t i = 0; i < na; ++i)
        assert(sa[i].id == sb[i].id && sa[i].role == sb[i].role &&
               sa[i].details.selected == sb[i].details.selected &&
               sa[i].details.expanded == sb[i].details.expanded);
}
static cui_tree_event_result paired(fixture *a, fixture *b, bool observe) {
    cui_tree_event_result x = frame(a, false), y = frame(b, observe);
    equal(a, b, x, y);
    return y;
}
static void localized_typeahead(bool base) {
    fixture a, b;
    init(&a, true, base);
    init(&b, false, base);
    const cui_str labels[] = {cui_string(u8"\u00c9quipe"), cui_string(u8"\u00e9tape"),
                              cui_string(u8"\u00e9dition"),
                              cui_string(u8"\u03a3\u03af\u03b3\u03bc\u03b1")};
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; ++i)
        a.nodes[i + 1].label = b.nodes[i + 1].label = labels[i];
    assert(cui_tree_rebuild(a.model, a.nodes, a.expanded, 5) == CUI_TREE_OK);
    assert(cui_tree_rebuild(b.model, b.nodes, b.expanded, 5) == CUI_TREE_OK);
    paired(&a, &b, true);

    for (unsigned event = 0; event < 2; ++event) {
        char input[2];
        memcpy(input, event ? u8"\u00c9" : u8"\u00e9", sizeof input);
        cui_event data = {.type = CUI_EVENT_TEXT, .text_data = input, .text_length = sizeof input};
        assert(cui_queue_event(a.ui, data) && cui_queue_event(b.ui, data));
        memset(input, 0, sizeof input);
        cui_tree_event_result result = paired(&a, &b, true);
        cui_id hit = event ? 4 : 2;
        assert(result.selection_count == 1 && result.result.selection_changed &&
               !result.activation_count && b.selected == hit);
        assert(cui_focused(b.ui) == cui_tree_row_id(10, hit));
        assert(b.changes[event].value == hit && b.changes[event].event.event_index == 0 &&
               b.changes[event].event.source == CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
    }
    a.options.dt = b.options.dt = .8f;
    a.options.manual_selection = b.options.manual_selection = true;
    const cui_event sigma = {.type = CUI_EVENT_TEXT, .text = u8"\u03c2"};
    assert(cui_queue_event(a.ui, sigma) && cui_queue_event(b.ui, sigma));
    cui_tree_event_result result = paired(&a, &b, true);
    assert(!result.selection_count && !result.activation_count && b.selected == 4);
    assert(b.state.cursor == 5 && cui_focused(b.ui) == cui_tree_row_id(10, 5));

    /* Neither the prefix capacity nor the input limit can split a scalar. */
    for (unsigned bytes = 2; bytes <= 4; bytes += 2) {
        char long_input[66];
        memset(long_input, 'x', 62);
        memcpy(long_input + 62, bytes == 2 ? u8"\u00e9" : u8"\U0001f4c4", bytes);
        cui_event data = {
            .type = CUI_EVENT_TEXT, .text_data = long_input, .text_length = 62 + bytes};
        assert(cui_queue_event(a.ui, data) && cui_queue_event(b.ui, data));
        result = paired(&a, &b, true);
        assert(!result.selection_count && !result.activation_count && b.state.search_length == 62);
        assert(!memcmp(b.state.search, long_input, b.state.search_length));
        assert(b.state.search[b.state.search_length] == '\0');
    }
    done(&a);
    done(&b);
}

static void selection(bool base) {
    fixture a, b;
    init(&a, true, base);
    init(&b, false, base);
    key(&a, CUI_KEY_DOWN);
    key(&b, CUI_KEY_DOWN);
    key(&a, CUI_KEY_UP);
    key(&b, CUI_KEY_UP);
    cui_tree_event_result r = paired(&a, &b, true);
    assert(!r.result.selection_changed && r.selection_count == 2 && b.count == 2 &&
           b.selected == 1);
    assert(b.changes[0].previous == 1 && b.changes[0].value == 2);
    assert(b.changes[1].previous == 2 && b.changes[1].value == 1);
    assert(b.changes[0].event.event_index == 0 && b.changes[1].event.event_index == 1);
    assert(b.changes[0].event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    assert(!(b.changes[0].event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
    a.options.manual_selection = b.options.manual_selection = true;
    key(&a, CUI_KEY_DOWN);
    key(&b, CUI_KEY_DOWN);
    assert(!paired(&a, &b, true).selection_count);
    click(&a, 4);
    click(&b, 4);
    r = paired(&a, &b, true);
    assert(r.selection_count == 1 && b.selected == 4 && r.result.activated == 4);
    click(&a, 4);
    click(&b, 4);
    assert(!paired(&a, &b, true).selection_count);
    a.options.manual_selection = b.options.manual_selection = false;
    assert(cui_queue_event(a.ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "z"}));
    assert(cui_queue_event(b.ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "z"}));
    r = paired(&a, &b, true);
    assert(r.selection_count == 1 && b.selected == 5);
    assert(b.changes[b.count - 1].event.source == CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
    key(&a, CUI_KEY_HOME);
    key(&b, CUI_KEY_HOME);
    r = paired(&a, &b, false);
    assert(r.result.selection_changed && !r.selection_count && b.selected == 1);
    a.consume = b.consume = true;
    key(&a, CUI_KEY_DOWN);
    key(&b, CUI_KEY_DOWN);
    assert(!paired(&a, &b, true).selection_count);
    a.consume = b.consume = false;
    a.options.disabled = b.options.disabled = true;
    key(&a, CUI_KEY_DOWN);
    key(&b, CUI_KEY_DOWN);
    assert(!paired(&a, &b, true).selection_count);
    a.options.disabled = b.options.disabled = false;
    paired(&a, &b, true);
    a.inert = b.inert = true;
    key(&a, CUI_KEY_DOWN);
    key(&b, CUI_KEY_DOWN);
    assert(!paired(&a, &b, true).selection_count);
    a.inert = b.inert = false;
    a.passive = b.passive = true;
    key(&a, CUI_KEY_DOWN);
    key(&b, CUI_KEY_DOWN);
    assert(!paired(&a, &b, true).selection_count);
    a.passive = b.passive = false;
    cui_tree_selection_change copy = b.changes[0];
    assert(cui_begin_frame(b.ui, 500, 300, .016f));
    cui_end_frame(b.ui); /* deferred omission */
    done(&a);
    done(&b);
    assert(copy.value == 2 && copy.event.target == 10);
}
static void accepted_evidence(void) {
    fixture f;
    init(&f, false, false);
    f.pre_submit = true;
    click(&f, 4);
    cui_tree_event_result r = frame(&f, true);
    assert(r.selection_count == 1 && f.count == 1);
    assert(f.changes[0].event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
    assert(f.changes[0].event.activation.target == cui_tree_row_id(10, 4));
    assert(f.changes[0].event.target == 10);
    done(&f);
}
static void toggle(fixture *f) {
    cui_rect r = cui_bounds(f->ui, cui_tree_toggle_id(10, 1));
    assert(r.w > 0 && r.h > 0);
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = r.x + 2, .y = r.y + 2}));
    assert(cui_queue_event(f->ui,
                           (cui_event){.type = CUI_EVENT_POINTER_UP, .x = r.x + 2, .y = r.y + 2}));
}
static void expansion(bool base) {
    fixture a, b;
    init(&a, true, base);
    init(&b, false, base);
    key(&a, CUI_KEY_LEFT);
    key(&b, CUI_KEY_LEFT);
    key(&a, CUI_KEY_RIGHT);
    key(&b, CUI_KEY_RIGHT);
    cui_tree_event_result r = paired(&a, &b, true);
    assert(r.result.expansion_changed && !r.result.selection_changed && r.expansion_count == 2);
    assert(b.expansions[0].previous && !b.expansions[0].expanded);
    assert(!b.expansions[1].previous && b.expansions[1].expanded);
    assert(b.expansions[0].event.event_index == 0 && b.expansions[1].event.event_index == 1);
    assert(b.expansions[0].event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    assert(!(b.expansions[0].event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
    toggle(&a);
    toggle(&b);
    toggle(&a);
    toggle(&b);
    r = paired(&a, &b, true);
    assert(r.expansion_count == 2 && b.expanded[0]);
    assert(b.expansions[2].event.event_index == 1 && b.expansions[3].event.event_index == 3);
    assert(b.expansions[2].event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    key(&a, CUI_KEY_LEFT);
    key(&b, CUI_KEY_LEFT);
    r = paired(&a, &b, false);
    assert(r.result.expansion_changed && !r.expansion_count && !b.expanded[0]);
    /* Programmatic setter/rebuild is not observed; repair has no expansion event. */
    assert(cui_tree_set_expanded(a.model, 1, true) && cui_tree_set_expanded(b.model, 1, true));
    assert(!paired(&a, &b, true).expansion_count);
    a.options.disabled = b.options.disabled = true;
    key(&a, CUI_KEY_LEFT);
    key(&b, CUI_KEY_LEFT);
    assert(!paired(&a, &b, true).expansion_count);
    a.options.disabled = b.options.disabled = false;
    paired(&a, &b, true);
    a.inert = b.inert = true;
    key(&a, CUI_KEY_LEFT);
    key(&b, CUI_KEY_LEFT);
    assert(!paired(&a, &b, true).expansion_count);
    a.inert = b.inert = false;
    a.passive = b.passive = true;
    key(&a, CUI_KEY_LEFT);
    key(&b, CUI_KEY_LEFT);
    assert(!paired(&a, &b, true).expansion_count);
    cui_tree_expansion_change copy = b.expansions[0];
    done(&a);
    done(&b);
    assert(copy.key == 1 && !copy.expanded);
}
static void expansion_accepted(void) {
    fixture f;
    init(&f, false, false);
    f.pre_submit = true;
    toggle(&f);
    cui_tree_event_result r = frame(&f, true);
    assert(r.expansion_count == 1 && !f.expanded[0]);
    assert(f.expansions[0].event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
    assert(f.expansions[0].event.activation.target == cui_tree_toggle_id(10, 1));
    assert(f.expansions[0].event.target == 10);
    done(&f);
}
static void activation(bool base) {
    fixture a, b;
    init(&a, true, base);
    init(&b, false, base);
    click(&a, 4);
    click(&b, 4);
    click(&a, 4);
    click(&b, 4);
    cui_tree_event_result r = paired(&a, &b, true);
    assert(r.selection_count == 1 && r.activation_count == 2 && r.result.activated == 4);
    assert(b.order_count == 3 && !memcmp(b.order, "SAA", 3));
    assert(b.activations[0].event.event_index == 1 && b.activations[1].event.event_index == 3);
    assert(b.activations[0].event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    assert(!(b.activations[0].event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
    click(&a, 2);
    click(&b, 2);
    click(&a, 4);
    click(&b, 4);
    r = paired(&a, &b, true);
    assert(r.selection_count == 2 && !r.result.selection_changed && r.activation_count == 2);
    assert(b.order_count == 7 && !memcmp(b.order + 3, "SASA", 4));
    cui_focus(a.ui, cui_tree_row_id(10, 4));
    cui_focus(b.ui, cui_tree_row_id(10, 4));
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    r = paired(&a, &b, true);
    assert(r.activation_count == 2 && !r.selection_count);
    assert(b.activations[4].event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    key(&a, CUI_KEY_HOME);
    key(&b, CUI_KEY_HOME);
    r = paired(&a, &b, true);
    assert(!r.activation_count && r.selection_count == 1);
    /* Toggle invokes expansion only, never the row action. */
    toggle(&a);
    toggle(&b);
    r = paired(&a, &b, true);
    assert(r.expansion_count == 1 && !r.activation_count);
    click(&a, 1);
    click(&b, 1);
    r = paired(&a, &b, false);
    assert(r.result.activated == 1 && !r.activation_count);
    a.options.disabled = b.options.disabled = true;
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    assert(!paired(&a, &b, true).activation_count);
    a.options.disabled = b.options.disabled = false;
    paired(&a, &b, true);
    a.inert = b.inert = true;
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    assert(!paired(&a, &b, true).activation_count);
    a.inert = b.inert = false;
    a.passive = b.passive = true;
    key(&a, CUI_KEY_ENTER);
    key(&b, CUI_KEY_ENTER);
    assert(!paired(&a, &b, true).activation_count);
    cui_tree_activation copy = b.activations[0];
    done(&a);
    done(&b);
    assert(copy.key == 4 && copy.event.target == 10);
}
static void activation_accepted(void) {
    fixture f;
    init(&f, false, false);
    f.pre_submit = true;
    click(&f, 4);
    cui_tree_event_result r = frame(&f, true);
    assert(r.selection_count == 1 && r.activation_count == 1);
    assert(f.activations[0].event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
    assert(f.activations[0].event.activation.target == cui_tree_row_id(10, 4));
    assert(f.changes[0].event.activation.target == f.activations[0].event.activation.target);
    assert(f.changes[0].event.event_index == f.activations[0].event.event_index);
    done(&f);
}
static void accessibility(bool base) {
    fixture f;
    init(&f, false, base);
    f.options.height = 96;
    f.options.overscan = 2;
    frame(&f, true);
    cui_id row = cui_tree_row_id(10, 4), disabled = cui_tree_row_id(10, 3);
    assert(cui_accessibility_action_supported(f.ui, row, CUI_ACCESSIBILITY_ACTIVATE));
    assert(!cui_accessibility_action_supported(f.ui, disabled, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.ui, row, CUI_ACCESSIBILITY_FOCUS));
    cui_tree_event_result r = frame(&f, true);
    assert(!r.selection_count && !r.activation_count && !r.expansion_count);
    assert(f.selected == 1 && f.state.cursor == 4 && cui_focused(f.ui) == row);
    assert(f.state.scroll == 32);

    f.options.manual_selection = true;
    assert(cui_queue_accessibility_action(f.ui, row, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.ui, row, CUI_ACCESSIBILITY_ACTIVATE));
    r = frame(&f, true);
    assert(r.result.activated == 4 && r.selection_count == 1 && r.activation_count == 2);
    assert(f.order_count == 3 && !memcmp(f.order, "SAA", 3));
    assert(f.changes[0].event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert(f.activations[0].event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert(f.activations[0].event.event_index == 0 && f.activations[1].event.event_index == 1);
    assert(!(f.activations[0].event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));

    cui_id branch = cui_tree_toggle_id(10, 1);
    assert(cui_queue_accessibility_action(f.ui, branch, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f.ui, row, CUI_ACCESSIBILITY_ACTIVATE));
    r = frame(&f, true);
    assert(r.expansion_count == 1 && !r.activation_count && !r.selection_count && !f.expanded[0]);
    assert(f.expansions[0].event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert(!cui_accessibility_action_supported(f.ui, row, CUI_ACCESSIBILITY_ACTIVATE));

    assert(cui_tree_set_expanded(f.model, 1, true));
    frame(&f, true);
    assert(cui_queue_accessibility_action(f.ui, row, CUI_ACCESSIBILITY_ACTIVATE));
    f.inert = true;
    assert(!frame(&f, true).activation_count);
    f.inert = false;
    frame(&f, true);
    assert(cui_queue_accessibility_action(f.ui, row, CUI_ACCESSIBILITY_ACTIVATE));
    f.nodes[3].disabled = true; /* Allowed by the published snapshot, rejected now. */
    assert(!frame(&f, true).activation_count);
    done(&f);

    init(&f, false, false);
    /* Explicit submit-before-reduce still supplies a complete activation snapshot. */
    assert(cui_accessibility_action_supported(f.ui, cui_tree_toggle_id(10, 1),
                                              CUI_ACCESSIBILITY_ACTIVATE));
    f.pre_submit = true;
    assert(cui_queue_accessibility_action(f.ui, cui_tree_toggle_id(10, 1),
                                          CUI_ACCESSIBILITY_ACTIVATE));
    r = frame(&f, true);
    assert(r.expansion_count == 1 && !r.activation_count);
    assert(f.expansions[0].event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert(f.expansions[0].event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
    assert(f.expansions[0].event.activation.target == cui_tree_toggle_id(10, 1));
    done(&f);
}
static void stable_keys(void) {
    fixture a, b;
    init(&a, true, false);
    init(&b, false, false);
    cui_tree_node temp = a.nodes[1];
    a.nodes[1] = a.nodes[3];
    a.nodes[3] = temp;
    temp = b.nodes[1];
    b.nodes[1] = b.nodes[3];
    b.nodes[3] = temp;
    assert(cui_tree_rebuild(a.model, a.nodes, a.expanded, 5) == CUI_TREE_OK);
    assert(cui_tree_rebuild(b.model, b.nodes, b.expanded, 5) == CUI_TREE_OK);
    paired(&a, &b, true); /* idle model change emits nothing */
    key(&a, CUI_KEY_DOWN);
    key(&b, CUI_KEY_DOWN);
    cui_tree_event_result r = paired(&a, &b, true);
    assert(r.selection_count == 1 && b.changes[0].value == 4 && b.changes[0].node_index == 1);
    assert(cui_tree_set_expanded(a.model, 1, false) && cui_tree_set_expanded(b.model, 1, false));
    r = paired(&a, &b, true); /* hidden selection stays, cursor repairs without selection change */
    assert(!r.selection_count && !r.expansion_count && !r.activation_count && b.selected == 4);
    assert(b.state.cursor == 1);
    done(&a);
    done(&b);
}
static void accessibility_focus_and_invoke_order(void) {
    fixture f;
    init(&f, false, false);
    f.options.height = 96;
    f.options.overscan = 2;
    frame(&f, true);
    cui_id beta = cui_tree_row_id(10, 4), root = cui_tree_row_id(10, 1);
    key(&f, CUI_KEY_DOWN);
    assert(cui_queue_accessibility_action(f.ui, beta, CUI_ACCESSIBILITY_FOCUS));
    assert(cui_queue_accessibility_action(f.ui, root, CUI_ACCESSIBILITY_ACTIVATE));
    cui_tree_event_result r = frame(&f, true);
    assert(r.selection_count == 2 && r.activation_count == 1 && r.result.activated == 1);
    assert(f.order_count == 3 && !memcmp(f.order, "SSA", 3));
    assert(f.changes[0].value == 2 && f.changes[1].value == 1);
    assert(cui_focused(f.ui) == beta && f.state.scroll == 32);
    done(&f);
}
static void admission(void) {
    fixture f;
    init(&f, false, false);
    cui_tree_state before = f.state;
    cui_tree_event_result r =
        cui_tree_reduce_events(f.ui, 0, f.model, &f.state, &f.selected, f.options,
                               (cui_tree_handler){.on_selection_change = selected, .user = &f});
    assert(r.result.error == CUI_TREE_INVALID && !r.selection_count && f.selected == 1);
    assert(!memcmp(&before, &f.state, sizeof before));
    done(&f);
}

typedef struct {
    fixture input;
    cui_tree_row_info rows[5];
    size_t count;
} file_tree;

static cui_id file_icon_id(cui_context *ui, cui_id row_id) {
    return row_id ^ cui_id_from(ui, "test-file-icon");
}

static void file_row(cui_context *ui, const cui_theme *theme, const cui_tree_row_info *row,
                     void *user) {
    file_tree *files = user;
    fixture *f = &files->input;
    assert(files->count < 5 && row->node.key == f->nodes[row->node_index].key);
    assert(row->selected == (f->selected == row->node.key));
    cui_color color = row->disabled   ? theme->muted
                      : row->selected ? theme->on_primary
                                      : theme->text;
    assert(!memcmp(&row->text_color, &color, sizeof color));
    files->rows[files->count++] = *row;
    f->order[f->order_count++] = 'P';
    assert(cui_icon_named(ui, file_icon_id(ui, row->row_id), theme,
                          cui_string(row->branch ? "folder-open" : "file-text"),
                          (cui_icon_options){.size = CUI_ICON_SMALL,
                                             .custom_color = true,
                                             .color = row->text_color,
                                             .accessible_name = cui_string("file decoration")}) ==
           CUI_ICON_OK);
    cui_text(ui, row->node.label, theme->font_size, row->text_color);
    cui_text(ui, cui_string("Additional file information"), theme->font_size, row->text_color);
}

static cui_tree_event_result file_tree_frame(file_tree *files) {
    fixture *f = &files->input;
    files->count = 0;
    f->order_count = 0;
    assert(cui_begin_frame(f->ui, 160, 100, .016f));
    cui_theme theme = cui_theme_light();
    cui_tree_event_result out =
        cui_tree_present_events(f->ui, 10, &theme, f->model, &f->state, &f->selected, f->options,
                                (cui_tree_presentation){.content = file_row, .user = files},
                                (cui_tree_handler){.on_selection_change = selected,
                                                   .on_expansion_change = expanded,
                                                   .on_activate = activated,
                                                   .user = f});
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK && out.result.error == CUI_TREE_OK);
    return out;
}

static void decorated_rows(void) {
    file_tree files = {0};
    fixture *f = &files.input;
    init(f, false, false);
    cui_theme theme = cui_theme_light();
    cui_tree_presentation painter = {.content = file_row, .user = &files};
    cui_tree_result invalid =
        cui_tree_present(f->ui, 10, &theme, f->model, &f->state, &f->selected, f->options, painter);
    assert(invalid.error == CUI_TREE_INVALID && !files.count);
    cui_tree_event_result invalid_events =
        cui_tree_present_events(f->ui, 10, &theme, f->model, &f->state, &f->selected, f->options,
                                painter, (cui_tree_handler){0});
    assert(invalid_events.result.error == CUI_TREE_INVALID && !files.count);
    f->options.width = 120;
    f->options.height = 64;
    f->options.overscan = 1;
    file_tree_frame(&files);
    assert(files.count == 3 && files.rows[0].branch && files.rows[0].expanded &&
           files.rows[0].selected && files.rows[0].focused);
    assert(files.rows[1].node.key == 2 && !files.rows[1].branch && files.rows[2].disabled);
    cui_id row_id = cui_tree_row_id(10, 2), icon_id = file_icon_id(f->ui, row_id);
    size_t count;
    const cui_semantic *sem = cui_semantics(f->ui, &count);
    bool found_row = false;
    for (size_t i = 0; i < count; ++i) {
        assert(sem[i].role != CUI_ROLE_IMAGE && sem[i].id != icon_id);
        if (sem[i].id == row_id) {
            found_row = true;
            assert(sem[i].role == CUI_ROLE_TREEITEM && sem[i].name.length == 5 &&
                   !memcmp(sem[i].name.data, "Alpha", 5));
        }
    }
    assert(found_row &&
           !cui_accessibility_action_supported(f->ui, icon_id, CUI_ACCESSIBILITY_FOCUS));

    bool painted_in_lane = false;
    for (size_t i = 1; i < f->draw.count; ++i) {
        const cui_draw_command *paint = &f->draw.commands[i], *clip = paint - 1;
        if (paint->type == CUI_DRAW_IMAGE && paint->bounds.y > 32 &&
            clip->type == CUI_DRAW_CLIP_PUSH)
            painted_in_lane |= clip->bounds.x >= 44 && clip->bounds.x + clip->bounds.w <= 120;
    }
    cui_rect icon = cui_bounds(f->ui, icon_id);
    assert(painted_in_lane && icon.w > 0 && icon.x > 40);
    assert(cui_queue_event(f->ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                              .x = icon.x + icon.w / 2,
                                              .y = icon.y + icon.h / 2}));
    assert(cui_queue_event(f->ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                              .x = icon.x + icon.w / 2,
                                              .y = icon.y + icon.h / 2}));
    cui_tree_event_result out = file_tree_frame(&files);
    assert(out.selection_count == 1 && out.activation_count == 1 && out.result.activated == 2);
    assert(f->order_count == 5 && !memcmp(f->order, "SAPPP", 5));
    assert(files.rows[1].selected && files.rows[1].focused);

    assert(cui_queue_accessibility_action(f->ui, cui_tree_toggle_id(10, 1),
                                          CUI_ACCESSIBILITY_ACTIVATE));
    out = file_tree_frame(&files);
    assert(out.expansion_count == 1 && !out.activation_count && files.count == 2);
    assert(f->order_count == 3 && !memcmp(f->order, "EPP", 3));
    assert(files.rows[0].branch && !files.rows[0].expanded && files.rows[1].node.key == 5);
    done(f);
}

typedef struct {
    fixture input;
    cui_tree_context_request records[4];
    size_t count;
} tree_context_fixture;

static void context_requested(void *user, const cui_tree_context_request *request) {
    tree_context_fixture *f = user;
    assert(f->count < 4 && request->event.kind == CUI_COMPONENT_EVENT_REQUEST &&
           request->event.target == 10);
    assert(cui_event_consumed(f->input.ui, request->event.event_index));
    assert(!(request->event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
    f->records[f->count++] = *request;
    f->input.order[f->input.order_count++] = 'C';
}

static cui_tree_interaction_result context_frame(tree_context_fixture *test, bool observe) {
    fixture *f = &test->input;
    f->order_count = test->count = 0;
    assert(cui_begin_frame(f->ui, 500, 300, .016f));
    cui_begin_box(f->ui, 1000, (cui_box){.layout_only = f->passive, .inert = f->inert});
    if (f->consume)
        assert(cui_consume_event(f->ui, 0));
    cui_theme theme = cui_theme_light();
    cui_tree_interaction_result result = cui_tree_present_interactions(
        f->ui, 10, &theme, f->model, &f->state, &f->selected, f->options,
        (cui_tree_presentation){0},
        (cui_tree_interaction_handler){
            .events = {.on_selection_change = selected, .on_activate = activated, .user = f},
            .on_context_request = observe ? context_requested : NULL,
            .user = test});
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK && result.events.result.error == CUI_TREE_OK);
    return result;
}

static void tree_context_key(fixture *f, cui_key key, unsigned modifiers, bool repeat,
                             bool composing, bool prefer_text) {
    assert(cui_queue_event(f->ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                              .key = key,
                                              .modifiers = modifiers,
                                              .repeat = repeat,
                                              .ime_composing = composing,
                                              .prefer_character_input = prefer_text}));
}

static void tree_context_requests(void) {
    tree_context_fixture test = {0};
    fixture *f = &test.input;
    init(f, false, false);
    cui_id root = cui_tree_row_id(10, 1), alpha = cui_tree_row_id(10, 2);
    cui_rect beta = cui_bounds(f->ui, cui_tree_row_id(10, 4));
    cui_event press = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = beta.x + beta.w / 2,
                       .y = beta.y + beta.h / 2,
                       .pointer_type = CUI_POINTER_PEN,
                       .pointer_button = CUI_POINTER_SECONDARY,
                       .pointer_id = 22,
                       .pointer_device = 5,
                       .click_count = 1};
    cui_event release = press;
    release.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f->ui, press) && cui_queue_event(f->ui, release));
    key(f, CUI_KEY_DOWN);
    tree_context_key(f, CUI_KEY_F10, CUI_MOD_SHIFT, false, false, false);
    tree_context_key(f, CUI_KEY_CONTEXT_MENU, 0, false, false, false);
    tree_context_key(f, CUI_KEY_F10, 0, false, false, false);
    tree_context_key(f, CUI_KEY_F10, CUI_MOD_SHIFT | CUI_MOD_ALT, false, false, false);
    tree_context_key(f, CUI_KEY_CONTEXT_MENU, 0, true, false, false);
    tree_context_key(f, CUI_KEY_CONTEXT_MENU, 0, false, true, false);
    tree_context_key(f, CUI_KEY_CONTEXT_MENU, 0, false, false, true);
    cui_tree_interaction_result result = context_frame(&test, true);
    assert(result.context_count == 3 && test.count == 3 && !result.events.activation_count);
    assert(f->order_count == 4 && !memcmp(f->order, "CSCC", 4));
    assert(f->selected == 2 && f->state.cursor == 2 && cui_focused(f->ui) == alpha);
    assert(!result.events.result.expansion_changed && result.events.selection_count == 1);
    const cui_tree_context_request *pointer = &test.records[0], *key_request = &test.records[1];
    assert(pointer->node_key == 4 && pointer->node_index == 3 && pointer->has_anchor &&
           pointer->anchor.x == press.x && pointer->anchor.y == press.y &&
           pointer->pointer_type == CUI_POINTER_PEN && pointer->pointer_device == 5 &&
           pointer->pointer_id == 22 && pointer->click_count == 1);
    assert(pointer->event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER &&
           pointer->event.event_index == 0);
    assert(key_request->event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD &&
           key_request->event.event_index == 3 && key_request->node_key == 2 &&
           key_request->row_id == alpha && key_request->has_anchor && key_request->anchor.h == 32 &&
           key_request->key == CUI_KEY_F10 && key_request->modifiers == CUI_MOD_SHIFT);
    assert(result.last_context.event.event_index == 4 && result.last_context.node_key == 2 &&
           result.last_context.key == CUI_KEY_CONTEXT_MENU);
    assert(!cui_event_consumed(f->ui, 1));
    for (size_t i = 5; i < 10; ++i)
        assert(!cui_event_consumed(f->ui, i));

    /* Results still report an admitted request when there is no observer. */
    cui_focus(f->ui, root);
    tree_context_key(f, CUI_KEY_CONTEXT_MENU, 0, false, false, false);
    result = context_frame(&test, false);
    assert(result.context_count == 1 && !test.count && result.last_context.node_key == 1);
    assert(cui_event_consumed(f->ui, 0) && f->selected == 2 && cui_focused(f->ui) == root);
    assert(!result.events.result.activated && !result.events.result.selection_changed);

    cui_rect disabled = cui_bounds(f->ui, cui_tree_row_id(10, 3));
    cui_event disabled_press = press;
    disabled_press.x = disabled.x + disabled.w / 2;
    disabled_press.y = disabled.y + disabled.h / 2;
    assert(cui_queue_event(f->ui, disabled_press));
    assert(!context_frame(&test, true).context_count && !cui_event_consumed(f->ui, 0));

    tree_context_key(f, CUI_KEY_CONTEXT_MENU, 0, false, false, false);
    frame(f, true);
    assert(!cui_event_consumed(f->ui, 0)); /* The legacy call still owns no context input. */

    f->consume = true;
    assert(cui_queue_event(f->ui, press));
    assert(!context_frame(&test, true).context_count);
    f->consume = false;
    f->inert = true;
    assert(cui_queue_event(f->ui, press));
    assert(!context_frame(&test, true).context_count && !cui_event_consumed(f->ui, 0));
    f->inert = false;
    context_frame(&test, true);
    f->passive = true;
    assert(cui_queue_event(f->ui, press));
    assert(!context_frame(&test, true).context_count && !cui_event_consumed(f->ui, 0));
    f->passive = false;
    context_frame(&test, true);
    f->options.disabled = true;
    assert(cui_queue_event(f->ui, press));
    assert(!context_frame(&test, true).context_count && !cui_event_consumed(f->ui, 0));
    f->options.disabled = false;
    f->options.height = 64;
    f->options.overscan = 2;
    context_frame(&test, true);
    assert(cui_queue_event(f->ui, press));
    assert(!context_frame(&test, true).context_count && !cui_event_consumed(f->ui, 0));

    /* End can target a row before its first appearance in the virtual window. */
    f->options.height = 32;
    f->options.overscan = 0;
    context_frame(&test, true);
    cui_focus(f->ui, root);
    key(f, CUI_KEY_END);
    tree_context_key(f, CUI_KEY_F10, CUI_MOD_SHIFT, false, false, false);
    cui_tree_context_request copied_pointer = *pointer;
    result = context_frame(&test, true);
    assert(result.context_count == 1 && result.last_context.node_key == 5 &&
           !result.last_context.has_anchor && f->selected == 5);
    assert(f->order_count == 2 && !memcmp(f->order, "SC", 2));

    done(f);
    assert(copied_pointer.node_key == 4 && copied_pointer.pointer_id == 22);
}

static void tree_wheel(fixture *f, float dy) {
    assert(cui_queue_event(
        f->ui, (cui_event){
                   .type = CUI_EVENT_SCROLL, .x = 100, .y = 40, .dy = dy, .scroll_precise = true}));
}

static void tree_touch(fixture *f, cui_event_type type, uint64_t contact, float y) {
    assert(cui_queue_event(f->ui, (cui_event){.type = type,
                                              .x = 100,
                                              .y = y,
                                              .pointer_type = CUI_POINTER_TOUCH,
                                              .pointer_id = contact}));
}

static void scroll_parent_frame(fixture *f) {
    assert(cui_begin_frame(f->ui, 500, 300, .016f));
    cui_begin_box(f->ui, 1000, (cui_box){.width = 300, .height = 200, .clip = true});
    cui_interact(f->ui, 1000, CUI_ROLE_REGION, cui_string("Outer"), false, false, 0);
    cui_set_semantic_details(f->ui, 1000,
                             (cui_semantic_details){.scrollable = true, .scroll_max_y = 120});
    cui_theme theme = cui_theme_light();
    (void)cui_tree(f->ui, 10, &theme, f->model, &f->state, &f->selected, f->options);
    cui_end_box(f->ui);
    cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
}

static void tree_scroll_input(void) {
    fixture f;
    init(&f, false, false);
    f.options.height = 64;
    f.state.scroll = 16;
    frame(&f, true);
    f.consume = true;
    tree_wheel(&f, -10);
    frame(&f, true);
    assert(f.state.scroll == 16 && cui_event_target(f.ui, 0) == 10);
    f.consume = false;

    /* Each delta clamps before the next input, so reversing at the edge works. */
    tree_wheel(&f, -200);
    tree_wheel(&f, 4.5f);
    frame(&f, true);
    assert(f.state.scroll == 91.5f && cui_event_consumed(f.ui, 0) && cui_event_consumed(f.ui, 1));

    f.state.scroll = 16;
    scroll_parent_frame(&f);
    tree_wheel(&f, -200);
    tree_wheel(&f, -10);
    scroll_parent_frame(&f);
    assert(f.state.scroll == 96 && cui_event_consumed(f.ui, 0));
    assert(cui_event_target(f.ui, 1) == 1000 && !cui_event_consumed(f.ui, 1));

    f.state.scroll = 0;
    frame(&f, true);
    tree_touch(&f, CUI_EVENT_POINTER_DOWN, 1, 48);
    frame(&f, true);
    tree_touch(&f, CUI_EVENT_POINTER_MOVE, 1, 32);
    frame(&f, true);
    size_t event_count;
    const cui_event *events = cui_frame_events(f.ui, &event_count);
    bool handled_pan = false;
    for (size_t i = 0; i < event_count; ++i)
        if (events[i].type == CUI_EVENT_SCROLL && events[i].pointer_id == 1) {
            assert(events[i].scroll_precise && cui_event_target(f.ui, i) == 10);
            handled_pan = cui_event_consumed(f.ui, i);
        }
    assert(f.state.scroll == 16 && handled_pan);
    tree_touch(&f, CUI_EVENT_POINTER_UP, 1, 32);
    assert(!frame(&f, true).activation_count && f.selected == 1 && f.expanded[0]);
    assert(f.state.scroll == 16);
    tree_touch(&f, CUI_EVENT_POINTER_DOWN, 2, 32);
    tree_touch(&f, CUI_EVENT_POINTER_UP, 2, 32);
    assert(frame(&f, true).activation_count == 1 && f.selected == 2);

    f.options.height = 200;
    frame(&f, true);
    size_t count;
    const cui_semantic *semantics = cui_semantics(f.ui, &count);
    bool found = false;
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == 10) {
            found = true;
            assert(!semantics[i].details.scrollable && !semantics[i].details.scroll_max_y);
        }
    assert(found && f.state.scroll == 0);
    done(&f);
}

typedef struct {
    fixture input;
    cui_id keys[2];
    cui_tree_selection selection;
    cui_tree_membership_change last_change;
    cui_tree_activation last_activation;
} multi_fixture;

static void multi_membership(void *user, const cui_tree_membership_change *change) {
    multi_fixture *test = user;
    fixture *f = &test->input;
    assert(change->event.target == 10 && change->event.kind == CUI_COMPONENT_EVENT_CHANGE);
    assert(change->previous != change->selected &&
           cui_tree_selection_contains(&test->selection, change->key) == change->selected);
    assert(change->node_index < 5 && f->nodes[change->node_index].key == change->key);
    assert(f->order_count < sizeof f->order);
    f->order[f->order_count++] = 'M';
    test->last_change = *change;
}

static void multi_activated(void *user, const cui_tree_activation *activation) {
    multi_fixture *test = user;
    fixture *f = &test->input;
    assert(activation->event.target == 10 &&
           activation->event.kind == CUI_COMPONENT_EVENT_ACTIVATE);
    assert(f->state.cursor == activation->key);
    assert(f->order_count < sizeof f->order);
    f->order[f->order_count++] = 'A';
    test->last_activation = *activation;
}

static cui_tree_multi_result multi_frame(multi_fixture *test, const char *order) {
    fixture *f = &test->input;
    f->order_count = 0;
    assert(cui_begin_frame(f->ui, 500, 300, .016f));
    cui_begin_box(f->ui, 1000, (cui_box){.inert = f->inert, .layout_only = f->passive});
    cui_tree_multi_handler handler = {
        .on_membership_change = multi_membership, .on_activate = multi_activated, .user = test};
    cui_tree_multi_result result;
    if (f->base) {
        result = cui_tree_reduce_multi(f->ui, 10, f->model, &f->state, &test->selection, f->options,
                                       handler);
        cui_tree_submit_multi(f->ui, 10, f->model, &f->state, &test->selection, f->options);
        size_t n;
        const cui_semantic *sem = cui_semantics(f->ui, &n);
        for (size_t i = 0; i < n; ++i) {
            cui_begin_box(f->ui, sem[i].id, (cui_box){.width = 200, .height = 24});
            cui_end_box(f->ui);
        }
    } else {
        cui_theme theme = cui_theme_light();
        result = cui_tree_present_multi(f->ui, 10, &theme, f->model, &f->state, &test->selection,
                                        f->options, (cui_tree_presentation){0}, handler);
    }
    assert(f->order_count == strlen(order) && !memcmp(order, f->order, f->order_count));
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(f->order_count == strlen(order));
    assert(cui_last_error(f->ui) == CUI_OK &&
           result.interactions.events.result.error == CUI_TREE_OK);
    assert(!result.interactions.events.result.selection_changed &&
           !result.interactions.events.selection_count);
    return result;
}

static void multi_semantics(multi_fixture *test, size_t expected) {
    size_t n, selected = 0, root = 0;
    const cui_semantic *sem = cui_semantics(test->input.ui, &n);
    for (size_t i = 0; i < n; ++i) {
        assert(sem[i].role != CUI_ROLE_CHECKBOX);
        if (sem[i].id == 10) {
            assert(sem[i].role == CUI_ROLE_TREE && sem[i].details.multiselectable);
            ++root;
        } else if (sem[i].role == CUI_ROLE_TREEITEM && sem[i].details.selected) {
            ++selected;
        }
    }
    assert(root == 1 && selected == expected);
}

static void multi_selection(bool base) {
    multi_fixture test = {0};
    fixture *f = &test.input;
    init(f, false, base);
    assert(!cui_tree_selection_init(&test.selection, NULL, 2));
    assert(cui_tree_selection_init(&test.selection, NULL, 0));
    assert(cui_tree_selection_set(&test.selection, 5, true) == CUI_TREE_CAPACITY);
    assert(cui_tree_selection_init(&test.selection, test.keys, 2));
    assert(cui_tree_selection_set(&test.selection, 0, true) == CUI_TREE_INVALID);
    assert(cui_tree_selection_set(&test.selection, 99, true) == CUI_TREE_OK);
    assert(cui_tree_selection_set(&test.selection, 99, true) == CUI_TREE_OK);
    multi_frame(&test, "");

    click(f, 2);
    cui_tree_multi_result result = multi_frame(&test, "MA");
    assert(result.membership_changes == 1 && !result.selection_capacity_reached);
    assert(test.last_change.key == 2 && test.last_change.selected);
    assert(test.last_change.event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    assert(test.last_change.event.event_index == test.last_activation.event.event_index);
    cui_tree_membership_change copied = test.last_change;
    assert(test.selection.count == 2 && test.keys[0] == 2 && test.keys[1] == 99);
    multi_semantics(&test, 1);

    cui_id beta = cui_tree_row_id(10, 4);
    key(f, CUI_KEY_DOWN);
    assert(!multi_frame(&test, "").membership_changes);
    assert(cui_focused(f->ui) == beta && test.selection.count == 2);
    key(f, CUI_KEY_ENTER);
    result = multi_frame(&test, "A");
    assert(!result.membership_changes && result.selection_capacity_reached);
    assert(test.last_activation.key == 4 &&
           test.last_activation.event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    assert(cui_tree_selection_set(&test.selection, 99, false) == CUI_TREE_OK);

    key(f, CUI_KEY_ENTER);
    result = multi_frame(&test, "MA");
    assert(result.membership_changes == 1 && test.selection.count == 2);
    assert(test.last_change.key == 4 &&
           test.last_change.event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    multi_semantics(&test, 2);

    assert(cui_queue_accessibility_action(f->ui, beta, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(f->ui, beta, CUI_ACCESSIBILITY_ACTIVATE));
    result = multi_frame(&test, "MAMA");
    assert(result.membership_changes == 2 && result.interactions.events.activation_count == 2);
    assert(test.last_change.event.event_index == 1 &&
           test.last_change.event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert(copied.key == 2 && copied.selected && !copied.previous);
    multi_semantics(&test, 2);

    assert(cui_queue_accessibility_action(f->ui, beta, CUI_ACCESSIBILITY_FOCUS));
    tree_context_key(f, CUI_KEY_CONTEXT_MENU, 0, false, false, false);
    result = multi_frame(&test, "");
    assert(result.interactions.context_count == 1 && !result.membership_changes);

    assert(cui_queue_accessibility_action(f->ui, cui_tree_toggle_id(10, 1),
                                          CUI_ACCESSIBILITY_ACTIVATE));
    result = multi_frame(&test, "");
    assert(result.interactions.events.result.expansion_changed && test.selection.count == 2);
    multi_semantics(&test, 0);
    assert(cui_tree_set_expanded(f->model, 1, true));
    multi_frame(&test, "");
    multi_semantics(&test, 2);

    assert(cui_queue_accessibility_action(f->ui, beta, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_tree_set_filter(f->model, cui_string("Alpha")) == CUI_TREE_OK);
    assert(!multi_frame(&test, "").membership_changes && test.selection.count == 2);
    multi_semantics(&test, 1);
    assert(cui_tree_set_filter(f->model, (cui_str){0}) == CUI_TREE_OK);
    assert(cui_tree_rebuild(f->model, f->nodes, f->expanded, 2) == CUI_TREE_OK);
    multi_frame(&test, "");
    multi_semantics(&test, 1);
    assert(cui_tree_rebuild(f->model, f->nodes, f->expanded, 5) == CUI_TREE_OK);
    multi_frame(&test, "");
    multi_semantics(&test, 2);

    click(f, 4);
    f->passive = true;
    assert(!multi_frame(&test, "").membership_changes);
    f->passive = false;
    multi_frame(&test, "");
    click(f, 4);
    f->inert = true;
    assert(!multi_frame(&test, "").membership_changes);
    f->inert = false;
    multi_frame(&test, "");
    click(f, 4);
    f->options.disabled = true;
    assert(!multi_frame(&test, "").membership_changes);
    f->options.disabled = false;
    multi_frame(&test, "");
    click(f, 3);
    assert(!multi_frame(&test, "").membership_changes);
    multi_semantics(&test, 2);

    if (!base) {
        cui_rect bounds = cui_bounds(f->ui, beta);
        float y = bounds.y + bounds.h / 2;
        tree_touch(f, CUI_EVENT_POINTER_DOWN, 2, y);
        tree_touch(f, CUI_EVENT_POINTER_UP, 2, y);
        result = multi_frame(&test, "MA");
        assert(result.membership_changes == 1 && test.selection.count == 1 &&
               !cui_tree_selection_contains(&test.selection, 4));
        assert(test.last_change.event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
        multi_semantics(&test, 1);
    }
    done(f);
}

typedef struct {
    fixture tree;
    cui_tree_drop_state drag;
    cui_tree_drop_request requests[4];
    size_t count;
    bool touch, omit, consume_release, modal, discard_scope_input;
} drop_fixture;

static void dropped(void *user, const cui_tree_drop_request *request) {
    drop_fixture *test = user;
    fixture *f = &test->tree;
    size_t index = request->event.event_index;
    assert(test->count < 4 && f->order_count < sizeof f->order);
    assert(request->event.kind == CUI_COMPONENT_EVENT_REQUEST);
    assert(request->event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    assert(request->event.target == 10);
    assert(request->event.frame_sequence == cui_frame_sequence(f->ui));
    assert(
        (request->event.flags & (CUI_COMPONENT_EVENT_HAS_FRAME | CUI_COMPONENT_EVENT_HAS_INDEX)) ==
        (CUI_COMPONENT_EVENT_HAS_FRAME | CUI_COMPONENT_EVENT_HAS_INDEX));
    assert(!(request->event.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
    assert(cui_event_consumed(f->ui, index));
    assert(!cui_event_activation(f->ui, index));
    test->requests[test->count++] = *request;
    f->order[f->order_count++] = 'D';
}

static cui_tree_drop_result drop_frame(drop_fixture *test, bool observe) {
    fixture *f = &test->tree;
    f->order_count = test->count = 0;
    assert(cui_begin_frame(f->ui, 500, 300, .016f));
    cui_begin_box(f->ui, 1000, (cui_box){.layout_only = f->passive, .inert = f->inert});
    if (test->modal)
        assert(cui_begin_focus_scope(f->ui, 1000, true));
    if (test->discard_scope_input)
        assert(cui_discard_previous_scope_input(f->ui, 1000));
    if (test->consume_release)
        assert(cui_consume_event(f->ui, 0));
    cui_tree_drop_options drop = {.state = &test->drag,
                                  .touch = test->touch,
                                  .on_request = observe ? dropped : NULL,
                                  .user = test};
    cui_tree_interaction_handler handler = {
        .events = {.on_selection_change = selected, .on_activate = activated, .user = f}};
    cui_tree_drop_result result = {0};
    cui_theme theme = cui_theme_light();
    if (!test->omit) {
        if (f->base) {
            result = cui_tree_reduce_with_drop(f->ui, 10, f->model, &f->state, &f->selected,
                                               f->options, handler, drop);
            cui_begin_box(f->ui, 10, (cui_box){.width = 240, .height = 200, .clip = true});
            cui_tree_submit(f->ui, 10, f->model, &f->state, f->selected, f->options);
            cui_tree_submit_drop_targets(f->ui, 10, f->model, &f->state, f->options, drop);
            for (size_t p = 0; p < cui_tree_visible_count(f->model); ++p) {
                size_t index;
                cui_tree_node node;
                assert(cui_tree_visible_node(f->model, p, &index));
                assert(cui_tree_get_node(f->model, index, &node));
                cui_begin_box(f->ui, cui_tree_row_id(10, node.key),
                              (cui_box){.width = 240, .height = 32});
                cui_end_box(f->ui);
            }
            cui_end_box(f->ui);
        } else {
            result =
                cui_tree_present_with_drop(f->ui, 10, &theme, f->model, &f->state, &f->selected,
                                           f->options, (cui_tree_presentation){0}, handler, drop);
        }
    }
    if (test->modal)
        cui_end_focus_scope(f->ui);
    cui_end_box(f->ui);
    f->draw = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK &&
           result.interactions.events.result.error == CUI_TREE_OK);
    return result;
}

static void drop_input(drop_fixture *test, cui_event_type type, cui_id row_key, float fraction,
                       float offset_x, cui_pointer_type pointer, uint64_t contact) {
    fixture *f = &test->tree;
    cui_rect row = cui_bounds(f->ui, cui_tree_row_id(10, row_key));
    assert(row.w > 0 && row.h > 0);
    assert(cui_queue_event(
        f->ui, (cui_event){.type = type,
                           .x = row.x + 100 + offset_x,
                           .y = row.y + row.h * fraction,
                           .pointer_type = pointer,
                           .pointer_id = contact,
                           .pointer_device = 17,
                           .modifiers = type == CUI_EVENT_POINTER_UP ? CUI_MOD_SHIFT : 0,
                           .click_count = type == CUI_EVENT_POINTER_UP ? 2 : 0}));
}

static void drop_motion(drop_fixture *test, cui_id source, cui_id target, float fraction) {
    drop_input(test, CUI_EVENT_POINTER_DOWN, source, .5f, 0, CUI_POINTER_MOUSE, 0);
    drop_input(test, CUI_EVENT_POINTER_MOVE, target, fraction, 12, CUI_POINTER_MOUSE, 0);
    drop_input(test, CUI_EVENT_POINTER_UP, target, fraction, 12, CUI_POINTER_MOUSE, 0);
}

static void tree_drop_requests(bool base) {
    drop_fixture test = {0};
    fixture *f = &test.tree;
    init(f, false, false);
    f->base = base;
    drop_frame(&test, true);
    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .5f, 0, CUI_POINTER_MOUSE, 0);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 5, .25f, 0, CUI_POINTER_MOUSE, 0);
    assert(!drop_frame(&test, true).drop_count);
    assert(f->selected == 1 && test.drag.preview.source == 2 && test.drag.preview.anchor == 5);
    assert(test.drag.preview.placement == CUI_TREE_DROP_BEFORE);
    assert(cui_pointer_cursor(f->ui) == CUI_CURSOR_GRABBING);
    if (!base) {
        bool edge = false;
        cui_rect anchor = cui_bounds(f->ui, cui_tree_row_id(10, 5));
        for (size_t n = 0; n < f->draw.count; ++n) {
            const cui_draw_command *cmd = &f->draw.commands[n];
            if (cmd->type == CUI_DRAW_BORDER && cmd->custom_border_edges &&
                cmd->bounds.y == anchor.y && cmd->border_edges.top == 2 &&
                cmd->border_edges.bottom == 0)
                edge = true;
        }
        assert(edge);
    }

    /* Resolve the release independently of the last move. Process the tap and
     * second gesture in the same frame, preserving all three interactions. */
    drop_input(&test, CUI_EVENT_POINTER_UP, 5, .75f, 0, CUI_POINTER_MOUSE, 0);
    click(f, 4);
    drop_motion(&test, 5, 1, .5f);
    cui_tree_drop_result result = drop_frame(&test, true);
    assert(result.drop_count == 2 && test.count == 2);
    assert(result.interactions.events.result.activated == 4 && f->selected == 4);
    assert(f->order_count == 4 && !memcmp(f->order, "DSAD", 4));
    const cui_tree_drop_request *first = &test.requests[0];
    assert(first->target.source == 2 && first->target.anchor == 5 &&
           first->target.placement == CUI_TREE_DROP_AFTER);
    assert(first->event.event_index == 0 && first->press.device == 17 &&
           first->release.device == 17 && first->release.modifiers == CUI_MOD_SHIFT &&
           first->release.click_count == 2 && first->press.type == CUI_POINTER_MOUSE);
    assert(result.last_drop.target.source == 5 && result.last_drop.target.anchor == 1 &&
           result.last_drop.target.placement == CUI_TREE_DROP_INTO);
    assert(result.last_drop.event.event_index == 5 && !test.drag.preview.anchor);
    size_t parent;
    assert(cui_tree_parent(f->model, 1, &parent) && parent == 0);
    assert(!cui_tree_parent(f->model, 4, &parent));

    /* Use only the result for the next drag. No request changes ownership. */
    drop_motion(&test, 5, 2, .25f);
    result = drop_frame(&test, false);
    assert(result.drop_count == 1 && !test.count);
    assert(result.last_drop.target.placement == CUI_TREE_DROP_BEFORE && f->selected == 4);

    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .5f, 0, CUI_POINTER_PEN, 42);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 5, .5f, 0, CUI_POINTER_PEN, 42);
    drop_input(&test, CUI_EVENT_POINTER_UP, 5, .5f, 0, CUI_POINTER_PEN, 42);
    result = drop_frame(&test, true);
    assert(result.drop_count == 1 && result.last_drop.press.contact == 42 &&
           result.last_drop.release.type == CUI_POINTER_PEN);

    /* Disabled target, descendant, self and out-of-bounds release. The latter
     * three cannot turn into selection even with a capturing source row. */
    drop_motion(&test, 2, 3, .50f);
    drop_motion(&test, 1, 2, .50f);
    drop_motion(&test, 2, 2, .50f);
    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .50f, 0, CUI_POINTER_MOUSE, 0);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 4, .50f, 0, CUI_POINTER_MOUSE, 0);
    drop_input(&test, CUI_EVENT_POINTER_UP, 4, .50f, 400, CUI_POINTER_MOUSE, 0);
    result = drop_frame(&test, true);
    assert(!result.drop_count && !result.interactions.events.result.activated);
    assert(!f->order_count && f->selected == 4 && !test.drag.preview.anchor);

    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .5f, 0, CUI_POINTER_MOUSE, 0);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 5, .5f, 0, CUI_POINTER_MOUSE, 0);
    key(f, CUI_KEY_ESCAPE);
    drop_input(&test, CUI_EVENT_POINTER_UP, 2, .5f, 0, CUI_POINTER_MOUSE, 0);
    assert(!drop_frame(&test, true).drop_count && !f->order_count);

    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .5f, 0, CUI_POINTER_MOUSE, 0);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 5, .5f, 0, CUI_POINTER_MOUSE, 0);
    drop_frame(&test, true);
    drop_input(&test, CUI_EVENT_POINTER_UP, 2, .5f, 0, CUI_POINTER_MOUSE, 0);
    test.consume_release = true;
    assert(!drop_frame(&test, true).drop_count && !f->order_count && !test.drag.source);
    test.consume_release = false;

    drop_motion(&test, 2, 5, .25f);
    f->options.disabled = true;
    assert(!drop_frame(&test, true).drop_count && !f->order_count);
    f->options.disabled = false;
    drop_frame(&test, true);
    drop_motion(&test, 2, 5, .25f);
    f->inert = true;
    assert(!drop_frame(&test, true).drop_count && !f->order_count);
    f->inert = false;
    drop_frame(&test, true);
    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .5f, 0, CUI_POINTER_MOUSE, 0);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 5, .5f, 0, CUI_POINTER_MOUSE, 0);
    drop_frame(&test, true);
    test.omit = true;
    drop_frame(&test, true);
    test.omit = false;
    assert(!drop_frame(&test, true).drop_count && !test.drag.source);
    assert(
        cui_queue_accessibility_action(f->ui, cui_tree_row_id(10, 5), CUI_ACCESSIBILITY_ACTIVATE));
    result = drop_frame(&test, true);
    assert(!result.drop_count && result.interactions.events.result.activated == 5 &&
           f->selected == 5);
    assert(f->order_count == 2 && !memcmp(f->order, "SA", 2));
    done(f);
}

static void multi_drop_requested(void *user, const cui_tree_drop_request *request) {
    multi_fixture *test = user;
    fixture *f = &test->input;
    assert(cui_tree_selection_contains(&test->selection, request->target.source));
    assert(request->target.source == 4 && request->target.anchor == 5);
    assert(request->target.placement == CUI_TREE_DROP_AFTER);
    assert(f->order_count == 2 && !memcmp(f->order, "MA", 2));
    f->order[f->order_count++] = 'D';
}

static void tree_multi_drop(bool base) {
    multi_fixture test = {0};
    fixture *f = &test.input;
    init(f, false, false);
    f->base = base;
    assert(cui_tree_selection_init(&test.selection, test.keys, 2));
    cui_tree_drop_state drag = {0};
    cui_tree_drop_options drop = {
        .state = &drag, .on_request = multi_drop_requested, .user = &test};
    cui_tree_multi_handler handler = {
        .on_membership_change = multi_membership, .on_activate = multi_activated, .user = &test};
    cui_theme theme = cui_theme_light();

    click(f, 4);
    cui_rect source = cui_bounds(f->ui, cui_tree_row_id(10, 4));
    cui_rect anchor = cui_bounds(f->ui, cui_tree_row_id(10, 5));
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = 100, .y = source.y + 10}));
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 100, .y = anchor.y + 24}));
    assert(cui_queue_event(
        f->ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = 100, .y = anchor.y + 24}));
    click(f, 2);

    f->order_count = 0;
    assert(cui_begin_frame(f->ui, 500, 300, .016f));
    cui_tree_multi_drop_result result;
    if (base) {
        result = cui_tree_reduce_multi_with_drop(f->ui, 10, f->model, &f->state, &test.selection,
                                                 f->options, handler, drop);
        cui_tree_submit_multi(f->ui, 10, f->model, &f->state, &test.selection, f->options);
        cui_tree_submit_drop_targets(f->ui, 10, f->model, &f->state, f->options, drop);
    } else {
        result = cui_tree_present_multi_with_drop(f->ui, 10, &theme, f->model, &f->state,
                                                  &test.selection, f->options,
                                                  (cui_tree_presentation){0}, handler, drop);
    }
    assert(result.multi.interactions.events.result.error == CUI_TREE_OK);
    assert(result.multi.membership_changes == 2 &&
           result.multi.interactions.events.activation_count == 2);
    assert(result.drop_count == 1 && result.last_drop.event.event_index == 4);
    assert(result.last_drop.target.source == 4 && result.last_drop.target.anchor == 5);
    assert(cui_tree_selection_contains(&test.selection, 4));
    assert(cui_tree_selection_contains(&test.selection, 2));
    assert(f->order_count == 5 && !memcmp(f->order, "MADMA", 5));
    cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
    done(f);
}

static void tree_touch_drop(void) {
    drop_fixture test = {.touch = true};
    fixture *f = &test.tree;
    init(f, false, false);
    f->options.height = 130;
    f->options.overscan = 2;
    drop_frame(&test, true);

    drop_input(&test, CUI_EVENT_POINTER_DOWN, 4, .2f, 0, CUI_POINTER_TOUCH, 1);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 2, .5f, 0, CUI_POINTER_TOUCH, 1);
    drop_input(&test, CUI_EVENT_POINTER_UP, 2, .5f, 0, CUI_POINTER_TOUCH, 1);
    cui_tree_drop_result result = drop_frame(&test, true);
    assert(result.drop_count == 1 && test.count == 1 && f->state.scroll == 0);
    assert(result.last_drop.target.source == 4 && result.last_drop.target.anchor == 2 &&
           result.last_drop.release.type == CUI_POINTER_TOUCH &&
           result.last_drop.release.contact == 1);

    /* A second touch hands off the contact and cancels the local drag. */
    drop_input(&test, CUI_EVENT_POINTER_DOWN, 4, .2f, 0, CUI_POINTER_TOUCH, 2);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 2, .5f, 0, CUI_POINTER_TOUCH, 2);
    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .5f, 0, CUI_POINTER_TOUCH, 3);
    drop_input(&test, CUI_EVENT_POINTER_UP, 2, .5f, 0, CUI_POINTER_TOUCH, 2);
    drop_input(&test, CUI_EVENT_POINTER_UP, 2, .5f, 0, CUI_POINTER_TOUCH, 3);
    assert(!drop_frame(&test, true).drop_count && !test.drag.source);

    /* Overscan publishes this row, but most of it is clipped. */
    drop_motion(&test, 2, 5, .75f);
    assert(!drop_frame(&test, true).drop_count);

    test.touch = false;
    drop_frame(&test, true);
    drop_input(&test, CUI_EVENT_POINTER_DOWN, 4, .2f, 0, CUI_POINTER_TOUCH, 4);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 2, .5f, 0, CUI_POINTER_TOUCH, 4);
    drop_input(&test, CUI_EVENT_POINTER_UP, 2, .5f, 0, CUI_POINTER_TOUCH, 4);
    assert(!drop_frame(&test, true).drop_count && f->state.scroll > 0);
    done(f);
}

static void drop_edge(drop_fixture *test, bool bottom, cui_pointer_type pointer, uint64_t contact) {
    fixture *f = &test->tree;
    cui_rect viewport = cui_bounds(f->ui, 10);
    assert(cui_queue_event(f->ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                              .x = viewport.x + 100,
                                              .y = viewport.y + (bottom ? viewport.h - 2 : 2),
                                              .pointer_type = pointer,
                                              .pointer_id = contact,
                                              .pointer_device = 17}));
}

static void tree_drop_edge_scroll(cui_pointer_type pointer) {
    drop_fixture test = {.touch = pointer == CUI_POINTER_TOUCH};
    fixture *f = &test.tree;
    uint64_t contact = test.touch ? 42 : 0;
    init(f, false, false);
    f->options.height = 72;
    drop_frame(&test, true);

    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .5f, 0, pointer, contact);
    drop_edge(&test, true, pointer, contact);
    assert(!drop_frame(&test, true).drop_count && test.drag.dragging && f->state.scroll > 0);
    assert(cui_get_redraw_schedule(f->ui).immediate);

    for (unsigned i = 0; i < 24; ++i)
        assert(!drop_frame(&test, true).drop_count);
    assert(f->state.scroll == 88);
    assert(!cui_get_redraw_schedule(f->ui).immediate);
    assert(test.drag.preview.anchor == 5 && test.drag.preview.placement == CUI_TREE_DROP_AFTER);
    assert(cui_pointer_cursor(f->ui) == CUI_CURSOR_GRABBING);
    size_t count;
    const cui_semantic *sem = cui_semantics(f->ui, &count);
    for (size_t i = 0; i < count; ++i)
        assert(sem[i].id != cui_tree_row_id(10, 2));

    /* The original row is no longer submitted. Its release still proposes
     * exactly one move, at the actual release position. */
    drop_input(&test, CUI_EVENT_POINTER_UP, 5, .75f, 0, pointer, contact);
    cui_tree_drop_result result = drop_frame(&test, true);
    assert(result.drop_count == 1 && test.count == 1 && f->selected == 1);
    assert(result.last_drop.target.source == 2 && result.last_drop.target.anchor == 5 &&
           result.last_drop.target.placement == CUI_TREE_DROP_AFTER);
    assert(result.last_drop.press.contact == contact &&
           result.last_drop.release.contact == contact && result.last_drop.release.type == pointer);
    assert(!test.drag.source && !result.interactions.events.result.activated);

    /* The same clock drives upward scrolling. Escape stops it, then the
     * physical release is drained without a request or an activation. */
    drop_input(&test, CUI_EVENT_POINTER_DOWN, 5, .75f, 0, pointer, contact);
    drop_edge(&test, false, pointer, contact);
    assert(!drop_frame(&test, true).drop_count && f->state.scroll < 88);
    for (unsigned i = 0; i < 12; ++i)
        assert(!drop_frame(&test, true).drop_count);
    assert(f->state.scroll < 32);
    key(f, CUI_KEY_ESCAPE);
    float stopped = f->state.scroll;
    assert(!drop_frame(&test, true).drop_count && test.drag.cancelled);
    assert(!drop_frame(&test, true).drop_count && f->state.scroll == stopped);
    drop_input(&test, CUI_EVENT_POINTER_UP, 2, .5f, 0, pointer, contact);
    result = drop_frame(&test, true);
    assert(!result.drop_count && !result.interactions.events.result.activated && !test.drag.source);
    done(f);
}

static void tree_scroll_reveal_preserves_drag(void) {
    drop_fixture test = {0};
    fixture *f = &test.tree;
    init(f, false, false);
    f->options.height = 96;
    f->options.overscan = 2;
    drop_frame(&test, true);
    const cui_id target = cui_tree_row_id(10, 5);
    const cui_accessibility_action action = CUI_ACCESSIBILITY_SCROLL_INTO_VIEW;
    assert(cui_queue_accessibility_action(f->ui, target, action));
    drop_frame(&test, true);
    assert(cui_event_consumed(f->ui, 0) && cui_event_target(f->ui, 0) == target);

    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .5f, 0, CUI_POINTER_MOUSE, 0);
    drop_input(&test, CUI_EVENT_POINTER_MOVE, 2, .5f, 32, CUI_POINTER_MOUSE, 0);
    assert(!drop_frame(&test, true).drop_count && test.drag.dragging && f->state.scroll == 0);
    assert(!cui_accessibility_action_supported(f->ui, target, action));
    key(f, CUI_KEY_ESCAPE);
    drop_input(&test, CUI_EVENT_POINTER_UP, 2, .5f, 32, CUI_POINTER_MOUSE, 0);
    assert(!drop_frame(&test, true).drop_count && !test.drag.source && f->state.scroll == 0);

    assert(cui_queue_accessibility_action(f->ui, target, action));
    drop_frame(&test, true);
    assert(!drop_frame(&test, true).drop_count && f->state.scroll == 64 && f->selected == 1);
    assert(!f->order_count);
    done(f);
}

static void tree_drop_discard_scoped_release(void) {
    drop_fixture test = {.modal = true};
    fixture *f = &test.tree;
    init(f, false, false);
    f->options.height = 72;
    drop_frame(&test, true);
    drop_input(&test, CUI_EVENT_POINTER_DOWN, 2, .5f, 0, CUI_POINTER_MOUSE, 0);
    drop_edge(&test, true, CUI_POINTER_MOUSE, 0);
    for (unsigned i = 0; i < 24; ++i)
        assert(!drop_frame(&test, true).drop_count);
    assert(test.drag.dragging && f->state.scroll == 88);
    drop_input(&test, CUI_EVENT_POINTER_UP, 5, .75f, 0, CUI_POINTER_MOUSE, 0);
    test.discard_scope_input = true;
    assert(!drop_frame(&test, true).drop_count && !test.drag.source);
    done(f);
}

int main(void) {
    localized_typeahead(false);
    localized_typeahead(true);
    selection(false);
    selection(true);
    accepted_evidence();
    admission();
    expansion(false);
    expansion(true);
    expansion_accepted();
    activation(false);
    activation(true);
    activation_accepted();
    accessibility(false);
    accessibility(true);
    accessibility_focus_and_invoke_order();
    stable_keys();
    decorated_rows();
    tree_context_requests();
    tree_scroll_input();
    multi_selection(false);
    multi_selection(true);
    tree_drop_requests(false);
    tree_drop_requests(true);
    tree_touch_drop();
    tree_drop_edge_scroll(CUI_POINTER_MOUSE);
    tree_drop_edge_scroll(CUI_POINTER_TOUCH);
    tree_scroll_reveal_preserves_drag();
    tree_drop_discard_scoped_release();
    tree_multi_drop(false);
    tree_multi_drop(true);
    return 0;
}
