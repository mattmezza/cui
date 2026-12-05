/* SPDX-License-Identifier: MIT */
#ifndef CUI_SHAPED_TEXT_BRIDGE_H
#define CUI_SHAPED_TEXT_BRIDGE_H
#include "cui/cui_text.h"

typedef struct {
    unsigned x, y, width, height;
    double ink[4];
    unsigned char *pixels;
    size_t capacity;
} cui_canvas_text_tile;

enum { CUI_CANVAS_TEXT_KEY_CAPACITY = 2048 };
/* Exact paint identity for reuse with the same font set, density and ink clip.
 * Zero means the command should use the uncached preparation path. */
size_t cui_canvas_text_key(unsigned char *, const cui_draw_command *);

/* The tile owns one reusable straight RGBA8 image. The clip uses logical
 * edges in gallery coordinates. The tile uses physical viewport coordinates.
 * A nonempty tile also reports conservative logical ink edges before clipping.
 * A successful empty command and any failure set width and height to zero. */
cui_error cui_canvas_text_prepare(cui_canvas_text_tile *, cui_font *, const cui_draw_command *,
                                  unsigned width, unsigned height, float scale, double left,
                                  double top, double right, double bottom, size_t byte_limit);
void cui_canvas_text_release(cui_canvas_text_tile *);
#endif
