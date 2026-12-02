/* SPDX-License-Identifier: MIT */
#include "../../src/core/cui_text_paint_internal.h"
#include "cui/cui_sdl_gpu.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 192, HEIGHT = 144, RGB_BYTES = WIDTH * HEIGHT * 3 };
static const cui_color clear = {27, 44, 69, 255};

static void capture(cui_sdl_gpu *gpu, unsigned char *pixels) {
    const char *path = "sdl-gpu-gradient.ppm";
    assert(cui_sdl_gpu_save_ppm(gpu, path));
    FILE *f = fopen(path, "rb");
    assert(f);
    unsigned w, h, max;
    assert(fscanf(f, "P6 %u %u %u", &w, &h, &max) == 3 && w == WIDTH && h == HEIGHT && max == 255);
    assert(fgetc(f) == '\n' && fread(pixels, 1, RGB_BYTES, f) == RGB_BYTES);
    assert(!fclose(f) && !remove(path));
}

typedef struct {
    unsigned char *pixels;
    const cui_draw_command *command;
    float scale;
    SDL_Rect clip;
} reference_text;

static void reference_glyph(void *user, int x, int y, int w, int h, int pitch,
                            const unsigned char *coverage) {
    const reference_text *r = user;
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const SDL_Point at = {x + i, y + j};
            if (!SDL_PointInRect(&at, &r->clip))
                continue;
            const cui_text_paint *paint = &r->command->text_paint;
            const cui_color color =
                paint->kind == CUI_TEXT_PAINT_LINEAR
                    ? cui_text_paint_sample(*paint, (at.x + .5) / r->scale, (at.y + .5) / r->scale)
                    : r->command->color;
            const double alpha = color.a / 255.0 * coverage[j * pitch + i] / 255.0;
            unsigned char *p = r->pixels + (at.y * WIDTH + at.x) * 3;
            const uint8_t rgb[] = {color.r, color.g, color.b};
            for (size_t channel = 0; channel < 3; channel++)
                p[channel] = (unsigned char)lround(rgb[channel] * alpha + p[channel] * (1 - alpha));
        }
    }
}

static void reference_line(cui_font *font, const cui_draw_command *cmd, float scale, SDL_Rect clip,
                           unsigned char *pixels) {
    reference_text r = {pixels, cmd, scale, clip};
    assert(cui_font_draw_context_line_scaled(font, cmd->text, cmd->text_source, cmd->font_size,
                                             cmd->text_style, cmd->bounds.x, cmd->bounds.y, scale,
                                             reference_glyph, &r));
}

