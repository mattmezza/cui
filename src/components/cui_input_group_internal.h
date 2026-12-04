/* SPDX-License-Identifier: MIT */
#ifndef CUI_INPUT_GROUP_INTERNAL_H
#define CUI_INPUT_GROUP_INTERNAL_H
#include "cui/cui_form_events.h"

/* Measure a single-line group with zero, one or two occupied block rows. */
bool cui_input_group_preferred_height(cui_context *, const cui_theme *, cui_input_group_options,
                                      cui_text_defaults_v2, unsigned block_rows, float *);

/* Fit inferred addons into an assigned width even with inherited metrics.
 * The bridge supplies the same optional observer as the regular editor. */
cui_input_group_result
cui_input_group_bounded_internal(cui_context *, cui_id group, cui_id input, const cui_theme *,
                                 cui_edit *, cui_input_group_state *, const cui_input_group_addon *,
                                 size_t, cui_input_group_options, cui_component_text_handler);

#endif
