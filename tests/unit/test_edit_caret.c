/* SPDX-License-Identifier: MIT */
#include "cui/cui_components.h"
#include "cui/cui_editor.h"
#include <assert.h>
#include <string.h>

typedef enum { INPUT, TEXTAREA, EDITOR } control;
typedef struct {
    cui_context *ui;
    cui_edit *edit;
    cui_input_state input;
    cui_textarea_state textarea;
    cui_editor_state editor;
    control kind;
    bool readonly, disabled, inert, omitted, blur_after_submit;
} fixture;

static bool frame(fixture *f, float dt) {
    cui_theme theme = cui_theme_light();
    theme.caret = (cui_color){17, 91, 203, 255};
    assert(cui_begin_frame(f->ui, 400, 300, dt));
    cui_begin_box(f->ui, 0, (cui_box){.inert = f->inert});
    if (!f->omitted) {
        cui_textarea_options multiline = {
            .width = 180, .height = 100, .readonly = f->readonly, .disabled = f->disabled};
        switch (f->kind) {
        case INPUT:
            assert(cui_input_ex(f->ui, 10, &theme, cui_string("Edit"), f->edit, &f->input,
                                (cui_input_options){
                                    .width = -1, .readonly = f->readonly, .disabled = f->disabled})
                       .error == CUI_EDIT_OK);
            break;
        case TEXTAREA:
            assert(cui_textarea(f->ui, 10, &theme, cui_string("Edit"), f->edit, &f->textarea,
                                multiline)
                       .error == CUI_TEXTAREA_OK);
            break;
        case EDITOR:
            assert(cui_editor(f->ui, 10, &theme, cui_string("Edit"), &f->editor,
                              (cui_editor_options){.textarea = multiline})
                       .error == CUI_TEXTAREA_OK);
            break;
        }
    }
    cui_end_box(f->ui);
    if (f->blur_after_submit)
        cui_focus(f->ui, 0);
    cui_draw_list list = cui_end_frame(f->ui);
    assert(cui_last_error(f->ui) == CUI_OK);
    size_t count = 0;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *cmd = &list.commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->bounds.w == 1 && cmd->bounds.h > 1 &&
            cmd->color.r == theme.caret.r && cmd->color.g == theme.caret.g &&
            cmd->color.b == theme.caret.b && cmd->color.a)
            ++count;
    }
    assert(count <= 1);
    return count == 1;
}

static void deadline(fixture *f, double delay) {
    cui_redraw_schedule schedule = cui_get_redraw_schedule(f->ui);
    assert(schedule.delay_seconds == delay);
    assert(cui_needs_redraw(f->ui) == (schedule.immediate || delay > 0));
}

static void run(control kind) {
    char value[128] = "abc";
    cui_textarea_line lines[16];
    fixture f = {.kind = kind,
                 .ui = cui_create((cui_config){.width = 400, .height = 300}),
                 .edit = cui_edit_create((cui_edit_config){
                     .buffer = value, .capacity = sizeof(value), .multiline = kind != INPUT})};
    assert(f.ui && f.edit);
    assert(cui_edit_select(f.edit, 0, 0) == CUI_EDIT_OK);
    if (kind == TEXTAREA)
        assert(cui_textarea_state_init(&f.textarea, lines, 16));
    if (kind == EDITOR)
        assert(cui_editor_state_init(&f.editor, f.edit, lines, 16));
    assert(!frame(&f, 0));
    deadline(&f, 0);
    cui_focus(f.ui, 10);
    assert(cui_get_redraw_schedule(f.ui).immediate);
    assert(frame(&f, 0));
    deadline(&f, .5);
    assert(frame(&f, .375f));
    deadline(&f, .125);
    assert(!cui_get_redraw_schedule(f.ui).immediate);
    cui_invalidate(f.ui);
    cui_redraw_schedule invalidated = cui_get_redraw_schedule(f.ui);
    assert(invalidated.immediate && invalidated.delay_seconds == .125);
    assert(!frame(&f, .125f));
    deadline(&f, .5);
    cui_rect hidden;
    assert(cui_text_input_rect(f.ui, &hidden) && hidden.w == 1 && hidden.h > 1);
    assert(frame(&f, .5f));
    cui_rect visible;
    assert(cui_text_input_rect(f.ui, &visible) && hidden.x == visible.x && hidden.y == visible.y);
    assert(!frame(&f, .5f));
    assert(frame(&f, 1.875f)); /* Skip missed edges and use the current phase. */
    deadline(&f, .125);

    assert(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_KEY_DOWN, .key = CUI_KEY_END}));
    assert(cui_get_redraw_schedule(f.ui).immediate);
    assert(frame(&f, 0));
    assert(cui_edit_get_state(f.edit).cursor == 3);
    deadline(&f, .5);
    assert(!frame(&f, .5f));
    assert(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_TEXT, .text = "!"}));
    assert(frame(&f, 0) && !strcmp(value, "abc!"));
    assert(!frame(&f, .5f));

    assert(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_COMPOSITION_UPDATE,
                                             .text_data = "xy",
                                             .text_length = 2,
                                             .composition_anchor = 2,
                                             .composition_cursor = 2}));
    assert(frame(&f, 0) && !strcmp(value, "abc!"));
    assert(frame(&f, .75f));
    deadline(&f, 0);
    assert(cui_queue_event(f.ui, (cui_event){.type = CUI_EVENT_COMPOSITION_CANCEL}));
    assert(frame(&f, 0) && !strcmp(value, "abc!"));
    deadline(&f, .5);
    assert(!frame(&f, .5f));

    cui_set_reduced_motion(f.ui, true);
    assert(frame(&f, .25f));
    assert(frame(&f, .75f));
    deadline(&f, 0);
    assert(!cui_get_redraw_schedule(f.ui).immediate);
    cui_set_reduced_motion(f.ui, false);
    assert(frame(&f, 0));
    assert(!frame(&f, .5f));

    f.readonly = true;
    assert(!frame(&f, 0) && cui_focused(f.ui) == 10);
    assert(!frame(&f, .75f));
    deadline(&f, 0);
    f.readonly = false;
    assert(frame(&f, 0));
    f.blur_after_submit = true;
    assert(!frame(&f, 0) && !cui_focused(f.ui));
    deadline(&f, 0);
    f.blur_after_submit = false;
    cui_focus(f.ui, 10);
    assert(frame(&f, 0));
    f.disabled = true;
    assert(!frame(&f, 0));
    deadline(&f, 0);
    f.disabled = false;
    assert(!frame(&f, 0));
    cui_focus(f.ui, 10);
    assert(frame(&f, 0));
    f.inert = true;
    assert(!frame(&f, 0));
    deadline(&f, 0);
    f.inert = false;
    cui_focus(f.ui, 10);
    assert(frame(&f, 0));
    f.omitted = true;
    assert(!frame(&f, .75f));
    deadline(&f, 0);
    f.omitted = false;
    cui_focus(f.ui, 10);
    assert(frame(&f, 0));

    cui_destroy(f.ui);
    cui_edit_destroy(f.edit);
}
int main(void) {
    run(INPUT);
    run(TEXTAREA);
    run(EDITOR);
    return 0;
}
