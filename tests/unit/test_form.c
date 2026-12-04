/* SPDX-License-Identifier: MIT */
#include "cui/cui_form.h"
#include <assert.h>
#include <math.h>
#include <string.h>
#ifndef CUI_FORM_BASE_ONLY
#include "cui/cui_components.h"
#include "cui/cui_icon.h"
#include "cui/cui_responsive.h"
#endif
static void planning(void) {
    cui_form_field f[] = {{.id = 1},
                          {.id = 2},
                          {.id = 3, .column_span = 2},
                          {.id = 4, .column_start = 2},
                          {.id = 5, .hidden = true}};
    cui_form_cell c[5];
    size_t rows;
    cui_form_options o = {.width = 400, .columns = 2};
    assert(cui_form_plan(f, 5, o, c, 5, &rows) == CUI_FORM_OK && rows == 3);
    assert(c[0].column == 0 && c[1].column == 1 && c[0].row == c[1].row);
    assert(c[2].row == 1 && c[2].width == 400 && c[3].row == 2 && !c[4].visible);
    assert(fabsf(c[0].width - 188) < .01f);
    f[2].column_start = 1;
    f[2].column_end = -1;
    assert(cui_form_plan(f, 5, o, c, 5, &rows) == CUI_FORM_OK && c[2].span == 2);
    f[2].column_end = 1;
    c[0].row = 777;
    rows = 888;
    assert(cui_form_plan(f, 5, o, c, 5, &rows) == CUI_FORM_INVALID && c[0].row == 777 &&
           rows == 888);
    f[2].column_end = 0;
    assert(cui_form_plan(f, 5, o, c, 4, &rows) == CUI_FORM_CAPACITY);
    f[1].id = 1;
    assert(cui_form_plan(f, 5, o, c, 5, &rows) == CUI_FORM_DUPLICATE_ID);
    f[1].id = 2;
    f[3].column_start = 1;
    assert(cui_form_plan(f, 5, o, c, 5, &rows) == CUI_FORM_OK && c[3].row > c[2].row);
    o.width = 1;
    assert(cui_form_plan(f, 5, o, c, 5, &rows) == CUI_FORM_INVALID);
    o.width = -1;
    assert(cui_form_plan(f, 5, o, c, 5, &rows) == CUI_FORM_INVALID);
    o.width = NAN;
    assert(cui_form_plan(f, 5, o, c, 5, &rows) == CUI_FORM_INVALID);
}
static void base_semantics(void) {
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 500});
    assert(ui);
    cui_form_field f[] = {{.id = 10,
                           .control = 11,
                           .label = {"Email", 5},
                           .required = true,
                           .invalid = true,
                           .error = {"Invalid email", 13}},
                          {.id = 20, .hidden = true}};
    assert(cui_begin_frame(ui, 500, 500, .016f));
    assert(cui_base_form(ui, 1, f, 2, (cui_form_options){0}) == CUI_FORM_OK);
    (void)cui_interact(ui, 11, CUI_ROLE_TEXTBOX, cui_string("Email"), false, false, 0);
    cui_form_associate_control(ui, f);
    cui_end_frame(ui);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    assert(n == 4);
    assert(sem[1].details.required && sem[1].details.invalid && sem[1].details.parent == 1);
    assert(sem[3].details.parent == 10 && sem[3].details.labelled_by == cui_form_label_id(10));
    assert(sem[3].details.description.length == 13);
    cui_destroy(ui);
}
#ifndef CUI_FORM_BASE_ONLY
typedef struct {
    cui_id control;
    unsigned descriptions;
} content;
static void control(cui_context *ui, const cui_theme *t, void *user, float width) {
    (void)t;
    content *c = user;
    cui_begin_box(ui, c->control, (cui_box){.width = width, .height = 24});
    cui_end_box(ui);
}
static void description(cui_context *ui, const cui_theme *t, void *user, float width) {
    (void)width;
    ((content *)user)->descriptions++;
    cui_text(ui, cui_string("Dynamic description"), t->font_size * .75f, t->muted);
}
static void footer(cui_context *ui, const cui_theme *t, void *user, float width) {
    (void)t;
    (void)user;
    (void)width;
    cui_begin_box(ui, 999, (cui_box){.width = 80, .height = 30});
    cui_end_box(ui);
}
static void composition(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t theme = 0; theme < 4; theme++)
        for (unsigned horizontal = 0; horizontal < 2; horizontal++) {
            cui_context *ui = cui_create((cui_config){.width = 800, .height = 600});
            assert(ui);
            content data[] = {{11, 0}, {21, 0}, {31, 0}};
            cui_form_field f[] = {
                {.id = 10,
                 .label = {"First", 5},
                 .required = true,
                 .render_control = control,
                 .render_description = description,
                 .user = &data[0]},
                {.id = 20, .label = {"Second", 6}, .render_control = control, .user = &data[1]},
                {.id = 30,
                 .label = {"Wide", 4},
                 .column_span = 2,
                 .render_control = control,
                 .user = &data[2]},
                {.id = 40, .hidden = true, .render_control = control, .user = &data[2]}};
            cui_form_options o = {.width = 600,
                                  .columns = 2,
                                  .horizontal_labels = horizontal != 0,
                                  .label_width = 100,
                                  .render_footer = footer};
            assert(cui_begin_frame(ui, 800, 600, .016f));
            assert(cui_form(ui, 1, &themes[theme], f, 4, o) == CUI_FORM_OK);
            assert(cui_end_frame(ui).count > 0 && cui_last_error(ui) == CUI_OK);
            cui_rect a = cui_bounds(ui, 11), b = cui_bounds(ui, 21), wide = cui_bounds(ui, 31),
                     label = cui_bounds(ui, cui_form_label_id(10)), foot = cui_bounds(ui, 999);
            assert(a.y == b.y && b.x > a.x + a.w && wide.y > a.y + a.h);
            assert(wide.w > a.w && foot.y > wide.y + wide.h && foot.x + foot.w == 600);
            if (horizontal)
                assert(label.x + label.w < a.x && label.y == a.y);
            else
                assert(label.y + label.h < a.y && label.x == a.x);
            assert(data[0].descriptions == 1 && data[2].descriptions == 0);
            cui_destroy(ui);
        }
}
typedef struct {
    cui_edit *edit;
    cui_input_state state;
    cui_input_options options;
} editor;
static void input(cui_context *ui, const cui_theme *t, void *user, float width) {
    editor *e = user;
    e->options.width = width;
    (void)cui_input_ex(ui, 11, t, cui_string("Email"), e->edit, &e->state, e->options);
}
static void input_scene(cui_context *ui, editor *e, bool invalid) {
    cui_theme t = cui_theme_light();
    cui_form_field f = {.id = 10,
                        .control = 11,
                        .label = {"Email", 5},
                        .required = true,
                        .invalid = invalid,
                        .error = {"Use an email address", 20},
                        .render_control = input,
                        .user = e};
    assert(cui_begin_frame(ui, 500, 500, .016f));
    assert(cui_form(ui, 1, &t, &f, 1, (cui_form_options){.width = 400}) == CUI_FORM_OK);
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
}
static void editing(void) {
    char buffer[64] = "";
    editor e = {
        .edit = cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = sizeof(buffer)})};
    assert(e.edit);
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 500});
    assert(ui);
    input_scene(ui, &e, false);
    cui_focus(ui, 11);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "bad"}));
    input_scene(ui, &e, true);
    assert(cui_edit_get_text(e.edit).length == 3);
    e.options.readonly = true;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "x"}));
    input_scene(ui, &e, true);
    assert(cui_edit_get_text(e.edit).length == 3);
    e.options.readonly = false;
    e.options.disabled = true;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "x"}));
    input_scene(ui, &e, true);
    assert(cui_edit_get_text(e.edit).length == 3);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    bool found = false;
    for (size_t i = 0; i < n; i++)
        if (sem[i].id == 11) {
            found = true;
            assert(sem[i].disabled && sem[i].details.required && sem[i].details.invalid &&
                   sem[i].details.labelled_by == cui_form_label_id(10));
        }
    assert(found);
    cui_edit_destroy(e.edit);
    cui_destroy(ui);
}
#endif
#ifndef CUI_FORM_BASE_ONLY
static void inline_group_geometry(void) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 200});
    char buffer[64] = "abc";
    cui_edit *edit =
        cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = sizeof buffer});
    cui_input_group_state state = {0};
    cui_theme theme = cui_theme_light();
    const cui_input_group_addon addons[] = {
        {.id = 110, .label = {"http://", 7}, .width = 70},
        {.id = 111, .alignment = CUI_INPUT_GROUP_INLINE_END, .label = {".com", 4}, .width = 100},
        {.id = 112,
         .alignment = CUI_INPUT_GROUP_INLINE_END,
         .kind = CUI_INPUT_GROUP_BUTTON,
         .label = {"Go", 2},
         .width = 60}};
    const float heights[] = {32, 20, 24, 44};
    assert(ui && edit);
    for (unsigned size = 0; size < 4; size++) {
        assert(cui_begin_frame(ui, 400, 200, .016f));
        assert(cui_input_group(ui, 100, 101, &theme, edit, &state, addons, 3,
                               (cui_input_group_options){.width = 300, .size = (cui_form_size)size})
                   .error == CUI_FORM_OK);
        cui_draw_list draw = cui_end_frame(ui);
        cui_rect group = cui_bounds(ui, 100), field = cui_bounds(ui, 101);
        assert(fabsf(group.h - heights[size]) < .01f && fabsf(field.h - heights[size]) < .01f);
        for (unsigned i = 0; i < 3; i++) {
            cui_rect addon = cui_bounds(ui, addons[i].id);
            assert(fabsf(addon.y + addon.h / 2 - field.y - field.h / 2) < .01f);
            assert(addon.x >= group.x && addon.x + addon.w <= group.x + group.w);
        }
        assert(field.w > 0 && field.x + field.w <= cui_bounds(ui, 111).x);
        for (size_t i = 0; i < draw.count; i++) {
            const cui_draw_command *c = &draw.commands[i];
            assert(c->type != CUI_DRAW_BORDER || c->bounds.x != field.x || c->bounds.w != field.w);
        }
        assert(cui_last_error(ui) == CUI_OK);
    }
    cui_edit_destroy(edit);
    cui_destroy(ui);
}
#endif

