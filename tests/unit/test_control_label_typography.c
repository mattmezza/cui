/* SPDX-License-Identifier: MIT */
#include "cui/cui_radio_group.h"
#include "cui/cui_status.h"
#include <assert.h>
#include <string.h>

static const cui_text_defaults_v2 typography = {
    .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT | CUI_TEXT_DEFAULT_FONT_SIZE |
              CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_COLOR,
    .style = {.family = 5, .weight = CUI_TEXT_WEIGHT_BOLD},
    .font_size = 24,
    .line_height = 36,
    .color = {255, 0, 255, 255}};

static void style_option(cui_context *ui, void *user, cui_id id, bool checked, bool disabled,
                         cui_radio_paint *paint) {
    (void)ui;
    (void)user;
    (void)checked;
    (void)disabled;
    if (id != 42)
        return;
    assert(paint->label.style.family == 5 && paint->label.font_size == 24);
    paint->label.style.weight = CUI_TEXT_WEIGHT_NORMAL;
}

static void expect_label(cui_draw_list draw, const char *name, uint32_t family,
                         cui_text_weight weight, float size, float height, cui_color color) {
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *d = &draw.commands[i];
        if (d->type != CUI_DRAW_TEXT || d->text.length != strlen(name) ||
            memcmp(d->text.data, name, d->text.length))
            continue;
        assert(d->text_style.family == family && d->text_style.weight == weight &&
               d->font_size == size);
        if (height > 0)
            assert(d->bounds.h == height);
        assert(!memcmp(&d->color, &color, sizeof color));
        return;
    }
    assert(false);
}

static void passive_labels(void) {
    const cui_theme theme = cui_theme_light();
    const cui_tag_options tag = {.variant = CUI_TAG_SUCCESS};
    const cui_tag_options sized_tag = {.variant = CUI_TAG_SUCCESS, .design_size = CUI_DESIGN_SM};
    cui_design_metrics design;
    assert(cui_design_measure(CUI_DESIGN_SM, theme.font_size / 16, &design));
    cui_context *ui = cui_create((cui_config){0});
    assert(ui);
    cui_rect initial_badge, initial_tag;
    for (unsigned pass = 0; pass < 3; ++pass) {
        assert(cui_begin_frame(ui, 440, 360, .016f));
        cui_begin_box(ui, 1, (cui_box){.width = 440, .gap = 4});
        cui_begin_box(ui, 2, (cui_box){.align_x = CUI_ALIGN_START, .gap = 4});
        if (pass == 1)
            assert(cui_set_text_defaults_v2(ui, typography));
        cui_badge(ui, 10, &theme, cui_string("Needs review"));
        assert(cui_badge_label_sized(ui, 11, &theme, cui_string("Queued"), CUI_DESIGN_SM));
        assert(cui_tag(ui, 20, &theme, cui_string("Published"), tag));
        assert(cui_tag(ui, 21, &theme, cui_string("Active"), sized_tag));
        cui_end_box(ui);
        cui_badge(ui, 30, &theme, cui_string("Outside scope"));
        cui_end_box(ui);
        const cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const cui_rect badge = cui_bounds(ui, 10), tag_bounds = cui_bounds(ui, 20);
        expect_label(draw, "Outside scope", 0, CUI_TEXT_WEIGHT_NORMAL, theme.font_size * .8f, 0,
                     theme.on_primary);
        if (pass == 0) {
            initial_badge = badge;
            initial_tag = tag_bounds;
        } else if (pass == 1) {
            expect_label(draw, "Needs review", 5, CUI_TEXT_WEIGHT_BOLD, 24, 36, theme.on_primary);
            expect_label(draw, "Queued", 5, CUI_TEXT_WEIGHT_BOLD, design.font_size * .8f, 36,
                         theme.on_primary);
            expect_label(draw, "Published", 5, CUI_TEXT_WEIGHT_BOLD, 24, 36, theme.on_success);
            expect_label(draw, "Active", 5, CUI_TEXT_WEIGHT_BOLD, design.font_size, 36,
                         theme.on_success);
            assert(badge.w > initial_badge.w && badge.h > initial_badge.h);
            assert(tag_bounds.w > initial_tag.w && tag_bounds.h > initial_tag.h);
        } else {
            assert(badge.w == initial_badge.w && badge.h == initial_badge.h);
            assert(tag_bounds.w == initial_tag.w && tag_bounds.h == initial_tag.h);
        }
    }
    cui_destroy(ui);
}

