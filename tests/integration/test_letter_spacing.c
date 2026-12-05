/* SPDX-License-Identifier: MIT */
#include "../../src/components/cui_control_width_internal.h"
#include "../../src/components/cui_kbd_layout_internal.h"
#include "../../src/components/cui_status_internal.h"
#include "../../src/core/cui_text_paint_internal.h"
#include "cui/cui_components.h"
#include "cui/cui_content.h"
#include "cui/cui_numeric.h"
#include "cui/cui_software.h"
#include "cui/cui_text_view.h"
#include "cui/cui_textarea.h"
#include "cui/cui_typography.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static cui_text_style tracking(float value) {
    return (cui_text_style){.letter_spacing = value};
}
static cui_text_layout *layout(cui_font *font, const char *text, float spacing) {
    cui_text_layout *result = NULL;
    assert(cui_font_layout_line(font, cui_string(text), 32, tracking(spacing), CUI_BIDI_AUTO_LTR, 0,
                                SIZE_MAX, NULL, &result) == CUI_TEXT_LAYOUT_OK);
    return result;
}
static void clusters(cui_font *font, const char *text) {
    cui_text_layout *plain = layout(font, text, 0);
    cui_text_layout_view a;
    assert(cui_text_layout_get(plain, &a));
    size_t eligible = 0;
    float min_advance = 10000;
    for (size_t i = 0; i < a.cluster_count; ++i) {
        float advance = a.clusters[i].right - a.clusters[i].left;
        if (advance > 0) {
            ++eligible;
            min_advance = fminf(min_advance, advance);
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        float gap = pass ? -fminf(1, min_advance / 2) : 3;
        cui_text_layout *spaced = layout(font, text, gap);
        cui_text_layout_view b;
        assert(cui_text_layout_get(spaced, &b));
        assert(a.glyph_count == b.glyph_count && a.cluster_count == b.cluster_count);
        assert(a.run_count == b.run_count && a.height == b.height);
        assert(fabsf(b.width - (a.width + (eligible ? eligible - 1 : 0) * gap)) < .001f);
        float shift = 0;
        size_t remaining = eligible;
        for (size_t i = 0; i < a.cluster_count; ++i) {
            const cui_text_cluster *x = &a.clusters[i], *y = &b.clusters[i];
            bool eligible_cluster = x->right > x->left;
            float add = eligible_cluster && --remaining ? gap : 0;
            assert(x->byte_start == y->byte_start && x->byte_end == y->byte_end);
            assert(fabsf(y->left - (x->left + shift)) < .001f);
            assert(fabsf(y->right - (x->right + shift + add)) < .001f);
            assert(y->right >= y->left);
            for (size_t j = 0; j < x->glyph_count; ++j) {
                size_t k = x->glyph_start + j;
                assert(a.glyphs[k].glyph_id == b.glyphs[k].glyph_id);
                assert(a.glyphs[k].cluster_byte == b.glyphs[k].cluster_byte);
                assert(a.glyphs[k].y == b.glyphs[k].y);
                assert(fabsf(b.glyphs[k].x - (a.glyphs[k].x + shift)) < .001f);
            }
            cui_text_caret carets[4], hit;
            size_t count;
            assert(cui_text_layout_carets(spaced, y->byte_start, carets, 4, &count) ==
                   CUI_TEXT_LAYOUT_OK);
            for (size_t j = 0; j < count; ++j) {
                assert(cui_text_layout_hit_test(spaced, carets[j].x, 0, carets[j].affinity, &hit) ==
                       CUI_TEXT_LAYOUT_OK);
                assert(fabsf(hit.x - carets[j].x) < .001f);
            }
            shift += add;
        }
        cui_text_selection_rect rects[64];
        size_t count;
        assert(cui_text_layout_selection(spaced, 0, strlen(text), rects, 64, &count) ==
               CUI_TEXT_LAYOUT_OK);
        float sum = 0;
        for (size_t i = 0; i < count; ++i)
            sum += rects[i].bounds.w;
        assert(fabsf(sum - b.width) < .01f);
        cui_size measured = cui_font_measure_styled(font, cui_string(text), 32, tracking(gap));
        assert(fabsf(measured.width - b.width) < .001f);
        cui_text_layout_destroy(spaced);
    }
    cui_text_layout_destroy(plain);
}
static cui_config config(cui_font *font) {
    return (cui_config){.max_elements = 256,
                        .max_commands = 512,
                        .frame_bytes = 65536,
                        .measure_styled = cui_font_measure_styled,
                        .measure_user = font,
                        .text_geometry = cui_font_text_geometry,
                        .text_geometry_line = cui_font_text_geometry_line,
                        .text_capabilities = cui_font_text_capabilities()};
}
typedef struct {
    char source[64], rendered[64];
    cui_text_view_mapping mapping[64];
    cui_text_view_span spans[8];
    cui_text_view_block blocks[8];
    cui_text_view_glyph glyphs[32];
} text_view_buffers;

static void init_text_view(cui_text_view_state *view, text_view_buffers *buffers,
                           cui_text_view_format format) {
    assert(
        cui_text_view_init(view,
                           (cui_text_view_workspace){.source = buffers->source,
                                                     .source_capacity = sizeof buffers->source,
                                                     .rendered = buffers->rendered,
                                                     .rendered_capacity = sizeof buffers->rendered,
                                                     .mapping = buffers->mapping,
                                                     .mapping_capacity = 64,
                                                     .spans = buffers->spans,
                                                     .span_capacity = 8,
                                                     .blocks = buffers->blocks,
                                                     .block_capacity = 8,
                                                     .glyphs = buffers->glyphs,
                                                     .glyph_capacity = 32},
                           format));
}
static cui_draw_list draw_text_view_options(cui_context *ui, cui_text_view_state *view,
                                            const cui_theme *theme, float width, float spacing,
                                            cui_text_view_options options) {
    assert(cui_begin_frame(ui, width + 40, 120, 0));
    cui_begin_box(ui, 1, (cui_box){0});
    assert(cui_set_text_defaults_v2(
        ui, (cui_text_defaults_v2){.fields =
                                       CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LETTER_SPACING,
                                   .font_size = 32,
                                   .style.letter_spacing = spacing}));
    options.width = width;
    options.height = 80;
    assert(cui_text_view(ui, 2, theme, view, options));
    cui_end_box(ui);
    cui_draw_list draws = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return draws;
}
static cui_draw_list draw_text_view(cui_context *ui, cui_text_view_state *view,
                                    const cui_theme *theme, float width, float spacing) {
    return draw_text_view_options(ui, view, theme, width, spacing, cui_text_view_default());
}
static void rtl_text_view(cui_font *font) {
    const char sample[] = "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85";
    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_MARKDOWN);
    const cui_text_view_glyph *glyphs = buffers.glyphs;
    char markdown[64];
    int length = snprintf(markdown, sizeof markdown, "[%s](https://example.test/)", sample);
    assert(length > 0 && (size_t)length < sizeof markdown);
    assert(cui_text_view_set_text(&view, cui_string(markdown)) == CUI_TEXT_VIEW_OK);
    cui_theme theme = cui_theme_light();
    for (int pass = 0; pass < 2; ++pass) {
        float spacing = pass ? -1 : 3;
        cui_text_layout *shaped = layout(font, sample, spacing);
        cui_text_selection_rect rects[8];
        size_t count = 0;
        assert(cui_text_layout_selection(shaped, 0, sizeof sample - 1, rects, 8, &count) ==
               CUI_TEXT_LAYOUT_OK);
        assert(count >= 2 && rects[0].byte_start > rects[count - 1].byte_start);
        const size_t selected = rects[1].byte_start;
        (void)cui_text_view_select(&view, selected, selected + 2);
        assert(view.anchor == selected && view.cursor == selected + 2);
        cui_draw_list draws = draw_text_view(ui, &view, &theme, 200, spacing);
        assert(view.glyph_count == count);
        for (size_t i = 0; i < count; ++i) {
            const cui_text_selection_rect *r = &rects[count - i - 1];
            const cui_text_view_glyph *g = &glyphs[i];
            const cui_rect b = g->bounds;
            assert(g->text.begin == r->byte_start && g->text.end == r->byte_end);
            assert(fabsf(b.x - r->bounds.x) < .05f && fabsf(b.w - r->bounds.w) < .05f);
            assert(cui_text_view_hit(&view, b.x + b.w * .25f, b.y + 2) == r->byte_end);
            assert(cui_text_view_hit(&view, b.x + b.w * .75f, b.y + 2) == r->byte_start);
        }
        const cui_str copy = cui_text_view_selected_text(&view);
        assert(copy.length == 2 && !memcmp(copy.data, sample + selected, copy.length));
        size_t text = 0, selection = 0;
        for (size_t i = 0; i < draws.count; ++i) {
            const cui_draw_command *draw = &draws.commands[i];
            if (draw->type == CUI_DRAW_TEXT && draw->text.length == sizeof sample - 1) {
                assert(!memcmp(draw->text.data, sample, draw->text.length));
                assert(fabsf(draw->bounds.x - view.viewport.x) < .05f);
                ++text;
            }
            if (draw->type == CUI_DRAW_RECT &&
                !memcmp(&draw->color, &theme.selection, sizeof theme.selection)) {
                assert(fabsf(draw->bounds.x - view.viewport.x - rects[1].bounds.x) < .05f);
                assert(fabsf(draw->bounds.w - rects[1].bounds.w) < .05f);
                ++selection;
            }
        }
        assert(text == 1 && selection == 1);
        size_t semantic_count = 0, links = 0;
        const cui_semantic *semantics = cui_semantics(ui, &semantic_count);
        const float right = rects[count - 1].bounds.x + rects[count - 1].bounds.w;
        for (size_t i = 0; i < semantic_count; ++i) {
            if (semantics[i].role != CUI_ROLE_LINK)
                continue;
            const cui_rect b = semantics[i].bounds;
            assert(semantics[i].name.length == sizeof sample - 1);
            assert(!memcmp(semantics[i].name.data, sample, sizeof sample - 1));
            assert(fabsf(b.x - view.viewport.x) < .05f && fabsf(b.w - right) < .05f);
            ++links;
        }
        assert(links == 1);
        cui_text_layout_destroy(shaped);
    }
    cui_text_view_selection selection;
    cui_text_view_selection_member member[1];
    assert(cui_text_view_selection_init(&selection, member, 1));
    assert(cui_text_view_selection_register(
        &selection,
        (cui_text_view_selection_member){.id = 2, .state = &view, .scope = 1, .enabled = true}));
    const cui_rect first = glyphs[0].bounds, last = glyphs[view.glyph_count - 1].bounds;
    const float right = view.viewport.x + first.x + first.w * .75f;
    const float left = view.viewport.x + last.x + last.w * .25f;
    const float top = view.viewport.y + first.y + 2;
    assert(cui_text_view_selection_project(&selection, 1, right, top, left, top + 1));
    assert(view.anchor == 0 && view.cursor == sizeof sample - 1);
    assert(cui_text_view_selection_project(&selection, 1, left, top, right, top + 1));
    assert(view.cursor == 0 && view.anchor == sizeof sample - 1);
    cui_destroy(ui);
}
static void mixed_text_view(cui_font *font) {
    const char sample[] = "abc \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 12";
    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_PLAIN);
    assert(cui_text_view_set_text(&view, cui_string(sample)) == CUI_TEXT_VIEW_OK);
    cui_text_layout *shaped = layout(font, sample, 3);
    cui_text_layout_view shaped_view;
    assert(cui_text_layout_get(shaped, &shaped_view));
    cui_text_selection_rect cells[32];
    size_t count = 0;
    assert(cui_text_layout_selection(shaped, 0, sizeof sample - 1, cells, 32, &count) ==
           CUI_TEXT_LAYOUT_OK);
    size_t arabic = 0;
    while (arabic < count && cells[arabic].byte_start != 4)
        ++arabic;
    assert(arabic < count);
    const size_t selected_end = cells[arabic].byte_end;
    assert(cui_text_view_select(&view, 0, selected_end));
    const cui_theme theme = cui_theme_light();
    cui_draw_list draws = draw_text_view(ui, &view, &theme, 370, 3);
    assert(view.glyph_count == count);
    const float top = buffers.glyphs[0].bounds.y + 2;
    size_t painted_text = 0, fragments = 0;
    for (size_t i = 0; i < draws.count; ++i) {
        const cui_draw_command *d = &draws.commands[i];
        if (d->type == CUI_DRAW_TEXT) {
            assert(d->text.length == sizeof sample - 1);
            assert(!memcmp(d->text.data, sample, d->text.length));
            assert(fabsf(d->bounds.x - view.viewport.x) < .05f);
            ++painted_text;
        } else if (d->type == CUI_DRAW_RECT &&
                   !memcmp(&d->color, &theme.selection, sizeof theme.selection)) {
            ++fragments;
        }
    }
    assert(painted_text == 1);
    for (size_t i = 0; i < count; ++i) {
        const cui_text_selection_rect cell = cells[i];
        const float center = cell.bounds.x + cell.bounds.w * .5f + view.viewport.x;
        size_t hits = 0;
        for (size_t j = 0; j < draws.count; ++j) {
            const cui_draw_command *d = &draws.commands[j];
            if (d->type == CUI_DRAW_RECT &&
                !memcmp(&d->color, &theme.selection, sizeof theme.selection) &&
                center >= d->bounds.x && center < d->bounds.x + d->bounds.w)
                ++hits;
        }
        assert(hits == (cell.byte_end <= selected_end ? 1u : 0u));
        const float left = cell.bounds.x + cell.bounds.w * .25f;
        const float right = cell.bounds.x + cell.bounds.w * .75f;
        assert(cell.run_index < shaped_view.run_count);
        const bool rtl = (shaped_view.runs[cell.run_index].level & 1) != 0;
        assert(cui_text_view_hit(&view, left, top) == (rtl ? cell.byte_end : cell.byte_start));
        assert(cui_text_view_hit(&view, right, top) == (rtl ? cell.byte_start : cell.byte_end));
    }
    assert(fragments == 2);
    const float left = cells[0].bounds.x + cells[0].bounds.w * .25f;
    const float end = cells[arabic].bounds.x + cells[arabic].bounds.w * .25f;
    assert(cui_text_view_hit(&view, left, top) == 0);
    assert(cui_text_view_hit(&view, end, top) == selected_end);
    cui_text_view_selection selection;
    cui_text_view_selection_member member[1];
    assert(cui_text_view_selection_init(&selection, member, 1));
    assert(cui_text_view_selection_register(
        &selection,
        (cui_text_view_selection_member){.id = 2, .state = &view, .scope = 1, .enabled = true}));
    assert(cui_text_view_selection_project(&selection, 1, view.viewport.x + left,
                                           view.viewport.y + top, view.viewport.x + end,
                                           view.viewport.y + top));
    assert(view.anchor == 0 && view.cursor == selected_end);
    const cui_str copy = cui_text_view_selected_text(&view);
    assert(copy.length == selected_end && !memcmp(copy.data, sample, copy.length));
    cui_text_view_selection_clear(&selection);
    const cui_event events[] = {
        {.type = CUI_EVENT_POINTER_DOWN,
         .pointer_button = CUI_POINTER_PRIMARY,
         .x = view.viewport.x + end,
         .y = view.viewport.y + top},
        {.type = CUI_EVENT_POINTER_MOVE, .x = view.viewport.x + left, .y = view.viewport.y + top},
        {.type = CUI_EVENT_POINTER_UP,
         .pointer_button = CUI_POINTER_PRIMARY,
         .x = view.viewport.x + left,
         .y = view.viewport.y + top},
    };
    for (size_t i = 0; i < sizeof events / sizeof events[0]; ++i)
        assert(cui_queue_event(ui, events[i]));
    (void)draw_text_view(ui, &view, &theme, 370, 3);
    assert(view.anchor == selected_end && view.cursor == 0);
    cui_text_layout_destroy(shaped);
    cui_destroy(ui);
}
static const cui_text_view_glyph *text_view_cell(const cui_text_view_state *view, size_t byte) {
    for (size_t i = 0; i < view->glyph_count; ++i) {
        const cui_text_view_glyph *cell = &view->workspace.glyphs[i];
        if (cell->text.begin == byte)
            return cell;
    }
    assert(!"Expected text cell at a rendered byte boundary");
    return NULL;
}

