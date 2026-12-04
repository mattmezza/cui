/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXT_VIEW_PRIVATE_H
#define CUI_TEXT_VIEW_PRIVATE_H
#include "cui/cui_text_view.h"

/* Retained, vertically scrolling document in a definite Column. The estimated
 * height drives input. Paint covers the possible visible rows through the
 * supplied viewport limit. This path uses wrapped tables and no action slots. */
bool cui_text_view_private_flow_y(cui_context *, cui_id, const cui_theme *, cui_text_view_state *,
                                  cui_text_view_options, uint32_t code_family,
                                  cui_text_view_scroll_anchor_v1 *, float height_limit);
#endif
