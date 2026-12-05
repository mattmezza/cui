/* SPDX-License-Identifier: MIT */
#ifndef CUI_RESIZABLE_LAYOUT_INTERNAL_H
#define CUI_RESIZABLE_LAYOUT_INTERNAL_H
#include "cui/cui_resizable.h"

/* Keep the submitted percent height. The numeric extent is the seed for
 * immediate resize input, until the containing Dock resolves the painted slots.
 * Reports changes accepted by the input reducer, excluding size reconciliation. */
cui_resizable_error cui_resizable_fit_axis_y_internal(cui_context *, cui_id, const cui_theme *,
                                                      cui_resizable_state *,
                                                      const cui_resizable_panel *, size_t,
                                                      cui_resizable_options, bool *changed);
#endif
