/* SPDX-License-Identifier: MIT */
#include "cui/cui_text_view.h"
#include "../base/cui_text_view_layout_internal.h"
#include "../core/cui_column_width_internal.h"
#include "../core/cui_focus_entry_internal.h"
#include "../core/cui_layout_bounds_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui/cui_components.h"
#include "cui_scroll_private.h"
#include "cui_text_defaults_internal.h"
#include "cui_text_view_private.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
cui_text_view_style cui_text_view_style_default(void) {
    return (cui_text_view_style){.foreground = {24, 24, 27, 255},
                                 .muted = {113, 113, 122, 255},
                                 .link = {37, 99, 235, 255},
                                 .selection = {59, 130, 246, 80},
                                 .code_background = {244, 244, 245, 255},
                                 .border = {228, 228, 231, 255},
                                 .mark = {255, 220, 0, 100},
                                 .table_background = {255, 255, 255, 255},
                                 .font_size = 14,
                                 .line_height = 20,
                                 .paragraph_gap = 16};
}
cui_text_view_style cui_text_view_style_from_theme(const cui_theme *t) {
    if (!t)
        return cui_text_view_style_default();
    return (cui_text_view_style){.foreground = t->text,
                                 .muted = t->muted,
                                 .link = t->primary,
                                 .selection = t->selection,
                                 .code_background = t->accent,
                                 .border = t->border,
                                 .mark = t->warning,
                                 .table_background = t->surface,
                                 .font_size = t->font_size * .875f,
                                 .line_height = t->font_size * 1.25f,
                                 .paragraph_gap = t->font_size};
}
cui_text_view_options cui_text_view_default(void) {
    return (cui_text_view_options){.width = -1,
                                   .height = -1,
                                   .selectable = true,
                                   .code_actions_height = 32,
                                   .table_actions_height = 32};
}
typedef struct {
    cui_text_view_style style;
    cui_text_style face;
    uint32_t code_family;
    char *link_label_buffer;
    cui_text_color_span *colors;
    size_t color_capacity;
} cui_text_view_presentation;

typedef struct {
    cui_context *ui;
    const cui_text_view_state *document;
    cui_text_style face;
    uint32_t code_family;
    bool combine_clusters, contextual_lines;
    size_t color_capacity, context_bytes_remaining;
} cui_text_view_measurement;

static cui_text_style cui_text_view_text_style(cui_text_style face, uint32_t code_family,
                                               unsigned flags) {
    const cui_text_weight weight = flags & CUI_TEXT_VIEW_BOLD       ? CUI_TEXT_WEIGHT_BOLD
                                   : flags & CUI_TEXT_VIEW_SEMIBOLD ? CUI_TEXT_WEIGHT_SEMIBOLD
                                   : flags & CUI_TEXT_VIEW_MEDIUM   ? CUI_TEXT_WEIGHT_MEDIUM
                                                                    : CUI_TEXT_WEIGHT_NORMAL;
    if (weight != CUI_TEXT_WEIGHT_NORMAL &&
        cui_text_weight_number(weight) > cui_text_weight_number(face.weight))
        face.weight = weight;
    face.italic |= (flags & CUI_TEXT_VIEW_ITALIC) != 0;
    if (flags & CUI_TEXT_VIEW_CODE) {
        face.family = code_family;
        face.monospace = true;
    }
    return face;
}
static cui_size cui_text_view_core_measure(void *user, cui_str text, float font, unsigned flags) {
    const cui_text_view_measurement *measure = user;
    return cui_measure_text_ex(
        measure->ui, text, font,
        cui_text_view_text_style(measure->face, measure->code_family, flags));
}
static bool cui_text_view_core_font_metrics(void *user, float font, unsigned flags,
                                            cui_font_metrics *out) {
    const cui_text_view_measurement *measure = user;
    return cui_measure_font_metrics(
        measure->ui, font, cui_text_view_text_style(measure->face, measure->code_family, flags),
        out);
}
/* Keep the interaction rect at the laid-out line position. Only move ink. */
static float cui_text_view_ink_offset(cui_context *ui, cui_str line,
                                      const cui_text_view_glyph *glyph,
                                      const cui_text_view_block *block,
                                      cui_text_view_presentation p, cui_text_style face) {
    float baseline;
    if (!cui_measure_text_line_baseline(ui, line, glyph->font_size, glyph->line_height, face,
                                        &baseline))
        return 0;
    unsigned flags = cui_text_view_block_flags(block);
    float size = glyph->font_size;
    if ((glyph->flags & CUI_TEXT_VIEW_CODE) && !(flags & CUI_TEXT_VIEW_CODE))
        size /= .875f;
    cui_font_metrics body;
    if (!cui_measure_font_metrics(ui, size, cui_text_view_text_style(p.face, p.code_family, flags),
                                  &body) ||
        body.ascent + body.descent > 10000000 || body.line_height > 10000000)
        return 0;
    return (glyph->line_height - body.ascent - body.descent) * .5f + body.ascent - baseline;
}
static cui_str cui_text_view_slice(cui_str s, cui_text_view_range r) {
    return r.begin <= r.end && r.end <= s.length ? (cui_str){s.data + r.begin, r.end - r.begin}
                                                 : (cui_str){0};
}
typedef struct {
    cui_text_view_range scope, paragraph;
    size_t next;
    bool directional, checked, admitted;
} cui_text_view_paragraph_cursor;

static cui_text_line_source cui_text_view_paragraph_source(cui_str text, cui_text_view_range scope,
                                                           cui_text_view_paragraph_cursor *cursor,
                                                           size_t begin, size_t end) {
    if (cursor->scope.begin != scope.begin || cursor->scope.end != scope.end)
        *cursor = (cui_text_view_paragraph_cursor){.scope = scope, .next = scope.begin};
    text.length = scope.end;
    while (cursor->paragraph.end <= begin && cursor->next < scope.end) {
        cursor->paragraph.begin = cursor->next;
        cursor->paragraph.end =
            cui_core_text_paragraph_end(text, cursor->next, &cursor->next, &cursor->directional);
        cursor->checked = false;
    }
    const cui_text_view_range range = cursor->paragraph;
    if (!cursor->directional || begin < range.begin || end > range.end)
        return (cui_text_line_source){0};
    return (cui_text_line_source){cui_text_view_slice(text, range), begin - range.begin,
                                  end - range.begin};
}

/* When two boundary grids differ, end a hit cell only at a boundary of
 * both. This keeps both a ligature and an extended grapheme intact. */
static size_t cui_text_view_combine_cells(cui_text_view_glyph *glyphs,
                                          const cui_text_selection_rect *rects, size_t count,
                                          bool rtl) {
    const size_t start = glyphs[0].text.begin;
    const float origin = glyphs[0].bounds.x;
    const cui_text_selection_rect *cluster = rtl ? rects + count - 1 : rects;
    const int step = rtl ? -1 : 1;
    size_t written = 0, glyph = 0, consumed = 0;
    while (consumed < count) {
        const cui_rect first = cluster->bounds;
        cui_text_view_glyph cell = glyphs[glyph];
        while (glyphs[glyph].text.end - start != cluster->byte_end) {
            if (glyphs[glyph].text.end - start < cluster->byte_end)
                ++glyph;
            else {
                cluster += step;
                ++consumed;
            }
        }
        const cui_rect last = cluster->bounds;
        const float left = rtl ? last.x : first.x;
        const float right = rtl ? first.x + first.w : last.x + last.w;
        cell.text.end = glyphs[glyph++].text.end;
        cell.bounds.x = origin + left;
        cell.bounds.w = fmaxf(0, right - left);
        if (rtl)
            cell.flags |= CUI_TEXT_VIEW_GLYPH_RTL;
        glyphs[written++] = cell;
        if (++consumed < count)
            cluster += step;
    }
    return written;
}

typedef enum {
    CUI_TEXT_VIEW_UNKNOWN,
    CUI_TEXT_VIEW_LTR,
    CUI_TEXT_VIEW_RTL
} cui_text_view_direction;

static cui_text_view_direction cui_text_view_cluster_direction(cui_text_geometry geometry,
                                                               const cui_text_selection_rect *r,
                                                               size_t source_offset) {
    cui_text_caret carets[2];
    size_t count = 0;
    const size_t byte_start = r->byte_start + source_offset;
    if (geometry.ops->carets(geometry.session, byte_start, carets, 2, &count) !=
            CUI_TEXT_LAYOUT_OK ||
        count > 2)
        return CUI_TEXT_VIEW_UNKNOWN;
    for (size_t i = 0; i < count; ++i) {
        if (carets[i].run_index != r->run_index || carets[i].affinity != CUI_TEXT_DOWNSTREAM ||
            carets[i].byte_offset != byte_start)
            continue;
        const float left = fabsf(carets[i].x - r->bounds.x);
        const float right = fabsf(carets[i].x - (r->bounds.x + r->bounds.w));
        if (left < right && left <= .05f)
            return CUI_TEXT_VIEW_LTR;
        if (right < left && right <= .05f)
            return CUI_TEXT_VIEW_RTL;
    }
    return CUI_TEXT_VIEW_UNKNOWN;
}

static int cui_text_view_compare_cluster_bytes(const void *left, const void *right) {
    const cui_text_selection_rect *a = left, *b = right;
    if (a->byte_start == b->byte_start)
        return 0;
    return a->byte_start < b->byte_start ? -1 : 1;
}

static size_t cui_text_view_project_mixed(cui_text_geometry geometry, cui_text_view_glyph *glyphs,
                                          size_t count, cui_text_selection_rect *rects,
                                          size_t length, size_t bytes, size_t source_offset) {
    float edge = 0;
    for (size_t i = 0; i < length; ++i) {
        const cui_text_selection_rect *r = &rects[i];
        if (!isfinite(r->bounds.x) || !isfinite(r->bounds.w) || r->bounds.w < 0 ||
            fabsf(r->bounds.x - edge) >= .05f || r->byte_start >= r->byte_end ||
            r->byte_end > bytes)
            return 0;
        edge = r->bounds.x + r->bounds.w;
    }
    if (fabsf(edge - geometry.width) >= .05f)
        return 0;

    qsort(rects, length, sizeof(*rects), cui_text_view_compare_cluster_bytes);
    cui_text_view_glyph local[32], *projected = local;
    const size_t capacity = length < count ? length : count;
    if (capacity > sizeof local / sizeof local[0]) {
        if (capacity > SIZE_MAX / sizeof(*projected))
            return 0;
        projected = malloc(capacity * sizeof(*projected));
        if (!projected)
            return 0;
    }
    const size_t start = glyphs[0].text.begin;
    const float origin = glyphs[0].bounds.x;
    size_t byte = 0, glyph = 0, cell_start = 0, written = 0;
    float left = 0, right = 0;
    bool has_ltr = false, has_rtl = false;
    cui_text_view_direction run = CUI_TEXT_VIEW_UNKNOWN, cell = CUI_TEXT_VIEW_UNKNOWN;
    for (size_t i = 0; i < length; ++i) {
        const cui_text_selection_rect *r = &rects[i];
        const float x = r->bounds.x, end = x + r->bounds.w;
        if (r->byte_start != byte || glyph == count)
            break;
        if (i && r->run_index != rects[i - 1].run_index)
            run = CUI_TEXT_VIEW_UNKNOWN;
        if (r->bounds.w > 0) {
            if (run == CUI_TEXT_VIEW_UNKNOWN)
                run = cui_text_view_cluster_direction(geometry, r, source_offset);
            if (run == CUI_TEXT_VIEW_UNKNOWN ||
                (cell != CUI_TEXT_VIEW_UNKNOWN &&
                 (cell != run || x > right + .05f || end < left - .05f)))
                break;
            if (cell == CUI_TEXT_VIEW_UNKNOWN) {
                left = x;
                right = end;
            } else {
                left = fminf(left, x);
                right = fmaxf(right, end);
            }
            cell = run;
        }
        byte = r->byte_end;
        while (glyph < count && glyphs[glyph].text.end - start < byte)
            ++glyph;
        if (glyph == count)
            break;
        if (glyphs[glyph].text.end - start != byte)
            continue;
        cui_text_view_glyph g = glyphs[cell_start];
        g.text.end = glyphs[glyph++].text.end;
        g.bounds.x = origin + (cell == CUI_TEXT_VIEW_UNKNOWN ? x : left);
        g.bounds.w = cell == CUI_TEXT_VIEW_UNKNOWN ? 0 : right - left;
        g.flags |= CUI_TEXT_VIEW_GLYPH_MIXED_DIRECTION;
        if (cell == CUI_TEXT_VIEW_RTL)
            g.flags |= CUI_TEXT_VIEW_GLYPH_RTL;
        has_ltr |= cell == CUI_TEXT_VIEW_LTR;
        has_rtl |= cell == CUI_TEXT_VIEW_RTL;
        projected[written++] = g;
        cell = CUI_TEXT_VIEW_UNKNOWN;
        cell_start = glyph;
    }
    /* Keep all original cells if a grapheme would span unrelated visual runs. */
    const bool maps = byte == bytes && glyph == count && cell_start == count && has_ltr && has_rtl;
    if (maps)
        memcpy(glyphs, projected, written * sizeof(*glyphs));
    if (projected != local)
        free(projected);
    return maps ? written : 0;
}

