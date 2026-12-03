/* SPDX-License-Identifier: MIT */
import {buttonShadowHelper, buttonShadowStyles} from './cui_control_shadow_usage.js';

const sizes = ['CUI_DESIGN_INHERIT', 'CUI_DESIGN_XS', 'CUI_DESIGN_SM',
 'CUI_DESIGN_BASE', 'CUI_DESIGN_MD', 'CUI_DESIGN_LG', 'CUI_DESIGN_XL',
 'CUI_DESIGN_2XL', 'CUI_DESIGN_3XL', 'CUI_DESIGN_4XL', 'CUI_DESIGN_5XL',
 'CUI_DESIGN_6XL', 'CUI_DESIGN_7XL', 'CUI_DESIGN_8XL', 'CUI_DESIGN_9XL'];

export function toggleGradientUsage(designScale=0,controlSize=0,outline=false,segmented=false,multiple=false,disabled=false){
 const controls=['CUI_CONTROL_MEDIUM','CUI_CONTROL_SMALL','CUI_CONTROL_LARGE','CUI_CONTROL_XSMALL'];
 const selection=multiple?'':`    for (size_t i = 0; i < count; ++i)
        if (requested[i] && !values[i]) {
            for (size_t j = 0; j < count; ++j)
                values[j] = i == j;
            return;
        }
    if (!requested[0] && !requested[1] && !requested[2])
        return;
`;
 return `#include <cui/cui_components.h>

/* Store pinned and the three format values in the application.
 * Call from a frame with Draw V2 backgrounds enabled. */
static void select_formats(void *user, const bool *requested, size_t count) {
    bool *values = user;
    if (count != 3)
        return;
${selection}    for (size_t i = 0; i < count; ++i)
        values[i] = requested[i];
}

void draw_format_controls(cui_context *ui, const cui_theme *theme,
                          bool *pinned, bool values[3]) {
    const cui_color text = theme->accent_foreground;
    const bool light_text = (unsigned)text.r + text.g + text.b > 384;
    const cui_background_color start = light_text ? (cui_background_color){.14f, .21f, .55f, 1}
                                                  : (cui_background_color){.60f, .87f, .97f, 1};
    const cui_background_color end = light_text ? (cui_background_color){.44f, .14f, .44f, 1}
                                                : (cui_background_color){.91f, .69f, .96f, 1};
    cui_background highlight;
    if (!cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
             (cui_background_stop){start, 0}, (cui_background_stop){end, 1}, &highlight))
        return;
    const cui_state_backgrounds palette = {.selected = &highlight};
    const cui_toggle_options toggle = {.variant = CUI_TOGGLE_${outline?'OUTLINE':'GHOST'},
        .size = ${controls[controlSize] || controls[0]}, .design_size = ${sizes[designScale] || sizes[0]},
        .focus_ring = true, .disabled = ${disabled}};
    cui_toggle_ex_v2(ui, cui_id_from(ui, "pin"), theme, cui_string("Pin this item"),
                    pinned, NULL, toggle, palette, NULL);
    const cui_toggle_item items[] = {
        {.id = cui_id_from(ui, "bold"), .label = {"Bold", 4}, .options = {.focus_ring = true}},
        {.id = cui_id_from(ui, "italic"), .label = {"Italic", 6}, .options = {.focus_ring = true}},
        {.id = cui_id_from(ui, "underline"), .label = {"Underline", 9}, .options = {.focus_ring = true}},
    };
    bool requested[3];
    cui_toggle_group_ex_v2(ui, cui_id_from(ui, "format"), theme, items, values, 3,
        (cui_toggle_group_style_options){.variant = toggle.variant, .size = toggle.size,
            .design_size = toggle.design_size, .disabled = toggle.disabled, .segmented = ${segmented},
            .accessibility_label = {"Formatting options", 18}, .on_change = select_formats,
            .change_user = values, .requested_values = requested, .requested_capacity = 3},
        palette, NULL);
}`;
}

export function progressGradientUsage(designScale=0,controlSize=0,indeterminate=false){
 const controlSizes=['CUI_CONTROL_MEDIUM','CUI_CONTROL_SMALL','CUI_CONTROL_LARGE','CUI_CONTROL_XSMALL'];
 return `#include <cui/cui_components.h>

/* Call inside a frame that enables Draw V2 backgrounds. Keep motion across
 * calls and use the host clock in seconds. The result describes this draw. */
cui_progress_result paint_download(cui_context *ui, const cui_theme *theme,
    cui_progress_motion *motion, float fraction, float width, double seconds) {
    cui_background track, fill;
    if (!cui_background_make_solid((cui_background_color){.12f, .15f, .25f, 1}, &track) ||
        !cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{.03f, .58f, .77f, 1}, 0},
            (cui_background_stop){{.64f, .12f, .82f, 1}, 1}, &fill))
        return (cui_progress_result){0};
    cui_progress_options progress = cui_progress_defaults();
    progress.now_seconds = seconds;
    progress.motion = motion;
    progress.indeterminate = ${indeterminate};
    progress.size = ${controlSizes[controlSize] || controlSizes[0]};
    progress.design_size = ${sizes[designScale] || sizes[0]};
    return cui_progress_ex_v2(ui, cui_id_from(ui, "download"), theme, fraction, width,
        progress, (cui_progress_backgrounds){.track = &track, .fill = &fill});
}`;
}

