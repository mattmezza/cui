/* SPDX-License-Identifier: MIT */
#ifndef CUI_CHROME_LAYOUT_INTERNAL_H
#define CUI_CHROME_LAYOUT_INTERNAL_H
#include "cui/cui_chrome.h"

#define CUI_TITLE_BAR_DEFAULT_HEIGHT 34.0f
#define CUI_STATUS_BAR_FIT_REGION_LIMIT 64

typedef struct {
    float width, height, inset, gap;
    float region_widths[3];
    float label_widths[3][CUI_STATUS_BAR_FIT_REGION_LIMIT];
} cui_status_bar_fit;

/* A definite-width allocation for built-in labels. The same widths feed the
 * wrap measurement and the submitted bar. Custom render callbacks are excluded. */
bool cui_status_bar_fit_labels(cui_context *, const cui_theme *, const cui_chrome_region[3],
                               cui_text_defaults_v2, float width, bool measure_height,
                               cui_status_bar_fit *);
bool cui_status_bar_draw_fit(cui_context *, cui_id, const cui_theme *, const cui_chrome_region[3],
                             cui_str name, const cui_status_bar_fit *);
#endif