static cui_input_group_result group_scene(cui_context *ui, cui_edit *edit,
                                          cui_input_group_state *state, cui_input_group_options o,
                                          const cui_input_group_addon *a, size_t count) {
    assert(cui_begin_frame(ui, 500, 500, .016f));
    cui_input_group_result result;
#ifdef CUI_FORM_BASE_ONLY
    result = cui_base_input_group(ui, 100, 101, edit, state, a, count, o);
    cui_begin_box(ui, 100, (cui_box){.width = 300});
    for (size_t i = 0; i < count; i++) {
        cui_begin_box(ui, a[i].id, (cui_box){.width = 60, .height = 30});
        cui_end_box(ui);
    }
    cui_begin_box(ui, 101, (cui_box){.width = 180, .height = 30});
    cui_end_box(ui);
    cui_end_box(ui);
#else
    cui_theme t = cui_theme_dark();
    result = cui_input_group(ui, 100, 101, &t, edit, state, a, count, o);
#endif
    cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && result.error == CUI_FORM_OK);
    return result;
}
static void click(cui_context *ui, cui_id id) {
    cui_rect r = cui_bounds(ui, id);
    assert(r.w > 0 && r.h > 0);
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = r.x + r.w / 2, .y = r.y + r.h / 2}));
    assert(cui_queue_event(
        ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = r.x + r.w / 2, .y = r.y + r.h / 2}));
}
#ifndef CUI_FORM_BASE_ONLY
static void search_icon(cui_context *ui, const cui_theme *theme, void *user, bool disabled,
                        bool readonly, float width) {
    (void)user;
    (void)disabled;
    (void)readonly;
    (void)width;
    assert(cui_icon_named(ui, 120, theme, cui_string("search"),
                          (cui_icon_options){.size = CUI_ICON_CUSTOM, .custom_size = 16}) ==
           CUI_ICON_OK);
}
static void search_with_leading_icon(void) {
    char buffer[64] = "";
    cui_edit *edit =
        cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = sizeof buffer});
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 500});
    cui_input_group_state state = {0};
    cui_input_group_addon icon = {.id = 110,
                                  .kind = CUI_INPUT_GROUP_CUSTOM,
                                  .alignment = CUI_INPUT_GROUP_INLINE_START,
                                  .width = 24,
                                  .render = search_icon};
    cui_input_group_options options = {
        .width = 300, .name = {"Search mail", 11}, .placeholder = {"Search mail", 11}};
    assert(ui && edit);
    group_scene(ui, edit, &state, options, &icon, 1);
    cui_rect field = cui_bounds(ui, 101), artwork = cui_bounds(ui, 120);
    assert(artwork.w == 16 && artwork.h == 16 && artwork.x + artwork.w <= field.x);
    click(ui, 110);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "alice"}));
    assert(group_scene(ui, edit, &state, options, &icon, 1).input.changed);
    assert(cui_focused(ui) == 101 && cui_edit_get_text(edit).length == 5);
    cui_destroy(ui);
    cui_edit_destroy(edit);
}
#endif
static void input_groups(void) {
    char buffer[64] = "";
    cui_edit *edit =
        cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = sizeof(buffer)});
    assert(edit);
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 500});
    assert(ui);
    cui_input_group_state state = {0};
    cui_input_group_options o = {.width = 300, .name = {"Search", 6}};
    cui_input_group_addon a[] = {
        {.id = 110, .label = {"https://", 8}, .width = 60},
        {.id = 111,
         .alignment = CUI_INPUT_GROUP_INLINE_END,
         .kind = CUI_INPUT_GROUP_BUTTON,
         .label = {"Clear", 5},
         .width = 60},
        {.id = 112, .alignment = CUI_INPUT_GROUP_BLOCK_START, .label = {"Heading", 7}},
        {.id = 113, .alignment = CUI_INPUT_GROUP_BLOCK_END, .label = {"Counter", 7}}};
    group_scene(ui, edit, &state, o, a, 4);
