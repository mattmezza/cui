/* SPDX-License-Identifier: MIT */
#ifndef CUI_HOVER_CARD_EXTENDED_H
#define CUI_HOVER_CARD_EXTENDED_H
#include "cui_hover_events.h"
#include "cui_surface.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { CUI_HOVER_CARD_DESKTOP_HOVER, CUI_HOVER_CARD_TAP_TOGGLE } cui_hover_card_mode;
/* Caller-owned, zero-initialized workspace. Treat fields as private. Reset on
 * context recreation; no handlers or event pointers are retained. Ambiguous
 * multi-contact input disables outside dismissal until reset/close/cancel. */
typedef struct {
    const cui_context *context;
    cui_id card;
    uint64_t frame, contact, device;
    cui_pointer_type type;
    float start_x, start_y;
    bool active, pending, ambiguous;
} cui_hover_card_contact;
typedef struct {
    cui_hover_card_mode mode;
    /* Application assertion from this frame's submitted trigger Button result.
     * Aggregated once from entry open; never inferred from raw release/focus. */
    bool accepted_trigger_activation;
    bool relationship; /* Own trigger controls and expansion. Tap mode marks it expandable. */
    bool outside_tap;  /* TAP_TOGGLE only; requires a contact workspace. */
} cui_hover_card_policy;
typedef struct {
    cui_hover_event_result lifecycle;
    /* Current trigger details patched; independent of begin admission. */
    bool relationship_applied;
} cui_hover_card_extended_result;
/* Zero retains policy.outside_tap and the original conservative contact rules.
 * RAW_PRIMARY is TAP_TOGGLE-only: any unconsumed primary POINTER_UP
 * outside previous valid panel bounds may close, including over the trigger,
 * without a matching down or movement threshold. Existing modal permission is
 * required. CANCEL/SCROLL/GESTURE do not themselves dismiss or veto a later raw
 * release: hosts must cancel/consume suppressed releases. No capture/consumption.
 * Raw release precedes accepted trigger activation using frozen entry open;
 * disabled/global Escape and placement rejection retain final precedence.
 * Invalid enum/mode fails before mutation. No contact workspace is required for
 * raw release; supplied workspace is cleared. All descriptors/handlers borrowed
 * only through submission; no new retained ownership or semantic layout. */
typedef enum {
    CUI_HOVER_CARD_RELEASE_LEGACY,
    CUI_HOVER_CARD_RELEASE_RAW_PRIMARY
} cui_hover_card_release_policy;
cui_hover_card_extended_result
cui_begin_hover_card_with_release(cui_context *, cui_id, const cui_theme *, cui_hover_state *,
                                  cui_str name, cui_hover_options, const cui_hover_card_policy *,
                                  cui_hover_card_contact *, cui_hover_card_release_policy,
                                  cui_hover_handler);
/* Zero/NULL policy preserves legacy begin behavior. lifecycle.control_result
 * alone determines whether to compose children and call cui_end_hover_card.
 * TAP_TOGGLE ignores hover/focus/delays; legacy global Escape still wins, even
 * consumed/repeated Escape. Outside taps require matching primary down/up outside
 * previous trigger/card bounds and <8px movement, without cancellation,
 * consumption or gesture takeover. No input is consumed or captured here.
 * Observe every frame; omission resets a pending contact. See guide for limits.
 * Callback: final model/relation applied, before arbitrary children, UNKNOWN
 * source/frame only. Existing hover callback mutation/reentry rules apply. */
cui_hover_card_extended_result
cui_begin_hover_card_extended(cui_context *, cui_id, const cui_theme *, cui_hover_state *,
                              cui_str name, cui_hover_options, const cui_hover_card_policy *,
                              cui_hover_card_contact *, cui_hover_handler);
typedef struct {
    cui_hover_card_policy input;
    cui_hover_card_release_policy release;
    cui_popover_appearance appearance;
    cui_popover_refinement panel;
    bool anchored;
    cui_popover_anchor anchor;
} cui_hover_card_presentation_v1;
/* NULL and zero preserve desktop hover/focus with the legacy panel. The shared
 * popup recipe styles the clipped portal. Its padding affects content width and
 * fit. SOURCE or an explicit foreground sets scoped defaults for participating
 * children. BARE (CUI_POPOVER_APPEARANCE_NONE) preserves inherited text defaults
 * unless explicitly refined. Panel and layers are copied during submission.
 * Anchored placement uses the popup edge named by anchor, clamps to the
 * viewport and ignores options.side. options.gap is a signed logical offset
 * in this mode, with zero joining the edges. Trigger movement discovered at
 * layout schedules a follow-up frame. Invalid configuration fails before
 * state/contact mutation. Input policy,
 * contact rules, borrowed observers and composition match the release facade. */
cui_hover_card_extended_result cui_begin_hover_card_present_v1(
    cui_context *, cui_id, const cui_theme *, cui_hover_state *, cui_str name, cui_hover_options,
    const cui_hover_card_presentation_v1 *, cui_hover_card_contact *, cui_hover_handler);
/* Submit the trigger first, with a distinct ID. An admitted card owns a
 * non-modal focus scope for its children. Desktop retention follows scope
 * membership, including nested portals. Tab stays in ordinary frame order.
 * An applied close restores a still-enabled trigger if focus was inside.
 * Restoration precedes the borrowed lifecycle callback. Dismissal, delays
 * and relationship options match present_v1. On control_result=true pair
 * this variant only with cui_end_hover_card_focus_v1. */
cui_hover_card_extended_result cui_begin_hover_card_focus_v1(
    cui_context *, cui_id, const cui_theme *, cui_hover_state *, cui_str name, cui_hover_options,
    const cui_hover_card_presentation_v1 *, cui_hover_card_contact *, cui_hover_handler);
/* As focus_v1, with Escape owned by the previously submitted card scope. The
 * trigger can keep focus inside an enclosing dialog. Only addressed,
 * unconsumed, non-repeated Escape outside IME/character input can close the
 * card. The observation does not consume Escape. Pair with the same end. */
cui_hover_card_extended_result cui_begin_hover_card_routed_focus_v1(
    cui_context *, cui_id, const cui_theme *, cui_hover_state *, cui_str name, cui_hover_options,
    const cui_hover_card_presentation_v1 *, cui_hover_card_contact *, cui_hover_handler);
void cui_end_hover_card_focus_v1(cui_context *);
#ifdef __cplusplus
}
#endif
#endif
