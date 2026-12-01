/* SPDX-License-Identifier: MIT */
#ifndef CUI_STATE_BACKGROUNDS_INTERNAL_H
#define CUI_STATE_BACKGROUNDS_INTERNAL_H
#include "../core/cui_background_valid_internal.h"
#include "cui/cui_background.h"
#include "cui/cui_draw_v2.h"

static inline const cui_background *
cui_state_background_for_phase(const cui_state_background_snapshot *colors,
                               cui_state_background_phase phase) {
    return colors && (colors->present & (1u << phase)) ? &colors->values[phase] : NULL;
}

static inline const cui_background *
cui_state_background_for_state(const cui_state_background_snapshot *colors, cui_interaction state,
                               bool selected, bool disabled) {
    if (!colors)
        return NULL;
    if (disabled)
        return colors->present & (1u << CUI_STATE_BACKGROUND_DISABLED)
                   ? &colors->values[CUI_STATE_BACKGROUND_DISABLED]
                   : NULL;
    if (state.focus_visible && (colors->present & (1u << CUI_STATE_BACKGROUND_FOCUSED)))
        return &colors->values[CUI_STATE_BACKGROUND_FOCUSED];
    cui_state_background_phase phase = CUI_STATE_BACKGROUND_NORMAL;
    if (selected)
        phase = CUI_STATE_BACKGROUND_SELECTED;
    else if (state.pressed)
        phase = CUI_STATE_BACKGROUND_PRESSED;
    else if (state.hovered)
        phase = CUI_STATE_BACKGROUND_HOVERED;
    if (colors->present & (1u << phase))
        return &colors->values[phase];
    return colors->present & (1u << CUI_STATE_BACKGROUND_NORMAL)
               ? &colors->values[CUI_STATE_BACKGROUND_NORMAL]
               : NULL;
}

static inline unsigned cui_copy_state_backgrounds(cui_state_background_snapshot *snapshot,
                                                  cui_state_backgrounds backgrounds) {
    const cui_background *brushes[] = {
        [CUI_STATE_BACKGROUND_NORMAL] = backgrounds.normal,
        [CUI_STATE_BACKGROUND_HOVERED] = backgrounds.hovered,
        [CUI_STATE_BACKGROUND_PRESSED] = backgrounds.pressed,
        [CUI_STATE_BACKGROUND_SELECTED] = backgrounds.selected,
        [CUI_STATE_BACKGROUND_DISABLED] = backgrounds.disabled,
        [CUI_STATE_BACKGROUND_FOCUSED] = backgrounds.focused,
    };
    snapshot->present = 0;
    unsigned rejected = 0;
    for (unsigned phase = 0; phase < sizeof brushes / sizeof brushes[0]; ++phase) {
        const cui_background *brush = brushes[phase];
        if (!brush)
            continue;
        if (!cui_background_value_valid_internal(brush)) {
            rejected |= 1u << phase;
            continue;
        }
        snapshot->present |= 1u << phase;
        snapshot->values[phase] = *brush;
    }
    return rejected;
}

static inline const cui_background *
cui_state_background_for_control(cui_context *ui, cui_id id,
                                 const cui_state_background_snapshot *backgrounds, bool checked,
                                 bool disabled, bool hide_focus) {
    if (!backgrounds || !backgrounds->present)
        return NULL;
    cui_interaction state = cui_interaction_state(ui, id);
    state.focus_visible &= !hide_focus;
    return cui_state_background_for_state(backgrounds, state, checked, disabled);
}
#endif
