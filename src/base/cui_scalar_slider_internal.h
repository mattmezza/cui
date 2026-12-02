/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCALAR_SLIDER_INTERNAL_H
#define CUI_SCALAR_SLIDER_INTERNAL_H
#include "cui/cui.h"

/* Interaction stays on the semantic owner. Pointer values can use a separate
 * track's previously painted bounds. */
bool cui_base_scalar_slider(cui_context *, cui_id, cui_id track, cui_str, float *,
                            float minimum, float maximum, float step, bool disabled);
#endif
