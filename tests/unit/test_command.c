/* SPDX-License-Identifier: MIT */
#include "cui/cui_command.h"
#ifndef CUI_COMMAND_BASE_ONLY
#include "cui/cui_command_events.h"
#include "cui/cui_components.h"
#include "cui/cui_dialog_composition.h"
#include "cui/cui_draw_v2.h"
#include "cui/cui_responsive.h"
#include "cui/cui_responsive_panes.h"
#include "cui/cui_surface.h"
#endif
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned order[32], order_count;
static cui_command_index selected_index;
static void selection(cui_command_index i, void *u) {
    assert(u == order);
    selected_index = i;
    order[order_count++] = 1;
}
static void query(cui_str q, void *u) {
    assert(u == order);
    (void)q;
    order[order_count++] = 2;
}
static void action(void *u) {
    assert(u == order);
    order[order_count++] = 3;
}
static void confirm(cui_command_index i, void *u) {
    assert(u == order);
    selected_index = i;
    order[order_count++] = 4;
}
#ifndef CUI_COMMAND_BASE_ONLY
static cui_edit *editor(char *buffer, size_t capacity) {
    return cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = capacity});
}
#endif
static cui_str command_string(const char *text) {
    return (cui_str){text, strlen(text)};
}
#define cui_string command_string
typedef struct {
    cui_str raw, trimmed;
    unsigned match_count, query_count;
} filter_observation;
static bool match_original(const cui_command_item *item, cui_str text, void *user) {
    filter_observation *capture = user;
    assert(text.data == capture->trimmed.data && text.length == capture->trimmed.length);
    ++capture->match_count;
    return item->keyword_count != 0;
}
static void query_original(cui_str text, void *user) {
    filter_observation *capture = user;
    assert(text.data == capture->raw.data && text.length == capture->raw.length);
    ++capture->query_count;
}
static void test_unicode_filter(void) {
    const struct {
        const char *label, *query;
        bool matches;
    } cases[] = {
        {u8"\u00c9diter le profil", u8"\u00a0\u00c9DITER\u3000", true},
        {u8"\u0421\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c", u8"\u0425\u0420\u0410\u041d",
         true},
        {u8"\U00010400\U00010401", u8"\U00010429", true},
        {u8"temperature \u212a", "k", true},
        {u8"\u0130stanbul", u8"i\u0307s", true},
        {u8"\u0130stanbul", u8"\u0307s", true},
        {u8"\u0130stanbul", "is", false},
        {u8"\u039f\u03a3", u8"\u03bf\u03c2", true},
        {u8"\u039f\u03a3", u8"\u03bf\u03c3", false},
        {u8"\u039f\u03a3.\u0391", u8"\u03bf\u03c3.\u03b1", true},
        {u8"\u039f.\u03a3", u8"\u03bf.\u03c2", true},
        {u8"\u039f\u03a3 \u0391", u8"\u03bf\u03c2 \u03b1", true},
        {u8"\u03a3", u8"\u03c3", true},
        {u8"\u0130\u03a3", u8"i\u0307\u03c2", true},
        {u8"Stra\u00dfe", "STRASSE", false},
        {u8"caf\u00e9", u8"cafe\u0301", false},
        /* Narrow no-break space and next line. Keep the UTF-8 bytes literal:
           MSVC can re-encode numeric escapes inside a u8 string. */
        {"label", "\t\xe2\x80\xaf\xc2\x85\n", true},
        {"label", u8"\u200blabel", false},
        {"\xf0\x9f", "\x9f", true},
        {"\xc3\xa9", "\xa9", false},
        {"\xf4\x90\x80\x80", "\xf4\x90\x80\x80", true},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        cui_command_item item = {.label = cui_string(cases[i].label)};
        if (cui_command_matches(&item, cui_string(cases[i].query)) != cases[i].matches) {
            fprintf(stderr, "Command Unicode case %zu: expected %s\n", i,
                    cases[i].matches ? "a match" : "no match");
            exit(EXIT_FAILURE);
        }
    }
    const char bytes[] = {'X', '\0', 'Y'};
    cui_command_item binary = {.label = (cui_str){bytes, sizeof bytes}};
    assert(cui_command_matches(&binary, (cui_str){bytes + 1, 2}));
    assert(!cui_command_matches(&binary, (cui_str){NULL, 1}));

    cui_str keywords[] = {cui_string(u8"PR\u00c9F\u00c9RENCES")};
    cui_command_entry entries[] = {
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("Profile")}},
        {.kind = CUI_COMMAND_ITEM,
         .item = {.label = cui_string("Settings"), .keywords = keywords, .keyword_count = 1}},
    };
    cui_command_row rows[2];
    cui_command_state state;
    cui_command_index index = {0};
    assert(cui_command_init(&state, rows, 2, NULL));
    assert(cui_command_rebuild(&state, entries, 2, cui_string(u8"\u3000pr\u00e9f\u00e9\u00a0"),
                               true, cui_command_default()));
    assert(state.matched_count == 1 && cui_command_selected(&state, &index));
    assert(index.section == 0 && index.row == 1);

    filter_observation capture = {.raw = cui_string(u8" \t\u3000Pr\u00e9f\u00e9\u00a0 \n")};
    capture.trimmed = (cui_str){capture.raw.data + 2, capture.raw.length - 4};
    cui_command_options opt = cui_command_default();
    opt.matches = match_original;
    opt.match_user = &capture;
    opt.on_query = query_original;
    opt.user = &capture;
    assert(cui_command_rebuild(&state, entries, 2, capture.raw, true, opt));
    assert(capture.match_count == 2 && capture.query_count == 1 && state.matched_count == 1);
    opt.matches = NULL;
    assert(cui_command_rebuild(&state, entries, 2, capture.raw, true, opt));
    assert(capture.match_count == 2 && capture.query_count == 2 && state.matched_count == 1);
}
static void test_model(void) {
    cui_edit *edit = NULL;
    cui_command_row rows[16];
    cui_command_state s;
    assert(!cui_command_init(&s, rows, 0, edit));
    assert(cui_command_init(&s, rows, 16, edit));
    cui_str keywords[] = {cui_string("account")};
    cui_command_item group[] = {{.label = cui_string("Disabled"), .disabled = true},
                                {.label = cui_string("Profile"),
                                 .keywords = keywords,
                                 .keyword_count = 1,
                                 .action = action,
                                 .action_user = order},
                                {.label = cui_string("Billing")}};
    cui_command_entry entries[] = {
        {.kind = CUI_COMMAND_SEPARATOR},
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("Calendar")}},
        {.kind = CUI_COMMAND_SEPARATOR},
        {.kind = CUI_COMMAND_SEPARATOR},
        {.kind = CUI_COMMAND_GROUP,
         .heading = cui_string("Settings"),
         .items = group,
         .item_count = 3},
        {.kind = CUI_COMMAND_SEPARATOR}};
    cui_command_options o = cui_command_default();
    o.on_select = selection;
    o.on_query = query;
    o.on_confirm = confirm;
    o.user = order;
    assert(cui_command_rebuild(&s, entries, 6, cui_string(""), false, o));
    assert(s.row_count == 6 && s.matched_count == 4);
    assert(s.selected == 0);
    cui_command_index i;
    assert(cui_command_selected(&s, &i) && i.section == 0 && i.row == 0);
    assert(cui_command_move(&s, true, o));
    assert(selected_index.section == 1 && selected_index.row == 1);
    assert(cui_command_confirm(&s, o));
    assert(order[0] == 1 && order[1] == 3 && order[2] == 4);
    assert(cui_command_move(&s, true, o));
    assert(cui_command_move(&s, true, o));
    assert(cui_command_selected(&s, &i) && i.section == 0);
    assert(cui_command_move(&s, false, o));
    assert(cui_command_selected(&s, &i) && i.row == 2 && i.section == 1);
    order_count = 0;
    assert(cui_command_rebuild(&s, entries, 6, cui_string("  ACCOUNT  "), true, o));
    assert(s.row_count == 2 && s.matched_count == 1 && s.selected == 1);
    assert(order_count == 2 && order[0] == 1 && order[1] == 2);
    assert(cui_command_selected(&s, &i) && i.section == 1 && i.row == 1);
    s.scroll.y = 45;
    s.pending_scroll = false;
    assert(cui_command_rebuild(&s, entries, 6, cui_string("account"), false, o));
    assert(!s.pending_scroll && s.scroll.y == 45);
    cui_command_clear_selection(&s);
    assert(!cui_command_selected(&s, NULL));
    assert(cui_command_rebuild(&s, entries, 6, cui_string("account"), false, o));
    assert(!cui_command_selected(&s, NULL));
    assert(cui_command_move(&s, true, o));
    assert(cui_command_selected(&s, &i));
    assert(!cui_command_select(&s, (cui_command_index){1, 0}, true, o));
    assert(cui_command_rebuild(&s, entries, 6, cui_string("absent"), true, o));
    assert(s.row_count == 0 && s.matched_count == 0);
    assert(!cui_command_move(&s, true, o) && !cui_command_confirm(&s, o));
    o.filterable = false;
    assert(cui_command_rebuild(&s, entries, 6, cui_string("absent"), true, o));
    assert(s.matched_count == 4);
    o.filterable = true;
    o.searchable = false;
    assert(cui_command_rebuild(&s, entries, 6, cui_string("absent"), true, o));
    assert(s.matched_count == 4);
    size_t old = s.row_count;
    s.capacity = 2;
    assert(!cui_command_rebuild(&s, entries, 6, cui_string(""), false, o));
    assert(s.row_count == old);
    s.capacity = 16;
    cui_command_entry invalid = {.kind = CUI_COMMAND_GROUP, .item_count = 1};
    assert(!cui_command_rebuild(&s, &invalid, 1, cui_string(""), false, o));
    assert(s.row_count == old);
    group[1].disabled = true;
    group[2].disabled = true;
    entries[1].item.disabled = true;
    assert(cui_command_rebuild(&s, entries, 6, cui_string(""), false, o));
    assert(!cui_command_selected(&s, NULL));
    assert(!cui_command_confirm(&s, o));
}
#ifndef CUI_COMMAND_BASE_ONLY
static cui_draw_list draw(cui_context *ui, cui_command_state *s, const cui_command_entry *e,
                          size_t n, cui_command_options o) {
    cui_theme t = cui_theme_light();
    assert(cui_begin_frame(ui, 500, 400, .016f));
    assert(cui_command(ui, 42, &t, s, e, n, o));
    cui_draw_list result = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}
