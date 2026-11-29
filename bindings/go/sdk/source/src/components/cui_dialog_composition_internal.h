/* SPDX-License-Identifier: MIT */
#ifndef CUI_DIALOG_COMPOSITION_INTERNAL_H
#define CUI_DIALOG_COMPOSITION_INTERNAL_H
#include "cui/cui_dialog_composition_styled.h"

struct cui_dialog_close_observer;
cui_dialog_submit_result cui_dialog_compose_observed(cui_context *, const cui_theme *,
                                                     cui_dialog_layout_v1 *, cui_surface_options,
                                                     const cui_dialog_sizing_v1 *,
                                                     const cui_dialog_composition_v1 *,
                                                     const struct cui_dialog_close_observer *);
/* Renders a built-in part with callback-free defaults. */
bool cui_dialog_builtin_action(cui_context *, const cui_dialog_frame *, const cui_theme *, cui_id,
                               cui_str, cui_dialog_action_kind, cui_button_options);
#endif
