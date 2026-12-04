/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "../../src/core/cui_ordered_input_internal.h"
#include "cui/cui_accessibility.h"
#include "cui/cui_base_slider_model.h"
#ifdef CUI_A11Y_TEST_CHOICES
#include "cui/cui_choice.h"
#include "cui/cui_command_events.h"
#include "cui/cui_components.h"
#include "cui/cui_hover_card_extended.h"
#include "cui/cui_numeric_selection_events.h"
#include "cui/cui_picker.h"
#include "cui/cui_resizable.h"
#include "cui/cui_surface.h"
#include "cui/cui_time_field_v1.h"
#endif
#include "cui/cui_sdl3.h"
#include "cui_accessibility_test.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <atspi/atspi.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <threads.h>
#include <time.h>
#include <unistd.h>
enum { WINDOW_WIDTH = 320, WINDOW_HEIGHT = 360 };
typedef struct {
    unsigned clicks, modal_clicks;
    bool checked;
    cui_id focus;
    size_t pending;
    unsigned slider_requests;
    double slider_value, slider_request;
#ifdef CUI_A11Y_TEST_CHOICES
    cui_id selected_option, menu_command, selected_tab, selected_suggestion;
    cui_component_event_source command_source;
    unsigned commands, primary_actions, palette_activations, selected_date_day, rating_changes;
    float rating, divider_position, sheet_size;
    unsigned divider_changes, divider_commits;
    unsigned departure_changes, departure_minute;
#endif
} report;
typedef struct {
    thrd_t ui_thread;
    atomic_uint calls;
} wake_probe;
static void wake(void *opaque) {
    wake_probe *p = opaque;
    assert(!thrd_equal(p->ui_thread, thrd_current()));
    atomic_fetch_add(&p->calls, 1);
}
static void sleep_ms(unsigned ms) {
    struct timespec t = {ms / 1000, (long)(ms % 1000) * 1000000};
    nanosleep(&t, NULL);
}
static void node(cui_context *ui, cui_id id, cui_role role, const char *name, cui_rect bounds,
                 bool disabled, bool *checked, unsigned *clicks) {
    cui_begin_absolute_box(ui, id, (cui_box){0}, bounds);
    cui_interaction s =
        cui_interact(ui, id, role, cui_string(name), disabled, checked ? *checked : false, 0);
    if (s.activated) {
        if (checked)
            *checked = !*checked;
        if (clicks)
            ++*clicks;
    }
    if (checked)
        cui_update_semantic(ui, id, *checked, 0);
    cui_end_box(ui);
}
enum { DIALOG = 800, DIALOG_ACTION, NESTED_DIALOG, NESTED_ACTION };
static void render_dialogs(cui_context *ui, char mode, report *state) {
    if (mode == 'C')
        return;
    assert(cui_begin_focus_scope(ui, DIALOG, mode != 'S'));
    node(ui, DIALOG, CUI_ROLE_DIALOG, "Native dialog", (cui_rect){10, 10, 300, 200}, false, NULL,
         NULL);
    node(ui, DIALOG_ACTION, CUI_ROLE_BUTTON, "Dialog action", (cui_rect){30, 45, 100, 30}, false,
         NULL, &state->modal_clicks);
    cui_set_semantic_details(ui, DIALOG_ACTION, (cui_semantic_details){.parent = DIALOG});
    if (mode == 'N' || mode == 'P') {
        assert(cui_begin_focus_scope(ui, NESTED_DIALOG, true));
        cui_begin_portal(ui, NESTED_DIALOG, (cui_box){0}, (cui_rect){20, 60, 230, 140}, 3);
        if (mode == 'P') {
            cui_interact(ui, NESTED_DIALOG, CUI_ROLE_MENU, cui_string("Dialog commands"), false,
                         false, 0);
            cui_set_semantic_details(ui, NESTED_DIALOG, (cui_semantic_details){.parent = DIALOG});
        } else {
            cui_interact(ui, NESTED_DIALOG, CUI_ROLE_ALERTDIALOG, cui_string("Native nested alert"),
                         false, false, 0);
            node(ui, NESTED_ACTION, CUI_ROLE_BUTTON, "Nested action", (cui_rect){30, 35, 130, 30},
                 false, NULL, &state->modal_clicks);
            /* An explicit parent behind the modal must not expose the old dialog
             * or orphan this control outside the active dialog. */
            cui_set_semantic_details(ui, NESTED_ACTION, (cui_semantic_details){.parent = DIALOG});
        }
        cui_end_box(ui);
        cui_end_focus_scope(ui);
    }
    cui_end_focus_scope(ui);
}
static void slider_update(void *opaque, const cui_slider_model_request_v1 *event) {
    report *state = opaque;
    assert(event->input.accessibility_action == CUI_ACCESSIBILITY_SET_VALUE);
    if (event->phase != CUI_SLIDER_MODEL_UPDATE)
        return;
    ++state->slider_requests;
    state->slider_request = event->input.accessibility_value;
    if (event->requested.end != 50) /* Application rejects one value. */
        state->slider_value = event->requested.end;
}
enum { DEPARTURE = 47, DEPARTURE_MINUTE = 48, DEPARTURE_HOUR = 49 };
enum { SINGLE_TEXT = 460, MULTI_TEXT = 461 };
static void render_text_fixture(cui_context *ui, char mode) {
    char single[] = "A👩‍💻é";
    char multi[] = "first\r\né\n";
    const cui_str single_value = cui_string(single);
    node(ui, SINGLE_TEXT, CUI_ROLE_TEXTBOX, "Native single line", (cui_rect){155, 165, 140, 24},
         mode == 'x', NULL, NULL);
    node(ui, MULTI_TEXT, CUI_ROLE_TEXTBOX, "Native multiline", (cui_rect){155, 195, 140, 30}, false,
         NULL, NULL);
    cui_set_semantic_details(ui, MULTI_TEXT, (cui_semantic_details){.multiline = true});
    if (mode != 'x' && cui_focused(ui) == SINGLE_TEXT) {
        const cui_text_input_config config =
            mode == 's' ? (cui_text_input_config){CUI_TEXT_INPUT_PASSWORD_VISIBLE,
                                                  CUI_TEXT_INPUT_PURPOSE_PASSWORD}
                        : (cui_text_input_config){0};
        assert(cui_set_text_input_config(ui, SINGLE_TEXT, config));
        if (mode == 'l' || mode == 'v') {
            char long_value[4097];
            memset(long_value, 'a', sizeof long_value);
            size_t length = sizeof long_value;
            if (mode == 'v') {
                /* A valid extended grapheme whose byte length exceeds AccessKit's uint8_t. */
                length = 257;
                for (size_t i = 1; i < length; i += 2) {
                    long_value[i] = (char)0xcc;
                    long_value[i + 1] = (char)0x81;
                }
            }
            assert(cui_publish_text_input_value_v1(
                ui, SINGLE_TEXT, (cui_text_input_value_v1){{long_value, length}, length, length}));
            return;
        }
        const size_t anchor = mode == 't' ? single_value.length : 12;
        const size_t cursor = mode == 't' ? anchor : mode == 'j' ? 5 : 1;
        assert(cui_publish_text_input_value_v1(
                   ui, SINGLE_TEXT, (cui_text_input_value_v1){single_value, anchor, cursor}) ==
               (mode != 's'));
    } else if (cui_focused(ui) == MULTI_TEXT) {
        const cui_str value = mode == 'e' ? cui_string("") : cui_string(multi);
        const size_t cursor = mode == 'e' ? 0 : mode == 't' ? 5 : 7;
        assert(cui_set_text_input_config(ui, MULTI_TEXT, (cui_text_input_config){0}));
        assert(cui_publish_text_input_value_v1(
            ui, MULTI_TEXT, (cui_text_input_value_v1){value, value.length, cursor}));
    }
    memset(single, 'x', sizeof single);
    memset(multi, 'x', sizeof multi);
}
#ifndef CUI_A11Y_TEST_CHOICES
static cui_core_ordered_result time_step(void *user, const cui_event *event, cui_id target) {
    (void)user;
    (void)event;
    (void)target;
    return (cui_core_ordered_result){0};
}
static bool time_focus_child(void *user, cui_id child) {
    if (child != DEPARTURE_MINUTE && child != DEPARTURE_HOUR)
        return false;
    *(cui_id *)user = child;
    return true;
}
#else
static void departure_changed(void *user, const cui_time_change *event) {
    report *state = user;
    assert(event->event.target == DEPARTURE);
    state->departure_changes++;
    state->departure_minute = event->value.minute;
}
enum {
    SELECT = 50,
    OPTION_FIRST,
    OPTION_SECOND,
    MENU,
    COMMAND_FIRST,
    COMMAND_SECOND,
    COMMAND_DISABLED,
    DROPDOWN,
    DROPDOWN_ACTION,
    DROPDOWN_TRIGGER,
    DROPDOWN_COMMAND,
    TABS,
    TAB_FIRST,
    TAB_SECOND,
    PALETTE,
    COMBOBOX,
    SUGGESTION_FIRST,
    SUGGESTION_SECOND,
    OPTION_THIRD,
    OPTION_FOURTH,
    OPTION_FIFTH
};
typedef struct {
    cui_choice_popup select, menu, combo;
    cui_menu_tree_state dropdown;
    cui_tab_scroll_state tabs_scroll;
    cui_id menu_action, dropdown_action;
    cui_edit *combo_query;
} choice_controls;

static void record_command(void *user, const cui_menu_command *command) {
    report *state = user;
    state->commands++;
    state->menu_command = command->command;
    state->command_source = command->event.source;
    assert(command->event.flags & CUI_COMPONENT_EVENT_HAS_SOURCE);
}

static void rating_changed(void *user, const cui_rating_change_event *event) {
    report *state = user;
    assert(event->after == state->rating && event->maximum == 5);
    state->rating_changes++;
}

static void render_rating(cui_context *ui, report *state, bool readonly) {
    const cui_theme theme = cui_theme_light();
    cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){15, 300, 285, 55});
    cui_rating_events(ui, 478, &theme, cui_string("Native experience rating"), &state->rating,
                      (cui_rating_options){.half_steps = true, .readonly = readonly},
                      (cui_rating_event_handler){rating_changed, state});
    cui_end_box(ui);
}

static void divider_changed(void *user, const cui_resize_event *event) {
    report *state = user;
    assert(event->metadata.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY &&
           !event->has_pointer && event->key == CUI_KEY_NONE);
    if (event->metadata.kind == CUI_COMPONENT_EVENT_CHANGE)
        state->divider_changes++;
    else {
        assert(event->metadata.kind == CUI_COMPONENT_EVENT_COMMIT);
        state->divider_commits++;
        state->divider_position = (float)event->position;
    }
}

static void render_divider(cui_context *ui, cui_resizable_state *split, report *state,
                           bool disabled) {
    const cui_theme theme = cui_theme_light();
    const cui_resizable_panel panes[] = {
        {.id = 480, .has_initial_size = true, .initial_size = 130},
        {.id = 481, .has_initial_size = true, .initial_size = 100},
        {.id = 482,
         .accessibility_label = {"Native details pane", 19},
         .custom_range = true,
         .minimum = 50,
         .maximum = 160},
    };
    cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){10, 318, 300, 36});
    assert(cui_resizable_observe(
               ui, 483, &theme, split, panes, 3,
               (cui_resizable_options){.extent = 300, .cross_size = 36, .disabled = disabled},
               (cui_resize_handler){divider_changed, state}) == CUI_RESIZABLE_OK);
    cui_end_box(ui);
}

