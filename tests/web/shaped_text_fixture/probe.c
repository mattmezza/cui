/* SPDX-License-Identifier: MIT */
#include "cui/cui_software.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

static const char *const samples[] = {"A",
                                      "AB",
                                      "fi",
                                      "a\xcc\x81",
                                      "سلام",
                                      "A سلام 123 B",
                                      "A سلام 123 B and a fi ligature in flowing text"};
static const float size = 32;
static const unsigned height = 240;
static cui_font *font, *arabic;
static cui_context *ui;
static cui_software *software;
static cui_draw_list_v2 frame;

void probe_init(const unsigned char *latin, size_t latin_size, const unsigned char *rtl,
                size_t rtl_size) {
    assert(!ui);
    font = cui_font_open_memory(latin, latin_size);
    arabic = cui_font_open_memory(rtl, rtl_size);
    assert(font && arabic && cui_font_set_fallbacks(font, &arabic, 1));
    ui = cui_create((cui_config){.max_elements = 128,
                                 .max_commands = 128,
                                 .measure_user = font,
                                 .measure_styled = cui_font_measure_styled,
                                 .text_geometry = cui_font_text_geometry,
                                 .text_geometry_line = cui_font_text_geometry_line,
                                 .text_capabilities = cui_font_text_capabilities()});
    assert(ui && (cui_text_capabilities(ui) & CUI_TEXT_CAP_LETTER_SPACING));
    software = cui_software_create(1, 1, font);
    assert(software);
}

static cui_text_layout *layout(cui_str text, float spacing) {
    cui_text_layout *result = NULL;
    assert(cui_font_layout_line(font, text, size, (cui_text_style){.letter_spacing = spacing},
                                CUI_BIDI_AUTO_LTR, 0, SIZE_MAX, NULL,
                                &result) == CUI_TEXT_LAYOUT_OK);
    return result;
}

size_t probe_shaping(unsigned sample, float spacing) {
    assert(sample < sizeof samples / sizeof *samples && spacing != 0);
    const cui_str text = cui_string(samples[sample]);
    cui_text_layout *natural = layout(text, 0), *tracked = layout(text, spacing);
    cui_text_layout_view a, b;
    assert(cui_text_layout_get(natural, &a) && cui_text_layout_get(tracked, &b));
    assert(a.glyph_count == b.glyph_count && a.cluster_count == b.cluster_count);
    assert(a.run_count == b.run_count && a.paragraph_level == b.paragraph_level);
    if (sample == 4)
        assert((b.paragraph_level & 1u) && b.clusters[0].byte_start > 0);
    if (sample == 5)
        assert(!(b.paragraph_level & 1u) && b.run_count > 1);
    for (size_t i = 0; i < a.glyph_count; ++i) {
        assert(a.glyphs[i].glyph_id == b.glyphs[i].glyph_id);
        assert(a.glyphs[i].cluster_byte == b.glyphs[i].cluster_byte);
    }
    size_t eligible = 0;
    for (size_t i = 0; i < a.cluster_count; ++i) {
        assert(fabsf(b.clusters[i].left - a.clusters[i].left - eligible * spacing) < .02f);
        assert(a.clusters[i].byte_start == b.clusters[i].byte_start);
        assert(a.clusters[i].byte_end == b.clusters[i].byte_end);
        eligible += a.clusters[i].right > a.clusters[i].left;
    }
    assert(eligible > 0 && fabsf(b.width - a.width - (eligible - 1) * spacing) < .02f);
    cui_text_selection_rect selected[64];
    size_t selected_count;
    assert(cui_text_layout_selection(tracked, 0, text.length, selected, 64, &selected_count) ==
               CUI_TEXT_LAYOUT_OK &&
           selected_count == b.cluster_count);
    for (size_t i = 0; i < selected_count; ++i) {
        const cui_text_cluster cluster = b.clusters[i];
        assert(selected[i].byte_start == cluster.byte_start &&
               selected[i].byte_end == cluster.byte_end);
        assert(fabsf(selected[i].bounds.x - cluster.left) < .02f);
        assert(fabsf(selected[i].bounds.w - (cluster.right - cluster.left)) < .02f);
        cui_text_caret edges[2], hit;
        size_t count;
        assert(cui_text_layout_carets(tracked, cluster.byte_start, edges, 2, &count) ==
                   CUI_TEXT_LAYOUT_OK &&
               count > 0);
        for (size_t j = 0; j < count; ++j) {
            assert(cui_text_layout_hit_test(tracked, edges[j].x, edges[j].y, edges[j].affinity,
                                            &hit) == CUI_TEXT_LAYOUT_OK);
            assert(fabsf(edges[j].x - hit.x) < .02f);
            if (sample == 1)
                assert(hit.byte_offset == cluster.byte_start);
        }
    }
    assert(sample >= 4 || a.cluster_count == (sample == 1 ? 2u : 1u));
    cui_text_layout_destroy(tracked);
    cui_text_layout_destroy(natural);
    return eligible;
}

bool probe_reject_tracking(void) {
    cui_text_layout *sentinel = NULL;
    return cui_font_layout_line(font, cui_string("AB"), size,
                                (cui_text_style){.letter_spacing = -1000}, CUI_BIDI_AUTO_LTR, 0,
                                SIZE_MAX, NULL, &sentinel) == CUI_TEXT_LAYOUT_INVALID &&
           !sentinel;
}

bool probe_render(unsigned sample, unsigned width, unsigned scale, float spacing) {
    if (sample >= sizeof samples / sizeof *samples || width < 96 || width > 600 || scale < 1 ||
        scale > 2)
        return false;
    assert(cui_software_resize(software, width * scale, height * scale));
    cui_software_v2_info info = {.size = sizeof info};
    assert(cui_software_query_v2(software, &info) == CUI_OK);
    const cui_frame_v2_options settings = {.size = sizeof settings, .support = info.draw};
    assert(cui_begin_frame_v2(ui, width, height, 0, &settings));
    cui_begin_box(ui, 1, (cui_box){.width = width, .padding = 12});
    const cui_str text = cui_string(samples[sample]);
    const cui_text_color_span ink = {0, 1, {20, 100, 220, 255}};
    assert(cui_text_paragraph_colored(ui, text, size, (cui_color){200, 40, 20, 255}, 42,
                                      (cui_text_style){.letter_spacing = spacing}, sample == 6,
                                      text.length > 1 && sample != 4 ? &ink : NULL,
                                      text.length > 1 && sample != 4 ? 1 : 0));
    cui_end_box(ui);
    assert(cui_end_frame_v2(ui, &frame));
    info.defaults.scale_x = info.defaults.scale_y = scale;
    return cui_software_render_v2(software, &frame, (cui_color){0}, &info.defaults) == CUI_OK;
}

size_t probe_rows(void) {
    size_t count = 0;
    for (size_t i = 0; i < frame.count; ++i)
        count += frame.commands[i].kind == CUI_DRAW_TEXT;
    return count;
}

const unsigned char *probe_pixels(void) {
    return cui_software_pixels(software, NULL, NULL);
}

void probe_destroy(void) {
    cui_software_destroy(software);
    cui_destroy(ui);
    cui_font_close(font);
    cui_font_close(arabic);
    ui = NULL;
}