export function sheetUsage(edge=0,appearance=0,inset=false,input=0,header=false,largeType=false){
 const nonmodal=Boolean(input), trapped=input===2;
 const edges=['CUI_SHEET_LEFT','CUI_SHEET_RIGHT','CUI_SHEET_TOP','CUI_SHEET_BOTTOM'];
 const style=appearance===1?`{
    .fields = CUI_SHEET_STYLE_BACKGROUND_V1 | CUI_SHEET_STYLE_FOREGROUND_V1 |
              CUI_SHEET_STYLE_BORDER_V1 | CUI_SHEET_STYLE_BORDER_WIDTH_V1 |
              CUI_SHEET_STYLE_RADIUS_V1 | CUI_SHEET_STYLE_PADDING_V1 |
              CUI_SHEET_STYLE_GAP_V1 | CUI_SHEET_STYLE_BACKDROP_V1,
    .background = theme.accent, .foreground = theme.accent_foreground,
    .border = theme.primary, .backdrop = {16, 27, 46, 120},
    .border_width = 2, .radius = 18, .padding = 24, .gap = 14,
}`:appearance===2?'{.fields = CUI_SHEET_STYLE_BACKDROP_V1}':'{0}';
 const sheetArg=header?'sheet':'&sheet';
 const overlay=header?'sheet->overlay':'sheet.overlay';
 const shadow=appearance===1?`    (void)cui_element_set_shadow_preset(ui, ${overlay}.id, CUI_SHADOW_XL,
                                        (cui_corner_radii){18, 18, 18, 18});
`:'';
 const insets=inset?'    .insets = {.top = 48, .right = 12, .left = 12},\n':'';
 const begin=trapped?'cui_sheet_begin_composed_v2'
                  :header?'cui_sheet_begin_composed_v1'
                  :nonmodal?'cui_sheet_present_nonmodal_v1':'cui_sheet_present_v1';
 const headerFields=header?', .header = settings_header, .header_user = preferences':'';
 const composition=trapped?`cui_sheet_composition_v2 composition = {
    .presentation = presentation${headerFields}, .input = CUI_SHEET_INPUT_TRAPPED_FOCUS_V1,
};
`:header?`cui_sheet_composition_v1 composition = {
    .presentation = presentation${headerFields},
    .nonmodal = ${nonmodal},
};
`:'';
 const draft=header?'&preferences->draft':'&updates';
 const save=header?'        preferences->saved = preferences->draft;\n':'';
 const background=nonmodal?`static bool show_project_ids;
cui_checkbox(ui, cui_id_from(ui, "show-project-ids"), &theme,
             cui_string("Show project IDs"), &show_project_ids, false);
cui_label(ui, &theme, cui_string(show_project_ids ? "PRJ-104 · Northstar" : "Northstar"));
`:'';
 const open=header?`    preferences->draft = preferences->saved;
`:'';
 const type=largeType?`cui_begin_box(ui, 0, (cui_box){0});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_FAMILY |
              CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .font_size = 20, .line_height = 29,
    .style = {.family = 2}, /* Use a family registered with your host. */
});
`:'';
 const description=largeType?'Review notification channels.':'Review view preferences.';
 const example=`/* Retain and initialize the Sheet (CUI_SURFACE_SHEET) before the first frame. */
cui_id trigger = cui_id_from(ui, "open-settings");
if (cui_button(ui, trigger, &theme, cui_string("Open settings sheet"), false) &&
    !${overlay}.open) {
${open}    cui_surface_open(ui, ${sheetArg}, trigger);
}
${background}cui_surface_options options = {
    .viewport = {0, 0, width, height}, .edge = ${edges[edge] || edges[0]},
    .width = 320, .height = 260, .sheet_animation_seconds = .22f,
    .reduced_motion = reduced_motion,
};
cui_sheet_style_v1 style = ${style};
cui_sheet_presentation_v1 presentation = {
    .style = style,
${insets}};
${composition}${type}if (${begin}(ui, &theme, ${sheetArg}, cui_string("Workspace settings"),
              cui_string("${description}"), options, ${header||trapped?'composition':'presentation'})) {
${shadow}    cui_checkbox(ui, cui_id_from(ui, "updates"), &theme,
                 cui_string("Automatic updates"), ${draft}, false);
    cui_surface_footer_begin(ui, &theme);
    if (cui_button(ui, cui_id_from(ui, "apply"), &theme,
                   cui_string("Apply changes"), false)) {
${save}        cui_surface_close(ui, ${sheetArg}, CUI_SURFACE_ACCEPTED);
    }
    cui_surface_end(ui);
}${largeType?'\ncui_end_box(ui);':''}`;
 if(!header)return example;
 return `#include "cui/cui_components.h"

typedef struct {
    bool saved, draft;
} settings_preferences;

static void settings_header(cui_context *ui, const cui_theme *theme, void *user) {
    settings_preferences *preferences = user;
    cui_begin_box(ui, 0, (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = 8});
    cui_label(ui, theme, cui_string("Preferences"));
    if (cui_button_ex(ui, cui_id_from(ui, "reset"), theme, cui_string("Reset"),
                      (cui_button_options){.size = CUI_CONTROL_SMALL, .variant = CUI_BUTTON_GHOST}))
        preferences->draft = preferences->saved;
    cui_end_box(ui);
}

void draw_settings(cui_context *ui, cui_theme theme, cui_surface_state *sheet,
                   settings_preferences *preferences, float width, float height,
                   bool reduced_motion) {
${example.split('\n').map(line=>line?'    '+line:line).join('\n')}
}`;
}

export function disclosureScopedUsage(accordion,designScale=0){
 const presentation=`(cui_disclosure_presentation){
        .width = -1, .design_size = ${sizes[designScale]}${accordion?', .joined = true':''},
    }`;
 const submit=accordion?`cui_accordion_present(ui, id, &theme, items, 3, expanded,
    (cui_accordion_options){.collapsible = true, .bordered = true},
    ${presentation}, draw_panel, user, (cui_disclosure_handler){0});`
  :`cui_collapsible_present(ui, id, &theme, label, &open,
    (cui_collapsible_options){0}, ${presentation},
    draw_panel, user, (cui_disclosure_handler){0});`;
 return `/* Use a family ID registered by your text provider. */
cui_begin_box(ui, 0, (cui_box){.width = -1});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
              CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
    .line_height = 38,
});
${submit}
cui_end_box(ui);`;
}

export function disclosureHeadingUsage(accordion,interactive=false){
 const separator=accordion?(`cui_disclosure_separator_style divider = {
    .thickness = 2, .inset_left = 12, .inset_right = 12,
    .color = theme.border,
};
`):'';
 const functionSuffix=interactive?'_with_title_states':'';
 const titleArgument=interactive?' &title_states,':'';
 const styles=interactive?`cui_typography_token hover_title = title;
hover_title.style.weight = CUI_TEXT_WEIGHT_SEMIBOLD;
cui_typography_token pressed_title = hover_title;
pressed_title.style.italic = true;
cui_disclosure_title_interactions title_states = {
    .trigger = {
        .hovered = {.typography = &hover_title},
        .focus_visible = {.typography = &open_title, .custom_color = true,
                          .color = theme.accent},
        .pressed = {.typography = &pressed_title, .custom_color = true,
                    .color = theme.accent},
    },
};
`:'';
 const call=accordion?(`cui_accordion_present${functionSuffix}(ui, id, &theme, items, 3, expanded,
    (cui_accordion_options){.collapsible = true, .bordered = true},
    presentation,${titleArgument} draw_panel, user, (cui_disclosure_handler){0});`):(`cui_collapsible_present${functionSuffix}(ui, id, &theme, label, &open,
    (cui_collapsible_options){0}, presentation,${titleArgument} draw_panel, user,
    (cui_disclosure_handler){0});`);
 return `cui_typography_token title = {.size = 16, .line_height = 22, .wrap = true};
cui_typography_token open_title = title;
open_title.style.weight = CUI_TEXT_WEIGHT_BOLD;
${separator}cui_disclosure_appearance appearance = {
    .trigger = {
        .normal = {.typography = &title},
        .expanded = {.typography = &open_title, .custom_color = true,
                     .color = theme.accent},
    },${accordion?'\n    .separator = &divider,':''}
};
cui_disclosure_presentation presentation = {
    .width = -1, ${accordion?'.joined = true, ':''}.appearance = &appearance,
};
${styles}${call}`;
}

