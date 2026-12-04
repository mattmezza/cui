/* SPDX-License-Identifier: MIT */
#ifndef CUI_FORM_LAYOUT_INTERNAL_H
#define CUI_FORM_LAYOUT_INTERNAL_H
#include "cui/cui_form_events.h"

typedef struct {
    float label_width, control_width, inner_gap, field_gap;
} cui_form_field_geometry;

const cui_theme *cui_form_layout_theme(const cui_theme *, cui_form_options *, cui_theme *scaled);
float cui_form_layout_row_gap(cui_form_options);
cui_form_field_geometry cui_form_layout_field(const cui_theme *, cui_form_options, float width,
                                              bool has_label);
bool cui_form_measure_builtin_field(cui_context *, cui_form_options, cui_form_field_geometry,
                                    cui_text_defaults_v2, cui_str label, cui_str description,
                                    float control_height, float *height);
#endif
