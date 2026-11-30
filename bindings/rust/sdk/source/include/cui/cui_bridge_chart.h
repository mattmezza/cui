/* SPDX-License-Identifier: MIT */
#ifndef CUI_BRIDGE_CHART_H
#define CUI_BRIDGE_CHART_H
#include "cui_bridge.h"
#include "cui_chart.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t struct_size, schema_version;
    cui_chart_tooltip_build_fn build;
    void *user;
    const cui_chart_tooltip_style *style;
} cui_bridge_chart_tooltip_v1;

/* Configure a Chart's pointer tooltip on the app owner thread between steps.
 * Set struct_size to sizeof the descriptor and schema_version to 1. Style is
 * copied. NULL or an empty descriptor clears the configuration. Style alone
 * uses stock content and requires NULL user. Errors preserve the previous
 * configuration.
 *
 * Applies to a versioned Chart model. A legacy scalar model leaves the
 * registration dormant. The callback and user remain borrowed until
 * replacement, clearing, node removal or app destruction.
 *
 * The callback runs during current-frame paint when the tooltip is visible.
 * Its info and builder are callback-local. Use the copying helpers below.
 * Do not call app operations or compose CUI from the callback. Destroying
 * this app during the callback has no effect. False or a failed builder
 * operation fails the step. This callback emits no interaction record. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_set_tooltip_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_chart_tooltip_v1 *);

/* The same copying operations as the immediate Chart builder, exported by the
 * bridge library. Limits are 32 rows, 4096 bytes total and 1024 per string. */
CUI_BRIDGE_API bool cui_bridge_chart_tooltip_set_title_v1(cui_chart_tooltip_builder *, cui_str);
CUI_BRIDGE_API bool cui_bridge_chart_tooltip_add_row_v1(cui_chart_tooltip_builder *,
                                                        const cui_chart_tooltip_row *);

#ifdef __cplusplus
}
#endif
#endif