static void expect_selected_option(cui_context *ui, cui_id palette, cui_id selected) {
    size_t count, matches = 0;
    cui_id list = cui_command_list_id(palette);
    cui_id focus = cui_focused(ui);
    const cui_semantic *nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_semantic *option = &nodes[i];
        if (option->role == CUI_ROLE_OPTION && option->details.parent == list &&
            option->details.selected) {
            assert(option->id == selected && !option->disabled);
            assert(option->details.pos_in_set && option->details.set_size &&
                   option->details.pointer_activatable);
            ++matches;
        }
        bool owner =
            option->id == focus && (focus == palette || focus == cui_command_input_id(palette));
        if (owner)
            assert(option->details.controls == list);
        assert(cui_semantic_active_option_v1(ui, i) == (owner ? selected : 0));
    }
    assert(matches == (selected ? 1u : 0u));
}
static void test_separator_before_heading(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    assert(ui);
    char buffer[64] = "Save";
    cui_edit *edit = editor(buffer, sizeof buffer);
    assert(edit);
    cui_command_state s;
    cui_command_row rows[16];
    assert(cui_command_init(&s, rows, 16, edit));
    cui_command_item group[] = {{.label = cui_string("Settings")}};
    cui_command_entry entries[] = {
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("Save")}},
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("Open")}},
        {.kind = CUI_COMMAND_SEPARATOR},
        {.kind = CUI_COMMAND_GROUP,
         .heading = cui_string("Preferences"),
         .items = group,
         .item_count = 1}};
    cui_command_options o = cui_command_default();
    draw(ui, &s, entries, 4, o);
    assert(s.matched_count == 1);
    cui_command_focus(ui, 42, o);
    draw(ui, &s, entries, 4, o);
    cui_event boundary = {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_UP, .modifiers = CUI_MOD_META};
    assert(cui_queue_event(ui, boundary));
    draw(ui, &s, entries, 4, o);
    assert(cui_edit_get_state(edit).cursor == 0 && cui_event_consumed(ui, 0));
    boundary.key = CUI_KEY_DOWN;
    boundary.modifiers |= CUI_MOD_SHIFT;
    assert(cui_queue_event(ui, boundary));
    draw(ui, &s, entries, 4, o);
    cui_edit_state selection = cui_edit_get_state(edit);
    assert(selection.anchor == 0 && selection.cursor == 4 && cui_event_consumed(ui, 0));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE}));
    draw(ui, &s, entries, 4, o);
    assert(cui_edit_get_text(edit).length == 0 && s.matched_count == 3);
    assert(cui_event_consumed(ui, 0));
    draw(ui, &s, entries, 4, o);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void test_render(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    assert(ui);
    char buffer[64] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    assert(edit);
    cui_command_state s;
    cui_command_row rows[8];
    assert(cui_command_init(&s, rows, 8, edit));
    cui_command_entry e[3] = {
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("First"), .checked = true}},
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("Disabled"), .disabled = true}},
        {.kind = CUI_COMMAND_ITEM,
         .item = {.label = cui_string("Last"), .action = action, .action_user = order}}};
    cui_command_options o = cui_command_default();
    o.on_confirm = confirm;
    o.user = order;
    draw(ui, &s, e, 3, o);
    const cui_id first = cui_command_row_id(42, (cui_command_index){0, 0});
    const cui_id last_id = cui_command_row_id(42, (cui_command_index){0, 2});
    expect_selected_option(ui, 42, first);
    cui_rect input_bounds = cui_bounds(ui, cui_command_input_id(42));
    cui_rect input_view = cui_bounds(ui, cui_input_viewport_id(cui_command_input_id(42)));
    assert(fabsf(input_bounds.x - 37) < .01f && fabsf(input_view.x - input_bounds.x) < .01f);
    assert(fabsf(input_bounds.h - 32) < .01f);
    cui_command_focus(ui, 42, o);
    draw(ui, &s, e, 3, o);
    cui_event event = {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_DOWN};
    assert(cui_queue_event(ui, event));
    draw(ui, &s, e, 3, o);
    cui_command_index index;
    assert(cui_command_selected(&s, &index) && index.row == 2);
    expect_selected_option(ui, 42, last_id);
    order_count = 0;
    event.key = CUI_KEY_ENTER;
    assert(cui_queue_event(ui, event));
    draw(ui, &s, e, 3, o);
    assert(order_count == 2 && order[0] == 3 && order[1] == 4);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "Fir"}));
    draw(ui, &s, e, 3, o);
    assert(s.matched_count == 1);
    expect_selected_option(ui, 42, first);
    assert(cui_edit_get_text(edit).length == 3);
    event.key = CUI_KEY_ESCAPE;
    assert(cui_queue_event(ui, event));
    draw(ui, &s, e, 3, o);
    assert(cui_edit_get_text(edit).length == 0 && s.matched_count == 3 &&
           cui_event_consumed(ui, 0));
    assert(cui_queue_event(ui, event));
    draw(ui, &s, e, 3, o);
    assert(!cui_event_consumed(ui, 0));
    cui_rect last = cui_bounds(ui, cui_command_row_id(42, (cui_command_index){0, 2}));
    assert(last.w > 0 && last.h >= 32);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = last.x + 10, .y = last.y + 10}));
    draw(ui, &s, e, 3, o);
    assert(cui_command_selected(&s, &index) && index.row == 2);
    expect_selected_option(ui, 42, last_id);
    event.key = CUI_KEY_UP;
    assert(cui_queue_event(ui, event));
    draw(ui, &s, e, 3, o);
    expect_selected_option(ui, 42, first);
    draw(ui, &s, e, 3, o);
    assert(cui_command_selected(&s, &index) && index.row == 0); /* stationary hover */
    order_count = 0;
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = last.x + 10, .y = last.y + 10}));
    draw(ui, &s, e, 3, o);
    assert(order_count == 0);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = last.x + 12, .y = last.y + 10}));
    draw(ui, &s, e, 3, o);
    assert(order_count == 0);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = last.x + 12, .y = last.y + 10}));
    draw(ui, &s, e, 3, o);
    assert(order_count == 2);
    assert(cui_focused(ui) == cui_command_input_id(42));
    expect_selected_option(ui, 42, last_id);
    o.searchable = false;
    draw(ui, &s, e, 3, o);
    cui_command_focus(ui, 42, o);
    draw(ui, &s, e, 3, o);
    assert(cui_focused(ui) == 42);
    expect_selected_option(ui, 42, last_id);
    assert(cui_edit_insert(edit, cui_string("hidden")) == CUI_EDIT_OK);
    event.key = CUI_KEY_ESCAPE;
    assert(cui_queue_event(ui, event));
    draw(ui, &s, e, 3, o);
    assert(cui_edit_get_text(edit).length == 6 && !cui_event_consumed(ui, 0));
    o.disabled = true;
    event.key = CUI_KEY_DOWN;
    assert(cui_queue_event(ui, event));
    draw(ui, &s, e, 3, o);
    assert(!cui_event_consumed(ui, 0));
    expect_selected_option(ui, 42, 0);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static unsigned content_calls;
static void custom(cui_context *ui, const cui_theme *t, const cui_command_state *s, void *u) {
    (void)s;
    (void)u;
    ++content_calls;
    cui_text(ui, cui_string("Custom row"), 14, t->text);
}
static float measure(float w, float f, void *u) {
    (void)w;
    (void)f;
    return *(float *)u;
}
static const cui_semantic *semantic(cui_context *ui, cui_id id) {
    size_t n;
    const cui_semantic *all = cui_semantics(ui, &n);
    for (size_t i = 0; i < n; ++i)
        if (all[i].id == id)
            return &all[i];
    return NULL;
}

static const cui_draw_command *check_command_text(cui_draw_list draw_list, const char *label,
                                                  float size, cui_color color) {
    size_t length = strlen(label);
    for (size_t i = 0; i < draw_list.count; ++i) {
        const cui_draw_command *cmd = &draw_list.commands[i];
        if (cmd->type == CUI_DRAW_TEXT && cmd->text.length == length &&
            !memcmp(cmd->text.data, label, length)) {
            assert(cmd->font_size == size && !memcmp(&cmd->color, &color, sizeof color));
            return cmd;
        }
    }
    fprintf(stderr, "Missing Command text: %s\n", label);
    assert(!"Missing Command text");
    return NULL;
}

static float measure_command_font(float width, float font, void *user) {
    assert(width > 0);
    *(float *)user = font;
    return font + 12;
}

static cui_draw_list draw_scoped_command(cui_context *ui, const cui_theme *theme,
                                         cui_command_state *state, const cui_command_entry *items,
                                         size_t count, cui_command_options options,
                                         cui_text_defaults_v2 scope) {
    assert(cui_begin_frame(ui, 500, 400, .016f));
    cui_begin_box(ui, 55, (cui_box){.width = 470});
    assert(cui_set_text_defaults_v2(ui, scope));
    assert(cui_command(ui, 42, theme, state, items, count, options));
    cui_end_box(ui);
    assert(cui_get_text_defaults(ui).font_size == 0);
    cui_draw_list result = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return result;
}

static void test_inherited_text_defaults(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    char buffer[64] = "deploy";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_row rows[8];
    cui_command_state state;
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    cui_theme theme = cui_theme_light();
    cui_command_options options = cui_command_default();
    options.filterable = false;
    options.on_confirm = confirm;
    options.user = order;
    float measured_font = 0;
    const cui_command_item group[] = {
        {.label = cui_string("Pause"), .disabled = true},
        {.label = cui_string("Custom"),
         .measure = measure_command_font,
         .content_user = &measured_font},
    };
    const cui_command_entry entries[] = {
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("First")}},
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("Second")}},
        {.kind = CUI_COMMAND_GROUP,
         .heading = cui_string("Workspace"),
         .items = group,
         .item_count = 2},
    };
    const cui_id query = cui_command_input_id(42);
    const cui_id second = cui_command_row_id(42, (cui_command_index){0, 1});
    const cui_id list = cui_command_list_id(42);
    order_count = 0;
    cui_command_focus(ui, 42, options);
    cui_draw_list drawn =
        draw_scoped_command(ui, &theme, &state, entries, 3, options, (cui_text_defaults_v2){0});
    check_command_text(drawn, "Second", 14, theme.popover_foreground);
    float normal_width = cui_bounds(ui, second).w;
    assert(cui_bounds(ui, query).h == 32 && rows[2].height == 28 && measured_font == 14);

    const cui_color ink = {26, 86, 164, 255};
    cui_text_defaults_v2 scope = {.fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_COLOR,
                                  .font_size = 28,
                                  .color = ink};
    drawn = draw_scoped_command(ui, &theme, &state, entries, 3, options, scope);
    check_command_text(drawn, "deploy", 28, ink);
    check_command_text(drawn, "First", 28, theme.accent_foreground);
    check_command_text(drawn, "Second", 28, ink);
    check_command_text(drawn, "Pause", 28, theme.muted);
    check_command_text(drawn, "Workspace", 28, theme.muted);
    cui_rect caret = {0};
    assert(cui_text_input_rect(ui, &caret) && fabsf(caret.h - 40) < .02f);
    cui_rect query_view = cui_bounds(ui, cui_input_viewport_id(query));
    cui_rect row = cui_bounds(ui, second);
    assert(measured_font == 28 && rows[2].height > 48 && fabsf(row.h - 52) < .02f &&
           row.w == normal_width);
    assert(fabsf(cui_bounds(ui, query).h - 52) < .02f && !order_count);

    options.disabled = true;
    drawn = draw_scoped_command(ui, &theme, &state, entries, 3, options, scope);
    check_command_text(drawn, "Second", 28, theme.popover_foreground);
    options.disabled = false;
    cui_command_focus(ui, 42, options);
    (void)draw_scoped_command(ui, &theme, &state, entries, 3, options, scope);

    /* Click the second glyph boundary at the scoped size. The base-size hit
     * metric would place the caret after more than two characters. */
    cui_event tap = {.type = CUI_EVENT_POINTER_DOWN,
                     .x = query_view.x + cui_measure_text(ui, cui_string("de"), 28).width,
                     .y = query_view.y + query_view.h / 2};
    assert(cui_queue_event(ui, tap));
    tap.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, tap));
    (void)draw_scoped_command(ui, &theme, &state, entries, 3, options, scope);
    assert(cui_edit_get_state(edit).cursor == 2 && !order_count);

    tap = (cui_event){
        .type = CUI_EVENT_POINTER_DOWN, .x = row.x + row.w - 8, .y = row.y + row.h * .8f};
    assert(cui_queue_event(ui, tap));
    tap.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, tap));
    (void)draw_scoped_command(ui, &theme, &state, entries, 3, options, scope);
    assert(order_count == 1 && order[0] == 4 && selected_index.row == 1);

    options.filterable = true;
    options.max_height = 96;
    options.empty_message = cui_string("Empty");
    scope.font_size = 64;
    drawn = draw_scoped_command(ui, &theme, &state, entries, 3, options, scope);
    check_command_text(drawn, "Empty", 64, theme.muted);
    assert(!state.row_count && cui_bounds(ui, list).h == 96 && order_count == 1);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static cui_size command_measure_style(void *user, cui_str text, float font, cui_text_style style) {
    (void)user;
    return (cui_size){text.length * font * (style.family == 3 ? 1 : .5f),
                      style.family == 3 ? 24 : 16};
}

