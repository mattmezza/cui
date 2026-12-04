/* SPDX-License-Identifier: MIT */
#ifndef CUI_DESCRIPTION_LAYOUT_INTERNAL_H
#define CUI_DESCRIPTION_LAYOUT_INTERNAL_H
#include "cui/cui_description.h"

/* Measure built-in text at a definite width without submitting content. */
bool cui_description_measure_height(cui_context *, const cui_theme *, const cui_description_item *,
                                    size_t count, cui_description_options, cui_text_defaults_v2,
                                    float *height);
#endif