static size_t cui_text_view_project_run(const cui_text_view_measurement *measure,
                                        cui_text_line_source source, cui_text_view_glyph *glyphs,
                                        size_t count) {
    const size_t start = glyphs[0].text.begin;
    const cui_str run = {source.paragraph.data + source.byte_start,
                         source.byte_end - source.byte_start};
    const bool contextual = source.paragraph.length != run.length;
    const bool combine = measure->combine_clusters || run.length <= measure->color_capacity;
    const float origin = glyphs[0].bounds.x;
    const cui_rect tail = glyphs[count - 1].bounds;
    const float reserved = tail.x + tail.w - origin;
    cui_text_geometry geometry = {0};
    const cui_text_style face =
        cui_text_view_text_style(measure->face, measure->code_family, glyphs[0].flags);
    if (cui_get_text_geometry_line(measure->ui, source, glyphs[0].font_size, face, &geometry) !=
        CUI_TEXT_LAYOUT_OK)
        return 0;

    cui_text_selection_rect local[32], *rects = local;
    size_t needed = 0, written = 0;
    const bool matching_width = fabsf(geometry.width - reserved) < .05f;
    bool maps = isfinite(geometry.width) && geometry.width >= 0 &&
                (matching_width || geometry.width < reserved) &&
                geometry.ops->selection(geometry.session, source.byte_start, source.byte_end, NULL,
                                        0, &needed) == CUI_TEXT_LAYOUT_OK &&
                needed > 0 && needed <= run.length && (combine || needed == count);
    if (maps && needed > sizeof local / sizeof local[0])
        rects = needed <= SIZE_MAX / sizeof(*rects) ? malloc(needed * sizeof(*rects)) : NULL;
    maps = maps && rects &&
           geometry.ops->selection(geometry.session, source.byte_start, source.byte_end, rects,
                                   needed, &written) == CUI_TEXT_LAYOUT_OK &&
           written == needed;
    if (contextual)
        for (size_t i = 0; maps && i < written; ++i) {
            maps = rects[i].byte_start >= source.byte_start &&
                   rects[i].byte_end <= source.byte_end && rects[i].byte_start < rects[i].byte_end;
            if (maps) {
                rects[i].byte_start -= source.byte_start;
                rects[i].byte_end -= source.byte_start;
            }
        }
    const bool have_shaped_rects = maps;
    size_t projected = 0;
    float edge = 0;
    /* The rectangles are in visual order. Only project spans with a single
     * logical direction and preserve byte order in the caller's workspace. */
    const bool reversed =
        maps && written > 1 && rects[0].byte_start > rects[written - 1].byte_start;
    bool rtl = reversed, checked_direction = false;
    size_t byte = reversed ? run.length : 0;
    for (size_t i = 0; maps && i < written; ++i) {
        const cui_text_selection_rect *rect = &rects[i];
        maps = (reversed ? rect->byte_end == byte : rect->byte_start == byte) &&
               rect->byte_end > rect->byte_start && rect->byte_end <= run.length &&
               isfinite(rect->bounds.x) && isfinite(rect->bounds.w) &&
               fabsf(rect->bounds.x - edge) < .05f && rect->bounds.w >= 0 &&
               (combine || rect->byte_end == glyphs[i].text.end - start);
        if (i && rect->run_index != rects[i - 1].run_index)
            checked_direction = false;
        if (maps && !checked_direction && rect->bounds.w > 0) {
            const cui_text_view_direction direction =
                cui_text_view_cluster_direction(geometry, rect, source.byte_start);
            if (written == 1)
                rtl = direction == CUI_TEXT_VIEW_RTL;
            maps = direction == (rtl ? CUI_TEXT_VIEW_RTL : CUI_TEXT_VIEW_LTR);
            checked_direction = true;
        }
        edge = rect->bounds.x + rect->bounds.w;
        byte = reversed ? rect->byte_start : rect->byte_end;
    }
    if (maps && !matching_width && !contextual) {
        /* Joining can reduce the width of an RTL span after layout measured
         * its prefixes. Use the actual paint extent inside the reserved space. */
        maps = rtl &&
               fabsf(edge -
                     cui_measure_text_ex(measure->ui, run, glyphs[0].font_size, face).width) < .05f;
    }
    if (maps && (combine || !rtl) && byte == (reversed ? 0 : run.length) &&
        fabsf(edge - geometry.width) < .05f)
        projected = cui_text_view_combine_cells(glyphs, rects, written, rtl);
    else if (have_shaped_rects && combine &&
             (contextual || matching_width ||
              fabsf(geometry.width -
                    cui_measure_text_ex(measure->ui, run, glyphs[0].font_size, face).width) < .05f))
        projected = cui_text_view_project_mixed(geometry, glyphs, count, rects, written, run.length,
                                                source.byte_start);
    if (rects != local)
        free(rects);
    cui_release_text_geometry(&geometry);
    return projected;
}

enum { CUI_TEXT_VIEW_GLYPH_FRAGMENT_START = 1u << 12, CUI_TEXT_VIEW_GLYPH_LINK_BREAK = 1u << 13 };
static size_t cui_text_view_run_end(const cui_text_view_glyph *glyphs, size_t i, size_t count) {
    size_t end = i + 1;
    while (end < count && glyphs[end].span == glyphs[i].span &&
           !(glyphs[end].flags & CUI_TEXT_VIEW_GLYPH_FRAGMENT_START) &&
           glyphs[end].line_top == glyphs[i].line_top &&
           glyphs[end].text.begin == glyphs[end - 1].text.end)
        ++end;
    return end;
}

/* The shaper analyzes the full paragraph for each run. Styled lines also
 * need up to one paragraph analysis per line to resolve the visual order. */
static bool cui_text_view_admit_paragraph(cui_text_view_measurement *measure,
                                          cui_text_view_paragraph_cursor *cursor,
                                          const cui_text_view_glyph *glyphs, size_t start,
                                          size_t count, size_t span) {
    if (cursor->checked)
        return cursor->admitted;
    cursor->checked = true;
    cursor->admitted = false;
    const size_t bytes =
        (cursor->paragraph.end - cursor->paragraph.begin) * (span == SIZE_MAX ? 2 : 1);
    const size_t remaining = measure->context_bytes_remaining;
    size_t cost = 0;
    for (size_t i = start; i < count && glyphs[i].text.begin < cursor->paragraph.end &&
                           (span == SIZE_MAX || glyphs[i].span == span);
         i = cui_text_view_run_end(glyphs, i, count)) {
        if (bytes > remaining - cost)
            return false;
        cost += bytes;
    }
    measure->context_bytes_remaining -= cost;
    cursor->admitted = true;
    return true;
}

typedef struct {
    size_t begin, end, first_rect, rect_end, placed;
    float x, width;
} cui_text_view_styled_fragment;

static int cui_text_view_compare_fragment_bytes(const void *left, const void *right) {
    const cui_text_view_styled_fragment *a = left, *b = right;
    return a->begin < b->begin ? -1 : a->begin > b->begin;
}

static size_t cui_text_view_cell_index(const cui_text_view_glyph *glyphs, size_t count,
                                       size_t byte) {
    size_t first = 0, end = count;
    while (first < end) {
        const size_t middle = first + (end - first) / 2;
        if (glyphs[middle].text.end <= byte)
            first = middle + 1;
        else
            end = middle;
    }
    return first < count && glyphs[first].text.begin <= byte ? first : count;
}

static bool cui_text_view_add_fragment(const cui_text_view_glyph *glyphs, size_t count,
                                       size_t offset, cui_text_view_range bytes, size_t first_rect,
                                       size_t rect_end, cui_text_view_styled_fragment *output) {
    const size_t begin = cui_text_view_cell_index(glyphs, count, offset + bytes.begin);
    const size_t last = cui_text_view_cell_index(glyphs, count, offset + bytes.end - 1);
    if (begin == count || last == count || glyphs[begin].text.begin != offset + bytes.begin ||
        glyphs[last].text.end != offset + bytes.end || glyphs[begin].span != glyphs[last].span)
        return false;
    *output = (cui_text_view_styled_fragment){
        .begin = begin, .end = last + 1, .first_rect = first_rect, .rect_end = rect_end};
    return true;
}

/* A style can occur more than once in the visual line. Each fragment must
 * also be contiguous in source bytes so the native painter can shape it. */
static size_t cui_text_view_partition_line(const cui_text_view_state *s,
                                           const cui_text_view_glyph *glyphs, size_t count,
                                           size_t offset, const cui_text_selection_rect *rects,
                                           size_t length, cui_text_view_styled_fragment *parts,
                                           size_t capacity) {
    size_t written = 0;
    for (size_t i = 0; i < length;) {
        const size_t cell = cui_text_view_cell_index(glyphs, count, offset + rects[i].byte_start);
        if (cell == count)
            return 0;
        const cui_text_view_range span = s->workspace.spans[glyphs[cell].span].text;
        size_t end = i, bytes = 0;
        cui_text_view_range all = {rects[i].byte_start, rects[i].byte_end};
        do {
            const cui_text_selection_rect *r = &rects[end++];
            if (offset + r->byte_end > span.end)
                return 0;
            if (r->byte_start < all.begin)
                all.begin = r->byte_start;
            if (r->byte_end > all.end)
                all.end = r->byte_end;
            bytes += r->byte_end - r->byte_start;
        } while (end < length && offset + rects[end].byte_start < span.end &&
                 offset + rects[end].byte_start >= span.begin);

        if (bytes == all.end - all.begin) {
            if (written == capacity ||
                !cui_text_view_add_fragment(glyphs, count, offset, all, i, end, &parts[written++]))
                return 0;
        } else {
            /* Gap in source order within one visual interval. Split at the
             * gap while keeping neighbors together in either direction. */
            for (size_t j = i; j < end;) {
                cui_text_view_range range = {rects[j].byte_start, rects[j].byte_end};
                size_t k = j + 1;
                while (k < end) {
                    if (rects[k].byte_end == range.begin)
                        range.begin = rects[k].byte_start;
                    else if (rects[k].byte_start == range.end)
                        range.end = rects[k].byte_end;
                    else
                        break;
                    ++k;
                }
                if (written == capacity || !cui_text_view_add_fragment(glyphs, count, offset, range,
                                                                       j, k, &parts[written++]))
                    return 0;
                j = k;
            }
        }
        i = end;
    }
    return written;
}

/* The reference gives order. The fragment's own font supplies its advance
 * and glyph cells. Preserve both only if their byte and visual order match. */
static bool cui_text_view_match_fragment(const cui_text_view_glyph *glyphs, size_t count,
                                         size_t offset, const cui_text_selection_rect *rects,
                                         size_t length, float origin, float *width) {
    const cui_text_view_glyph *prior = NULL;
    float ink = origin;
    for (size_t i = 0; i < length; ++i) {
        const cui_text_selection_rect *rect = &rects[i];
        const size_t cell = cui_text_view_cell_index(glyphs, count, offset + rect->byte_start);
        if (cell == count || glyphs[cell].text.end < offset + rect->byte_end)
            return false;
        const cui_text_view_glyph *g = &glyphs[cell];
        if (g == prior)
            continue;
        if (fabsf(g->bounds.x - ink) >= .05f)
            return false;
        prior = g;
        ink = g->bounds.x + g->bounds.w;
    }
    float right = origin;
    for (size_t i = 0; i < count; ++i)
        right = fmaxf(right, glyphs[i].bounds.x + glyphs[i].bounds.w);
    *width = right - origin;
    return fabsf(ink - right) < .05f;
}

static size_t cui_text_view_place_fragments(const cui_text_view_measurement *measure,
                                            cui_text_line_source source,
                                            cui_text_view_glyph *glyphs, size_t count,
                                            cui_text_view_glyph *projected,
                                            cui_text_view_styled_fragment *parts, size_t length,
                                            const cui_text_selection_rect *rects) {
    const size_t offset = glyphs[0].text.begin - source.byte_start;
    float x = glyphs[0].bounds.x;
    for (size_t i = 0; i < length; ++i) {
        cui_text_view_styled_fragment *part = &parts[i];
        const cui_text_line_source slice = {source.paragraph,
                                            glyphs[part->begin].text.begin - offset,
                                            glyphs[part->end - 1].text.end - offset};
        if (!measure->combine_clusters &&
            slice.byte_end - slice.byte_start > measure->color_capacity)
            return 0;
        cui_text_view_glyph *cells = projected + part->begin;
        const size_t size = part->end - part->begin;
        memcpy(cells, glyphs + part->begin, size * sizeof(*cells));
        const float origin = cells[0].bounds.x;
        part->placed = cui_text_view_project_run(measure, slice, cells, size);
        if (!part->placed ||
            !cui_text_view_match_fragment(cells, part->placed, offset, rects + part->first_rect,
                                          part->rect_end - part->first_rect, origin, &part->width))
            return 0;
        part->x = x;
        for (size_t j = 0; j < part->placed; ++j) {
            cells[j].bounds.x += x - origin;
            cells[j].flags |= CUI_TEXT_VIEW_GLYPH_BLOCK_CONTEXT;
        }
        cells[0].flags |= CUI_TEXT_VIEW_GLYPH_FRAGMENT_START;
        x += part->width;
    }

    qsort(parts, length, sizeof(*parts), cui_text_view_compare_fragment_bytes);
    size_t covered = 0;
    for (size_t i = 0; i < length; ++i) {
        if (parts[i].begin != covered)
            return 0;
        covered = parts[i].end;
    }
    if (covered != count)
        return 0;
    size_t written = 0;
    for (size_t i = 0; i < length; ++i) {
        const cui_text_view_styled_fragment *part = &parts[i];
        cui_text_view_glyph *cells = projected + part->begin;
        if (i && (part->x > parts[i - 1].x + parts[i - 1].width + .05f ||
                  parts[i - 1].x > part->x + part->width + .05f))
            cells[0].flags |= CUI_TEXT_VIEW_GLYPH_LINK_BREAK;
        memcpy(glyphs + written, cells, part->placed * sizeof(*cells));
        written += part->placed;
    }
    return written;
}

static bool cui_text_view_read_reference(cui_text_geometry line, cui_text_line_source source,
                                         cui_text_selection_rect *rects, size_t count) {
    size_t written = 0;
    if (line.ops->selection(line.session, source.byte_start, source.byte_end, rects, count,
                            &written) != CUI_TEXT_LAYOUT_OK ||
        written != count)
        return false;
    float edge = 0;
    for (size_t i = 0; i < count; ++i) {
        const cui_text_selection_rect *r = &rects[i];
        if (!isfinite(r->bounds.x) || !isfinite(r->bounds.w) || r->bounds.w < 0 ||
            fabsf(r->bounds.x - edge) >= .05f || r->byte_start < source.byte_start ||
            r->byte_end > source.byte_end || r->byte_start >= r->byte_end)
            return false;
        edge = r->bounds.x + r->bounds.w;
    }
    return fabsf(edge - line.width) < .05f;
}