#ifndef CUI_FORM_BASE_ONLY
    cui_rect left = cui_bounds(ui, 110), input = cui_bounds(ui, 101), right = cui_bounds(ui, 111),
             top = cui_bounds(ui, 112), bottom = cui_bounds(ui, 113);
    assert(left.x + left.w <= input.x && input.x + input.w <= right.x && top.y + top.h <= input.y &&
           bottom.y >= input.y + input.h);
#endif
    /* Prefix focus and subsequent text must route in one queued frame. */
    click(ui, 110);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "abc"}));
    assert(group_scene(ui, edit, &state, o, a, 4).input.changed &&
           cui_edit_get_text(edit).length == 3 && cui_focused(ui) == 101);
    click(ui, 111);
    assert(group_scene(ui, edit, &state, o, a, 4).activated_addon == 111 && cui_focused(ui) == 111);
    o.input.readonly = true;
    click(ui, 110);
    group_scene(ui, edit, &state, o, a, 4);
    assert(cui_focused(ui) == 101);
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "x"}));
    assert(!group_scene(ui, edit, &state, o, a, 4).input.changed &&
           cui_edit_get_text(edit).length == 3);
    click(ui, 111);
    assert(group_scene(ui, edit, &state, o, a, 4).activated_addon == 111);
    o.input.disabled = true;
    click(ui, 111);
    assert(!group_scene(ui, edit, &state, o, a, 4).activated_addon);
    o.input.disabled = false;
    a[1].loading = true;
    click(ui, 111);
    assert(!group_scene(ui, edit, &state, o, a, 4).activated_addon);
    o.input.invalid = true;
    group_scene(ui, edit, &state, o, a, 4);
    size_t n;
    const cui_semantic *sem = cui_semantics(ui, &n);
    assert(sem[0].details.invalid && sem[0].details.readonly);
#ifndef CUI_FORM_BASE_ONLY
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t theme = 0; theme < 4; theme++)
        for (unsigned size = 0; size < 4; size++) {
            o.size = (cui_form_size)size;
            assert(cui_begin_frame(ui, 500, 500, .016f));
            assert(cui_input_group(ui, 100, 101, &themes[theme], edit, &state, a, 4, o).error ==
                   CUI_FORM_OK);
            cui_draw_list draw = cui_end_frame(ui);
            bool danger = false;
            for (size_t i = 0; i < draw.count; i++)
                if (draw.commands[i].type == CUI_DRAW_BORDER &&
                    draw.commands[i].color.r == themes[theme].danger.r &&
                    draw.commands[i].color.g == themes[theme].danger.g &&
                    draw.commands[i].color.b == themes[theme].danger.b)
                    danger = true;
            assert(danger && cui_last_error(ui) == CUI_OK);
        }
