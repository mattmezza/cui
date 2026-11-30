/* SPDX-License-Identifier: MIT */
#ifndef CUI_COLOR_PICKER_POPUP_H
#define CUI_COLOR_PICKER_POPUP_H
#include "cui_base_slider_model.h"
#include "cui_color_hsla_entry.h"
#include "cui_overlay.h"
#include "cui_scroll.h"
#ifdef __cplusplus
extern "C" {
#endif

#define CUI_COLOR_PICKER_POPUP_MAX_SWATCHES 24
typedef enum { CUI_COLOR_PICKER_PALETTE, CUI_COLOR_PICKER_HSLA } cui_color_picker_tab;
enum {
    CUI_COLOR_PICKER_HUE = 1u,
    CUI_COLOR_PICKER_SATURATION = 2u,
    CUI_COLOR_PICKER_LIGHTNESS = 4u,
    CUI_COLOR_PICKER_ALPHA = 8u
};
typedef struct {
    cui_color_hsla_entry_state entry;
    cui_overlay overlay;
    cui_scroll_state scroll;
    uint64_t last_frame;
    size_t hovered_slot;
    cui_color_picker_tab tab;
    cui_slider_model_state_v1 channels[4];
} cui_color_picker_popup_state;

typedef struct {
    cui_rect viewport;             /* Logical placement area in window coordinates. */
    const cui_color_hsla *palette; /* NULL with count zero uses theme colors. */
    size_t palette_count;
    cui_str placeholder;           /* Empty uses the accessible name. */
    const cui_platform *clipboard; /* Optional existing Input clipboard provider. */
    float width;                   /* Trigger only. 0 fits contents; negative grows. */
    cui_design_size design_size;
    int16_t layer; /* Popup paint layer. Zero uses 101. */
    bool disabled;
    bool hsla_tab; /* Show Palette and HSLA tabs. Zero keeps the palette-only layout. */
} cui_color_picker_popup_options;

typedef enum {
    CUI_COLOR_PICKER_POPUP_NONE,
    CUI_COLOR_PICKER_POPUP_TRIGGER,
    CUI_COLOR_PICKER_POPUP_ESCAPE,
    CUI_COLOR_PICKER_POPUP_OUTSIDE,
    CUI_COLOR_PICKER_POPUP_SWATCH,
    CUI_COLOR_PICKER_POPUP_HEX
} cui_color_picker_popup_cause;
typedef struct {
    cui_component_event_metadata event;
    cui_color_picker_popup_cause cause;
    bool open;
    bool has_pointer_down; /* Raw primary press for OUTSIDE. */
    cui_pointer_activation_sample pointer_down;
} cui_color_picker_popup_open_event;
typedef struct {
    cui_component_event_metadata event;
    cui_color_picker_popup_cause cause;
    size_t swatch; /* Zero-based for SWATCH. SIZE_MAX for HEX. */
    cui_color_hsla_value previous, value;
} cui_color_picker_popup_commit_event;
typedef struct {
    cui_component_event_metadata event; /* Evidence of the last accepted UPDATE. */
    cui_slider_model_input_v1 input; /* Pointer, keyboard or numeric evidence from that update. */
    unsigned channel_mask, last_channel; /* CUI_COLOR_PICKER_HUE/SATURATION/LIGHTNESS/ALPHA. */
    size_t applied_count;                /* UPDATEs represented by this frame's transaction. */
    cui_color_hsla_value previous, value;
} cui_color_picker_channels_change;
typedef void (*cui_color_picker_popup_open_fn)(void *, const cui_color_picker_popup_open_event *);
typedef void (*cui_color_picker_popup_commit_fn)(void *,
                                                 const cui_color_picker_popup_commit_event *);
typedef void (*cui_color_picker_channels_fn)(void *, const cui_color_picker_channels_change *);
typedef struct {
    cui_color_picker_popup_open_fn on_open_change;
    cui_color_picker_popup_commit_fn on_commit;
    void *user;
    cui_color_picker_channels_fn on_channels_change;
} cui_color_picker_popup_handler;
typedef struct {
    cui_color_hsla_entry_outcome outcome;
    cui_edit_result edit_error;
    bool open;
    size_t rejected_submits;
    cui_color_hsla_value value, preview;
    cui_color_picker_popup_open_event transition; /* NONE when no user transition. */
    cui_color_picker_popup_commit_event commit;   /* NONE when no commit. */
    cui_color_picker_tab tab;
    cui_color_picker_channels_change channels; /* applied_count is zero when nothing was applied. */
} cui_color_picker_popup_result;

/* Zero-init then initialize .entry with cui_color_hsla_entry_init. Sync or
 * clear it between submissions with cui_color_hsla_entry_sync. Destroy .entry
 * after consuming the last draw list. Keep the state address stable. Other
 * fields are read-only. Use one stable ID and context per state until reset.
 * Submit once per ordinary frame. Omission or disabling closes silently.
 * Inert/layout-only submissions only lay out the trigger.
 *
 * The popup scopes focus. Routed Escape or outside primary press wins before
 * child input. Otherwise, the first admitted swatch or valid Enter wins in
 * queue order. Equal values can commit. Incomplete Enter keeps the panel open.
 * Failed swatch replacement reports an outcome and leaves the popup open.
 * The text editor skips queued input after that swatch for this submission.
 * In the palette, Tab visits swatches. Plain arrows move within the grid and
 * Home/End move to its endpoints. Focus moves reveal the swatch as space permits.
 * Enter or Space confirms. In a queued move followed by confirmation, the
 * commit target identifies the chosen swatch and the activation snapshot keeps
 * the original routed input target. Only the first exact match is checked.
 * Closing returns focus to the enabled trigger. Input consumption is scoped;
 * hosts remain responsible for platform defaults.
 *
 * When hsla_tab is enabled, view selection precedes child input. A valid
 * hex submit is terminal and takes priority over channel updates. Channels
 * are applied once per frame in normalized float space. The optional CHANGE
 * observer runs after submission and leaves the popup open. Its evidence
 * describes the last admitted channel update. Use commit for terminal selects.
 *
 * Handlers run synchronously after paint/withdrawal, open change before commit.
 * Results copy the same facts. Copy an event by value to defer work. Options,
 * labels, palette and userdata are borrowed through return. Callbacks may
 * update a separate owner, but may not recursively submit, mutate live inputs
 * or destroy the context. No handler or borrowed storage is retained. */
cui_color_picker_popup_result cui_color_picker_popup(cui_context *, cui_id, const cui_theme *,
                                                     cui_str name, cui_color_picker_popup_state *,
                                                     cui_color_picker_popup_options,
                                                     cui_color_picker_popup_handler);

#ifdef __cplusplus
}
#endif
#endif
