/* SPDX-License-Identifier: MIT */
#include "cui/cui_clipboard.h"
#include "cui/cui_components.h"

cui_clipboard_result cui_clipboard(cui_context *ui, cui_id id, const cui_theme *theme,
                                   cui_clipboard_state *state, cui_clipboard_options options) {
    cui_design_metrics metrics;
    if (!theme || (options.design_size != CUI_DESIGN_INHERIT &&
                   !cui_design_measure(options.design_size, theme->font_size / 16, &metrics)))
        return (cui_clipboard_result){0};
    cui_clipboard_result result = cui_base_clipboard(ui, id, state, options.copy);
    if (!result.valid)
        return result;
    cui_str icon = result.copied ? options.copied_icon : options.copy_icon;
    if (!icon.length)
        icon = result.copied ? cui_string("check") : cui_string("copy");
    const cui_button_options trigger = {
        .variant = CUI_BUTTON_GHOST,
        .size = CUI_CONTROL_XSMALL,
        .design_size = options.design_size,
        .disabled = options.copy.disabled,
        .icon_only = true,
        .icon = icon,
    };
    cui_button_paint(ui, id, theme, (cui_str){0}, trigger);
    if (!cui_frame_sequence(ui))
        return result;
    if (!options.copy.disabled)
        (void)cui_set_cursor(ui, id, CUI_CURSOR_POINTER);
    if (options.tooltip_state && options.tooltip.length) {
        cui_hover_options tooltip = options.tooltip_options;
        tooltip.trigger = id;
        tooltip.dt = cui_frame_delta(ui);
        tooltip.disabled |= options.copy.disabled;
        const cui_str text = result.copied ? cui_string("Copied") : options.tooltip;
        cui_tooltip(ui, id ^ UINT64_C(0xc34785e871ecbb59), theme, options.tooltip_state, text,
                    tooltip);
    }
    return result;
}
