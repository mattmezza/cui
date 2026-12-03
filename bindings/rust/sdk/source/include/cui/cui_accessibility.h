/* SPDX-License-Identifier: MIT */
#ifndef CUI_ACCESSIBILITY_H
#define CUI_ACCESSIBILITY_H
#include "cui.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Optional native backend. All create/update/drain/destroy calls run on the UI
 * thread. request/token/status may run on other threads. Never race destroy
 * with public calls. The wake callback runs on a foreign thread, and its user
 * must remain alive until destroy returns; destroy disables it synchronously.
 * wake must not reenter the backend or wait for the UI thread. */
typedef struct cui_accessibility cui_accessibility;
typedef enum {
    CUI_A11Y_OK,
    CUI_A11Y_CAPACITY,
    CUI_A11Y_INVALID,
    CUI_A11Y_ALLOCATION,
    CUI_A11Y_CLOSED
} cui_accessibility_status;
typedef struct {
    size_t max_nodes, string_bytes, max_actions; /* zero selects 2048/65536/128 */
    void (*wake)(void *user); /* optional; thread-safe host queue only, no Core or window calls */
    void *user;
} cui_accessibility_config;
typedef struct {
    cui_rect outer, inner;             /* screen coordinates, same units as CUI bounds */
    cui_str title;                     /* copied by update */
    bool focused, has_screen_position; /* Wayland cannot supply global origin */
} cui_accessibility_window;
typedef struct {
    size_t pending;
    bool native_active; /* Native activation observed; false when no a11y bus/client. */
    uint64_t accepted, rejected, overflow, snapshots;
    cui_accessibility_status status;
} cui_accessibility_stats;
cui_accessibility *cui_accessibility_create(cui_accessibility_config);
#define CUI_ACCESSIBILITY_OPTIONS_V1 1u
#define CUI_ACCESSIBILITY_ENABLE_NUMERIC 1u
typedef struct {
    uint32_t version, flags, reserved[2];
} cui_accessibility_options_v1;
/* Exact V1 size, version, known flags and zero reserved fields required.
 * Flags zero selects the legacy Focus/Activate policy. Numeric mode forwards
 * only actions the completed Core snapshot explicitly supports. */
cui_accessibility *cui_accessibility_create_with_options_v1(cui_accessibility_config,
                                                            uint32_t options_size,
                                                            const cui_accessibility_options_v1 *);
/* Only after cui_end_frame. Copies exposed frame-borrowed strings and excludes
 * semantics outside the active modal dialog. On error the
 * last tree and token generation survive, with any focused text run removed.
 * In numeric mode a failed update suspends admission and discards queued numeric requests. */
bool cui_accessibility_update(cui_accessibility *, cui_context *, cui_accessibility_window);
/* Main thread, before begin_frame; returns number queued into Core. Core event
 * backpressure retains remaining requests for a later drain. */
size_t cui_accessibility_drain(cui_accessibility *, cui_context *);
/* Tokens are backend generations, not CUI IDs. Removed/reappeared, modal-hidden
 * and changed-role targets get a new token when exposed. Caller must change
 * CUI ID for same-frame logical replacement with identical role. */
uint64_t cui_accessibility_token(cui_accessibility *, cui_id);
bool cui_accessibility_request(cui_accessibility *, uint64_t, cui_accessibility_action);
/* Numeric mode only. Copies the finite V1 value before returning. Use the
 * ordinary request function for Increment/Decrement. Admission is independent
 * of whether the UI later accepts and applies the requested value. */
bool cui_accessibility_request_set_value_v1(cui_accessibility *, uint64_t, uint32_t payload_size,
                                            const cui_accessibility_set_value_v1 *);
cui_accessibility_stats cui_accessibility_get_stats(cui_accessibility *);
/* Disables callbacks/wake, drops native adapter, releases public handle now.
 * Private callback storage is reclaimed by its final native handler owner. */
void cui_accessibility_destroy(cui_accessibility *);
#ifdef __cplusplus
}
#endif
#endif