export function paginationUsage(size, disabled = false, mode = 0, visiblePages = 5, french = false, customSize = 0) {
 const custom = customSize ? `,\n                                 .custom_size = ${Number.isInteger(customSize) ? customSize.toFixed(1) : customSize}f` : '';
 const numbered = mode === 1 || mode === 3;
 const arrows = mode === 2 || mode === 3;
 const layout = mode === 2 ? '.icon_only = true' :
                numbered ? `.visible_pages = ${visiblePages}, .ellipsis_viewport = viewport` : '.compact = true';
 const navigation = mode === 3 ? ',\n                                 .navigation = CUI_PAGINATION_NAV_CHEVRONS' : '';
 const tooltip = arrows ? ',\n                                 .tooltip_viewport = viewport' : '';
 const labels = french ? `static const cui_pagination_labels labels = {
    .group = CUI_STR("Pages de résultats"),
    .first = CUI_STR("Première"), .previous = CUI_STR("Précédente"),
    .next = CUI_STR("Suivante"), .last = CUI_STR("Dernière"),
    .earlier_pages = CUI_STR("Pages précédentes"), .later_pages = CUI_STR("Pages suivantes"),
};

` : '';
 return `#include <cui/cui_numeric.h>

${labels}/* The application retains page and supplies the layout's current content width. */
bool draw_results_pages(cui_context *ui, cui_id id, const cui_theme *theme,
                        size_t *page, size_t total_pages, float content_width${numbered || arrows ? ', cui_rect viewport' : ''}) {
    return cui_pagination_ex(ui, id, theme, page, total_pages,
        (cui_pagination_options){${layout}, .disabled = ${disabled},
                                 .design_size = ${sizes[size] || 'CUI_DESIGN_BASE'},
                                 .available_width = content_width${custom}${navigation}${tooltip}${french ? ',\n                                 .labels = &labels' : ''}});
}`;
}

export function ratingUsage(size, disabled = false, hearts = false, half = false, preview = true) {
 const path = "M12 21 Q2 15 2 8 Q2 3 7 3 Q10 3 12 6 Q14 3 17 3 Q22 3 22 8 Q22 15 12 21 Z";
 const svg = "<svg width='24' height='24' xmlns='http://www.w3.org/2000/svg'>";
 const shapes = hearts ? `/* Start with two zeroed icon states. Call once before drawing. */
bool prepare_heart_rating(cui_icon_state *outline, cui_icon_state *fill) {
    return cui_icon_set_data(outline, cui_string(
        "${svg}"
        "<path d='${path}' fill='none' stroke='white' stroke-width='1.6'/></svg>")) &&
           cui_icon_set_data(fill, cui_string(
        "${svg}"
        "<path d='${path}' fill='white'/></svg>"));
}
/* Destroy both states with cui_icon_state_destroy after their last draw is rendered. */

` : '';
 return `#include <cui/cui_numeric.h>

${shapes}/* The application retains the rating and calls this inside each frame. */
bool draw_rating(cui_context *ui, cui_id id, const cui_theme *theme, float *rating,
                 float content_width${hearts?', cui_icon_state *outline, cui_icon_state *fill':''}) {
    return cui_rating_present(ui, id, theme, cui_string("Rate your experience"), rating,
        (cui_rating_options){.maximum = 5, .half_steps = ${half}, .disabled = ${disabled},
                             .width = content_width},
        (cui_rating_presentation){.design_size = ${sizes[size] || 'CUI_DESIGN_BASE'},
            .selection = CUI_RATING_STEP_DOWN_FILLED, .hover_preview = ${preview}${hearts?`,
            .outline_icon = outline, .fill_icon = fill,
            .custom_fill = true, .fill = {190, 49, 85, 255}`:''}});
}`;
}

export function colorPickerPopupUsage(designSize = 'CUI_DESIGN_BASE'){
 return `#include "cui/cui_color_picker_popup.h"

/* Keep this address stable for the life of the UI. */
cui_color_picker_popup_state accent;

bool init_accent(void) {
    return cui_color_hsla_entry_init(&accent.entry, (cui_color_hsla_value){0})
        == CUI_COLOR_HSLA_ENTRY_OK;
}

cui_color_picker_popup_result draw_accent(cui_context *ui, const cui_theme *theme,
                                         cui_rect viewport, bool disabled) {
    return cui_color_picker_popup(ui, cui_id_from(ui, "accent-picker"), theme,
        cui_string("Accent color"), &accent,
        (cui_color_picker_popup_options){.viewport = viewport, .width = 240,
            .placeholder = cui_string("Choose an accent"), .hsla_tab = true,
            .disabled = disabled, .design_size = ${designSize}},
        (cui_color_picker_popup_handler){0});
}

/* Call after consuming the last draw list. */
void destroy_accent(void) {
    cui_color_hsla_entry_destroy(&accent.entry);
}`;
}

export function timeFieldUsage(size, ordered = false) {
 if(ordered)return `#include <cui/cui_components.h>
#include <cui/cui_time_field_v1.h>

typedef struct {
    cui_time_field_options_v1 options;
    cui_time_field_state_v1 start_state, end_state;
    cui_time start, end;
    bool saved;
} schedule_example;

static bool schedule_init(schedule_example *schedule) {
    schedule->start = (cui_time){9, 30, 0};
    schedule->end = (cui_time){10, 45, 0};
    schedule->saved = false;
    if (cui_time_field_options_init_v1(&schedule->options) != CUI_TIME_TEXT_OK)
        return false;
    schedule->options.flags |= CUI_TIME_FIELD_IME_V1;
    return cui_time_field_state_init_v1(&schedule->start_state, schedule->start,
                                        &schedule->options) == CUI_TIME_TEXT_OK &&
           cui_time_field_state_init_v1(&schedule->end_state, schedule->end,
                                        &schedule->options) == CUI_TIME_TEXT_OK;
}

/* Queue host input first. Draw the returned list with the host renderer. */
static cui_draw_list schedule_frame(cui_context *ui, const cui_theme *theme,
        float width, float height, float dt, schedule_example *schedule) {
    cui_time_field_frame_entry_v1 fields[] = {
        {1, &schedule->start_state, &schedule->start, &schedule->options},
        {2, &schedule->end_state, &schedule->end, &schedule->options},
    };
    if (cui_begin_time_field_frame_v1(ui, width, height, dt, fields, 2) != CUI_TIME_TEXT_OK)
        return (cui_draw_list){0};
    cui_begin_box(ui, 4, (cui_box){.padding = 16, .gap = 8});
    cui_time_field_result_v1 start =
        cui_time_field_from_frame_v1(ui, 1, theme, cui_string("Start time"),
        ${sizes[size] || "CUI_DESIGN_BASE"}, (cui_time_handler){0});
    cui_time_field_result_v1 end =
        cui_time_field_from_frame_v1(ui, 2, theme, cui_string("End time"),
        ${sizes[size] || "CUI_DESIGN_BASE"}, (cui_time_handler){0});
    if (start.changed || end.changed)
        schedule->saved = false;
    if (cui_button(ui, 3, theme, cui_string("Save schedule"), false))
        schedule->saved = true;
    if (schedule->saved)
        cui_label(ui, theme, cui_string("Schedule saved."));
    cui_end_box(ui);
    return cui_end_frame(ui);
}`;
 return `#include <cui/cui_time_field_v1.h>

/* Call init once per field. Keep the options, state and time between frames. */
typedef struct {
    cui_time_field_options_v1 options;
    cui_time_field_state_v1 state;
    cui_time value;
} time_field_example;

static bool time_field_init(time_field_example *field) {
    field->value = (cui_time){9, 30, 0};
    if (cui_time_field_options_init_v1(&field->options) != CUI_TIME_TEXT_OK)
        return false;
    field->options.flags = CUI_TIME_FIELD_IME_V1;
    return cui_time_field_state_init_v1(&field->state, field->value,
                                      &field->options) == CUI_TIME_TEXT_OK;
}

static cui_time_field_result_v1 time_field_draw(cui_context *ui, cui_id id,
        const cui_theme *theme, time_field_example *field) {
    return cui_time_field_with_size_v1(ui, id, theme, cui_string("Time"),
        &field->state, &field->value, &field->options,
        ${sizes[size] || "CUI_DESIGN_BASE"}, (cui_time_handler){0});
}`;
}

