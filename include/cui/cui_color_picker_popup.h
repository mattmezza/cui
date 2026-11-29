/* SPDX-License-Identifier: MIT */
#ifndef CUI_COLOR_PICKER_POPUP_H
#define CUI_COLOR_PICKER_POPUP_H
#include "cui_color_hsla_entry.h"
#include "cui_overlay.h"
#include "cui_scroll.h"
#ifdef __cplusplus
extern "C" {
#endif

#define CUI_COLOR_PICKER_POPUP_MAX_SWATCHES 24
typedef struct {
    cui_color_hsla_entry_state entry;
    cui_overlay overlay;
    cui_scroll_state scroll;
    uint64_t last_frame;
    size_t hovered_slot;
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
typedef void (*cui_color_picker_popup_open_fn)(void *, const cui_color_picker_popup_open_event *);
typedef void (*cui_color_picker_popup_commit_fn)(void *,
                                                 const cui_color_picker_popup_commit_event *);
typedef struct {
    cui_color_picker_popup_open_fn on_open_change;
    cui_color_picker_popup_commit_fn on_commit;
    void *user;
} cui_color_picker_popup_handler;
typedef struct {
    cui_color_hsla_entry_outcome outcome;
    cui_edit_result edit_error;
    bool open;
    size_t rejected_submits;
    cui_color_hsla_value value, preview;
    cui_color_picker_popup_open_event transition; /* NONE when no user transition. */
    cui_color_picker_popup_commit_event commit;   /* NONE when no commit. */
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
 * Closing returns focus to the enabled trigger. Input consumption is scoped;
 * hosts remain responsible for platform defaults.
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
