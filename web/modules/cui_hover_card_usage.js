/* SPDX-License-Identifier: MIT */
export const hoverCardAnchors = [
 ['TOP_LEFT','Top left'], ['TOP_CENTER','Top center'], ['TOP_RIGHT','Top right'],
 ['BOTTOM_LEFT','Bottom left'], ['BOTTOM_CENTER','Bottom center'], ['BOTTOM_RIGHT','Bottom right'],
 ['LEFT_CENTER','Left center'], ['RIGHT_CENTER','Right center'],
];

export function hoverCardUsage(mode, preview, appearance, anchor) {
 const edge = preview === 2;
 const nested = preview === 4;
 const scoped = preview === 3 || nested;
 const presenter = nested ? 'cui_begin_hover_card_routed_focus_v1' :
   scoped ? 'cui_begin_hover_card_focus_v1' : 'cui_begin_hover_card_present_v1';
 const body = preview
  ? 'Alex designs tools for teams and keeps a notebook full of ideas from the people who use them.'
  : 'A composable floating card.';
 const extended = mode || appearance || anchor || scoped;
 const begin = extended ? `    cui_hover_card_presentation_v1 presentation = {
        .input = {.mode = CUI_HOVER_CARD_${mode ? 'TAP_TOGGLE' : 'DESKTOP_HOVER'},
            .accepted_trigger_activation = ${mode ? 'accepted' : 'false'},
            .outside_tap = ${mode === 1}, .relationship = ${!!mode || scoped}},
        .release = CUI_HOVER_CARD_RELEASE_${mode === 2 ? 'RAW_PRIMARY' : 'LEGACY'},
        .appearance = CUI_POPOVER_APPEARANCE_${appearance === 2 ? 'NONE' : appearance ? 'SOURCE' : 'LEGACY'}${anchor ? `,
        .anchored = true, .anchor = CUI_POPOVER_${hoverCardAnchors[anchor - 1][0]}` : ''}};
${appearance === 3 ? `    presentation.panel = (cui_popover_refinement){
        .flags = CUI_POPOVER_REFINE_BACKGROUND | CUI_POPOVER_REFINE_FOREGROUND |
                 CUI_POPOVER_REFINE_RADIUS | CUI_POPOVER_REFINE_PADDING |
                 CUI_POPOVER_REFINE_BORDER | CUI_POPOVER_REFINE_SHADOWS,
        .background = theme->secondary, .foreground = theme->secondary_foreground,
        .border = theme->focus, .border_width = 2, .padding = 18, .radius = 14,
        .shadow_count = 2};
    cui_box_shadow_from_css(0, 5, 16, 0, (cui_color){0, 0, 0, 76},
        CUI_BOX_SHADOW_DROP, &presentation.panel.shadows[0]);
    cui_box_shadow_from_css(0, 1, 4, 0, (cui_color){0, 0, 0, 44},
        CUI_BOX_SHADOW_INSET, &presentation.panel.shadows[1]);
` : ''}    cui_hover_card_extended_result result = ${presenter}(
        ui, card, theme, state, cui_string("Profile details"), options, &presentation,
        ${mode === 1 ? 'contact' : 'NULL'}, (cui_hover_handler){0});
    if (result.lifecycle.control_result) {` : `    if (cui_begin_hover_card(ui, card, theme, state, cui_string("Profile details"), options)) {`;
 return `#include "cui/cui_components.h"
${extended ? '#include "cui/cui_hover_card_extended.h"\n' : ''}
/* Keep state per card across frames.${mode === 1 ? ' Also retain contact for strict outside taps.' : ''}
${nested ? ' * Initialize dialog once with cui_surface_init and CUI_SURFACE_DIALOG.\n' : ''} * Begin inside a viewport-sized box. The card fits its children with height = 0. */
void draw_profile(cui_context *ui, const cui_theme *theme, cui_hover_state *state,
${mode === 1 ? '                  cui_hover_card_contact *contact,\n' : ''}${scoped ? '                  unsigned *action,\n' : ''}${nested ? '                  cui_surface_state *dialog,\n' : ''}                  cui_rect viewport, float dt, bool disabled) {
${nested ? `    cui_id open = cui_id_from(ui, "profile-workspace-trigger");
    if (cui_button(ui, open, theme, cui_string("Open workspace"), disabled))
        cui_surface_open(ui, dialog, open);
    const float dialog_width = viewport.w > 394 ? 370 : viewport.w - 24;
    if (!cui_surface_begin(ui, theme, dialog, cui_string("Profile workspace"), (cui_str){0},
        (cui_surface_options){.viewport = viewport, .width = dialog_width, .height = 225})) {
        *state = (cui_hover_state){0};${mode === 1 ? '\n        *contact = (cui_hover_card_contact){0};' : ''}
        return;
    }
` : ''}    cui_id trigger = cui_id_from(ui, "profile-trigger");
    cui_id card = cui_id_from(ui, "profile-card");
${edge ? `    cui_begin_absolute_box(ui, 0, (cui_box){.align_x = CUI_ALIGN_END},
                           (cui_rect){24, viewport.h - 103, viewport.w - 48,
                                      theme->control_height});\n` : ''}    ${mode ? 'bool accepted = ' : ''}cui_button(ui, trigger, theme, cui_string("Hover or focus here"), disabled);
${edge ? '    cui_end_box(ui);\n' : ''}    cui_hover_options options = {.trigger = trigger, .viewport = viewport,
        .side = CUI_POPUP_BELOW, .width = viewport.w > 360 ? 280 : viewport.w - 48,
        .gap = 8, .dt = dt, .open_delay = .25f, .close_delay = .1f, .disabled = disabled};
${nested ? `    if (options.width > dialog_width - 2 * theme->padding)
        options.width = dialog_width - 2 * theme->padding;
` : ''}${begin}
        cui_label(ui, theme, cui_string("Alex Morgan"));
${scoped ? `        if (cui_button(ui, cui_id_from(ui, "profile-action"), theme,
                       cui_string("View profile"), false))
            *action = 1;
        cui_end_hover_card_focus_v1(ui);` : `        cui_label(ui, theme, cui_string("${body}"));
        cui_end_hover_card(ui);`}
    }
${scoped ? `${nested ? '' : `    cui_begin_absolute_box(ui, 0, (cui_box){.gap = theme->gap},
                           (cui_rect){24, viewport.h - 72, viewport.w - 48, 64});
`}    if (cui_button(ui, cui_id_from(ui, "directory-action"), theme,
                   cui_string("View directory"), disabled))
        *action = 2;
    if (*action)
        cui_label(ui, theme, cui_string(*action == 1 ? "Profile selected" : "Directory selected"));
    ${nested ? 'cui_surface_end(ui);' : 'cui_end_box(ui);'}
` : ''}
}
`;
}