static void test_inherited_font_style(void) {
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = command_measure_style});
    char buffer[64] = "deploy";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_row rows[8];
    cui_command_state state;
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    const cui_theme theme = cui_theme_light();
    cui_command_options options = cui_command_default();
    options.filterable = false;
    const cui_command_item item = {.label = cui_string("Open file")};
    const cui_command_entry group = {.kind = CUI_COMMAND_GROUP,
                                     .heading = cui_string("Workspace"),
                                     .items = &item,
                                     .item_count = 1};
    cui_text_defaults_v2 scope = {.fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                            CUI_TEXT_DEFAULT_ITALIC | CUI_TEXT_DEFAULT_MONOSPACE |
                                            CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                  .style = {.family = 3,
                                            .weight = CUI_TEXT_WEIGHT_SEMIBOLD,
                                            .italic = true,
                                            .monospace = true},
                                  .line_height = 35};
    const cui_id query = cui_command_input_id(42);
    cui_command_focus(ui, 42, options);
    cui_draw_list draw_list = draw_scoped_command(ui, &theme, &state, &group, 1, options, scope);
    const cui_draw_command *commands[] = {
        check_command_text(draw_list, "deploy", 14, theme.text),
        check_command_text(draw_list, "Workspace", 12, theme.muted),
        check_command_text(draw_list, "Open file", 14, theme.accent_foreground)};
    for (size_t i = 0; i < sizeof commands / sizeof commands[0]; ++i) {
        assert(commands[i]->text_style.family == 3 &&
               commands[i]->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD &&
               commands[i]->text_style.italic && commands[i]->text_style.monospace);
        assert(commands[i]->bounds.h == 35);
    }
    cui_rect viewport = cui_bounds(ui, cui_input_viewport_id(query));
    assert(rows[0].height == 47 && rows[1].height == 47 && cui_bounds(ui, query).h == 47);
    cui_event tap = {
        .type = CUI_EVENT_POINTER_DOWN, .x = viewport.x + 28, .y = viewport.y + viewport.h / 2};
    assert(cui_queue_event(ui, tap));
    tap.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, tap));
    (void)draw_scoped_command(ui, &theme, &state, &group, 1, options, scope);
    assert(cui_edit_get_state(edit).cursor == 2);
    cui_rect caret;
    assert(cui_text_input_rect(ui, &caret) && caret.h == 35 && caret.x == tap.x);

    /* Natural line height is measured with the scoped face and resets both
     * the row envelopes and the query's IME geometry in the same frame. */
    scope.line_height = 0;
    (void)draw_scoped_command(ui, &theme, &state, &group, 1, options, scope);
    assert(rows[0].height == 36 && rows[1].height == 36 && cui_bounds(ui, query).h == 36);
    assert(cui_text_input_rect(ui, &caret) && caret.h == 24 && caret.x == tap.x);

    options.filterable = true;
    options.empty_message = cui_string("No matching action");
    draw_list = draw_scoped_command(ui, &theme, &state, &group, 1, options, scope);
    const cui_draw_command *empty =
        check_command_text(draw_list, "No matching action", 14, theme.muted);
    assert(!state.row_count && empty->text_style.family == 3 && empty->bounds.h == 24);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static cui_str publish_binding(void *user) {
    assert(user == order);
    return cui_string("Ctrl+P");
}

static void test_builtin_labels_fit_after_sibling_resize(void) {
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = command_measure_style});
    char buffer[64] = "";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_row rows[8];
    cui_command_state state;
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    const cui_theme theme = cui_theme_light();
    cui_command_options options = cui_command_default();
    options.width = -1;
    const cui_id palette = 42, result_id = cui_command_row_id(palette, (cui_command_index){0, 0});
    const cui_command_item item = {.label = cui_string("Publish éxport report"),
                                   .action = action,
                                   .binding = publish_binding,
                                   .action_user = order};
    const cui_command_entry group = {.kind = CUI_COMMAND_GROUP,
                                     .heading = cui_string("Workspace commands"),
                                     .items = &item,
                                     .item_count = 1};
    const cui_text_defaults_v2 type = {.fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                                 CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                       .style = {.family = 3, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                                       .line_height = 35};
    cui_command_focus(ui, palette, options);
    order_count = 0;
    for (unsigned pass = 0; pass < 3; ++pass) {
        assert(cui_begin_frame(ui, 500, 300, .016f));
        cui_begin_box(ui, 55, (cui_box){.width = 474, .fixed_width = true, .row = true});
        assert(cui_set_text_defaults_v2(ui, type));
        assert(cui_command(ui, palette, &theme, &state, &group, 1, options));
        cui_begin_box(ui, 56, (cui_box){.width = pass == 1 ? 266 : 38, .fixed_width = true});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);

        assert(cui_focused(ui) == cui_command_input_id(palette) && order_count == 0);
        const cui_semantic *row = semantic(ui, result_id);
        assert(row && row->role == CUI_ROLE_OPTION && row->details.selected &&
               row->name.length == item.label.length &&
               !memcmp(row->name.data, item.label.data, item.label.length));
        const cui_draw_command *hint =
            check_command_text(draw, "Ctrl+P", theme.font_size * .8f, theme.text);
        assert(hint->bounds.x + hint->bounds.w <= row->bounds.x + row->bounds.w + .01f);
        const float title_y = row->bounds.y + (row->bounds.h - 24) * .5f;
        if (pass != 1) {
            const cui_draw_command *label =
                check_command_text(draw, item.label.data, 14, theme.accent_foreground);
            assert(label->bounds.h == 35 && label->bounds.x + label->bounds.w < hint->bounds.x);
            assert(fabsf(label->bounds.y - title_y) < .01f);
            (void)check_command_text(draw, group.heading.data, 12, theme.muted);
            continue;
        }
        size_t tails = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type != CUI_DRAW_TEXT || cmd->text.length != strlen("…") ||
                memcmp(cmd->text.data, "…", cmd->text.length))
                continue;
            assert(cmd->bounds.h == 35 && cmd->text_style.family == 3 &&
                   cmd->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
            assert(cmd->bounds.x + cmd->bounds.w <
                   (cmd->font_size == 14 ? hint->bounds.x : row->bounds.x + row->bounds.w));
            if (cmd->font_size == 14)
                assert(fabsf(cmd->bounds.y - title_y) < .01f);
            tails++;
        }
        assert(tails == 2);
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_panel_width(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[8];
    cui_command_entry entry = {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("Open")}};
    cui_command_options options = cui_command_default();
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    const float widths[] = {280, 420};
    for (unsigned i = 0; i < 2; i++) {
        options.width = widths[i];
        draw(ui, &state, &entry, 1, options);
        cui_rect panel = cui_bounds(ui, 42), list = cui_bounds(ui, cui_command_list_id(42));
        cui_rect row = cui_bounds(ui, cui_command_row_id(42, (cui_command_index){0, 0}));
        assert(fabsf(list.w - panel.w + 2) < .01f);
        assert(fabsf(row.w - list.w + 18) < .01f);
        assert(row.x >= list.x && row.x + row.w <= list.x + list.w - 10);
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static cui_draw_list grow_panel(cui_context *ui, cui_command_state *state,
                                const cui_command_entry *entries, size_t count, float width,
                                cui_command_options options, bool hidden) {
    cui_theme theme = cui_theme_light();
    if (hidden)
        theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
    assert(cui_begin_frame(ui, 700, 400, .016f));
    cui_begin_box(ui, 41, (cui_box){.width = width, .padding = 8});
    assert(cui_command(ui, 42, &theme, state, entries, count, options));
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    assert(list.count && cui_last_error(ui) == CUI_OK);
    return list;
}

static void reveal_panel(cui_context *ui, cui_command_state *state,
                         const cui_command_entry *entries, cui_command_options options) {
    cui_theme theme = cui_theme_light();
    theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
    assert(cui_begin_frame(ui, 440, 400, .016f));
    /* The following sibling determines the grow-width allocation. */
    cui_begin_box(ui, 41, (cui_box){.width = 440, .row = true});
    assert(cui_command(ui, 42, &theme, state, entries, 5, options));
    cui_begin_box(ui, 44, (cui_box){.width = 120, .height = 20, .fixed_width = true});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}

static void test_accessibility_reveal_results(float width) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[5];
    cui_command_entry entries[] = {{.item = {.label = CUI_STR("First")}},
                                   {.item = {.label = CUI_STR("Second")}},
                                   {.item = {.label = CUI_STR("Unavailable"), .disabled = true}},
                                   {.item = {.label = CUI_STR("Fourth")}},
                                   {.item = {.label = CUI_STR("Fifth")}}};
    cui_command_options options = cui_command_default();
    options.width = width;
    options.max_height = 110;
    options.on_confirm = confirm;
    options.on_select = selection;
    options.user = order;
    assert(ui && edit && cui_command_init(&state, rows, 5, edit));

    reveal_panel(ui, &state, entries, options);
    const cui_id query = cui_command_input_id(42);
    const cui_id first = cui_command_row_id(42, (cui_command_index){0, 0});
    const cui_id second = cui_command_row_id(42, (cui_command_index){0, 1});
    const cui_id disabled = cui_command_row_id(42, (cui_command_index){0, 2});
    const cui_id target = cui_command_row_id(42, (cui_command_index){0, 3});
    const cui_id unmounted = cui_command_row_id(42, (cui_command_index){0, 4});
    cui_command_focus(ui, 42, options);
    const cui_rect start = cui_bounds(ui, first);
    /* Keep the pointer close to the bottom of the first row so that after a
     * reveal the second row occupies the same position. */
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .x = start.x + 10,
                                           .y = start.y + start.h - 3}));
    reveal_panel(ui, &state, entries, options);
    cui_rect viewport = cui_bounds(ui, cui_command_list_id(42));
    cui_rect before = cui_bounds(ui, target);
    const float bottom = viewport.y + viewport.h;
    assert(before.h > 0 && before.y < bottom && before.y + before.h > bottom);
    assert(!semantic(ui, unmounted));
    assert(!cui_accessibility_action_supported(ui, disabled, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    assert(!cui_accessibility_action_supported(ui, unmounted, CUI_ACCESSIBILITY_SCROLL_INTO_VIEW));
    /* Moving over the clipped portion is outside the painted result viewport. */
    order_count = 0;
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = before.x + 10, .y = bottom + 2}));
    reveal_panel(ui, &state, entries, options);
    assert(order_count == 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .x = start.x + 10,
                                           .y = start.y + start.h - 3}));
    reveal_panel(ui, &state, entries, options);
    assert(cui_queue_accessibility_scroll_into_view_v1(ui, target,
                                                       CUI_ACCESSIBILITY_SCROLL_BOTTOM_EDGE));
    order_count = 0;
    reveal_panel(ui, &state, entries, options);
    assert(state.scroll.y == 0);
    reveal_panel(ui, &state, entries, options);
    cui_rect after = cui_bounds(ui, target);
    assert(after.y < before.y && fabsf(after.y + after.h - bottom) < .1f);
    assert(cui_bounds(ui, second).y <= start.y + start.h - 3);
    reveal_panel(ui, &state, entries, options);
    cui_command_index selected;
    assert(order_count == 0 && cui_focused(ui) == query);
    assert(cui_command_selected(&state, &selected) && selected.row == 0);
    assert(cui_edit_get_text(edit).length == 0);
    expect_selected_option(ui, 42, first);

    /* A real move onto the revealed result can still highlight it. */
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .x = after.x + 10,
                                           .y = after.y + after.h / 2}));
    reveal_panel(ui, &state, entries, options);
    assert(order_count == 1 && cui_command_selected(&state, &selected) && selected.row == 3);
    expect_selected_option(ui, 42, target);
    assert(cui_focused(ui) == query);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_grow_panel_width(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[8];
    cui_command_entry entries[] = {
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("Open file")}},
        {.kind = CUI_COMMAND_SEPARATOR},
        {.kind = CUI_COMMAND_ITEM, .item = {.label = cui_string("Save file")}},
    };
    cui_command_options options = cui_command_default();
    options.width = -1;
    options.on_confirm = confirm;
    options.user = order;
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    float widths[] = {260, 520, 320};
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        cui_draw_list draw = grow_panel(ui, &state, entries, 3, widths[i], options, false);
        cui_rect panel = cui_bounds(ui, 42);
        cui_rect list = cui_bounds(ui, cui_command_list_id(42));
        cui_id row_id = cui_command_row_id(42, (cui_command_index){0, 0});
        cui_rect row = cui_bounds(ui, row_id);
        assert(fabsf(panel.w - widths[i] + 16) < .01f);
        assert(fabsf(list.w - panel.w + 2) < .01f);
        assert(fabsf(row.w - list.w + 18) < .01f);
        assert(fabsf(row.x - list.x - 4) < .01f);
        const cui_semantic *target = semantic(ui, row_id);
        assert(target && fabsf(target->bounds.w - row.w) < .01f);
        bool fill = false;
        cui_color accent = cui_theme_light().accent;
        for (size_t j = 0; j < draw.count; ++j) {
            const cui_draw_command *cmd = &draw.commands[j];
            if (cmd->type == CUI_DRAW_RECT && fabsf(cmd->bounds.x - row.x) < .01f &&
                fabsf(cmd->bounds.y - row.y) < .01f && fabsf(cmd->bounds.w - row.w) < .01f &&
                !memcmp(&accent, &cmd->color, sizeof accent))
                fill = true;
        }
        assert(fill);
    }

    cui_rect row = cui_bounds(ui, cui_command_row_id(42, (cui_command_index){0, 1}));
    cui_event tap = {.type = CUI_EVENT_POINTER_DOWN,
                     .pointer_type = CUI_POINTER_TOUCH,
                     .pointer_id = 2,
                     .x = row.x + row.w - 2,
                     .y = row.y + row.h / 2};
    order_count = 0;
    assert(cui_queue_event(ui, tap));
    grow_panel(ui, &state, entries, 3, 320, options, false);
    assert(order_count == 0);
    tap.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, tap));
    grow_panel(ui, &state, entries, 3, 320, options, false);
    assert(order_count == 1 && selected_index.row == 1);
    assert(cui_focused(ui) == cui_command_input_id(42));
    options.width = 304;
    grow_panel(ui, &state, entries, 3, 320, options, true);
    cui_rect list = cui_bounds(ui, cui_command_list_id(42));
    row = cui_bounds(ui, cui_command_row_id(42, (cui_command_index){0, 1}));
    assert(fabsf(row.w - list.w + 8) < .01f);
    assert(cui_bounds(ui, cui_scrollbar_id(cui_command_list_id(42), true)).w == 0);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static float measure_width(float width, float font, void *user) {
    (void)font;
    *(float *)user = width;
    return width < 300 ? 60.0f : 32.0f;
}

