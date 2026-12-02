/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCROLL_PRIVATE_H
#define CUI_SCROLL_PRIVATE_H
#include "cui/cui_scroll.h"

/* Vertical-only layout. The supplied width estimates the scrollbar geometry;
 * the viewport and content fill the current horizontal allocation. */
bool cui_scroll_private_begin_vertical_grow(cui_context *, cui_id, const cui_theme *,
                                            cui_scroll_state *, cui_scroll_options);
/* Keep the supplied scroll extent while fitting layout to the submitted children. */
bool cui_scroll_private_begin_virtual(cui_context *, cui_id, const cui_theme *, cui_scroll_state *,
                                      cui_scroll_options);
/* Submit floating placeholders whose geometry is resolved with the viewport. */
void cui_scroll_private_projected_overlay(cui_context *, cui_id owner, cui_id thumb,
                                          const cui_theme *, cui_scroll_options, bool vertical,
                                          float opacity);
#endif