static void assert_text_view_drag_paint(cui_draw_list draws, const cui_text_view_state *view,
                                        const cui_theme *theme, size_t begin, size_t end) {
    const cui_str copy = cui_text_view_selected_text(view);
    const cui_str text = cui_text_view_rendered_text(view);
    assert(copy.length == end - begin && !memcmp(copy.data, text.data + begin, copy.length));
    char buffer[64];
    size_t length = 0;
    assert(cui_text_view_copy_document_selection(view, CUI_TEXT_VIEW_COPY_PLAIN, buffer,
                                                 sizeof buffer, &length) == CUI_TEXT_VIEW_OK);
    assert(length == copy.length + 1 && !memcmp(buffer, copy.data, copy.length) &&
           buffer[copy.length] == '\n');
    for (size_t i = 0; i < view->glyph_count; ++i) {
        const cui_text_view_glyph *g = &view->workspace.glyphs[i];
        const float x = view->viewport.x + g->bounds.x + g->bounds.w * .5f;
        const float y = view->viewport.y + g->bounds.y + g->bounds.h * .5f;
        unsigned hits = 0;
        for (size_t j = 0; j < draws.count; ++j) {
            const cui_draw_command *draw = &draws.commands[j];
            if (draw->type == CUI_DRAW_RECT &&
                !memcmp(&draw->color, &theme->selection, sizeof theme->selection) &&
                x >= draw->bounds.x && x < draw->bounds.x + draw->bounds.w && y >= draw->bounds.y &&
                y < draw->bounds.y + draw->bounds.h)
                ++hits;
        }
        assert(hits == (g->text.begin < end && g->text.end > begin ? 1u : 0u));
    }
}

static void styled_directional_text_view_drag(cui_font *font) {
    const char sample[] = "ab **\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85** tail";
    const size_t rtl_start = sizeof "ab " - 1;
    const size_t tail_second = sizeof "ab \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 t" - 1;
    const cui_theme theme = cui_theme_light();
    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&view, cui_string(sample)) == CUI_TEXT_VIEW_OK);
    (void)draw_text_view(ui, &view, &theme, 300, 0);
    const cui_text_view_glyph *prefix = text_view_cell(&view, 1);
    const cui_text_view_glyph *rtl = text_view_cell(&view, rtl_start);
    assert(rtl->flags & CUI_TEXT_VIEW_GLYPH_RTL);
    assert(rtl->flags & CUI_TEXT_VIEW_BOLD);
    assert(prefix->span != rtl->span && prefix->line_top == rtl->line_top);
    const float prefix_x = view.viewport.x + prefix->bounds.x + prefix->bounds.w * .75f;
    const float rtl_x = view.viewport.x + rtl->bounds.x + rtl->bounds.w * .75f;
    const float y = view.viewport.y + rtl->bounds.y + 4;
    const float resized_width = text_view_cell(&view, tail_second)->bounds.x;

    /* Moving visually through the bold word ends on its logical leading edge. */
    cui_text_view_selection selection;
    cui_text_view_selection_member member[1];
    assert(cui_text_view_selection_init(&selection, member, 1));
    assert(cui_text_view_selection_register(
        &selection,
        (cui_text_view_selection_member){.id = 2, .state = &view, .scope = 1, .enabled = true}));
    assert(cui_text_view_selection_project(&selection, 1, prefix_x, y, rtl_x, y));
    assert(view.anchor == 2 && view.cursor == rtl_start);
    cui_draw_list draws = draw_text_view(ui, &view, &theme, 300, 0);
    assert_text_view_drag_paint(draws, &view, &theme, 2, rtl_start);
    assert(cui_text_view_selection_project(&selection, 1, rtl_x, y, prefix_x, y));
    assert(view.anchor == rtl_start && view.cursor == 2);
    cui_text_view_selection_clear(&selection);

    /* Press against the wide layout, keep holding across reflow, then release
     * within a Latin cluster on a later line. */
    const size_t rtl_end = rtl->text.end;
    assert(
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                        .pointer_button = CUI_POINTER_PRIMARY,
                                        .x = view.viewport.x + rtl->bounds.x + rtl->bounds.w * .25f,
                                        .y = y}));
    (void)draw_text_view(ui, &view, &theme, resized_width, 0);
    assert(view.selecting && view.anchor == rtl_end);
    rtl = text_view_cell(&view, rtl_start);
    const cui_text_view_glyph *tail = text_view_cell(&view, tail_second);
    assert(rtl->line_top < tail->line_top);
    const size_t tail_end = tail->text.end;
    const float tail_x = view.viewport.x + tail->bounds.x + tail->bounds.w * .75f;
    const float tail_y = view.viewport.y + tail->bounds.y + 4;
    assert(
        cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = tail_x, .y = tail_y}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = tail_x,
                                           .y = tail_y}));
    draws = draw_text_view(ui, &view, &theme, resized_width, 0);
    assert(!view.selecting && view.anchor == rtl_end && view.cursor == tail_end);
    assert_text_view_drag_paint(draws, &view, &theme, rtl_end, tail_end);
    cui_destroy(ui);
}

