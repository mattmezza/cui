/* SPDX-License-Identifier: MIT */
#include "cui/cui_components.h"
#include "cui/cui_edit.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static void mail_row(cui_context *ui, float width, cui_str label, bool painted) {
    assert(cui_begin_frame(ui, width, 120, .016f));
    cui_begin_box(ui, 1,
                  (cui_box){.width = width,
                            .fixed_width = true,
                            .row = true,
                            .custom_opacity = painted,
                            .opacity = .5f});
    const cui_text_ellipsis_options options = {
        .width = -1, .font_size = 16, .color = {0, 0, 0, 255}};
    if (painted) {
        cui_text_gradient_stop stops[] = {{0, {245, 30, 0, 255}}, {1, {0, 30, 245, 255}}};
        const cui_text_paint paint = {
            .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1, .stops = stops, .stop_count = 2};
        assert(cui_text_ellipsis_painted(ui, 2, label, options, paint));
        stops[0].color = (cui_color){0};
    } else
        assert(cui_text_ellipsis(ui, 2, label, options));
    cui_begin_box(ui, 3, (cui_box){.width = 24, .height = 24, .fixed_width = true});
    cui_text(ui, cui_string("*"), 16, (cui_color){0, 0, 0, 255});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    assert(fabsf(cui_bounds(ui, 3).w - 24) < .01f);
    assert(cui_bounds(ui, 3).x + 24 <= width + .01f);
    size_t count;
    const cui_semantic *sem = cui_semantics(ui, &count);
    assert(count == 1 && sem[0].name.length == label.length);
    assert(!memcmp(sem[0].name.data, label.data, label.length));
    bool ellipsis = false;
    float painted_right = 0, gradient_end = 0;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *d = &draw.commands[i];
        if (d->type != CUI_DRAW_TEXT || (d->text.length == 1 && d->text.data[0] == '*'))
            continue;
        assert(d->bounds.x + d->bounds.w <= cui_bounds(ui, 2).w + .01f);
        assert(d->text_paint.kind == (painted ? CUI_TEXT_PAINT_LINEAR : CUI_TEXT_PAINT_SOLID));
        if (painted) {
            cui_text_paint paint = d->text_paint;
            assert(paint.x0 == cui_bounds(ui, 2).x && paint.x1 > paint.x0 &&
                   (!gradient_end || fabsf(gradient_end - paint.x1) < .01f));
            assert(paint.stop_count == 2 && paint.stops[0].color.r == 245 &&
                   paint.stops[1].color.b == 245 && paint.stops[0].color.a == 127 &&
                   paint.stops[1].color.a == 127);
            gradient_end = paint.x1;
            painted_right = d->bounds.x + d->bounds.w;
        }
        if (d->text.length == 3 && !memcmp(d->text.data, "…", 3))
            ellipsis = true;
        else {
            assert(d->text.length <= label.length);
            assert(cui_grapheme_boundary(label, d->text.length));
        }
    }
    assert(fabsf(gradient_end - painted_right) < .01f);
    assert(ellipsis == (cui_measure_text(ui, label, 16).width > width - 24 &&
                        cui_measure_text(ui, cui_string("…"), 16).width <= width - 24));
}
static void zero_ids(cui_context *ui) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 100, 100, .016f));
    for (size_t i = 0; i < 2; ++i) {
        cui_avatar(ui, 0, &theme, cui_string("Anonymous"), 24);
        cui_diagnostic diagnostic;
        assert(cui_latest_diagnostic(ui, &diagnostic));
        assert(diagnostic.detail == CUI_DIAGNOSTIC_ZERO_ID);
        assert(strstr(diagnostic.message, "nonzero ID"));
        assert(!strcmp(diagnostic.operation, "cui_avatar"));
        assert(cui_last_error(ui) == CUI_ERROR_INVALID_ACTION);
        cui_clear_error(ui);
        assert(!cui_avatar_ex(ui, 0, &theme, cui_string("Anonymous"), (cui_avatar_options){0}));
        assert(cui_latest_diagnostic(ui, &diagnostic));
        assert(diagnostic.detail == CUI_DIAGNOSTIC_ZERO_ID);
        assert(!strcmp(diagnostic.operation, "cui_avatar_ex"));
        cui_clear_error(ui);
        assert(!cui_tag(ui, 0, &theme, cui_string("Label"), (cui_tag_options){0}));
        assert(cui_latest_diagnostic(ui, &diagnostic));
        assert(diagnostic.detail == CUI_DIAGNOSTIC_ZERO_ID);
        assert(!strcmp(diagnostic.operation, "cui_begin_tag"));
        cui_clear_error(ui);
    }
    assert(!cui_text_ellipsis(ui, 0, cui_string("Label"),
                              (cui_text_ellipsis_options){.width = 50, .font_size = 16}));
    cui_diagnostic diagnostic;
    assert(cui_latest_diagnostic(ui, &diagnostic));
    assert(diagnostic.detail == CUI_DIAGNOSTIC_ZERO_ID);
    assert(!strcmp(diagnostic.operation, "cui_text_ellipsis"));
    cui_clear_error(ui);
    /* Anonymous layout nodes remain legal. */
    cui_begin_box(ui, 0, (cui_box){0});
    cui_begin_box(ui, 0, (cui_box){0});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && draw.count == 0);
    size_t count;
    cui_semantics(ui, &count);
    assert(count == 0);
}

