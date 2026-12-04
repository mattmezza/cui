/* SPDX-License-Identifier: MIT */
#include "../../src/components/cui_description_layout_internal.h"
#include "cui/cui_description.h"
#include <assert.h>
#include <math.h>
#include <string.h>
static void near(float a, float b) {
    assert(fabsf(a - b) < .02f);
}
static void grouping(void) {
    cui_description_item items[] = {{.span = 1},         {.span = 2}, {.span = 1},
                                    {.separator = true}, {.span = 8}, {.span = 0}};
    size_t cursor = 0;
    cui_description_row row;
    assert(cui_description_next_row(items, 6, 3, &cursor, &row));
    assert(row.first == 0 && row.count == 2 && row.spans == 3 && cursor == 2);
    near(cui_description_fraction(&row, 1, 3), 1.f / 3);
    assert(cui_description_next_row(items, 6, 3, &cursor, &row));
    assert(row.count == 1 && cursor == 3);
    near(cui_description_fraction(&row, 1, 3), 1);
    assert(cui_description_next_row(items, 6, 3, &cursor, &row) && row.separator);
    assert(cui_description_next_row(items, 6, 3, &cursor, &row) && row.spans == 8);
    near(cui_description_fraction(&row, 8, 3), 1);
    assert(cui_description_next_row(items, 6, 3, &cursor, &row) && row.spans == 1);
    assert(!cui_description_next_row(items, 6, 3, &cursor, &row));
    row = (cui_description_row){.count = 2, .spans = 3};
    near(cui_description_fraction(&row, 1, 4), .375f);
    near(cui_description_fraction(&row, 2, 4), .625f);
    assert(!cui_description_next_row(NULL, 6, 3, &cursor, &row));
}
static unsigned callbacks;
static void custom(cui_context *ui, const cui_theme *theme, cui_id id, void *user) {
    assert(theme->font_size > 0 && user == &callbacks);
    callbacks++;
    cui_begin_box(ui, id ^ 1337, (cui_box){.width = 15, .height = 47});
    cui_end_box(ui);
}
static void layout(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    cui_context *ui = cui_create((cui_config){.width = 800, .height = 600});
    assert(ui);
    cui_description_item items[] = {
        {.id = 100, .label = {"Name", 4}, .value = {"Ada", 3}},
        {.id = 200, .label = {"Role", 4}, .value = {"Engineer", 8}, .span = 2},
        {.id = 300, .separator = true},
        {.id = 400, .label = {"Custom", 6}, .render_value = custom, .value_user = &callbacks}};
    for (unsigned t = 0; t < 4; ++t)
        for (unsigned size = 0; size < 4; ++size)
            for (unsigned vertical = 0; vertical < 2; ++vertical)
                for (unsigned plain = 0; plain < 2; ++plain) {
                    cui_description_options o = cui_description_options_default();
                    o.columns = 4;
                    o.size = (cui_description_size)size;
                    o.vertical = vertical != 0;
                    o.unbordered = plain != 0;
                    o.custom_label_width = true;
                    o.label_width = 70;
                    for (unsigned resize = 0; resize < 2; ++resize) {
                        float width = resize ? 720 : 600;
                        assert(cui_begin_frame(ui, 800, 600, .016f));
                        cui_begin_box(ui, 1, (cui_box){.width = width});
                        assert(cui_description_list(ui, 2, &themes[t], items, 4, o));
                        cui_end_box(ui);
                        cui_end_frame(ui);
                        cui_rect a = cui_bounds(ui, 100), b = cui_bounds(ui, 200);
                        float inner = width - (plain ? 0 : 2);
                        near(a.w, inner * .375f);
                        near(b.w, inner * .625f);
                        near(b.x, a.x + a.w);
                        assert(a.h > 0 && b.h > 0);
                        near(cui_bounds(ui, 300).h, 8);
                        assert(cui_bounds(ui, 400).h >= 47);
                        size_t count;
                        const cui_semantic *sem = cui_semantics(ui, &count);
                        assert(count == 6);
                        for (size_t n = 0; n < count; ++n)
                            assert(sem[n].tab_index == -1 && (sem[n].role == CUI_ROLE_LABEL ||
                                                              sem[n].role == CUI_ROLE_GROUP));
                    }
                }
    assert(callbacks == 128);
    cui_description_item wrap[] = {{.id = 100,
                                    .label = {"Label", 5},
                                    .value = {"one two three four five six seven eight", 38}},
                                   {.id = 200, .label = {"Other", 5}, .value = {"short", 5}}};
    cui_description_options o = cui_description_options_default();
    o.columns = 2;
    o.width = 300;
    o.custom_label_width = o.label_width_percent = true;
    o.label_width = .4f;
    assert(cui_begin_frame(ui, 800, 600, .016f));
    assert(cui_description_list(ui, 2, themes, wrap, 2, o));
    cui_end_frame(ui);
    cui_rect a = cui_bounds(ui, 100), b = cui_bounds(ui, 200);
    near(a.w, 149);
    near(a.h, b.h);
    assert(a.h > 2 * themes[0].font_size * 1.618034f);
    size_t semantics_count;
    const cui_semantic *semantics = cui_semantics(ui, &semantics_count);
    assert(semantics_count == 5);
    /* Label body excludes horizontal padding and the right border. */
    near(semantics[1].bounds.w, 149 * .4f - 17);
    near(semantics[1].bounds.x, a.x + 8);
    assert(cui_begin_frame(ui, 800, 600, .016f));
    items[1].id = items[0].id;
    assert(!cui_description_list(ui, 2, themes, items, 4, cui_description_options_default()));
    assert(!cui_description_list(ui, 0, themes, NULL, 0, cui_description_options_default()));
    cui_end_frame(ui);
    cui_destroy(ui);
}