static void render_sheet(cui_context *ui, cui_surface_state *sheet, report *state, bool fixed) {
    cui_theme theme = cui_theme_light();
    theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
    const cui_surface_options options = {.viewport = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT},
                                         .width = 160,
                                         .hide_close = true,
                                         .sheet_minimum = 120,
                                         .sheet_maximum = fixed ? 120 : 240};
    if (!sheet->overlay.open)
        cui_surface_open(ui, sheet, 0);
    if (cui_sheet_present_nonmodal_v1(ui, &theme, sheet, cui_string("Native inspector"),
                                      (cui_str){0}, options, (cui_sheet_presentation_v1){0})) {
        assert(!cui_button(ui, 751, &theme, cui_string("First inspector setting"), false));
        cui_begin_box(ui, 0, (cui_box){.height = 525, .fixed_height = true});
        cui_end_box(ui);
        assert(!cui_button(ui, 752, &theme, cui_string("Final inspector setting"), false));
        cui_surface_footer_begin(ui, &theme);
        assert(!cui_button(ui, 753, &theme, cui_string("Apply inspector changes"), false));
        cui_surface_end(ui);
    }
    state->sheet_size = sheet->sheet_size;
}

static void render_choices(cui_context *ui, choice_controls *choices, report *state) {
    const cui_theme theme = cui_theme_light();
    const cui_choice_popup_options popup = {
        .viewport = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT}, .width = 190, .dt = .01f};
    cui_choice_popup_options select_popup = popup;
    select_popup.max_height = 100;
    const cui_scrollbar_style hidden = {.visibility = CUI_SCROLLBAR_HIDDEN};
    select_popup.scrollbar_style = &hidden;
    const cui_choice_item options[] = {{OPTION_FIRST, {"First option", 12}, false},
                                       {OPTION_SECOND, {"Second option", 13}, false},
                                       {OPTION_THIRD, {"Third option", 12}, true},
                                       {OPTION_FOURTH, {"Fourth option", 13}, false},
                                       {OPTION_FIFTH, {"Fifth option", 12}, false}};
    const cui_choice_item commands[] = {{COMMAND_FIRST, {"First command", 13}, false},
                                        {COMMAND_SECOND, {"Second command", 14}, false},
                                        {COMMAND_DISABLED, {"Disabled command", 16}, true}};
    const cui_menu_entry exports[] = {{.id = DROPDOWN_COMMAND, .label = {"Export JSON", 11}}};
    const cui_menu_command_handler handler = {record_command, state};
    cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){20, 204, 280, 150});
    cui_select(ui, SELECT, &theme, cui_string("Native options"), cui_string("Choose"), options,
               sizeof options / sizeof *options, &state->selected_option, &choices->select,
               select_popup);
    cui_menu_events(ui, MENU, &theme, cui_string("Native commands"), commands,
                    sizeof commands / sizeof *commands, &choices->menu_action, &choices->menu,
                    popup, handler);
    cui_dropdown_event_result split = cui_dropdown_button_events(
        ui, DROPDOWN, DROPDOWN_ACTION, DROPDOWN_TRIGGER, &theme, cui_string("Export workspace"),
        cui_string("Export formats"), exports, sizeof exports / sizeof *exports,
        &choices->dropdown_action, &choices->dropdown,
        (cui_dropdown_button_options){.variant = CUI_DROPDOWN_BUTTON_LINK,
                                      .menu = {.popup = popup}},
        (cui_dropdown_event_handlers){.menu = handler});
    if (split.legacy.action_activated)
        state->primary_actions++;
    const cui_choice_item tabs[] = {{TAB_FIRST, {"First tab", 9}, false},
                                    {TAB_SECOND, {"Second tab", 10}, false}};
    cui_tabs(ui, TABS, &theme, tabs, sizeof tabs / sizeof *tabs, &state->selected_tab,
             (cui_tabs_options){
                 .manual_activation = true, .scroll = &choices->tabs_scroll, .bar_extent = 110},
             NULL, NULL);
    cui_end_box(ui);

    const cui_choice_item suggestions[] = {{SUGGESTION_FIRST, {"Apple suggestion", 16}, false},
                                           {SUGGESTION_SECOND, {"Apricot suggestion", 18}, false}};
    cui_choice_item filtered[2];
    cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){145, 12, 170, 50});
    cui_combobox(ui, COMBOBOX, &theme, cui_string("Native fruit search"), choices->combo_query,
                 suggestions, 2, filtered, 2, &state->selected_suggestion, &choices->combo, popup);
    cui_end_box(ui);
}

static void render_hover_card(cui_context *ui, cui_hover_state *state) {
    const cui_theme theme = cui_theme_light();
    const cui_id anchor = 720, panel = 721;
    const cui_hover_options options = {
        .trigger = anchor, .viewport = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT}, .width = 185};
    cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){20, 204, 280, 150});
    const bool activated = cui_button(ui, anchor, &theme, cui_string("Show native profile"), false);
    const cui_hover_card_presentation_v1 presentation = {
        .input = {.mode = CUI_HOVER_CARD_TAP_TOGGLE,
                  .accepted_trigger_activation = activated,
                  .relationship = true}};
    const cui_hover_card_extended_result result =
        cui_begin_hover_card_focus_v1(ui, panel, &theme, state, cui_string("Native profile"),
                                      options, &presentation, NULL, (cui_hover_handler){0});
    if (result.lifecycle.control_result) {
        (void)cui_button(ui, 722, &theme, cui_string("View profile"), false);
        cui_end_hover_card_focus_v1(ui);
    }
    cui_end_box(ui);
}

static void render_popover(cui_context *ui, cui_surface_state *state) {
    const cui_theme theme = cui_theme_light();
    const cui_id trigger = 730;
    cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){20, 204, 280, 150});
    if (cui_button(ui, trigger, &theme, cui_string("Open native account"), false))
        cui_surface_open(ui, state, trigger);
    cui_surface_options panel = {.viewport = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT},
                                 .anchor = cui_bounds(ui, trigger),
                                 .width = 200,
                                 .height = 96,
                                 .hide_close = true};
    const bool admitted =
        cui_surface_begin(ui, &theme, state, cui_string("Native account"), (cui_str){0}, panel);
    if (admitted) {
        if (cui_button(ui, 732, &theme, cui_string("Close native account"), false))
            cui_surface_close(ui, state, CUI_SURFACE_ACCEPTED);
        cui_surface_end(ui);
    }
    assert(cui_popover_link_trigger(ui, state, trigger, admitted));
    cui_end_box(ui);
}

static void render_date_picker(cui_context *ui, cui_date_picker_state *state,
                               cui_date_selection *selection) {
    const cui_theme theme = cui_theme_light();
    cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){20, 76, 280, 50});
    (void)cui_date_picker(
        ui, 740, &theme, cui_string("Native booking date"), state, selection,
        (cui_date_picker_options){.calendar = {.cell_size = 28},
                                  .viewport = {0, 0, WINDOW_WIDTH, WINDOW_HEIGHT}});
    cui_end_box(ui);
}

static void record_palette_activation(void *user, const cui_command_activation *event) {
    report *state = user;
    assert(event->value.section == 0 && event->value.row == 1);
    assert(event->event.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert(event->event.flags & CUI_COMPONENT_EVENT_HAS_SOURCE);
    ++state->palette_activations;
}

static void render_palette(cui_context *ui, cui_command_state *palette, report *state) {
    static const cui_command_entry entries[] = {
        {.item = {.label = {"Native open file", 16}}},
        {.item = {.label = {"Native save file", 16}}},
        {.item = {.label = {"Native unavailable action", 25}, .disabled = true}},
        {.item = {.label = CUI_STR("Native open workspace")}},
        {.item = {.label = CUI_STR("Native next workspace")}}};
    cui_theme theme = cui_theme_light();
    theme.scrollbar.visibility = CUI_SCROLLBAR_HIDDEN;
    cui_command_options options = cui_command_default();
    options.width = -1;
    options.max_height = 112;
    options.label = cui_string("Native command palette");
    cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){20, 204, 280, 150});
    cui_command_event_result result = cui_command_events(
        ui, PALETTE, &theme, palette, entries, sizeof entries / sizeof *entries, options,
        (cui_command_event_handler){.on_activate = record_palette_activation, .user = state});
    assert(result.control);
    cui_end_box(ui);
}
#endif

