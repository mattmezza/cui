/* SPDX-License-Identifier: MIT */
#ifndef CUI_DOCK_RESTORE_INTERNAL_H
#define CUI_DOCK_RESTORE_INTERNAL_H
#include "cui/cui_dock.h"

typedef struct {
    uint64_t saved, current;
} cui_dock_key_remap;

/* Exact roster. NULL keys select legacy numeric restore. */
cui_dock_result cui_dock_restore_mapped_internal(cui_dock *, cui_str, const cui_dock_key_remap *,
                                                 size_t count);

#endif