#endif
    assert(cui_begin_frame(ui, 500, 500, .016f));
    o.width = INFINITY;
    assert(cui_base_input_group(ui, 100, 101, edit, &state, a, 4, o).error == CUI_FORM_INVALID);
    o.width = 300;
    a[0].width = NAN;
    assert(cui_base_input_group(ui, 100, 101, edit, &state, a, 4, o).error == CUI_FORM_INVALID);
    a[0].width = 60;
    a[1].id = a[0].id;
    assert(cui_base_input_group(ui, 100, 101, edit, &state, a, 4, o).error == CUI_FORM_INVALID);
    cui_end_frame(ui);
    cui_destroy(ui);
    cui_edit_destroy(edit);
}
#ifndef CUI_FORM_BASE_ONLY
static cui_id addon_paint_frame(cui_context *ui, cui_edit *edit, cui_input_group_state *state,
                                const cui_theme *theme, const cui_input_group_addon *addon,
                                const cui_color expected) {
    assert(cui_begin_frame(ui, 400, 180, .016f));
    const cui_input_group_result result = cui_input_group(
        ui, 100, 101, theme, edit, state, addon, 1, (cui_input_group_options){.width = 280});
    assert(result.error == CUI_FORM_OK && result.input.error == CUI_EDIT_OK);
    const cui_draw_list list = cui_end_frame(ui);
    const cui_rect bounds = cui_bounds(ui, addon->id);
    assert(bounds.w == addon->width && bounds.h == 32);
    cui_color actual = {0};
    for (size_t i = 0; i < list.count; i++) {
        const cui_draw_command *cmd = &list.commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->bounds.x == bounds.x && cmd->bounds.y == bounds.y &&
            cmd->bounds.w == bounds.w && cmd->bounds.h == bounds.h)
            actual = cmd->color;
    }
    assert(actual.r == expected.r && actual.g == expected.g && actual.b == expected.b &&
           actual.a == expected.a);
    return result.activated_addon;
}