static bool custom_header_prepaint(const cui_prepaint_info *info, const void *payload,
                                   cui_prepaint_writer *writer) {
    (void)info;
    (void)payload;
    (void)writer;
    return true;
}

static void custom_header(cui_context *ui, const cui_theme *theme, const cui_command_state *state,
                          void *user) {
    (void)theme;
    (void)state;
    (void)user;
    assert(cui_set_prepaint(
        ui, (cui_prepaint_options){.callback = custom_header_prepaint, .command_budget = 1}));
    /* A clipped header can be wider than the palette. Keep the list at the
     * resolved width while retaining the header's own layout. */
    cui_begin_box(ui, 40, (cui_box){.width = 620, .height = 10});
    cui_end_box(ui);
}

static void test_grow_custom_measure(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[8];
    float measured_width = 0;
    cui_command_entry entry = {.kind = CUI_COMMAND_ITEM,
                               .item = {.label = cui_string("Wrapped entry"),
                                        .measure = measure_width,
                                        .content_user = &measured_width}};
    cui_command_options options = cui_command_default();
    options.width = -1;
    options.searchable = false;
    options.header = custom_header;
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    cui_id row_id = cui_command_row_id(42, (cui_command_index){0, 0});
    grow_panel(ui, &state, &entry, 1, 260, options, false);
    cui_rect row = cui_bounds(ui, row_id);
    assert(fabsf(row.w - measured_width) < .01f && row.h == 60 && !cui_needs_redraw(ui));
    grow_panel(ui, &state, &entry, 1, 520, options, false);
    row = cui_bounds(ui, row_id);
    assert(fabsf(row.w - measured_width) < .01f && row.h == 32 && !cui_needs_redraw(ui));
    grow_panel(ui, &state, &entry, 1, 260, options, true);
    row = cui_bounds(ui, row_id);
    assert(fabsf(row.w - measured_width) < .01f && row.h == 60 && !cui_needs_redraw(ui));
    assert(row.w == 234);
    const cui_theme theme = cui_theme_light();
    const float widths[] = {1040, 520, 1040};
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        assert(cui_begin_frame(ui, widths[i], 400, .016f));
        cui_begin_box(ui, 43, (cui_box){.width = 1, .width_percent = true, .row = true});
        cui_begin_box(ui, 41, (cui_box){.width = .5f, .width_percent = true, .padding = 8});
        assert(cui_command(ui, 42, &theme, &state, &entry, 1, options));
        cui_end_box(ui);
        cui_begin_box(ui, 44, (cui_box){.width = .5f, .width_percent = true});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        cui_rect palette = cui_bounds(ui, 42);
        row = cui_bounds(ui, row_id);
        assert(palette.w == widths[i] * .5f - 16);
        assert(row.w == measured_width && row.h == (i == 1 ? 60 : 32));
        assert(!cui_needs_redraw(ui));
    }
    /* Padding can consume the entire width of a column even though its
     * width is known. Custom rows must see the new width before paint. */
    const float padded_widths[] = {520, 16, 260};
    order_count = 0;
    options.on_select = selection;
    options.on_confirm = confirm;
    options.user = order;
    for (size_t i = 0; i < sizeof padded_widths / sizeof *padded_widths; ++i) {
        measured_width = -1;
        assert(cui_begin_frame(ui, 640, 400, .016f));
        cui_begin_box(ui, 41, (cui_box){.width = padded_widths[i], .padding = 8});
        assert(cui_command(ui, 42, &theme, &state, &entry, 1, options));
        cui_end_box(ui);
        cui_end_frame(ui);
        row = cui_bounds(ui, row_id);
        assert(cui_last_error(ui) == CUI_OK && !order_count);
        assert(measured_width == fmaxf(0, padded_widths[i] - 36));
        assert(row.w == measured_width && rows[0].height == (i == 0 ? 32 : 60));
        assert(!cui_get_redraw_schedule(ui).immediate);
    }
    const float caps[] = {480, 260, 400};
    for (size_t i = 0; i < sizeof caps / sizeof *caps; ++i) {
        assert(cui_begin_frame(ui, 640, 400, .016f));
        cui_begin_box(ui, 43, (cui_box){.width = 620, .padding = 8});
        cui_begin_box(ui, 41, (cui_box){.width = -1, .max_width = caps[i], .padding = 6});
        assert(cui_command(ui, 42, &theme, &state, &entry, 1, options));
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(cui_bounds(ui, 42).w == caps[i] - 12);
        row = cui_bounds(ui, row_id);
        assert(row.w == measured_width && row.h == (i == 1 ? 60 : 32));
        assert(!cui_needs_redraw(ui));
    }
    const cui_responsive_column columns[] = {{.minimum = 160, .grow = 1}, {.minimum = 180}};
    const float app_widths[] = {720, 300, 420, 720};
    for (size_t i = 0; i < sizeof app_widths / sizeof *app_widths; ++i) {
        float app_width = app_widths[i], panes[2];
        bool beside =
            cui_responsive_columns(cui_responsive_query(app_width, NULL), columns, 2, 12, panes);
        float palette_width = beside ? panes[0] : app_width;
        assert(cui_begin_frame(ui, app_width, 400, .016f));
        cui_begin_box(ui, 41, (cui_box){.width = app_width, .row = beside, .gap = 12});
        options.width = palette_width;
        assert(cui_command(ui, 42, &theme, &state, &entry, 1, options));
        cui_begin_box(ui, 44, (cui_box){.width = beside ? panes[1] : app_width, .height = 40});
        cui_end_box(ui);
        cui_end_box(ui);
        (void)cui_end_frame(ui);

        row = cui_bounds(ui, row_id);
        assert(cui_last_error(ui) == CUI_OK && cui_bounds(ui, 42).w == palette_width);
        assert(row.w == measured_width && row.h == (palette_width < 320 ? 60 : 32));
        assert(!cui_needs_redraw(ui));
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

typedef struct {
    cui_command_state state;
    cui_command_entry entry;
    cui_command_options options;
    cui_theme theme;
    float measured_width;
    unsigned rendered;
} responsive_palette;

static void responsive_results(cui_context *ui, float width, void *user) {
    responsive_palette *fixture = user;
    assert(fixture->rendered++ == 0 && width > 0);
    assert(cui_command(ui, 42, &fixture->theme, &fixture->state, &fixture->entry, 1,
                       fixture->options));
}

static void responsive_details(cui_context *ui, float width, void *user) {
    responsive_palette *fixture = user;
    assert(fixture->rendered++ == 1 && width > 0);
    cui_begin_box(ui, 44, (cui_box){.width = -1, .height = 40});
    cui_end_box(ui);
}

static void test_responsive_panes_measure_current_width(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_row row_storage[4];
    responsive_palette fixture = {.theme = cui_theme_light(), .options = cui_command_default()};
    fixture.options.width = -1;
    fixture.options.searchable = false;
    fixture.options.on_confirm = confirm;
    fixture.options.user = order;
    fixture.entry = (cui_command_entry){.kind = CUI_COMMAND_ITEM,
                                        .item = {.label = cui_string("Wrapped entry"),
                                                 .measure = measure_width,
                                                 .content_user = &fixture.measured_width}};
    const cui_responsive_pane panes[] = {{45, {160, 1}, responsive_results, &fixture},
                                         {46, {180, 0}, responsive_details, &fixture}};
    const cui_id row_id = cui_command_row_id(42, (cui_command_index){0, 0});
    assert(ui && edit && cui_command_init(&fixture.state, row_storage, 4, edit));
    assert(!cui_responsive_panes(ui, 41, 500, 12, panes, 2));
    order_count = 0;
    const float widths[] = {720, 420, 352, 351, 6, 351, 720};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        const float width = widths[i];
        const bool beside = width >= 352;
        const float palette_width = beside ? width - 192 : width;
        fixture.rendered = 0;
        fixture.measured_width = -1;
        assert(cui_begin_frame(ui, 740, 400, .016f));
        cui_responsive_pane invalid[] = {panes[0], panes[1]};
        invalid[1].id = invalid[0].id;
        assert(!cui_responsive_panes(ui, 41, width, 12, invalid, 2));
        invalid[1] = panes[1];
        invalid[1].width.grow = NAN;
        assert(!cui_responsive_panes(ui, 41, width, 12, invalid, 2));
        assert(!fixture.rendered && cui_last_error(ui) == CUI_OK);
        assert(cui_responsive_panes(ui, 41, width, 12, panes, 2));
        assert(fixture.rendered == 2);
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && !cui_needs_redraw(ui) && !order_count);
        cui_rect palette = cui_bounds(ui, 42), details = cui_bounds(ui, 44);
        cui_rect item = cui_bounds(ui, row_id);
        assert(palette.w == palette_width && item.w == fixture.measured_width);
        assert(row_storage[0].height == (palette_width < 320 ? 60 : 32));
        if (width == 6)
            assert(item.w == 0);
        else
            assert(item.h == row_storage[0].height && semantic(ui, row_id));
        if (beside)
            assert(details.x == palette.x + palette.w + 12 && details.y == palette.y);
        else
            assert(details.x == palette.x && details.y == palette.y + palette.h + 12);
    }
    const cui_rect row = cui_bounds(ui, row_id);
    cui_event tap = {.type = CUI_EVENT_POINTER_DOWN, .x = row.x + 10, .y = row.y + row.h / 2};
    assert(cui_queue_event(ui, tap));
    tap.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, tap));
    fixture.rendered = 0;
    assert(cui_begin_frame(ui, 740, 400, .016f));
    assert(cui_responsive_panes(ui, 41, 720, 12, panes, 2));
    assert(order_count == 1 && order[0] == 4);
    (void)cui_end_frame(ui);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static float measure_short_row(float width, float font, void *user) {
    (void)font;
    *(float *)user = width;
    return width >= 225 ? 5.0f : 7.0f;
}

