/* SPDX-License-Identifier: MIT */
#include "cui/cui_text_view.h"
#ifndef CUI_TEXT_VIEW_BASE_ONLY
#include "cui/cui_components.h"
#endif
#include <assert.h>
#include <float.h>
#include <math.h>
#include <string.h>
static cui_str text(const char *s) {
    return (cui_str){s, strlen(s)};
}
typedef struct {
    cui_text_view_state state;
    char source[4096], rendered[4096];
    cui_text_view_mapping mapping[4096];
    cui_text_view_span spans[512];
    cui_text_view_block blocks[256];
    cui_text_view_glyph glyphs[4096];
    cui_text_view_highlight highlights[32];
} fixture;
static void setup(fixture *f, cui_text_view_format format) {
    assert(cui_text_view_init(&f->state,
                              (cui_text_view_workspace){.source = f->source,
                                                        .source_capacity = sizeof f->source,
                                                        .rendered = f->rendered,
                                                        .rendered_capacity = sizeof f->rendered,
                                                        .mapping = f->mapping,
                                                        .mapping_capacity = 4096,
                                                        .spans = f->spans,
                                                        .span_capacity = 512,
                                                        .blocks = f->blocks,
                                                        .block_capacity = 256,
                                                        .glyphs = f->glyphs,
                                                        .glyph_capacity = 4096,
                                                        .highlights = f->highlights,
                                                        .highlight_capacity = 32},
                              format));
}
static cui_size measure(void *u, cui_str t, float font, unsigned flags) {
    (void)u;
    (void)flags;
    size_t count = 0;
    for (size_t i = 0; i < t.length; ++i)
        if (((unsigned char)t.data[i] & 0xc0) != 0x80)
            ++count;
    return (cui_size){(float)count * font * .5f, font};
}
static void test_format_switch(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_PLAIN);
    cui_text_view_state *state = &f.state;
    const char source[] = "**h\xc3\xa9llo** + tail";
    assert(cui_text_view_set_text(state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(state, 2, 8));
    const cui_text_view_highlight highlight = {.range = {2, 8}, .background = {230, 190, 70, 90}};
    assert(cui_text_view_set_highlights(state, &highlight, 1) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_reveal(state, highlight.range) == CUI_TEXT_VIEW_OK);
    const cui_text_view_layout_options layout = {.width = 150, .font_size = 14, .line_height = 20};
    assert(cui_text_view_layout(state, layout, measure, NULL) == CUI_TEXT_VIEW_OK);
    const size_t old_glyphs = state->glyph_count;
    assert(old_glyphs > 0);
    state->stream_fade = true;
    state->selecting = state->dragged = true;

    state->workspace.span_capacity = 1;
    assert(cui_text_view_set_format(state, CUI_TEXT_VIEW_MARKDOWN) == CUI_TEXT_VIEW_CAPACITY);
    assert(cui_text_view_set_format(state, (cui_text_view_format)99) == CUI_TEXT_VIEW_INVALID);
    assert(state->format == CUI_TEXT_VIEW_PLAIN);
    assert(!strcmp(cui_text_view_rendered_text(state).data, source));
    assert(state->glyph_count == old_glyphs && state->highlight_count == 1 &&
           state->reveal_pending);
    assert(state->anchor == 2 && state->cursor == 8 && state->selecting && state->dragged);
    assert(cui_text_view_set_format(state, CUI_TEXT_VIEW_PLAIN) == CUI_TEXT_VIEW_OK);
    assert(state->selecting && state->dragged && state->glyph_count == old_glyphs);
    state->workspace.span_capacity = 512;

    assert(cui_text_view_set_format(state, CUI_TEXT_VIEW_MARKDOWN) == CUI_TEXT_VIEW_OK);
    assert(state->format == CUI_TEXT_VIEW_MARKDOWN);
    assert(!strcmp(cui_text_view_source(state).data, source));
    assert(!strcmp(cui_text_view_rendered_text(state).data, "h\xc3\xa9llo + tail\n"));
    assert(state->anchor == 0 && state->cursor == 6);
    assert(!state->selecting && !state->dragged && state->glyph_count == 0);
    assert(state->highlight_count == 1 && f.highlights[0].range.begin == 0 &&
           f.highlights[0].range.end == 6);
    assert(state->reveal_pending && state->reveal.begin == 0 && state->reveal.end == 6);
    assert(cui_text_view_stream_opacity(state, 0) == 1);

    /* Markup-only bytes have no rendered range after the switch back. */
    assert(cui_text_view_set_format(state, CUI_TEXT_VIEW_PLAIN) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(state, 0, 2));
    assert(cui_text_view_set_format(state, CUI_TEXT_VIEW_MARKDOWN) == CUI_TEXT_VIEW_OK);
    assert(state->anchor == state->cursor);
}

