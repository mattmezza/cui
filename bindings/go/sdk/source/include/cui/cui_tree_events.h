/* SPDX-License-Identifier: MIT */
#ifndef CUI_TREE_EVENTS_H
#define CUI_TREE_EVENTS_H
#include "cui_component_events.h"
#include "cui_tree.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    cui_component_event_metadata event;
    cui_id previous, value;
    size_t node_index; /* Current model slot, not input index or stable identity. */
} cui_tree_selection_change;
typedef struct {
    cui_component_event_metadata event;
    cui_id key;
    size_t node_index;
    bool previous, expanded;
} cui_tree_expansion_change;
typedef struct {
    cui_component_event_metadata event;
    cui_id key;
    size_t node_index;
} cui_tree_activation;
typedef struct {
    void (*on_selection_change)(void *, const cui_tree_selection_change *);
    void (*on_expansion_change)(void *, const cui_tree_expansion_change *);
    void (*on_activate)(void *, const cui_tree_activation *);
    void *user;
} cui_tree_handler;
typedef struct {
    cui_tree_result result;  /* Exact legacy aggregate, including net-zero false. */
    size_t activation_count; /* Every row invocation, including already selected. */
    size_t expansion_count;  /* Applied bool differences, after model rebuild attempt. */
    size_t selection_count;  /* Actual calls; saturates at SIZE_MAX. */
    bool count_overflow;     /* Any actual-callback count saturated. */
} cui_tree_event_result;
/* Applied selection/expansion transitions and row invocations. Selection
 * notifications follow each different owned-key write; expansion follows setter/
 * rebuild attempt; row activation follows selected/cursor/legacy result assignment.
 * Missing observer permits writes. Payload pointer borrowed during call;
 * pointer-free value may be copied. event.target is compound; activation.target
 * retains genuine origin if available. Normal reduce-before-submit may have only
 * frame/index/type-source evidence. No passive/layout-only/disabled observation.
 * Do not mutate/rebuild/free active nodes/labels/expanded/model/state/selected,
 * input or context, or recursively submit UI. Unrelated flags allowed; defer
 * removal/teardown until outer return plus renderer consumption. */
cui_tree_event_result cui_tree_reduce_events(cui_context *, cui_id, cui_tree_model *,
                                             cui_tree_state *, cui_id *selected, cui_tree_options,
                                             cui_tree_handler);
cui_tree_event_result cui_base_tree_events(cui_context *, cui_id, cui_tree_model *,
                                           cui_tree_state *, cui_id *selected, cui_tree_options,
                                           cui_tree_handler);
cui_tree_event_result cui_tree_events(cui_context *, cui_id, const cui_theme *, cui_tree_model *,
                                      cui_tree_state *, cui_id *selected, cui_tree_options,
                                      cui_tree_handler);
/* Same synchronous observers as cui_tree_events, followed by row composition. */
cui_tree_event_result cui_tree_present_events(cui_context *, cui_id, const cui_theme *,
                                              cui_tree_model *, cui_tree_state *, cui_id *selected,
                                              cui_tree_options, cui_tree_presentation,
                                              cui_tree_handler);

typedef struct {
    cui_component_event_metadata event;
    cui_id node_key, row_id;
    size_t node_index;
    cui_rect anchor; /* Pointer position or last completed row bounds. */
    bool has_anchor;
    unsigned modifiers;
    cui_key key;                   /* Only for a keyboard request. */
    cui_pointer_type pointer_type; /* Pointer fields apply only to pointer requests. */
    uint64_t pointer_id, pointer_device;
    unsigned click_count;
} cui_tree_context_request;
typedef struct {
    cui_tree_handler events;
    void (*on_context_request)(void *user, const cui_tree_context_request *);
    void *user;
} cui_tree_interaction_handler;
typedef struct {
    cui_tree_event_result events;
    size_t context_count;
    cui_tree_context_request last_context; /* Only valid when context_count > 0. */
} cui_tree_interaction_result;
/* Opt in to context requests from secondary press, Menu, and Shift+F10. Tree
 * consumes each admitted press independently of whether the owner uses it.
 * No row activation, selection, expansion, focus or cursor change from the
 * request. An optional synchronous callback sees each request in input order.
 * The record is pointer-free. Use it after submission to open the owner's menu.
 * Handler borrow and teardown rules match cui_tree_reduce_events. */
cui_tree_interaction_result cui_tree_reduce_interactions(cui_context *, cui_id, cui_tree_model *,
                                                         cui_tree_state *, cui_id *selected,
                                                         cui_tree_options,
                                                         cui_tree_interaction_handler);
cui_tree_interaction_result cui_tree_present_interactions(cui_context *, cui_id, const cui_theme *,
                                                          cui_tree_model *, cui_tree_state *,
                                                          cui_id *selected, cui_tree_options,
                                                          cui_tree_presentation,
                                                          cui_tree_interaction_handler);
typedef enum {
    CUI_TREE_DROP_BEFORE,
    CUI_TREE_DROP_INTO,
    CUI_TREE_DROP_AFTER
} cui_tree_drop_placement;
typedef struct {
    cui_id source, anchor; /* Stable keys. A zero anchor means there is no destination. */
    cui_tree_drop_placement placement;
} cui_tree_drop_target;
typedef struct {
    cui_component_event_metadata event;
    cui_tree_drop_target target;
    cui_pointer_activation_sample press, release; /* Raw pointer samples, no activation. */
} cui_tree_drop_request;
/* Zero-initialize one workspace per Tree. Treat bookkeeping fields as private.
 * preview is available after reduction and valid only while its anchor is nonzero.
 * Reset before reusing in a new context. Omission invalidates a pending gesture. */