static void test_short_custom_row_matches_measurement(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[2];
    float measured_width = 0;
    cui_command_entry entry = {.kind = CUI_COMMAND_ITEM,
                               .item = {.label = cui_string("Short entry"),
                                        .measure = measure_short_row,
                                        .content_user = &measured_width}};
    cui_command_options options = cui_command_default();
    options.searchable = false;
    options.on_confirm = confirm;
    options.user = order;
    assert(ui && edit && cui_command_init(&state, rows, 2, edit));
    cui_id list_id = cui_command_list_id(42);
    cui_id track_id = cui_scrollbar_id(list_id, true);
    cui_id row_id = cui_command_row_id(42, (cui_command_index){0, 0});
    const float widths[] = {244, -1};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        options.width = widths[i];
        grow_panel(ui, &state, &entry, 1, 260, options, false);
        cui_rect row = cui_bounds(ui, row_id), list = cui_bounds(ui, list_id);
        cui_rect track = cui_bounds(ui, track_id);
        const cui_semantic *option = semantic(ui, row_id);
        assert(list.h == 15 && track.w == 7.5f && track.x + track.w == list.x + list.w);
        assert(measured_width == 224 && row.w == measured_width && row.h == 7);
        assert(option && option->bounds.w == row.w && !cui_needs_redraw(ui));

        order_count = 0;
        for (unsigned inside = 0; inside < 2; ++inside) {
            cui_event tap = {.type = CUI_EVENT_POINTER_DOWN,
                             .pointer_type = CUI_POINTER_TOUCH,
                             .pointer_id = 2,
                             .x = row.x + row.w + (inside ? -1 : 1),
                             .y = row.y + row.h / 2};
            assert(cui_queue_event(ui, tap));
            grow_panel(ui, &state, &entry, 1, 260, options, false);
            tap.type = CUI_EVENT_POINTER_UP;
            assert(cui_queue_event(ui, tap));
            grow_panel(ui, &state, &entry, 1, 260, options, false);
            assert(order_count == inside);
        }

        grow_panel(ui, &state, &entry, 1, 260, options, true);
        row = cui_bounds(ui, row_id);
        assert(measured_width == 234 && row.w == measured_width && row.h == 5);
        assert(cui_bounds(ui, list_id).h == 13 && cui_bounds(ui, track_id).w == 0);
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_custom_height_reflow_keeps_visible_selection(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[12];
    cui_command_entry entries[10];
    float measured_width = 0;
    for (size_t i = 0; i < 10; ++i)
        entries[i] = (cui_command_entry){.kind = CUI_COMMAND_ITEM,
                                         .item = {.label = cui_string("Wrapped entry"),
                                                  .measure = measure_width,
                                                  .content_user = &measured_width}};
    cui_command_options options = cui_command_default();
    options.width = -1;
    options.searchable = false;
    options.max_height = 100;
    options.on_select = selection;
    options.user = order;
    order_count = 0;
    assert(ui && edit && cui_command_init(&state, rows, 12, edit));

    cui_command_index target = {0, 7}, selected;
    cui_id target_id = cui_command_row_id(42, target);
    grow_panel(ui, &state, entries, 10, 520, options, false);
    assert(cui_command_select(&state, target, true, options));
    grow_panel(ui, &state, entries, 10, 520, options, false);
    assert(state.scroll.y == 160 && cui_bounds(ui, target_id).h == 32);

    grow_panel(ui, &state, entries, 10, 260, options, false);
    cui_rect viewport = cui_bounds(ui, cui_command_list_id(42));
    const cui_semantic *item = semantic(ui, target_id);
    assert(item && item->checked && item->bounds.h == 60);
    assert(item->bounds.y >= viewport.y &&
           item->bounds.y + item->bounds.h <= viewport.y + viewport.h);
    assert(state.scroll.y == 384 && !cui_needs_redraw(ui));
    assert(order_count == 1);
    assert(cui_command_selected(&state, &selected) && cui_command_index_equal(selected, target));

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = viewport.x + 20,
                                           .y = viewport.y + 20,
                                           .dy = 344,
                                           .scroll_precise = true}));
    grow_panel(ui, &state, entries, 10, 260, options, false);
    assert(cui_event_consumed(ui, 0) && state.scroll.y == 40 && !semantic(ui, target_id));
    grow_panel(ui, &state, entries, 10, 520, options, false);
    assert(state.scroll.y == 40 && !semantic(ui, target_id) && order_count == 1);
    assert(cui_command_selected(&state, &selected) && cui_command_index_equal(selected, target));

    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_custom_height_with_later_sibling(bool short_row) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[8];
    float measured_width = 0;
    cui_command_entry entry = {.kind = CUI_COMMAND_ITEM,
                               .item = {.label = cui_string("Wrapped entry"),
                                        .measure = short_row ? measure_short_row : measure_width,
                                        .content_user = &measured_width}};
    cui_command_options options = cui_command_default();
    options.width = -1;
    options.searchable = false;
    cui_theme theme = cui_theme_light();
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    for (unsigned frame = 0; frame < 2; ++frame) {
        assert(cui_begin_frame(ui, 700, 400, .016f));
        cui_begin_box(ui, 41, (cui_box){.width = 520, .padding = 8, .gap = 12, .row = true});
        assert(cui_command(ui, 42, &theme, &state, &entry, 1, options));
        cui_begin_box(ui, 43, (cui_box){.width = 250, .height = 20});
        cui_end_box(ui);
        cui_end_box(ui);
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        cui_rect row = cui_bounds(ui, cui_command_row_id(42, (cui_command_index){0, 0}));
        float expected_height = short_row ? (frame ? 7.0f : 5.0f) : (frame ? 60.0f : 32.0f);
        assert(row.w == 222 && row.h == expected_height);
        assert(cui_needs_redraw(ui) == !frame);
        if (frame)
            assert(row.w == measured_width);
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_custom_height_with_collapsing_sibling(bool hide_scrollbar) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[8];
    float measured_width = -1;
    const cui_command_entry entry = {.kind = CUI_COMMAND_ITEM,
                                     .item = {.label = cui_string("Wrapped entry"),
                                              .measure = measure_width,
                                              .content_user = &measured_width}};
    cui_command_options options = cui_command_default();
    options.width = -1;
    options.searchable = false;
    options.on_select = selection;
    options.on_confirm = confirm;
    options.user = order;
    cui_theme theme = cui_theme_light();
    if (hide_scrollbar)
        theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
    order_count = 0;
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));

    const float available[] = {0, 250, 6, 0, 400};
    const cui_id row_id = cui_command_row_id(42, (cui_command_index){0, 0});
    for (size_t i = 0; i < sizeof available / sizeof *available; ++i) {
        for (unsigned frame = 0; frame < 3; ++frame) {
            assert(cui_begin_frame(ui, 700, 400, .016f));
            cui_begin_box(
                ui, 41,
                (cui_box){.width = 278 + available[i], .padding = 8, .gap = 12, .row = true});
            assert(cui_command(ui, 42, &theme, &state, &entry, 1, options));
            cui_begin_box(ui, 43, (cui_box){.width = 250, .height = 20});
            cui_end_box(ui);
            cui_end_box(ui);
            (void)cui_end_frame(ui);

            assert(cui_last_error(ui) == CUI_OK && cui_bounds(ui, 42).w == available[i]);
            assert(cui_get_redraw_schedule(ui).immediate == (frame == 0));
            if (frame) {
                if (available[i] <= 6) {
                    assert(measured_width == 0 && cui_bounds(ui, row_id).w == 0);
                } else {
                    const cui_rect row = cui_bounds(ui, row_id);
                    assert(row.w == available[i] - (hide_scrollbar ? 10 : 20));
                    assert(measured_width == row.w && row.h == (available[i] == 250 ? 60 : 32));
                }
            }
            assert(order_count == 0);
        }
    }

    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_virtual_geometry(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    assert(ui);
    char buffer[64] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    assert(edit);
    cui_command_state s;
    cui_command_row rows[64];
    assert(cui_command_init(&s, rows, 64, edit));
    float height = 40;
    cui_command_item items[50];
    for (size_t i = 0; i < 50; ++i)
        items[i] = (cui_command_item){.label = cui_string("Row"),
                                      .content = custom,
                                      .content_user = &height,
                                      .measure = measure};
    cui_command_entry e = {.kind = CUI_COMMAND_GROUP,
                           .heading = cui_string("Group"),
                           .items = items,
                           .item_count = 50};
    cui_command_options o = cui_command_default();
    o.max_height = 120;
    o.searchable = false;
    content_calls = 0;
    draw(ui, &s, &e, 1, o);
    assert(content_calls < 5 && content_calls > 0);
    assert(fabsf(s.rows[1].height - 40) < .01f);
    assert(fabsf(cui_bounds(ui, cui_command_list_id(42)).h - 120) < .01f);
    const cui_semantic *list = semantic(ui, cui_command_list_id(42));
    assert(list && list->role == CUI_ROLE_LISTBOX);
    const cui_semantic *option = semantic(ui, cui_command_row_id(42, (cui_command_index){0, 0}));
    assert(option && option->role == CUI_ROLE_OPTION && option->checked);
    assert(!semantic(ui, cui_command_row_id(42, (cui_command_index){0, 49})));
    assert(cui_command_select(&s, (cui_command_index){0, 49}, false, o));
    draw(ui, &s, &e, 1, o);
    expect_selected_option(ui, 42, 0);
    cui_rect viewport = cui_bounds(ui, cui_command_list_id(42));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = viewport.x + 20,
                                           .y = viewport.y + 20,
                                           .dy = -45,
                                           .scroll_precise = true}));
    draw(ui, &s, &e, 1, o);
    assert(fabsf(s.scroll.y - 45) < .01f && cui_event_consumed(ui, 0));
    cui_command_clear_selection(&s);
    assert(cui_command_select(&s, (cui_command_index){0, 49}, true, o));
    draw(ui, &s, &e, 1, o);
    assert(s.scroll.y > 1800);
    assert(semantic(ui, cui_command_row_id(42, (cui_command_index){0, 49})));
    expect_selected_option(ui, 42, cui_command_row_id(42, (cui_command_index){0, 49}));
    assert(!semantic(ui, cui_command_row_id(42, (cui_command_index){0, 0})));
    height = NAN;
    assert(cui_begin_frame(ui, 500, 400, .016f));
    cui_theme t = cui_theme_light();
    assert(!cui_command(ui, 42, &t, &s, &e, 1, o));
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    height = 60;
    draw(ui, &s, &e, 1, o);
    assert(fabsf(s.rows[1].height - 60) < .01f);
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t i = 0; i < 4; ++i) {
        assert(cui_begin_frame(ui, 500, 400, .016f));
        assert(cui_command(ui, 42, &themes[i], &s, &e, 1, o));
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
    }
    o.max_height = NAN;
    assert(cui_begin_frame(ui, 500, 400, .016f));
    assert(!cui_command(ui, 42, &t, &s, &e, 1, o));
    (void)cui_end_frame(ui);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static unsigned headers, footers, empties, bindings;
