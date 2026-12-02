/* SPDX-License-Identifier: MIT */
/* Check SDL_GPU draw preparation without a window or Vulkan device. */
#include "../../backends/sdl_gpu/cui_sdl_gpu.c"
#include <assert.h>

typedef struct {
    const cui_sdl_gpu *renderer;
    size_t seen;
    float density;
    cui_color ink;
} expected_text;

static void check_colored(void *user, int x, int y, int w, int h, int pitch,
                          const unsigned char *coverage, cui_color color) {
    if (!w || !h)
        return;
    expected_text *expected = user;
    const cui_sdl_gpu *r = expected->renderer;
    assert(expected->seen < r->draw_count);
    const gpu_draw *d = &r->draws[expected->seen++];
    assert(d->clip.x == 3 && d->clip.y == 4 && d->clip.w == 70 && d->clip.h == 40);
    const float logical[] = {x / expected->density, y / expected->density, w / expected->density,
                             h / expected->density};
    for (size_t i = 0; i < 4; ++i)
        assert(fabsf(d->params.bounds[i] - logical[i]) < 0.001f);
    assert(d->params.color[0] == color.r / 255.f && d->params.color[1] == color.g / 255.f &&
           d->params.color[2] == color.b / 255.f && d->params.color[3] == color.a / 255.f);
    const int atlas_x = (int)(d->params.atlas[0] * ATLAS);
    const int atlas_y = (int)(d->params.atlas[1] * ATLAS);
    assert(atlas_x > 0 && atlas_y > 0 && atlas_x + w < ATLAS && atlas_y + h < ATLAS);
    assert(d->params.atlas[2] == w / (float)ATLAS && d->params.atlas[3] == h / (float)ATLAS);
    for (int row = 0; row < h; ++row)
        assert(!memcmp(r->pixels + (atlas_y + row) * ATLAS + atlas_x, coverage + row * pitch,
                       (size_t)w));
}

static void check_solid(void *user, int x, int y, int w, int h, int pitch,
                        const unsigned char *coverage) {
    const expected_text *expected = user;
    check_colored(user, x, y, w, h, pitch, coverage, expected->ink);
}

static void check_draws(cui_sdl_gpu *r, const cui_draw_list *list, const cui_draw_command *c,
                        float scale) {
    assert(collect(r, list, scale) && r->draw_count == 3 && r->glyph_count == 1);
    expected_text expected = {.renderer = r, .density = scale, .ink = c->color};
    if (c->text_color_count)
        assert(cui_font_draw_context_line_colored_scaled(
            r->font, c->text_source, c->font_size, c->text_style, c->bounds.x, c->bounds.y,
            c->color, c->text_colors, c->text_color_count, scale, check_colored, &expected));
    else
        assert(cui_font_draw_context_line_scaled(r->font, c->text, c->text_source, c->font_size,
                                                 c->text_style, c->bounds.x, c->bounds.y, scale,
                                                 check_solid, &expected));
    assert(expected.seen == r->draw_count);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    cui_sdl_gpu *r = calloc(1, sizeof(*r));
    assert(r);
    r->font = cui_font_open(argv[1]);
    r->pixels = calloc(ATLAS, ATLAS);
    r->draws = calloc(DRAWS, sizeof(*r->draws));
    assert(r->font && r->pixels && r->draws);
    cui_draw_command commands[] = {{.type = CUI_DRAW_CLIP_PUSH, .bounds = {3, 4, 70, 40}},
                                   {.type = CUI_DRAW_TEXT,
                                    .text = {"HHH", 3},
                                    .bounds = {6.25f, 4.5f, 80, 36},
                                    .color = {23, 45, 80, 200},
                                    .font_size = 21},
                                   {.type = CUI_DRAW_CLIP_POP}};
    const cui_draw_list list = {commands, 3, 100, 80};
    cui_draw_command *c = &commands[1];
    const cui_text_color_span span = {.byte_start = 1, .byte_end = 2, .color = {90, 34, 88, 192}};
    const bool tracking = cui_font_text_capabilities() & CUI_TEXT_CAP_LETTER_SPACING;
    assert(text_density(&list, 201, 160) == 1 && text_density(&list, 1700, 1360) == 1);
    assert(text_density_changed(&list, 1, 200, 160));
    assert(!text_density_changed(&list, 2, 200, 160));
    const cui_draw_list without_text = {commands, 1, 100, 80};
    assert(!text_density_changed(&without_text, 1, 200, 160));
    const float scales[] = {1, 1.5f, 2, 1};
    float base_bitmap_width = 0;
    for (size_t i = 0; i < sizeof(scales) / sizeof(*scales); ++i) {
        const float scale = scales[i];
        assert(text_density(&list, (Uint32)(100 * scale), (Uint32)(80 * scale)) == scale);
        c->text_source = (cui_text_line_source){0};
        c->text_style.letter_spacing = 0;
        c->text_color_count = 0;
        r->dirty = false;
        check_draws(r, &list, c, scale);
        assert(r->dirty && r->text_density == scale && r->glyphs[0].x == 1 && r->glyphs[0].y == 1);
        if (i == 0)
            base_bitmap_width = r->draws[0].params.atlas[2];
        else if (scale > 1)
            assert(r->draws[0].params.atlas[2] > base_bitmap_width);
        const float first = r->draws[0].params.bounds[0], last = r->draws[2].params.bounds[0];
        r->dirty = false;
        if (tracking) {
            c->text_style.letter_spacing = 3;
            assert(cui_text_tracking_supported(&list, tracking));
            assert(!cui_text_tracking_supported(&list, false));
            check_draws(r, &list, c, scale);
            assert(r->draws[0].params.bounds[0] == first && r->draws[2].params.bounds[0] > last);
            c->text_style.letter_spacing = -2;
            c->text_source = (cui_text_line_source){c->text, 0, 3};
            c->text_colors = &span;
            c->text_color_count = 1;
            check_draws(r, &list, c, scale);
            assert(r->draws[0].params.bounds[0] == first && r->draws[2].params.bounds[0] < last);
        } else {
            check_draws(r, &list, c, scale);
        }
        assert(!r->dirty);
    }
    c->text_color_count = 0;
    const cui_text_gradient_stop stops[] = {{0, {240, 20, 35, 0}}, {1, {12, 45, 80, 255}}};
    c->text_paint = (cui_text_paint){.kind = CUI_TEXT_PAINT_LINEAR,
                                     .x0 = 8,
                                     .y0 = 4,
                                     .x1 = 32,
                                     .y1 = 36,
                                     .stops = stops,
                                     .stop_count = 2};
    assert(cui_text_paints_supported(&list, true) && !cui_text_paints_supported(&list, false));
    check_draws(r, &list, c, 1);
    for (size_t i = 0; i < r->draw_count; ++i)
        assert(r->draws[i].gradient == &c->text_paint && r->draws[i].params.viewport[2] == 1);
    assert(!r->dirty);

    /* With unequal drawable scales, project from physical centers using each
       axis independently, even though glyph coverage uses the 1x raster. */
    const gpu_gradient paint = gradient_uniform(&c->text_paint, &list, 200, 80);
    assert(paint.projection[0] == .0075f && paint.projection[1] == .02f &&
           paint.projection[2] == -.2f && paint.projection[3] == 2);
    assert(paint.positions[0] == 0 && paint.positions[1] == 1 && paint.colors[0][3] == 0 &&
           paint.colors[1][3] == 1);
    cui_font_close(r->font);
    free(r->pixels);
    free(r->draws);
    free(r);
    return 0;
}
