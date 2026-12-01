/* SPDX-License-Identifier: MIT */
#include "cui/cui_text.h"
#define main button_label_portable_main
#include "../unit/test_button_label_layout.c"
#undef main

static void visible_glyph(void *user, int x, int y, int width, int height, int pitch,
                          const unsigned char *pixels) {
    (void)x;
    (void)y;
    (void)pitch;
    if (width > 0 && height > 0 && pixels)
        ++*(unsigned *)user;
}

static void tracked_label(cui_font *font) {
    uint32_t caps = cui_font_text_capabilities();
    if (!(caps & CUI_TEXT_CAP_LETTER_SPACING))
        return;
    cui_context *ui = cui_create((cui_config){.measure_user = font,
                                              .measure_styled = cui_font_measure_styled,
                                              .text_geometry_line = cui_font_text_geometry_line,
                                              .text_capabilities = caps});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    size_t prefix[2] = {0};
    for (unsigned pass = 0; pass < 2; ++pass) {
        assert(cui_begin_frame(ui, 240, 90, 0));
        cui_begin_box(ui, 1, (cui_box){.width = 110});
        float spacing = pass ? 4 : 0;
        assert(cui_set_text_defaults_v2(
            ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_LETTER_SPACING,
                                       .style = {.letter_spacing = spacing}}));
        cui_button_ex(ui, 10, &theme, long_name, (cui_button_options){.width = -1});
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        contained(draw, cui_bounds(ui, 10), true);
        full_name(ui, long_name);
        unsigned glyphs = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *command = &draw.commands[i];
            if (command->type != CUI_DRAW_TEXT)
                continue;
            assert(command->text_style.letter_spacing == spacing);
            assert(cui_font_draw_context_line(font, command->text, command->text_source,
                                              command->font_size, command->text_style,
                                              command->bounds.x, command->bounds.y, visible_glyph,
                                              &glyphs));
            if (command->text.length != 3 || memcmp(command->text.data, "…", 3))
                prefix[pass] = command->text.length;
        }
        assert(glyphs >= 2 && prefix[pass] > 0);
    }
    assert(prefix[1] < prefix[0]);
    cui_destroy(ui);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    cui_font *font = cui_font_open(argv[1]);
    assert(font);
    fixture_measure = cui_font_measure;
    fixture_measure_user = font;
    button_label_portable_main();
    tracked_label(font);
    cui_font_close(font);
    return 0;
}
