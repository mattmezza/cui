/* SPDX-License-Identifier: MIT */
#define CUI_IMPLEMENTATION
#include "cui.h"
#define CUI_TEXT_OVERFLOW_IMPLEMENTATION
#include "cui_text_overflow.h"
#include <assert.h>
int main(void) {
    cui_context *ui = cui_create((cui_config){.width = 160, .height = 40});
    assert(ui);
    assert(cui_begin_frame(ui, 160, 40, 0));
    cui_begin_box(ui, 0, (cui_box){.custom_opacity = true, .opacity = .5f});
    assert(cui_text_ellipsis(
        ui, 1, cui_string("A subject too wide for this list"),
        (cui_text_ellipsis_options){.width = 80, .font_size = 14, .color = {0, 0, 0, 200}}));
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    unsigned solid_runs = 0;
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].type == CUI_DRAW_TEXT) {
            assert(list.commands[i].color.a == 100);
            solid_runs++;
        }
    assert(solid_runs == 2 && cui_last_error(ui) == CUI_OK);
    const cui_text_gradient_stop stops[] = {{0, {255, 0, 0, 255}}, {1, {0, 0, 255, 255}}};
    const cui_text_paint paint = {
        .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1, .stops = stops, .stop_count = 2};
    assert(cui_begin_frame(ui, 160, 40, 0));
    assert(cui_text_ellipsis_painted(ui, 1, cui_string("A subject too wide for this list"),
                                     (cui_text_ellipsis_options){.width = 80, .font_size = 14},
                                     paint));
    list = cui_end_frame(ui);
    unsigned painted = 0;
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].type == CUI_DRAW_TEXT)
            painted += list.commands[i].text_paint.kind == CUI_TEXT_PAINT_LINEAR;
    assert(painted == 2 && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
    return 0;
}
