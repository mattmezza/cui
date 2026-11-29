/* SPDX-License-Identifier: MIT */
#ifndef CUI_INPUT_EVENTS_INTERNAL_H
#define CUI_INPUT_EVENTS_INTERNAL_H
#include "cui/cui_text_input_events.h"

/* Limit text reduction to the queue prefix before a sibling's activation.
 * The internal text observer may shorten the prefix after a terminal submit.
 * This does not consume skipped input or change the public Input default. */
cui_input_event_result cui_base_input_events_until(cui_context *, cui_id, cui_str, cui_edit *,
                                                   cui_input_behavior_state *,
                                                   cui_base_input_options,
                                                   cui_component_text_handler,
                                                   const size_t *end_index);
#endif
