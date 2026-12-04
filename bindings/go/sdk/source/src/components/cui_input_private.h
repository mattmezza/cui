/* SPDX-License-Identifier: MIT */
#ifndef CUI_INPUT_PRIVATE_H
#define CUI_INPUT_PRIVATE_H
#include "cui/cui_components.h"
typedef struct {
    cui_input_metrics metrics;
    cui_text_style style;
    cui_color foreground;
} cui_input_presentation;

/* A composite query can run its own reducer while sharing Input's interactive
 * text geometry and the caret affinity used by its painter. */
typedef struct {
    cui_id id;
    cui_edit *edit;
    cui_input_hit_geometry measured;
    cui_text_style style;
} cui_input_query_hit;
size_t cui_input_private_query_hit_test(void *, cui_str, float x, float y);

void cui_input_private_apply_typography(cui_context *, cui_input_options, cui_text_defaults_v2,
                                        cui_input_presentation *);
void cui_input_private_paint(cui_context *, cui_id, const cui_theme *, cui_edit *,
                             cui_input_state *, cui_input_options, const cui_input_presentation *);

struct cui_input_list_query_edits;
cui_input_result cui_input_list_query(cui_context *, cui_id, const cui_theme *, cui_str, cui_edit *,
                                      cui_input_state *, cui_input_options,
                                      const cui_input_presentation *,
                                      struct cui_input_list_query_edits *);
/* Prepare and reduce once, never paint. Actual behavior owner remains observable
 * during callbacks; local hit scratch does not escape the synchronous call. */
cui_input_event_result cui_input_private_reduce(cui_context *, cui_id, const cui_theme *, cui_str,
                                                cui_edit *, cui_input_state *,
                                                cui_input_behavior_state *, cui_input_options *,
                                                const cui_base_input_options *, cui_rect viewport,
                                                bool synthetic_hit, cui_component_text_handler,
                                                const cui_input_presentation *);
cui_input_event_result cui_input_private_reduce_until(cui_context *, cui_id, const cui_theme *,
                                                      cui_str, cui_edit *, cui_input_state *,
                                                      cui_input_options *,
                                                      cui_component_text_handler, const size_t *);
#endif
