/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXT_VIEW_LAYOUT_INTERNAL_H
#define CUI_TEXT_VIEW_LAYOUT_INTERNAL_H
#include "cui/cui_text_view.h"

/* The styled presenter can route input against existing geometry after preflight
 * and before replacing the caller's glyph workspace. */
cui_text_view_error cui_text_view_validate_layout(const cui_text_view_state *,
                                                  cui_text_view_layout_options,
                                                  cui_text_view_measure_fn);
cui_text_view_error cui_text_view_layout_validated(cui_text_view_state *,
                                                   cui_text_view_layout_options,
                                                   cui_text_view_measure_fn, void *);
#endif