static void bidi_text_view_drag_across_blocks(cui_font *font) {
    const char text[] = "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85\n\n**Middle**\n\nFinish";
    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&view, cui_string(text)) == CUI_TEXT_VIEW_OK);
    assert(view.block_count == 3);
    const cui_theme theme = cui_theme_light();
    cui_text_view_options options = cui_text_view_default();
    options.custom_style = true;
    options.style = cui_text_view_style_from_theme(&theme);
    options.style.font_size = 32;
    options.style.line_height = 24;
    options.style.paragraph_gap = 5;
    (void)draw_text_view_options(ui, &view, &theme, 270, 0, options);

    const cui_text_view_glyph *first = text_view_cell(&view, 0);
    const cui_text_view_range finish = view.workspace.blocks[2].text;
    const cui_text_view_glyph *last = text_view_cell(&view, finish.begin + 1);
    const size_t begin = first->text.end, end = last->text.end;
    assert(first->block == 0 && last->block == 2 && (first->flags & CUI_TEXT_VIEW_GLYPH_RTL));
    float ax = view.viewport.x + first->bounds.x + first->bounds.w * .25f;
    float ay = view.viewport.y + first->bounds.y + 4;
    float bx = view.viewport.x + last->bounds.x + last->bounds.w * .75f;
    float by = view.viewport.y + last->bounds.y + 4;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = ax,
                                           .y = ay}));
    (void)draw_text_view_options(ui, &view, &theme, 270, 0, options);
    assert(view.selecting && view.anchor == begin);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = bx, .y = by}));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP,
                                           .pointer_button = CUI_POINTER_PRIMARY,
                                           .x = bx,
                                           .y = by}));
    cui_draw_list draws = draw_text_view_options(ui, &view, &theme, 270, 0, options);
    assert(!view.selecting && view.anchor == begin && view.cursor == end);
    assert_text_view_drag_paint(draws, &view, &theme, begin, end);

    /* Starting on a line's right gutter resolves to its visible trailing
     * edge. The far end still uses the pressed side of the Arabic cluster. */
    const float gutter = view.viewport.x + view.viewport.w - 4;
    cui_text_view_selection selection;
    cui_text_view_selection_member member[1];
    assert(cui_text_view_selection_init(&selection, member, 1));
    assert(cui_text_view_selection_register(
        &selection,
        (cui_text_view_selection_member){.id = 2, .state = &view, .scope = 1, .enabled = true}));
    assert(cui_text_view_selection_project(&selection, 1, gutter, by, ax, ay));
    assert(view.anchor == finish.end && view.cursor == begin);
    draws = draw_text_view_options(ui, &view, &theme, 270, 0, options);
    assert_text_view_drag_paint(draws, &view, &theme, begin, finish.end);
    assert(cui_text_view_selection_project(&selection, 1, gutter, ay, bx, by));
    assert(view.anchor == 0 && view.cursor == end);
    draws = draw_text_view_options(ui, &view, &theme, 270, 0, options);
    assert_text_view_drag_paint(draws, &view, &theme, 0, end);
    cui_destroy(ui);
}

static cui_draw_list draw_stacked_text_views(cui_context *ui, cui_text_view_state *views,
                                             const cui_theme *theme,
                                             cui_text_view_selection *selection) {
    assert(cui_begin_frame(ui, 310, 240, 0));
    assert(cui_begin_focus_scope(ui, 900, true));
    cui_text_view_options options = cui_text_view_default();
    options.width = 270;
    options.height = 52;
    options.custom_style = true;
    options.style = cui_text_view_style_from_theme(theme);
    options.style.font_size = 32;
    (void)cui_text_view_selection_update(ui, selection, options);
    options.shared_selection = selection;
    cui_begin_box(ui, 1, (cui_box){.width = 270, .gap = 20});
    for (size_t i = 0; i < 3; ++i)
        assert(cui_text_view(ui, 2 + i, theme, &views[i], options));
    cui_end_box(ui);
    cui_end_focus_scope(ui);
    cui_draw_list draws = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return draws;
}

static void bidi_text_view_drag_between_views(cui_font *font) {
    const char arabic[] = "سلام";
    const char *contents[] = {arabic, "Middle", "Finish"};
    const cui_theme theme = cui_theme_light();
    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers[3];
    cui_text_view_state views[3];
    cui_text_view_selection selection;
    cui_text_view_selection_member members[3];
    assert(cui_text_view_selection_init(&selection, members, 3));
    for (size_t i = 0; i < 3; ++i) {
        init_text_view(&views[i], &buffers[i], CUI_TEXT_VIEW_PLAIN);
        assert(cui_text_view_set_text(&views[i], cui_string(contents[i])) == CUI_TEXT_VIEW_OK);
    }
    /* Copy order is explicit and independent of insertion order and drag direction. */
    for (size_t i = 3; i-- > 0;)
        assert(cui_text_view_selection_register(
            &selection, (cui_text_view_selection_member){.id = 2 + i,
                                                         .state = &views[i],
                                                         .scope = 900,
                                                         .document_order = i,
                                                         .enabled = true}));
    (void)draw_stacked_text_views(ui, views, &theme, &selection);
    const cui_text_view_glyph *rtl = text_view_cell(&views[0], 0);
    const cui_text_view_glyph *latin = text_view_cell(&views[2], 1);
    assert(rtl->flags & CUI_TEXT_VIEW_GLYPH_RTL);
    assert(views[0].viewport.y + views[0].viewport.h < views[2].viewport.y);
    const size_t begin = rtl->text.end, end = latin->text.end;
    const float ax = views[0].viewport.x + rtl->bounds.x + rtl->bounds.w * .25f;
    const float ay = views[0].viewport.y + rtl->bounds.y + rtl->bounds.h * .5f;
    const float bx = views[2].viewport.x + latin->bounds.x + latin->bounds.w * .75f;
    const float by = views[2].viewport.y + latin->bounds.y + latin->bounds.h * .5f;
    for (int reverse = 0; reverse < 2; ++reverse) {
        cui_event pointer = {.type = CUI_EVENT_POINTER_DOWN,
                             .pointer_button = CUI_POINTER_PRIMARY,
                             .x = reverse ? bx : ax,
                             .y = reverse ? by : ay};
        assert(cui_queue_event(ui, pointer));
        (void)draw_stacked_text_views(ui, views, &theme, &selection);
        assert(selection.dragging && selection.owner == (reverse ? 4u : 2u));
        pointer.type = CUI_EVENT_POINTER_MOVE;
        pointer.x = reverse ? ax : bx;
        pointer.y = reverse ? ay : by;
        assert(cui_queue_event(ui, pointer));
        cui_draw_list draws = draw_stacked_text_views(ui, views, &theme, &selection);
        assert(selection.dragging && selection.dragged);
        assert_text_view_drag_paint(draws, &views[0], &theme, begin, strlen(arabic));
        assert_text_view_drag_paint(draws, &views[1], &theme, 0, strlen(contents[1]));
        assert_text_view_drag_paint(draws, &views[2], &theme, 0, end);
        pointer.type = CUI_EVENT_POINTER_UP;
        assert(cui_queue_event(ui, pointer));
        (void)draw_stacked_text_views(ui, views, &theme, &selection);
        assert(!selection.dragging && selection.active);
        assert((reverse ? views[0].cursor : views[0].anchor) == begin);
        assert((reverse ? views[2].anchor : views[2].cursor) == end);
        char actual[64], expected[64];
        int written = snprintf(expected, sizeof expected, "%s\n\nMiddle\n\n%.*s\n", arabic + begin,
                               (int)end, contents[2]);
        assert(written > 0 && (size_t)written < sizeof expected);
        assert(cui_text_view_selection_copy(&selection, CUI_TEXT_VIEW_COPY_PLAIN, actual,
                                            sizeof actual, NULL) == CUI_TEXT_VIEW_OK);
        assert(!strcmp(actual, expected));
    }
    /* A gutter hit and a disabled intervening pane also work with explicit projection. */
    const float gutter = views[0].viewport.x + views[0].viewport.w - 1;
    assert(gutter > rtl->bounds.x + rtl->bounds.w + views[0].viewport.x);
    cui_text_view_selection_member middle = members[1];
    middle.enabled = false;
    assert(cui_text_view_selection_register(&selection, middle));
    assert(cui_text_view_selection_project(&selection, 900, gutter, ay, bx, by));
    const cui_draw_list draws = draw_stacked_text_views(ui, views, &theme, &selection);
    assert_text_view_drag_paint(draws, &views[0], &theme, 0, strlen(arabic));
    assert(views[1].anchor == views[1].cursor);
    assert_text_view_drag_paint(draws, &views[2], &theme, 0, end);
    cui_destroy(ui);
}

