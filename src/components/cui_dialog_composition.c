/* SPDX-License-Identifier: MIT */
#include "../base/cui_dialog_composition_private.h"
#include "../base/cui_dialog_internal.h"
#include "cui_dialog_composition_internal.h"
#include <math.h>
typedef struct {
    cui_dialog_close_evidence evidence;
    size_t activations;
} cui_dialog_builtin_evidence;

static void cui_dialog_capture_button(void *user, const cui_button_click_event *event) {
    cui_dialog_builtin_evidence *capture = user;
    capture->evidence.has_event = ++capture->activations == 1 && event->has_evidence;
    if (capture->evidence.has_event) {
        capture->evidence.event_type = event->evidence.event_type;
        capture->evidence.event_index = event->evidence.event_index;
    }
}

static bool cui_dialog_styled_action(cui_context *ui, const cui_dialog_frame *f, const cui_theme *t,
                                     cui_id id, cui_str name, cui_dialog_action_kind kind,
                                     cui_button_options o, cui_button_focus_mode focus_mode,
                                     const cui_button_surface_styles *styles,
                                     cui_button_surface_status *status,
                                     cui_dialog_close_cause cause) {
    if (!ui || !f || !f->active || f->ui != ui || !t || !id || (unsigned)kind > CUI_DIALOG_CLOSE ||
        !cui_frame_is_submitting(ui)) {
        if (ui)
            cui_report_diagnostic(ui, &(cui_diagnostic){.error = CUI_ERROR_INVALID_ACTION});
        if (status)
            *status = (cui_button_surface_status){0};
        return false;
    }
    o.disabled |= !f->layout->surface->overlay.open;
    cui_dialog_builtin_evidence capture = {.evidence.cause = cause};
    bool observe = f->close_evidence && cause != CUI_DIALOG_CLOSE_CAUSE_NONE;
    if (observe) {
        o.on_click_event = cui_dialog_capture_button;
        o.action_user = &capture;
    }
    bool activated =
        styles ? cui_button_surface_focus_ex(ui, id, t, name, o, *styles, focus_mode, status)
               : cui_button_focus_ex(ui, id, t, name, o, focus_mode);
    if (activated)
        (void)cui_dialog_action_reduce(ui, f, kind, observe ? &capture.evidence : NULL);
    return activated;
}
bool cui_dialog_action_focus_v1(cui_context *ui, const cui_dialog_frame *f, const cui_theme *t,
                                cui_id id, cui_str name, cui_dialog_action_kind kind,
                                cui_button_options o, cui_button_focus_mode focus_mode) {
    return cui_dialog_styled_action(ui, f, t, id, name, kind, o, focus_mode, NULL, NULL,
                                    CUI_DIALOG_CLOSE_CAUSE_NONE);
}
bool cui_dialog_action_surface_v1(cui_context *ui, const cui_dialog_frame *f, const cui_theme *t,
                                  cui_id id, cui_str name, cui_dialog_action_kind kind,
                                  cui_button_options o, cui_button_surface_styles styles,
                                  cui_button_focus_mode focus_mode,
                                  cui_button_surface_status *status) {
    return cui_dialog_styled_action(ui, f, t, id, name, kind, o, focus_mode, &styles, status,
                                    CUI_DIALOG_CLOSE_CAUSE_NONE);
}
bool cui_dialog_builtin_action(cui_context *ui, const cui_dialog_frame *f, const cui_theme *t,
                               cui_id id, cui_str name, cui_dialog_action_kind kind,
                               cui_button_options o) {
    cui_dialog_close_cause cause = kind == CUI_DIALOG_CONFIRM  ? CUI_DIALOG_CLOSE_CAUSE_CONFIRM
                                   : kind == CUI_DIALOG_CANCEL ? CUI_DIALOG_CLOSE_CAUSE_CANCEL
                                                               : CUI_DIALOG_CLOSE_CAUSE_ICON;
    return cui_dialog_styled_action(ui, f, t, id, name, kind, o, CUI_BUTTON_FOCUS_LEGACY, NULL,
                                    NULL, cause);
}
bool cui_dialog_action_v1(cui_context *ui, const cui_dialog_frame *f, const cui_theme *t, cui_id id,
                          cui_str name, cui_dialog_action_kind kind, cui_button_options o) {
    return cui_dialog_action_focus_v1(ui, f, t, id, name, kind, o, CUI_BUTTON_FOCUS_LEGACY);
}
static void cui_dialog_styled_close(cui_context *ui, const cui_dialog_frame *f, const void *user) {
    const cui_theme *t = user;
    (void)cui_dialog_builtin_action(ui, f, t,
                                    cui_surface_part_id(f->layout->surface->overlay.id, 1),
                                    cui_string("Close"), CUI_DIALOG_CLOSE,
                                    (cui_button_options){.variant = CUI_BUTTON_GHOST,
                                                         .size = CUI_CONTROL_SMALL,
                                                         .width = 24,
                                                         .height = 24,
                                                         .icon = {"close", 5},
                                                         .icon_only = true});
}
cui_dialog_submit_result cui_dialog_compose_v1(cui_context *ui, const cui_theme *t,
                                               cui_dialog_layout_v1 *l, cui_surface_options o,
                                               const cui_dialog_sizing_v1 *z,
                                               const cui_dialog_composition_v1 *c) {
    return cui_dialog_compose_observed(ui, t, l, o, z, c, NULL);
}
cui_dialog_submit_result cui_dialog_compose_observed(cui_context *ui, const cui_theme *t,
                                                     cui_dialog_layout_v1 *l, cui_surface_options o,
                                                     const cui_dialog_sizing_v1 *z,
                                                     const cui_dialog_composition_v1 *c,
                                                     cui_dialog_close_evidence *out) {
    if (!t || !isfinite(t->font_size) || t->font_size <= 0 || !cui_dialog_composition_valid_v1(c)) {
        if (ui)
            cui_report_diagnostic(ui, &(cui_diagnostic){.error = CUI_ERROR_INVALID_ACTION});
        return (cui_dialog_submit_result){0};
    }
    cui_dialog_resolved r;
    if (!cui_dialog_resolve(t, c->refinement, &r))
        return (cui_dialog_submit_result){0};
    return cui_dialog_compose_resolved(ui, l, o, z, c, &r, cui_dialog_styled_close, t, out);
}
