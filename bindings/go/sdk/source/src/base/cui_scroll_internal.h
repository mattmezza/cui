/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCROLL_INTERNAL_H
#define CUI_SCROLL_INTERNAL_H
#include "cui/cui_scroll.h"

bool cui_base_scrollable_internal(cui_context *, cui_id, cui_scroll_state *, cui_scroll_options,
                                  bool keyboard);

#define CUI_SCROLL_OVERLAY_STATE UINT64_C(0x30914be927c650a8)

/* Call after resolving the scrollbar style against the theme. */
static inline bool cui_scroll_overlay_enabled(cui_scroll_options options) {
    return !options.hide_scrollbars && options.scrollbar_style &&
           (options.scrollbar_style->visibility == CUI_SCROLLBAR_VISIBLE ||
            options.scrollbar_style->visibility == CUI_SCROLLBAR_AUTO_HIDE);
}
/* Reserve an axis overlay for post-measurement placement. Input uses the
 * previous viewport and range. The reserved semantic is finalized by layout. */
bool cui_base_scrollbar_prepare_projection(cui_context *, cui_id, float *offset,
                                           cui_size previous_viewport, float previous_maximum,
                                           cui_scroll_options, bool vertical, float *opacity);
#endif
