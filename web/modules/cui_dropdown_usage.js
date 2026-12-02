/* SPDX-License-Identifier: MIT */
export function dropdownUsage(policy, shadow, names=0, order=0, skip=0, toggle=0, cursor='', typography=false) {
 const cursorCalls=cursor?`
    (void)cui_set_cursor(ui, primary, CUI_CURSOR_${cursor});
    (void)cui_set_cursor(ui, trigger, CUI_CURSOR_${cursor});
    for (size_t row = 0; row < count; ++row)
        (void)cui_set_cursor(ui, entries[row].id, CUI_CURSOR_${cursor});`:'';
 return `#include "cui/cui_dropdown_button_styles.h"
#include "cui/cui_dropdown_button_metadata.h"

/* Retain the initialized menu state and action across frames.
 * Call inside a CUI frame. The caller handles result.action_activated once.
 * Menu entries and their strings must remain alive through frame completion. */
cui_dropdown_button_result draw_export(
    cui_context *ui, const cui_theme *theme, cui_menu_tree_state *menu,
    cui_id *menu_action, const cui_menu_entry *entries, size_t count,
    cui_dropdown_button_options options) {
    cui_dropdown_button_styles styles = {
        .paint_policy = ${policy ? 'CUI_DROPDOWN_BUTTON_PAINT_BUTTON' : 'CUI_DROPDOWN_BUTTON_PAINT_LEGACY'},
        .custom_shadow = ${shadow ? 'true' : 'false'},
        .host_shadows_enabled = true
    };
    const cui_dropdown_button_metadata metadata = {
        .action = {.custom_name = ${names ? 'true' : 'false'},
                   .name = {"${names===2 ? '' : 'Exporter le projet'}", ${names===2 ? 0 : 18}},
                   .custom_tab_index = ${order ? 'true' : 'false'},
                   .tab_index = ${order===2 ? 2 : -2}, .skip_tab = ${skip===1 ? 'true' : 'false'}},
        .trigger = {.custom_name = ${names ? 'true' : 'false'},
                    .name = {"${names===2 ? '' : 'Autres exports'}", ${names===2 ? 0 : 14}},
                    .custom_tab_index = ${order ? 'true' : 'false'},
                    .tab_index = ${order===2 ? -2 : 2}, .skip_tab = ${skip===2 ? 'true' : 'false'}},
        .toggle_semantics = ${toggle ? 'true' : 'false'}, .toggled = ${toggle===2 ? 'true' : 'false'}
    };
    /* Checked/value follows CUI Button; optional pressed AT presence is not exposed.
     * Names are immutable borrowed UTF-8 through submission.
     * Shadow requires BUTTON policy, CUSTOM variant and an enabled half.
     * Callback refinements are optional; see DropdownButton styles docs. */
    const cui_id primary = cui_id_from(ui, "export-action");
    const cui_id trigger = cui_id_from(ui, "export-menu");
${typography?`    cui_begin_box(ui, 0, (cui_box){.width = -1});
    (void)cui_set_text_defaults_v2(ui, (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .style = {.family = 2, .weight = CUI_TEXT_WEIGHT_SEMIBOLD},
        .font_size = 24, .line_height = 40,
    });
`:''}    cui_dropdown_button_result result = cui_dropdown_button_with_metadata_ex(
        ui, cui_id_from(ui, "export"), primary, trigger, theme, cui_string("Export workspace"),
        cui_string("Export options"), entries, count, menu_action, menu,
        options, &styles, &metadata);${cursorCalls}
${typography?'    cui_end_box(ui);\n':''}    return result;
}
`;
}