static void bidi_text_view_table_drag_stays_spatial(cui_font *font) {
    const char text[] = "| RTL | LTR |\n| --- | --- |\n| \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 | ABC |";
    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&view, cui_string(text)) == CUI_TEXT_VIEW_OK);
    assert(view.block_count == 4);
    const cui_theme theme = cui_theme_light();
    (void)draw_text_view(ui, &view, &theme, 330, 0);
    const cui_text_view_block *left = &view.workspace.blocks[2], *right = &view.workspace.blocks[3];
    assert(left->kind == CUI_TEXT_VIEW_TABLE_CELL && right->kind == CUI_TEXT_VIEW_TABLE_CELL);
    const cui_text_view_glyph *rtl = text_view_cell(&view, left->text.begin);
    const cui_text_view_glyph *latin = text_view_cell(&view, right->text.begin);
    assert((rtl->flags & CUI_TEXT_VIEW_GLYPH_RTL) && rtl->line_top == latin->line_top);
    const float ax = view.viewport.x + rtl->bounds.x + rtl->bounds.w * .75f;
    const float bx = view.viewport.x + latin->bounds.x + latin->bounds.w * .75f;
    const float y = view.viewport.y + rtl->bounds.y + 4;
    cui_text_view_selection selection;
    cui_text_view_selection_member member[1];
    assert(cui_text_view_selection_init(&selection, member, 1));
    assert(cui_text_view_selection_register(
        &selection,
        (cui_text_view_selection_member){.id = 2, .state = &view, .scope = 1, .enabled = true}));
    assert(cui_text_view_selection_project(&selection, 1, ax, y, bx, y));
    /* The start lies to the right of every midpoint in the RTL cell. */
    assert(left->projected_selection.begin == left->projected_selection.end);
    assert(right->projected_selection.begin == latin->text.begin &&
           right->projected_selection.end == latin->text.end);
    cui_destroy(ui);
}

static cui_text_layout_status widen_contextual_geometry(void *font, cui_text_line_source source,
                                                        float size, cui_text_style style,
                                                        cui_text_geometry *out) {
    const cui_text_layout_status status =
        cui_font_text_geometry_line(font, source, size, style, out);
    if (status == CUI_TEXT_LAYOUT_OK &&
        source.byte_end - source.byte_start < source.paragraph.length)
        out->width += size * 4;
    return status;
}

static void wrapped_bidi_text_view(cui_font *font) {
    const cui_str source = cui_string("\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 12-34");
    const size_t line_start = sizeof "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 " - 1;
    const cui_str prefix = {source.data, line_start};
    const cui_str tail = {source.data + line_start, source.length - line_start};
    const float width = fmaxf(cui_font_measure_styled(font, prefix, 32, tracking(0)).width,
                              cui_font_measure_styled(font, tail, 32, tracking(0)).width) +
                        1;
    const cui_text_line_source expected_source = {source, line_start, source.length};
    cui_text_geometry geometry = {0};
    assert(cui_font_text_geometry_line(font, expected_source, 32, tracking(0), &geometry) ==
           CUI_TEXT_LAYOUT_OK);
    cui_text_selection_rect rects[8];
    size_t count;
    assert(geometry.ops->selection(geometry.session, line_start, source.length, rects, 8, &count) ==
           CUI_TEXT_LAYOUT_OK);
    assert(count == tail.length && rects[0].byte_start > line_start);

    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_PLAIN);
    assert(cui_text_view_set_text(&view, source) == CUI_TEXT_VIEW_OK);
    assert(cui_text_view_select(&view, line_start, line_start + 2));
    const cui_theme theme = cui_theme_light();
    const cui_draw_list draws = draw_text_view(ui, &view, &theme, width, 0);
    float top = text_view_cell(&view, line_start)->line_top;
    assert(top > text_view_cell(&view, 0)->line_top);
    for (size_t i = 0; i < count; ++i) {
        const cui_text_view_glyph *cell = text_view_cell(&view, rects[i].byte_start);
        assert(cell->line_top == top && cell->text.end == rects[i].byte_end);
        assert(fabsf(cell->bounds.x - rects[i].bounds.x) < .05f);
        assert(fabsf(cell->bounds.w - rects[i].bounds.w) < .05f);
    }
    size_t lines = 0;
    for (size_t i = 0; i < draws.count; ++i) {
        const cui_draw_command *draw = &draws.commands[i];
        if (draw->type != CUI_DRAW_TEXT)
            continue;
        assert(draw->text_source.paragraph.length == source.length);
        assert(!memcmp(draw->text_source.paragraph.data, source.data, source.length));
        assert(draw->text_source.byte_start == (lines ? line_start : 0));
        assert(draw->text_source.byte_end == (lines ? source.length : line_start));
        ++lines;
    }
    assert(lines == 2);
    assert_text_view_drag_paint(draws, &view, &theme, line_start, line_start + 2);
    cui_release_text_geometry(&geometry);
    cui_destroy(ui);

    /* A wider contextual shape must not overrun the width already assigned
     * to the line. Both geometry and paint then use the isolated slice. */
    cui_config constrained = config(font);
    constrained.text_geometry_line = widen_contextual_geometry;
    ui = cui_create(constrained);
    assert(ui);
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_PLAIN);
    assert(cui_text_view_set_text(&view, source) == CUI_TEXT_VIEW_OK);
    const cui_draw_list fallback = draw_text_view(ui, &view, &theme, width, 0);
    assert(text_view_cell(&view, line_start)->bounds.x <
           text_view_cell(&view, source.length - 1)->bounds.x);
    size_t isolated = 0;
    for (size_t i = 0; i < fallback.count; ++i) {
        const cui_draw_command *draw = &fallback.commands[i];
        if (draw->type == CUI_DRAW_TEXT && draw->text.length == tail.length &&
            !memcmp(draw->text.data, tail.data, tail.length)) {
            assert(draw->text_source.paragraph.length == tail.length);
            assert(draw->text_source.byte_start == 0 && draw->text_source.byte_end == tail.length);
            ++isolated;
        }
    }
    assert(isolated == 1);
    cui_destroy(ui);
}

static void bidi_text_view_across_styles(cui_font *font) {
    const char source[] = "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 **12-34**";
    const cui_str display = cui_string("\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 12-34");
    const size_t split = sizeof "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 " - 1;
    const cui_str prefix = {display.data, split};
    const cui_str numbers = {display.data + split, display.length - split};
    const float narrow =
        fmaxf(cui_font_measure_styled(font, prefix, 32, tracking(0)).width,
              cui_font_measure_styled(font, numbers, 32,
                                      (cui_text_style){.weight = CUI_TEXT_WEIGHT_BOLD})
                  .width) +
        1;
    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&view, cui_string(source)) == CUI_TEXT_VIEW_OK);
    const cui_theme theme = cui_theme_light();
    const size_t numbers_end = display.length;
    assert(cui_text_view_select(&view, 0, split + 2));
    for (size_t frame = 0; frame < 2; ++frame) {
        const cui_draw_list draws = draw_text_view(ui, &view, &theme, frame ? narrow : 250, 0);
        const cui_text_view_glyph *arabic = text_view_cell(&view, 0);
        const cui_text_view_glyph *one = text_view_cell(&view, split);
        const cui_text_view_glyph *four = text_view_cell(&view, numbers_end - 1);
        assert(one->span != arabic->span && (one->flags & CUI_TEXT_VIEW_BOLD));
        assert(one->bounds.x > four->bounds.x);
        assert(frame ? one->line_top > arabic->line_top
                     : one->line_top == arabic->line_top && arabic->bounds.x > one->bounds.x);
        assert(cui_text_view_hit(&view, one->bounds.x + one->bounds.w * .25f, one->bounds.y + 4) ==
               split);
        size_t parts = 0;
        for (size_t i = 0; i < draws.count; ++i) {
            const cui_draw_command *draw = &draws.commands[i];
            if (draw->type != CUI_DRAW_TEXT)
                continue;
            assert(draw->text_source.paragraph.length == display.length);
            assert(!memcmp(draw->text_source.paragraph.data, display.data, display.length));
            if (parts == 1) {
                float left = INFINITY;
                for (size_t j = 0; j < view.glyph_count; ++j)
                    if (view.workspace.glyphs[j].span == one->span)
                        left = fminf(left, view.workspace.glyphs[j].bounds.x);
                assert(fabsf(draw->bounds.x - (view.viewport.x + left)) < .05f);
                assert(draw->text_style.weight == CUI_TEXT_WEIGHT_BOLD);
                assert(draw->text_source.byte_start == split);
                assert(draw->text_source.byte_end == numbers_end);
            } else {
                assert(draw->text_source.byte_start == 0 && draw->text_source.byte_end == split);
            }
            ++parts;
        }
        assert(parts == 2);
        assert_text_view_drag_paint(draws, &view, &theme, 0, split + 2);
    }
    cui_destroy(ui);
}

