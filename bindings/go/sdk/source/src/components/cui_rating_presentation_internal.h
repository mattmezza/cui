/* SPDX-License-Identifier: MIT */
#ifndef CUI_RATING_PRESENTATION_INTERNAL_H
#define CUI_RATING_PRESENTATION_INTERNAL_H
#include "cui/cui_numeric.h"

/* Apply named geometry to the stock Rating without selecting custom paint. */
bool cui_rating_sized_internal(cui_context *, cui_id, const cui_theme *, cui_str, float *,
                               cui_rating_options, cui_design_size);
#endif
