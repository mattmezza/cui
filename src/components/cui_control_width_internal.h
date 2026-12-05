/* SPDX-License-Identifier: MIT */
#ifndef CUI_CONTROL_WIDTH_INTERNAL_H
#define CUI_CONTROL_WIDTH_INTERNAL_H
#include "cui/cui_components.h"

enum { CUI_SCALAR_SLIDER_DEFAULT_WIDTH = 260, CUI_KBD_LITERAL_PADDING = 4 };

bool cui_scalar_slider_preferred_height(cui_context *, const cui_theme *, cui_str,
                                        cui_scalar_slider_options, float available,
                                        cui_text_defaults_v2, float *);

/* Stock choice geometry without submitting input. Supply an available control
 * width for height, or request only the preferred width. Outputs are optional. */
bool cui_check_measure_label(cui_context *, const cui_theme *, cui_str, cui_design_size,
                             cui_text_defaults_v2, float available, float *preferred,
                             float *height);
/* Only for retained, copied Radio paint. Geometry is invariant across states. */
bool cui_radio_measure_label(cui_context *, const cui_theme *, cui_str, cui_design_size,
                             cui_text_defaults_v2, const cui_radio_styles *, float available,
                             float *preferred, float *height);
bool cui_switch_measure_label(cui_context *, const cui_theme *, cui_str, cui_design_size,
                              cui_text_defaults_v2, float available, float *preferred,
                              float *height);
bool cui_toggle_measure_label(cui_context *, const cui_theme *, cui_str, cui_design_size,
                              cui_text_defaults_v2, float available, float *preferred,
                              float *height);
/* Automatic NumberInput width for a standard frame without prefix or suffix. */
bool cui_number_preferred_width(const cui_theme *, cui_design_size, float *);
/* Resolved frame height with the supplied text defaults and no input submission. */
bool cui_number_preferred_height(cui_context *, const cui_theme *, cui_number_options,
                                 cui_text_defaults_v2, float *);
/* Stock OtpInput dimensions, including group spacing. Outputs are optional. */
bool cui_otp_measure(const cui_theme *, size_t length, size_t groups, cui_design_size, float *width,
                     float *height);
static inline bool cui_otp_preferred_width(const cui_theme *theme, size_t length, size_t groups,
                                           cui_design_size size, float *width) {
    return width && cui_otp_measure(theme, length, groups, size, width, NULL);
}
/* Measure plain Empty copy in its current typography. Height requires a positive
 * available width. A fitting box preserves its widest unbreakable word. */
bool cui_empty_measure_text(cui_context *, const cui_theme *, cui_str title, cui_str description,
                            cui_text_defaults_v2, float available, bool fit, float *preferred,
                            float *height);
/* Stock text-only Alert. Supply a positive inner Column width for height, or
 * request the natural width alone. The options supply severity, title and message. */
bool cui_alert_measure_text(cui_context *, const cui_theme *, cui_alert_options,
                            cui_text_defaults_v2, float available, float *preferred, float *height);
/* Width uses Core box sizing including the internal -1 grow fallback. */
void cui_begin_group_box_layout(cui_context *, cui_id, const cui_theme *, cui_str, float width);
/* Resolve the icon extent without sampling Spinner motion. */
bool cui_spinner_resolve_size(cui_spinner_options, float *);
#endif
