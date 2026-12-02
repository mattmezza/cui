/* SPDX-License-Identifier: MIT */
#ifndef CUI_CONTROL_WIDTH_INTERNAL_H
#define CUI_CONTROL_WIDTH_INTERNAL_H
#include "cui/cui_theme.h"

/* Width of a built-in label and its control geometry without submitting input. */
bool cui_check_label_preferred_width(cui_context *, const cui_theme *, cui_str, cui_design_size,
                                     cui_text_defaults_v2, float *);
bool cui_switch_label_preferred_width(cui_context *, const cui_theme *, cui_str, cui_design_size,
                                      cui_text_defaults_v2, float *);
bool cui_toggle_label_preferred_width(cui_context *, const cui_theme *, cui_str, cui_design_size,
                                      cui_text_defaults_v2, float *);
#endif
