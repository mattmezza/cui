/* SPDX-License-Identifier: MIT */
#ifndef CUI_CAROUSEL_OBSERVATION_INTERNAL_H
#define CUI_CAROUSEL_OBSERVATION_INTERNAL_H
#include "cui/cui_carousel.h"

typedef struct {
    cui_carousel_selection_handler handler;
    cui_carousel_selection_event event;
} cui_carousel_observation;

bool cui_carousel_select_input(cui_carousel_state *, size_t, const cui_carousel_observation *);
bool cui_carousel_finish_drag_input(cui_carousel_state *, const cui_carousel_observation *);
bool cui_carousel_wheel_input(cui_carousel_state *, float delta, double now,
                              const cui_carousel_observation *);
bool cui_carousel_scroll_input(cui_carousel_state *, float dx, float dy, cui_scroll_phase,
                               double now, bool contact, const cui_carousel_observation *input,
                               const cui_carousel_observation *settle);
bool cui_carousel_tick_input(cui_carousel_state *, double now, bool reduced,
                             const cui_carousel_observation *);

#endif
