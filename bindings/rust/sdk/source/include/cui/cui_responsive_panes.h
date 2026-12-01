/* SPDX-License-Identifier: MIT */
#ifndef CUI_RESPONSIVE_PANES_H
#define CUI_RESPONSIVE_PANES_H
#include "cui/cui.h"
#include "cui/cui_responsive.h"
#ifdef __cplusplus
extern "C" {
#endif

#define CUI_RESPONSIVE_MAX_PANES 32u
typedef struct {
    cui_id id;
    cui_responsive_column width;
    void (*render)(cui_context *, float allocated_width, void *);
    void *user;
} cui_responsive_pane;

/* Use the current available width in logical units. Panes form a row when
 * their minima and gap fit, or stack as full-width columns. Each callback
 * runs once in order and balances its own scopes. IDs are nonzero and unique
 * in the frame. Descriptors and userdata are borrowed for this call. */
static inline bool cui_responsive_panes(cui_context *ui, cui_id id, float width, uint16_t gap,
                                        const cui_responsive_pane *panes, size_t count) {
    if (!cui_frame_is_submitting(ui) || cui_last_error(ui) != CUI_OK || !isfinite(width) ||
        width <= 0 || !id || !panes || !count || count > CUI_RESPONSIVE_MAX_PANES)
        return false;
    cui_responsive_column columns[CUI_RESPONSIVE_MAX_PANES];
    float widths[CUI_RESPONSIVE_MAX_PANES];
    for (size_t i = 0; i < count; ++i) {
        const cui_responsive_pane *pane = &panes[i];
        if (!pane->id || pane->id == id || !pane->render || !isfinite(pane->width.minimum) ||
            !isfinite(pane->width.grow) || pane->width.minimum < 0 || pane->width.grow < 0)
            return false;
        for (size_t j = 0; j < i; ++j)
            if (panes[j].id == pane->id)
                return false;
        columns[i] = pane->width;
    }
    const bool row = cui_responsive_columns(cui_responsive_query(width, NULL), columns, count,
                                            (float)gap, widths);
#ifdef __cplusplus
    const cui_box empty = {};
#else
    const cui_box empty = {0};
#endif
    cui_box group = empty;
    group.width = width;
    group.fixed_width = true;
    group.row = row;
    group.gap = gap;
    cui_begin_box(ui, id, group);
    for (size_t i = 0; i < count && cui_last_error(ui) == CUI_OK; ++i) {
        cui_box pane = empty;
        pane.width = row ? widths[i] : width;
        pane.fixed_width = true;
        cui_begin_box(ui, panes[i].id, pane);
        if (cui_last_error(ui) == CUI_OK)
            panes[i].render(ui, pane.width, panes[i].user);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    return cui_last_error(ui) == CUI_OK;
}

#ifdef __cplusplus
}
#endif
#endif