export const composedDataTableUsage = `#include <cui/cui_table.h>

/* Call after binding the columns. The model copies the four edges. */
bool style_file_column(cui_table_model *model, cui_id name_column) {
    const cui_border_edges padding = {.left = 16, .right = 8, .top = 2, .bottom = 6};
    return cui_table_set_column_padding(model, name_column, &padding);
}

/* Submit as usual. The Name padding follows its key through a column move. */
cui_table_result draw_files(cui_context *ui, cui_id id, const cui_theme *theme,
    cui_table_model *model, cui_table_state *state, cui_table_options options) {
    return cui_data_table(ui, id, theme, model, state, options, NULL, NULL, NULL);
}`;

export const summaryDataTableUsage = `#include <cui/cui_table.h>
#include <stdio.h>

/* The footer stays visible when the body scrolls. Its label names the
 * read-only summary in the accessibility tree. */
cui_table_result draw_file_summary(cui_context *ui, cui_id id, const cui_theme *theme,
    cui_table_model *model, cui_table_state *state, cui_table_options options) {
    char summary[64];
    snprintf(summary, sizeof summary, "%zu files in this workspace", cui_table_rows(model));
    const cui_data_table_parts_v1 presentation = {
        .custom_header_background = true,
        .header_background = theme->muted_background,
        .footer_height = 36,
        .footer_label = cui_string(summary),
    };
    return cui_data_table_with_parts_v1(ui, id, theme, model, state, options,
        &presentation, NULL, NULL, NULL);
}`;

export const liveDataTableUsage = `#include <cui/cui_table.h>

/* On the UI thread, before drawing. Keep the new rows and columns alive
 * while the model borrows them. Capture before editing the current rows. */
cui_table_error update_live_data_table(cui_table_model *model, cui_table_state *state,
    cui_table_options options, const cui_table_row *rows, size_t count,
    cui_table_column *columns, size_t column_count) {
    cui_table_row_anchor anchor = cui_table_capture_row_anchor(model, state->scroll_y, options);
    cui_table_error result = cui_table_bind(model, rows, count, columns, column_count);
    if (result == CUI_TABLE_OK)
        state->scroll_y = cui_table_restore_row_anchor(model, anchor, options);
    return result;
}

/* Inside a frame, with the same stable table ID and options across updates. */
cui_table_result draw_live_data_table(cui_context *ui, cui_id id, const cui_theme *theme,
    cui_table_model *model, cui_table_state *state, cui_table_options options) {
    return cui_data_table(ui, id, theme, model, state, options, NULL, NULL, NULL);
}`;

export const pagedDataTableUsage = `#include <cui/cui_table_events.h>

typedef struct {
    bool pending;
    cui_table_load_more_request next;
} paging_state;

/* Copy the request and return promptly. Start the worker from the app loop. */
static void queue_page(void *user, const cui_table_load_more_request *request) {
    paging_state *paging = user;
    if (!paging->pending) {
        paging->next = *request;
        paging->pending = true;
    }
}

cui_table_event_result_v2 draw_paged_data_table(cui_context *ui, cui_id id,
    const cui_theme *theme, cui_table_model *model, cui_table_state *state,
    cui_table_options options, bool more_rows, paging_state *paging) {
    options.load_more = more_rows && !options.disabled;
    options.load_more_threshold = 2;
    return cui_data_table_events_v2(ui, id, theme, model, state, options,
        NULL, NULL, NULL, NULL, (cui_table_event_handler_v2){
            .interactions.user = paging, .on_load_more = queue_page});
}

/* Apply a current request on the UI thread before drawing. Pass the complete
 * retained row snapshot in display order, including the newly arrived page.
 * Keep prior rows alive until bind succeeds. Use effective scrollbar options. */
cui_table_error apply_data_table_page(cui_table_model *model, cui_table_state *state,
    cui_table_options options, const cui_table_row *rows, size_t count,
    cui_table_column *columns, size_t column_count, paging_state *paging) {
    cui_table_row_anchor anchor = cui_table_capture_row_anchor(model, state->scroll_y, options);
    cui_table_error result = cui_table_bind(model, rows, count, columns, column_count);
    if (result == CUI_TABLE_OK)
        state->scroll_y = cui_table_restore_row_anchor(model, anchor, options);
    paging->pending = false;
    return result;
}`;

export const windowDataTableUsage = `#include <cui/cui_table.h>

/* Initialize the model with cui_table_create(16), then bind an empty window
 * with the known total. Call again with worker data on the UI thread.
 * Keep the descriptors and their strings alive through their last draw. */
cui_table_error bind_file_window(cui_table_model *model, cui_table_column *columns,
    size_t column_count, size_t total, size_t first, const cui_table_row *rows, size_t count) {
    const cui_table_row_window_v1 window = {rows, total, first, count};
    return cui_table_bind_window_v1(model, window, columns, column_count);
}

/* After drawing, fetch if this range is outside your current cache.
 * Keep one current request and apply only its matching response. */
cui_table_result draw_indexed_inbox(cui_context *ui, cui_id id, const cui_theme *theme,
    cui_table_model *model, cui_table_state *state, cui_table_options options,
    size_t capacity, size_t *first, size_t *count) {
    options.selection_mode = CUI_TABLE_SELECT_ROW;
    options.row_header = true;
    cui_table_result result = cui_data_table(ui, id, theme, model, state, options,
        NULL, NULL, NULL);
    size_t total = cui_table_rows(model);
    *count = capacity < total ? capacity : total;
    *first = result.rows.begin;
    size_t focus;
    if (*count && cui_table_window_focus_index_v1(model, &focus) &&
        focus >= *first + *count)
        *first = focus + 1 - *count;
    if (*first > total - *count)
        *first = total - *count;
    return result;
}`;

export const virtualInboxUsage = `#include <cui/cui_virtual_scroll.h>

/* Retain list and state. Supply the updated key order before drawing.
 * NULL heights keeps previous measurements and gives new rows the default. */
cui_virtual_result update_virtual_inbox(cui_virtual_list *list, cui_virtual_widget_state *state,
    const uint64_t *next_keys, size_t next_count) {
    cui_virtual_anchor anchor = cui_virtual_capture_anchor(list, state->scroll.y);
    cui_virtual_result result = cui_virtual_rebuild(list, next_keys, NULL, next_count);
    if (result == CUI_VIRTUAL_OK) {
        size_t index;
        if (anchor.valid && !cui_virtual_index(list, anchor.key, &index))
            anchor.within = 0; /* Put the replacement row at the top. */
        float viewport = state->last_viewport.height > 0 ? state->last_viewport.height : 172;
        state->scroll.y = (float)cui_virtual_restore_anchor(list, anchor, viewport);
    }
    return result;
}

/* Inside a frame. The renderer runs only for visible rows and overscan. */
cui_virtual_widget_result draw_virtual_inbox(cui_context *ui, cui_id id, const cui_theme *theme,
    const cui_virtual_list *list, cui_virtual_widget_state *state,
    cui_virtual_render_item_fn paint_row, void *userdata) {
    return cui_virtual_list_draw(ui, id, theme, list, state,
        (cui_virtual_widget_options){.scroll = {.width = 420, .height = 172}, .overscan = 1},
        paint_row, userdata);
}`;