static void aligned_ellipsis(cui_context *ui) {
    const cui_text_gradient_stop gradient[] = {{0, {255, 0, 0, 255}}, {1, {0, 0, 255, 255}}};
    const cui_text_paint paint = {
        .kind = CUI_TEXT_PAINT_LINEAR, .x1 = 1, .stops = gradient, .stop_count = 2};
    const char *const labels[] = {"File\nProject notes", "שלום\xe2\x80\xa8notes",
                                  "e\xcc\x81 and a long draft", "\r\nNotes", "Ready"};
    const float widths[] = {190, 190, 66, 190, 190};
    const cui_text_align alignments[] = {CUI_TEXT_ALIGN_CENTER, CUI_TEXT_ALIGN_START,
                                         CUI_TEXT_ALIGN_LEFT, CUI_TEXT_ALIGN_CENTER,
                                         CUI_TEXT_ALIGN_END};
    for (size_t i = 0; i < sizeof widths / sizeof *widths; ++i) {
        char text[64];
        strcpy(text, labels[i]);
        assert(cui_begin_frame(ui, 240, 100, .016f));
        assert(cui_text_ellipsis_v2(ui, 2, cui_string(text),
                                    (cui_text_ellipsis_options_v2){.width = widths[i],
                                                                   .font_size = 16,
                                                                   .line_height = 28,
                                                                   .alignment = alignments[i],
                                                                   .paint = paint}));
        memset(text, 0, sizeof text);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK && cui_bounds(ui, 2).h == 28);
        size_t count;
        const cui_semantic *sem = cui_semantics(ui, &count);
        assert(count == 1 && sem[0].role == CUI_ROLE_LABEL && sem[0].tab_index == -1);
        assert(sem[0].name.length == strlen(labels[i]) &&
               !memcmp(sem[0].name.data, labels[i], sem[0].name.length));
        const cui_draw_command *prefix = NULL, *tail = NULL;
        for (size_t j = 0; j < draw.count; ++j) {
            const cui_draw_command *command = &draw.commands[j];
            if (command->type != CUI_DRAW_TEXT)
                continue;
            if (command->text.length == 3 && !memcmp(command->text.data, "…", 3))
                tail = command;
            else
                prefix = command;
        }
        assert((tail != NULL) == (i != 4) && (prefix != NULL) == (i != 3));
        if (prefix) {
            assert(cui_grapheme_boundary(cui_string(labels[i]), prefix->text.length));
            assert(!memcmp(prefix->text.data, labels[i], prefix->text.length));
        }
        const cui_text_paint actual = (prefix ? prefix : tail)->text_paint;
        if (prefix && tail) {
            assert(tail->text_paint.x0 == actual.x0 && tail->text_paint.x1 == actual.x1);
            assert((tail->bounds.x < prefix->bounds.x) == (i == 1));
        }
        if (alignments[i] == CUI_TEXT_ALIGN_CENTER)
            assert(fabsf(actual.x0 + actual.x1 - widths[i]) < .01f);
        else if (i == 1 || i == 4)
            assert(fabsf(actual.x1 - widths[i]) < .01f);
        else
            assert(fabsf(actual.x0) < .01f);
    }
    assert(cui_begin_frame(ui, 100, 100, .016f));
    const cui_text_ellipsis_options_v2 narrow = {.width = 1, .font_size = 16};
    assert(!cui_text_ellipsis_v2(ui, 2, cui_string("valid\n\xff"), narrow));
    assert(cui_text_ellipsis_v2(ui, 3, cui_string("Workspace notes"), narrow));
    const cui_draw_list draw = cui_end_frame(ui);
    for (size_t i = 0; i < draw.count; ++i)
        assert(draw.commands[i].type != CUI_DRAW_TEXT);
    assert(cui_last_error(ui) == CUI_OK);
}

