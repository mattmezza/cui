/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCROLL_INTERNAL_H
#define CUI_SCROLL_INTERNAL_H
#include "cui/cui_scroll.h"

/* Call after resolving the scrollbar style against the theme. */
static inline bool cui_scroll_overlay_enabled(cui_scroll_options options) {
    return !options.hide_scrollbars && options.scrollbar_style &&
           (options.scrollbar_style->visibility == CUI_SCROLLBAR_VISIBLE ||
            options.scrollbar_style->visibility == CUI_SCROLLBAR_AUTO_HIDE);
}
#endif