static void design_sizes(void) {
    cui_context *ui = cui_create((cui_config){.width = 1800, .height = 1800});
    assert(ui);
    cui_theme theme = cui_theme_light();
    cui_description_item item = {.id = 100, .label = {"Owner", 5}, .value = {"Ada", 3}};
    for (int n = CUI_DESIGN_XS; n <= CUI_DESIGN_9XL; n++) {
        cui_design_metrics m;
        assert(cui_design_measure((cui_design_size)n, 1, &m));
        cui_begin_frame(ui, 1800, 1800, .016f);
        assert(cui_description_list(
            ui, 2, &theme, &item, 1,
            (cui_description_options){.width = 1600, .design_size = (cui_design_size)n}));
        cui_draw_list draw = cui_end_frame(ui);
        size_t value = 0, label = 0;
        for (size_t i = 0; i < draw.count; i++) {
            cui_draw_command c = draw.commands[i];
            if (c.type != CUI_DRAW_TEXT)
                continue;
            const cui_text_line_source source = c.text_source;
            if (source.paragraph.length == 3 && !memcmp(source.paragraph.data, "Ada", 3)) {
                assert(source.byte_start == value);
                value = source.byte_end;
                near(c.font_size, m.font_size);
            } else if (source.paragraph.length == 5 && !memcmp(source.paragraph.data, "Owner", 5)) {
                assert(source.byte_start == label);
                label = source.byte_end;
                near(c.font_size, m.font_size * .875f);
            }
        }
        assert(value == 3 && label == 5 && cui_last_error(ui) == CUI_OK);
    }
    cui_begin_frame(ui, 1800, 1800, .016f);
    assert(!cui_description_list(ui, 2, &theme, &item, 1,
                                 (cui_description_options){.design_size = (cui_design_size)99}));
    assert(cui_end_frame(ui).count == 0 && cui_last_error(ui) == CUI_OK);
    cui_destroy(ui);
}

static void narrow_default_label(void) {
    cui_context *ui = cui_create((cui_config){.width = 390, .height = 600});
    cui_theme theme = cui_theme_light();
    cui_description_item item = {
        .id = 100, .label = {"Created", 7}, .value = {"12 October 2026", 15}};
    cui_description_options options = cui_description_options_default();
    options.width = 272;
    options.columns = 1;
    options.design_size = CUI_DESIGN_XL;
    assert(ui && cui_begin_frame(ui, 390, 600, .016f));
    assert(cui_description_list(ui, 2, &theme, &item, 1, options));
    cui_draw_list draw = cui_end_frame(ui);
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    cui_rect label = {0}, value = {0};
    for (size_t i = 0; i < count; i++) {
        if (semantics[i].name.length == 7 && !memcmp(semantics[i].name.data, "Created", 7))
            label = semantics[i].bounds;
        if (semantics[i].name.length == 15 &&
            !memcmp(semantics[i].name.data, "12 October 2026", 15))
            value = semantics[i].bounds;
    }
    assert(label.w > 0 && label.w <= 120 && value.w > 0);
    assert(value.x >= label.x + label.w && value.x + value.w <= 272);
    assert(value.h > theme.font_size);
    assert(draw.count > 0 && cui_last_error(ui) == CUI_OK);
    options.width = 180;
    assert(cui_begin_frame(ui, 390, 600, .016f));
    assert(cui_description_list(ui, 2, &theme, &item, 1, options));
    cui_end_frame(ui);
    semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        if (semantics[i].name.length == 7 && !memcmp(semantics[i].name.data, "Created", 7))
            assert(semantics[i].bounds.w < 90);
    cui_destroy(ui);
}