static void ellipsis_follows_paragraph_direction(cui_context *ui) {
    const struct {
        const char *text;
        bool rtl;
    } cases[] = {
        {"123\xe2\x80\xa8"
         "שלום",
         true},
        {"123\nשלום", false},
        {"123\xe2\x80\xa9"
         "שלום",
         false},
        {"123\xe2\x80\xa8\xe2\x81\xa7"
         "שלום"
         "\xe2\x81\xa9 notes",
         false},
        {"123\xe2\x80\xa8\xe2\x81\xa6"
         "Memo"
         "\xe2\x81\xa9 שלום",
         true},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        for (size_t end = 0; end < 2; ++end) {
            const cui_str text = cui_string(cases[i].text);
            const cui_text_align align = end ? CUI_TEXT_ALIGN_END : CUI_TEXT_ALIGN_START;
            assert(cui_begin_frame(ui, 220, 80, .016f));
            assert(cui_text_ellipsis_v2(
                ui, 2, text,
                (cui_text_ellipsis_options_v2){.width = 180,
                                               .font_size = 16,
                                               .line_height = 26,
                                               .alignment = align,
                                               .paint.color = {20, 30, 40, 255}}));
            const cui_draw_list draw = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            const cui_draw_command *number = NULL, *marker = NULL;
            for (size_t j = 0; j < draw.count; ++j) {
                const cui_draw_command *command = &draw.commands[j];
                if (command->type == CUI_DRAW_TEXT && command->text.length == 3) {
                    if (!memcmp(command->text.data, "123", 3))
                        number = command;
                    if (!memcmp(command->text.data, "…", 3))
                        marker = command;
                }
            }
            assert(number && marker);
            const bool rtl = cases[i].rtl;
            const cui_rect first = rtl ? marker->bounds : number->bounds;
            const cui_rect last = rtl ? number->bounds : marker->bounds;
            assert(fabsf(first.x + first.w - last.x) < .01f);
            const cui_rect box = cui_bounds(ui, 2);
            if (rtl != (end != 0))
                assert(fabsf(last.x + last.w - box.x - box.w) < .01f);
            else
                assert(fabsf(first.x - box.x) < .01f);
            size_t count;
            const cui_semantic *semantic = cui_semantics(ui, &count);
            assert(count == 1 && semantic[0].name.length == text.length);
            assert(!memcmp(semantic[0].name.data, text.data, text.length));
        }
    }
}

