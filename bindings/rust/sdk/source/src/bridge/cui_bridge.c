/* SPDX-License-Identifier: MIT */
#include "../base/cui_color_hsla_entry_internal.h"
#include "../base/cui_command_events_private.h"
#include "../base/cui_dialog_internal.h"
#include "../base/cui_dock_restore_internal.h"
#include "../base/cui_kbd_internal.h"
#include "../base/cui_picker_composition_internal.h"
#include "../base/cui_picker_observer_internal.h"
#include "../base/cui_table_internal.h"
#include "../base/cui_tree_drop_internal.h"
#include "../components/cui_chart_focus_internal.h"
#include "../components/cui_choice_internal.h"
#include "../components/cui_color_picker_popup_internal.h"
#include "../components/cui_date_picker_actions_internal.h"
#include "../components/cui_dialog_composition_internal.h"
#include "../components/cui_dock_close_internal.h"
#include "../components/cui_media_internal.h"
#include "../components/cui_picker_paint_internal.h"
#include "../components/cui_settings_appearance_internal.h"
#include "../components/cui_status_internal.h"
#include "../components/cui_tree_paint_internal.h"
#include "../core/cui_column_width_internal.h"
#include "../core/cui_focus_entry_internal.h"
#include "../core/cui_layout_bounds_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "../core/cui_virtual_capture_internal.h"
#include "cui/cui_bridge_chart.h"
#include "cui/cui_bridge_draw_v2.h"
#include "cui/cui_bridge_plot.h"
#include "cui/cui_command_events.h"
#include "cui/cui_date_time_picker.h"
#include "cui/cui_dialog_composition_styled.h"
#include "cui/cui_form_events.h"
#include "cui/cui_hover_card_extended.h"
#include "cui/cui_kbd.h"
#include "cui/cui_media.h"
#include "cui/cui_message.h"
#include "cui/cui_picker_events.h"
#include "cui/cui_responsive.h"
#include "cui/cui_settings_events.h"
#include "cui/cui_sidebar_events.h"
#include "cui/cui_stepper_presentation.h"
#include "cui/cui_table_events.h"
#include "cui/cui_tree_events.h"
#include "cui_bridge_internal.h"
#include <limits.h>
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert((int)CUI_BRIDGE_DATE_PICKER_DELETE_OFF_V1 == (int)CUI_DATE_PICKER_DELETE_OFF &&
                   (int)CUI_BRIDGE_DATE_PICKER_DELETE_TRIGGER_V1 ==
                       (int)CUI_DATE_PICKER_DELETE_TRIGGER &&
                   (int)CUI_BRIDGE_DATE_PICKER_DELETE_SCOPE_V1 == (int)CUI_DATE_PICKER_DELETE_SCOPE,
               "retained DatePicker Delete policy matches the action reducer");
_Static_assert(CUI_BRIDGE_DATE_PICKER_PRESET_LIMIT_V1 <= CUI_DATE_PICKER_PRESET_LIMIT &&
                   CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1 <= CUI_DATE_PICKER_LABEL_LIMIT,
               "retained DatePicker options fit the action reducer");
_Static_assert(CUI_BRIDGE_DATE_PICKER_ENTRY_TEXT_BYTES_V1 <= CUI_DATE_PATTERN_OUTPUT_LIMIT,
               "retained validation messages fit the date editor");
_Static_assert((int)CUI_BRIDGE_DATE_TIME_MINUTE_V1 == (int)CUI_DATE_TIME_MINUTE &&
                   (int)CUI_BRIDGE_DATE_TIME_SECOND_V1 == (int)CUI_DATE_TIME_SECOND,
               "retained DateTime precision matches the shared reducer");
_Static_assert(CUI_BRIDGE_COLOR_PICKER_PALETTE_LIMIT_V1 <= CUI_COLOR_PICKER_POPUP_MAX_SWATCHES,
               "retained palette fits the shared picker");
_Static_assert(sizeof(cui_bridge_color_picker_popup_notice_v1) <=
                       sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_color_picker_popup_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "ColorPicker popup must preserve the V1 payload union");

struct bridge_color_popup {
    cui_color_picker_popup_state state;
    cui_color_hsla palette[CUI_BRIDGE_COLOR_PICKER_PALETTE_LIMIT_V1];
    uint32_t palette_count, flags;
};

static void bridge_free_color_popup(bridge_color_popup *popup) {
    if (popup) {
        cui_color_hsla_entry_destroy(&popup->state.entry);
        free(popup);
    }
}

typedef struct {
    cui_id id;
    cui_date_picker_value value;
    uint32_t label_length;
    char label[CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1 + 1];
} bridge_date_preset;

struct bridge_date_actions {
    cui_date_picker_actions_state state;
    cui_id clear_id;
    uint32_t cleanable, delete_policy, preset_count, clear_label_length;
    char clear_label[CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1 + 1];
    bridge_date_preset presets[CUI_BRIDGE_DATE_PICKER_PRESET_LIMIT_V1];
};

struct bridge_date_entry {
    cui_id single_id, range_id;
    cui_bridge_date_picker_entry_config_v1 config;
};

typedef struct {
    cui_id id;
    cui_date_time_value value;
    bool has_time;
    uint32_t label_length;
    char label[CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1 + 1];
} bridge_date_time_preset;

struct bridge_date_time {
    cui_date_time_picker_state state;
    cui_date_time_value value;
    cui_bridge_date_time_picker_config_v1 config;
    cui_id clear_id;
    bridge_date_time_preset presets[CUI_BRIDGE_DATE_PICKER_PRESET_LIMIT_V1];
};

struct bridge_date_availability {
    cui_date minimum, maximum;
    uint32_t blackout_count;
    cui_date_selection blackouts[];
};

struct bridge_hover_card_owned {
    cui_bridge_hover_card_config_v1 config;
    cui_hover_card_contact contact;
};
struct bridge_popover_owned {
    cui_bridge_popover_config_v1 config;
    uint64_t secondary_frame;
    bool secondary_pressed;
};
enum { BRIDGE_GROUP_MAX_ITEMS = 64, BRIDGE_EDIT_TEXT_CAPACITY = 4097, BRIDGE_NODE_LIMIT = 1024 };
struct bridge_command_groups {
    cui_command_item items[BRIDGE_GROUP_MAX_ITEMS];
    cui_command_index paths[BRIDGE_GROUP_MAX_ITEMS];
    size_t action_count;
};
struct bridge_tabs_owned {
    cui_bridge_tabs_layout_v1 layout;
    cui_tab_scroll_state scroll;
    cui_tab_overflow overflow;
    cui_tab_drag_state drag;
    cui_id last_focus;
    bool drag_enabled, keyboard_reorder;
};
struct bridge_dialog_owned {
    cui_bridge_dialog_config_v1 config;
    cui_dialog_layout_v1 layout;
    cui_dialog_refinement_v1 style;
};
struct bridge_text_view_owned {
    cui_text_view_state state;
    char *source, *rendered;
    cui_text_view_mapping *mapping;
    cui_text_view_span *spans;
    cui_text_view_block *blocks;
    cui_text_view_glyph *glyphs;
};
enum { BRIDGE_CHART_LABEL_BYTES = 128 };
typedef struct {
    cui_chart_series views[CUI_BRIDGE_CHART_MAX_EXTRA_SERIES_V1];
    double values[CUI_BRIDGE_CHART_MAX_EXTRA_SERIES_V1][CUI_BRIDGE_CHART_MAX_DATA_V1];
    char names[CUI_BRIDGE_CHART_MAX_EXTRA_SERIES_V1][BRIDGE_CHART_LABEL_BYTES + 1];
} bridge_chart_series_owned;
enum { BRIDGE_PLOT_POINT_LIMIT = 256, BRIDGE_PLOT_AXIS_TICKS = 16 };

typedef struct {
    cui_bridge_plot_point value;
    float x, y;
    uint16_t index;
} bridge_plot_painted_point;

typedef struct {
    uint64_t frame;
    float radius;
    uint16_t count;
    bridge_plot_painted_point points[BRIDGE_PLOT_POINT_LIMIT];
} bridge_plot_picking;

typedef struct {
    double value;
    char label[CUI_BRIDGE_PLOT_MAX_AXIS_LABEL_BYTES_V1 + 1];
    bool numeric_label;
} bridge_plot_owned_tick;

typedef struct {
    uint32_t count;
    bridge_plot_owned_tick items[];
} bridge_plot_owned_ticks;

struct bridge_plot_viewport_owned {
    cui_plot_viewport viewport;
    cui_plot_viewport_options navigation;
    cui_plot_touch_policy touch_policy;
    cui_size painted_extent;
    uint64_t input_frame, bounds_frame, point_frame;
    bridge_plot_picking *picking;
    cui_bridge_plot_axes_v1 axes;
    bridge_plot_owned_ticks *authored_ticks[2];
    uint32_t point_index;
    float hover_radius;
    bool point_navigation;
};

static void bridge_plot_free_viewport(bridge_plot_viewport_owned *owned) {
    if (owned) {
        free(owned->picking);
        free(owned->authored_ticks[CUI_BRIDGE_PLOT_X_AXIS_V1]);
        free(owned->authored_ticks[CUI_BRIDGE_PLOT_Y_AXIS_V1]);
        free(owned);
    }
}

struct bridge_chart_tooltip_owned {
    cui_chart_tooltip_build_fn build;
    void *user;
    bool has_style;
    cui_chart_tooltip_style style;
};

struct bridge_chart_owned {
    cui_chart_state state;
    cui_chart_datum data[CUI_BRIDGE_CHART_MAX_DATA_V1];
    char *labels[CUI_BRIDGE_CHART_MAX_DATA_V1];
    char primary_name[BRIDGE_CHART_LABEL_BYTES + 1];
    cui_color primary_color;
    bridge_chart_series_owned *series;
    cui_chart_link *links;
    double *sankey_throughput;
    uint32_t count, series_count, link_count;
    cui_chart_kind kind;
    bool model_v1;
    unsigned width, height;
    uint64_t activation_frame, navigation_frame;
    uint32_t navigation_index;
    cui_chart_focus_readout focus_readout;
    char focus_text[BRIDGE_CHART_LABEL_BYTES + 48];
    unsigned activation_width, activation_height;
    cui_chart_sankey_margins activation_margins;
};
enum { BRIDGE_SIDEBAR_SIBLING_LIMIT = 64, BRIDGE_SIDEBAR_DEPTH_LIMIT = 32 };
struct bridge_sidebar_owned {
    cui_sidebar_cache cache[BRIDGE_SIDEBAR_SIBLING_LIMIT];
    cui_sidebar_menu_item *menu;
    size_t menu_capacity;
};
struct bridge_speech_owned {
    cui_speech_state state;
    cui_speech_sink sink;
    char transcript[4097];
    cui_speech_message messages[64];
    unsigned char queue[8192];
    cui_bridge_node_record *node;
};
struct bridge_questionnaire_owned {
    cui_questionnaire_state state;
    cui_questionnaire_item items[16];
    cui_questionnaire_choice choices[256];
    cui_questionnaire_item_runtime item_runtime[16];
    cui_questionnaire_choice_runtime choice_runtime[256];
    uint32_t question_slots[16], choice_slots[256];
    uint32_t count, choice_count, last_item, last_event;
    cui_bridge_node_record *node;
};
struct bridge_dock_toolbar_layout {
    cui_size extent, window;
    cui_id group;
    uint64_t frame;
    unsigned built_in_count;
    bool dirty, suspended;
};
struct bridge_dock_owned {
    cui_dock *model;
    cui_dock_view *view;
    cui_rect allocation;
    cui_dock_panel panels[64];
    uint32_t slots[64], count;
    cui_bridge_node_record *node;
    bool initialized, live_panels, refresh_panels;
};
enum { BRIDGE_ROOT_PADDING = 16 };
enum {
    BRIDGE_SETTINGS_PAGE_LIMIT = 8,
    BRIDGE_SETTINGS_GROUP_LIMIT = 32,
    BRIDGE_SETTINGS_CHOICE_LIMIT = 64
};
typedef struct {
    cui_bridge_node_record *field;
    cui_settings_dropdown_state dropdown;
    cui_id selected;
    size_t count;
    uint32_t slots[BRIDGE_SETTINGS_CHOICE_LIMIT];
    cui_choice_item choices[BRIDGE_SETTINGS_CHOICE_LIMIT];
    cui_menu_entry entries[BRIDGE_SETTINGS_CHOICE_LIMIT];
    bool checked[BRIDGE_SETTINGS_CHOICE_LIMIT];
} bridge_settings_select;

struct bridge_settings_owned {
    cui_settings_state state;
    cui_settings_page_state page_state[BRIDGE_SETTINGS_PAGE_LIMIT];
    cui_setting_page pages[BRIDGE_SETTINGS_PAGE_LIMIT];
    cui_setting_group groups[BRIDGE_SETTINGS_GROUP_LIMIT];
    cui_setting_item items[128];
    uint32_t page_slots[BRIDGE_SETTINGS_PAGE_LIMIT], group_slots[BRIDGE_SETTINGS_GROUP_LIMIT];
    uint32_t field_slots[128];
    uint8_t field_pages[128], field_groups[128], field_items[128];
    char *defaults[128];
    bridge_settings_select *selects[128];
    uint64_t last_frame;
    uint32_t page_count, group_count, field_count;
    cui_settings_virtual *workspace;
    uint32_t overscan, mounted_groups;
    bool virtualized;
    char query[257];
    cui_bridge_node_record *node;
    bool initialized;
};
static void bridge_change(cui_bridge_app *app, uint32_t slot);
static bool bridge_inside_settings(const cui_bridge_app *, const cui_bridge_node_record *);
static void bridge_settings_field_change(void *user) {
    cui_bridge_node_record *field = user;
    bridge_change(field->owner, field->own_slot);
}
static void bridge_questionnaire_event(const cui_questionnaire_state *state,
                                       cui_questionnaire_event event, void *user) {
    bridge_questionnaire_owned *owned = user;
    cui_bridge_node_record *node = owned->node;
    owned->last_item = event.item < UINT32_MAX ? (uint32_t)event.item : UINT32_MAX;
    owned->last_event = (uint32_t)event.kind;
    node->value = event.kind;
    node->checked = state->complete;
    bridge_change(node->owner, node->own_slot);
}
static cui_speech_error bridge_speech_recognizer_start(void *user, cui_speech_sink sink,
                                                       void **session) {
    bridge_speech_owned *speech = user;
    speech->sink = sink;
    *session = speech;
    return CUI_SPEECH_OK;
}
static void bridge_speech_audio(void *user, void *session, const int16_t *samples, size_t count) {
    (void)user;
    (void)session;
    (void)samples;
    (void)count;
}
static void bridge_speech_finish_provider(void *user, void *session) {
    (void)user;
    (void)session;
}
static void bridge_speech_close_provider(void *user, void *session) {
    (void)user;
    (void)session;
}
static cui_speech_error bridge_speech_input_start(void *user, cui_speech_format format,
                                                  cui_speech_sink sink, void **capture) {
    (void)format;
    (void)sink;
    *capture = user;
    return CUI_SPEECH_OK;
}
static void bridge_speech_event(void *user, cui_speech_event event) {
    bridge_speech_owned *speech = user;
    cui_bridge_node_record *node = speech->node;
    node->checked = speech->state.status != CUI_SPEECH_IDLE;
    node->value = event.type;
    bridge_change(node->owner, node->own_slot);
}
static bridge_speech_owned *bridge_speech_create(cui_bridge_node_record *node) {
    bridge_speech_owned *speech = calloc(1, sizeof *speech);
    if (!speech)
        return NULL;
    speech->node = node;
    cui_speech_workspace workspace = {.transcript = speech->transcript,
                                      .transcript_capacity = sizeof speech->transcript,
                                      .messages = speech->messages,
                                      .message_capacity = 64,
                                      .queue_bytes = speech->queue,
                                      .queue_capacity = sizeof speech->queue};
    cui_speech_recognizer recognizer = {.user = speech,
                                        .start = bridge_speech_recognizer_start,
                                        .push_audio = bridge_speech_audio,
                                        .finish = bridge_speech_finish_provider,
                                        .close = bridge_speech_close_provider};
    cui_speech_input input = {
        .user = speech, .start = bridge_speech_input_start, .close = bridge_speech_close_provider};
    if (!cui_speech_init(&speech->state, workspace, recognizer, input, bridge_speech_event,
                         speech)) {
        free(speech);
        return NULL;
    }
    return speech;
}
enum {
    BRIDGE_DATA_TABLE_LEGACY_ROWS = 32,
    BRIDGE_DATA_TABLE_MAX_ROWS = 10000,
    BRIDGE_DATA_TABLE_MAX_COLUMNS = 16,
    BRIDGE_DATA_TABLE_MAX_GROUP_LEVELS = 16,
    BRIDGE_DATA_TABLE_ROW_HEADING = 0,
    BRIDGE_DATA_TABLE_EMPTY_CONTENT = BRIDGE_DATA_TABLE_MAX_COLUMNS + 1,
    BRIDGE_DATA_TABLE_LOADING_CONTENT,
    BRIDGE_DATA_TABLE_GROUP_CONTENT,
    BRIDGE_DATA_TABLE_SUMMARY_FOOTER = BRIDGE_DATA_TABLE_GROUP_CONTENT +
        BRIDGE_DATA_TABLE_MAX_GROUP_LEVELS * BRIDGE_DATA_TABLE_MAX_COLUMNS,
    BRIDGE_DATA_TABLE_MAX_TEXT = 128,
    BRIDGE_DATA_TABLE_MAX_SELECTION = 4096
};
static const size_t bridge_data_table_budget = (size_t)32 * 1024 * 1024;
static const size_t bridge_data_table_selection_budget = (size_t)4 * 1024 * 1024;

static size_t bridge_data_table_selection_bytes(size_t capacity) {
    return 3 * capacity * sizeof(cui_table_selection);
}

static size_t bridge_data_table_set_snapshot_bytes(size_t before, size_t after) {
    return sizeof(bridge_data_table_set_snapshot) +
           (before + after) * sizeof(cui_bridge_data_table_selection_pair_v1);
}

_Static_assert(sizeof(cui_bridge_data_table_load_more_v1) == 32 &&
                   offsetof(cui_bridge_data_table_load_more_v1, row_count) == 8 &&
                   offsetof(cui_bridge_data_table_load_more_v1, reserved) == 28,
               "DataTable load-more V1 ABI");
_Static_assert(sizeof(cui_bridge_data_table_page_request_v1) == 40 &&
                   offsetof(cui_bridge_data_table_page_request_v1, viewport) == 8,
               "DataTable page request V1 ABI");
static atomic_flag bridge_page_id_gate = ATOMIC_FLAG_INIT;
static uint64_t bridge_next_page_id = 1;

static uint64_t bridge_data_table_page_id(void) {
    while (atomic_flag_test_and_set_explicit(&bridge_page_id_gate, memory_order_acquire)) {
    }
    const uint64_t id = bridge_next_page_id;
    if (id)
        ++bridge_next_page_id;
    atomic_flag_clear_explicit(&bridge_page_id_gate, memory_order_release);
    return id;
}

typedef struct {
    size_t bytes, level_count;
    cui_table_group_row levels[BRIDGE_DATA_TABLE_MAX_GROUP_LEVELS];
    cui_table_column_group groups[];
} bridge_data_table_groups;

struct bridge_data_table_owned {
    bridge_data_table_groups *groups;
    cui_table_model *model;
    cui_table_state state;
    cui_table_row *rows;
    cui_table_column columns[BRIDGE_DATA_TABLE_MAX_COLUMNS];
    cui_str *cells;
    char *strings;
    size_t charged_bytes;
    uint32_t row_count, column_count, row_capacity;
    float viewport_width, viewport_height;
    float row_header_width;
    cui_bridge_data_table_load_more_v1 load_more;
    uint64_t page_id;
    bridge_data_table_owned *next_load_more;
    uint32_t load_more_threshold;
    bool load_more_enabled, load_more_staged, interaction_capture, column_event_capture;
    bool selection_set_capture, row_header_event_capture, loading, keyed;
};
static void bridge_data_table_clear_load_more(bridge_data_table_owned *table) {
    table->load_more.frame = 0;
    table->state.load_pending = false;
}
static void bridge_data_table_finish_load_more(cui_bridge_app *app, cui_bridge_status status) {
    while (app->staged_table_load_more) {
        bridge_data_table_owned *table = app->staged_table_load_more;
        app->staged_table_load_more = table->next_load_more;
        table->next_load_more = NULL;
        table->load_more_staged = false;
        if (status != CUI_BRIDGE_OK)
            bridge_data_table_clear_load_more(table);
    }
}
static void bridge_data_table_free_groups(cui_bridge_app *app, bridge_data_table_groups *groups) {
    if (!groups)
        return;
    app->data_table_capacity_bytes -= groups->bytes;
    free(groups);
}

static void bridge_data_table_free(cui_bridge_app *app, bridge_data_table_owned *table) {
    if (!table)
        return;
    app->data_table_capacity_bytes -=
        table->charged_bytes + cui_table_column_padding_bytes_internal(table->model);
    bridge_data_table_free_groups(app, table->groups);
    if (table->state.selection)
        app->data_table_selection_bytes -=
            bridge_data_table_selection_bytes(table->state.selection_capacity);
    free(table->state.selection);
    cui_table_destroy(table->model);
    free(table->rows);
    free(table->cells);
    free(table->strings);
    free(table);
}
static void bridge_chart_clear_rich(bridge_chart_owned *chart) {
    free(chart->series);
    free(chart->links);
    free(chart->sankey_throughput);
    chart->sankey_throughput = NULL;
    chart->series = NULL;
    chart->links = NULL;
    chart->series_count = chart->link_count = 0;
    chart->primary_name[0] = '\0';
    chart->primary_color = (cui_color){0};
    chart->model_v1 = false;
}

static void bridge_chart_free(bridge_chart_owned *chart) {
    if (!chart)
        return;
    for (size_t i = 0; i < chart->count; i++)
        free(chart->labels[i]);
    bridge_chart_clear_rich(chart);
    free(chart->state.pixels);
    free(chart);
}
static void bridge_text_view_free(bridge_text_view_owned *owned) {
    if (!owned)
        return;
    free(owned->source);
    free(owned->rendered);
    free(owned->mapping);
    free(owned->spans);
    free(owned->blocks);
    free(owned->glyphs);
    free(owned);
}
static bridge_text_view_owned *bridge_text_view_create(void) {
    bridge_text_view_owned *owned = calloc(1, sizeof *owned);
    if (!owned)
        return NULL;
    owned->source = calloc(4097, 1);
    owned->rendered = calloc(8192, 1);
    owned->mapping = calloc(8192, sizeof *owned->mapping);
    owned->spans = calloc(2048, sizeof *owned->spans);
    owned->blocks = calloc(1024, sizeof *owned->blocks);
    owned->glyphs = calloc(8192, sizeof *owned->glyphs);
    if (!owned->source || !owned->rendered || !owned->mapping || !owned->spans || !owned->blocks ||
        !owned->glyphs ||
        !cui_text_view_init(&owned->state,
                            (cui_text_view_workspace){.source = owned->source,
                                                      .source_capacity = 4097,
                                                      .rendered = owned->rendered,
                                                      .rendered_capacity = 8192,
                                                      .mapping = owned->mapping,
                                                      .mapping_capacity = 8192,
                                                      .spans = owned->spans,
                                                      .span_capacity = 2048,
                                                      .blocks = owned->blocks,
                                                      .block_capacity = 1024,
                                                      .glyphs = owned->glyphs,
                                                      .glyph_capacity = 8192},
                            CUI_TEXT_VIEW_MARKDOWN)) {
        bridge_text_view_free(owned);
        return NULL;
    }
    return owned;
}

static cui_text_view_error bridge_text_view_document(cui_bridge_node_record *node, cui_str text) {
    cui_text_view_state *state = &node->text_view->state;
    cui_text_view_error result = cui_text_view_set_text(state, text);
    if (result == CUI_TEXT_VIEW_OK && node->settings_description_content)
        for (size_t i = 0; i < state->span_count; i++)
            state->workspace.spans[i].link = (cui_text_view_range){0};
    return result;
}

static cui_notification_entry *bridge_notification_entry(cui_bridge_app *app, cui_id id) {
    if (!app->notifications)
        return NULL;
    for (size_t i = 0; i < app->notifications->count; i++)
        if (app->notifications->entries[i].notification.id.key == id)
            return &app->notifications->entries[i];
    return NULL;
}

#ifndef CUI_BRIDGE_WITH_SDL
cui_bridge_status cui_bridge_native_run(cui_bridge_app *app, cui_bridge_run_callback callback,
                                        void *user) {
    (void)app;
    (void)callback;
    (void)user;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status cui_bridge_native_create(cui_bridge_app *app, const char *title,
                                           const char *font_path, cui_config *config,
                                           bool initially_hidden) {
    (void)app;
    (void)title;
    (void)font_path;
    (void)config;
    (void)initially_hidden;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
void cui_bridge_native_destroy(cui_bridge_app *app) {
    (void)app;
}
cui_bridge_status cui_bridge_native_poll(cui_bridge_app *app) {
    (void)app;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status cui_bridge_native_render(cui_bridge_app *app, const cui_draw_list *list) {
    (void)app;
    (void)list;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status cui_bridge_native_set_font_fallbacks(cui_bridge_app *app,
                                                       const char *const *paths, uint32_t count) {
    (void)app;
    (void)paths;
    (void)count;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status cui_bridge_native_clipboard_set(cui_bridge_app *app, cui_str text) {
    (void)app;
    (void)text;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status cui_bridge_native_clipboard_get(cui_bridge_app *app, char *out, uint32_t capacity,
                                                  uint32_t *length) {
    (void)app;
    (void)out;
    (void)capacity;
    (void)length;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status cui_bridge_native_set_window_visible(cui_bridge_app *app, uint32_t visible) {
    (void)app;
    (void)visible;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status cui_bridge_native_get_window_visible(cui_bridge_app *app, uint32_t *visible) {
    (void)app;
    (void)visible;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status cui_bridge_native_set_window_close_guard(cui_bridge_app *app, bool enabled) {
    (void)app;
    (void)enabled;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status
cui_bridge_native_get_window_close_request(cui_bridge_app *app,
                                           cui_bridge_window_close_request_v1 *out) {
    (void)app;
    (void)out;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
cui_bridge_status cui_bridge_native_resolve_window_close_request(cui_bridge_app *app,
                                                                 uint64_t request_id, bool allow) {
    (void)app;
    (void)request_id;
    (void)allow;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
#endif

static cui_size bridge_measure(void *user, cui_str text, float size) {
    (void)user;
    return (cui_size){(float)text.length * size * .55f, size};
}
static cui_bridge_status bridge_utf8_limit(const char *s, size_t maximum, size_t *length) {
    if (!s)
        return CUI_BRIDGE_INVALID_UTF8;
    size_t n = 0;
    while (s[n] && n <= maximum)
        n++;
    if (n > maximum)
        return CUI_BRIDGE_CAPACITY;
    for (size_t i = 0; i < n;) {
        unsigned c = (unsigned char)s[i++];
        if (c < 0x80)
            continue;
        unsigned extra;
        uint32_t scalar, minimum;
        if (c >= 0xc2 && c <= 0xdf) {
            extra = 1;
            scalar = c & 31;
            minimum = 0x80;
        } else if (c >= 0xe0 && c <= 0xef) {
            extra = 2;
            scalar = c & 15;
            minimum = 0x800;
        } else if (c >= 0xf0 && c <= 0xf4) {
            extra = 3;
            scalar = c & 7;
            minimum = 0x10000;
        } else
            return CUI_BRIDGE_INVALID_UTF8;
        if (extra > n - i)
            return CUI_BRIDGE_INVALID_UTF8;
        while (extra--) {
            unsigned b = (unsigned char)s[i++];
            if ((b & 0xc0) != 0x80)
                return CUI_BRIDGE_INVALID_UTF8;
            scalar = (scalar << 6) | (b & 63);
        }
        if (scalar < minimum || scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff))
            return CUI_BRIDGE_INVALID_UTF8;
    }
    *length = n;
    return CUI_BRIDGE_OK;
}
static bool bridge_utf8(const char *s, size_t *length) {
    return bridge_utf8_limit(s, 4096, length) == CUI_BRIDGE_OK;
}
static cui_bridge_status bridge_copy(const char *s, char **out) {
    size_t n = 0;
    if (!bridge_utf8(s, &n))
        return CUI_BRIDGE_INVALID_UTF8;
    char *copy = malloc(n + 1);
    if (!copy)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    memcpy(copy, s, n + 1);
    *out = copy;
    return CUI_BRIDGE_OK;
}
static cui_bridge_status bridge_slider_thread_check(cui_bridge_app *app);
static cui_bridge_status bridge_time_thread_check(cui_bridge_app *app);
static cui_bridge_status bridge_icon_thread_check(cui_bridge_app *app);
static cui_bridge_status bridge_ready(cui_bridge_app *app) {
    if (!app)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (app->closed)
        return CUI_BRIDGE_CLOSED;
    if (app->stepping)
        return CUI_BRIDGE_INVALID_STATE;
    cui_bridge_status status = bridge_slider_thread_check(app);
    if (status == CUI_BRIDGE_OK)
        status = bridge_time_thread_check(app);
    return status != CUI_BRIDGE_OK ? status : bridge_icon_thread_check(app);
}
static cui_bridge_node_record *bridge_node(cui_bridge_app *app, cui_bridge_node handle) {
    if (!handle.slot || handle.slot > app->max_nodes)
        return NULL;
    cui_bridge_node_record *node = &app->nodes[handle.slot];
    return node->live && node->generation == handle.generation ? node : NULL;
}
static cui_bridge_status bridge_valid_node(cui_bridge_app *app, cui_bridge_node handle,
                                           cui_bridge_node_record **out) {
    cui_bridge_status ready = bridge_ready(app);
    if (ready != CUI_BRIDGE_OK)
        return ready;
    cui_bridge_node_record *node = bridge_node(app, handle);
    if (!node)
        return CUI_BRIDGE_STALE_HANDLE;
    *out = node;
    return CUI_BRIDGE_OK;
}
static void *bridge_control_motion(cui_bridge_app *app, uint32_t slot) {
    return app->control_motions ? app->control_motions[slot] : NULL;
}
static bool bridge_allocate_control_motion(cui_bridge_app *app, uint32_t slot, size_t size) {
    void *motion = calloc(1, size);
    if (!motion)
        return false;
    if (!app->control_motions) {
        app->control_motions = calloc((size_t)app->max_nodes + 1, sizeof *app->control_motions);
        if (!app->control_motions) {
            free(motion);
            return false;
        }
    }
    app->control_motions[slot] = motion;
    return true;
}
static void bridge_clear_control_motion(cui_bridge_app *app, uint32_t slot) {
    if (app->control_motions) {
        free(app->control_motions[slot]);
        app->control_motions[slot] = NULL;
    }
}
cui_bridge_status cui_bridge_radio_set_motion_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_RADIO && node->kind != CUI_BRIDGE_RADIO_GROUP)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    void *motion = bridge_control_motion(app, handle.slot);
    if ((motion != NULL) == (enabled != 0))
        return CUI_BRIDGE_OK;
    if (enabled) {
        size_t size = node->kind == CUI_BRIDGE_RADIO ? sizeof(cui_radio_motion)
                                                     : sizeof(cui_radio_group_motion);
        if (!bridge_allocate_control_motion(app, handle.slot, size))
            return CUI_BRIDGE_OUT_OF_MEMORY;
    } else {
        bridge_clear_control_motion(app, handle.slot);
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_radio_set_tab_index_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t enabled, int32_t tab_index) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_RADIO && node->kind != CUI_BRIDGE_RADIO_GROUP)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
#if INT_MIN > INT32_MIN || INT_MAX < INT32_MAX
    if (enabled && (tab_index < INT_MIN || tab_index > INT_MAX))
        return CUI_BRIDGE_INVALID_ARGUMENT;
#endif
    int index = enabled ? (int)tab_index : 0;
    if (node->radio_custom_tab_index != (enabled != 0) || node->radio_tab_index != index) {
        node->radio_custom_tab_index = enabled != 0;
        node->radio_tab_index = index;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}
enum {
    BRIDGE_RADIO_LAYER_COUNT = CUI_BRIDGE_RADIO_PAINT_DISABLED + 1,
    BRIDGE_RADIO_ROOT_FIELDS = (CUI_BRIDGE_RADIO_ROOT_GAP << 1) - 1,
    BRIDGE_RADIO_ALL_FIELDS = (CUI_BRIDGE_RADIO_DESCRIPTION_WEIGHT << 1) - 1,
    BRIDGE_RADIO_DESCRIPTION_FIELDS = CUI_BRIDGE_RADIO_DESCRIPTION_COLOR |
        CUI_BRIDGE_RADIO_DESCRIPTION_SIZE | CUI_BRIDGE_RADIO_DESCRIPTION_WEIGHT,
    BRIDGE_RADIO_BASE_FIELDS = CUI_BRIDGE_RADIO_ROOT_RADIUS | CUI_BRIDGE_RADIO_ROOT_PADDING |
        CUI_BRIDGE_RADIO_ROOT_GAP | CUI_BRIDGE_RADIO_INDICATOR_RADIUS |
        CUI_BRIDGE_RADIO_INDICATOR_EXTENT | CUI_BRIDGE_RADIO_LABEL_SIZE |
        CUI_BRIDGE_RADIO_DESCRIPTION_SIZE | CUI_BRIDGE_RADIO_LABEL_WEIGHT |
        CUI_BRIDGE_RADIO_DESCRIPTION_WEIGHT
};
struct bridge_radio_paints {
    cui_bridge_radio_paint_v1 layers[BRIDGE_RADIO_LAYER_COUNT];
};
_Static_assert(sizeof(cui_bridge_radio_paint_v1) == 88 &&
                   offsetof(cui_bridge_radio_paint_v1, root_border_width) == 44 &&
                   offsetof(cui_bridge_radio_paint_v1, label_weight) == 80,
               "retained Radio paint V1 ABI");
static bool bridge_radio_paint_range(uint32_t fields, uint32_t bit, float value, float minimum,
                                     float maximum) {
    return !(fields & bit) || (isfinite(value) && value >= minimum && value <= maximum);
}
static bool bridge_radio_paint_valid(const cui_bridge_radio_paint_v1 *paint, uint32_t layer,
                                     cui_bridge_kind kind) {
    uint32_t fields = paint->fields;
    return paint->struct_size == sizeof(*paint) && paint->schema_version == 1 && !paint->reserved &&
           !(fields & ~BRIDGE_RADIO_ALL_FIELDS) &&
           (layer == CUI_BRIDGE_RADIO_PAINT_BASE || !(fields & BRIDGE_RADIO_BASE_FIELDS)) &&
           (kind != CUI_BRIDGE_RADIO_GROUP || !(fields & ~BRIDGE_RADIO_ROOT_FIELDS)) &&
           (kind == CUI_BRIDGE_ITEM || !(fields & BRIDGE_RADIO_DESCRIPTION_FIELDS)) &&
           bridge_radio_paint_range(fields, CUI_BRIDGE_RADIO_ROOT_BORDER_WIDTH,
                                    paint->root_border_width, 0, 64) &&
           bridge_radio_paint_range(fields, CUI_BRIDGE_RADIO_ROOT_RADIUS, paint->root_radius, 0,
                                    256) &&
           bridge_radio_paint_range(fields, CUI_BRIDGE_RADIO_ROOT_PADDING, paint->root_padding, 0,
                                    256) &&
           bridge_radio_paint_range(fields, CUI_BRIDGE_RADIO_ROOT_GAP, paint->root_gap, 0, 256) &&
           bridge_radio_paint_range(fields, CUI_BRIDGE_RADIO_INDICATOR_BORDER_WIDTH,
                                    paint->indicator_border_width, 0, 64) &&
           bridge_radio_paint_range(fields, CUI_BRIDGE_RADIO_INDICATOR_RADIUS,
                                    paint->indicator_radius, 0, 256) &&
           bridge_radio_paint_range(fields, CUI_BRIDGE_RADIO_INDICATOR_EXTENT,
                                    paint->indicator_extent, 4, 128) &&
           bridge_radio_paint_range(fields, CUI_BRIDGE_RADIO_LABEL_SIZE, paint->label_size, 1,
                                    128) &&
           bridge_radio_paint_range(fields, CUI_BRIDGE_RADIO_DESCRIPTION_SIZE,
                                    paint->description_size, 1, 128) &&
           (!(fields & CUI_BRIDGE_RADIO_LABEL_WEIGHT) ||
            paint->label_weight <= CUI_TEXT_WEIGHT_BOLD) &&
           (!(fields & CUI_BRIDGE_RADIO_DESCRIPTION_WEIGHT) ||
            paint->description_weight <= CUI_TEXT_WEIGHT_BOLD);
}
cui_bridge_status cui_bridge_radio_set_paint_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                uint32_t layer,
                                                const cui_bridge_radio_paint_v1 *paint) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_RADIO && node->kind != CUI_BRIDGE_RADIO_GROUP &&
        !(node->kind == CUI_BRIDGE_ITEM && node->parent &&
          app->nodes[node->parent].kind == CUI_BRIDGE_RADIO_GROUP))
        return CUI_BRIDGE_INVALID_STATE;
    if (layer >= BRIDGE_RADIO_LAYER_COUNT ||
        (node->kind == CUI_BRIDGE_RADIO_GROUP && layer != CUI_BRIDGE_RADIO_PAINT_BASE &&
         layer != CUI_BRIDGE_RADIO_PAINT_DISABLED) ||
        (paint && !bridge_radio_paint_valid(paint, layer, node->kind)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (paint && paint->fields) {
        if (!node->radio_paints) {
            node->radio_paints = calloc(1, sizeof *node->radio_paints);
            if (!node->radio_paints)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        node->radio_paints->layers[layer] = *paint;
    } else {
        if (!node->radio_paints || !node->radio_paints->layers[layer].fields)
            return CUI_BRIDGE_OK;
        node->radio_paints->layers[layer] = (cui_bridge_radio_paint_v1){0};
        bool remaining = false;
        for (size_t i = 0; i < BRIDGE_RADIO_LAYER_COUNT; ++i)
            remaining |= node->radio_paints->layers[i].fields != 0;
        if (!remaining) {
            free(node->radio_paints);
            node->radio_paints = NULL;
        }
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
static cui_color bridge_rgba_color(uint32_t rgba) {
    return (cui_color){rgba >> 24, rgba >> 16, rgba >> 8, rgba};
}
static void bridge_radio_apply_root(cui_box *box, const cui_bridge_radio_paint_v1 *layer) {
    uint32_t fields = layer->fields;
    if (fields & CUI_BRIDGE_RADIO_ROOT_BG)
        box->background = bridge_rgba_color(layer->root_background_rgba);
    if (fields & CUI_BRIDGE_RADIO_ROOT_BORDER)
        box->border = bridge_rgba_color(layer->root_border_rgba);
    if (fields & CUI_BRIDGE_RADIO_ROOT_BORDER_WIDTH)
        box->border_width = layer->root_border_width;
    if (fields & CUI_BRIDGE_RADIO_ROOT_RADIUS)
        box->radius = layer->root_radius;
    if (fields & CUI_BRIDGE_RADIO_ROOT_PADDING)
        box->padding = layer->root_padding;
    if (fields & CUI_BRIDGE_RADIO_ROOT_GAP)
        box->gap = layer->root_gap;
}
static void bridge_radio_apply_option(cui_radio_paint *paint,
                                      const cui_bridge_radio_paint_v1 *layer) {
    bridge_radio_apply_root(&paint->root, layer);
    uint32_t fields = layer->fields;
    if (fields & CUI_BRIDGE_RADIO_INDICATOR_BG)
        paint->indicator.background = bridge_rgba_color(layer->indicator_background_rgba);
    if (fields & CUI_BRIDGE_RADIO_INDICATOR_BORDER)
        paint->indicator.border = bridge_rgba_color(layer->indicator_border_rgba);
    if (fields & CUI_BRIDGE_RADIO_INDICATOR_BORDER_WIDTH)
        paint->indicator.border_width = layer->indicator_border_width;
    if (fields & CUI_BRIDGE_RADIO_INDICATOR_RADIUS)
        paint->indicator.radius = layer->indicator_radius;
    if (fields & CUI_BRIDGE_RADIO_INDICATOR_EXTENT)
        paint->indicator.width = paint->indicator.height = layer->indicator_extent;
    if (fields & CUI_BRIDGE_RADIO_MARK_COLOR)
        paint->mark = bridge_rgba_color(layer->mark_rgba);
    if (fields & CUI_BRIDGE_RADIO_LABEL_COLOR)
        paint->label.color = bridge_rgba_color(layer->label_rgba);
    if (fields & CUI_BRIDGE_RADIO_DESCRIPTION_COLOR)
        paint->description.color = bridge_rgba_color(layer->description_rgba);
    if (fields & CUI_BRIDGE_RADIO_LABEL_SIZE)
        paint->label.font_size = layer->label_size;
    if (fields & CUI_BRIDGE_RADIO_DESCRIPTION_SIZE)
        paint->description.font_size = layer->description_size;
    if (fields & CUI_BRIDGE_RADIO_LABEL_WEIGHT)
        paint->label.style.weight = (cui_text_weight)layer->label_weight;
    if (fields & CUI_BRIDGE_RADIO_DESCRIPTION_WEIGHT)
        paint->description.style.weight = (cui_text_weight)layer->description_weight;
}
static void bridge_radio_option_paint(cui_context *ui, void *user, cui_id id, bool checked,
                                      bool disabled, cui_radio_paint *paint) {
    const cui_bridge_node_record *node = user;
    const bridge_radio_paints *style = node->radio_paints;
    if (!style)
        return;
    bridge_radio_apply_option(paint, &style->layers[CUI_BRIDGE_RADIO_PAINT_BASE]);
    if (checked)
        bridge_radio_apply_option(paint, &style->layers[CUI_BRIDGE_RADIO_PAINT_CHECKED]);
    if (disabled) {
        bridge_radio_apply_option(paint, &style->layers[CUI_BRIDGE_RADIO_PAINT_DISABLED]);
        return;
    }
    if (style->layers[CUI_BRIDGE_RADIO_PAINT_HOVERED].fields && cui_hovered(ui, id))
        bridge_radio_apply_option(paint, &style->layers[CUI_BRIDGE_RADIO_PAINT_HOVERED]);
    if (style->layers[CUI_BRIDGE_RADIO_PAINT_PRESSED].fields && cui_pressed(ui, id))
        bridge_radio_apply_option(paint, &style->layers[CUI_BRIDGE_RADIO_PAINT_PRESSED]);
    if (cui_focused(ui) == id)
        bridge_radio_apply_option(paint, &style->layers[CUI_BRIDGE_RADIO_PAINT_FOCUSED]);
}
static void bridge_radio_group_paint(cui_context *ui, void *user, cui_id id, cui_box *box) {
    (void)ui;
    (void)id;
    const cui_bridge_node_record *group = user;
    bridge_radio_apply_root(box, &group->radio_paints->layers[CUI_BRIDGE_RADIO_PAINT_BASE]);
    if (group->disabled)
        bridge_radio_apply_root(box, &group->radio_paints->layers[CUI_BRIDGE_RADIO_PAINT_DISABLED]);
}
typedef struct {
    cui_bridge_app *app;
    uint32_t next_slot;
} bridge_radio_item_paints;
static void bridge_radio_item_paint(cui_context *ui, void *user, cui_id id, bool checked,
                                    bool disabled, cui_radio_paint *paint) {
    bridge_radio_item_paints *scan = user;
    if (!scan->next_slot)
        return;
    cui_bridge_node_record *node = &scan->app->nodes[scan->next_slot];
    if (node->id != id)
        return;
    scan->next_slot = node->next_sibling;
    bridge_radio_option_paint(ui, node, id, checked, disabled, paint);
}
static cui_bridge_node_record *bridge_sidebar_item_owner(const cui_bridge_app *app,
                                                         const cui_bridge_node_record *item) {
    if (item->kind != CUI_BRIDGE_ITEM)
        return NULL;
    uint32_t parent = item->parent;
    while (parent && app->nodes[parent].kind == CUI_BRIDGE_ITEM)
        parent = app->nodes[parent].parent;
    return parent && app->nodes[parent].kind == CUI_BRIDGE_SIDEBAR ? &app->nodes[parent] : NULL;
}

static uint8_t bridge_sidebar_slot_role(const cui_bridge_app *app,
                                        const cui_bridge_node_record *node) {
    for (uint32_t i = node->parent; i; i = app->nodes[i].parent)
        if (app->nodes[i].sidebar_slot_role)
            return app->nodes[i].sidebar_slot_role;
    return 0;
}

static cui_popup_side bridge_sidebar_menu_side(uint8_t role) {
    return role == CUI_BRIDGE_SIDEBAR_FOOTER_V1 || role == CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1
               ? CUI_POPUP_ABOVE
               : CUI_POPUP_BELOW;
}

static void bridge_suspend_bounded_choice(cui_bridge_app *app, cui_overlay *overlay) {
    /* The anchor can disappear. Retire the popup without moving focus. */
    overlay->open = false;
    overlay->has_bounds = false;
    cui_invalidate(app->ui);
}

static void bridge_prepare_inline_popup(cui_bridge_app *app, cui_bridge_node_record *node) {
    cui_overlay *overlay = &node->choice_popup.overlay;
    overlay->modal = false;
    overlay->dismiss_on_outside = false;
    if (!overlay->open || !overlay->has_bounds)
        return;
    cui_rect bounds = overlay->bounds;
    size_t count;
    const cui_event *events = cui_frame_events(app->ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_event *event = &events[i];
        if (event->type != CUI_EVENT_POINTER_DOWN || cui_event_consumed(app->ui, i) ||
            cui_event_target(app->ui, i) == node->id)
            continue;
        if (event->x < bounds.x || event->x >= bounds.x + bounds.w || event->y < bounds.y ||
            event->y >= bounds.y + bounds.h) {
            /* Leave the outside press and its focus target with the receiving
             * control. The normal trigger activation toggles the popup. */
            bridge_suspend_bounded_choice(app, overlay);
            break;
        }
    }
}

static cui_bridge_node_record *bridge_command_owner(const cui_bridge_app *app,
                                                    const cui_bridge_node_record *item) {
    if (item->kind != CUI_BRIDGE_ITEM || !item->parent)
        return NULL;
    cui_bridge_node_record *parent = &app->nodes[item->parent];
    if (parent->command_group)
        parent = &app->nodes[parent->parent];
    return parent->kind == CUI_BRIDGE_COMMAND ? parent : NULL;
}

static size_t bridge_command_model_size(const cui_bridge_app *app,
                                        const cui_bridge_node_record *command) {
    size_t count = 0;
    for (uint32_t child = command->first_child; child; child = app->nodes[child].next_sibling) {
        count++;
        if (app->nodes[child].command_group)
            for (uint32_t item = app->nodes[child].first_child; item;
                 item = app->nodes[item].next_sibling)
                count++;
    }
    return count;
}

static void bridge_command_invalidate_model(cui_bridge_app *app, cui_bridge_node_record *node) {
    cui_bridge_node_record *command =
        node->kind == CUI_BRIDGE_COMMAND ? node : bridge_command_owner(app, node);
    if (command && (command->command_groups || node->item_content))
        cui_invalidate(app->ui);
}

static bool bridge_is_selected_item(const cui_bridge_app *app, const cui_bridge_node_record *group,
                                    uint32_t slot) {
    if (!slot || slot > app->max_nodes || !app->nodes[slot].live)
        return false;
    const cui_bridge_node_record *item = &app->nodes[slot];
    if (group->kind == CUI_BRIDGE_SIDEBAR)
        return bridge_sidebar_item_owner(app, item) == group;
    if (group->kind == CUI_BRIDGE_COMMAND)
        return !item->command_group && bridge_command_owner(app, item) == group;
    return item->parent == group->own_slot;
}

static const cui_bridge_node_record *
bridge_data_table_cell_slot(const cui_bridge_app *app, const cui_bridge_node_record *node);

static bool bridge_bounded_choice_kind(cui_bridge_kind kind) {
    return kind == CUI_BRIDGE_SELECT || kind == CUI_BRIDGE_COMBOBOX;
}

static bool bridge_data_table_choice(const cui_bridge_app *app,
                                     const cui_bridge_node_record *node) {
    return bridge_bounded_choice_kind(node->kind) && bridge_data_table_cell_slot(app, node);
}

static bool bridge_data_table_choice_item(const cui_bridge_app *app,
                                          const cui_bridge_node_record *node) {
    return node->kind == CUI_BRIDGE_ITEM && node->parent &&
           bridge_data_table_choice(app, &app->nodes[node->parent]);
}

enum { BRIDGE_SETTINGS_DESCRIPTION_PASSIVE = 1, BRIDGE_SETTINGS_DESCRIPTION_LIVE };
static bool bridge_description_choice(const cui_bridge_node_record *node) {
    return bridge_bounded_choice_kind(node->kind) &&
           node->settings_description_content == BRIDGE_SETTINGS_DESCRIPTION_LIVE;
}

static bool bridge_dock_toolbar_choice(const cui_bridge_node_record *node) {
    return node->in_dock_toolbar && bridge_bounded_choice_kind(node->kind);
}

static void bridge_dock_toolbar_relayout(cui_bridge_node_record *node) {
    cui_bridge_app *app = node->owner;
    for (; node->in_dock_toolbar; node = &app->nodes[node->parent])
        if (node->dock_toolbar_layout) {
            node->dock_toolbar_layout->dirty = true;
            cui_invalidate(app->ui);
            break;
        }
}

static bool bridge_notification_choice(const cui_bridge_app *app,
                                       const cui_bridge_node_record *node) {
    if (!bridge_bounded_choice_kind(node->kind))
        return false;
    for (uint32_t ancestor = node->parent; ancestor; ancestor = app->nodes[ancestor].parent)
        if (app->nodes[ancestor].notification_slot_role)
            return true;
    return false;
}

static bool bridge_passive_content_kind(uint32_t kind) {
    switch (kind) {
    case CUI_BRIDGE_ROW:
    case CUI_BRIDGE_COLUMN:
    case CUI_BRIDGE_LABEL:
    case CUI_BRIDGE_BADGE:
    case CUI_BRIDGE_AVATAR:
    case CUI_BRIDGE_KBD:
    case CUI_BRIDGE_TAG:
    case CUI_BRIDGE_ICON:
    case CUI_BRIDGE_IMAGE:
        return true;
    default:
        return false;
    }
}

static bool bridge_live_table_content_kind(uint32_t kind) {
    switch (kind) {
    case CUI_BRIDGE_BUTTON:
    case CUI_BRIDGE_CHECKBOX:
    case CUI_BRIDGE_SWITCH:
    case CUI_BRIDGE_TOGGLE:
    case CUI_BRIDGE_SLIDER:
    case CUI_BRIDGE_INPUT:
    case CUI_BRIDGE_NUMBER_INPUT:
    case CUI_BRIDGE_RATING:
        return true;
    default:
        return bridge_passive_content_kind(kind);
    }
}

uint32_t cui_bridge_notification_slot_supports_kind_v1(uint32_t kind) {
    switch (kind) {
    case CUI_BRIDGE_BUTTON:
    case CUI_BRIDGE_BUTTON_GROUP:
    case CUI_BRIDGE_CHECKBOX:
    case CUI_BRIDGE_SWITCH:
    case CUI_BRIDGE_TOGGLE:
    case CUI_BRIDGE_SLIDER:
    case CUI_BRIDGE_PROGRESS:
    case CUI_BRIDGE_INPUT:
    case CUI_BRIDGE_TEXTAREA:
    case CUI_BRIDGE_NUMBER_INPUT:
    case CUI_BRIDGE_SPINNER:
    case CUI_BRIDGE_SKELETON:
    case CUI_BRIDGE_BADGE_CONFIGURED:
    case CUI_BRIDGE_ALERT:
    case CUI_BRIDGE_GROUP_BOX:
    case CUI_BRIDGE_COLLAPSIBLE:
    case CUI_BRIDGE_RATING:
    case CUI_BRIDGE_SELECT:
    case CUI_BRIDGE_COMBOBOX:
    case CUI_BRIDGE_ITEM:
        return 1;
    default:
        return bridge_passive_content_kind(kind);
    }
}

static bool bridge_radio_content_children(const cui_bridge_app *app,
                                          const cui_bridge_node_record *parent) {
    for (uint32_t slot = parent->first_child; slot; slot = app->nodes[slot].next_sibling) {
        const cui_bridge_node_record *child = &app->nodes[slot];
        if (!bridge_passive_content_kind(child->kind) || !bridge_radio_content_children(app, child))
            return false;
    }
    return true;
}

cui_bridge_status cui_bridge_radio_item_set_content_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t enabled) {
    cui_bridge_node_record *item;
    cui_bridge_status status = bridge_valid_node(app, handle, &item);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (item->kind != CUI_BRIDGE_ITEM || !item->parent ||
        app->nodes[item->parent].kind != CUI_BRIDGE_RADIO_GROUP)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (item->radio_item_content == (enabled != 0))
        return CUI_BRIDGE_OK;
    if (enabled && !bridge_radio_content_children(app, item))
        return CUI_BRIDGE_INVALID_STATE;
    item->radio_item_content = enabled != 0;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

struct bridge_radio_hint {
    cui_radio_tooltip descriptor;
    cui_radio_tooltip_state state;
    char text[];
};

static void bridge_radio_tooltip_remove(cui_bridge_app *app, uint32_t slot) {
    if (app && app->radio_tooltips) {
        free(app->radio_tooltips[slot]);
        app->radio_tooltips[slot] = NULL;
    }
}

cui_bridge_status cui_bridge_radio_set_tooltip_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  const char *text_utf8, uint32_t open_delay_ms) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_RADIO &&
        !(node->kind == CUI_BRIDGE_ITEM && node->parent &&
          app->nodes[node->parent].kind == CUI_BRIDGE_RADIO_GROUP))
        return CUI_BRIDGE_INVALID_STATE;

    bridge_radio_hint *previous = app->radio_tooltips ? app->radio_tooltips[handle.slot] : NULL;
    if (!text_utf8 || !*text_utf8) {
        if (previous) {
            bridge_radio_tooltip_remove(app, handle.slot);
            cui_invalidate(app->ui);
        }
        return CUI_BRIDGE_OK;
    }
    if (open_delay_ms > 10000)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    size_t length;
    status = bridge_utf8_limit(text_utf8, 256, &length);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!previous && app->next_id == UINT64_MAX)
        return CUI_BRIDGE_CAPACITY;
    float delay = (float)open_delay_ms / 1000.0f;
    if (previous && previous->descriptor.options.open_delay == delay &&
        previous->descriptor.text.length == length && !memcmp(previous->text, text_utf8, length))
        return CUI_BRIDGE_OK;

    bridge_radio_hint *hint = calloc(1, sizeof *hint + length + 1);
    if (!hint)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    if (!app->radio_tooltips) {
        app->radio_tooltips = calloc((size_t)app->max_nodes + 1, sizeof *app->radio_tooltips);
        if (!app->radio_tooltips) {
            free(hint);
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    }
    memcpy(hint->text, text_utf8, length + 1);
    hint->descriptor = (cui_radio_tooltip){
        .id = previous ? previous->descriptor.id : app->next_id++,
        .state = &hint->state,
        .text = {hint->text, length},
        .options = {.side = CUI_POPUP_BELOW, .width = 240, .gap = 6, .open_delay = delay}};
    if (previous)
        hint->state = previous->state;
    app->radio_tooltips[handle.slot] = hint;
    free(previous);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static const cui_radio_tooltip *bridge_radio_tooltip(cui_bridge_app *app, uint32_t slot) {
    bridge_radio_hint *hint = app->radio_tooltips ? app->radio_tooltips[slot] : NULL;
    if (!hint)
        return NULL;
    hint->descriptor.options.viewport = (cui_rect){0, 0, app->width, app->height};
    return &hint->descriptor;
}

_Static_assert(sizeof(cui_bridge_box_shadow_v1) == 24, "shadow layer V1 ABI");
_Static_assert(sizeof(cui_bridge_box_shadows_v1) == 224, "shadow style V1 ABI");
_Static_assert(offsetof(cui_bridge_box_shadows_v1, layers) == 32, "shadow layers offset");
_Static_assert(offsetof(cui_bridge_box_shadow_v1, rgba) == 20, "shadow color offset");
_Static_assert(offsetof(cui_bridge_box_shadow_v1, offset_x) == 0 &&
                   offsetof(cui_bridge_box_shadow_v1, offset_y) == 4 &&
                   offsetof(cui_bridge_box_shadow_v1, sigma) == 8 &&
                   offsetof(cui_bridge_box_shadow_v1, spread) == 12 &&
                   offsetof(cui_bridge_box_shadow_v1, kind) == 16,
               "shadow V1 layer offsets");
_Static_assert(offsetof(cui_bridge_box_shadows_v1, struct_size) == 0 &&
                   offsetof(cui_bridge_box_shadows_v1, schema_version) == 4 &&
                   offsetof(cui_bridge_box_shadows_v1, count) == 8 &&
                   offsetof(cui_bridge_box_shadows_v1, reserved) == 12 &&
                   offsetof(cui_bridge_box_shadows_v1, top_left) == 16 &&
                   offsetof(cui_bridge_box_shadows_v1, top_right) == 20 &&
                   offsetof(cui_bridge_box_shadows_v1, bottom_left) == 24 &&
                   offsetof(cui_bridge_box_shadows_v1, bottom_right) == 28,
               "shadow V1 style offsets");
uint32_t cui_bridge_box_shadows_v1_size(void) {
    return sizeof(cui_bridge_box_shadows_v1);
}
uint32_t cui_bridge_box_shadows_supported_v1(uint32_t kind) {
    return kind == CUI_BRIDGE_ROW || kind == CUI_BRIDGE_COLUMN || kind == CUI_BRIDGE_LABEL ||
           kind == CUI_BRIDGE_BUTTON || kind == CUI_BRIDGE_INPUT || kind == CUI_BRIDGE_BADGE ||
           kind == CUI_BRIDGE_BUTTON_GROUP;
}
static cui_box_shadow bridge_shadow_layer(cui_bridge_box_shadow_v1 layer) {
    return (cui_box_shadow){
        .layer = {.offset_x = layer.offset_x,
                  .offset_y = layer.offset_y,
                  .sigma = layer.sigma,
                  .spread = layer.spread,
                  .color = {(uint8_t)(layer.rgba >> 24), (uint8_t)(layer.rgba >> 16),
                            (uint8_t)(layer.rgba >> 8), (uint8_t)layer.rgba}},
        .kind = (cui_box_shadow_kind)layer.kind};
}
static cui_corner_radii bridge_shadow_radii(const cui_bridge_box_shadows_v1 *value) {
    return (cui_corner_radii){value->top_left, value->top_right, value->bottom_left,
                              value->bottom_right};
}
static bool bridge_shadow_layer_valid(cui_bridge_box_shadow_v1 value, cui_corner_radii radii) {
    cui_rect ignored;
    return value.kind <= CUI_BOX_SHADOW_INSET &&
           cui_drop_shadow_bounds(
               (cui_drop_shadow_paint){.caster = {0, 0, 1, 1},
                                       .radii = radii,
                                       .layer = bridge_shadow_layer(value).layer},
               &ignored);
}
static bool bridge_shadows_valid(const cui_bridge_box_shadows_v1 *value) {
    if (!value || value->struct_size != sizeof(*value) || value->schema_version != 1 ||
        value->count > 8 || value->reserved)
        return false;
    for (uint32_t i = 0; i < value->count; ++i)
        if (!bridge_shadow_layer_valid(value->layers[i], bridge_shadow_radii(value)))
            return false;
    return true;
}
cui_bridge_status cui_bridge_set_box_shadows_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                uint32_t size,
                                                const cui_bridge_box_shadows_v1 *value) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!cui_bridge_box_shadows_supported_v1(node->kind) || size != sizeof(*value) ||
        !bridge_shadows_valid(value))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->shadows = *value;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_reset_box_shadows(cui_bridge_app *app, cui_bridge_node handle) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!cui_bridge_box_shadows_supported_v1(node->kind))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    memset(&node->shadows, 0, sizeof(node->shadows));
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_box_shadow_from_css_v1(float x, float y, float radius, float spread,
                                                    uint32_t rgba, uint32_t kind, uint32_t size,
                                                    cui_bridge_box_shadow_v1 *out) {
    if (!out || size != sizeof(*out) || kind > CUI_BOX_SHADOW_INSET)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_box_shadow layer;
    cui_color color = {(uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8),
                       (uint8_t)rgba};
    if (!cui_box_shadow_from_css(x, y, radius, spread, color, (cui_box_shadow_kind)kind, &layer))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out = (cui_bridge_box_shadow_v1){x, y, layer.layer.sigma, spread, kind, rgba};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_shadow_preset_v1(uint32_t preset, float tl, float tr, float bl,
                                              float br, uint32_t size,
                                              cui_bridge_box_shadows_v1 *out) {
    if (!out || size != sizeof(*out))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_drop_shadow layers[CUI_SHADOW_PRESET_MAX];
    size_t count;
    if (!cui_shadow_preset_layers((cui_shadow_preset)preset, layers, CUI_SHADOW_PRESET_MAX, &count))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_box_shadows_v1 value = {.struct_size = sizeof(value),
                                       .schema_version = 1,
                                       .count = (uint32_t)count,
                                       .top_left = tl,
                                       .top_right = tr,
                                       .bottom_left = bl,
                                       .bottom_right = br};
    for (size_t i = 0; i < count; ++i) {
        cui_color c = layers[i].color;
        value.layers[i] = (cui_bridge_box_shadow_v1){
            layers[i].offset_x,
            layers[i].offset_y,
            layers[i].sigma,
            layers[i].spread,
            CUI_BOX_SHADOW_DROP,
            (uint32_t)c.r << 24 | (uint32_t)c.g << 16 | (uint32_t)c.b << 8 | c.a};
    }
    if (!bridge_shadows_valid(&value))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out = value;
    return CUI_BRIDGE_OK;
}
/* Semantic roles resolve to one physical slot; old root setters retain their allowlist. */
struct bridge_part_shadows {
    uint32_t mask, reserved;
    cui_bridge_box_shadows_v1 values[];
};
_Static_assert(sizeof(cui_bridge_shadow_target_v1) == 16, "target V1 size");
_Static_assert(sizeof(cui_bridge_shadow_target_info_v1) == 16, "target info V1 size");
_Static_assert(offsetof(cui_bridge_shadow_target_v1, role) == 8 &&
                   offsetof(cui_bridge_shadow_target_v1, reserved) == 12,
               "target offsets");
_Static_assert(offsetof(cui_bridge_shadow_target_info_v1, canonical_role) == 8 &&
                   offsetof(cui_bridge_shadow_target_info_v1, flags) == 12,
               "target info offsets");
uint32_t cui_bridge_shadow_target_v1_size(void) {
    return sizeof(cui_bridge_shadow_target_v1);
}
uint32_t cui_bridge_shadow_target_info_v1_size(void) {
    return sizeof(cui_bridge_shadow_target_info_v1);
}
static bool bridge_target_tree(cui_bridge_app *app, const cui_bridge_node_record *node) {
    uint32_t parent = node->parent;
    if (node->kind == CUI_BRIDGE_ITEM) {
        if (!parent || app->nodes[parent].kind != CUI_BRIDGE_RADIO_GROUP)
            return false;
        parent = app->nodes[parent].parent;
    }
    for (; parent; parent = app->nodes[parent].parent) {
        cui_bridge_kind kind = app->nodes[parent].kind;
        if (kind == CUI_BRIDGE_ROW || kind == CUI_BRIDGE_COLUMN)
            continue;
        return kind == CUI_BRIDGE_ROOT_VIEW &&
               (node->kind == CUI_BRIDGE_NOTIFICATION || node->kind == CUI_BRIDGE_POPOVER ||
                node->kind == CUI_BRIDGE_SHEET);
    }
    return true;
}
static bool bridge_choice_shadow_kind(cui_bridge_kind kind) {
    return kind == CUI_BRIDGE_SELECT || kind == CUI_BRIDGE_COMBOBOX || kind == CUI_BRIDGE_MENU ||
           kind == CUI_BRIDGE_DROPDOWN_BUTTON;
}

static bool bridge_choice_shadow_path(const cui_bridge_app *app,
                                      const cui_bridge_node_record *node) {
    if (bridge_data_table_choice(app, node) || bridge_description_choice(node) ||
        bridge_dock_toolbar_choice(node))
        return true;
    const cui_bridge_node_record *group = &app->nodes[node->parent];
    const cui_bridge_node_record *page = &app->nodes[group->parent];
    if (node->kind == CUI_BRIDGE_SELECT && group->kind == CUI_BRIDGE_ITEM &&
        page->kind == CUI_BRIDGE_ITEM && page->parent &&
        app->nodes[page->parent].kind == CUI_BRIDGE_SETTINGS)
        return true;
    uint32_t parent = node->parent;
    while (parent) {
        const cui_bridge_node_record *ancestor = &app->nodes[parent];
        parent = ancestor->parent;
        switch (ancestor->kind) {
        case CUI_BRIDGE_ROW:
        case CUI_BRIDGE_COLUMN:
        case CUI_BRIDGE_ROOT_VIEW:
        case CUI_BRIDGE_SCROLLABLE:
        case CUI_BRIDGE_FOCUS_TRAP:
        case CUI_BRIDGE_COLLAPSIBLE:
        case CUI_BRIDGE_GROUP_BOX:
        case CUI_BRIDGE_DIALOG:
        case CUI_BRIDGE_ALERT_DIALOG:
        case CUI_BRIDGE_POPOVER:
        case CUI_BRIDGE_HOVER_CARD:
        case CUI_BRIDGE_SHEET:
            continue;
        case CUI_BRIDGE_ITEM:
            if (!parent)
                return false;
            switch (app->nodes[parent].kind) {
            case CUI_BRIDGE_TABS:
            case CUI_BRIDGE_ACCORDION:
            case CUI_BRIDGE_FORM:
            case CUI_BRIDGE_TOOLBAR:
            case CUI_BRIDGE_DOCK:
            case CUI_BRIDGE_RESIZABLE:
            case CUI_BRIDGE_VIRTUAL_LIST:
                parent = app->nodes[parent].parent;
                continue;
            default:
                return false;
            }
        default:
            return false;
        }
    }
    return true;
}

static uint32_t bridge_target_role(cui_bridge_app *app, const cui_bridge_node_record *node,
                                   uint32_t role) {
    if (node->dialog)
        return role == CUI_BRIDGE_SHADOW_POPUP ? role : UINT32_MAX;
    if (bridge_choice_shadow_kind(node->kind)) {
        if (role == CUI_BRIDGE_SHADOW_MAIN)
            role = CUI_BRIDGE_SHADOW_ROOT;
        if ((role == CUI_BRIDGE_SHADOW_ROOT || role == CUI_BRIDGE_SHADOW_POPUP) &&
            bridge_choice_shadow_path(app, node))
            return role;
        return UINT32_MAX;
    }
    if (!bridge_target_tree(app, node))
        return UINT32_MAX;
    if (node->kind == CUI_BRIDGE_NOTIFICATION)
        return role == CUI_BRIDGE_SHADOW_MAIN || role == CUI_BRIDGE_SHADOW_CARD
                   ? CUI_BRIDGE_SHADOW_CARD
                   : UINT32_MAX;
    if (node->kind == CUI_BRIDGE_POPOVER || node->kind == CUI_BRIDGE_SHEET)
        return role == CUI_BRIDGE_SHADOW_POPUP ? role : UINT32_MAX;
    bool indicator = node->kind == CUI_BRIDGE_CHECKBOX || node->kind == CUI_BRIDGE_RADIO ||
                     node->kind == CUI_BRIDGE_ITEM;
    bool track = node->kind == CUI_BRIDGE_SWITCH || node->kind == CUI_BRIDGE_SLIDER;
    bool root = cui_bridge_box_shadows_supported_v1(node->kind) || indicator || track ||
                node->kind == CUI_BRIDGE_RADIO_GROUP;
    if (role == CUI_BRIDGE_SHADOW_MAIN)
        role = indicator                                         ? CUI_BRIDGE_SHADOW_INDICATOR
               : track                                           ? CUI_BRIDGE_SHADOW_TRACK
               : cui_bridge_box_shadows_supported_v1(node->kind) ? CUI_BRIDGE_SHADOW_ROOT
                                                                 : UINT32_MAX;
    if ((role == CUI_BRIDGE_SHADOW_ROOT && root) ||
        (role == CUI_BRIDGE_SHADOW_INDICATOR && indicator) ||
        (role == CUI_BRIDGE_SHADOW_TRACK && track) ||
        (role == CUI_BRIDGE_SHADOW_THUMB && node->kind == CUI_BRIDGE_SWITCH))
        return role;
    return UINT32_MAX;
}
static bool bridge_target_valid(uint32_t size, const cui_bridge_shadow_target_v1 *target) {
    return target && size == sizeof(*target) && target->struct_size == sizeof(*target) &&
           target->schema_version == 1 && !target->reserved &&
           target->role <= CUI_BRIDGE_SHADOW_POPUP;
}
cui_bridge_status cui_bridge_shadow_target_query_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t size,
                                                    const cui_bridge_shadow_target_v1 *target,
                                                    uint32_t info_size,
                                                    cui_bridge_shadow_target_info_v1 *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!bridge_target_valid(size, target) || !out || info_size != sizeof(*out))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    uint32_t role = bridge_target_role(app, node, target->role);
    uint32_t flags = role == UINT32_MAX ? 0 : CUI_BRIDGE_SHADOW_SUPPORTED;
    if (role == CUI_BRIDGE_SHADOW_INDICATOR)
        flags |= CUI_BRIDGE_SHADOW_NAMED_INDICATOR;
    if (role == CUI_BRIDGE_SHADOW_CARD || role == CUI_BRIDGE_SHADOW_POPUP)
        flags |= CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION;
    *out = (cui_bridge_shadow_target_info_v1){sizeof(*out), 1, role, flags};
    return CUI_BRIDGE_OK;
}
static unsigned bridge_target_slot(uint32_t role) {
    return role == CUI_BRIDGE_SHADOW_THUMB ? 1 : 0;
}
static const cui_bridge_box_shadows_v1 *bridge_target_style(const cui_bridge_node_record *node,
                                                            uint32_t role) {
    if (role == CUI_BRIDGE_SHADOW_ROOT)
        return node->shadows.schema_version ? &node->shadows : NULL;
    unsigned slot = bridge_target_slot(role);
    return node->part_shadows && (node->part_shadows->mask & (1u << slot))
               ? &node->part_shadows->values[slot]
               : NULL;
}
cui_bridge_status cui_bridge_set_target_box_shadows_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t size,
                                                       const cui_bridge_shadow_target_v1 *target,
                                                       uint32_t style_size,
                                                       const cui_bridge_box_shadows_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!bridge_target_valid(size, target))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    uint32_t role = bridge_target_role(app, node, target->role);
    if (role == UINT32_MAX || style_size != sizeof(*style) || !bridge_shadows_valid(style))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (role == CUI_BRIDGE_SHADOW_ROOT) {
        node->shadows = *style;
        return CUI_BRIDGE_OK;
    }
    if (!node->part_shadows) {
        unsigned count = node->kind == CUI_BRIDGE_SWITCH ? 2 : 1;
        node->part_shadows = calloc(1, sizeof(*node->part_shadows) + count * sizeof(*style));
        if (!node->part_shadows)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    unsigned slot = bridge_target_slot(role);
    node->part_shadows->values[slot] = *style;
    node->part_shadows->mask |= 1u << slot;
    if (role == CUI_BRIDGE_SHADOW_POPUP)
        cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status
cui_bridge_reset_target_box_shadows_v1(cui_bridge_app *app, cui_bridge_node handle, uint32_t size,
                                       const cui_bridge_shadow_target_v1 *target) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!bridge_target_valid(size, target))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    uint32_t role = bridge_target_role(app, node, target->role);
    if (role == UINT32_MAX)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (role == CUI_BRIDGE_SHADOW_ROOT)
        memset(&node->shadows, 0, sizeof(node->shadows));
    else if (node->part_shadows) {
        unsigned slot = bridge_target_slot(role);
        memset(&node->part_shadows->values[slot], 0, sizeof(node->part_shadows->values[slot]));
        node->part_shadows->mask &= ~(1u << slot);
        if (!node->part_shadows->mask) {
            free(node->part_shadows);
            node->part_shadows = NULL;
        }
        if (role == CUI_BRIDGE_SHADOW_POPUP)
            cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}
static cui_id bridge_indicator_id(const cui_bridge_node_record *node) {
    char key[80];
    int length = snprintf(key, sizeof(key), "cui.bridge.shadow.indicator.%llu",
                          (unsigned long long)node->id);
    if (length < 0 || (size_t)length >= sizeof(key))
        return 0;
    cui_id id = cui_id_from(NULL, key);
    return id && id != node->id ? id : 0;
}
static void bridge_apply_target(cui_bridge_app *app, cui_id id,
                                const cui_bridge_box_shadows_v1 *style) {
    if (!style || !cui_frame_paint_enabled(app->ui) || app->frame_error != CUI_BRIDGE_OK)
        return;
    cui_box_shadow layers[8];
    for (uint32_t i = 0; i < style->count; ++i)
        layers[i] = bridge_shadow_layer(style->layers[i]);
    if (!cui_element_set_box_shadows(app->ui, id, layers, style->count, bridge_shadow_radii(style)))
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
}
static void bridge_apply_choice_shadows(cui_bridge_app *app, const cui_bridge_node_record *node,
                                        cui_id control, cui_id panel) {
    const cui_bridge_box_shadows_v1 *root = bridge_target_style(node, CUI_BRIDGE_SHADOW_ROOT);
    if (root && cui_core_has_paint_box(app->ui, control))
        bridge_apply_target(app, control, root);
    const cui_bridge_box_shadows_v1 *popup = bridge_target_style(node, CUI_BRIDGE_SHADOW_POPUP);
    if (popup && cui_core_has_paint_box(app->ui, panel))
        bridge_apply_target(app, panel, popup);
}

static void bridge_apply_parts(cui_bridge_app *app, cui_bridge_node_record *node) {
    bridge_apply_target(app, node->id, bridge_target_style(node, CUI_BRIDGE_SHADOW_ROOT));
    if (node->kind == CUI_BRIDGE_SWITCH) {
        bridge_apply_target(app, cui_switch_track_id(node->id),
                            bridge_target_style(node, CUI_BRIDGE_SHADOW_TRACK));
        bridge_apply_target(app, cui_switch_thumb_id(node->id),
                            bridge_target_style(node, CUI_BRIDGE_SHADOW_THUMB));
    } else if (node->kind == CUI_BRIDGE_SLIDER)
        bridge_apply_target(app, cui_slider_track_id(node->id),
                            bridge_target_style(node, CUI_BRIDGE_SHADOW_TRACK));
    else if (node->kind == CUI_BRIDGE_CHECKBOX || node->kind == CUI_BRIDGE_RADIO ||
             node->kind == CUI_BRIDGE_ITEM)
        bridge_apply_target(app, bridge_indicator_id(node),
                            bridge_target_style(node, CUI_BRIDGE_SHADOW_INDICATOR));
}

static void bridge_apply_shadows(cui_bridge_app *app, cui_bridge_node_record *node) {
    if (!node->shadows.schema_version || !cui_frame_paint_enabled(app->ui))
        return;
    cui_box_shadow layers[8];
    for (uint32_t i = 0; i < node->shadows.count; ++i)
        layers[i] = bridge_shadow_layer(node->shadows.layers[i]);
    if (!cui_element_set_box_shadows(app->ui, node->id, layers, node->shadows.count,
                                     bridge_shadow_radii(&node->shadows)))
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
}

static cui_state_backgrounds bridge_state_backgrounds(const cui_state_background_snapshot *shared,
                                                      const cui_state_background_snapshot *local);

// clang-format off: same-TU owner helper is defined by Slider first.
#include "cui_bridge_slider_internal.h"
#include "cui_bridge_time_internal.h"
#include "cui_bridge_icon_internal.h"
#include "cui_bridge_icon_presentation_internal.h"
#include "cui_bridge_badge_internal.h"
#include "cui_bridge_rating_internal.h"
#include "cui_bridge_skeleton_internal.h"
#include "cui_bridge_spinner_internal.h"
#include "cui_bridge_pagination_internal.h"
#include "cui_bridge_disclosure_internal.h"
#include "cui_bridge_attachment_internal.h"
// clang-format on

uint32_t cui_bridge_abi_version(void) {
    return CUI_BRIDGE_ABI_VERSION;
}
uint32_t cui_bridge_options_size(void) {
    return (uint32_t)sizeof(cui_bridge_options);
}
const char *cui_bridge_status_message(cui_bridge_status status) {
    switch (status) {
    case CUI_BRIDGE_OK:
        return "ok";
    case CUI_BRIDGE_EMPTY:
        return "empty";
    case CUI_BRIDGE_CLOSED:
        return "closed";
    case CUI_BRIDGE_INVALID_ARGUMENT:
        return "invalid argument";
    case CUI_BRIDGE_STALE_HANDLE:
        return "stale handle";
    case CUI_BRIDGE_CAPACITY:
        return "capacity";
    case CUI_BRIDGE_OUT_OF_MEMORY:
        return "out of memory";
    case CUI_BRIDGE_INVALID_UTF8:
        return "invalid UTF-8";
    case CUI_BRIDGE_INVALID_STATE:
        return "invalid state";
    case CUI_BRIDGE_BACKEND_UNAVAILABLE:
        return "backend unavailable";
    case CUI_BRIDGE_CORE_ERROR:
        return "Core error";
    }
    return "unknown status";
}
cui_bridge_app *cui_bridge_create(const cui_bridge_options *options,
                                  cui_bridge_status *out_status) {
    return cui_bridge_create_with_window_options(options, NULL, out_status);
}
uint32_t cui_bridge_window_options_size(void) {
    return (uint32_t)sizeof(cui_bridge_window_options);
}
cui_bridge_app *cui_bridge_create_with_window_options(const cui_bridge_options *options,
                                                      const cui_bridge_window_options *window,
                                                      cui_bridge_status *out_status) {
    cui_bridge_status status = CUI_BRIDGE_INVALID_ARGUMENT;
    if (out_status)
        *out_status = status;
    if (!options || options->struct_size != sizeof(*options) ||
        options->abi_version != CUI_BRIDGE_ABI_VERSION ||
        (options->backend != CUI_BRIDGE_BACKEND_NONE &&
         options->backend != CUI_BRIDGE_BACKEND_SDL) ||
        !isfinite(options->width) || options->width <= 0 || options->width > 32768 ||
        !isfinite(options->height) || options->height <= 0 || options->height > 32768)
        return NULL;
    if (window && (window->struct_size != sizeof(*window) || window->version != 1 ||
                   window->initially_hidden > 1))
        return NULL;
    if (window && window->initially_hidden && options->backend == CUI_BRIDGE_BACKEND_NONE) {
        if (out_status)
            *out_status = CUI_BRIDGE_BACKEND_UNAVAILABLE;
        return NULL;
    }
    size_t text_length = 0;
    if ((options->title_utf8 && !bridge_utf8(options->title_utf8, &text_length)) ||
        (options->font_path_utf8 && !bridge_utf8(options->font_path_utf8, &text_length))) {
        if (out_status)
            *out_status = CUI_BRIDGE_INVALID_UTF8;
        return NULL;
    }
    uint32_t max_nodes = options->max_nodes ? options->max_nodes : 256;
    uint32_t max_events = options->max_events ? options->max_events : 256;
    if (max_nodes > BRIDGE_NODE_LIMIT || max_events > 4096 || !max_nodes || !max_events) {
        if (out_status)
            *out_status = CUI_BRIDGE_CAPACITY;
        return NULL;
    }
    cui_bridge_app *app = calloc(1, sizeof(*app));
    if (!app) {
        if (out_status)
            *out_status = CUI_BRIDGE_OUT_OF_MEMORY;
        return NULL;
    }
    app->nodes = calloc((size_t)max_nodes + 1, sizeof(*app->nodes));
    app->events = calloc(max_events, sizeof(*app->events));
    app->event_payloads = calloc(max_events, sizeof(*app->event_payloads));
    if (!app->nodes || !app->events || !app->event_payloads) {
        status = CUI_BRIDGE_OUT_OF_MEMORY;
        goto failed;
    }
    app->max_nodes = max_nodes;
    app->max_events = max_events;
    app->width = options->width;
    app->height = options->height;
    app->backend = options->backend;
    app->next_id = 2;
    app->theme = cui_theme_light();
    app->theme_preset_index = UINT32_MAX;
    if (!cui_root_init(&app->root_view, NULL, 0, NULL, NULL)) {
        status = CUI_BRIDGE_CORE_ERROR;
        goto failed;
    }
    cui_config config = {.width = app->width, .height = app->height, .measure = bridge_measure};
    if (app->backend == CUI_BRIDGE_BACKEND_SDL) {
        status = cui_bridge_native_create(app, options->title_utf8, options->font_path_utf8,
                                          &config, window && window->initially_hidden);
        if (status != CUI_BRIDGE_OK)
            goto failed;
    }
    app->ui = cui_create(config);
    if (!app->ui) {
        status = CUI_BRIDGE_OUT_OF_MEMORY;
        goto failed;
    }
    if (out_status)
        *out_status = CUI_BRIDGE_OK;
    return app;
failed:
    cui_bridge_destroy(app);
    if (out_status)
        *out_status = status;
    return NULL;
}
static void bridge_free_node_resources(cui_bridge_node_record *node) {
    free(node->popover);
    node->popover = NULL;
    free(node->popover_style);
    node->popover_style = NULL;
    free(node->hover_card);
    node->hover_card = NULL;
    free(node->dock_toolbar_layout);
    node->dock_toolbar_layout = NULL;
    free(node->dialog);
    node->dialog = NULL;
    free(node->sheet);
    node->sheet = NULL;
    free(node->sheet_style);
    node->sheet_style = NULL;
    free(node->sheet_insets);
    node->sheet_insets = NULL;
    bridge_slider_remove(node->owner, node->own_slot);
    bridge_time_remove(node->owner, node->own_slot);
    bridge_skeleton_remove(node->owner, node->own_slot);
    bridge_spinner_remove(node->owner, node->own_slot);
    bridge_pagination_remove(node->owner, node->own_slot);
    bridge_icon_presentation_remove(node->owner, node->own_slot);
    bridge_badge_remove(node->owner, node->own_slot);
    bridge_rating_remove(node);
    if (node->owner)
        bridge_clear_control_motion(node->owner, node->own_slot);
    bridge_radio_tooltip_remove(node->owner, node->own_slot);
    free(node->radio_paints);
    node->radio_paints = NULL;
    free(node->button_paints);
    free(node->button_group_shell);
    node->button_paints = NULL;
    free(node->state_backgrounds);
    node->state_backgrounds = NULL;
    free(node->disclosure_config);
    free(node->disclosure_style);
    free(node->disclosure_headings);
    free(node->disclosure_titles);
    free(node->disclosure_divider);
    free(node->attachment_config);
    free(node->attachment_state);
    free(node->part_shadows);
    free(node->notification_card_style);
    free(node->notification_close_style);
    free(node->table_row_style);
    free(node->table_part_style);
    free(node->table_columns);
    free(node->date_presentation);
    free(node->date_actions);
    free(node->date_entry);
    free(node->date_time);
    free(node->date_availability);
    bridge_free_color_popup(node->color_popup);
    free(node->key);
    free(node->text);
    free(node->kbd);
    free(node->kbd_style);
    free(node->detail);
    free(node->avatar_placeholder);
    cui_edit_destroy(node->edit);
    free(node->edit_buffer);
    if (node->input_presentation) {
        free(node->input_presentation->placeholder);
        free(node->input_presentation);
    }
    free(node->suppressed_edit_keys);
    free(node->textarea_lines);
    free(node->textarea_layout);
    free(node->image_pixels);
    cui_tree_destroy(node->tree_model);
    free(node->tree_nodes);
    free(node->tree_expanded);
    free(node->tree_branches);
    free(node->tree_row_heights);
    free(node->tree_filter);
    free(node->tree_selection);
    free(node->tree_drag);
    free(node->otp_buffer);
    free(node->message_style);
    free(node->message_jump);
    cui_message_scroller_destroy(node->message_scroller);
    free(node->carousel_geometry);
    free(node->carousel_state);
    free(node->carousel_fit);
    free(node->resizable_slots);
    free(node->resizable_state);
    free(node->scrollbar_style);
    free(node->tabs);
    bridge_text_view_free(node->text_view);
    bridge_chart_free(node->chart);
    free(node->chart_tooltip);
    bridge_data_table_free(node->owner, node->data_table);
    free(node->plot_samples);
    bridge_plot_free_viewport(node->plot_viewport);
    free(node->command_rows);
    free(node->command_entries);
    free(node->command_keywords);
    free(node->command_slots);
    free(node->command_groups);
    cui_virtual_destroy(node->virtual_list);
    if (node->sidebar) {
        free(node->sidebar->menu);
        free(node->sidebar);
    }
    if (node->speech) {
        cui_speech_dispose(&node->speech->state);
        free(node->speech);
    }
    free(node->questionnaire);
    if (node->dock) {
        cui_dock_view_destroy(node->dock->view);
        cui_dock_destroy(node->dock->model);
        free(node->dock);
    }
    if (node->settings) {
        cui_settings_virtual_destroy(node->settings->workspace);
        for (size_t i = 0; i < 128; i++) {
            free(node->settings->defaults[i]);
            free(node->settings->selects[i]);
        }
        free(node->settings);
    }
    node->disclosure_config = NULL;
    node->disclosure_style = NULL;
    node->disclosure_headings = NULL;
    node->disclosure_titles = NULL;
    node->disclosure_divider = NULL;
    node->attachment_config = NULL;
    node->attachment_state = NULL;
    node->part_shadows = NULL;
    node->notification_card_style = NULL;
    node->notification_close_style = NULL;
    node->table_row_style = NULL;
    node->table_part_style = NULL;
    node->table_columns = NULL;
    node->date_presentation = NULL;
    node->date_actions = NULL;
    node->date_entry = NULL;
    node->date_time = NULL;
    node->date_availability = NULL;
    node->color_popup = NULL;
    node->key = node->text = node->detail = NULL;
    node->kbd = NULL;
    node->command_action = 0;
    node->kbd_style = NULL;
    node->avatar_placeholder = NULL;
    node->edit = NULL;
    node->edit_buffer = NULL;
    node->input_presentation = NULL;
    node->suppressed_edit_keys = NULL;
    node->textarea_lines = NULL;
    node->textarea_layout = NULL;
    node->image_pixels = NULL;
    node->tree_model = NULL;
    node->tree_nodes = NULL;
    node->tree_expanded = NULL;
    node->tree_branches = NULL;
    node->tree_row_heights = NULL;
    node->tree_filter = NULL;
    node->tree_selection = NULL;
    node->tree_drag = NULL;
    node->otp_buffer = NULL;
    node->message_scroller = NULL;
    node->carousel_geometry = NULL;
    node->carousel_state = NULL;
    node->carousel_fit = NULL;
    node->resizable_slots = NULL;
    node->resizable_state = NULL;
    node->text_view = NULL;
    node->chart = NULL;
    node->chart_tooltip = NULL;
    node->data_table = NULL;
    node->plot_samples = NULL;
    node->plot_viewport = NULL;
    node->plot_count = 0;
    node->command_rows = NULL;
    node->command_entries = NULL;
    node->command_keywords = NULL;
    node->command_slots = NULL;
    node->command_groups = NULL;
    node->virtual_list = NULL;
    node->sidebar = NULL;
    node->scrollbar_style = NULL;
    node->tabs = NULL;
    node->speech = NULL;
    node->questionnaire = NULL;
    node->dock = NULL;
    node->settings = NULL;
}
uint32_t cui_bridge_theme_preset_count(void) {
    size_t count = cui_theme_preset_count();
    return count > UINT32_MAX ? UINT32_MAX : (uint32_t)count;
}
cui_bridge_status cui_bridge_theme_preset_name(uint32_t index, char *out_utf8, uint32_t capacity,
                                               uint32_t *out_length) {
    if (!out_length || index >= cui_bridge_theme_preset_count())
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_str name = cui_theme_preset_name(index);
    if (!name.data || name.length > UINT32_MAX)
        return CUI_BRIDGE_CORE_ERROR;
    if (!out_utf8 || capacity <= name.length)
        return CUI_BRIDGE_CAPACITY;
    memcpy(out_utf8, name.data, name.length);
    out_utf8[name.length] = '\0';
    *out_length = (uint32_t)name.length;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_theme_preset(cui_bridge_app *app, uint32_t index) {
    if (!app || index >= cui_bridge_theme_preset_count())
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_theme theme;
    if (!cui_theme_preset_get(index, &theme))
        return CUI_BRIDGE_CORE_ERROR;
    app->theme = theme;
    app->theme_preset_index = index;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_get_theme_preset(const cui_bridge_app *app, uint32_t *out_index) {
    if (!app || !out_index)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (app->theme_preset_index == UINT32_MAX)
        return CUI_BRIDGE_EMPTY;
    *out_index = app->theme_preset_index;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_responsive_notifications_v1(cui_bridge_app *app,
                                                             uint32_t enabled) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    app->responsive_notifications = enabled != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_window_visible(cui_bridge_app *app, uint32_t visible) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (visible > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (app->backend != CUI_BRIDGE_BACKEND_SDL)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_bridge_native_set_window_visible(app, visible);
}
cui_bridge_status cui_bridge_get_window_visible(cui_bridge_app *app, uint32_t *visible) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!visible)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (app->backend != CUI_BRIDGE_BACKEND_SDL)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_bridge_native_get_window_visible(app, visible);
}
cui_bridge_status cui_bridge_set_window_close_guard_v1(cui_bridge_app *app, uint32_t enabled) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (app->backend != CUI_BRIDGE_BACKEND_SDL)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_bridge_native_set_window_close_guard(app, enabled != 0);
}
cui_bridge_status cui_bridge_get_window_close_request_v1(cui_bridge_app *app, uint32_t out_size,
                                                         cui_bridge_window_close_request_v1 *out) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out || out_size != sizeof *out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (app->backend != CUI_BRIDGE_BACKEND_SDL)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_bridge_native_get_window_close_request(app, out);
}
cui_bridge_status cui_bridge_resolve_window_close_request_v1(cui_bridge_app *app,
                                                             uint64_t request_id, uint32_t allow) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!request_id || allow > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (app->backend != CUI_BRIDGE_BACKEND_SDL)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    status = cui_bridge_native_resolve_window_close_request(app, request_id, allow != 0);
    if (status == CUI_BRIDGE_OK && allow)
        app->closed = true;
    return status;
}
cui_bridge_status cui_bridge_clipboard_set(cui_bridge_app *app, const char *text_utf8) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    size_t length = 0;
    status = bridge_utf8_limit(text_utf8, 65536, &length);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (app->backend != CUI_BRIDGE_BACKEND_SDL)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_bridge_native_clipboard_set(app, (cui_str){text_utf8, length});
}
cui_bridge_status cui_bridge_clipboard_get(cui_bridge_app *app, char *out_utf8, uint32_t capacity,
                                           uint32_t *out_length) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_utf8 || !out_length || !capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (app->backend != CUI_BRIDGE_BACKEND_SDL)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    return cui_bridge_native_clipboard_get(app, out_utf8, capacity, out_length);
}
static cui_bridge_status bridge_speech_node(cui_bridge_app *app, cui_bridge_node handle,
                                            cui_bridge_node_record **out) {
    cui_bridge_status status = bridge_valid_node(app, handle, out);
    if (status != CUI_BRIDGE_OK)
        return status;
    return (*out)->kind == CUI_BRIDGE_SPEECH && (*out)->speech ? CUI_BRIDGE_OK
                                                               : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_speech_start(cui_bridge_app *app, cui_bridge_node handle) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_speech_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->disabled || node->speech->state.status != CUI_SPEECH_IDLE)
        return CUI_BRIDGE_INVALID_STATE;
    if (app->event_count == app->max_events)
        return CUI_BRIDGE_CAPACITY;
    return cui_speech_start(&node->speech->state) ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_speech_report(cui_bridge_app *app, cui_bridge_node handle,
                                           const char *text_utf8, uint32_t final_phrase) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_speech_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    size_t length = 0;
    if (!bridge_utf8(text_utf8, &length))
        return CUI_BRIDGE_INVALID_UTF8;
    if (final_phrase > 1 || length > 4096)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bool queued =
        final_phrase
            ? cui_speech_report_phrase(node->speech->sink, (cui_str){text_utf8, length})
            : cui_speech_report_hypothesis(node->speech->sink, (cui_str){text_utf8, length});
    return queued ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_speech_finish(cui_bridge_app *app, cui_bridge_node handle) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_speech_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    return cui_speech_report_finish(node->speech->sink) ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_speech_transcript(cui_bridge_app *app, cui_bridge_node handle,
                                               char *out_utf8, uint32_t capacity,
                                               uint32_t *out_length) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_speech_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_utf8 || !out_length || !capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_str value = cui_speech_transcript(&node->speech->state);
    if (value.length >= capacity)
        return CUI_BRIDGE_CAPACITY;
    memcpy(out_utf8, value.data, value.length);
    out_utf8[value.length] = '\0';
    *out_length = (uint32_t)value.length;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_questionnaire_set_question(cui_bridge_app *app, cui_bridge_node handle,
                                                        uint32_t required, uint32_t multiple) {
    cui_bridge_node_record *question;
    cui_bridge_status status = bridge_valid_node(app, handle, &question);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (question->kind != CUI_BRIDGE_ITEM || !question->parent ||
        app->nodes[question->parent].kind != CUI_BRIDGE_QUESTIONNAIRE)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_questionnaire_owned *owned = app->nodes[question->parent].questionnaire;
    if (owned->state.initialized)
        return CUI_BRIDGE_INVALID_STATE;
    if (required > 1 || multiple > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    question->step_status = required | (multiple << 1);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_questionnaire_get_state(cui_bridge_app *app, cui_bridge_node handle,
                                                     cui_bridge_node *current, uint32_t *complete) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_QUESTIONNAIRE || !node->questionnaire ||
        !node->questionnaire->state.initialized)
        return CUI_BRIDGE_INVALID_STATE;
    if (!current || !complete)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_questionnaire_owned *owned = node->questionnaire;
    size_t index = owned->state.current;
    *current = index < owned->count
                   ? (cui_bridge_node){owned->question_slots[index],
                                       app->nodes[owned->question_slots[index]].generation}
                   : (cui_bridge_node){0};
    *complete = owned->state.complete;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_questionnaire_choice_selected(cui_bridge_app *app,
                                                           cui_bridge_node handle,
                                                           uint32_t *selected) {
    cui_bridge_node_record *choice;
    cui_bridge_status status = bridge_valid_node(app, handle, &choice);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!selected)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (choice->kind != CUI_BRIDGE_ITEM || !choice->parent)
        return CUI_BRIDGE_INVALID_STATE;
    cui_bridge_node_record *question = &app->nodes[choice->parent];
    if (question->kind != CUI_BRIDGE_ITEM || !question->parent)
        return CUI_BRIDGE_INVALID_STATE;
    cui_bridge_node_record *node = &app->nodes[question->parent];
    if (node->kind != CUI_BRIDGE_QUESTIONNAIRE || !node->questionnaire ||
        !node->questionnaire->state.initialized)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_questionnaire_owned *owned = node->questionnaire;
    for (uint32_t q = 0; q < owned->count; q++)
        if (owned->question_slots[q] == choice->parent)
            for (uint32_t c = 0; c < owned->items[q].choice_count; c++)
                if (owned->choice_slots[owned->item_runtime[q].choice_offset + c] == handle.slot) {
                    *selected = cui_questionnaire_choice_selected(&owned->state, q, c);
                    return CUI_BRIDGE_OK;
                }
    return CUI_BRIDGE_INVALID_STATE;
}
static cui_bridge_status bridge_questionnaire_move(cui_bridge_app *app, cui_bridge_node handle,
                                                   bool next) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_QUESTIONNAIRE || !node->questionnaire ||
        !node->questionnaire->state.initialized || node->disabled)
        return CUI_BRIDGE_INVALID_STATE;
    if (app->event_count == app->max_events)
        return CUI_BRIDGE_CAPACITY;
    return (next ? cui_questionnaire_next(&node->questionnaire->state)
                 : cui_questionnaire_previous(&node->questionnaire->state))
               ? CUI_BRIDGE_OK
               : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_questionnaire_next(cui_bridge_app *app, cui_bridge_node handle) {
    return bridge_questionnaire_move(app, handle, true);
}
cui_bridge_status cui_bridge_questionnaire_previous(cui_bridge_app *app, cui_bridge_node handle) {
    return bridge_questionnaire_move(app, handle, false);
}
cui_bridge_status cui_bridge_questionnaire_submit(cui_bridge_app *app, cui_bridge_node handle) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_QUESTIONNAIRE || !node->questionnaire ||
        !node->questionnaire->state.initialized || node->disabled)
        return CUI_BRIDGE_INVALID_STATE;
    if (app->max_events - app->event_count < (node->questionnaire->state.complete ? 1u : 2u))
        return CUI_BRIDGE_CAPACITY;
    return cui_questionnaire_submit(&node->questionnaire->state) ? CUI_BRIDGE_OK
                                                                 : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_dock_enable_live_panels_v1(cui_bridge_app *app,
                                                        cui_bridge_node handle) {
    cui_bridge_node_record *dock;
    cui_bridge_status status = bridge_valid_node(app, handle, &dock);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (dock->kind != CUI_BRIDGE_DOCK || !dock->dock)
        return CUI_BRIDGE_INVALID_STATE;
    dock->dock->live_panels = true;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_dock_set_panel_closable_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                        uint32_t closable) {
    cui_bridge_node_record *panel;
    cui_bridge_status status = bridge_valid_node(app, handle, &panel);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (panel->kind != CUI_BRIDGE_ITEM || !panel->parent)
        return CUI_BRIDGE_INVALID_STATE;
    const cui_bridge_node_record *dock = &app->nodes[panel->parent];
    if (!dock->dock || !dock->dock->live_panels)
        return CUI_BRIDGE_INVALID_STATE;
    if (closable > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (panel->dock_panel_closable != (closable != 0)) {
        panel->dock_panel_closable = closable != 0;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_dock_set_panel_controls_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                        uint32_t zoom, uint32_t flags) {
    cui_bridge_node_record *panel;
    cui_bridge_status status = bridge_valid_node(app, handle, &panel);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (panel->kind != CUI_BRIDGE_ITEM || !panel->parent || !app->nodes[panel->parent].dock)
        return CUI_BRIDGE_INVALID_STATE;
    if (zoom > CUI_BRIDGE_DOCK_ZOOM_NONE_V1 ||
        (flags &
         ~(uint32_t)(CUI_BRIDGE_DOCK_PANEL_MENU_V1 | CUI_BRIDGE_DOCK_PANEL_CLOSE_MENU_ONLY_V1)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (panel->dock_panel_zoom != zoom || panel->dock_panel_controls != flags) {
        panel->dock_panel_zoom = (uint8_t)zoom;
        panel->dock_panel_controls = (uint8_t)flags;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

static cui_dock_node bridge_dock_first_group(const cui_dock *model) {
    cui_dock_node_info info;
    cui_dock_node group = cui_dock_root(model);
    while (cui_dock_node_get(model, group, &info)) {
        if (info.kind == CUI_DOCK_TABS)
            return group;
        group = info.first;
    }
    return 0;
}

static cui_bridge_status bridge_dock_append_panel(cui_bridge_node_record *dock,
                                                  const cui_bridge_node_record *panel) {
    cui_dock *model = dock->dock->model;
    uint32_t active = (uint32_t)dock->value;
    cui_dock_node group;
    if (!active || !cui_dock_panel_find(model, dock->owner->nodes[active].id, &group, NULL))
        group = bridge_dock_first_group(model);
    cui_dock_result result = cui_dock_insert(model, group, panel->id, SIZE_MAX);
    if (result != CUI_DOCK_OK)
        return result == CUI_DOCK_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_INVALID_STATE;
    if (!active)
        dock->value = panel->own_slot;
    return CUI_BRIDGE_OK;
}

static bool bridge_dock_erase_panel(cui_bridge_node_record *dock,
                                    const cui_bridge_node_record *panel) {
    cui_bridge_app *app = dock->owner;
    cui_dock *model = dock->dock->model;
    cui_dock_node group;
    if (!cui_dock_panel_find(model, panel->id, &group, NULL) ||
        cui_dock_remove(model, panel->id) != CUI_DOCK_OK)
        return false;
    bool was_active = (uint32_t)dock->value == panel->own_slot;
    cui_id focused = cui_focused(app->ui);
    bool was_focused = focused == cui_dock_tab_id(dock->id, panel->id) ||
                       focused == cui_dock_close_id(dock->id, panel->id);
    if (was_active || was_focused) {
        uint32_t survivor = 0;
        uint64_t key;
        if (cui_dock_displayed_panel(model, group, NULL, NULL, &key) ||
            cui_dock_displayed_panel(model, bridge_dock_first_group(model), NULL, NULL, &key))
            for (uint32_t slot = dock->first_child; slot; slot = app->nodes[slot].next_sibling)
                if (app->nodes[slot].id == key) {
                    survivor = slot;
                    break;
                }
        if (was_active)
            dock->value = survivor;
        if (was_focused) {
            cui_id target = survivor ? cui_dock_tab_id(dock->id, app->nodes[survivor].id) : 0;
            (void)cui_focus_restore(app->ui, target);
        }
    }
    return true;
}

static bool bridge_dock_panels_live(const cui_bridge_node_record *dock) {
    return dock && dock->dock && dock->dock->live_panels;
}

static bool bridge_dock_panels_frozen(const cui_bridge_node_record *dock) {
    return dock && dock->dock && dock->dock->initialized && !dock->dock->live_panels;
}

static cui_bridge_status bridge_dock_panel(cui_bridge_app *app, cui_bridge_node dock_handle,
                                           cui_bridge_node panel_handle,
                                           cui_bridge_node_record **dock_out,
                                           cui_bridge_node_record **panel_out) {
    cui_bridge_node_record *dock, *panel;
    cui_bridge_status status = bridge_valid_node(app, dock_handle, &dock);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_valid_node(app, panel_handle, &panel);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (dock->kind != CUI_BRIDGE_DOCK || !dock->dock || !dock->dock->initialized ||
        panel->kind != CUI_BRIDGE_ITEM || panel->parent != dock_handle.slot)
        return CUI_BRIDGE_INVALID_STATE;
    *dock_out = dock;
    *panel_out = panel;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_dock_activate(cui_bridge_app *app, cui_bridge_node dock_handle,
                                           cui_bridge_node panel_handle) {
    cui_bridge_node_record *dock, *panel;
    cui_bridge_status status = bridge_dock_panel(app, dock_handle, panel_handle, &dock, &panel);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (dock->disabled)
        return CUI_BRIDGE_INVALID_STATE;
    if ((uint32_t)dock->value != panel_handle.slot && app->event_count == app->max_events)
        return CUI_BRIDGE_CAPACITY;
    if (cui_dock_activate(dock->dock->model, panel->id) != CUI_DOCK_OK)
        return CUI_BRIDGE_INVALID_STATE;
    if (dock->dock->live_panels)
        cui_invalidate(app->ui);
    if ((uint32_t)dock->value != panel_handle.slot) {
        dock->value = panel_handle.slot;
        bridge_change(app, dock_handle.slot);
    }
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_dock_move_split(cui_bridge_app *app, cui_bridge_node dock_handle,
                                             cui_bridge_node panel_handle,
                                             cui_bridge_node reference_handle, uint32_t axis,
                                             double ratio, uint32_t before) {
    cui_bridge_node_record *dock, *panel, *reference;
    cui_bridge_status status = bridge_dock_panel(app, dock_handle, panel_handle, &dock, &panel);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_dock_panel(app, dock_handle, reference_handle, &dock, &reference);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (dock->disabled || panel_handle.slot == reference_handle.slot)
        return CUI_BRIDGE_INVALID_STATE;
    if (axis > 1 || before > 1 || !isfinite(ratio) || ratio <= 0 || ratio >= 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_dock_node tab;
    if (!cui_dock_panel_find(dock->dock->model, reference->id, &tab, NULL))
        return CUI_BRIDGE_INVALID_STATE;
    cui_dock_result result = cui_dock_move_split(
        dock->dock->model, panel->id, tab,
        axis == 0 ? CUI_DOCK_SPLIT_HORIZONTAL : CUI_DOCK_SPLIT_VERTICAL, ratio, before != 0, NULL);
    if (result == CUI_DOCK_OK && dock->dock->live_panels)
        cui_invalidate(app->ui);
    return result == CUI_DOCK_OK         ? CUI_BRIDGE_OK
           : result == CUI_DOCK_CAPACITY ? CUI_BRIDGE_CAPACITY
                                         : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_dock_get_active(cui_bridge_app *app, cui_bridge_node handle,
                                             cui_bridge_node *out_panel) {
    cui_bridge_node_record *dock;
    cui_bridge_status status = bridge_valid_node(app, handle, &dock);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_panel)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (dock->kind != CUI_BRIDGE_DOCK || !dock->dock || !dock->dock->initialized)
        return CUI_BRIDGE_INVALID_STATE;
    uint32_t slot = (uint32_t)dock->value;
    *out_panel = slot && slot <= app->max_nodes && app->nodes[slot].live &&
                         app->nodes[slot].parent == handle.slot
                     ? (cui_bridge_node){slot, app->nodes[slot].generation}
                     : (cui_bridge_node){0};
    return CUI_BRIDGE_OK;
}
static cui_id bridge_dock_allocation_id(cui_id id) {
    return id ^ UINT64_C(0x93e5cf7a602a3041);
}
cui_bridge_status cui_bridge_dock_panel_bounds(cui_bridge_app *app, cui_bridge_node dock_handle,
                                               cui_bridge_node panel_handle,
                                               cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *dock, *panel;
    cui_bridge_status status = bridge_dock_panel(app, dock_handle, panel_handle, &dock, &panel);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_bounds)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_rect allocation;
    if (cui_core_completed_box_bounds(app->ui, bridge_dock_allocation_id(dock->id), &allocation) &&
        (allocation.w <= 0 || allocation.h <= 0))
        return CUI_BRIDGE_INVALID_STATE;
    cui_rect bounds = cui_bounds(app->ui, cui_dock_tab_id(dock->id, panel->id));
    if (!isfinite(bounds.x) || !isfinite(bounds.y) || bounds.w <= 0 || bounds.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out_bounds = (cui_bridge_rect){bounds.x, bounds.y, bounds.w, bounds.h};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_dock_serialize(cui_bridge_app *app, cui_bridge_node handle,
                                            char *destination, uint32_t capacity,
                                            uint32_t *required_capacity) {
    cui_bridge_node_record *dock;
    cui_bridge_status status = bridge_valid_node(app, handle, &dock);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!required_capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (dock->kind != CUI_BRIDGE_DOCK || !dock->dock || !dock->dock->initialized)
        return CUI_BRIDGE_INVALID_STATE;
    size_t length = 0;
    cui_dock_result result = cui_dock_serialize(dock->dock->model, NULL, 0, &length);
    if (result != CUI_DOCK_OK || length >= UINT32_MAX)
        return CUI_BRIDGE_CORE_ERROR;
    *required_capacity = (uint32_t)length + 1;
    if (!destination || capacity <= length)
        return CUI_BRIDGE_CAPACITY;
    result = cui_dock_serialize(dock->dock->model, destination, capacity, &length);
    if (result != CUI_DOCK_OK)
        return result == CUI_DOCK_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_CORE_ERROR;
    destination[length] = 0;
    return CUI_BRIDGE_OK;
}

/* Versioned envelope around the Base model text. Each roster row holds the
 * session-local panel ID and the exact Item key. Integers are little-endian. */
static const uint8_t bridge_dock_layout_magic[] = {'C', 'U', 'I', 'D', 'L', 'A', 'Y', 1};
static const char bridge_dock_layout_model[] = "CUIDOCK 1 ";
enum {
    BRIDGE_DOCK_LAYOUT_HEADER = sizeof bridge_dock_layout_magic + 2,
    BRIDGE_DOCK_LAYOUT_ROW = 10
};

cui_bridge_status cui_bridge_dock_save_layout_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint8_t *destination, uint32_t capacity,
                                                 uint32_t *required_bytes) {
    cui_bridge_node_record *dock;
    cui_bridge_status status = bridge_valid_node(app, handle, &dock);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!required_bytes)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!dock->dock || !dock->dock->initialized)
        return CUI_BRIDGE_INVALID_STATE;

    size_t prefix = BRIDGE_DOCK_LAYOUT_HEADER, count = 0, selected = 0, model_length;
    for (uint32_t slot = dock->first_child; slot; slot = app->nodes[slot].next_sibling) {
        prefix += BRIDGE_DOCK_LAYOUT_ROW + strlen(app->nodes[slot].key);
        count++;
        if (slot == (uint32_t)dock->value)
            selected = count;
    }
    if (count && !selected)
        return CUI_BRIDGE_INVALID_STATE;
    cui_dock_result result = cui_dock_serialize(dock->dock->model, NULL, 0, &model_length);
    if (result != CUI_DOCK_OK)
        return result == CUI_DOCK_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_CORE_ERROR;
    size_t size = prefix + model_length + 1;
    if (size > CUI_BRIDGE_DOCK_LAYOUT_LIMIT_V1)
        return CUI_BRIDGE_CAPACITY;
    *required_bytes = (uint32_t)size;
    if (!destination || capacity < size)
        return CUI_BRIDGE_CAPACITY;

    memcpy(destination, bridge_dock_layout_magic, sizeof bridge_dock_layout_magic);
    destination[BRIDGE_DOCK_LAYOUT_HEADER - 2] = (uint8_t)count;
    destination[BRIDGE_DOCK_LAYOUT_HEADER - 1] = (uint8_t)selected;
    uint8_t *row = destination + BRIDGE_DOCK_LAYOUT_HEADER;
    for (uint32_t slot = dock->first_child; slot; slot = app->nodes[slot].next_sibling) {
        const cui_bridge_node_record *panel = &app->nodes[slot];
        size_t key_length = strlen(panel->key);
        for (unsigned i = 0; i < 8; i++)
            row[i] = (uint8_t)(panel->id >> (i * 8));
        row[8] = (uint8_t)key_length;
        row[9] = (uint8_t)(key_length >> 8);
        memcpy(row + BRIDGE_DOCK_LAYOUT_ROW, panel->key, key_length);
        row += BRIDGE_DOCK_LAYOUT_ROW + key_length;
    }
    result = cui_dock_serialize(dock->dock->model, (char *)row, size - prefix, NULL);
    return result == CUI_DOCK_OK ? CUI_BRIDGE_OK : CUI_BRIDGE_CORE_ERROR;
}

cui_bridge_status cui_bridge_dock_restore_layout_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    const uint8_t *data, uint32_t bytes) {
    cui_bridge_node_record *dock;
    cui_bridge_status status = bridge_valid_node(app, handle, &dock);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!dock->dock)
        return CUI_BRIDGE_INVALID_STATE;
    if (bytes > CUI_BRIDGE_DOCK_LAYOUT_LIMIT_V1)
        return CUI_BRIDGE_CAPACITY;
    if (!data || bytes <= BRIDGE_DOCK_LAYOUT_HEADER ||
        memcmp(data, bridge_dock_layout_magic, sizeof bridge_dock_layout_magic) != 0 ||
        data[bytes - 1] != 0)
        return CUI_BRIDGE_INVALID_ARGUMENT;

    const size_t count = data[BRIDGE_DOCK_LAYOUT_HEADER - 2];
    const size_t selected = data[BRIDGE_DOCK_LAYOUT_HEADER - 1];
    uint32_t slots[64], selected_slot = 0;
    bool seen[64] = {0};
    cui_dock_key_remap keys[64];
    if (count > 64 || selected > count || (count && !selected))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    size_t current_count = 0;
    for (uint32_t slot = dock->first_child; slot; slot = app->nodes[slot].next_sibling)
        slots[current_count++] = slot;
    if (count != current_count)
        return CUI_BRIDGE_INVALID_STATE;

    size_t offset = BRIDGE_DOCK_LAYOUT_HEADER;
    for (size_t i = 0; i < count; i++) {
        if (bytes - offset < BRIDGE_DOCK_LAYOUT_ROW)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        const uint8_t *row = data + offset;
        uint64_t saved_id = 0;
        for (unsigned byte = 0; byte < 8; byte++)
            saved_id |= (uint64_t)row[byte] << (byte * 8);
        size_t key_length = row[8] | (size_t)row[9] << 8;
        offset += BRIDGE_DOCK_LAYOUT_ROW;
        if (!saved_id || !key_length || key_length > bytes - offset)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        size_t index = 0;
        for (; index < current_count; index++) {
            const char *key = app->nodes[slots[index]].key;
            if (strlen(key) == key_length && memcmp(key, data + offset, key_length) == 0)
                break;
        }
        if (index == current_count)
            return CUI_BRIDGE_INVALID_STATE;
        if (seen[index])
            return CUI_BRIDGE_INVALID_ARGUMENT;
        seen[index] = true;
        keys[i] = (cui_dock_key_remap){saved_id, app->nodes[slots[index]].id};
        if (i + 1 == selected)
            selected_slot = slots[index];
        offset += key_length;
    }
    size_t remaining = bytes - offset;
    if (remaining < sizeof bridge_dock_layout_model ||
        memcmp(data + offset, bridge_dock_layout_model, sizeof bridge_dock_layout_model - 1) != 0)
        return CUI_BRIDGE_INVALID_ARGUMENT;

    cui_dock_result result = cui_dock_restore_mapped_internal(
        dock->dock->model, (cui_str){(const char *)data + offset, remaining - 1}, keys, count);
    if (result != CUI_DOCK_OK)
        return result == CUI_DOCK_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_INVALID_ARGUMENT;
    dock->value = selected_slot;
    dock->dock->initialized = true;
    dock->dock->refresh_panels = true;
    cui_dock_view_reset(dock->dock->view);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_settings_node(cui_bridge_app *app, cui_bridge_node handle,
                                              cui_bridge_node_record **out) {
    cui_bridge_status status = bridge_valid_node(app, handle, out);
    if (status != CUI_BRIDGE_OK)
        return status;
    return (*out)->kind == CUI_BRIDGE_SETTINGS && (*out)->settings ? CUI_BRIDGE_OK
                                                                   : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_settings_set_query(cui_bridge_app *app, cui_bridge_node handle,
                                                const char *query_utf8) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_settings_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    size_t length = 0;
    status = bridge_utf8_limit(query_utf8, 256, &length);
    if (status != CUI_BRIDGE_OK)
        return status;
    memcpy(node->settings->query, query_utf8, length + 1);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_settings_get_page(cui_bridge_app *app, cui_bridge_node handle,
                                               cui_bridge_node *out_page) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_settings_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_page)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_settings_owned *owned = node->settings;
    if (!owned->initialized || owned->state.selected_page >= owned->page_count)
        return CUI_BRIDGE_INVALID_STATE;
    uint32_t slot = owned->page_slots[owned->state.selected_page];
    *out_page = (cui_bridge_node){slot, app->nodes[slot].generation};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_settings_set_page(cui_bridge_app *app, cui_bridge_node handle,
                                               cui_bridge_node page_handle) {
    cui_bridge_node_record *node, *page;
    cui_bridge_status status = bridge_settings_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_valid_node(app, page_handle, &page);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_settings_owned *owned = node->settings;
    if (!owned->initialized || page->parent != handle.slot || node->disabled)
        return CUI_BRIDGE_INVALID_STATE;
    for (uint32_t i = 0; i < owned->page_count; i++)
        if (owned->page_slots[i] == page_handle.slot) {
            if (owned->state.selected_page != i) {
                if (app->event_count == app->max_events)
                    return CUI_BRIDGE_CAPACITY;
                owned->state.selected_page = i;
                owned->state.selected_group = CUI_SETTINGS_NO_GROUP;
                node->value = page_handle.slot;
                bridge_change(app, handle.slot);
            }
            return CUI_BRIDGE_OK;
        }
    return CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_settings_reset_page(cui_bridge_app *app, cui_bridge_node handle,
                                                 cui_bridge_node page_handle) {
    cui_bridge_node_record *node, *page;
    cui_bridge_status status = bridge_settings_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_valid_node(app, page_handle, &page);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_settings_owned *owned = node->settings;
    if (!owned->initialized || page->parent != handle.slot || node->disabled)
        return CUI_BRIDGE_INVALID_STATE;
    for (uint32_t i = 0; i < owned->page_count; i++)
        if (owned->page_slots[i] == page_handle.slot) {
            uint32_t events_needed = 0;
            const cui_setting_page *model = &owned->pages[i];
            for (size_t g = 0; g < model->count; g++)
                events_needed += (uint32_t)model->groups[g].count;
            if (app->max_events - app->event_count < events_needed)
                return CUI_BRIDGE_CAPACITY;
            (void)cui_settings_reset_page(&owned->pages[i], (cui_str){0});
            return CUI_BRIDGE_OK;
        }
    return CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_settings_set_virtualization_v1(cui_bridge_app *app,
                                                            cui_bridge_node handle,
                                                            uint32_t enabled, uint32_t overscan) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_settings_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (enabled > 1 || overscan > BRIDGE_SETTINGS_GROUP_LIMIT)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_settings_owned *owned = node->settings;
    if ((owned->workspace != NULL) == (enabled != 0) && (!enabled || owned->overscan == overscan))
        return CUI_BRIDGE_OK;
    cui_settings_virtual *workspace = NULL;
    if (enabled) {
        workspace = cui_settings_virtual_create(
            (cui_settings_virtual_config){.page_capacity = BRIDGE_SETTINGS_PAGE_LIMIT,
                                          .groups_per_page = BRIDGE_SETTINGS_GROUP_LIMIT,
                                          .overscan = overscan});
        if (!workspace)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    for (uint32_t i = 0; i < owned->field_count; i++) {
        bridge_settings_select *select = owned->selects[i];
        if (select && select->dropdown.menu.overlay.open)
            cui_menu_tree_init(&select->dropdown.menu, select->dropdown.menu.overlay.id);
    }
    cui_settings_virtual_destroy(owned->workspace);
    owned->workspace = workspace;
    owned->overscan = overscan;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_settings_get_viewport_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t *out_virtualized,
                                                      uint32_t *out_mounted_groups) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_settings_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_virtualized || !out_mounted_groups || out_virtualized == out_mounted_groups)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const bridge_settings_owned *owned = node->settings;
    if (!owned->initialized || owned->last_frame != app->last_core_frame ||
        app->frame_error != CUI_BRIDGE_OK)
        return CUI_BRIDGE_INVALID_STATE;
    *out_virtualized = owned->virtualized;
    *out_mounted_groups = owned->mounted_groups;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_settings_jump_to_group_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       cui_bridge_node group_handle) {
    cui_bridge_node_record *node, *group;
    cui_bridge_status status = bridge_settings_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_valid_node(app, group_handle, &group);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_settings_owned *owned = node->settings;
    if (!owned->initialized || node->disabled || !group->parent ||
        app->nodes[group->parent].parent != handle.slot)
        return CUI_BRIDGE_INVALID_STATE;
    for (uint32_t p = 0; p < owned->page_count; p++) {
        if (owned->page_slots[p] != group->parent)
            continue;
        const cui_setting_page *page = &owned->pages[p];
        size_t first_group = (size_t)(page->groups - owned->groups);
        for (size_t g = 0; g < page->count; g++) {
            if (owned->group_slots[first_group + g] != group_handle.slot)
                continue;
            if (!cui_setting_group_matches(&page->groups[g], cui_string(owned->query)))
                return CUI_BRIDGE_INVALID_STATE;
            cui_bridge_node page_handle = {group->parent, app->nodes[group->parent].generation};
            status = cui_bridge_settings_set_page(app, handle, page_handle);
            if (status != CUI_BRIDGE_OK)
                return status;
            owned->state.selected_group = g;
            owned->state.pending_group_scroll = true;
            cui_invalidate(app->ui);
            return CUI_BRIDGE_OK;
        }
    }
    return CUI_BRIDGE_INVALID_STATE;
}
static cui_id bridge_settings_control_id(cui_id settings, const bridge_settings_owned *owned,
                                         uint32_t index) {
    return cui_settings_part_id(settings, owned->field_pages[index], owned->field_groups[index],
                                owned->field_items[index], 24);
}

cui_bridge_status cui_bridge_settings_field_bounds(cui_bridge_app *app, cui_bridge_node handle,
                                                   cui_bridge_node field_handle,
                                                   cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node, *field;
    cui_bridge_status status = bridge_settings_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_valid_node(app, field_handle, &field);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_bounds)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_settings_owned *owned = node->settings;
    if (!owned->initialized)
        return CUI_BRIDGE_INVALID_STATE;
    for (uint32_t i = 0; i < owned->field_count; i++)
        if (owned->field_slots[i] == field_handle.slot) {
            if (owned->state.selected_page != owned->field_pages[i])
                return CUI_BRIDGE_INVALID_STATE;
            cui_rect bounds = cui_bounds(app->ui, bridge_settings_control_id(node->id, owned, i));
            if (!isfinite(bounds.x) || !isfinite(bounds.y) || bounds.w <= 0 || bounds.h <= 0)
                return CUI_BRIDGE_INVALID_STATE;
            *out_bounds = (cui_bridge_rect){bounds.x, bounds.y, bounds.w, bounds.h};
            return CUI_BRIDGE_OK;
        }
    return CUI_BRIDGE_INVALID_STATE;
}
static void bridge_free_event_payload(cui_bridge_app *app, cui_bridge_event_payload *payload) {
    if (payload->payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET) {
        bridge_data_table_set_snapshot *snapshot = payload->table_set;
        app->data_table_selection_bytes -=
            bridge_data_table_set_snapshot_bytes(snapshot->previous_count, snapshot->value_count);
        free(snapshot);
    } else if (payload->has_button_group)
        free(payload->button_group);
    else
        free(payload->text);
}
static void bridge_consume_event(cui_bridge_app *app) {
    bridge_free_event_payload(app, &app->event_payloads[app->event_head]);
    app->event_payloads[app->event_head] = (cui_bridge_event_payload){0};
    app->event_head = (app->event_head + 1) % app->max_events;
    --app->event_count;
}
void cui_bridge_destroy(cui_bridge_app *app) {
    if (!app || app->building_chart_tooltip)
        return;
    if (app->icons && app->icons->busy)
        return; /* No destruction inside a resource operation; caller retries. */
    if (app->running) {
        app->destroy_requested = true;
        app->closed = true;
        return;
    }
    if (app->nodes)
        for (uint32_t i = 1; i <= app->max_nodes; i++)
            bridge_free_node_resources(&app->nodes[i]);
    cui_root_dispose(&app->root_view);
    cui_destroy(app->ui);
    cui_bridge_native_destroy(app);
    if (app->event_payloads)
        for (uint32_t i = 0; i < app->max_events; i++)
            bridge_free_event_payload(app, &app->event_payloads[i]);
    free(app->event_payloads);
    free(app->events);
    free(app->tree_invocations);
    free(app->tree_contexts);
    free(app->tree_memberships);
    free(app->tree_drops);
    free(app->tree_transfers);
    free(app->notification_entries);
    free(app->notifications);
    free(app->nodes);
    free(app->slider);
    free(app->time_fields);
    bridge_icon_app_destroy(app);
    free(app->skeletons);
    free(app->spinners);
    free(app->pagination);
    free(app->control_motions);
    free(app->radio_tooltips);
    free(app->button_group_workspace);
    free(app->button_group_draw_v2);
    free(app->radio_group_draw_v2);
    free(app);
}
/* Tags used only by the versioned factories. Attachment owns values 1–4. */
enum {
    BRIDGE_NOTIFICATION_ACTION = 5,
    BRIDGE_NOTIFICATION_BODY = 6,
    BRIDGE_NOTIFICATION_ACTIONS = 7,
    BRIDGE_CAROUSEL_SLOT_BASE = 8,
    BRIDGE_DIALOG_SLOT_BASE = 16,
    BRIDGE_DATA_TABLE_CONTENT = 32,
    BRIDGE_TABLE_CELL_CONTENT = 33,
    BRIDGE_SIDEBAR_SLOT_BASE = 34,
    BRIDGE_TABLE_PART_BASE = BRIDGE_SIDEBAR_SLOT_BASE + CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1
};
enum {
    BRIDGE_TABLE_CAPTION = CUI_BRIDGE_TABLE_SECTION_FOOTER_V1 + 1,
    BRIDGE_TABLE_LIVE_CELL_CONTENT = BRIDGE_TABLE_PART_BASE + BRIDGE_TABLE_CAPTION + 1,
    BRIDGE_SHEET_FOOTER,
    BRIDGE_SHEET_HEADER,
    BRIDGE_MESSAGE_SLOT_BASE = BRIDGE_SHEET_HEADER,
    BRIDGE_SETTINGS_DESCRIPTION = BRIDGE_MESSAGE_SLOT_BASE + CUI_BRIDGE_MESSAGE_FOOTER_V1 + 1,
    BRIDGE_COMMAND_SLOT_BASE = BRIDGE_SETTINGS_DESCRIPTION,
    BRIDGE_PASSIVE_ITEM_CONTENT = BRIDGE_COMMAND_SLOT_BASE + CUI_BRIDGE_COMMAND_EMPTY_V1 + 1,
    BRIDGE_DATA_TABLE_LIVE_CONTENT,
    BRIDGE_SETTINGS_LIVE_DESCRIPTION,
    BRIDGE_DOCK_TOOLBAR
};
enum { BRIDGE_TABLE_CONTENT_PASSIVE = 1, BRIDGE_TABLE_CONTENT_LIVE };
enum { BRIDGE_MESSAGE_ROWS = 64 };

static bool bridge_settings_description_kind(cui_bridge_kind kind, uint8_t mode) {
    return bridge_passive_content_kind(kind) ||
           (mode == BRIDGE_SETTINGS_DESCRIPTION_LIVE &&
            (kind == CUI_BRIDGE_BUTTON || kind == CUI_BRIDGE_CHECKBOX ||
             kind == CUI_BRIDGE_SWITCH || kind == CUI_BRIDGE_TOGGLE || kind == CUI_BRIDGE_INPUT ||
             bridge_bounded_choice_kind(kind)));
}

static bool bridge_dock_toolbar_kind(cui_bridge_kind kind) {
    return bridge_passive_content_kind(kind) || kind == CUI_BRIDGE_BUTTON ||
           kind == CUI_BRIDGE_BUTTON_GROUP || kind == CUI_BRIDGE_CHECKBOX ||
           kind == CUI_BRIDGE_SWITCH || kind == CUI_BRIDGE_TOGGLE || kind == CUI_BRIDGE_INPUT ||
           bridge_bounded_choice_kind(kind);
}

static bool bridge_table_section(const cui_bridge_node_record *part) {
    return part->table_part && part->table_part < BRIDGE_TABLE_CAPTION;
}

static bool bridge_table_has_sections(const cui_bridge_app *app,
                                      const cui_bridge_node_record *table) {
    for (uint32_t child = table->first_child; child; child = app->nodes[child].next_sibling)
        if (bridge_table_section(&app->nodes[child]))
            return true;
    return false;
}

static bool bridge_static_table_row(const cui_bridge_app *app, const cui_bridge_node_record *row) {
    if (row->kind != CUI_BRIDGE_ITEM || row->table_part || !row->parent)
        return false;
    const cui_bridge_node_record *parent = &app->nodes[row->parent];
    return parent->kind == CUI_BRIDGE_TABLE || bridge_table_section(parent);
}

static bool bridge_is_static_table_cell(const cui_bridge_app *app,
                                        const cui_bridge_node_record *cell) {
    return cell->kind == CUI_BRIDGE_ITEM && cell->parent &&
           bridge_static_table_row(app, &app->nodes[cell->parent]);
}

static unsigned bridge_table_cell_span(const cui_bridge_node_record *cell) {
    return cell->table_cell_span ? cell->table_cell_span : 1;
}

static unsigned bridge_table_row_columns(const cui_bridge_app *app,
                                         const cui_bridge_node_record *row, uint32_t skip) {
    unsigned columns = 0;
    for (uint32_t cell = row->first_child; cell; cell = app->nodes[cell].next_sibling)
        if (cell != skip)
            columns += bridge_table_cell_span(&app->nodes[cell]);
    return columns;
}

static bool bridge_in_message(const cui_bridge_node_record *node) {
    const cui_bridge_app *app = node->owner;
    for (;;) {
        if (node->kind == CUI_BRIDGE_MESSAGE || node->kind == CUI_BRIDGE_MESSAGE_SCROLLER)
            return true;
        if (!node->parent)
            return false;
        node = &app->nodes[node->parent];
    }
}

static uint32_t *bridge_child_link(cui_bridge_node_record *parent, uint32_t slot, size_t *index) {
    uint32_t *link = &parent->first_child;
    *index = 0;
    while (*link && *link != slot) {
        link = &parent->owner->nodes[*link].next_sibling;
        ++(*index);
    }
    return link;
}

typedef struct {
    char *key, *text, *detail;
} bridge_node_strings;

static void bridge_node_initialize(cui_bridge_app *app, uint32_t slot, uint32_t parent_slot,
                                   cui_bridge_kind kind, bridge_node_strings strings) {
    cui_bridge_node_record *node = &app->nodes[slot];
    const cui_bridge_node_record *parent = &app->nodes[parent_slot];
    *node = (cui_bridge_node_record){
        .generation = node->generation + 1,
        .live = true,
        .kind = kind,
        .in_command_slot = parent->in_command_slot,
        .in_passive_item_content = parent->in_passive_item_content,
        .in_dock_toolbar = parent->in_dock_toolbar,
        .settings_description_content = parent->settings_description_content,
        .table_content = parent->table_content,
        .owner = app,
        .own_slot = slot,
        .parent = parent_slot,
        .id = kind == CUI_BRIDGE_EDITOR ? app->next_id++ << 32 : app->next_id++,
        .key = strings.key,
        .text = strings.text,
        .detail = strings.detail,
        .minimum = 0,
        .maximum = kind == CUI_BRIDGE_NUMBER_INPUT ? 100 : 1,
        .step = kind == CUI_BRIDGE_NUMBER_INPUT ? 1 : 0.01,
        .value = kind == CUI_BRIDGE_PAGINATION ? 1 : 0,
        .total = kind == CUI_BRIDGE_RATING ? 5 : 10,
        .size = kind == CUI_BRIDGE_BUTTON ? CUI_BRIDGE_SIZE_BASE : CUI_BRIDGE_SIZE_INHERIT,
    };
}

static bool bridge_editable_lineage(const cui_bridge_app *app, uint32_t parent,
                                    bool in_settings_description) {
    for (uint32_t slot = parent; slot; slot = app->nodes[slot].parent) {
        const cui_bridge_node_record *node = &app->nodes[slot];
        if ((node->kind == CUI_BRIDGE_SETTINGS && node->settings && node->settings->initialized &&
             !in_settings_description) ||
            (node->kind == CUI_BRIDGE_QUESTIONNAIRE && node->questionnaire &&
             node->questionnaire->state.initialized))
            return false;
    }
    return true;
}

static cui_bridge_status bridge_node_create_at(cui_bridge_app *app, cui_bridge_node parent,
                                               cui_bridge_kind kind, const char *key_utf8,
                                               uint32_t slot_tag, uint32_t before,
                                               cui_bridge_node *out_node) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (kind == CUI_BRIDGE_SLIDER_MODEL)
        return CUI_BRIDGE_INVALID_STATE; /* Versioned factory supplies atomic config+pair. */
    if (!out_node || kind < CUI_BRIDGE_ROW ||
        (kind > CUI_BRIDGE_SETTINGS && kind != CUI_BRIDGE_BUTTON_GROUP &&
         kind != CUI_BRIDGE_DATE_TIME_PICKER))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bool root = parent.slot == 0 && parent.generation == 0;
    uint8_t description_mode =
        slot_tag == BRIDGE_SETTINGS_DESCRIPTION        ? BRIDGE_SETTINGS_DESCRIPTION_PASSIVE
        : slot_tag == BRIDGE_SETTINGS_LIVE_DESCRIPTION ? BRIDGE_SETTINGS_DESCRIPTION_LIVE
                                                       : 0;
    bool settings_description = description_mode != 0;
    uint32_t command_role =
        slot_tag > BRIDGE_COMMAND_SLOT_BASE &&
                slot_tag <= BRIDGE_COMMAND_SLOT_BASE + CUI_BRIDGE_COMMAND_EMPTY_V1
            ? slot_tag - BRIDGE_COMMAND_SLOT_BASE
            : 0;
    bool passive_item_content = slot_tag == BRIDGE_PASSIVE_ITEM_CONTENT;
    bool dock_toolbar = slot_tag == BRIDGE_DOCK_TOOLBAR;
    bool owned_attachment =
        settings_description || command_role || passive_item_content || dock_toolbar;
    bool data_table_live = slot_tag == BRIDGE_DATA_TABLE_LIVE_CONTENT;
    bool data_table_content = slot_tag == BRIDGE_DATA_TABLE_CONTENT || data_table_live;
    uint8_t table_content =
        data_table_live || slot_tag == BRIDGE_TABLE_LIVE_CELL_CONTENT ? BRIDGE_TABLE_CONTENT_LIVE
        : data_table_content || slot_tag == BRIDGE_TABLE_CELL_CONTENT ? BRIDGE_TABLE_CONTENT_PASSIVE
                                                                      : 0;
    uint32_t sidebar_role =
        slot_tag > BRIDGE_SIDEBAR_SLOT_BASE && slot_tag <= BRIDGE_TABLE_PART_BASE
            ? slot_tag - BRIDGE_SIDEBAR_SLOT_BASE
            : 0;
    uint32_t table_part =
        slot_tag > BRIDGE_TABLE_PART_BASE && slot_tag < BRIDGE_TABLE_LIVE_CELL_CONTENT
            ? slot_tag - BRIDGE_TABLE_PART_BASE
            : 0;
    uint32_t dialog_role =
        slot_tag > BRIDGE_DIALOG_SLOT_BASE && slot_tag < BRIDGE_DATA_TABLE_CONTENT
            ? slot_tag - BRIDGE_DIALOG_SLOT_BASE
            : 0;
    uint32_t carousel_role =
        slot_tag > BRIDGE_CAROUSEL_SLOT_BASE && slot_tag < BRIDGE_DIALOG_SLOT_BASE
            ? slot_tag - BRIDGE_CAROUSEL_SLOT_BASE
            : 0;
    bool notification_child =
        slot_tag >= BRIDGE_NOTIFICATION_ACTION && slot_tag <= BRIDGE_NOTIFICATION_ACTIONS;
    uint32_t notification_role = notification_child ? slot_tag - BRIDGE_NOTIFICATION_ACTION : 0;
    uint32_t attachment_role = slot_tag < BRIDGE_NOTIFICATION_ACTION ? slot_tag : 0;
    uint8_t message_role =
        slot_tag > BRIDGE_MESSAGE_SLOT_BASE && slot_tag < BRIDGE_SETTINGS_DESCRIPTION
            ? (uint8_t)(slot_tag - BRIDGE_MESSAGE_SLOT_BASE)
            : 0;
    bool notification_descendant = false, sidebar_descendant = false, sheet_slot_descendant = false;
    cui_bridge_node_record *p = NULL;
    uint32_t *insert_link = NULL;
    size_t insert_index = 0;
    if (root) {
        if (app->root ||
            (kind != CUI_BRIDGE_ROW && kind != CUI_BRIDGE_COLUMN && kind != CUI_BRIDGE_ROOT_VIEW))
            return CUI_BRIDGE_INVALID_STATE;
    } else {
        p = bridge_node(app, parent);
        if (!p)
            return CUI_BRIDGE_STALE_HANDLE;
        if (p->table_part == BRIDGE_TABLE_CAPTION ||
            (p->kind == CUI_BRIDGE_TABLE && !table_part && bridge_table_has_sections(app, p)))
            return CUI_BRIDGE_INVALID_STATE;
        bool cell_choice = bridge_data_table_choice(app, p);
        if ((cell_choice && kind != CUI_BRIDGE_ITEM) || bridge_data_table_choice_item(app, p) ||
            (!cell_choice && p->table_content == BRIDGE_TABLE_CONTENT_PASSIVE &&
             !bridge_passive_content_kind(kind)) ||
            (!cell_choice && p->table_content == BRIDGE_TABLE_CONTENT_LIVE &&
             !bridge_live_table_content_kind(kind) &&
             !(bridge_bounded_choice_kind(kind) && bridge_data_table_cell_slot(app, p))))
            return CUI_BRIDGE_INVALID_STATE;
        if (kind == CUI_BRIDGE_ROOT_VIEW ||
            (p->settings_description_content &&
             (p->kind == CUI_BRIDGE_ITEM ||
              (bridge_description_choice(p)
                   ? kind != CUI_BRIDGE_ITEM
                   : !bridge_settings_description_kind(kind, p->settings_description_content)))) ||
            (p->in_passive_item_content && !bridge_passive_content_kind(kind)) ||
            (p->in_dock_toolbar &&
             (p->kind == CUI_BRIDGE_ITEM ||
              (bridge_dock_toolbar_choice(p) ? kind != CUI_BRIDGE_ITEM
                                             : !bridge_dock_toolbar_kind(kind)))))
            return CUI_BRIDGE_INVALID_STATE;
        if (bridge_dock_panels_frozen(p))
            return CUI_BRIDGE_INVALID_STATE;
        if (!bridge_editable_lineage(app, parent.slot,
                                     settings_description || p->settings_description_content))
            return CUI_BRIDGE_INVALID_STATE;
        if (p->kind != CUI_BRIDGE_ROW && p->kind != CUI_BRIDGE_COLUMN &&
            p->kind != CUI_BRIDGE_ROOT_VIEW && p->kind != CUI_BRIDGE_QUESTIONNAIRE &&
            p->kind != CUI_BRIDGE_COLLAPSIBLE && p->kind != CUI_BRIDGE_ITEM &&
            p->kind != CUI_BRIDGE_RADIO_GROUP && p->kind != CUI_BRIDGE_TABS &&
            p->kind != CUI_BRIDGE_ACCORDION && p->kind != CUI_BRIDGE_SELECT &&
            p->kind != CUI_BRIDGE_COMBOBOX && p->kind != CUI_BRIDGE_DROPDOWN_BUTTON &&
            p->kind != CUI_BRIDGE_DIALOG && p->kind != CUI_BRIDGE_SHEET &&
            p->kind != CUI_BRIDGE_POPOVER && p->kind != CUI_BRIDGE_HOVER_CARD &&
            p->kind != CUI_BRIDGE_GROUP_BOX && p->kind != CUI_BRIDGE_LIST &&
            p->kind != CUI_BRIDGE_MENU && p->kind != CUI_BRIDGE_STEPPER &&
            p->kind != CUI_BRIDGE_DESCRIPTION_LIST && p->kind != CUI_BRIDGE_SCROLLABLE &&
            p->kind != CUI_BRIDGE_STATUS_BAR && p->kind != CUI_BRIDGE_TOOLBAR &&
            p->kind != CUI_BRIDGE_TITLE_BAR && p->kind != CUI_BRIDGE_TREE &&
            p->kind != CUI_BRIDGE_FORM && p->kind != CUI_BRIDGE_INPUT_GROUP &&
            p->kind != CUI_BRIDGE_FOCUS_TRAP && p->kind != CUI_BRIDGE_MESSAGE_SCROLLER &&
            p->kind != CUI_BRIDGE_CAROUSEL && p->kind != CUI_BRIDGE_RESIZABLE &&
            p->kind != CUI_BRIDGE_TABLE && p->kind != CUI_BRIDGE_COMMAND &&
            p->kind != CUI_BRIDGE_VIRTUAL_LIST && p->kind != CUI_BRIDGE_SIDEBAR &&
            p->kind != CUI_BRIDGE_DOCK && p->kind != CUI_BRIDGE_SETTINGS &&
            p->kind != CUI_BRIDGE_BADGE_CONFIGURED && p->kind != CUI_BRIDGE_BUTTON_GROUP &&
            !settings_description && !(p->kind == CUI_BRIDGE_ATTACHMENT && attachment_role) &&
            !(p->kind == CUI_BRIDGE_MESSAGE && message_role) &&
            !(p->kind == CUI_BRIDGE_NOTIFICATION && notification_child) &&
            !(p->kind == CUI_BRIDGE_DATA_TABLE && data_table_content) &&
            !(p->kind == CUI_BRIDGE_ALERT_DIALOG && dialog_role))
            return CUI_BRIDGE_INVALID_STATE;
        if (p->kind == CUI_BRIDGE_BUTTON_GROUP) {
            if (kind != CUI_BRIDGE_BUTTON)
                return CUI_BRIDGE_INVALID_STATE;
            uint32_t count = 0;
            for (uint32_t child = p->first_child; child; child = app->nodes[child].next_sibling)
                ++count;
            if (count == CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN)
                return CUI_BRIDGE_CAPACITY;
        }
        if (p->kind == CUI_BRIDGE_ITEM && p->parent &&
            app->nodes[p->parent].kind == CUI_BRIDGE_ITEM &&
            app->nodes[app->nodes[p->parent].parent].kind == CUI_BRIDGE_SETTINGS &&
            kind != CUI_BRIDGE_SWITCH && kind != CUI_BRIDGE_CHECKBOX && kind != CUI_BRIDGE_INPUT &&
            kind != CUI_BRIDGE_NUMBER_INPUT && kind != CUI_BRIDGE_SELECT)
            return CUI_BRIDGE_INVALID_STATE;
        if (!settings_description && p->kind == CUI_BRIDGE_SELECT &&
            bridge_inside_settings(app, p)) {
            if (kind != CUI_BRIDGE_ITEM)
                return CUI_BRIDGE_INVALID_STATE;
            size_t count = 0;
            for (uint32_t child = p->first_child; child; child = app->nodes[child].next_sibling)
                if (++count == BRIDGE_SETTINGS_CHOICE_LIMIT)
                    return CUI_BRIDGE_CAPACITY;
        }
        if (p->kind == CUI_BRIDGE_ITEM && p->parent &&
            app->nodes[p->parent].kind == CUI_BRIDGE_SELECT && bridge_inside_settings(app, p))
            return CUI_BRIDGE_INVALID_STATE;
        if (p->kind == CUI_BRIDGE_ITEM && p->parent &&
            ((app->nodes[p->parent].kind == CUI_BRIDGE_TREE && !passive_item_content) ||
             app->nodes[p->parent].kind == CUI_BRIDGE_INPUT_GROUP))
            return CUI_BRIDGE_INVALID_STATE;
        bool sidebar_item_parent = bridge_sidebar_item_owner(app, p) != NULL;
        if (sidebar_item_parent) {
            if (kind == CUI_BRIDGE_ICON) {
                for (uint32_t child = p->first_child; child; child = app->nodes[child].next_sibling)
                    if (app->nodes[child].kind == CUI_BRIDGE_ICON)
                        return CUI_BRIDGE_INVALID_STATE;
            } else if (kind == CUI_BRIDGE_ITEM) {
                size_t level = 1;
                for (const cui_bridge_node_record *ancestor = p; ancestor->kind == CUI_BRIDGE_ITEM;
                     ancestor = &app->nodes[ancestor->parent])
                    if (++level > BRIDGE_SIDEBAR_DEPTH_LIMIT)
                        return CUI_BRIDGE_CAPACITY;
            } else
                return CUI_BRIDGE_INVALID_STATE;
        }
        if (p->kind == CUI_BRIDGE_ITEM && p->parent &&
            app->nodes[p->parent].kind == CUI_BRIDGE_QUESTIONNAIRE && kind != CUI_BRIDGE_ITEM)
            return CUI_BRIDGE_INVALID_STATE;
        if (p->kind == CUI_BRIDGE_ITEM && p->parent &&
            app->nodes[p->parent].kind == CUI_BRIDGE_ITEM &&
            app->nodes[app->nodes[p->parent].parent].kind == CUI_BRIDGE_QUESTIONNAIRE)
            return CUI_BRIDGE_INVALID_STATE;
        if ((p->kind == CUI_BRIDGE_RADIO_GROUP || p->kind == CUI_BRIDGE_TABS ||
             p->kind == CUI_BRIDGE_ACCORDION || p->kind == CUI_BRIDGE_SELECT ||
             p->kind == CUI_BRIDGE_COMBOBOX || p->kind == CUI_BRIDGE_DROPDOWN_BUTTON ||
             p->kind == CUI_BRIDGE_LIST || p->kind == CUI_BRIDGE_MENU ||
             p->kind == CUI_BRIDGE_STEPPER || p->kind == CUI_BRIDGE_DESCRIPTION_LIST ||
             p->kind == CUI_BRIDGE_STATUS_BAR || p->kind == CUI_BRIDGE_TOOLBAR ||
             p->kind == CUI_BRIDGE_TITLE_BAR || p->kind == CUI_BRIDGE_TREE ||
             p->kind == CUI_BRIDGE_FORM || p->kind == CUI_BRIDGE_INPUT_GROUP ||
             (p->kind == CUI_BRIDGE_MESSAGE_SCROLLER && kind != CUI_BRIDGE_MESSAGE) ||
             (p->kind == CUI_BRIDGE_CAROUSEL && !carousel_role) ||
             p->kind == CUI_BRIDGE_RESIZABLE || p->kind == CUI_BRIDGE_TABLE ||
             p->kind == CUI_BRIDGE_COMMAND || p->command_group ||
             p->kind == CUI_BRIDGE_VIRTUAL_LIST ||
             (p->kind == CUI_BRIDGE_SIDEBAR && !sidebar_role) ||
             (sidebar_item_parent && kind == CUI_BRIDGE_ITEM) ||
             p->kind == CUI_BRIDGE_QUESTIONNAIRE || p->kind == CUI_BRIDGE_DOCK ||
             p->kind == CUI_BRIDGE_SETTINGS ||
             (p->kind == CUI_BRIDGE_ITEM && p->parent &&
              app->nodes[p->parent].kind == CUI_BRIDGE_SETTINGS) ||
             bridge_static_table_row(app, p) || bridge_table_section(p) ||
             (p->kind == CUI_BRIDGE_ITEM && p->parent &&
              app->nodes[p->parent].kind == CUI_BRIDGE_QUESTIONNAIRE)) !=
                (kind == CUI_BRIDGE_ITEM &&
                 !(p->kind == CUI_BRIDGE_ITEM && p->parent &&
                   app->nodes[p->parent].kind == CUI_BRIDGE_ITEM &&
                   app->nodes[app->nodes[p->parent].parent].kind == CUI_BRIDGE_SETTINGS)) &&
            !owned_attachment)
            return CUI_BRIDGE_INVALID_STATE;
        if (kind == CUI_BRIDGE_FORM)
            for (uint32_t ancestor = parent.slot; ancestor; ancestor = app->nodes[ancestor].parent)
                if (app->nodes[ancestor].kind == CUI_BRIDGE_FORM)
                    return CUI_BRIDGE_INVALID_STATE;
        if (kind == CUI_BRIDGE_CAROUSEL)
            for (uint32_t ancestor = parent.slot; ancestor; ancestor = app->nodes[ancestor].parent)
                if (app->nodes[ancestor].kind == CUI_BRIDGE_CAROUSEL)
                    return CUI_BRIDGE_INVALID_STATE;
        if (kind == CUI_BRIDGE_ITEM || p->kind == CUI_BRIDGE_MESSAGE_SCROLLER) {
            if (bridge_static_table_row(app, p) &&
                bridge_table_row_columns(app, p, 0) >= CUI_BRIDGE_TABLE_MAX_COLUMNS_V1)
                return CUI_BRIDGE_CAPACITY;
            const cui_bridge_node_record *command = p->command_group ? &app->nodes[p->parent] : p;
            if (command->command_groups &&
                bridge_command_model_size(app, command) >= BRIDGE_GROUP_MAX_ITEMS)
                return CUI_BRIDGE_CAPACITY;
            uint32_t count = 0;
            for (uint32_t sibling = p->first_child; sibling;
                 sibling = app->nodes[sibling].next_sibling)
                count += !app->nodes[sibling].carousel_slot_role &&
                         !app->nodes[sibling].sidebar_slot_role &&
                         app->nodes[sibling].table_part != BRIDGE_TABLE_CAPTION &&
                         (!sidebar_item_parent || app->nodes[sibling].kind == CUI_BRIDGE_ITEM);
            if (table_part != BRIDGE_TABLE_CAPTION &&
                count >= ((p->kind == CUI_BRIDGE_QUESTIONNAIRE ||
                           (p->kind == CUI_BRIDGE_ITEM && p->parent &&
                            app->nodes[p->parent].kind == CUI_BRIDGE_QUESTIONNAIRE))
                              ? 16u
                              : 64u))
                return CUI_BRIDGE_CAPACITY;
        }
        uint32_t depth = 1;
        for (uint32_t ancestor = parent.slot; ancestor; ancestor = app->nodes[ancestor].parent) {
            if (++depth > CUI_BRIDGE_MAX_DEPTH)
                return CUI_BRIDGE_CAPACITY;
            if ((app->nodes[ancestor].radio_item_content ||
                 app->nodes[ancestor].carousel_slot_role) &&
                !bridge_passive_content_kind(kind))
                return CUI_BRIDGE_INVALID_STATE;
            if (app->nodes[ancestor].attachment_role && kind == CUI_BRIDGE_NOTIFICATION)
                return CUI_BRIDGE_INVALID_STATE; /* Notifications use the app-wide stack. */
            notification_descendant |= app->nodes[ancestor].notification_slot_role != 0;
            sidebar_descendant |= app->nodes[ancestor].sidebar_slot_role != 0;
            sheet_slot_descendant |= app->nodes[ancestor].sheet_slot != 0;
        }
        if (sidebar_descendant && kind != CUI_BRIDGE_ROW && kind != CUI_BRIDGE_COLUMN &&
            kind != CUI_BRIDGE_LABEL && kind != CUI_BRIDGE_ICON && kind != CUI_BRIDGE_AVATAR &&
            kind != CUI_BRIDGE_BUTTON && kind != CUI_BRIDGE_MENU &&
            !(kind == CUI_BRIDGE_ITEM && p->kind == CUI_BRIDGE_MENU))
            return CUI_BRIDGE_INVALID_STATE;
        if (sidebar_descendant && p->kind == CUI_BRIDGE_ITEM)
            return CUI_BRIDGE_INVALID_STATE; /* Pinned Menu Items are command leaves. */
        sidebar_descendant |= sidebar_item_parent || p->kind == CUI_BRIDGE_SIDEBAR;
        if (notification_descendant &&
            (!cui_bridge_notification_slot_supports_kind_v1(kind) ||
             (kind == CUI_BRIDGE_ITEM && !bridge_bounded_choice_kind(p->kind)) ||
             p->kind == CUI_BRIDGE_ITEM))
            return CUI_BRIDGE_INVALID_STATE;
    }
    if (before) {
        insert_link = bridge_child_link(p, before, &insert_index);
        if (!*insert_link)
            return CUI_BRIDGE_INVALID_STATE;
    }
    size_t length = 0;
    if (!bridge_utf8(key_utf8, &length) || !length)
        return CUI_BRIDGE_INVALID_UTF8;
    for (uint32_t i = 1; i <= app->max_nodes; i++)
        if (app->nodes[i].live && strcmp(app->nodes[i].key, key_utf8) == 0)
            return CUI_BRIDGE_INVALID_ARGUMENT;
    uint32_t slot = 0;
    for (uint32_t i = 1; i <= app->max_nodes; i++)
        if (!app->nodes[i].live && app->nodes[i].generation != UINT32_MAX) {
            slot = i;
            break;
        }
    if (!slot || app->next_id == UINT64_MAX ||
        (kind == CUI_BRIDGE_EDITOR && app->next_id > UINT32_MAX))
        return CUI_BRIDGE_CAPACITY;
    char *key = NULL, *text = NULL, *detail = NULL;
    status = bridge_copy(key_utf8, &key);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_copy("", &text);
    if (status != CUI_BRIDGE_OK) {
        free(key);
        return status;
    }
    status = bridge_copy("", &detail);
    if (status != CUI_BRIDGE_OK) {
        free(key);
        free(text);
        return status;
    }
    char *edit_buffer = NULL;
    char *otp_buffer = NULL;
    cui_attachment_state *attachment_state = NULL;
    cui_edit *edit = NULL;
    cui_textarea_line *lines = NULL;
    if (kind == CUI_BRIDGE_INPUT || kind == CUI_BRIDGE_TEXTAREA || kind == CUI_BRIDGE_EDITOR ||
        kind == CUI_BRIDGE_COMMAND || kind == CUI_BRIDGE_COMBOBOX ||
        kind == CUI_BRIDGE_INPUT_GROUP || kind == CUI_BRIDGE_NUMBER_INPUT) {
        size_t capacity = kind == CUI_BRIDGE_NUMBER_INPUT ? 128 : BRIDGE_EDIT_TEXT_CAPACITY;
        edit_buffer = calloc(capacity, 1);
        if (kind == CUI_BRIDGE_TEXTAREA || kind == CUI_BRIDGE_EDITOR)
            lines = calloc(512, sizeof(*lines));
        if (edit_buffer && ((kind != CUI_BRIDGE_TEXTAREA && kind != CUI_BRIDGE_EDITOR) || lines))
            edit = cui_edit_create((cui_edit_config){.buffer = edit_buffer,
                                                     .capacity = capacity,
                                                     .multiline = kind == CUI_BRIDGE_TEXTAREA ||
                                                                  kind == CUI_BRIDGE_EDITOR,
                                                     .history_bytes = 8192,
                                                     .max_history_steps = 32});
        if (!edit) {
            free(key);
            free(text);
            free(detail);
            free(edit_buffer);
            free(lines);
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    }
    if (kind == CUI_BRIDGE_OTP_INPUT) {
        otp_buffer = calloc(4097, 1);
        if (!otp_buffer) {
            free(key);
            free(text);
            free(detail);
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    } else if (kind == CUI_BRIDGE_ATTACHMENT) {
        attachment_state = calloc(1, sizeof *attachment_state);
        if (!attachment_state) {
            free(key);
            free(text);
            free(detail);
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    }
    bridge_node_initialize(app, slot, parent.slot, kind, (bridge_node_strings){key, text, detail});
    cui_bridge_node_record *node = &app->nodes[slot];
    uint32_t generation = node->generation;
    node->attachment_role = attachment_role;
    node->attachment_state = attachment_state;
    node->carousel_slot_role = carousel_role;
    node->dialog_slot_role = (uint8_t)dialog_role;
    if (slot_tag == BRIDGE_SHEET_FOOTER || slot_tag == BRIDGE_SHEET_HEADER)
        node->sheet_slot = (uint8_t)slot_tag;
    node->notification_slot_role = (uint8_t)notification_role;
    node->message_slot_role = message_role;
    node->in_command_slot |= command_role != 0;
    node->in_passive_item_content |= passive_item_content;
    node->in_dock_toolbar |= dock_toolbar;
    if (description_mode)
        node->settings_description_content = description_mode;
    node->sidebar_slot_role = (uint8_t)sidebar_role;
    node->table_part = (uint8_t)table_part;
    if (table_content)
        node->table_content = table_content;
    node->edit_buffer = edit_buffer;
    node->edit = edit;
    node->textarea_lines = lines;
    node->otp_buffer = otp_buffer;
    if (kind == CUI_BRIDGE_COLOR_PICKER) {
        node->color = (cui_color){0, 0, 0, 255};
        node->value = 255;
    }
    if (kind == CUI_BRIDGE_CALENDAR || kind == CUI_BRIDGE_DATE_PICKER) {
        node->date_selection.start = (cui_date){2000, 1, 1};
        node->value = 20000101;
        cui_calendar_init(&node->calendar_state, node->date_selection.start);
        if (kind == CUI_BRIDGE_DATE_PICKER)
            cui_date_picker_init(&node->date_picker_state, node->id | (UINT64_C(1) << 62),
                                 node->date_selection.start);
    }
    if (kind == CUI_BRIDGE_DATE_TIME_PICKER) {
        node->date_time = calloc(1, sizeof *node->date_time);
        if (!node->date_time) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        cui_date_time_picker_init(&node->date_time->state, node->id | (UINT64_C(1) << 62),
                                  (cui_date){2000, 1, 1});
        cui_invalidate(app->ui);
    }
    if (kind == CUI_BRIDGE_TEXTAREA &&
        !cui_textarea_state_init(&node->textarea_state, lines, 512)) {
        cui_edit_destroy(edit);
        free(edit_buffer);
        free(lines);
        free(key);
        free(text);
        free(detail);
        *node = (cui_bridge_node_record){.generation = generation - 1};
        return CUI_BRIDGE_CORE_ERROR;
    }
    if (kind == CUI_BRIDGE_EDITOR &&
        !cui_editor_state_init(&node->editor_state, edit, lines, 512)) {
        cui_edit_destroy(edit);
        free(edit_buffer);
        free(lines);
        free(key);
        free(text);
        free(detail);
        *node = (cui_bridge_node_record){.generation = generation - 1};
        return CUI_BRIDGE_CORE_ERROR;
    }
    if (kind == CUI_BRIDGE_OTP_INPUT &&
        cui_otp_init(&node->otp_state, otp_buffer, 4097, 6) != CUI_EDIT_OK) {
        free(otp_buffer);
        free(key);
        free(text);
        free(detail);
        *node = (cui_bridge_node_record){.generation = generation - 1};
        return CUI_BRIDGE_CORE_ERROR;
    }
    if (kind == CUI_BRIDGE_SPEECH) {
        node->speech = bridge_speech_create(node);
        if (!node->speech) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    }
    if (kind == CUI_BRIDGE_QUESTIONNAIRE) {
        node->questionnaire = calloc(1, sizeof *node->questionnaire);
        if (!node->questionnaire) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        node->questionnaire->node = node;
    }
    if (kind == CUI_BRIDGE_DOCK) {
        node->dock = calloc(1, sizeof *node->dock);
        if (!node->dock) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        node->dock->node = node;
        node->dock->model = cui_dock_create(
            (cui_dock_config){.node_capacity = 64, .panel_capacity = 64, .max_depth = 16});
        node->dock->view = cui_dock_view_create(64, 64);
        if (!node->dock->model || !node->dock->view) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    }
    if (kind == CUI_BRIDGE_SETTINGS) {
        node->settings = calloc(1, sizeof *node->settings);
        if (!node->settings ||
            !cui_settings_state_init(&node->settings->state, node->settings->page_state,
                                     BRIDGE_SETTINGS_PAGE_LIMIT, NULL)) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        node->settings->node = node;
    }
    if (kind == CUI_BRIDGE_NUMBER_INPUT)
        node->number_state.edit = edit;
    if (kind == CUI_BRIDGE_COMMAND) {
        node->command_rows = calloc(64, sizeof *node->command_rows);
        node->command_entries = calloc(64, sizeof *node->command_entries);
        node->command_keywords = calloc(64, sizeof *node->command_keywords);
        node->command_slots = calloc(64, sizeof *node->command_slots);
        if (!node->command_rows || !node->command_entries || !node->command_keywords ||
            !node->command_slots ||
            !cui_command_init(&node->command_state, node->command_rows, 64, edit)) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    }
    if (kind == CUI_BRIDGE_SELECT || kind == CUI_BRIDGE_COMBOBOX || kind == CUI_BRIDGE_MENU)
        cui_choice_popup_init(&node->choice_popup, node->id | (UINT64_C(1) << 62));
    if (kind == CUI_BRIDGE_DROPDOWN_BUTTON)
        cui_menu_tree_init(&node->menu_state, node->id | (UINT64_C(1) << 62));
    if (kind >= CUI_BRIDGE_DIALOG && kind <= CUI_BRIDGE_POPOVER)
        cui_surface_init(&node->surface_state, node->id | (UINT64_C(1) << 62),
                         kind == CUI_BRIDGE_DIALOG         ? CUI_SURFACE_DIALOG
                         : kind == CUI_BRIDGE_ALERT_DIALOG ? CUI_SURFACE_ALERT
                         : kind == CUI_BRIDGE_SHEET        ? CUI_SURFACE_SHEET
                                                           : CUI_SURFACE_POPOVER);
    if (kind == CUI_BRIDGE_BUTTON_GROUP && !app->button_group_workspace) {
        app->button_group_workspace = calloc(1, sizeof(*app->button_group_workspace));
        if (!app->button_group_workspace) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    }
    if (dock_toolbar) {
        node->dock_toolbar_layout = calloc(1, sizeof *node->dock_toolbar_layout);
        if (!node->dock_toolbar_layout) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    }
    if (bridge_dock_panels_live(p)) {
        if (p->dock->initialized) {
            status = bridge_dock_append_panel(p, node);
            if (status != CUI_BRIDGE_OK) {
                bridge_free_node_resources(node);
                *node = (cui_bridge_node_record){.generation = generation - 1};
                return status;
            }
        }
        cui_invalidate(app->ui);
    }
    if (p && p->message_anchor_edits) {
        size_t index = insert_link ? insert_index : cui_message_scroller_count(p->message_scroller);
        if (!cui_message_scroller_splice(p->message_scroller, index, index, 1)) {
            bridge_free_node_resources(node);
            *node = (cui_bridge_node_record){.generation = generation - 1};
            return CUI_BRIDGE_CORE_ERROR;
        }
    }
    if (insert_link) {
        node->next_sibling = before;
        *insert_link = slot;
    } else if (root)
        app->root = slot;
    else if (settings_description)
        p->settings_description = slot;
    else if (command_role)
        p->command_content_slots[command_role - 1] = slot;
    else if (passive_item_content)
        p->item_content = slot;
    else if (dock_toolbar)
        p->dock_toolbar = slot;
    else if (p->last_child)
        app->nodes[p->last_child].next_sibling = slot;
    else
        p->first_child = slot;
    if (p && !insert_link && !owned_attachment)
        p->last_child = slot;
    bridge_command_invalidate_model(app, node);
    if (p && p->in_dock_toolbar)
        bridge_dock_toolbar_relayout(p);
    if (notification_descendant || node->table_content || sidebar_role || sidebar_descendant ||
        table_part || node->sheet_slot || sheet_slot_descendant ||
        bridge_static_table_row(app, node) || bridge_is_static_table_cell(app, node) ||
        node->settings_description_content || node->in_command_slot ||
        node->in_passive_item_content || node->in_dock_toolbar || bridge_in_message(node))
        cui_invalidate(app->ui);
    *out_node = (cui_bridge_node){slot, generation};
    return CUI_BRIDGE_OK;
}
static cui_bridge_status bridge_node_create(cui_bridge_app *app, cui_bridge_node parent,
                                            cui_bridge_kind kind, const char *key_utf8,
                                            uint32_t slot_tag, cui_bridge_node *out_node) {
    return bridge_node_create_at(app, parent, kind, key_utf8, slot_tag, 0, out_node);
}
cui_bridge_status cui_bridge_node_create(cui_bridge_app *app, cui_bridge_node parent,
                                         cui_bridge_kind kind, const char *key_utf8,
                                         cui_bridge_node *out_node) {
    return bridge_node_create(app, parent, kind, key_utf8, 0, out_node);
}

cui_bridge_status cui_bridge_dock_panel_toolbar_create_v1(cui_bridge_app *app,
                                                          cui_bridge_node panel,
                                                          const char *key_utf8,
                                                          cui_bridge_node *out_toolbar) {
    cui_bridge_node_record *item;
    cui_bridge_status status = bridge_valid_node(app, panel, &item);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (item->kind != CUI_BRIDGE_ITEM || app->nodes[item->parent].kind != CUI_BRIDGE_DOCK ||
        item->dock_toolbar)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_node_create(app, panel, CUI_BRIDGE_ROW, key_utf8, BRIDGE_DOCK_TOOLBAR,
                              out_toolbar);
}

static bool bridge_direct_settings_field(const cui_bridge_app *app,
                                         const cui_bridge_node_record *field) {
    const cui_bridge_node_record *group = &app->nodes[field->parent];
    const cui_bridge_node_record *page = &app->nodes[group->parent];
    return group->kind == CUI_BRIDGE_ITEM && page->kind == CUI_BRIDGE_ITEM &&
           app->nodes[page->parent].kind == CUI_BRIDGE_SETTINGS;
}

static cui_bridge_status bridge_settings_description_create(cui_bridge_app *app,
                                                            cui_bridge_node handle,
                                                            cui_bridge_kind kind,
                                                            const char *key_utf8, bool live,
                                                            cui_bridge_node *out_description) {
    cui_bridge_node_record *field;
    cui_bridge_status status = bridge_valid_node(app, handle, &field);
    if (status != CUI_BRIDGE_OK)
        return status;
    uint8_t mode = live ? BRIDGE_SETTINGS_DESCRIPTION_LIVE : BRIDGE_SETTINGS_DESCRIPTION_PASSIVE;
    if (!bridge_settings_description_kind(kind, mode) && (live || kind != CUI_BRIDGE_TEXT_VIEW))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!bridge_direct_settings_field(app, field) || field->settings_description)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_node_create(app, handle, kind, key_utf8,
                              live ? BRIDGE_SETTINGS_LIVE_DESCRIPTION : BRIDGE_SETTINGS_DESCRIPTION,
                              out_description);
}

cui_bridge_status cui_bridge_settings_description_create_v1(cui_bridge_app *app,
                                                            cui_bridge_node field,
                                                            cui_bridge_kind kind,
                                                            const char *key_utf8,
                                                            cui_bridge_node *out_description) {
    return bridge_settings_description_create(app, field, kind, key_utf8, false, out_description);
}

cui_bridge_status cui_bridge_settings_live_description_create_v1(cui_bridge_app *app,
                                                                 cui_bridge_node field,
                                                                 cui_bridge_kind kind,
                                                                 const char *key_utf8,
                                                                 cui_bridge_node *out_description) {
    return bridge_settings_description_create(app, field, kind, key_utf8, true, out_description);
}

cui_bridge_status cui_bridge_command_group_create_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                     const char *key_utf8,
                                                     cui_bridge_node *out_group) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_COMMAND)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out_group || !key_utf8 || !key_utf8[0])
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_command_groups *groups = node->command_groups;
    if (!groups) {
        groups = calloc(1, sizeof *groups);
        if (!groups)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    status = cui_bridge_node_create(app, handle, CUI_BRIDGE_ITEM, key_utf8, out_group);
    if (status != CUI_BRIDGE_OK) {
        if (!node->command_groups)
            free(groups);
        return status;
    }
    node->command_groups = groups;
    bridge_node(app, *out_group)->command_group = true;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_command_slot_create_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t role, const char *key_utf8,
                                                    cui_bridge_node *out_slot) {
    if (role < CUI_BRIDGE_COMMAND_HEADER_V1 || role > CUI_BRIDGE_COMMAND_EMPTY_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_COMMAND || node->command_content_slots[role - 1])
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_node_create(app, handle, CUI_BRIDGE_COLUMN, key_utf8,
                              BRIDGE_COMMAND_SLOT_BASE + role, out_slot);
}

cui_bridge_status cui_bridge_command_item_content_create_v1(cui_bridge_app *app,
                                                            cui_bridge_node handle,
                                                            float content_height,
                                                            const char *key_utf8,
                                                            cui_bridge_node *out_content) {
    cui_bridge_node_record *item;
    cui_bridge_status status = bridge_valid_node(app, handle, &item);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!bridge_command_owner(app, item) || item->command_group || item->item_content)
        return CUI_BRIDGE_INVALID_STATE;
    if (!isfinite(content_height) || content_height < 0 || content_height > 4096)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    status = bridge_node_create(app, handle, CUI_BRIDGE_ROW, key_utf8, BRIDGE_PASSIVE_ITEM_CONTENT,
                                out_content);
    if (status == CUI_BRIDGE_OK)
        bridge_node(app, *out_content)->visual_height = content_height;
    return status;
}

cui_bridge_status cui_bridge_command_set_loading_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t loading) {
    if (loading > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_COMMAND)
        return CUI_BRIDGE_INVALID_STATE;
    if (node->command_state.loading != (loading != 0)) {
        node->command_state.loading = loading != 0;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_command_set_cancel_requests_v1(cui_bridge_app *app,
                                                            cui_bridge_node handle,
                                                            uint32_t enabled) {
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_COMMAND)
        return CUI_BRIDGE_INVALID_STATE;
    node->command_cancel_requests = enabled != 0;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_sidebar_slot_create_v1(cui_bridge_app *app, cui_bridge_node sidebar,
                                                    uint32_t role, const char *key_utf8,
                                                    cui_bridge_node *out_slot) {
    if (role < CUI_BRIDGE_SIDEBAR_HEADER_V1 || role > CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node_record *owner;
    cui_bridge_status status = bridge_valid_node(app, sidebar, &owner);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (owner->kind != CUI_BRIDGE_SIDEBAR)
        return CUI_BRIDGE_INVALID_STATE;
    for (uint32_t slot = owner->first_child; slot; slot = app->nodes[slot].next_sibling)
        if (app->nodes[slot].sidebar_slot_role == role)
            return CUI_BRIDGE_INVALID_STATE;
    return bridge_node_create(app, sidebar, CUI_BRIDGE_COLUMN, key_utf8,
                              BRIDGE_SIDEBAR_SLOT_BASE + role, out_slot);
}

static uint32_t bridge_notification_slot(const cui_bridge_node_record *owner, uint32_t role) {
    const cui_bridge_app *app = owner->owner;
    for (uint32_t slot = owner->first_child; slot; slot = app->nodes[slot].next_sibling) {
        uint32_t child_role = app->nodes[slot].notification_slot_role;
        if (child_role == role || (!child_role && role == CUI_BRIDGE_NOTIFICATION_ACTIONS_V1))
            return slot;
    }
    return 0;
}
static void bridge_notification_use_slots(cui_notification *note, cui_bridge_node_record *owner) {
    note->content_user =
        bridge_notification_slot(owner, CUI_BRIDGE_NOTIFICATION_BODY_V1) ? owner : NULL;
    note->action_user =
        bridge_notification_slot(owner, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1) ? owner : NULL;
}
static void bridge_notification_slots_changed(cui_bridge_node_record *owner) {
    cui_bridge_app *app = owner->owner;
    cui_notification_entry *entry = bridge_notification_entry(app, owner->id);
    if (entry)
        bridge_notification_use_slots(&entry->notification, owner);
    cui_invalidate(app->ui);
}

cui_bridge_status cui_bridge_notification_action_create_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle,
                                                           const char *key_utf8,
                                                           cui_bridge_node *out_button) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_NOTIFICATION ||
        bridge_notification_slot(node, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1))
        return CUI_BRIDGE_INVALID_STATE;
    status = bridge_node_create(app, handle, CUI_BRIDGE_BUTTON, key_utf8,
                                BRIDGE_NOTIFICATION_ACTION, out_button);
    if (status == CUI_BRIDGE_OK)
        bridge_notification_slots_changed(node);
    return status;
}
cui_bridge_status cui_bridge_notification_slot_create_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle, uint32_t role,
                                                         const char *key_utf8,
                                                         cui_bridge_node *out_slot) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (role != CUI_BRIDGE_NOTIFICATION_BODY_V1 && role != CUI_BRIDGE_NOTIFICATION_ACTIONS_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->kind != CUI_BRIDGE_NOTIFICATION || bridge_notification_slot(node, role))
        return CUI_BRIDGE_INVALID_STATE;
    uint32_t tag = role == CUI_BRIDGE_NOTIFICATION_BODY_V1 ? BRIDGE_NOTIFICATION_BODY
                                                           : BRIDGE_NOTIFICATION_ACTIONS;
    status = bridge_node_create(app, handle, CUI_BRIDGE_COLUMN, key_utf8, tag, out_slot);
    if (status == CUI_BRIDGE_OK)
        bridge_notification_slots_changed(node);
    return status;
}
static void bridge_remove_subtree(cui_bridge_app *app, uint32_t slot) {
    cui_bridge_node_record *node = &app->nodes[slot];
    if (node->date_time || node->color_popup)
        cui_invalidate(app->ui);
    if (node->sheet_slot)
        cui_invalidate(app->ui);
    if (node->hover_card) {
        if ((node->hover_card->config.flags & CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1) &&
            cui_focus_within(app->ui, node->id)) {
            cui_bridge_node_record *trigger = bridge_node(app, node->anchor);
            (void)cui_focus_restore(app->ui, trigger && !trigger->disabled ? trigger->id : 0);
        }
        cui_invalidate(app->ui);
    }
    if (node->popover || node->dialog ||
        (node->kind == CUI_BRIDGE_SHEET &&
         (node->sheet || node->sheet_style || node->sheet_insets || node->part_shadows))) {
        const cui_overlay *overlay = &node->surface_state.overlay;
        if (overlay->open && cui_focus_within(app->ui, overlay->id)) {
            (void)cui_focus_restore(app->ui, overlay->trigger);
            if (node->dialog)
                app->dialog_focus_restore = overlay->trigger;
        }
        cui_invalidate(app->ui);
    }
    if (node->parent && app->nodes[node->parent].dialog)
        cui_invalidate(app->ui);
    if (node->kind == CUI_BRIDGE_NOTIFICATION && app->notifications)
        for (size_t i = 0; i < app->notifications->count; i++)
            if (app->notifications->entries[i].notification.id.key == node->id) {
                for (size_t j = i + 1; j < app->notifications->count; j++)
                    app->notifications->entries[j - 1] = app->notifications->entries[j];
                app->notifications->count--;
                break;
            }
    for (uint32_t i = 1; i <= app->max_nodes; i++) {
        cui_bridge_node_record *other = &app->nodes[i];
        if (other->live && other->anchor.slot == slot &&
            other->anchor.generation == node->generation) {
            other->anchor = (cui_bridge_node){0};
            other->hover_state = (cui_hover_state){0};
            if (other->hover_card) {
                other->hover_card->contact = (cui_hover_card_contact){0};
                other->checked = false;
                cui_invalidate(app->ui);
            }
            if (other->kind == CUI_BRIDGE_POPOVER && other->surface_state.overlay.open)
                cui_surface_request_close(app->ui, &other->surface_state, CUI_SURFACE_CLOSED);
        }
    }
    for (uint32_t child = node->first_child; child;) {
        uint32_t next = app->nodes[child].next_sibling;
        bridge_remove_subtree(app, child);
        child = next;
    }
    if (node->settings_description) {
        bridge_remove_subtree(app, node->settings_description);
        node->settings_description = 0;
    }
    if (node->item_content) {
        bridge_remove_subtree(app, node->item_content);
        node->item_content = 0;
    }
    if (node->dock_toolbar) {
        bridge_remove_subtree(app, node->dock_toolbar);
        node->dock_toolbar = 0;
    }
    for (size_t i = 0; i < CUI_BRIDGE_COMMAND_EMPTY_V1; i++)
        if (node->command_content_slots[i]) {
            bridge_remove_subtree(app, node->command_content_slots[i]);
            node->command_content_slots[i] = 0;
        }
    bridge_free_node_resources(node);
    node->live = false;
    node->first_child = node->last_child = node->next_sibling = node->parent = 0;
}
cui_bridge_status cui_bridge_node_remove(cui_bridge_app *app, cui_bridge_node handle) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    cui_bridge_node_record *dock = node->parent ? &app->nodes[node->parent] : NULL;
    if (bridge_dock_panels_frozen(dock) ||
        !bridge_editable_lineage(app, node->parent, node->settings_description_content != 0))
        return CUI_BRIDGE_INVALID_STATE;
    bool notification_descendant = false, sidebar_descendant = false, sheet_slot_descendant = false;
    for (uint32_t ancestor = node->parent; ancestor; ancestor = app->nodes[ancestor].parent) {
        notification_descendant |= app->nodes[ancestor].notification_slot_role != 0;
        sidebar_descendant |= app->nodes[ancestor].sidebar_slot_role != 0;
        sheet_slot_descendant |= app->nodes[ancestor].sheet_slot != 0;
    }
    if (bridge_dock_panels_live(dock)) {
        if (dock->dock->initialized && !bridge_dock_erase_panel(dock, node))
            return CUI_BRIDGE_INVALID_STATE;
        cui_invalidate(app->ui);
    }
    cui_bridge_node_record *sidebar = bridge_sidebar_item_owner(app, node);
    if (sidebar) {
        sidebar_descendant = true;
        for (uint32_t selected = (uint32_t)sidebar->value;
             selected && selected != sidebar->own_slot; selected = app->nodes[selected].parent) {
            if (selected == handle.slot) {
                sidebar->value = 0;
                break;
            }
        }
    }
    cui_bridge_node_record *command = bridge_command_owner(app, node);
    if (command && command->command_groups) {
        uint32_t selected = (uint32_t)command->value;
        if (selected == handle.slot ||
            (node->command_group && selected && app->nodes[selected].parent == handle.slot)) {
            command->value = 0;
            command->command_state.selected = SIZE_MAX;
        }
        cui_invalidate(app->ui);
    }
    if (node->parent) {
        cui_bridge_node_record *parent = &app->nodes[node->parent];
        if (parent->settings_description == handle.slot)
            parent->settings_description = 0;
        if (parent->item_content == handle.slot)
            parent->item_content = 0;
        if (parent->dock_toolbar == handle.slot)
            parent->dock_toolbar = 0;
        for (size_t i = 0; i < CUI_BRIDGE_COMMAND_EMPTY_V1; i++)
            if (parent->command_content_slots[i] == handle.slot)
                parent->command_content_slots[i] = 0;
        sidebar_descendant |= bridge_sidebar_item_owner(app, parent) != NULL;
        if (node->kind == CUI_BRIDGE_ITEM &&
            (parent->kind == CUI_BRIDGE_RADIO_GROUP || parent->kind == CUI_BRIDGE_TABS ||
             parent->kind == CUI_BRIDGE_SELECT || parent->kind == CUI_BRIDGE_COMBOBOX ||
             parent->kind == CUI_BRIDGE_DROPDOWN_BUTTON || parent->kind == CUI_BRIDGE_LIST ||
             parent->kind == CUI_BRIDGE_MENU || parent->kind == CUI_BRIDGE_STEPPER ||
             parent->kind == CUI_BRIDGE_TREE || parent->kind == CUI_BRIDGE_CAROUSEL) &&
            (uint32_t)parent->value == handle.slot)
            parent->value = 0;
        size_t index;
        uint32_t *link = bridge_child_link(parent, handle.slot, &index);
        if (parent->message_anchor_edits &&
            (!*link || !cui_message_scroller_splice(parent->message_scroller, index, index + 1, 0)))
            return CUI_BRIDGE_CORE_ERROR;
        if (*link)
            *link = node->next_sibling;
        if (parent->last_child == handle.slot) {
            parent->last_child = 0;
            for (uint32_t i = parent->first_child; i; i = app->nodes[i].next_sibling)
                parent->last_child = i;
        }
        if (parent->tree_selection) {
            (void)cui_tree_selection_set(&parent->tree_selection->set, node->id, false);
            cui_invalidate(app->ui);
        }
        if (parent->kind == CUI_BRIDGE_NOTIFICATION)
            bridge_notification_slots_changed(parent);
    } else
        app->root = 0;
    if (node->attachment_role || node->carousel_slot_role || notification_descendant ||
        node->table_content || node->sidebar_slot_role || sidebar_descendant || node->table_part ||
        sheet_slot_descendant || bridge_static_table_row(app, node) ||
        bridge_is_static_table_cell(app, node) || node->settings_description_content ||
        node->in_command_slot || node->in_passive_item_content || node->in_dock_toolbar ||
        bridge_in_message(node))
        cui_invalidate(app->ui);
    if (node->parent && app->nodes[node->parent].in_dock_toolbar)
        bridge_dock_toolbar_relayout(&app->nodes[node->parent]);
    bridge_remove_subtree(app, handle.slot);
    return CUI_BRIDGE_OK;
}
struct bridge_kbd_owned {
    uint32_t flags, modifiers;
    size_t key_bytes, name_bytes;
    char text[];
};

static cui_bridge_status bridge_update_kbd_stroke(cui_bridge_node_record *node, uint32_t modifiers,
                                                  uint32_t flags, const char *key, size_t key_bytes,
                                                  const char *accessible_name, size_t name_bytes) {
    if (!key && !key_bytes && !accessible_name && !name_bytes && !flags && !modifiers) {
        if (node->kbd) {
            free(node->kbd);
            node->kbd = NULL;
            cui_invalidate(node->owner->ui);
        }
        return CUI_BRIDGE_OK;
    }
    const uint32_t valid_flags =
        CUI_BRIDGE_KBD_PLAIN_V1 | CUI_BRIDGE_KBD_OUTLINE_V1 | CUI_BRIDGE_KBD_MAC_SYMBOLS_V1;
    cui_kbd_stroke stroke = {.modifiers = modifiers, .key = {key, key_bytes}};
    cui_str name = {accessible_name, name_bytes};
    if ((flags & ~valid_flags) || name_bytes > CUI_KBD_NAME_MAX_BYTES ||
        !cui_kbd_line_valid(name) || cui_kbd_format_stroke(stroke, false, NULL, 0) == SIZE_MAX)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_kbd_owned *owned = malloc(sizeof *owned + key_bytes + name_bytes);
    if (!owned)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    owned->flags = flags;
    owned->modifiers = modifiers;
    owned->key_bytes = key_bytes;
    owned->name_bytes = name_bytes;
    memcpy(owned->text, key, key_bytes);
    if (name_bytes)
        memcpy(owned->text + key_bytes, accessible_name, name_bytes);
    free(node->kbd);
    node->kbd = owned;
    cui_invalidate(node->owner->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_set_kbd_stroke_v1(cui_bridge_app *app, cui_bridge_node handle,
                                               uint32_t modifiers, uint32_t flags, const char *key,
                                               size_t key_bytes, const char *accessible_name,
                                               size_t name_bytes) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_KBD)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_update_kbd_stroke(node, modifiers, flags, key, key_bytes, accessible_name,
                                    name_bytes);
}

cui_bridge_status cui_bridge_command_item_set_action_v1(cui_bridge_app *app, cui_bridge_node item,
                                                        uint64_t action, uint32_t modifiers,
                                                        uint32_t flags, const char *key_utf8,
                                                        size_t key_bytes) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, item, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!bridge_command_owner(app, node) || node->command_group)
        return CUI_BRIDGE_INVALID_STATE;
    if ((flags & ~CUI_BRIDGE_KBD_MAC_SYMBOLS_V1) ||
        (!action && (key_utf8 || key_bytes || modifiers || flags)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    status = bridge_update_kbd_stroke(node, modifiers, flags, key_utf8, key_bytes, NULL, 0);
    if (status == CUI_BRIDGE_OK)
        node->command_action = action;
    return status;
}

_Static_assert(sizeof(cui_bridge_kbd_style_v1) == 144 &&
                   offsetof(cui_bridge_kbd_style_v1, stops) == 80,
               "Kbd style v1 wire layout");

static cui_text_paint bridge_kbd_gradient(const cui_bridge_kbd_style_v1 *style,
                                          cui_text_gradient_stop stops[8]) {
    for (size_t i = 0; i < style->stop_count; ++i)
        stops[i] = (cui_text_gradient_stop){style->stops[i].position,
                                            bridge_rgba_color(style->stops[i].color_rgba)};
    return (cui_text_paint){.kind = CUI_TEXT_PAINT_LINEAR,
                            .x0 = style->x0,
                            .y0 = style->y0,
                            .x1 = style->x1,
                            .y1 = style->y1,
                            .stops = stops,
                            .stop_count = style->stop_count};
}

static bool bridge_kbd_dimension(float value, float max) {
    return isfinite(value) && value >= 0 && value <= max;
}

static bool bridge_kbd_style_valid(const cui_bridge_kbd_style_v1 *style) {
    uint32_t fields = style->fields;
    const uint32_t supported = (CUI_BRIDGE_KBD_STYLE_TEXT_GRADIENT << 1) - 1;
    if (fields & ~supported)
        return false;
    if ((fields & CUI_BRIDGE_KBD_STYLE_MAX_WIDTH) &&
        (!bridge_kbd_dimension(style->max_width, 4096) || style->max_width == 0))
        return false;
    if ((fields & CUI_BRIDGE_KBD_STYLE_PADDING) && (!bridge_kbd_dimension(style->padding_x, 4096) ||
                                                    !bridge_kbd_dimension(style->padding_y, 4096)))
        return false;
    if ((fields & CUI_BRIDGE_KBD_STYLE_RADIUS) && !bridge_kbd_dimension(style->radius, 4096))
        return false;
    if ((fields & CUI_BRIDGE_KBD_STYLE_BORDER) && !bridge_kbd_dimension(style->border_width, 4096))
        return false;
    if ((fields & CUI_BRIDGE_KBD_STYLE_FONT_SIZE) &&
        (!bridge_kbd_dimension(style->font_size, 512) || style->font_size == 0))
        return false;
    if ((fields & CUI_BRIDGE_KBD_STYLE_LINE_HEIGHT) &&
        !bridge_kbd_dimension(style->line_height, 4096))
        return false;
    if ((fields & CUI_BRIDGE_KBD_STYLE_WEIGHT) && style->weight > CUI_TEXT_WEIGHT_BOLD)
        return false;
    if (fields & CUI_BRIDGE_KBD_STYLE_TEXT_GRADIENT) {
        if ((fields & CUI_BRIDGE_KBD_STYLE_TEXT_COLOR) || style->stop_count < 2 ||
            style->stop_count > 8)
            return false;
        cui_text_gradient_stop stops[8];
        return cui_text_paint_valid(bridge_kbd_gradient(style, stops), false);
    }
    return true;
}

cui_bridge_status cui_bridge_set_kbd_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                              const cui_bridge_kbd_style_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_KBD)
        return CUI_BRIDGE_INVALID_STATE;
    if (style && (style->struct_size != sizeof *style || style->schema_version != 1 ||
                  style->reserved || !bridge_kbd_style_valid(style)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (style && style->fields) {
        if (!node->kbd_style) {
            node->kbd_style = malloc(sizeof *style);
            if (!node->kbd_style)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        *node->kbd_style = *style;
    } else {
        if (!node->kbd_style)
            return CUI_BRIDGE_OK;
        free(node->kbd_style);
        node->kbd_style = NULL;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_set_text(cui_bridge_app *app, cui_bridge_node handle,
                                      const char *text_utf8) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind == CUI_BRIDGE_SLIDER_MODEL)
        return bridge_slider_text(app, handle.slot, text_utf8);
    if (node->kind == CUI_BRIDGE_ICON && bridge_icon_node(app, handle.slot))
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_BADGE_CONFIGURED)
        return CUI_BRIDGE_INVALID_STATE;
    const cui_bridge_node_record *dock = node->parent ? &app->nodes[node->parent] : NULL;
    if (bridge_dock_panels_frozen(dock))
        return CUI_BRIDGE_INVALID_STATE;
    for (uint32_t ancestor = node->parent; ancestor; ancestor = app->nodes[ancestor].parent)
        if (app->nodes[ancestor].kind == CUI_BRIDGE_SETTINGS && app->nodes[ancestor].settings &&
            app->nodes[ancestor].settings->initialized && node->kind != CUI_BRIDGE_INPUT &&
            !node->settings_description_content)
            return CUI_BRIDGE_INVALID_STATE;
    for (uint32_t ancestor = node->parent; ancestor; ancestor = app->nodes[ancestor].parent)
        if (app->nodes[ancestor].kind == CUI_BRIDGE_QUESTIONNAIRE &&
            app->nodes[ancestor].questionnaire &&
            app->nodes[ancestor].questionnaire->state.initialized)
            return CUI_BRIDGE_INVALID_STATE;
    if (node->data_table_region == BRIDGE_DATA_TABLE_SUMMARY_FOOTER) {
        size_t length;
        if (!bridge_utf8(text_utf8, &length))
            return CUI_BRIDGE_INVALID_UTF8;
        if (length > BRIDGE_DATA_TABLE_MAX_TEXT)
            return CUI_BRIDGE_CAPACITY;
        char *copy = NULL;
        status = bridge_copy(text_utf8, &copy);
        if (status != CUI_BRIDGE_OK)
            return status;
        free(node->text);
        node->text = copy;
        cui_invalidate(app->ui);
        return CUI_BRIDGE_OK;
    }
    if (node->kind < CUI_BRIDGE_LABEL && !node->carousel_slot_role)
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_NOTIFICATION && bridge_notification_entry(app, node->id))
        return CUI_BRIDGE_INVALID_STATE;
    if (node->attachment_config && !bridge_attachment_single_line(text_utf8))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->kind == CUI_BRIDGE_TEXT_VIEW) {
        char *copy = NULL;
        status = bridge_copy(text_utf8, &copy);
        if (status != CUI_BRIDGE_OK)
            return status;
        if (!node->text_view) {
            node->text_view = bridge_text_view_create();
            if (!node->text_view) {
                free(copy);
                return CUI_BRIDGE_OUT_OF_MEMORY;
            }
        }
        cui_text_view_error result = bridge_text_view_document(node, cui_string(copy));
        if (result != CUI_TEXT_VIEW_OK) {
            free(copy);
            return result == CUI_TEXT_VIEW_CAPACITY ? CUI_BRIDGE_CAPACITY
                                                    : CUI_BRIDGE_INVALID_ARGUMENT;
        }
        free(node->text);
        node->text = copy;
        if (node->settings_description_content || node->in_command_slot)
            cui_invalidate(app->ui);
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_OTP_INPUT) {
        size_t length = 0;
        if (!bridge_utf8(text_utf8, &length))
            return CUI_BRIDGE_INVALID_UTF8;
        cui_edit_result result = cui_otp_set_value(&node->otp_state, (cui_str){text_utf8, length});
        return result == CUI_EDIT_OK ? CUI_BRIDGE_OK : CUI_BRIDGE_CAPACITY;
    }
    if (node->edit && node->kind != CUI_BRIDGE_NUMBER_INPUT) {
        size_t length = 0;
        if (!bridge_utf8(text_utf8, &length))
            return CUI_BRIDGE_INVALID_UTF8;
        cui_str old = cui_edit_get_text(node->edit);
        if (cui_edit_replace_range(node->edit, 0, old.length, (cui_str){text_utf8, length}) !=
            CUI_EDIT_OK)
            return CUI_BRIDGE_CAPACITY;
        if (node->kind == CUI_BRIDGE_INPUT || node->kind == CUI_BRIDGE_INPUT_GROUP)
            node->input_used = true;
        if (node->input_password_purpose || node->in_command_slot || node->in_dock_toolbar ||
            node->kind == CUI_BRIDGE_COMBOBOX)
            cui_invalidate(app->ui);
        bridge_command_invalidate_model(app, node);
        return CUI_BRIDGE_OK;
    }
    char *copy = NULL;
    status = bridge_copy(text_utf8, &copy);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->in_dock_toolbar && strcmp(node->text, copy) != 0)
        bridge_dock_toolbar_relayout(node);
    free(node->text);
    node->text = copy;
    bridge_command_invalidate_model(app, node);
    if (bridge_dock_panels_live(dock) || node->carousel_slot_role || node->table_content ||
        node->table_part == BRIDGE_TABLE_CAPTION || bridge_static_table_row(app, node) ||
        bridge_is_static_table_cell(app, node) || node->settings_description_content ||
        node->in_command_slot || node->in_passive_item_content || node->item_content ||
        node->in_dock_toolbar || bridge_in_message(node))
        cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
static bool bridge_chart_number(double value) {
    return isfinite(value) && value >= -1000000000 && value <= 1000000000;
}

static cui_bridge_status bridge_chart_copy_datum(bridge_chart_owned *chart, uint32_t index,
                                                 const char *label, cui_chart_datum datum) {
    size_t length;
    cui_bridge_status status = bridge_utf8_limit(label, BRIDGE_CHART_LABEL_BYTES, &length);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!bridge_chart_number(datum.value) ||
        ((chart->kind == CUI_CHART_PIE || chart->kind == CUI_CHART_SANKEY) && datum.value < 0))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (chart->kind == CUI_CHART_CANDLESTICK &&
        (!bridge_chart_number(datum.low) || !bridge_chart_number(datum.high) ||
         !bridge_chart_number(datum.open) || !bridge_chart_number(datum.close) ||
         datum.low > datum.high || datum.open < datum.low || datum.open > datum.high ||
         datum.close < datum.low || datum.close > datum.high))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    char *copy = malloc(length + 1);
    if (!copy)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    memcpy(copy, label, length + 1);
    chart->labels[index] = copy;
    datum.label = (cui_str){copy, length};
    chart->data[index] = datum;
    return CUI_BRIDGE_OK;
}

static void bridge_chart_publish(cui_bridge_app *app, cui_bridge_node_record *node,
                                 bridge_chart_owned *next) {
    bridge_chart_owned *previous = node->chart;
    if (previous) {
        next->state.revision = previous->state.revision;
        if (next->count) {
            next->state.pixels = previous->state.pixels;
            next->state.byte_capacity = previous->state.byte_capacity;
            next->width = previous->width;
            next->height = previous->height;
            previous->state.pixels = NULL;
        }
        bridge_chart_free(previous);
    }
    node->chart = next;
    cui_invalidate(app->ui);
}

cui_bridge_status cui_bridge_chart_set_data(cui_bridge_app *app, cui_bridge_node handle,
                                            const cui_bridge_chart_datum *data, uint32_t count) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CHART)
        return CUI_BRIDGE_INVALID_STATE;
    if (count > CUI_BRIDGE_CHART_MAX_DATA_V1 || (count && !data))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->chart && node->chart->kind > CUI_CHART_PIE)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_chart_owned *next = calloc(1, sizeof *next);
    if (!next)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    next->kind = node->chart ? node->chart->kind : CUI_CHART_LINE;
    next->count = count;
    next->state.hovered = SIZE_MAX;
    for (uint32_t i = 0; i < count; i++) {
        status = bridge_chart_copy_datum(next, i, data[i].label_utf8,
                                         (cui_chart_datum){.value = data[i].value});
        if (status != CUI_BRIDGE_OK) {
            bridge_chart_free(next);
            return status == CUI_BRIDGE_OUT_OF_MEMORY ? status : CUI_BRIDGE_INVALID_ARGUMENT;
        }
    }
    bridge_chart_publish(app, node, next);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_chart_set_kind(cui_bridge_app *app, cui_bridge_node handle,
                                            uint32_t kind) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CHART)
        return CUI_BRIDGE_INVALID_STATE;
    if (kind > CUI_CHART_PIE)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (kind == CUI_CHART_PIE && node->chart)
        for (uint32_t i = 0; i < node->chart->count; i++)
            if (node->chart->data[i].value < 0)
                return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!node->chart) {
        node->chart = calloc(1, sizeof *node->chart);
        if (!node->chart)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        node->chart->state.hovered = SIZE_MAX;
    }
    bridge_chart_owned *chart = node->chart;
    if (chart->model_v1) {
        bridge_chart_clear_rich(chart);
        chart->state = (cui_chart_state){.pixels = chart->state.pixels,
                                         .byte_capacity = chart->state.byte_capacity,
                                         .revision = chart->state.revision,
                                         .hovered = SIZE_MAX};
        for (uint32_t i = 0; i < chart->count; i++)
            chart->data[i].color = (cui_color){0};
    }
    chart->kind = (cui_chart_kind)kind;
    chart->state.revision++;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_chart_get_datum(cui_bridge_app *app, cui_bridge_node handle,
                                             uint32_t index, char *label, uint32_t capacity,
                                             uint32_t *required_capacity, double *value) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CHART)
        return CUI_BRIDGE_INVALID_STATE;
    if (!node->chart || index >= node->chart->count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!required_capacity || !value)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const char *text = node->chart->labels[index];
    size_t need = strlen(text) + 1;
    *required_capacity = (uint32_t)need;
    if (!label || capacity < need)
        return CUI_BRIDGE_CAPACITY;
    memcpy(label, text, need);
    *value = node->chart->data[index].value;
    return CUI_BRIDGE_OK;
}

_Static_assert((int)CUI_BRIDGE_CHART_LINE_V1 == (int)CUI_CHART_LINE &&
                   (int)CUI_BRIDGE_CHART_AREA_V1 == (int)CUI_CHART_AREA &&
                   (int)CUI_BRIDGE_CHART_BAR_V1 == (int)CUI_CHART_BAR &&
                   (int)CUI_BRIDGE_CHART_PIE_V1 == (int)CUI_CHART_PIE &&
                   (int)CUI_BRIDGE_CHART_RADAR_V1 == (int)CUI_CHART_RADAR &&
                   (int)CUI_BRIDGE_CHART_CANDLESTICK_V1 == (int)CUI_CHART_CANDLESTICK &&
                   (int)CUI_BRIDGE_CHART_SANKEY_V1 == (int)CUI_CHART_SANKEY,
               "Chart model kind mapping");

static cui_bridge_status bridge_chart_copy_series(bridge_chart_owned *chart,
                                                  const cui_bridge_chart_model_v1 *model) {
    if (!model->extra_series_count)
        return CUI_BRIDGE_OK;
    bridge_chart_series_owned *owned = calloc(1, sizeof *owned);
    if (!owned)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    chart->series = owned;
    chart->series_count = model->extra_series_count;
    for (uint32_t i = 0; i < chart->series_count; i++) {
        const cui_bridge_chart_series_v1 *source = &model->extra_series[i];
        if (!source->values || source->count != chart->count)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        const char *name = source->name_utf8 ? source->name_utf8 : "";
        size_t length;
        cui_bridge_status status = bridge_utf8_limit(name, BRIDGE_CHART_LABEL_BYTES, &length);
        if (status != CUI_BRIDGE_OK)
            return status;
        memcpy(owned->names[i], name, length + 1);
        for (uint32_t j = 0; j < chart->count; j++) {
            if (!bridge_chart_number(source->values[j]))
                return CUI_BRIDGE_INVALID_ARGUMENT;
            owned->values[i][j] = source->values[j];
        }
        owned->views[i] = (cui_chart_series){.values = owned->values[i],
                                             .count = chart->count,
                                             .name = {owned->names[i], length},
                                             .color = bridge_rgba_color(source->color_rgba),
                                             .fill = bridge_rgba_color(source->fill_rgba)};
    }
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_chart_copy_links(bridge_chart_owned *chart,
                                                 const cui_bridge_chart_model_v1 *model) {
    if (!model->link_count)
        return CUI_BRIDGE_OK;
    chart->links = calloc(model->link_count, sizeof *chart->links);
    if (!chart->links)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    chart->link_count = model->link_count;
    for (uint32_t i = 0; i < chart->link_count; i++) {
        const cui_bridge_chart_link_v1 *source = &model->links[i];
        if (!bridge_chart_number(source->value))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        chart->links[i] = (cui_chart_link){.source = source->source,
                                           .target = source->target,
                                           .value = source->value,
                                           .color = bridge_rgba_color(source->color_rgba)};
    }
    /* Use the same graph validator/solver as rendering to reject cycles and
     * invalid endpoints before the owner's previous data can be replaced. */
    const cui_chart_options checked = {.kind = CUI_CHART_SANKEY,
                                       .data = chart->data,
                                       .count = chart->count,
                                       .links = chart->links,
                                       .link_count = chart->link_count,
                                       .width = 512,
                                       .height = 512};
    cui_chart_sankey_node geometry[CUI_BRIDGE_CHART_MAX_DATA_V1];
    if (cui_chart_sankey_layout(&checked, geometry, CUI_BRIDGE_CHART_MAX_DATA_V1) != CUI_PLOT_OK)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    chart->sankey_throughput = malloc(chart->count * sizeof *chart->sankey_throughput);
    if (!chart->sankey_throughput)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    for (uint32_t i = 0; i < chart->count; ++i)
        chart->sankey_throughput[i] = geometry[i].throughput;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_chart_set_model_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                const cui_bridge_chart_model_v1 *model) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CHART)
        return CUI_BRIDGE_INVALID_STATE;
    if (!model || model->struct_size != sizeof *model || model->schema_version != 1 ||
        model->kind > CUI_BRIDGE_CHART_SANKEY_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (model->datum_count > CUI_BRIDGE_CHART_MAX_DATA_V1 ||
        model->extra_series_count > CUI_BRIDGE_CHART_MAX_EXTRA_SERIES_V1 ||
        model->link_count > CUI_BRIDGE_CHART_MAX_LINKS_V1)
        return CUI_BRIDGE_CAPACITY;
    if ((model->datum_count && !model->data) ||
        (model->extra_series_count &&
         (!model->extra_series || !model->datum_count ||
          (model->kind != CUI_BRIDGE_CHART_LINE_V1 && model->kind != CUI_BRIDGE_CHART_AREA_V1 &&
           model->kind != CUI_BRIDGE_CHART_RADAR_V1))) ||
        (model->link_count &&
         (!model->links || !model->datum_count || model->kind != CUI_BRIDGE_CHART_SANKEY_V1)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const char *primary = model->primary_name_utf8 ? model->primary_name_utf8 : "";
    size_t length;
    status = bridge_utf8_limit(primary, BRIDGE_CHART_LABEL_BYTES, &length);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_chart_owned *next = calloc(1, sizeof *next);
    if (!next)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    next->kind = (cui_chart_kind)model->kind;
    next->count = model->datum_count;
    next->model_v1 = true;
    next->state.hovered = SIZE_MAX;
    next->primary_color = bridge_rgba_color(model->primary_rgba);
    memcpy(next->primary_name, primary, length + 1);
    for (uint32_t i = 0; status == CUI_BRIDGE_OK && i < next->count; i++) {
        const cui_bridge_chart_datum_v1 *source = &model->data[i];
        status = bridge_chart_copy_datum(
            next, i, source->label_utf8,
            (cui_chart_datum){.value = source->value,
                              .open = source->open,
                              .high = source->high,
                              .low = source->low,
                              .close = source->close,
                              .color = bridge_rgba_color(source->color_rgba)});
    }
    if (status == CUI_BRIDGE_OK)
        status = bridge_chart_copy_series(next, model);
    if (status == CUI_BRIDGE_OK)
        status = bridge_chart_copy_links(next, model);
    if (status != CUI_BRIDGE_OK) {
        bridge_chart_free(next);
        return status;
    }
    bridge_chart_publish(app, node, next);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_chart_set_tooltip_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  const cui_bridge_chart_tooltip_v1 *tooltip) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CHART)
        return CUI_BRIDGE_INVALID_STATE;
    if (tooltip && (tooltip->struct_size != sizeof *tooltip || tooltip->schema_version != 1 ||
                    (tooltip->user && !tooltip->build) ||
                    !cui_chart_tooltip_style_valid_internal(tooltip->style)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!tooltip || (!tooltip->build && !tooltip->style)) {
        if (node->chart_tooltip) {
            free(node->chart_tooltip);
            node->chart_tooltip = NULL;
            cui_invalidate(app->ui);
        }
        return CUI_BRIDGE_OK;
    }
    if (!node->chart_tooltip) {
        node->chart_tooltip = malloc(sizeof *node->chart_tooltip);
        if (!node->chart_tooltip)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *node->chart_tooltip = (bridge_chart_tooltip_owned){
        .build = tooltip->build, .user = tooltip->user, .has_style = tooltip->style != NULL};
    if (tooltip->style)
        node->chart_tooltip->style = *tooltip->style;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

bool cui_bridge_chart_tooltip_set_title_v1(cui_chart_tooltip_builder *builder, cui_str title) {
    return cui_chart_tooltip_set_title(builder, title);
}

bool cui_bridge_chart_tooltip_add_row_v1(cui_chart_tooltip_builder *builder,
                                         const cui_chart_tooltip_row *row) {
    return cui_chart_tooltip_add_row(builder, row);
}

cui_bridge_status cui_bridge_chart_capture_activation_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle, uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CHART)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->chart_capture_activation != (enabled != 0)) {
        node->chart_capture_activation = enabled != 0;
        if (node->chart)
            node->chart->activation_frame = 0;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_chart_set_datum_navigation_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle,
                                                           uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CHART)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->chart_datum_navigation != (enabled != 0)) {
        node->chart_datum_navigation = enabled != 0;
        if (node->chart)
            node->chart->navigation_frame = 0;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

static bool bridge_data_table_add_bytes(size_t *total, size_t bytes) {
    if (bytes > SIZE_MAX - *total)
        return false;
    *total += bytes;
    return true;
}

static cui_bridge_status bridge_data_table_measure(const char *const *strings, size_t count,
                                                   size_t *bytes) {
    for (size_t i = 0; i < count; i++) {
        size_t length;
        if (bridge_utf8_limit(strings[i], BRIDGE_DATA_TABLE_MAX_TEXT, &length) != CUI_BRIDGE_OK)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!bridge_data_table_add_bytes(bytes, length + 1))
            return CUI_BRIDGE_CAPACITY;
    }
    return CUI_BRIDGE_OK;
}

/* The complete input was validated above and is borrowed for this call. */
static cui_str bridge_data_table_pack(char **cursor, const char *source) {
    size_t length = strlen(source);
    char *destination = *cursor;
    memcpy(destination, source, length + 1);
    *cursor += length + 1;
    return (cui_str){destination, length};
}
static cui_table_options bridge_data_table_options(const cui_bridge_node_record *node) {
    cui_table_options options = cui_table_options_default();
    options.scrollbar_style =
        node->scrollbar_style ? node->scrollbar_style : &node->owner->theme.scrollbar;
    options.width = node->visual_width > 0 ? node->visual_width : 480;
    options.height = node->visual_height > 0 ? node->visual_height : 240;
    options.row_height = 32;
    options.header_height = 32;
    options.disabled = node->disabled;
    options.loading = node->data_table->loading;
    options.selection_mode = (cui_table_selection_mode)node->table_selection_mode;
    options.multiple_selection = node->data_table->state.selection_capacity != 0;
    options.row_header_width = node->data_table->row_header_width;
    options.row_header = options.row_header_width > 0;
    const bridge_data_table_groups *groups = node->data_table->groups;
    if (groups) {
        options.group_headers = groups->levels;
        options.group_header_count = groups->level_count;
    }
    options.row_selection_disabled =
        options.row_header && options.selection_mode != CUI_TABLE_SELECT_ROW;
    options.accessible_name = cui_string(node->key);
    return options;
}

static void bridge_data_table_restore(const cui_bridge_node_record *node,
                                      bridge_data_table_owned *next) {
    const bridge_data_table_owned *old = node->data_table;
    const cui_table_state *previous = &old->state;
    cui_table_state *state = &next->state;
    size_t index;
    bool valid_column = previous->column > 0 && previous->column <= next->column_count;
    if ((node->table_selection_mode == CUI_TABLE_SELECT_ROW || valid_column) &&
        cui_table_row_index(next->model, previous->row, &index))
        state->row = previous->row;
    if (valid_column && (node->table_selection_mode == CUI_TABLE_SELECT_COLUMN || state->row))
        state->column = previous->column;
    if (previous->sort_column <= next->column_count) {
        state->sort_column = previous->sort_column;
        state->sort = previous->sort;
    }
    state->cursor_row = previous->cursor_row;
    state->cursor_column = previous->cursor_column;
    state->header_cursor = previous->header_cursor;
    state->scroll_x = previous->scroll_x;
    if (old->column_count == next->column_count) {
        state->resizing = previous->resizing;
        state->resize_x = previous->resize_x;
        state->resize_width = previous->resize_width;
        state->dragging = previous->dragging;
        state->drag_x = previous->drag_x;
        state->drag_active = previous->drag_active;
    }
    if (old->viewport_height > 0) {
        cui_table_options options = bridge_data_table_options(node);
        cui_table_options prior = options;
        prior.width = old->viewport_width;
        prior.height = old->viewport_height;
        cui_table_row_anchor anchor =
            cui_table_capture_row_anchor(old->model, previous->scroll_y, prior);
        state->scroll_y = cui_table_restore_row_anchor(next->model, anchor, options);
        next->viewport_width = options.width;
        next->viewport_height = options.height;
    }
}

/* Called after the replacement model binds successfully. Move ownership
 * without allocating again or touching historical queue snapshots. */
static void bridge_data_table_restore_selection(bridge_data_table_owned *old,
                                                bridge_data_table_owned *next, bool preserve) {
    if (!old->state.selection)
        return;
    cui_table_state *state = &next->state;
    const cui_table_state *previous = &old->state;
    state->selection = previous->selection;
    state->selection_capacity = previous->selection_capacity;
    next->selection_set_capture = old->selection_set_capture;
    old->state.selection = NULL;
    if (!preserve) {
        state->row = state->column = 0;
        return;
    }
    for (size_t i = 0; i < previous->selection_count; ++i) {
        cui_table_selection pair = state->selection[i];
        size_t index;
        if (!pair.row || cui_table_row_index(next->model, pair.row, &index))
            state->selection[state->selection_count++] = pair;
    }
    size_t index;
    if (previous->anchor_column &&
        (!previous->anchor_row || cui_table_row_index(next->model, previous->anchor_row, &index))) {
        state->anchor_column = previous->anchor_column;
        state->anchor_row = previous->anchor_row;
    }
}

typedef enum {
    BRIDGE_DATA_TABLE_POSITIONAL,
    BRIDGE_DATA_TABLE_KEYED,
    BRIDGE_DATA_TABLE_KEYED_CAPACITY,
    BRIDGE_DATA_TABLE_APPEND_PAGE
} bridge_data_table_mode;

static cui_table_column bridge_data_table_default_column(cui_id key, cui_str label) {
    cui_table_column column = cui_table_column_default(key, label);
    column.sortable = true;
    column.resizable = false;
    column.movable = false;
    return column;
}

static cui_bridge_status bridge_data_table_set(cui_bridge_app *app, cui_bridge_node handle,
                                               const char *const *headers, uint32_t column_count,
                                               const char *const *cells, const uint32_t *row_keys,
                                               uint32_t row_count, uint32_t row_capacity,
                                               bridge_data_table_mode mode) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATA_TABLE)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_data_table_owned *old = node->data_table;
    const bool preserve = mode != BRIDGE_DATA_TABLE_POSITIONAL;
    const bool append = mode == BRIDGE_DATA_TABLE_APPEND_PAGE;
    if (append && (!old || old->column_count != column_count || old->row_capacity != row_capacity))
        return CUI_BRIDGE_INVALID_STATE;
    const bool extended =
        mode == BRIDGE_DATA_TABLE_KEYED_CAPACITY || (append && old->charged_bytes);
    if (!column_count || column_count > BRIDGE_DATA_TABLE_MAX_COLUMNS || !row_capacity ||
        row_count > row_capacity || (!append && !headers) ||
        (row_count && (!cells || (preserve && !row_keys))))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (row_capacity > BRIDGE_DATA_TABLE_MAX_ROWS)
        return CUI_BRIDGE_CAPACITY;

    const uint32_t prior_rows = append ? old->row_count : 0;
    const size_t columns = column_count;
    const size_t prior_cells = (size_t)prior_rows * columns;
    const size_t added_cells = (size_t)row_count * columns;
    row_count += prior_rows;
    const size_t rows = row_count;
    if (rows > SIZE_MAX / sizeof(cui_table_row) || rows > SIZE_MAX / sizeof(cui_str) / columns)
        return CUI_BRIDGE_CAPACITY;
    const size_t cell_count = rows * columns;
    size_t string_bytes = 0;
    if (append) {
        /* These spans are owned, NUL-terminated and bounded by the existing
         * row and column limits. Only the supplied page needs validation. */
        for (size_t i = 0; i < columns; ++i)
            string_bytes += old->columns[i].label.length + 1;
        for (size_t i = 0; i < prior_cells; ++i)
            string_bytes += old->cells[i].length + 1;
    } else {
        status = bridge_data_table_measure(headers, columns, &string_bytes);
    }
    if (status == CUI_BRIDGE_OK)
        status = bridge_data_table_measure(cells, added_cells, &string_bytes);
    if (status != CUI_BRIDGE_OK)
        return status;
    const bool preserve_columns = preserve && old && old->column_count == column_count;
    const bool had_groups = old && old->groups;
    const size_t old_padding = old ? cui_table_column_padding_bytes_internal(old->model) : 0;
    const size_t model_capacity = extended ? (rows ? rows : 1) : BRIDGE_DATA_TABLE_LEGACY_ROWS;
    size_t charge = 0;
    if (extended) {
        const size_t model_bytes = cui_table_model_allocation_size_internal(model_capacity);
        size_t other_tables = app->data_table_capacity_bytes - (old ? old->charged_bytes : 0);
        if (had_groups && !preserve_columns)
            other_tables -= old->groups->bytes;
        if (!preserve_columns)
            other_tables -= old_padding;
        charge = sizeof(bridge_data_table_owned);
        if (!model_bytes || !bridge_data_table_add_bytes(&charge, model_bytes) ||
            !bridge_data_table_add_bytes(&charge, rows * sizeof(cui_table_row)) ||
            !bridge_data_table_add_bytes(&charge, cell_count * sizeof(cui_str)) ||
            !bridge_data_table_add_bytes(&charge, string_bytes) ||
            charge > bridge_data_table_budget - other_tables)
            return CUI_BRIDGE_CAPACITY;
    }

    bridge_data_table_owned *next = calloc(1, sizeof *next);
    if (!next)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    next->strings = malloc(string_bytes);
    if (rows) {
        next->rows = malloc(rows * sizeof *next->rows);
        next->cells = malloc(cell_count * sizeof *next->cells);
    }
    if (!next->strings || (rows && (!next->rows || !next->cells))) {
        status = CUI_BRIDGE_OUT_OF_MEMORY;
        goto fail;
    }

    next->row_count = row_count;
    next->column_count = column_count;
    next->row_capacity = row_capacity;
    next->keyed = preserve;
    char *cursor = next->strings;
    for (uint32_t c = 0; c < column_count; c++) {
        cui_table_column column = preserve_columns
                                      ? old->columns[c]
                                      : bridge_data_table_default_column(c + 1, (cui_str){0});
        column.label =
            bridge_data_table_pack(&cursor, append ? column.label.data : headers[column.key - 1]);
        next->columns[c] = column;
    }
    for (size_t i = 0; i < prior_cells; ++i)
        next->cells[i] = bridge_data_table_pack(&cursor, old->cells[i].data);
    for (size_t i = 0; i < added_cells; ++i)
        next->cells[prior_cells + i] = bridge_data_table_pack(&cursor, cells[i]);
    for (uint32_t r = 0; r < prior_rows; ++r)
        next->rows[r] = (cui_table_row){.key = old->rows[r].key, .label = next->cells[r * columns]};
    for (uint32_t r = prior_rows; r < row_count; ++r)
        next->rows[r] = (cui_table_row){.key = row_keys ? row_keys[r - prior_rows] : r + 1,
                                        .label = next->cells[r * columns]};
    next->model = cui_table_create(model_capacity);
    if (!next->model) {
        status = CUI_BRIDGE_OUT_OF_MEMORY;
        goto fail;
    }
    cui_table_error bound =
        cui_table_bind(next->model, next->rows, row_count, next->columns, column_count);
    if (bound != CUI_TABLE_OK) {
        status = bound == CUI_TABLE_INVALID || bound == CUI_TABLE_DUPLICATE_KEY
                     ? CUI_BRIDGE_INVALID_ARGUMENT
                     : CUI_BRIDGE_CORE_ERROR;
        goto fail;
    }
    if (old) {
        next->load_more_enabled = old->load_more_enabled;
        next->load_more_threshold = old->load_more_threshold;
        next->loading = old->loading;
        next->interaction_capture = old->interaction_capture;
        next->column_event_capture = old->column_event_capture;
        next->row_header_width = old->row_header_width;
        next->row_header_event_capture = old->row_header_event_capture;
        if (preserve)
            bridge_data_table_restore(node, next);
        bridge_data_table_restore_selection(old, next, preserve_columns);
        if (preserve_columns) {
            next->groups = old->groups;
            old->groups = NULL;
            cui_table_move_column_padding_internal(next->model, old->model);
        }
    }
    bridge_data_table_free(app, old);
    next->charged_bytes = charge;
    app->data_table_capacity_bytes += charge;
    node->data_table = next;
    node->value = (double)next->state.row;
    node->checked = (uint32_t)next->state.column;
    if (node->first_child || had_groups || old_padding)
        cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
fail:
    bridge_data_table_free(app, next);
    return status;
}
cui_bridge_status cui_bridge_data_table_set(cui_bridge_app *app, cui_bridge_node handle,
                                            const char *const *headers, uint32_t column_count,
                                            const char *const *cells, uint32_t row_count) {
    return bridge_data_table_set(app, handle, headers, column_count, cells, NULL, row_count,
                                 BRIDGE_DATA_TABLE_LEGACY_ROWS, BRIDGE_DATA_TABLE_POSITIONAL);
}

cui_bridge_status cui_bridge_data_table_set_keyed(cui_bridge_app *app, cui_bridge_node handle,
                                                  const char *const *headers, uint32_t column_count,
                                                  const char *const *cells,
                                                  const uint32_t *row_keys, uint32_t row_count) {
    return bridge_data_table_set(app, handle, headers, column_count, cells, row_keys, row_count,
                                 BRIDGE_DATA_TABLE_LEGACY_ROWS, BRIDGE_DATA_TABLE_KEYED);
}

uint32_t cui_bridge_data_table_max_row_capacity_v1(void) {
    return BRIDGE_DATA_TABLE_MAX_ROWS;
}

cui_bridge_status cui_bridge_data_table_set_keyed_capacity_v1(
    cui_bridge_app *app, cui_bridge_node handle, const char *const *headers, uint32_t column_count,
    const char *const *cells, const uint32_t *row_keys, uint32_t row_count, uint32_t row_capacity) {
    return bridge_data_table_set(app, handle, headers, column_count, cells, row_keys, row_count,
                                 row_capacity, BRIDGE_DATA_TABLE_KEYED_CAPACITY);
}

uint32_t cui_bridge_data_table_load_more_size_v1(void) {
    return sizeof(cui_bridge_data_table_load_more_v1);
}

cui_bridge_status cui_bridge_data_table_configure_load_more_v1(cui_bridge_app *app,
                                                               cui_bridge_node handle,
                                                               uint32_t enabled,
                                                               uint32_t threshold) {
    if (enabled > 1 || threshold > BRIDGE_DATA_TABLE_LEGACY_ROWS)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_data_table_owned *table = node->data_table;
    if (!table)
        return CUI_BRIDGE_INVALID_STATE;
    if (table->load_more_enabled != (enabled != 0) || table->load_more_threshold != threshold) {
        table->page_id = 0;
        bridge_data_table_clear_load_more(table);
    }
    table->load_more_enabled = enabled != 0;
    table->load_more_threshold = threshold;
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_valid_data_table(cui_bridge_app *app, cui_bridge_node handle,
                                                 bridge_data_table_owned **out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATA_TABLE || !node->data_table)
        return CUI_BRIDGE_INVALID_STATE;
    *out = node->data_table;
    return CUI_BRIDGE_OK;
}

cui_bridge_status
cui_bridge_data_table_configure_groups_v1(cui_bridge_app *app, cui_bridge_node handle,
                                          const cui_bridge_data_table_group_v1 *groups,
                                          uint32_t count, uint32_t element_size) {
    if (element_size != sizeof *groups || (!groups && count) ||
        count > BRIDGE_DATA_TABLE_MAX_GROUP_LEVELS * BRIDGE_DATA_TABLE_MAX_COLUMNS)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_data_table_groups *old = table->groups;
    if (!count) {
        if (old) {
            bridge_data_table_free_groups(app, old);
            table->groups = NULL;
            cui_invalidate(app->ui);
        }
        return CUI_BRIDGE_OK;
    }

    cui_table_group_row levels[BRIDGE_DATA_TABLE_MAX_GROUP_LEVELS] = {0};
    cui_table_column_group
        normalized[BRIDGE_DATA_TABLE_MAX_GROUP_LEVELS * BRIDGE_DATA_TABLE_MAX_COLUMNS];
    size_t level_count = 0, string_bytes = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t level = groups[i].level;
        size_t length;
        if (level >= BRIDGE_DATA_TABLE_MAX_GROUP_LEVELS ||
            (i ? (level < groups[i - 1].level || level > level_count) : level != 0) ||
            bridge_utf8_limit(groups[i].label_utf8, BRIDGE_DATA_TABLE_MAX_TEXT, &length) !=
                CUI_BRIDGE_OK)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!levels[level].count) {
            levels[level].groups = normalized + i;
            ++level_count;
        }
        ++levels[level].count;
        normalized[i] = (cui_table_column_group){{groups[i].label_utf8, length}, groups[i].span};
        string_bytes += length + 1;
    }
    if (!cui_table_group_headers_valid(
            table->model,
            (cui_table_options){.group_headers = levels, .group_header_count = level_count}))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const size_t bytes =
        sizeof(bridge_data_table_groups) + count * sizeof *normalized + string_bytes;
    const size_t other_tables = app->data_table_capacity_bytes - (old ? old->bytes : 0);
    if (bytes > bridge_data_table_budget - other_tables)
        return CUI_BRIDGE_CAPACITY;

    bridge_data_table_groups *next = malloc(bytes);
    if (!next)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    next->bytes = bytes;
    next->level_count = level_count;
    char *cursor = (char *)(next->groups + count);
    for (size_t i = 0; i < level_count; ++i)
        next->levels[i] =
            (cui_table_group_row){next->groups + (levels[i].groups - normalized), levels[i].count};
    for (size_t i = 0; i < count; ++i)
        next->groups[i] = (cui_table_column_group){
            bridge_data_table_pack(&cursor, normalized[i].label.data), normalized[i].span};
    bridge_data_table_free_groups(app, old);
    app->data_table_capacity_bytes += bytes;
    table->groups = next;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_data_table_content_create(cui_bridge_app *app,
                                                          cui_bridge_node handle, uint32_t row_key,
                                                          uint16_t region, cui_bridge_kind kind,
                                                          uint32_t slot_tag, const char *key_utf8,
                                                          cui_bridge_node *out_slot) {
    cui_bridge_node_record *node = bridge_node(app, handle);
    uint32_t count = 0;
    for (uint32_t i = node->first_child; i; i = app->nodes[i].next_sibling) {
        const cui_bridge_node_record *slot = &app->nodes[i];
        if (slot->data_table_row_key == row_key && slot->data_table_region == region)
            return CUI_BRIDGE_INVALID_STATE;
        ++count;
    }
    if (count >= CUI_BRIDGE_DATA_TABLE_MAX_CONTENT_SLOTS_V1)
        return CUI_BRIDGE_CAPACITY;
    cui_bridge_status status = bridge_node_create(app, handle, kind, key_utf8, slot_tag, out_slot);
    if (status == CUI_BRIDGE_OK) {
        cui_bridge_node_record *slot = &app->nodes[out_slot->slot];
        slot->data_table_row_key = row_key;
        slot->data_table_region = region;
    }
    return status;
}

static cui_bridge_status
bridge_data_table_validate_content_row(const bridge_data_table_owned *table, uint32_t row_key) {
    if (!table->keyed)
        return CUI_BRIDGE_INVALID_STATE;
    size_t index;
    return cui_table_row_index(table->model, row_key, &index) ? CUI_BRIDGE_OK
                                                              : CUI_BRIDGE_INVALID_ARGUMENT;
}

cui_bridge_status cui_bridge_data_table_content_create_v1(cui_bridge_app *app,
                                                          cui_bridge_node handle, uint32_t row_key,
                                                          uint32_t source_column,
                                                          const char *key_utf8,
                                                          cui_bridge_node *out_slot) {
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (source_column >= table->column_count || !out_slot)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (row_key) {
        status = bridge_data_table_validate_content_row(table, row_key);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return bridge_data_table_content_create(app, handle, row_key, (uint16_t)(source_column + 1),
                                            CUI_BRIDGE_ROW, BRIDGE_DATA_TABLE_CONTENT, key_utf8,
                                            out_slot);
}

static bool bridge_binary_control_kind(cui_bridge_kind kind) {
    return kind == CUI_BRIDGE_CHECKBOX || kind == CUI_BRIDGE_SWITCH || kind == CUI_BRIDGE_TOGGLE;
}

static cui_bridge_status bridge_data_table_cell_create(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t row_key, uint32_t source_column,
                                                       cui_bridge_kind kind, uint32_t slot_tag,
                                                       const char *key_utf8,
                                                       cui_bridge_node *out_control) {
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!row_key || !out_control || source_column >= table->column_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    status = bridge_data_table_validate_content_row(table, row_key);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_data_table_content_create(app, handle, row_key, (uint16_t)(source_column + 1),
                                              kind, slot_tag, key_utf8, out_control);
    if (status == CUI_BRIDGE_OK && kind != CUI_BRIDGE_ROW)
        app->nodes[out_control->slot].size = CUI_BRIDGE_SIZE_XS;
    return status;
}

cui_bridge_status
cui_bridge_data_table_cell_button_create_v1(cui_bridge_app *app, cui_bridge_node handle,
                                            uint32_t row_key, uint32_t source_column,
                                            const char *key_utf8, cui_bridge_node *out_button) {
    return bridge_data_table_cell_create(app, handle, row_key, source_column, CUI_BRIDGE_BUTTON,
                                         BRIDGE_DATA_TABLE_CONTENT, key_utf8, out_button);
}

cui_bridge_status cui_bridge_data_table_cell_boolean_create_v1(
    cui_bridge_app *app, cui_bridge_node handle, uint32_t row_key, uint32_t source_column,
    cui_bridge_kind kind, const char *key_utf8, cui_bridge_node *out_control) {
    if (!bridge_binary_control_kind(kind))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return bridge_data_table_cell_create(app, handle, row_key, source_column, kind,
                                         BRIDGE_DATA_TABLE_CONTENT, key_utf8, out_control);
}

cui_bridge_status
cui_bridge_data_table_cell_input_create_v1(cui_bridge_app *app, cui_bridge_node table,
                                           uint32_t row_key, uint32_t source_column,
                                           const char *key_utf8, cui_bridge_node *out_input) {
    return bridge_data_table_cell_create(app, table, row_key, source_column, CUI_BRIDGE_INPUT,
                                         BRIDGE_DATA_TABLE_CONTENT, key_utf8, out_input);
}

cui_bridge_status
cui_bridge_data_table_cell_select_create_v1(cui_bridge_app *app, cui_bridge_node table,
                                            uint32_t row_key, uint32_t source_column,
                                            const char *key_utf8, cui_bridge_node *out_select) {
    if (!key_utf8 || !key_utf8[0])
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return bridge_data_table_cell_create(app, table, row_key, source_column, CUI_BRIDGE_SELECT,
                                         BRIDGE_DATA_TABLE_CONTENT, key_utf8, out_select);
}

cui_bridge_status
cui_bridge_data_table_cell_live_content_create_v1(cui_bridge_app *app, cui_bridge_node table,
                                                  uint32_t row_key, uint32_t source_column,
                                                  const char *key_utf8, cui_bridge_node *out_slot) {
    return bridge_data_table_cell_create(app, table, row_key, source_column, CUI_BRIDGE_ROW,
                                         BRIDGE_DATA_TABLE_LIVE_CONTENT, key_utf8, out_slot);
}

static const cui_bridge_node_record *
bridge_data_table_cell_slot(const cui_bridge_app *app, const cui_bridge_node_record *node) {
    while (!node->data_table_region && node->table_content == BRIDGE_TABLE_CONTENT_LIVE &&
           node->parent)
        node = &app->nodes[node->parent];
    if (!node->data_table_row_key || !node->data_table_region ||
        node->data_table_region > BRIDGE_DATA_TABLE_MAX_COLUMNS ||
        (node->kind == CUI_BRIDGE_ROW && node->table_content != BRIDGE_TABLE_CONTENT_LIVE))
        return NULL;
    return node;
}

cui_bridge_status cui_bridge_data_table_cell_control_address_v1(cui_bridge_app *app,
                                                                cui_bridge_node handle,
                                                                cui_bridge_node *out_table,
                                                                uint32_t *out_row_key,
                                                                uint32_t *out_source_column) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_table || !out_row_key || !out_source_column)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const cui_bridge_node_record *cell = bridge_data_table_cell_slot(app, node);
    if (!cell)
        return CUI_BRIDGE_INVALID_STATE;
    const cui_bridge_node_record *table = &app->nodes[cell->parent];
    *out_table = (cui_bridge_node){table->own_slot, table->generation};
    *out_row_key = cell->data_table_row_key;
    *out_source_column = cell->data_table_region - 1u;
    return CUI_BRIDGE_OK;
}

static uint16_t bridge_data_table_group_region(size_t level, size_t group) {
    return (uint16_t)(BRIDGE_DATA_TABLE_GROUP_CONTENT + level * BRIDGE_DATA_TABLE_MAX_COLUMNS +
                      group);
}

cui_bridge_status cui_bridge_data_table_region_content_create_v1(
    cui_bridge_app *app, cui_bridge_node handle, const cui_bridge_data_table_region_v1 *region,
    uint32_t region_size, const char *key_utf8, cui_bridge_node *out_slot) {
    if (!region || !out_slot || region_size != sizeof *region)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    uint16_t address;
    switch (region->kind) {
    case CUI_BRIDGE_DATA_TABLE_ROW_HEADING_V1:
        if (!region->row_key || region->level || region->group)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        status = bridge_data_table_validate_content_row(table, region->row_key);
        if (status != CUI_BRIDGE_OK)
            return status;
        address = BRIDGE_DATA_TABLE_ROW_HEADING;
        break;
    case CUI_BRIDGE_DATA_TABLE_GROUP_HEADING_V1:
        if (region->row_key || !table->groups || region->level >= table->groups->level_count ||
            region->group >= table->groups->levels[region->level].count)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        address = bridge_data_table_group_region(region->level, region->group);
        break;
    case CUI_BRIDGE_DATA_TABLE_SUMMARY_FOOTER_V1:
        if (region->row_key || region->level || region->group)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        address = BRIDGE_DATA_TABLE_SUMMARY_FOOTER;
        break;
    case CUI_BRIDGE_DATA_TABLE_EMPTY_CONTENT_V1:
    case CUI_BRIDGE_DATA_TABLE_LOADING_CONTENT_V1:
        if (region->row_key || region->level || region->group)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        address = region->kind == CUI_BRIDGE_DATA_TABLE_EMPTY_CONTENT_V1
                      ? BRIDGE_DATA_TABLE_EMPTY_CONTENT
                      : BRIDGE_DATA_TABLE_LOADING_CONTENT;
        break;
    default:
        return CUI_BRIDGE_INVALID_ARGUMENT;
    }
    return bridge_data_table_content_create(app, handle, region->row_key, address, CUI_BRIDGE_ROW,
                                            BRIDGE_DATA_TABLE_CONTENT, key_utf8, out_slot);
}

cui_bridge_status cui_bridge_data_table_footer_live_content_create_v1(cui_bridge_app *app,
                                                                      cui_bridge_node handle,
                                                                      float height,
                                                                      const char *key_utf8,
                                                                      cui_bridge_node *out_slot) {
    if (!out_slot || !isfinite(height) || height < 0 || height > 4096)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    status = bridge_data_table_content_create(app, handle, 0, BRIDGE_DATA_TABLE_SUMMARY_FOOTER,
                                              CUI_BRIDGE_ROW, BRIDGE_DATA_TABLE_LIVE_CONTENT,
                                              key_utf8, out_slot);
    if (status == CUI_BRIDGE_OK)
        app->nodes[out_slot->slot].visual_height = height > 0 ? height : 48;
    return status;
}

cui_bridge_status cui_bridge_data_table_set_loading_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t loading) {
    if (loading > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK || table->loading == (loading != 0))
        return status;
    table->loading = loading != 0;
    bridge_data_table_clear_load_more(table);
    if (table->loading) {
        table->state.resizing = 0;
        table->state.dragging = 0;
        table->state.drag_active = false;
        table->state.scrollbar.dragging_x = table->state.scrollbar.dragging_y = false;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static void bridge_data_table_clear_selection(cui_bridge_node_record *node) {
    if (node->data_table) {
        cui_table_state *state = &node->data_table->state;
        state->row = state->column = state->anchor_row = state->anchor_column = 0;
        state->selection_count = 0;
    }
    node->value = 0;
    node->checked = 0;
}

cui_bridge_status cui_bridge_data_table_configure_multi_selection_v1(cui_bridge_app *app,
                                                                     cui_bridge_node handle,
                                                                     uint32_t capacity) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATA_TABLE || !node->data_table)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_data_table_owned *table = node->data_table;
    cui_table_state *state = &table->state;
    if (capacity > BRIDGE_DATA_TABLE_MAX_SELECTION)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (capacity == state->selection_capacity)
        return CUI_BRIDGE_OK;
    if (capacity && capacity < state->selection_count)
        return CUI_BRIDGE_CAPACITY;
    size_t owned = app->data_table_selection_bytes -
                   bridge_data_table_selection_bytes(state->selection_capacity);
    size_t bytes = bridge_data_table_selection_bytes(capacity);
    if (bytes > bridge_data_table_selection_budget - owned)
        return CUI_BRIDGE_CAPACITY;
    cui_table_selection *items = bytes ? malloc(bytes) : NULL;
    if (bytes && !items)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    if (items && state->selection_count)
        memcpy(items, state->selection, state->selection_count * sizeof *items);
    if (!items || !state->selection)
        bridge_data_table_clear_selection(node);
    if (!items)
        table->selection_set_capture = false;
    free(state->selection);
    state->selection = items;
    state->selection_capacity = capacity;
    app->data_table_selection_bytes = owned + bytes;
    return CUI_BRIDGE_OK;
}

cui_bridge_status
cui_bridge_data_table_get_selection_set_v1(cui_bridge_app *app, cui_bridge_node handle,
                                           cui_bridge_data_table_selection_pair_v1 *items,
                                           uint32_t capacity, uint32_t *required_count) {
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!required_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!table->state.selection)
        return CUI_BRIDGE_INVALID_STATE;
    uint32_t count = (uint32_t)table->state.selection_count;
    *required_count = count;
    if (count && (!items || capacity < count))
        return CUI_BRIDGE_CAPACITY;
    for (uint32_t i = 0; i < count; ++i) {
        cui_table_selection item = table->state.selection[i];
        items[i] =
            (cui_bridge_data_table_selection_pair_v1){(uint32_t)item.row, (uint32_t)item.column};
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status
cui_bridge_data_table_replace_selection_set_v1(cui_bridge_app *app, cui_bridge_node handle,
                                               const cui_bridge_data_table_selection_pair_v1 *items,
                                               uint32_t count) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATA_TABLE || !node->data_table ||
        !node->data_table->state.selection)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_data_table_owned *table = node->data_table;
    cui_table_state *state = &table->state;
    if (count && !items)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (count > state->selection_capacity)
        return CUI_BRIDGE_CAPACITY;
    if (!count) {
        bridge_data_table_clear_selection(node);
        return CUI_BRIDGE_OK;
    }
    bool uses_rows = node->table_selection_mode != CUI_TABLE_SELECT_COLUMN;
    bool uses_columns = node->table_selection_mode != CUI_TABLE_SELECT_ROW;
    cui_table_selection *scratch = state->selection + state->selection_capacity;
    for (uint32_t i = 0; i < count; ++i) {
        cui_bridge_data_table_selection_pair_v1 entry = items[i];
        size_t row;
        if (uses_rows != (entry.row != 0) || uses_columns != (entry.column != 0) ||
            entry.column > table->column_count ||
            (uses_rows &&
             (!cui_table_row_index(table->model, entry.row, &row) || table->rows[row].disabled)))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        scratch[i] = (cui_table_selection){entry.row, entry.column};
    }
    cui_table_selection_sort_internal(scratch, count);
    for (uint32_t i = 1; i < count; ++i)
        if (scratch[i - 1].row == scratch[i].row && scratch[i - 1].column == scratch[i].column)
            return CUI_BRIDGE_INVALID_ARGUMENT;
    for (uint32_t i = 0; i < count; ++i)
        state->selection[i] = (cui_table_selection){items[i].row, items[i].column};
    state->selection_count = count;
    state->anchor_row = state->row = items[count - 1].row;
    state->column = items[count - 1].column;
    state->anchor_column = uses_columns ? state->column : table->columns[0].key;
    node->value = (double)state->row;
    node->checked = (uint32_t)state->column;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_data_table_set_selection_set_events_v1(cui_bridge_app *app,
                                                                    cui_bridge_node handle,
                                                                    uint32_t enabled) {
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (enabled && !table->state.selection)
        return CUI_BRIDGE_INVALID_STATE;
    table->selection_set_capture = enabled != 0;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_data_table_set_interactions_v1(cui_bridge_app *app,
                                                            cui_bridge_node handle,
                                                            uint32_t enabled) {
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status == CUI_BRIDGE_OK)
        table->interaction_capture = enabled != 0;
    return status;
}

cui_bridge_status cui_bridge_data_table_set_column_events_v1(cui_bridge_app *app,
                                                             cui_bridge_node handle,
                                                             uint32_t enabled) {
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status == CUI_BRIDGE_OK)
        table->column_event_capture = enabled != 0;
    return status;
}

cui_bridge_status cui_bridge_data_table_set_row_header_events_v1(cui_bridge_app *app,
                                                                 cui_bridge_node handle,
                                                                 uint32_t enabled) {
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status == CUI_BRIDGE_OK)
        table->row_header_event_capture = enabled != 0;
    return status;
}

cui_bridge_status cui_bridge_data_table_configure_row_headers_v1(cui_bridge_app *app,
                                                                 cui_bridge_node handle,
                                                                 uint32_t enabled, float width) {
    if (enabled > 1 || (width != 0 && (!enabled || !isfinite(width) || width < 16 || width > 256)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status == CUI_BRIDGE_OK)
        table->row_header_width = cui_table_row_header_width(
            (cui_table_options){.row_header = enabled != 0, .row_header_width = width});
    return status;
}

static bool bridge_data_table_groups_allow_pin(const bridge_data_table_groups *groups,
                                               uint32_t count) {
    if (!groups || !count)
        return true;
    for (size_t i = 0; i < groups->level_count; ++i) {
        const cui_table_group_row *level = groups->levels + i;
        size_t column = 0;
        for (size_t g = 0; g < level->count; ++g) {
            const size_t end = column + level->groups[g].span;
            if (column < count && count < end)
                return false;
            column = end;
        }
    }
    return true;
}

cui_bridge_status cui_bridge_data_table_set_pinned_column_count_v1(cui_bridge_app *app,
                                                                   cui_bridge_node handle,
                                                                   uint32_t count) {
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (count > table->column_count || !bridge_data_table_groups_allow_pin(table->groups, count))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (count == cui_table_fixed_columns(table->model))
        return CUI_BRIDGE_OK;

    for (uint32_t column = 0; column < table->column_count; ++column)
        table->columns[column].fixed_left = column < count;
    table->state.scroll_x = 0;
    table->state.scrollbar.dragging_x = false;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_data_table_get_pinned_column_count_v1(cui_bridge_app *app,
                                                                   cui_bridge_node handle,
                                                                   uint32_t *out_count) {
    if (!out_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status == CUI_BRIDGE_OK)
        *out_count = (uint32_t)cui_table_fixed_columns(table->model);
    return status;
}

_Static_assert(sizeof(cui_bridge_data_table_column_layout_v1) == 16,
               "DataTable column layout V1 ABI");

cui_bridge_status
cui_bridge_data_table_configure_columns_v1(cui_bridge_app *app, cui_bridge_node handle,
                                           const cui_bridge_data_table_column_layout_v1 *columns,
                                           uint32_t count, uint32_t element_size) {
    if (element_size != sizeof *columns || (!columns && count))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (columns && count != table->column_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;

    cui_table_column updated[BRIDGE_DATA_TABLE_MAX_COLUMNS];
    const size_t pinned = cui_table_fixed_columns(table->model);
    for (uint32_t i = 0; i < table->column_count; i++) {
        cui_table_column column = table->columns[i];
        uint32_t source = (uint32_t)column.key - 1;
        if (!columns) {
            updated[source] = bridge_data_table_default_column(column.key, column.label);
            updated[source].fixed_left = source < pinned;
            continue;
        }
        cui_bridge_data_table_column_layout_v1 layout = columns[source];
        float minimum = fmaxf(16, layout.minimum);
        float maximum = layout.maximum ? layout.maximum : 65536;
        if (!isfinite(layout.width) || !isfinite(layout.minimum) || !isfinite(layout.maximum) ||
            layout.minimum < 0 || maximum > 65536 || layout.width < minimum ||
            layout.width > maximum ||
            (layout.flags & ~(CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1 |
                              CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1)))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        column.width = layout.width;
        column.minimum = layout.minimum;
        column.maximum = layout.maximum;
        column.resizable = (layout.flags & CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1) != 0;
        column.movable = (layout.flags & CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1) != 0;
        updated[i] = column;
    }
    cui_table_update_columns_internal(table->model, updated);
    table->state.resizing = 0;
    table->state.dragging = 0;
    table->state.drag_active = false;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_data_table_get_column_layout_v1(
    cui_bridge_app *app, cui_bridge_node handle, uint32_t source_column, uint32_t out_size,
    cui_bridge_data_table_column_layout_v1 *out, uint32_t *display_index) {
    if (!out || !display_index || out_size != sizeof *out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (source_column >= table->column_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    for (uint32_t i = 0; i < table->column_count; i++) {
        const cui_table_column *column = &table->columns[i];
        if (column->key != source_column + 1)
            continue;
        *out = (cui_bridge_data_table_column_layout_v1){
            .width = column->width,
            .minimum = column->minimum,
            .maximum = column->maximum,
            .flags = (column->resizable ? CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1 : 0) |
                     (column->movable ? CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1 : 0),
        };
        *display_index = i;
        return CUI_BRIDGE_OK;
    }
    return CUI_BRIDGE_CORE_ERROR;
}

_Static_assert(sizeof(cui_bridge_data_table_column_padding_v1) == 16 &&
                   offsetof(cui_bridge_data_table_column_padding_v1, bottom) == 12,
               "DataTable column padding V1 ABI");
cui_bridge_status cui_bridge_data_table_set_column_padding_v1(
    cui_bridge_app *app, cui_bridge_node handle, uint32_t source_column,
    const cui_bridge_data_table_column_padding_v1 *padding, uint32_t size) {
    if (size != sizeof *padding)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (source_column >= table->column_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const size_t before = cui_table_column_padding_bytes_internal(table->model);
    cui_border_edges edges;
    if (padding) {
        edges = (cui_border_edges){padding->left, padding->right, padding->top, padding->bottom};
        if (!cui_table_column_padding_valid_internal(edges))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!before && cui_table_column_padding_allocation_size_internal() >
                           bridge_data_table_budget - app->data_table_capacity_bytes)
            return CUI_BRIDGE_CAPACITY;
    }
    if (!cui_table_set_column_padding(table->model, source_column + 1, padding ? &edges : NULL))
        return CUI_BRIDGE_OUT_OF_MEMORY;
    app->data_table_capacity_bytes -= before;
    app->data_table_capacity_bytes += cui_table_column_padding_bytes_internal(table->model);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_data_table_get_column_padding_v1(
    cui_bridge_app *app, cui_bridge_node handle, uint32_t source_column,
    cui_bridge_data_table_column_padding_v1 *out, uint32_t size) {
    if (!out || size != sizeof *out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (source_column >= table->column_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    for (size_t i = 0; i < table->column_count; ++i) {
        if (table->columns[i].key != source_column + 1)
            continue;
        cui_border_edges edges;
        if (!cui_table_get_column_padding(table->model, i, &edges))
            return CUI_BRIDGE_EMPTY;
        *out = (cui_bridge_data_table_column_padding_v1){edges.left, edges.right, edges.top,
                                                         edges.bottom};
        return CUI_BRIDGE_OK;
    }
    return CUI_BRIDGE_CORE_ERROR;
}

cui_bridge_status cui_bridge_data_table_poll_load_more_v1(cui_bridge_app *app,
                                                          cui_bridge_node handle, uint32_t out_size,
                                                          cui_bridge_data_table_load_more_v1 *out) {
    if (!out || out_size != sizeof *out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_data_table_owned *table = node->data_table;
    if (!table)
        return CUI_BRIDGE_INVALID_STATE;
    if (!table->load_more.frame)
        return CUI_BRIDGE_EMPTY;
    *out = table->load_more;
    table->load_more.frame = 0;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_data_table_claim_page_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t out_size,
                                                      cui_bridge_data_table_page_request_v1 *out) {
    if (!out || out_size != sizeof *out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!table->keyed)
        return CUI_BRIDGE_INVALID_STATE;
    if (table->page_id || !table->load_more.frame)
        return CUI_BRIDGE_EMPTY;
    const uint64_t id = bridge_data_table_page_id();
    if (!id)
        return CUI_BRIDGE_CAPACITY;
    *out = (cui_bridge_data_table_page_request_v1){.id = id, .viewport = table->load_more};
    table->page_id = id;
    table->load_more.frame = 0;
    return CUI_BRIDGE_OK;
}

static void bridge_data_table_end_page(bridge_data_table_owned *table, bool more) {
    table->page_id = 0;
    table->load_more_enabled = more;
    bridge_data_table_clear_load_more(table);
}

cui_bridge_status cui_bridge_data_table_append_page_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint64_t request_id, uint32_t column_count,
                                                       const char *const *cells,
                                                       const uint32_t *row_keys, uint32_t row_count,
                                                       uint32_t has_more) {
    if (!request_id || has_more > 1 || (has_more && !row_count))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (table->page_id != request_id)
        return CUI_BRIDGE_STALE_HANDLE;
    if (column_count != table->column_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (row_count > table->row_capacity - table->row_count)
        return CUI_BRIDGE_CAPACITY;
    if (row_count) {
        status = bridge_data_table_set(app, handle, NULL, column_count, cells, row_keys, row_count,
                                       table->row_capacity, BRIDGE_DATA_TABLE_APPEND_PAGE);
        if (status != CUI_BRIDGE_OK)
            return status;
        table = app->nodes[handle.slot].data_table;
    }
    bridge_data_table_end_page(table, has_more != 0);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_data_table_cancel_page_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint64_t request_id, uint32_t retry) {
    if (!request_id || retry > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (table->page_id != request_id)
        return CUI_BRIDGE_STALE_HANDLE;
    bridge_data_table_end_page(table, retry != 0);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_data_table_get_cell(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t row, uint32_t column, char *destination,
                                                 uint32_t capacity, uint32_t *required_capacity) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATA_TABLE)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_data_table_owned *table = node->data_table;
    if (!table || row >= table->row_count || column >= table->column_count || !required_capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_str source = table->cells[(size_t)row * table->column_count + column];
    size_t required = source.length + 1;
    *required_capacity = (uint32_t)required;
    if (!destination || capacity < required)
        return CUI_BRIDGE_CAPACITY;
    memcpy(destination, source.data, required);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_data_table_get_state(cui_bridge_app *app, cui_bridge_node handle,
                                                  uint32_t *row, uint32_t *column,
                                                  uint32_t *sort_column, uint32_t *sort_direction) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATA_TABLE)
        return CUI_BRIDGE_INVALID_STATE;
    if (!row || !column || !sort_column || !sort_direction)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const cui_table_state *state = node->data_table ? &node->data_table->state : NULL;
    *row = state ? (uint32_t)state->row : 0;
    *column = state ? (uint32_t)state->column : 0;
    *sort_column = state ? (uint32_t)state->sort_column : 0;
    *sort_direction = state ? (uint32_t)state->sort : 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_data_table_set_selection_mode(cui_bridge_app *app,
                                                           cui_bridge_node handle, uint32_t mode) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATA_TABLE)
        return CUI_BRIDGE_INVALID_STATE;
    if (mode > CUI_TABLE_SELECT_CELL)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->table_selection_mode = mode;
    bridge_data_table_clear_selection(node);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_data_table_cell_bounds(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t row, uint32_t column,
                                                    cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATA_TABLE)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_data_table_owned *table = node->data_table;
    if (!table || row >= table->row_count || column >= table->column_count || !out_bounds)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_rect rect =
        cui_bounds(app->ui, cui_table_cell_id(node->id, table->rows[row].key, column + 1));
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return rect.w > 0 && rect.h > 0 ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_data_table_header_bounds(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t column,
                                                      cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATA_TABLE)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_data_table_owned *table = node->data_table;
    if (!table || column >= table->column_count || !out_bounds)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_rect rect = cui_bounds(app->ui, cui_table_header_id(node->id, column + 1));
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return rect.w > 0 && rect.h > 0 ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}

cui_bridge_status cui_bridge_data_table_row_header_bounds_v1(cui_bridge_app *app,
                                                             cui_bridge_node handle,
                                                             uint32_t row_key,
                                                             cui_bridge_rect *out_bounds) {
    bridge_data_table_owned *table;
    cui_bridge_status status = bridge_valid_data_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    size_t row;
    if (!out_bounds || !row_key || !cui_table_row_index(table->model, row_key, &row))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_id id = cui_table_row_header_id(bridge_node(app, handle)->id, row_key);
    cui_rect rect;
    if (table->row_header_width <= 0 || !cui_core_completed_box_bounds(app->ui, id, &rect) ||
        rect.w <= 0 || rect.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_command_item_bounds(cui_bridge_app *app, cui_bridge_node command,
                                                 cui_bridge_node item,
                                                 cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node, *child;
    cui_bridge_status status = bridge_valid_node(app, command, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_COMMAND)
        return CUI_BRIDGE_INVALID_STATE;
    status = bridge_valid_node(app, item, &child);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_bounds || !bridge_is_selected_item(app, node, item.slot))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->command_groups) {
        cui_rect rect;
        if (!cui_core_completed_box_bounds(app->ui, child->id, &rect) || rect.w <= 0 || rect.h <= 0)
            return CUI_BRIDGE_INVALID_STATE;
        *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
        return CUI_BRIDGE_OK;
    }
    uint32_t index = 0;
    for (uint32_t current = node->first_child; current;
         current = app->nodes[current].next_sibling, index++)
        if (current == item.slot) {
            cui_rect rect =
                cui_bounds(app->ui, cui_command_row_id(node->id, (cui_command_index){0, index}));
            *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
            return rect.w > 0 && rect.h > 0 ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
        }
    return CUI_BRIDGE_INVALID_ARGUMENT;
}
enum { BRIDGE_VIRTUAL_CAPACITY = 64, BRIDGE_VIRTUAL_DEFAULT_EXTENT = 32 };

static float *bridge_virtual_offset(cui_bridge_node_record *node) {
    return node->virtual_horizontal ? &node->virtual_state.scroll.x : &node->virtual_state.scroll.y;
}

cui_bridge_status cui_bridge_virtual_list_set_axis_v1(cui_bridge_app *app, cui_bridge_node list,
                                                      uint32_t axis) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, list, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_VIRTUAL_LIST)
        return CUI_BRIDGE_INVALID_STATE;
    if (axis != CUI_BRIDGE_VIRTUAL_LIST_VERTICAL && axis != CUI_BRIDGE_VIRTUAL_LIST_HORIZONTAL)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bool horizontal = axis == CUI_BRIDGE_VIRTUAL_LIST_HORIZONTAL;
    if (node->virtual_horizontal != horizontal) {
        float offset = *bridge_virtual_offset(node);
        node->virtual_state.scroll = (cui_scroll_state){0};
        node->virtual_horizontal = horizontal;
        *bridge_virtual_offset(node) = offset;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

_Static_assert(sizeof(cui_bridge_virtual_list_row_v1) == 12 &&
                   offsetof(cui_bridge_virtual_list_row_v1, extent) == 8,
               "VirtualList row V1 layout");

cui_bridge_status cui_bridge_virtual_list_set_rows_v1(cui_bridge_app *app, cui_bridge_node list,
                                                      uint32_t row_size,
                                                      const cui_bridge_virtual_list_row_v1 *rows,
                                                      uint32_t count) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, list, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_VIRTUAL_LIST)
        return CUI_BRIDGE_INVALID_STATE;
    if (row_size != sizeof *rows || (count && !rows))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (count > BRIDGE_VIRTUAL_CAPACITY)
        return CUI_BRIDGE_CAPACITY;
    uint32_t current_count = 0;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
        ++current_count;
    if (current_count != count)
        return CUI_BRIDGE_INVALID_ARGUMENT;

    cui_bridge_virtual_list_row_v1 proposed[BRIDGE_VIRTUAL_CAPACITY];
    if (count)
        memcpy(proposed, rows, count * sizeof *rows);
    for (uint32_t i = 0; i < count; ++i) {
        const cui_bridge_virtual_list_row_v1 *row = &proposed[i];
        const cui_bridge_node_record *item = bridge_node(app, row->item);
        if (!item)
            return CUI_BRIDGE_STALE_HANDLE;
        if (item->kind != CUI_BRIDGE_ITEM || item->parent != list.slot ||
            (row->extent != 0 && !(row->extent >= 1 && row->extent <= 4096)))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        for (uint32_t j = 0; j < i; ++j)
            if (proposed[j].item.slot == row->item.slot)
                return CUI_BRIDGE_INVALID_ARGUMENT;
    }

    node->first_child = count ? proposed[0].item.slot : 0;
    node->last_child = count ? proposed[count - 1].item.slot : 0;
    for (uint32_t i = 0; i < count; ++i) {
        cui_bridge_node_record *item = &app->nodes[proposed[i].item.slot];
        item->next_sibling = i + 1 < count ? proposed[i + 1].item.slot : 0;
        item->virtual_extent = proposed[i].extent;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_virtual_list_preserve_anchor_v1(cui_bridge_app *app,
                                                             cui_bridge_node list,
                                                             uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, list, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_VIRTUAL_LIST)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->virtual_keep_anchor = enabled != 0;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_virtual_list_item_bounds(cui_bridge_app *app, cui_bridge_node list,
                                                      cui_bridge_node item,
                                                      cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node, *child;
    cui_bridge_status status = bridge_valid_node(app, list, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_VIRTUAL_LIST)
        return CUI_BRIDGE_INVALID_STATE;
    status = bridge_valid_node(app, item, &child);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_bounds || child->parent != list.slot)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_rect rect = cui_bounds(app->ui, cui_virtual_item_id(node->id, child->id));
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return rect.w > 0 && rect.h > 0 ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}
cui_bridge_status cui_bridge_plot_set_points(cui_bridge_app *app, cui_bridge_node handle,
                                             const cui_bridge_plot_point *points, uint32_t count) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_PLOT)
        return CUI_BRIDGE_INVALID_STATE;
    if (count > BRIDGE_PLOT_POINT_LIMIT || (count && !points))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_plot_sample *samples = count ? calloc(count, sizeof *samples) : NULL;
    if (count && !samples)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    bool changed = node->plot_viewport && count != node->plot_count;
    for (uint32_t i = 0; i < count; i++) {
        if (!isfinite(points[i].x) || !isfinite(points[i].y) || fabs(points[i].x) > 16384 ||
            fabs(points[i].y) > 16384) {
            free(samples);
            return CUI_BRIDGE_INVALID_ARGUMENT;
        }
        samples[i] = (cui_plot_sample){.x = points[i].x, .y1 = points[i].y, .defined = true};
        if (node->plot_viewport && !changed &&
            (node->plot_samples[i].x != points[i].x || node->plot_samples[i].y1 != points[i].y))
            changed = true;
    }
    free(node->plot_samples);
    node->plot_samples = samples;
    node->plot_count = count;
    if (node->plot_viewport) {
        if (changed) {
            node->plot_viewport->point_index = 0;
            node->plot_viewport->point_frame = 0;
        }
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_plot_get_point(cui_bridge_app *app, cui_bridge_node handle,
                                            uint32_t index, cui_bridge_plot_point *out_point) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_PLOT)
        return CUI_BRIDGE_INVALID_STATE;
    if (index >= node->plot_count || !out_point)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out_point = (cui_bridge_plot_point){node->plot_samples[index].x, node->plot_samples[index].y1};
    return CUI_BRIDGE_OK;
}
static cui_size bridge_plot_extent(const cui_bridge_node_record *node) {
    return (cui_size){node->visual_width > 0 ? node->visual_width : 320,
                      node->visual_height > 0 ? node->visual_height : 200};
}

static cui_id bridge_plot_shell_id(cui_id id) {
    return id ^ UINT64_C(0xcda54efcb29a4c51);
}

static cui_rect bridge_plot_area(cui_size total, const cui_bridge_plot_axes_v1 *axes) {
    float x_gutter = axes->x_flags & CUI_BRIDGE_PLOT_AXIS_LABELS_V1
                         ? fminf(axes->x_gutter ? axes->x_gutter : 24, total.height / 2)
                         : 0;
    float y_gutter = axes->y_flags & CUI_BRIDGE_PLOT_AXIS_LABELS_V1
                         ? fminf(axes->y_gutter ? axes->y_gutter : 48, total.width / 2)
                         : 0;
    return (cui_rect){axes->y_at_right ? 0 : y_gutter, axes->x_at_top ? x_gutter : 0,
                      total.width - y_gutter, total.height - x_gutter};
}

static cui_size bridge_plot_data_extent(const cui_bridge_node_record *node) {
    cui_rect area = bridge_plot_area(bridge_plot_extent(node), &node->plot_viewport->axes);
    return (cui_size){area.w, area.h};
}

static void bridge_plot_scale_range(cui_plot_scale *scale, double extent) {
    bool reversed = scale->range_start > scale->range_end;
    scale->range_start = reversed ? extent : 0;
    scale->range_end = reversed ? 0 : extent;
}

static void bridge_plot_ranges(cui_plot_viewport *viewport, cui_size extent) {
    bridge_plot_scale_range(&viewport->x, extent.width);
    bridge_plot_scale_range(&viewport->y, extent.height);
}

static cui_plot_scale bridge_plot_axis(cui_bridge_plot_axis_v1 axis) {
    return (cui_plot_scale){.kind = axis.kind,
                            .domain_min = axis.minimum,
                            .domain_max = axis.maximum,
                            .range_start = axis.reversed ? 1 : 0,
                            .range_end = axis.reversed ? 0 : 1};
}

static cui_bridge_status bridge_plot_configured_node(cui_bridge_app *app, cui_bridge_node handle,
                                                     cui_bridge_node_record **node) {
    cui_bridge_status status = bridge_valid_node(app, handle, node);
    if (status != CUI_BRIDGE_OK)
        return status;
    return (*node)->kind == CUI_BRIDGE_PLOT && (*node)->plot_viewport ? CUI_BRIDGE_OK
                                                                      : CUI_BRIDGE_INVALID_STATE;
}

cui_bridge_status cui_bridge_plot_configure_viewport_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                        const cui_bridge_plot_viewport_v1 *config) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_PLOT)
        return CUI_BRIDGE_INVALID_STATE;
    if (!config) {
        if (node->plot_viewport) {
            bridge_plot_free_viewport(node->plot_viewport);
            node->plot_viewport = NULL;
            cui_invalidate(app->ui);
        }
        return CUI_BRIDGE_OK;
    }
    if (config->struct_size != sizeof *config || config->schema_version != 1 ||
        (config->touch_policy != CUI_PLOT_TOUCH_CAPTURE &&
         config->touch_policy != CUI_PLOT_TOUCH_YIELD_VERTICAL))
        return CUI_BRIDGE_INVALID_ARGUMENT;

    bridge_plot_viewport_owned next = {.navigation = config->navigation,
                                       .touch_policy = config->touch_policy};
    if (cui_plot_viewport_init(&next.viewport, bridge_plot_axis(config->x),
                               bridge_plot_axis(config->y)) != CUI_PLOT_OK)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_plot_viewport_options limits = config->navigation;
    limits.enabled = true;
    limits.disabled = false;
    if (cui_plot_viewport_transform(&next.viewport, limits, 0, 0, 1, (cui_plot_point){.5, .5}) !=
        CUI_PLOT_OK)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    next.viewport.initial_x = next.viewport.x;
    next.viewport.initial_y = next.viewport.y;
    if (node->plot_viewport) {
        next.axes = node->plot_viewport->axes;
        next.authored_ticks[CUI_BRIDGE_PLOT_X_AXIS_V1] =
            node->plot_viewport->authored_ticks[CUI_BRIDGE_PLOT_X_AXIS_V1];
        next.authored_ticks[CUI_BRIDGE_PLOT_Y_AXIS_V1] =
            node->plot_viewport->authored_ticks[CUI_BRIDGE_PLOT_Y_AXIS_V1];
        next.picking = node->plot_viewport->picking;
        next.point_navigation = node->plot_viewport->point_navigation;
        next.point_index = node->plot_viewport->point_index;
        next.hover_radius = node->plot_viewport->hover_radius;
        if (next.picking)
            next.picking->frame = 0;
    } else {
        node->plot_viewport = malloc(sizeof *node->plot_viewport);
        if (!node->plot_viewport)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *node->plot_viewport = next;
    bridge_plot_ranges(&node->plot_viewport->viewport, bridge_plot_data_extent(node));
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static bool bridge_plot_axes_valid(const cui_bridge_plot_axes_v1 *axes) {
    const uint32_t allowed = CUI_BRIDGE_PLOT_AXIS_LINE_V1 | CUI_BRIDGE_PLOT_AXIS_LABELS_V1 |
                             CUI_BRIDGE_PLOT_AXIS_GRID_V1;
    return axes->struct_size == sizeof *axes && axes->schema_version == 1 &&
           !((axes->x_flags | axes->y_flags) & ~allowed) && axes->x_ticks != 1 &&
           axes->x_ticks <= BRIDGE_PLOT_AXIS_TICKS && axes->y_ticks != 1 &&
           axes->y_ticks <= BRIDGE_PLOT_AXIS_TICKS && isfinite(axes->x_gutter) &&
           axes->x_gutter >= 0 && axes->x_gutter <= 1024 && isfinite(axes->y_gutter) &&
           axes->y_gutter >= 0 && axes->y_gutter <= 1024 && isfinite(axes->label_size) &&
           axes->label_size >= 0 && axes->label_size <= 64;
}

cui_bridge_status cui_bridge_plot_configure_axes_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    const cui_bridge_plot_axes_v1 *axes) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_plot_configured_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (axes && !bridge_plot_axes_valid(axes))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->plot_viewport->axes = axes ? *axes : (cui_bridge_plot_axes_v1){0};
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_plot_set_axis_ticks_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t axis,
                                                    const cui_bridge_plot_axis_tick_v1 *ticks,
                                                    uint32_t count) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_plot_configured_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (axis > CUI_BRIDGE_PLOT_Y_AXIS_V1 || (count && !ticks))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (count > CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1)
        return CUI_BRIDGE_CAPACITY;

    bridge_plot_owned_ticks *next = NULL;
    if (count) {
        next = malloc(sizeof *next + (size_t)count * sizeof next->items[0]);
        if (!next)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        next->count = count;
        for (uint32_t i = 0; i < count; i++) {
            const cui_bridge_plot_axis_tick_v1 *tick = &ticks[i];
            if (!isfinite(tick->value) || (i && tick->value <= ticks[i - 1].value)) {
                status = CUI_BRIDGE_INVALID_ARGUMENT;
                break;
            }
            bridge_plot_owned_tick *copied = &next->items[i];
            copied->value = tick->value;
            copied->numeric_label = !tick->label_utf8;
            if (tick->label_utf8) {
                size_t length;
                status = bridge_utf8_limit(tick->label_utf8,
                                           CUI_BRIDGE_PLOT_MAX_AXIS_LABEL_BYTES_V1, &length);
                if (status != CUI_BRIDGE_OK)
                    break;
                if (memchr(tick->label_utf8, '\n', length) ||
                    memchr(tick->label_utf8, '\r', length)) {
                    status = CUI_BRIDGE_INVALID_ARGUMENT;
                    break;
                }
                memcpy(copied->label, tick->label_utf8, length + 1);
            }
        }
        if (status != CUI_BRIDGE_OK) {
            free(next);
            return status;
        }
    }

    bridge_plot_owned_ticks **active = &node->plot_viewport->authored_ticks[axis];
    if (*active || next) {
        free(*active);
        *active = next;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_plot_get_viewport_bounds_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle,
                                                         cui_bridge_rect *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_plot_configured_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_rect bounds;
    if (!app->last_paint_frame || node->plot_viewport->bounds_frame != app->last_paint_frame ||
        !cui_core_completed_box_bounds(app->ui, node->id, &bounds) ||
        !(bounds.w > 0 && bounds.h > 0))
        return CUI_BRIDGE_INVALID_STATE;
    *out = (cui_bridge_rect){bounds.x, bounds.y, bounds.w, bounds.h};
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_plot_get_scales_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                cui_bridge_plot_scales_v1 *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_plot_configured_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_plot_viewport viewport = node->plot_viewport->viewport;
    bridge_plot_ranges(&viewport, bridge_plot_data_extent(node));
    *out = (cui_bridge_plot_scales_v1){viewport.x, viewport.y};
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_plot_transform_viewport_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                        double dx, double dy, double factor,
                                                        cui_plot_point anchor) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_plot_configured_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!isfinite(anchor.x) || !isfinite(anchor.y) || anchor.x < 0 || anchor.x > 1 ||
        anchor.y < 0 || anchor.y > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_plot_viewport_owned *owned = node->plot_viewport;
    cui_size size = bridge_plot_data_extent(node);
    cui_plot_viewport next = owned->viewport;
    bridge_plot_ranges(&next, size);
    anchor.x *= size.width;
    anchor.y *= size.height;
    if (cui_plot_viewport_transform(&next, owned->navigation, dx, dy, factor, anchor) !=
        CUI_PLOT_OK)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    owned->viewport = next;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_plot_reset_viewport_v1(cui_bridge_app *app, cui_bridge_node handle) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_plot_configured_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_plot_viewport_owned *owned = node->plot_viewport;
    if (cui_plot_viewport_reset(&owned->viewport) != CUI_PLOT_OK)
        return CUI_BRIDGE_INVALID_STATE;
    owned->input_frame = 0;
    if (owned->picking)
        owned->picking->frame = 0;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_plot_set_point_navigation_v1(cui_bridge_app *app,
                                                          cui_bridge_node handle,
                                                          uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_plot_configured_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_plot_viewport_owned *owned = node->plot_viewport;
    if (owned->point_navigation != (enabled != 0)) {
        owned->point_navigation = enabled != 0;
        owned->point_frame = 0;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

static bool bridge_plot_radius_valid(float radius) {
    return isfinite(radius) && radius >= 0 && radius <= 32;
}

cui_bridge_status cui_bridge_plot_set_hover_radius_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      float radius) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_plot_configured_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!bridge_plot_radius_valid(radius))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->plot_viewport->hover_radius != radius) {
        node->plot_viewport->hover_radius = radius;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_plot_capture_activation_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                        float radius) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_plot_configured_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!bridge_plot_radius_valid(radius))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_plot_viewport_owned *owned = node->plot_viewport;
    if (!radius) {
        if (!owned->picking)
            return CUI_BRIDGE_OK;
        free(owned->picking);
        owned->picking = NULL;
    } else {
        if (!owned->picking) {
            owned->picking = calloc(1, sizeof *owned->picking);
            if (!owned->picking)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        if (owned->picking->radius == radius)
            return CUI_BRIDGE_OK;
        owned->picking->radius = radius;
        owned->picking->frame = 0;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_set_text_view_format(cui_bridge_app *app, cui_bridge_node handle,
                                                  uint32_t format) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TEXT_VIEW)
        return CUI_BRIDGE_INVALID_STATE;
    if (format > CUI_TEXT_VIEW_PLAIN)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!node->text_view) {
        node->text_view = bridge_text_view_create();
        if (!node->text_view)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    cui_text_view_state *state = &node->text_view->state;
    cui_text_view_format old = state->format;
    state->format = (cui_text_view_format)format;
    cui_text_view_error result = bridge_text_view_document(node, cui_string(node->text));
    if (result != CUI_TEXT_VIEW_OK) {
        state->format = old;
        return result == CUI_TEXT_VIEW_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_INVALID_ARGUMENT;
    }
    if (node->settings_description_content || node->in_command_slot)
        cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_detail_text(cui_bridge_app *app, cui_bridge_node handle,
                                             const char *text_utf8) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    for (uint32_t ancestor = node->parent; ancestor; ancestor = app->nodes[ancestor].parent)
        if ((app->nodes[ancestor].kind == CUI_BRIDGE_QUESTIONNAIRE &&
             app->nodes[ancestor].questionnaire &&
             app->nodes[ancestor].questionnaire->state.initialized) ||
            (app->nodes[ancestor].kind == CUI_BRIDGE_SETTINGS && app->nodes[ancestor].settings &&
             app->nodes[ancestor].settings->initialized && !node->settings_description_content))
            return CUI_BRIDGE_INVALID_STATE;
    if (node->kind != CUI_BRIDGE_ALERT && node->kind != CUI_BRIDGE_SELECT &&
        node->kind != CUI_BRIDGE_COMBOBOX && node->kind != CUI_BRIDGE_DROPDOWN_BUTTON &&
        (node->kind < CUI_BRIDGE_DIALOG || node->kind > CUI_BRIDGE_POPOVER) &&
        node->kind != CUI_BRIDGE_EMPTY_VIEW && node->kind != CUI_BRIDGE_ITEM &&
        node->kind != CUI_BRIDGE_MESSAGE && node->kind != CUI_BRIDGE_ATTACHMENT &&
        node->kind != CUI_BRIDGE_INPUT_GROUP && node->kind != CUI_BRIDGE_NOTIFICATION &&
        node->kind != CUI_BRIDGE_EDITOR && node->kind != CUI_BRIDGE_INPUT &&
        node->kind != CUI_BRIDGE_TEXTAREA && node->kind != CUI_BRIDGE_NUMBER_INPUT &&
        !((node->kind == CUI_BRIDGE_CHECKBOX || node->kind == CUI_BRIDGE_SWITCH) &&
          bridge_direct_settings_field(app, node)))
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_NOTIFICATION && bridge_notification_entry(app, node->id))
        return CUI_BRIDGE_INVALID_STATE;
    if (node->attachment_config && !bridge_attachment_single_line(text_utf8))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    char *copy = NULL;
    status = bridge_copy(text_utf8, &copy);
    if (status != CUI_BRIDGE_OK)
        return status;
    free(node->detail);
    node->detail = copy;
    bridge_command_invalidate_model(app, node);
    if (bridge_data_table_choice(app, node) || bridge_in_message(node) || node->in_dock_toolbar ||
        node->settings_description_content == BRIDGE_SETTINGS_DESCRIPTION_LIVE)
        cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_visual_size(cui_bridge_app *app, cui_bridge_node handle,
                                             float width, float height) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_AVATAR && node->kind != CUI_BRIDGE_EMPTY_VIEW &&
        node->kind != CUI_BRIDGE_GROUP_BOX && node->kind != CUI_BRIDGE_SCROLLABLE &&
        node->kind != CUI_BRIDGE_SKELETON && node->kind != CUI_BRIDGE_MESSAGE &&
        node->kind != CUI_BRIDGE_ICON && node->kind != CUI_BRIDGE_ATTACHMENT &&
        node->kind != CUI_BRIDGE_IMAGE && node->kind != CUI_BRIDGE_TREE &&
        node->kind != CUI_BRIDGE_COLOR_PICKER && node->kind != CUI_BRIDGE_DATE_PICKER &&
        node->kind != CUI_BRIDGE_DATE_TIME_PICKER && node->kind != CUI_BRIDGE_FORM &&
        node->kind != CUI_BRIDGE_INPUT_GROUP && node->kind != CUI_BRIDGE_SPINNER &&
        node->kind != CUI_BRIDGE_MESSAGE_SCROLLER && node->kind != CUI_BRIDGE_CAROUSEL &&
        node->kind != CUI_BRIDGE_RESIZABLE && node->kind != CUI_BRIDGE_TEXT_VIEW &&
        node->kind != CUI_BRIDGE_EDITOR && node->kind != CUI_BRIDGE_CHART &&
        node->kind != CUI_BRIDGE_TABLE && node->kind != CUI_BRIDGE_DATA_TABLE &&
        node->kind != CUI_BRIDGE_PLOT && node->kind != CUI_BRIDGE_COMMAND &&
        node->kind != CUI_BRIDGE_VIRTUAL_LIST && node->kind != CUI_BRIDGE_SIDEBAR &&
        node->kind != CUI_BRIDGE_QUESTIONNAIRE && node->kind != CUI_BRIDGE_DOCK &&
        node->kind != CUI_BRIDGE_SETTINGS && node->kind != CUI_BRIDGE_COMBOBOX &&
        !bridge_dock_toolbar_choice(node))
        return CUI_BRIDGE_INVALID_STATE;
    bool fill_width = width == -1 && (node->kind == CUI_BRIDGE_COMMAND ||
                                      node->kind == CUI_BRIDGE_SETTINGS || node->dock);
    bool fill_height = height == -1 && node->dock;
    if (!isfinite(width) || !isfinite(height) || (width < 0 && !fill_width) ||
        (height < 0 && !fill_height) || width > 4096 || height > 4096 ||
        (node->kind == CUI_BRIDGE_CHART && (width > 512 || height > 512)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->kind == CUI_BRIDGE_SKELETON && bridge_skeleton_node(app, handle.slot))
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_SPINNER && bridge_spinner_node(app, handle.slot))
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_ICON && bridge_icon_node(app, handle.slot))
        return CUI_BRIDGE_INVALID_STATE;
    if ((node->kind == CUI_BRIDGE_COMMAND || node->kind == CUI_BRIDGE_SETTINGS ||
         node->kind == CUI_BRIDGE_COMBOBOX || node->kind == CUI_BRIDGE_SIDEBAR || node->dock ||
         node->plot_viewport || node->in_passive_item_content || node->in_dock_toolbar ||
         node->settings_description_content == BRIDGE_SETTINGS_DESCRIPTION_LIVE ||
         bridge_in_message(node)) &&
        (node->visual_width != width || node->visual_height != height)) {
        if (node->dock)
            node->dock->allocation.w = -1;
        if (node->in_dock_toolbar)
            bridge_dock_toolbar_relayout(node);
        cui_invalidate(app->ui);
    }
    node->visual_width = width;
    node->visual_height = height;
    return CUI_BRIDGE_OK;
}
_Static_assert(sizeof(cui_bridge_input_layout_v1) == 32 &&
                   offsetof(cui_bridge_input_layout_v1, width) == 8 &&
                   offsetof(cui_bridge_input_layout_v1, reserved) == 28,
               "Input layout V1 ABI");
static bool bridge_inside_settings(const cui_bridge_app *app, const cui_bridge_node_record *node) {
    if (node->settings_description_content == BRIDGE_SETTINGS_DESCRIPTION_LIVE)
        return false;
    for (uint32_t p = node->parent; p; p = app->nodes[p].parent)
        if (app->nodes[p].kind == CUI_BRIDGE_SETTINGS)
            return true;
    return false;
}

static cui_bridge_status bridge_input_node(cui_bridge_app *app, cui_bridge_node handle,
                                           cui_bridge_node_record **out) {
    cui_bridge_status status = bridge_valid_node(app, handle, out);
    if (status != CUI_BRIDGE_OK)
        return status;
    if ((*out)->kind != CUI_BRIDGE_INPUT)
        return CUI_BRIDGE_INVALID_STATE;
    if (bridge_inside_settings(app, *out))
        return CUI_BRIDGE_INVALID_STATE;
    return CUI_BRIDGE_OK;
}

_Static_assert(sizeof(cui_bridge_key_chord_v1) == 8 &&
                   offsetof(cui_bridge_key_chord_v1, modifiers) == 4,
               "Editing key chord V1 ABI");

static bool bridge_edit_shortcut_valid(cui_bridge_key_chord_v1 chord) {
    const uint32_t modifiers =
        CUI_BRIDGE_MOD_SHIFT | CUI_BRIDGE_MOD_CTRL | CUI_BRIDGE_MOD_ALT | CUI_BRIDGE_MOD_META;
    if ((chord.modifiers & ~modifiers) || chord.key < CUI_BRIDGE_KEY_LEFT ||
        chord.key > CUI_BRIDGE_KEY_PAGE_DOWN)
        return false;
    return chord.key < CUI_BRIDGE_KEY_A || chord.key > CUI_BRIDGE_KEY_V ||
           (chord.modifiers & (CUI_BRIDGE_MOD_CTRL | CUI_BRIDGE_MOD_META));
}

cui_bridge_status cui_bridge_set_suppressed_edit_keys_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle,
                                                         const cui_bridge_key_chord_v1 *keys,
                                                         uint32_t count) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_INPUT && node->kind != CUI_BRIDGE_TEXTAREA &&
        node->kind != CUI_BRIDGE_EDITOR && node->kind != CUI_BRIDGE_INPUT_GROUP &&
        node->kind != CUI_BRIDGE_NUMBER_INPUT)
        return CUI_BRIDGE_INVALID_STATE;
    if (bridge_inside_settings(app, node))
        return CUI_BRIDGE_INVALID_STATE;
    if (count > CUI_BRIDGE_MAX_SUPPRESSED_EDIT_KEYS_V1 || (count && !keys))
        return CUI_BRIDGE_INVALID_ARGUMENT;

    if (!count) {
        free(node->suppressed_edit_keys);
        node->suppressed_edit_keys = NULL;
        return CUI_BRIDGE_OK;
    }
    bridge_edit_shortcuts next = {0};
    for (uint32_t i = 0; i < count; ++i) {
        cui_bridge_key_chord_v1 chord = keys[i];
        if (!bridge_edit_shortcut_valid(chord))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        next.modifier_masks[chord.key] |= (uint16_t)(1u << chord.modifiers);
    }
    if (!node->suppressed_edit_keys) {
        node->suppressed_edit_keys = malloc(sizeof *node->suppressed_edit_keys);
        if (!node->suppressed_edit_keys)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *node->suppressed_edit_keys = next;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_input_set_submit_notifications_v1(cui_bridge_app *app,
                                                               cui_bridge_node field,
                                                               uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, field, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_INPUT && node->kind != CUI_BRIDGE_INPUT_GROUP)
        return CUI_BRIDGE_INVALID_STATE;
    if (bridge_inside_settings(app, node))
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->input_submit_notifications = enabled != 0;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_input_enable_password_v1(cui_bridge_app *app, cui_bridge_node field,
                                                      uint32_t purpose) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, field, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if ((node->kind != CUI_BRIDGE_INPUT && node->kind != CUI_BRIDGE_INPUT_GROUP) ||
        bridge_inside_settings(app, node))
        return CUI_BRIDGE_INVALID_STATE;
    if (purpose != CUI_BRIDGE_INPUT_CURRENT_PASSWORD_V1 &&
        purpose != CUI_BRIDGE_INPUT_NEW_PASSWORD_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_text_input_purpose content = purpose == CUI_BRIDGE_INPUT_CURRENT_PASSWORD_V1
                                         ? CUI_TEXT_INPUT_PURPOSE_PASSWORD
                                         : CUI_TEXT_INPUT_PURPOSE_NEW_PASSWORD;
    if (node->input_password_purpose == content)
        return CUI_BRIDGE_OK;
    if (node->input_password_purpose || node->input_used)
        return CUI_BRIDGE_INVALID_STATE;
    cui_edit *edit = cui_edit_create(
        (cui_edit_config){.buffer = node->edit_buffer, .capacity = BRIDGE_EDIT_TEXT_CAPACITY});
    if (!edit)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    cui_edit_destroy(node->edit);
    node->edit = edit;
    node->input_password_purpose = content;
    return CUI_BRIDGE_OK;
}

static bool bridge_input_layout_valid(const cui_bridge_input_layout_v1 *layout) {
    return layout->struct_size == sizeof *layout &&
           layout->schema_version == CUI_BRIDGE_INPUT_LAYOUT_V1 && !layout->reserved &&
           !(layout->flags & ~(uint32_t)CUI_BRIDGE_INPUT_READONLY_V1) &&
           layout->text_align <= CUI_BRIDGE_INPUT_ALIGN_END_V1 &&
           layout->design_size <= CUI_BRIDGE_SIZE_9XL &&
           (layout->width == -1 || (layout->width >= 0 && layout->width <= 4096)) &&
           layout->height >= 0 && layout->height <= 4096;
}

static bool bridge_input_ensure_presentation(cui_bridge_node_record *node) {
    if (!node->input_presentation)
        node->input_presentation = calloc(1, sizeof *node->input_presentation);
    return node->input_presentation != NULL;
}

static void bridge_input_release_empty_presentation(cui_bridge_node_record *node) {
    bridge_input_presentation *presentation = node->input_presentation;
    if (!presentation->layout.struct_size && !presentation->placeholder) {
        free(presentation);
        node->input_presentation = NULL;
    }
}

cui_bridge_status cui_bridge_input_configure_layout_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       const cui_bridge_input_layout_v1 *layout) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_input_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_size previous = node->input_presentation
                                  ? (cui_size){node->input_presentation->layout.width,
                                               node->input_presentation->layout.height}
                                  : (cui_size){0};
    const cui_bridge_design_size old_size = node->size;
    if (layout) {
        if (!bridge_input_layout_valid(layout))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!bridge_input_ensure_presentation(node))
            return CUI_BRIDGE_OUT_OF_MEMORY;
        node->input_presentation->layout = *layout;
        /* Both public size setters use the node's shared scalar. */
        node->input_presentation->layout.design_size = CUI_BRIDGE_SIZE_INHERIT;
    } else if (node->input_presentation) {
        node->input_presentation->layout = (cui_bridge_input_layout_v1){0};
        bridge_input_release_empty_presentation(node);
    }
    node->size = layout ? (cui_bridge_design_size)layout->design_size : CUI_BRIDGE_SIZE_INHERIT;
    if (node->in_dock_toolbar &&
        (previous.width != (layout ? layout->width : 0) ||
         previous.height != (layout ? layout->height : 0) || node->size != old_size))
        bridge_dock_toolbar_relayout(node);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_input_get_layout_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 cui_bridge_input_layout_v1 *layout) {
    if (!layout)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_input_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    const bridge_input_presentation *presentation = node->input_presentation;
    *layout = presentation && presentation->layout.struct_size
                  ? presentation->layout
                  : (cui_bridge_input_layout_v1){.struct_size = sizeof *layout,
                                                 .schema_version = CUI_BRIDGE_INPUT_LAYOUT_V1};
    layout->design_size = node->size;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_input_set_placeholder_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      const char *text_utf8) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_input_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!text_utf8)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    char *copy = NULL;
    if (text_utf8[0]) {
        size_t length;
        status = bridge_utf8_limit(text_utf8, 4096, &length);
        if (status != CUI_BRIDGE_OK)
            return status;
        copy = malloc(length + 1);
        if (!copy)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        memcpy(copy, text_utf8, length + 1);
        if (!bridge_input_ensure_presentation(node)) {
            free(copy);
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
    }
    if (node->input_presentation) {
        free(node->input_presentation->placeholder);
        node->input_presentation->placeholder = copy;
        bridge_input_release_empty_presentation(node);
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

static cui_input_options bridge_input_options(const cui_bridge_node_record *node) {
    cui_input_options options = {.disabled = node->disabled,
                                 .design_size = (cui_design_size)node->size,
                                 .masked = node->input_password_purpose != 0,
                                 .content_type = node->input_password_purpose};
    const bridge_input_presentation *presentation = node->input_presentation;
    if (presentation) {
        const cui_bridge_input_layout_v1 *layout = &presentation->layout;
        options.width = layout->width;
        options.height = layout->height;
        options.readonly = !!(layout->flags & CUI_BRIDGE_INPUT_READONLY_V1);
        options.text_align = (cui_align)layout->text_align;
        options.placeholder = cui_string(presentation->placeholder);
    }
    return options;
}

_Static_assert(sizeof(cui_bridge_textarea_layout_v1) == 32 &&
                   offsetof(cui_bridge_textarea_layout_v1, width) == 8 &&
                   offsetof(cui_bridge_textarea_layout_v1, flags) == 28,
               "Textarea layout V1 ABI");
static bool bridge_textarea_layout_valid(const cui_bridge_textarea_layout_v1 *layout) {
    const uint32_t flags = CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1 | CUI_BRIDGE_TEXTAREA_NO_WRAP_V1 |
                           CUI_BRIDGE_TEXTAREA_READONLY_V1 | CUI_BRIDGE_TEXTAREA_NO_INDENT_V1;
    return layout->struct_size == sizeof *layout &&
           layout->schema_version == CUI_BRIDGE_TEXTAREA_LAYOUT_V1 && !(layout->flags & ~flags) &&
           isfinite(layout->width) && layout->width <= 4096 &&
           (layout->width == -1 || layout->width >= 0) && isfinite(layout->height) &&
           layout->height >= 0 && layout->height <= 4096 && layout->rows <= 512 &&
           layout->min_rows <= 512 && layout->max_rows <= 512 &&
           (!layout->max_rows || layout->min_rows <= layout->max_rows);
}
cui_bridge_status
cui_bridge_textarea_configure_layout_v1(cui_bridge_app *app, cui_bridge_node handle,
                                        const cui_bridge_textarea_layout_v1 *layout) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TEXTAREA)
        return CUI_BRIDGE_INVALID_STATE;
    if (!layout) {
        free(node->textarea_layout);
        node->textarea_layout = NULL;
        return CUI_BRIDGE_OK;
    }
    if (!bridge_textarea_layout_valid(layout))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!node->textarea_layout) {
        node->textarea_layout = malloc(sizeof *layout);
        if (!node->textarea_layout)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *node->textarea_layout = *layout;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_textarea_get_layout_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    cui_bridge_textarea_layout_v1 *layout) {
    if (!layout)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TEXTAREA)
        return CUI_BRIDGE_INVALID_STATE;
    *layout =
        node->textarea_layout
            ? *node->textarea_layout
            : (cui_bridge_textarea_layout_v1){.struct_size = sizeof *layout,
                                              .schema_version = CUI_BRIDGE_TEXTAREA_LAYOUT_V1};
    return CUI_BRIDGE_OK;
}
static cui_textarea_options bridge_textarea_options(const cui_bridge_node_record *node) {
    cui_textarea_options options = {.disabled = node->disabled,
                                    .design_size = (cui_design_size)node->size,
                                    .rows = 3,
                                    .placeholder = cui_string(node->detail),
                                    .scrollbar_style = node->scrollbar_style};
    const cui_bridge_textarea_layout_v1 *layout = node->textarea_layout;
    if (layout) {
        options.width = layout->width;
        options.height = layout->height;
        options.rows = layout->rows ? layout->rows : 3;
        options.min_rows = layout->min_rows;
        options.max_rows = layout->max_rows;
        options.auto_grow = (layout->flags & CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1) != 0;
        options.no_wrap = (layout->flags & CUI_BRIDGE_TEXTAREA_NO_WRAP_V1) != 0;
        options.readonly = (layout->flags & CUI_BRIDGE_TEXTAREA_READONLY_V1) != 0;
        options.no_indent = (layout->flags & CUI_BRIDGE_TEXTAREA_NO_INDENT_V1) != 0;
    }
    return options;
}
cui_bridge_status cui_bridge_set_carousel_slide_basis_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle, float basis) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_ITEM || !node->parent ||
        app->nodes[node->parent].kind != CUI_BRIDGE_CAROUSEL)
        return CUI_BRIDGE_INVALID_STATE;
    if (!isfinite(basis) || basis < 0 || basis > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->carousel_fit || node->carousel_basis != basis) {
        free(node->carousel_fit);
        node->carousel_fit = NULL;
        node->carousel_basis = basis;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_carousel_slide_fit_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_ITEM || !node->parent ||
        app->nodes[node->parent].kind != CUI_BRIDGE_CAROUSEL)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if ((node->carousel_fit != NULL) == (enabled != 0))
        return CUI_BRIDGE_OK;
    if (enabled) {
        node->carousel_fit = calloc(1, sizeof(*node->carousel_fit));
        if (!node->carousel_fit)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        node->carousel_basis = 0;
    } else {
        free(node->carousel_fit);
        node->carousel_fit = NULL;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_carousel_axis_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  uint32_t axis) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CAROUSEL)
        return CUI_BRIDGE_INVALID_STATE;
    if (axis != CUI_BRIDGE_CAROUSEL_HORIZONTAL && axis != CUI_BRIDGE_CAROUSEL_VERTICAL)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->carousel_axis = axis;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_carousel_looping_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                     uint32_t looping) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CAROUSEL)
        return CUI_BRIDGE_INVALID_STATE;
    node->carousel_looping = looping != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_carousel_controls_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t mask) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CAROUSEL)
        return CUI_BRIDGE_INVALID_STATE;
    if (mask & ~(uint32_t)(CUI_BRIDGE_CAROUSEL_ARROWS_V1 | CUI_BRIDGE_CAROUSEL_PAGINATION_V1))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->carousel_controls = mask;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_carousel_control_sizes_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle, uint32_t arrows,
                                                           uint32_t pagination) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CAROUSEL)
        return CUI_BRIDGE_INVALID_STATE;
    if (arrows > CUI_BRIDGE_SIZE_9XL || pagination > CUI_BRIDGE_SIZE_9XL)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->carousel_arrow_size != arrows || node->carousel_marker_size != pagination) {
        node->carousel_arrow_size = arrows;
        node->carousel_marker_size = pagination;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}
static cui_bridge_node_record *
bridge_carousel_slot(cui_bridge_app *app, const cui_bridge_node_record *owner, uint32_t role) {
    for (uint32_t child = owner->first_child; child; child = app->nodes[child].next_sibling)
        if (app->nodes[child].carousel_slot_role == role)
            return &app->nodes[child];
    return NULL;
}
cui_bridge_status cui_bridge_carousel_slot_create_v1(cui_bridge_app *app, cui_bridge_node owner,
                                                     uint32_t role, const char *key,
                                                     cui_bridge_node *out_slot) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, owner, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_slot || role < CUI_BRIDGE_CAROUSEL_SLOT_PREVIOUS_V1 ||
        role > CUI_BRIDGE_CAROUSEL_SLOT_MARKER_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bool marker = role == CUI_BRIDGE_CAROUSEL_SLOT_MARKER_V1;
    if (marker ? !(node->kind == CUI_BRIDGE_ITEM && node->parent &&
                   app->nodes[node->parent].kind == CUI_BRIDGE_CAROUSEL)
               : node->kind != CUI_BRIDGE_CAROUSEL)
        return CUI_BRIDGE_INVALID_STATE;
    if (bridge_carousel_slot(app, node, role))
        return CUI_BRIDGE_INVALID_STATE;
    status = bridge_node_create(app, owner, CUI_BRIDGE_ROW, key, BRIDGE_CAROUSEL_SLOT_BASE + role,
                                out_slot);
    if (status == CUI_BRIDGE_OK)
        cui_invalidate(app->ui);
    return status;
}
static uint32_t bridge_carousel_slide_at_or_after(const cui_bridge_app *app, uint32_t child) {
    while (child && app->nodes[child].carousel_slot_role)
        child = app->nodes[child].next_sibling;
    return child;
}
_Static_assert(sizeof(cui_bridge_scrollbar_style_v1) == 48 &&
                   offsetof(cui_bridge_scrollbar_style_v1, thickness) == 16 &&
                   offsetof(cui_bridge_scrollbar_style_v1, track_rgba) == 44,
               "Scrollbar style V1 ABI");
_Static_assert((int)CUI_BRIDGE_SCROLLBAR_INHERIT_V1 == (int)CUI_SCROLLBAR_INHERIT &&
                   (int)CUI_BRIDGE_SCROLLBAR_VISIBLE_V1 == (int)CUI_SCROLLBAR_VISIBLE &&
                   (int)CUI_BRIDGE_SCROLLBAR_HIDDEN_V1 == (int)CUI_SCROLLBAR_HIDDEN &&
                   (int)CUI_BRIDGE_SCROLLBAR_AUTO_HIDE_V1 == (int)CUI_SCROLLBAR_AUTO_HIDE,
               "Scrollbar policies must match the shared scrollbar engine");

uint32_t cui_bridge_scrollbar_style_supported_v1(uint32_t kind) {
    switch (kind) {
    case CUI_BRIDGE_SCROLLABLE:
    case CUI_BRIDGE_SIDEBAR:
    case CUI_BRIDGE_VIRTUAL_LIST:
    case CUI_BRIDGE_TREE:
    case CUI_BRIDGE_DATA_TABLE:
    case CUI_BRIDGE_CAROUSEL:
    case CUI_BRIDGE_MESSAGE_SCROLLER:
    case CUI_BRIDGE_TEXTAREA:
    case CUI_BRIDGE_EDITOR:
    case CUI_BRIDGE_TEXT_VIEW:
    case CUI_BRIDGE_COMMAND:
    case CUI_BRIDGE_TABS:
    case CUI_BRIDGE_LIST:
    case CUI_BRIDGE_MENU:
    case CUI_BRIDGE_DROPDOWN_BUTTON:
    case CUI_BRIDGE_SELECT:
    case CUI_BRIDGE_COMBOBOX:
    case CUI_BRIDGE_DIALOG:
    case CUI_BRIDGE_ALERT_DIALOG:
    case CUI_BRIDGE_SHEET:
    case CUI_BRIDGE_POPOVER:
    case CUI_BRIDGE_DATE_PICKER:
    case CUI_BRIDGE_DATE_TIME_PICKER:
        return 1;
    default:
        return 0;
    }
}

static bool bridge_scrollbar_dimension(float size, float maximum) {
    return isfinite(size) && size >= 0 && size <= maximum;
}

cui_bridge_status cui_bridge_set_scrollbar_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    const cui_bridge_scrollbar_style_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!cui_bridge_scrollbar_style_supported_v1(node->kind))
        return CUI_BRIDGE_INVALID_STATE;
    if (!style) {
        if (node->scrollbar_style) {
            free(node->scrollbar_style);
            node->scrollbar_style = NULL;
            cui_invalidate(app->ui);
        }
        return CUI_BRIDGE_OK;
    }
    const uint32_t flags = CUI_BRIDGE_SCROLLBAR_NO_TRACK_V1 | CUI_BRIDGE_SCROLLBAR_THUMB_COLOR_V1 |
                           CUI_BRIDGE_SCROLLBAR_TRACK_COLOR_V1 | CUI_BRIDGE_SCROLLBAR_NO_FADE_V1 |
                           CUI_BRIDGE_SCROLLBAR_REDUCED_MOTION_V1;
    if (style->struct_size != sizeof *style || style->schema_version != 1 ||
        style->visibility > CUI_BRIDGE_SCROLLBAR_AUTO_HIDE_V1 || (style->flags & ~flags) ||
        !bridge_scrollbar_dimension(style->thickness, 4096) ||
        !bridge_scrollbar_dimension(style->min_thumb, 4096) ||
        !bridge_scrollbar_dimension(style->thumb_radius, 4096) ||
        !bridge_scrollbar_dimension(style->track_radius, 4096) ||
        !bridge_scrollbar_dimension(style->idle_seconds, 60) ||
        !bridge_scrollbar_dimension(style->fade_seconds, 5))
        return CUI_BRIDGE_INVALID_ARGUMENT;

    if (!node->scrollbar_style) {
        node->scrollbar_style = malloc(sizeof *node->scrollbar_style);
        if (!node->scrollbar_style)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *node->scrollbar_style = (cui_scrollbar_style){
        .visibility = (cui_scrollbar_visibility)style->visibility,
        .thickness = style->thickness,
        .min_thumb = style->min_thumb,
        .thumb_radius = style->thumb_radius,
        .track_radius = style->track_radius,
        .idle_seconds = style->idle_seconds,
        .fade_seconds = style->fade_seconds,
        .thumb_color = bridge_rgba_color(style->thumb_rgba),
        .track_color = bridge_rgba_color(style->track_rgba),
        .no_track = (style->flags & CUI_BRIDGE_SCROLLBAR_NO_TRACK_V1) != 0,
        .custom_thumb_color = (style->flags & CUI_BRIDGE_SCROLLBAR_THUMB_COLOR_V1) != 0,
        .custom_track_color = (style->flags & CUI_BRIDGE_SCROLLBAR_TRACK_COLOR_V1) != 0,
        .no_fade = (style->flags & CUI_BRIDGE_SCROLLBAR_NO_FADE_V1) != 0,
        .reduced_motion = (style->flags & CUI_BRIDGE_SCROLLBAR_REDUCED_MOTION_V1) != 0,
    };
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static bridge_tabs_owned *bridge_tabs_ensure(cui_bridge_node_record *node) {
    if (!node->tabs)
        node->tabs = calloc(1, sizeof *node->tabs);
    return node->tabs;
}

_Static_assert(sizeof(cui_bridge_tabs_layout_v1) == 16 &&
                   offsetof(cui_bridge_tabs_layout_v1, extent) == 12,
               "Tabs layout V1 ABI");
cui_bridge_status cui_bridge_tabs_set_layout_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                const cui_bridge_tabs_layout_v1 *layout) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TABS)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_tabs_owned *tabs = node->tabs;
    if (!layout) {
        if (tabs && tabs->layout.extent > 0) {
            cui_overlay_close(app->ui, &tabs->overflow.menu.overlay);
            if (tabs->drag_enabled || tabs->keyboard_reorder) {
                *tabs = (bridge_tabs_owned){.drag_enabled = tabs->drag_enabled,
                                            .keyboard_reorder = tabs->keyboard_reorder};
            } else {
                free(tabs);
                node->tabs = NULL;
            }
            cui_invalidate(app->ui);
        }
        return CUI_BRIDGE_OK;
    }
    const uint32_t valid_flags = CUI_BRIDGE_TABS_VERTICAL_V1 |
                                 CUI_BRIDGE_TABS_MANUAL_ACTIVATION_V1 |
                                 CUI_BRIDGE_TABS_OVERFLOW_MENU_V1;
    if (layout->struct_size != sizeof *layout || layout->schema_version != 1 ||
        (layout->flags & ~valid_flags) || !isfinite(layout->extent) || layout->extent <= 0 ||
        layout->extent > 16384)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (tabs && tabs->layout.flags == layout->flags && tabs->layout.extent == layout->extent)
        return CUI_BRIDGE_OK;
    tabs = bridge_tabs_ensure(node);
    if (!tabs)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    if (tabs->layout.extent <= 0)
        cui_tab_overflow_init(&tabs->overflow, node->id ^ UINT64_C(0xa7ce928dbe05f1c3),
                              node->id ^ UINT64_C(0x4b3fdc93d8fc865e), NULL,
                              BRIDGE_GROUP_MAX_ITEMS);
    tabs->drag = (cui_tab_drag_state){0};
    if ((tabs->layout.flags ^ layout->flags) & CUI_BRIDGE_TABS_VERTICAL_V1)
        tabs->scroll = (cui_tab_scroll_state){0};
    else if (tabs->layout.extent != layout->extent)
        tabs->scroll.last_selected = 0;
    if (!(layout->flags & CUI_BRIDGE_TABS_OVERFLOW_MENU_V1))
        cui_overlay_close(app->ui, &tabs->overflow.menu.overlay);
    tabs->layout = *layout;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_tabs_set_reorder(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t enabled, bool keyboard) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TABS)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_tabs_owned *tabs = node->tabs;
    if ((tabs && (keyboard ? tabs->keyboard_reorder : tabs->drag_enabled)) == (enabled != 0))
        return CUI_BRIDGE_OK;

    if (enabled) {
        tabs = bridge_tabs_ensure(node);
        if (!tabs)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    if (keyboard) {
        tabs->keyboard_reorder = enabled != 0;
    } else {
        tabs->drag = (cui_tab_drag_state){0};
        tabs->drag_enabled = enabled != 0;
    }
    if (!tabs->drag_enabled && !tabs->keyboard_reorder && tabs->layout.extent <= 0) {
        free(tabs);
        node->tabs = NULL;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_tabs_set_drag_reorder_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t enabled) {
    return bridge_tabs_set_reorder(app, handle, enabled, false);
}

cui_bridge_status cui_bridge_tabs_set_keyboard_reorder_v1(cui_bridge_app *app,
                                                          cui_bridge_node handle,
                                                          uint32_t enabled) {
    return bridge_tabs_set_reorder(app, handle, enabled, true);
}

cui_bridge_status cui_bridge_tabs_move_before_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 cui_bridge_node moved, cui_bridge_node before) {
    cui_bridge_node_record *tabs;
    cui_bridge_status status = bridge_valid_node(app, handle, &tabs);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (tabs->kind != CUI_BRIDGE_TABS)
        return CUI_BRIDGE_INVALID_STATE;
    cui_bridge_node_record *item = bridge_node(app, moved);
    bool append = !before.slot && !before.generation;
    const cui_bridge_node_record *next = append ? NULL : bridge_node(app, before);
    if (!item || (!append && !next))
        return CUI_BRIDGE_STALE_HANDLE;
    if (item->kind != CUI_BRIDGE_ITEM || item->parent != handle.slot ||
        (next && (next->kind != CUI_BRIDGE_ITEM || next->parent != handle.slot)))
        return CUI_BRIDGE_INVALID_STATE;
    if (item == next || item->next_sibling == before.slot)
        return CUI_BRIDGE_OK;

    uint32_t *link = &tabs->first_child;
    while (*link != moved.slot)
        link = &app->nodes[*link].next_sibling;
    *link = item->next_sibling;
    link = &tabs->first_child;
    while (*link != before.slot)
        link = &app->nodes[*link].next_sibling;
    item->next_sibling = *link;
    *link = moved.slot;

    for (uint32_t slot = tabs->first_child; slot; slot = app->nodes[slot].next_sibling)
        tabs->last_child = slot;
    if (tabs->tabs) {
        tabs->tabs->drag = (cui_tab_drag_state){0};
        if (tabs->value == moved.slot || cui_focused(app->ui) == item->id)
            tabs->tabs->scroll.reveal_id = item->id;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_list_set_visible_rows_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t rows) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_LIST)
        return CUI_BRIDGE_INVALID_STATE;
    if (rows > BRIDGE_GROUP_MAX_ITEMS)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->list_visible_rows != rows) {
        node->list_visible_rows = rows;
        node->list_state.scroll_remainder = 0;
        if (!rows)
            node->list_state.first_visible = 0;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_scrollable_set_axes_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t axes) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_SCROLLABLE)
        return CUI_BRIDGE_INVALID_STATE;
    const uint32_t known = CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1 | CUI_BRIDGE_SCROLLABLE_VERTICAL_V1;
    if (axes & ~known)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->scroll_axes == axes)
        return CUI_BRIDGE_OK;
    node->scroll_axes = (uint8_t)axes;
    node->scroll_state.dragging_x = node->scroll_state.dragging_y = false;
    if (!(axes & CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1))
        node->scroll_state.x = 0;
    if (axes && !(axes & CUI_BRIDGE_SCROLLABLE_VERTICAL_V1))
        node->value = node->scroll_state.y = 0;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_set_scroll_extent(cui_bridge_app *app, cui_bridge_node handle,
                                               float width, float height) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_SCROLLABLE)
        return CUI_BRIDGE_INVALID_STATE;
    const float width_limit =
        node->scroll_axes & CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1 ? 65536 : 32768;
    if (!isfinite(width) || !isfinite(height) || width < 0 || height < 0 || width > width_limit ||
        height > 32768)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->content_width = width;
    node->content_height = height;
    if (node->scroll_axes & CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1)
        cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_notification_set_auto_hide_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle,
                                                           uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_NOTIFICATION)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->notification_auto_hide = enabled != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_notification_set_close_activation_v1(cui_bridge_app *app,
                                                                  cui_bridge_node handle,
                                                                  uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_NOTIFICATION)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->notification_close_activation = enabled != 0;
    return CUI_BRIDGE_OK;
}

_Static_assert(sizeof(cui_bridge_notification_card_style_v1) == 48 &&
                   offsetof(cui_bridge_notification_card_style_v1, fill_rgba) == 16 &&
                   offsetof(cui_bridge_notification_card_style_v1, top_left) == 32,
               "Notification card style V1 layout");

uint32_t cui_bridge_notification_card_style_v1_size(void) {
    return sizeof(cui_bridge_notification_card_style_v1);
}

static bool bridge_notification_corners_valid(float top_left, float top_right, float bottom_left,
                                              float bottom_right) {
    const float corners[] = {top_left, top_right, bottom_left, bottom_right};
    for (size_t i = 0; i < sizeof corners / sizeof corners[0]; ++i)
        if (!isfinite(corners[i]) || corners[i] < 0 || corners[i] > 16384)
            return false;
    return true;
}

static bool bridge_notification_card_style_valid(const cui_bridge_notification_card_style_v1 *s) {
    const uint32_t allowed =
        CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1 | CUI_BRIDGE_NOTIFICATION_CARD_BORDER_COLOR_V1 |
        CUI_BRIDGE_NOTIFICATION_CARD_BORDER_WIDTH_V1 | CUI_BRIDGE_NOTIFICATION_CARD_CORNERS_V1;
    if (s->struct_size != sizeof *s || s->schema_version != 1 || (s->fields & ~allowed) ||
        s->reserved || s->reserved_tail ||
        ((s->fields & CUI_BRIDGE_NOTIFICATION_CARD_BORDER_WIDTH_V1) && s->border_width > 4096))
        return false;
    return !(s->fields & CUI_BRIDGE_NOTIFICATION_CARD_CORNERS_V1) ||
           bridge_notification_corners_valid(s->top_left, s->top_right, s->bottom_left,
                                             s->bottom_right);
}

cui_bridge_status
cui_bridge_notification_set_card_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                          uint32_t size,
                                          const cui_bridge_notification_card_style_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_NOTIFICATION || !bridge_target_tree(app, node))
        return CUI_BRIDGE_INVALID_STATE;
    if (size != (style ? sizeof *style : 0) ||
        (style && !bridge_notification_card_style_valid(style)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!style || !style->fields) {
        free(node->notification_card_style);
        node->notification_card_style = NULL;
        return CUI_BRIDGE_OK;
    }
    if (!node->notification_card_style) {
        node->notification_card_style = malloc(sizeof *style);
        if (!node->notification_card_style)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *node->notification_card_style = *style;
    return CUI_BRIDGE_OK;
}

_Static_assert(sizeof(cui_bridge_notification_close_style_v1) == 128 &&
                   offsetof(cui_bridge_notification_close_style_v1, fill_rgba) == 16 &&
                   offsetof(cui_bridge_notification_close_style_v1, top_left) == 48 &&
                   offsetof(cui_bridge_notification_close_style_v1, icon_key) == 64,
               "Notification Close style V1 layout");
_Static_assert((int)CUI_BRIDGE_CURSOR_HELP_V1 == (int)CUI_CURSOR_HELP &&
                   (int)CUI_BRIDGE_CURSOR_CROSSHAIR_V1 == (int)CUI_CURSOR_CROSSHAIR &&
                   (int)CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1 == (int)CUI_BUTTON_FOCUS_OUTER_RING,
               "Notification Close enum mapping");

cui_bridge_status cui_bridge_set_control_cursor_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                   uint32_t cursor) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_BUTTON && node->kind != CUI_BRIDGE_RADIO &&
        node->kind != CUI_BRIDGE_MESSAGE_SCROLLER && !bridge_binary_control_kind(node->kind) &&
        !(node->kind == CUI_BRIDGE_ITEM && node->parent &&
          app->nodes[node->parent].kind == CUI_BRIDGE_RADIO_GROUP))
        return CUI_BRIDGE_INVALID_STATE;
    if (cursor != CUI_BRIDGE_CURSOR_INHERIT_V1 && cursor > CUI_BRIDGE_CURSOR_HELP_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    uint8_t next = cursor == CUI_BRIDGE_CURSOR_INHERIT_V1 ? 0 : (uint8_t)(cursor + 1);
    if (node->control_cursor != next) {
        node->control_cursor = next;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}
static void bridge_apply_control_cursor(cui_context *ui, const cui_bridge_node_record *node) {
    if (node->control_cursor)
        (void)cui_set_cursor(ui, node->id, (cui_cursor)(node->control_cursor - 1));
}

uint32_t cui_bridge_notification_close_style_v1_size(void) {
    return sizeof(cui_bridge_notification_close_style_v1);
}

static bool bridge_notification_close_style_valid(const cui_bridge_notification_close_style_v1 *s) {
    const uint32_t allowed =
        CUI_BRIDGE_NOTIFICATION_CLOSE_FILL_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_HOVER_V1 |
        CUI_BRIDGE_NOTIFICATION_CLOSE_PRESSED_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_COLOR_V1 |
        CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_COLOR_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_CURSOR_V1 |
        CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_MODE_V1 | CUI_BRIDGE_NOTIFICATION_CLOSE_CORNERS_V1 |
        CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_V1;
    if (s->struct_size != sizeof *s || s->schema_version != 1 || (s->fields & ~allowed) ||
        s->reserved || s->reserved_tail ||
        ((s->fields & CUI_BRIDGE_NOTIFICATION_CLOSE_CURSOR_V1) &&
         s->cursor > CUI_BRIDGE_CURSOR_HELP_V1) ||
        ((s->fields & CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_MODE_V1) &&
         s->focus_mode > CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1))
        return false;
    if ((s->fields & CUI_BRIDGE_NOTIFICATION_CLOSE_CORNERS_V1) &&
        !bridge_notification_corners_valid(s->top_left, s->top_right, s->bottom_left,
                                           s->bottom_right))
        return false;
    if (s->fields & CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_V1) {
        size_t length;
        if (!memchr(s->icon_key, 0, sizeof s->icon_key) ||
            bridge_utf8_limit(s->icon_key, sizeof s->icon_key - 1, &length) != CUI_BRIDGE_OK ||
            !length || cui_icon_query((cui_str){s->icon_key, length}) != CUI_ICON_EMBEDDED)
            return false;
    }
    return true;
}

cui_bridge_status
cui_bridge_notification_set_close_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                           uint32_t size,
                                           const cui_bridge_notification_close_style_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_NOTIFICATION || !bridge_target_tree(app, node))
        return CUI_BRIDGE_INVALID_STATE;
    if (size != (style ? sizeof *style : 0) ||
        (style && !bridge_notification_close_style_valid(style)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!style || !style->fields) {
        free(node->notification_close_style);
        node->notification_close_style = NULL;
        return CUI_BRIDGE_OK;
    }
    if (!node->notification_close_style) {
        node->notification_close_style = malloc(sizeof *style);
        if (!node->notification_close_style)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *node->notification_close_style = *style;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_set_open(cui_bridge_app *app, cui_bridge_node handle, uint32_t open) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind == CUI_BRIDGE_SIDEBAR) {
        if (open > 1)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        node->checked = open == 0;
        cui_invalidate(app->ui);
        return CUI_BRIDGE_OK;
    }
    if (bridge_sidebar_item_owner(app, node)) {
        if (open > 1)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (node->checked != (open != 0)) {
            node->checked = open != 0;
            cui_invalidate(app->ui);
        }
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_NOTIFICATION) {
        if (open > 1)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!open) {
            if (bridge_notification_entry(app, node->id))
                (void)cui_notification_dismiss(
                    app->notifications, (cui_notification_id){1, node->id}, app->now_seconds);
            return CUI_BRIDGE_OK;
        }
        if (!app->notifications) {
            cui_notification_state *state = calloc(1, sizeof *state);
            size_t capacity = app->max_nodes < CUI_NOTIFICATION_MAX_ITEMS
                                  ? app->max_nodes
                                  : CUI_NOTIFICATION_MAX_ITEMS;
            cui_notification_entry *entries = calloc(capacity, sizeof *entries);
            if (!state || !entries) {
                free(state);
                free(entries);
                return CUI_BRIDGE_OUT_OF_MEMORY;
            }
            if (!cui_notification_init(state, entries, capacity,
                                       cui_notification_settings_default(),
                                       (cui_notification_host){0})) {
                free(state);
                free(entries);
                return CUI_BRIDGE_CORE_ERROR;
            }
            app->notifications = state;
            app->notification_entries = entries;
        }
        if (bridge_notification_entry(app, node->id))
            return CUI_BRIDGE_INVALID_STATE;
        cui_notification note = cui_notification_default();
        note.id = (cui_notification_id){1, node->id};
        note.title = cui_string(node->text);
        note.message = cui_string(node->detail);
        note.autohide = node->notification_auto_hide;
        note.user = node;
        bridge_notification_use_slots(&note, node);
        return cui_notification_push(app->notifications, note, app->now_seconds)
                   ? CUI_BRIDGE_OK
                   : CUI_BRIDGE_CAPACITY;
    }
    if (node->kind == CUI_BRIDGE_FOCUS_TRAP) {
        if (open > 1)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        node->checked = open != 0;
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_DATE_PICKER || node->date_time) {
        if (open > 1)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        cui_overlay *overlay = node->date_time ? &node->date_time->state.actions.picker.overlay
                                               : &node->date_picker_state.overlay;
        if (open)
            cui_overlay_open(app->ui, overlay, node->id);
        else
            cui_overlay_close(app->ui, overlay);
        return CUI_BRIDGE_OK;
    }
    if (node->kind >= CUI_BRIDGE_DIALOG && node->kind <= CUI_BRIDGE_POPOVER) {
        if (open > 1)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        cui_bridge_node_record *anchor =
            node->kind == CUI_BRIDGE_POPOVER ? bridge_node(app, node->anchor) : NULL;
        if (open && node->kind == CUI_BRIDGE_POPOVER && !anchor)
            return CUI_BRIDGE_INVALID_STATE;
        if (open) {
            bool opening = !node->surface_state.overlay.open;
            if (node->dialog)
                return cui_dialog_open_v1(app->ui, &node->dialog->layout, 0)
                           ? CUI_BRIDGE_OK
                           : CUI_BRIDGE_CORE_ERROR;
            if (node->sheet && !opening && !node->surface_state.sheet_closing) {
                node->surface_state.pending_close = CUI_SURFACE_NONE;
                return CUI_BRIDGE_OK;
            }
            cui_surface_open(app->ui, &node->surface_state, node->popover ? anchor->id : 0);
            if (opening)
                node->popover_focus_pending =
                    node->popover &&
                    (node->popover->config.flags & CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1);
        } else {
            node->popover_focus_pending = false;
            cui_surface_request_close(app->ui, &node->surface_state, CUI_SURFACE_CLOSED);
        }
        return CUI_BRIDGE_OK;
    }
    if (node->kind != CUI_BRIDGE_COLLAPSIBLE &&
        !(node->kind == CUI_BRIDGE_ITEM && node->parent &&
          app->nodes[node->parent].kind == CUI_BRIDGE_ACCORDION))
        return CUI_BRIDGE_INVALID_STATE;
    if (open > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->checked = open != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_get_open(cui_bridge_app *app, cui_bridge_node handle,
                                      uint32_t *out_open) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_open)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->kind == CUI_BRIDGE_SIDEBAR) {
        *out_open = !node->checked;
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_COLLAPSIBLE || bridge_sidebar_item_owner(app, node) ||
        (node->kind == CUI_BRIDGE_ITEM && node->parent &&
         app->nodes[node->parent].kind == CUI_BRIDGE_ACCORDION)) {
        *out_open = node->checked;
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_NOTIFICATION) {
        cui_notification_entry *entry = bridge_notification_entry(app, node->id);
        *out_open = entry && entry->phase != CUI_NOTIFICATION_ENDING;
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_FOCUS_TRAP) {
        *out_open = node->checked;
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_TOOLTIP || node->kind == CUI_BRIDGE_HOVER_CARD)
        *out_open = node->hover_state.open;
    else if (node->kind == CUI_BRIDGE_DATE_PICKER)
        *out_open = node->date_picker_state.overlay.open;
    else if (node->date_time)
        *out_open = node->date_time->state.actions.picker.overlay.open;
    else if (node->kind >= CUI_BRIDGE_DIALOG && node->kind <= CUI_BRIDGE_POPOVER)
        *out_open = node->surface_state.overlay.open;
    else
        return CUI_BRIDGE_INVALID_STATE;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_anchor(cui_bridge_app *app, cui_bridge_node surface,
                                        cui_bridge_node anchor) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, surface, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_POPOVER && node->kind != CUI_BRIDGE_TOOLTIP &&
        node->kind != CUI_BRIDGE_HOVER_CARD)
        return CUI_BRIDGE_INVALID_STATE;
    cui_bridge_node_record *trigger = bridge_node(app, anchor);
    if (!trigger)
        return CUI_BRIDGE_STALE_HANDLE;
    for (uint32_t ancestor = anchor.slot; ancestor; ancestor = app->nodes[ancestor].parent)
        if (ancestor == surface.slot)
            return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->hover_card) {
        if ((node->hover_card->config.flags & CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1) &&
            trigger->kind != CUI_BRIDGE_BUTTON)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (node->anchor.slot != anchor.slot || node->anchor.generation != anchor.generation)
            node->hover_card->contact = (cui_hover_card_contact){0};
    }
    node->anchor = anchor;
    if (node->popover && node->surface_state.overlay.open)
        node->surface_state.overlay.trigger = trigger->id;
    if (node->popover || node->hover_card)
        cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
_Static_assert(sizeof(cui_bridge_dialog_config_v1) == 20 &&
                   offsetof(cui_bridge_dialog_config_v1, margin) == 16,
               "Dialog config v1 wire layout");
_Static_assert(CUI_BRIDGE_DIALOG_FOOTER_V1 == (int)CUI_DIALOG_SLOT_COUNT &&
                   CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1 == (int)CUI_DIALOG_CLOSE + 1,
               "Bridge dialog role and action mapping");

cui_bridge_status cui_bridge_dialog_close_v1(cui_bridge_app *app, cui_bridge_node handle,
                                             uint32_t result) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!node->dialog || !node->surface_state.overlay.open)
        return CUI_BRIDGE_INVALID_STATE;
    if (result < CUI_BRIDGE_SURFACE_ACCEPTED || result > CUI_BRIDGE_SURFACE_CLOSED)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_surface_request_close(app->ui, &node->surface_state, (cui_surface_result)result);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_dialog_configure_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t size,
                                                 const cui_bridge_dialog_config_v1 *config) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DIALOG && node->kind != CUI_BRIDGE_ALERT_DIALOG)
        return CUI_BRIDGE_INVALID_STATE;
    if (!config && size == 0) {
        if (!node->dialog)
            return CUI_BRIDGE_OK;
        if (node->surface_state.overlay.open)
            return CUI_BRIDGE_INVALID_STATE;
        for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
            if (app->nodes[child].dialog_slot_role)
                return CUI_BRIDGE_INVALID_STATE;
        free(node->dialog);
        node->dialog = NULL;
        free(node->part_shadows);
        node->part_shadows = NULL;
    } else {
        uint32_t allowed = CUI_BRIDGE_DIALOG_CENTERED_V1 | CUI_BRIDGE_DIALOG_NO_ESCAPE_DISMISS_V1 |
                           CUI_BRIDGE_DIALOG_NO_OUTSIDE_DISMISS_V1 |
                           CUI_BRIDGE_DIALOG_HIDE_CLOSE_V1 | CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1;
        if (node->kind == CUI_BRIDGE_ALERT_DIALOG)
            allowed |=
                CUI_BRIDGE_ALERT_DIALOG_SHOW_CLOSE_V1 | CUI_BRIDGE_ALERT_DIALOG_OUTSIDE_DISMISS_V1;
        if (!config || size != sizeof(*config) || config->reserved || (config->flags & ~allowed) ||
            !(config->width >= 0 && config->width <= 4096) ||
            !(config->height >= 0 && config->height <= 4096) ||
            !(config->margin >= 0 && config->margin <= 4096))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!node->dialog) {
            if (node->surface_state.overlay.open)
                return CUI_BRIDGE_INVALID_STATE;
            bridge_dialog_owned *owned = calloc(1, sizeof *owned);
            if (!owned)
                return CUI_BRIDGE_OUT_OF_MEMORY;
            if (!cui_dialog_layout_init_v1(&owned->layout, &node->surface_state)) {
                free(owned);
                return CUI_BRIDGE_CORE_ERROR;
            }
            node->dialog = owned;
        }
        node->dialog->config = *config;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

_Static_assert(sizeof(cui_bridge_dialog_slot_style_v1) == 32 &&
                   sizeof(cui_bridge_dialog_style_v1) == 224 &&
                   offsetof(cui_bridge_dialog_style_v1, slots) == 32,
               "Dialog style v1 wire layout");
_Static_assert((int)CUI_BRIDGE_DIALOG_PANEL_BACKGROUND_V1 == (int)CUI_DIALOG_PANEL_BACKGROUND &&
                   (int)CUI_BRIDGE_DIALOG_PANEL_BORDER_V1 == (int)CUI_DIALOG_PANEL_BORDER &&
                   (int)CUI_BRIDGE_DIALOG_PANEL_RADIUS_V1 == (int)CUI_DIALOG_PANEL_RADIUS &&
                   (int)CUI_BRIDGE_DIALOG_PANEL_PADDING_V1 == (int)CUI_DIALOG_PANEL_PADDING &&
                   (int)CUI_BRIDGE_DIALOG_PANEL_GAP_V1 == (int)CUI_DIALOG_PANEL_GAP &&
                   (int)CUI_BRIDGE_DIALOG_PANEL_BORDER_WIDTH_V1 ==
                       (int)CUI_DIALOG_PANEL_BORDER_WIDTH,
               "Dialog panel style field mapping");
_Static_assert((int)CUI_BRIDGE_DIALOG_SLOT_FOREGROUND_V1 == (int)CUI_DIALOG_STYLE_FOREGROUND &&
                   (int)CUI_BRIDGE_DIALOG_SLOT_FONT_SIZE_V1 == (int)CUI_DIALOG_STYLE_FONT_SIZE &&
                   (int)CUI_BRIDGE_DIALOG_SLOT_PADDING_V1 == (int)CUI_DIALOG_STYLE_PADDING &&
                   (int)CUI_BRIDGE_DIALOG_SLOT_GAP_V1 == (int)CUI_DIALOG_STYLE_GAP &&
                   (int)CUI_BRIDGE_DIALOG_SLOT_ALIGN_X_V1 == (int)CUI_DIALOG_STYLE_ALIGN_X &&
                   (int)CUI_BRIDGE_DIALOG_SLOT_ALIGN_Y_V1 == (int)CUI_DIALOG_STYLE_ALIGN_Y &&
                   (int)CUI_BRIDGE_DIALOG_ALIGN_START_V1 == (int)CUI_ALIGN_START &&
                   (int)CUI_BRIDGE_DIALOG_ALIGN_CENTER_V1 == (int)CUI_ALIGN_CENTER &&
                   (int)CUI_BRIDGE_DIALOG_ALIGN_END_V1 == (int)CUI_ALIGN_END,
               "Dialog slot style field mapping");
cui_bridge_status cui_bridge_dialog_set_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t size,
                                                 const cui_bridge_dialog_style_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!node->dialog)
        return CUI_BRIDGE_INVALID_STATE;
    if (!style && !size) {
        node->dialog->style = (cui_dialog_refinement_v1){0};
        cui_invalidate(app->ui);
        return CUI_BRIDGE_OK;
    }
    if (!style || size != sizeof(*style) || style->reserved ||
        ((style->panel_fields & CUI_DIALOG_PANEL_RADIUS) && style->radius > 4096) ||
        ((style->panel_fields & CUI_DIALOG_PANEL_PADDING) && style->padding > 4096) ||
        ((style->panel_fields & CUI_DIALOG_PANEL_GAP) && style->gap > 4096) ||
        ((style->panel_fields & CUI_DIALOG_PANEL_BORDER_WIDTH) && style->border_width > 4096))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_dialog_refinement_v1 refinement = {.struct_size = sizeof refinement,
                                           .version = CUI_DIALOG_COMPOSITION_VERSION_1,
                                           .panel_fields = style->panel_fields,
                                           .background = bridge_rgba_color(style->background_rgba),
                                           .border = bridge_rgba_color(style->border_rgba),
                                           .radius = style->radius,
                                           .padding = style->padding,
                                           .gap = style->gap,
                                           .border_width = style->border_width};
    for (unsigned i = 0; i < CUI_DIALOG_SLOT_COUNT; ++i) {
        const cui_bridge_dialog_slot_style_v1 *slot = &style->slots[i];
        if (((slot->fields & CUI_DIALOG_STYLE_FONT_SIZE) && slot->font_size > 4096) ||
            ((slot->fields & CUI_DIALOG_STYLE_PADDING) && slot->padding > 4096) ||
            ((slot->fields & CUI_DIALOG_STYLE_GAP) && slot->gap > 4096))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        refinement.slots[i] =
            (cui_dialog_slot_style_v1){.fields = slot->fields,
                                       .foreground = bridge_rgba_color(slot->foreground_rgba),
                                       .font_size = slot->font_size,
                                       .padding = slot->padding,
                                       .gap = slot->gap,
                                       .align_x = slot->align_x,
                                       .align_y = slot->align_y,
                                       .reserved = slot->reserved};
    }
    const cui_dialog_composition_v1 composition = {.struct_size = sizeof composition,
                                                   .version = CUI_DIALOG_COMPOSITION_VERSION_1,
                                                   .refinement = &refinement};
    if (!cui_dialog_composition_valid_v1(&composition))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->dialog->style = refinement;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_dialog_slot_create_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                   uint32_t role, const char *key,
                                                   cui_bridge_node *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!node->dialog)
        return CUI_BRIDGE_INVALID_STATE;
    if (role < CUI_BRIDGE_DIALOG_HEADER_V1 || role > CUI_BRIDGE_DIALOG_FOOTER_V1 || !out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
        if (app->nodes[child].dialog_slot_role == role)
            return CUI_BRIDGE_INVALID_STATE;
    cui_bridge_kind kind = role == CUI_BRIDGE_DIALOG_FOOTER_V1 ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN;
    status = bridge_node_create(app, handle, kind, key, BRIDGE_DIALOG_SLOT_BASE + role, out);
    if (status == CUI_BRIDGE_OK)
        cui_invalidate(app->ui);
    return status;
}

cui_bridge_status cui_bridge_dialog_set_action_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  uint32_t action) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_BUTTON || !node->parent ||
        app->nodes[node->parent].dialog_slot_role != CUI_BRIDGE_DIALOG_FOOTER_V1)
        return CUI_BRIDGE_INVALID_STATE;
    if (action > CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->dialog_action = (uint8_t)action;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

_Static_assert(sizeof(cui_bridge_sheet_config_v1) == 16 &&
                   offsetof(cui_bridge_sheet_config_v1, thickness) == 8,
               "Sheet config V1 ABI");
_Static_assert((int)CUI_BRIDGE_SHEET_LEFT_V1 == (int)CUI_SHEET_LEFT &&
                   (int)CUI_BRIDGE_SHEET_RIGHT_V1 == (int)CUI_SHEET_RIGHT &&
                   (int)CUI_BRIDGE_SHEET_TOP_V1 == (int)CUI_SHEET_TOP &&
                   (int)CUI_BRIDGE_SHEET_BOTTOM_V1 == (int)CUI_SHEET_BOTTOM,
               "Sheet edge mapping");

cui_bridge_status cui_bridge_sheet_configure_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                uint32_t size,
                                                const cui_bridge_sheet_config_v1 *config) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_SHEET || node->surface_state.overlay.open)
        return CUI_BRIDGE_INVALID_STATE;
    if (!config && size == 0) {
        free(node->sheet);
        node->sheet = NULL;
    } else {
        const uint32_t flags = CUI_BRIDGE_SHEET_NO_RESIZE_V1 | CUI_BRIDGE_SHEET_HIDE_CLOSE_V1 |
                               CUI_BRIDGE_SHEET_NO_ESCAPE_DISMISS_V1 |
                               CUI_BRIDGE_SHEET_NO_OUTSIDE_DISMISS_V1 |
                               CUI_BRIDGE_SHEET_REDUCED_MOTION_V1 | CUI_BRIDGE_SHEET_NONMODAL_V1 |
                               CUI_BRIDGE_SHEET_DISMISS_REQUESTS_V1;
        if (!config || size != sizeof *config || (config->flags & ~flags) ||
            config->edge > CUI_BRIDGE_SHEET_BOTTOM_V1 ||
            !(config->thickness >= 0 && config->thickness <= 4096) ||
            !(config->animation_seconds >= 0 && config->animation_seconds <= 10))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!node->sheet) {
            node->sheet = malloc(sizeof *node->sheet);
            if (!node->sheet)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        *node->sheet = *config;
    }
    node->surface_state.sheet_size = 0;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_sheet_close_v1(cui_bridge_app *app, cui_bridge_node handle,
                                            uint32_t result) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    cui_surface_state *state = &node->surface_state;
    if (node->kind != CUI_BRIDGE_SHEET || !state->overlay.open || state->sheet_closing)
        return CUI_BRIDGE_INVALID_STATE;
    if (result < CUI_BRIDGE_SURFACE_ACCEPTED || result > CUI_BRIDGE_SURFACE_CLOSED)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_surface_request_close(app->ui, state, (cui_surface_result)result);
    return CUI_BRIDGE_OK;
}

_Static_assert(sizeof(cui_bridge_sheet_style_v1) == 36 &&
                   offsetof(cui_bridge_sheet_style_v1, border_width) == 20,
               "Sheet style V1 ABI");
_Static_assert((int)CUI_BRIDGE_SHEET_BACKGROUND_V1 == (int)CUI_SHEET_STYLE_BACKGROUND_V1 &&
                   (int)CUI_BRIDGE_SHEET_FOREGROUND_V1 == (int)CUI_SHEET_STYLE_FOREGROUND_V1 &&
                   (int)CUI_BRIDGE_SHEET_BORDER_V1 == (int)CUI_SHEET_STYLE_BORDER_V1 &&
                   (int)CUI_BRIDGE_SHEET_BORDER_WIDTH_V1 == (int)CUI_SHEET_STYLE_BORDER_WIDTH_V1 &&
                   (int)CUI_BRIDGE_SHEET_RADIUS_V1 == (int)CUI_SHEET_STYLE_RADIUS_V1 &&
                   (int)CUI_BRIDGE_SHEET_PADDING_V1 == (int)CUI_SHEET_STYLE_PADDING_V1 &&
                   (int)CUI_BRIDGE_SHEET_GAP_V1 == (int)CUI_SHEET_STYLE_GAP_V1 &&
                   (int)CUI_BRIDGE_SHEET_BACKDROP_V1 == (int)CUI_SHEET_STYLE_BACKDROP_V1,
               "Sheet style field mapping");

cui_bridge_status cui_bridge_sheet_set_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                uint32_t size,
                                                const cui_bridge_sheet_style_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_SHEET)
        return CUI_BRIDGE_INVALID_STATE;
    if (!style && size == 0) {
        free(node->sheet_style);
        node->sheet_style = NULL;
    } else {
        if (!style || size != sizeof *style)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        const cui_sheet_style_v1 native = {.fields = style->fields,
                                           .background = bridge_rgba_color(style->background_rgba),
                                           .foreground = bridge_rgba_color(style->foreground_rgba),
                                           .border = bridge_rgba_color(style->border_rgba),
                                           .backdrop = bridge_rgba_color(style->backdrop_rgba),
                                           .border_width = style->border_width,
                                           .radius = style->radius,
                                           .padding = style->padding,
                                           .gap = style->gap};
        if (!cui_sheet_style_valid_v1(native))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!node->sheet_style) {
            node->sheet_style = malloc(sizeof *node->sheet_style);
            if (!node->sheet_style)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        *node->sheet_style = native;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

_Static_assert(sizeof(cui_bridge_sheet_insets_v1) == 16, "Sheet insets v1 wire layout");
cui_bridge_status cui_bridge_sheet_set_insets_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t size,
                                                 const cui_bridge_sheet_insets_v1 *insets) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_SHEET)
        return CUI_BRIDGE_INVALID_STATE;
    if (!insets && size == 0) {
        free(node->sheet_insets);
        node->sheet_insets = NULL;
    } else {
        if (!insets || size != sizeof *insets)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        const cui_sheet_insets_v1 next = {.top = insets->top,
                                          .right = insets->right,
                                          .bottom = insets->bottom,
                                          .left = insets->left};
        if (!cui_sheet_insets_valid_v1(next))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!node->sheet_insets) {
            node->sheet_insets = malloc(sizeof *node->sheet_insets);
            if (!node->sheet_insets)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        *node->sheet_insets = next;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_sheet_slot_create(cui_bridge_app *app, cui_bridge_node handle,
                                                  const char *key, unsigned tag,
                                                  cui_bridge_node *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_SHEET)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
        if (app->nodes[child].sheet_slot == tag)
            return CUI_BRIDGE_INVALID_STATE;
    return bridge_node_create(app, handle, CUI_BRIDGE_ROW, key, tag, out);
}
cui_bridge_status cui_bridge_sheet_footer_create_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    const char *key, cui_bridge_node *out) {
    return bridge_sheet_slot_create(app, handle, key, BRIDGE_SHEET_FOOTER, out);
}
cui_bridge_status cui_bridge_sheet_header_create_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    const char *key, cui_bridge_node *out) {
    return bridge_sheet_slot_create(app, handle, key, BRIDGE_SHEET_HEADER, out);
}

_Static_assert(sizeof(cui_bridge_popover_config_v1) == 32 &&
                   offsetof(cui_bridge_popover_config_v1, reserved) == 28,
               "Popover config v1 wire layout");
_Static_assert((int)CUI_BRIDGE_POPOVER_RIGHT_CENTER_V1 == (int)CUI_POPOVER_RIGHT_CENTER,
               "Popover anchor values");
cui_bridge_status cui_bridge_popover_configure_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  uint32_t size,
                                                  const cui_bridge_popover_config_v1 *config) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_POPOVER)
        return CUI_BRIDGE_INVALID_STATE;
    if (!config && size == 0) {
        free(node->popover);
        node->popover = NULL;
        node->popover_focus_pending = false;
        cui_invalidate(app->ui);
        return CUI_BRIDGE_OK;
    }
    const uint32_t flags =
        CUI_BRIDGE_POPOVER_ARROW_V1 | CUI_BRIDGE_POPOVER_HIDE_CLOSE_V1 |
        CUI_BRIDGE_POPOVER_KEEP_POINTER_FOCUS_V1 | CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1 |
        CUI_BRIDGE_POPOVER_NO_ESCAPE_DISMISS_V1 | CUI_BRIDGE_POPOVER_NO_OUTSIDE_DISMISS_V1 |
        CUI_BRIDGE_POPOVER_CUSTOM_OFFSET_V1 | CUI_BRIDGE_POPOVER_SECONDARY_TRIGGER_V1 |
        CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1;
    if (!config || size != sizeof(*config) || config->reserved || (config->flags & ~flags) ||
        config->anchor > CUI_BRIDGE_POPOVER_RIGHT_CENTER_V1 ||
        !(config->width >= 0 && config->width <= 4096) ||
        !(config->height >= 0 && config->height <= 4096) ||
        !(config->margin >= 0 && config->margin <= 4096) ||
        !(config->offset >= -4096 && config->offset <= 4096) ||
        !(config->reference_rem >= 0 && config->reference_rem <= 256) ||
        (!(config->flags & CUI_BRIDGE_POPOVER_CUSTOM_OFFSET_V1) && config->offset != 0))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!node->popover) {
        node->popover = calloc(1, sizeof(*node->popover));
        if (!node->popover)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    node->popover->config = *config;
    if (!(config->flags & CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1))
        node->popover_focus_pending = false;
    cui_bridge_node_record *anchor = bridge_node(app, node->anchor);
    if (anchor && node->surface_state.overlay.open)
        node->surface_state.overlay.trigger = anchor->id;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
_Static_assert(sizeof(cui_bridge_popover_style_v1) == 32 &&
                   offsetof(cui_bridge_popover_style_v1, radius) == 20,
               "Popover style v1 wire layout");
_Static_assert((int)CUI_BRIDGE_POPOVER_FILL_V1 == (int)CUI_POPOVER_REFINE_BACKGROUND &&
                   (int)CUI_BRIDGE_POPOVER_TITLE_COLOR_V1 == (int)CUI_POPOVER_REFINE_FOREGROUND &&
                   (int)CUI_BRIDGE_POPOVER_RADIUS_V1 == (int)CUI_POPOVER_REFINE_RADIUS &&
                   (int)CUI_BRIDGE_POPOVER_PADDING_V1 == (int)CUI_POPOVER_REFINE_PADDING &&
                   (int)CUI_BRIDGE_POPOVER_BORDER_V1 == (int)CUI_POPOVER_REFINE_BORDER,
               "Popover scalar refinement flags");
static cui_popover_refinement bridge_popover_refinement(const cui_bridge_popover_style_v1 *style) {
    return (cui_popover_refinement){.flags = style->flags,
                                    .background = bridge_rgba_color(style->fill_rgba),
                                    .foreground = bridge_rgba_color(style->title_rgba),
                                    .border = bridge_rgba_color(style->border_rgba),
                                    .radius = style->radius,
                                    .padding = style->padding,
                                    .border_width = style->border_width};
}
static cui_popover_appearance bridge_popover_appearance(uint32_t appearance,
                                                        cui_popover_appearance fallback) {
    switch (appearance) {
    case CUI_BRIDGE_POPOVER_STYLE_LEGACY_V1:
        return CUI_POPOVER_APPEARANCE_LEGACY;
    case CUI_BRIDGE_POPOVER_STYLE_THEMED_V1:
        return CUI_POPOVER_APPEARANCE_SOURCE;
    case CUI_BRIDGE_POPOVER_STYLE_BARE_V1:
        return CUI_POPOVER_APPEARANCE_NONE;
    default:
        return fallback;
    }
}
static bool bridge_popup_style_valid(const cui_bridge_popover_style_v1 *style) {
    const uint32_t flags = CUI_BRIDGE_POPOVER_FILL_V1 | CUI_BRIDGE_POPOVER_TITLE_COLOR_V1 |
                           CUI_BRIDGE_POPOVER_RADIUS_V1 | CUI_BRIDGE_POPOVER_PADDING_V1 |
                           CUI_BRIDGE_POPOVER_BORDER_V1;
    return style->appearance <= CUI_BRIDGE_POPOVER_STYLE_BARE_V1 && !(style->flags & ~flags) &&
           cui_popover_refinement_valid(
               bridge_popover_appearance(style->appearance, CUI_POPOVER_APPEARANCE_LEGACY),
               bridge_popover_refinement(style));
}

cui_bridge_status cui_bridge_popover_set_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  uint32_t size,
                                                  const cui_bridge_popover_style_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_POPOVER)
        return CUI_BRIDGE_INVALID_STATE;
    if (!style && !size) {
        free(node->popover_style);
        node->popover_style = NULL;
    } else {
        if (!style || size != sizeof(*style) || !bridge_popup_style_valid(style))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!node->popover_style) {
            node->popover_style = malloc(sizeof(*style));
            if (!node->popover_style)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        *node->popover_style = *style;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

_Static_assert(sizeof(cui_bridge_hover_card_config_v1) == 64 &&
                   offsetof(cui_bridge_hover_card_config_v1, panel) == 32,
               "HoverCard configuration v1 wire layout");
cui_bridge_status
cui_bridge_hover_card_configure_v1(cui_bridge_app *app, cui_bridge_node handle, uint32_t size,
                                   const cui_bridge_hover_card_config_v1 *config) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_HOVER_CARD)
        return CUI_BRIDGE_INVALID_STATE;
    if (!config && !size) {
        free(node->hover_card);
        node->hover_card = NULL;
        cui_invalidate(app->ui);
        return CUI_BRIDGE_OK;
    }
    if (!config || size != sizeof(*config))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const uint32_t release_flags =
        CUI_BRIDGE_HOVER_CARD_OUTSIDE_TAP_V1 | CUI_BRIDGE_HOVER_CARD_RAW_RELEASE_V1;
    const uint32_t flags =
        CUI_BRIDGE_HOVER_CARD_ANCHORED_V1 | CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1 |
        CUI_BRIDGE_HOVER_CARD_RELATIONSHIP_V1 | CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1 |
        CUI_BRIDGE_HOVER_CARD_ROUTED_ESCAPE_V1 | release_flags;
    uint32_t outside = config->flags & release_flags;
    bool tap = (config->flags & CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1) != 0;
    if ((config->flags & ~flags) || outside == release_flags || (outside && !tap) ||
        ((config->flags & CUI_BRIDGE_HOVER_CARD_ROUTED_ESCAPE_V1) &&
         !(config->flags & CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1)) ||
        config->anchor > CUI_BRIDGE_POPOVER_RIGHT_CENTER_V1 ||
        (!(config->flags & CUI_BRIDGE_HOVER_CARD_ANCHORED_V1) &&
         (config->anchor != 0 || config->gap < 0)) ||
        !(config->width >= 0 && config->width <= 4096) ||
        !(config->height >= 0 && config->height <= 4096) ||
        !(config->max_height >= 0 && config->max_height <= 4096) ||
        !(config->gap >= -4096 && config->gap <= 4096) || !isfinite(config->open_delay) ||
        config->open_delay < 0 || !isfinite(config->close_delay) || config->close_delay < 0 ||
        !bridge_popup_style_valid(&config->panel))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const cui_bridge_node_record *anchor = bridge_node(app, node->anchor);
    if (tap && anchor && anchor->kind != CUI_BRIDGE_BUTTON)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!node->hover_card) {
        node->hover_card = malloc(sizeof(*node->hover_card));
        if (!node->hover_card)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *node->hover_card = (bridge_hover_card_owned){.config = *config};
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static bool bridge_group_kind(cui_bridge_kind kind) {
    return kind == CUI_BRIDGE_RADIO_GROUP || kind == CUI_BRIDGE_TABS ||
           kind == CUI_BRIDGE_ACCORDION || kind == CUI_BRIDGE_SELECT ||
           kind == CUI_BRIDGE_COMBOBOX || kind == CUI_BRIDGE_DROPDOWN_BUTTON ||
           kind == CUI_BRIDGE_LIST || kind == CUI_BRIDGE_MENU || kind == CUI_BRIDGE_STEPPER;
}
cui_bridge_status cui_bridge_set_selected(cui_bridge_app *app, cui_bridge_node group,
                                          cui_bridge_node item) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, group, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->tree_selection)
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind != CUI_BRIDGE_RADIO_GROUP && node->kind != CUI_BRIDGE_TABS &&
        node->kind != CUI_BRIDGE_SELECT && node->kind != CUI_BRIDGE_COMBOBOX &&
        node->kind != CUI_BRIDGE_DROPDOWN_BUTTON && node->kind != CUI_BRIDGE_LIST &&
        node->kind != CUI_BRIDGE_MENU && node->kind != CUI_BRIDGE_STEPPER &&
        node->kind != CUI_BRIDGE_TREE && node->kind != CUI_BRIDGE_CAROUSEL &&
        node->kind != CUI_BRIDGE_SIDEBAR)
        return CUI_BRIDGE_INVALID_STATE;
    bool redraw = node->kind == CUI_BRIDGE_SIDEBAR || bridge_data_table_choice(app, node) ||
                  bridge_description_choice(node) || bridge_dock_toolbar_choice(node) ||
                  (node->kind == CUI_BRIDGE_SELECT && bridge_inside_settings(app, node));
    if (!item.slot && !item.generation) {
        if (node->kind == CUI_BRIDGE_CAROUSEL &&
            bridge_carousel_slide_at_or_after(app, node->first_child))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        node->value = 0;
        if (redraw)
            cui_invalidate(app->ui);
        return CUI_BRIDGE_OK;
    }
    cui_bridge_node_record *child = bridge_node(app, item);
    if (!child)
        return CUI_BRIDGE_STALE_HANDLE;
    if (child->kind != CUI_BRIDGE_ITEM || !bridge_is_selected_item(app, node, item.slot))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->value = item.slot;
    if (redraw)
        cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_get_selected(cui_bridge_app *app, cui_bridge_node group,
                                          cui_bridge_node *out_item) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, group, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_item)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->tree_selection)
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind != CUI_BRIDGE_RADIO_GROUP && node->kind != CUI_BRIDGE_TABS &&
        node->kind != CUI_BRIDGE_SELECT && node->kind != CUI_BRIDGE_COMBOBOX &&
        node->kind != CUI_BRIDGE_DROPDOWN_BUTTON && node->kind != CUI_BRIDGE_LIST &&
        node->kind != CUI_BRIDGE_MENU && node->kind != CUI_BRIDGE_STEPPER &&
        node->kind != CUI_BRIDGE_TREE && node->kind != CUI_BRIDGE_CAROUSEL &&
        node->kind != CUI_BRIDGE_COMMAND && node->kind != CUI_BRIDGE_SIDEBAR)
        return CUI_BRIDGE_INVALID_STATE;
    uint32_t slot = (uint32_t)node->value;
    if (!bridge_is_selected_item(app, node, slot))
        slot = 0;
    *out_item = slot ? (cui_bridge_node){slot, app->nodes[slot].generation} : (cui_bridge_node){0};
    return CUI_BRIDGE_OK;
}
static bool bridge_boolean_kind(cui_bridge_kind kind) {
    return kind == CUI_BRIDGE_CHECKBOX || kind == CUI_BRIDGE_RADIO || kind == CUI_BRIDGE_SWITCH ||
           kind == CUI_BRIDGE_TOGGLE || kind == CUI_BRIDGE_COLLAPSIBLE || kind == CUI_BRIDGE_ITEM;
}
cui_bridge_status cui_bridge_set_checked(cui_bridge_app *app, cui_bridge_node handle,
                                         uint32_t checked) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!bridge_boolean_kind(node->kind))
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_ITEM &&
        (!node->parent || (app->nodes[node->parent].kind != CUI_BRIDGE_ACCORDION &&
                           app->nodes[node->parent].kind != CUI_BRIDGE_TREE)))
        return CUI_BRIDGE_INVALID_STATE;
    if (checked > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if ((node->settings_description_content == BRIDGE_SETTINGS_DESCRIPTION_LIVE ||
         node->in_dock_toolbar) &&
        node->checked != (checked != 0))
        cui_invalidate(app->ui);
    node->checked = checked != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_disabled(cui_bridge_app *app, cui_bridge_node handle,
                                          uint32_t disabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind == CUI_BRIDGE_ITEM && node->parent &&
        (app->nodes[node->parent].kind == CUI_BRIDGE_SETTINGS ||
         (app->nodes[node->parent].kind == CUI_BRIDGE_ITEM && app->nodes[node->parent].parent &&
          app->nodes[app->nodes[node->parent].parent].kind == CUI_BRIDGE_SETTINGS)))
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_SLIDER_MODEL)
        return bridge_slider_disabled(app, handle.slot, disabled);
    for (uint32_t ancestor = node->parent; ancestor; ancestor = app->nodes[ancestor].parent)
        if (app->nodes[ancestor].kind == CUI_BRIDGE_QUESTIONNAIRE &&
            app->nodes[ancestor].questionnaire &&
            app->nodes[ancestor].questionnaire->state.initialized)
            return CUI_BRIDGE_INVALID_STATE;
    if (!node->attachment_role && !node->dialog_slot_role && !node->notification_slot_role &&
        !node->sidebar_slot_role && !node->dialog && !node->plot_viewport &&
        !(node->in_dock_toolbar &&
          (node->kind == CUI_BRIDGE_ROW || node->kind == CUI_BRIDGE_COLUMN)) &&
        (node->kind < CUI_BRIDGE_BUTTON ||
         (node->kind > CUI_BRIDGE_SLIDER && node->kind != CUI_BRIDGE_INPUT &&
          node->kind != CUI_BRIDGE_TEXTAREA && node->kind != CUI_BRIDGE_NUMBER_INPUT &&
          node->kind != CUI_BRIDGE_COLLAPSIBLE && node->kind != CUI_BRIDGE_RADIO_GROUP &&
          node->kind != CUI_BRIDGE_TABS && node->kind != CUI_BRIDGE_ACCORDION &&
          node->kind != CUI_BRIDGE_ITEM && node->kind != CUI_BRIDGE_SELECT &&
          node->kind != CUI_BRIDGE_COMBOBOX && node->kind != CUI_BRIDGE_DROPDOWN_BUTTON &&
          node->kind != CUI_BRIDGE_TOOLTIP && node->kind != CUI_BRIDGE_HOVER_CARD &&
          node->kind != CUI_BRIDGE_LIST && node->kind != CUI_BRIDGE_MENU &&
          node->kind != CUI_BRIDGE_STEPPER && node->kind != CUI_BRIDGE_PAGINATION &&
          node->kind != CUI_BRIDGE_RATING && node->kind != CUI_BRIDGE_TOOLBAR &&
          node->kind != CUI_BRIDGE_TREE && node->kind != CUI_BRIDGE_TIME_FIELD &&
          node->kind != CUI_BRIDGE_COLOR_PICKER && node->kind != CUI_BRIDGE_CALENDAR &&
          node->kind != CUI_BRIDGE_DATE_PICKER && node->kind != CUI_BRIDGE_OTP_INPUT &&
          node->kind != CUI_BRIDGE_FORM && node->kind != CUI_BRIDGE_INPUT_GROUP &&
          node->kind != CUI_BRIDGE_CAROUSEL && node->kind != CUI_BRIDGE_RESIZABLE &&
          node->kind != CUI_BRIDGE_TEXT_VIEW && node->kind != CUI_BRIDGE_EDITOR &&
          node->kind != CUI_BRIDGE_CHART && node->kind != CUI_BRIDGE_DATA_TABLE &&
          node->kind != CUI_BRIDGE_COMMAND && node->kind != CUI_BRIDGE_VIRTUAL_LIST &&
          node->kind != CUI_BRIDGE_SIDEBAR && node->kind != CUI_BRIDGE_SPEECH &&
          node->kind != CUI_BRIDGE_QUESTIONNAIRE && node->kind != CUI_BRIDGE_DOCK &&
          node->kind != CUI_BRIDGE_BADGE_CONFIGURED && node->kind != CUI_BRIDGE_ATTACHMENT &&
          node->kind != CUI_BRIDGE_BUTTON_GROUP && node->kind != CUI_BRIDGE_MESSAGE)))
        return CUI_BRIDGE_INVALID_STATE;
    if (disabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->plot_viewport && node->disabled != (disabled != 0)) {
        node->plot_viewport->input_frame = 0;
        node->plot_viewport->point_frame = 0;
        node->plot_viewport->viewport.dragging = false;
        if (node->plot_viewport->picking)
            node->plot_viewport->picking->frame = 0;
        cui_invalidate(app->ui);
    }
    node->disabled = disabled != 0;
    bridge_command_invalidate_model(app, node);
    if (node->kind == CUI_BRIDGE_ATTACHMENT || node->attachment_role || node->dialog_slot_role ||
        node->notification_slot_role || node->sidebar_slot_role ||
        node->kind == CUI_BRIDGE_SIDEBAR || node->dialog || node->data_table ||
        bridge_data_table_choice(app, node) || bridge_data_table_choice_item(app, node) ||
        node->dock || app->nodes[node->parent].dock ||
        node->table_content == BRIDGE_TABLE_CONTENT_LIVE || node->in_command_slot ||
        node->settings_description_content == BRIDGE_SETTINGS_DESCRIPTION_LIVE ||
        (node->settings_description &&
         app->nodes[node->settings_description].settings_description_content ==
             BRIDGE_SETTINGS_DESCRIPTION_LIVE) ||
        node->kind == CUI_BRIDGE_COMMAND || node->in_dock_toolbar || bridge_in_message(node))
        cui_invalidate(app->ui);
    if (node->disabled && node->data_table)
        bridge_data_table_clear_load_more(node->data_table);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_total(cui_bridge_app *app, cui_bridge_node handle,
                                       uint32_t total) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_PAGINATION && node->kind != CUI_BRIDGE_RATING &&
        node->kind != CUI_BRIDGE_OTP_INPUT)
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_OTP_INPUT) {
        if (!total || total > 256)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        return cui_otp_init(&node->otp_state, node->otp_buffer, 4097, total) == CUI_EDIT_OK
                   ? CUI_BRIDGE_OK
                   : CUI_BRIDGE_CORE_ERROR;
    }
    if (!total || (node->kind == CUI_BRIDGE_RATING ? total > 10 : total > 1000000))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->total = total;
    if (node->value > total)
        node->value = total;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_step_status(cui_bridge_app *app, cui_bridge_node handle,
                                             uint32_t step_status) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_ITEM || !node->parent ||
        (app->nodes[node->parent].kind != CUI_BRIDGE_STEPPER &&
         app->nodes[node->parent].kind != CUI_BRIDGE_STATUS_BAR &&
         app->nodes[node->parent].kind != CUI_BRIDGE_TREE &&
         app->nodes[node->parent].kind != CUI_BRIDGE_INPUT_GROUP &&
         app->nodes[node->parent].kind != CUI_BRIDGE_MESSAGE_SCROLLER))
        return CUI_BRIDGE_INVALID_STATE;
    if (step_status > (app->nodes[node->parent].kind == CUI_BRIDGE_MESSAGE_SCROLLER ? 1u
                       : app->nodes[node->parent].kind == CUI_BRIDGE_INPUT_GROUP    ? 3u
                       : app->nodes[node->parent].kind == CUI_BRIDGE_TREE           ? 63u
                       : app->nodes[node->parent].kind == CUI_BRIDGE_STATUS_BAR
                           ? 2u
                           : (uint32_t)CUI_STEP_ERROR))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->step_status = step_status;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_attachment_status(cui_bridge_app *app, cui_bridge_node handle,
                                                   cui_bridge_attachment_status value) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_ATTACHMENT)
        return CUI_BRIDGE_INVALID_STATE;
    if (value < CUI_BRIDGE_ATTACHMENT_PENDING || value > CUI_BRIDGE_ATTACHMENT_COMPLETE)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->attachment_status != value) {
        node->attachment_status = value;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_tree_set_row_activation_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                        uint32_t enabled) {
    cui_bridge_node_record *tree;
    cui_bridge_status status = bridge_valid_node(app, handle, &tree);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (tree->kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (enabled && !app->tree_invocations) {
        app->tree_invocations = calloc(app->max_events, sizeof(*app->tree_invocations));
        if (!app->tree_invocations)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    tree->tree_row_activation = enabled != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_tree_set_context_requests_v1(cui_bridge_app *app,
                                                          cui_bridge_node handle,
                                                          uint32_t enabled) {
    cui_bridge_node_record *tree;
    cui_bridge_status status = bridge_valid_node(app, handle, &tree);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (tree->kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (enabled && !app->tree_contexts) {
        app->tree_contexts = calloc(app->max_events, sizeof(*app->tree_contexts));
        if (!app->tree_contexts)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    tree->tree_context_requests = enabled != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_tree_set_drop_requests_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t mode) {
    cui_bridge_node_record *tree;
    cui_bridge_status status = bridge_valid_node(app, handle, &tree);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (tree->kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    if (mode > CUI_BRIDGE_TREE_DROP_MOUSE_PEN_TOUCH_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_tree_drag *drag = tree->tree_drag;
    if (mode == (drag ? drag->mode : CUI_BRIDGE_TREE_DROP_OFF_V1))
        return CUI_BRIDGE_OK;
    if (mode == CUI_BRIDGE_TREE_DROP_OFF_V1) {
        drag->group = 0;
        if (drag->state.dragging || drag->state.cancelled) {
            /* Drain the captured release without emitting or starting a gesture. */
            drag->state.cancelled = true;
            drag->state.dragging = false;
            drag->state.preview = (cui_tree_drop_target){0};
            drag->mode = mode;
        } else {
            free(drag);
            tree->tree_drag = NULL;
        }
    } else {
        if (!drag) {
            drag = calloc(1, sizeof *drag);
            if (!drag)
                return CUI_BRIDGE_OUT_OF_MEMORY;
            if (!app->tree_drops) {
                app->tree_drops = calloc(app->max_events, sizeof *app->tree_drops);
                if (!app->tree_drops) {
                    free(drag);
                    return CUI_BRIDGE_OUT_OF_MEMORY;
                }
            }
            tree->tree_drag = drag;
        }
        drag->mode = mode;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_tree_set_drop_group_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t group) {
    cui_bridge_node_record *tree;
    cui_bridge_status status = bridge_valid_node(app, handle, &tree);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (tree->kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_tree_drag *drag = tree->tree_drag;
    if (!drag || drag->mode == CUI_BRIDGE_TREE_DROP_OFF_V1)
        return group ? CUI_BRIDGE_INVALID_STATE : CUI_BRIDGE_OK;
    if (drag->group == group)
        return CUI_BRIDGE_OK;
    if (group && !app->tree_transfers) {
        app->tree_transfers = calloc(cui_core_dispatch_capacity(), sizeof *app->tree_transfers);
        if (!app->tree_transfers)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    if (drag->state.source) {
        drag->state.cancelled = true;
        drag->state.dragging = false;
        drag->state.preview = (cui_tree_drop_target){0};
    }
    drag->group = group;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_tree_set_selection_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                   uint32_t mode, const cui_bridge_node *selected,
                                                   uint32_t count) {
    cui_bridge_node_record *tree;
    cui_bridge_status status = bridge_valid_node(app, handle, &tree);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (tree->kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    if (mode > CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1 || (count && !selected) ||
        (mode == CUI_BRIDGE_TREE_SINGLE_SELECTION_V1 && count > 1))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (count > BRIDGE_TREE_ITEM_LIMIT)
        return CUI_BRIDGE_CAPACITY;

    cui_id keys[BRIDGE_TREE_ITEM_LIMIT];
    cui_tree_selection staged;
    (void)cui_tree_selection_init(&staged, keys, BRIDGE_TREE_ITEM_LIMIT);
    for (uint32_t i = 0; i < count; ++i) {
        cui_bridge_node_record *item = bridge_node(app, selected[i]);
        if (!item)
            return CUI_BRIDGE_STALE_HANDLE;
        if (item->kind != CUI_BRIDGE_ITEM || item->parent != handle.slot ||
            cui_tree_selection_contains(&staged, item->id))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        (void)cui_tree_selection_set(&staged, item->id, true);
    }

    if (mode == CUI_BRIDGE_TREE_SINGLE_SELECTION_V1) {
        free(tree->tree_selection);
        tree->tree_selection = NULL;
        tree->value = count ? selected[0].slot : 0;
    } else {
        bridge_tree_selection *owned = tree->tree_selection;
        if (!owned) {
            owned = malloc(sizeof *owned);
            if (!owned)
                return CUI_BRIDGE_OUT_OF_MEMORY;
            if (!app->tree_memberships) {
                app->tree_memberships = calloc(app->max_events, sizeof *app->tree_memberships);
                if (!app->tree_memberships) {
                    free(owned);
                    return CUI_BRIDGE_OUT_OF_MEMORY;
                }
            }
            (void)cui_tree_selection_init(&owned->set, owned->keys, BRIDGE_TREE_ITEM_LIMIT);
            tree->tree_selection = owned;
        }
        memcpy(owned->keys, keys, staged.count * sizeof *keys);
        owned->set.count = staged.count;
        tree->value = 0;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_tree_get_selection_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                   uint32_t *mode, cui_bridge_node *selected,
                                                   uint32_t capacity, uint32_t *required_count) {
    cui_bridge_node_record *tree;
    cui_bridge_status status = bridge_valid_node(app, handle, &tree);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (tree->kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    if (!mode || !required_count || (capacity && !selected))
        return CUI_BRIDGE_INVALID_ARGUMENT;

    const bridge_tree_selection *multiple = tree->tree_selection;
    const uint32_t single = (uint32_t)tree->value;
    cui_bridge_node snapshot[BRIDGE_TREE_ITEM_LIMIT];
    uint32_t count = 0;
    for (uint32_t slot = tree->first_child; slot; slot = app->nodes[slot].next_sibling) {
        const cui_bridge_node_record *item = &app->nodes[slot];
        if (multiple ? cui_tree_selection_contains(&multiple->set, item->id) : slot == single)
            snapshot[count++] = (cui_bridge_node){slot, item->generation};
    }
    *required_count = count;
    if (capacity < count)
        return CUI_BRIDGE_CAPACITY;
    if (count)
        memcpy(selected, snapshot, count * sizeof *selected);
    *mode = multiple ? CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1 : CUI_BRIDGE_TREE_SINGLE_SELECTION_V1;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_tree_reveal_item_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 cui_bridge_node target,
                                                 cui_bridge_tree_reveal_alignment_v1 alignment,
                                                 uint32_t expand_ancestors) {
    cui_bridge_node_record *tree;
    cui_bridge_status status = bridge_valid_node(app, handle, &tree);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (tree->kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    static const cui_tree_reveal_alignment alignments[] = {
        [CUI_BRIDGE_TREE_REVEAL_NEAREST_V1] = CUI_TREE_REVEAL_NEAREST,
        [CUI_BRIDGE_TREE_REVEAL_TOP_V1] = CUI_TREE_REVEAL_TOP,
        [CUI_BRIDGE_TREE_REVEAL_CENTER_V1] = CUI_TREE_REVEAL_CENTER,
        [CUI_BRIDGE_TREE_REVEAL_BOTTOM_V1] = CUI_TREE_REVEAL_BOTTOM,
    };
    if (alignment >= sizeof alignments / sizeof *alignments || expand_ancestors > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const cui_bridge_node_record *item = bridge_node(app, target);
    if (!item)
        return CUI_BRIDGE_STALE_HANDLE;
    if (item->kind != CUI_BRIDGE_ITEM || item->parent != handle.slot)
        return CUI_BRIDGE_INVALID_ARGUMENT;

    tree->tree_reveal_item = target;
    tree->tree_reveal_alignment = alignments[alignment];
    tree->tree_reveal_expand = expand_ancestors != 0;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_tree_set_filter_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                const char *query_utf8) {
    _Static_assert((unsigned)CUI_BRIDGE_TREE_FILTER_MAX_BYTES_V1 ==
                       (unsigned)CUI_TREE_FILTER_MAX_BYTES,
                   "Tree filter limits must agree");
    cui_bridge_node_record *tree;
    cui_bridge_status status = bridge_valid_node(app, handle, &tree);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (tree->kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    size_t length;
    status = bridge_utf8_limit(query_utf8, CUI_BRIDGE_TREE_FILTER_MAX_BYTES_V1, &length);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!tree->tree_filter) {
        if (!length)
            return CUI_BRIDGE_OK;
        tree->tree_filter = malloc(CUI_BRIDGE_TREE_FILTER_MAX_BYTES_V1 + 1);
        if (!tree->tree_filter)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    } else if (!strcmp(tree->tree_filter, query_utf8))
        return CUI_BRIDGE_OK;
    memcpy(tree->tree_filter, query_utf8, length + 1);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_tree_item_set_branch_state_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle,
                                                           cui_bridge_tree_branch_state_v1 state) {
    cui_bridge_node_record *item;
    cui_bridge_status status = bridge_valid_node(app, handle, &item);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (item->kind != CUI_BRIDGE_ITEM || app->nodes[item->parent].kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    static const cui_tree_branch_state hints[] = {
        [CUI_BRIDGE_TREE_BRANCH_AUTO_V1] = CUI_TREE_BRANCH_AUTO,
        [CUI_BRIDGE_TREE_BRANCH_UNLOADED_V1] = CUI_TREE_BRANCH_UNLOADED,
        [CUI_BRIDGE_TREE_BRANCH_LOADING_V1] = CUI_TREE_BRANCH_LOADING,
    };
    if (state >= sizeof hints / sizeof hints[0])
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (item->tree_branch_state != hints[state]) {
        item->tree_branch_state = hints[state];
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_tree_item_set_row_height_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle, float height) {
    cui_bridge_node_record *item;
    cui_bridge_status status = bridge_valid_node(app, handle, &item);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (item->kind != CUI_BRIDGE_ITEM || app->nodes[item->parent].kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    if (height != 0 && (!isfinite(height) || height < 1 || height > 4096))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (item->tree_item_row_height != height) {
        item->tree_item_row_height = height;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_tree_item_content_create_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle,
                                                         const char *key_utf8,
                                                         cui_bridge_node *out_content) {
    cui_bridge_node_record *item;
    cui_bridge_status status = bridge_valid_node(app, handle, &item);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (item->kind != CUI_BRIDGE_ITEM || app->nodes[item->parent].kind != CUI_BRIDGE_TREE ||
        item->item_content)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_node_create(app, handle, CUI_BRIDGE_ROW, key_utf8, BRIDGE_PASSIVE_ITEM_CONTENT,
                              out_content);
}
cui_bridge_status cui_bridge_tree_item_append_child_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       const char *key_utf8,
                                                       cui_bridge_node *out_child) {
    cui_bridge_node_record *item;
    cui_bridge_status status = bridge_valid_node(app, handle, &item);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (item->kind != CUI_BRIDGE_ITEM || app->nodes[item->parent].kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    if (item->step_status == 63)
        return CUI_BRIDGE_CAPACITY;
    cui_bridge_node tree = {item->parent, app->nodes[item->parent].generation};
    uint32_t before = item->next_sibling;
    while (before && app->nodes[before].step_status > item->step_status)
        before = app->nodes[before].next_sibling;
    status = bridge_node_create_at(app, tree, CUI_BRIDGE_ITEM, key_utf8, 0, before, out_child);
    if (status == CUI_BRIDGE_OK) {
        app->nodes[out_child->slot].step_status = item->step_status + 1;
        cui_invalidate(app->ui);
    }
    return status;
}
typedef struct {
    uint32_t slot, depth;
} bridge_tree_order_item;

typedef struct {
    bridge_tree_order_item items[BRIDGE_TREE_ITEM_LIMIT];
    size_t count;
} bridge_tree_order;

static bool bridge_tree_read_order(const cui_bridge_app *app, uint32_t tree,
                                   bridge_tree_order *order) {
    uint32_t max_depth = 0;
    for (uint32_t slot = app->nodes[tree].first_child; slot; slot = app->nodes[slot].next_sibling) {
        uint32_t depth = app->nodes[slot].step_status;
        if (order->count == BRIDGE_TREE_ITEM_LIMIT || depth > max_depth || depth > 63)
            return false;
        order->items[order->count++] = (bridge_tree_order_item){slot, depth};
        max_depth = depth + 1;
    }
    return true;
}

static size_t bridge_tree_order_index(const bridge_tree_order *order, uint32_t slot) {
    for (size_t i = 0; i < order->count; ++i)
        if (order->items[i].slot == slot)
            return i;
    return SIZE_MAX;
}

static size_t bridge_tree_subtree_end(const bridge_tree_order *order, size_t root) {
    size_t end = root + 1;
    while (end < order->count && order->items[end].depth > order->items[root].depth)
        ++end;
    return end;
}

static void bridge_tree_apply_order(cui_bridge_app *app, uint32_t tree,
                                    const bridge_tree_order *order) {
    cui_bridge_node_record *owner = &app->nodes[tree];
    owner->first_child = order->count ? order->items[0].slot : 0;
    owner->last_child = order->count ? order->items[order->count - 1].slot : 0;
    for (size_t i = 0; i < order->count; ++i) {
        cui_bridge_node_record *item = &app->nodes[order->items[i].slot];
        item->parent = tree;
        item->step_status = order->items[i].depth;
        item->next_sibling = i + 1 < order->count ? order->items[i + 1].slot : 0;
    }
}

static void bridge_tree_forget_transferred_items(cui_bridge_app *app, uint32_t tree,
                                                 const bridge_tree_order *moving) {
    cui_bridge_node_record *owner = &app->nodes[tree];
    for (size_t i = 0; i < moving->count; ++i) {
        uint32_t slot = moving->items[i].slot;
        if (owner->tree_selection)
            (void)cui_tree_selection_set(&owner->tree_selection->set, app->nodes[slot].id, false);
        if (owner->value == slot)
            owner->value = 0;
        if (owner->tree_reveal_item.slot == slot)
            owner->tree_reveal_item = (cui_bridge_node){0};
    }
}

static bool bridge_tree_order_changed(const bridge_tree_order *before,
                                      const bridge_tree_order *after) {
    if (before->count != after->count)
        return true;
    for (size_t i = 0; i < before->count; ++i)
        if (before->items[i].slot != after->items[i].slot ||
            before->items[i].depth != after->items[i].depth)
            return true;
    return false;
}

static cui_bridge_status bridge_tree_move_items(cui_bridge_app *app, const cui_bridge_node *items,
                                                uint32_t item_count, cui_bridge_node anchor_handle,
                                                cui_bridge_tree_move_placement_v1 placement,
                                                bool allow_transfer) {
    if (placement > CUI_BRIDGE_TREE_MOVE_INTO_V1 || !items || !item_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (item_count > BRIDGE_TREE_ITEM_LIMIT)
        return CUI_BRIDGE_CAPACITY;

    cui_bridge_node_record *first, *anchor;
    cui_bridge_status status = bridge_valid_node(app, items[0], &first);
    if (status != CUI_BRIDGE_OK)
        return status;
    uint32_t source_tree = first->parent;
    if (first->kind != CUI_BRIDGE_ITEM || app->nodes[source_tree].kind != CUI_BRIDGE_TREE)
        return CUI_BRIDGE_INVALID_STATE;
    status = bridge_valid_node(app, anchor_handle, &anchor);
    if (status != CUI_BRIDGE_OK)
        return status;
    bool at_root = anchor->kind == CUI_BRIDGE_TREE;
    uint32_t target_tree = at_root ? anchor_handle.slot : anchor->parent;
    bool transfer = target_tree != source_tree;
    if ((transfer && !allow_transfer) || (at_root && placement != CUI_BRIDGE_TREE_MOVE_INTO_V1) ||
        (!at_root &&
         (anchor->kind != CUI_BRIDGE_ITEM || app->nodes[target_tree].kind != CUI_BRIDGE_TREE)))
        return CUI_BRIDGE_INVALID_ARGUMENT;

    bridge_tree_order source = {0}, destination = {0};
    if (!bridge_tree_read_order(app, source_tree, &source) ||
        (transfer && !bridge_tree_read_order(app, target_tree, &destination)))
        return CUI_BRIDGE_INVALID_STATE;
    const bridge_tree_order *target = transfer ? &destination : &source;
    size_t at = at_root ? SIZE_MAX : bridge_tree_order_index(target, anchor_handle.slot);
    if (!at_root && at == SIZE_MAX)
        return CUI_BRIDGE_INVALID_STATE;
    size_t insert = at_root ? target->count
                    : placement == CUI_BRIDGE_TREE_MOVE_BEFORE_V1
                        ? at
                        : bridge_tree_subtree_end(target, at);
    int target_depth =
        at_root ? 0 : (int)target->items[at].depth + (placement == CUI_BRIDGE_TREE_MOVE_INTO_V1);

    bool requested[BRIDGE_TREE_ITEM_LIMIT] = {0}, moved[BRIDGE_TREE_ITEM_LIMIT] = {0};
    for (uint32_t i = 0; i < item_count; ++i) {
        const cui_bridge_node_record *item = bridge_node(app, items[i]);
        if (!item)
            return CUI_BRIDGE_STALE_HANDLE;
        if (item->parent != source_tree || item->kind != CUI_BRIDGE_ITEM)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        size_t from = bridge_tree_order_index(&source, items[i].slot);
        if (from == SIZE_MAX)
            return CUI_BRIDGE_INVALID_STATE;
        if (requested[from])
            return CUI_BRIDGE_INVALID_ARGUMENT;
        requested[from] = true;
    }

    bridge_tree_order moving = {0};
    for (size_t i = 0; i < source.count; ++i) {
        if (!requested[i])
            continue;
        size_t end = bridge_tree_subtree_end(&source, i);
        if (!transfer && at >= i && at < end)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        int delta = target_depth - (int)source.items[i].depth;
        for (size_t j = i; j < end; ++j) {
            int depth = (int)source.items[j].depth + delta;
            if (depth > 63)
                return CUI_BRIDGE_CAPACITY;
            moved[j] = true;
            moving.items[moving.count++] =
                (bridge_tree_order_item){source.items[j].slot, (uint32_t)depth};
        }
        i = end - 1; /* A requested descendant already travels with this root. */
    }
    if (transfer && destination.count + moving.count > BRIDGE_TREE_ITEM_LIMIT)
        return CUI_BRIDGE_CAPACITY;

    bridge_tree_order result = {0};
    for (size_t i = 0; i <= target->count; ++i) {
        if (i == insert) {
            memcpy(result.items + result.count, moving.items, moving.count * sizeof(*moving.items));
            result.count += moving.count;
        }
        if (i < target->count && (transfer || !moved[i]))
            result.items[result.count++] = target->items[i];
    }

    if (transfer) {
        bridge_tree_order remaining = {0};
        for (size_t i = 0; i < source.count; ++i)
            if (!moved[i])
                remaining.items[remaining.count++] = source.items[i];
        bridge_tree_apply_order(app, source_tree, &remaining);
        bridge_tree_forget_transferred_items(app, source_tree, &moving);
    } else if (!bridge_tree_order_changed(&source, &result)) {
        return CUI_BRIDGE_OK;
    }
    bridge_tree_apply_order(app, target_tree, &result);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_tree_item_move_v1(cui_bridge_app *app, cui_bridge_node item,
                                               cui_bridge_node anchor,
                                               cui_bridge_tree_move_placement_v1 placement) {
    return bridge_tree_move_items(app, &item, 1, anchor, placement, false);
}

cui_bridge_status cui_bridge_tree_items_move_v1(cui_bridge_app *app, const cui_bridge_node *items,
                                                uint32_t count, cui_bridge_node anchor,
                                                cui_bridge_tree_move_placement_v1 placement) {
    return bridge_tree_move_items(app, items, count, anchor, placement, true);
}

cui_bridge_status cui_bridge_attachment_set_actions_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t actions) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_ATTACHMENT)
        return CUI_BRIDGE_INVALID_STATE;
    const uint32_t allowed = CUI_BRIDGE_ATTACHMENT_OPEN_V1 | CUI_BRIDGE_ATTACHMENT_REMOVE_V1 |
                             CUI_BRIDGE_ATTACHMENT_RETRY_V1;
    if (actions & ~allowed)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->attachment_actions = actions;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_attachment_slot_create_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t role, const char *key,
                                                       float preferred_width,
                                                       cui_bridge_node *out_slot) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_ATTACHMENT)
        return CUI_BRIDGE_INVALID_STATE;
    bool actions = role == CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1;
    if (!out_slot || role < CUI_BRIDGE_ATTACHMENT_SLOT_MEDIA_V1 ||
        role > CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1 ||
        (actions ? !(preferred_width > 0 && preferred_width <= 4096) : preferred_width != 0))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
        if (app->nodes[child].attachment_role == role)
            return CUI_BRIDGE_INVALID_STATE;
    status = bridge_node_create(app, handle, actions ? CUI_BRIDGE_ROW : CUI_BRIDGE_COLUMN, key,
                                role, out_slot);
    if (status == CUI_BRIDGE_OK) {
        app->nodes[out_slot->slot].visual_width = preferred_width;
        cui_invalidate(app->ui);
    }
    return status;
}
_Static_assert(sizeof(cui_bridge_message_style_v1) == 28 &&
                   offsetof(cui_bridge_message_style_v1, max_body_width) == 20,
               "Message style v1 wire layout");
_Static_assert((int)CUI_BRIDGE_MESSAGE_ERROR_V1 == (int)CUI_BUBBLE_ERROR &&
                   (int)CUI_BRIDGE_MESSAGE_END_V1 == (int)CUI_MESSAGE_END &&
                   (int)CUI_BRIDGE_MESSAGE_INSET_OFF_V1 == (int)CUI_MESSAGE_INSET_OFF,
               "Message style wire values");

cui_bridge_status cui_bridge_message_set_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  uint32_t size,
                                                  const cui_bridge_message_style_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_MESSAGE)
        return CUI_BRIDGE_INVALID_STATE;
    if (!style && !size) {
        free(node->message_style);
        node->message_style = NULL;
    } else {
        if (!style || size != sizeof(*style) || (style->flags & ~CUI_BRIDGE_MESSAGE_LIST_ITEM_V1) ||
            style->alignment > CUI_BRIDGE_MESSAGE_END_V1 ||
            style->body > CUI_BRIDGE_MESSAGE_PLAIN_V1 ||
            style->header_inset > CUI_BRIDGE_MESSAGE_INSET_OFF_V1 ||
            style->footer_inset > CUI_BRIDGE_MESSAGE_INSET_OFF_V1 ||
            !(style->max_body_width >= 0 && style->max_body_width <= 4096) ||
            !(style->avatar_width >= 0 && style->avatar_width <= 512))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!node->message_style) {
            node->message_style = malloc(sizeof(*style));
            if (!node->message_style)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        *node->message_style = *style;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_message_slot_create_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t role, const char *key,
                                                    cui_bridge_node *out_slot) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_MESSAGE)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out_slot || role < CUI_BRIDGE_MESSAGE_AVATAR_V1 || role > CUI_BRIDGE_MESSAGE_FOOTER_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
        if (app->nodes[child].message_slot_role == role)
            return CUI_BRIDGE_INVALID_STATE;
    return bridge_node_create(app, handle, CUI_BRIDGE_COLUMN, key, BRIDGE_MESSAGE_SLOT_BASE + role,
                              out_slot);
}

static cui_message_scroller_state *bridge_message_scroller_create(size_t count) {
    return cui_message_scroller_create((cui_message_scroller_config){
        .capacity = BRIDGE_MESSAGE_ROWS, .item_count = count, .estimated_height = 64});
}

cui_bridge_status cui_bridge_message_scroller_enable_anchor_edits_v1(cui_bridge_app *app,
                                                                     cui_bridge_node handle) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->message_anchor_edits)
        return CUI_BRIDGE_OK;
    if (node->kind != CUI_BRIDGE_MESSAGE_SCROLLER || node->message_scroller)
        return CUI_BRIDGE_INVALID_STATE;
    size_t count;
    (void)bridge_child_link(node, 0, &count);
    node->message_scroller = bridge_message_scroller_create(count);
    if (!node->message_scroller)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    node->message_anchor_edits = true;
    return CUI_BRIDGE_OK;
}

cui_bridge_status
cui_bridge_message_scroller_insert_row_v1(cui_bridge_app *app, cui_bridge_node handle,
                                          cui_bridge_node before, cui_bridge_kind kind,
                                          const char *key_utf8, cui_bridge_node *out_row) {
    cui_bridge_node_record *node, *reference;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!node->message_anchor_edits)
        return CUI_BRIDGE_INVALID_STATE;
    if (kind != CUI_BRIDGE_MESSAGE && kind != CUI_BRIDGE_ITEM)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    status = bridge_valid_node(app, before, &reference);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (reference->parent != handle.slot)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_node_create_at(app, handle, kind, key_utf8, 0, before.slot, out_row);
}

cui_bridge_status cui_bridge_message_scroller_move_row_v1(cui_bridge_app *app,
                                                          cui_bridge_node handle,
                                                          cui_bridge_node row,
                                                          cui_bridge_node before) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!node->message_anchor_edits)
        return CUI_BRIDGE_INVALID_STATE;
    bool append = !before.slot && !before.generation;
    cui_bridge_node_record *moving = bridge_node(app, row);
    const cui_bridge_node_record *next = append ? NULL : bridge_node(app, before);
    if (!moving || (!append && !next))
        return CUI_BRIDGE_STALE_HANDLE;
    if (moving->parent != handle.slot || (next && next->parent != handle.slot))
        return CUI_BRIDGE_INVALID_STATE;
    if (moving == next || moving->next_sibling == before.slot)
        return CUI_BRIDGE_OK;

    size_t from_index, before_index;
    uint32_t *from_link = bridge_child_link(node, row.slot, &from_index);
    uint32_t *before_link = bridge_child_link(node, before.slot, &before_index);
    if (!*from_link || (!append && !*before_link) ||
        !cui_message_scroller_move_before(node->message_scroller, from_index, before_index))
        return CUI_BRIDGE_CORE_ERROR;
    *from_link = moving->next_sibling;
    moving->next_sibling = *before_link;
    *before_link = row.slot;
    if (append) {
        node->last_child = row.slot;
    } else if (node->last_child == row.slot) {
        for (uint32_t slot = node->first_child; slot; slot = app->nodes[slot].next_sibling)
            node->last_child = slot;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_message_boundary(cui_bridge_app *app, uint32_t parent,
                                                 cui_bridge_node boundary) {
    if (!boundary.slot && !boundary.generation)
        return CUI_BRIDGE_OK;
    const cui_bridge_node_record *row = bridge_node(app, boundary);
    if (!row)
        return CUI_BRIDGE_STALE_HANDLE;
    return row->parent == parent ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}

static void bridge_message_removed_slots(const cui_bridge_app *app, uint32_t first,
                                         uint32_t past_last, bool *removed) {
    for (uint32_t slot = first; slot != past_last; slot = app->nodes[slot].next_sibling)
        removed[slot] = true;
    if (first == past_last)
        return;
    for (uint32_t slot = 1; slot <= app->max_nodes; ++slot) {
        if (!app->nodes[slot].live)
            continue;
        for (uint32_t parent = app->nodes[slot].parent; parent; parent = app->nodes[parent].parent)
            if (removed[parent]) {
                removed[slot] = true;
                break;
            }
    }
}

typedef struct {
    uint32_t slot;
    cui_bridge_kind kind;
    bridge_node_strings strings;
} bridge_message_row_addition;

static cui_bridge_status bridge_message_stage_rows(const cui_bridge_app *app, const bool *removed,
                                                   const cui_bridge_message_scroller_row_v1 *rows,
                                                   uint32_t count,
                                                   bridge_message_row_addition *staged) {
    uint32_t available = 0;
    for (uint32_t slot = 1; slot <= app->max_nodes && available < count; ++slot)
        if ((!app->nodes[slot].live || removed[slot]) && app->nodes[slot].generation != UINT32_MAX)
            staged[available++].slot = slot;
    if (available != count || count > UINT64_MAX - app->next_id)
        return CUI_BRIDGE_CAPACITY;
    for (uint32_t i = 0; i < count; ++i) {
        const cui_bridge_message_scroller_row_v1 *row = &rows[i];
        size_t length;
        if (row->kind != CUI_BRIDGE_ITEM && row->kind != CUI_BRIDGE_MESSAGE)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!bridge_utf8(row->key_utf8, &length) || !length)
            return CUI_BRIDGE_INVALID_UTF8;
        for (uint32_t j = 0; j < i; ++j)
            if (strcmp(staged[j].strings.key, row->key_utf8) == 0)
                return CUI_BRIDGE_INVALID_ARGUMENT;
        for (uint32_t slot = 1; slot <= app->max_nodes; ++slot)
            if (app->nodes[slot].live && !removed[slot] &&
                strcmp(app->nodes[slot].key, row->key_utf8) == 0)
                return CUI_BRIDGE_INVALID_ARGUMENT;

        staged[i].kind = (cui_bridge_kind)row->kind;
        bridge_node_strings *strings = &staged[i].strings;
        cui_bridge_status status = bridge_copy(row->key_utf8, &strings->key);
        if (status == CUI_BRIDGE_OK)
            status = bridge_copy(row->text_utf8 ? row->text_utf8 : "", &strings->text);
        if (status == CUI_BRIDGE_OK)
            status = bridge_copy(row->detail_utf8 ? row->detail_utf8 : "", &strings->detail);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_message_scroller_splice_rows_v1(
    cui_bridge_app *app, cui_bridge_node handle, cui_bridge_node first, cui_bridge_node past_last,
    uint32_t row_size, const cui_bridge_message_scroller_row_v1 *rows, uint32_t count,
    cui_bridge_node *out_rows) {
    cui_bridge_node_record *scroller;
    cui_bridge_status status = bridge_valid_node(app, handle, &scroller);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!scroller->message_anchor_edits ||
        !bridge_editable_lineage(app, handle.slot, scroller->settings_description_content != 0))
        return CUI_BRIDGE_INVALID_STATE;
    if (row_size != sizeof(*rows) || (count && (!rows || !out_rows)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    status = bridge_message_boundary(app, handle.slot, first);
    if (status == CUI_BRIDGE_OK)
        status = bridge_message_boundary(app, handle.slot, past_last);
    if (status != CUI_BRIDGE_OK)
        return status;

    size_t begin, end;
    uint32_t *link = bridge_child_link(scroller, first.slot, &begin);
    const uint32_t *end_link = bridge_child_link(scroller, past_last.slot, &end);
    if (*link != first.slot || *end_link != past_last.slot)
        return CUI_BRIDGE_CORE_ERROR;
    if (begin > end)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (begin == end && !count)
        return CUI_BRIDGE_OK;
    const size_t current = cui_message_scroller_count(scroller->message_scroller);
    if (end > current)
        return CUI_BRIDGE_CORE_ERROR;
    if (count > BRIDGE_MESSAGE_ROWS - (current - (end - begin)))
        return CUI_BRIDGE_CAPACITY;
    if (count) {
        size_t depth = 1;
        for (uint32_t slot = handle.slot; slot; slot = app->nodes[slot].parent)
            if (++depth > CUI_BRIDGE_MAX_DEPTH)
                return CUI_BRIDGE_CAPACITY;
    }

    bool removed[BRIDGE_NODE_LIMIT + 1] = {0};
    bridge_message_removed_slots(app, first.slot, past_last.slot, removed);
    bridge_message_row_addition staged[BRIDGE_MESSAGE_ROWS] = {0};
    status = bridge_message_stage_rows(app, removed, rows, count, staged);
    if (status == CUI_BRIDGE_OK &&
        !cui_message_scroller_splice(scroller->message_scroller, begin, end, count))
        status = CUI_BRIDGE_CORE_ERROR;
    if (status != CUI_BRIDGE_OK) {
        for (uint32_t i = 0; i < count; ++i) {
            free(staged[i].strings.key);
            free(staged[i].strings.text);
            free(staged[i].strings.detail);
        }
        return status;
    }

    *link = past_last.slot;
    for (uint32_t slot = first.slot; slot != past_last.slot;) {
        uint32_t next = app->nodes[slot].next_sibling;
        bridge_remove_subtree(app, slot);
        slot = next;
    }
    for (uint32_t i = 0; i < count; ++i) {
        const bridge_message_row_addition *addition = &staged[i];
        uint32_t slot = addition->slot;
        bridge_node_initialize(app, slot, handle.slot, addition->kind, addition->strings);
        *link = slot;
        link = &app->nodes[slot].next_sibling;
        out_rows[i] = (cui_bridge_node){slot, app->nodes[slot].generation};
    }
    *link = past_last.slot;
    scroller->last_child = 0;
    for (uint32_t slot = scroller->first_child; slot; slot = app->nodes[slot].next_sibling)
        scroller->last_child = slot;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static bool bridge_message_jump_string(const char *value, size_t capacity, size_t *length) {
    return memchr(value, 0, capacity) &&
           bridge_utf8_limit(value, capacity - 1, length) == CUI_BRIDGE_OK;
}

static bool bridge_message_jump_valid(const cui_bridge_message_jump_v1 *config) {
    if ((config->flags & ~CUI_BRIDGE_MESSAGE_JUMP_HIDDEN_V1) ||
        config->focus_mode > CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1 || !isfinite(config->width) ||
        config->width < 0 || config->width > 4096 || !isfinite(config->height) ||
        config->height < 0 || config->height > 4096 || !isfinite(config->font_size) ||
        config->font_size < 0 || config->font_size > 4096)
        return false;
    size_t length;
    if (!bridge_message_jump_string(config->text, sizeof config->text, &length) ||
        !bridge_message_jump_string(config->label, sizeof config->label, &length) ||
        !bridge_message_jump_string(config->icon_key, sizeof config->icon_key, &length))
        return false;
    return !length || cui_icon_query((cui_str){config->icon_key, length}) == CUI_ICON_EMBEDDED;
}

cui_bridge_status
cui_bridge_message_scroller_configure_jump_v1(cui_bridge_app *app, cui_bridge_node handle,
                                              uint32_t size,
                                              const cui_bridge_message_jump_v1 *config) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_MESSAGE_SCROLLER)
        return CUI_BRIDGE_INVALID_STATE;
    if (size != (config ? sizeof *config : 0) || (config && !bridge_message_jump_valid(config)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!config) {
        free(node->message_jump);
        node->message_jump = NULL;
    } else {
        if (!node->message_jump) {
            node->message_jump = malloc(sizeof *config);
            if (!node->message_jump)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        *node->message_jump = *config;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_message_scroller_scroll_to_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle,
                                                           cui_bridge_node row) {
    cui_bridge_node_record *node, *target;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!node->message_anchor_edits)
        return CUI_BRIDGE_INVALID_STATE;
    if (!row.slot && !row.generation) {
        cui_message_scroller_to_end(node->message_scroller);
    } else {
        status = bridge_valid_node(app, row, &target);
        if (status != CUI_BRIDGE_OK)
            return status;
        if (target->parent != handle.slot)
            return CUI_BRIDGE_INVALID_STATE;
        size_t index;
        if (!*bridge_child_link(node, row.slot, &index) ||
            !cui_message_scroller_to_item(node->message_scroller, index))
            return CUI_BRIDGE_CORE_ERROR;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_message_scroller_set_scroll_notifications_v1(cui_bridge_app *app,
                                                                          cui_bridge_node handle,
                                                                          uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_MESSAGE_SCROLLER)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->message_capture_scroll = enabled != 0;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_message_scroller_get_following_v1(cui_bridge_app *app,
                                                               cui_bridge_node handle,
                                                               uint32_t *following) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_MESSAGE_SCROLLER)
        return CUI_BRIDGE_INVALID_STATE;
    if (!following)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *following = !node->message_reading_history;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_set_stepper_visual(cui_bridge_app *app, cui_bridge_node handle,
                                                uint32_t enabled, uint32_t vertical,
                                                uint32_t density) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_STEPPER)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1 || vertical > 1 || density > CUI_STEPPER_DENSITY_LG)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->stepper_layout >= BRIDGE_STEPPER_FILL)
        cui_invalidate(app->ui);
    node->stepper_layout = enabled ? BRIDGE_STEPPER_FIXED : BRIDGE_STEPPER_BUTTONS;
    node->stepper_vertical = vertical != 0;
    node->stepper_density = density;
    return CUI_BRIDGE_OK;
}
static cui_bridge_status bridge_set_stepper_fill(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t vertical, uint32_t density, float width,
                                                 float height, bridge_stepper_layout layout) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_STEPPER)
        return CUI_BRIDGE_INVALID_STATE;
    if (vertical > 1 || density > CUI_STEPPER_DENSITY_LG || !isfinite(width) || !isfinite(height) ||
        width < 0 || height < 0 || width > 4096 || height > 4096)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->stepper_layout = layout;
    node->stepper_vertical = vertical != 0;
    node->stepper_density = density;
    node->visual_width = width;
    node->visual_height = height;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_stepper_fill(cui_bridge_app *app, cui_bridge_node handle,
                                              uint32_t vertical, uint32_t density, float width,
                                              float height) {
    return bridge_set_stepper_fill(app, handle, vertical, density, width, height,
                                   BRIDGE_STEPPER_FILL);
}
cui_bridge_status cui_bridge_set_stepper_wrapped_fill_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle, uint32_t vertical,
                                                         uint32_t density, float width,
                                                         float height) {
    return bridge_set_stepper_fill(app, handle, vertical, density, width, height,
                                   BRIDGE_STEPPER_WRAPPED_FILL);
}
cui_bridge_status cui_bridge_set_stepper_centered_fill_v1(cui_bridge_app *app,
                                                          cui_bridge_node handle, uint32_t vertical,
                                                          uint32_t density, float width,
                                                          float height) {
    return bridge_set_stepper_fill(app, handle, vertical, density, width, height,
                                   BRIDGE_STEPPER_CENTERED_FILL);
}
static cui_bridge_status bridge_copy_image_rgba(cui_bridge_node_record *node, const uint8_t *pixels,
                                                uint32_t width, uint32_t height, uint32_t stride,
                                                uint32_t byte_count) {
    if (!pixels || !width || !height || width > 2048 || height > 2048 || stride < width * 4u ||
        (uint64_t)stride * height > UINT32_C(16777216) || byte_count != (uint64_t)stride * height)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    unsigned char *copy = malloc(byte_count);
    if (!copy)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    memcpy(copy, pixels, byte_count);
    free(node->image_pixels);
    node->image_pixels = copy;
    node->image_frame = (cui_image_frame){.pixels = copy,
                                          .width = width,
                                          .height = height,
                                          .stride = stride,
                                          .revision = node->image_frame.revision + 1};
    cui_image_state_reset(&node->image_state);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_image_rgba(cui_bridge_app *app, cui_bridge_node handle,
                                            const uint8_t *pixels, uint32_t width, uint32_t height,
                                            uint32_t stride, uint32_t byte_count) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_IMAGE && !(node->kind == CUI_BRIDGE_ITEM && node->parent &&
                                            app->nodes[node->parent].kind == CUI_BRIDGE_STEPPER))
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_copy_image_rgba(node, pixels, width, height, stride, byte_count);
}

cui_bridge_status cui_bridge_attachment_set_preview_rgba_v1(cui_bridge_app *app,
                                                            cui_bridge_node handle,
                                                            const uint8_t *pixels, uint32_t width,
                                                            uint32_t height, uint32_t stride,
                                                            uint32_t byte_count) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_ATTACHMENT)
        return CUI_BRIDGE_INVALID_STATE;
    if (!pixels) {
        if (width || height || stride || byte_count)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        free(node->image_pixels);
        node->image_pixels = NULL;
        node->image_frame = (cui_image_frame){.revision = node->image_frame.revision + 1};
        cui_image_state_reset(&node->image_state);
    } else {
        status = bridge_copy_image_rgba(node, pixels, width, height, stride, byte_count);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_time(cui_bridge_app *app, cui_bridge_node handle,
                                      cui_bridge_time value) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TIME_FIELD)
        return CUI_BRIDGE_INVALID_STATE;
    if (value.hour > 23 || value.minute > 59 || value.second > 59)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->time = (cui_time){value.hour, value.minute, value.second};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_get_time(cui_bridge_app *app, cui_bridge_node handle,
                                      cui_bridge_time *out_time) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TIME_FIELD)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out_time)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out_time = (cui_bridge_time){node->time.hour, node->time.minute, node->time.second};
    return CUI_BRIDGE_OK;
}
static uint32_t bridge_pack_color(cui_color color) {
    return ((uint32_t)color.r << 24) | ((uint32_t)color.g << 16) | ((uint32_t)color.b << 8) |
           color.a;
}
static cui_color bridge_unpack_color(uint32_t rgba) {
    return (cui_color){(uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8),
                       (uint8_t)rgba};
}
static cui_color_hsla_value bridge_color_hsla_value(cui_color color) {
    cui_color_hsla_value value = {.present = true};
    (void)cui_color_hsla_from_color(color, &value.color);
    return value;
}

cui_bridge_status
cui_bridge_color_picker_set_popup_v1(cui_bridge_app *app, cui_bridge_node handle,
                                     const cui_bridge_color_picker_popup_config_v1 *config) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_COLOR_PICKER)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_color_popup *popup = node->color_popup;
    if (!config) {
        if (popup) {
            cui_overlay_close(app->ui, &popup->state.overlay);
            bridge_free_color_popup(popup);
            node->color_popup = NULL;
            cui_invalidate(app->ui);
        }
        return CUI_BRIDGE_OK;
    }
    const uint32_t known =
        CUI_BRIDGE_COLOR_PICKER_POPUP_HSLA_V1 | CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1;
    if (config->struct_size != sizeof *config || config->flags & ~known ||
        config->palette_count > CUI_BRIDGE_COLOR_PICKER_PALETTE_LIMIT_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!popup) {
        popup = calloc(1, sizeof *popup);
        if (!popup)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        if (cui_color_hsla_entry_private_replace(&popup->state.entry,
                                                 bridge_color_hsla_value(node->color), true,
                                                 true) != CUI_COLOR_HSLA_ENTRY_OK) {
            bridge_free_color_popup(popup);
            return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        node->color_popup = popup;
    }
    popup->palette_count = config->palette_count;
    popup->flags = config->flags;
    for (uint32_t i = 0; i < popup->palette_count; ++i)
        popup->palette[i] =
            bridge_color_hsla_value(bridge_unpack_color(config->palette_rgba[i])).color;
    /* Reevaluate the preview if this replacement changes the hovered swatch. */
    popup->state.hovered_slot = 0;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_set_color_rgba(cui_bridge_app *app, cui_bridge_node handle,
                                            uint32_t rgba) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_COLOR_PICKER)
        return CUI_BRIDGE_INVALID_STATE;
    cui_color color = bridge_unpack_color(rgba);
    if (node->color_popup) {
        if (cui_color_hsla_entry_private_replace(&node->color_popup->state.entry,
                                                 bridge_color_hsla_value(color), true,
                                                 true) != CUI_COLOR_HSLA_ENTRY_OK)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        node->color_popup->state.hovered_slot = 0;
        cui_invalidate(app->ui);
    }
    node->color = color;
    node->value = rgba;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_get_color_rgba(cui_bridge_app *app, cui_bridge_node handle,
                                            uint32_t *out_rgba) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_COLOR_PICKER)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out_rgba)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out_rgba = bridge_pack_color(node->color);
    return CUI_BRIDGE_OK;
}
static const cui_date_locale *bridge_date_presentation_locale(uint32_t locale) {
    static const cui_date_locale_kind builtins[] = {
        CUI_DATE_LOCALE_EN_US, CUI_DATE_LOCALE_EN_GB, CUI_DATE_LOCALE_IT, CUI_DATE_LOCALE_FR,
        CUI_DATE_LOCALE_DE,    CUI_DATE_LOCALE_ES,    CUI_DATE_LOCALE_JA};
    return locale ? cui_date_locale_builtin(builtins[locale - 1]) : NULL;
}

cui_bridge_status
cui_bridge_set_date_presentation_v1(cui_bridge_app *app, cui_bridge_node handle,
                                    const cui_bridge_date_presentation_v1 *config) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CALENDAR && node->kind != CUI_BRIDGE_DATE_PICKER &&
        !node->date_time)
        return CUI_BRIDGE_INVALID_STATE;
    if (config) {
        const uint32_t valid_flags = CUI_BRIDGE_DATE_PRESENTATION_MINIMAL_V1 |
                                     CUI_BRIDGE_DATE_PRESENTATION_HIDE_FOCUS_RING_V1;
        if (config->struct_size != sizeof *config ||
            config->schema_version != CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1 ||
            config->locale > CUI_BRIDGE_DATE_LOCALE_JA_V1 ||
            config->pattern_length > sizeof config->pattern || (config->flags & ~valid_flags) ||
            (node->kind == CUI_BRIDGE_CALENDAR && (config->flags || config->pattern_length)))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (config->pattern_length) {
            cui_str pattern = {config->pattern, config->pattern_length};
            const cui_date_locale *locale = bridge_date_presentation_locale(config->locale);
            for (int month = 1; month <= 12; ++month) {
                cui_date date = {2000, month, 28};
                size_t bytes = node->date_time
                                   ? cui_date_time_format_pattern(date, (cui_time){23, 59, 59},
                                                                  locale, pattern, NULL, 0)
                                   : cui_date_format_pattern(date, locale, pattern, NULL, 0);
                if (!bytes)
                    return CUI_BRIDGE_INVALID_ARGUMENT;
            }
        }
    }
    if (config && (config->locale || config->flags || config->pattern_length)) {
        if (!node->date_presentation) {
            node->date_presentation = malloc(sizeof *node->date_presentation);
            if (!node->date_presentation)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        cui_bridge_date_presentation_v1 *owned = node->date_presentation;
        *owned = (cui_bridge_date_presentation_v1){.struct_size = config->struct_size,
                                                   .schema_version = config->schema_version,
                                                   .locale = config->locale,
                                                   .flags = config->flags,
                                                   .pattern_length = config->pattern_length};
        memcpy(owned->pattern, config->pattern, config->pattern_length);
    } else {
        free(node->date_presentation);
        node->date_presentation = NULL;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static bool bridge_date_blackout(void *user, cui_date date) {
    const bridge_date_availability *policy = user;
    size_t low = 0, high = policy->blackout_count;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        const cui_date_selection *span = &policy->blackouts[middle];
        if (cui_date_compare(date, span->start) < 0)
            high = middle;
        else if (cui_date_compare(date, span->end) > 0)
            low = middle + 1;
        else
            return true;
    }
    return false;
}

static cui_calendar_options bridge_date_policy_options(bridge_date_availability *policy) {
    if (!policy)
        return (cui_calendar_options){0};
    return (cui_calendar_options){.minimum = policy->minimum,
                                  .maximum = policy->maximum,
                                  .is_disabled =
                                      policy->blackout_count ? bridge_date_blackout : NULL,
                                  .disabled_user = policy};
}

static cui_calendar_options bridge_calendar_options(const cui_bridge_node_record *node) {
    cui_calendar_options options = bridge_date_policy_options(node->date_availability);
    options.disabled = node->disabled;
    options.range = node->date_picker_range;
    if (node->date_presentation)
        options.locale = bridge_date_presentation_locale(node->date_presentation->locale);
    return options;
}

static bool bridge_date_range_available(bridge_date_availability *policy,
                                        cui_date_selection dates) {
    cui_calendar_options options = bridge_date_policy_options(policy);
    const cui_date empty = {0};
    return (!cui_date_compare(dates.start, empty) ||
            cui_calendar_date_enabled(dates.start, options)) &&
           (!cui_date_compare(dates.end, empty) || cui_calendar_date_enabled(dates.end, options));
}

static cui_date bridge_date_first_available(const bridge_date_availability *policy) {
    cui_date candidate = cui_date_valid(policy->minimum) ? policy->minimum : (cui_date){1, 1, 1};
    for (uint32_t i = 0; i < policy->blackout_count; ++i) {
        const cui_date_selection *span = &policy->blackouts[i];
        if (cui_date_compare(candidate, span->start) < 0)
            break;
        if (cui_date_compare(candidate, span->end) <= 0)
            candidate = cui_date_add_days(span->end, 1);
        if (!cui_date_valid(candidate))
            return (cui_date){0};
    }
    if (cui_date_valid(policy->maximum) && cui_date_compare(candidate, policy->maximum) > 0)
        return (cui_date){0};
    return candidate;
}

static cui_date bridge_date_browse_anchor(bridge_date_availability *policy, cui_date cursor) {
    if (cui_calendar_date_enabled(cursor, bridge_date_policy_options(policy)))
        return cursor;
    return bridge_date_first_available(policy);
}

static int bridge_compare_blackout_start(const void *left, const void *right) {
    const cui_date_selection *a = left, *b = right;
    return cui_date_compare(a->start, b->start);
}

cui_bridge_status cui_bridge_set_date_availability_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      const cui_bridge_date_availability_v1 *config,
                                                      const cui_bridge_date_range_v1 *blackouts) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CALENDAR && node->kind != CUI_BRIDGE_DATE_PICKER &&
        !node->date_time)
        return CUI_BRIDGE_INVALID_STATE;

    bridge_date_availability *next = NULL;
    if (!config) {
        if (blackouts)
            return CUI_BRIDGE_INVALID_ARGUMENT;
    } else {
        if (config->struct_size != sizeof *config ||
            config->schema_version != CUI_BRIDGE_DATE_AVAILABILITY_VERSION_V1 ||
            config->blackout_count > CUI_BRIDGE_DATE_BLACKOUT_LIMIT_V1 ||
            (!!config->blackout_count != !!blackouts))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        cui_date minimum = {config->minimum.year, config->minimum.month, config->minimum.day};
        cui_date maximum = {config->maximum.year, config->maximum.month, config->maximum.day};
        bool has_min = cui_date_valid(minimum), has_max = cui_date_valid(maximum);
        const cui_date empty = {0};
        if ((!has_min && cui_date_compare(minimum, empty)) ||
            (!has_max && cui_date_compare(maximum, empty)) ||
            (has_min && has_max && cui_date_compare(minimum, maximum) > 0))
            return CUI_BRIDGE_INVALID_ARGUMENT;

        cui_date_selection spans[CUI_BRIDGE_DATE_BLACKOUT_LIMIT_V1];
        for (uint32_t i = 0; i < config->blackout_count; ++i) {
            cui_bridge_date_range_v1 span = blackouts[i];
            cui_date start = {span.start.year, span.start.month, span.start.day};
            cui_date end = {span.end.year, span.end.month, span.end.day};
            if (!cui_date_valid(start) || !cui_date_valid(end) || cui_date_compare(start, end) > 0)
                return CUI_BRIDGE_INVALID_ARGUMENT;
            spans[i] = (cui_date_selection){start, end};
        }
        qsort(spans, config->blackout_count, sizeof *spans, bridge_compare_blackout_start);
        uint32_t used = 0;
        for (uint32_t i = 0; i < config->blackout_count; ++i) {
            cui_date_selection *previous = used ? &spans[used - 1] : NULL;
            if (!previous || cui_date_compare(spans[i].start, previous->end) > 0)
                spans[used++] = spans[i];
            else if (cui_date_compare(spans[i].end, previous->end) > 0)
                previous->end = spans[i].end;
        }
        if (has_min || has_max || used) {
            next = malloc(sizeof *next + used * sizeof *spans);
            if (!next)
                return CUI_BRIDGE_OUT_OF_MEMORY;
            next->minimum = minimum;
            next->maximum = maximum;
            next->blackout_count = used;
            memcpy(next->blackouts, spans, used * sizeof *spans);
        }
    }
    if (!next && !node->date_availability)
        return CUI_BRIDGE_OK;
    cui_date_selection dates = node->date_time
                                   ? (cui_date_selection){.start = node->date_time->value.date}
                                   : node->date_selection;
    if (!bridge_date_range_available(next, dates)) {
        free(next);
        return CUI_BRIDGE_INVALID_STATE;
    }

    free(node->date_availability);
    node->date_availability = next;
    cui_date_picker_state *picker =
        node->date_time ? &node->date_time->state.actions.picker : &node->date_picker_state;
    cui_calendar_state *calendar =
        node->kind == CUI_BRIDGE_CALENDAR ? &node->calendar_state : &picker->calendar;
    cui_date anchor = dates.start;
    if (next && !cui_date_valid(anchor))
        anchor = bridge_date_browse_anchor(next, calendar->cursor);
    cui_calendar_init(calendar, anchor);
    if (node->kind != CUI_BRIDGE_CALENDAR) {
        cui_overlay_close(app->ui, &picker->overlay);
        picker->calendar.selecting_end =
            node->date_picker_range && cui_date_valid(dates.start) && !cui_date_valid(dates.end);
        node->date_picker_range_refocus = false;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_date_is_available_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  cui_bridge_date value, uint32_t *out_available) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CALENDAR && node->kind != CUI_BRIDGE_DATE_PICKER &&
        !node->date_time)
        return CUI_BRIDGE_INVALID_STATE;
    cui_date date = {value.year, value.month, value.day};
    if (!out_available || !cui_date_valid(date))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out_available =
        cui_calendar_date_enabled(date, bridge_date_policy_options(node->date_availability));
    return CUI_BRIDGE_OK;
}

static bool bridge_date_action_label(char *out, const char *bytes, uint32_t length) {
    if (!length || length > CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1)
        return false;
    memcpy(out, bytes, length);
    out[length] = 0;
    size_t actual;
    return bridge_utf8(out, &actual) && actual == length;
}

cui_bridge_status
cui_bridge_date_picker_set_actions_v1(cui_bridge_app *app, cui_bridge_node handle,
                                      const cui_bridge_date_picker_actions_config_v1 *config,
                                      const cui_bridge_date_picker_preset_v1 *presets) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATE_PICKER)
        return CUI_BRIDGE_INVALID_STATE;
    if ((!config && presets) ||
        (config &&
         (config->struct_size != sizeof *config ||
          config->schema_version != CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1 ||
          config->cleanable > 1 || config->delete_policy > CUI_BRIDGE_DATE_PICKER_DELETE_SCOPE_V1 ||
          config->preset_count > CUI_BRIDGE_DATE_PICKER_PRESET_LIMIT_V1 ||
          (!!config->preset_count != !!presets) ||
          (config->clear_label_length && !config->cleanable))))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_date_actions *owned = NULL;
    if (config && (config->preset_count || config->cleanable || config->delete_policy)) {
        bridge_date_actions pending = {.cleanable = config->cleanable,
                                       .delete_policy = config->delete_policy,
                                       .preset_count = config->preset_count,
                                       .clear_label_length = sizeof "Clear date" - 1,
                                       .clear_label = "Clear date"};
        if (config->clear_label_length) {
            if (!bridge_date_action_label(pending.clear_label, config->clear_label,
                                          config->clear_label_length))
                return CUI_BRIDGE_INVALID_ARGUMENT;
            pending.clear_label_length = config->clear_label_length;
        }
        for (uint32_t i = 0; i < config->preset_count; ++i) {
            const cui_bridge_date_picker_preset_v1 *preset = &presets[i];
            bridge_date_preset *copy = &pending.presets[i];
            cui_date start = {preset->dates.start.year, preset->dates.start.month,
                              preset->dates.start.day};
            cui_date end = {preset->dates.end.year, preset->dates.end.month, preset->dates.end.day};
            bool range = cui_date_compare(end, (cui_date){0}) != 0;
            if (!cui_date_valid(start) ||
                (range && (!cui_date_valid(end) || cui_date_compare(start, end) > 0)) ||
                !bridge_date_action_label(copy->label, preset->label, preset->label_length))
                return CUI_BRIDGE_INVALID_ARGUMENT;
            copy->value = (cui_date_picker_value){.dates = {start, end},
                                                  .shape = range ? CUI_DATE_PICKER_RANGE
                                                                 : CUI_DATE_PICKER_SINGLE};
            copy->label_length = preset->label_length;
        }
        if (app->next_id > UINT64_MAX - 1 - config->preset_count)
            return CUI_BRIDGE_CAPACITY;
        owned = malloc(sizeof *owned);
        if (!owned)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        pending.clear_id = app->next_id++;
        for (uint32_t i = 0; i < pending.preset_count; ++i)
            pending.presets[i].id = app->next_id++;
        *owned = pending;
    }
    if (owned || node->date_actions)
        cui_overlay_close(app->ui, &node->date_picker_state.overlay);
    free(node->date_actions);
    node->date_actions = owned;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static cui_id bridge_date_entry_id(const cui_bridge_node_record *node) {
    const bridge_date_entry *entry = node->date_entry;
    return node->date_picker_range ? entry->range_id : entry->single_id;
}

static bool bridge_date_entry_text_valid(const char *bytes, uint32_t length) {
    return length <= CUI_BRIDGE_DATE_PICKER_ENTRY_TEXT_BYTES_V1 &&
           cui_edit_valid_utf8((cui_str){bytes, length});
}

cui_bridge_status
cui_bridge_date_picker_set_entry_v1(cui_bridge_app *app, cui_bridge_node handle,
                                    const cui_bridge_date_picker_entry_config_v1 *config) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATE_PICKER)
        return CUI_BRIDGE_INVALID_STATE;
    bridge_date_entry *entry = NULL;
    if (config) {
        if (config->struct_size != sizeof *config ||
            config->schema_version != CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1 ||
            !bridge_date_entry_text_valid(config->name, config->name_length) ||
            !bridge_date_entry_text_valid(config->invalid_message, config->invalid_message_length))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (app->next_id > UINT64_MAX - 2)
            return CUI_BRIDGE_CAPACITY;
        entry = malloc(sizeof *entry);
        if (!entry)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        entry->single_id = app->next_id++;
        entry->range_id = app->next_id++;
        entry->config = *config;
    }
    free(node->date_entry);
    node->date_entry = entry;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_date_picker_entry_bounds_v1(cui_bridge_app *app,
                                                         cui_bridge_node handle,
                                                         cui_bridge_rect *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_rect bounds;
    if (!node->date_entry ||
        !cui_core_completed_box_bounds(app->ui, bridge_date_entry_id(node), &bounds) ||
        bounds.w <= 0 || bounds.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out = (cui_bridge_rect){bounds.x, bounds.y, bounds.w, bounds.h};
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_date_picker_set_popup_events_v1(cui_bridge_app *app,
                                                             cui_bridge_node picker,
                                                             uint32_t enabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, picker, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATE_PICKER && !node->date_time)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->date_picker_popup_events = enabled != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_date_picker_set_range_v1(cui_bridge_app *app, cui_bridge_node picker,
                                                      const cui_bridge_date_range_v1 *range) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, picker, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATE_PICKER)
        return CUI_BRIDGE_INVALID_STATE;
    if (!range && !node->date_picker_range)
        return CUI_BRIDGE_OK;

    cui_date start = node->date_selection.start;
    cui_date end = {0};
    const cui_date absent = {0};
    if (range) {
        start = (cui_date){range->start.year, range->start.month, range->start.day};
        end = (cui_date){range->end.year, range->end.month, range->end.day};
        bool start_valid = cui_date_valid(start), end_valid = cui_date_valid(end);
        if ((!start_valid && cui_date_compare(start, absent)) ||
            (!end_valid && cui_date_compare(end, absent)) ||
            (end_valid && (!start_valid || cui_date_compare(start, end) > 0)))
            return CUI_BRIDGE_INVALID_ARGUMENT;
    } else if (!cui_date_valid(start)) {
        start = (cui_date){2000, 1, 1};
        if (node->date_availability &&
            !cui_calendar_date_enabled(start,
                                       bridge_date_policy_options(node->date_availability))) {
            start = bridge_date_first_available(node->date_availability);
            if (!cui_date_valid(start))
                return CUI_BRIDGE_INVALID_STATE;
        }
    }
    if (!bridge_date_range_available(node->date_availability, (cui_date_selection){start, end}))
        return CUI_BRIDGE_INVALID_ARGUMENT;

    if (node->date_picker_range != (range != NULL)) {
        cui_overlay_close(app->ui, &node->date_picker_state.overlay);
        if (node->date_actions)
            node->date_actions->state.submitted_clear = false;
    }
    node->date_picker_range = range != NULL;
    node->date_selection = (cui_date_selection){.start = start, .end = end};
    node->value = (double)start.year * 10000 + start.month * 100 + start.day;
    cui_date anchor = start;
    if (node->date_availability && !cui_date_valid(anchor))
        anchor = bridge_date_browse_anchor(node->date_availability,
                                           node->date_picker_state.calendar.cursor);
    cui_calendar_init(&node->date_picker_state.calendar, anchor);
    node->date_picker_state.calendar.selecting_end =
        range && cui_date_valid(start) && !cui_date_valid(end);
    node->date_picker_range_refocus = node->date_picker_state.overlay.open && !node->disabled;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_date_picker_get_range_v1(cui_bridge_app *app, cui_bridge_node picker,
                                                      cui_bridge_date_range_v1 *out_range) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, picker, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DATE_PICKER || !node->date_picker_range)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out_range)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_date start = node->date_selection.start, end = node->date_selection.end;
    *out_range = (cui_bridge_date_range_v1){.start = {start.year, start.month, start.day},
                                            .end = {end.year, end.month, end.day}};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_date(cui_bridge_app *app, cui_bridge_node handle,
                                      cui_bridge_date value) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CALENDAR &&
        (node->kind != CUI_BRIDGE_DATE_PICKER || node->date_picker_range))
        return CUI_BRIDGE_INVALID_STATE;
    cui_date date = {value.year, value.month, value.day};
    if (!cui_calendar_date_enabled(date, bridge_date_policy_options(node->date_availability)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->date_selection = (cui_date_selection){.start = date};
    node->value = (double)date.year * 10000 + date.month * 100 + date.day;
    cui_calendar_init(&node->calendar_state, date);
    cui_calendar_init(&node->date_picker_state.calendar, date);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_get_date(cui_bridge_app *app, cui_bridge_node handle,
                                      cui_bridge_date *out_date) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CALENDAR &&
        (node->kind != CUI_BRIDGE_DATE_PICKER || node->date_picker_range))
        return CUI_BRIDGE_INVALID_STATE;
    if (!out_date)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_date date = node->date_selection.start;
    *out_date = (cui_bridge_date){date.year, date.month, date.day};
    return CUI_BRIDGE_OK;
}

static bool bridge_civil_time_valid(cui_bridge_time time) {
    return time.hour < 24 && time.minute < 60 && time.second < 60;
}

static cui_date_time_value bridge_civil_value(cui_bridge_date_time_v1 value) {
    return (cui_date_time_value){.date = {value.date.year, value.date.month, value.date.day},
                                 .time = {value.time.hour, value.time.minute, value.time.second}};
}

static cui_bridge_date_time_v1 bridge_civil_snapshot(cui_date_time_value value) {
    return (cui_bridge_date_time_v1){
        .date = {value.date.year, value.date.month, value.date.day},
        .time = {value.time.hour, value.time.minute, value.time.second}};
}

cui_bridge_status
cui_bridge_date_time_picker_configure_v1(cui_bridge_app *app, cui_bridge_node handle,
                                         const cui_bridge_date_time_picker_config_v1 *config,
                                         const cui_bridge_date_time_picker_preset_v1 *presets) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_date_time *owned = node->date_time;
    if (!owned)
        return CUI_BRIDGE_INVALID_STATE;
    const cui_bridge_date_time_picker_config_v1 defaults = {0};
    if (!config) {
        if (presets)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        config = &defaults;
    } else {
        const uint32_t flags =
            CUI_BRIDGE_DATE_TIME_TWELVE_HOUR_V1 | CUI_BRIDGE_DATE_TIME_CLEANABLE_V1;
        if (config->struct_size != sizeof *config ||
            config->schema_version != CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1 ||
            config->precision > CUI_BRIDGE_DATE_TIME_SECOND_V1 || (config->flags & ~flags) ||
            !bridge_civil_time_valid(config->default_time) ||
            config->delete_policy > CUI_BRIDGE_DATE_PICKER_DELETE_SCOPE_V1 ||
            config->preset_count > CUI_BRIDGE_DATE_PICKER_PRESET_LIMIT_V1 ||
            (!!config->preset_count != !!presets) ||
            config->time_label_length > sizeof config->time_label ||
            config->clear_label_length > sizeof config->clear_label ||
            !cui_edit_valid_utf8((cui_str){config->time_label, config->time_label_length}) ||
            !cui_edit_valid_utf8((cui_str){config->clear_label, config->clear_label_length}))
            return CUI_BRIDGE_INVALID_ARGUMENT;
    }
    bridge_date_time_preset pending[CUI_BRIDGE_DATE_PICKER_PRESET_LIMIT_V1] = {0};
    for (uint32_t i = 0; i < config->preset_count; ++i) {
        const cui_bridge_date_time_picker_preset_v1 *preset = &presets[i];
        bridge_date_time_preset *copy = &pending[i];
        copy->value = bridge_civil_value(preset->value);
        if (!cui_date_valid(copy->value.date) || preset->has_time > 1 ||
            (preset->has_time && !bridge_civil_time_valid(preset->value.time)) ||
            !bridge_date_action_label(copy->label, preset->label, preset->label_length))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        copy->has_time = preset->has_time != 0;
        copy->label_length = preset->label_length;
    }
    bool clear = (config->flags & CUI_BRIDGE_DATE_TIME_CLEANABLE_V1) || config->delete_policy;
    if (app->next_id > UINT64_MAX - clear - config->preset_count)
        return CUI_BRIDGE_CAPACITY;
    owned->config = *config;
    owned->clear_id = clear ? app->next_id++ : 0;
    for (uint32_t i = 0; i < config->preset_count; ++i)
        pending[i].id = app->next_id++;
    memcpy(owned->presets, pending, sizeof pending);
    owned->state.time_field = (cui_time_state){0};
    owned->state.actions.submitted_clear = false;
    cui_overlay_close(app->ui, &owned->state.actions.picker.overlay);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_date_time_picker_set_value_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle,
                                                           const cui_bridge_date_time_v1 *value) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    bridge_date_time *owned = node->date_time;
    if (!owned)
        return CUI_BRIDGE_INVALID_STATE;
    if (!value || !bridge_civil_time_valid(value->time))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_date_time_value next = bridge_civil_value(*value);
    if (!bridge_date_range_available(node->date_availability,
                                     (cui_date_selection){.start = next.date}))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!cui_date_compare(next.date, (cui_date){0})) {
        cui_bridge_time time = owned->config.default_time;
        next.time = (cui_time){time.hour, time.minute, time.second};
    }
    if (owned->config.precision == CUI_BRIDGE_DATE_TIME_MINUTE_V1)
        next.time.second = 0;
    if (!cui_date_time_picker_assign(&owned->state, &owned->value, next))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (cui_date_valid(next.date))
        cui_calendar_init(&owned->state.actions.picker.calendar, next.date);
    cui_overlay_close(app->ui, &owned->state.actions.picker.overlay);
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_date_time_picker_get_value_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle,
                                                           cui_bridge_date_time_v1 *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!node->date_time)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out = bridge_civil_snapshot(node->date_time->value);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_date_time_picker_time_bounds_v1(cui_bridge_app *app,
                                                             cui_bridge_node handle,
                                                             uint32_t segment,
                                                             cui_bridge_rect *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!node->date_time)
        return CUI_BRIDGE_INVALID_STATE;
    if (segment > 3 || !out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_id time = cui_date_time_picker_time_id(node->id);
    cui_rect bounds;
    if (!node->date_time->state.actions.picker.overlay.open ||
        !cui_core_completed_box_bounds(app->ui, cui_time_segment_id(time, segment), &bounds) ||
        bounds.w <= 0 || bounds.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out = (cui_bridge_rect){bounds.x, bounds.y, bounds.w, bounds.h};
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_set_value(cui_bridge_app *app, cui_bridge_node handle, double value) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind == CUI_BRIDGE_ITEM && node->parent &&
        app->nodes[node->parent].kind == CUI_BRIDGE_RESIZABLE) {
        if (!isfinite(value) || value < 100 || value > 4096)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        cui_bridge_node_record *group = &app->nodes[node->parent];
        if (group->resizable_state)
            for (size_t i = 0; i < group->resizable_state->count; i++)
                if (group->resizable_state->slots[i].id == node->id) {
                    (void)cui_resizable_resize_panel(group->resizable_state, i, (float)value);
                    for (uint32_t child = group->first_child; child;
                         child = app->nodes[child].next_sibling)
                        for (size_t j = 0; j < group->resizable_state->count; j++)
                            if (group->resizable_state->slots[j].id == app->nodes[child].id)
                                app->nodes[child].value = group->resizable_state->slots[j].size;
                    return CUI_BRIDGE_OK;
                }
        node->value = value;
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_VIRTUAL_LIST) {
        if (!isfinite(value) || value < 0 || value > 1000000)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        *bridge_virtual_offset(node) = (float)value;
        node->virtual_scroll_requested = true;
        node->value = value;
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_MESSAGE_SCROLLER) {
        if (!isfinite(value) || value < 0 || value > 1000000)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!node->message_scroller)
            return CUI_BRIDGE_INVALID_STATE;
        return cui_message_scroller_scroll(node->message_scroller, value) ? CUI_BRIDGE_OK
                                                                          : CUI_BRIDGE_CORE_ERROR;
    }
    if (node->kind != CUI_BRIDGE_SLIDER && node->kind != CUI_BRIDGE_PROGRESS &&
        node->kind != CUI_BRIDGE_NUMBER_INPUT && node->kind != CUI_BRIDGE_PAGINATION &&
        node->kind != CUI_BRIDGE_RATING && node->kind != CUI_BRIDGE_ATTACHMENT)
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_PAGINATION || node->kind == CUI_BRIDGE_RATING) {
        if (!isfinite(value) || value < (node->kind == CUI_BRIDGE_PAGINATION ? 1 : 0) ||
            value > node->total || (node->kind == CUI_BRIDGE_PAGINATION && floor(value) != value))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        node->value = value;
        return CUI_BRIDGE_OK;
    }
    if (!isfinite(value) || value < node->minimum || value > node->maximum)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->value = value;
    return CUI_BRIDGE_OK;
}
typedef struct {
    cui_progress_motion animation;
    double loading_start;
    float duration;
    uint32_t mode;
} bridge_progress_motion;

cui_bridge_status cui_bridge_progress_set_motion_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t mode, float duration) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_PROGRESS)
        return CUI_BRIDGE_INVALID_STATE;
    if (mode > CUI_BRIDGE_PROGRESS_INDETERMINATE_V1 || !isfinite(duration) || duration < 0 ||
        duration > 60 || (mode != CUI_BRIDGE_PROGRESS_ANIMATED_V1 && duration != 0))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_progress_motion *motion = bridge_control_motion(app, handle.slot);
    if (mode == CUI_BRIDGE_PROGRESS_IMMEDIATE_V1) {
        if (!motion)
            return CUI_BRIDGE_OK;
        bridge_clear_control_motion(app, handle.slot);
    } else {
        if (!motion) {
            if (!bridge_allocate_control_motion(app, handle.slot, sizeof *motion))
                return CUI_BRIDGE_OUT_OF_MEMORY;
            motion = bridge_control_motion(app, handle.slot);
        }
        if (motion->mode == mode && motion->duration == duration)
            return CUI_BRIDGE_OK;
        if (motion->mode != mode)
            *motion =
                (bridge_progress_motion){.mode = mode, .loading_start = cui_frame_time(app->ui)};
        motion->duration = duration;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_set_range(cui_bridge_app *app, cui_bridge_node handle, double minimum,
                                       double maximum, double step) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_SLIDER && node->kind != CUI_BRIDGE_NUMBER_INPUT)
        return CUI_BRIDGE_INVALID_STATE;
    if (!isfinite(minimum) || !isfinite(maximum) || !isfinite(step) || minimum >= maximum ||
        step <= 0 ||
        (node->kind == CUI_BRIDGE_SLIDER &&
         (minimum < -16777216.0 || maximum > 16777216.0 || step > 16777216.0)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->minimum = minimum;
    node->maximum = maximum;
    node->step = step;
    if (node->value < minimum)
        node->value = minimum;
    if (node->value > maximum)
        node->value = maximum;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_get_checked(cui_bridge_app *app, cui_bridge_node handle,
                                         uint32_t *out_checked) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_checked)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!bridge_boolean_kind(node->kind) && node->kind != CUI_BRIDGE_SPEECH)
        return CUI_BRIDGE_INVALID_STATE;
    if (node->kind == CUI_BRIDGE_ITEM &&
        (!node->parent || (app->nodes[node->parent].kind != CUI_BRIDGE_ACCORDION &&
                           app->nodes[node->parent].kind != CUI_BRIDGE_TREE)))
        return CUI_BRIDGE_INVALID_STATE;
    *out_checked = node->checked;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_get_value(cui_bridge_app *app, cui_bridge_node handle,
                                       double *out_value) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_value)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->kind == CUI_BRIDGE_ITEM && node->parent &&
        app->nodes[node->parent].kind == CUI_BRIDGE_RESIZABLE) {
        *out_value = node->value;
        return CUI_BRIDGE_OK;
    }
    if (node->kind != CUI_BRIDGE_SLIDER && node->kind != CUI_BRIDGE_PROGRESS &&
        node->kind != CUI_BRIDGE_NUMBER_INPUT && node->kind != CUI_BRIDGE_PAGINATION &&
        node->kind != CUI_BRIDGE_RATING && node->kind != CUI_BRIDGE_SCROLLABLE &&
        node->kind != CUI_BRIDGE_ATTACHMENT && node->kind != CUI_BRIDGE_MESSAGE_SCROLLER &&
        node->kind != CUI_BRIDGE_VIRTUAL_LIST)
        return CUI_BRIDGE_INVALID_STATE;
    *out_value = node->value;
    return CUI_BRIDGE_OK;
}
static cui_bridge_status bridge_copy_text_out(cui_str value, char *destination, uint32_t capacity,
                                              uint32_t *required_capacity) {
    uint32_t required = (uint32_t)value.length + 1;
    if (capacity < required || !destination) {
        *required_capacity = required;
        return CUI_BRIDGE_CAPACITY;
    }
    memcpy(destination, value.data, value.length);
    destination[value.length] = 0;
    *required_capacity = required;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_get_text(cui_bridge_app *app, cui_bridge_node handle,
                                      char *destination, uint32_t capacity,
                                      uint32_t *required_capacity) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!required_capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->kind < CUI_BRIDGE_LABEL || node->input_password_purpose)
        return CUI_BRIDGE_INVALID_STATE;
    cui_str value = node->kind == CUI_BRIDGE_OTP_INPUT ? cui_otp_value(&node->otp_state)
                    : node->edit && node->kind != CUI_BRIDGE_NUMBER_INPUT
                        ? cui_edit_get_text(node->edit)
                        : cui_string(node->text);
    return bridge_copy_text_out(value, destination, capacity, required_capacity);
}
cui_bridge_status cui_bridge_input_copy_password_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    char *destination, uint32_t capacity,
                                                    uint32_t *required_capacity) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!required_capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!node->input_password_purpose)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_copy_text_out(cui_edit_get_text(node->edit), destination, capacity,
                                required_capacity);
}
cui_bridge_status cui_bridge_text_view_copy_selection(cui_bridge_app *app, cui_bridge_node handle,
                                                      char *destination, uint32_t capacity,
                                                      uint32_t *required_capacity) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TEXT_VIEW)
        return CUI_BRIDGE_INVALID_STATE;
    if (!required_capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!node->text_view) {
        *required_capacity = 1;
        return CUI_BRIDGE_INVALID_STATE;
    }
    size_t length = 0;
    cui_text_view_error result = cui_text_view_copy_selection(
        &node->text_view->state, CUI_TEXT_VIEW_COPY_PLAIN, destination, capacity, &length);
    *required_capacity = (uint32_t)length + 1;
    if (result == CUI_TEXT_VIEW_OK)
        return CUI_BRIDGE_OK;
    return result == CUI_TEXT_VIEW_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_CORE_ERROR;
}
cui_bridge_status cui_bridge_text_view_select(cui_bridge_app *app, cui_bridge_node handle,
                                              uint32_t anchor, uint32_t cursor) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TEXT_VIEW)
        return CUI_BRIDGE_INVALID_STATE;
    if (!node->text_view)
        return CUI_BRIDGE_INVALID_STATE;
    cui_str rendered = cui_text_view_rendered_text(&node->text_view->state);
    if (anchor > rendered.length || cursor > rendered.length ||
        (anchor < rendered.length && ((unsigned char)rendered.data[anchor] & 0xc0) == 0x80) ||
        (cursor < rendered.length && ((unsigned char)rendered.data[cursor] & 0xc0) == 0x80))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    (void)cui_text_view_select(&node->text_view->state, anchor, cursor);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_queue_text(cui_bridge_app *app, const char *text_utf8) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    size_t length = 0;
    if (!bridge_utf8(text_utf8, &length))
        return CUI_BRIDGE_INVALID_UTF8;
    cui_event event = {.type = CUI_EVENT_TEXT, .text_data = text_utf8, .text_length = length};
    return cui_queue_event(app->ui, event) ? CUI_BRIDGE_OK : CUI_BRIDGE_CAPACITY;
}
cui_bridge_status cui_bridge_set_gap(cui_bridge_app *app, cui_bridge_node handle, float gap) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if ((node->kind != CUI_BRIDGE_ROW && node->kind != CUI_BRIDGE_COLUMN) || !isfinite(gap) ||
        gap < 0 || gap > 4096)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->in_dock_toolbar && node->gap != gap)
        bridge_dock_toolbar_relayout(node);
    node->gap = gap;
    if (node->table_content || node->sheet_slot || node->in_passive_item_content ||
        node->in_dock_toolbar ||
        node->settings_description_content == BRIDGE_SETTINGS_DESCRIPTION_LIVE)
        cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_text_defaults_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                  float font_size, uint32_t color_rgba,
                                                  uint32_t custom_color) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if ((node->kind != CUI_BRIDGE_ROW && node->kind != CUI_BRIDGE_COLUMN) || !isfinite(font_size) ||
        font_size < 0 || font_size > 4096 || custom_color > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->in_dock_toolbar && node->text_defaults.font_size != font_size)
        bridge_dock_toolbar_relayout(node);
    node->text_defaults =
        (cui_text_defaults){.font_size = font_size,
                            .color = bridge_rgba_color(custom_color ? color_rgba : 0),
                            .custom_color = custom_color != 0};
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_root_padding(cui_bridge_app *app, cui_bridge_node handle,
                                              float padding) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_ROOT_VIEW)
        return CUI_BRIDGE_INVALID_STATE;
    if (!isfinite(padding) || padding < 0 || padding > 256)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->value = padding;
    return CUI_BRIDGE_OK;
}
static cui_bridge_status bridge_button(cui_bridge_app *app, cui_bridge_node handle,
                                       cui_bridge_node_record **out) {
    cui_bridge_status status = bridge_valid_node(app, handle, out);
    if (status != CUI_BRIDGE_OK)
        return status;
    return (*out)->kind == CUI_BRIDGE_BUTTON ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}
_Static_assert((int)CUI_BRIDGE_BUTTON_FOCUS_LEGACY_V1 == (int)CUI_BUTTON_FOCUS_LEGACY &&
                   (int)CUI_BRIDGE_BUTTON_FOCUS_VARIANT_V1 == (int)CUI_BUTTON_FOCUS_VARIANT &&
                   (int)CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1 == (int)CUI_BUTTON_FOCUS_OUTER_RING,
               "Button focus mode values");
cui_bridge_status cui_bridge_set_button_focus_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t mode) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_button(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->parent && app->nodes[node->parent].kind == CUI_BRIDGE_BUTTON_GROUP)
        return CUI_BRIDGE_INVALID_STATE;
    if (mode > CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->button_focus_mode = (uint8_t)mode;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
enum { BRIDGE_BUTTON_PAINT_PHASE_COUNT = CUI_BRIDGE_BUTTON_PAINT_FOCUS_V1 + 1 };
struct bridge_button_paints {
    uint32_t mask;
    cui_bridge_button_paint_v1 layers[BRIDGE_BUTTON_PAINT_PHASE_COUNT];
};
struct bridge_button_group_draw_v2 {
    cui_button_group_surface_v2_workspace workspace;
    cui_button_backgrounds backgrounds[CUI_BUTTON_GROUP_MAX_ITEMS];
};
static bool bridge_ensure_button_group_draw_v2(cui_bridge_app *app) {
    if (!app->button_group_draw_v2)
        app->button_group_draw_v2 = calloc(1, sizeof *app->button_group_draw_v2);
    return app->button_group_draw_v2 != NULL;
}
struct bridge_radio_group_draw_v2 {
    cui_radio_group_background_workspace workspace;
    cui_state_backgrounds items[CUI_RADIO_GROUP_MAX];
};
_Static_assert(sizeof(cui_bridge_button_paint_v1) == 248 &&
                   offsetof(cui_bridge_button_paint_v1, radius) == 32 &&
                   offsetof(cui_bridge_button_paint_v1, opacity) == 52 &&
                   offsetof(cui_bridge_button_paint_v1, shadows) == 56 && CUI_BOX_SHADOW_MAX == 8,
               "Button paint V1 record layout");
_Static_assert((int)CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1 == (int)CUI_BUTTON_STYLE_INSTANCE &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_HOVER_V1 == (int)CUI_BUTTON_STYLE_HOVER &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_ACTIVE_V1 == (int)CUI_BUTTON_STYLE_ACTIVE &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1 == (int)CUI_BUTTON_STYLE_SELECTED &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_DISABLED_V1 == (int)CUI_BUTTON_STYLE_DISABLED &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_FOCUS_V1 == (int)CUI_BUTTON_STYLE_FOCUS,
               "Button paint phase values");
_Static_assert((int)CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 == (int)CUI_BUTTON_PAINT_BACKGROUND &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_BORDER_V1 == (int)CUI_BUTTON_PAINT_BORDER &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_FOREGROUND_V1 == (int)CUI_BUTTON_PAINT_FOREGROUND &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_RADIUS_V1 == (int)CUI_BUTTON_PAINT_RADIUS &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_CORNERS_V1 == (int)CUI_BUTTON_PAINT_CORNERS &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_OPACITY_V1 == (int)CUI_BUTTON_PAINT_OPACITY &&
                   (int)CUI_BRIDGE_BUTTON_PAINT_SHADOWS_V1 == (int)CUI_BUTTON_SURFACE_SHADOWS,
               "Button paint field flags");
static bool bridge_button_paint_valid(const cui_bridge_button_paint_v1 *paint) {
    if (paint->struct_size != sizeof *paint || paint->schema_version != 1 || paint->reserved)
        return false;
    uint32_t fields = paint->fields;
    if (fields & ~((CUI_BRIDGE_BUTTON_PAINT_SHADOWS_V1 << 1) - 1u))
        return false;
    if ((fields & CUI_BRIDGE_BUTTON_PAINT_OPACITY_V1) &&
        (!isfinite(paint->opacity) || paint->opacity < 0 || paint->opacity > 1))
        return false;
    if ((fields & CUI_BRIDGE_BUTTON_PAINT_RADIUS_V1) &&
        (!isfinite(paint->radius) || paint->radius < 0 || paint->radius > 16384))
        return false;
    if (fields & CUI_BRIDGE_BUTTON_PAINT_CORNERS_V1) {
        const float radii[] = {paint->top_left, paint->top_right, paint->bottom_left,
                               paint->bottom_right};
        for (size_t i = 0; i < sizeof radii / sizeof radii[0]; ++i)
            if (!isfinite(radii[i]) || radii[i] < 0 || radii[i] > 16384)
                return false;
    }
    if (fields & CUI_BRIDGE_BUTTON_PAINT_SHADOWS_V1) {
        if (paint->shadow_count > CUI_BOX_SHADOW_MAX)
            return false;
        for (uint32_t i = 0; i < paint->shadow_count; ++i)
            if (!bridge_shadow_layer_valid(paint->shadows[i], (cui_corner_radii){0}))
                return false;
    }
    return true;
}
static cui_bridge_status bridge_button_set_paint(cui_bridge_app *app, cui_bridge_node_record *node,
                                                 uint32_t phase,
                                                 const cui_bridge_button_paint_v1 *paint) {
    if (phase >= BRIDGE_BUTTON_PAINT_PHASE_COUNT || (paint && !bridge_button_paint_valid(paint)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    uint32_t bit = 1u << phase;
    if (paint && paint->fields) {
        if (!node->button_paints) {
            node->button_paints = calloc(1, sizeof *node->button_paints);
            if (!node->button_paints)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        node->button_paints->mask |= bit;
        node->button_paints->layers[phase] = *paint;
    } else {
        if (!node->button_paints || !(node->button_paints->mask & bit))
            return CUI_BRIDGE_OK;
        node->button_paints->mask &= ~bit;
        if (!node->button_paints->mask) {
            free(node->button_paints);
            node->button_paints = NULL;
        }
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_button_set_paint_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t phase,
                                                 const cui_bridge_button_paint_v1 *paint) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_button(app, handle, &node);
    return status == CUI_BRIDGE_OK ? bridge_button_set_paint(app, node, phase, paint) : status;
}

cui_bridge_status
cui_bridge_message_scroller_set_jump_paint_v1(cui_bridge_app *app, cui_bridge_node handle,
                                              uint32_t phase,
                                              const cui_bridge_button_paint_v1 *paint) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_MESSAGE_SCROLLER)
        return CUI_BRIDGE_INVALID_STATE;
    if (phase == CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return bridge_button_set_paint(app, node, phase, paint);
}

static cui_bridge_status bridge_button_group(cui_bridge_app *app, cui_bridge_node handle,
                                             cui_bridge_node_record **out) {
    cui_bridge_status status = bridge_valid_node(app, handle, out);
    if (status != CUI_BRIDGE_OK)
        return status;
    return (*out)->kind == CUI_BRIDGE_BUTTON_GROUP ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}

cui_bridge_status cui_bridge_button_group_set_paint_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t phase,
                                                       const cui_bridge_button_paint_v1 *paint) {
    cui_bridge_node_record *group;
    cui_bridge_status status = bridge_button_group(app, handle, &group);
    return status == CUI_BRIDGE_OK ? bridge_button_set_paint(app, group, phase, paint) : status;
}

static bool bridge_radio_group_item(const cui_bridge_app *app, const cui_bridge_node_record *node) {
    return node->kind == CUI_BRIDGE_ITEM && node->parent &&
           app->nodes[node->parent].kind == CUI_BRIDGE_RADIO_GROUP;
}

static cui_bridge_status bridge_set_state_background(cui_bridge_app *app,
                                                     cui_bridge_node_record *node, uint32_t part,
                                                     uint32_t phase,
                                                     const cui_background *background) {
    size_t count = 1;
    if (node->kind == CUI_BRIDGE_SWITCH || node->kind == CUI_BRIDGE_PROGRESS)
        count = 2;
    else if (node->kind == CUI_BRIDGE_SLIDER_MODEL)
        count = CUI_SLIDER_BACKGROUND_COUNT;
    if (part >= count || phase >= BRIDGE_BUTTON_PAINT_PHASE_COUNT)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_state_background_snapshot *snapshot = node->state_backgrounds;
    const uint32_t bit = 1u << phase;
    if (background) {
        cui_background copy;
        bool valid = false;
        if (background->kind == CUI_BACKGROUND_SOLID)
            valid = cui_background_make_solid(background->solid, &copy);
        else if (background->kind == CUI_BACKGROUND_LINEAR)
            valid = cui_background_make_linear(background->model, background->space,
                                               background->angle_degrees, background->stops[0],
                                               background->stops[1], &copy);
        if (!valid)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        if (!snapshot) {
            snapshot = calloc(count, sizeof *snapshot);
            if (!snapshot)
                return CUI_BRIDGE_OUT_OF_MEMORY;
            bool joined =
                node->kind == CUI_BRIDGE_BUTTON_GROUP ||
                (node->parent && app->nodes[node->parent].kind == CUI_BRIDGE_BUTTON_GROUP);
            if (joined && !bridge_ensure_button_group_draw_v2(app)) {
                free(snapshot);
                return CUI_BRIDGE_OUT_OF_MEMORY;
            }
            if ((node->kind == CUI_BRIDGE_RADIO_GROUP || bridge_radio_group_item(app, node)) &&
                !app->radio_group_draw_v2) {
                app->radio_group_draw_v2 = calloc(1, sizeof *app->radio_group_draw_v2);
                if (!app->radio_group_draw_v2) {
                    free(snapshot);
                    return CUI_BRIDGE_OUT_OF_MEMORY;
                }
            }
            node->state_backgrounds = snapshot;
        }
        snapshot[part].values[phase] = copy;
        snapshot[part].present |= bit;
    } else {
        if (!snapshot || !(snapshot[part].present & bit))
            return CUI_BRIDGE_OK;
        snapshot[part].present &= ~bit;
        unsigned present = 0;
        for (size_t i = 0; i < count; ++i)
            present |= snapshot[i].present;
        if (!present) {
            free(snapshot);
            node->state_backgrounds = NULL;
        }
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_button_set_background_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t phase,
                                                      const cui_background *background) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_button(app, handle, &node);
    return status == CUI_BRIDGE_OK ? bridge_set_state_background(app, node, 0, phase, background)
                                   : status;
}

cui_bridge_status cui_bridge_message_scroller_set_jump_background_v1(
    cui_bridge_app *app, cui_bridge_node handle, uint32_t phase, const cui_background *background) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_MESSAGE_SCROLLER)
        return CUI_BRIDGE_INVALID_STATE;
    if (phase == CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return bridge_set_state_background(app, node, 0, phase, background);
}

cui_bridge_status cui_bridge_button_group_set_background_v1(cui_bridge_app *app,
                                                            cui_bridge_node handle, uint32_t phase,
                                                            const cui_background *background) {
    cui_bridge_node_record *group;
    cui_bridge_status status = bridge_button_group(app, handle, &group);
    return status == CUI_BRIDGE_OK ? bridge_set_state_background(app, group, 0, phase, background)
                                   : status;
}

cui_bridge_status cui_bridge_switch_set_background_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t part, uint32_t phase,
                                                      const cui_background *background) {
    cui_bridge_node_record *control;
    cui_bridge_status status = bridge_valid_node(app, handle, &control);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (control->kind != CUI_BRIDGE_SWITCH)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_set_state_background(app, control, part, phase, background);
}

cui_bridge_status cui_bridge_checkbox_set_background_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                        uint32_t phase,
                                                        const cui_background *background) {
    cui_bridge_node_record *control;
    cui_bridge_status status = bridge_valid_node(app, handle, &control);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (control->kind != CUI_BRIDGE_CHECKBOX)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_set_state_background(app, control, 0, phase, background);
}

cui_bridge_status cui_bridge_toggle_set_background_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t phase,
                                                      const cui_background *background) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TOGGLE)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_set_state_background(app, node, 0, phase, background);
}

cui_bridge_status cui_bridge_toggle_set_appearance_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t variant, uint32_t focus) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_TOGGLE)
        return CUI_BRIDGE_INVALID_STATE;
    if (variant > CUI_BRIDGE_TOGGLE_OUTLINE_V1 || focus > CUI_BRIDGE_TOGGLE_FOCUS_NONE_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->toggle_variant == variant && node->toggle_focus == focus)
        return CUI_BRIDGE_OK;
    node->toggle_variant = (uint8_t)variant;
    node->toggle_focus = (uint8_t)focus;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_radio_set_background_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                     uint32_t phase,
                                                     const cui_background *background) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_RADIO && !bridge_radio_group_item(app, node))
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_set_state_background(app, node, 0, phase, background);
}

cui_bridge_status cui_bridge_radio_group_set_background_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle, uint32_t phase,
                                                           const cui_background *background) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_RADIO_GROUP)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_set_state_background(app, node, 0, phase, background);
}

cui_bridge_status cui_bridge_progress_set_background_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                        uint32_t part,
                                                        const cui_background *brush) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_PROGRESS)
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_set_state_background(app, node, part, CUI_STATE_BACKGROUND_NORMAL, brush);
}

cui_bridge_status cui_bridge_slider_set_background_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t part, uint32_t phase,
                                                      const cui_background *background) {
    bridge_slider_owned *slider;
    cui_bridge_status status = bridge_slider_get(app, handle, &slider);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (part < CUI_BRIDGE_SLIDER_TRACK || part > CUI_BRIDGE_SLIDER_END_THUMB ||
        phase == CUI_STATE_BACKGROUND_SELECTED)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return bridge_set_state_background(app, &app->nodes[slider->slot],
                                       part - CUI_BRIDGE_SLIDER_TRACK, phase, background);
}

static cui_state_backgrounds bridge_state_backgrounds(const cui_state_background_snapshot *shared,
                                                      const cui_state_background_snapshot *local) {
    const cui_background *values[BRIDGE_BUTTON_PAINT_PHASE_COUNT] = {0};
    for (unsigned phase = 0; phase < BRIDGE_BUTTON_PAINT_PHASE_COUNT; ++phase) {
        const uint32_t bit = 1u << phase;
        if (local && (local->present & bit))
            values[phase] = &local->values[phase];
        else if (shared && (shared->present & bit))
            values[phase] = &shared->values[phase];
    }
    return (cui_state_backgrounds){.normal = values[CUI_STATE_BACKGROUND_NORMAL],
                                   .hovered = values[CUI_STATE_BACKGROUND_HOVERED],
                                   .pressed = values[CUI_STATE_BACKGROUND_PRESSED],
                                   .selected = values[CUI_STATE_BACKGROUND_SELECTED],
                                   .disabled = values[CUI_STATE_BACKGROUND_DISABLED],
                                   .focused = values[CUI_STATE_BACKGROUND_FOCUSED]};
}

static cui_switch_backgrounds bridge_switch_backgrounds(const cui_bridge_node_record *node) {
    return (cui_switch_backgrounds){
        .track = bridge_state_backgrounds(
            NULL, &node->state_backgrounds[CUI_BRIDGE_SWITCH_BACKGROUND_TRACK_V1]),
        .thumb = bridge_state_backgrounds(
            NULL, &node->state_backgrounds[CUI_BRIDGE_SWITCH_BACKGROUND_THUMB_V1])};
}

static bool bridge_settings_backgrounds(const cui_setting_item *item,
                                        cui_settings_backgrounds_internal *out) {
    const cui_bridge_node_record *field = item->user;
    if (!field->state_backgrounds)
        return false;
    if (item->kind == CUI_SETTING_SWITCH)
        out->toggle_switch = bridge_switch_backgrounds(field);
    else
        out->checkbox = bridge_state_backgrounds(NULL, field->state_backgrounds);
    return true;
}

_Static_assert(sizeof(cui_bridge_button_group_style_v1) == 20, "ButtonGroup style V1 layout");
_Static_assert(sizeof(cui_bridge_button_group_shell_v1) == 40, "ButtonGroup shell V1 layout");
_Static_assert((int)CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN == (int)CUI_BUTTON_GROUP_MAX_ITEMS,
               "Retained ButtonGroup child limit");

uint32_t cui_bridge_button_group_versions(void) {
    return CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1 | CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1 |
           CUI_BRIDGE_BUTTON_GROUP_SHARED_STYLE_V1 | CUI_BRIDGE_BUTTON_GROUP_SHELL_V1;
}

cui_bridge_status
cui_bridge_button_group_set_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                     const cui_bridge_button_group_style_v1 *style) {
    cui_bridge_node_record *group;
    cui_bridge_status status = bridge_button_group(app, handle, &group);
    if (status != CUI_BRIDGE_OK)
        return status;
    const uint32_t flags = CUI_BRIDGE_BUTTON_GROUP_OVERRIDE_VARIANT_V1 |
                           CUI_BRIDGE_BUTTON_GROUP_COMPACT_V1 | CUI_BRIDGE_BUTTON_GROUP_OUTLINE_V1;
    if (style &&
        (style->struct_size != sizeof *style || style->schema_version != 1 ||
         (style->flags & ~flags) || style->variant > CUI_BRIDGE_BUTTON_GHOST ||
         (style->variant && !(style->flags & CUI_BRIDGE_BUTTON_GROUP_OVERRIDE_VARIANT_V1)) ||
         style->design_size > CUI_BRIDGE_SIZE_9XL))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    group->button_group_style_flags = style ? (uint8_t)style->flags : 0;
    group->variant = style ? (cui_bridge_button_variant)style->variant : CUI_BRIDGE_BUTTON_PRIMARY;
    group->size = style ? (cui_bridge_design_size)style->design_size : CUI_BRIDGE_SIZE_INHERIT;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status
cui_bridge_button_group_set_shell_v1(cui_bridge_app *app, cui_bridge_node handle,
                                     const cui_bridge_button_group_shell_v1 *shell) {
    cui_bridge_node_record *group;
    cui_bridge_status status = bridge_button_group(app, handle, &group);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!shell) {
        free(group->button_group_shell);
        group->button_group_shell = NULL;
        cui_invalidate(app->ui);
        return CUI_BRIDGE_OK;
    }
    if (shell->struct_size != sizeof *shell || shell->schema_version != 1 ||
        (shell->segment_width > 0 && group->button_group_vertical) ||
        (shell->row_gap != 0 && shell->segment_width == 0))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const float dimensions[] = {shell->max_width,    shell->padding,       shell->radius,
                                shell->border_width, shell->segment_width, shell->row_gap};
    for (size_t i = 0; i < sizeof dimensions / sizeof dimensions[0]; ++i)
        if (!isfinite(dimensions[i]) || dimensions[i] < 0 || dimensions[i] > 4096)
            return CUI_BRIDGE_INVALID_ARGUMENT;
    if (shell->segment_width > 0 && !bridge_ensure_button_group_draw_v2(app))
        return CUI_BRIDGE_OUT_OF_MEMORY;
    if (!group->button_group_shell) {
        group->button_group_shell = malloc(sizeof *shell);
        if (!group->button_group_shell)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *group->button_group_shell = *shell;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_button_group_configure_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t flags, uint32_t focus_mode) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_BUTTON_GROUP)
        return CUI_BRIDGE_INVALID_STATE;
    bool vertical = (flags & CUI_BRIDGE_BUTTON_GROUP_VERTICAL_V1) != 0;
    if ((flags & ~((uint32_t)CUI_BRIDGE_BUTTON_GROUP_VERTICAL_V1)) ||
        focus_mode > CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1 ||
        (vertical && node->button_group_shell && node->button_group_shell->segment_width > 0))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->button_group_vertical = vertical;
    node->button_focus_mode = (uint8_t)focus_mode;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_button_group_set_selection_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle, uint32_t mode,
                                                           const cui_bridge_node *selected,
                                                           uint32_t count) {
    cui_bridge_node_record *group;
    cui_bridge_status status = bridge_valid_node(app, handle, &group);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (group->kind != CUI_BRIDGE_BUTTON_GROUP)
        return CUI_BRIDGE_INVALID_STATE;
    if (mode > CUI_BRIDGE_BUTTON_GROUP_MULTIPLE_V1 ||
        count > CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN || (count && !selected) ||
        (mode == CUI_BRIDGE_BUTTON_GROUP_ACTION_V1 && count) ||
        (mode == CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1 && count > 1))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    for (uint32_t i = 0; i < count; ++i) {
        const cui_bridge_node_record *node = bridge_node(app, selected[i]);
        if (!node)
            return CUI_BRIDGE_STALE_HANDLE;
        if (node->parent != handle.slot)
            return CUI_BRIDGE_INVALID_STATE;
        for (uint32_t j = 0; j < i; ++j)
            if (selected[i].slot == selected[j].slot)
                return CUI_BRIDGE_INVALID_ARGUMENT;
    }
    group->button_group_mode = (uint8_t)mode;
    for (uint32_t slot = group->first_child; slot; slot = app->nodes[slot].next_sibling)
        app->nodes[slot].checked = false;
    for (uint32_t i = 0; i < count; ++i)
        app->nodes[selected[i].slot].checked = true;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_button_group_get_selection_v1(cui_bridge_app *app,
                                                           cui_bridge_node handle, uint32_t *mode,
                                                           cui_bridge_node *selected,
                                                           uint32_t capacity,
                                                           uint32_t *required_count) {
    cui_bridge_node_record *group;
    cui_bridge_status status = bridge_valid_node(app, handle, &group);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (group->kind != CUI_BRIDGE_BUTTON_GROUP)
        return CUI_BRIDGE_INVALID_STATE;
    if (!mode || !required_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    uint32_t count = 0;
    for (uint32_t slot = group->first_child; slot; slot = app->nodes[slot].next_sibling)
        count += app->nodes[slot].checked;
    *required_count = count;
    if (count && (!selected || capacity < count))
        return CUI_BRIDGE_CAPACITY;
    for (uint32_t slot = group->first_child, i = 0; slot; slot = app->nodes[slot].next_sibling)
        if (app->nodes[slot].checked)
            selected[i++] = (cui_bridge_node){slot, app->nodes[slot].generation};
    *mode = group->button_group_mode;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_button_variant(cui_bridge_app *app, cui_bridge_node handle,
                                                cui_bridge_button_variant variant) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_button(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (variant < CUI_BRIDGE_BUTTON_PRIMARY || variant > CUI_BRIDGE_BUTTON_GHOST ||
        (variant == CUI_BRIDGE_BUTTON_GHOST && node->custom_hover))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->settings_description_content == BRIDGE_SETTINGS_DESCRIPTION_LIVE &&
        node->variant != variant)
        cui_invalidate(app->ui);
    node->variant = variant;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_design_size(cui_bridge_app *app, cui_bridge_node handle,
                                             cui_bridge_design_size size) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    switch (node->kind) {
    case CUI_BRIDGE_CHECKBOX:
    case CUI_BRIDGE_SWITCH:
    case CUI_BRIDGE_INPUT:
    case CUI_BRIDGE_NUMBER_INPUT:
        if (bridge_inside_settings(app, node))
            return CUI_BRIDGE_INVALID_STATE;
        break;
    case CUI_BRIDGE_BUTTON:
    case CUI_BRIDGE_AVATAR:
    case CUI_BRIDGE_STEPPER:
    case CUI_BRIDGE_PAGINATION:
    case CUI_BRIDGE_ATTACHMENT:
    case CUI_BRIDGE_BADGE:
    case CUI_BRIDGE_BADGE_CONFIGURED:
    case CUI_BRIDGE_TABS:
    case CUI_BRIDGE_LIST:
    case CUI_BRIDGE_MENU:
    case CUI_BRIDGE_DROPDOWN_BUTTON:
    case CUI_BRIDGE_SELECT:
    case CUI_BRIDGE_COMBOBOX:
    case CUI_BRIDGE_RADIO:
    case CUI_BRIDGE_RADIO_GROUP:
    case CUI_BRIDGE_TOGGLE:
    case CUI_BRIDGE_TEXTAREA:
    case CUI_BRIDGE_INPUT_GROUP:
    case CUI_BRIDGE_OTP_INPUT:
    case CUI_BRIDGE_COLOR_PICKER:
    case CUI_BRIDGE_DATE_PICKER:
    case CUI_BRIDGE_DATE_TIME_PICKER:
    case CUI_BRIDGE_FORM:
    case CUI_BRIDGE_SETTINGS:
    case CUI_BRIDGE_PROGRESS:
    case CUI_BRIDGE_TAG:
    case CUI_BRIDGE_DESCRIPTION_LIST:
    case CUI_BRIDGE_TOOLBAR:
    case CUI_BRIDGE_TABLE:
        break;
    default:
        return CUI_BRIDGE_INVALID_STATE;
    }
    if (size < CUI_BRIDGE_SIZE_INHERIT || size > CUI_BRIDGE_SIZE_9XL)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->kind == CUI_BRIDGE_BADGE_CONFIGURED) {
        bridge_badge_configured *badge = bridge_badge_node(app, handle.slot);
        if (!badge)
            return CUI_BRIDGE_INVALID_STATE;
        if (badge->config.design_size != (uint32_t)size) {
            badge->config.design_size = size;
            badge->frame = 0;
            cui_invalidate(app->ui);
        }
    } else if (node->size != size) {
        node->size = size;
        if (node->in_dock_toolbar)
            bridge_dock_toolbar_relayout(node);
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_avatar_identity(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t enabled, uint32_t custom_hue,
                                                 uint32_t hue) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_AVATAR)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1 || custom_hue > 1 || hue > 11)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->avatar_identity = enabled != 0;
    node->avatar_custom_hue = custom_hue != 0;
    node->avatar_hue = hue;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_avatar_placeholder(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t enabled, const char *name_utf8) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_AVATAR)
        return CUI_BRIDGE_INVALID_STATE;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    size_t length;
    status = bridge_utf8_limit(name_utf8, 4096, &length);
    if (status != CUI_BRIDGE_OK)
        return status;
    char *copy = NULL;
    status = bridge_copy(name_utf8, &copy);
    if (status != CUI_BRIDGE_OK)
        return status;
    free(node->avatar_placeholder);
    node->avatar_placeholder = copy;
    node->avatar_anonymous = enabled != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_button_size(cui_bridge_app *app, cui_bridge_node handle,
                                             cui_bridge_button_size size) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_button(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (size < CUI_BRIDGE_SIZE_INHERIT || size > CUI_BRIDGE_SIZE_9XL)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->size = size;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_button_rounding(cui_bridge_app *app, cui_bridge_node handle,
                                                 cui_bridge_button_rounding rounding,
                                                 float custom_radius) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_button(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (rounding < CUI_BRIDGE_ROUND_THEME || rounding > CUI_BRIDGE_ROUND_CUSTOM ||
        (rounding == CUI_BRIDGE_ROUND_CUSTOM &&
         (!isfinite(custom_radius) || custom_radius < 0 || custom_radius > 4096)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->rounding = rounding;
    node->custom_radius = custom_radius;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_button_disabled(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t disabled) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_button(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (disabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    node->disabled = disabled != 0;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_button_hover_rgba(cui_bridge_app *app, cui_bridge_node handle,
                                                   uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_button(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->variant == CUI_BRIDGE_BUTTON_GHOST)
        return CUI_BRIDGE_INVALID_STATE;
    node->custom_hover = true;
    node->hover = (cui_color){r, g, b, a};
    return CUI_BRIDGE_OK;
}
_Static_assert((int)CUI_BRIDGE_POINTER_PRIMARY == (int)CUI_POINTER_PRIMARY &&
                   (int)CUI_BRIDGE_POINTER_SECONDARY == (int)CUI_POINTER_SECONDARY &&
                   (int)CUI_BRIDGE_POINTER_MIDDLE == (int)CUI_POINTER_MIDDLE,
               "Bridge pointer button values");

cui_bridge_status cui_bridge_queue_pointer_button_v1(cui_bridge_app *app,
                                                     cui_bridge_pointer_phase phase,
                                                     cui_bridge_pointer_button button, float x,
                                                     float y) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (phase < CUI_BRIDGE_POINTER_MOVE || phase > CUI_BRIDGE_POINTER_UP ||
        button < CUI_BRIDGE_POINTER_PRIMARY || button > CUI_BRIDGE_POINTER_MIDDLE ||
        (phase == CUI_BRIDGE_POINTER_MOVE && button != CUI_BRIDGE_POINTER_PRIMARY) ||
        !isfinite(x) || !isfinite(y))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_event e = {.type = phase == CUI_BRIDGE_POINTER_MOVE   ? CUI_EVENT_POINTER_MOVE
                           : phase == CUI_BRIDGE_POINTER_DOWN ? CUI_EVENT_POINTER_DOWN
                                                              : CUI_EVENT_POINTER_UP,
                   .x = x,
                   .y = y,
                   .pointer_type = CUI_POINTER_MOUSE,
                   .pointer_button = (cui_pointer_button)button};
    return cui_queue_event(app->ui, e) ? CUI_BRIDGE_OK : CUI_BRIDGE_CAPACITY;
}
cui_bridge_status cui_bridge_queue_pointer(cui_bridge_app *app, cui_bridge_pointer_phase phase,
                                           float x, float y) {
    return cui_bridge_queue_pointer_button_v1(app, phase, CUI_BRIDGE_POINTER_PRIMARY, x, y);
}
_Static_assert((int)CUI_BRIDGE_KEY_LEFT == (int)CUI_KEY_LEFT &&
                   (int)CUI_BRIDGE_KEY_RIGHT == (int)CUI_KEY_RIGHT &&
                   (int)CUI_BRIDGE_KEY_UP_ARROW == (int)CUI_KEY_UP &&
                   (int)CUI_BRIDGE_KEY_DOWN_ARROW == (int)CUI_KEY_DOWN &&
                   (int)CUI_BRIDGE_KEY_HOME == (int)CUI_KEY_HOME &&
                   (int)CUI_BRIDGE_KEY_END == (int)CUI_KEY_END &&
                   (int)CUI_BRIDGE_KEY_BACKSPACE == (int)CUI_KEY_BACKSPACE &&
                   (int)CUI_BRIDGE_KEY_DELETE == (int)CUI_KEY_DELETE &&
                   (int)CUI_BRIDGE_KEY_A == (int)CUI_KEY_A &&
                   (int)CUI_BRIDGE_KEY_Z == (int)CUI_KEY_Z &&
                   (int)CUI_BRIDGE_KEY_Y == (int)CUI_KEY_Y &&
                   (int)CUI_BRIDGE_KEY_C == (int)CUI_KEY_C &&
                   (int)CUI_BRIDGE_KEY_X == (int)CUI_KEY_X &&
                   (int)CUI_BRIDGE_KEY_V == (int)CUI_KEY_V &&
                   (int)CUI_BRIDGE_KEY_PAGE_UP == (int)CUI_KEY_PAGEUP &&
                   (int)CUI_BRIDGE_KEY_PAGE_DOWN == (int)CUI_KEY_PAGEDOWN,
               "Bridge editing key values");

cui_bridge_status cui_bridge_queue_key(cui_bridge_app *app, cui_bridge_key_phase phase,
                                       cui_bridge_key key, uint32_t modifiers, uint32_t repeat) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (phase < CUI_BRIDGE_KEY_DOWN || phase > CUI_BRIDGE_KEY_UP || key < CUI_BRIDGE_KEY_TAB ||
        key > CUI_BRIDGE_KEY_CONTEXT_MENU || (modifiers & ~15u) || repeat > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_key core_key = key == CUI_BRIDGE_KEY_CONTEXT_MENU ? CUI_KEY_CONTEXT_MENU
                       : key == CUI_BRIDGE_KEY_F10        ? CUI_KEY_F10
                                                          : (cui_key)key;
    cui_event e = {.type = phase == CUI_BRIDGE_KEY_DOWN ? CUI_EVENT_KEY_DOWN : CUI_EVENT_KEY_UP,
                   .key = core_key,
                   .modifiers = modifiers,
                   .repeat = repeat != 0};
    return cui_queue_event(app->ui, e) ? CUI_BRIDGE_OK : CUI_BRIDGE_CAPACITY;
}
cui_bridge_status cui_bridge_queue_scroll(cui_bridge_app *app, float x, float y, float dx,
                                          float dy) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!isfinite(x) || !isfinite(y) || !isfinite(dx) || !isfinite(dy))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_event event = {.type = CUI_EVENT_SCROLL, .x = x, .y = y, .dx = dx, .dy = dy};
    return cui_queue_event(app->ui, event) ? CUI_BRIDGE_OK : CUI_BRIDGE_CAPACITY;
}
cui_bridge_status cui_bridge_set_font_fallbacks(cui_bridge_app *app, const char *const *paths,
                                                uint32_t count) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (count > 32 || (count && !paths))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    for (uint32_t i = 0; i < count; i++) {
        size_t length = 0;
        if (!bridge_utf8(paths[i], &length) || !length)
            return CUI_BRIDGE_INVALID_UTF8;
    }
    if (app->backend != CUI_BRIDGE_BACKEND_SDL)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    status = cui_bridge_native_set_font_fallbacks(app, paths, count);
    if (status == CUI_BRIDGE_OK)
        cui_text_metrics_changed(app->ui);
    return status;
}
cui_bridge_status cui_bridge_font_placeholders_supported_v1(cui_bridge_app *app,
                                                            uint32_t *out_supported) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_supported)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out_supported = app->set_font_placeholders != NULL;
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_set_font_placeholders_v1(cui_bridge_app *app, uint32_t enabled) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!app->set_font_placeholders)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    if (!app->set_font_placeholders(app->native, enabled != 0))
        return CUI_BRIDGE_CORE_ERROR;
    cui_text_metrics_changed(app->ui);
    return CUI_BRIDGE_OK;
}
_Static_assert(sizeof(cui_bridge_dialog_action_notice_v1) ==
                       sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_dialog_action_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Dialog action must preserve the V1 payload union");
_Static_assert(sizeof(cui_bridge_data_table_cell_button_notice_v1) <=
                       sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_data_table_cell_button_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "DataTable cell Button must preserve the V1 payload union");
typedef struct {
    cui_bridge_app *app;
    uint32_t slot, dialog_action;
    cui_bridge_node dialog;
    cui_bridge_data_table_cell_button_notice_v1 cell_button;
} bridge_click_binding;
static cui_bridge_event_payload *bridge_enqueue_event(cui_bridge_app *app, uint32_t slot,
                                                      uint64_t frame, cui_bridge_event_type type,
                                                      cui_bridge_event_payload payload) {
    if (app->event_count == app->max_events) {
        app->frame_error = CUI_BRIDGE_CAPACITY;
        return NULL;
    }
    cui_bridge_node_record *node = &app->nodes[slot];
    uint32_t tail = (app->event_head + app->event_count) % app->max_events;
    payload.node_kind = node->kind;
    app->event_payloads[tail] = payload;
    app->events[tail] =
        (cui_bridge_event){.type = type, .node = {slot, node->generation}, .frame_sequence = frame};
    app->event_count++;
    return &app->event_payloads[tail];
}
static cui_bridge_event_payload *bridge_enqueue_click(cui_bridge_app *app, uint32_t slot,
                                                      uint64_t frame,
                                                      cui_bridge_event_payload payload) {
    return bridge_enqueue_event(app, slot, frame, CUI_BRIDGE_EVENT_CLICK, payload);
}

static uint32_t bridge_button_evidence(const cui_button_click_event *event, uint32_t *source,
                                       uint32_t *index) {
    cui_component_event_metadata activation;
    if (!event->has_evidence || !cui_component_event_from_activation(
                                    &activation, CUI_COMPONENT_EVENT_ACTIVATE, &event->evidence))
        return 0;
    *source = (uint32_t)activation.source;
    uint32_t flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    if (activation.event_index <= UINT32_MAX) {
        *index = (uint32_t)activation.event_index;
        flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
    }
    return flags;
}
static void bridge_click(void *user, const cui_button_click_event *event) {
    const bridge_click_binding *binding = user;
    binding->app->nodes[binding->slot].button_activation_frame = event->frame_sequence;
    cui_bridge_event_payload payload = {.payload_kind = CUI_BRIDGE_PAYLOAD_NONE};
    if (binding->dialog_action) {
        uint32_t source = 0, index = 0;
        uint32_t flags = bridge_button_evidence(event, &source, &index);
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_DIALOG_ACTION;
        payload.notification.dialog_action =
            (cui_bridge_dialog_action_notice_v1){.dialog = binding->dialog,
                                                 .role = binding->dialog_action,
                                                 .source = (uint16_t)source,
                                                 .flags = (uint16_t)flags,
                                                 .event_index = index};
    } else if (binding->cell_button.table.slot) {
        cui_bridge_data_table_cell_button_notice_v1 notice = binding->cell_button;
        uint32_t source = 0;
        notice.flags = (uint8_t)bridge_button_evidence(event, &source, &notice.event_index);
        notice.source = (uint8_t)source;
        if (source == CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 && event->evidence.has_release) {
            switch (event->evidence.release.type) {
            case CUI_POINTER_MOUSE:
                notice.pointer_type = CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1;
                break;
            case CUI_POINTER_TOUCH:
                notice.pointer_type = CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1;
                break;
            case CUI_POINTER_PEN:
                notice.pointer_type = CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1;
                break;
            }
        }
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_DATA_TABLE_CELL_BUTTON;
        payload.notification.data_table_cell_button = notice;
    }
    bridge_enqueue_click(binding->app, binding->slot, event->frame_sequence, payload);
}
static void bridge_capture_menu_command(void *user, const cui_menu_command *command) {
    *(cui_menu_command *)user = *command;
}

_Static_assert(sizeof(cui_bridge_menu_command_notice_v1) <=
                       sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_menu_command_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Menu command must preserve the V1 payload union");

static cui_bridge_menu_command_notice_v1
bridge_menu_notice(const cui_menu_command *command, cui_bridge_node selected, uint64_t frame) {
    cui_bridge_menu_command_notice_v1 notice = {.command = selected};
    const cui_component_event_metadata *evidence = &command->event;
    if ((evidence->flags & CUI_COMPONENT_EVENT_HAS_SOURCE) &&
        (evidence->source == CUI_COMPONENT_EVENT_SOURCE_POINTER ||
         evidence->source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD ||
         evidence->source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY)) {
        notice.source = (uint32_t)evidence->source;
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    }
    if ((evidence->flags & CUI_COMPONENT_EVENT_HAS_INDEX) && evidence->frame_sequence == frame &&
        evidence->event_index <= UINT32_MAX) {
        notice.event_index = (uint32_t)evidence->event_index;
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
    }
    return notice;
}

static cui_bridge_event_payload *bridge_change_at(cui_bridge_app *app, uint32_t slot,
                                                  uint64_t frame, uint32_t combobox_reason,
                                                  const cui_menu_command *command) {
    if (app->event_count == app->max_events) {
        app->frame_error = CUI_BRIDGE_CAPACITY;
        return NULL;
    }
    uint32_t tail = (app->event_head + app->event_count) % app->max_events;
    cui_bridge_node_record *node = &app->nodes[slot];
    cui_bridge_event_payload payload = {.checked = node->checked,
                                        .value = node->value,
                                        .node_kind = node->kind,
                                        .payload_kind = CUI_BRIDGE_PAYLOAD_LEGACY};
    if (node->kind == CUI_BRIDGE_CHECKBOX || node->kind == CUI_BRIDGE_SWITCH ||
        node->kind == CUI_BRIDGE_TOGGLE) {
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_BOOLEAN;
        payload.notification.boolean_value = node->checked ? 1u : 0u;
    }
    if (node->kind == CUI_BRIDGE_SLIDER || node->kind == CUI_BRIDGE_NUMBER_INPUT ||
        node->kind == CUI_BRIDGE_RATING || node->kind == CUI_BRIDGE_PAGINATION) {
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_SCALAR;
        payload.notification.scalar_value = node->value;
    }
    if ((node->kind == CUI_BRIDGE_RADIO_GROUP || node->kind == CUI_BRIDGE_TABS ||
         node->kind == CUI_BRIDGE_SELECT || node->kind == CUI_BRIDGE_COMBOBOX ||
         node->kind == CUI_BRIDGE_DROPDOWN_BUTTON || node->kind == CUI_BRIDGE_LIST ||
         node->kind == CUI_BRIDGE_MENU || node->kind == CUI_BRIDGE_STEPPER ||
         node->kind == CUI_BRIDGE_TREE || node->kind == CUI_BRIDGE_CAROUSEL ||
         node->kind == CUI_BRIDGE_COMMAND || node->kind == CUI_BRIDGE_SIDEBAR ||
         node->kind == CUI_BRIDGE_DOCK || node->kind == CUI_BRIDGE_SETTINGS) &&
        node->value > 0) {
        uint32_t selected = (uint32_t)node->value;
        if (bridge_is_selected_item(app, node, selected))
            payload.selected = (cui_bridge_node){selected, app->nodes[selected].generation};
    }
    if ((node->kind == CUI_BRIDGE_RADIO_GROUP || node->kind == CUI_BRIDGE_TABS ||
         node->kind == CUI_BRIDGE_SELECT || node->kind == CUI_BRIDGE_LIST ||
         node->kind == CUI_BRIDGE_STEPPER) &&
        (payload.selected.slot || node->value == 0)) {
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_SELECTION;
        payload.notification.selected = payload.selected;
    }
    if (command && payload.selected.slot &&
        app->nodes[payload.selected.slot].id == command->command) {
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_MENU_COMMAND;
        payload.notification.menu_command = bridge_menu_notice(command, payload.selected, frame);
    }
    if (node->input_password_purpose) {
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_PASSWORD_CHANGE;
    } else if ((node->edit && node->kind != CUI_BRIDGE_NUMBER_INPUT) ||
               node->kind == CUI_BRIDGE_OTP_INPUT || node->kind == CUI_BRIDGE_TEXT_VIEW ||
               node->kind == CUI_BRIDGE_SPEECH) {
        cui_str value = node->kind == CUI_BRIDGE_OTP_INPUT ? cui_otp_value(&node->otp_state)
                        : node->kind == CUI_BRIDGE_TEXT_VIEW
                            ? cui_text_view_selected_text(&node->text_view->state)
                        : node->kind == CUI_BRIDGE_SPEECH
                            ? cui_speech_transcript(&node->speech->state)
                            : cui_edit_get_text(node->edit);
        payload.text = malloc(value.length + 1);
        if (!payload.text) {
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return NULL;
        }
        memcpy(payload.text, value.data, value.length);
        payload.text[value.length] = 0;
        payload.text_length = (uint32_t)value.length;
        if (node->kind == CUI_BRIDGE_INPUT || node->kind == CUI_BRIDGE_TEXTAREA ||
            node->kind == CUI_BRIDGE_EDITOR || node->kind == CUI_BRIDGE_INPUT_GROUP)
            payload.payload_kind = CUI_BRIDGE_PAYLOAD_TEXT;
        if (node->kind == CUI_BRIDGE_COMBOBOX &&
            (combobox_reason == CUI_BRIDGE_COMBOBOX_QUERY_V1 ||
             (combobox_reason == CUI_BRIDGE_COMBOBOX_SELECTION_V1 && payload.selected.slot))) {
            payload.payload_kind = CUI_BRIDGE_PAYLOAD_COMBOBOX;
            payload.notification.combobox =
                (cui_bridge_combobox_notice_v1){combobox_reason, payload.selected};
        }
    } else if (node->kind == CUI_BRIDGE_TIME_FIELD) {
        char formatted[16];
        size_t length = cui_time_format(node->time, true, formatted, sizeof formatted);
        if (!length) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return NULL;
        }
        payload.text = malloc(length + 1);
        if (!payload.text) {
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return NULL;
        }
        memcpy(payload.text, formatted, length + 1);
        payload.text_length = (uint32_t)length;
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_TIME;
        payload.notification.time =
            (cui_bridge_time){node->time.hour, node->time.minute, node->time.second};
    } else if (node->kind == CUI_BRIDGE_COLOR_PICKER) {
        char formatted[16];
        size_t length = cui_color_format_hex(node->color, true, formatted, sizeof formatted);
        if (!length) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return NULL;
        }
        payload.text = malloc(length + 1);
        if (!payload.text) {
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return NULL;
        }
        memcpy(payload.text, formatted, length + 1);
        payload.text_length = (uint32_t)length;
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_COLOR_RGBA;
        payload.notification.color_rgba = bridge_pack_color(node->color);
    } else if (node->kind == CUI_BRIDGE_QUESTIONNAIRE && node->questionnaire) {
        bridge_questionnaire_owned *owned = node->questionnaire;
        char snapshot[192];
        int written =
            snprintf(snapshot, sizeof snapshot,
                     "{\"event\":%u,\"item\":%u,\"current\":%u,\"complete\":%u,\"selected\":[",
                     owned->last_event, owned->last_item == UINT32_MAX ? 0 : owned->last_item + 1,
                     owned->state.current < owned->count ? (uint32_t)owned->state.current + 1 : 0,
                     (unsigned)owned->state.complete);
        if (written < 0 || (size_t)written >= sizeof snapshot) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return NULL;
        }
        size_t length = (size_t)written;
        bool separator = false;
        if (owned->last_item < owned->count)
            for (size_t c = 0; c < owned->items[owned->last_item].choice_count; c++)
                if (cui_questionnaire_choice_selected(&owned->state, owned->last_item, c)) {
                    written = snprintf(snapshot + length, sizeof snapshot - length, "%s%u",
                                       separator ? "," : "", (unsigned)c + 1);
                    if (written < 0 || (size_t)written >= sizeof snapshot - length) {
                        app->frame_error = CUI_BRIDGE_CORE_ERROR;
                        return NULL;
                    }
                    length += (size_t)written;
                    separator = true;
                }
        if (sizeof snapshot - length < 3) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return NULL;
        }
        snapshot[length++] = ']';
        snapshot[length++] = '}';
        snapshot[length] = 0;
        payload.text = malloc(length + 1);
        if (!payload.text) {
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return NULL;
        }
        memcpy(payload.text, snapshot, length + 1);
        payload.text_length = (uint32_t)length;
    } else if (node->kind == CUI_BRIDGE_CALENDAR || node->kind == CUI_BRIDGE_DATE_PICKER) {
        cui_date start = node->date_selection.start, end = node->date_selection.end;
        char formatted[sizeof("YYYY-MM-DD / YYYY-MM-DD")];
        size_t length;
        if (node->date_picker_range && cui_date_valid(end))
            length =
                (size_t)snprintf(formatted, sizeof formatted, "%04d-%02d-%02d / %04d-%02d-%02d",
                                 start.year, start.month, start.day, end.year, end.month, end.day);
        else
            length = cui_date_format_locale(start, NULL, formatted, sizeof formatted);
        bool cleared = node->date_actions && !cui_date_compare(start, (cui_date){0}) &&
                       !cui_date_compare(end, (cui_date){0});
        if ((!length && !cleared) || length >= sizeof formatted) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return NULL;
        }
        if (length) {
            payload.text = malloc(length + 1);
            if (!payload.text) {
                app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
                return NULL;
            }
            memcpy(payload.text, formatted, length + 1);
            payload.text_length = (uint32_t)length;
        }
        if (node->date_picker_range) {
            payload.payload_kind = CUI_BRIDGE_PAYLOAD_DATE_RANGE;
            payload.notification.date_range = (cui_bridge_date_range_notice_v1){
                .start = {(uint16_t)start.year, (uint8_t)start.month, (uint8_t)start.day},
                .end = {(uint16_t)end.year, (uint8_t)end.month, (uint8_t)end.day}};
        } else {
            payload.payload_kind = CUI_BRIDGE_PAYLOAD_DATE;
            payload.notification.date = (cui_bridge_date){start.year, start.month, start.day};
        }
    }
    app->event_payloads[tail] = payload;
    app->events[tail] = (cui_bridge_event){.type = CUI_BRIDGE_EVENT_CHANGE,
                                           .node = {slot, app->nodes[slot].generation},
                                           .frame_sequence = frame};
    app->event_count++;
    return &app->event_payloads[tail];
}
static void bridge_change(cui_bridge_app *app, uint32_t slot) {
    bridge_change_at(app, slot, cui_frame_sequence(app->ui), 0, NULL);
}

typedef struct {
    uint32_t event_index;
    uint16_t source, flags;
} bridge_activation_evidence;

static bridge_activation_evidence
bridge_copy_activation_evidence(uint64_t frame, const cui_component_event_metadata *event) {
    bridge_activation_evidence evidence = {0};
    if ((event->flags & CUI_COMPONENT_EVENT_HAS_SOURCE) &&
        (event->source == CUI_COMPONENT_EVENT_SOURCE_POINTER ||
         event->source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD ||
         event->source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY)) {
        evidence.source = (uint16_t)event->source;
        evidence.flags |= CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    }
    if ((event->flags & CUI_COMPONENT_EVENT_HAS_INDEX) && event->frame_sequence == frame &&
        event->event_index <= UINT32_MAX) {
        evidence.event_index = (uint32_t)event->event_index;
        evidence.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
    }
    return evidence;
}

_Static_assert(sizeof(cui_bridge_disclosure_notice_v1) <= sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_disclosure_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Disclosure must preserve the V1 payload union");

typedef struct {
    uint64_t frame;
    bridge_activation_evidence *items;
    size_t count;
} bridge_disclosure_observations;

static void bridge_observe_disclosure(void *user, const cui_disclosure_change *change) {
    bridge_disclosure_observations *observations = user;
    if (change->item_index < observations->count)
        observations->items[change->item_index] =
            bridge_copy_activation_evidence(observations->frame, &change->event);
}

static void bridge_disclosure_change(cui_bridge_app *app, uint32_t slot, uint32_t owner,
                                     bool previous, bridge_activation_evidence evidence) {
    cui_bridge_event_payload *payload =
        bridge_change_at(app, slot, cui_frame_sequence(app->ui), 0, NULL);
    if (!payload)
        return;
    payload->payload_kind = CUI_BRIDGE_PAYLOAD_DISCLOSURE;
    payload->notification.disclosure = (cui_bridge_disclosure_notice_v1){
        .owner = {owner, app->nodes[owner].generation},
        .event_index = evidence.event_index,
        .source = evidence.source,
        .flags = evidence.flags,
        .previous = previous,
        .expanded = payload->checked,
    };
}

static void bridge_combobox_change(cui_bridge_app *app, uint32_t slot, uint32_t reason) {
    bridge_change_at(app, slot, cui_frame_sequence(app->ui), reason, NULL);
}

static void bridge_data_table_change(cui_bridge_app *app, uint32_t slot, const char *reason) {
    if (app->event_count == app->max_events) {
        app->frame_error = CUI_BRIDGE_CAPACITY;
        return;
    }
    cui_bridge_node_record *node = &app->nodes[slot];
    cui_table_state *state = &node->data_table->state;
    char snapshot[128];
    int length = snprintf(
        snapshot, sizeof snapshot,
        "{\"reason\":\"%s\",\"row\":%u,\"column\":%u,\"sortColumn\":%u,\"sortDirection\":%u}",
        reason, (unsigned)state->row, (unsigned)state->column, (unsigned)state->sort_column,
        (unsigned)state->sort);
    if (length < 0 || (size_t)length >= sizeof snapshot) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    char *copy = malloc((size_t)length + 1);
    if (!copy) {
        app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
        return;
    }
    memcpy(copy, snapshot, (size_t)length + 1);
    uint32_t tail = (app->event_head + app->event_count) % app->max_events;
    app->event_payloads[tail] = (cui_bridge_event_payload){
        .node_kind = node->kind,
        .payload_kind = CUI_BRIDGE_PAYLOAD_TABLE,
        .notification.table = {.reason = strcmp(reason, "sort") == 0 ? CUI_BRIDGE_TABLE_SORT
                                                                     : CUI_BRIDGE_TABLE_SELECTION,
                               .row = (uint32_t)state->row,
                               .column = (uint32_t)state->column,
                               .sort_column = (uint32_t)state->sort_column,
                               .sort_direction = (uint32_t)state->sort},
        .checked = (uint32_t)state->column,
        .value = (double)state->row,
        .text = copy,
        .text_length = (uint32_t)length};
    app->events[tail] = (cui_bridge_event){.type = CUI_BRIDGE_EVENT_CHANGE,
                                           .node = {slot, node->generation},
                                           .frame_sequence = cui_frame_sequence(app->ui)};
    app->event_count++;
}
static void bridge_click_simple(cui_bridge_app *app, uint32_t slot) {
    bridge_enqueue_click(app, slot, cui_frame_sequence(app->ui),
                         (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_NONE});
}
_Static_assert(sizeof(cui_bridge_dialog_close_notice_v1) ==
                       sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_dialog_close_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Dialog close must preserve the V1 payload union");

static uint32_t bridge_dialog_close_cause(cui_dialog_close_cause cause) {
    switch (cause) {
    case CUI_DIALOG_CLOSE_CAUSE_CONFIRM:
        return CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1;
    case CUI_DIALOG_CLOSE_CAUSE_CANCEL:
        return CUI_BRIDGE_DIALOG_CLOSE_CANCEL_V1;
    case CUI_DIALOG_CLOSE_CAUSE_ICON:
        return CUI_BRIDGE_DIALOG_CLOSE_ICON_V1;
    case CUI_DIALOG_CLOSE_CAUSE_ESCAPE:
        return CUI_BRIDGE_DIALOG_CLOSE_ESCAPE_V1;
    case CUI_DIALOG_CLOSE_CAUSE_OUTSIDE_PRESS:
        return CUI_BRIDGE_DIALOG_CLOSE_OUTSIDE_PRESS_V1;
    case CUI_DIALOG_CLOSE_CAUSE_REQUEST:
        return CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1;
    case CUI_DIALOG_CLOSE_CAUSE_FOOTER:
        return CUI_BRIDGE_DIALOG_CLOSE_FOOTER_V1;
    case CUI_DIALOG_CLOSE_CAUSE_NONE:
        return 0;
    }
    return 0;
}

static uint32_t bridge_dialog_close_source(cui_event_type type) {
    switch (type) {
    case CUI_EVENT_POINTER_DOWN:
    case CUI_EVENT_POINTER_UP:
        return CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1;
    case CUI_EVENT_KEY_DOWN:
    case CUI_EVENT_KEY_UP:
        return CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1;
    case CUI_EVENT_ACCESSIBILITY_ACTION:
        return CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1;
    default:
        return CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1;
    }
}

static cui_bridge_dialog_close_notice_v1
bridge_dialog_close_notice(const cui_dialog_close_evidence *evidence, uint32_t cause) {
    cui_bridge_dialog_close_notice_v1 notice = {.result = evidence->result, .cause = cause};
    if (evidence->has_event) {
        notice.source = bridge_dialog_close_source(evidence->event_type);
        if (notice.source != CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1)
            notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
        if (evidence->event_index <= UINT32_MAX) {
            notice.event_index = (uint32_t)evidence->event_index;
            notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        }
    }
    return notice;
}

static bool bridge_dialog_decide(void *user, const cui_dialog_close_evidence *evidence) {
    const cui_bridge_node_record *node = user;
    if (evidence->cause == CUI_DIALOG_CLOSE_CAUSE_REQUEST)
        return true;
    uint32_t cause = bridge_dialog_close_cause(evidence->cause);
    if (cause) {
        cui_bridge_app *app = node->owner;
        bridge_enqueue_event(
            app, node->own_slot, cui_frame_sequence(app->ui), CUI_BRIDGE_EVENT_REQUEST,
            (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_DIALOG_DISMISS,
                                       .notification.dialog_dismiss =
                                           bridge_dialog_close_notice(evidence, cause)});
    }
    return false;
}

static void bridge_surface_close(cui_bridge_app *app, uint32_t slot, cui_surface_result result,
                                 const cui_dialog_close_evidence *evidence) {
    if (app->event_count == app->max_events) {
        app->frame_error = CUI_BRIDGE_CAPACITY;
        return;
    }
    uint32_t tail = (app->event_head + app->event_count) % app->max_events;
    cui_bridge_event_payload payload = {.node_kind = app->nodes[slot].kind,
                                        .payload_kind = CUI_BRIDGE_PAYLOAD_SURFACE,
                                        .notification.surface_result = (uint32_t)result,
                                        .value = result};
    uint32_t cause =
        evidence && evidence->result == result ? bridge_dialog_close_cause(evidence->cause) : 0;
    if (cause) {
        payload.payload_kind = CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE;
        payload.notification.dialog_close = bridge_dialog_close_notice(evidence, cause);
    }
    app->event_payloads[tail] = payload;
    app->events[tail] = (cui_bridge_event){.type = CUI_BRIDGE_EVENT_CLOSE,
                                           .node = {slot, app->nodes[slot].generation},
                                           .frame_sequence = cui_frame_sequence(app->ui)};
    app->event_count++;
}
static void bridge_date_picker_popup(cui_bridge_app *app, uint32_t slot,
                                     const cui_date_picker_popup_event *event) {
    uint32_t reason;
    switch (event->reason) {
    case CUI_DATE_PICKER_POPUP_TRIGGER:
        reason = CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1;
        break;
    case CUI_DATE_PICKER_POPUP_ESCAPE:
        reason = CUI_BRIDGE_DATE_PICKER_POPUP_ESCAPE_V1;
        break;
    case CUI_DATE_PICKER_POPUP_OUTSIDE_PRESS:
        reason = CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1;
        break;
    case CUI_DATE_PICKER_POPUP_SELECTION:
        reason = CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1;
        break;
    case CUI_DATE_PICKER_POPUP_DISABLED:
        reason = CUI_BRIDGE_DATE_PICKER_POPUP_DISABLED_V1;
        break;
    case CUI_DATE_PICKER_POPUP_INVALID_VIEWPORT:
        reason = CUI_BRIDGE_DATE_PICKER_POPUP_INVALID_VIEWPORT_V1;
        break;
    case CUI_DATE_PICKER_POPUP_PRESET:
        reason = CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1;
        break;
    case CUI_DATE_PICKER_POPUP_CLEAR:
        reason = CUI_BRIDGE_DATE_PICKER_POPUP_CLEAR_V1;
        break;
    default:
        return;
    }
    cui_bridge_date_picker_popup_notice_v1 notice = {.open = event->open, .reason = reason};
    const cui_component_event_metadata *evidence = &event->event;
    if ((evidence->flags & CUI_COMPONENT_EVENT_HAS_SOURCE) &&
        (evidence->source == CUI_COMPONENT_EVENT_SOURCE_POINTER ||
         evidence->source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD ||
         evidence->source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY)) {
        notice.source = (uint32_t)evidence->source;
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    }
    if ((evidence->flags & CUI_COMPONENT_EVENT_HAS_INDEX) && evidence->event_index <= UINT32_MAX) {
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        notice.event_index = (uint32_t)evidence->event_index;
    }
    bridge_enqueue_event(
        app, slot, evidence->frame_sequence, CUI_BRIDGE_EVENT_LIFECYCLE,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP,
                                   .notification.date_picker_popup = notice});
}

static void bridge_date_time_change(void *user, const cui_date_time_picker_change *event) {
    cui_bridge_node_record *node = user;
    cui_bridge_app *app = node->owner;
    cui_date_time_value value = event->value;
    cui_bridge_event_payload payload = {.payload_kind = CUI_BRIDGE_PAYLOAD_DATE_TIME,
                                        .notification.date_time = bridge_civil_snapshot(value),
                                        .value = (double)value.date.year * 10000 +
                                                 value.date.month * 100 + value.date.day};
    if (value.date.year) {
        char text[sizeof "YYYY-MM-DDTHH:MM:SS"];
        size_t length = cui_date_time_format_pattern(value.date, value.time, NULL,
                                                     cui_string("%Y-%m-%dT%T"), text, sizeof text);
        if (!length || length >= sizeof text) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return;
        }
        cui_bridge_status status = bridge_copy(text, &payload.text);
        if (status != CUI_BRIDGE_OK) {
            app->frame_error = status;
            return;
        }
        payload.text_length = (uint32_t)length;
    }
    if (!bridge_enqueue_event(app, node->own_slot, event->event.frame_sequence,
                              CUI_BRIDGE_EVENT_CHANGE, payload))
        free(payload.text);
}

static void bridge_date_time_popup(void *user, const cui_date_picker_popup_event *event) {
    cui_bridge_node_record *node = user;
    if (node->date_picker_popup_events)
        bridge_date_picker_popup(node->owner, node->own_slot, event);
}
static void bridge_notification_activation(void *user,
                                           const cui_notification_activation_event *event) {
    const cui_bridge_node_record *node = user;
    if (!node || !node->live || node->id != event->id.key)
        return;
    bool close = event->kind == CUI_NOTIFICATION_ACTIVATION_CLOSE;
    if (close && !node->notification_close_activation)
        return;
    cui_bridge_notification_activation_notice_v1 notice = {
        .control = close ? CUI_BRIDGE_NOTIFICATION_ACTIVATE_CLOSE_V1
                         : CUI_BRIDGE_NOTIFICATION_ACTIVATE_CARD_V1,
        .activation_count = (uint32_t)event->activation_count};
    const cui_component_event_metadata *evidence = &event->metadata;
    if (evidence->flags & CUI_COMPONENT_EVENT_HAS_SOURCE) {
        notice.source = (uint32_t)evidence->source;
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    }
    if ((evidence->flags & CUI_COMPONENT_EVENT_HAS_INDEX) && evidence->event_index <= UINT32_MAX) {
        notice.event_index = (uint32_t)evidence->event_index;
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
    }
    cui_bridge_app *app = node->owner;
    bridge_enqueue_event(
        app, node->own_slot, cui_frame_sequence(app->ui), CUI_BRIDGE_EVENT_CLICK,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_NOTIFICATION_ACTIVATION,
                                   .notification.notification_activation = notice});
}
static void bridge_notification_close(void *user, const cui_notification_close_event *event) {
    const cui_bridge_node_record *node = user;
    if (!node || !node->live || node->id != event->id.key)
        return;
    uint32_t cause = event->cause == CUI_NOTIFICATION_CLOSE_TIMEOUT
                         ? CUI_BRIDGE_NOTIFICATION_CLOSE_TIMEOUT_V1
                         : CUI_BRIDGE_NOTIFICATION_CLOSE_EXPLICIT_V1;
    cui_bridge_app *app = node->owner;
    bridge_enqueue_event(
        app, node->own_slot, cui_frame_sequence(app->ui), CUI_BRIDGE_EVENT_CLOSE,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_NOTIFICATION_CLOSE,
                                   .notification.notification_close.cause = cause,
                                   .value = CUI_BRIDGE_SURFACE_CLOSED});
}
static void bridge_render_node(cui_bridge_app *app, uint32_t slot);
typedef struct {
    cui_bridge_app *app;
    uint32_t slot;
} bridge_panel_binding;
static void bridge_panel(cui_context *ui, size_t index, void *user) {
    (void)ui;
    (void)index;
    bridge_panel_binding *binding = user;
    cui_bridge_node_record *node = &binding->app->nodes[binding->slot];
    for (uint32_t child = node->first_child; child; child = binding->app->nodes[child].next_sibling)
        bridge_render_node(binding->app, child);
}
static void bridge_root_content(cui_context *ui, void *user) {
    bridge_panel(ui, 0, user);
}
static void bridge_item_content(cui_context *ui, void *user) {
    (void)ui;
    cui_bridge_node_record *item = user;
    for (uint32_t child = item->first_child; child; child = item->owner->nodes[child].next_sibling)
        bridge_render_node(item->owner, child);
}
static void bridge_render_passive_item_content(cui_bridge_node_record *slot, float height,
                                               cui_color text_color) {
    cui_bridge_app *app = slot->owner;
    cui_color previous = app->theme.text;
    app->theme.text = text_color;
    cui_begin_box(app->ui, slot->id,
                  (cui_box){.row = true,
                            .width = -1,
                            .height = height < 0 ? 1 : height,
                            .height_percent = height < 0,
                            .gap = slot->gap,
                            .align_y = CUI_ALIGN_CENTER,
                            .clip = true,
                            .inert = true});
    if (slot->text_defaults.font_size || slot->text_defaults.custom_color)
        (void)cui_set_text_defaults(app->ui, slot->text_defaults);
    bridge_item_content(app->ui, slot);
    cui_end_box(app->ui);
    app->theme.text = previous;
}

static void bridge_dock_content(cui_context *ui, uint64_t panel, void *user) {
    (void)panel;
    bridge_item_content(ui, user);
}

static void bridge_prepare_dock_toolbar(const cui_dock_panel *panel, cui_id group, cui_size extent,
                                        unsigned built_in_count) {
    const cui_bridge_node_record *item = panel->user;
    cui_bridge_app *app = item->owner;
    bridge_dock_toolbar_layout *layout = app->nodes[item->dock_toolbar].dock_toolbar_layout;
    const cui_size window = {app->width, app->height};
    const bool changed =
        layout->dirty || layout->group != group || layout->extent.width != extent.width ||
        layout->extent.height != extent.height || layout->window.width != window.width ||
        layout->window.height != window.height || layout->built_in_count != built_in_count;
    const bool suspended = layout->frame && (changed || layout->frame != app->last_paint_frame);
    *layout = (bridge_dock_toolbar_layout){.extent = extent,
                                           .window = window,
                                           .group = group,
                                           .frame = app->last_core_frame,
                                           .built_in_count = built_in_count,
                                           .suspended = suspended};
    if (suspended)
        cui_invalidate(app->ui);
}

static void bridge_dock_toolbar(cui_context *ui, uint64_t panel, void *user) {
    (void)ui;
    (void)panel;
    const cui_bridge_node_record *item = user;
    cui_bridge_app *app = item->owner;
    const bool previous = app->render_disabled;
    const bool previous_suspended = app->dock_toolbar_input_suspended;
    const bridge_dock_toolbar_layout *layout = app->nodes[item->dock_toolbar].dock_toolbar_layout;
    app->render_disabled = previous || item->disabled || app->nodes[item->parent].disabled;
    app->dock_toolbar_input_suspended = layout->suspended;
    bridge_render_node(app, item->dock_toolbar);
    app->dock_toolbar_input_suspended = previous_suspended;
    app->render_disabled = previous;
}
typedef struct {
    cui_bridge_app *app;
    uint32_t slots[BRIDGE_GROUP_MAX_ITEMS];
} bridge_group_binding;
typedef struct {
    bridge_group_binding binding;
    cui_radio_group_item radios[BRIDGE_GROUP_MAX_ITEMS];
    cui_choice_item tabs[BRIDGE_GROUP_MAX_ITEMS];
    cui_menu_entry menu_entries[BRIDGE_GROUP_MAX_ITEMS];
    cui_step steps[BRIDGE_GROUP_MAX_ITEMS];
    cui_stepper_icon step_icons[BRIDGE_GROUP_MAX_ITEMS];
    cui_disclosure_item disclosures[BRIDGE_GROUP_MAX_ITEMS];
    bool opened[BRIDGE_GROUP_MAX_ITEMS];
    cui_choice_item filtered[BRIDGE_GROUP_MAX_ITEMS];
    cui_disclosure_trigger_style disclosure_styles[];
} bridge_group_scratch;
typedef struct {
    size_t requested;
} bridge_stepper_request;
static void bridge_stepper_requested(void *user, const cui_stepper_navigation_request *request) {
    ((bridge_stepper_request *)user)->requested = request->requested;
}
static void bridge_group_panel(cui_context *ui, size_t index, void *user) {
    (void)ui;
    bridge_group_binding *binding = user;
    uint32_t slot = binding->slots[index];
    for (uint32_t child = binding->app->nodes[slot].first_child; child;
         child = binding->app->nodes[child].next_sibling)
        bridge_render_node(binding->app, child);
}
static void bridge_toolbar_render(cui_context *ui, const cui_theme *theme,
                                  const cui_toolbar_presentation *presentation, void *user) {
    bridge_panel_binding *binding = user;
    cui_bridge_node_record *item = &binding->app->nodes[binding->slot];
    if (!item->first_child) {
        float font_size =
            presentation->metrics.design_size ? presentation->metrics.font_size : theme->font_size;
        cui_text(ui, cui_string(item->text), font_size, theme->text);
    }
    bool previous = binding->app->render_disabled;
    binding->app->render_disabled =
        previous || binding->app->nodes[item->parent].disabled || item->disabled;
    for (uint32_t child = item->first_child; child; child = binding->app->nodes[child].next_sibling)
        bridge_render_node(binding->app, child);
    binding->app->render_disabled = previous;
}
static void bridge_form_render(cui_context *ui, const cui_theme *theme, void *user, float width) {
    (void)ui;
    (void)theme;
    (void)width;
    bridge_panel_binding *binding = user;
    cui_bridge_node_record *item = &binding->app->nodes[binding->slot];
    bool previous = binding->app->render_disabled;
    binding->app->render_disabled =
        previous || item->disabled || binding->app->nodes[item->parent].disabled;
    for (uint32_t child = item->first_child; child; child = binding->app->nodes[child].next_sibling)
        bridge_render_node(binding->app, child);
    binding->app->render_disabled = previous;
}
static void bridge_render_form(cui_bridge_app *app, cui_bridge_node_record *node) {
    typedef struct {
        cui_form_field fields[64];
        bridge_panel_binding bindings[64];
    } scratch_type;
    scratch_type *scratch = malloc(sizeof *scratch);
    if (!scratch) {
        app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
        return;
    }
    size_t count = 0;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        cui_bridge_node_record *item = &app->nodes[child];
        scratch->bindings[count] = (bridge_panel_binding){app, child};
        scratch->fields[count] =
            (cui_form_field){.id = item->id,
                             .control = item->first_child ? app->nodes[item->first_child].id : 0,
                             .label = cui_string(item->text),
                             .description = cui_string(item->detail),
                             .disabled = item->disabled || node->disabled,
                             .render_control = bridge_form_render,
                             .user = &scratch->bindings[count]};
        count++;
    }
    cui_form_options options = cui_form_options_default();
    options.width = node->visual_width > 0 ? node->visual_width : 480;
    options.name = cui_string(node->text);
    options.design_size = (cui_design_size)node->size;
    if (cui_form(app->ui, node->id, &app->theme, scratch->fields, count, options) != CUI_FORM_OK)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
    free(scratch);
}
static cui_id bridge_input_group_field_id(cui_id id) {
    return id | (UINT64_C(1) << 61);
}

_Static_assert(sizeof(cui_bridge_input_submit_notice_v1) <=
                       sizeof(cui_bridge_table_notification_v1) &&
                   _Alignof(cui_bridge_input_submit_notice_v1) <=
                       _Alignof(cui_bridge_table_notification_v1),
               "Input submit must preserve the V1 payload union");
_Static_assert((unsigned)CUI_MOD_SHIFT == CUI_BRIDGE_MOD_SHIFT &&
                   (unsigned)CUI_MOD_CTRL == CUI_BRIDGE_MOD_CTRL &&
                   (unsigned)CUI_MOD_ALT == CUI_BRIDGE_MOD_ALT &&
                   (unsigned)CUI_MOD_META == CUI_BRIDGE_MOD_META,
               "Input submit preserves bridge modifier bits");

static void bridge_input_submit(void *user, const cui_component_text_event *event) {
    if (event->event.kind != CUI_COMPONENT_EVENT_SUBMIT)
        return;
    const cui_bridge_node_record *node = user;
    cui_bridge_app *app = node->owner;
    if (app->event_count == app->max_events) {
        app->frame_error = CUI_BRIDGE_CAPACITY;
        return;
    }

    const cui_component_event_metadata *metadata = &event->event;
    cui_bridge_input_submit_notice_v1 notice = {0};
    if ((metadata->flags & CUI_COMPONENT_EVENT_HAS_SOURCE) &&
        metadata->source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD) {
        notice.source = CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1;
        notice.flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    }
    size_t count;
    const cui_event *events = cui_frame_events(app->ui, &count);
    if (events && (metadata->flags & CUI_COMPONENT_EVENT_HAS_INDEX) &&
        metadata->event_index < count && metadata->event_index <= UINT32_MAX) {
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        notice.event_index = (uint32_t)metadata->event_index;
        notice.modifiers =
            events[metadata->event_index].modifiers &
            (CUI_BRIDGE_MOD_SHIFT | CUI_BRIDGE_MOD_CTRL | CUI_BRIDGE_MOD_ALT | CUI_BRIDGE_MOD_META);
    }

    cui_bridge_event_payload payload = {.payload_kind = CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT};
    if (!node->input_password_purpose && event->has_text) {
        size_t length = event->text.length;
        if (length >= BRIDGE_EDIT_TEXT_CAPACITY) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return;
        }
        if (length) {
            payload.text = malloc(length + 1);
            if (!payload.text) {
                app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
                return;
            }
            memcpy(payload.text, event->text.data, length);
            payload.text[length] = 0;
            payload.text_length = (uint32_t)length;
        }
        notice.flags |= CUI_BRIDGE_INPUT_SUBMIT_HAS_TEXT_V1;
    }
    payload.notification.input_submit = notice;
    if (!bridge_enqueue_event(app, node->own_slot, metadata->frame_sequence,
                              CUI_BRIDGE_EVENT_SUBMIT, payload))
        free(payload.text);
}

static void bridge_suppress_edit_keys(cui_context *ui, const cui_bridge_node_record *node);

static void bridge_render_input(cui_bridge_app *app, cui_bridge_node_record *node,
                                const cui_theme *theme, cui_str name, cui_input_options options) {
    node->input_used = true;
    if (!options.disabled)
        bridge_suppress_edit_keys(app->ui, node);
    cui_input_result result =
        node->input_submit_notifications
            ? cui_input_events(app->ui, node->id, theme, name, node->edit, &node->input_state,
                               options, (cui_component_text_handler){bridge_input_submit, node})
                  .control
            : cui_input_ex(app->ui, node->id, theme, name, node->edit, &node->input_state, options);
    if (result.changed)
        bridge_change(app, node->own_slot);
    if (result.error != CUI_EDIT_OK)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
}

static void bridge_render_input_group(cui_bridge_app *app, uint32_t slot,
                                      cui_bridge_node_record *node) {
    cui_input_group_addon addons[64];
    uint32_t slots[64];
    size_t count = 0;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        cui_bridge_node_record *item = &app->nodes[child];
        slots[count] = child;
        addons[count] =
            (cui_input_group_addon){.id = item->id,
                                    .alignment = (cui_input_group_alignment)item->step_status,
                                    .kind = CUI_INPUT_GROUP_BUTTON,
                                    .label = cui_string(item->text),
                                    .disabled = item->disabled};
        count++;
    }
    cui_input_group_options options = {.width = node->visual_width > 0 ? node->visual_width : 280,
                                       .name = cui_string(node->key),
                                       .placeholder = cui_string(node->detail),
                                       .input = {.disabled = node->disabled,
                                                 .masked = node->input_password_purpose != 0,
                                                 .content_type = node->input_password_purpose},
                                       .design_size = (cui_design_size)node->size};
    node->input_used = true;
    cui_id field = bridge_input_group_field_id(node->id);
    cui_input_group_result result =
        node->input_submit_notifications
            ? cui_input_group_events(
                  app->ui, node->id, field, &app->theme, node->edit, &node->input_group_state,
                  addons, count, options,
                  (cui_input_group_handler){.on_text = bridge_input_submit, .user = node})
                  .control
            : cui_input_group(app->ui, node->id, field, &app->theme, node->edit,
                              &node->input_group_state, addons, count, options);
    if (result.error != CUI_FORM_OK || result.input.error != CUI_EDIT_OK)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
    if (result.input.changed)
        bridge_change(app, slot);
    if (result.activated_addon)
        for (size_t i = 0; i < count; ++i)
            if (addons[i].id == result.activated_addon)
                bridge_click_simple(app, slots[i]);
}
_Static_assert(sizeof(cui_bridge_tabs_reorder_notice_v1) <=
                       sizeof(cui_bridge_table_notification_v1) &&
                   _Alignof(cui_bridge_tabs_reorder_notice_v1) <=
                       _Alignof(cui_bridge_table_notification_v1),
               "Tabs reorder must preserve the V1 payload union");

static void bridge_tabs_requested_move(cui_bridge_app *app, uint32_t slot,
                                       const bridge_group_scratch *scratch, size_t count,
                                       cui_tab_drop drop) {
    cui_bridge_tabs_reorder_notice_v1 notice = {
        .source = drop.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD
                      ? CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1
                      : CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
        .flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1};
    if (drop.event_index <= UINT16_MAX) {
        notice.event_index = (uint16_t)drop.event_index;
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
    }
    for (size_t i = 0; i < count; ++i) {
        uint32_t item = scratch->binding.slots[i];
        cui_bridge_node handle = {item, app->nodes[item].generation};
        if (scratch->tabs[i].id == drop.moved)
            notice.moved = handle;
        else if (scratch->tabs[i].id == drop.before)
            notice.before = handle;
    }
    if (notice.moved.slot && (!drop.before || notice.before.slot))
        bridge_enqueue_event(
            app, slot, cui_frame_sequence(app->ui), CUI_BRIDGE_EVENT_REQUEST,
            (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_TABS_REORDER,
                                       .notification.tabs_reorder = notice});
}

static void bridge_render_group(cui_bridge_app *app, uint32_t slot, cui_bridge_node_record *node) {
    bool accordion = node->kind == CUI_BRIDGE_ACCORDION;
    size_t style_bytes =
        accordion ? BRIDGE_GROUP_MAX_ITEMS * sizeof(cui_disclosure_trigger_style) : 0;
    bridge_group_scratch *scratch = malloc(sizeof *scratch + style_bytes);
    if (!scratch) {
        app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
        return;
    }
    scratch->binding.app = app;
    size_t count = 0;
    size_t heading_count = 0, title_count = 0;
    bool disclosure_style = false;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        cui_bridge_node_record *item = &app->nodes[child];
        scratch->binding.slots[count] = child;
        scratch->radios[count] =
            (cui_radio_group_item){item->id, cui_string(item->text), item->disabled};
        scratch->tabs[count] =
            (cui_choice_item){item->id, cui_string(item->text), item->disabled || node->disabled};
        scratch->menu_entries[count] = (cui_menu_entry){.id = item->id,
                                                        .label = cui_string(item->text),
                                                        .disabled = item->disabled,
                                                        .kind = CUI_MENU_ACTION};
        scratch->steps[count] = (cui_step){.title = cui_string(item->text),
                                           .description = cui_string(item->detail),
                                           .status = (cui_step_status)item->step_status,
                                           .disabled = item->disabled};
        scratch->step_icons[count] =
            (cui_stepper_icon){.present = item->image_pixels != NULL,
                               .bitmap = {.pixels = item->image_pixels,
                                          .width = item->image_frame.width,
                                          .height = item->image_frame.height,
                                          .stride = item->image_frame.stride,
                                          .revision = item->image_frame.revision}};
        scratch->disclosures[count] =
            (cui_disclosure_item){item->id, cui_string(item->text), item->disabled};
        scratch->opened[count] = item->checked;
        if (accordion) {
            scratch->disclosure_styles[count] = item->disclosure_style
                                                    ? *item->disclosure_style
                                                    : (cui_disclosure_trigger_style){0};
            disclosure_style |= item->disclosure_style != NULL;
            if (item->disclosure_headings)
                heading_count = count + 1;
            if (item->disclosure_titles)
                title_count = count + 1;
        }
        count++;
    }
    if (node->kind == CUI_BRIDGE_RADIO_GROUP) {
        cui_id selected = 0;
        if (node->value > 0) {
            uint32_t index = (uint32_t)node->value;
            if (index <= app->max_nodes && app->nodes[index].live &&
                app->nodes[index].parent == slot)
                selected = app->nodes[index].id;
        }
        cui_selection_indicator_parts parts[64];
        cui_radio_group_content content[CUI_RADIO_GROUP_MAX] = {0};
        bool has_content = false, named = false, authored = node->shadows.schema_version != 0;
        bool has_tooltip = false, item_paint = false;
        bool has_backgrounds = node->state_backgrounds != NULL;
        bridge_radio_group_draw_v2 *draw_v2 =
            cui_frame_backgrounds_enabled(app->ui) ? app->radio_group_draw_v2 : NULL;
        for (size_t i = 0; i < count; ++i) {
            cui_bridge_node_record *item = &app->nodes[scratch->binding.slots[i]];
            content[i].description = cui_string(item->detail);
            content[i].tooltip = bridge_radio_tooltip(app, item->own_slot);
            has_tooltip |= content[i].tooltip != NULL;
            item_paint |= item->radio_paints != NULL;
            if (item->radio_item_content && item->first_child) {
                content[i].content = bridge_item_content;
                content[i].content_user = item;
            }
            has_content |= content[i].description.length != 0 || content[i].content;
            parts[i].indicator = bridge_indicator_id(item);
            named |= bridge_target_style(item, CUI_BRIDGE_SHADOW_INDICATOR) != NULL;
            authored |= item->shadows.schema_version != 0;
            if (draw_v2) {
                draw_v2->items[i] =
                    bridge_state_backgrounds(node->state_backgrounds, item->state_backgrounds);
                has_backgrounds |= item->state_backgrounds != NULL;
            }
        }
        has_content |= has_tooltip;
        cui_radio_group_options options = {.vertical = true,
                                           .disabled = node->disabled,
                                           .design_size = (cui_design_size)node->size};
        cui_radio_group_presentation presentation = {.motion = bridge_control_motion(app, slot),
                                                     .parts = named ? parts : NULL,
                                                     .part_count = named ? count : 0,
                                                     .custom_tab_index =
                                                         node->radio_custom_tab_index,
                                                     .tab_index = node->radio_tab_index};
        bridge_radio_item_paints item_styles = {app, node->first_child};
        cui_radio_group_styles styles = {
            .group = node->radio_paints ? bridge_radio_group_paint : NULL,
            .group_user = node,
            .items = {.instance = item_paint ? bridge_radio_item_paint : NULL,
                      .user = &item_styles}};
        cui_radio_group_backgrounds backgrounds = {0};
        if (draw_v2 && has_backgrounds)
            backgrounds = (cui_radio_group_backgrounds){draw_v2->items, count, &draw_v2->workspace};
        cui_radio_group_result result =
            cui_radio_group_present_styled_v2(
                app->ui, node->id, &app->theme, scratch->radios, count, &selected,
                &node->radio_group_state, options, presentation, has_content ? content : NULL,
                has_content ? count : 0, styles, (cui_selection_handler){0}, backgrounds)
                .legacy;
        if (!result.valid &&
            (named || authored || has_tooltip || item_paint || node->radio_paints ||
             backgrounds.items) &&
            app->frame_error == CUI_BRIDGE_OK)
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
        if (result.valid) {
            bridge_apply_parts(app, node);
            for (size_t i = 0; i < count; ++i) {
                cui_bridge_node_record *item = &app->nodes[scratch->binding.slots[i]];
                bridge_apply_control_cursor(app->ui, item);
                bridge_apply_parts(app, item);
            }
        }
        if (result.changed) {
            for (size_t i = 0; i < count; i++)
                if (scratch->radios[i].id == selected)
                    node->value = scratch->binding.slots[i];
            bridge_change(app, slot);
        }
    } else if (node->kind == CUI_BRIDGE_TABS) {
        cui_id selected = 0;
        if (node->value > 0) {
            uint32_t index = (uint32_t)node->value;
            if (index <= app->max_nodes && app->nodes[index].live &&
                app->nodes[index].parent == slot)
                selected = app->nodes[index].id;
        }
        cui_tabs_options options = {.disabled = node->disabled,
                                    .design_size = (cui_design_size)node->size};
        bridge_tabs_owned *tabs = node->tabs;
        if (tabs && tabs->drag_enabled)
            options.drag = &tabs->drag;
        if (tabs && tabs->layout.extent > 0) {
            options.vertical = (tabs->layout.flags & CUI_BRIDGE_TABS_VERTICAL_V1) != 0;
            options.manual_activation =
                (tabs->layout.flags & CUI_BRIDGE_TABS_MANUAL_ACTIVATION_V1) != 0;
            options.scroll = &tabs->scroll;
            options.bar_extent = tabs->layout.extent;
            options.scrollbar = options.reveal_selected = true;
            options.scrollbar_style = node->scrollbar_style;
            if (tabs->layout.flags & CUI_BRIDGE_TABS_OVERFLOW_MENU_V1) {
                options.overflow = &tabs->overflow;
                options.overflow->entries = scratch->menu_entries;
                options.overflow->options.popup.viewport =
                    (cui_rect){0, 0, app->width, app->height};
                options.overflow->options.popup.dt = cui_frame_delta(app->ui);
                options.overflow->options.popup.design_size = options.design_size;
            }
        }
        cui_tab_drop drop = {0};
        bool keyboard_reorder = tabs && tabs->keyboard_reorder;
        bool changed = cui_tabs_retain_focus_reveal(
            app->ui, node->id, &app->theme, scratch->tabs, count, &selected, options,
            bridge_group_panel, &scratch->binding, tabs ? &tabs->last_focus : NULL,
            keyboard_reorder, options.drag || keyboard_reorder ? &drop : NULL);
        if (options.overflow)
            options.overflow->entries = NULL;
        if (changed) {
            for (size_t i = 0; i < count; i++)
                if (scratch->tabs[i].id == selected)
                    node->value = scratch->binding.slots[i];
            bridge_change(app, slot);
        }
        if (drop.moved)
            bridge_tabs_requested_move(app, slot, scratch, count, drop);
    } else if (node->kind == CUI_BRIDGE_LIST || node->kind == CUI_BRIDGE_MENU) {
        cui_id selected = 0;
        if (node->value > 0) {
            uint32_t index = (uint32_t)node->value;
            if (index <= app->max_nodes && app->nodes[index].live &&
                app->nodes[index].parent == slot)
                selected = app->nodes[index].id;
        }
        cui_menu_command command = {0};
        bool changed;
        if (node->kind == CUI_BRIDGE_LIST) {
            cui_list_options options = {0};
            cui_scrollbar_style scrollbar;
            if (node->list_visible_rows) {
                scrollbar = node->scrollbar_style ? *node->scrollbar_style : app->theme.scrollbar;
                if (scrollbar.visibility == CUI_SCROLLBAR_INHERIT)
                    scrollbar.visibility = CUI_SCROLLBAR_VISIBLE;
                options = (cui_list_options){.disabled = node->disabled,
                                             .visible_begin = node->list_state.first_visible,
                                             .visible_count = node->list_visible_rows,
                                             .dt = cui_frame_delta(app->ui),
                                             .scrollbar_style = &scrollbar};
            }
            options.design_size = (cui_design_size)node->size;
            changed = cui_list(app->ui, node->id, &app->theme, scratch->tabs, count, &selected,
                               &node->list_state, options);
        } else {
            uint8_t sidebar_role = bridge_sidebar_slot_role(app, node);
            if (sidebar_role)
                bridge_prepare_inline_popup(app, node);
            changed = cui_menu_events(
                          app->ui, node->id, &app->theme, cui_string(node->text), scratch->tabs,
                          count, &selected, &node->choice_popup,
                          (cui_choice_popup_options){.disabled = node->disabled,
                                                     .viewport = {0, 0, app->width, app->height},
                                                     .side = bridge_sidebar_menu_side(sidebar_role),
                                                     .dt = .016f,
                                                     .design_size = (cui_design_size)node->size,
                                                     .scrollbar_style = node->scrollbar_style},
                          (cui_menu_command_handler){bridge_capture_menu_command, &command})
                          .legacy_activated;
            if (sidebar_role)
                app->bounded_choice_open |= node->choice_popup.overlay.open;
        }
        if (changed) {
            for (size_t i = 0; i < count; i++)
                if (scratch->tabs[i].id == selected)
                    node->value = scratch->binding.slots[i];
            bridge_change_at(app, slot, cui_frame_sequence(app->ui), 0,
                             node->kind == CUI_BRIDGE_MENU ? &command : NULL);
        }
    } else if (node->kind == CUI_BRIDGE_STEPPER) {
        if (count) {
            size_t current = 0;
            for (size_t i = 0; i < count; i++)
                if (scratch->binding.slots[i] == (uint32_t)node->value)
                    current = i;
            bool changed;
            if (node->stepper_layout != BRIDGE_STEPPER_BUTTONS) {
                bridge_stepper_request request = {current};
                cui_stepper_visual_options options = {
                    .vertical = node->stepper_vertical,
                    .disabled = node->disabled,
                    .density = (cui_stepper_density)node->stepper_density,
                    .design_size = (cui_design_size)node->size,
                    .icons = scratch->step_icons,
                    .icon_count = count};
                cui_stepper_navigation_handler handler = {bridge_stepper_requested, &request};
                cui_stepper_navigation_result result;
                if (node->stepper_layout >= BRIDGE_STEPPER_FILL) {
                    cui_stepper_layout layout = CUI_STEPPER_LAYOUT_FILL;
                    if (node->stepper_layout == BRIDGE_STEPPER_WRAPPED_FILL)
                        layout = CUI_STEPPER_LAYOUT_WRAPPED_FILL;
                    else if (node->stepper_layout == BRIDGE_STEPPER_CENTERED_FILL)
                        layout = CUI_STEPPER_LAYOUT_CENTERED_FILL;
                    cui_stepper_presentation_options presentation = {.layout = layout,
                                                                     .width = node->visual_width,
                                                                     .height = node->visual_height};
                    result = cui_stepper_present(app->ui, node->id, &app->theme, scratch->steps,
                                                 count, current, options, presentation, handler);
                    if (result.valid && request.requested != current)
                        cui_invalidate(app->ui);
                } else
                    result = cui_stepper_visual_navigation(app->ui, node->id, &app->theme,
                                                           scratch->steps, count, current, options,
                                                           handler);
                changed = result.valid && request.requested != current;
                if (changed)
                    current = request.requested;
            } else {
                changed = cui_stepper(app->ui, node->id, &app->theme, scratch->steps, count,
                                      &current, false, node->disabled);
            }
            if (changed) {
                node->value = scratch->binding.slots[current];
                bridge_change(app, slot);
            }
        }
    } else if (node->kind == CUI_BRIDGE_DROPDOWN_BUTTON) {
        cui_id action = 0;
        cui_menu_command command = {0};
        cui_dropdown_button_options options = {
            .disabled = node->disabled,
            .design_size = (cui_design_size)node->size,
            .menu = {.popup = {.viewport = {0, 0, app->width, app->height}, .dt = .016f},
                     .scrollbar_style = node->scrollbar_style}};
        cui_dropdown_button_result result =
            cui_dropdown_button_events(
                app->ui, node->id, node->id | (UINT64_C(1) << 61), node->id | (UINT64_C(1) << 60),
                &app->theme, cui_string(node->text), cui_string(node->detail),
                scratch->menu_entries, count, &action, &node->menu_state, options,
                (cui_dropdown_event_handlers){.menu = {bridge_capture_menu_command, &command}})
                .legacy;
        if (result.action_activated)
            bridge_click_simple(app, slot);
        if (result.menu_activated) {
            for (size_t i = 0; i < count; i++)
                if (scratch->menu_entries[i].id == action)
                    node->value = scratch->binding.slots[i];
            bridge_change_at(app, slot, cui_frame_sequence(app->ui), 0, &command);
        }
    } else if (node->kind == CUI_BRIDGE_SELECT || node->kind == CUI_BRIDGE_COMBOBOX) {
        cui_id selected = 0;
        if (node->value > 0) {
            uint32_t index = (uint32_t)node->value;
            if (index <= app->max_nodes && app->nodes[index].live &&
                app->nodes[index].parent == slot)
                selected = app->nodes[index].id;
        }
        cui_choice_popup_options options = {.disabled = node->disabled,
                                            .viewport = {0, 0, app->width, app->height},
                                            .dt = .016f,
                                            .design_size = (cui_design_size)node->size,
                                            .scrollbar_style = node->scrollbar_style};
        cui_size trigger_size = {node->visual_width, node->visual_height};
        const bool toolbar_choice = bridge_dock_toolbar_choice(node);
        if (toolbar_choice) {
            bridge_prepare_inline_popup(app, node);
            const float limit = cui_core_inherited_width_limit(app->ui);
            const float width = trigger_size.width > 0 ? trigger_size.width : 144;
            trigger_size.width = limit > 0 ? fminf(width, limit) : width;
            options.width = trigger_size.width;
            if (node->kind == CUI_BRIDGE_SELECT && trigger_size.height == 0) {
                cui_design_metrics design;
                trigger_size.height =
                    cui_design_measure(options.design_size, app->theme.font_size / 16, &design)
                        ? design.control_height
                        : app->theme.control_height;
            }
        }
        const bool notification_choice = app->notification_slot_width > 0;
        if (notification_choice) {
            options.disabled |= app->notification_slot_ending;
            cui_overlay *overlay = &node->choice_popup.overlay;
            if (overlay->open &&
                (options.disabled || !cui_core_previous_pointer_region(app->ui, node->id)))
                bridge_suspend_bounded_choice(app, overlay);
            bridge_prepare_inline_popup(app, node);
            float limit = cui_core_inherited_width_limit(app->ui);
            float width = limit > 0 ? fminf(limit, app->notification_slot_width)
                                    : app->notification_slot_width;
            trigger_size.width = trigger_size.width > 0 ? fminf(trigger_size.width, width) : width;
            options.width = trigger_size.width;
            if (node->kind == CUI_BRIDGE_SELECT) {
                cui_design_metrics design;
                trigger_size.height = options.design_size != CUI_DESIGN_INHERIT &&
                                              cui_design_measure(options.design_size,
                                                                 app->theme.font_size / 16, &design)
                                          ? design.control_height
                                          : app->theme.control_height;
            }
        }
        bool changed = false;
        if (node->kind == CUI_BRIDGE_SELECT) {
            changed = cui_select_sized_internal(
                app->ui, node->id, &app->theme, cui_string(node->text), cui_string(node->detail),
                scratch->tabs, count, &selected, &node->choice_popup, options, trigger_size);
        } else {
            cui_combobox_result result = cui_combobox_sized_internal(
                app->ui, node->id, &app->theme, cui_string(node->detail), node->edit, scratch->tabs,
                count, scratch->filtered, 64, &selected, &node->choice_popup, options,
                trigger_size);
            changed = result.changed;
            if (result.query_changed)
                bridge_combobox_change(app, slot, CUI_BRIDGE_COMBOBOX_QUERY_V1);
            if (result.error != CUI_EDIT_OK)
                app->frame_error = CUI_BRIDGE_CORE_ERROR;
        }
        if (app->data_table_live_cell || bridge_description_choice(node) || notification_choice ||
            toolbar_choice)
            app->bounded_choice_open |= node->choice_popup.overlay.open;
        if (changed) {
            for (size_t i = 0; i < count; i++)
                if (scratch->tabs[i].id == selected)
                    node->value = scratch->binding.slots[i];
            if (node->kind == CUI_BRIDGE_COMBOBOX)
                bridge_combobox_change(app, slot, CUI_BRIDGE_COMBOBOX_SELECTION_V1);
            else
                bridge_change(app, slot);
        }
    } else {
        const cui_bridge_disclosure_config_v1 *config = node->disclosure_config;
        uint32_t flags = config ? config->flags : 0;
        cui_accordion_options options = {
            .multiple = !(flags & CUI_BRIDGE_DISCLOSURE_SINGLE_V1),
            .collapsible = (flags & CUI_BRIDGE_DISCLOSURE_ALLOW_COLLAPSE_V1) != 0,
            .bordered = (flags & CUI_BRIDGE_DISCLOSURE_BORDERED_V1) != 0,
            .disabled = node->disabled,
        };
        bridge_activation_evidence evidence[BRIDGE_GROUP_MAX_ITEMS] = {0};
        bridge_disclosure_observations observations = {cui_frame_sequence(app->ui), evidence,
                                                       count};
        cui_disclosure_handler handler = {bridge_observe_disclosure, &observations};
        bool changed;
        bool styled_titles = node->disclosure_titles || title_count;
        if (count && (config || disclosure_style || node->disclosure_headings || heading_count ||
                      styled_titles)) {
            cui_disclosure_trigger_appearance *headings = NULL;
            if (heading_count) {
                headings = malloc(heading_count * sizeof *headings);
                if (!headings) {
                    free(scratch);
                    app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
                    return;
                }
                for (size_t i = 0; i < heading_count; ++i) {
                    const cui_bridge_node_record *item = &app->nodes[scratch->binding.slots[i]];
                    headings[i] = bridge_disclosure_heading_appearance(item->disclosure_headings);
                }
            }
            cui_disclosure_title_states *titles = NULL;
            if (title_count) {
                titles = malloc(title_count * sizeof *titles);
                if (!titles) {
                    free(headings);
                    free(scratch);
                    app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
                    return;
                }
                for (size_t i = 0; i < title_count; ++i) {
                    const cui_bridge_node_record *item = &app->nodes[scratch->binding.slots[i]];
                    titles[i] = bridge_disclosure_title_states(item->disclosure_titles);
                }
            }
            cui_disclosure_title_interactions interactions = {
                .trigger = bridge_disclosure_title_states(node->disclosure_titles),
                .items = titles,
                .item_count = title_count,
            };
            cui_disclosure_appearance appearance = {
                .trigger = bridge_disclosure_heading_appearance(node->disclosure_headings),
                .items = headings,
                .item_count = heading_count,
                .separator = node->disclosure_divider,
            };
            cui_box card;
            cui_disclosure_presentation paint = bridge_disclosure_presentation(config, &card);
            if (node->disclosure_headings || heading_count ||
                (paint.joined && appearance.separator))
                paint.appearance = &appearance;
            if (disclosure_style) {
                paint.trigger_styles = scratch->disclosure_styles;
                paint.trigger_style_count = count;
            }
            changed = cui_accordion_present_with_title_states(
                          app->ui, node->id, &app->theme, scratch->disclosures, count,
                          scratch->opened, options, paint, styled_titles ? &interactions : NULL,
                          bridge_group_panel, &scratch->binding, handler)
                          .changed;
            free(titles);
            free(headings);
        } else if (count) {
            changed = cui_accordion_events(app->ui, node->id, &app->theme, scratch->disclosures,
                                           count, scratch->opened, options, bridge_group_panel,
                                           &scratch->binding, handler)
                          .changed;
        } else {
            changed =
                cui_accordion(app->ui, node->id, &app->theme, scratch->disclosures, count,
                              scratch->opened, options, bridge_group_panel, &scratch->binding);
        }
        if (changed) {
            for (size_t i = 0; i < count; i++) {
                cui_bridge_node_record *item = &app->nodes[scratch->binding.slots[i]];
                if (item->checked != scratch->opened[i]) {
                    bool previous = item->checked;
                    item->checked = scratch->opened[i];
                    bridge_disclosure_change(app, scratch->binding.slots[i], slot, previous,
                                             evidence[i]);
                }
            }
        }
    }
    if (bridge_choice_shadow_kind(node->kind))
        bridge_apply_choice_shadows(app, node, node->id,
                                    node->kind == CUI_BRIDGE_DROPDOWN_BUTTON
                                        ? node->menu_state.overlay.id
                                        : node->choice_popup.overlay.id);
    free(scratch);
}
static void bridge_render_chrome(cui_bridge_app *app, uint32_t slot, cui_bridge_node_record *node) {
    (void)slot;
    cui_chrome_item regions[3][64];
    size_t counts[3] = {0};
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        cui_bridge_node_record *item = &app->nodes[child];
        unsigned region = node->kind == CUI_BRIDGE_STATUS_BAR ? item->step_status : 0;
        regions[region][counts[region]++] =
            (cui_chrome_item){.id = item->id, .text = cui_string(item->text)};
    }
    if (node->kind == CUI_BRIDGE_STATUS_BAR) {
        if (!cui_status_bar(app->ui, node->id, &app->theme,
                            (cui_chrome_region){regions[0], counts[0]},
                            (cui_chrome_region){regions[1], counts[1]},
                            (cui_chrome_region){regions[2], counts[2]},
                            (cui_status_bar_options){.name = cui_string(node->text)}))
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else {
        (void)cui_title_bar(app->ui, node->id, &app->theme, &node->title_bar_state, regions[0],
                            counts[0], (cui_title_bar_options){.name = cui_string(node->text)});
    }
}
static void bridge_render_toolbar(cui_bridge_app *app, uint32_t slot,
                                  cui_bridge_node_record *node) {
    (void)slot;
    cui_toolbar_item items[64];
    bridge_panel_binding bindings[64];
    size_t count = 0;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        bindings[count] = (bridge_panel_binding){app, child};
        items[count] = (cui_toolbar_item){
            .id = app->nodes[child].id, .render = bridge_toolbar_render, .user = &bindings[count]};
        count++;
    }
    cui_toolbar_options options = {.label = cui_string(node->text),
                                   .disabled = node->disabled,
                                   .design_size = (cui_design_size)node->size};
    if (!cui_toolbar(app->ui, node->id, &app->theme, items, count, options))
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
}
static cui_image_load bridge_image_loader(void *user, cui_image_source source) {
    (void)source;
    cui_bridge_node_record *node = user;
    if (!node->image_pixels)
        return (cui_image_load){.status = CUI_IMAGE_PENDING};
    return (cui_image_load){.status = CUI_IMAGE_READY, .frames = &node->image_frame, .count = 1};
}
typedef struct {
    cui_bridge_node_record *node;
    cui_id description_retry;
} bridge_attachment_binding;

_Static_assert(sizeof(cui_bridge_attachment_action_v1) == sizeof(cui_bridge_table_notification_v1),
               "Attachment action must preserve the V1 payload union");
_Static_assert((int)CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 ==
                       (int)CUI_COMPONENT_EVENT_SOURCE_POINTER &&
                   (int)CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1 ==
                       (int)CUI_COMPONENT_EVENT_SOURCE_KEYBOARD &&
                   (int)CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 ==
                       (int)CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY,
               "Attachment source uses shared event origins");

static uint32_t bridge_attachment_action_part(bridge_attachment_binding binding, cui_id target) {
    cui_id card = binding.node->id;
    if (target == card)
        return CUI_BRIDGE_ATTACHMENT_ACTION_PART_CARD_V1;
    if (target == cui_attachment_remove_id(card))
        return CUI_BRIDGE_ATTACHMENT_ACTION_PART_REMOVE_V1;
    if (target == cui_attachment_retry_id(card))
        return CUI_BRIDGE_ATTACHMENT_ACTION_PART_MEDIA_RETRY_V1;
    if (target && target == binding.description_retry)
        return CUI_BRIDGE_ATTACHMENT_ACTION_PART_DESCRIPTION_RETRY_V1;
    return CUI_BRIDGE_ATTACHMENT_ACTION_PART_UNKNOWN_V1;
}

static void bridge_attachment_action(void *user, const cui_attachment_action_event *event) {
    bridge_attachment_binding *binding = user;
    cui_bridge_node_record *node = binding->node;
    const cui_component_event_metadata *evidence = &event->event;
    const uint32_t action_bits[] = {
        [CUI_ATTACHMENT_ACTION_OPEN] = CUI_BRIDGE_ATTACHMENT_OPEN_V1,
        [CUI_ATTACHMENT_ACTION_REMOVE] = CUI_BRIDGE_ATTACHMENT_REMOVE_V1,
        [CUI_ATTACHMENT_ACTION_RETRY] = CUI_BRIDGE_ATTACHMENT_RETRY_V1,
    };
    cui_bridge_attachment_action_v1 action = {.action = action_bits[event->action]};
    if (evidence->flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION)
        action.part = bridge_attachment_action_part(*binding, evidence->activation.target);
    if (evidence->flags & CUI_COMPONENT_EVENT_HAS_SOURCE) {
        action.source = (uint32_t)evidence->source;
        action.flags |= CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    }
    if ((evidence->flags & CUI_COMPONENT_EVENT_HAS_INDEX) && evidence->event_index <= UINT32_MAX) {
        action.event_index = (uint32_t)evidence->event_index;
        action.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
    }
    const cui_bridge_event_payload payload = {
        .payload_kind = CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION,
        .notification.attachment_action = action,
        .value = action.action,
    };
    bridge_enqueue_click(node->owner, node->own_slot, evidence->frame_sequence, payload);
}

static void bridge_attachment_slot_render(cui_context *ui, cui_id id, void *user, float width,
                                          float height) {
    (void)id;
    if (width <= 0)
        return;
    cui_bridge_node_record *slot = user;
    cui_bridge_app *app = slot->owner;
    bool preview = slot->attachment_role == CUI_BRIDGE_ATTACHMENT_SLOT_MEDIA_V1 ||
                   slot->attachment_role == CUI_BRIDGE_ATTACHMENT_SLOT_OVERLAY_V1;
    bool was_disabled = app->render_disabled;
    bool disabled = was_disabled || slot->disabled || app->nodes[slot->parent].disabled;
    app->render_disabled = disabled;
    cui_begin_box(ui, slot->id,
                  (cui_box){.width = width,
                            .fixed_width = true,
                            .height = preview ? height : 0,
                            .gap = slot->gap,
                            .clip = true,
                            .inert = disabled,
                            .row = slot->kind == CUI_BRIDGE_ROW,
                            .align_x = preview ? CUI_ALIGN_CENTER : CUI_ALIGN_START,
                            .align_y = CUI_ALIGN_CENTER});
    bridge_item_content(ui, slot);
    cui_end_box(ui);
    bridge_apply_shadows(app, slot);
    app->render_disabled = was_disabled;
}

static void bridge_render_attachment(cui_bridge_app *app, cui_bridge_node_record *node) {
    const cui_bridge_attachment_config_v1 *config = node->attachment_config;
    uint32_t flags = config ? config->flags : 0;
    cui_bridge_node_record *slots[CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1 + 1] = {0};
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
        slots[app->nodes[child].attachment_role] = &app->nodes[child];
    cui_attachment_child children[3];
    size_t count = 0;
    bridge_attachment_binding binding = {.node = node};
    if ((!config && !node->first_child) || node->text[0]) {
        children[count] =
            (cui_attachment_child){.kind = CUI_ATTACHMENT_TITLE, .text = cui_string(node->text)};
        if (config)
            bridge_attachment_apply_text(&children[count], config->title,
                                         (flags & CUI_BRIDGE_ATTACHMENT_TITLE_STATUS_V1) != 0,
                                         config->title_status);
        count++;
    }
    if (node->detail[0]) {
        binding.description_retry =
            cui_attachment_child_part_id(node->id, count, CUI_ATTACHMENT_CHILD_PART_RETRY);
        children[count] = (cui_attachment_child){.kind = CUI_ATTACHMENT_DESCRIPTION,
                                                 .text = cui_string(node->detail)};
        if (config)
            bridge_attachment_apply_text(&children[count], config->description,
                                         (flags & CUI_BRIDGE_ATTACHMENT_DESCRIPTION_STATUS_V1) != 0,
                                         config->description_status);
        count++;
    }
    if (slots[CUI_BRIDGE_ATTACHMENT_SLOT_METADATA_V1])
        children[count++] =
            (cui_attachment_child){.kind = CUI_ATTACHMENT_CUSTOM,
                                   .render = bridge_attachment_slot_render,
                                   .user = slots[CUI_BRIDGE_ATTACHMENT_SLOT_METADATA_V1]};
    cui_attachment_options options = cui_attachment_options_default();
    options.model.status = (cui_attachment_status)node->attachment_status;
    options.model.progress_known = !(flags & CUI_BRIDGE_ATTACHMENT_INDETERMINATE_V1);
    options.model.progress = (float)(node->value * 100.0);
    options.model.width = node->visual_width;
    options.model.design_size = (cui_design_size)node->size;
    options.model.vertical = (flags & CUI_BRIDGE_ATTACHMENT_VERTICAL_V1) != 0;
    options.model.media = (flags & CUI_BRIDGE_ATTACHMENT_MEDIA_V1) != 0;
    if (slots[CUI_BRIDGE_ATTACHMENT_SLOT_MEDIA_V1]) {
        options.media_content = bridge_attachment_slot_render;
        options.media_user = slots[CUI_BRIDGE_ATTACHMENT_SLOT_MEDIA_V1];
    }
    if (slots[CUI_BRIDGE_ATTACHMENT_SLOT_OVERLAY_V1]) {
        options.model.media = true;
        options.media_overlay = bridge_attachment_slot_render;
        options.overlay_user = slots[CUI_BRIDGE_ATTACHMENT_SLOT_OVERLAY_V1];
    }
    if (slots[CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1]) {
        options.actions = bridge_attachment_slot_render;
        options.actions_user = slots[CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1];
        options.actions_width = slots[CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1]->visual_width;
    }
    uint32_t actions = node->disabled ? 0 : node->attachment_actions;
    options.model.identified = actions != 0;
    if (config && config->media_aspect)
        options.model.media_aspect = config->media_aspect;
    options.children = children;
    options.child_count = count;
    options.name = cui_string(node->text);
    options.now_seconds = cui_frame_time(app->ui);
    if (node->image_pixels) {
        options.image_state = &node->image_state;
        options.image_source = (cui_image_source){.kind = CUI_IMAGE_CUSTOM, .identity = node->id};
        options.image_loader = bridge_image_loader;
        options.image_user = node;
    }
    cui_attachment_metadata_style metadata = {0};
    if (config) {
        metadata = (cui_attachment_metadata_style){
            .title = bridge_attachment_text_style(config->title),
            .description = bridge_attachment_text_style(config->description),
            .custom_title = (config->title.flags & CUI_BRIDGE_ATTACHMENT_TEXT_STYLE_V1) != 0,
            .custom_description =
                (config->description.flags & CUI_BRIDGE_ATTACHMENT_TEXT_STYLE_V1) != 0,
        };
    }
    const cui_attachment_handler handler = {
        .on_activate = actions & CUI_BRIDGE_ATTACHMENT_OPEN_V1 ? bridge_attachment_action : NULL,
        .on_remove = actions & CUI_BRIDGE_ATTACHMENT_REMOVE_V1 ? bridge_attachment_action : NULL,
        .on_retry = actions & CUI_BRIDGE_ATTACHMENT_RETRY_V1 ? bridge_attachment_action : NULL,
        .user = &binding,
    };
    unsigned interaction_flags = 0;
    if (node->first_child)
        interaction_flags |= CUI_ATTACHMENT_RETAINED_SLOTS;
    if (handler.on_activate)
        interaction_flags |= CUI_ATTACHMENT_FOCUSABLE_OPEN;
    if (handler.on_remove)
        interaction_flags |= CUI_ATTACHMENT_PERSISTENT_REMOVE;
    if (node->disabled)
        interaction_flags |= CUI_ATTACHMENT_DISABLED;
    cui_attachment_result result =
        cui_attachment_present_events(app->ui, node->id, &app->theme, node->attachment_state,
                                      options, handler, config ? &metadata : NULL,
                                      interaction_flags)
            .control;
    if (!result.valid)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
}
_Static_assert(sizeof(cui_bridge_tree_notice_v1) <= sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_tree_notice_v1) <= _Alignof(cui_bridge_attachment_action_v1),
               "Tree must preserve the V1 payload union");
_Static_assert(sizeof(cui_bridge_tree_activation_notice_v1) <=
                       sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_tree_activation_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Tree activation must preserve the V1 payload union");
_Static_assert(sizeof(cui_bridge_tree_context_notice_v1) <=
                       sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_tree_context_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Tree context must preserve the V1 payload union");
_Static_assert(sizeof(cui_bridge_tree_membership_notice_v1) <=
                       sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_tree_membership_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Tree membership must preserve the V1 payload union");
_Static_assert(sizeof(cui_bridge_tree_drop_notice_v1) <= sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_tree_drop_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Tree drop must preserve the V1 payload union");
_Static_assert(sizeof(cui_bridge_tree_transfer_notice_v1) <=
                       sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_tree_transfer_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Tree transfer must preserve the V1 payload union");
typedef struct {
    uint64_t frame;
    cui_id selected_key;
    cui_bridge_tree_notice_v1 selection, expansions[BRIDGE_TREE_ITEM_LIMIT];
    const uint32_t *slots;
    bridge_tree_invocation *invocations;
    bridge_tree_context *requests;
    bridge_tree_membership *memberships;
    bridge_tree_drop *drops;
    const cui_tree_model *model;
    cui_bridge_app *app;
    uint32_t source_tree;
    size_t invocation_count, request_count, membership_count, drop_count, capacity;
} bridge_tree_observations;

static cui_bridge_tree_notice_v1 bridge_tree_evidence(const bridge_tree_observations *observations,
                                                      const cui_component_event_metadata *event) {
    bridge_activation_evidence evidence =
        bridge_copy_activation_evidence(observations->frame, event);
    return (cui_bridge_tree_notice_v1){
        .event_index = evidence.event_index,
        .source = evidence.source,
        .flags = evidence.flags,
    };
}
static void bridge_tree_observe_selection(void *user, const cui_tree_selection_change *change) {
    bridge_tree_observations *observations = user;
    observations->selected_key = change->value;
    observations->selection = bridge_tree_evidence(observations, &change->event);
}
static void bridge_tree_observe_expansion(void *user, const cui_tree_expansion_change *change) {
    bridge_tree_observations *observations = user;
    observations->expansions[change->node_index] =
        bridge_tree_evidence(observations, &change->event);
}
static size_t bridge_tree_observation_count(const bridge_tree_observations *observations) {
    return observations->invocation_count + observations->request_count +
           observations->membership_count + observations->drop_count;
}
static void bridge_tree_observe_membership(void *user, const cui_tree_membership_change *change) {
    bridge_tree_observations *observations = user;
    size_t order = bridge_tree_observation_count(observations);
    if (order == observations->capacity)
        return;
    cui_bridge_tree_notice_v1 evidence = bridge_tree_evidence(observations, &change->event);
    observations->memberships[observations->membership_count++] =
        (bridge_tree_membership){.notice = {.event_index = evidence.event_index,
                                            .source = evidence.source,
                                            .flags = evidence.flags,
                                            .previous = change->previous,
                                            .selected = change->selected},
                                 .item_slot = observations->slots[change->node_index],
                                 .order = order};
}
static void bridge_tree_observe_activation(void *user, const cui_tree_activation *activation) {
    bridge_tree_observations *observations = user;
    size_t order = bridge_tree_observation_count(observations);
    if (order == observations->capacity)
        return;
    cui_bridge_tree_notice_v1 evidence = bridge_tree_evidence(observations, &activation->event);
    observations->invocations[observations->invocation_count++] =
        (bridge_tree_invocation){.slot = observations->slots[activation->node_index],
                                 .source = evidence.source,
                                 .flags = evidence.flags,
                                 .event_index = evidence.event_index,
                                 .order = order};
}
static uint8_t bridge_activation_pointer_type(cui_pointer_type type) {
    switch (type) {
    case CUI_POINTER_MOUSE:
        return CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1;
    case CUI_POINTER_TOUCH:
        return CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1;
    case CUI_POINTER_PEN:
        return CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1;
    }
    return CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1;
}

static bool bridge_tree_transfer_enabled(const cui_bridge_app *app, uint32_t slot) {
    const cui_bridge_node_record *tree = &app->nodes[slot];
    if (!tree->live || tree->kind != CUI_BRIDGE_TREE || !tree->tree_drag ||
        !tree->tree_drag->group || tree->tree_drag->mode == CUI_BRIDGE_TREE_DROP_OFF_V1)
        return false;
    for (uint32_t owner = slot; owner; owner = app->nodes[owner].parent)
        if (app->nodes[owner].disabled)
            return false;
    return true;
}

static bool bridge_tree_transfer_pair(const cui_bridge_app *app, uint32_t source,
                                      uint32_t destination, cui_pointer_type type) {
    if (source == destination || !bridge_tree_transfer_enabled(app, destination))
        return false;
    const bridge_tree_drag *from = app->nodes[source].tree_drag;
    const bridge_tree_drag *to = app->nodes[destination].tree_drag;
    return from->group == to->group &&
           (type != CUI_POINTER_TOUCH || (from->mode == CUI_BRIDGE_TREE_DROP_MOUSE_PEN_TOUCH_V1 &&
                                          to->mode == CUI_BRIDGE_TREE_DROP_MOUSE_PEN_TOUCH_V1));
}

static uint32_t bridge_tree_transfer_anchor(cui_bridge_app *app, uint32_t slot, float x, float y,
                                            cui_tree_drop_placement *placement, cui_rect *clip) {
    const cui_bridge_node_record *tree = &app->nodes[slot];
    if (!cui_core_pointer_over(app->ui, tree->id, x, y, clip))
        return 0;
    cui_id row = cui_core_previous_child_at(app->ui, tree->id, CUI_ROLE_TREEITEM, x, y);
    if (!row) {
        *placement = CUI_TREE_DROP_INTO;
        return slot;
    }
    if (!cui_core_pointer_over(app->ui, row, x, y, NULL))
        return 0;
    for (uint32_t i = tree->first_child; i; i = app->nodes[i].next_sibling) {
        const cui_bridge_node_record *item = &app->nodes[i];
        if (cui_tree_row_id(tree->id, item->id) != row)
            continue;
        cui_rect bounds = cui_bounds(app->ui, row);
        if (item->disabled || bounds.h <= 0)
            return 0;
        float fraction = (y - bounds.y) / bounds.h;
        bool branch =
            item->tree_branch_state != CUI_TREE_BRANCH_AUTO ||
            (item->next_sibling && app->nodes[item->next_sibling].step_status > item->step_status);
        if (branch)
            *placement = fraction >= 2.f / 3.f   ? CUI_TREE_DROP_AFTER
                         : fraction >= 1.f / 3.f ? CUI_TREE_DROP_INTO
                                                 : CUI_TREE_DROP_BEFORE;
        else
            *placement = fraction >= .5f ? CUI_TREE_DROP_AFTER : CUI_TREE_DROP_BEFORE;
        return i;
    }
    return 0;
}

static void bridge_tree_transfer_begin(cui_bridge_app *app) {
    (void)cui_frame_events(app->ui, &app->tree_transfer_count);
    memset(app->tree_transfers, 0, app->tree_transfer_count * sizeof *app->tree_transfers);
    app->tree_transfer_motion = (bridge_tree_transfer_motion){0};
    uint64_t previous = app->last_core_frame == 1 ? UINT64_MAX : app->last_core_frame - 1;
    for (uint32_t slot = 1; slot <= app->max_nodes; ++slot) {
        if (!bridge_tree_transfer_enabled(app, slot))
            continue;
        const cui_bridge_node_record *node = &app->nodes[slot];
        const cui_tree_drop_state *drag = &node->tree_drag->state;
        float x, y;
        if (drag->dragging && drag->frame == previous &&
            cui_core_captured_pointer(app->ui, cui_tree_row_id(node->id, drag->source),
                                      &drag->press, &x, &y)) {
            app->tree_transfer_motion =
                (bridge_tree_transfer_motion){slot, drag->source, drag->press.type, x, y};
            return;
        }
    }
}

static cui_tree_drop_target bridge_tree_transfer_preview(cui_bridge_app *app, uint32_t slot,
                                                         cui_tree_options options) {
    bridge_tree_transfer_motion motion = app->tree_transfer_motion;
    if (!motion.tree || options.disabled ||
        !bridge_tree_transfer_pair(app, motion.tree, slot, motion.type))
        return (cui_tree_drop_target){0};
    cui_tree_drop_placement placement;
    cui_rect clip;
    uint32_t anchor = bridge_tree_transfer_anchor(app, slot, motion.x, motion.y, &placement, &clip);
    if (!anchor)
        return (cui_tree_drop_target){0};
    cui_bridge_node_record *tree = &app->nodes[slot];
    cui_tree_view view = cui_tree_viewport(tree->tree_model, tree->tree_state.scroll,
                                           options.height, options.row_height, options.overscan);
    float maximum = fmaxf(0, view.total - options.height);
    float offset =
        fminf(maximum, fmaxf(0, view.scroll + cui_tree_drop_scroll_delta(app->ui, clip, motion.y)));
    if (offset != view.scroll) {
        tree->tree_state.scroll = offset;
        cui_invalidate(app->ui);
        return (cui_tree_drop_target){0};
    }
    return (cui_tree_drop_target){motion.item, app->nodes[anchor].id, placement};
}

static void bridge_tree_stage_transfer(void *user, const cui_tree_drop_request *request) {
    bridge_tree_observations *observations = user;
    cui_bridge_app *app = observations->app;
    size_t index = request->event.event_index, source;
    if (!(request->event.flags & CUI_COMPONENT_EVENT_HAS_INDEX) ||
        request->event.frame_sequence != observations->frame || index >= app->tree_transfer_count ||
        index >= UINT16_MAX ||
        !cui_tree_node_index(observations->model, request->target.source, &source))
        return;
    bridge_tree_transfer *pending = &app->tree_transfers[index];
    uint32_t item = observations->slots[source];
    for (uint32_t slot = 1; slot <= app->max_nodes; ++slot) {
        if (!bridge_tree_transfer_pair(app, observations->source_tree, slot, request->release.type))
            continue;
        cui_tree_drop_placement placement;
        uint32_t anchor = bridge_tree_transfer_anchor(app, slot, request->release.x,
                                                      request->release.y, &placement, NULL);
        if (!anchor)
            continue;
        if (pending->item.slot) {
            /* Overlapping passive targets must never pick a destination by slot order. */
            *pending = (bridge_tree_transfer){0};
            return;
        }
        uint8_t move = CUI_BRIDGE_TREE_MOVE_BEFORE_V1;
        if (placement == CUI_TREE_DROP_AFTER)
            move = CUI_BRIDGE_TREE_MOVE_AFTER_V1;
        else if (placement == CUI_TREE_DROP_INTO)
            move = CUI_BRIDGE_TREE_MOVE_INTO_V1;
        *pending = (bridge_tree_transfer){
            .item = {item, app->nodes[item].generation},
            .notice = {.destination = {slot, app->nodes[slot].generation},
                       .anchor = {anchor, app->nodes[anchor].generation},
                       .event_index = (uint16_t)index,
                       .pointer_type = bridge_activation_pointer_type(request->release.type),
                       .placement = move}};
    }
}

static void bridge_tree_publish_transfers(cui_bridge_app *app) {
    for (size_t i = 0; i < app->tree_transfer_count; ++i) {
        const bridge_tree_transfer *pending = &app->tree_transfers[i];
        if (!pending->item.slot)
            continue;
        const cui_bridge_tree_transfer_notice_v1 *notice = &pending->notice;
        const cui_bridge_node_record *tree = bridge_node(app, notice->destination);
        const cui_bridge_node_record *anchor = bridge_node(app, notice->anchor);
        if (!tree || !anchor || !cui_core_completed_hit(app->ui, tree->id, CUI_ROLE_TREE) ||
            (anchor != tree &&
             !cui_core_completed_hit(app->ui, cui_tree_row_id(tree->id, anchor->id),
                                     CUI_ROLE_TREEITEM)))
            continue;
        if (!bridge_enqueue_event(
                app, pending->item.slot, app->last_core_frame, CUI_BRIDGE_EVENT_REQUEST,
                (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_TREE_TRANSFER,
                                           .notification.tree_transfer = *notice}))
            return;
    }
}

static void bridge_tree_observe_context(void *user, const cui_tree_context_request *request) {
    bridge_tree_observations *observations = user;
    size_t order = bridge_tree_observation_count(observations);
    if (order == observations->capacity)
        return;
    bool pointer = request->event.source == CUI_COMPONENT_EVENT_SOURCE_POINTER;
    cui_bridge_tree_context_notice_v1 notice = {.flags = (uint8_t)(request->modifiers & 15u)};
    if (pointer) {
        notice.flags |= CUI_BRIDGE_TREE_CONTEXT_POINTER_V1;
        notice.input.pointer_type = bridge_activation_pointer_type(request->pointer_type);
    } else {
        notice.input.key =
            request->key == CUI_KEY_CONTEXT_MENU ? CUI_BRIDGE_KEY_CONTEXT_MENU : CUI_BRIDGE_KEY_F10;
    }
    if (request->event.flags & CUI_COMPONENT_EVENT_HAS_INDEX &&
        request->event.frame_sequence == observations->frame &&
        request->event.event_index <= UINT16_MAX) {
        notice.flags |= CUI_BRIDGE_TREE_CONTEXT_HAS_INDEX_V1;
        notice.event_index = (uint16_t)request->event.event_index;
    }
    float anchor_y = request->anchor.y + request->anchor.h;
    if (request->has_anchor && isfinite(anchor_y)) {
        notice.flags |= CUI_BRIDGE_TREE_CONTEXT_HAS_ANCHOR_V1;
        notice.anchor_x = request->anchor.x;
        notice.anchor_y = anchor_y;
    }
    observations->requests[observations->request_count++] = (bridge_tree_context){
        .notice = notice, .slot = observations->slots[request->node_index], .order = order};
}
static void bridge_tree_observe_drop(void *user, const cui_tree_drop_request *request) {
    bridge_tree_observations *observations = user;
    size_t order = bridge_tree_observation_count(observations), source, anchor;
    if (order == observations->capacity ||
        !cui_tree_node_index(observations->model, request->target.source, &source) ||
        !cui_tree_node_index(observations->model, request->target.anchor, &anchor))
        return;
    uint8_t placement = CUI_BRIDGE_TREE_MOVE_BEFORE_V1;
    if (request->target.placement == CUI_TREE_DROP_INTO)
        placement = CUI_BRIDGE_TREE_MOVE_INTO_V1;
    else if (request->target.placement == CUI_TREE_DROP_AFTER)
        placement = CUI_BRIDGE_TREE_MOVE_AFTER_V1;
    uint16_t index = UINT16_MAX;
    if ((request->event.flags & CUI_COMPONENT_EVENT_HAS_INDEX) &&
        request->event.frame_sequence == observations->frame &&
        request->event.event_index < UINT16_MAX)
        index = (uint16_t)request->event.event_index;
    observations->drops[observations->drop_count++] = (bridge_tree_drop){
        .notice = {.pointer_type = bridge_activation_pointer_type(request->release.type),
                   .placement = placement,
                   .event_index = index},
        .slot = observations->slots[source],
        .anchor_slot = observations->slots[anchor],
        .order = order};
}

static void bridge_tree_publish_interactions(cui_bridge_app *app, cui_bridge_node tree,
                                             const bridge_tree_observations *observations,
                                             size_t activation_count, size_t request_count,
                                             size_t membership_count, size_t drop_count) {
    size_t invocation = 0, context = 0, membership = 0, drop = 0;
    size_t count = bridge_tree_observation_count(observations), order;
    for (order = 0; order < count && app->event_count < app->max_events; ++order) {
        if (membership < observations->membership_count &&
            observations->memberships[membership].order == order) {
            bridge_tree_membership changed = observations->memberships[membership++];
            changed.notice.item =
                (cui_bridge_node){changed.item_slot, app->nodes[changed.item_slot].generation};
            bridge_enqueue_event(
                app, tree.slot, observations->frame, CUI_BRIDGE_EVENT_CHANGE,
                (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP,
                                           .notification.tree_membership = changed.notice});
        } else if (context < observations->request_count &&
                   observations->requests[context].order == order) {
            bridge_tree_context request = observations->requests[context++];
            request.notice.tree = tree;
            bridge_enqueue_event(
                app, request.slot, observations->frame, CUI_BRIDGE_EVENT_REQUEST,
                (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_TREE_CONTEXT,
                                           .notification.tree_context = request.notice});
        } else if (drop < observations->drop_count && observations->drops[drop].order == order) {
            bridge_tree_drop request = observations->drops[drop++];
            request.notice.tree = tree;
            request.notice.anchor =
                (cui_bridge_node){request.anchor_slot, app->nodes[request.anchor_slot].generation};
            bridge_enqueue_event(
                app, request.slot, observations->frame, CUI_BRIDGE_EVENT_REQUEST,
                (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_TREE_DROP,
                                           .notification.tree_drop = request.notice});
        } else if (invocation < observations->invocation_count &&
                   observations->invocations[invocation].order == order) {
            bridge_tree_invocation invoked = observations->invocations[invocation++];
            cui_bridge_event_payload payload = {
                .payload_kind = CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION,
                .notification.tree_activation = {.tree = tree,
                                                 .source = invoked.source,
                                                 .flags = invoked.flags,
                                                 .event_index = invoked.event_index}};
            bridge_enqueue_click(app, invoked.slot, observations->frame, payload);
        }
    }
    if ((activation_count > invocation || request_count > context ||
         membership_count > membership || drop_count > drop) &&
        app->frame_error == CUI_BRIDGE_OK)
        app->frame_error = CUI_BRIDGE_CAPACITY;
}

static void bridge_tree_change(cui_bridge_app *app, uint32_t slot, uint64_t frame, uint32_t reason,
                               cui_bridge_node related, cui_bridge_tree_notice_v1 notice) {
    cui_bridge_event_payload *payload = bridge_change_at(app, slot, frame, 0, NULL);
    if (!payload)
        return;
    notice.reason = reason;
    notice.related = related;
    payload->payload_kind = CUI_BRIDGE_PAYLOAD_TREE;
    payload->notification.tree = notice;
}
typedef struct {
    cui_bridge_app *app;
    const uint32_t *slots;
} bridge_tree_presentation;

static bool bridge_tree_has_row_content(size_t index, void *user) {
    const bridge_tree_presentation *presentation = user;
    return presentation->app->nodes[presentation->slots[index]].item_content != 0;
}

static void bridge_tree_render_row_content(cui_context *ui, const cui_theme *theme,
                                           const cui_tree_row_info *row, void *user) {
    (void)ui;
    (void)theme;
    const bridge_tree_presentation *presentation = user;
    cui_bridge_node_record *nodes = presentation->app->nodes;
    uint32_t slot = nodes[presentation->slots[row->node_index]].item_content;
    bridge_render_passive_item_content(&nodes[slot], -1, row->text_color);
}

static void bridge_render_tree(cui_bridge_app *app, uint32_t slot, cui_bridge_node_record *node) {
    if (!node->tree_model) {
        cui_tree_model *model = cui_tree_create(BRIDGE_TREE_ITEM_LIMIT);
        cui_tree_node *nodes = calloc(BRIDGE_TREE_ITEM_LIMIT, sizeof *nodes);
        bool *expanded = calloc(BRIDGE_TREE_ITEM_LIMIT, sizeof *expanded);
        cui_tree_branch_state *branches = calloc(BRIDGE_TREE_ITEM_LIMIT, sizeof *branches);
        if (!model || !nodes || !expanded || !branches) {
            cui_tree_destroy(model);
            free(nodes);
            free(expanded);
            free(branches);
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return;
        }
        node->tree_model = model;
        node->tree_nodes = nodes;
        node->tree_expanded = expanded;
        node->tree_branches = branches;
    }
    uint32_t slots[BRIDGE_TREE_ITEM_LIMIT];
    size_t count = 0;
    bool has_row_content = false;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        cui_bridge_node_record *item = &app->nodes[child];
        slots[count] = child;
        has_row_content |= item->item_content != 0;
        node->tree_nodes[count] = (cui_tree_node){.key = item->id,
                                                  .label = cui_string(item->text),
                                                  .depth = item->step_status,
                                                  .disabled = item->disabled};
        node->tree_expanded[count] = item->checked;
        node->tree_branches[count] = item->tree_branch_state;
        if (item->tree_item_row_height && !node->tree_row_heights) {
            node->tree_row_heights = calloc(BRIDGE_TREE_ITEM_LIMIT, sizeof *node->tree_row_heights);
            if (!node->tree_row_heights) {
                app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
                return;
            }
        }
        if (node->tree_row_heights)
            node->tree_row_heights[count] = item->tree_item_row_height;
        count++;
    }
    cui_tree_error error =
        cui_tree_rebuild_rows(node->tree_model, node->tree_nodes, node->tree_expanded,
                              node->tree_branches, node->tree_row_heights, count);
    if (error != CUI_TREE_OK) {
        app->frame_error =
            error == CUI_TREE_OUT_OF_MEMORY ? CUI_BRIDGE_OUT_OF_MEMORY : CUI_BRIDGE_INVALID_STATE;
        return;
    }
    /* Rebuild before projecting a new query because Item labels can change between steps. */
    if (node->tree_filter &&
        cui_tree_set_filter(node->tree_model, cui_string(node->tree_filter)) != CUI_TREE_OK) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    cui_id selected = 0;
    cui_bridge_node previous = {0};
    uint32_t selected_slot = (uint32_t)node->value;
    if (selected_slot && selected_slot <= app->max_nodes && app->nodes[selected_slot].live &&
        app->nodes[selected_slot].parent == slot) {
        selected = app->nodes[selected_slot].id;
        previous = (cui_bridge_node){selected_slot, app->nodes[selected_slot].generation};
    }
    cui_tree_options options = {.width = node->visual_width > 0 ? node->visual_width : 240,
                                .height = node->visual_height > 0 ? node->visual_height : 200,
                                .row_height = 28,
                                .dt = .016f,
                                .disabled = node->disabled,
                                .scrollbar_style = node->scrollbar_style};
    if (node->tree_reveal_item.slot) {
        const cui_bridge_node_record *target = bridge_node(app, node->tree_reveal_item);
        node->tree_reveal_item = (cui_bridge_node){0};
        if (target && target->parent == slot &&
            cui_tree_reveal_item(node->tree_model, &node->tree_state, target->id, options,
                                 node->tree_reveal_alignment, node->tree_reveal_expand) &&
            node->tree_reveal_expand) {
            /* Use the programmatic expansion as the baseline for input notices. */
            for (size_t i = 0; i < count; ++i)
                app->nodes[slots[i]].checked = node->tree_expanded[i];
        }
    }
    bridge_tree_observations observations = {.frame = cui_frame_sequence(app->ui),
                                             .slots = slots,
                                             .invocations = app->tree_invocations,
                                             .requests = app->tree_contexts,
                                             .memberships = app->tree_memberships,
                                             .drops = app->tree_drops,
                                             .model = node->tree_model,
                                             .app = app,
                                             .source_tree = slot,
                                             .capacity = app->max_events - app->event_count};
    cui_tree_handler handler = {
        .on_selection_change = bridge_tree_observe_selection,
        .on_expansion_change = bridge_tree_observe_expansion,
        .on_activate = node->tree_row_activation ? bridge_tree_observe_activation : NULL,
        .user = &observations};
    bridge_tree_drag *drag = node->tree_drag;
    bool allow_drop = drag && drag->mode != CUI_BRIDGE_TREE_DROP_OFF_V1;
    cui_tree_drop_options drop = {.state = drag ? &drag->state : NULL,
                                  .touch =
                                      drag && drag->mode == CUI_BRIDGE_TREE_DROP_MOUSE_PEN_TOUCH_V1,
                                  .on_request = allow_drop ? bridge_tree_observe_drop : NULL,
                                  .user = &observations};
    cui_tree_transfer_release transfer =
        allow_drop && drag->group ? bridge_tree_stage_transfer : NULL;
    cui_tree_event_result events;
    size_t request_count = 0, membership_count = 0, drop_count = 0;
    if (node->tree_selection) {
        cui_tree_multi_drop_result result = cui_tree_reduce_multi_drop_internal(
            app->ui, node->id, node->tree_model, &node->tree_state, &node->tree_selection->set,
            options,
            (cui_tree_multi_handler){.on_membership_change = bridge_tree_observe_membership,
                                     .on_expansion_change = handler.on_expansion_change,
                                     .on_activate = handler.on_activate,
                                     .on_context_request = node->tree_context_requests
                                                               ? bridge_tree_observe_context
                                                               : NULL,
                                     .user = &observations,
                                     .skip_context_requests = !node->tree_context_requests},
            allow_drop, drop, transfer);
        events = result.multi.interactions.events;
        request_count = result.multi.interactions.context_count;
        membership_count = result.multi.membership_changes;
        drop_count = result.drop_count;
    } else if (node->tree_context_requests || drag) {
        cui_tree_drop_result result = cui_tree_reduce_drop_internal(
            app->ui, node->id, node->tree_model, &node->tree_state, &selected, options,
            (cui_tree_interaction_handler){.events = handler,
                                           .on_context_request = node->tree_context_requests
                                                                     ? bridge_tree_observe_context
                                                                     : NULL,
                                           .user = &observations},
            node->tree_context_requests, allow_drop, drop, transfer);
        events = result.interactions.events;
        request_count = result.interactions.context_count;
        drop_count = result.drop_count;
    } else {
        events = cui_tree_reduce_events(app->ui, node->id, node->tree_model, &node->tree_state,
                                        &selected, options, handler);
    }
    if (drag && !allow_drop && !drag->state.source) {
        free(drag);
        node->tree_drag = NULL;
    }
    cui_tree_result result = events.result;
    if (result.error != CUI_TREE_OK) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    cui_tree_drop_target incoming = bridge_tree_transfer_preview(app, slot, options);
    bridge_tree_presentation presentation = {app, slots};
    cui_tree_paint_internal(
        app->ui, node->id, &app->theme, node->tree_model, &node->tree_state, selected,
        node->tree_selection ? &node->tree_selection->set : NULL, options,
        (cui_tree_presentation){.content = has_row_content ? bridge_tree_render_row_content : NULL,
                                .user = &presentation},
        bridge_tree_has_row_content, allow_drop ? drop : (cui_tree_drop_options){0}, &incoming);
    if (result.selection_changed) {
        for (size_t i = 0; i < count; ++i)
            if (node->tree_nodes[i].key == selected)
                node->value = slots[i];
        cui_bridge_tree_notice_v1 evidence = observations.selected_key == selected
                                                 ? observations.selection
                                                 : (cui_bridge_tree_notice_v1){0};
        bridge_tree_change(app, slot, observations.frame, CUI_BRIDGE_TREE_SELECTION_V1, previous,
                           evidence);
    }
    if (result.expansion_changed) {
        for (size_t i = 0; i < count; ++i) {
            cui_bridge_node_record *item = &app->nodes[slots[i]];
            if (item->checked != node->tree_expanded[i]) {
                item->checked = node->tree_expanded[i];
                bridge_tree_change(app, slots[i], observations.frame, CUI_BRIDGE_TREE_EXPANSION_V1,
                                   (cui_bridge_node){slot, node->generation},
                                   observations.expansions[i]);
            }
        }
    }
    if (events.activation_count || request_count || membership_count || drop_count)
        bridge_tree_publish_interactions(app, (cui_bridge_node){slot, node->generation},
                                         &observations, events.activation_count, request_count,
                                         membership_count, drop_count);
}
static void bridge_render_message_slot(cui_context *ui, cui_id id, void *user,
                                       cui_message_style style) {
    (void)id;
    const cui_bridge_node_record *slot = user;
    (void)cui_set_text_defaults(ui, (cui_text_defaults){.font_size = style.font_size,
                                                        .color = style.color,
                                                        .custom_color = true});
    bridge_render_node(slot->owner, slot->own_slot);
}

static void bridge_render_message(cui_bridge_app *app, cui_bridge_node_record *node, float width) {
    const cui_bridge_message_style_v1 style =
        node->message_style ? *node->message_style : (cui_bridge_message_style_v1){0};
    cui_message_body body = {
        .slot = {.present = true, .text = cui_string(node->text)},
        .typed_bubble = style.body != CUI_BRIDGE_MESSAGE_PLAIN_V1,
        .bubble = style.body != CUI_BRIDGE_MESSAGE_PLAIN_V1 ? (cui_bubble_variant)style.body
                                                            : CUI_BUBBLE_FILLED,
    };
    cui_message_options options = cui_message_options_default();
    options.width = width;
    options.alignment = (cui_message_alignment)style.alignment;
    options.max_bubble_width = style.max_body_width;
    options.header = (cui_message_slot){.text = cui_string(node->detail),
                                        .inset = (cui_message_inset)style.header_inset};
    options.footer.inset = (cui_message_inset)style.footer_inset;
    options.body = &body;
    options.body_count = 1;
    if (style.flags & CUI_BRIDGE_MESSAGE_LIST_ITEM_V1) {
        options.role = CUI_ROLE_LISTITEM;
        options.name = cui_string(node->text[0] ? node->text : node->key);
    }
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        cui_bridge_node_record *slot = &app->nodes[child];
        if (!slot->first_child)
            continue;
        cui_message_slot content = {.render = bridge_render_message_slot, .user = slot};
        switch (slot->message_slot_role) {
        case CUI_BRIDGE_MESSAGE_AVATAR_V1:
            content.width = style.avatar_width > 0 ? style.avatar_width : 40;
            options.avatar = content;
            break;
        case CUI_BRIDGE_MESSAGE_HEADER_V1:
            content.inset = options.header.inset;
            options.header = content;
            break;
        case CUI_BRIDGE_MESSAGE_BODY_V1:
            body.slot = content;
            break;
        case CUI_BRIDGE_MESSAGE_FOOTER_V1:
            content.inset = options.footer.inset;
            options.footer = content;
            break;
        }
    }
    bool was_disabled = app->render_disabled;
    app->render_disabled |= node->disabled;
    if (!cui_message(app->ui, node->id, &app->theme, options))
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
    app->render_disabled = was_disabled;
}

typedef struct {
    cui_bridge_app *app;
    uint32_t slots[BRIDGE_MESSAGE_ROWS];
} bridge_message_binding;
static void bridge_message_row(cui_context *ui, cui_id row, size_t index, void *user, float width) {
    (void)row;
    bridge_message_binding *binding = user;
    cui_bridge_node_record *item = &binding->app->nodes[binding->slots[index]];
    if (item->kind == CUI_BRIDGE_MESSAGE) {
        bridge_render_message(binding->app, item, width);
        return;
    }
    cui_message_body body = {.slot = {.text = cui_string(item->text)},
                             .typed_bubble = true,
                             .bubble = CUI_BUBBLE_FILLED};
    cui_message_options options = cui_message_options_default();
    options.width = width;
    options.alignment = item->step_status ? CUI_MESSAGE_END : CUI_MESSAGE_START;
    options.header = (cui_message_slot){.text = cui_string(item->detail)};
    options.body = &body;
    options.body_count = 1;
    if (!cui_message(ui, item->id, &binding->app->theme, options))
        binding->app->frame_error = CUI_BRIDGE_CORE_ERROR;
}

_Static_assert(sizeof(cui_bridge_message_scroll_notice_v1) <= sizeof(union {
                   double scalar;
                   uint32_t words[5];
               }) &&
                   _Alignof(cui_bridge_message_scroll_notice_v1) <= _Alignof(double),
               "Message scroll must preserve the V1 payload union");

static void bridge_observe_message_scroll(cui_bridge_node_record *node,
                                          cui_message_scroller_view view) {
    cui_bridge_message_scroll_notice_v1 notice = {.previous_offset = node->value,
                                                  .offset = view.scroll,
                                                  .previous_following =
                                                      !node->message_reading_history,
                                                  .following = view.following_tail};
    const bool offset_changed = notice.previous_offset != notice.offset;
    if (offset_changed)
        notice.flags |= CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1;
    if (notice.previous_following != notice.following)
        notice.flags |= CUI_BRIDGE_MESSAGE_SCROLL_FOLLOWING_CHANGED_V1;
    node->value = view.scroll;
    node->message_reading_history = !view.following_tail;
    const uint64_t frame =
        node->message_capture_scroll && notice.flags ? cui_frame_sequence(node->owner->ui) : 0;
    if (frame) {
        bridge_enqueue_event(
            node->owner, node->own_slot, frame, CUI_BRIDGE_EVENT_CHANGE,
            (cui_bridge_event_payload){.value = view.scroll,
                                       .checked = node->checked,
                                       .payload_kind = CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL,
                                       .notification.message_scroll = notice});
    } else if (offset_changed) {
        bridge_change(node->owner, node->own_slot);
    }
}

static void bridge_schedule_presentation(cui_bridge_app *, double);
static void bridge_button_paint_layer(void *, const cui_button_style_info *,
                                      const cui_button_surface_paint *, cui_button_surface_patch *);
static cui_button_surface_styles bridge_button_styles(uint32_t, cui_button_surface_fn, void *);

static void bridge_render_message_scroller(cui_bridge_app *app, cui_bridge_node_record *node) {
    bridge_message_binding binding = {.app = app};
    uint32_t count = 0;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
        binding.slots[count++] = child;
    if (!node->message_scroller) {
        node->message_scroller = bridge_message_scroller_create(count);
        if (!node->message_scroller) {
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return;
        }
    }
    size_t previous_count = cui_message_scroller_count(node->message_scroller);
    if (count != previous_count) {
        bool updated =
            !node->message_anchor_edits &&
            (count > previous_count
                 ? cui_message_scroller_append(node->message_scroller, count - previous_count)
                 : cui_message_scroller_reset(node->message_scroller, count));
        if (!updated) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return;
        }
    }
    cui_message_scroller_options options = cui_message_scroller_options_default();
    options.scrollbar_style = node->scrollbar_style;
    options.width = node->visual_width > 0 ? node->visual_width : 320;
    options.height = node->visual_height > 0 ? node->visual_height : 200;
    options.now_seconds = app->now_seconds;
    options.reduced_motion = cui_reduced_motion(app->ui);
    cui_message_scroller_jump_style style = {0};
    const cui_bridge_message_jump_v1 *jump = node->message_jump;
    if (jump) {
        options.jump_button = !(jump->flags & CUI_BRIDGE_MESSAGE_JUMP_HIDDEN_V1);
        if (jump->width > 0)
            options.jump_width = jump->width;
        if (jump->height > 0)
            options.jump_height = jump->height;
        if (jump->label[0])
            options.jump_label = cui_string(jump->label);
        options.jump_content.text = cui_string(jump->text);
        style.icon = cui_string(jump->icon_key);
        style.font_size = jump->font_size;
        style.surface.focus_mode = (cui_button_focus_mode)jump->focus_mode;
    }
    if (node->button_paints)
        style.surface.styles = bridge_button_styles(node->button_paints->mask,
                                                    bridge_button_paint_layer, node->button_paints);
    style.surface.backgrounds = bridge_state_backgrounds(node->state_backgrounds, NULL);
    style.custom_cursor = node->control_cursor != 0;
    if (style.custom_cursor)
        style.cursor = (cui_cursor)(node->control_cursor - 1);
    bool styled = jump || node->button_paints || node->state_backgrounds || style.custom_cursor;
    cui_message_scroller_result result = cui_message_scroller_with_jump_style(
        app->ui, node->id, &app->theme, node->message_scroller, bridge_message_row, &binding,
        options, styled ? &style : NULL);
    if (!result.valid)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
    else {
        bridge_observe_message_scroll(node, result.view);
        bridge_schedule_presentation(app, result.next_wake_seconds);
    }
}
typedef struct {
    cui_bridge_app *app;
    uint32_t slot;
    uint32_t slots[64];
    cui_carousel_item items[64];
    float basis[64];
    cui_carousel_fit *fit[64];
} bridge_carousel_binding;
static void bridge_carousel_slide(cui_context *ui, const cui_theme *theme, size_t index,
                                  void *user) {
    (void)theme;
    bridge_carousel_binding *binding = user;
    cui_bridge_node_record *item = &binding->app->nodes[binding->slots[index]];
    cui_text(ui, cui_string(item->text), binding->app->theme.font_size, binding->app->theme.text);
    for (uint32_t child = item->first_child; child; child = binding->app->nodes[child].next_sibling)
        if (!binding->app->nodes[child].carousel_slot_role)
            bridge_render_node(binding->app, child);
}
static void bridge_carousel_change(size_t index, void *user) {
    bridge_carousel_binding *binding = user;
    if (index >= 64)
        return;
    binding->app->nodes[binding->slot].value = binding->slots[index];
    bridge_change(binding->app, binding->slot);
}
/* Bridge node IDs are monotonic. Each control occupies its own tag and
 * page markers use the slide identity, even when their visual row changes. */
enum {
    BRIDGE_CAROUSEL_PREVIOUS,
    BRIDGE_CAROUSEL_NEXT,
    BRIDGE_CAROUSEL_MARKER,
    BRIDGE_CAROUSEL_PAGE_GROUP
};
static cui_id bridge_carousel_part_id(cui_id id, unsigned part) {
    return id | (UINT64_C(1) << (59u - part));
}
static void bridge_carousel_slot_content(cui_context *ui, const cui_theme *theme, size_t index,
                                         void *user) {
    (void)index;
    const cui_bridge_node_record *slot = user;
    cui_bridge_app *app = slot->owner;
    cui_color previous_text = app->theme.text;
    app->theme.text = theme->text;
    cui_begin_box(ui, slot->id,
                  (cui_box){.width = -1,
                            .height = -1,
                            .row = true,
                            .clip = true,
                            .inert = true,
                            .gap = slot->gap,
                            .align_x = CUI_ALIGN_CENTER,
                            .align_y = CUI_ALIGN_CENTER});
    for (uint32_t child = slot->first_child; child; child = app->nodes[child].next_sibling)
        bridge_render_node(app, child);
    cui_end_box(ui);
    app->theme.text = previous_text;
}
static cui_carousel_control_options
bridge_carousel_control_options(cui_bridge_app *app, const cui_bridge_node_record *owner,
                                uint32_t role, float size, cui_str default_label) {
    cui_bridge_node_record *slot = bridge_carousel_slot(app, owner, role);
    return (cui_carousel_control_options){
        .size = CUI_CAROUSEL_CONTROL_CUSTOM,
        .custom_size = size,
        .label = slot && slot->text[0] ? cui_string(slot->text) : default_label,
        .content = slot && slot->first_child ? bridge_carousel_slot_content : NULL,
        .user = slot};
}
static float bridge_carousel_control_size(uint32_t size, float fallback, float width) {
    cui_design_metrics metrics;
    if (cui_design_measure((cui_design_size)size, 1, &metrics))
        fallback = metrics.control_height;
    return fminf(fallback, width);
}
static void bridge_carousel_arrows(cui_context *ui, const cui_theme *theme,
                                   cui_carousel_state *state, cui_id root, void *user) {
    bridge_carousel_binding *binding = user;
    const cui_bridge_node_record *owner = &binding->app->nodes[binding->slot];
    float size = bridge_carousel_control_size(owner->carousel_arrow_size, 32, state->frame_width);
    cui_begin_box(ui, 0,
                  (cui_box){.width = -1,
                            .row = state->frame_width >= 2 * size + 8,
                            .gap = 8,
                            .align_x = CUI_ALIGN_CENTER});
    cui_carousel_control_inline(
        ui, bridge_carousel_part_id(root, BRIDGE_CAROUSEL_PREVIOUS), theme, state, root, false,
        bridge_carousel_control_options(binding->app, owner, CUI_BRIDGE_CAROUSEL_SLOT_PREVIOUS_V1,
                                        size, (cui_str){0}));
    cui_carousel_control_inline(
        ui, bridge_carousel_part_id(root, BRIDGE_CAROUSEL_NEXT), theme, state, root, true,
        bridge_carousel_control_options(binding->app, owner, CUI_BRIDGE_CAROUSEL_SLOT_NEXT_V1, size,
                                        (cui_str){0}));
    cui_end_box(ui);
}
static void bridge_carousel_pagination(cui_context *ui, const cui_theme *theme,
                                       cui_carousel_state *state, cui_id root, void *user) {
    bridge_carousel_binding *binding = user;
    if (!state->count)
        return;
    const cui_bridge_node_record *owner = &binding->app->nodes[binding->slot];
    float size = bridge_carousel_control_size(owner->carousel_marker_size, 24, state->frame_width);
    size_t columns = (size_t)fmaxf(1, floorf((state->frame_width + 4) / (size + 4)));
    cui_box layout = {.width = -1, .gap = 4, .align_x = CUI_ALIGN_CENTER};
    if (!cui_carousel_pagination_begin(
            ui, bridge_carousel_part_id(root, BRIDGE_CAROUSEL_PAGE_GROUP), (cui_str){0}, &layout))
        return;
    for (size_t first = 0; first < state->count; first += columns) {
        size_t end = first + columns < state->count ? first + columns : state->count;
        cui_begin_box(ui, 0,
                      (cui_box){.width = -1, .row = true, .gap = 4, .align_x = CUI_ALIGN_CENTER});
        for (size_t i = first; i < end; ++i) {
            char label[40];
            snprintf(label, sizeof label, "Go to slide %zu", i + 1);
            cui_carousel_pagination_item(
                ui, bridge_carousel_part_id(state->items[i].id, BRIDGE_CAROUSEL_MARKER), theme,
                state, root, i,
                bridge_carousel_control_options(
                    binding->app, &binding->app->nodes[binding->slots[i]],
                    CUI_BRIDGE_CAROUSEL_SLOT_MARKER_V1, size, cui_string(label)));
        }
        cui_end_box(ui);
    }
    cui_carousel_pagination_end(ui);
}
static void bridge_render_carousel(cui_bridge_app *app, uint32_t slot,
                                   cui_bridge_node_record *node) {
    if (!node->carousel_state) {
        cui_carousel_state *state = calloc(1, sizeof *state);
        cui_carousel_geometry *geometry = calloc(64, sizeof *geometry);
        if (!state || !geometry || !cui_carousel_state_init(state, geometry, 64, 0)) {
            free(state);
            free(geometry);
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return;
        }
        node->carousel_state = state;
        node->carousel_geometry = geometry;
    }
    cui_orientation axis = node->carousel_axis == CUI_BRIDGE_CAROUSEL_VERTICAL
                               ? CUI_ORIENTATION_VERTICAL
                               : CUI_ORIENTATION_HORIZONTAL;
    cui_carousel_set_axis(node->carousel_state, axis);
    if (node->carousel_state->looping != node->carousel_looping) {
        cui_carousel_cancel(node->carousel_state);
        cui_carousel_set_looping(node->carousel_state, node->carousel_looping);
    }
    bridge_carousel_binding *binding = calloc(1, sizeof *binding);
    if (!binding) {
        app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
        return;
    }
    binding->app = app;
    binding->slot = slot;
    size_t count = 0, selected = SIZE_MAX;
    bool has_basis = false, has_fit = false;
    for (uint32_t child = bridge_carousel_slide_at_or_after(app, node->first_child); child;
         child = bridge_carousel_slide_at_or_after(app, app->nodes[child].next_sibling)) {
        cui_bridge_node_record *slide = &app->nodes[child];
        binding->slots[count] = child;
        binding->items[count] = (cui_carousel_item){.id = slide->id,
                                                    .label = cui_string(slide->text),
                                                    .render = bridge_carousel_slide,
                                                    .user = binding};
        binding->basis[count] = slide->carousel_basis;
        has_basis |= slide->carousel_basis > 0;
        binding->fit[count] = slide->carousel_fit;
        has_fit |= slide->carousel_fit != NULL;
        if ((uint32_t)node->value == child)
            selected = count;
        count++;
    }
    if (selected != SIZE_MAX && selected != node->carousel_state->selected)
        cui_carousel_set_selected(node->carousel_state, selected);
    node->carousel_state->on_change = bridge_carousel_change;
    node->carousel_state->change_user = binding;
    cui_carousel_options options = cui_carousel_default();
    options.scrollbar_style = node->scrollbar_style;
    if (node->visual_width > 0)
        options.width = node->visual_width;
    else if (!has_basis && !has_fit)
        options.width = 300;
    options.height = node->visual_height > 0 ? node->visual_height : 200;
    options.now_seconds = app->now_seconds;
    options.disabled = node->disabled;
    options.label = cui_string(node->text);
    if (node->carousel_controls & CUI_BRIDGE_CAROUSEL_ARROWS_V1) {
        options.controls = bridge_carousel_arrows;
        options.controls_user = binding;
    }
    if (node->carousel_controls & CUI_BRIDGE_CAROUSEL_PAGINATION_V1) {
        options.pagination = bridge_carousel_pagination;
        options.pagination_user = binding;
    }
    cui_carousel_layout layout = {.basis = has_basis ? binding->basis : NULL,
                                  .fit = has_fit ? binding->fit : NULL};
    if (cui_carousel_with_layout(app->ui, node->id, &app->theme, node->carousel_state,
                                 binding->items, count, options, layout))
        node->carousel_layout_frame = app->last_core_frame;
    else
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
    if (node->carousel_state->selected < count)
        node->value = binding->slots[node->carousel_state->selected];
    else
        node->value = 0;
    node->carousel_state->on_change = NULL;
    node->carousel_state->change_user = NULL;
    free(binding);
}
static bool bridge_carousel_layout_available(cui_bridge_app *app,
                                             const cui_bridge_node_record *node) {
    const cui_carousel_state *state = node->carousel_state;
    if (!state || !state->geometry_ready || node->disabled ||
        node->carousel_layout_frame != app->last_core_frame || cui_last_error(app->ui) != CUI_OK ||
        state->looping != node->carousel_looping ||
        (state->axis == CUI_ORIENTATION_VERTICAL) !=
            (node->carousel_axis == CUI_BRIDGE_CAROUSEL_VERTICAL))
        return false;
    size_t count = 0;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == node->id)
            return !semantics[i].disabled;
    return false;
}
static cui_bridge_status bridge_carousel_navigate(cui_bridge_app *app, cui_bridge_node carousel,
                                                  uint32_t next, cui_bridge_node *out_item,
                                                  bool commit) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, carousel, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_item || next > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (node->kind != CUI_BRIDGE_CAROUSEL)
        return CUI_BRIDGE_INVALID_STATE;
    if (!bridge_carousel_layout_available(app, node)) {
        *out_item = (cui_bridge_node){0};
        return CUI_BRIDGE_OK;
    }
    cui_carousel_state view = *node->carousel_state;
    view.selected = CUI_CAROUSEL_NO_SELECTION;
    uint32_t slots[64];
    size_t count = 0;
    for (uint32_t child = bridge_carousel_slide_at_or_after(app, node->first_child); child;
         child = bridge_carousel_slide_at_or_after(app, app->nodes[child].next_sibling)) {
        if (count >= view.count || view.items[count].id != app->nodes[child].id) {
            *out_item = (cui_bridge_node){0};
            return CUI_BRIDGE_OK;
        }
        if (child == (uint32_t)node->value)
            view.selected = count;
        slots[count++] = child;
    }
    size_t destination =
        count == view.count ? cui_carousel_navigation(&view, next != 0) : CUI_CAROUSEL_NO_SELECTION;
    if (destination == CUI_CAROUSEL_NO_SELECTION) {
        *out_item = (cui_bridge_node){0};
        return CUI_BRIDGE_OK;
    }
    uint32_t slot = slots[destination];
    if (commit) {
        if (app->event_count == app->max_events)
            return CUI_BRIDGE_CAPACITY;
        cui_carousel_state *state = node->carousel_state;
        if (state->selected != view.selected)
            cui_carousel_set_selected(state, view.selected);
        cui_carousel_select(state, destination);
        node->value = slot;
        bridge_change_at(app, carousel.slot, node->carousel_layout_frame, 0, NULL);
        cui_invalidate(app->ui);
    }
    *out_item = (cui_bridge_node){slot, app->nodes[slot].generation};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_carousel_adjacent_v1(cui_bridge_app *app, cui_bridge_node carousel,
                                                  uint32_t next, cui_bridge_node *out_item) {
    return bridge_carousel_navigate(app, carousel, next, out_item, false);
}
cui_bridge_status cui_bridge_carousel_step_v1(cui_bridge_app *app, cui_bridge_node carousel,
                                              uint32_t next, cui_bridge_node *out_item) {
    return bridge_carousel_navigate(app, carousel, next, out_item, true);
}
static void bridge_resizable_panel_content(cui_context *ui, void *user) {
    bridge_panel_binding *binding = user;
    cui_bridge_node_record *item = &binding->app->nodes[binding->slot];
    cui_text(ui, cui_string(item->text), binding->app->theme.font_size, binding->app->theme.text);
    for (uint32_t child = item->first_child; child; child = binding->app->nodes[child].next_sibling)
        bridge_render_node(binding->app, child);
}
typedef struct {
    cui_resizable_panel panels[64];
    bridge_panel_binding bindings[64];
    uint32_t slots[64];
    double previous[64];
} bridge_resizable_scratch;
static void bridge_render_resizable(cui_bridge_app *app, cui_bridge_node_record *node) {
    if (!node->resizable_state) {
        cui_resizable_state *state = calloc(1, sizeof *state);
        cui_resizable_slot *slots = calloc(64, sizeof *slots);
        if (!state || !slots || !cui_resizable_state_init(state, slots, 64)) {
            free(state);
            free(slots);
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return;
        }
        node->resizable_state = state;
        node->resizable_slots = slots;
    }
    bridge_resizable_scratch *scratch = calloc(1, sizeof *scratch);
    if (!scratch) {
        app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
        return;
    }
    size_t count = 0;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        cui_bridge_node_record *item = &app->nodes[child];
        scratch->bindings[count] = (bridge_panel_binding){app, child};
        scratch->slots[count] = child;
        scratch->previous[count] = item->value;
        scratch->panels[count] = cui_resizable_panel_default(item->id);
        scratch->panels[count].accessibility_label = cui_string(item->text);
        scratch->panels[count].has_initial_size = item->value >= 100;
        scratch->panels[count].initial_size = (float)item->value;
        scratch->panels[count].content = bridge_resizable_panel_content;
        scratch->panels[count].content_user = &scratch->bindings[count];
        count++;
    }
    cui_resizable_options options = cui_resizable_options_default();
    options.axis = CUI_RESIZABLE_HORIZONTAL;
    options.extent = node->visual_width > 0 ? node->visual_width : 420;
    options.cross_size = node->visual_height > 0 ? node->visual_height : 160;
    options.disabled = node->disabled;
    options.now_seconds = app->now_seconds;
    cui_resizable_error result = cui_resizable(
        app->ui, node->id, &app->theme, node->resizable_state, scratch->panels, count, options);
    if (result != CUI_RESIZABLE_OK && result != CUI_RESIZABLE_INFEASIBLE)
        app->frame_error =
            result == CUI_RESIZABLE_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_CORE_ERROR;
    else
        for (size_t i = 0; i < count; i++) {
            cui_bridge_node_record *item = &app->nodes[scratch->slots[i]];
            double size = node->resizable_state->slots[i].size;
            item->value = size;
            if (scratch->previous[i] > 0 && scratch->previous[i] != size)
                bridge_change(app, scratch->slots[i]);
        }
    free(scratch);
}
_Static_assert(sizeof(cui_bridge_chart_activation_notice_v1) <=
                       sizeof(cui_bridge_message_scroll_notice_v1) &&
                   _Alignof(cui_bridge_chart_activation_notice_v1) <=
                       _Alignof(cui_bridge_message_scroll_notice_v1),
               "Chart activation preserves the V1 payload union");

static bool bridge_chart_enqueue(cui_bridge_app *app, const cui_bridge_node_record *node,
                                 const cui_activation_snapshot *input, cui_str text,
                                 cui_bridge_chart_activation_notice_v1 notice) {
    if (app->event_count == app->max_events) {
        app->frame_error = CUI_BRIDGE_CAPACITY;
        return false;
    }
    char *label = malloc(text.length + 1);
    if (!label) {
        app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
        return false;
    }
    memcpy(label, text.data, text.length + 1);
    notice.event_index = (uint32_t)input->event_index;
    notice.chart_kind = (uint8_t)node->chart->kind;
    notice.flags = CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 | CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    bridge_enqueue_click(
        app, node->own_slot, input->frame_sequence,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_CHART_ACTIVATION,
                                   .notification.chart_activation = notice,
                                   .text = label,
                                   .text_length = (uint32_t)text.length});
    return true;
}

static double bridge_chart_navigation_value(const bridge_chart_owned *chart, uint32_t index) {
    if (chart->kind == CUI_CHART_SANKEY)
        return chart->sankey_throughput ? chart->sankey_throughput[index] : 0;
    if (chart->kind == CUI_CHART_CANDLESTICK)
        return chart->data[index].close;
    return chart->data[index].value;
}

static bool bridge_datum_navigation_key(cui_context *ui, cui_id id, uint32_t count,
                                        uint32_t *position, const cui_event *event, size_t index) {
    if (!count || event->type != CUI_EVENT_KEY_DOWN || event->modifiers || event->ime_composing ||
        event->prefer_character_input || cui_event_target(ui, index) != id)
        return false;
    uint32_t next = *position;
    switch (event->key) {
    case CUI_KEY_LEFT:
    case CUI_KEY_UP:
        if (next > 0)
            next--;
        break;
    case CUI_KEY_RIGHT:
    case CUI_KEY_DOWN:
        if (next + 1 < count)
            next++;
        break;
    case CUI_KEY_HOME:
        next = 0;
        break;
    case CUI_KEY_END:
        next = count - 1;
        break;
    default:
        return false;
    }
    if (!cui_consume_event(ui, index))
        return false;
    *position = next;
    return true;
}

static uint8_t bridge_datum_activation_source(cui_context *ui, cui_id id, const cui_event *event,
                                              size_t index, bool pointer, bool navigation,
                                              cui_activation_snapshot *input) {
    const bool release = pointer && event->type == CUI_EVENT_POINTER_UP;
    const bool accessible = navigation && event->type == CUI_EVENT_ACCESSIBILITY_ACTION &&
                            event->accessibility_action == CUI_ACCESSIBILITY_ACTIVATE;
    const bool key = navigation && !event->modifiers && !event->repeat && !event->ime_composing &&
                     !event->prefer_character_input &&
                     ((event->type == CUI_EVENT_KEY_DOWN && event->key == CUI_KEY_ENTER) ||
                      (event->type == CUI_EVENT_KEY_UP && event->key == CUI_KEY_SPACE));
    if ((!release && !accessible && !key) || !cui_event_activation_snapshot(ui, index, input) ||
        input->target != id)
        return CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1;
    if (release)
        return input->has_press && input->has_release &&
                       input->release.button == CUI_POINTER_PRIMARY
                   ? CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1
                   : CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1;
    return key ? CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1
               : CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1;
}

static void bridge_chart_capture(cui_bridge_app *app, const cui_bridge_node_record *node,
                                 cui_chart_options painted, bool pointer, bool navigation) {
    bridge_chart_owned *chart = node->chart;
    cui_rect bounds = chart->state.bounds;
    pointer = pointer && chart->activation_frame &&
              chart->activation_frame == app->last_paint_frame && bounds.w > 0 && bounds.h > 0;
    navigation = navigation && chart->navigation_frame &&
                 chart->navigation_frame == app->last_paint_frame &&
                 cui_core_previous_pointer_region(app->ui, node->id);
    if (!pointer && !navigation)
        return;
    painted.width = chart->activation_width;
    painted.height = chart->activation_height;
    painted.logical_width = bounds.w;
    painted.logical_height = bounds.h;
    painted.sankey_margins = chart->activation_margins;
    size_t count;
    const cui_event *events = cui_frame_events(app->ui, &count);
    bool queue_ready = true;
    for (size_t i = 0; i < count; i++) {
        if (cui_event_consumed(app->ui, i))
            continue;
        const cui_event *event = &events[i];
        if (navigation && bridge_datum_navigation_key(app->ui, node->id, chart->count,
                                                      &chart->navigation_index, event, i))
            continue;
        if (!queue_ready || (uint32_t)i != i)
            continue;
        cui_activation_snapshot input;
        uint8_t source = bridge_datum_activation_source(app->ui, node->id, event, i, pointer,
                                                        navigation, &input);
        if (!source)
            continue;
        cui_bridge_chart_activation_notice_v1 notice = {.source = source};
        cui_str label;
        if (source == CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1) {
            cui_chart_hit hit = cui_chart_hit_test(&painted, input.release.x - bounds.x,
                                                   input.release.y - bounds.y);
            if (!hit.valid)
                continue;
            cui_chart_hit press =
                cui_chart_hit_test(&painted, input.press.x - bounds.x, input.press.y - bounds.y);
            if (!press.valid || press.hovered != hit.hovered)
                continue;
            notice.value = hit.value;
            notice.datum_index = (uint32_t)hit.hovered;
            notice.pointer_type = bridge_activation_pointer_type(input.release.type);
            label = hit.label;
        } else {
            notice.datum_index = chart->navigation_index;
            notice.value = bridge_chart_navigation_value(chart, notice.datum_index);
            label = chart->data[notice.datum_index].label;
        }
        queue_ready = bridge_chart_enqueue(app, node, &input, label, notice);
    }
}

static void bridge_chart_describe_navigation(cui_bridge_app *app,
                                             const cui_bridge_node_record *node) {
    bridge_chart_owned *chart = node->chart;
    uint32_t index = chart->navigation_index;
    snprintf(chart->focus_text, sizeof chart->focus_text, "%u/%u  %s: %.9g", (unsigned)(index + 1),
             (unsigned)chart->count, chart->labels[index],
             bridge_chart_navigation_value(chart, index));
    chart->focus_readout = (cui_chart_focus_readout){.text = cui_string(chart->focus_text),
                                                     .visible = cui_focused(app->ui) == node->id,
                                                     .outline = app->theme.focus};
    cui_set_semantic_details(app->ui, node->id,
                             (cui_semantic_details){.description = chart->focus_readout.text,
                                                    .focusable = true,
                                                    .no_pointer_focus = true,
                                                    .pointer_activatable = true});
}

static bool bridge_build_chart_tooltip(const cui_chart_tooltip_info *info,
                                       cui_chart_tooltip_builder *builder, void *user) {
    cui_bridge_node_record *node = user;
    const bridge_chart_tooltip_owned *tooltip = node->chart_tooltip;
    node->owner->building_chart_tooltip = true;
    bool built = tooltip->build(info, builder, tooltip->user);
    node->owner->building_chart_tooltip = false;
    return built;
}

static void bridge_render_chart(cui_bridge_app *app, cui_bridge_node_record *node) {
    if (!node->chart || !node->chart->count) {
        cui_text(app->ui, cui_string("No data"), app->theme.font_size, app->theme.muted);
        return;
    }
    bridge_chart_owned *chart = node->chart;
    unsigned width = node->visual_width > 0 ? (unsigned)node->visual_width : 320;
    unsigned height = node->visual_height > 0 ? (unsigned)node->visual_height : 200;
    if (!width || !height || width > 512 || height > 512) {
        app->frame_error = CUI_BRIDGE_INVALID_ARGUMENT;
        return;
    }
    if (!chart->state.pixels || chart->width != width || chart->height != height) {
        unsigned char *pixels = calloc((size_t)width * height * 4, 1);
        if (!pixels) {
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return;
        }
        free(chart->state.pixels);
        chart->state.pixels = pixels;
        chart->state.byte_capacity = (size_t)width * height * 4;
        chart->width = width;
        chart->height = height;
        chart->state.revision++;
    }
    cui_chart_options options = {.kind = chart->kind,
                                 .data = chart->data,
                                 .count = chart->count,
                                 .extra_series = chart->series ? chart->series->views : NULL,
                                 .extra_series_count = chart->series_count,
                                 .links = chart->links,
                                 .link_count = chart->link_count,
                                 .series = {chart->primary_color},
                                 .width = width,
                                 .height = height,
                                 .disable_appear = true,
                                 .reduced_motion = true,
                                 .noninteractive = node->disabled,
                                 .data_revision = chart->model_v1 ? 1 : 0,
                                 .sankey_show_labels = chart->kind == CUI_CHART_SANKEY,
                                 .interaction_mode = chart->model_v1
                                                         ? CUI_PLOT_INTERACTION_CURRENT_FRAME
                                                         : CUI_PLOT_INTERACTION_AUTO};
    options = cui_chart_theme(options, &app->theme);
    cui_str name = cui_string(chart->primary_name[0] ? chart->primary_name : node->key);
    bool interactive = chart->model_v1 && !node->disabled && cui_frame_paint_enabled(app->ui);
    const bridge_chart_tooltip_owned *tooltip = interactive ? node->chart_tooltip : NULL;
    if (tooltip) {
        if (tooltip->build) {
            options.tooltip_build = bridge_build_chart_tooltip;
            options.tooltip_build_user = node;
        }
        if (tooltip->has_style)
            options.tooltip_style = &tooltip->style;
    }
    bool capture = interactive && node->chart_capture_activation;
    bool navigation = interactive && node->chart_datum_navigation;
    if (capture && chart->kind == CUI_CHART_SANKEY) {
        if (cui_chart_measure_sankey_margins(app->ui, &options, &options.sankey_margins) !=
            CUI_PLOT_OK) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return;
        }
        options.custom_sankey_margins = true;
    }
    if (!cui_chart_with_focus_internal(app->ui, node->id, &chart->state, &options, name,
                                       navigation ? &chart->focus_readout : NULL,
                                       tooltip ? &app->chart_tooltip_paint_failed : NULL)) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    if (capture || navigation)
        bridge_chart_capture(app, node, options, capture, navigation);
    if (navigation) {
        bridge_chart_describe_navigation(app, node);
        chart->navigation_frame = app->last_core_frame;
    }
    if (capture) {
        chart->activation_frame = app->last_core_frame;
        chart->activation_width = width;
        chart->activation_height = height;
        chart->activation_margins = options.sankey_margins;
    }
}
_Static_assert(sizeof(cui_bridge_table_row_style_v1) == 24 &&
                   offsetof(cui_bridge_table_row_style_v1, alternate_rgba) == 20,
               "Table row style V1 ABI");
_Static_assert(sizeof(cui_bridge_table_column_style_v1) == 16 &&
                   offsetof(cui_bridge_table_column_style_v1, cell_align) == 12,
               "Table column style V1 ABI");
_Static_assert(sizeof(cui_bridge_table_cell_style_v1) == 76 &&
                   offsetof(cui_bridge_table_cell_style_v1, background_rgba) == 64,
               "Table cell style V1 ABI");
_Static_assert(
    (int)CUI_BRIDGE_TABLE_CELL_STYLE_PADDING_V1 == (int)CUI_TABLE_CELL_STYLE_PADDING_V1 &&
        (int)CUI_BRIDGE_TABLE_CELL_STYLE_BACKGROUND_V1 == (int)CUI_TABLE_CELL_STYLE_BACKGROUND_V1 &&
        (int)CUI_BRIDGE_TABLE_CELL_STYLE_BORDER_V1 == (int)CUI_TABLE_CELL_STYLE_BORDER_V1 &&
        (int)CUI_BRIDGE_TABLE_CELL_STYLE_CORNERS_V1 == (int)CUI_TABLE_CELL_STYLE_CORNERS_V1,
    "Table cell style fields");
_Static_assert((int)CUI_BRIDGE_TABLE_ALIGN_LEFT_V1 == (int)CUI_TABLE_ALIGN_LEFT &&
                   (int)CUI_BRIDGE_TABLE_ALIGN_CENTER_V1 == (int)CUI_TABLE_ALIGN_CENTER &&
                   (int)CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1 == (int)CUI_TABLE_ALIGN_RIGHT,
               "Table column alignment");

struct bridge_table_columns {
    uint32_t count, policy;
    cui_bridge_table_column_style_v1 styles[];
};

static cui_bridge_status bridge_static_table(cui_bridge_app *app, cui_bridge_node handle,
                                             cui_bridge_node_record **out) {
    cui_bridge_status status = bridge_valid_node(app, handle, out);
    if (status != CUI_BRIDGE_OK)
        return status;
    return (*out)->kind == CUI_BRIDGE_TABLE ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}

static cui_bridge_status bridge_table_part_create(cui_bridge_app *app, cui_bridge_node handle,
                                                  uint32_t role, const char *key_utf8,
                                                  cui_bridge_node *out_part) {
    cui_bridge_node_record *table;
    cui_bridge_status status = bridge_static_table(app, handle, &table);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_part)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    for (uint32_t index = table->first_child; index; index = app->nodes[index].next_sibling) {
        const cui_bridge_node_record *child = &app->nodes[index];
        if ((!child->table_part && role != BRIDGE_TABLE_CAPTION) ||
            (child->table_part == role && role != CUI_BRIDGE_TABLE_SECTION_BODY_V1))
            return CUI_BRIDGE_INVALID_STATE;
    }
    return bridge_node_create(app, handle, CUI_BRIDGE_ITEM, key_utf8, BRIDGE_TABLE_PART_BASE + role,
                              out_part);
}

cui_bridge_status cui_bridge_table_section_create_v1(cui_bridge_app *app, cui_bridge_node table,
                                                     uint32_t role, const char *key_utf8,
                                                     cui_bridge_node *out_section) {
    if (role < CUI_BRIDGE_TABLE_SECTION_HEADER_V1 || role > CUI_BRIDGE_TABLE_SECTION_FOOTER_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return bridge_table_part_create(app, table, role, key_utf8, out_section);
}

cui_bridge_status cui_bridge_table_caption_create_v1(cui_bridge_app *app, cui_bridge_node table,
                                                     const char *key_utf8,
                                                     cui_bridge_node *out_caption) {
    return bridge_table_part_create(app, table, BRIDGE_TABLE_CAPTION, key_utf8, out_caption);
}

cui_bridge_status cui_bridge_table_set_row_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    const cui_bridge_table_row_style_v1 *style) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_static_table(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    const uint32_t header = CUI_BRIDGE_TABLE_HEADER_BACKGROUND_V1;
    const uint32_t body = CUI_BRIDGE_TABLE_BODY_BACKGROUND_V1;
    const uint32_t alternate = CUI_BRIDGE_TABLE_ALTERNATE_BACKGROUND_V1;
    if (style && (style->struct_size != sizeof *style || style->schema_version != 1 ||
                  (style->fields & ~(header | body | alternate)) ||
                  (!(style->fields & header) && style->header_rgba) ||
                  (!(style->fields & body) && style->body_rgba) ||
                  (!(style->fields & alternate) && style->alternate_rgba)))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!style || !style->fields) {
        if (node->table_row_style) {
            free(node->table_row_style);
            node->table_row_style = NULL;
            cui_invalidate(app->ui);
        }
        return CUI_BRIDGE_OK;
    }
    if (!node->table_row_style) {
        node->table_row_style = malloc(sizeof *style);
        if (!node->table_row_style)
            return CUI_BRIDGE_OUT_OF_MEMORY;
    }
    *node->table_row_style = *style;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_table_get_row_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    cui_bridge_table_row_style_v1 *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_static_table(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out || out->struct_size != sizeof *out || out->schema_version != 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!node->table_row_style)
        return CUI_BRIDGE_EMPTY;
    *out = *node->table_row_style;
    return CUI_BRIDGE_OK;
}

cui_bridge_status
cui_bridge_table_configure_columns_v1(cui_bridge_app *app, cui_bridge_node handle,
                                      const cui_bridge_table_column_style_v1 *styles,
                                      uint32_t count, uint32_t element_size) {
    return cui_bridge_table_configure_grid_v1(app, handle, styles, count, element_size,
                                              CUI_BRIDGE_TABLE_GRID_MINIMUM_PLUS_EXTRA_V1);
}

cui_bridge_status cui_bridge_table_configure_grid_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                     const cui_bridge_table_column_style_v1 *styles,
                                                     uint32_t count, uint32_t element_size,
                                                     uint32_t policy) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_static_table(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (element_size != sizeof *styles || (styles == NULL) != (count == 0) ||
        policy > CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_OVERFLOW_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (count > CUI_BRIDGE_TABLE_MAX_COLUMNS_V1)
        return CUI_BRIDGE_CAPACITY;
    double widest_minimum = CUI_BRIDGE_TABLE_MAX_COLUMNS_V1 - count;
    for (uint32_t i = 0; i < count; ++i) {
        const cui_bridge_table_column_style_v1 style = styles[i];
        if (!(style.minimum >= 1 && style.minimum <= 4096 && style.grow >= 0 &&
              style.grow <= 4096) ||
            style.header_align > CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1 ||
            style.cell_align > CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1)
            return CUI_BRIDGE_INVALID_ARGUMENT;
        widest_minimum += style.minimum;
    }
    if (policy == CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_OVERFLOW_V1 &&
        widest_minimum > CUI_TABLE_GRID_MAX_WIDTH_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    bridge_table_columns *next = NULL;
    if (count) {
        next = malloc(sizeof *next + count * sizeof *styles);
        if (!next)
            return CUI_BRIDGE_OUT_OF_MEMORY;
        next->count = count;
        next->policy = policy;
        memcpy(next->styles, styles, count * sizeof *styles);
    }
    free(node->table_columns);
    node->table_columns = next;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_table_get_grid_policy_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                      uint32_t *out) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_static_table(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out = node->table_columns ? node->table_columns->policy
                               : CUI_BRIDGE_TABLE_GRID_MINIMUM_PLUS_EXTRA_V1;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_table_get_column_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                       uint32_t column,
                                                       cui_bridge_table_column_style_v1 *out,
                                                       uint32_t out_size) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_static_table(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out || out_size != sizeof *out || column >= CUI_BRIDGE_TABLE_MAX_COLUMNS_V1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!node->table_columns || column >= node->table_columns->count)
        return CUI_BRIDGE_EMPTY;
    *out = node->table_columns->styles[column];
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_static_table_cell(cui_bridge_app *app, cui_bridge_node handle,
                                                  cui_bridge_node_record **out) {
    cui_bridge_status status = bridge_valid_node(app, handle, out);
    if (status != CUI_BRIDGE_OK)
        return status;
    return bridge_is_static_table_cell(app, *out) ? CUI_BRIDGE_OK : CUI_BRIDGE_INVALID_STATE;
}

static const cui_bridge_node_record *bridge_table_cell_content(const cui_bridge_app *app,
                                                               const cui_bridge_node_record *cell) {
    for (uint32_t child = cell->first_child; child; child = app->nodes[child].next_sibling)
        if (app->nodes[child].table_content)
            return &app->nodes[child];
    return NULL;
}

static cui_bridge_status bridge_table_cell_content_create(cui_bridge_app *app,
                                                          cui_bridge_node handle,
                                                          const char *key_utf8, uint32_t slot_tag,
                                                          cui_bridge_node *out_slot) {
    cui_bridge_node_record *cell;
    cui_bridge_status status = bridge_static_table_cell(app, handle, &cell);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_slot)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (bridge_table_cell_content(app, cell))
        return CUI_BRIDGE_INVALID_STATE;
    return bridge_node_create(app, handle, CUI_BRIDGE_ROW, key_utf8, slot_tag, out_slot);
}

cui_bridge_status cui_bridge_table_cell_content_create_v1(cui_bridge_app *app,
                                                          cui_bridge_node handle,
                                                          const char *key_utf8,
                                                          cui_bridge_node *out_slot) {
    return bridge_table_cell_content_create(app, handle, key_utf8, BRIDGE_TABLE_CELL_CONTENT,
                                            out_slot);
}

cui_bridge_status cui_bridge_table_cell_live_content_create_v1(cui_bridge_app *app,
                                                               cui_bridge_node handle,
                                                               const char *key_utf8,
                                                               cui_bridge_node *out_slot) {
    return bridge_table_cell_content_create(app, handle, key_utf8, BRIDGE_TABLE_LIVE_CELL_CONTENT,
                                            out_slot);
}

cui_bridge_status cui_bridge_table_set_cell_span_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t span) {
    cui_bridge_node_record *cell;
    cui_bridge_status status = bridge_static_table_cell(app, handle, &cell);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!span)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    const cui_bridge_node_record *row = &app->nodes[cell->parent];
    unsigned others = bridge_table_row_columns(app, row, handle.slot);
    if (span > CUI_BRIDGE_TABLE_MAX_COLUMNS_V1 - others)
        return CUI_BRIDGE_CAPACITY;
    cell->table_cell_span = span > 1 ? (uint8_t)span : 0;
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_table_get_cell_span_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                    uint32_t *out) {
    cui_bridge_node_record *cell;
    cui_bridge_status status = bridge_static_table_cell(app, handle, &cell);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out = bridge_table_cell_span(cell);
    return CUI_BRIDGE_OK;
}

static bool bridge_table_style_header(const cui_bridge_table_cell_style_v1 *style) {
    return style && style->struct_size == sizeof *style && style->schema_version == 1 &&
           !style->reserved;
}

static cui_table_part_style_v1
bridge_core_table_style(const cui_bridge_table_part_style_v1 *style) {
    if (!style)
        return (cui_table_part_style_v1){0};
    cui_table_part_style_v1 paint = {.fields =
                                         style->fields & ~CUI_BRIDGE_TABLE_CELL_STYLE_TEXT_V1};
    if (paint.fields & CUI_TABLE_CELL_STYLE_PADDING_V1)
        paint.padding = (cui_border_edges){style->padding[0], style->padding[1], style->padding[2],
                                           style->padding[3]};
    if (paint.fields & CUI_TABLE_CELL_STYLE_BACKGROUND_V1)
        paint.background = bridge_rgba_color(style->background_rgba);
    if (paint.fields & CUI_TABLE_CELL_STYLE_BORDER_V1) {
        paint.border_widths = (cui_border_edges){style->border_widths[0], style->border_widths[1],
                                                 style->border_widths[2], style->border_widths[3]};
        paint.border = bridge_rgba_color(style->border_rgba);
    }
    if (paint.fields & CUI_TABLE_CELL_STYLE_CORNERS_V1)
        paint.corners = (cui_corner_radii){style->corners[0], style->corners[1], style->corners[2],
                                           style->corners[3]};
    return paint;
}

static cui_bridge_status bridge_static_table_part(cui_bridge_app *app, cui_bridge_node handle,
                                                  cui_bridge_node_record **out) {
    cui_bridge_status status = bridge_valid_node(app, handle, out);
    if (status != CUI_BRIDGE_OK)
        return status;
    const cui_bridge_node_record *part = *out;
    if (part->kind == CUI_BRIDGE_TABLE || part->table_part || bridge_static_table_row(app, part) ||
        bridge_is_static_table_cell(app, part))
        return CUI_BRIDGE_OK;
    return CUI_BRIDGE_INVALID_STATE;
}

static cui_bridge_status bridge_table_copy_style(cui_bridge_app *app, cui_bridge_node_record *part,
                                                 const cui_bridge_table_part_style_v1 *style,
                                                 bool cell) {
    if (style) {
        if (!bridge_table_style_header(style))
            return CUI_BRIDGE_INVALID_ARGUMENT;
        cui_table_part_style_v1 paint = bridge_core_table_style(style);
        if (!(cell ? cui_table_cell_style_valid_v1(&paint) : cui_table_part_style_valid_v1(&paint)))
            return CUI_BRIDGE_INVALID_ARGUMENT;
    }
    if (!style || !style->fields) {
        free(part->table_part_style);
        part->table_part_style = NULL;
    } else {
        if (!part->table_part_style) {
            part->table_part_style = malloc(sizeof *style);
            if (!part->table_part_style)
                return CUI_BRIDGE_OUT_OF_MEMORY;
        }
        *part->table_part_style = *style;
    }
    cui_invalidate(app->ui);
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_table_read_style(const cui_bridge_node_record *part,
                                                 cui_bridge_table_part_style_v1 *out) {
    if (!bridge_table_style_header(out))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (!part->table_part_style)
        return CUI_BRIDGE_EMPTY;
    *out = *part->table_part_style;
    return CUI_BRIDGE_OK;
}

cui_bridge_status cui_bridge_table_set_cell_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                     const cui_bridge_table_cell_style_v1 *style) {
    cui_bridge_node_record *cell;
    cui_bridge_status status = bridge_static_table_cell(app, handle, &cell);
    return status == CUI_BRIDGE_OK ? bridge_table_copy_style(app, cell, style, true) : status;
}

cui_bridge_status cui_bridge_table_get_cell_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                     cui_bridge_table_cell_style_v1 *out) {
    cui_bridge_node_record *cell;
    cui_bridge_status status = bridge_static_table_cell(app, handle, &cell);
    return status == CUI_BRIDGE_OK ? bridge_table_read_style(cell, out) : status;
}

cui_bridge_status cui_bridge_table_set_part_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                     const cui_bridge_table_part_style_v1 *style) {
    cui_bridge_node_record *part;
    cui_bridge_status status = bridge_static_table_part(app, handle, &part);
    if (status != CUI_BRIDGE_OK)
        return status;
    return bridge_table_copy_style(app, part, style, bridge_is_static_table_cell(app, part));
}

cui_bridge_status cui_bridge_table_get_part_style_v1(cui_bridge_app *app, cui_bridge_node handle,
                                                     cui_bridge_table_part_style_v1 *out) {
    cui_bridge_node_record *part;
    cui_bridge_status status = bridge_static_table_part(app, handle, &part);
    return status == CUI_BRIDGE_OK ? bridge_table_read_style(part, out) : status;
}

static cui_color bridge_table_text_color(const cui_bridge_node_record *part, cui_color fallback) {
    const cui_bridge_table_part_style_v1 *style = part->table_part_style;
    return style && (style->fields & CUI_BRIDGE_TABLE_PART_STYLE_TEXT_V1)
               ? bridge_rgba_color(style->text_rgba)
               : fallback;
}

static void bridge_table_column_widths(const bridge_table_columns *config, float width,
                                       unsigned columns, float *widths) {
    cui_responsive_column specs[CUI_BRIDGE_TABLE_MAX_COLUMNS_V1];
    double minima = 0;
    for (unsigned i = 0; i < columns; ++i) {
        specs[i] = i < config->count
                       ? (cui_responsive_column){config->styles[i].minimum, config->styles[i].grow}
                       : (cui_responsive_column){.minimum = 1, .grow = 1};
        minima += specs[i].minimum;
    }
    if (!columns ||
        cui_responsive_columns(cui_responsive_query(width, NULL), specs, columns, 0, widths))
        return;
    for (unsigned i = 0; i < columns; ++i)
        widths[i] = (float)(width * (specs[i].minimum / minima));
}

static bool bridge_table_proportional_widths(const bridge_table_columns *config, unsigned columns,
                                             float *widths, float *table_width) {
    _Static_assert(CUI_BRIDGE_TABLE_MAX_COLUMNS_V1 == CUI_TABLE_GRID_MAX_COLUMNS_V1,
                   "Static Table grid capacity");
    cui_table_grid_column_v1 specs[CUI_TABLE_GRID_MAX_COLUMNS_V1];
    for (unsigned i = 0; i < columns; ++i)
        specs[i] = i < config->count ? (cui_table_grid_column_v1){config->styles[i].minimum,
                                                                  config->styles[i].grow}
                                     : (cui_table_grid_column_v1){.minimum = 1, .grow = 1};
    cui_table_grid_policy_v1 policy = config->policy == CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1
                                          ? CUI_TABLE_GRID_FIT_V1
                                          : CUI_TABLE_GRID_OVERFLOW_V1;
    return cui_table_resolve_grid_v1(fmaxf(1, *table_width), specs, columns, policy, widths,
                                     table_width);
}

static void bridge_table_row_paint(const cui_bridge_table_row_style_v1 *style, unsigned body_row,
                                   cui_table_row_options *row) {
    if (!style)
        return;
    if (row->header) {
        row->custom_background = (style->fields & CUI_BRIDGE_TABLE_HEADER_BACKGROUND_V1) != 0;
        row->background = bridge_rgba_color(style->header_rgba);
    } else if (body_row && !(body_row % 2) &&
               (style->fields & CUI_BRIDGE_TABLE_ALTERNATE_BACKGROUND_V1)) {
        row->custom_background = true;
        row->background = bridge_rgba_color(style->alternate_rgba);
    } else if (body_row) {
        row->custom_background = (style->fields & CUI_BRIDGE_TABLE_BODY_BACKGROUND_V1) != 0;
        row->background = bridge_rgba_color(style->body_rgba);
    }
}

static void bridge_render_table_content(cui_bridge_app *app, const cui_bridge_node_record *slot,
                                        cui_align alignment, cui_color tint) {
    const bool live = slot->table_content == BRIDGE_TABLE_CONTENT_LIVE;
    const bool keyed_live = live && slot->data_table_row_key;
    size_t first_semantic = 0;
    if (keyed_live)
        (void)cui_semantics(app->ui, &first_semantic);
    cui_color previous = app->theme.text;
    app->theme.text = tint;
    cui_begin_box(app->ui, slot->id,
                  (cui_box){.row = true,
                            .inert = !live,
                            .clip = true,
                            .width = live ? 1 : -1,
                            .height = live ? 1 : -1,
                            .width_percent = live,
                            .height_percent = live,
                            .align_x = alignment,
                            .align_y = CUI_ALIGN_CENTER,
                            .gap = slot->gap});
    if (live && slot->data_table_region == BRIDGE_DATA_TABLE_SUMMARY_FOOTER)
        cui_core_clip_semantic_descendants(app->ui, slot->id, false);
    if (slot->text_defaults.font_size || slot->text_defaults.custom_color)
        (void)cui_set_text_defaults(app->ui, slot->text_defaults);
    for (uint32_t child = slot->first_child; child; child = app->nodes[child].next_sibling)
        bridge_render_node(app, child);
    if (keyed_live) {
        size_t count;
        const cui_semantic *semantics = cui_semantics(app->ui, &count);
        for (size_t i = first_semantic; i < count; ++i) {
            if (semantics[i].disabled && !semantics[i].details.blocks_pointer_activation) {
                cui_semantic_details details = semantics[i].details;
                details.blocks_pointer_activation = true;
                cui_set_semantic_details(app->ui, semantics[i].id, details);
            }
        }
    }
    cui_end_box(app->ui);
    app->theme.text = previous;
}

typedef struct {
    float width, cell_width;
    float widths[CUI_BRIDGE_TABLE_MAX_COLUMNS_V1];
    unsigned columns;
    cui_design_metrics metrics;
} bridge_table_layout;

static void bridge_render_table_rows(cui_bridge_app *app, const cui_bridge_node_record *node,
                                     const cui_bridge_node_record *parent,
                                     const bridge_table_layout *layout, unsigned *row_index,
                                     unsigned *body_index) {
    const bridge_table_columns *column_style = node->table_columns;
    const cui_bridge_table_part_style_v1 *section_style =
        parent->table_part ? parent->table_part_style : NULL;
    bool section_background =
        section_style && (section_style->fields & CUI_BRIDGE_TABLE_PART_STYLE_BACKGROUND_V1);
    cui_color section_text = bridge_table_text_color(node, app->theme.text);
    if (parent != node)
        section_text = bridge_table_text_color(parent, section_text);
    for (uint32_t row = parent->first_child; row; row = app->nodes[row].next_sibling) {
        const cui_bridge_node_record *row_node = &app->nodes[row];
        if (row_node->table_part)
            continue;
        bool header = parent->table_part == CUI_BRIDGE_TABLE_SECTION_HEADER_V1 ||
                      (!parent->table_part && !*row_index);
        bool body = !header && parent->table_part != CUI_BRIDGE_TABLE_SECTION_FOOTER_V1;
        ++*row_index;
        if (body)
            ++*body_index;
        cui_table_row_options row_options = {.height = layout->metrics.control_height,
                                             .header = header,
                                             .name = cui_string(row_node->text),
                                             .parent = parent->id,
                                             .row_index = *row_index};
        bridge_table_row_paint(node->table_row_style, body ? *body_index : 0, &row_options);
        if (section_background && !row_options.custom_background) {
            /* The group paints this fill once, including when it is translucent. */
            row_options.custom_background = true;
            row_options.background = (cui_color){0};
        }
        cui_table_part_style_v1 row_paint = bridge_core_table_style(row_node->table_part_style);
        cui_color row_text = bridge_table_text_color(row_node, section_text);
        if (!cui_table_begin_row_styled_v1(app->ui, row_node->id, &app->theme, row_options,
                                           &row_paint)) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return;
        }
        unsigned column_index = 0;
        float used_width = 0;
        for (uint32_t cell = row_node->first_child; cell; cell = app->nodes[cell].next_sibling) {
            cui_bridge_node_record *cell_node = &app->nodes[cell];
            unsigned span = bridge_table_cell_span(cell_node);
            float current_width = layout->cell_width * span;
            if (column_style) {
                current_width = 0;
                for (unsigned i = 0; i < span; ++i)
                    current_width += layout->widths[column_index + i];
                if (column_style->policy != CUI_BRIDGE_TABLE_GRID_MINIMUM_PLUS_EXTRA_V1)
                    current_width = fminf(layout->width, current_width);
            }
            float padding = column_style ? fminf(layout->metrics.padding_y, current_width * .5f)
                                         : layout->metrics.padding_y;
            cui_table_align align = CUI_TABLE_ALIGN_LEFT;
            if (column_style && column_index < column_style->count) {
                const cui_bridge_table_column_style_v1 *style = &column_style->styles[column_index];
                align = (cui_table_align)(header ? style->header_align : style->cell_align);
            }
            cui_table_cell_style_v1 cell_paint =
                bridge_core_table_style(cell_node->table_part_style);
            cui_color foreground = bridge_table_text_color(cell_node, row_text);
            if (!cui_table_begin_cell_styled_v1(
                    app->ui, cell_node->id, &app->theme,
                    (cui_table_cell_options){.width = current_width,
                                             .height = layout->metrics.control_height,
                                             .padding = padding,
                                             .custom_padding = true,
                                             .align = align,
                                             .header = header,
                                             .name = cui_string(cell_node->text),
                                             .parent = row_node->id,
                                             .row_index = *row_index,
                                             .column_index = column_index + 1},
                    span, &cell_paint)) {
                app->frame_error = CUI_BRIDGE_CORE_ERROR;
                break;
            }
            const cui_bridge_node_record *content = bridge_table_cell_content(app, cell_node);
            if (content && content->table_content == BRIDGE_TABLE_CONTENT_LIVE)
                cui_core_clip_semantic_descendants(app->ui, cell_node->id, false);
            if (content && content->first_child)
                bridge_render_table_content(app, content,
                                            align == CUI_TABLE_ALIGN_RIGHT    ? CUI_ALIGN_END
                                            : align == CUI_TABLE_ALIGN_CENTER ? CUI_ALIGN_CENTER
                                                                              : CUI_ALIGN_START,
                                            row_text);
            else if (node->size)
                cui_text_with_line_height(app->ui, cui_string(cell_node->text),
                                          layout->metrics.font_size, foreground,
                                          layout->metrics.line_height);
            else
                cui_text(app->ui, cui_string(cell_node->text), layout->metrics.font_size,
                         foreground);
            cui_table_end(app->ui);
            used_width += current_width;
            column_index += span;
        }
        float remaining = column_style      ? layout->width - used_width
                          : layout->columns ? (layout->columns - column_index) * layout->cell_width
                                            : layout->width;
        if ((row_options.custom_background || parent->table_part) &&
            app->frame_error == CUI_BRIDGE_OK && remaining > (column_style ? .001f : 0.0f)) {
            /* Fill the trailing painted area without extending the semantic grid. */
            cui_begin_box(app->ui, 0, (cui_box){.width = remaining, .fixed_width = true});
            cui_end_box(app->ui);
        }
        cui_table_end(app->ui);
        if (app->frame_error != CUI_BRIDGE_OK)
            return;
    }
}

static void bridge_render_table(cui_bridge_app *app, const cui_bridge_node_record *node) {
    bridge_table_layout layout = {
        .width = node->visual_width > 0 ? node->visual_width : 480,
        .metrics = {.control_height = 32, .padding_y = 4, .font_size = app->theme.font_size}};
    unsigned rows = 0;
    bool sectioned = false;
    const cui_bridge_node_record *caption = NULL;
    for (uint32_t i = node->first_child; i; i = app->nodes[i].next_sibling) {
        const cui_bridge_node_record *part = &app->nodes[i];
        if (part->table_part == BRIDGE_TABLE_CAPTION) {
            caption = part;
            continue;
        }
        bool group = bridge_table_section(part);
        sectioned |= group;
        for (uint32_t row = group ? part->first_child : i; row;
             row = group ? app->nodes[row].next_sibling : 0) {
            ++rows;
            unsigned cells = bridge_table_row_columns(app, &app->nodes[row], 0);
            if (cells > layout.columns)
                layout.columns = cells;
        }
    }
    layout.cell_width = layout.columns ? layout.width / layout.columns : layout.width;
    if (node->table_columns) {
        if (layout.columns > CUI_BRIDGE_TABLE_MAX_COLUMNS_V1) {
            app->frame_error = CUI_BRIDGE_CAPACITY;
            return;
        }
        if (node->table_columns->policy == CUI_BRIDGE_TABLE_GRID_MINIMUM_PLUS_EXTRA_V1)
            bridge_table_column_widths(node->table_columns, layout.width, layout.columns,
                                       layout.widths);
        else if (layout.columns &&
                 !bridge_table_proportional_widths(node->table_columns, layout.columns,
                                                   layout.widths, &layout.width)) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return;
        }
    }
    if (node->size && !cui_design_measure((cui_design_size)node->size, app->theme.font_size / 16,
                                          &layout.metrics)) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    cui_table_part_style_v1 table_paint = bridge_core_table_style(node->table_part_style);
    if (!cui_table_begin_styled_v1(
            app->ui, node->id, &app->theme,
            (cui_table_basic_options){.width = layout.width,
                                      .accessible_name = cui_string(node->key),
                                      .row_count = rows,
                                      .column_count = layout.columns},
            &table_paint)) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    unsigned row_index = 0, body_index = 0;
    if (sectioned) {
        const cui_table_section sections[] = {CUI_TABLE_SECTION_HEADER, CUI_TABLE_SECTION_BODY,
                                              CUI_TABLE_SECTION_FOOTER};
        for (unsigned type = 0; type < sizeof sections / sizeof *sections; ++type) {
            for (uint32_t i = node->first_child; i && app->frame_error == CUI_BRIDGE_OK;
                 i = app->nodes[i].next_sibling) {
                const cui_bridge_node_record *part = &app->nodes[i];
                if (part->table_part != CUI_BRIDGE_TABLE_SECTION_HEADER_V1 + type)
                    continue;
                cui_table_part_style_v1 section_paint =
                    bridge_core_table_style(part->table_part_style);
                if (!cui_table_begin_section_styled_v1(app->ui, part->id, &app->theme,
                                                       sections[type], &section_paint)) {
                    app->frame_error = CUI_BRIDGE_CORE_ERROR;
                    break;
                }
                cui_set_semantic_details(app->ui, part->id,
                                         (cui_semantic_details){.parent = node->id});
                bridge_render_table_rows(app, node, part, &layout, &row_index, &body_index);
                cui_table_end(app->ui);
            }
        }
    } else {
        bridge_render_table_rows(app, node, node, &layout, &row_index, &body_index);
    }
    if (caption && app->frame_error == CUI_BRIDGE_OK) {
        cui_begin_box(app->ui, 0, (cui_box){.width = layout.width, .clip = true});
        cui_theme caption_theme = app->theme;
        caption_theme.muted =
            bridge_table_text_color(caption, bridge_table_text_color(node, caption_theme.muted));
        cui_table_part_style_v1 caption_paint = bridge_core_table_style(caption->table_part_style);
        if (cui_table_caption_styled_v1(app->ui, caption->id, &caption_theme,
                                        cui_string(caption->text), &caption_paint))
            cui_set_semantic_details(app->ui, caption->id,
                                     (cui_semantic_details){.parent = node->id});
        else
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
        cui_end_box(app->ui);
    }
    cui_table_end(app->ui);
}
static void bridge_render_boolean(cui_bridge_app *app, cui_bridge_node_record *node,
                                  const cui_theme *theme, bool disabled, float cell_width) {
    cui_str label = cui_string(node->text);
    cui_design_size size = (cui_design_size)node->size;
    bool value = node->checked;
    bool changed;
    if (node->kind == CUI_BRIDGE_CHECKBOX) {
        cui_check_state check = value ? CUI_CHECK_CHECKED : CUI_CHECK_UNCHECKED;
        const cui_checkbox_options options = {
            .disabled = disabled, .design_size = size, .width = cell_width};
        const cui_selection_indicator_parts parts = {
            bridge_target_style(node, CUI_BRIDGE_SHADOW_INDICATOR) ? bridge_indicator_id(node) : 0};
        if (node->state_backgrounds && cui_frame_backgrounds_enabled(app->ui)) {
            const cui_checkbox_indicator_v2_options indicator = {
                .parts = parts,
                .backgrounds = bridge_state_backgrounds(NULL, node->state_backgrounds)};
            changed = cui_checkbox_ex_v2(app->ui, node->id, theme, label, &check, options,
                                         indicator, NULL);
        } else if (parts.indicator) {
            changed =
                cui_checkbox_ex_with_parts(app->ui, node->id, theme, label, &check, options, parts);
        } else {
            changed = cui_checkbox_ex(app->ui, node->id, theme, label, &check, options);
        }
        value = check == CUI_CHECK_CHECKED;
    } else if (node->kind == CUI_BRIDGE_SWITCH) {
        const cui_switch_options options = {.disabled = disabled,
                                            .design_size = size,
                                            .width = cell_width,
                                            .hide_focus_ring = cell_width > 0};
        if (node->state_backgrounds && cui_frame_backgrounds_enabled(app->ui)) {
            changed = cui_switch_ex_v2(app->ui, node->id, theme, label, &value, &node->switch_state,
                                       options, bridge_switch_backgrounds(node), NULL);
        } else {
            changed = cui_switch_ex(app->ui, node->id, theme, label, &value, &node->switch_state,
                                    options);
        }
    } else {
        const cui_toggle_options options = {
            .variant = node->toggle_variant == CUI_BRIDGE_TOGGLE_OUTLINE_V1 ? CUI_TOGGLE_OUTLINE
                                                                            : CUI_TOGGLE_GHOST,
            .disabled = disabled,
            .design_size = size,
            .width = cell_width,
            .focus_ring =
                node->toggle_focus == CUI_BRIDGE_TOGGLE_FOCUS_RING_V1 ||
                (node->toggle_focus == CUI_BRIDGE_TOGGLE_FOCUS_LEGACY_V1 && cell_width > 0)};
        if (node->state_backgrounds && cui_frame_backgrounds_enabled(app->ui))
            changed =
                cui_toggle_ex_v2(app->ui, node->id, theme, label, &value, NULL, options,
                                 bridge_state_backgrounds(NULL, node->state_backgrounds), NULL);
        else
            changed = cui_toggle_ex(app->ui, node->id, theme, label, &value, NULL, options);
    }
    bridge_apply_control_cursor(app->ui, node);
    if (changed) {
        node->checked = value;
        bridge_change(app, node->own_slot);
    }
}

typedef struct {
    uint64_t address;
    uint32_t slot;
} bridge_data_table_content;

static void bridge_render_button(cui_bridge_app *, uint32_t, cui_bridge_node_record *, cui_size,
                                 bool, const cui_dialog_frame *);

typedef struct {
    cui_bridge_app *app;
    bridge_data_table_owned *table;
    cui_table_options options;
    bridge_data_table_content *contents;
    const cui_bridge_node_record *footer;
    size_t count;
    bool custom_cells, custom_headers, custom_rows, custom_groups, custom_empty, custom_loading;
} bridge_data_table_presentation;

static uint64_t bridge_data_table_address(uint32_t row, cui_id column) {
    return ((uint64_t)row << 32) | column;
}

static int bridge_compare_table_addresses(const void *left, const void *right) {
    uint64_t a = ((const bridge_data_table_content *)left)->address;
    uint64_t b = ((const bridge_data_table_content *)right)->address;
    return (a > b) - (a < b);
}

static void bridge_data_table_collect_content(bridge_data_table_presentation *presentation,
                                              const cui_bridge_node_record *node) {
    const bridge_data_table_owned *table = presentation->table;
    cui_bridge_app *app = presentation->app;
    for (uint32_t i = node->first_child; i; i = app->nodes[i].next_sibling) {
        const cui_bridge_node_record *slot = &app->nodes[i];
        uint32_t row = slot->data_table_row_key;
        uint16_t region = slot->data_table_region;
        if (region == BRIDGE_DATA_TABLE_SUMMARY_FOOTER) {
            presentation->footer = slot;
            continue;
        }
        if ((!slot->first_child && slot->kind == CUI_BRIDGE_ROW) ||
            (row && (!table->keyed || table->loading)))
            continue;
        if (region == BRIDGE_DATA_TABLE_ROW_HEADING) {
            if (!presentation->options.row_header)
                continue;
            presentation->custom_rows = true;
        } else if (region <= BRIDGE_DATA_TABLE_MAX_COLUMNS) {
            if (region > table->column_count)
                continue;
            presentation->custom_cells |= row != 0;
            presentation->custom_headers |= row == 0;
        } else if (region == BRIDGE_DATA_TABLE_EMPTY_CONTENT) {
            if (table->loading || table->row_count)
                continue;
            presentation->custom_empty = true;
        } else if (region == BRIDGE_DATA_TABLE_LOADING_CONTENT) {
            if (!table->loading)
                continue;
            presentation->custom_loading = true;
        } else {
            if (!table->groups)
                continue;
            presentation->custom_groups = true;
        }
        presentation->contents[presentation->count++] =
            (bridge_data_table_content){bridge_data_table_address(row, region), i};
    }
    if (presentation->count > 1)
        qsort(presentation->contents, presentation->count, sizeof *presentation->contents,
              bridge_compare_table_addresses);
}

static cui_str bridge_data_table_label(void *user, size_t row, cui_id column) {
    const bridge_data_table_owned *table = ((const bridge_data_table_presentation *)user)->table;
    if (row >= table->row_count || !column || column > table->column_count)
        return cui_string("");
    return table->cells[row * table->column_count + (size_t)column - 1];
}

static const cui_table_column *bridge_data_table_column(const bridge_data_table_owned *table,
                                                        cui_id key) {
    for (size_t i = 0; i < table->column_count; ++i)
        if (table->columns[i].key == key)
            return &table->columns[i];
    return NULL;
}

typedef struct {
    cui_rect inner;
    float pane_left, pane_right, body_height;
    float padding_left, padding_top;
} bridge_data_table_cell_view;

struct bridge_data_table_live_cell {
    cui_id id;
    cui_rect visible; /* Relative to the named cell, before window ancestor clipping. */
};

static bool bridge_data_table_live_choice_clipped(cui_bridge_app *app,
                                                  const cui_bridge_node_record *node) {
    const struct bridge_data_table_live_cell *cell = app->data_table_live_cell;
    if (!cell ||
        (!node->choice_popup.overlay.open && !cui_core_previous_pointer_region(app->ui, node->id)))
        return false;
    const cui_rect bounds = cui_bounds(app->ui, node->id);
    const cui_rect previous = cui_bounds(app->ui, cell->id);
    if (bounds.w <= 0 || bounds.h <= 0 || previous.w <= 0 || previous.h <= 0)
        return false;
    const cui_rect visible = cell->visible;
    float x = bounds.x - previous.x, y = bounds.y - previous.y;
    return x >= visible.x + visible.w || x + bounds.w <= visible.x || y >= visible.y + visible.h ||
           y + bounds.h <= visible.y;
}

/* Resolve the current pane after the table has applied scroll and column input. */
static bridge_data_table_cell_view
bridge_data_table_view_cell(const bridge_data_table_presentation *presentation,
                            const cui_bridge_node_record *slot) {
    const bridge_data_table_owned *table = presentation->table;
    cui_table_options options = presentation->options;
    cui_scroll_geometry geometry = cui_table_scroll_layout(table->model, options);
    cui_table_view rows = cui_table_viewport(table->model, table->state.scroll_y,
                                             geometry.viewport.height, options.row_height, 0);
    size_t row;
    if (!cui_table_row_index(table->model, slot->data_table_row_key, &row) || row < rows.begin ||
        row >= rows.end)
        return (bridge_data_table_cell_view){0};
    size_t pinned = cui_table_fixed_columns(table->model);
    float heading = cui_table_row_header_width(options), x = heading;
    for (size_t column = 0; column < table->column_count; ++column) {
        cui_table_column current;
        if (!cui_table_get_column(table->model, column, &current))
            break;
        if (column == pinned)
            x -= table->state.scroll_x;
        if (current.key == slot->data_table_region) {
            cui_border_edges padding;
            cui_table_body_padding_internal(table->model, column, current.width, options.row_height,
                                            &padding);
            return (bridge_data_table_cell_view){
                .inner = {x + padding.left,
                          (float)row * options.row_height - rows.scroll + padding.top,
                          current.width - padding.left - padding.right,
                          options.row_height - padding.top - padding.bottom},
                .pane_left =
                    column < pinned ? heading : heading + cui_table_fixed_width(table->model),
                .pane_right = geometry.viewport.width,
                .body_height = geometry.viewport.height,
                .padding_left = padding.left,
                .padding_top = padding.top,
            };
        }
        x += current.width;
    }
    return (bridge_data_table_cell_view){0};
}

/* Suppress stale input when a dedicated control has scrolled out of its pane. */
static cui_size bridge_data_table_control_size(const bridge_data_table_presentation *presentation,
                                               const cui_bridge_node_record *control) {
    const bridge_data_table_cell_view view = bridge_data_table_view_cell(presentation, control);
    const cui_rect inner = view.inner;
    if (inner.w <= 0 || inner.h <= 0)
        return (cui_size){0};
    float font_size = presentation->app->theme.font_size;
    bool input = control->kind == CUI_BRIDGE_INPUT;
    float density = isfinite(font_size) && font_size > 0 ? font_size / 16 : 1;
    cui_design_metrics design;
    float height = cui_design_measure((cui_design_size)control->size, density, &design)
                       ? design.control_height
                       : 32 * density;
    float input_width = 0;
    if (input) {
        cui_input_options field = bridge_input_options(control);
        cui_input_metrics metrics;
        if (!cui_input_measure(field, font_size, &metrics))
            return (cui_size){0};
        height = metrics.height;
        input_width = field.width;
    }
    height = fminf(height, inner.h);
    float y = inner.y + (inner.h - height) * .5f;
    float width = inner.w;
    if (input || control->kind == CUI_BRIDGE_SELECT) {
        if (input_width > 0)
            width = fminf(width, input_width);
        if (height > 0 && inner.x >= view.pane_left && inner.x + width <= view.pane_right &&
            y >= 0 && y + height <= view.body_height)
            return (cui_size){width, height};
        return (cui_size){0};
    }
    float center = y + height * .5f;
    /* The Boolean content has its own intrinsic height within this box. */
    bool visible_y = control->kind == CUI_BRIDGE_BUTTON ? y < view.body_height && y + height > 0
                                                        : center >= 0 && center < view.body_height;
    if (height > 0 && visible_y &&
        fmaxf(view.pane_left, inner.x) < fminf(view.pane_right, inner.x + width))
        return (cui_size){width, height};
    return (cui_size){0};
}

static void bridge_render_data_table_select(cui_bridge_app *app, cui_bridge_node_record *node,
                                            const cui_theme *theme, cui_size size, bool disabled) {
    cui_choice_item items[BRIDGE_GROUP_MAX_ITEMS];
    size_t count = 0;
    cui_id selected = 0;
    for (uint32_t slot = node->first_child; slot; slot = app->nodes[slot].next_sibling) {
        const cui_bridge_node_record *item = &app->nodes[slot];
        items[count++] = (cui_choice_item){item->id, cui_string(item->text), item->disabled};
        if (slot == (uint32_t)node->value)
            selected = item->id;
    }

    cui_choice_popup_options options = {
        .disabled = disabled || node->disabled,
        .viewport = {0, 0, app->width, app->height},
        .width = fmaxf(size.width, 160),
        .dt = .016f,
        .design_size = (cui_design_size)node->size,
        .scrollbar_style = node->scrollbar_style,
    };
    bool changed = cui_select_sized_internal(app->ui, node->id, theme, cui_string(node->key),
                                             cui_string(node->detail), items, count, &selected,
                                             &node->choice_popup, options, size);
    bridge_apply_choice_shadows(app, node, node->id, node->choice_popup.overlay.id);
    app->bounded_choice_open |= node->choice_popup.overlay.open;
    if (changed) {
        for (uint32_t slot = node->first_child; slot; slot = app->nodes[slot].next_sibling)
            if (app->nodes[slot].id == selected) {
                node->value = slot;
                bridge_change(app, node->own_slot);
                break;
            }
    }
}

static void bridge_finish_bounded_choices(cui_bridge_app *app) {
    if (!app->bounded_choice_open)
        return;
    app->bounded_choice_open = false;
    size_t count;
    const cui_semantic *semantics = cui_semantics(app->ui, &count);
    for (uint32_t slot = 1; slot <= app->max_nodes; ++slot) {
        cui_bridge_node_record *node = &app->nodes[slot];
        cui_overlay *overlay = &node->choice_popup.overlay;
        if (!node->live || !overlay->open)
            continue;
        uint8_t sidebar_role =
            node->kind == CUI_BRIDGE_MENU ? bridge_sidebar_slot_role(app, node) : 0;
        bool notification_choice = bridge_notification_choice(app, node);
        bool toolbar_choice = bridge_dock_toolbar_choice(node);
        if (!sidebar_role && !bridge_data_table_choice(app, node) &&
            !bridge_description_choice(node) && !notification_choice && !toolbar_choice)
            continue;
        const cui_semantic *trigger = NULL;
        bool popup = false;
        for (size_t i = 0; i < count && (!trigger || !popup); ++i) {
            if (semantics[i].id == node->id)
                trigger = &semantics[i];
            else if (semantics[i].id == overlay->id)
                popup = true;
        }
        if (!trigger || trigger->disabled || !popup ||
            ((sidebar_role || notification_choice || toolbar_choice) &&
             !cui_core_previous_pointer_region(app->ui, node->id))) {
            bridge_suspend_bounded_choice(app, overlay);
            continue;
        }
        app->bounded_choice_open = true;
        cui_rect bounds = overlay->bounds;
        cui_popup_result next = cui_popup_place(trigger->bounds, (cui_size){bounds.w, bounds.h},
                                                (cui_rect){0, 0, app->width, app->height},
                                                bridge_sidebar_menu_side(sidebar_role), 4);
        if (bounds.x != next.bounds.x || bounds.y != next.bounds.y)
            cui_invalidate(app->ui);
    }
}

static void bridge_data_table_paint_content(cui_context *ui, const cui_theme *theme,
                                            const bridge_data_table_presentation *presentation,
                                            uint64_t address, cui_str text, cui_color tint,
                                            bool disabled) {
    const bridge_data_table_content key = {.address = address};
    const bridge_data_table_content *custom =
        bsearch(&key, presentation->contents, presentation->count, sizeof *presentation->contents,
                bridge_compare_table_addresses);
    if (!custom) {
        cui_text(ui, text, theme->font_size, tint);
        return;
    }
    cui_bridge_app *app = presentation->app;
    cui_bridge_node_record *slot = &app->nodes[custom->slot];
    if (slot->table_content == BRIDGE_TABLE_CONTENT_LIVE) {
        const bridge_data_table_cell_view view = bridge_data_table_view_cell(presentation, slot);
        const cui_rect inner = view.inner;
        const float left = fmaxf(view.pane_left, inner.x), top = fmaxf(0, inner.y);
        const float right = fminf(view.pane_right, inner.x + inner.w);
        const float bottom = fminf(view.body_height, inner.y + inner.h);
        if (left >= right || top >= bottom) {
            cui_text(ui, text, theme->font_size, tint);
            return;
        }
        cui_id cell = cui_table_cell_id(app->nodes[slot->parent].id, slot->data_table_row_key,
                                        slot->data_table_region);
        cui_core_clip_semantic_descendants(ui, cell, true);
        const struct bridge_data_table_live_cell layout = {cell,
                                                           {left - inner.x + view.padding_left,
                                                            top - inner.y + view.padding_top,
                                                            right - left, bottom - top}};
        const struct bridge_data_table_live_cell *old_cell = app->data_table_live_cell;
        bool previous = app->render_disabled;
        app->data_table_live_cell = &layout;
        app->render_disabled = previous || disabled;
        bridge_render_table_content(app, slot, CUI_ALIGN_START, tint);
        app->render_disabled = previous;
        app->data_table_live_cell = old_cell;
        return;
    }
    if (slot->kind == CUI_BRIDGE_BUTTON) {
        cui_size size = bridge_data_table_control_size(presentation, slot);
        if (size.width > 0) {
            bridge_render_button(app, custom->slot, slot, size, disabled || slot->disabled, NULL);
            bridge_apply_shadows(app, slot);
        }
        return;
    }
    if (slot->kind == CUI_BRIDGE_SELECT) {
        cui_size size = bridge_data_table_control_size(presentation, slot);
        if (size.width > 0) {
            cui_id cell = cui_table_cell_id(app->nodes[slot->parent].id, slot->data_table_row_key,
                                            slot->data_table_region);
            cui_core_clip_semantic_descendants(ui, cell, false);
            bridge_render_data_table_select(app, slot, theme, size, disabled);
        } else
            cui_text(ui, text, theme->font_size, tint);
        return;
    }
    if (slot->kind == CUI_BRIDGE_INPUT) {
        cui_size size = bridge_data_table_control_size(presentation, slot);
        if (size.width <= 0) {
            cui_text(ui, text, theme->font_size, tint);
            return;
        }
        cui_id cell = cui_table_cell_id(app->nodes[slot->parent].id, slot->data_table_row_key,
                                        slot->data_table_region);
        cui_core_clip_semantic_descendants(ui, cell, false);
        cui_input_options field = bridge_input_options(slot);
        field.width = size.width;
        field.height = size.height;
        field.disabled |= disabled;
        bridge_render_input(app, slot, theme, cui_string(slot->key), field);
        if (field.disabled) {
            size_t count;
            const cui_semantic *semantics = cui_semantics(ui, &count);
            while (count > 0) {
                const cui_semantic *semantic = &semantics[--count];
                if (semantic->id == slot->id) {
                    cui_semantic_details details = semantic->details;
                    details.blocks_pointer_activation = true;
                    cui_set_semantic_details(ui, slot->id, details);
                    break;
                }
            }
        }
        bridge_apply_shadows(app, slot);
        return;
    }
    if (bridge_binary_control_kind(slot->kind)) {
        cui_size size = bridge_data_table_control_size(presentation, slot);
        if (size.width > 0) {
            cui_id cell = cui_table_cell_id(app->nodes[slot->parent].id, slot->data_table_row_key,
                                            slot->data_table_region);
            cui_core_clip_semantic_descendants(ui, cell, false);
            disabled |= slot->disabled;
            bool focused =
                !disabled && slot->kind == CUI_BRIDGE_SWITCH && cui_focused(ui) == slot->id;
            cui_begin_box(ui, 0,
                          (cui_box){.width = size.width,
                                    .height = size.height,
                                    .clip = true,
                                    .align_y = CUI_ALIGN_CENTER,
                                    .radius = theme->radius,
                                    .border = theme->focus,
                                    .border_width = focused ? 2 : 0});
            cui_theme cell_theme = *theme;
            cell_theme.text = disabled ? theme->muted : tint;
            bridge_render_boolean(app, slot, &cell_theme, disabled, size.width);
            if (disabled)
                cui_set_semantic_details(ui, slot->id,
                                         (cui_semantic_details){.blocks_pointer_activation = true});
            bridge_apply_shadows(app, slot);
            if (slot->kind != CUI_BRIDGE_TOGGLE)
                bridge_apply_parts(app, slot);
            cui_end_box(ui);
        }
        return;
    }
    bridge_render_table_content(app, slot,
                                slot->data_table_region > BRIDGE_DATA_TABLE_MAX_COLUMNS
                                    ? CUI_ALIGN_CENTER
                                    : CUI_ALIGN_START,
                                tint);
}

static void bridge_data_table_paint_header(cui_context *ui, const cui_theme *theme, void *user,
                                           cui_id key) {
    const bridge_data_table_presentation *presentation = user;
    const cui_table_column *column = bridge_data_table_column(presentation->table, key);
    if (column)
        bridge_data_table_paint_content(
            ui, theme, presentation, bridge_data_table_address(0, key), column->label,
            presentation->options.disabled || column->disabled ? theme->muted : theme->text, true);
}

static void bridge_data_table_paint_cell(cui_context *ui, const cui_theme *theme, void *user,
                                         size_t row_index, cui_id key) {
    const bridge_data_table_presentation *presentation = user;
    const bridge_data_table_owned *table = presentation->table;
    const cui_table_column *column = bridge_data_table_column(table, key);
    if (!column || row_index >= table->row_count)
        return;
    const cui_table_row *row = &table->rows[row_index];
    cui_table_options options = presentation->options;
    bool disabled = options.disabled || row->disabled || column->disabled;
    bool selected = (options.selection_mode == CUI_TABLE_SELECT_ROW || !column->nonselectable) &&
                    cui_table_is_selected(&table->state, options, row->key, key);
    cui_color tint = disabled ? theme->muted : selected ? theme->on_primary : theme->text;
    bridge_data_table_paint_content(ui, theme, presentation,
                                    bridge_data_table_address((uint32_t)row->key, key),
                                    bridge_data_table_label(user, row_index, key), tint, disabled);
}

static void bridge_data_table_paint_row_heading(cui_context *ui, const cui_theme *theme, void *user,
                                                size_t row_index) {
    const bridge_data_table_presentation *presentation = user;
    const cui_table_row *row = presentation->table->rows + row_index;
    char number[32];
    snprintf(number, sizeof number, "%zu", row_index + 1);
    bridge_data_table_paint_content(
        ui, theme, presentation,
        bridge_data_table_address((uint32_t)row->key, BRIDGE_DATA_TABLE_ROW_HEADING),
        cui_string(number),
        presentation->options.disabled || row->disabled ? theme->muted : theme->text, true);
}

static void bridge_data_table_paint_group(cui_context *ui, const cui_theme *theme, void *user,
                                          size_t level, size_t group, cui_str label, size_t span,
                                          float width) {
    (void)span;
    (void)width;
    const bridge_data_table_presentation *presentation = user;
    bridge_data_table_paint_content(
        ui, theme, presentation, bridge_data_table_group_region(level, group), label,
        presentation->options.disabled ? theme->muted : theme->text, true);
}

static void bridge_data_table_paint_footer(cui_context *ui, const cui_theme *theme, void *user) {
    (void)ui;
    const bridge_data_table_presentation *presentation = user;
    cui_bridge_app *app = presentation->app;
    const bool disabled = presentation->options.disabled || presentation->options.loading;
    const bool live = presentation->footer->table_content == BRIDGE_TABLE_CONTENT_LIVE;
    const bool previous = app->render_disabled;
    app->render_disabled = previous || (live && disabled);
    bridge_render_table_content(app, presentation->footer, CUI_ALIGN_START,
                                disabled ? theme->muted : theme->text);
    app->render_disabled = previous;
}

static void bridge_data_table_paint_status(cui_context *ui, const cui_theme *theme, void *user) {
    const bridge_data_table_presentation *presentation = user;
    const bool loading = presentation->options.loading;
    bridge_data_table_paint_content(
        ui, theme, presentation,
        loading ? BRIDGE_DATA_TABLE_LOADING_CONTENT : BRIDGE_DATA_TABLE_EMPTY_CONTENT,
        cui_string(loading ? "Loading rows" : "No rows"), theme->muted, true);
}

_Static_assert(sizeof(cui_bridge_data_table_interaction_v1) ==
                       sizeof(cui_bridge_table_notification_v1) &&
                   _Alignof(cui_bridge_data_table_interaction_v1) <=
                       _Alignof(cui_bridge_table_notification_v1),
               "DataTable interactions preserve the V1 payload union");
_Static_assert(sizeof(cui_bridge_data_table_geometry_v1) == 16 &&
                   _Alignof(cui_bridge_data_table_geometry_v1) <=
                       _Alignof(cui_bridge_table_notification_v1),
               "DataTable geometry preserves the V1 payload union");
_Static_assert(sizeof(cui_bridge_data_table_row_header_notice_v1) == 12 &&
                   _Alignof(cui_bridge_data_table_row_header_notice_v1) <=
                       _Alignof(cui_bridge_data_table_interaction_v1),
               "DataTable row header notice preserves the V1 payload union");
_Static_assert(BRIDGE_DATA_TABLE_MAX_COLUMNS <= UINT8_MAX, "Compact DataTable column keys");

typedef struct {
    cui_bridge_app *app;
    uint32_t slot;
    uint64_t frame;
    bool interaction_capture, row_header_capture;
} bridge_data_table_binding;

static void bridge_data_table_interaction(const bridge_data_table_binding *binding,
                                          const cui_component_event_metadata *metadata,
                                          cui_bridge_data_table_interaction_v1 notice) {
    bridge_activation_evidence evidence = bridge_copy_activation_evidence(binding->frame, metadata);
    notice.source = (uint8_t)evidence.source;
    notice.flags = (uint8_t)evidence.flags;
    notice.event_index = evidence.event_index;
    cui_bridge_event_type type = notice.reason == CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1
                                     ? CUI_BRIDGE_EVENT_CLICK
                                     : CUI_BRIDGE_EVENT_CHANGE;
    bridge_enqueue_event(
        binding->app, binding->slot, binding->frame, type,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION,
                                   .notification.data_table_interaction = notice});
}

static void bridge_data_table_selection(void *user, const cui_table_selection_change *change) {
    bridge_data_table_interaction(
        user, &change->event,
        (cui_bridge_data_table_interaction_v1){
            .reason = CUI_BRIDGE_DATA_TABLE_SELECTION_V1,
            .value.selection = {.previous_row = (uint32_t)change->previous.row,
                                .row = (uint32_t)change->value.row,
                                .previous_column = (uint8_t)change->previous.column,
                                .column = (uint8_t)change->value.column,
                                .mode = (uint8_t)change->mode}});
}
_Static_assert(sizeof(cui_bridge_data_table_set_notice_v1) == 20 &&
                   _Alignof(cui_bridge_data_table_set_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "DataTable set notice preserves the V1 payload union");

static void bridge_data_table_selection_set(void *user,
                                            const cui_table_selection_set_change *change) {
    const bridge_data_table_binding *binding = user;
    cui_bridge_app *app = binding->app;
    size_t bytes =
        bridge_data_table_set_snapshot_bytes(change->previous.count, change->value.count);
    if (app->event_count == app->max_events ||
        bytes > bridge_data_table_selection_budget - app->data_table_selection_bytes) {
        app->frame_error = CUI_BRIDGE_CAPACITY;
        return;
    }
    bridge_data_table_set_snapshot *snapshot = malloc(bytes);
    if (!snapshot) {
        app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
        return;
    }
    snapshot->previous_count = (uint32_t)change->previous.count;
    snapshot->value_count = (uint32_t)change->value.count;
    const cui_table_selection_span spans[] = {change->previous, change->value};
    cui_bridge_data_table_selection_pair_v1 *out = snapshot->items;
    for (size_t span = 0; span < 2; ++span)
        for (size_t i = 0; i < spans[span].count; ++i) {
            const cui_table_selection item = spans[span].items[i];
            *out++ = (cui_bridge_data_table_selection_pair_v1){(uint32_t)item.row,
                                                               (uint32_t)item.column};
        }
    bridge_activation_evidence evidence =
        bridge_copy_activation_evidence(binding->frame, &change->event);
    const cui_bridge_data_table_set_notice_v1 notice = {
        .event_index = evidence.event_index,
        .previous_row = (uint32_t)change->previous_primary.row,
        .row = (uint32_t)change->value_primary.row,
        .previous_column = (uint8_t)change->previous_primary.column,
        .column = (uint8_t)change->value_primary.column,
        .mode = (uint8_t)change->mode,
        .source = (uint8_t)evidence.source,
        .flags = (uint8_t)evidence.flags,
    };
    app->data_table_selection_bytes += bytes;
    bridge_enqueue_event(
        app, binding->slot, binding->frame, CUI_BRIDGE_EVENT_CHANGE,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET,
                                   .notification.data_table_set = notice,
                                   .table_set = snapshot});
}

static void bridge_data_table_sort(void *user, const cui_table_sort_change *change) {
    bridge_data_table_interaction(
        user, &change->event,
        (cui_bridge_data_table_interaction_v1){
            .reason = CUI_BRIDGE_DATA_TABLE_SORT_V1,
            .value.sort = {.previous_column = (uint8_t)change->previous_column,
                           .column = (uint8_t)change->column,
                           .previous_direction = (uint8_t)change->previous,
                           .direction = (uint8_t)change->value}});
}
static void bridge_data_table_row_header(const bridge_data_table_binding *binding,
                                         const cui_component_event_metadata *metadata, uint32_t row,
                                         uint8_t reason) {
    if (!binding->row_header_capture)
        return;
    bridge_activation_evidence evidence = bridge_copy_activation_evidence(binding->frame, metadata);
    cui_bridge_data_table_row_header_notice_v1 notice = {
        .event_index = evidence.event_index,
        .row = row,
        .reason = reason,
        .source = (uint8_t)evidence.source,
        .flags = (uint8_t)evidence.flags,
    };
    cui_bridge_event_type type = reason == CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1
                                     ? CUI_BRIDGE_EVENT_CLICK
                                     : CUI_BRIDGE_EVENT_CHANGE;
    bridge_enqueue_event(
        binding->app, binding->slot, binding->frame, type,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER,
                                   .notification.data_table_row_header = notice});
}
static void bridge_data_table_activation(void *user, const cui_table_activation *activation) {
    const bridge_data_table_binding *binding = user;
    if (activation->area == CUI_TABLE_ACTION_ROW_HEADER) {
        bridge_data_table_row_header(binding, &activation->event, (uint32_t)activation->row,
                                     CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1);
    } else if (binding->interaction_capture) {
        bridge_data_table_interaction(binding, &activation->event,
                                      (cui_bridge_data_table_interaction_v1){
                                          .reason = CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1,
                                          .value.target = {.row = (uint32_t)activation->row,
                                                           .column = (uint8_t)activation->column,
                                                           .area = CUI_BRIDGE_DATA_TABLE_CELL_V1}});
    }
}
static void bridge_data_table_context(void *user, const cui_table_context_request *request) {
    const bridge_data_table_binding *binding = user;
    if (request->area == CUI_TABLE_CONTEXT_ROW_HEADER) {
        bridge_data_table_row_header(binding, &request->event, (uint32_t)request->row,
                                     CUI_BRIDGE_DATA_TABLE_ROW_HEADER_CONTEXT_V1);
        return;
    }
    if (!binding->interaction_capture)
        return;
    bridge_data_table_interaction(
        binding, &request->event,
        (cui_bridge_data_table_interaction_v1){
            .reason = CUI_BRIDGE_DATA_TABLE_CONTEXT_V1,
            .value.target = {.row = (uint32_t)request->row,
                             .column = (uint8_t)request->column,
                             .area = request->area == CUI_TABLE_CONTEXT_COLUMN_HEADER
                                         ? CUI_BRIDGE_DATA_TABLE_COLUMN_HEADER_V1
                                         : CUI_BRIDGE_DATA_TABLE_CELL_V1}});
}

static void bridge_data_table_geometry(const bridge_data_table_binding *binding,
                                       const cui_component_event_metadata *metadata,
                                       cui_bridge_data_table_geometry_v1 notice) {
    bridge_activation_evidence evidence = bridge_copy_activation_evidence(binding->frame, metadata);
    notice.source = (uint8_t)evidence.source;
    notice.flags = (uint8_t)evidence.flags;
    notice.event_index = evidence.event_index;
    bridge_enqueue_event(
        binding->app, binding->slot, binding->frame, CUI_BRIDGE_EVENT_CHANGE,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY,
                                   .notification.data_table_geometry = notice});
}

static void bridge_data_table_column_width(void *user,
                                           const cui_table_column_width_change *change) {
    bridge_data_table_geometry(user, &change->event,
                               (cui_bridge_data_table_geometry_v1){
                                   .reason = CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1,
                                   .column = (uint8_t)change->column,
                                   .value.resize = {change->previous_width, change->width}});
}

static void bridge_data_table_column_move(void *user, const cui_table_column_move_change *change) {
    bridge_data_table_geometry(
        user, &change->event,
        (cui_bridge_data_table_geometry_v1){
            .reason = CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1,
            .column = (uint8_t)change->column,
            .value.move = {(uint32_t)change->previous_index, (uint32_t)change->index}});
}

static void bridge_render_data_table(cui_bridge_app *app, uint32_t slot,
                                     cui_bridge_node_record *node) {
    bridge_data_table_owned *table = node->data_table;
    if (!table) {
        cui_text(app->ui, cui_string("No data"), app->theme.font_size, app->theme.muted);
        return;
    }
    cui_table_options options = bridge_data_table_options(node);
    uint64_t frame = table->load_more_enabled ? cui_frame_sequence(app->ui) : 0;
    if (options.disabled)
        bridge_data_table_clear_load_more(table);
    options.load_more = frame && !table->page_id && !options.disabled && !options.loading &&
                        table->row_count < table->row_capacity;
    options.load_more_threshold = table->load_more_threshold;
    bridge_data_table_content contents[CUI_BRIDGE_DATA_TABLE_MAX_CONTENT_SLOTS_V1];
    bridge_data_table_presentation presentation = {
        .app = app, .table = table, .options = options, .contents = contents};
    if (node->first_child)
        bridge_data_table_collect_content(&presentation, node);
    cui_data_table_parts_v1 parts = {0};
    const cui_bridge_node_record *footer = presentation.footer;
    if (footer) {
        parts.footer_height =
            footer->visual_height > 0 ? footer->visual_height : options.row_height;
        parts.footer_label =
            cui_string(footer->text && footer->text[0] ? footer->text : "Table summary");
        parts.render_footer = footer->first_child ? bridge_data_table_paint_footer : NULL;
    }
    const cui_data_table_parts_v1 *view = footer ? &parts : NULL;
    options.render_userdata = &presentation;
    if (presentation.custom_headers)
        options.render_header = bridge_data_table_paint_header;
    if (presentation.custom_rows)
        options.render_row_header = bridge_data_table_paint_row_heading;
    if (presentation.custom_groups)
        options.render_group_header = bridge_data_table_paint_group;
    if (presentation.custom_empty)
        options.render_empty = bridge_data_table_paint_status;
    if (presentation.custom_loading)
        options.render_loading = bridge_data_table_paint_status;
    cui_table_cell_fn paint = presentation.custom_cells ? bridge_data_table_paint_cell : NULL;
    cui_table_result result;
    const bool header_capture = options.row_header && table->row_header_event_capture;
    const bool action_capture = table->interaction_capture || header_capture;
    if (table->selection_set_capture || action_capture || table->column_event_capture) {
        bridge_data_table_binding binding = {.app = app,
                                             .slot = slot,
                                             .frame = cui_frame_sequence(app->ui),
                                             .interaction_capture = table->interaction_capture,
                                             .row_header_capture = header_capture};
        cui_table_event_handler handler = {
            .on_selection = table->interaction_capture ? bridge_data_table_selection : NULL,
            .on_sort = table->interaction_capture ? bridge_data_table_sort : NULL,
            .on_activate = action_capture ? bridge_data_table_activation : NULL,
            .on_context_request = action_capture ? bridge_data_table_context : NULL,
            .on_column_width = table->column_event_capture ? bridge_data_table_column_width : NULL,
            .on_column_move = table->column_event_capture ? bridge_data_table_column_move : NULL,
            .user = &binding,
        };
        if (options.multiple_selection) {
            size_t capacity = table->state.selection_capacity;
            cui_table_selection *scratch = table->state.selection + capacity;
            cui_table_selection_workspace workspace = {scratch, scratch + capacity, capacity};
            cui_table_set_event_handler set_handler = {
                .on_selection =
                    table->selection_set_capture ? bridge_data_table_selection_set : NULL,
                .on_sort = handler.on_sort,
                .on_activate = handler.on_activate,
                .on_context_request = handler.on_context_request,
                .on_column_width = handler.on_column_width,
                .on_column_move = handler.on_column_move,
                .user = handler.user,
            };
            result = cui_data_table_set_events_with_parts_v1(
                         app->ui, node->id, &app->theme, table->model, &table->state, options, view,
                         bridge_data_table_label, paint, &presentation, workspace, set_handler)
                         .events.control;
        } else
            result = cui_data_table_events_with_parts_v1(
                         app->ui, node->id, &app->theme, table->model, &table->state, options, view,
                         bridge_data_table_label, paint, &presentation, handler)
                         .control;
    } else {
        result = cui_data_table_with_parts_v1(app->ui, node->id, &app->theme, table->model,
                                              &table->state, options, view, bridge_data_table_label,
                                              paint, &presentation);
    }
    if (result.load_more && !table->load_more.frame) {
        table->load_more = (cui_bridge_data_table_load_more_v1){
            .frame = frame,
            .row_count = table->row_count,
            .visible_begin = (uint32_t)result.rows.begin,
            .visible_end = (uint32_t)result.rows.end,
            .last_row_key = table->row_count ? (uint32_t)table->rows[table->row_count - 1].key : 0,
            .capacity = table->row_capacity,
        };
        if (!table->load_more_staged) {
            table->load_more_staged = true;
            table->next_load_more = app->staged_table_load_more;
            app->staged_table_load_more = table;
        }
    }
    if (result.error == CUI_TABLE_CAPACITY) {
        app->frame_error = CUI_BRIDGE_CAPACITY;
    } else if (result.error != CUI_TABLE_OK) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    table->viewport_width = options.width;
    table->viewport_height = options.height;
    if (result.selection_changed || result.sort_changed) {
        node->value = table->state.row;
        node->checked = (uint32_t)table->state.column;
        if (result.selection_changed)
            bridge_data_table_change(app, slot, "selection");
        if (result.sort_changed)
            bridge_data_table_change(app, slot, "sort");
    }
}
_Static_assert(sizeof(cui_bridge_plot_activation_notice_v1) <=
                       sizeof(cui_bridge_message_scroll_notice_v1) &&
                   _Alignof(cui_bridge_plot_activation_notice_v1) <=
                       _Alignof(cui_bridge_message_scroll_notice_v1),
               "Plot activation preserves the V1 payload union");
_Static_assert(BRIDGE_PLOT_POINT_LIMIT <= UINT16_MAX, "Plot index fits the activation payload");

static cui_plot_sample bridge_plot_project_sample(const cui_plot_scale *x, const cui_plot_scale *y,
                                                  const cui_plot_sample *point) {
    cui_plot_sample mapped = {0};
    if (point->x >= x->domain_min && point->x <= x->domain_max && point->y1 >= y->domain_min &&
        point->y1 <= y->domain_max && cui_plot_map(x, point->x, &mapped.x) == CUI_PLOT_OK &&
        cui_plot_map(y, point->y1, &mapped.y1) == CUI_PLOT_OK)
        mapped.defined = true;
    return mapped;
}

static double bridge_plot_squared_distance(double x, double y, float px, float py) {
    const double dx = x - px, dy = y - py;
    return dx * dx + dy * dy;
}

static const bridge_plot_painted_point *bridge_plot_pick(const bridge_plot_picking *picking,
                                                         cui_rect bounds, float x, float y) {
    const double local_x = (double)x - bounds.x, local_y = (double)y - bounds.y;
    if (local_x < 0 || local_x >= bounds.w || local_y < 0 || local_y >= bounds.h)
        return NULL;
    const bridge_plot_painted_point *nearest = NULL;
    double distance = (double)picking->radius * picking->radius;
    for (uint16_t i = 0; i < picking->count; ++i) {
        const bridge_plot_painted_point *point = &picking->points[i];
        const double squared = bridge_plot_squared_distance(local_x, local_y, point->x, point->y);
        if (squared <= distance) {
            nearest = point;
            distance = squared;
        }
    }
    return nearest;
}

static void bridge_plot_handle_input(cui_bridge_app *app, const cui_bridge_node_record *node,
                                     const bridge_plot_picking *picking, bool navigation) {
    if ((!picking || !picking->count) && !navigation)
        return;
    cui_context *ui = app->ui;
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    if (!count || !cui_core_previous_pointer_region(ui, node->id))
        return;
    const cui_rect bounds = picking ? cui_bounds(ui, node->id) : (cui_rect){0};
    bridge_plot_viewport_owned *owned = node->plot_viewport;
    bool queue_ready = true;
    for (size_t i = 0; i < count; ++i) {
        if (cui_event_consumed(ui, i))
            continue;
        const cui_event *event = &events[i];
        if (navigation && bridge_datum_navigation_key(ui, node->id, node->plot_count,
                                                      &owned->point_index, event, i))
            continue;
        if (!queue_ready)
            continue;
        cui_activation_snapshot input;
        uint8_t source = bridge_datum_activation_source(ui, node->id, event, i, picking != NULL,
                                                        navigation, &input);
        if (!source)
            continue;
        cui_bridge_plot_activation_notice_v1 notice = {
            .source = source,
            .flags = CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1,
        };
        if (source == CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1) {
            const bridge_plot_painted_point *point =
                bridge_plot_pick(picking, bounds, input.release.x, input.release.y);
            if (!point || point != bridge_plot_pick(picking, bounds, input.press.x, input.press.y))
                continue;
            notice.x = point->value.x;
            notice.y = point->value.y;
            notice.point_index = point->index;
            notice.pointer_type = bridge_activation_pointer_type(input.release.type);
        } else {
            const cui_plot_sample *point = &node->plot_samples[owned->point_index];
            notice.x = point->x;
            notice.y = point->y1;
            notice.point_index = (uint16_t)owned->point_index;
        }
        if (i <= UINT16_MAX) {
            notice.event_index = (uint16_t)i;
            notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        }
        queue_ready = bridge_enqueue_click(app, node->own_slot, input.frame_sequence,
                                           (cui_bridge_event_payload){
                                               .payload_kind = CUI_BRIDGE_PAYLOAD_PLOT_ACTIVATION,
                                               .notification.plot_activation = notice}) != NULL;
    }
}

typedef struct {
    double value;
    float position;
    const char *label;
} bridge_plot_tick;

typedef struct {
    bridge_plot_tick values[CUI_BRIDGE_PLOT_MAX_AXIS_TICKS_V1];
    size_t count;
} bridge_plot_ticks;

static void bridge_plot_read_ticks(const cui_plot_scale *scale, float length, float spacing,
                                   uint32_t flags, uint32_t desired,
                                   const bridge_plot_owned_ticks *authored,
                                   bridge_plot_ticks *ticks) {
    if (!(flags & (CUI_BRIDGE_PLOT_AXIS_GRID_V1 | CUI_BRIDGE_PLOT_AXIS_LABELS_V1)))
        return;
    if (authored) {
        for (uint32_t i = 0; i < authored->count; i++) {
            const bridge_plot_owned_tick *tick = &authored->items[i];
            double position;
            if (tick->value >= scale->domain_min && tick->value <= scale->domain_max &&
                cui_plot_map(scale, tick->value, &position) == CUI_PLOT_OK) {
                ticks->values[ticks->count++] = (bridge_plot_tick){
                    tick->value, (float)position, tick->numeric_label ? NULL : tick->label};
            }
        }
        return;
    }
    if (!desired)
        desired = (uint32_t)fminf(BRIDGE_PLOT_AXIS_TICKS, fmaxf(2, 1 + length / spacing));
    cui_plot_numeric_tick generated[BRIDGE_PLOT_AXIS_TICKS + 2];
    size_t count;
    if (cui_plot_axis_ticks(scale, desired, generated, BRIDGE_PLOT_AXIS_TICKS + 2, &count) ==
        CUI_PLOT_OK)
        for (size_t i = 0; i < count; i++)
            ticks->values[ticks->count++] =
                (bridge_plot_tick){generated[i].value, generated[i].label.tick, NULL};
}

static void bridge_plot_stroke(cui_context *ui, cui_id id, cui_rect rect, cui_color color) {
    cui_begin_absolute_box(ui, id, (cui_box){.background = color}, rect);
    cui_end_box(ui);
}

static void bridge_plot_grid(cui_context *ui, cui_id id, cui_size size, bool from_x,
                             const bridge_plot_ticks *ticks, cui_color color) {
    for (size_t i = 0; i < ticks->count; ++i) {
        float pixel = ticks->values[i].position - .5f;
        cui_rect rect =
            from_x ? (cui_rect){pixel, 0, 1, size.height} : (cui_rect){0, pixel, size.width, 1};
        bridge_plot_stroke(ui, id ^ (i + 1), rect, color);
    }
}

static void bridge_plot_labels(cui_context *ui, cui_id id, cui_size total, cui_rect area,
                               bool horizontal, bool opposite, float font,
                               const bridge_plot_ticks *ticks, cui_color color) {
    bool reverse =
        ticks->count > 1 && ticks->values[0].position > ticks->values[ticks->count - 1].position;
    float cursor = 0;
    for (size_t i = 0; i < ticks->count; ++i) {
        size_t index = reverse ? ticks->count - 1 - i : i;
        const bridge_plot_tick *tick = &ticks->values[index];
        char number[32];
        const char *content = tick->label;
        if (!content) {
            int count = snprintf(number, sizeof number, "%.7g", tick->value);
            if (count <= 0 || count >= (int)sizeof number)
                continue;
            content = number;
        }
        if (!content[0])
            continue;
        cui_str label = cui_string(content);
        cui_size text = cui_measure_text(ui, label, font);
        if (!(text.width > 0 && text.height > 0 && text.width <= total.width &&
              text.height <= total.height))
            continue;
        float x, y;
        if (horizontal) {
            float centered = area.x + tick->position - text.width / 2;
            x = fminf(total.width - text.width, fmaxf(0, centered));
            y = opposite ? area.y - text.height - 4 : area.y + area.h + 4;
        } else {
            float centered = area.y + tick->position - text.height / 2;
            x = opposite ? area.x + area.w + 4 : area.x - text.width - 4;
            y = fminf(total.height - text.height, fmaxf(0, centered));
        }
        float start = horizontal ? x : y;
        if (start < cursor || x < 0 || y < 0 || x + text.width > total.width ||
            y + text.height > total.height)
            continue;
        cursor = start + (horizontal ? text.width : text.height) + 4;
        cui_begin_absolute_box(ui, id ^ (index + 1), (cui_box){0},
                               (cui_rect){x, y, text.width, text.height});
        cui_text_line(ui, label, font, color, text.height, (cui_text_style){0});
        cui_end_box(ui);
    }
}

static void bridge_plot_axes_paint(cui_bridge_app *app, cui_id id, cui_size total, cui_rect area,
                                   const cui_bridge_plot_axes_v1 *axes, const bridge_plot_ticks *x,
                                   const bridge_plot_ticks *y) {
    cui_color line = axes->custom_colors ? axes->line : app->theme.border;
    cui_color label = axes->custom_colors ? axes->label : app->theme.muted;
    float font = axes->label_size ? axes->label_size : 12;
    if (axes->x_flags & CUI_BRIDGE_PLOT_AXIS_LINE_V1) {
        float baseline = axes->x_at_top ? area.y : area.y + area.h;
        bridge_plot_stroke(app->ui, id ^ UINT64_C(0x49bcf20ab4bc0100),
                           (cui_rect){area.x, baseline - .5f, area.w, 1}, line);
    }
    if (axes->y_flags & CUI_BRIDGE_PLOT_AXIS_LINE_V1) {
        float baseline = axes->y_at_right ? area.x + area.w : area.x;
        bridge_plot_stroke(app->ui, id ^ UINT64_C(0x6cdf3dcafffc0100),
                           (cui_rect){baseline - .5f, area.y, 1, area.h}, line);
    }
    if (axes->x_flags & CUI_BRIDGE_PLOT_AXIS_LABELS_V1)
        bridge_plot_labels(app->ui, id ^ UINT64_C(0x167d231bfa1b0100), total, area, true,
                           axes->x_at_top, font, x, label);
    if (axes->y_flags & CUI_BRIDGE_PLOT_AXIS_LABELS_V1)
        bridge_plot_labels(app->ui, id ^ UINT64_C(0xc03826f67cb70100), total, area, false,
                           axes->y_at_right, font, y, label);
}

static void bridge_plot_describe_point(cui_bridge_app *app, const cui_bridge_node_record *node,
                                       cui_size size, const cui_plot_sample *projected,
                                       cui_semantic_details details) {
    cui_context *ui = app->ui;
    const uint32_t index = node->plot_viewport->point_index;
    const cui_plot_sample *sample = &node->plot_samples[index];
    char description[112];
    snprintf(description, sizeof description, "Point %u of %u, X %.9g, Y %.9g%s",
             (unsigned)(index + 1), (unsigned)node->plot_count, sample->x, sample->y1,
             projected->defined ? "" : ", outside view");
    details.description = cui_string(description);
    cui_set_semantic_details(ui, node->id, details);
    if (cui_focused(ui) != node->id)
        return;

    cui_begin_absolute_box(ui, node->id ^ UINT64_C(0x69242d57754d3301),
                           (cui_box){.border = app->theme.focus, .border_width = 2},
                           (cui_rect){0, 0, size.width, size.height});
    cui_end_box(ui);
    if (projected->defined) {
        cui_begin_absolute_box(
            ui, node->id ^ UINT64_C(0x69242d57754d3302),
            (cui_box){.border = app->theme.focus, .border_width = 2, .radius = 6},
            (cui_rect){(float)projected->x - 6, (float)projected->y1 - 6, 12, 12});
        cui_end_box(ui);
    }

    if (size.width < 36 || size.height < 30)
        return;
    char readout[sizeof description + 3];
    size_t required;
    const float font = 12;
    if (cui_plot_truncate_text(ui, details.description, font, size.width - 24, readout,
                               sizeof readout, &required) != CUI_PLOT_OK)
        return;
    cui_str text = cui_string(readout);
    cui_size measured = cui_measure_text(ui, text, font);
    const float height = measured.height + 8;
    const float width = measured.width + 12;
    if (height > size.height - 12 || width > size.width - 12)
        return;
    float y = projected->defined && projected->y1 < size.height / 2 ? size.height - height - 6 : 6;
    cui_begin_absolute_box(ui, node->id ^ UINT64_C(0x69242d57754d3303),
                           (cui_box){.background = app->theme.background,
                                     .radius = 4,
                                     .custom_padding = true,
                                     .padding_edges = {6, 6, 4, 4}},
                           (cui_rect){6, y, width, height});
    cui_text_line(ui, text, font, app->theme.text, measured.height, (cui_text_style){0});
    cui_end_box(ui);
}

typedef struct {
    const cui_plot_sample *points; /* Owned by the node throughout the step. */
    uint32_t count;
    cui_plot_scale x, y;
    float radius;
    cui_color background, border, text, marker;
} bridge_plot_hover_paint;

static bool bridge_plot_hover_badge(cui_prepaint_writer *writer, const bridge_plot_hover_paint *p,
                                    cui_rect clip, const cui_plot_sample *point, float x, float y) {
    char label[64];
    snprintf(label, sizeof label, "X %.7g  Y %.7g", point->x, point->y1);
    cui_str text = cui_string(label);
    const float font = 12, horizontal = 6, vertical = 4;
    cui_size measured = cui_prepaint_measure(writer, text, font, (cui_text_style){0});
    float width = measured.width + 2 * horizontal, height = measured.height + 2 * vertical;
    if (width > clip.w || height > clip.h)
        return true;
    float left = fmaxf(clip.x, fminf(x - width / 2, clip.x + clip.w - width));
    float top = y - height - 8;
    if (top < clip.y)
        top = y + 8;
    top = fmaxf(clip.y, fminf(top, clip.y + clip.h - height));
    cui_rect badge = {left, top, width, height};
    const cui_draw_command fill = {
        .type = CUI_DRAW_RECT, .bounds = badge, .color = p->background, .radius = 4};
    const cui_draw_command border = {
        .type = CUI_DRAW_BORDER, .bounds = badge, .color = p->border, .radius = 4, .stroke = 1};
    const cui_draw_command caption = {
        .type = CUI_DRAW_TEXT,
        .bounds = {left + horizontal, top + vertical, measured.width, measured.height},
        .color = p->text,
        .font_size = font,
        .text = text};
    return cui_prepaint_emit(writer, &fill, false) && cui_prepaint_emit(writer, &border, false) &&
           cui_prepaint_emit(writer, &caption, false);
}

static bool bridge_plot_prepaint_hover(const cui_prepaint_info *info, const void *data,
                                       cui_prepaint_writer *writer) {
    if (!info->pointer_visible || info->capture)
        return true;
    const bridge_plot_hover_paint *p = data;
    const cui_rect clip = info->visible_bounds;
    const double x = (double)info->pointer_x - info->bounds.x;
    const double y = (double)info->pointer_y - info->bounds.y;
    double distance = (double)p->radius * p->radius;
    const cui_plot_sample *nearest = NULL;
    float nearest_x = 0, nearest_y = 0;
    for (uint32_t i = 0; i < p->count; ++i) {
        const cui_plot_sample *point = &p->points[i];
        cui_plot_sample mapped = bridge_plot_project_sample(&p->x, &p->y, point);
        if (!mapped.defined)
            continue;
        const float px = info->bounds.x + (float)mapped.x;
        const float py = info->bounds.y + (float)mapped.y1;
        if (px < clip.x || px > clip.x + clip.w || py < clip.y || py > clip.y + clip.h)
            continue;
        double squared = bridge_plot_squared_distance(x, y, (float)mapped.x, (float)mapped.y1);
        if (squared <= distance) {
            nearest = point;
            nearest_x = px;
            nearest_y = py;
            distance = squared;
        }
    }
    if (!nearest)
        return true;
    const cui_draw_command ring = {.type = CUI_DRAW_BORDER,
                                   .bounds = {nearest_x - 6, nearest_y - 6, 12, 12},
                                   .color = p->marker,
                                   .radius = 6,
                                   .stroke = 2};
    return cui_prepaint_emit(writer, &ring, false) &&
           bridge_plot_hover_badge(writer, p, clip, nearest, nearest_x, nearest_y);
}

static bool bridge_plot_submit_hover(cui_bridge_app *app, const cui_bridge_node_record *node,
                                     const cui_plot_viewport *viewport, cui_size size) {
    cui_pointer_type pointer;
    if (!node->plot_viewport->hover_radius || !node->plot_count ||
        !cui_pointer_source(app->ui, &pointer) || pointer == CUI_POINTER_TOUCH)
        return true;
    const bridge_plot_hover_paint paint = {.points = node->plot_samples,
                                           .count = node->plot_count,
                                           .x = viewport->x,
                                           .y = viewport->y,
                                           .radius = node->plot_viewport->hover_radius,
                                           .background = app->theme.background,
                                           .border = app->theme.border,
                                           .text = app->theme.text,
                                           .marker = app->theme.focus};
    cui_begin_absolute_box(app->ui, node->id ^ UINT64_C(0x286b83f1496f9401), (cui_box){0},
                           (cui_rect){0, 0, size.width, size.height});
    bool registered =
        cui_set_prepaint(app->ui, (cui_prepaint_options){.callback = bridge_plot_prepaint_hover,
                                                         .payload = &paint,
                                                         .payload_bytes = sizeof paint,
                                                         .command_budget = 6,
                                                         .hover_hitbox = true});
    cui_end_box(app->ui);
    return registered;
}

static cui_plot_result bridge_render_plot_viewport(cui_bridge_app *app,
                                                   cui_bridge_node_record *node, cui_size total,
                                                   cui_plot_dot_options dots) {
    bridge_plot_viewport_owned *owned = node->plot_viewport;
    cui_plot_viewport viewport = owned->viewport;
    cui_plot_viewport_options navigation = owned->navigation;
    const uint64_t frame = cui_frame_sequence(app->ui);
    navigation.disabled |= node->disabled || !frame;
    navigation.enabled &=
        navigation.pan_x || navigation.pan_y || navigation.zoom_x || navigation.zoom_y;
    bool active = navigation.enabled && !navigation.disabled;
    uint64_t previous = frame == 1 ? UINT64_MAX : frame - 1;
    if (active && owned->input_frame == previous && previous == app->last_paint_frame) {
        /* Events target the last presentation, even if this step changes size. */
        bridge_plot_ranges(&viewport, owned->painted_extent);
        (void)cui_plot_viewport_reduce_with_touch_policy(app->ui, node->id, &viewport, navigation,
                                                         owned->touch_policy);
    } else
        viewport.dragging = false;

    const cui_bridge_plot_axes_v1 *axes = &owned->axes;
    bool shell = axes->x_flags || axes->y_flags;
    cui_rect area = bridge_plot_area(total, axes);
    cui_size size = {area.w, area.h};
    bridge_plot_ranges(&viewport, size);
    bridge_plot_ticks x = {0}, y = {0};
    if (shell) {
        bridge_plot_read_ticks(&viewport.x, size.width, 60, axes->x_flags, axes->x_ticks,
                               owned->authored_ticks[CUI_BRIDGE_PLOT_X_AXIS_V1], &x);
        bridge_plot_read_ticks(&viewport.y, size.height, 32, axes->y_flags, axes->y_ticks,
                               owned->authored_ticks[CUI_BRIDGE_PLOT_Y_AXIS_V1], &y);
    }
    cui_box plot_box = {.width = size.width,
                        .height = size.height,
                        .fixed_width = true,
                        .fixed_height = true,
                        .clip = true,
                        .background = app->theme.surface};
    if (shell) {
        cui_begin_box(app->ui, bridge_plot_shell_id(node->id),
                      (cui_box){.width = total.width,
                                .height = total.height,
                                .fixed_width = true,
                                .fixed_height = true,
                                .clip = true});
        cui_begin_absolute_box(app->ui, node->id, plot_box, area);
    } else {
        cui_begin_box(app->ui, node->id, plot_box);
    }
    cui_str name = cui_string(node->text[0] ? node->text : node->key);
    (void)cui_interact(app->ui, node->id, CUI_ROLE_IMAGE, name, node->disabled, false, 0);
    bridge_plot_picking *picking = frame && !node->disabled ? owned->picking : NULL;
    bool browsing = frame && !node->disabled && owned->point_navigation && node->plot_count;
    cui_semantic_details details = {.no_focus = !browsing,
                                    .focusable = browsing,
                                    .no_pointer_focus = browsing,
                                    .pointer_activatable = browsing || picking != NULL};
    cui_set_semantic_details(app->ui, node->id, details);
    if (previous == app->last_paint_frame)
        bridge_plot_handle_input(app, node, picking && picking->frame == previous ? picking : NULL,
                                 browsing && owned->point_frame == previous);
    if (picking)
        picking->count = 0;

    cui_color grid = axes->custom_colors ? axes->grid : app->theme.border;
    if (!axes->custom_colors)
        grid.a /= 2;
    if (axes->x_flags & CUI_BRIDGE_PLOT_AXIS_GRID_V1)
        bridge_plot_grid(app->ui, node->id ^ UINT64_C(0xa71f4567a56b0100), size, true, &x, grid);
    if (axes->y_flags & CUI_BRIDGE_PLOT_AXIS_GRID_V1)
        bridge_plot_grid(app->ui, node->id ^ UINT64_C(0x3845a6cd56f30100), size, false, &y, grid);
    cui_plot_sample projected[BRIDGE_PLOT_POINT_LIMIT];
    for (uint32_t i = 0; i < node->plot_count; ++i) {
        const cui_plot_sample *point = &node->plot_samples[i];
        projected[i] = bridge_plot_project_sample(&viewport.x, &viewport.y, point);
        if (picking && projected[i].defined)
            picking->points[picking->count++] = (bridge_plot_painted_point){
                {point->x, point->y1}, (float)projected[i].x, (float)projected[i].y1, (uint16_t)i};
    }
    cui_plot_result result = cui_plot_dots(app->ui, node->id ^ UINT64_C(0xff298dc6dc89f977),
                                           &app->theme, size, projected, node->plot_count, dots);
    if (browsing)
        bridge_plot_describe_point(app, node, size, &projected[owned->point_index], details);
    if (result == CUI_PLOT_OK && frame && !node->disabled &&
        !bridge_plot_submit_hover(app, node, &viewport, size))
        result =
            cui_last_error(app->ui) == CUI_ERROR_CAPACITY ? CUI_PLOT_CAPACITY : CUI_PLOT_INVALID;
    cui_end_box(app->ui);
    if (shell) {
        bridge_plot_axes_paint(app, node->id, total, area, axes, &x, &y);
        cui_end_box(app->ui);
    }
    if (frame) {
        owned->viewport = viewport;
        owned->painted_extent = size;
        owned->bounds_frame = result == CUI_PLOT_OK ? frame : 0;
        owned->point_frame = browsing && result == CUI_PLOT_OK ? frame : 0;
        owned->input_frame = 0;
        if (picking)
            picking->frame = result == CUI_PLOT_OK ? frame : 0;
        if (active && result == CUI_PLOT_OK &&
            cui_plot_viewport_bind(app->ui, node->id, &viewport, navigation))
            owned->input_frame = frame;
    }
    return result;
}

static void bridge_render_plot(cui_bridge_app *app, cui_bridge_node_record *node) {
    if (!node->plot_count && !node->plot_viewport) {
        cui_text(app->ui, cui_string("No points"), app->theme.font_size, app->theme.muted);
        return;
    }
    cui_size size = bridge_plot_extent(node);
    cui_plot_dot_options options = cui_plot_dot_defaults();
    options.size = 6;
    cui_plot_result result = node->plot_viewport
                                 ? bridge_render_plot_viewport(app, node, size, options)
                                 : cui_plot_dots(app->ui, node->id, &app->theme, size,
                                                 node->plot_samples, node->plot_count, options);
    if (result != CUI_PLOT_OK)
        app->frame_error =
            result == CUI_PLOT_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_CORE_ERROR;
}
_Static_assert(sizeof(cui_bridge_command_notice_v1) <= sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_command_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Command must preserve the V1 payload union");
_Static_assert(sizeof(cui_bridge_command_cancel_notice_v1) == 8 &&
                   _Alignof(cui_bridge_command_cancel_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Command cancel must preserve the V1 payload union");
_Static_assert(offsetof(cui_bridge_command_action_notice_v1, event_index) == 16 &&
                   sizeof(cui_bridge_command_action_notice_v1) <=
                       sizeof(cui_bridge_message_scroll_notice_v1) &&
                   _Alignof(cui_bridge_command_action_notice_v1) <=
                       _Alignof(cui_bridge_message_scroll_notice_v1),
               "Command action must preserve the V1 payload union");
_Static_assert((unsigned)CUI_COMPONENT_EVENT_SOURCE_PROGRAMMATIC ==
                   CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1,
               "Command must project the programmatic source");
typedef struct {
    cui_bridge_node_record *node;
    cui_bridge_event_payload *enqueued;
    cui_component_event_metadata query;
} bridge_command_binding;

static void bridge_command_evidence(cui_bridge_command_notice_v1 *notice, uint64_t frame,
                                    const cui_component_event_metadata *event) {
    if (event->flags & CUI_COMPONENT_EVENT_HAS_SOURCE) {
        notice->source = (uint16_t)event->source;
        notice->flags |= CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    }
    if ((event->flags & CUI_COMPONENT_EVENT_HAS_INDEX) && event->frame_sequence == frame &&
        event->event_index <= UINT32_MAX) {
        notice->event_index = (uint32_t)event->event_index;
        notice->flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
    }
}
static cui_bridge_event_payload *bridge_command_change(cui_bridge_node_record *node,
                                                       uint32_t reason) {
    cui_bridge_app *app = node->owner;
    cui_bridge_event_payload *payload =
        bridge_change_at(app, node->own_slot, cui_frame_sequence(app->ui), 0, NULL);
    if (payload) {
        payload->payload_kind = CUI_BRIDGE_PAYLOAD_COMMAND;
        payload->notification.command =
            (cui_bridge_command_notice_v1){.reason = reason, .related = payload->selected};
    }
    return payload;
}
static cui_bridge_node bridge_command_item(const cui_bridge_node_record *node,
                                           cui_command_index index) {
    size_t action = index.row;
    if (node->command_groups) {
        const bridge_command_groups *groups = node->command_groups;
        for (action = 0; action < groups->action_count; action++)
            if (cui_command_index_equal(groups->paths[action], index))
                break;
        if (action == groups->action_count)
            return (cui_bridge_node){0};
    } else if (index.section || action >= BRIDGE_GROUP_MAX_ITEMS)
        return (cui_bridge_node){0};
    uint32_t slot = node->command_slots[action];
    if (!bridge_is_selected_item(node->owner, node, slot))
        return (cui_bridge_node){0};
    return (cui_bridge_node){slot, node->owner->nodes[slot].generation};
}
static void bridge_command_select(cui_command_index index, void *user) {
    bridge_command_binding *binding = user;
    cui_bridge_node_record *node = binding->node;
    binding->enqueued = NULL;
    cui_bridge_node item = bridge_command_item(node, index);
    if (!item.slot)
        return;
    node->value = item.slot;
    binding->enqueued = bridge_command_change(node, CUI_BRIDGE_COMMAND_SELECTION_V1);
}
static void bridge_command_confirm(cui_command_index index, void *user) {
    bridge_command_binding *binding = user;
    cui_bridge_node_record *node = binding->node;
    binding->enqueued = NULL;
    cui_bridge_node item = bridge_command_item(node, index);
    if (item.slot) {
        const cui_bridge_command_notice_v1 command = {.related = {node->own_slot, node->generation},
                                                      .reason = CUI_BRIDGE_COMMAND_ACTIVATE_V1};
        const uint64_t action = node->owner->nodes[item.slot].command_action;
        cui_bridge_event_payload payload = {.payload_kind = CUI_BRIDGE_PAYLOAD_COMMAND};
        if (action) {
            payload.payload_kind = CUI_BRIDGE_PAYLOAD_COMMAND_ACTION;
            payload.notification.command_action =
                (cui_bridge_command_action_notice_v1){.related = command.related, .action = action};
        } else
            payload.notification.command = command;
        binding->enqueued = bridge_enqueue_click(node->owner, item.slot,
                                                 cui_frame_sequence(node->owner->ui), payload);
    }
}
static void bridge_command_query(cui_str query, void *user) {
    (void)query;
    bridge_command_binding *binding = user;
    cui_bridge_node_record *node = binding->node;
    cui_bridge_event_payload *payload = bridge_command_change(node, CUI_BRIDGE_COMMAND_QUERY_V1);
    if (payload) {
        /* A query can remove the selection without a select hook. The old
         * snapshot still carries the last bridge value until submission ends. */
        cui_command_index selected;
        payload->notification.command.related =
            cui_command_selected(&node->command_state, &selected)
                ? bridge_command_item(node, selected)
                : (cui_bridge_node){0};
        bridge_command_evidence(&payload->notification.command, cui_frame_sequence(node->owner->ui),
                                &binding->query);
    }
    binding->query = (cui_component_event_metadata){0};
}
static void bridge_command_observe_query(void *user, const cui_command_query_change *query) {
    bridge_command_binding *binding = user;
    binding->query = query->event;
}
/* Selection and confirmation observers immediately follow their legacy hooks.
 * Only the record successfully enqueued by that hook is eligible. */
static void bridge_command_annotate(bridge_command_binding *binding,
                                    const cui_component_event_metadata *event) {
    if (binding->enqueued) {
        cui_bridge_event_payload *payload = binding->enqueued;
        const uint64_t frame = cui_frame_sequence(binding->node->owner->ui);
        if (payload->payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND_ACTION) {
            cui_bridge_command_notice_v1 evidence = {0};
            bridge_command_evidence(&evidence, frame, event);
            cui_bridge_command_action_notice_v1 *action = &payload->notification.command_action;
            action->source = (uint8_t)evidence.source;
            action->flags = (uint8_t)evidence.flags;
            if (evidence.event_index <= UINT16_MAX)
                action->event_index = (uint16_t)evidence.event_index;
            else
                action->flags &= (uint8_t)~CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        } else
            bridge_command_evidence(&payload->notification.command, frame, event);
    }
    binding->enqueued = NULL;
}
static void bridge_command_observe_selection(void *user,
                                             const cui_command_selection_change *change) {
    bridge_command_annotate(user, &change->event);
}
static void bridge_command_observe_activation(void *user, const cui_command_activation *action) {
    bridge_command_annotate(user, &action->event);
}

static void bridge_command_observe_cancel(void *user, const cui_command_cancel_request *request) {
    const bridge_command_binding *binding = user;
    const cui_bridge_node_record *node = binding->node;
    cui_bridge_app *app = node->owner;
    uint64_t frame = cui_frame_sequence(app->ui);
    cui_bridge_command_notice_v1 evidence = {0};
    bridge_command_evidence(&evidence, frame, &request->event);
    (void)bridge_enqueue_event(
        app, node->own_slot, frame, CUI_BRIDGE_EVENT_REQUEST,
        (cui_bridge_event_payload){
            .payload_kind = CUI_BRIDGE_PAYLOAD_COMMAND_CANCEL,
            .notification.command_cancel = {.event_index = evidence.event_index,
                                            .source = evidence.source,
                                            .flags = evidence.flags}});
}

static float bridge_command_item_content_height(const cui_bridge_node_record *slot, float density) {
    return slot->visual_height > 0 ? slot->visual_height : 20 * density;
}

static float bridge_measure_command_item(float width, float font, void *user) {
    (void)width;
    const cui_bridge_node_record *slot = user;
    float density = font / 14;
    return bridge_command_item_content_height(slot, density) + 12 * density;
}

static void bridge_render_command_item(cui_context *ui, const cui_theme *theme,
                                       const cui_command_state *state, void *user) {
    (void)ui;
    cui_bridge_node_record *slot = user;
    const cui_bridge_app *app = slot->owner;
    const cui_bridge_node_record *item = &app->nodes[slot->parent];
    const cui_bridge_node_record *parent = &app->nodes[item->parent];
    bool disabled = item->disabled || (parent->command_group && parent->disabled);
    const cui_command_item *selected =
        state->selected < state->row_count ? state->rows[state->selected].item : NULL;
    cui_color color = disabled                                     ? theme->muted
                      : selected && selected->content_user == slot ? theme->accent_foreground
                                                                   : theme->popover_foreground;
    bridge_render_passive_item_content(
        slot, bridge_command_item_content_height(slot, theme->font_size / 16), color);
}

static cui_command_item bridge_command_describe(cui_bridge_node_record *node, uint32_t slot,
                                                size_t action, cui_command_index path,
                                                bool group_disabled) {
    cui_bridge_node_record *item = &node->owner->nodes[slot];
    node->command_slots[action] = slot;
    node->command_keywords[action] = cui_string(item->detail);
    if (node->command_groups)
        node->command_groups->paths[action] = path;
    cui_bridge_node_record *content =
        item->item_content ? &node->owner->nodes[item->item_content] : NULL;
    return (cui_command_item){.label = cui_string(item->text),
                              .disabled = group_disabled || item->disabled,
                              .keywords = &node->command_keywords[action],
                              .keyword_count = item->detail[0] ? 1 : 0,
                              .action_user = item,
                              .content = content ? bridge_render_command_item : NULL,
                              .content_user = content,
                              .measure = content ? bridge_measure_command_item : NULL};
}

static size_t bridge_command_entries(cui_bridge_app *app, cui_bridge_node_record *node) {
    bridge_command_groups *groups = node->command_groups;
    size_t section = 0;
    if (groups)
        for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
            if (!app->nodes[child].command_group) {
                section = 1;
                break;
            }
    size_t count = 0, direct = 0, action = 0;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        const cui_bridge_node_record *item = &app->nodes[child];
        cui_command_entry *entry = &node->command_entries[count++];
        if (item->command_group) {
            size_t used = 0;
            cui_command_item *children = groups->items + action;
            for (uint32_t slot = item->first_child; slot; slot = app->nodes[slot].next_sibling) {
                children[used] = bridge_command_describe(
                    node, slot, action++, (cui_command_index){section, used}, item->disabled);
                used++;
            }
            *entry =
                (cui_command_entry){.kind = CUI_COMMAND_GROUP,
                                    .heading = cui_string(item->text[0] ? item->text : item->key),
                                    .items = children,
                                    .item_count = used};
            section++;
        } else
            *entry = (cui_command_entry){
                .kind = CUI_COMMAND_ITEM,
                .item = bridge_command_describe(node, child, action++,
                                                (cui_command_index){0, direct++}, false)};
    }
    if (groups) {
        groups->action_count = action;
        cui_command_state *state = &node->command_state;
        if (cui_command_selected(state, NULL)) {
            /* Preserve the old model's highlight by handle as the rebuilt
             * model's paths shift. Other old rows are replaced by rebuild. */
            for (size_t i = 0; i < action; ++i)
                if ((uint32_t)node->value == node->command_slots[i]) {
                    state->rows[state->selected].index = groups->paths[i];
                    return count;
                }
            state->selected = SIZE_MAX;
        }
    }
    return count;
}

static cui_id bridge_command_row_identity(const cui_command_item *item) {
    const cui_bridge_node_record *action = item->action_user;
    return action->id;
}
static bool bridge_command_row_binding(const cui_command_item *item, cui_kbd_stroke *stroke,
                                       cui_kbd_options *options) {
    const cui_bridge_node_record *node = item->action_user;
    const bridge_kbd_owned *kbd = node->kbd;
    if (!kbd)
        return false;
    *stroke = (cui_kbd_stroke){.modifiers = kbd->modifiers, .key = {kbd->text, kbd->key_bytes}};
    options->mac_symbols = (kbd->flags & CUI_BRIDGE_KBD_MAC_SYMBOLS_V1) != 0;
    return true;
}

static void bridge_render_command_content(cui_context *ui, const cui_theme *theme,
                                          const cui_command_state *state, void *user) {
    (void)theme;
    (void)state;
    const cui_bridge_node_record *slot = user;
    /* Escape is addressed to the innermost focus scope by Core. */
    if (!cui_begin_focus_scope(ui, slot->id, false)) {
        slot->owner->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    bridge_render_node(slot->owner, slot->own_slot);
    cui_end_focus_scope(ui);
}

static void bridge_render_command(cui_bridge_app *app, cui_bridge_node_record *node) {
    size_t count = bridge_command_entries(app, node);
    cui_command_options options = cui_command_default();
    options.width = node->visual_width != 0 ? node->visual_width : 380;
    options.max_height = node->visual_height > 0 ? node->visual_height : 300;
    options.disabled = node->disabled;
    options.label = cui_string(node->key);
    options.on_select = bridge_command_select;
    options.on_confirm = bridge_command_confirm;
    options.on_query = bridge_command_query;
    uint32_t header = node->command_content_slots[CUI_BRIDGE_COMMAND_HEADER_V1 - 1];
    uint32_t footer = node->command_content_slots[CUI_BRIDGE_COMMAND_FOOTER_V1 - 1];
    uint32_t empty = node->command_content_slots[CUI_BRIDGE_COMMAND_EMPTY_V1 - 1];
    if (header) {
        options.header = bridge_render_command_content;
        options.header_user = &app->nodes[header];
    }
    if (footer) {
        options.footer = bridge_render_command_content;
        options.footer_user = &app->nodes[footer];
    }
    if (empty) {
        options.empty = bridge_render_command_content;
        options.empty_user = &app->nodes[empty];
    }
    bridge_command_binding binding = {.node = node};
    options.user = &binding;
    cui_command_event_handler handler = {
        .on_selection = bridge_command_observe_selection,
        .on_query = bridge_command_observe_query,
        .on_activate = bridge_command_observe_activation,
        .on_cancel = node->command_cancel_requests ? bridge_command_observe_cancel : NULL,
        .user = &binding};
    const cui_theme *theme = &app->theme;
    cui_theme scoped;
    if (node->scrollbar_style) {
        scoped = *theme;
        scoped.scrollbar = *node->scrollbar_style;
        theme = &scoped;
    }
    if (!cui_command_events_private_render(
             app->ui, node->id, theme, &node->command_state, node->command_entries, count, options,
             handler, node->command_groups ? bridge_command_row_identity : NULL,
             bridge_command_row_binding, header || footer || empty)
             .control)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
    cui_command_index selected;
    if (cui_command_selected(&node->command_state, &selected))
        node->value = bridge_command_item(node, selected).slot;
    else
        node->value = 0;
}
typedef struct {
    cui_bridge_app *app;
    size_t count;
    uint32_t slots[BRIDGE_VIRTUAL_CAPACITY];
} bridge_virtual_binding;
static void bridge_virtual_item(cui_context *ui, const cui_theme *theme, void *user, size_t index,
                                uint64_t key, cui_id item, cui_size size) {
    (void)key;
    (void)item;
    (void)size;
    bridge_virtual_binding *binding = user;
    if (index >= binding->count)
        return;
    cui_bridge_node_record *node = &binding->app->nodes[binding->slots[index]];
    cui_text(ui, cui_string(node->text), theme->font_size, theme->text);
    for (uint32_t child = node->first_child; child; child = binding->app->nodes[child].next_sibling)
        bridge_render_node(binding->app, child);
}

static bool bridge_virtual_contains(const uint64_t *keys, size_t count, uint64_t key) {
    for (size_t i = 0; i < count; ++i)
        if (keys[i] == key)
            return true;
    return false;
}

static cui_virtual_anchor bridge_virtual_anchor(const cui_virtual_list *model, float offset,
                                                const uint64_t *keys, size_t count) {
    cui_virtual_anchor anchor = cui_virtual_capture_anchor(model, offset);
    if (!anchor.valid || bridge_virtual_contains(keys, count, anchor.key))
        return anchor;
    /* Choose a surviving neighbor in the old order, even across a batch of
     * additions, removals and reorderings. Start that neighbor at its edge. */
    size_t old_count = cui_virtual_count(model);
    uint64_t key;
    for (size_t i = anchor.fallback_index + 1; i < old_count; ++i)
        if (cui_virtual_key(model, i, &key) && bridge_virtual_contains(keys, count, key))
            return (cui_virtual_anchor){.key = key, .valid = true};
    for (size_t i = anchor.fallback_index; i > 0; --i)
        if (cui_virtual_key(model, i - 1, &key) && bridge_virtual_contains(keys, count, key))
            return (cui_virtual_anchor){.key = key, .valid = true};
    return (cui_virtual_anchor){0};
}

static bool bridge_virtual_model_changed(const cui_virtual_list *model, const uint64_t *keys,
                                         const double *heights, size_t count) {
    if (cui_virtual_count(model) != count)
        return true;
    for (size_t i = 0; i < count; ++i) {
        uint64_t key;
        if (!cui_virtual_key(model, i, &key) || keys[i] != key ||
            heights[i] != cui_virtual_height(model, i))
            return true;
    }
    return false;
}

static cui_box bridge_kbd_box(const cui_theme *theme, const cui_bridge_kbd_style_v1 *style,
                              bool literal, bool outline) {
    uint32_t fields = style->fields;
    float scale = theme->font_size / 16;
    float padding_x = literal ? 4 : 4 * scale;
    float padding_y = literal ? 4 : 2 * scale;
    if (fields & CUI_BRIDGE_KBD_STYLE_PADDING) {
        padding_x = style->padding_x;
        padding_y = style->padding_y;
    }
    bool bordered = literal || outline;
    cui_box box = {.width = fields & CUI_BRIDGE_KBD_STYLE_FILL ? -1 : 0,
                   .max_width = fields & CUI_BRIDGE_KBD_STYLE_MAX_WIDTH ? style->max_width : 0,
                   .custom_padding = true,
                   .padding_edges = {padding_x, padding_x, padding_y, padding_y},
                   .align_x = CUI_ALIGN_CENTER,
                   .align_y = CUI_ALIGN_CENTER,
                   .background = bordered ? theme->background : theme->muted_background,
                   .border = theme->border,
                   .border_width = bordered ? 1 : 0,
                   .radius = theme->radius * .5f};
    box.clip = (fields & CUI_BRIDGE_KBD_STYLE_MAX_WIDTH) && !(fields & CUI_BRIDGE_KBD_STYLE_WRAP);
    if (fields & CUI_BRIDGE_KBD_STYLE_BACKGROUND)
        box.background = bridge_rgba_color(style->background_rgba);
    if (fields & CUI_BRIDGE_KBD_STYLE_BORDER) {
        box.border_width = style->border_width;
        box.border = bridge_rgba_color(style->border_rgba);
    }
    if (fields & CUI_BRIDGE_KBD_STYLE_RADIUS)
        box.radius = style->radius;
    return box;
}

static void bridge_render_kbd(cui_bridge_app *app, const cui_bridge_node_record *node) {
    const bridge_kbd_owned *kbd = node->kbd;
    const cui_bridge_kbd_style_v1 *wire = node->kbd_style;
    const cui_theme *theme = &app->theme;
    if (!kbd && !wire) {
        cui_kbd(app->ui, node->id, theme, cui_string(node->text));
        return;
    }
    cui_kbd_options options = {0};
    if (kbd) {
        options =
            (cui_kbd_options){.plain = (kbd->flags & CUI_BRIDGE_KBD_PLAIN_V1) != 0,
                              .outline = (kbd->flags & CUI_BRIDGE_KBD_OUTLINE_V1) != 0,
                              .mac_symbols = (kbd->flags & CUI_BRIDGE_KBD_MAC_SYMBOLS_V1) != 0,
                              .accessible_name = {kbd->text + kbd->key_bytes, kbd->name_bytes}};
    }
    cui_box box;
    cui_typography_token type;
    cui_text_gradient_stop stops[8];
    cui_text_paint paint;
    cui_kbd_style style = {0};
    if (wire && !options.plain) {
        uint32_t fields = wire->fields;
        box = bridge_kbd_box(theme, wire, !kbd, options.outline);
        float size = kbd ? theme->font_size * .75f : theme->font_size * .8f;
        if (fields & CUI_BRIDGE_KBD_STYLE_FONT_SIZE)
            size = wire->font_size;
        type = (cui_typography_token){
            .size = size,
            .line_height =
                fields & CUI_BRIDGE_KBD_STYLE_LINE_HEIGHT ? wire->line_height : (kbd ? size : 0),
            .align = CUI_TEXT_ALIGN_CENTER,
            .wrap = (fields & CUI_BRIDGE_KBD_STYLE_WRAP) != 0,
            .style = {.weight = fields & CUI_BRIDGE_KBD_STYLE_WEIGHT ? (cui_text_weight)wire->weight
                                                                     : CUI_TEXT_WEIGHT_NORMAL,
                      .italic = (fields & CUI_BRIDGE_KBD_STYLE_ITALIC) != 0,
                      .monospace = (fields & CUI_BRIDGE_KBD_STYLE_MONOSPACE) != 0}};
        style.box = &box;
        style.typography = &type;
        if (fields & CUI_BRIDGE_KBD_STYLE_TEXT_COLOR) {
            paint = (cui_text_paint){.color = bridge_rgba_color(wire->text_rgba)};
            style.text_paint = &paint;
        } else if (fields & CUI_BRIDGE_KBD_STYLE_TEXT_GRADIENT) {
            paint = bridge_kbd_gradient(wire, stops);
            style.text_paint = &paint;
        }
    }
    bool ok;
    if (kbd) {
        cui_kbd_stroke stroke = {.modifiers = kbd->modifiers, .key = {kbd->text, kbd->key_bytes}};
        ok = cui_kbd_styled(app->ui, node->id, theme, stroke, options, &style);
    } else
        ok = cui_kbd_label_styled(app->ui, node->id, theme, cui_string(node->text), &style);
    if (!ok)
        app->frame_error = CUI_BRIDGE_INVALID_STATE;
}

static void bridge_render_virtual_list(cui_bridge_app *app, uint32_t slot,
                                       cui_bridge_node_record *node) {
    if (!node->virtual_list) {
        node->virtual_list = cui_virtual_create(
            (cui_virtual_config){BRIDGE_VIRTUAL_CAPACITY, BRIDGE_VIRTUAL_DEFAULT_EXTENT});
        if (!node->virtual_list) {
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return;
        }
    }
    uint64_t keys[BRIDGE_VIRTUAL_CAPACITY];
    double extents[BRIDGE_VIRTUAL_CAPACITY];
    bridge_virtual_binding binding = {.app = app};
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        size_t index = binding.count++;
        const cui_bridge_node_record *item = &app->nodes[child];
        keys[index] = item->id;
        extents[index] =
            item->virtual_extent > 0 ? item->virtual_extent : BRIDGE_VIRTUAL_DEFAULT_EXTENT;
        binding.slots[index] = child;
    }
    cui_virtual_widget_options options = {
        .scroll = {.width = node->visual_width > 0 ? node->visual_width : 300,
                   .height = node->visual_height > 0 ? node->visual_height : 160,
                   .vertical = !node->virtual_horizontal,
                   .axis_lock = node->virtual_horizontal,
                   .disabled = node->disabled,
                   .wheel_step = 32,
                   .scrollbar_style = node->scrollbar_style},
        .horizontal = node->virtual_horizontal,
        .overscan = 1};
    float *offset = bridge_virtual_offset(node);
    float viewport = options.horizontal ? options.scroll.width : options.scroll.height;
    float previous_viewport = options.horizontal ? node->virtual_state.last_viewport.width
                                                 : node->virtual_state.last_viewport.height;
    cui_virtual_list *model = node->virtual_list;
    if (bridge_virtual_model_changed(model, keys, extents, binding.count)) {
        bool keep =
            node->virtual_keep_anchor && !node->virtual_scroll_requested && previous_viewport > 0;
        cui_virtual_anchor anchor = {0};
        if (keep)
            anchor = bridge_virtual_anchor(model, *offset, keys, binding.count);
        cui_virtual_result built = cui_virtual_rebuild(model, keys, extents, binding.count);
        if (built != CUI_VIRTUAL_OK) {
            app->frame_error =
                built == CUI_VIRTUAL_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_CORE_ERROR;
            return;
        }
        if (keep)
            *offset = (float)cui_virtual_restore_anchor(model, anchor, viewport);
    }

    float before = *offset;
    cui_virtual_widget_result result =
        cui_virtual_list_draw(app->ui, node->id, &app->theme, model, &node->virtual_state, options,
                              bridge_virtual_item, &binding);
    if (result.error != CUI_VIRTUAL_OK) {
        app->frame_error =
            result.error == CUI_VIRTUAL_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_CORE_ERROR;
        return;
    }
    node->virtual_scroll_requested = false;
    node->value = *offset;
    if (result.scroll_changed && before != *offset)
        bridge_change(app, slot);
}
static void bridge_render_icon(cui_bridge_app *app, cui_bridge_node_record *node, bool decorative) {
    bridge_icon_presented *configured = bridge_icon_node(app, node->own_slot);
    if (configured) {
        bridge_icon_presentation_render(app, node->id, configured, decorative);
        return;
    }
    cui_icon_options options = {.decorative = decorative};
    if (node->visual_width > 0) {
        options.custom_width = true;
        options.width = node->visual_width;
    }
    if (node->visual_height > 0) {
        options.custom_height = true;
        options.height = node->visual_height;
    }
    if (cui_icon_named(app->ui, node->id, &app->theme, cui_string(node->text), options) !=
        CUI_ICON_OK)
        app->frame_error = CUI_BRIDGE_INVALID_STATE;
}

static void bridge_sidebar_render_item_icon(cui_context *ui, const cui_theme *theme, bool collapsed,
                                            void *user) {
    (void)ui;
    (void)collapsed;
    cui_bridge_node_record *icon = user;
    cui_bridge_app *app = icon->owner;
    cui_color previous = app->theme.text;
    app->theme.text = theme->text;
    bridge_render_icon(app, icon, true);
    app->theme.text = previous;
}

static void bridge_sidebar_activate(void *user) {
    cui_bridge_node_record *item = user;
    cui_bridge_app *app = item->owner;
    cui_bridge_node_record *sidebar = bridge_sidebar_item_owner(app, item);
    if (!sidebar)
        return;
    sidebar->value = item->own_slot;
    bridge_change(app, sidebar->own_slot);
    bridge_click_simple(app, item->own_slot);
}

typedef struct {
    cui_bridge_node_record *sidebar, *root;
    size_t count;
} bridge_sidebar_branch;

static size_t bridge_sidebar_branch_counts(const cui_bridge_node_record *item, bool visible,
                                           size_t *visible_count) {
    const cui_bridge_app *app = item->owner;
    size_t count = 1;
    *visible_count += visible;
    for (uint32_t child = item->first_child; child; child = app->nodes[child].next_sibling)
        if (app->nodes[child].kind == CUI_BRIDGE_ITEM)
            count += bridge_sidebar_branch_counts(&app->nodes[child], visible && item->checked,
                                                  visible_count);
    return count;
}

static void bridge_sidebar_make_menu(const cui_bridge_node_record *sidebar,
                                     cui_bridge_node_record *item, bool disabled,
                                     cui_sidebar_menu_item *menu, size_t index, size_t *used) {
    cui_bridge_app *app = item->owner;
    disabled |= item->disabled;
    cui_sidebar_menu_item *row = &menu[index];
    *row = (cui_sidebar_menu_item){.id = item->id,
                                   .label = cui_string(item->text),
                                   .accessibility_label = cui_string(item->text),
                                   .state = &item->sidebar_item_state,
                                   .active = (uint32_t)sidebar->value == item->own_slot,
                                   .disabled = disabled,
                                   .disable_caret = disabled,
                                   .expanded = &item->checked,
                                   .on_activate = bridge_sidebar_activate,
                                   .user = item};
    size_t start = *used;
    for (uint32_t slot = item->first_child; slot; slot = app->nodes[slot].next_sibling) {
        cui_bridge_node_record *child = &app->nodes[slot];
        if (child->kind == CUI_BRIDGE_ITEM)
            ++*used;
        else if (child->text[0] || bridge_icon_node(app, slot)) {
            row->icon_content = bridge_sidebar_render_item_icon;
            row->icon_user = child;
        }
    }
    row->child_count = *used - start;
    if (!row->child_count)
        return;
    row->children = &menu[start];
    for (uint32_t child = item->first_child; child; child = app->nodes[child].next_sibling)
        if (app->nodes[child].kind == CUI_BRIDGE_ITEM)
            bridge_sidebar_make_menu(sidebar, &app->nodes[child], disabled, menu, start++, used);
}

typedef struct {
    const bridge_sidebar_branch *branch;
    const cui_sidebar_menu_item *menu;
} bridge_sidebar_expansion;

static void bridge_sidebar_expand(void *user, const cui_sidebar_expansion_event *event) {
    const bridge_sidebar_expansion *binding = user;
    cui_bridge_node_record *sidebar = binding->branch->sidebar;
    cui_bridge_app *app = sidebar->owner;
    for (size_t i = 0; i < binding->branch->count; i++) {
        if (binding->menu[i].id == event->item) {
            cui_bridge_node_record *item = binding->menu[i].user;
            bool before = item->checked;
            if (before != event->value) {
                item->checked = event->value;
                bridge_disclosure_change(
                    app, item->own_slot, sidebar->own_slot, before,
                    bridge_copy_activation_evidence(app->last_core_frame, &event->event));
            }
            return;
        }
    }
}

static void bridge_sidebar_entry_content(cui_context *ui, const cui_theme *theme, bool collapsed,
                                         void *user) {
    const bridge_sidebar_branch *branch = user;
    cui_bridge_node_record *sidebar = branch->sidebar, *root = branch->root;
    cui_bridge_app *app = sidebar->owner;
    cui_sidebar_menu_item leaf;
    cui_sidebar_menu_item *menu = branch->count > 1 ? sidebar->sidebar->menu : &leaf;
    size_t used = 1;
    bridge_sidebar_make_menu(sidebar, root, sidebar->disabled, menu, 0, &used);
    bridge_sidebar_expansion binding = {branch, menu};
    cui_sidebar_menu_event_result result = cui_sidebar_menu_events(
        ui, root->id | (UINT64_C(1) << 61), theme, menu, 1, collapsed,
        (cui_sidebar_item_handler){.on_expand_request = bridge_sidebar_expand, .user = &binding});
    if (!result.submitted)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
}
static void bridge_render_sidebar_slot(cui_context *ui, const cui_theme *theme, bool collapsed,
                                       void *user) {
    (void)ui;
    (void)collapsed;
    cui_bridge_node_record *slot = user;
    cui_bridge_app *app = slot->owner;
    cui_color previous_text = app->theme.text;
    bool previous_disabled = app->render_disabled;
    app->theme.text = theme->text;
    app->render_disabled |= app->nodes[slot->parent].disabled || slot->disabled;
    bridge_render_node(app, slot->own_slot);
    app->render_disabled = previous_disabled;
    app->theme.text = previous_text;
}
static cui_size bridge_sidebar_extent(const cui_bridge_node_record *node) {
    return (cui_size){node->checked            ? 48
                      : node->visual_width > 0 ? node->visual_width
                                               : 255,
                      node->visual_height > 0 ? node->visual_height : 320};
}

static void bridge_render_sidebar(cui_bridge_app *app, cui_bridge_node_record *node) {
    if (!node->sidebar) {
        node->sidebar = calloc(1, sizeof *node->sidebar);
        if (!node->sidebar) {
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return;
        }
        if (!cui_sidebar_state_init(&node->sidebar_state, node->sidebar->cache,
                                    BRIDGE_SIDEBAR_SIBLING_LIMIT)) {
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
            return;
        }
    }
    cui_sidebar_options options = cui_sidebar_default();
    options.scrollbar_style = node->scrollbar_style;
    cui_sidebar_entry entries[BRIDGE_SIDEBAR_SIBLING_LIMIT];
    bridge_sidebar_branch branches[BRIDGE_SIDEBAR_SIBLING_LIMIT];
    uint32_t header_role =
        node->checked ? CUI_BRIDGE_SIDEBAR_COMPACT_HEADER_V1 : CUI_BRIDGE_SIDEBAR_HEADER_V1;
    uint32_t footer_role =
        node->checked ? CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1 : CUI_BRIDGE_SIDEBAR_FOOTER_V1;
    size_t count = 0, needed = 0;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        cui_bridge_node_record *item = &app->nodes[child];
        if (item->sidebar_slot_role) {
            if (item->first_child && item->sidebar_slot_role == header_role) {
                options.header = bridge_render_sidebar_slot;
                options.header_user = item;
            } else if (item->first_child && item->sidebar_slot_role == footer_role) {
                options.footer = bridge_render_sidebar_slot;
                options.footer_user = item;
            }
            continue;
        }
        size_t visible = 1, branch_count = 1;
        if (item->first_child) {
            visible = 0;
            branch_count = bridge_sidebar_branch_counts(item, true, &visible);
            if (node->checked)
                visible = 1;
        }
        if (branch_count > needed)
            needed = branch_count;
        branches[count] = (bridge_sidebar_branch){node, item, branch_count};
        entries[count] = (cui_sidebar_entry){.id = item->id | (UINT64_C(1) << 60),
                                             .render = bridge_sidebar_entry_content,
                                             .user = &branches[count],
                                             .estimated_height = 40 + 36 * (float)(visible - 1),
                                             .revision = visible};
        ++count;
    }
    if (needed > 1 && needed > node->sidebar->menu_capacity) {
        cui_sidebar_menu_item *menu = realloc(node->sidebar->menu, needed * sizeof *menu);
        if (!menu) {
            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
            return;
        }
        node->sidebar->menu = menu;
        node->sidebar->menu_capacity = needed;
    }
    options.collapse = CUI_SIDEBAR_ICON;
    options.collapsed = node->checked;
    const cui_size extent = bridge_sidebar_extent(node);
    options.width = extent.width;
    options.height = extent.height;
    options.now_seconds = app->now_seconds;
    options.duration_seconds = 0;
    options.label = cui_string(node->key);
    if (!cui_sidebar(app->ui, node->id, &app->theme, &node->sidebar_state, entries, count, options))
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
}
static void bridge_render_description_list(cui_bridge_app *app, cui_bridge_node_record *node) {
    cui_description_item items[64];
    size_t count = 0;
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        cui_bridge_node_record *item = &app->nodes[child];
        items[count++] = (cui_description_item){
            .id = item->id, .label = cui_string(item->text), .value = cui_string(item->detail)};
    }
    cui_description_options options = cui_description_options_default();
    options.design_size = (cui_design_size)node->size;
    if (!cui_description_list(app->ui, node->id, &app->theme, items, count, options))
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
}
_Static_assert(sizeof(cui_bridge_dock_close_notice_v1) == sizeof(cui_bridge_attachment_action_v1) &&
                   _Alignof(cui_bridge_dock_close_notice_v1) <=
                       _Alignof(cui_bridge_attachment_action_v1),
               "Dock close requests must preserve the V1 payload union");

static void bridge_dock_request_close(void *user, const cui_dock_close_request_internal *request) {
    const cui_bridge_node_record *dock = user;
    cui_bridge_app *app = dock->owner;
    uint8_t cause;
    switch (request->cause) {
    case CUI_DOCK_CLOSE_ICON_INTERNAL:
        cause = CUI_BRIDGE_DOCK_CLOSE_ICON_V1;
        break;
    case CUI_DOCK_CLOSE_SHORTCUT_INTERNAL:
        cause = CUI_BRIDGE_DOCK_CLOSE_SHORTCUT_V1;
        break;
    case CUI_DOCK_CLOSE_MENU_INTERNAL:
        cause = CUI_BRIDGE_DOCK_CLOSE_MENU_V1;
        break;
    default:
        return;
    }

    cui_bridge_dock_close_notice_v1 notice = {.cause = cause,
                                              .modifiers = (uint16_t)request->modifiers};
    const cui_component_event_metadata *event = &request->event;
    if (event->flags & CUI_COMPONENT_EVENT_HAS_SOURCE) {
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
        notice.source = (uint8_t)event->source;
    }
    if ((event->flags & CUI_COMPONENT_EVENT_HAS_INDEX) && event->event_index <= UINT32_MAX) {
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        notice.event_index = (uint32_t)event->event_index;
    }
    const bool snapshot_release =
        (event->flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION) && event->activation.has_release;
    if (snapshot_release || request->has_pointer_type) {
        switch (snapshot_release ? event->activation.release.type : request->pointer_type) {
        case CUI_POINTER_MOUSE:
            notice.pointer_type = CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1;
            break;
        case CUI_POINTER_TOUCH:
            notice.pointer_type = CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1;
            break;
        case CUI_POINTER_PEN:
            notice.pointer_type = CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1;
            break;
        }
    }
    for (uint32_t slot = dock->first_child; slot; slot = app->nodes[slot].next_sibling) {
        const cui_bridge_node_record *panel = &app->nodes[slot];
        if (panel->id != request->panel)
            continue;
        notice.panel = (cui_bridge_node){slot, panel->generation};
        bridge_enqueue_event(
            app, dock->own_slot, cui_frame_sequence(app->ui), CUI_BRIDGE_EVENT_REQUEST,
            (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_DOCK_CLOSE_REQUEST,
                                       .notification.dock_close_request = notice});
        return;
    }
}

static cui_size bridge_dock_window_extent(const cui_bridge_app *app) {
    return (cui_size){app->width - 2 * BRIDGE_ROOT_PADDING, app->height - 2 * BRIDGE_ROOT_PADDING};
}

static bool bridge_dock_root_extent(const cui_bridge_app *app, const cui_bridge_node_record *node,
                                    cui_size *available) {
    if (node->parent != app->root)
        return false;
    const cui_bridge_node_record *root = &app->nodes[app->root];
    if (root->kind != CUI_BRIDGE_ROW && root->kind != CUI_BRIDGE_COLUMN)
        return false;
    const bool row = root->kind == CUI_BRIDGE_ROW;
    const cui_size window = bridge_dock_window_extent(app);
    float remaining = row ? window.width : window.height;
    const float gap = truncf(root->gap); /* Core stores layout gaps as integer logical units. */
    for (uint32_t child = root->first_child; child; child = app->nodes[child].next_sibling) {
        const cui_bridge_node_record *sibling = &app->nodes[child];
        if (sibling == node || sibling->kind == CUI_BRIDGE_DIALOG ||
            sibling->kind == CUI_BRIDGE_ALERT_DIALOG)
            continue;
        float extent;
        if (sibling->kind == CUI_BRIDGE_SIDEBAR) {
            const cui_size sidebar = bridge_sidebar_extent(sibling);
            extent = row ? sidebar.width : sidebar.height;
        } else if (sibling->kind == CUI_BRIDGE_DOCK) {
            extent = row ? sibling->visual_width : sibling->visual_height;
            if (extent <= 0)
                return false;
        } else {
            return false;
        }
        remaining -= extent + gap;
    }
    *available = (cui_size){fmaxf(0, row ? remaining : window.width),
                            fmaxf(0, row ? window.height : remaining)};
    return true;
}

static bool bridge_dock_watch_allocation(const cui_prepaint_info *info, const void *payload,
                                         cui_prepaint_writer *writer) {
    const cui_size *extent = payload;
    if ((extent->width >= 0 && fabsf(extent->width - info->bounds.w) >= .01f) ||
        (extent->height >= 0 && fabsf(extent->height - info->bounds.h) >= .01f))
        cui_prepaint_request_frame(writer);
    return true;
}

static void bridge_dock_begin_allocation(cui_bridge_app *app, const cui_bridge_node_record *node,
                                         cui_dock_view_options *options) {
    const bool fill_width = node->visual_width == -1, fill_height = node->visual_height == -1;
    cui_size available;
    const bool exact = bridge_dock_root_extent(app, node, &available);
    if (!exact) {
        const cui_rect previous = node->dock->allocation;
        available =
            previous.w < 0 ? bridge_dock_window_extent(app) : (cui_size){previous.w, previous.h};
    }
    const float width = fmaxf(0, fill_width ? available.width : options->width);
    const float height = fmaxf(0, fill_height ? available.height : options->height);
    const cui_id allocation = bridge_dock_allocation_id(node->id);
    cui_begin_box(app->ui, allocation,
                  (cui_box){.width = !exact && fill_width ? -1 : width,
                            .height = !exact && fill_height ? -1 : height,
                            .fixed_width = !fill_width || exact,
                            .fixed_height = !fill_height || exact,
                            .clip = true});
    cui_core_clip_semantic_descendants(app->ui, allocation, true);
    if (!exact) {
        const cui_size measured = {fill_width ? width : -1, fill_height ? height : -1};
        (void)cui_track_bounds(app->ui, allocation, &node->dock->allocation);
        (void)cui_set_prepaint(app->ui,
                               (cui_prepaint_options){.callback = bridge_dock_watch_allocation,
                                                      .payload = &measured,
                                                      .payload_bytes = sizeof measured,
                                                      .command_budget = 1});
    }
    const bool collapsed = width <= 0 || height <= 0;
    options->disabled |= collapsed;
    options->width = width > 0 ? width : 1;
    options->height = height > 0 ? height : 1;
    cui_begin_absolute_box(app->ui, 0, (cui_box){.inert = collapsed},
                           (cui_rect){0, 0, options->width, options->height});
}

static unsigned bridge_dock_panel_controls(const cui_dock_panel *panel) {
    const cui_bridge_node_record *item = panel->user;
    const bool close_menu_only =
        (item->dock_panel_controls & CUI_BRIDGE_DOCK_PANEL_CLOSE_MENU_ONLY_V1) != 0;
    const bool menu =
        close_menu_only || (item->dock_panel_controls & CUI_BRIDGE_DOCK_PANEL_MENU_V1) ||
        panel->zoom_control == CUI_DOCK_ZOOM_MENU || panel->zoom_control == CUI_DOCK_ZOOM_BOTH;
    return (menu ? CUI_DOCK_PANEL_MENU_INTERNAL : 0) |
           (close_menu_only ? CUI_DOCK_PANEL_HIDE_TAB_CLOSE_INTERNAL : 0);
}

static void bridge_render_dock(cui_bridge_app *app, uint32_t slot, cui_bridge_node_record *node) {
    bridge_dock_owned *owned = node->dock;
    if (!owned->initialized || owned->live_panels || owned->refresh_panels) {
        owned->count = 0;
        for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
            if (owned->count == 64) {
                app->frame_error = CUI_BRIDGE_CAPACITY;
                return;
            }
            cui_bridge_node_record *item = &app->nodes[child];
            owned->slots[owned->count] = child;
            owned->panels[owned->count++] =
                (cui_dock_panel){.key = item->id,
                                 .title = cui_string(item->text[0] ? item->text : item->key),
                                 .render = bridge_dock_content,
                                 .user = item,
                                 .zoomable = true,
                                 .closable = item->dock_panel_closable,
                                 .disabled = item->disabled};
            if (!owned->initialized && cui_dock_insert(owned->model, cui_dock_root(owned->model),
                                                       item->id, owned->count - 1) != CUI_DOCK_OK) {
                app->frame_error = CUI_BRIDGE_INVALID_STATE;
                return;
            }
            if (!owned->initialized && !node->value)
                node->value = child;
        }
        owned->initialized = true;
        owned->refresh_panels = false;
    }
    static const cui_dock_zoom_control zoom_controls[] = {
        [CUI_BRIDGE_DOCK_ZOOM_TOOLBAR_V1] = CUI_DOCK_ZOOM_TOOLBAR,
        [CUI_BRIDGE_DOCK_ZOOM_MENU_V1] = CUI_DOCK_ZOOM_MENU,
        [CUI_BRIDGE_DOCK_ZOOM_BOTH_V1] = CUI_DOCK_ZOOM_BOTH,
        [CUI_BRIDGE_DOCK_ZOOM_NONE_V1] = CUI_DOCK_ZOOM_NONE,
    };
    for (uint32_t i = 0; i < owned->count; i++) {
        const cui_bridge_node_record *item = &app->nodes[owned->slots[i]];
        owned->panels[i].disabled = item->disabled;
        owned->panels[i].zoom_control = zoom_controls[item->dock_panel_zoom];
        owned->panels[i].toolbar = item->dock_toolbar ? bridge_dock_toolbar : NULL;
    }
    cui_dock_view_options options = cui_dock_view_options_default();
    const cui_size window = bridge_dock_window_extent(app);
    options.width = node->visual_width > 0 ? node->visual_width : window.width;
    options.height = node->visual_height > 0 ? node->visual_height : window.height;
    options.disabled = node->disabled;
    options.hide_menu = true;
    options.now_seconds = app->now_seconds;
    const bool fill = node->visual_width == -1 || node->visual_height == -1;
    if (fill)
        bridge_dock_begin_allocation(app, node, &options);
    cui_dock_view_result result = cui_dock_view_render_close_internal(
        app->ui, node->id, &app->theme, owned->model, owned->view, owned->panels, owned->count,
        options,
        (cui_dock_close_handler_internal){.callback =
                                              owned->live_panels ? bridge_dock_request_close : NULL,
                                          .user = node,
                                          .panel_controls = bridge_dock_panel_controls,
                                          .prepare_toolbar = bridge_prepare_dock_toolbar});
    if (fill) {
        cui_end_box(app->ui);
        cui_end_box(app->ui);
    }
    if (result.error != CUI_DOCK_OK) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    if (result.selected) {
        for (uint32_t i = 0; i < owned->count; i++)
            if (owned->panels[i].key == result.selected_panel &&
                (uint32_t)node->value != owned->slots[i]) {
                node->value = owned->slots[i];
                bridge_change(app, slot);
            }
    }
}
static void bridge_settings_select_change(void *user) {
    bridge_settings_select *select = user;
    cui_bridge_node_record *field = select->field;
    field->value = 0;
    for (size_t i = 0; i < select->count; i++)
        if (select->choices[i].id == select->selected) {
            field->value = select->slots[i];
            break;
        }
    bridge_settings_field_change(field);
}

static cui_bridge_status bridge_settings_select_init(cui_bridge_app *app,
                                                     cui_bridge_node_record *field,
                                                     cui_setting_item *item,
                                                     bridge_settings_select **out) {
    bridge_settings_select *select = calloc(1, sizeof *select);
    if (!select)
        return CUI_BRIDGE_OUT_OF_MEMORY;
    select->field = field;
    for (uint32_t slot = field->first_child; slot; slot = app->nodes[slot].next_sibling) {
        if (select->count == BRIDGE_SETTINGS_CHOICE_LIMIT) {
            free(select);
            return CUI_BRIDGE_CAPACITY;
        }
        const cui_bridge_node_record *child = &app->nodes[slot];
        size_t i = select->count++;
        select->slots[i] = slot;
        select->choices[i] = (cui_choice_item){
            .id = child->id, .label = cui_string(child->text[0] ? child->text : child->key)};
        if (field->value == slot)
            select->selected = child->id;
    }
    if (!cui_settings_dropdown_init(&select->dropdown, field->choice_popup.overlay.id,
                                    select->entries, select->checked, select->count)) {
        free(select);
        return CUI_BRIDGE_CORE_ERROR;
    }
    item->kind = CUI_SETTING_DROPDOWN;
    item->choices = select->choices;
    item->choice_count = select->count;
    item->choice = &select->selected;
    item->default_choice = select->selected;
    item->dropdown_state = &select->dropdown;
    item->dropdown_scrollable = true;
    item->on_change = bridge_settings_select_change;
    item->user = select;
    *out = select;
    return CUI_BRIDGE_OK;
}

static bool bridge_render_settings_description(cui_context *ui, cui_id id, const cui_theme *theme,
                                               const cui_settings_description_context *place,
                                               const cui_settings_description_pane_internal *pane,
                                               void *user) {
    bridge_settings_owned *owned = user;
    cui_bridge_app *app = owned->node->owner;
    const cui_setting_page *page = &owned->pages[place->item.page];
    const cui_setting_item *item = &page->groups[place->item.group].items[place->item.item];
    const cui_bridge_node_record *field = &app->nodes[owned->field_slots[item - owned->items]];
    uint32_t slot = field->settings_description;
    if (!slot || place->width < 1)
        return false;

    const cui_bridge_node_record *description = &app->nodes[slot];
    if (description->kind == CUI_BRIDGE_TEXT_VIEW) {
        if (!description->text_view || !description->text[0])
            return false;
        cui_text_view_style style = cui_text_view_style_from_theme(theme);
        style.font_size = theme->font_size;
        style.line_height = style.font_size * 1.618033988749895f;
        if (!cui_text_view(ui, description->id, theme, &description->text_view->state,
                           (cui_text_view_options){
                               .width = place->width, .custom_style = true, .style = style}))
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return true;
    }

    const bool live = description->settings_description_content == BRIDGE_SETTINGS_DESCRIPTION_LIVE;
    if (live && !description->first_child &&
        (description->kind == CUI_BRIDGE_ROW || description->kind == CUI_BRIDGE_COLUMN))
        return false;
    const bool previous_disabled = app->render_disabled;
    const cui_settings_description_pane_internal *previous_pane = app->settings_description_pane;
    if (live) {
        app->render_disabled = previous_disabled || place->item.disabled;
        app->settings_description_pane = pane;
    }
    /* The scrollable Settings pane already clips the live subtree. A local
       scroll clip would prevent its fitted height from measuring its children. */
    cui_begin_box(ui, id, (cui_box){.width = -1, .clip = !live});
    if (live)
        cui_core_clip_semantic_descendants(ui, id, true);
    (void)cui_set_text_defaults(ui, (cui_text_defaults){.font_size = theme->font_size,
                                                        .color = theme->text,
                                                        .custom_color = true});
    bridge_render_node(app, slot);
    cui_end_box(ui);
    app->render_disabled = previous_disabled;
    app->settings_description_pane = previous_pane;
    return true;
}

static void bridge_render_settings(cui_bridge_app *app, uint32_t slot,
                                   cui_bridge_node_record *node) {
    bridge_settings_owned *owned = node->settings;
    if (!owned->initialized) {
        for (uint32_t i = 0; i < owned->field_count; i++) {
            free(owned->defaults[i]);
            owned->defaults[i] = NULL;
            free(owned->selects[i]);
            owned->selects[i] = NULL;
        }
        owned->page_count = owned->group_count = owned->field_count = 0;
        for (uint32_t pslot = node->first_child; pslot; pslot = app->nodes[pslot].next_sibling) {
            if (owned->page_count == BRIDGE_SETTINGS_PAGE_LIMIT) {
                app->frame_error = CUI_BRIDGE_CAPACITY;
                return;
            }
            cui_bridge_node_record *page_node = &app->nodes[pslot];
            uint32_t p = owned->page_count++;
            owned->page_slots[p] = pslot;
            cui_setting_page *page = &owned->pages[p];
            *page = (cui_setting_page){
                .title = cui_string(page_node->text[0] ? page_node->text : page_node->key),
                .description = cui_string(page_node->detail),
                .groups = &owned->groups[owned->group_count],
                .default_open = true};
            for (uint32_t gslot = page_node->first_child; gslot;
                 gslot = app->nodes[gslot].next_sibling) {
                if (owned->group_count == BRIDGE_SETTINGS_GROUP_LIMIT) {
                    app->frame_error = CUI_BRIDGE_CAPACITY;
                    return;
                }
                cui_bridge_node_record *group_node = &app->nodes[gslot];
                uint32_t g = owned->group_count++;
                owned->group_slots[g] = gslot;
                cui_setting_group *group = &owned->groups[g];
                *group = (cui_setting_group){
                    .title = cui_string(group_node->text[0] ? group_node->text : group_node->key),
                    .description = cui_string(group_node->detail),
                    .items = &owned->items[owned->field_count]};
                page->count++;
                for (uint32_t fslot = group_node->first_child; fslot;
                     fslot = app->nodes[fslot].next_sibling) {
                    if (owned->field_count == 128 || group->count == 16) {
                        app->frame_error = CUI_BRIDGE_CAPACITY;
                        return;
                    }
                    cui_bridge_node_record *field = &app->nodes[fslot];
                    uint32_t f = owned->field_count++;
                    owned->field_slots[f] = fslot;
                    owned->field_pages[f] = (uint8_t)p;
                    owned->field_groups[f] = (uint8_t)(page->count - 1);
                    owned->field_items[f] = (uint8_t)group->count;
                    cui_setting_item *item = &owned->items[f];
                    *item = (cui_setting_item){
                        .title = cui_string((field->kind == CUI_BRIDGE_INPUT ||
                                             field->kind == CUI_BRIDGE_NUMBER_INPUT)
                                                ? (field->detail[0] ? field->detail : field->key)
                                                : (field->text[0] ? field->text : field->key)),
                        .description = cui_string(field->detail),
                        .disabled = field->disabled,
                        .has_default = true,
                        .on_change = bridge_settings_field_change,
                        .user = field};
                    if (field->kind == CUI_BRIDGE_SWITCH || field->kind == CUI_BRIDGE_CHECKBOX) {
                        item->kind = field->kind == CUI_BRIDGE_SWITCH ? CUI_SETTING_SWITCH
                                                                      : CUI_SETTING_CHECKBOX;
                        item->boolean = &field->checked;
                        item->switch_state = &field->switch_state;
                        item->default_boolean = field->checked;
                    } else if (field->kind == CUI_BRIDGE_INPUT) {
                        item->kind = CUI_SETTING_INPUT;
                        item->edit = field->edit;
                        item->input_state = &field->input_state;
                        cui_str value = cui_edit_get_text(field->edit);
                        owned->defaults[f] = malloc(value.length + 1);
                        if (!owned->defaults[f]) {
                            app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
                            return;
                        }
                        memcpy(owned->defaults[f], value.data, value.length);
                        owned->defaults[f][value.length] = 0;
                        item->default_text = cui_string(owned->defaults[f]);
                    } else if (field->kind == CUI_BRIDGE_NUMBER_INPUT) {
                        item->kind = CUI_SETTING_NUMBER;
                        item->number = &field->value;
                        item->number_state = &field->number_state;
                        item->number_options = (cui_number_options){.minimum = field->minimum,
                                                                    .maximum = field->maximum,
                                                                    .has_minimum = true,
                                                                    .has_maximum = true,
                                                                    .step = field->step};
                        item->default_number = field->value;
                    } else if (field->kind == CUI_BRIDGE_SELECT) {
                        cui_bridge_status status =
                            bridge_settings_select_init(app, field, item, &owned->selects[f]);
                        if (status != CUI_BRIDGE_OK) {
                            app->frame_error = status;
                            return;
                        }
                    } else {
                        app->frame_error = CUI_BRIDGE_INVALID_STATE;
                        return;
                    }
                    group->count++;
                }
            }
        }
        if (!owned->page_count) {
            app->frame_error = CUI_BRIDGE_INVALID_STATE;
            return;
        }
        node->value = owned->page_slots[0];
    }
    const bool omitted = owned->last_frame && owned->last_frame != app->last_core_frame - 1;
    owned->last_frame = app->last_core_frame;
    for (uint32_t i = 0; i < owned->field_count; i++) {
        cui_bridge_node_record *field = &app->nodes[owned->field_slots[i]];
        owned->items[i].disabled = field->disabled;
        owned->items[i].vertical = field->settings_description != 0;
        bridge_settings_select *select = owned->selects[i];
        if (select) {
            if (omitted && select->dropdown.menu.overlay.open)
                cui_menu_tree_init(&select->dropdown.menu, select->dropdown.menu.overlay.id);
            uint32_t selected = (uint32_t)field->value;
            select->selected = selected ? app->nodes[selected].id : 0;
            for (size_t j = 0; j < select->count; j++)
                select->choices[j].disabled = app->nodes[select->slots[j]].disabled;
        }
        if (field->kind == CUI_BRIDGE_NUMBER_INPUT)
            owned->items[i].number_options = (cui_number_options){.minimum = field->minimum,
                                                                  .maximum = field->maximum,
                                                                  .has_minimum = true,
                                                                  .has_maximum = true,
                                                                  .step = field->step};
    }
    for (uint32_t p = 0; p < owned->page_count; p++) {
        uint32_t events_needed = 0;
        for (size_t g = 0; g < owned->pages[p].count; g++)
            events_needed += (uint32_t)owned->pages[p].groups[g].count;
        owned->pages[p].no_reset = app->max_events - app->event_count < events_needed;
    }
    cui_settings_options options = cui_settings_default();
    options.width = node->visual_width != 0 ? node->visual_width : app->width - 32;
    options.height = node->visual_height > 0 ? node->visual_height : app->height - 32;
    options.query = cui_string(owned->query);
    options.design_size = (cui_design_size)node->size;
    cui_settings_virtual_result viewport = cui_settings_virtualized_appearance_internal(
        app->ui, node->id, &app->theme, owned->pages, owned->page_count, &owned->state, options,
        owned->workspace, (cui_settings_content){.user = owned}, (cui_settings_handler){0},
        bridge_settings_backgrounds, bridge_render_settings_description);
    cui_settings_result result = viewport.events.result;
    if (result.invalid || result.edit_error != CUI_EDIT_OK) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    owned->initialized = true;
    owned->virtualized = viewport.virtualized;
    owned->mounted_groups = (uint32_t)viewport.mounted_groups;
    for (uint32_t i = 0; i < owned->field_count; i++) {
        bridge_settings_select *select = owned->selects[i];
        if (!select)
            continue;
        cui_overlay *overlay = &select->dropdown.menu.overlay;
        if (overlay->open && (owned->field_pages[i] != owned->state.selected_page ||
                              !cui_setting_item_matches(&owned->items[i], options.query)))
            cui_menu_tree_init(&select->dropdown.menu, overlay->id);
        if (select->field->shadows.schema_version || select->field->part_shadows)
            bridge_apply_choice_shadows(
                app, select->field, bridge_settings_control_id(node->id, owned, i), overlay->id);
    }
    if (owned->state.selected_page < owned->page_count) {
        uint32_t selected = owned->page_slots[owned->state.selected_page];
        if ((uint32_t)node->value != selected) {
            node->value = selected;
            bridge_change(app, slot);
        }
    }
}
static void bridge_render_questionnaire(cui_bridge_app *app, uint32_t slot,
                                        cui_bridge_node_record *node) {
    bridge_questionnaire_owned *owned = node->questionnaire;
    if (!owned->state.initialized) {
        owned->count = owned->choice_count = 0;
        for (uint32_t qslot = node->first_child; qslot; qslot = app->nodes[qslot].next_sibling) {
            if (owned->count == 16) {
                app->frame_error = CUI_BRIDGE_CAPACITY;
                return;
            }
            cui_bridge_node_record *question = &app->nodes[qslot];
            uint32_t index = owned->count++;
            owned->question_slots[index] = qslot;
            cui_questionnaire_item *item = &owned->items[index];
            *item = (cui_questionnaire_item){0};
            item->name = cui_string(question->key);
            item->label = cui_string(question->text[0] ? question->text : question->key);
            item->description = cui_string(question->detail);
            item->required = !!(question->step_status & 1);
            item->multiple = !!(question->step_status & 2);
            item->disabled = question->disabled;
            item->choices = &owned->choices[owned->choice_count];
            for (uint32_t cslot = question->first_child; cslot;
                 cslot = app->nodes[cslot].next_sibling) {
                if (owned->choice_count == 256) {
                    app->frame_error = CUI_BRIDGE_CAPACITY;
                    return;
                }
                cui_bridge_node_record *choice = &app->nodes[cslot];
                owned->choice_slots[owned->choice_count] = cslot;
                owned->choices[owned->choice_count++] = (cui_questionnaire_choice){
                    .value = cui_string(choice->key),
                    .label = cui_string(choice->text[0] ? choice->text : choice->key),
                    .description = cui_string(choice->detail),
                    .disabled = choice->disabled};
                item->choice_count++;
            }
        }
        cui_questionnaire_workspace workspace = {.items = owned->item_runtime,
                                                 .item_capacity = 16,
                                                 .choices = owned->choice_runtime,
                                                 .choice_capacity = 256};
        if (cui_questionnaire_init(&owned->state, owned->items, owned->count, workspace,
                                   bridge_questionnaire_event, owned) != CUI_QUESTIONNAIRE_OK) {
            app->frame_error = CUI_BRIDGE_INVALID_STATE;
            return;
        }
    }
    cui_questionnaire_options options = {.width = node->visual_width > 0 ? node->visual_width : 320,
                                         .disabled = node->disabled};
    if (!cui_questionnaire_begin(app->ui, node->id, &app->theme, &owned->state, options)) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    cui_questionnaire_progress(app->ui, node->id | (UINT64_C(1) << 60), &app->theme, &owned->state,
                               options);
    size_t current = owned->state.current;
    if (current < owned->count) {
        uint32_t qslot = owned->question_slots[current];
        cui_questionnaire_heading(app->ui, app->nodes[qslot].id, &app->theme, &owned->state,
                                  current, options);
        size_t offset = owned->item_runtime[current].choice_offset;
        for (size_t i = 0; i < owned->items[current].choice_count; i++)
            (void)cui_questionnaire_choice_control(app->ui,
                                                   app->nodes[owned->choice_slots[offset + i]].id,
                                                   &app->theme, &owned->state, current, i, options);
        cui_questionnaire_error_control(app->ui, node->id | (UINT64_C(1) << 61), &app->theme,
                                        &owned->state, current, options);
        cui_begin_box(app->ui, node->id | (UINT64_C(1) << 62), (cui_box){.row = true, .gap = 8});
        for (unsigned action = CUI_QUESTIONNAIRE_PREVIOUS; action <= CUI_QUESTIONNAIRE_FINISH;
             action++)
            (void)cui_questionnaire_action_control(
                app->ui, (node->id << 8) | UINT64_C(0x1000000000000000) | action, &app->theme,
                &owned->state, (cui_questionnaire_action)action, (cui_str){0}, options);
        cui_end_box(app->ui);
    }
    cui_questionnaire_end(app->ui);
    node->checked = owned->state.complete;
    (void)slot;
}
static cui_button_options bridge_button_options(cui_bridge_app *app, cui_bridge_node_record *node,
                                                cui_bridge_button_variant variant, float width,
                                                bool disabled) {
    cui_button_options options = {.variant = (cui_button_variant)variant,
                                  .size = CUI_CONTROL_MEDIUM,
                                  .design_size = (cui_design_size)node->size,
                                  .rounding = (cui_button_rounding)node->rounding,
                                  .radius = node->custom_radius,
                                  .width = width,
                                  .disabled = disabled,
                                  .state = &node->button_state};
    if (node->control_cursor) {
        options.custom_cursor = true;
        options.cursor = (cui_cursor)(node->control_cursor - 1);
    }
    if (node->custom_hover && variant != CUI_BRIDGE_BUTTON_GHOST) {
        cui_theme_button_kind kind =
            variant == CUI_BRIDGE_BUTTON_SECONDARY ? CUI_THEME_BUTTON_SECONDARY
            : variant == CUI_BRIDGE_BUTTON_OUTLINE ? CUI_THEME_BUTTON_DEFAULT
                                                   : CUI_THEME_BUTTON_PRIMARY;
        options.custom_colors = true;
        options.colors = app->theme.buttons[kind];
        if (variant == CUI_BRIDGE_BUTTON_OUTLINE)
            options.colors.outline_hover = node->hover;
        else
            options.colors.hover = node->hover;
    }
    return options;
}
static void bridge_button_paint_patch(const cui_bridge_button_paint_v1 *layer,
                                      cui_button_surface_patch *out) {
    unsigned fields = layer->fields;
    out->fields |= fields;
    cui_box *root = &out->value.paint.root;
    if (fields & CUI_BUTTON_PAINT_BACKGROUND)
        root->background = bridge_rgba_color(layer->background_rgba);
    if (fields & CUI_BUTTON_PAINT_BORDER)
        root->border = bridge_rgba_color(layer->border_rgba);
    if (fields & CUI_BUTTON_PAINT_FOREGROUND)
        out->value.paint.foreground = bridge_rgba_color(layer->foreground_rgba);
    if (fields & CUI_BUTTON_PAINT_RADIUS) {
        root->radius = layer->radius;
        /* Reset previous explicit corners for a uniform radius. */
        out->fields |= CUI_BUTTON_PAINT_CORNERS;
        root->custom_corners = false;
        root->corner_radii = (cui_corner_radii){0};
    }
    if (fields & CUI_BUTTON_PAINT_CORNERS) {
        root->custom_corners = true;
        root->corner_radii = (cui_corner_radii){layer->top_left, layer->top_right,
                                                layer->bottom_left, layer->bottom_right};
    }
    if (fields & CUI_BUTTON_PAINT_OPACITY)
        root->opacity = layer->opacity;
    if (fields & CUI_BUTTON_SURFACE_SHADOWS) {
        out->value.shadow_count = layer->shadow_count;
        for (uint32_t i = 0; i < layer->shadow_count; ++i)
            out->value.shadows[i] = bridge_shadow_layer(layer->shadows[i]);
    }
}
static void bridge_button_paint_layer(void *user, const cui_button_style_info *info,
                                      const cui_button_surface_paint *current,
                                      cui_button_surface_patch *out) {
    (void)current;
    const bridge_button_paints *paint = user;
    bridge_button_paint_patch(&paint->layers[info->phase], out);
}
static cui_button_surface_styles bridge_button_styles(uint32_t mask, cui_button_surface_fn paint,
                                                      void *user) {
    return (cui_button_surface_styles){
        .instance = mask & (1u << CUI_BUTTON_STYLE_INSTANCE) ? paint : NULL,
        .hovered = mask & (1u << CUI_BUTTON_STYLE_HOVER) ? paint : NULL,
        .active = mask & (1u << CUI_BUTTON_STYLE_ACTIVE) ? paint : NULL,
        .selected = mask & (1u << CUI_BUTTON_STYLE_SELECTED) ? paint : NULL,
        .disabled = mask & (1u << CUI_BUTTON_STYLE_DISABLED) ? paint : NULL,
        .focused = mask & (1u << CUI_BUTTON_STYLE_FOCUS) ? paint : NULL,
        .user = user};
}

static void bridge_render_button(cui_bridge_app *app, uint32_t slot, cui_bridge_node_record *node,
                                 cui_size size, bool disabled, const cui_dialog_frame *dialog) {
    cui_button_options options =
        bridge_button_options(app, node, node->variant, size.width, disabled);
    options.height = size.height;
    bridge_click_binding binding = {.app = app, .slot = slot};
    const cui_bridge_node_record *cell = bridge_data_table_cell_slot(app, node);
    if (dialog && node->dialog_action) {
        const cui_bridge_node_record *owner = &app->nodes[app->nodes[node->parent].parent];
        binding.dialog_action = node->dialog_action;
        binding.dialog = (cui_bridge_node){owner->own_slot, owner->generation};
    } else if (cell) {
        const cui_bridge_node_record *owner = &app->nodes[cell->parent];
        binding.cell_button = (cui_bridge_data_table_cell_button_notice_v1){
            .table = {owner->own_slot, owner->generation},
            .row = cell->data_table_row_key,
            .column = (uint8_t)cell->data_table_region,
        };
    }
    options.on_click_event = bridge_click;
    options.action_user = &binding;
    cui_str label = cui_string(node->text);
    cui_button_focus_mode focus_mode = (cui_button_focus_mode)node->button_focus_mode;
    cui_button_surface_styles styles = {0};
    if (node->button_paints)
        styles = bridge_button_styles(node->button_paints->mask, bridge_button_paint_layer,
                                      node->button_paints);
    if (node->state_backgrounds && cui_frame_backgrounds_enabled(app->ui)) {
        const cui_button_surface_v2_options surface = {
            .styles = styles,
            .backgrounds = bridge_state_backgrounds(NULL, node->state_backgrounds),
            .focus_mode = focus_mode};
        if (binding.dialog_action)
            (void)cui_dialog_action_surface_v2(app->ui, dialog, &app->theme, node->id, label,
                                               (cui_dialog_action_kind)(binding.dialog_action - 1),
                                               options, surface, NULL);
        else
            (void)cui_button_surface_ex_v2(app->ui, node->id, &app->theme, label, options, surface,
                                           NULL);
    } else if (binding.dialog_action) {
        cui_dialog_action_kind kind = (cui_dialog_action_kind)(binding.dialog_action - 1);
        if (node->button_paints)
            (void)cui_dialog_action_surface_v1(app->ui, dialog, &app->theme, node->id, label, kind,
                                               options, styles, focus_mode, NULL);
        else
            (void)cui_dialog_action_focus_v1(app->ui, dialog, &app->theme, node->id, label, kind,
                                             options, focus_mode);
    } else if (node->button_paints)
        (void)cui_button_surface_focus_ex(app->ui, node->id, &app->theme, label, options, styles,
                                          focus_mode, NULL);
    else
        (void)cui_button_focus_ex(app->ui, node->id, &app->theme, label, options, focus_mode);
}
typedef struct {
    cui_bridge_node_record *group;
    uint32_t slots[CUI_BUTTON_GROUP_MAX_ITEMS];
    bool selected[CUI_BUTTON_GROUP_MAX_ITEMS];
    size_t count;
} bridge_button_group_frame;
typedef struct {
    bridge_button_group_frame *frame;
    size_t index;
} bridge_button_group_click_binding;

static void bridge_button_group_click(void *user, const cui_button_click_event *event) {
    const bridge_button_group_click_binding *binding = user;
    bridge_button_group_frame *frame = binding->frame;
    const cui_bridge_node_record *group = frame->group;
    cui_bridge_app *app = group->owner;
    size_t index = binding->index;
    uint32_t slot = frame->slots[index], mode = group->button_group_mode;
    app->nodes[slot].button_activation_frame = event->frame_sequence;
    cui_bridge_event_payload click = {.payload_kind = CUI_BRIDGE_PAYLOAD_NONE};
    if (mode == CUI_BRIDGE_BUTTON_GROUP_ACTION_V1 ||
        (mode == CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1 && frame->selected[index])) {
        bridge_enqueue_click(app, slot, event->frame_sequence, click);
        return;
    }
    if (app->max_events - app->event_count < 2) {
        app->frame_error = CUI_BRIDGE_CAPACITY;
        return;
    }
    bool single = mode == CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1;
    bool proposed[CUI_BUTTON_GROUP_MAX_ITEMS];
    uint32_t count = 0;
    for (size_t i = 0; i < frame->count; ++i) {
        proposed[i] = single ? i == index : frame->selected[i] != (i == index);
        count += proposed[i];
    }
    bridge_button_group_snapshot *snapshot =
        malloc(sizeof(*snapshot) + (size_t)count * sizeof(*snapshot->selected));
    if (!snapshot) {
        app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
        return;
    }
    snapshot->change = (cui_bridge_button_group_change_v1){
        .activated = {slot, app->nodes[slot].generation}, .mode = mode, .selected_count = count};
    snapshot->change.flags =
        bridge_button_evidence(event, &snapshot->change.source, &snapshot->change.event_index);
    for (size_t i = 0, n = 0; i < frame->count; ++i) {
        uint32_t child = frame->slots[i];
        frame->selected[i] = app->nodes[child].checked = proposed[i];
        if (proposed[i])
            snapshot->selected[n++] = (cui_bridge_node){child, app->nodes[child].generation};
    }
    bridge_enqueue_click(app, slot, event->frame_sequence, click);
    uint32_t tail = (app->event_head + app->event_count) % app->max_events;
    app->event_payloads[tail] = (cui_bridge_event_payload){
        .node_kind = CUI_BRIDGE_BUTTON_GROUP,
        .payload_kind = CUI_BRIDGE_PAYLOAD_LEGACY,
        .has_button_group = true,
        .value = count,
        .selected = single ? snapshot->selected[0] : (cui_bridge_node){0},
        .button_group = snapshot};
    app->events[tail] = (cui_bridge_event){.type = CUI_BRIDGE_EVENT_CHANGE,
                                           .node = {group->own_slot, group->generation},
                                           .frame_sequence = event->frame_sequence};
    ++app->event_count;
}

typedef struct {
    const bridge_button_paints *shared, *local;
} bridge_button_group_paint;

static void bridge_button_group_paint_layer(void *user, const cui_button_style_info *info,
                                            const cui_button_surface_paint *current,
                                            cui_button_surface_patch *out) {
    (void)current;
    const bridge_button_group_paint *paint = user;
    uint32_t bit = 1u << info->phase;
    if (paint->shared && (paint->shared->mask & bit))
        bridge_button_paint_patch(&paint->shared->layers[info->phase], out);
    if (paint->local && (paint->local->mask & bit))
        bridge_button_paint_patch(&paint->local->layers[info->phase], out);
}

static void bridge_render_button_group(cui_bridge_app *app, cui_bridge_node_record *group) {
    cui_button_group_surface_workspace *workspace = app->button_group_workspace;
    const cui_bridge_button_group_shell_v1 *shell = group->button_group_shell;
    bool wrap = shell && shell->segment_width > 0;
    bridge_button_group_draw_v2 *draw_v2 = app->button_group_draw_v2;
    bool backgrounds_enabled = draw_v2 && cui_frame_backgrounds_enabled(app->ui);
    bridge_button_group_frame frame = {.group = group};
    bridge_button_group_click_binding bindings[CUI_BUTTON_GROUP_MAX_ITEMS];
    bridge_button_group_paint paints[CUI_BUTTON_GROUP_MAX_ITEMS];
    uint32_t flags = group->button_group_style_flags;
    bool override_variant = (flags & CUI_BRIDGE_BUTTON_GROUP_OVERRIDE_VARIANT_V1) != 0;
    uint32_t shared_mask = group->button_paints ? group->button_paints->mask : 0;
    bool styled = shared_mask != 0;
    bool has_backgrounds = group->state_backgrounds != NULL;
    for (uint32_t slot = group->first_child; slot; slot = app->nodes[slot].next_sibling) {
        cui_bridge_node_record *child = &app->nodes[slot];
        size_t index = frame.count++;
        frame.slots[index] = slot;
        frame.selected[index] = child->checked;
        bindings[index] = (bridge_button_group_click_binding){&frame, index};
        cui_bridge_button_variant variant = override_variant ? group->variant : child->variant;
        cui_button_options options = bridge_button_options(app, child, variant, 0, child->disabled);
        options.on_click_event = bridge_button_group_click;
        options.action_user = &bindings[index];
        workspace->group.items[index] = (cui_button_group_styled_item){
            .id = child->id, .label = cui_string(child->text), .options = options};
        paints[index] = (bridge_button_group_paint){group->button_paints, child->button_paints};
        uint32_t local_mask = child->button_paints ? child->button_paints->mask : 0;
        workspace->styles[index] = bridge_button_styles(
            shared_mask | local_mask, bridge_button_group_paint_layer, &paints[index]);
        styled |= local_mask != 0;
        if (backgrounds_enabled) {
            draw_v2->backgrounds[index] =
                bridge_state_backgrounds(group->state_backgrounds, child->state_backgrounds);
            has_backgrounds |= child->state_backgrounds != NULL;
        }
    }
    cui_button_group_style_options options = {
        .behavior = {.disabled = group->disabled,
                     .vertical = group->button_group_vertical,
                     .accessibility_label = cui_string(group->text)},
        .compact = (flags & CUI_BRIDGE_BUTTON_GROUP_COMPACT_V1) != 0,
        .outline = (flags & CUI_BRIDGE_BUTTON_GROUP_OUTLINE_V1) != 0,
        .design_size = (cui_design_size)group->size};
    if (shell) {
        options.box = (cui_box){.max_width = shell->max_width,
                                .padding = shell->padding,
                                .radius = shell->radius,
                                .gap = shell->row_gap,
                                .background = bridge_rgba_color(shell->background_rgba),
                                .border = bridge_rgba_color(shell->border_rgba),
                                .border_width = shell->border_width};
        /* These two hosts have known viewport-sized content even though their
         * Core boxes use GROW and do not clip intrinsic children. */
        bool at_root = group->own_slot == app->root;
        bool below_root_column =
            group->parent == app->root && app->nodes[app->root].kind == CUI_BRIDGE_COLUMN;
        if (wrap && (at_root || below_root_column)) {
            float width = fmaxf(1, app->width - (below_root_column ? 32 : 0));
            options.box.max_width = shell->max_width > 0 ? fminf(width, shell->max_width) : width;
        }
    }
    const cui_button_surface_styles *styles = styled ? workspace->styles : NULL;
    cui_button_focus_mode focus_mode = (cui_button_focus_mode)group->button_focus_mode;
    cui_button_group_surface_v2_options paint = {
        .styles = styles,
        .backgrounds = backgrounds_enabled && has_backgrounds ? draw_v2->backgrounds : NULL,
        .focus_mode = focus_mode};
    bool submitted;
    if (wrap)
        submitted = cui_button_group_wrap_ex(
            app->ui, group->id, &app->theme, workspace->group.items, frame.selected, frame.count,
            &draw_v2->workspace, options, shell->segment_width, paint, NULL);
    else if (paint.backgrounds)
        submitted = cui_button_group_surface_ex_v2(
            app->ui, group->id, &app->theme, workspace->group.items, frame.selected, frame.count,
            &draw_v2->workspace, options, paint, NULL);
    else
        submitted = cui_button_group_surface_ex(app->ui, group->id, &app->theme,
                                                workspace->group.items, frame.selected, frame.count,
                                                styles, workspace, options, focus_mode, NULL);
    if (!submitted) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    for (uint32_t slot = group->first_child; slot; slot = app->nodes[slot].next_sibling)
        bridge_apply_shadows(app, &app->nodes[slot]);
}
static void bridge_render_notification_slot(cui_bridge_node_record *card, uint32_t role,
                                            float width) {
    cui_bridge_app *app = card->owner;
    uint32_t slot = bridge_notification_slot(card, role);
    if (!slot)
        return;
    cui_bridge_node_record *child = &app->nodes[slot];
    bool disabled = child->disabled;
    for (uint32_t ancestor = card->own_slot; ancestor; ancestor = app->nodes[ancestor].parent)
        disabled = disabled || app->nodes[ancestor].disabled;
    if (!child->notification_slot_role) {
        bridge_render_button(app, slot, child, (cui_size){.width = width}, disabled, NULL);
    } else {
        bool previous = app->render_disabled;
        float previous_width = app->notification_slot_width;
        bool previous_ending = app->notification_slot_ending;
        const cui_notification_entry *entry = bridge_notification_entry(app, card->id);
        app->render_disabled = previous || disabled;
        app->notification_slot_width = width;
        app->notification_slot_ending = entry && entry->phase == CUI_NOTIFICATION_ENDING;
        cui_begin_box(
            app->ui, child->id,
            (cui_box){.width = width, .fixed_width = true, .gap = child->gap, .inert = disabled});
        if (child->text_defaults.font_size || child->text_defaults.custom_color)
            (void)cui_set_text_defaults(app->ui, child->text_defaults);
        for (uint32_t at = child->first_child; at; at = app->nodes[at].next_sibling)
            bridge_render_node(app, at);
        cui_end_box(app->ui);
        app->render_disabled = previous;
        app->notification_slot_width = previous_width;
        app->notification_slot_ending = previous_ending;
    }
    bridge_apply_shadows(app, child);
}
static void bridge_render_notification_body(void *user, float width) {
    bridge_render_notification_slot(user, CUI_BRIDGE_NOTIFICATION_BODY_V1, width);
}
static void bridge_render_notification_action(void *user, float width) {
    bridge_render_notification_slot(user, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1, width);
}
static bool bridge_notification_card_style(const void *user, cui_notification_card_style *out) {
    const cui_bridge_node_record *node = user;
    const cui_bridge_notification_card_style_v1 *style = node->notification_card_style;
    if (!style)
        return false;
    uint32_t fields = style->fields;
    *out = (cui_notification_card_style){
        .custom_fill = (fields & CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1) != 0,
        .custom_border_color = (fields & CUI_BRIDGE_NOTIFICATION_CARD_BORDER_COLOR_V1) != 0,
        .custom_border_width = (fields & CUI_BRIDGE_NOTIFICATION_CARD_BORDER_WIDTH_V1) != 0,
        .custom_corners = (fields & CUI_BRIDGE_NOTIFICATION_CARD_CORNERS_V1) != 0};
    if (out->custom_fill)
        out->fill = bridge_rgba_color(style->fill_rgba);
    if (out->custom_border_color)
        out->border = bridge_rgba_color(style->border_rgba);
    if (out->custom_border_width)
        out->border_width = (float)style->border_width;
    if (out->custom_corners)
        out->corners = (cui_corner_radii){style->top_left, style->top_right, style->bottom_left,
                                          style->bottom_right};
    return true;
}
static bool bridge_notification_close_style(const void *user, cui_notification_close_style *out) {
    const cui_bridge_node_record *node = user;
    const cui_bridge_notification_close_style_v1 *style = node->notification_close_style;
    if (!style)
        return false;
    uint32_t fields = style->fields;
    *out = (cui_notification_close_style){
        .custom_fill = {(fields & CUI_BRIDGE_NOTIFICATION_CLOSE_FILL_V1) != 0,
                        (fields & CUI_BRIDGE_NOTIFICATION_CLOSE_HOVER_V1) != 0,
                        (fields & CUI_BRIDGE_NOTIFICATION_CLOSE_PRESSED_V1) != 0},
        .custom_icon_color = (fields & CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_COLOR_V1) != 0,
        .custom_focus_color = (fields & CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_COLOR_V1) != 0,
        .custom_cursor = (fields & CUI_BRIDGE_NOTIFICATION_CLOSE_CURSOR_V1) != 0,
        .custom_corners = (fields & CUI_BRIDGE_NOTIFICATION_CLOSE_CORNERS_V1) != 0};
    if (out->custom_fill[0])
        out->fill[0] = bridge_rgba_color(style->fill_rgba);
    if (out->custom_fill[1])
        out->fill[1] = bridge_rgba_color(style->hover_rgba);
    if (out->custom_fill[2])
        out->fill[2] = bridge_rgba_color(style->pressed_rgba);
    if (out->custom_icon_color)
        out->icon_color = bridge_rgba_color(style->icon_rgba);
    if (out->custom_focus_color)
        out->focus_color = bridge_rgba_color(style->focus_rgba);
    if (out->custom_cursor)
        out->cursor = (cui_cursor)style->cursor;
    if (out->custom_corners)
        out->corners = (cui_corner_radii){style->top_left, style->top_right, style->bottom_left,
                                          style->bottom_right};
    if (fields & CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_MODE_V1)
        out->focus_mode = (cui_button_focus_mode)style->focus_mode;
    if (fields & CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_V1)
        out->icon = cui_string(style->icon_key);
    return true;
}
static bool bridge_notification_card_shadows(const void *user, cui_notification_card_shadows *out) {
    const cui_bridge_node_record *node = user;
    const cui_bridge_box_shadows_v1 *style = bridge_target_style(node, CUI_BRIDGE_SHADOW_CARD);
    if (!style)
        return false;
    out->count = style->count;
    out->radii = bridge_shadow_radii(style);
    for (size_t i = 0; i < out->count; ++i)
        out->layers[i] = bridge_shadow_layer(style->layers[i]);
    return true;
}
typedef struct {
    cui_bridge_node_record *owner;
    uint32_t slot;
    cui_dialog_slot_kind role;
} bridge_dialog_slot;

static void bridge_render_dialog_slot(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    const bridge_dialog_slot *slot = user;
    cui_bridge_node_record *owner = slot->owner;
    cui_bridge_app *app = owner->owner;
    bool previous = app->render_disabled;
    app->render_disabled = previous || owner->disabled;
    if (slot->role == CUI_DIALOG_BODY) {
        /* Existing direct Dialog children and the named Body share one scroll viewport. */
        for (uint32_t child = owner->first_child; child; child = app->nodes[child].next_sibling)
            if (!app->nodes[child].dialog_slot_role || child == slot->slot) {
                app->render_disabled = previous || owner->disabled ||
                                       (child == slot->slot && app->nodes[child].disabled);
                bridge_render_node(app, child);
            }
    } else if (slot->role != CUI_DIALOG_FOOTER) {
        app->render_disabled |= app->nodes[slot->slot].disabled;
        bridge_render_node(app, slot->slot);
    } else if (slot->slot) {
        cui_bridge_node_record *footer = &app->nodes[slot->slot];
        bool disabled = app->render_disabled || footer->disabled;
        cui_dialog_slot_style_v1 style;
        float gap = footer->gap;
        if (!gap && cui_dialog_slot_style_v1_get(frame, CUI_DIALOG_FOOTER, &style))
            gap = style.gap;
        cui_begin_box(ui, footer->id,
                      (cui_box){.row = true, .gap = gap, .align_y = CUI_ALIGN_CENTER});
        for (uint32_t child = footer->first_child; child; child = app->nodes[child].next_sibling) {
            cui_bridge_node_record *button = &app->nodes[child];
            app->render_disabled = disabled || !owner->surface_state.overlay.open;
            if (button->dialog_action) {
                bridge_render_button(app, child, button, (cui_size){0},
                                     app->render_disabled || button->disabled, frame);
                bridge_apply_shadows(app, button);
            } else {
                bridge_render_node(app, child);
            }
        }
        cui_end_box(ui);
        bridge_apply_shadows(app, footer);
    } else {
        cui_id id = owner->surface_state.overlay.id;
        (void)cui_dialog_builtin_action(
            ui, frame, &app->theme, cui_surface_part_id(id, 3), cui_string("Cancel"),
            CUI_DIALOG_CANCEL,
            (cui_button_options){.variant = CUI_BUTTON_OUTLINE, .disabled = app->render_disabled});
        (void)cui_dialog_builtin_action(
            ui, frame, &app->theme, cui_surface_part_id(id, 2), cui_string("Confirm"),
            CUI_DIALOG_CONFIRM,
            (cui_button_options){.variant = CUI_BUTTON_DANGER, .disabled = app->render_disabled});
    }
    app->render_disabled = previous;
}

static void bridge_render_composed_dialog(cui_bridge_app *app, cui_bridge_node_record *node,
                                          cui_surface_options options, cui_str title,
                                          cui_str detail, cui_dialog_close_evidence *out) {
    if (!node->surface_state.overlay.open)
        return;
    const cui_bridge_dialog_config_v1 *config = &node->dialog->config;
    uint32_t flags = config->flags;
    options.margin = fminf(config->margin > 0 ? config->margin : 16,
                           fminf(options.viewport.w, options.viewport.h) * .49f);
    options.hide_close = node->disabled || (flags & CUI_BRIDGE_DIALOG_HIDE_CLOSE_V1);
    options.no_escape_dismiss = node->disabled || (flags & CUI_BRIDGE_DIALOG_NO_ESCAPE_DISMISS_V1);
    options.no_outside_dismiss =
        node->disabled || (flags & CUI_BRIDGE_DIALOG_NO_OUTSIDE_DISMISS_V1);
    options.show_alert_close = (flags & CUI_BRIDGE_ALERT_DIALOG_SHOW_CLOSE_V1) != 0;
    options.alert_outside_dismiss = (flags & CUI_BRIDGE_ALERT_DIALOG_OUTSIDE_DISMISS_V1) != 0;
    options.layer = 100;
    for (uint32_t parent = node->parent; parent; parent = app->nodes[parent].parent)
        if (app->nodes[parent].kind == CUI_BRIDGE_DIALOG ||
            app->nodes[parent].kind == CUI_BRIDGE_ALERT_DIALOG)
            options.layer += 2;
    cui_dialog_sizing_v1 sizing;
    if (!cui_dialog_sizing_default_v1(options, &sizing)) {
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
        return;
    }
    if (config->width > 0)
        sizing.width = config->width;
    if (config->height > 0) {
        sizing.mode = CUI_SCROLL_BODY_EXPLICIT;
        sizing.requested_height =
            fminf(sizing.max_height, fmaxf(sizing.min_height, config->height));
    }
    if (flags & CUI_BRIDGE_DIALOG_CENTERED_V1)
        sizing.placement = CUI_DIALOG_CENTERED;

    cui_dialog_composition_v1 content = {.struct_size = sizeof content,
                                         .version = CUI_DIALOG_COMPOSITION_VERSION_1,
                                         .name = title,
                                         .description = detail};
    cui_dialog_refinement_v1 refinement = node->dialog->style;
    if (node->kind == CUI_BRIDGE_ALERT_DIALOG) {
        content.present |= 1u << CUI_DIALOG_FOOTER;
        refinement.struct_size = sizeof refinement;
        refinement.version = CUI_DIALOG_COMPOSITION_VERSION_1;
        cui_dialog_slot_style_v1 *footer = &refinement.slots[CUI_DIALOG_FOOTER];
        if (!(footer->fields & CUI_DIALOG_STYLE_ALIGN_X)) {
            footer->fields |= CUI_DIALOG_STYLE_ALIGN_X;
            footer->align_x = CUI_ALIGN_CENTER;
        }
    }
    if (refinement.version)
        content.refinement = &refinement;
    bridge_dialog_slot slots[CUI_DIALOG_SLOT_COUNT] = {0};
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
        uint32_t role = app->nodes[child].dialog_slot_role;
        if (role)
            slots[role - 1].slot = child;
        content.present |= 1u << (role ? role - 1 : CUI_DIALOG_BODY);
    }
    for (unsigned i = 0; i < CUI_DIALOG_SLOT_COUNT; ++i)
        if (content.present & (1u << i)) {
            slots[i].owner = node;
            slots[i].role = (cui_dialog_slot_kind)i;
            content.slots[i] = (cui_dialog_slot){bridge_render_dialog_slot, &slots[i]};
        }
    const cui_dialog_close_observer observer = {
        .completed = out,
        .decide = flags & CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1 ? bridge_dialog_decide : NULL,
        .user = node};
    cui_dialog_submit_result result = cui_dialog_compose_observed(
        app->ui, &app->theme, &node->dialog->layout, options, &sizing, &content, &observer);
    if (!result.valid)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
    else if (result.submitted)
        bridge_apply_target(app, node->surface_state.overlay.id,
                            bridge_target_style(node, CUI_BRIDGE_SHADOW_POPUP));
}
static bool bridge_sheet_decide(void *user, const cui_dialog_close_evidence *evidence) {
    const cui_bridge_node_record *node = user;
    if (evidence->cause == CUI_DIALOG_CLOSE_CAUSE_REQUEST)
        return true;
    if (node->disabled)
        return false;
    uint32_t cause;
    switch (evidence->cause) {
    case CUI_DIALOG_CLOSE_CAUSE_ICON:
        cause = CUI_BRIDGE_SHEET_DISMISS_CLOSE_V1;
        break;
    case CUI_DIALOG_CLOSE_CAUSE_ESCAPE:
        cause = CUI_BRIDGE_SHEET_DISMISS_ESCAPE_V1;
        break;
    case CUI_DIALOG_CLOSE_CAUSE_OUTSIDE_PRESS:
        cause = CUI_BRIDGE_SHEET_DISMISS_OUTSIDE_PRESS_V1;
        break;
    default:
        return false;
    }
    cui_bridge_app *app = node->owner;
    bridge_enqueue_event(
        app, node->own_slot, cui_frame_sequence(app->ui), CUI_BRIDGE_EVENT_REQUEST,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_SHEET_DISMISS,
                                   .notification.sheet_dismiss =
                                       bridge_dialog_close_notice(evidence, cause)});
    return false;
}

static void bridge_render_sheet_header(cui_context *ui, const cui_theme *theme, void *user) {
    (void)ui;
    (void)theme;
    const bridge_panel_binding *binding = user;
    bridge_render_node(binding->app, binding->slot);
}
_Static_assert(sizeof(cui_bridge_popover_dismiss_notice_v1) ==
                       sizeof(cui_bridge_table_notification_v1) &&
                   _Alignof(cui_bridge_popover_dismiss_notice_v1) <=
                       _Alignof(cui_bridge_table_notification_v1),
               "Popover dismissal must preserve the V1 payload union");

static bool bridge_popover_requests_dismissal(const bridge_popover_owned *popover) {
    return popover && (popover->config.flags & CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1);
}

static void bridge_popover_dismiss_request(cui_bridge_node_record *node, uint64_t frame,
                                           size_t index,
                                           cui_bridge_popover_dismiss_notice_v1 notice) {
    if (notice.source)
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1;
    if (index != SIZE_MAX && (uint32_t)index == index) {
        notice.flags |= CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1;
        notice.event_index = (uint32_t)index;
    }
    bridge_enqueue_event(
        node->owner, node->own_slot, frame, CUI_BRIDGE_EVENT_REQUEST,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_POPOVER_DISMISS,
                                   .notification.popover_dismiss = notice});
}

static bool bridge_popover_decide(void *user, const cui_popover_dismiss_request_v1 *request) {
    cui_bridge_node_record *node = user;
    if (request->cause == CUI_POPOVER_DISMISS_REQUEST_V1)
        return true; /* An explicit owner close keeps the existing lifecycle. */
    if (node->disabled)
        return false;

    cui_bridge_popover_dismiss_notice_v1 notice = {.result = (uint8_t)request->close_result,
                                                   .modifiers = request->modifiers};
    switch (request->cause) {
    case CUI_POPOVER_DISMISS_CLOSE_BUTTON_V1:
        notice.cause = CUI_BRIDGE_POPOVER_DISMISS_CLOSE_BUTTON_V1;
        break;
    case CUI_POPOVER_DISMISS_ESCAPE_V1:
        notice.cause = CUI_BRIDGE_POPOVER_DISMISS_ESCAPE_V1;
        break;
    case CUI_POPOVER_DISMISS_OUTSIDE_PRESS_V1:
        notice.cause = CUI_BRIDGE_POPOVER_DISMISS_OUTSIDE_PRESS_V1;
        break;
    default:
        return false;
    }
    if (request->event.flags & CUI_COMPONENT_EVENT_HAS_SOURCE)
        notice.source = (uint8_t)request->event.source;
    if (notice.source == CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1) {
        notice.x = request->pointer.x;
        notice.y = request->pointer.y;
    }
    size_t index = request->event.flags & CUI_COMPONENT_EVENT_HAS_INDEX ? request->event.event_index
                                                                        : SIZE_MAX;
    bridge_popover_dismiss_request(node, cui_frame_sequence(node->owner->ui), index, notice);
    return false;
}

static void bridge_render_surface(cui_bridge_app *app, uint32_t slot,
                                  cui_bridge_node_record *node) {
    cui_context *ui = app->ui;
    cui_surface_state *state = &node->surface_state;
    cui_surface_options options = {.viewport = {0, 0, app->width, app->height},
                                   .scrollbar_style = node->scrollbar_style};
    bool nonmodal_sheet = node->sheet && (node->sheet->flags & CUI_BRIDGE_SHEET_NONMODAL_V1);
    bool guarded_sheet = node->sheet && (node->sheet->flags & CUI_BRIDGE_SHEET_DISMISS_REQUESTS_V1);
    bridge_panel_binding header = {app, 0};
    uint32_t footer = 0;
    if (node->kind == CUI_BRIDGE_SHEET)
        for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling) {
            const cui_bridge_node_record *part = &app->nodes[child];
            if (!part->first_child)
                continue;
            if (part->sheet_slot == BRIDGE_SHEET_HEADER)
                header.slot = child;
            if (part->sheet_slot == BRIDGE_SHEET_FOOTER)
                footer = child;
        }
    if (node->sheet) {
        const cui_bridge_sheet_config_v1 *sheet = node->sheet;
        options.edge = (cui_sheet_edge)sheet->edge;
        options.width = sheet->thickness;
        options.height = sheet->thickness;
        options.sheet_animation_seconds = sheet->animation_seconds;
        options.no_sheet_resize = (sheet->flags & CUI_BRIDGE_SHEET_NO_RESIZE_V1) != 0;
        options.hide_close = (sheet->flags & CUI_BRIDGE_SHEET_HIDE_CLOSE_V1) != 0;
        options.no_escape_dismiss = (sheet->flags & CUI_BRIDGE_SHEET_NO_ESCAPE_DISMISS_V1) != 0;
        options.no_outside_dismiss = (sheet->flags & CUI_BRIDGE_SHEET_NO_OUTSIDE_DISMISS_V1) != 0;
        options.reduced_motion = (sheet->flags & CUI_BRIDGE_SHEET_REDUCED_MOTION_V1) != 0;
    }
    cui_str title = cui_string(node->text), detail = cui_string(node->detail);
    cui_bridge_node_record *anchor = bridge_node(app, node->anchor);
    const cui_bridge_popover_config_v1 *config = node->popover ? &node->popover->config : NULL;
    if (config)
        options.popover_appearance = CUI_POPOVER_APPEARANCE_SOURCE;
    if (node->popover_style) {
        options.popover_appearance =
            bridge_popover_appearance(node->popover_style->appearance, options.popover_appearance);
        options.popover_refinement = bridge_popover_refinement(node->popover_style);
    }
    bool can_toggle = config && (config->flags & CUI_BRIDGE_POPOVER_SECONDARY_TRIGGER_V1) &&
                      anchor && !node->disabled && state->pending_close == CUI_SURFACE_NONE &&
                      cui_pointer_scope_allowed(ui, 0);
    bool request_dismissal = bridge_popover_requests_dismissal(node->popover);
    bool admitted = false;
    cui_dialog_close_evidence evidence = {0};
    if (node->dialog) {
        bridge_render_composed_dialog(app, node, options, title, detail, &evidence);
    } else if (config) {
        if (anchor) {
            if (anchor->popover_bounds_frame == app->last_core_frame - 1)
                options.anchor = anchor->tracked_popover_anchor;
            anchor->popover_measure_frame = app->last_core_frame;
            app->popover_anchor_requested = true;
        }
        options.width = config->width;
        options.height = config->height;
        options.margin = config->margin;
        options.hide_close = (config->flags & CUI_BRIDGE_POPOVER_HIDE_CLOSE_V1) != 0;
        options.no_escape_dismiss = (config->flags & CUI_BRIDGE_POPOVER_NO_ESCAPE_DISMISS_V1) != 0;
        options.no_outside_dismiss =
            (config->flags & CUI_BRIDGE_POPOVER_NO_OUTSIDE_DISMISS_V1) != 0;
        if (anchor && state->overlay.open && options.anchor.w > 0 && options.anchor.h > 0) {
            cui_popover_position position = {
                .mode = CUI_POPOVER_POSITION_ANCHOR,
                .anchor = (cui_popover_anchor)config->anchor,
                .reference_rem = config->reference_rem,
                .offset = config->offset,
                .custom_offset = (config->flags & CUI_BRIDGE_POPOVER_CUSTOM_OFFSET_V1) != 0,
                .arrow = (config->flags & CUI_BRIDGE_POPOVER_ARROW_V1) != 0};
            cui_popover_outside_focus focus =
                config->flags & CUI_BRIDGE_POPOVER_KEEP_POINTER_FOCUS_V1
                    ? CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER
                    : CUI_POPOVER_OUTSIDE_FOCUS_RESTORE_TRIGGER;
            if (request_dismissal) {
                cui_popover_control_v1 policy = {.trigger = anchor->id,
                                                 .open = true,
                                                 .on_dismiss = bridge_popover_decide,
                                                 .user = node};
                admitted = cui_popover_begin_controlled_v1(ui, &app->theme, state, title, detail,
                                                           options, position, focus, policy)
                               .submitted;
            } else {
                admitted = cui_popover_begin_with_outside_focus(ui, &app->theme, state, title,
                                                                detail, options, position, focus);
            }
        } else if (state->pending_close != CUI_SURFACE_NONE) {
            (void)cui_base_surface_update(ui, state, options);
        }
    } else if (node->kind == CUI_BRIDGE_ALERT_DIALOG) {
        cui_alert_dialog_observed(ui, &app->theme, state, title, detail, cui_string("Confirm"),
                                  cui_string("Cancel"), options, &evidence);
    } else if (header.slot || nonmodal_sheet || guarded_sheet || node->sheet_insets ||
               node->sheet_style) {
        cui_sheet_composition_v1 composition = {
            .nonmodal = nonmodal_sheet,
            .header = header.slot ? bridge_render_sheet_header : NULL,
            .header_user = &header,
        };
        if (node->sheet_insets)
            composition.presentation.insets = *node->sheet_insets;
        if (node->sheet_style)
            composition.presentation.style = *node->sheet_style;
        const cui_dialog_close_observer observer = {.decide = bridge_sheet_decide, .user = node};
        admitted = cui_sheet_begin_observed(ui, &app->theme, state, title, detail, options,
                                            composition, guarded_sheet ? &observer : NULL);
    } else {
        if (anchor)
            options.anchor = cui_bounds(ui, anchor->id);
        admitted = cui_surface_begin_observed(ui, &app->theme, state, title, detail, options,
                                              node->kind == CUI_BRIDGE_DIALOG ? &evidence : NULL);
    }
    if (admitted) {
        if (node->kind == CUI_BRIDGE_POPOVER || node->kind == CUI_BRIDGE_SHEET)
            bridge_apply_target(app, state->overlay.id,
                                bridge_target_style(node, CUI_BRIDGE_SHADOW_POPUP));
        size_t first_body_semantic = 0;
        if (node->popover_focus_pending)
            (void)cui_semantics(ui, &first_body_semantic);
        for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
            if (!app->nodes[child].sheet_slot)
                bridge_render_node(app, child);
        if (footer) {
            cui_surface_footer_begin(ui, &app->theme);
            bridge_render_node(app, footer);
        }
        if (node->popover_focus_pending) {
            (void)cui_core_focus_enter(ui, state->overlay.id, first_body_semantic);
            node->popover_focus_pending = false;
        }
        cui_surface_end(ui);
        if (config && anchor) {
            anchor->popover_link_frame = app->last_core_frame;
            anchor->popover_link_slot = slot;
        }
    }
    cui_surface_result result = cui_surface_take_result(state);
    if (result != CUI_SURFACE_NONE) {
        node->popover_focus_pending = false;
        bridge_surface_close(app, slot, result, &evidence);
    } else if (can_toggle) {
        node->popover->secondary_frame = app->last_core_frame;
        node->popover->secondary_pressed = false;
    }
}

static bool bridge_collect_popover_secondary_presses(cui_bridge_app *app) {
    if (!app->popover_anchor_requested)
        return false;
    size_t event_count, semantic_count;
    cui_context *ui = app->ui;
    const cui_event *events = cui_frame_events(ui, &event_count);
    const cui_semantic *semantics = cui_semantics(ui, &semantic_count);
    bool pressed = false;
    for (size_t i = 0; i < event_count; ++i) {
        if (events[i].type != CUI_EVENT_POINTER_DOWN ||
            events[i].pointer_button != CUI_POINTER_SECONDARY || cui_event_consumed(ui, i))
            continue;
        cui_id target = cui_event_target(ui, i);
        if (!target)
            continue;
        for (uint32_t slot = 1; slot <= app->max_nodes; ++slot) {
            cui_bridge_node_record *node = &app->nodes[slot];
            if (!node->popover || node->popover->secondary_frame != app->last_core_frame)
                continue;
            cui_bridge_node_record *anchor = bridge_node(app, node->anchor);
            if (!anchor || anchor->id != target)
                continue;
            for (size_t j = 0; j < semantic_count; ++j)
                if (semantics[j].id == target && !semantics[j].disabled &&
                    !semantics[j].details.blocks_pointer_activation &&
                    cui_event_hovered(ui, i, target) && cui_consume_event(ui, i)) {
                    if (node->surface_state.overlay.open &&
                        bridge_popover_requests_dismissal(node->popover)) {
                        if (!node->popover->secondary_pressed)
                            bridge_popover_dismiss_request(
                                node, app->last_core_frame, i,
                                (cui_bridge_popover_dismiss_notice_v1){
                                    .cause = CUI_BRIDGE_POPOVER_DISMISS_SECONDARY_TRIGGER_V1,
                                    .result = CUI_BRIDGE_SURFACE_CLOSED,
                                    .source = CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1,
                                    .modifiers = events[i].modifiers,
                                    .x = events[i].x,
                                    .y = events[i].y});
                    } else {
                        pressed = true;
                    }
                    node->popover->secondary_pressed = true;
                    break;
                }
            break;
        }
    }
    return pressed;
}

static void bridge_apply_popover_secondary_presses(cui_bridge_app *app) {
    for (uint32_t slot = 1; slot <= app->max_nodes; ++slot) {
        cui_bridge_node_record *node = &app->nodes[slot];
        if (!node->popover || node->popover->secondary_frame != app->last_core_frame ||
            !node->popover->secondary_pressed)
            continue;
        if (node->surface_state.overlay.open) {
            if (bridge_popover_requests_dismissal(node->popover))
                continue;
            node->popover_focus_pending = false;
            cui_surface_request_close(app->ui, &node->surface_state, CUI_SURFACE_CLOSED);
        } else {
            cui_bridge_node_record *anchor = bridge_node(app, node->anchor);
            if (!anchor)
                continue;
            cui_surface_open(app->ui, &node->surface_state, anchor->id);
            node->popover_focus_pending =
                (node->popover->config.flags & CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1) != 0;
        }
    }
}

static void bridge_link_popovers(cui_bridge_app *app) {
    if (!app->popover_anchor_requested)
        return;
    /* Anchor nodes can follow the Popover in the retained tree. */
    for (uint32_t slot = 1; slot <= app->max_nodes; ++slot) {
        cui_bridge_node_record *trigger = &app->nodes[slot];
        if (!trigger->live || trigger->popover_link_frame != app->last_core_frame ||
            !trigger->popover_link_slot)
            continue;
        const cui_bridge_node_record *popover = &app->nodes[trigger->popover_link_slot];
        (void)cui_popover_link_trigger(app->ui, &popover->surface_state, trigger->id, true);
    }
}

static void bridge_measure_popover_anchors(cui_bridge_app *app) {
    if (!app->popover_anchor_requested)
        return;
    for (uint32_t slot = 1; slot <= app->max_nodes; ++slot) {
        cui_bridge_node_record *anchor = &app->nodes[slot];
        if (!anchor->live || anchor->popover_measure_frame != app->last_core_frame)
            continue;
        cui_rect bounds = {0}, previous = anchor->tracked_popover_anchor;
        (void)cui_core_completed_box_bounds(app->ui, anchor->id, &bounds);
        bool newly_measured = anchor->popover_bounds_frame != app->last_core_frame - 1;
        anchor->tracked_popover_anchor = bounds;
        anchor->popover_bounds_frame = app->last_core_frame;
        if (newly_measured || bounds.x != previous.x || bounds.y != previous.y ||
            bounds.w != previous.w || bounds.h != previous.h)
            cui_invalidate(app->ui);
    }
}

static void bridge_schedule_presentation(cui_bridge_app *app, double wake_seconds) {
    if (wake_seconds > 0 &&
        (!app->presentation_wake_seconds || wake_seconds < app->presentation_wake_seconds))
        app->presentation_wake_seconds = wake_seconds;
}

static void bridge_suppress_edit_keys(cui_context *ui, const cui_bridge_node_record *node) {
    const bridge_edit_shortcuts *shortcuts = node->suppressed_edit_keys;
    if (!shortcuts || node->disabled)
        return;
    cui_id target =
        node->kind == CUI_BRIDGE_INPUT_GROUP ? bridge_input_group_field_id(node->id) : node->id;
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_event *event = &events[i];
        uint32_t key = (uint32_t)event->key;
        if (event->type == CUI_EVENT_KEY_DOWN && !event->ime_composing &&
            !event->prefer_character_input && key <= CUI_BRIDGE_KEY_PAGE_DOWN &&
            event->modifiers <= 15 && (shortcuts->modifier_masks[key] & (1u << event->modifiers)) &&
            cui_event_target(ui, i) == target && !cui_event_consumed(ui, i))
            (void)cui_consume_event(ui, i);
    }
}

static bool bridge_render_date_actions(cui_bridge_app *app, cui_bridge_node_record *node,
                                       cui_date_picker_options options,
                                       cui_picker_trigger_format *format,
                                       cui_date_picker_presentation_v1 presentation,
                                       cui_picker_popup_view view, cui_picker_popup_trace *trace) {
    bridge_date_actions *actions = node->date_actions;
    cui_date_picker_value value = {.dates = node->date_selection,
                                   .shape = node->date_picker_range ? CUI_DATE_PICKER_RANGE
                                                                    : CUI_DATE_PICKER_SINGLE};
    cui_date_picker_preset presets[CUI_BRIDGE_DATE_PICKER_PRESET_LIMIT_V1];
    size_t count = 0;
    for (uint32_t i = 0; i < actions->preset_count; ++i) {
        const bridge_date_preset *p = &actions->presets[i];
        if (p->value.shape == value.shape &&
            bridge_date_range_available(node->date_availability, p->value.dates))
            presets[count++] = (cui_date_picker_preset){
                .id = p->id, .label = {p->label, p->label_length}, .value = p->value};
    }
    actions->state.picker = node->date_picker_state;
    cui_date_picker_actions_result result = cui_picker_date_actions_styled(
        app->ui, node->id, &app->theme, cui_string(node->text), &actions->state, &value,
        (cui_date_picker_actions_options){
            .picker = options,
            .calendar = {.behavior = {.range_validation =
                                          node->date_availability
                                              ? CUI_CALENDAR_VALIDATE_RANGE_ENDPOINTS
                                              : CUI_CALENDAR_VALIDATE_ACTIVATED_DATE}},
            .presets = presets,
            .preset_count = count,
            .clear_id = actions->clear_id,
            .clear_label = {actions->clear_label, actions->clear_label_length},
            .cleanable = actions->cleanable != 0,
            .delete_policy = (cui_date_picker_delete_policy)actions->delete_policy,
            .preset_policy = node->date_availability ? CUI_DATE_PICKER_PRESET_MATCH_SHAPE_ENABLED
                                                     : CUI_DATE_PICKER_PRESET_MATCH_SHAPE},
        format, presentation, true, view, trace);
    node->date_picker_state = actions->state.picker;
    node->date_selection = value.dates;
    return result.changed;
}

static uint8_t bridge_color_popup_reason(cui_color_picker_popup_cause cause) {
    switch (cause) {
    case CUI_COLOR_PICKER_POPUP_TRIGGER:
        return CUI_BRIDGE_COLOR_PICKER_POPUP_TRIGGER_V1;
    case CUI_COLOR_PICKER_POPUP_ESCAPE:
        return CUI_BRIDGE_COLOR_PICKER_POPUP_ESCAPE_V1;
    case CUI_COLOR_PICKER_POPUP_OUTSIDE:
        return CUI_BRIDGE_COLOR_PICKER_POPUP_OUTSIDE_V1;
    case CUI_COLOR_PICKER_POPUP_SWATCH:
        return CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1;
    case CUI_COLOR_PICKER_POPUP_HEX:
        return CUI_BRIDGE_COLOR_PICKER_POPUP_HEX_V1;
    default:
        return 0;
    }
}

static void bridge_color_popup_notice(cui_bridge_app *app, uint32_t slot,
                                      cui_bridge_event_type type,
                                      const cui_component_event_metadata *event,
                                      cui_bridge_color_picker_popup_notice_v1 notice) {
    uint64_t frame = cui_frame_sequence(app->ui);
    bridge_activation_evidence evidence = bridge_copy_activation_evidence(frame, event);
    notice.source = (uint8_t)evidence.source;
    notice.flags = (uint8_t)evidence.flags;
    notice.event_index = evidence.event_index;
    bridge_enqueue_event(
        app, slot, frame, type,
        (cui_bridge_event_payload){.payload_kind = CUI_BRIDGE_PAYLOAD_COLOR_PICKER_POPUP,
                                   .notification.color_picker_popup = notice});
}

static void bridge_render_color_picker(cui_bridge_app *app, uint32_t slot,
                                       cui_bridge_node_record *node) {
    float width = node->visual_width > 0 ? node->visual_width : 240;
    bridge_color_popup *popup = node->color_popup;
    if (!popup) {
        if (cui_color_picker(app->ui, node->id, &app->theme, &node->color_state, &node->color,
                             (cui_color_picker_options){
                                 .alpha = true, .disabled = node->disabled, .width = width})) {
            node->value = bridge_pack_color(node->color);
            bridge_change(app, slot);
        }
        return;
    }

    /* The shared popup requires room for its panel. Keep the closed trigger
     * available to layout while the host is smaller than this minimum. */
    bool too_small = app->width < 28 || app->height < 28;
    cui_color_picker_popup_options options = {
        .viewport = {0, 0, fmaxf(28, app->width), fmaxf(28, app->height)},
        .palette = popup->palette_count ? popup->palette : NULL,
        .palette_count = popup->palette_count,
        .clipboard = &app->edit_clipboard,
        .width = fminf(width, app->width),
        .design_size = (cui_design_size)node->size,
        .disabled = node->disabled || too_small,
        .hsla_tab = (popup->flags & CUI_BRIDGE_COLOR_PICKER_POPUP_HSLA_V1) != 0};
    cui_color_picker_popup_result result = cui_color_picker_popup_private(
        app->ui, node->id, &app->theme, cui_string(node->text[0] ? node->text : node->key),
        &popup->state, options, (cui_color_picker_popup_handler){0}, true);
    if (result.outcome == CUI_COLOR_HSLA_ENTRY_ALLOCATION_FAILED)
        app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
    else if (result.outcome != CUI_COLOR_HSLA_ENTRY_OK || result.edit_error != CUI_EDIT_OK)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;

    uint32_t previous = bridge_pack_color(node->color);
    if (result.commit.cause || result.channels.applied_count) {
        node->color = cui_color_hsla_entry_private_color(result.value.color, true);
        node->value = bridge_pack_color(node->color);
        if (node->value != previous)
            bridge_change(app, slot);
    }
    if (!(popup->flags & CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1))
        return;
    if (result.transition.cause)
        bridge_color_popup_notice(app, slot, CUI_BRIDGE_EVENT_LIFECYCLE, &result.transition.event,
                                  (cui_bridge_color_picker_popup_notice_v1){
                                      .reason = bridge_color_popup_reason(result.transition.cause),
                                      .open = result.transition.open});
    if (result.commit.cause)
        bridge_color_popup_notice(
            app, slot, CUI_BRIDGE_EVENT_COMMIT, &result.commit.event,
            (cui_bridge_color_picker_popup_notice_v1){
                .reason = bridge_color_popup_reason(result.commit.cause),
                .previous_rgba = previous,
                .rgba = bridge_pack_color(node->color),
                .swatch_index = result.commit.cause == CUI_COLOR_PICKER_POPUP_SWATCH
                                    ? (uint32_t)result.commit.swatch
                                    : 0});
}

static void bridge_render_date_entry(cui_bridge_app *app, cui_bridge_node_record *node,
                                     cui_date_picker_options picker, cui_design_size size) {
    const cui_bridge_date_picker_entry_config_v1 *config = &node->date_entry->config;
    cui_str name = config->name_length
                       ? (cui_str){config->name, config->name_length}
                       : cui_string(node->date_picker_range ? "Date range text" : "Date text");
    cui_date_entry_options options = {
        .calendar = picker.calendar,
        .width = picker.width,
        .design_size = size,
        .clipboard = &app->edit_clipboard,
        .invalid_message = {config->invalid_message, config->invalid_message_length}};
    cui_id id = bridge_date_entry_id(node);
    cui_date_entry_result result =
        node->date_picker_range
            ? cui_date_range_entry(app->ui, id, &app->theme, name, &node->date_selection, options,
                                   (cui_date_selection_handler){0})
            : cui_date_entry(app->ui, id, &app->theme, name, &node->date_selection.start, options,
                             (cui_date_selection_handler){0});
    if (result.error != CUI_EDIT_OK)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
    if (result.changed)
        cui_calendar_init(&node->date_picker_state.calendar, node->date_selection.start);
}

static void bridge_render_date_picker(cui_bridge_app *app, uint32_t slot,
                                      cui_bridge_node_record *node) {
    const cui_bridge_date_presentation_v1 *display = node->date_presentation;
    cui_date_picker_options options = {.calendar = bridge_calendar_options(node),
                                       .viewport = {0, 0, app->width, app->height},
                                       .placeholder = cui_string(node->text),
                                       .disabled = node->disabled,
                                       .width = node->visual_width > 0 ? node->visual_width : 240};
    uint32_t flags = display ? display->flags : 0;
    cui_picker_trigger_format format = {
        .pattern = display ? (cui_str){display->pattern, display->pattern_length} : (cui_str){0}};
    cui_date_picker_presentation_v1 presentation = {
        .design_size = (cui_design_size)node->size,
        .minimal = (flags & CUI_BRIDGE_DATE_PRESENTATION_MINIMAL_V1) != 0,
        .hide_focus_ring = (flags & CUI_BRIDGE_DATE_PRESENTATION_HIDE_FOCUS_RING_V1) != 0};
    cui_picker_popup_trace trace = {0};
    bool capture = node->date_picker_popup_events && cui_frame_sequence(app->ui);
    cui_picker_trigger_format *formatter = display || node->date_picker_range ? &format : NULL;
    cui_picker_popup_trace *observer = capture ? &trace : NULL;
    const bool with_entry = node->date_entry != NULL;
    const cui_picker_popup_view view = {node->scrollbar_style, true};
    const cui_date_selection previous = node->date_selection;
    cui_date_picker_calendar_options calendar = {
        .behavior = {.range_validation = node->date_availability
                                             ? CUI_CALENDAR_VALIDATE_RANGE_ENDPOINTS
                                             : CUI_CALENDAR_VALIDATE_ACTIVATED_DATE}};
    if (with_entry) {
        cui_begin_box(app->ui, 0, (cui_box){.width = options.width, .gap = app->theme.gap});
        bridge_render_date_entry(app, node, options, presentation.design_size);
    }
    bool changed = node->date_actions
                       ? bridge_render_date_actions(app, node, options, formatter, presentation,
                                                    view, observer)
                       : cui_picker_date_picker_styled(
                             app->ui, node->id, &app->theme, cui_string(node->text),
                             &node->date_picker_state, &node->date_selection, options, calendar,
                             formatter, presentation, true, view, observer);
    if (with_entry) {
        cui_end_box(app->ui);
        changed = cui_date_compare(previous.start, node->date_selection.start) ||
                  cui_date_compare(previous.end, node->date_selection.end);
    }
    if (changed) {
        cui_date date = node->date_selection.start;
        node->value = (double)date.year * 10000 + date.month * 100 + date.day;
        bridge_change(app, slot);
    }
    if (node->date_picker_range_refocus && cui_frame_paint_enabled(app->ui)) {
        node->date_picker_range_refocus = false;
        if (node->date_picker_state.overlay.open)
            cui_focus(app->ui, cui_calendar_day_id(cui_date_picker_calendar_id(node->id),
                                                   node->date_picker_state.calendar.cursor));
    }
    if (trace.reason) {
        cui_date_picker_popup_event event;
        if (cui_picker_popup_finish(app->ui, node->id, node->date_picker_state.overlay.open, &trace,
                                    &event)
                .changed)
            bridge_date_picker_popup(app, slot, &event);
    }
}

static void bridge_render_date_time(cui_bridge_app *app, cui_bridge_node_record *node) {
    bridge_date_time *owned = node->date_time;
    const cui_bridge_date_time_picker_config_v1 *config = &owned->config;
    cui_date_time_preset presets[CUI_BRIDGE_DATE_PICKER_PRESET_LIMIT_V1];
    size_t count = 0;
    for (uint32_t i = 0; i < config->preset_count; ++i) {
        const bridge_date_time_preset *p = &owned->presets[i];
        if (cui_calendar_date_enabled(p->value.date,
                                      bridge_date_policy_options(node->date_availability)))
            presets[count++] = (cui_date_time_preset){.id = p->id,
                                                      .label = {p->label, p->label_length},
                                                      .date = p->value.date,
                                                      .time = p->value.time,
                                                      .has_time = p->has_time};
    }
    const cui_bridge_date_presentation_v1 *display = node->date_presentation;
    const uint32_t flags = display ? display->flags : 0;
    cui_date_picker_presentation_v1 presentation = {
        .pattern = display ? (cui_str){display->pattern, display->pattern_length} : (cui_str){0},
        .design_size = (cui_design_size)node->size,
        .minimal = (flags & CUI_BRIDGE_DATE_PRESENTATION_MINIMAL_V1) != 0,
        .hide_focus_ring = (flags & CUI_BRIDGE_DATE_PRESENTATION_HIDE_FOCUS_RING_V1) != 0};
    cui_bridge_time time = config->default_time;
    cui_date_time_picker_options options = {
        .picker = {.calendar = bridge_calendar_options(node),
                   .viewport = {0, 0, app->width, app->height},
                   .placeholder = cui_string(node->text),
                   .width = fminf(node->visual_width > 0 ? node->visual_width : 240, app->width),
                   .disabled = node->disabled},
        .calendar = {.presentation = {.month_toggle = true, .neighboring_days = true}},
        .precision = (cui_date_time_precision)config->precision,
        .twelve_hour = (config->flags & CUI_BRIDGE_DATE_TIME_TWELVE_HOUR_V1) != 0,
        .default_time = {time.hour, time.minute, time.second},
        .time_label = {config->time_label, config->time_label_length},
        .presets = presets,
        .preset_count = count,
        .clear_id = owned->clear_id,
        .clear_label = config->clear_label_length
                           ? (cui_str){config->clear_label, config->clear_label_length}
                           : cui_string("Clear date"),
        .cleanable = (config->flags & CUI_BRIDGE_DATE_TIME_CLEANABLE_V1) != 0,
        .delete_policy = (cui_date_picker_delete_policy)config->delete_policy,
        .preset_policy = node->date_availability ? CUI_DATE_PICKER_PRESET_MATCH_SHAPE_ENABLED
                                                 : CUI_DATE_PICKER_PRESET_MATCH_SHAPE};
    cui_date_time_picker_present_result result = cui_date_time_picker_present_scrollable_v1(
        app->ui, node->id, &app->theme, cui_string(node->text), &owned->state, &owned->value,
        options, presentation, node->scrollbar_style,
        (cui_date_time_picker_handlers){.selection = {bridge_date_time_change, node},
                                        .popup = {bridge_date_time_popup, node}});
    if (!result.selection.control.valid && app->frame_error == CUI_BRIDGE_OK)
        app->frame_error = CUI_BRIDGE_CORE_ERROR;
}

static bool bridge_hover_card_trigger_disabled(cui_context *ui,
                                               const cui_bridge_node_record *trigger) {
    if (trigger->disabled)
        return true;
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].id == trigger->id)
            return semantics[i].disabled;
    return false;
}

static void bridge_render_hover(cui_bridge_app *app, uint32_t slot, cui_bridge_node_record *node) {
    cui_bridge_node_record *trigger = bridge_node(app, node->anchor);
    if (!trigger)
        return;
    cui_context *ui = app->ui;
    cui_hover_options options = {.trigger = trigger->id,
                                 .viewport = {0, 0, app->width, app->height},
                                 .dt = .016f,
                                 .disabled = node->disabled};
    cui_str name = cui_string(node->text);
    bool before = node->hover_state.open;
    bool admitted = false, scoped = false;
    bridge_hover_card_owned *owned = node->hover_card;
    if (node->kind == CUI_BRIDGE_TOOLTIP) {
        (void)cui_tooltip(ui, node->id, &app->theme, &node->hover_state, name, options);
    } else if (owned) {
        const cui_bridge_hover_card_config_v1 *config = &owned->config;
        options.dt = cui_frame_delta(ui);
        options.width = config->width;
        options.height = config->height;
        options.max_height = config->max_height;
        options.gap = config->gap;
        options.open_delay = config->open_delay;
        options.close_delay = config->close_delay;
        options.disabled |= bridge_hover_card_trigger_disabled(ui, trigger);
        bool tap = (config->flags & CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1) != 0;
        cui_hover_card_presentation_v1 presentation = {
            .input = {.mode = tap ? CUI_HOVER_CARD_TAP_TOGGLE : CUI_HOVER_CARD_DESKTOP_HOVER,
                      .accepted_trigger_activation =
                          tap && trigger->button_activation_frame == app->last_core_frame,
                      .relationship = (config->flags & CUI_BRIDGE_HOVER_CARD_RELATIONSHIP_V1) != 0,
                      .outside_tap = (config->flags & CUI_BRIDGE_HOVER_CARD_OUTSIDE_TAP_V1) != 0},
            .release = config->flags & CUI_BRIDGE_HOVER_CARD_RAW_RELEASE_V1
                           ? CUI_HOVER_CARD_RELEASE_RAW_PRIMARY
                           : CUI_HOVER_CARD_RELEASE_LEGACY,
            .appearance =
                bridge_popover_appearance(config->panel.appearance, CUI_POPOVER_APPEARANCE_LEGACY),
            .panel = bridge_popover_refinement(&config->panel),
            .anchored = (config->flags & CUI_BRIDGE_HOVER_CARD_ANCHORED_V1) != 0,
            .anchor = (cui_popover_anchor)config->anchor};
        scoped = (config->flags & CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1) != 0;
        cui_hover_card_contact *contact = presentation.input.outside_tap ? &owned->contact : NULL;
        cui_hover_card_extended_result (*begin)(
            cui_context *, cui_id, const cui_theme *, cui_hover_state *, cui_str, cui_hover_options,
            const cui_hover_card_presentation_v1 *, cui_hover_card_contact *, cui_hover_handler) =
            cui_begin_hover_card_present_v1;
        if (config->flags & CUI_BRIDGE_HOVER_CARD_ROUTED_ESCAPE_V1)
            begin = cui_begin_hover_card_routed_focus_v1;
        else if (scoped)
            begin = cui_begin_hover_card_focus_v1;
        cui_hover_card_extended_result result =
            begin(ui, node->id, &app->theme, &node->hover_state, name, options, &presentation,
                  contact, (cui_hover_handler){0});
        admitted = result.lifecycle.control_result;
    } else {
        admitted =
            cui_begin_hover_card(ui, node->id, &app->theme, &node->hover_state, name, options);
    }
    if (admitted) {
        for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
            bridge_render_node(app, child);
        if (scoped)
            cui_end_hover_card_focus_v1(ui);
        else
            cui_end_hover_card(ui);
    }
    if (node->hover_state.open != before) {
        node->checked = node->hover_state.open;
        bridge_change(app, slot);
    }
}

static void bridge_render_node_other(cui_bridge_app *app, uint32_t slot) {
    cui_bridge_node_record *node = &app->nodes[slot];
    bool previous_disabled = node->disabled;
    node->disabled = node->disabled || app->render_disabled;
    if (node->kind != CUI_BRIDGE_INPUT)
        bridge_suppress_edit_keys(app->ui, node);
    if (node->kind == CUI_BRIDGE_ROOT_VIEW) {
        bridge_panel_binding binding = {app, slot};
        cui_root_style_override style = {.padding = true, .value = {.padding = (float)node->value}};
        if (!cui_root_render(app->ui, node->id, &app->root_view, &app->theme,
                             (cui_rect){0, 0, app->width, app->height}, &style, bridge_root_content,
                             &binding, app->now_seconds))
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else if (node->kind == CUI_BRIDGE_DOCK) {
        bridge_render_dock(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_SETTINGS) {
        bridge_render_settings(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_QUESTIONNAIRE) {
        bridge_render_questionnaire(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_SPEECH) {
        if (cui_speech_button(app->ui, node->id, &app->theme, &node->speech->state,
                              (cui_speech_button_options){.disabled = node->disabled},
                              app->now_seconds)) {
            node->checked = node->speech->state.status != CUI_SPEECH_IDLE;
        }
    } else if (node->kind == CUI_BRIDGE_SCROLLABLE) {
        float width = node->visual_width > 0 ? node->visual_width : 200;
        float height = node->visual_height > 0 ? node->visual_height : 100;
        bool horizontal = (node->scroll_axes & CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1) != 0;
        float content_width = node->content_width > 0 ? node->content_width : width;
        cui_scroll_options options = {
            .width = width,
            .height = height,
            .content_width = horizontal ? content_width : fminf(content_width, 32768),
            .content_height = node->content_height > 0 ? node->content_height : height,
            .horizontal = horizontal,
            .vertical =
                !node->scroll_axes || (node->scroll_axes & CUI_BRIDGE_SCROLLABLE_VERTICAL_V1) != 0,
            .scrollbar_style = node->scrollbar_style};
        float before = node->scroll_state.y;
        if (cui_scrollable_begin(app->ui, node->id, &app->theme, &node->scroll_state, options)) {
            for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
                bridge_render_node(app, child);
            cui_scrollable_end_ex(app->ui, node->id, &app->theme, &node->scroll_state, options);
            if (node->scroll_state.y != before) {
                node->value = node->scroll_state.y;
                bridge_change(app, slot);
            }
        }
    } else if (node->kind == CUI_BRIDGE_STATUS_BAR || node->kind == CUI_BRIDGE_TITLE_BAR) {
        bridge_render_chrome(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_TOOLBAR) {
        bridge_render_toolbar(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_FORM) {
        bridge_render_form(app, node);
    } else if (node->kind == CUI_BRIDGE_INPUT_GROUP) {
        bridge_render_input_group(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_NOTIFICATION) {
        /* One shared native stack is rendered after the complete tree. */
    } else if (node->kind == CUI_BRIDGE_FOCUS_TRAP) {
        cui_begin_box(app->ui, node->id, (cui_box){.gap = node->gap});
        bool scoped =
            node->checked && cui_begin_focus_scope(app->ui, node->id | (UINT64_C(1) << 62), true);
        for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
            bridge_render_node(app, child);
        if (scoped)
            cui_end_focus_scope(app->ui);
        cui_end_box(app->ui);
    } else if (node->kind == CUI_BRIDGE_MESSAGE_SCROLLER) {
        bridge_render_message_scroller(app, node);
    } else if (node->kind == CUI_BRIDGE_CAROUSEL) {
        bridge_render_carousel(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_RESIZABLE) {
        bridge_render_resizable(app, node);
    } else if (node->kind == CUI_BRIDGE_TEXT_VIEW) {
        if (!node->text_view) {
            node->text_view = bridge_text_view_create();
            if (!node->text_view) {
                app->frame_error = CUI_BRIDGE_OUT_OF_MEMORY;
                return;
            }
        }
        cui_text_view_state *state = &node->text_view->state;
        size_t anchor = state->anchor, cursor = state->cursor;
        cui_text_view_options options = cui_text_view_default();
        options.scrollbar_style = node->scrollbar_style;
        options.width = node->visual_width > 0 ? node->visual_width : 360;
        options.height = node->visual_height > 0 ? node->visual_height : 200;
        options.scrollable = true;
        options.disabled = node->disabled;
        if (!cui_text_view(app->ui, node->id, &app->theme, state, options))
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
        else if (state->anchor != anchor || state->cursor != cursor)
            bridge_change(app, slot);
    } else if (node->kind == CUI_BRIDGE_TREE) {
        bridge_render_tree(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_TIME_FIELD) {
        if (app->time_fields && app->time_fields->nodes[slot])
            bridge_time_render(app, slot);
        else if (cui_time_field(app->ui, node->id, &app->theme, cui_string(node->text),
                                &node->time_state, &node->time,
                                (cui_time_options){.seconds = true, .disabled = node->disabled}))
            bridge_change(app, slot);
    } else if (node->kind == CUI_BRIDGE_COLOR_PICKER) {
        bridge_render_color_picker(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_CALENDAR) {
        cui_calendar_options options = bridge_calendar_options(node);
        cui_calendar_result result = cui_calendar(
            app->ui, node->id, &app->theme, &node->calendar_state, &node->date_selection, options);
        if (result.changed) {
            cui_date date = node->date_selection.start;
            node->value = (double)date.year * 10000 + date.month * 100 + date.day;
            bridge_change(app, slot);
        }
    } else if (node->kind == CUI_BRIDGE_DATE_PICKER) {
        bridge_render_date_picker(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_DATE_TIME_PICKER) {
        bridge_render_date_time(app, node);
    } else if (node->kind == CUI_BRIDGE_OTP_INPUT) {
        cui_otp_options options = cui_otp_options_default();
        options.name = cui_string(node->key);
        options.disabled = node->disabled;
        options.now_seconds = app->now_seconds;
        options.design_size = (cui_design_size)node->size;
        cui_otp_result result = cui_otp(app->ui, node->id, &app->theme, &node->otp_state, options);
        bridge_schedule_presentation(app, result.next_wake_seconds);
        if (result.error != CUI_EDIT_OK)
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
        if (result.changed)
            bridge_change(app, slot);
    } else if (node->kind == CUI_BRIDGE_DESCRIPTION_LIST) {
        bridge_render_description_list(app, node);
    } else if (node->kind == CUI_BRIDGE_TOOLTIP || node->kind == CUI_BRIDGE_HOVER_CARD) {
        bridge_render_hover(app, slot, node);
    } else if (node->kind >= CUI_BRIDGE_DIALOG && node->kind <= CUI_BRIDGE_POPOVER) {
        bridge_render_surface(app, slot, node);
    } else if (bridge_group_kind(node->kind)) {
        bool clipped = bridge_bounded_choice_kind(node->kind) &&
                       bridge_data_table_live_choice_clipped(app, node);
        if (clipped) {
            bridge_suspend_bounded_choice(app, &node->choice_popup.overlay);
            cui_begin_box(app->ui, 0, (cui_box){.inert = true});
        }
        bridge_render_group(app, slot, node);
        if (clipped)
            cui_end_box(app->ui);
    } else if (node->kind == CUI_BRIDGE_ITEM) {
        /* Items are rendered by their owning composite. */
    } else if (node->kind == CUI_BRIDGE_LABEL) {
        cui_begin_box(app->ui, node->id, (cui_box){0});
        cui_label(app->ui, &app->theme, cui_string(node->text));
        cui_end_box(app->ui);
    } else if (node->kind == CUI_BRIDGE_COLLAPSIBLE) {
        bridge_panel_binding binding = {app, slot};
        const cui_bridge_disclosure_config_v1 *config = node->disclosure_config;
        cui_str title = cui_string(node->text);
        bool previous = node->checked;
        bridge_activation_evidence evidence = {0};
        bridge_disclosure_observations observations = {cui_frame_sequence(app->ui), &evidence, 1};
        cui_disclosure_handler handler = {bridge_observe_disclosure, &observations};
        bool changed;
        if (config || node->disclosure_style || node->disclosure_headings ||
            node->disclosure_titles) {
            cui_disclosure_title_interactions interactions = {
                .trigger = bridge_disclosure_title_states(node->disclosure_titles),
            };
            cui_disclosure_appearance appearance = {
                .trigger = bridge_disclosure_heading_appearance(node->disclosure_headings),
            };
            cui_box card;
            cui_disclosure_presentation paint = bridge_disclosure_presentation(config, &card);
            if (node->disclosure_headings)
                paint.appearance = &appearance;
            paint.trigger_styles = node->disclosure_style;
            paint.trigger_style_count = node->disclosure_style ? 1 : 0;
            cui_collapsible_options options = {
                .disabled = node->disabled,
                .borderless = config && (config->flags & CUI_BRIDGE_DISCLOSURE_BORDERLESS_V1),
            };
            changed =
                cui_collapsible_present_with_title_states(
                    app->ui, node->id, &app->theme, title, &node->checked, options, paint,
                    node->disclosure_titles ? &interactions : NULL, bridge_panel, &binding, handler)
                    .changed;
        } else {
            changed = cui_collapsible_events(app->ui, node->id, &app->theme, title, &node->checked,
                                             (cui_collapsible_options){.disabled = node->disabled},
                                             bridge_panel, &binding, handler)
                          .changed;
        }
        if (changed)
            bridge_disclosure_change(app, slot, slot, previous, evidence);
    } else if (node->kind == CUI_BRIDGE_ALERT) {
        cui_alert_options options = {.kind = CUI_ALERT_INFO,
                                     .title = cui_string(node->text),
                                     .message = cui_string(node->detail)};
        (void)cui_alert(app->ui, node->id, &app->theme, options);
    } else if (node->kind == CUI_BRIDGE_AVATAR) {
        if (node->size == CUI_BRIDGE_SIZE_INHERIT && !node->avatar_identity &&
            !node->avatar_anonymous)
            cui_avatar(app->ui, node->id, &app->theme, cui_string(node->text),
                       node->visual_width > 0 ? node->visual_width : 40);
        else
            (void)cui_avatar_ex(
                app->ui, node->id, &app->theme, cui_string(node->text),
                (cui_avatar_options){.size = node->visual_width > 0 ? node->visual_width : 40,
                                     .design_size = (cui_design_size)node->size,
                                     .identity_colors = node->avatar_identity,
                                     .custom_identity_hue = node->avatar_custom_hue,
                                     .identity_hue = node->avatar_hue,
                                     .anonymous_icon = node->avatar_anonymous,
                                     .placeholder_name = cui_string(node->avatar_placeholder)});
    } else if (node->kind == CUI_BRIDGE_BUBBLE) {
        cui_bubble(app->ui, node->id, &app->theme,
                   (cui_bubble_options){.message = cui_string(node->text)});
    } else if (node->kind == CUI_BRIDGE_EMPTY_VIEW) {
        cui_empty(app->ui, node->id, &app->theme, cui_string(node->text), cui_string(node->detail),
                  node->visual_width);
    } else if (node->kind == CUI_BRIDGE_GROUP_BOX) {
        cui_begin_group_box(app->ui, node->id, &app->theme, cui_string(node->text),
                            node->visual_width);
        for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
            bridge_render_node(app, child);
        cui_end_group_box(app->ui);
    } else if (node->kind == CUI_BRIDGE_KBD) {
        bridge_render_kbd(app, node);
    } else if (node->kind == CUI_BRIDGE_ICON) {
        bridge_render_icon(app, node, false);
    } else if (node->kind == CUI_BRIDGE_MESSAGE) {
        bridge_render_message(app, node, node->visual_width > 0 ? node->visual_width : 300);
    } else if (node->kind == CUI_BRIDGE_ATTACHMENT) {
        bridge_render_attachment(app, node);
    } else if (node->kind == CUI_BRIDGE_IMAGE) {
        cui_image_options options = cui_image_options_default();
        options.geometry.width = node->visual_width > 0    ? node->visual_width
                                 : node->image_frame.width ? node->image_frame.width
                                                           : 64;
        options.geometry.height = node->visual_height > 0    ? node->visual_height
                                  : node->image_frame.height ? node->image_frame.height
                                                             : 64;
        options.description = cui_string(node->text);
        options.clock.now_seconds = cui_frame_time(app->ui);
        cui_image_result result =
            cui_image(app->ui, node->id, &node->image_state,
                      (cui_image_source){.kind = CUI_IMAGE_CUSTOM, .identity = node->id},
                      bridge_image_loader, node, options);
        if (!result.valid)
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else if (node->kind == CUI_BRIDGE_SKELETON) {
        bridge_skeleton_owned *owned = bridge_skeleton_node(app, slot);
        if (owned)
            bridge_skeleton_render(app, node->id, owned);
        else {
            float phase = cui_loading_phase(cui_frame_time(app->ui), 2);
            cui_skeleton(
                app->ui, node->id, &app->theme, node->visual_width > 0 ? node->visual_width : 120,
                node->visual_height > 0 ? node->visual_height : 16, 4, phase, false, false);
        }
    } else if (node->kind == CUI_BRIDGE_SPINNER) {
        bridge_spinner_owned *owned = bridge_spinner_node(app, slot);
        if (owned)
            bridge_spinner_render(app, node->id, owned);
        else {
            float phase = cui_loading_phase(cui_frame_time(app->ui), .8f);
            cui_spinner(app->ui, node->id, &app->theme,
                        node->visual_width > 0 ? node->visual_width : 16, phase, false);
        }
    } else if (node->kind == CUI_BRIDGE_TAG) {
        cui_tag_options options = cui_tag_options_default();
        options.design_size = (cui_design_size)node->size;
        if (!cui_tag(app->ui, node->id, &app->theme, cui_string(node->text), options))
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else if (node->kind == CUI_BRIDGE_MARKER) {
        cui_marker_child child = {.kind = CUI_MARKER_TEXT, .text = cui_string(node->text)};
        if (!cui_marker(app->ui, node->id, &app->theme, &node->marker_state, &child, 1,
                        cui_marker_options_default()))
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else if (node->kind == CUI_BRIDGE_SHIMMER) {
        cui_shimmer_options options = cui_shimmer_options_default();
        options.now_seconds = cui_frame_time(app->ui);
        if (!cui_shimmer_text(app->ui, node->id, &app->theme, &node->shimmer_state,
                              cui_string(node->text), options))
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else if (node->kind == CUI_BRIDGE_PAGINATION) {
        size_t page = (size_t)node->value;
        if (bridge_pagination_draw(app, node, &page)) {
            node->value = page;
            bridge_change(app, slot);
        }
    } else if (node->kind == CUI_BRIDGE_RATING) {
        float value = (float)node->value;
        if (bridge_rating_draw(app, node, &value)) {
            node->value = value;
            bridge_change(app, slot);
        }
    } else if (node->kind == CUI_BRIDGE_BADGE) {
        if (!cui_badge_label_sized(app->ui, node->id, &app->theme, cui_string(node->text),
                                   (cui_design_size)node->size))
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else if (node->kind == CUI_BRIDGE_INPUT) {
        const char *name = node->input_password_purpose ? node->key : node->text;
        bridge_render_input(app, node, &app->theme, cui_string(name), bridge_input_options(node));
    } else if (node->kind == CUI_BRIDGE_TEXTAREA) {
        cui_textarea_result result =
            cui_textarea(app->ui, node->id, &app->theme, cui_string(node->text), node->edit,
                         &node->textarea_state, bridge_textarea_options(node));
        if (result.changed)
            bridge_change(app, slot);
        if (result.error != CUI_TEXTAREA_OK || result.edit_error != CUI_EDIT_OK)
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else if (node->kind == CUI_BRIDGE_EDITOR) {
        cui_editor_options options = cui_editor_default();
        options.textarea.disabled = node->disabled;
        options.textarea.width = node->visual_width > 0 ? node->visual_width : 480;
        options.textarea.height = node->visual_height > 0 ? node->visual_height : 240;
        options.textarea.scrollbar_style = node->scrollbar_style;
        options.language = cui_string(node->detail);
        cui_textarea_result result = cui_editor(
            app->ui, node->id, &app->theme, cui_string(node->key), &node->editor_state, options);
        if (result.changed)
            bridge_change(app, slot);
        if (result.error != CUI_TEXTAREA_OK || result.edit_error != CUI_EDIT_OK)
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else if (node->kind == CUI_BRIDGE_CHART) {
        bridge_render_chart(app, node);
    } else if (node->kind == CUI_BRIDGE_TABLE) {
        bridge_render_table(app, node);
    } else if (node->kind == CUI_BRIDGE_DATA_TABLE) {
        bridge_render_data_table(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_PLOT) {
        bridge_render_plot(app, node);
    } else if (node->kind == CUI_BRIDGE_COMMAND) {
        bridge_render_command(app, node);
    } else if (node->kind == CUI_BRIDGE_VIRTUAL_LIST) {
        bridge_render_virtual_list(app, slot, node);
    } else if (node->kind == CUI_BRIDGE_SIDEBAR) {
        bridge_render_sidebar(app, node);
    } else if (node->kind == CUI_BRIDGE_NUMBER_INPUT) {
        cui_number_options options = {.disabled = node->disabled,
                                      .design_size = (cui_design_size)node->size,
                                      .step = node->step,
                                      .minimum = node->minimum,
                                      .maximum = node->maximum,
                                      .has_minimum = true,
                                      .has_maximum = true};
        cui_number_result result =
            cui_number_input(app->ui, node->id, &app->theme, cui_string(node->text),
                             &node->number_state, &node->value, options);
        if (result.changed)
            bridge_change(app, slot);
        if (result.error != CUI_EDIT_OK)
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    } else if (node->kind == CUI_BRIDGE_PROGRESS) {
        cui_progress_options options = {.design_size = (cui_design_size)node->size};
        bridge_progress_motion *motion = bridge_control_motion(app, slot);
        if (motion && cui_frame_paint_enabled(app->ui)) {
            options.now_seconds = cui_frame_time(app->ui);
            options.indeterminate = motion->mode == CUI_BRIDGE_PROGRESS_INDETERMINATE_V1;
            options.source_motion = true;
            if (options.indeterminate)
                options.now_seconds -= motion->loading_start;
            else {
                options.motion = &motion->animation;
                options.duration = motion->duration;
            }
        }
        cui_progress_backgrounds backgrounds = {0};
        if (node->state_backgrounds && cui_frame_backgrounds_enabled(app->ui)) {
            backgrounds.track = bridge_state_backgrounds(NULL, &node->state_backgrounds[0]).normal;
            backgrounds.fill = bridge_state_backgrounds(NULL, &node->state_backgrounds[1]).normal;
        }
        (void)cui_progress_ex_v2(app->ui, node->id, &app->theme, (float)node->value, 160, options,
                                 backgrounds);
    } else if (bridge_binary_control_kind(node->kind)) {
        bridge_render_boolean(app, node, &app->theme, node->disabled, 0);
    } else if (node->kind == CUI_BRIDGE_RADIO) {
        int value = node->checked ? 1 : 0;
        cui_radio_presentation presentation = {.motion = bridge_control_motion(app, slot),
                                               .tooltip = bridge_radio_tooltip(app, slot),
                                               .custom_tab_index = node->radio_custom_tab_index,
                                               .tab_index = node->radio_tab_index};
        if (bridge_target_style(node, CUI_BRIDGE_SHADOW_INDICATOR))
            presentation.parts.indicator = bridge_indicator_id(node);
        cui_radio_styles styles = {
            .instance = node->radio_paints ? bridge_radio_option_paint : NULL, .user = node};
        const cui_radio_options options = {.disabled = node->disabled,
                                           .design_size = (cui_design_size)node->size};
        cui_str label = cui_string(node->text);
        bool changed =
            node->state_backgrounds && cui_frame_backgrounds_enabled(app->ui)
                ? cui_radio_present_styled_v2(
                      app->ui, node->id, &app->theme, label, &value, 1, options, presentation,
                      styles, bridge_state_backgrounds(NULL, node->state_backgrounds), NULL)
                : cui_radio_present_styled(app->ui, node->id, &app->theme, label, &value, 1,
                                           options, presentation, styles);
        bridge_apply_control_cursor(app->ui, node);
        if (changed) {
            node->checked = value == 1;
            bridge_change(app, slot);
        }
    } else if (node->kind == CUI_BRIDGE_SLIDER_MODEL) {
        bridge_slider_render(app, slot);
    } else if (node->kind == CUI_BRIDGE_SLIDER) {
        float value = (float)node->value;
        if (cui_slider(app->ui, node->id, &app->theme, cui_string(node->text), &value,
                       (float)node->minimum, (float)node->maximum, (float)node->step,
                       node->disabled)) {
            node->value = value;
            bridge_change(app, slot);
        }
    } else if (node->kind == CUI_BRIDGE_BUTTON_GROUP) {
        bridge_render_button_group(app, node);
    } else {
        bridge_render_button(app, slot, node, (cui_size){0}, node->disabled, NULL);
    }
    if (cui_bridge_box_shadows_supported_v1(node->kind))
        bridge_apply_shadows(app, node);
    if (node->kind == CUI_BRIDGE_CHECKBOX || node->kind == CUI_BRIDGE_RADIO ||
        node->kind == CUI_BRIDGE_SWITCH || node->kind == CUI_BRIDGE_SLIDER)
        bridge_apply_parts(app, node);
    node->disabled = previous_disabled;
}
static bool bridge_suspend_description_control(cui_bridge_app *app, cui_bridge_node_record *node) {
    const cui_settings_description_pane_internal *pane = app->settings_description_pane;
    const bool choice = bridge_description_choice(node);
    if (!pane || (node->kind != CUI_BRIDGE_INPUT && !choice))
        return false;
    const cui_rect box = cui_bounds(app->ui, node->id);
    if (box.w <= 0 || box.h <= 0)
        return false; /* A new control has no targets in the previous input snapshot. */
    const cui_rect view = pane->viewport;
    const float y = box.y - pane->scroll_delta;
    const bool clipped = y >= view.y + view.h || y + box.h <= view.y || box.x >= view.x + view.w ||
                         box.x + box.w <= view.x;
    /* A scroll can shift even a closed trigger away from the previous hit.
       Extent-only reflow needs suspension only for a published popup. */
    const bool moving_choice =
        choice && pane->moved && (pane->scroll_delta != 0 || node->choice_popup.overlay.open);
    if (moving_choice)
        cui_invalidate(app->ui); /* Readmit using the completed geometry. */
    if ((clipped || moving_choice) && node->choice_popup.overlay.open)
        bridge_suspend_bounded_choice(app, &node->choice_popup.overlay);
    return clipped || moving_choice;
}

static bool bridge_suspend_dock_toolbar_control(cui_bridge_app *app, cui_bridge_node_record *node) {
    const bool choice = bridge_dock_toolbar_choice(node);
    if (!choice && !(node->in_dock_toolbar && node->kind == CUI_BRIDGE_INPUT))
        return false;
    const bool suspended = app->dock_toolbar_input_suspended;
    cui_overlay *overlay = &node->choice_popup.overlay;
    if (choice && overlay->open &&
        (suspended || node->disabled || app->render_disabled ||
         !cui_core_previous_pointer_region(app->ui, node->id)))
        bridge_suspend_bounded_choice(app, overlay);
    if (suspended) {
        cui_input_behavior_state *behavior =
            choice ? &node->choice_popup.query_behavior : &node->input_state.behavior;
        behavior->dragging = false;
        behavior->pointer_word_active = false;
    }
    return suspended;
}

/* Keep legal structural recursion away from component-specific stack locals. */
static void bridge_render_node(cui_bridge_app *app, uint32_t slot) {
    cui_bridge_node_record *node = &app->nodes[slot];
    if (node->kind == CUI_BRIDGE_BADGE_CONFIGURED) {
        bool previous = app->render_disabled;
        app->render_disabled = previous || node->disabled;
        bridge_panel_binding binding = {app, slot};
        bridge_badge_render(app, node->id, bridge_badge_node(app, slot), bridge_root_content,
                            &binding);
        app->render_disabled = previous;
        return;
    }
    if (node->kind != CUI_BRIDGE_ROW && node->kind != CUI_BRIDGE_COLUMN) {
        bool suspended = bridge_suspend_description_control(app, node) ||
                         bridge_suspend_dock_toolbar_control(app, node);
        if (suspended)
            cui_begin_box(app->ui, 0, (cui_box){.inert = true});
        bridge_render_node_other(app, slot);
        if (suspended)
            cui_end_box(app->ui);
        return;
    }
    const bool previous_disabled = node->disabled;
    const bool previous_render_disabled = app->render_disabled;
    node->disabled = node->disabled || previous_render_disabled;
    cui_box box = {.row = node->kind == CUI_BRIDGE_ROW, .gap = node->gap};
    if (slot == app->root) {
        box.width = -1;
        box.height = -1;
        box.padding = BRIDGE_ROOT_PADDING;
    }
    if (node->sidebar_slot_role == CUI_BRIDGE_SIDEBAR_COMPACT_HEADER_V1 ||
        node->sidebar_slot_role == CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1) {
        box.width = -1;
        box.align_x = CUI_ALIGN_CENTER;
    }
    const bool dock_toolbar =
        node->in_dock_toolbar && app->nodes[node->parent].dock_toolbar == slot;
    if (dock_toolbar) {
        box.width = -1;
        box.height = -1;
        box.clip = true;
        box.align_y = CUI_ALIGN_CENTER;
    }
    if (node->in_dock_toolbar) {
        box.inert = node->disabled;
        app->render_disabled = node->disabled;
    }
    cui_begin_box(app->ui, node->id, box);
    if (dock_toolbar)
        cui_core_clip_semantic_descendants(app->ui, node->id, true);
    if (node->text_defaults.font_size || node->text_defaults.custom_color)
        (void)cui_set_text_defaults(app->ui, node->text_defaults);
    for (uint32_t child = node->first_child; child; child = app->nodes[child].next_sibling)
        bridge_render_node(app, child);
    cui_end_box(app->ui);
    bridge_apply_shadows(app, node);
    node->disabled = previous_disabled;
    app->render_disabled = previous_render_disabled;
}
cui_bridge_status cui_bridge_run(cui_bridge_app *app, cui_bridge_run_callback callback,
                                 void *user) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!app->root || app->stepping || app->running)
        return CUI_BRIDGE_INVALID_STATE;
    if (app->backend != CUI_BRIDGE_BACKEND_SDL)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    app->running = true;
    status = cui_bridge_native_run(app, callback, user);
    app->running = false;
    if (app->destroy_requested) {
        cui_bridge_destroy(app);
        return CUI_BRIDGE_CLOSED;
    }
    return status;
}
cui_bridge_status cui_bridge_set_sdl_draw_v2(cui_bridge_app *app, uint32_t enabled) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (enabled > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (app->backend != CUI_BRIDGE_BACKEND_SDL || !app->native_draw_v2_options)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    if (enabled) {
        cui_frame_v2_options options;
        status = app->native_draw_v2_options(app, &options);
        if (status != CUI_BRIDGE_OK)
            return status;
    }
    if (app->native_draw_v2 != (enabled != 0)) {
        app->native_draw_v2 = enabled != 0;
        cui_invalidate(app->ui);
    }
    return CUI_BRIDGE_OK;
}

static cui_bridge_status bridge_step(cui_bridge_app *app, float dt,
                                     const cui_frame_v2_options *external_draw,
                                     cui_draw_list_v2 *out) {
    if (app && app->run_dispatching)
        return CUI_BRIDGE_INVALID_STATE;
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!isfinite(dt) || dt < 0 || dt > 1)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    if (external_draw && app->backend != CUI_BRIDGE_BACKEND_NONE)
        return CUI_BRIDGE_BACKEND_UNAVAILABLE;
    if (!app->root)
        return CUI_BRIDGE_INVALID_STATE;
    status = bridge_time_preflight(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    const bool v2 = external_draw || app->native_draw_v2;
    cui_frame_v2_options native_options;
    const cui_frame_v2_options *v2_options = external_draw;
    cui_draw_list_v2 list_v2 = {0};
    if (!v2)
        app->now_seconds += dt;
    app->stepping = true;
    app->frame_error = CUI_BRIDGE_OK;
    if (app->icons)
        app->icons->presentation_frame = 0;
    if (app->backend == CUI_BRIDGE_BACKEND_SDL) {
        status = cui_bridge_native_poll(app);
        if (status != CUI_BRIDGE_OK)
            goto done;
    }
    if (app->native_draw_v2) {
        status = app->native_draw_v2_options(app, &native_options);
        if (status != CUI_BRIDGE_OK)
            goto done;
        v2_options = &native_options;
    }
    /* A failed retained tooltip must not leave the opaque Core context unusable.
     * Report the failed step before clearing its sticky diagnostic on retry. */
    if (v2 || app->chart_tooltip_paint_failed) {
        app->chart_tooltip_paint_failed = false;
        cui_clear_error(app->ui);
    }
    if (v2) {
        if (!cui_begin_frame_v2(app->ui, app->width, app->height, dt, v2_options)) {
            cui_error error = cui_last_error(app->ui);
            status = CUI_BRIDGE_CORE_ERROR;
            if (error == CUI_ERROR_CAPACITY)
                status = CUI_BRIDGE_CAPACITY;
            else if (external_draw && error == CUI_ERROR_INVALID_ACTION)
                status = CUI_BRIDGE_INVALID_ARGUMENT;
            goto done;
        }
        app->step_draw_v2_support = v2_options->support;
        app->now_seconds += dt;
    } else if (!cui_begin_frame(app->ui, app->width, app->height, dt)) {
        status = CUI_BRIDGE_CORE_ERROR;
        goto done;
    }
    app->last_core_frame = cui_frame_sequence(app->ui);
    if (app->tree_transfers)
        bridge_tree_transfer_begin(app);
    app->popover_anchor_requested = false;
    app->presentation_wake_seconds = 0;
    if (app->icons)
        app->icons->presentation_frame = app->last_core_frame;
    bridge_spinner_collect_icons(app);
    bridge_slider_begin(app);
    for (uint32_t i = 1; i <= app->max_nodes; i++)
        if (app->nodes[i].live && app->nodes[i].speech)
            (void)cui_speech_pump(&app->nodes[i].speech->state, app->now_seconds);
    cui_begin_box(app->ui, 1,
                  (cui_box){.width = -1, .height = -1, .background = app->theme.background});
    bridge_render_node(app, app->root);
    cui_end_box(app->ui);
    if (app->notifications) {
        const cui_id scope = UINT64_C(0x4e4f544946594255);
        cui_rect viewport = {0, 0, app->width, app->height};
        cui_notification_advance advance;
        cui_notification_retained_hooks hooks = {.body = bridge_render_notification_body,
                                                 .action = bridge_render_notification_action,
                                                 .activation = bridge_notification_activation,
                                                 .closed = bridge_notification_close,
                                                 .card_style = bridge_notification_card_style,
                                                 .close_style = bridge_notification_close_style,
                                                 .card_shadows = bridge_notification_card_shadows};
        if (cui_notifications_retained(app->ui, scope, &app->theme, app->notifications, viewport,
                                       app->now_seconds, app->responsive_notifications, hooks,
                                       &advance))
            bridge_schedule_presentation(app, advance.next_wake_seconds);
        else if (app->frame_error == CUI_BRIDGE_OK)
            app->frame_error = CUI_BRIDGE_CORE_ERROR;
    }
    bridge_link_popovers(app);
    /* Both the owner and anchor may appear in either order or disappear as
     * the retained tree renders. Only queue a transition after checking both. */
    bool popover_secondary_pressed = bridge_collect_popover_secondary_presses(app);
    if (app->dialog_focus_restore) {
        /* Beginning the frame may have redirected focus into the old modal
         * snapshot. Restore after submitting the tree without the removed owner. */
        (void)cui_focus_restore(app->ui, app->dialog_focus_restore);
        app->dialog_focus_restore = 0;
    }
    cui_draw_list list = {0};
    if (v2) {
        if (!cui_end_frame_v2(app->ui, &list_v2))
            status =
                list_v2.error == CUI_ERROR_CAPACITY ? CUI_BRIDGE_CAPACITY : CUI_BRIDGE_CORE_ERROR;
    } else {
        list = cui_end_frame(app->ui);
        status = cui_last_error(app->ui) == CUI_OK ? CUI_BRIDGE_OK : CUI_BRIDGE_CORE_ERROR;
    }
    if (status == CUI_BRIDGE_OK) {
        bridge_measure_popover_anchors(app);
        bridge_finish_bounded_choices(app);
        if (app->tree_transfers && app->frame_error == CUI_BRIDGE_OK)
            bridge_tree_publish_transfers(app);
    }
    if (status == CUI_BRIDGE_OK && app->backend == CUI_BRIDGE_BACKEND_SDL)
        status =
            v2 ? app->native_draw_v2_render(app, &list_v2) : cui_bridge_native_render(app, &list);
    if (status == CUI_BRIDGE_OK)
        status = app->frame_error;
    if (status == CUI_BRIDGE_OK && popover_secondary_pressed)
        bridge_apply_popover_secondary_presses(app);
done:
    app->last_paint_frame = status == CUI_BRIDGE_OK ? app->last_core_frame : 0;
    bridge_data_table_finish_load_more(app, status);
    bridge_slider_finish(app, status);
    bridge_time_finish(app, status);
    if (app->skeletons)
        app->skeletons->step_ok = status == CUI_BRIDGE_OK;
    if (app->spinners)
        app->spinners->step_ok = status == CUI_BRIDGE_OK;
    if (app->icons)
        app->icons->presentation_status = status;
    app->stepping = false;
    if (status == CUI_BRIDGE_CLOSED)
        app->closed = true;
    if (status == CUI_BRIDGE_OK && out)
        *out = list_v2;
    return status;
}

cui_bridge_status cui_bridge_step(cui_bridge_app *app, float dt) {
    return bridge_step(app, dt, NULL, NULL);
}

cui_bridge_status cui_bridge_step_draw_v2(cui_bridge_app *app, float dt,
                                          const cui_frame_v2_options *options,
                                          cui_draw_list_v2 *out) {
    if (!out)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    *out = (cui_draw_list_v2){0};
    if (!options)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    return bridge_step(app, dt, options, out);
}
static bool bridge_typed_only_payload(const cui_bridge_event_payload *payload) {
    uint32_t payload_kind = payload->payload_kind;
    if (payload_kind == CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL)
        return !(payload->notification.message_scroll.flags &
                 CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1);
    if (payload_kind == CUI_BRIDGE_PAYLOAD_NOTIFICATION_ACTIVATION)
        return payload->notification.notification_activation.control ==
               CUI_BRIDGE_NOTIFICATION_ACTIVATE_CLOSE_V1;
    return payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION ||
           payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY ||
           payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET ||
           payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER ||
           payload_kind == CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP ||
           payload_kind == CUI_BRIDGE_PAYLOAD_COLOR_PICKER_POPUP ||
           payload_kind == CUI_BRIDGE_PAYLOAD_TABS_REORDER ||
           payload_kind == CUI_BRIDGE_PAYLOAD_POPOVER_DISMISS ||
           payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_DISMISS ||
           payload_kind == CUI_BRIDGE_PAYLOAD_SHEET_DISMISS ||
           payload_kind == CUI_BRIDGE_PAYLOAD_DOCK_CLOSE_REQUEST ||
           payload_kind == CUI_BRIDGE_PAYLOAD_TREE_CONTEXT ||
           payload_kind == CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP ||
           payload_kind == CUI_BRIDGE_PAYLOAD_TREE_DROP ||
           payload_kind == CUI_BRIDGE_PAYLOAD_TREE_TRANSFER ||
           payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND_CANCEL ||
           payload_kind == CUI_BRIDGE_PAYLOAD_CHART_ACTIVATION ||
           payload_kind == CUI_BRIDGE_PAYLOAD_PLOT_ACTIVATION;
}

cui_bridge_status cui_bridge_poll_event(cui_bridge_app *app, cui_bridge_event *out_event) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_event)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    while (app->event_count) {
        uint32_t index = app->event_head;
        cui_bridge_event event = app->events[index];
        bool typed_only = bridge_typed_only_payload(&app->event_payloads[index]);
        bridge_consume_event(app);
        if (typed_only || !bridge_node(app, event.node) || event.type != CUI_BRIDGE_EVENT_CLICK)
            continue;
        *out_event = event;
        return CUI_BRIDGE_OK;
    }
    return CUI_BRIDGE_EMPTY;
}
cui_bridge_status cui_bridge_poll_event_ex(cui_bridge_app *app, cui_bridge_event_ex *out_event,
                                           char *destination, uint32_t capacity,
                                           uint32_t *required_capacity) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_event || !required_capacity)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    while (app->event_count) {
        uint32_t index = app->event_head;
        cui_bridge_event event = app->events[index];
        cui_bridge_event_payload payload = app->event_payloads[index];
        if (!bridge_node(app, event.node) || bridge_typed_only_payload(&payload)) {
            bridge_consume_event(app);
            continue;
        }
        uint32_t required = payload.text_length + 1;
        if (!destination || capacity < required) {
            *required_capacity = required;
            return CUI_BRIDGE_CAPACITY;
        }
        if (payload.text_length)
            memcpy(destination, payload.text, payload.text_length);
        destination[payload.text_length] = 0;
        *required_capacity = required;
        *out_event = (cui_bridge_event_ex){.type = event.type,
                                           .node = event.node,
                                           .frame_sequence = event.frame_sequence,
                                           .checked = payload.checked,
                                           .value = payload.value,
                                           .text_length = payload.text_length,
                                           .selected = payload.selected};
        bridge_consume_event(app);
        return CUI_BRIDGE_OK;
    }
    return CUI_BRIDGE_EMPTY;
}
cui_bridge_status cui_bridge_node_bounds(cui_bridge_app *app, cui_bridge_node handle,
                                         cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out_bounds)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_id id = node->id;
    if (node->kind == CUI_BRIDGE_NOTIFICATION) {
        cui_notification_entry *entry = bridge_notification_entry(app, node->id);
        if (!entry)
            return CUI_BRIDGE_INVALID_STATE;
        cui_rect bounds = entry->bounds;
        if (!isfinite(bounds.x) || !isfinite(bounds.y) || bounds.w <= 0 || bounds.h <= 0)
            return CUI_BRIDGE_INVALID_STATE;
        *out_bounds = (cui_bridge_rect){bounds.x, bounds.y, bounds.w, bounds.h};
        return CUI_BRIDGE_OK;
    }
    if (node->kind == CUI_BRIDGE_ITEM && node->parent &&
        app->nodes[node->parent].kind == CUI_BRIDGE_TREE)
        id = cui_tree_row_id(app->nodes[node->parent].id, node->id);
    cui_rect rect;
    if (node->popover || node->dialog) {
        if ((node->dialog && !node->surface_state.overlay.open) ||
            !cui_core_completed_box_bounds(app->ui, node->surface_state.overlay.id, &rect))
            return CUI_BRIDGE_INVALID_STATE;
    } else if ((!node->plot_viewport ||
                !cui_core_completed_box_bounds(app->ui, bridge_plot_shell_id(id), &rect)) &&
               (!node->dock ||
                !cui_core_completed_box_bounds(app->ui, bridge_dock_allocation_id(id), &rect))) {
        rect = cui_bounds(app->ui, id);
    }
    if (!isfinite(rect.x) || !isfinite(rect.y) || rect.w <= 0 || rect.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_resizable_handle_bounds(cui_bridge_app *app,
                                                     cui_bridge_node group_handle,
                                                     cui_bridge_node item_handle,
                                                     cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *group;
    cui_bridge_status status = bridge_valid_node(app, group_handle, &group);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (group->kind != CUI_BRIDGE_RESIZABLE)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out_bounds)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_node_record *item = bridge_node(app, item_handle);
    if (!item)
        return CUI_BRIDGE_STALE_HANDLE;
    if (item->parent != group_handle.slot || !item->next_sibling)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_rect rect = cui_bounds(app->ui, cui_resizable_handle_id(group->id, item->id));
    if (!isfinite(rect.x) || !isfinite(rect.y) || rect.w <= 0 || rect.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_color_part_bounds(cui_bridge_app *app, cui_bridge_node handle,
                                               uint32_t part, cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_COLOR_PICKER || node->color_popup)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out_bounds || part < 1 || part > 3)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_rect rect = cui_bounds(app->ui, cui_color_part_id(node->id, part));
    if (!isfinite(rect.x) || !isfinite(rect.y) || rect.w <= 0 || rect.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_calendar_day_bounds(cui_bridge_app *app, cui_bridge_node handle,
                                                 cui_bridge_date day, cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_CALENDAR)
        return CUI_BRIDGE_INVALID_STATE;
    if (!out_bounds || !cui_date_valid((cui_date){day.year, day.month, day.day}))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_rect rect = cui_bounds(
        app->ui, cui_calendar_day_id(node->id, (cui_date){day.year, day.month, day.day}));
    if (!isfinite(rect.x) || !isfinite(rect.y) || rect.w <= 0 || rect.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_dropdown_part_bounds(cui_bridge_app *app, cui_bridge_node handle,
                                                  uint32_t menu_part, cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_DROPDOWN_BUTTON)
        return CUI_BRIDGE_INVALID_STATE;
    if (menu_part > 1 || !out_bounds)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_id id = node->id | (UINT64_C(1) << (menu_part ? 60 : 61));
    cui_rect rect = cui_bounds(app->ui, id);
    if (!isfinite(rect.x) || !isfinite(rect.y) || rect.w <= 0 || rect.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return CUI_BRIDGE_OK;
}
static cui_id bridge_carousel_numeric_part(cui_bridge_app *app, const cui_bridge_node_record *node,
                                           uint32_t part) {
    if (part == 1 || part == 2)
        return bridge_carousel_part_id(node->id, part - 1);
    uint32_t slide = bridge_carousel_slide_at_or_after(app, node->first_child);
    for (uint32_t index = 3; slide && index < part; ++index)
        slide = bridge_carousel_slide_at_or_after(app, app->nodes[slide].next_sibling);
    return slide ? bridge_carousel_part_id(app->nodes[slide].id, BRIDGE_CAROUSEL_MARKER) : 0;
}
cui_bridge_status cui_bridge_numeric_part_bounds(cui_bridge_app *app, cui_bridge_node handle,
                                                 uint32_t part, cui_bridge_rect *out_bounds) {
    cui_bridge_node_record *node;
    cui_bridge_status status = bridge_valid_node(app, handle, &node);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (node->kind != CUI_BRIDGE_PAGINATION && node->kind != CUI_BRIDGE_RATING &&
        node->kind != CUI_BRIDGE_STEPPER && node->kind != CUI_BRIDGE_CAROUSEL)
        return CUI_BRIDGE_INVALID_STATE;
    if (!part || part > 100 || !out_bounds)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_id id = node->kind == CUI_BRIDGE_CAROUSEL ? bridge_carousel_numeric_part(app, node, part)
                                                  : cui_numeric_part_id(node->id, part);
    cui_rect rect = cui_bounds(app->ui, id);
    if (!isfinite(rect.x) || !isfinite(rect.y) || rect.w <= 0 || rect.h <= 0)
        return CUI_BRIDGE_INVALID_STATE;
    *out_bounds = (cui_bridge_rect){rect.x, rect.y, rect.w, rect.h};
    return CUI_BRIDGE_OK;
}
cui_bridge_status cui_bridge_request_close(cui_bridge_app *app) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    app->closed = true;
    return CUI_BRIDGE_OK;
}

uint32_t cui_bridge_notification_v1_size(void) {
    return (uint32_t)sizeof(cui_bridge_notification_v1);
}
uint32_t cui_bridge_notification_versions(void) {
    return 1u;
}
#define BRIDGE_LEGACY_PROJECTION_PAYLOADS                                                          \
    (CUI_BRIDGE_VALUE_SCALAR_V1 | CUI_BRIDGE_VALUE_TEXT_V1 | CUI_BRIDGE_VALUE_SELECTION_V1 |       \
     CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 | CUI_BRIDGE_VALUE_COMBOBOX_V1 |                        \
     CUI_BRIDGE_VALUE_MENU_COMMAND_V1 | CUI_BRIDGE_VALUE_DATE_V1 | CUI_BRIDGE_VALUE_TIME_V1 |      \
     CUI_BRIDGE_VALUE_COLOR_RGBA_V1 | CUI_BRIDGE_VALUE_TREE_V1 | CUI_BRIDGE_VALUE_DISCLOSURE_V1 |  \
     CUI_BRIDGE_VALUE_DATE_RANGE_V1 | CUI_BRIDGE_VALUE_DATE_TIME_V1)

static const uint32_t bridge_supported_value_payloads =
    BRIDGE_LEGACY_PROJECTION_PAYLOADS | CUI_BRIDGE_VALUE_DIALOG_ACTION_V1 |
    CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1 | CUI_BRIDGE_VALUE_COMMAND_V1 |
    CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1 | CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 |
    CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 |
    CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1 | CUI_BRIDGE_VALUE_DATA_TABLE_CELL_BUTTON_V1 |
    CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1 | CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1 |
    CUI_BRIDGE_VALUE_TABS_REORDER_V1 | CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1;

static const uint64_t bridge_wide_collection_payloads =
    CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2 | CUI_BRIDGE_COLLECTION_NOTIFICATION_ACTIVATION_V2 |
    CUI_BRIDGE_COLLECTION_NOTIFICATION_CLOSE_V2 | CUI_BRIDGE_COLLECTION_PASSWORD_CHANGE_V2 |
    CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2 | CUI_BRIDGE_COLLECTION_DOCK_CLOSE_REQUEST_V2 |
    CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2 | CUI_BRIDGE_COLLECTION_TREE_CONTEXT_V2 |
    CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2 | CUI_BRIDGE_COLLECTION_COMMAND_CANCEL_V2 |
    CUI_BRIDGE_COLLECTION_TREE_DROP_V2 | CUI_BRIDGE_COLLECTION_TREE_TRANSFER_V2 |
    CUI_BRIDGE_COLLECTION_COMMAND_ACTION_V2 | CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2 |
    CUI_BRIDGE_COLLECTION_PLOT_ACTIVATION_V2;

typedef struct {
    cui_bridge_button_group_change_v1 *change;
    cui_bridge_node *selected;
    uint32_t capacity, *required_count;
} bridge_notification_group_output;

static cui_bridge_status
bridge_poll_notification(cui_bridge_app *app, uint32_t struct_size, cui_bridge_notification_v1 *out,
                         char *text, uint32_t capacity, uint32_t *required_capacity,
                         uint64_t enabled_payloads, const bridge_notification_group_output *group,
                         cui_bridge_data_table_set_buffers_v1 *table_sets) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    uint64_t supported = bridge_supported_value_payloads | bridge_wide_collection_payloads |
                         (table_sets ? CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 : 0);
    if (!out || !required_capacity || struct_size != sizeof(*out) ||
        (enabled_payloads & ~supported))
        return CUI_BRIDGE_INVALID_ARGUMENT;
    while (app->event_count) {
        uint32_t index = app->event_head;
        cui_bridge_event event = app->events[index];
        cui_bridge_event_payload payload = app->event_payloads[index];
        if (!bridge_node(app, event.node) ||
            (event.type == CUI_BRIDGE_EVENT_SUBMIT &&
             !(enabled_payloads & CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1)) ||
            (bridge_typed_only_payload(&payload) &&
             !(enabled_payloads & (UINT64_C(1) << payload.payload_kind)))) {
            bridge_consume_event(app);
            continue;
        }
        uint32_t required = payload.text_length + 1;
        const bridge_button_group_snapshot *snapshot =
            group && payload.has_button_group ? payload.button_group : NULL;
        uint32_t count = snapshot ? snapshot->change.selected_count : 0;
        if (group)
            *group->required_count = count;
        const bridge_data_table_set_snapshot *set =
            payload.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET ? payload.table_set : NULL;
        uint32_t before = set ? set->previous_count : 0;
        uint32_t after = set ? set->value_count : 0;
        if (table_sets) {
            table_sets->required_previous_count = before;
            table_sets->required_value_count = after;
        }
        if (!text || capacity < required ||
            (count && (!group->selected || group->capacity < count)) ||
            (before && (!table_sets->previous || table_sets->previous_capacity < before)) ||
            (after && (!table_sets->value || table_sets->value_capacity < after))) {
            *required_capacity = required;
            return CUI_BRIDGE_CAPACITY;
        }
        cui_bridge_notification_v1 value;
        memset(&value, 0, sizeof(value));
        value.struct_size = (uint32_t)sizeof(value);
        value.schema_version = CUI_BRIDGE_NOTIFICATION_V1;
        bool lifecycle =
            event.type == CUI_BRIDGE_EVENT_CLOSE || event.type == CUI_BRIDGE_EVENT_LIFECYCLE;
        value.kind = event.type == CUI_BRIDGE_EVENT_CLICK     ? CUI_BRIDGE_NOTIFY_ACTIVATE
                     : lifecycle                              ? CUI_BRIDGE_NOTIFY_LIFECYCLE
                     : event.type == CUI_BRIDGE_EVENT_SUBMIT  ? CUI_BRIDGE_NOTIFY_SUBMIT
                     : event.type == CUI_BRIDGE_EVENT_COMMIT  ? CUI_BRIDGE_NOTIFY_COMMIT
                     : event.type == CUI_BRIDGE_EVENT_REQUEST ? CUI_BRIDGE_NOTIFY_REQUEST
                                                              : CUI_BRIDGE_NOTIFY_CHANGE;
        if (payload.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND_ACTION &&
            !(enabled_payloads & CUI_BRIDGE_COLLECTION_COMMAND_ACTION_V2)) {
            const cui_bridge_command_action_notice_v1 action = payload.notification.command_action;
            payload.notification = (cui_bridge_notification_value_v1){
                .command = {.related = action.related,
                            .reason = CUI_BRIDGE_COMMAND_ACTIVATE_V1,
                            .source = action.source,
                            .flags = action.flags,
                            .event_index = action.event_index}};
            payload.payload_kind = CUI_BRIDGE_PAYLOAD_COMMAND;
        }
        uint64_t payload_bit = UINT64_C(1) << payload.payload_kind;
        const uint64_t legacy_projection = BRIDGE_LEGACY_PROJECTION_PAYLOADS |
                                           CUI_BRIDGE_COLLECTION_PASSWORD_CHANGE_V2 |
                                           CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2;
        value.payload_kind = (legacy_projection & payload_bit) && !(enabled_payloads & payload_bit)
                                 ? CUI_BRIDGE_PAYLOAD_LEGACY
                                 : payload.payload_kind;
        if (value.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND &&
            !(enabled_payloads & CUI_BRIDGE_VALUE_COMMAND_V1))
            value.payload_kind = event.type == CUI_BRIDGE_EVENT_CLICK ? CUI_BRIDGE_PAYLOAD_NONE
                                                                      : CUI_BRIDGE_PAYLOAD_LEGACY;
        if (value.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_ACTION &&
            !(enabled_payloads & CUI_BRIDGE_VALUE_DIALOG_ACTION_V1))
            value.payload_kind = CUI_BRIDGE_PAYLOAD_NONE;
        if (value.payload_kind == CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION &&
            !(enabled_payloads & CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1))
            value.payload_kind = CUI_BRIDGE_PAYLOAD_NONE;
        if (value.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_CELL_BUTTON &&
            !(enabled_payloads & CUI_BRIDGE_VALUE_DATA_TABLE_CELL_BUTTON_V1))
            value.payload_kind = CUI_BRIDGE_PAYLOAD_NONE;
        /* Only the negotiated view changes kind. The queued CHANGE remains
         * intact for legacy callbacks and for the legacy snapshot below. */
        if (value.payload_kind == CUI_BRIDGE_PAYLOAD_MENU_COMMAND)
            value.kind = CUI_BRIDGE_NOTIFY_ACTIVATE;
        if (value.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION &&
            payload.notification.data_table_interaction.reason == CUI_BRIDGE_DATA_TABLE_CONTEXT_V1)
            value.kind = CUI_BRIDGE_NOTIFY_REQUEST;
        if (value.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER &&
            payload.notification.data_table_row_header.reason ==
                CUI_BRIDGE_DATA_TABLE_ROW_HEADER_CONTEXT_V1)
            value.kind = CUI_BRIDGE_NOTIFY_REQUEST;
        value.node_kind = payload.node_kind;
        value.node = event.node;
        value.frame_sequence = event.frame_sequence;
        value.flags = event.frame_sequence ? CUI_BRIDGE_NOTIFY_HAS_FRAME : 0;
        value.text_length = payload.text_length;
        if (value.payload_kind == CUI_BRIDGE_PAYLOAD_NOTIFICATION_ACTIVATION &&
            !(enabled_payloads & CUI_BRIDGE_COLLECTION_NOTIFICATION_ACTIVATION_V2)) {
            value.payload_kind = CUI_BRIDGE_PAYLOAD_NONE;
        } else if (value.payload_kind == CUI_BRIDGE_PAYLOAD_NOTIFICATION_CLOSE &&
                   !(enabled_payloads & CUI_BRIDGE_COLLECTION_NOTIFICATION_CLOSE_V2)) {
            value.payload_kind = CUI_BRIDGE_PAYLOAD_SURFACE;
            value.payload.surface_result = CUI_BRIDGE_SURFACE_CLOSED;
        } else if (value.payload_kind == CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE &&
                   !(enabled_payloads & CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1)) {
            value.payload_kind = CUI_BRIDGE_PAYLOAD_SURFACE;
            value.payload.surface_result = payload.notification.dialog_close.result;
        } else if (value.payload_kind != CUI_BRIDGE_PAYLOAD_LEGACY &&
                   !((payload.payload_kind == CUI_BRIDGE_PAYLOAD_COMMAND ||
                      payload.payload_kind == CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION ||
                      payload.payload_kind == CUI_BRIDGE_PAYLOAD_DATA_TABLE_CELL_BUTTON) &&
                     value.payload_kind == CUI_BRIDGE_PAYLOAD_NONE))
            value.payload = payload.notification;
        value.legacy = (cui_bridge_event_ex){.type = event.type,
                                             .node = event.node,
                                             .frame_sequence = event.frame_sequence,
                                             .checked = payload.checked,
                                             .value = payload.value,
                                             .text_length = payload.text_length,
                                             .selected = payload.selected};
        if (payload.text_length)
            memcpy(text, payload.text, payload.text_length);
        text[payload.text_length] = 0;
        *required_capacity = required;
        *out = value;
        if (group) {
            *group->change = snapshot ? snapshot->change : (cui_bridge_button_group_change_v1){0};
            if (count)
                memcpy(group->selected, snapshot->selected, count * sizeof(*group->selected));
        }
        if (before)
            memcpy(table_sets->previous, set->items, before * sizeof *set->items);
        if (after)
            memcpy(table_sets->value, set->items + before, after * sizeof *set->items);
        bridge_consume_event(app);
        return CUI_BRIDGE_OK;
    }
    return CUI_BRIDGE_EMPTY;
}

uint32_t cui_bridge_notification_value_payloads_v1(void) {
    return bridge_supported_value_payloads;
}
cui_bridge_status cui_bridge_poll_notification_v1(cui_bridge_app *app, uint32_t struct_size,
                                                  cui_bridge_notification_v1 *out, char *text,
                                                  uint32_t capacity, uint32_t *required_capacity) {
    return bridge_poll_notification(app, struct_size, out, text, capacity, required_capacity, 0,
                                    NULL, NULL);
}
cui_bridge_status cui_bridge_poll_value_notification_v1(cui_bridge_app *app, uint32_t struct_size,
                                                        uint32_t enabled_payloads,
                                                        cui_bridge_notification_v1 *out, char *text,
                                                        uint32_t capacity,
                                                        uint32_t *required_capacity) {
    return bridge_poll_notification(app, struct_size, out, text, capacity, required_capacity,
                                    enabled_payloads, NULL, NULL);
}
cui_bridge_status cui_bridge_poll_button_group_notification_v1(
    cui_bridge_app *app, uint32_t struct_size, uint32_t enabled_payloads,
    cui_bridge_button_group_notification_v1 *out, char *text, uint32_t text_capacity,
    uint32_t *required_text_capacity, cui_bridge_node *selected, uint32_t selection_capacity,
    uint32_t *required_selection_count) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out || struct_size != sizeof(*out) || !required_selection_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_button_group_notification_v1 value = {.struct_size = sizeof(value),
                                                     .schema_version = 1};
    bridge_notification_group_output group = {&value.change, selected, selection_capacity,
                                              required_selection_count};
    status = bridge_poll_notification(app, sizeof(value.notification), &value.notification, text,
                                      text_capacity, required_text_capacity, enabled_payloads,
                                      &group, NULL);
    if (status == CUI_BRIDGE_OK)
        *out = value;
    return status;
}

uint64_t cui_bridge_collection_notification_payloads_v2(void) {
    return bridge_supported_value_payloads | CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 |
           bridge_wide_collection_payloads;
}

cui_bridge_status cui_bridge_poll_collection_notification_v1(
    cui_bridge_app *app, uint32_t struct_size, uint32_t enabled_payloads,
    cui_bridge_collection_notification_v1 *out, char *text, uint32_t text_capacity,
    uint32_t *required_text_capacity, cui_bridge_node *selected, uint32_t selection_capacity,
    uint32_t *required_selection_count, cui_bridge_data_table_set_buffers_v1 *table_sets) {
    return cui_bridge_poll_collection_notification_v2(
        app, struct_size, enabled_payloads, out, text, text_capacity, required_text_capacity,
        selected, selection_capacity, required_selection_count, table_sets);
}

cui_bridge_status cui_bridge_poll_collection_notification_v2(
    cui_bridge_app *app, uint32_t struct_size, uint64_t enabled_payloads,
    cui_bridge_collection_notification_v1 *out, char *text, uint32_t text_capacity,
    uint32_t *required_text_capacity, cui_bridge_node *selected, uint32_t selection_capacity,
    uint32_t *required_selection_count, cui_bridge_data_table_set_buffers_v1 *table_sets) {
    cui_bridge_status status = bridge_ready(app);
    if (status != CUI_BRIDGE_OK)
        return status;
    if (!out || struct_size != sizeof *out || !required_selection_count)
        return CUI_BRIDGE_INVALID_ARGUMENT;
    cui_bridge_collection_notification_v1 value = {.struct_size = sizeof value,
                                                   .schema_version = 1};
    bridge_notification_group_output group = {&value.button_group, selected, selection_capacity,
                                              required_selection_count};
    status = bridge_poll_notification(app, sizeof value.notification, &value.notification, text,
                                      text_capacity, required_text_capacity, enabled_payloads,
                                      &group, table_sets);
    if (status == CUI_BRIDGE_OK)
        *out = value;
    return status;
}
