/* SPDX-License-Identifier: MIT */
#include "cui/cui.h"
#include <assert.h>
#include <math.h>
#include <string.h>
#ifdef CUI_TEST_WRAP_RENDERER
#include "../../src/core/cui_text_paint_internal.h"
#include "cui/cui_choice.h"
#include "cui/cui_software.h"
#include "cui/cui_text.h"
#include "cui/cui_text_view.h"
#include <stdlib.h>
#endif
static cui_size measure(void *user, cui_str text, float size, cui_text_style style) {
    (void)size;
    unsigned *families = user;
    if (style.family)
        ++*families;
    size_t scalars = 0;
    for (size_t i = 0; i < text.length; ++i)
        scalars += ((unsigned char)text.data[i] & 0xc0u) != 0x80u;
    return (cui_size){(float)scalars * 10, 12};
}
static void valid_draw(const cui_draw_command *d) {
    assert(d->type == CUI_DRAW_TEXT && cui_text_line_source_valid(d->text_source));
    assert(d->text.length == d->text_source.byte_end - d->text_source.byte_start);
    assert(!memcmp(d->text.data, d->text_source.paragraph.data + d->text_source.byte_start,
                   d->text.length));
    size_t end = d->text_source.byte_start;
    for (size_t i = 0; i < d->text_color_count; ++i) {
        cui_text_color_span s = d->text_colors[i];
        assert(s.byte_start >= end && s.byte_end <= d->text_source.byte_end);
        assert(cui_text_line_source_valid(
            (cui_text_line_source){d->text_source.paragraph, s.byte_start, s.byte_end}));
        end = s.byte_end;
    }
}
static void wrapped_ranges(void) {
    unsigned families = 0;
    cui_context *ui = cui_create((cui_config){.measure_styled = measure,
                                              .measure_user = &families,
                                              .max_elements = 128,
                                              .frame_bytes = 16384});
    assert(ui && cui_begin_frame(ui, 200, 200, 0));
    char text[] = "Éé aa bb";
    cui_text_color_span spans[] = {{0, 7, {255, 0, 0, 255}}, {7, 10, {0, 255, 0, 255}}};
    cui_begin_box(ui, 11, (cui_box){.width = 50});
    assert(cui_text_paragraph_colored(ui, cui_string(text), 16, (cui_color){0}, 20,
                                      (cui_text_style){.family = 3, .weight = CUI_TEXT_WEIGHT_BOLD},
                                      true, spans, 2));
    cui_end_box(ui);
    memset(text, 'x', sizeof(text) - 1);
    cui_draw_list list = cui_end_frame(ui);
    assert(list.count == 2 && families > 0);
    valid_draw(&list.commands[0]);
    valid_draw(&list.commands[1]);
    assert(list.commands[0].text_source.byte_start == 0 &&
           list.commands[0].text_source.byte_end == 5);
    assert(list.commands[1].text_source.byte_start == 5 &&
           list.commands[1].text_source.byte_end == 10);
    assert(list.commands[0].text_color_count == 1 && list.commands[0].text_colors[0].byte_end == 5);
    assert(list.commands[1].text_color_count == 2 &&
           list.commands[1].text_colors[0].byte_start == 5);
    assert(list.commands[1].text_colors[1].byte_start == 7 &&
           list.commands[1].text_colors[1].color.g == 255);
    assert(list.commands[1].bounds.y - list.commands[0].bounds.y == 20);
    assert(cui_bounds(ui, 11).h == 40);
    /* Parent width changes in this frame, without prior-frame bounds. */
    assert(cui_begin_frame(ui, 200, 200, 0));
    cui_begin_box(ui, 11, (cui_box){.width = 120});
    assert(cui_text_paragraph_colored(ui, cui_string("Éé aa bb"), 16, (cui_color){0}, 20,
                                      (cui_text_style){0}, true, spans, 2));
    cui_end_box(ui);
    list = cui_end_frame(ui);
    assert(list.count == 1 && cui_bounds(ui, 11).h == 20);
    /* Different original ranges sharing one paragraph retain distinct identity. */
    assert(cui_begin_frame(ui, 200, 200, 0));
    cui_str shared = cui_string("AA BB CC");
    cui_text_color_span blue = {0, 8, {0, 0, 255, 255}};
    cui_text_color_span red = {0, 8, {255, 0, 0, 255}};
    assert(cui_text_paragraph_colored(ui, shared, 16, (cui_color){0}, 20, (cui_text_style){0}, true,
                                      &blue, 1));
    assert(cui_text_paragraph_colored(ui, shared, 16, (cui_color){0}, 20, (cui_text_style){0}, true,
                                      &red, 1));
    list = cui_end_frame(ui);
    assert(list.count == 2);
    assert(list.commands[0].text_colors[0].color.b == 255 &&
           list.commands[1].text_colors[0].color.r == 255);
    assert(list.commands[0].text.data != list.commands[1].text.data);
    cui_destroy(ui);
}

