/* SPDX-License-Identifier: MIT */
#include "cui_shaped_text_bridge.h"
#include "../../backends/common/cui_cpu_v2_paint_internal.h"

#define TILE_BYTES ((size_t)4 * 1024 * 1024)
#define GLYPH_PAINT_PIXELS ((size_t)4 * 1024 * 1024)

typedef struct {
    unsigned char *bytes;
    size_t size;
} text_key;

static bool text_key_copy(text_key *key, const void *data, size_t size) {
    if (size > CUI_CANVAS_TEXT_KEY_CAPACITY - key->size || (size && !data))
        return false;
    if (size)
        memcpy(key->bytes + key->size, data, size);
    key->size += size;
    return true;
}

static bool text_key_color(text_key *key, cui_color color) {
    const uint8_t rgba[] = {color.r, color.g, color.b, color.a};
    return text_key_copy(key, rgba, sizeof rgba);
}

size_t cui_canvas_text_key(unsigned char *bytes, const cui_draw_command *command) {
    if (!bytes || !command || command->type != CUI_DRAW_TEXT)
        return 0;
    const cui_text_style style = command->text_style;
    const cui_text_paint paint = command->text_paint;
    const cui_text_line_source source = command->text_source;
    if (command->text_color_count > 64 || paint.stop_count > 8 ||
        (command->text_color_count && !command->text_colors) || (paint.stop_count && !paint.stops))
        return 0;
    /* Copy scalar fields and byte ranges explicitly. Draw commands and their
     * shape inputs borrow storage that becomes invalid after the next frame. */
    /* Preparation positions an already laid-out line at (x, y). Its layout
     * dimensions are unused, and the resolved paint carries its own anchors. */
    const float values[] = {
        command->bounds.x, command->bounds.y, command->font_size, style.letter_spacing,
        paint.x0,          paint.y0,          paint.x1,           paint.y1};
    const uint32_t flags[] = {
        style.family,         (uint32_t)style.weight,     style.italic,
        style.monospace,      command->text.data != NULL, source.paragraph.data != NULL,
        (uint32_t)paint.kind, (uint32_t)paint.anchor};
    const size_t ranges[] = {command->text.length, source.paragraph.length,   source.byte_start,
                             source.byte_end,      command->text_color_count, paint.stop_count};
    text_key key = {bytes, 0};
    if (!text_key_copy(&key, values, sizeof values) || !text_key_copy(&key, flags, sizeof flags) ||
        !text_key_copy(&key, ranges, sizeof ranges) || !text_key_color(&key, command->color) ||
        !text_key_color(&key, paint.color) ||
        !text_key_copy(&key, command->text.data, command->text.length) ||
        !text_key_copy(&key, source.paragraph.data, source.paragraph.length))
        return 0;
    for (size_t i = 0; i < command->text_color_count; ++i) {
        const cui_text_color_span *span = &command->text_colors[i];
        const size_t offsets[] = {span->byte_start, span->byte_end};
        if (!text_key_copy(&key, offsets, sizeof offsets) || !text_key_color(&key, span->color))
            return 0;
    }
    for (size_t i = 0; i < paint.stop_count; ++i) {
        const cui_text_gradient_stop *stop = &paint.stops[i];
        if (!text_key_copy(&key, &stop->position, sizeof stop->position) ||
            !text_key_color(&key, stop->color))
            return 0;
    }
    return key.size;
}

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
                                 cui_cpu_v2_glyph_cover *bounds, cui_cpu_v2_clip *ink) {
    size_t pixels = 0;
    bool has_ink = false;
    for (const cui_text_recorded_glyph_internal *g = range.first; g; g = g->next) {
        cui_cpu_v2_glyph_cover cover;
        if (!cui_cpu_v2_glyph_query(g, surface, &cover))
            return CUI_ERROR_INVALID_ACTION;
        /* Include every glyph, even those entirely outside the current clip.
         * One source pixel beyond its bitmap includes the bilinear support. */
        const double density = g->source_density;
        ink->left = fmin(ink->left, (g->x - 1.0) / density);
        ink->top = fmin(ink->top, (g->y - 1.0) / density);
        ink->right = fmax(ink->right, (g->x + 1.0 + g->width) / density);
        ink->bottom = fmax(ink->bottom, (g->y + 1.0 + g->height) / density);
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
    cui_cpu_v2_clip ink = {INFINITY, INFINITY, -INFINITY, -INFINITY};
    cui_error error = text_tile_cover(&surface, range, &bounds, &ink);
    if (error == CUI_OK)
        error = text_tile_paint(tile, &surface, range, bounds, limit);
    if (tile->width && tile->height) {
        /* Roundoff and the raster loop's floor/ceil cannot expose samples
         * beyond one more physical pixel on each side. */
        const double pad = 1.0 / scale;
        tile->ink[0] = ink.left - pad;
        tile->ink[1] = ink.top - pad;
        tile->ink[2] = ink.right + pad;
        tile->ink[3] = ink.bottom + pad;
    }
    cui_text_prepare_session_end(&session);
    return error;
}