static size_t cui_text_view_project_styled_line(cui_text_view_measurement *measure,
                                                cui_text_line_source source,
                                                cui_text_view_glyph *glyphs, size_t count) {
    size_t spans = 0;
    for (size_t i = 0; i < count; i = cui_text_view_run_end(glyphs, i, count)) {
        if ((glyphs[i].flags & CUI_TEXT_VIEW_INLINE_IMAGE) ||
            (i && glyphs[i].text.begin != glyphs[i - 1].text.end))
            return 0;
        ++spans;
    }
    if (spans == 1) {
        if (!measure->combine_clusters &&
            source.byte_end - source.byte_start > measure->color_capacity)
            return 0;
        const size_t written = cui_text_view_project_run(measure, source, glyphs, count);
        for (size_t i = 0; i < written; ++i)
            glyphs[i].flags |= CUI_TEXT_VIEW_GLYPH_BLOCK_CONTEXT;
        return written;
    }

    const cui_text_style face =
        cui_text_view_text_style(measure->face, measure->code_family, glyphs[0].flags);
    cui_text_geometry line = {0};
    if (cui_get_text_geometry_line(measure->ui, source, glyphs[0].font_size, face, &line) !=
        CUI_TEXT_LAYOUT_OK)
        return 0;
    size_t length = 0;
    const bool known = line.ops->selection(line.session, source.byte_start, source.byte_end, NULL,
                                           0, &length) == CUI_TEXT_LAYOUT_OK &&
                       length && length <= source.byte_end - source.byte_start;
    cui_text_selection_rect local_rects[32], *rects = local_rects;
    if (known && length > sizeof local_rects / sizeof local_rects[0])
        rects = malloc(length * sizeof(*rects));
    const bool valid = known && rects && cui_text_view_read_reference(line, source, rects, length);
    cui_release_text_geometry(&line);

    size_t written = 0;
    if (valid) {
        cui_text_view_styled_fragment local_parts[8], *parts = local_parts;
        const size_t capacity = count < length ? count : length;
        if (capacity > sizeof local_parts / sizeof local_parts[0])
            parts = malloc(capacity * sizeof(*parts));
        const size_t offset = glyphs[0].text.begin - source.byte_start;
        const size_t used =
            parts ? cui_text_view_partition_line(measure->document, glyphs, count, offset, rects,
                                                 length, parts, capacity)
                  : 0;
        /* The paragraph reservation covers one shape per original span and
         * the reference. Reserve the extra fragment shapes before doing them. */
        const size_t extra = used > spans ? used - spans : 0;
        if (used && extra <= measure->context_bytes_remaining / source.paragraph.length) {
            cui_text_view_glyph local[32], *projected = local;
            if (count > sizeof local / sizeof local[0])
                projected = malloc(count * sizeof(*projected));
            if (projected) {
                measure->context_bytes_remaining -= extra * source.paragraph.length;
                written = cui_text_view_place_fragments(measure, source, glyphs, count, projected,
                                                        parts, used, rects);
            }
            if (projected != local)
                free(projected);
        }
        if (parts != local_parts)
            free(parts);
    }
    if (rects != local_rects)
        free(rects);
    return written;
}

static size_t cui_text_view_project_glyphs(void *user, cui_str text, cui_text_view_glyph *glyphs,
                                           size_t count) {
    cui_text_view_measurement *measure = user;
    const cui_text_view_state *document = measure->document;
    const cui_text_view_range block = document->workspace.blocks[glyphs[0].block].text;
    cui_text_view_paragraph_cursor span_paragraph = {0}, block_paragraph = {0};
    size_t line_end = 0, written = 0;
    for (size_t i = 0; i < count;) {
        const size_t span_index = glyphs[i].span;
        const cui_text_view_range span = document->workspace.spans[span_index].text;
        size_t end = 0, run = 0;
        if (measure->contextual_lines && i == line_end) {
            line_end = i + 1;
            while (line_end < count && glyphs[line_end].line_top == glyphs[i].line_top)
                ++line_end;
            if (span.begin != block.begin || span.end != block.end) {
                const cui_text_line_source context = cui_text_view_paragraph_source(
                    text, block, &block_paragraph, glyphs[i].text.begin,
                    glyphs[line_end - 1].text.end);
                if (context.paragraph.data &&
                    (span.begin > block_paragraph.paragraph.begin ||
                     span.end < block_paragraph.paragraph.end) &&
                    cui_text_view_admit_paragraph(measure, &block_paragraph, glyphs, i, count,
                                                  SIZE_MAX)) {
                    run = cui_text_view_project_styled_line(measure, context, glyphs + i,
                                                            line_end - i);
                    end = line_end;
                }
            }
        }
        if (!run && (glyphs[i].flags & CUI_TEXT_VIEW_INLINE_IMAGE)) {
            glyphs[written++] = glyphs[i++];
            continue;
        }
        if (!run) {
            end = cui_text_view_run_end(glyphs, i, count);
            const size_t begin = glyphs[i].text.begin, byte_end = glyphs[end - 1].text.end;
            const cui_str slice = cui_text_view_slice(text, (cui_text_view_range){begin, byte_end});
            if (measure->contextual_lines &&
                (measure->combine_clusters || slice.length <= measure->color_capacity)) {
                const cui_text_line_source context =
                    cui_text_view_paragraph_source(text, span, &span_paragraph, begin, byte_end);
                if (context.paragraph.length > slice.length &&
                    cui_text_view_admit_paragraph(measure, &span_paragraph, glyphs, i, count,
                                                  span_index)) {
                    run = cui_text_view_project_run(measure, context, glyphs + i, end - i);
                    for (size_t j = 0; j < run; ++j)
                        glyphs[i + j].flags |= CUI_TEXT_VIEW_GLYPH_SPAN_CONTEXT;
                }
            }
            if (!run)
                run = cui_text_view_project_run(
                    measure, (cui_text_line_source){slice, 0, slice.length}, glyphs + i, end - i);
            if (!run)
                run = end - i;
        }
        if (written != i)
            memmove(glyphs + written, glyphs + i, run * sizeof(*glyphs));
        written += run;
        i = end;
    }
    return written;
}

static float cui_text_view_table_offset(const cui_text_view_state *s, float y,
                                        cui_text_view_table_mode mode) {
    if (mode != CUI_TEXT_VIEW_TABLE_WRAP)
        for (size_t i = 0; i < s->block_count; ++i) {
            const cui_text_view_block *b = &s->workspace.blocks[i];
            if (b->kind != CUI_TEXT_VIEW_TABLE_CELL ||
                (i && s->workspace.blocks[i - 1].kind == CUI_TEXT_VIEW_TABLE_CELL &&
                 s->workspace.blocks[i - 1].table == b->table))
                continue;
            if (y >= b->table_frame.y && y < b->table_frame.y + b->table_frame.h)
                return b->table_scroll.x;
        }
    return 0;
}
static void cui_text_view_record_anchor(cui_text_view_state *s, cui_text_view_table_mode mode,
                                        float x, float y) {
    s->selection_y = y - s->viewport.y + s->scroll.y;
    s->selection_x = x - s->viewport.x + cui_text_view_table_offset(s, s->selection_y, mode);
}
static void cui_text_view_window_anchor(const cui_text_view_state *s, cui_text_view_table_mode mode,
                                        float *x, float *y) {
    *x = s->viewport.x + s->selection_x - cui_text_view_table_offset(s, s->selection_y, mode);
    *y = s->viewport.y + s->selection_y - s->scroll.y;
}
static size_t cui_text_view_pointer_hit(const cui_text_view_state *s, float x, float y,
                                        cui_text_view_table_mode mode) {
    return cui_text_view_hit(s, x + cui_text_view_table_offset(s, y, mode), y);
}
/* Mix the source key before combining it with the owner. Directly XORing
 * low byte offsets or block ordinals with sequential owners makes distinct
 * documents alias whenever those low bits change together. */