static void header(cui_context *ui, const cui_theme *t, const cui_command_state *s, void *u) {
    (void)s;
    (void)u;
    ++headers;
    cui_text(ui, cui_string("Header"), 14, t->text);
}
static void footer(cui_context *ui, const cui_theme *t, const cui_command_state *s, void *u) {
    (void)s;
    (void)u;
    ++footers;
    cui_text(ui, cui_string("Footer"), 14, t->text);
}
static void empty(cui_context *ui, const cui_theme *t, const cui_command_state *s, void *u) {
    (void)u;
    assert(s->matched_count == 0);
    ++empties;
    cui_text(ui, cui_string("Nothing"), 14, t->muted);
}
static cui_str binding(void *u) {
    (void)u;
    ++bindings;
    return cui_string("Ctrl+P");
}
static void test_slots_and_loading(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    assert(ui);
    char buffer[64] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    assert(edit);
    cui_command_state s;
    cui_command_row rows[8];
    assert(cui_command_init(&s, rows, 8, edit));
    cui_command_options o = cui_command_default();
    o.header = header;
    o.footer = footer;
    o.empty = empty;
    headers = footers = empties = 0;
    draw(ui, &s, NULL, 0, o);
    assert(headers == 1 && footers == 1 && empties == 1);
    s.loading = true;
    draw(ui, &s, NULL, 0, o);
    assert(headers == 2 && footers == 2 && empties == 1);
    assert(semantic(ui, cui_command_list_id(42))->details.busy);
    s.loading = false;
    cui_command_entry e = {.kind = CUI_COMMAND_ITEM,
                           .item = {.label = cui_string("Profile"),
                                    .checked = true,
                                    .action = action,
                                    .binding = binding,
                                    .action_user = order}};
    bindings = 0;
    order_count = 0;
    cui_draw_list commands = draw(ui, &s, &e, 1, o);
    assert(bindings == 1 && order_count == 0);
    bool hint = false;
    for (size_t i = 0; i < commands.count; ++i)
        if (commands.commands[i].type == CUI_DRAW_TEXT && commands.commands[i].text.length == 6 &&
            !memcmp(commands.commands[i].text.data, "Ctrl+P", 6))
            hint = true;
    assert(hint);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

typedef struct {
    cui_context *ui;
    cui_surface_state *surface;
    unsigned cancelled;
} host;
static void cancel(void *u) {
    host *h = u;
    ++h->cancelled;
    cui_surface_request_close(h->ui, h->surface, CUI_SURFACE_CANCELLED);
}
static void dialog_frame(cui_context *ui, cui_surface_state *surface, cui_command_state *s,
                         cui_command_entry *entry, cui_command_options o, float width) {
    cui_theme t = cui_theme_light();
    assert(cui_begin_frame(ui, 600, 400, .016f));
    (void)cui_base_button(ui, 1, cui_string("Open"), false);
    cui_begin_box(ui, 1, (cui_box){.width = 60, .height = 30});
    cui_text(ui, cui_string("Open"), 14, t.text);
    cui_end_box(ui);
    if (cui_surface_begin(ui, &t, surface, cui_string("Commands"), (cui_str){0},
                          (cui_surface_options){.viewport = {0, 0, 600, 400},
                                                .width = width,
                                                .height = 300,
                                                .no_escape_dismiss = true,
                                                .hide_close = true})) {
        assert(cui_command(ui, 42, &t, s, entry, 1, o));
        cui_surface_end(ui);
    }
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void test_dialog(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    assert(ui);
    char buffer[64] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    assert(edit);
    cui_command_state s;
    cui_command_row rows[8];
    assert(cui_command_init(&s, rows, 8, edit));
    float measured_width = 0;
    cui_command_entry e = {.kind = CUI_COMMAND_ITEM,
                           .item = {.label = cui_string("Profile"),
                                    .measure = measure_width,
                                    .content_user = &measured_width}};
    cui_surface_state surface;
    cui_surface_init(&surface, 100, CUI_SURFACE_DIALOG);
    host h = {ui, &surface, 0};
    cui_command_options o = cui_command_default();
    o.on_cancel = cancel;
    o.user = &h;
    o.bordered = false;
    o.width = -1;
    dialog_frame(ui, &surface, &s, &e, o, 270);
    cui_focus(ui, 1);
    cui_surface_open(ui, &surface, 1);
    dialog_frame(ui, &surface, &s, &e, o, 270);
    cui_id row_id = cui_command_row_id(42, (cui_command_index){0, 0});
    cui_rect row = cui_bounds(ui, row_id);
    assert(row.h == 60 && row.w == measured_width);
    cui_command_focus(ui, 42, o);
    dialog_frame(ui, &surface, &s, &e, o, 420);
    row = cui_bounds(ui, row_id);
    assert(row.h == 32 && row.w == measured_width);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "pro"}));
    dialog_frame(ui, &surface, &s, &e, o, 420);
    assert(cui_edit_get_text(edit).length == 3);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE}));
    dialog_frame(ui, &surface, &s, &e, o, 420);
    assert(surface.overlay.open && h.cancelled == 0 && cui_edit_get_text(edit).length == 0 &&
           cui_event_consumed(ui, 0));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE}));
    dialog_frame(ui, &surface, &s, &e, o, 420);
    assert(surface.overlay.open && h.cancelled == 1 &&
           surface.pending_close == CUI_SURFACE_CANCELLED);
    dialog_frame(ui, &surface, &s, &e, o, 420);
    assert(!surface.overlay.open && cui_focused(ui) == 1 &&
           cui_surface_take_result(&surface) == CUI_SURFACE_CANCELLED);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

typedef struct {
    cui_theme theme;
    cui_command_state state;
    cui_command_entry entry;
    cui_command_options options;
    float sibling_width;
} composed_command;

static void composed_command_body(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    (void)frame;
    composed_command *fixture = user;
    cui_begin_box(ui, 41, (cui_box){.width = 460, .row = true, .gap = 12});
    assert(cui_command(ui, 42, &fixture->theme, &fixture->state, &fixture->entry, 1,
                       fixture->options));
    cui_begin_box(ui, 43,
                  (cui_box){.width = fixture->sibling_width,
                            .height = 20,
                            .background = fixture->theme.muted});
    cui_end_box(ui);
    cui_end_box(ui);
}

static void test_composed_dialog_narrow_row(bool sibling_sizes_palette) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[32] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_row rows[8];
    float measured_width = -1;
    composed_command fixture = {
        .theme = cui_theme_light(),
        .entry = {.kind = CUI_COMMAND_ITEM,
                  .item = {.label = cui_string("Wrapped entry"),
                           .measure = measure_width,
                           .content_user = &measured_width}},
        .options = cui_command_default(),
    };
    fixture.options.searchable = false;
    fixture.options.on_select = selection;
    fixture.options.on_confirm = confirm;
    fixture.options.user = order;
    order_count = 0;
    assert(ui && edit && cui_command_init(&fixture.state, rows, 8, edit));
    cui_surface_state surface;
    cui_surface_init(&surface, 100, CUI_SURFACE_DIALOG);
    cui_dialog_layout_v1 layout;
    assert(cui_dialog_layout_init_v1(&layout, &surface));
    cui_surface_options options = {.viewport = {0, 0, 680, 400}, .hide_close = true};
    cui_dialog_sizing_v1 sizing;
    assert(cui_dialog_sizing_default_v1(options, &sizing));
    sizing.width = 520;
    const cui_dialog_composition_v1 composition = {
        .struct_size = sizeof(cui_dialog_composition_v1),
        .version = CUI_DIALOG_COMPOSITION_VERSION_1,
        .present = 1u << CUI_DIALOG_BODY,
        .name = cui_string("Commands"),
        .slots = {[CUI_DIALOG_BODY] = {composed_command_body, &fixture}},
    };
    const cui_id row_id = cui_command_row_id(42, (cui_command_index){0, 0});
    const float widths[] = {6, 390, 6, 390};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        fixture.options.width = sibling_sizes_palette ? -1 : widths[i];
        fixture.sibling_width = sibling_sizes_palette ? 448 - widths[i] : 40;
        unsigned passes = sibling_sizes_palette ? 3 : 2;
        for (unsigned pass = 0; pass < passes; ++pass) {
            measured_width = -1;
            assert(cui_begin_frame(ui, 680, 400, .016f));
            (void)cui_base_button(ui, 1, cui_string("Open"), false);
            cui_begin_box(ui, 1, (cui_box){.width = 60, .height = 30});
            cui_end_box(ui);
            if (!i && !pass)
                assert(cui_dialog_open_v1(ui, &layout, 1));
            const cui_dialog_submit_result result =
                cui_dialog_compose_v1(ui, &fixture.theme, &layout, options, &sizing, &composition);
            assert(result.valid && result.submitted);
            (void)cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK && surface.overlay.open);
            assert(cui_bounds(ui, 42).w == widths[i] &&
                   cui_bounds(ui, 43).w == fixture.sibling_width);
            assert(order_count == 0);
            if (sibling_sizes_palette && pass == 0) {
                assert(cui_get_redraw_schedule(ui).immediate);
                continue;
            }
            const cui_rect row = cui_bounds(ui, row_id);
            if (pass + 1 == passes)
                assert(!cui_get_redraw_schedule(ui).immediate);
            assert(row.w == measured_width);
            if (widths[i] == 6) {
                assert(!row.w && rows[0].height == 60);
            } else {
                const cui_semantic *item = semantic(ui, row_id);
                assert(row.w > 300 && row.h == 32 && item && item->role == CUI_ROLE_OPTION);
            }
        }
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static cui_background command_solid(float red) {
    cui_background brush;
    assert(cui_background_make_solid((cui_background_color){red, 0, 0, 1}, &brush));
    return brush;
}

static bool same_rect(cui_rect a, cui_rect b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

static const cui_background_draw_v2 *command_fill(cui_draw_list_v2 list, cui_rect bounds) {
    for (size_t i = 0; i < list.count; i++) {
        const cui_draw_command_v2 *cmd = &list.commands[i];
        if (cmd->kind == CUI_DRAW_V2_BACKGROUND &&
            same_rect(cmd->payload.background.bounds, bounds))
            return &cmd->payload.background;
    }
    return NULL;
}

static void replace_result_brush(cui_context *ui, const cui_theme *theme,
                                 const cui_command_state *state, void *user) {
    (void)ui;
    (void)theme;
    (void)state;
    *(cui_background *)user = command_solid(.875f);
}

static void count_painted_activation(void *user, const cui_command_activation *event) {
    unsigned *count = user;
    assert(event->value.section == 0 && event->value.row == 1);
    ++*count;
}

static const cui_draw_command *find_surface_border(cui_draw_list list, cui_rect bounds,
                                                   unsigned red) {
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *cmd = &list.commands[i];
        if (cmd->type == CUI_DRAW_BORDER && same_rect(cmd->bounds, bounds) && cmd->color.r == red)
            return cmd;
    }
    return NULL;
}

static void replace_search_surface(cui_context *ui, const cui_theme *theme,
                                   const cui_command_state *state, void *user) {
    (void)ui;
    (void)theme;
    (void)state;
    cui_command_surfaces_v1 *style = user;
    style->search.border.r = 255;
}