static void addon_interaction_paint(cui_theme theme) {
    cui_context *ui = cui_create((cui_config){.width = 400, .height = 180});
    char text[64] = "draft";
    cui_edit *edit = cui_edit_create((cui_edit_config){.buffer = text, .capacity = sizeof text});
    cui_input_group_state state = {0};
    cui_input_group_addon addon = {.id = 111,
                                   .alignment = CUI_INPUT_GROUP_INLINE_END,
                                   .kind = CUI_INPUT_GROUP_BUTTON,
                                   .variant = CUI_INPUT_GROUP_PRIMARY,
                                   .label = {"Apply", 5},
                                   .width = 66};
    assert(ui && edit);
    const cui_theme_button_colors palette = theme.buttons[CUI_THEME_BUTTON_PRIMARY];
    assert(!addon_paint_frame(ui, edit, &state, &theme, &addon, theme.primary));
    const cui_rect bounds = cui_bounds(ui, addon.id);
    const float x = bounds.x + bounds.w / 2, y = bounds.y + bounds.h / 2;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x, .y = y}));
    assert(!addon_paint_frame(ui, edit, &state, &theme, &addon, palette.hover));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_DOWN, .x = x, .y = y}));
    assert(!addon_paint_frame(ui, edit, &state, &theme, &addon, palette.active));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_UP, .x = x, .y = y}));
    assert(addon_paint_frame(ui, edit, &state, &theme, &addon, palette.hover) == addon.id);
    assert(cui_focused(ui) == addon.id);

    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 390, .y = 160}));
    assert(!addon_paint_frame(ui, edit, &state, &theme, &addon, theme.primary));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_SPACE}));
    assert(!addon_paint_frame(ui, edit, &state, &theme, &addon, palette.active));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_KEY_UP, .key = CUI_KEY_SPACE}));
    assert(addon_paint_frame(ui, edit, &state, &theme, &addon, theme.primary) == addon.id);

    addon.disabled = true;
    click(ui, addon.id);
    assert(!addon_paint_frame(ui, edit, &state, &theme, &addon, theme.primary));
    addon.disabled = false;
    addon.loading = true;
    click(ui, addon.id);
    assert(!addon_paint_frame(ui, edit, &state, &theme, &addon, theme.primary));

    addon.loading = false;
    addon.variant = CUI_INPUT_GROUP_GHOST;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = 390, .y = 160}));
    assert(!addon_paint_frame(ui, edit, &state, &theme, &addon, (cui_color){0}));
    cui_color accent = theme.accent;
    if (theme.dark)
        accent.a /= 2;
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_POINTER_MOVE, .x = x, .y = y}));
    assert(!addon_paint_frame(ui, edit, &state, &theme, &addon, accent));
    assert(cui_last_error(ui) == CUI_OK && !strcmp(text, "draft"));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void loading_addon_artwork(void) {
    char buffer[32] = "";
    cui_edit *edit =
        cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = sizeof(buffer)});
    cui_context *ui = cui_create((cui_config){.width = 500, .height = 100});
    cui_theme t = cui_theme_light();
    cui_input_group_state state = {0};
    cui_input_group_addon addon = {.id = 110,
                                   .kind = CUI_INPUT_GROUP_BUTTON,
                                   .alignment = CUI_INPUT_GROUP_INLINE_END,
                                   .label = {"Save", 4},
                                   .width = 40,
                                   .loading = true};
    cui_input_group_options options = {.width = 300, .size = CUI_FORM_SMALL, .name = {"Search", 6}};
    assert(ui && edit);
    cui_set_reduced_motion(ui, true);
    assert(cui_begin_frame(ui, 500, 100, 0));
    cui_input_group_result r = cui_input_group(ui, 100, 101, &t, edit, &state, &addon, 1, options);
    cui_draw_list draw = cui_end_frame(ui);
    unsigned images = 0;
    for (size_t i = 0; i < draw.count; i++)
        if (draw.commands[i].type == CUI_DRAW_IMAGE) {
            images++;
            assert(draw.commands[i].bitmap.bitmap.width == 14 &&
                   cui_bitmap_valid(draw.commands[i].bitmap.bitmap));
            assert(draw.commands[i].bitmap.tint.r == t.muted.r);
        }
    assert(images == 1 && r.error == CUI_FORM_OK && !r.activated_addon);
    click(ui, 110);
    assert(!group_scene(ui, edit, &state, options, &addon, 1).activated_addon);
    cui_destroy(ui);
    cui_edit_destroy(edit);
}
#endif
#ifndef CUI_FORM_BASE_ONLY
typedef struct {
    cui_id id;
    cui_design_metrics expected;
    unsigned calls;
} design_content;
static void design_control(cui_context *ui, const cui_theme *t, void *user, float width) {
    design_content *c = user;
    assert(t->font_size == c->expected.font_size &&
           t->control_height == c->expected.control_height && t->padding == c->expected.padding_x &&
           t->gap == c->expected.gap);
    ++c->calls;
    cui_begin_box(ui, c->id, (cui_box){.width = width, .height = t->control_height});
    cui_end_box(ui);
}
static void design_forms(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t theme = 0; theme < 4; ++theme)
        for (int size = CUI_DESIGN_XS; size <= CUI_DESIGN_9XL; ++size) {
            cui_context *ui = cui_create((cui_config){.width = 2500, .height = 1200});
            assert(ui);
            cui_design_metrics d;
            assert(cui_design_measure((cui_design_size)size, themes[theme].font_size / 16, &d));
            design_content data[] = {{11, d, 0}, {21, d, 0}, {31, d, 0}};
            cui_form_field fields[] = {
                {.id = 10,
                 .label = {"One", 3},
                 .required = true,
                 .render_control = design_control,
                 .user = &data[0]},
                {.id = 20, .label = {"Two", 3}, .render_control = design_control, .user = &data[1]},
                {.id = 30,
                 .label = {"Three", 5},
                 .render_control = design_control,
                 .user = &data[2]}};
            cui_form_options o = {
                .width = 2400, .columns = 2, .design_size = (cui_design_size)size};
            assert(cui_begin_frame(ui, 2500, 1200, .016f));
            assert(cui_form(ui, 1, &themes[theme], fields, 3, o) == CUI_FORM_OK);
            cui_draw_list draw = cui_end_frame(ui);
            cui_rect a = cui_bounds(ui, 11), b = cui_bounds(ui, 21), c = cui_bounds(ui, 31);
            cui_rect field = cui_bounds(ui, 10), next = cui_bounds(ui, 30);
            assert(fabsf(a.h - d.control_height) < .01f && a.y == b.y && c.y > a.y + a.h);
            assert(fabsf(b.x - a.x - a.w - d.gap * 3) < .01f);
            assert(fabsf(next.y - field.y - field.h - floorf(d.gap)) < .01f);
            unsigned labels = 0;
            for (size_t i = 0; i < draw.count; ++i)
                if (draw.commands[i].type == CUI_DRAW_TEXT) {
                    ++labels;
                    assert(draw.commands[i].font_size == d.font_size * .875f);
                }
            assert(labels == 4 && data[0].calls == 1 && data[1].calls == 1 && data[2].calls == 1);
            o.gap_x = 20;
            o.gap_y = 30;
            o.label_text_size = 18;
            o.horizontal_labels = true;
            o.label_width = 90;
            assert(cui_begin_frame(ui, 2500, 1200, .016f));
            assert(cui_form(ui, 1, &themes[theme], fields, 3, o) == CUI_FORM_OK);
            draw = cui_end_frame(ui);
            cui_rect label = cui_bounds(ui, cui_form_label_id(10));
            assert(label.w == 90);
            field = cui_bounds(ui, 10);
            next = cui_bounds(ui, 30);
            assert(fabsf(next.y - field.y - field.h - 30) < .01f);
            for (size_t i = 0; i < draw.count; ++i)
                if (draw.commands[i].type == CUI_DRAW_TEXT)
                    assert(draw.commands[i].font_size == 18);
            o.design_size = (cui_design_size)99;
            assert(cui_begin_frame(ui, 2500, 1200, .016f));
            assert(cui_form(ui, 1, &themes[theme], fields, 3, o) == CUI_FORM_INVALID);
            assert(cui_end_frame(ui).count == 0 && data[0].calls == 2);
            assert(cui_last_error(ui) == CUI_OK);
            cui_destroy(ui);
        }
}
static cui_size measure_group_type(void *user, cui_str text, float size, cui_text_style style) {
    (void)user;
    float advance = style.family == 3 ? size : size / 2;
    return (cui_size){text.length * advance, 20};
}

