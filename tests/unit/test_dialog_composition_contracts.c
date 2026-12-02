/* SPDX-License-Identifier: MIT */
#include "dialog_composition_helpers.h"
static unsigned total(const dialog_fixture *f) {
    unsigned n = 0;
    for (unsigned i = 0; i < CUI_DIALOG_SLOT_COUNT; ++i)
        n += f->calls[i];
    return n;
}
static void rejected_before_callbacks(bool styled) {
    dialog_fixture f;
    dialog_fixture_init(&f, styled, NULL);
    f.composition.present = 1u << CUI_DIALOG_BODY;
    f.metric[CUI_DIALOG_BODY] = 800;
    f.poison = true; /* helper permits intentional Core error; callback must not run */
    f.composition.omit |= 1u << CUI_DIALOG_BODY;
    dialog_fixture_frame(&f);
    assert(cui_last_error(f.ui) != CUI_OK && total(&f) == 0);
    f.composition.omit &= ~(1u << CUI_DIALOG_BODY);
    cui_clear_error(f.ui);
    f.poison = false;
    dialog_fixture_frame(&f);
    assert(f.calls[CUI_DIALOG_BODY] == 1);
    /* Zero and negative available widths are explicit atomic rejection. */
    for (unsigned i = 0; i < 2; ++i) {
        f.width = i ? 31 : 32;
        f.poison = true;
        dialog_fixture_frame(&f);
        assert(cui_last_error(f.ui) != CUI_OK && total(&f) == 0);
        cui_clear_error(f.ui);
    }
    f.width = 400;
    f.poison = false;
    dialog_fixture_frame(&f);
    assert(f.calls[CUI_DIALOG_BODY] == 1);
    dialog_fixture_destroy(&f);
}
static void omitted_and_empty(bool styled) {
    dialog_fixture f;
    dialog_fixture_init(&f, styled, NULL);
    f.sizing.mode = CUI_SCROLL_BODY_AUTO;
    f.sizing.requested_height = 0;
    f.composition.present = 1u << CUI_DIALOG_BODY;
    /* Explicit empty FLEX body remains an authored callback and allocation. */
    dialog_fixture_frame(&f);
    assert(f.calls[CUI_DIALOG_BODY] == 1);
    assert(dialog_semantic(&f, cui_surface_part_id(50, 6)));
    /* Omitted body has no callback/scroll semantic; storage survives end_frame. */
    f.composition.present = 0;
    f.composition.omit |= 1u << CUI_DIALOG_BODY;
    dialog_fixture_frame(&f);
    assert(!f.calls[CUI_DIALOG_BODY]);
    assert(!dialog_semantic(&f, cui_surface_part_id(50, 6)));
    f.composition.omit &= ~(1u << CUI_DIALOG_BODY);
    f.composition.present = 1u << CUI_DIALOG_BODY;
    f.metric[CUI_DIALOG_BODY] = 900;
    dialog_fixture_frame(&f);
    assert(f.calls[CUI_DIALOG_BODY] == 1 && f.surface.body_scroll == 0);
    dialog_fixture_destroy(&f);
}
static void title_references(bool styled) {
    for (unsigned mode = 0; mode < 5; ++mode) {
        dialog_fixture f;
        dialog_fixture_init(&f, styled, NULL);
        f.composition.name = mode == 1 || mode == 2 ? cui_string("Named owner") : (cui_str){0};
        f.composition.omit = 1u << CUI_DIALOG_DESCRIPTION;
        if (mode == 1)
            f.composition.omit |= 1u << CUI_DIALOG_TITLE;
        if (mode >= 3)
            f.composition.present = 1u << CUI_DIALOG_TITLE;
        if (mode == 4)
            f.composition.slots[CUI_DIALOG_TITLE] = (cui_dialog_slot){0};
        f.metric[CUI_DIALOG_TITLE] = 20;
        dialog_fixture_frame(&f);
        const cui_semantic *owner = dialog_semantic(&f, 50);
        const cui_semantic *title = dialog_semantic(&f, cui_surface_part_id(50, 4));
        assert(owner);
        bool expected_title = mode >= 2;
        assert((title != NULL) == expected_title);
        assert(owner->details.labelled_by == (expected_title ? cui_surface_part_id(50, 4) : 0));
        if (title)
            assert(title->role == CUI_ROLE_LABEL);
        assert(f.calls[CUI_DIALOG_TITLE] == (mode == 3 ? 1u : 0u));
        /* Independently validate every published nonzero label reference. */
        size_t count;
        const cui_semantic *semantics = cui_semantics(f.ui, &count);
        for (size_t j = 0; j < count; ++j)
            if (semantics[j].details.labelled_by)
                assert(dialog_semantic(&f, semantics[j].details.labelled_by));
        dialog_fixture_destroy(&f);
    }
}
static void no_input_phases(bool styled) {
    dialog_fixture f;
    dialog_fixture_init(&f, styled, NULL);
    f.composition.present = 1u << CUI_DIALOG_BODY;
    f.metric[CUI_DIALOG_BODY] = 800;
    for (unsigned i = 0; i < 4; ++i) {
        f.inert = i < 2;
        f.layout_only = i >= 2;
        dialog_fixture_frame(&f);
        assert(f.calls[CUI_DIALOG_BODY] == 1 && f.surface.body_scroll == 0);
        assert(!dialog_semantic(&f, cui_surface_part_id(50, 6)));
    }
    f.inert = f.layout_only = false;
    dialog_fixture_frame(&f);
    assert(dialog_semantic(&f, cui_surface_part_id(50, 6)));
    dialog_fixture_destroy(&f);
}
static unsigned backdrop_count(const dialog_fixture *f, cui_draw_list draw, cui_color color) {
    unsigned count = 0;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *cmd = &draw.commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->bounds.x == 0 && cmd->bounds.y == 0 &&
            cmd->bounds.w == f->width && cmd->bounds.h == f->height &&
            !memcmp(&cmd->color, &color, sizeof color))
            ++count;
    }
    return count;
}
static void backdrop_styles(bool styled) {
    const cui_color dim = {0, 0, 0, 100}, tint = {16, 27, 46, 120};
    dialog_fixture f;
    dialog_fixture_init(&f, styled, NULL);
    assert(backdrop_count(&f, dialog_fixture_frame(&f), dim) == 1);

    cui_dialog_refinement_v2 style = {
        .base = {.struct_size = sizeof style, .version = CUI_DIALOG_REFINEMENT_VERSION_2},
        .fields = CUI_DIALOG_BACKDROP_COLOR_V2,
        .backdrop = tint};
    f.composition.refinement = &style.base;
    cui_draw_list draw = dialog_fixture_frame(&f);
    assert(backdrop_count(&f, draw, tint) == 1 && backdrop_count(&f, draw, dim) == 0);
    assert(f.surface.overlay.open && f.surface.overlay.modal && f.closes == 0);
    style.fields = 0;
    assert(backdrop_count(&f, dialog_fixture_frame(&f), dim) == 1);
    style.fields = 2;
    assert(!cui_dialog_composition_valid_v1(&f.composition));
    style.fields = CUI_DIALOG_BACKDROP_COLOR_V2;
    style.base.struct_size = sizeof style.base;
    assert(!cui_dialog_composition_valid_v1(&f.composition));
    style.base.struct_size = sizeof style;
    style.base.version = CUI_DIALOG_COMPOSITION_VERSION_1;
    assert(!cui_dialog_composition_valid_v1(&f.composition));
    style.base.version = CUI_DIALOG_REFINEMENT_VERSION_2;

    style.backdrop.a = 0;
    draw = dialog_fixture_frame(&f);
    assert(backdrop_count(&f, draw, dim) == 0 && backdrop_count(&f, draw, tint) == 0);
    assert(f.surface.overlay.open && f.surface.overlay.modal);
    dialog_fixture_pointer(&f, 1);
    dialog_fixture_frame(&f);
    assert(!f.surface.overlay.open && f.closes == 1 && f.closed_reason == CUI_SURFACE_CANCELLED);
    dialog_fixture_destroy(&f);
}
static void scoped_modal_copy(bool styled) {
    dialog_fixture f;
    dialog_fixture_init(&f, styled, NULL);
    f.sizing.mode = CUI_SCROLL_BODY_AUTO;
    f.sizing.requested_height = 0;
    f.sizing.width = 400;
    f.composition.name = cui_string("Workspace options");
    f.composition.description = cui_string("Saved draft.");
    f.composition.omit = 0;
    f.composition.present = 1u << CUI_DIALOG_FOOTER;
    f.action_footer = true;
    const cui_color ink = {28, 77, 120, 255}, detail = {31, 32, 40, 255};
    f.typography = (cui_text_defaults_v2){
        .fields = CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_WEIGHT |
                  CUI_TEXT_DEFAULT_ITALIC | CUI_TEXT_DEFAULT_LINE_HEIGHT | CUI_TEXT_DEFAULT_COLOR,
        .style = {.family = 9, .weight = CUI_TEXT_WEIGHT_MEDIUM, .italic = true},
        .font_size = 20,
        .line_height = 28,
        .color = ink};
    f.refinement.slots[CUI_DIALOG_DESCRIPTION] = (cui_dialog_slot_style_v1){
        .fields = CUI_DIALOG_STYLE_FOREGROUND | CUI_DIALOG_STYLE_FONT_SIZE,
        .foreground = detail,
        .font_size = 17};
    float panel_height = 0, footer_offset = 0;
    for (unsigned pass = 0; pass < 3; ++pass) {
        f.width = pass ? 280 : 400;
        f.options.hide_close = pass == 2;
        const cui_draw_list draw = dialog_fixture_frame(&f);
        const cui_semantic *close = dialog_semantic(&f, cui_surface_part_id(50, 1));
        assert((close != NULL) == !f.options.hide_close);
        const cui_rect panel = f.layout.completed[0];
        const cui_rect footer = f.layout.completed[7];
        const cui_semantic *action = dialog_semantic(&f, 101);
        assert(total(&f) == 1 && f.calls[CUI_DIALOG_FOOTER] == 1 && action);
        assert(action->bounds.y >= footer.y &&
               action->bounds.y + action->bounds.h <= panel.y + panel.h + .01f);
        dialog_equal(f.layout.completed[2].h, pass == 1 ? 56 : 28, "current title height");
        dialog_equal(f.layout.completed[3].h, 28, "styled description line height");
        unsigned title_lines = 0, detail_lines = 0, action_lines = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *line = &draw.commands[i];
            if (line->type != CUI_DRAW_TEXT || line->text_style.family != 9)
                continue;
            if (line->text.length == 6 && !memcmp(line->text.data, "Accept", 6)) {
                const cui_color button_ink = f.theme.buttons[CUI_THEME_BUTTON_PRIMARY].foreground;
                assert(!memcmp(&line->color, &button_ink, sizeof button_ink));
                assert(line->text_style.italic && line->font_size == f.typography.font_size &&
                       line->text_style.weight == f.typography.style.weight);
                ++action_lines;
                continue;
            }
            const bool description =
                line->text.length == 12 && !memcmp(line->text.data, "Saved draft.", 12);
            const cui_color color = description ? detail : ink;
            assert(!memcmp(&line->color, &color, sizeof color));
            assert(line->text_style.italic && line->font_size == (description ? 17 : 20));
            assert(line->text_style.weight ==
                   (description ? CUI_TEXT_WEIGHT_MEDIUM : CUI_TEXT_WEIGHT_SEMIBOLD));
            if (close)
                assert(line->bounds.x + line->bounds.w <= close->bounds.x - 7.9f);
            if (description)
                detail_lines++;
            else
                title_lines++;
        }
        assert(title_lines == (pass == 1 ? 2u : 1u) && detail_lines == 1);
        assert(action_lines == (styled ? 1u : 0u));
        if (!pass) {
            panel_height = panel.h;
            footer_offset = footer.y - panel.y;
        } else {
            const float growth = pass == 1 ? 28 : 0;
            dialog_equal(panel.h, panel_height + growth, "current panel height");
            dialog_equal(footer.y - panel.y, footer_offset + growth, "current Footer position");
        }
    }
    dialog_fixture_destroy(&f);
}
int main(void) {
    scoped_modal_copy(false);
    scoped_modal_copy(true);
    backdrop_styles(false);
    backdrop_styles(true);
    no_input_phases(false);
    no_input_phases(true);
    title_references(false);
    title_references(true);
    rejected_before_callbacks(false);
    rejected_before_callbacks(true);
    omitted_and_empty(false);
    omitted_and_empty(true);
    puts("Dialog descriptor/width/omission recovery passed");
    return 0;
}
