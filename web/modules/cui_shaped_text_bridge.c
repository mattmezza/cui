/* SPDX-License-Identifier: MIT */
#include "cui_shaped_text_bridge.h"
#include "../../backends/common/cui_cpu_v2_paint_internal.h"

#define TILE_BYTES ((size_t)4 * 1024 * 1024)
#define GLYPH_PAINT_PIXELS ((size_t)4 * 1024 * 1024)

static void *text_allocate(void *user, size_t bytes) {
    (void)user;
    return malloc(bytes);
}

static void text_release(void *user, void *data) {
    (void)user;
    free(data);
}

void cui_canvas_text_release(cui_canvas_text_tile *tile) {
    if (tile) {
        free(tile->pixels);
        *tile = (cui_canvas_text_tile){0};
    }
}

static cui_error text_tile_cover(cui_cpu_v2_surface *surface, cui_cpu_v2_text_range range,
                                 cui_cpu_v2_glyph_cover *bounds) {
    size_t pixels = 0;
    bool has_ink = false;
    for (const cui_text_recorded_glyph_internal *g = range.first; g; g = g->next) {
        cui_cpu_v2_glyph_cover cover;
        if (!cui_cpu_v2_glyph_query(g, surface, &cover))
            return CUI_ERROR_INVALID_ACTION;
        if (cover.x1 <= cover.x0 || cover.y1 <= cover.y0)
            continue;
        if (!cui_cpu_v2_add(&pixels, (size_t)(cover.x1 - cover.x0) * (cover.y1 - cover.y0),
                            GLYPH_PAINT_PIXELS))
            return CUI_ERROR_CAPACITY;
        if (!has_ink) {
            *bounds = cover;
            has_ink = true;
            continue;
        }
        if (cover.x0 < bounds->x0)
            bounds->x0 = cover.x0;
        if (cover.x1 > bounds->x1)
            bounds->x1 = cover.x1;
        if (cover.y0 < bounds->y0)
            bounds->y0 = cover.y0;
        if (cover.y1 > bounds->y1)
            bounds->y1 = cover.y1;
    }
    return CUI_OK;
}

static cui_error text_tile_paint(cui_canvas_text_tile *tile, cui_cpu_v2_surface *surface,
                                 cui_cpu_v2_text_range range, cui_cpu_v2_glyph_cover bounds,
                                 size_t limit) {
    const unsigned width = (unsigned)(bounds.x1 - bounds.x0);
    const unsigned height = (unsigned)(bounds.y1 - bounds.y0);
    if (!width || !height)
        return CUI_OK;
    const size_t bytes = (size_t)width * height * 4;
    if (bytes > limit || bytes > TILE_BYTES)
        return CUI_ERROR_CAPACITY;
    if (bytes > tile->capacity) {
        unsigned char *pixels = realloc(tile->pixels, bytes);
        if (!pixels)
            return CUI_ERROR_CAPACITY;
        tile->pixels = pixels;
        tile->capacity = bytes;
    }
    memset(tile->pixels, 0, bytes);
    cui_render_v2_options options = *surface->options;
    options.viewport_width = width;
    options.viewport_height = height;
    options.origin_x = -bounds.x0;
    options.origin_y = -bounds.y0;
    cui_cpu_v2_surface cropped = {
        .pixels = tile->pixels, .options = &options, .clip = surface->clip};
    cui_cpu_v2_text_paint(&cropped, range);
    tile->x = (unsigned)bounds.x0;
    tile->y = (unsigned)bounds.y0;
    tile->width = width;
    tile->height = height;
    return CUI_OK;
}

cui_error cui_canvas_text_prepare(cui_canvas_text_tile *tile, cui_font *font,
                                  const cui_draw_command *command, unsigned width, unsigned height,
                                  float scale, double left, double top, double right, double bottom,
                                  size_t limit) {
    if (!tile)
        return CUI_ERROR_INVALID_ACTION;
    tile->x = tile->y = tile->width = tile->height = 0;
    if (!font || !command || command->type != CUI_DRAW_TEXT || width > 16384 || height > 16384 ||
        !isfinite(scale) || scale < 1.f / 65536 || scale > 16 || !isfinite(left) ||
        !isfinite(top) || !isfinite(right) || !isfinite(bottom))
        return CUI_ERROR_INVALID_ACTION;
    if (!width || !height || left >= right || top >= bottom)
        return CUI_OK;
    cui_text_owner_internal owner = {.allocate = text_allocate,
                                     .release = text_release,
                                     .cpu_limit = 8u * 1024 * 1024,
                                     .metadata_limit = 512u * 1024,
                                     .populate_glyph_cache = true};
    cui_text_prepare_session session = {.owner = &owner};
    if (!cui_text_prepare_line(&session, font, command, fmaxf(1, scale))) {
        cui_text_prepare_session_end(&session);
        return owner.error == CUI_OK ? CUI_ERROR_INVALID_ACTION : owner.error;
    }
    const cui_render_v2_options options = {
        .viewport_width = width, .viewport_height = height, .scale_x = scale, .scale_y = scale};
    cui_cpu_v2_surface surface = {.options = &options, .clip = {left, top, right, bottom}};
    cui_cpu_v2_text_range range = {session.first, session.last};
    cui_cpu_v2_glyph_cover bounds = {0};
    cui_error error = text_tile_cover(&surface, range, &bounds);
    if (error == CUI_OK)
        error = text_tile_paint(tile, &surface, range, bounds, limit);
    cui_text_prepare_session_end(&session);
    return error;
}