typedef struct {
    cui_tree_drop_target preview;
    cui_pointer_activation_sample press;
    cui_id tree, source;
    uint64_t frame;
    bool dragging, cancelled;
} cui_tree_drop_state;
typedef struct {
    cui_tree_drop_state *state; /* NULL disables the gesture. */
    bool touch; /* Give row drag priority over touch panning. Mouse and pen remain enabled. */
    void (*on_request)(void *user, const cui_tree_drop_request *);
    void *user;
} cui_tree_drop_options;
typedef struct {
    cui_tree_interaction_result interactions;
    size_t drop_count;
    cui_tree_drop_request last_drop; /* Only valid when drop_count > 0. */
} cui_tree_drop_result;
/* Drag requests are synchronous in input order. Payload and userdata have the
 * same borrow rules as Tree interaction callbacks. Drag completion consumes its
 * release and cancels row activation independently of applying the request.
 * Only the application can change the hierarchy. Copy the request for use after
 * rendering. Reduce before submitting rows. Scrolling at a viewport edge uses
 * frame delta. Submit custom rows under the clipped Tree viewport box to
 * preserve a drag as its source scrolls out. A styled Tree also paints preview. */
cui_tree_drop_result cui_tree_reduce_with_drop(cui_context *, cui_id, cui_tree_model *,
                                               cui_tree_state *, cui_id *selected, cui_tree_options,
                                               cui_tree_interaction_handler, cui_tree_drop_options);
/* For custom layouts, call after cui_tree_submit with matching options and state. */
void cui_tree_submit_drop_targets(cui_context *, cui_id, const cui_tree_model *,
                                  const cui_tree_state *, cui_tree_options, cui_tree_drop_options);
cui_tree_drop_result cui_tree_present_with_drop(cui_context *, cui_id, const cui_theme *,
                                                cui_tree_model *, cui_tree_state *,
                                                cui_id *selected, cui_tree_options,
                                                cui_tree_presentation, cui_tree_interaction_handler,
                                                cui_tree_drop_options);

typedef struct {
    cui_component_event_metadata event;
    cui_id key;
    size_t node_index;
    bool previous, selected;
} cui_tree_membership_change;
typedef struct {
    void (*on_membership_change)(void *, const cui_tree_membership_change *);
    void (*on_expansion_change)(void *, const cui_tree_expansion_change *);
    void (*on_activate)(void *, const cui_tree_activation *);
    void (*on_context_request)(void *, const cui_tree_context_request *);
    void *user;
    bool skip_context_requests; /* Leave context input unconsumed. */
} cui_tree_multi_handler;
typedef struct {
    cui_tree_interaction_result interactions; /* Single-selection fields stay zero. */
    size_t membership_changes;                /* Applied transitions, even if later reversed. */
    bool selection_capacity_reached;          /* At least one insertion could not fit. */
} cui_tree_multi_result;
/* Each admitted row invocation toggles its key. Arrows and typeahead move
 * focus without changing membership. Context requests use the same rules as
 * cui_tree_reduce_interactions unless skip_context_requests is set. Each
 * actual membership delta is synchronous,
 * after the write and before row activation, with a copyable payload. Capacity
 * rejection leaves the set unchanged and still permits the invocation.
 * Borrow and mutation rules match cui_tree_reduce_interactions and also apply
 * to the selection set and its storage. */
cui_tree_multi_result cui_tree_reduce_multi(cui_context *, cui_id, cui_tree_model *,
                                            cui_tree_state *, cui_tree_selection *,
                                            cui_tree_options, cui_tree_multi_handler);
cui_tree_multi_result cui_tree_present_multi(cui_context *, cui_id, const cui_theme *,
                                             cui_tree_model *, cui_tree_state *,
                                             cui_tree_selection *, cui_tree_options,
                                             cui_tree_presentation, cui_tree_multi_handler);
typedef struct {
    cui_tree_multi_result multi;
    size_t drop_count;
    cui_tree_drop_request last_drop; /* Only valid when drop_count > 0. */
} cui_tree_multi_drop_result;
/* A drop proposes a move of the captured row's subtree. Membership is
 * unchanged, including other selected rows. Request order and borrow rules
 * match cui_tree_reduce_with_drop. Context requests remain independently
 * configurable through the multi handler. */
cui_tree_multi_drop_result cui_tree_reduce_multi_with_drop(cui_context *, cui_id, cui_tree_model *,
                                                           cui_tree_state *, cui_tree_selection *,
                                                           cui_tree_options, cui_tree_multi_handler,
                                                           cui_tree_drop_options);
cui_tree_multi_drop_result cui_tree_present_multi_with_drop(cui_context *, cui_id,
                                                            const cui_theme *, cui_tree_model *,
                                                            cui_tree_state *, cui_tree_selection *,
                                                            cui_tree_options, cui_tree_presentation,
                                                            cui_tree_multi_handler,
                                                            cui_tree_drop_options);
#ifdef __cplusplus
}
#endif
#endif