static void test_pixels(cui_sdl_gpu *gpu, cui_font *font) {
    /* A hard edge bisects the H at a physical pixel center at 1x. Transparent
       red to opaque blue verifies premultiplied stop interpolation. */
    cui_text_gradient_stop rich[] = {{0, {255, 0, 0, 0}},       {.34f, {0, 0, 255, 180}},
                                     {.5f, {0, 0, 255, 255}},   {.5f, {0, 241, 97, 255}},
                                     {.6f, {18, 245, 0, 248}},  {.74f, {252, 138, 35, 162}},
                                     {.85f, {245, 92, 24, 98}}, {1, {250, 45, 59, 0}}};
    const cui_text_gradient_stop simple[] = {{0, {250, 70, 165, 215}}, {1, {14, 146, 242, 255}}};
    cui_draw_command commands[] = {{.type = CUI_DRAW_CLIP_PUSH, .bounds = {4, 4, 70, 38}},
                                   {.type = CUI_DRAW_CLIP_PUSH, .bounds = {8, 8, 64, 30}},
                                   {.type = CUI_DRAW_TEXT,
                                    .text = {"HHH", 3},
                                    .bounds = {6.25f, 4.5f, 86, 38},
                                    .font_size = 34,
                                    .text_paint = {.kind = CUI_TEXT_PAINT_LINEAR,
                                                   .x0 = .5f,
                                                   .x1 = 32.5f,
                                                   .stops = rich,
                                                   .stop_count = 8}},
                                   {.type = CUI_DRAW_CLIP_POP},
                                   {.type = CUI_DRAW_CLIP_POP},
                                   {.type = CUI_DRAW_TEXT,
                                    .text = {"H", 1},
                                    .bounds = {12, 39, 38, 32},
                                    .font_size = 27,
                                    .color = {230, 120, 25, 197},
                                    .text_paint = {.kind = CUI_TEXT_PAINT_LINEAR,
                                                   .x0 = 32,
                                                   .y0 = 59,
                                                   .x1 = 10,
                                                   .y1 = 39,
                                                   .stops = simple,
                                                   .stop_count = 2}}};
    cui_draw_command *first = &commands[2], *second = &commands[5];
    const cui_text_paint diagonal = second->text_paint;
    if (cui_font_text_capabilities() & CUI_TEXT_CAP_LETTER_SPACING) {
        first->text_source = (cui_text_line_source){first->text, 0, first->text.length};
        first->text_style.letter_spacing = 3;
    }
    unsigned char *pixels = malloc(RGB_BYTES), *reference = malloc(RGB_BYTES);
    assert(pixels && reference);
    const float scales[] = {1, 1.5f, 2};
    for (size_t i = 0; i < sizeof(scales) / sizeof(*scales); ++i) {
        const float scale = scales[i];
        const cui_draw_list list = {commands, 6, WIDTH / scale, HEIGHT / scale};
        const SDL_Rect clipped = {(int)(8 * scale), (int)(8 * scale), (int)(64 * scale),
                                  (int)(30 * scale)};
        const SDL_Rect target = {0, 0, WIDTH, HEIGHT};
        for (int mode = 0; mode < 3; ++mode) {
            second->text_paint = diagonal;
            if (mode == 1) {
                second->text_paint.x1 = diagonal.x0;
                second->text_paint.y1 = diagonal.y0;
            } else if (mode == 2) {
                second->text_paint = (cui_text_paint){0};
            }
            for (size_t p = 0; p < RGB_BYTES; p += 3) {
                reference[p] = clear.r;
                reference[p + 1] = clear.g;
                reference[p + 2] = clear.b;
            }
            reference_line(font, first, scale, clipped, reference);
            reference_line(font, second, scale, target, reference);
            assert(cui_sdl_gpu_render(gpu, &list, clear));
            capture(gpu, pixels);
            size_t painted = 0;
            for (size_t p = 0; p < RGB_BYTES; p++) {
                if (abs(pixels[p] - reference[p]) > 2) {
                    fprintf(stderr, "scale %.1f mode %d (%zu,%zu) channel %zu: GPU %u, CPU %u\n",
                            scale, mode, (p / 3) % WIDTH, p / (3 * WIDTH), p % 3, pixels[p],
                            reference[p]);
                    assert(false);
                }
                painted += pixels[p] != (p % 3 == 0 ? clear.r : p % 3 == 1 ? clear.g : clear.b);
            }
            assert(painted > 500);
        }
        rich[1].position = -1;
        assert(!cui_sdl_gpu_render(gpu, &list, (cui_color){0}));
        capture(gpu, reference);
        assert(!memcmp(reference, pixels, RGB_BYTES));
        rich[1].position = .34f;
    }
    free(pixels);
    free(reference);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    /* Offscreen SDL can present via a headless Vulkan swapchain. Never fall
       back to a desktop window when this driver or extension is unavailable. */
    if (!SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE) ||
        !SDL_Init(SDL_INIT_VIDEO)) {
        printf("SDL offscreen video unavailable: %s\n", SDL_GetError());
        return 77;
    }
    assert(!strcmp(SDL_GetCurrentVideoDriver(), "offscreen"));
    SDL_GPUDevice *device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, true, "vulkan");
    SDL_Window *window = SDL_CreateWindow("CUI offscreen gradient", WIDTH, HEIGHT, 0);
    if (!device || !window || !SDL_ClaimWindowForGPUDevice(device, window)) {
        printf("Offscreen Vulkan swapchain unavailable: %s\n", SDL_GetError());
        if (window)
            SDL_DestroyWindow(window);
        if (device)
            SDL_DestroyGPUDevice(device);
        SDL_Quit();
        return 77;
    }
    cui_font *font = cui_font_open(argv[1]);
    assert(font);
    cui_sdl_gpu *gpu = cui_sdl_gpu_create(device, window, font);
    assert(gpu && (cui_sdl_gpu_interface(gpu).capabilities & CUI_RENDER_TEXT_LINEAR_GRADIENT));
    test_pixels(gpu, font);
    puts("SDL_GPU offscreen Vulkan gradient pixels match the native glyph raster");
    cui_sdl_gpu_destroy(gpu);
    cui_font_close(font);
    SDL_ReleaseWindowFromGPUDevice(device, window);
    SDL_DestroyWindow(window);
    SDL_DestroyGPUDevice(device);
    SDL_Quit();
    return 0;
}
