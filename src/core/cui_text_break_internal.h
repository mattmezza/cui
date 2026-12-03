/* SPDX-License-Identifier: MIT */
#ifndef CUI_TEXT_BREAK_INTERNAL_H
#define CUI_TEXT_BREAK_INTERNAL_H
#include <stdbool.h>
#include <stdint.h>

static inline bool cui_text_paragraph_separator(uint32_t scalar) {
    return scalar == '\n' || scalar == '\r' || scalar == 0x85 || scalar == 0x2029 ||
           (scalar >= 0x1c && scalar <= 0x1e);
}

/* U+2028 starts a visual line within the same bidi paragraph. */
static inline bool cui_text_line_separator(uint32_t scalar) {
    return scalar == 0x2028 || cui_text_paragraph_separator(scalar);
}
#endif
