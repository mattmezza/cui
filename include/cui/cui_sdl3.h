/* SPDX-License-Identifier: MIT */
#ifndef CUI_SDL3_H
#define CUI_SDL3_H
#include "cui_accessibility.h"
#include "cui_draw_v2.h"
#include "cui_platform.h"
#include "cui_renderer.h"
#include "cui_text.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct cui_sdl3 cui_sdl3;
typedef struct {
    size_t entries, coverage_bytes;
    uint64_t hits, misses;
} cui_sdl3_cache_stats;
/* Optional SDL3 adapter; all operations must run on the main thread. */
cui_sdl3 *cui_sdl3_create(const char *title, int width, int height, cui_font *font);
/* Zero options preserve visible creation. No existing constructor ABI changes. */
typedef struct {
    bool initially_hidden;
} cui_sdl3_window_options;
/* initially_hidden is applied at window creation, avoiding a show/hide flash.
 * font remains borrowed. Failure returns NULL; main thread only. */
cui_sdl3 *cui_sdl3_create_with_options(const char *title, int width, int height, cui_font *font,
                                       cui_sdl3_window_options options);
/* Explicit visibility control; OS mapping may be asynchronous. Query reports the
 * SDL hidden flag, not occlusion/minimization. Null backends return false. */
bool cui_sdl3_set_visible(cui_sdl3 *backend, bool visible);
bool cui_sdl3_is_visible(cui_sdl3 *backend);
typedef enum {
    CUI_SDL3_CLOSE_NATIVE_WINDOW_V1 = 1,
    CUI_SDL3_CLOSE_PLATFORM_QUIT_V1,
    CUI_SDL3_CLOSE_HOST_ACTION_V1
} cui_sdl3_close_reason_v1;
typedef struct {
    uint64_t request_id;
    cui_sdl3_close_reason_v1 reason;
} cui_sdl3_close_request_v1;
/* Main-thread opt-in. A pending request prevents disabling the guard. Get
 * copies the current request without consuming it and preserves output on
 * failure. Repeated attempts retain the first cause and ID. Resolve once
 * using that ID. Decline keeps the host live. Approval ends the poll/callback
 * loop without disposing the host during resolution. */
bool cui_sdl3_set_close_guard_v1(cui_sdl3 *backend, bool enabled);
bool cui_sdl3_get_close_request_v1(const cui_sdl3 *backend, cui_sdl3_close_request_v1 *out);
bool cui_sdl3_resolve_close_request_v1(cui_sdl3 *backend, uint64_t request_id, bool allow);
void cui_sdl3_destroy(cui_sdl3 *backend);
/* Main-thread copied system-theme snapshot. Initial query revision is 1; poll
 * observes SDL notifications and invalidates Core. Revision saturates at UINT64_MAX.
 * SYSTEM_THEME means query/notification API support, not a known OS answer.
 * Null arguments leave output intact. */
bool cui_sdl3_appearance(cui_sdl3 *backend, cui_platform_appearance *out);
/* Owner thread. Enable the optional Linux settings observer.
 * Startup is asynchronous. Success means observation started, and a getter
 * result with known == 0 means no setting has been discovered. Unavailable
 * builds return false. Repeated enable calls reuse the existing observer. */
bool cui_sdl3_observe_accessibility_preferences_v1(cui_sdl3 *backend);
/* Owner thread. Stop the worker and discard its snapshot and pending wakes.
 * Repeated stop calls succeed on supported builds. A later start has a new revision. */
bool cui_sdl3_stop_observing_accessibility_preferences_v1(cui_sdl3 *backend);
/* Copy the most recent observation. Unknown fields are false and must be
 * interpreted using the known mask. Failure leaves output unchanged. */
bool cui_sdl3_accessibility_preferences_v1(cui_sdl3 *backend,
                                           cui_platform_accessibility_preferences_v1 *out);
bool cui_sdl3_poll(cui_sdl3 *backend, cui_context *ui);
/* Callback-main host for live native resize. Call once from main; init creates
 * backend/Core and returns them through out parameters. frame composes/presents
 * one frame (0 continue, positive success, negative failure). quit releases app
 * resources, including backend/Core. All three callbacks run on the main thread.
 * Do not pump/wait for events or nest run inside a callback. SDL owns scheduling.
 * Native modal resize can call frame while the OS event pump is suspended. */
typedef struct {
    void *user;
    bool (*init)(void *, int, char **, cui_sdl3 **, cui_context **);
    int (*frame)(void *, cui_sdl3 *, cui_context *);
    void (*quit)(void *, bool success);
} cui_sdl3_app;
int cui_sdl3_run(int argc, char **argv, cui_sdl3_app app);
typedef struct {
    bool redraw_deadlines;
} cui_sdl3_run_options;
/* Opt-in callback scheduling for hosts that sample frame_delta immediately
 * before each begin_frame. Core's next edge and native events can wake the
 * SDL loop, with continuous redraw when a timer cannot be armed. SDL support
 * for event-wait mode determines whether the host sleeps between edges.
 * The same callback ownership and live-resize rules apply as for run. */
int cui_sdl3_run_with_options(int argc, char **argv, cui_sdl3_app app,
                              cui_sdl3_run_options options);

