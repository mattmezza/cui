/* SPDX-License-Identifier: MIT */
#include "cui/cui_label.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static cui_size measure(void *u, cui_str text, float size, cui_text_style style) {
    (void)u;
    (void)size;
    (void)style;
    size_t count = 0;
    for (size_t i = 0; i < text.length; ++i)
        count += ((unsigned char)text.data[i] & 0xc0u) != 0x80u;
    return (cui_size){count * 10, 12};
}
static void near(float a, float b) {
    if (fabsf(a - b) >= .01f)
        fprintf(stderr, "Expected %.2f, got %.2f\n", b, a);
    assert(fabsf(a - b) < .01f);
}
static cui_context *create(size_t bytes) {
    return cui_create(
        (cui_config){.max_elements = 128, .frame_bytes = bytes, .measure_styled = measure});
}
static void rows(cui_text_align alignment, bool wrap, bool edges) {
    cui_context *ui = create(16384);
    assert(ui);
    for (int frame = 0; frame < 2; ++frame) {
        float width = frame ? 100 : 50;
        assert(cui_begin_frame(ui, 200, 200, 0));
        cui_begin_box(ui, 1,
                      (cui_box){.width = width,
                                .padding = 5,
                                .custom_padding = edges,
                                .padding_edges = {.left = 3, .right = 7, .top = 4, .bottom = 6}});
        char text[] = "AA BB\n\nאב\nZ\n";
        cui_text_color_span span = {0, sizeof(text) - 1, {255, 0, 0, 255}};
        assert(cui_text_paragraph_colored_aligned(ui, cui_string(text), 16, (cui_color){0}, 20,
                                                  (cui_text_style){0}, wrap, &span, 1, alignment));
        cui_end_box(ui);
        memset(text, 'x', sizeof(text) - 1);
        cui_draw_list draw = cui_end_frame(ui);
        assert(draw.count == (wrap && !frame ? 4u : 3u));
        float factor = alignment == CUI_TEXT_ALIGN_RIGHT    ? 1
                       : alignment == CUI_TEXT_ALIGN_CENTER ? .5f
                                                            : 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *d = &draw.commands[i];
            assert(d->type == CUI_DRAW_TEXT && cui_text_line_source_valid(d->text_source));
            near(d->bounds.x, (edges ? 3 : 5) + (width - 10 - d->bounds.w) * factor);
            assert(d->text_color_count == 1 && d->text_colors[0].color.r == 255);
            assert(d->text_colors[0].byte_start == d->text_source.byte_start);
            assert(d->text_colors[0].byte_end == d->text_source.byte_end);
        }
        /* Empty and trailing rows contribute height, but no text commands. */
        near(cui_bounds(ui, 1).h, (wrap && !frame ? 6 : 5) * 20 + 10);
        const cui_draw_command *rtl = &draw.commands[draw.count - 2];
        assert(rtl->text_source.paragraph.length == 4 &&
               !memcmp(rtl->text_source.paragraph.data, "אב", 4));
        /* A copied retained command preserves aligned geometry across frames. */
        cui_draw_command saved = *rtl;
        char paragraph[4];
        cui_text_color_span saved_span = rtl->text_colors[0];
        memcpy(paragraph, rtl->text_source.paragraph.data, 4);
        saved.text_source.paragraph.data = paragraph;
        saved.text.data = paragraph;
        saved.text_colors = &saved_span;
        float x = saved.bounds.x;
        assert(cui_begin_frame(ui, 200, 200, 0));
        (void)cui_end_frame(ui);
        near(saved.bounds.x, x);
        assert(!memcmp(saved.text.data, "אב", 4));
    }
    cui_destroy(ui);
}
static void oversized(void) {
    cui_context *ui = create(16384);
    assert(ui && cui_begin_frame(ui, 100, 100, 0));
    cui_begin_box(ui, 1, (cui_box){.width = 10});
    assert(cui_text_paragraph_colored_aligned(ui, cui_string("ä̈̈"), 16, (cui_color){0}, 20,
                                              (cui_text_style){0}, true, NULL, 0,
                                              CUI_TEXT_ALIGN_RIGHT));
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(draw.count == 1 && draw.commands[0].text.length == 7);
    near(draw.commands[0].bounds.x, -30);
    cui_destroy(ui);
}
static void logical_alignment(void) {
    const struct {
        const char *text;
        bool rtl;
    } cases[] = {
        {u8"123 \u0639", true},                /* Arabic AL after weak digits. */
        {u8"\u0651 \u05d0", true},             /* Mark followed by Hebrew R. */
        {u8"\u2067\u05d0\u2069 Latin", false}, /* Skip an isolated strong RTL letter. */
        {u8"\u2066abc\u2067\u05d0\u2069\u2069 \u05d1", true}, /* Nested isolates. */
        {u8"\u2067\u05d0", false},                            /* Unclosed isolate spans the rest. */
        {u8"\u202b\u05d0\u202c", true}, /* Embeddings do not hide strong text. */
        {u8"\u0661 ??", false},         /* Arabic-Indic digits are weak. */
        {u8"\u200f 10", true},          /* Right-to-left mark is strong. */
        {u8"\u200e \u05d0", false},     /* Left-to-right mark is strong. */
        {u8"\u0590 A", true},           /* Unassigned default in Hebrew block. */
    };
    cui_context *ui = create(16384);
    assert(ui);
    for (unsigned end = 0; end < 2; ++end) {
        const cui_text_align align = end ? CUI_TEXT_ALIGN_END : CUI_TEXT_ALIGN_START;
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
            assert(cui_begin_frame(ui, 220, 100, 0));
            cui_begin_box(ui, 1, (cui_box){.width = 220, .padding = 5});
            assert(cui_text_paragraph_colored_aligned(ui, cui_string(cases[i].text), 16,
                                                      (cui_color){0, 0, 0, 255}, 20,
                                                      (cui_text_style){0}, false, NULL, 0, align));
            cui_end_box(ui);
            const cui_draw_list list = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK && list.count == 1);
            const cui_rect r = list.commands[0].bounds;
            near(r.x, cases[i].rtl != (end != 0) ? 215 - r.w : 5);
        }
        for (unsigned narrow = 0; narrow < 2; ++narrow) {
            const float width = narrow ? 60 : 220;
            assert(cui_begin_frame(ui, 220, 200, 0));
            cui_begin_box(ui, 1, (cui_box){.width = width, .padding = 5});
            /* The leading blank visual line, later Latin words and punctuation stay RTL
             * until the hard paragraph break. The second paragraph starts in isolation. */
            const cui_str mixed =
                cui_string(u8"\u2028\u05d0 ABC DEF\u2028??\n\u2067\u05d0\u2069 123\u2028!!!");
            assert(cui_text_paragraph(ui, mixed,
                                      (cui_text_paragraph_options){.font_size = 16,
                                                                   .line_height = 20,
                                                                   .alignment = align,
                                                                   .paint.color = {0, 0, 0, 255}}));
            cui_end_box(ui);
            const cui_draw_list list = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK && list.count > 3u + narrow);
            for (size_t i = 0; i < list.count; ++i) {
                const cui_draw_command *row = &list.commands[i];
                const bool rtl = !memcmp(row->text_source.paragraph.data, u8"\u2028", 3);
                const cui_rect r = row->bounds;
                near(r.x, rtl != (end != 0) ? width - 5 - r.w : 5);
                assert(row->bounds.y >= 20);
            }
        }
    }
    cui_destroy(ui);
}
static void wrap_modes(void) {
    cui_context *ui = create(16384);
    assert(ui);
    const char sample[] = "AA BBB\n\nx👩‍💻YZ";
    const cui_text_color_span span = {0, sizeof sample - 1, {255, 0, 0, 255}};
    const cui_text_gradient_stop stops[] = {{0, {0, 0, 0, 255}}, {1, {255, 0, 0, 255}}};
    const struct {
        cui_text_wrap_mode mode;
        float width;
        const char *rows[5];
        bool gradient;
    } cases[] = {
        {CUI_TEXT_WRAP_WORDS, 40, {"AA ", "BBB", "x", "👩‍💻Y", "Z"}, false},
        {CUI_TEXT_WRAP_ANYWHERE, 40, {"AA B", "BB", "x👩‍💻", "YZ"}, false},
        {CUI_TEXT_WRAP_ANYWHERE, 30, {"AA ", "BBB", "x", "👩‍💻", "YZ"}, true},
        {CUI_TEXT_WRAP_ANYWHERE, 60, {"AA BBB", "x👩‍💻YZ"}, true},
        {CUI_TEXT_WRAP_NONE, 30, {"AA BBB", "x👩‍💻YZ"}, false},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        const float width = cases[i].width;
        assert(cui_begin_frame(ui, 200, 200, 0));
        cui_begin_box(ui, 1, (cui_box){.width = width});
        cui_text_paragraph_options options = {
            .font_size = 16,
            .line_height = 20,
            .alignment = CUI_TEXT_ALIGN_RIGHT,
            .wrap = cases[i].mode,
            .paint.color = {0, 0, 0, 255},
            .colors = &span,
            .color_count = 1,
        };
        if (cases[i].gradient) {
            options.paint = (cui_text_paint){.kind = CUI_TEXT_PAINT_LINEAR,
                                             .anchor = CUI_TEXT_ANCHOR_LINE,
                                             .x1 = 1,
                                             .stops = stops,
                                             .stop_count = 2};
            assert(!cui_text_paragraph(ui, cui_string("Mixed paint"), options));
            options.colors = NULL;
            options.color_count = 0;
        }
        assert(cui_text_paragraph(ui, cui_string(sample), options));
        options.wrap = (cui_text_wrap_mode)99;
        assert(!cui_text_paragraph(ui, cui_string("Unknown wrap"), options));
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        size_t rows = 0;
        for (; rows < 5 && cases[i].rows[rows]; ++rows) {
            assert(rows < list.count);
            const cui_draw_command *d = &list.commands[rows];
            const size_t length = strlen(cases[i].rows[rows]);
            assert(d->type == CUI_DRAW_TEXT && cui_text_line_source_valid(d->text_source));
            assert(d->text.length == length && !memcmp(d->text.data, cases[i].rows[rows], length));
            near(d->bounds.x, width - d->bounds.w);
            if (cases[i].gradient) {
                assert(d->text_paint.kind == CUI_TEXT_PAINT_LINEAR && !d->text_color_count);
                near(d->text_paint.x0, d->bounds.x);
                near(d->text_paint.x1, width);
            } else {
                assert(d->text_color_count == 1 && d->text_colors[0].color.r == 255);
                assert(d->text_colors[0].byte_start == d->text_source.byte_start &&
                       d->text_colors[0].byte_end == d->text_source.byte_end);
            }
        }
        assert(list.count == rows && cui_last_error(ui) == CUI_OK);
        near(cui_bounds(ui, 1).h, (rows + 1) * 20);
    }
    cui_destroy(ui);
}
static void validation(void) {
    cui_context *ui = create(16384);
    assert(ui && cui_begin_frame(ui, 100, 100, 0));
    assert(!cui_text_paragraph_colored_aligned(ui, cui_string("x"), 16, (cui_color){0}, 20,
                                               (cui_text_style){0}, true, NULL, 0,
                                               (cui_text_align)99));
    assert(!cui_text_paragraph_colored_aligned(ui, (cui_str){"\xff", 1}, 16, (cui_color){0}, 20,
                                               (cui_text_style){0}, true, NULL, 0,
                                               CUI_TEXT_ALIGN_RIGHT));
    cui_text_line(ui, cui_string("legacy"), 16, (cui_color){0}, 20, (cui_text_style){0});
    cui_draw_list draw = cui_end_frame(ui);
    assert(draw.count == 1);
    near(draw.commands[0].bounds.x, 0);
    cui_destroy(ui);
    ui = create(48);
    assert(ui && cui_begin_frame(ui, 100, 100, 0));
    assert(!cui_text_paragraph_colored_aligned(ui, cui_string("capacity exhaustion"), 16,
                                               (cui_color){0}, 20, (cui_text_style){0}, true, NULL,
                                               0, CUI_TEXT_ALIGN_CENTER));
    assert(cui_end_frame(ui).count == 0);
    assert(cui_begin_frame(ui, 100, 100, 0));
    cui_text_line(ui, cui_string("x"), 16, (cui_color){0}, 20, (cui_text_style){0});
    assert(cui_end_frame(ui).count == 1);
    cui_destroy(ui);
}
static void label(void) {
    cui_theme theme = {.font_size = 16,
                       .text = {0, 0, 0, 255},
                       .muted = {20, 20, 20, 255},
                       .info = {0, 0, 255, 255}};
    cui_context *ui = create(16384);
    assert(ui && cui_begin_frame(ui, 100, 100, 0));
    assert(cui_label_source(ui, &theme,
                            (cui_label_options){.primary = cui_string("AA"),
                                                .secondary = cui_string("B"),
                                                .has_secondary = true,
                                                .highlight = cui_string("B"),
                                                .alignment = CUI_TEXT_ALIGN_RIGHT}));
    cui_draw_list draw = cui_end_frame(ui);
    assert(draw.count == 1);
    near(draw.commands[0].bounds.x, 60);
    assert(draw.commands[0].text_color_count == 3 &&
           draw.commands[0].text_colors[2].color.b == 255);
    assert(cui_begin_frame(ui, 100, 100, 0));
    assert(cui_label_source(ui, &theme,
                            (cui_label_options){.primary = cui_string("secret"),
                                                .masked = true,
                                                .semantic_id = 12,
                                                .alignment = CUI_TEXT_ALIGN_CENTER}));
    draw = cui_end_frame(ui);
    assert(draw.count == 1);
    assert(draw.commands[0].text.length == 18 && draw.commands[0].text_color_count == 0);
    assert(!memcmp(draw.commands[0].text.data, "••••••", 18));
    near(draw.commands[0].bounds.x, 20);
    cui_destroy(ui);
}
static bool paint_between(const cui_prepaint_info *info, const void *payload,
                          cui_prepaint_writer *writer) {
    (void)payload;
    const cui_draw_command mark = {
        .type = CUI_DRAW_RECT, .bounds = info->bounds, .color = {3, 0, 0, 255}};
    return cui_prepaint_emit(writer, &mark, true);
}
static void text_paint_order(void) {
    cui_context *ui = create(16384);
    assert(ui && cui_begin_frame(ui, 200, 200, 0));
    cui_begin_box(ui, 1, (cui_box){.width = 20, .layout_only = true});
    assert(cui_text_paragraph_colored(ui, cui_string("abcd"), 16, (cui_color){1, 0, 0, 255}, 20,
                                      (cui_text_style){0}, true, NULL, 0));
    cui_end_box(ui);
    cui_begin_box(ui, 2, (cui_box){.width = 100, .height = 20});
    cui_text(ui, cui_string("before"), 16, (cui_color){2, 0, 0, 255});
    assert(cui_set_prepaint(ui, (cui_prepaint_options){.callback = paint_between,
                                                       .deferred_layer = 5,
                                                       .command_budget = 3}));
    cui_end_box(ui);
    cui_begin_portal(ui, 3, (cui_box){.custom_opacity = true, .opacity = .5f},
                     (cui_rect){0, 0, 100, 20}, 10);
    const cui_text_color_span span = {0, 5, {5, 0, 0, 200}};
    assert(cui_text_paragraph_colored(ui, cui_string("after"), 16, (cui_color){4, 0, 0, 200}, 20,
                                      (cui_text_style){0}, true, &span, 1));
    cui_end_box(ui);
    const cui_draw_list list = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && cui_bounds(ui, 1).h == 40);
    unsigned expected = 2;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *command = &list.commands[i];
        if (command->type != CUI_DRAW_RECT && command->type != CUI_DRAW_TEXT)
            continue;
        assert(expected <= 4 && command->color.r == expected++);
        if (command->color.r == 4) {
            assert(command->color.a == 100 && command->text_color_count == 1);
            assert(command->text_colors[0].color.r == 5 && command->text_colors[0].color.a == 100);
        }
    }
    assert(expected == 5);
    cui_destroy(ui);
}
static void gradient_line_boxes(void) {
    cui_context *ui = create(16384);
    assert(ui);
    const cui_text_gradient_stop stops[] = {{0, {200, 0, 0, 255}}, {1, {0, 0, 200, 255}}};
    const float line_heights[] = {0, 8, 40, 39.5f};
    for (size_t mode = 0; mode < sizeof line_heights / sizeof *line_heights; ++mode) {
        const float height = line_heights[mode];
        const float pitch = height > 0 ? height : 12;
        for (unsigned frame = 0; frame < 8; ++frame) {
            const bool styled = (frame & 1) != 0;
            const bool wrap = (frame & 2) != 0;
            const bool block = (frame & 4) != 0;
            const float width = wrap ? 50 : 140;
            assert(cui_begin_frame(ui, 200, 200, 0));
            cui_begin_box(ui, 1, (cui_box){.width = width, .padding = 5});
            assert(cui_text_paragraph(
                ui, cui_string("AA BB\n\nZ"),
                (cui_text_paragraph_options){
                    .font_size = 16,
                    .line_height = height,
                    .style = {.italic = styled},
                    .alignment = CUI_TEXT_ALIGN_CENTER,
                    .wrap = wrap ? CUI_TEXT_WRAP_WORDS : CUI_TEXT_WRAP_NONE,
                    .paint = {.kind = CUI_TEXT_PAINT_LINEAR,
                              .x0 = .25f,
                              .x1 = .25f,
                              .y1 = 1,
                              .anchor = block ? CUI_TEXT_ANCHOR_BLOCK : CUI_TEXT_ANCHOR_LINE,
                              .stops = stops,
                              .stop_count = 2}}));
            cui_end_box(ui);
            const cui_draw_list list = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK && list.count == (wrap ? 3u : 2u));
            near(cui_bounds(ui, 1).h, (list.count + 1) * pitch + 10);
            for (size_t row = 0; row < list.count; ++row) {
                const cui_draw_command *command = &list.commands[row];
                const float top = 5 + (row + (row == list.count - 1)) * pitch;
                const float x =
                    block ? 5 + (width - 10) * .25f : command->bounds.x + command->bounds.w * .25f;
                near(command->bounds.y, top + (pitch - 12) * .5f);
                near(command->text_paint.x0, x);
                near(command->text_paint.x1, x);
                near(command->text_paint.y0, block ? 5 : top);
                near(command->text_paint.y1, block ? 5 + (list.count + 1) * pitch : top + pitch);
            }
        }
    }
    cui_destroy(ui);
}
int main(void) {
    for (int a = CUI_TEXT_ALIGN_LEFT; a <= CUI_TEXT_ALIGN_RIGHT; ++a) {
        rows((cui_text_align)a, true, false);
        rows((cui_text_align)a, false, false);
        rows((cui_text_align)a, true, true);
        rows((cui_text_align)a, false, true);
    }
    wrap_modes();
    validation();
    oversized();
    logical_alignment();
    label();
    text_paint_order();
    gradient_line_boxes();
    return 0;
}
