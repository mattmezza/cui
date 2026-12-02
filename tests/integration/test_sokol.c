/* SPDX-License-Identifier: MIT */
#include "cui/cui_sokol.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#define SOKOL_GLCORE
#include "sokol_gfx.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned char pixels[64 * 64 * 4];
static const unsigned char *pixel(int x, int y) {
    return pixels + ((63 - y) * 64 + x) * 4;
}
static void readback(void) {
    glReadPixels(0, 0, 64, 64, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    assert(glGetError() == GL_NO_ERROR);
}
static void bitmap_pixels(cui_sokol *r) {
    unsigned char data[] = {255, 0, 0, 255, 0, 255, 0, 128};
    cui_draw_command c = {
        .type = CUI_DRAW_IMAGE,
        .bounds = {0, 0, 40, 20},
        .bitmap = {.bitmap = {data, 2, 1, 8, 1}, .source = {0, 0, 2, 1}, .opacity = 1}};
    cui_draw_list list = {&c, 1, 64, 64};
    for (int i = 0; i < 3; i++) {
        if (i == 2) {
            data[0] = 0;
            data[2] = 255;
            c.bitmap.bitmap.revision++;
        }
        assert(cui_sokol_render(r, &list, (cui_color){0, 0, 0, 255}));
        readback();
        assert(i == 2 ? pixel(5, 5)[2] == 255 : pixel(5, 5)[0] == 255);
        assert(abs(pixel(30, 5)[1] - 128) <= 1);
    }
    c.bitmap.source = (cui_rect){1, 0, 1, 1};
    c.bitmap.grayscale = true;
    c.radius = 10;
    assert(cui_sokol_render(r, &list, (cui_color){0, 0, 0, 255}));
    readback();
    assert(pixel(0, 0)[0] == 0 && abs(pixel(20, 10)[0] - 91) <= 1);
}
static void mesh_pixels(cui_sokol *r) {
    const cui_mesh_vertex vertices[] = {{0, 0, 0, 1}, {24, 0, 0, 1}, {0, 24, 0, 1}};
    cui_draw_command c = {.type = CUI_DRAW_MESH,
                          .bounds = {8, 8, 24, 24},
                          .mesh = {.vertices = vertices,
                                   .vertex_count = 3,
                                   .origin_x = 8,
                                   .origin_y = 8,
                                   .scale = 1,
                                   .color = {0.10702057f, 0.10702057f, 0.10702057f, 0.5f}}};
    cui_draw_list list = {&c, 1, 64, 64};
    assert(cui_sokol_interface(r).capabilities & CUI_RENDER_MESH);
    assert(cui_sokol_render(r, &list, (cui_color){0, 0, 0, 255}));
    readback();
    assert(abs(pixel(10, 10)[0] - 64) <= 1 && pixel(7, 10)[0] == 0);
    cui_draw_command overlap[] = {c, c};
    list = (cui_draw_list){overlap, 2, 64, 64};
    assert(cui_sokol_render(r, &list, (cui_color){0, 0, 0, 255}));
    readback();
    assert(abs(pixel(10, 10)[0] - 96) <= 1);
    cui_draw_command mixed[] = {
        {.type = CUI_DRAW_RECT, .bounds = {0, 0, 64, 64}, .color = {0, 0, 255, 255}},
        c,
        {.type = CUI_DRAW_RECT, .bounds = {8, 8, 6, 20}, .color = {255, 0, 0, 255}},
        c};
    list = (cui_draw_list){mixed, 4, 64, 64};
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    assert(abs(pixel(10, 10)[0] - 191) <= 1 && abs(pixel(10, 10)[1] - 64) <= 1);
    assert(abs(pixel(22, 10)[0] - 96) <= 1 && abs(pixel(22, 10)[2] - 160) <= 1);
    cui_draw_command clipped[] = {
        {.type = CUI_DRAW_CLIP_PUSH, .bounds = {6, 4, 2, 8}}, c, {.type = CUI_DRAW_CLIP_POP}};
    clipped[1].mesh.origin_x = 4;
    clipped[1].mesh.origin_y = 4;
    clipped[1].mesh.scale = 0.5f;
    list = (cui_draw_list){clipped, 3, 32, 32};
    assert(cui_sokol_render(r, &list, (cui_color){0, 0, 0, 255}));
    readback();
    assert(pixel(11, 10)[0] == 0 && abs(pixel(12, 10)[0] - 64) <= 1 && pixel(16, 10)[0] == 0);
    const cui_mesh_vertex curve[] = {{8, 8, 0, 0}, {32, 8, .5f, 0}, {32, 32, 1, 1}};
    c.mesh =
        (cui_mesh_paint){.vertices = curve, .vertex_count = 3, .scale = 1, .color = {1, 1, 1, 1}};
    c.bounds = (cui_rect){8, 8, 24, 24};
    list = (cui_draw_list){&c, 1, 64, 64};
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    unsigned partial = 0, opaque = 0;
    for (int y = 8; y < 32; y++)
        for (int x = 8; x < 32; x++) {
            partial += pixel(x, y)[3] > 0 && pixel(x, y)[3] < 255;
            opaque += pixel(x, y)[3] == 255;
        }
    assert(partial > 0 && opaque > 0);
    /* Interior fragments follow the analytic ST derivative equation. */
    for (int y = 9; y < 31; y++)
        for (int x = y + 1; x < 31; x++) {
            float st = ((x + .5f - 8) + (y + .5f - 8)) / 48;
            float t = (y + .5f - 8) / 24;
            float gradient = hypotf(st / 24, (st - 1) / 24);
            float coverage = fminf(1, fmaxf(0, .5f - (st * st - t) / gradient));
            assert(abs((int)pixel(x, y)[3] - (int)lroundf(coverage * 255)) <= 2);
        }
    const cui_mesh_vertex vertical[] = {{8, 8, 0, 0}, {32, 20, .5f, 0}, {8, 32, 1, 1}};
    c.mesh.vertices = vertical;
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    partial = 0;
    for (int y = 9; y < 31; y++)
        for (int x = 9; x < 31; x++) {
            float px = x + .5f, py = y + .5f;
            if (px - 8 >= 2 * fminf(py - 8, 32 - py) - 1)
                continue;
            float st = (py - 8) / 24, t = st - (px - 8) / 48;
            float coverage =
                fminf(1, fmaxf(0, .5f - (st * st - t) / hypotf(1.f / 48, (2 * st - 1) / 24)));
            assert(abs((int)pixel(x, y)[3] - (int)lroundf(coverage * 255)) <= 2);
            partial += pixel(x, y)[3] > 0 && pixel(x, y)[3] < 255;
        }
    assert(partial > 0);
    c.mesh.vertex_count = 2;
    assert(!cui_sokol_render(r, &list, (cui_color){255, 0, 0, 255}));
    readback();
    assert(partial > 0 && pixel(0, 0)[0] == 0);
    c.mesh.vertex_count = 3;
    c.type = (cui_draw_type)999;
    assert(!cui_sokol_render(r, &list, (cui_color){255, 0, 0, 255}));
    readback();
    assert(pixel(0, 0)[0] == 0);
    cui_mesh_vertex large[9];
    for (unsigned i = 0; i < 9; i++)
        large[i] = vertices[i % 3];
    cui_sokol *small = cui_sokol_create(
        (cui_sokol_config){.max_quads = 1, .target = {0, 64, 64}, .borrow_runtime = true});
    assert(small);
    c.type = CUI_DRAW_MESH;
    c.mesh.vertices = large;
    c.mesh.vertex_count = 9;
    assert(!cui_sokol_render(small, &list, (cui_color){255, 0, 0, 255}));
    assert(strstr(cui_sokol_error(small), "capacity"));
    cui_sokol_destroy(small);
    assert(vertices[1].x == 24 && vertices[1].s == 0);
}
#ifdef CUI_HAS_TEXT
static void record_coverage(void *user, int x, int y, int w, int h, int pitch,
                            const unsigned char *glyph) {
    unsigned char *coverage = user;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const int px = x + i, py = y + j;
            if (px < 0 || px >= 64 || py < 0 || py >= 64)
                continue;
            const unsigned ink = glyph[j * pitch + i];
            unsigned char *target = &coverage[py * 64 + px];
            *target = (unsigned char)(ink + (*target * (255 - ink) + 127) / 255);
        }
}

