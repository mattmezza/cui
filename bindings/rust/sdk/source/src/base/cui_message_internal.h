/* SPDX-License-Identifier: MIT */
#ifndef CUI_MESSAGE_INTERNAL_H
#define CUI_MESSAGE_INTERNAL_H
#include "cui/cui_message.h"

/* Retire viewport-local interaction while keeping the history model. */
void cui_message_scroller_omit_viewport(cui_message_scroller_state *);

#endif
