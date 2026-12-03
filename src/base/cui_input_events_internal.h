/* SPDX-License-Identifier: MIT */
#ifndef CUI_INPUT_EVENTS_INTERNAL_H
#define CUI_INPUT_EVENTS_INTERNAL_H
#include "cui/cui_text_input_events.h"

/* On an accepted cut/paste, replace the queued clipboard request with a
 * range edit. Paste may allocate storage, freed after applying the event. */
cui_edit_result cui_base_prepare_accessibility_clipboard(cui_edit *, const cui_platform *,
                                                         cui_event *, char **storage);

/* Limit text reduction to the queue prefix before a sibling's activation.
 * The internal text observer may shorten the prefix after a terminal submit.
 * This does not consume skipped input or change the public Input default. */
cui_input_event_result cui_base_input_events_until(cui_context *, cui_id, cui_str, cui_edit *,
                                                   cui_input_behavior_state *,
                                                   cui_base_input_options,
                                                   cui_component_text_handler,
                                                   const size_t *end_index);

/* Styled fields reuse the legacy hit geometry with an effective font. */
size_t cui_base_input_hit_test_styled(cui_input_hit_geometry *, cui_str, float x, float y,
                                      cui_text_style);
size_t cui_base_input_measured_hit_test_styled(cui_input_hit_geometry *, cui_str, float x,
                                               cui_text_style);
#endif
