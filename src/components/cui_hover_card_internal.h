/* SPDX-License-Identifier: MIT */
#ifndef CUI_HOVER_CARD_INTERNAL_H
#define CUI_HOVER_CARD_INTERNAL_H
#include "cui/cui_content.h"
#include "cui/cui_surface.h"

/* Borrowed during submission. Keep the standalone content implementation
 * independent of the Surface implementation. */
typedef struct {
    cui_popover_position position;
    bool (*resolve)(cui_rect, cui_size, cui_rect, float, cui_popover_position, cui_rect *);
} cui_hover_card_placement;

typedef enum {
    CUI_HOVER_CARD_UNSCOPED,
    CUI_HOVER_CARD_FOCUS_SCOPE,
    CUI_HOVER_CARD_ROUTED_SCOPE
} cui_hover_card_scope;

bool cui_content_hover_escape(cui_context *, cui_id, const cui_event *, size_t,
                              cui_hover_card_scope);
bool cui_content_tooltip(cui_context *, cui_id, const cui_theme *, cui_hover_state *, cui_str,
                         cui_hover_options, cui_text_defaults_v2);
bool cui_content_begin_hover_card_model(cui_context *, cui_id, const cui_theme *, cui_hover_state *,
                                        cui_str, cui_hover_options, bool, const cui_popover_style *,
                                        bool, const cui_hover_card_placement *,
                                        cui_hover_card_scope);
#endif