static void test_multi_click_ranges(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_PLAIN);
    assert(cui_text_view_set_text(&f.state, text("héllo_world  tail!\nnext")) == CUI_TEXT_VIEW_OK);
    cui_text_view_range r = {123, 456};
    assert(!cui_text_view_selection_range_at(&f.state, 2, 1, &r) && r.begin == 123 && r.end == 456);
    assert(cui_text_view_selection_range_at(&f.state, 2, 2, &r) && r.begin == 0 && r.end == 12);
    assert(cui_text_view_selection_range_at(&f.state, 12, 2, &r) && r.begin == 12 && r.end == 14);
    assert(cui_text_view_selection_range_at(&f.state, 18, 2, &r) && r.begin == 18 && r.end == 19);
    assert(cui_text_view_selection_range_at(&f.state, 2, 4, &r) && r.begin == 0 && r.end == 19);
    assert(!cui_text_view_selection_range_at(&f.state, SIZE_MAX, 2, &r));
    const char arabic[] = u8"\u0633\u064E\u0644\u0627\u0645";
    const char bilingual[] = u8"\u0633\u064E\u0644\u0627\u0645\u060C 42";
    const size_t punctuation = sizeof arabic - 1;
    assert(cui_text_view_set_text(&f.state, text(bilingual)) == CUI_TEXT_VIEW_OK);
    for (size_t offset = 0; offset < punctuation; ++offset) {
        assert(cui_text_view_selection_range_at(&f.state, offset, 2, &r));
        assert(r.begin == 0 && r.end == punctuation);
    }
    assert(cui_text_view_selection_range_at(&f.state, punctuation, 2, &r));
    assert(r.begin == punctuation && r.end == punctuation + 2);
    const size_t digits = punctuation + 3;
    assert(cui_text_view_selection_range_at(&f.state, digits, 2, &r));
    assert(r.begin == digits && r.end == sizeof bilingual - 1);
    char long_word[301];
    memset(long_word, 'a', 300);
    long_word[300] = 0;
    assert(cui_text_view_set_text(&f.state, text(long_word)) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_selection_range_at(&f.state, 150, 2, &r) && r.begin == 22 && r.end == 279);
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("left![alt](asset)right")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_selection_range_at(&f.state, 2, 2, &r) && r.begin == 0 && r.end == 4);
    assert(!cui_text_view_selection_range_at(&f.state, 4, 2, &r));
    assert(cui_text_view_selection_range_at(&f.state, 6, 2, &r) && r.begin == 5 && r.end == 10);
}
static void test_grapheme_wrap_and_hit(void) {
    static fixture f;
    const cui_text_view_layout_options o = {.width = 10, .font_size = 10, .line_height = 14};
    const char *clusters[] = {"e\xcc\x81", "\xf0\x9f\x87\xaa\xf0\x9f\x87\xba",
                              "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb"};
    for (size_t i = 0; i < sizeof clusters / sizeof *clusters; ++i) {
        setup(&f, CUI_TEXT_VIEW_MARKDOWN);
        const size_t bytes = strlen(clusters[i]);
        char input[32];
        memcpy(input, "**", 2);
        memcpy(input + 2, clusters[i], bytes);
        memcpy(input + 2 + bytes, "x**", sizeof "x**");
        assert(cui_text_view_set_text(&f.state, text(input)) == CUI_TEXT_VIEW_OK);
        assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
        assert(f.state.glyph_count == 2);
        const cui_text_view_glyph *cluster = &f.glyphs[0], *tail = &f.glyphs[1];
        assert(cluster->text.begin == 0 && cluster->text.end == bytes);
        assert(tail->text.begin == bytes && tail->bounds.y == o.line_height);
        const float w = cluster->bounds.w;
        assert(cui_text_view_hit(&f.state, w * .2f, 2) == 0);
        assert(cui_text_view_hit(&f.state, w * .8f, 2) == bytes);

        cui_text_view_range selected;
        assert(cui_text_view_selection_range_at(&f.state, bytes - 1, 2, &selected));
        /* Accented letters stay in their word. Emoji are selected individually. */
        assert(selected.begin == 0 && selected.end == bytes + (i == 0));
    }

    setup(&f, CUI_TEXT_VIEW_PLAIN);
    assert(cui_text_view_set_text(&f.state, text("a\r\nb\rc")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.state.glyph_count == 3);
    assert(f.glyphs[1].text.begin == 3 && f.glyphs[1].bounds.y == o.line_height);
    assert(f.glyphs[2].text.begin == 5 && f.glyphs[2].bounds.y == 2 * o.line_height);
    cui_text_view_range selection;
    assert(cui_text_view_selection_range_at(&f.state, 3, 3, &selection));
    assert(selection.begin == 3 && selection.end == 4);
}

static void test_wrap_across_inline_styles(void) {
    static fixture f;
    static const char *sources[] = {"Plan re**view**er",
                                    "<p>Plan re<strong>vie</strong><em>w</em>er</p>"};
    for (size_t i = 0; i < sizeof sources / sizeof *sources; ++i) {
        setup(&f, i == 0 ? CUI_TEXT_VIEW_MARKDOWN : CUI_TEXT_VIEW_HTML);
        assert(cui_text_view_set_text(&f.state, text(sources[i])) == CUI_TEXT_VIEW_OK);
        cui_text_view_layout_options o = {.width = 45, .font_size = 10, .line_height = 14};
        assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
        assert(f.state.glyph_count == 13 && f.glyphs[4].bounds.y == 0);
        assert(f.glyphs[5].bounds.x == 0);
        assert(f.glyphs[5].bounds.y == o.line_height && f.glyphs[12].bounds.y == o.line_height);
        assert(f.glyphs[7].flags & CUI_TEXT_VIEW_BOLD);
        assert(cui_text_view_hit(&f.state, 11, o.line_height + 2) == 7);

        assert(cui_text_view_select(&f.state, 5, 13));
        o.width = 65;
        assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
        assert(f.glyphs[12].bounds.y == 0 && f.glyphs[5].bounds.x == 25);
        assert(f.state.anchor == 5 && f.state.cursor == 13);

        o.width = 30;
        assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
        assert(f.glyphs[5].bounds.y == o.line_height && f.glyphs[10].bounds.y == o.line_height);
        assert(f.glyphs[11].bounds.x == 0 && f.glyphs[11].bounds.y == o.line_height * 2);
    }
}

static void test_unicode_line_separators(void) {
    static fixture f;
    const cui_text_view_layout_options o = {.width = 45, .font_size = 10, .line_height = 14};
    /* Keep the UTF-8 byte offsets independent of the compiler's execution encoding. */
    const char plain[] = "a\r\n"
                         "b\xe2\x80\xa8"
                         "c\xc2\x85"
                         "d\xe2\x80\xa9\xe2\x80\xa8"
                         "e\x1c"
                         "f\x1d"
                         "g\x1e"
                         "h";
    const size_t offsets[] = {0, 3, 7, 10, 17, 19, 21, 23};
    const unsigned lines[] = {0, 1, 2, 3, 5, 6, 7, 8};
    setup(&f, CUI_TEXT_VIEW_PLAIN);
    assert(cui_text_view_set_text(&f.state, text(plain)) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.state.glyph_count == sizeof lines / sizeof *lines);
    for (size_t i = 0; i < sizeof lines / sizeof *lines; ++i) {
        const cui_text_view_glyph *glyph = &f.glyphs[i];
        assert(glyph->text.begin == offsets[i] && glyph->text.end == offsets[i] + 1);
        assert(glyph->bounds.x == 0 && glyph->line_top == lines[i] * o.line_height);
        const float y = glyph->line_top + 2;
        assert(cui_text_view_hit(&f.state, 1, y) == offsets[i]);
        cui_text_view_range range;
        assert(cui_text_view_selection_range_at(&f.state, offsets[i], 3, &range));
        assert(range.begin == offsets[i] && range.end == offsets[i] + 1);
    }
    assert(cui_text_view_select(&f.state, 0, sizeof plain - 1));
    const cui_str selected = cui_text_view_selected_text(&f.state);
    assert(selected.length == sizeof plain - 1 && !memcmp(selected.data, plain, selected.length));
    char copied[sizeof plain];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, copied, sizeof copied,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(length == sizeof plain - 1 && !strcmp(copied, plain));

    // Word measurement stops at the separator, including across styled spans.
    const char *formats[] = {"Start **one\xe2\x80\xa8long**er",
                             "<p>Start <b>one</b>&#8232;longer</p>"};
    const cui_text_view_format kind[] = {CUI_TEXT_VIEW_MARKDOWN, CUI_TEXT_VIEW_HTML};
    for (size_t i = 0; i < sizeof kind / sizeof *kind; ++i) {
        setup(&f, kind[i]);
        assert(cui_text_view_set_text(&f.state, text(formats[i])) == CUI_TEXT_VIEW_OK);
        assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
        assert(f.state.glyph_count == 15);
        assert(f.glyphs[6].bounds.x == 30 && f.glyphs[8].line_top == 0);
        assert(f.glyphs[9].text.begin == 12 && f.glyphs[9].bounds.x == 0);
        assert(f.glyphs[14].line_top == o.line_height);
    }
}

static void test_inline_image_objects(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source = "a![alt](asset)**b**";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 1 && f.blocks[0].kind == CUI_TEXT_VIEW_PARAGRAPH);
    assert(!strcmp(f.rendered, "a b\n") && f.state.span_count == 3);
    assert(f.spans[1].flags & CUI_TEXT_VIEW_INLINE_IMAGE);
    assert(f.spans[1].text.begin == 1 && f.spans[1].text.end == 2 && f.spans[1].source.begin == 1 &&
           f.spans[1].source.end == 14);
    cui_text_view_layout_options o = {.width = 30,
                                      .font_size = 14,
                                      .line_height = 20,
                                      .paragraph_gap = 16,
                                      .font_metrics_available = true,
                                      .body_metrics = {8, 2, 10}};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.state.glyph_count == 3 && f.glyphs[0].bounds.y == 0 && f.glyphs[2].bounds.y == 0 &&
           f.spans[1].image_bounds.w == 15 && f.spans[1].image_bounds.y == 2.5f);
    f.spans[1].image_ready = true;
    f.spans[1].image = (cui_bitmap){.width = 2, .height = 1};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[1].image_bounds.x == 0 && f.spans[1].image_bounds.y == 22.5f &&
           f.glyphs[2].bounds.y == 40 && f.blocks[0].bounds.h == 60);
    o.width = 200;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.glyphs[0].bounds.y == f.glyphs[2].bounds.y && f.glyphs[2].bounds.x == 37 &&
           (f.glyphs[2].flags & CUI_TEXT_VIEW_BOLD));
    o.body_metrics = (cui_font_metrics){40, 0, 40};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.h == 30 && f.spans[1].image_bounds.y == 15 &&
           f.glyphs[1].bounds.h == 30);
    o.width = 30;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[1].image_bounds.y == 35 && f.glyphs[2].bounds.y == 50 &&
           f.blocks[0].bounds.h == 70);
    o.width = 200;
    o.body_metrics = (cui_font_metrics){0, 40, 40};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.glyphs[0].bounds.y == 10 && f.spans[1].image_bounds.y == 0 &&
           f.blocks[0].bounds.h == 30);
    assert(cui_text_view_select(&f.state, 1, 2));
    cui_text_view_range range;
    assert(cui_text_view_selected_source_range(&f.state, &range) && range.begin == 1 &&
           range.end == 14);
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "![alt](asset)"));
    assert(cui_text_view_set_text(&f.state, text("![a](asset)![b](asset) tail")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.state.span_count == 3 && f.spans[0].text.end == 1 && f.spans[1].text.begin == 1 &&
           f.spans[1].text.end == 2);
    assert(cui_text_view_set_text(&f.state, text("| a![alt](asset)b |\n| :---: |")) ==
           CUI_TEXT_VIEW_OK);
    o.width = 200;
    o.body_metrics = (cui_font_metrics){8, 2, 10};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    bool aligned = false;
    for (size_t i = 0; i < f.state.glyph_count; ++i) {
        cui_text_view_glyph *glyph = &f.glyphs[i];
        cui_text_view_span *span = &f.spans[glyph->span];
        if (span->flags & CUI_TEXT_VIEW_INLINE_IMAGE) {
            aligned = true;
            assert(glyph->bounds.x > 50 && span->image_bounds.x == glyph->bounds.x);
        }
    }
    assert(aligned);
}
static void test_linked_image_model(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source = "[![alt](asset \"image (title)\")](https://x.test) end";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(f.rendered, "  end\n") && f.state.span_count == 2);
    cui_text_view_span *image = &f.spans[0];
    assert((image->flags & CUI_TEXT_VIEW_INLINE_IMAGE) && image->text.end == 1 &&
           image->resource.end - image->resource.begin == 5 &&
           image->link.end - image->link.begin == strlen("https://x.test"));
    assert(cui_text_view_select(&f.state, 0, 1));
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "[![alt](asset \"image (title)\")](https://x.test)"));
    assert(cui_text_view_set_text(&f.state, text("![nested [alt]](<asset> \"title)\")")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].kind == CUI_TEXT_VIEW_PARAGRAPH &&
           f.blocks[0].resource.end - f.blocks[0].resource.begin == 5);
    assert(cui_text_view_set_text(&f.state, text("[text](https://x.test/a(b))")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.spans[0].link.end - f.spans[0].link.begin == strlen("https://x.test/a(b)"));
}
static void test_html_image_dimensions(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_HTML);
    cui_text_view_layout_options o = {.width = 200,
                                      .font_size = 14,
                                      .line_height = 20,
                                      .font_metrics_available = true,
                                      .body_metrics = {8, 2, 10}};
    assert(cui_text_view_set_text(
               &f.state, text("<p>a<img src='asset' width='20' height='40'>b<br>next</p>")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[1].image_bounds.w == 20 && f.spans[1].image_bounds.h == 40 &&
           f.spans[1].image_bounds.y == 0 && f.glyphs[0].bounds.y == 10 &&
           f.glyphs[2].bounds.y == 10 && f.glyphs[3].bounds.y == 40 && f.blocks[0].bounds.h == 60);
    assert(cui_text_view_set_text(&f.state, text("<p><img src='asset' width='60'></p>")) ==
           CUI_TEXT_VIEW_OK);
    f.spans[0].image_ready = true;
    f.spans[0].image = (cui_bitmap){.width = 2, .height = 1};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[0].image_bounds.w == 60 && f.spans[0].image_bounds.h == 30);
    f.spans[0].image_ready = false;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[0].image_bounds.w == 60 && f.spans[0].image_bounds.h == 20);
    assert(
        cui_text_view_set_text(
            &f.state, text("<p><img src='asset' width='20' style='width:40px;height:50%'></p>")) ==
        CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[0].image_bounds.w == 20 && f.spans[0].image_bounds.h == 10);
    assert(cui_text_view_set_text(&f.state, text("<p><img src='asset' width='invalid' height='-2' "
                                                 "style='width:12px;height:2e1'></p>")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[0].image_bounds.w == 12 && f.spans[0].image_bounds.h == 20);
    size_t count = f.state.glyph_count;
    f.spans[0].image_width.value = NAN;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_INVALID &&
           f.state.glyph_count == count);
    assert(cui_text_view_set_text(&f.state, text("<p><img src='asset' width='NaN' height='1e39' "
                                                 "style='width:-1;height:inf'></p>")) ==
           CUI_TEXT_VIEW_OK);
    assert(!f.spans[0].image_width.specified && !f.spans[0].image_height.specified);
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK &&
           f.spans[0].image_bounds.w == 15);
    assert(cui_text_view_set_text(&f.state, text("<table><tr><td>a<img src='asset' width='20' "
                                                 "height='40'>b<br>next</td></tr></table>")) ==
           CUI_TEXT_VIEW_OK);
    f.blocks[0].alignment = CUI_TEXT_VIEW_ALIGN_CENTER;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.glyphs[1].bounds.x - f.glyphs[0].bounds.x == 7 &&
           f.glyphs[2].bounds.x - f.glyphs[1].bounds.x == 20 &&
           f.spans[1].image_bounds.x == f.glyphs[1].bounds.x &&
           f.glyphs[0].line_top == f.glyphs[1].line_top);
}
static void test_document_plain_copy(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *sources[] = {"paragraph", "# Heading", "```c\nabcdef\n```"};
    const char *expected[] = {"rag\n", "ead\n", "bcd\n"};
    const size_t starts[] = {2, 1, 1};
    for (size_t i = 0; i < 3; ++i) {
        assert(cui_text_view_set_text(&f.state, text(sources[i])) == CUI_TEXT_VIEW_OK);
        assert(cui_text_view_select(&f.state, starts[i], starts[i] + 3));
        char output[64];
        size_t length;
        assert(cui_text_view_copy_document_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, output,
                                                     sizeof output, &length) == CUI_TEXT_VIEW_OK &&
               !strcmp(output, expected[i]));
        assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, output,
                                            sizeof output, &length) == CUI_TEXT_VIEW_OK &&
               length == 3);
    }
}
static void test_shared_disjoint_cells(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("| abcdefghij | Z |\n| --- | --- |")) ==
           CUI_TEXT_VIEW_OK);
    assert(
        cui_text_view_layout(&f.state,
                             (cui_text_view_layout_options){.width = 100,
                                                            .font_size = 14,
                                                            .line_height = 20,
                                                            .table_mode = CUI_TEXT_VIEW_TABLE_WRAP},
                             measure, NULL) == CUI_TEXT_VIEW_OK);
    f.state.viewport = (cui_rect){0, 0, 100, 100};
    cui_text_view_selection_member storage[1];
    cui_text_view_selection manager;
    assert(cui_text_view_selection_init(&manager, storage, 1));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&f.state, 77, 900, 0, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    float y = f.glyphs[0].bounds.y + 1;
    assert(cui_text_view_selection_project(&manager, 900, 0, y, 100, y));
    char output[128];
    size_t length;
    assert(cui_text_view_copy_document_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, output,
                                                 sizeof output, &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "abcdef Z\n\n"));
    assert(cui_text_view_copy_document_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output,
                                                 sizeof output, &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "| abcdef | Z |\n| :-- | :-- |"));
}
static void test_shared_selection_model(void) {
    /* Large bounded workspaces exceed the default Windows stack when combined. */
    static fixture a, b, isolated;
    setup(&a, CUI_TEXT_VIEW_MARKDOWN);
    setup(&b, CUI_TEXT_VIEW_MARKDOWN);
    setup(&isolated, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&a.state, text("first")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_text(&b.state, text("second")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_text(&isolated.state, text("other")) == CUI_TEXT_VIEW_OK);
    cui_text_view_layout_options options = {.width = 100, .font_size = 14, .line_height = 20};
    assert(cui_text_view_layout(&a.state, options, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&b.state, options, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&isolated.state, options, measure, NULL) == CUI_TEXT_VIEW_OK);
    a.state.viewport = (cui_rect){0, 0, 100, 20};
    b.state.viewport = (cui_rect){0, 40, 100, 20};
    isolated.state.viewport = (cui_rect){0, 20, 100, 20};
    cui_text_view_selection_member storage[3];
    cui_text_view_selection manager;
    assert(!cui_text_view_selection_init(&manager, storage, 0));
    assert(cui_text_view_selection_init(&manager, storage, 3));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&b.state, 2, 99, 20, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&a.state, 1, 99, 10, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(cui_text_view_selection_register(
        &manager, (cui_text_view_selection_member){&isolated.state, 3, 88, 0,
                                                   CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(cui_text_view_select(&isolated.state, 0, 2));
    assert(cui_text_view_selection_project(&manager, 99, 0, 1, 100, 41));
    assert(a.state.anchor == 0 && a.state.cursor == 5 && b.state.cursor == 6 &&
           isolated.state.anchor == 0 && isolated.state.cursor == 2);
    char copy[64];
    size_t length;
    assert(cui_text_view_selection_copy(&manager, CUI_TEXT_VIEW_COPY_PLAIN, copy, sizeof copy,
                                        &length) == CUI_TEXT_VIEW_OK &&
           !strcmp(copy, "first\n\nsecond\n"));
    strcpy(copy, "unchanged");
    assert(cui_text_view_selection_copy(&manager, CUI_TEXT_VIEW_COPY_PLAIN, copy, 2, &length) ==
               CUI_TEXT_VIEW_CAPACITY &&
           length == 14 && !strcmp(copy, "unchanged"));
    assert(cui_text_view_selection_project(&manager, 99, 100, 41, 0, 1));
    assert(a.state.anchor == 5 && a.state.cursor == 0 && b.state.anchor == 6);
    b.state.scroll.y = 10;
    b.state.viewport.h = 5;
    assert(cui_text_view_selection_project(&manager, 99, 0, 40, 100, 42));
    assert(a.state.anchor == a.state.cursor && b.state.anchor != b.state.cursor);
    assert(cui_text_view_selection_remove(&manager, 2));
    memset(&b.state, 0, sizeof b.state);
    assert(!cui_text_view_selection_project(&manager, 99, 0, 40, 100, 42));
    setup(&b, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&b.state, 2, 99, 20, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(!cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&b.state, 4, 99, 20, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    cui_text_view_selection_clear(&manager);
    assert(!manager.active && manager.count == 3);
    assert(cui_text_view_set_text(&b.state, text("![alt](asset)")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&b.state, options, measure, NULL) == CUI_TEXT_VIEW_OK);
    b.state.viewport = (cui_rect){0, 40, 100, 20};
    (void)cui_text_view_selection_project(&manager, 99, 0, 41, 100, 41);
    assert(b.state.anchor == b.state.cursor);
    assert(cui_text_view_select(&a.state, 0, 2));
    manager.owner = 1;
    manager.active = manager.dragging = true;
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&a.state, 1, 66, 10, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(!manager.active && !manager.dragging && a.state.anchor == a.state.cursor);
    assert(cui_text_view_select(&b.state, 0, 1));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&b.state, 2, 66, 20, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(b.state.anchor == b.state.cursor);
    assert(cui_text_view_set_text(&a.state, text("x")) == CUI_TEXT_VIEW_OK);
    assert(!a.state.glyph_count && !a.state.selection_projected);
    (void)cui_text_view_selection_project(&manager, 66, 0, 0, 100, 20);
    assert(a.state.anchor == a.state.cursor);
    assert(cui_text_view_selection_copy(&manager, CUI_TEXT_VIEW_COPY_SOURCE, copy, sizeof copy,
                                        &length) == CUI_TEXT_VIEW_OK &&
           length == 0);
}
static void test_image_source_boundaries(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source = "![first](one.png)![second](two.png) after";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(&f.state, 2, 8));
    cui_text_view_range range;
    assert(cui_text_view_selected_source_range(&f.state, &range) && range.begin == 0 &&
           range.end == strlen(source));
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK &&
           !strcmp(output, source));
    assert(cui_text_view_select(&f.state, 3, 8));
    assert(cui_text_view_selected_source_range(&f.state, &range) && range.begin > 0);
    source = "before![first](one.png)![second](two.png)";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(&f.state, 0, 6));
    assert(cui_text_view_selected_source_range(&f.state, &range) && range.end == strlen(source));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK &&
           !strcmp(output, source));
    assert(cui_text_view_select(&f.state, 0, 5));
    assert(cui_text_view_selected_source_range(&f.state, &range) && range.end == 5);
}
static void test_image_plain_copy(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("a![alt](asset)**b**")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(&f.state, 0, 3));
    cui_str raw = cui_text_view_selected_text(&f.state);
    assert(raw.data == f.rendered && raw.length == 3 && raw.data[1] == ' ');
    char output[64];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK &&
           length == 2 && !strcmp(output, "ab"));
    strcpy(output, "preserved");
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, output, 2, &length) ==
               CUI_TEXT_VIEW_CAPACITY &&
           length == 2 && !strcmp(output, "preserved"));
    assert(cui_text_view_select(&f.state, 1, 2));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, output, 1, &length) ==
               CUI_TEXT_VIEW_OK &&
           length == 0 && !output[0]);
    assert(cui_text_view_set_text(&f.state, text("a[![alt](asset)](https://x.test)b")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(&f.state, 0, 3));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK &&
           !strcmp(output, "ab"));
    assert(cui_text_view_select(&f.state, 1, 2));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK &&
           !strcmp(output, "[![alt](asset)](https://x.test)"));
}
static void test_markdown_html_image_model(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source =
        "Hi\n[<img src='asset' alt='image' width='20' height='40'>](https://x.test) after";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 1 && !strcmp(f.rendered, "Hi   after\n"));
    cui_text_view_span *image = NULL;
    for (size_t i = 0; i < f.state.span_count; ++i)
        if (f.spans[i].flags & CUI_TEXT_VIEW_INLINE_IMAGE)
            image = &f.spans[i];
    assert(image && image->resource.end - image->resource.begin == 5 &&
           image->image_width.value == 20 && image->image_height.value == 40);
    assert(cui_text_view_select(&f.state, image->text.begin, image->text.end));
    cui_text_view_range selected;
    assert(cui_text_view_selected_source_range(&f.state, &selected) &&
           source[selected.begin] == '<' && source[selected.end - 1] == '>');
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(
        !strcmp(output, "[<img src='asset' alt='image' width='20' height='40'>](https://x.test)"));
    assert(cui_text_view_set_text(&f.state, text("a<img alt='missing'>b")) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(f.rendered, "ab\n"));
}
static void test_root_html_image_object(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_HTML);
    const char *source = "<img\nsrc='asset' title='a>b' width='20' height='40'>next";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 2 && f.blocks[0].kind == CUI_TEXT_VIEW_PARAGRAPH &&
           f.blocks[0].text.end == 1 && (f.spans[0].flags & CUI_TEXT_VIEW_INLINE_IMAGE));
    assert(f.spans[0].source.end == (size_t)(strstr(source, "next") - source) &&
           f.spans[0].resource.end - f.spans[0].resource.begin == 5);
    cui_text_view_layout_options o = {.width = 200,
                                      .font_size = 14,
                                      .line_height = 20,
                                      .paragraph_gap = 16,
                                      .font_metrics_available = true,
                                      .body_metrics = {8, 2, 10}};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[0].image_bounds.h == 40 && f.spans[0].image_bounds.w == 20 &&
           f.blocks[1].bounds.y == 56);
    assert(cui_text_view_set_text(&f.state, text("<img alt='missing'>next")) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 1 && !strcmp(f.rendered, "next\n"));
}
static void test_html_inline_image_model(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_HTML);
    const char *source =
        "<p>before <a href='https://x.test'><img src='asset' alt='image'></a> after</p>";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 1 && !strcmp(f.rendered, "before   after\n"));
    assert(f.state.span_count == 3 && (f.spans[1].flags & CUI_TEXT_VIEW_INLINE_IMAGE));
    assert(f.spans[1].text.end - f.spans[1].text.begin == 1 &&
           f.spans[1].link.end > f.spans[1].link.begin);
    assert(cui_text_view_select(&f.state, f.spans[1].text.begin, f.spans[1].text.end));
    cui_text_view_range source_range = f.mapping[f.spans[1].text.begin].source;
    assert(!cui_text_view_selected_source_range(&f.state, NULL));
    assert(source[source_range.begin] == '<' && !memcmp(source + source_range.begin, "<img", 4) &&
           source[source_range.end - 1] == '>');
    cui_text_view_layout_options o = {.width = 400, .font_size = 14, .line_height = 20};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.glyphs[0].bounds.y == f.glyphs[f.state.glyph_count - 1].bounds.y);
    assert(cui_text_view_set_text(&f.state, text("<p>a<img alt='missing'>b</p>")) ==
           CUI_TEXT_VIEW_OK);
    assert(!strcmp(f.rendered, "ab\n") && f.state.span_count == 1);
}
static void test_image_only_table_copy(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("| ![alt](asset) |\n| --- |\n| after |")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.spans[0].flags & CUI_TEXT_VIEW_INLINE_IMAGE);
    assert(cui_text_view_select(&f.state, f.spans[0].text.begin, f.spans[0].text.end));
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "| ![alt](asset) |\n| :-- |\n|  |"));
}
static void test_image_font_metrics(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_HTML);
    assert(cui_text_view_set_text(&f.state,
                                  text("<img src='asset' alt='alt' width='2' height='1'>next")) ==
           CUI_TEXT_VIEW_OK);
    cui_text_view_layout_options o = {.width = 200,
                                      .font_size = 14,
                                      .line_height = 20,
                                      .paragraph_gap = 16,
                                      .font_metrics_available = true,
                                      .body_metrics = {8, 2, 10}};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[0].image_bounds.y == 12 && f.spans[0].image_bounds.h == 1 &&
           f.blocks[0].bounds.h == 20 && f.blocks[1].bounds.y == 36);
    o.body_metrics = (cui_font_metrics){4, 6, 10};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[0].image_bounds.y == 9);
    f.spans[0].image_height.value = 40;
    o.body_metrics = (cui_font_metrics){8, 2, 10};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[0].image_bounds.y == 0 && f.blocks[0].bounds.h == 40 &&
           f.blocks[1].bounds.y == 56);
    size_t count = f.state.glyph_count;
    o.body_metrics.ascent = NAN;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_INVALID);
    assert(f.state.glyph_count == count && f.blocks[1].bounds.y == 56);
    o.body_metrics.ascent = FLT_MAX;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_INVALID);
    o.font_metrics_available = false;
    f.spans[0].image_height.value = 1;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.spans[0].image_bounds.y == 0 && f.blocks[0].bounds.h == 20);
}
static void test_markdown(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    cui_text_view_state *s = &f.state;
    const char *source =
        "# Title\n\nHello **bold** and *italic*, `code`, [site](https://example.test).\n\n- "
        "alpha\n- beta\n\n```c\nint x;\n```\n\n| Name | Value |\n| --- | --- |\n| One | Two |\n";
    assert(cui_text_view_set_text(s, text(source)) == CUI_TEXT_VIEW_OK);
    cui_str rendered = cui_text_view_rendered_text(s);
    assert(strstr(rendered.data, "Hello bold and italic, code, site."));
    assert(!strstr(rendered.data, "**"));
    assert(strstr(rendered.data, "Name Value\nOne Two"));
    assert(s->block_count == 9);
    bool bold = false, italic = false, code = false, link = false;
    for (size_t i = 0; i < s->span_count; ++i) {
        bold |= (f.spans[i].flags & CUI_TEXT_VIEW_BOLD) != 0;
        italic |= (f.spans[i].flags & CUI_TEXT_VIEW_ITALIC) != 0;
        code |= (f.spans[i].flags & CUI_TEXT_VIEW_CODE) != 0;
        link |= f.spans[i].link.end > f.spans[i].link.begin;
    }
    assert(bold && italic && code && link);
    size_t offset = (size_t)(strstr(source, "**bold**") - source);
    cui_text_view_range range;
    assert(cui_text_view_range_for_source(s, (cui_text_view_range){offset, offset + 8}, &range));
    assert(range.end - range.begin == 4 && !memcmp(f.rendered + range.begin, "bold", 4));
    assert(!cui_text_view_range_for_source(s, (cui_text_view_range){offset, offset + 2}, &range));
    assert(
        cui_text_view_range_for_source(s, (cui_text_view_range){offset + 2, offset + 6}, &range));
    assert(cui_text_view_select(s, range.begin, range.end));
    assert(cui_text_view_selected_text(s).length == 4);
    cui_text_view_range selected;
    assert(cui_text_view_selected_source_range(s, &selected));
    assert(selected.begin == offset + 2 && selected.end == offset + 6);
    assert(cui_text_view_set_highlights(s, (cui_text_view_highlight[]){{range, {255, 100, 0, 100}}},
                                        1) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_highlights(
               s, (cui_text_view_highlight[]){{{range.end, range.begin}, {0}}}, 1) ==
           CUI_TEXT_VIEW_INVALID);
    assert(s->highlight_count == 1);
    assert(cui_text_view_layout(
               s,
               (cui_text_view_layout_options){
                   .width = 240, .font_size = 14, .line_height = 20, .paragraph_gap = 16},
               measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(s->height > 100 && s->glyph_count > 0);
    assert(f.blocks[5].kind == CUI_TEXT_VIEW_TABLE_CELL && f.blocks[5].bounds.x == 0);
    assert(f.blocks[6].bounds.x > 0 && f.blocks[6].bounds.y == f.blocks[5].bounds.y);
    assert(cui_text_view_reveal(s, range) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(s,
                                (cui_text_view_layout_options){.width = 240,
                                                               .font_size = 14,
                                                               .line_height = 20,
                                                               .paragraph_gap = 16,
                                                               .max_lines = 2},
                                measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(s->clamped && s->height == 40 && !s->reveal_pending);
    char saved[4096];
    memcpy(saved, f.rendered, sizeof saved);
    size_t old = s->text_length;
    assert(cui_text_view_set_text(s, (cui_str){"\xc0\xaf", 2}) == CUI_TEXT_VIEW_INVALID);
    assert(s->text_length == old && !memcmp(saved, f.rendered, old));
    s->workspace.span_capacity = 1;
    assert(cui_text_view_set_text(s, text("**one** *two* `three`")) == CUI_TEXT_VIEW_CAPACITY);
    assert(s->text_length == old);
    s->workspace.span_capacity = 512;
}
static void test_stream_motion_policy(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_PLAIN);
    cui_text_view_state *s = &f.state;
    cui_text_view_motion motion = cui_text_view_motion_default();
    assert(motion.duration == .35f && motion.stagger == 0 &&
           motion.easing == CUI_TEXT_VIEW_FADE_EASE_OUT_CUBIC);
    motion = (cui_text_view_motion){
        .duration = .6f, .stagger = .1f, .easing = CUI_TEXT_VIEW_FADE_LINEAR};
    assert(cui_text_view_set_motion(s, motion));
    assert(cui_text_view_set_text(s, text("prefix ")) == CUI_TEXT_VIEW_OK);
    s->stream_fade = true;
    s->time = 2;
    assert(cui_text_view_set_text(s, text("prefix one two three")) == CUI_TEXT_VIEW_OK);
    assert(f.mapping[7].born == 2 && f.mapping[10].born == 2);
    assert(f.mapping[11].born == 2.1f && f.mapping[15].born == 2.2f);
    assert(cui_text_view_stream_opacity(s, 0) == 1);
    assert(cui_text_view_stream_opacity(s, 7) == 0);
    assert(cui_text_view_advance(s, .15f));
    assert(fabsf(cui_text_view_stream_opacity(s, 7) - .25f) < .00001f);
    assert(cui_text_view_stream_opacity(s, 15) == 0);
    assert(cui_text_view_set_text(s, text("prefix one two three four")) == CUI_TEXT_VIEW_OK);
    assert(f.mapping[15].born == 2.2f);     /* Existing delayed units keep their schedule. */
    assert(f.mapping[21].born == s->time);  /* The next chunk overlaps the first. */
    assert(cui_text_view_advance(s, .55f)); /* Last word is still fading. */
    assert(!cui_text_view_advance(s, .11f));
    assert(cui_text_view_stream_opacity(s, 15) == 1);
    /* A replacement must clear even an unchanged prefix's unfinished fade. */
    s->time = 3;
    assert(cui_text_view_set_text(s, text("prefix one two three four new")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_stream_opacity(s, 26) == 0);
    assert(cui_text_view_set_text(s, text("prefix one two three four next")) == CUI_TEXT_VIEW_OK);
    assert(!cui_text_view_advance(s, 0));
    for (size_t i = 0; i < s->text_length; ++i)
        assert(cui_text_view_stream_opacity(s, i) == 1);
    /* Invalid policy is transactional. */
    cui_text_view_motion invalid[] = {{.duration = NAN},
                                      {.duration = -1},
                                      {.duration = INFINITY},
                                      {.duration = 1, .stagger = NAN},
                                      {.duration = 1, .stagger = -1},
                                      {.duration = 1, .easing = (cui_text_view_fade_easing)99}};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        assert(!cui_text_view_set_motion(s, invalid[i]));
        assert(s->fade_duration == motion.duration && s->fade_stagger == motion.stagger &&
               s->fade_easing == motion.easing);
    }
    assert(!cui_text_view_set_motion(NULL, motion));
    assert(cui_text_view_stream_opacity(NULL, 0) == 1);
    assert(cui_text_view_stream_opacity(s, SIZE_MAX) == 1);
    assert(cui_text_view_set_motion(s, (cui_text_view_motion){0}));
    assert(cui_text_view_set_text(s, text("prefix one two three four next snap")) ==
           CUI_TEXT_VIEW_OK);
    assert(!cui_text_view_advance(s, 0));
}
static void test_stream_stagger_utf8_and_leaf_limits(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_PLAIN);
    cui_text_view_state *s = &f.state;
    s->stream_fade = true;
    s->time = 1;
    assert(cui_text_view_set_motion(s, (cui_text_view_motion){.duration = .4f, .stagger = .1f}));
    assert(cui_text_view_set_text(s, text("é 你好あ한 A")) == CUI_TEXT_VIEW_OK);
    /* Latin word plus trailing space, then each Chinese/Japanese/Hangul scalar.
     * Six units exceed .4 seconds, so the complete leaf fades as one chunk. */
    for (size_t i = 0; i < s->text_length; ++i)
        assert(f.mapping[i].born == 1);
    assert(cui_text_view_set_text(s, text("")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_text(s, text("你好あ한")) == CUI_TEXT_VIEW_OK);
    for (size_t scalar = 0; scalar < 4; ++scalar)
        for (size_t byte = 0; byte < 3; ++byte)
            assert(f.mapping[scalar * 3 + byte].born == 1 + (float)scalar * .1f);
    /* Unicode whitespace remains with its preceding word. */
    assert(cui_text_view_set_text(s, text("")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_text(s, text("é\xc2\xa0"
                                          "tail")) == CUI_TEXT_VIEW_OK);
    assert(f.mapping[0].born == 1 && f.mapping[3].born == 1 && f.mapping[4].born == 1.1f);
    s->time = 1.1f;
    assert(fabsf(cui_text_view_stream_opacity(s, 0) - .578125f) < .00001f);
    assert(cui_text_view_set_motion(
        s,
        (cui_text_view_motion){.duration = .4f, .easing = CUI_TEXT_VIEW_FADE_EASE_IN_OUT_CUBIC}));
    assert(fabsf(cui_text_view_stream_opacity(s, 0) - .0625f) < .00001f);
    s->time = 1.3f;
    assert(fabsf(cui_text_view_stream_opacity(s, 0) - .9375f) < .00001f);
    s->reduced_motion = true;
    assert(cui_text_view_stream_opacity(s, 0) == 1 && !cui_text_view_advance(s, 0));
    /* Markdown completion reparses formatting: changed glyphs fade together,
     * while distinct table-cell leaves each restart their local stagger. */
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    s = &f.state;
    assert(cui_text_view_set_text(s, text("**bo")) == CUI_TEXT_VIEW_OK);
    s->stream_fade = true;
    s->time = 2;
    assert(cui_text_view_set_motion(s, (cui_text_view_motion){.duration = .5f, .stagger = .1f}));
    assert(cui_text_view_set_text(s, text("**bold**")) == CUI_TEXT_VIEW_OK);
    assert(f.mapping[0].born == 2 && f.mapping[3].born == 2);
    assert(cui_text_view_set_text(s, text("")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_text(s, text("| A B | C D |\n| --- | --- |\n| E F | G H |")) ==
           CUI_TEXT_VIEW_OK);
    for (size_t i = 0; i < s->block_count; ++i) {
        cui_text_view_block *b = &f.blocks[i];
        if (b->kind == CUI_TEXT_VIEW_TABLE_CELL) {
            assert(f.mapping[b->text.begin].born == 2);
            assert(f.mapping[b->text.begin + 2].born == 2.1f);
        }
    }
    /* Failed parse preserves pending fade times and the last document. */
    float born = f.mapping[0].born;
    size_t length = s->text_length;
    assert(cui_text_view_set_text(s, (cui_str){"\xff", 1}) == CUI_TEXT_VIEW_INVALID);
    assert(f.mapping[0].born == born && s->text_length == length);
}
static void test_unicode_ranges_and_stream(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    cui_text_view_state *s = &f.state;
    assert(cui_text_view_set_text(s, text("hé &amp; \\*")) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(f.rendered, "hé & *\n"));
    assert(!cui_text_view_select(s, 2, 3));
    cui_text_view_range r;
    assert(cui_text_view_range_for_source(s, (cui_text_view_range){5, 6}, &r));
    assert(r.end - r.begin == 1 && f.rendered[r.begin] == '&');
    assert(cui_text_view_set_highlights(s, (cui_text_view_highlight[]){{{0, 3}, {1, 2, 3, 4}}},
                                        1) == CUI_TEXT_VIEW_OK);
    s->stream_fade = true;
    s->time = 1;
    assert(cui_text_view_set_text(s, text("hé &amp; \\* tail")) == CUI_TEXT_VIEW_OK);
    assert(s->highlight_count == 1 && f.highlights[0].range.begin == 0 &&
           f.highlights[0].range.end == 3);
    assert(cui_text_view_advance(s, .1f));
    assert(!cui_text_view_advance(s, .4f));
    assert(cui_text_view_set_text(s, text("prefix hé &amp; \\* tail")) == CUI_TEXT_VIEW_OK);
    assert(s->highlight_count == 1 && f.highlights[0].range.begin == 7 &&
           f.highlights[0].range.end == 10);
    assert(!cui_text_view_advance(s, 0));
    assert(cui_text_view_set_text(s, text("prefix hi &amp; \\* tail")) == CUI_TEXT_VIEW_OK);
    assert(s->highlight_count == 0);
    assert(cui_text_view_set_text(s, text("**bo")) == CUI_TEXT_VIEW_OK);
    s->time = 2;
    assert(cui_text_view_set_text(s, text("**bold**")) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(f.rendered, "bold\n"));
    assert(f.mapping[0].born == 2 && f.mapping[0].flags & CUI_TEXT_VIEW_BOLD);
    s->reduced_motion = true;
    assert(!cui_text_view_advance(s, 0));
}
static void test_paragraphs_and_numbered_markers(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("one\ntwo  \nthree\n\n12. item\n99. next")) ==
           CUI_TEXT_VIEW_OK);
    assert(!strcmp(f.rendered, "one two\nthree\nitem\nnext\n"));
    assert(f.state.block_count == 3);
    assert(!strcmp(f.blocks[1].marker_text, "12.") && !strcmp(f.blocks[2].marker_text, "13."));
    cui_text_view_range r = f.blocks[1].list_marker;
    assert(r.end - r.begin == 3 && !memcmp(f.source + r.begin, "12.", 3));
    assert(cui_text_view_range_for_source(&f.state, (cui_text_view_range){3, 4}, &r));
    assert(r.end - r.begin == 1 && f.rendered[r.begin] == ' ');
    assert(cui_text_view_layout(
               &f.state,
               (cui_text_view_layout_options){
                   .width = 160, .font_size = 14, .line_height = 20, .paragraph_gap = 16},
               measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[1].text_inset == 28 && f.blocks[2].text_inset == 28);
    char output[256];
    size_t length;
    assert(cui_text_view_select(&f.state, 0, f.blocks[0].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "one two  \nthree"));
    assert(cui_text_view_select(&f.state, f.blocks[1].text.begin, f.blocks[2].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "12. item\n13. next"));
}
static void test_source_copy(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source = "# title\n\nhello **bold** [link](https://x.test) `a`";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    char output[256];
    size_t length;
    size_t a = (size_t)(strstr(f.rendered, "bold") - f.rendered);
    assert(cui_text_view_select(&f.state, a + 1, a + 3));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "**ol**") && length == 6);
    memcpy(output, "unchanged", 10);
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, 3, &length) ==
           CUI_TEXT_VIEW_CAPACITY);
    assert(!strcmp(output, "unchanged") && length == 6);
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, NULL, 0, &length) ==
               CUI_TEXT_VIEW_CAPACITY &&
           length == 6);
    a = (size_t)(strstr(f.rendered, "link") - f.rendered);
    assert(cui_text_view_select(&f.state, a, a + 4));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "[link](https://x.test)"));
    assert(cui_text_view_select(&f.state, 0, f.state.text_length));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(length == strlen(source) && !strcmp(output, source));
    assert(cui_text_view_set_text(&f.state, text("before &amp;amp; \\` end")) == CUI_TEXT_VIEW_OK);
    a = (size_t)(strstr(f.rendered, "&amp;") - f.rendered);
    assert(cui_text_view_select(&f.state, a, a + 7));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "\\&amp; \\`"));
    setup(&f, CUI_TEXT_VIEW_HTML);
    assert(cui_text_view_set_text(&f.state, text("<b>hello</b>")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(&f.state, 0, 5));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "hello"));
}
static void test_table_copy_alignment(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state,
                                  text("| A | B | C |\n| :-- | :-: | --: |\n| x | y | z |")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].alignment == CUI_TEXT_VIEW_ALIGN_LEFT &&
           f.blocks[1].alignment == CUI_TEXT_VIEW_ALIGN_CENTER &&
           f.blocks[2].alignment == CUI_TEXT_VIEW_ALIGN_RIGHT);
    assert(cui_text_view_layout(
               &f.state,
               (cui_text_view_layout_options){
                   .width = 300, .font_size = 14, .line_height = 20, .paragraph_gap = 16},
               measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.glyphs[0].bounds.x == 8);
    assert(f.glyphs[1].bounds.x > 140 && f.glyphs[1].bounds.x < 160);
    assert(f.glyphs[2].bounds.x > 280);
    size_t a = (size_t)(strstr(f.rendered, "y") - f.rendered);
    assert(cui_text_view_select(&f.state, a, a + 1));
    char output[256];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "|  |  |  |\n| :-- | :-: | --: |\n|  | y |  |"));
}
static void test_fenced_code_content(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("```` c metadata\na\n```\nb\n````")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 1 && f.blocks[0].kind == CUI_TEXT_VIEW_CODE_BLOCK);
    cui_text_view_range r = f.blocks[0].text;
    assert(r.end - r.begin == 7 && !memcmp(f.rendered + r.begin, "a\n```\nb", 7));
    r = f.blocks[0].resource;
    assert(r.end - r.begin == 1 && f.source[r.begin] == 'c');
    assert(cui_text_view_select(&f.state, 0, f.blocks[0].text.end));
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "````c\na\n```\nb\n````"));
    assert(cui_text_view_set_text(&f.state, text("```c\na\n```")) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].text.end - f.blocks[0].text.begin == 1);
    assert(cui_text_view_layout(&f.state,
                                (cui_text_view_layout_options){.width = 200,
                                                               .font_size = 14,
                                                               .line_height = 20,
                                                               .paragraph_gap = 16,
                                                               .code_actions_height = 32},
                                measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.h == 44 && f.glyphs[0].font_size == 14);
}
static void test_proportional_table_defaults(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state,
                                  text("| A | abcdefghijklmnopqrst |\n| --- | --- |\n| x | y |")) ==
           CUI_TEXT_VIEW_OK);
    cui_text_view_layout_options o = {
        .width = 300, .font_size = 14, .line_height = 20, .paragraph_gap = 16};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.w == 64 && f.blocks[1].bounds.w == 236);
    assert(f.blocks[0].bounds.h == 28 && f.blocks[2].bounds.w == 64);
    assert(f.blocks[0].table_columns == 2 && !(f.glyphs[0].flags & CUI_TEXT_VIEW_SEMIBOLD));
    o.width = 100;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.w == 64 && f.blocks[1].bounds.x == 64 && f.blocks[1].bounds.w == 64);
    size_t glyph_count = f.state.glyph_count;
    cui_rect bounds = f.blocks[0].bounds;
    o.width = FLT_MAX;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_INVALID);
    assert(f.state.glyph_count == glyph_count && f.blocks[0].bounds.w == bounds.w);
    o.width = 10000000;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    for (size_t b = 0; b < f.state.block_count; ++b)
        assert(isfinite(f.blocks[b].bounds.x) && isfinite(f.blocks[b].bounds.w));
    o.table_actions_height = FLT_MAX;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_INVALID);
    o.table_actions_height = 0;
    char source[256];
    memcpy(source, "| A | ", 6);
    memset(source + 6, 'x', 200);
    strcpy(source + 206, " |\n| --- | --- |");
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    o.width = 2000;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(fabsf(f.blocks[0].bounds.w - (2000.f * 5 / 155)) < .01f);
}
static cui_size table_measure(void *user, cui_str str, float font, unsigned flags) {
    (void)user;
    (void)font;
    float width = 0;
    for (size_t i = 0; i < str.length; ++i)
        width += str.data[i] == 'W' ? 100 : 1;
    if (flags & CUI_TEXT_VIEW_BOLD)
        width *= 2;
    return (cui_size){width, 20};
}
static void test_adaptive_table_model(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("| WWWW | iiii |\n| --- | --- |\n| x | y |")) ==
           CUI_TEXT_VIEW_OK);
    cui_text_view_layout_options o = {.width = 100,
                                      .font_size = 14,
                                      .line_height = 20,
                                      .table_mode = CUI_TEXT_VIEW_TABLE_ADAPTIVE};
    assert(cui_text_view_layout(&f.state, o, table_measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.w == 208.5f && f.blocks[1].bounds.w == 48);
    assert(f.blocks[0].bounds.h > 28);
    o.width = 1000;
    assert(cui_text_view_layout(&f.state, o, table_measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(fabsf(f.blocks[0].bounds.w - 998.f * 417 / 465) < .01f);
    assert(fabsf(f.blocks[1].bounds.x + f.blocks[1].bounds.w - 999) < .01f);
    o.width = 100;
    o.table_mode = CUI_TEXT_VIEW_TABLE_NOWRAP;
    assert(cui_text_view_layout(&f.state, o, table_measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.w == 417 && f.blocks[1].bounds.w == 48);
    assert(f.blocks[0].bounds.h == 28);
    assert(cui_text_view_set_text(&f.state, text("| **WWWW** | iiii |\n| --- | --- |")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&f.state, o, table_measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.w == 817);
    assert(cui_text_view_set_text(&f.state, text("| **WWWW** | iiii |\n| --- | --- |\n| x |")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&f.state, o, table_measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].table_track_width == 867 && f.blocks[0].table_frame.h == 58);
    o.table_mode = (cui_text_view_table_mode)-1;
    assert(cui_text_view_layout(&f.state, o, table_measure, NULL) == CUI_TEXT_VIEW_INVALID);
}
static void test_task_list_model(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state, text("- [ ] todo\n- [x] done\n3. [X] ordered\n- [q] literal\n- [x]")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 5);
    assert(f.blocks[0].task && !f.blocks[0].checked);
    assert(f.blocks[1].task && f.blocks[1].checked);
    assert(f.blocks[2].task && f.blocks[2].checked && f.blocks[2].list_number == 3);
    assert(!f.blocks[3].task && f.blocks[4].task && f.blocks[4].checked);
    assert(!memcmp(f.rendered, "todo\ndone\nordered\n[q] literal\n", 30));
    assert(f.mapping[0].source.begin == 6);
    assert(cui_text_view_select(&f.state, 0, f.blocks[1].text.end));
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "- [ ] todo\n- [x] done"));
    assert(cui_text_view_select(&f.state, f.blocks[2].text.begin, f.blocks[2].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "3. [x] ordered"));
    assert(cui_text_view_layout(
               &f.state,
               (cui_text_view_layout_options){.width = 200, .font_size = 14, .line_height = 20},
               measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[2].text_inset == 20);
    assert(f.blocks[3].text_inset == 14 && !strcmp(f.blocks[3].prefix_text, "\xe2\x80\xa2 "));
}
static void test_resource_decoding(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(
        cui_text_view_set_text(&f.state, text("[site](https://x.test?a=1&amp;b=\\!&#x1f642;)")) ==
        CUI_TEXT_VIEW_OK);
    char output[128] = "untouched";
    size_t length;
    cui_text_view_range resource = f.spans[0].link;
    assert(cui_text_view_decode_resource(&f.state, resource, output, 2, &length) ==
           CUI_TEXT_VIEW_CAPACITY);
    assert(!strcmp(output, "untouched") && length > 2);
    assert(cui_text_view_decode_resource(&f.state, resource, output, sizeof output, &length) ==
           CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "https://x.test?a=1&b=!\xf0\x9f\x99\x82"));
    assert(length == strlen(output));
    assert(cui_text_view_decode_resource(
               &f.state,
               (cui_text_view_range){f.state.source_length + 1, f.state.source_length + 1}, output,
               sizeof output, &length) == CUI_TEXT_VIEW_INVALID);
    setup(&f, CUI_TEXT_VIEW_HTML);
    assert(cui_text_view_set_text(&f.state, text("<a href='x\\!&amp;y'>site</a>")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_decode_resource(&f.state, f.spans[0].link, output, sizeof output,
                                         &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "x\\!&y"));
    setup(&f, CUI_TEXT_VIEW_PLAIN);
    assert(cui_text_view_set_text(&f.state, text("x\\!&amp;y")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_decode_resource(&f.state, (cui_text_view_range){0, f.state.source_length},
                                         output, sizeof output, &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "x\\!&amp;y"));
}
static void test_nested_list_model(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state,
               text("1. parent\n   4. child\n      2. grand\n   9. sibling\n9. next\n\nlast")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].list_parent == SIZE_MAX && f.blocks[1].list_parent == 0 &&
           f.blocks[2].list_parent == 1 && f.blocks[3].list_parent == 0);
    assert(f.blocks[1].list_depth == 1 && f.blocks[2].list_depth == 2);
    assert(f.blocks[3].list_number == 5 && f.blocks[4].list_number == 2);
    cui_text_view_layout_options o = {.width = 300, .font_size = 14, .line_height = 20};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[1].bounds.x == 16 && f.blocks[2].bounds.x == 32);
    assert(!strcmp(f.blocks[1].prefix_text, "D. ") && !strcmp(f.blocks[2].prefix_text, "b. ") &&
           !strcmp(f.blocks[3].prefix_text, "E. "));
    char output[256];
    size_t length;
    assert(cui_text_view_select(&f.state, f.blocks[2].text.begin, f.blocks[2].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "1. \n   4. \n      2. grand"));
    assert(cui_text_view_select(&f.state, f.blocks[1].text.begin, f.blocks[3].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "1. \n   4. child\n      2. grand\n   5. sibling"));
    assert(
        cui_text_view_set_text(&f.state, text("- [x]\n  - child\n    0. zero\n       1. below")) ==
        CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(f.blocks[1].prefix_text, "\xe2\x97\xa6 ") &&
           !strcmp(f.blocks[2].prefix_text, "0. ") && !strcmp(f.blocks[3].prefix_text, "a. "));
    assert(cui_text_view_select(&f.state, f.blocks[1].text.begin, f.blocks[1].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "- [x]\n  - child"));
    char nested[2048];
    size_t at = 0;
    for (unsigned depth = 0; depth <= CUI_TEXT_VIEW_LIST_DEPTH_LIMIT; ++depth) {
        memset(nested + at, ' ', depth * 2);
        at += depth * 2;
        memcpy(nested + at, "- item\n", 7);
        at += 7;
    }
    nested[at] = 0;
    assert(cui_text_view_set_text(&f.state, text(nested)) == CUI_TEXT_VIEW_INVALID);
    assert(f.state.block_count == 4 && f.blocks[1].list_parent == 0);
}
static void test_first_list_table(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source =
        "10. | a | b |\n    | --- | --- |\n    | x | y |\n    - child\n\n    after\n11. next";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 7 && f.blocks[0].kind == CUI_TEXT_VIEW_TABLE_CELL &&
           f.blocks[0].list_item && f.blocks[0].list_ordered && f.blocks[0].list_number == 10);
    assert(f.blocks[1].list_parent == 0 && f.blocks[3].list_parent == 0 &&
           f.blocks[4].list_parent == 0 && f.blocks[5].list_parent == 0 &&
           f.blocks[6].list_number == 11);
    assert(cui_text_view_select(&f.state, 0, f.blocks[6].text.end));
    char output[256];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(
        output,
        "10. | a | b |\n    | :-- | :-- |\n    | x | y |\n    after\n    - child\n11. next"));
    cui_text_view_layout_options o = {
        .width = 400, .font_size = 14, .line_height = 20, .paragraph_gap = 16};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].table_frame.x == 28 && f.blocks[0].table_frame.w == 372 &&
           f.blocks[0].text_inset == 8 && f.blocks[4].bounds.y == f.blocks[0].table_frame.h);
    assert(
        cui_text_view_set_text(
            &f.state, text("- | abcdefghijklmnopqrstuvwxyz | b |\n  | --- | --- |\n  | x | y |")) ==
        CUI_TEXT_VIEW_OK);
    o.width = 100;
    o.table_mode = CUI_TEXT_VIEW_TABLE_NOWRAP;
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    f.blocks[0].table_scroll.x = 3;
    assert(cui_text_view_set_text(&f.state, text("- | abcdefghijklmnopqrstuvwxyz | b |\n  | --- | "
                                                 "--- |\n  | x | y |\n  | next | row |")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].table_scroll.x == 3);
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].table_frame.x == 14 && f.blocks[0].table_frame.w == 86 &&
           f.blocks[0].table_track_width > 86);
}
static void test_nested_table_structure(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state, text("10. parent\n    - child\n\n    | a | b |\n    | --- | --- |\n    | "
                              "x | y |\n\n    after\n11. next")) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 8 && f.blocks[2].kind == CUI_TEXT_VIEW_TABLE_CELL &&
           f.blocks[2].list_parent == 0 && f.blocks[5].list_parent == 0 &&
           f.blocks[6].list_parent == 0 && f.blocks[7].list_number == 11);
    cui_text_view_layout_options o = {
        .width = 400, .font_size = 14, .line_height = 20, .paragraph_gap = 16};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[2].table_frame.x == 16 && f.blocks[2].table_frame.w == 384 &&
           f.blocks[2].bounds.x == 16 && f.blocks[3].bounds.x == 208 &&
           f.blocks[6].bounds.y == f.blocks[2].table_frame.y + f.blocks[2].table_frame.h);
    assert(cui_text_view_select(&f.state, 0, f.blocks[7].text.end));
    char output[256];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "10. parent\n    | a | b |\n    | :-- | :-- |\n    | x | y |\n    "
                           "after\n    - child\n11. next"));
    assert(cui_text_view_set_text(&f.state, text("| a | b |\n| --- | --- |\n| x | y |")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.state.height == f.blocks[0].table_frame.h);
}
static void test_list_image_structure(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(
        cui_text_view_set_text(
            &f.state, text("10. ![alt](asset)\n    - child\n\n    ![second](asset)\n11. next")) ==
        CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 4 && f.blocks[0].kind == CUI_TEXT_VIEW_LIST_ITEM &&
           f.blocks[0].list_item && f.blocks[0].list_ordered && f.blocks[0].list_number == 10);
    assert(f.blocks[1].list_parent == 0 && f.blocks[2].kind == CUI_TEXT_VIEW_PARAGRAPH &&
           f.blocks[2].list_continuation && f.blocks[2].list_parent == 0 &&
           f.blocks[3].list_number == 11);
    assert(cui_text_view_select(&f.state, 0, f.blocks[3].text.end));
    char output[256];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "10. ![alt](asset)\n    ![second](asset)\n    - child\n11. next"));
    assert(cui_text_view_select(&f.state, f.blocks[2].text.begin, f.blocks[2].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "10. ![second](asset)"));
}
static void test_quote_paragraph_lines(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source = "> first  \n> second\n> third\n\noutside";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 2 && f.blocks[0].kind == CUI_TEXT_VIEW_QUOTE);
    assert(!memcmp(f.rendered, "first\nsecond third", 18));
    assert(cui_text_view_select(&f.state, 0, f.blocks[0].text.end));
    cui_text_view_range selected;
    assert(cui_text_view_selected_source_range(&f.state, &selected));
    assert(selected.begin == 2 && selected.end == (size_t)(strstr(source, "third") - source) + 5);
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "> first  \n> second third"));
    assert(cui_text_view_set_text(&f.state, text("- > first  \n  > second\n  > third\n- next")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 2 && f.blocks[0].list_item &&
           f.blocks[0].kind == CUI_TEXT_VIEW_QUOTE);
    assert(cui_text_view_select(&f.state, 0, f.blocks[0].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "- > first  \n  > second third"));
    assert(cui_text_view_set_text(&f.state, text("- parent\n\n  > first  \n  > second")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 2 && f.blocks[1].list_continuation);
    assert(cui_text_view_select(&f.state, 0, f.blocks[1].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "- parent\n  > first  \n  > second"));
}
static void test_list_nonparagraph_blocks(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state, text("- ## heading\n  - child\n\n  > quote\n\n  after\n- next")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 5 && f.blocks[0].kind == CUI_TEXT_VIEW_HEADING &&
           f.blocks[0].level == 2 && f.blocks[0].list_item && !f.blocks[0].list_ordered);
    assert(f.blocks[1].list_parent == 0 && f.blocks[2].kind == CUI_TEXT_VIEW_QUOTE &&
           f.blocks[2].list_continuation && f.blocks[2].list_parent == 0);
    assert(f.blocks[3].list_continuation && !f.blocks[3].list_repeat_marker);
    cui_text_view_layout_options o = {
        .width = 400, .font_size = 14, .line_height = 20, .paragraph_gap = 16};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.x == 14 && f.blocks[0].bounds.h == 30 && f.blocks[2].bounds.x == 16 &&
           f.blocks[2].text_inset == 12);
    assert(cui_text_view_select(&f.state, f.blocks[0].text.begin, f.blocks[4].text.end));
    char output[256];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "- ## heading\n  > quote\n  after\n  - child\n- next"));
    assert(cui_text_view_set_text(&f.state, text("10. > quote\n\n    # subheading\n11. next")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].kind == CUI_TEXT_VIEW_QUOTE && f.blocks[0].list_ordered &&
           f.blocks[1].kind == CUI_TEXT_VIEW_HEADING && f.blocks[1].list_parent == 0 &&
           f.blocks[2].list_number == 11);
    assert(cui_text_view_select(&f.state, f.blocks[0].text.begin, f.blocks[2].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "10. > quote\n    # subheading\n11. next"));
}
static void test_first_list_fence(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source = "- ```rust\n  one\n  two\n  ```\n  - child\n\n  after";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 3 && f.blocks[0].kind == CUI_TEXT_VIEW_CODE_BLOCK &&
           f.blocks[0].list_item && f.blocks[1].list_parent == 0 && f.blocks[2].list_parent == 0);
    assert(!memcmp(f.rendered, "one\ntwo\nchild\nafter", 19));
    cui_text_view_range selected;
    assert(cui_text_view_select(&f.state, 0, 3));
    assert(cui_text_view_selected_source_range(&f.state, &selected));
    assert(selected.begin == 12 && selected.end == 15);
    assert(cui_text_view_select(&f.state, 4, 7));
    assert(cui_text_view_selected_source_range(&f.state, &selected));
    assert(selected.begin == 18 && selected.end == 21);
    assert(cui_text_view_select(&f.state, 0, 7));
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "- ```rust\n  one\n  two\n  ```"));
    cui_text_view_layout_options o = {
        .width = 400, .font_size = 14, .line_height = 20, .paragraph_gap = 16};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.x == 14 && f.blocks[0].list_prefix_width == 14 &&
           f.blocks[0].text_inset == 12);
    assert(cui_text_view_set_text(&f.state, text("10. ~~~\n    a\\\\b\n    ~~~\n11. next")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].list_item && f.blocks[0].list_number == 10 && f.blocks[1].list_number == 11);
    assert(!memcmp(f.rendered, "a\\\\b", 4));
    assert(f.mapping[1].source.begin == 13 && f.mapping[2].source.begin == 14);
}
static void test_nested_fenced_continuation(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source = "1. parent\n   - child\n\n   ```rust\n   one\n   two\n   ```\n\n   after";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 4 && f.blocks[2].kind == CUI_TEXT_VIEW_CODE_BLOCK &&
           f.blocks[2].list_parent == 0 && f.blocks[2].list_continuation);
    assert(f.blocks[3].list_parent == 0 && !f.blocks[3].list_repeat_marker);
    size_t code = f.blocks[2].text.begin;
    assert(!memcmp(f.rendered + code, "one\ntwo", 7));
    cui_text_view_range selected;
    assert(cui_text_view_select(&f.state, code, code + 3));
    assert(cui_text_view_selected_source_range(&f.state, &selected));
    assert(selected.begin == (size_t)(strstr(source, "one") - source) &&
           selected.end == selected.begin + 3);
    assert(cui_text_view_select(&f.state, code + 4, code + 7));
    assert(cui_text_view_selected_source_range(&f.state, &selected));
    assert(selected.begin == (size_t)(strstr(source, "two") - source) &&
           selected.end == selected.begin + 3);
    assert(cui_text_view_select(&f.state, code, code + 7));
    char output[256];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "1. ```rust\n   one\n   two\n   ```"));
    assert(cui_text_view_set_text(&f.state, text("  ```\n  a\\\\b\n  ```")) == CUI_TEXT_VIEW_OK);
    assert(!memcmp(f.rendered, "a\\\\b", 4));
    assert(f.mapping[0].source.begin == 8 && f.mapping[1].source.begin == 9 &&
           f.mapping[2].source.begin == 10);
}
static void test_nested_list_continuations(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state,
                                  text("- parent\n  - child\n\n  resumed\n\n  final\n- sibling")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 5 && f.blocks[2].list_parent == 0 &&
           f.blocks[3].list_parent == 0);
    assert(f.blocks[2].list_repeat_marker && !f.blocks[3].list_repeat_marker);
    cui_text_view_layout_options o = {
        .width = 400, .font_size = 14, .line_height = 20, .paragraph_gap = 16};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[2].bounds.x == 0 && f.blocks[2].text_inset == f.blocks[0].text_inset &&
           f.blocks[3].bounds.x == 16);
    char output[256];
    size_t length;
    assert(cui_text_view_select(&f.state, f.blocks[0].text.begin, f.blocks[4].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "- parent\n  resumed\n  final\n  - child\n- sibling"));
    assert(cui_text_view_select(&f.state, f.blocks[1].text.begin, f.blocks[2].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "- resumed\n  - child"));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "child\nresumed"));
    assert(
        cui_text_view_set_text(
            &f.state, text("10. parent\n    - child\n\n    resumed\n    - second\n\n    final")) ==
        CUI_TEXT_VIEW_OK);
    assert(f.blocks[2].list_repeat_marker && f.blocks[4].list_repeat_marker &&
           f.blocks[4].list_parent == 0);
    assert(cui_text_view_select(&f.state, f.blocks[0].text.begin, f.blocks[4].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "10. parent\n    resumed\n    final\n    - child\n    - second"));
}
static void test_setext_headings(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("first\nsecond\n===\n\n---\nSome text\n---")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 3);
    assert(f.blocks[0].kind == CUI_TEXT_VIEW_HEADING && f.blocks[0].level == 1);
    assert(f.blocks[1].kind == CUI_TEXT_VIEW_RULE);
    assert(f.blocks[2].kind == CUI_TEXT_VIEW_HEADING && f.blocks[2].level == 2);
    char output[128];
    size_t length;
    assert(cui_text_view_select(&f.state, f.blocks[0].text.begin, f.blocks[0].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "# first second"));
    assert(cui_text_view_set_text(&f.state, text("ordinary\n    ===")) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].kind != CUI_TEXT_VIEW_HEADING);
}
static void test_list_continuations(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state, text("12. first\nlazy continuation  \nwith hard\n\n    second paragraph\n "
                              "   wrap continues\n\noutside")) == CUI_TEXT_VIEW_OK);
    assert(f.state.block_count == 3 && f.blocks[1].list_continuation &&
           f.blocks[1].list_parent == 0 && !f.blocks[2].list_continuation);
    assert(!memcmp(f.rendered,
                   "first lazy continuation\nwith hard\nsecond paragraph wrap continues\noutside\n",
                   f.state.text_length));
    cui_text_view_layout_options o = {
        .width = 400, .font_size = 14, .line_height = 20, .paragraph_gap = 16};
    assert(cui_text_view_layout(&f.state, o, measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].bounds.h == 40 && f.blocks[1].bounds.x == 16 && f.blocks[1].bounds.y == 40 &&
           f.blocks[2].bounds.y == 76);
    char output[256];
    size_t length;
    assert(cui_text_view_select(&f.state, 0, f.blocks[1].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(
        output,
        "12. first lazy continuation  \n    with hard\n    second paragraph wrap continues"));
    assert(cui_text_view_select(&f.state, f.blocks[1].text.begin, f.blocks[1].text.end));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "12. second paragraph wrap continues"));
    strcpy(output, "untouched");
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, 3, &length) ==
           CUI_TEXT_VIEW_CAPACITY);
    assert(!strcmp(output, "untouched") && length == strlen("12. second paragraph wrap continues"));
}
static void test_html(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_HTML);
    cui_text_view_state *s = &f.state;
    assert(cui_text_view_set_text(s, text("<h2>Title</h2><p>Hello <strong>bold</strong> &amp; <a "
                                          "href='https://x.test'>link</a><br>line</"
                                          "p><script>secret()</script><table><tr><th>A</th><th>B</"
                                          "th></tr><tr><td>1</td><td>2</td></tr></table>")) ==
           CUI_TEXT_VIEW_OK);
    assert(strstr(f.rendered, "Hello bold & link\nline"));
    assert(!strstr(f.rendered, "secret"));
    assert(s->block_count == 6);
    bool link = false;
    for (size_t i = 0; i < s->span_count; ++i)
        link |= f.spans[i].link.end > f.spans[i].link.begin;
    assert(link);
    assert(cui_text_view_set_highlights(s, NULL, 0) == CUI_TEXT_VIEW_UNSUPPORTED);
    assert(!cui_text_view_range_for_source(s, (cui_text_view_range){0, 5}, NULL));
    assert(cui_text_view_layout(
               s,
               (cui_text_view_layout_options){
                   .width = 160, .font_size = 14, .line_height = 20, .paragraph_gap = 16},
               measure, NULL) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[2].table_header && f.blocks[3].table_header && !f.blocks[4].table_header);
}
static void test_table_highlight_edits_and_nested_html(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, (cui_str){0}) == CUI_TEXT_VIEW_OK);
    const char *table = "| A | B |\n| --- | --- |\n| x | y |\n| m | n |";
    assert(cui_text_view_set_text(&f.state, text(table)) == CUI_TEXT_VIEW_OK);
    cui_text_view_highlight h[6];
    for (size_t i = 0; i < 6; ++i)
        h[i] = (cui_text_view_highlight){.range = f.blocks[i].text, .background = {255, 0, 0, 100}};
    assert(cui_text_view_set_highlights(&f.state, h, 6) == CUI_TEXT_VIEW_OK);
    assert(
        cui_text_view_set_text(&f.state, text("| A | B |\n| --- | --- |\n| X | y |\n| m | n |")) ==
        CUI_TEXT_VIEW_OK);
    assert(f.state.highlight_count == 2);
    assert(f.highlights[0].range.begin == f.blocks[0].text.begin &&
           f.highlights[1].range.begin == f.blocks[1].text.begin);
    assert(cui_text_view_set_text(
               &f.state, text("intro\n\n| A | B |\n| --- | --- |\n| X | y |\n| m | n |")) ==
           CUI_TEXT_VIEW_OK);
    assert(f.state.highlight_count == 2 && f.highlights[0].range.begin == f.blocks[1].text.begin);
    setup(&f, CUI_TEXT_VIEW_HTML);
    assert(cui_text_view_set_text(
               &f.state,
               text("<strong>a<strong>b</strong>c</strong>d<SCRIPT>secret</SCRIPT ><p>safe</p>")) ==
           CUI_TEXT_VIEW_OK);
    assert(strstr(f.rendered, "abcd") && strstr(f.rendered, "safe") &&
           !strstr(f.rendered, "secret"));
    assert(f.mapping[0].flags & CUI_TEXT_VIEW_BOLD);
    assert(f.mapping[1].flags & CUI_TEXT_VIEW_BOLD);
    assert(f.mapping[2].flags & CUI_TEXT_VIEW_BOLD);
    assert(!(f.mapping[3].flags & CUI_TEXT_VIEW_BOLD));
}
static void test_bounded_parser(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    cui_text_view_state invalid;
    assert(!cui_text_view_init(&invalid, f.state.workspace, (cui_text_view_format)-1));
    unsigned seed = 123;
    char input[257];
    const char alphabet[] = "abc _*~`[]()<>!|#&;\\\n0123";
    for (unsigned k = 0; k < 300; ++k) {
        for (size_t i = 0; i < 256; ++i) {
            seed = seed * 1664525u + 1013904223u;
            input[i] = alphabet[seed % (sizeof alphabet - 1)];
        }
        input[256] = 0;
        cui_text_view_error e = cui_text_view_set_text(&f.state, text(input));
        assert(e == CUI_TEXT_VIEW_OK || e == CUI_TEXT_VIEW_CAPACITY || e == CUI_TEXT_VIEW_INVALID);
        assert(f.state.text_length < sizeof f.rendered && f.state.span_count <= 512 &&
               f.state.block_count <= 256);
    }
}
#ifndef CUI_TEXT_VIEW_BASE_ONLY
static cui_draw_list frame(cui_context *ui, fixture *f, cui_text_view_options o) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_text_view(ui, 77, &theme, &f->state, o));
    cui_draw_list d = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return d;
}
typedef struct {
    fixture *fixture;
    cui_context *ui;
    unsigned reveals, links, opens;
    cui_rect expected;
    size_t index;
    char uri[64];
    bool omit;
} callback_contract;
static void contract_reveal(cui_rect r, void *user) {
    callback_contract *c = user;
    assert(c->fixture->state.reveal_pending); /* Cleared only after callback. */
    assert(cui_frame_is_submitting(c->ui));
    assert(fabsf(r.x - c->expected.x) < .01f && fabsf(r.y - c->expected.y) < .01f);
    assert(r.w == c->expected.w && r.h == c->expected.h);
    ++c->reveals;
}
static void contract_link(cui_str uri, const cui_event *event, void *user) {
    callback_contract *c = user;
    size_t n;
    const cui_event *events = cui_frame_events(c->ui, &n);
    c->index = SIZE_MAX;
    for (size_t i = 0; i < n; ++i)
        if (events + i == event)
            c->index = i;
    assert(c->index < n && !cui_event_consumed(c->ui, c->index));
    assert(uri.length < sizeof c->uri);
    memcpy(c->uri, uri.data, uri.length);
    c->uri[uri.length] = 0;
    ++c->links;
    c->omit = true; /* Apply omission only after outer return/frame consumption. */
}
static bool contract_open(cui_str uri, void *user) {
    callback_contract *c = user;
    assert(uri.length == strlen("https://x.test?a=1&b=2"));
    ++c->opens;
    return false;
}
static void test_callback_contracts(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("first\n\nsecond\n\nlast")) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    callback_contract c = {.fixture = &f, .ui = ui};
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.height = 20;
    o.scrollable = false;
    o.on_reveal = contract_reveal;
    o.reveal_user = &c;
    frame(ui, &f, o);
    cui_text_view_glyph last = f.glyphs[f.state.glyph_count - 1];
    c.expected = last.bounds;
    c.expected.x += f.state.viewport.x;
    c.expected.y += f.state.viewport.y;
    cui_text_view_range range = {last.text.begin, last.text.end};
    assert(cui_text_view_reveal(&f.state, range) == CUI_TEXT_VIEW_OK);
    assert(!c.reveals && f.state.reveal_pending);
    frame(ui, &f, o);
    assert(c.reveals == 1 && !f.state.reveal_pending);
    frame(ui, &f, o);
    assert(c.reveals == 1);
    /* Disabled is not cancellation of an explicit programmatic reveal request. */
    o.disabled = true;
    assert(cui_text_view_reveal(&f.state, range) == CUI_TEXT_VIEW_OK);
    frame(ui, &f, o);
    assert(c.reveals == 2 && !f.state.reveal_pending);
    o.disabled = false;
    o.scrollable = true;
    assert(cui_text_view_reveal(&f.state, range) == CUI_TEXT_VIEW_OK);
    frame(ui, &f, o);
    assert(c.reveals == 2 && !f.state.reveal_pending && f.state.scroll.y > 0);
    /* Parent scopes do not turn this programmatic host request into input. */
    o.scrollable = false;
    for (unsigned passive = 0; passive < 2; ++passive) {
        assert(cui_text_view_reveal(&f.state, range) == CUI_TEXT_VIEW_OK);
        assert(cui_begin_frame(ui, 400, 300, .016f));
        cui_begin_box(ui, 999, (cui_box){.inert = passive == 0, .layout_only = passive == 1});
        cui_theme theme = cui_theme_light();
        assert(cui_text_view(ui, 77, &theme, &f.state, o));
        cui_end_box(ui);
        cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && !f.state.reveal_pending);
    }
    assert(c.reveals == 4);
    assert(cui_text_view_set_text(&f.state, text("[site](https://x.test?a=1&b=2)")) ==
           CUI_TEXT_VIEW_OK);
    o.on_link = contract_link;
    o.open_url = contract_open;
    o.link_user = &c;
    frame(ui, &f, o);
    float x = f.state.viewport.x + f.glyphs[0].bounds.x + 2;
    float y = f.state.viewport.y + f.glyphs[0].bounds.y + 2;
    for (unsigned route = 0; route < 2; ++route) {
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                               .pointer_button = CUI_POINTER_PRIMARY,
                                               .x = x,
                                               .y = y}));
        frame(ui, &f, o);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                               .pointer_button = CUI_POINTER_PRIMARY,
                                               .x = x,
                                               .y = y}));
        frame(ui, &f, o);
        assert(cui_event_consumed(ui, 0));
        if (!route) {
            assert(c.links == 1 && !c.opens && c.omit && c.index == 0);
            assert(!strcmp(c.uri, "https://x.test?a=1&b=2"));
        } else
            assert(c.opens == 1 && c.links == 1); /* false still consumes */
        o.on_link = NULL;
    }
    assert(cui_text_view_set_text(&f.state, text("replacement document")) == CUI_TEXT_VIEW_OK);
    frame(ui, &f, o);
    assert(!strcmp(c.uri, "https://x.test?a=1&b=2"));
    assert(c.omit && cui_begin_frame(ui, 400, 300, .016f));
    cui_end_frame(ui); /* Deferred omission; no callback destroys active resources. */
    assert(cui_last_error(ui) == CUI_OK && c.links == 1 && c.opens == 1);
    cui_destroy(ui);
}
typedef struct {
    cui_context *ui;
    const callback_contract *legacy;
    unsigned count;
    cui_text_view_link_event events[8];
    char uris[8][64];
} link_observations;
static void observe_link(const cui_text_view_link_event *event, void *user) {
    link_observations *seen = user;
    unsigned at = seen->count++;
    assert(at < sizeof seen->events / sizeof *seen->events);
    assert(event->metadata.kind == CUI_COMPONENT_EVENT_ACTIVATE && event->metadata.target == 77);
    assert(event->metadata.frame_sequence == cui_frame_sequence(seen->ui));
    assert((event->metadata.flags & (CUI_COMPONENT_EVENT_HAS_FRAME | CUI_COMPONENT_EVENT_HAS_INDEX |
                                     CUI_COMPONENT_EVENT_HAS_SOURCE)) ==
           (CUI_COMPONENT_EVENT_HAS_FRAME | CUI_COMPONENT_EVENT_HAS_INDEX |
            CUI_COMPONENT_EVENT_HAS_SOURCE));
    if (seen->legacy) {
        assert(seen->legacy->links == at + 1 && seen->legacy->index == event->metadata.event_index);
        assert(cui_event_consumed(seen->ui, event->metadata.event_index));
    } else {
        assert(!cui_event_consumed(seen->ui, event->metadata.event_index));
    }
    seen->events[at] = *event;
    assert(cui_component_event_copy_utf8(event->uri, CUI_TEXT_VIEW_BYTE_LIMIT - 1, seen->uris[at],
                                         sizeof seen->uris[at],
                                         &seen->events[at].uri) == CUI_COMPONENT_EVENT_COPY_OK);
}
static void link_frame(fixture *f, cui_text_view_options o, link_observations *seen,
                       cui_box parent) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(seen->ui, 400, 300, .016f));
    cui_begin_box(seen->ui, 999, parent);
    assert(cui_text_view_with_link_events(seen->ui, 77, &theme, &f->state, o,
                                          (cui_text_view_link_handler){observe_link, seen}));
    cui_end_box(seen->ui);
    cui_end_frame(seen->ui);
    assert(cui_last_error(seen->ui) == CUI_OK);
}
static void link_pointer(cui_context *ui, cui_rect bounds, cui_event_type type,
                         cui_pointer_button button) {
    assert(cui_queue_event(ui, (cui_event){.type = type,
                                           .x = bounds.x + 2,
                                           .y = bounds.y + 2,
                                           .pointer_button = button,
                                           .pointer_id = 12,
                                           .pointer_device = 9,
                                           .click_count = 1}));
}
static void test_link_events(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *document = "[First](https://x.test?a=1&amp;b=2) [Second](https://y.test)";
    assert(cui_text_view_set_text(&f.state, text(document)) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    callback_contract legacy = {.fixture = &f, .ui = ui};
    link_observations seen = {.ui = ui, .legacy = &legacy};
    cui_text_view_options o = cui_text_view_default();
    o.width = 230;
    o.on_link = contract_link;
    o.link_user = &legacy;
    const cui_box active = {0};
    link_frame(&f, o, &seen, active);

    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    cui_id links[2] = {0};
    size_t n = 0;
    for (size_t i = 0; i < count; ++i)
        if (semantics[i].role == CUI_ROLE_LINK) {
            assert(n < 2);
            links[n++] = semantics[i].id;
        }
    assert(n == 2);
    cui_rect first = cui_bounds(ui, links[0]), second = cui_bounds(ui, links[1]);
    link_pointer(ui, first, CUI_EVENT_POINTER_DOWN, CUI_POINTER_PRIMARY);
    link_pointer(ui, first, CUI_EVENT_POINTER_UP, CUI_POINTER_PRIMARY);
    link_frame(&f, o, &seen, active);
    assert(seen.count == 1 && legacy.links == 1);
    cui_text_view_link_event primary = seen.events[0];
    assert(primary.link == links[0] && primary.metadata.activation.target == links[0]);
    assert(primary.metadata.source == CUI_COMPONENT_EVENT_SOURCE_POINTER && !primary.secondary);
    assert(primary.metadata.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
    assert(primary.metadata.activation.has_press && primary.metadata.activation.has_release);
    assert(primary.metadata.activation.release.device == 9 &&
           primary.metadata.activation.release.click_count == 1);
    assert(primary.source_uri.begin == 8 &&
           !memcmp(document + primary.source_uri.begin, "https://", 8));

    cui_focus(ui, links[0]);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    assert(cui_queue_accessibility_action(ui, links[0], CUI_ACCESSIBILITY_ACTIVATE));
    assert(cui_queue_accessibility_action(ui, links[0], CUI_ACCESSIBILITY_ACTIVATE));
    link_frame(&f, o, &seen, active);
    assert(seen.count == 4 && legacy.links == 4);
    assert(seen.events[1].metadata.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    assert(seen.events[1].metadata.activation.key == CUI_KEY_ENTER);
    for (unsigned i = 2; i < 4; ++i) {
        assert(seen.events[i].metadata.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
        assert(seen.events[i].metadata.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION);
        assert(seen.events[i].metadata.activation.event_type == CUI_EVENT_ACCESSIBILITY_ACTION);
        assert(seen.events[i].metadata.event_index == i - 1);
    }

    o.on_link = NULL;
    seen.legacy = NULL;
    assert(cui_queue_accessibility_action(ui, links[0], CUI_ACCESSIBILITY_ACTIVATE));
    link_frame(&f, o, &seen, active);
    assert(seen.count == 5 && !cui_event_consumed(ui, 0));
    link_frame(&f, o, &seen, active);
    assert(seen.count == 5);

    /* Earlier press is displaced even when the newly pressed link paints later. */
    link_pointer(ui, first, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY);
    link_frame(&f, o, &seen, active);
    assert(f.state.secondary_link == links[0]);
    link_pointer(ui, second, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY);
    link_pointer(ui, first, CUI_EVENT_POINTER_UP, CUI_POINTER_SECONDARY);
    link_pointer(ui, second, CUI_EVENT_POINTER_UP, CUI_POINTER_SECONDARY);
    link_frame(&f, o, &seen, active);
    assert(seen.count == 5 && !f.state.secondary_link);
    link_pointer(ui, second, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY);
    link_pointer(ui, second, CUI_EVENT_POINTER_UP, CUI_POINTER_SECONDARY);
    link_frame(&f, o, &seen, active);
    assert(seen.count == 6 && !cui_event_consumed(ui, 1));
    const cui_text_view_link_event secondary = seen.events[5];
    assert(secondary.link == links[1] && secondary.secondary);
    assert(secondary.metadata.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    assert(!(secondary.metadata.flags & CUI_COMPONENT_EVENT_HAS_ACTIVATION));
    assert(secondary.secondary_release.button == CUI_POINTER_SECONDARY &&
           secondary.secondary_release.x == second.x + 2 &&
           secondary.secondary_release.device == 9 && secondary.secondary_release.contact == 12);

    for (unsigned off = 0; off < 6; ++off) {
        link_pointer(ui, first, CUI_EVENT_POINTER_DOWN, CUI_POINTER_SECONDARY);
        link_frame(&f, o, &seen, active);
        assert(f.state.secondary_link == links[0]);
        if (off == 0) {
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_CANCEL}));
        } else if (off == 1) {
            assert(cui_begin_frame(ui, 400, 300, .016f));
            cui_end_frame(ui);
        } else if (off == 2) {
            assert(cui_text_view_set_text(&f.state, text("[First](https://z.test) [Second](x)")) ==
                   CUI_TEXT_VIEW_OK);
            assert(!f.state.secondary_link);
            assert(cui_text_view_set_text(&f.state, text(document)) == CUI_TEXT_VIEW_OK);
        } else {
            o.disabled = off == 3;
            link_frame(&f, o, &seen, (cui_box){.inert = off == 4, .layout_only = off == 5});
            o.disabled = false;
            assert(!f.state.secondary_link);
        }
        link_frame(&f, o, &seen, active);
        link_pointer(ui, first, CUI_EVENT_POINTER_UP, CUI_POINTER_SECONDARY);
        link_frame(&f, o, &seen, active);
        assert(seen.count == 6 && !f.state.secondary_link);
    }
    assert(cui_text_view_select(&f.state, 0, 5));
    cui_event touch = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = first.x + 2,
                       .y = first.y + 2,
                       .pointer_type = CUI_POINTER_TOUCH,
                       .pointer_id = 21};
    assert(cui_queue_event(ui, touch));
    link_frame(&f, o, &seen, active);
    assert(f.state.anchor == 0 && f.state.cursor == 5 && seen.count == 6);
    touch.type = CUI_EVENT_POINTER_UP;
    touch.x += 12; /* A release outside the tap radius, even without an intervening move. */
    assert(cui_queue_event(ui, touch));
    link_frame(&f, o, &seen, active);
    assert(f.state.anchor == 0 && f.state.cursor == 5 && seen.count == 6);
    touch.type = CUI_EVENT_POINTER_DOWN;
    touch.x = first.x + 2;
    assert(cui_queue_event(ui, touch));
    touch.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, touch));
    link_frame(&f, o, &seen, active);
    assert(f.state.anchor == f.state.cursor && seen.count == 7);
    assert(seen.events[6].link == links[0] && seen.events[6].metadata.activation.has_press &&
           seen.events[6].metadata.activation.release.type == CUI_POINTER_TOUCH);

    assert(cui_text_view_set_text(&f.state, text("Removed")) == CUI_TEXT_VIEW_OK);
    cui_destroy(ui);
    assert(!strcmp(primary.uri.data, "https://x.test?a=1&b=2"));
    assert(!strcmp(secondary.uri.data, "https://y.test"));
}
static void test_styled_stream_motion(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_PLAIN);
    cui_context *ui = cui_create((cui_config){0});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 300;
    o.stream_fade = true;
    o.custom_motion = true;
    o.motion =
        (cui_text_view_motion){.duration = 1, .stagger = .2f, .easing = CUI_TEXT_VIEW_FADE_LINEAR};
    o.custom_style = true;
    o.style = cui_text_view_style_default();
    o.style.foreground = (cui_color){10, 20, 30, 200};
    frame(ui, &f, o); /* Installs motion before the streamed update. */
    f.state.time = 2;
    assert(cui_text_view_set_text(&f.state, text("one two")) == CUI_TEXT_VIEW_OK);
    f.state.time = 2.5f;
    cui_draw_list draw = frame(ui, &f, o);
    bool first = false, second = false;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *c = &draw.commands[i];
        if (c->type == CUI_DRAW_TEXT && c->color.r == 10) {
            if (c->text.length == 4 && !memcmp(c->text.data, "one ", 4)) {
                assert(c->color.a == 100);
                first = true;
            }
            if (c->text.length == 3 && !memcmp(c->text.data, "two", 3)) {
                assert(c->color.a >= 59 && c->color.a <= 60);
                second = true;
            }
        }
    }
    assert(first && second);
    float duration = f.state.fade_duration;
    o.motion.duration = NAN;
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_theme theme = cui_theme_light();
    assert(!cui_text_view(ui, 77, &theme, &f.state, o));
    assert(f.state.fade_duration == duration);
    cui_end_frame(ui);
    cui_destroy(ui);
}
static unsigned clicks;
static cui_pointer_button clicked_button;
static void link_clicked(cui_str url, const cui_event *e, void *u) {
    assert(u == &clicks);
    assert(url.length == strlen("https://x.test") &&
           !memcmp(url.data, "https://x.test", url.length));
    ++clicks;
    clicked_button = e->pointer_button;
}
static bool image_loaded(cui_str uri, cui_bitmap *out, void *u) {
    static const unsigned char pixels[] = {255, 0, 0, 255, 0, 255, 0, 255};
    (void)u;
    assert(uri.length == 5 && !memcmp(uri.data, "asset", 5));
    *out = (cui_bitmap){.pixels = pixels, .width = 2, .height = 1, .stride = 8, .revision = 1};
    return true;
}
static bool image_metrics(void *user, float size, cui_text_style style, cui_font_metrics *out) {
    assert(size == 14 && style.weight == CUI_TEXT_WEIGHT_NORMAL);
    *out = *(cui_font_metrics *)user;
    return true;
}
static void test_inline_image_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("a![alt](asset)**b**")) == CUI_TEXT_VIEW_OK);
    cui_font_metrics metrics = {8, 2, 10};
    cui_context *ui = cui_create(
        (cui_config){.max_elements = 512, .font_metrics = image_metrics, .measure_user = &metrics});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = image_loaded;
    cui_draw_list d = frame(ui, &f, o);
    bool bitmap = false, before = false, after = false;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *c = &d.commands[i];
        if (c->type == CUI_DRAW_IMAGE) {
            bitmap = true;
            assert(c->bounds.w == 30 && c->bounds.h == 15 &&
                   c->bounds.y == f.state.viewport.y + 2.5f);
        }
        if (c->type == CUI_DRAW_TEXT && c->text.length == 1) {
            before |= c->text.data[0] == 'a';
            after |= c->text.data[0] == 'b' && c->text_style.weight == CUI_TEXT_WEIGHT_BOLD;
        }
    }
    assert(bitmap && before && after && f.glyphs[0].bounds.y == f.glyphs[2].bounds.y);
    frame(ui, &f, o);
    float x = f.state.viewport.x + f.glyphs[1].bounds.x;
    float y = f.state.viewport.y + f.glyphs[1].bounds.y + 5;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + 1,
                                           .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x + 29, .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + 29,
                                           .y = y}));
    frame(ui, &f, o);
    char selected[64];
    size_t copied;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, selected,
                                        sizeof selected, &copied) == CUI_TEXT_VIEW_OK &&
           copied == 0 && !selected[0]);
    o.width = 32;
    frame(ui, &f, o);
    assert(f.spans[1].image_bounds.y == 22.5f && f.glyphs[2].bounds.y == 40);
    o.image = NULL;
    d = frame(ui, &f, o);
    for (size_t i = 0; i < d.count; ++i)
        assert(d.commands[i].type != CUI_DRAW_IMAGE);
    assert(!f.spans[1].image_ready && f.spans[1].image_bounds.w == 15 &&
           f.glyphs[0].bounds.y == f.glyphs[2].bounds.y && !strcmp(f.rendered, "a b\n"));
    cui_destroy(ui);
}
static void test_reverse_inline_image_selection(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source = "a![alt](asset)b";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = image_loaded;
    frame(ui, &f, o);
    float right = f.state.viewport.x + f.glyphs[2].bounds.x + f.glyphs[2].bounds.w,
          left = f.state.viewport.x + f.glyphs[0].bounds.x,
          y = f.state.viewport.y + f.glyphs[0].bounds.y + 5;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = right,
                                           .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = left, .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = left,
                                           .y = y}));
    frame(ui, &f, o);
    assert(!f.state.selecting && f.state.anchor == 3 && f.state.cursor == 0);
    char copy[64];
    size_t length;
    assert(cui_text_view_copy_document_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, copy,
                                                 sizeof copy, &length) == CUI_TEXT_VIEW_OK &&
           !strcmp(copy, "ab\n"));
    assert(cui_text_view_copy_document_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, copy,
                                                 sizeof copy, &length) == CUI_TEXT_VIEW_OK &&
           !strcmp(copy, source));
    frame(ui, &f, o);
    assert(!f.state.selecting && f.state.anchor == 3 && f.state.cursor == 0);
    cui_destroy(ui);
}
static unsigned standalone_image_calls;
static bool standalone_image_loaded(cui_str uri, cui_bitmap *out, void *user) {
    ++standalone_image_calls;
    return image_loaded(uri, out, user);
}
static void test_standalone_markdown_object(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *source = "![alt](asset)\n\nnext";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].kind == CUI_TEXT_VIEW_PARAGRAPH && f.blocks[0].text.end == 1);
    cui_font_metrics metrics = {8, 2, 10};
    cui_context *ui = cui_create(
        (cui_config){.max_elements = 512, .font_metrics = image_metrics, .measure_user = &metrics});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = standalone_image_loaded;
    cui_draw_list d = frame(ui, &f, o);
    unsigned count = 0;
    for (size_t i = 0; i < d.count; ++i)
        if (d.commands[i].type == CUI_DRAW_IMAGE) {
            ++count;
            assert(d.commands[i].bounds.w == 30 && d.commands[i].bounds.h == 15 &&
                   d.commands[i].bounds.y == 2.5f);
        }
    assert(count == 1 && standalone_image_calls == 1 && f.blocks[1].bounds.y == 36);
    assert(cui_text_view_select(&f.state, 0, 1));
    cui_text_view_range selected;
    assert(cui_text_view_selected_source_range(&f.state, &selected) && selected.begin == 0 &&
           selected.end == 13);
    char output[64];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK &&
           !strcmp(output, "![alt](asset)"));
    o.image = NULL;
    d = frame(ui, &f, o);
    for (size_t i = 0; i < d.count; ++i)
        assert(d.commands[i].type != CUI_DRAW_IMAGE);
    assert(f.spans[0].image_bounds.w == 15 && f.blocks[1].bounds.y == 36);
    cui_destroy(ui);
}
static unsigned image_link_clicks;
static void image_link_clicked(cui_str uri, const cui_event *event, void *user) {
    (void)user;
    assert(uri.length == strlen("https://x.test") &&
           !memcmp(uri.data, "https://x.test", uri.length));
    assert(event->pointer_button == CUI_POINTER_PRIMARY);
    ++image_link_clicks;
}
static void test_linked_image_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state,
                                  text("[![alt](asset \"title)\")](https://x.test) after")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = image_loaded;
    o.on_link = image_link_clicked;
    frame(ui, &f, o);
    cui_draw_list draw = frame(ui, &f, o);
    for (size_t i = 0; i < draw.count; ++i)
        assert(draw.commands[i].type != CUI_DRAW_RECT || draw.commands[i].bounds.h != 1);
    bool label = false;
    const cui_semantic *nodes;
    size_t count;
    nodes = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].role == CUI_ROLE_LINK)
            label |= nodes[i].name.length == 3 && !memcmp(nodes[i].name.data, "alt", 3);
    assert(label);
    float x = f.state.viewport.x + f.glyphs[0].bounds.x + 5;
    float y = f.state.viewport.y + f.glyphs[0].bounds.y + 5;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(image_link_clicks == 1);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x + 10, .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + 10,
                                           .y = y}));
    frame(ui, &f, o);
    assert(image_link_clicks == 1 && !f.state.selecting && f.state.anchor == f.state.cursor);
    char copy[64];
    size_t length;
    assert(cui_text_view_copy_document_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, copy,
                                                 sizeof copy, &length) == CUI_TEXT_VIEW_OK &&
           length == 0);
    cui_destroy(ui);
}
static void test_mixed_image_link(cui_text_view_format format) {
    static fixture f;
    setup(&f, format);
    const char *source =
        format == CUI_TEXT_VIEW_MARKDOWN
            ? "[Read <img src='asset' alt='diagram' width='36' height='44'> "
              "*guide*](https://x.test)"
            : "<p><a href='https://x.test'>Read <img src='asset' alt='diagram' width='36' "
              "height='44'> <em>guide</em></a></p>";
    assert(cui_text_view_set_text(&f.state, text(source)) == CUI_TEXT_VIEW_OK);
    cui_font_metrics metrics = {8, 2, 10};
    cui_context *ui = cui_create(
        (cui_config){.max_elements = 512, .font_metrics = image_metrics, .measure_user = &metrics});
    assert(ui);
    link_observations links = {.ui = ui};
    cui_text_view_options o = cui_text_view_default();
    o.width = 260;
    o.image = image_loaded;
    link_frame(&f, o, &links, (cui_box){0});

    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    cui_id anchor = 0;
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].role != CUI_ROLE_LINK)
            continue;
        assert(!anchor);
        anchor = nodes[i].id;
        assert(nodes[i].name.length == strlen("Read diagram guide") &&
               !memcmp(nodes[i].name.data, "Read diagram guide", nodes[i].name.length));
    }
    assert(anchor);
    cui_rect image = {0};
    for (size_t i = 0; i < f.state.span_count; ++i)
        if (f.spans[i].flags & CUI_TEXT_VIEW_INLINE_IMAGE)
            image = f.spans[i].image_bounds;
    const cui_rect caption = f.glyphs[0].bounds, region = cui_bounds(ui, anchor);
    assert(image.w == 36 && image.h == 44 && caption.y > image.y);
    assert(region.y == image.y + f.state.viewport.y && region.h >= image.h);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    link_frame(&f, o, &links, (cui_box){0});
    assert(cui_focused(ui) == anchor);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ENTER}));
    assert(cui_queue_accessibility_action(ui, anchor, CUI_ACCESSIBILITY_ACTIVATE));
    const cui_rect positions[] = {caption, image};
    for (size_t i = 0; i < sizeof positions / sizeof *positions; ++i) {
        cui_rect hit = positions[i];
        hit.x += f.state.viewport.x;
        hit.y += f.state.viewport.y;
        link_pointer(ui, hit, CUI_EVENT_POINTER_DOWN, CUI_POINTER_PRIMARY);
        link_pointer(ui, hit, CUI_EVENT_POINTER_UP, CUI_POINTER_PRIMARY);
    }
    link_frame(&f, o, &links, (cui_box){0});
    assert(links.count == 4);
    assert(links.events[0].metadata.source == CUI_COMPONENT_EVENT_SOURCE_KEYBOARD);
    assert(links.events[1].metadata.source == CUI_COMPONENT_EVENT_SOURCE_ACCESSIBILITY);
    for (size_t i = 0; i < links.count; ++i) {
        assert(links.events[i].link == anchor && !strcmp(links.uris[i], "https://x.test"));
        if (i >= 2)
            assert(links.events[i].metadata.source == CUI_COMPONENT_EVENT_SOURCE_POINTER);
    }

    o.width = 58;
    link_frame(&f, o, &links, (cui_box){0});
    nodes = cui_semantics(ui, &count);
    size_t regions = 0;
    float last_y = -1;
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].role == CUI_ROLE_LINK) {
            const float y = cui_bounds(ui, nodes[i].id).y;
            assert(y > last_y);
            last_y = y;
            ++regions;
        }
    assert(regions >= 2 && links.count == 4 && cui_focused(ui) == anchor);

    /* The viewport ends above the text while the top of the image is visible. */
    const cui_scrollbar_style scrollbar = {.visibility = CUI_SCROLLBAR_HIDDEN};
    o.width = 260;
    o.height = 10;
    o.scrollable = true;
    o.scrollbar_style = &scrollbar;
    link_frame(&f, o, &links, (cui_box){0});
    assert(f.glyphs[0].bounds.y >= o.height && cui_focused(ui) == anchor);
    nodes = cui_semantics(ui, &count);
    regions = 0;
    for (size_t i = 0; i < count; ++i)
        if (nodes[i].role == CUI_ROLE_LINK) {
            assert(nodes[i].id == anchor && nodes[i].name.length == strlen("Read diagram guide"));
            ++regions;
        }
    assert(regions == 1);
    cui_destroy(ui);
}
static void test_markdown_html_image_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("Hi\n[<img src='asset' alt='image' width='20' "
                                                 "height='40'>](https://x.test) after")) ==
           CUI_TEXT_VIEW_OK);
    cui_font_metrics metrics = {8, 2, 10};
    cui_context *ui = cui_create(
        (cui_config){.max_elements = 512, .font_metrics = image_metrics, .measure_user = &metrics});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = image_loaded;
    o.on_link = image_link_clicked;
    cui_draw_list draw = frame(ui, &f, o);
    bool bitmap = false;
    for (size_t i = 0; i < draw.count; ++i)
        if (draw.commands[i].type == CUI_DRAW_IMAGE)
            bitmap = draw.commands[i].bounds.w == 20 && draw.commands[i].bounds.h == 40;
    assert(bitmap && f.state.block_count == 1);
    size_t image = 0;
    while (image < f.state.glyph_count && !(f.glyphs[image].flags & CUI_TEXT_VIEW_INLINE_IMAGE))
        ++image;
    assert(image < f.state.glyph_count);
    frame(ui, &f, o);
    float x = f.state.viewport.x + f.glyphs[image].bounds.x + 5;
    float y = f.state.viewport.y + f.glyphs[image].bounds.y + 5;
    unsigned before = image_link_clicks;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(image_link_clicks == before + 1);
    cui_destroy(ui);
}
static void test_html_inline_image_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_HTML);
    assert(
        cui_text_view_set_text(
            &f.state,
            text("<p>a<a href='https://x.test'><img src='asset' alt='image'></a><em>b</em></p>")) ==
        CUI_TEXT_VIEW_OK);
    cui_font_metrics metrics = {8, 2, 10};
    cui_context *ui = cui_create(
        (cui_config){.max_elements = 512, .font_metrics = image_metrics, .measure_user = &metrics});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = image_loaded;
    o.on_link = image_link_clicked;
    cui_draw_list d = frame(ui, &f, o);
    bool bitmap = false, italic = false;
    for (size_t i = 0; i < d.count; ++i) {
        if (d.commands[i].type == CUI_DRAW_IMAGE)
            bitmap = d.commands[i].bounds.h == 15 && d.commands[i].bounds.y == 2.5f;
        if (d.commands[i].type == CUI_DRAW_TEXT && d.commands[i].text.length == 1 &&
            d.commands[i].text.data[0] == 'b')
            italic = d.commands[i].text_style.italic;
    }
    assert(bitmap && italic && f.state.block_count == 1);
    frame(ui, &f, o);
    float x = f.state.viewport.x + f.glyphs[1].bounds.x + 5;
    float y = f.state.viewport.y + f.glyphs[1].bounds.y + 5;
    unsigned before = image_link_clicks;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(image_link_clicks == before + 1);
    cui_destroy(ui);
}
static void test_html_sized_image_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_HTML);
    assert(cui_text_view_set_text(
               &f.state, text("<p>a<img src='asset' width='20' height='40'>b<br>next</p>")) ==
           CUI_TEXT_VIEW_OK);
    cui_font_metrics metrics = {8, 2, 10};
    cui_context *ui = cui_create(
        (cui_config){.max_elements = 512, .font_metrics = image_metrics, .measure_user = &metrics});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = image_loaded;
    cui_draw_list d = frame(ui, &f, o);
    bool bitmap = false, next = false;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *c = &d.commands[i];
        if (c->type == CUI_DRAW_IMAGE)
            bitmap = c->bounds.w == 20 && c->bounds.h == 40 && c->bounds.y == 0;
        if (c->type == CUI_DRAW_TEXT && c->text.length == 4 && !memcmp(c->text.data, "next", 4))
            next = c->bounds.y >= 40 && c->bounds.y < 42;
    }
    assert(bitmap && next);
    assert(cui_text_view_set_text(&f.state, text("<img src='asset' width='20' height='40'>next")) ==
           CUI_TEXT_VIEW_OK);
    d = frame(ui, &f, o);
    bitmap = false;
    for (size_t i = 0; i < d.count; ++i)
        if (d.commands[i].type == CUI_DRAW_IMAGE)
            bitmap = d.commands[i].bounds.w == 20 && d.commands[i].bounds.h == 40;
    assert(bitmap && f.blocks[1].bounds.y == 56);
    assert(
        cui_text_view_set_text(&f.state, text("<p>a<img src='asset' width='0' height='0'>b</p>")) ==
        CUI_TEXT_VIEW_OK);
    d = frame(ui, &f, o);
    for (size_t i = 0; i < d.count; ++i)
        assert(d.commands[i].type != CUI_DRAW_IMAGE);
    assert(f.spans[1].image_bounds.w == 0 && f.spans[1].image_bounds.h == 0);
    cui_destroy(ui);
}
static unsigned heading_metric_calls;
static bool heading_image_metrics(void *user, float size, cui_text_style style,
                                  cui_font_metrics *out) {
    (void)user;
    assert(size == 21 && style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
    ++heading_metric_calls;
    *out = (cui_font_metrics){17, 4, 21};
    return true;
}
static bool invalid_image_loaded(cui_str uri, cui_bitmap *out, void *user) {
    assert(image_loaded(uri, out, user));
    out->stride = 0;
    return true;
}
static void test_inline_image_heading_metrics(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("## a![alt](asset)b")) == CUI_TEXT_VIEW_OK);
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .font_metrics = heading_image_metrics});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = image_loaded;
    cui_draw_list d = frame(ui, &f, o);
    bool bitmap = false;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *c = &d.commands[i];
        if (c->type == CUI_DRAW_IMAGE) {
            bitmap = true;
            assert(c->bounds.h == 22.5f && c->bounds.w == 45 &&
                   c->bounds.y == f.state.viewport.y + 3.75f);
        }
    }
    assert(bitmap && heading_metric_calls > 0);
    o.image = invalid_image_loaded;
    d = frame(ui, &f, o);
    assert(!f.spans[1].image_ready && f.spans[1].image_bounds.w == 22.5f);
    for (size_t i = 0; i < d.count; ++i)
        assert(d.commands[i].type != CUI_DRAW_IMAGE);
    cui_destroy(ui);
}
static void test_image_metric_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_HTML);
    assert(cui_text_view_set_text(&f.state, text("<img src='asset' alt='alt'>next")) ==
           CUI_TEXT_VIEW_OK);
    cui_font_metrics metrics = {8, 2, 10};
    cui_context *ui = cui_create(
        (cui_config){.max_elements = 512, .font_metrics = image_metrics, .measure_user = &metrics});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = image_loaded;
    cui_draw_list d = frame(ui, &f, o);
    bool image = false;
    for (size_t i = 0; i < d.count; ++i) {
        if (d.commands[i].type == CUI_DRAW_IMAGE) {
            image = true;
            assert(d.commands[i].bounds.y == f.state.viewport.y + 2.5f &&
                   d.commands[i].bounds.h == 15);
        }
    }
    assert(image && f.blocks[0].bounds.y == 0 && f.blocks[1].bounds.y == 36);
    metrics.ascent = NAN;
    d = frame(ui, &f, o);
    for (size_t i = 0; i < d.count; ++i)
        if (d.commands[i].type == CUI_DRAW_IMAGE)
            assert(d.commands[i].bounds.y == f.state.viewport.y);
    cui_destroy(ui);
}
static void test_links_and_images(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("[site](https://x.test)\n\n![alt](asset)")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.image = image_loaded;
    o.on_link = link_clicked;
    o.link_user = &clicks;
    cui_draw_list d = frame(ui, &f, o);
    bool bitmap = false;
    for (size_t i = 0; i < d.count; ++i)
        bitmap |= d.commands[i].type == CUI_DRAW_IMAGE;
    assert(bitmap);
    frame(ui, &f, o);
    float x = f.state.viewport.x + f.glyphs[0].bounds.x + 2;
    float y = f.state.viewport.y + f.glyphs[0].bounds.y + 2;
    for (unsigned button = 0; button < 2; ++button) {
        cui_pointer_button b = button ? CUI_POINTER_SECONDARY : CUI_POINTER_PRIMARY;
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                               .pointer_button = b,
                                               .x = x,
                                               .y = y,
                                               .modifiers = CUI_MOD_CTRL}));
        frame(ui, &f, o);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                               .pointer_button = b,
                                               .x = x,
                                               .y = y,
                                               .modifiers = CUI_MOD_CTRL}));
        frame(ui, &f, o);
        assert(clicks == button + 1 && clicked_button == b);
    }
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x + 20, .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + 20,
                                           .y = y}));
    frame(ui, &f, o);
    assert(clicks == 2 && !f.state.selecting);
    cui_destroy(ui);
}
static void test_theme_scroll_and_reveal(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state,
               text("first paragraph\n\nsecond paragraph\n\nthird paragraph\n\nlast paragraph")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    cui_text_view_options o = cui_text_view_default();
    o.width = 100;
    o.height = 40;
    o.scrollable = true;
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t n = 0; n < 4; ++n) {
        cui_text_view_style mapped = cui_text_view_style_from_theme(&themes[n]);
        assert(!memcmp(&mapped.link, &themes[n].primary, sizeof(cui_color)));
        assert(!memcmp(&mapped.table_background, &themes[n].surface, sizeof(cui_color)));
        assert(cui_begin_frame(ui, 400, 300, .016f));
        assert(cui_text_view(ui, 77, &themes[n], &f.state, o));
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && f.state.height > 40);
    }
    assert(cui_text_view_reveal(
               &f.state, (cui_text_view_range){f.state.text_length - 3, f.state.text_length - 1}) ==
           CUI_TEXT_VIEW_OK);
    frame(ui, &f, o);
    assert(f.state.scroll.y > 0 && !f.state.reveal_pending);
    float old = f.state.scroll.y;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = f.state.viewport.x + 10,
                                           .y = f.state.viewport.y + 10,
                                           .dy = 1,
                                           .scroll_precise = true}));
    frame(ui, &f, o);
    assert(f.state.scroll.y < old);
    o.disabled = true;
    frame(ui, &f, o);
    assert(!f.state.selecting);
    cui_destroy(ui);
}
static void test_keyboard_scroll_with_hidden_bar(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("first\n\nsecond\n\nthird\n\nfourth\n\nlast")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    const cui_scrollbar_style bars = {.visibility = CUI_SCROLLBAR_HIDDEN};
    cui_text_view_options o = cui_text_view_default();
    o.width = 144;
    o.height = 46;
    o.scrollable = true;
    o.selectable = false;
    o.scrollbar_style = &bars;
    frame(ui, &f, o);
    const float limit = f.state.height - o.height;
    assert(limit > 2 * o.height);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_TAB}));
    cui_draw_list focused = frame(ui, &f, o);
    assert(cui_focused(ui) == 77 && cui_interaction_state(ui, 77).focus_visible);
    bool outline = false;
    const cui_color ring = cui_theme_light().focus;
    for (size_t i = 0; i < focused.count; ++i) {
        const cui_draw_command *command = &focused.commands[i];
        if (command->type == CUI_DRAW_BORDER && command->bounds.w == o.width &&
            command->bounds.h == o.height && !memcmp(&command->color, &ring, sizeof ring))
            outline = true;
    }
    assert(outline);

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_DOWN}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_PAGEDOWN}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == 20 + o.height && cui_focused(ui) == 77);
    assert(cui_event_consumed(ui, 0) && cui_event_consumed(ui, 1));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_DOWN}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit && !cui_event_consumed(ui, 0));

    const float initial_height = o.height, growth = 40, line_height = 20;
    o.height += growth;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_UP}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit - growth - line_height && cui_event_consumed(ui, 0));
    assert(cui_focused(ui) == 77);

    o.height = initial_height;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit && cui_event_consumed(ui, 0));
    o.height += growth;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_DOWN}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit - growth);
    assert(!cui_event_consumed(ui, 0) && !cui_event_consumed(ui, 1));

    o.height = initial_height;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit && cui_event_consumed(ui, 0));

    const cui_event wheel = {.type = CUI_EVENT_SCROLL,
                             .x = f.state.viewport.x + 10,
                             .y = f.state.viewport.y + 10,
                             .dy = 10,
                             .scroll_precise = true};
    const cui_event end = {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END};
    assert(cui_queue_event(ui, wheel) && cui_queue_event(ui, end));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit && cui_event_consumed(ui, 0) && cui_event_consumed(ui, 1));
    assert(cui_queue_event(ui, end) && cui_queue_event(ui, wheel));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit - 10 && !cui_event_consumed(ui, 0));
    assert(cui_event_consumed(ui, 1));
    assert(cui_queue_event(ui, end));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit && cui_event_consumed(ui, 0));

    assert(cui_text_view_reveal(&f.state, (cui_text_view_range){0, 1}) == CUI_TEXT_VIEW_OK);
    assert(cui_queue_event(ui, end));
    frame(ui, &f, o);
    assert(f.state.scroll.y == 0 && !f.state.reveal_pending && !cui_event_consumed(ui, 0));
    assert(cui_queue_event(ui, end));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit && cui_event_consumed(ui, 0));

    o.selectable = true;
    assert(cui_text_view_select(&f.state, 2, 4));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_PAGEUP}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit - o.height && f.state.anchor == 2 && f.state.cursor == 4);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_HOME}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == limit - o.height && f.state.anchor == 0 && f.state.cursor == 0);
    assert(cui_queue_event(
        ui,
        (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_HOME, .modifiers = CUI_MOD_CTRL}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == 0 && cui_event_consumed(ui, 0));

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_PAGEDOWN}));
    o.disabled = true;
    frame(ui, &f, o);
    assert(f.state.scroll.y == 0 && cui_focused(ui) != 77 && !cui_event_consumed(ui, 0));
    o.disabled = false;
    o.selectable = false;
    o.height = 250;
    frame(ui, &f, o);
    assert(!cui_accessibility_action_supported(ui, 77, CUI_ACCESSIBILITY_FOCUS));
    cui_destroy(ui);
}
static char clipboard_text[512];
static bool clipboard_write(void *user, cui_str value) {
    assert(user == clipboard_text && value.length < sizeof clipboard_text);
    memcpy(clipboard_text, value.data, value.length);
    clipboard_text[value.length] = 0;
    return true;
}
static void shared_selection_frame(cui_context *ui, fixture *a, fixture *b,
                                   cui_text_view_selection *manager,
                                   cui_text_view_options options) {
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_begin_focus_scope(ui, 899, true));
    assert(cui_begin_focus_scope_v1(ui, 900, (cui_focus_scope_options_v1){.pass_escape = true}));
    (void)cui_text_view_selection_update(ui, manager, options);
    cui_theme theme = cui_theme_light();
    options.shared_selection = manager;
    cui_begin_box(ui, 901, (cui_box){.width = 200, .gap = 20});
    assert(cui_text_view(ui, 77, &theme, &a->state, options));
    assert(cui_text_view(ui, 78, &theme, &b->state, options));
    cui_end_box(ui);
    cui_end_focus_scope(ui);
    cui_end_focus_scope(ui);
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void test_shared_multi_click(void) {
    static fixture a, b;
    setup(&a, CUI_TEXT_VIEW_MARKDOWN);
    setup(&b, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&a.state, text("**first** word")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_text(&b.state, text("second")) == CUI_TEXT_VIEW_OK);
    cui_text_view_selection_member storage[2];
    cui_text_view_selection manager;
    assert(cui_text_view_selection_init(&manager, storage, 2));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&a.state, 77, 900, 10, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&b.state, 78, 900, 20, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options options = cui_text_view_default();
    options.width = 200;
    shared_selection_frame(ui, &a, &b, &manager, options);
    cui_rect g = a.glyphs[1].bounds;
    float x = a.state.viewport.x + g.x + g.w * .2f, y = a.state.viewport.y + g.y + g.h * .5f;
    for (unsigned count = 2; count <= 3; ++count) {
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                               .pointer_button = CUI_POINTER_PRIMARY,
                                               .x = x,
                                               .y = y,
                                               .click_count = count}));
        shared_selection_frame(ui, &a, &b, &manager, options);
        assert(manager.active && !manager.dragging && manager.owner == 77 && cui_focused(ui) == 77);
        assert(b.state.anchor == b.state.cursor);
        assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                               .pointer_button = CUI_POINTER_PRIMARY,
                                               .x = x,
                                               .y = y,
                                               .click_count = count}));
        shared_selection_frame(ui, &a, &b, &manager, options);
        char copy[128];
        size_t length;
        assert(cui_text_view_selection_copy(&manager, CUI_TEXT_VIEW_COPY_PLAIN, copy, sizeof copy,
                                            &length) == CUI_TEXT_VIEW_OK);
        assert(!strcmp(copy, count == 2 ? "first" : "first word"));
        assert(cui_text_view_selection_copy(&manager, CUI_TEXT_VIEW_COPY_SOURCE, copy, sizeof copy,
                                            &length) == CUI_TEXT_VIEW_OK);
        assert(!strcmp(copy, count == 2 ? "**first**" : "**first** word"));
    }
    /* A shared selection can remain active even with an empty range in its owner. */
    cui_rect other = b.state.viewport;
    assert(cui_text_view_selection_project(&manager, 900, other.x, other.y + 5, other.x + other.w,
                                           other.y + 5));
    assert(manager.owner == 77 && a.state.anchor == a.state.cursor &&
           b.state.anchor != b.state.cursor);
    shared_selection_frame(ui, &a, &b, &manager, options);
    const cui_event escape = {.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE};
    assert(cui_queue_event(ui, escape));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(cui_event_target(ui, 0) == 77 && cui_event_consumed(ui, 0));
    assert(!manager.active && b.state.anchor == b.state.cursor);
    assert(cui_queue_event(ui, escape));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(cui_event_target(ui, 0) == 899 && !cui_event_consumed(ui, 0));

    /* A plain click starts the manager's projection without selecting a glyph. */
    cui_event click = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = a.state.viewport.x + .1f,
                       .y = a.state.viewport.y + 5,
                       .pointer_button = CUI_POINTER_PRIMARY};
    assert(cui_queue_event(ui, click));
    shared_selection_frame(ui, &a, &b, &manager, options);
    click.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, click));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(manager.active && manager.owner == 77 && a.state.anchor == a.state.cursor &&
           b.state.anchor == b.state.cursor);
    assert(cui_queue_event(ui, escape));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(cui_event_target(ui, 0) == 899 && !cui_event_consumed(ui, 0));
    cui_destroy(ui);
}
static void test_shared_selection_events(void) {
    static fixture a, b;
    setup(&a, CUI_TEXT_VIEW_MARKDOWN);
    setup(&b, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&a.state, text("f![alt](asset)irst")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_text(&b.state, text("second")) == CUI_TEXT_VIEW_OK);
    cui_text_view_selection_member storage[2];
    cui_text_view_selection manager;
    assert(cui_text_view_selection_init(&manager, storage, 2));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&b.state, 78, 900, 20, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&a.state, 77, 900, 10, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_platform platform = {.user = clipboard_text,
                             .capabilities = CUI_PLATFORM_CLIPBOARD,
                             .clipboard_set = clipboard_write};
    cui_text_view_options options = cui_text_view_default();
    options.width = 200;
    options.clipboard = &platform;
    shared_selection_frame(ui, &a, &b, &manager, options);
    float x = a.state.viewport.x + .1f, y = a.state.viewport.y + 5;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = x,
                                           .y = y,
                                           .pointer_button = CUI_POINTER_PRIMARY}));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(manager.dragging && manager.owner == 77);
    x = b.state.viewport.x + 100;
    y = b.state.viewport.y + 5;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x, .y = y}));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(a.state.cursor == 6 && b.state.cursor == 6);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .x = x,
                                           .y = y,
                                           .pointer_button = CUI_POINTER_PRIMARY}));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(!manager.dragging);
    char source_copy[128];
    size_t source_length;
    assert(cui_text_view_selection_copy(&manager, CUI_TEXT_VIEW_COPY_SOURCE, source_copy,
                                        sizeof source_copy, &source_length) == CUI_TEXT_VIEW_OK &&
           !strcmp(source_copy, "f![alt](asset)irst\nsecond"));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(!strcmp(clipboard_text, "first\n\nsecond\n"));
    assert(cui_text_view_selection_remove(&manager, 78));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(!strcmp(clipboard_text, "first\n"));
    cui_destroy(ui);
}
static void test_shared_touch_selection(void) {
    static fixture a, b;
    setup(&a, CUI_TEXT_VIEW_PLAIN);
    setup(&b, CUI_TEXT_VIEW_PLAIN);
    assert(cui_text_view_set_text(&a.state, text("First row\nSecond row\nThird row\nLast row")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_text(&b.state, text("Selected")) == CUI_TEXT_VIEW_OK);
    cui_text_view_selection_member storage[2];
    cui_text_view_selection manager;
    assert(cui_text_view_selection_init(&manager, storage, 2));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&a.state, 77, 900, 10, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&b.state, 78, 900, 20, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options options = cui_text_view_default();
    options.width = 200;
    options.height = 48;
    options.scrollable = true;
    shared_selection_frame(ui, &a, &b, &manager, options);
    const cui_event pick = {.type = CUI_EVENT_POINTER_DOWN,
                            .x = b.state.viewport.x + 4,
                            .y = b.state.viewport.y + 5,
                            .click_count = 2,
                            .pointer_button = CUI_POINTER_PRIMARY};
    assert(cui_queue_event(ui, pick));
    cui_event release = pick;
    release.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, release));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(manager.active && manager.owner == 78 && b.state.anchor != b.state.cursor);
    const size_t anchor = b.state.anchor, cursor = b.state.cursor;

    cui_event finger = {.type = CUI_EVENT_POINTER_DOWN,
                        .x = a.state.viewport.x + 4,
                        .y = a.state.viewport.y + 26,
                        .pointer_type = CUI_POINTER_TOUCH,
                        .pointer_id = 5};
    const cui_event_type pan[] = {CUI_EVENT_POINTER_DOWN, CUI_EVENT_POINTER_MOVE,
                                  CUI_EVENT_POINTER_UP};
    for (size_t i = 0; i < sizeof pan / sizeof *pan; ++i) {
        finger.type = pan[i];
        if (i == 1)
            finger.y -= 18;
        assert(cui_queue_event(ui, finger));
        shared_selection_frame(ui, &a, &b, &manager, options);
        assert(manager.active && manager.owner == 78 && !manager.dragging);
        assert(b.state.anchor == anchor && b.state.cursor == cursor);
    }
    assert(a.state.scroll.y > 0);
    finger.type = CUI_EVENT_POINTER_DOWN;
    assert(cui_queue_event(ui, finger));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(manager.owner == 78 && b.state.cursor == cursor);
    finger.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, finger));
    shared_selection_frame(ui, &a, &b, &manager, options);
    assert(manager.active && manager.owner == 77 && !manager.dragging);
    assert(a.state.anchor == a.state.cursor && b.state.anchor == b.state.cursor);
    cui_destroy(ui);
}
static void test_document_plain_clipboard(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_platform platform = {.user = clipboard_text,
                             .capabilities = CUI_PLATFORM_CLIPBOARD,
                             .clipboard_set = clipboard_write};
    cui_text_view_options options = cui_text_view_default();
    options.width = 200;
    options.clipboard = &platform;
    const char *sources[] = {"paragraph", "# Heading", "```c\nabcdef\n```"};
    const char *expected[] = {"rag\n", "ead\n", "bcd\n"};
    const size_t starts[] = {2, 1, 1};
    for (size_t i = 0; i < 3; ++i) {
        assert(cui_text_view_set_text(&f.state, text(sources[i])) == CUI_TEXT_VIEW_OK);
        frame(ui, &f, options);
        cui_focus(ui, 77);
        assert(cui_text_view_select(&f.state, starts[i], starts[i] + 3));
        assert(cui_queue_event(
            ui,
            (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
        frame(ui, &f, options);
        assert(!strcmp(clipboard_text, expected[i]));
    }
    cui_destroy(ui);
}
static void test_shared_disjoint_cells_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("| abcdefghij | Z |\n| --- | --- |")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_selection_member storage[1];
    cui_text_view_selection manager;
    assert(cui_text_view_selection_init(&manager, storage, 1));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&f.state, 77, 900, 0, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    cui_text_view_options options = cui_text_view_default();
    options.width = 100;
    options.shared_selection = &manager;
    options.custom_style = true;
    options.style = cui_text_view_style_default();
    options.style.selection = (cui_color){1, 2, 3, 255};
    frame(ui, &f, options);
    float y = f.state.viewport.y + f.glyphs[0].bounds.y + 1;
    assert(cui_text_view_selection_project(&manager, 900, f.state.viewport.x, y,
                                           f.state.viewport.x + 100, y));
    cui_draw_list draw = frame(ui, &f, options);
    size_t selected = 0;
    for (size_t i = 0; i < draw.count; ++i)
        if (draw.commands[i].type == CUI_DRAW_RECT && draw.commands[i].color.r == 1 &&
            draw.commands[i].color.g == 2 && draw.commands[i].color.b == 3) {
            assert(draw.commands[i].bounds.y < f.state.viewport.y + 30);
            ++selected;
        }
    assert(selected == 2);
    cui_destroy(ui);
}
static void test_image_plain_clipboard(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("a![alt](asset)b")) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_platform platform = {.user = clipboard_text,
                             .capabilities = CUI_PLATFORM_CLIPBOARD,
                             .clipboard_set = clipboard_write};
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.clipboard = &platform;
    frame(ui, &f, o);
    cui_focus(ui, 77);
    assert(cui_text_view_select(&f.state, 0, 3));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    frame(ui, &f, o);
    assert(!strcmp(clipboard_text, "ab\n"));
    assert(cui_text_view_select(&f.state, 1, 2));
    strcpy(clipboard_text, "preserved");
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    frame(ui, &f, o);
    assert(!strcmp(clipboard_text, "preserved"));
    assert(cui_text_view_set_text(&f.state, text("a[![alt](asset)](https://x.test)b")) ==
           CUI_TEXT_VIEW_OK);
    frame(ui, &f, o);
    assert(cui_text_view_select(&f.state, 0, 3));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    frame(ui, &f, o);
    assert(!strcmp(clipboard_text, "ab\n"));
    char buffer[64];
    o.copy_format = CUI_TEXT_VIEW_COPY_SOURCE;
    o.copy_buffer = buffer;
    o.copy_capacity = sizeof buffer;
    assert(cui_text_view_select(&f.state, 1, 2));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    frame(ui, &f, o);
    assert(!strcmp(clipboard_text, "[![alt](asset)](https://x.test)"));
    o.scrollable = true;
    o.height = 100;
    frame(ui, &f, o);
    assert(cui_text_view_select(&f.state, 0, 3));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    frame(ui, &f, o);
    assert(!strcmp(clipboard_text, "ab\n"));
    cui_destroy(ui);
}
static cui_id action_buttons[4];
static unsigned action_count, action_clicks;
static void code_controls(cui_context *ui, cui_id id, const cui_theme *theme, cui_str code,
                          cui_str language, void *user) {
    (void)user;
    assert(code.length == 1 && language.length == 1 && language.data[0] == 'c');
    assert(action_count < 4);
    cui_id button = id ^ UINT64_C(0x91831);
    action_buttons[action_count++] = button;
    if (cui_button_ex(ui, button, theme, text("Copy"),
                      (cui_button_options){.size = CUI_CONTROL_SMALL}))
        ++action_clicks;
}
static void table_controls(cui_context *ui, cui_id id, const cui_theme *theme,
                           const cui_text_view_state *state, unsigned table, void *user) {
    (void)state;
    (void)table;
    (void)user;
    assert(action_count < 4);
    cui_id button = id ^ UINT64_C(0x91831);
    action_buttons[action_count++] = button;
    if (cui_button_ex(ui, button, theme, text("Save"),
                      (cui_button_options){.size = CUI_CONTROL_SMALL}))
        ++action_clicks;
}
static void test_action_composition(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state,
               text("```c\na\n```\n\n```c\nb\n```\n\n| A | B |\n| --- | --- |\n| x | y |")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 200;
    o.code_actions = code_controls;
    o.table_actions = table_controls;
    action_count = 0;
    frame(ui, &f, o);
    assert(action_count == 3 && action_buttons[0] != action_buttons[1] &&
           action_buttons[1] != action_buttons[2]);
    cui_rect button = cui_bounds(ui, action_buttons[0]);
    assert(fabsf(button.y - (f.state.viewport.y + 8)) < .01f);
    assert(fabsf(button.x + button.w - (f.state.viewport.x + 192)) < .01f);
    assert(f.blocks[0].bounds.h == 44);
    cui_rect footer = cui_bounds(ui, action_buttons[2]);
    assert(fabsf(footer.y -
                 (f.state.viewport.y + f.blocks[5].bounds.y + f.blocks[5].bounds.h + 4)) < .01f);
    float x = button.x + button.w * .5f, y = button.y + button.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    action_count = 0;
    frame(ui, &f, o);
    assert(!f.state.selecting);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    action_count = 0;
    frame(ui, &f, o);
    assert(action_clicks == 1 && !f.state.selecting);
    cui_destroy(ui);
}
static void test_table_edges_and_clip(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state, text("| A | [site](https://x.test) |\n| --- | --- |\n| x | y |")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 100;
    o.on_link = link_clicked;
    o.link_user = &clicks;
    cui_draw_list d = frame(ui, &f, o);
    bool internal_edge = false, cell_clip = false;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *c = &d.commands[i];
        if (c->type == CUI_DRAW_BORDER && c->custom_border_edges && c->border_edges.left == 0 &&
            c->border_edges.top == 0 && c->border_edges.right == 1 && c->border_edges.bottom == 1)
            internal_edge = true;
        if (c->type == CUI_DRAW_CLIP_PUSH && c->bounds.w == 64)
            cell_clip = true;
    }
    assert(internal_edge && cell_clip);
    unsigned before = clicks;
    float x = f.state.viewport.x + 110, y = f.state.viewport.y + 10;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    frame(ui, &f, o);
    assert(clicks == before && !f.state.selecting);
    cui_destroy(ui);
}
static void test_horizontal_table_interaction(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state,
                                  text("| abcdefghijklmnopqrstuvwxyz | [site](https://x.test) |\n| "
                                       "--- | --- |\n| x | y |")) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 100;
    o.table_mode = CUI_TEXT_VIEW_TABLE_NOWRAP;
    o.on_link = link_clicked;
    o.link_user = &clicks;
    frame(ui, &f, o);
    frame(ui, &f, o);
    assert(f.blocks[0].table_frame.w == 100 && f.blocks[0].table_track_width > 100);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i)
        assert(semantics[i].role != CUI_ROLE_SCROLLBAR);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -40,
                                           .dy = -100,
                                           .scroll_precise = true}));
    frame(ui, &f, o);
    assert(f.blocks[0].table_scroll.x == 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -500,
                                           .dy = -1,
                                           .scroll_precise = true}));
    cui_draw_list d = frame(ui, &f, o);
    assert(f.blocks[0].table_scroll.x > 0);
    bool link_painted = false;
    float link_x = 0, link_y = 0;
    for (size_t i = 0; i < d.count; ++i)
        if (d.commands[i].type == CUI_DRAW_TEXT && d.commands[i].text.length == 4 &&
            !memcmp(d.commands[i].text.data, "site", 4)) {
            link_x = d.commands[i].bounds.x + 2;
            link_y = d.commands[i].bounds.y + 4;
            link_painted = link_x > 0 && link_x < 100;
        }
    assert(link_painted);
    unsigned before = clicks;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = link_x,
                                           .y = link_y}));
    frame(ui, &f, o);
    assert(f.state.anchor == f.spans[1].text.begin);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = link_x,
                                           .y = link_y}));
    frame(ui, &f, o);
    assert(clicks == before + 1 && !f.state.selecting);
    f.blocks[0].table_scroll.x = 0;
    assert(cui_text_view_reveal(&f.state, f.spans[1].text) == CUI_TEXT_VIEW_OK);
    frame(ui, &f, o);
    assert(f.blocks[0].table_scroll.x > 0 && !f.state.reveal_pending);
    float scroll = f.blocks[0].table_scroll.x;
    assert(cui_text_view_set_text(&f.state,
                                  text("| abcdefghijklmnopqrstuvwxyz | [site](https://x.test) |\n| "
                                       "--- | --- |\n| x | y |\n\nappend")) == CUI_TEXT_VIEW_OK);
    assert(f.blocks[0].table_scroll.x == scroll);
    frame(ui, &f, o);
    assert(f.blocks[0].table_scroll.x == scroll);
    o.scrollable = true;
    o.height = 35;
    frame(ui, &f, o);
    frame(ui, &f, o);
    float horizontal = f.blocks[0].table_scroll.x;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -1,
                                           .dy = -2,
                                           .scroll_phase = CUI_SCROLL_PHASE_STARTED,
                                           .scroll_precise = true}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == 2 && f.blocks[0].table_scroll.x == horizontal);
    f.blocks[0].table_scroll.x = 0;
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -2,
                                           .dy = -1,
                                           .scroll_phase = CUI_SCROLL_PHASE_STARTED,
                                           .scroll_precise = true}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == 2 && f.blocks[0].table_scroll.x == 2);
    f.state.scroll.y = 0;
    f.blocks[0].table_scroll.x = f.blocks[0].table_track_width;
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -40,
                                           .dy = -10,
                                           .scroll_precise = true}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == 0);
    o.width = 400;
    frame(ui, &f, o);
    assert(f.blocks[0].table_scroll.x == 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -40,
                                           .dy = -10,
                                           .scroll_precise = true}));
    frame(ui, &f, o);
    assert(f.state.scroll.y == 0 && f.blocks[0].table_scroll.x == 0);
    cui_destroy(ui);
}
static void test_table_scrollbar_skin(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("| abcdefghijklmnopqrstuvwxyz | another very wide "
                                                 "column |\n| --- | --- |\n| x | y |")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    cui_scrollbar_style style = {.visibility = CUI_SCROLLBAR_VISIBLE, .thickness = 8};
    cui_text_view_options options = cui_text_view_default();
    options.width = 120;
    options.table_mode = CUI_TEXT_VIEW_TABLE_NOWRAP;
    options.scrollbar_style = &style;
    for (unsigned i = 0; i < 3; i++)
        frame(ui, &f, options);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    cui_rect track = {0};
    for (size_t i = 0; i < count; i++)
        if (semantics[i].role == CUI_ROLE_SCROLLBAR)
            track = semantics[i].bounds;
    assert(track.h == 8 && track.w > 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .x = track.x + track.w - 2,
                                           .y = track.y + track.h / 2}));
    frame(ui, &f, options);
    assert(f.blocks[0].table_scroll.x > 0);
    size_t after_count;
    const cui_semantic *after = cui_semantics(ui, &after_count);
    for (size_t i = 0; i < after_count; i++)
        if (after[i].role == CUI_ROLE_SCROLLBAR)
            assert(after[i].bounds.x == track.x && after[i].bounds.w == track.w);
    assert(
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = track.x, .y = track.y}));
    style.visibility = CUI_SCROLLBAR_HIDDEN;
    frame(ui, &f, options);
    semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        assert(semantics[i].role != CUI_ROLE_SCROLLBAR);
    cui_destroy(ui);
}
static void test_passive_task_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("- [x] done\n- [ ] todo")) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_terminal(),
                          cui_theme_high_contrast()};
    for (size_t theme = 0; theme < 4; ++theme) {
        assert(cui_begin_frame(ui, 400, 300, .016f));
        assert(cui_text_view(ui, 77, &themes[theme], &f.state, cui_text_view_default()));
        cui_draw_list d = cui_end_frame(ui);
        unsigned boxes = 0, checks = 0;
        for (size_t i = 0; i < d.count; ++i) {
            const cui_draw_command *c = &d.commands[i];
            if (c->type == CUI_DRAW_BORDER && c->bounds.w == 14 && c->bounds.h == 14) {
                ++boxes;
                float offset = fmaxf(
                    0, (cui_text_view_style_from_theme(&themes[theme]).line_height - 14) * .5f);
                assert(c->bounds.y == f.blocks[0].bounds.y + offset ||
                       c->bounds.y == f.blocks[1].bounds.y + offset);
            }
            if (c->type == CUI_DRAW_IMAGE) {
                ++checks;
                assert(c->bounds.w == 10 && c->bounds.h == 10 && c->bitmap.custom_tint);
            }
        }
        assert(boxes == 2 && checks == 1);
        size_t count;
        const cui_semantic *semantics = cui_semantics(ui, &count);
        for (size_t i = 0; i < count; ++i)
            assert(semantics[i].role != CUI_ROLE_CHECKBOX && semantics[i].role != CUI_ROLE_BUTTON);
    }
    cui_destroy(ui);
}
static unsigned decoded_link_clicks, decoded_image_calls;
static void decoded_link(cui_str uri, const cui_event *event, void *user) {
    (void)user;
    assert(event->type == CUI_EVENT_POINTER_UP);
    assert(uri.length == strlen("https://x.test?a=1&b=2") &&
           !memcmp(uri.data, "https://x.test?a=1&b=2", uri.length));
    ++decoded_link_clicks;
}
static bool decoded_image(cui_str uri, cui_bitmap *bitmap, void *user) {
    (void)user;
    static const unsigned char pixel[] = {255, 0, 0, 255};
    assert(uri.length == strlen("asset?a=1&b=2") && !memcmp(uri.data, "asset?a=1&b=2", uri.length));
    *bitmap = (cui_bitmap){.pixels = pixel, .width = 1, .height = 1, .stride = 4, .revision = 1};
    ++decoded_image_calls;
    return true;
}
static void test_decoded_resource_callbacks(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_HTML);
    assert(cui_text_view_set_text(&f.state,
                                  text("<a href='https://x.test?a=1&amp;b=2'>site</a><img "
                                       "src='asset?a=1&amp;b=2' alt='alt'>")) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.on_link = decoded_link;
    o.image = decoded_image;
    frame(ui, &f, o);
    assert(decoded_image_calls == 1);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = 2,
                                           .y = 4}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = 2,
                                           .y = 4}));
    frame(ui, &f, o);
    assert(decoded_link_clicks == 1 && decoded_image_calls == 3);
    cui_destroy(ui);
}
static void test_nested_list_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("1. parent\n   4. child\n      2. grand")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_draw_list d = frame(ui, &f, cui_text_view_default());
    bool upper = false, lower = false;
    for (size_t i = 0; i < d.count; ++i)
        if (d.commands[i].type == CUI_DRAW_TEXT && d.commands[i].text.length == 3) {
            if (!memcmp(d.commands[i].text.data, "D. ", 3))
                upper = d.commands[i].bounds.x == 16;
            if (!memcmp(d.commands[i].text.data, "b. ", 3))
                lower = d.commands[i].bounds.x == 32;
        }
    assert(upper && lower);
    cui_destroy(ui);
}
static void test_list_continuation_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("- [x] first\n\n  second paragraph\n\noutside")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 400;
    cui_draw_list d = frame(ui, &f, o);
    unsigned checks = 0;
    bool continuation = false;
    for (size_t i = 0; i < d.count; ++i) {
        if (d.commands[i].type == CUI_DRAW_IMAGE)
            ++checks;
        if (d.commands[i].type == CUI_DRAW_TEXT &&
            d.commands[i].text.length == strlen("second paragraph") &&
            !memcmp(d.commands[i].text.data, "second paragraph", d.commands[i].text.length))
            continuation = d.commands[i].bounds.x == 16 && d.commands[i].bounds.y >= 20 &&
                           d.commands[i].bounds.y < 22;
    }
    assert(checks == 1 && continuation);
    cui_destroy(ui);
}
static void nested_code_controls(cui_context *ui, cui_id id, const cui_theme *theme, cui_str code,
                                 cui_str language, void *user) {
    (void)user;
    assert(code.length == 7 && !memcmp(code.data, "one\ntwo", 7));
    assert(language.length == 4 && !memcmp(language.data, "rust", 4));
    assert(action_count < 4);
    cui_id button = id ^ UINT64_C(0x91831);
    action_buttons[action_count++] = button;
    if (cui_button_ex(ui, button, theme, text("Copy"),
                      (cui_button_options){.size = CUI_CONTROL_SMALL}))
        ++action_clicks;
}
static void test_first_list_table_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(
        cui_text_view_set_text(
            &f.state, text("- | abcdefghijklmnopqrstuvwxyz | b |\n  | --- | --- |\n  | x | y |")) ==
        CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 100;
    o.table_mode = CUI_TEXT_VIEW_TABLE_NOWRAP;
    cui_draw_list d = frame(ui, &f, o);
    bool marker = false, clip = false;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *command = &d.commands[i];
        if (command->type == CUI_DRAW_TEXT && command->text.length == 4 &&
            !memcmp(command->text.data, "\xe2\x80\xa2 ", 4))
            marker = command->bounds.x == 0 && command->bounds.y < 2;
        if (command->type == CUI_DRAW_CLIP_PUSH && command->bounds.x == f.blocks[0].table_frame.x &&
            command->bounds.w == f.blocks[0].table_frame.w)
            clip = true;
    }
    assert(marker && clip && f.blocks[0].table_frame.x == f.blocks[0].list_prefix_width &&
           f.blocks[0].table_track_width > f.blocks[0].table_frame.w);
    frame(ui, &f, o);
    float x = f.blocks[0].table_frame.x + 4;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = x,
                                           .y = 10,
                                           .dx = -5,
                                           .scroll_precise = true,
                                           .scroll_phase = CUI_SCROLL_PHASE_STARTED}));
    d = frame(ui, &f, o);
    marker = false;
    for (size_t i = 0; i < d.count; ++i)
        if (d.commands[i].type == CUI_DRAW_TEXT && d.commands[i].text.length == 4 &&
            !memcmp(d.commands[i].text.data, "\xe2\x80\xa2 ", 4))
            marker = d.commands[i].bounds.x == 0;
    assert(f.blocks[0].table_scroll.x == 5 && marker);
    assert(
        cui_text_view_set_text(&f.state, text("- [x] | a | b |\n  | --- | --- |\n  | x | y |")) ==
        CUI_TEXT_VIEW_OK);
    o.table_mode = CUI_TEXT_VIEW_TABLE_WRAP;
    o.width = 400;
    d = frame(ui, &f, o);
    unsigned checks = 0;
    for (size_t i = 0; i < d.count; ++i)
        checks += d.commands[i].type == CUI_DRAW_IMAGE;
    assert(checks == 1 && f.blocks[0].table_frame.x == 20 && f.blocks[0].bounds.x == 20 &&
           f.blocks[0].text_inset == 8);
    cui_destroy(ui);
}
static void test_nested_table_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state,
               text("- parent\n  - child\n\n  | abcdefghijklmnopqrstuvwxyz | "
                    "abcdefghijklmnopqrstuvwxyz |\n  | --- | --- |\n  | x | y |\n\n  after")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 100;
    o.table_mode = CUI_TEXT_VIEW_TABLE_NOWRAP;
    o.table_actions = table_controls;
    action_count = 0;
    cui_draw_list d = frame(ui, &f, o);
    assert(action_count == 1 && f.blocks[2].table_frame.x == 16 && f.blocks[2].table_frame.w == 84);
    bool frame_clip = false;
    for (size_t i = 0; i < d.count; ++i)
        if (d.commands[i].type == CUI_DRAW_CLIP_PUSH && d.commands[i].bounds.x == 16 &&
            d.commands[i].bounds.w == 84)
            frame_clip = true;
    assert(frame_clip);
    cui_rect button = cui_bounds(ui, action_buttons[0]);
    assert(button.x >= 16 && button.x + button.w <= 100 &&
           button.y == f.blocks[2].table_frame.y + f.blocks[2].table_frame.h + 4);
    unsigned before = action_clicks;
    float x = button.x + button.w * .5f, y = button.y + button.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    action_count = 0;
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    action_count = 0;
    frame(ui, &f, o);
    assert(action_clicks == before + 1);
    o.table_actions = NULL;
    o.scrollable = true;
    o.height = 50;
    frame(ui, &f, o);
    frame(ui, &f, o);
    f.state.scroll.y = f.blocks[2].table_frame.y;
    frame(ui, &f, o);
    float scroll_before = f.state.scroll.y;
    float mask_x = f.state.viewport.x + f.blocks[2].table_frame.x + 4;
    float mask_y = f.state.viewport.y + f.blocks[2].table_frame.y - scroll_before + 5;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = mask_x,
                                           .y = mask_y,
                                           .dx = -2,
                                           .scroll_precise = true,
                                           .scroll_phase = CUI_SCROLL_PHASE_STARTED}));
    frame(ui, &f, o);
    assert(f.blocks[2].table_scroll.x == 2 && f.state.scroll.y == scroll_before);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = mask_x,
                                           .y = mask_y,
                                           .dy = -2,
                                           .scroll_precise = true,
                                           .scroll_phase = CUI_SCROLL_PHASE_STARTED}));
    frame(ui, &f, o);
    assert(f.blocks[2].table_scroll.x == 2 && f.state.scroll.y == scroll_before + 2);
    cui_destroy(ui);
}
static void test_wrapped_link_decoration_ids(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("~~[abc](https://x.test)~~")) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 9;
    o.on_link = link_clicked;
    o.link_user = &clicks;
    cui_draw_list d = frame(ui, &f, o);
    unsigned text_lines = 0, decorations = 0;
    for (size_t i = 0; i < d.count; ++i) {
        text_lines += d.commands[i].type == CUI_DRAW_TEXT;
        if (d.commands[i].type == CUI_DRAW_RECT && d.commands[i].bounds.h == 1)
            ++decorations;
    }
    assert(text_lines == 3 && decorations == 6 && f.blocks[0].bounds.h == 60);
    frame(ui, &f, o);
    unsigned before = clicks;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = 4,
                                           .y = 30}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = 4,
                                           .y = 30}));
    frame(ui, &f, o);
    assert(clicks == before + 1);
    cui_destroy(ui);
}
static void test_list_image_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(
        cui_text_view_set_text(
            &f.state, text("10. ![alt](asset)\n    - child\n\n    ![second](asset)\n11. next")) ==
        CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 400;
    o.image = image_loaded;
    cui_draw_list d = frame(ui, &f, o);
    unsigned images = 0;
    bool first = false, continuation = false, marker = false;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *command = &d.commands[i];
        if (command->type == CUI_DRAW_IMAGE) {
            ++images;
            assert(command->bitmap.bitmap.width == 2 && command->bitmap.bitmap.height == 1 &&
                   command->bounds.w == 30 && command->bounds.h == 15);
            assert(command->bitmap.bitmap.pixels[0] == 255 &&
                   command->bitmap.bitmap.pixels[5] == 255);
            first |= command->bounds.x == f.blocks[0].bounds.x + f.blocks[0].text_inset &&
                     command->bounds.y == 0;
            continuation |= command->bounds.x == f.blocks[2].bounds.x + f.blocks[2].text_inset &&
                            command->bounds.y > 0;
        }
        if (command->type == CUI_DRAW_TEXT && command->text.length == 4 &&
            !memcmp(command->text.data, "10. ", 4))
            marker = command->bounds.x == 0;
    }
    assert(images == 2 && first && continuation && marker && f.blocks[1].bounds.y == 20 &&
           f.blocks[2].list_repeat_marker);
    o.image = NULL;
    d = frame(ui, &f, o);
    images = 0;
    for (size_t i = 0; i < d.count; ++i) {
        images += d.commands[i].type == CUI_DRAW_IMAGE;
    }
    assert(!images && !f.spans[0].image_ready && f.spans[0].image_bounds.w == 15 &&
           f.blocks[3].list_number == 11 && f.blocks[0].text.end - f.blocks[0].text.begin == 1);
    cui_destroy(ui);
}
static void test_list_marker_inline_image_alignment(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state,
               text("1. Lead <img src='asset' alt='diagram' width='48' height='56'> body\n\n"
                    "- [ ] Task <img src='asset' alt='diagram' width='48' height='56'> body")) ==
           CUI_TEXT_VIEW_OK);
    cui_font_metrics metrics = {8, 2, 10};
    cui_context *ui = cui_create(
        (cui_config){.max_elements = 512, .font_metrics = image_metrics, .measure_user = &metrics});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.image = image_loaded;
    for (size_t pass = 0; pass < 2; ++pass) {
        o.width = pass == 0 ? 200 : 64;
        cui_draw_list draw = frame(ui, &f, o);
        float marker = NAN, leading = NAN, task_mark = NAN, task_label = NAN;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *command = &draw.commands[i];
            if (command->type == CUI_DRAW_BORDER && command->bounds.w == 14 &&
                command->bounds.h == 14)
                task_mark = command->bounds.y;
            if (command->type != CUI_DRAW_TEXT)
                continue;
            const cui_str value = command->text;
            if (value.length == 3 && !memcmp(value.data, "1. ", 3))
                marker = command->bounds.y;
            if (value.length >= 4 && !memcmp(value.data, "Lead", 4))
                leading = command->bounds.y;
            if (value.length >= 4 && !memcmp(value.data, "Task", 4))
                task_label = command->bounds.y;
        }
        assert(f.state.block_count == 2 && f.blocks[1].task);
        const float shift = pass == 0 ? 18 : 0;
        assert(f.glyphs[0].bounds.y == f.blocks[0].bounds.y + shift);
        assert(fabsf(marker - leading) < .01f);
        assert(fabsf((task_label - leading) - (f.blocks[1].bounds.y - f.blocks[0].bounds.y)) <
               .01f);
        assert(task_mark == f.state.viewport.y + f.blocks[1].bounds.y + shift + 3);
    }
    cui_destroy(ui);
}
static void test_quote_paragraph_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("> first  \n> second\n> third\n\noutside")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 400;
    cui_draw_list d = frame(ui, &f, o);
    bool first = false, continuation = false, border = false;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *command = &d.commands[i];
        if (command->type == CUI_DRAW_TEXT && command->text.length == 5 &&
            !memcmp(command->text.data, "first", 5))
            first = command->bounds.x == 12 && command->bounds.y < 2;
        if (command->type == CUI_DRAW_TEXT && command->text.length == 12 &&
            !memcmp(command->text.data, "second third", 12))
            continuation =
                command->bounds.x == 12 && command->bounds.y >= 20 && command->bounds.y < 22;
        if (command->type == CUI_DRAW_RECT && command->bounds.x == 0 && command->bounds.w == 3 &&
            command->bounds.h == 40)
            border = true;
    }
    assert(first && continuation && border && f.blocks[1].bounds.y == 56);
    cui_destroy(ui);
}
static void test_list_nonparagraph_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("- ## heading\n  - child\n\n  > quote")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 400;
    cui_draw_list d = frame(ui, &f, o);
    bool heading = false, prefix = false, quote = false, quote_border = false;
    unsigned prefix_count = 0;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *command = &d.commands[i];
        if (command->type == CUI_DRAW_TEXT && command->text.length == 7 &&
            !memcmp(command->text.data, "heading", 7))
            heading = command->font_size == 21 &&
                      command->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD &&
                      command->bounds.x == f.blocks[0].list_prefix_width;
        if (command->type == CUI_DRAW_TEXT && command->text.length == 4 &&
            !memcmp(command->text.data, "\xe2\x80\xa2 ", 4)) {
            ++prefix_count;
            prefix = command->font_size == 14 && command->bounds.x == 0 &&
                     command->text_style.weight == CUI_TEXT_WEIGHT_NORMAL;
        }
        if (command->type == CUI_DRAW_TEXT && command->text.length == 5 &&
            !memcmp(command->text.data, "quote", 5))
            quote = command->bounds.x == 28;
        if (command->type == CUI_DRAW_RECT && command->bounds.x == 16 && command->bounds.w == 3)
            quote_border = true;
    }
    assert(heading && prefix && quote && quote_border && prefix_count == 1);
    cui_destroy(ui);
}
static void test_first_list_fence_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("- ```rust\n  one\n  two\n  ```\n- next")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 300;
    o.code_actions = nested_code_controls;
    action_count = 0;
    cui_draw_list d = frame(ui, &f, o);
    bool marker = false, code = false, background = false;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *command = &d.commands[i];
        if (command->type == CUI_DRAW_TEXT && command->text.length == 4 &&
            !memcmp(command->text.data, "\xe2\x80\xa2 ", 4))
            marker |= command->bounds.x == 0 && command->bounds.y < 2;
        if (command->type == CUI_DRAW_TEXT && command->text.length == 3 &&
            !memcmp(command->text.data, "one", 3))
            code = command->text_style.monospace &&
                   command->bounds.x == f.blocks[0].list_prefix_width + 12 &&
                   command->bounds.y >= 12 && command->bounds.y < 20;
        if (command->type == CUI_DRAW_RECT && command->bounds.x == f.blocks[0].list_prefix_width &&
            command->bounds.y == 0 && command->bounds.w == 300 - f.blocks[0].list_prefix_width)
            background = true;
    }
    assert(marker && code && background && action_count == 1);
    assert(f.blocks[0].list_prefix_width > 0 && f.blocks[1].bounds.y == f.blocks[0].bounds.h);
    assert(cui_text_view_set_text(&f.state, text("- [x] ```rust\n  one\n  two\n  ```")) ==
           CUI_TEXT_VIEW_OK);
    action_count = 0;
    d = frame(ui, &f, o);
    unsigned checks = 0;
    for (size_t i = 0; i < d.count; ++i)
        checks += d.commands[i].type == CUI_DRAW_IMAGE;
    assert(checks == 1 && f.blocks[0].bounds.x == 20 && f.blocks[0].text_inset == 12);
    cui_destroy(ui);
}
static void test_nested_fenced_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(
        cui_text_view_set_text(
            &f.state, text("- parent\n  - child\n\n  ```rust\n  one\n  two\n  ```\n\n  after")) ==
        CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 400;
    o.code_actions = nested_code_controls;
    action_count = 0;
    cui_draw_list d = frame(ui, &f, o);
    assert(action_count == 1 && f.blocks[2].bounds.x == 16 && f.blocks[3].bounds.x == 16);
    bool code = false;
    for (size_t i = 0; i < d.count; ++i)
        if (d.commands[i].type == CUI_DRAW_TEXT && d.commands[i].text.length == 3 &&
            !memcmp(d.commands[i].text.data, "one", 3))
            code = d.commands[i].text_style.monospace && d.commands[i].bounds.x == 28;
    assert(code);
    cui_rect button = cui_bounds(ui, action_buttons[0]);
    assert(button.x >= 16 && button.x + button.w <= 400);
    unsigned clicks_before = action_clicks;
    float x = button.x + button.w * .5f, y = button.y + button.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    action_count = 0;
    frame(ui, &f, o);
    assert(!f.state.selecting);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y}));
    action_count = 0;
    frame(ui, &f, o);
    assert(action_clicks == clicks_before + 1 && !f.state.selecting);
    cui_destroy(ui);
}
static void test_nested_continuation_paint(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(
        cui_text_view_set_text(&f.state, text("- [x] parent\n  - child\n\n  resumed\n\n  final")) ==
        CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 400;
    cui_draw_list d = frame(ui, &f, o);
    unsigned checks = 0;
    bool resumed = false, final = false;
    for (size_t i = 0; i < d.count; ++i) {
        const cui_draw_command *command = &d.commands[i];
        if (command->type == CUI_DRAW_IMAGE)
            ++checks;
        if (command->type == CUI_DRAW_TEXT && command->text.length == 7 &&
            !memcmp(command->text.data, "resumed", 7))
            resumed = command->bounds.x == 20 && command->bounds.y >= 40 && command->bounds.y < 42;
        if (command->type == CUI_DRAW_TEXT && command->text.length == 5 &&
            !memcmp(command->text.data, "final", 5))
            final = command->bounds.x == 16 && command->bounds.y >= 60 && command->bounds.y < 62;
    }
    assert(checks == 2 && resumed && final);
    frame(ui, &f, o);
    cui_rect first = {0}, last = {0};
    for (size_t i = 0; i < f.state.glyph_count; ++i) {
        if (f.glyphs[i].text.begin == f.blocks[1].text.begin)
            first = f.glyphs[i].bounds;
        if (f.glyphs[i].text.end == f.blocks[2].text.end)
            last = f.glyphs[i].bounds;
    }
    float x = f.state.viewport.x, y = f.state.viewport.y;
    assert(first.w > 0 && last.w > 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + first.x,
                                           .y = y + first.y + 2}));
    frame(ui, &f, o);
    assert(f.state.selecting && f.state.anchor == f.blocks[1].text.begin);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .x = x + last.x + last.w,
                                           .y = y + last.y + 2}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + last.x + last.w,
                                           .y = y + last.y + 2}));
    frame(ui, &f, o);
    assert(!f.state.selecting && f.state.cursor == f.blocks[2].text.end);
    char output[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "- [x] resumed\n  - child"));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, output, sizeof output,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(output, "child\nresumed"));
    cui_destroy(ui);
}
static void test_horizontal_table_gesture(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state, text("| abcdefghijklmnopqrstuvwxyz | abcdefghijklmnopqrstuvwxyz |\n| --- "
                              "| --- |\n| x | y |\n\ntrailing paragraph")) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 100;
    o.height = 35;
    o.scrollable = true;
    o.table_mode = CUI_TEXT_VIEW_TABLE_NOWRAP;
    frame(ui, &f, o);
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -40,
                                           .dy = -10,
                                           .scroll_precise = true,
                                           .scroll_phase = CUI_SCROLL_PHASE_STARTED}));
    frame(ui, &f, o);
    assert(f.blocks[0].table_scroll.x == 40 && f.state.scroll.y == 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -10,
                                           .dy = -15,
                                           .scroll_precise = true,
                                           .scroll_phase = CUI_SCROLL_PHASE_MOVED}));
    frame(ui, &f, o);