/* Apply after end_frame for immediate feedback. poll also applies the previous
 * frame hint. Returns false if the host driver does not support system cursors. */
bool cui_sdl3_set_cursor(cui_sdl3 *backend, cui_cursor cursor);
void cui_sdl3_size(cui_sdl3 *backend, float *width, float *height);
/* Optional native-a11y metadata only; no Rust/backend linkage required.
 * Main thread. title is borrowed until host title change/destruction; update
 * copies it. Only X11 supplies screen position; Wayland reports false. */
bool cui_sdl3_accessibility_window(cui_sdl3 *, cui_accessibility_window *out);
bool cui_sdl3_render(cui_sdl3 *backend, const cui_draw_list *list, cui_color clear);
/* Unreleased SDL_Renderer-only V2 opt-in; query before Core V2 composition.
 * Main thread, owned window backbuffer only. Exact out->size required; failure
 * preserves output. Query may invoke SDL allocator hooks. No other backend or
 * foreign-binding support is implied. */
enum {
    CUI_SDL3_V2_TEXT_A8 = 1u << 0,
    CUI_SDL3_V2_TEXT_CONTEXT = 1u << 1,
    CUI_SDL3_V2_TEXT_TRACKING = 1u << 2
};
typedef struct {
    uint32_t size;
    cui_draw_v2_support draw;
    uint32_t text_features;
    cui_render_v2_options defaults;
} cui_sdl3_v2_info;
cui_error cui_sdl3_query_v2(const cui_sdl3 *, cui_sdl3_v2_info *out);
/* NULL options uses fresh output/logical density. Borrowed resources and opaque
 * font/SDL graphs remain stable and disjoint from owner/output throughout return;
 * no same-font recursive rendering. Preparation is transactional; native drawing
 * cannot be rolled back. Success means checked submission and Present attempted,
 * not physical presentation. Failed state restoration faults this owner until
 * idle destruction/recreation. During V2, owner APIs refuse without native calls;
 * void size/destroy are no-ops (destroy must be retried). Existing font/provider
 * state and opaque dependency/SDL/driver allocations are outside CPU quota.
 * See docs/design/SDL_V2_PUBLIC_ENTRY_CHECKPOINT.md for lifecycle and bounds. */
cui_error cui_sdl3_render_v2(cui_sdl3 *, const cui_draw_list_v2 *, cui_color clear,
                             const cui_render_v2_options *options);

/* Capture before presenting, when the framebuffer contents are defined. */
bool cui_sdl3_render_capture(cui_sdl3 *backend, const cui_draw_list *list, cui_color clear,
                             const char *path);
bool cui_sdl3_save_bmp(cui_sdl3 *backend, const char *path);
const char *cui_sdl3_driver(cui_sdl3 *backend);
const char *cui_sdl3_video_driver(void);
const char *cui_sdl3_error(void);
cui_sdl3_cache_stats cui_sdl3_glyph_cache_stats(cui_sdl3 *backend);
/* Clipboard-only services. get() storage lasts until next get() or destruction.
 * Native input dispatch remains cui_sdl3_poll(); no IME composition capability.
 */
cui_platform cui_sdl3_clipboard_interface(cui_sdl3 *backend);
/* Window actions are deferred by the OS. Without a guard, Close stops the
 * next poll. With a guard, Close creates or coalesces a request synchronously.
 * Native move/system-menu dispatch is not available through this interface. */
cui_window_host cui_sdl3_window_interface(cui_sdl3 *backend);
bool cui_sdl3_set_decorated(cui_sdl3 *backend, bool decorated);
/* Seconds since the preceding call for this backend, including presentation.
 * Idle event waits reset this clock so newly triggered animations do not advance
 * by the preceding idle period. First call returns zero. Call once immediately
 * before begin_frame. */
float cui_sdl3_frame_delta(cui_sdl3 *backend);
/* Wait for input, retaining the wakeup event for poll afterwards. timeout_ms
 * is a caller deadline: zero polls, negative waits indefinitely. Returns true
 * when an event is available. Only wait when Core has no redraw demand; external
 * model/timer changes must invalidate Core. This does not synchronize IME state:
 * poll once after rendering before waiting so the latest caret/focus is applied. */
bool cui_sdl3_wait_events(cui_sdl3 *backend, int timeout_ms);
/* Manual main-thread loop. Poll after presenting, then wait for input, immediate
 * redraw demand or the next Core deadline. Call frame_delta immediately before
 * each begin_frame so a timed wake includes elapsed wait and presentation time.
 * A wake event stays available to poll. True means ready to poll and submit;
 * false means the caller's timeout elapsed or the wait could not be performed.
 * timeout_ms is an independent upper bound: zero polls, negative has no bound.
 * SDL-owned callback loops use cui_sdl3_run and must not call this wait. */
bool cui_sdl3_wait_redraw(cui_sdl3 *backend, const cui_context *ui, int timeout_ms);
/* Unconditional delay; prefer wait_events for idle UI and presentation sync for
 * active frames. */
void cui_sdl3_wait(unsigned milliseconds);
cui_renderer cui_sdl3_interface(cui_sdl3 *backend);
#ifdef __cplusplus
}
#endif
#endif