static void responsive_form_type(void) {
    const cui_theme theme = cui_theme_light();
    const cui_text_style face = {.family = 3, .weight = CUI_TEXT_WEIGHT_BOLD, .italic = true};
    char buffer[64] = "a";
    editor e = {
        .edit = cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = sizeof buffer})};
    content other = {.control = 21};
    const cui_form_field fields[] = {{.id = 10,
                                      .control = 11,
                                      .label = {"Work email address", 18},
                                      .error = {"Use your work email address", 27},
                                      .required = true,
                                      .invalid = true,
                                      .render_control = input,
                                      .user = &e},
                                     {.id = 20,
                                      .label = {"Name", 4},
                                      .description = {"Shown to other members", 22},
                                      .render_control = control,
                                      .user = &other}};
    cui_context *ui = cui_create((cui_config){.measure_styled = measure_group_type});
    assert(ui && e.edit);
    const float widths[] = {480, 210, 480};
    for (size_t frame = 0; frame < 3; ++frame) {
        float width = widths[frame];
        bool horizontal = cui_responsive_fits(cui_responsive_query(width, NULL), 290, 170, 8);
        if (frame == 1) {
            cui_focus(ui, 11);
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "b"}));
        }
        assert(cui_begin_frame(ui, 680, 500, .016f));
        cui_begin_box(ui, 90, (cui_box){.width = width + 24, .padding = 12});
        cui_begin_box(ui, 91, (cui_box){.width = 1, .width_percent = true});
        assert(cui_set_text_defaults_v2(
            ui, (cui_text_defaults_v2){.fields = CUI_TEXT_DEFAULT_FONT_SIZE |
                                                 CUI_TEXT_DEFAULT_LINE_HEIGHT |
                                                 CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                                                 CUI_TEXT_DEFAULT_ITALIC | CUI_TEXT_DEFAULT_COLOR,
                                       .font_size = 24,
                                       .line_height = 30,
                                       .style = face,
                                       .color = {42, 63, 84, 255}}));
        assert(cui_form(ui, 1, &theme, fields, 2,
                        (cui_form_options){.width = -1,
                                           .horizontal_labels = horizontal,
                                           .label_width = 290,
                                           .label_text_size = horizontal ? 14 : 0}) == CUI_FORM_OK);
        cui_end_box(ui);
        cui_end_box(ui);
        cui_draw_list draw = cui_end_frame(ui);
        assert(cui_last_error(ui) == CUI_OK);
        assert(cui_bounds(ui, 1).w == width);
        cui_rect label = cui_bounds(ui, cui_form_label_id(10)), field = cui_bounds(ui, 11);
        cui_rect error = cui_bounds(ui, cui_form_description_id(10));
        cui_rect help = cui_bounds(ui, cui_form_description_id(20));
        assert(field.w >= 170 && error.y > field.y && help.y > error.y);
        if (frame == 1) {
            assert(!horizontal && field.x == label.x && field.y >= label.y + label.h);
            assert(label.h >= 60);
        } else {
            assert(horizontal && field.x > label.x + label.w && field.y == label.y);
            assert(label.h == 30);
        }
        size_t labels = 0, markers = 0, errors = 0, hints = 0;
        for (size_t i = 0; i < draw.count; ++i) {
            const cui_draw_command *cmd = &draw.commands[i];
            if (cmd->type != CUI_DRAW_TEXT)
                continue;
            const cui_rect box = cmd->bounds;
            const bool in_label = box.x < label.x + label.w && box.y < label.y + label.h;
            const bool in_error = box.y >= error.y && box.y < error.y + error.h;
            const bool in_help = box.y >= help.y && box.y < help.y + help.h;
            if (!in_label && !in_error && !in_help)
                continue;
            assert(cmd->text_style.family == face.family && cmd->text_style.weight == face.weight &&
                   cmd->text_style.italic && box.h == 30);
            if (in_label) {
                assert(cmd->font_size == (horizontal ? 14 : 21));
                if (cmd->text.length == 1 && cmd->text.data[0] == '*') {
                    assert(box.y == label.y + 5 && box.x + box.w <= label.x + label.w);
                    assert(memcmp(&cmd->color, &theme.danger, sizeof cmd->color) == 0);
                    ++markers;
                } else {
                    assert(memcmp(&cmd->color, &theme.text, sizeof cmd->color) == 0);
                    ++labels;
                }
            } else {
                assert(cmd->font_size == 18 && box.x == field.x);
                const cui_color ink = in_error ? theme.danger : theme.muted;
                assert(memcmp(&cmd->color, &ink, sizeof ink) == 0);
                if (in_error)
                    ++errors;
                else
                    ++hints;
            }
        }
        assert(labels == (horizontal ? 1u : 3u) && markers == 1 && errors > 1 && hints > 1);
        size_t n;
        const cui_semantic *sem = cui_semantics(ui, &n);
        bool found = false;
        for (size_t i = 0; i < n; ++i) {
            if (sem[i].id != 11)
                continue;
            assert(sem[i].details.required && sem[i].details.invalid &&
                   sem[i].details.labelled_by == cui_form_label_id(10) &&
                   sem[i].details.description.length == fields[0].error.length);
            found = true;
        }
        assert(found);
        if (frame)
            assert(cui_focused(ui) == 11 && cui_edit_get_text(e.edit).length == 2);
    }
    assert(cui_begin_frame(ui, 680, 500, .016f));
    cui_begin_box(ui, 90, (cui_box){.fixed_width = true});
    assert(cui_form(ui, 1, &theme, fields, 2, (cui_form_options){.width = -1}) == CUI_FORM_OK);
    cui_end_box(ui);
    assert(cui_end_frame(ui).count == 0);
    size_t collapsed_nodes;
    (void)cui_semantics(ui, &collapsed_nodes);
    assert(collapsed_nodes == 0 && cui_edit_get_text(e.edit).length == 2);
    assert(cui_begin_frame(ui, 680, 500, .016f));
    cui_begin_box(ui, 90, (cui_box){.width = 400, .row = true});
    assert(cui_form(ui, 1, &theme, fields, 2, (cui_form_options){.width = -1}) == CUI_FORM_INVALID);
    cui_end_box(ui);
    assert(cui_end_frame(ui).count == 0);

    cui_edit_destroy(e.edit);
    cui_destroy(ui);
}