static void wrapped_height_survives_vertical_pressure(bool row) {
    unsigned families = 0;
    cui_context *ui =
        cui_create((cui_config){.measure_styled = measure, .measure_user = &families});
    assert(ui);
    const float widths[] = {54, 96, 54, 54};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        const bool limited = i == 3;
        assert(cui_begin_frame(ui, 160, 120, 0));
        cui_begin_box(ui, 1, (cui_box){.width = widths[i], .height = 58, .gap = 6});
        cui_begin_box(
            ui, 2, (cui_box){.width = -1, .height = limited ? 25 : 0, .clip = limited, .row = row});
        cui_begin_box(ui, 3, (cui_box){.width = widths[i] - 6});
        assert(
            cui_text_paragraph(ui, cui_string("WW WW"),
                               (cui_text_paragraph_options){.font_size = 16, .line_height = 20}));
        cui_end_box(ui);
        if (row) {
            cui_begin_box(ui, 5, (cui_box){.width = 6, .height = 24});
            cui_end_box(ui);
        }
        cui_end_box(ui);
        cui_begin_box(ui, 4, (cui_box){.width = -1, .height = 25});
        cui_end_box(ui);
        cui_end_box(ui);
        const cui_draw_list list = cui_end_frame(ui);
        const cui_rect heading = cui_bounds(ui, 2), text = cui_bounds(ui, 3);
        const float row_height = i == 1 ? 20 : 40;
        assert(cui_last_error(ui) == CUI_OK);
        assert(cui_bounds(ui, 1).h == 58 && text.h == row_height);
        const float heading_height = limited ? 25 : (row && i == 1) ? 24 : row_height;
        assert(heading.h == heading_height);
        assert(cui_bounds(ui, 4).y == heading.y + heading.h + 6);
        if (!limited) {
            assert(list.count == (i == 1 ? 1 : 2));
            for (size_t row = 0; row < list.count; ++row)
                valid_draw(&list.commands[row]);
        }
    }
    cui_destroy(ui);
}

static cui_size measure_kerned(void *user, cui_str text, float size, cui_text_style style) {
    (void)user;
    (void)size;
    (void)style;
    float width = (float)text.length * 10;
    for (size_t i = 1; i < text.length; ++i)
        if (text.data[i - 1] == 'A' && text.data[i] == 'V')
            width -= 3;
    return (cui_size){width, 20};
}

