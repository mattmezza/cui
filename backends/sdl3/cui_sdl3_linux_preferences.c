/* SPDX-License-Identifier: MIT */
#include "cui_sdl3_linux_preferences.h"
#include <SDL3/SDL.h>
#include <gio/gio.h>

static const char service[] = "org.freedesktop.portal.Desktop";
static const char path[] = "/org/freedesktop/portal/desktop";
static const char interface[] = "org.freedesktop.portal.Settings";
static const char appearance[] = "org.freedesktop.appearance";
static const char dbus[] = "org.freedesktop.DBus";
static const char dbus_path[] = "/org/freedesktop/DBus";

struct cui_sdl3_linux_preferences {
    GMainContext *context;
    GMainLoop *loop;
    GThread *thread;
    GCancellable *cancel;
    GDBusConnection *connection;
    char *owner;
    guint settings_subscription;
    unsigned subscriptions;
    GMutex mutex;
    uint32_t wake_event;
    cui_platform_accessibility_preferences_v1 observed;
};

void cui_sdl3_linux_preferences_get(cui_sdl3_linux_preferences *observer,
                                    cui_platform_accessibility_preferences_v1 *out) {
    g_mutex_lock(&observer->mutex);
    *out = observer->observed;
    g_mutex_unlock(&observer->mutex);
}
static void publish(cui_sdl3_linux_preferences *observer,
                    cui_platform_accessibility_preferences_v1 candidate) {
    g_mutex_lock(&observer->mutex);
    bool changed = candidate.known != observer->observed.known ||
                   candidate.high_contrast != observer->observed.high_contrast ||
                   candidate.reduced_motion != observer->observed.reduced_motion;
    if (changed) {
        const uint64_t revision = observer->observed.revision;
        candidate.revision = revision == UINT64_MAX ? revision : revision + 1;
        observer->observed = candidate;
    }
    g_mutex_unlock(&observer->mutex);
    if (changed && !g_cancellable_is_cancelled(observer->cancel)) {
        /* Wake the owner without running application event watches on this worker. */
        SDL_Event wake = {.common = {.type = observer->wake_event, .timestamp = SDL_GetTicksNS()}};
        (void)SDL_PeepEvents(&wake, 1, SDL_ADDEVENT, 0, 0);
    }
}
static void apply_setting(cui_platform_accessibility_preferences_v1 *candidate, const char *key,
                          GVariant *value) {
    if (!g_variant_is_of_type(value, G_VARIANT_TYPE_UINT32))
        return;
    bool preferred = g_variant_get_uint32(value) == 1;
    if (g_str_equal(key, "contrast")) {
        candidate->known |= CUI_SYSTEM_PREFERENCE_HIGH_CONTRAST;
        candidate->high_contrast = preferred;
    } else if (g_str_equal(key, "reduced-motion")) {
        candidate->known |= CUI_SYSTEM_PREFERENCE_REDUCED_MOTION;
        candidate->reduced_motion = preferred;
    }
}
static void setting_changed(GDBusConnection *connection, const gchar *sender, const gchar *object,
                            const gchar *iface, const gchar *signal, GVariant *parameters,
                            gpointer data) {
    (void)connection;
    (void)sender;
    (void)object;
    (void)iface;
    (void)signal;
    if (!g_variant_is_of_type(parameters, G_VARIANT_TYPE("(ssv)")))
        return;
    const char *space, *key;
    GVariant *value;
    g_variant_get(parameters, "(&s&sv)", &space, &key, &value);
    if (g_str_equal(space, appearance)) {
        cui_platform_accessibility_preferences_v1 candidate;
        cui_sdl3_linux_preferences_get(data, &candidate);
        apply_setting(&candidate, key, value);
        publish(data, candidate);
    }
    g_variant_unref(value);
}
static void subscription_finished(gpointer data) {
    cui_sdl3_linux_preferences *observer = data;
    observer->subscriptions--;
}
static void clear_owner(cui_sdl3_linux_preferences *observer) {
    if (observer->settings_subscription) {
        g_dbus_connection_signal_unsubscribe(observer->connection, observer->settings_subscription);
        observer->settings_subscription = 0;
    }
    g_clear_pointer(&observer->owner, g_free);
}
static void read_settings(cui_sdl3_linux_preferences *observer) {
    /* This bounded, cancellable read runs only on the observer thread.
     * Notifications arriving during the read dispatch after this callback. */
    const char *namespaces[] = {appearance, NULL};
    GVariant *reply = g_dbus_connection_call_sync(
        observer->connection, observer->owner, path, interface, "ReadAll",
        g_variant_new("(^as)", namespaces), G_VARIANT_TYPE("(a{sa{sv}})"), G_DBUS_CALL_FLAGS_NONE,
        3000, observer->cancel, NULL);
    if (!reply)
        return;
    GVariant *settings = g_variant_get_child_value(reply, 0);
    GVariant *preferences = g_variant_lookup_value(settings, appearance, G_VARIANT_TYPE_VARDICT);
    cui_platform_accessibility_preferences_v1 candidate = {0};
    if (preferences) {
        GVariantIter it;
        const char *key;
        GVariant *value;
        g_variant_iter_init(&it, preferences);
        while (g_variant_iter_next(&it, "{&sv}", &key, &value)) {
            apply_setting(&candidate, key, value);
            g_variant_unref(value);
        }
        g_variant_unref(preferences);
    }
    g_variant_unref(settings);
    g_variant_unref(reply);
    publish(observer, candidate);
}
static void refresh_owner(cui_sdl3_linux_preferences *observer) {
    if (g_cancellable_is_cancelled(observer->cancel))
        return;
    GVariant *reply = g_dbus_connection_call_sync(
        observer->connection, dbus, dbus_path, dbus, "GetNameOwner", g_variant_new("(s)", service),
        G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NONE, 1000, observer->cancel, NULL);
    const char *owner = NULL;
    if (reply)
        g_variant_get(reply, "(&s)", &owner);
    if (g_strcmp0(observer->owner, owner) != 0) {
        clear_owner(observer);
        publish(observer, (cui_platform_accessibility_preferences_v1){0});
        if (owner) {
            observer->owner = g_strdup(owner);
            observer->settings_subscription = g_dbus_connection_signal_subscribe(
                observer->connection, owner, interface, "SettingChanged", path, appearance,
                G_DBUS_SIGNAL_FLAGS_NONE, setting_changed, observer, subscription_finished);
            observer->subscriptions++;
            read_settings(observer);
        }
    }
    g_clear_pointer(&reply, g_variant_unref);
}
static void owner_changed(GDBusConnection *connection, const gchar *sender, const gchar *object,
                          const gchar *iface, const gchar *signal, GVariant *parameters,
                          gpointer data) {
    (void)connection;
    (void)sender;
    (void)object;
    (void)iface;
    (void)signal;
    (void)parameters;
    /* Use the current owner even if several changes queued during the initial read. */
    refresh_owner(data);
}
static void bus_closed(GDBusConnection *connection, gboolean vanished, GError *error,
                       gpointer data) {
    (void)connection;
    (void)vanished;
    (void)error;
    cui_sdl3_linux_preferences *observer = data;
    clear_owner(observer);
    publish(observer, (cui_platform_accessibility_preferences_v1){0});
}
static gpointer observe(gpointer data) {
    cui_sdl3_linux_preferences *observer = data;
    g_main_context_push_thread_default(observer->context);
    char *address = g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SESSION, observer->cancel, NULL);
    if (address) {
        observer->connection = g_dbus_connection_new_for_address_sync(
            address,
            G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION,
            NULL, observer->cancel, NULL);
        g_free(address);
    }
    guint watcher = 0;
    gulong closed = 0;
    if (observer->connection) {
        closed = g_signal_connect(observer->connection, "closed", G_CALLBACK(bus_closed), observer);
        watcher = g_dbus_connection_signal_subscribe(
            observer->connection, dbus, dbus, "NameOwnerChanged", dbus_path, service,
            G_DBUS_SIGNAL_FLAGS_NONE, owner_changed, observer, subscription_finished);
        observer->subscriptions++;
        refresh_owner(observer);
        if (!observer->owner) {
            GVariant *reply = g_dbus_connection_call_sync(
                observer->connection, dbus, dbus_path, dbus, "StartServiceByName",
                g_variant_new("(su)", service, 0u), G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE,
                3000, observer->cancel, NULL);
            g_clear_pointer(&reply, g_variant_unref);
        }
    }
    g_main_loop_run(observer->loop);
    if (watcher) {
        g_signal_handler_disconnect(observer->connection, closed);
        g_dbus_connection_signal_unsubscribe(observer->connection, watcher);
        clear_owner(observer);
        /* GIO can still have callbacks queued on this private context after unsubscribe. */
        while (observer->subscriptions)
            (void)g_main_context_iteration(observer->context, TRUE);
        g_clear_object(&observer->connection);
    }
    g_main_context_pop_thread_default(observer->context);
    return NULL;
}
static gboolean stop(gpointer data) {
    g_main_loop_quit(data);
    return G_SOURCE_REMOVE;
}
cui_sdl3_linux_preferences *cui_sdl3_linux_preferences_open(uint32_t wake_event) {
    cui_sdl3_linux_preferences *observer = g_try_new0(cui_sdl3_linux_preferences, 1);
    if (!observer)
        return NULL;
    observer->wake_event = wake_event;
    observer->observed.revision = 1;
    g_mutex_init(&observer->mutex);
    observer->context = g_main_context_new();
    observer->loop = g_main_loop_new(observer->context, FALSE);
    observer->cancel = g_cancellable_new();
    observer->thread = g_thread_try_new("cui-preferences", observe, observer, NULL);
    if (!observer->thread) {
        cui_sdl3_linux_preferences_close(observer);
        return NULL;
    }
    return observer;
}
void cui_sdl3_linux_preferences_close(cui_sdl3_linux_preferences *observer) {
    if (!observer)
        return;
    if (observer->thread) {
        g_cancellable_cancel(observer->cancel);
        g_main_context_invoke(observer->context, stop, observer->loop);
        g_thread_join(observer->thread);
    }
    g_object_unref(observer->cancel);
    g_main_loop_unref(observer->loop);
    g_main_context_unref(observer->context);
    g_mutex_clear(&observer->mutex);
    g_free(observer);
}
