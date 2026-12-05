/* SPDX-License-Identifier: MIT */
#ifndef CUI_SHAPED_TEXT_BRIDGE_H
#define CUI_SHAPED_TEXT_BRIDGE_H
#include "cui/cui_text.h"

typedef struct {
    unsigned x, y, width, height;
    unsigned char *pixels;
    size_t capacity;
} cui_canvas_text_tile;

/* The tile owns one reusable straight RGBA8 image. The clip uses logical
 * edges in gallery coordinates. The tile uses physical viewport coordinates.
 * A successful empty command and any failure set width and height to zero. */
cui_error cui_canvas_text_prepare(cui_canvas_text_tile *, cui_font *, const cui_draw_command *,
                                  unsigned width, unsigned height, float scale, double left,
                                  double top, double right, double bottom, size_t byte_limit);
void cui_canvas_text_release(cui_canvas_text_tile *);
#endif
