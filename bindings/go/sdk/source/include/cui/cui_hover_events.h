/* SPDX-License-Identifier: MIT */
#ifndef CUI_HOVER_EVENTS_H
#define CUI_HOVER_EVENTS_H
#include "cui_component_events.h"
#include "cui_content.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Pure model-open transition, not completed visibility or input acceptance.
 * Pointer-free and copyable beyond callback/state lifetime. UNKNOWN source and
 * no frame/index/activation evidence: policy booleans do not identify an input. */
typedef struct {
    cui_component_event_metadata event;
    bool previous_open, open;
} cui_hover_lifecycle_event;
typedef void (*cui_hover_lifecycle_fn)(void *, const cui_hover_lifecycle_event *);
typedef struct {
    cui_hover_lifecycle_fn on_change;
    void *user;
} cui_hover_handler;
typedef struct {
    bool valid, control_result, count_overflow;
    bool changed;        /* Entry open differs from final open, independent of handler. */
    size_t change_count; /* Actual callbacks: zero or one; overflow always false. */
} cui_hover_event_result;
/* Additive pure Base policy; all existing timing and bool behavior is preserved.
 * Nonzero target and nonnull state required; failure leaves state untouched.
 * control_result is the exact cui_hover_update bool, not submission success.
 * Missing handler preserves mutation, with count zero. Disabled closing is an
 * actual transition and may notify; no UI acceptance/disabled-routing claim.
 * Handler/user/payload borrowed only through this call, never retained in state.
 * Pending/elapsed-only changes do not notify; omission does not advance policy.
 * Do not mutate active state, recursively invoke its reducer, free active storage
 * or unwind a foreign exception through callbacks. Unrelated app state may change.
 * Styled observers below use UI admission; this Base function has no UI context. */
cui_hover_event_result cui_hover_update_events(cui_id target, cui_hover_state *,
                                               bool trigger_hovered, bool content_hovered,
                                               bool focused, bool escape, bool disabled, float dt,
                                               float open_delay, float close_delay,
                                               cui_hover_handler);
/* Styled final-model observation: control_result is the exact legacy Tooltip
 * bool / HoverCard begin admission. changed is independent, including fallback
 * closes; neither means completed visibility. End HoverCard only on admission.
 * Callback runs after legacy call, before arbitrary admitted HoverCard children.
 * Frame-zero/protected work preserves maintenance but suppresses callbacks.
 * Metadata has genuine frame only, UNKNOWN source and no index/activation.
 * No handlers retained across omission, delay or end. Same callback rules apply. */
cui_hover_event_result cui_tooltip_events(cui_context *, cui_id, const cui_theme *,
                                          cui_hover_state *, cui_str text, cui_hover_options,
                                          cui_hover_handler);
cui_hover_event_result cui_begin_hover_card_events(cui_context *, cui_id, const cui_theme *,
                                                   cui_hover_state *, cui_str name,
                                                   cui_hover_options, cui_hover_handler);
typedef struct {
    cui_str text, shortcut, description;
    cui_content_slot_fn content;
    void *user;
} cui_tooltip_presentation_v1;
/* Submit after the trigger. Use nonempty text, or a passive content callback
 * with an explicit nonempty description. Description defaults to text for
 * literal content. Shortcut is a literal visual hint. Custom children paint
 * but have no input or semantics. Keep controls in a HoverCard or Popover.
 * The width defaults to a measured literal size or 256 for custom content.
 * Literal text and hints measure and paint with the surrounding box's face
 * and line height. They use 87.5% and 75% of the scoped or theme font size.
 * The theme still supplies the popover foreground and muted shortcut color.
 * Nonpositive height fits within the viewport and optional positive max_height.
 * Submit content only during its borrowed callback. No begin/end to balance.
 * Observer sees the final model after content; same lifecycle contract above. */
cui_hover_event_result cui_tooltip_present_v1(cui_context *, cui_id, const cui_theme *,
                                              cui_hover_state *, cui_hover_options,
                                              cui_tooltip_presentation_v1, cui_hover_handler);

typedef struct {
    cui_id panel;
    cui_hover_options hover; /* The group owns timing and ignores dt/open_delay/close_delay. */
    cui_tooltip_presentation_v1 content;
} cui_tooltip_target_v1;
/* Zero-initialize and dedicate to one CUI context/group. Treat fields as private. */
typedef struct {
    uint64_t frame;
    cui_id panel, trigger, waiting_panel, waiting_trigger, suppressed_trigger;
    double now_seconds, show_at, hide_at, motion_start;
    float switch_dx;
    unsigned motion;
} cui_tooltip_group_state_v1;
typedef struct {
    double now_seconds; /* Nonnegative monotonic host clock; same domain as the returned wake. */
    bool keyboard_focus, disabled, reduced_motion;
} cui_tooltip_group_options_v1;
typedef struct {
    cui_component_event_metadata event; /* LIFECYCLE, UNKNOWN with the current frame only. */
    cui_id previous_panel, previous_trigger, panel, trigger;
} cui_tooltip_group_change_v1;
typedef void (*cui_tooltip_group_fn_v1)(void *user, const cui_tooltip_group_change_v1 *);
typedef struct {
    cui_tooltip_group_fn_v1 on_change;
    void *user;
} cui_tooltip_group_handler_v1;
typedef struct {
    bool valid, control_result, changed;
    cui_id panel, trigger; /* Model identity, even if a capacity limit prevents composition. */
    size_t change_count;
    double next_wake_seconds; /* Zero for no timed wake; motion uses cui_needs_redraw. */
} cui_tooltip_group_result_v1;
/* Submit once per frame after the enabled named triggers in one input scope.
 * Use distinct panel and trigger IDs. Targets and callbacks are borrowed through
 * submission. The panel uses the typography scope at group submission. One
 * optional final transition runs after composition. A replacement
 * is a single transition. Omission resets pending and active state on resumption.
 * An empty list closes the group. Frames in protected scopes are observationally
 * silent. Pointer input remains available to its original receiver. */
cui_tooltip_group_result_v1 cui_tooltip_group_v1(cui_context *, const cui_theme *,
                                                 cui_tooltip_group_state_v1 *,
                                                 const cui_tooltip_target_v1 *, size_t count,
                                                 cui_tooltip_group_options_v1,
                                                 cui_tooltip_group_handler_v1);
#ifdef __cplusplus
}
#endif
#endif
