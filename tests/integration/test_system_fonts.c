/* SPDX-License-Identifier: MIT */
#include "cui/cui_system_fonts.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    size_t area;
    uint64_t coverage;
} glyph_pixels;

static void glyph(void *user, int x, int y, int width, int height, int pitch,
                  const unsigned char *coverage) {
    glyph_pixels *pixels = user;
    (void)x;
    (void)y;
    assert(pitch >= width || !height);
    for (int row = 0; row < height; ++row)
        for (int column = 0; column < width; ++column)
            pixels->coverage += coverage[row * pitch + column];
    pixels->area += (size_t)width * height;
}

static glyph_pixels draw(cui_font *font, cui_text_style style) {
    glyph_pixels pixels = {0};
    assert(cui_font_draw_styled(font, cui_string("WiiW"), 24, style, 0, 0, glyph, &pixels));
    assert(pixels.area > 0 && pixels.coverage > 0);
    return pixels;
}

int main(void) {
    cui_system_fonts *fonts = cui_system_fonts_create();
    assert(fonts);
    const cui_text_style regular = {0};
    const cui_text_style title = {.family = 31, .weight = CUI_TEXT_WEIGHT_BLACK};
    const char *variable_name = "CUI Test Variable";
    cui_system_font_request request = {.family = "CUI Fixture Missing Family"};
    assert(!cui_system_fonts_match(fonts, request));
    request.family = "monospace";
    assert(!cui_system_fonts_match(fonts, request));
    request.policy = CUI_SYSTEM_FONT_ALLOW_SUBSTITUTION;
    cui_system_font_match *plain = cui_system_fonts_match(fonts, request);
    request.family = "";
    assert(!cui_system_fonts_match(fonts, request));

    request = (cui_system_font_request){.family = "cui test variable"};
    request.style.weight = CUI_TEXT_WEIGHT_COUNT;
    assert(!cui_system_fonts_match(fonts, request));
    request.style.weight = CUI_TEXT_WEIGHT_NORMAL;
    request.width_percent = -20;
    assert(!cui_system_fonts_match(fonts, request));
    request.width_percent = 0;
    request.weight = NAN;
    assert(!cui_system_fonts_match(fonts, request));
    request.weight = 0;
    cui_system_font_match *variable = cui_system_fonts_match(fonts, request);

    request.family = variable_name;
    request.weight = 830.5f;
    request.width_percent = 60;
    cui_system_font_match *black = cui_system_fonts_match(fonts, request);
    assert(plain && variable && black);
    cui_system_fonts_destroy(fonts);

    const cui_system_font_source plain_source = cui_system_font_match_source(plain);
    const cui_system_font_source variable_source = cui_system_font_match_source(variable);
    const cui_system_font_source black_source = cui_system_font_match_source(black);
    assert(!strcmp(plain_source.family, "CUI Test Collection Static"));
    assert(!strcmp(variable_source.family, variable_name));
    assert(!strcmp(black_source.family, variable_name));
    assert(!strcmp(plain_source.path, variable_source.path));
    assert(plain_source.face.collection_index == 0 && variable_source.face.collection_index == 1);
    assert(black_source.face.collection_index == 1 && black_source.axis_count == 2);
    bool has_weight = false, has_width = false;
    for (size_t i = 0; i < black_source.axis_count; ++i) {
        cui_font_axis axis = black_source.axes[i];
        has_weight |= axis.tag == CUI_FONT_AXIS_TAG('w', 'g', 'h', 't') && axis.value > 800 &&
                      axis.value < 860;
        has_width |= axis.tag == CUI_FONT_AXIS_TAG('w', 'd', 't', 'h') && axis.value == 60;
    }
    if (!has_weight || !has_width)
        for (size_t i = 0; i < black_source.axis_count; ++i)
            fprintf(stderr, "Resolved axis %#x = %.3f\n", black_source.axes[i].tag,
                    black_source.axes[i].value);
    assert(has_weight && has_width);

    cui_font *root = cui_system_font_open(plain);
    cui_font *body = cui_system_font_open(variable);
    cui_font *strong = cui_system_font_open(black);
    assert(root && body && strong);
    assert(cui_system_font_register(black, root, title));
    cui_system_font_match_destroy(plain);
    cui_system_font_match_destroy(variable);
    cui_system_font_match_destroy(black);

    const cui_str sample = cui_string("WW WW");
    const float plain_width = cui_font_measure(root, sample, 24).width;
    const float body_width = cui_font_measure(body, sample, 24).width;
    const float title_width = cui_font_measure_styled(root, sample, 24, title).width;
    assert(plain_width > body_width && body_width > 0);
    assert(title_width < body_width);
    assert(title_width == cui_font_measure(strong, sample, 24).width);
    const glyph_pixels near = draw(body, regular);
    const glyph_pixels bold = draw(strong, regular);
    const glyph_pixels registered = draw(root, title);
    assert(bold.coverage != near.coverage || bold.area != near.area);
    assert(bold.area == registered.area && bold.coverage == registered.coverage);
    cui_font_close(strong);
    cui_font_close(body);
    cui_font_close(root);
    return 0;
}