#ifndef __wasm__
    assert(f.blocks[0].table_scroll.x == 50 && f.state.scroll.y == 0);
#else
    assert(f.blocks[0].table_scroll.x == 40 && f.state.scroll.y == 15);
#endif
    float x = f.blocks[0].table_scroll.x;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -10,
                                           .dy = -25,
                                           .scroll_precise = true,
                                           .scroll_phase = CUI_SCROLL_PHASE_MOVED}));
    frame(ui, &f, o);
    assert(f.blocks[0].table_scroll.x == x && f.state.scroll.y >= 25);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .scroll_precise = true,
                                           .scroll_phase = CUI_SCROLL_PHASE_ENDED}));
    frame(ui, &f, o);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                           .x = 20,
                                           .y = 10,
                                           .dx = -2,
                                           .dy = -1,
                                           .scroll_precise = true}));
    frame(ui, &f, o);
    assert(f.blocks[0].table_scroll.x == x + 2);
    cui_destroy(ui);
}
static void multi_click_glyph(cui_context *ui, fixture *f, cui_text_view_options o, size_t glyph,
                              unsigned count, float fraction) {
    cui_rect r = f->glyphs[glyph].bounds;
    float x = f->state.viewport.x + r.x + r.w * fraction;
    float y = f->state.viewport.y + r.y + r.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y,
                                           .click_count = count}));
    frame(ui, f, o);
    assert(!f->state.selecting);
    size_t anchor = f->state.anchor, cursor = f->state.cursor;
    assert(anchor != cursor);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x,
                                           .y = y,
                                           .click_count = count}));
    frame(ui, f, o);
    assert(f->state.anchor == anchor && f->state.cursor == cursor && !f->state.selecting);
}
static void test_styled_multi_click(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("**bold** tail")) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 300;
    frame(ui, &f, o);
    multi_click_glyph(ui, &f, o, 1, 2, .2f);
    char copy[128];
    size_t length;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, copy, sizeof copy,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(copy, "bold"));
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_SOURCE, copy, sizeof copy,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(copy, "**bold**"));
    multi_click_glyph(ui, &f, o, 1, 3, .2f);
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, copy, sizeof copy,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(copy, "bold tail"));
    assert(cui_text_view_set_text(&f.state, text("left![alt](asset)right tail")) ==
           CUI_TEXT_VIEW_OK);
    frame(ui, &f, o);
    multi_click_glyph(ui, &f, o, 6, 2, .2f);
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, copy, sizeof copy,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(copy, "right"));
    multi_click_glyph(ui, &f, o, 6, 3, .2f);
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, copy, sizeof copy,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(copy, "leftright tail"));
    assert(cui_text_view_set_text(&f.state, text("changed")) == CUI_TEXT_VIEW_OK);
    assert(!f.state.selection_override && !f.state.multi_click_release &&
           !f.state.selection_projected);
    cui_destroy(ui);
}
static void test_styled_grapheme_selection(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const char *emoji = "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb";
    const char *content = "**\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbbx**";
    assert(cui_text_view_set_text(&f.state, text(content)) == CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){0});
    assert(ui);
    cui_text_view_options options = cui_text_view_default();
    options.width = 260;
    frame(ui, &f, options);
    const size_t bytes = strlen(emoji);
    assert(f.glyphs[0].text.end == bytes);
    multi_click_glyph(ui, &f, options, 0, 2, .8f);
    assert(cui_focused(ui) == 77);
    char copy[32];
    size_t copied;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, copy, sizeof copy,
                                        &copied) == CUI_TEXT_VIEW_OK);
    assert(copied == bytes && !strcmp(copy, emoji));

    assert(cui_text_view_select(&f.state, 0, 0));
    const cui_event key = {
        .type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_RIGHT, .modifiers = CUI_MOD_SHIFT};
    assert(cui_queue_event(ui, key));
    frame(ui, &f, options);
    assert(f.state.anchor == 0 && f.state.cursor == bytes);
    assert(cui_queue_event(
        ui,
        (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_LEFT, .modifiers = CUI_MOD_SHIFT}));
    frame(ui, &f, options);
    assert(f.state.anchor == 0 && f.state.cursor == 0);
    cui_destroy(ui);
}

