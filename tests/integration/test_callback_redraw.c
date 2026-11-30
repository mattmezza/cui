/* SPDX-License-Identifier: MIT */
#include "cui/cui_components.h"
#include "cui/cui_sdl3.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

enum step {
    SETTLE,
    WAIT_FOR_BLINK,
    WAIT_FOR_TEXT,
    SETTLE_REDUCED,
    WAIT_REDUCED,
    ARM_BEFORE_QUIT,
    WAIT_FOR_QUIT
};

typedef struct {
    cui_sdl3 *host;
    cui_context *ui;
    cui_font *font;
    cui_edit *edit;
    cui_input_state input;
    char value[16];
    enum step step;
    Uint64 started;
    unsigned blink_frames;
    unsigned quits;
} probe;

static Uint32 SDLCALL send_event(void *text, SDL_TimerID timer, Uint32 interval) {
    (void)timer;
    (void)interval;
    SDL_Event event = text ? (SDL_Event){.text = {.type = SDL_EVENT_TEXT_INPUT, .text = text}}
                           : (SDL_Event){.type = SDL_EVENT_QUIT};
    assert(SDL_PushEvent(&event));
    return 0;
}

static bool SDLCALL drop_application_events(void *user, SDL_Event *event) {
    (void)user;
    return event->type < SDL_EVENT_USER;
}

static bool init(void *user, int argc, char **argv, cui_sdl3 **host, cui_context **ui) {
    probe *s = user;
    assert(argc == 2);
    s->font = cui_font_open(argv[1]);
    assert(s->font);
    s->host = cui_sdl3_create("Callback redraw test", 320, 160, s->font);
    s->ui = cui_create((cui_config){.width = 320, .height = 160});
    s->edit = cui_edit_create((cui_edit_config){.buffer = s->value, .capacity = sizeof(s->value)});
    assert(s->host && s->ui && s->edit);
    SDL_SetEventFilter(drop_application_events, NULL);
    SDL_Event active = {.type = SDL_EVENT_WINDOW_FOCUS_GAINED};
    assert(SDL_PushEvent(&active));
    cui_focus(s->ui, 10);
    assert(SDL_AddTimer(5000, send_event, NULL));
    *host = s->host;
    *ui = s->ui;
    return true;
}

static bool has_caret(const cui_draw_list *list, cui_color color) {
    for (size_t i = 0; i < list->count; ++i) {
        const cui_draw_command *cmd = &list->commands[i];
        if (cmd->type == CUI_DRAW_RECT && cmd->bounds.w == 1 && cmd->bounds.h > 1 &&
            cmd->color.r == color.r && cmd->color.g == color.g && cmd->color.b == color.b &&
            cmd->color.a)
            return true;
    }
    return false;
}

static int frame(void *user, cui_sdl3 *host, cui_context *ui) {
    probe *s = user;
    assert(cui_sdl3_poll(host, ui));
    const Uint64 now = SDL_GetTicksNS();
    assert(cui_begin_frame(ui, 320, 160, cui_sdl3_frame_delta(host)));
    cui_theme theme = cui_theme_light();
    theme.caret = (cui_color){17, 91, 203, 255};
    assert(
        cui_input_ex(ui, 10, &theme, cui_string("Edit"), s->edit, &s->input, (cui_input_options){0})
            .error == CUI_EDIT_OK);
    cui_draw_list list = cui_end_frame(ui);
    assert(cui_last_error(ui) == CUI_OK && cui_sdl3_render(host, &list, theme.background));
    bool visible = has_caret(&list, theme.caret);
    cui_redraw_schedule schedule = cui_get_redraw_schedule(ui);
    switch (s->step) {
    case SETTLE:
        if (!schedule.immediate && schedule.delay_seconds > .25) {
            assert(visible);
            s->started = now;
            s->step = WAIT_FOR_BLINK;
        }
        break;
    case WAIT_FOR_BLINK:
        /* Allow a small number of unsolicited SDL iteration opportunities. */
        assert(++s->blink_frames <= 3);
        if (!visible) {
            assert(now - s->started >= SDL_MS_TO_NS(200));
            s->started = now;
            s->step = WAIT_FOR_TEXT;
            assert(SDL_AddTimer(40, send_event, "x"));
        }
        break;
    case WAIT_FOR_TEXT:
        if (s->value[0]) {
            assert(!strcmp(s->value, "x") && visible && schedule.delay_seconds == .5);
            assert(now - s->started < SDL_MS_TO_NS(450));
            cui_set_reduced_motion(ui, true);
            s->step = SETTLE_REDUCED;
        }
        break;
    case SETTLE_REDUCED:
        assert(visible && schedule.delay_seconds == 0);
        if (!schedule.immediate) {
            s->started = now;
            s->step = WAIT_REDUCED;
            assert(SDL_AddTimer(620, send_event, "y"));
        }
        break;
    case WAIT_REDUCED:
        assert(!strcmp(s->value, "xy") && visible && schedule.delay_seconds == 0);
        assert(now - s->started >= SDL_MS_TO_NS(570));
        cui_set_reduced_motion(ui, false);
        s->step = ARM_BEFORE_QUIT;
        break;
    case ARM_BEFORE_QUIT:
        if (!schedule.immediate && schedule.delay_seconds > .25) {
            s->step = WAIT_FOR_QUIT;
            assert(SDL_AddTimer(50, send_event, NULL));
        }
        break;
    case WAIT_FOR_QUIT:
        assert(visible);
        break;
    }
    return 0;
}

static void quit(void *user, bool success) {
    probe *s = user;
    assert(success && s->step == WAIT_FOR_QUIT);
    ++s->quits;
    SDL_SetEventFilter(NULL, NULL);
    cui_edit_destroy(s->edit);
    cui_destroy(s->ui);
    cui_sdl3_destroy(s->host);
    cui_font_close(s->font);
}

int main(int argc, char **argv) {
    const char *driver = getenv("SDL_VIDEODRIVER");
    const char *isolated = getenv("CUI_TEST_VIRTUAL_DISPLAY");
    if (!driver ||
        (strcmp(driver, "dummy") && (strcmp(driver, "x11") || !isolated || strcmp(isolated, "1"))))
        return 77;
    probe s = {0};
    int result = cui_sdl3_run_with_options(argc, argv, (cui_sdl3_app){&s, init, frame, quit},
                                           (cui_sdl3_run_options){.redraw_deadlines = true});
    assert(s.quits == 1);
    return result;
}
