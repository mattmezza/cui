/* SPDX-License-Identifier: MIT */
#ifndef CUI_BRIDGE_DRAW_V2_H
#define CUI_BRIDGE_DRAW_V2_H
#include "cui_bridge.h"
#include "cui_draw_v2.h"
#ifdef __cplusplus
extern "C" {
#endif

/* C-only opt-in for an SDL bridge app. Pass 1 to query the initialized
 * renderer and select Draw V2 with backgrounds for step/run. Pass 0 to
 * select the default V1 path. Call on the UI thread between frames.
 * The bridge re-queries V2 support each frame. Failure never retries through
 * V1. A failed setter keeps the prior selection. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_sdl_draw_v2(cui_bridge_app *, uint32_t enabled);

/* Compose one frame for a caller-owned V2 renderer, with BACKEND_NONE only.
 * Set options from that renderer's current support query. Both pointers are
 * required and must be disjoint from one another and the app's storage.
 * On success, consume the borrowed list synchronously, before another bridge
 * mutation or attempted step. Failure clears out and publishes no list.
 * Input stays queued if frame admission fails. An admitted frame can still
 * process input before a later error, and the result never replays events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_step_draw_v2(cui_bridge_app *, float dt,
                                                         const cui_frame_v2_options *,
                                                         cui_draw_list_v2 *out);
#ifdef __cplusplus
}
#endif
#endif
