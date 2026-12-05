/* SPDX-License-Identifier: MIT */
#ifndef CUI_DOCK_CLOSE_INTERNAL_H
#define CUI_DOCK_CLOSE_INTERNAL_H
#include "cui/cui_component_events.h"
#include "cui/cui_dock.h"

typedef enum {
    CUI_DOCK_CLOSE_ICON_INTERNAL = 1,
    CUI_DOCK_CLOSE_SHORTCUT_INTERNAL,
    CUI_DOCK_CLOSE_MENU_INTERNAL
} cui_dock_close_cause_internal;

typedef struct {
    uint64_t panel;
    cui_component_event_metadata event;
    cui_dock_close_cause_internal cause;
    unsigned modifiers;
    cui_pointer_type pointer_type;
    bool has_pointer_type;
} cui_dock_close_request_internal;

enum { CUI_DOCK_PANEL_MENU_INTERNAL = 1u << 0, CUI_DOCK_PANEL_HIDE_TAB_CLOSE_INTERNAL = 1u << 1 };
typedef struct {
    void (*callback)(void *, const cui_dock_close_request_internal *);
    void *user;
    unsigned (*panel_controls)(const cui_dock_panel *);
    void (*prepare_toolbar)(const cui_dock_panel *, cui_id group, cui_size extent,
                            unsigned built_in_count);
} cui_dock_close_handler_internal;

/* An allocated height can flow through tab groups and horizontal splits.
 * A vertical split still needs its axis extent during submission. */
bool cui_dock_view_can_fit_height_internal(const cui_dock *, const cui_dock_view *);
void cui_dock_view_cancel_input_internal(cui_context *, cui_dock_view *);
typedef void (*cui_dock_omit_region_internal)(void *user, uint64_t panel, bool toolbar);
void cui_dock_view_finish_fit_internal(cui_context *, cui_dock_view *,
                                       cui_dock_omit_region_internal, void *user);

/* Called once for the winning admissible single-close intent instead of
 * removing that panel. The borrowed handler runs during view submission. */
cui_dock_view_result cui_dock_view_render_close_internal(cui_context *, cui_id, const cui_theme *,
                                                         cui_dock *, cui_dock_view *,
                                                         const cui_dock_panel *, size_t,
                                                         cui_dock_view_options, bool fit_height,
                                                         cui_dock_close_handler_internal);

#endif