static void kerned_word_survives_a_soft_wrap(void) {
    cui_context *ui = cui_create((cui_config){.measure_styled = measure_kerned});
    assert(ui);
    const cui_str text = cui_string("AVAVAV next");
    const cui_text_color_span span = {0, 6, {200, 10, 20, 255}};
    const float widths[] = {53, 115, 53};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        assert(cui_begin_frame(ui, 160, 160, 0));
        cui_begin_box(ui, 1, (cui_box){.width = widths[i]});
        assert(cui_text_paragraph_colored_aligned(ui, text, 16, (cui_color){0}, 20,
                                                  (cui_text_style){0}, true, &span, 1,
                                                  CUI_TEXT_ALIGN_CENTER));
        cui_end_box(ui);
        const cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(list.count == (i == 1 ? 1 : 2));
        assert(cui_bounds(ui, 1).h == (i == 1 ? 20 : 40));
        const cui_draw_command *first = &list.commands[0];
        valid_draw(first);
        assert(first->text_source.byte_end == (i == 1 ? text.length : 6));
        assert(first->text_color_count == 1 && first->text_colors[0].byte_end == 6);
        const float measured = i == 1 ? 101 : 51;
        assert(first->bounds.w == measured && first->bounds.x == (widths[i] - measured) / 2);
        if (i != 1) {
            valid_draw(&list.commands[1]);
            assert(list.commands[1].text_source.byte_start == 6);
            assert(list.commands[1].text_source.byte_end == text.length);
        }
    }
    cui_destroy(ui);
}
static void paragraphs(void) {
    unsigned families = 0;
    cui_context *ui = cui_create((cui_config){.measure_styled = measure,
                                              .measure_user = &families,
                                              .max_elements = 128,
                                              .frame_bytes = 16384});
    const char *text = "a\r\n\nb\xe2\x80\xa8"
                       "c\xe2\x80\xa9"
                       "d\xc2\x85"
                       "e\rf\n";
    cui_text_color_span span = {0, strlen(text), {3, 4, 5, 255}};
    assert(ui && cui_begin_frame(ui, 200, 300, 0));
    cui_begin_box(ui, 12, (cui_box){.width = 100});
    assert(cui_text_paragraph_colored(ui, cui_string(text), 16, (cui_color){0}, 20,
                                      (cui_text_style){0}, true, &span, 1));
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    assert(list.count == 6 && cui_bounds(ui, 12).h == 160);
    const float ys[] = {4, 44, 64, 84, 104, 124};
    for (size_t i = 0; i < 6; ++i) {
        valid_draw(&list.commands[i]);
        assert(list.commands[i].text.length == 1 && list.commands[i].text.data[0] == 'a' + (char)i);
        assert(list.commands[i].bounds.y == ys[i] && list.commands[i].bounds.h == 20);
        assert(list.commands[i].text_color_count == 1 &&
               list.commands[i].text_colors[0].color.r == 3);
    }
    assert(list.commands[1].text_source.paragraph.length == 5);
    assert(!memcmp(list.commands[1].text_source.paragraph.data,
                   "b\xe2\x80\xa8"
                   "c",
                   5));
    assert(list.commands[2].text_source.paragraph.data ==
           list.commands[1].text_source.paragraph.data);
    assert(list.commands[2].text_source.byte_start == 4 &&
           list.commands[2].text_colors[0].byte_start == 4);
    assert(cui_begin_frame(ui, 200, 300, 0));
    cui_begin_box(ui, 12, (cui_box){.width = 100});
    assert(cui_text_paragraph_colored(ui, cui_string("\n\n"), 16, (cui_color){0}, 20,
                                      (cui_text_style){0}, true, NULL, 0));
    cui_end_box(ui);
    list = cui_end_frame(ui);
    assert(list.count == 0 && cui_bounds(ui, 12).h == 60);
    assert(cui_begin_frame(ui, 200, 300, 0));
    assert(cui_text_paragraph_colored(ui, cui_string("a b c"), 16, (cui_color){0}, 20,
                                      (cui_text_style){0}, false, NULL, 0));
    list = cui_end_frame(ui);
    assert(list.count == 1 && list.commands[0].text.length == 5);
    cui_destroy(ui);
}
static void failures(void) {
    cui_context *ui = cui_create(
        (cui_config){.max_elements = 16, .frame_bytes = 48 + 2 * sizeof(cui_text_color_span)});
    assert(ui);
    assert(cui_begin_frame(ui, 200, 100, 0));
    assert(!cui_text_paragraph_colored(ui, cui_string("\xf0\x80\x80\x80"), 16, (cui_color){0}, 20,
                                       (cui_text_style){0}, true, NULL, 0));
    const cui_str truncated = cui_string("first\r\nnext\xe2\x80\xa8"
                                         "last\xc2");
    assert(!cui_text_paragraph_colored(ui, truncated, 16, (cui_color){0}, 20, (cui_text_style){0},
                                       true, NULL, 0));
    cui_text_color_span broken = {1, 2, {0}};
    assert(!cui_text_paragraph_colored(ui, cui_string("é"), 16, (cui_color){0}, 20,
                                       (cui_text_style){0}, true, &broken, 1));
    char large[256];
    memset(large, 'x', sizeof(large));
    assert(!cui_text_paragraph_colored(ui, (cui_str){large, sizeof(large)}, 16, (cui_color){0}, 20,
                                       (cui_text_style){0}, true, NULL, 0));
    assert(cui_text_paragraph_colored(ui, cui_string("ok"), 16, (cui_color){0}, 20,
                                      (cui_text_style){0}, true, NULL, 0));
    cui_draw_list list = cui_end_frame(ui);
    assert(list.count == 1 && list.commands[0].text.length == 2);
    assert(cui_begin_frame(ui, 200, 100, 0));
    assert(!cui_text_context_line_colored(ui,
                                          (cui_text_line_source){cui_string("a\xe2\x80\xa8"
                                                                            "b"),
                                                                 0, 5},
                                          16, (cui_color){0}, 20, (cui_text_style){0}, NULL, 0));
    assert(!cui_text_context_line_colored(ui, (cui_text_line_source){cui_string("a\nb"), 0, 3}, 16,
                                          (cui_color){0}, 20, (cui_text_style){0}, NULL, 0));
    assert(cui_text_context_line_colored(ui, (cui_text_line_source){cui_string("a b"), 0, 3}, 16,
                                         (cui_color){0}, 20, (cui_text_style){0}, NULL, 0));
    list = cui_end_frame(ui);
    assert(list.count == 1);
    cui_destroy(ui);
    ui = cui_create((cui_config){
        .measure_styled = measure,
        .measure_user = &(unsigned){0},
        .max_elements = 64,
        .frame_bytes = 48 + 17 * (2 * sizeof(size_t) + sizeof(float) + sizeof(uint32_t)) +
                       2 * sizeof(cui_text_color_span)});
    assert(ui && cui_begin_frame(ui, 200, 300, 0));
    cui_begin_box(ui, 1, (cui_box){.width = 40});
    cui_text_color_span all = {0, 17, {255, 0, 0, 255}};
    assert(cui_text_paragraph_colored(ui, cui_string("aa aa aa aa aa aa"), 16, (cui_color){0}, 20,
                                      (cui_text_style){0}, true, &all, 1));
    cui_end_box(ui);
    list = cui_end_frame(ui);
    assert(list.count == 0 && cui_last_error(ui) == CUI_ERROR_CAPACITY);
    cui_destroy(ui);
}
#ifdef CUI_TEST_WRAP_RENDERER
static cui_size font_measure(void *user, cui_str text, float size, cui_text_style style) {
    return cui_font_measure_styled(user, text, size, style);
}
static void tracked_paragraph_width(cui_font *font) {
    const uint32_t capabilities = cui_font_text_capabilities();
    if (!(capabilities & CUI_TEXT_CAP_LETTER_SPACING))
        return;
    cui_context *ui = cui_create((cui_config){.measure_styled = font_measure,
                                              .measure_user = font,
                                              .text_geometry_line = cui_font_text_geometry_line,
                                              .text_capabilities = capabilities,
                                              .max_elements = 128});
    assert(ui);
    const cui_str paragraph = cui_string("AV AV AV AV\xe2\x80\xa8"
                                         "AV\r\n");
    const cui_text_style style = {.letter_spacing = 3};
    for (int fitted = 0; fitted <= 1; ++fitted) {
        assert(cui_begin_frame(ui, 300, 160, 0));
        float natural, measured;
        assert(cui_core_preferred_paragraph_width(ui, paragraph, 18, 24, style, false, &natural));
        assert(natural > 40);
        assert(cui_core_measure_paragraph_height(ui, paragraph, 18, 24, style, CUI_TEXT_WRAP_NONE,
                                                 40, &measured));
        cui_begin_box(ui, 1, (cui_box){.width = fitted ? 0 : 40, .clip = !fitted});
        assert(cui_text_paragraph_colored_aligned(ui, paragraph, 18, (cui_color){0, 0, 0, 255}, 24,
                                                  style, false, NULL, 0, CUI_TEXT_ALIGN_LEFT));
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const cui_rect bounds = cui_bounds(ui, 1);
        assert(fabsf(bounds.w - (fitted ? natural : 40)) < .05f && bounds.h == measured &&
               measured == 72);
        size_t found = 0;
        for (size_t i = 0; i < list.count; ++i) {
            const cui_draw_command *draw = &list.commands[i];
            if (draw->type != CUI_DRAW_TEXT)
                continue;
            valid_draw(draw);
            assert(draw->text_style.letter_spacing == style.letter_spacing && found < 2);
            if (!found)
                assert(draw->text_source.byte_start == 0 && draw->text_source.byte_end == 11 &&
                       fabsf(draw->bounds.w - natural) < .05f);
            else
                assert(draw->text_source.byte_start == 14 && draw->text_source.byte_end == 16);
            found++;
        }
        assert(found == 2);
    }
    const float widths[] = {200, 44, 33};
    float wide_height = 0;
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        const float width = widths[i];
        const cui_text_wrap_mode wrap = i == 2 ? CUI_TEXT_WRAP_ANYWHERE : CUI_TEXT_WRAP_WORDS;
        assert(cui_begin_frame(ui, 300, 260, 0));
        float measured;
        assert(
            cui_core_measure_paragraph_height(ui, paragraph, 18, 0, style, wrap, width, &measured));
        cui_begin_box(ui, 1, (cui_box){.width = width});
        assert(cui_core_text_paragraph_painted(ui, paragraph, 18, 0, style, wrap,
                                               CUI_TEXT_ALIGN_LEFT,
                                               (cui_text_paint){.color = {0, 0, 0, 255}}, true));
        cui_end_box(ui);
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(fabsf(cui_bounds(ui, 1).h - measured) < .05f);
        if (i == 0)
            wide_height = measured;
        else
            assert(measured > wide_height);
    }
    cui_destroy(ui);
}
static void text_view_ligature(cui_context *ui, cui_text_view_state *view, const cui_theme *theme) {
    const cui_str text = cui_string("office");
    const cui_text_line_source source = {text, 0, text.length};
    cui_text_geometry geometry = {0};
    assert(cui_get_text_geometry_line(ui, source, 24, (cui_text_style){0}, &geometry) ==
           CUI_TEXT_LAYOUT_OK);
    cui_text_selection_rect rects[8];
    size_t count = 0;
    assert(geometry.ops->selection(geometry.session, 0, text.length, rects, 8, &count) ==
           CUI_TEXT_LAYOUT_OK);
    cui_release_text_geometry(&geometry);
    size_t index = 0;
    while (index < count && rects[index].byte_end - rects[index].byte_start <= 1)
        ++index;
    if (index == count)
        return; /* Some supplied test fonts omit Latin ligatures. */

    const size_t start = rects[index].byte_start, end = rects[index].byte_end;
    assert(cui_text_view_set_text(view, text) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(view, start, start + 1));
    cui_text_view_options options = cui_text_view_default();
    const float widths[] = {168, 4};
    cui_text_view_glyph *glyphs = view->workspace.glyphs;
    for (size_t frame = 0; frame < 2; ++frame) {
        options.width = widths[frame];
        assert(cui_begin_frame(ui, 200, 260, 0));
        cui_begin_box(ui, 1, (cui_box){0});
        assert(cui_set_text_defaults_v2(
            ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FONT_SIZE, .font_size = 24}));
        assert(cui_text_view(ui, 2, theme, view, options));
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        if (frame == 1) {
            assert(view->selecting && view->glyph_count == text.length);
            assert(glyphs[start].bounds.y < glyphs[end - 1].bounds.y);
            assert(view->selection_y >= glyphs[end - 1].bounds.y &&
                   view->selection_y < glyphs[end - 1].bounds.y + glyphs[end - 1].bounds.h);
            continue;
        }
        assert(view->glyph_count == count);
        const cui_text_view_glyph *ligature = &glyphs[index];
        assert(ligature->text.begin == start && ligature->text.end == end);
        const cui_rect b = ligature->bounds;
        assert(fabsf(b.x - rects[index].bounds.x) < .05f &&
               fabsf(b.w - rects[index].bounds.w) < .05f);
        assert(cui_text_view_hit(view, b.x + b.w * .25f, b.y + 2) == start);
        assert(cui_text_view_hit(view, b.x + b.w * .75f, b.y + 2) == end);
        const cui_str selected = cui_text_view_selected_text(view);
        assert(selected.length == 1 && selected.data[0] == text.data[start]);
        bool selected_cluster = false;
        for (size_t i = 0; i < list.count; ++i) {
            const cui_draw_command *cmd = &list.commands[i];
            if (cmd->type == CUI_DRAW_RECT &&
                !memcmp(&cmd->color, &theme->selection, sizeof(theme->selection))) {
                assert(fabsf(cmd->bounds.x - view->viewport.x - b.x) < .05f);
                assert(fabsf(cmd->bounds.w - b.w) < .05f);
                selected_cluster = true;
            }
        }
        assert(selected_cluster);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                               .pointer_button = CUI_POINTER_PRIMARY,
                                               .x = view->viewport.x + b.x + b.w * .75f,
                                               .y = view->viewport.y + b.y + 2}));
    }
}
static const cui_draw_command *sole_view_text(cui_draw_list list) {
    const cui_draw_command *text = NULL;
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].type == CUI_DRAW_TEXT) {
            assert(!text);
            text = &list.commands[i];
        }
    assert(text);
    valid_draw(text);
    return text;
}