static cui_draw_list scoped_group_frame(cui_context *ui, const cui_theme *theme, cui_edit *edit,
                                        cui_input_group_state *state, cui_input_group_options o,
                                        const cui_input_group_addon *addons) {
    assert(cui_begin_frame(ui, 400, 200, .016f));
    cui_begin_box(ui, 90, (cui_box){.width = 380});
    assert(cui_set_text_defaults_v2(
        ui, (cui_text_defaults_v2){
                .fields = CUI_TEXT_DEFAULT_FONT_SIZE | CUI_TEXT_DEFAULT_LINE_HEIGHT |
                          CUI_TEXT_DEFAULT_FAMILY | CUI_TEXT_DEFAULT_WEIGHT |
                          CUI_TEXT_DEFAULT_ITALIC | CUI_TEXT_DEFAULT_COLOR,
                .font_size = 20,
                .line_height = 30,
                .style = {.family = 3, .weight = CUI_TEXT_WEIGHT_BOLD, .italic = true},
                .color = {42, 63, 84, 255}}));
    cui_input_group_result result = cui_input_group(ui, 100, 101, theme, edit, state, addons, 2, o);
    assert(result.error == CUI_FORM_OK && result.input.error == CUI_EDIT_OK);
    cui_end_box(ui);
    cui_draw_list draw = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK);
    return draw;
}

static void scoped_input_group(void) {
    cui_context *ui = cui_create((cui_config){.measure_styled = measure_group_type});
    char buffer[64] = "abc";
    cui_edit *edit =
        cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = sizeof buffer});
    assert(ui && edit);
    const cui_theme theme = cui_theme_light();
    const cui_color ink = {42, 63, 84, 255};
    cui_input_group_state state = {0};
    cui_input_group_options options = {.width = 300};
    const cui_input_group_addon addons[] = {{.id = 110, .label = {"url:", 4}},
                                            {.id = 111,
                                             .alignment = CUI_INPUT_GROUP_INLINE_END,
                                             .kind = CUI_INPUT_GROUP_BUTTON,
                                             .variant = CUI_INPUT_GROUP_PRIMARY,
                                             .label = {"Go", 2},
                                             .width = 60}};
    cui_draw_list draw = scoped_group_frame(ui, &theme, edit, &state, options, addons);
    cui_rect prefix = cui_bounds(ui, 110), input = cui_bounds(ui, 101),
             action = cui_bounds(ui, 111);
    assert(prefix.h == 42 && input.h == 42 && action.h == 42 && prefix.w == 100 && action.w == 60);
    assert(prefix.x + prefix.w == input.x && input.x + input.w == action.x);
    size_t painted = 0;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *cmd = &draw.commands[i];
        if (cmd->type != CUI_DRAW_TEXT)
            continue;
        assert(cmd->font_size == 20 && cmd->bounds.h == 30 && cmd->text_style.family == 3 &&
               cmd->text_style.weight == CUI_TEXT_WEIGHT_BOLD && cmd->text_style.italic);
        cui_color expected = cmd->text.length == 4   ? theme.muted
                             : cmd->text.length == 3 ? ink
                                                     : theme.on_primary;
        assert(!memcmp(&expected, &cmd->color, sizeof expected));
        ++painted;
    }
    assert(painted == 3);

    cui_rect viewport = cui_bounds(ui, cui_input_viewport_id(101));
    cui_event pointer = {.type = CUI_EVENT_POINTER_DOWN, .x = viewport.x + 40, .y = viewport.y + 1};
    assert(cui_queue_event(ui, pointer));
    pointer.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(ui, pointer));
    assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "z"}));
    (void)scoped_group_frame(ui, &theme, edit, &state, options, addons);
    cui_rect ime;
    assert(!strcmp(buffer, "abzc") && cui_focused(ui) == 101);
    assert(cui_text_input_rect(ui, &ime) && ime.h == 30 && ime.x == viewport.x + 60);

    options.width = 138;
    (void)scoped_group_frame(ui, &theme, edit, &state, options, addons);
    prefix = cui_bounds(ui, 110);
    input = cui_bounds(ui, 101);
    action = cui_bounds(ui, 111);
    cui_rect root = cui_bounds(ui, 100);
    assert(prefix.y == input.y && action.y == input.y && prefix.w < 100 && action.w == 60);
    assert(prefix.x + prefix.w <= input.x && input.x + input.w <= action.x);
    assert(action.x + action.w <= root.x + root.w && state.viewport.w > 0);
    assert(cui_text_input_rect(ui, &ime) && ime.x + ime.w <= state.viewport.x + state.viewport.w);

    options.width = 300;
    options.input.masked = true;
    draw = scoped_group_frame(ui, &theme, edit, &state, options, addons);
    const char masked[] = "\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2";
    bool painted_mask = false;
    for (size_t i = 0; i < draw.count; ++i) {
        const cui_draw_command *cmd = &draw.commands[i];
        if (cmd->type != CUI_DRAW_TEXT)
            continue;
        assert(cmd->text.length != 4 || memcmp(cmd->text.data, "abzc", 4));
        if (cmd->text.length == sizeof masked - 1) {
            assert(!memcmp(cmd->text.data, masked, sizeof masked - 1));
            assert(cmd->text_style.family == 3 && cmd->font_size == 20);
            painted_mask = true;
        }
    }
    assert(painted_mask && !strcmp(buffer, "abzc"));
    cui_edit_destroy(edit);
    cui_destroy(ui);
}