static cui_size kerned_view_measure(void *user, cui_str span, float font) {
    cui_size size = measure(user, span, font, 0);
    for (size_t i = 1; i < span.length; ++i)
        if (span.data[i - 1] == 'A' && span.data[i] == 'V')
            size.width -= 3;
    return size;
}

static void test_selection_preserves_text_runs(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("[AVATAR](https://example.test)")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.measure = kerned_view_measure});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 180;
    o.custom_style = true;
    o.style = cui_text_view_style_default();
    o.style.selection = (cui_color){20, 30, 90, 170};
    const cui_text_view_highlight highlight = {{1, 4}, {200, 130, 30, 180}};

    const cui_draw_list before = frame(ui, &f, o);
    cui_rect original = {0};
    for (size_t i = 0; i < before.count; ++i)
        if (before.commands[i].type == CUI_DRAW_TEXT)
            original = before.commands[i].bounds;
    assert(original.w > 0 && f.glyphs[1].bounds.w == f.glyphs[0].bounds.w - 3);
    assert(cui_text_view_select(&f.state, 2, 1));
    assert(cui_text_view_set_highlights(&f.state, &highlight, 1) == CUI_TEXT_VIEW_OK);

    const cui_draw_list after = frame(ui, &f, o);
    size_t painted = SIZE_MAX, selected = SIZE_MAX, marked = SIZE_MAX;
    const float x = f.state.viewport.x + f.glyphs[1].bounds.x;
    const float y = f.state.viewport.y + f.glyphs[1].bounds.y;
    for (size_t i = 0; i < after.count; ++i) {
        const cui_draw_command *cmd = &after.commands[i];
        if (cmd->type == CUI_DRAW_TEXT) {
            assert(painted == SIZE_MAX);
            assert(cmd->text.length == 6 && !memcmp(cmd->text.data, "AVATAR", 6));
            assert(cmd->bounds.x == original.x && cmd->bounds.y == original.y &&
                   cmd->bounds.w == original.w && cmd->bounds.h == original.h);
            painted = i;
        } else if (cmd->type == CUI_DRAW_RECT && cmd->color.r == highlight.background.r) {
            assert(marked == SIZE_MAX && cmd->bounds.x == x && cmd->bounds.y == y);
            assert(cmd->bounds.w ==
                   f.glyphs[3].bounds.x + f.glyphs[3].bounds.w - f.glyphs[1].bounds.x);
            marked = i;
        } else if (cmd->type == CUI_DRAW_RECT && cmd->color.r == o.style.selection.r) {
            assert(selected == SIZE_MAX && cmd->bounds.x == x && cmd->bounds.y == y);
            assert(cmd->bounds.w == f.glyphs[1].bounds.w);
            selected = i;
        }
    }
    assert(marked < selected && selected < painted && painted < after.count);
    char copy[8];
    size_t copied;
    assert(cui_text_view_copy_selection(&f.state, CUI_TEXT_VIEW_COPY_PLAIN, copy, sizeof copy,
                                        &copied) == CUI_TEXT_VIEW_OK &&
           copied == 1 && !strcmp(copy, "V"));
    cui_destroy(ui);
}

