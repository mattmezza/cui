/* SPDX-License-Identifier: MIT */
#ifndef SETTINGS_ALERT_DESCRIPTION_EXAMPLE_H
#define SETTINGS_ALERT_DESCRIPTION_EXAMPLE_H

#include "cui/cui_settings_events.h"
#include "cui/cui_text_view.h"

typedef struct {
    cui_text_view_state text;
    char source[128], rendered[128];
    cui_text_view_mapping mapping[128];
    cui_text_view_span spans[16];
    cui_text_view_block blocks[8];
    cui_text_view_glyph glyphs[128];
} settings_alert_description;

/* Keep this workspace at a stable address. Parse once, before submitting Settings. */
static inline bool settings_alert_description_init(settings_alert_description *doc) {
    cui_text_view_workspace workspace = {
        .source = doc->source,
        .source_capacity = sizeof doc->source,
        .rendered = doc->rendered,
        .rendered_capacity = sizeof doc->rendered,
        .mapping = doc->mapping,
        .mapping_capacity = sizeof doc->mapping / sizeof doc->mapping[0],
        .spans = doc->spans,
        .span_capacity = sizeof doc->spans / sizeof doc->spans[0],
        .blocks = doc->blocks,
        .block_capacity = sizeof doc->blocks / sizeof doc->blocks[0],
        .glyphs = doc->glyphs,
        .glyph_capacity = sizeof doc->glyphs / sizeof doc->glyphs[0]};
    return cui_text_view_init(&doc->text, workspace, CUI_TEXT_VIEW_MARKDOWN) &&
           cui_text_view_set_text(&doc->text,
                                  cui_string("Receive updates by **email** in your `inbox`.")) ==
               CUI_TEXT_VIEW_OK;
}

static inline bool settings_alert_description_render(cui_context *ui, cui_id id,
                                                     const cui_theme *theme,
                                                     const cui_settings_description_context *place,
                                                     void *user) {
    /* This example attaches to the first item on the first page. That item uses
       .vertical = true and a plain .description for search and fallback. */
    if (place->item.page || place->item.group || place->item.item || !place->item.vertical ||
        place->width < 1)
        return false;
    settings_alert_description *doc = user;
    cui_text_view_style style = cui_text_view_style_from_theme(theme);
    style.font_size = theme->font_size;
    style.line_height = style.font_size * 1.618033988749895f;
    /* Static text remains readable in a disabled row. This document has no controls. */
    return cui_text_view(
        ui, id, theme, &doc->text,
        (cui_text_view_options){.width = place->width, .custom_style = true, .style = style});
}

/* Call inside the frame after successful initialization. Pass NULL to use plain text. */
static inline cui_settings_event_result
settings_alerts(cui_context *ui, cui_id id, const cui_theme *theme, const cui_setting_page *pages,
                size_t page_count, cui_settings_state *state, cui_settings_options options,
                settings_alert_description *doc, cui_settings_handler handler) {
    cui_settings_content content = {doc ? settings_alert_description_render : NULL, doc};
    return cui_settings_with_content(ui, id, theme, pages, page_count, state, options, content,
                                     handler);
}
#endif