static int text_layout_right_edge(const unsigned char *expected) {
    int right = -1;
    readback();
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const int alpha = pixel(x, y)[3];
            assert(abs(alpha - expected[y * 64 + x]) <= 1);
            if (alpha >= 80 && x > right)
                right = x;
        }
    assert(right > 0 && right < 63);
    return right;
}

static void text_layout_pixels(cui_sokol *r, cui_font *font) {
    const cui_text_color_span span = {2, 3, {0, 0, 255, 255}};
    cui_draw_command c = {
        .type = CUI_DRAW_TEXT,
        .bounds = {1.5f, 3.5f, 29, 21},
        .font_size = 13,
        .text = CUI_STR("MM"),
        .text_source = {.paragraph = CUI_STR("XMMY"), .byte_start = 1, .byte_end = 3},
        .color = {255, 0, 0, 255}};
    const bool tracking = cui_font_text_capabilities() & CUI_TEXT_CAP_LETTER_SPACING;
    const float gaps[] = {0, 4, -3};
    for (unsigned pass = 0; pass < 3; ++pass) {
        const float density = 1 + .5f * pass;
        cui_draw_list list = {&c, 1, 64 / density, 64 / density};
        int plain_right = 0;
        for (unsigned style = 0; style < (tracking ? 3u : 1u); ++style) {
            c.text_style.letter_spacing = gaps[style];
            unsigned char expected[64 * 64] = {0};
            assert(cui_font_draw_context_line_scaled(font, c.text, c.text_source, c.font_size,
                                                     c.text_style, c.bounds.x, c.bounds.y, density,
                                                     record_coverage, expected));
            const cui_sokol_stats prior = cui_sokol_get_stats(r);
            assert(cui_sokol_render(r, &list, (cui_color){0}));
            const int right = text_layout_right_edge(expected);
            if (style) {
                assert(fabsf(right - plain_right - gaps[style] * density) <= 1);
                assert(cui_sokol_get_stats(r).misses == prior.misses);
            } else
                plain_right = right;

            if (tracking) {
                c.text_colors = &span;
                c.text_color_count = 1;
                const cui_sokol_stats warm = cui_sokol_get_stats(r);
                assert(cui_sokol_render(r, &list, (cui_color){0}));
                assert(text_layout_right_edge(expected) == right);
                assert(cui_sokol_get_stats(r).misses == warm.misses);
                unsigned red = 0, blue = 0;
                for (int y = 0; y < 64; ++y)
                    for (int x = 0; x < 64; ++x) {
                        const unsigned char *p = pixel(x, y);
                        assert(!p[1]);
                        red += p[0] > p[2] + 30;
                        blue += p[2] > p[0] + 30;
                    }
                assert(red > 7 && blue > 7);
                c.text_colors = NULL;
                c.text_color_count = 0;
            }

            cui_text_gradient_stop stops[] = {{0, {255, 0, 0, 255}}, {1, {0, 255, 0, 255}}};
            c.text_paint = (cui_text_paint){
                .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 27, .stops = stops, .stop_count = 2};
            assert(cui_sokol_render(r, &list, (cui_color){0}));
            assert(text_layout_right_edge(expected) == right);
            c.text_paint = (cui_text_paint){0};
        }
    }

    /* A nonuniform target still accepts solid text in logical coordinates. */
    cui_draw_list list = {&c, 1, 64, 32};
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    unsigned char before[sizeof(pixels)];
    memcpy(before, pixels, sizeof before);
    c.text_style.letter_spacing = NAN;
    assert(!cui_sokol_render(r, &list, (cui_color){255, 255, 255, 255}));
    readback();
    assert(!memcmp(before, pixels, sizeof before));
    if (!tracking) {
        c.text_style.letter_spacing = 1;
        assert(!cui_sokol_render(r, &list, (cui_color){0}));
        readback();
        assert(!memcmp(before, pixels, sizeof before));
    }
}

