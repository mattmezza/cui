/* SPDX-License-Identifier: MIT */
#ifndef CUI_LIST_SEMANTICS_INTERNAL_H
#define CUI_LIST_SEMANTICS_INTERNAL_H
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

static inline unsigned cui_list_semantic_set_size(size_t count) {
#if SIZE_MAX > UINT_MAX
    if (count > UINT_MAX)
        return 0;
#endif
    return (unsigned)count;
}
#endif
