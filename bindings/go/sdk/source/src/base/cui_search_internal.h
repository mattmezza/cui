/* SPDX-License-Identifier: MIT */
#ifndef CUI_SEARCH_INTERNAL_H
#define CUI_SEARCH_INTERNAL_H
#include "../core/cui_utf8_internal.h"
#include "cui/cui.h"
#include "cui_command_unicode.inc"
#include <string.h>

enum { CUI_SEARCH_CASED = 1, CUI_SEARCH_CASE_IGNORABLE = 2, CUI_SEARCH_SPACE = 4 };

static inline unsigned cui_search_scalar_properties(uint32_t scalar) {
    if (scalar < 128)
        return cui_command_ascii_properties[scalar];
    size_t lo = 0, hi = sizeof cui_command_properties / sizeof cui_command_properties[0];
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (scalar < cui_command_properties[mid].first)
            hi = mid;
        else if (scalar > cui_command_properties[mid].last)
            lo = mid + 1;
        else
            return cui_command_properties[mid].flags;
    }
    return 0;
}
static inline cui_str cui_search_trim(cui_str q) {
    size_t width;
    uint32_t scalar;
    while (cui_utf8_decode((const unsigned char *)q.data, q.length, &width, &scalar) &&
           (cui_search_scalar_properties(scalar) & CUI_SEARCH_SPACE)) {
        q.data += width;
        q.length -= width;
    }
    while (q.length) {
        size_t at = q.length - 1;
        while (at && q.length - at < 4 && ((unsigned char)q.data[at] & 0xc0u) == 0x80u)
            --at;
        if (!cui_utf8_decode((const unsigned char *)q.data + at, q.length - at, &width, &scalar) ||
            width != q.length - at || !(cui_search_scalar_properties(scalar) & CUI_SEARCH_SPACE))
            break;
        q.length = at;
    }
    return q;
}
static inline uint32_t cui_search_ascii_lower(uint32_t scalar) {
    return scalar >= 'A' && scalar <= 'Z' ? scalar + ('a' - 'A') : scalar;
}
static inline uint32_t cui_search_simple_lower(uint32_t scalar) {
    if (scalar < 128)
        return cui_search_ascii_lower(scalar);
    size_t lo = 0, hi = sizeof cui_command_lowercase / sizeof cui_command_lowercase[0];
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (scalar < cui_command_lowercase[mid].first)
            hi = mid;
        else if (scalar > cui_command_lowercase[mid].last)
            lo = mid + 1;
        else if ((scalar - cui_command_lowercase[mid].first) % cui_command_lowercase[mid].step == 0)
            return (uint32_t)((int32_t)scalar + cui_command_lowercase[mid].delta);
        else
            break;
    }
    return scalar;
}
static inline uint32_t cui_search_take_scalar(cui_str *s) {
    const unsigned char *data = (const unsigned char *)s->data;
    size_t width;
    uint32_t scalar;
    if (!cui_utf8_decode(data, s->length, &width, &scalar)) {
        /* Keep malformed bytes distinct from valid scalars and from each other. */
        scalar = 0x110000u + data[0];
        width = 1;
    }
    s->data += width;
    s->length -= width;
    return scalar;
}

static inline bool cui_search_is_typeahead(const cui_event *event) {
    return event->type == CUI_EVENT_TEXT ||
           (event->type == CUI_EVENT_KEY_DOWN && event->text[0] && event->key != CUI_KEY_SPACE &&
            !(event->modifiers & ~CUI_MOD_SHIFT) && !event->ime_composing &&
            !event->prefer_character_input);
}
static inline cui_str cui_search_event_text(const cui_event *event) {
    if (event->type == CUI_EVENT_TEXT && event->text_data)
        return (cui_str){event->text_data, event->text_length};
    size_t length = 0;
    while (length < sizeof(event->text) && event->text[length])
        ++length;
    return (cui_str){event->text, length};
}
static inline uint32_t cui_search_prefix_next(cui_str *text) {
    uint32_t scalar = cui_search_simple_lower(cui_search_take_scalar(text));
    /* A typed prefix can end before the label's sigma context is known. */
    return scalar == 0x3c2 ? 0x3c3 : scalar;
}
static inline bool cui_search_has_prefix(cui_str text, cui_str prefix) {
    if (!text.data)
        return false;
    while (prefix.length) {
        if (!text.length || cui_search_prefix_next(&text) != cui_search_prefix_next(&prefix))
            return false;
    }
    return true;
}
static inline bool cui_search_repeated_scalar(cui_str previous, cui_str input) {
    return previous.length && input.length &&
           cui_search_prefix_next(&previous) == cui_search_prefix_next(&input) &&
           !previous.length && !input.length;
}

