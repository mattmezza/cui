/* SPDX-License-Identifier: MIT */
#include "cui/cui_system_fonts.h"
#include <fontconfig/fontconfig.h>
#include <hb.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct cui_system_fonts {
    FcConfig *config;
};

struct cui_system_font_match {
    FcPattern *pattern;
    cui_system_font_source source;
    cui_font_axis axes[CUI_FONT_AXIS_MAX];
};

cui_system_fonts *cui_system_fonts_create(void) {
    cui_system_fonts *fonts = calloc(1, sizeof(*fonts));
    if (!fonts)
        return NULL;
    fonts->config = FcInitLoadConfigAndFonts();
    if (!fonts->config) {
        free(fonts);
        return NULL;
    }
    return fonts;
}

void cui_system_fonts_destroy(cui_system_fonts *fonts) {
    if (!fonts)
        return;
    FcConfigDestroy(fonts->config);
    free(fonts);
}

static bool has_family(FcPattern *font, const FcChar8 *family) {
    FcChar8 *name;
    for (int i = 0; FcPatternGetString(font, FC_FAMILY, i, &name) == FcResultMatch; ++i)
        if (!FcStrCmpIgnoreCase(name, family))
            return true;
    return false;
}

static FcPattern *match_font(FcConfig *config, FcPattern *request, const FcChar8 *family,
                             cui_system_font_policy policy) {
    if (!FcConfigSubstitute(config, request, FcMatchPattern))
        return NULL;
    FcValue variable;
    const bool has_variable_rule =
        FcPatternGet(request, FC_VARIABLE, 0, &variable) == FcResultMatch;
    FcDefaultSubstitute(request);
    /* This renderer can open Fontconfig's resolved variable coordinates. */
    if (!has_variable_rule)
        FcPatternDel(request, FC_VARIABLE);
    FcResult result;
    if (policy == CUI_SYSTEM_FONT_ALLOW_SUBSTITUTION)
        return FcFontMatch(config, request, &result);

    FcFontSet *sorted = FcFontSort(config, request, FcFalse, NULL, &result);
    if (!sorted)
        return NULL;
    FcPattern *match = NULL;
    for (int i = 0; i < sorted->nfont; ++i) {
        if (has_family(sorted->fonts[i], family)) {
            match = FcFontRenderPrepare(config, request, sorted->fonts[i]);
            break;
        }
    }
    FcFontSetDestroy(sorted);
    return match;
}

static bool read_axes(cui_system_font_match *match) {
    FcChar8 *values;
    for (int i = 0;; ++i) {
        const FcResult result = FcPatternGetString(match->pattern, FC_FONT_VARIATIONS, i, &values);
        if (result == FcResultNoId || result == FcResultNoMatch)
            return true;
        if (result != FcResultMatch)
            return false;
        const char *coordinate = (const char *)values;
        while (*coordinate) {
            const char *separator = strchr(coordinate, ',');
            const size_t length = separator ? (size_t)(separator - coordinate) : strlen(coordinate);
            hb_variation_t axis;
            const size_t used = match->source.axis_count;
            if (used == CUI_FONT_AXIS_MAX || !length || length > INT_MAX ||
                !hb_variation_from_string(coordinate, (int)length, &axis) || !axis.tag ||
                !isfinite(axis.value))
                return false;
            for (size_t j = 0; j < used; ++j)
                if (match->axes[j].tag == axis.tag)
                    return false;
            match->axes[used] = (cui_font_axis){.tag = axis.tag, .value = axis.value};
            ++match->source.axis_count;
            if (!separator)
                break;
            coordinate = separator + 1;
        }
    }
}

cui_system_font_match *cui_system_fonts_match(const cui_system_fonts *fonts,
                                              cui_system_font_request query) {
    const cui_text_style style = query.style;
    const float weight = query.weight != 0 ? query.weight : cui_text_weight_number(style.weight);
    if (!fonts || !query.family || !*query.family || !isfinite(weight) || weight < 1 ||
        weight > 1000 || !isfinite(query.width_percent) || query.width_percent < 0 ||
        (query.policy != CUI_SYSTEM_FONT_REQUIRE_FAMILY &&
         query.policy != CUI_SYSTEM_FONT_ALLOW_SUBSTITUTION))
        return NULL;
    FcPattern *request = FcPatternCreate();
    if (!request)
        return NULL;
    const FcChar8 *name = (const FcChar8 *)query.family;
    const bool valid =
        FcPatternAddString(request, FC_FAMILY, name) &&
        FcPatternAddDouble(request, FC_WEIGHT, FcWeightFromOpenTypeDouble(weight)) &&
        (!query.width_percent || FcPatternAddDouble(request, FC_WIDTH, query.width_percent)) &&
        FcPatternAddInteger(request, FC_SLANT, style.italic ? FC_SLANT_ITALIC : FC_SLANT_ROMAN) &&
        (!style.monospace || FcPatternAddInteger(request, FC_SPACING, FC_MONO));
    FcPattern *pattern = valid ? match_font(fonts->config, request, name, query.policy) : NULL;
    FcPatternDestroy(request);
    if (!pattern)
        return NULL;

    FcChar8 *path, *matched_family;
    int index;
    if (FcPatternGetString(pattern, FC_FILE, 0, &path) != FcResultMatch || !*path ||
        FcPatternGetString(pattern, FC_FAMILY, 0, &matched_family) != FcResultMatch ||
        !*matched_family || FcPatternGetInteger(pattern, FC_INDEX, 0, &index) != FcResultMatch ||
        index < 0) {
        FcPatternDestroy(pattern);
        return NULL;
    }
    cui_system_font_match *match = calloc(1, sizeof(*match));
    if (!match) {
        FcPatternDestroy(pattern);
        return NULL;
    }
    const uint32_t selection = (uint32_t)index;
    match->pattern = pattern;
    match->source =
        (cui_system_font_source){.path = (const char *)path,
                                 .family = (const char *)matched_family,
                                 .face = {(uint16_t)selection, (uint16_t)(selection >> 16)}};
    if (!read_axes(match)) {
        cui_system_font_match_destroy(match);
        return NULL;
    }
    if (match->source.axis_count)
        match->source.axes = match->axes;
    return match;
}

void cui_system_font_match_destroy(cui_system_font_match *match) {
    if (!match)
        return;
    FcPatternDestroy(match->pattern);
    free(match);
}

cui_system_font_source cui_system_font_match_source(const cui_system_font_match *match) {
    return match ? match->source : (cui_system_font_source){0};
}

cui_font *cui_system_font_open(const cui_system_font_match *match) {
    if (!match)
        return NULL;
    const cui_system_font_source *source = &match->source;
    return cui_font_open_face(source->path, source->face, source->axes, source->axis_count);
}

bool cui_system_font_register(const cui_system_font_match *match, cui_font *font,
                              cui_text_style style) {
    if (!match)
        return false;
    const cui_system_font_source *source = &match->source;
    return cui_font_register_style_face(font, style, source->path, source->face, source->axes,
                                        source->axis_count);
}