export function tooltipUsage(mode) {
 if(mode===3)return `#include "cui/cui_components.h"
#include "cui/cui_hover_events.h"

/* Retain a zero-initialized group per window.
 * Schedule the returned nonzero deadline on the same host clock. */
double draw_tooltips(cui_context *ui, const cui_theme *theme,
                     cui_tooltip_group_state_v1 *group, cui_rect viewport,
                     double now_seconds, bool reduced_motion, bool disabled) {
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
    return cui_tooltip_group_v1(ui, theme, group, targets, 2,
        (cui_tooltip_group_options_v1){.now_seconds = now_seconds, .keyboard_focus = true,
                                      .disabled = disabled, .reduced_motion = reduced_motion},
        (cui_tooltip_group_handler_v1){0}).next_wake_seconds;
}
`;
 const scoped=mode===4||mode===5;
 return `#include "cui/cui_components.h"
#include "cui/cui_hover_events.h"
${mode===2 ? `
static void draw_help(cui_context *ui, const cui_theme *theme, cui_color foreground,
                      void *user) {
    (void)foreground;
    (void)user;
    cui_label(ui, theme, cui_string("Keyboard help"));
    cui_label(ui, theme, cui_string("Find the shortcuts for this workspace."));
}
` : ''}
/* Retain a zero-initialized hover state per trigger. */
void show_help(cui_context *ui, const cui_theme *theme, cui_hover_state *hover,
               cui_rect viewport, float dt, bool disabled) {
    cui_id trigger = cui_id_from(ui, "help-trigger");
    cui_button(ui, trigger, theme, cui_string("Hover or focus here"), disabled);
    cui_hover_options options = {.trigger = trigger, .viewport = viewport, .side = CUI_POPUP_BELOW,
        .gap = 8, .dt = dt, .open_delay = .25f, .close_delay = .1f, .disabled = disabled};
${scoped ? `    cui_begin_box(ui, 0, (cui_box){0});
    cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 24, .line_height = 30, .style = {.family = 2}});
` : ''}${mode===5 ? `    (void)cui_tooltip(ui, cui_id_from(ui, "help-tooltip"), theme, hover,
        cui_string("A real CUI floating tooltip"), options);
` : `    cui_tooltip_presentation_v1 content = {${mode===2 ?
        '.content = draw_help,\n        .description = cui_string("Keyboard help for this workspace")' :
        '.text = cui_string("A real CUI floating tooltip")'}${mode ?
        ',\n        .shortcut = cui_string("Ctrl+K")' : ''}};
    (void)cui_tooltip_present_v1(ui, cui_id_from(ui, "help-tooltip"), theme, hover,
        options, content, (cui_hover_handler){0});
`}${scoped ? '    cui_end_box(ui);\n' : ''}}
`;
}
