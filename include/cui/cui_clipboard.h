/* SPDX-License-Identifier: MIT */
#ifndef CUI_CLIPBOARD_H
#define CUI_CLIPBOARD_H
#include "cui_component_events.h"
#include "cui_content.h"
#include "cui_platform.h"
#ifdef __cplusplus
extern "C" {
#endif

#define CUI_CLIPBOARD_MAX_BYTES UINT32_C(65536)
typedef enum {
    CUI_CLIPBOARD_NONE,
    CUI_CLIPBOARD_PENDING,
    CUI_CLIPBOARD_COPIED,
    CUI_CLIPBOARD_DENIED,
    CUI_CLIPBOARD_UNAVAILABLE,
    CUI_CLIPBOARD_INVALID_VALUE
} cui_clipboard_status;
typedef struct {
    cui_component_event_metadata event;
    uint64_t ticket;
    cui_str value;
} cui_clipboard_request;
typedef struct {
    cui_component_event_metadata event;
    uint64_t ticket;
    cui_clipboard_status status;
    size_t bytes;
    cui_str value; /* Present for synchronous success only. Borrowed during callback. */
} cui_clipboard_event;
typedef bool (*cui_clipboard_value_fn)(void *, cui_str *);
typedef cui_clipboard_status (*cui_clipboard_write_fn)(void *, const cui_clipboard_request *);
typedef void (*cui_clipboard_event_fn)(void *, const cui_clipboard_event *);

typedef struct {
    cui_str value, accessibility_label;
    cui_clipboard_value_fn get_value;
    const cui_platform *platform; /* NULL uses the context's default clipboard. */
    cui_clipboard_write_fn write; /* Optional override. Receives borrowed UTF-8. */
    cui_clipboard_event_fn on_result;
    void *user;
    double feedback_seconds; /* Zero selects two seconds. */
    bool disabled;
} cui_clipboard_behavior;
typedef struct {
    cui_id owner;
    uint64_t frame, ticket;
    double copied_until;
    cui_component_event_metadata pending_event;
    size_t pending_bytes;
    cui_clipboard_status pending_status;
    bool dispatching;
} cui_clipboard_state;
typedef struct {
    size_t attempts, completions;
    cui_clipboard_status status; /* Last request or completion in this submission. */
    bool valid, pending, copied;
} cui_clipboard_result;
typedef struct {
    cui_clipboard_behavior copy;
    cui_design_size design_size;
    cui_str copy_icon, copied_icon, tooltip;
    cui_hover_state *tooltip_state;
    cui_hover_options tooltip_options;
} cui_clipboard_options;

/* Call on the UI thread between frames. Completion matches one pending ticket
 * in this state lifetime. The next eligible submission observes it once.
 * Callers wake idle hosts after accepting a completion. Cancel retires the
 * ticket and feedback without attempting to undo a host write. */
bool cui_clipboard_complete(cui_clipboard_state *, uint64_t ticket, bool copied);
void cui_clipboard_cancel(cui_clipboard_state *);
/* Zero-initialize one state per control in one context. Submit once per frame.
 * Callbacks/userdata are borrowed during
 * submission. A supplier's value stays readable through on_result. An async
 * writer must copy the bytes before returning PENDING. Supported writer results
 * are COPIED, DENIED and PENDING. No reentrant submission or destruction.
 * For a custom visual, Base registers a Button under id without painting it. */
cui_clipboard_result cui_base_clipboard(cui_context *, cui_id, cui_clipboard_state *,
                                        cui_clipboard_behavior);
cui_clipboard_result cui_clipboard(cui_context *, cui_id, const cui_theme *, cui_clipboard_state *,
                                   cui_clipboard_options);
#ifdef __cplusplus
}
#endif
#endif
