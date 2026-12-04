/* SPDX-License-Identifier: MIT */
#ifndef CUI_TIME_FIELD_PRESENTATION_INTERNAL_H
#define CUI_TIME_FIELD_PRESENTATION_INTERNAL_H
#include "cui/cui_time_field_v1.h"

bool cui_time_field_preferred_width(cui_context *, const cui_theme *,
                                    const cui_time_field_options_v1 *, cui_text_defaults_v2,
                                    float *);
bool cui_time_field_preferred_height(cui_context *, const cui_theme *, cui_time,
                                     const cui_time_field_options_v1 *, cui_text_defaults_v2,
                                     float *);
#endif
