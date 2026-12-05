/* SPDX-License-Identifier: MIT */
#include "../examples/badge_recipes/inbox.h"
#include "../examples/composed_apps/app.h"
#include "../examples/plot_recipes/weekly_deployments.h"
#include "../examples/settings_recipes/alert_description.h"
#include "../examples/settings_recipes/workspace_pages.h"
#include "../examples/skeleton_recipes/scene.h"
#include "../src/components/cui_control_width_internal.h"
#include "../src/core/cui_background_prepare_internal.h"
#include "../src/core/cui_focus_entry_internal.h"
#include "../src/core/cui_ordered_input_internal.h"
#include "../src/core/cui_text_input_internal.h"
#include "gallery_avatars.h"
#include "touch_page_host.h"
static cui_touch_page_host page_touch_host;
static unsigned page_touch_cancels;
#include "cui/cui_button_styles.h"
#include "cui/cui_calendar_presentation.h"
#include "cui/cui_carousel.h"
#include "cui/cui_chart.h"
#include "cui/cui_choice.h"
#include "cui/cui_chrome.h"
#include "cui/cui_color_entry.h"
#include "cui/cui_color_picker_popup.h"
#include "cui/cui_command_events.h"
#include "cui/cui_components.h"
#include "cui/cui_dropdown_button_metadata.h"
#include "cui/cui_dropdown_button_styles.h"
#include "cui/cui_scroll_events.h"
#ifdef CUI_GALLERY_SHAPED_TEXT
#include "modules/cui_shaped_text_bridge.h"
#endif
#ifdef CUI_GALLERY_REGEX
#include "cui/cui_regex.h"
#endif
#include "cui/cui_clipboard.h"
#include "cui/cui_content.h"
#include "cui/cui_date_picker_actions.h"
#include "cui/cui_date_picker_calendar.h"
#include "cui/cui_date_time_picker.h"
#include "cui/cui_description.h"
#include "cui/cui_dialog_composition_styled.h"
#include "cui/cui_disclosure_events.h"
#include "cui/cui_dock.h"
#include "cui/cui_effects.h"
#include "cui/cui_form.h"
#include "cui/cui_hover_card_extended.h"
#include "cui/cui_icon.h"
#include "cui/cui_kbd.h"
#include "cui/cui_media.h"
#include "cui/cui_message.h"
#include "cui/cui_multiline_events.h"
#include "cui/cui_numeric.h"
#include "cui/cui_otp.h"
#include "cui/cui_picker.h"
#include "cui/cui_picker_events.h"
#include "cui/cui_plot.h"
#include "cui/cui_questionnaire_keyboard.h"
#include "cui/cui_questionnaire_presentation.h"
#include "cui/cui_questionnaire_progress.h"
#include "cui/cui_radio_group.h"
#include "cui/cui_resizable.h"
#include "cui/cui_responsive.h"
#include "cui/cui_responsive_panes.h"
#include "cui/cui_root.h"
#include "cui/cui_scroll.h"
#include "cui/cui_settings.h"
#include "cui/cui_sidebar.h"
#include "cui/cui_speech.h"
#include "cui/cui_status.h"
#include "cui/cui_stepper_navigation.h"
#include "cui/cui_stepper_presentation.h"
#include "cui/cui_styled_slider_model.h"
#include "cui/cui_surface.h"
#include "cui/cui_table_events.h"
#include "cui/cui_tabs_events.h"
#include "cui/cui_text_overflow.h"
#include "cui/cui_text_view.h"
#include "cui/cui_textarea.h"
#include "cui/cui_time_field_v1.h"
#include "cui/cui_toolbar.h"
#include "cui/cui_tree_events.h"
#include "cui/cui_video_controls.h"
#include "cui/cui_virtual.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__wasm__)
__attribute__((import_module("host"),
               import_name("measure"))) extern float host_measure(const char *, size_t, float);
__attribute__((import_module("host"), import_name("measure_styled"))) extern float
host_measure_styled(const char *, size_t, float, int, int, int, uint32_t);
__attribute__((import_module("host"), import_name("font_metrics"))) extern int
host_font_metrics(float, int, int, int, uint32_t, float *);
__attribute__((import_module("host"), import_name("clipboard_text"))) extern const char *
host_clipboard_text(size_t *);
__attribute__((import_module("host"), import_name("clipboard_write"))) extern int
host_clipboard_write(const char *, size_t);
__attribute__((import_module("host"), import_name("clipboard_start"))) extern int
host_clipboard_start(uint64_t, const char *, size_t);
#else
static float host_measure(const char *s, size_t n, float size) {
    (void)s;
    return n * size * .6f;
}
static float host_measure_styled(const char *s, size_t n, float size, int weight, int italic,
                                 int monospace, uint32_t family) {
    (void)family;
    (void)weight;
    (void)italic;
    (void)monospace;
    return host_measure(s, n, size);
}
static int host_font_metrics(float size, int weight, int italic, int monospace, uint32_t family,
                             float *out) {
    (void)family;
    (void)size;
    (void)weight;
    (void)italic;
    (void)monospace;
    (void)out;
    return 0;
}
static const char *host_clipboard_text(size_t *length) {
    (void)length;
    return NULL;
}
static int host_clipboard_write(const char *text, size_t length) {
    (void)text;
    (void)length;
    return 0;
}
static int host_clipboard_start(uint64_t ticket, const char *text, size_t length) {
    (void)ticket;
    (void)text;
    (void)length;
    return 0;
}
#endif
static cui_str gallery_edit_clipboard_get(void *user) {
    (void)user;
    size_t length = 0;
    const char *text = host_clipboard_text(&length);
    /* An unavailable transfer must fail insertion rather than replace a
     * selected value with an empty string. */
    return text && length ? (cui_str){text, length} : (cui_str){"\xff", 1};
}
static bool gallery_edit_clipboard_set(void *user, cui_str text) {
    (void)user;
    return text.length && host_clipboard_write(text.data, text.length) != 0;
}
static const cui_platform gallery_edit_clipboard = {
    .capabilities = CUI_PLATFORM_CLIPBOARD,
    .clipboard_get = gallery_edit_clipboard_get,
    .clipboard_set = gallery_edit_clipboard_set,
};
static char editor_buffer[8192] =
    "/* A native CUI component */\n#include <cui/cui_components.h>\n\nvoid "
    "draw_profile(cui_context *ui, const cui_theme *theme) {\n    cui_label(ui, theme, "
    "cui_string(\"Welcome, Ada\"));\n    if (cui_button(ui, cui_id_from(ui, \"save\"), theme,\n    "
    "               cui_string(\"Save profile\"), false)) {\n        save_profile();\n    }\n}\n";
static char editor_query_buffer[128], editor_replacement_buffer[128], editor_replace_scratch[8192];
static char editor_clipboard_scratch[sizeof(editor_buffer) + CUI_EDIT_MAX_SELECTIONS];
static cui_edit *editor_replacement;
static cui_editor_match editor_matches[512];
static cui_editor_matcher editor_matcher;
static cui_edit *editor_edit, *editor_query;
static cui_editor_state editor_state;
static cui_edit_selection editor_selections[8];
static cui_edit_selection_snapshot editor_selection_history[65];
static cui_editor_cursor_anchor editor_cursor_anchors[8];
static cui_editor_search_state editor_search;
static const cui_editor_completion_item editor_completions[] = {
    {{"cui_label", 9}, {"Draw a themed label", 18}, {"cui_label", 9}},
    {{"cui_button", 10}, {"Draw an interactive button", 26}, {"cui_button", 10}},
    {{"cui_begin_box", 13}, {"Compose a layout", 16}, {"cui_begin_box", 13}},
};
static cui_editor_fold editor_folds[] = {{.start_line = 3, .end_line = 9}};
static cui_textarea_line editor_lines[512];
double gallery_editor_stat(int field) {
    cui_edit_state state = cui_edit_get_state(editor_edit);
    switch (field) {
    case 0:
        return (double)state.cursor;
    case 1:
        return (double)state.anchor;
    case 2:
        return (double)state.length;
    case 3:
        return (double)editor_matcher.count;
    case 4:
        return editor_search.open;
    case 5:
        return (double)editor_state.view.fold_count;
    case 6:
        return editor_folds[0].collapsed;
    case 7:
        return editor_state.completion.open;
    case 8:
        return (double)editor_state.completion.selected;
    case 9:
        return (double)editor_state.completion.count;
    case 10:
        return editor_search.replace_mode;
    case 11:
        return editor_matcher.case_insensitive;
    case 12:
        return (double)editor_matcher.current;
    case 13: {
        size_t count = 0;
        cui_edit_get_selections(editor_edit, &count);
        return (double)count;
    }
    case 14:
        return editor_state.view.viewport.x;
    case 15:
        return editor_state.view.viewport.y;
    case 16:
        return editor_state.view.viewport.w;
    case 17:
        return editor_state.view.line_height;
    case 18: {
        size_t count = 0, selected = 0;
        const cui_edit_selection *selections = cui_edit_get_selections(editor_edit, &count);
        for (size_t i = 0; i < count; ++i)
            selected += selections[i].cursor > selections[i].anchor
                            ? selections[i].cursor - selections[i].anchor
                            : selections[i].anchor - selections[i].cursor;
        return (double)selected;
    }
    default:
        return -1;
    }
}
static cui_context *ui;
static cui_theme current_theme;
static int scrollbar_policy, scrollbar_width = 10, scrollbar_radius;
static bool scrollbar_track = true;
static int control_cursor = -1;

void gallery_control_cursor(int cursor) {
    control_cursor = cursor >= CUI_CURSOR_DEFAULT && cursor <= CUI_CURSOR_HELP ? cursor : -1;
}
static void gallery_apply_control_cursor(cui_id id) {
    if (control_cursor >= 0)
        (void)cui_set_cursor(ui, id, (cui_cursor)control_cursor);
}

void gallery_scrollbar_options(int policy, int width, int radius, int track) {
    scrollbar_policy = policy >= 0 && policy <= 3 ? policy : 0;
    scrollbar_width = width >= 4 && width <= 24 ? width : 10;
    scrollbar_radius = radius >= 0 && radius <= 12 ? radius : 0;
    scrollbar_track = track != 0;
}
static void gallery_progress_content(cui_context *, void *);
static int gallery_preset_index = -1;
static uint32_t typography_family;
static float typography_size = 24;
static int typography_weight;
static bool typography_italic;
static int typography_paint_mode;
static int typography_alignment = -1;
static float typography_line_height_ratio;
static cui_text_wrap_mode typography_wrap;
static float typography_tracking;
#ifdef CUI_GALLERY_SHAPED_TEXT
void gallery_typography_tracking(float value) {
    if (isfinite(value) && value >= -.5f && value <= 6)
        typography_tracking = value;
}
#endif
static const char typography_title[] = "WiiW: Build with CUI";
static const char typography_mixed_text[] =
    u8"\u0645\u0631\u0627\u062C\u0639\u0629 CUI release notes and workspace settings"
    u8"\u2028(123) ??\n\u2067\u0645\u0631\u0627\u062C\u0639\u0629\u2069 Release"
    u8"\u2028(456) ??";
static bool gallery_typography_paragraph(void) {
    return typography_paint_mode == 1 || typography_paint_mode >= 3;
}
static const char *gallery_typography_sample(void) {
    return typography_paint_mode == 3 || typography_paint_mode == 4 ? typography_mixed_text
                                                                    : typography_title;
}
static float gallery_typography_line_height(void) {
    const float ratio = typography_paint_mode == 5 ? 1.75f : 1.25f;
    return typography_size *
           (typography_line_height_ratio > 0 ? typography_line_height_ratio : ratio);
}
void gallery_typography_options(uint32_t family, float size, int weight, int italic, int paint_mode,
                                int align, float line_height_ratio, int wrap) {
    typography_paint_mode = paint_mode >= 0 && paint_mode <= 5 ? paint_mode : 0;
    typography_alignment = align >= CUI_TEXT_ALIGN_LEFT && align <= CUI_TEXT_ALIGN_END ? align : -1;
    typography_line_height_ratio =
        line_height_ratio >= 1 && line_height_ratio <= 2.5f ? line_height_ratio : 0;
    typography_wrap = wrap >= CUI_TEXT_WRAP_WORDS && wrap <= CUI_TEXT_WRAP_ANYWHERE
                          ? (cui_text_wrap_mode)wrap
                          : CUI_TEXT_WRAP_WORDS;
    typography_family = family;
    typography_size = isfinite(size) && size >= 8 && size <= 128 ? size : 24;
    typography_weight =
        weight >= 0 && weight < CUI_TEXT_WEIGHT_COUNT ? weight : CUI_TEXT_WEIGHT_NORMAL;
    typography_italic = italic != 0;
}

void gallery_theme_preset(int index) {
    gallery_preset_index = index >= 0 && (size_t)index < cui_theme_preset_count() ? index : -1;
}

int gallery_theme_channel(int field, int channel) {
    cui_color color = field == 1   ? current_theme.text
                      : field == 2 ? current_theme.primary
                                   : current_theme.background;
    return channel == 0 ? color.r : channel == 1 ? color.g : channel == 2 ? color.b : color.a;
}
static bool redraw, reduced_motion, compact_density;
static bool progress_indeterminate;
static int progress_shape;
static unsigned char progress_circle_pixels[1056 * 1056 * 4];
static cui_progress_circle_state progress_circle_state = {progress_circle_pixels,
                                                          sizeof progress_circle_pixels, 0};
static cui_progress_motion progress_motion;
static cui_loading_motion spinner_motion;
static bool kbd_alternate;
static unsigned kbd_refreshes;
enum { GALLERY_KBD_REFRESH = 1 };
static const struct {
    cui_key key;
    cui_kbd_stroke stroke;
} kbd_refresh_bindings[] = {
    {CUI_KEY_P, {CUI_MOD_SHIFT, CUI_STR("p")}},
    {CUI_KEY_K, {CUI_MOD_SHIFT, CUI_STR("k")}},
};
static size_t gallery_kbd_lookup(void *user, const cui_kbd_binding_query *query,
                                 const cui_kbd_stroke **strokes) {
    const bool *alternate = user;
    if (query->action != GALLERY_KBD_REFRESH || query->scope != CUI_KBD_BINDING_CURRENT)
        return 0;
    *strokes = &kbd_refresh_bindings[*alternate].stroke;
    return 1;
}
static skeleton_example_state skeleton_recipe;
static bool skeleton_loading = true;
static int skeleton_appearance;
static skeleton_example_layout skeleton_layout;
static float skeleton_rem = 16;
void gallery_skeleton_options(int loading, int appearance, int layout, int rem) {
    skeleton_loading = loading != 0;
    skeleton_appearance = appearance;
    skeleton_layout = layout == 1   ? SKELETON_EXAMPLE_ARTICLES
                      : layout == 2 ? SKELETON_EXAMPLE_TABLE
                                    : SKELETON_EXAMPLE_PROFILE;
    skeleton_rem = rem == 12 || rem == 20 ? (float)rem : 16;
}
static float spinner_size = 16;
static int spinner_icon, spinner_color, spinner_easing, spinner_sizing;
static float spinner_rem = 16, spinner_paint_size, spinner_paint_radians, spinner_ease_input;
static unsigned spinner_paints, spinner_ease_calls;
static cui_loading_motion_result spinner_result;
static bool spinner_valid, spinner_unchanged;
void gallery_spinner_options(float size, int icon, int color, int easing) {
    spinner_size = isfinite(size) && size >= 1 && size <= 128 ? size : 16;
    spinner_icon = icon >= 0 && icon <= 3 ? icon : 0;
    spinner_color = color >= 0 && color <= 2 ? color : 0;
    spinner_easing = easing >= 0 && easing <= 8 ? easing : 0;
}
void gallery_spinner_contract_options(int sizing, float rem) {
    spinner_sizing = sizing >= 0 && sizing <= 5 ? sizing : 0;
    spinner_rem = isfinite(rem) && rem >= 0 && rem <= 64 ? rem : 16;
}
double gallery_spinner_contract(unsigned field) {
    switch (field) {
    case 0:
        return spinner_valid;
    case 1:
        return spinner_result.phase;
    case 2:
        return spinner_result.active;
    case 3:
        return spinner_result.next_wake_seconds;
    case 4:
        return spinner_paints;
    case 5:
        return spinner_paint_size;
    case 6:
        return spinner_paint_radians;
    case 7:
        return spinner_unchanged;
    case 8:
        return spinner_motion.last_time;
    case 9:
        return spinner_motion.started;
    case 10:
        return spinner_ease_calls;
    case 11:
        return spinner_ease_input;
    case 12:
        return cui_bounds(ui, cui_id_from(ui, "spinner")).w;
    case 13:
        return cui_bounds(ui, cui_id_from(ui, "spinner")).h;
    default:
        return 0;
    }
}
static float gallery_spinner_ease(float phase, void *user) {
    (void)user;
    spinner_ease_calls++;
    spinner_ease_input = phase;
    switch (spinner_easing) {
    case 2:
        return .25f;
    case 3:
        return -.75f;
    case 4:
        return 1.25f;
    case 5:
        return phase + .25f;
    case 6:
        return NAN;
    case 7:
        return INFINITY;
    case 8:
        return -INFINITY;
    default:
        return phase;
    }
}

typedef struct {
    cui_icon_state icon;
    bool ready;
} gallery_spinner_artwork;

static void gallery_spinner_artwork_collect(void *resource) {
    cui_icon_state_collect(&((gallery_spinner_artwork *)resource)->icon);
}

static void gallery_spinner_artwork_destroy(void *resource) {
    cui_icon_state_destroy(&((gallery_spinner_artwork *)resource)->icon);
}

static bool gallery_spinner_icon(cui_context *context, cui_id id, const cui_theme *theme,
                                 float size, cui_color color, float radians, void *user) {
    spinner_paints++;
    spinner_paint_size = size;
    spinner_paint_radians = radians;
    cui_icon_options options = {.size = CUI_ICON_CUSTOM,
                                .custom_size = size,
                                .custom_color = true,
                                .color = color,
                                .custom_transform = true,
                                .transform = cui_icon_rotation(radians)};
    if (user)
        return cui_icon_named(context, id, theme, cui_string(user), options) == CUI_ICON_OK;
    gallery_spinner_artwork *artwork =
        cui_resource_get(context, id, UINT64_C(0x6d5c60713bb44f7a), sizeof(*artwork),
                         gallery_spinner_artwork_collect, gallery_spinner_artwork_destroy);
    if (!artwork)
        return false;
    if (!artwork->ready) {
        artwork->ready = cui_icon_set_data(
            &artwork->icon, cui_string("<svg viewBox='0 0 24 24'>"
                                       "<path d='M12 2 L20 14 L12 20 L6 13 L11 13 Z'/></svg>"));
        if (!artwork->ready)
            return false;
    }
    return cui_icon(context, id, theme, &artwork->icon, options) == CUI_ICON_OK;
}

static double host_seconds;
static float host_dt = 1.0f / 60, host_frame_dt = 1.0f / 60;
static cui_draw_list draw;
static cui_draw_list_v2 draw_v2;
static bool gallery_backgrounds_enabled;
enum {
    GALLERY_BACKGROUND_PIXELS = 1024 * 1024,
    GALLERY_BACKGROUND_FRAME_PIXELS = 2 * GALLERY_BACKGROUND_PIXELS,
};
static const cui_frame_v2_options gallery_background_frame = {
    .size = sizeof(cui_frame_v2_options),
    .support = {.size = sizeof(cui_draw_v2_support),
                .abi_version = CUI_DRAW_ABI_V2,
                .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1,
                .features = CUI_DRAW_V2_FEATURE_BACKGROUNDS,
                .max_commands = 2048,
                .max_backgrounds = 64,
                .max_pixels = GALLERY_BACKGROUND_FRAME_PIXELS,
                .max_pixels_per_background = GALLERY_BACKGROUND_PIXELS,
                .cpu_bytes = GALLERY_BACKGROUND_FRAME_PIXELS * 4,
                .texture_bytes = GALLERY_BACKGROUND_FRAME_PIXELS * 4,
                .transfer_bytes = GALLERY_BACKGROUND_FRAME_PIXELS * 4,
                .metadata_bytes = 8 * 1024},
    .required_features = CUI_DRAW_V2_FEATURE_BACKGROUNDS,
};

int gallery_backgrounds_negotiate(unsigned version, unsigned output) {
    gallery_backgrounds_enabled = version == gallery_background_frame.support.abi_version &&
                                  output == gallery_background_frame.support.background_output;
    return gallery_backgrounds_enabled || (!version && !output);
}
static const cui_semantic *semantics;
static size_t semantic_count;
static bool checked, enabled = true, toggled;
static int description_columns = 3, description_vertical, description_plain, description_size;
static cui_scroll_state description_preview_scroll;
static int status_right = 1, status_custom;
static bool chrome_typography, dock_auto_titles;
static void gallery_chrome_text_scope(cui_context *ui) {
    (void)cui_set_text_defaults_v2(
        ui,
        (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                         CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
                               .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                               .font_size = 20,
                               .line_height = 28});
}
static int resizable_vertical, resizable_disabled, resizable_nested;
static cui_resizable_slot resizable_inner_slots[2];
static cui_resizable_state resizable_inner_state;
static bool resizable_inner_disabled;
static unsigned resizable_document;
static cui_resizable_slot resizable_slots[2];
static cui_resizable_state resizable_state;
static cui_resize_event resizable_outer_event, resizable_inner_event;
static const cui_resize_event *resizable_last_event;
static cui_carousel_state carousel_state;
static cui_carousel_geometry carousel_geometry[4];
static unsigned carousel_changes;
static cui_carousel_selection_event carousel_latest;
static int carousel_axis, carousel_looping, carousel_visible = 1;
static cui_settings_state settings_state;
static settings_alert_description settings_email_description;
static bool settings_email_description_ready;
static cui_scroll_state settings_preview_scroll;
static cui_settings_page_state settings_pages_state[2];
static char settings_search_buffer[96], settings_name_buffer[96] = "Ada";
static char settings_number_buffer[64] = "15";
static cui_edit *settings_search_edit, *settings_name_edit;
static cui_input_state settings_name_state;
static cui_number_state settings_number_state;
static bool settings_email = true, settings_desktop, settings_usage;
static double settings_refresh = 15;
static cui_id settings_mode;
static cui_settings_dropdown_state settings_mode_menu;
static cui_menu_entry settings_mode_entries[3];
static bool settings_mode_checks[3];
static int settings_size, settings_variant;
static cui_settings_result settings_result;
static settings_workspace_pages settings_workspace_model;
static cui_settings_virtual *settings_workspace_viewport;
static cui_settings_state settings_workspace_state;
static cui_settings_page_state settings_workspace_page_state;
static char settings_workspace_search[96];
static bool settings_show_workspaces, settings_reveal_workspace;
static size_t settings_mounted_groups;
static char command_query_buffer[256];
static cui_edit *command_query;
static cui_command_row command_rows[32];
static cui_command_state command_state;
static cui_surface_state command_surface;
static int command_modal, command_loading, command_filterable = 1;
static bool command_details, command_large_text, command_surface_style;
static unsigned command_actions, command_confirms, command_cancels, command_session_closes;
static unsigned command_open_pending;
static cui_command_index command_last;
static bool command_focus_pending, command_reset_on_open;
static cui_text_view_state text_view_state;
static cui_text_view_scroll_anchor_v1 text_view_scroll_anchor;
static char text_view_source[4096], text_view_rendered[4096], text_view_document[4096];
static cui_text_view_mapping text_view_mapping[4096];
static cui_text_view_span text_view_spans[512];
static cui_text_view_block text_view_blocks[256];
static cui_text_view_glyph text_view_glyphs[4096];
static cui_text_view_highlight text_view_highlights[32];
enum { GALLERY_TEXT_VIEW_BILINGUAL = 3 };
static int text_view_sample, text_view_scrollable, text_view_fade;
static bool text_view_reading_type;
static uint32_t text_view_code_family;
static cui_text_view_motion text_view_motion = {.duration = .35f};
static int text_view_links;
static const char *text_view_link_feedback = "Activate the guide link.";
static cui_text_view_error text_view_error;
static bool gallery_text_view_load(void);
static unsigned char chart_pixels[1600 * 800 * 4];
static cui_chart_state chart_state;
static int chart_kind, chart_curve, chart_dots, chart_labels, chart_animate, chart_value_axis;
static bool chart_custom_rows, chart_series_legend, chart_large_axis;
static uint32_t chart_hidden_series;
static int chart_tooltip_appearance;
static unsigned chart_tooltip_calls;
static cui_plot_result chart_result;
static unsigned chart_revision = 1;
static cui_questionnaire_state questionnaire_state;
static cui_questionnaire_item_runtime questionnaire_runtime[2];
static cui_questionnaire_choice_runtime questionnaire_choice_runtime[3];
static char questionnaire_text[768];
static char questionnaire_input_buffer[128];
static cui_edit *questionnaire_edit;
static cui_questionnaire_input_state questionnaire_input_view;
static unsigned questionnaire_events[4];
static int questionnaire_size, questionnaire_numbers, questionnaire_custom,
    questionnaire_progress_mode, questionnaire_presentation_mode;
static char questionnaire_progress_label[96], questionnaire_progress_visible[48];
static const cui_questionnaire_choice questionnaire_choices[] = {
    {.value = {"build", 5},
     .label = {"Build a native app", 18},
     .description = {"Portable desktop UI", 19}},
    {.value = {"explore", 7},
     .label = {"Explore components", 18},
     .description = {"Browse the CUI catalog", 22}},
    {.value = {"prototype", 9},
     .label = {"Prototype a screen", 18},
     .description = {"Try a focused example", 21}}};
static void questionnaire_indicator(cui_context *context, cui_id id,
                                    const cui_questionnaire_choice_view *view, void *user) {
    const cui_theme *theme = user;
    (void)cui_icon_named(context, id, theme,
                         view->selected ? cui_string("circle-check") : cui_string("circle-user"),
                         (cui_icon_options){.size = CUI_ICON_SMALL,
                                            .color = view->selected ? theme->primary : theme->muted,
                                            .custom_color = true});
}
static void questionnaire_content(cui_context *context, cui_id id,
                                  const cui_questionnaire_choice_view *view, void *user) {
    const cui_theme *theme = user;
    (void)id;
    cui_text(context, questionnaire_choices[view->choice].label, theme->font_size, theme->text);
    cui_text(context, cui_string("Custom content slot"), theme->font_size - 2, theme->muted);
}
static void questionnaire_shortcut(cui_context *context, cui_id id,
                                   const cui_questionnaire_choice_view *view, void *user) {
    const cui_theme *theme = user;
    (void)id;
    char key[2] = {view->shortcut ? view->shortcut : '-', 0};
    cui_text(context, cui_string(key), theme->font_size - 2, theme->muted);
}
static cui_questionnaire_item questionnaire_items[2];
static void gallery_questionnaire_event(const cui_questionnaire_state *state,
                                        cui_questionnaire_event event, void *user) {
    (void)state;
    (void)user;
    if ((unsigned)event.kind < 4)
        questionnaire_events[event.kind]++;
    redraw = true;
}
void gallery_questionnaire_options(int size, int numbers, int custom) {
    questionnaire_size = size >= 0 && size <= 3 ? size : 0;
    questionnaire_numbers = numbers < 0 ? -1 : numbers != 0;
    questionnaire_custom = custom != 0;
}
void gallery_questionnaire_progress_mode(int mode) {
    questionnaire_progress_mode = mode >= 0 && mode <= 4 ? mode : 0;
}
void gallery_questionnaire_presentation_mode(int mode) {
    questionnaire_presentation_mode = mode >= 0 && mode <= 4 ? mode : 0;
}
static cui_questionnaire_text_options gallery_questionnaire_text(void) {
    cui_questionnaire_text_options p = {0};
    if (questionnaire_presentation_mode >= 2)
        p.policy = CUI_QUESTIONNAIRE_TEXT_TOKENS;
    if (questionnaire_presentation_mode == 3)
        p.text = (cui_questionnaire_text_refinement){.fields = CUI_QUESTIONNAIRE_TEXT_SIZE |
                                                               CUI_QUESTIONNAIRE_TEXT_LINE_HEIGHT |
                                                               CUI_QUESTIONNAIRE_TEXT_STYLE,
                                                     .font_size = 17,
                                                     .line_height = 26,
                                                     .style = {.weight = CUI_TEXT_WEIGHT_NORMAL}};
    return p;
}
static void questionnaire_named_content(cui_context *context, cui_id id,
                                        const cui_questionnaire_choice_view *view, void *user) {
    const cui_theme *theme = user;
    cui_text(context, questionnaire_choices[view->choice].label, theme->font_size, theme->text);
    cui_questionnaire_options base = {.size = view->size,
                                      .design_size = view->design_size,
                                      .density = view->design_size ? theme->font_size / 16 : 0};
    (void)cui_questionnaire_choice_description_ex(context, id, theme,
                                                  questionnaire_choices[view->choice].description,
                                                  base, gallery_questionnaire_text());
}
static void questionnaire_error_child(cui_context *context, cui_id id,
                                      const cui_questionnaire_text_view *view, void *user) {
    (void)user;
    cui_begin_box(context, id, (cui_box){.width = -1, .gap = 4});
    cui_begin_box(context, 0, (cui_box){.width = 88, .height = 3, .background = view->color});
    cui_end_box(context);
    cui_text_ex(context, view->text, view->font_size, view->color, view->line_height, view->style);
    cui_end_box(context);
}
static void questionnaire_progress_child(cui_context *context, cui_id id,
                                         const cui_questionnaire_progress_view *view, void *user) {
    (void)user;
    cui_begin_box(context, id, (cui_box){.row = true, .gap = 8, .align_y = CUI_ALIGN_CENTER});
    cui_text_ex(context, cui_string(questionnaire_progress_visible), view->font_size, view->color,
                view->line_height, view->style);
    cui_color track = view->color;
    track.a = 32;
    cui_begin_box(context, 0, (cui_box){.width = 96, .height = 4, .background = track});
    cui_begin_box(
        context, 0,
        (cui_box){.width = view->total ? 96.f * (float)view->current / (float)view->total : 0,
                  .height = 4,
                  .background = view->color});
    cui_end_box(context);
    cui_end_box(context);
    cui_end_box(context);
}
static void gallery_questionnaire_progress(cui_id id, const cui_theme *theme,
                                           cui_questionnaire_options options) {
    if (!questionnaire_progress_mode) {
        cui_questionnaire_progress(ui, id, theme, &questionnaire_state, options);
        return;
    }
    size_t position = cui_questionnaire_position(&questionnaire_state);
    size_t current = position == SIZE_MAX ? 0 : position + 1;
    size_t total = cui_questionnaire_total(&questionnaire_state);
    int a = snprintf(questionnaire_progress_label, sizeof questionnaire_progress_label,
                     "Frage %zu von %zu", current, total);
    int b = snprintf(questionnaire_progress_visible, sizeof questionnaire_progress_visible,
                     "%zu / %zu", current, total);
    if (a < 0 || (size_t)a >= sizeof questionnaire_progress_label || b < 0 ||
        (size_t)b >= sizeof questionnaire_progress_visible)
        return;
    cui_questionnaire_progress_options p = {.fields = CUI_QUESTIONNAIRE_PROGRESS_LABEL,
                                            .label = {questionnaire_progress_label, (size_t)a}};
    if (questionnaire_progress_mode == 2) {
        p.fields |= CUI_QUESTIONNAIRE_PROGRESS_VISIBLE;
        p.visible = (cui_str){questionnaire_progress_visible, (size_t)b};
    } else if (questionnaire_progress_mode == 3)
        p.render_child = questionnaire_progress_child;
    else if (questionnaire_progress_mode == 4)
        p.text = (cui_questionnaire_text_refinement){.fields = CUI_QUESTIONNAIRE_TEXT_SIZE |
                                                               CUI_QUESTIONNAIRE_TEXT_LINE_HEIGHT |
                                                               CUI_QUESTIONNAIRE_TEXT_STYLE,
                                                     .font_size = 18,
                                                     .line_height = 28,
                                                     .style = {.weight = CUI_TEXT_WEIGHT_NORMAL}};
    (void)cui_questionnaire_progress_ex(ui, id, theme, &questionnaire_state, options, p);
}
float gallery_questionnaire_stats(int field) {
    return field == 0    ? (float)questionnaire_state.current
           : field == 1  ? (float)questionnaire_state.complete
           : field == 2  ? (float)questionnaire_state.pending_confirm
           : field == 3  ? (float)questionnaire_events[CUI_QUESTIONNAIRE_CURRENT_CHANGED]
           : field == 4  ? (float)questionnaire_events[CUI_QUESTIONNAIRE_ANSWER_CHANGED]
           : field == 5  ? (float)questionnaire_events[CUI_QUESTIONNAIRE_COMPLETED]
           : field == 6  ? (float)questionnaire_events[CUI_QUESTIONNAIRE_SUBMIT]
           : field == 7  ? (float)cui_questionnaire_item_error(&questionnaire_state,
                                                               questionnaire_state.current)
                               .kind
           : field == 8  ? (float)cui_questionnaire_choice_selected(&questionnaire_state, 0, 0)
           : field == 9  ? (float)cui_questionnaire_choice_selected(&questionnaire_state, 0, 1)
           : field == 10 ? (float)cui_questionnaire_choice_selected(&questionnaire_state, 0, 2)
           : field == 11 ? (float)cui_questionnaire_item_status(&questionnaire_state, 1)
           : field == 12 ? (float)cui_questionnaire_freeform(&questionnaire_state, 1).length
                         : 0;
}
static cui_speech_state speech_state;
static char speech_transcript[512];
static cui_speech_message speech_messages[48];
static unsigned char speech_queue[32768];
static cui_speech_sink speech_sink;
static unsigned speech_events[5], speech_recognizer_closed, speech_capture_closed;
static unsigned speech_samples, speech_finishes;
static cui_speech_error speech_last_error;
static int speech_size, speech_unavailable;
static bool gallery_speech_available(void *user) {
    (void)user;
    return !speech_unavailable;
}
static cui_speech_error gallery_speech_start_recognizer(void *user, cui_speech_sink sink,
                                                        void **session) {
    (void)user;
    speech_sink = sink;
    *session = &speech_state;
    (void)cui_speech_report_ready(sink);
    return CUI_SPEECH_OK;
}
static cui_speech_error gallery_speech_start_input(void *user, cui_speech_format format,
                                                   cui_speech_sink sink, void **session) {
    (void)user;
    (void)format;
    (void)sink;
    *session = &speech_state;
    return CUI_SPEECH_OK;
}
static void gallery_speech_push_audio(void *user, void *session, const int16_t *pcm, size_t count) {
    (void)user;
    (void)session;
    (void)pcm;
    speech_samples += (unsigned)count;
}
static void gallery_speech_finish_recognizer(void *user, void *session) {
    (void)user;
    (void)session;
    speech_finishes++;
}
static void gallery_speech_close_recognizer(void *user, void *session) {
    (void)user;
    (void)session;
    speech_recognizer_closed++;
}
static void gallery_speech_close_input(void *user, void *session) {
    (void)user;
    (void)session;
    speech_capture_closed++;
}
static void gallery_speech_event(void *user, cui_speech_event event) {
    (void)user;
    speech_events[event.type]++;
    if (event.type == CUI_SPEECH_ERROR)
        speech_last_error = event.error;
}
void gallery_speech_options(int size, int unavailable) {
    speech_size = size >= CUI_SPEECH_MEDIUM && size <= CUI_SPEECH_XSMALL ? size : 0;
    speech_unavailable = unavailable != 0;
}
float gallery_speech_stats(int field) {
    return field == 0    ? (float)speech_state.status
           : field == 1  ? (float)cui_speech_transcript(&speech_state).length
           : field == 2  ? (float)speech_state.meter.length
           : field == 3  ? (float)speech_events[CUI_SPEECH_STARTED]
           : field == 4  ? (float)speech_events[CUI_SPEECH_PARTIAL]
           : field == 5  ? (float)speech_events[CUI_SPEECH_FINAL]
           : field == 6  ? (float)speech_events[CUI_SPEECH_CANCELLED]
           : field == 7  ? (float)speech_events[CUI_SPEECH_ERROR]
           : field == 8  ? (float)speech_samples
           : field == 9  ? (float)speech_capture_closed
           : field == 10 ? (float)speech_recognizer_closed
           : field == 11 ? (float)speech_finishes
                         : (float)speech_last_error;
}
const char *gallery_speech_text(void) {
    return cui_speech_transcript(&speech_state).data;
}
void gallery_chart_options(int kind, int curve, int dots, int labels, int animate, int value_axis,
                           int series_legend, int large_axis) {
    if (kind < CUI_CHART_LINE || kind > CUI_CHART_SANKEY)
        kind = CUI_CHART_LINE;
    bool legend = series_legend &&
                  (kind == CUI_CHART_LINE || kind == CUI_CHART_AREA || kind == CUI_CHART_RADAR);
    if (chart_kind != kind || chart_curve != curve || chart_dots != dots ||
        chart_labels != labels || chart_animate != animate || chart_value_axis != value_axis ||
        chart_series_legend != legend) {
        chart_revision++;
        redraw = true;
    }
    chart_kind = kind;
    chart_curve = curve;
    chart_dots = dots;
    chart_labels = labels;
    chart_animate = animate;
    chart_value_axis = value_axis;
    chart_series_legend = legend;
    const bool larger = large_axis != 0;
    redraw |= chart_large_axis != larger;
    chart_large_axis = larger;
    if (!legend)
        chart_hidden_series = 0;
}
void gallery_chart_content(int custom_rows) {
    bool next = custom_rows != 0;
    if (next != chart_custom_rows) {
        chart_custom_rows = next;
        redraw = true;
    }
}
void gallery_chart_appearance(int appearance) {
    if (appearance < 0 || appearance > 2)
        return;
    if (chart_tooltip_appearance != appearance) {
        chart_tooltip_appearance = appearance;
        redraw = true;
    }
}
static bool gallery_chart_tooltip(const cui_chart_tooltip_info *info,
                                  cui_chart_tooltip_builder *builder, void *user) {
    (void)user;
    chart_tooltip_calls++;
    if (info->has_fallback_title && !cui_chart_tooltip_set_title(builder, info->fallback_title))
        return false;
    for (size_t i = 0; i < info->value_count; i++) {
        char value[48];
        int written = snprintf(value, sizeof value, "%.0f", info->values[i]);
        if (written < 0 || (size_t)written >= sizeof value)
            return false;
        cui_chart_tooltip_row row = {.has_swatch = true,
                                     .swatch = info->series_colors[i],
                                     .label = info->series_labels[i].length
                                                  ? info->series_labels[i]
                                                  : cui_string("Activity"),
                                     .value = {value, (size_t)written}};
        if (!cui_chart_tooltip_add_row(builder, &row))
            return false;
    }
    return cui_chart_tooltip_add_row(
        builder, &(cui_chart_tooltip_row){.label = {"Reporting period", 16}, .value = {"2026", 4}});
}
float gallery_chart_stats(int field) {
    return field == 0   ? (float)chart_result
           : field == 1 ? (float)chart_state.hovered
           : field == 2 ? chart_state.rendered_reveal_progress
           : field == 3 ? (float)chart_state.revision
           : field == 5 ? (float)chart_tooltip_calls
           : field == 6 ? (float)chart_custom_rows
           : field == 7 ? (float)chart_tooltip_appearance
           : field == 8 ? (float)chart_hidden_series
                        : (float)chart_revision;
}
static void gallery_chart_label_defaults(cui_context *ui) {
    (void)cui_set_text_defaults_v2(ui,
                                   (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_MONOSPACE |
                                                                    CUI_TEXT_DEFAULT_FONT_SIZE |
                                                                    CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                                          .style = {.monospace = true},
                                                          .font_size = 14,
                                                          .line_height = 18});
}
static void gallery_chart_legend(cui_context *ui, const cui_theme *theme, bool disabled,
                                 cui_color actual, cui_color plan) {
    const cui_color colors[] = {actual, plan};
    const char *names[] = {"Activity", "Plan"};
    cui_id group = cui_id_from(ui, "chart-series-legend");
    cui_begin_box(ui, group, (cui_box){.row = true, .gap = 18, .align_y = CUI_ALIGN_CENTER});
    if (chart_large_axis)
        gallery_chart_label_defaults(ui);
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        uint32_t bit = 1u << i;
        bool visible = (chart_hidden_series & bit) == 0;
        cui_id item = group ^ (UINT64_C(0x71aafe5d83d75e00) + 4 * i);
        cui_begin_box(ui, item, (cui_box){.row = true, .gap = 6, .align_y = CUI_ALIGN_CENTER});
        if (cui_checkbox(ui, item ^ 1, theme, cui_string(names[i]), &visible, disabled)) {
            chart_hidden_series = visible ? chart_hidden_series & ~bit : chart_hidden_series | bit;
            ++chart_revision;
            redraw = true;
        }
        cui_color swatch = colors[i];
        if (!visible)
            swatch.a /= 3;
        cui_begin_box(ui, item ^ 2,
                      (cui_box){.width = 9, .height = 9, .radius = 3, .background = swatch});
        cui_end_box(ui);
        cui_end_box(ui);
    }
    cui_end_box(ui);
}

typedef struct {
    unsigned builds, prepares, styles, overlays, content, dialogs, sheets, notices;
} gallery_root_counts;
static gallery_root_counts root_counts;
static cui_root_registry root_registry;
static cui_root_plugin root_plugin_entries[1];
static cui_root_plugin_instance root_plugin_instances[1];
static cui_root root_view;
static cui_root_surface root_dialog_slots[2];
static cui_surface_state root_dialog_surface, root_sheet_surface, root_activity_surface;
static cui_dialog_layout_v1 root_dialog_layout;
static cui_notification_state root_notices;
static cui_notification_entry root_notice_entries[4];
static bool root_dialog_checked, root_inspector_guides, root_activity_details, root_switch_sheet;
static bool root_disabled;
static unsigned root_notice_reviews;
static void gallery_root_notice_review(void *user, cui_notification_id id) {
    (void)user;
    (void)id;
    root_notice_reviews++;
    redraw = true;
}
static void *gallery_root_plugin_build(void *registration_user, void *window_user) {
    (void)window_user;
    gallery_root_counts *counts = registration_user;
    counts->builds++;
    return counts;
}
static void gallery_root_plugin_prepare(cui_context *context, void *state) {
    (void)context;
    ((gallery_root_counts *)state)->prepares++;
}
static void gallery_root_plugin_style(cui_context *context, void *state, cui_root_style *style) {
    (void)context;
    ((gallery_root_counts *)state)->styles++;
    style->padding = 18;
}
static void gallery_root_plugin_overlay(cui_context *context, void *state, cui_rect viewport) {
    ((gallery_root_counts *)state)->overlays++;
    cui_id id = cui_id_from(context, "root-plugin-overlay");
    cui_begin_absolute_box(context, id,
                           (cui_box){.width = 152,
                                     .height = 30,
                                     .padding = 5,
                                     .background = current_theme.secondary,
                                     .radius = current_theme.radius},
                           (cui_rect){viewport.w - 168, 12, 152, 30});
    cui_interact(context, id, CUI_ROLE_GROUP, cui_string("Root plugin overlay"), false, false, 0);
    cui_text(context, cui_string(root_inspector_guides ? "Layout guides on" : "Plugin overlay"), 12,
             current_theme.text);
    cui_end_box(context);
}
static void gallery_root_dialog_body(cui_context *context, const cui_dialog_frame *frame,
                                     void *user) {
    (void)frame;
    (void)user;
    root_counts.dialogs++;
    cui_checkbox(context, cui_id_from(context, "root-dialog-option"), &current_theme,
                 cui_string("Enable plugin option"), &root_dialog_checked, false);
}
static void gallery_root_dialog_footer(cui_context *context, const cui_dialog_frame *frame,
                                       void *user) {
    (void)user;
    (void)cui_dialog_action_v1(context, frame, &current_theme,
                               cui_id_from(context, "root-dialog-apply"),
                               cui_string("Apply root dialog"), CUI_DIALOG_CONFIRM,
                               (cui_button_options){.variant = CUI_BUTTON_PRIMARY});
}
static const cui_dialog_composition_v1 root_dialog_content = {
    .struct_size = sizeof(cui_dialog_composition_v1),
    .version = CUI_DIALOG_COMPOSITION_VERSION_1,
    .name = {"Root dialog", sizeof("Root dialog") - 1},
    .description = {"Choose which options the plugin enables.",
                    sizeof("Choose which options the plugin enables.") - 1},
    .present = (1u << CUI_DIALOG_BODY) | (1u << CUI_DIALOG_FOOTER),
    .slots = {[CUI_DIALOG_BODY] = {gallery_root_dialog_body, NULL},
              [CUI_DIALOG_FOOTER] = {gallery_root_dialog_footer, NULL}}};
static cui_root_composed_dialog_v1 root_dialog = {
    .layout = &root_dialog_layout, .options = {.margin = 16}, .composition = &root_dialog_content};
static void gallery_root_sheet_header(cui_context *context, const cui_theme *theme, void *user) {
    (void)user;
    cui_label(context, theme, cui_string("Workspace inspector"));
}
static void gallery_root_sheet_content(cui_context *context, void *user) {
    (void)user;
    root_counts.sheets++;
    cui_checkbox(context, cui_id_from(context, "root-inspector-guides"), &current_theme,
                 cui_string("Show layout guides"), &root_inspector_guides, root_disabled);
}
static void gallery_root_activity_content(cui_context *context, void *user) {
    (void)user;
    root_counts.sheets++;
    cui_checkbox(context, cui_id_from(context, "root-activity-details"), &current_theme,
                 cui_string("Show activity details"), &root_activity_details, root_disabled);
}
static void gallery_root_sheet_footer(cui_context *context, void *user) {
    cui_surface_state *sheet = user;
    const char *switch_label =
        sheet == &root_sheet_surface ? "Open activity sheet" : "Return to workspace";
    if (cui_button(context, cui_id_from(context, "root-sheet-next"), &current_theme,
                   cui_string(switch_label), root_disabled)) {
        root_switch_sheet = true;
        redraw = true;
    }
    if (cui_button(context, cui_id_from(context, "root-sheet-close"), &current_theme,
                   cui_string("Close root sheet"), false))
        cui_surface_close(context, sheet, CUI_SURFACE_CLOSED);
}
static cui_root_composed_sheet_v2 root_sheet = {
    .sheet = {.surface = &root_sheet_surface,
              .title = {"Root sheet", sizeof("Root sheet") - 1},
              .description = {"Inspect the workspace while it stays interactive.",
                              sizeof("Inspect the workspace while it stays interactive.") - 1},
              .options = {.edge = CUI_SHEET_BOTTOM, .height = 200, .margin = 8},
              .content = gallery_root_sheet_content},
    .composition = {.presentation.insets = {.bottom = 12, .left = 8, .right = 8},
                    .header = gallery_root_sheet_header,
                    .input = CUI_SHEET_INPUT_NONMODAL_V1},
    .footer = gallery_root_sheet_footer,
    .footer_user = &root_sheet_surface,
};
static cui_root_composed_sheet_v2 root_activity = {
    .sheet = {.surface = &root_activity_surface,
              .title = {"Activity sheet", sizeof("Activity sheet") - 1},
              .options = {.edge = CUI_SHEET_BOTTOM, .height = 148, .margin = 8},
              .content = gallery_root_activity_content},
    .composition = {.presentation.insets = {.bottom = 12, .left = 8, .right = 8},
                    .input = CUI_SHEET_INPUT_NONMODAL_V1},
    .footer = gallery_root_sheet_footer,
    .footer_user = &root_activity_surface,
};
static void gallery_root_content(cui_context *context, void *user) {
    (void)user;
    root_counts.content++;
    if (root_switch_sheet) {
        root_switch_sheet = false;
        cui_root_composed_sheet_v2 *next =
            root_activity_surface.overlay.open ? &root_sheet : &root_activity;
        (void)cui_root_sheet_replace_composed_v2(&root_view, context, next);
    }
    cui_begin_box(context, cui_id_from(context, "root-app-content"),
                  (cui_box){.width = 260, .gap = 10});
    cui_label(context, &current_theme, cui_string("Application content renders once"));
    cui_id dialog = cui_id_from(context, "root-dialog-trigger");
    if (cui_button(context, dialog, &current_theme, cui_string("Open root dialog"), root_disabled))
        (void)cui_root_dialog_open_composed_v1(&root_view, context, &root_dialog, dialog);
    cui_id sheet = cui_id_from(context, "root-sheet-trigger");
    if (cui_button(context, sheet, &current_theme, cui_string("Open root sheet"), root_disabled))
        (void)cui_root_sheet_open_composed_v2(&root_view, context, &root_sheet, sheet);
    bool notices_full = root_notices.count == root_notices.capacity;
    if (cui_button(context, cui_id_from(context, "root-notify"), &current_theme,
                   cui_string("Notify workspace"), root_disabled || notices_full)) {
        cui_notification notice = cui_notification_default();
        notice.id = (cui_notification_id){2, ++root_counts.notices};
        notice.title = cui_string("Workspace update");
        notice.message = cui_string("Your workspace tasks are ready to review. Check the latest "
                                    "changes before sharing the update with your team.");
        notice.action_label = cui_string("Review");
        notice.on_action = gallery_root_notice_review;
        notice.autohide = false;
        (void)cui_root_notification_push(&root_view, notice, host_seconds);
    }
    if (root_notice_reviews)
        cui_label(context, &current_theme, cui_string("Workspace update reviewed"));
    cui_end_box(context);
}
float gallery_root_stats(int field) {
    return field == 0    ? root_counts.builds
           : field == 1  ? root_counts.prepares
           : field == 2  ? root_counts.styles
           : field == 3  ? root_counts.overlays
           : field == 4  ? root_counts.content
           : field == 5  ? root_counts.dialogs
           : field == 6  ? root_counts.sheets
           : field == 7  ? root_notices.count
           : field == 8  ? root_dialog_surface.overlay.open
           : field == 9  ? root_sheet_surface.overlay.open || root_activity_surface.overlay.open
           : field == 10 ? root_notice_reviews
           : field == 11 ? root_dialog_checked
           : field == 12 ? root_dialog_layout.completed[0].w
           : field == 13 ? root_activity_surface.overlay.open
                         : 0;
}
enum { GALLERY_COMMAND_OPEN = 1, GALLERY_COMMAND_CLOSE };

typedef struct {
    bool retire_requested;
} gallery_command_session;

static cui_id gallery_command_action_id(void *user, cui_command_index path,
                                        const cui_command_item *item) {
    (void)user;
    (void)item;
    if (path.section != 0)
        return 0;
    return path.row == 0 ? GALLERY_COMMAND_OPEN : path.row == 3 ? GALLERY_COMMAND_CLOSE : 0;
}
static void gallery_command_dispatch(void *user, const cui_command_host_activation_v1 *event) {
    gallery_command_session *session = user;
    if (event->action == GALLERY_COMMAND_OPEN)
        command_open_pending++;
    else if (event->action == GALLERY_COMMAND_CLOSE)
        session->retire_requested = true;
}
static bool gallery_command_owner_current(void *user) {
    const gallery_command_session *session = user;
    return !session->retire_requested;
}
static size_t gallery_command_binding(void *user, const cui_kbd_binding_query *query,
                                      const cui_kbd_stroke **strokes) {
    const cui_id *palette = user;
    static const cui_kbd_stroke dialog = {CUI_MOD_ALT | CUI_MOD_SHIFT, CUI_STR("o")};
    static const cui_kbd_stroke global = {CUI_MOD_ALT, CUI_STR("o")};
    if (query->action != GALLERY_COMMAND_OPEN)
        return 0;
    if (query->scope == CUI_KBD_BINDING_FOCUS && command_modal &&
        query->target == cui_command_input_id(*palette)) {
        *strokes = &dialog;
        return 1;
    }
    if (query->scope != CUI_KBD_BINDING_GLOBAL)
        return 0;
    *strokes = &global;
    return 1;
}
static void gallery_command_shortcut(cui_id palette, cui_kbd_binding_source bindings) {
    if (!cui_focus_within(ui, palette))
        return;
    cui_kbd_stroke stroke;
    if (!cui_kbd_binding_stroke(bindings,
                                (cui_kbd_binding_query){GALLERY_COMMAND_OPEN, CUI_KBD_BINDING_FOCUS,
                                                        cui_command_input_id(palette)},
                                &stroke) &&
        !cui_kbd_binding_stroke(
            bindings, (cui_kbd_binding_query){GALLERY_COMMAND_OPEN, CUI_KBD_BINDING_GLOBAL, 0},
            &stroke))
        return;
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_event *event = &events[i];
        if (event->type == CUI_EVENT_KEY_DOWN && !event->repeat && !event->ime_composing &&
            event->key == CUI_KEY_O && event->modifiers == stroke.modifiers &&
            !cui_event_consumed(ui, i) && cui_consume_event(ui, i))
            command_open_pending++;
    }
}
static void gallery_command_confirm(cui_command_index index, void *user) {
    (void)user;
    command_last = index;
    command_confirms++;
    redraw = true;
}
static void gallery_command_cancel(void *user) {
    (void)user;
    command_cancels++;
    if (command_modal)
        cui_surface_request_close(ui, &command_surface, CUI_SURFACE_CANCELLED);
    redraw = true;
}
typedef struct {
    bool compact;
    float font;
} gallery_workspace_result;

static float gallery_workspace_result_measure(float width, float font, void *user) {
    gallery_workspace_result *row = user;
    row->compact = width < (360.0f / 14) * font;
    row->font = font;
    return (row->compact ? 5.0f : 3.75f) * font;
}

static void gallery_workspace_result_content(cui_context *ctx, const cui_theme *theme,
                                             const cui_command_state *state, void *user) {
    const gallery_workspace_result *row = user;
    cui_command_index selection;
    bool selected = cui_command_selected(state, &selection) &&
                    cui_command_index_equal(selection, (cui_command_index){1, 0});
    cui_color text = selected ? theme->accent_foreground : theme->popover_foreground;
    const float line = 1.25f * row->font;
    const cui_text_style style = cui_get_text_defaults_v2(ctx).style;
    cui_begin_box(ctx, 0, (cui_box){.width = -1, .clip = true});
    cui_text_line(ctx, cui_string("Switch workspace"), row->font, text, line, style);
    cui_text_line(ctx,
                  cui_string(row->compact ? "Move to another" : "Move to another project quickly."),
                  row->font * .875f, text, line, style);
    if (row->compact)
        cui_text_line(ctx, cui_string("project quickly."), row->font * .875f, text, line, style);
    cui_end_box(ctx);
}

typedef struct {
    cui_id id;
    const cui_theme *theme;
    const cui_command_entry *entries;
    size_t count;
    cui_command_options options;
    const cui_command_action_host_v2 *host;
} gallery_command_workspace;

static void gallery_command_results(cui_context *ctx, float width, void *user) {
    (void)width;
    const gallery_command_workspace *work = user;
    const cui_theme *theme = work->theme;
    cui_command_surfaces_v3 style = {0};
    if (command_large_text) {
        const float scale = theme->font_size / 16;
        const uint32_t metrics = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT;
        style.typography = (cui_command_typography_v1){
            .parts = {
                [CUI_COMMAND_TEXT_SEARCH_V1] = {.fields = metrics,
                                                .font_size = 18 * scale,
                                                .line_height = 29 * scale},
                [CUI_COMMAND_TEXT_RESULT_V1] = {.fields = metrics | CUI_TEXT_DEFAULT_FAMILY |
                                                          CUI_TEXT_DEFAULT_WEIGHT,
                                                .font_size = 24 * scale,
                                                .line_height = 36 * scale,
                                                .style = {.family = 2,
                                                          .weight = CUI_TEXT_WEIGHT_SEMIBOLD}},
                [CUI_COMMAND_TEXT_GROUP_V1] = {.fields = metrics | CUI_TEXT_DEFAULT_WEIGHT,
                                               .font_size = 15 * scale,
                                               .line_height = 24 * scale,
                                               .style = {.weight = CUI_TEXT_WEIGHT_BOLD}},
                [CUI_COMMAND_TEXT_EMPTY_V1] = {.fields = metrics | CUI_TEXT_DEFAULT_FAMILY |
                                                         CUI_TEXT_DEFAULT_ITALIC,
                                               .font_size = 18 * scale,
                                               .line_height = 28 * scale,
                                               .style = {.family = 2, .italic = true}},
            }};
    }
    if (command_surface_style) {
        const cui_color tint = {67, 144, 230, 255};
        const cui_color edge = cui_color_mix_oklab(theme->border, tint, .55f);
        const cui_corner_radii corners = {14, 14, 10, 10};
        cui_background shell, search, selection;
        (void)cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_OKLAB, 115,
            (cui_background_stop){cui_background_color_from_srgba8(theme->popover), 0},
            (cui_background_stop){
                cui_background_color_from_srgba8(cui_color_mix_oklab(theme->popover, tint, .24f)),
                1},
            &shell);
        (void)cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_OKLAB, 90,
            (cui_background_stop){cui_background_color_from_srgba8(theme->popover), 0},
            (cui_background_stop){
                cui_background_color_from_srgba8(cui_color_mix_oklab(theme->popover, tint, .32f)),
                1},
            &search);
        (void)cui_background_make_linear(
            CUI_BACKGROUND_CSS, CUI_BACKGROUND_OKLAB, 90,
            (cui_background_stop){cui_background_color_from_srgba8(theme->accent), 0},
            (cui_background_stop){
                cui_background_color_from_srgba8(cui_color_mix_oklab(theme->accent, tint, .4f)), 1},
            &selection);
        const cui_command_surfaces_v1 surfaces = {
            .frame = {.fields = CUI_COMMAND_STYLE_BORDER_V1 | CUI_COMMAND_STYLE_CORNERS_V1,
                      .border = edge,
                      .border_widths = {2, 4, 2, 2},
                      .corners = corners},
            .search = {.fields = CUI_COMMAND_STYLE_BORDER_V1 | CUI_COMMAND_STYLE_CORNERS_V1,
                       .border = edge,
                       .border_widths = {.bottom = 2},
                       .corners = {11, 10, 0, 0}},
            .result = {.fields = CUI_COMMAND_STYLE_CORNERS_V1, .corners = {6, 6, 6, 6}},
            .backgrounds = {.frame = &shell, .result_selected = &selection},
            .search_normal = &search,
            .search_focused = &search};
        const cui_color title_tint =
            theme->dark ? (cui_color){142, 207, 255, 255} : (cui_color){29, 74, 157, 255};
        const cui_text_gradient_stop stops[] = {
            {0, theme->popover_foreground},
            {1, cui_color_mix_oklab(theme->popover_foreground, title_tint, .85f)}};
        const cui_text_paint title = {
            .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1, .stops = stops, .stop_count = 2};
        style.surfaces = (cui_command_surfaces_v2){.surfaces = surfaces, .result_text = &title};
        if (cui_command_with_surfaces_v3(ctx, work->id, theme, &command_state, work->entries,
                                         work->count, work->options, (cui_command_event_handler){0},
                                         work->host, &style, NULL)
                .control) {
            (void)cui_element_set_shadow_preset(ctx, work->id, CUI_SHADOW_MD, corners);
        }
    } else if (command_large_text) {
        (void)cui_command_with_surfaces_v3(
            ctx, work->id, theme, &command_state, work->entries, work->count, work->options,
            (cui_command_event_handler){0}, work->host, &style, NULL);
    } else {
        (void)cui_command_with_actions_v2(ctx, work->id, work->theme, &command_state, work->entries,
                                          work->count, work->options,
                                          (cui_command_event_handler){0}, work->host);
    }
}

static void gallery_command_details(cui_context *ctx, float width, void *user) {
    (void)width;
    const gallery_command_workspace *work = user;
    const cui_theme *theme = work->theme;
    const cui_id id = cui_id_from(ctx, "command-details");
    (void)cui_interact(ctx, id, CUI_ROLE_GROUP, cui_string("Workspace details"), false, false, 0);
    cui_begin_box(ctx, id,
                  (cui_box){.width = -1,
                            .padding = 12,
                            .gap = 4,
                            .radius = theme->radius,
                            .background = theme->muted_background});
    cui_label(ctx, theme, cui_string("Workspace details"));
    cui_text(ctx, cui_string("Project Atlas"), theme->font_size * .875f, theme->muted);
    cui_end_box(ctx);
}

static void gallery_submit_command(gallery_command_workspace *work, float width) {
    if (!command_details) {
        gallery_command_results(ui, width, work);
        return;
    }
    work->options.width = -1;
    const cui_responsive_pane panes[] = {
        {cui_id_from(ui, "command-results-pane"), {235, 1}, gallery_command_results, work},
        {cui_id_from(ui, "command-details-pane"), {156, 0}, gallery_command_details, work},
    };
    (void)cui_responsive_panes(ui, cui_id_from(ui, "command-workspace"), width, 12, panes, 2);
}

void gallery_command_palette_options(int modal, int loading, int filterable, int details,
                                     int large_text, int surface_style) {
    command_modal = modal != 0;
    command_loading = loading != 0;
    command_filterable = filterable != 0;
    command_details = details != 0;
    command_large_text = large_text != 0;
    command_surface_style = surface_style != 0;
}
float gallery_command_palette_stats(int field) {
    return field == 0   ? (float)command_state.row_count
           : field == 1 ? (float)command_state.matched_count
           : field == 2 ? (float)command_confirms
           : field == 3 ? (float)command_actions
           : field == 4 ? (float)command_cancels
           : field == 5 ? (float)cui_edit_get_text(command_query).length
           : field == 6 ? (float)command_last.section
           : field == 7 ? (float)command_last.row
           : field == 8 ? (float)command_surface.overlay.open
           : field == 9 ? (float)command_session_closes
                        : 0;
}
void gallery_settings_options(int size, int variant, int workspaces, int reveal_workspace) {
    settings_size =
        size >= CUI_SETTINGS_MEDIUM && size <= CUI_SETTINGS_LARGE ? size : CUI_SETTINGS_MEDIUM;
    settings_variant = variant >= CUI_SETTINGS_NORMAL && variant <= CUI_SETTINGS_OUTLINE
                           ? variant
                           : CUI_SETTINGS_NORMAL;
    settings_show_workspaces = workspaces != 0;
    settings_reveal_workspace = reveal_workspace != 0;
}
float gallery_settings_stats(int field) {
    const cui_settings_state *state =
        settings_show_workspaces ? &settings_workspace_state : &settings_state;
    return field == 0    ? (float)state->selected_page
           : field == 1  ? (float)settings_result.visible_items
           : field == 2  ? (float)settings_result.visible_pages
           : field == 3  ? (float)settings_email
           : field == 4  ? (float)settings_desktop
           : field == 5  ? (float)settings_usage
           : field == 6  ? (float)settings_refresh
           : field == 7  ? state->sidebar_width
           : field == 8  ? (settings_mode == cui_id_from(ui, "settings-standard")  ? 0.f
                            : settings_mode == cui_id_from(ui, "settings-focused") ? 1.f
                                                                                   : 2.f)
           : field == 9  ? (float)settings_mode_menu.menu.overlay.open
           : field == 10 ? (float)settings_mounted_groups
           : field == 11 ? (float)settings_result.visible_groups
           : field == 12 ? settings_workspace_page_state.scroll
           : field == 13 ? cui_setting_group_matches(
                               &settings_workspace_model.groups[SETTINGS_WORKSPACE_COUNT - 1],
                               cui_edit_get_text(settings_workspace_state.search))
                         : 0;
}
void gallery_carousel_options(int axis, int looping, int visible) {
    carousel_axis = axis != 0;
    carousel_looping = looping != 0;
    carousel_visible = visible >= 1 && visible <= 4 ? visible : 1;
}
float gallery_carousel_stats(int field) {
    return field == 0   ? (float)carousel_state.selected
           : field == 1 ? (float)carousel_changes
           : field == 2 ? carousel_state.offset
           : field == 3 ? carousel_state.target
                        : 0;
}
static int icon_layout;
static int icon_choice, icon_size = CUI_ICON_MEDIUM, icon_rotate, icon_color, icon_loaded = -1;
static cui_icon_state icon_state;
static cui_icon_state badge_artwork;
static unsigned empty_created;
static bool empty_disabled;
static void gallery_empty_media(cui_context *ctx, const cui_theme *theme, cui_color color,
                                void *user) {
    (void)user;
    cui_icon_named(
        ctx, cui_id_from(ctx, "empty-folder"), theme, cui_string("folder"),
        (cui_icon_options){
            .size = CUI_ICON_CUSTOM, .custom_size = 20, .color = color, .custom_color = true});
}
static void gallery_empty_action(cui_context *ctx, const cui_theme *theme, cui_color color,
                                 void *user) {
    (void)color;
    (void)user;
    if (cui_button(ctx, cui_id_from(ctx, "empty-create"), theme, cui_string("Create project"),
                   empty_disabled))
        empty_created++;
}

static int toolbar_size = CUI_TOOLBAR_MEDIUM, toolbar_grouped = 1, toolbar_show_input = 1;
static bool toolbar_disabled, toolbar_serif;
static unsigned toolbar_activations[4];
static char toolbar_query_buffer[64] = "find";
static cui_edit *toolbar_query;
static cui_input_state toolbar_query_state;
static unsigned toolbar_query_changes;
static const char *const toolbar_document[] = {"Find a quiet place to write.",
                                               "Save your draft before sharing it.",
                                               "Find collaborators in the workspace."};
static bool toolbar_contains(const char *line, cui_str query) {
    if (!query.length)
        return false;
    size_t length = strlen(line);
    for (size_t i = 0; i + query.length <= length; i++) {
        size_t j = 0;
        for (; j < query.length; j++) {
            unsigned char a = (unsigned char)line[i + j], b = (unsigned char)query.data[j];
            if (a >= 'A' && a <= 'Z')
                a += 'a' - 'A';
            if (b >= 'A' && b <= 'Z')
                b += 'a' - 'A';
            if (a != b)
                break;
        }
        if (j == query.length)
            return true;
    }
    return false;
}
static int sidebar_mode, sidebar_side, sidebar_collapsed;
static bool sidebar_large_text;
static int sidebar_selected;
static unsigned sidebar_actions;
static cui_sidebar_state sidebar_state;
static cui_sidebar_cache sidebar_cache[2];
static cui_sidebar_item_state sidebar_items[12];
static int sidebar_item_values[12];
static int sidebar_group_values[2] = {0, 1};
static char textarea_buffer[4096] = "First line of a project note.\nSecond line with enough words "
                                    "to wrap when the field narrows.\nThird line.";
static cui_edit *textarea_edit;
static cui_textarea_state textarea_state;
static cui_textarea_line textarea_lines[256];
static cui_textarea_result textarea_result;
static int textarea_rows = 4, textarea_auto_grow, textarea_readonly, textarea_no_wrap;
static bool textarea_details;
static void sidebar_toggle(bool collapsed, void *user) {
    (void)user;
    sidebar_collapsed = collapsed;
    redraw = true;
}
static void sidebar_activate(void *user) {
    sidebar_selected = *(int *)user;
    sidebar_actions++;
    redraw = true;
}
static void sidebar_header_inner(cui_context *context, const cui_theme *theme, bool collapsed,
                                 void *user) {
    (void)user;
    cui_sidebar_toggle_button(
        context, cui_id_from(context, "sidebar-toggle"), theme,
        (cui_sidebar_toggle_options){.side = (cui_sidebar_side)sidebar_side,
                                     .collapsed = sidebar_collapsed != 0,
                                     .accessibility_label = cui_string("Toggle sidebar"),
                                     .on_change = sidebar_toggle});
    if (!collapsed)
        cui_label(context, theme, cui_string("Workspace"));
}
static void sidebar_header_content(cui_context *context, const cui_theme *theme, bool collapsed,
                                   void *user) {
    (void)user;
    cui_sidebar_header(
        context, cui_id_from(context, "sidebar-header"), theme,
        (cui_sidebar_section_options){.collapsed = collapsed, .content = sidebar_header_inner});
}
static void sidebar_footer_inner(cui_context *context, const cui_theme *theme, bool collapsed,
                                 void *user) {
    (void)user;
    cui_icon_named(context, cui_id_from(context, "sidebar-footer-icon"), theme,
                   cui_string("settings"), (cui_icon_options){.size = CUI_ICON_SMALL});
    if (!collapsed)
        cui_label(context, theme, cui_string("Settings"));
}
static void sidebar_footer_content(cui_context *context, const cui_theme *theme, bool collapsed,
                                   void *user) {
    (void)user;
    cui_sidebar_footer(
        context, cui_id_from(context, "sidebar-footer"), theme,
        (cui_sidebar_section_options){.collapsed = collapsed, .content = sidebar_footer_inner});
}
static void sidebar_menu_content(cui_context *context, const cui_theme *theme, bool collapsed,
                                 void *user) {
    int group = *(int *)user;
    static const char *labels[12] = {"Overview", "Files",   "Activity", "Reviews",
                                     "Alerts",   "Search",  "Projects", "Deployments",
                                     "Usage",    "Billing", "Team",     "Help"};
    static const char *icons[6] = {"house", "folder", "file-text", "settings", "bell", "search"};
    cui_sidebar_menu_item items[6];
    for (int index = 0; index < 6; index++) {
        int position = group * 6 + index;
        sidebar_item_values[position] = position;
        items[index] = (cui_sidebar_menu_item){
            .id = cui_id_from(context, labels[position]),
            .label = cui_string(labels[position]),
            .icon = cui_string(icons[index]),
            .active = sidebar_selected == position,
            .state = &sidebar_items[position],
            .on_activate = sidebar_activate,
            .user = &sidebar_item_values[position],
            .tooltip_options = {.viewport = {0, 0, 900, 500}, .dt = host_dt, .open_delay = .5f}};
    }
    cui_sidebar_menu(context, cui_id_from(context, group ? "sidebar-menu-2" : "sidebar-menu-1"),
                     theme, items, 6, collapsed);
}
static void sidebar_group_content(cui_context *context, const cui_theme *theme, bool collapsed,
                                  void *user) {
    int group = *(int *)user;
    if (sidebar_large_text) {
        cui_begin_box(context, 0, (cui_box){.width = -1});
        cui_set_text_defaults_v2(
            context, (cui_text_defaults_v2){
                         .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                   CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
                         .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_MEDIUM},
                         .font_size = 20,
                         .line_height = 28});
    }
    cui_sidebar_group(context, cui_id_from(context, group ? "sidebar-group-2" : "sidebar-group-1"),
                      theme, cui_string(group ? "Projects" : "Workspace"), sidebar_menu_content,
                      user, collapsed);
    if (sidebar_large_text)
        cui_end_box(context);
}
static int title_decoration, title_override, title_fullscreen;
static bool title_maximized;
static unsigned title_actions[7], title_closed;
static cui_title_bar_state title_state;
static cui_window_info title_query(void *user) {
    (void)user;
    return (cui_window_info){
        .decoration = (cui_window_decoration)title_decoration,
        .actions = title_decoration != CUI_WINDOW_BROWSER && !title_fullscreen ? 127 : 0,
        .maximized = title_maximized,
        .fullscreen = title_fullscreen != 0};
}
static bool title_perform(void *user, cui_window_action action, float x, float y) {
    (void)user;
    (void)x;
    (void)y;
    if ((unsigned)action >= 7)
        return false;
    title_actions[action]++;
    if (action == CUI_WINDOW_MAXIMIZE)
        title_maximized = true;
    if (action == CUI_WINDOW_RESTORE)
        title_maximized = false;
    redraw = true;
    return true;
}
static void title_close(void *user) {
    (void)user;
    title_closed++;
    redraw = true;
}
static cui_window_host title_host = {.query = title_query, .perform = title_perform};
static void toolbar_activate(void *user) {
    (*(unsigned *)user)++;
}
static void toolbar_query_render(cui_context *context, const cui_theme *theme,
                                 const cui_toolbar_presentation *presentation, void *user) {
    (void)user;
    cui_input_result result =
        cui_input_ex(context, cui_id_from(context, "toolbar-query"), theme, cui_string("Find"),
                     toolbar_query, &toolbar_query_state,
                     (cui_input_options){.width = 112,
                                         .design_size = presentation->metrics.design_size,
                                         .placeholder = cui_string("Find"),
                                         .disabled = toolbar_disabled,
                                         .clipboard = &gallery_edit_clipboard});
    if (result.changed)
        toolbar_query_changes++;
}
static void title_simulated_controls(cui_context *context, const cui_theme *theme, bool disabled) {
    static const char *const names[] = {"Simulated close", "Simulated minimize",
                                        "Simulated maximize"};
    const cui_color colors[] = {{255, 95, 87, 255}, {254, 188, 46, 255}, {40, 200, 64, 255}};
    const cui_window_action actions[] = {CUI_WINDOW_CLOSE, CUI_WINDOW_MINIMIZE,
                                         title_maximized ? CUI_WINDOW_RESTORE
                                                         : CUI_WINDOW_MAXIMIZE};
    cui_begin_absolute_box(context, cui_id_from(context, "title-simulated-controls"),
                           (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = 2},
                           (cui_rect){8, 0, 68, 34});
    for (unsigned i = 0; i < 3; i++) {
        cui_id id = cui_id_from(context, names[i]);
        const char *name = i == 2 && title_maximized ? "Simulated restore" : names[i];
        cui_interaction input =
            cui_interact(context, id, CUI_ROLE_BUTTON, cui_string(name), disabled, false, 0);
        cui_begin_box(context, id,
                      (cui_box){.width = 20,
                                .height = 24,
                                .align_x = CUI_ALIGN_CENTER,
                                .align_y = CUI_ALIGN_CENTER});
        cui_begin_box(context, 0,
                      (cui_box){.width = 12,
                                .height = 12,
                                .radius = 6,
                                .background = disabled ? theme->muted : colors[i],
                                .border = input.focused ? theme->text : colors[i],
                                .border_width = input.focused ? 2 : 0});
        cui_end_box(context);
        cui_end_box(context);
        if (input.activated) {
            if (!i && title_override)
                title_close(NULL);
            else
                title_perform(NULL, actions[i], 0, 0);
        }
    }
    cui_end_box(context);
}
static void toolbar_group_render(cui_context *context, const cui_theme *theme,
                                 const cui_toolbar_presentation *presentation, void *user) {
    cui_toolbar_command *commands = user;
    cui_toolbar_item items[2] = {{.id = cui_id_from(context, "toolbar-bold-wrap"),
                                  .sized = true,
                                  .render = cui_toolbar_command_render,
                                  .user = &commands[0]},
                                 {.id = cui_id_from(context, "toolbar-italic-wrap"),
                                  .sized = true,
                                  .render = cui_toolbar_command_render,
                                  .user = &commands[1]}};
    cui_toolbar_group(context, cui_id_from(context, "toolbar-format-group"), theme, items, 2,
                      (cui_toolbar_options){.size = presentation->metrics.size,
                                            .design_size = presentation->metrics.design_size,
                                            .label = cui_string("Formatting")});
}
static void resizable_content(cui_context *context, void *user) {
    static const char *files[] = {"main.c", "layout.c", "theme.c"};
    static const char *code[][3] = {
        {"if (cui_button(ui, save_id, &theme,", "    cui_string(\"Save\"), false))",
         "    save_document(application);"},
        {"cui_begin_box(ui, panel_id,", "    (cui_box){.row = true, .gap = 8});",
         "cui_end_box(ui);"},
        {"cui_theme theme = cui_theme_dark();", "theme.radius = 8;", "theme.gap = 12;"}};
    cui_begin_box(context, 0,
                  (cui_box){.width = -1, .height = -1, .padding = 10, .gap = 8, .clip = true});
    bool explorer = (uintptr_t)user == 0;
    cui_text_ex(context, cui_string(explorer ? "Explorer" : files[resizable_document]), 14,
                current_theme.text, 18, (cui_text_style){.weight = CUI_TEXT_WEIGHT_SEMIBOLD});
    if (explorer) {
        for (unsigned i = 0; i < 3; i++)
            if (cui_button_ex(context, cui_id_from(context, files[i]), &current_theme,
                              cui_string(files[i]),
                              (cui_button_options){.width = -1,
                                                   .size = CUI_CONTROL_XSMALL,
                                                   .variant = CUI_BUTTON_GHOST,
                                                   .selected = resizable_document == i,
                                                   .icon = cui_string("file-text")})) {
                resizable_document = i;
                cui_invalidate(context);
            }
    } else {
        cui_begin_box(context, 0,
                      (cui_box){.width = -1,
                                .height = -1,
                                .padding = 8,
                                .gap = 2,
                                .background = current_theme.surface,
                                .radius = 4,
                                .clip = true});
        for (unsigned i = 0; i < 3; i++)
            cui_text_line(context, cui_string(code[resizable_document][i]), 12, current_theme.text,
                          16, (cui_text_style){.monospace = true});
        cui_end_box(context);
    }
    cui_end_box(context);
}
static void resizable_console(cui_context *context, void *user) {
    (void)user;
    cui_begin_box(context, 0,
                  (cui_box){.width = -1, .height = -1, .padding = 10, .gap = 6, .clip = true});
    cui_text(context, cui_string("Console"), 14, current_theme.text);
    cui_text(context, cui_string("Build complete"), 12, current_theme.muted);
    cui_end_box(context);
}
static void resizable_observed(void *user, const cui_resize_event *event) {
    cui_resize_event *copy = user;
    *copy = *event;
    resizable_last_event = copy;
}
static void resizable_observation_label(cui_context *context, const cui_theme *theme,
                                        const char *divider, const cui_resize_event *event) {
    const char *input = "mouse";
    if (event->metadata.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD)
        input = "keyboard";
    else if (event->pointer.type == CUI_POINTER_TOUCH)
        input = "touch";
    else if (event->pointer.type == CUI_POINTER_PEN)
        input = "pen";
    char text[104];
    snprintf(text, sizeof text, "%s divider %s at %.0f px (%s)", divider,
             event->metadata.kind == CUI_COMPONENT_EVENT_COMMIT ? "committed" : "moving",
             event->position, input);
    cui_label(context, theme, cui_string(text));
}
static void resizable_workspace(cui_context *context, void *user) {
    (void)user;
    cui_resizable_panel panels[2] = {{.id = cui_id_from(context, "resizable-code"),
                                      .accessibility_label = {"Code panel", 10},
                                      .has_initial_size = true,
                                      .initial_size = 180,
                                      .custom_range = true,
                                      .minimum = 100,
                                      .maximum = 240,
                                      .content = resizable_content,
                                      .content_user = (void *)(uintptr_t)1},
                                     {.id = cui_id_from(context, "resizable-console"),
                                      .accessibility_label = {"Console panel", 13},
                                      .custom_range = true,
                                      .minimum = 60,
                                      .maximum = 200,
                                      .content = resizable_console}};
    panels[0].box.background = current_theme.background;
    panels[1].box.background = current_theme.surface;
    cui_resizable_options options = cui_resizable_options_default();
    options.axis = CUI_RESIZABLE_VERTICAL;
    options.extent = 300;
    options.disabled = resizable_inner_disabled;
    options.reduced_motion = reduced_motion;
    options.now_seconds = host_seconds;
    cui_resizable_observe(context, cui_id_from(context, "resizable-inner"), &current_theme,
                          &resizable_inner_state, panels, 2, options,
                          (cui_resize_handler){resizable_observed, &resizable_inner_event});
}
static void gallery_carousel_changed(size_t index, void *user) {
    (void)index;
    (void)user;
    carousel_changes++;
}
static void gallery_carousel_observed(void *user, const cui_carousel_selection_event *event) {
    *(cui_carousel_selection_event *)user = *event;
}
static const char *gallery_carousel_origin(const cui_carousel_selection_event *event) {
    switch (event->metadata.source) {
    case CUI_COMPONENT_EVENT_SOURCE_KEYBOARD:
        return "Keyboard";
    case CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY:
        return "Accessibility";
    case CUI_COMPONENT_EVENT_SOURCE_POINTER:
        return event->cause == CUI_CAROUSEL_SELECTION_DRAG ? "Drag" : "Pointer";
    case CUI_COMPONENT_EVENT_SOURCE_PROGRAMMATIC:
        return "App";
    default:
        return event->cause == CUI_CAROUSEL_SELECTION_SCROLLBAR ? "Scrollbar" : "Scroll";
    }
}
static void gallery_carousel_item(cui_context *context, const cui_theme *theme, size_t index,
                                  void *user) {
    (void)user;
    static const char *titles[] = {"Build", "Preview", "Test", "Ship"};
    if (carousel_visible == 4) {
        static const char *details[] = {NULL, "Review changes", NULL, "Publish the release"};
        cui_begin_box(context, 0, (cui_box){.gap = 6, .align_x = CUI_ALIGN_CENTER});
        cui_label(context, theme, cui_string(titles[index]));
        if (details[index])
            cui_text(context, cui_string(details[index]), theme->font_size * .875f, theme->text);
        cui_end_box(context);
        return;
    }
    cui_begin_box(context, 0,
                  (cui_box){.width = -1,
                            .height = -1,
                            .align_x = CUI_ALIGN_CENTER,
                            .align_y = CUI_ALIGN_CENTER,
                            .radius = theme->radius,
                            .background = theme->secondary});
    cui_label(context, theme, cui_string(titles[index]));
    cui_end_box(context);
}
static void gallery_carousel_page_content(cui_context *context, const cui_theme *theme,
                                          size_t index, void *user) {
    (void)user;
    static const char *numbers[] = {"1", "2", "3", "4"};
    cui_text(context, cui_string(numbers[index]), theme->font_size * .8f, theme->text);
}
static cui_design_size design_size;
static cui_carousel_control_options gallery_carousel_control_options(const cui_theme *theme,
                                                                     float width, float fallback) {
    cui_design_metrics metrics;
    float extent = cui_design_measure(design_size, theme->font_size / 16, &metrics)
                       ? metrics.control_height
                       : fallback;
    return (cui_carousel_control_options){.size = design_size || width < fallback
                                                      ? CUI_CAROUSEL_CONTROL_CUSTOM
                                                      : CUI_CAROUSEL_CONTROL_DEFAULT,
                                          .custom_size = fminf(extent, width)};
}
static void gallery_carousel_controls(cui_context *context, const cui_theme *theme,
                                      cui_carousel_state *state, cui_id root, void *user) {
    cui_carousel_selection_handler handler = {gallery_carousel_observed, user};
    cui_carousel_control_options options =
        gallery_carousel_control_options(theme, state->frame_width, 32);
    cui_begin_box(context, 0,
                  (cui_box){.width = -1,
                            .row = state->frame_width >= 2 * options.custom_size + 8,
                            .gap = 8,
                            .align_x = CUI_ALIGN_CENTER});
    cui_carousel_control_inline_observe(context, cui_id_from(context, "carousel-prev"), theme,
                                        state, root, false, options, handler);
    cui_carousel_control_inline_observe(context, cui_id_from(context, "carousel-next"), theme,
                                        state, root, true, options, handler);
    cui_end_box(context);
}
static void gallery_carousel_pagination(cui_context *context, const cui_theme *theme,
                                        cui_carousel_state *state, cui_id root, void *user) {
    cui_carousel_selection_handler handler = {gallery_carousel_observed, user};
    cui_carousel_control_options options =
        gallery_carousel_control_options(theme, state->frame_width, 20);
    size_t columns = (size_t)fmaxf(1, floorf((state->frame_width + 4) / (options.custom_size + 4)));
    cui_box group = {.width = -1, .gap = 4, .align_x = CUI_ALIGN_CENTER};
    if (!cui_carousel_pagination_begin(context, cui_id_from(context, "carousel-pages"),
                                       cui_string("Slides"), &group))
        return;
    static const char *names[] = {"Go to slide 1", "Go to slide 2", "Go to slide 3",
                                  "Go to slide 4"};
    options.content = gallery_carousel_page_content;
    for (size_t first = 0; first < 4; first += columns) {
        size_t end = first + columns < 4 ? first + columns : 4;
        cui_begin_box(context, 0,
                      (cui_box){.width = -1, .row = true, .gap = 4, .align_x = CUI_ALIGN_CENTER});
        for (size_t i = first; i < end; ++i) {
            options.label = cui_string(names[i]);
            cui_carousel_pagination_item_observe(context, cui_id_from(context, names[i]), theme,
                                                 state, root, i, options, handler);
        }
        cui_end_box(context);
    }
    cui_carousel_pagination_end(context);
}
static cui_check_state check_state;
static cui_checkbox_state checkbox_motion;
static cui_scroll_state checkbox_scroll;

static void gallery_checkbox_detail(cui_context *ui, void *user) {
    const cui_theme *theme = user;
    cui_design_metrics metrics;
    float font = theme->font_size * .875f;
    if (design_size && cui_design_measure(design_size, theme->font_size / 16, &metrics))
        font = metrics.font_size * .875f;
    cui_text(ui, cui_string("Email alerts for releases and replies."), font, theme->muted);
}
static int design_radius = -1;
static float design_spacing = -1;
static int control_size, choice_required, choice_invalid, choice_skip_tab;
static bool radio_custom_order, radio_styled_cards, radio_standalone, radio_accept = true;
static bool radio_checked;
static unsigned radio_controlled_requests, radio_controlled_accepted;
static bool radio_request_current, radio_request_requested;
static void gallery_radio_request(void *user, const cui_component_boolean_request *request) {
    (void)user;
    radio_controlled_requests++;
    radio_request_current = request->current;
    radio_request_requested = request->requested;
    if (radio_accept) {
        radio_checked = request->requested;
        radio_controlled_accepted++;
    }
}
static int gallery_xsmall_second_size(void) {
    return control_size == 1 ? 2 : control_size == 2 ? 3 : control_size == 3 ? 1 : 0;
}
static int switch_label_left, switch_custom_color, toggle_variant, toggle_segmented,
    toggle_selection_mode;
static cui_switch_state gallery_switch_state;
static bool toggle_group_values[3] = {true, false, false}, toggle_group_requested[3];
static unsigned toggle_group_changes;
static void gallery_toggle_group_change(void *user, const bool *requested, size_t count) {
    (void)user;
    if (count != 3)
        return;
    toggle_group_changes++;
    if (toggle_selection_mode) {
        memcpy(toggle_group_values, requested, count * sizeof(*requested));
    } else {
        for (size_t i = 0; i < count; i++)
            if (requested[i] && !toggle_group_values[i]) {
                for (size_t j = 0; j < count; j++)
                    toggle_group_values[j] = j == i;
                return;
            }
        if (requested[0] || requested[1] || requested[2])
            memcpy(toggle_group_values, requested, count * sizeof(*requested));
    }
}
static int renderer_fixture_enabled;
static const unsigned char renderer_fixture_pixels[80] = {
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 0,
    255, 255, 255, 255, 200, 100, 0,   255, 200, 100, 0,   255, 255, 255, 255, 255, 0, 0, 0, 0,
    255, 255, 255, 255, 200, 100, 0,   255, 200, 100, 0,   255, 255, 255, 255, 255, 0, 0, 0, 0,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0, 0};
/* Browser pixel regression fixture; absent from the ordinary component preview. */
void gallery_renderer_fixture(int enabled) {
    renderer_fixture_enabled = enabled;
}
static void gallery_paint_renderer_fixture(cui_context *ui) {
    if (renderer_fixture_enabled == 2) {
        static const cui_mesh_vertex vertices[] = {{0, 0, 0, 1}, {24, 0, 0, 1}, {0, 24, 0, 1}};
        cui_begin_box(ui, cui_id_from(ui, "renderer-mesh-opacity"),
                      (cui_box){.width = 32, .height = 32, .opacity = .5f, .custom_opacity = true});
        cui_paint_mesh(
            ui, cui_id_from(ui, "renderer-mesh"),
            (cui_mesh_paint){
                .vertices = vertices, .vertex_count = 3, .scale = 1, .color = {.5f, 0, 0, .5f}},
            (cui_box){.width = 24, .height = 24});
        cui_end_box(ui);
        return;
    }
    cui_begin_box(ui, cui_id_from(ui, "renderer-fixture-clip"),
                  (cui_box){.width = 32, .height = 32, .clip = true});
    cui_paint_bitmap(ui, cui_id_from(ui, "renderer-fixture-image"),
                     (cui_bitmap_paint){.bitmap = {renderer_fixture_pixels, 4, 4, 20, 1},
                                        .source = {1, 1, 2, 2},
                                        .opacity = .5f,
                                        .grayscale = true,
                                        .custom_tint = true,
                                        .tint = {255, 128, 0, 128}},
                     (cui_box){.width = 60, .height = 60, .radius = 12});
    cui_end_box(ui);
}
#include "attachment_slots_example.h"
#include "gallery_image.inc"
static const cui_image_frame image_frames[] = {{gallery_lake_pixels, 256, 144, 1024, 1, 0}};
static cui_image_state image_state, attachment_images[6];
static cui_attachment_state attachment_states[6];
static cui_attachment_group_state attachment_group_state;
static attachment_slots_example attachment_slots;
static int image_mode, image_fit, image_grayscale, image_half_opacity;
static int attachment_status = CUI_ATTACHMENT_COMPLETE, attachment_vertical, attachment_composed;
static unsigned attachment_removed_mask, attachment_clicks, attachment_removes, attachment_retries,
    attachment_actions;
static cui_attachment_group_result attachment_group_result;
static cui_image_result image_result;
static cui_image_load gallery_image_loader(void *user, cui_image_source source) {
    (void)user;
    return (cui_image_load){.status = source.identity == 2   ? CUI_IMAGE_PENDING
                                      : source.identity == 3 ? CUI_IMAGE_FAILED
                                                             : CUI_IMAGE_READY,
                            .frames = image_frames,
                            .count = 1};
}
static void gallery_image_placeholder(cui_context *context, cui_id id, void *user, float width,
                                      float height) {
    (void)id;
    (void)user;
    (void)width;
    (void)height;
    cui_label(context, &current_theme,
              cui_string(image_mode == 1 ? "Image loading" : "Image failed"));
}
static void gallery_attachment_click(void *user, cui_id id) {
    (void)user;
    (void)id;
    attachment_clicks++;
}
static void gallery_attachment_remove(void *user, cui_id id) {
    (void)id;
    attachment_removed_mask |= 1u << (uintptr_t)user;
    attachment_removes++;
    redraw = true;
}
static void gallery_attachment_retry(void *user, cui_id id) {
    (void)user;
    (void)id;
    attachment_status = CUI_ATTACHMENT_UPLOADING;
    attachment_retries++;
    redraw = true;
}
static void gallery_attachment_actions(cui_context *context, cui_id id, void *user, float width,
                                       float height) {
    (void)user;
    (void)width;
    (void)height;
    if (cui_button_ex(context, id, &current_theme, cui_string("Open"),
                      (cui_button_options){
                          .size = CUI_CONTROL_XSMALL, .width = width, .design_size = design_size}))
        attachment_actions++;
}
static void gallery_attachment_cards(cui_context *context, cui_id id, void *user, float width,
                                     float height) {
    (void)id;
    (void)user;
    (void)width;
    (void)height;
    static const char *filenames[] = {
        "Workspace planning and quarterly delivery review — November 2026.pdf",
        "Customer research interview highlights and recommendations.docx",
        "Product launch photography — approved campaign selection.png",
        "Regional operating budget and forecast reconciliation.xlsx",
        "Accessibility review findings and remediation checklist.pdf",
        "Engineering handover notes and integration reference.zip"};
    static const char *descriptions[] = {
        "PDF document · 12.8 MB · Updated today by the workspace planning team",
        "Word document · 4.2 MB · Research synthesis for the upcoming planning workshop",
        "PNG image · 8.6 MB · Final artwork approved for the November launch campaign",
        "Excel workbook · 2.1 MB · Consolidated forecast across all regional teams",
        "PDF document · 6.4 MB · Keyboard, screen reader and responsive layout findings",
        "ZIP archive · 24.7 MB · Source materials and deployment handover documentation"};
    for (unsigned index = 0; index < 6; index++) {
        if (attachment_removed_mask & (1u << index))
            continue;
        char name[32];
        snprintf(name, sizeof(name), "Attachment %u", index + 1);
        cui_attachment_child children[2] = {
            {.kind = CUI_ATTACHMENT_TITLE, .text = cui_string(filenames[index])},
            {.kind = CUI_ATTACHMENT_DESCRIPTION, .text = cui_string(descriptions[index])}};
        cui_attachment_options options = cui_attachment_options_default();
        options.name = cui_string(name);
        options.model.status =
            index ? CUI_ATTACHMENT_COMPLETE : (cui_attachment_status)attachment_status;
        options.model.size = (cui_media_size)gallery_xsmall_second_size();
        options.model.design_size = design_size;
        cui_design_metrics attachment_design;
        float attachment_font = current_theme.font_size;
        if (design_size &&
            cui_design_measure(design_size, current_theme.font_size / 16, &attachment_design))
            attachment_font = attachment_design.font_size;
        options.model.width = fmaxf(260, 16.25f * attachment_font);
        options.model.vertical = attachment_vertical != 0;
        options.model.identified = true;
        options.model.progress_known = true;
        options.model.progress = 45;
        options.children = children;
        options.child_count = 2;
        options.image_state = &attachment_images[index];
        options.image_source = (cui_image_source){
            .kind = CUI_IMAGE_ASSET, .name = cui_string(name), .identity = 10 + index};
        options.image_loader = gallery_image_loader;
        options.actions = gallery_attachment_actions;
        options.actions_width =
            fmaxf(64, cui_measure_text(context, cui_string("Open"), attachment_font).width +
                          (design_size ? 2 * attachment_design.padding_x : 16));
        options.on_click = gallery_attachment_click;
        options.on_remove = gallery_attachment_remove;
        options.on_retry = gallery_attachment_retry;
        options.action_user = (void *)(uintptr_t)index;
        options.remove_label = cui_string("Remove attachment");
        options.retry_label = cui_string("Retry attachment");
        options.now_seconds = host_seconds;
        options.delta_seconds = host_dt;
        options.reduced_motion = reduced_motion;
        options.active = true;
        cui_attachment_with_metadata(context, cui_id_from(context, name), &current_theme,
                                     &attachment_states[index], options,
                                     (cui_attachment_metadata_style){0});
    }
}
static int clicks;
static cui_button_state gallery_button_label;
static int button_collection;
static cui_button_focus_mode button_focus_mode = CUI_BUTTON_FOCUS_VARIANT;
void gallery_button_focus(int mode) {
    button_focus_mode = mode >= CUI_BUTTON_FOCUS_LEGACY && mode <= CUI_BUTTON_FOCUS_OUTER_RING
                            ? (cui_button_focus_mode)mode
                            : CUI_BUTTON_FOCUS_LEGACY;
}
static bool button_collection_selected[3] = {true, false, false};
static unsigned button_collection_requests;
static cui_button_group_surface_workspace button_collection_workspace;
static cui_button_group_surface_v2_workspace button_collection_v2_workspace;
static void gallery_button_collection_change(void *user, const cui_button_group_request *request) {
    (void)user;
    memset(button_collection_selected, 0, sizeof button_collection_selected);
    for (size_t i = 0; i < request->selected_count; ++i)
        if (request->selected_indices[i] < 3)
            button_collection_selected[request->selected_indices[i]] = true;
    ++button_collection_requests;
}
void gallery_button_collection(int mode) {
    button_collection = mode >= 0 && mode <= 4 ? mode : 0;
}
unsigned gallery_button_collection_stat(unsigned field) {
    return field < 3 ? button_collection_selected[field] : button_collection_requests;
}

static bool control_surface_shadows;
static unsigned control_shadow_rejections;
static void gallery_button_shadow(void *user, const cui_button_style_info *info,
                                  const cui_button_surface_paint *current,
                                  cui_button_surface_patch *out) {
    (void)user;
    (void)current;
    out->fields = CUI_BUTTON_SURFACE_SHADOWS;
    if (info->disabled)
        return; /* Explicit empty list clears both DROP and INSET. */
    bool pressed = info->phase == CUI_BUTTON_STYLE_ACTIVE;
    bool hovered = info->phase == CUI_BUTTON_STYLE_HOVER;
    bool focused = info->phase == CUI_BUTTON_STYLE_FOCUS;
    out->value.shadow_count = 1;
    out->value.shadows[0] =
        (cui_box_shadow){.kind = pressed ? CUI_BOX_SHADOW_INSET : CUI_BOX_SHADOW_DROP,
                         .layer = {.offset_y = focused   ? 0
                                               : pressed ? 2
                                               : hovered ? 6
                                                         : 3,
                                   .sigma = focused   ? 4
                                            : pressed ? 1
                                            : hovered ? 3
                                                      : 2,
                                   .color = {20, 40, 80, 150}}};
}
static const cui_button_surface_styles gallery_button_shadow_styles = {
    .instance = gallery_button_shadow,
    .hovered = gallery_button_shadow,
    .active = gallery_button_shadow,
    .disabled = gallery_button_shadow,
    .focused = gallery_button_shadow};
static void gallery_button_gradient_style(void *user, const cui_button_style_info *info,
                                          const cui_button_surface_paint *current,
                                          cui_button_surface_patch *out) {
    if (control_surface_shadows)
        gallery_button_shadow(user, info, current, out);
    if (!info->disabled) {
        out->fields |= CUI_BUTTON_PAINT_FOREGROUND;
        out->value.paint.foreground = (cui_color){255, 255, 255, 255};
    }
}
static cui_background gallery_button_gradient(cui_color left, cui_color right) {
    cui_background value = {0};
    (void)cui_background_make_linear(
        CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
        (cui_background_stop){cui_background_color_from_srgba8(left), 0},
        (cui_background_stop){cui_background_color_from_srgba8(right), 1}, &value);
    return value;
}
static float gallery_shadow_indicator_size(const cui_theme *theme) {
    cui_design_metrics metrics;
    if (design_size != CUI_DESIGN_INHERIT &&
        cui_design_measure(design_size, theme->font_size / 16, &metrics))
        return metrics.indicator_size;
    float size = control_size == CUI_CONTROL_XSMALL  ? 12
                 : control_size == CUI_CONTROL_SMALL ? 14
                 : control_size == CUI_CONTROL_LARGE ? 18
                                                     : 16;
    return size * theme->font_size / 16;
}
static void gallery_control_shadow(cui_context *context, cui_id id, float radius, bool inset) {
    cui_box_shadow layer = {
        .kind = inset ? CUI_BOX_SHADOW_INSET : CUI_BOX_SHADOW_DROP,
        .layer = {.offset_y = inset ? 1 : 2, .sigma = 1, .color = {20, 40, 80, 150}}};
    if (!cui_element_set_box_shadows(context, id, &layer, 1,
                                     (cui_corner_radii){radius, radius, radius, radius}))
        control_shadow_rejections++;
}

static void gallery_button_action(void *user) {
    (void)user;
    clicks++;
}
static void gallery_button_badge(cui_context *context, void *user) {
    const cui_theme *theme = user;
    cui_text(context, cui_string("NEW"), theme->font_size * .75f, theme->text);
}
static cui_id radio_selected;
static cui_radio_group_state radio_group_state;
static cui_radio_group_motion radio_group_motion;
static cui_radio_tooltip_state radio_priority_hint_state;
static unsigned radio_requests;
static void gallery_radio_change(void *user, cui_id selected) {
    (void)user;
    radio_requests++;
    radio_selected = selected;
}
static void gallery_radio_group_style(cui_context *context, void *user, cui_id id, cui_box *paint) {
    (void)context;
    (void)id;
    const cui_theme *theme = user;
    paint->padding = 10;
    paint->gap = 5;
    paint->radius = theme->radius;
    paint->background = theme->surface;
    paint->border = theme->border;
    paint->border_width = 1;
}
static void gallery_radio_item_style(cui_context *context, void *user, cui_id id, bool checked,
                                     bool disabled, cui_radio_paint *paint) {
    const cui_theme *theme = user;
    paint->root.padding = 8;
    paint->root.radius = theme->radius;
    if (checked) {
        paint->root.background = theme->secondary;
        paint->label.style.weight = CUI_TEXT_WEIGHT_SEMIBOLD;
    } else if (!disabled && cui_hovered(context, id)) {
        paint->root.background = theme->list_hover;
    }
}
unsigned gallery_radio_stat(unsigned field) {
    switch (field) {
    case 0:
        return radio_requests;
    case 1:
        return radio_controlled_requests;
    case 2:
        return radio_controlled_accepted;
    case 3:
        return radio_checked;
    case 4:
        return radio_request_current;
    case 5:
        return radio_request_requested;
    default:
        return 0;
    }
}
static cui_bubble_state gallery_bubble_states[4];
typedef struct {
    const char *key;
    bool liked, disabled;
} gallery_bubble_reaction_data;
static gallery_bubble_reaction_data gallery_bubble_reactions[4];
static void gallery_bubble_reaction(cui_context *context, const cui_theme *theme,
                                    cui_color foreground, void *user) {
    gallery_bubble_reaction_data *data = user;
    cui_push_id(context, data->key);
    if (cui_button(context, cui_id_from(context, "reaction"), theme,
                   cui_string(data->liked ? "Liked · 3" : "Liked · 2"), data->disabled)) {
        data->liked = !data->liked;
        cui_invalidate(context);
    }
    cui_pop_id(context);
    (void)foreground;
}
static bool alert_visible = true, open[3] = {true, false, false}, collapsed;
static bool notice_large_type;
void gallery_notice_typography(int enabled) {
    notice_large_type = enabled != 0;
}

static void gallery_notice_text_scope(cui_context *context) {
    if (notice_large_type)
        cui_set_text_defaults_v2(
            context, (cui_text_defaults_v2){
                         .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                   CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
                         .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                         .font_size = 24,
                         .line_height = 32});
}
static int dropdown_variant, dropdown_size, dropdown_halves, dropdown_action, dropdown_anchor;
static int dropdown_paint = 1;
static bool dropdown_shadow;
static int dropdown_names, dropdown_order, dropdown_skip, dropdown_toggle;
static bool dropdown_outline, dropdown_selected;
static cui_id selected_tab;
static int tabs_mode, tabs_size, tabs_variant = CUI_TAB_UNDERLINE;
static bool tabs_typography;
static bool tabs_manual, tabs_reorder;
static size_t tabs_order[12];
static cui_tab_drag_state tabs_drag;
static cui_tab_scroll_state tabs_scroll;
static cui_tab_overflow tabs_overflow;
static cui_menu_entry tabs_entries[12];
static int disclosure_mode, disclosure_actions;
static bool disclosure_multiple, disclosure_checked;
static bool accordion_nested_open[2];
static cui_disclosure_motion accordion_motion[3], collapsible_motion;
static cui_disclosure_presentation disclosure_presentation(void) {
    cui_disclosure_presentation result = {.width = -1, .design_size = design_size};
    if (disclosure_mode == 2) {
        result.collapsed_icon = cui_string("plus");
        result.expanded_icon = cui_string("minus");
    }
    return result;
}

static void disclosure_apply_text_defaults(cui_context *ui) {
    if (disclosure_mode == 7)
        (void)cui_set_text_defaults_v2(
            ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                                 CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                       .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                                       .line_height = 38});
}

static cui_disclosure_appearance disclosure_heading_style(const cui_theme *theme,
                                                          cui_typography_token titles[3],
                                                          cui_disclosure_separator_style *divider) {
    cui_design_metrics m = {.font_size = theme->font_size, .line_height = theme->font_size * 1.4f};
    if (design_size)
        (void)cui_design_measure(design_size, theme->font_size / 16, &m);
    titles[0] = (cui_typography_token){.size = m.font_size,
                                       .line_height = m.line_height,
                                       .style = {.weight = CUI_TEXT_WEIGHT_MEDIUM},
                                       .wrap = true};
    titles[1] = titles[0];
    titles[1].size *= 1.16f;
    titles[1].line_height *= 1.16f;
    titles[1].style.weight = CUI_TEXT_WEIGHT_BOLD;
    titles[2] = titles[0];
    titles[2].style.italic = true;
    *divider = (cui_disclosure_separator_style){.thickness = 2,
                                                .inset_left = theme->padding,
                                                .inset_right = theme->padding,
                                                .color = theme->border};
    return (cui_disclosure_appearance){
        .trigger =
            {.normal = {.typography = &titles[0]},
             .expanded = {.typography = &titles[1], .custom_color = true, .color = theme->accent},
             .disabled = {.typography = &titles[2], .custom_color = true, .color = theme->muted}},
        .separator = divider};
}

static cui_disclosure_title_interactions disclosure_title_feedback(const cui_theme *theme,
                                                                   cui_typography_token title,
                                                                   cui_typography_token states[3]) {
    states[0] = states[1] = states[2] = title;
    states[0].style.weight = CUI_TEXT_WEIGHT_SEMIBOLD;
    states[1].style.weight = CUI_TEXT_WEIGHT_BOLD;
    states[2].style.weight = CUI_TEXT_WEIGHT_SEMIBOLD;
    states[2].style.italic = true;
    return (cui_disclosure_title_interactions){
        .trigger = {
            .hovered = {.typography = &states[0]},
            .focus_visible = {.typography = &states[1],
                              .custom_color = true,
                              .color = theme->accent},
            .pressed = {.typography = &states[2], .custom_color = true, .color = theme->accent}}};
}

static unsigned char avatar_mask_pixels[3][96 * 96 * 4];
static cui_avatar_image avatar_images[3];
static bool avatar_images_ready;
static int avatar_selected;
static int avatar_source = 1, avatar_palette = 1, avatar_hue = -1, avatar_placeholder;
static float avatar_rem = 16;
static cui_icon_state avatar_custom_placeholder;
static bool avatar_custom_placeholder_ready;
static bool message_demo_disabled, message_large_type;
static const char *avatar_names[3] = {"Alex Morgan", "Jamie Chen", "Robin Hayes"};
static cui_bitmap gallery_avatar_source(unsigned index) {
    const unsigned char *pixels[3] = {gallery_avatar_alex, gallery_avatar_jamie,
                                      gallery_avatar_robin};
    if (!avatar_images_ready) {
        for (unsigned i = 0; i < 3; i++)
            cui_avatar_image_init(&avatar_images[i], avatar_mask_pixels[i],
                                  sizeof avatar_mask_pixels[i], 96);
        avatar_images_ready = true;
    }
    return (cui_bitmap){pixels[index % 3], 96, 96, 96 * 4, 1};
}
static void gallery_message_avatar(cui_context *context, cui_id id, void *user,
                                   cui_message_style style) {
    unsigned index = (unsigned)(uintptr_t)user % 3;
    cui_avatar_ex(context, id, &current_theme, cui_string(avatar_names[index]),
                  (cui_avatar_options){.size = style.width,
                                       .ring_width = 2,
                                       .image = gallery_avatar_source(index),
                                       .image_state = &avatar_images[index]});
}
static int message_alignment, message_variant = CUI_BUBBLE_SECONDARY, message_inset;
static bool message_avatar = true, message_acknowledged, message_scrollbar = true;
static unsigned message_actions, conversation_serial = 80, conversation_count = 80;
static unsigned conversation_ids[256], conversation_rendered;
static char conversation_names[256][32], conversation_texts[256][64];
static int conversation_mutation;
static cui_message_scroller_state *conversation;
static cui_message_scroller_result conversation_result;
static void message_metadata_text(cui_context *context, cui_str text, cui_message_style style) {
    const cui_text_defaults_v2 type = cui_get_text_defaults_v2(context);
    cui_text_ex(context, text, style.font_size, style.color, type.line_height, type.style);
}
static void message_header(cui_context *context, cui_id id, void *user, cui_message_style style) {
    (void)id;
    unsigned index = (unsigned)(uintptr_t)user % 3;
    message_metadata_text(context, cui_string(avatar_names[index]), style);
    message_metadata_text(context, cui_string(index ? "09:32" : "09:30"), style);
}
static void message_footer(cui_context *context, cui_id id, void *user, cui_message_style style) {
    (void)user;
    cui_begin_box(context, id, (cui_box){.width = style.width, .gap = 4});
    message_metadata_text(context, cui_string("Delivered · 09:30"), style);
    cui_begin_box(context, id ^ 8, (cui_box){.row = true, .gap = 8, .align_y = CUI_ALIGN_CENTER});
    cui_button_options button = {.size = CUI_CONTROL_SMALL, .variant = CUI_BUTTON_SECONDARY};
    button.disabled = message_demo_disabled;
    if (cui_button_ex(context, id ^ 2, &current_theme, cui_string("Like message"), button))
        message_actions++;
    if (message_actions)
        message_metadata_text(context, cui_string("Liked"), style);
    cui_end_box(context);
    cui_checkbox(context, id ^ 1, &current_theme, cui_string("Acknowledge message"),
                 &message_acknowledged, message_demo_disabled);
    cui_end_box(context);
}
static void conversation_labels(void) {
    for (unsigned i = 0; i < conversation_count; i++) {
        snprintf(conversation_names[i], sizeof(conversation_names[i]), "Message %u",
                 conversation_ids[i]);
        static const char *messages[] = {
            "Can you review the release notes?", "Looks good. Ready to ship.",
            "Thanks! I'll post the update.", "The screenshots look great.",
            "I'll check the mobile layout."};
        snprintf(conversation_texts[i], sizeof conversation_texts[i], "%s",
                 messages[conversation_ids[i] % 5]);
    }
}
static void conversation_row(cui_context *context, cui_id id, size_t index, void *user,
                             float width) {
    (void)user;
    conversation_rendered++;
    unsigned person = conversation_ids[index] % 3;
    cui_message_body body = {
        .slot = {.present = true, .text = cui_string(conversation_texts[index])},
        .typed_bubble = true,
        .bubble = conversation_ids[index] % 2 ? CUI_BUBBLE_FILLED : CUI_BUBBLE_SECONDARY};
    cui_message_options options = cui_message_options_default();
    options.width = width;
    options.max_bubble_width = fminf(280, width - 40);
    options.role = CUI_ROLE_LISTITEM;
    options.name = cui_string(conversation_names[index]);
    options.alignment = conversation_ids[index] % 2 ? CUI_MESSAGE_END : CUI_MESSAGE_START;
    options.avatar = (cui_message_slot){.present = message_avatar,
                                        .width = 32,
                                        .height = 32,
                                        .render = message_avatar ? gallery_message_avatar : NULL,
                                        .user = (void *)(uintptr_t)person};
    options.header = (cui_message_slot){.present = true, .text = cui_string(avatar_names[person])};
    options.body = &body;
    options.body_count = 1;
    options.footer = (cui_message_slot){.present = true, .text = cui_string("09:32 · Read")};
    cui_message(context, id, &current_theme, options);
}
static cui_hover_state tooltip_state, card_state;
static cui_tooltip_group_state_v1 tooltip_group;
static int tooltip_preview;
void gallery_tooltip_preview(int preview) {
    int next = preview >= 0 && preview <= 5 ? preview : 0;
    if ((next == 3) != (tooltip_preview == 3)) {
        tooltip_state = (cui_hover_state){0};
        tooltip_group = (cui_tooltip_group_state_v1){0};
    }
    tooltip_preview = next;
}
static double gallery_tooltip_group(cui_context *ui, const cui_theme *theme, cui_rect viewport,
                                    bool disabled) {
    cui_id search = cui_id_from(ui, "search-action"), files = cui_id_from(ui, "files-action");
    cui_begin_box(ui, 0, (cui_box){.row = true, .gap = theme->gap});
    cui_button(ui, search, theme, cui_string("Search"), disabled);
    cui_button(ui, files, theme, cui_string("Files"), disabled);
    cui_end_box(ui);
    cui_tooltip_target_v1 targets[] = {
        {.panel = cui_id_from(ui, "search-hint"),
         .hover = {.trigger = search, .viewport = viewport, .side = CUI_POPUP_BELOW, .gap = 8},
         .content = {.text = cui_string("Find your work"), .shortcut = cui_string("Ctrl+K")}},
        {.panel = cui_id_from(ui, "files-hint"),
         .hover = {.trigger = files, .viewport = viewport, .side = CUI_POPUP_BELOW, .gap = 8},
         .content = {.text = cui_string("Browse files"), .shortcut = cui_string("Ctrl+O")}}};
    cui_tooltip_group_result_v1 result =
        cui_tooltip_group_v1(ui, theme, &tooltip_group, targets, 2,
                             (cui_tooltip_group_options_v1){.now_seconds = host_seconds,
                                                            .keyboard_focus = true,
                                                            .disabled = disabled,
                                                            .reduced_motion = reduced_motion},
                             (cui_tooltip_group_handler_v1){0});
    return result.next_wake_seconds;
}
static void gallery_tooltip_content(cui_context *ui, const cui_theme *theme, cui_color foreground,
                                    void *user) {
    (void)foreground;
    (void)user;
    cui_label(ui, theme, cui_string("Keyboard help"));
    cui_label(ui, theme, cui_string("Find the shortcuts for this workspace."));
}
static cui_hover_card_contact card_contact;
static cui_surface_state card_dialog;
static int card_policy, card_appearance, card_anchor;
typedef enum { CARD_PROFILE, CARD_BIO, CARD_EDGE, CARD_ACTIONS, CARD_DIALOG } gallery_card_view;
static gallery_card_view card_view;
static unsigned card_changes, card_action;
static cui_hover_card_extended_result card_result;
static void gallery_card_reset(void) {
    card_state = (cui_hover_state){0};
    card_contact = (cui_hover_card_contact){0};
    card_result = (cui_hover_card_extended_result){0};
}
static void gallery_card_changed(void *user, const cui_hover_lifecycle_event *event) {
    (void)user;
    (void)event;
    card_changes++;
}
void gallery_hover_policy(int policy) {
    int next = policy >= 0 && policy <= 2 ? policy : 0;
    if (next != card_policy) {
        card_policy = next;
        gallery_card_reset();
    }
}
void gallery_hover_preview(int preview, int appearance, int anchor) {
    gallery_card_view next = preview >= CARD_PROFILE && preview <= CARD_DIALOG
                                 ? (gallery_card_view)preview
                                 : CARD_PROFILE;
    if ((card_view == CARD_EDGE) != (next == CARD_EDGE) ||
        (card_view == CARD_ACTIONS) != (next == CARD_ACTIONS) ||
        (card_view == CARD_DIALOG) != (next == CARD_DIALOG)) {
        gallery_card_reset();
        card_action = 0;
    }
    if (ui && card_view == CARD_DIALOG && next != CARD_DIALOG)
        cui_overlay_close(ui, &card_dialog.overlay);
    card_view = next;
    card_appearance = appearance >= 0 && appearance <= 3 ? appearance : 0;
    card_anchor = anchor > 0 && anchor <= CUI_POPOVER_RIGHT_CENTER + 1 ? anchor : 0;
}
static cui_virtual_list *virtual_list;
static cui_virtual_list *virtual_horizontal;
static cui_virtual_list *virtual_inbox;
static cui_virtual_widget_state virtual_state;
typedef enum { VIRTUAL_TASKS, VIRTUAL_CARDS, VIRTUAL_INBOX } gallery_virtual_view;
static gallery_virtual_view virtual_mode;
static cui_virtual_widget_result virtual_result;
static bool virtual_disabled;
enum { VIRTUAL_INBOX_INITIAL = 32, VIRTUAL_INBOX_CAPACITY = 64, VIRTUAL_INBOX_HEIGHT = 172 };
static uint64_t virtual_inbox_next = VIRTUAL_INBOX_INITIAL + 1;

static cui_virtual_list *gallery_virtual_model(void) {
    switch (virtual_mode) {
    case VIRTUAL_INBOX:
        return virtual_inbox;
    case VIRTUAL_CARDS:
        return virtual_horizontal;
    default:
        return virtual_list;
    }
}
void gallery_virtual_mode(int mode) {
    if (mode >= VIRTUAL_TASKS && mode <= VIRTUAL_INBOX && mode != (int)virtual_mode) {
        virtual_mode = (gallery_virtual_view)mode;
        virtual_state = (cui_virtual_widget_state){0};
        if (virtual_mode == VIRTUAL_INBOX)
            virtual_state.scroll.y = (float)cui_virtual_offset(virtual_inbox, 4) + 13;
    }
}
unsigned gallery_virtual_window_stat(int field) {
    return field == 0   ? (unsigned)virtual_result.view.begin
           : field == 1 ? (unsigned)virtual_result.view.end
           : field == 2 ? (unsigned)cui_virtual_count(gallery_virtual_model())
                        : (unsigned)virtual_result.error;
}
typedef enum { VIRTUAL_PREPEND, VIRTUAL_RESIZE_ABOVE, VIRTUAL_REMOVE_VISIBLE } gallery_virtual_edit;

static cui_virtual_result gallery_virtual_update(gallery_virtual_edit action,
                                                 cui_virtual_anchor anchor) {
    if (action == VIRTUAL_RESIZE_ABOVE) {
        size_t i = anchor.fallback_index - 1;
        double current = cui_virtual_height(virtual_inbox, i);
        return cui_virtual_set_height(virtual_inbox, i, current < 78 ? 78 : 46);
    }
    uint64_t keys[VIRTUAL_INBOX_CAPACITY];
    size_t output = 0, count = cui_virtual_count(virtual_inbox);
    if (action == VIRTUAL_PREPEND)
        keys[output++] = virtual_inbox_next;
    for (size_t i = 0; i < count; ++i) {
        if (action == VIRTUAL_REMOVE_VISIBLE && i == anchor.fallback_index)
            continue;
        if (!cui_virtual_key(virtual_inbox, i, &keys[output]))
            return CUI_VIRTUAL_INVALID;
        ++output;
    }
    cui_virtual_result result = cui_virtual_rebuild(virtual_inbox, keys, NULL, output);
    if (result == CUI_VIRTUAL_OK && action == VIRTUAL_PREPEND)
        ++virtual_inbox_next;
    return result;
}
static void gallery_virtual_inbox_controls(cui_context *context, const cui_theme *theme,
                                           float width, bool disabled) {
    static const char *const labels[] = {"Prepend message", "Resize row above",
                                         "Remove first visible"};
    bool row = width >= 430;
    cui_begin_box(context, 0, (cui_box){.width = width, .row = row, .gap = 6});
    for (unsigned i = 0; i < sizeof labels / sizeof labels[0]; ++i) {
        gallery_virtual_edit action = (gallery_virtual_edit)i;
        cui_virtual_anchor anchor =
            cui_virtual_capture_anchor(virtual_inbox, virtual_state.scroll.y);
        bool available =
            action == VIRTUAL_PREPEND
                ? cui_virtual_count(virtual_inbox) < VIRTUAL_INBOX_CAPACITY
                : anchor.valid && (action != VIRTUAL_RESIZE_ABOVE || anchor.fallback_index > 0);
        cui_button_options options = {.width = row ? (width - 12) / 3 : width,
                                      .variant = CUI_BUTTON_OUTLINE,
                                      .size = CUI_CONTROL_SMALL,
                                      .disabled = disabled || !available};
        if (cui_button_ex(context, cui_id_from(context, labels[i]), theme, cui_string(labels[i]),
                          options) &&
            gallery_virtual_update(action, anchor) == CUI_VIRTUAL_OK) {
            if (action == VIRTUAL_REMOVE_VISIBLE)
                anchor.within = 0;
            virtual_state.scroll.y =
                (float)cui_virtual_restore_anchor(virtual_inbox, anchor, VIRTUAL_INBOX_HEIGHT);
        }
    }
    cui_end_box(context);
}
static void gallery_virtual_row(cui_context *context, const cui_theme *theme, void *user,
                                size_t index, uint64_t key, cui_id item, cui_size size) {
    bool inbox = virtual_mode == VIRTUAL_INBOX;
    static const struct {
        const char *subject, *sender;
    } messages[] = {{"Release notes", "Alex Morgan"},
                    {"Build review", "Sam Rivera"},
                    {"Design feedback", "Casey Chen"},
                    {"Workspace update", "Jordan Ellis"}};
    size_t message = key % (sizeof messages / sizeof messages[0]);
    char label[48];
    if (inbox)
        snprintf(label, sizeof(label), "%s #%03llu", messages[message].subject,
                 (unsigned long long)key);
    else
        snprintf(label, sizeof(label), "Task %06llu", (unsigned long long)key);
    cui_begin_box(context, item ^ UINT64_C(0x71d59f493a6ea132),
                  (cui_box){.width = size.width,
                            .height = size.height,
                            .align_y = CUI_ALIGN_CENTER,
                            .padding = inbox ? 8 : 0,
                            .gap = inbox ? 2 : 0,
                            .background = index % 2 ? theme->muted_background : theme->surface});
    cui_interact(context, item, CUI_ROLE_LISTITEM, cui_string(label), virtual_disabled, false, 0);
    cui_set_semantic_details(
        context, item,
        (cui_semantic_details){.parent = cui_id_from(context, "virtual-viewport"),
                               .pos_in_set = (unsigned)index + 1,
                               .set_size = (unsigned)cui_virtual_count(user)});
    cui_text(context, cui_string(label), 14, theme->text);
    if (inbox)
        cui_text(context, cui_string(messages[message].sender), 12, theme->muted);
    cui_end_box(context);
}

static cui_dock *dock;
static cui_dock_view *dock_view;
static cui_dock *dock_edges[3];
static cui_dock_view *dock_edge_views[3];
static cui_dock_workspace *dock_workspace;
int gallery_dock_panel_region(unsigned key) {
    if (cui_dock_panel_find(dock, key, NULL, NULL))
        return CUI_DOCK_CENTER;
    for (int i = 0; i < 3; i++)
        if (cui_dock_panel_find(dock_edges[i], key, NULL, NULL))
            return i + 1;
    return -1;
}
double gallery_dock_stat(int field) {
    cui_dock_workspace_snapshot snapshot;
    if (!cui_dock_workspace_save(dock_workspace, &snapshot))
        return -1;
    if (field >= 0 && field < 3)
        return snapshot.open[field];
    if (field >= 3 && field < 6)
        return snapshot.size[field - 3];
    if (field == 6)
        return cui_dock_view_zoomed(dock_view, NULL);
    cui_dock_node_info root;
    if ((field == 7 || field == 8) && cui_dock_node_get(dock, cui_dock_root(dock), &root))
        return field == 7 ? (double)root.child_count : root.nary;
    return -1;
}
static bool dock_disabled;
static unsigned dock_refreshes[12];
static cui_date date = {2026, 10, 12};
static cui_calendar_state calendar;
static cui_date calendar_today;
static bool calendar_month_menu, calendar_neighbors, calendar_mark_today;
static int date_locale = -1;
static int date_display_pattern;
static bool date_minimal, date_typography;
static void gallery_apply_date_typography(cui_context *context) {
    if (date_typography)
        (void)cui_set_text_defaults_v2(
            context, (cui_text_defaults_v2){
                         .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                   CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
                         .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                         .font_size = 18,
                         .line_height = 24});
}
static cui_str gallery_date_pattern(void) {
    return date_display_pattern == 1   ? cui_string("%d %b %Y")
           : date_display_pattern == 2 ? cui_string("%B %d, %Y")
                                       : (cui_str){0};
}
static cui_date_selection date_selection = {{2026, 10, 12}, {0}};
static cui_date_selection date_range_selection = {{2026, 10, 12}, {2026, 10, 18}};
static cui_date_picker_state date_picker, date_range_picker;
static cui_date_picker_popup_event date_popup, date_range_popup, date_actions_popup,
    date_time_popup;
static void gallery_date_popup(void *user, const cui_date_picker_popup_event *event) {
    *(cui_date_picker_popup_event *)user = *event;
}
static const char *gallery_date_popup_status(cui_date_picker_popup_event event) {
    switch (event.reason) {
    case CUI_DATE_PICKER_POPUP_TRIGGER:
        return event.open ? "Calendar opened" : "Calendar closed";
    case CUI_DATE_PICKER_POPUP_ESCAPE:
        return "Calendar dismissed with Escape";
    case CUI_DATE_PICKER_POPUP_OUTSIDE_PRESS:
        return "Calendar dismissed by an outside press";
    case CUI_DATE_PICKER_POPUP_SELECTION:
        return "Calendar closed after date confirmation";
    case CUI_DATE_PICKER_POPUP_DISABLED:
        return "Calendar closed when disabled";
    case CUI_DATE_PICKER_POPUP_INVALID_VIEWPORT:
        return "Calendar closed because the preview has no space";
    case CUI_DATE_PICKER_POPUP_PRESET:
        return "Calendar closed after applying a preset";
    case CUI_DATE_PICKER_POPUP_CLEAR:
        return "Calendar closed after clearing the date";
    }
    return NULL;
}
static void gallery_show_date_popup(cui_context *context, const cui_theme *theme,
                                    cui_date_picker_popup_event event) {
    const char *status = gallery_date_popup_status(event);
    if (status)
        cui_label(context, theme, cui_string(status));
}
static bool date_actions_enabled, date_actions_clear, date_entry_enabled, date_range_enabled;
static bool date_time_enabled, date_time_seconds, date_time_twelve, date_time_clear;
static cui_date_time_picker_state date_time_picker;
static cui_date_time_value date_time_value = {{2026, 10, 12}, {9, 30, 45}};
static unsigned date_time_change_count;
static void gallery_date_time_changed(void *user, const cui_date_time_picker_change *event) {
    (void)event;
    ++*(unsigned *)user;
}
static cui_date_picker_actions_state date_actions;
static cui_date_picker_value date_actions_value;
static unsigned date_actions_change_count;
static void gallery_date_actions_changed(void *user, const cui_date_picker_actions_change *event) {
    (void)event;
    ++*(unsigned *)user;
}

static cui_time time_value = {9, 30, 0};
static cui_time_field_state_v1 time_field_state;
static cui_time_field_options_v1 time_field_options;
static cui_time_locale_v1 time_field_locale;
static cui_time_field_result_v1 time_field_result;
static bool time_field_initialized, time_field_arabic, time_field_twelve;
static bool time_field_seconds = true, time_field_bounds, time_field_readonly, time_field_invalid;
static size_t time_field_changes;
static void gallery_time_changed(void *user, const cui_time_change *event) {
    (void)user;
    (void)event;
    ++time_field_changes; /* External bookkeeping; active model remains borrowed. */
    redraw = true;
}
enum { GALLERY_ORDERED_TIME = 83 };
static const char *const ordered_time_labels[] = {"Start time", "End time"};
static const char *const ordered_time_keys[] = {"ordered-start-time", "ordered-end-time"};
static cui_time ordered_times[] = {{9, 30, 0}, {10, 45, 0}};
static cui_time_field_state_v1 ordered_time_state[2];
static cui_time_field_options_v1 ordered_time_options;
static bool ordered_time_ready, ordered_time_saved;

static bool gallery_begin_ordered_time(float width, float height, bool disabled) {
    if (!ordered_time_ready) {
        if (cui_time_field_options_init_v1(&ordered_time_options) != CUI_TIME_TEXT_OK)
            return false;
        for (unsigned i = 0; i < 2; i++)
            if (cui_time_field_state_init_v1(&ordered_time_state[i], ordered_times[i],
                                             &ordered_time_options) != CUI_TIME_TEXT_OK)
                return false;
        ordered_time_ready = true;
    }
    ordered_time_options.flags =
        CUI_TIME_FIELD_IME_V1 | (disabled ? CUI_TIME_FIELD_DISABLED_V1 : 0);
    cui_time_field_frame_entry_v1 fields[2];
    for (unsigned i = 0; i < 2; i++)
        fields[i] = (cui_time_field_frame_entry_v1){cui_id_from(ui, ordered_time_keys[i]),
                                                    &ordered_time_state[i], &ordered_times[i],
                                                    &ordered_time_options};
    return cui_begin_time_field_frame_v1(ui, width, height, host_dt, fields, 2) == CUI_TIME_TEXT_OK;
}

enum { GALLERY_COMBOBOX_ITEM_COUNT = 5, GALLERY_LIST_ITEM_COUNT = 12 };
static bool multiple_mode, combo_in_dialog, select_in_dialog, choice_typography, list_bounded;
static bool multi_selected[GALLERY_LIST_ITEM_COUNT];
static cui_color chosen_color = {35, 102, 80, 255};
static cui_color_state color_state;
static cui_color_picker_popup_state color_popup;
static size_t color_popup_commits, color_popup_channel_changes;
static cui_color_entry_state color_entry;
static bool color_entry_restore;
static size_t color_entry_commits;
static cui_plot_viewport plot_viewport;
static unsigned char plot_pixels[640 * 180 * 4];
static cui_plot_numeric_tick plot_x_ticks[16], plot_y_ticks[16];
static cui_plot_axis_text plot_x_labels[16], plot_y_labels[16];
static uint64_t plot_revision;
static cui_plot_scale plot_cached_scale, plot_cached_y;
static cui_color plot_cached_primary, plot_cached_surface;
static unsigned plot_cached_width;
static int plot_mode, plot_cached_mode = -1;
static bool plot_horizontal_pan, plot_large_axis;
void gallery_plot_mode(int mode, int horizontal_pan, int large_axis) {
    plot_mode = mode >= 0 && mode <= 8 ? mode : 0;
    plot_horizontal_pan = horizontal_pan != 0;
    plot_large_axis = large_axis != 0;
}
static cui_overlay trap;
static bool clipboard_read_requested;
static cui_clipboard_state clipboard_button;
static cui_hover_state clipboard_tooltip;
static char clipboard_status[128] = "Clipboard access requires a secure browser context.";
static cui_clipboard_status gallery_copy_text(void *user, const cui_clipboard_request *request) {
    (void)user;
    return host_clipboard_start(request->ticket, request->value.data, request->value.length)
               ? CUI_CLIPBOARD_PENDING
               : CUI_CLIPBOARD_DENIED;
}
static void gallery_copy_result(void *user, const cui_clipboard_event *event) {
    (void)user;
    snprintf(clipboard_status, sizeof(clipboard_status), "%s",
             event->status == CUI_CLIPBOARD_COPIED ? "Copied to clipboard."
                                                   : "Clipboard access denied or unavailable.");
}
static cui_choice_popup select_popup, menu_popup, combo_popup;
static cui_menu_tree_state menu_tree, context_menu;
static bool menu_checked;
static int menu_radio;
static cui_edit *query;
static char query_buffer[128];
static cui_id combo_selection;
static cui_list_state list_state;
static cui_id list_selection, select_selection, menu_action;
static int menu_invocations, previous_story = -1;
static char number_buffer[128] = "42";
static cui_number_state number_state;
static double number = 42;
static size_t page_number = 3, current_step;
static unsigned pagination_mode, pagination_visible_pages = 5;
static bool pagination_french;
static float pagination_custom_size;
static const cui_pagination_labels pagination_labels_fr = {
    .group = CUI_STR("Pages de résultats"),
    .first = CUI_STR("Première"),
    .previous = CUI_STR("Précédente"),
    .next = CUI_STR("Suivante"),
    .last = CUI_STR("Dernière"),
    .earlier_pages = CUI_STR("Pages précédentes"),
    .later_pages = CUI_STR("Pages suivantes"),
};
static bool stepper_details_confirmed, stepper_validation_failed;
static unsigned stepper_request_count;
enum {
    STEPPER_BUTTONS,
    STEPPER_FIXED_CONNECTORS,
    STEPPER_FILL,
    STEPPER_WRAPPED_FILL,
    STEPPER_CENTERED_FILL
};
enum { STEPPER_HORIZONTAL, STEPPER_VERTICAL, STEPPER_AUTO };
static int stepper_mode = STEPPER_FILL, stepper_axis = STEPPER_AUTO;
static bool stepper_icons, stepper_scoped_type;
static cui_stepper_density stepper_density;
static cui_design_size stepper_design_size;
static unsigned char stepper_icon_pixels[3][8 * 8 * 4];
void gallery_stepper_options(int mode, int axis, int density, int icons, int size,
                             int scoped_type) {
    stepper_mode = mode >= STEPPER_BUTTONS && mode <= STEPPER_CENTERED_FILL ? mode : STEPPER_FILL;
    stepper_axis = axis >= STEPPER_HORIZONTAL && axis <= STEPPER_AUTO ? axis : STEPPER_AUTO;
    stepper_density = density >= CUI_STEPPER_DENSITY_MD && density <= CUI_STEPPER_DENSITY_LG
                          ? (cui_stepper_density)density
                          : CUI_STEPPER_DENSITY_MD;
    stepper_icons = icons != 0;
    stepper_scoped_type = scoped_type != 0;
    stepper_design_size = size >= CUI_DESIGN_INHERIT && size <= CUI_DESIGN_9XL
                              ? (cui_design_size)size
                              : CUI_DESIGN_INHERIT;
}
static void gallery_stepper_icon_data(void) {
    /* Application-owned white RGB/alpha masks; persistent through Canvas render. */
    static const unsigned char masks[3][8] = {{0, 24, 24, 126, 126, 24, 24, 0},
                                              {24, 60, 126, 255, 255, 126, 60, 24},
                                              {0, 1, 3, 70, 108, 56, 16, 0}};
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned y = 0; y < 8; ++y)
            for (unsigned x = 0; x < 8; ++x) {
                unsigned char *pixel = &stepper_icon_pixels[i][(y * 8 + x) * 4];
                pixel[0] = pixel[1] = pixel[2] = 255;
                pixel[3] = masks[i][y] & (1u << (7 - x)) ? 255 : 0;
            }
}
static void gallery_stepper_request(void *user, const cui_stepper_navigation_request *request) {
    (void)user;
    stepper_request_count++;
    stepper_validation_failed = request->requested > 0 && !stepper_details_confirmed;
    if (!stepper_validation_failed)
        current_step = request->requested;
    /* The request callback changes owner data; borrowed descriptors stay stable. */
    cui_invalidate(ui);
}
static float rating = 3;
static bool rating_hearts, rating_half_steps, rating_hover_preview;
static cui_icon_state rating_heart_outline, rating_heart_fill;
void gallery_rating_options(bool hearts, bool half_steps, bool hover_preview) {
    rating_hearts = hearts;
    rating_half_steps = half_steps;
    rating_hover_preview = hover_preview;
    if (!hearts || rating_heart_outline.internal)
        return;
    cui_icon_set_data(
        &rating_heart_outline,
        cui_string("<svg width='24' height='24' xmlns='http://www.w3.org/2000/svg'>"
                   "<path d='M12 21 Q2 15 2 8 Q2 3 7 3 Q10 3 12 6 Q14 3 17 3 Q22 3 22 8 "
                   "Q22 15 12 21 Z' fill='none' stroke='white' stroke-width='1.6'/></svg>"));
    cui_icon_set_data(
        &rating_heart_fill,
        cui_string("<svg width='24' height='24' xmlns='http://www.w3.org/2000/svg'>"
                   "<path d='M12 21 Q2 15 2 8 Q2 3 7 3 Q10 3 12 6 Q14 3 17 3 Q22 3 22 8 "
                   "Q22 15 12 21 Z' fill='white'/></svg>"));
}
static cui_id dock_serial = 3;
static uint64_t dock_active_panel = 1;
static void gallery_dock_reset(void) {
    cui_dock *fresh =
        cui_dock_create_nary((cui_dock_config){.node_capacity = 15, .panel_capacity = 16});
    if (!fresh)
        return;
    if (cui_dock_insert(fresh, cui_dock_root(fresh), 1, 0) != CUI_DOCK_OK ||
        cui_dock_insert(fresh, cui_dock_root(fresh), 2, 1) != CUI_DOCK_OK) {
        cui_dock_destroy(fresh);
        return;
    }
    cui_dock *fresh_edges[3] = {0};
    for (int i = 0; i < 3; i++) {
        fresh_edges[i] =
            cui_dock_create_nary((cui_dock_config){.node_capacity = 15, .panel_capacity = 16});
        if (!fresh_edges[i] || cui_dock_insert(fresh_edges[i], cui_dock_root(fresh_edges[i]),
                                               (uint64_t)i + 10, 0) != CUI_DOCK_OK) {
            for (int j = 0; j < 3; j++)
                cui_dock_destroy(fresh_edges[j]);
            cui_dock_destroy(fresh);
            return;
        }
    }
    cui_dock_destroy(dock);
    dock = fresh;
    for (int i = 0; i < 3; i++) {
        cui_dock_destroy(dock_edges[i]);
        dock_edges[i] = fresh_edges[i];
    }
    dock_serial = 3;
    for (int i = 0; i < 3; i++) {
        cui_dock_workspace_set_edge(dock_workspace, (cui_dock_region)(i + 1), false,
                                    i == 2 ? 100 : 160);
        cui_dock_view_reset(dock_edge_views[i]);
    }
    dock_active_panel = 1;
    cui_dock_view_reset(dock_view);
    redraw = true;
}
static uint64_t gallery_dock_first_active(cui_dock_node node) {
    cui_dock_node_info info;
    if (!cui_dock_node_get(dock, node, &info))
        return 0;
    if (info.kind == CUI_DOCK_TABS)
        return info.has_active ? info.active_panel : 0;
    for (size_t i = 0; i < info.child_count; i++) {
        cui_dock_node child;
        if (cui_dock_child_at(dock, node, i, &child, NULL)) {
            uint64_t active = gallery_dock_first_active(child);
            if (active)
                return active;
        }
    }
    return 0;
}
static void gallery_dock_event(void *user, cui_dock_event event, uint64_t key, cui_dock_node node) {
    (void)user;
    (void)node;
    if ((event == CUI_DOCK_SELECTED || event == CUI_DOCK_MOVED || event == CUI_DOCK_SPLIT) &&
        cui_dock_panel_find(dock, key, NULL, NULL))
        dock_active_panel = key;
    if (event == CUI_DOCK_CLOSED && !cui_dock_panel_find(dock, dock_active_panel, NULL, NULL))
        dock_active_panel = gallery_dock_first_active(cui_dock_root(dock));
}
static void gallery_dock_transfer(void *user, const cui_dock_transfer_request *request) {
    (void)user;
    (void)request;
    dock_active_panel = gallery_dock_first_active(cui_dock_root(dock));
}
/* Deliberately small demo lexer; applications can supply their language service. */
static size_t gallery_editor_token(void *user, cui_str language, cui_str text, size_t start,
                                   size_t end, cui_color *color) {
    (void)user;
    (void)language;
    *color = current_theme.text;
    if (start >= end)
        return end;
    char c = text.data[start];
    if (c == '/' && start + 1 < end && text.data[start + 1] == '/') {
        *color = current_theme.muted;
        return end;
    }
    if (c == '"') {
        size_t i = start + 1;
        while (i < end) {
            if (text.data[i] == '\\' && i + 1 < end)
                i += 2;
            else if (text.data[i++] == '"')
                break;
        }
        *color = current_theme.primary;
        return i;
    }
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
        size_t i = start + 1;
        while (i < end && ((text.data[i] >= 'a' && text.data[i] <= 'z') ||
                           (text.data[i] >= 'A' && text.data[i] <= 'Z') ||
                           (text.data[i] >= '0' && text.data[i] <= '9') || text.data[i] == '_'))
            i++;
        static const char *words[] = {"void", "const", "if", "false", "true", "return"};
        for (size_t w = 0; w < sizeof(words) / sizeof(words[0]); w++)
            if (strlen(words[w]) == i - start && !memcmp(text.data + start, words[w], i - start))
                *color = current_theme.primary;
        return i;
    }
    /* Advance one UTF-8 scalar so ordinary Unicode remains intact. */
    size_t i = start + 1;
    while (i < end && ((unsigned char)text.data[i] & 0xc0) == 0x80)
        i++;
    return i;
}
static size_t badge_count = 7;
static bool badge_disabled;
static int badge_layout;
static badge_inbox_state badge_inbox_example;
void gallery_badge_options(int layout) {
    badge_layout = layout >= 0 && layout <= 2 ? layout : 0;
}
static void gallery_badge_content(cui_context *context, void *user) {
    const char *name = user;
    if (cui_button_ex(context, cui_id_from(context, name) ^ UINT64_C(0x7f3368229a10ce4b),
                      &current_theme, cui_string(name),
                      (cui_button_options){.size = (cui_control_size)control_size,
                                           .width = 100,
                                           .disabled = badge_disabled})) {
        badge_count++;
        cui_invalidate(context);
    }
}
static void gallery_dock_toolbar(cui_context *context, uint64_t key, void *user) {
    (void)user;
    if (cui_button_ex(context, cui_id_from(context, "refresh-panel") ^ key, &current_theme,
                      cui_string("Refresh panel"),
                      (cui_button_options){.size = CUI_CONTROL_SMALL,
                                           .variant = CUI_BUTTON_GHOST,
                                           .icon = cui_string("refresh-cw"),
                                           .icon_only = true,
                                           .disabled = dock_disabled}) &&
        key >= 1 && key <= 12)
        dock_refreshes[key - 1]++;
}
static void gallery_dock_content(cui_context *context, uint64_t key, void *user) {
    (void)user;
    char name[64], content[64];
    snprintf(name, sizeof(name), "Workspace panel %llu", (unsigned long long)key);
    snprintf(content, sizeof(content), "Active panel: %llu", (unsigned long long)key);
    cui_id id = UINT64_C(0x79a6b12c693048fe) ^ key;
    cui_begin_box(context, id, (cui_box){.width = -1, .height = -1, .padding = 12, .gap = 8});
    cui_interact(context, id, CUI_ROLE_REGION, cui_string(name), dock_disabled, false, 0);
    cui_label(context, &current_theme, cui_string(content));
    snprintf(content, sizeof(content), "Refreshes: %u",
             key >= 1 && key <= 12 ? dock_refreshes[key - 1] : 0);
    cui_label(context, &current_theme, cui_string(content));
    cui_label(context, &current_theme, cui_string("Content callback"));
    cui_end_box(context);
}

static void panel(cui_context *context, size_t index, void *user) {
    (void)user;
    char text[64];
    snprintf(text, sizeof(text), "Content for item %zu", index + 1);
    cui_label(context, &current_theme, cui_string(text));
}
static void tabs_panel(cui_context *context, size_t index, void *user) {
    panel(context, tabs_order[index], user);
}

static void apply_tabs_move(const cui_choice_item *items, size_t count,
                            cui_tabs_reorder_request_v1 move) {
    size_t source = count, destination = count;
    for (size_t i = 0; i < count; ++i) {
        if (items[i].id == move.moved)
            source = i;
        if (items[i].id == move.before)
            destination = i;
    }
    if (source == count || (move.before && destination == count))
        return;

    size_t moved = tabs_order[source];
    if (source < destination) {
        --destination;
        memmove(&tabs_order[source], &tabs_order[source + 1],
                (destination - source) * sizeof(tabs_order[0]));
    } else {
        memmove(&tabs_order[destination + 1], &tabs_order[destination],
                (source - destination) * sizeof(tabs_order[0]));
    }
    tabs_order[destination] = moved;
    if (move.event.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD)
        tabs_scroll.reveal_id = move.moved;
    cui_invalidate(ui);
}

static void disclosure_panel(cui_context *context, size_t index, void *user) {
    (void)user;
    cui_checkbox(context, cui_id_from(context, "panel-updates") ^ (index + 1), &current_theme,
                 cui_string("Panel updates"), &disclosure_checked, false);
    if (cui_button(context, cui_id_from(context, "panel-apply") ^ (index + 1), &current_theme,
                   cui_string("Apply panel"), false))
        disclosure_actions++;
    cui_label(context, &current_theme, cui_string("Application-owned interactive content."));
}
static void disclosure_nested_panel(cui_context *context, size_t index, void *user) {
    if (index != 0) {
        panel(context, index, user);
        return;
    }
    const cui_theme *theme = user;
    cui_disclosure_item items[] = {
        {cui_id_from(context, "disclosure-install"), cui_string("Install CUI"), false},
        {cui_id_from(context, "disclosure-create"), cui_string("Create a window"), false}};
    cui_accordion_present(context, cui_id_from(context, "disclosure-nested"), theme, items, 2,
                          accordion_nested_open, (cui_accordion_options){.collapsible = true},
                          disclosure_presentation(), panel, NULL, (cui_disclosure_handler){0});
}
static float slider = 40; /* Legacy Progress and compatibility fixture only. */
static struct {
    cui_slider_model_value_v1 confirmed;
    cui_slider_model_state_v1 model;
    cui_styled_slider_model_state_v1 presentation;
    cui_slider_model_request_v1 last;
    unsigned requests, accepted, cancels;
    cui_slider_model_request_v1 last_cancel;
    int kind, vertical, reverse, logarithmic, accept, legacy;
    bool initialized, has_request;
    uint32_t render_status;
    double wake;
} typed_slider = {.accept = 1};
static void gallery_slider_request(void *user, const cui_slider_model_request_v1 *request) {
    (void)user;
    typed_slider.last = *request;
    typed_slider.has_request = true;
    typed_slider.requests++;
    if (request->phase == CUI_SLIDER_MODEL_CANCEL) {
        typed_slider.cancels++;
        typed_slider.last_cancel = *request;
    }
    if (typed_slider.accept && request->phase == CUI_SLIDER_MODEL_UPDATE &&
        cui_slider_model_value_valid_v1(request->domain, request->requested)) {
        typed_slider.confirmed = request->requested;
        typed_slider.accepted++;
        redraw = true; /* Publish accepted external owner in the next host frame. */
    }
}
static void gallery_slider_reset(void) {
    typed_slider.confirmed = (cui_slider_model_value_v1){.kind = (uint32_t)typed_slider.kind,
                                                         .start = typed_slider.kind ? 25 : 0,
                                                         .end = typed_slider.kind ? 75 : 40};
    if (!typed_slider.initialized)
        cui_slider_model_state_init_v1(sizeof typed_slider.model, &typed_slider.model);
    cui_styled_slider_model_state_init_v1(sizeof typed_slider.presentation,
                                          &typed_slider.presentation);
    typed_slider.has_request = false;
    typed_slider.requests = typed_slider.accepted = typed_slider.cancels = 0;
    typed_slider.wake = 0;
    typed_slider.initialized = true;
}
void gallery_slider_options(int kind, int vertical, int reverse, int logarithmic, int accept) {
    kind = kind != 0;
    vertical = vertical != 0;
    reverse = reverse != 0;
    logarithmic = logarithmic != 0;
    bool reset = !typed_slider.initialized || typed_slider.kind != kind ||
                 typed_slider.vertical != vertical || typed_slider.reverse != reverse ||
                 typed_slider.logarithmic != logarithmic;
    typed_slider.kind = kind;
    typed_slider.vertical = vertical;
    typed_slider.reverse = reverse;
    typed_slider.logarithmic = logarithmic;
    typed_slider.accept = accept != 0;
    if (reset)
        gallery_slider_reset();
}
/* Internal regression fixture; never exposed as a public implementation selector. */
void gallery_slider_legacy_fixture(int enabled) {
    typed_slider.legacy = enabled != 0;
}
double gallery_slider_stats(unsigned field) {
    switch (field) {
    case 0:
        return typed_slider.confirmed.start;
    case 1:
        return typed_slider.confirmed.end;
    case 2:
        return typed_slider.has_request ? typed_slider.last.current.start : 0;
    case 3:
        return typed_slider.has_request ? typed_slider.last.current.end : 0;
    case 4:
        return typed_slider.has_request ? typed_slider.last.requested.start : 0;
    case 5:
        return typed_slider.has_request ? typed_slider.last.requested.end : 0;
    case 6:
        return typed_slider.has_request ? (double)typed_slider.last.phase : -1;
    case 7:
        return typed_slider.requests;
    case 8:
        return typed_slider.accepted;
    case 9:
        return typed_slider.render_status;
    case 10:
        return typed_slider.wake;
    case 11:
        return cui_frame_time(ui);
    case 12:
        return typed_slider.legacy;
    case 13:
        return typed_slider.cancels;
    case 14:
        return typed_slider.cancels ? typed_slider.last_cancel.reason : -1.0;
    case 15:
        return typed_slider.cancels ? typed_slider.last_cancel.requested.kind : -1.0;
    case 16:
        return typed_slider.cancels ? typed_slider.last_cancel.gesture_domain.minimum : 0;
    case 17:
        return typed_slider.model.flags & CUI_SLIDER_MODEL_DRAGGING;
    default:
        return 0;
    }
}
double gallery_slider_part_bounds(unsigned part, unsigned field) {
    if (part > CUI_SLIDER_MODEL_END_THUMB || field > 3)
        return 0;
    cui_rect r =
        cui_bounds(ui, cui_base_slider_model_part_id_v1(cui_id_from(ui, "typed-slider"), part));
    return field == 0 ? r.x : field == 1 ? r.y : field == 2 ? r.w : r.h;
}
static char input_buffer[512] = "Hello, CUI";
static char password_buffer[512];
static cui_edit *edit;
static cui_edit *password_edit;
static cui_input_state input_state;
static char input_format_workspace[1024];
static int input_mode;
static cui_edit *gallery_input_model(void) {
    return input_mode >= 4 && input_mode <= 6 ? password_edit : edit;
}
#ifdef CUI_GALLERY_REGEX
static cui_regex input_regex;
static cui_regex_session input_regex_session;
#endif
static bool input_regex_ready;
int gallery_regex_available(void) {
    return input_regex_ready;
}
static void gallery_input_regex_init(void) {
#ifdef CUI_GALLERY_REGEX
    if (cui_regex_compile(cui_string("^[\\p{L} ]*$"),
                          (cui_regex_options){.max_pattern_bytes = 64, .max_text_bytes = 1024},
                          &input_regex) == CUI_REGEX_OK &&
        cui_regex_session_create(&input_regex, 1024 * 1024, &input_regex_session) == CUI_REGEX_OK) {
        input_regex_ready = true;
        return;
    }
    (void)cui_regex_session_destroy(&input_regex_session);
    (void)cui_regex_destroy(&input_regex);
#endif
}
static cui_text_match gallery_input_regex_matcher(void) {
#ifdef CUI_GALLERY_REGEX
    if (input_regex_ready)
        return cui_regex_matcher(&input_regex_session);
#endif
    return (cui_text_match){0};
}
static bool input_rejected;
static bool gallery_name_acceptance(void *user, cui_str value) {
    (void)user;
    for (size_t i = 0; i < value.length; i++)
        if (value.data[i] >= '0' && value.data[i] <= '9')
            return false;
    return true;
}
static int form_mode, form_submissions;
static bool form_large_type;
static int group_mode, group_actions;
static void gallery_group_action_content(cui_context *ui, const cui_theme *theme, void *user,
                                         bool disabled, bool readonly, float width) {
    (void)user;
    (void)readonly;
    (void)width;
    cui_text(ui, cui_string("Open"), theme->font_size, disabled ? theme->muted : theme->on_primary);
}
static cui_otp_state otp_state;
static char otp_buffer[32];
static int otp_completions, otp_groups = 2;
static double next_wake;
static void gallery_skeleton(const cui_theme *theme) {
    cui_skeleton_palette palette;
    if (gallery_preset_index < 0 ||
        !cui_skeleton_palette_preset_get((size_t)gallery_preset_index, &palette))
        cui_skeleton_palette_from_theme(theme, &palette);
    cui_skeleton_presentation style = cui_skeleton_presentation_default();
    style.now_seconds = cui_frame_time(ui);
    style.reduced_motion = reduced_motion;
    style.secondary = skeleton_appearance == 1;
    style.custom_background = skeleton_appearance == 2;
    style.root.background = theme->primary;
    double wake = skeleton_example_draw(ui, "skeleton-example", theme, &palette, &skeleton_recipe,
                                        skeleton_layout, skeleton_loading, skeleton_rem, style);
    if (wake > 0) {
        double deadline = host_seconds + fmax(0, wake - style.now_seconds);
        if (!next_wake || deadline < next_wake)
            next_wake = deadline;
    }
}
static cui_shimmer_state shimmer_state;
static int shimmer_mode;
static double shimmer_started;
static bool otp_masked;
static int tag_variant, tag_color = CUI_STATUS_COLOR_BLUE;
static bool tag_outline, tag_pill;
static int marker_variant, marker_loading, marker_alignment;
static bool marker_icon;
static cui_marker_state marker_state;
static cui_notification_state notification_state;
static cui_notification_entry notification_entries[8];
static char notification_titles[8][40];
static bool notification_pins[8], notification_autohide = true, notification_typography;
static int notification_kind = CUI_NOTIFICATION_INFO, notification_pushes;
static bool notification_clear, notification_plain;
static unsigned notification_serial, notification_clicks, notification_actions, notification_closes;
static cui_str notification_feedback;
static void notification_activation_observed(void *user,
                                             const cui_notification_activation_event *event) {
    cui_str *feedback = user;
    switch (event->kind) {
    case CUI_NOTIFICATION_ACTIVATION_CARD:
        *feedback = cui_string("Notification opened");
        break;
    case CUI_NOTIFICATION_ACTIVATION_ACTION:
        *feedback = cui_string("Notification action activated");
        break;
    case CUI_NOTIFICATION_ACTIVATION_CLOSE:
        *feedback = cui_string("Notification is closing");
        break;
    case CUI_NOTIFICATION_ACTIVATION_SYSTEM:
        break;
    }
}
static void notification_close_observed(void *user, const cui_notification_close_event *event) {
    *(cui_str *)user =
        cui_string(event->cause == CUI_NOTIFICATION_CLOSE_TIMEOUT ? "Last notification expired"
                                                                  : "Last notification dismissed");
}
static void notification_clicked(void *user, cui_notification_id id) {
    (void)user;
    (void)id;
    notification_clicks++;
}
static void notification_action(void *user, cui_notification_id id) {
    (void)user;
    (void)id;
    notification_actions++;
}
static void notification_closed(void *user, cui_notification_id id) {
    (void)user;
    (void)id;
    notification_closes++;
}
static void notification_content(cui_context *context, cui_id id, void *user, float font,
                                 cui_color color, float opacity) {
    (void)font;
    cui_theme theme = current_theme;
    theme.text = color;
    cui_color *colors[] = {&theme.surface, &theme.background, &theme.border, &theme.focus,
                           &theme.primary, &theme.on_primary, &theme.muted};
    for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++)
        colors[i]->a = (uint8_t)(colors[i]->a * opacity);
    cui_checkbox(context, id, &theme, cui_string("Pin alert"), user, false);
}
static void notification_push(bool plain) {
    size_t slot = 8;
    for (size_t candidate = 0; candidate < 8; candidate++) {
        bool used = false;
        for (size_t i = 0; i < notification_state.count; i++)
            used |= notification_state.entries[i].notification.title.data ==
                    notification_titles[candidate];
        if (!used) {
            slot = candidate;
            break;
        }
    }
    if (slot == 8)
        return;
    notification_serial++;
    notification_pins[slot] = false;
    snprintf(notification_titles[slot], sizeof(notification_titles[slot]), "Workspace update %u",
             notification_serial);
    cui_notification descriptor = cui_notification_default();
    descriptor.id = (cui_notification_id){1, notification_serial};
    descriptor.title = cui_string(notification_titles[slot]);
    descriptor.message = cui_string("Your workspace tasks are ready to review. Check the latest "
                                    "changes before sharing the update with your team.");
    descriptor.action_label = cui_string("Review");
    descriptor.kind = (cui_notification_kind)notification_kind;
    descriptor.autohide = notification_autohide;
    descriptor.content = notification_content;
    descriptor.content_user = &notification_pins[slot];
    descriptor.on_click = notification_clicked;
    descriptor.on_action = notification_action;
    descriptor.on_close = notification_closed;
    if (plain) {
        descriptor.title =
            cui_string("Your workspace changes have been saved and are ready for your team");
        descriptor.autohide = false;
        descriptor.action_label = cui_string("");
        descriptor.content = NULL;
        descriptor.content_user = NULL;
        descriptor.on_click = NULL;
        descriptor.on_action = NULL;
    }
    cui_notification_push(&notification_state, descriptor, host_seconds);
}
static void marker_content(cui_context *context, cui_id id, void *user, float font, cui_color color,
                           float opacity) {
    (void)id;
    (void)user;
    color.a = (uint8_t)(color.a * opacity);
    cui_text(context, cui_string("3 tasks"), font, color);
}
static void marker_icon_content(cui_context *context, cui_id id, void *user, float font,
                                cui_color color, float opacity) {
    (void)user;
    (void)font;
    color.a = (uint8_t)(color.a * opacity);
    cui_begin_box(context, id,
                  (cui_box){.width = 10, .height = 10, .radius = 5, .background = color});
    cui_end_box(context);
}
static char group_buffer[128] = "cui";
static cui_edit *group_edit;
static cui_input_group_state group_state;
static char form_name_buffer[128] = "Ada Lovelace";
static char form_email_buffer[128] = "ada@example.com";
static cui_edit *form_name_edit, *form_email_edit;
static cui_input_state form_name_state, form_email_state;
static char form_status[96] = "Values and validation belong to the application.";
typedef struct {
    cui_id id;
    cui_edit *edit;
    cui_input_state *state;
    const char *name;
    bool disabled, readonly, invalid;
} gallery_form_control;
static bool form_email_valid(void) {
    return strchr(form_email_buffer, '@') && strchr(form_email_buffer, '.');
}
static void form_control(cui_context *context, const cui_theme *theme, void *user, float width) {
    gallery_form_control *control = user;
    cui_input_result result = cui_input_ex(
        context, control->id, theme, cui_string(control->name), control->edit, control->state,
        (cui_input_options){.width = width,
                            .design_size = design_size,
                            .density = current_theme.font_size / 16,
                            .disabled = control->disabled,
                            .readonly = control->readonly,
                            .required = true,
                            .invalid = control->invalid,
                            .clipboard = &gallery_edit_clipboard});
    if (result.changed)
        redraw = true;
}
static void form_footer(cui_context *context, const cui_theme *theme, void *user, float width) {
    bool disabled = *(bool *)user;
    (void)width;
    cui_theme control_theme = *theme;
    if (design_size != CUI_DESIGN_INHERIT)
        control_theme.font_size = current_theme.font_size;
    if (cui_button_ex(context, cui_id_from(context, "form-save"), &control_theme,
                      cui_string("Save profile"),
                      (cui_button_options){.disabled = disabled, .design_size = design_size})) {
        if (form_name_buffer[0] && form_email_valid()) {
            form_submissions++;
            snprintf(form_status, sizeof(form_status), "Profile saved. Submissions: %d",
                     form_submissions);
        } else
            snprintf(form_status, sizeof(form_status), "Correct the highlighted fields.");
    }
}
static cui_scroll_state scroll_state;
static cui_scroll_state table_composition_scroll;
static cui_table_model *table;
static cui_table_state table_state;
static cui_table_selection table_selection[64];
static bool table_pinned, table_actions, table_selection_locked, table_source_sort = true;
static bool table_story_disabled;
static bool table_custom_header = true, table_striped = true, table_merged_cells, table_part_styles;
static unsigned table_review_requests;
typedef enum {
    TABLE_BASIC,
    TABLE_COMPOSED,
    TABLE_LOADING,
    TABLE_EMPTY,
    TABLE_LIVE,
    TABLE_PAGED,
    TABLE_SUMMARY,
    TABLE_WINDOW
} table_story;
enum {
    TABLE_INITIAL_ROWS = 1000,
    TABLE_MAX_ROWS = TABLE_INITIAL_ROWS + 32,
    TABLE_PAGE_SIZE = 16,
    TABLE_PAGED_ROWS = 3 * TABLE_PAGE_SIZE,
    TABLE_WINDOW_ROWS = 16,
    TABLE_WINDOW_TOTAL = 100000,
    TABLE_WINDOW_JUMP = 75000
};
static table_story table_mode;
static int table_row_hooks, table_inspections;
static cui_table_selection_mode table_selection_mode = CUI_TABLE_SELECT_CELL;
static cui_table_row table_rows[TABLE_INITIAL_ROWS];
static cui_table_row table_staged_rows[2][TABLE_MAX_ROWS];
static unsigned table_active_buffer;
static double table_arrival_at;
static bool table_page_failed;
static cui_table_column table_columns[3];
static char table_names[TABLE_MAX_ROWS][24], table_sizes[TABLE_MAX_ROWS][24];
typedef struct {
    cui_table_row rows[TABLE_WINDOW_ROWS];
    char names[TABLE_WINDOW_ROWS][24];
} table_window_buffer;
static struct {
    cui_table_model *model;
    cui_table_state state;
    table_window_buffer buffers[2];
    size_t first, count, pending_first;
    unsigned active;
} table_window;
static cui_table_column table_window_columns[] = {
    {.key = 1, .label = {"Name", 4}, .width = 180},
    {.key = 2, .label = {"Status", 6}, .width = 90},
};
static cui_surface_state dialog_surface, alert_dialog_surface, sheet_surface, popover_surface,
    nested_surface;
static cui_dialog_layout_v1 dialog_layout, alert_dialog_layout, nested_dialog_layout;
static int surface_variant, sheet_appearance, alert_attempts, dialog_backdrop;
static bool dialog_large_type;
static bool sheet_inset, sheet_custom_header, sheet_large_type;
static cui_sheet_input_v1 sheet_input_option, sheet_input;
static bool sheet_project_ids;
static bool dialog_updates = true, popover_updates;
static const char *const sheet_preferences[] = {
    "Automatic updates",       "Compact navigation",       "Show project descriptions",
    "Restore open tabs",       "Confirm before archiving", "Highlight unread activity",
    "Show timestamps",         "Include completed tasks",  "Show workspace members",
    "Notify on new comments",  "Notify on assignments",    "Notify on mentions",
    "Group notifications",     "Enable weekly digest",     "Show keyboard hints",
    "Remember last workspace",
};
enum { SHEET_PREFERENCE_COUNT = sizeof sheet_preferences / sizeof sheet_preferences[0] };
static bool sheet_saved[SHEET_PREFERENCE_COUNT] = {true}, sheet_draft[SHEET_PREFERENCE_COUNT];
static void gallery_sheet_header(cui_context *ui, const cui_theme *theme, void *user) {
    bool disabled = *(const bool *)user;
    cui_begin_box(ui, 0, (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = 8});
    cui_label(ui, theme, cui_string("Preferences"));
    if (cui_button_ex(ui, cui_id_from(ui, "sheet-reset"), theme, cui_string("Reset"),
                      (cui_button_options){.size = CUI_CONTROL_SMALL,
                                           .variant = CUI_BUTTON_GHOST,
                                           .disabled = disabled}))
        memcpy(sheet_draft, sheet_saved, sizeof sheet_draft);
    cui_end_box(ui);
}
static bool popover_previews;
static bool dialog_long_body;
static cui_popover_position gallery_popover_position;
static bool popover_edge, popover_inert, popover_modal, popover_nested;
static bool popover_secondary_trigger;
static float popover_opacity = 1;
static int popover_appearance;
static int popover_dismissal;
static bool popover_open;
static cui_rect popover_anchor_used;
static void gallery_choice_type_begin(void) {
    cui_begin_box(ui, 0, (cui_box){.width = -1});
    (void)cui_set_text_defaults_v2(
        ui,
        (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                         CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
                               .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                               .font_size = 24,
                               .line_height = 40});
}
static bool gallery_choice_dialog_begin(cui_context *ui, const cui_theme *theme, cui_rect viewport,
                                        float width, bool select, bool disabled) {
    const cui_id trigger =
        cui_id_from(ui, select ? "select-dialog-trigger" : "combo-dialog-trigger");
    const cui_str caption =
        cui_string(select ? "Choose a service in a dialog" : "Choose fruit in a dialog");
    if (cui_button(ui, trigger, theme, caption, disabled))
        cui_surface_open(ui, &dialog_surface, trigger);
    if (cui_surface_begin(
            ui, theme, &dialog_surface,
            cui_string(select ? "Service selection" : "Fruit selection"), (cui_str){0},
            (cui_surface_options){.viewport = viewport, .width = width, .height = 250}))
        return true;
    cui_choice_popup *choice = select ? &select_popup : &combo_popup;
    if (choice->overlay.open) {
        cui_id focus = cui_focused(ui);
        cui_overlay_close(ui, &choice->overlay);
        cui_focus(ui, focus);
    }
    return false;
}
static void gallery_nested_popover(cui_context *ui, const cui_theme *theme, float width,
                                   float height, bool disabled) {
    cui_id open = cui_id_from(ui, "nested-popover-dialog-trigger");
    if (cui_button(ui, open, theme, cui_string("Open workspace dialog"), disabled))
        cui_surface_open(ui, &dialog_surface, open);
    const cui_rect viewport = {0, 0, width, height};
    const cui_surface_options dialog = {
        .viewport = viewport, .width = fminf(width - 40, 370), .height = 250};
    if (!cui_surface_begin(ui, theme, &dialog_surface, cui_string("Workspace dialog"),
                           cui_string("Escape closes the account popover first."), dialog)) {
        if (popover_surface.overlay.open) {
            cui_id focus = cui_focused(ui);
            cui_surface_close(ui, &popover_surface, CUI_SURFACE_CANCELLED);
            cui_focus(ui, focus);
        }
        return;
    }
    cui_id trigger = cui_id_from(ui, "nested-popover-trigger");
    if (cui_button(ui, trigger, theme, cui_string("Open account settings"), disabled))
        cui_surface_open(ui, &popover_surface, trigger);
    const cui_surface_options panel = {.viewport = viewport,
                                       .anchor = cui_bounds(ui, trigger),
                                       .width = fminf(width - 48, 250),
                                       .height = 120,
                                       .layer = 120,
                                       .hide_close = true};
    const bool shown = cui_popover_begin(ui, theme, &popover_surface,
                                         cui_string("Account settings"), (cui_str){0}, panel,
                                         (cui_popover_position){.mode = CUI_POPOVER_POSITION_ANCHOR,
                                                                .anchor = CUI_POPOVER_TOP_LEFT});
    if (shown) {
        cui_label(ui, theme, cui_string("Signed in as Alex Morgan"));
        cui_surface_end(ui);
    }
    (void)cui_popover_link_trigger(ui, &popover_surface, trigger, shown);
    cui_surface_end(ui);
}

static bool popover_dismiss(void *user, const cui_popover_dismiss_request_v1 *request) {
    if (popover_dismissal == 2)
        return false;
    *(bool *)user = request->requested_open;
    return true;
}
static void popover_keyboard_or_touch(void *user, const cui_button_click_event *event) {
    if (event->origin != CUI_BUTTON_CLICK_POINTER || event->pointer_type == CUI_POINTER_TOUCH)
        *(bool *)user = true;
}
static void popover_keep_trigger_touch(cui_context *ui, cui_id trigger) {
    /* The tap toggles on accepted release. Keep its down out of outside dismissal. */
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (events[i].type == CUI_EVENT_POINTER_DOWN &&
            events[i].pointer_type == CUI_POINTER_TOUCH &&
            events[i].pointer_button == CUI_POINTER_PRIMARY && !cui_event_consumed(ui, i) &&
            cui_event_target(ui, i) == trigger)
            cui_consume_event(ui, i);
}
static bool alert_decision(void *user, cui_surface_result result) {
    int *attempts = user;
    if (result != CUI_SURFACE_ACCEPTED)
        return true;
    (*attempts)++;
    redraw = true;
    return *attempts > 1;
}
/* Dialog-only demonstration callbacks; compose borrows this stack descriptor. */
typedef struct {
    const cui_theme *theme;
    float width, height;
} gallery_dialog_frame;
static cui_dialog_refinement_v2 gallery_dialog_refinement(void) {
    return (cui_dialog_refinement_v2){
        .base = {.struct_size = sizeof(cui_dialog_refinement_v2),
                 .version = CUI_DIALOG_REFINEMENT_VERSION_2},
        .fields = dialog_backdrop ? CUI_DIALOG_BACKDROP_COLOR_V2 : 0,
        .backdrop = dialog_backdrop == 1 ? (cui_color){16, 27, 46, 120} : (cui_color){0}};
}
static void gallery_dialog_compose(cui_context *context, const cui_theme *theme,
                                   cui_dialog_layout_v1 *layout, cui_surface_options options,
                                   const cui_dialog_sizing_v1 *sizing,
                                   const cui_dialog_composition_v1 *composition) {
    if (dialog_large_type) {
        cui_begin_box(context, 0, (cui_box){0});
        (void)cui_set_text_defaults_v2(
            context,
            (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE |
                                             CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                   .style = {.family = 2},
                                   .font_size = 21,
                                   .line_height = 29});
    }
    (void)cui_dialog_compose_v1(context, theme, layout, options, sizing, composition);
    if (dialog_large_type)
        cui_end_box(context);
}
static void gallery_nested_dialog_body(cui_context *context, const cui_dialog_frame *frame,
                                       void *user) {
    (void)frame;
    gallery_dialog_frame *f = user;
    cui_checkbox(context, cui_id_from(context, "nested-updates"), f->theme,
                 cui_string("Preview releases"), &popover_updates, false);
}
static void gallery_dialog_header(cui_context *context, const cui_dialog_frame *frame, void *user) {
    (void)frame;
    gallery_dialog_frame *f = user;
    cui_label(context, f->theme, cui_string("Workspace"));
}
static void gallery_dialog_content(cui_context *context, const cui_dialog_frame *frame,
                                   void *user) {
    (void)frame;
    gallery_dialog_frame *f = user;
    cui_label(context, f->theme, cui_string("Changes apply to this workspace."));
}
static void gallery_dialog_body(cui_context *context, const cui_dialog_frame *frame, void *user) {
    (void)frame;
    gallery_dialog_frame *f = user;
    cui_checkbox(context, cui_id_from(context, "dialog-updates"), f->theme,
                 cui_string("Product updates"), &dialog_updates, false);
    cui_id trigger = cui_id_from(context, "nested-trigger");
    if (cui_button(context, trigger, f->theme, cui_string("Advanced preferences"), false))
        (void)cui_dialog_open_v1(context, &nested_dialog_layout, trigger);
    cui_surface_options options = {
        .viewport = {0, 0, f->width, f->height}, .margin = 16, .layer = 200};
    cui_dialog_sizing_v1 sizing;
    if (cui_dialog_sizing_default_v1(options, &sizing)) {
        sizing.width = 360;
        cui_dialog_composition_v1 composition = {
            .struct_size = sizeof composition,
            .version = CUI_DIALOG_COMPOSITION_VERSION_1,
            .present = 1u << CUI_DIALOG_BODY,
            .name = {"Advanced preferences", 20},
            .description = {"Escape returns to the parent dialog.", 36},
            .slots = {[CUI_DIALOG_BODY] = {gallery_nested_dialog_body, f}}};
        (void)cui_dialog_compose_v1(context, f->theme, &nested_dialog_layout, options, &sizing,
                                    &composition);
    }
    (void)cui_text_paragraph_colored(
        context,
        cui_string(
            "Body content wraps at the current width and scrolls above the independent Footer."),
        f->theme->font_size, f->theme->text, f->theme->font_size * 1.25f, (cui_text_style){0}, true,
        NULL, 0);
    if (dialog_long_body) {
        static const char *details[] = {
            "Release notes summarize new features, fixes and changes to your workspace.",
            "Security alerts describe sign-in activity and account settings that need attention.",
            "Team updates include invitations, shared projects and changes to membership.",
            "Delivery preferences apply to this workspace and can be changed at any time.",
            "Weekly summaries group less urgent updates into a single message.",
            "Your preferences remain available while you review these descriptions."};
        for (size_t i = 0; i < sizeof details / sizeof details[0]; ++i)
            (void)cui_text_paragraph_colored(context, cui_string(details[i]), f->theme->font_size,
                                             f->theme->text, f->theme->font_size * 1.25f,
                                             (cui_text_style){0}, true, NULL, 0);
    }
}
static void gallery_dialog_footer(cui_context *context, const cui_dialog_frame *frame, void *user) {
    gallery_dialog_frame *f = user;
    (void)cui_dialog_action_v1(context, frame, f->theme, cui_id_from(context, "dialog-save"),
                               cui_string("Save changes"), CUI_DIALOG_CONFIRM,
                               (cui_button_options){0});
}
static void gallery_alert_footer(cui_context *context, const cui_dialog_frame *frame, void *user) {
    gallery_dialog_frame *f = user;
    (void)cui_dialog_action_v1(context, frame, f->theme,
                               cui_surface_part_id(alert_dialog_surface.overlay.id, 3),
                               cui_string("Keep workspace"), CUI_DIALOG_CANCEL,
                               (cui_button_options){.variant = CUI_BUTTON_OUTLINE});
    if (!alert_dialog_surface.overlay.open)
        return;
    (void)cui_dialog_action_v1(context, frame, f->theme,
                               cui_surface_part_id(alert_dialog_surface.overlay.id, 2),
                               cui_string("Delete"), CUI_DIALOG_CONFIRM, (cui_button_options){0});
}
static cui_str table_label(void *user, size_t row, cui_id column) {
    (void)user;
    cui_table_row record;
    if (!cui_table_get_row(table, row, &record))
        return cui_string("");
    if (column == 101)
        return record.label;
    return cui_string(column == 102 ? "Ready" : table_sizes[record.key - 1]);
}
static int table_compare_rows(const void *left, const void *right) {
    const cui_table_row *a = left, *b = right;
    int order = (a->key > b->key) - (a->key < b->key);
    /* Name is zero-padded and Size is numeric; Status ties preserve original key order. */
    if (table_state.sort == CUI_TABLE_SORT_DESCENDING && table_state.sort_column != 102)
        order = -order;
    return order;
}
static bool table_uses_staged_rows(table_story story) {
    return story == TABLE_LIVE || story == TABLE_PAGED;
}
static cui_table_row table_file_row(size_t index) {
    return (cui_table_row){.key = index + 1, .label = cui_string(table_names[index])};
}
static bool gallery_apply_table_sort(void) {
    for (size_t c = 0; c < 3; c++)
        if (!cui_table_get_column(table, c, &table_columns[c]))
            return false;
    bool staged = table_uses_staged_rows(table_mode);
    cui_table_row *rows = staged ? table_staged_rows[table_active_buffer] : table_rows;
    size_t count = staged ? cui_table_rows(table) : TABLE_INITIAL_ROWS;
    qsort(rows, count, sizeof(*rows), table_compare_rows);
    return cui_table_bind(table, rows, table_mode == TABLE_EMPTY ? 0 : count, table_columns, 3) ==
           CUI_TABLE_OK;
}
static bool gallery_table_add_rows(cui_table_options options, size_t add, bool prepend) {
    size_t count = cui_table_rows(table);
    if (!add || add > TABLE_MAX_ROWS - count)
        return false;
    cui_table_row_anchor anchor =
        cui_table_capture_row_anchor(table, table_state.scroll_y, options);
    unsigned spare = 1 - table_active_buffer;
    cui_table_row *next = table_staged_rows[spare];
    memcpy(next + (prepend ? add : 0), table_staged_rows[table_active_buffer],
           count * sizeof(*next));
    size_t insert = prepend ? 0 : count;
    for (size_t i = 0; i < add; ++i)
        next[insert + i] = table_file_row(count + i);
    if (table_state.sort != CUI_TABLE_SORT_DEFAULT)
        qsort(next, count + add, sizeof(*next), table_compare_rows);
    if (cui_table_bind(table, next, count + add, table_columns, 3) != CUI_TABLE_OK)
        return false;
    table_active_buffer = spare;
    table_state.scroll_y = cui_table_restore_row_anchor(table, anchor, options);
    return true;
}
static void gallery_table_schedule_wake(void) {
    if (table_arrival_at > 0 && (!next_wake || table_arrival_at < next_wake))
        next_wake = table_arrival_at;
}
static cui_str gallery_table_window_label(void *user, size_t index, cui_id column) {
    cui_table_row row;
    if (!cui_table_get_row(user, index, &row))
        return (cui_str){0};
    return column == 1 ? row.label : cui_string(index % 3 ? "Ready" : "Queued");
}

static bool gallery_table_window_load(size_t first) {
    const unsigned spare = 1 - table_window.active;
    table_window_buffer *next = &table_window.buffers[spare];
    for (size_t i = 0; i < TABLE_WINDOW_ROWS; ++i) {
        size_t key = first + i + 1;
        snprintf(next->names[i], sizeof next->names[i], "File %06zu", key);
        next->rows[i] = (cui_table_row){key, cui_string(next->names[i]), false};
    }
    const cui_table_row_window_v1 window = {next->rows, TABLE_WINDOW_TOTAL, first,
                                            TABLE_WINDOW_ROWS};
    if (cui_table_bind_window_v1(table_window.model, window, table_window_columns, 2) !=
        CUI_TABLE_OK)
        return false;
    table_window.active = spare;
    table_window.first = first;
    table_window.count = TABLE_WINDOW_ROWS;
    return true;
}

static void gallery_table_window_scene(cui_context *context, const cui_theme *theme, float width,
                                       bool disabled) {
    cui_table_options options = {.width = width,
                                 .height = 224,
                                 .row_height = 32,
                                 .header_height = 32,
                                 .disabled = disabled,
                                 .striped = table_striped,
                                 .bordered = true,
                                 .row_header = true,
                                 .row_header_width = 60,
                                 .scrollbars = true,
                                 .scrollbar_style = &theme->scrollbar,
                                 .accessible_name = cui_string("Indexed workspace files")};
    table_window_columns[0].width = fmaxf(106, fminf(240, width - 168));
    if (cui_button_ex(context, cui_id_from(context, "table-window-jump"), theme,
                      cui_string("Jump to row 75,001"),
                      (cui_button_options){.size = CUI_CONTROL_SMALL, .disabled = disabled})) {
        cui_table_cancel_window_focus_v1(table_window.model);
        table_window.state.scroll_y = TABLE_WINDOW_JUMP * options.row_height;
    }
    cui_table_result result = cui_data_table(context, cui_id_from(context, "table-window"), theme,
                                             table_window.model, &table_window.state, options,
                                             gallery_table_window_label, NULL, table_window.model);
    size_t desired = result.rows.begin > 4 ? result.rows.begin - 4 : 0;
    if (desired > TABLE_WINDOW_TOTAL - TABLE_WINDOW_ROWS)
        desired = TABLE_WINDOW_TOTAL - TABLE_WINDOW_ROWS;
    size_t focus;
    if (cui_table_window_focus_index_v1(table_window.model, &focus) &&
        (focus < desired || focus >= desired + TABLE_WINDOW_ROWS))
        desired = focus < desired ? focus : focus + 1 - TABLE_WINDOW_ROWS;

    const bool loaded = table_window.count && table_window.first <= result.rows.begin &&
                        table_window.first + table_window.count >= result.rows.end;
    if (disabled || loaded) {
        table_arrival_at = 0;
    } else if (!table_arrival_at || table_window.pending_first != desired) {
        table_window.pending_first = desired;
        table_arrival_at = (double)host_seconds + .7;
    } else if (host_seconds >= table_arrival_at) {
        /* The current draw still borrows the previous bank. Its text survives
         * this transactional replacement through the end of the frame. */
        if (gallery_table_window_load(desired))
            redraw = true;
        table_arrival_at = 0;
    }
    gallery_table_schedule_wake();
    char text[96];
    if (disabled)
        snprintf(text, sizeof text, "Loading paused");
    else if (loaded)
        snprintf(text, sizeof text, "Rows %zu–%zu of 100,000", result.rows.begin + 1,
                 result.rows.end);
    else
        snprintf(text, sizeof text, "Loading rows %zu–%zu", desired + 1,
                 desired + TABLE_WINDOW_ROWS);
    cui_id status = cui_id_from(context, "table-window-status");
    cui_begin_box(context, status, (cui_box){.width = -1});
    cui_interact(context, status, CUI_ROLE_STATUS, cui_string(text), false, false, 0);
    cui_label(context, theme, cui_string(text));
    cui_end_box(context);
    if (table_window.state.row)
        snprintf(text, sizeof text, "Selected file %06zu", (size_t)table_window.state.row);
    else
        snprintf(text, sizeof text, "Focus a row, then press Home or End.");
    cui_label(context, theme, cui_string(text));
}

static void gallery_table_live_controls(cui_context *context, const cui_theme *theme,
                                        cui_table_options options) {
    if (options.disabled) {
        table_arrival_at = 0;
    } else if (table_arrival_at > 0 && host_seconds >= table_arrival_at) {
        table_arrival_at = 0;
        (void)gallery_table_add_rows(options, 1, true);
    }
    bool pending = table_arrival_at > 0, full = cui_table_rows(table) >= TABLE_MAX_ROWS;
    const char *label = full ? "File limit reached" : pending ? "File arriving…" : "Receive a file";
    if (cui_button_ex(context, cui_id_from(context, "receive-file"), theme, cui_string(label),
                      (cui_button_options){.size = CUI_CONTROL_SMALL,
                                           .variant = CUI_BUTTON_OUTLINE,
                                           .width = 150,
                                           .disabled = options.disabled || pending || full})) {
        table_arrival_at = (double)host_seconds + 2;
        cui_invalidate(context);
    }
    gallery_table_schedule_wake();
}
static void gallery_table_finish_page(cui_table_options options) {
    if (!table_arrival_at)
        return;
    if (options.disabled) {
        table_arrival_at = 0;
    } else if (host_seconds >= table_arrival_at) {
        table_arrival_at = 0;
        size_t remaining = TABLE_PAGED_ROWS - cui_table_rows(table);
        size_t add = remaining < TABLE_PAGE_SIZE ? remaining : TABLE_PAGE_SIZE;
        table_page_failed = !gallery_table_add_rows(options, add, false);
    }
}
static void gallery_table_request_page(void *user, const cui_table_load_more_request *request) {
    (void)user;
    if (!table_arrival_at && request->row_count < TABLE_PAGED_ROWS) {
        table_page_failed = false;
        table_arrival_at = (double)host_seconds + 2;
    }
}
static void gallery_table_page_status(cui_context *context, const cui_theme *theme, bool disabled) {
    gallery_table_schedule_wake();
    size_t count = cui_table_rows(table);
    const char *message = count == TABLE_PAGED_ROWS ? "All files loaded"
                          : disabled                ? "Paging paused"
                          : table_arrival_at        ? "Loading next page…"
                          : table_page_failed       ? "Scroll back up, then down to retry"
                                                    : "Scroll for more files";
    char text[96];
    snprintf(text, sizeof(text), "%zu of %d files · %s", count, TABLE_PAGED_ROWS, message);
    cui_id id = cui_id_from(context, "file-page-status");
    cui_begin_box(context, id, (cui_box){.width = -1});
    cui_interact(context, id, CUI_ROLE_STATUS, cui_string(text), false, false, 0);
    cui_label(context, theme, cui_string(text));
    cui_end_box(context);
}
static void table_row_hook(cui_context *context, const cui_theme *theme, void *user, size_t row) {
    (void)context;
    (void)theme;
    (void)user;
    (void)row;
    table_row_hooks++;
}
static void table_trailing(cui_context *context, const cui_theme *theme, void *user, bool header,
                           size_t row) {
    (void)user;
    if (header)
        cui_label(context, theme, cui_string("Action"));
    else if (cui_button_ex(
                 context, cui_id_from(context, "inspect-row") + row, theme, cui_string("Inspect"),
                 (cui_button_options){.size = CUI_CONTROL_SMALL, .variant = CUI_BUTTON_GHOST}))
        table_inspections++;
}
static void table_action_cell(cui_context *context, const cui_theme *theme, void *user, size_t row,
                              cui_id column) {
    (void)user;
    cui_table_row record;
    if (!cui_table_get_row(table, row, &record))
        return;
    if (column != 102) {
        bool selected = cui_table_is_selected(
            &table_state,
            (cui_table_options){.selection_mode = table_selection_mode,
                                .multiple_selection = multiple_mode,
                                .row_selection_disabled = table_selection_locked,
                                .column_selection_disabled = table_selection_locked,
                                .cell_selection_disabled = table_selection_locked},
            record.key, column);
        cui_text(context, table_label(NULL, row, column), theme->font_size,
                 selected ? theme->on_primary : theme->text);
        return;
    }
    cui_id action =
        cui_table_cell_id(cui_id_from(context, "data-table-action"), record.key, column);
    if (cui_button_ex(context, action, theme, cui_string("Inspect"),
                      (cui_button_options){.size = CUI_CONTROL_XSMALL,
                                           .width = -1,
                                           .disabled = table_story_disabled})) {
        table_inspections++;
        cui_invalidate(context);
    }
}
static void table_empty(cui_context *context, const cui_theme *theme, void *user) {
    (void)user;
    cui_label(context, theme, cui_string("No files in this table."));
}
static void table_loading(cui_context *context, const cui_theme *theme, void *user) {
    (void)user;
    cui_label(context, theme, cui_string("Loading file metadata…"));
}
static cui_tree_model *tree;
static cui_tree_state tree_state;
static cui_tree_selection tree_selection;
static bool tree_select_multiple;
static char tree_filter_buffer[CUI_TREE_FILTER_MAX_BYTES + 1];
static cui_edit *tree_filter_edit;
static cui_input_state tree_filter_input;
static cui_id tree_selected, tree_context_node, tree_inspected;
static double tree_docs_due;
static bool tree_reveal_pending, tree_reveal_filtered_out;
static bool tree_show_details, tree_projected_details;
enum { TREE_DOCS_INDEX = 4, TREE_INITIAL_NODES = TREE_DOCS_INDEX + 1, TREE_TYPOGRAPHY_KEY = 9 };
static const cui_tree_node tree_nodes[] = {
    {.key = 1, .label = CUI_STR("Workspace"), .depth = 0},
    {.key = 2, .label = CUI_STR("src"), .depth = 1},
    {.key = 3, .label = CUI_STR("core.c"), .depth = 2},
    {.key = 4, .label = CUI_STR("base.c"), .depth = 2},
    {.key = 5, .label = CUI_STR("docs"), .depth = 1},
    {.key = 6, .label = CUI_STR(u8"\u00c9bauche.md"), .depth = 2},
    {.key = 7, .label = CUI_STR("Getting started.md"), .depth = 2},
    {.key = 8, .label = CUI_STR("Layout.md"), .depth = 2},
    {.key = TREE_TYPOGRAPHY_KEY, .label = CUI_STR("Typography.md"), .depth = 2},
    {.key = 10, .label = CUI_STR("Themes.md"), .depth = 2},
    {.key = 11, .label = CUI_STR("Input.md"), .depth = 2},
    {.key = 12, .label = CUI_STR("Accessibility.md"), .depth = 2},
    {.key = 13, .label = CUI_STR("Renderers.md"), .depth = 2},
    {.key = 14, .label = CUI_STR("Release notes.md"), .depth = 2},
};
static const float tree_row_heights[sizeof tree_nodes / sizeof *tree_nodes] = {
    [2] = 52, [8] = 52, [13] = 52};
static cui_id tree_selection_keys[sizeof tree_nodes / sizeof *tree_nodes];
static bool tree_expanded[sizeof tree_nodes / sizeof *tree_nodes] = {true, true};
static const cui_tree_branch_state tree_unloaded[TREE_INITIAL_NODES] = {
    [TREE_DOCS_INDEX] = CUI_TREE_BRANCH_UNLOADED};
static const cui_tree_branch_state tree_loading[TREE_INITIAL_NODES] = {[TREE_DOCS_INDEX] =
                                                                           CUI_TREE_BRANCH_LOADING};

static void gallery_tree_expansion(void *user, const cui_tree_expansion_change *change) {
    (void)user;
    if (change->key != tree_nodes[TREE_DOCS_INDEX].key ||
        cui_tree_branch_state_at(tree, TREE_DOCS_INDEX) == CUI_TREE_BRANCH_AUTO)
        return;
    if (!change->expanded) {
        tree_docs_due = 0;
        tree_reveal_pending = false;
    } else if (!tree_docs_due) {
        tree_docs_due = host_seconds + .6;
    }
}

static cui_tree_error gallery_tree_prepare(void) {
    cui_tree_branch_state current = cui_tree_branch_state_at(tree, TREE_DOCS_INDEX);
    bool loaded =
        current == CUI_TREE_BRANCH_AUTO || (tree_docs_due && host_seconds >= tree_docs_due);
    const cui_tree_branch_state *branches = loaded          ? NULL
                                            : tree_docs_due ? tree_loading
                                                            : tree_unloaded;
    cui_tree_branch_state next = loaded ? CUI_TREE_BRANCH_AUTO : branches[TREE_DOCS_INDEX];
    if (current == next && tree_show_details == tree_projected_details)
        return CUI_TREE_OK;
    const float *heights = tree_show_details ? tree_row_heights : NULL;
    size_t count = loaded ? sizeof tree_nodes / sizeof *tree_nodes : TREE_INITIAL_NODES;
    cui_tree_error status =
        cui_tree_rebuild_rows(tree, tree_nodes, tree_expanded, branches, heights, count);
    if (status == CUI_TREE_OK) {
        tree_projected_details = tree_show_details;
        if (loaded)
            tree_docs_due = 0;
    }
    return status;
}

static void gallery_tree_file(cui_context *context, const cui_theme *theme,
                              const cui_tree_row_info *row, void *user) {
    const cui_tree_model *model = user;
    const char *icon = row->branch ? (row->expanded ? "folder-open" : "folder") : "file-text";
    cui_id icon_id = row->row_id ^ cui_id_from(context, "file-icon");
    (void)cui_icon_named(
        context, icon_id, theme, cui_string(icon),
        (cui_icon_options){.size = CUI_ICON_SMALL, .custom_color = true, .color = row->text_color});
    bool detailed = model == tree && tree_projected_details && tree_row_heights[row->node_index];
    if (detailed)
        cui_begin_box(context, 0, (cui_box){.gap = 2});
    cui_text(context, row->node.label, theme->font_size, row->text_color);
    if (row->expanded &&
        cui_tree_branch_state_at(model, row->node_index) == CUI_TREE_BRANCH_LOADING) {
        cui_text(context, cui_string("Loading…"), theme->font_size * .8f,
                 row->selected ? row->text_color : theme->muted);
    } else if (!row->branch) {
        cui_str label = row->node.label;
        bool markdown = label.length >= 3 && !memcmp(label.data + label.length - 3, ".md", 3);
        cui_text(context, cui_string(markdown ? "Markdown" : "C source"), theme->font_size * .8f,
                 row->selected ? row->text_color : theme->muted);
    }
    if (detailed)
        cui_end_box(context);
}

static const cui_tree_node tree_order_initial[] = {
    {.key = 1, .label = CUI_STR("Overview.md")},
    {.key = 2, .label = CUI_STR("Architecture.md")},
    {.key = 3, .label = CUI_STR("Keyboard.md")},
    {.key = 4, .label = CUI_STR("Release notes.md")},
    {.key = 5, .label = CUI_STR("Color and type.md")},
    {.key = 6, .label = CUI_STR("Input devices.md")},
    {.key = 7, .label = CUI_STR("Deployment.md")},
    {.key = 8, .label = CUI_STR("Support.md")},
};
enum { TREE_ORDER_COUNT = sizeof tree_order_initial / sizeof *tree_order_initial };
static cui_tree_model *tree_order_model;
static cui_tree_node tree_order_nodes[2][TREE_ORDER_COUNT];
static bool tree_order_expanded[2][TREE_ORDER_COUNT];
static unsigned tree_order_active;
static bool tree_order_mode, tree_order_multiple;
static cui_id tree_order_selected;
static cui_id tree_order_keys[TREE_ORDER_COUNT];
static cui_tree_selection tree_order_selection;
static cui_tree_state tree_order_view;
static cui_tree_drop_state tree_order_drag;
static cui_tree_drop_target tree_order_pending;

/* Update the bank the completed frame did not borrow. Files in this example
 * are siblings, so the same move powers both drops and the keyboard buttons. */
static bool gallery_tree_reorder(cui_tree_drop_target target) {
    size_t source, anchor;
    if (target.placement == CUI_TREE_DROP_INTO ||
        !cui_tree_node_index(tree_order_model, target.source, &source) ||
        !cui_tree_node_index(tree_order_model, target.anchor, &anchor) || source == anchor)
        return false;
    const cui_tree_node *current = tree_order_nodes[tree_order_active];
    bool batch =
        tree_order_multiple && cui_tree_selection_contains(&tree_order_selection, target.source);
    bool moving[TREE_ORDER_COUNT];
    cui_tree_node files[TREE_ORDER_COUNT];
    size_t count = 0;
    for (size_t i = 0; i < TREE_ORDER_COUNT; ++i) {
        moving[i] = batch ? cui_tree_selection_contains(&tree_order_selection, current[i].key)
                          : i == source;
        if (moving[i])
            files[count++] = current[i];
    }
    if (moving[anchor])
        return false;
    unsigned next = 1 - tree_order_active;
    cui_tree_node *updated = tree_order_nodes[next];
    size_t written = 0, insert = anchor + (target.placement == CUI_TREE_DROP_AFTER);
    for (size_t i = 0; i <= TREE_ORDER_COUNT; ++i) {
        if (i == insert) {
            memcpy(updated + written, files, count * sizeof(*files));
            written += count;
        }
        if (i < TREE_ORDER_COUNT && !moving[i])
            updated[written++] = current[i];
    }
    if (cui_tree_rebuild(tree_order_model, updated, tree_order_expanded[next], written) !=
        CUI_TREE_OK)
        return false;
    tree_order_active = next;
    return true;
}

static cui_tree_drop_target gallery_tree_order(const cui_theme *theme, float width, bool disabled) {
    cui_label(ui, theme, cui_string("Drag a file to reorder it. Hold near an edge to scroll."));
    cui_checkbox(ui, cui_id_from(ui, "reorder-multiple"), theme,
                 cui_string("Select multiple files"), &tree_order_multiple, disabled);
    cui_id id = cui_id_from(ui, "reorder-tree");
    cui_tree_options options = {
        .width = width, .height = 128, .row_height = 32, .disabled = disabled};
    cui_tree_presentation presentation = {.content = gallery_tree_file, .user = tree_order_model};
    cui_tree_drop_options drop = {.state = &tree_order_drag, .touch = true};
    if (tree_order_multiple) {
        cui_tree_multi_drop_result result = cui_tree_present_multi_with_drop(
            ui, id, theme, tree_order_model, &tree_order_view, &tree_order_selection, options,
            presentation, (cui_tree_multi_handler){0}, drop);
        cui_id anchor = 0;
        const cui_tree_node *rows = tree_order_nodes[tree_order_active];
        for (size_t i = TREE_ORDER_COUNT; i > 0; --i)
            if (!cui_tree_selection_contains(&tree_order_selection, rows[i - 1].key)) {
                anchor = rows[i - 1].key;
                break;
            }
        if (cui_button(ui, cui_id_from(ui, "reorder-to-end"), theme,
                       cui_string("Move selection to end"),
                       disabled || !anchor || !tree_order_selection.count))
            return (cui_tree_drop_target){tree_order_keys[0], anchor, CUI_TREE_DROP_AFTER};
        return result.drop_count ? result.last_drop.target : (cui_tree_drop_target){0};
    }
    cui_tree_drop_result result = cui_tree_present_with_drop(
        ui, id, theme, tree_order_model, &tree_order_view, &tree_order_selected, options,
        presentation, (cui_tree_interaction_handler){0}, drop);
    size_t selected = 0;
    bool has_selection = cui_tree_node_index(tree_order_model, tree_order_selected, &selected);
    bool up = cui_button(ui, cui_id_from(ui, "reorder-up"), theme, cui_string("Move up"),
                         disabled || !has_selection || selected == 0);
    bool down = cui_button(ui, cui_id_from(ui, "reorder-down"), theme, cui_string("Move down"),
                           disabled || !has_selection || selected + 1 == TREE_ORDER_COUNT);
    if (up || down) {
        const cui_tree_node *rows = tree_order_nodes[tree_order_active];
        return (cui_tree_drop_target){tree_order_selected,
                                      rows[up ? selected - 1 : selected + 1].key,
                                      up ? CUI_TREE_DROP_BEFORE : CUI_TREE_DROP_AFTER};
    }
    return result.drop_count ? result.last_drop.target : (cui_tree_drop_target){0};
}

#ifdef CUI_GALLERY_SHAPED_TEXT
static cui_font *gallery_font;
static cui_canvas_text_tile gallery_text_tile;
static unsigned gallery_style_weights[2][2];

static bool gallery_set_font_style(cui_font *regular, cui_font *face, cui_text_weight weight,
                                   bool italic, bool mono) {
    cui_text_style style = {.weight = weight, .italic = italic};
    if (!mono)
        return face == regular || cui_font_set_style(regular, style, face);
    if (!cui_font_set_style(
            regular, (cui_text_style){.weight = weight, .italic = italic, .monospace = true}, face))
        return false;
    /* The gallery uses IDs 3 and 5 for generic and bundled monospace. */
    style.family = 3;
    if (!cui_font_set_style(regular, style, face))
        return false;
    style.family = 5;
    return cui_font_set_style(regular, style, face);
}

/* Install the whole font set before creating the context. The browser owns
 * immutable file buffers and each supported weight has its own face. */
int gallery_install_fonts(const void *regular_bytes, size_t regular_size, const void *mono_bytes,
                          size_t mono_size, const void *arabic_bytes, size_t arabic_size,
                          const void *italic_bytes, size_t italic_size,
                          const void *mono_italic_bytes, size_t mono_italic_size) {
    const size_t face_limit = 4u * 1024 * 1024;
    const void *data[2][2] = {{regular_bytes, italic_bytes}, {mono_bytes, mono_italic_bytes}};
    const size_t sizes[2][2] = {{regular_size, italic_size}, {mono_size, mono_italic_size}};
    if (gallery_font || ui || regular_size > face_limit || mono_size > face_limit ||
        arabic_size > face_limit || italic_size > face_limit || mono_italic_size > face_limit)
        return 0;
    cui_font *faces[2][2][CUI_TEXT_WEIGHT_COUNT] = {0};
    cui_font *arabic = cui_font_open_memory(arabic_bytes, arabic_size);
    cui_font *regular = cui_font_open_memory(regular_bytes, regular_size);
    faces[0][0][0] = regular;
    if (!regular || !arabic || !cui_font_set_fallbacks(regular, &arabic, 1) ||
        !cui_font_set_missing_glyph_policy(regular, CUI_FONT_MISSING_GLYPH_PLACEHOLDER))
        goto fail;
    unsigned weights[2][2] = {0};
    for (size_t mono = 0; mono < 2; ++mono) {
        for (size_t italic = 0; italic < 2; ++italic) {
            if (italic && !sizes[mono][italic])
                continue;
            cui_font **styles = faces[mono][italic];
            if (!styles[0])
                styles[0] = cui_font_open_memory(data[mono][italic], sizes[mono][italic]);
            if (!styles[0])
                goto fail;
            for (cui_text_weight weight = CUI_TEXT_WEIGHT_NORMAL; weight < CUI_TEXT_WEIGHT_COUNT;
                 ++weight) {
                if (weight != CUI_TEXT_WEIGHT_NORMAL) {
                    const cui_font_axis axis = {CUI_FONT_AXIS_TAG('w', 'g', 'h', 't'),
                                                (float)cui_text_weight_number(weight)};
                    styles[weight] = cui_font_open_memory_with_axes(data[mono][italic],
                                                                    sizes[mono][italic], &axis, 1);
                }
                if (!styles[weight])
                    continue;
                if (!gallery_set_font_style(regular, styles[weight], weight, italic != 0,
                                            mono != 0))
                    goto fail;
                weights[mono][italic] |= 1u << weight;
            }
        }
    }
    memcpy(gallery_style_weights, weights, sizeof weights);
    gallery_font = regular;
    return 1;

fail:
    for (size_t mono = 0; mono < 2; ++mono)
        for (size_t italic = 0; italic < 2; ++italic)
            for (size_t weight = 0; weight < CUI_TEXT_WEIGHT_COUNT; ++weight)
                cui_font_close(faces[mono][italic][weight]);
    cui_font_close(arabic);
    return 0;
}

unsigned gallery_font_weights(unsigned family, int italic) {
    return gallery_style_weights[family == 3][italic != 0];
}
#else
static cui_size measure(void *user, cui_str text, float size) {
    (void)user;
    return (cui_size){host_measure(text.data, text.length, size), size * 1.25f};
}
static cui_size measure_styled(void *user, cui_str text, float size, cui_text_style style) {
    (void)user;
    return (cui_size){host_measure_styled(text.data, text.length, size, style.weight, style.italic,
                                          style.monospace, style.family),
                      size * 1.25f};
}
static bool measure_font_metrics(void *user, float size, cui_text_style style,
                                 cui_font_metrics *out) {
    (void)user;
    float metrics[3];
    if (!host_font_metrics(size, style.weight, style.italic, style.monospace, style.family,
                           metrics))
        return false;
    *out = (cui_font_metrics){metrics[0], metrics[1], metrics[2]};
    return true;
}
static bool measure_line_baseline(void *user, cui_str text, float size, float line_height,
                                  cui_text_style style, float *out) {
    (void)text;
    cui_font_metrics metrics;
    if (!measure_font_metrics(user, size, style, &metrics))
        return false;
    float height = line_height > 0 ? line_height : metrics.line_height;
    *out = (height - metrics.ascent - metrics.descent) * .5f + metrics.ascent;
    return true;
}
#endif
int gallery_font_metrics(float size, int weight, int italic, int monospace, float *out) {
    if (!out)
        return 0;
    cui_font_metrics metrics;
    if (!cui_measure_font_metrics(ui, size,
                                  (cui_text_style){.weight = (cui_text_weight)weight,
                                                   .italic = italic != 0,
                                                   .monospace = monospace != 0},
                                  &metrics))
        return 0;
    out[0] = metrics.ascent;
    out[1] = metrics.descent;
    out[2] = metrics.line_height;
    return 1;
}
static void gallery_text_view_link(const cui_text_view_link_event *event, void *user) {
    cui_context *context = user;
    switch (event->metadata.source) {
    case CUI_COMPONENT_EVENT_SOURCE_POINTER:
        text_view_link_feedback =
            event->secondary ? "Secondary link activated" : "Link activated by pointer";
        break;
    case CUI_COMPONENT_EVENT_SOURCE_KEYBOARD:
        text_view_link_feedback = "Link activated by keyboard";
        break;
    case CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY:
        text_view_link_feedback = "Link activated by accessibility";
        break;
    default:
        text_view_link_feedback = "Link activated";
        break;
    }
    ++text_view_links;
    cui_invalidate(context);
}
void gallery_text_view_options(int sample, int scrollable, int fade, int reading_type,
                               uint32_t code_family) {
    if (sample < 0 || sample > GALLERY_TEXT_VIEW_BILINGUAL)
        sample = CUI_TEXT_VIEW_MARKDOWN;
    if (sample != text_view_sample) {
        text_view_sample = sample;
        text_view_link_feedback = "Activate a link.";
        gallery_text_view_load();
    }
    text_view_scrollable = scrollable != 0;
    text_view_fade = fade != 0;
    text_view_reading_type = reading_type != 0;
    text_view_code_family = code_family;
    redraw = true;
}
void gallery_text_view_motion(float duration, float stagger, int easing) {
    cui_text_view_motion motion = {
        .duration = duration, .stagger = stagger, .easing = (cui_text_view_fade_easing)easing};
    if (cui_text_view_set_motion(&text_view_state, motion))
        text_view_motion = motion;
}
float gallery_text_view_motion_stat(int field) {
    if (field == 0)
        return text_view_state.fade_duration;
    if (field == 1)
        return text_view_state.fade_stagger;
    if (field == 2)
        return (float)text_view_state.fade_easing;
    return cui_text_view_stream_opacity(
        &text_view_state, text_view_state.text_length ? text_view_state.text_length - 1 : 0);
}
int gallery_text_view_stats(int field) {
    return field == 0   ? (int)text_view_state.text_length
           : field == 1 ? (int)text_view_state.block_count
           : field == 2 ? (int)text_view_state.cursor
           : field == 3 ? (int)text_view_state.anchor
           : field == 4 ? text_view_links
           : field == 5 ? (int)text_view_error
           : field == 6 ? (int)text_view_state.scroll.y
           : field == 8
               ? (text_view_scroll_anchor.valid ? (int)text_view_scroll_anchor.rendered_byte : -1)
               : (int)text_view_state.highlight_count;
}
static bool gallery_text_view_image(cui_str uri, cui_bitmap *out, void *user) {
    (void)user;
    static const char asset[] = "lake";
    if (uri.length != sizeof asset - 1 || memcmp(uri.data, asset, sizeof asset - 1))
        return false;
    *out = (cui_bitmap){
        .pixels = gallery_lake_pixels, .width = 256, .height = 144, .stride = 1024, .revision = 1};
    return true;
}
static bool gallery_text_view_load(void) {
    static const char *documents[] = {
        "# Project notes\n\n```c\n"
        "cui_text_view(ui, id, theme, &state, options);\n```\n\n"
        "Review the re**structure**d plan.\n\n"
        "A **bold** idea with *emphasis* and `inline code`. "
        "Read the [CUI guide](https://example.com/cui).\n\n"
        "[Preview the <img src='lake' alt='lake' width='56' height='32'> reference]"
        "(https://example.com/reference).\n\n"
        "1. First task <img src='lake' alt='location preview' width='52' height='44'>\n"
        "2. Second task\n\n"
        "> A portable interface starts with clear content.\n\n"
        "| Stage | Owner |\n| --- | --- |\n| Design | Ada |\n| Test | Lin |\n",
        "<h1>Project notes</h1><p>A <strong>bold</strong> idea with <em>emphasis</em> "
        "and <code>inline code</code>. Read the <a href=\"https://example.com/cui\">CUI "
        "guide</a>.</p>"
        "<p><a href='https://example.com/reference'>Preview the "
        "<img src='lake' alt='lake' width='56' height='32'> reference</a>.</p>"
        "<ul><li>First task</li><li>Second task</li></ul>",
        "Project notes\nA bold idea with emphasis and inline code.\n"
        "First task\u2028Second task\u2029Final task",
        u8"# Studio handoff\n\n"
        u8"\u0633\u0644\u0627\u0645 **12-34**\n\n"
        u8"\u0645\u0631\u0627\u062C\u0639\u0629 CUI release notes and workspace settings.\n\n"
        "Read the [handoff guide](https://example.com/cui) before opening the draft.\n\n"
        "Use `cui_text_view` to show this document in your app.\n\n"
        "> Keep the source text and the displayed selection together.\n\n"
        "1. Check the release numbers\n"
        "2. Open the handoff notes\n"};
    const cui_text_view_format format = text_view_sample == GALLERY_TEXT_VIEW_BILINGUAL
                                            ? CUI_TEXT_VIEW_MARKDOWN
                                            : (cui_text_view_format)text_view_sample;
    if (!cui_text_view_init(
            &text_view_state,
            (cui_text_view_workspace){.source = text_view_source,
                                      .rendered = text_view_rendered,
                                      .source_capacity = sizeof(text_view_source),
                                      .rendered_capacity = sizeof(text_view_rendered),
                                      .mapping = text_view_mapping,
                                      .mapping_capacity = 4096,
                                      .spans = text_view_spans,
                                      .span_capacity = 512,
                                      .blocks = text_view_blocks,
                                      .block_capacity = 256,
                                      .glyphs = text_view_glyphs,
                                      .glyph_capacity = 4096,
                                      .highlights = text_view_highlights,
                                      .highlight_capacity = 32},
            format))
        return false;
    snprintf(text_view_document, sizeof(text_view_document), "%s", documents[text_view_sample]);
    text_view_error = cui_text_view_set_text(&text_view_state, cui_string(text_view_document));
    if (text_view_error != CUI_TEXT_VIEW_OK)
        return false;
    if (text_view_sample == CUI_TEXT_VIEW_MARKDOWN) {
        cui_str rendered = cui_text_view_rendered_text(&text_view_state);
        const char *hit = strstr(rendered.data, "bold");
        if (hit) {
            cui_text_view_highlight highlight = {
                .range = {(size_t)(hit - rendered.data), (size_t)(hit - rendered.data) + 4},
                .background = {230, 190, 70, 90}};
            text_view_error = cui_text_view_set_highlights(&text_view_state, &highlight, 1);
        }
    }
    return text_view_error == CUI_TEXT_VIEW_OK;
}
static unsigned char effect_source[128 * 64 * 4], effect_pixels[128 * 64 * 4];
static float effect_scratch[128 * 64 * 4], effect_angle = 35, effect_opacity = 1;
static unsigned effect_blur;
static uint64_t effect_revision;
static bool effect_dirty = true;
void gallery_effects_options(float angle, float opacity, unsigned blur) {
    if (!isfinite(angle) || !isfinite(opacity) || opacity < 0 || opacity > 1 || blur > 16)
        return;
    if (effect_angle != angle || effect_opacity != opacity || effect_blur != blur) {
        effect_angle = angle;
        effect_opacity = opacity;
        effect_blur = blur;
        effect_dirty = true;
    }
}
float gallery_effect_pixel(unsigned x, unsigned y, unsigned channel) {
    return x < 128 && y < 64 && channel < 4 ? effect_pixels[(y * 128 + x) * 4 + channel] : -1;
}
static void gallery_effect_preview(const cui_theme *theme, float width) {
    if (effect_dirty) {
        const cui_gradient_stop stops[] = {{0, {12, 23, 43, 255}},
                                           {.45f, {29, 49, 77, 255}},
                                           {.55f, {36, 116, 129, 255}},
                                           {1, {62, 103, 112, 255}}};
        cui_effect_buffer source = {effect_source, 128, 64, 128 * 4, sizeof(effect_source)};
        cui_effect_buffer output = {effect_pixels, 128, 64, 128 * 4, sizeof(effect_pixels)};
        if (!cui_effect_linear_gradient(source, stops, 4, effect_angle))
            return;
        for (unsigned y = 20; y < 44; y++)
            for (unsigned x = 50; x < 78; x++) {
                unsigned char *pixel = effect_source + (y * 128 + x) * 4;
                pixel[0] = 235;
                pixel[1] = 244;
                pixel[2] = 245;
                pixel[3] = 255;
            }
        cui_bitmap bitmap = {effect_source, 128, 64, 128 * 4, ++effect_revision};
        if (!cui_effect_blur(bitmap, output, effect_blur, effect_scratch, 128 * 64 * 4))
            return;
        bitmap.pixels = effect_pixels;
        if (!cui_effect_opacity(bitmap, output, effect_opacity))
            return;
        effect_dirty = false;
    }
    cui_label(ui, theme, cui_string("Gradient, image blur and opacity"));
    cui_begin_box(ui, cui_id_from(ui, "effects-row"), (cui_box){.row = true, .gap = 12});
    float panel = fminf(260, (width - 60) * .5f);
    cui_paint_bitmap(
        ui, cui_id_from(ui, "gradient-original"),
        (cui_bitmap_paint){.bitmap = {effect_source, 128, 64, 128 * 4, effect_revision},
                           .opacity = 1},
        (cui_box){.width = panel, .height = 100, .radius = theme->radius_lg});
    cui_paint_bitmap(
        ui, cui_id_from(ui, "gradient-processed"),
        (cui_bitmap_paint){.bitmap = {effect_pixels, 128, 64, 128 * 4, effect_revision},
                           .opacity = 1},
        (cui_box){.width = panel, .height = 100, .radius = theme->radius_lg});
    cui_end_box(ui);
}
static composed_app *gallery_app;
float gallery_app_stat(int field) {
    app_snapshot state = composed_app_snapshot(gallery_app);
    return field == 0   ? state.page
           : field == 1 ? state.plan
           : field == 2 ? state.logged_in
           : field == 3 ? state.saves
           : field == 4 ? state.notifications
                        : state.sync;
}
int gallery_init(void) {
    if (ui)
        return 1;
#ifdef CUI_GALLERY_SHAPED_TEXT
    if (!gallery_font)
        return 0;
#endif
    if (!cui_color_entry_init(&color_entry, (cui_color_entry_value){true, chosen_color}))
        return 0;
    if (cui_color_hsla_entry_init(&color_popup.entry, (cui_color_hsla_value){0}) !=
        CUI_COLOR_HSLA_ENTRY_OK)
        return 0;
    gallery_app = composed_app_create(NULL, NULL);
    if (!gallery_app)
        return 0;
    if (!cui_speech_init(
            &speech_state,
            (cui_speech_workspace){speech_transcript, sizeof(speech_transcript), speech_messages,
                                   sizeof(speech_messages) / sizeof(speech_messages[0]),
                                   speech_queue, sizeof(speech_queue)},
            (cui_speech_recognizer){.available = gallery_speech_available,
                                    .start = gallery_speech_start_recognizer,
                                    .push_audio = gallery_speech_push_audio,
                                    .finish = gallery_speech_finish_recognizer,
                                    .close = gallery_speech_close_recognizer},
            (cui_speech_input){.start = gallery_speech_start_input,
                               .close = gallery_speech_close_input},
            gallery_speech_event, NULL))
        return 0;
    questionnaire_edit =
        cui_edit_create((cui_edit_config){.buffer = questionnaire_input_buffer,
                                          .capacity = sizeof(questionnaire_input_buffer),
                                          .history_bytes = 8192,
                                          .max_history_steps = 32});
    if (!questionnaire_edit)
        return 0;
    questionnaire_items[0] =
        (cui_questionnaire_item){.name = cui_string("goal"),
                                 .label = cui_string("What would you like to do?"),
                                 .description = cui_string("Choose one direction to get started."),
                                 .required = true,
                                 .choices = questionnaire_choices,
                                 .choice_count = 3};
    questionnaire_items[1] = (cui_questionnaire_item){
        .name = cui_string("details"),
        .label = cui_string("Anything else we should know?"),
        .description = cui_string("Add a note or skip this optional question."),
        .input = questionnaire_edit,
        .input_label = cui_string("Your note")};
    if (cui_questionnaire_init(
            &questionnaire_state, questionnaire_items, 2,
            (cui_questionnaire_workspace){.items = questionnaire_runtime,
                                          .item_capacity = 2,
                                          .choices = questionnaire_choice_runtime,
                                          .choice_capacity = 3,
                                          .text = questionnaire_text,
                                          .text_capacity = sizeof(questionnaire_text),
                                          .max_answer_bytes = 120},
            gallery_questionnaire_event, NULL) != CUI_QUESTIONNAIRE_OK)
        return 0;
    chart_state.pixels = chart_pixels;
    chart_state.byte_capacity = sizeof(chart_pixels);
    chart_state.hovered = SIZE_MAX;
    cui_icon_state_init(&icon_state);
    cui_icon_state_init(&badge_artwork);
    badge_inbox_example = badge_inbox_defaults();
    if (!cui_icon_set_data(
            &badge_artwork,
            cui_string("<svg viewBox=\"0 0 16 16\"><path d=\"M2 2h5v5h7v7H2z\"/></svg>")))
        return 0;
    toolbar_query = cui_edit_create((cui_edit_config){.buffer = toolbar_query_buffer,
                                                      .capacity = sizeof(toolbar_query_buffer)});
    if (!toolbar_query)
        return 0;
    if (!cui_resizable_state_init(&resizable_state, resizable_slots, 2) ||
        !cui_resizable_state_init(&resizable_inner_state, resizable_inner_slots, 2))
        return 0;
    if (!cui_sidebar_state_init(&sidebar_state, sidebar_cache, 2) ||
        !cui_textarea_state_init(&textarea_state, textarea_lines, 256))
        return 0;
    textarea_edit = cui_edit_create((cui_edit_config){.buffer = textarea_buffer,
                                                      .capacity = sizeof(textarea_buffer),
                                                      .multiline = true,
                                                      .history_bytes = 32768,
                                                      .max_history_steps = 64});
    if (!textarea_edit)
        return 0;
    editor_edit = cui_edit_create((cui_edit_config){.buffer = editor_buffer,
                                                    .capacity = sizeof(editor_buffer),
                                                    .multiline = true,
                                                    .history_bytes = 32768,
                                                    .max_history_steps = 64});
    editor_query = cui_edit_create(
        (cui_edit_config){.buffer = editor_query_buffer, .capacity = sizeof(editor_query_buffer)});
    editor_replacement = cui_edit_create((cui_edit_config){
        .buffer = editor_replacement_buffer, .capacity = sizeof editor_replacement_buffer});
    if (!editor_edit || !editor_query || !editor_replacement ||
        cui_edit_attach_selections(editor_edit, editor_selections, 8, editor_selection_history,
                                   65) != CUI_EDIT_OK ||
        !cui_editor_state_init(&editor_state, editor_edit, editor_lines, 512) ||
        !cui_editor_multicursor_init(&editor_state, editor_cursor_anchors, 8) ||
        !cui_editor_search_init(&editor_search, editor_query) ||
        !cui_editor_matcher_init(&editor_matcher, editor_matches, 512) ||
        !cui_editor_search_enable_replace(&editor_search, &editor_matcher, editor_replacement,
                                          editor_replace_scratch, sizeof editor_replace_scratch))
        return 0;
    if (!cui_editor_set_folds(&editor_state, editor_folds, 1))
        return 0;
    ui = cui_create((cui_config){.width = 720,
                                 .height = 300,
                                 .max_elements = 512,
                                 .max_commands = 2048,
                                 .frame_bytes = 65536,
#ifdef CUI_GALLERY_SHAPED_TEXT
                                 .measure_user = gallery_font,
                                 .measure = cui_font_measure,
                                 .measure_styled = cui_font_measure_styled,
                                 .font_metrics = cui_font_get_metrics,
                                 .text_geometry = cui_font_text_geometry,
                                 .text_geometry_line = cui_font_text_geometry_line,
                                 .text_capabilities = cui_font_text_capabilities()
#else
                                 .measure = measure,
                                 .measure_styled = measure_styled,
                                 .font_metrics = measure_font_metrics
#endif
    });
    if (ui) {
#ifdef CUI_GALLERY_SHAPED_TEXT
        cui_set_text_line_baseline_provider(ui, cui_font_text_line_baseline);
#else
        cui_set_text_line_baseline_provider(ui, measure_line_baseline);
#endif
        (void)cui_set_edit_clipboard(ui, &gallery_edit_clipboard);
        (void)cui_set_text_input_value_capacity_v1(ui, 4096);
    }
    edit = cui_edit_create((cui_edit_config){.buffer = input_buffer,
                                             .capacity = sizeof(input_buffer),
                                             .history_bytes = 8192,
                                             .max_history_steps = 64});
    password_edit = cui_edit_create((cui_edit_config){.buffer = password_buffer,
                                                      .capacity = sizeof(password_buffer),
                                                      .history_bytes = 8192,
                                                      .max_history_steps = 64});
    form_name_edit = cui_edit_create((cui_edit_config){.buffer = form_name_buffer,
                                                       .capacity = sizeof(form_name_buffer),
                                                       .history_bytes = 2048,
                                                       .max_history_steps = 16});
    form_email_edit = cui_edit_create((cui_edit_config){.buffer = form_email_buffer,
                                                        .capacity = sizeof(form_email_buffer),
                                                        .history_bytes = 2048,
                                                        .max_history_steps = 16});
    cui_notification_settings notification_settings = cui_notification_settings_default();
    notification_settings.shadow_policy = CUI_NOTIFICATION_SHADOW_SOURCE;
    notification_settings.width = 330;
    notification_settings.margin_top = 164;
    notification_settings.max_visible = 4;
    if (!cui_notification_init(&notification_state, notification_entries, 8, notification_settings,
                               (cui_notification_host){0}))
        return 0;
    conversation = cui_message_scroller_create((cui_message_scroller_config){256, 80, 96});
    if (!conversation)
        return 0;
    for (unsigned i = 0; i < conversation_count; i++)
        conversation_ids[i] = i + 1;
    conversation_labels();
    if (cui_otp_init(&otp_state, otp_buffer, sizeof(otp_buffer), 6) != CUI_EDIT_OK)
        return 0;
    group_edit = cui_edit_create((cui_edit_config){.buffer = group_buffer,
                                                   .capacity = sizeof(group_buffer),
                                                   .history_bytes = 2048,
                                                   .max_history_steps = 16});
    virtual_list = cui_virtual_create((cui_virtual_config){100000, 24});
    uint64_t *keys = malloc(100000 * sizeof(*keys));
    if (!keys || !virtual_list)
        return 0;
    for (size_t i = 0; i < 100000; i++)
        keys[i] = i + 1;
    cui_virtual_result rebuilt = cui_virtual_rebuild(virtual_list, keys, NULL, 100000);
    virtual_horizontal = cui_virtual_create((cui_virtual_config){100, 140});
    virtual_inbox = cui_virtual_create((cui_virtual_config){VIRTUAL_INBOX_CAPACITY, 62});
    double inbox_heights[VIRTUAL_INBOX_INITIAL];
    for (size_t i = 0; i < VIRTUAL_INBOX_INITIAL; ++i)
        inbox_heights[i] = (double)(46 + (i % 3) * 16);
    if (!virtual_horizontal || !virtual_inbox ||
        cui_virtual_rebuild(virtual_horizontal, keys, NULL, 100) != CUI_VIRTUAL_OK ||
        cui_virtual_rebuild(virtual_inbox, keys, inbox_heights, VIRTUAL_INBOX_INITIAL) !=
            CUI_VIRTUAL_OK) {
        free(keys);
        return 0;
    }
    free(keys);
    dock_view = cui_dock_view_create(15, 16);
    dock = cui_dock_create_nary((cui_dock_config){.node_capacity = 15, .panel_capacity = 16});
    if (dock) {
        cui_dock_insert(dock, cui_dock_root(dock), 1, 0);
        cui_dock_insert(dock, cui_dock_root(dock), 2, 1);
    }
    dock_workspace = cui_dock_workspace_create();
    if (!dock_workspace)
        return 0;
    for (int i = 0; i < 3; i++) {
        dock_edges[i] =
            cui_dock_create_nary((cui_dock_config){.node_capacity = 15, .panel_capacity = 16});
        dock_edge_views[i] = cui_dock_view_create(15, 16);
        if (!dock_edges[i] || !dock_edge_views[i] ||
            cui_dock_insert(dock_edges[i], cui_dock_root(dock_edges[i]), (uint64_t)i + 10, 0) !=
                CUI_DOCK_OK ||
            !cui_dock_workspace_set_edge(dock_workspace, (cui_dock_region)(i + 1), false,
                                         i == 2 ? 100 : 160))
            return 0;
    }
    table = cui_table_create(TABLE_MAX_ROWS);
    table_window.model = cui_table_create(TABLE_WINDOW_ROWS);
    table_state.selection = table_selection;
    table_state.selection_capacity = 64;
    for (size_t i = 0; i < TABLE_MAX_ROWS; i++) {
        snprintf(table_names[i], sizeof(table_names[i]), "File %04zu", i + 1);
        snprintf(table_sizes[i], sizeof(table_sizes[i]), "%zu KB", i + 1);
    }
    for (size_t i = 0; i < TABLE_INITIAL_ROWS; i++)
        table_rows[i] = table_file_row(i);
    const char *column_names[] = {"Name", "Status", "Size"};
    for (size_t i = 0; i < 3; i++)
        table_columns[i] = (cui_table_column){.key = 101 + i,
                                              .label = cui_string(column_names[i]),
                                              .width = 150,
                                              .minimum = 80,
                                              .maximum = 300,
                                              .sortable = true,
                                              .resizable = true,
                                              .movable = true};
    if (!table || !table_window.model ||
        cui_table_bind(table, table_rows, TABLE_INITIAL_ROWS, table_columns, 3) != CUI_TABLE_OK)
        return 0;
    size_t tree_count = sizeof tree_nodes / sizeof *tree_nodes;
    tree = cui_tree_create(tree_count);
    tree_filter_edit = cui_edit_create((cui_edit_config){.buffer = tree_filter_buffer,
                                                         .capacity = sizeof tree_filter_buffer,
                                                         .history_bytes = 1024,
                                                         .max_history_steps = 16});
    if (!tree || !tree_filter_edit ||
        !cui_tree_selection_init(&tree_selection, tree_selection_keys, tree_count) ||
        cui_tree_rebuild_branches(tree, tree_nodes, tree_expanded, tree_unloaded,
                                  TREE_INITIAL_NODES) != CUI_TREE_OK)
        return 0;
    tree_order_model = cui_tree_create(TREE_ORDER_COUNT);
    memcpy(tree_order_nodes[0], tree_order_initial, sizeof tree_order_initial);
    if (!tree_order_model ||
        !cui_tree_selection_init(&tree_order_selection, tree_order_keys, TREE_ORDER_COUNT) ||
        cui_tree_rebuild(tree_order_model, tree_order_nodes[0], tree_order_expanded[0],
                         TREE_ORDER_COUNT) != CUI_TREE_OK)
        return 0;
    number_state.edit = cui_edit_create((cui_edit_config){.buffer = number_buffer,
                                                          .capacity = sizeof(number_buffer),
                                                          .history_bytes = 2048,
                                                          .max_history_steps = 16});
    cui_calendar_init(&calendar, date);
    cui_date_picker_init(&date_picker, cui_id_from(ui, "date-popup"), date);
    cui_date_picker_init(&date_range_picker, cui_id_from(ui, "date-range-popup"),
                         date_range_selection.start);
    cui_date_picker_actions_init(&date_actions, cui_id_from(ui, "date-actions-popup"), date);
    cui_overlay_init(&trap, cui_id_from(ui, "focus-trap"), true);
    cui_choice_popup_init(&select_popup, cui_id_from(ui, "select-popup"));
    query = cui_edit_create((cui_edit_config){.buffer = query_buffer,
                                              .capacity = sizeof(query_buffer),
                                              .history_bytes = 2048,
                                              .max_history_steps = 16});
    cui_choice_popup_init(&combo_popup, cui_id_from(ui, "combo-popup"));
    cui_choice_popup_init(&menu_popup, cui_id_from(ui, "menu-popup"));
    cui_menu_tree_init(&menu_tree, cui_id_from(ui, "nested-menu-popup"));
    cui_menu_tree_init(&context_menu, cui_id_from(ui, "context-menu-popup"));
    cui_surface_init(&dialog_surface, cui_id_from(ui, "dialog-surface"), CUI_SURFACE_DIALOG);
    cui_surface_init(&card_dialog, cui_id_from(ui, "profile-workspace"), CUI_SURFACE_DIALOG);
    cui_surface_init(&nested_surface, cui_id_from(ui, "nested-surface"), CUI_SURFACE_DIALOG);
    cui_surface_init(&alert_dialog_surface, cui_id_from(ui, "alert-dialog-surface"),
                     CUI_SURFACE_ALERT);
    if (!cui_dialog_layout_init_v1(&dialog_layout, &dialog_surface) ||
        !cui_dialog_layout_init_v1(&alert_dialog_layout, &alert_dialog_surface) ||
        !cui_dialog_layout_init_v1(&nested_dialog_layout, &nested_surface))
        return 0;
    cui_surface_init(&sheet_surface, cui_id_from(ui, "sheet-surface"), CUI_SURFACE_SHEET);
    cui_surface_init(&popover_surface, cui_id_from(ui, "popover-surface"), CUI_SURFACE_POPOVER);
    if (!cui_carousel_state_init(&carousel_state, carousel_geometry, 4, 4))
        return 0;
    carousel_state.on_change = gallery_carousel_changed;
    settings_search_edit = cui_edit_create((cui_edit_config){
        .buffer = settings_search_buffer, .capacity = sizeof(settings_search_buffer)});
    settings_name_edit = cui_edit_create((cui_edit_config){
        .buffer = settings_name_buffer, .capacity = sizeof(settings_name_buffer)});
    settings_number_state.edit = cui_edit_create((cui_edit_config){
        .buffer = settings_number_buffer, .capacity = sizeof(settings_number_buffer)});
    settings_email_description_ready = settings_alert_description_init(&settings_email_description);
    if (!settings_search_edit || !settings_name_edit || !settings_number_state.edit ||
        !cui_settings_state_init(&settings_state, settings_pages_state, 2, settings_search_edit))
        return 0;
    cui_edit *workspace_search = cui_edit_create((cui_edit_config){
        .buffer = settings_workspace_search, .capacity = sizeof(settings_workspace_search)});
    settings_workspace_viewport = cui_settings_virtual_create(
        (cui_settings_virtual_config){.page_capacity = 1,
                                      .groups_per_page = SETTINGS_WORKSPACE_COUNT,
                                      .estimated_group_height = 96,
                                      .overscan = 2});
    if (!workspace_search || !settings_workspace_viewport ||
        !cui_settings_state_init(&settings_workspace_state, &settings_workspace_page_state, 1,
                                 workspace_search))
        return 0;
    settings_workspace_pages_init(&settings_workspace_model);
    settings_mode = cui_id_from(ui, "settings-standard");
    if (!cui_settings_dropdown_init(&settings_mode_menu, cui_id_from(ui, "settings-mode-popup"),
                                    settings_mode_entries, settings_mode_checks, 3))
        return 0;
    command_query = cui_edit_create((cui_edit_config){.buffer = command_query_buffer,
                                                      .capacity = sizeof(command_query_buffer),
                                                      .history_bytes = 4096,
                                                      .max_history_steps = 8});
    if (!command_query || !cui_command_init(&command_state, command_rows, 32, command_query))
        return 0;
    cui_surface_init(&command_surface, cui_id_from(ui, "command-dialog"), CUI_SURFACE_DIALOG);
    if (!cui_root_registry_init(&root_registry, root_plugin_entries, 1) ||
        !cui_root_register(&root_registry, (cui_root_plugin){.key = 1,
                                                             .build = gallery_root_plugin_build,
                                                             .prepare = gallery_root_plugin_prepare,
                                                             .style = gallery_root_plugin_style,
                                                             .overlay = gallery_root_plugin_overlay,
                                                             .registration_user = &root_counts}) ||
        !cui_root_init(&root_view, root_plugin_instances, 1, &root_registry, NULL))
        return 0;
    cui_surface_init(&root_dialog_surface, cui_id_from(ui, "root-dialog"), CUI_SURFACE_DIALOG);
    if (!cui_dialog_layout_init_v1(&root_dialog_layout, &root_dialog_surface))
        return 0;
    cui_surface_init(&root_sheet_surface, cui_id_from(ui, "root-sheet"), CUI_SURFACE_SHEET);
    cui_surface_init(&root_activity_surface, cui_id_from(ui, "root-activity"), CUI_SURFACE_SHEET);
    cui_notification_settings root_notice_settings = cui_notification_settings_default();
    root_notice_settings.shadow_policy = CUI_NOTIFICATION_SHADOW_SOURCE;
    root_notice_settings.width = 280;
    root_notice_settings.max_visible = 2;
    if (!cui_notification_init(&root_notices, root_notice_entries, 4, root_notice_settings,
                               (cui_notification_host){0}) ||
        !cui_root_bind_facilities(&root_view, root_dialog_slots, 2, &root_notices))
        return 0;
    if (!gallery_text_view_load())
        return 0;
    bool initialized = ui && edit && password_edit && group_edit && form_name_edit &&
                       form_email_edit && dock && dock_view && query && number_state.edit &&
                       rebuilt == CUI_VIRTUAL_OK;
    if (initialized)
        gallery_input_regex_init();
    return initialized;
}
static int gallery_last_key_down, gallery_last_key_up;
static unsigned gallery_last_pointer_down_clicks, gallery_last_pointer_up_clicks;
static unsigned gallery_pointer_down_count, gallery_pointer_up_count;
static unsigned gallery_key_down_count, gallery_key_up_count;
static int gallery_last_composing, gallery_last_prefer_character;
void gallery_keyboard_event(int type, int key, unsigned mods, int repeat, int composing,
                            int prefer_character) {
    gallery_last_composing = composing != 0;
    gallery_last_prefer_character = prefer_character != 0;
    if (type == CUI_EVENT_KEY_DOWN) {
        gallery_last_key_down = key;
        gallery_key_down_count++;
    } else if (type == CUI_EVENT_KEY_UP) {
        gallery_last_key_up = key;
        gallery_key_up_count++;
    }
    if (ui)
        cui_queue_event(ui, (cui_event){.type = (cui_event_type)type,
                                        .key = (cui_key)key,
                                        .modifiers = mods,
                                        .repeat = repeat != 0,
                                        .ime_composing = composing != 0,
                                        .prefer_character_input = prefer_character != 0});
}
int gallery_key_identity(int character) {
    return character >= 0 && character <= 127 ? (int)cui_key_from_character((char)character) : 0;
}
int gallery_key_character(int key) {
    return (int)cui_key_character((cui_key)key);
}
int gallery_key_stats(int field) {
    return field == 0   ? gallery_last_key_down
           : field == 1 ? gallery_last_key_up
           : field == 2 ? (int)gallery_key_down_count
           : field == 3 ? (int)gallery_key_up_count
           : field == 4 ? gallery_last_composing
                        : gallery_last_prefer_character;
}
int gallery_pointer_stats(int field) {
    return field == 0   ? (int)gallery_last_pointer_down_clicks
           : field == 1 ? (int)gallery_last_pointer_up_clicks
           : field == 2 ? (int)gallery_pointer_down_count
                        : (int)gallery_pointer_up_count;
}
void gallery_event(int type, float x, float y, int key, unsigned mods, int repeat, int button,
                   unsigned click_count) {
    if (type == CUI_EVENT_KEY_DOWN) {
        gallery_last_key_down = key;
        gallery_key_down_count++;
    } else if (type == CUI_EVENT_KEY_UP) {
        gallery_last_key_up = key;
        gallery_key_up_count++;
    } else if (type == CUI_EVENT_POINTER_DOWN) {
        gallery_last_pointer_down_clicks = click_count;
        gallery_pointer_down_count++;
    } else if (type == CUI_EVENT_POINTER_UP) {
        gallery_last_pointer_up_clicks = click_count;
        gallery_pointer_up_count++;
    }
    if (ui)
        cui_queue_event(ui, (cui_event){.type = (cui_event_type)type,
                                        .x = x,
                                        .y = y,
                                        .key = (cui_key)key,
                                        .modifiers = mods,
                                        .repeat = repeat != 0,
                                        .pointer_button = (cui_pointer_button)button,
                                        .click_count = click_count});
}
unsigned gallery_touch_page_cancels(void) {
    return page_touch_cancels;
}
int gallery_touch_page_available(unsigned pointer_id) {
    return cui_touch_page_available(&page_touch_host, pointer_id);
}
void gallery_touch(int type, float x, float y, unsigned pointer_id, int pointer_type) {
    if (type == CUI_EVENT_CANCEL) {
        page_touch_cancels++;
        cui_touch_page_end(&page_touch_host, pointer_id);
    }
    if (type == CUI_EVENT_POINTER_DOWN) {
        gallery_last_pointer_down_clicks = 1;
        gallery_pointer_down_count++;
    } else if (type == CUI_EVENT_POINTER_UP) {
        gallery_last_pointer_up_clicks = 1;
        gallery_pointer_up_count++;
    }
    if (ui)
        cui_queue_event(ui, (cui_event){.type = (cui_event_type)type,
                                        .x = x,
                                        .y = y,
                                        .pointer_id = pointer_id,
                                        .pointer_type = (cui_pointer_type)pointer_type,
                                        .click_count = type == CUI_EVENT_POINTER_DOWN ||
                                                               type == CUI_EVENT_POINTER_UP
                                                           ? 1
                                                           : 0});
}
void gallery_scroll_pixels(float x, float y, float dx, float dy) {
    if (ui)
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                        .x = x,
                                        .y = y,
                                        .dx = dx,
                                        .dy = dy,
                                        .scroll_precise = true});
}
void gallery_scroll(float x, float y, float dx, float dy) {
    if (ui)
        cui_queue_event(ui,
                        (cui_event){.type = CUI_EVENT_SCROLL, .x = x, .y = y, .dx = dx, .dy = dy});
}
void gallery_text(const char *text, size_t length) {
    cui_event event = {.type = CUI_EVENT_TEXT, .text_data = text, .text_length = length};
    if (!text)
        return;
    if (length < sizeof(event.text))
        memcpy(event.text, text, length);
    cui_queue_event(ui, event);
}
/* UTF-16 host offsets in preedit, translated to public UTF-8 byte offsets. */
static size_t gallery_utf16_byte(const char *text, size_t length, unsigned units) {
    size_t byte = 0;
    while (byte < length && units) {
        unsigned char lead = (unsigned char)text[byte];
        size_t width = lead < 0x80 ? 1 : lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;
        unsigned count = width == 4 ? 2 : 1;
        if (units < count || width > length - byte)
            break;
        units -= count;
        byte += width;
    }
    return byte;
}
static cui_id gallery_ime_owner;
static bool gallery_ime_active;
void gallery_composition(int phase, const char *text, size_t length, unsigned anchor,
                         unsigned cursor) {
    if (!ui || phase < 0 || phase > 3 || (!text && length))
        return;
    if (phase == 0 || (phase == 1 && !gallery_ime_active)) {
        gallery_ime_owner = cui_focused(ui);
        gallery_ime_active = true;
    }
    if (phase == 2 && !gallery_ime_active)
        return;
    cui_event event = {.type = (cui_event_type)(CUI_EVENT_COMPOSITION_START + phase),
                       .composition_target = gallery_ime_owner,
                       .text_data = text,
                       .text_length = length,
                       .composition_anchor = gallery_utf16_byte(text, length, anchor),
                       .composition_cursor = gallery_utf16_byte(text, length, cursor)};
    (void)cui_queue_event(ui, event);
    if (phase >= 2) {
        gallery_ime_active = false;
        gallery_ime_owner = 0;
    }
}
/* Finalized portable configuration; preserve all 64 bits across the JS ABI. */
unsigned gallery_text_config(unsigned field) {
    cui_text_input_state state;
    if (!cui_get_text_input_config(ui, &state))
        return 0;
    switch (field) {
    case 0:
        return 1;
    case 1:
        return (unsigned)state.owner;
    case 2:
        return (unsigned)(state.owner >> 32);
    case 3:
        return (unsigned)state.generation;
    case 4:
        return (unsigned)(state.generation >> 32);
    case 5:
        return (unsigned)state.config.type;
    case 6:
        return (unsigned)state.config.purpose;
    case 7:
        return state.multiline;
    default:
        return 0;
    }
}
static uintptr_t gallery_text_snapshot(cui_text_input_value_v1 value, unsigned index) {
    /* A single host call retrieves the wasm32 pointer, length and selection.
     * The last field identifies the read-only semantic owner when requested. */
    static uint32_t fields[5];
    fields[0] = (uint32_t)(uintptr_t)value.value.data;
    fields[1] = (uint32_t)value.value.length;
    fields[2] = (uint32_t)value.anchor;
    fields[3] = (uint32_t)value.cursor;
    fields[4] = index;
    return (uintptr_t)fields;
}
uintptr_t gallery_text_value(void) {
    cui_text_input_value_v1 value;
    return cui_get_text_input_value_v1(ui, &value) ? gallery_text_snapshot(value, 0) : 0;
}
uintptr_t gallery_readonly_text_value(void) {
    cui_text_input_value_v1 value;
    if (!cui_core_get_focused_text(ui, &value))
        return 0;
    for (unsigned i = 0; i < semantic_count; ++i)
        if (semantics[i].role == CUI_ROLE_TEXTBOX && semantics[i].focused &&
            semantics[i].details.readonly &&
            cui_semantic_modal_state_v1(ui, i) != CUI_SEMANTIC_MODAL_BLOCKED)
            return gallery_text_snapshot(value, i);
    return 0;
}
void gallery_composition_bytes(int phase, const char *text, size_t length, unsigned anchor,
                               unsigned cursor, unsigned owner_low, unsigned owner_high) {
    if (!ui || phase < 0 || phase > 3 || (!text && length))
        return;
    cui_id owner = (cui_id)owner_low | ((cui_id)owner_high << 32);
    if (!owner)
        return;
    (void)cui_queue_event(ui,
                          (cui_event){.type = (cui_event_type)(CUI_EVENT_COMPOSITION_START + phase),
                                      .composition_target = owner,
                                      .text_data = text,
                                      .text_length = length,
                                      .composition_anchor = anchor,
                                      .composition_cursor = cursor});
}
/* Phase -1 is a direct browser input event, phases 0 to 3 are composition. */
int gallery_owned_text(int phase, const char *text, size_t length, unsigned anchor, unsigned cursor,
                       uint32_t owner_low, uint32_t owner_high, uint32_t generation_low,
                       uint32_t generation_high) {
    if (!ui || phase < -1 || phase > 3 || (!text && length))
        return 0;
    uint64_t generation = generation_low | ((uint64_t)generation_high << 32);
    return cui_queue_text_input_event_v1(
        ui, generation,
        (cui_event){.type = phase < 0 ? CUI_EVENT_TEXT
                                      : (cui_event_type)(CUI_EVENT_COMPOSITION_START + phase),
                    .composition_target = owner_low | ((cui_id)owner_high << 32),
                    .text_data = text,
                    .text_length = length,
                    .composition_anchor = anchor,
                    .composition_cursor = cursor});
}
static bool gallery_matches_focused_text(const char *expected, size_t length) {
    cui_text_input_value_v1 value;
    return cui_get_text_input_value_v1(ui, &value) && value.value.length == length &&
           (!length || (expected && memcmp(expected, value.value.data, length) == 0));
}
int gallery_owned_selection(const char *expected, size_t length, unsigned anchor, unsigned cursor,
                            uint32_t owner_low, uint32_t owner_high, uint32_t generation_low,
                            uint32_t generation_high) {
    if (!gallery_matches_focused_text(expected, length))
        return 0;
    cui_id owner = owner_low | ((cui_id)owner_high << 32);
    uint64_t generation = generation_low | ((uint64_t)generation_high << 32);
    return cui_queue_text_input_selection_v1(ui, generation, owner, anchor, cursor);
}
int gallery_owned_replace(const char *text, size_t length, cui_id owner, uint64_t generation) {
    return cui_queue_accessibility_text_replace_v1(ui, generation, owner, (cui_str){text, length});
}
int gallery_owned_clipboard(unsigned operation, const char *expected, size_t expected_length,
                            size_t start, size_t end, const char *paste, size_t paste_length,
                            cui_id owner, uint64_t generation) {
    if (!gallery_matches_focused_text(expected, expected_length))
        return 0;
    if (operation == 2 && paste_length)
        return cui_queue_accessibility_text_replace_range_v1(ui, generation, owner, start, end,
                                                             (cui_str){paste, paste_length});
    if (operation > 1)
        return 0;
    const cui_event_type type = operation == 0 ? CUI_EVENT_TEXT_COPY : CUI_EVENT_TEXT_CUT;
    return cui_queue_accessibility_text_clipboard_v1(ui, generation, owner, type, start, end);
}
float gallery_ime_rect(unsigned field) {
    cui_rect rect;
    if (!cui_text_input_rect(ui, &rect))
        return -1;
    return field == 0 ? rect.x : field == 1 ? rect.y : field == 2 ? rect.w : rect.h;
}
void gallery_focus(unsigned index) {
    if (index < semantic_count)
        cui_focus(ui, semantics[index].id);
    else
        cui_focus(ui, 0);
}
int gallery_ordered_time_tab(int reverse) {
    return ui && previous_story == GALLERY_ORDERED_TIME &&
           cui_core_ordered_queue_tab(ui, reverse != 0);
}
int gallery_ordered_time_leave(void) {
    return cui_core_ordered_tab_result(ui) == CUI_ORDERED_TAB_LEAVE;
}
int gallery_accessibility_activate(unsigned index) {
    return index < semantic_count &&
           cui_accessibility_action_supported(ui, semantics[index].id,
                                              CUI_ACCESSIBILITY_ACTIVATE) &&
           cui_queue_accessibility_action(ui, semantics[index].id, CUI_ACCESSIBILITY_ACTIVATE);
}
int gallery_accessibility_focus(unsigned index) {
    return index < semantic_count &&
           cui_accessibility_action_supported(ui, semantics[index].id, CUI_ACCESSIBILITY_FOCUS) &&
           cui_queue_accessibility_action(ui, semantics[index].id, CUI_ACCESSIBILITY_FOCUS);
}
/* HTML range has an implicit Slider role. Keep separators and scrollbars in
 * their own roles, and offer platform value edits only when the reducer does. */
typedef enum {
    GALLERY_RANGE_NONE,
    GALLERY_RANGE_DISABLED,
    GALLERY_RANGE_EDITABLE
} gallery_range_mode;
static gallery_range_mode gallery_accessibility_range(unsigned index) {
    if (index >= semantic_count)
        return GALLERY_RANGE_NONE;
    const cui_semantic *s = &semantics[index];
    if (s->role != CUI_ROLE_SLIDER || !isfinite(s->details.minimum) ||
        !isfinite(s->details.maximum) || !isfinite(s->value) || s->value < s->details.minimum ||
        s->value > s->details.maximum)
        return GALLERY_RANGE_NONE;
    if (cui_accessibility_action_supported(ui, s->id, CUI_ACCESSIBILITY_SET_VALUE))
        return GALLERY_RANGE_EDITABLE;
    /* A managed Sheet can temporarily lose its adjustable viewport. Keep the
     * same DOM identity and report the unavailable range while it is fixed. */
    if (s->disabled || (s->details.controls && s->details.controls == s->details.parent))
        return GALLERY_RANGE_DISABLED;
    return GALLERY_RANGE_NONE;
}
static bool gallery_accessibility_spinbutton(unsigned index) {
    return previous_story == GALLERY_ORDERED_TIME && index < semantic_count &&
           semantics[index].role == CUI_ROLE_SPINBUTTON &&
           cui_accessibility_action_supported(ui, semantics[index].id, CUI_ACCESSIBILITY_SET_VALUE);
}
int gallery_accessibility_set_value(unsigned index, cui_id expected, double value) {
    if (index >= semantic_count || semantics[index].id != expected || !isfinite(value) ||
        (gallery_accessibility_range(index) != GALLERY_RANGE_EDITABLE &&
         !gallery_accessibility_spinbutton(index)))
        return 0;
    const cui_accessibility_set_value_v1 request = {.version = CUI_ACCESSIBILITY_NUMERIC_INPUT_V1,
                                                    .value = value};
    return cui_queue_accessibility_set_value_v1(ui, expected, sizeof(request), &request);
}
/* Browser host owns decoding. This fixed staging area is borrowed only during
 * the synchronous Canvas draw-list consumption; JS never writes during render. */
static unsigned char video_pixels[320 * 180 * 4];
static cui_video_view video_view;
static cui_video_controls_state video_controls;
static cui_video_audio_view video_audio;
static cui_video_audio_state video_audio_state;
static cui_video_request video_requests[32];
static unsigned video_request_count, video_session, video_epoch, video_revision;
static bool video_frame_valid, video_request_overflow;
static double video_timestamp;
static void video_request(void *user, const cui_video_request *request) {
    (void)user;
    if (video_request_count < 32)
        video_requests[video_request_count++] = *request;
    else
        video_request_overflow = true;
}
void gallery_video_session(unsigned session) {
    video_session = session;
    video_epoch = 1;
    video_revision = 0;
    video_frame_valid = false;
    video_request_count = 0;
    video_request_overflow = false;
    memset(&video_controls, 0, sizeof video_controls);
    memset(&video_view, 0, sizeof video_view);
    video_audio = (cui_video_audio_view){0};
    video_audio_state = (cui_video_audio_state){0};
    (void)cui_video_init(&video_view.timeline, (cui_video_config){.loop = true});
    video_view.source_id = session;
    video_view.status = CUI_VIDEO_LOADING;
}
void gallery_video_sync(unsigned session, unsigned epoch, double position, double duration,
                        double rate, int playing, int status, unsigned caps, int fullscreen,
                        unsigned audio_caps, int muted, double volume) {
    if (!session || session != video_session || !epoch || epoch < video_epoch ||
        !isfinite(position) || position < 0 || !isfinite(duration) || duration < 0 ||
        !isfinite(rate) || rate <= 0 || status < 0 || status > CUI_VIDEO_FAILED || (caps & ~15u) ||
        (audio_caps & ~3u) || !isfinite(volume) || volume < 0 || volume > 1)
        return;
    if (epoch != video_epoch)
        video_frame_valid = false;
    video_epoch = epoch;
    video_view.timeline = (cui_video){.position = fmin(position, duration),
                                      .duration = duration,
                                      .duration_known = duration > 0,
                                      .seekable = (caps & CUI_VIDEO_CAP_SEEK) != 0,
                                      .rate = rate,
                                      .generation = epoch,
                                      .playing = playing != 0,
                                      .loop = true};
    video_view.capabilities = caps;
    video_view.status = (cui_video_status)status;
    video_view.fullscreen = fullscreen != 0;
    video_audio =
        (cui_video_audio_view){.capabilities = audio_caps, .muted = muted != 0, .volume = volume};
    video_view.status_description =
        status == CUI_VIDEO_LOADING     ? cui_string("Loading browser-decoded sample")
        : status == CUI_VIDEO_BUFFERING ? cui_string("Seeking / buffering")
        : status == CUI_VIDEO_FAILED ? cui_string("Browser media operation failed; see host status")
                                     : (cui_str){0};
}
unsigned char *gallery_video_buffer(unsigned session, unsigned epoch) {
    return session && session == video_session && epoch == video_epoch ? video_pixels : NULL;
}
int gallery_video_commit(unsigned session, unsigned epoch, double timestamp) {
    if (!gallery_video_buffer(session, epoch) || !isfinite(timestamp) || timestamp < 0 ||
        !video_view.timeline.duration_known || timestamp > video_view.timeline.duration ||
        video_revision == UINT32_MAX)
        return 0;
    video_timestamp = timestamp;
    ++video_revision;
    video_frame_valid = true;
    return 1;
}
unsigned gallery_video_request_count(void) {
    return video_request_count;
}
double gallery_video_request(unsigned i, unsigned field) {
    if (i >= video_request_count)
        return -1;
    const cui_video_request *r = &video_requests[i];
    switch (field) {
    case 0:
        return r->kind;
    case 1:
        return r->phase;
    case 2:
        return r->source_id;
    case 3:
        return r->generation;
    case 4:
        return r->kind == CUI_VIDEO_PLAYING || r->kind == CUI_VIDEO_FULLSCREEN ||
                       r->kind == CUI_VIDEO_MUTE
                   ? (double)r->value.enabled
               : r->kind == CUI_VIDEO_RATE   ? r->value.rate
               : r->kind == CUI_VIDEO_VOLUME ? r->value.volume
                                             : r->value.seconds;
    default:
        return -1;
    }
}
unsigned gallery_video_overflow(void) {
    return video_request_overflow;
}
void gallery_video_drain(void) {
    video_request_count = 0;
    video_request_overflow = false;
}

static cui_theme gallery_selected_theme(int theme, bool compact) {
    cui_theme t = theme == 1   ? cui_theme_dark()
                  : theme == 2 ? cui_theme_high_contrast()
                               : cui_theme_light();
    if (gallery_preset_index >= 0)
        cui_theme_preset_get((size_t)gallery_preset_index, &t);
    if (compact) {
        t.font_size *= .875f;
        t.control_height *= .8f;
        t.padding *= .7f;
        t.gap *= .75f;
    }
    return t;
}

static float gallery_number_width(cui_design_size size, float root_font_size) {
    cui_number_metrics metrics;
    if (size == CUI_DESIGN_INHERIT ||
        !cui_number_measure((cui_number_options){.design_size = size}, root_font_size, &metrics))
        return 0;
    /* Leave four font units in the middle for this example's editable quantity. */
    return 2 * (metrics.step_width + metrics.padding_x + 1) + 4 * metrics.font_size;
}

float gallery_field_width(int story, int theme, int compact, int size, int groups) {
    if (size == CUI_DESIGN_INHERIT)
        return 0;
    cui_theme t = gallery_selected_theme(theme, compact != 0);
    if (story == 33)
        return gallery_number_width((cui_design_size)size, t.font_size);
    float width = 0;
    size_t count = groups >= 1 && groups <= 3 ? (size_t)groups : 2;
    return story == 55 && cui_otp_preferred_width(&t, otp_state.length, count,
                                                  (cui_design_size)size, &width)
               ? width
               : 0;
}

int gallery_frame(int story, int theme, int disabled, float width, float height) {
    if (!ui || width < 1 || height < 1)
        return 0;
    /* Keep every possible sample line in the layout viewport, even at 128px
     * on a phone. The host sizes the actual canvas to the final box bounds. */
    if (story == 11) {
        size_t maximum_lines =
            gallery_typography_paragraph() ? strlen(gallery_typography_sample()) : 1;
        height += (float)maximum_lines * gallery_typography_line_height();
    }
    cui_theme t = gallery_selected_theme(theme, compact_density);
    if (design_radius >= CUI_RADIUS_NONE && design_radius <= CUI_RADIUS_FULL)
        t.radius = t.radius_lg = cui_radius((cui_radius_size)design_radius, 1);
    if (design_spacing >= 0)
        t.gap = cui_space(design_spacing);
    if (previous_story != story) {
        if (previous_story == 23) {
            tooltip_state = (cui_hover_state){0};
            tooltip_group = (cui_tooltip_group_state_v1){0};
        }
        if (previous_story == 24)
            gallery_card_reset();
        if (previous_story == 39) {
            cui_clipboard_cancel(&clipboard_button);
            clipboard_tooltip = (cui_hover_state){0};
        }
        if (previous_story == 78)
            (void)cui_speech_cancel(&speech_state);
        if (story == 59)
            shimmer_started = host_seconds;
        cui_overlay_close(ui, &select_popup.overlay);
        cui_overlay_close(ui, &menu_popup.overlay);
        cui_overlay_close(ui, &menu_tree.overlay);
        cui_overlay_close(ui, &context_menu.overlay);
        cui_overlay_close(ui, &combo_popup.overlay);
        cui_overlay_close(ui, &date_picker.overlay);
        cui_overlay_close(ui, &date_range_picker.overlay);
        cui_overlay_close(ui, &date_actions.picker.overlay);
        cui_overlay_close(ui, &date_time_picker.actions.picker.overlay);
        cui_overlay_close(ui, &trap);
        cui_overlay_close(ui, &dialog_surface.overlay);
        cui_overlay_close(ui, &card_dialog.overlay);
        cui_overlay_close(ui, &nested_surface.overlay);
        cui_overlay_close(ui, &alert_dialog_surface.overlay);
        cui_overlay_close(ui, &sheet_surface.overlay);
        cui_overlay_close(ui, &popover_surface.overlay);
        popover_open = false;
        cui_overlay_close(ui, &root_dialog_surface.overlay);
        cui_overlay_close(ui, &root_sheet_surface.overlay);
        cui_overlay_close(ui, &root_activity_surface.overlay);
        root_switch_sheet = false;
        previous_story = story;
    }
    redraw = false;
    next_wake = 0;
    /* The host has synchronously painted the preceding draw list by this call. */
    cui_icon_state_collect(&icon_state);
    cui_icon_state_collect(&badge_artwork);
    if (avatar_custom_placeholder_ready)
        cui_icon_state_collect(&avatar_custom_placeholder);
    t.scrollbar = (cui_scrollbar_style){.visibility = (cui_scrollbar_visibility)scrollbar_policy,
                                        .thickness = scrollbar_policy ? (float)scrollbar_width : 0,
                                        .thumb_radius = (float)scrollbar_radius,
                                        .track_radius = (float)scrollbar_radius,
                                        .no_track = !scrollbar_track,
                                        .idle_seconds = .8f,
                                        .fade_seconds = .2f,
                                        .reduced_motion = reduced_motion};
    if ((story == 81 || story == 82) && video_view.fullscreen)
        t = cui_theme_dark();
    current_theme = t;
    if (story == 80)
        composed_app_set_theme(gallery_app, &t);
    if (tree_order_pending.source) {
        (void)gallery_tree_reorder(tree_order_pending);
        tree_order_pending = (cui_tree_drop_target){0};
    }
    /* Owner synchronization runs before submission and after prior draw consumption. A dirty draft
     * survives picker changes until the owner explicitly replaces it. */
    cui_color selected = color_entry.committed.color;
    bool color_changed = !color_entry.committed.present || selected.r != chosen_color.r ||
                         selected.g != chosen_color.g || selected.b != chosen_color.b ||
                         selected.a != chosen_color.a;
    if (color_entry_restore || (!color_entry.dirty && color_changed)) {
        if (cui_color_entry_sync(&color_entry, (cui_color_entry_value){true, chosen_color},
                                 color_entry_restore) == CUI_COLOR_ENTRY_OK)
            redraw = true;
    }
    color_entry_restore = false;
    /* Apply host preferences before begin resets invalidation and dispatches input.
     * Updating after begin needlessly schedules a second preference-only frame. */
    cui_set_reduced_motion(ui, reduced_motion);
    bool background_frame = ((story >= 0 && story <= 5) || (story == 9 && !progress_shape) ||
                             (story == 74 && command_surface_style)) &&
                            gallery_backgrounds_enabled;
    draw = (cui_draw_list){0};
    draw_v2 = (cui_draw_list_v2){0};
    if (story == GALLERY_ORDERED_TIME) {
        if (!gallery_begin_ordered_time(width, height, disabled != 0))
            return 0;
    } else if (background_frame) {
        if (!cui_begin_frame_v2(ui, width, height, host_frame_dt, &gallery_background_frame))
            return 0;
    } else if (!cui_begin_frame(ui, width, height, host_frame_dt))
        return 0;
    float preview_padding = story == 40 && width < 400 ? 12 : 24;
    if (story != 75 && story != 80)
        cui_begin_box(ui, cui_id_from(ui, "preview"),
                      (cui_box){.width = width,
                                .height = height,
                                .padding = preview_padding,
                                .align_x = ((story == 81 || story == 82) && video_view.fullscreen)
                                               ? CUI_ALIGN_CENTER
                                               : CUI_ALIGN_START,
                                .align_y = ((story == 81 || story == 82) && video_view.fullscreen)
                                               ? CUI_ALIGN_CENTER
                                               : CUI_ALIGN_START,
                                .gap = design_spacing >= 0 ? t.gap : 16,
                                .background = t.background});
    page_touch_host.yielding_viewport = 0;
    cui_choice_item tabs_items[12];
    cui_tabs_reorder_request_v1 tabs_move = {0};
    cui_tree_drop_target tree_drop = {0};
    switch (story) {
    case 81:
    case 82: {
        float chrome_height = width < 316 ? 240 : width < 536 ? 200 : 160;
        float player_width = video_view.fullscreen
                                 ? fmaxf(1, fminf(width - 48, (height - chrome_height) * 320 / 180))
                                 : fmaxf(160, fminf(width - 48, 640));
        cui_video_player_options o = cui_video_player_defaults();
        o.controls = story == 82;
        o.surface.geometry = (cui_image_geometry){
            .width = player_width, .height = player_width * 180 / 320, .fit = CUI_IMAGE_CONTAIN};
        o.surface.description = cui_string("Decoded moving color test sample");
        o.controls_options.width = player_width;
        o.controls_options.visible |= CUI_VIDEO_CONTROL_FULLSCREEN | CUI_VIDEO_CONTROL_RATE;
        o.controls_options.skip_seconds = 2;
        o.controls_options.requested_rate = video_view.timeline.rate == 1 ? 1.5 : 1;
        o.controls_options.disabled = disabled != 0;
        o.controls_options.on_request = video_request;
        cui_video_player_frame frame = {.source_id = video_session,
                                        .frame = {.bitmap = {.pixels = video_pixels,
                                                             .width = 320,
                                                             .height = 180,
                                                             .stride = 320 * 4,
                                                             .revision = video_revision},
                                                  .generation = video_epoch,
                                                  .timestamp = video_timestamp}};
        if (story == 81) {
            if (video_frame_valid)
                (void)cui_video_surface(ui, cui_id_from(ui, "browser-video-surface"),
                                        &video_view.timeline, &frame.frame, o.surface);
            else {
                cui_begin_box(ui, cui_id_from(ui, "browser-video-loading"),
                              (cui_box){.width = player_width, .height = player_width * 180 / 320});
                cui_end_box(ui);
            }
        } else
            (void)cui_video_player_with_audio(
                ui, cui_id_from(ui, "browser-video"), &t, &video_controls, video_view,
                video_frame_valid ? &frame : NULL, o, &video_audio, &video_audio_state);
        break;
    }
    case 80:
        composed_app_scene(ui, gallery_app, width, height);
        break;
    case 64: {
        cui_design_metrics metrics;
        bool scaled = design_size != CUI_DESIGN_INHERIT &&
                      cui_design_measure(design_size, t.font_size / 16, &metrics);
        float font = scaled ? metrics.font_size : t.font_size;
        float padding = scaled                                       ? metrics.padding_x
                        : description_size == CUI_DESCRIPTION_LARGE  ? 12
                        : description_size == CUI_DESCRIPTION_MEDIUM ? 8
                                                                     : 4;
        if (description_plain)
            padding = 0;
        /* Leave room for cell borders and the different advances at a wrap boundary. */
        const float label_need =
            cui_measure_text(ui, cui_string("Created"), font * .875f).width + 2 * padding + 4;
        const float value_need = fmaxf(cui_measure_text(ui, cui_string("October"), font).width,
                                       cui_measure_text(ui, cui_string("Lovelace"), font).width) +
                                 2 * padding;
        float inner_width = fmaxf(width, fmaxf(label_need, value_need) + 50);
        bool pan = inner_width > width + 1;
        cui_id pan_id = cui_id_from(ui, "description-horizontal-preview");
        cui_scroll_options pan_options = {.width = width - 48,
                                          .height = height - 48,
                                          .content_width = inner_width - 48,
                                          .content_height = height - 48,
                                          .horizontal = true,
                                          .wheel_step = 32,
                                          .bar_thickness = 8};
        if (pan && !cui_scrollable_begin(ui, pan_id, &t, &description_preview_scroll, pan_options))
            break;
        cui_description_item items[] = {
            {.id = cui_id_from(ui, "description-owner"),
             .label = cui_string("Owner"),
             .value = cui_string("Ada Lovelace")},
            {.id = cui_id_from(ui, "description-team"),
             .label = cui_string("Team"),
             .value = cui_string("Core UI")},
            {.id = cui_id_from(ui, "description-separator"), .separator = true},
            {.id = cui_id_from(ui, "description-status"),
             .label = cui_string("Status"),
             .value = cui_string("In progress")},
            {.id = cui_id_from(ui, "description-created"),
             .label = cui_string("Created"),
             .value = cui_string("12 October 2026")}};
        cui_description_options options = cui_description_options_default();
        options.columns = (unsigned)description_columns;
        options.vertical = description_vertical != 0;
        options.unbordered = description_plain != 0;
        options.size = (cui_description_size)description_size;
        options.width = inner_width - 48;
        options.name = cui_string("Project details");
        options.design_size = design_size;
        if (options.width > 0) {
            const float horizontal_cell =
                fmaxf(2 * label_need, fminf(2 * value_need, options.label_width + value_need));
            const float inner = options.width - (options.unbordered ? 0 : 2);
            options.vertical |= label_need > options.label_width || horizontal_cell > inner;
            const float cell = options.vertical ? fmaxf(label_need, value_need) : horizontal_cell;
            const unsigned fitting = (unsigned)fmaxf(1, inner / cell);
            if (options.columns > fitting)
                options.columns = fitting;
        }
        cui_description_list(ui, cui_id_from(ui, "description-list"), &t, items, 5, options);
        if (pan)
            cui_scrollable_end(ui, pan_id, &t, &description_preview_scroll, pan_options);
        break;
    }
    case 65: {
        cui_chrome_item left[] = {
            {.id = cui_id_from(ui, "status-branch"), .text = cui_string("main")}};
        cui_chrome_item center[] = {
            {.id = cui_id_from(ui, "status-file"),
             .text = cui_string(chrome_typography ? "Syncing pending workspace changes"
                                                  : "gallery.c")}};
        cui_chrome_item right[] = {
            {.id = cui_id_from(ui, "status-position"), .text = cui_string("Ln 42, Col 8")}};
        cui_box custom = {.width = width - 48,
                          .background = t.status_bar,
                          .border = t.status_bar_border,
                          .border_width = 1,
                          .radius = 8};
        if (chrome_typography) {
            cui_begin_box(ui, 0, (cui_box){.width = width - 48});
            gallery_chrome_text_scope(ui);
        }
        cui_status_bar(ui, cui_id_from(ui, "status-bar"), &t, (cui_chrome_region){left, 1},
                       (cui_chrome_region){center, 1},
                       (cui_chrome_region){right, status_right ? 1u : 0u},
                       (cui_status_bar_options){.width = width - 48,
                                                .name = cui_string("Editor status"),
                                                .style = status_custom ? &custom : NULL});
        if (chrome_typography)
            cui_end_box(ui);
        break;
    }
    case 66: {
        cui_resizable_panel panels[2];
        panels[0] = cui_resizable_panel_default(cui_id_from(ui, "resizable-explorer"));
        panels[1] = cui_resizable_panel_default(cui_id_from(ui, "resizable-editor"));
        panels[0].accessibility_label = cui_string("Explorer panel");
        panels[1].accessibility_label =
            cui_string(resizable_nested ? "Workspace panel" : "Editor panel");
        panels[0].initial_size = resizable_vertical ? 105 : 140;
        panels[0].has_initial_size = true;
        panels[0].minimum = 80;
        panels[0].maximum = 300;
        panels[0].custom_range = true;
        panels[1].minimum = 80;
        /* The flexible editor must fit the responsive container. A fixed 600 px
         * cap plus the explorer cap made wide layouts infeasible and locked both panes. */
        panels[1].maximum = resizable_vertical ? 210 : width - 48;
        panels[1].custom_range = true;
        panels[0].content = resizable_content;
        panels[1].content = resizable_nested ? resizable_workspace : resizable_content;
        panels[0].content_user = (void *)(uintptr_t)0;
        panels[1].content_user = (void *)(uintptr_t)1;
        panels[0].box.background = t.secondary;
        panels[1].box.background = t.background;
        panels[0].box.border = panels[1].box.border = t.border;
        panels[0].box.border_width = panels[1].box.border_width = 1;
        cui_resizable_options options = cui_resizable_options_default();
        options.axis = resizable_vertical ? CUI_RESIZABLE_VERTICAL : CUI_RESIZABLE_HORIZONTAL;
        options.extent = resizable_vertical ? 210 : 0;
        options.cross_size = resizable_vertical ? 0 : resizable_nested ? 300 : 160;
        options.disabled = disabled || resizable_disabled;
        resizable_inner_disabled = options.disabled;
        options.reduced_motion = reduced_motion;
        options.now_seconds = host_seconds;
        cui_begin_box(ui, 0, (cui_box){.width = width - 48, .fixed_width = true});
        cui_resizable_observe(ui, cui_id_from(ui, "resizable-group"), &t, &resizable_state, panels,
                              2, options,
                              (cui_resize_handler){resizable_observed, &resizable_outer_event});
        cui_end_box(ui);
        char sizes[96];
        snprintf(sizes, sizeof sizes, "Pane %s: Explorer %.0f px / Editor %.0f px",
                 resizable_vertical ? "heights" : "widths", resizable_state.slots[0].size,
                 resizable_state.slots[1].size);
        cui_label(ui, &t, cui_string(sizes));
        if (resizable_last_event)
            resizable_observation_label(
                ui, &t, resizable_last_event == &resizable_inner_event ? "Code" : "Explorer",
                resizable_last_event);
        else
            cui_label(ui, &t, cui_string("Drag the divider, or focus it and use the arrow keys."));
        break;
    }
    case 67: {
        const char *names[] = {"check", "bell", "arrow-right"};
        if (icon_loaded != icon_choice) {
            cui_icon_set_name(&icon_state, cui_string(names[icon_choice]), NULL, NULL);
            icon_loaded = icon_choice;
        }
        cui_box icon_style = {.padding = icon_layout == 1   ? 4
                                         : icon_layout == 2 ? 24
                                                            : 0,
                              .max_width = icon_layout == 3 ? 8 : 0};
        bool follow_text = icon_layout == 4;
        cui_icon_options options = {.size =
                                        follow_text ? CUI_ICON_INHERITED : (cui_icon_size)icon_size,
                                    .design_size = follow_text ? 0 : design_size,
                                    .style = &icon_style};
        if (icon_rotate) {
            options.custom_transform = true;
            options.transform = cui_icon_rotation(.785398163f);
        }
        if (icon_color) {
            options.custom_color = true;
            options.color = t.primary;
        }
        if (follow_text) {
            cui_begin_box(ui, cui_id_from(ui, "icon-text-row"),
                          (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = 8});
            cui_set_text_defaults(
                ui, (cui_text_defaults){.font_size = 28, .custom_color = true, .color = t.info});
        }
        cui_icon(ui, cui_id_from(ui, "icon-preview"), &t, &icon_state, options);
        cui_label(ui, &t, cui_string(names[icon_choice]));
        if (follow_text)
            cui_end_box(ui);
        break;
    }
    case 68: {
        toolbar_disabled = disabled != 0;
        size_t event_count = 0;
        const cui_event *events = cui_frame_events(ui, &event_count);
        if (!toolbar_disabled && toolbar_show_input)
            for (size_t i = 0; i < event_count; i++) {
                const cui_event *event = &events[i];
                if (event->type == CUI_EVENT_KEY_DOWN && !event->repeat && !event->ime_composing &&
                    !event->prefer_character_input &&
                    !(event->modifiers & (CUI_MOD_ALT | CUI_MOD_SHIFT)) &&
                    (event->modifiers & (CUI_MOD_CTRL | CUI_MOD_META)) &&
                    event->key == cui_key_from_character('F') && !cui_event_consumed(ui, i)) {
                    cui_consume_event(ui, i);
                    cui_focus(ui, cui_id_from(ui, "toolbar-query"));
                }
            }
        const char *labels[] = {"Save", "Undo", "Bold", "Italic"};
        cui_toolbar_command commands[4];
        for (unsigned i = 0; i < 4; i++)
            commands[i] = (cui_toolbar_command){.id = cui_id_from(ui, labels[i]),
                                                .label = cui_string(labels[i]),
                                                .disabled = toolbar_disabled,
                                                .on_activate = toolbar_activate,
                                                .activate_user = &toolbar_activations[i]};
        cui_toolbar_item items[5];
        size_t count = 0;
        for (unsigned i = 0; i < 2; i++)
            items[count++] =
                (cui_toolbar_item){.id = cui_id_from(ui, i ? "undo-wrap" : "save-wrap"),
                                   .sized = true,
                                   .render = cui_toolbar_command_render,
                                   .user = &commands[i]};
        if (toolbar_grouped) {
            items[count++] =
                (cui_toolbar_item){.render = toolbar_group_render, .user = &commands[2]};
        } else {
            for (unsigned i = 2; i < 4; i++)
                items[count++] =
                    (cui_toolbar_item){.id = cui_id_from(ui, i == 2 ? "bold-wrap" : "italic-wrap"),
                                       .sized = true,
                                       .render = cui_toolbar_command_render,
                                       .user = &commands[i]};
        }
        if (toolbar_show_input)
            items[count++] = (cui_toolbar_item){.render = toolbar_query_render};
        if (toolbar_serif) {
            cui_begin_box(ui, 0, (cui_box){.width = -1});
            cui_set_text_defaults_v2(
                ui,
                (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                                 CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                       .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                                       .line_height = 42});
        }
        cui_toolbar(ui, cui_id_from(ui, "toolbar-preview"), &t, items, count,
                    (cui_toolbar_options){.size = (cui_toolbar_size)toolbar_size,
                                          .design_size = design_size,
                                          .custom_size = 20,
                                          .label = cui_string("Editing toolbar"),
                                          .disabled = disabled != 0});
        if (toolbar_serif)
            cui_end_box(ui);
        cui_str query = cui_edit_get_text(toolbar_query);
        unsigned matches = 0;
        for (unsigned i = 0; i < 3; i++)
            matches += toolbar_contains(toolbar_document[i], query);
        char summary[128];
        if (query.length)
            snprintf(summary, sizeof summary, "Find: %u matching %s", matches,
                     matches == 1 ? "line" : "lines");
        else
            snprintf(summary, sizeof summary, "Find: enter a search term");
        cui_label(ui, &t, cui_string(summary));
        if (query.length && !matches)
            cui_label(ui, &t, cui_string("No results in this document."));
        cui_label(ui, &t, cui_string("Document"));
        if (toolbar_show_input)
            cui_label(ui, &t, cui_string("Ctrl/Cmd+F focuses Find while the preview has focus."));
        for (unsigned i = 0; i < 3; i++) {
            bool matched = toolbar_contains(toolbar_document[i], query);
            cui_begin_box(ui, 0,
                          (cui_box){.width = width - 48,
                                    .fixed_width = true,
                                    .padding = 6,
                                    .background = matched ? t.secondary : t.surface});
            char line[160];
            snprintf(line, sizeof line, "%s%s", matched ? "Match: " : "", toolbar_document[i]);
            cui_label(ui, &t, cui_string(line));
            cui_end_box(ui);
        }
        break;
    }
    case 69: {
        cui_chrome_item items[] = {
            {.id = cui_id_from(ui, "title-workspace"), .text = cui_string("CUI workspace")},
            {.id = cui_id_from(ui, "title-document"), .text = cui_string("Untitled document")}};
        cui_begin_box(ui, cui_id_from(ui, "title-simulation-wrapper"),
                      (cui_box){.width = width - 48, .height = 34});
        if (chrome_typography)
            gallery_chrome_text_scope(ui);
        cui_title_bar(ui, cui_id_from(ui, "title-preview"), &t, &title_state, items, 2,
                      (cui_title_bar_options){.width = width - 48,
                                              .name = cui_string("Window title bar"),
                                              .host = &title_host,
                                              .on_close = title_override ? title_close : NULL});
        if (title_decoration == CUI_WINDOW_NATIVE_TRAFFIC_LIGHTS && !title_fullscreen)
            title_simulated_controls(ui, &t, disabled != 0);
        cui_end_box(ui);
        cui_label(
            ui, &t,
            cui_string(
                title_decoration == CUI_WINDOW_NATIVE_TRAFFIC_LIGHTS
                    ? title_fullscreen
                          ? "Browser simulation: native controls hidden in fullscreen."
                          : "Browser simulation of OS traffic lights; actions affect this preview."
                    : "Window actions are simulated in this browser preview."));
        char status[160];
        snprintf(status, sizeof status,
                 "Preview: %s; minimized %u; close requests %u; overrides %u",
                 title_maximized ? "maximized" : "normal", title_actions[CUI_WINDOW_MINIMIZE],
                 title_actions[CUI_WINDOW_CLOSE], title_closed);
        cui_label(ui, &t, cui_string(status));
        break;
    }
    case 70: {
        const float entry_height = sidebar_large_text && !sidebar_collapsed ? 336 : 300;
        cui_sidebar_entry entries[2] = {{.id = cui_id_from(ui, "sidebar-entry-1"),
                                         .render = sidebar_group_content,
                                         .user = &sidebar_group_values[0],
                                         .estimated_height = entry_height,
                                         .revision = sidebar_large_text},
                                        {.id = cui_id_from(ui, "sidebar-entry-2"),
                                         .render = sidebar_group_content,
                                         .user = &sidebar_group_values[1],
                                         .estimated_height = entry_height,
                                         .revision = sidebar_large_text}};
        cui_sidebar_options options = cui_sidebar_default();
        options.width = 250;
        options.height = height - 48;
        options.collapse = (cui_sidebar_collapse)sidebar_mode;
        options.side = (cui_sidebar_side)sidebar_side;
        options.collapsed = sidebar_collapsed != 0;
        options.reduced_motion = reduced_motion;
        options.now_seconds = host_seconds;
        options.header = sidebar_header_content;
        options.footer = sidebar_footer_content;
        options.label = cui_string("Workspace sidebar");
        cui_begin_box(ui, cui_id_from(ui, "sidebar-layout"),
                      (cui_box){.width = -1, .height = height - 48, .row = true});
        if (sidebar_side == CUI_SIDEBAR_RIGHT) {
            cui_begin_box(ui, cui_id_from(ui, "sidebar-main-right"),
                          (cui_box){.width = -1, .height = -1, .padding = 20});
            if (width >= 500)
                cui_label(ui, &t, cui_string("Project workspace"));
            cui_end_box(ui);
        }
        cui_sidebar(ui, cui_id_from(ui, "sidebar-preview"), &t, &sidebar_state, entries, 2,
                    options);
        if (sidebar_side == CUI_SIDEBAR_LEFT) {
            cui_begin_box(ui, cui_id_from(ui, "sidebar-main-left"),
                          (cui_box){.width = -1, .height = -1, .padding = 20});
            if (width >= 500)
                cui_label(ui, &t, cui_string("Project workspace"));
            cui_end_box(ui);
        }
        cui_end_box(ui);
        break;
    }
    case 71: {
        cui_label(ui, &t, cui_string("Project notes"));
        float available = fmaxf(1, width - 48);
        const float gap = 12;
        const cui_responsive_column columns[] = {{144, 1}, {144, 0}};
        float panes[2];
        bool row = textarea_details && cui_responsive_columns(cui_responsive_query(available, NULL),
                                                              columns, 2, gap, panes);
        if (textarea_details)
            cui_begin_box(
                ui, cui_id_from(ui, "notes-workspace"),
                (cui_box){.width = available, .fixed_width = true, .row = row, .gap = gap});
        bool fill = !textarea_details && width > 48 && width <= 430;
        float panel = textarea_details ? available : width > 430 ? 380 : 1;
        cui_id notes_id = cui_id_from(ui, "textarea-preview");
        cui_str name = cui_string("Project notes");
        cui_textarea_options options = {
            .size = (cui_textarea_size)gallery_xsmall_second_size(),
            .design_size = design_size,
            .width = -1,
            .rows = (size_t)textarea_rows,
            .auto_grow = textarea_auto_grow != 0,
            .max_rows = 8,
            .no_wrap = textarea_no_wrap != 0,
            .readonly = textarea_readonly != 0,
            .disabled = disabled != 0,
            .placeholder = cui_string("Write project notes"),
            .clipboard = &gallery_edit_clipboard,
        };
        if (row) {
            textarea_result =
                cui_textarea_reflow_v1(ui, notes_id, &t, name, textarea_edit, &textarea_state,
                                       options, (cui_component_text_handler){0})
                    .control;
        } else {
            cui_begin_box(ui, cui_id_from(ui, "textarea-panel"),
                          (cui_box){.width = panel, .width_percent = fill});
            textarea_result =
                cui_textarea(ui, notes_id, &t, name, textarea_edit, &textarea_state, options);
            cui_end_box(ui);
        }
        if (textarea_details) {
            cui_begin_box(ui, cui_id_from(ui, "notes-details"),
                          (cui_box){.width = row ? panes[1] : available,
                                    .fixed_width = true,
                                    .padding = 12,
                                    .gap = 4,
                                    .radius = t.radius,
                                    .background = t.muted_background});
            cui_label(ui, &t, cui_string("Details"));
            cui_label(ui, &t, cui_string("Team draft"));
            cui_end_box(ui);
            cui_end_box(ui);
        }
        break;
    }
    case 72: {
        cui_design_metrics metrics;
        float font = design_size != CUI_DESIGN_INHERIT &&
                             cui_design_measure(design_size, t.font_size / 16, &metrics)
                         ? metrics.font_size
                         : t.font_size;
        float required =
            fmaxf(cui_measure_text(ui, cui_string("Preferences"), font).width,
                  cui_measure_text(ui, cui_string("Receive updates"), font * .875f).width);
        float inner_width = fmaxf(width, required + 48 + font * 4);
        float panel_width = inner_width - 48;
        bool pan = inner_width > width + 1;
        cui_id pan_id = cui_id_from(ui, "settings-horizontal-preview");
        cui_scroll_options pan_options = {.width = width - 48,
                                          .height = height - 48,
                                          .content_width = panel_width,
                                          .content_height = height - 48,
                                          .horizontal = true,
                                          .wheel_step = 32,
                                          .bar_thickness = 8};
        if (pan && !cui_scrollable_begin(ui, pan_id, &t, &settings_preview_scroll, pan_options))
            break;
        cui_settings_options options = cui_settings_default();
        options.width = -1;
        options.height = height - 48;
        options.sidebar_width = panel_width < 400 ? 160 : 220;
        options.size = (cui_settings_size)settings_size;
        options.design_size = design_size;
        options.variant = (cui_settings_variant)settings_variant;
        if (settings_show_workspaces) {
            if (settings_reveal_workspace) {
                size_t last = SETTINGS_WORKSPACE_COUNT - 1;
                if (cui_setting_group_matches(&settings_workspace_model.groups[last],
                                              cui_edit_get_text(settings_workspace_state.search))) {
                    if (settings_workspace_state.initialized) {
                        settings_workspace_state.selected_group = last;
                        settings_workspace_state.pending_group_scroll = true;
                    } else {
                        options.default_group = last;
                        options.default_group_selected = true;
                    }
                }
            }
            cui_begin_box(ui, 0, (cui_box){.width = panel_width});
            cui_settings_virtual_result view = cui_settings_virtualized(
                ui, cui_id_from(ui, "settings-workspace-preview"), &t,
                &settings_workspace_model.page, 1, &settings_workspace_state, options,
                settings_workspace_viewport, (cui_settings_content){0}, (cui_settings_handler){0});
            settings_result = view.events.result;
            settings_mounted_groups = view.mounted_groups;
            cui_end_box(ui);
            if (pan)
                cui_scrollable_end(ui, pan_id, &t, &settings_preview_scroll, pan_options);
            break;
        }
        settings_mounted_groups = 0;
        cui_choice_item modes[] = {
            {cui_id_from(ui, "settings-standard"), cui_string("Standard"), false},
            {cui_id_from(ui, "settings-focused"), cui_string("Focused"), false},
            {cui_id_from(ui, "settings-minimal"), cui_string("Minimal"), false}};
        cui_str desktop_keywords[] = {cui_string(u8"B\u00fcrobenachrichtigungen")};
        cui_setting_item general[] = {
            {.title = cui_string("Email alerts"),
             .description = cui_string("Receive updates by email"),
             .vertical = true,
             .kind = CUI_SETTING_CHECKBOX,
             .boolean = &settings_email,
             .has_default = true,
             .default_boolean = false},
            {.title = cui_string("Desktop alerts"),
             .description = cui_string("Show workspace notifications"),
             .keywords = desktop_keywords,
             .keyword_count = 1,
             .kind = CUI_SETTING_SWITCH,
             .boolean = &settings_desktop,
             .has_default = true,
             .default_boolean = false},
            {.title = cui_string("Display name"),
             .kind = CUI_SETTING_INPUT,
             .edit = settings_name_edit,
             .input_state = &settings_name_state,
             .has_default = true,
             .default_text = cui_string("Ada")},
            {.title = cui_string("Refresh minutes"),
             .kind = CUI_SETTING_NUMBER,
             .number = &settings_refresh,
             .number_state = &settings_number_state,
             .number_options =
                 {.step = 1, .minimum = 1, .maximum = 60, .has_minimum = true, .has_maximum = true},
             .has_default = true,
             .default_number = 10},
            {.title = cui_string("Workspace mode"),
             .kind = CUI_SETTING_DROPDOWN,
             .choices = modes,
             .choice_count = 3,
             .choice = &settings_mode,
             .dropdown_state = &settings_mode_menu,
             .has_default = true,
             .default_choice = modes[0].id}};
        cui_setting_item privacy[] = {{.title = cui_string("Usage metrics"),
                                       .description = cui_string("Share anonymous statistics"),
                                       .kind = CUI_SETTING_CHECKBOX,
                                       .boolean = &settings_usage,
                                       .has_default = true,
                                       .default_boolean = false}};
        cui_setting_group groups[] = {
            {.title = cui_string("General"), .items = general, .count = 2},
            {.title = cui_string("Profile"), .items = general + 2, .count = 3}};
        cui_setting_group privacy_group = {
            .title = cui_string("Privacy"), .items = privacy, .count = 1};
        cui_setting_page pages[] = {{.title = cui_string("Preferences"),
                                     .icon = cui_string("settings"),
                                     .groups = groups,
                                     .count = 2,
                                     .default_open = true},
                                    {.title = cui_string("Advanced"),
                                     .icon = cui_string("shield"),
                                     .groups = &privacy_group,
                                     .count = 1}};
        cui_begin_box(ui, 0, (cui_box){.width = panel_width});
        settings_result =
            settings_alerts(ui, cui_id_from(ui, "settings-preview"), &t, pages, 2, &settings_state,
                            options,
                            settings_email_description_ready ? &settings_email_description : NULL,
                            (cui_settings_handler){0})
                .result;
        cui_end_box(ui);
        if (pan)
            cui_scrollable_end(ui, pan_id, &t, &settings_preview_scroll, pan_options);
        break;
    }
    case 73: {
        cui_carousel_set_axis(&carousel_state, carousel_axis ? CUI_ORIENTATION_VERTICAL
                                                             : CUI_ORIENTATION_HORIZONTAL);
        cui_carousel_set_looping(&carousel_state, carousel_looping != 0);
        static const char *labels[] = {"Build slide", "Preview slide", "Test slide", "Ship slide"};
        bool content_sized = carousel_visible == 4;
        static cui_carousel_fit measurements[4];
        cui_carousel_fit *fit[] = {&measurements[0], &measurements[1], &measurements[2],
                                   &measurements[3]};
        cui_carousel_item items[4];
        for (size_t i = 0; i < 4; i++)
            items[i] = (cui_carousel_item){.id = cui_id_from(ui, labels[i]),
                                           .label = cui_string(labels[i]),
                                           .render = gallery_carousel_item,
                                           .custom_box = content_sized,
                                           .box = {.padding = 12,
                                                   .align_x = CUI_ALIGN_CENTER,
                                                   .align_y = CUI_ALIGN_CENTER,
                                                   .radius = t.radius,
                                                   .background = t.secondary}};
        cui_begin_box(ui, cui_id_from(ui, "carousel-margin"),
                      (cui_box){.width = -1, .padding = 48, .gap = 8});
        cui_carousel_options options = cui_carousel_default();
        options.width = fmaxf(1, width - 144);
        options.height = 200;
        options.label = cui_string("Workflow carousel");
        options.now_seconds = host_seconds;
        options.reduced_motion = reduced_motion;
        options.disabled = disabled != 0;
        options.controls = gallery_carousel_controls;
        options.controls_user = &carousel_latest;
        options.pagination = gallery_carousel_pagination;
        options.pagination_user = &carousel_latest;
        float fraction = 1.f / carousel_visible;
        float basis[] = {fraction, fraction, fraction, fraction};
        cui_carousel_with_layout_observe(
            ui, cui_id_from(ui, "carousel-preview"), &t, &carousel_state, items, 4, options,
            (cui_carousel_layout){.basis = content_sized || carousel_visible == 1 ? NULL : basis,
                                  .fit = content_sized ? fit : NULL},
            (cui_carousel_selection_handler){gallery_carousel_observed, &carousel_latest});
        char status[64];
        if (carousel_latest.metadata.target && carousel_latest.index == carousel_state.selected)
            snprintf(status, sizeof status, "Slide %zu · %s", carousel_state.selected + 1,
                     gallery_carousel_origin(&carousel_latest));
        else
            snprintf(status, sizeof status, "Slide %zu", carousel_state.selected + 1);
        cui_text(ui, cui_string(status), 14, t.muted);
        cui_end_box(ui);
        break;
    }
    case 74: {
        gallery_workspace_result result = {0};
        cui_str copy_keywords[] = {cui_string(u8"Copier le chemin d'acc\u00e8s")};
        cui_command_item workspace[] = {
            {.label = cui_string("Switch workspace"), .icon = cui_string("folder")},
            {.label =
                 cui_string(command_large_text ? "Copy workspace path to clipboard" : "Copy path"),
             .icon = cui_string("copy"),
             .keywords = copy_keywords,
             .keyword_count = 1}};
        if (command_details) {
            workspace[0].measure = gallery_workspace_result_measure;
            workspace[0].content = gallery_workspace_result_content;
            workspace[0].content_user = &result;
        }
        cui_command_entry entries[] = {
            {.kind = CUI_COMMAND_ITEM,
             .item = {.label = cui_string("Open file"), .icon = cui_string("folder-open")}},
            {.kind = CUI_COMMAND_ITEM,
             .item = {.label = cui_string("Save file"),
                      .icon = cui_string("save"),
                      .checked = true}},
            {.kind = CUI_COMMAND_ITEM,
             .item = {.label = cui_string("Disabled action"), .disabled = true}},
            {.kind = CUI_COMMAND_SEPARATOR},
            {.kind = CUI_COMMAND_GROUP,
             .heading = cui_string("Workspace"),
             .items = workspace,
             .item_count = 2},
            {.kind = CUI_COMMAND_ITEM,
             .item = {.label = cui_string("Close palette session"), .icon = cui_string("x")}}};
        cui_command_options options = cui_command_default();
        options.width = fminf(width - 64, 520);
        options.max_height = 260;
        options.label = cui_string("Command palette");
        options.on_confirm = gallery_command_confirm;
        options.on_cancel = gallery_command_cancel;
        options.filterable = command_filterable != 0;
        options.clipboard = &gallery_edit_clipboard;
        options.disabled = disabled != 0;
        cui_id palette = cui_id_from(ui, "command-preview");
        gallery_command_session session = {0};
        const cui_command_action_host_v2 host = {
            .actions = {.identify = gallery_command_action_id,
                        .dispatch = gallery_command_dispatch,
                        .user = &session,
                        .bindings = {gallery_command_binding, &palette}},
            .owner_is_current = gallery_command_owner_current};
        const size_t count = sizeof entries / sizeof *entries - (command_modal ? 0u : 1u);
        gallery_command_workspace work = {palette, &t, entries, count, options, &host};
        command_state.loading = command_loading != 0;
        if (command_modal) {
            cui_id trigger = cui_id_from(ui, "command-trigger");
            if (cui_button(ui, trigger, &t, cui_string("Open command palette"), disabled)) {
                if (command_reset_on_open) {
                    const size_t query_length = cui_edit_get_text(command_query).length;
                    (void)cui_edit_select(command_query, 0, query_length);
                    (void)cui_edit_insert(command_query, cui_string(""));
                    (void)cui_command_init(&command_state, command_rows, 32, command_query);
                    command_reset_on_open = false;
                }
                cui_surface_open(ui, &command_surface, trigger);
                command_focus_pending = true;
            }
            const cui_surface_options placement = {.viewport = {0, 0, width, height},
                                                   .width = fminf(width - 32, 600),
                                                   .height = 400,
                                                   .margin = 16,
                                                   .no_escape_dismiss = true,
                                                   .hide_close = true};
            if (cui_surface_begin(ui, &t, &command_surface, cui_string("Command palette"),
                                  cui_string("Search workspace actions."), placement)) {
                work.options.width = -1;
                const float pane_width =
                    cui_surface_geometry(CUI_SURFACE_DIALOG, placement).w - 2 * t.padding;
                gallery_submit_command(&work, fmaxf(1, pane_width));
                if (session.retire_requested) {
                    command_focus_pending = false;
                    command_reset_on_open = true;
                    cui_surface_request_close(ui, &command_surface, CUI_SURFACE_CLOSED);
                    command_session_closes++;
                    redraw = true;
                } else if (command_focus_pending) {
                    cui_command_focus(ui, palette, work.options);
                    command_focus_pending = false;
                }
                if (!disabled && !session.retire_requested)
                    gallery_command_shortcut(palette, host.actions.bindings);
                cui_surface_end(ui);
            }
        } else {
            gallery_submit_command(&work, fmaxf(1, fminf(width - 64, 680)));
            if (!disabled)
                gallery_command_shortcut(palette, host.actions.bindings);
        }
        if (command_actions)
            cui_label(ui, &t, cui_string("Demo file opened"));
        if (command_modal && command_session_closes)
            cui_label(ui, &t, cui_string("Palette session closed"));
        break;
    }
    case 75: {
        root_disabled = disabled != 0;
        root_notices.settings.reduced_motion = reduced_motion;
        cui_notification_advance advance = {0};
        (void)cui_root_render_with_options(
            ui, cui_id_from(ui, "root-view"), &root_view, &t, (cui_rect){0, 0, width, height}, NULL,
            gallery_root_content, NULL, host_seconds,
            (cui_root_render_options){.responsive_notifications = true,
                                      .notification_advance = &advance});
        next_wake = advance.next_wake_seconds;
        break;
    }
    case 76: {
        cui_begin_box(ui, cui_id_from(ui, "text-view-actions"),
                      (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = 12});
        if (cui_button(ui, cui_id_from(ui, "text-view-append"), &t, cui_string("Append update"),
                       disabled)) {
            size_t length = strlen(text_view_document);
            const char *suffix = text_view_state.format == CUI_TEXT_VIEW_HTML
                                     ? "<p>Update: review completed.</p>"
                                     : "\n\nUpdate: review completed.";
            size_t extra = strlen(suffix);
            if (length + extra < sizeof(text_view_document)) {
                memcpy(text_view_document + length, suffix, extra + 1);
                text_view_error =
                    cui_text_view_set_text(&text_view_state, cui_string(text_view_document));
            }
        }
        cui_str feedback = cui_string(text_view_link_feedback);
        cui_id status = cui_id_from(ui, "text-view-link-status");
        (void)cui_interact(ui, status, CUI_ROLE_STATUS, feedback, false, false, 0);
        cui_begin_box(ui, status, (cui_box){0});
        cui_label(ui, &t, feedback);
        cui_end_box(ui);
        cui_end_box(ui);
        cui_begin_box(ui, 0, (cui_box){.width = width - 48, .fixed_width = true});
        cui_text_defaults_v2 type = {0};
        if (text_view_reading_type) {
            type.fields =
                CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT;
#ifndef CUI_GALLERY_SHAPED_TEXT
            type.style.family = 2; /* Canvas serif stack. */
#endif
            type.font_size = 18;
            type.line_height = 28;
        }
        if (typography_tracking != 0) {
            type.fields |= CUI_TEXT_DEFAULT_LETTER_SPACING;
            type.style.letter_spacing = typography_tracking;
        }
        if (type.fields)
            (void)cui_set_text_defaults_v2(ui, type);
        cui_text_view_options options = cui_text_view_default();
        options.height = text_view_scrollable ? 320 : -1;
        options.dt = host_dt;
        options.scrollable = text_view_scrollable != 0;
        options.stream_fade = text_view_fade != 0;
        options.custom_motion = true;
        options.motion = text_view_motion;
        options.reduced_motion = reduced_motion;
        options.disabled = disabled != 0;
        options.code_actions_height = 0;
        options.table_actions_height = 0;
        options.image = gallery_text_view_image;
        (void)cui_text_view_with_scroll_anchor_v1(
            ui, cui_id_from(ui, "text-view-preview"), &t, &text_view_state, options,
            text_view_code_family, &text_view_scroll_anchor,
            (cui_text_view_link_handler){.fn = gallery_text_view_link, .user = ui});
        cui_end_box(ui);
        break;
    }
    case 77: {
        static const cui_chart_datum data[] = {
            {.label = {"Jan", 3}, .value = 28, .open = 21, .high = 34, .low = 18, .close = 28},
            {.label = {"Feb", 3}, .value = 36, .open = 28, .high = 40, .low = 24, .close = 36},
            {.label = {"Mar", 3}, .value = 31, .open = 36, .high = 42, .low = 27, .close = 31},
            {.label = {"Apr", 3}, .value = 46, .open = 31, .high = 50, .low = 29, .close = 46},
            {.label = {"May", 3}, .value = 39, .open = 46, .high = 49, .low = 35, .close = 39},
            {.label = {"Jun", 3}, .value = 53, .open = 39, .high = 57, .low = 37, .close = 53}};
        static const cui_chart_link links[] = {{0, 2, 16, {0}}, {0, 3, 12, {0}}, {1, 3, 18, {0}},
                                               {2, 4, 16, {0}}, {3, 5, 30, {0}}, {4, 5, 16, {0}}};
        const bool point_chart = chart_kind == CUI_CHART_LINE || chart_kind == CUI_CHART_AREA;
        const bool show_value_axis =
            chart_value_axis && (point_chart || chart_kind == CUI_CHART_BAR);
        const cui_chart_datum *points = data;
        if (chart_labels && (point_chart || chart_kind == CUI_CHART_PIE)) {
            static const char *names[] = {"January planning", "February review", "March rollout",
                                          "April training",   "May migration",   "June reporting"};
            static cui_chart_datum named[sizeof data / sizeof data[0]];
            memcpy(named, data, sizeof data);
            for (size_t i = 0; i < sizeof named / sizeof named[0]; i++)
                named[i].label = cui_string(names[i]);
            points = named;
        }
        const unsigned raster_scale = 2;
        const float logical_height = 280;
        float logical_width = fminf(width - 48, 720);
        cui_chart_options options = {.kind = (cui_chart_kind)chart_kind,
                                     .interaction_mode = CUI_PLOT_INTERACTION_CURRENT_FRAME,
                                     .layout_mode = point_chart ? CUI_CHART_LAYOUT_SOURCE_POINT
                                                                : CUI_CHART_LAYOUT_LEGACY,
                                     .data = points,
                                     .count = sizeof(data) / sizeof(data[0]),
                                     .links = links,
                                     .link_count = sizeof(links) / sizeof(links[0]),
                                     .width = (unsigned)(logical_width * raster_scale),
                                     .height = (unsigned)(logical_height * raster_scale),
                                     .logical_width = logical_width,
                                     .logical_height = logical_height,
                                     .line_width = 2.0f * raster_scale,
                                     .data_revision = chart_revision,
                                     .appear_key = chart_revision,
                                     .disable_appear = !chart_animate,
                                     .reduced_motion = reduced_motion,
                                     .noninteractive = disabled != 0,
                                     .curve = (cui_chart_curve)chart_curve,
                                     .show_dots = chart_dots != 0,
                                     .show_y_axis = show_value_axis,
                                     .tick_count = show_value_axis ? 24 : 0,
                                     .show_bar_values = chart_labels != 0,
                                     .pie_show_labels = chart_labels != 0,
                                     .sankey_show_labels = chart_labels != 0,
                                     .sankey_show_values = chart_labels != 0,
                                     .inner_radius = chart_labels ? 42 : 0};
        options = cui_chart_theme(options, &t);
        options.tooltip_build = chart_custom_rows ? gallery_chart_tooltip : NULL;
        cui_chart_tooltip_style tooltip_style;
        if (chart_tooltip_appearance) {
            float line_height = roundf(.75f * t.font_size * 1.618034f);
            if (!cui_chart_tooltip_style_project(&t, t.font_size, line_height, &tooltip_style)) {
                chart_result = CUI_PLOT_INVALID;
                break;
            }
            tooltip_style.appearance =
                chart_tooltip_appearance == 2 ? CUI_CHART_TOOLTIP_BARE : CUI_CHART_TOOLTIP_BOXED;
            options.tooltip_style = &tooltip_style;
        }
        cui_str name = cui_string("Project activity chart");
        cui_id chart_id = cui_id_from(ui, "chart-preview");
        if (chart_series_legend) {
            static const double plan[] = {23, 30, 34, 39, 43, 48};
            static cui_chart_series extra;
            static cui_chart_datum scratch[sizeof data / sizeof data[0]];
            static cui_chart_series_view_v1 view;
            extra = (cui_chart_series){.values = plan,
                                       .count = sizeof plan / sizeof plan[0],
                                       .name = {"Plan", 4},
                                       .color = t.chart_3};
            gallery_chart_legend(ui, &t, disabled != 0, options.series[0], extra.color);
            options.extra_series = &extra;
            options.extra_series_count = 1;
            options.hide_legend = true;
            chart_result =
                cui_chart_project_series_v1(&options, cui_string("Activity"), chart_hidden_series,
                                            scratch, sizeof scratch / sizeof scratch[0], &view);
            if (chart_result == CUI_PLOT_EMPTY) {
                chart_state.hovered = SIZE_MAX;
                cui_begin_box(ui, chart_id,
                              (cui_box){.width = logical_width,
                                        .height = logical_height,
                                        .fixed_width = true,
                                        .fixed_height = true,
                                        .align_x = CUI_ALIGN_CENTER,
                                        .align_y = CUI_ALIGN_CENTER});
                cui_label(ui, &t, cui_string("No visible series"));
                cui_end_box(ui);
                break;
            }
            if (chart_result != CUI_PLOT_OK)
                break;
            options = view.options;
            options.data_revision = options.appear_key = chart_revision;
            name = view.primary_name;
        }
        const bool scoped_labels =
            chart_large_axis && (chart_kind != CUI_CHART_PIE || chart_labels);
        if (scoped_labels) {
            cui_begin_box(ui, 0, (cui_box){0});
            gallery_chart_label_defaults(ui);
        }
        chart_result = cui_chart_render_animated(ui, &chart_state, &options);
        if (chart_result == CUI_PLOT_OK)
            (void)cui_chart_with_axis_fit_v1(ui, chart_id, &chart_state, &options, name,
                                             CUI_CHART_FIT_CATEGORY_V1 | CUI_CHART_FIT_VALUE_V1);
        if (scoped_labels)
            cui_end_box(ui);
        break;
    }
    case 78: {
        (void)cui_speech_pump(&speech_state, host_seconds);
        cui_label(ui, &t, cui_string("Scripted provider demo — no microphone access"));
        (void)cui_speech_button(ui, cui_id_from(ui, "speech-toggle"), &t, &speech_state,
                                (cui_speech_button_options){.size = (cui_speech_size)speech_size,
                                                            .design_size = design_size,
                                                            .disabled = disabled != 0,
                                                            .show_when_unsupported = true},
                                host_seconds);
        (void)cui_speech_waveform(
            ui, cui_id_from(ui, "speech-waveform"), &t, &speech_state,
            (cui_speech_waveform_options){.size = (cui_speech_size)speech_size,
                                          .design_size = design_size,
                                          .width = 260,
                                          .reduced_motion = reduced_motion},
            host_seconds);
        cui_begin_box(ui, cui_id_from(ui, "speech-actions-a"), (cui_box){.row = true, .gap = 8});
        if (cui_button(ui, cui_id_from(ui, "speech-interim"), &t, cui_string("Emit interim"),
                       disabled || speech_state.status != CUI_SPEECH_RECORDING)) {
            (void)cui_speech_report_hypothesis(speech_sink, cui_string("draft notes"));
            (void)cui_speech_pump(&speech_state, host_seconds);
            redraw = true;
        }
        if (cui_button(ui, cui_id_from(ui, "speech-phrase"), &t, cui_string("Emit phrase"),
                       disabled || speech_state.status != CUI_SPEECH_RECORDING)) {
            (void)cui_speech_report_phrase(speech_sink, cui_string("Meeting notes "));
            (void)cui_speech_pump(&speech_state, host_seconds);
            redraw = true;
        }
        if (cui_button(ui, cui_id_from(ui, "speech-audio"), &t, cui_string("Emit PCM"),
                       disabled || speech_state.status != CUI_SPEECH_RECORDING)) {
            int16_t pcm[1280];
            for (size_t i = 0; i < 1280; ++i)
                pcm[i] = (i / 160) % 2 ? 12000 : 6000;
            (void)cui_speech_report_audio(speech_sink, pcm, 1280, host_seconds);
            (void)cui_speech_pump(&speech_state, host_seconds);
            redraw = true;
        }
        cui_end_box(ui);
        cui_begin_box(ui, cui_id_from(ui, "speech-actions-b"), (cui_box){.row = true, .gap = 8});
        if (cui_button(ui, cui_id_from(ui, "speech-final"), &t, cui_string("Deliver final"),
                       disabled || speech_state.status != CUI_SPEECH_STOPPING)) {
            (void)cui_speech_report_finish(speech_sink);
            (void)cui_speech_pump(&speech_state, host_seconds);
            redraw = true;
        }
        if (cui_button(ui, cui_id_from(ui, "speech-cancel"), &t, cui_string("Cancel session"),
                       disabled || speech_state.status == CUI_SPEECH_IDLE)) {
            (void)cui_speech_cancel(&speech_state);
            redraw = true;
        }
        if (cui_button(ui, cui_id_from(ui, "speech-error"), &t, cui_string("Report error"),
                       disabled || speech_state.status == CUI_SPEECH_IDLE)) {
            (void)cui_speech_report_error(speech_sink, CUI_SPEECH_INPUT_ERROR);
            (void)cui_speech_pump(&speech_state, host_seconds);
            redraw = true;
        }
        cui_end_box(ui);
        cui_str spoken = cui_speech_transcript(&speech_state);
        cui_label(ui, &t, spoken.length ? spoken : cui_string("Transcript is empty"));
        break;
    }
    case 79: {
        cui_questionnaire_options options = {.size = (cui_questionnaire_size)questionnaire_size,
                                             .design_size = design_size,
                                             .width = width > 520 ? 480 : width - 40,
                                             .disabled = disabled,
                                             .numeric_shortcuts = questionnaire_numbers > 0};
        if (questionnaire_custom) {
            options.render_indicator = questionnaire_indicator;
            options.render_content = questionnaire_content;
            options.render_shortcut = questionnaire_shortcut;
            options.render_user = &t;
        }
        cui_questionnaire_labels labels = {.fields = CUI_QUESTIONNAIRE_LABEL_REQUIRED,
                                           .required =
                                               cui_string("Bitte wählen Sie eine Antwort.")};
        if (questionnaire_presentation_mode) {
            options.labels = &labels;
            if (!questionnaire_custom) {
                options.render_content = questionnaire_named_content;
                options.render_user = &t;
            }
        }
        cui_id root_id = cui_id_from(ui, "questionnaire-root");
        size_t item = questionnaire_state.current;
        cui_questionnaire_keyboard_options keyboard = {
            .shortcuts = questionnaire_numbers < 0   ? CUI_QUESTIONNAIRE_SHORTCUT_OFF
                         : questionnaire_numbers > 0 ? CUI_QUESTIONNAIRE_SHORTCUT_NUMBERS
                                                     : CUI_QUESTIONNAIRE_SHORTCUT_LETTERS};
        if (cui_questionnaire_begin_with_keyboard(ui, root_id, &t, &questionnaire_state, options,
                                                  &keyboard)) {
            gallery_questionnaire_progress(cui_id_from(ui, "questionnaire-progress"), &t, options);
            if (cui_questionnaire_item_begin(ui, cui_id_from(ui, "questionnaire-item"),
                                             &questionnaire_state, item, options)) {
                if (!questionnaire_presentation_mode)
                    cui_questionnaire_heading(ui, cui_id_from(ui, "questionnaire-heading"), &t,
                                              &questionnaire_state, item, options);
                else {
                    cui_questionnaire_text_options p = gallery_questionnaire_text();
                    (void)cui_questionnaire_title_ex(ui, cui_id_from(ui, "questionnaire-title"), &t,
                                                     &questionnaire_state, item, options, p);
                    if (questionnaire_presentation_mode >= 2) {
                        p.fields = CUI_QUESTIONNAIRE_TEXT_VISIBLE;
                        p.visible = cui_string(
                            "Wählen Sie eine Richtung für Ihr nächstes Projekt. Die Beschreibung "
                            "bleibt auch auf einem schmalen Bildschirm vollständig lesbar.");
                    }
                    (void)cui_questionnaire_description_ex(
                        ui, cui_id_from(ui, "questionnaire-description"), &t, &questionnaire_state,
                        item, options, p);
                }
                cui_id choice_ids[3] = {cui_id_from(ui, "questionnaire-build"),
                                        cui_id_from(ui, "questionnaire-explore"),
                                        cui_id_from(ui, "questionnaire-prototype")};
                cui_id input_id = cui_id_from(ui, "questionnaire-input");
                size_t count = questionnaire_items[item].choice_count;
                (void)cui_questionnaire_confirm_keys(ui, root_id, &questionnaire_state, choice_ids,
                                                     count, input_id, CUI_MOD_CTRL);
                (void)cui_questionnaire_radio_keys(ui, &questionnaire_state, choice_ids, count);
                (void)cui_questionnaire_answer_keys(ui, root_id, &questionnaire_state, choice_ids,
                                                    count, input_id);
                (void)cui_questionnaire_shortcut_keys_with_keyboard(
                    ui, root_id, &questionnaire_state, choice_ids, count, input_id,
                    options.numeric_shortcuts, &keyboard);
                if (cui_questionnaire_choices_begin(ui, cui_id_from(ui, "questionnaire-choices"),
                                                    &questionnaire_state, item, options)) {
                    for (size_t choice = 0; choice < count; choice++)
                        (void)cui_questionnaire_choice_control(ui, choice_ids[choice], &t,
                                                               &questionnaire_state, item, choice,
                                                               options);
                    cui_questionnaire_part_end(ui);
                }
                if (questionnaire_items[item].input)
                    (void)cui_questionnaire_input_control(ui, input_id, &t, &questionnaire_state,
                                                          item, &questionnaire_input_view, NULL,
                                                          options);
                if (!questionnaire_presentation_mode)
                    cui_questionnaire_error_control(ui, cui_id_from(ui, "questionnaire-error"), &t,
                                                    &questionnaire_state, item, options);
                else {
                    cui_questionnaire_text_options p = gallery_questionnaire_text();
                    if (questionnaire_presentation_mode == 4) {
                        p.fields = CUI_QUESTIONNAIRE_TEXT_VISIBLE;
                        p.visible = cui_string("Bitte prüfen Sie Ihre Auswahl.");
                        p.render_child = questionnaire_error_child;
                    }
                    (void)cui_questionnaire_error_ex(ui, cui_id_from(ui, "questionnaire-error"), &t,
                                                     &questionnaire_state, item, options, p);
                }
                cui_questionnaire_part_end(ui);
            }
            if (cui_questionnaire_actions_begin(ui, cui_id_from(ui, "questionnaire-actions"),
                                                &questionnaire_state, options)) {
                (void)cui_questionnaire_action_control(
                    ui, cui_id_from(ui, "questionnaire-previous"), &t, &questionnaire_state,
                    CUI_QUESTIONNAIRE_PREVIOUS, (cui_str){0}, options);
                (void)cui_questionnaire_action_control(
                    ui, cui_id_from(ui, "questionnaire-skip"), &t, &questionnaire_state,
                    CUI_QUESTIONNAIRE_SKIP, (cui_str){0}, options);
                (void)cui_questionnaire_action_control(
                    ui, cui_id_from(ui, "questionnaire-next"), &t, &questionnaire_state,
                    CUI_QUESTIONNAIRE_NEXT, (cui_str){0}, options);
                (void)cui_questionnaire_action_control(
                    ui, cui_id_from(ui, "questionnaire-finish"), &t, &questionnaire_state,
                    CUI_QUESTIONNAIRE_FINISH, (cui_str){0}, options);
                cui_questionnaire_part_end(ui);
            }
            cui_questionnaire_end(ui);
        }
        if (cui_button_ex(ui, cui_id_from(ui, "questionnaire-reset"), &t, cui_string("Start over"),
                          (cui_button_options){.disabled = disabled})) {
            (void)cui_questionnaire_reset(&questionnaire_state);
            redraw = true;
        }
        if (questionnaire_state.complete)
            cui_label(ui, &t, cui_string("Responses submitted"));
        break;
    }
    case 0: {
        char label[64];
        cui_background normal, hover, active, selected;
        cui_button_backgrounds backgrounds = {0};
        cui_button_surface_styles surface =
            control_surface_shadows ? gallery_button_shadow_styles : (cui_button_surface_styles){0};
        if (background_frame) {
            normal =
                gallery_button_gradient((cui_color){20, 48, 91, 255}, (cui_color){61, 31, 94, 255});
            hover = gallery_button_gradient((cui_color){33, 86, 155, 255},
                                            (cui_color){113, 44, 158, 255});
            active =
                gallery_button_gradient((cui_color){15, 36, 73, 255}, (cui_color){46, 21, 77, 255});
            selected = gallery_button_gradient((cui_color){19, 99, 112, 255},
                                               (cui_color){74, 49, 153, 255});
            backgrounds = (cui_button_backgrounds){
                .normal = &normal, .hovered = &hover, .pressed = &active, .selected = &selected};
            surface.instance = gallery_button_gradient_style;
        }
        if (button_collection) {
            cui_button_group_styled_item items[] = {
                {.id = cui_id_from(ui, "collection-day"), .label = cui_string("Day")},
                {.id = cui_id_from(ui, "collection-week"), .label = cui_string("Week")},
                {.id = cui_id_from(ui, "collection-month"), .label = cui_string("Month")},
            };
            for (size_t i = 0; i < 3; ++i) {
                items[i].options.custom_cursor = true;
                items[i].options.cursor = CUI_CURSOR_POINTER;
            }
            cui_button_surface_styles styles[] = {surface, surface, surface};
            cui_button_group_style_options group = {
                .behavior = {.multiple = button_collection == 2,
                             .vertical = button_collection == 3,
                             .disabled = disabled,
                             .activation_policy = CUI_BUTTON_GROUP_ALL_ACTIVATIONS,
                             .accessibility_label = cui_string("Calendar view"),
                             .on_change = gallery_button_collection_change},
                .override_size = true,
                .size = (cui_control_size)control_size,
                .design_size = design_size,
                .override_variant = true,
                .variant = CUI_BUTTON_OUTLINE};
            cui_id group_id = cui_id_from(ui, "button-collection");
            const cui_button_surface_status *statuses = button_collection_workspace.status;
            if (button_collection == 4) {
                group.box = (cui_box){.max_width = fmaxf(1, width - 48),
                                      .padding = 8,
                                      .radius = 10,
                                      .gap = 6,
                                      .background = t.surface,
                                      .border = t.border,
                                      .border_width = 1};
                const cui_button_backgrounds palettes[] = {backgrounds, backgrounds, backgrounds};
                cui_button_group_wrap_ex(
                    ui, group_id, &t, items, button_collection_selected, 3,
                    &button_collection_v2_workspace, group, 120,
                    (cui_button_group_surface_v2_options){
                        .styles = background_frame || control_surface_shadows ? styles : NULL,
                        .backgrounds = background_frame ? palettes : NULL,
                        .focus_mode = button_focus_mode},
                    NULL);
                if (control_surface_shadows)
                    (void)cui_element_set_shadow_preset(ui, group_id, CUI_SHADOW_SM,
                                                        (cui_corner_radii){10, 10, 10, 10});
                statuses = button_collection_v2_workspace.surface.status;
            } else if (background_frame) {
                const cui_button_backgrounds palettes[] = {backgrounds, backgrounds, backgrounds};
                cui_button_group_surface_ex_v2(
                    ui, group_id, &t, items, button_collection_selected, 3,
                    &button_collection_v2_workspace, group,
                    (cui_button_group_surface_v2_options){
                        .styles = styles, .backgrounds = palettes, .focus_mode = button_focus_mode},
                    NULL);
                statuses = button_collection_v2_workspace.surface.status;
            } else
                cui_button_group_surface_ex(ui, group_id, &t, items, button_collection_selected, 3,
                                            control_surface_shadows ? styles : NULL,
                                            &button_collection_workspace, group, button_focus_mode,
                                            NULL);
            for (size_t i = 0; i < 3; ++i) {
                gallery_apply_control_cursor(items[i].id);
                control_shadow_rejections += statuses[i].rejected_phases != 0;
            }
            snprintf(label, sizeof label, "Selection callbacks: %u", button_collection_requests);
            cui_label(ui, &t, cui_string(label));
            break;
        }
        cui_button_options action_options =
            (cui_button_options){.size = (cui_control_size)control_size,
                                 .design_size = design_size,
                                 .disabled = disabled,
                                 .on_click = gallery_button_action,
                                 .prevent_pointer_focus = true,
                                 .custom_cursor = true,
                                 .cursor = CUI_CURSOR_POINTER};
        if (background_frame) {
            cui_button_surface_status status;
            cui_button_surface_ex_v2(
                ui, cui_id_from(ui, "button"), &t, cui_string("Run action"), action_options,
                (cui_button_surface_v2_options){
                    .styles = surface, .backgrounds = backgrounds, .focus_mode = button_focus_mode},
                &status);
            control_shadow_rejections += status.rejected_phases != 0;
        } else if (control_surface_shadows) {
            cui_button_surface_status status;
            cui_button_surface_focus_ex(ui, cui_id_from(ui, "button"), &t, cui_string("Run action"),
                                        action_options, gallery_button_shadow_styles,
                                        button_focus_mode, &status);
            control_shadow_rejections += status.rejected_phases != 0;
        } else
            cui_button_focus_ex(ui, cui_id_from(ui, "button"), &t, cui_string("Run action"),
                                action_options, button_focus_mode);
        gallery_apply_control_cursor(cui_id_from(ui, "button"));
        snprintf(label, sizeof(label), "Clicked %d times", clicks);
        cui_label(ui, &t, cui_string(label));
        int columns = design_size == CUI_DESIGN_INHERIT ? 3 : width < 600 ? 1 : 2;
        for (int row = 0; row < (12 + columns - 1) / columns; row++) {
            cui_begin_box(ui, cui_id_from(ui, "variant-row") ^ (cui_id)(row + 1),
                          (cui_box){.row = true, .gap = design_spacing >= 0 ? t.gap : 8});
            const char *names[12] = {"Secondary", "Outline", "Ghost",   "Danger", "Link", "Loading",
                                     "Default",   "Warning", "Success", "Info",   "Text", "Custom"};
            cui_button_variant variants[12] = {
                CUI_BUTTON_SECONDARY, CUI_BUTTON_OUTLINE, CUI_BUTTON_GHOST,   CUI_BUTTON_DANGER,
                CUI_BUTTON_LINK,      CUI_BUTTON_PRIMARY, CUI_BUTTON_DEFAULT, CUI_BUTTON_WARNING,
                CUI_BUTTON_SUCCESS,   CUI_BUTTON_INFO,    CUI_BUTTON_TEXT,    CUI_BUTTON_CUSTOM};
            for (int column = 0; column < columns; column++) {
                int v = row * columns + column;
                if (v >= 12)
                    break;
                cui_button_focus_ex(
                    ui, cui_id_from(ui, names[v]), &t, cui_string(names[v]),
                    (cui_button_options){.variant = variants[v],
                                         .size = CUI_CONTROL_SMALL,
                                         .design_size = design_size,
                                         .disabled = disabled,
                                         .loading = v == 5,
                                         .custom_colors = v == 11,
                                         .colors = t.buttons[CUI_THEME_BUTTON_INFO]},
                    button_focus_mode);
                gallery_apply_control_cursor(cui_id_from(ui, names[v]));
            }
            cui_end_box(ui);
        }
        cui_button_options extra = {.size = (cui_control_size)control_size,
                                    .design_size = design_size,
                                    .disabled = disabled};
        extra.icon = cui_string("check");
        extra.trailing_icon = cui_string("arrow-right");
        extra.dropdown_caret = true;
        cui_button_ex(ui, cui_id_from(ui, "button-icons"), &t, cui_string("With icon"), extra);
        gallery_apply_control_cursor(cui_id_from(ui, "button-icons"));
        extra.icon = (cui_str){0};
        extra.trailing_icon = (cui_str){0};
        extra.dropdown_caret = false;
        extra.children = gallery_button_badge;
        extra.children_user = &t;
        cui_button_ex(ui, cui_id_from(ui, "button-children"), &t, cui_string("Custom content"),
                      extra);
        gallery_apply_control_cursor(cui_id_from(ui, "button-children"));
        extra.children = NULL;
        extra.width = fminf(width - 48, 340);
        extra.label_width = fmaxf(1, extra.width - 48);
        extra.state = &gallery_button_label;
        cui_button_ex(ui, cui_id_from(ui, "button-truncated"), &t,
                      cui_string("A long accessible action label with bounded ellipsis"), extra);
        gallery_apply_control_cursor(cui_id_from(ui, "button-truncated"));
        break;
    }
    case 1: {
        cui_design_metrics metrics;
        float font = t.font_size * .875f, indicator = t.font_size;
        if (design_size && cui_design_measure(design_size, t.font_size / 16, &metrics)) {
            font = metrics.font_size;
            indicator = metrics.indicator_size;
        }
        float control_width = fmaxf(width - 48, indicator + 8 * t.font_size / 16 + 8 * font);
        cui_id owner = cui_id_from(ui, "checkbox-label-scroll");
        cui_scroll_options scroll = {.width = width - 48,
                                     .height = height - 48,
                                     .content_width = control_width,
                                     .horizontal = true,
                                     .hide_scrollbars = true};
        bool began = cui_scrollable_begin(ui, owner, &t, &checkbox_scroll, scroll);
        cui_checkbox_options check_options =
            (cui_checkbox_options){.size = (cui_control_size)control_size,
                                   .design_size = design_size,
                                   .disabled = disabled,
                                   .required = choice_required != 0,
                                   .invalid = choice_invalid != 0,
                                   .skip_tab = choice_skip_tab != 0,
                                   .state = &checkbox_motion,
                                   .width = control_width,
                                   .content = gallery_checkbox_detail,
                                   .content_user = &t,
                                   .tooltip = cui_string("Change email notification preferences"),
                                   .tooltip_options = {.viewport = {0, 0, width, height},
                                                       .width = fminf(300, width - 48),
                                                       .height = 80,
                                                       .open_delay = .2f,
                                                       .close_delay = .1f},
                                   .reduced_motion = reduced_motion};
        cui_id id = cui_id_from(ui, "check");
        cui_selection_indicator_parts parts = {
            control_surface_shadows ? cui_id_from(ui, "gallery-check-indicator") : 0};
        if (background_frame) {
            cui_background selected = gallery_button_gradient((cui_color){55, 48, 163, 255},
                                                              (cui_color){14, 116, 144, 255});
            cui_background hover = gallery_button_gradient((cui_color){52, 67, 87, 255},
                                                           (cui_color){96, 114, 134, 255});
            const cui_checkbox_indicator_v2_options style = {
                .parts = parts, .backgrounds = {.hovered = &hover, .selected = &selected}};
            cui_checkbox_ex_v2(ui, id, &t, cui_string("Receive updates"), &check_state,
                               check_options, style, NULL);
        } else if (parts.indicator) {
            cui_checkbox_ex_with_parts(ui, id, &t, cui_string("Receive updates"), &check_state,
                                       check_options, parts);
        } else {
            cui_checkbox_ex(ui, id, &t, cui_string("Receive updates"), &check_state, check_options);
        }
        if (parts.indicator)
            gallery_control_shadow(ui, parts.indicator, fminf(t.radius, 4 * t.font_size / 16),
                                   check_state != CUI_CHECK_UNCHECKED);
        gallery_apply_control_cursor(id);
        if (began)
            cui_scrollable_end_ex(ui, owner, &t, &checkbox_scroll, scroll);
        next_wake =
            checkbox_motion.next_wake_seconds > 0
                ? host_seconds + fmax(0, checkbox_motion.next_wake_seconds - cui_frame_time(ui))
                : 0;
        break;
    }
    case 2: {
        cui_switch_options options = cui_switch_options_default();
        options.size = (cui_control_size)control_size;
        options.design_size = design_size;
        options.disabled = disabled;
        options.label_left = switch_label_left != 0;
        options.custom_color = switch_custom_color != 0;
        options.color = (cui_color){180, 74, 44, 255};
        options.now_seconds = host_seconds;
        options.reduced_motion = reduced_motion;
        cui_id id = cui_id_from(ui, "switch");
        cui_str label = CUI_STR("Notifications");
        if (background_frame) {
            cui_background on = gallery_button_gradient((cui_color){55, 48, 163, 255},
                                                        (cui_color){14, 116, 144, 255});
            cui_background hover = gallery_button_gradient((cui_color){72, 82, 101, 255},
                                                           (cui_color){109, 126, 153, 255});
            cui_background thumb;
            (void)cui_background_make_solid(
                cui_background_color_from_srgba8((cui_color){219, 234, 254, 255}), &thumb);
            cui_switch_backgrounds fills = {.track = {.hovered = &hover, .selected = &on},
                                            .thumb = {.selected = &thumb}};
            cui_switch_ex_v2(ui, id, &t, label, &enabled, &gallery_switch_state, options, fills,
                             NULL);
        } else
            cui_switch_ex(ui, id, &t, label, &enabled, &gallery_switch_state, options);
        gallery_apply_control_cursor(id);
        if (control_surface_shadows) {
            float track_height =
                options.design_size != CUI_DESIGN_INHERIT ? gallery_shadow_indicator_size(&t) + 4
                : options.size == CUI_CONTROL_SMALL || options.size == CUI_CONTROL_XSMALL ? 16
                : options.size == CUI_CONTROL_LARGE                                       ? 24
                                                                                          : 20;
            float radius = t.radius >= 4 ? track_height : t.radius;
            gallery_control_shadow(ui, cui_switch_track_id(id), radius, enabled);
            gallery_control_shadow(ui, cui_switch_thumb_id(id), radius, false);
        }
        next_wake = gallery_switch_state.next_wake_seconds;
        break;
    }
    case 3: {
        cui_toggle_options standalone = cui_toggle_options_default();
        standalone.size = (cui_control_size)control_size;
        standalone.design_size = design_size;
        standalone.variant = (cui_toggle_variant)toggle_variant;
        standalone.disabled = disabled;
        standalone.focus_ring = true;
        cui_background highlight;
        if (background_frame) {
            cui_color text = t.accent_foreground;
            bool light_text = (unsigned)text.r + text.g + text.b > 384;
            highlight = light_text ? gallery_button_gradient((cui_color){36, 53, 139, 255},
                                                             (cui_color){111, 36, 111, 255})
                                   : gallery_button_gradient((cui_color){153, 221, 247, 255},
                                                             (cui_color){233, 175, 245, 255});
        }
        cui_state_backgrounds palette = background_frame
                                            ? (cui_state_backgrounds){.selected = &highlight}
                                            : (cui_state_backgrounds){0};
        cui_toggle_ex_v2(ui, cui_id_from(ui, "toggle"), &t, cui_string("Pin this item"), &toggled,
                         NULL, standalone, palette, NULL);
        cui_toggle_item items[3] = {
            {.id = cui_id_from(ui, "toggle-bold"), .label = cui_string("Bold")},
            {.id = cui_id_from(ui, "toggle-italic"), .label = cui_string("Italic")},
            {.id = cui_id_from(ui, "toggle-underline"), .label = cui_string("Underline")}};
        cui_toggle_group_style_options group = {.size = (cui_control_size)control_size,
                                                .design_size = design_size,
                                                .variant = (cui_toggle_variant)toggle_variant,
                                                .disabled = disabled,
                                                .segmented = toggle_segmented != 0,
                                                .accessibility_label =
                                                    cui_string("Formatting options"),
                                                .on_change = gallery_toggle_group_change,
                                                .requested_values = toggle_group_requested,
                                                .requested_capacity = 3};
        for (size_t i = 0; i < 3; ++i)
            items[i].options.focus_ring = true;
        cui_toggle_group_ex_v2(ui, cui_id_from(ui, "toggle-group"), &t, items, toggle_group_values,
                               3, group, palette, NULL);
        gallery_apply_control_cursor(cui_id_from(ui, "toggle"));
        for (size_t i = 0; i < 3; ++i)
            gallery_apply_control_cursor(items[i].id);
        break;
    }
    case 4: {
        cui_background standard, priority, hover;
        if (background_frame) {
            standard = gallery_button_gradient((cui_color){55, 48, 163, 255},
                                               (cui_color){14, 116, 144, 255});
            priority = gallery_button_gradient((cui_color){157, 32, 93, 255},
                                               (cui_color){213, 92, 39, 255});
            hover = gallery_button_gradient((cui_color){52, 67, 87, 255},
                                            (cui_color){96, 114, 134, 255});
        }
        if (radio_standalone) {
            if (cui_button(ui, cui_id_from(ui, "radio-clear"), &t, cui_string("Clear selection"),
                           disabled))
                radio_checked = false;
            const bool before = radio_checked;
            const cui_state_backgrounds fills =
                background_frame ? (cui_state_backgrounds){.selected = &standard, .hovered = &hover}
                                 : (cui_state_backgrounds){0};
            cui_radio_events_v2(ui, cui_id_from(ui, "radio-controlled"), &t,
                                cui_string("Standalone choice"), radio_checked,
                                (cui_radio_options){.size = (cui_control_size)control_size,
                                                    .design_size = design_size,
                                                    .disabled = disabled,
                                                    .required = choice_required != 0,
                                                    .invalid = choice_invalid != 0,
                                                    .skip_tab = choice_skip_tab != 0},
                                (cui_radio_presentation){0}, (cui_radio_styles){0},
                                (cui_component_boolean_handler){.callback = gallery_radio_request},
                                fills, NULL);
            gallery_apply_control_cursor(cui_id_from(ui, "radio-controlled"));
            if (before != radio_checked)
                cui_invalidate(ui);
            break;
        }
        cui_radio_group_item items[] = {
            {cui_id_from(ui, "radio-a"), cui_string("Standard"), false},
            {cui_id_from(ui, "radio-b"), cui_string("Priority"), false},
            {cui_id_from(ui, "radio-c"), cui_string("Express unavailable"), true}};
        if (!radio_selected)
            radio_selected = items[0].id;
        if (radio_custom_order && cui_button(ui, cui_id_from(ui, "radio-reset"), &t,
                                             cui_string("Reset selection"), disabled))
            radio_selected = items[0].id;
        cui_radio_group_options radio_options =
            (cui_radio_group_options){.name = cui_string("Delivery options"),
                                      .vertical = true,
                                      .size = (cui_control_size)control_size,
                                      .design_size = design_size,
                                      .disabled = disabled,
                                      .required = choice_required != 0,
                                      .invalid = choice_invalid != 0,
                                      .skip_tab = choice_skip_tab != 0,
                                      .on_change = gallery_radio_change};
        cui_selection_indicator_parts parts[3] = {{cui_id_from(ui, "gallery-radio-indicator-a")},
                                                  {cui_id_from(ui, "gallery-radio-indicator-b")},
                                                  {cui_id_from(ui, "gallery-radio-indicator-c")}};
        cui_radio_group_presentation presentation = {.motion = &radio_group_motion,
                                                     .parts =
                                                         control_surface_shadows ? parts : NULL,
                                                     .part_count = control_surface_shadows ? 3 : 0,
                                                     .custom_tab_index = radio_custom_order,
                                                     .tab_index = -2};
        const cui_radio_tooltip priority_hint = {.id = cui_id_from(ui, "priority-delivery-hint"),
                                                 .state = &radio_priority_hint_state,
                                                 .text = cui_string("Track your package online"),
                                                 .options = {.viewport = {0, 0, width, height},
                                                             .side = CUI_POPUP_RIGHT,
                                                             .width = 220,
                                                             .gap = 8,
                                                             .open_delay = .35f}};
        const cui_radio_group_content content[] = {
            {.description = cui_string("Arrives in four business days"), .max_width = 205},
            {.description = cui_string("Arrives Wednesday with tracked delivery"),
             .max_width = 205,
             .tooltip = &priority_hint},
            {.description = cui_string("Unavailable for this address"), .max_width = 205}};
        cui_radio_group_styles styles = {0};
        if (radio_styled_cards)
            styles = (cui_radio_group_styles){
                .group = gallery_radio_group_style,
                .group_user = &t,
                .items = {.instance = gallery_radio_item_style, .user = &t}};
        const cui_state_backgrounds fills[] = {{.selected = &standard, .hovered = &hover},
                                               {.selected = &priority, .hovered = &hover},
                                               {0}};
        static cui_radio_group_background_workspace workspace;
        cui_radio_group_backgrounds backgrounds =
            background_frame ? (cui_radio_group_backgrounds){fills, 3, &workspace}
                             : (cui_radio_group_backgrounds){0};
        cui_radio_group_present_styled_v2(ui, cui_id_from(ui, "radio-group"), &t, items, 3,
                                          &radio_selected, &radio_group_state, radio_options,
                                          presentation, content, 3, styles,
                                          (cui_selection_handler){0}, backgrounds);
        for (size_t i = 0; i < 3; ++i)
            gallery_apply_control_cursor(items[i].id);
        if (control_surface_shadows)
            for (size_t i = 0; i < 3; i++)
                gallery_control_shadow(ui, parts[i].indicator,
                                       gallery_shadow_indicator_size(&t) / 2,
                                       radio_selected == items[i].id);
        if (radio_group_motion.next_wake_seconds > 0)
            next_wake =
                host_seconds + fmax(0, radio_group_motion.next_wake_seconds - cui_frame_time(ui));
        break;
    }
    case 5: {
        if (typed_slider.legacy) {
            cui_slider(ui, cui_id_from(ui, "slider"), &t, cui_string("Volume"), &slider, 0, 100, 1,
                       disabled);
            if (control_surface_shadows)
                gallery_control_shadow(ui, cui_slider_track_id(cui_id_from(ui, "slider")),
                                       t.radius == 0 ? 0 : 4, true);
            break;
        }
        if (!typed_slider.initialized)
            gallery_slider_reset();
        cui_id owner = cui_id_from(ui, "typed-slider");
        cui_styled_slider_model_options_v1 paint;
        cui_design_metrics slider_design;
        const float rem = cui_design_measure(design_size, t.font_size / 16, &slider_design)
                              ? slider_design.indicator_size
                              : 16;
        if (!cui_styled_slider_model_options_from_theme_v1(
                &t, rem,
                typed_slider.vertical ? CUI_SLIDER_MODEL_VERTICAL : CUI_SLIDER_MODEL_HORIZONTAL,
                &paint)) {
            typed_slider.render_status = CUI_STYLED_SLIDER_INVALID_ARGUMENT;
            typed_slider.wake = 0;
            cui_label(ui, &t, cui_string("Invalid Slider theme paint."));
            break;
        }
        paint.style.layout = CUI_SLIDER_STYLE_PARENT;
        if (reduced_motion)
            paint.flags |= CUI_STYLED_SLIDER_REDUCED_MOTION;
        cui_slider_model_options_v1 options = {
            .version = CUI_SLIDER_MODEL_V1,
            .struct_size = sizeof options,
            .flags = (disabled ? CUI_SLIDER_MODEL_DISABLED_BIT : 0) |
                     (typed_slider.reverse ? CUI_SLIDER_MODEL_REVERSE_FILL_BIT : 0),
            .orientation =
                typed_slider.vertical ? CUI_SLIDER_MODEL_VERTICAL : CUI_SLIDER_MODEL_HORIZONTAL,
            .domain = {typed_slider.logarithmic ? 1 : 0, 100, 1,
                       typed_slider.logarithmic ? CUI_SLIDER_MODEL_LOGARITHMIC
                                                : CUI_SLIDER_MODEL_LINEAR,
                       0},
            .name = cui_string("Selection"),
            .start_name = cui_string("Selection start"),
            .end_name = cui_string("Selection end")};
        cui_label(ui, &t, cui_string(typed_slider.kind ? "Controlled range" : "Controlled value"));
        cui_begin_box(
            ui, cui_id_from(ui, "typed-slider-area"),
            (cui_box){.width = typed_slider.vertical ? fmaxf(48, 1.5f * rem) : fmaxf(1, width - 48),
                      .height = typed_slider.vertical ? 180 : fmaxf(40, 1.5f * rem),
                      .fixed_width = true,
                      .fixed_height = true});
        cui_slider_model_handler_v1 handler = {gallery_slider_request, NULL};
        cui_styled_slider_model_result_v1 result;
        if (background_frame) {
            cui_background track, fill, start, end;
            (void)cui_background_make_solid((cui_background_color){.10f, .13f, .25f, 1}, &track);
            (void)cui_background_make_linear(
                CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, typed_slider.vertical ? 0 : 90,
                (cui_background_stop){{.04f, .48f, .83f, 1}, 0},
                (cui_background_stop){{.64f, .12f, .84f, 1}, 1}, &fill);
            (void)cui_background_make_solid((cui_background_color){.30f, .79f, .97f, 1}, &start);
            (void)cui_background_make_solid((cui_background_color){.80f, .48f, .98f, 1}, &end);
            const cui_styled_slider_backgrounds backgrounds = {
                .parts = {[CUI_SLIDER_BACKGROUND_TRACK] = {.normal = &track},
                          [CUI_SLIDER_BACKGROUND_FILL] = {.normal = &fill, .focused = &fill},
                          [CUI_SLIDER_BACKGROUND_START_THUMB] = {.normal = &start},
                          [CUI_SLIDER_BACKGROUND_END_THUMB] = {.normal = &end}}};
            result = cui_styled_slider_model_events_v2(
                ui, owner, typed_slider.confirmed, &typed_slider.model, &options,
                &typed_slider.presentation, &paint, handler, &backgrounds, NULL);
        } else {
            result = cui_styled_slider_model_events_v1(ui, owner, typed_slider.confirmed,
                                                       &typed_slider.model, &options,
                                                       &typed_slider.presentation, &paint, handler);
        }
        typed_slider.render_status = result.render_status;
        typed_slider.wake = result.next_wake_seconds;
        if (control_surface_shadows && !disabled &&
            result.render_status == CUI_STYLED_SLIDER_RENDER_OK) {
            cui_slider_style_plan_v1 plan;
            if (cui_slider_style_resolve_v1(&paint.style, &plan))
                gallery_control_shadow(
                    ui, cui_base_slider_model_part_id_v1(owner, CUI_SLIDER_MODEL_TRACK),
                    fminf(plan.full_radius, plan.track_extent / 2), true);
        }
        cui_end_box(ui);
        char status[160];
        if (result.render_status == CUI_STYLED_SLIDER_UNSUPPORTED)
            cui_label(ui, &t, cui_string("Resolved gradient paint requires a supported V2 host."));
        if (typed_slider.kind)
            snprintf(status, sizeof status, "Owner: %.0f to %.0f | accepted %u",
                     typed_slider.confirmed.start, typed_slider.confirmed.end,
                     typed_slider.accepted);
        else
            snprintf(status, sizeof status, "Owner: %.0f | accepted %u", typed_slider.confirmed.end,
                     typed_slider.accepted);
        cui_label(ui, &t, cui_string(status));
        if (typed_slider.has_request) {
            static const char *phases[] = {"BEGIN", "UPDATE", "COMMIT", "CANCEL"};
            snprintf(status, sizeof status, "%s current %.0f / %.0f; requested %.0f / %.0f",
                     phases[typed_slider.last.phase], typed_slider.last.current.start,
                     typed_slider.last.current.end, typed_slider.last.requested.start,
                     typed_slider.last.requested.end);
            cui_label(ui, &t, cui_string(status));
        }
        if (typed_slider.wake > 0) {
            double deadline = host_seconds + fmax(0, typed_slider.wake - cui_frame_time(ui));
            if (!next_wake || deadline < next_wake)
                next_wake = deadline;
        }
        break;
    }
    case 6: {
        cui_begin_box(ui, 0,
                      (cui_box){.width = fmaxf(0, fminf(280, width - 48)), .fixed_width = true});
        cui_input_result result = cui_input_ex(
            ui, cui_id_from(ui, "input"), &t,
            cui_string(input_mode == 7   ? "Phone number"
                       : input_mode == 8 ? "Amount"
                       : input_mode == 9 ? "Unicode name"
                       : input_mode >= 4 ? "Password"
                                         : "Display name"),
            gallery_input_model(), &input_state,
            (cui_input_options){
                .disabled = disabled,
                .masked = input_mode == 4 || input_mode == 6,
                .clipboard = &gallery_edit_clipboard,
                .content_type = input_mode == 6 ? CUI_TEXT_INPUT_PURPOSE_NEW_PASSWORD
                                : input_mode >= 4 && input_mode <= 6
                                    ? CUI_TEXT_INPUT_PURPOSE_PASSWORD
                                    : CUI_TEXT_INPUT_PURPOSE_UNSPECIFIED,
                .format = input_mode == 7   ? (cui_edit_format){.kind = CUI_EDIT_FORMAT_PATTERN,
                                                                .pattern = {"(999) 999-9999", 14}}
                          : input_mode == 8 ? (cui_edit_format){.kind = CUI_EDIT_FORMAT_NUMBER,
                                                                .has_separator = true,
                                                                .separator = ',',
                                                                .fraction_limited = true,
                                                                .fraction_digits = 2}
                                            : (cui_edit_format){0},
                .format_workspace = input_mode == 7 || input_mode == 8
                                        ? (cui_edit_workspace){input_format_workspace,
                                                               sizeof input_format_workspace}
                                        : (cui_edit_workspace){0},
                .readonly = input_mode == 1,
                .validate = input_mode == 3 ? gallery_name_acceptance : NULL,
                .matcher = input_mode == 9 ? gallery_input_regex_matcher() : (cui_text_match){0},
                .normalization = input_mode == 3 || input_mode == 9
                                     ? CUI_EDIT_NORMALIZE_SINGLE_LINE_CRLF
                                     : CUI_EDIT_NORMALIZE_NONE,
                .required = input_mode == 2,
                .invalid = input_mode == 2,
                .size = (cui_input_size)control_size,
                .design_size = design_size,
                .width = -1});
        cui_end_box(ui);
        if (result.rejected)
            input_rejected = true;
        else if (result.changed)
            input_rejected = false;
        if (input_mode == 3)
            cui_label(ui, &t,
                      cui_string(input_rejected
                                     ? "Number rejected; your name is unchanged."
                                     : "Names can contain Unicode text, but no digits."));
        if (input_mode == 9)
            cui_label(ui, &t,
                      cui_string(input_rejected
                                     ? "Regex rejected; your name is unchanged."
                                     : "Unicode letters and spaces only · real regex provider."));
        if (input_mode == 7 || input_mode == 8)
            cui_label(ui, &t,
                      cui_string(input_mode == 7 ? "Select all and type 4155550123: (415) 555-0123."
                                                 : "Select all and type 12345.678: 12,345.67."));
        break;
    }
    case 60: {
        message_demo_disabled = disabled != 0;
        cui_message_body body = {
            .slot = {.present = true, .text = cui_string("Can you review the release notes?")},
            .typed_bubble = true,
            .bubble = (cui_bubble_variant)message_variant};
        cui_message_options options = cui_message_options_default();
        options.width = width - 48;
        options.max_bubble_width = fminf(280, width - 88);
        options.alignment = (cui_message_alignment)message_alignment;
        options.role = CUI_ROLE_LISTITEM;
        options.name = cui_string("Workspace conversation");
        options.avatar =
            (cui_message_slot){.present = message_avatar,
                               .width = 32,
                               .height = 32,
                               .render = message_avatar ? gallery_message_avatar : NULL};
        options.header = (cui_message_slot){
            .present = true, .render = message_header, .inset = (cui_message_inset)message_inset};
        options.footer = (cui_message_slot){
            .present = true, .render = message_footer, .inset = (cui_message_inset)message_inset};
        options.body = &body;
        options.body_count = 1;
        cui_begin_message_group(ui, cui_id_from(ui, "message-group"), width - 48, 16);
        if (message_large_type)
            (void)cui_set_text_defaults_v2(
                ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FAMILY |
                                                     CUI_TEXT_DEFAULT_FONT_SIZE |
                                                     CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                           .style = {.family = 2},
                                           .font_size = 18,
                                           .line_height = 26});
        cui_message(ui, cui_id_from(ui, "message"), &t, options);
        cui_message_body reply = {
            .slot = {.present = true, .text = cui_string("Looks good. I'll ship the update.")},
            .typed_bubble = true,
            .bubble = CUI_BUBBLE_FILLED};
        options.alignment = message_alignment ? CUI_MESSAGE_START : CUI_MESSAGE_END;
        options.name = cui_string("Reply from Jamie Chen");
        options.avatar.user = (void *)(uintptr_t)1;
        options.header.user = (void *)(uintptr_t)1;
        options.body = &reply;
        options.footer = (cui_message_slot){.present = true,
                                            .text = cui_string("09:32 · Read"),
                                            .inset = (cui_message_inset)message_inset};
        cui_message(ui, cui_id_from(ui, "message-reply"), &t, options);
        cui_end_message_group(ui);
        if (renderer_fixture_enabled)
            gallery_paint_renderer_fixture(ui);
        break;
    }
    case 61: {
        cui_begin_box(ui, cui_id_from(ui, "conversation-actions"), (cui_box){.gap = t.gap});
        if (cui_button(ui, cui_id_from(ui, "conversation-append"), &t, cui_string("Add message"),
                       conversation_count >= 256))
            conversation_mutation = 1;
        if (cui_button(ui, cui_id_from(ui, "conversation-prepend"), &t,
                       cui_string("Prepend earlier"), conversation_count >= 256))
            conversation_mutation = 2;
        if (cui_button(ui, cui_id_from(ui, "conversation-remove"), &t, cui_string("Remove first"),
                       conversation_count == 0))
            conversation_mutation = 3;
        cui_end_box(ui);
        cui_message_scroller_options options = cui_message_scroller_options_default();
        options.width = width - 48;
        options.height = 300;
        options.scrollbar = message_scrollbar;
        options.bottom_fade = true;
        options.fade_color = t.background;
        options.now_seconds = host_seconds;
        options.reduced_motion = reduced_motion;
        options.jump_width = 148;
        options.jump_content.text = cui_string("Latest");
        cui_background hover = {0};
        const bool has_hover = cui_background_make_solid(
            cui_background_color_from_srgba8(t.buttons[CUI_THEME_BUTTON_SECONDARY].hover), &hover);
        const cui_message_scroller_jump_style jump = {
            .surface = {.backgrounds = {.hovered = has_hover ? &hover : NULL},
                        .focus_mode = CUI_BUTTON_FOCUS_OUTER_RING},
            .icon = cui_string("arrow-down"),
        };
        conversation_rendered = 0;
        conversation_result = cui_message_scroller_with_jump_style(
            ui, cui_id_from(ui, "conversation"), &t, conversation, conversation_row, NULL, options,
            &jump);
        next_wake = conversation_result.next_wake_seconds;
        break;
    }
    case 62: {
        cui_image_options options = cui_image_options_default();
        options.geometry = (cui_image_geometry){280, 160, 0, (cui_image_fit)image_fit};
        options.corners = (cui_corner_radii){18, 4, 18, 4};
        options.grayscale = image_grayscale != 0;
        options.opacity = image_half_opacity ? .5f : 1;
        options.description = cui_string("Workspace preview image");
        options.loading = gallery_image_placeholder;
        options.fallback = gallery_image_placeholder;
        options.clock = (cui_image_clock){true, true, reduced_motion, host_seconds};
        image_result = cui_image(ui, cui_id_from(ui, "image-story"), &image_state,
                                 (cui_image_source){.kind = CUI_IMAGE_ASSET,
                                                    .name = cui_string("workspace-preview"),
                                                    .identity = (unsigned)image_mode + 1},
                                 gallery_image_loader, NULL, options);
        next_wake = image_result.next_wake_seconds;
        break;
    }
    case 63: {
        if (attachment_composed) {
            draw_attachment_with_slots(ui, cui_id_from(ui, "attachment-custom-slots"), &t,
                                       &attachment_slots, width - 48, attachment_vertical != 0,
                                       design_size, disabled != 0);
            break;
        }
        cui_attachment_group_options options = cui_attachment_group_options_default();
        options.scrollbar_theme = &t;
        options.width = width - 48;
        options.height = 0;
        options.gap = 12;
        options.edge_fade = true;
        options.now_seconds = host_seconds;
        options.reduced_motion = reduced_motion;
        options.children = gallery_attachment_cards;
        attachment_group_result = cui_attachment_group(ui, cui_id_from(ui, "attachment-group"),
                                                       &attachment_group_state, options);
        next_wake = attachment_group_result.next_wake_seconds;
        break;
    }
    case 59: {
        cui_shimmer_options options = cui_shimmer_options_default();
        options.now_seconds = host_seconds - shimmer_started;
        options.duration = 1.2;
        options.reverse = shimmer_mode == 1;
        options.once = shimmer_mode == 2;
        options.absolute_spread = shimmer_mode == 3;
        options.spread = shimmer_mode == 3 ? 48 : .3f;
        options.font_size = 24;
        options.max_width = width - 48;
        options.role = CUI_ROLE_STATUS;
        options.reduced_motion = reduced_motion;
        cui_shimmer_plan plan;
        if (cui_base_shimmer(options, &plan) && plan.next_wake_seconds > 0)
            next_wake = shimmer_started + plan.next_wake_seconds;
        cui_begin_box(ui, cui_id_from(ui, "shimmer-text-style"), (cui_box){0});
        cui_set_text_defaults_v2(
            ui,
            (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                   .line_height = 32,
                                   .style = {.weight = CUI_TEXT_WEIGHT_MEDIUM}});
        cui_shimmer_text(ui, cui_id_from(ui, "shimmer"), &t, &shimmer_state,
                         cui_string("Preparing your workspace"), options);
        cui_end_box(ui);
        break;
    }
    case 58: {
        if (cui_button(ui, cui_id_from(ui, "notification-add"), &t, cui_string("Add notification"),
                       disabled || notification_state.count >= 8))
            notification_pushes = 1;
        if (cui_button(ui, cui_id_from(ui, "notification-three"), &t,
                       cui_string("Add three alerts"), disabled || notification_state.count > 5))
            notification_pushes = 3;
        if (cui_button(ui, cui_id_from(ui, "notification-clear"), &t, cui_string("Dismiss alerts"),
                       disabled || notification_state.count == 0))
            notification_clear = true;
        if (cui_button(ui, cui_id_from(ui, "notification-plain"), &t,
                       cui_string("Add persistent notice"),
                       disabled || notification_state.count >= 8)) {
            notification_plain = true;
        }
        notification_state.settings.reduced_motion = reduced_motion;
        cui_notification_advance result;
        cui_id notification_id = cui_id_from(ui, "notifications");
        if (notification_typography) {
            cui_begin_box(ui, cui_id_from(ui, "notification-type"), (cui_box){0});
            (void)cui_set_text_defaults_v2(
                ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                     CUI_TEXT_DEFAULT_FAMILY |
                                                     CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                           .font_size = 20,
                                           .line_height = 28,
                                           .style = {.family = 2}});
        }
        if (cui_notifications_with_events(
                ui, notification_id, &t, &notification_state, (cui_rect){0, 0, width, height},
                host_seconds, true,
                (cui_notification_handlers){
                    .activation = {notification_activation_observed, &notification_feedback},
                    .close = {notification_close_observed, &notification_feedback}},
                &result))
            next_wake = result.next_wake_seconds;
        if (notification_typography)
            cui_end_box(ui);
        if (notification_feedback.length) {
            cui_id status_id = cui_id_from(ui, "notification-close-status");
            cui_begin_box(ui, status_id, (cui_box){.width = -1});
            cui_interact(ui, status_id, CUI_ROLE_STATUS, notification_feedback, false, false, 0);
            cui_label(ui, &t, notification_feedback);
            cui_end_box(ui);
        }
        break;
    }
    case 56: {
        cui_tag_options options = {.variant = (cui_tag_variant)tag_variant,
                                   .size = (cui_status_size)gallery_xsmall_second_size(),
                                   .design_size = design_size,
                                   .outline = tag_outline,
                                   .pill = tag_pill,
                                   .background = {29, 100, 220, 255},
                                   .foreground = {255, 255, 255, 255},
                                   .border = {19, 70, 150, 255}};
        cui_tag_named_palette((cui_status_color)tag_color,
                              t.background.r + t.background.g + t.background.b < 384,
                              &options.palette);
        cui_tag(ui, cui_id_from(ui, "workspace-tag"), &t, cui_string("Workspace"), options);
        cui_tag(ui, cui_id_from(ui, "reviewed-tag"), &t, cui_string("Reviewed"),
                (cui_tag_options){
                    .variant = CUI_TAG_SUCCESS, .outline = true, .design_size = design_size});
        cui_tag_style style;
        cui_id rich_id = cui_id_from(ui, "rich-tag");
        if (cui_begin_tag(ui, rich_id, &t, options, &style)) {
            cui_begin_box(
                ui, 0,
                (cui_box){.width = 6, .height = 6, .radius = 3, .background = style.foreground});
            cui_end_box(ui);
            cui_text(ui, cui_string("  Rich content"), style.font_size, style.foreground);
            cui_end_tag(ui, rich_id, &style);
        }
        break;
    }
    case 57: {
        cui_marker_child children[] = {
            {.kind = CUI_MARKER_ICON, .width = 16, .render = marker_icon_content},
            {.kind = CUI_MARKER_TEXT, .text = cui_string("Synchronizing workspace")},
            {.kind = CUI_MARKER_CONTENT,
             .width = cui_measure_text(ui, cui_string("3 tasks"), t.font_size).width,
             .render = marker_content}};
        size_t first = marker_icon ? 0 : 1;
        cui_id id = cui_id_from(ui, "workspace-marker");
        cui_marker_options options = {.variant = (cui_marker_variant)marker_variant,
                                      .alignment = (cui_marker_alignment)marker_alignment,
                                      .loading_style = marker_loading == 2 ? CUI_MARKER_SHIMMER
                                                                           : CUI_MARKER_SPINNER,
                                      .loading = marker_loading != 0,
                                      .reduced_motion = reduced_motion,
                                      .role = CUI_ROLE_STATUS,
                                      .name = cui_string("Workspace synchronization"),
                                      .width = width - 48,
                                      .now_seconds = host_seconds,
                                      .duration = 2,
                                      .shimmer_spread = .3f};
        cui_marker_plan plan;
        if (cui_base_marker(options, children + first, 3 - first, &plan))
            next_wake = plan.next_wake_seconds;
        cui_marker(ui, id, &t, &marker_state, children + first, 3 - first, options);
        cui_set_semantic_details(ui, id, (cui_semantic_details){.busy = marker_loading != 0});
        cui_label(ui, &t, cui_string("Typed text, rich content and optional icon."));
        break;
    }
    case 55: {
        cui_label(ui, &t, cui_string("Enter a six-digit verification code."));
        otp_state.masked = otp_masked;
        cui_otp_result result =
            cui_otp(ui, cui_id_from(ui, "verification-code"), &t, &otp_state,
                    (cui_otp_options){.name = cui_string("Verification code"),
                                      .groups = (size_t)otp_groups,
                                      .size = (cui_otp_size)gallery_xsmall_second_size(),
                                      .design_size = design_size,
                                      .disabled = disabled,
                                      .now_seconds = host_seconds});
        next_wake = result.next_wake_seconds;
        otp_completions += (int)result.complete_count;
        if (cui_button(ui, cui_id_from(ui, "otp-reset"), &t, cui_string("Clear code"), disabled)) {
            cui_otp_set_value(&otp_state, cui_string(""));
            redraw = true;
        }
        char status[96];
        snprintf(status, sizeof(status), "%zu of 6 digits; completions: %d",
                 cui_otp_count(&otp_state), otp_completions);
        cui_id status_id = cui_id_from(ui, "otp-status");
        cui_begin_box(ui, status_id, (cui_box){.width = -1});
        cui_interact(ui, status_id, CUI_ROLE_STATUS, cui_string(status), false, false, 0);
        cui_label(ui, &t, cui_string(status));
        cui_end_box(ui);
        break;
    }
    case 54: {
        const bool scoped = group_mode == 5;
        cui_id action = cui_id_from(ui, "group-open");
        cui_id group_id = cui_id_from(ui, "address-group");
        cui_id input_id = cui_id_from(ui, "address-input");
        const cui_input_group_addon addons[] = {
            {.id = cui_id_from(ui, "group-prefix"),
             .alignment = CUI_INPUT_GROUP_INLINE_START,
             .label = cui_string("https://"),
             .width = scoped ? 0 : 64},
            {.id = cui_id_from(ui, "group-suffix"),
             .alignment = CUI_INPUT_GROUP_INLINE_END,
             .label = cui_string(".example.com"),
             .width = scoped ? 0 : 112},
            {.id = action,
             .alignment = CUI_INPUT_GROUP_INLINE_END,
             .kind = CUI_INPUT_GROUP_BUTTON,
             .variant = CUI_INPUT_GROUP_PRIMARY,
             .label = cui_string(scoped ? "Open" : "Open address"),
             .width = scoped ? 0 : 56,
             .render = group_mode == 3 || scoped ? NULL : gallery_group_action_content,
             .loading = group_mode == 3},
            {.id = cui_id_from(ui, "group-title"),
             .alignment = CUI_INPUT_GROUP_BLOCK_START,
             .label = cui_string("Workspace address"),
             .width = 190},
            {.id = cui_id_from(ui, "group-help"),
             .alignment = CUI_INPUT_GROUP_BLOCK_END,
             .label = cui_string("Click Open to continue"),
             .width = 260}};
        if (scoped) {
            cui_begin_box(ui, 0, (cui_box){.width = -1});
            (void)cui_set_text_defaults_v2(
                ui, (cui_text_defaults_v2){
                        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT |
                                  CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT,
                        .font_size = 20,
                        .line_height = 30,
                        .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD}});
        }
        cui_input_group_result result = cui_input_group(
            ui, group_id, input_id, &t, group_edit, &group_state, addons, group_mode == 4 ? 5 : 3,
            (cui_input_group_options){.width = width > 460 ? 400 : width - 48,
                                      .size = (cui_form_size)gallery_xsmall_second_size(),
                                      .design_size = design_size,
                                      .name = cui_string("Workspace address"),
                                      .placeholder = cui_string("workspace"),
                                      .input = {.disabled = disabled || group_mode == 2,
                                                .readonly = group_mode == 1,
                                                .clipboard = &gallery_edit_clipboard}});
        if (scoped)
            cui_end_box(ui);
        if (result.activated_addon == action)
            group_actions++;
        if (result.input.changed)
            redraw = true;
        char status[160];
        snprintf(status, sizeof(status), "Address: https://%s.example.com; opens: %d", group_buffer,
                 group_actions);
        cui_id status_id = cui_id_from(ui, "group-status");
        cui_begin_box(ui, status_id, (cui_box){.width = -1});
        cui_interact(ui, status_id, CUI_ROLE_STATUS, cui_string(status), false, false, 0);
        cui_label(ui, &t, cui_string(status));
        cui_end_box(ui);
        break;
    }
    case 53: {
        bool readonly = form_mode == 2;
        bool field_disabled = disabled || form_mode == 3;
        bool name_invalid = !form_name_buffer[0], email_invalid = !form_email_valid();
        gallery_form_control controls[] = {
            {cui_id_from(ui, "form-name"), form_name_edit, &form_name_state, "Name", field_disabled,
             readonly, name_invalid},
            {cui_id_from(ui, "form-email"), form_email_edit, &form_email_state, "Work email",
             field_disabled, readonly, email_invalid}};
        const cui_form_field fields[] = {
            {.id = cui_id_from(ui, "form-name-field"),
             .control = controls[0].id,
             .label = cui_string("Name"),
             .description = cui_string("Shown to other workspace members."),
             .error = cui_string("Enter a name."),
             .required = true,
             .invalid = name_invalid,
             .disabled = field_disabled,
             .readonly = readonly,
             .render_control = form_control,
             .user = &controls[0]},
            {.id = cui_id_from(ui, "form-email-field"),
             .control = controls[1].id,
             .label = cui_string("Work email"),
             .description = cui_string("Used for workspace notifications."),
             .error = cui_string("Enter an address containing @ and a dot."),
             .required = true,
             .invalid = email_invalid,
             .disabled = field_disabled,
             .readonly = readonly,
             .render_control = form_control,
             .user = &controls[1]}};
        bool save_disabled = field_disabled || readonly;
        const float available = width - 48;
        const float label_width = 184;
        const bool side_by_side =
            form_large_type &&
            cui_responsive_fits(cui_responsive_query(available, NULL), label_width, 232, 12);
        cui_begin_box(ui, 0, (cui_box){.width = available, .fixed_width = true});
        if (form_large_type) {
            (void)cui_set_text_defaults_v2(
                ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FAMILY |
                                                     CUI_TEXT_DEFAULT_FONT_SIZE |
                                                     CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                           .style = {.family = 2},
                                           .font_size = 24,
                                           .line_height = 29});
        }
        cui_form(ui, cui_id_from(ui, "profile-form"), &t, fields, 2,
                 (cui_form_options){.width = -1,
                                    .columns = !form_large_type && width > 580 ? 2 : 1,
                                    .horizontal_labels = side_by_side,
                                    .label_width = label_width,
                                    .size = (cui_form_size)gallery_xsmall_second_size(),
                                    .design_size = design_size,
                                    .name = cui_string("Profile form"),
                                    .render_footer = form_footer,
                                    .footer_user = &save_disabled});
        cui_end_box(ui);
        cui_id status_id = cui_id_from(ui, "form-status");
        cui_begin_box(ui, status_id, (cui_box){.width = -1});
        cui_interact(ui, status_id, CUI_ROLE_STATUS, cui_string(form_status), false, false, 0);
        cui_label(ui, &t, cui_string(form_status));
        cui_end_box(ui);
        break;
    }
    case 7: {
        cui_label_source(ui, &t,
                         (cui_label_options){.primary = cui_string("Workspace"),
                                             .secondary = cui_string("Ready to collaborate"),
                                             .has_secondary = true,
                                             .semantic_id = cui_id_from(ui, "label-secondary")});
        cui_label_source(
            ui, &t,
            (cui_label_options){.primary = cui_string("Unicode highlight: CAFÉ and café"),
                                .highlight = cui_string("café"),
                                .semantic_id = cui_id_from(ui, "label-highlight")});
        cui_label_source(ui, &t,
                         (cui_label_options){.primary = cui_string("Private workspace"),
                                             .masked = true,
                                             .semantic_id = cui_id_from(ui, "label-masked")});
        const float paragraph_width = fminf(108, width - 80);
        if (paragraph_width >= 72) {
            cui_begin_box(ui, 0, (cui_box){.row = width >= 320, .gap = 16});
            for (size_t i = 0; i < 2; ++i) {
                cui_begin_box(ui, 0,
                              (cui_box){.gap = 6,
                                        .padding = 8,
                                        .radius = 6,
                                        .border = t.border,
                                        .border_width = 1});
                cui_text(ui, cui_string(i ? "Break anywhere" : "Word wrapping"), 12, t.muted);
                cui_begin_box(ui, 0,
                              (cui_box){.width = paragraph_width,
                                        .height = paragraph_width < 108 ? 88 : 66,
                                        .clip = true});
                (void)cui_text_paragraph(
                    ui, cui_string("Sync workspace now"),
                    (cui_text_paragraph_options){.font_size = 16,
                                                 .line_height = 22,
                                                 .wrap = i ? CUI_TEXT_WRAP_ANYWHERE
                                                           : CUI_TEXT_WRAP_WORDS,
                                                 .paint.color = t.text});
                cui_end_box(ui);
                cui_end_box(ui);
            }
            cui_end_box(ui);
        }
        const float preview_width = fminf(560, width - 48);
        if (preview_width > 0) {
            (void)cui_text_ellipsis_v2(
                ui, cui_id_from(ui, "label-filename"),
                cui_string("Workspace release notes and team review checklist.md"),
                (cui_text_ellipsis_options_v2){.width = preview_width,
                                               .font_size = 16,
                                               .line_height = 24,
                                               .alignment = CUI_TEXT_ALIGN_START,
                                               .paint.color = t.text});
            (void)cui_text_clamp(
                ui, cui_id_from(ui, "label-summary"),
                cui_string("Review workspace settings, verify shared access, and ask the team "
                           "to approve the release notes."),
                (cui_text_clamp_options){.width = preview_width,
                                         .font_size = 16,
                                         .line_height = 24,
                                         .paint.color = t.text,
                                         .max_lines = 2});
            cui_text(ui, cui_string("Right-to-left preview"), 12, t.muted);
            (void)cui_text_ellipsis_v2(
                ui, cui_id_from(ui, "label-rtl-preview"),
                cui_string("123\xe2\x80\xa8"
                           "مراجعة المستند"),
                (cui_text_ellipsis_options_v2){.width = preview_width,
                                               .font_size = 16,
                                               .line_height = 24,
                                               .alignment = CUI_TEXT_ALIGN_START,
                                               .paint.color = t.text});
        }
        break;
    }
    case 8: {
        badge_disabled = disabled != 0;
        if (badge_layout == 2) {
            cui_begin_box(ui, cui_id_from(ui, "badge-text-labels"),
                          (cui_box){.gap = 8, .align_x = CUI_ALIGN_START});
            (void)cui_set_text_defaults_v2(
                ui, (cui_text_defaults_v2){
                        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                  CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
                        .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                        .font_size = 20,
                        .line_height = 28});
            cui_badge(ui, cui_id_from(ui, "in-review"), &t, cui_string("In review"));
            (void)cui_badge_label_sized(ui, cui_id_from(ui, "ready"), &t, cui_string("Ready"),
                                        design_size);
            cui_end_box(ui);
            break;
        }
        if (badge_layout == 0) {
            badge_inbox_photo photos[3];
            for (unsigned i = 0; i < 3; i++)
                photos[i] = (badge_inbox_photo){gallery_avatar_source(i), &avatar_images[i]};
            badge_inbox_draw(ui, "badge-support-inbox", &t, &badge_inbox_example, photos,
                             width - 48, badge_disabled);
            break;
        }
        cui_label(ui, &t, cui_string("Counts, overflow, dot and SVG icon badges on any content."));
        const char *names[] = {"Inbox", "Alerts", "Online", "Profile", "Quiet", "Custom icon"};
        for (unsigned i = 0; i < 6; i++) {
            cui_badge_options options = cui_badge_defaults();
            options.size = (cui_control_size)control_size;
            options.design_size = design_size;
            options.count = i == 0 ? badge_count : i == 1 ? 125 : 0;
            options.variant = i == 2 ? CUI_BADGE_DOT : i == 3 ? CUI_BADGE_ICON : CUI_BADGE_COUNT;
            options.icon = cui_string("check");
            if (i == 5) {
                options.variant = CUI_BADGE_ICON;
                options.name = cui_string("Configured artwork");
                cui_badge_icon_content artwork = {
                    .state = &badge_artwork,
                    .options = {.size = CUI_ICON_CUSTOM,
                                .custom_size = 13,
                                .custom_color = true,
                                .color = {255, 214, 100, 220},
                                .custom_transform = true,
                                .transform = cui_icon_rotation(.35f)}};
                cui_badge_result result =
                    cui_badge_with_icon(ui, cui_id_from(ui, names[i]), &t, options, &artwork,
                                        gallery_badge_content, (void *)names[i]);
                if (!result.submitted || result.icon_error != CUI_ICON_OK)
                    cui_label(ui, &t, cui_string("Custom icon could not be prepared."));
            } else {
                cui_badge_ex(ui, cui_id_from(ui, names[i]), &t, options, gallery_badge_content,
                             (void *)names[i]);
            }
        }
        break;
    }
    case 9: {
        cui_progress_options options = cui_progress_defaults();
        options.indeterminate = progress_indeterminate;
        options.reduced_motion = reduced_motion;
        options.now_seconds = host_seconds;
        options.size = (cui_control_size)control_size;
        options.design_size = design_size;
        options.motion = &progress_motion;
        if (progress_shape) {
            cui_progress_circle_options circle = cui_progress_circle_defaults();
            circle.progress = options;
            circle.diameter = progress_shape == 2 ? 64 : 0;
            if (design_size && progress_shape == 2) {
                cui_design_metrics metrics;
                if (cui_design_measure(design_size, t.font_size / 16, &metrics))
                    circle.diameter = 2 * metrics.control_height;
            }
            cui_progress_circle(ui, cui_id_from(ui, "progress"), &t, slider / 100,
                                &progress_circle_state, circle,
                                progress_shape == 2 ? gallery_progress_content : NULL, &slider);
        } else {
            cui_progress_backgrounds brushes = {0};
            cui_background track, fill;
            if (background_frame &&
                cui_background_make_solid((cui_background_color){.12f, .15f, .25f, 1}, &track) &&
                cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
                                           (cui_background_stop){{.03f, .58f, .77f, 1}, 0},
                                           (cui_background_stop){{.64f, .12f, .82f, 1}, 1}, &fill))
                brushes = (cui_progress_backgrounds){.track = &track, .fill = &fill};
            (void)cui_progress_ex_v2(ui, cui_id_from(ui, "progress"), &t, slider / 100,
                                     width > 360 ? 300 : width - 48, options, brushes);
        }
        if (cui_slider(ui, cui_id_from(ui, "progress-control"), &t, cui_string("Progress"), &slider,
                       0, 100, 1, disabled))
            cui_invalidate(ui);
        break;
    }
    case 10:
        cui_label(ui, &t, cui_string("Before the separator"));
        cui_separator(ui, cui_id_from(ui, "separator"), &t, width - 48);
        cui_label(ui, &t, cui_string("After the separator"));
        break;
    case 11: {
        cui_label(ui, &t, cui_string("Themes are reusable design tokens"));
        cui_label(ui, &t,
                  cui_string("Use the palette button in the website header to switch themes."));
        const char *names[] = {"Background", "Surface", "Text", "Primary", "Border", "Focus"};
        cui_color colors[] = {t.background, t.surface, t.text, t.primary, t.border, t.focus};
        for (unsigned row = 0; row < 3; row++) {
            cui_push_id(ui, names[row * 2]);
            cui_begin_box(ui, cui_id_from(ui, "token-row"),
                          (cui_box){.row = true, .width = width - 48, .gap = 12});
            for (unsigned column = 0; column < 2; column++) {
                unsigned token = row * 2 + column;
                cui_push_id(ui, names[token]);
                cui_begin_box(ui, cui_id_from(ui, "token"),
                              (cui_box){.row = true,
                                        .width = (width - 60) / 2,
                                        .height = 28,
                                        .gap = 8,
                                        .align_y = CUI_ALIGN_CENTER});
                cui_begin_box(ui, cui_id_from(ui, token ? "token-swatch" : "background-swatch"),
                              (cui_box){.width = 24,
                                        .height = 24,
                                        .radius = t.radius,
                                        .background = colors[token],
                                        .border = t.border,
                                        .border_width = 1});
                cui_end_box(ui);
                cui_label(ui, &t, cui_string(names[token]));
                cui_end_box(ui);
                cui_pop_id(ui);
            }
            cui_end_box(ui);
            cui_pop_id(ui);
        }
        cui_label(ui, &t,
                  cui_string("The same controls inherit the colors, font size and corner radius."));
        cui_text_ex(ui, cui_string("Semibold heading"), 24, t.text, 30,
                    (cui_text_style){.weight = CUI_TEXT_WEIGHT_SEMIBOLD});
        cui_text_ex(ui, cui_string("Italic emphasis"), 14, t.muted, 20,
                    (cui_text_style){.italic = true});
        cui_text_ex(ui, cui_string("Monospace code"), 14, t.text, 20,
                    (cui_text_style){.monospace = true});
        cui_button(ui, cui_id_from(ui, "theme-button"), &t, cui_string("Primary action"), disabled);
        cui_badge(ui, cui_id_from(ui, "theme-badge"), &t, cui_string("Surface / primary"));
        cui_begin_box(ui, cui_id_from(ui, "shape-samples"),
                      (cui_box){.width = width - 48, .height = 64, .row = true, .gap = 24});
        cui_begin_box(ui, cui_id_from(ui, "shape-sample"),
                      (cui_box){.width = 120,
                                .height = 64,
                                .background = {29, 100, 220, 255},
                                .border = {240, 150, 20, 255},
                                .custom_corners = true,
                                .corner_radii = {24, 0, 0, 18},
                                .custom_border_edges = true,
                                .border_edges = {0, 8, 4, 0}});
        cui_end_box(ui);
        cui_begin_box(ui, cui_id_from(ui, "shadow-shape-sample"),
                      (cui_box){.width = 120,
                                .height = 64,
                                .background = {29, 100, 220, 255},
                                .border = {240, 150, 20, 255},
                                .custom_corners = true,
                                .corner_radii = {24, 0, 0, 18},
                                .custom_border_edges = true,
                                .border_edges = {0, 8, 4, 0}});
        const cui_box_shadow shape_depth[] = {
            {.layer = {.offset_y = 3, .sigma = 3, .color = {0, 0, 0, 64}},
             .kind = CUI_BOX_SHADOW_DROP},
            {.layer = {.offset_y = 1, .sigma = 2, .spread = 2, .color = {0, 0, 0, 96}},
             .kind = CUI_BOX_SHADOW_INSET}};
        cui_set_box_shadows(ui, shape_depth, 2, (cui_corner_radii){24, 0, 0, 18});
        cui_end_box(ui);
        cui_end_box(ui);
        for (unsigned focusable = 0; focusable < 2; focusable++) {
            cui_id id = cui_id_from(ui, focusable ? "focusable-log" : "passive-log");
            cui_str name =
                cui_string(focusable ? "Focusable semantic log" : "Passive semantic log");
            cui_begin_box(ui, id,
                          (cui_box){.width = width - 48,
                                    .height = 30,
                                    .padding = 5,
                                    .border = cui_focused(ui) == id ? t.focus : t.border,
                                    .border_width = 1});
            cui_interact(ui, id, CUI_ROLE_LOG, name, false, false, 0);
            cui_set_semantic_details(ui, id, (cui_semantic_details){.focusable = focusable != 0});
            cui_set_tab_stop(ui, id, focusable != 0);
            cui_text(ui, name, t.font_size, t.text);
            cui_end_box(ui);
        }
        gallery_effect_preview(&t, width);
        cui_label(ui, &t, cui_string("Typography"));
        const bool flow_typography = gallery_typography_paragraph();
        const bool line_gradient = typography_paint_mode == 5;
        const float line_height = gallery_typography_line_height();
        const cui_text_align align = typography_alignment >= 0
                                         ? (cui_text_align)typography_alignment
                                     : line_gradient ? CUI_TEXT_ALIGN_CENTER
                                                     : CUI_TEXT_ALIGN_LEFT;
        cui_begin_box(
            ui, cui_id_from(ui, "typography-sample"),
            (cui_box){.width = width - 48,
                      .height = flow_typography ? 0 : fmaxf(typography_size * 1.5f, line_height),
                      .row = typography_paint_mode == 2,
                      .gap = 10,
                      .clip = true});
        const cui_text_style typography_style = {.family = typography_family,
                                                 .weight = (cui_text_weight)typography_weight,
                                                 .italic = typography_italic,
                                                 .letter_spacing = typography_tracking};
        const cui_text_gradient_stop stops[] = {{0, {244, 40, 90, 255}}, {1, {30, 90, 250, 255}}};
        const cui_text_paint gradient = {
            .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1, .stops = stops, .stop_count = 2};
        if (flow_typography) {
            cui_text_paint paint = gradient;
            if (line_gradient) {
                paint.x1 = 0;
                paint.y1 = 1;
                paint.anchor = CUI_TEXT_ANCHOR_LINE;
            } else if (typography_paint_mode == 3)
                paint = (cui_text_paint){.color = t.text};
            cui_text_paragraph(ui, cui_string(gallery_typography_sample()),
                               (cui_text_paragraph_options){.font_size = typography_size,
                                                            .line_height = line_height,
                                                            .style = typography_style,
                                                            .wrap = typography_wrap,
                                                            .alignment = align,
                                                            .paint = paint});
        } else if (typography_paint_mode == 2) {
            const cui_str title = cui_string(typography_title);
            const cui_text_ellipsis_options label = {
                .width = -1, .font_size = typography_size, .text_style = typography_style};
            cui_text_ellipsis_painted(ui, cui_id_from(ui, "gradient-heading"), title, label,
                                      gradient);
            cui_begin_box(ui, cui_id_from(ui, "heading-status"),
                          (cui_box){.width = 64,
                                    .height = typography_size * 1.25f,
                                    .fixed_width = true,
                                    .align_x = CUI_ALIGN_CENTER,
                                    .align_y = CUI_ALIGN_CENTER});
            cui_label(ui, &t, cui_string("Draft"));
            cui_end_box(ui);
        } else {
            cui_set_text_defaults_v2(
                ui, (cui_text_defaults_v2){
                        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_FAMILY |
                                  CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_ITALIC |
                                  CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_LETTER_SPACING,
                        .font_size = typography_size,
                        .line_height = line_height,
                        .style = typography_style});
            cui_label(ui, &t, cui_string(typography_title));
        }
        cui_end_box(ui);

        break;
    }
    case 12: {
        gallery_notice_text_scope(ui);
        static const char *const titles[] = {"Workspace update", "Your changes are saved",
                                             "Storage is almost full", "Upload failed"};
        static const char *const messages[] = {
            "A new version is available.", "You can keep working.",
            "Archive unused projects to free space.", "Check your connection and try again."};
        for (unsigned kind = 0; kind < 4; kind++)
            cui_alert(ui, cui_id_from(ui, titles[kind]), &t,
                      (cui_alert_options){.kind = (cui_alert_kind)kind,
                                          .title = cui_string(titles[kind]),
                                          .message = cui_string(messages[kind]),
                                          .width = width - 48,
                                          .visible = kind == 1 ? &alert_visible : NULL,
                                          .dismissible = kind == 1});
        if (cui_button(ui, cui_id_from(ui, "reset-alert"), &t, cui_string("Show alert"), disabled))
            alert_visible = true;
        break;
    }
    case 13: {
        cui_begin_box(ui, cui_id_from(ui, "avatar-examples"), (cui_box){.gap = 8});
        cui_label(ui, &t, cui_string("Project team · choose a profile"));
        cui_avatar_item people[8] = {0};
        for (unsigned i = 0; i < 8; i++)
            people[i] = (cui_avatar_item){
                .key = i + 1,
                .name = cui_string(i < 3 ? avatar_names[i] : "Additional teammate"),
                .image = i < 3 ? gallery_avatar_source(i) : (cui_bitmap){0},
                .image_state = i < 3 ? &avatar_images[i] : NULL};
        size_t selected = cui_avatar_stack(
            ui, cui_id_from(ui, "avatar-team"), &t, people, 8,
            (cui_avatar_stack_options){.size = 48,
                                       .width = width - 48,
                                       .ring_width = 2,
                                       .interactive = true,
                                       .disabled = disabled != 0,
                                       .name = cui_string("Project team avatars")});
        if (selected != SIZE_MAX)
            avatar_selected = (int)selected;
        char selected_profile[64];
        snprintf(selected_profile, sizeof selected_profile, "Selected profile: %s",
                 avatar_names[avatar_selected % 3]);
        cui_text(ui, cui_string(selected_profile), 14, t.text);
        cui_label(ui, &t, cui_string("Small spaces keep the team count"));
        cui_begin_box(ui, cui_id_from(ui, "avatar-compact-row"),
                      (cui_box){.row = true, .gap = 20, .align_y = CUI_ALIGN_CENTER});
        cui_avatar_stack(ui, cui_id_from(ui, "avatar-team-compact"), &t, people, 8,
                         (cui_avatar_stack_options){.size = 40,
                                                    .width = 96,
                                                    .ring_width = 2,
                                                    .name = cui_string("Compact team avatars")});
        cui_avatar(ui, cui_id_from(ui, "avatar-fallback"), &t, cui_string("Sam Patel"), 40);
        cui_end_box(ui);
        cui_label(ui, &t, cui_string("Palette, size and anonymous SVG fallback"));
        if (!avatar_custom_placeholder_ready) {
            cui_icon_state_init(&avatar_custom_placeholder);
            cui_icon_set_data(
                &avatar_custom_placeholder,
                cui_string("<svg viewBox='0 0 24 24'><path d='M12 2L22 12L12 22L2 12Z'/></svg>"));
            avatar_custom_placeholder_ready = true;
        }
        cui_avatar_ex(
            ui, cui_id_from(ui, "avatar-variant"), &t,
            avatar_source == 2 ? cui_string("") : cui_string("Taylor Reed"),
            (cui_avatar_options){
                .size = 48,
                .design_size = design_size,
                .rem_size = avatar_rem,
                .identity_colors = avatar_palette != 0,
                .custom_identity_hue = avatar_hue >= 0,
                .identity_hue = avatar_hue >= 0 ? (unsigned)avatar_hue : 0,
                .anonymous_icon = true,
                .placeholder_name =
                    avatar_placeholder == 1 ? cui_string("circle-check") : cui_string(""),
                .placeholder = avatar_placeholder == 2 ? &avatar_custom_placeholder : NULL,
                .image = avatar_source == 0 ? gallery_avatar_source(0) : (cui_bitmap){0},
                .image_state = &avatar_images[0]});
        cui_label(ui, &t,
                  cui_string("Photos win; names select initials; anonymous icons are decorative."));
        cui_end_box(ui);
        break;
    }
    case 14: {
        gallery_notice_text_scope(ui);
        static const char *const messages[] = {
            "Info: a new version is available.", "Success: your changes are saved.",
            "Warning: storage is almost full.", "Error: upload failed. Please retry."};
        for (unsigned kind = 0; kind < 4; kind++) {
            gallery_bubble_reactions[kind].key = messages[kind];
            gallery_bubble_reactions[kind].disabled = disabled != 0;
            cui_bubble(
                ui, cui_id_from(ui, messages[kind]), &t,
                (cui_bubble_options){
                    .variant = (cui_bubble_variant)(CUI_BUBBLE_INFO + kind),
                    .alignment = kind % 2 ? CUI_BUBBLE_OUTGOING : CUI_BUBBLE_INCOMING,
                    .reaction_alignment = kind % 2 ? CUI_BUBBLE_OUTGOING : CUI_BUBBLE_INCOMING,
                    .reaction_side =
                        kind == 0 ? CUI_BUBBLE_REACTIONS_TOP : CUI_BUBBLE_REACTIONS_BOTTOM,
                    .width = width - 48,
                    .message = cui_string(messages[kind]),
                    .reactions = gallery_bubble_reaction,
                    .state = &gallery_bubble_states[kind],
                    .user = &gallery_bubble_reactions[kind]});
        }
        break;
    }
    case 15: {
        empty_disabled = disabled;
        gallery_notice_text_scope(ui);
        const cui_empty_slot media = {.children = gallery_empty_media};
        const cui_empty_slot title = {.text = cui_string("No projects yet")};
        const cui_empty_slot description = {
            .text = cui_string("Create a project to organize your team's work.")};
        const cui_empty_slot content = {.children = gallery_empty_action};
        const cui_empty_header header = {.media = &media,
                                         .title = &title,
                                         .description = &description,
                                         .media_variant = CUI_EMPTY_MEDIA_ICON};
        cui_empty_style style =
            cui_empty_default_style(&t, CUI_EMPTY_ROOT, CUI_EMPTY_MEDIA_DEFAULT, 16);
        style.box.width = width - 48;
        style.box.height = notice_large_type ? 400 : 220;
        style.box.border_width = 1;
        cui_empty_ex(ui, cui_id_from(ui, "empty"), &t,
                     (cui_empty_options){.style = &style,
                                         .header = &header,
                                         .content = &content,
                                         .accessible_name = cui_string("Empty project workspace")});
        char status[80];
        snprintf(status, sizeof status, "Projects created: %u", empty_created);
        cui_label(ui, &t, cui_string(status));
        break;
    }
    case 16:
        gallery_notice_text_scope(ui);
        cui_begin_group_box(ui, cui_id_from(ui, "groupbox"), &t, cui_string("Preferences"),
                            width - 48);
        cui_checkbox(ui, cui_id_from(ui, "group-check"), &t, cui_string("Receive updates"),
                     &checked, disabled);
        cui_end_group_box(ui);
        break;
    case 17: {
        cui_label(ui, &t, cui_string("Shortcut hints"));
        cui_begin_box(ui, cui_id_from(ui, "shortcut-hints"), (cui_box){.row = true, .gap = t.gap});
        cui_kbd_ex(ui, cui_id_from(ui, "kbd"), &t,
                   (cui_kbd_stroke){.modifiers = CUI_MOD_CTRL | CUI_MOD_SHIFT, .key = CUI_STR("ß")},
                   (cui_kbd_options){0});
        cui_kbd_ex(ui, cui_id_from(ui, "kbd-outline"), &t,
                   (cui_kbd_stroke){.key = CUI_STR("escape")}, (cui_kbd_options){.outline = true});
        cui_begin_box(ui, cui_id_from(ui, "kbd-inline"), (cui_box){0});
        cui_set_text_defaults(
            ui, (cui_text_defaults){.font_size = 20, .custom_color = true, .color = t.accent});
        cui_kbd_ex(ui, cui_id_from(ui, "kbd-plain"), &t, (cui_kbd_stroke){.key = CUI_STR("enter")},
                   (cui_kbd_options){.plain = true});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_box keycap = {.width = -1,
                          .max_width = 176,
                          .padding = 6,
                          .radius = 8,
                          .background = t.muted_background,
                          .border = t.border,
                          .border_width = 1};
        cui_typography_token type = {.size = 14,
                                     .line_height = 20,
                                     .align = CUI_TEXT_ALIGN_CENTER,
                                     .wrap = true,
                                     .style = {.monospace = true}};
        cui_text_gradient_stop stops[] = {{0, t.text}, {1, t.accent}};
        cui_text_paint paint = {
            .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1, .stops = stops, .stop_count = 2};
        cui_kbd_styled(ui, cui_id_from(ui, "kbd-styled"), &t,
                       (cui_kbd_stroke){.modifiers = CUI_MOD_ALT, .key = CUI_STR("pagedown")},
                       (cui_kbd_options){0},
                       &(cui_kbd_style){.box = &keycap, .typography = &type, .text_paint = &paint});
        cui_checkbox(ui, cui_id_from(ui, "kbd-alternate"), &t, cui_string("Use alternate shortcut"),
                     &kbd_alternate, disabled);
        cui_begin_box(ui, cui_id_from(ui, "kbd-action-row"),
                      (cui_box){.row = true, .gap = t.gap, .align_y = CUI_ALIGN_CENTER});
        if (cui_button(ui, cui_id_from(ui, "kbd-refresh"), &t, cui_string("Refresh results"),
                       disabled))
            ++kbd_refreshes;
        cui_kbd_stroke stroke;
        if (cui_kbd_binding_stroke((cui_kbd_binding_source){gallery_kbd_lookup, &kbd_alternate},
                                   (cui_kbd_binding_query){.action = GALLERY_KBD_REFRESH},
                                   &stroke)) {
            cui_kbd_ex(ui, cui_id_from(ui, "kbd-refresh-hint"), &t, stroke, (cui_kbd_options){0});
            size_t count;
            const cui_event *events = cui_frame_events(ui, &count);
            for (size_t i = 0; !disabled && i < count; ++i) {
                const cui_event *event = &events[i];
                if (event->type == CUI_EVENT_KEY_DOWN && !event->repeat && !event->ime_composing &&
                    event->key == kbd_refresh_bindings[kbd_alternate].key &&
                    event->modifiers == stroke.modifiers && !cui_event_consumed(ui, i) &&
                    cui_consume_event(ui, i))
                    ++kbd_refreshes;
            }
        }
        cui_end_box(ui);
        char refreshes[40];
        snprintf(refreshes, sizeof refreshes, "Refresh count: %u", kbd_refreshes);
        cui_label(ui, &t, cui_string(refreshes));
        break;
    }
    case 18:
        gallery_skeleton(&t);
        break;
    case 19: {
        cui_spinner_options options = cui_spinner_options_default();
        options.size = spinner_size;
        options.custom_color = spinner_color != 0;
        options.color = (cui_color){220, 40, 90, spinner_color == 2 ? 0 : 255};
        options.ease = spinner_easing ? gallery_spinner_ease : NULL;
        cui_spinner_sizing sizing = {.size = spinner_sizing == 5 ? CUI_SPINNER_CUSTOM
                                                                 : (cui_spinner_size)spinner_sizing,
                                     .pixels = spinner_size,
                                     .rem_size = spinner_rem};
        if (spinner_sizing)
            options.sizing = &sizing;
        if (spinner_icon) {
            options.paint = gallery_spinner_icon;
            options.paint_user = spinner_icon == 1   ? "loader-circle"
                                 : spinner_icon == 2 ? "arrow-right"
                                                     : NULL;
        }
        options.now_seconds = cui_frame_time(ui);
        options.reduced_motion = reduced_motion;
        cui_loading_motion before = spinner_motion;
        cui_loading_motion_result prior = spinner_result;
        spinner_valid = cui_spinner_ex(ui, cui_id_from(ui, "spinner"), &t, &spinner_motion, options,
                                       &spinner_result);
        spinner_unchanged =
            before.ready == spinner_motion.ready && before.started == spinner_motion.started &&
            before.last_time == spinner_motion.last_time && prior.phase == spinner_result.phase &&
            prior.opacity == spinner_result.opacity && prior.active == spinner_result.active &&
            prior.next_wake_seconds == spinner_result.next_wake_seconds;
        if (spinner_valid)
            next_wake =
                spinner_result.next_wake_seconds > 0
                    ? host_seconds + fmax(0, spinner_result.next_wake_seconds - cui_frame_time(ui))
                    : 0;
        else
            cui_label(ui, &t,
                      cui_string(spinner_easing >= 6
                                     ? "Custom easing rejected: expected finite turns."
                                     : "The Spinner could not paint this icon."));
        break;
    }
    case 20: {
        cui_disclosure_item items[3] = {
            {cui_id_from(ui, "a1"), cui_string("Getting started"), false},
            {cui_id_from(ui, "a2"), cui_string("Configuration"), false},
            {cui_id_from(ui, "a3"), cui_string("More details"), false}};
        cui_box panels[3];
        cui_disclosure_trigger_style styles[3];
        for (size_t i = 0; i < 3; i++) {
            panels[i] = (cui_box){.width = -1,
                                  .padding = t.padding,
                                  .gap = t.gap,
                                  .background = t.surface,
                                  .border = t.border,
                                  .border_width = 1};
            styles[i] = (cui_disclosure_trigger_style){.custom_hover = true,
                                                       .hover = t.list_hover,
                                                       .custom_pressed = true,
                                                       .pressed = t.list_active,
                                                       .custom_cursor = true,
                                                       .cursor = CUI_CURSOR_POINTER};
        }
        disclosure_apply_text_defaults(ui);
        cui_disclosure_presentation presentation = disclosure_presentation();
        cui_typography_token titles[3];
        cui_disclosure_separator_style divider;
        cui_disclosure_appearance appearance;
        cui_disclosure_title_interactions feedback;
        cui_typography_token state_titles[3];
        const cui_disclosure_title_interactions *title_states = NULL;
        if (disclosure_mode == 5 || disclosure_mode == 6) {
            items[0].label = cui_string("Getting started with workspace access and sharing");
            appearance = disclosure_heading_style(&t, titles, &divider);
            presentation.appearance = &appearance;
            if (disclosure_mode == 6) {
                feedback = disclosure_title_feedback(&t, titles[0], state_titles);
                title_states = &feedback;
            }
        }
        presentation.joined = true;
        presentation.trigger_styles = styles;
        presentation.trigger_style_count = 3;
        bool animated = disclosure_mode == 1 || disclosure_mode == 2;
        cui_accordion_present_with_title_states(
            ui, cui_id_from(ui, "accordion"), &t, items, 3, open,
            (cui_accordion_options){.collapsible = true,
                                    .disabled = disabled,
                                    .bordered = disclosure_mode != 4,
                                    .multiple = disclosure_multiple,
                                    .panel_boxes = disclosure_mode == 2 ? panels : NULL,
                                    .style_count = 3,
                                    .motion = animated ? accordion_motion : NULL,
                                    .motion_count = 3,
                                    .dt = host_dt,
                                    .response = .45f,
                                    .reduced_motion = reduced_motion},
            presentation, title_states,
            disclosure_mode == 3 ? disclosure_nested_panel
            : animated           ? disclosure_panel
                                 : panel,
            &t, (cui_disclosure_handler){0});
        break;
    }
    case 21: {
        cui_box panel_box = {.width = -1,
                             .padding = t.padding,
                             .gap = t.gap,
                             .background = t.surface,
                             .border = t.border,
                             .border_width = 1};
        bool animated = disclosure_mode == 1 || disclosure_mode == 2;
        disclosure_apply_text_defaults(ui);
        cui_disclosure_presentation presentation = disclosure_presentation();
        cui_typography_token titles[3];
        cui_disclosure_separator_style divider;
        cui_disclosure_appearance appearance;
        cui_disclosure_title_interactions feedback;
        cui_typography_token state_titles[3];
        const cui_disclosure_title_interactions *title_states = NULL;
        if (disclosure_mode == 5 || disclosure_mode == 6) {
            appearance = disclosure_heading_style(&t, titles, &divider);
            presentation.appearance = &appearance;
            if (disclosure_mode == 6) {
                feedback = disclosure_title_feedback(&t, titles[0], state_titles);
                title_states = &feedback;
            }
        }
        cui_collapsible_present_with_title_states(
            ui, cui_id_from(ui, "collapsible"), &t, cui_string("Show details"), &collapsed,
            (cui_collapsible_options){.disabled = disabled,
                                      .borderless = disclosure_mode == 4,
                                      .panel_box = disclosure_mode == 2 ? &panel_box : NULL,
                                      .motion = animated ? &collapsible_motion : NULL,
                                      .dt = host_dt,
                                      .response = .45f,
                                      .reduced_motion = reduced_motion},
            presentation, title_states, animated ? disclosure_panel : panel, NULL,
            (cui_disclosure_handler){0});
        break;
    }
    case 22: {
        const char *names[12] = {"Overview",      "Activity",        "Settings",
                                 "Team members",  "Deployments",     "Build history",
                                 "Permissions",   "Integrations",    "Notifications",
                                 "Usage reports", "Billing details", "Audit history"};
        const size_t count = tabs_mode ? 12 : 3;
        if (!selected_tab) {
            for (size_t i = 0; i < sizeof tabs_order / sizeof tabs_order[0]; ++i)
                tabs_order[i] = i;
        }
        for (size_t i = 0; i < count; ++i) {
            char id[24];
            size_t original = tabs_order[i];
            snprintf(id, sizeof(id), "tab%zu", original + 1);
            tabs_items[i] =
                (cui_choice_item){cui_id_from(ui, id), cui_string(names[original]), false};
        }
        if (!selected_tab)
            selected_tab = tabs_items[0].id;
        if (!tabs_overflow.trigger)
            cui_tab_overflow_init(&tabs_overflow, cui_id_from(ui, "tabs-popup"),
                                  cui_id_from(ui, "tabs-all"), tabs_entries, 12);
        tabs_overflow.options.popup.viewport = (cui_rect){0, 0, width, height};
        tabs_overflow.options.popup.dt = host_dt;
        tabs_overflow.options.popup.width = 200;
        tabs_overflow.options.popup.design_size = design_size;
        if (tabs_mode && cui_button(ui, cui_id_from(ui, "tabs-reveal"), &t,
                                    cui_string("Reveal last tab"), disabled)) {
            selected_tab = tabs_items[11].id;
            tabs_scroll.reveal_id = selected_tab;
        }
        cui_id id = cui_id_from(ui, "tabs");
        cui_tabs_options options = {.disabled = disabled,
                                    .variant = (cui_tab_variant)tabs_variant,
                                    .size = (cui_tab_size)tabs_size,
                                    .design_size = design_size,
                                    .vertical = tabs_mode == 2,
                                    .manual_activation = tabs_manual,
                                    .scroll = tabs_mode ? &tabs_scroll : NULL,
                                    .bar_extent = tabs_mode == 2 ? 140 : width - 100,
                                    .max_width = tabs_mode == 2 ? 140 : 0,
                                    .overflow = tabs_mode ? &tabs_overflow : NULL,
                                    .reveal_selected = true,
                                    .scrollbar = true};
        if (tabs_typography) {
            cui_begin_box(ui, 0, (cui_box){.width = -1});
            (void)cui_set_text_defaults_v2(
                ui,
                (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                                 CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                       .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
                                       .line_height = 34});
        }
        if (tabs_reorder) {
            options.drag = &tabs_drag;
            tabs_move = cui_tabs_reorder_events_v1(ui, id, &t, tabs_items, count, &selected_tab,
                                                   options, tabs_panel, NULL, (cui_tabs_handler){0})
                            .reorder;
        } else
            cui_tabs(ui, id, &t, tabs_items, count, &selected_tab, options, tabs_panel, NULL);
        if (tabs_typography)
            cui_end_box(ui);
        break;
    }
    case 23:
    case 24: {
        if (story == 23 && tooltip_preview == 3) {
            next_wake = gallery_tooltip_group(ui, &t, (cui_rect){0, 0, width, height}, disabled);
            break;
        }
        const cui_rect viewport = {0, 0, width, height};
        const bool nested = story == 24 && card_view == CARD_DIALOG;
        const float dialog_width = fminf(width - 24, 370);
        if (nested) {
            const cui_id open = cui_id_from(ui, "profile-workspace-trigger");
            if (cui_button(ui, open, &t, cui_string("Open workspace"), disabled))
                cui_surface_open(ui, &card_dialog, open);
            if (!cui_surface_begin(
                    ui, &t, &card_dialog, cui_string("Profile workspace"), (cui_str){0},
                    (cui_surface_options){
                        .viewport = viewport, .width = dialog_width, .height = 225})) {
                gallery_card_reset();
                break;
            }
        }
        cui_id trigger = cui_id_from(ui, "hover-trigger");
        bool edge = story == 24 && card_view == CARD_EDGE;
        if (edge)
            cui_begin_absolute_box(
                ui, 0, (cui_box){.align_x = CUI_ALIGN_END},
                (cui_rect){24, height - 103, fmaxf(1, width - 48), t.control_height});
        bool accepted = cui_button(ui, trigger, &t, cui_string("Hover or focus here"), disabled);
        if (edge)
            cui_end_box(ui);
        cui_hover_options options = {.trigger = trigger,
                                     .viewport = viewport,
                                     .side = CUI_POPUP_BELOW,
                                     .width = width > 360 ? 280 : width - 48,
                                     .gap = 8,
                                     .dt = host_dt,
                                     .open_delay = .25f,
                                     .close_delay = .1f,
                                     .disabled = disabled};
        if (nested)
            options.width = fminf(options.width, dialog_width - 2 * t.padding);
        if (story == 23) {
            options.width = 0;
            cui_tooltip_presentation_v1 presentation = {
                .text = cui_string("A real CUI floating tooltip")};
            if (tooltip_preview && tooltip_preview != 5)
                presentation.shortcut = cui_string("Ctrl+K");
            if (tooltip_preview == 2) {
                presentation.content = gallery_tooltip_content;
                presentation.description = cui_string("Keyboard help for this workspace");
            }
            const bool larger = tooltip_preview >= 4;
            if (larger) {
                cui_begin_box(ui, 0, (cui_box){0});
                cui_set_text_defaults_v2(
                    ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                         CUI_TEXT_DEFAULT_FAMILY |
                                                         CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                               .font_size = 24,
                                               .line_height = 30,
                                               .style = {.family = 2}});
            }
            if (tooltip_preview == 5)
                (void)cui_tooltip(ui, cui_id_from(ui, "tooltip"), &t, &tooltip_state,
                                  presentation.text, options);
            else
                (void)cui_tooltip_present_v1(ui, cui_id_from(ui, "tooltip"), &t, &tooltip_state,
                                             options, presentation, (cui_hover_handler){0});
            if (larger)
                cui_end_box(ui);
        } else {
            bool admitted, scoped = card_view == CARD_ACTIONS || nested;
            if (!card_policy && !card_appearance && !card_anchor && !scoped)
                admitted = cui_begin_hover_card(ui, cui_id_from(ui, "hover-card"), &t, &card_state,
                                                cui_string("Profile details"), options);
            else {
                cui_hover_card_presentation_v1 presentation = {
                    .input = {.mode = card_policy ? CUI_HOVER_CARD_TAP_TOGGLE
                                                  : CUI_HOVER_CARD_DESKTOP_HOVER,
                              .accepted_trigger_activation = accepted,
                              .relationship = card_policy != 0 || scoped,
                              .outside_tap = card_policy == 1},
                    .release = card_policy == 2 ? CUI_HOVER_CARD_RELEASE_RAW_PRIMARY
                                                : CUI_HOVER_CARD_RELEASE_LEGACY,
                    .appearance = card_appearance == 2 ? CUI_POPOVER_APPEARANCE_NONE
                                  : card_appearance    ? CUI_POPOVER_APPEARANCE_SOURCE
                                                       : CUI_POPOVER_APPEARANCE_LEGACY,
                    .anchored = card_anchor != 0,
                    .anchor =
                        card_anchor ? (cui_popover_anchor)(card_anchor - 1) : CUI_POPOVER_TOP_LEFT};
                if (card_appearance == 3) {
                    presentation.panel = (cui_popover_refinement){
                        .flags = CUI_POPOVER_REFINE_BACKGROUND | CUI_POPOVER_REFINE_FOREGROUND |
                                 CUI_POPOVER_REFINE_RADIUS | CUI_POPOVER_REFINE_PADDING |
                                 CUI_POPOVER_REFINE_BORDER | CUI_POPOVER_REFINE_SHADOWS,
                        .background = t.secondary,
                        .foreground = t.secondary_foreground,
                        .border = t.focus,
                        .border_width = 2,
                        .padding = 18,
                        .radius = 14,
                        .shadow_count = 2};
                    cui_box_shadow_from_css(0, 5, 16, 0, (cui_color){0, 0, 0, 76},
                                            CUI_BOX_SHADOW_DROP, &presentation.panel.shadows[0]);
                    cui_box_shadow_from_css(0, 1, 4, 0, (cui_color){0, 0, 0, 44},
                                            CUI_BOX_SHADOW_INSET, &presentation.panel.shadows[1]);
                }
                card_result = (nested   ? cui_begin_hover_card_routed_focus_v1
                               : scoped ? cui_begin_hover_card_focus_v1
                                        : cui_begin_hover_card_present_v1)(
                    ui, cui_id_from(ui, "hover-card"), &t, &card_state,
                    cui_string("Profile details"), options, &presentation, &card_contact,
                    (cui_hover_handler){gallery_card_changed, NULL});
                admitted = card_result.lifecycle.control_result;
            }
            if (admitted) {
                cui_label(ui, &t, cui_string("Alex Morgan"));
                if (scoped) {
                    if (cui_button(ui, cui_id_from(ui, "profile-action"), &t,
                                   cui_string("View profile"), false))
                        card_action = 1;
                    cui_end_hover_card_focus_v1(ui);
                } else {
                    cui_label(ui, &t,
                              cui_string(card_view == CARD_PROFILE
                                             ? "A composable floating card."
                                             : "Alex designs tools for teams and keeps a notebook "
                                               "full of ideas from the people who use them."));
                    cui_end_hover_card(ui);
                }
            }
            if (scoped) {
                if (!nested)
                    cui_begin_absolute_box(ui, 0, (cui_box){.gap = t.gap},
                                           (cui_rect){24, height - 72, width - 48, 64});
                if (cui_button(ui, cui_id_from(ui, "directory-action"), &t,
                               cui_string("View directory"), disabled))
                    card_action = 2;
                if (card_action)
                    cui_label(
                        ui, &t,
                        cui_string(card_action == 1 ? "Profile selected" : "Directory selected"));
                if (!nested)
                    cui_end_box(ui);
            }
        }
        if (nested)
            cui_surface_end(ui);
        redraw = story == 23 ? tooltip_state.pending : card_state.pending;
        break;
    }
    case 25: {
        cui_id editor_id = cui_id_from(ui, "code-editor");
        cui_label(
            ui, &t,
            cui_string("Editable C code: line numbers, syntax colors, undo and Ctrl/Meta-F."));
        cui_text(ui,
                 cui_string(
                     "Ctrl/Alt+Up/Down adds cursors; Shift+Alt-drag selects a block; Esc resets."),
                 12, t.muted);
        cui_begin_box(ui, cui_id_from(ui, "edit-actions"),
                      (cui_box){.row = true, .gap = 8, .align_y = CUI_ALIGN_CENTER});
        if (cui_button(ui, cui_id_from(ui, "editor-find-open"), &t, cui_string("Find"), disabled))
            cui_editor_search_open(&editor_state, &editor_search, false);
        if (cui_button(ui, cui_id_from(ui, "undo"), &t, cui_string("Undo"), disabled))
            cui_edit_undo(editor_edit);
        if (cui_button(ui, cui_id_from(ui, "redo"), &t, cui_string("Redo"), disabled))
            cui_edit_redo(editor_edit);
        bool show_completions = cui_button_ex(ui, cui_id_from(ui, "editor-completions"), &t,
                                              cui_string("Show completions"),
                                              (cui_button_options){.size = CUI_CONTROL_SMALL,
                                                                   .icon = cui_string("code"),
                                                                   .icon_only = true,
                                                                   .disabled = disabled != 0});
        cui_end_box(ui);
        cui_editor_find_bar(ui, cui_id_from(ui, "code-find"), editor_id, &t, &editor_state,
                            &editor_search, width - 48, disabled != 0);
        cui_editor_options options = cui_editor_default();
        options.textarea.width = width - 48;
        options.textarea.height = 280;
        options.textarea.disabled = disabled != 0;
        options.textarea.clipboard = &gallery_edit_clipboard;
        options.clipboard_scratch = editor_clipboard_scratch;
        options.clipboard_capacity = sizeof(editor_clipboard_scratch);
        options.language = cui_string("c");
        options.search = &editor_matcher;
        options.highlight = gallery_editor_token;
        cui_editor(ui, editor_id, &t, cui_string("C code editor"), &editor_state, options);
        if (show_completions) {
            cui_edit_state selection = cui_edit_get_state(editor_edit);
            size_t start =
                selection.cursor < selection.anchor ? selection.cursor : selection.anchor;
            size_t end = selection.cursor > selection.anchor ? selection.cursor : selection.anchor;
            cui_focus(ui, editor_id);
            cui_editor_show_completions(&editor_state, editor_completions,
                                        sizeof(editor_completions) / sizeof(editor_completions[0]),
                                        start, end);
            cui_invalidate(ui);
        }
        break;
    }
    case 26: {
        bool horizontal = virtual_mode == VIRTUAL_CARDS, inbox = virtual_mode == VIRTUAL_INBOX;
        cui_virtual_list *model = gallery_virtual_model();
        cui_label(ui, &t,
                  cui_string(inbox        ? "Inbox with variable-height messages"
                             : horizontal ? "100 wide tasks; scroll horizontally or use Left/Right."
                                          : "100,000 tasks; only visible rows are drawn."));
        cui_id owner = cui_id_from(ui, "virtual-viewport");
        virtual_disabled = disabled != 0;
        if (inbox)
            gallery_virtual_inbox_controls(ui, &t, width - 48, virtual_disabled);
        virtual_result = cui_virtual_list_draw(
            ui, owner, &t, model, &virtual_state,
            (cui_virtual_widget_options){.scroll = {.width = width - 48,
                                                    .height = inbox ? VIRTUAL_INBOX_HEIGHT : 144,
                                                    .disabled = disabled,
                                                    .wheel_step = 24},
                                         .overscan = 1,
                                         .horizontal = horizontal,
                                         .no_item_semantics = true},
            gallery_virtual_row, model);
        char text[128];
        snprintf(text, sizeof(text), "Submitted %zu rows: %zu .. %zu / %zu",
                 virtual_result.view.end - virtual_result.view.begin,
                 virtual_result.view.end > virtual_result.view.begin ? virtual_result.view.begin + 1
                                                                     : 0,
                 virtual_result.view.end, cui_virtual_count(model));
        cui_label(ui, &t, cui_string(text));
        break;
    }
    case 27: {
        cui_label(
            ui, &t,
            cui_string("Select or close tabs; drag tabs and dividers, or split the active pane."));
        cui_begin_box(ui, 0, (cui_box){.row = true, .gap = 8});
        if (cui_button(ui, cui_id_from(ui, "split"), &t, cui_string("Split panel"),
                       disabled || dock_serial >= 10)) {
            cui_dock_node tab;
            size_t index;
            if (cui_dock_panel_find(dock, dock_active_panel, &tab, &index)) {
                cui_dock_node fresh;
                if (cui_dock_split(dock, tab, CUI_DOCK_SPLIT_HORIZONTAL, .5, dock_serial, false,
                                   &fresh) == CUI_DOCK_OK) {
                    dock_active_panel = dock_serial++;
                    redraw = true;
                }
            }
        }
        if (cui_button(ui, cui_id_from(ui, "dock-reset"), &t, cui_string("Reset layout"), disabled))
            gallery_dock_reset();
        cui_end_box(ui);
        static const char *titles[] = {"Panel 1", "Panel 2",  "Panel 3",   "Panel 4",
                                       "Panel 5", "Panel 6",  "Panel 7",   "Panel 8",
                                       "Panel 9", "Explorer", "Inspector", "Terminal"};
        cui_dock_panel registry[12];
        for (unsigned i = 0; i < 12; ++i)
            registry[i] = (cui_dock_panel){.key = i + 1,
                                           .title = cui_string(titles[i]),
                                           .closable = true,
                                           .zoomable = true,
                                           .toolbar = gallery_dock_toolbar,
                                           .render = gallery_dock_content};
        dock_disabled = disabled != 0;
        cui_dock_view_options view_options = cui_dock_view_options_default();
        view_options.width = width - 48;
        view_options.panel_style = dock_auto_titles ? CUI_DOCK_PANEL_AUTO : CUI_DOCK_PANEL_TAB_BAR;
        view_options.height = 180;
        view_options.disabled = disabled != 0;
        view_options.now_seconds = host_seconds;
        view_options.reduced_motion = reduced_motion;
        view_options.on_event = gallery_dock_event;
        cui_dock_workspace_snapshot snapshot;
        cui_dock_workspace_save(dock_workspace, &snapshot);
        static const char *edge_labels[] = {"Toggle Explorer", "Toggle Inspector",
                                            "Toggle Terminal"};
        cui_begin_box(ui, cui_id_from(ui, "dock-edges"), (cui_box){.row = true, .gap = 8});
        for (int i = 0; i < 3; i++) {
            if (cui_button(ui, cui_id_from(ui, edge_labels[i]), &t, cui_string(edge_labels[i]),
                           disabled))
                cui_dock_workspace_set_edge(dock_workspace, (cui_dock_region)(i + 1),
                                            !snapshot.open[i], snapshot.size[i]);
        }
        cui_end_box(ui);
        view_options.height = 260;
        cui_dock_region_content workspace_regions[4] = {
            {.model = dock, .view = dock_view, .panels = registry, .panel_count = 12}};
        for (int i = 0; i < 3; i++)
            workspace_regions[i + 1] = (cui_dock_region_content){.model = dock_edges[i],
                                                                 .view = dock_edge_views[i],
                                                                 .panels = registry,
                                                                 .panel_count = 12};
        if (chrome_typography) {
            cui_begin_box(ui, 0, (cui_box){.width = view_options.width});
            gallery_chrome_text_scope(ui);
        }
        cui_dock_workspace_render(ui, cui_id_from(ui, "dock-workspace"), &t, dock_workspace,
                                  workspace_regions,
                                  (cui_dock_workspace_options){.view = view_options,
                                                               .on_transfer = gallery_dock_transfer,
                                                               .collapsible_bottom = true});
        if (chrome_typography)
            cui_end_box(ui);
        cui_dock_geometry regions[16];
        size_t count = 0;
        bool fits;
        cui_dock_layout(dock, (cui_rect){0, 0, width - 48, 100}, 4, regions, 16, &count, &fits);
        char text[128];
        snprintf(text, sizeof(text), "%zu tab regions; minimum sizes %s", count,
                 fits ? "fit" : "compressed");
        cui_label(ui, &t, cui_string(text));
        size_t bytes;
        cui_dock_serialize(dock, NULL, 0, &bytes);
        snprintf(text, sizeof(text), "Serialized layout: %zu bytes", bytes);
        cui_label(ui, &t, cui_string(text));
        break;
    }
    case 28: {
        float plot_width = fminf(640, fmaxf(80, width - 48));
        if (plot_mode >= 7) {
            bool stacked = plot_mode == 8;
            cui_text(ui,
                     cui_string(stacked ? "Deployments by environment" : "Deployments by weekday"),
                     18, t.text);
            plot_weekly_deployments(ui, cui_id_from(ui, "plot-week"), &t, plot_width, stacked);
            break;
        }
        const bool scoped_axis = plot_large_axis && plot_mode != 3;
        const float plot_left = scoped_axis ? 48 : 28;
        if (!plot_viewport.initialized)
            cui_plot_viewport_init(
                &plot_viewport,
                (cui_plot_scale){CUI_PLOT_LINEAR, 0, 100, plot_left, plot_width - 12, false},
                (cui_plot_scale){CUI_PLOT_LINEAR, -1.2, 1.2, 142, 12, false});
        cui_id plot_id = cui_id_from(ui, "plot-wave");
        cui_plot_viewport_options navigation = cui_plot_viewport_defaults();
        navigation.disabled = disabled != 0;
        navigation.pan_y = !plot_horizontal_pan;
        if (!navigation.disabled)
            page_touch_host.yielding_viewport = plot_id;
        navigation.x_limit = (cui_plot_viewport_limit){
            .bounded = true, .minimum = -100, .maximum = 200, .min_span = 10, .max_span = 300};
        navigation.y_limit = (cui_plot_viewport_limit){
            .bounded = true, .minimum = -5, .maximum = 5, .min_span = .1, .max_span = 10};
        cui_plot_viewport_reduce_with_touch_policy(ui, plot_id, &plot_viewport, navigation,
                                                   CUI_PLOT_TOUCH_YIELD_VERTICAL);
        plot_viewport.x.range_start = plot_left;
        plot_viewport.x.range_end = plot_width - 12;
        float plot_anchor = (float)(plot_viewport.x.range_start + plot_viewport.x.range_end) / 2;
        cui_text(ui,
                 cui_string("Shift-drag to pan; Ctrl-wheel or pinch to zoom; touch-drag to pan"),
                 14, t.text);
        cui_begin_box(ui, 0, (cui_box){.row = true, .gap = 8});
        if (cui_button(ui, cui_id_from(ui, "plot-zoom"), &t, cui_string("Zoom in"), disabled))
            cui_plot_viewport_transform(&plot_viewport, navigation, 0, 0, 1.5,
                                        (cui_plot_point){plot_anchor, 77});
        if (cui_button(ui, cui_id_from(ui, "plot-zoom-out"), &t, cui_string("Zoom out"), disabled))
            cui_plot_viewport_transform(&plot_viewport, navigation, 0, 0, 1 / 1.5,
                                        (cui_plot_point){plot_anchor, 77});
        if (cui_button(ui, cui_id_from(ui, "plot-reset"), &t, cui_string("Reset"), disabled))
            cui_plot_viewport_reset(&plot_viewport);
        cui_end_box(ui);
        cui_begin_box(ui, 0, (cui_box){.row = true, .gap = 8});
        if (cui_button(ui, cui_id_from(ui, "plot-left"), &t, cui_string("Pan left"), disabled))
            cui_plot_viewport_transform(&plot_viewport, navigation, plot_width * .15, 0, 1,
                                        (cui_plot_point){plot_anchor, 77});
        if (cui_button(ui, cui_id_from(ui, "plot-right"), &t, cui_string("Pan right"), disabled))
            cui_plot_viewport_transform(&plot_viewport, navigation, -plot_width * .15, 0, 1,
                                        (cui_plot_point){plot_anchor, 77});
        cui_end_box(ui);
        unsigned pw = (unsigned)plot_width;
        bool pixels_changed =
            !plot_revision || plot_cached_width != pw || plot_cached_mode != plot_mode ||
            memcmp(&plot_cached_scale, &plot_viewport.x, sizeof(plot_viewport.x)) ||
            memcmp(&plot_cached_y, &plot_viewport.y, sizeof(plot_viewport.y)) ||
            memcmp(&plot_cached_primary, &t.primary, sizeof(t.primary)) ||
            memcmp(&plot_cached_surface, &t.surface, sizeof(t.surface));
        if (pixels_changed) {
            cui_plot_sample samples[33];
            for (size_t i = 0; i < 33; i++) {
                double x = plot_left + (plot_width - plot_left - 12) * i / 32, value;
                cui_plot_inverse(&plot_viewport.x, x, &value);
                double y, baseline;
                cui_plot_map(&plot_viewport.y, sin(value / 12), &y);
                cui_plot_map(&plot_viewport.y, 0, &baseline);
                samples[i] = (cui_plot_sample){x, baseline, y, true};
            }
            cui_plot_path_command commands[256];
            size_t command_count = 0;
            cui_plot_result result;
            if (plot_mode == 3) {
                cui_plot_radial_sample radial[12];
                for (size_t i = 0; i < 12; i++)
                    radial[i] = (cui_plot_radial_sample){i * 6.283185307179586 / 12, 0,
                                                         38 + 22 * (sin(i * 1.7) + 1) / 2, true};
                result = cui_plot_radial_path(radial, 12, CUI_PLOT_GAPS_SKIP, true, true, false,
                                              commands, 256, &command_count);
                for (size_t i = 0; i < command_count; i++) {
                    double data_x, data_y;
                    cui_plot_scale initial_x = plot_viewport.initial_x;
                    initial_x.range_start = plot_viewport.x.range_start;
                    initial_x.range_end = plot_viewport.x.range_end;
                    cui_plot_inverse(&initial_x, commands[i].point.x + plot_width / 2, &data_x);
                    cui_plot_inverse(&plot_viewport.initial_y, commands[i].point.y + 77, &data_y);
                    cui_plot_map(&plot_viewport.x, data_x, &commands[i].point.x);
                    cui_plot_map(&plot_viewport.y, data_y, &commands[i].point.y);
                }
            } else if (plot_mode == 5 || plot_mode == 6) {
                /* The same projected samples feed source rounded bars/dot geometry.
                 * Every eighth sample keeps the small software preview inexpensive. */
                result = CUI_PLOT_OK;
                for (size_t i = 0; i < 33 && result == CUI_PLOT_OK; i += 8) {
                    double cross = samples[i].x - 4, baseline = samples[i].y0;
                    double value = samples[i].y1, band = 8;
                    double radii[4] = {3, 3, 0, 0};
                    if (plot_mode == 6) {
                        cui_plot_dot_geometry dot;
                        result = cui_plot_dot_layout((cui_plot_point){samples[i].x, samples[i].y1},
                                                     8, &dot);
                        if (result != CUI_PLOT_OK)
                            break;
                        cross = dot.frame.x_min;
                        baseline = dot.frame.y_max;
                        value = dot.frame.y_min;
                        band = dot.frame.x_max - dot.frame.x_min;
                        for (size_t corner = 0; corner < 4; corner++)
                            radii[corner] = dot.radius;
                    }
                    size_t written = 0;
                    result =
                        cui_plot_bar_path(CUI_PLOT_BAR_BOTTOM, cross, band, baseline, value, radii,
                                          commands + command_count, 256 - command_count, &written);
                    /* Zero-valued bars have no geometry, not a failed frame. */
                    if (result == CUI_PLOT_EMPTY)
                        result = CUI_PLOT_OK;
                    if (result == CUI_PLOT_OK)
                        command_count += written;
                }
            } else
                result = cui_plot_path(samples, 33,
                                       plot_mode == 2   ? CUI_PLOT_CURVE_STEP_AFTER
                                       : plot_mode == 4 ? CUI_PLOT_CURVE_NATURAL
                                                        : CUI_PLOT_CURVE_LINEAR,
                                       CUI_PLOT_GAPS_SKIP, plot_mode == 1, commands, 256,
                                       &command_count);
            cui_color fill = t.primary;
            fill.a = plot_mode >= 5 ? 255 : (plot_mode == 1 || plot_mode == 3) ? 70 : 0;
            cui_plot_shape shape = {.commands = commands,
                                    .count = command_count,
                                    .fill = fill,
                                    .stroke = t.primary,
                                    .stroke_width = 2};
            if (result == CUI_PLOT_OK &&
                cui_plot_raster(plot_pixels, pw, 180, pw * 4, sizeof(plot_pixels), &shape, 1,
                                t.surface) == CUI_PLOT_OK) {
                plot_cached_width = pw;
                plot_cached_scale = plot_viewport.x;
                plot_cached_y = plot_viewport.y;
                plot_cached_mode = plot_mode;
                plot_cached_primary = t.primary;
                plot_cached_surface = t.surface;
                plot_revision++;
            }
        }
        size_t nx = 0, ny = 0;
        cui_plot_axis_ticks(&plot_viewport.x, 5, plot_x_ticks, 16, &nx);
        cui_plot_scale y_scale = plot_viewport.y;
        cui_plot_axis_ticks(&y_scale, 5, plot_y_ticks, 16, &ny);
        for (size_t i = 0; i < nx; i++)
            plot_x_labels[i] = plot_x_ticks[i].label;
        for (size_t i = 0; i < ny; i++) {
            plot_y_labels[i] = plot_y_ticks[i].label;
            plot_y_labels[i].align = CUI_ALIGN_END;
        }
        cui_plot_axis_options axis = cui_plot_axis_defaults(plot_width, 180);
        axis.has_x = axis.has_y = plot_mode != 3;
        axis.x = 142;
        axis.y = plot_left;
        axis.y_side = CUI_PLOT_AXIS_START;
        axis.x_labels = plot_x_labels;
        axis.x_count = nx;
        axis.y_labels = plot_y_labels;
        axis.y_count = ny;
        cui_plot_view_options view = {.bitmap = {plot_pixels, pw, 180, pw * 4, plot_revision},
                                      .axis = &axis,
                                      .name = cui_string("Projected sine wave"),
                                      .disabled = disabled != 0};
        if (scoped_axis) {
            cui_begin_box(ui, 0, (cui_box){0});
            (void)cui_set_text_defaults_v2(
                ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_MONOSPACE |
                                                     CUI_TEXT_DEFAULT_FONT_SIZE |
                                                     CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                           .style = {.monospace = true},
                                           .font_size = 14,
                                           .line_height = 18});
        }
        cui_plot_view(ui, plot_id, &t, &view);
        if (scoped_axis)
            cui_end_box(ui);
        cui_plot_viewport_bind(ui, plot_id, &plot_viewport, navigation);
        double ticks[32];
        size_t count = 0;
        cui_plot_ticks(&plot_viewport.x, 5, ticks, 32, &count);
        char text[128];
        snprintf(text, sizeof(text), "Domain: %.2f .. %.2f; %zu scale ticks",
                 plot_viewport.x.domain_min, plot_viewport.x.domain_max, count);
        cui_text(ui, cui_string(text), 14, t.muted);
        break;
    }
    case 29: {
        gallery_apply_date_typography(ui);
        cui_begin_box(ui, cui_id_from(ui, "calendar-presentation-controls"),
                      (cui_box){.row = width > 540, .gap = 8});
        cui_checkbox(ui, cui_id_from(ui, "calendar-month-menu"), &t, cui_string("Month menu"),
                     &calendar_month_menu, disabled);
        cui_checkbox(ui, cui_id_from(ui, "calendar-neighbors"), &t, cui_string("Adjacent days"),
                     &calendar_neighbors, disabled);
        cui_checkbox(ui, cui_id_from(ui, "calendar-today"), &t, cui_string("Mark today"),
                     &calendar_mark_today, disabled);
        cui_end_box(ui);
        cui_calendar_ex(ui, cui_id_from(ui, "calendar"), &t, &calendar, &date_selection,
                        (cui_calendar_options){
                            .disabled = disabled,
                            .locale = cui_date_locale_builtin((cui_date_locale_kind)date_locale),
                            .first_weekday = 1,
                            .cell_size = width > 360 ? 32 : 28},
                        (cui_calendar_presentation_options){
                            .month_toggle = calendar_month_menu,
                            .neighboring_days = calendar_neighbors,
                            .today = calendar_mark_today ? calendar_today : (cui_date){0}});
        char text[64];
        snprintf(text, sizeof(text), "Selected: %04d-%02d-%02d", date_selection.start.year,
                 date_selection.start.month, date_selection.start.day);
        cui_label(ui, &t, cui_string(text));
        break;
    }
    case 44: {
        cui_scroll_options options = {.height = 192,
                                      .content_width = 500,
                                      .content_height = 640,
                                      .horizontal = true,
                                      .vertical = true,
                                      .disabled = disabled,
                                      .wheel_step = 32,
                                      .gap = 12};
        const cui_id scroll_id = cui_id_from(ui, "scrollable");
        if (cui_scrollable_fit_width(ui, &scroll_state, &options) &&
            cui_scrollable_begin_keyboard_v1(ui, scroll_id, &t, &scroll_state, options, NULL)) {
            for (size_t i = 0; i < 16; i++) {
                char text[32];
                snprintf(text, sizeof(text), "Scrollable item %zu", i + 1);
                cui_label(ui, &t, cui_string(text));
            }
            cui_scrollable_end_ex(ui, scroll_id, &t, &scroll_state, options);
        }
        break;
    }
    case 45: {
        table_story_disabled = disabled != 0;
        if (table_mode == TABLE_WINDOW) {
            gallery_table_window_scene(ui, &t, width - 48, disabled != 0);
            break;
        }
        bool live = table_mode == TABLE_LIVE, composed = table_mode == TABLE_COMPOSED;
        bool paged = table_mode == TABLE_PAGED, summary = table_mode == TABLE_SUMMARY;
        cui_begin_box(ui, cui_id_from(ui, "table-contract-controls"),
                      (cui_box){.row = true, .width = width - 48, .gap = 4});
        const cui_button_options toggle_options = {
            .width = (width - 56) / 3, .size = CUI_CONTROL_SMALL, .disabled = disabled != 0};
        if (cui_button_ex(ui, cui_id_from(ui, "table-selection-policy"), &t,
                          cui_string(table_selection_locked ? "Select off" : "Select on"),
                          toggle_options)) {
            table_selection_locked = !table_selection_locked;
            cui_invalidate(ui);
        }
        if (cui_button_ex(ui, cui_id_from(ui, "table-action-policy"), &t,
                          cui_string(table_actions ? "Actions on" : "Actions off"),
                          toggle_options)) {
            table_actions = !table_actions;
            cui_invalidate(ui);
            for (size_t c = 0; c < 3; c++)
                table_columns[c].nonselectable = table_actions && table_columns[c].key == 102;
        }
        if (cui_button_ex(ui, cui_id_from(ui, "table-sort-policy"), &t,
                          cui_string(table_source_sort ? "Source sort" : "Legacy sort"),
                          toggle_options)) {
            table_source_sort = !table_source_sort;
            cui_invalidate(ui);
        }
        cui_end_box(ui);
        const cui_table_column_group groups[] = {{cui_string("File details"), 2},
                                                 {cui_string("Storage"), 1}};
        const cui_table_group_row group_row = {groups, 2};
        const cui_table_column_group pinned_groups[] = {{cui_string("File"), 1},
                                                        {cui_string("File details"), 2}};
        const cui_table_group_row pinned_group_row = {pinned_groups, 2};
        table_row_hooks = 0;
        cui_table_options options = {.width = width - 48,
                                     .height = 224,
                                     .row_height = 32,
                                     .header_height = 32,
                                     .disabled = disabled,
                                     .striped = table_striped,
                                     .bordered = true,
                                     .multiple_selection = multiple_mode,
                                     .selection_mode = table_selection_mode,
                                     .row_header = composed || summary,
                                     .row_header_width = 52,
                                     .scrollbars = composed || live || paged || summary,
                                     .scrollbar_style = live || paged ? &t.scrollbar : NULL,
                                     .load_more_threshold = 2,
                                     .group_headers = table_pinned ? &pinned_group_row : &group_row,
                                     .group_header_count = composed || summary ? 1 : 0,
                                     .render_row = composed ? table_row_hook : NULL,
                                     .render_trailing = composed ? table_trailing : NULL,
                                     .trailing_width = 80,
                                     .loading = table_mode == TABLE_LOADING,
                                     .render_loading = table_loading,
                                     .render_empty = table_empty,
                                     .row_selection_disabled = table_selection_locked,
                                     .column_selection_disabled = table_selection_locked,
                                     .cell_selection_disabled = table_selection_locked,
                                     .sort_cycle = table_source_sort ? CUI_TABLE_SORT_CYCLE_SOURCE
                                                                     : CUI_TABLE_SORT_CYCLE_LEGACY,
                                     .accessible_name = cui_string("Workspace files")};
        if (live)
            gallery_table_live_controls(ui, &t, options);
        if (paged) {
            gallery_table_finish_page(options);
            options.load_more = !options.disabled && cui_table_rows(table) < TABLE_PAGED_ROWS;
        }
        char summary_text[48];
        snprintf(summary_text, sizeof summary_text, "%zu files in this workspace",
                 cui_table_rows(table));
        const cui_data_table_parts_v1 parts = {.custom_header_background = true,
                                               .header_background = t.muted_background,
                                               .footer_height = 36,
                                               .footer_label = cui_string(summary_text)};
        const cui_id table_id = cui_id_from(ui, "data-table");
        cui_table_result result;
        if (paged) {
            const cui_table_event_handler_v2 handler = {.on_load_more = gallery_table_request_page};
            result = cui_data_table_events_v2(ui, table_id, &t, table, &table_state, options, NULL,
                                              table_label, table_actions ? table_action_cell : NULL,
                                              NULL, handler)
                         .events.control;
        } else {
            result = cui_data_table_with_parts_v1(ui, table_id, &t, table, &table_state, options,
                                                  summary ? &parts : NULL, table_label,
                                                  table_actions ? table_action_cell : NULL, NULL);
        }
        if (result.selection_mode_requested) {
            table_selection_mode = result.requested_selection_mode;
            redraw = true;
        }
        if (result.sort_changed && gallery_apply_table_sort()) {
            cui_invalidate(ui);
            redraw = true;
        }
        if (paged) {
            gallery_table_page_status(ui, &t, options.disabled);
            break;
        }
        char text[72];
        snprintf(text, sizeof(text), "%zu rows / visible %zu-%zu / sort %d", cui_table_rows(table),
                 result.rows.end > result.rows.begin ? result.rows.begin + 1 : 0, result.rows.end,
                 (int)table_state.sort);
        if (composed || table_actions) {
            snprintf(text, sizeof(text), "Visible row hooks: %d / inspections: %d", table_row_hooks,
                     table_inspections);
        }
        cui_label(ui, &t, cui_string(text));
        break;
    }
    case 46: {
        cui_design_metrics metrics;
        bool scaled = design_size != CUI_DESIGN_INHERIT &&
                      cui_design_measure(design_size, t.font_size / 16, &metrics);
        float cell_height = scaled ? metrics.control_height : 40;
        float font_size = scaled ? metrics.font_size : t.font_size;
        float padding = scaled ? metrics.padding_y : 4;
        const char *headers[] = {"Name", "Status", "Size"};
        const char *width_samples[] = {"File 1000", "Status", "1000 KB"};
        const cui_table_align alignments[] = {CUI_TABLE_ALIGN_LEFT, CUI_TABLE_ALIGN_CENTER,
                                              CUI_TABLE_ALIGN_RIGHT};
        cui_table_grid_column_v1 columns[] = {
            {.minimum = 144, .grow = 1}, {.minimum = 100}, {.minimum = 100}};
        for (size_t c = 0; c < 3; ++c) {
            float text_width = cui_measure_text(ui, cui_string(width_samples[c]), font_size).width;
            columns[c].minimum = fmaxf(columns[c].minimum, ceilf(text_width + 2 * padding + 2));
        }
        float viewport_width = fmaxf(1, width - 48);
        float content_width, cell_widths[3];
        if (!cui_table_resolve_grid_v1(viewport_width, columns, 3, CUI_TABLE_GRID_OVERFLOW_V1,
                                       cell_widths, &content_width))
            break;
        float table_height = 5 * cell_height + t.font_size + 12;
        cui_scroll_options table_scroll = {.width = viewport_width,
                                           .height = table_height + 12,
                                           .content_width = content_width,
                                           .content_height = table_height,
                                           .horizontal = true,
                                           .disabled = disabled != 0};
        cui_id scroll_id = cui_id_from(ui, "table-composition-scroll");
        if (!cui_scrollable_begin(ui, scroll_id, &t, &table_composition_scroll, table_scroll))
            break;
        cui_id table_id = cui_id_from(ui, "composition-table");
        if (!cui_table_begin_ex(
                ui, table_id, &t,
                (cui_table_basic_options){.width = content_width,
                                          .accessible_name = cui_string("Recent workspace files"),
                                          .row_count = 5,
                                          .column_count = 3})) {
            cui_scrollable_end(ui, scroll_id, &t, &table_composition_scroll, table_scroll);
            break;
        }
        cui_id section_id = table_id + 50;
        cui_table_begin_section(ui, section_id, &t, CUI_TABLE_SECTION_HEADER);
        cui_set_semantic_details(ui, section_id, (cui_semantic_details){.parent = table_id});
        bool section_open = true;
        const cui_table_part_style_v1 footer_style = {
            .fields = CUI_TABLE_PART_STYLE_BACKGROUND_V1 | CUI_TABLE_PART_STYLE_BORDER_V1,
            .background = t.accent,
            .border = t.focus,
            .border_widths = {.top = 2},
        };
        for (size_t r = 0; r < 5; r++) {
            const bool footer = r == 4;
            const bool styled_footer = footer && table_part_styles;
            if (r == 1 || footer) {
                cui_table_end(ui);
                section_id++;
                cui_table_section kind = footer ? CUI_TABLE_SECTION_FOOTER : CUI_TABLE_SECTION_BODY;
                section_open = cui_table_begin_section_styled_v1(
                    ui, section_id, &t, kind, styled_footer ? &footer_style : NULL);
                if (!section_open)
                    break;
                cui_set_semantic_details(ui, section_id,
                                         (cui_semantic_details){.parent = table_id});
            }
            cui_id row_id = table_id + r + 1;
            bool header = r == 0;
            bool custom_background =
                header ? table_custom_header
                       : styled_footer || (!footer && table_striped && r % 2 == 0);
            cui_color foreground =
                ((header && table_custom_header) || styled_footer) ? t.accent_foreground : t.text;
            if (!cui_table_begin_row_checked(
                    ui, row_id, &t,
                    (cui_table_row_options){.height = cell_height,
                                            .header = header,
                                            .parent = section_id,
                                            .row_index = (unsigned)r + 1,
                                            .custom_background = custom_background,
                                            .background = header          ? t.accent
                                                          : styled_footer ? (cui_color){0}
                                                                          : t.muted_background}))
                continue;
            for (size_t c = 0; c < 3;) {
                cui_id cell_id = table_id + 100 + r * 3 + c;
                cui_str label = header   ? cui_string(headers[c])
                                : footer ? cui_string("3 files in this view")
                                         : table_label(NULL, r - 1, 101 + c);
                unsigned span = footer ? 3 : 1;
                if (table_merged_cells && header && c == 0) {
                    label = cui_string("File details");
                    span = 2;
                } else if (table_merged_cells && r == 2 && c == 1) {
                    label = cui_string("In review");
                    span = 2;
                }
                float cell_width;
                if (!cui_table_span_width(cell_widths, 3, c, span, &cell_width))
                    break;
                bool styled = table_part_styles && r == 1 && c == 1;
                cui_table_cell_style_v1 cell_style = {
                    .fields = CUI_TABLE_CELL_STYLE_PADDING_V1 | CUI_TABLE_CELL_STYLE_BACKGROUND_V1 |
                              CUI_TABLE_CELL_STYLE_BORDER_V1 | CUI_TABLE_CELL_STYLE_CORNERS_V1,
                    .padding = {12, 4, 2, 2},
                    .border_widths = {3, 0, 0, 0},
                    .background = t.primary,
                    .border = t.focus,
                    .corners = {0, 6, 0, 6}};
                cui_color cell_foreground = styled ? t.on_primary : foreground;
                if (cui_table_begin_cell_styled_v1(
                        ui, cell_id, &t,
                        (cui_table_cell_options){.width = cell_width,
                                                 .height = cell_height,
                                                 .align = alignments[c],
                                                 .name = label,
                                                 .parent = row_id,
                                                 .row_index = (unsigned)r + 1,
                                                 .column_index = (unsigned)c + 1,
                                                 .header = header,
                                                 .design_size = design_size},
                        span, styled ? &cell_style : NULL)) {
                    bool review = table_merged_cells && r == 2 && c == 1;
                    if (footer)
                        cui_begin_box(
                            ui, 0, (cui_box){.row = true, .gap = 10, .align_y = CUI_ALIGN_CENTER});
                    if (review) {
                        cui_begin_box(
                            ui, 0,
                            (cui_box){
                                .row = true, .gap = 6, .align_y = CUI_ALIGN_CENTER, .inert = true});
                        (void)cui_badge_label_sized(ui, cui_id_from(ui, "table-review-badge"), &t,
                                                    cui_string("Queue"), CUI_DESIGN_XS);
                    }
                    if (scaled)
                        cui_text_with_line_height(ui, label, metrics.font_size, cell_foreground,
                                                  metrics.line_height);
                    else
                        cui_text(ui, label, t.font_size, cell_foreground);
                    if (review)
                        cui_end_box(ui);
                    if (footer) {
                        if (cui_button_ex(
                                ui, cui_id_from(ui, "table-review-files"), &t,
                                cui_string("Review files"),
                                (cui_button_options){
                                    .size = CUI_CONTROL_XSMALL,
                                    .height = fmaxf(1, fminf(22, cell_height - 2 * padding)),
                                    .disabled = disabled != 0}))
                            ++table_review_requests;
                        cui_end_box(ui);
                    }
                    cui_table_end(ui);
                }
                c += span;
            }
            cui_table_end(ui);
        }
        if (section_open) {
            cui_table_end(ui);
            cui_id caption = table_id + 60;
            cui_table_caption(ui, caption, &t, cui_string("Workspace file review queue"));
            cui_set_semantic_details(ui, caption, (cui_semantic_details){.parent = table_id});
        }
        cui_table_end(ui);
        cui_scrollable_end(ui, scroll_id, &t, &table_composition_scroll, table_scroll);
        if (table_review_requests) {
            char status[48];
            snprintf(status, sizeof status, "Review requests: %u", table_review_requests);
            cui_label(ui, &t, cui_string(status));
        }
        break;
    }
    case 48: {
        cui_id trigger = cui_id_from(ui, "dialog-trigger");
        if (cui_button(ui, trigger, &t, cui_string("Edit preferences"), disabled))
            (void)cui_dialog_open_v1(ui, &dialog_layout, trigger);
        cui_surface_options options = {.viewport = {0, 0, width, height}, .margin = 16};
        cui_dialog_sizing_v1 sizing;
        gallery_dialog_frame frame = {&t, width, height};
        if (cui_dialog_sizing_default_v1(options, &sizing)) {
            /* This status line is intrinsic; do not give it a FLEX1 share that
             * steals the short Body's natural height. Source defaults stay FLEX1. */
            sizing.content_sizing.mode = CUI_SCROLL_REGION_FIT;
            const cui_dialog_refinement_v2 refinement = gallery_dialog_refinement();
            cui_dialog_composition_v1 composition = {
                .struct_size = sizeof composition,
                .version = CUI_DIALOG_COMPOSITION_VERSION_1,
                .present = (1u << CUI_DIALOG_HEADER) | (1u << CUI_DIALOG_CONTENT) |
                           (1u << CUI_DIALOG_BODY) | (1u << CUI_DIALOG_FOOTER),
                .name = {"Notification preferences", 24},
                .description = {"Choose how CUI should keep you informed.", 40},
                .slots = {[CUI_DIALOG_HEADER] = {gallery_dialog_header, &frame},
                          [CUI_DIALOG_CONTENT] = {gallery_dialog_content, &frame},
                          [CUI_DIALOG_BODY] = {gallery_dialog_body, &frame},
                          [CUI_DIALOG_FOOTER] = {gallery_dialog_footer, &frame}},
                .refinement = &refinement.base};
            gallery_dialog_compose(ui, &t, &dialog_layout, options, &sizing, &composition);
        }
        break;
    }
    case 49: {
        cui_id trigger = cui_id_from(ui, "alert-dialog-trigger");
        if (cui_button(ui, trigger, &t, cui_string("Delete workspace"), disabled)) {
            alert_attempts = 0;
            (void)cui_dialog_open_v1(ui, &alert_dialog_layout, trigger);
        }
        const char *description = alert_attempts == 1
                                      ? "Deletion was rejected once. Confirm again to proceed."
                                      : "The first confirmation is deliberately rejected.";
        cui_surface_options options = {.viewport = {0, 0, width, height},
                                       .margin = 16,
                                       .decide = alert_decision,
                                       .decision_user = &alert_attempts};
        cui_dialog_sizing_v1 sizing;
        gallery_dialog_frame frame = {&t, width, height};
        if (cui_dialog_sizing_default_v1(options, &sizing)) {
            const cui_dialog_refinement_v2 refinement = gallery_dialog_refinement();
            cui_dialog_composition_v1 composition = {
                .struct_size = sizeof composition,
                .version = CUI_DIALOG_COMPOSITION_VERSION_1,
                .present = 1u << CUI_DIALOG_FOOTER,
                .name = {"Delete workspace?", 17},
                .description = cui_string(description),
                .slots = {[CUI_DIALOG_FOOTER] = {gallery_alert_footer, &frame}},
                .refinement = &refinement.base};
            gallery_dialog_compose(ui, &t, &alert_dialog_layout, options, &sizing, &composition);
        }
        break;
    }
    case 50: {
        cui_sheet_edge edge =
            surface_variant >= CUI_SHEET_LEFT && surface_variant <= CUI_SHEET_BOTTOM
                ? (cui_sheet_edge)surface_variant
                : CUI_SHEET_LEFT;
        cui_sheet_input_v1 input = sheet_surface.overlay.open ? sheet_input : sheet_input_option;
        bool workspace_active = input != CUI_SHEET_INPUT_MODAL_V1;
        if (workspace_active)
            cui_begin_box(
                ui, 0,
                (cui_box){.width = -1,
                          .gap = t.gap,
                          .align_x = edge == CUI_SHEET_LEFT ? CUI_ALIGN_END : CUI_ALIGN_START});
        cui_id trigger = cui_id_from(ui, "sheet-trigger");
        if (cui_button(ui, trigger, &t, cui_string("Open settings sheet"), disabled) &&
            !sheet_surface.overlay.open) {
            sheet_input = input;
            memcpy(sheet_draft, sheet_saved, sizeof sheet_draft);
            cui_surface_open(ui, &sheet_surface, trigger);
        }
        if (workspace_active) {
            cui_checkbox(ui, cui_id_from(ui, "sheet-project-ids"), &t,
                         cui_string("Show project IDs"), &sheet_project_ids, disabled);
            cui_label(ui, &t, cui_string(sheet_project_ids ? "PRJ-104 · Northstar" : "Northstar"));
            cui_end_box(ui);
        }
        cui_surface_options options = {.viewport = {0, 0, width, height},
                                       .width = width > 520 ? 320 : width * .72f,
                                       .height = height * .62f,
                                       .edge = edge,
                                       .sheet_minimum = 100,
                                       .sheet_animation_seconds = .22f,
                                       .reduced_motion = reduced_motion,
                                       .sheet_maximum =
                                           edge < CUI_SHEET_TOP ? width - 48 : height - 32};
        cui_sheet_style_v1 style = {0};
        if (sheet_appearance == 1) {
            style = (cui_sheet_style_v1){
                .fields = CUI_SHEET_STYLE_BACKGROUND_V1 | CUI_SHEET_STYLE_FOREGROUND_V1 |
                          CUI_SHEET_STYLE_BORDER_V1 | CUI_SHEET_STYLE_BORDER_WIDTH_V1 |
                          CUI_SHEET_STYLE_RADIUS_V1 | CUI_SHEET_STYLE_PADDING_V1 |
                          CUI_SHEET_STYLE_GAP_V1 | CUI_SHEET_STYLE_BACKDROP_V1,
                .background = t.accent,
                .foreground = t.accent_foreground,
                .border = t.primary,
                .backdrop = {16, 27, 46, 120},
                .border_width = 2,
                .radius = 18,
                .padding = 24,
                .gap = 14};
        } else if (sheet_appearance == 2) {
            style.fields = CUI_SHEET_STYLE_BACKDROP_V1;
        }
        bool header_disabled = disabled != 0;
        cui_sheet_composition_v2 composition = {
            .presentation.style = style,
            .header = sheet_custom_header ? gallery_sheet_header : NULL,
            .header_user = &header_disabled,
            .input = input,
        };
        if (sheet_inset)
            composition.presentation.insets =
                (cui_sheet_insets_v1){.top = 48, .right = 12, .left = 12};
        if (sheet_large_type) {
            cui_begin_box(ui, 0, (cui_box){0});
            (void)cui_set_text_defaults_v2(
                ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                     CUI_TEXT_DEFAULT_FAMILY |
                                                     CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                           .font_size = 20,
                                           .line_height = 29,
                                           .style = {.family = 2}});
        }
        cui_str description =
            sheet_large_type ? cui_string("Review notification channels.") : (cui_str){0};
        if (cui_sheet_begin_composed_v2(ui, &t, &sheet_surface, cui_string("Workspace settings"),
                                        description, options, composition)) {
            if (sheet_appearance == 1)
                (void)cui_element_set_shadow_preset(ui, sheet_surface.overlay.id, CUI_SHADOW_XL,
                                                    (cui_corner_radii){18, 18, 18, 18});
            for (size_t i = 0; i < SHEET_PREFERENCE_COUNT; ++i) {
                cui_str label = cui_string(sheet_preferences[i]);
                cui_checkbox(ui, cui_id_from(ui, sheet_preferences[i]), &t, label, &sheet_draft[i],
                             false);
            }
            cui_surface_footer_begin(ui, &t);
            if (cui_button(ui, cui_id_from(ui, "sheet-apply"), &t, cui_string("Apply changes"),
                           false)) {
                memcpy(sheet_saved, sheet_draft, sizeof sheet_saved);
                cui_surface_close(ui, &sheet_surface, CUI_SURFACE_ACCEPTED);
            }
            cui_surface_end(ui);
        }
        if (sheet_large_type)
            cui_end_box(ui);
        break;
    }
    case 51: {
        if (popover_nested) {
            gallery_nested_popover(ui, &t, width, height, disabled);
            break;
        }
        bool positioned = gallery_popover_position.mode == CUI_POPOVER_POSITION_ANCHOR;
        if (positioned)
            cui_begin_box(ui, cui_id_from(ui, "popover-position-stage"),
                          (cui_box){.width = width - 48,
                                    .height = height - 48,
                                    .align_x = popover_edge ? CUI_ALIGN_END : CUI_ALIGN_CENTER,
                                    .align_y = popover_edge ? CUI_ALIGN_END : CUI_ALIGN_CENTER,
                                    .inert = popover_inert,
                                    .opacity = popover_opacity,
                                    .custom_opacity = true});
        cui_id trigger = cui_id_from(ui, "popover-trigger");
        cui_str trigger_label = cui_string("Open account card");
        bool opening = false;
        if (popover_secondary_trigger) {
            bool activated = false;
            cui_button_ex(ui, trigger, &t, trigger_label,
                          (cui_button_options){.disabled = disabled,
                                               .open = popover_surface.overlay.open,
                                               .on_click_event = popover_keyboard_or_touch,
                                               .action_user = &activated});
            if (!disabled && popover_surface.overlay.open)
                popover_keep_trigger_touch(ui, trigger);
            bool secondary = cui_popover_take_secondary_press(ui, trigger);
            if (activated || secondary) {
                opening = !popover_surface.overlay.open;
                if (!opening)
                    cui_surface_request_close(ui, &popover_surface, CUI_SURFACE_CLOSED);
            }
        } else {
            opening = cui_button(ui, trigger, &t, trigger_label, disabled);
        }
        if (opening) {
            if (popover_dismissal)
                popover_open = true;
            else
                cui_surface_open(ui, &popover_surface, trigger);
        }
        cui_rect anchor = cui_bounds(ui, trigger);
        popover_anchor_used = anchor;
        cui_surface_options options = {.viewport = {0, 0, width, height},
                                       .anchor = anchor,
                                       .width = width > 500 ? 340 : width - 48,
                                       .height = 190,
                                       .margin = 12,
                                       .side = CUI_POPUP_BELOW,
                                       .popover_appearance = popover_appearance == 1
                                                                 ? CUI_POPOVER_APPEARANCE_NONE
                                                                 : CUI_POPOVER_APPEARANCE_SOURCE};
        if (popover_appearance == 2)
            options.popover_refinement = (cui_popover_refinement){
                .flags = CUI_POPOVER_REFINE_BACKGROUND | CUI_POPOVER_REFINE_FOREGROUND |
                         CUI_POPOVER_REFINE_RADIUS | CUI_POPOVER_REFINE_PADDING |
                         CUI_POPOVER_REFINE_BORDER,
                .background = t.secondary,
                .foreground = t.secondary_foreground,
                .border = t.focus,
                .radius = 14,
                .padding = 16,
                .border_width = 2};
        cui_str name = cui_string("Alex Morgan");
        cui_str role = cui_string("Project maintainer");
        bool admitted;
        if (popover_dismissal)
            admitted = cui_popover_begin_controlled_v1(
                           ui, &t, &popover_surface, name, role, options, gallery_popover_position,
                           CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER,
                           (cui_popover_control_v1){.trigger = trigger,
                                                    .open = popover_open,
                                                    .on_dismiss = popover_dismiss,
                                                    .user = &popover_open})
                           .submitted;
        else
            admitted = cui_popover_begin_with_outside_focus(ui, &t, &popover_surface, name, role,
                                                            options, gallery_popover_position,
                                                            CUI_POPOVER_OUTSIDE_FOCUS_KEEP_POINTER);
        if (admitted) {
            cui_id updates = cui_id_from(ui, "popover-updates");
            if (opening)
                cui_focus(ui, updates);
            cui_avatar(ui, cui_id_from(ui, "popover-avatar"), &t, cui_string("Alex Morgan"), 40);
            cui_checkbox(ui, updates, &t, cui_string("Notify me about releases"), &popover_updates,
                         false);
            if (cui_button(ui, cui_id_from(ui, "popover-profile"), &t, cui_string("View profile"),
                           false)) {
                if (popover_dismissal) {
                    popover_open = false;
                    cui_invalidate(ui);
                } else
                    cui_surface_close(ui, &popover_surface, CUI_SURFACE_ACCEPTED);
            }
            cui_surface_end(ui);
        }
        (void)cui_popover_link_trigger(ui, &popover_surface, trigger, admitted);
        if (positioned)
            cui_end_box(ui);
        float previews_y = positioned ? 24 : height - t.control_height - 24;
        cui_begin_absolute_box(ui, 0, (cui_box){0},
                               (cui_rect){24, previews_y, width - 48, t.control_height});
        cui_checkbox(ui, cui_id_from(ui, "popover-previews"), &t, cui_string("Show previews"),
                     &popover_previews, disabled);
        cui_end_box(ui);
        if (positioned && popover_modal && dialog_surface.overlay.open) {
            cui_surface_options modal = {.viewport = {0, 0, width, height},
                                         .width = width > 500 ? 260 : width - 72,
                                         .height = 120,
                                         .layer = 200};
            if (cui_surface_begin(ui, &t, &dialog_surface, cui_string("Layering modal"),
                                  cui_string("The account card remains painted below."), modal)) {
                if (cui_button(ui, cui_id_from(ui, "popover-layer-close"), &t,
                               cui_string("Close layering modal"), false))
                    cui_surface_close(ui, &dialog_surface, CUI_SURFACE_ACCEPTED);
                cui_surface_end(ui);
            }
        }
        break;
    }
    case 43: {
        cui_checkbox(ui, cui_id_from(ui, "tree-reorder-mode"), &t, cui_string("Reorder files"),
                     &tree_order_mode, disabled);
        if (tree_order_mode) {
            tree_drop = gallery_tree_order(&t, width - 48, disabled);
            break;
        }
        cui_id id = cui_id_from(ui, "tree"), actions = cui_id_from(ui, "tree-actions");
        cui_str filter_label = cui_string("Filter files");
        cui_input_result filter =
            cui_input_ex(ui, cui_id_from(ui, "tree-filter"), &t, filter_label, tree_filter_edit,
                         &tree_filter_input,
                         (cui_input_options){.width = width - 48,
                                             .placeholder = filter_label,
                                             .disabled = disabled,
                                             .clipboard = &gallery_edit_clipboard});
        if (filter.changed) {
            (void)cui_tree_set_filter(tree, cui_edit_get_text(tree_filter_edit));
            tree_reveal_filtered_out = false;
            cui_invalidate(ui);
        }
        cui_begin_box(ui, 0, (cui_box){.row = width >= 300, .gap = 12});
        cui_checkbox(ui, cui_id_from(ui, "tree-multi-selection"), &t, cui_string("Select multiple"),
                     &tree_select_multiple, disabled);
        cui_checkbox(ui, cui_id_from(ui, "tree-file-details"), &t, cui_string("File details"),
                     &tree_show_details, disabled);
        cui_end_box(ui);
        if (gallery_tree_prepare() != CUI_TREE_OK)
            cui_label(ui, &t, cui_string("Unable to update the file list."));
        cui_tree_options options = {.disabled = disabled,
                                    .width = width - 48,
                                    .height = 192,
                                    .row_height = 32,
                                    .dt = host_dt};
        bool docs_loaded = cui_tree_branch_state_at(tree, TREE_DOCS_INDEX) == CUI_TREE_BRANCH_AUTO;
        bool revealing = tree_reveal_pending && !docs_loaded;
        if (cui_button(ui, cui_id_from(ui, "tree-reveal"), &t,
                       cui_string(revealing ? "Loading Typography.md…" : "Reveal Typography.md"),
                       disabled || revealing)) {
            tree_reveal_pending = true;
            if (!docs_loaded && !tree_docs_due)
                tree_docs_due = host_seconds + .6;
            cui_invalidate(ui);
        }
        if (tree_reveal_pending && docs_loaded) {
            tree_reveal_pending = false;
            tree_reveal_filtered_out = !cui_tree_reveal_item(tree, &tree_state, TREE_TYPOGRAPHY_KEY,
                                                             options, CUI_TREE_REVEAL_CENTER, true);
        }
        if (tree_reveal_filtered_out)
            cui_label(ui, &t, cui_string("Typography.md is hidden by the filter."));
        cui_tree_presentation presentation = {.content = gallery_tree_file, .user = tree};
        cui_tree_interaction_result result;
        if (tree_select_multiple) {
            result = cui_tree_present_multi(
                         ui, id, &t, tree, &tree_state, &tree_selection, options, presentation,
                         (cui_tree_multi_handler){.on_expansion_change = gallery_tree_expansion})
                         .interactions;
            static char selection_status[32];
            snprintf(selection_status, sizeof selection_status, "%zu selected",
                     tree_selection.count);
            cui_label(ui, &t, cui_string(selection_status));
        } else {
            result = cui_tree_present_interactions(
                ui, id, &t, tree, &tree_state, &tree_selected, options, presentation,
                (cui_tree_interaction_handler){.events.on_expansion_change =
                                                   gallery_tree_expansion});
        }
        next_wake = tree_docs_due;
        if (result.context_count) {
            tree_context_node = result.last_context.node_key;
            cui_rect anchor =
                result.last_context.has_anchor ? result.last_context.anchor : cui_bounds(ui, id);
            cui_context_menu_open(ui, &context_menu, cui_focused(ui), anchor);
        }
        bool has_rows = cui_tree_visible_count(tree) != 0;
        if (!has_rows)
            cui_label(ui, &t, cui_string("No matching files."));
        if (cui_button(ui, actions, &t, cui_string("File actions"), disabled || !has_rows)) {
            tree_context_node =
                !tree_select_multiple && tree_selected ? tree_selected : tree_state.cursor;
            cui_context_menu_open(ui, &context_menu, actions, cui_bounds(ui, actions));
        }
        if (context_menu.overlay.open) {
            cui_id inspect = cui_id_from(ui, "tree-inspect"),
                   select = cui_id_from(ui, "tree-select");
            const cui_menu_entry entries[] = {
                {.id = inspect, .label = cui_string("Inspect entry")},
                {.id = select,
                 .label = cui_string(tree_select_multiple ? "Toggle selection" : "Select entry")}};
            cui_id action = 0;
            cui_id row = cui_tree_row_id(id, tree_context_node);
            cui_str name = cui_string("File actions menu");
            if (cui_base_menu_tree(ui, row, name, entries, 2, &action, &context_menu, disabled,
                                   host_dt, false)) {
                if (action == inspect)
                    tree_inspected = tree_context_node;
                else if (action == select) {
                    if (tree_select_multiple) {
                        bool was_selected =
                            cui_tree_selection_contains(&tree_selection, tree_context_node);
                        (void)cui_tree_selection_set(&tree_selection, tree_context_node,
                                                     !was_selected);
                    } else {
                        tree_selected = tree_context_node;
                    }
                }
                cui_invalidate(ui);
            }
            cui_menu_popup_paint(ui, &t, name, entries, 2, &context_menu, context_menu.anchor,
                                 (cui_menu_tree_options){
                                     .popup = {.viewport = {0, 0, width, height}, .width = 168}});
        }
        size_t inspected;
        cui_tree_node entry;
        if (cui_tree_node_index(tree, tree_inspected, &inspected) &&
            cui_tree_get_node(tree, inspected, &entry)) {
            static char status[80];
            snprintf(status, sizeof status, "Inspected: %.*s", (int)entry.label.length,
                     entry.label.data);
            cui_label(ui, &t, cui_string(status));
        }
        break;
    }
    case 32:
    case 47:
    case 52: {
        const cui_menu_entry children[] = {
            {.id = cui_id_from(ui, "export-json"),
             .label = cui_string("JSON"),
             .shortcut = cui_string("Ctrl+J")},
            {.id = cui_id_from(ui, "export-text"), .label = cui_string("Plain text")},
            {.id = cui_id_from(ui, "export-pdf"), .label = cui_string(u8"Édition PDF")}};
        const cui_menu_entry entries[] = {
            {.id = cui_id_from(ui, "menu-standard"), .label = cui_string("Standard")},
            {.id = cui_id_from(ui, "menu-priority"), .label = cui_string("Priority")},
            {.id = cui_id_from(ui, "menu-unavailable"),
             .label = cui_string("Unavailable"),
             .disabled = true},
            {.id = cui_id_from(ui, "menu-separator"), .kind = CUI_MENU_SEPARATOR},
            {.id = cui_id_from(ui, "menu-export"),
             .label = cui_string("Export"),
             .kind = CUI_MENU_SUBMENU,
             .children = children,
             .child_count = story == 32 ? 3 : 2},
            {.id = cui_id_from(ui, "menu-hidden"),
             .label = cui_string("Show hidden"),
             .kind = CUI_MENU_CHECK,
             .checked = &menu_checked},
            {.id = cui_id_from(ui, "menu-density"),
             .label = cui_string("Density"),
             .kind = CUI_MENU_LABEL},
            {.id = cui_id_from(ui, "menu-comfortable"),
             .label = cui_string("Comfortable"),
             .kind = CUI_MENU_RADIO,
             .radio_value = &menu_radio,
             .radio_option = 0},
            {.id = cui_id_from(ui, "menu-compact"),
             .label = cui_string("Compact"),
             .kind = CUI_MENU_RADIO,
             .radio_value = &menu_radio,
             .radio_option = 1}};
        cui_menu_tree_options options = {.popup = {.disabled = disabled,
                                                   .viewport = {0, 0, width, height},
                                                   .width = width > 500 ? 240 : (width - 48) * .7f,
                                                   .dt = host_dt,
                                                   .design_size = story == 32 ? design_size : 0},
                                         .keep_open_checks = true};
        bool invoked;
        if (story == 47) {
            cui_id target = cui_id_from(ui, "context-target");
            cui_button_ex(ui, target, &t, cui_string("Right-click this area"),
                          (cui_button_options){.disabled = disabled, .width = width - 48});
            invoked = cui_context_menu(ui, target, &t, cui_string("Context actions"), entries, 9,
                                       &menu_action, &context_menu, options);
        } else if (story == 52) {
            cui_dropdown_button_styles styles = {
                .paint_policy = (cui_dropdown_button_paint_policy)dropdown_paint,
                .custom_shadow = dropdown_shadow,
                .host_shadows_enabled = true};
            cui_dropdown_button_metadata metadata = {
                .action = {.custom_name = dropdown_names != 0,
                           .name = dropdown_names == 2 ? cui_string("")
                                                       : cui_string("Exporter le projet"),
                           .custom_tab_index = dropdown_order != 0,
                           .tab_index = dropdown_order == 2 ? 2 : -2,
                           .skip_tab = dropdown_skip == 1},
                .trigger = {.custom_name = dropdown_names != 0,
                            .name =
                                dropdown_names == 2 ? cui_string("") : cui_string("Autres exports"),
                            .custom_tab_index = dropdown_order != 0,
                            .tab_index = dropdown_order == 2 ? -2 : 2,
                            .skip_tab = dropdown_skip == 2},
                .toggle_semantics = dropdown_toggle != 0,
                .toggled = dropdown_toggle == 2};
            if (choice_typography)
                gallery_choice_type_begin();
            cui_dropdown_button_result result = cui_dropdown_button_with_metadata_ex(
                ui, cui_id_from(ui, "split-button"), cui_id_from(ui, "split-action"),
                cui_id_from(ui, "split-trigger"), &t, cui_string("Export workspace"),
                cui_string("Export options"), entries, 9, &menu_action, &menu_tree,
                (cui_dropdown_button_options){.disabled = disabled,
                                              .leading = cui_string("↓"),
                                              .variant =
                                                  (cui_dropdown_button_variant)dropdown_variant,
                                              .size = (cui_dropdown_button_size)dropdown_size,
                                              .design_size = design_size,
                                              .outline = dropdown_outline,
                                              .selected = dropdown_selected,
                                              .action_disabled = dropdown_action == 1,
                                              .action_loading = dropdown_action == 2,
                                              .hide_action = dropdown_halves == 1,
                                              .hide_menu = dropdown_halves == 2,
                                              .anchor = (cui_dropdown_button_anchor)dropdown_anchor,
                                              .custom = {{65, 40, 160, 255},
                                                         {255, 255, 255, 255},
                                                         {90, 60, 190, 255},
                                                         {40, 20, 120, 255}},
                                              .menu = options},
                &styles, &metadata);
            if (choice_typography)
                cui_end_box(ui);
            if (result.action_activated)
                clicks++;
            invoked = result.menu_activated;
            gallery_apply_control_cursor(cui_id_from(ui, "split-action"));
            gallery_apply_control_cursor(cui_id_from(ui, "split-trigger"));
        } else
            invoked = cui_menu_tree(ui, cui_id_from(ui, "menu"), &t, cui_string("Actions"), entries,
                                    9, &menu_action, &menu_tree, options);
        if (story != 47) {
            if (story == 32)
                gallery_apply_control_cursor(cui_id_from(ui, "menu"));
            for (size_t i = 0; i < sizeof entries / sizeof *entries; ++i)
                gallery_apply_control_cursor(entries[i].id);
            for (size_t i = 0; i < sizeof children / sizeof *children; ++i)
                gallery_apply_control_cursor(children[i].id);
        }
        if (invoked)
            menu_invocations++;
        char text[64];
        snprintf(text, sizeof(text), "Actions invoked: %d", menu_invocations);
        cui_label(ui, &t, cui_string(text));
        if (story == 52) {
            snprintf(text, sizeof(text), "Primary exports: %d", clicks);
            cui_label(ui, &t, cui_string(text));
        }
        break;
    }
    case 30:
    case 31: {
        const cui_rect viewport = {0, 0, width, height};
        const float dialog_width = fminf(width - 24, 370);
        const bool nested = story == 31 && select_in_dialog;
        if (nested && !gallery_choice_dialog_begin(ui, &t, viewport, dialog_width, true, disabled))
            break;
        cui_choice_item items[GALLERY_LIST_ITEM_COUNT] = {
            {cui_id_from(ui, "choice-a"), cui_string("Standard"), false},
            {cui_id_from(ui, "choice-b"), cui_string("Priority"), false},
            {cui_id_from(ui, "choice-c"), cui_string("Unavailable"), true}};
        size_t count = 3;
        if (story == 30 && list_bounded) {
            static const char *const additional[] = {
                "Economy", "Weekend",  "Overnight", "Morning", "Evening",
                "Two-day", "Same-day", "Pickup",    "Courier",
            };
            for (size_t i = 0; i < sizeof additional / sizeof *additional; i++)
                items[count++] = (cui_choice_item){cui_id_from(ui, additional[i]),
                                                   cui_string(additional[i]), false};
        }
        cui_list_options list_options = {.disabled = disabled,
                                         .dt = host_dt,
                                         .design_size = design_size,
                                         .visible_begin = list_state.first_visible,
                                         .visible_count = list_bounded ? 4 : 0};
        cui_choice_popup_options options = {.disabled = disabled,
                                            .viewport = viewport,
                                            .width = width > 360 ? 280 : width - 48,
                                            .size = (cui_list_size)control_size,
                                            .design_size = design_size,
                                            .dt = host_dt};
        if (nested)
            options.width = fminf(options.width, dialog_width - 2 * t.padding);
        if (choice_typography)
            gallery_choice_type_begin();
        if (story == 30 && multiple_mode)
            cui_list_multi(ui, cui_id_from(ui, "list"), &t, items, count, multi_selected,
                           &list_state, list_options);
        else if (story == 30)
            cui_list(ui, cui_id_from(ui, "list"), &t, items, count, &list_selection, &list_state,
                     list_options);
        else if (story == 31 && multiple_mode)
            cui_select_multi(ui, cui_id_from(ui, "select"), &t, cui_string("Delivery"),
                             cui_string("Select services"), items, 3, multi_selected, &select_popup,
                             options);
        else if (story == 31)
            cui_select(ui, cui_id_from(ui, "select"), &t, cui_string("Delivery"),
                       cui_string("Select a service"), items, 3, &select_selection, &select_popup,
                       options);
        else if (cui_menu(ui, cui_id_from(ui, "menu"), &t, cui_string("Actions"), items, 3,
                          &menu_action, &menu_popup, options))
            menu_invocations++;
        if (choice_typography)
            cui_end_box(ui);
        if (story == 31) {
            gallery_apply_control_cursor(cui_id_from(ui, "select"));
            for (size_t i = 0; i < count; ++i)
                gallery_apply_control_cursor(items[i].id);
        }
        if (story == 32) {
            char text[64];
            snprintf(text, sizeof(text), "Actions invoked: %d", menu_invocations);
            cui_label(ui, &t, cui_string(text));
        }
        if (nested)
            cui_surface_end(ui);
        break;
    }
    case 33: {
        cui_id id = cui_id_from(ui, "number");
        cui_number_input(
            ui, id, &t, cui_string("Quantity"), &number_state, &number,
            (cui_number_options){.minimum = 0,
                                 .maximum = 100,
                                 .step = 1,
                                 .has_minimum = true,
                                 .has_maximum = true,
                                 .disabled = disabled,
                                 .size = (cui_number_size)control_size,
                                 .design_size = design_size,
                                 .width = fmaxf(width > 360 ? 280 : width - 48,
                                                gallery_number_width(design_size, t.font_size))});
        gallery_apply_control_cursor(id);
        gallery_apply_control_cursor(cui_numeric_part_id(id, 1));
        gallery_apply_control_cursor(cui_numeric_part_id(id, 2));
        char text[64];
        snprintf(text, sizeof(text), "Controlled value: %.2f", number);
        cui_label(ui, &t, cui_string(text));
        break;
    }
    case 34: {
        cui_pagination_ex(ui, cui_id_from(ui, "pagination"), &t, &page_number, 20,
                          (cui_pagination_options){
                              .compact = pagination_mode == 0,
                              .custom_size = pagination_custom_size,
                              .disabled = disabled,
                              .design_size = design_size,
                              .available_width = fmaxf(1, width - 48),
                              .visible_pages = pagination_visible_pages,
                              .icon_only = pagination_mode == 2,
                              .ellipsis_viewport = {0, 0, width, height},
                              .tooltip_viewport = {0, 0, width, height},
                              .navigation = pagination_mode == 3 ? CUI_PAGINATION_NAV_CHEVRONS
                                                                 : CUI_PAGINATION_NAV_DEFAULT,
                              .labels = pagination_french ? &pagination_labels_fr : NULL});
        char text[64];
        snprintf(text, sizeof(text), pagination_french ? "Page %zu sur 20" : "Page %zu of 20",
                 page_number);
        cui_label(ui, &t, cui_string(text));
        break;
    }
    case 35: {
        cui_rating_present(
            ui, cui_id_from(ui, "rating"), &t, cui_string("Rate your experience"), &rating,
            (cui_rating_options){.maximum = 5,
                                 .half_steps = rating_half_steps,
                                 .disabled = disabled,
                                 .width = fmaxf(1, fminf(width - 48, 360))},
            (cui_rating_presentation){.design_size = design_size,
                                      .selection = CUI_RATING_STEP_DOWN_FILLED,
                                      .hover_preview = rating_hover_preview,
                                      .custom_fill = rating_hearts,
                                      .fill = theme == 1 ? (cui_color){251, 113, 145, 255}
                                                         : (cui_color){190, 49, 85, 255},
                                      .outline_icon = rating_hearts ? &rating_heart_outline : NULL,
                                      .fill_icon = rating_hearts ? &rating_heart_fill : NULL});
        char message[48];
        snprintf(message, sizeof(message), "Your rating: %g / 5", (double)rating);
        cui_label(ui, &t, cui_string(message));
        break;
    }
    case 36: {
        float available_width = fmaxf(0, width - 48);
        cui_design_metrics metrics;
        const float scoped_size = 23;
        if (stepper_mode != STEPPER_BUTTONS && stepper_design_size != CUI_DESIGN_INHERIT) {
            if (cui_design_measure(stepper_design_size, t.font_size / 16, &metrics))
                available_width /= fmaxf(1, metrics.font_size / t.font_size);
        } else if (stepper_scoped_type)
            available_width /= fmaxf(1, scoped_size / t.font_size);
        bool vertical = stepper_axis == STEPPER_VERTICAL ||
                        (stepper_axis == STEPPER_AUTO &&
                         !cui_responsive_at_least(cui_responsive_query(available_width, NULL),
                                                  CUI_BREAKPOINT_SM));
        if (cui_checkbox(ui, cui_id_from(ui, "stepper-details"), &t,
                         cui_string("Details confirmed"), &stepper_details_confirmed, disabled))
            stepper_validation_failed = false;
        const cui_step steps[3] = {
            {cui_string("Details"), cui_string("Confirm before continuing"),
             stepper_validation_failed ? CUI_STEP_ERROR
             : current_step > 0        ? CUI_STEP_COMPLETE
                                       : CUI_STEP_ACTIVE,
             false},
            {cui_string("Review"), cui_string("Review application"),
             current_step > 1 ? CUI_STEP_COMPLETE : CUI_STEP_PENDING, false},
            {cui_string("Finish"), cui_string("Ready to submit"), CUI_STEP_PENDING, false}};
        cui_id stepper = cui_id_from(ui, "stepper");
        cui_stepper_navigation_handler handler = {gallery_stepper_request, NULL};
        if (stepper_scoped_type) {
            cui_begin_box(ui, 0, (cui_box){.width = -1});
            cui_set_text_defaults_v2(
                ui, (cui_text_defaults_v2){
                        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT |
                                  CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT,
                        .font_size = scoped_size,
                        .line_height = 31,
                        .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD}});
        }
        if (stepper_mode == STEPPER_BUTTONS)
            cui_stepper_navigation(ui, stepper, &t, steps, 3, current_step, vertical, disabled,
                                   handler);
        else {
            cui_stepper_icon icons[3] = {0};
            if (stepper_icons) {
                gallery_stepper_icon_data();
                for (unsigned i = 0; i < 3; ++i)
                    icons[i] = (cui_stepper_icon){.present = true,
                                                  .bitmap = {stepper_icon_pixels[i], 8, 8, 32, 1}};
            }
            cui_stepper_visual_options options = {.vertical = vertical,
                                                  .disabled = disabled,
                                                  .density = stepper_density,
                                                  .design_size = stepper_design_size,
                                                  .icons = stepper_icons ? icons : NULL,
                                                  .icon_count = stepper_icons ? 3 : 0};
            if (stepper_mode >= STEPPER_FILL) {
                cui_stepper_layout layout = CUI_STEPPER_LAYOUT_FILL;
                if (stepper_mode == STEPPER_WRAPPED_FILL)
                    layout = CUI_STEPPER_LAYOUT_WRAPPED_FILL;
                else if (stepper_mode == STEPPER_CENTERED_FILL)
                    layout = CUI_STEPPER_LAYOUT_CENTERED_FILL;
                cui_stepper_presentation_options presentation = {
                    .layout = layout,
                    .height = vertical && layout == CUI_STEPPER_LAYOUT_FILL ? height * .6f : 0,
                    .custom_palette = true,
                    .palette = {
                        .normal = t.secondary,
                        .hover = cui_color_mix_oklab(t.secondary, t.secondary_foreground, .12f),
                        .pressed = cui_color_mix_oklab(t.secondary, t.secondary_foreground, .22f),
                        .foreground = t.secondary_foreground}};
                cui_stepper_present(ui, stepper, &t, steps, 3, current_step, options, presentation,
                                    handler);
            } else
                cui_stepper_visual_navigation(ui, stepper, &t, steps, 3, current_step, options,
                                              handler);
        }
        if (stepper_scoped_type)
            cui_end_box(ui);
        char status[160];
        snprintf(status, sizeof status, "Step %zu of 3", current_step + 1);
        cui_label(ui, &t, cui_string(status));
        snprintf(status, sizeof status, "Navigation requests: %u", stepper_request_count);
        cui_label(ui, &t, cui_string(status));
        if (stepper_validation_failed)
            cui_label(ui, &t, cui_string("Confirm details to continue."));

        break;
    }
    case 37: {
        const cui_rect viewport = {0, 0, width, height};
        const float dialog_width = fminf(width - 24, 370);
        if (combo_in_dialog &&
            !gallery_choice_dialog_begin(ui, &t, viewport, dialog_width, false, disabled))
            break;
        const cui_choice_item items[GALLERY_COMBOBOX_ITEM_COUNT] = {
            {cui_id_from(ui, "combo-a"), cui_string("Apple"), false},
            {cui_id_from(ui, "combo-b"), cui_string("Apricot"), false},
            {cui_id_from(ui, "combo-c"), cui_string("Banana"), false},
            {cui_id_from(ui, "combo-d"), cui_string("Unavailable"), true},
            {cui_id_from(ui, "combo-e"), cui_string(u8"P\u00eache blanche"), false}};
        cui_choice_item filtered[GALLERY_COMBOBOX_ITEM_COUNT];
        cui_combobox_result result;
        cui_choice_popup_options options = {.disabled = disabled,
                                            .viewport = viewport,
                                            .width = width > 360 ? 280 : width - 48,
                                            .size = (cui_list_size)control_size,
                                            .design_size = design_size,
                                            .dt = host_dt};
        if (combo_in_dialog)
            options.width = fminf(options.width, dialog_width - 2 * t.padding);
        if (choice_typography)
            gallery_choice_type_begin();
        if (multiple_mode) {
            bool filtered_selected[GALLERY_COMBOBOX_ITEM_COUNT];
            result = cui_combobox_multi(
                ui, cui_id_from(ui, "combobox"), &t, cui_string("Find fruits"), query, items,
                GALLERY_COMBOBOX_ITEM_COUNT, filtered, filtered_selected,
                GALLERY_COMBOBOX_ITEM_COUNT, multi_selected, &combo_popup, options);
        } else
            result =
                cui_combobox(ui, cui_id_from(ui, "combobox"), &t, cui_string("Find a fruit"), query,
                             items, GALLERY_COMBOBOX_ITEM_COUNT, filtered,
                             GALLERY_COMBOBOX_ITEM_COUNT, &combo_selection, &combo_popup, options);
        if (choice_typography)
            cui_end_box(ui);
        gallery_apply_control_cursor(cui_id_from(ui, "combobox"));
        for (size_t i = 0; i < GALLERY_COMBOBOX_ITEM_COUNT; ++i)
            gallery_apply_control_cursor(items[i].id);
        char text[64];
        snprintf(text, sizeof(text), "%zu matching options", result.matching_count);
        cui_label(ui, &t, cui_string(text));
        if (combo_in_dialog)
            cui_surface_end(ui);
        break;
    }
    case 38: {
        cui_id trigger = cui_id_from(ui, "trap-trigger"), close = cui_id_from(ui, "trap-close");
        cui_overlay_update(ui, &trap);
        if (cui_button(ui, trigger, &t, cui_string("Open focus trap"), disabled))
            cui_overlay_open(ui, &trap, trigger);
        size_t count;
        cui_frame_events(ui, &count);
        for (size_t i = 0; i < count; i++)
            if (cui_event_activation(ui, i) == close)
                cui_overlay_close(ui, &trap);
        if (trap.open) {
            cui_rect bounds = {24, 80, width - 48, 156};
            cui_overlay_set_bounds(&trap, bounds);
            if (cui_overlay_begin(ui, &trap)) {
                cui_begin_portal(ui, trap.id,
                                 (cui_box){.padding = 12,
                                           .gap = 8,
                                           .background = t.surface,
                                           .border = t.border,
                                           .border_width = 1,
                                           .radius = t.radius},
                                 bounds, 100);
                cui_label(ui, &t, cui_string("Tab cycles within this scope."));
                cui_button(ui, cui_id_from(ui, "trap-first"), &t, cui_string("First control"),
                           false);
                cui_button(ui, close, &t, cui_string("Close scope"), false);
                cui_end_box(ui);
                cui_overlay_end(ui);
            }
        }
        break;
    }
    case 39: {
        cui_label(ui, &t, cui_string("Copy the sample text or read the system clipboard."));
        cui_begin_box(ui, cui_id_from(ui, "clipboard-actions"), (cui_box){.row = true, .gap = 8});
        cui_clipboard(ui, cui_id_from(ui, "copy"), &t, &clipboard_button,
                      (cui_clipboard_options){
                          .copy = {.value = cui_string("Hello from CUI"),
                                   .accessibility_label = cui_string("Copy text"),
                                   .write = gallery_copy_text,
                                   .on_result = gallery_copy_result,
                                   .disabled = disabled},
                          .design_size = design_size,
                          .tooltip = cui_string("Copy the sample text"),
                          .tooltip_state = &clipboard_tooltip,
                          .tooltip_options = {.viewport = {0, 0, width, height}, .width = 180}});
        if (cui_button_ex(ui, cui_id_from(ui, "paste"), &t, cui_string("Read text"),
                          (cui_button_options){.disabled = disabled, .design_size = design_size}))
            clipboard_read_requested = true;
        cui_end_box(ui);
        char preview[132];
        size_t length = strlen(clipboard_status);
        memcpy(preview, clipboard_status, length + 1);
        bool shortened = false;
        while (length &&
               cui_measure_text(ui, (cui_str){preview, length}, t.font_size).width > width - 68) {
            shortened = true;
            length--;
            while (length && ((unsigned char)preview[length] & 0xc0) == 0x80)
                length--;
            preview[length] = 0;
        }
        if (shortened)
            memcpy(preview + length, "...", 4);
        cui_label(ui, &t, cui_string(preview));
        break;
    }
    case 40: {
        gallery_apply_date_typography(ui);
        const cui_id trigger = cui_id_from(ui, "date-picker");
        cui_date_picker_presentation_v1 presentation = {
            .pattern = gallery_date_pattern(), .design_size = design_size, .minimal = date_minimal};
        float trigger_width =
            fminf(date_display_pattern == 2 ? 320 : 280, width - 2 * preview_padding);
        bool previous_time = date_time_enabled;
        cui_checkbox(ui, cui_id_from(ui, "date-time-mode"), &t, cui_string("Date + time"),
                     &date_time_enabled, disabled);
        if (previous_time != date_time_enabled) {
            cui_overlay_close(ui, &date_picker.overlay);
            cui_overlay_close(ui, &date_range_picker.overlay);
            cui_overlay_close(ui, &date_actions.picker.overlay);
            if (date_time_enabled) {
                date_time_value.date = date_selection.start;
                date_time_change_count = 0;
                date_time_popup = (cui_date_picker_popup_event){0};
                cui_date_time_picker_init(
                    &date_time_picker, cui_id_from(ui, "date-time-popup"),
                    cui_date_valid(date_selection.start) ? date_selection.start : date);
            } else {
                cui_overlay_close(ui, &date_time_picker.actions.picker.overlay);
                cui_date_picker_init(&date_picker, cui_id_from(ui, "date-popup"),
                                     cui_date_valid(date_selection.start) ? date_selection.start
                                                                          : date);
                cui_date_picker_actions_init(
                    &date_actions, cui_id_from(ui, "date-actions-popup"),
                    cui_date_valid(date_selection.start) ? date_selection.start : date);
                date_actions_value = (cui_date_picker_value){.dates = date_selection};
            }
        }
        if (date_time_enabled) {
            const cui_id clear = cui_id_from(ui, "date-time-clear-button");
            cui_checkbox(ui, cui_id_from(ui, "date-time-seconds"), &t,
                         cui_string("Include seconds"), &date_time_seconds, disabled);
            cui_checkbox(ui, cui_id_from(ui, "date-time-twelve"), &t, cui_string("12-hour clock"),
                         &date_time_twelve, disabled);
            cui_checkbox(ui, cui_id_from(ui, "date-time-clear"), &t,
                         cui_string("Clear button and Delete"), &date_time_clear, disabled);
            const cui_date_time_preset presets[] = {
                {.id = cui_id_from(ui, "date-time-launch"),
                 .label = cui_string("Launch day"),
                 .date = {2026, 11, 5}},
                {.id = cui_id_from(ui, "date-time-review"),
                 .label = cui_string("Timed review"),
                 .date = {2026, 12, 18},
                 .has_time = true,
                 .time = {23, 15, 30}},
            };
            char display[48];
            if (presentation.pattern.length) {
                const char *clock = date_time_twelve
                                        ? (date_time_seconds ? "%I:%M:%S %p" : "%I:%M %p")
                                        : (date_time_seconds ? "%T" : "%R");
                snprintf(display, sizeof display, "%s · %s", presentation.pattern.data, clock);
                presentation.pattern = cui_string(display);
            }
            cui_date_time_picker_present_scrollable_v1(
                ui, trigger, &t, cui_string("Date and time"), &date_time_picker, &date_time_value,
                (cui_date_time_picker_options){
                    .picker = {.calendar = {.first_weekday = 1,
                                            .cell_size = 28,
                                            .locale = cui_date_locale_builtin(
                                                (cui_date_locale_kind)date_locale)},
                               .viewport = {0, 0, width, height},
                               .disabled = disabled,
                               .width = trigger_width},
                    .calendar = {.presentation = {.month_toggle = true,
                                                  .neighboring_days = true,
                                                  .today = calendar_today}},
                    .precision = date_time_seconds ? CUI_DATE_TIME_SECOND : CUI_DATE_TIME_MINUTE,
                    .twelve_hour = date_time_twelve,
                    .default_time = {9, 30, 0},
                    .presets = presets,
                    .preset_count = 2,
                    .clear_id = clear,
                    .clear_label = cui_string("Clear date"),
                    .cleanable = date_time_clear,
                    .delete_policy = date_time_clear ? CUI_DATE_PICKER_DELETE_SCOPE
                                                     : CUI_DATE_PICKER_DELETE_OFF},
                presentation, NULL,
                (cui_date_time_picker_handlers){
                    .selection = {gallery_date_time_changed, &date_time_change_count},
                    .popup = {gallery_date_popup, &date_time_popup}});
            gallery_apply_control_cursor(trigger);
            gallery_apply_control_cursor(clear);
            gallery_show_date_popup(ui, &t, date_time_popup);
            char changes[48];
            snprintf(changes, sizeof changes, "Date and time changes: %u", date_time_change_count);
            cui_label(ui, &t, cui_string(changes));
            date_selection = (cui_date_selection){.start = date_time_value.date};
            break;
        }
        bool previous_actions = date_actions_enabled;
        cui_checkbox(ui, cui_id_from(ui, "date-actions-mode"), &t, cui_string("Date-only actions"),
                     &date_actions_enabled, disabled);
        if (previous_actions != date_actions_enabled) {
            cui_overlay_close(ui, &date_picker.overlay);
            cui_overlay_close(ui, &date_range_picker.overlay);
            cui_date_picker_actions_init(&date_actions, cui_id_from(ui, "date-actions-popup"),
                                         cui_date_valid(date_selection.start) ? date_selection.start
                                                                              : date);
            date_actions_value = (cui_date_picker_value){.dates = date_selection};
            date_actions_change_count = 0;
            date_actions_popup = (cui_date_picker_popup_event){0};
        }
        if (date_actions_enabled) {
            const cui_id clear = cui_id_from(ui, "date-actions-clear");
            cui_checkbox(ui, cui_id_from(ui, "date-actions-clear-mode"), &t,
                         cui_string("Clear button and Delete"), &date_actions_clear, disabled);
            const cui_date_picker_preset presets[] = {
                {.id = cui_id_from(ui, "date-preset-launch"),
                 .label = cui_string("Launch day"),
                 .value = {.dates = {.start = {2026, 11, 5}}}},
                {.id = cui_id_from(ui, "date-preset-review"),
                 .label = cui_string("Review day"),
                 .value = {.dates = {.start = {2026, 12, 18}}}},
            };
            cui_date_picker_actions_present_scrollable_v1(
                ui, trigger, &t, cui_string("Date"), &date_actions, &date_actions_value,
                (cui_date_picker_actions_options){
                    .picker = {.calendar = {.first_weekday = 1,
                                            .cell_size = 28,
                                            .locale = cui_date_locale_builtin(
                                                (cui_date_locale_kind)date_locale)},
                               .viewport = {0, 0, width, height},
                               .disabled = disabled,
                               .width = trigger_width},
                    .calendar = {.presentation = {.month_toggle = true,
                                                  .neighboring_days = true,
                                                  .today = calendar_today}},
                    .presets = presets,
                    .preset_count = 2,
                    .clear_id = clear,
                    .clear_label = cui_string("Clear date"),
                    .cleanable = date_actions_clear,
                    .delete_policy = date_actions_clear ? CUI_DATE_PICKER_DELETE_SCOPE
                                                        : CUI_DATE_PICKER_DELETE_OFF},
                presentation, NULL,
                (cui_date_picker_actions_handlers){
                    .selection = {gallery_date_actions_changed, &date_actions_change_count},
                    .popup = {gallery_date_popup, &date_actions_popup}});
            gallery_apply_control_cursor(trigger);
            gallery_apply_control_cursor(clear);
            gallery_show_date_popup(ui, &t, date_actions_popup);
            char changes[48];
            snprintf(changes, sizeof changes, "Date changes: %u", date_actions_change_count);
            cui_label(ui, &t, cui_string(changes));
            date_selection = date_actions_value.dates;
            break;
        }
        if (cui_checkbox(ui, cui_id_from(ui, "date-range-mode"), &t, cui_string("Date range"),
                         &date_range_enabled, disabled)) {
            cui_overlay_close(ui, &date_picker.overlay);
            cui_overlay_close(ui, &date_range_picker.overlay);
        }
        const cui_calendar_options calendar = {
            .first_weekday = 1,
            .cell_size = 28,
            .range = date_range_enabled,
            .locale = cui_date_locale_builtin((cui_date_locale_kind)date_locale),
        };
        cui_date_picker_state *picker = date_range_enabled ? &date_range_picker : &date_picker;
        cui_date_selection *selection =
            date_range_enabled ? &date_range_selection : &date_selection;
        cui_checkbox(ui, cui_id_from(ui, "date-entry-mode"), &t,
                     cui_string(date_range_enabled ? "Type a date range" : "Type a date"),
                     &date_entry_enabled, disabled);
        if (date_entry_enabled) {
            cui_date_entry_options entry = {.calendar = calendar,
                                            .width = trigger_width,
                                            .design_size = design_size,
                                            .clipboard = &gallery_edit_clipboard};
            entry.calendar.disabled = disabled;
            cui_date_entry_result result =
                date_range_enabled
                    ? cui_date_range_entry(ui, cui_id_from(ui, "date-range-entry"), &t,
                                           cui_string("Date range text"), selection, entry,
                                           (cui_date_selection_handler){0})
                    : cui_date_entry(ui, cui_id_from(ui, "date-entry"), &t, cui_string("Date text"),
                                     &selection->start, entry, (cui_date_selection_handler){0});
            if (result.changed)
                cui_calendar_init(&picker->calendar, selection->start);
        }
        cui_date_picker_popup_event *popup = date_range_enabled ? &date_range_popup : &date_popup;
        cui_date_picker_present_scrollable_v1(
            ui, trigger, &t, cui_string(date_range_enabled ? "Date range" : "Date"), picker,
            selection,
            (cui_date_picker_options){.calendar = calendar,
                                      .viewport = {0, 0, width, height},
                                      .disabled = disabled,
                                      .width = trigger_width},
            (cui_date_picker_calendar_options){.presentation = {.month_toggle = true,
                                                                .neighboring_days = true,
                                                                .today = calendar_today}},
            presentation, NULL, (cui_date_picker_handlers){.popup = {gallery_date_popup, popup}});
        gallery_apply_control_cursor(trigger);
        gallery_show_date_popup(ui, &t, *popup);
        break;
    }
    case GALLERY_ORDERED_TIME:
        for (unsigned i = 0; i < 2; i++) {
            cui_label(ui, &t, cui_string(ordered_time_labels[i]));
            cui_time_field_result_v1 time = cui_time_field_from_frame_v1(
                ui, cui_id_from(ui, ordered_time_keys[i]), &t, cui_string(ordered_time_labels[i]),
                design_size, (cui_time_handler){0});
            if (time.changed)
                ordered_time_saved = false;
        }
        if (cui_button(ui, cui_id_from(ui, "ordered-time-save"), &t, cui_string("Save schedule"),
                       disabled))
            ordered_time_saved = true;
        if (ordered_time_saved) {
            cui_str status = cui_string("Schedule saved.");
            (void)cui_interact(ui, cui_id_from(ui, "ordered-time-status"), CUI_ROLE_STATUS, status,
                               false, false, 0);
            cui_label(ui, &t, status);
        }
        break;
    case 41: {
        if (!time_field_initialized) {
            if (cui_time_field_options_init_v1(&time_field_options) != CUI_TIME_TEXT_OK ||
                cui_time_locale_init_v1(&time_field_locale) != CUI_TIME_TEXT_OK) {
                cui_label(ui, &t, cui_string("Time configuration unavailable"));
                break;
            }
            static const char *digits[] = {"٠", "١", "٢", "٣", "٤", "٥", "٦", "٧", "٨", "٩"};
            for (unsigned i = 0; i < 10; ++i)
                time_field_locale.digits[i] = cui_string(digits[i]);
            time_field_locale.separator = cui_string("·");
            time_field_locale.am = cui_string("ص");
            time_field_locale.pm = cui_string("م");
            time_field_options.text.precision = CUI_TIME_TEXT_SECOND;
            if (cui_time_field_state_init_v1(&time_field_state, time_value, &time_field_options) !=
                CUI_TIME_TEXT_OK) {
                cui_label(ui, &t, cui_string("Time state unavailable"));
                break;
            }
            time_field_initialized = true;
        }
        bool changed = false;
        cui_begin_box(ui, cui_id_from(ui, "time-format-controls"),
                      (cui_box){.row = width >= 420, .gap = 4});
        changed |= cui_checkbox(ui, cui_id_from(ui, "time-arabic"), &t, cui_string("Arabic"),
                                &time_field_arabic, disabled);
        changed |= cui_checkbox(ui, cui_id_from(ui, "time-twelve"), &t, cui_string("12-hour"),
                                &time_field_twelve, disabled);
        changed |= cui_checkbox(ui, cui_id_from(ui, "time-seconds"), &t, cui_string("Seconds"),
                                &time_field_seconds, disabled);
        cui_end_box(ui);
        cui_begin_box(ui, cui_id_from(ui, "time-validation-controls"),
                      (cui_box){.row = width >= 420, .gap = 4});
        changed |= cui_checkbox(ui, cui_id_from(ui, "time-bounds"), &t, cui_string("Bounds"),
                                &time_field_bounds, disabled);
        cui_checkbox(ui, cui_id_from(ui, "time-readonly"), &t, cui_string("Read only"),
                     &time_field_readonly, disabled);
        cui_checkbox(ui, cui_id_from(ui, "time-invalid"), &t, cui_string("Invalid"),
                     &time_field_invalid, disabled);
        cui_end_box(ui);
        if (changed) {
            if (++time_field_options.edit_generation == 0)
                time_field_options.edit_generation = 1;
            /* The owner explicitly removes hidden seconds; the widget never truncates. */
            if (!time_field_seconds)
                time_value.second = 0;
        }
        time_field_options.text.locale = time_field_arabic ? &time_field_locale : NULL;
        time_field_options.text.cycle = time_field_twelve ? CUI_TIME_TEXT_H12 : CUI_TIME_TEXT_H23;
        time_field_options.text.precision =
            time_field_seconds ? CUI_TIME_TEXT_SECOND : CUI_TIME_TEXT_MINUTE;
        time_field_options.text.flags =
            time_field_bounds ? CUI_TIME_TEXT_HAS_MINIMUM_V1 | CUI_TIME_TEXT_HAS_MAXIMUM_V1 : 0;
        time_field_options.text.minimum = (cui_time){9, 0, 0};
        time_field_options.text.maximum = (cui_time){17, 30, 0};
        time_field_options.flags = CUI_TIME_FIELD_IME_V1 |
                                   (disabled ? CUI_TIME_FIELD_DISABLED_V1 : 0) |
                                   (time_field_readonly ? CUI_TIME_FIELD_READONLY_V1 : 0) |
                                   (time_field_invalid ? CUI_TIME_FIELD_OWNER_INVALID_V1 : 0);
        const char *names[] = {"ساعة", "دقيقة", "ثانية", "فترة"};
        for (unsigned i = 0; i < 4; ++i)
            time_field_options.segment_names[i] =
                time_field_arabic ? cui_string(names[i]) : (cui_str){0};
        time_field_result = cui_time_field_with_size_v1(
            ui, cui_id_from(ui, "time-field"), &t, cui_string("Time"), &time_field_state,
            &time_value, &time_field_options, design_size,
            (cui_time_handler){gallery_time_changed, NULL});
        char text[96];
        snprintf(text, sizeof text, "%02u:%02u:%02u · changes %zu · validation %u", time_value.hour,
                 time_value.minute, time_value.second, time_field_changes,
                 (unsigned)time_field_result.validation);
        cui_label(ui, &t, cui_string(text));
        if (time_field_bounds)
            cui_label(ui, &t, cui_string("Inclusive 09:00–17:30; rejected edits keep the value."));
        if (time_field_result.status != CUI_TIME_TEXT_OK)
            cui_label(ui, &t, cui_string("Time configuration error"));
        if (cui_button(ui, cui_id_from(ui, "time-clear-validation"), &t,
                       cui_string("Clear validation"), disabled)) {
            if (cui_time_field_clear_validation_v1(&time_field_state) == CUI_TIME_TEXT_OK)
                redraw = true;
        }
        break;
    }
    case 42: {
        const cui_color_hsla popup_palette[] = {{.62f, .8f, .56f, 1},  {.42f, .7f, .35f, 1},
                                                {.08f, .9f, .54f, 1},  {.96f, .7f, .54f, 1},
                                                {.76f, .6f, .52f, 1},  {.53f, .66f, .5f, .6f},
                                                {.13f, .82f, .48f, 1}, {.55f, .24f, .39f, 1}};
        cui_color_picker_popup_result popup = cui_color_picker_popup(
            ui, cui_id_from(ui, "accent-picker"), &t, cui_string("Accent color"), &color_popup,
            (cui_color_picker_popup_options){.viewport = {0, 0, width, height},
                                             .palette = popup_palette,
                                             .palette_count =
                                                 sizeof popup_palette / sizeof *popup_palette,
                                             .placeholder = cui_string("Choose an accent"),
                                             .clipboard = &gallery_edit_clipboard,
                                             .width = fminf(280, width - 48),
                                             .design_size = design_size,
                                             .disabled = disabled,
                                             .hsla_tab = true},
            (cui_color_picker_popup_handler){0});
        if (popup.commit.cause)
            ++color_popup_commits;
        char popup_status[80];
        snprintf(popup_status, sizeof popup_status, "Accent commits: %zu%s", color_popup_commits,
                 popup.rejected_submits ? " · enter a complete hex color" : "");
        cui_label(ui, &t, cui_string(popup_status));
        color_popup_channel_changes += popup.channels.applied_count;
        snprintf(popup_status, sizeof popup_status, "Channel updates: %zu",
                 color_popup_channel_changes);
        cui_label(ui, &t, cui_string(popup_status));
        cui_label(ui, &t, cui_string("Inline color controls"));
        const cui_color palette[] = {
            {35, 102, 80, 255}, {88, 101, 242, 255}, {227, 134, 49, 255}, {221, 71, 82, 255}};
        cui_color_picker(ui, cui_id_from(ui, "color-picker"), &t, &color_state, &chosen_color,
                         (cui_color_picker_options){.alpha = true,
                                                    .disabled = disabled,
                                                    .width = width > 360 ? 280 : width - 68,
                                                    .palette = palette,
                                                    .palette_count = 4});
        cui_label(ui, &t, cui_string("Hex draft · Enter commits"));
        cui_color_entry_result entry = cui_color_entry(
            ui, cui_id_from(ui, "color-hex-entry"), &t, cui_string("Hex color"), &color_entry,
            (cui_color_entry_options){.disabled = disabled,
                                      .width = width > 360 ? 280 : width - 68},
            (cui_color_entry_handler){0});
        if (entry.commit_count && entry.committed.present) {
            chosen_color = entry.committed.color;
            color_entry_commits += entry.commit_count;
            redraw = true;
        }
        char entry_status[96];
        snprintf(entry_status, sizeof entry_status, "Hex commits: %zu%s", color_entry_commits,
                 entry.status == CUI_COLOR_HEX_INCOMPLETE ? " · incomplete draft" : "");
        cui_label(ui, &t, cui_string(entry_status));
        color_entry_restore = cui_button(ui, cui_id_from(ui, "color-hex-restore"), &t,
                                         cui_string("Use picker color"), disabled);
        if (color_entry_restore)
            redraw = true;
        break;
    }
    default:
        cui_label(ui, &t, cui_string("This component has no browser story yet."));
        break;
    }
    if (story != 75 && story != 80)
        cui_end_box(ui);
    cui_touch_page_dispatch(&page_touch_host, ui);
    if (background_frame) {
        if (!cui_end_frame_v2(ui, &draw_v2))
            return 0;
    } else
        draw = cui_end_frame(ui);
    if (command_open_pending) {
        if (cui_last_error(ui) == CUI_OK) {
            command_actions += command_open_pending;
            redraw = true;
        }
        command_open_pending = 0;
    }
    if (tree_drop.source && cui_last_error(ui) == CUI_OK) {
        tree_order_pending = tree_drop;
        redraw = true;
    }
    if (tabs_move.moved && cui_last_error(ui) == CUI_OK)
        apply_tabs_move(tabs_items, tabs_mode ? 12 : 3, tabs_move);
    if (story == 51 && gallery_popover_position.mode == CUI_POPOVER_POSITION_ANCHOR) {
        /* Bounds queries during composition refer to the preceding layout.
         * Settle a moved/resized trigger before returning the preview to idle. */
        cui_rect current = cui_bounds(ui, cui_id_from(ui, "popover-trigger"));
        if (current.x != popover_anchor_used.x || current.y != popover_anchor_used.y ||
            current.w != popover_anchor_used.w || current.h != popover_anchor_used.h)
            redraw = true;
    }
    cui_touch_page_finish(&page_touch_host, ui);
    if (notification_clear) {
        cui_notification_clear(&notification_state, host_seconds);
        notification_clear = false;
        redraw = true;
    }
    while (notification_pushes > 0) {
        notification_push(false);
        notification_pushes--;
        redraw = true;
    }
    if (notification_plain) {
        notification_push(true);
        notification_plain = false;
        redraw = true;
    }
    if (conversation_mutation) {
        if (conversation_mutation == 1 && conversation_count < 256) {
            conversation_ids[conversation_count++] = ++conversation_serial;
            cui_message_scroller_append(conversation, 1);
        } else if (conversation_mutation == 2 && conversation_count < 256) {
            memmove(conversation_ids + 1, conversation_ids,
                    conversation_count * sizeof(*conversation_ids));
            conversation_ids[0] = ++conversation_serial;
            conversation_count++;
            cui_message_scroller_prepend(conversation, 1);
        } else if (conversation_mutation == 3 && conversation_count) {
            memmove(conversation_ids, conversation_ids + 1,
                    (--conversation_count) * sizeof(*conversation_ids));
            cui_message_scroller_splice(conversation, 0, 1, 0);
        }
        conversation_labels();
        conversation_mutation = 0;
        redraw = true;
    }
    semantics = cui_semantics(ui, &semantic_count);
    return cui_last_error(ui) == CUI_OK;
}
int gallery_error(void) {
    return ui ? cui_last_error(ui) : CUI_ERROR_LIFECYCLE;
}
int gallery_cursor(void) {
    return (int)cui_pointer_cursor(ui);
}
void gallery_sidebar_options(int mode, int side, int collapsed, int large_text) {
    sidebar_mode = mode >= CUI_SIDEBAR_ICON && mode <= CUI_SIDEBAR_NONE ? mode : CUI_SIDEBAR_ICON;
    sidebar_side = side == CUI_SIDEBAR_RIGHT ? CUI_SIDEBAR_RIGHT : CUI_SIDEBAR_LEFT;
    sidebar_collapsed = collapsed != 0;
    sidebar_large_text = large_text != 0;
}
float gallery_sidebar_stats(unsigned field) {
    switch (field) {
    case 0:
        return sidebar_collapsed;
    case 1:
        return sidebar_state.width;
    case 2:
        return sidebar_state.scroll.y;
    case 3:
        return sidebar_actions;
    case 4:
        return sidebar_selected;
    case 5:
        return sidebar_state.render_child;
    default:
        return 0;
    }
}
void gallery_textarea_options(int rows, int auto_grow, int readonly, int no_wrap, int details) {
    textarea_rows = rows >= 1 && rows <= 8 ? rows : 4;
    textarea_auto_grow = auto_grow != 0;
    textarea_readonly = readonly != 0;
    textarea_no_wrap = no_wrap != 0;
    textarea_details = details != 0;
}
float gallery_textarea_stats(unsigned field) {
    cui_edit_state state = cui_edit_get_state(textarea_edit);
    switch (field) {
    case 0:
        return (float)cui_edit_get_text(textarea_edit).length;
    case 1:
        return (float)textarea_state.count;
    case 2:
        return (float)state.cursor;
    case 3:
        return (float)state.anchor;
    case 4:
        return textarea_state.scroll_y;
    case 5:
        return textarea_state.viewport.h;
    case 6:
        return (float)textarea_result.error;
    default:
        return 0;
    }
}
const char *gallery_textarea_text(void) {
    return cui_edit_get_text(textarea_edit).data;
}
void gallery_description_options(int columns, int vertical, int plain, int size) {
    description_columns = columns >= 1 && columns <= 3 ? columns : 3;
    description_vertical = vertical != 0;
    description_plain = plain != 0;
    description_size = size >= 0 && size <= 3 ? size : 0;
}
void gallery_status_options(int right, int custom) {
    status_right = right != 0;
    status_custom = custom != 0;
}
void gallery_chrome_typography(int enabled) {
    chrome_typography = enabled != 0;
}
void gallery_dock_title_mode(int automatic) {
    dock_auto_titles = automatic != 0;
}
void gallery_date_locale(int locale) {
    date_locale = locale >= -1 && locale <= CUI_DATE_LOCALE_JA ? locale : -1;
}
void gallery_date_typography(int enabled) {
    date_typography = enabled != 0;
}
void gallery_date_display_pattern(int pattern, int minimal) {
    date_minimal = minimal != 0;
    date_display_pattern = pattern == 1 || pattern == 2 ? pattern : 0;
}
void gallery_calendar_today(int year, unsigned month, unsigned day) {
    cui_date supplied = {year, month, day};
    calendar_today = cui_date_valid(supplied) ? supplied : (cui_date){0};
}
static unsigned gallery_date_number(cui_date value) {
    return (unsigned)(value.year * 10000 + value.month * 100 + value.day);
}

unsigned gallery_date_value(void) {
    return gallery_date_number(date_selection.start);
}
void gallery_resizable_nested_options(int nested) {
    if (resizable_nested != (nested != 0)) {
        cui_resizable_clear(&resizable_state);
        cui_resizable_clear(&resizable_inner_state);
        resizable_last_event = NULL;
    }
    resizable_nested = nested != 0;
}
void gallery_resizable_options(int vertical, int disabled) {
    if (resizable_nested)
        vertical = 0;
    if (resizable_vertical != (vertical != 0)) {
        cui_resizable_clear(&resizable_state);
        resizable_last_event = NULL;
    }
    resizable_vertical = vertical != 0;
    resizable_disabled = disabled != 0;
}
float gallery_resizable_size(unsigned index) {
    return index < resizable_state.count ? resizable_state.slots[index].size : 0;
}
void gallery_icon_options(int choice, int size, int rotate, int color, int layout) {
    icon_layout = layout >= 0 && layout <= 4 ? layout : 0;
    icon_choice = choice >= 0 && choice < 3 ? choice : 0;
    icon_size = size >= CUI_ICON_INHERITED && size <= CUI_ICON_LARGE ? size : CUI_ICON_MEDIUM;
    icon_rotate = rotate != 0;
    icon_color = color != 0;
}
float gallery_icon_stats(unsigned field) {
    switch (field) {
    case 0:
        return (float)icon_state.parse_count;
    case 1:
        return (float)icon_state.raster_count;
    case 2:
        return (float)icon_state.cache_bytes;
    case 3:
        return (float)icon_state.error;
    default:
        return 0;
    }
}
/* A host picker supplies opaque sRGB bytes; the controlled model preserves alpha. */
int gallery_screen_color(unsigned rgb) {
    if (rgb > 0xffffffu)
        return 0;
    chosen_color.r = (uint8_t)(rgb >> 16);
    chosen_color.g = (uint8_t)(rgb >> 8);
    chosen_color.b = (uint8_t)rgb;
    return 1;
}
unsigned gallery_color_rgba(void) {
    return ((unsigned)chosen_color.r << 24) | ((unsigned)chosen_color.g << 16) |
           ((unsigned)chosen_color.b << 8) | chosen_color.a;
}
void gallery_toolbar_options(int size, int grouped, int show_input, int serif) {
    toolbar_size =
        size >= CUI_TOOLBAR_SMALL && size <= CUI_TOOLBAR_CUSTOM ? size : CUI_TOOLBAR_MEDIUM;
    toolbar_grouped = grouped != 0;
    toolbar_show_input = show_input != 0;
    toolbar_serif = serif != 0;
}
unsigned gallery_toolbar_activations(unsigned index) {
    return index < 4 ? toolbar_activations[index] : index == 4 ? toolbar_query_changes : 0;
}
unsigned gallery_toolbar_cursor(void) {
    return toolbar_query ? (unsigned)cui_edit_get_state(toolbar_query).cursor : 0;
}
void gallery_title_options(int decoration, int override_close, int fullscreen) {
    title_decoration =
        decoration >= CUI_WINDOW_BROWSER && decoration <= CUI_WINDOW_NATIVE_TRAFFIC_LIGHTS
            ? decoration
            : CUI_WINDOW_BROWSER;
    title_override = override_close != 0;
    title_fullscreen = fullscreen != 0;
}
unsigned gallery_title_action(unsigned index) {
    return index < 7 ? title_actions[index] : index == 7 ? title_closed : title_maximized;
}
unsigned gallery_count(void) {
    return (unsigned)(draw_v2.abi_version ? draw_v2.count : draw.count);
}
unsigned gallery_draw_version(void) {
    return draw_v2.abi_version ? draw_v2.abi_version : 1;
}
static const cui_draw_command *gallery_legacy_command(unsigned i) {
    if (i >= gallery_count())
        return NULL;
    if (!draw_v2.abi_version)
        return &draw.commands[i];
    const cui_draw_command_v2 *v = &draw_v2.commands[i];
    return v->kind < CUI_DRAW_V2_BACKGROUND && v->kind == (uint32_t)v->payload.legacy.type
               ? &v->payload.legacy
               : NULL;
}
#ifdef CUI_GALLERY_SHAPED_TEXT
static unsigned char gallery_text_key[CUI_CANVAS_TEXT_KEY_CAPACITY];
size_t gallery_shaped_text_key(unsigned index) {
    return cui_canvas_text_key(gallery_text_key, gallery_legacy_command(index));
}
const unsigned char *gallery_shaped_text_key_data(void) {
    return gallery_text_key;
}
int gallery_prepare_shaped_text(unsigned index, unsigned width, unsigned height, float scale,
                                double left, double top, double right, double bottom,
                                size_t limit) {
    return cui_canvas_text_prepare(&gallery_text_tile, gallery_font, gallery_legacy_command(index),
                                   width, height, scale, left, top, right, bottom, limit);
}
double gallery_shaped_text_field(unsigned field) {
    const unsigned data[] = {gallery_text_tile.x, gallery_text_tile.y, gallery_text_tile.width,
                             gallery_text_tile.height};
    if (field < 4)
        return data[field];
    return field < 8 ? gallery_text_tile.ink[field - 4] : 0;
}
const unsigned char *gallery_shaped_text_pixels(void) {
    return gallery_text_tile.pixels;
}
#endif

static unsigned char *gallery_background_pixels;
static size_t gallery_background_capacity;
static cui_background_prepared_query gallery_background_raster;

int gallery_prepare_background(unsigned i, unsigned width, unsigned height, float scale, float x,
                               float y, float w, float h, unsigned remaining_bytes) {
    gallery_background_raster = (cui_background_prepared_query){0};
    if (draw_v2.abi_version != CUI_DRAW_ABI_V2 || draw_v2.header_size != sizeof(draw_v2) ||
        draw_v2.command_stride != sizeof(cui_draw_command_v2) || draw_v2.error != CUI_OK ||
        draw_v2.required_features != CUI_DRAW_V2_FEATURE_BACKGROUNDS ||
        draw_v2.background_output != CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1 || i >= draw_v2.count ||
        draw_v2.commands[i].kind != CUI_DRAW_V2_BACKGROUND)
        return 0;
    const cui_draw_v2_support *support = &gallery_background_frame.support;
    const cui_render_v2_options options = {
        .size = sizeof(cui_render_v2_options),
        .background_output = draw_v2.background_output,
        .viewport_width = width,
        .viewport_height = height,
        .scale_x = scale,
        .scale_y = scale,
        .cpu_bytes = support->cpu_bytes,
        .texture_bytes = support->texture_bytes,
        .transfer_bytes = support->transfer_bytes,
        .metadata_bytes = support->metadata_bytes,
        .max_pixels = support->max_pixels,
        .max_pixels_per_background = support->max_pixels_per_background,
    };
    cui_rect clip = {x, y, w, h};
    cui_background_draw_v2 background = draw_v2.commands[i].payload.background;
    cui_background_prepared_query plan;
    if (cui_background_prepare_query(background, &options, clip, &plan) != CUI_OK ||
        plan.bytes > remaining_bytes)
        return 0;
    if (!plan.bytes)
        return 1;
    if (plan.bytes > gallery_background_capacity) {
        unsigned char *pixels = realloc(gallery_background_pixels, plan.bytes);
        if (!pixels)
            return 0;
        gallery_background_pixels = pixels;
        gallery_background_capacity = plan.bytes;
    }
    return cui_background_prepare_raster(background, &options, clip, gallery_background_pixels,
                                         plan.stride, plan.bytes,
                                         &gallery_background_raster) == CUI_OK;
}
unsigned gallery_background_raster_field(unsigned field) {
    switch (field) {
    case 0:
        return (unsigned)gallery_background_raster.physical_x;
    case 1:
        return (unsigned)gallery_background_raster.physical_y;
    case 2:
        return gallery_background_raster.width;
    case 3:
        return gallery_background_raster.height;
    default:
        return 0;
    }
}
const unsigned char *gallery_background_raster_pixels(void) {
    return gallery_background_raster.bytes ? gallery_background_pixels : NULL;
}
float gallery_command(unsigned i, unsigned field) {
    const cui_draw_command *c = gallery_legacy_command(i);
    if (!c) {
        if (!draw_v2.abi_version || i >= draw_v2.count)
            return 0;
        const cui_draw_command_v2 *v = &draw_v2.commands[i];
        if (v->kind != CUI_DRAW_V2_BACKGROUND)
            return field == 0 ? -1 : 0;
        const cui_rect b = v->payload.background.bounds;
        const float values[] = {CUI_DRAW_V2_BACKGROUND, b.x, b.y, b.w, b.h};
        return field < sizeof values / sizeof *values ? values[field] : 0;
    }
    switch (field) {
    case 0:
        return c->type;
    case 1:
        return c->bounds.x;
    case 2:
        return c->bounds.y;
    case 3:
        return c->bounds.w;
    case 4:
        return c->bounds.h;
    case 5:
        return c->color.r;
    case 6:
        return c->color.g;
    case 7:
        return c->color.b;
    case 8:
        return c->color.a;
    case 9:
        return c->radius;
    case 10:
        return c->stroke;
    case 11:
        return c->font_size;
    case 12:
        return c->custom_corners;
    case 13:
        return c->corner_radii.top_left;
    case 14:
        return c->corner_radii.top_right;
    case 15:
        return c->corner_radii.bottom_left;
    case 16:
        return c->corner_radii.bottom_right;
    case 17:
        return c->custom_border_edges;
    case 18:
        return c->border_edges.left;
    case 19:
        return c->border_edges.right;
    case 20:
        return c->border_edges.top;
    case 21:
        return c->border_edges.bottom;
    case 22:
        return c->text_style.weight;
    case 23:
        return c->text_style.italic;
    case 24:
        return c->text_style.monospace;
    case 25:
        return c->text_paint.kind;
    case 26:
        return c->text_paint.x0;
    case 27:
        return c->text_paint.y0;
    case 28:
        return c->text_paint.x1;
    case 29:
        return c->text_paint.y1;
    case 30:
        return (float)c->text_paint.stop_count;
    case 71:
        return c->type == CUI_DRAW_MESH ? (float)c->mesh.vertex_count : 0;
    case 72:
        return c->mesh.origin_x;
    case 73:
        return c->mesh.origin_y;
    case 74:
        return c->mesh.scale;
    case 75:
        return c->mesh.color.r;
    case 76:
        return c->mesh.color.g;
    case 77:
        return c->mesh.color.b;
    case 78:
        return c->mesh.color.a;
    default:
        if (field >= 79 && c->type == CUI_DRAW_MESH) {
            size_t vertex = (field - 79) / 4;
            if (vertex >= c->mesh.vertex_count || !c->mesh.vertices)
                return 0;
            cui_mesh_vertex v = c->mesh.vertices[vertex];
            const float values[] = {v.x, v.y, v.s, v.t};
            return values[(field - 79) % 4];
        }
        if (field >= 31 && field < 71) {
            size_t stop = (field - 31) / 5;
            if (stop >= c->text_paint.stop_count || !c->text_paint.stops)
                return 0;
            cui_text_gradient_stop s = c->text_paint.stops[stop];
            const float values[] = {s.position, s.color.r, s.color.g, s.color.b, s.color.a};
            return values[(field - 31) % 5];
        }
        return 0;
    }
}
float gallery_shadow_value(unsigned i, unsigned field) {
    const cui_draw_command *c = gallery_legacy_command(i);
    if (!c || (c->type != CUI_DRAW_DROP_SHADOW && c->type != CUI_DRAW_INSET_SHADOW) || field >= 16)
        return 0;
    const cui_drop_shadow_paint *p = &c->shadow;
    const float values[] = {
        p->caster.x,       p->caster.y,        p->caster.w,          p->caster.h,
        p->radii.top_left, p->radii.top_right, p->radii.bottom_left, p->radii.bottom_right,
        p->layer.offset_x, p->layer.offset_y,  p->layer.sigma,       p->layer.spread,
        p->layer.color.r,  p->layer.color.g,   p->layer.color.b,     p->layer.color.a};
    return values[field];
}
const char *gallery_command_text(unsigned i) {
    const cui_draw_command *c = gallery_legacy_command(i);
    return c && c->type == CUI_DRAW_TEXT ? c->text.data : NULL;
}
uint32_t gallery_command_family(unsigned i) {
    const cui_draw_command *c = gallery_legacy_command(i);
    return c && c->type == CUI_DRAW_TEXT ? c->text_style.family : 0;
}
unsigned gallery_command_length(unsigned i) {
    const cui_draw_command *c = gallery_legacy_command(i);
    return c && c->type == CUI_DRAW_TEXT ? (unsigned)c->text.length : 0;
}
const char *gallery_command_paragraph(unsigned i) {
    const cui_draw_command *c = gallery_legacy_command(i);
    return c && c->type == CUI_DRAW_TEXT ? c->text_source.paragraph.data : NULL;
}
unsigned gallery_command_paragraph_length(unsigned i) {
    const cui_draw_command *c = gallery_legacy_command(i);
    return c && c->type == CUI_DRAW_TEXT ? (unsigned)c->text_source.paragraph.length : 0;
}
float gallery_typography_bottom(void) {
    cui_rect bounds = cui_bounds(ui, cui_id_from(ui, "typography-sample"));
    return bounds.y + bounds.h;
}
unsigned gallery_bitmap_pixels(unsigned i) {
    const cui_draw_command *c = gallery_legacy_command(i);
    return c && c->type == CUI_DRAW_IMAGE ? (unsigned)(uintptr_t)c->bitmap.bitmap.pixels : 0;
}
unsigned gallery_bitmap_revision(unsigned i, unsigned high) {
    const cui_draw_command *c = gallery_legacy_command(i);
    if (!c || c->type != CUI_DRAW_IMAGE)
        return 0;
    uint64_t revision = c->bitmap.bitmap.revision;
    return (unsigned)(high ? revision >> 32 : revision);
}
double gallery_bitmap(unsigned i, unsigned field) {
    const cui_draw_command *c = gallery_legacy_command(i);
    if (!c || c->type != CUI_DRAW_IMAGE)
        return 0;
    const cui_bitmap_paint *paint = &c->bitmap;
    switch (field) {
    case 0:
        return paint->bitmap.width;
    case 1:
        return paint->bitmap.height;
    case 2:
        return (double)paint->bitmap.stride;
    case 3:
        return paint->source.x;
    case 4:
        return paint->source.y;
    case 5:
        return paint->source.w;
    case 6:
        return paint->source.h;
    case 7:
        return paint->opacity;
    case 8:
        return paint->grayscale;
    case 9:
        return paint->custom_tint;
    case 10:
        return paint->tint.r;
    case 11:
        return paint->tint.g;
    case 12:
        return paint->tint.b;
    case 13:
        return paint->tint.a;
    default:
        return 0;
    }
}
int gallery_tab_compare(unsigned a, unsigned b) {
    if (a >= semantic_count || b >= semantic_count)
        return 0;
    const cui_semantic *x = &semantics[a], *y = &semantics[b];
    size_t xn = x->tab_path_count + 1, yn = y->tab_path_count + 1;
    for (size_t n = 0; n < xn && n < yn; n++) {
        int xv = n < x->tab_path_count ? x->tab_path[n] : x->tab_index;
        int yv = n < y->tab_path_count ? y->tab_path[n] : y->tab_index;
        if (xv != yv)
            return xv < yv ? -1 : 1;
    }
    if (xn != yn)
        return xn < yn ? -1 : 1;
    return a == b ? 0 : a < b ? -1 : 1;
}
unsigned gallery_semantic_count(void) {
    return (unsigned)semantic_count;
}
float gallery_semantic(unsigned i, unsigned field) {
    if (i >= semantic_count)
        return 0;
    const cui_semantic *s = &semantics[i];
    switch (field) {
    case 0:
        return s->role;
    case 1:
        return s->bounds.x;
    case 2:
        return s->bounds.y;
    case 3:
        return s->bounds.w;
    case 4:
        return s->bounds.h;
    case 5:
        return s->disabled;
    case 6:
        return s->checked;
    case 7:
        return s->focused;
    case 8:
        return s->value;
    case 9:
        return s->tab_index;
    case 10:
        return s->details.expanded;
    case 11:
        return s->details.selected;
    case 12:
        return s->details.minimum;
    case 13:
        return s->details.maximum;
    case 14:
        return s->details.busy;
    case 15:
        return s->details.multiselectable;
    case 16:
        return s->details.orientation;
    case 17:
        return s->details.scrollable;
    case 18:
        return s->details.scroll_x;
    case 19:
        return s->details.scroll_y;
    case 20:
        return s->details.scroll_max_x;
    case 21:
        return s->details.scroll_max_y;
    case 22:
        return s->details.row_index;
    case 23:
        return s->details.column_index;
    case 24:
        return s->details.row_count;
    case 25:
        return s->details.column_count;
    case 26:
        return s->details.readonly;
    case 27:
        return s->details.required;
    case 28:
        return s->details.invalid;
    case 29:
        return s->details.multiline;
    case 30:
        return s->details.level;
    case 31:
        return s->details.pos_in_set;
    case 32:
        return s->details.set_size;
    case 33:
        return s->details.focusable;
    case 34:
        return s->details.pointer_activatable;
    case 35:
        return s->details.handles_tab;
    case 36:
        return s->tab_ordered;
    case 37:
        return s->tab_stop_disabled;
    case 38:
        return cui_accessibility_action_supported(ui, s->id, CUI_ACCESSIBILITY_FOCUS);
    case 39:
        return (float)cui_semantic_column_span_v1(ui, i);
    case 40:
        return (float)cui_semantic_modal_state_v1(ui, i);
    case 41:
        return (float)cui_semantic_popup_v1(ui, i);
    case 42:
        return cui_semantic_expandable_v1(ui, i);
    case 43:
        return cui_semantic_toggle_button_v1(ui, i);
    case 44:
        return (float)gallery_accessibility_range(i);
    case 45:
        return gallery_accessibility_spinbutton(i);
    default:
        return 0;
    }
}
const char *gallery_semantic_name(unsigned i) {
    return i < semantic_count ? semantics[i].name.data : NULL;
}
unsigned gallery_semantic_length(unsigned i) {
    return i < semantic_count ? (unsigned)semantics[i].name.length : 0;
}
const char *gallery_semantic_description(unsigned i) {
    return i < semantic_count ? semantics[i].details.description.data : NULL;
}
unsigned gallery_semantic_description_length(unsigned i) {
    return i < semantic_count ? (unsigned)semantics[i].details.description.length : 0;
}
const char *gallery_semantic_text_value(unsigned i) {
    return cui_semantic_text_value_v1(ui, i).data;
}
unsigned gallery_semantic_text_value_length(unsigned i) {
    return (unsigned)cui_semantic_text_value_v1(ui, i).length;
}
void gallery_table_pin(int pinned) {
    if (!table || table_pinned == (pinned != 0))
        return;
    if (pinned)
        cui_table_move_column(table, 101, 0);
    for (size_t c = 0; c < 3; c++)
        table_columns[c].fixed_left = pinned && table_columns[c].key == 101;
    cui_table_row *rows =
        table_uses_staged_rows(table_mode) ? table_staged_rows[table_active_buffer] : table_rows;
    if (cui_table_bind(table, rows, cui_table_rows(table), table_columns, 3) == CUI_TABLE_OK)
        table_pinned = pinned != 0;
}
void gallery_table_mode(int mode) {
    if (!table || mode == (int)table_mode || mode < TABLE_BASIC || mode > TABLE_WINDOW)
        return;
    if (mode == TABLE_WINDOW) {
        const cui_table_row_window_v1 empty = {.logical_count = TABLE_WINDOW_TOTAL};
        if (cui_table_bind_window_v1(table_window.model, empty, table_window_columns, 2) ==
            CUI_TABLE_OK) {
            cui_table_cancel_window_focus_v1(table_window.model);
            table_window.state = (cui_table_state){0};
            table_window.first = table_window.count = 0;
            table_arrival_at = 0;
            table_mode = TABLE_WINDOW;
        }
        return;
    }
    cui_table_row *rows = table_rows;
    unsigned buffer = 0;
    size_t count = mode == TABLE_EMPTY ? 0 : TABLE_INITIAL_ROWS;
    if (table_uses_staged_rows((table_story)mode)) {
        if (table_uses_staged_rows(table_mode))
            buffer = 1 - table_active_buffer;
        rows = table_staged_rows[buffer];
        if (mode == TABLE_PAGED) {
            count = TABLE_PAGE_SIZE;
            for (size_t i = 0; i < count; ++i)
                rows[i] = table_file_row(i);
        } else {
            memcpy(rows, table_rows, sizeof(table_rows));
        }
    }
    if (cui_table_bind(table, rows, count, table_columns, 3) == CUI_TABLE_OK) {
        const cui_border_edges name_padding = {.left = 16, .right = 8, .top = 2, .bottom = 6};
        (void)cui_table_set_column_padding(table, 101,
                                           mode == TABLE_COMPOSED ? &name_padding : NULL);
        table_mode = (table_story)mode;
        table_active_buffer = buffer;
        table_arrival_at = 0;
        table_page_failed = false;
        table_state = (cui_table_state){.selection = table_selection, .selection_capacity = 64};
    }
}
int gallery_table_selection_mode(int mode) {
    if (mode >= CUI_TABLE_SELECT_ROW && mode <= CUI_TABLE_SELECT_CELL)
        table_selection_mode = (cui_table_selection_mode)mode;
    return table_selection_mode;
}
void gallery_table_appearance(int custom_header, int striped, int merged_cells, int cell_styles) {
    table_custom_header = custom_header != 0;
    table_striped = striped != 0;
    table_merged_cells = merged_cells != 0;
    table_part_styles = cell_styles != 0;
}
void gallery_disclosure_options(int mode, int multiple) {
    if (mode >= 0 && mode <= 7 && mode != disclosure_mode) {
        disclosure_mode = mode;
        memset(accordion_motion, 0, sizeof(accordion_motion));
        memset(accordion_nested_open, 0, sizeof(accordion_nested_open));
        memset(&collapsible_motion, 0, sizeof(collapsible_motion));
    }
    if (disclosure_multiple && !multiple) {
        bool kept = false;
        for (size_t i = 0; i < 3; i++) {
            if (open[i] && !kept)
                kept = true;
            else
                open[i] = false;
        }
    }
    disclosure_multiple = multiple != 0;
}
float gallery_disclosure_progress(int index) {
    const cui_disclosure_motion *motion = previous_story == 20 && index >= 0 && index < 3
                                              ? &accordion_motion[index]
                                              : &collapsible_motion;
    return motion->initialized ? motion->progress : -1;
}

int gallery_disclosure_actions(void) {
    return disclosure_actions;
}
void gallery_notification_options(int anchor, int kind, int autohide, int typography) {
    if (anchor >= 0 && anchor <= CUI_NOTIFICATION_RIGHT_CENTER)
        notification_state.settings.placement = (cui_notification_anchor)anchor;
    notification_kind = kind >= 0 && kind <= CUI_NOTIFICATION_ERROR ? kind : CUI_NOTIFICATION_INFO;
    notification_autohide = autohide != 0;
    notification_typography = typography != 0;
}
unsigned gallery_notification_stats(unsigned field) {
    switch (field) {
    case 0:
        return (unsigned)notification_state.count;
    case 1:
        return notification_clicks;
    case 2:
        return notification_actions;
    case 3:
        return notification_closes;
    default:
        return 0;
    }
}
float gallery_notification_entry(unsigned index, unsigned field) {
    if (index >= notification_state.count)
        return 0;
    const cui_notification_entry *entry = &notification_state.entries[index];
    switch (field) {
    case 0:
        return entry->phase;
    case 1:
        return (float)entry->remaining;
    case 2:
        return entry->bounds.x;
    case 3:
        return entry->bounds.y;
    case 4:
        return entry->bounds.w;
    case 5:
        return entry->bounds.h;
    default:
        return 0;
    }
}
void gallery_tag_options(int variant, int color, int outline, int pill) {
    tag_variant = variant >= 0 && variant <= CUI_TAG_PALETTE ? variant : 0;
    tag_color = color >= 0 && color <= CUI_STATUS_COLOR_ROSE ? color : CUI_STATUS_COLOR_BLUE;
    tag_outline = outline != 0;
    tag_pill = pill != 0;
}
void gallery_marker_options(int variant, int loading, int alignment, int icon) {
    marker_variant = variant >= 0 && variant <= CUI_MARKER_BORDER ? variant : 0;
    marker_loading = loading >= 0 && loading <= 2 ? loading : 0;
    marker_alignment = alignment >= 0 && alignment <= CUI_MARKER_ALIGN_END ? alignment : 0;
    marker_icon = icon != 0;
}
void gallery_otp_options(int groups, int masked) {
    otp_groups = groups >= 1 && groups <= 3 ? groups : 2;
    otp_masked = masked != 0;
}
int gallery_otp_completions(void) {
    return otp_completions;
}
int gallery_otp_cursor(void) {
    return otp_state.cursor_visible;
}
double gallery_next_wake(void) {
    double delay = cui_get_redraw_schedule(ui).delay_seconds;
    double redraw_wake = host_seconds + delay;
    return delay > 0 && (!next_wake || redraw_wake < next_wake) ? redraw_wake : next_wake;
}
void gallery_group_mode(int mode) {
    if (mode >= 0 && mode <= 5)
        group_mode = mode;
}
int gallery_group_actions(void) {
    return group_actions;
}
void gallery_form_mode(int mode) {
    if (mode == form_mode || mode < 0 || mode > 3)
        return;
    form_mode = mode;
    if (mode == 0 || mode == 1) {
        cui_edit_select(form_email_edit, 0, cui_edit_get_text(form_email_edit).length);
        cui_edit_insert(form_email_edit,
                        cui_string(mode == 1 ? "ada.example.com" : "ada@example.com"));
    }
}
void gallery_form_typography(int larger_type) {
    form_large_type = larger_type != 0;
}
int gallery_form_submissions(void) {
    return form_submissions;
}
double gallery_sheet_motion(unsigned field) {
    return field == 0 ? sheet_surface.sheet_progress : sheet_surface.sheet_closing;
}
/* Browser-host descriptor. The first six values map directly to the portable
 * positioning descriptor; the remainder configure only this demonstration. */
void gallery_popover_options(int mode, int anchor, int custom_offset, float offset, int arrow,
                             float reference_rem, int edge, float opacity, int inert, int modal,
                             int secondary_trigger, int appearance, int dismissal) {
    const bool next_nested = mode == 2;
    if (next_nested != popover_nested) {
        if (popover_nested)
            cui_surface_close(ui, &dialog_surface, CUI_SURFACE_CANCELLED);
        cui_surface_close(ui, &popover_surface, CUI_SURFACE_CANCELLED);
        popover_open = false;
        popover_nested = next_nested;
    }
    gallery_popover_position = (cui_popover_position){
        .mode = mode == 1 ? CUI_POPOVER_POSITION_ANCHOR : CUI_POPOVER_POSITION_LEGACY,
        .anchor = anchor >= 0 && anchor <= 7 ? (cui_popover_anchor)anchor : CUI_POPOVER_TOP_LEFT,
        .reference_rem = isfinite(reference_rem) && reference_rem >= 0 && reference_rem <= 64
                             ? reference_rem
                             : 16,
        .offset = isfinite(offset) && offset >= -64 && offset <= 64 ? offset : 0,
        .custom_offset = custom_offset != 0,
        .arrow = arrow != 0};
    popover_edge = edge != 0;
    popover_opacity = isfinite(opacity) && opacity >= 0 && opacity <= 1 ? opacity : 1;
    popover_inert = inert != 0;
    popover_secondary_trigger = secondary_trigger != 0;
    popover_appearance = appearance;
    if (!popover_dismissal)
        popover_open = popover_surface.overlay.open;
    popover_dismissal = dismissal;
    bool next_modal = mode == 1 && modal != 0;
    if (next_modal && !popover_modal)
        cui_surface_open(ui, &dialog_surface, 0);
    else if (!next_modal && popover_modal)
        cui_surface_close(ui, &dialog_surface, CUI_SURFACE_CANCELLED);
    popover_modal = next_modal;
}
void gallery_dialog_options(int long_body, int backdrop, int large_type) {
    dialog_large_type = large_type != 0;
    dialog_long_body = long_body != 0;
    dialog_backdrop = backdrop == 1 || backdrop == 2 ? backdrop : 0;
}
void gallery_surface_variant(int variant, int appearance, int inset, int input, int header,
                             int typography) {
    if (surface_variant != variant)
        sheet_surface.sheet_size = 0;
    surface_variant = variant;
    sheet_appearance = appearance;
    sheet_inset = inset != 0;
    sheet_input_option = input == 1   ? CUI_SHEET_INPUT_NONMODAL_V1
                         : input == 2 ? CUI_SHEET_INPUT_TRAPPED_FOCUS_V1
                                      : CUI_SHEET_INPUT_MODAL_V1;
    sheet_custom_header = header != 0;
    sheet_large_type = typography != 0;
}
int gallery_surface_open(int surface) {
    const cui_surface_state *states[] = {&dialog_surface, &alert_dialog_surface, &sheet_surface,
                                         &popover_surface, &nested_surface};
    return surface >= 0 && surface < 5 && states[surface]->overlay.open;
}
int gallery_alert_attempts(void) {
    return alert_attempts;
}
void gallery_input_mode(int mode) {
    if (mode < 0 || mode > 9 || (mode == 9 && !input_regex_ready))
        mode = 0;
    if (input_mode != mode)
        input_rejected = false;
    input_mode = mode;
}
unsigned gallery_input_selection(unsigned field) {
    cui_edit_state state = cui_edit_get_state(gallery_input_model());
    return (unsigned)(field == 0 ? state.anchor : field == 2 ? state.length : state.cursor);
}
unsigned gallery_combobox_query_selection(unsigned endpoint) {
    const cui_edit_state state = cui_edit_get_state(query);
    return (unsigned)(endpoint ? state.cursor : state.anchor);
}
int gallery_clicks(void) {
    return clicks;
}

int gallery_redraw(void) {
    return redraw || cui_get_redraw_schedule(ui).immediate;
}
float gallery_hover_state(unsigned field) {
    switch (field) {
    case 0:
        return cui_hovered(ui, cui_id_from(ui, "hover-trigger"));
    case 1:
        return cui_hovered(ui, cui_id_from(ui, "hover-card"));
    case 2:
        return card_state.open;
    case 3:
        return card_state.pending;
    case 4:
        return card_state.elapsed;
    case 5:
        return host_dt;
    case 6:
        return card_changes;
    case 7:
        return card_result.relationship_applied;
    default:
        return 0;
    }
}

void gallery_time(double seconds, float dt, int reduced) {
    host_seconds = seconds;
    host_dt = isfinite(dt) && dt > 0 ? fminf(dt, .1f) : 1.0f / 60;
    /* Keep elapsed sleep on Core's clock when waking to update a timed visual. */
    host_frame_dt =
        cui_get_redraw_schedule(ui).delay_seconds > 0 && isfinite(dt) && dt >= 0 ? dt : host_dt;
    reduced_motion = reduced != 0;
}

int gallery_keyboard_trapped(void) {
    return cui_core_keyboard_trapped(ui);
}

int gallery_modal(void) {
    if (dialog_surface.overlay.open || nested_surface.overlay.open || card_dialog.overlay.open ||
        alert_dialog_surface.overlay.open ||
        (root_dialog_surface.overlay.open && root_dialog_surface.overlay.modal) ||
        (sheet_surface.overlay.open && sheet_surface.overlay.modal))
        return 1;
    return (previous_story == 42 && color_popup.overlay.open) ||
           (select_popup.overlay.open && select_popup.overlay.modal) || menu_popup.overlay.open ||
           combo_popup.overlay.open || trap.open || date_picker.overlay.open ||
           date_range_picker.overlay.open || date_actions.picker.overlay.open ||
           date_time_picker.actions.picker.overlay.open || menu_tree.overlay.open ||
           context_menu.overlay.open;
}

int gallery_clipboard_request(void) {
    bool request = clipboard_read_requested;
    clipboard_read_requested = false;
    return request;
}
int gallery_clipboard_complete(uint64_t ticket, int copied) {
    return previous_story == 39 && cui_clipboard_complete(&clipboard_button, ticket, copied != 0);
}
void gallery_clipboard_result(int okay, const char *text, size_t length) {
    if (!okay) {
        snprintf(clipboard_status, sizeof(clipboard_status),
                 "Clipboard access denied or unavailable.");
        return;
    }
    if (length > sizeof(clipboard_status) - 1) {
        length = sizeof(clipboard_status) - 1;
        while (length && ((unsigned char)text[length] & 0xc0) == 0x80)
            length--;
    }
    memcpy(clipboard_status, text, length);
    clipboard_status[length] = 0;
}

void gallery_density(int compact) {
    compact_density = compact != 0;
}

void gallery_list_bounded(int enabled) {
    list_bounded = enabled != 0;
}

void gallery_choice_typography(int enabled) {
    choice_typography = enabled != 0;
}

void gallery_combobox_dialog(int enabled) {
    const bool next = enabled != 0;
    if (combo_in_dialog == next)
        return;
    cui_overlay_close(ui, &combo_popup.overlay);
    if (combo_in_dialog)
        cui_surface_close(ui, &dialog_surface, CUI_SURFACE_CANCELLED);
    combo_in_dialog = next;
}

void gallery_select_dialog(int enabled) {
    const bool next = enabled != 0;
    if (select_in_dialog == next)
        return;
    cui_overlay_close(ui, &select_popup.overlay);
    if (select_in_dialog)
        cui_surface_close(ui, &dialog_surface, CUI_SURFACE_CANCELLED);
    select_in_dialog = next;
    select_popup.overlay.modal = !next;
}

void gallery_selection_mode(int multiple) {
    if (multiple_mode != (multiple != 0)) {
        cui_overlay_close(ui, &select_popup.overlay);
        cui_overlay_close(ui, &combo_popup.overlay);
    }
    multiple_mode = multiple != 0;
}

uint64_t gallery_semantic_id(unsigned i) {
    return i < semantic_count ? semantics[i].id : 0;
}
uint64_t gallery_semantic_parent(unsigned i) {
    return i < semantic_count ? cui_semantic_parent(ui, semantics[i].id) : 0;
}
uint64_t gallery_semantic_controls(unsigned i) {
    return i < semantic_count ? semantics[i].details.controls : 0;
}
uint64_t gallery_semantic_labelled_by(unsigned i) {
    return i < semantic_count ? semantics[i].details.labelled_by : 0;
}
uint64_t gallery_semantic_active_option(unsigned i) {
    return cui_semantic_active_option_v1(ui, i);
}

static void gallery_progress_content(cui_context *ui, void *user) {
    float value = *(float *)user;
    char text[16];
    snprintf(text, sizeof text, "%.0f%%", (double)value);
    float font = 14;
    cui_design_metrics metrics;
    if (design_size && cui_design_measure(design_size, current_theme.font_size / 16, &metrics))
        font = metrics.font_size;
    cui_text_with_line_height(ui, cui_string(text), font, current_theme.text, font);
}
void gallery_progress_shape(int shape) {
    progress_shape = shape >= 0 && shape <= 2 ? shape : 0;
}
void gallery_progress_mode(int mode) {
    progress_indeterminate = mode != 0;
}
void gallery_shimmer_mode(int mode) {
    if (mode != shimmer_mode) {
        shimmer_mode = mode;
        shimmer_started = host_seconds;
    }
}
float gallery_shimmer_phase(void) {
    return shimmer_state.last_phase;
}

void gallery_tabs_options(int mode, int size, int variant, int manual, int reorder,
                          int typography) {
    if (mode != tabs_mode || size != tabs_size || variant != tabs_variant ||
        (reorder != 0) != tabs_reorder)
        tabs_drag = (cui_tab_drag_state){0};
    if (mode != tabs_mode) {
        tabs_mode = mode;
        memset(&tabs_scroll, 0, sizeof(tabs_scroll));
        selected_tab = 0;
        cui_overlay_close(ui, &tabs_overflow.menu.overlay);
    }
    tabs_size = size;
    tabs_variant = variant;
    tabs_manual = manual != 0;
    tabs_reorder = reorder != 0;
    tabs_typography = typography != 0;
}
float gallery_tabs_scroll(unsigned field) {
    switch (field) {
    case 0:
        return tabs_scroll.offset;
    case 1:
        return tabs_scroll.maximum;
    case 2:
        return tabs_scroll.viewport.x;
    case 3:
        return tabs_scroll.viewport.y;
    case 4:
        return tabs_scroll.viewport.w;
    case 5:
        return tabs_scroll.viewport.h;
    default:
        return 0;
    }
}

void gallery_dropdown_metadata_options(int names, int order, int skip, int toggle) {
    dropdown_names = names >= 0 && names <= 2 ? names : 0;
    dropdown_order = order >= 0 && order <= 2 ? order : 0;
    dropdown_skip = skip >= 0 && skip <= 2 ? skip : 0;
    dropdown_toggle = toggle >= 0 && toggle <= 2 ? toggle : 0;
}

void gallery_dropdown_style_options(int policy, int shadow) {
    dropdown_paint = policy == 0 ? 0 : 1;
    dropdown_shadow = shadow != 0;
}

void gallery_dropdown_options(int variant, int size, int halves, int action, int anchor,
                              int outline, int selected) {
    dropdown_variant = variant;
    dropdown_size = size;
    dropdown_halves = halves;
    dropdown_action = action;
    dropdown_anchor = anchor;
    dropdown_outline = outline != 0;
    dropdown_selected = selected != 0;
}

void gallery_avatar_options(int source, int palette, int hue, int placeholder, float rem) {
    avatar_source = source >= 0 && source <= 2 ? source : 1;
    avatar_palette = palette != 0;
    avatar_hue = hue >= 0 && hue < 12 ? hue : -1;
    avatar_placeholder = placeholder >= 0 && placeholder <= 2 ? placeholder : 0;
    avatar_rem = isfinite(rem) && rem > 0 && rem <= 512 ? rem : 16;
}
float gallery_avatar_metric(int size, float rem, int field) {
    cui_avatar_metrics metrics;
    if (!cui_avatar_measure((cui_design_size)size, rem, &metrics))
        return field ? 48 * .38f : 48;
    return field ? metrics.font_size : metrics.diameter;
}
void gallery_message_options(int alignment, int variant, int inset, int avatar, int scrollbar,
                             int large_type) {
    message_alignment = alignment;
    message_variant = variant;
    message_inset = inset;
    message_avatar = avatar != 0;
    message_scrollbar = scrollbar != 0;
    message_large_type = large_type != 0;
}
unsigned gallery_message_actions(void) {
    return message_actions;
}
int gallery_checkbox_state(int state) {
    if (state >= CUI_CHECK_UNCHECKED && state <= CUI_CHECK_MIXED)
        check_state = (cui_check_state)state;
    return check_state;
}
void gallery_pagination_options(unsigned mode, unsigned visible_pages, bool french,
                                float custom_size) {
    pagination_mode = mode <= 3 ? mode : 0;
    pagination_visible_pages = visible_pages;
    pagination_french = french;
    pagination_custom_size = isfinite(custom_size) &&
                                     custom_size >= CUI_PAGINATION_MIN_CUSTOM_SIZE &&
                                     custom_size <= CUI_PAGINATION_MAX_CUSTOM_SIZE
                                 ? custom_size
                                 : 0;
}
void gallery_design_options(int size, int radius, float spacing) {
    design_size = size >= CUI_DESIGN_INHERIT && size <= CUI_DESIGN_9XL ? (cui_design_size)size
                                                                       : CUI_DESIGN_INHERIT;
    design_radius = radius >= CUI_RADIUS_NONE && radius <= CUI_RADIUS_FULL ? radius : -1;
    design_spacing = isfinite(spacing) && spacing >= 0 && spacing <= 16 ? spacing : -1;
}
void gallery_control_options(int size, int required, int invalid, int skip_tab, int label_left,
                             int custom_color, int variant, int segmented, int multiple,
                             int shadows, int radio_tab_order, int radio_cards, int standalone,
                             int accept_requests) {
    control_size =
        size >= CUI_CONTROL_MEDIUM && size <= CUI_CONTROL_XSMALL ? size : CUI_CONTROL_MEDIUM;
    control_surface_shadows = shadows != 0;
    control_shadow_rejections = 0;
    choice_required = required;
    choice_invalid = invalid;
    choice_skip_tab = skip_tab;
    radio_standalone = standalone != 0;
    radio_accept = accept_requests != 0;
    radio_custom_order = radio_tab_order != 0;
    radio_styled_cards = radio_cards != 0;
    switch_label_left = label_left;
    switch_custom_color = custom_color;
    toggle_variant = variant;
    toggle_segmented = segmented;
    if (toggle_selection_mode && !multiple) {
        bool selected = false;
        for (size_t i = 0; i < 3; i++) {
            bool retain = toggle_group_values[i] && !selected;
            toggle_group_values[i] = retain;
            selected |= retain;
        }
    }
    toggle_selection_mode = multiple;
}
double gallery_control_stats(unsigned field) {
    switch (field) {
    case 0:
        return gallery_switch_state.position;
    case 1:
        return gallery_switch_state.target;
    case 2:
        return gallery_switch_state.next_wake_seconds;
    case 3:
        return toggle_group_changes;
    case 4:
        return toggle_group_values[0];
    case 5:
        return toggle_group_values[1];
    case 6:
        return toggle_group_values[2];
    case 7:
        return date_actions_enabled;
    case 8:
        return date_actions_clear;
    case 9:
        return date_time_enabled;
    case 10:
        return date_time_seconds;
    case 11:
        return date_time_twelve;
    case 12:
        return date_time_value.time.hour * 10000 + date_time_value.time.minute * 100 +
               date_time_value.time.second;
    case 13:
        return date_time_clear;
    case 14:
        return control_shadow_rejections;
    case 15:
        return slider;
    case 16:
        return time_value.hour * 10000 + time_value.minute * 100 + time_value.second;
    case 17:
        return time_field_changes;
    case 18:
        return time_field_result.validation;
    case 19:
        return time_field_result.status;
    case 20:
        return time_field_result.rejected_count;
    case 21:
        return time_field_state.segment;
    case 22:
        return time_field_state.digit_count;
    case 23:
        return time_field_state.pending_length;
    case 24:
        return date_entry_enabled;
    case 25:
        return date_range_enabled;
    case 26:
        return gallery_date_number(date_range_selection.start);
    case 27:
        return gallery_date_number(date_range_selection.end);
    default:
        return 0;
    }
}
void gallery_image_options(int mode, int fit, int grayscale, int half_opacity) {
    image_mode = mode;
    image_fit = fit;
    image_grayscale = grayscale;
    image_half_opacity = half_opacity;
}
double gallery_image_stats(unsigned field) {
    switch (field) {
    case 0:
        return image_result.valid;
    case 1:
        return image_result.status;
    case 2:
        return image_result.loading_visible;
    case 3:
        return image_state.frame;
    case 4:
        return image_result.next_wake_seconds;
    default:
        return 0;
    }
}
void gallery_attachment_options(int status, int vertical, int composed) {
    attachment_status = status;
    attachment_vertical = vertical;
    attachment_composed = composed;
}
double gallery_attachment_stats(unsigned field) {
    switch (field) {
    case 0:
        return attachment_clicks;
    case 1:
        return attachment_removes;
    case 2:
        return attachment_retries;
    case 3:
        return attachment_actions;
    case 4:
        return attachment_removed_mask;
    case 5:
        return attachment_group_result.maximum;
    case 6:
        return attachment_group_state.scroll.x;
    case 7:
        return attachment_group_result.leading_opacity;
    case 8:
        return attachment_group_result.trailing_opacity;
    case 9:
        return attachment_status;
    default:
        return 0;
    }
}
double gallery_conversation(unsigned field) {
    switch (field) {
    case 0:
        return conversation_count;
    case 1:
        return conversation_result.view.scroll;
    case 2:
        return conversation_result.view.total;
    case 3:
        return conversation_result.view.following_tail;
    case 4:
        return conversation_result.view.scrolled_up;
    case 5:
        return conversation_result.jump_opacity;
    case 6:
        return conversation_result.fade_opacity;
    case 7:
        return conversation_rendered;
    default:
        return 0;
    }
}

/* Host wheel claim is Plot-only. Core performs the authoritative hit/consumption
 * during dispatch; the browser preflight follows the topmost semantic surface. */
void gallery_plot_wheel(float x, float y, float delta) {
    if (ui)
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                        .x = x,
                                        .y = y,
                                        .dy = -delta,
                                        .scroll_precise = true,
                                        .modifiers = CUI_MOD_CTRL});
}
double gallery_plot_domain(int axis, int end) {
    const cui_plot_scale *s = axis ? &plot_viewport.y : &plot_viewport.x;
    return end ? s->domain_max : s->domain_min;
}
