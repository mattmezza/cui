/* SPDX-License-Identifier: MIT */
#ifndef CUI_SCOPED_NUMERIC_INTERNAL_H
#define CUI_SCOPED_NUMERIC_INTERNAL_H
#include "cui/cui.h"

/* A managed surface owns the scope and resize portal it will submit after
 * its ordered reducer. label is the optional automatic title semantic. */
typedef struct {
    cui_id handle, scope, label;
    cui_orientation orientation;
    bool modal, trap_focus;
} cui_core_scoped_numeric_target;

/* Validate the intended scope and claim one Set Value without mounting it.
 * Only for a caller that owns both subsequent scope and handle submission. */
bool cui_core_claim_scoped_set_value(cui_context *, cui_core_scoped_numeric_target, cui_rect,
                                     size_t event_index, double *value);
#endif