static void text_gradient_pixels(cui_sokol *r) {
    cui_text_gradient_stop stops[] = {{0, {255, 0, 0, 255}}, {1, {0, 0, 255, 255}}};
    cui_draw_command c = {
        .type = CUI_DRAW_TEXT,
        .bounds = {4, 2, 28, 32},
        .text = {"M", 1},
        .font_size = 26,
        .color = {10, 200, 15, 255},
        .text_paint = {
            .kind = CUI_TEXT_PAINT_LINEAR, .x0 = 8, .x1 = 21, .stops = stops, .stop_count = 2}};
    unsigned char full[sizeof(pixels)];
    assert(cui_sokol_interface(r).capabilities & CUI_RENDER_TEXT_LINEAR_GRADIENT);
    for (unsigned pass = 0; pass < 3; ++pass) {
        const float density = 1 + .5f * pass;
        cui_draw_list list = {&c, 1, 64 / density, 64 / density};
        if (!cui_sokol_render(r, &list, (cui_color){0})) {
            fprintf(stderr, "Gradient at %.1f×: %s\n", density, cui_sokol_error(r));
            abort();
        }
        readback();
        memcpy(full, pixels, sizeof(full));
        unsigned red = 0, blue = 0, edge = 0;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x) {
                const unsigned char *p = pixel(x, y);
                red += p[0] > p[2] + 25;
                blue += p[2] > p[0] + 25;
                edge += p[3] > 0 && p[3] < 255;
                assert(!p[1] && abs(p[0] + p[2] - p[3]) <= 2);
            }
        assert(red > 15 && blue > 15 && edge > 15);

        cui_draw_command clipped[] = {{.type = CUI_DRAW_CLIP_PUSH, .bounds = {5.25f, 4, 26, 22}},
                                      {.type = CUI_DRAW_CLIP_PUSH, .bounds = {0, 8.25f, 15.5f, 24}},
                                      c,
                                      {.type = CUI_DRAW_CLIP_POP},
                                      {.type = CUI_DRAW_CLIP_POP}};
        list.commands = clipped;
        list.count = sizeof(clipped) / sizeof(clipped[0]);
        assert(cui_sokol_render(r, &list, (cui_color){0}));
        readback();
        unsigned inside = 0, removed = 0;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x) {
                const unsigned char *p = pixel(x, y);
                const unsigned char *prior = full + (p - pixels);
                if (x >= floorf(5.25f * density) && x < ceilf(15.5f * density) &&
                    y >= floorf(8.25f * density) && y < ceilf(26 * density)) {
                    assert(!memcmp(p, prior, 4));
                    inside += p[3] != 0;
                } else {
                    assert(!p[0] && !p[1] && !p[2] && !p[3]);
                    removed += prior[3] != 0;
                }
            }
        assert(inside && removed);
    }

    stops[0].color = stops[1].color = (cui_color){0, 255, 0, 128};
    cui_draw_list list = {&c, 1, 32, 32};
    assert(cui_sokol_render(r, &list, (cui_color){64, 0, 0, 255}));
    readback();
    unsigned blended = 0;
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const unsigned char *p = pixel(x, y);
            blended += abs(p[0] - 32) <= 1 && abs(p[1] - 128) <= 1;
            assert(!p[2] && p[3] == 255);
        }
    assert(blended > 15);
    memcpy(full, pixels, sizeof(full));
    list.height = 64;
    assert(!cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    assert(!memcmp(pixels, full, sizeof(full)));

    const size_t count = 768;
    cui_draw_command *many = malloc(count * sizeof(*many));
    assert(many);
    c.font_size = 38;
    for (size_t i = 0; i < count; ++i)
        many[i] = c;
    list = (cui_draw_list){many, count, 32, 32};
    assert(!cui_sokol_render(r, &list, (cui_color){0}));
    assert(strstr(cui_sokol_error(r), "painted glyph atlas capacity"));
    free(many);
    readback();
    assert(!memcmp(pixels, full, sizeof(full)));

    c.font_size = 26;
    list = (cui_draw_list){&c, 1, 32, 32};
    assert(cui_sokol_render(r, &list, (cui_color){64, 0, 0, 255}));
    readback();
    assert(!memcmp(pixels, full, sizeof(full)));

    /* Different staging slots and the solid cache can all feed one pass. */
    stops[0].color = stops[1].color = (cui_color){255, 0, 0, 255};
    cui_text_gradient_stop blue[] = {{0, {0, 0, 255, 255}}, {1, {0, 0, 255, 255}}};
    c.font_size = 20;
    c.bounds.x = 1;
    cui_draw_command mixed[] = {c, c, c};
    mixed[1].bounds.x += 21;
    mixed[1].text_paint.stops = blue;
    mixed[2].bounds.x += 42;
    mixed[2].text_paint = (cui_text_paint){0};
    list = (cui_draw_list){mixed, sizeof(mixed) / sizeof(mixed[0]), 64, 64};
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    unsigned matched = 0;
    for (int y = 0; y < 64; ++y)
        for (int x = 1; x < 22; ++x) {
            const unsigned char *first = pixel(x, y);
            const unsigned char *second = pixel(x + 21, y);
            const unsigned char *solid = pixel(x + 42, y);
            assert(first[0] == first[3] && !first[1] && !first[2]);
            assert(second[2] == first[3] && second[3] == first[3] && !second[0] && !second[1]);
            matched += first[3] == 255 && solid[1] == 200;
        }
    assert(matched > 15);
}
#endif