static int provider(int commands, int output) {
    assert(SDL_Init(SDL_INIT_VIDEO));
    cui_sdl3 *backend =
        cui_sdl3_create("CUI native accessibility fixture", WINDOW_WIDTH, WINDOW_HEIGHT, NULL);
    assert(backend);
    int window_count = 0;
    SDL_Window **windows = SDL_GetWindows(&window_count);
    assert(windows && window_count == 1);
    SDL_Window *w = windows[0];
    SDL_free(windows);
    assert(SDL_SetWindowPosition(w, 60, 80));
    SDL_RaiseWindow(w);
    cui_context *ui = cui_create((cui_config){.width = WINDOW_WIDTH, .height = WINDOW_HEIGHT});
    assert(ui);
    assert(cui_set_text_input_value_capacity_v1(ui, 8192));
    wake_probe probe = {.ui_thread = thrd_current()};
    atomic_init(&probe.calls, 0);
    cui_accessibility_options_v1 options = {
        CUI_ACCESSIBILITY_OPTIONS_V1, CUI_ACCESSIBILITY_ENABLE_NUMERIC, {0, 0}};
    cui_accessibility *bridge = cui_accessibility_create_with_options_v1(
        (cui_accessibility_config){.wake = wake, .user = &probe}, sizeof(options), &options);
    assert(bridge);
    assert(fcntl(commands, F_SETFL, O_NONBLOCK) != -1);
    report state = {.slider_value = 30};
#ifdef CUI_A11Y_TEST_CHOICES
    state.rating = 2.5f;
    state.selected_option = OPTION_FIRST;
    state.selected_tab = TAB_FIRST;
    choice_controls choices = {.menu_action = COMMAND_FIRST};
    cui_choice_popup_init(&choices.select, 710);
    cui_choice_popup_init(&choices.menu, 711);
    cui_menu_tree_init(&choices.dropdown, 712);
    cui_choice_popup_init(&choices.combo, 713);
    char combo_text[64] = "ap";
    choices.combo_query =
        cui_edit_create((cui_edit_config){.buffer = combo_text, .capacity = sizeof combo_text});
    assert(choices.combo_query);
    char query_text[64] = {0};
    cui_edit *query =
        cui_edit_create((cui_edit_config){.buffer = query_text, .capacity = sizeof query_text});
    cui_command_state palette;
    cui_command_row results[5];
    assert(query && cui_command_init(&palette, results, 5, query));
    bool show_palette = false, rating_readonly = false;
    cui_resizable_state split;
    cui_resizable_slot split_slots[3];
    assert(cui_resizable_state_init(&split, split_slots, 3));
    char split_mode = '}';
    char sheet_mode = 'J';
    cui_surface_state sheet;
    cui_surface_init(&sheet, 750, CUI_SURFACE_SHEET);
    char popup_view = 0;
    cui_hover_state card = {0};
    cui_surface_state popover;
    cui_surface_init(&popover, 731, CUI_SURFACE_POPOVER);
    cui_date_picker_state date_picker;
    cui_date_selection date_selection = {.start = {2024, 2, 15}};
    cui_date_picker_init(&date_picker, 741, date_selection.start);
#endif
    cui_slider_model_state_v1 slider;
    assert(cui_slider_model_state_init_v1(sizeof(slider), &slider));
#ifdef CUI_A11Y_TEST_CHOICES
    const char *const digits[] = {"٠", "١", "٢", "٣", "٤", "٥", "٦", "٧", "٨", "٩"};
    cui_time_locale_v1 locale;
    assert(cui_time_locale_init_v1(&locale) == CUI_TIME_TEXT_OK);
    for (size_t i = 0; i < 10; i++)
        locale.digits[i] = cui_string(digits[i]);
    cui_time_field_options_v1 departure_options;
    assert(cui_time_field_options_init_v1(&departure_options) == CUI_TIME_TEXT_OK);
    departure_options.text.locale = &locale;
    departure_options.segment_names[CUI_TIME_FIELD_HOUR_V1] = cui_string("Departure hour");
    departure_options.segment_names[CUI_TIME_FIELD_MINUTE_V1] = cui_string("Departure minute");
    cui_time departure_value = {9, 30, 0};
    cui_time_field_state_v1 departure_state;
    assert(cui_time_field_state_init_v1(&departure_state, departure_value, &departure_options) ==
           CUI_TIME_TEXT_OK);
    const cui_time_field_frame_entry_v1 departure = {DEPARTURE, &departure_state, &departure_value,
                                                     &departure_options};
    const cui_theme departure_theme = cui_theme_light();
#else
    cui_id segment = DEPARTURE_HOUR;
    cui_core_ordered_input departure = {
        .root = DEPARTURE, .step = time_step, .user = &segment, .focus_child = time_focus_child};
#endif
    bool running = true, disabled = false, present = true, hold = false;
    bool toggle_button = false, pressed = false, disclosure = false;
    char text_mode = 'a', dialog_mode = 'C';
    for (unsigned frame = 0; running && frame < 3000; ++frame) {
        char cmd;
        while (read(commands, &cmd, 1) == 1) {
#ifdef CUI_A11Y_TEST_CHOICES
            if (cmd == 'R')
                rating_readonly = true;
            if (cmd == 'Q')
                departure_options.flags |= CUI_TIME_FIELD_READONLY_V1;
            if (strchr("()}", cmd))
                split_mode = cmd;
            if (strchr("wWJ", cmd))
                sheet_mode = cmd;
            if (cmd == 'p')
                show_palette = true;
            if (cmd == 'H' || cmd == 'O' || cmd == 'D')
                popup_view = cmd;
            if (cmd == 'u' && show_palette)
                assert(cui_queue_event(ui,
                                       (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_UP}));
            if (cmd == 'o')
                assert(cui_queue_event(
                    ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_DOWN}));
            if (cmd == 'K' || cmd == 'L')
                assert(cui_queue_event(
                    ui, (cui_event){.type = CUI_EVENT_KEY_DOWN,
                                    .key = cmd == 'K' ? CUI_KEY_PAGEDOWN : CUI_KEY_PAGEUP}));
            if (cmd == 'g')
                assert(cui_edit_replace_range(choices.combo_query, 0, 2,
                                              cui_string("ap👩‍💻")) == CUI_EDIT_OK);
#endif
            if (cmd == 'h')
                hold = true;
            if (cmd == 'Y' || cmd == 'Z')
                toggle_button = cmd == 'Y';
            if (cmd == 'E' || cmd == 'F')
                disclosure = cmd == 'E';
            if (strchr("abeijlstvx", cmd))
                text_mode = cmd;
            if (strchr("CMNPS", cmd))
                dialog_mode = cmd;
            if (cmd == 'q')
                running = false;
            if (cmd == 'd')
                disabled = true;
            if (cmd == 'r')
                present = false;
            if (cmd == 'n') {
                present = true;
                disabled = false;
            }
        }
        if (!running)
            break;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT)
                running = false;
        }
        if (!hold)
            cui_accessibility_drain(bridge, ui);
#ifdef CUI_A11Y_TEST_CHOICES
        assert(cui_begin_time_field_frame_v1(ui, WINDOW_WIDTH, WINDOW_HEIGHT, .01f, &departure,
                                             1) == CUI_TIME_TEXT_OK);
#else
        assert(cui_core_begin_ordered_frame(ui, WINDOW_WIDTH, WINDOW_HEIGHT, .01f, &departure, 1));
#endif
        cui_begin_box(ui, 1, (cui_box){.width = WINDOW_WIDTH, .height = WINDOW_HEIGHT});
        char frame_label[32] = "Native button";
        if (present) {
            node(ui, 42, CUI_ROLE_BUTTON, frame_label, (cui_rect){20, 30, 100, 30}, disabled, NULL,
                 &state.clicks);
            if (disclosure)
                assert(cui_set_semantic_expandable_v1(ui, 42, true));
        }
        node(ui, 790, CUI_ROLE_BUTTON, "Pressable action", (cui_rect){170, 30, 130, 30}, false,
             toggle_button ? &pressed : NULL, NULL);
        if (toggle_button)
            assert(cui_set_semantic_toggle_button_v1(ui, 790, true));
        node(ui, 43, CUI_ROLE_CHECKBOX, "Native checkbox", (cui_rect){20, 75, 130, 30}, false,
             &state.checked, NULL);
        if (present)
            node(ui, 44, CUI_ROLE_LABEL, "Native label", (cui_rect){170, 75, 100, 30}, false, NULL,
                 NULL);
        cui_set_semantic_details(
            ui, 43,
            (cui_semantic_details){
                .labelled_by = 44, .controls = 44, .description = {"Checkbox description", 20}});
        cui_base_slider_model_layout_v1 layout = {.version = 1,
                                                  .struct_size = sizeof(layout),
                                                  .length = 160,
                                                  .cross_extent = 28,
                                                  .track_extent = 4,
                                                  .thumb_extent = 16};
        cui_slider_model_options_v1 model = {.version = 1,
                                             .struct_size = sizeof(model),
                                             .domain = {10, 90, 10, CUI_SLIDER_MODEL_LINEAR, 0},
                                             .name = {"Audio", 5},
                                             .end_name = {"Native volume", 13}};
        cui_slider_model_result_v1 result = cui_base_slider_model_events_v1(
            ui, 45, (cui_slider_model_value_v1){.end = state.slider_value}, &slider, &model,
            &layout, (cui_slider_model_handler_v1){slider_update, &state});
        assert(result.status == CUI_SLIDER_MODEL_OK);
        node(ui, 46, CUI_ROLE_SLIDER, "Passive slider", (cui_rect){170, 120, 100, 30}, false, NULL,
             NULL);
#ifdef CUI_A11Y_TEST_CHOICES
        if (cui_pointer_scope_allowed(ui, 0)) {
            cui_begin_absolute_box(ui, 0, (cui_box){0}, (cui_rect){20, 165, 130, 35});
            assert(cui_time_field_from_frame_v1(ui, DEPARTURE, &departure_theme,
                                                cui_string("Departure time"), CUI_DESIGN_INHERIT,
                                                (cui_time_handler){departure_changed, &state})
                       .status == CUI_TIME_TEXT_OK);
            cui_end_box(ui);
        }
#else
        node(ui, DEPARTURE, CUI_ROLE_TIME_INPUT, "Departure time", (cui_rect){20, 165, 130, 25},
             false, NULL, NULL);
        cui_set_semantic_details(ui, DEPARTURE, (cui_semantic_details){.focusable = true});
        node(ui, DEPARTURE_HOUR, CUI_ROLE_SPINBUTTON, "Departure hour", (cui_rect){20, 165, 48, 25},
             false, NULL, NULL);
        node(ui, DEPARTURE_MINUTE, CUI_ROLE_SPINBUTTON, "Departure minute",
             (cui_rect){95, 165, 48, 25}, false, NULL, NULL);
        cui_set_semantic_details(ui, DEPARTURE_HOUR,
                                 (cui_semantic_details){.parent = DEPARTURE,
                                                        .no_focus = true,
                                                        .focus_target = DEPARTURE,
                                                        .selected = segment == DEPARTURE_HOUR,
                                                        .maximum = 23});
        cui_set_semantic_details(ui, DEPARTURE_MINUTE,
                                 (cui_semantic_details){.parent = DEPARTURE,
                                                        .no_focus = true,
                                                        .focus_target = DEPARTURE,
                                                        .selected = segment == DEPARTURE_MINUTE,
                                                        .maximum = 59});
        cui_update_semantic(ui, DEPARTURE_HOUR, false, 9);
        cui_update_semantic(ui, DEPARTURE_MINUTE, false, 30);
        assert(cui_set_semantic_text_value_v1(ui, DEPARTURE, cui_string("٠٩:٣٠")));
        assert(cui_set_semantic_text_value_v1(ui, DEPARTURE_HOUR, cui_string("٠٩")));
        assert(cui_set_semantic_text_value_v1(ui, DEPARTURE_MINUTE, cui_string("٣٠")));
        cui_core_ordered_publish(ui, DEPARTURE);
#endif
        render_text_fixture(ui, text_mode);
#ifdef CUI_A11Y_TEST_CHOICES
        if (split_mode == '}')
            render_rating(ui, &state, rating_readonly);
        else
            render_divider(ui, &split, &state, split_mode == ')');
        if (show_palette)
            render_palette(ui, &palette, &state);
        else if (popup_view == 'H')
            render_hover_card(ui, &card);
        else if (popup_view == 'O')
            render_popover(ui, &popover);
        else if (popup_view == 'D') {
            render_date_picker(ui, &date_picker, &date_selection);
            state.selected_date_day = (unsigned)date_selection.start.day;
        } else
            render_choices(ui, &choices, &state);
        if (sheet_mode != 'J')
            render_sheet(ui, &sheet, &state, sheet_mode == 'W');
#endif
        render_dialogs(ui, dialog_mode, &state);
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        state.focus = cui_focused(ui);
        cui_accessibility_window window;
        assert(cui_sdl3_accessibility_window(backend, &window));
        assert(window.has_screen_position && window.inner.w == WINDOW_WIDTH &&
               window.inner.h == WINDOW_HEIGHT);
        /* Xvfb has no WM; SDL's actual input focus remains the host source. */
        if (text_mode == 'b')
            window.focused = false;
        if (text_mode == 'i')
            window.inner.w = -1;
        assert(cui_accessibility_update(bridge, ui, window) == (text_mode != 'i'));
        state.pending = cui_accessibility_get_stats(bridge).pending;
        memset(frame_label, 'x', sizeof(frame_label)); /* native snapshot owns its label */
        if (frame % 5 == 0)
            assert(write(output, &state, sizeof(state)) == (ssize_t)sizeof(state));
        sleep_ms(10);
    }
    assert(atomic_load(&probe.calls) >= 7 && state.pending == 1);
    cui_accessibility_destroy(bridge);
#ifdef CUI_A11Y_TEST_CHOICES
    cui_edit_destroy(choices.combo_query);
    cui_edit_destroy(query);