static const cui_semantic *named_label(cui_context *ui, const char *name) {
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    const size_t length = strlen(name);
    for (size_t i = 0; i < count; i++)
        if (semantics[i].role == CUI_ROLE_LABEL && semantics[i].name.length == length &&
            !memcmp(semantics[i].name.data, name, length))
            return &semantics[i];
    return NULL;
}

static void sibling_allocated_labels(void) {
    cui_context *ui = cui_create((cui_config){.width = 980, .height = 1000});
    const cui_theme theme = cui_theme_light();
    const char *summary = "Ready after the final quality review";
    const cui_description_item items[] = {
        {.id = 101, .label = {"Area", 4}, .value = cui_string(summary)},
        {.id = 102, .label = {"Team", 4}, .value = {"Core", 4}, .span = 2},
    };
    const struct {
        float width, label_width;
        bool percent;
    } cases[] = {
        {980, 0, false}, {515, 0, false}, {980, 0, false}, {980, .65f, true}, {515, 60, false}};
    cui_description_options options = cui_description_options_default();
    options.width = -1;
    options.columns = 4;
    float wide_height = 0, wide_following_y = 0;
    cui_id value_id = 0;
    assert(ui);
    for (size_t frame = 0; frame < sizeof cases / sizeof *cases; ++frame) {
        const float width = cases[frame].width;
        options.label_width = cases[frame].label_width;
        options.custom_label_width = options.label_width > 0;
        options.label_width_percent = cases[frame].percent;
        assert(cui_begin_frame(ui, width, 1000, .016f));
        cui_begin_box(ui, 10, (cui_box){.width = width - 20, .gap = 14});
        cui_begin_box(ui, 11, (cui_box){.width = -1, .row = true, .padding = 10, .gap = 12});
        assert(cui_description_list(ui, 12, &theme, items, 2, options));
        cui_begin_box(ui, 13, (cui_box){.width = 220, .height = 24});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_begin_box(ui, 14, (cui_box){.width = 20, .height = 20});
        cui_end_box(ui);
        cui_end_box(ui);
        cui_end_frame(ui);
        const cui_rect list = cui_bounds(ui, 12), first = cui_bounds(ui, 101);
        const cui_rect second = cui_bounds(ui, 102), following = cui_bounds(ui, 14);
        near(list.w, width - 20 - 20 - 12 - 220);
        near(cui_bounds(ui, 13).x, list.x + list.w + 12);
        near(first.w, (list.w - 2) * .375f);
        near(second.w, (list.w - 2) * .625f);
        near(second.x, first.x + first.w);
        const cui_semantic *area = named_label(ui, "Area"), *team = named_label(ui, "Team");
        const cui_semantic *value = named_label(ui, summary);
        assert(area && team && value && value->tab_index == -1);
        float first_lane = fminf(120, first.w * .5f), second_lane = fminf(120, second.w * .5f);
        if (options.custom_label_width) {
            first_lane = options.label_width;
            second_lane = options.label_width;
            if (options.label_width_percent) {
                first_lane *= first.w;
                second_lane *= second.w;
            }
        }
        near(area->bounds.w, first_lane - 17);
        near(team->bounds.w, second_lane - 18);
        near(value->bounds.x, first.x + first_lane + 8);
        near(value->bounds.w, first.w - first_lane - 16);
        assert(value->bounds.w > 0 && cui_last_error(ui) == CUI_OK);
        if (frame == 0) {
            value_id = value->id;
            wide_height = value->bounds.h;
            wide_following_y = following.y;
        } else {
            assert(value->id == value_id);
        }
        if (frame == 1)
            assert(value->bounds.h > wide_height && following.y > wide_following_y);
        if (frame == 2) {
            near(value->bounds.h, wide_height);
            near(following.y, wide_following_y);
        }
    }
    cui_destroy(ui);
}