static void design_input_groups(void) {
    cui_theme themes[] = {cui_theme_light(), cui_theme_dark(), cui_theme_high_contrast(),
                          cui_theme_terminal()};
    for (size_t theme = 0; theme < 4; ++theme)
        for (int size = CUI_DESIGN_XS; size <= CUI_DESIGN_9XL; ++size) {
            cui_context *ui = cui_create((cui_config){.width = 800, .height = 600});
            char buffer[64] = "abc";
            cui_edit *edit =
                cui_edit_create((cui_edit_config){.buffer = buffer, .capacity = sizeof(buffer)});
            assert(ui && edit);
            cui_input_group_state state = {0};
            cui_input_group_addon addons[] = {{.id = 110,
                                               .alignment = CUI_INPUT_GROUP_INLINE_START,
                                               .kind = CUI_INPUT_GROUP_TEXT,
                                               .label = {"Very long currency prefix", 25}},
                                              {.id = 111,
                                               .alignment = CUI_INPUT_GROUP_INLINE_END,
                                               .kind = CUI_INPUT_GROUP_BUTTON,
                                               .label = {"Go", 2},
                                               .width = 80}};
            cui_input_group_options o = {.width = 600, .design_size = (cui_design_size)size};
            cui_design_metrics d;
            assert(cui_design_measure(o.design_size, themes[theme].font_size / 16, &d));
            assert(cui_begin_frame(ui, 800, 600, .016f));
            assert(
                cui_input_group(ui, 100, 101, &themes[theme], edit, &state, addons, 2, o).error ==
                CUI_FORM_OK);
            cui_draw_list draw = cui_end_frame(ui);
            cui_rect root = cui_bounds(ui, 100), field = cui_bounds(ui, 101),
                     a = cui_bounds(ui, 110), b = cui_bounds(ui, 111);
            assert(root.w == 600 && fabsf(root.h - d.control_height) < .01f);
            assert(b.w == 80 && a.w > 0 && field.w > 0 && field.x >= a.x + a.w &&
                   b.x >= field.x + field.w && b.x + b.w <= root.x + root.w);
            for (size_t i = 0; i < draw.count; ++i)
                if (draw.commands[i].type == CUI_DRAW_TEXT)
                    assert(draw.commands[i].font_size == d.font_size);
            click(ui, 111);
            assert(cui_begin_frame(ui, 800, 600, .016f));
            assert(cui_input_group(ui, 100, 101, &themes[theme], edit, &state, addons, 2, o)
                       .activated_addon == 111);
            cui_end_frame(ui);
            cui_focus(ui, 101);
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "z"}));
            assert(cui_begin_frame(ui, 800, 600, .016f));
            assert(cui_input_group(ui, 100, 101, &themes[theme], edit, &state, addons, 2, o)
                       .input.changed);
            cui_end_frame(ui);
            assert(strchr(buffer, 'z'));
            char saved[64];
            memcpy(saved, buffer, sizeof(buffer));
            cui_input_group_state before = state;
            assert(cui_queue_event(ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "x"}));
            o.design_size = (cui_design_size)-1;
            assert(cui_begin_frame(ui, 800, 600, .016f));
            assert(
                cui_input_group(ui, 100, 101, &themes[theme], edit, &state, addons, 2, o).error ==
                CUI_FORM_INVALID);
            assert(cui_end_frame(ui).count == 0 && !memcmp(saved, buffer, sizeof(buffer)) &&
                   !memcmp(&before, &state, sizeof(state)));
            o.design_size = (cui_design_size)size;
            addons[1].width = 700;
            assert(cui_begin_frame(ui, 800, 600, .016f));
            assert(
                cui_input_group(ui, 100, 101, &themes[theme], edit, &state, addons, 2, o).error ==
                CUI_FORM_INVALID);
            assert(cui_end_frame(ui).count == 0 && !memcmp(saved, buffer, sizeof(buffer)));
            addons[1].width = 80;
            o.font_size = 18;
            assert(cui_begin_frame(ui, 800, 600, .016f));
            assert(
                cui_input_group(ui, 100, 101, &themes[theme], edit, &state, addons, 2, o).error ==
                CUI_FORM_OK);
            draw = cui_end_frame(ui);
            root = cui_bounds(ui, 100);
            assert(fabsf(root.h - d.control_height) < .01f);
            for (size_t i = 0; i < draw.count; ++i)
                if (draw.commands[i].type == CUI_DRAW_TEXT)
                    assert(fabsf(draw.commands[i].font_size - 18) < .001f);
            o.width = 280;
            o.font_size = 0;
            assert(cui_begin_frame(ui, 800, 600, .016f));
            assert(
                cui_input_group(ui, 100, 101, &themes[theme], edit, &state, addons, 2, o).error ==
                CUI_FORM_OK);
            cui_end_frame(ui);
            root = cui_bounds(ui, 100);
            field = cui_bounds(ui, 101);
            b = cui_bounds(ui, 111);
            cui_rect viewport = cui_bounds(ui, cui_input_viewport_id(101));
            assert(root.w == 280 && b.w == 80 && field.w > 0 &&
                   b.x + b.w <= root.x + root.w + .01f && viewport.w > 0);
            assert(cui_last_error(ui) == CUI_OK);
            cui_destroy(ui);
            cui_edit_destroy(edit);
        }
}
#endif
int main(void) {
#ifndef CUI_FORM_BASE_ONLY
    design_forms();
    design_input_groups();
    scoped_input_group();
    responsive_form_type();
    addon_interaction_paint(cui_theme_light());
    addon_interaction_paint(cui_theme_dark());
    loading_addon_artwork();
    inline_group_geometry();
    search_with_leading_icon();
#endif
    planning();
    base_semantics();
    input_groups();
#ifndef CUI_FORM_BASE_ONLY
    composition();
    editing();
#endif
    return 0;
}
