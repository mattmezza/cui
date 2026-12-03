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
    return 0;
}
