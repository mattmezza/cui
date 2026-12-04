/* SPDX-License-Identifier: MIT */
#ifndef CUI_MESSAGE_INTERNAL_H
#define CUI_MESSAGE_INTERNAL_H
#include "cui/cui_message.h"

/* Only the styled path has a viewport whose descendants can request reveal. */
cui_message_scroller_result cui_message_private_scroller(cui_context *, cui_id,
                                                         cui_message_scroller_state *,
                                                         cui_message_scroller_options, bool);

/* Retire viewport-local interaction while keeping the history model. */
void cui_message_scroller_omit_viewport(cui_message_scroller_state *);

#endif
