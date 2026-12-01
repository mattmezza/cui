/* SPDX-License-Identifier: MIT */
/* For source-inclusion bridge tests with a simulated host and no SDL window. */
#ifndef CUI_BRIDGE_WINDOW_SERVICES_UNAVAILABLE_H
#define CUI_BRIDGE_WINDOW_SERVICES_UNAVAILABLE_H

cui_bridge_status cui_bridge_native_set_window_visible(cui_bridge_app *app, uint32_t visible) {
    (void)app;
    (void)visible;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

cui_bridge_status cui_bridge_native_get_window_visible(cui_bridge_app *app, uint32_t *visible) {
    (void)app;
    (void)visible;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

cui_bridge_status cui_bridge_native_set_window_close_guard(cui_bridge_app *app, bool enabled) {
    (void)app;
    (void)enabled;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

cui_bridge_status
cui_bridge_native_get_window_close_request(cui_bridge_app *app,
                                           cui_bridge_window_close_request_v1 *out) {
    (void)app;
    (void)out;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

cui_bridge_status cui_bridge_native_resolve_window_close_request(cui_bridge_app *app,
                                                                 uint64_t request_id, bool allow) {
    (void)app;
    (void)request_id;
    (void)allow;
    return CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
#endif