static void clamped_paragraph(cui_context *ui) {
    const char *const examples[] = {
        "Ship the updated workspace guide with the original screenshots and release notes.",
        "Intro\nשלום\xe2\x80\xa8Notes after the break",
        "Alpha\nBeta",
        "\n\nHidden",
        "A label that has no room for the ellipsis",
    };
    const float widths[] = {90, 200, 200, 200, 1};
    const size_t expected_runs[] = {3, 3, 2, 1, 0};
    for (size_t i = 0; i < sizeof examples / sizeof *examples; ++i) {
        char text[128];
        strcpy(text, examples[i]);
        cui_text_gradient_stop stops[] = {{0, {255, 0, 0, 255}}, {1, {0, 0, 255, 255}}};
        const cui_text_clamp_options options = {
            .width = widths[i],
            .font_size = 16,
            .line_height = 28,
            .alignment = CUI_TEXT_ALIGN_START,
            .wrap = i == 1 ? CUI_TEXT_WRAP_ANYWHERE : CUI_TEXT_WRAP_WORDS,
            .paint = {.kind = CUI_TEXT_PAINT_LINEAR,
                      .anchor = i == 1 ? CUI_TEXT_ANCHOR_LINE : CUI_TEXT_ANCHOR_BLOCK,
                      .x1 = 1,
                      .y1 = 1,
                      .stops = stops,
                      .stop_count = 2},
            .max_lines = i == 4 ? 1 : 2,
        };
        assert(cui_begin_frame(ui, 260, 100, .016f));
        assert(cui_text_clamp(ui, 4, cui_string(text), options));
        memset(text, 0, sizeof text);
        stops[0].color = (cui_color){0};
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(cui_bounds(ui, 4).h == 28 * options.max_lines);
        size_t count;
        const cui_semantic *semantics = cui_semantics(ui, &count);
        assert(count == 1 && semantics[0].role == CUI_ROLE_LABEL && semantics[0].tab_index == -1);
        assert(semantics[0].name.length == strlen(examples[i]) &&
               !memcmp(semantics[0].name.data, examples[i], semantics[0].name.length));

        const cui_draw_command *runs[3];
        size_t drawn = 0;
        for (size_t j = 0; j < draw.count; ++j) {
            const cui_draw_command *command = &draw.commands[j];
            if (command->type != CUI_DRAW_TEXT)
                continue;
            assert(drawn < sizeof runs / sizeof *runs);
            runs[drawn++] = command;
            assert(command->text_paint.kind == CUI_TEXT_PAINT_LINEAR);
            assert(command->text_paint.stops[0].color.r == 255);
            assert(command->bounds.x >= 0 && command->bounds.x + command->bounds.w <= widths[i]);
            if (command->text_source.paragraph.length) {
                assert(cui_text_line_source_valid(command->text_source));
                assert(cui_grapheme_boundary(command->text_source.paragraph,
                                             command->text_source.byte_end));
            }
        }
        assert(drawn == expected_runs[i]);
        if (i == 2) {
            assert(runs[1]->text.length == 4 && !memcmp(runs[1]->text.data, "Beta", 4));
        } else if (drawn) {
            const cui_draw_command *marker = runs[drawn - 1];
            assert(marker->text.length == 3 && !memcmp(marker->text.data, "…", 3));
            assert(marker->bounds.y >= 28 && marker->bounds.y < 56);
            assert(marker->text_paint.y1 == 56);
            if (drawn > 1) {
                assert(marker->text_paint.x0 == runs[1]->text_paint.x0 &&
                       marker->text_paint.x1 == runs[1]->text_paint.x1);
                assert((marker->bounds.x < runs[1]->bounds.x) == (i == 1));
            }
        }
    }
    assert(cui_begin_frame(ui, 200, 100, .016f));
    cui_text_clamp_options invalid = {.width = 120, .font_size = 16, .max_lines = 1};
    assert(!cui_text_clamp(ui, 9, cui_string("Valid\n\xff"), invalid));
    invalid.max_lines = CUI_TEXT_CLAMP_MAX_LINES + 1;
    assert(!cui_text_clamp(ui, 9, cui_string("Valid"), invalid));
    cui_end_frame(ui);
    size_t count;
    cui_semantics(ui, &count);
    assert(!count && cui_last_error(ui) == CUI_OK);
}

