/* SPDX-License-Identifier: MIT */
#include "cui/cui_sdl3.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <gio/gio.h>
#include <string.h>

static const char service[] = "org.freedesktop.portal.Desktop";
static const char path[] = "/org/freedesktop/portal/desktop";
static const char interface[] = "org.freedesktop.portal.Settings";
static const char appearance[] = "org.freedesktop.appearance";
static const uint32_t both =
    CUI_SYSTEM_PREFERENCE_HIGH_CONTRAST | CUI_SYSTEM_PREFERENCE_REDUCED_MOTION;

typedef struct {
    uint32_t contrast;
    bool hold_read;
    GDBusMethodInvocation *pending;
} fake_portal;

static void read_all(GDBusConnection *connection, const gchar *sender, const gchar *object,
                     const gchar *iface, const gchar *method, GVariant *args,
                     GDBusMethodInvocation *invocation, gpointer data) {
    (void)connection;
    (void)sender;
    (void)object;
    (void)iface;
    assert(strcmp(method, "ReadAll") == 0);
    const char **namespaces;
    g_variant_get(args, "(^a&s)", &namespaces);
    assert(namespaces[0] && strcmp(namespaces[0], appearance) == 0 && !namespaces[1]);
    g_free(namespaces);
    fake_portal *portal = data;
    if (portal->hold_read) {
        assert(!portal->pending);
        portal->pending = invocation;
        return;
    }
    GVariantBuilder keys, groups;
    g_variant_builder_init(&keys, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_init(&groups, G_VARIANT_TYPE("a{sa{sv}}"));
    g_variant_builder_add(&keys, "{sv}", "contrast", g_variant_new_uint32(portal->contrast));
    g_variant_builder_add(&groups, "{s@a{sv}}", appearance, g_variant_builder_end(&keys));
    g_dbus_method_invocation_return_value(
        invocation, g_variant_new("(@a{sa{sv}})", g_variant_builder_end(&groups)));
}

static void own_name(GDBusConnection *bus, bool own) {
    GError *error = NULL;
    GVariant *reply = g_dbus_connection_call_sync(
        bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
        own ? "RequestName" : "ReleaseName",
        own ? g_variant_new("(su)", service, 0u) : g_variant_new("(s)", service),
        G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 1000, NULL, &error);
    g_assert_no_error(error);
    guint32 result;
    g_variant_get(reply, "(u)", &result);
    assert(result == 1);
    g_variant_unref(reply);
}

static void emit(GDBusConnection *bus, const char *space, const char *key, GVariant *value) {
    GError *error = NULL;
    assert(g_dbus_connection_emit_signal(bus, NULL, path, interface, "SettingChanged",
                                         g_variant_new("(ssv)", space, key, value), &error));
    g_assert_no_error(error);
    assert(g_dbus_connection_flush_sync(bus, NULL, &error));
    g_assert_no_error(error);
}

static void expect(cui_sdl3 *host, cui_context *ui, uint32_t known, bool contrast, bool reduced,
                   uint64_t revision) {
    const Uint64 start = SDL_GetTicks();
    do {
        while (g_main_context_iteration(NULL, FALSE)) {
        }
        (void)SDL_WaitEventTimeout(NULL, 10);
        assert(cui_sdl3_poll(host, ui));
        cui_platform_accessibility_preferences_v1 snapshot;
        assert(cui_sdl3_accessibility_preferences_v1(host, &snapshot));
        assert(snapshot.revision <= revision);
        if (snapshot.revision == revision && cui_needs_redraw(ui)) {
            assert(snapshot.known == known && snapshot.high_contrast == contrast &&
                   snapshot.reduced_motion == reduced);
            assert(cui_begin_frame(ui, 120, 80, 0));
            (void)cui_end_frame(ui);
            assert(!cui_needs_redraw(ui));
            return;
        }
    } while (SDL_GetTicks() - start < 2000);
    assert(!"Expected a changed portal observation to wake the UI");
}

int main(void) {
    assert(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
    assert(SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE));
    GError *error = NULL;
    GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
    g_assert_no_error(error);
    GDBusNodeInfo *info = g_dbus_node_info_new_for_xml(
        "<node><interface name='org.freedesktop.portal.Settings'>"
        "<method name='ReadAll'><arg type='as' direction='in'/>"
        "<arg type='a{sa{sv}}' direction='out'/></method>"
        "<signal name='SettingChanged'><arg type='s'/><arg type='s'/><arg type='v'/></signal>"
        "</interface></node>",
        &error);
    g_assert_no_error(error);
    fake_portal portal = {.contrast = 1};
    const GDBusInterfaceVTable vtable = {.method_call = read_all};
    guint object = g_dbus_connection_register_object(bus, path, info->interfaces[0], &vtable,
                                                     &portal, NULL, &error);
    g_assert_no_error(error);
    assert(object);
    own_name(bus, true);

    cui_sdl3 *host = cui_sdl3_create("portal settings", 120, 80, NULL);
    cui_context *ui = cui_create((cui_config){.width = 120, .height = 80});
    assert(host && ui && strcmp(SDL_GetCurrentVideoDriver(), "dummy") == 0);
    assert(cui_sdl3_poll(host, ui) && cui_begin_frame(ui, 120, 80, 0));
    (void)cui_end_frame(ui);
    assert(!cui_needs_redraw(ui));

    cui_platform_accessibility_preferences_v1 snapshot = {.revision = 99};
    assert(!cui_sdl3_accessibility_preferences_v1(host, &snapshot) && snapshot.revision == 99);
    assert(!cui_sdl3_observe_accessibility_preferences_v1(NULL));
    assert(cui_sdl3_observe_accessibility_preferences_v1(host));
    assert(cui_sdl3_observe_accessibility_preferences_v1(host));
    assert(!cui_sdl3_accessibility_preferences_v1(host, NULL));
    assert(cui_sdl3_accessibility_preferences_v1(host, &snapshot) && snapshot.known == 0 &&
           snapshot.revision == 1);
    expect(host, ui, CUI_SYSTEM_PREFERENCE_HIGH_CONTRAST, true, false, 2);

    emit(bus, appearance, "contrast", g_variant_new_uint32(1));
    emit(bus, appearance, "contrast", g_variant_new_string("invalid"));
    emit(bus, "org.freedesktop.other", "contrast", g_variant_new_uint32(0));
    /* No service dispatch in this step. The signal must wake an idle SDL loop. */
    emit(bus, appearance, "reduced-motion", g_variant_new_uint32(1));
    assert(SDL_WaitEventTimeout(NULL, 2000));
    expect(host, ui, both, true, true, 3);
    emit(bus, appearance, "contrast", g_variant_new_uint32(47));
    expect(host, ui, both, false, true, 4);

    own_name(bus, false);
    expect(host, ui, 0, false, false, 5);
    portal.contrast = 0;
    own_name(bus, true);
    expect(host, ui, CUI_SYSTEM_PREFERENCE_HIGH_CONTRAST, false, false, 6);
    cui_destroy(ui);
    cui_sdl3_destroy(host);

    /* Teardown is valid while the remote service still holds the startup read. */
    portal.hold_read = true;
    host = cui_sdl3_create("pending portal settings", 120, 80, NULL);
    assert(host && cui_sdl3_observe_accessibility_preferences_v1(host));
    const Uint64 start = SDL_GetTicks();
    while (!portal.pending && SDL_GetTicks() - start < 2000) {
        (void)g_main_context_iteration(NULL, FALSE);
        SDL_Delay(1);
    }
    assert(portal.pending);
    cui_sdl3_destroy(host);
    g_dbus_method_invocation_return_dbus_error(portal.pending, "org.freedesktop.portal.TestClosed",
                                               "Observer already closed");
    own_name(bus, false);
    /* Closing before the private connection has started also releases its resources. */
    for (unsigned i = 0; i < 8; i++) {
        host = cui_sdl3_create("short-lived portal observer", 120, 80, NULL);
        assert(host && cui_sdl3_observe_accessibility_preferences_v1(host));
        cui_sdl3_destroy(host);
    }
    assert(g_dbus_connection_unregister_object(bus, object));
    g_dbus_node_info_unref(info);
    g_object_unref(bus);
    return 0;
}