static void drag_between_reordered_number_spans(cui_font *font) {
    const char source[] = "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 **12** - *34*";
    const size_t first = sizeof "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 " - 1;
    const size_t last = first + sizeof "12 - 3" - 1;
    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&view, cui_string(source)) == CUI_TEXT_VIEW_OK);
    const cui_theme theme = cui_theme_light();
    (void)draw_text_view(ui, &view, &theme, 300, 0);
    const cui_text_view_glyph *one = text_view_cell(&view, first);
    const cui_text_view_glyph *four = text_view_cell(&view, last);
    assert(one->bounds.x > four->bounds.x && one->span != four->span);
    assert(!((one->flags | four->flags) &
             (CUI_TEXT_VIEW_GLYPH_RTL | CUI_TEXT_VIEW_GLYPH_MIXED_DIRECTION)));
    cui_text_view_selection selection;
    cui_text_view_selection_member member[1];
    assert(cui_text_view_selection_init(&selection, member, 1));
    assert(cui_text_view_selection_register(
        &selection,
        (cui_text_view_selection_member){.id = 2, .state = &view, .scope = 1, .enabled = true}));
    const float y = view.viewport.y + one->bounds.y + 4;
    const float a = view.viewport.x + one->bounds.x + one->bounds.w * .25f;
    const float b = view.viewport.x + four->bounds.x + four->bounds.w * .75f;
    assert(cui_text_view_selection_project(&selection, 1, a, y, b, y));
    assert(view.anchor == first && view.cursor == last + 1);
    const cui_draw_list draws = draw_text_view(ui, &view, &theme, 300, 0);
    assert_text_view_drag_paint(draws, &view, &theme, first, last + 1);
    assert(cui_text_view_selection_project(&selection, 1, b, y, a, y));
    assert(view.anchor == last + 1 && view.cursor == first);
    cui_destroy(ui);
}

static void interleaved_link_clicked(cui_str uri, const cui_event *event, void *user) {
    const cui_str expected = cui_string("https://x.test");
    assert(uri.length == expected.length && !memcmp(uri.data, expected.data, expected.length));
    assert(event->pointer_button == CUI_POINTER_PRIMARY);
    ++*(unsigned *)user;
}

static void interleaved_bidi_text_view_styles(cui_font *font, bool linked) {
    const char mixed[] = "abc \xd8\xb3\xd9\x84\xd8\xa7\xd9\x85";
    const char tail[] = " \xd8\xb9\xd9\x84\xd9\x8a\xd9\x83\xd9\x85";
    char source[64];
    const int n = snprintf(source, sizeof source,
                           linked ? "[**%s**](https://x.test)%s" : "**%s**%s", mixed, tail);
    assert(n > 0 && (size_t)n < sizeof source);

    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&view, (cui_str){source, (size_t)n}) == CUI_TEXT_VIEW_OK);
    const cui_text_view_range block = view.workspace.blocks[0].text;
    const cui_str display = {view.workspace.rendered + block.begin, block.end - block.begin};
    const size_t split = sizeof mixed - 1;
    assert(display.length == split + sizeof tail - 1);
    assert(!memcmp(display.data, mixed, split));
    const cui_text_line_source full = {display, 0, display.length};
    cui_text_geometry geometry = {0};
    assert(cui_font_text_geometry_line(font, full, 32, tracking(0), &geometry) ==
           CUI_TEXT_LAYOUT_OK);
    cui_text_selection_rect rects[32];
    size_t length;
    assert(geometry.ops->selection(geometry.session, 0, split, rects, 32, &length) ==
           CUI_TEXT_LAYOUT_OK);
    bool interleaved = false;
    for (size_t i = 1; i < length; ++i)
        interleaved |= rects[i].bounds.x > rects[i - 1].bounds.x + rects[i - 1].bounds.w + .05f;
    assert(interleaved);
    cui_release_text_geometry(&geometry);

    const cui_theme theme = cui_theme_light();
    assert(cui_text_view_select(&view, 0, split));
    cui_text_view_options options = cui_text_view_default();
    unsigned activations = 0;
    options.on_link = linked ? interleaved_link_clicked : NULL;
    options.link_user = &activations;
    const cui_draw_list draws = draw_text_view_options(ui, &view, &theme, 350, 0, options);
    const size_t offsets[] = {0, sizeof "abc " - 1, split, display.length};
    size_t parts = 0;
    for (size_t i = 0; i < draws.count; ++i) {
        const cui_draw_command *draw = &draws.commands[i];
        if (draw->type != CUI_DRAW_TEXT)
            continue;
        assert(parts < 3 && draw->text_source.paragraph.length == display.length);
        assert(!memcmp(draw->text_source.paragraph.data, display.data, display.length));
        assert(draw->text_source.byte_start == offsets[parts]);
        assert(draw->text_source.byte_end == offsets[parts + 1]);
        assert((draw->text_style.weight == CUI_TEXT_WEIGHT_BOLD) == (parts < 2));
        ++parts;
    }
    assert(parts == 3);
    const cui_text_view_glyph *left = text_view_cell(&view, 0);
    const cui_text_view_glyph *right = text_view_cell(&view, offsets[1]);
    const cui_text_view_glyph *middle = text_view_cell(&view, split + 1);
    assert(left->bounds.x < middle->bounds.x && middle->bounds.x < right->bounds.x);
    assert(cui_text_view_hit(&view, right->bounds.x + right->bounds.w * .75f,
                             right->bounds.y + 4) == offsets[1]);
    assert_text_view_drag_paint(draws, &view, &theme, 0, split);
    if (linked) {
        const float clicks[] = {view.viewport.x + left->bounds.x + left->bounds.w * .5f,
                                view.viewport.x + middle->bounds.x + middle->bounds.w * .5f,
                                view.viewport.x + right->bounds.x + right->bounds.w * .5f};
        const float y = view.viewport.y + left->bounds.y + 4;
        size_t total = 0, links = 0;
        const cui_semantic *nodes = cui_semantics(ui, &total);
        for (size_t i = 0; i < total; ++i) {
            if (nodes[i].role != CUI_ROLE_LINK)
                continue;
            const cui_rect r = cui_bounds(ui, nodes[i].id);
            assert(r.x + r.w <= clicks[1] || r.x > clicks[1]);
            ++links;
        }
        assert(links == 2);
        for (size_t i = 0; i < sizeof clicks / sizeof clicks[0]; ++i) {
            cui_event event = {.type = CUI_EVENT_POINTER_DOWN,
                               .pointer_button = CUI_POINTER_PRIMARY,
                               .x = clicks[i],
                               .y = y};
            assert(cui_queue_event(ui, event));
            event.type = CUI_EVENT_POINTER_UP;
            assert(cui_queue_event(ui, event));
            (void)draw_text_view_options(ui, &view, &theme, 350, 0, options);
            assert(activations == (i == 2 ? 2u : 1u));
        }
    }
    cui_destroy(ui);
}

static void bidi_style_boundary_with_combining_mark(cui_font *font) {
    const cui_str display = cui_string("\xd8\xb3\xd9\x8e");
    cui_text_geometry reference = {0};
    assert(cui_font_text_geometry_line(font, (cui_text_line_source){display, 0, display.length}, 32,
                                       tracking(0), &reference) == CUI_TEXT_LAYOUT_OK);
    cui_text_selection_rect rects[2];
    size_t length;
    assert(reference.ops->selection(reference.session, 0, display.length, rects, 2, &length) ==
           CUI_TEXT_LAYOUT_OK);
    assert(length == 1 && rects[0].byte_start == 0 && rects[0].byte_end == display.length);
    cui_release_text_geometry(&reference);

    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&view, cui_string("\xd8\xb3**\xd9\x8e**")) == CUI_TEXT_VIEW_OK);
    const cui_theme theme = cui_theme_light();
    assert(cui_text_view_select(&view, 0, display.length));
    const cui_draw_list draws = draw_text_view(ui, &view, &theme, 220, 0);
    size_t parts = 0;
    for (size_t i = 0; i < draws.count; ++i) {
        const cui_draw_command *draw = &draws.commands[i];
        if (draw->type == CUI_DRAW_TEXT) {
            assert(draw->text_source.paragraph.length == 2);
            assert(draw->text_source.byte_start == 0 && draw->text_source.byte_end == 2);
            ++parts;
        }
    }
    assert(parts == 2);
    assert_text_view_drag_paint(draws, &view, &theme, 0, display.length);
    cui_destroy(ui);
}

static cui_text_layout_status isolated_text_view_geometry(void *font, cui_text_line_source source,
                                                          float size, cui_text_style style,
                                                          cui_text_geometry *out) {
    assert(source.byte_start == 0 && source.byte_end == source.paragraph.length);
    return cui_font_text_geometry_line(font, source, size, style, out);
}

static void long_wrapped_bidi_text_view(cui_font *font) {
    /* One repeated word per line makes reprocessing the full paragraph for
     * all lines exceed the native text preparation budget. */
    static const char word[] = "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85 ";
    enum { repeats = 256, text_bytes = repeats * (sizeof word - 1) };
    char text[text_bytes], source[text_bytes + 1], rendered[text_bytes + 1];
    cui_text_view_mapping mapping[text_bytes + 1];
    cui_text_view_span spans[2];
    cui_text_view_block blocks[2];
    cui_text_view_glyph glyphs[text_bytes];
    for (size_t i = 0; i < repeats; ++i)
        memcpy(text + i * (sizeof word - 1), word, sizeof word - 1);
    cui_text_view_state view;
    assert(cui_text_view_init(&view,
                              (cui_text_view_workspace){.source = source,
                                                        .source_capacity = sizeof source,
                                                        .rendered = rendered,
                                                        .rendered_capacity = sizeof rendered,
                                                        .mapping = mapping,
                                                        .mapping_capacity = text_bytes + 1,
                                                        .spans = spans,
                                                        .span_capacity = 2,
                                                        .blocks = blocks,
                                                        .block_capacity = 2,
                                                        .glyphs = glyphs,
                                                        .glyph_capacity = text_bytes},
                              CUI_TEXT_VIEW_PLAIN));
    assert(cui_text_view_set_text(&view, (cui_str){text, sizeof text}) == CUI_TEXT_VIEW_OK);
    cui_config limited = config(font);
    limited.text_geometry_line = isolated_text_view_geometry;
    cui_context *ui = cui_create(limited);
    assert(ui);
    const cui_theme theme = cui_theme_light();
    cui_text_view_options options = cui_text_view_default();
    options.scrollable = true;
    const float width = cui_font_measure_styled(font, cui_string(word), 32, tracking(0)).width + 8;
    const cui_draw_list draws = draw_text_view_options(ui, &view, &theme, width, 0, options);
    assert(view.height >= (repeats / 2) * glyphs[0].line_height);
    size_t visible_lines = 0;
    for (size_t i = 0; i < draws.count; ++i) {
        const cui_draw_command *draw = &draws.commands[i];
        if (draw->type == CUI_DRAW_TEXT) {
            assert(draw->text_source.paragraph.length == draw->text.length);
            ++visible_lines;
        }
    }
    assert(visible_lines >= 2);
    cui_destroy(ui);
}

