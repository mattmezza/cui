/* SPDX-License-Identifier: MIT */
#ifndef CUI_EDIT_HISTORY_INTERNAL_H
#define CUI_EDIT_HISTORY_INTERNAL_H

#include "cui/cui_edit.h"

/* Use the current text and selection as the first snapshot of a new history. */
void cui_edit_rebase_history_internal(cui_edit *edit);

#endif