#endif
    cui_destroy(ui);
    cui_sdl3_destroy(backend);
    SDL_Quit();
    /* Give asynchronous RemoveAdapter a chance to unregister before process exit. */
    for (unsigned i = 0; i < 200 && cui_accessibility_test_live(); ++i)
        sleep_ms(5);
    assert(cui_accessibility_test_live() == 0 && cui_accessibility_test_released() == 1);
    return 0;
}
static AtspiAccessible *find(AtspiAccessible *root, const char *name, unsigned depth) {
    if (depth > 5)
        return NULL;
    atspi_accessible_clear_cache_single(root);
    GError *error = NULL;
    char *label = atspi_accessible_get_name(root, &error);
    if (error) {
        g_clear_error(&error);
        g_free(label);
        return NULL;
    }
    bool equal = label && strcmp(label, name) == 0;
    g_free(label);
    if (equal)
        return g_object_ref(root);
    int n = atspi_accessible_get_child_count(root, &error);
    g_clear_error(&error);
    for (int i = 0; i < n; ++i) {
        AtspiAccessible *child = atspi_accessible_get_child_at_index(root, i, &error);
        g_clear_error(&error);
        if (!child)
            continue;
        AtspiAccessible *found = find(child, name, depth + 1);
        g_object_unref(child);
        if (found)
            return found;
    }
    return NULL;
}
static report latest(int input) {
    report state = {0}, next;
    struct pollfd fd = {input, POLLIN, 0};
    assert(poll(&fd, 1, 2000) == 1);
    assert(read(input, &state, sizeof(state)) == (ssize_t)sizeof(state));
    while (read(input, &next, sizeof(next)) == (ssize_t)sizeof(next))
        state = next;
    return state;
}
static void click(AtspiAccessible *node) {
    GError *error = NULL;
    AtspiAction *action = atspi_accessible_get_action_iface(node);
    assert(action);
    int n = atspi_action_get_n_actions(action, &error);
    assert(!error && n > 0);
    bool clicked = false;
    for (int i = 0; i < n; ++i) {
        char *name = atspi_action_get_action_name(action, i, &error);
        assert(!error);
        if (strcmp(name, "click") == 0) {
            assert(atspi_action_do_action(action, i, &error));
            assert(!error);
            clicked = true;
        }
        g_free(name);
    }
    assert(clicked);
    g_object_unref(action);
}
static AtspiAccessible *wait_for_choice(AtspiAccessible *root, const char *name) {
    for (unsigned attempt = 0; attempt < 40; ++attempt) {
        AtspiAccessible *choice = find(root, name, 0);
        if (choice)
            return choice;
        sleep_ms(25);
    }
    fprintf(stderr, "Missing AT-SPI node: %s\n", name);
    abort();
}

static void focus_choice(AtspiAccessible *choice) {
    GError *error = NULL;
    AtspiComponent *component = atspi_accessible_get_component_iface(choice);
    assert(component && atspi_component_grab_focus(component, &error) && !error);
    g_object_unref(component);
}

static bool native_has_state(AtspiAccessible *node, AtspiStateType state) {
    atspi_accessible_clear_cache_single(node);
    AtspiStateSet *states = atspi_accessible_get_state_set(node);
    assert(states);
    bool present = atspi_state_set_contains(states, state);
    g_object_unref(states);
    return present;
}

static void assert_availability(AtspiAccessible *node, bool enabled) {
    const bool actual_enabled = native_has_state(node, ATSPI_STATE_ENABLED);
    const bool actual_sensitive = native_has_state(node, ATSPI_STATE_SENSITIVE);
    if (actual_enabled != enabled || actual_sensitive != enabled) {
        char *name = atspi_accessible_get_name(node, NULL);
        fprintf(stderr, "Expected %s availability %d, got Enabled=%d Sensitive=%d\n",
                name ? name : "(unavailable)", enabled, actual_enabled, actual_sensitive);
        g_free(name);
    }
    assert(actual_enabled == enabled && actual_sensitive == enabled);
}

typedef struct {
    AtspiAccessible *node;
    unsigned enabled, sensitive;
} availability_log;

static const char enabled_event[] = "object:state-changed:enabled";
static const char sensitive_event[] = "object:state-changed:sensitive";

static void record_availability(AtspiEvent *event, void *user) {
    availability_log *log = user;
    if (event->source == log->node) {
        unsigned *count = strcmp(event->type, enabled_event) == 0 ? &log->enabled : &log->sensitive;
        assert(*count < 2);
        assert((event->detail1 != 0) == (*count == 1));
        ++*count;
    }
    g_boxed_free(ATSPI_TYPE_EVENT, event);
}

static void wait_for_availability_events(const availability_log *log, unsigned count) {
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        while (g_main_context_iteration(NULL, FALSE)) {
        }
        if (log->enabled == count && log->sensitive == count)
            return;
        sleep_ms(10);
    }
    assert(log->enabled == count && log->sensitive == count);
}

static void assert_native_text(AtspiAccessible *field, const char *expected, int caret, int start,
                               int end) {
    atspi_accessible_clear_cache_single(field);
    AtspiText *text = atspi_accessible_get_text_iface(field);
    assert(text);
    GError *error = NULL;
    char *value = atspi_text_get_text(text, 0, -1, &error);
    assert(!error && value && strcmp(value, expected) == 0);
    g_free(value);
    assert(atspi_text_get_character_count(text, &error) == g_utf8_strlen(expected, -1) && !error);
    assert(atspi_text_get_caret_offset(text, &error) == caret && !error);
    assert(atspi_text_get_n_selections(text, &error) == (start != end) && !error);
    if (start != end) {
        AtspiRange *range = atspi_text_get_selection(text, 0, &error);
        assert(!error && range && range->start_offset == start && range->end_offset == end);
        g_boxed_free(ATSPI_TYPE_RANGE, range);
    }
    g_object_unref(text);
}

static void assert_no_native_text(AtspiAccessible *field) {
    atspi_accessible_clear_cache_single(field);
    assert(!atspi_accessible_get_text_iface(field));
}

static void change_text_fixture(int command, char mode) {
    assert(write(command, &mode, 1) == 1);
    sleep_ms(150);
}

static void test_focused_text(AtspiAccessible *desktop, int commands, int output) {
    AtspiAccessible *single = wait_for_choice(desktop, "Native single line");
    AtspiAccessible *multi = wait_for_choice(desktop, "Native multiline");
    assert_no_native_text(single);
    assert_no_native_text(multi);
    assert_availability(single, true);
    assert(native_has_state(single, ATSPI_STATE_EDITABLE));
    focus_choice(single);
    sleep_ms(150);
    assert(latest(output).focus == SINGLE_TEXT);
    assert_native_text(single, "A👩‍💻é", 1, 1, 4);
    change_text_fixture(commands, 't');
    assert_native_text(single, "A👩‍💻é", 5, 5, 5);
    change_text_fixture(commands, 'j');
    assert_no_native_text(single);
    change_text_fixture(commands, 'a');
    assert_native_text(single, "A👩‍💻é", 1, 1, 4);
    change_text_fixture(commands, 'l');
    assert_no_native_text(single);
    change_text_fixture(commands, 'a');
    assert_native_text(single, "A👩‍💻é", 1, 1, 4);
    change_text_fixture(commands, 'v');
    assert_no_native_text(single);
    change_text_fixture(commands, 'a');
    assert_native_text(single, "A👩‍💻é", 1, 1, 4);
    change_text_fixture(commands, 's');
    assert_no_native_text(single);
    change_text_fixture(commands, 'a');
    assert_native_text(single, "A👩‍💻é", 1, 1, 4);
    change_text_fixture(commands, 'b');
    assert_no_native_text(single);
    change_text_fixture(commands, 'a');
    assert_native_text(single, "A👩‍💻é", 1, 1, 4);
    change_text_fixture(commands, 'i');
    assert_no_native_text(single);
    change_text_fixture(commands, 'a');
    assert_native_text(single, "A👩‍💻é", 1, 1, 4);
    focus_choice(multi);
    sleep_ms(150);
    assert(latest(output).focus == MULTI_TEXT);
    assert_no_native_text(single);
    assert_native_text(multi, "first\r\né\n", 7, 7, 9);
    change_text_fixture(commands, 't');
    assert_native_text(multi, "first\r\né\n", 5, 5, 9);
    change_text_fixture(commands, 'e');
    assert_native_text(multi, "", 0, 0, 0);
    focus_choice(single);
    change_text_fixture(commands, 'a');
    assert_native_text(single, "A👩‍💻é", 1, 1, 4);
    change_text_fixture(commands, 'x');
    assert_availability(single, false);
    assert(!native_has_state(single, ATSPI_STATE_EDITABLE));
    assert(!native_has_state(single, ATSPI_STATE_READ_ONLY));
    assert_no_native_text(single);
    change_text_fixture(commands, 'a');
    assert_availability(single, true);
    assert(native_has_state(single, ATSPI_STATE_EDITABLE));
    g_object_unref(single);
    g_object_unref(multi);
}

static void assert_checkbox_relations(AtspiAccessible *checkbox, bool label_present) {
    GError *error = NULL;
    GArray *relations = atspi_accessible_get_relation_set(checkbox, &error);
    assert(relations && !error);
    unsigned controls = 0, labels = 0;
    for (unsigned i = 0; i < relations->len; ++i) {
        AtspiRelation *relation = g_array_index(relations, AtspiRelation *, i);
        AtspiRelationType type = atspi_relation_get_relation_type(relation);
        if (type != ATSPI_RELATION_CONTROLLER_FOR && type != ATSPI_RELATION_LABELLED_BY)
            continue;
        assert(atspi_relation_get_n_targets(relation) == 1);
        AtspiAccessible *target = atspi_relation_get_target(relation, 0);
        assert(target && atspi_accessible_get_role(target, &error) == ATSPI_ROLE_LABEL && !error);
        char *name = atspi_accessible_get_name(target, &error);
        assert(name && !error && !strcmp(name, "Native label"));
        g_free(name);
        g_object_unref(target);
        if (type == ATSPI_RELATION_CONTROLLER_FOR)
            controls++;
        else
            labels++;
    }
    assert(controls == (unsigned)label_present);
    assert(labels == (unsigned)label_present);
    g_array_unref(relations);
}

#ifdef CUI_A11Y_TEST_CHOICES
static void assert_popup_states(AtspiAccessible *trigger, bool has_popup, bool expanded) {
    atspi_accessible_clear_cache_single(trigger);
    AtspiStateSet *states = atspi_accessible_get_state_set(trigger);
    assert(states);
    assert(atspi_state_set_contains(states, ATSPI_STATE_HAS_POPUP) == has_popup);
    assert(atspi_state_set_contains(states, ATSPI_STATE_EXPANDABLE) == has_popup);
    assert(atspi_state_set_contains(states, ATSPI_STATE_EXPANDED) == expanded);
    g_object_unref(states);
}

static void assert_controls_relation(AtspiAccessible *trigger, AtspiRole role, bool expanded) {
    GError *error = NULL;
    GArray *relations = atspi_accessible_get_relation_set(trigger, &error);
    assert(relations && !error);
    size_t matches = 0;
    for (unsigned i = 0; i < relations->len; ++i) {
        AtspiRelation *relation = g_array_index(relations, AtspiRelation *, i);
        if (atspi_relation_get_relation_type(relation) != ATSPI_RELATION_CONTROLLER_FOR)
            continue;
        assert(atspi_relation_get_n_targets(relation) == 1);
        AtspiAccessible *target = atspi_relation_get_target(relation, 0);
        assert(target && atspi_accessible_get_role(target, &error) == role && !error);
        g_object_unref(target);
        matches++;
    }
    assert(matches == (expanded ? 1u : 0u));
    g_array_unref(relations);
}