static bool color_bidi_code(cui_str code, cui_str language, size_t byte, cui_color *color,
                            void *user) {
    (void)code;
    (void)language;
    if (byte != *(const size_t *)user)
        return false;
    *color = (cui_color){230, 15, 10, 255};
    return true;
}

static void bidi_text_view_separators_and_colors(cui_font *font) {
    const char text[] = "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85\xe2\x80\xa8"
                        "12-34\xe2\x80\xa9"
                        "12-34";
    char fenced[64];
    const int written = snprintf(fenced, sizeof fenced, "```txt\n%s\n```", text);
    assert(written > 0 && (size_t)written < sizeof fenced);

    cui_context *ui = cui_create(config(font));
    assert(ui);
    text_view_buffers buffers;
    cui_text_view_state view;
    init_text_view(&view, &buffers, CUI_TEXT_VIEW_MARKDOWN);
    assert(cui_text_view_set_text(&view, cui_string(fenced)) == CUI_TEXT_VIEW_OK);
    const size_t line_start = sizeof "\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85\xe2\x80\xa8" - 1;
    size_t color_byte = line_start + 4;
    const cui_theme theme = cui_theme_light();
    cui_text_view_options options = cui_text_view_default();
    options.highlighter = color_bidi_code;
    options.highlighter_user = &color_byte;
    const cui_draw_list draws = draw_text_view_options(ui, &view, &theme, 220, 0, options);

    const cui_draw_command *colored = NULL;
    size_t digit_lines = 0;
    for (size_t i = 0; i < draws.count; ++i) {
        const cui_draw_command *draw = &draws.commands[i];
        if (draw->type != CUI_DRAW_TEXT || draw->text.length != 5 ||
            memcmp(draw->text.data, "12-34", 5))
            continue;
        if (!digit_lines) {
            assert(draw->text_source.paragraph.length == line_start + 5);
            assert(draw->text_source.byte_start == line_start);
            assert(draw->text_source.byte_end == line_start + 5);
            assert(draw->text_color_count == 1);
            assert(draw->text_colors[0].byte_start == color_byte);
            assert(draw->text_colors[0].byte_end == color_byte + 1);
            colored = draw;
        } else {
            assert(draw->text_source.paragraph.length == 5);
            assert(draw->text_source.byte_start == 0 && draw->text_source.byte_end == 5);
            assert(draw->text_color_count == 0);
        }
        ++digit_lines;
    }
    assert(digit_lines == 2 && colored);
    const cui_text_view_glyph *first = text_view_cell(&view, line_start);
    const cui_text_view_glyph *last = text_view_cell(&view, color_byte);
    assert(first->bounds.x > last->bounds.x);
    const cui_text_view_glyph *new_first = text_view_cell(&view, line_start + 8);
    const cui_text_view_glyph *new_last = text_view_cell(&view, line_start + 12);
    assert(new_first->bounds.x < new_last->bounds.x);

    /* The one colored glyph sits in the same visual cell used by selection. */
    cui_software *renderer = cui_software_create(260, 160, font);
    assert(renderer);
    cui_draw_command command = *colored;
    command.bounds.y = 0;
    assert(cui_software_render(renderer, &(cui_draw_list){&command, 1, 260, 160},
                               (cui_color){0, 0, 0, 255}));
    unsigned width, height;
    const unsigned char *pixels = cui_software_pixels(renderer, &width, &height);
    const float color_x = view.viewport.x + last->bounds.x;
    size_t red = 0;
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            const unsigned char *pixel = pixels + (y * width + x) * 4;
            if (pixel[0] > 100 && pixel[0] > pixel[1] * 2) {
                assert(x >= color_x - 1 && x < color_x + last->bounds.w + 1);
                ++red;
            }
        }
    assert(red);
    cui_software_destroy(renderer);
    cui_destroy(ui);
}

static void unsupported(cui_font *font) {
    cui_config c = config(font);
    c.text_capabilities = 0;
    cui_context *ui = cui_create(c);
    assert(ui);
    assert(cui_text_capabilities(ui) == 0);
    cui_text_geometry geometry = {0};
    assert(cui_get_text_geometry(ui, cui_string("AB"), 32, tracking(2), &geometry) ==
           CUI_TEXT_LAYOUT_UNAVAILABLE);
    assert(cui_measure_text_ex(ui, cui_string("AB"), 32, tracking(2)).width == 0);
    assert(cui_begin_frame(ui, 300, 200, 0));
    assert(!cui_text_paragraph_colored(ui, cui_string("AB"), 32, (cui_color){255, 255, 255, 255},
                                       40, tracking(2), true, NULL, 0));
    cui_draw_list list = cui_end_frame(ui);
    assert(!list.count);
    cui_destroy(ui);
}
static void wrapping(cui_font *font) {
    cui_context *ui = cui_create(config(font));
    assert(ui);
    const char *text = "MMMM MMMM MMMM";
    const cui_typography_roles roles = {.heading = {.size = 32,
                                                    .line_height = 40,
                                                    .style = {.letter_spacing = 3},
                                                    .align = CUI_TEXT_ALIGN_CENTER,
                                                    .wrap = true}};
    cui_typography_token heading;
    assert(cui_typography_resolve(&roles, CUI_TYPOGRAPHY_HEADING, &heading));
    size_t counts[3] = {0};
    float widths[] = {400, 90, 400};
    for (int pass = 0; pass < 3; ++pass) {
        assert(cui_begin_frame(ui, widths[pass], 500, 0));
        cui_begin_box(ui, 1, (cui_box){.width = -1});
        assert(cui_typography_text(ui, cui_string(text), heading, (cui_color){255, 255, 255, 255}));
        cui_end_box(ui);
        cui_draw_list list = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        for (size_t i = 0; i < list.count; ++i)
            if (list.commands[i].type == CUI_DRAW_TEXT) {
                ++counts[pass];
                const cui_draw_command *cmd = &list.commands[i];
                assert(cmd->text_style.letter_spacing == 3);
                cui_text_geometry g = {0};
                assert(cui_get_text_geometry_line(ui, cmd->text_source, 32, tracking(3), &g) ==
                       CUI_TEXT_LAYOUT_OK);
                assert(fabsf(cmd->bounds.w - g.width) < .02f);
                cui_release_text_geometry(&g);
            }
    }
    assert(counts[0] == counts[2] && counts[1] > counts[0]);
    assert(cui_begin_frame(ui, 300, 100, 0));
    assert(!cui_text_paragraph_colored(ui, cui_string("AB"), 32, (cui_color){255, 255, 255, 255},
                                       40, tracking(-10000), true, NULL, 0));
    (void)cui_end_frame(ui);
    cui_destroy(ui);
}

typedef struct {
    cui_font *font;
    size_t contextual_calls;
} tracking_probe;

static cui_size probe_measure(void *user, cui_str text, float size, cui_text_style style) {
    const tracking_probe *probe = user;
    return cui_font_measure_styled(probe->font, text, size, style);
}

static cui_text_layout_status probe_contextual_measure(void *user, cui_text_line_source source,
                                                       float size, cui_text_style style,
                                                       cui_text_geometry *out) {
    tracking_probe *probe = user;
    ++probe->contextual_calls;
    return cui_font_text_geometry_line(probe->font, source, size, style, out);
}