typedef struct {
    cui_str remaining;
    uint32_t pending;
    bool preceded_by_cased;
} cui_search_lowercase_cursor;

static inline bool cui_search_cased_after(cui_str remaining) {
    while (remaining.length) {
        unsigned flags = cui_search_scalar_properties(cui_search_take_scalar(&remaining));
        if (!(flags & CUI_SEARCH_CASE_IGNORABLE))
            return (flags & CUI_SEARCH_CASED) != 0;
    }
    return false;
}
static inline uint32_t cui_search_lower_next(cui_search_lowercase_cursor *cursor) {
    if (cursor->pending) {
        uint32_t scalar = cursor->pending;
        cursor->pending = 0;
        return scalar;
    }
    uint32_t scalar = cui_search_take_scalar(&cursor->remaining);
    unsigned props = cui_search_scalar_properties(scalar);
    bool final_sigma =
        scalar == 0x3a3 && cursor->preceded_by_cased && !cui_search_cased_after(cursor->remaining);
    if (!(props & CUI_SEARCH_CASE_IGNORABLE))
        cursor->preceded_by_cased = (props & CUI_SEARCH_CASED) != 0;
    if (final_sigma)
        return 0x3c2;
    if (scalar == 0x130) {
        cursor->pending = 0x307;
        return 'i';
    }
    return cui_search_simple_lower(scalar);
}
static inline bool cui_search_lower_has_next(cui_search_lowercase_cursor cursor) {
    return cursor.remaining.length || cursor.pending;
}
static inline bool cui_search_is_ascii(cui_str text) {
    uint64_t block;
    while (text.length >= sizeof block) {
        memcpy(&block, text.data, sizeof block);
        if (block & UINT64_C(0x8080808080808080))
            return false;
        text.data += sizeof block;
        text.length -= sizeof block;
    }
    for (size_t at = 0; at < text.length; ++at)
        if ((unsigned char)text.data[at] >= 128)
            return false;
    return true;
}
static inline bool cui_search_contains_ascii_folded_bytes(cui_str s, cui_str q) {
    if (!q.length)
        return true;
    if (s.length < q.length)
        return false;
    uint32_t first = cui_search_ascii_lower((unsigned char)q.data[0]);
    for (size_t at = 0; at <= s.length - q.length; ++at) {
        if (cui_search_ascii_lower((unsigned char)s.data[at]) != first)
            continue;
        size_t j = 1;
        while (j < q.length && cui_search_ascii_lower((unsigned char)s.data[at + j]) ==
                                   cui_search_ascii_lower((unsigned char)q.data[j]))
            ++j;
        if (j == q.length)
            return true;
    }
    return false;
}
static inline bool cui_search_contains(cui_str s, cui_str q, bool ascii_query) {
    if (!q.length)
        return true;
    if (s.length && !s.data)
        return false;
    if (ascii_query && cui_search_is_ascii(s))
        return cui_search_contains_ascii_folded_bytes(s, q);
    /* Copy cursors, so each candidate keeps its full-string casing context and may start
       within a lowercase expansion. No proportional storage or NUL terminators are required. */
    cui_search_lowercase_cursor needle = {.remaining = q};
    uint32_t first = cui_search_lower_next(&needle);
    for (cui_search_lowercase_cursor text = {.remaining = s}; cui_search_lower_has_next(text);) {
        if (cui_search_lower_next(&text) != first)
            continue;
        cui_search_lowercase_cursor rest = text, query = needle;
        for (;;) {
            if (!cui_search_lower_has_next(query))
                return true;
            if (!cui_search_lower_has_next(rest) ||
                cui_search_lower_next(&query) != cui_search_lower_next(&rest))
                break;
        }
    }
    return false;
}
#endif