static void test_styled_selection(void) {
    fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("**bold** *italic* `code` héllo")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui = cui_create((cui_config){.max_elements = 512});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    o.width = 300;
    cui_draw_list d = frame(ui, &f, o);
    bool bold = false, italic = false, mono = false;
    for (size_t i = 0; i < d.count; ++i) {
        bold |= d.commands[i].type == CUI_DRAW_TEXT &&
                d.commands[i].text_style.weight == CUI_TEXT_WEIGHT_BOLD;
        italic |= d.commands[i].type == CUI_DRAW_TEXT && d.commands[i].text_style.italic;
        mono |= d.commands[i].type == CUI_DRAW_TEXT && d.commands[i].text_style.monospace;
    }
    assert(bold && italic && mono);
    frame(ui, &f, o);
    cui_rect first = f.glyphs[0].bounds, last = f.glyphs[3].bounds;
    float x = f.state.viewport.x, y = f.state.viewport.y;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + first.x + 1,
                                           .y = y + first.y + 2}));
    frame(ui, &f, o);
    assert(f.state.selecting);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                           .x = x + last.x + last.w,
                                           .y = y + last.y + 2}));
    frame(ui, &f, o);
    assert(f.state.dragged && f.state.cursor > f.state.anchor);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = x + last.x + last.w,
                                           .y = y + last.y + 2}));
    frame(ui, &f, o);
    assert(!f.state.selecting && cui_focused(ui) == 77);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_A, .modifiers = CUI_MOD_CTRL}));
    frame(ui, &f, o);
    assert(f.state.anchor == 0 && f.state.cursor == f.state.text_length);
    char copy_buffer[512];
    cui_platform platform = {.user = clipboard_text,
                             .capabilities = CUI_PLATFORM_CLIPBOARD,
                             .clipboard_set = clipboard_write};
    o.clipboard = &platform;
    o.copy_format = CUI_TEXT_VIEW_COPY_SOURCE;
    o.copy_buffer = copy_buffer;
    o.copy_capacity = sizeof copy_buffer;
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    frame(ui, &f, o);
    assert(!strcmp(clipboard_text, f.source));
    assert(cui_text_view_select(&f.state, 1, 3));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_C, .modifiers = CUI_MOD_CTRL}));
    frame(ui, &f, o);
    assert(!strcmp(clipboard_text, "**ol**"));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_ESCAPE}));
    frame(ui, &f, o);
    assert(f.state.anchor == f.state.cursor);
    o.max_lines = 1;
    o.width = 45;
    frame(ui, &f, o);
    assert(f.state.clamped);
    o.width = NAN;
    assert(cui_begin_frame(ui, 400, 300, .016f));
    cui_theme theme = cui_theme_light();
    assert(!cui_text_view(ui, 77, &theme, &f.state, o));
    (void)cui_end_frame(ui);
    cui_destroy(ui);
}