// These are complete C translation units. The application owns their state
// and calls draw only between begin_frame and end_frame.
export function carouselBasisUsage(visible, vertical = false, looping = false, size = 3) {
    const basis = visible === 2 ? '.5f' : visible === 3 ? '1.f / 3' : null;
    const fit = visible === 4;
    const geometry = fit
        ? `cui_carousel_fit *fit[] = {&rail->fit[0], &rail->fit[1], &rail->fit[2], &rail->fit[3]};`
        : basis ? `const float basis[] = {${Array(4).fill(basis).join(', ')}};` : '';
    const layout = fit ? '.fit = fit' : basis ? '.basis = basis' : '0';
    const axis = vertical ? '\n    cui_carousel_set_axis(&rail->state, CUI_ORIENTATION_VERTICAL);' : '';
    const loop = looping ? '\n    cui_carousel_set_looping(&rail->state, true);' : '';
    return `#include <cui/cui_carousel.h>
#include <math.h>

typedef struct {
    cui_carousel_state state;
    cui_carousel_selection_event last_selection;
    cui_carousel_geometry geometry[4];${fit ? '\n    cui_carousel_fit fit[4];' : ''}
} workflow_rail;

/* Keep rail at a stable address across frames. Call once. */
bool workflow_init(workflow_rail *rail) {
    rail->last_selection = (cui_carousel_selection_event){0};
    if (!cui_carousel_state_init(&rail->state, rail->geometry, 4, 4))
        return false;${axis}${loop}
    ${fit ? 'for (size_t i = 0; i < 4; ++i) rail->fit[i] = (cui_carousel_fit){0};\n    ' : ''}return true;
}

/* Own the event copy so the app can use it after drawing. */
static void workflow_change(void *user, const cui_carousel_selection_event *event) {
    workflow_rail *rail = user;
    rail->last_selection = *event;
}

static const char *const stages[] = {"Build", "Preview", "Test", "Ship"};${fit ? `
static const char *const details[] = {NULL, "Review changes", NULL, "Publish the release"};` : ''}
static void workflow_slide(cui_context *ui, const cui_theme *theme, size_t index, void *user) {
    (void)user;
    ${fit ? `cui_begin_box(ui, 0, (cui_box){.gap = 6, .align_x = CUI_ALIGN_CENTER});
    ` : ''}cui_text(ui, cui_string(stages[index]), theme->font_size, theme->text);${fit ? `
    if (details[index])
        cui_text(ui, cui_string(details[index]), theme->font_size * .875f, theme->text);
    cui_end_box(ui);` : ''}
}

static cui_carousel_control_options workflow_control(float width, float fallback,
    const cui_theme *theme) {
    cui_design_metrics metrics;
    const float size = cui_design_measure(${sizes[size] || 'CUI_DESIGN_BASE'}, theme->font_size / 16, &metrics)
        ? metrics.control_height : fallback;
    return (cui_carousel_control_options){
        .size = CUI_CAROUSEL_CONTROL_CUSTOM, .custom_size = fminf(size, width)};
}

static void workflow_arrows(cui_context *ui, const cui_theme *theme,
    cui_carousel_state *state, cui_id root, void *user) {
    cui_carousel_selection_handler handler = {workflow_change, user};
    cui_carousel_control_options options = workflow_control(state->frame_width, 32, theme);
    cui_begin_box(ui, 0, (cui_box){.width = -1,
        .row = state->frame_width >= 2 * options.custom_size + 8,
        .gap = 8, .align_x = CUI_ALIGN_CENTER});
    cui_carousel_control_inline_observe(ui, cui_id_from(ui, "prev"), theme, state, root,
        false, options, handler);
    cui_carousel_control_inline_observe(ui, cui_id_from(ui, "next"), theme, state, root,
        true, options, handler);
    cui_end_box(ui);
}

static void workflow_pages(cui_context *ui, const cui_theme *theme,
    cui_carousel_state *state, cui_id root, void *user) {
    cui_carousel_selection_handler handler = {workflow_change, user};
    cui_carousel_control_options options = workflow_control(state->frame_width, 20, theme);
    const size_t columns = (size_t)fmaxf(1, floorf((state->frame_width + 4) / (options.custom_size + 4)));
    cui_box layout = {.width = -1, .gap = 4, .align_x = CUI_ALIGN_CENTER};
    if (!cui_carousel_pagination_begin(ui, cui_id_from(ui, "pages"), cui_string("Stages"), &layout))
        return;
    for (size_t first = 0; first < state->count; first += columns) {
        const size_t end = first + columns < state->count ? first + columns : state->count;
        cui_begin_box(ui, 0, (cui_box){.width = -1, .row = true, .gap = 4, .align_x = CUI_ALIGN_CENTER});
        for (size_t i = first; i < end; ++i) {
            options.label = cui_string(stages[i]);
            cui_carousel_pagination_item_observe(ui, cui_id_from(ui, stages[i]), theme, state,
                root, i, options, handler);
        }
        cui_end_box(ui);
    }
    cui_carousel_pagination_end(ui);
}

/* Submit between begin_frame and end_frame. Give each instance a stable key. */
bool workflow_draw(cui_context *ui, const char *key, const cui_theme *theme,
    workflow_rail *rail, double now_seconds) {
    if (!cui_push_id(ui, key))
        return false;
    cui_id id = cui_id_from(ui, "carousel");
    cui_carousel_item slides[4];
    const char *const keys[] = {"build-slide", "preview-slide", "test-slide", "ship-slide"};
    for (size_t i = 0; i < 4; ++i)
        slides[i] = (cui_carousel_item){.id = cui_id_from(ui, keys[i]), .label = cui_string(stages[i]),
                                       .render = workflow_slide${fit ? `,
                                       .custom_box = true, .box = {
                                           .padding = 12, .radius = theme->radius,
                                           .align_x = CUI_ALIGN_CENTER, .align_y = CUI_ALIGN_CENTER,
                                           .background = theme->secondary}` : ''}};
    cui_carousel_options options = cui_carousel_default();
    options.now_seconds = now_seconds;
    options.controls = workflow_arrows;
    options.controls_user = rail;
    options.pagination = workflow_pages;
    options.pagination_user = rail;
    ${geometry}
    bool drawn = cui_carousel_with_layout_observe(ui, id, theme, &rail->state, slides, 4,
        options, (cui_carousel_layout){${layout}},
        (cui_carousel_selection_handler){workflow_change, rail});
    cui_pop_id(ui);
    return drawn;
}`;
}