static void test_command_surface_parts(cui_context *ui, const cui_theme *theme,
                                       cui_command_state *state, const cui_command_entry *entries,
                                       const cui_frame_v2_options *frame) {
    cui_command_options options = cui_command_default();
    options.width = 280;
    options.bordered = false;
    const cui_command_event_handler handler = {0};
    const cui_id query = cui_command_input_id(42);
    const cui_id search = cui_command_search_surface_id(42);
    const cui_id list_id = cui_command_list_id(42);
    const cui_id first = cui_command_row_id(42, (cui_command_index){0, 0});
    const cui_background normal = command_solid(.125f), focused = command_solid(.375f);
    const cui_background disabled = command_solid(.625f);
    cui_command_surfaces_v1 styles = {
        .frame = {.fields = CUI_COMMAND_STYLE_BORDER_V1 | CUI_COMMAND_STYLE_CORNERS_V1,
                  .border = {41, 12, 24, 255},
                  .border_widths = {4.75f, 9.5f, 3, 5},
                  .corners = {11, 0, 7, 9}},
        .search = {.fields = CUI_COMMAND_STYLE_BACKGROUND_V1 | CUI_COMMAND_STYLE_BORDER_V1,
                   .background = {43, 26, 9, 255},
                   .border = {42, 18, 30, 255},
                   .border_widths = {.bottom = 3}},
        .result = {.fields = CUI_COMMAND_STYLE_BORDER_V1 | CUI_COMMAND_STYLE_CORNERS_V1,
                   .border = {44, 18, 30, 255},
                   .border_widths = {.left = 2},
                   .corners = {0, 4, 5, 6}},
        .search_normal = &normal,
        .search_focused = &focused,
        .search_disabled = &disabled};
    options.header = replace_search_surface;
    options.header_user = &styles;
    cui_focus(ui, 0);
    assert(cui_begin_frame(ui, 500, 400, 0));
    cui_command_surface_status_v1 status;
    assert(cui_command_with_surfaces_v1(ui, 42, theme, state, entries, 3, options, handler, NULL,
                                        &styles, &status)
               .control);
    cui_draw_list list = cui_end_frame(ui);
    const cui_rect palette = cui_bounds(ui, 42);
    const cui_rect query_bar = cui_bounds(ui, search);
    const cui_rect results = cui_bounds(ui, list_id);
    assert(cui_last_error(ui) == CUI_OK && !status.rejected_parts && styles.search.border.r == 255);
    assert(query_bar.x - palette.x == 4 && query_bar.y - palette.y == 3 &&
           fabsf(query_bar.w - 267) < .01f && fabsf(results.w - query_bar.w) < .01f);
    assert(cui_bounds(ui, query).x >= query_bar.x && !semantic(ui, search));
    const cui_draw_command *paint = find_surface_border(list, palette, 41);
    assert(paint && paint->border_edges.left == 4 && paint->border_edges.right == 9 &&
           paint->corner_radii.top_left == 11 && paint->corner_radii.top_right == 0);
    assert(find_surface_border(list, query_bar, 42));
    paint = find_surface_border(list, cui_bounds(ui, first), 44);
    assert(paint && paint->border_edges.left == 2 && paint->corner_radii.bottom_left == 5);
    bool solid_search = false;
    for (size_t i = 0; i < list.count; ++i)
        solid_search |= list.commands[i].type == CUI_DRAW_RECT && list.commands[i].color.r == 43 &&
                        same_rect(list.commands[i].bounds, query_bar);
    assert(solid_search);

    options.header = NULL;
    styles.result.corners.top_left = NAN;
    for (unsigned phase = 0; phase <= 2; ++phase) {
        if (phase == 1)
            cui_command_focus(ui, 42, options);
        options.disabled = phase == 2;
        cui_draw_list_v2 v2;
        assert(cui_begin_frame_v2(ui, 500, 400, 0, frame));
        assert(cui_command_with_surfaces_v1(ui, 42, theme, state, entries, 3, options, handler,
                                            NULL, &styles, &status)
                   .control);
        assert(status.rejected_parts == (1u << CUI_COMMAND_PART_RESULT_V1) &&
               !status.search_rejected_phases);
        assert(cui_end_frame_v2(ui, &v2));
        const cui_background_draw_v2 *brush = command_fill(v2, query_bar);
        assert(brush && brush->brush.solid.r == .125f + phase * .25f);
    }

    options.disabled = false;
    options.searchable = false;
    styles.frame.border_widths = (cui_border_edges){0};
    cui_draw_list_v2 v2;
    assert(cui_begin_frame_v2(ui, 500, 400, 0, frame));
    assert(cui_command_with_surfaces_v1(ui, 42, theme, state, entries, 3, options, handler, NULL,
                                        &styles, &status)
               .control);
    assert(cui_end_frame_v2(ui, &v2) && !cui_bounds(ui, search).h && !semantic(ui, query));
    assert(fabsf(cui_bounds(ui, list_id).w - options.width) < .01f);
    for (size_t i = 0; i < v2.count; ++i)
        assert(v2.commands[i].kind != CUI_DRAW_V2_BACKGROUND);

    options.searchable = true;
    options.width = 10;
    styles.frame.border_widths = (cui_border_edges){5, 5, 1, 1};
    assert(cui_begin_frame(ui, 500, 400, 0));
    assert(cui_command_with_surfaces_v1(ui, 42, theme, state, entries, 3, options, handler, NULL,
                                        &styles, NULL)
               .control);
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    assert(cui_bounds(ui, first).w == 0);
}

static void change_title_stops(cui_context *ui, const cui_theme *theme,
                               const cui_command_state *state, void *user) {
    (void)ui;
    (void)theme;
    (void)state;
    cui_text_gradient_stop *stops = user;
    stops[0].color.r = 0;
}

static void test_command_title_paint(void) {
    const cui_command_entry entries[] = {
        {.item = {.label = cui_string("Open")}},
        {.item = {.label = cui_string("Publish detailed release notes for the workspace")}},
        {.item = {.label = cui_string("Offline"), .disabled = true}},
    };
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[64] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[8];
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    const cui_theme theme = cui_theme_light();
    cui_command_options options = cui_command_default();
    options.width = 166;
    options.searchable = false;
    const cui_text_defaults_v2 scope = {.fields = CUI_TEXT_DEFAULT_LINE_HEIGHT, .line_height = 37};
    (void)draw_scoped_command(ui, &theme, &state, entries, 3, options, scope);
    const cui_id second = cui_command_row_id(42, (cui_command_index){0, 1});
    const cui_rect geometry = cui_bounds(ui, second);
    const cui_color selected = {34, 53, 83, 255}, disabled = {96, 105, 118, 255};
    cui_text_gradient_stop stops[] = {{0, {239, 30, 91, 255}}, {1, {26, 92, 244, 255}}};
    const cui_text_paint paints[] = {
        {.kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1, .y1 = 1, .stops = stops, .stop_count = 2},
        {.color = selected},
        {.color = disabled},
    };
    cui_command_surfaces_v2 style = {
        .result_text = &paints[0],
        .result_selected_text = &paints[1],
        .result_disabled_text = &paints[2],
    };
    const cui_command_event_handler no_handlers = {0};
    options.header = change_title_stops;
    options.header_user = stops;
    cui_command_surface_status_v2 status;
    assert(cui_begin_frame(ui, 500, 400, .016f));
    cui_begin_box(ui, 55, (cui_box){.width = 470});
    assert(cui_set_text_defaults_v2(ui, scope));
    assert(cui_command_with_surfaces_v2(ui, 42, &theme, &state, entries, 3, options, no_handlers,
                                        NULL, &style, &status)
               .control);
    cui_end_box(ui);
    const cui_draw_list list = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && !status.rejected_text_phases);
    assert(same_rect(geometry, cui_bounds(ui, second)));
    const cui_semantic *item = semantic(ui, second);
    assert(item && item->role == CUI_ROLE_OPTION &&
           item->name.length == entries[1].item.label.length);
    assert(!memcmp(item->name.data, entries[1].item.label.data, item->name.length));
    check_command_text(list, "Open", 14, selected);
    check_command_text(list, "Offline", 14, disabled);
    const cui_draw_command *prefix = NULL, *ellipsis = NULL;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *command = &list.commands[i];
        if (command->type != CUI_DRAW_TEXT || command->text_paint.kind != CUI_TEXT_PAINT_LINEAR)
            continue;
        if (command->text.length == 3 && !memcmp(command->text.data, "\xe2\x80\xa6", 3))
            ellipsis = command;
        else
            prefix = command;
        assert(command->text_paint.stops[0].color.r == 239);
    }
    assert(stops[0].color.r == 0 && prefix && ellipsis);
    assert(prefix->text_paint.x0 == prefix->bounds.x &&
           prefix->text_paint.x0 == ellipsis->text_paint.x0 &&
           prefix->text_paint.x1 == ellipsis->text_paint.x1 &&
           ellipsis->text_paint.x1 == ellipsis->bounds.x + ellipsis->bounds.w);
    const float line_top = geometry.y + (geometry.h - scope.line_height) * .5f;
    const float natural =
        cui_measure_text_ex(ui, entries[1].item.label, prefix->font_size, prefix->text_style)
            .height;
    assert(fabsf(prefix->bounds.y - (line_top + (scope.line_height - natural) * .5f)) < .01f);
    assert(prefix->bounds.y == ellipsis->bounds.y);
    assert(prefix->text_paint.y0 == ellipsis->text_paint.y0 &&
           prefix->text_paint.y1 == ellipsis->text_paint.y1 &&
           fabsf(prefix->text_paint.y0 - line_top) < .01f &&
           fabsf(prefix->text_paint.y1 - (line_top + scope.line_height)) < .01f);

    cui_text_paint invalid = paints[0];
    invalid.x1 = 0;
    invalid.y1 = 0;
    style.result_text = &invalid;
    options.header = NULL;
    assert(cui_queue_accessibility_action(ui, second, CUI_ACCESSIBILITY_ACTIVATE));
    unsigned activations = 0;
    assert(cui_begin_frame(ui, 500, 400, .016f));
    cui_begin_box(ui, 55, (cui_box){.width = 470});
    assert(cui_set_text_defaults_v2(ui, scope));
    const cui_command_event_result result = cui_command_with_surfaces_v2(
        ui, 42, &theme, &state, entries, 3, options,
        (cui_command_event_handler){.on_activate = count_painted_activation, .user = &activations},
        NULL, &style, &status);
    assert(result.control && result.activation_count == 1 && activations == 1);
    assert(status.rejected_text_phases == (1u << CUI_COMMAND_RESULT_TEXT_NORMAL));
    cui_end_box(ui);
    assert(cui_end_frame(ui).count && cui_last_error(ui) == CUI_OK);
    assert(same_rect(geometry, cui_bounds(ui, second)));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void replace_command_type(cui_context *ui, const cui_theme *theme,
                                 const cui_command_state *state, void *user) {
    (void)ui;
    (void)theme;
    (void)state;
    cui_command_surfaces_v3 *style = user;
    style->typography.parts[CUI_COMMAND_TEXT_RESULT_V1].font_size = 5;
}

