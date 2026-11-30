/* SPDX-License-Identifier: MIT */
/* Compile the scoped generated implementation itself, never the full all target. */
#define CUI_BUTTON_STYLES_IMPLEMENTATION
#ifdef CUI_BUTTON_SURFACE_UMBRELLA
#include "cui_all.h"
#include "cui_button_styles.h"
#else
#include "cui_button_styles.h"
#endif
#include "cui_draw_v2.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdlib.h>
static void shadow(void *user, const cui_button_style_info *info,
                   const cui_button_surface_paint *current, cui_button_surface_patch *out) {
    (void)current;
    assert(info->phase == CUI_BUTTON_STYLE_INSTANCE);
    out->fields = CUI_BUTTON_SURFACE_SHADOWS;
    out->value.shadow_count = 1;
    out->value.shadows[0] = *(const cui_box_shadow *)user;
}
int main(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 64, .max_commands = 128});
    assert(ui && cui_begin_frame(ui, 320, 160, .016f));
    cui_theme theme = cui_theme_light();
    cui_box_shadow value;
    assert(
        cui_box_shadow_from_css(0, 2, 4, 0, (cui_color){0, 0, 0, 80}, CUI_BOX_SHADOW_DROP, &value));
    cui_button_surface_status status = {63};
    assert(!cui_button_surface_focus_ex(
        ui, 10, &theme, cui_string("Save"), (cui_button_options){0},
        (cui_button_surface_styles){.instance = shadow, .user = &value},
        CUI_BUTTON_FOCUS_OUTER_RING, &status));
    cui_background background = {.kind = CUI_BACKGROUND_SOLID, .solid = {1, 0, 0, 1}};
    assert(!cui_frame_backgrounds_enabled(ui));
    assert(!cui_button_surface_ex_v2(
        ui, 11, &theme, cui_string("V1 fallback"), (cui_button_options){0},
        (cui_button_surface_v2_options){.backgrounds.normal = &background}, &status));
    cui_button_group_surface_workspace *workspace = calloc(1, sizeof *workspace);
    assert(workspace);
    const cui_button_group_styled_item members[] = {{.id = 21, .label = {"Day", 3}},
                                                    {.id = 22, .label = {"Week", 4}}};
    bool selected[] = {true, false};
    const cui_button_surface_styles styles[] = {{.instance = shadow, .user = &value}, {0}};
    assert(cui_button_group_surface_ex(ui, 20, &theme, members, selected, 2, styles, workspace,
                                       (cui_button_group_style_options){0},
                                       CUI_BUTTON_FOCUS_VARIANT, NULL));
    cui_draw_list list = cui_end_frame(ui);
    unsigned shadows = 0;
    for (size_t i = 0; i < list.count; ++i)
        shadows += list.commands[i].type == CUI_DRAW_DROP_SHADOW;
    assert(cui_last_error(ui) == CUI_OK && !status.rejected_phases &&
           !workspace->status[0].rejected_phases && shadows == 2);
    free(workspace);
    cui_button_group_surface_v2_workspace *group_v2 = calloc(1, sizeof *group_v2);
    const cui_button_backgrounds backgrounds[] = {{.selected = &background}, {0}};
    assert(group_v2 && cui_begin_frame(ui, 320, 160, .016f));
    assert(cui_button_group_surface_ex_v2(ui, 20, &theme, members, selected, 2, group_v2,
                                          (cui_button_group_style_options){0},
                                          (cui_button_group_surface_v2_options){
                                              .backgrounds = backgrounds,
                                          },
                                          NULL));
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && !group_v2->surface.status[0].rejected_phases);
    assert(cui_begin_frame(ui, 320, 160, .016f));
    assert(cui_button_group_wrap_ex(
        ui, 20, &theme, members, selected, 2, group_v2,
        (cui_button_group_style_options){.box.max_width = 135}, 80,
        (cui_button_group_surface_v2_options){.backgrounds = backgrounds}, NULL));
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && cui_bounds(ui, 22).y > cui_bounds(ui, 21).y);
    free(group_v2);
    cui_destroy(ui);
    return 0;
}
