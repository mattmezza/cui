/* SPDX-License-Identifier: MIT */
#ifndef CUI_STATUS_INTERNAL_H
#define CUI_STATUS_INTERNAL_H
#include "cui/cui_button_styles.h"
#include "cui/cui_content.h"
#include "cui/cui_status.h"

/* Measure the standalone label, without submitting any boxes or text. */
bool cui_badge_measure_label(cui_context *, const cui_theme *, cui_str, cui_design_size,
                             cui_text_defaults_v2, float available, float *preferred,
                             float *height);
bool cui_tag_measure_label(cui_context *, const cui_theme *, cui_str, cui_tag_options,
                           cui_text_defaults_v2, float available, float *preferred, float *height);
/* Standalone built-in status captions used by the retained layout planner. */
bool cui_marker_measure_caption(cui_context *, const cui_theme *, cui_str, cui_text_defaults_v2,
                                float *width, float *height);
bool cui_shimmer_measure_caption(cui_context *, const cui_theme *, cui_str, cui_text_defaults_v2,
                                 float *width, float *height);
bool cui_progress_track_height(const cui_theme *, cui_progress_options, float *height);

/* Components can use Marker shimmer with a pre-fitted styled line. */
bool cui_marker_styled(cui_context *, cui_id, const cui_theme *, cui_marker_state *,
                       const cui_marker_child *, size_t, cui_marker_options, float line_height,
                       const cui_text_style *);
/* Internal retained slots. The matching descriptor user fields mark active
 * slots. The renderer supplies their width, clip and inherited opacity. */
typedef void (*cui_notification_retained_slot_fn)(void *user, float width);
typedef struct {
    cui_box_shadow layers[CUI_BOX_SHADOW_MAX];
    size_t count;
    cui_corner_radii radii;
} cui_notification_card_shadows;
typedef struct {
    bool custom_fill, custom_border_color, custom_border_width, custom_corners;
    cui_color fill, border;
    float border_width;
    cui_corner_radii corners;
} cui_notification_card_style;
typedef struct {
    bool custom_fill[3], custom_icon_color, custom_focus_color, custom_cursor, custom_corners;
    cui_color fill[3], icon_color, focus_color;
    cui_cursor cursor;
    cui_button_focus_mode focus_mode;
    cui_corner_radii corners;
    cui_str icon;
} cui_notification_close_style;
typedef struct {
    cui_notification_retained_slot_fn body, action;
    cui_notification_activation_fn activation;
    cui_notification_close_fn closed;
    cui_text_defaults_v2 (*card_text_defaults)(const void *user);
    bool (*card_style)(const void *user, cui_notification_card_style *);
    bool (*close_style)(const void *user, cui_notification_close_style *);
    /* False selects the default. True with count zero suppresses it. */
    bool (*card_shadows)(const void *user, cui_notification_card_shadows *);
} cui_notification_retained_hooks;
bool cui_notifications_retained(cui_context *, cui_id, const cui_theme *, cui_notification_state *,
                                cui_rect, double, bool responsive, cui_notification_retained_hooks,
                                cui_notification_advance *);
#endif
