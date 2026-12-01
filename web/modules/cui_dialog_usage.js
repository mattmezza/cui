/* SPDX-License-Identifier: MIT */
export function dialogUsage(alert, backdrop=0, largeType=false) {
 const surfaceKind=alert?'CUI_SURFACE_ALERT':'CUI_SURFACE_DIALOG';
 const action=alert?'Delete':'Save changes';
 const variant=alert?'CUI_BUTTON_DANGER':'CUI_BUTTON_PRIMARY';
 const styleFields=backdrop?'CUI_DIALOG_BACKDROP_COLOR_V2':'0';
 const color=backdrop===1?'{16, 27, 46, 120}':'{0}';
 const type=largeType?`    cui_begin_box(ui, 0, (cui_box){0});
    (void)cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE |
                  CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .style = {.family = reading_family}, .font_size = 21, .line_height = 29
    });
`:'';
 return `#include "cui/cui_dialog_composition_styled.h"

typedef struct {
    cui_surface_state surface;
    cui_dialog_layout_v1 layout;
} workspace_dialog;

/* Keep this storage alive across frames. Initialize it once with a stable ID. */
bool workspace_dialog_init(workspace_dialog *dialog, cui_id id) {
    cui_surface_init(&dialog->surface, id, ${surfaceKind});
    return cui_dialog_layout_init_v1(&dialog->layout, &dialog->surface);
}

static void workspace_footer(cui_context *ui, const cui_dialog_frame *frame, void *user) {
    const cui_theme *theme = user;
    cui_dialog_action_v1(ui, frame, theme, cui_id_from(ui, "cancel"), cui_string("Cancel"),
                         CUI_DIALOG_CANCEL, (cui_button_options){.variant = CUI_BUTTON_OUTLINE});
    cui_dialog_action_v1(ui, frame, theme, cui_id_from(ui, "confirm"), cui_string("${action}"),
                         CUI_DIALOG_CONFIRM, (cui_button_options){.variant = ${variant}});
}

/* Call during frame submission. Read the outcome from dialog->surface. */
void workspace_dialog_draw(cui_context *ui, workspace_dialog *dialog, cui_theme *theme,
                           cui_rect viewport${largeType?', uint32_t reading_family':''}) {
    cui_id trigger = cui_id_from(ui, "open-workspace-dialog");
    if (cui_button(ui, trigger, theme, cui_string("${alert?'Delete workspace':'Edit preferences'}"), false))
        (void)cui_dialog_open_v1(ui, &dialog->layout, trigger);
    cui_surface_options options = {.viewport = viewport, .margin = 16};
    cui_dialog_sizing_v1 size;
    if (!cui_dialog_sizing_default_v1(options, &size))
        return;

    const cui_dialog_refinement_v2 style = {
        .base = {.struct_size = sizeof style, .version = CUI_DIALOG_REFINEMENT_VERSION_2},
        .fields = ${styleFields},
        .backdrop = ${color},
    };
    const cui_dialog_composition_v1 content = {
        .struct_size = sizeof content,
        .version = CUI_DIALOG_COMPOSITION_VERSION_1,
        .present = 1u << CUI_DIALOG_FOOTER,
        .name = cui_string("${alert?'Delete workspace?':'Workspace preferences'}"),
        .description = cui_string("${alert?'This cannot be undone.':'Apply these preferences for this workspace.'}"),
        .slots = {[CUI_DIALOG_FOOTER] = {workspace_footer, theme}},
        .refinement = &style.base,
    };
${type}    (void)cui_dialog_compose_v1(ui, theme, &dialog->layout, options, &size, &content);${largeType?'\n    cui_end_box(ui);':''}
}`;
}
