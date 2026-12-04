/* SPDX-License-Identifier: MIT */
#ifndef CUI_STEPPER_PRESENTATION_INTERNAL_H
#define CUI_STEPPER_PRESENTATION_INTERNAL_H
#include "cui/cui_stepper_presentation.h"

/* Measure definite Fill geometry without submitting navigation or paint. */
bool cui_stepper_presentation_height(cui_context *, const cui_theme *, const cui_step *, size_t,
                                     cui_stepper_visual_options, cui_stepper_presentation_options,
                                     cui_text_defaults_v2, float available, float *);
#endif
