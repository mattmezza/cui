/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCROLL_PRIVATE_H
#define CUI_SCROLL_PRIVATE_H
#include "../base/cui_scroll_internal.h"
#include "../core/cui_scroll_reveal_internal.h"

/* Compose a viewport whose focused key target is its owning component. */
bool cui_scroll_private_begin_with_keys(cui_context *, cui_id, const cui_theme *,
                                        cui_scroll_state *, cui_scroll_options,
                                        cui_scroll_key_route);
/* Vertical-only layout. The supplied width estimates the scrollbar geometry;
 * the viewport and content fill the current horizontal allocation. */
bool cui_scroll_private_begin_vertical_grow(cui_context *, cui_id, const cui_theme *,
                                            cui_scroll_state *, cui_scroll_options);
/* Keep the supplied scroll extent while fitting layout to the submitted children. */
bool cui_scroll_private_begin_virtual(cui_context *, cui_id, const cui_theme *, cui_scroll_state *,
                                      cui_scroll_options);
/* Vertical flow variant for a definite layout. Input uses the height estimate.
 * The clip and scroll geometry follow the allocated height in this frame. */
float cui_scroll_private_flow_viewport_width(cui_scroll_options resolved);
void cui_scroll_private_begin_flow_y(cui_context *, cui_id, const cui_theme *, cui_scroll_state *,
                                     cui_scroll_options, cui_scroll_key_route, bool fill_parent);
/* A composite with its own reduction can submit only the flow boxes. */
void cui_scroll_private_begin_flow_shell_y(cui_context *, cui_id, const cui_theme *,
                                           const cui_scroll_state *, cui_scroll_options,
                                           bool fill_parent);
/* The optional key target is the scroll owner or its enclosing component.
 * A selectable owner can keep pointer focus when it has nothing to scroll. */
bool cui_scroll_private_end_flow_y(cui_context *, cui_id, const cui_theme *, cui_scroll_state *,
                                   cui_scroll_options, cui_scroll_y_projection);
/* Vertical viewport whose actual height follows the remaining space in a fixed Column.
 * Input uses the supplied estimate and the previous target map. The scroll range,
 * painted offset and track are resolved from the current layout. */
void cui_scroll_private_begin_fitted_y(cui_context *, cui_id, const cui_theme *, cui_scroll_state *,
                                       cui_scroll_options);
bool cui_scroll_private_end_fitted_y(cui_context *, cui_id, const cui_theme *, cui_scroll_state *,
                                     cui_scroll_options, cui_id panel, cui_id header,
                                     bool virtualized, float *offset, float *maximum);
/* Submit and register current-frame vertical geometry while the owner is open. */
bool cui_scroll_private_project_y(cui_context *, const cui_theme *, const cui_scroll_state *,
                                  cui_scroll_options, cui_scroll_y_projection);
/* Submit projected placeholders and return the submitted thumb color. */
cui_color cui_scroll_private_projected_overlay(cui_context *, cui_id owner, cui_id thumb,
                                               const cui_theme *, cui_scroll_options, bool vertical,
                                               float opacity);
#endif
