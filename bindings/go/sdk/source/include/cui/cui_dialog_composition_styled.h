/* SPDX-License-Identifier: MIT */
#ifndef CUI_DIALOG_COMPOSITION_STYLED_H
#define CUI_DIALOG_COMPOSITION_STYLED_H
#include "cui_button_styles.h"
#include "cui_dialog_composition.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Standard button options/callbacks run before owner close reduction. */
bool cui_dialog_action_v1(cui_context *, const cui_dialog_frame *, const cui_theme *, cui_id,
                          cui_str, cui_dialog_action_kind, cui_button_options);
/* Same admission and close reduction, with an optional Button focus treatment. */
bool cui_dialog_action_focus_v1(cui_context *, const cui_dialog_frame *, const cui_theme *, cui_id,
                                cui_str, cui_dialog_action_kind, cui_button_options,
                                cui_button_focus_mode);
/* Same admission and close reduction, using the shadow-aware Button paint
 * phases. A rejected paint patch never prevents an accepted Dialog action. */
bool cui_dialog_action_surface_v1(cui_context *, const cui_dialog_frame *, const cui_theme *,
                                  cui_id, cui_str, cui_dialog_action_kind, cui_button_options,
                                  cui_button_surface_styles, cui_button_focus_mode,
                                  cui_button_surface_status *);
/* Same action and close ordering, using the copied Button V2 background
 * phases and ordinary surface paint in frames without V2 backgrounds. */
bool cui_dialog_action_surface_v2(cui_context *, const cui_dialog_frame *, const cui_theme *,
                                  cui_id, cui_str, cui_dialog_action_kind, cui_button_options,
                                  cui_button_surface_v2_options, cui_button_surface_status *);
#ifdef __cplusplus
}
#endif
#endif
