/* SPDX-License-Identifier: MIT */
#ifndef CUI_SYSTEM_FONTS_H
#define CUI_SYSTEM_FONTS_H
#include "cui_text.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct cui_system_fonts cui_system_fonts;
typedef struct cui_system_font_match cui_system_font_match;

typedef enum {
    CUI_SYSTEM_FONT_REQUIRE_FAMILY,
    CUI_SYSTEM_FONT_ALLOW_SUBSTITUTION
} cui_system_font_policy;

typedef struct {
    const char *family;
    cui_text_style style; /* Weight, italic and monospace. */
    cui_system_font_policy policy;
    float weight;        /* OpenType 1..1000, or zero to use style.weight. */
    float width_percent; /* Positive percentage, or zero for normal width. */
} cui_system_font_request;

/* Owned snapshot of the configured system font database. Recreate it to see
 * configuration changes. The current optional provider is Fontconfig. */
cui_system_fonts *cui_system_fonts_create(void);
void cui_system_fonts_destroy(cui_system_fonts *);

/* Resolve an installed UTF-8 family name, weight, italic and monospace request.
 * The style's application family ID and letter spacing do not affect matching.
 * REQUIRE_FAMILY confines nearest-style matching to that family.
 * ALLOW_SUBSTITUTION also supports configured aliases and generic names.
 * Resolve outside frame submission. An owned match survives resolver teardown. */
cui_system_font_match *cui_system_fonts_match(const cui_system_fonts *, cui_system_font_request);
void cui_system_font_match_destroy(cui_system_font_match *);

typedef struct {
    const char *path, *family;
    cui_font_face_index face;
    const cui_font_axis *axes;
    size_t axis_count;
} cui_system_font_source;

/* Borrow strings and coordinates until match destruction. NULL gives an
 * empty source. The family is the selected file's primary Fontconfig family. */
cui_system_font_source cui_system_font_match_source(const cui_system_font_match *);
/* The returned face is independent of the match. Close it with cui_font_close. */
cui_font *cui_system_font_open(const cui_system_font_match *);
/* Register in a CUI style slot with the same ownership and invalidation rules
 * as cui_font_register_style_face. The style remains an application key. */
bool cui_system_font_register(const cui_system_font_match *, cui_font *, cui_text_style);

#ifdef __cplusplus
}
#endif
#endif