export const buttonFocusModes = [
 'CUI_BUTTON_FOCUS_LEGACY', 'CUI_BUTTON_FOCUS_VARIANT', 'CUI_BUTTON_FOCUS_OUTER_RING',
];
export function checkboxGradientUsage(size, legacySize, disabled, required, invalid, skipTab) {
 const design=sizes[size]??sizes[3];
 return `#include <cui/cui_components.h>

/* Submit in a Draw V2 frame with backgrounds enabled. */
bool notification_checkbox(cui_context *ui, const cui_theme *theme, cui_check_state *value) {
    cui_background active, hover;
    if (!cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.22f, 0.19f, 0.64f, 1}, 0},
            (cui_background_stop){{0.05f, 0.45f, 0.56f, 1}, 1}, &active) ||
        !cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
            (cui_background_stop){{0.20f, 0.26f, 0.34f, 1}, 0},
            (cui_background_stop){{0.38f, 0.45f, 0.53f, 1}, 1}, &hover))
        return false;
    return cui_checkbox_ex_v2(
        ui, cui_id_from(ui, "check"), theme, cui_string("Receive updates"), value,
        (cui_checkbox_options){.design_size = ${design}, .size = (cui_control_size)${legacySize},
                               .disabled = ${disabled}, .required = ${required},
                               .invalid = ${invalid}, .skip_tab = ${skipTab}},
        (cui_checkbox_indicator_v2_options){.backgrounds = {
            .selected = &active, .hovered = &hover}}, NULL);
}`;
}
export function switchGradientUsage(size, disabled) {
 const design=sizes[size]??sizes[3];
 return `#include <cui/cui_components.h>

bool notification_switch(cui_context *ui, const cui_theme *theme, bool *enabled) {
    cui_background active, thumb;
    cui_background_stop start = {
        cui_background_color_from_srgba8((cui_color){55, 48, 163, 255}), 0};
    cui_background_stop end = {
        cui_background_color_from_srgba8((cui_color){14, 116, 144, 255}), 1};
    if (!cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB,
                                    90, start, end, &active) ||
        !cui_background_make_solid(
            cui_background_color_from_srgba8((cui_color){219, 234, 254, 255}), &thumb))
        return false;
    return cui_switch_ex_v2(
        ui, cui_id_from(ui, "notifications"), theme, cui_string("Notifications"),
        enabled, NULL, (cui_switch_options){.design_size = ${design}, .disabled = ${disabled}},
        (cui_switch_backgrounds){.track = {.selected = &active},
                                 .thumb = {.selected = &thumb}}, NULL);
}`;
}
export function radioGradientUsage(size, legacySize, disabled, standalone, accept) {
 const design=sizes[size]??sizes[3];
 const sizing=`.design_size = ${design}, .size = (cui_control_size)${legacySize},
                              .disabled = ${disabled}`;
 const gradient=`static bool gradient(cui_background *out, cui_color start, cui_color end) {
    return cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
        (cui_background_stop){cui_background_color_from_srgba8(start), 0},
        (cui_background_stop){cui_background_color_from_srgba8(end), 1}, out);
}
`;
 const standard=`gradient(&standard, (cui_color){55, 48, 163, 255}, (cui_color){14, 116, 144, 255})`;
 if(standalone) {
  const acceptHandler=accept?`static void select_radio(void *user, const cui_component_boolean_request *request) {
    *(bool *)user = request->requested;
}
`:'';
  const handler=accept?'select_radio, checked':'0';
  return `#include <cui/cui_components.h>

${gradient}${acceptHandler}
/* Submit in a Draw V2 frame with backgrounds enabled. */
void delivery_option(cui_context *ui, const cui_theme *theme, bool *checked) {
    cui_background standard;
    if (!${standard})
        return;
    bool before = *checked;
    cui_radio_events_v2(ui, cui_id_from(ui, "standard"), theme, cui_string("Standalone choice"),
        before, (cui_radio_options){${sizing}},
        (cui_radio_presentation){0}, (cui_radio_styles){0},
        (cui_component_boolean_handler){${handler}},
        (cui_state_backgrounds){.selected = &standard}, NULL);
    if (before != *checked)
        cui_invalidate(ui);
}`;
 }
 return `#include <cui/cui_radio_group.h>

${gradient}
/* Keep selected, state and a reusable workspace with your view. */
void delivery_options(cui_context *ui, const cui_theme *theme, cui_id *selected,
                      cui_radio_group_state *state, cui_radio_group_background_workspace *workspace) {
    cui_background standard, priority;
    if (!${standard} ||
        !gradient(&priority, (cui_color){157, 32, 93, 255}, (cui_color){213, 92, 39, 255}))
        return;
    const cui_radio_group_item items[] = {
        {cui_id_from(ui, "standard"), cui_string("Standard"), false},
        {cui_id_from(ui, "priority"), cui_string("Priority"), false},
        {cui_id_from(ui, "unavailable"), cui_string("Express unavailable"), true}};
    const cui_state_backgrounds fills[] = {
        {.selected = &standard}, {.selected = &priority}, {0}};
    if (!*selected)
        *selected = items[0].id;
    cui_radio_group_present_styled_v2(ui, cui_id_from(ui, "delivery"), theme, items, 3, selected,
        state, (cui_radio_group_options){.vertical = true, ${sizing}},
        (cui_radio_group_presentation){0}, NULL, 0, (cui_radio_group_styles){0},
        (cui_selection_handler){0}, (cui_radio_group_backgrounds){fills, 3, workspace});
}`;
}
export function buttonGradientUsage(mode, size, disabled, focusMode) {
 const focus=buttonFocusModes[focusMode]??buttonFocusModes[0];
 const design=sizes[size]??sizes[3];
 const heading=`#include <cui/cui_button_styles.h>

/* Submit between cui_begin_frame_v2 and cui_end_frame_v2.
 * Request CUI_DRAW_V2_FEATURE_BACKGROUNDS from a supporting renderer. */
static bool make_fill(cui_background *brush, bool accent) {
    return cui_background_make_linear(CUI_BACKGROUND_CSS, CUI_BACKGROUND_SRGB, 90,
        (cui_background_stop){{0.02f, 0.07f, 0.20f, 1}, 0},
        (cui_background_stop){{accent ? 0.20f : 0.10f, 0.04f, 0.25f, 1}, 1}, brush);
}

static void white_label(void *user, const cui_button_style_info *info,
                        const cui_button_surface_paint *current,
                        cui_button_surface_patch *out) {
    (void)user;
    (void)current;
    if (!info->disabled) {
        out->fields = CUI_BUTTON_PAINT_FOREGROUND;
        out->value.paint.foreground = (cui_color){255, 255, 255, 255};
    }
}`;
 if(mode===0)return `${heading}

bool run_button(cui_context *ui, cui_id id, const cui_theme *theme) {
    cui_background normal, hover;
    if (!make_fill(&normal, false) || !make_fill(&hover, true)) return false;
    return cui_button_surface_ex_v2(ui, id, theme, cui_string("Run action"),
        (cui_button_options){.design_size = ${design}, .disabled = ${disabled}},
        (cui_button_surface_v2_options){
            .styles.instance = white_label,
            .backgrounds = {.normal = &normal, .hovered = &hover}, .focus_mode = ${focus},
        }, NULL);
}`;
 return `${heading}

/* The owner supplies selected and handles controlled changes in behavior.
 * Allocate and zero workspace once, then reuse it between frames. */
bool draw_views(cui_context *ui, const cui_theme *theme, bool selected[3],
                cui_button_group_options behavior,${mode===4 ? ' float available_width,' : ''}
                cui_button_group_surface_v2_workspace *workspace) {
    cui_background normal, selected_fill;
    if (!make_fill(&normal, false) || !make_fill(&selected_fill, true)) return false;
    const cui_button_group_styled_item items[] = {
        {.id = cui_id_from(ui, "day"), .label = {"Day", 3}},
        {.id = cui_id_from(ui, "week"), .label = {"Week", 4}},
        {.id = cui_id_from(ui, "month"), .label = {"Month", 5}},
    };
    const cui_button_backgrounds brush = {.normal = &normal, .selected = &selected_fill};
    const cui_button_backgrounds brushes[] = {brush, brush, brush};
    const cui_button_surface_styles style = {.instance = white_label};
    const cui_button_surface_styles styles[] = {style, style, style};
    behavior.vertical = ${mode===3};
    behavior.multiple = ${mode===2};
    behavior.disabled = ${disabled};
    return ${mode===4 ? 'cui_button_group_wrap_ex' : 'cui_button_group_surface_ex_v2'}(ui, cui_id_from(ui, "views"), theme,
        items, selected, 3, workspace,
        (cui_button_group_style_options){.behavior = behavior, .design_size = ${design}${mode===4 ? `,
            .box = {.max_width = available_width, .padding = 8, .gap = 6,
                    .radius = 10, .background = theme->surface,
                    .border = theme->border, .border_width = 1}` : ''}},
        ${mode===4 ? '120, ' : ''}(cui_button_group_surface_v2_options){
            .styles = styles, .backgrounds = brushes, .focus_mode = ${focus},
        }, NULL);
}`;
}
export function selectedUsage(name, mode, size = 3, disabled = false, focusMode = 0, shadows = false) {
 const design = sizes[size] || 'CUI_DESIGN_BASE';
 if (name === 'Input' && mode === 9) return `#include <cui/cui_components.h>
#include <cui/cui_regex.h>

typedef struct {
    cui_regex compiled;
    cui_regex_session session;
    bool ready;
} unicode_name_view;

/* Zero-initialize view. Prepare outside UI frames; link the optional regex archive.
 * Keep this owner at a stable address until the last Input call finishes. */
bool unicode_name_init(unicode_name_view *view) {
    if (view->ready) return true;
    if (cui_regex_compile(cui_string("^[\\\\p{L} ]*$"),
            (cui_regex_options){.max_pattern_bytes = 64, .max_text_bytes = 1024},
            &view->compiled) == CUI_REGEX_OK &&
        cui_regex_session_create(&view->compiled, 1024 * 1024, &view->session) == CUI_REGEX_OK) {
        view->ready = true;
        return true;
    }
    (void)cui_regex_session_destroy(&view->session);
    (void)cui_regex_destroy(&view->compiled);
    return false;
}

/* Retain edit/state across frames; invoke between begin_frame/end_frame.
 * Caller must initialize successfully before drawing. No JavaScript validation. */
cui_input_result draw_unicode_name(cui_context *ui, cui_id id,
    const cui_theme *theme, cui_edit *edit, cui_input_state *state,
    unicode_name_view *view) {
    return cui_input_ex(ui, id, theme, cui_string("Unicode name"), edit, state,
        (cui_input_options){
            .matcher = cui_regex_matcher(&view->session),
            .normalization = CUI_EDIT_NORMALIZE_SINGLE_LINE_CRLF,
            .design_size = ${design}, .disabled = ${disabled}, .width = 280
        });
}

/* At shutdown outside any matcher lease; reset Input state before replacing edit. */
void unicode_name_destroy(unicode_name_view *view) {
    (void)cui_regex_session_destroy(&view->session);
    (void)cui_regex_destroy(&view->compiled);
    *view = (unicode_name_view){0};
}`;
 if (name === 'Input' && mode >= 4 && mode <= 6) return `#include <cui/cui_components.h>

/* Retain edit and state across frames. Reset state before replacing edit.
 * Call inside a successful cui_begin_frame / cui_end_frame pair.
 * The platform adapter supplies text/IME events and clipboard callbacks. */
cui_input_result draw_password(cui_context *ui, cui_id id,
    const cui_theme *theme, cui_edit *edit, cui_input_state *state) {
    return cui_input_ex(ui, id, theme, cui_string("Password"), edit, state,
        (cui_input_options){
            .masked = ${mode === 5 ? 'false' : 'true'},
            .content_type = ${mode === 6 ? 'CUI_TEXT_INPUT_PURPOSE_NEW_PASSWORD' : 'CUI_TEXT_INPUT_PURPOSE_PASSWORD'},
            .normalization = CUI_EDIT_NORMALIZE_SINGLE_LINE_CRLF,
            .design_size = ${design},
            .disabled = ${disabled}, .width = 280
        });
}
/* Reveal intentionally exposes plaintext; keep PASSWORD purpose set.
 * See the Password Input guide for model construction and secure host setup. */`;
 if (name === 'Input' && (mode === 7 || mode === 8)) return `#include <cui/cui_components.h>

/* Retain edit and state across frames. Formatting commits the stored value.
 * Workspace is borrowed for this call and must not overlap model/IME memory. */
cui_input_result draw_formatted_input(cui_context *ui, cui_id id,
    const cui_theme *theme, cui_edit *edit, cui_input_state *state,
    char *workspace, size_t capacity) {
    return cui_input_ex(ui, id, theme, cui_string("${mode === 7 ? 'Phone number' : 'Amount'}"), edit, state,
        (cui_input_options){
            .format = ${mode === 7 ? '{.kind = CUI_EDIT_FORMAT_PATTERN, .pattern = {"(999) 999-9999", 14}}' : "{.kind = CUI_EDIT_FORMAT_NUMBER, .has_separator = true, .separator = ',', .fraction_limited = true, .fraction_digits = 2}"},
            .format_workspace = {workspace, capacity},
            .normalization = CUI_EDIT_NORMALIZE_SINGLE_LINE_CRLF,
            .design_size = ${design}, .disabled = ${disabled}, .width = 280
        });
}
/* ${mode === 7 ? '4155550123 becomes (415) 555-0123.' : '12345.678 becomes 12,345.67.'}
 * Construct a single-line edit model; size workspace for final UTF-8 plus NUL.
 * Check result.error for configuration/capacity failures; Undo restores one edit. */`;
 if (name !== 'Button' || mode < 1 || mode > 4) return null;
 const focus = buttonFocusModes[focusMode] ?? buttonFocusModes[0];
 const wrapped = mode === 4;
 const workspace = wrapped ? 'cui_button_group_surface_v2_workspace' :
    shadows ? 'cui_button_group_surface_workspace' : 'cui_button_group_style_workspace';
 const submit = wrapped ? 'cui_button_group_wrap_ex' :
    shadows ? 'cui_button_group_surface_ex' : 'cui_button_group_focus_ex';
 const layers = shadows ? `const cui_button_surface_styles layer = ${buttonShadowStyles};
    const cui_button_surface_styles styles[] = {layer, layer, layer};
    ` : '';
 return `#include <cui/cui_button_styles.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    bool selected[3];
    ${workspace} *workspace;
} calendar_view;

bool calendar_view_init(calendar_view *view) {
    *view = (calendar_view){0};
    view->selected[0] = true;
    view->workspace = calloc(1, sizeof *view->workspace);
    return view->workspace != NULL;
}

static void select_view(void *user, const cui_button_group_request *request) {
    calendar_view *view = user;
    memset(view->selected, 0, sizeof view->selected);
    for (size_t i = 0; i < request->selected_count; ++i)
        view->selected[request->selected_indices[i]] = true;
}

${shadows ? buttonShadowHelper + '\n' : ''}/* Retain view across frames; call between begin_frame and end_frame.
 * Stable scoped IDs let selection and focus survive redraws. */
bool draw_calendar_view(cui_context *ui, const cui_theme *theme,
                       calendar_view *view${wrapped ? ', float available_width' : ''}) {
    if (!view->workspace) return false;
    cui_button_group_styled_item items[] = {
        {.id = cui_id_from(ui, "calendar-day"), .label = {"Day", 3}},
        {.id = cui_id_from(ui, "calendar-week"), .label = {"Week", 4}},
        {.id = cui_id_from(ui, "calendar-month"), .label = {"Month", 5}}
    };
    for (size_t i = 0; i < 3; ++i) {
        items[i].options.custom_cursor = true;
        items[i].options.cursor = CUI_CURSOR_POINTER;
    }
    ${layers}return ${submit}(ui, cui_id_from(ui, "calendar-view"), theme,
        items, view->selected, 3, ${shadows && !wrapped ? 'styles, ' : ''}view->workspace,
        (cui_button_group_style_options){
            .behavior = {
                .multiple = ${mode === 2}, .vertical = ${mode === 3},
                .disabled = ${disabled},
                .activation_policy = CUI_BUTTON_GROUP_ALL_ACTIVATIONS,
                .accessibility_label = {"Calendar view", 13},
                .on_change = select_view, .change_user = view
            },
            .design_size = ${design},
            .override_variant = true, .variant = CUI_BUTTON_OUTLINE${wrapped ? `,
            .box = {.max_width = available_width, .padding = 8, .gap = 6,
                    .radius = 10, .background = theme->surface,
                    .border = theme->border, .border_width = 1}` : ''}
        }, ${wrapped ? `120, (cui_button_group_surface_v2_options){
            .focus_mode = ${focus}, .styles = ${shadows ? 'styles' : 'NULL'},
        }` : focus}, NULL);
}

/* After the last draw list is rendered, at application shutdown: */
void calendar_view_destroy(calendar_view *view) {
    free(view->workspace);
    *view = (calendar_view){0};
}`;
}
export const radioStyledUsage = `#include "cui/cui_radio_group.h"

static void delivery_panel(cui_context *ui, void *user, cui_id id, cui_box *paint) {
    (void)ui;
    (void)id;
    const cui_theme *theme = user;
    paint->padding = 10;
    paint->radius = theme->radius;
    paint->background = theme->surface;
    paint->border = theme->border;
    paint->border_width = 1;
}

static void delivery_option(cui_context *ui, void *user, cui_id id, bool checked,
                            bool disabled, cui_radio_paint *paint) {
    const cui_theme *theme = user;
    paint->root.padding = 8;
    paint->root.radius = theme->radius;
    if (checked) {
        paint->root.background = theme->secondary;
        paint->label.style.weight = CUI_TEXT_WEIGHT_SEMIBOLD;
    } else if (!disabled && cui_hovered(ui, id)) {
        paint->root.background = theme->list_hover;
    }
}

void delivery_options(cui_context *ui, cui_theme *theme, cui_id *selected,
                      cui_radio_group_state *state) {
    const cui_radio_group_item items[] = {
        {cui_id_from(ui, "standard"), cui_string("Standard"), false},
        {cui_id_from(ui, "priority"), cui_string("Priority"), false}
    };
    cui_radio_group_present_styled(ui, cui_id_from(ui, "delivery"), theme,
        items, 2, selected, state,
        (cui_radio_group_options){.name = cui_string("Delivery options"), .vertical = true},
        (cui_radio_group_presentation){0}, NULL, 0,
        (cui_radio_group_styles){
            .group = delivery_panel, .group_user = theme,
            .items = {.instance = delivery_option, .user = theme}
        }, (cui_selection_handler){0});
}`;