static void test_command_text_parts(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    char buffer[64] = "search";
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_row rows[8];
    cui_command_state state;
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    const cui_theme theme = cui_theme_light();
    const cui_command_item group[] = {{.label = CUI_STR("Grouped")}};
    const cui_command_entry entries[] = {
        {.item = {.label = CUI_STR("First")}},
        {.item = {.label = CUI_STR("Second")}},
        {.kind = CUI_COMMAND_GROUP,
         .heading = CUI_STR("Workspace"),
         .items = group,
         .item_count = 1},
    };
    cui_command_options options = cui_command_default();
    options.filterable = false;
    options.max_height = 270;
    options.width = 230;
    const uint32_t metrics = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT;
    const cui_color tint = {37, 94, 123, 255};
    const cui_text_defaults_v2 inherited = {.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                      CUI_TEXT_DEFAULT_FAMILY,
                                            .font_size = 13,
                                            .style.family = 3};
    cui_command_surfaces_v3 style = {
        .typography.parts = {
            [CUI_COMMAND_TEXT_SEARCH_V1] = {.fields = metrics, .font_size = 18, .line_height = 32},
            [CUI_COMMAND_TEXT_RESULT_V1] = {.fields = metrics | CUI_TEXT_DEFAULT_FAMILY |
                                                      CUI_TEXT_DEFAULT_COLOR,
                                            .font_size = 24,
                                            .line_height = 44,
                                            .color = tint},
            [CUI_COMMAND_TEXT_GROUP_V1] = {.fields = metrics | CUI_TEXT_DEFAULT_COLOR,
                                           .font_size = 16,
                                           .line_height = 29,
                                           .color = tint},
            [CUI_COMMAND_TEXT_EMPTY_V1] = {.fields = metrics | CUI_TEXT_DEFAULT_COLOR,
                                           .font_size = 17,
                                           .line_height = 35,
                                           .color = tint},
        }};
    const cui_text_paint selected_paint = {.color = {123, 48, 74, 255}};
    style.surfaces.result_selected_text = &selected_paint;
    options.header = replace_command_type;
    options.header_user = &style;
    cui_command_surface_status_v3 status;
    cui_command_focus(ui, 42, options);
    assert(cui_begin_frame(ui, 500, 400, .016f));
    cui_begin_box(ui, 55, (cui_box){.width = 470});
    assert(cui_set_text_defaults_v2(ui, inherited));
    assert(cui_command_with_surfaces_v3(ui, 42, &theme, &state, entries, 3, options,
                                        (cui_command_event_handler){0}, NULL, &style, &status)
               .control);
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    assert(!status.rejected_text_parts && cui_last_error(ui) == CUI_OK);
    const cui_draw_command *search = check_command_text(list, "search", 18, theme.text);
    const cui_draw_command *title = check_command_text(list, "Second", 24, tint);
    check_command_text(list, "First", 24, selected_paint.color);
    const cui_draw_command *heading = check_command_text(list, "Workspace", 16, tint);
    assert(search->text_style.family == 3 && title->text_style.family == 0 &&
           heading->text_style.family == 3);
    assert(search->bounds.h == 32 && title->bounds.h == 44 && heading->bounds.h == 29);
    assert(style.typography.parts[CUI_COMMAND_TEXT_RESULT_V1].font_size == 5);
    assert(cui_focused(ui) == cui_command_input_id(42));
    const cui_id second = cui_command_row_id(42, (cui_command_index){0, 1});
    assert(cui_bounds(ui, second).h == 56);

    options.header = NULL;
    options.width = 187;
    style.typography.parts[CUI_COMMAND_TEXT_RESULT_V1].font_size = 0;
    style.typography.parts[CUI_COMMAND_TEXT_GROUP_V1].line_height = -1;
    unsigned activations = 0;
    assert(cui_queue_accessibility_action(ui, second, CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_begin_frame(ui, 500, 400, .016f));
    cui_begin_box(ui, 55, (cui_box){.width = 470});
    assert(cui_set_text_defaults_v2(ui, inherited));
    const cui_command_event_result result = cui_command_with_surfaces_v3(
        ui, 42, &theme, &state, entries, 3, options,
        (cui_command_event_handler){.on_activate = count_painted_activation, .user = &activations},
        NULL, &style, &status);
    assert(result.control && result.activation_count == 1 && activations == 1);
    cui_end_box(ui);
    list = cui_end_frame(ui);
    assert(status.rejected_text_parts == (1u << CUI_COMMAND_TEXT_GROUP_V1));
    check_command_text(list, "Second", 14, tint);
    check_command_text(list, "Workspace", 13, theme.muted);
    cui_command_index selected;
    assert(cui_command_selected(&state, &selected) && selected.section == 0 && selected.row == 1);
    assert(cui_focused(ui) == cui_command_input_id(42));
    assert(cui_bounds(ui, second).h == 56);

    options.empty_message = cui_string("Find another workspace or enter a different command");
    const cui_id results = cui_command_list_id(42);
    float heights[2];
    for (size_t i = 0; i < 2; ++i) {
        options.width = i ? 142 : 390;
        assert(cui_begin_frame(ui, 500, 400, .016f));
        assert(cui_command_with_surfaces_v3(ui, 42, &theme, &state, NULL, 0, options,
                                            (cui_command_event_handler){0}, NULL, &style, &status)
                   .control);
        list = cui_end_frame(ui);
        const cui_rect viewport = cui_bounds(ui, results);
        heights[i] = viewport.h;
        bool found = false;
        for (size_t j = 0; j < list.count; ++j) {
            const cui_draw_command *draw = &list.commands[j];
            if (draw->type == CUI_DRAW_TEXT && draw->font_size == 17) {
                assert(draw->bounds.h == 35 && draw->color.b == tint.b);
                const float natural =
                    cui_measure_text_ex(ui, draw->text, draw->font_size, draw->text_style).height;
                assert(draw->bounds.y >= viewport.y &&
                       draw->bounds.y + natural <= viewport.y + viewport.h + .01f);
                found = true;
            }
        }
        assert(found && cui_last_error(ui) == CUI_OK);
    }
    assert(heights[1] > heights[0]);
    assert(cui_focused(ui) == cui_command_input_id(42));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void test_command_backgrounds(void) {
    const cui_command_entry entries[] = {
        {.item = {.label = cui_string("One")}},
        {.item = {.label = cui_string("Two")}},
        {.item = {.label = cui_string("Unavailable"), .disabled = true}},
    };
    cui_context *ui = cui_create((cui_config){.max_elements = 256});
    char buffer[64] = {0};
    cui_edit *edit = editor(buffer, sizeof buffer);
    cui_command_state state;
    cui_command_row rows[8];
    assert(ui && edit && cui_command_init(&state, rows, 8, edit));
    cui_command_options options = cui_command_default();
    const cui_theme theme = cui_theme_light();
    cui_background shell;
    assert(cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
                                      (cui_background_stop){{.125f, 0, 0, 1}, 0},
                                      (cui_background_stop){{.625f, 0, 0, 1}, 1}, &shell));
    cui_background normal = command_solid(.25f), selected = command_solid(.5f);
    cui_background disabled = command_solid(.75f), invalid = command_solid(.125f);
    invalid.solid.r = 2;
    const cui_id first = cui_command_row_id(42, (cui_command_index){0, 0});
    const cui_id second = cui_command_row_id(42, (cui_command_index){0, 1});
    const cui_id third = cui_command_row_id(42, (cui_command_index){0, 2});
    (void)draw(ui, &state, entries, 3, options);
    const cui_rect row = cui_bounds(ui, second);
    const cui_rect selected_row = cui_bounds(ui, first);
    const cui_rect third_row = cui_bounds(ui, third);
    const cui_rect frame_bounds = cui_bounds(ui, 42);
    options.header = replace_result_brush;
    options.header_user = &normal;
    cui_command_backgrounds brushes = {&shell, &invalid, &normal, &selected, &disabled};
    const cui_frame_v2_options frame = {
        .size = sizeof frame,
        .support = {.size = sizeof(cui_draw_v2_support),
                    .abi_version = CUI_DRAW_ABI_V2,
                    .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1,
                    .features = CUI_DRAW_V2_FEATURE_BACKGROUNDS,
                    .max_commands = 256,
                    .max_backgrounds = 8,
                    .max_pixels = 1024 * 1024,
                    .max_pixels_per_background = 1024 * 1024,
                    .cpu_bytes = 4 * 1024 * 1024,
                    .texture_bytes = 4 * 1024 * 1024,
                    .transfer_bytes = 4 * 1024 * 1024,
                    .metadata_bytes = 8192},
        .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS};
    cui_draw_list_v2 list;
    cui_command_background_status status;
    assert(cui_begin_frame_v2(ui, 500, 400, .016f, &frame));
    cui_command_event_result result =
        cui_command_with_backgrounds_v1(ui, 42, &theme, &state, entries, 3, options,
                                        (cui_command_event_handler){0}, NULL, brushes, &status);
    assert(result.control && !result.activation_count && !status.result_rejected_phases &&
           status.frame_rejected_phases == (1u << CUI_STATE_BACKGROUND_DISABLED));
    assert(cui_end_frame_v2(ui, &list));
    const cui_background_draw_v2 *paint = command_fill(list, frame_bounds);
    assert(paint && paint->brush.kind == CUI_BACKGROUND_LINEAR &&
           paint->brush.stops[1].color.r == .625f);
    paint = command_fill(list, selected_row);
    assert(paint && paint->brush.solid.r == .5f);
    paint = command_fill(list, row);
    assert(paint && paint->brush.solid.r == .25f && normal.solid.r == .875f);
    paint = command_fill(list, third_row);
    assert(paint && paint->brush.solid.r == .75f);

    brushes.result_selected = NULL;
    options.header = NULL;
    assert(cui_begin_frame_v2(ui, 500, 400, .016f, &frame));
    assert(cui_command_with_backgrounds_v1(ui, 42, &theme, &state, entries, 3, options,
                                           (cui_command_event_handler){0}, NULL, brushes, NULL)
               .control);
    assert(cui_end_frame_v2(ui, &list) && !command_fill(list, selected_row));
    bool theme_accent = false;
    for (size_t i = 0; i < list.count; i++) {
        const cui_draw_command_v2 *cmd = &list.commands[i];
        if (cmd->kind == CUI_DRAW_RECT && same_rect(cmd->payload.legacy.bounds, selected_row)) {
            cui_color color = cmd->payload.legacy.color;
            theme_accent = color.r == theme.accent.r && color.g == theme.accent.g &&
                           color.b == theme.accent.b && color.a == theme.accent.a;
        }
    }
    assert(theme_accent && cui_queue_accessibility_action(ui, second, CUI_ACCESSIBILITY_ACTIVATE));

    unsigned activations = 0;
    assert(cui_begin_frame_v2(ui, 500, 400, .016f, &frame));
    result = cui_command_with_backgrounds_v1(
        ui, 42, &theme, &state, entries, 3, options,
        (cui_command_event_handler){.on_activate = count_painted_activation, .user = &activations},
        NULL, brushes, NULL);
    assert(result.control && result.activation_count == 1 && activations == 1);
    assert(cui_end_frame_v2(ui, &list) && same_rect(cui_bounds(ui, second), row));
    options.disabled = true;
    brushes.frame_disabled = &disabled;
    assert(cui_begin_frame_v2(ui, 500, 400, .016f, &frame));
    assert(cui_command_with_backgrounds_v1(ui, 42, &theme, &state, entries, 3, options,
                                           (cui_command_event_handler){0}, NULL, brushes, NULL)
               .control);
    assert(cui_end_frame_v2(ui, &list));
    paint = command_fill(list, frame_bounds);
    assert(paint && paint->brush.solid.r == .75f);
    paint = command_fill(list, row);
    assert(paint && paint->brush.solid.r == .75f);
    assert(cui_last_error(ui) == CUI_OK);

    brushes.frame_disabled = &invalid;
    assert(cui_begin_frame(ui, 500, 400, .016f));
    assert(cui_command_with_backgrounds_v1(ui, 42, &theme, &state, entries, 3, options,
                                           (cui_command_event_handler){0}, NULL, brushes, &status)
               .control);
    assert(cui_end_frame(ui).count && !status.frame_rejected_phases &&
           !status.result_rejected_phases && cui_last_error(ui) == CUI_OK);
    test_command_surface_parts(ui, &theme, &state, entries, &frame);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

#endif
int main(void) {
    test_unicode_filter();
    test_model();
#ifndef CUI_COMMAND_BASE_ONLY
    test_separator_before_heading();
    test_render();
    test_virtual_geometry();
    test_panel_width();
    test_inherited_text_defaults();
    test_inherited_font_style();
    test_builtin_labels_fit_after_sibling_resize();
    test_grow_panel_width();
    test_accessibility_reveal_results(290);
    test_accessibility_reveal_results(-1);
    test_grow_custom_measure();
    test_responsive_panes_measure_current_width();
    test_short_custom_row_matches_measurement();
    test_custom_height_reflow_keeps_visible_selection();
    test_custom_height_with_later_sibling(false);
    test_custom_height_with_later_sibling(true);
    test_custom_height_with_collapsing_sibling(false);
    test_custom_height_with_collapsing_sibling(true);
    test_dialog();
    test_composed_dialog_narrow_row(false);
    test_composed_dialog_narrow_row(true);
    test_slots_and_loading();
    test_command_backgrounds();
    test_command_title_paint();
    test_command_text_parts();
#endif
    return 0;
}
