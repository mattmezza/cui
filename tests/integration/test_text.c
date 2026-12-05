/* SPDX-License-Identifier: MIT */
#include "cui/cui_text.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
    cui_font *font;
    unsigned styled_calls, metrics_calls;
    uint32_t family;
} text_host;
static cui_size text_measure(void *user, cui_str text, float size) {
    text_host *host = user;
    return cui_font_measure(host->font, text, size);
}
static cui_size text_measure_styled(void *user, cui_str text, float size, cui_text_style style) {
    text_host *host = user;
    ++host->styled_calls;
    host->family = style.family;
    return cui_font_measure_styled(host->font, text, size, style);
}
static bool text_metrics(void *user, float size, cui_text_style style, cui_font_metrics *out) {
    text_host *host = user;
    ++host->metrics_calls;
    host->family = style.family;
    return cui_font_get_metrics(host->font, size, style, out);
}
static const char *font_path(const char *env, const char *const *paths, size_t count) {
    const char *requested = getenv(env);
    if (requested) {
        cui_font *f = cui_font_open(requested);
        assert(f);
        cui_font_close(f);
        return requested;
    }
    for (size_t i = 0; i < count; ++i) {
        cui_font *f = cui_font_open(paths[i]);
        if (f) {
            cui_font_close(f);
            return paths[i];
        }
    }
    return NULL;
}
typedef struct {
    uint64_t hash;
    unsigned glyphs;
} glyph_probe;
static void glyph(void *user, int x, int y, int w, int h, int pitch, const unsigned char *data) {
    glyph_probe *p = user;
    p->hash = p->hash * 1099511628211ULL + (unsigned)x;
    p->hash = p->hash * 1099511628211ULL + (unsigned)y;
    p->hash = p->hash * 1099511628211ULL + (unsigned)w;
    p->hash = p->hash * 1099511628211ULL + (unsigned)h;
    ++p->glyphs;
    assert(pitch >= w || !h);
    for (int row = 0; row < h; ++row)
        for (int col = 0; col < w; ++col)
            p->hash = p->hash * 1099511628211ULL + data[row * pitch + col];
}
static glyph_probe draw(cui_font *font, cui_text_style style) {
    glyph_probe p = {UINT64_C(1469598103934665603), 0};
    assert(cui_font_draw_styled(font, cui_string("WiiW"), 24, style, 0, 0, glyph, &p));
    assert(p.glyphs > 0);
    return p;
}
static void matches(cui_font *root, cui_text_style style, cui_font *face) {
    cui_size selected = cui_font_measure_styled(root, cui_string("WiiW"), 24, style);
    cui_size actual = cui_font_measure(face, cui_string("WiiW"), 24);
    assert(selected.width == actual.width && selected.height == actual.height);
    cui_font_metrics a, b;
    assert(cui_font_get_metrics(root, 24, style, &a));
    assert(cui_font_get_metrics(face, 24, (cui_text_style){0}, &b));
    assert(a.ascent == b.ascent && a.descent == b.descent && a.line_height == b.line_height);
    glyph_probe x = draw(root, style), y = draw(face, (cui_text_style){0});
    assert(x.hash == y.hash && x.glyphs == y.glyphs);
}
static void layout(cui_context *ui, cui_font *root, cui_font *first, cui_font *second) {
    assert(cui_begin_frame(ui, 600, 300, .016f));
    cui_text_ex(ui, cui_string("WiiW"), 24, (cui_color){0, 0, 0, 255}, 0,
                (cui_text_style){.family = 31});
    cui_text_ex(ui, cui_string("WiiW"), 24, (cui_color){0, 0, 0, 255}, 0,
                (cui_text_style){.family = 32});
    cui_draw_list list = cui_end_frame(ui);
    unsigned found = 0;
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].type == CUI_DRAW_TEXT) {
            cui_draw_command c = list.commands[i];
            assert(c.text_style.family == (found == 0 ? 31U : 32U));
            cui_font *face = found == 0 ? first : second;
            assert(fabsf(c.bounds.w - cui_font_measure(face, cui_string("WiiW"), 24).width) < .01f);
            glyph_probe expected = draw(face, (cui_text_style){0});
            glyph_probe actual = draw(root, c.text_style);
            assert(actual.hash == expected.hash);
            ++found;
        }
    assert(found == 2 && cui_last_error(ui) == CUI_OK);
}
static unsigned char *font_bytes(const char *path, size_t *size) {
    FILE *file = fopen(path, "rb");
    assert(file && !fseek(file, 0, SEEK_END));
    long length = ftell(file);
    assert(length > 0 && !fseek(file, 0, SEEK_SET));
    unsigned char *bytes = malloc((size_t)length);
    assert(bytes && fread(bytes, 1, (size_t)length, file) == (size_t)length);
    assert(!fclose(file));
    *size = (size_t)length;
    return bytes;
}
static void memory_font(const char *path) {
    const unsigned char invalid[] = {0, 1, 2, 3};
    assert(!cui_font_open_memory(NULL, 1));
    assert(!cui_font_open_memory(invalid, 0));
    assert(!cui_font_open_memory(invalid, sizeof invalid));
    assert(!cui_font_open_memory(invalid, SIZE_MAX));
    size_t size;
    unsigned char *bytes = font_bytes(path, &size);
    cui_font *memory = cui_font_open_memory(bytes, size);
    cui_font *disk = cui_font_open(path);
    assert(memory && disk);
    matches(memory, (cui_text_style){0}, disk);
    cui_text_style style = {.family = 42};
    assert(cui_font_set_style(disk, style, memory));
    matches(disk, style, memory);
    assert(cui_font_set_style(disk, style, NULL));
    cui_font *fallbacks[] = {memory};
    assert(cui_font_set_fallbacks(disk, fallbacks, 1));
    assert(cui_font_set_fallbacks(disk, NULL, 0));
    cui_text_layout *layout = NULL;
    cui_text_layout_status status =
        cui_font_layout_line(memory, cui_string("WiiW"), 24, (cui_text_style){0}, CUI_BIDI_AUTO_LTR,
                             0, SIZE_MAX, NULL, &layout);
    assert(status == CUI_TEXT_LAYOUT_OK || status == CUI_TEXT_LAYOUT_UNAVAILABLE);
    cui_font_close(memory);
    if (status == CUI_TEXT_LAYOUT_OK) {
        glyph_probe probe = {UINT64_C(1469598103934665603), 0};
        assert(cui_text_layout_draw(layout, 0, 0, glyph, &probe));
        glyph_probe expected = draw(disk, (cui_text_style){0});
        assert(probe.hash == expected.hash && probe.glyphs == expected.glyphs);
        cui_text_layout_destroy(layout);
    }
    cui_font_close(disk);
    free(bytes);
}
static void variation_frame(cui_context *ui, cui_text_style style, float width, size_t rows) {
    assert(cui_begin_frame(ui, 240, 160, 0));
    cui_begin_box(ui, 1, (cui_box){.width = width});
    assert(cui_text_paragraph(
        ui, cui_string("WW WW"),
        (cui_text_paragraph_options){
            .font_size = 24, .line_height = 30, .style = style, .paint.color = {0, 0, 0, 255}}));
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    assert(list.count == rows && cui_bounds(ui, 1).h == (float)rows * 30);
    for (size_t i = 0; i < list.count; ++i)
        assert(list.commands[i].type == CUI_DRAW_TEXT &&
               list.commands[i].text_style.family == style.family);
    assert(cui_last_error(ui) == CUI_OK);
}
static void weight_variants(const char *path, const char *static_path) {
    const uint32_t width_tag = CUI_FONT_AXIS_TAG('w', 'd', 't', 'h');
    const uint32_t weight_tag = CUI_FONT_AXIS_TAG('w', 'g', 'h', 't');
    const cui_font_axis regular_axes[] = {{width_tag, 60}, {weight_tag, 425}};
    const cui_font_axis bold_axes[] = {{width_tag, 60}, {weight_tag, 775.5f}};
    const cui_font_axis wide = {width_tag, 140};
    cui_font *font = cui_font_open(path);
    cui_font *regular = cui_font_open_with_axes(path, regular_axes, 2);
    cui_font *bold = cui_font_open_with_axes(path, bold_axes, 2);
    cui_font *expanded = cui_font_open_with_axes(path, &wide, 1);
    assert(font && regular && bold && expanded);

    const cui_text_style body = {.family = 25};
    const cui_text_style heading = {.family = 25, .weight = CUI_TEXT_WEIGHT_BOLD};
    const cui_text_style italic = {.family = 25, .italic = true};
    const cui_text_style unlisted = {.family = 25, .weight = CUI_TEXT_WEIGHT_BLACK};
    assert(cui_font_set_style(font, italic, expanded));
    const cui_font_weight_variant weights[] = {{body.weight, 425}, {heading.weight, 775.5f}};
    const cui_font_weight_variants variants = {
        .family = 25, .weights = weights, .weight_count = 2, .axes = regular_axes, .axis_count = 1};
    assert(cui_font_register_weight_variants(font, path, variants));
    matches(font, body, regular);
    matches(font, heading, bold);
    matches(font, italic, expanded);
    matches(font, unlisted, regular);
    assert(draw(font, body).hash != draw(font, heading).hash);

    cui_font_weight_variant invalid[] = {{body.weight, 400}, {heading.weight, 999}};
    cui_font_weight_variants replace = variants;
    replace.weights = invalid;
    replace.axes = &wide;
    assert(!cui_font_register_weight_variants(font, path, replace));
    invalid[1] = invalid[0];
    assert(!cui_font_register_weight_variants(font, path, replace));
    replace.weights = weights;
    assert(!cui_font_register_weight_variants(font, static_path, replace));
    replace.axes = &bold_axes[1];
    assert(!cui_font_register_weight_variants(font, path, replace));
    replace.axes = &wide;
    replace.family = 0;
    assert(!cui_font_register_weight_variants(font, path, replace));
    matches(font, body, regular);
    matches(font, heading, bold);

    cui_context *ui = cui_create((cui_config){.measure_styled = cui_font_measure_styled,
                                              .measure_user = font,
                                              .text_geometry_line = cui_font_text_geometry_line});
    assert(ui);
    const cui_str sample = cui_string("WW WW");
    const float lane = (cui_font_measure(regular, sample, 24).width +
                        cui_font_measure(expanded, sample, 24).width) /
                       2;
    variation_frame(ui, body, lane, 1);
    const cui_font_weight_variant wide_regular = {body.weight, 400};
    replace = (cui_font_weight_variants){
        .family = 25, .weights = &wide_regular, .weight_count = 1, .axes = &wide, .axis_count = 1};
    assert(cui_font_register_weight_variants(font, path, replace));
    cui_text_metrics_changed(ui);
    variation_frame(ui, body, lane, 2);
    matches(font, body, expanded);
    matches(font, heading, bold);
    matches(font, italic, expanded);
    matches(font, unlisted, expanded);
    cui_destroy(ui);
    cui_font_close(font);
    cui_font_close(regular);
    cui_font_close(bold);
    cui_font_close(expanded);
}
static void variable_font(const char *path, const char *static_path) {
    const cui_font_axis narrow = {CUI_FONT_AXIS_TAG('w', 'd', 't', 'h'), 60};
    const cui_font_axis wide = {narrow.tag, 140};
    const cui_font_axis heavy[] = {narrow, {CUI_FONT_AXIS_TAG('w', 'g', 'h', 't'), 812.5f}};
    const cui_text_style normal = {0};
    const cui_str sample = cui_string("WW WW");
    cui_font *root = cui_font_open(path);
    cui_font *compact = cui_font_open_with_axes(path, &narrow, 1);
    cui_font *expanded = cui_font_open_with_axes(path, &wide, 1);
    size_t size;
    unsigned char *bytes = font_bytes(path, &size);
    cui_font *memory = cui_font_open_memory_with_axes(bytes, size, heavy, 2);
    assert(root && compact && expanded && memory);
    const float narrow_width = cui_font_measure(compact, sample, 24).width;
    const float normal_width = cui_font_measure(root, sample, 24).width;
    const float wide_width = cui_font_measure(expanded, sample, 24).width;
    assert(0 < narrow_width && narrow_width < normal_width && normal_width < wide_width);
    assert(cui_font_measure(memory, sample, 24).width == narrow_width);
    assert(draw(memory, normal).hash != draw(compact, normal).hash);

    const cui_text_style title = {.family = 31, .weight = CUI_TEXT_WEIGHT_EXTRA_BOLD};
    cui_font_axis axes[] = {heavy[0], heavy[1]};
    assert(cui_font_register_style_with_axes(root, title, path, axes, 2));
    axes[0] = wide;
    matches(root, title, memory);
    const cui_font_axis invalid[] = {
        {narrow.tag, NAN},
        {narrow.tag, INFINITY},
        {narrow.tag, 59.9f},
        {narrow.tag, 140.1f},
        {CUI_FONT_AXIS_TAG('b', 'a', 'd', '!'), 1},
    };
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        assert(!cui_font_open_with_axes(path, &invalid[i], 1));
        assert(!cui_font_register_style_with_axes(root, title, path, &invalid[i], 1));
    }
    const cui_font_axis duplicate[] = {narrow, wide};
    assert(!cui_font_register_style_with_axes(root, title, path, duplicate, 2));
    assert(!cui_font_register_style_with_axes(root, title, static_path, &wide, 1));
    assert(!cui_font_register_style_with_axes(root, title, path, &wide, CUI_FONT_AXIS_MAX + 1));
    assert(!cui_font_register_style_with_axes(root, title, path, NULL, 1));
    matches(root, title, memory);
    cui_text_layout *saved = NULL;
    const cui_text_layout_status status = cui_font_layout_line(
        root, cui_string("WiiW"), 24, title, CUI_BIDI_AUTO_LTR, 0, SIZE_MAX, NULL, &saved);
    assert(status == CUI_TEXT_LAYOUT_OK || status == CUI_TEXT_LAYOUT_UNAVAILABLE);

    cui_context *ui = cui_create((cui_config){.measure_styled = cui_font_measure_styled,
                                              .measure_user = root,
                                              .text_geometry_line = cui_font_text_geometry_line});
    assert(ui);
    const float width = (wide_width + narrow_width) / 2;
    variation_frame(ui, title, width, 1);
    assert(cui_font_register_style_with_axes(root, title, path, &wide, 1));
    cui_text_metrics_changed(ui);
    matches(root, title, expanded);
    variation_frame(ui, title, width, 2);
    assert(cui_font_register_style(root, title, path));
    cui_text_metrics_changed(ui);
    matches(root, title, root);
    cui_destroy(ui);
    cui_font_close(root);
    if (saved) {
        glyph_probe raster = {UINT64_C(1469598103934665603), 0};
        assert(cui_text_layout_draw(saved, 0, 0, glyph, &raster));
        assert(raster.hash == draw(memory, normal).hash);
        cui_text_layout_destroy(saved);
    }
    cui_font_close(memory);
    cui_font_close(expanded);
    cui_font_close(compact);
    free(bytes);
}

