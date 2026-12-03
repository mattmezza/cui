/* SPDX-License-Identifier: MIT */
#ifndef CUI_DIALOG_INTERNAL_H
#define CUI_DIALOG_INTERNAL_H
#include "cui/cui_surface.h"
typedef enum {
    CUI_DIALOG_CLOSE_CAUSE_NONE,
    CUI_DIALOG_CLOSE_CAUSE_CONFIRM,
    CUI_DIALOG_CLOSE_CAUSE_CANCEL,
    CUI_DIALOG_CLOSE_CAUSE_ICON,
    CUI_DIALOG_CLOSE_CAUSE_ESCAPE,
    CUI_DIALOG_CLOSE_CAUSE_OUTSIDE_PRESS,
    CUI_DIALOG_CLOSE_CAUSE_REQUEST,
    CUI_DIALOG_CLOSE_CAUSE_FOOTER
} cui_dialog_close_cause;

/* An optional stack-local output for a single retained submission. Event
 * identity is relative to the frame that completed the close. */
typedef struct cui_dialog_close_evidence {
    cui_dialog_close_cause cause;
    cui_surface_result result;
    cui_event_type event_type;
    size_t event_index;
    bool has_event;
} cui_dialog_close_evidence;

/* Borrowed only during surface submission. */
typedef struct cui_dialog_close_observer {
    cui_dialog_close_evidence *completed;
    bool (*decide)(void *, const cui_dialog_close_evidence *);
    void *user;
} cui_dialog_close_observer;

typedef struct {
    cui_popover_control_v1 policy;
    cui_popover_control_result_v1 result;
} cui_popover_control_submission;

void cui_base_popover_sync_open(cui_context *, cui_surface_state *, cui_popover_control_v1);
void cui_surface_close_observed(cui_context *, cui_surface_state *, cui_surface_result,
                                cui_dialog_close_evidence *, const cui_dialog_close_evidence *);
/* The caller takes the detached observer and retires the outgoing input. */
cui_surface_result cui_sheet_finish_replacement(cui_context *, cui_surface_state *);
bool cui_dialog_surface_update(cui_context *, cui_surface_state *, cui_surface_options,
                               const cui_dialog_close_observer *);
bool cui_base_surface_begin_routed(cui_context *, cui_surface_state *, cui_str, cui_str,
                                   cui_surface_options, cui_popover_outside_focus,
                                   const cui_dialog_close_observer *,
                                   cui_popover_control_submission *, cui_sheet_input_v1,
                                   bool custom_header, bool managed_resize);
void cui_base_sheet_submit_managed_resize(cui_context *, const cui_surface_state *,
                                          cui_surface_options);
bool cui_surface_begin_observed(cui_context *, const cui_theme *, cui_surface_state *, cui_str,
                                cui_str, cui_surface_options, cui_dialog_close_evidence *);
bool cui_sheet_begin_observed(cui_context *, const cui_theme *, cui_surface_state *, cui_str,
                              cui_str, cui_surface_options, cui_sheet_composition_v2,
                              const cui_dialog_close_observer *);
void cui_alert_dialog_observed(cui_context *, const cui_theme *, cui_surface_state *, cui_str,
                               cui_str, cui_str, cui_str, cui_surface_options,
                               cui_dialog_close_evidence *);
#endif