static cui_size scoped_view_measure(void *unused, cui_str value, float size, cui_text_style face) {
    (void)unused;
    const float advance = size * (face.family == 9 && face.monospace ? .875f
                                  : face.family == 7                 ? .75f
                                                                     : .5f);
    return (cui_size){value.length * advance, size};
}

static void test_pointer_selection_during_reflow(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("one two three four five six seven")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = scoped_view_measure});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    const cui_text_view_options options = cui_text_view_default();
    cui_event press = {
        .type = CUI_EVENT_POINTER_DOWN, .pointer_button = CUI_POINTER_PRIMARY, .click_count = 2};
    for (int narrow = 0; narrow < 2; ++narrow) {
        const float width = narrow ? 100 : 300;
        const cui_text_defaults_v2 typography = {.fields = CUI_TEXT_DEFAULT_FAMILY |
                                                           CUI_TEXT_DEFAULT_FONT_SIZE |
                                                           CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                                 .style = {.family = narrow ? 7 : 0},
                                                 .font_size = narrow ? 24 : 16,
                                                 .line_height = narrow ? 32 : 20};
        assert(cui_begin_frame(ui, 400, 300, .016f));
        cui_begin_box(ui, 75, (cui_box){.width = width, .fixed_width = true});
        assert(cui_set_text_defaults_v2(ui, typography));
        assert(cui_text_view(ui, 77, &theme, &f.state, options));
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && f.state.width == width);
        const cui_rect glyph = f.glyphs[9].bounds;
        assert(f.glyphs[9].text.begin == 9);
        if (!narrow) {
            assert(glyph.y == 0);
            press.x = f.state.viewport.x + glyph.x + glyph.w * .25f;
            press.y = f.state.viewport.y + glyph.y + glyph.h * .5f;
            assert(cui_queue_event(ui, press));
            cui_event release = press;
            release.type = CUI_EVENT_POINTER_UP;
            assert(cui_queue_event(ui, release));
            continue;
        }
        const cui_str selected = cui_text_view_selected_text(&f.state);
        assert(glyph.y >= 32 && selected.length == 5 && !memcmp(selected.data, "three", 5));
        assert(cui_focused(ui) == 77 && cui_event_consumed(ui, 1));
        bool highlight = false;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type == CUI_DRAW_RECT && cmd->color.a == theme.selection.a &&
                cmd->color.r == theme.selection.r && cmd->color.g == theme.selection.g &&
                cmd->color.b == theme.selection.b && cmd->bounds.y >= f.state.viewport.y + glyph.y)
                highlight = true;
        }
        assert(highlight);
    }
    press.x = f.state.viewport.x + 1;
    press.y = f.state.viewport.y + 5;
    assert(cui_queue_event(ui, press));
    press.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, press));
    assert(cui_text_view_set_text(&f.state, text("replaced document")) == CUI_TEXT_VIEW_OK);
    frame(ui, &f, options);
    assert(cui_text_view_selected_text(&f.state).length == 0 && !f.state.selecting);
    cui_destroy(ui);
}