static bool syntax_color(cui_str code, cui_str language, size_t byte, cui_color *color,
                         void *user) {
    size_t *visited = user;
    const size_t offsets[] = {0, 1, 2, 4, 5};
    assert(code.length >= 6 && !memcmp(code.data, "AV\xc3\xa9VA", 6));
    assert(language.length == 1 && language.data[0] == 'c');
    assert(*visited < sizeof offsets / sizeof offsets[0] && byte == offsets[(*visited)++]);
    *color = (cui_color){240, 10, 50, 255};
    return byte >= 1 && byte < 4;
}

static bool alternating_color(cui_str code, cui_str language, size_t byte, cui_color *color,
                              void *user) {
    (void)code;
    (void)language;
    (void)user;
    *color = (cui_color){240, 10, 50, 255};
    return (byte & 1u) != 0;
}

static void text_view_colored_runs(cui_context *ui, cui_text_view_state *view,
                                   const cui_theme *theme, cui_software *renderer) {
    cui_text_view_options o = cui_text_view_default();
    o.width = 180;
    o.custom_style = true;
    o.style = cui_text_view_style_default();
    o.style.font_size = 24;
    o.style.line_height = 31;
    assert(cui_text_view_set_text(view, cui_string("```c\nAV\xc3\xa9VA\n```")) == CUI_TEXT_VIEW_OK);

    /* The rasterized glyph mask must stay byte-for-byte identical when colors change. */
    unsigned w, h;
    const unsigned char *pixels = cui_software_pixels(renderer, &w, &h);
    unsigned char *plain = malloc((size_t)w * h * 4);
    assert(plain);
    size_t visited = 0;
    for (unsigned colored = 0; colored < 2; ++colored) {
        o.highlighter = colored ? syntax_color : NULL;
        o.highlighter_user = &visited;
        assert(cui_begin_frame(ui, 200, 100, 0));
        assert(cui_text_view(ui, 2, theme, view, o));
        const cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const cui_draw_command *draw = sole_view_text(list);
        assert(draw->text.length == 6 && !memcmp(draw->text.data, "AV\xc3\xa9VA", 6));
        assert(draw->text_color_count == (colored ? 2 : 0));
        if (colored) {
            assert(visited == 5);
            const cui_text_color_span color = draw->text_colors[0];
            assert(color.byte_start == 1 && color.byte_end == 4 && color.color.r == 240);
            assert(draw->text_colors[1].byte_start == 4 && draw->text_colors[1].byte_end == 6);
            assert(draw->text_colors[1].color.r == o.style.foreground.r);
        }
        const cui_draw_list glyphs = {draw, 1, list.width, list.height};
        assert(cui_software_render(renderer, &glyphs, (cui_color){0}));
        pixels = cui_software_pixels(renderer, &w, &h);
        if (!colored)
            memcpy(plain, pixels, (size_t)w * h * 4);
        else {
            assert(memcmp(plain, pixels, (size_t)w * h * 4));
            for (size_t i = 3; i < (size_t)w * h * 4; i += 4)
                assert(pixels[i] == plain[i]);
        }
    }
    free(plain);

    /* Exceed the stack scratch and inspect all frame-owned spans after submission. */
    assert(cui_text_view_set_text(view, cui_string("```\n"
                                                   "0123456789012345678901234567890123456789\n"
                                                   "```")) == CUI_TEXT_VIEW_OK);
    o.width = 800;
    o.highlighter = alternating_color;
    assert(cui_begin_frame(ui, 800, 100, 0));
    assert(cui_text_view(ui, 2, theme, view, o));
    const cui_draw_command *draw = sole_view_text(cui_end_frame(ui));
    assert(cui_last_error(ui) == CUI_OK && draw->text_color_count == 39);
    for (size_t i = 0; i < draw->text_color_count; ++i) {
        assert(draw->text_colors[i].byte_start == i + 1 && draw->text_colors[i].byte_end == i + 2);
        assert(draw->text_colors[i].color.r == (i & 1u ? o.style.foreground.r : 240));
    }

    /* Continue a word across a streaming update. Some fonts join the old f and new fi. */
    o.highlighter = NULL;
    o.width = 180;
    o.stream_fade = true;
    o.custom_motion = true;
    o.motion = (cui_text_view_motion){.duration = 1, .easing = CUI_TEXT_VIEW_FADE_LINEAR};
    assert(cui_text_view_set_text(view, cui_string("of")) == CUI_TEXT_VIEW_OK);
    assert(cui_begin_frame(ui, 200, 100, 0));
    assert(cui_text_view(ui, 2, theme, view, o));
    (void)cui_end_frame(ui);
    assert(cui_text_view_set_text(view, cui_string("office")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_advance(view, .5f));
    assert(cui_text_view_stream_opacity(view, 1) == 1);
    assert(cui_text_view_stream_opacity(view, 2) == .5f);
    assert(cui_begin_frame(ui, 200, 100, 0));
    assert(cui_text_view(ui, 2, theme, view, o));
    const cui_draw_list faded = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    draw = sole_view_text(faded);
    assert(draw->text.length == 6 && !memcmp(draw->text.data, "office", 6));
    assert(draw->text_color_count == 1 && draw->color.a == 255);
    assert(draw->text_colors[0].byte_start == view->workspace.glyphs[1].text.end);
    assert(draw->text_colors[0].byte_end == 6 && draw->text_colors[0].color.a == 127);
    assert(cui_software_render(renderer, &faded, (cui_color){0}));

    o.reduced_motion = true;
    assert(cui_begin_frame(ui, 200, 100, 0));
    assert(cui_text_view(ui, 2, theme, view, o));
    draw = sole_view_text(cui_end_frame(ui));
    assert(cui_last_error(ui) == CUI_OK && !draw->text_color_count && draw->color.a == 255);
}

static void tracked_text_view(cui_font *font, cui_software *renderer) {
    const uint32_t capabilities = cui_font_text_capabilities();
    if (!(capabilities & CUI_TEXT_CAP_LETTER_SPACING))
        return;
    cui_context *ui = cui_create((cui_config){.measure_styled = font_measure,
                                              .measure_user = font,
                                              .text_geometry_line = cui_font_text_geometry_line,
                                              .text_capabilities = capabilities,
                                              .max_elements = 128});
    assert(ui);
    char source[128], rendered[128];
    cui_text_view_mapping mapping[128];
    cui_text_view_span spans[16];
    cui_text_view_block blocks[16];
    cui_text_view_glyph glyphs[128];
    cui_text_view_state view;
    assert(cui_text_view_init(&view,
                              (cui_text_view_workspace){.source = source,
                                                        .source_capacity = sizeof source,
                                                        .rendered = rendered,
                                                        .rendered_capacity = sizeof rendered,
                                                        .mapping = mapping,
                                                        .mapping_capacity = 128,
                                                        .spans = spans,
                                                        .span_capacity = 16,
                                                        .blocks = blocks,
                                                        .block_capacity = 16,
                                                        .glyphs = glyphs,
                                                        .glyph_capacity = 128},
                              CUI_TEXT_VIEW_MARKDOWN));
    assert(cui_text_view_set_text(&view, cui_string("**AVA e\xcc\x81** `tag`")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(&view, 1, 2));
    const cui_theme theme = cui_theme_light();
    const float widths[] = {168, 71, 168};
    const float gaps[] = {4, 4, -1};
    for (size_t frame = 0; frame < 3; ++frame) {
        cui_text_view_options options = cui_text_view_default();
        options.width = widths[frame];
        assert(cui_begin_frame(ui, 200, 100, 0));
        cui_begin_box(ui, 1, (cui_box){0});
        assert(cui_set_text_defaults_v2(
            ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                 CUI_TEXT_DEFAULT_LETTER_SPACING,
                                       .font_size = 24,
                                       .style.letter_spacing = gaps[frame]}));
        assert(cui_text_view(ui, 2, &theme, &view, options));
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(view.anchor == 1 && view.cursor == 2);
        assert(view.glyph_count == 9 && glyphs[4].text.end - glyphs[4].text.begin == 3);
        assert((glyphs[0].bounds.y < glyphs[4].bounds.y) == (frame == 1));
        size_t text_commands = 0, selection = 0, glyph = 0;
        for (size_t i = 0; i < list.count; ++i) {
            const cui_draw_command *draw = &list.commands[i];
            if (draw->type == CUI_DRAW_RECT &&
                !memcmp(&draw->color, &theme.selection, sizeof(theme.selection))) {
                assert(fabsf(draw->bounds.x - view.viewport.x - glyphs[1].bounds.x) < .05f);
                assert(fabsf(draw->bounds.w - glyphs[1].bounds.w) < .05f);
                ++selection;
            }
            if (draw->type != CUI_DRAW_TEXT)
                continue;
            assert(draw->text_style.letter_spacing == gaps[frame]);
            cui_text_geometry geometry = {0};
            assert(cui_get_text_geometry_line(ui, draw->text_source, draw->font_size,
                                              draw->text_style, &geometry) == CUI_TEXT_LAYOUT_OK);
            cui_text_selection_rect rects[16];
            size_t count = 0;
            assert(geometry.ops->selection(geometry.session, draw->text_source.byte_start,
                                           draw->text_source.byte_end, rects, 16,
                                           &count) == CUI_TEXT_LAYOUT_OK);
            for (size_t j = 0; j < count; ++j, ++glyph) {
                assert(glyph < view.glyph_count);
                const cui_text_view_glyph *g = &glyphs[glyph];
                assert(fabsf(view.viewport.x + g->bounds.x - draw->bounds.x - rects[j].bounds.x) <
                       .05f);
                assert(fabsf(g->bounds.w - rects[j].bounds.w) < .05f);
                assert(cui_text_view_hit(&view, g->bounds.x + g->bounds.w * .25f,
                                         g->bounds.y + 2) == g->text.begin);
            }
            cui_release_text_geometry(&geometry);
            ++text_commands;
        }
        assert(text_commands >= 3 && selection == 1 && glyph == view.glyph_count);
        assert(cui_software_render(renderer, &list, (cui_color){0, 0, 0, 255}));
    }
    text_view_ligature(ui, &view, &theme);
    assert(capabilities & CUI_TEXT_CAP_COLOR_SPANS);
    text_view_colored_runs(ui, &view, &theme, renderer);
    cui_destroy(ui);
}
static void tracked_tabs(cui_font *font, cui_software *renderer) {
    const uint32_t capabilities = cui_font_text_capabilities();
    if (!(capabilities & CUI_TEXT_CAP_LETTER_SPACING))
        return;
    cui_context *ui = cui_create((cui_config){.measure_styled = font_measure,
                                              .measure_user = font,
                                              .text_geometry_line = cui_font_text_geometry_line,
                                              .text_capabilities = capabilities,
                                              .max_elements = 128});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    const cui_choice_item tabs[] = {{10, cui_string("Draft"), false},
                                    {20, cui_string("More deployment options"), false}};
    const cui_tab_metrics metrics = cui_tab_size_metrics(CUI_TAB_DEFAULT, CUI_TAB_MEDIUM, 1);
    const float spacing[] = {0, 3, -1, 0};
    float natural = 0;
    cui_id selection = 10;
    cui_tab_scroll_state scroll = {0};
    for (size_t frame = 0; frame < sizeof spacing / sizeof spacing[0]; ++frame) {
        const cui_text_style type = {.letter_spacing = spacing[frame]};
        assert(cui_begin_frame(ui, 200, 100, 0));
        cui_begin_box(ui, 4, (cui_box){0});
        assert(cui_set_text_defaults_v2(
            ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_LETTER_SPACING, .style = type}));
        assert(!cui_tabs(ui, 1, &theme, tabs, 2, &selection,
                         (cui_tabs_options){.max_width = 108, .bar_extent = 138, .scroll = &scroll},
                         NULL, NULL));
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const float measured = font_measure(font, tabs[0].label, metrics.font_size, type).width;
        const cui_rect first = cui_bounds(ui, 10), last = cui_bounds(ui, 20);
        assert(fabsf(first.w - measured - 2 * metrics.padding_x) < .05f && last.w == 108);
        assert(fabsf(scroll.maximum - (first.w + last.w - 138)) < .05f);
        if (!frame)
            natural = first.w;
        else
            assert(frame == 1   ? first.w > natural
                   : frame == 2 ? first.w < natural
                                : first.w == natural);
        bool title = false, ellipsis = false;
        for (size_t i = 0; i < list.count; ++i) {
            const cui_draw_command *draw = &list.commands[i];
            if (draw->type != CUI_DRAW_TEXT)
                continue;
            assert(draw->text_style.letter_spacing == spacing[frame]);
            if (spacing[frame] != 0)
                valid_draw(draw);
            title |= draw->text.length == 5 && !memcmp(draw->text.data, "Draft", 5);
            ellipsis |= draw->text.length == 3 && !memcmp(draw->text.data, "…", 3);
        }
        assert(title && ellipsis);
        assert(cui_software_render(renderer, &list, (cui_color){0, 0, 0, 255}));
    }
    cui_destroy(ui);
}
static void renderer_snapshot(const char *path) {
    cui_font *font = cui_font_open(path);
    assert(font);
    cui_software *renderer = cui_software_create(200, 100, font);
    assert(renderer);
    cui_context *ui = cui_create((cui_config){.measure_styled = font_measure,
                                              .measure_user = font,
                                              .text_geometry_line = cui_font_text_geometry_line,
                                              .max_elements = 128,
                                              .frame_bytes = 16384});
    assert(ui);
    float width = cui_font_measure(font, cui_string("AA BB "), 18).width + .5f;
    assert(cui_begin_frame(ui, 200, 100, 0));
    cui_begin_box(ui, 1, (cui_box){.width = width});
    cui_text_color_span spans[] = {{0, 3, {255, 0, 0, 255}}, {3, 8, {0, 255, 0, 255}}};
    assert(cui_text_paragraph_colored(ui, cui_string("AA BB CC"), 18, (cui_color){0}, 24,
                                      (cui_text_style){0}, true, spans, 2));
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    assert(list.count == 2);
    for (size_t i = 0; i < list.count; ++i)
        valid_draw(&list.commands[i]);
    assert(cui_software_render(renderer, &list, (cui_color){0, 0, 0, 255}));
    unsigned w, h;
    const unsigned char *pixels = cui_software_pixels(renderer, &w, &h);
    size_t red = 0, green = 0, second_green = 0;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const unsigned char *p = pixels + ((size_t)y * w + x) * 4;
            if (p[0] > p[1] && p[0] > p[2])
                ++red;
            if (p[1] > p[0] && p[1] > p[2]) {
                ++green;
                if (y >= 24)
                    ++second_green;
            }
        }
    assert(red > 0 && green > 0 && second_green > 0);
    /* A copied snapshot owns its paragraph and spans across frame invalidation. */
    cui_draw_command saved[2];
    char paragraphs[2][32], text[2][32];
    cui_text_color_span colors[2][4];
    for (size_t i = 0; i < 2; ++i) {
        saved[i] = list.commands[i];
        assert(saved[i].text_source.paragraph.length < 32 && saved[i].text.length < 32 &&
               saved[i].text_color_count < 4);
        memcpy(paragraphs[i], saved[i].text_source.paragraph.data,
               saved[i].text_source.paragraph.length);
        memcpy(text[i], saved[i].text.data, saved[i].text.length);
        memcpy(colors[i], saved[i].text_colors, saved[i].text_color_count * sizeof(colors[i][0]));
        saved[i].text_source.paragraph.data = paragraphs[i];
        saved[i].text.data = text[i];
        saved[i].text_colors = colors[i];
    }
    unsigned char *snapshot = malloc((size_t)w * h * 4);
    assert(snapshot);
    memcpy(snapshot, pixels, (size_t)w * h * 4);
    assert(cui_begin_frame(ui, 200, 100, 0));
    (void)cui_end_frame(ui);
    cui_draw_list retained = list;
    retained.commands = saved;
    assert(cui_software_render(renderer, &retained, (cui_color){0, 0, 0, 255}));
    assert(!memcmp(snapshot, cui_software_pixels(renderer, NULL, NULL), (size_t)w * h * 4));
    free(snapshot);
    cui_destroy(ui);
    tracked_paragraph_width(font);
    tracked_tabs(font, renderer);
    tracked_text_view(font, renderer);
    cui_software_destroy(renderer);
    cui_font_close(font);
}
#endif
int main(int argc, char **argv) {
    wrapped_ranges();
    wrapped_height_survives_vertical_pressure(false);
    wrapped_height_survives_vertical_pressure(true);
    kerned_word_survives_a_soft_wrap();
    paragraphs();
    failures();
#ifdef CUI_TEST_WRAP_RENDERER
    assert(argc == 2);
    renderer_snapshot(argv[1]);
#else
    (void)argc;
    (void)argv;
#endif
    return 0;
}