static void pane_typography(void) {
    cui_context *ui = cui_create((cui_config){.width = 660, .height = 800});
    const cui_theme theme = cui_theme_light();
    const char *value = "Ready for wider deployment after the final quality review";
    const cui_description_item items[] = {
        {.id = 101, .label = {"Area", 4}, .value = cui_string(value)},
        {.id = 102, .label = {"Team", 4}, .value = {"Core", 4}},
    };
    cui_description_options options = cui_description_options_default();
    options.columns = 2;
    const cui_text_defaults_v2 type = {
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT |
                  CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_ITALIC,
        .font_size = 24,
        .line_height = 30,
        .style = {.family = 7, .weight = CUI_TEXT_WEIGHT_SEMIBOLD, .italic = true},
    };
    assert(ui);
    float wide_height = 0;
    cui_id label_id = 0, value_id = 0;
    for (size_t frame = 0; frame < 3; ++frame) {
        const bool narrow = frame == 1;
        const float width = narrow ? 224 : 620;
        assert(cui_begin_frame(ui, 660, 800, .016f));
        cui_begin_box(ui, 10, (cui_box){.width = width, .padding = 10});
        assert(cui_set_text_defaults_v2(ui, type));
        options.width = narrow ? -1 : 0;
        options.design_size = frame == 2 ? CUI_DESIGN_SM : CUI_DESIGN_INHERIT;
        assert(cui_description_list(ui, 11, &theme, items, 2, options));
        cui_end_box(ui);
        const cui_draw_list list = cui_end_frame(ui);
        near(cui_bounds(ui, 11).w, width - 20);
        const cui_semantic *label = named_label(ui, "Area"), *content = named_label(ui, value);
        assert(label && content && label->tab_index == -1 && content->tab_index == -1);
        if (frame == 0) {
            wide_height = content->bounds.h;
            label_id = label->id;
            value_id = content->id;
        } else {
            assert(label->id == label_id && content->id == value_id);
        }
        if (narrow) {
            near(label->bounds.w, 33.5f);
            assert(content->bounds.w > 30 && content->bounds.h > wide_height);
        }
        cui_design_metrics small;
        assert(cui_design_measure(CUI_DESIGN_SM, theme.font_size / 16, &small));
        float font = frame == 2 ? small.font_size : 24;
        bool label_painted = false, value_painted = false;
        for (size_t i = 0; i < list.count; i++) {
            const cui_draw_command *draw = &list.commands[i];
            if (draw->type != CUI_DRAW_TEXT)
                continue;
            assert(draw->text_style.family == 7 && draw->text_style.italic &&
                   draw->text_style.weight == CUI_TEXT_WEIGHT_SEMIBOLD);
            near(draw->bounds.h, 30);
            if (!memcmp(&draw->color, &theme.description_list_label_foreground,
                        sizeof draw->color)) {
                near(draw->font_size, font * .875f);
                label_painted = true;
            } else {
                near(draw->font_size, font);
                value_painted = true;
            }
        }
        assert(label_painted && value_painted && cui_last_error(ui) == CUI_OK);
    }
    cui_destroy(ui);
}

static void measure_built_in_rows(void) {
    cui_context *ui = cui_create((cui_config){.width = 900, .height = 1400});
    const cui_theme theme = cui_theme_dark();
    const cui_description_item items[] = {
        {.id = 100, .label = {"Release", 7}, .value = cui_string("After the final quality review")},
        {.id = 200, .label = {"Assigned to", 11}, .value = cui_string("Core"), .span = 2},
        {.id = 300, .separator = true},
        {.id = 400, .label = cui_string("Area\nOwner"), .value = cui_string(""), .span = 6},
    };
    const cui_text_defaults_v2 type = {
        .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT,
        .font_size = 20,
        .line_height = 27.5f,
    };
    assert(ui);
    for (unsigned variant = 0; variant < 12; ++variant) {
        cui_description_options o = cui_description_options_default();
        o.width = variant % 3 == 0 ? 360 : 610;
        o.vertical = (variant & 1) != 0;
        o.unbordered = (variant & 2) != 0;
        o.design_size = variant & 4 ? CUI_DESIGN_XL : CUI_DESIGN_INHERIT;
        o.custom_label_width = variant >= 4;
        o.label_width_percent = variant >= 8;
        o.label_width = o.label_width_percent ? .35f : 64;
        assert(cui_begin_frame(ui, 900, 1400, .016f));
        cui_begin_box(ui, 10, (cui_box){.width = o.width});
        const cui_text_defaults_v2 defaults = variant & 1 ? type : (cui_text_defaults_v2){0};
        assert(cui_set_text_defaults_v2(ui, defaults));
        float predicted;
        assert(cui_description_measure_height(ui, &theme, items, 4, o, defaults, &predicted));
        assert(cui_description_list(ui, 20, &theme, items, 4, o));
        cui_end_box(ui);
        cui_end_frame(ui);
        near(cui_bounds(ui, 20).h, predicted);
    }
    cui_destroy(ui);
}

int main(void) {
    measure_built_in_rows();
    sibling_allocated_labels();
    pane_typography();
    narrow_default_label();
    design_sizes();
    grouping();
    layout();
    return 0;
}
