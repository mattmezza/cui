/* SPDX-License-Identifier: MIT */
#define CUI_IMPLEMENTATION
#include "cui.h"
#define CUI_BASE_IMPLEMENTATION
#include "cui_base.h"
#define CUI_COLOR_PICKER_POPUP_IMPLEMENTATION
#include "cui_color_picker_popup.h"
#include <assert.h>

int main(void) {
    cui_context *ui = cui_create((cui_config){.max_elements = 256, .max_commands = 512});
    assert(ui);
    cui_theme theme = cui_theme_dark();
    cui_color_picker_popup_state state = {0};
    assert(cui_color_hsla_entry_init(&state.entry, (cui_color_hsla_value){0}) ==
           CUI_COLOR_HSLA_ENTRY_OK);
    cui_id hsla_tab = 0;
    for (int frame = 0; frame != 3; ++frame) {
        if (frame)
            assert(cui_queue_accessibility_action(ui, frame == 1 ? 1 : hsla_tab,
                                                  CUI_ACCESSIBILITY_ACTIVATE));
        assert(cui_begin_frame(ui, 480, 300, .016f));
        cui_color_picker_popup_result result = cui_color_picker_popup(
            ui, 1, &theme, cui_string("Accent"), &state,
            (cui_color_picker_popup_options){.viewport = {0, 0, 480, 300}, .hsla_tab = true},
            (cui_color_picker_popup_handler){0});
        assert(result.outcome == CUI_COLOR_HSLA_ENTRY_OK && result.open == (frame > 0));
        assert(result.tab == (frame == 2 ? CUI_COLOR_PICKER_HSLA : CUI_COLOR_PICKER_PALETTE));
        cui_draw_list draw = cui_end_frame(ui);
        assert(draw.count);
        size_t count, tracks = 0;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        for (size_t i = 0; i < count; ++i)
            if (nodes[i].role == CUI_ROLE_TAB && nodes[i].details.pos_in_set == 2)
                hsla_tab = nodes[i].id;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *d = &draw.commands[i];
            if (d->type == CUI_DRAW_IMAGE && d->bitmap.bitmap.width == 256 &&
                d->bitmap.bitmap.height == 1)
                ++tracks;
        }
        assert(tracks == (frame == 2 ? 4u : 0u));
        assert(cui_last_error(ui) == CUI_OK);
    }
    cui_color_hsla_entry_destroy(&state.entry);
    cui_destroy(ui);
}