static void tracking_preserves_intact_lines(cui_font *font) {
    tracking_probe probe = {.font = font};
    cui_config cfg = config(font);
    cfg.measure_user = &probe;
    cfg.measure_styled = probe_measure;
    cfg.text_geometry = NULL;
    cfg.text_geometry_line = probe_contextual_measure;
    cui_context *ui = cui_create(cfg);
    assert(ui);
    const cui_text_gradient_stop stops[] = {{0, {225, 35, 60, 255}}, {1, {8, 48, 244, 255}}};
    const cui_str text = cui_string("AV offices on Friday\xe2\x80\xa8"
                                    "Archived notes \n");
    cui_text_paragraph_options options = {
        .font_size = 24,
        .line_height = 33,
        .style = {.letter_spacing = 2},
        .alignment = CUI_TEXT_ALIGN_RIGHT,
        .paint = {.kind = CUI_TEXT_PAINT_LINEAR,
                  .anchor = CUI_TEXT_ANCHOR_LINE,
                  .x1 = 1,
                  .stops = stops,
                  .stop_count = 2},
    };
    for (unsigned pass = 0; pass < 3; ++pass) {
        const float width = pass == 2 ? 500 : 75;
        options.wrap = pass == 0 ? CUI_TEXT_WRAP_NONE : CUI_TEXT_WRAP_WORDS;
        probe.contextual_calls = 0;
        assert(cui_begin_frame(ui, 600, 500, 0));
        cui_begin_box(ui, 1, (cui_box){.width = width, .clip = true});
        assert(cui_text_paragraph(ui, text, options));
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        size_t lines = 0, consumed = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            if (consumed == sizeof "AV offices on Friday" - 1)
                consumed += 3; /* The hard line separator remains in the context. */
            ++lines;
            assert(cmd->text_source.byte_start == consumed);
            consumed = cmd->text_source.byte_end;
            cui_text_geometry g = {0};
            assert(cui_font_text_geometry_line(font, cmd->text_source, options.font_size,
                                               options.style, &g) == CUI_TEXT_LAYOUT_OK);
            assert(fabsf(cmd->bounds.w - g.width) < .02f);
            assert(fabsf(cmd->bounds.x - (width - g.width)) < .02f);
            assert(fabsf(cmd->text_paint.x0 - cmd->bounds.x) < .02f);
            assert(fabsf(cmd->text_paint.x1 - width) < .02f);
            cui_release_text_geometry(&g);
        }
        assert(consumed == text.length - 1 && cui_bounds(ui, 1).h == (lines + 1) * 33);
        if (pass == 1) {
            const size_t letters_and_spaces = text.length - 4; /* U+2028 and newline bytes. */
            assert(lines > 2 && probe.contextual_calls > 2);
            /* A wrap can measure each prefix of a moved word again from its new start. */
            assert(probe.contextual_calls <= 2 + 2 * letters_and_spaces + lines);
        } else
            assert(lines == 2 && probe.contextual_calls == 2);
    }

    /* Failure on a later hard row leaves the complete paragraph unpublished. */
    assert(cui_begin_frame(ui, 300, 200, 0));
    options.wrap = CUI_TEXT_WRAP_NONE;
    options.style.letter_spacing = -1000;
    assert(!cui_text_paragraph(ui, cui_string("A\nAB"), options));
    cui_text(ui, cui_string("Still here"), 16, (cui_color){255, 255, 255, 255});
    assert(cui_end_frame(ui).count == 1 && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void wrap_rechecks_the_moved_word(cui_font *font) {
    cui_context *ui = cui_create(config(font));
    assert(ui);
    const cui_str paragraph = cui_string("i iW");
    const float gaps[] = {0, 2, -1};
    for (size_t style_index = 0; style_index < sizeof gaps / sizeof *gaps; ++style_index) {
        const cui_text_style style = tracking(gaps[style_index]);
        const float font_size = 32, line_height = 40;
        const float first_part =
            cui_font_measure_styled(font, (cui_str){paragraph.data, 3}, font_size, style).width;
        const float last_cluster =
            cui_font_measure_styled(font, cui_string("W"), font_size, style).width;
        const float suffix =
            cui_font_measure_styled(font, cui_string("iW"), font_size, style).width;
        const float full = cui_font_measure_styled(font, paragraph, font_size, style).width;
        const float minimum = fmaxf(first_part, last_cluster);
        assert(minimum < suffix && suffix < full);
        const float narrow = (minimum + suffix) * .5f;
        const float widths[] = {narrow, full + 1, narrow};
        for (size_t pass = 0; pass < sizeof widths / sizeof *widths; ++pass) {
            const float width = widths[pass];
            assert(cui_begin_frame(ui, 300, 200, 0));
            cui_begin_box(ui, 1, (cui_box){.width = width, .fixed_width = true});
            assert(cui_text_paragraph(
                ui, paragraph,
                (cui_text_paragraph_options){.font_size = font_size,
                                             .line_height = line_height,
                                             .style = style,
                                             .wrap = CUI_TEXT_WRAP_WORDS,
                                             .alignment = CUI_TEXT_ALIGN_RIGHT}));
            cui_end_box(ui);
            const cui_draw_list draw = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            assert(draw.count == (pass == 1 ? 1u : 3u));
            assert(cui_bounds(ui, 1).h == draw.count * line_height);
            const size_t byte_ends[] = {2, 3, 4};
            size_t start = 0;
            for (size_t i = 0; i < draw.count; ++i) {
                const cui_draw_command *row = &draw.commands[i];
                assert(row->type == CUI_DRAW_TEXT && row->text_source.byte_start == start);
                assert(row->text_source.byte_end == (pass == 1 ? paragraph.length : byte_ends[i]));
                assert(row->bounds.x >= -.01f &&
                       fabsf(row->bounds.x + row->bounds.w - width) < .01f);
                start = row->text_source.byte_end;
            }
            assert(start == paragraph.length);
        }
    }
    cui_destroy(ui);
}

static void scoped_label(cui_font *font) {
    cui_context *ui = cui_create(config(font));
    assert(ui && cui_begin_frame(ui, 400, 200, 0));
    const cui_theme theme = cui_theme_light();
    cui_str label = cui_string("AB");
    cui_begin_box(ui, 90, (cui_box){.width = -1});
    assert(cui_set_text_defaults_v2(
        ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_LETTER_SPACING |
                                             CUI_TEXT_DEFAULT_LINE_HEIGHT,
                                   .style = {.letter_spacing = 3},
                                   .line_height = 24}));
    cui_label(ui, &theme, label);
    cui_begin_box(ui, 91, (cui_box){.width = -1});
    assert(cui_set_text_defaults_v2(
        ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_LETTER_SPACING}));
    cui_label(ui, &theme, label);
    cui_end_box(ui);
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && draw.count == 2);
    const cui_draw_command *tracked = &draw.commands[0], *natural = &draw.commands[1];
    assert(tracked->type == CUI_DRAW_TEXT && natural->type == CUI_DRAW_TEXT);
    assert(tracked->text_style.letter_spacing == 3 && !natural->text_style.letter_spacing);
    assert(tracked->bounds.h == 24 && natural->bounds.h == 24);
    assert(fabsf(tracked->bounds.w - natural->bounds.w - 3) < .02f);
    cui_destroy(ui);
}

static void scoped_status_text(cui_font *font) {
    cui_context *ui = cui_create(config(font));
    assert(ui);
    const cui_theme theme = cui_theme_light();
    const cui_str message = CUI_STR("The workspace report is ready for review.");
    const cui_text_style style = tracking(2);
    const float widths[] = {800, 220, 108};
    for (size_t f = 0; f < sizeof widths / sizeof widths[0]; f++) {
        const float width = widths[f];
        assert(cui_begin_frame(ui, width, 900, 0));
        cui_begin_box(ui, 90, (cui_box){.width = width, .gap = 8});
        assert(cui_set_text_defaults_v2(
            ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_LETTER_SPACING |
                                                 CUI_TEXT_DEFAULT_FONT_SIZE,
                                       .style = style,
                                       .font_size = 24}));
        const cui_alert_options alert_options = {
            .kind = f == 2 ? CUI_ALERT_WARNING : CUI_ALERT_DEFAULT, .message = message};
        const cui_text_defaults_v2 type = cui_get_text_defaults_v2(ui);
        float natural_width, reserved_height;
        assert(cui_alert_measure_text(ui, &theme, alert_options, type, width, &natural_width,
                                      &reserved_height));
        cui_alert(ui, 91, &theme, alert_options);
        cui_bubble(ui, 92, &theme,
                   (cui_bubble_options){
                       .variant = CUI_BUBBLE_SUCCESS, .width = width, .message = message});
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        const cui_rect alert = cui_bounds(ui, 91);
        const cui_rect bubble = cui_bounds(ui, cui_bubble_part_id(92, CUI_BUBBLE_PART_SURFACE));
        assert(cui_last_error(ui) == CUI_OK && bubble.w > 0 && bubble.w <= width * .8f + .01f);
        assert(fabsf(alert.h - reserved_height) < .01f);
        assert(fabsf(alert.w - fminf(natural_width, width)) < .01f);
        size_t lines[2] = {0};
        for (size_t i = 0; i < draw.count; i++) {
            const cui_draw_command *command = &draw.commands[i];
            if (command->type != CUI_DRAW_TEXT)
                continue;
            const bool on_bubble = command->bounds.y >= alert.y + alert.h;
            const cui_rect parent = on_bubble ? bubble : alert;
            assert(command->text_style.letter_spacing == 2);
            assert(command->font_size == 24 ||
                   (f == 2 && !on_bubble && fabsf(command->font_size - 19.2f) < .01f));
            assert(command->bounds.x + command->bounds.w <= parent.x + parent.w + .01f);
            lines[on_bubble]++;
        }
        assert(f ? lines[0] > 1 && lines[1] > 1 : lines[0] == 1 && lines[1] == 1);
    }
    cui_destroy(ui);
}

/* The same frame queries both tracking values: retained row geometry must
 * not reuse the first style's cached shape. No edit revision changes. */