int main(void) {
    passive_labels();
    const cui_theme theme = cui_theme_light();
    cui_context *ui = cui_create((cui_config){0});
    assert(ui);
    cui_check_state checked = CUI_CHECK_UNCHECKED;
    bool enabled = false, visible = false;
    int choice = 0;
    const cui_radio_group_item items[] = {
        {.id = 41, .label = CUI_STR("Every day")},
        {.id = 42, .label = CUI_STR("Weekly")},
    };
    const cui_radio_group_content content[] = {
        {.description = CUI_STR("One email")},
        {.description = {0}},
    };
    cui_radio_group_state group = {0};
    cui_id selected = items[0].id;
    float wide_toggle = 0;
    cui_rect plain_checkbox = {0}, plain_track = {0}, plain_radio = {0};
    for (unsigned pass = 0; pass < 3; ++pass) {
        const bool styled = pass > 0;
        const float width = pass == 2 ? 170 : 520;
        assert(cui_begin_frame(ui, 600, 780, .016f));
        cui_begin_box(ui, 1, (cui_box){.width = width, .gap = 5});
        if (styled)
            assert(cui_set_text_defaults_v2(ui, typography));
        const bool checkbox_changed =
            cui_checkbox_ex_with_parts(ui, 10, &theme, cui_string("Send updates"), &checked,
                                       (cui_checkbox_options){.width = width},
                                       (cui_selection_indicator_parts){.indicator = 11});
        assert(checkbox_changed == (pass == 2));
        assert(!cui_switch_ex(
            ui, 20, &theme, cui_string("Mute"), &enabled, NULL,
            (cui_switch_options){.width = -1, .disabled = true, .design_size = CUI_DESIGN_SM}));
        assert(!cui_toggle_ex(ui, 30, &theme, cui_string("Show team calendar"), &visible, NULL,
                              (cui_toggle_options){.width = -1}));
        assert(!cui_radio_present(ui, 33, &theme, cui_string("In app"), &choice, 1,
                                  (cui_radio_options){0},
                                  (cui_radio_presentation){.parts.indicator = 34}));
        const cui_radio_group_event_result result = cui_radio_group_present_styled(
            ui, 40, &theme, items, 2, &selected, &group,
            (cui_radio_group_options){.vertical = true}, (cui_radio_group_presentation){0}, content,
            2, (cui_radio_group_styles){.items.instance = styled ? style_option : NULL},
            (cui_selection_handler){0});
        assert(result.legacy.valid && result.legacy.changed == (pass == 2));
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        const cui_rect check = cui_bounds(ui, 11);
        const cui_rect track = cui_bounds(ui, cui_switch_track_id(20));
        const cui_rect radio = cui_bounds(ui, 34);
        const cui_rect toggle = cui_bounds(ui, 30);
        if (!styled) {
            plain_checkbox = check;
            plain_track = track;
            plain_radio = radio;
            expect_label(draw, "Send updates", 0, CUI_TEXT_WEIGHT_NORMAL, 14, 0, theme.text);
            assert(toggle.h == 32);
            continue;
        }
        assert(check.w == plain_checkbox.w && check.h == plain_checkbox.h);
        assert(track.w == plain_track.w && track.h == plain_track.h);
        assert(radio.w == plain_radio.w && radio.h == plain_radio.h);
        expect_label(draw, "Mute", 5, CUI_TEXT_WEIGHT_BOLD, 14, 36, theme.muted);
        expect_label(draw, "In app", 5, CUI_TEXT_WEIGHT_BOLD, 24, 36, theme.text);
        expect_label(draw, "Every day", 5, CUI_TEXT_WEIGHT_BOLD, 24, 36, theme.text);
        expect_label(draw, "One email", 5, CUI_TEXT_WEIGHT_BOLD, 21, 36, theme.muted);
        expect_label(draw, "Weekly", 5, CUI_TEXT_WEIGHT_NORMAL, 24, 36, theme.text);
        if (pass == 1) {
            expect_label(draw, "Send updates", 5, CUI_TEXT_WEIGHT_BOLD, 24, 36, theme.text);
            expect_label(draw, "Show team calendar", 5, CUI_TEXT_WEIGHT_BOLD, 24, 36, theme.text);
            wide_toggle = toggle.h;
            cui_rect label = cui_bounds(ui, 10);
            cui_event click = {.type = CUI_EVENT_POINTER_DOWN,
                               .x = label.x + label.w / 2,
                               .y = label.y + label.h / 2};
            assert(cui_queue_event(ui, click));
            click.type = CUI_EVENT_POINTER_UP;
            assert(cui_queue_event(ui, click));
            assert(cui_queue_accessibility_action(ui, items[1].id, CUI_ACCESSIBILITY_ACTIVATE));
        } else {
            assert(toggle.h > wide_toggle && checked == CUI_CHECK_CHECKED &&
                   selected == items[1].id && !enabled && !visible && choice == 0);
        }
    }
    cui_destroy(ui);
    return 0;
}