static void scroll_anchor_frame(cui_context *ui, fixture *f, cui_text_view_options options,
                                cui_text_view_scroll_anchor_v1 *anchor) {
    assert(cui_begin_frame(ui, 400, 300, .016f));
    const cui_theme theme = cui_theme_light();
    assert(cui_text_view_with_scroll_anchor_v1(ui, 77, &theme, &f->state, options, 0, anchor,
                                               (cui_text_view_link_handler){0}));
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}

static const cui_text_view_glyph *laid_out_byte(const fixture *f, size_t byte) {
    for (size_t i = 0; i < f->state.glyph_count; ++i)
        if (f->glyphs[i].text.begin <= byte && byte < f->glyphs[i].text.end)
            return &f->glyphs[i];
    assert(!"expected rendered byte to have a glyph");
    return NULL;
}

static void test_scroll_anchor_across_width_changes(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    const cui_str document = text(
        "The workspace has a long introduction with enough content to wrap onto several lines. "
        "Different widths move the second and third lines to a different position.\n\n"
        "Review both documents before updating the account and inviting your team. "
        "Each line of the plan should remain readable while the window is changing.\n\n"
        "A further paragraph makes room for scrolling beyond the report. "
        "Read the notes and update the current workspace before the next meeting.\n\n"
        "The final page records all the unresolved work and new decisions for tomorrow.");
    assert(cui_text_view_set_text(&f.state, document) == CUI_TEXT_VIEW_OK);
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = scoped_view_measure});
    assert(ui);
    cui_text_view_options options = cui_text_view_default();
    options.scrollable = true;
    options.width = 300;
    options.height = 68;
    cui_text_view_scroll_anchor_v1 anchor = {0};
    scroll_anchor_frame(ui, &f, options, &anchor);
    const float initial = f.blocks[1].bounds.y + 4;
    f.state.scroll.y = initial;
    assert(cui_text_view_select(&f.state, 0, 3));

    /* The first reflow at a fixed width must establish its own anchor. */
    const size_t byte = f.blocks[1].text.begin;
    const cui_theme theme = cui_theme_light();
    options.custom_style = true;
    options.style = cui_text_view_style_from_theme(&theme);
    options.style.line_height += 10;
    scroll_anchor_frame(ui, &f, options, &anchor);
    assert(anchor.valid && anchor.rendered_byte == byte && f.state.scroll.y > initial);
    assert(anchor.line_offset == 4 && f.state.scroll.y == laid_out_byte(&f, byte)->line_top + 4);
    options.style.font_size += 6;
    scroll_anchor_frame(ui, &f, options, &anchor);
    assert(anchor.valid && anchor.rendered_byte == byte);
    assert(f.state.scroll.y == laid_out_byte(&f, byte)->line_top + 4);
    options.custom_style = false;
    scroll_anchor_frame(ui, &f, options, &anchor);
    assert(anchor.valid && anchor.rendered_byte == byte && f.state.scroll.y == initial);

    options.width = 100;
    scroll_anchor_frame(ui, &f, options, &anchor);
    assert(anchor.valid && anchor.rendered_byte == byte && anchor.line_offset == 4);
    assert(f.state.scroll.y == laid_out_byte(&f, byte)->line_top + 4 && f.state.scroll.y > initial);
    assert(f.state.anchor == 0 && f.state.cursor == 3);
    options.width = 169;
    scroll_anchor_frame(ui, &f, options, &anchor);
    assert(anchor.valid && anchor.rendered_byte == byte);
    assert(f.state.scroll.y == laid_out_byte(&f, byte)->line_top + 4);
    options.width = 300;
    scroll_anchor_frame(ui, &f, options, &anchor);
    assert(anchor.valid && anchor.rendered_byte == byte && f.state.scroll.y == initial);

    /* This wheel input applies after reflow and invalidates the saved token. */
    options.width = 100;
    assert(cui_queue_event(
        ui, (cui_event){
                .type = CUI_EVENT_SCROLL, .x = 20, .y = 20, .dy = -60, .scroll_precise = true}));
    scroll_anchor_frame(ui, &f, options, &anchor);
    assert(!anchor.valid && f.state.scroll.y == laid_out_byte(&f, byte)->line_top + 4 + 60);
    options.width = 210;
    scroll_anchor_frame(ui, &f, options, &anchor);
    assert(anchor.valid && anchor.rendered_byte > byte);

    /* An explicit reveal wins over the previous reading position. */
    assert(cui_text_view_reveal(&f.state, (cui_text_view_range){0, 3}) == CUI_TEXT_VIEW_OK);
    options.width = 300;
    scroll_anchor_frame(ui, &f, options, &anchor);
    assert(!anchor.valid && !f.state.reveal_pending && f.state.scroll.y == 0);

    /* Existing entry points keep the authored pixel offset. */
    f.state.scroll.y = initial;
    options.width = 100;
    frame(ui, &f, options);
    assert(f.state.scroll.y == initial);
    cui_destroy(ui);
}

static void test_active_drag_during_reflow(bool scrollable) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("one two three four five six seven")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = scoped_view_measure});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    cui_text_view_options options = cui_text_view_default();
    const cui_scrollbar_style scrollbar = {.visibility = CUI_SCROLLBAR_HIDDEN};
    options.scrollable = scrollable;
    options.scrollbar_style = &scrollbar;
    options.height = 30;
    for (int step = 0; step < 5; ++step) {
        const bool narrow = step == 2;
        assert(cui_begin_frame(ui, 400, 300, .016f));
        cui_begin_box(ui, 75,
                      (cui_box){.width = narrow ? 130 : 300,
                                .fixed_width = true,
                                .padding = narrow ? 15 : 0});
        const cui_text_defaults_v2 typography = {.fields = CUI_TEXT_DEFAULT_FAMILY |
                                                           CUI_TEXT_DEFAULT_FONT_SIZE |
                                                           CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                                 .style = {.family = narrow ? 7 : 0},
                                                 .font_size = narrow ? 24 : 16,
                                                 .line_height = narrow ? 32 : 20};
        assert(cui_set_text_defaults_v2(ui, typography));
        assert(cui_text_view(ui, 77, &theme, &f.state, options));
        cui_end_box(ui);
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && f.state.width == (narrow ? 100 : 300));
        if (step == 0) {
            const cui_rect glyph = f.glyphs[8].bounds;
            assert(f.glyphs[8].text.begin == 8 && glyph.y == 0);
            assert(cui_queue_event(ui,
                                   (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                               .pointer_button = CUI_POINTER_PRIMARY,
                                               .x = f.state.viewport.x + glyph.x + glyph.w * .25f,
                                               .y = f.state.viewport.y + glyph.y + glyph.h * .5f}));
        } else if (step <= 2) {
            assert(f.state.selecting);
            if (narrow) {
                assert(f.state.viewport.x > 0 && f.state.viewport.y > 0);
                assert(f.glyphs[8].bounds.y >= 32);
                if (scrollable)
                    assert(f.glyphs[8].bounds.y >= f.state.viewport.h);
                const cui_rect glyph = f.glyphs[scrollable ? 1 : 22].bounds;
                assert(cui_queue_event(
                    ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE,
                                    .x = f.state.viewport.x + glyph.x +
                                         glyph.w * (scrollable ? .25f : .75f),
                                    .y = f.state.viewport.y + glyph.y + glyph.h * .5f}));
            }
        } else {
            const cui_str expected = text(scrollable ? "ne two " : "three four five");
            const cui_str selected = cui_text_view_selected_text(&f.state);
            assert(f.state.anchor == 8 && f.state.cursor == (scrollable ? 1u : 23u));
            assert(selected.length == expected.length &&
                   !memcmp(selected.data, expected.data, expected.length));
            assert(cui_focused(ui) == 77 && cui_event_consumed(ui, 0));
            if (step == 3) {
                assert(f.state.selecting);
                const cui_rect glyph = f.glyphs[scrollable ? 1 : 22].bounds;
                assert(glyph.y == 0); /* The release will hit the expanded layout. */
                assert(cui_queue_event(
                    ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                    .pointer_button = CUI_POINTER_PRIMARY,
                                    .x = f.state.viewport.x + glyph.x +
                                         glyph.w * (scrollable ? .25f : .75f),
                                    .y = f.state.viewport.y + glyph.y + glyph.h * .5f}));
            } else
                assert(!f.state.selecting);
        }
    }
    cui_destroy(ui);
}