export const radioControlledUsage = `#include "cui/cui_components.h"

typedef struct {
    bool checked, accept_requests;
    unsigned requests;
} choice_owner;

static void request_choice(void *user, const cui_component_boolean_request *request) {
    choice_owner *owner = user;
    owner->requests++;
    /* A radio requests false -> true; checked activation makes no request. */
    if (owner->accept_requests) owner->checked = request->requested;
}

void controlled_choice(cui_context *ui, const cui_theme *theme, choice_owner *owner) {
    if (cui_button(ui, cui_id_from(ui, "clear-choice"), theme,
                   cui_string("Clear selection"), false)) owner->checked = false;
    const bool submitted = owner->checked;
    cui_radio_events(ui, cui_id_from(ui, "choice"), theme,
        cui_string("Standalone choice"), submitted,
        (cui_radio_options){0}, (cui_radio_presentation){0}, (cui_radio_styles){0},
        (cui_component_boolean_handler){.callback = request_choice, .user = owner});
    /* Owner changes appear on the next submission; schedule that frame. */
    if (submitted != owner->checked) cui_invalidate(ui);
}`;

export function iconTextDefaultsUsage(name, rotate, customColor) {
 const rotation = rotate
     ? '\n    icon.custom_transform = true;\n    icon.transform = cui_icon_rotation(.785398163f);'
     : '';
 const tint = customColor ? '\n    icon.custom_color = true;\n    icon.color = theme->primary;' : '';
 return `#include "cui/cui_components.h"
#include "cui/cui_icon.h"

void icon_label(cui_context *ui, const cui_theme *theme) {
    cui_begin_box(ui, cui_id_from(ui, "icon-text-row"),
                  (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = 8});
    cui_set_text_defaults(ui, (cui_text_defaults){
        .font_size = 28, .custom_color = true, .color = theme->info});
    cui_icon_options icon = {0};${rotation}${tint}
    cui_icon_named(ui, cui_id_from(ui, "status-icon"), theme, cui_string("${name}"), icon);
    cui_label(ui, theme, cui_string("${name}"));
    cui_end_box(ui);
}`;
}

export function badgeLabelUsage(designScale=3) {
 return `cui_begin_box(ui, id, (cui_box){.gap = 8, .align_x = CUI_ALIGN_START});
cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
              CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
    .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
    .font_size = 20, .line_height = 28});
/* Register family 2 with your host font provider. */
cui_badge(ui, cui_id_from(ui, "in-review"), &theme, cui_string("In review"));
cui_badge_label_sized(ui, cui_id_from(ui, "ready"), &theme, cui_string("Ready"),
                     ${sizes[designScale] || sizes[0]});
cui_end_box(ui);`;
}