static void retained(cui_font *font) {
    cui_context *ui = cui_create(config(font));
    assert(ui);
    char buffer[64] = "MMMM";
    cui_edit *edit = cui_edit_create(
        (cui_edit_config){.buffer = buffer, .capacity = sizeof buffer, .multiline = true});
    assert(edit);
    cui_textarea_line lines[16];
    cui_textarea_state state;
    assert(cui_textarea_state_init(&state, lines, 16));
    cui_textarea_metrics metrics;
    assert(cui_textarea_measure(cui_textarea_default(), 16, &metrics));
    assert(cui_begin_frame(ui, 400, 300, 0));
    float widths[3], positions[3];
    float gaps[] = {0, 3, 0};
    for (size_t i = 0; i < 3; ++i) {
        assert(cui_textarea_layout_ex(ui, edit, &state, metrics, 300, false, tracking(gaps[i])) ==
               CUI_TEXTAREA_OK);
        widths[i] = state.lines[0].width;
        positions[i] = cui_textarea_row_x(ui, edit, &state, 0, 4);
        assert(fabsf(widths[i] - positions[i]) < .001f);
        char submitted[] = "MM";
        cui_text_line(ui, cui_string(submitted), 32, (cui_color){255, 255, 255, 255}, 40,
                      tracking(gaps[i]));
        submitted[0] = 'X';
    }
    assert(fabsf(widths[1] - widths[0] - 9) < .001f);
    assert(widths[2] == widths[0] && positions[2] == positions[0]);
    cui_draw_list list = cui_end_frame(ui);
    size_t seen = 0;
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].type == CUI_DRAW_TEXT) {
            const cui_draw_command *cmd = &list.commands[i];
            assert(seen < 3 && cmd->text_style.letter_spacing == gaps[seen++]);
            assert(cmd->text.length == 2 && cmd->text.data[0] == 'M');
            cui_size expected =
                cui_font_measure_styled(font, cui_string("MM"), 32, cmd->text_style);
            assert(fabsf(expected.width - cmd->bounds.w) < .01f);
        }
    assert(seen == 3);
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static void number_input_tracking(cui_font *font) {
    cui_context *ui = cui_create(config(font));
    char buffer[128] = {0};
    cui_edit *edit =
        cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = sizeof buffer});
    assert(ui && edit);
    const cui_theme theme = cui_theme_light();
    cui_number_state state = {.edit = edit};
    double value = 123;
    const cui_number_options options = {
        .width = 320, .prefix = cui_string("USD"), .suffix = cui_string("kg")};
    for (int gap = 3; gap >= 0; gap -= 3) {
        const cui_text_style face = tracking((float)gap);
        assert(cui_begin_frame(ui, 400, 200, 0));
        cui_begin_box(ui, 1, (cui_box){.width = 400});
        assert(cui_set_text_defaults_v2(
            ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_LETTER_SPACING, .style = face}));
        const cui_number_result result =
            cui_number_input(ui, 2, &theme, cui_string("Weight"), &state, &value, options);
        assert(result.error == CUI_EDIT_OK && !result.changed && value == 123);
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        const cui_rect field = cui_bounds(ui, 2);
        const cui_rect minus = cui_bounds(ui, cui_numeric_part_id(2, 1));
        const cui_rect plus = cui_bounds(ui, cui_numeric_part_id(2, 2));
        unsigned count = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *command = &draw.commands[i];
            if (command->type != CUI_DRAW_TEXT)
                continue;
            assert(command->text_style.letter_spacing == gap);
            cui_size measured =
                cui_font_measure_styled(font, command->text, command->font_size, face);
            assert(fabsf(command->bounds.w - measured.width) < .05f);
            if (command->text.length == 3 && !memcmp(command->text.data, "USD", 3))
                assert(fabsf(field.x - minus.x - minus.w - measured.width) < .05f);
            if (command->text.length == 2 && !memcmp(command->text.data, "kg", 2))
                assert(fabsf(plus.x - field.x - field.w - measured.width) < .05f);
            ++count;
        }
        assert(cui_last_error(ui) == CUI_OK && count == 3);
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
static int ink_right(cui_software *renderer) {
    unsigned w, h;
    const unsigned char *p = cui_software_pixels(renderer, &w, &h);
    int right = -1;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x)
            if (p[4 * (y * w + x)] > 30)
                right = (int)x > right ? (int)x : right;
    return right;
}
static void pixels(cui_font *font) {
    cui_software *renderer = cui_software_create(400, 120, font);
    assert(renderer);
    cui_draw_command cmd = {.type = CUI_DRAW_TEXT,
                            .bounds = {10, 10, 300, 80},
                            .font_size = 48,
                            .text = {"MM", 2},
                            .color = {255, 255, 255, 255}};
    cui_draw_list list = {&cmd, 1, 400, 120};
    assert(cui_software_render(renderer, &list, (cui_color){0, 0, 0, 255}));
    int plain = ink_right(renderer);
    cmd.text_style = tracking(12);
    assert(!cui_text_tracking_supported(&list, false));
    assert(cui_text_tracking_supported(&list, true));
    assert(cui_software_render(renderer, &list, (cui_color){0, 0, 0, 255}));
    assert(ink_right(renderer) == plain + 12);
    cmd.text_style = tracking(-4);
    assert(cui_software_render(renderer, &list, (cui_color){0, 0, 0, 255}));
    assert(ink_right(renderer) == plain - 4);
    cui_software_destroy(renderer);
}
static void control_labels_keep_shaped_height(cui_font *font) {
    cui_context *ui = cui_create(config(font));
    assert(ui);
    const cui_theme theme = cui_theme_light();
    const cui_str label = cui_string("Send activity from the projects you follow");
    const cui_text_defaults_v2 type = {.fields = CUI_TEXT_DEFAULT_LINE_HEIGHT |
                                                 CUI_TEXT_DEFAULT_LETTER_SPACING,
                                       .line_height = 29,
                                       .style = {.letter_spacing = 2}};
    cui_tag_options tag = cui_tag_options_default();
    tag.design_size = CUI_DESIGN_LG;
    const cui_typography_token key_type = {
        .size = 21, .line_height = 29, .wrap = true, .style = {.letter_spacing = 2}};
    const cui_kbd_style key = {.typography = &key_type};
    float wide = 0;
    const float widths[] = {580, 198, 102};
    for (size_t i = 0; i < sizeof widths / sizeof widths[0]; ++i) {
        cui_begin_frame(ui, 600, 1800, 0);
        cui_begin_box(ui, 1, (cui_box){.width = widths[i]});
        assert(cui_set_text_defaults_v2(ui, type));
        float planned[7];
        assert(cui_check_measure_label(ui, &theme, label, CUI_DESIGN_LG, type, widths[i], NULL,
                                       &planned[0]));
        assert(cui_switch_measure_label(ui, &theme, label, CUI_DESIGN_LG, type, widths[i], NULL,
                                        &planned[1]));
        assert(cui_toggle_measure_label(ui, &theme, label, CUI_DESIGN_LG, type, widths[i], NULL,
                                        &planned[2]));
        assert(cui_radio_measure_label(ui, &theme, label, CUI_DESIGN_LG, type, NULL, widths[i],
                                       NULL, &planned[3]));
        assert(cui_badge_measure_label(ui, &theme, label, CUI_DESIGN_LG, type, widths[i], NULL,
                                       &planned[4]));
        assert(cui_tag_measure_label(ui, &theme, label, tag, type, widths[i], NULL, &planned[5]));
        assert(cui_kbd_measure_label(ui, &theme, label, (cui_kbd_options){0}, &key, true, type,
                                     widths[i], NULL, &planned[6]));
        cui_check_state checked = CUI_CHECK_UNCHECKED;
        bool enabled = false, pressed = false;
        int selected = 0;
        assert(!cui_checkbox_ex(ui, 2, &theme, label, &checked,
                                (cui_checkbox_options){.design_size = CUI_DESIGN_LG}));
        assert(!cui_switch_ex(ui, 3, &theme, label, &enabled, NULL,
                              (cui_switch_options){.design_size = CUI_DESIGN_LG}));
        assert(!cui_toggle_ex(ui, 4, &theme, label, &pressed, NULL,
                              (cui_toggle_options){.design_size = CUI_DESIGN_LG}));
        assert(!cui_radio_ex(ui, 5, &theme, label, &selected, 1,
                             (cui_radio_options){.design_size = CUI_DESIGN_LG}));
        assert(cui_badge_label_sized(ui, 6, &theme, label, CUI_DESIGN_LG));
        assert(cui_tag(ui, 7, &theme, label, tag));
        assert(cui_kbd_label_styled(ui, 8, &theme, label, &key));
        cui_end_box(ui);
        (void)cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        for (size_t j = 0; j < sizeof planned / sizeof planned[0]; ++j)
            assert(fabsf(cui_bounds(ui, j + 2).h - planned[j]) < .01f);
        const float height = cui_bounds(ui, 1).h;
        if (!i)
            wide = height;
        else
            assert(height > wide);
    }
    cui_destroy(ui);
}
int main(int argc, char **argv) {
    assert(argc >= 2);
    cui_font *font = cui_font_open(argv[1]);
    assert(font);
    if (!(cui_font_text_capabilities() & CUI_TEXT_CAP_LETTER_SPACING)) {
        assert(cui_font_measure_styled(font, cui_string("AB"), 32, tracking(2)).width == 0);
        cui_text_geometry g = {0};
        assert(cui_font_text_geometry(font, cui_string("AB"), 32, tracking(2), &g) ==
               CUI_TEXT_LAYOUT_UNAVAILABLE);
        cui_software *r = cui_software_create(100, 100, font);
        assert(r);
        cui_draw_command cmd = {.type = CUI_DRAW_TEXT,
                                .bounds = {0, 0, 100, 100},
                                .font_size = 32,
                                .text = {"AB", 2},
                                .text_style = {.letter_spacing = 2},
                                .color = {255, 255, 255, 255}};
        cui_draw_list list = {&cmd, 1, 100, 100};
        assert(!cui_software_render(r, &list, (cui_color){0}));
        cui_software_destroy(r);
        cui_font_close(font);
        return 0;
    }
    control_labels_keep_shaped_height(font);
    clusters(font, "AV fi ffi");
    clusters(font, "a\xcc\x81"
                   "b");
    clusters(font, "A\xe2\x80\x8b"
                   "B");
    clusters(font, "M");
    clusters(font, "");
    if (argc > 2) {
        cui_font *arabic = cui_font_open(argv[2]);
        assert(arabic);
        clusters(arabic, "سلام");
        clusters(arabic, "مرحبا بالعالم");
        rtl_text_view(arabic);
        cui_font *fallbacks[] = {arabic};
        assert(cui_font_set_fallbacks(font, fallbacks, 1));
        clusters(font, "abc مرحبا 123");
        mixed_text_view(font);
        styled_directional_text_view_drag(font);
        bidi_text_view_drag_across_blocks(font);
        bidi_text_view_drag_between_views(font);
        bidi_text_view_table_drag_stays_spatial(font);
        wrapped_bidi_text_view(font);
        bidi_text_view_across_styles(font);
        drag_between_reordered_number_spans(font);
        interleaved_bidi_text_view_styles(font, false);
        interleaved_bidi_text_view_styles(font, true);
        bidi_style_boundary_with_combining_mark(font);
        long_wrapped_bidi_text_view(font);
        bidi_text_view_separators_and_colors(font);
        assert(cui_font_set_fallbacks(font, NULL, 0));
        cui_font_close(arabic);
    }
    cui_text_layout *sentinel = (void *)1;
    assert(cui_font_layout_line(font, cui_string("AB"), 32, tracking(-10000), CUI_BIDI_AUTO_LTR, 0,
                                SIZE_MAX, NULL, &sentinel) == CUI_TEXT_LAYOUT_INVALID);
    assert(sentinel == (void *)1);
    unsupported(font);
    wrapping(font);
    tracking_preserves_intact_lines(font);
    wrap_rechecks_the_moved_word(font);
    scoped_label(font);
    scoped_status_text(font);
    retained(font);
    number_input_tracking(font);
    pixels(font);
    cui_font_close(font);
    puts("letter spacing: clusters, bidi, geometry, wrap and pixels passed");
    return 0;
}
