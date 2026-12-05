/* SPDX-License-Identifier: MIT */
#include "cui/cui_software.h"
#include "cui_shaped_text_bridge.h"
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
static cui_font *font, *arabic;
static cui_context *ui;
static cui_software *software;
static cui_draw_list_v2 frame;
static cui_canvas_text_tile tile;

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

static void render_overlap(unsigned width, unsigned height, float spacing, unsigned variant) {
    static const cui_text_gradient_stop stops[] = {{0, {150, 12, 30, 255}},
                                                   {1, {20, 70, 200, 255}}};
    static const cui_text_gradient_stop alternate[] = {{0, {100, 140, 12, 255}},
                                                       {1, {20, 70, 200, 255}}};
    static const cui_text_color_span inks[] = {{0, 2, {50, 110, 180, 170}},
                                               {0, 2, {190, 80, 45, 210}}};
    static cui_draw_command_v2 commands[8];
    static char trailing[6];
    memcpy(trailing, variant == 2 ? "fi BA" : "fi AB", sizeof trailing);
    cui_draw_command clipped[] = {
        {.type = CUI_DRAW_RECT, .bounds = {0, 0, width, height}, .color = {248, 243, 238, 255}},
        {.type = CUI_DRAW_CLIP_PUSH, .bounds = {13.25f, 16.75f, 210, 35}},
        {.type = CUI_DRAW_CLIP_PUSH, .bounds = {24.25f, 22.25f, 105.5f, 21.25f}},
        {.type = CUI_DRAW_TEXT,
         .bounds = {12, 10, 180, 48},
         .font_size = size,
         .text_style = {.letter_spacing = spacing},
         .text = cui_string("A سلام 123 B"),
         .text_paint =
             {.kind = CUI_TEXT_PAINT_LINEAR, .x0 = 12, .x1 = 192, .stops = stops, .stop_count = 2}},
        {.type = CUI_DRAW_RECT, .bounds = {52, 28, 22, 10}, .color = {40, 160, 65, 255}},
        {.type = CUI_DRAW_CLIP_POP},
        {.type = CUI_DRAW_CLIP_POP},
        {.type = CUI_DRAW_TEXT,
         .bounds = {12, 62, 180, 48},
         .font_size = size,
         .text_style = {.letter_spacing = spacing},
         .text = cui_string(trailing),
         .color = {50, 110, 180, 170}},
    };
    switch (variant) {
    case 1:
        clipped[2].bounds.w -= 25;
        break;
    case 3:
        clipped[7].color.a = 240;
        break;
    case 4:
        clipped[3].text_paint.stops = alternate;
        break;
    case 5:
    case 6:
        clipped[7].text_source = (cui_text_line_source){cui_string(trailing), 0, 5};
        clipped[7].text_colors = &inks[variant - 5];
        clipped[7].text_color_count = 1;
        break;
    case 7: {
        cui_draw_command rect = clipped[4];
        clipped[4] = clipped[3];
        clipped[3] = rect;
        break;
    }
    case 8:
    case 9:
        clipped[7].text = cui_string("A                         B");
        clipped[7].bounds.x = variant == 9 ? 320 : 12;
        clipped[7].bounds.w = width;
        break;
    case 10:
        clipped[7].bounds.w -= 10;
        clipped[7].bounds.h += 5;
        break;
    }
    for (size_t i = 0; i < sizeof clipped / sizeof *clipped; ++i)
        commands[i] = (cui_draw_command_v2){.kind = clipped[i].type, .payload.legacy = clipped[i]};
    frame = (cui_draw_list_v2){.header_size = sizeof frame,
                               .abi_version = CUI_DRAW_ABI_V2,
                               .command_stride = sizeof *commands,
                               .commands = commands,
                               .count = sizeof commands / sizeof *commands,
                               .width = width,
                               .height = height,
                               .background_output = CUI_BACKGROUND_OUTPUT_SRGBA8_CENTER_V1};
}

bool probe_render(unsigned sample, unsigned width, unsigned height, unsigned scale, float spacing,
                  unsigned variant) {
    const unsigned overlap = sizeof samples / sizeof *samples;
    if (sample > overlap || width < 96 || width > 600 || height < 64 || height > 360 || scale < 1 ||
        scale > 2)
        return false;
    assert(cui_software_resize(software, width * scale, height * scale));
    cui_software_v2_info info = {.size = sizeof info};
    assert(cui_software_query_v2(software, &info) == CUI_OK);
    if (sample == overlap) {
        render_overlap(width, height, spacing, variant);
    } else {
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
    }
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

size_t probe_commands(void) {
    return frame.count;
}

float probe_command(size_t index, unsigned field) {
    assert(index < frame.count && field < 9);
    const cui_draw_command *c = &frame.commands[index].payload.legacy;
    const float data[] = {c->type,    c->bounds.x, c->bounds.y, c->bounds.w, c->bounds.h,
                          c->color.r, c->color.g,  c->color.b,  c->color.a};
    return data[field];
}

int gallery_prepare_shaped_text(size_t index, unsigned width, unsigned height_pixels, float scale,
                                double left, double top, double right, double bottom,
                                size_t limit) {
    const cui_draw_command *c = index < frame.count ? &frame.commands[index].payload.legacy : NULL;
    return cui_canvas_text_prepare(&tile, font, c, width, height_pixels, scale, left, top, right,
                                   bottom, limit);
}

static unsigned char fixture_key[CUI_CANVAS_TEXT_KEY_CAPACITY];
size_t gallery_shaped_text_key(unsigned index) {
    if (index >= frame.count)
        return 0;
    return cui_canvas_text_key(fixture_key, &frame.commands[index].payload.legacy);
}
const unsigned char *gallery_shaped_text_key_data(void) {
    return fixture_key;
}

double gallery_shaped_text_field(unsigned field) {
    const unsigned data[] = {tile.x, tile.y, tile.width, tile.height};
    if (field < 4)
        return data[field];
    return field < 8 ? tile.ink[field - 4] : 0;
}

const unsigned char *gallery_shaped_text_pixels(void) {
    return tile.pixels;
}

void probe_destroy(void) {
    cui_canvas_text_release(&tile);
    cui_software_destroy(software);
    cui_destroy(ui);
    cui_font_close(font);
    cui_font_close(arabic);
    ui = NULL;
}