static cui_id cui_text_view_part_id(cui_id owner, uint64_t domain, uint64_t source) {
    uint64_t key = source + domain;
    key = (key ^ (key >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    key = (key ^ (key >> 27)) * UINT64_C(0x94d049bb133111eb);
    cui_id id = owner ^ (key ^ (key >> 31));
    return id ? id : domain;
}

static cui_id cui_text_view_table_scroll_id(cui_id id, size_t first) {
    return cui_text_view_part_id(id, UINT64_C(0x9c7a1d9300000000), first);
}

static cui_id cui_text_view_link_id(cui_id id, size_t destination, size_t text_start) {
    return cui_text_view_part_id(id, UINT64_C(0x951f5d7100000000),
                                 (uint64_t)destination | ((uint64_t)text_start << 24));
}

static bool cui_text_view_selection_target(const cui_text_view_state *s, cui_id root,
                                           cui_id target) {
    if (target == root || target == (root ^ UINT64_C(0x891dd9c052ad9f04)))
        return true;
    for (size_t i = 0; i < s->block_count; ++i)
        if (s->workspace.blocks[i].kind == CUI_TEXT_VIEW_TABLE_CELL &&
            target == cui_text_view_table_scroll_id(root, i))
            return true;
    for (size_t i = 0; i < s->glyph_count; ++i) {
        const cui_text_view_glyph *g = &s->workspace.glyphs[i];
        const cui_text_view_span *span = &s->workspace.spans[g->span];
        if (span->link.begin == span->link.end)
            continue;
        if (i && !(g->flags & CUI_TEXT_VIEW_GLYPH_LINK_BREAK)) {
            const cui_text_view_glyph *prev = &s->workspace.glyphs[i - 1];
            const cui_text_view_span *old = &s->workspace.spans[prev->span];
            if (prev->block == g->block && prev->line_top == g->line_top &&
                old->link.begin == span->link.begin && old->link.end == span->link.end)
                continue;
        }
        cui_id link = cui_text_view_link_id(root, span->link.begin, g->text.begin);
        if (target == link)
            return true;
    }
    return false;
}
static bool cui_text_view_multi_click(cui_text_view_state *s, cui_text_view_table_mode mode,
                                      const cui_event *event) {
    if (event->click_count < 2)
        return false;
    size_t hit = SIZE_MAX;
    float x = event->x - s->viewport.x, y = event->y - s->viewport.y + s->scroll.y;
    for (size_t i = 0; i < s->glyph_count; ++i) {
        const cui_text_view_glyph *g = &s->workspace.glyphs[i];
        float gx = g->bounds.x;
        if (mode != CUI_TEXT_VIEW_TABLE_WRAP &&
            s->workspace.blocks[g->block].kind == CUI_TEXT_VIEW_TABLE_CELL)
            gx -= s->workspace.blocks[g->block].table_scroll.x;
        if (x >= gx && x < gx + g->bounds.w && y >= g->bounds.y && y < g->bounds.y + g->bounds.h) {
            hit = i;
            break;
        }
    }
    if (hit == SIZE_MAX || (s->workspace.glyphs[hit].flags & CUI_TEXT_VIEW_INLINE_IMAGE))
        return false;
    const cui_text_view_glyph *g = &s->workspace.glyphs[hit];
    const cui_text_view_block *block = &s->workspace.blocks[g->block];
    bool flow = false;
    for (size_t i = 0; i < s->span_count; ++i)
        if ((s->workspace.spans[i].flags & CUI_TEXT_VIEW_INLINE_IMAGE) &&
            s->workspace.spans[i].text.begin >= block->text.begin &&
            s->workspace.spans[i].text.end <= block->text.end)
            flow = true;
    cui_text_view_range range;
    if (event->click_count == 3 && flow) {
        size_t first = SIZE_MAX, last = 0;
        for (size_t i = 0; i < s->glyph_count; ++i) {
            const cui_text_view_glyph *other = &s->workspace.glyphs[i];
            if (other->block == g->block && other->line_top == g->line_top &&
                !(other->flags & CUI_TEXT_VIEW_INLINE_IMAGE)) {
                if (first == SIZE_MAX)
                    first = other->text.begin;
                last = other->text.end;
            }
        }
        if (first == SIZE_MAX)
            return false;
        (void)cui_text_view_select(s, first, last);
        for (size_t i = 0; i < s->block_count; ++i)
            s->workspace.blocks[i].projected_selection = (cui_text_view_range){0};
        s->workspace.blocks[g->block].projected_selection = (cui_text_view_range){first, last};
        s->selection_projected = true;
    } else {
        if (event->click_count == 3)
            range = block->text;
        else if (!cui_text_view_selection_range_at(s, g->text.begin, event->click_count, &range))
            return false;
        (void)cui_text_view_select(s, range.begin, range.end);
        s->selection_override = event->click_count <= 3;
    }
    s->selecting = s->dragged = false;
    s->multi_click_release = true;
    return true;
}
static const cui_text_view_selection_member *
cui_text_view_shared_drag_owner(cui_context *ui, const cui_text_view_selection *m) {
    for (size_t i = 0; i < m->count; ++i) {
        const cui_text_view_selection_member *p = &m->members[i];
        if (p->id == m->owner && p->scope == m->scope && p->enabled && p->state->glyph_count &&
            p->state->viewport.w > 0 && p->state->viewport.h > 0 &&
            cui_core_previous_pointer_region(ui, p->id))
            return p;
    }
    return NULL;
}
static cui_id cui_text_view_touch_tap(cui_context *ui, size_t index, const cui_event *event) {
    /* Touch down may turn into scrolling. Core only activates a completed tap. */
    if (event->pointer_type != CUI_POINTER_TOUCH || event->type != CUI_EVENT_POINTER_UP ||
        event->pointer_button != CUI_POINTER_PRIMARY)
        return 0;
    return cui_event_activation(ui, index);
}
bool cui_text_view_selection_update(cui_context *ui, cui_text_view_selection *m,
                                    cui_text_view_options o) {
    if (!ui || !m)
        return false;
    bool changed = false;
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_event *e = &events[i];
        if (e->type == CUI_EVENT_CANCEL) {
            m->dragging = m->dragged = false;
            continue;
        }
        if (cui_event_consumed(ui, i)) {
            if (e->type == CUI_EVENT_POINTER_UP && e->pointer_button == CUI_POINTER_PRIMARY)
                m->dragging = false;
            continue;
        }
        const bool touch = e->pointer_type == CUI_POINTER_TOUCH;
        const cui_id tap = cui_text_view_touch_tap(ui, i, e);
        if (tap || (!touch && e->type == CUI_EVENT_POINTER_DOWN &&
                    e->pointer_button == CUI_POINTER_PRIMARY)) {
            const cui_id target = tap ? tap : cui_event_target(ui, i);
            for (size_t j = 0; j < m->count; ++j) {
                cui_text_view_selection_member *p = &m->members[j];
                if (!p->enabled || !p->state->glyph_count || p->state->viewport.w <= 0 ||
                    p->state->viewport.h <= 0 || !cui_event_hit_within_scope(ui, i, p->scope) ||
                    !cui_text_view_selection_target(p->state, p->id, target))
                    continue;
                cui_text_view_selection_clear(m);
                changed = true;
                m->owner = p->id;
                if (!touch && e->click_count >= 2) {
                    m->scope = p->scope;
                    m->active = cui_text_view_multi_click(p->state, p->table_mode, e);
                    m->dragging = false;
                    if (m->active)
                        cui_focus(ui, p->id);
                    break;
                }
                changed |= cui_text_view_selection_project(m, p->scope, e->x, e->y, e->x, e->y);
                if (!touch)
                    cui_text_view_record_anchor(p->state, p->table_mode, e->x, e->y);
                m->dragging = !touch;
                cui_focus(ui, p->id);
                break;
            }
        } else if (!touch && m->dragging &&
                   (e->type == CUI_EVENT_POINTER_MOVE ||
                    (e->type == CUI_EVENT_POINTER_UP &&
                     e->pointer_button == CUI_POINTER_PRIMARY))) {
            const cui_text_view_selection_member *owner = cui_text_view_shared_drag_owner(ui, m);
            if (!owner || !cui_pointer_scope_allowed(ui, m->scope)) {
                m->dragging = false;
                continue;
            }
            if (fabsf(e->x - m->anchor_x) > 2 || fabsf(e->y - m->anchor_y) > 2)
                m->dragged = true;
            if (m->dragged) {
                float ax, ay;
                cui_text_view_window_anchor(owner->state, owner->table_mode, &ax, &ay);
                changed |= cui_text_view_project_shared_drag(m, owner->state, ax, ay, e->x, e->y);
                (void)cui_cancel_event_activation(ui, i);
                (void)cui_consume_event(ui, i);
            }
            if (e->type == CUI_EVENT_POINTER_UP)
                m->dragging = false;
        } else if (e->type == CUI_EVENT_KEY_DOWN && m->active && cui_focused(ui) == m->owner &&
                   cui_focus_within(ui, m->scope)) {
            bool handled = false;
            if ((e->modifiers & (CUI_MOD_CTRL | CUI_MOD_META)) && e->key == CUI_KEY_C) {
                char scratch[CUI_TEXT_VIEW_BYTE_LIMIT];
                char *buffer = o.copy_buffer ? o.copy_buffer : scratch;
                size_t capacity = o.copy_buffer ? o.copy_capacity : sizeof scratch, length;
                if (o.clipboard && (o.clipboard->capabilities & CUI_PLATFORM_CLIPBOARD) &&
                    o.clipboard->clipboard_set &&
                    cui_text_view_selection_copy(m, o.copy_format, buffer, capacity, &length) ==
                        CUI_TEXT_VIEW_OK &&
                    length)
                    (void)o.clipboard->clipboard_set(o.clipboard->user, (cui_str){buffer, length});
                handled = true;
            } else if ((e->modifiers & (CUI_MOD_CTRL | CUI_MOD_META)) && e->key == CUI_KEY_A) {
                for (size_t j = 0; j < m->count; ++j)
                    if (m->members[j].enabled && m->members[j].scope == m->scope)
                        changed |= cui_text_view_select(m->members[j].state, 0,
                                                        m->members[j].state->text_length);
                handled = true;
            } else if (e->key == CUI_KEY_ESCAPE && cui_event_target(ui, i) == m->owner) {
                cui_text_view_selection_clear(m);
                changed = handled = true;
            }
            if (handled)
                (void)cui_consume_event(ui, i);
        }
    }
    if (changed)
        cui_invalidate(ui);
    return changed;
}
static bool cui_text_view_shared_selection_has_text(const cui_text_view_selection *m, cui_id id) {
    if (!m || !m->active || m->owner != id)
        return false;
    for (size_t i = 0; i < m->count; ++i) {
        const cui_text_view_selection_member *member = &m->members[i];
        if (member->enabled && member->scope == m->scope &&
            member->state->anchor != member->state->cursor)
            return true;
    }
    return false;
}
static void cui_text_view_project_pointer(cui_text_view_state *s, cui_text_view_table_mode mode,
                                          bool scrollable, float x, float y) {
    float ax, ay;
    cui_text_view_window_anchor(s, mode, &ax, &ay);
    cui_text_view_project_document_drag(s, mode, scrollable, ax, ay, x, y);
}
static const cui_text_view_glyph *cui_text_view_glyph_for_byte(const cui_text_view_state *s,
                                                               size_t byte) {
    size_t first = 0, end = s->glyph_count;
    while (first < end) {
        const size_t middle = first + (end - first) / 2;
        if (s->workspace.glyphs[middle].text.end <= byte)
            first = middle + 1;
        else
            end = middle;
    }
    if (first == s->glyph_count || s->workspace.glyphs[first].text.begin > byte)
        return NULL;
    return &s->workspace.glyphs[first];
}

static void cui_text_view_rebase_drag(cui_text_view_state *s, cui_text_view_glyph previous) {
    if (previous.text.begin >= previous.text.end)
        return;
    const cui_rect a = previous.bounds;
    float x = a.w > 0 ? fminf(1, fmaxf(0, (s->selection_x - a.x) / a.w)) : 0;
    const bool was_rtl = (previous.flags & CUI_TEXT_VIEW_GLYPH_RTL) != 0;
    if (was_rtl && a.w > 0)
        x = 1 - x;
    const size_t byte = x > .5f ? previous.text.end - 1 : previous.text.begin;
    const cui_text_view_glyph *g = cui_text_view_glyph_for_byte(s, byte);
    if (!g)
        return;
    const cui_rect b = g->bounds;
    const bool rtl = (g->flags & CUI_TEXT_VIEW_GLYPH_RTL) != 0;
    const bool same_range =
        previous.text.begin == g->text.begin && previous.text.end == g->text.end;
    if (same_range && rtl == was_rtl && a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h)
        return;
    if (!same_range)
        x = x > .5f ? 1 : 0;
    const float y = a.h > 0 ? (s->selection_y - a.y) / a.h : .5f;
    s->selection_x = b.x + b.w * (rtl ? 1 - x : x);
    s->selection_y = b.y + b.h * (y >= 0 && y < 1 ? y : .5f);
}

static cui_text_view_scroll_anchor_v1
cui_text_view_capture_scroll_anchor(const cui_text_view_state *s) {
    cui_text_view_scroll_anchor_v1 anchor = {0};
    const float top = s->scroll.y, bottom = top + s->viewport.h;
    float nearest = bottom;
    /* Cells in the same table row overlap vertically. Walk logical order to
     * pick the first line covering the edge, or the closest following line. */
    for (size_t i = 0; i < s->glyph_count && top > 0; ++i) {
        const cui_text_view_glyph *glyph = &s->workspace.glyphs[i];
        if (glyph->line_top + glyph->line_height <= top || glyph->line_top >= nearest)
            continue;
        nearest = glyph->line_top;
        anchor = (cui_text_view_scroll_anchor_v1){.rendered_byte = glyph->text.begin,
                                                  .line_offset = top - glyph->line_top,
                                                  .applied_scroll = top,
                                                  .valid = true};
        if (nearest <= top)
            break;
    }
    return anchor;
}

static float cui_text_view_scroll_anchor_position(const cui_text_view_state *s,
                                                  const cui_text_view_scroll_anchor_v1 *anchor) {
    if (!anchor->valid)
        return -1;
    const cui_text_view_glyph *line = cui_text_view_glyph_for_byte(s, anchor->rendered_byte);
    if (!line || !isfinite(anchor->line_offset))
        return -1;
    const float offset = fminf(anchor->line_offset, fmaxf(0, line->line_height - 1));
    return fmaxf(0, line->line_top + offset);
}
static cui_text_view_table_mode cui_text_view_previous_table_mode(const cui_text_view_state *s) {
    for (size_t i = 0; i < s->block_count; ++i) {
        const cui_text_view_block *first = &s->workspace.blocks[i];
        if (first->kind == CUI_TEXT_VIEW_TABLE_CELL) {
            /* A horizontally scrollable table lays its first row inside a one-pixel frame. */
            if (first->bounds.y > first->table_frame.y)
                return CUI_TEXT_VIEW_TABLE_ADAPTIVE;
            break;
        }
    }
    return CUI_TEXT_VIEW_TABLE_WRAP;
}
static void cui_text_view_reduce(cui_context *ui, cui_id id, cui_text_view_state *s,
                                 cui_text_view_options o, bool previous_layout) {
    if (!o.selectable || o.disabled) {
        s->selecting = false;
        return;
    }
    if (!previous_layout) {
        s->selecting = false;
        s->dragged = false;
        s->multi_click_release = false;
    }
    const cui_text_view_table_mode mode = previous_layout && !o.shared_selection
                                              ? cui_text_view_previous_table_mode(s)
                                              : CUI_TEXT_VIEW_TABLE_WRAP;
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        const cui_event *e = &events[i];
        if (e->type == CUI_EVENT_CANCEL) {
            s->selecting = false;
            s->dragged = false;
            continue;
        }
        if (cui_event_consumed(ui, i)) {
            if (e->type == CUI_EVENT_POINTER_UP && e->pointer_button == CUI_POINTER_PRIMARY)
                s->selecting = false;
            continue;
        }
        const bool touch = e->pointer_type == CUI_POINTER_TOUCH;
        if (!touch && e->type == CUI_EVENT_POINTER_UP && e->pointer_button == CUI_POINTER_PRIMARY &&
            s->multi_click_release && cui_pointer_scope_allowed(ui, id)) {
            s->multi_click_release = false;
            (void)cui_cancel_event_activation(ui, i);
            (void)cui_consume_event(ui, i);
            continue;
        }
        const bool pointer =
            !touch && (e->type == CUI_EVENT_POINTER_DOWN || e->type == CUI_EVENT_POINTER_MOVE ||
                       e->type == CUI_EVENT_POINTER_UP);
        const cui_id tap = cui_text_view_touch_tap(ui, i, e);
        const bool owned =
            previous_layout && (pointer || tap) && cui_event_within_scope(ui, i, id) &&
            cui_text_view_selection_target(s, id, tap ? tap : cui_event_target(ui, i));
        if (!o.shared_selection &&
            (((tap || e->type == CUI_EVENT_POINTER_DOWN) && owned) ||
             (pointer && s->selecting && cui_pointer_scope_allowed(ui, id)))) {
            size_t at = cui_text_view_pointer_hit(s, e->x - s->viewport.x,
                                                  e->y - s->viewport.y + s->scroll.y, mode);
            if (at == SIZE_MAX)
                continue;
            if (tap) {
                (void)cui_text_view_select(s, at, at);
                s->selecting = s->dragged = false;
            } else if (e->type == CUI_EVENT_POINTER_DOWN &&
                       e->pointer_button == CUI_POINTER_PRIMARY) {
                if (e->click_count >= 2) {
                    (void)cui_text_view_select(s, at, at);
                    if (cui_text_view_multi_click(s, mode, e))
                        cui_focus(ui, id);
                    cui_invalidate(ui);
                    continue;
                }
                s->selecting = true;
                s->dragged = false;
                s->pointer_x = s->press_x = e->x;
                s->pointer_y = s->press_y = e->y;
                cui_text_view_record_anchor(s, mode, e->x, e->y);
                if (e->modifiers & CUI_MOD_SHIFT)
                    for (size_t j = 0; j < s->glyph_count; ++j) {
                        const cui_text_view_glyph *g = &s->workspace.glyphs[j];
                        if (!(g->flags & CUI_TEXT_VIEW_INLINE_IMAGE) &&
                            s->anchor >= g->text.begin && s->anchor <= g->text.end) {
                            const bool rtl = (g->flags & CUI_TEXT_VIEW_GLYPH_RTL) != 0;
                            const bool right = (s->anchor == g->text.end) != rtl;
                            s->selection_x = g->bounds.x + (right ? g->bounds.w : 0);
                            s->selection_y = g->bounds.y + 1;
                            break;
                        }
                    }
                (void)cui_text_view_select(s, e->modifiers & CUI_MOD_SHIFT ? s->anchor : at, at);
                cui_text_view_project_pointer(s, mode, o.scrollable, e->x, e->y);
            } else if (s->selecting && (e->type != CUI_EVENT_POINTER_UP ||
                                        e->pointer_button == CUI_POINTER_PRIMARY)) {
                if (fabsf(e->x - s->press_x) > 2 || fabsf(e->y - s->press_y) > 2)
                    s->dragged = true;
                s->pointer_x = e->x;
                s->pointer_y = e->y;
                if (s->dragged) {
                    cui_text_view_project_pointer(s, mode, o.scrollable, e->x, e->y);
                    cui_focus(ui, id);
                    (void)cui_cancel_event_activation(ui, i);
                    (void)cui_consume_event(ui, i);
                }
                if (e->type == CUI_EVENT_POINTER_UP)
                    s->selecting = false;
            }
            cui_invalidate(ui);
        }
        if (e->type == CUI_EVENT_KEY_DOWN && cui_focused(ui) == id) {
            cui_str text = cui_text_view_rendered_text(s);
            bool handled = false;
            if ((e->modifiers & (CUI_MOD_CTRL | CUI_MOD_META)) && e->key == CUI_KEY_A) {
                (void)cui_text_view_select(s, 0, text.length);
                handled = true;
            } else if ((e->modifiers & (CUI_MOD_CTRL | CUI_MOD_META)) && e->key == CUI_KEY_C &&
                       s->anchor != s->cursor) {
                if (o.clipboard && (o.clipboard->capabilities & CUI_PLATFORM_CLIPBOARD) &&
                    o.clipboard->clipboard_set) {
                    if (o.copy_format == CUI_TEXT_VIEW_COPY_SOURCE && !o.scrollable &&
                        s->format == CUI_TEXT_VIEW_MARKDOWN) {
                        size_t length;
                        if (cui_text_view_copy_document_selection(s, o.copy_format, o.copy_buffer,
                                                                  o.copy_capacity,
                                                                  &length) == CUI_TEXT_VIEW_OK)
                            (void)o.clipboard->clipboard_set(o.clipboard->user,
                                                             (cui_str){o.copy_buffer, length});
                    } else {
                        char scratch[CUI_TEXT_VIEW_BYTE_LIMIT];
                        char *buffer = o.copy_buffer ? o.copy_buffer : scratch;
                        size_t capacity = o.copy_buffer ? o.copy_capacity : sizeof scratch;
                        size_t length;
                        if (cui_text_view_copy_document_selection(s, CUI_TEXT_VIEW_COPY_PLAIN,
                                                                  buffer, capacity,
                                                                  &length) == CUI_TEXT_VIEW_OK &&
                            length)
                            (void)o.clipboard->clipboard_set(o.clipboard->user,
                                                             (cui_str){buffer, length});
                    }
                }
                handled = true;
            } else if (!(e->modifiers & (CUI_MOD_CTRL | CUI_MOD_META | CUI_MOD_ALT)) &&
                       (e->key == CUI_KEY_LEFT || e->key == CUI_KEY_RIGHT ||
                        e->key == CUI_KEY_HOME || e->key == CUI_KEY_END)) {
                size_t at =
                    e->key == CUI_KEY_HOME ? 0
                    : e->key == CUI_KEY_END
                        ? text.length
                        : cui_text_view_step_grapheme(text, s->cursor, e->key == CUI_KEY_LEFT);
                (void)cui_text_view_select(s, e->modifiers & CUI_MOD_SHIFT ? s->anchor : at, at);
                handled = true;
            } else if (e->key == CUI_KEY_ESCAPE && cui_event_target(ui, i) == id &&
                       s->anchor != s->cursor) {
                (void)cui_text_view_select(s, s->cursor, s->cursor);
                handled = true;
            }
            if (handled) {
                (void)cui_consume_event(ui, i);
                cui_invalidate(ui);
            }
        }
    }
}
static cui_color cui_text_view_foreground(const cui_text_view_state *s,
                                          const cui_text_view_glyph *g, cui_text_view_style style,
                                          cui_text_view_options o) {
    cui_text_view_span *span = &s->workspace.spans[g->span];
    cui_text_view_block *block = &s->workspace.blocks[g->block];
    cui_color color = span->link.end > span->link.begin    ? style.link
                      : block->kind == CUI_TEXT_VIEW_QUOTE ? style.muted
                                                           : style.foreground;
    if (o.highlighter && block->kind == CUI_TEXT_VIEW_CODE_BLOCK) {
        cui_str code = cui_text_view_slice(cui_text_view_rendered_text(s), block->text),
                lang = cui_text_view_slice(cui_text_view_source(s), block->resource);
        cui_color resolved;
        if (o.highlighter(code, lang, g->text.begin - block->text.begin, &resolved,
                          o.highlighter_user))
            color = resolved;
    }
    return color;
}
static bool cui_text_view_color_equal(cui_color a, cui_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
static bool cui_text_view_visible(const cui_text_view_state *s, cui_rect r, float scroll,
                                  float viewport) {
    if (r.y + r.h <= scroll || r.y >= scroll + viewport)
        return false;
    /* Fit clamping removes a straddling normal line whole. An oversized line keeps its visible
     * part. */
    if (s->clamped && r.y + r.h > s->height && r.h <= s->height)
        return false;
    return true;
}
static void cui_text_view_quad(cui_context *ui, cui_id id, cui_rect r, cui_color color) {
    if (!color.a || r.w <= 0 || r.h <= 0)
        return;
    cui_begin_absolute_box(ui, id, (cui_box){.background = color}, r);
    cui_end_box(ui);
}
static cui_rect cui_text_view_include_cell(cui_rect bounds, cui_rect cell) {
    const float right = fmaxf(bounds.x + bounds.w, cell.x + cell.w);
    bounds.x = fminf(bounds.x, cell.x);
    bounds.w = right - bounds.x;
    return bounds;
}
static cui_rect cui_text_view_cell_bounds(const cui_text_view_glyph *first,
                                          const cui_text_view_glyph *last) {
    cui_rect bounds = cui_text_view_include_cell(first->bounds, last->bounds);
    if (first->flags & CUI_TEXT_VIEW_GLYPH_MIXED_DIRECTION)
        for (const cui_text_view_glyph *g = first + 1; g < last; ++g)
            bounds = cui_text_view_include_cell(bounds, g->bounds);
    return bounds;
}
static void cui_text_view_background_fragment(cui_context *ui, cui_id id, cui_rect run,
                                              float origin, cui_rect fragment, cui_color color) {
    run.x += fragment.x - origin;
    run.w = fragment.w;
    cui_text_view_quad(ui, id, run, color);
}
static void cui_text_view_range_background(cui_context *ui, cui_id id, cui_rect run, float origin,
                                           const cui_text_view_glyph *first,
                                           const cui_text_view_glyph *last,
                                           cui_text_view_range range, cui_color color) {
    if (!color.a || range.begin >= range.end || range.begin >= last->text.end ||
        range.end <= first->text.begin)
        return;
    while (first->text.end <= range.begin)
        ++first;
    while (last->text.begin >= range.end)
        --last;
    if (!(first->flags & CUI_TEXT_VIEW_GLYPH_MIXED_DIRECTION)) {
        cui_text_view_background_fragment(ui, id, run, origin,
                                          cui_text_view_cell_bounds(first, last), color);
        return;
    }
    /* A source range may have separate visual intervals in a mixed span. */
    cui_rect fragment = first->bounds;
    size_t index = 0;
    for (const cui_text_view_glyph *g = first + 1; g <= last; ++g) {
        cui_rect cell = g->bounds;
        if (cell.w == 0)
            continue;
        if (fragment.w == 0) {
            fragment = cell;
        } else if (cell.x > fragment.x + fragment.w + .05f || cell.x + cell.w < fragment.x - .05f) {
            cui_text_view_background_fragment(ui, id ^ (UINT64_C(0x9e3779b97f4a7c15) * index++),
                                              run, origin, fragment, color);
            fragment = cell;
        } else {
            fragment = cui_text_view_include_cell(fragment, cell);
        }
    }
    cui_text_view_background_fragment(ui, id ^ (UINT64_C(0x9e3779b97f4a7c15) * index), run, origin,
                                      fragment, color);
}

static size_t cui_text_view_collect_colors(const cui_text_view_state *s,
                                           const cui_text_view_glyph *first,
                                           const cui_text_view_glyph *last,
                                           cui_text_view_presentation p, cui_text_view_options o,
                                           size_t offset) {
    size_t count = 0;
    const size_t start = first->text.begin - offset;
    for (const cui_text_view_glyph *g = first; g <= last; ++g) {
        cui_color color = cui_text_view_foreground(s, g, p.style, o);
        color.a = (uint8_t)(color.a * cui_text_view_stream_opacity(s, g->text.begin));
        const size_t end = g->text.end - start;
        if (count && cui_text_view_color_equal(p.colors[count - 1].color, color))
            p.colors[count - 1].byte_end = end;
        else
            p.colors[count++] = (cui_text_color_span){g->text.begin - start, end, color};
    }
    return count;
}

static void cui_text_view_paint_colored_text(cui_context *ui, cui_id leaf,
                                             const cui_text_view_glyph *first,
                                             const cui_text_view_glyph *last, cui_str line,
                                             cui_text_line_source source, cui_text_style face,
                                             const cui_text_color_span *colors, size_t count,
                                             cui_rect bounds, float text_left, float ink_offset,
                                             bool link) {
    const bool contextual = source.paragraph.data != NULL;
    if (!contextual)
        source = (cui_text_line_source){line, 0, line.length};
    const cui_color base = colors[0].color;
    if ((!contextual && count == 1) ||
        !cui_text_context_line_colored(ui, source, first->font_size, base, first->line_height, face,
                                       colors + 1, count - 1))
        cui_text_line(ui, line, first->font_size, base, first->line_height, face);

    const bool strike = (first->flags & CUI_TEXT_VIEW_STRIKE) != 0;
    if (!link && !strike)
        return;
    const size_t start = first->text.begin - source.byte_start;
    const cui_text_view_glyph *g = first;
    for (size_t i = 0; i < count; ++i) {
        const cui_text_view_range bytes = {start + colors[i].byte_start,
                                           start + colors[i].byte_end};
        const cui_text_view_glyph *end = g;
        while (end < last && end->text.end < bytes.end)
            ++end;
        const cui_id id = leaf ^ (UINT64_C(0x9e3779b97f4a7c15) * i);
        if (link)
            cui_text_view_range_background(ui, id ^ UINT64_C(0x756e646572000000),
                                           (cui_rect){0, bounds.h - 2 - ink_offset, bounds.w, 1},
                                           text_left, g, end, bytes, colors[i].color);
        if (strike)
            cui_text_view_range_background(ui, id ^ UINT64_C(0x737472696b000000),
                                           (cui_rect){0, bounds.h * .5f - ink_offset, bounds.w, 1},
                                           text_left, g, end, bytes, colors[i].color);
        g = end + 1;
    }
}

typedef struct {
    cui_text_view_link_handler handler;
    cui_id previous_secondary, next_secondary;
} cui_text_view_link_dispatch;
static bool cui_text_view_secondary(cui_id *captured, cui_id link, cui_id target,
                                    const cui_event *e) {
    if (e->type == CUI_EVENT_CANCEL) {
        *captured = 0;
    } else if (e->pointer_button == CUI_POINTER_SECONDARY) {
        if (e->type == CUI_EVENT_POINTER_DOWN)
            *captured = target;
        else if (e->type == CUI_EVENT_POINTER_UP) {
            bool same_link = *captured == link && target == link;
            *captured = 0;
            return same_link;
        }
    }
    return false;
}
static bool cui_text_view_link_evidence(cui_context *ui, cui_id owner, cui_id link, size_t index,
                                        const cui_event *e, bool secondary,
                                        cui_text_view_link_event *out) {
    if (secondary) {
        if (!cui_component_event_init(&out->metadata, CUI_COMPONENT_EVENT_ACTIVATE, owner,
                                      CUI_COMPONENT_EVENT_SOURCE_POINTER) ||
            !cui_component_event_set_frame_index(&out->metadata, cui_frame_sequence(ui), index))
            return false;
        out->secondary = true;
        out->secondary_release = (cui_pointer_activation_sample){.x = e->x,
                                                                 .y = e->y,
                                                                 .modifiers = e->modifiers,
                                                                 .click_count = e->click_count,
                                                                 .type = e->pointer_type,
                                                                 .button = e->pointer_button,
                                                                 .contact = e->pointer_id,
                                                                 .device = e->pointer_device};
        return true;
    }
    cui_activation_snapshot snapshot;
    if (!cui_event_activation_snapshot(ui, index, &snapshot) || snapshot.target != link ||
        !cui_component_event_from_activation(&out->metadata, CUI_COMPONENT_EVENT_ACTIVATE,
                                             &snapshot))
        return false;
    out->metadata.target = owner;
    return true;
}
static void cui_text_view_link(cui_context *ui, cui_id owner, cui_id id,
                               const cui_text_view_state *s, cui_text_view_range uri,
                               bool activated, cui_text_view_options o,
                               cui_text_view_link_dispatch *dispatch) {
    if (!dispatch || !cui_pointer_scope_allowed(ui, owner))
        return;
    size_t count;
    const cui_event *events = cui_frame_events(ui, &count);
    cui_id captured = dispatch->previous_secondary;
    char decoded[CUI_TEXT_VIEW_BYTE_LIMIT];
    cui_str url = {0};
    for (size_t i = 0; i < count; ++i) {
        const cui_event *e = &events[i];
        bool consumed = cui_event_consumed(ui, i);
        /* A down on another fragment replaces the capture. Even a consumed up
         * or cancel ends it. Only the link currently being submitted can fire. */
        cui_id target = 0;
        if (!consumed && e->pointer_button == CUI_POINTER_SECONDARY &&
            (e->type == CUI_EVENT_POINTER_DOWN || e->type == CUI_EVENT_POINTER_UP) &&
            cui_event_target(ui, i) == id && cui_event_within_scope(ui, i, owner))
            target = id;
        bool secondary = cui_text_view_secondary(&captured, id, target, e);
        if (consumed || (!secondary && (!activated || cui_event_activation(ui, i) != id)))
            continue;
        cui_text_view_link_event event = {.link = id, .source_uri = uri};
        bool observe = dispatch->handler.fn &&
                       cui_text_view_link_evidence(ui, owner, id, i, e, secondary, &event);
        bool open = o.open_url && e->pointer_button == CUI_POINTER_PRIMARY;
        if (!observe && !o.on_link && !open)
            continue;
        if (!url.data) {
            size_t length;
            if (cui_text_view_decode_resource(s, uri, decoded, sizeof decoded, &length) !=
                CUI_TEXT_VIEW_OK)
                continue;
            url = (cui_str){decoded, length};
        }
        if (o.on_link) {
            o.on_link(url, e, o.link_user);
            (void)cui_consume_event(ui, i);
        } else if (open) {
            (void)o.open_url(url, o.link_user);
            (void)cui_consume_event(ui, i);
        }
        if (observe) {
            event.uri = url;
            dispatch->handler.fn(&event, dispatch->handler.user);
        }
    }
    if (captured == id)
        dispatch->next_secondary = id;
}
static float cui_text_view_list_line_shift(const cui_text_view_state *s, size_t block) {
    const cui_text_view_glyph *glyphs = s->workspace.glyphs;
    /* Layout appends glyphs in block order, even when runs are visually reordered. */
    size_t first = 0, end = s->glyph_count;
    while (first < end) {
        const size_t middle = first + (end - first) / 2;
        if (glyphs[middle].block < block)
            first = middle + 1;
        else
            end = middle;
    }
    const float top = s->workspace.blocks[block].bounds.y;
    for (size_t i = first;
         i < s->glyph_count && glyphs[i].block == block && glyphs[i].line_top == top; ++i) {
        /* An image expands the hit region to the whole row. The text cell
         * preserves the body line's actual vertical shift. */
        if (!(glyphs[i].flags & CUI_TEXT_VIEW_INLINE_IMAGE))
            return glyphs[i].bounds.y - top;
    }
    return 0;
}

static void cui_text_view_paint_list_prefix(cui_context *ui, cui_id part,
                                            const cui_text_view_block *b, cui_rect r,
                                            float prefix_width, cui_text_view_presentation p) {
    const cui_text_view_style style = p.style;
    if (b->task) {
        cui_begin_absolute_box(
            ui, part,
            (cui_box){.width = 14,
                      .height = 14,
                      .border_width = 1,
                      .border = style.foreground,
                      .background = b->checked ? style.foreground : (cui_color){0},
                      .padding = 1,
                      .align_x = CUI_ALIGN_CENTER,
                      .align_y = CUI_ALIGN_CENTER},
            (cui_rect){r.x, r.y + fmaxf(0, (style.line_height - 14) * .5f), 14, 14});
        if (b->checked) {
            float brightness = style.foreground.r * .2126f + style.foreground.g * .7152f +
                               style.foreground.b * .0722f;
            cui_checkmark(ui, 10,
                          brightness > 128 ? (cui_color){0, 0, 0, 255}
                                           : (cui_color){255, 255, 255, 255});
        }
        cui_end_box(ui);
    } else {
        cui_begin_absolute_box(ui, part, (cui_box){0},
                               (cui_rect){r.x, r.y, prefix_width, style.line_height});
        cui_text_line(ui, (cui_str){b->prefix_text, strlen(b->prefix_text)}, style.font_size,
                      style.foreground, style.line_height, p.face);
        cui_end_box(ui);
    }
}
static cui_str cui_text_view_link_label(const cui_text_view_state *s, size_t begin, size_t end,
                                        bool has_image, char *buffer) {
    const cui_text_view_glyph *glyphs = s->workspace.glyphs;
    cui_str rendered = cui_text_view_rendered_text(s);
    if (!has_image)
        return cui_text_view_slice(
            rendered, (cui_text_view_range){glyphs[begin].text.begin, glyphs[end - 1].text.end});
    cui_str source = cui_text_view_source(s);
    size_t used = 0;
    for (size_t i = begin; i < end; ++i) {
        const cui_text_view_span *span = &s->workspace.spans[glyphs[i].span];
        cui_str part = span->flags & CUI_TEXT_VIEW_INLINE_IMAGE
                           ? cui_text_view_slice(source, span->alt)
                           : cui_text_view_slice(rendered, glyphs[i].text);
        if (part.length > CUI_TEXT_VIEW_BYTE_LIMIT - used)
            break;
        if (part.length) {
            memcpy(buffer + used, part.data, part.length);
            used += part.length;
        }
    }
    return (cui_str){buffer, used}; /* Core copies the name during submission. */
}
static void cui_text_view_paint_range(cui_context *ui, cui_id id, const cui_theme *theme,
                                      cui_text_view_state *s, cui_text_view_presentation p,
                                      cui_text_view_options o, float scroll, float viewport,
                                      size_t begin, size_t finish, float origin_x, float origin_y,
                                      bool actions_only, cui_text_view_link_dispatch *dispatch) {
    const cui_text_view_style style = p.style;
    for (size_t i = begin; i < finish; ++i) {
        cui_text_view_block *b = &s->workspace.blocks[i];
        if (actions_only)
            continue;
        cui_rect r = b->bounds;
        cui_rect line = b->kind == CUI_TEXT_VIEW_IMAGE && b->image_ready ? b->image_line : r;
        if (line.y + line.h <= scroll || line.y >= scroll + viewport)
            continue;
        r.x -= origin_x;
        r.y -= origin_y;
        cui_id part = cui_text_view_part_id(id, UINT64_C(0x451ddbcb00000000), i);
        if (b->list_item && b->kind != CUI_TEXT_VIEW_LIST_ITEM &&
            b->kind != CUI_TEXT_VIEW_TABLE_CELL) {
            cui_rect prefix = r;
            if (b->kind == CUI_TEXT_VIEW_IMAGE && b->image_ready)
                prefix.y = b->image_line.y - origin_y;
            prefix.x -= b->list_prefix_width;
            cui_text_view_paint_list_prefix(ui, part ^ UINT64_C(0x70666978), b, prefix,
                                            b->list_prefix_width, p);
        }
        if (b->kind == CUI_TEXT_VIEW_CODE_BLOCK) {
            cui_text_view_quad(ui, part, r, style.code_background);
        } else if (b->kind == CUI_TEXT_VIEW_TABLE_CELL) {
            if (s->clamped && r.y + 4 + style.line_height > s->height &&
                style.line_height <= s->height)
                continue;
            cui_begin_absolute_box(
                ui, part,
                (cui_box){
                    .background = b->table_header ? style.code_background : style.table_background,
                    .border = style.border,
                    .custom_border_edges = true,
                    .border_edges =
                        {.left = o.table_mode == CUI_TEXT_VIEW_TABLE_WRAP && b->column == 0 ? 1 : 0,
                         .right = o.table_mode == CUI_TEXT_VIEW_TABLE_WRAP ||
                                          b->column + 1 < b->table_columns
                                      ? 1
                                      : 0,
                         .top = o.table_mode == CUI_TEXT_VIEW_TABLE_WRAP && b->row == 0 ? 1 : 0,
                         .bottom = o.table_mode == CUI_TEXT_VIEW_TABLE_WRAP ||
                                           b->row < s->workspace.blocks[finish - 1].row
                                       ? 1
                                       : 0}},
                r);
            cui_end_box(ui);
        } else if (b->kind == CUI_TEXT_VIEW_QUOTE)
            cui_text_view_quad(ui, part, (cui_rect){r.x, r.y, 3, r.h}, style.border);
        else if (b->kind == CUI_TEXT_VIEW_RULE)
            cui_text_view_quad(ui, part, r, style.border);
        else if (b->kind == CUI_TEXT_VIEW_LIST_ITEM || b->list_repeat_marker) {
            r.y += cui_text_view_list_line_shift(s, i);
            cui_text_view_paint_list_prefix(ui, part, b, r, b->text_inset, p);
        } else if (b->kind == CUI_TEXT_VIEW_IMAGE && b->image_ready) {
            cui_begin_absolute_box(ui, part, (cui_box){0}, r);
            (void)cui_paint_bitmap(ui, part ^ UINT64_C(0x696d616765000000),
                                   (cui_bitmap_paint){.bitmap = b->image, .opacity = 1},
                                   (cui_box){.width = r.w, .height = r.h});
            cui_end_box(ui);
        }
    }
    /* Link hit regions follow the full laid-out link line, independently of
     * selection/highlight/fade paint fragmentation. */
    for (size_t i = 0; i < s->glyph_count;) {
        cui_text_view_glyph *first = &s->workspace.glyphs[i];
        cui_text_view_span *span = &s->workspace.spans[first->span];
        if (actions_only || first->block < begin || first->block >= finish) {
            ++i;
            continue;
        }
        if (span->link.begin == span->link.end) {
            ++i;
            continue;
        }
        size_t end = i + 1;
        cui_rect r = first->bounds;
        bool has_image = (span->flags & CUI_TEXT_VIEW_INLINE_IMAGE) != 0;
        while (end < s->glyph_count) {
            const cui_text_view_glyph *g = &s->workspace.glyphs[end];
            const cui_text_view_span *next = &s->workspace.spans[g->span];
            if (g->block != first->block || g->line_top != first->line_top ||
                (g->flags & CUI_TEXT_VIEW_GLYPH_LINK_BREAK) ||
                next->link.begin != span->link.begin || next->link.end != span->link.end)
                break;
            r = cui_text_view_include_cell(r, g->bounds);
            const float bottom = fmaxf(r.y + r.h, g->bounds.y + g->bounds.h);
            r.y = fminf(r.y, g->bounds.y);
            r.h = bottom - r.y;
            has_image |= (next->flags & CUI_TEXT_VIEW_INLINE_IMAGE) != 0;
            ++end;
        }
        if (!cui_text_view_visible(s, r, scroll, viewport)) {
            i = end;
            continue;
        }
        cui_id link_id = cui_text_view_link_id(id, span->link.begin, first->text.begin);
        cui_text_view_block *block = &s->workspace.blocks[first->block];
        bool cell = block->kind == CUI_TEXT_VIEW_TABLE_CELL;
        r.x -= origin_x;
        r.y -= origin_y;
        cui_rect cell_bounds = block->bounds;
        cell_bounds.x -= origin_x;
        cell_bounds.y -= origin_y;
        if (cell) {
            cui_begin_absolute_box(ui, link_id ^ UINT64_C(0x63a471cf00000000),
                                   (cui_box){.clip = true}, cell_bounds);
            r.x -= cell_bounds.x;
            r.y -= cell_bounds.y;
        }
        cui_str label = cui_text_view_link_label(s, i, end, has_image, p.link_label_buffer);
        cui_interaction interaction =
            cui_interact(ui, link_id, CUI_ROLE_LINK, label, o.disabled, false, 0);
        cui_set_semantic_details(ui, link_id, (cui_semantic_details){.cursor = CUI_CURSOR_POINTER});
        cui_begin_absolute_box(ui, link_id, (cui_box){0}, r);
        cui_end_box(ui);
        cui_text_view_link(ui, id, link_id, s, span->link, interaction.activated, o, dispatch);
        if (cell)
            cui_end_box(ui);
        i = end;
    }
    cui_text_view_range selection = {s->anchor < s->cursor ? s->anchor : s->cursor,
                                     s->anchor > s->cursor ? s->anchor : s->cursor};
    const cui_str rendered = cui_text_view_rendered_text(s);
    cui_text_view_paragraph_cursor span_paragraph = {0}, block_paragraph = {0};
    size_t run_end = 0;
    bool colored = false;
    for (size_t i = 0; i < s->glyph_count;) {
        cui_text_view_glyph *first = &s->workspace.glyphs[i];
        if (actions_only || first->block < begin || first->block >= finish ||
            !cui_text_view_visible(s, first->bounds, scroll, viewport)) {
            ++i;
            continue;
        }
        const cui_text_view_span *span = &s->workspace.spans[first->span];
        const bool inline_image = (span->flags & CUI_TEXT_VIEW_INLINE_IMAGE) != 0;
        if (i >= run_end) {
            run_end = cui_text_view_run_end(s->workspace.glyphs, i, s->glyph_count);
            colored =
                !inline_image &&
                s->workspace.glyphs[run_end - 1].text.end - first->text.begin <= p.color_capacity;
        }
        cui_color color = {0};
        float opacity = 1;
        size_t end = run_end;
        if (!colored) {
            color = cui_text_view_foreground(s, first, style, o);
            opacity = cui_text_view_stream_opacity(s, first->text.begin);
            for (end = i + 1; end < run_end; ++end) {
                const cui_text_view_glyph *g = &s->workspace.glyphs[end];
                if (cui_text_view_stream_opacity(s, g->text.begin) != opacity ||
                    !cui_text_view_color_equal(cui_text_view_foreground(s, g, style, o), color))
                    break;
            }
        }
        cui_text_view_glyph *last = &s->workspace.glyphs[end - 1];
        cui_text_line_source context = {0};
        if (first->flags & CUI_TEXT_VIEW_GLYPH_BLOCK_CONTEXT)
            context =
                cui_text_view_paragraph_source(rendered, s->workspace.blocks[first->block].text,
                                               &block_paragraph, first->text.begin, last->text.end);
        else if (first->flags & CUI_TEXT_VIEW_GLYPH_SPAN_CONTEXT)
            context = cui_text_view_paragraph_source(rendered, span->text, &span_paragraph,
                                                     first->text.begin, last->text.end);
        const size_t color_count =
            colored ? cui_text_view_collect_colors(s, first, last, p, o, context.byte_start) : 0;
        cui_rect r = cui_text_view_cell_bounds(first, last);
        const float text_left = r.x;
        cui_id leaf = cui_text_view_part_id(id, UINT64_C(0x164b82d900000000), first->text.begin);
        bool is_link = span->link.end > span->link.begin;
        cui_text_view_block *block = &s->workspace.blocks[first->block];
        bool cell = block->kind == CUI_TEXT_VIEW_TABLE_CELL;
        r.x -= origin_x;
        r.y -= origin_y;
        cui_rect cell_bounds = block->bounds;
        cell_bounds.x -= origin_x;
        cell_bounds.y -= origin_y;
        if (cell) {
            cui_begin_absolute_box(ui, leaf ^ UINT64_C(0x63a471cf00000000), (cui_box){.clip = true},
                                   cell_bounds);
            r.x -= cell_bounds.x;
            r.y -= cell_bounds.y;
        }
        /* Background ranges use the laid-out advances without splitting the
         * foreground run, which would reshape the neighboring glyphs. */
        if (first->flags & CUI_TEXT_VIEW_CODE)
            cui_text_view_quad(ui, leaf ^ UINT64_C(0x719ccbbb), r, style.code_background);
        for (size_t h = 0; h < s->highlight_count; ++h) {
            const cui_text_view_highlight highlight = s->workspace.highlights[h];
            cui_text_view_range_background(ui, leaf ^ UINT64_C(0x9000000000000000) ^ (uint64_t)h, r,
                                           text_left, first, last, highlight.range,
                                           highlight.background);
        }
        if (first->flags & CUI_TEXT_VIEW_MARK)
            cui_text_view_quad(ui, leaf ^ UINT64_C(0x714c1d09), r, style.mark);
        if (o.selectable && !(s->selection_projected && (span->flags & CUI_TEXT_VIEW_INLINE_IMAGE)))
            cui_text_view_range_background(
                ui, leaf ^ UINT64_C(0x521e8438), r, text_left, first, last,
                s->selection_projected ? block->projected_selection : selection, style.selection);
        const cui_str line =
            cui_text_view_slice(cui_text_view_rendered_text(s),
                                (cui_text_view_range){first->text.begin, last->text.end});
        const cui_text_style face = cui_text_view_text_style(p.face, p.code_family, first->flags);
        const float ink_offset =
            inline_image ? 0 : cui_text_view_ink_offset(ui, line, first, block, p, face);
        cui_rect ink = r;
        ink.y += ink_offset;
        cui_begin_absolute_box(ui, leaf, (cui_box){.custom_opacity = true, .opacity = opacity},
                               ink);
        if (inline_image) {
            if (span->image_ready && span->image_bounds.w > 0 && span->image_bounds.h > 0) {
                cui_rect image = span->image_bounds;
                image.x -= first->bounds.x;
                image.y -= first->bounds.y;
                cui_begin_absolute_box(ui, leaf ^ UINT64_C(0x696d616765000000), (cui_box){0},
                                       image);
                cui_paint_bitmap(ui, leaf ^ UINT64_C(0x6269746d61700000),
                                 (cui_bitmap_paint){.bitmap = span->image, .opacity = 1},
                                 (cui_box){.width = image.w, .height = image.h});
                cui_end_box(ui);
            }
        } else if (colored) {
            cui_text_view_paint_colored_text(ui, leaf, first, last, line, context, face, p.colors,
                                             color_count, r, text_left, ink_offset, is_link);
        } else {
            if (!context.paragraph.data || !cui_text_context_line(ui, context, first->font_size,
                                                                  color, first->line_height, face))
                cui_text_line(ui, line, first->font_size, color, first->line_height, face);
            if (is_link)
                cui_text_view_quad(ui, leaf ^ UINT64_C(0x756e646572000000),
                                   (cui_rect){0, r.h - 2 - ink_offset, r.w, 1}, color);
            if (first->flags & CUI_TEXT_VIEW_STRIKE)
                cui_text_view_quad(ui, leaf ^ UINT64_C(0x737472696b000000),
                                   (cui_rect){0, r.h * .5f - ink_offset, r.w, 1}, color);
        }
        cui_end_box(ui);
        if (cell)
            cui_end_box(ui);

        i = end;
    }
    /* Actions paint after document glyphs so the code overlay covers underlying text. */
    for (size_t i = begin; i < finish; ++i) {
        cui_text_view_block *b = &s->workspace.blocks[i];
        cui_id part = cui_text_view_part_id(id, UINT64_C(0x451ddbcb00000000), i);
        if (b->actions_height > 0 && ((b->kind == CUI_TEXT_VIEW_CODE_BLOCK && o.code_actions) ||
                                      (b->kind == CUI_TEXT_VIEW_TABLE_CELL && o.table_actions))) {
            bool code = b->kind == CUI_TEXT_VIEW_CODE_BLOCK;
            float y = code ? b->bounds.y + 8
                           : b->bounds.y + b->bounds.h + 4 +
                                 (o.table_mode != CUI_TEXT_VIEW_TABLE_WRAP ? 1 : 0);
            cui_rect action_bounds = {code ? 8 : 0, y, code ? fmaxf(1, s->width - 16) : s->width,
                                      b->actions_height};
            if (!code) {
                size_t first = i;
                while (first > begin &&
                       s->workspace.blocks[first - 1].kind == CUI_TEXT_VIEW_TABLE_CELL &&
                       s->workspace.blocks[first - 1].table == b->table)
                    --first;
                action_bounds.x = s->workspace.blocks[first].table_frame.x;
                action_bounds.w = s->workspace.blocks[first].table_frame.w;
            }
            if (action_bounds.y + action_bounds.h <= scroll || action_bounds.y >= scroll + viewport)
                continue;
            action_bounds.x -= origin_x;
            action_bounds.y -= origin_y;
            cui_id action_id = part ^ UINT64_C(0x513b5e17);
            cui_begin_absolute_box(ui, action_id,
                                   (cui_box){.align_x = code ? CUI_ALIGN_END : CUI_ALIGN_START},
                                   action_bounds);
            if (code)
                cui_begin_box(
                    ui, action_id ^ UINT64_C(0x813b17),
                    (cui_box){.background = style.code_background, .radius = theme->radius});
            if (b->kind == CUI_TEXT_VIEW_CODE_BLOCK)
                o.code_actions(ui, action_id, theme,
                               cui_text_view_slice(cui_text_view_rendered_text(s), b->text),
                               cui_text_view_slice(cui_text_view_source(s), b->resource),
                               o.actions_user);
            else
                o.table_actions(ui, action_id, theme, s, b->table, o.actions_user);
            if (code)
                cui_end_box(ui);
            cui_end_box(ui);
        }
    }
}
static void cui_text_view_paint(cui_context *ui, cui_id id, const cui_theme *theme,
                                cui_text_view_state *s, cui_text_view_presentation p,
                                cui_text_view_options o, float top, float viewport,
                                cui_text_view_link_dispatch *dispatch) {
    const cui_text_view_style style = p.style;
    for (size_t i = 0; i < s->block_count; ++i) {
        const cui_text_view_block *block = &s->workspace.blocks[i];
        if (block->kind != CUI_TEXT_VIEW_TABLE_CELL || !block->list_item)
            continue;
        cui_rect prefix = block->table_frame;
        prefix.x -= block->list_prefix_width;
        cui_id part =
            cui_text_view_part_id(id, UINT64_C(0x451ddbcb00000000), i) ^ UINT64_C(0x70666978);
        cui_text_view_paint_list_prefix(ui, part, block, prefix, block->list_prefix_width, p);
    }
    if (o.table_mode == CUI_TEXT_VIEW_TABLE_WRAP) {
        cui_text_view_paint_range(ui, id, theme, s, p, o, top, viewport, 0, s->block_count, 0, 0,
                                  false, dispatch);
        return;
    }
    for (size_t first = 0; first < s->block_count;) {
        size_t end = first + 1;
        cui_text_view_block *block = &s->workspace.blocks[first];
        bool table = block->kind == CUI_TEXT_VIEW_TABLE_CELL;
        while (end < s->block_count &&
               (table ? s->workspace.blocks[end].kind == CUI_TEXT_VIEW_TABLE_CELL &&
                            s->workspace.blocks[end].table == block->table
                      : s->workspace.blocks[end].kind != CUI_TEXT_VIEW_TABLE_CELL))
            ++end;
        if (!table) {
            cui_text_view_paint_range(ui, id, theme, s, p, o, top, viewport, first, end, 0, 0,
                                      false, dispatch);
        } else {
            cui_rect frame = block->table_frame;
            cui_id scroll_id = cui_text_view_table_scroll_id(id, first);
            cui_begin_absolute_box(ui, scroll_id ^ UINT64_C(0x26ad123),
                                   (cui_box){.clip = true,
                                             .background = style.table_background,
                                             .border = style.border,
                                             .border_width = 1,
                                             .padding = 1,
                                             .radius = theme->radius},
                                   frame);
            cui_scroll_options scroll = {.width = fmaxf(1, frame.w - 2),
                                         .height = fmaxf(1, frame.h - 2),
                                         .content_width = fmaxf(1, block->table_track_width - 2),
                                         .content_height = fmaxf(1, frame.h - 2),
                                         .horizontal = true,
                                         .trap_horizontal = true,
                                         .hide_scrollbars = true,
                                         .axis_lock = true,
                                         .gesture_lock = true,
                                         .disabled = o.disabled};
            cui_theme scroll_theme = *theme;
            scroll_theme.surface = style.table_background;
            cui_scroll_options bars = cui_scroll_resolve(
                theme, (cui_scroll_options){.horizontal = true,
                                            .disabled = o.disabled,
                                            .scrollbar_style = o.scrollbar_style});
            cui_scrollbar_style skin = *bars.scrollbar_style;
            skin.reduced_motion |= o.reduced_motion;
            bars.scrollbar_style = &skin;
            cui_rect bar_viewport = {0, 0, scroll.width, scroll.height};
            cui_size bar_content = {scroll.content_width, scroll.height};
            cui_base_scrollbar_overlay(ui, scroll_id, &block->table_scroll.x,
                                       &block->table_scroll.y, bar_viewport, bar_content, bars);
            if (cui_scrollable_begin(ui, scroll_id, &scroll_theme, &block->table_scroll, scroll)) {
                cui_text_view_options body = o;
                body.table_actions = NULL;
                cui_text_view_paint_range(ui, id, theme, s, p, body, top, viewport, first, end,
                                          frame.x + 1, frame.y + 1, false, dispatch);
                cui_base_scrollable_finish(ui, scroll_id, &block->table_scroll, scroll);
                cui_set_box_scroll_offset(ui, scroll_id ^ UINT64_C(0x75b21b4d3cba0f89),
                                          -block->table_scroll.x, -block->table_scroll.y);
                bar_viewport.x = block->table_scroll.x;
                bar_viewport.y = block->table_scroll.y;
                cui_scrollbar_overlay_paint(ui, scroll_id, &scroll_theme, block->table_scroll.x,
                                            block->table_scroll.y, bar_viewport, bar_content, bars);
                cui_scrollable_end(ui, scroll_id, &scroll_theme, &block->table_scroll, scroll);
            }
            cui_end_box(ui);
            cui_text_view_paint_range(ui, id, theme, s, p, o, top, viewport, first, end, 0, 0, true,
                                      dispatch);
        }
        first = end;
    }
}
bool cui_text_view(cui_context *ui, cui_id id, const cui_theme *theme, cui_text_view_state *s,
                   cui_text_view_options o) {
    return cui_text_view_with_link_events(ui, id, theme, s, o, (cui_text_view_link_handler){0});
}
bool cui_text_view_with_link_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                    cui_text_view_state *s, cui_text_view_options o,
                                    cui_text_view_link_handler handler) {
    return cui_text_view_with_code_family_v1(ui, id, theme, s, o, 0, handler);
}
bool cui_text_view_with_code_family_v1(cui_context *ui, cui_id id, const cui_theme *theme,
                                       cui_text_view_state *s, cui_text_view_options o,
                                       uint32_t code_family, cui_text_view_link_handler handler) {
    return cui_text_view_with_scroll_anchor_v1(ui, id, theme, s, o, code_family, NULL, handler);
}
static bool cui_text_view_render(cui_context *ui, cui_id id, const cui_theme *theme,
                                 cui_text_view_state *s, cui_text_view_options o,
                                 uint32_t code_family,
                                 cui_text_view_scroll_anchor_v1 *scroll_anchor,
                                 cui_text_view_link_handler handler, float height_limit) {
    if (!ui || !id || !theme || !s || !isfinite(o.width) || !isfinite(o.height) ||
        !isfinite(o.dt) || o.dt < 0 || !isfinite(o.code_actions_height) ||
        o.code_actions_height < 0 || !isfinite(o.table_actions_height) ||
        o.table_actions_height < 0)
        return false;
    if (o.custom_motion && !cui_text_view_set_motion(s, o.motion))
        return false;
    cui_text_view_selection *shared = o.shared_selection;
    const bool owns_drag = shared && shared->dragging && shared->owner == id;
    float allocated;
    const bool definite = o.width < 0 && cui_core_query_column_inner_width(ui, &allocated);
    if (definite && allocated == 0) {
        cui_text_view_omit_geometry_internal(s, false);
        if (scroll_anchor)
            scroll_anchor->valid = false;
        if (owns_drag)
            shared->dragging = false;
        return true;
    }
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const cui_text_style face = defaults.style;
    cui_text_view_style style = o.custom_style ? o.style : cui_text_view_style_from_theme(theme);
    if (!o.custom_style) {
        if (defaults.fields & CUI_TEXT_DEFAULT_COLOR)
            style.foreground = defaults.color;
        if (defaults.font_size > 0 && style.font_size > 0) {
            style.line_height *= defaults.font_size / style.font_size;
            style.font_size = defaults.font_size;
        }
        style.line_height =
            cui_text_default_line_height(ui, defaults, style.font_size, face, style.line_height);
    }
    char resource[CUI_TEXT_VIEW_BYTE_LIMIT];
    cui_text_view_presentation presentation = {
        .style = style, .face = face, .code_family = code_family, .link_label_buffer = resource};
    const bool contextual_lines = (cui_text_capabilities(ui) & CUI_TEXT_CAP_COLOR_SPANS) != 0;
    cui_text_view_measurement measurement = {.ui = ui,
                                             .document = s,
                                             .face = face,
                                             .code_family = code_family,
                                             .combine_clusters = !o.highlighter && !o.stream_fade,
                                             .contextual_lines = contextual_lines};
    float width = o.width > 0         ? o.width
                  : definite          ? allocated
                  : s->viewport.w > 0 ? s->viewport.w
                                      : 320;
    float viewport = o.height > 0 ? o.height : s->viewport.h > 0 ? s->viewport.h : 240;
    cui_scroll_options body_scroll =
        cui_scroll_resolve(theme, (cui_scroll_options){.width = width,
                                                       .height = viewport,
                                                       .vertical = true,
                                                       .scrollbar_style = o.scrollbar_style});
    const bool flowing = height_limit > 0;
    float content_width = flowing        ? cui_scroll_private_flow_viewport_width(body_scroll)
                          : o.scrollable ? cui_scroll_layout(body_scroll).viewport.width
                                         : width;
    s->stream_fade = o.stream_fade;
    s->reduced_motion = o.reduced_motion;
    for (size_t i = 0; i < s->block_count; ++i)
        if (s->workspace.blocks[i].kind == CUI_TEXT_VIEW_IMAGE) {
            cui_text_view_block *b = &s->workspace.blocks[i];
            cui_bitmap bitmap = {0};
            size_t length;
            b->image_ready =
                o.image &&
                cui_text_view_decode_resource(s, b->resource, resource, sizeof resource, &length) ==
                    CUI_TEXT_VIEW_OK &&
                o.image((cui_str){resource, length}, &bitmap, o.image_user) &&
                cui_bitmap_valid(bitmap);
            b->image = bitmap;
        }
    for (size_t i = 0; i < s->span_count; ++i) {
        cui_text_view_span *span = &s->workspace.spans[i];
        if (!(span->flags & CUI_TEXT_VIEW_INLINE_IMAGE))
            continue;
        cui_bitmap bitmap = {0};
        size_t length;
        span->image_ready =
            o.image &&
            cui_text_view_decode_resource(s, span->resource, resource, sizeof resource, &length) ==
                CUI_TEXT_VIEW_OK &&
            o.image((cui_str){resource, length}, &bitmap, o.image_user) && bitmap.pixels &&
            bitmap.width && bitmap.height && bitmap.stride / 4 >= bitmap.width;
        span->image = bitmap;
    }
    const cui_text_view_layout_options layout = {
        .width = content_width,
        .font_size = style.font_size,
        .line_height = style.line_height,
        .paragraph_gap = style.paragraph_gap,
        .max_lines = o.max_lines,
        .scrollable = o.scrollable,
        .table_mode = o.table_mode,
        .font_metrics = cui_text_view_core_font_metrics,
        .font_metrics_user = &measurement,
        .code_actions_height = o.code_actions ? o.code_actions_height : 0,
        .table_actions_height = o.table_actions ? o.table_actions_height : 0};
    if (cui_text_view_validate_layout(s, layout, cui_text_view_core_measure) != CUI_TEXT_VIEW_OK)
        return false;
    /* Core routes queued pointer events against the last displayed bounds. */
    const bool previous_layout =
        o.selectable && !o.disabled && s->glyph_count && cui_core_previous_pointer_region(ui, id);
    if (owns_drag && !previous_layout)
        shared->dragging = false;
    if (!cui_begin_focus_scope_v1(ui, id, (cui_focus_scope_options_v1){.pass_escape = true}))
        return false;
    (void)cui_interact(ui, id, CUI_ROLE_GROUP, cui_text_view_rendered_text(s), o.disabled, false,
                       0);
    cui_semantic_details details = {.focusable = o.selectable,
                                    .pointer_activatable = o.selectable,
                                    .readonly = true,
                                    .cursor = o.selectable ? CUI_CURSOR_TEXT : CUI_CURSOR_DEFAULT};
    cui_set_semantic_details(ui, id, details);
    cui_text_view_reduce(ui, id, s, o, previous_layout);
    const bool can_anchor = scroll_anchor && o.scrollable && s->glyph_count && s->viewport.h > 0 &&
                            !s->reveal_pending && !s->selecting && !owns_drag &&
                            !s->scroll.dragging_y;
    const bool width_changed = can_anchor && s->width != content_width;
    float prior_position = -1;
    if (scroll_anchor) {
        if (!can_anchor || s->scroll.y != scroll_anchor->applied_scroll)
            scroll_anchor->valid = false;
        if (can_anchor) {
            prior_position = cui_text_view_scroll_anchor_position(s, scroll_anchor);
            const float previous_limit = fmaxf(0, s->height - s->viewport.h);
            if (prior_position < 0 || fminf(prior_position, previous_limit) != s->scroll.y) {
                *scroll_anchor = cui_text_view_capture_scroll_anchor(s);
                prior_position = cui_text_view_scroll_anchor_position(s, scroll_anchor);
            }
        }
    }
    const size_t drag_glyph = ((!shared && s->selecting) || (owns_drag && previous_layout))
                                  ? cui_text_view_nearest_glyph(s, s->selection_x, s->selection_y)
                                  : SIZE_MAX;
    const cui_text_view_glyph previous_drag_glyph =
        drag_glyph != SIZE_MAX ? s->workspace.glyphs[drag_glyph] : (cui_text_view_glyph){0};
    cui_text_color_span local_colors[32];
    if ((o.highlighter || o.stream_fade) && contextual_lines) {
        const size_t capacity =
            s->text_length < CUI_TEXT_COLOR_SPAN_MAX ? s->text_length : CUI_TEXT_COLOR_SPAN_MAX;
        /* One scratch buffer serves all visible lines, including table cells. A line has at
         * most one color per byte. Larger lines or allocation failure use the existing painter. */
        const size_t local_capacity = sizeof local_colors / sizeof local_colors[0];
        if (capacity > local_capacity)
            presentation.colors = malloc(capacity * sizeof(*presentation.colors));
        presentation.color_capacity = presentation.colors ? capacity : local_capacity;
        if (!presentation.colors)
            presentation.colors = local_colors;
        measurement.color_capacity = presentation.color_capacity;
    }
    /* Keep room for the ordinary document text within the native work limit. */
    measurement.context_bytes_remaining = CUI_TEXT_PREPARE_INPUT_LIMIT - s->text_length;
    const cui_text_view_project_glyphs_fn project =
        cui_has_text_geometry_line(ui) && (measurement.combine_clusters ||
                                           measurement.color_capacity || face.letter_spacing != 0)
            ? cui_text_view_project_glyphs
            : NULL;
    if (cui_text_view_layout_validated(s, layout, cui_text_view_core_measure, &measurement,
                                       project) != CUI_TEXT_VIEW_OK) {
        if (presentation.colors != local_colors)
            free(presentation.colors);
        s->glyph_count = 0;
        if (scroll_anchor)
            scroll_anchor->valid = false;
        cui_end_focus_scope(ui);
        return false;
    }
    cui_text_view_rebase_drag(s, previous_drag_glyph);
    if (scroll_anchor && scroll_anchor->valid) {
        /* Compare the line before scroll-range clamping so a height-only resize
         * keeps the ordinary offset. Font changes can move it at a fixed width. */
        const float next = cui_text_view_scroll_anchor_position(s, scroll_anchor);
        if (next < 0)
            scroll_anchor->valid = false;
        else if (width_changed || next != prior_position)
            s->scroll.y = scroll_anchor->applied_scroll =
                fminf(next, fmaxf(0, s->height - viewport));
    }
    if (!o.scrollable) {
        viewport = s->height;
        s->scroll.y = 0;
    }
    const bool keyboard_scroll = o.scrollable && !o.disabled && s->height > viewport;
    cui_set_tab_stop(ui, id, keyboard_scroll);
    if (keyboard_scroll && !details.focusable) {
        details.focusable = true;
        cui_set_semantic_details(ui, id, details);
    }
    body_scroll.disabled = o.disabled;
    body_scroll.content_height = s->height;
    cui_scroll_key_route scroll_keys = {.target = keyboard_scroll ? id : 0,
                                        .line_step = style.line_height,
                                        .edges = o.selectable ? CUI_SCROLL_EDGE_REQUIRED_COMMAND
                                                              : CUI_SCROLL_EDGE_OPTIONAL_COMMAND};
    /* Keep explicit reveal and live selection updates between keys and wheel. */
    if (keyboard_scroll && (s->reveal_pending || (s->selecting && !o.shared_selection))) {
        cui_base_scroll_keys(ui, &s->scroll, body_scroll, scroll_keys);
        scroll_keys.target = 0;
    }
    if (s->reveal_pending) {
        cui_rect r = {0};
        bool found = false;
        for (size_t i = 0; i < s->glyph_count; ++i) {
            cui_text_view_glyph *g = &s->workspace.glyphs[i];
            if ((s->reveal.begin >= g->text.begin && s->reveal.begin < g->text.end) ||
                (s->reveal.begin == s->text_length && i + 1 == s->glyph_count)) {
                r = g->bounds;
                found = true;
                break;
            }
        }
        if (!found)
            for (size_t i = 0; i < s->block_count; ++i) {
                cui_text_view_block *b = &s->workspace.blocks[i];
                if (s->reveal.begin >= b->text.begin && s->reveal.begin <= b->text.end) {
                    r = b->bounds;
                    found = true;
                    break;
                }
            }
        if (found && o.table_mode != CUI_TEXT_VIEW_TABLE_WRAP)
            for (size_t first = 0; first < s->block_count;) {
                cui_text_view_block *b = &s->workspace.blocks[first];
                if (b->kind != CUI_TEXT_VIEW_TABLE_CELL) {
                    ++first;
                    continue;
                }
                size_t end = first + 1;
                while (end < s->block_count &&
                       s->workspace.blocks[end].kind == CUI_TEXT_VIEW_TABLE_CELL &&
                       s->workspace.blocks[end].table == b->table)
                    ++end;
                if (s->reveal.begin >= b->text.begin &&
                    s->reveal.begin <= s->workspace.blocks[end - 1].text.end) {
                    float x = r.x - b->table_frame.x - 1,
                          viewport_width = fmaxf(1, b->table_frame.w - 2);
                    if (x < b->table_scroll.x)
                        b->table_scroll.x = x;
                    else if (x + r.w > b->table_scroll.x + viewport_width)
                        b->table_scroll.x = x + r.w - viewport_width;
                    b->table_scroll.x = fminf(fmaxf(0, b->table_scroll.x),
                                              fmaxf(0, b->table_track_width - b->table_frame.w));
                    r.x -= b->table_scroll.x;
                    break;
                }
                first = end;
            }
        if (found && o.scrollable) {
            if (r.y < s->scroll.y)
                s->scroll.y = r.y;
            else if (r.y + r.h > s->scroll.y + viewport)
                s->scroll.y = r.y + r.h - viewport;
            s->reveal_pending = false;
        } else if (found) {
            if (o.on_reveal)
                o.on_reveal((cui_rect){s->viewport.x + r.x, s->viewport.y + r.y, r.w, r.h},
                            o.reveal_user);
            s->reveal_pending = false;
        }
    }
    if (s->selecting && !o.shared_selection && o.scrollable && s->viewport.h > 0) {
        float speed = s->pointer_y < s->viewport.y + 12                   ? -120
                      : s->pointer_y > s->viewport.y + s->viewport.h - 12 ? 120
                                                                          : 0;
        float before = s->scroll.y;
        s->scroll.y = fminf(fmaxf(0, s->scroll.y + speed * o.dt), fmaxf(0, s->height - viewport));
        if (before != s->scroll.y) {
            cui_text_view_project_pointer(s, o.table_mode, true, s->pointer_x, s->pointer_y);
            cui_invalidate(ui);
        }
    }
    const bool focus_ring =
        !flowing && keyboard_scroll && cui_interaction_state(ui, id).focus_visible;
    cui_begin_box(ui, id,
                  (cui_box){.width = o.width,
                            .height = flowing        ? -1
                                      : o.scrollable ? o.height
                                                     : s->height,
                            .fixed_height = !o.scrollable,
                            .clip = true,
                            .inert = o.disabled,
                            .border = theme->focus,
                            .border_width = focus_ring ? 2 : 0});
    if (flowing)
        cui_core_clip_semantic_descendants(ui, id, true);
    (void)cui_track_bounds(ui, id, &s->viewport);
    cui_text_view_link_dispatch links = {.handler = handler};
    bool admit_links = !o.disabled && cui_frame_sequence(ui) && cui_pointer_scope_allowed(ui, id);
    if (admit_links && s->secondary_link && cui_core_previous_pointer_region(ui, s->secondary_link))
        links.previous_secondary = s->secondary_link;
    s->secondary_link = 0;
    cui_text_view_link_dispatch *dispatch = admit_links ? &links : NULL;
    bool projected = true;
    if (o.scrollable) {
        cui_theme scroll_theme = *theme;
        scroll_theme.surface = (cui_color){0};
        scroll_theme.scrollbar = *body_scroll.scrollbar_style;
        scroll_theme.scrollbar.reduced_motion |= o.reduced_motion;
        cui_id scroll_id = id ^ UINT64_C(0x891dd9c052ad9f04);
        body_scroll.scrollbar_style = &scroll_theme.scrollbar;
        if (flowing) {
            cui_scroll_private_begin_flow_y(ui, scroll_id, &scroll_theme, &s->scroll, body_scroll,
                                            scroll_keys, true);
            /* A larger viewport can reveal more trailing rows and clamp the
             * offset back near the end. The largest possible viewport covers
             * both edges for any final height within the Column. */
            const float top = fminf(s->scroll.y, fmaxf(0, s->height - height_limit));
            const float bottom = fminf(s->height, s->scroll.y + height_limit);
            if (top < bottom)
                cui_text_view_paint(ui, id, theme, s, presentation, o, top, bottom - top, dispatch);
            projected = cui_scroll_private_end_flow_y(
                ui, scroll_id, &scroll_theme, &s->scroll, body_scroll,
                (cui_scroll_y_projection){.focus_target = id, .selectable = o.selectable});
        } else if (cui_scroll_private_begin_with_keys(ui, scroll_id, &scroll_theme, &s->scroll,
                                                      body_scroll, scroll_keys)) {
            cui_text_view_paint(ui, id, theme, s, presentation, o, s->scroll.y, viewport, dispatch);
            cui_scrollable_end_ex(ui, scroll_id, &scroll_theme, &s->scroll, body_scroll);
        }
    } else
        cui_text_view_paint(ui, id, theme, s, presentation, o, 0, viewport, dispatch);
    if (presentation.colors != local_colors)
        free(presentation.colors);
    s->secondary_link = links.next_secondary;
    if (scroll_anchor && s->scroll.y != scroll_anchor->applied_scroll)
        scroll_anchor->valid = false;
    cui_end_box(ui);
    cui_core_focus_scope_own_escape_when_focused(
        ui, id,
        o.selectable && !o.disabled &&
            (s->anchor != s->cursor ||
             cui_text_view_shared_selection_has_text(o.shared_selection, id)));
    cui_end_focus_scope(ui);
    if (cui_text_view_advance(s, o.dt))
        cui_invalidate(ui);
    return projected;
}

bool cui_text_view_with_scroll_anchor_v1(cui_context *ui, cui_id id, const cui_theme *theme,
                                         cui_text_view_state *s, cui_text_view_options o,
                                         uint32_t code_family,
                                         cui_text_view_scroll_anchor_v1 *scroll_anchor,
                                         cui_text_view_link_handler handler) {
    return cui_text_view_render(ui, id, theme, s, o, code_family, scroll_anchor, handler, 0);
}

bool cui_text_view_private_flow_y(cui_context *ui, cui_id id, const cui_theme *theme,
                                  cui_text_view_state *s, cui_text_view_options o,
                                  uint32_t code_family,
                                  cui_text_view_scroll_anchor_v1 *scroll_anchor,
                                  float height_limit) {
    if (!o.scrollable || o.table_mode != CUI_TEXT_VIEW_TABLE_WRAP || o.code_actions ||
        o.table_actions || !isfinite(height_limit) || height_limit <= 0)
        return false;
    return cui_text_view_render(ui, id, theme, s, o, code_family, scroll_anchor,
                                (cui_text_view_link_handler){0}, height_limit);
}
