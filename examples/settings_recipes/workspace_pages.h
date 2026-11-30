/* SPDX-License-Identifier: MIT */
#ifndef CUI_SETTINGS_WORKSPACE_PAGES_H
#define CUI_SETTINGS_WORKSPACE_PAGES_H
#include "cui/cui_settings_events.h"
#include <stdio.h>

enum { SETTINGS_WORKSPACE_COUNT = 48 };
typedef struct {
    cui_setting_page page;
    cui_setting_group groups[SETTINGS_WORKSPACE_COUNT];
    cui_setting_item items[SETTINGS_WORKSPACE_COUNT];
    char group_titles[SETTINGS_WORKSPACE_COUNT][24];
    char field_titles[SETTINGS_WORKSPACE_COUNT][32];
    bool sync_enabled[SETTINGS_WORKSPACE_COUNT];
} settings_workspace_pages;

/* Keep this model at a stable address until the Settings view is destroyed. */
static inline void settings_workspace_pages_init(settings_workspace_pages *model) {
    for (size_t i = 0; i < SETTINGS_WORKSPACE_COUNT; i++) {
        snprintf(model->group_titles[i], sizeof(model->group_titles[i]), "Workspace %02zu", i + 1);
        snprintf(model->field_titles[i], sizeof(model->field_titles[i]), "Sync workspace %02zu",
                 i + 1);
        model->items[i] = (cui_setting_item){
            .title = cui_string(model->field_titles[i]),
            .description =
                i % 2 ? cui_string("Save project files to the shared drive.") : (cui_str){0},
            .kind = CUI_SETTING_SWITCH,
            .boolean = &model->sync_enabled[i],
            .has_default = true};
        model->groups[i] = (cui_setting_group){
            .title = cui_string(model->group_titles[i]), .items = &model->items[i], .count = 1};
    }
    model->page = (cui_setting_page){.title = cui_string("Workspace settings"),
                                     .groups = model->groups,
                                     .count = SETTINGS_WORKSPACE_COUNT,
                                     .default_open = true};
}
#endif