static void missing_icons(cui_context *ui) {
    cui_theme theme = cui_theme_light();
    cui_str names[2] = {cui_string("unknown-debug-icon"), {0}};
    for (size_t i = 0; i < cui_icon_catalog_count(); ++i)
        if (cui_icon_query(cui_icon_catalog_name(i)) == CUI_ICON_CATALOG_NOT_EMBEDDED) {
            names[1] = cui_icon_catalog_name(i);
            break;
        }
    for (size_t n = 0; n < 2; ++n) {
        if (!names[n].length)
            continue; /* All-assets build has no nonembedded catalog entry. */
        for (unsigned debug = 0; debug < 2; ++debug) {
            assert(cui_begin_frame(ui, 100, 100, .016f));
            assert(cui_icon_named(ui, 40, &theme, names[n],
                                  (cui_icon_options){.debug_placeholder = debug != 0,
                                                     .custom_opacity = true,
                                                     .opacity = .5f,
                                                     .custom_color = true,
                                                     .color = {8, 16, 32, 200},
                                                     .accessible_name = cui_string("Missing")}) ==
                   CUI_ICON_NOT_FOUND);
            cui_draw_list draw = cui_end_frame(ui);
            assert(cui_last_error(ui) == CUI_OK);
            bool border = false;
            for (size_t i = 0; i < draw.count; ++i)
                if (draw.commands[i].type == CUI_DRAW_BORDER) {
                    border = true;
                    assert(draw.commands[i].color.a == 100);
                    assert(draw.commands[i].bounds.w == cui_bounds(ui, 40).w);
                }
            assert(border == (debug != 0));
            if (debug) {
                size_t count;
                const cui_semantic *sem = cui_semantics(ui, &count);
                assert(count == 1 && sem[0].role == CUI_ROLE_IMAGE && sem[0].name.length == 7);
            }
        }
    }
}
static void three_lines(cui_context *ui, void *user) {
    (void)user;
    cui_begin_box(ui, 20, (cui_box){.width = -1});
    cui_text(ui, cui_string("Sender"), 16, (cui_color){11, 22, 33, 255});
    cui_text(ui, cui_string("Subject"), 16, (cui_color){11, 22, 33, 255});
    cui_text(ui, cui_string("Preview"), 16, (cui_color){11, 22, 33, 255});
    cui_end_box(ui);
}
static void button_three_lines(cui_context *ui) {
    cui_theme theme = cui_theme_light();
    assert(cui_begin_frame(ui, 220, 120, .016f));
    cui_button_ex(ui, 10, &theme, cui_string("Mail"),
                  (cui_button_options){.width = 200, .height = 96, .content = three_lines});
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    size_t lines = 0;
    float last_y = -1;
    cui_rect button = cui_bounds(ui, 10);
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *d = &draw.commands[i];
        if (d->type != CUI_DRAW_TEXT || d->color.r != 11)
            continue;
        assert(d->bounds.y > last_y);
        assert(d->bounds.y >= button.y && d->bounds.y + d->bounds.h <= button.y + button.h);
        last_y = d->bounds.y;
        ++lines;
    }
    assert(lines == 3);
}
int main(void) {
    assert(cui_icon_query(cui_string("does-not-exist")) == CUI_ICON_UNKNOWN);
    assert(cui_icon_query(cui_string("filter")) == cui_icon_query(cui_string("funnel")));
    for (size_t i = 0; i < cui_icon_catalog_count(); ++i) {
        cui_str svg;
        bool embedded = cui_icon_asset(cui_icon_catalog_name(i), &svg);
        assert(cui_icon_query(cui_icon_catalog_name(i)) ==
               (embedded ? CUI_ICON_EMBEDDED : CUI_ICON_CATALOG_NOT_EMBEDDED));
        assert(cui_icon_query(cui_icon_catalog_path(i)) ==
               cui_icon_query(cui_icon_catalog_name(i)));
    }
    cui_context *ui = cui_create((cui_config){.max_elements = 128});
    assert(ui);
    missing_icons(ui);
    zero_ids(ui);
    aligned_ellipsis(ui);
    ellipsis_follows_paragraph_direction(ui);
    clamped_paragraph(ui);
    button_three_lines(ui);
    cui_str label =
        cui_string("e\xcc\x81👩‍👩‍👧‍👧 mail subject with a very long title");
    mail_row(ui, 170, label, false);
    mail_row(ui, 95, label, false); /* Resizing must apply immediately, without previous bounds. */
    mail_row(ui, 900, label, false);
    mail_row(ui, 30, label, false);
    mail_row(ui, 24, label, false);
    mail_row(ui, 900, label, true);
    mail_row(ui, 95, label, true);
    mail_row(ui, 58, label, true);
    mail_row(ui, 24, label, true);
    assert(cui_begin_frame(ui, 100, 100, .016f));
    assert(!cui_text_ellipsis(ui, 2, cui_string("two\nlines"),
                              (cui_text_ellipsis_options){.width = 50, .font_size = 16}));
    cui_end_frame(ui);
    cui_destroy(ui);
    return 0;
}