static void assert_popup(AtspiAccessible *trigger, AtspiRole role, bool expanded) {
    assert_popup_states(trigger, true, expanded);
    assert_controls_relation(trigger, role, expanded);
}

typedef struct {
    AtspiAccessible *trigger;
    unsigned count;
} boolean_state_log;

static void record_boolean_state(AtspiEvent *event, void *user) {
    boolean_state_log *log = user;
    if (event->source == log->trigger) {
        assert(log->count < 2);
        assert((event->detail1 != 0) == (log->count == 0));
        ++log->count;
    }
    g_boxed_free(ATSPI_TYPE_EVENT, event);
}

static void wait_for_boolean_state_count(const boolean_state_log *log, unsigned count) {
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        while (g_main_context_iteration(NULL, FALSE)) {
        }
        if (log->count == count)
            return;
        sleep_ms(20);
    }
    assert(log->count == count);
}

static void test_disclosure_marker(AtspiAccessible *button, int commands) {
    static const char event[] = "object:state-changed:expandable";
    boolean_state_log log = {.trigger = button};
    GError *error = NULL;
    AtspiEventListener *listener = atspi_event_listener_new(record_boolean_state, &log, NULL);
    assert(listener && atspi_event_listener_register(listener, event, &error) && !error);
    assert_popup_states(button, false, false);

    /* Keep the same control and closed panel throughout. Only the marker changes. */
    assert(write(commands, "E", 1) == 1);
    wait_for_boolean_state_count(&log, 1);
    assert(native_has_state(button, ATSPI_STATE_EXPANDABLE));
    assert(!native_has_state(button, ATSPI_STATE_EXPANDED));
    assert(!native_has_state(button, ATSPI_STATE_HAS_POPUP));
    assert(write(commands, "F", 1) == 1);
    wait_for_boolean_state_count(&log, 2);
    assert_popup_states(button, false, false);

    assert(atspi_event_listener_deregister(listener, event, &error) && !error);
    g_object_unref(listener);
}
static void assert_option_position(AtspiAccessible *option, const char *position) {
    GError *error = NULL;
    GHashTable *attributes = atspi_accessible_get_attributes(option, &error);
    assert(attributes && !error);
    assert(g_strcmp0(g_hash_table_lookup(attributes, "posinset"), position) == 0);
    assert(g_strcmp0(g_hash_table_lookup(attributes, "setsize"), "5") == 0);
    g_hash_table_unref(attributes);
}

static void test_rating_value(AtspiAccessible *desktop, int commands_fd, int output) {
    AtspiAccessible *rating = wait_for_choice(desktop, "Native experience rating");
    GError *error = NULL;
    assert(atspi_accessible_get_role(rating, &error) == ATSPI_ROLE_SLIDER && !error);
    AtspiValue *value = atspi_accessible_get_value_iface(rating);
    assert(value);
    assert(atspi_value_get_minimum_value(value, &error) == 0 && !error);
    assert(atspi_value_get_maximum_value(value, &error) == 5 && !error);
    assert(atspi_value_get_current_value(value, &error) == 2.5 && !error);
    assert(!native_has_state(rating, ATSPI_STATE_READ_ONLY));
    cui_id focus_before = latest(output).focus;

    assert(atspi_value_set_current_value(value, 3.74, &error) && !error);
    sleep_ms(150);
    report state = latest(output);
    assert(state.rating == 3.5f && state.rating_changes == 1 && state.focus == focus_before);
    assert(atspi_value_get_current_value(value, &error) == 3.5 && !error);
    assert(!native_has_state(rating, ATSPI_STATE_FOCUSED));

    assert(write(commands_fd, "R", 1) == 1);
    for (unsigned i = 0; i < 40 && !native_has_state(rating, ATSPI_STATE_READ_ONLY); i++)
        sleep_ms(25);
    assert(native_has_state(rating, ATSPI_STATE_READ_ONLY));
    (void)atspi_value_set_current_value(value, 4, &error);
    g_clear_error(&error);
    sleep_ms(150);
    state = latest(output);
    assert(state.rating == 3.5f && state.rating_changes == 1 && state.focus == focus_before);
    assert(atspi_value_get_current_value(value, &error) == 3.5 && !error);
    g_object_unref(value);
    g_object_unref(rating);
}

static void test_divider_value(AtspiAccessible *desktop, int commands_fd, int output) {
    assert(write(commands_fd, "(", 1) == 1);
    AtspiAccessible *pane = wait_for_choice(desktop, "Native details pane");
    AtspiAccessible *divider = find(pane, "Resize panels", 0);
    GError *error = NULL;
    assert(divider && atspi_accessible_get_role(divider, &error) == ATSPI_ROLE_SEPARATOR && !error);
    AtspiValue *value = atspi_accessible_get_value_iface(divider);
    assert(value && atspi_value_get_current_value(value, &error) == 230 && !error);
    assert(atspi_value_get_minimum_value(value, &error) == 200 && !error);
    assert(atspi_value_get_maximum_value(value, &error) == 250 && !error);
    cui_id focus = latest(output).focus;
    assert(atspi_value_set_current_value(value, 219.5, &error) && !error);
    sleep_ms(150);
    report state = latest(output);
    assert(state.divider_position == 219.5f && state.divider_changes == 1 &&
           state.divider_commits == 1 && state.focus == focus);
    assert(atspi_value_get_current_value(value, &error) == 219.5 && !error);

    assert(write(commands_fd, ")", 1) == 1);
    for (unsigned i = 0; i < 40 && native_has_state(divider, ATSPI_STATE_ENABLED); i++)
        sleep_ms(25);
    assert(!native_has_state(divider, ATSPI_STATE_ENABLED));
    (void)atspi_value_set_current_value(value, 245, &error);
    g_clear_error(&error);
    sleep_ms(150);
    state = latest(output);
    assert(state.divider_position == 219.5f && state.divider_changes == 1 &&
           state.divider_commits == 1 && state.focus == focus);
    assert(atspi_value_get_current_value(value, &error) == 219.5 && !error);
    assert(write(commands_fd, "}", 1) == 1);
    g_object_unref(value);
    g_object_unref(divider);
    g_object_unref(pane);
}

static void test_sheet_scroll_into_view(AtspiAccessible *desktop, cui_id focus, int output) {
    AtspiAccessible *body = wait_for_choice(desktop, "Surface content");
    AtspiAccessible *target = wait_for_choice(desktop, "Final inspector setting");
    AtspiAccessible *footer = wait_for_choice(desktop, "Apply inspector changes");
    AtspiComponent *viewport = atspi_accessible_get_component_iface(body);
    AtspiComponent *control = atspi_accessible_get_component_iface(target);
    AtspiComponent *fixed = atspi_accessible_get_component_iface(footer);
    assert(viewport && control && fixed);
    GError *error = NULL;
    AtspiRect *visible = atspi_component_get_extents(viewport, ATSPI_COORD_TYPE_WINDOW, &error);
    assert(visible && visible->height > 0 && !error);
    AtspiRect *before = atspi_component_get_extents(fixed, ATSPI_COORD_TYPE_WINDOW, &error);
    assert(before && !error);
    AtspiRect *bounds = atspi_component_get_extents(control, ATSPI_COORD_TYPE_WINDOW, &error);
    const int bottom = visible->y + visible->height;
    assert(bounds && bounds->y > bottom && !error);
    assert(atspi_component_scroll_to(control, ATSPI_SCROLL_ANYWHERE, &error) && !error);
    for (unsigned attempt = 0; bounds->y + bounds->height > bottom + 1 && attempt < 40; ++attempt) {
        g_free(bounds);
        sleep_ms(25);
        bounds = atspi_component_get_extents(control, ATSPI_COORD_TYPE_WINDOW, &error);
        assert(bounds && !error);
    }
    assert(bounds->y >= visible->y && abs(bounds->y + bounds->height - bottom) <= 1);
    AtspiRect *after = atspi_component_get_extents(fixed, ATSPI_COORD_TYPE_WINDOW, &error);
    assert(after && after->y == before->y && !error);
    assert(latest(output).focus == focus);
    g_free(after);
    g_free(bounds);
    g_free(before);
    g_free(visible);
    g_object_unref(fixed);
    g_object_unref(control);
    g_object_unref(viewport);
    g_object_unref(footer);
    g_object_unref(target);
    g_object_unref(body);
}

static void test_sheet_value(AtspiAccessible *desktop, int commands_fd, int output) {
    assert(write(commands_fd, "w", 1) == 1);
    AtspiAccessible *handle = wait_for_choice(desktop, "Sheet width");
    GError *error = NULL;
    assert(atspi_accessible_get_role(handle, &error) == ATSPI_ROLE_SLIDER && !error);
    AtspiValue *value = atspi_accessible_get_value_iface(handle);
    assert(value && atspi_value_get_current_value(value, &error) == 160 && !error);
    assert(atspi_value_get_minimum_value(value, &error) == 120 && !error);
    assert(atspi_value_get_maximum_value(value, &error) == 240 && !error);
    assert(!native_has_state(handle, ATSPI_STATE_READ_ONLY));
    cui_id focus = latest(output).focus;

    assert(atspi_value_set_current_value(value, 196.5, &error) && !error);
    sleep_ms(150);
    report state = latest(output);
    assert(state.sheet_size == 196.5f && state.focus == focus);
    assert(atspi_value_get_current_value(value, &error) == 196.5 && !error);
    test_sheet_scroll_into_view(desktop, focus, output);

    assert(write(commands_fd, "W", 1) == 1);
    for (unsigned i = 0; i < 40 && native_has_state(handle, ATSPI_STATE_ENABLED); i++)
        sleep_ms(25);
    assert(!native_has_state(handle, ATSPI_STATE_ENABLED));
    (void)atspi_value_set_current_value(value, 230, &error);
    g_clear_error(&error);
    sleep_ms(150);
    state = latest(output);
    assert(state.sheet_size == 196.5f && state.focus == focus);
    assert(atspi_value_get_current_value(value, &error) == 120 && !error);
    assert(write(commands_fd, "J", 1) == 1);
    g_object_unref(value);
    g_object_unref(handle);
}