static void font_collection(const char *path, const char *variable_path) {
    const cui_font_face_index variable = {.collection_index = 1};
    const cui_font_face_index compact = {.collection_index = 1, .named_instance = 1};
    const cui_font_axis narrow = {CUI_FONT_AXIS_TAG('w', 'd', 't', 'h'), 60};
    const cui_font_axis weight = {CUI_FONT_AXIS_TAG('w', 'g', 'h', 't'), 812.5f};
    const cui_font_axis coordinates[] = {narrow, weight};
    const cui_text_style regular = {0};
    const cui_text_style code = {.family = 57, .monospace = true};
    const cui_str sample = cui_string("WW WW");
    cui_font *first = cui_font_open(path);
    cui_font *second = cui_font_open_face(path, variable, NULL, 0);
    cui_font *named = cui_font_open_face(path, compact, NULL, 0);
    cui_font *reference = cui_font_open_with_axes(variable_path, &narrow, 1);
    cui_font *overridden = cui_font_open_with_axes(variable_path, coordinates, 2);
    assert(first && second && named && reference && overridden);
    const float first_width = cui_font_measure(first, sample, 24).width;
    const float second_width = cui_font_measure(second, sample, 24).width;
    const float compact_width = cui_font_measure(named, sample, 24).width;
    assert(first_width > second_width && second_width > compact_width && compact_width > 0);
    matches(named, regular, reference);
    assert(draw(named, regular).hash != draw(overridden, regular).hash);

    size_t size;
    unsigned char *bytes = font_bytes(path, &size);
    cui_font *memory = cui_font_open_memory_face(bytes, size, compact, &weight, 1);
    assert(memory);
    matches(memory, regular, overridden);
    assert(cui_font_register_style_face(first, code, path, compact, &weight, 1));
    matches(first, code, overridden);
    const cui_font_face_index invalid[] = {
        {.collection_index = 2},
        {.named_instance = 1},
        {.collection_index = 1, .named_instance = 42},
        {.collection_index = 1, .named_instance = UINT16_MAX},
    };
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        assert(!cui_font_open_face(path, invalid[i], NULL, 0));
        assert(!cui_font_open_memory_face(bytes, size, invalid[i], NULL, 0));
        assert(!cui_font_register_style_face(first, code, path, invalid[i], NULL, 0));
        matches(first, code, overridden);
    }

    const cui_font_weight_variant weights[] = {{code.weight, weight.value}};
    const cui_font_weight_variants variants = {.family = code.family,
                                               .monospace = true,
                                               .face = compact,
                                               .weights = weights,
                                               .weight_count = 1};
    assert(cui_font_register_memory_weight_variants(first, bytes, size, variants));
    assert(!cui_font_register_memory_weight_variants(first, bytes, SIZE_MAX, variants));
    assert(!cui_font_register_memory_weight_variants(first, NULL, size, variants));
    matches(first, code, overridden);

    cui_text_layout *saved = NULL;
    const cui_text_layout_status status = cui_font_layout_line(
        first, cui_string("WiiW"), 24, code, CUI_BIDI_AUTO_LTR, 0, SIZE_MAX, NULL, &saved);
    assert(status == CUI_TEXT_LAYOUT_OK || status == CUI_TEXT_LAYOUT_UNAVAILABLE);
    assert(cui_font_register_style(first, code, path));
    matches(first, code, first);
    cui_font_close(first);
    if (saved) {
        glyph_probe raster = {UINT64_C(1469598103934665603), 0};
        assert(cui_text_layout_draw(saved, 0, 0, glyph, &raster));
        assert(raster.hash == draw(overridden, regular).hash);
        cui_text_layout_destroy(saved);
    }
    cui_font_close(second);
    cui_font_close(named);
    cui_font_close(reference);
    cui_font_close(overridden);
    cui_font_close(memory);
    free(bytes);
}

