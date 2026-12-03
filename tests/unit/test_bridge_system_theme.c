/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

static bool read_appearance(void *user, cui_platform_appearance *out) {
    *out = *(const cui_platform_appearance *)user;
    return true;
}

static void expect_preset(cui_bridge_app *app, uint32_t index) {
    uint32_t observed;
    cui_theme expected;
    assert(cui_bridge_get_theme_preset(app, &observed) == CUI_BRIDGE_OK && observed == index);
    assert(cui_theme_preset_get(index, &expected));
    assert(app->theme.dark == expected.dark && app->theme.background.r == expected.background.r &&
           app->theme.background.g == expected.background.g &&
           app->theme.background.b == expected.background.b &&
           app->theme.background.a == expected.background.a);
}

typedef struct {
    cui_platform_appearance scheme;
    cui_platform_accessibility_preferences_v1 preferences;
    bool available, observing;
    unsigned starts, stops;
} fake_settings;

static bool observe_preferences(void *user, bool enabled) {
    fake_settings *settings = user;
    if (!settings->available)
        return false;
    assert(enabled != settings->observing);
    settings->observing = enabled;
    if (enabled)
        settings->starts++;
    else
        settings->stops++;
    return true;
}
static bool read_preferences(void *user, cui_platform_accessibility_preferences_v1 *out) {
    const fake_settings *settings = user;
    if (!settings->observing)
        return false;
    *out = settings->preferences;
    return true;
}
static bool read_scheme(void *user, cui_platform_appearance *out) {
    const fake_settings *settings = user;
    *out = settings->scheme;
    return true;
}
static void expect_accessibility(cui_bridge_app *app, uint32_t active) {
    uint32_t result;
    assert(cui_bridge_get_active_system_accessibility_v1(app, &result) == CUI_BRIDGE_OK &&
           result == active);
    assert(cui_reduced_motion(app->ui) == ((active & CUI_BRIDGE_SYSTEM_REDUCED_MOTION) != 0));
    if (active & CUI_BRIDGE_SYSTEM_HIGH_CONTRAST) {
        const cui_theme high = cui_theme_high_contrast();
        assert(app->theme.dark == high.dark && app->theme.background.r == high.background.r &&
               app->theme.accent.r == high.accent.r && app->theme.accent.g == high.accent.g &&
               app->theme.accent.b == high.accent.b && app->theme.font_size == high.font_size);
    }
}
static void test_accessibility(cui_bridge_options options, uint32_t light, uint32_t dark) {
    const uint32_t high = CUI_BRIDGE_SYSTEM_HIGH_CONTRAST;
    const uint32_t motion = CUI_BRIDGE_SYSTEM_REDUCED_MOTION;
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_follow_system_accessibility_v1(app, high | motion) ==
           CUI_BRIDGE_BACKEND_UNAVAILABLE);
    assert(cui_bridge_follow_system_accessibility_v1(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_active_system_accessibility_v1(app, NULL) == CUI_BRIDGE_INVALID_ARGUMENT);
    expect_accessibility(app, 0);

    fake_settings settings = {.scheme = {.capabilities = CUI_APPEARANCE_SYSTEM_THEME},
                              .preferences = {.known = high, .high_contrast = true}};
    app->native = &settings;
    app->native_appearance = read_scheme;
    app->native_observe_accessibility_preferences = observe_preferences;
    app->native_accessibility_preferences = read_preferences;
    assert(cui_bridge_follow_system_accessibility_v1(app, high | motion) ==
           CUI_BRIDGE_BACKEND_UNAVAILABLE);
    expect_accessibility(app, 0);
    settings.available = true;
    assert(cui_bridge_follow_system_accessibility_v1(app, high | motion) == CUI_BRIDGE_OK);
    expect_accessibility(app, high);
    uint32_t preset = UINT32_MAX;
    assert(cui_bridge_get_theme_preset(app, &preset) == CUI_BRIDGE_EMPTY && preset == UINT32_MAX);
    assert(cui_bridge_follow_system_accessibility_v1(app, 0) == CUI_BRIDGE_OK);
    expect_accessibility(app, 0);
    assert(!app->theme.dark && app->theme.background.r == cui_theme_light().background.r);
    assert(settings.starts == 1 && settings.stops == 1 && !settings.observing);

    assert(cui_bridge_follow_system_accessibility_v1(app, high | motion) == CUI_BRIDGE_OK);
    assert(cui_bridge_follow_system_theme_v1(app, light, dark) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    /* The high-contrast palette is dark even when the selected preset is light. */
    assert(cui_bridge_get_theme_preset(app, &preset) == CUI_BRIDGE_OK && preset == light);
    expect_accessibility(app, high);
    settings.scheme.appearance = CUI_SYSTEM_APPEARANCE_DARK;
    settings.preferences = (cui_platform_accessibility_preferences_v1){motion, false, true, 2};
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_theme_preset(app, &preset) == CUI_BRIDGE_OK && preset == dark);
    expect_accessibility(app, high | motion);
    assert(cui_bridge_set_theme_preset(app, light) == CUI_BRIDGE_OK);
    assert(cui_bridge_follow_system_accessibility_v1(app, UINT32_MAX) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_get_theme_preset(app, &preset) == CUI_BRIDGE_OK && preset == light);
    expect_accessibility(app, high | motion);

    settings.preferences = (cui_platform_accessibility_preferences_v1){.known = high};
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_preset(app, light);
    expect_accessibility(app, motion);
    assert(cui_bridge_follow_system_accessibility_v1(app, high) == CUI_BRIDGE_OK);
    expect_accessibility(app, 0);
    assert(settings.starts == 2 && settings.stops == 1 && settings.observing);
    settings.preferences.high_contrast = true;
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_accessibility(app, high);
    assert(cui_bridge_follow_system_accessibility_v1(app, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_follow_system_accessibility_v1(app, 0) == CUI_BRIDGE_OK);
    expect_preset(app, light);
    expect_accessibility(app, 0);
    assert(settings.starts == 2 && settings.stops == 2 && !settings.observing);
    app->native = NULL;
    cui_bridge_destroy(app);
}

int main(void) {
    uint32_t light = 0, dark = 0, alternate_dark = 0;
    for (uint32_t index = 0; index < cui_bridge_theme_preset_count(); ++index) {
        if (cui_theme_preset_is_dark(index)) {
            if (dark == 0)
                dark = index;
            else
                alternate_dark = index;
        }
    }
    assert(dark && alternate_dark && !cui_theme_preset_is_dark(light));
    cui_bridge_status status;
    cui_bridge_options options = {.struct_size = sizeof(options),
                                  .abi_version = CUI_BRIDGE_ABI_VERSION,
                                  .width = 160,
                                  .height = 100};
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    assert(app && status == CUI_BRIDGE_OK);
    cui_bridge_node root;
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           CUI_BRIDGE_OK);
    uint32_t unused = UINT32_MAX;
    assert(cui_bridge_get_theme_preset(app, &unused) == CUI_BRIDGE_EMPTY && unused == UINT32_MAX);
    assert(cui_bridge_follow_system_theme_v1(app, light, dark) == CUI_BRIDGE_BACKEND_UNAVAILABLE);

    cui_platform_appearance host = {.capabilities = CUI_APPEARANCE_SYSTEM_THEME, .revision = 1};
    app->native = &host;
    app->native_appearance = read_appearance;
    assert(cui_bridge_set_theme_preset(app, dark) == CUI_BRIDGE_OK);
    assert(cui_bridge_follow_system_theme_v1(app, light, dark) == CUI_BRIDGE_OK);
    expect_preset(app, light);
    host.appearance = CUI_SYSTEM_APPEARANCE_DARK;
    ++host.revision;
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_preset(app, dark);
    host.appearance = CUI_SYSTEM_APPEARANCE_UNKNOWN;
    ++host.revision;
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_preset(app, dark);
    assert(cui_bridge_follow_system_theme_v1(app, light, alternate_dark) == CUI_BRIDGE_OK);
    expect_preset(app, alternate_dark);
    assert(cui_bridge_follow_system_theme_v1(app, dark, light) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_follow_system_theme_v1(app, light, UINT32_MAX) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_set_theme_preset(app, UINT32_MAX) == CUI_BRIDGE_INVALID_ARGUMENT);
    expect_preset(app, alternate_dark);

    host.appearance = CUI_SYSTEM_APPEARANCE_LIGHT;
    ++host.revision;
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_preset(app, light);
    assert(cui_bridge_set_theme_preset(app, light) == CUI_BRIDGE_OK);
    host.appearance = CUI_SYSTEM_APPEARANCE_DARK;
    ++host.revision;
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_preset(app, light);
    assert(cui_bridge_follow_system_theme_v1(app, light, dark) == CUI_BRIDGE_OK);
    expect_preset(app, dark);
    host.capabilities = 0;
    host.appearance = CUI_SYSTEM_APPEARANCE_LIGHT;
    assert(cui_bridge_follow_system_theme_v1(app, light, alternate_dark) ==
           CUI_BRIDGE_BACKEND_UNAVAILABLE);
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_preset(app, dark);
    host.capabilities = CUI_APPEARANCE_SYSTEM_THEME;
    assert(cui_bridge_step(app, 0) == CUI_BRIDGE_OK);
    expect_preset(app, light);
    app->native = NULL;
    cui_bridge_destroy(app);
    test_accessibility(options, light, dark);
    return 0;
}