static void test_choice_controls(AtspiAccessible *desktop, int commands_fd, int output) {
    AtspiAccessible *select = wait_for_choice(desktop, "Native options");
    assert_popup(select, ATSPI_ROLE_LIST_BOX, false);
    click(select);
    AtspiAccessible *second = wait_for_choice(desktop, "Second option");
    assert_popup(select, ATSPI_ROLE_LIST_BOX, true);
    assert(!find(desktop, "Fifth option", 0));
    assert_option_position(second, "2");
    focus_choice(second);
    sleep_ms(150);
    report state = latest(output);
    assert(state.focus == OPTION_SECOND && state.selected_option == OPTION_FIRST);
    assert(write(commands_fd, "K", 1) == 1);
    AtspiAccessible *fifth = wait_for_choice(desktop, "Fifth option");
    assert_option_position(fifth, "5");
    assert(native_has_state(fifth, ATSPI_STATE_FOCUSED));
    assert(!find(desktop, "Second option", 0));
    state = latest(output);
    assert(state.focus == OPTION_FIFTH && state.selected_option == OPTION_FIRST);
    g_object_unref(fifth);
    g_object_unref(second);

    assert(write(commands_fd, "L", 1) == 1);
    second = wait_for_choice(desktop, "Second option");
    state = latest(output);
    assert(state.focus == OPTION_SECOND && state.selected_option == OPTION_FIRST);
    AtspiAccessible *first = wait_for_choice(desktop, "First option");
    click(first);
    sleep_ms(150);
    state = latest(output);
    assert(state.selected_option == OPTION_FIRST && state.focus == SELECT);
    assert_popup(select, ATSPI_ROLE_LIST_BOX, false);
    g_object_unref(second);
    g_object_unref(first);
    click(select);
    second = wait_for_choice(desktop, "Second option");
    assert_popup(select, ATSPI_ROLE_LIST_BOX, true);
    click(second);
    sleep_ms(150);
    state = latest(output);
    assert(state.selected_option == OPTION_SECOND && state.focus == SELECT);
    assert_popup(select, ATSPI_ROLE_LIST_BOX, false);
    g_object_unref(second);
    g_object_unref(select);

    AtspiAccessible *menu = wait_for_choice(desktop, "Native commands");
    assert_popup(menu, ATSPI_ROLE_MENU, false);
    const char *expanded_event = "object:state-changed:expanded";
    boolean_state_log expansion = {.trigger = menu};
    AtspiEventListener *listener = atspi_event_listener_new(record_boolean_state, &expansion, NULL);
    assert(listener && atspi_event_listener_register(listener, expanded_event, NULL));
    click(menu);
    AtspiAccessible *command = wait_for_choice(desktop, "Second command");
    assert_popup(menu, ATSPI_ROLE_MENU, true);
    sleep_ms(150);
    state = latest(output);
    assert(state.focus == COMMAND_FIRST && state.commands == 0);
    GError *error = NULL;
    assert(atspi_accessible_get_role(command, &error) == ATSPI_ROLE_MENU_ITEM && !error);
    AtspiAccessible *disabled = wait_for_choice(desktop, "Disabled command");
    assert_availability(disabled, false);
    assert_availability(command, true);
    AtspiAction *actions = atspi_accessible_get_action_iface(disabled);
    if (actions) {
        assert(atspi_action_get_n_actions(actions, &error) == 0 && !error);
        g_object_unref(actions);
    }
    g_object_unref(disabled);
    click(command);
    sleep_ms(150);
    state = latest(output);
    assert(state.focus == MENU && state.commands == 1 && state.menu_command == COMMAND_SECOND);
    assert(state.command_source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert_popup(menu, ATSPI_ROLE_MENU, false);
    wait_for_boolean_state_count(&expansion, 2);
    g_object_unref(command);
    g_object_unref(menu);

    AtspiAccessible *action = wait_for_choice(desktop, "Export workspace");
    AtspiAccessible *trigger = wait_for_choice(desktop, "Export formats");
    assert(atspi_accessible_get_role(action, &error) == ATSPI_ROLE_LINK && !error);
    assert(atspi_accessible_get_role(trigger, &error) == ATSPI_ROLE_LINK && !error);
    assert_popup_states(action, false, false);
    assert_controls_relation(action, ATSPI_ROLE_MENU, false);
    assert_popup(trigger, ATSPI_ROLE_MENU, false);
    click(action);
    sleep_ms(150);
    state = latest(output);
    assert(state.primary_actions == 1 && state.commands == 1);
    expansion = (boolean_state_log){.trigger = trigger};
    click(trigger);
    AtspiAccessible *format = wait_for_choice(desktop, "Export JSON");
    assert_popup(trigger, ATSPI_ROLE_MENU, true);
    sleep_ms(150);
    state = latest(output);
    assert(state.primary_actions == 1 && state.commands == 1);
    click(format);
    sleep_ms(150);
    state = latest(output);
    assert(state.focus == DROPDOWN_TRIGGER && state.primary_actions == 1 && state.commands == 2);
    assert(state.menu_command == DROPDOWN_COMMAND &&
           state.command_source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    assert_popup(trigger, ATSPI_ROLE_MENU, false);
    wait_for_boolean_state_count(&expansion, 2);
    assert(atspi_event_listener_deregister(listener, expanded_event, NULL));
    g_object_unref(listener);
    g_object_unref(format);
    g_object_unref(trigger);
    g_object_unref(action);

    AtspiAccessible *tab = wait_for_choice(desktop, "Second tab");
    assert(atspi_accessible_get_role(tab, &error) == ATSPI_ROLE_PAGE_TAB && !error);
    AtspiAccessible *viewport = wait_for_choice(desktop, "Tab viewport");
    AtspiComponent *rail = atspi_accessible_get_component_iface(viewport);
    AtspiComponent *clipped = atspi_accessible_get_component_iface(tab);
    assert(rail && clipped);
    AtspiRect *visible = atspi_component_get_extents(rail, ATSPI_COORD_TYPE_WINDOW, &error);
    assert(visible && !error);
    AtspiRect *bounds = atspi_component_get_extents(clipped, ATSPI_COORD_TYPE_WINDOW, &error);
    assert(bounds && !error && bounds->x + bounds->width > visible->x + visible->width);
    assert(atspi_component_scroll_to(clipped, ATSPI_SCROLL_ANYWHERE, &error) && !error);
    for (int attempt = 0; bounds->x + bounds->width > visible->x + visible->width && attempt < 40;
         ++attempt) {
        g_free(bounds);
        sleep_ms(25);
        bounds = atspi_component_get_extents(clipped, ATSPI_COORD_TYPE_WINDOW, &error);
        assert(bounds && !error);
    }
    assert(bounds->x >= visible->x && bounds->x + bounds->width == visible->x + visible->width);
    state = latest(output);
    assert(state.focus == DROPDOWN_TRIGGER && state.selected_tab == TAB_FIRST);
    g_free(bounds);
    g_free(visible);
    g_object_unref(clipped);
    g_object_unref(rail);
    g_object_unref(viewport);
    focus_choice(tab);
    sleep_ms(150);
    state = latest(output);
    assert(state.focus == TAB_SECOND && state.selected_tab == TAB_FIRST);
    click(tab);
    sleep_ms(150);
    state = latest(output);
    assert(state.focus == TAB_SECOND && state.selected_tab == TAB_SECOND);
    g_object_unref(tab);
}

static void test_hover_card(AtspiAccessible *desktop, int commands) {
    assert(write(commands, "H", 1) == 1);
    AtspiAccessible *trigger = wait_for_choice(desktop, "Show native profile");
    assert(native_has_state(trigger, ATSPI_STATE_EXPANDABLE));
    assert(!native_has_state(trigger, ATSPI_STATE_EXPANDED));
    assert(!native_has_state(trigger, ATSPI_STATE_HAS_POPUP));
    assert_controls_relation(trigger, ATSPI_ROLE_PANEL, false);
    click(trigger);
    AtspiAccessible *child = wait_for_choice(desktop, "View profile");
    assert(native_has_state(trigger, ATSPI_STATE_EXPANDED));
    assert_controls_relation(trigger, ATSPI_ROLE_PANEL, true);
    g_object_unref(child);
    click(trigger);
    sleep_ms(150);
    assert(native_has_state(trigger, ATSPI_STATE_EXPANDABLE));
    assert(!native_has_state(trigger, ATSPI_STATE_EXPANDED));
    assert_controls_relation(trigger, ATSPI_ROLE_PANEL, false);
    g_object_unref(trigger);
}

static void test_popover(AtspiAccessible *desktop, int commands) {
    assert(write(commands, "O", 1) == 1);
    AtspiAccessible *trigger = wait_for_choice(desktop, "Open native account");
    assert_popup(trigger, ATSPI_ROLE_DIALOG, false);
    click(trigger);
    AtspiAccessible *close = wait_for_choice(desktop, "Close native account");
    assert_popup(trigger, ATSPI_ROLE_DIALOG, true);
    click(close);
    sleep_ms(150);
    assert_popup(trigger, ATSPI_ROLE_DIALOG, false);
    g_object_unref(close);
    g_object_unref(trigger);
}

static void test_date_picker(AtspiAccessible *desktop, int commands, int output) {
    assert(write(commands, "D", 1) == 1);
    AtspiAccessible *trigger = wait_for_choice(desktop, "Native booking date");
    assert_popup(trigger, ATSPI_ROLE_DIALOG, false);
    click(trigger);
    g_object_unref(trigger);
    AtspiAccessible *day = wait_for_choice(desktop, "2024-02-20");
    AtspiAccessible *dialog = wait_for_choice(desktop, "Native booking date");
    assert(atspi_accessible_get_role(dialog, NULL) == ATSPI_ROLE_DIALOG);
    assert(native_has_state(dialog, ATSPI_STATE_MODAL));
    assert(!find(desktop, "Native button", 0));
    AtspiAccessible *child = find(dialog, "2024-02-20", 0);
    assert(child == day);
    g_object_unref(child);
    g_object_unref(dialog);
    click(day);
    g_object_unref(day);
    sleep_ms(150);
    trigger = wait_for_choice(desktop, "Native booking date");
    assert_popup(trigger, ATSPI_ROLE_DIALOG, false);
    assert(native_has_state(trigger, ATSPI_STATE_FOCUSED));
    assert(latest(output).selected_date_day == 20);
    g_object_unref(trigger);
}

typedef struct {
    AtspiAccessible *option;
    unsigned gains;
} option_focus_log;

static void record_option_focus(AtspiEvent *event, void *user) {
    option_focus_log *log = user;
    if (event->detail1 && event->source == log->option)
        ++log->gains;
    g_boxed_free(ATSPI_TYPE_EVENT, event);
}

static void test_combobox(AtspiAccessible *desktop, int commands, int output) {
    AtspiAccessible *combo = wait_for_choice(desktop, "Native fruit search");
    GError *error = NULL;
    assert(atspi_accessible_get_role(combo, &error) == ATSPI_ROLE_COMBO_BOX && !error);
    char *description = atspi_accessible_get_description(combo, &error);
    assert(description && !error && !strcmp(description, "ap"));
    g_free(description);
    assert_popup(combo, ATSPI_ROLE_LIST_BOX, false);
    assert_no_native_text(combo);
    focus_choice(combo);
    sleep_ms(150);
    assert(latest(output).focus == COMBOBOX);
    assert_native_text(combo, "ap", 2, 2, 2);
    AtspiText *query = atspi_accessible_get_text_iface(combo);
    assert(query && atspi_text_set_caret_offset(query, 1, &error) && !error);
    sleep_ms(150);
    assert_native_text(combo, "ap", 1, 1, 1);
    assert_popup(combo, ATSPI_ROLE_LIST_BOX, false);
    assert(write(commands, "o", 1) == 1);
    AtspiAccessible *second = wait_for_choice(desktop, "Apricot suggestion");
    assert_popup(combo, ATSPI_ROLE_LIST_BOX, true);
    assert(native_has_state(second, ATSPI_STATE_FOCUSED));
    assert(!native_has_state(second, ATSPI_STATE_SELECTED));
    assert(latest(output).focus == COMBOBOX);
    assert(atspi_text_add_selection(query, 0, 2, &error) && !error);
    sleep_ms(150);
    assert_native_text(combo, "ap", 2, 0, 2);
    assert_popup(combo, ATSPI_ROLE_LIST_BOX, true);
    assert(native_has_state(second, ATSPI_STATE_FOCUSED));
    click(second);
    sleep_ms(150);
    report state = latest(output);
    assert(state.focus == COMBOBOX && state.selected_suggestion == SUGGESTION_SECOND);
    assert_popup(combo, ATSPI_ROLE_LIST_BOX, false);

    AtspiEditableText *editable = atspi_accessible_get_editable_text_iface(combo);
    assert(editable && atspi_editable_text_set_text_contents(editable, "Apple", &error) && !error);
    sleep_ms(150);
    assert_native_text(combo, "Apple", 5, 5, 5);
    assert_popup(combo, ATSPI_ROLE_LIST_BOX, true);
    AtspiAccessible *first = wait_for_choice(desktop, "Apple suggestion");
    assert(native_has_state(first, ATSPI_STATE_FOCUSED));
    g_object_unref(first);
    assert(atspi_editable_text_delete_text(editable, 2, 5, &error) && !error);
    sleep_ms(150);
    assert_native_text(combo, "Ap", 2, 2, 2);
    assert(atspi_editable_text_insert_text(editable, 0, "é", -1, &error) && !error);
    sleep_ms(150);
    assert_native_text(combo, "éAp", 1, 1, 1);
    assert(atspi_editable_text_set_text_contents(editable, "ap", &error) && !error);
    sleep_ms(150);
    assert_native_text(combo, "ap", 2, 2, 2);
    state = latest(output);
    assert(state.focus == COMBOBOX && state.selected_suggestion == SUGGESTION_SECOND);
    g_object_unref(editable);

    assert(write(commands, "g", 1) == 1);
    sleep_ms(150);
    assert_native_text(combo, "ap👩‍💻", 5, 5, 5);
    assert(atspi_text_add_selection(query, 2, 5, &error) && !error);
    sleep_ms(150);
    assert_native_text(combo, "ap👩‍💻", 5, 2, 5);
    AtspiAccessible *checkbox = wait_for_choice(desktop, "Native checkbox");
    focus_choice(checkbox);
    sleep_ms(150);
    assert_no_native_text(combo);
    g_object_unref(checkbox);
    g_object_unref(query);
    g_object_unref(second);
    g_object_unref(combo);
}

static void test_scroll_palette_result(AtspiAccessible *desktop, AtspiAccessible *selected,
                                       int output) {
    assert(!find(desktop, "Native next workspace", 0));
    AtspiAccessible *result = wait_for_choice(desktop, "Native open workspace");
    GError *error = NULL;
    AtspiAccessible *list = atspi_accessible_get_parent(result, &error);
    assert(list && !error && atspi_accessible_get_role(list, &error) == ATSPI_ROLE_LIST_BOX);
    AtspiComponent *viewport = atspi_accessible_get_component_iface(list);
    AtspiComponent *row = atspi_accessible_get_component_iface(result);
    assert(viewport && row && !error);
    AtspiRect *pane = atspi_component_get_extents(viewport, ATSPI_COORD_TYPE_WINDOW, &error);
    assert(pane && !error);
    const int bottom = pane->y + pane->height;
    AtspiRect *bounds = atspi_component_get_extents(row, ATSPI_COORD_TYPE_WINDOW, &error);
    assert(bounds && !error && bounds->y <= bottom && bounds->y + bounds->height > bottom);
    assert(atspi_component_scroll_to(row, ATSPI_SCROLL_ANYWHERE, &error) && !error);
    for (unsigned attempt = 0; attempt < 40 && bounds->y + bounds->height > bottom + 1; ++attempt) {
        g_free(bounds);
        sleep_ms(25);
        bounds = atspi_component_get_extents(row, ATSPI_COORD_TYPE_WINDOW, &error);
        assert(bounds && !error);
    }
    assert(bounds->y >= pane->y && abs(bounds->y + bounds->height - bottom) <= 1);
    report state = latest(output);
    assert(state.palette_activations == 1 && state.focus == cui_command_input_id(PALETTE));
    assert(native_has_state(selected, ATSPI_STATE_SELECTED) &&
           native_has_state(selected, ATSPI_STATE_FOCUSED) &&
           !native_has_state(result, ATSPI_STATE_SELECTED));
    g_free(bounds);
    g_free(pane);
    g_object_unref(row);
    g_object_unref(viewport);
    g_object_unref(list);
    g_object_unref(result);
}

static void test_command_palette(AtspiAccessible *desktop, int commands, int output) {
    assert(write(commands, "p", 1) == 1);
    AtspiAccessible *first = wait_for_choice(desktop, "Native open file");
    AtspiAccessible *second = wait_for_choice(desktop, "Native save file");
    AtspiAccessible *disabled = wait_for_choice(desktop, "Native unavailable action");
    assert(native_has_state(first, ATSPI_STATE_SELECTED) &&
           !native_has_state(second, ATSPI_STATE_SELECTED) &&
           !native_has_state(disabled, ATSPI_STATE_SELECTED));
    assert(!native_has_state(first, ATSPI_STATE_FOCUSED));
    click(second);
    sleep_ms(150);
    report state = latest(output);
    assert(state.palette_activations == 1 && state.focus == cui_command_input_id(PALETTE));
    assert(!native_has_state(first, ATSPI_STATE_SELECTED) &&
           native_has_state(second, ATSPI_STATE_SELECTED) &&
           !native_has_state(disabled, ATSPI_STATE_SELECTED));
    assert(native_has_state(second, ATSPI_STATE_FOCUSED) &&
           !native_has_state(disabled, ATSPI_STATE_FOCUSED));
    test_scroll_palette_result(desktop, second, output);
    option_focus_log log = {.option = first};
    AtspiEventListener *listener = atspi_event_listener_new(record_option_focus, &log, NULL);
    assert(listener &&
           atspi_event_listener_register(listener, "object:state-changed:focused", NULL));
    assert(write(commands, "u", 1) == 1);
    for (unsigned attempt = 0; attempt < 100 && !log.gains; ++attempt) {
        while (g_main_context_iteration(NULL, FALSE)) {
        }
        if (!log.gains)
            sleep_ms(20);
    }
    assert(log.gains == 1);
    assert(atspi_event_listener_deregister(listener, "object:state-changed:focused", NULL));
    g_object_unref(listener);
    sleep_ms(150);
    state = latest(output);
    assert(state.palette_activations == 1 && state.focus == cui_command_input_id(PALETTE));
    assert(native_has_state(first, ATSPI_STATE_FOCUSED) &&
           native_has_state(first, ATSPI_STATE_SELECTED) &&
           !native_has_state(second, ATSPI_STATE_FOCUSED));
    AtspiAccessible *palette = wait_for_choice(desktop, "Native command palette");
    GError *error = NULL;
    AtspiAccessible *field = atspi_accessible_get_child_at_index(palette, 0, &error);
    assert(field && !error);
    assert_native_text(field, "", 0, 0, 0);
    AtspiEditableText *editable = atspi_accessible_get_editable_text_iface(field);
    assert(editable && atspi_editable_text_set_text_contents(editable, "Save", &error) && !error);
    sleep_ms(150);
    assert_native_text(field, "Save", 4, 4, 4);
    assert(native_has_state(second, ATSPI_STATE_SELECTED));
    assert(atspi_editable_text_insert_text(editable, 4, "é", -1, &error) && !error);
    sleep_ms(150);
    assert_native_text(field, "Saveé", 5, 5, 5);
    assert(atspi_editable_text_delete_text(editable, 4, 5, &error) && !error);
    sleep_ms(150);
    assert_native_text(field, "Save", 4, 4, 4);
    AtspiAccessible *current = wait_for_choice(desktop, "Native save file");
    state = latest(output);
    assert(state.palette_activations == 1 && state.focus == cui_command_input_id(PALETTE));
    g_object_unref(editable);
    AtspiAccessible *checkbox = wait_for_choice(desktop, "Native checkbox");
    focus_choice(checkbox);
    sleep_ms(150);
    state = latest(output);
    assert(state.palette_activations == 1 && state.focus == 43);
    assert(!native_has_state(current, ATSPI_STATE_FOCUSED) &&
           native_has_state(current, ATSPI_STATE_SELECTED));
    assert_no_native_text(field);
    g_object_unref(current);
    g_object_unref(field);
    g_object_unref(palette);
    g_object_unref(checkbox);
    g_object_unref(disabled);
    g_object_unref(second);
    g_object_unref(first);
}
#endif

static AtspiAccessible *expect_dialog(AtspiAccessible *desktop, const char *name, AtspiRole role,
                                      bool modal) {
    AtspiAccessible *dialog = find(desktop, name, 0);
    assert(dialog && atspi_accessible_get_role(dialog, NULL) == role);
    AtspiStateSet *states = atspi_accessible_get_state_set(dialog);
    assert(atspi_state_set_contains(states, ATSPI_STATE_MODAL) == modal);
    g_object_unref(states);
    return dialog;
}
static void test_modal_visibility(AtspiAccessible *desktop, int commands, int output) {
    assert(write(commands, "S", 1) == 1);
    sleep_ms(150);
    AtspiAccessible *dialog = expect_dialog(desktop, "Native dialog", ATSPI_ROLE_DIALOG, false);
    AtspiAccessible *background = find(desktop, "Native button", 0);
    assert(background);
    g_object_unref(background);
    g_object_unref(dialog);

    assert(write(commands, "M", 1) == 1);
    sleep_ms(150);
    dialog = expect_dialog(desktop, "Native dialog", ATSPI_ROLE_DIALOG, true);
    assert(!find(desktop, "Native button", 0) && !find(desktop, "Native label", 0));
    AtspiAccessible *action = find(dialog, "Dialog action", 0);
    assert(action);
    g_object_unref(action);
    g_object_unref(dialog);

    assert(write(commands, "P", 1) == 1);
    sleep_ms(150);
    dialog = expect_dialog(desktop, "Native dialog", ATSPI_ROLE_DIALOG, true);
    AtspiAccessible *commands_popup = find(dialog, "Dialog commands", 0);
    assert(commands_popup && !find(desktop, "Native button", 0));
    g_object_unref(commands_popup);
    g_object_unref(dialog);

    assert(write(commands, "N", 1) == 1);
    sleep_ms(150);
    assert(!find(desktop, "Native dialog", 0) && !find(desktop, "Dialog action", 0));
    AtspiAccessible *nested = expect_dialog(desktop, "Native nested alert", ATSPI_ROLE_ALERT, true);
    action = find(nested, "Nested action", 0);
    assert(action);
    click(action);
    sleep_ms(150);
    assert(latest(output).modal_clicks == 1);
    g_object_unref(action);
    g_object_unref(nested);

    assert(write(commands, "M", 1) == 1);
    sleep_ms(150);
    assert(!find(desktop, "Native nested alert", 0) && !find(desktop, "Native button", 0));
    dialog = expect_dialog(desktop, "Native dialog", ATSPI_ROLE_DIALOG, true);
    action = find(dialog, "Dialog action", 0);
    assert(action);
    click(action);
    sleep_ms(150);
    assert(latest(output).modal_clicks == 2);
    g_object_unref(action);
    g_object_unref(dialog);

    assert(write(commands, "C", 1) == 1);
    sleep_ms(150);
    assert(!find(desktop, "Native dialog", 0));
    background = find(desktop, "Native button", 0);
    assert(background);
    g_object_unref(background);
}
static void wait_toggle_button(AtspiAccessible *button, AtspiRole role, bool pressed) {
    GError *error = NULL;
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        atspi_accessible_clear_cache_single(button);
        const AtspiRole current = atspi_accessible_get_role(button, &error);
        assert(!error);
        if (current == role && native_has_state(button, ATSPI_STATE_PRESSED) == pressed)
            return;
        sleep_ms(20);
    }
    assert(false && "AT-SPI did not publish the expected Button role and pressed state");
}

static void test_toggle_button(AtspiAccessible *desktop, int commands) {
    AtspiAccessible *button = find(desktop, "Pressable action", 0);
    assert(button);
    wait_toggle_button(button, ATSPI_ROLE_PUSH_BUTTON, false);
    assert(write(commands, "Y", 1) == 1);
    wait_toggle_button(button, ATSPI_ROLE_TOGGLE_BUTTON, false);
    click(button);
    wait_toggle_button(button, ATSPI_ROLE_TOGGLE_BUTTON, true);
    click(button);
    wait_toggle_button(button, ATSPI_ROLE_TOGGLE_BUTTON, false);
    assert(write(commands, "Z", 1) == 1);
    wait_toggle_button(button, ATSPI_ROLE_PUSH_BUTTON, false);
    g_object_unref(button);
}

int main(int argc, char **argv) {
    if (argc == 4 && strcmp(argv[1], "--provider") == 0)
        return provider(atoi(argv[2]), atoi(argv[3]));
    /* Private dbus-run-session only; do not change the desktop user's a11y setting. */
    assert(getenv("CUI_A11Y_PRIVATE_SESSION"));
    int command[2], output[2];
    assert(pipe(command) == 0 && pipe(output) == 0);
    pid_t child = fork();
    assert(child >= 0);
    if (child == 0) {
        close(command[1]);
        close(output[0]);
        char a[32], b[32];
        snprintf(a, sizeof(a), "%d", command[0]);
        snprintf(b, sizeof(b), "%d", output[1]);
        execl(argv[0], argv[0], "--provider", a, b, (char *)NULL);
        _exit(127);
    }
    close(command[0]);
    close(output[1]);
    assert(fcntl(output[0], F_SETFL, O_NONBLOCK) != -1);
    assert(atspi_init() == 0);
    atspi_set_timeout(2000, 2000);
    AtspiAccessible *desktop = atspi_get_desktop(0), *button = NULL, *checkbox = NULL;
    assert(desktop);
    for (unsigned i = 0; i < 200 && !button; ++i) {
        while (g_main_context_iteration(NULL, FALSE)) {
        }
        atspi_accessible_clear_cache(desktop);
        button = find(desktop, "Native button", 0);
        if (!button)
            sleep_ms(50);
    }
    assert(button);
    checkbox = find(desktop, "Native checkbox", 0);
    assert(checkbox);
    GError *error = NULL;
    assert(atspi_accessible_get_role(button, &error) == ATSPI_ROLE_PUSH_BUTTON && !error);
    assert(atspi_accessible_get_role(checkbox, &error) == ATSPI_ROLE_CHECK_BOX && !error);
    AtspiComponent *component = atspi_accessible_get_component_iface(button);
    assert(component);
    AtspiRect *rect = atspi_component_get_extents(component, ATSPI_COORD_TYPE_SCREEN, &error);
    assert(rect && !error && rect->x == 80 && rect->y == 110 && rect->width == 100 &&
           rect->height == 30);
    g_free(rect);
    assert(atspi_component_grab_focus(component, &error) && !error);
    sleep_ms(150);
    report state = latest(output[0]);
    assert(state.focus == 42 && state.clicks == 0);
    click(button);
    sleep_ms(150);
    state = latest(output[0]);
    assert(state.clicks == 1);
    click(checkbox);
    sleep_ms(150);
    state = latest(output[0]);
    assert(state.checked && state.clicks == 1);
    atspi_accessible_clear_cache_single(checkbox);
    AtspiStateSet *states = atspi_accessible_get_state_set(checkbox);
    assert(atspi_state_set_contains(states, ATSPI_STATE_CHECKED));
    g_object_unref(states);
    assert_checkbox_relations(checkbox, true);
    AtspiAccessible *time = find(desktop, "Departure time", 0);
    assert(time && atspi_accessible_get_role(time, &error) == ATSPI_ROLE_DATE_EDITOR && !error);
    char *description = atspi_accessible_get_description(time, &error);
    assert(!error && description && !strcmp(description, "٠٩:٣٠"));
    g_free(description);
    AtspiAccessible *minute = find(time, "Departure minute", 0);
    assert(minute && atspi_accessible_get_role(minute, &error) == ATSPI_ROLE_SPIN_BUTTON && !error);
    AtspiValue *minute_value = atspi_accessible_get_value_iface(minute);
    assert(minute_value && atspi_value_get_current_value(minute_value, &error) == 30 && !error);
    assert(atspi_value_get_minimum_value(minute_value, &error) == 0 && !error);
    assert(atspi_value_get_maximum_value(minute_value, &error) == 59 && !error);
#ifdef CUI_A11Y_TEST_CHOICES
    assert(atspi_value_get_minimum_increment(minute_value, &error) == 1 && !error);
    assert(atspi_value_set_current_value(minute_value, 41.6, &error) && !error);
    sleep_ms(150);
    state = latest(output[0]);
    assert(state.departure_changes == 1 && state.departure_minute == 42 && state.focus == 42);
    assert(atspi_value_get_current_value(minute_value, &error) == 42 && !error);
    description = atspi_accessible_get_description(time, &error);
    assert(!error && description && !strcmp(description, "٠٩:٤٢"));
    g_free(description);
    assert(write(command[1], "Q", 1) == 1);
    sleep_ms(150);
    atspi_accessible_clear_cache_single(minute);
    states = atspi_accessible_get_state_set(minute);
    assert(atspi_state_set_contains(states, ATSPI_STATE_READ_ONLY));
    g_object_unref(states);
    (void)atspi_value_set_current_value(minute_value, 7, &error);
    g_clear_error(&error);
    sleep_ms(150);
    state = latest(output[0]);
    assert(state.departure_changes == 1 && state.departure_minute == 42 && state.focus == 42);
#endif
    g_object_unref(minute_value);

    AtspiAccessible *volume = find(desktop, "Native volume", 0);
    AtspiAccessible *passive = find(desktop, "Passive slider", 0);
    assert(volume && passive);
    AtspiValue *value = atspi_accessible_get_value_iface(volume);
    assert(value);
    assert(atspi_value_get_minimum_value(value, &error) == 0 && !error);
    assert(atspi_value_get_maximum_value(value, &error) == 1 && !error);
    assert(atspi_value_get_current_value(value, &error) == .25 && !error);
    states = atspi_accessible_get_state_set(passive);
    assert(atspi_state_set_contains(states, ATSPI_STATE_READ_ONLY));
    assert(atspi_state_set_contains(states, ATSPI_STATE_ENABLED));
    assert(atspi_state_set_contains(states, ATSPI_STATE_SENSITIVE));
    g_object_unref(states);
    assert(atspi_value_set_current_value(value, .75, &error) && !error);
    sleep_ms(150);
    state = latest(output[0]);
    assert(state.slider_requests == 1 && state.slider_request == .75 && state.slider_value == 70);
    assert(state.focus == 42 && state.clicks == 1);
    assert(atspi_value_get_current_value(value, &error) == .75 && !error);
    assert(atspi_value_set_current_value(value, .5, &error) && !error);
    sleep_ms(150);
    state = latest(output[0]);
    assert(state.slider_requests == 2 && state.slider_request == .5 && state.slider_value == 70);
    assert(atspi_value_get_current_value(value, &error) == .75 && !error);
    g_object_unref(value);
    g_object_unref(passive);
    g_object_unref(volume);
    AtspiComponent *minute_component = atspi_accessible_get_component_iface(minute);
    assert(minute_component && atspi_component_grab_focus(minute_component, &error) && !error);
    sleep_ms(150);
    state = latest(output[0]);
    assert(state.focus == DEPARTURE && state.clicks == 1 && state.slider_requests == 2);
    atspi_accessible_clear_cache_single(minute);
    states = atspi_accessible_get_state_set(minute);
    assert(atspi_state_set_contains(states, ATSPI_STATE_FOCUSED));
    g_object_unref(states);
    g_object_unref(minute_component);
    g_object_unref(minute);
    g_object_unref(time);
    test_toggle_button(desktop, command[1]);
    test_focused_text(desktop, command[1], output[0]);
#ifdef CUI_A11Y_TEST_CHOICES
    test_disclosure_marker(button, command[1]);
    test_rating_value(desktop, command[1], output[0]);
    test_divider_value(desktop, command[1], output[0]);
    test_sheet_value(desktop, command[1], output[0]);
    test_choice_controls(desktop, command[1], output[0]);
    test_combobox(desktop, command[1], output[0]);
    test_hover_card(desktop, command[1]);
    test_popover(desktop, command[1]);
    test_date_picker(desktop, command[1], output[0]);
    test_command_palette(desktop, command[1], output[0]);
    /* The modal DatePicker retired the original background node. */
    g_object_unref(button);
    button = wait_for_choice(desktop, "Native button");
#endif
    availability_log availability = {.node = button};
    AtspiEventListener *listener =
        atspi_event_listener_new(record_availability, &availability, NULL);
    assert(listener && atspi_event_listener_register(listener, enabled_event, &error) && !error);
    assert(atspi_event_listener_register(listener, sensitive_event, &error) && !error);
    assert_availability(button, true);
    assert(write(command[1], "d", 1) == 1);
    wait_for_availability_events(&availability, 1);
    assert_availability(button, false);
    AtspiAction *actions = atspi_accessible_get_action_iface(button);
    if (actions) {
        assert(atspi_action_get_n_actions(actions, &error) == 0 && !error);
        g_object_unref(actions);
    }
    assert(write(command[1], "n", 1) == 1);
    wait_for_availability_events(&availability, 2);
    assert_availability(button, true);
    assert(atspi_event_listener_deregister(listener, enabled_event, &error) && !error);
    assert(atspi_event_listener_deregister(listener, sensitive_event, &error) && !error);
    g_object_unref(listener);
    assert(write(command[1], "r", 1) == 1);
    sleep_ms(150);
    AtspiAccessible *removed = find(desktop, "Native button", 0);
    assert(!removed);
    g_object_unref(checkbox);
    checkbox = wait_for_choice(desktop, "Native checkbox");
    assert(checkbox);
    assert_checkbox_relations(checkbox, false);
    assert(write(command[1], "n", 1) == 1);
    sleep_ms(150);
    assert_checkbox_relations(checkbox, true);
    test_modal_visibility(desktop, command[1], output[0]);
    AtspiAccessible *replacement = find(desktop, "Native button", 0);
    assert(replacement);
    assert_availability(replacement, true);
    click(replacement);
    sleep_ms(150);
    state = latest(output[0]);
    assert(state.clicks == 2);
    assert(write(command[1], "h", 1) == 1);
    sleep_ms(100);
    click(replacement);
    sleep_ms(150);
    state = latest(output[0]);
    assert(state.pending == 1 && state.clicks == 2); /* real native action pending at teardown */
    assert(write(command[1], "q", 1) == 1);
    int status = 0;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    g_object_unref(replacement);
    g_object_unref(component);
    g_object_unref(checkbox);
    g_object_unref(button);
    g_object_unref(desktop);
    close(command[1]);
    close(output[0]);
    atspi_exit();
    puts("native AT-SPI roles/bounds/focus/actions/state/removal passed");
    return 0;
}