int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "--collection")) {
        font_collection(argv[2], argv[3]);
        return 0;
    }
    if (argc == 3) {
        variable_font(argv[1], argv[2]);
        weight_variants(argv[1], argv[2]);
        return 0;
    }
    assert(argc == 1);
    const char *const regular_paths[] = {"/usr/share/fonts/noto/NotoSans-Regular.ttf",
                                         "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                                         "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"};
    const char *const family_paths[] = {"/usr/share/fonts/liberation/LiberationMono-Regular.ttf",
                                        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
                                        "/usr/share/fonts/noto/NotoSansMono-Regular.ttf"};
    const char *regular = font_path("CUI_TEST_FONT", regular_paths, 3),
               *family = font_path("CUI_TEST_FAMILY_FONT", family_paths, 3);
    if (!regular || !family) {
        puts("font-family test skipped: set CUI_TEST_FONT and CUI_TEST_FAMILY_FONT to distinct "
             "faces");
        return 77;
    }
    memory_font(regular);
    cui_font *root = cui_font_open(regular), *mono = cui_font_open(family),
             *other = cui_font_open(regular);
    assert(root && mono && other);
    cui_size sans = cui_font_measure(root, cui_string("WiiW"), 24),
             code = cui_font_measure(mono, cui_string("WiiW"), 24);
    assert(sans.width != code.width);
    cui_text_style normal = {.family = 31}, second = {.family = 32},
                   strong = {.weight = CUI_TEXT_WEIGHT_BOLD, .family = 31},
                   missing = {.weight = CUI_TEXT_WEIGHT_BOLD,
                              .italic = true,
                              .monospace = true,
                              .family = 31};
    matches(root, normal, root);
    assert(cui_font_set_style(root, normal, mono));
    assert(cui_font_set_style(root, second, other));
    assert(cui_font_set_style(root, (cui_text_style){.family = UINT32_MAX}, mono));
    assert(cui_font_set_style(root, normal, mono)); /* Repeated borrowed registration. */
    matches(root, normal, mono);
    matches(root, missing, mono);
    assert(cui_font_set_style(root, strong, other));
    matches(root, strong, other);
    const cui_text_weight added[] = {CUI_TEXT_WEIGHT_THIN, CUI_TEXT_WEIGHT_EXTRA_LIGHT,
                                     CUI_TEXT_WEIGHT_LIGHT, CUI_TEXT_WEIGHT_EXTRA_BOLD,
                                     CUI_TEXT_WEIGHT_BLACK};
    for (size_t i = 0; i < sizeof added / sizeof *added; ++i) {
        cui_text_style request = {.family = 31, .weight = added[i], .italic = true};
        matches(root, request, mono);
        assert(cui_font_register_style(root, request, regular));
        matches(root, request, other);
        request.monospace = true;
        assert(cui_font_set_style(root, request, mono));
        matches(root, request, mono);
        request.monospace = false;
        matches(root, request, other);
        assert(cui_font_set_style(root, request, NULL));
        matches(root, request, mono);
    }
    assert(cui_font_set_style(root, (cui_text_style){.weight = CUI_TEXT_WEIGHT_BOLD}, mono));
    matches(root, (cui_text_style){.weight = CUI_TEXT_WEIGHT_BOLD, .family = 999}, mono);
    matches(root, (cui_text_style){.family = 999}, root);
    assert(!cui_font_set_style(root, normal, root));
    assert(!cui_font_set_style(root, (cui_text_style){0}, mono));
    assert(!cui_font_set_style(root, (cui_text_style){.weight = (cui_text_weight)99, .family = 31},
                               mono));
    text_host host = {.font = root};
    cui_context *ui = cui_create((cui_config){.width = 600,
                                              .height = 300,
                                              .measure = text_measure,
                                              .measure_styled = text_measure_styled,
                                              .font_metrics = text_metrics,
                                              .measure_user = &host});
    assert(ui);
    cui_font_metrics actual_metrics, wrapped_metrics;
    assert(cui_font_get_metrics(mono, 24, (cui_text_style){0}, &actual_metrics));
    assert(cui_measure_font_metrics(ui, 24, normal, &wrapped_metrics));
    assert(host.metrics_calls == 1 && host.family == normal.family);
    assert(wrapped_metrics.ascent == actual_metrics.ascent &&
           wrapped_metrics.descent == actual_metrics.descent &&
           wrapped_metrics.line_height == actual_metrics.line_height);
    layout(ui, root, mono, other);
    assert(host.styled_calls > 0 && (host.family == 31 || host.family == 32));
    assert(!cui_font_register_style(root, normal, "/cui-test/missing-family.ttf"));
    matches(root, normal, mono);
    for (unsigned i = 0; i < 8; ++i)
        assert(cui_font_register_style(root, normal, regular));
    matches(root, normal, other);
    assert(!cui_font_register_style(root, normal, "/cui-test/missing-family.ttf"));
    matches(root, normal, other);
    cui_text_metrics_changed(ui);
    layout(ui, root, other, other);
    /* Owned replacement/removal cannot release aliases of separately borrowed faces. */
    matches(root, (cui_text_style){.family = UINT32_MAX}, mono);
    assert(cui_font_set_style(root, normal, mono));
    matches(root, normal, mono);
    cui_text_metrics_changed(ui);
    layout(ui, root, mono, other);
    assert(cui_font_set_style(root, normal, NULL));
    matches(root, normal, root);
    matches(root, strong, other); /* Removing regular does not remove an exact variant. */
    matches(root, missing, root);
    assert(cui_font_set_style(root, (cui_text_style){.family = 456}, NULL));
    assert(!cui_font_register_style(root, (cui_text_style){0}, family));
    cui_font_metrics saved = {31, 7, 45}, out = saved;
    assert(!cui_font_get_metrics(root, NAN, normal, &out));
    assert(out.ascent == saved.ascent && out.descent == saved.descent &&
           out.line_height == saved.line_height);
    assert(cui_font_register_style(root, normal, family)); /* Owned face released at root close. */
    assert(cui_font_register_style(root, (cui_text_style){.family = UINT32_MAX, .italic = true},
                                   regular));
    cui_destroy(ui);
    cui_font_close(root);
    assert(cui_font_measure(mono, cui_string("WiiW"), 24).width == code.width);
    assert(cui_font_measure(other, cui_string("WiiW"), 24).width == sans.width);
    cui_font_close(mono);
    cui_font_close(other);
    puts("font-family measurement metrics layout fallback and ownership passed");
    return 0;
}