static void shared_reflow_frame(cui_context *ui, fixture *a, fixture *b,
                                cui_text_view_selection *manager, cui_text_view_options o,
                                float width) {
    const bool narrow = width < 300;
    assert(cui_begin_frame(ui, 400, 300, .016f));
    assert(cui_begin_focus_scope(ui, 900, true));
    (void)cui_text_view_selection_update(ui, manager, o);
    const cui_theme theme = cui_theme_light();
    cui_begin_box(ui, 75,
                  (cui_box){.width = width + (narrow ? 30 : 0),
                            .fixed_width = true,
                            .padding = narrow ? 15 : 0,
                            .gap = 20});
    const cui_text_defaults_v2 type = {.fields = CUI_TEXT_DEFAULT_FAMILY |
                                                 CUI_TEXT_DEFAULT_FONT_SIZE |
                                                 CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                       .style = {.family = narrow ? 7 : 0},
                                       .font_size = narrow ? 24 : 16,
                                       .line_height = narrow ? 32 : 20};
    assert(cui_set_text_defaults_v2(ui, type));
    o.shared_selection = manager;
    assert(cui_text_view(ui, 77, &theme, &a->state, o));
    assert(cui_text_view(ui, 78, &theme, &b->state, o));
    cui_end_box(ui);
    cui_end_focus_scope(ui);
    (void)cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}

static void test_active_shared_drag_during_reflow(bool scrollable) {
    static fixture a, b;
    setup(&a, CUI_TEXT_VIEW_MARKDOWN);
    setup(&b, CUI_TEXT_VIEW_MARKDOWN);
    const char document[] = "one two three four five six seven";
    assert(cui_text_view_set_text(&a.state, text(document)) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_set_text(&b.state, text("second")) == CUI_TEXT_VIEW_OK);
    cui_text_view_selection_member storage[2];
    cui_text_view_selection manager;
    assert(cui_text_view_selection_init(&manager, storage, 2));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&a.state, 77, 900, 10, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    assert(cui_text_view_selection_register(
        &manager,
        (cui_text_view_selection_member){&b.state, 78, 900, 20, CUI_TEXT_VIEW_TABLE_WRAP, true}));
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = scoped_view_measure});
    assert(ui);
    cui_text_view_options o = cui_text_view_default();
    const cui_scrollbar_style scrollbar = {.visibility = CUI_SCROLLBAR_HIDDEN};
    o.scrollable = scrollable;
    o.scrollbar_style = &scrollbar;
    o.height = 30;
    shared_reflow_frame(ui, &a, &b, &manager, o, 300);
    const cui_rect initial = a.glyphs[8].bounds;
    assert(a.glyphs[8].text.begin == 8 && initial.y == 0);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = a.state.viewport.x + initial.x + initial.w * .25f,
                                           .y = a.state.viewport.y + initial.y + initial.h * .5f}));
    shared_reflow_frame(ui, &a, &b, &manager, o, 100);
    assert(manager.dragging && manager.owner == 77 && cui_focused(ui) == 77);
    assert(a.state.width == 100 && a.state.viewport.x > 0 && a.glyphs[8].bounds.y >= 32);
    if (scrollable)
        assert(a.glyphs[8].bounds.y >= a.state.viewport.h);

    const cui_rect target = a.glyphs[scrollable ? 1 : 22].bounds;
    const float x = a.state.viewport.x + target.x + target.w * (scrollable ? .25f : .75f);
    const float y = a.state.viewport.y + target.y + target.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x, .y = y}));
    shared_reflow_frame(ui, &a, &b, &manager, o, 100);
    assert(manager.dragging && manager.dragged && cui_event_consumed(ui, 0));
    assert(a.state.anchor == 8 && a.state.cursor == (scrollable ? 1u : 23u));
    assert(b.state.anchor == b.state.cursor);

    /* Release against the displayed narrow geometry while both views widen. */
    const cui_rect peer_last = b.glyphs[b.state.glyph_count - 1].bounds;
    const float release_x = scrollable ? x : b.state.viewport.x + peer_last.x + peer_last.w * .75f;
    const float release_y = scrollable ? y : b.state.viewport.y + peer_last.y + peer_last.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = release_x,
                                           .y = release_y}));
    shared_reflow_frame(ui, &a, &b, &manager, o, 300);
    assert(!manager.dragging && cui_event_consumed(ui, 0) && a.state.width == 300);
    assert(a.state.anchor == 8 && a.state.cursor == (scrollable ? 1 : sizeof document - 1));
    assert(b.state.cursor == (scrollable ? 0u : 6u));
    char copy[128];
    size_t length;
    assert(cui_text_view_selection_copy(&manager, CUI_TEXT_VIEW_COPY_PLAIN, copy, sizeof copy,
                                        &length) == CUI_TEXT_VIEW_OK);
    assert(!strcmp(copy, scrollable ? "ne two \n" : "three four five six seven\n\nsecond\n"));

    /* A fresh drag cannot continue against discarded viewport or source geometry. */
    const cui_rect again = a.glyphs[2].bounds;
    const float down_x = a.state.viewport.x + again.x + again.w * .2f;
    const float down_y = a.state.viewport.y + again.y + again.h * .5f;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = down_x,
                                           .y = down_y}));
    shared_reflow_frame(ui, &a, &b, &manager, o, 300);
    assert(manager.dragging && manager.owner == 77);
    if (scrollable) {
        shared_reflow_frame(ui, &a, &b, &manager, o, 0);
        assert(!manager.dragging && a.state.glyph_count == 0);
    } else {
        assert(cui_text_view_set_text(&a.state, text("Replacement document")) == CUI_TEXT_VIEW_OK);
        assert(a.state.glyph_count == 0);
    }
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = down_x + 35,
                                           .y = down_y}));
    shared_reflow_frame(ui, &a, &b, &manager, o, 300);
    assert(!manager.dragging && !cui_event_consumed(ui, 0));
    assert(a.state.anchor == a.state.cursor && b.state.anchor == b.state.cursor);
    cui_destroy(ui);
}

static bool collapsed_view_image(cui_str uri, cui_bitmap *bitmap, void *user) {
    (void)uri;
    (void)bitmap;
    ++*(unsigned *)user;
    return false;
}

static void test_definite_column_collapse(bool scrollable) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state, text("one two three four five six seven\n\n[Site](https://x.test)\n\n"
                              "![Example](example.png)")) == CUI_TEXT_VIEW_OK);
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = scoped_view_measure});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    const cui_scrollbar_style scrollbar = {.visibility = CUI_SCROLLBAR_HIDDEN};
    unsigned image_calls = 0;
    cui_text_view_options o = cui_text_view_default();
    o.scrollable = scrollable;
    o.height = 200;
    o.scrollbar_style = &scrollbar;
    o.image = collapsed_view_image;
    o.image_user = &image_calls;
    link_observations links = {.ui = ui};
    cui_id link = 0;
    for (unsigned step = 0; step < 6; ++step) {
        const bool collapsed = step == 0 || step == 3;
        const float width = collapsed ? 0 : step == 4 ? 72 : 300;
        assert(cui_begin_frame(ui, 400, 300, .016f));
        const bool gutter_row = step == 3;
        cui_begin_box(ui, 75,
                      (cui_box){.width = gutter_row ? 14 : width + 16,
                                .padding = 8,
                                .row = gutter_row,
                                .gap = gutter_row ? 12 : 0});
        /* Directly exhausted padding on first mount, then a percentage chain
         * collapsed by row padding while a selection is active. */
        if (step != 0)
            cui_begin_box(ui, 76, (cui_box){.width = 1, .width_percent = true});
        assert(cui_text_view_with_link_events(ui, 77, &theme, &f.state, o,
                                              (cui_text_view_link_handler){observe_link, &links}));
        if (step != 0)
            cui_end_box(ui);
        if (gutter_row) {
            cui_begin_box(ui, 78, (cui_box){.width = .5f, .width_percent = true});
            cui_end_box(ui);
        }
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        size_t count;
        const cui_semantic *nodes = cui_semantics(ui, &count);
        if (collapsed) {
            assert(!f.state.selecting && !f.state.dragged && f.state.glyph_count == 0 &&
                   f.state.width == 0 && f.state.viewport.w == 0 && f.state.viewport.h == 0);
            assert(draw.count == 0 && count == 0 && cui_focused(ui) == 0);
            assert(f.state.anchor == (step == 0 ? 0u : 1u) &&
                   f.state.cursor == (step == 0 ? 0u : 7u));
            assert(image_calls == (step == 0 ? 0u : 2u) && links.count == 0);
            if (step == 3) {
                /* Core withdraws targeted accessibility actions for omitted UI.
                 * The view itself did not consume the drag's pointer release. */
                assert(cui_event_consumed(ui, 0) && cui_event_target(ui, 0) == 0);
                assert(!cui_event_consumed(ui, 1));
            }
            continue;
        }
        assert(f.state.width == width && f.state.viewport.w == width);
        if (step == 1) {
            assert(f.glyphs[8].bounds.y == 0);
            for (size_t i = 0; i < count; ++i)
                if (nodes[i].role == CUI_ROLE_LINK)
                    link = nodes[i].id;
            assert(link);
            const cui_rect glyph = f.glyphs[0].bounds;
            const float x = f.state.viewport.x + glyph.x + 1;
            const float y = f.state.viewport.y + glyph.y + 2;
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                                   .pointer_button = CUI_POINTER_PRIMARY,
                                                   .x = x,
                                                   .y = y}));
        } else if (step == 2) {
            assert(f.state.selecting && cui_text_view_select(&f.state, 1, 7));
            cui_focus(ui, link);
            assert(cui_focused(ui) == link);
            assert(cui_queue_accessibility_action(ui, link, CUI_ACCESSIBILITY_ACTIVATE));
            link_pointer(ui, cui_bounds(ui, link), CUI_EVENT_POINTER_UP, CUI_POINTER_PRIMARY);
        } else if (step == 4) {
            assert(f.glyphs[8].bounds.y > 0 && !f.state.selecting);
            assert(f.state.anchor == 1 && f.state.cursor == 7);
            assert(image_calls == 3 && links.count == 0);
            for (size_t i = 0; i < count; ++i)
                if (nodes[i].role == CUI_ROLE_LINK)
                    link = nodes[i].id;
            assert(cui_queue_accessibility_action(ui, link, CUI_ACCESSIBILITY_ACTIVATE));
        } else
            assert(links.count == 1 && image_calls == 4 && f.glyphs[8].bounds.y == 0);
    }
    cui_destroy(ui);
}

static void test_pointer_selection_during_table_mode_change(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(
        cui_text_view_set_text(
            &f.state, text("| first second third target | remarks |\n| --- | --- |\n| a | b |")) ==
        CUI_TEXT_VIEW_OK);
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = scoped_view_measure});
    assert(ui);
    cui_text_view_options options = cui_text_view_default();
    options.width = 100;
    options.table_mode = CUI_TEXT_VIEW_TABLE_NOWRAP;
    frame(ui, &f, options);
    assert(cui_queue_event(
        ui, (cui_event){
                .type = CUI_EVENT_SCROLL, .x = 20, .y = 10, .dx = -110, .scroll_precise = true}));
    frame(ui, &f, options);
    const float scroll = f.blocks[0].table_scroll.x;
    assert(scroll > 100);
    const cui_text_view_glyph *target = NULL;
    for (size_t i = 0; i < f.state.glyph_count; ++i) {
        const cui_text_view_glyph *glyph = &f.glyphs[i];
        if (glyph->text.begin == sizeof("first second third t") - 1) {
            target = glyph;
            break;
        }
    }
    assert(target);
    const cui_rect r = target->bounds;
    const float x = r.x - scroll + r.w * .25f;
    assert(x > 1 && x < options.width - 1);
    cui_event press = {.type = CUI_EVENT_POINTER_DOWN,
                       .pointer_button = CUI_POINTER_PRIMARY,
                       .click_count = 2,
                       .x = f.state.viewport.x + x,
                       .y = f.state.viewport.y + r.y + r.h * .5f};
    assert(cui_queue_event(ui, press));
    press.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, press));
    options.table_mode = CUI_TEXT_VIEW_TABLE_WRAP;
    frame(ui, &f, options);
    const cui_str selected = cui_text_view_selected_text(&f.state);
    assert(selected.length == 6 && !memcmp(selected.data, "target", 6));
    assert(f.blocks[0].bounds.y == f.blocks[0].table_frame.y);
    assert(cui_focused(ui) == 77 && cui_event_consumed(ui, 1));
    cui_destroy(ui);
}

static void test_scoped_typography_and_definite_width(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(
               &f.state, text("## Heading\n\nOrdinary body text that wraps in the smaller view.\n\n"
                              "1. **Bold** *em* `code`\n\n[Guide](https://example.com)")) ==
           CUI_TEXT_VIEW_OK);
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = scoped_view_measure});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    cui_text_defaults_v2 typography = {
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_FONT_SIZE |
                  CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_COLOR,
        .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_LIGHT},
        .font_size = 18,
        .line_height = 28,
        .color = {61, 20, 110, 255}};
    const float widths[] = {260, 122, 260, 260};
    float wide_height = 0;
    cui_text_view_options options = cui_text_view_default();
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        const bool heavy = i >= 2;
        typography.style.weight = heavy ? CUI_TEXT_WEIGHT_BLACK : CUI_TEXT_WEIGHT_LIGHT;
        const bool explicit_style = i == 3;
        if (explicit_style) {
            options.custom_style = true;
            options.style = cui_text_view_style_from_theme(&theme);
            options.style.font_size = 12;
            options.style.line_height = 19;
            options.style.foreground = (cui_color){90, 20, 110, 255};
        }
        assert(cui_begin_frame(ui, 400, 430, .016f));
        cui_begin_box(ui, 75, (cui_box){.width = widths[i], .fixed_width = true});
        assert(cui_set_text_defaults_v2(ui, typography));
        assert(cui_text_view(ui, 77, &theme, &f.state, options));
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && f.state.width == widths[i]);
        assert(f.state.viewport.w == widths[i] && f.blocks[1].bounds.w == widths[i]);
        const float size = explicit_style ? 12 : 18;
        const float line = explicit_style ? 19 : 28;
        assert(f.blocks[1].bounds.h >= line);
        if (!i)
            wide_height = f.blocks[1].bounds.h;
        if (i == 1)
            assert(f.blocks[1].bounds.h > wide_height);
        if (i == 2)
            assert(f.blocks[1].bounds.h == wide_height);
        const cui_text_view_glyph *body = NULL;
        for (size_t j = 0; j < f.state.glyph_count; ++j)
            if (f.glyphs[j].block == 1) {
                body = &f.glyphs[j];
                break;
            }
        assert(body && body->font_size == size && body->bounds.w == size * .75f);
        assert(body->line_height == line);
        assert(cui_text_view_hit(&f.state, body->bounds.x + 1, body->bounds.y + 1) ==
               body->text.begin);
        if (i == 1)
            continue;
        bool heading = false, strong = false, italic = false, code = false, prefix = false;
        bool link = false, body_paint = false;
        for (size_t j = 0; j < draw.count; ++j) {
            const cui_draw_command *command = &draw.commands[j];
            if (command->type != CUI_DRAW_TEXT)
                continue;
            const cui_str painted = command->text;
            const cui_text_style face = command->text_style;
            if (painted.length == 4 && !memcmp(painted.data, "code", 4)) {
                code = face.monospace && face.family == 0 && face.weight == typography.style.weight;
                continue;
            }
            assert(face.family == 7);
            if (painted.length == 7 && !memcmp(painted.data, "Heading", 7))
                heading = command->font_size == size * 1.5f &&
                          face.weight == (heavy ? CUI_TEXT_WEIGHT_BLACK : CUI_TEXT_WEIGHT_SEMIBOLD);
            if (painted.length == 4 && !memcmp(painted.data, "Bold", 4))
                strong = face.weight == (heavy ? CUI_TEXT_WEIGHT_BLACK : CUI_TEXT_WEIGHT_BOLD);
            if (painted.length == 2 && !memcmp(painted.data, "em", 2))
                italic = face.italic && face.weight == typography.style.weight;
            if (painted.length == 3 && !memcmp(painted.data, "1. ", 3))
                prefix = command->font_size == size && face.weight == typography.style.weight;
            if (painted.length == 5 && !memcmp(painted.data, "Guide", 5))
                link = command->color.r == theme.primary.r;
            if (painted.length >= 8 && !memcmp(painted.data, "Ordinary", 8))
                body_paint = command->font_size == size &&
                             command->color.r == (explicit_style ? 90 : 61) &&
                             face.weight == typography.style.weight;
        }
        assert(heading && strong && italic && code && prefix && link && body_paint);
    }
    cui_destroy(ui);
}

static bool mixed_font_metrics(void *user, float size, cui_text_style face, cui_font_metrics *out) {
    (void)user;
    *out = (cui_font_metrics){size * (face.monospace ? .5f : .75f), size * .25f, size};
    return true;
}
static bool mixed_line_baseline(void *user, cui_str line, float size, float height,
                                cui_text_style face, float *out) {
    assert(line.data && line.length);
    cui_font_metrics metrics;
    assert(mixed_font_metrics(user, size, face, &metrics));
    *out = metrics.ascent + (height > 0 ? (height - metrics.line_height) * .5f : 0);
    return true;
}

static void test_mixed_font_baselines(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("Body `code` tail")) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(&f.state, 5, 9));
    cui_context *ui = cui_create((cui_config){.max_elements = 512,
                                              .font_metrics = mixed_font_metrics,
                                              .measure_styled = scoped_view_measure});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    cui_text_view_options options = cui_text_view_default();
    options.width = 240;
    options.custom_style = true;
    options.style = cui_text_view_style_from_theme(&theme);
    options.style.font_size = 20;
    options.style.line_height = 26;

    for (unsigned pass = 0; pass < 3; ++pass) {
        const bool aligned = pass == 1;
        assert(cui_set_text_line_baseline_provider(ui, aligned ? mixed_line_baseline : NULL));
        float ignored = 167;
        assert(!cui_measure_text_line_baseline(ui, text("a\nb"), 20, 26, (cui_text_style){0},
                                               &ignored));
        assert(ignored == 167);

        assert(cui_begin_frame(ui, 300, 180, .016f));
        assert(!cui_set_text_line_baseline_provider(ui, NULL));
        assert(cui_text_view_with_code_family_v1(ui, 77, &theme, &f.state, options, 9,
                                                 (cui_text_view_link_handler){0}));
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(f.glyphs[0].bounds.y == f.glyphs[5].bounds.y);
        assert(f.glyphs[0].bounds.h == 26 && f.glyphs[5].bounds.h == 26);
        assert(cui_text_view_hit(&f.state, f.glyphs[5].bounds.x + 1, f.glyphs[5].bounds.y + 1) ==
               5);

        float body = NAN, code = NAN;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *paint = &draw.commands[i];
            if (paint->type != CUI_DRAW_TEXT)
                continue;
            float baseline;
            assert(mixed_line_baseline(NULL, paint->text, paint->font_size, 0, paint->text_style,
                                       &baseline));
            baseline += paint->bounds.y;
            if (paint->text.length >= 4 && !memcmp(paint->text.data, "Body", 4))
                body = baseline;
            if (paint->text.length == 4 && !memcmp(paint->text.data, "code", 4))
                code = baseline;
        }
        assert(isfinite(body) && isfinite(code));
        assert(aligned ? fabsf(body - code) < .02f : body - code > 1);
        const cui_str selected = cui_text_view_selected_text(&f.state);
        assert(selected.length == 4 && !memcmp(selected.data, "code", 4));
    }
    cui_destroy(ui);
}

static void test_code_family(void) {
    static fixture f;
    setup(&f, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&f.state, text("Body `sampleId` tail\n\n```c\nformat\n```")) ==
           CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(&f.state, 5, 13));
    cui_context *ui =
        cui_create((cui_config){.max_elements = 512, .measure_styled = scoped_view_measure});
    assert(ui);
    const cui_theme theme = cui_theme_light();
    cui_text_view_options options = cui_text_view_default();
    options.width = 132;
    float original_row = 0;
    for (unsigned i = 0; i < 3; ++i) {
        const uint32_t family = i == 1 ? 9 : 0;
        assert(cui_begin_frame(ui, 240, 240, 0));
        cui_begin_box(ui, 76, (cui_box){0});
        assert(cui_set_text_defaults_v2(
            ui,
            (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE,
                                   .style = {.family = 7},
                                   .font_size = 16}));
        if (!i)
            assert(cui_text_view(ui, 77, &theme, &f.state, options));
        else
            assert(cui_text_view_with_code_family_v1(ui, 77, &theme, &f.state, options, family,
                                                     (cui_text_view_link_handler){0}));
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        unsigned code_runs = 0;
        for (size_t j = 0; j < draw.count; ++j) {
            const cui_draw_command *command = &draw.commands[j];
            if (command->type != CUI_DRAW_TEXT)
                continue;
            if ((command->text.length == 8 && !memcmp(command->text.data, "sampleId", 8)) ||
                (command->text.length == 6 && !memcmp(command->text.data, "format", 6))) {
                assert(command->text_style.monospace && command->text_style.family == family);
                assert(command->bounds.w ==
                       command->text.length * command->font_size * (family ? .875f : .5f));
                ++code_runs;
            } else
                assert(command->text_style.family == 7 && !command->text_style.monospace);
        }
        assert(code_runs == 2);
        const cui_text_view_glyph *code = &f.glyphs[5];
        assert(code->text.begin == 5 && (code->flags & CUI_TEXT_VIEW_CODE));
        assert(cui_text_view_hit(&f.state, code->bounds.x + 1, code->bounds.y + 1) == 5);
        if (!i)
            original_row = code->line_top;
        assert(family ? code->line_top > original_row : code->line_top == original_row);
        const cui_str selection = cui_text_view_selected_text(&f.state);
        assert(selection.length == 8 && !memcmp(selection.data, "sampleId", 8));
    }
    cui_destroy(ui);
}
#endif
int main(void) {
    test_format_switch();
    test_multi_click_ranges();
    test_grapheme_wrap_and_hit();
    test_wrap_across_inline_styles();
    test_unicode_line_separators();
    test_document_plain_copy();
    test_shared_disjoint_cells();
    test_shared_selection_model();
    test_image_source_boundaries();
    test_image_plain_copy();
    test_markdown_html_image_model();
    test_root_html_image_object();
    test_html_image_dimensions();
    test_html_inline_image_model();
    test_image_only_table_copy();
    test_linked_image_model();
    test_inline_image_objects();
    test_image_font_metrics();
    test_markdown();
    test_unicode_ranges_and_stream();
    test_stream_motion_policy();
    test_stream_stagger_utf8_and_leaf_limits();
    test_html();
    test_source_copy();
    test_proportional_table_defaults();
    test_adaptive_table_model();
    test_task_list_model();
    test_resource_decoding();
    test_nested_list_model();
    test_list_continuations();
    test_setext_headings();
    test_nested_list_continuations();
    test_nested_fenced_continuation();
    test_first_list_fence();
    test_list_nonparagraph_blocks();
    test_quote_paragraph_lines();
    test_list_image_structure();
    test_nested_table_structure();
    test_first_list_table();
    test_fenced_code_content();
    test_table_copy_alignment();
    test_paragraphs_and_numbered_markers();
    test_bounded_parser();
    test_table_highlight_edits_and_nested_html();
#ifndef CUI_TEXT_VIEW_BASE_ONLY
    test_styled_stream_motion();
    test_styled_selection();
    test_selection_preserves_text_runs();
    test_scoped_typography_and_definite_width();
    test_code_family();
    test_mixed_font_baselines();
    test_pointer_selection_during_reflow();
    test_scroll_anchor_across_width_changes();
    test_active_drag_during_reflow(false);
    test_active_drag_during_reflow(true);
    test_active_shared_drag_during_reflow(false);
    test_active_shared_drag_during_reflow(true);
    test_definite_column_collapse(false);
    test_definite_column_collapse(true);
    test_pointer_selection_during_table_mode_change();
    test_styled_multi_click();
    test_styled_grapheme_selection();
    test_document_plain_clipboard();
    test_shared_disjoint_cells_paint();
    test_shared_selection_events();
    test_shared_multi_click();
    test_shared_touch_selection();
    test_image_plain_clipboard();
    test_standalone_markdown_object();
    test_linked_image_paint();
    test_mixed_image_link(CUI_TEXT_VIEW_MARKDOWN);
    test_mixed_image_link(CUI_TEXT_VIEW_HTML);
    test_markdown_html_image_paint();
    test_html_sized_image_paint();
    test_html_inline_image_paint();
    test_inline_image_heading_metrics();
    test_inline_image_paint();
    test_reverse_inline_image_selection();
    test_image_metric_paint();
    test_callback_contracts();
    test_link_events();
    test_links_and_images();
    test_theme_scroll_and_reveal();
    test_keyboard_scroll_with_hidden_bar();
    test_action_composition();
    test_table_edges_and_clip();
    test_horizontal_table_interaction();
    test_table_scrollbar_skin();
    test_passive_task_paint();
    test_decoded_resource_callbacks();
    test_nested_list_paint();
    test_list_continuation_paint();
    test_nested_continuation_paint();
    test_nested_fenced_paint();
    test_first_list_fence_paint();
    test_list_nonparagraph_paint();
    test_quote_paragraph_paint();
    test_list_image_paint();
    test_list_marker_inline_image_alignment();
    test_wrapped_link_decoration_ids();
    test_nested_table_paint();
    test_first_list_table_paint();
    test_horizontal_table_gesture();
#endif
    return 0;
}
