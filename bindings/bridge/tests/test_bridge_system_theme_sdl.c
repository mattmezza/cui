/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include <SDL3/SDL.h>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static uint32_t find_preset(const char *name) {
    for (uint32_t i = 0; i < cui_bridge_theme_preset_count(); ++i) {
        char candidate[64];
        uint32_t length;
        assert(cui_bridge_theme_preset_name(i, candidate, sizeof(candidate), &length) ==
               CUI_BRIDGE_OK);
        if (strcmp(candidate, name) == 0)
            return i;
    }
    assert(!"Theme preset was not found");
    return UINT32_MAX;
}

typedef struct {
    cui_bridge_app *app;
    uint32_t light, dark;
} fixture;

static void expect_system_preset(const fixture *test) {
    uint32_t expected = SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK ? test->dark : test->light;
    uint32_t applied;
    assert(cui_bridge_get_theme_preset(test->app, &applied) == CUI_BRIDGE_OK &&
           applied == expected);
}

static cui_bridge_status after_frame(void *user) {
    expect_system_preset(user);
    return CUI_BRIDGE_CLOSED;
}

int main(void) {
    assert(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
    assert(SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE));
    cui_bridge_options options = {.struct_size = sizeof(options),
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .backend = CUI_BRIDGE_BACKEND_SDL,
                                  .width = 160,
                                  .height = 100,
                                  .font_path_utf8 = getenv("CUI_TEST_FONT")};
    cui_bridge_status status;
    fixture test = {.app = cui_bridge_create(&options, &status),
                    .light = find_preset("Default Light"),
                    .dark = find_preset("Default Dark")};
    assert(test.app && status == CUI_BRIDGE_OK);
    assert(strcmp(SDL_GetCurrentVideoDriver(), "dummy") == 0);
    cui_bridge_node root;
    assert(cui_bridge_node_create(test.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root",
                                  &root) == CUI_BRIDGE_OK);
#ifdef CUI_TEST_NO_LINUX_PREFERENCES
    assert(cui_bridge_follow_system_accessibility_v1(test.app, CUI_BRIDGE_SYSTEM_HIGH_CONTRAST) ==
           CUI_BRIDGE_BACKEND_UNAVAILABLE);
    uint32_t active;
    assert(cui_bridge_get_active_system_accessibility_v1(test.app, &active) == CUI_BRIDGE_OK &&
           active == 0);
#endif
    assert(cui_bridge_follow_system_theme_v1(test.app, test.light, test.dark) == CUI_BRIDGE_OK);
    expect_system_preset(&test);
    SDL_Event event = {.type = SDL_EVENT_SYSTEM_THEME_CHANGED};
    assert(SDL_PushEvent(&event));
    assert(cui_bridge_step(test.app, 0) == CUI_BRIDGE_OK);
    expect_system_preset(&test);
    uint32_t explicit_preset =
        SDL_GetSystemTheme() == SDL_SYSTEM_THEME_DARK ? test.light : test.dark;
    assert(cui_bridge_set_theme_preset(test.app, explicit_preset) == CUI_BRIDGE_OK);
    assert(SDL_PushEvent(&event));
    assert(cui_bridge_step(test.app, 0) == CUI_BRIDGE_OK);
    uint32_t applied;
    assert(cui_bridge_get_theme_preset(test.app, &applied) == CUI_BRIDGE_OK &&
           applied == explicit_preset);
    assert(cui_bridge_follow_system_theme_v1(test.app, test.light, test.dark) == CUI_BRIDGE_OK);
    assert(SDL_PushEvent(&event));
    assert(cui_bridge_run(test.app, after_frame, &test) == CUI_BRIDGE_CLOSED);
    assert(cui_bridge_follow_system_theme_v1(test.app, test.light, test.dark) == CUI_BRIDGE_CLOSED);
    cui_bridge_destroy(test.app);
    return 0;
}