static cui_font *find_font(const char *explicit_path) {
#ifdef CUI_HAS_TEXT
    if (explicit_path) {
        cui_font *font = cui_font_open(explicit_path);
        assert(font);
        return font;
    }
    const char *paths[] = {getenv("CUI_TEST_FONT"), "/usr/share/fonts/noto/NotoSans-Regular.ttf",
                           "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                           "/usr/share/fonts/TTF/DejaVuSans.ttf"};
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++)
        if (paths[i]) {
            cui_font *f = cui_font_open(paths[i]);
            if (f)
                return f;
        }
#else
    (void)explicit_path;
#endif
    return NULL;
}
int main(int argc, char **argv) {
    const bool text_gradient = argc == 3 && !strcmp(argv[1], "--text-gradient");
    const bool text_layout = argc == 3 && !strcmp(argv[1], "--text-layout");
    assert(argc == 1 || text_gradient || text_layout);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SKIP SDL video: %s\n", SDL_GetError());
        return 77;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_Window *window =
        SDL_CreateWindow("CUI Sokol readback test", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    SDL_GLContext gl = window ? SDL_GL_CreateContext(window) : NULL;
    if (!gl) {
        fprintf(stderr, "SKIP GL context: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 77;
    }
    /* A dedicated RGBA8 FBO makes readback independent of window-manager size. */
    GLuint fbo, texture;
    glGenFramebuffers(1, &fbo);
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    cui_font *font = find_font(argc == 3 ? argv[2] : NULL);
    cui_sokol *r = cui_sokol_create(
        (cui_sokol_config){.font = font, .max_quads = 1024, .target = {fbo, 64, 64}});
    assert(r);
#ifdef CUI_HAS_TEXT
    if (text_gradient)
        text_gradient_pixels(r);
    if (text_layout)
        text_layout_pixels(r, font);
#endif
    mesh_pixels(r);
    cui_draw_command commands[] = {
        {.type = CUI_DRAW_RECT, .bounds = {0, 0, 64, 64}, .color = {255, 0, 0, 128}},
        {.type = CUI_DRAW_CLIP_PUSH, .bounds = {10, 10, 30, 30}},
        {.type = CUI_DRAW_CLIP_PUSH, .bounds = {20, 0, 30, 30}},
        {.type = CUI_DRAW_RECT, .bounds = {0, 0, 64, 64}, .color = {0, 255, 0, 255}},
        {.type = CUI_DRAW_CLIP_POP},
        {.type = CUI_DRAW_CLIP_POP}};
    cui_draw_list list = {commands, 6, 64, 64};
    assert(cui_sokol_render(r, &list, (cui_color){0, 0, 255, 255}));
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    readback();
    assert(abs((int)pixel(0, 0)[0] - 128) <= 1 && abs((int)pixel(0, 0)[2] - 127) <= 1 &&
           pixel(0, 0)[3] == 255);
    assert(pixel(20, 10)[1] == 255);
    assert(pixel(19, 10)[1] == 0);
    assert(pixel(20, 30)[1] == 0);
    /* Logical coordinates scale into physical framebuffer scissors. */
    cui_draw_command scaled[] = {
        {.type = CUI_DRAW_RECT, .bounds = {0, 0, 32, 32}, .color = {255, 255, 255, 255}},
        {.type = CUI_DRAW_CLIP_PUSH, .bounds = {4, 4, 4, 4}},
        {.type = CUI_DRAW_RECT, .bounds = {0, 0, 32, 32}, .color = {0, 255, 0, 255}},
        {.type = CUI_DRAW_CLIP_POP}};
    cui_draw_list scaled_list = {scaled, 4, 32, 32};
    assert(cui_sokol_render(r, &scaled_list, (cui_color){0}));
    readback();
    assert(pixel(8, 8)[0] == 0 && pixel(8, 8)[1] == 255 && pixel(7, 8)[0] == 255);
    assert(pixel(15, 15)[0] == 0 && pixel(16, 15)[0] == 255);
    /* Borrowed adapters leave runtime ownership and commit with the host. */
    cui_sokol *borrowed = cui_sokol_create(
        (cui_sokol_config){.max_quads = 1, .target = {fbo, 64, 64}, .borrow_runtime = true});
    assert(borrowed);
    cui_draw_list one = {commands, 1, 64, 64};
    assert(cui_sokol_render(borrowed, &one, (cui_color){0}));
    assert(!cui_sokol_render(borrowed, &one, (cui_color){0}));
    sg_commit();
    assert(!cui_sokol_render(borrowed, &scaled_list, (cui_color){0}));
    cui_sokol_destroy(borrowed);
    assert(sg_isvalid());
    commands[0] = (cui_draw_command){.type = CUI_DRAW_RECT,
                                     .bounds = {8, 8, 48, 48},
                                     .radius = 24,
                                     .color = {255, 255, 255, 255}};
    list.count = 1;
    assert(cui_sokol_render(r, &list, (cui_color){0, 0, 0, 0}));
    readback();
    assert(pixel(8, 8)[3] == 0 && pixel(32, 32)[3] == 255);
    commands[0] = (cui_draw_command){.type = CUI_DRAW_BORDER,
                                     .bounds = {8, 8, 48, 48},
                                     .radius = 8,
                                     .stroke = 3,
                                     .color = {255, 255, 255, 255}};
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    assert(pixel(32, 9)[3] == 255 && pixel(32, 32)[3] == 0);
    commands[0] = (cui_draw_command){.type = CUI_DRAW_RECT,
                                     .bounds = {8, 8, 48, 48},
                                     .color = {255, 0, 0, 128},
                                     .custom_corners = true,
                                     .corner_radii = {12, 0, 0, 6},
                                     .custom_border_edges = true,
                                     .border_edges = {0, 4, 2, 6}};
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    assert(pixel(8, 8)[3] == 0 && abs((int)pixel(55, 8)[3] - 128) <= 1 &&
           abs((int)pixel(8, 55)[3] - 128) <= 1 && pixel(55, 55)[3] == 0);
    commands[0].type = CUI_DRAW_BORDER;
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    assert(pixel(8, 32)[3] == 0 && abs((int)pixel(54, 32)[3] - 128) <= 1 &&
           abs((int)pixel(32, 8)[3] - 128) <= 1 && abs((int)pixel(32, 54)[3] - 128) <= 1 &&
           pixel(32, 32)[3] == 0);
    cui_draw_command shape_clip[] = {{.type = CUI_DRAW_CLIP_PUSH, .bounds = {32, 0, 32, 64}},
                                     commands[0],
                                     {.type = CUI_DRAW_CLIP_POP}};
    cui_draw_list shape_clip_list = {shape_clip, 3, 64, 64};
    assert(cui_sokol_render(r, &shape_clip_list, (cui_color){0}));
    readback();
    assert(pixel(20, 8)[3] == 0 && abs((int)pixel(40, 8)[3] - 128) <= 1);
    commands[0].border_edges = (cui_border_edges){0};
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    for (size_t i = 3; i < sizeof(pixels); i += 4)
        assert(pixels[i] == 0);
    commands[0].type = CUI_DRAW_CLIP_POP;
    assert(!cui_sokol_render(r, &list, (cui_color){0}));
    commands[0] = (cui_draw_command){.type = CUI_DRAW_RECT, .bounds = {NAN, 0, 10, 10}};
    assert(!cui_sokol_render(r, &list, (cui_color){0}));
#ifdef CUI_HAS_TEXT
    if (font) {
        commands[0] = (cui_draw_command){.type = CUI_DRAW_TEXT,
                                         .bounds = {0, 0, 64, 30},
                                         .font_size = 18,
                                         .color = {255, 255, 255, 255},
                                         .text = {"office", 6}};
        assert(cui_sokol_render(r, &list, (cui_color){0}));
        readback();
        unsigned coverage = 0;
        for (size_t i = 0; i < sizeof(pixels); i += 4)
            coverage += pixels[i + 3] > 0;
        assert(coverage > 0);
        cui_sokol_stats before = cui_sokol_get_stats(r);
        commands[0].color = (cui_color){20, 40, 200, 255};
        assert(cui_sokol_render(r, &list, (cui_color){0}));
        cui_sokol_stats after = cui_sokol_get_stats(r);
        assert(after.misses == before.misses && after.hits > before.hits);
        assert(after.entries <= 256 && after.coverage_bytes <= 4u * 1024u * 1024u);
        for (unsigned size = 8; size < 80; size++) {
            commands[0].font_size = (float)size;
            assert(cui_sokol_render(r, &list, (cui_color){0}));
        }
        cui_sokol_stats stressed = cui_sokol_get_stats(r);
        assert(stressed.misses > 256 && stressed.entries <= 256 &&
               stressed.coverage_bytes <= 4u * 1024u * 1024u);
        puts("Sokol shaped text pixel readback, cache tint reuse and eviction passed");
    } else
        puts("text readback skipped: no test font found");
#endif
    commands[0] = (cui_draw_command){
        .type = CUI_DRAW_RECT, .bounds = {0, 0, 1, 1}, .color = {20, 40, 60, 128}};
    assert(cui_sokol_render(r, &list, (cui_color){0}));
    readback();
    assert(abs((int)pixel(0, 0)[3] - 128) <= 1);
    printf("Sokol GLCORE; vendor=%s; renderer=%s; nested clip, blend, rounded "
           "geometry/readback and runtime ownership passed\n",
           glGetString(GL_VENDOR), glGetString(GL_RENDERER));
    bitmap_pixels(r);
    cui_sokol_destroy(r);
    assert(!sg_isvalid());
#ifdef CUI_HAS_TEXT
    cui_font_close(font);
#endif
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &texture);
    SDL_GL_DestroyContext(gl);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
