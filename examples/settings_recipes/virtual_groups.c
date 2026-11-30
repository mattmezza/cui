/* SPDX-License-Identifier: MIT */
#include "cui/cui_settings_events.h"
#include <stdio.h>
#include <stdlib.h>

enum { GROUP_COUNT = 48 };
int main(void) {
    cui_context *ui = cui_create((cui_config){.width = 860, .height = 440});
    cui_settings_virtual *viewport =
        cui_settings_virtual_create((cui_settings_virtual_config){.page_capacity = 1,
                                                                  .groups_per_page = GROUP_COUNT,
                                                                  .estimated_group_height = 96,
                                                                  .overscan = 2});
    cui_settings_page_state page_state;
    cui_settings_state state;
    int exit_code = EXIT_FAILURE;
    if (!ui || !viewport || !cui_settings_state_init(&state, &page_state, 1, NULL))
        goto done;

    cui_setting_group groups[GROUP_COUNT] = {0};
    cui_setting_item preferences[GROUP_COUNT] = {0};
    char titles[GROUP_COUNT][24];
    bool sync_enabled[GROUP_COUNT] = {0};
    for (size_t i = 0; i < GROUP_COUNT; i++) {
        snprintf(titles[i], sizeof(titles[i]), "Workspace %zu", i + 1);
        preferences[i] = (cui_setting_item){
            .title = cui_string("Sync project files"),
            .description =
                i % 2 ? cui_string("Save changes to the workspace shared drive.") : (cui_str){0},
            .kind = CUI_SETTING_CHECKBOX,
            .boolean = &sync_enabled[i],
            .has_default = true,
        };
        groups[i] = (cui_setting_group){
            .title = cui_string(titles[i]), .items = &preferences[i], .count = 1};
    }
    cui_setting_page page = {.title = cui_string("Preferences"),
                             .groups = groups,
                             .count = GROUP_COUNT,
                             .default_open = true};
    cui_settings_options options = cui_settings_default();
    options.width = 860;
    options.height = 440;
    options.default_group = 22;
    options.default_group_selected = true;

    cui_theme theme = cui_theme_light();
    cui_settings_virtual_result view = {0};
    /* A native or WASM host uses the same submission in its normal frame loop. */
    for (size_t i = 0; i < 8; i++) {
        if (!cui_begin_frame(ui, options.width, options.height, .016f))
            goto done;
        view = cui_settings_virtualized(ui, 1, &theme, &page, 1, &state, options, viewport,
                                        (cui_settings_content){0}, (cui_settings_handler){0});
        cui_end_frame(ui);
        if (cui_last_error(ui) != CUI_OK || view.events.result.invalid)
            goto done;
        if (!cui_needs_redraw(ui))
            break;
    }
    printf("Settings mounted %zu of %zu matching groups. Viewport uses %zu bytes.\n",
           view.mounted_groups, view.events.result.visible_groups,
           cui_settings_virtual_memory_bytes(viewport));
    if (view.virtualized && view.mounted_groups && view.mounted_groups < GROUP_COUNT &&
        state.selected_group == 22 && page_state.scroll > 0)
        exit_code = EXIT_SUCCESS;

done:
    cui_settings_virtual_destroy(viewport);
    cui_destroy(ui);
    return exit_code;
}
