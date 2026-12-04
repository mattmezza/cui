/* SPDX-License-Identifier: MIT */
#ifndef CUI_RATING_PRESENTATION_INTERNAL_H
#define CUI_RATING_PRESENTATION_INTERNAL_H
#include "cui/cui_numeric.h"

/* Apply named geometry to the stock Rating without selecting custom paint. */
bool cui_rating_sized_internal(cui_context *, cui_id, const cui_theme *, cui_str, float *,
                               cui_rating_options, cui_design_size);
/* Reserve both the mark strip and the optional, always-mounted Clear button. */
bool cui_rating_preferred_width(cui_context *, const cui_theme *, cui_rating_options,
                                cui_design_size, float *);
bool cui_rating_preferred_height(const cui_theme *, cui_rating_options, cui_design_size,
                                 bool presented, float *);
#endif
