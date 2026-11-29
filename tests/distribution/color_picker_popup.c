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
    for (int frame = 0; frame != 2; ++frame) {
        if (frame)
            assert(cui_queue_accessibility_action(ui, 1, CUI_ACCESSIBILITY_ACTIVATE));
        assert(cui_begin_frame(ui, 480, 240, .016f));
        cui_color_picker_popup_result result =
            cui_color_picker_popup(ui, 1, &theme, cui_string("Accent"), &state,
                                   (cui_color_picker_popup_options){.viewport = {0, 0, 480, 240}},
                                   (cui_color_picker_popup_handler){0});
        assert(result.outcome == CUI_COLOR_HSLA_ENTRY_OK && result.open == (frame == 1));
        assert(cui_end_frame(ui).count);
        assert(cui_last_error(ui) == CUI_OK);
    }
    cui_color_hsla_entry_destroy(&state.entry);
    cui_destroy(ui);
}
