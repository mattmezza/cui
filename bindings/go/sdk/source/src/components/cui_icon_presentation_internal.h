/* SPDX-License-Identifier: MIT */
#ifndef CUI_ICON_PRESENTATION_INTERNAL_H
#define CUI_ICON_PRESENTATION_INTERNAL_H
#include "cui/cui_icon.h"

/* Calculate the same dimensions as submission without preparing artwork. */
bool cui_icon_resolve_extent(const cui_theme *, cui_icon_options, float inherited_font_size,
                             cui_size *);
#endif
