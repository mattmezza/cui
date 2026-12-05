/* SPDX-License-Identifier: MIT */
#include "cui/cui_content.h"
#include "../core/cui_prepaint_bounds_internal.h"
#include "../core/cui_text_paint_internal.h"
#include "cui/cui_avatar_events.h"
#include "cui/cui_components.h"
#include "cui/cui_hover_events.h"
#include "cui/cui_icon.h"
#include "cui_avatar_layout_internal.h"
#include "cui_control_width_internal.h"
#include "cui_hover_card_internal.h"
#include "cui_icon_presentation_internal.h"
#include "cui_text_defaults_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static float cui_content_positive(float value, float fallback) {
    return isfinite(value) && value > 0 ? value : fallback;
}
static cui_color cui_content_blend(cui_color a, cui_color b, float amount) {
    return (cui_color){(uint8_t)(a.r + (b.r - a.r) * amount), (uint8_t)(a.g + (b.g - a.g) * amount),
                       (uint8_t)(a.b + (b.b - a.b) * amount),
                       (uint8_t)(a.a + (b.a - a.a) * amount)};
}
static void cui_content_semantic(cui_context *ui, cui_id id, cui_role role, cui_str name,
                                 bool disabled, bool checked, float value) {
    cui_interact(ui, id, role, name, disabled, checked, value);
    cui_set_tab_stop(ui, id, false);
}
static cui_id cui_content_child(cui_id id, unsigned index) {
    return id ^ (UINT64_C(0x874e65fa19c80721) + UINT64_C(0x9e3779b97f4a7c15) * index);
}

static cui_control_label_type cui_content_status_type(cui_context *ui, cui_text_defaults_v2 type,
                                                      float size) {
    if (type.fields & ~CUI_TEXT_DEFAULT_COLOR)
        return cui_control_label_typography(ui, type, size, 0, false);
    return (cui_control_label_type){.size = size};
}

static void cui_content_status_text(cui_context *ui, cui_str text, float size, cui_color accent,
                                    cui_text_defaults_v2 type) {
    const cui_control_label_type label = cui_content_status_type(ui, type, size);
    cui_text_ex(ui, text, label.size, accent, label.line_height, label.style);
}

static const struct {
    const char *caption, *icon;
} cui_alert_severity[] = {
    [CUI_ALERT_INFO] = {"Information", "info"},
    [CUI_ALERT_SUCCESS] = {"Success", "circle-check"},
    [CUI_ALERT_WARNING] = {"Warning", "triangle-alert"},
    [CUI_ALERT_ERROR] = {"Error", "circle-alert"},
    [CUI_ALERT_DEFAULT] = {NULL, "info"},
};

static float cui_alert_font_size(const cui_theme *theme, cui_text_defaults_v2 type) {
    return cui_content_positive(type.font_size, theme->font_size);
}

bool cui_alert_measure_text(cui_context *ui, const cui_theme *theme, cui_alert_options options,
                            cui_text_defaults_v2 type, float available, float *preferred,
                            float *height) {
    if (height && available <= 0)
        return false;
    const float size = cui_alert_font_size(theme, type);
    const float padding = truncf(theme->padding), gap = truncf(theme->gap);
    const cui_str caption = cui_string(cui_alert_severity[options.kind].caption);
    const cui_str texts[] = {caption, options.title, options.message};
    const cui_control_label_type caption_type = cui_content_status_type(ui, type, size * .8f);
    const cui_control_label_type body_type = cui_content_status_type(ui, type, size);
    const bool tracked = body_type.style.letter_spacing != 0;
    cui_size icon = {0};
    const cui_str icon_name = cui_string(cui_alert_severity[options.kind].icon);
    if (cui_icon_query(icon_name) != CUI_ICON_UNKNOWN)
        (void)cui_icon_resolve_extent(
            theme, (cui_icon_options){.size = CUI_ICON_CUSTOM, .custom_size = size}, 0, &icon);
    const float caption_inset = icon.width + (icon.width > 0 && caption.length ? gap : 0);
    float natural = caption_inset, minimum = caption_inset;
    for (size_t i = 0; i < sizeof texts / sizeof *texts; ++i) {
        if (!texts[i].length)
            continue;
        const cui_control_label_type label = i == 0 ? caption_type : body_type;
        const float inset = i == 0 ? caption_inset : 0;
        float width = 0, smallest = 0;
        if (tracked) {
            if (preferred &&
                !cui_core_preferred_paragraph_width(ui, texts[i], label.size, label.line_height,
                                                    label.style, true, &width))
                return false;
        } else if (!cui_core_fitting_text_widths(ui, texts[i], label.size, label.line_height,
                                                 label.style, &width, &smallest)) {
            return false;
        }
        natural = fmaxf(natural, inset + width);
        minimum = fmaxf(minimum, inset + smallest);
    }
    if (preferred)
        *preferred = natural + 2 * padding;
    if (!height)
        return true;
    /* The fitted Alert can exceed its available width when a stock text box
     * has a wider unbreakable word. Other text receives that same inner width. */
    const float inner = fmaxf(minimum, available - 2 * padding);
    float content = icon.height;
    for (size_t i = 0; i < sizeof texts / sizeof *texts; ++i) {
        if (!texts[i].length)
            continue;
        const cui_control_label_type label = i == 0 ? caption_type : body_type;
        const float width = fmaxf(FLT_MIN, inner - (i == 0 ? caption_inset : 0));
        float row;
        const bool measured =
            tracked
                ? cui_core_measure_paragraph_height(ui, texts[i], label.size, label.line_height,
                                                    label.style, CUI_TEXT_WRAP_WORDS, width, &row)
                : cui_core_measure_fitting_text_height(ui, texts[i], label.size, label.line_height,
                                                       label.style, width, &row);
        if (!measured)
            return false;
        content = i == 0 ? fmaxf(content, row) : content + gap + row;
    }
    *height = content + 2 * padding;
    return isfinite(*height);
}

cui_id cui_bubble_part_id(cui_id id, cui_bubble_part part) {
    if (!id)
        return 0;
    switch (part) {
    case CUI_BUBBLE_PART_SURFACE:
        return cui_content_child(id, 3);
    case CUI_BUBBLE_PART_REACTIONS:
        return cui_content_child(id, 5);
    default:
        return 0;
    }
}
bool cui_alert(cui_context *ui, cui_id id, const cui_theme *t, cui_alert_options o) {
    if (!ui || !t || o.kind < CUI_ALERT_INFO || o.kind > CUI_ALERT_DEFAULT ||
        (o.visible && !*o.visible))
        return false;
    float scale = cui_content_positive(o.scale, 1);
    const cui_text_defaults_v2 type = cui_get_text_defaults_v2(ui);
    const float base_size = cui_alert_font_size(t, type);
    const float size = base_size * scale;
    const float caption_size = base_size * .8f * scale;
    cui_color accent = o.kind == CUI_ALERT_ERROR     ? t->danger
                       : o.kind == CUI_ALERT_SUCCESS ? t->success
                       : o.kind == CUI_ALERT_WARNING ? t->warning
                       : o.kind == CUI_ALERT_DEFAULT ? t->text
                                                     : t->info;
    cui_begin_box(ui, id,
                  (cui_box){.width = o.width > 0 ? o.width : 0,
                            .padding = t->padding * scale,
                            .gap = t->gap * scale,
                            .radius = o.banner ? 0 : t->radius,
                            .border = o.kind == CUI_ALERT_DEFAULT ? t->border : accent,
                            .border_width = o.banner ? 0 : 1,
                            .background = o.kind == CUI_ALERT_DEFAULT
                                              ? t->background
                                              : cui_content_blend(t->surface, accent, .1f)});
    cui_content_semantic(ui, id, CUI_ROLE_ALERT,
                         o.accessible_name.length ? o.accessible_name
                         : o.message.length       ? o.message
                                                  : o.title,
                         false, false, 0);
    cui_begin_box(ui, cui_content_child(id, 2),
                  (cui_box){.row = true, .align_y = CUI_ALIGN_CENTER, .gap = t->gap * scale});
    if (o.icon.length)
        cui_content_status_text(ui, o.icon, caption_size, accent, type);
    else {
        const char *name = cui_alert_severity[o.kind].icon;
        cui_icon_named(ui, cui_content_child(id, 3), t,
                       o.icon_name.length ? o.icon_name : cui_string(name),
                       (cui_icon_options){.size = CUI_ICON_CUSTOM,
                                          .custom_size = size,
                                          .custom_color = true,
                                          .color = accent});
    }
    if (o.kind != CUI_ALERT_DEFAULT)
        cui_content_status_text(ui, cui_string(cui_alert_severity[o.kind].caption), caption_size,
                                accent, type);
    cui_end_box(ui);
    if (!o.banner) {
        if (o.title_content)
            o.title_content(ui, t, accent, o.user);
        else if (o.title.length)
            cui_content_status_text(ui, o.title, size, accent, type);
    }
    if (o.content)
        o.content(ui, t, accent, o.user);
    else if (o.message.length)
        cui_content_status_text(ui, o.message, size, accent, type);
    if (o.action)
        o.action(ui, t, accent, o.user);
    bool closed = false;
    if (o.dismissible) {
        closed = cui_button(ui, cui_content_child(id, 1), t, cui_string("Dismiss"), false);
        if (closed && o.visible)
            *o.visible = false;
    }
    cui_end_box(ui);
    return closed;
}
void cui_avatar(cui_context *ui, cui_id id, const cui_theme *t, cui_str name, float size) {
    if (!ui || !t)
        return;
    if (!id) {
        cui_diagnostic diagnostic = {.error = CUI_ERROR_INVALID_ACTION,
                                     .detail = CUI_DIAGNOSTIC_ZERO_ID,
                                     .operation = "cui_avatar",
                                     .id = id};
        cui_report_diagnostic(ui, &diagnostic);
        return;
    }
    size = cui_content_positive(size, 48);
    char initials[9];
    size_t n = cui_avatar_initials(name, initials);
    cui_begin_box(ui, id,
                  (cui_box){.width = size,
                            .height = size,
                            .radius = size / 2,
                            .align_x = CUI_ALIGN_CENTER,
                            .align_y = CUI_ALIGN_CENTER,
                            .background = t->primary,
                            .border = t->border,
                            .border_width = 1});
    cui_content_semantic(ui, id, CUI_ROLE_IMAGE, name.length ? name : cui_string("Anonymous"),
                         false, false, 0);
    cui_text(ui, (cui_str){initials, n}, size * .38f, t->on_primary);
    cui_end_box(ui);
}
bool cui_avatar_image_init(cui_avatar_image *s, unsigned char *storage, size_t capacity,
                           unsigned diameter) {
    if (!s || !storage || !diameter || diameter > 512 || capacity < (size_t)diameter * diameter * 4)
        return false;
    *s = (cui_avatar_image){.storage = storage, .capacity = capacity, .diameter = diameter};
    return true;
}
bool cui_avatar_image_prepare(cui_avatar_image *s, cui_bitmap source) {
    if (!s || !s->storage || !s->diameter || s->diameter > 512 ||
        s->capacity < (size_t)s->diameter * s->diameter * 4 || !cui_bitmap_valid(source) ||
        source.width > 16384 || source.height > 16384)
        return false;
    size_t source_bytes = source.stride * source.height;
    uintptr_t a = (uintptr_t)s->storage, b = (uintptr_t)source.pixels;
    size_t bytes = (size_t)s->diameter * s->diameter * 4;
    if ((a >= b && a - b < source_bytes) || (b >= a && b - a < bytes))
        return false;
    if (s->ready && s->source.pixels == source.pixels && s->source.width == source.width &&
        s->source.height == source.height && s->source.stride == source.stride &&
        s->source.revision == source.revision)
        return true;
    double extent = fmin(source.width, source.height), scale = extent / s->diameter;
    double radius = s->diameter * .5;
    for (unsigned y = 0; y < s->diameter; y++)
        for (unsigned x = 0; x < s->diameter; x++) {
            double sx = fmax(
                0, fmin(source.width - 1, (x + .5) * scale + (source.width - extent) * .5 - .5));
            double sy = fmax(
                0, fmin(source.height - 1, (y + .5) * scale + (source.height - extent) * .5 - .5));
            unsigned x0 = (unsigned)sx, y0 = (unsigned)sy;
            unsigned x1 = x0 + 1 < source.width ? x0 + 1 : x0,
                     y1 = y0 + 1 < source.height ? y0 + 1 : y0;
            double fx = sx - x0, fy = sy - y0;
            double coverage =
                fmax(0, fmin(1, radius + .5 - hypot(x + .5 - radius, y + .5 - radius)));
            unsigned char *out = s->storage + ((size_t)y * s->diameter + x) * 4;
            for (unsigned c = 0; c < 4; c++) {
                double top = source.pixels[(size_t)y0 * source.stride + x0 * 4 + c] * (1 - fx) +
                             source.pixels[(size_t)y0 * source.stride + x1 * 4 + c] * fx;
                double bottom = source.pixels[(size_t)y1 * source.stride + x0 * 4 + c] * (1 - fx) +
                                source.pixels[(size_t)y1 * source.stride + x1 * 4 + c] * fx;
                out[c] = (unsigned char)floor(
                    (top * (1 - fy) + bottom * fy) * (c == 3 ? coverage : 1) + .5);
            }
        }
    uint64_t revision = s->bitmap.revision + 1;
    s->bitmap = (cui_bitmap){s->storage, s->diameter, s->diameter, s->diameter * 4,
                             revision ? revision : 1};
    s->source = source;
    s->ready = true;
    return true;
}
bool cui_avatar_measure(cui_design_size size, float rem, cui_avatar_metrics *out) {
    cui_design_metrics shared;
    if (!out || !isfinite(rem) || rem <= 0 || rem > 512 || !cui_design_measure(size, 1, &shared))
        return false;
    float scale = rem / 16;
    float diameter = size == CUI_DESIGN_XS                              ? 16
                     : size == CUI_DESIGN_SM                            ? 24
                     : size == CUI_DESIGN_BASE || size == CUI_DESIGN_MD ? 48
                     : size == CUI_DESIGN_LG                            ? 80
                                                                        : shared.control_height * 2;
    float text = size == CUI_DESIGN_XS                              ? 10.4f
                 : size == CUI_DESIGN_SM                            ? 12
                 : size == CUI_DESIGN_BASE || size == CUI_DESIGN_MD ? 14
                 : size == CUI_DESIGN_LG ? 30
                                         : shared.font_size * (30.f / 18.f);
    scale = fminf(scale, 512 / diameter);
    *out = (cui_avatar_metrics){.diameter = fminf(diameter * scale, 512),
                                .font_size = text * scale,
                                .text_style = {.weight = size >= CUI_DESIGN_LG
                                                             ? CUI_TEXT_WEIGHT_SEMIBOLD
                                                             : CUI_TEXT_WEIGHT_NORMAL}};
    return true;
}
bool cui_avatar_resolve_metrics(cui_avatar_options options, cui_avatar_metrics *out) {
    if (cui_avatar_measure(options.design_size, options.rem_size == 0 ? 16 : options.rem_size, out))
        return true;
    *out = (cui_avatar_metrics){.diameter = fminf(cui_content_positive(options.size, 48), 512)};
    return false;
}
static uint8_t cui_avatar_channel(double linear) {
    double srgb = linear <= .0031308 ? linear * 12.92 : 1.055 * pow(linear, 1 / 2.4) - .055;
    return (uint8_t)floor(fmax(0, fmin(1, srgb)) * 255 + .5);
}
static cui_color cui_avatar_oklch(double light, double chroma, unsigned hue) {
    double angle = hue * (3.14159265358979323846 / 6);
    double a = chroma * cos(angle), b = chroma * sin(angle);
    double l = light + .3963377774 * a + .2158037573 * b;
    double m = light - .1055613458 * a - .0638541728 * b;
    double n = light - .0894841775 * a - 1.2914855480 * b;
    l = l * l * l;
    m = m * m * m;
    n = n * n * n;
    return (cui_color){cui_avatar_channel(4.0767416621 * l - 3.3077115913 * m + .2309699292 * n),
                       cui_avatar_channel(-1.2684380046 * l + 2.6097574011 * m - .3413193965 * n),
                       cui_avatar_channel(-.0041960863 * l - .7034186147 * m + 1.7076147010 * n),
                       255};
}
bool cui_avatar_identity(cui_str name, bool dark, bool custom_hue, unsigned hue,
                         cui_avatar_palette *out) {
    if (!out || (custom_hue && hue >= 12))
        return false;
    if (!custom_hue) {
        char initials[9];
        size_t length = cui_avatar_initials(name, initials);
        uint32_t hash = UINT32_C(2166136261);
        for (size_t i = 0; i < length; i++)
            hash = (hash ^ (unsigned char)initials[i]) * UINT32_C(16777619);
        hue = hash % 12;
    }
    *out = dark ? (cui_avatar_palette){cui_avatar_oklch(.30, .05, hue),
                                       cui_avatar_oklch(.82, .11, hue),
                                       cui_avatar_oklch(.36, .06, hue)}
                : (cui_avatar_palette){cui_avatar_oklch(.97, .032, hue),
                                       cui_avatar_oklch(.50, .145, hue),
                                       cui_avatar_oklch(.89, .05, hue)};
    return true;
}
static bool cui_avatar_private_submit(cui_context *ui, cui_id id, const cui_theme *t, cui_str name,
                                      cui_avatar_options o,
                                      cui_component_activation_handler handler,
                                      cui_component_action_result *result) {
    if (!ui || !t)
        return false;
    if (!id) {
        cui_diagnostic diagnostic = {.error = CUI_ERROR_INVALID_ACTION,
                                     .detail = CUI_DIAGNOSTIC_ZERO_ID,
                                     .operation = "cui_avatar_ex",
                                     .id = id};
        cui_report_diagnostic(ui, &diagnostic);
        return false;
    }
    cui_avatar_metrics metrics;
    bool variant = cui_avatar_resolve_metrics(o, &metrics);
    float size = metrics.diameter;
    float ring = isfinite(o.ring_width) ? fmaxf(0, fminf(o.ring_width, size * .25f)) : 0;
    bool photo = o.image_state && cui_avatar_image_prepare(o.image_state, o.image);
    cui_avatar_palette palette = {0};
    bool identity =
        !photo && name.length && o.identity_colors &&
        cui_avatar_identity(name, t->dark, o.custom_identity_hue, o.identity_hue, &palette);
    cui_color background = o.custom_background ? o.background
                           : identity          ? palette.background
                                               : t->primary;
    cui_color foreground = o.custom_foreground ? o.foreground
                           : identity          ? palette.foreground
                                               : t->on_primary;
    cui_begin_box(
        ui, id,
        (cui_box){.width = size,
                  .height = size,
                  .fixed_width = true,
                  .fixed_height = true,
                  .radius = size * .5f,
                  .padding = photo ? ring : 0,
                  .align_x = CUI_ALIGN_CENTER,
                  .align_y = CUI_ALIGN_CENTER,
                  .background = photo ? (o.custom_ring ? o.ring : t->surface) : background,
                  .border = cui_focused(ui) == id ? t->primary
                            : identity            ? palette.border
                                                  : t->border,
                  .border_width = photo ? 0 : 1});
    cui_interaction interaction =
        cui_interact(ui, id, o.interactive ? CUI_ROLE_BUTTON : CUI_ROLE_IMAGE,
                     name.length ? name : cui_string("Anonymous"), o.disabled, false, 0);
    if (interaction.focus_visible)
        cui_set_outline(ui, 2, t->primary,
                        (cui_corner_radii){size / 2, size / 2, size / 2, size / 2});
    if (photo)
        cui_paint_bitmap(ui, cui_content_child(id, 31),
                         (cui_bitmap_paint){.bitmap = o.image_state->bitmap, .opacity = 1},
                         (cui_box){.width = size - 2 * ring,
                                   .height = size - 2 * ring,
                                   .fixed_width = true,
                                   .fixed_height = true});
    else if (!name.length && o.anonymous_icon) {
        cui_icon_options icon = {.size = CUI_ICON_CUSTOM,
                                 .custom_size = size * .6f,
                                 .custom_color = true,
                                 .color = foreground,
                                 .decorative = true};
        if (o.placeholder)
            cui_icon(ui, cui_content_child(id, 32), t, o.placeholder, icon);
        else
            cui_icon_named(ui, cui_content_child(id, 32), t,
                           o.placeholder_name.length ? o.placeholder_name : cui_string("user"),
                           icon);
    } else {
        char initials[9];
        size_t n = cui_avatar_initials(name, initials);
        cui_text_ex(ui, (cui_str){initials, n}, variant ? metrics.font_size : size * .38f,
                    foreground, 0, metrics.text_style);
    }
    cui_end_box(ui);
    size_t count;
    const cui_semantic *items = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; i++)
        if (items[i].id == id) {
            cui_semantic_details d = items[i].details;
            d.pointer_activatable = o.interactive;
            d.focusable = o.interactive;
            d.no_focus = !o.interactive;
            cui_set_semantic_details(ui, id, d);
            cui_set_tab_stop(ui, id, o.interactive);
            if (o.interactive)
                cui_set_cursor(ui, id, o.disabled ? CUI_CURSOR_NOT_ALLOWED : CUI_CURSOR_POINTER);
            break;
        }
    bool activated = false;
    size_t n;
    cui_frame_events(ui, &n);
    for (size_t i = 0; i < n; i++)
        if (o.interactive && !o.disabled && !cui_event_consumed(ui, i) &&
            cui_event_activation(ui, i) == id) {
            cui_component_event_metadata event;
            bool observe = result && result->submitted;
            if (observe) {
                cui_activation_snapshot snapshot;
                if (!cui_event_activation_snapshot(ui, i, &snapshot) || snapshot.target != id ||
                    !cui_component_event_from_activation(&event, CUI_COMPONENT_EVENT_ACTIVATE,
                                                         &snapshot)) {
                    (void)cui_component_event_init(&event, CUI_COMPONENT_EVENT_ACTIVATE, id,
                                                   CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
                    event.frame_sequence = cui_frame_sequence(ui);
                    event.flags = CUI_COMPONENT_EVENT_HAS_FRAME;
                }
            }
            cui_consume_event(ui, i);
            activated = true;
            if (observe) {
                cui_control_events_private_increment(&result->activation_count,
                                                     &result->count_overflow);
                if (handler.callback)
                    handler.callback(handler.user, &event);
            }
        }
    return activated;
}
bool cui_avatar_ex(cui_context *ui, cui_id id, const cui_theme *t, cui_str name,
                   cui_avatar_options options) {
    return cui_avatar_private_submit(ui, id, t, name, options,
                                     (cui_component_activation_handler){0}, NULL);
}
cui_component_action_result cui_avatar_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                              cui_str name, cui_avatar_options options,
                                              cui_component_activation_handler handler) {
    cui_component_action_result result = {0};
    if (!ui || !id || !theme || (name.length && !name.data))
        return result;
    result.valid = true;
    result.submitted = cui_frame_paint_enabled(ui) && cui_frame_sequence(ui) != 0;
    (void)cui_avatar_private_submit(ui, id, theme, name, options, handler, &result);
    return result;
}
typedef struct {
    cui_id id;
    size_t index;
    uint64_t key;
    cui_avatar_stack_handler handler;
} cui_avatar_private_stack_forward;
static void cui_avatar_private_stack_activate(void *user,
                                              const cui_component_event_metadata *event) {
    cui_avatar_private_stack_forward *forward = user;
    cui_avatar_stack_activation activation = {
        .event = *event, .index = forward->index, .key = forward->key};
    activation.event.target = forward->id;
    forward->handler.callback(forward->handler.user, &activation);
}
static size_t cui_avatar_private_stack_submit(cui_context *ui, cui_id id, const cui_theme *t,
                                              const cui_avatar_item *items, size_t count,
                                              cui_avatar_stack_options o,
                                              cui_avatar_stack_handler handler,
                                              cui_component_action_result *result) {
    if (!ui || !id || !t || !count || count > 64 || !items)
        return SIZE_MAX;
    if (isfinite(o.width) && o.width > 0 && o.width < 1)
        return SIZE_MAX;
    float size = fminf(cui_content_positive(o.size, 48), 512);
    float overlap = cui_content_positive(o.overlap, size * .25f);
    overlap = fminf(overlap, size * .75f);
    float step = size - overlap;
    size_t visible = o.max_visible ? o.max_visible : 3;
    if (visible > count)
        visible = count;
    if (isfinite(o.width) && o.width > 0) {
        size = fminf(size, o.width);
        overlap = fminf(overlap, size * .75f);
        step = size - overlap;
        size_t slots = 1 + (size_t)fminf(64, fmaxf(0, floorf((o.width - size) / step)));
        if (visible + (visible < count ? 1 : 0) > slots)
            visible = count <= slots ? count : slots - 1;
    }
    size_t slots = visible + (visible < count ? 1 : 0);
    float width = size + step * (float)(slots - 1);
    cui_begin_box(
        ui, id,
        (cui_box){.width = width, .height = size, .fixed_width = true, .fixed_height = true});
    cui_content_semantic(ui, id, CUI_ROLE_GROUP, o.name.length ? o.name : cui_string("People"),
                         false, false, 0);
    size_t activated = SIZE_MAX;
    for (size_t i = 0; i < visible; i++) {
        cui_id child = id ^ (UINT64_C(0x7396dacf16000000) +
                             (items[i].key ? items[i].key : i + 1) * UINT64_C(0x9e3779b97f4a7c15));
        cui_begin_absolute_box(ui, cui_content_child(child, 32), (cui_box){0},
                               (cui_rect){step * (float)i, 0, size, size});
        cui_avatar_private_stack_forward forward = {id, i, items[i].key, handler};
        if (cui_avatar_private_submit(
                ui, child, t, items[i].name,
                (cui_avatar_options){.size = size,
                                     .ring_width = o.ring_width,
                                     .image = items[i].image,
                                     .image_state = items[i].image_state,
                                     .custom_ring = true,
                                     .ring = t->background,
                                     .interactive = o.interactive,
                                     .disabled = o.disabled},
                (cui_component_activation_handler){
                    handler.callback ? cui_avatar_private_stack_activate : NULL, &forward},
                result))
            activated = i;
        cui_end_box(ui);
    }
    if (visible < count) {
        char label[48], text[32];
        snprintf(label, sizeof label, "%zu more people", count - visible);
        snprintf(text, sizeof text, "+%zu", count - visible);
        cui_id child = cui_content_child(id, 99);
        cui_begin_absolute_box(ui, child,
                               (cui_box){.radius = size * .5f,
                                         .background = t->secondary,
                                         .border = t->background,
                                         .border_width = o.ring_width,
                                         .align_x = CUI_ALIGN_CENTER,
                                         .align_y = CUI_ALIGN_CENTER},
                               (cui_rect){step * (float)visible, 0, size, size});
        cui_content_semantic(ui, child, CUI_ROLE_IMAGE, cui_string(label), false, false, 0);
        cui_text(ui, cui_string(text), size * .28f, t->text);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    return activated;
}
size_t cui_avatar_stack(cui_context *ui, cui_id id, const cui_theme *theme,
                        const cui_avatar_item *items, size_t count,
                        cui_avatar_stack_options options) {
    return cui_avatar_private_stack_submit(ui, id, theme, items, count, options,
                                           (cui_avatar_stack_handler){0}, NULL);
}
cui_avatar_stack_event_result cui_avatar_stack_events(cui_context *ui, cui_id id,
                                                      const cui_theme *theme,
                                                      const cui_avatar_item *items, size_t count,
                                                      cui_avatar_stack_options options,
                                                      cui_avatar_stack_handler handler) {
    cui_avatar_stack_event_result result = {.control = SIZE_MAX};
    if (!ui || !id || !theme || !items || !count || count > 64 ||
        (isfinite(options.width) && options.width > 0 && options.width < 1) ||
        (options.name.length && !options.name.data))
        return result;
    for (size_t i = 0; i < count; i++)
        if (items[i].name.length && !items[i].name.data)
            return result;
    result.action.valid = true;
    result.action.submitted = cui_frame_paint_enabled(ui) && cui_frame_sequence(ui) != 0;
    result.control = cui_avatar_private_stack_submit(ui, id, theme, items, count, options, handler,
                                                     &result.action);
    return result;
}
void cui_begin_bubble(cui_context *ui, cui_id id, const cui_theme *t, cui_bubble_variant v,
                      float width) {
    if (!ui || !t)
        return;
    cui_color bg = t->surface;
    if (v == CUI_BUBBLE_FILLED)
        bg = t->primary;
    else if (v == CUI_BUBBLE_SECONDARY || v == CUI_BUBBLE_MUTED)
        bg = cui_content_blend(t->surface, t->border, .5f);
    else if (v == CUI_BUBBLE_TINTED)
        bg = cui_content_blend(t->surface, t->primary, .15f);
    else if (v == CUI_BUBBLE_DESTRUCTIVE)
        bg = cui_content_blend(t->surface, t->danger, .15f);
    else if (v >= CUI_BUBBLE_INFO && v <= CUI_BUBBLE_ERROR) {
        cui_color accent = v == CUI_BUBBLE_SUCCESS   ? t->success
                           : v == CUI_BUBBLE_WARNING ? t->warning
                           : v == CUI_BUBBLE_ERROR   ? t->danger
                                                     : t->info;
        bg = cui_content_blend(t->surface, accent, .15f);
    } else if (v == CUI_BUBBLE_GHOST)
        bg.a = 0;
    else if (v == CUI_BUBBLE_OUTLINE)
        bg = t->background;
    cui_begin_box(ui, id,
                  (cui_box){.width = width > 0 ? width : 0,
                            .padding = v == CUI_BUBBLE_GHOST ? 0 : t->padding,
                            .gap = t->gap,
                            .radius = v == CUI_BUBBLE_GHOST ? 0 : t->radius * 2,
                            .background = bg,
                            .border = t->border,
                            .border_width = v == CUI_BUBBLE_OUTLINE ? 1 : 0});
}
void cui_end_bubble(cui_context *ui) {
    cui_end_box(ui);
}
cui_color cui_bubble_foreground(const cui_theme *t, cui_bubble_variant v) {
    if (!t)
        return (cui_color){0};
    switch (v) {
    case CUI_BUBBLE_FILLED:
        return t->on_primary;
    case CUI_BUBBLE_DESTRUCTIVE:
    case CUI_BUBBLE_ERROR:
        return t->danger;
    case CUI_BUBBLE_INFO:
        return t->info;
    case CUI_BUBBLE_SUCCESS:
        return t->success;
    case CUI_BUBBLE_WARNING:
        return t->warning;
    default:
        return t->text;
    }
}
static void cui_bubble_reactions(cui_context *ui, cui_id id, const cui_theme *t,
                                 cui_bubble_options o) {
    bool floating = o.state && o.state->measured;
    if (!floating)
        cui_begin_box(ui, cui_content_child(id, 4),
                      (cui_box){.width = 1,
                                .width_percent = true,
                                .align_x = o.reaction_alignment == CUI_BUBBLE_OUTGOING
                                               ? CUI_ALIGN_END
                                               : CUI_ALIGN_START});
    cui_box pill = {.row = true,
                    .gap = t->gap,
                    .radius = t->radius * 2,
                    .padding = t->padding * .25f,
                    .background = cui_content_blend(t->surface, t->border, .5f),
                    .border = t->background,
                    .border_width = 2};
    if (floating) {
        cui_bubble_state *state = o.state;
        float inset = fminf(t->padding, state->surface.w * .25f);
        float x = state->surface.x - state->row.x + inset;
        if (o.reaction_alignment == CUI_BUBBLE_OUTGOING)
            x = state->surface.x - state->row.x + state->surface.w - state->reactions.w - inset;
        float y = state->surface.y - state->row.y;
        y += o.reaction_side == CUI_BUBBLE_REACTIONS_TOP
                 ? -state->reactions.h * .75f
                 : state->surface.h - state->reactions.h * .25f;
        cui_begin_absolute_box(ui, cui_content_child(id, 5), pill,
                               (cui_rect){x, y, state->reactions.w, state->reactions.h});
    } else
        cui_begin_box(ui, cui_content_child(id, 5), pill);
    o.reactions(ui, t, t->text, o.user);
    cui_end_box(ui);
    if (!floating)
        cui_end_box(ui);
}

typedef struct {
    cui_id surface;
    cui_rect anchor; /* Surface bounds relative to its row when placing the reaction pill. */
} cui_bubble_anchor;

static bool cui_bubble_check_anchor(const cui_prepaint_info *info, const void *payload,
                                    cui_prepaint_writer *writer) {
    const cui_bubble_anchor *placed = payload;
    cui_rect surface;
    if (cui_core_prepaint_bounds(writer, placed->surface, &surface) &&
        (fabsf(surface.x - info->bounds.x - placed->anchor.x) > .01f ||
         fabsf(surface.y - info->bounds.y - placed->anchor.y) > .01f ||
         fabsf(surface.w - placed->anchor.w) > .01f || fabsf(surface.h - placed->anchor.h) > .01f))
        cui_prepaint_request_frame(writer);
    return true;
}

void cui_bubble(cui_context *ui, cui_id id, const cui_theme *t, cui_bubble_options o) {
    if (!ui || !t || o.variant < CUI_BUBBLE_FILLED || o.variant > CUI_BUBBLE_ERROR ||
        o.alignment < CUI_BUBBLE_INCOMING || o.alignment > CUI_BUBBLE_OUTGOING ||
        o.reaction_alignment < CUI_BUBBLE_INCOMING || o.reaction_alignment > CUI_BUBBLE_OUTGOING ||
        o.reaction_side < CUI_BUBBLE_REACTIONS_BOTTOM ||
        o.reaction_side > CUI_BUBBLE_REACTIONS_TOP || o.announcement < CUI_BUBBLE_ANNOUNCE_NONE ||
        o.announcement > CUI_BUBBLE_ANNOUNCE_ASSERTIVE)
        return;
    float row_width = cui_content_positive(o.width, 0);
    const cui_text_defaults_v2 type = cui_get_text_defaults_v2(ui);
    const float size = cui_content_positive(type.font_size, t->font_size);
    if (o.state) {
        float font_size = isfinite(size) ? size : 0;
        float padding = isfinite(t->padding) ? t->padding : 0;
        unsigned configuration = (unsigned)o.variant | ((unsigned)o.alignment << 4) |
                                 ((unsigned)o.reaction_side << 5) |
                                 ((unsigned)o.reaction_alignment << 6) | (o.reactions ? 128u : 0u);
        float width = row_width;
        bool reset = o.state->revision != o.content_revision || o.state->width != width ||
                     o.state->configuration != configuration || o.state->font_size != font_size ||
                     o.state->padding != padding;
        cui_rect surface = cui_bounds(ui, cui_content_child(id, 3));
        cui_rect reactions = cui_bounds(ui, cui_content_child(id, 5));
        cui_rect row = cui_bounds(ui, id);
        if (o.state->measured && row.w != o.state->row.w)
            reset = true;
        bool measured = !reset && o.reactions && surface.w > 0 && surface.h > 0 &&
                        reactions.w > 0 && reactions.h > 0;
        if (reset || measured != o.state->measured ||
            memcmp(&surface, &o.state->surface, sizeof surface) ||
            memcmp(&reactions, &o.state->reactions, sizeof reactions) ||
            memcmp(&row, &o.state->row, sizeof row)) {
            *o.state = (cui_bubble_state){.surface = surface,
                                          .reactions = reactions,
                                          .row = row,
                                          .measured = measured,
                                          .revision = o.content_revision,
                                          .width = width,
                                          .configuration = configuration,
                                          .font_size = font_size,
                                          .padding = padding};
            cui_invalidate(ui);
        }
    }
    cui_begin_box(
        ui, id,
        (cui_box){.width = row_width > 0 ? row_width : 1,
                  .width_percent = !(row_width > 0),
                  .gap = t->gap * .5f,
                  .align_x = o.alignment == CUI_BUBBLE_OUTGOING ? CUI_ALIGN_END : CUI_ALIGN_START});
    if (o.reactions && o.state && o.state->measured) {
        const cui_rect previous = o.state->surface;
        const cui_bubble_anchor placed = {.surface = cui_content_child(id, 3),
                                          .anchor = {previous.x - o.state->row.x,
                                                     previous.y - o.state->row.y, previous.w,
                                                     previous.h}};
        (void)cui_core_set_prepaint_shared(ui, cui_bubble_check_anchor, &placed, sizeof placed);
    }
    cui_role role = o.announcement == CUI_BUBBLE_ANNOUNCE_ASSERTIVE ? CUI_ROLE_ALERT
                    : o.announcement == CUI_BUBBLE_ANNOUNCE_POLITE  ? CUI_ROLE_STATUS
                                                                    : CUI_ROLE_GROUP;
    cui_content_semantic(ui, id, role, o.accessible_name.length ? o.accessible_name : o.message,
                         false, false, 0);
    if (o.reactions && o.reaction_side == CUI_BUBBLE_REACTIONS_TOP) {
        if (o.state && o.state->measured) {
            cui_begin_box(ui, cui_content_child(id, 6),
                          (cui_box){.height = o.state->reactions.h * .75f, .fixed_height = true});
            cui_end_box(ui);
        }
        cui_bubble_reactions(ui, id, t, o);
    }
    cui_begin_box(
        ui, cui_content_child(id, 2),
        (cui_box){.width = o.variant == CUI_BUBBLE_GHOST ? 1 : .8f,
                  .width_percent = true,
                  .align_x = o.alignment == CUI_BUBBLE_OUTGOING ? CUI_ALIGN_END : CUI_ALIGN_START});
    cui_begin_bubble(ui, cui_content_child(id, 3), t, o.variant, 0);
    cui_color fg = cui_bubble_foreground(t, o.variant);
    if (o.content)
        o.content(ui, t, fg, o.user);
    else if (o.message.length)
        cui_content_status_text(ui, o.message, size, fg, type);
    cui_end_bubble(ui);
    cui_end_box(ui);
    if (o.reactions && o.reaction_side != CUI_BUBBLE_REACTIONS_TOP) {
        cui_bubble_reactions(ui, id, t, o);
        if (o.state && o.state->measured) {
            cui_begin_box(ui, cui_content_child(id, 6),
                          (cui_box){.height = o.state->reactions.h * .75f, .fixed_height = true});
            cui_end_box(ui);
        }
    }
    cui_end_box(ui);
}
cui_empty_style cui_empty_default_style(const cui_theme *t, cui_empty_part part,
                                        cui_empty_media_variant variant, float rem) {
    cui_empty_style s = {0};
    if (!t)
        return s;
    if (!isfinite(rem) || rem <= 0)
        rem = 16;
    s.foreground = t->text;
    s.font_size = rem * .875f;
    s.box.align_x = CUI_ALIGN_CENTER;
    if (part == CUI_EMPTY_ROOT) {
        s.box.width = -1;
        s.box.height = -1;
        s.box.padding = rem * 1.5f;
        s.box.gap = rem;
        s.box.radius = t->radius_lg;
        s.box.border = t->border;
        s.box.align_y = CUI_ALIGN_CENTER;
    } else if (part == CUI_EMPTY_HEADER || part == CUI_EMPTY_CONTENT) {
        s.box.width = -1;
        s.box.max_width = rem * 24;
        s.box.gap = rem * (part == CUI_EMPTY_HEADER ? .5f : .625f);
    } else if (part == CUI_EMPTY_MEDIA) {
        s.font_size = rem;
        s.box.align_y = CUI_ALIGN_CENTER;
        if (variant == CUI_EMPTY_MEDIA_ICON) {
            s.box.width = s.box.height = rem * 2;
            s.box.fixed_width = s.box.fixed_height = true;
            s.box.background = t->secondary;
            s.box.radius = t->radius_lg;
        }
    } else if (part == CUI_EMPTY_TITLE) {
        s.text.weight = CUI_TEXT_WEIGHT_MEDIUM;
    } else if (part == CUI_EMPTY_DESCRIPTION) {
        s.box.width = -1;
        s.foreground = t->muted;
        s.line_height = s.font_size * 1.625f;
    }
    return s;
}
static bool cui_empty_style_valid(const cui_empty_style *s) {
    if (!s)
        return true;
    const cui_box *b = &s->box;
    float values[] = {b->padding,
                      b->gap,
                      b->radius,
                      b->border_width,
                      b->max_width,
                      b->max_height,
                      s->font_size,
                      s->line_height,
                      b->corner_radii.top_left,
                      b->corner_radii.top_right,
                      b->corner_radii.bottom_left,
                      b->corner_radii.bottom_right,
                      b->border_edges.left,
                      b->border_edges.right,
                      b->border_edges.top,
                      b->border_edges.bottom};
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        if (!isfinite(values[i]) || values[i] < 0)
            return false;
    return isfinite(b->width) && b->width >= -1 && isfinite(b->height) && b->height >= -1 &&
           isfinite(b->offset_x) && isfinite(b->offset_y) && isfinite(b->opacity) &&
           s->font_size > 0 && b->align_x <= CUI_ALIGN_END && b->align_x >= CUI_ALIGN_START &&
           b->align_y <= CUI_ALIGN_END && b->align_y >= CUI_ALIGN_START &&
           s->text.weight >= CUI_TEXT_WEIGHT_NORMAL && s->text.weight < CUI_TEXT_WEIGHT_COUNT;
}
static bool cui_empty_span_valid(cui_str s) {
    return !s.length || s.data;
}
static bool cui_empty_slot_valid(const cui_empty_slot *s) {
    return !s || (cui_empty_style_valid(s->style) && cui_empty_span_valid(s->text));
}
static void cui_empty_render_slot(cui_context *ui, cui_id id, const cui_theme *t,
                                  const cui_empty_slot *slot, cui_empty_style style) {
    if (!slot)
        return;
    if (slot->style) {
        style = *slot->style;
    } else {
        cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
        if (!(defaults.fields & CUI_TEXT_DEFAULT_WEIGHT))
            defaults.style.weight = style.text.weight;
        const cui_control_label_type type =
            cui_control_label_typography(ui, defaults, style.font_size, style.line_height, true);
        style.font_size = type.size;
        style.line_height = type.line_height;
        style.text = type.style;
    }
    cui_begin_box(ui, id, style.box);
    if (slot->text.length) {
        if (style.box.align_x == CUI_ALIGN_START) {
            cui_text_ex(ui, slot->text, style.font_size, style.foreground, style.line_height,
                        style.text);
        } else {
            const cui_text_align alignment = style.box.align_x == CUI_ALIGN_CENTER
                                                 ? CUI_TEXT_ALIGN_CENTER
                                                 : CUI_TEXT_ALIGN_RIGHT;
            (void)cui_text_paragraph_colored_aligned(ui, slot->text, style.font_size,
                                                     style.foreground, style.line_height,
                                                     style.text, true, NULL, 0, alignment);
        }
    }
    if (slot->children) {
        cui_theme inherited = *t;
        inherited.font_size = style.font_size;
        inherited.text = style.foreground;
        slot->children(ui, &inherited, style.foreground, slot->user);
    }
    cui_end_box(ui);
}
bool cui_empty_ex(cui_context *ui, cui_id id, const cui_theme *t, cui_empty_options o) {
    const cui_empty_header *h = o.header;
    if (!ui || !id || !t || !isfinite(o.rem) || o.rem < 0 || o.rem > 4096 ||
        !cui_empty_style_valid(o.style) || !cui_empty_span_valid(o.accessible_name) ||
        !cui_empty_slot_valid(o.content) ||
        (h &&
         (!cui_empty_style_valid(h->style) || !cui_empty_slot_valid(h->media) ||
          !cui_empty_slot_valid(h->title) || !cui_empty_slot_valid(h->description) ||
          h->media_variant < CUI_EMPTY_MEDIA_DEFAULT || h->media_variant > CUI_EMPTY_MEDIA_ICON)))
        return false;
    float rem = o.rem ? o.rem : 16;
    cui_empty_style root =
        o.style ? *o.style
                : cui_empty_default_style(t, CUI_EMPTY_ROOT, CUI_EMPTY_MEDIA_DEFAULT, rem);
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    if (!o.style && (defaults.fields & CUI_TEXT_DEFAULT_COLOR))
        root.foreground = defaults.color;
    cui_begin_box(ui, id, root.box);
    cui_content_semantic(ui, id, CUI_ROLE_GROUP, o.accessible_name, false, false, 0);
    if (h) {
        cui_empty_style header =
            h->style ? *h->style
                     : cui_empty_default_style(t, CUI_EMPTY_HEADER, h->media_variant, rem);
        if (!h->style)
            header.foreground = root.foreground;
        cui_theme header_theme = *t;
        header_theme.text = header.foreground;
        cui_begin_box(ui, cui_content_child(id, 1), header.box);
        cui_empty_render_slot(
            ui, cui_content_child(id, 2), t, h->media,
            cui_empty_default_style(&header_theme, CUI_EMPTY_MEDIA, h->media_variant, rem));
        /* Media's mb_2 is separate from the header's gap_2. */
        if (h->media) {
            cui_begin_box(ui, cui_content_child(id, 7),
                          (cui_box){.height = 0, .fixed_height = true});
            cui_end_box(ui);
        }
        cui_empty_render_slot(
            ui, cui_content_child(id, 3), t, h->title,
            cui_empty_default_style(&header_theme, CUI_EMPTY_TITLE, h->media_variant, rem));
        cui_empty_style description =
            cui_empty_default_style(t, CUI_EMPTY_DESCRIPTION, h->media_variant, rem);
        if (defaults.fields & CUI_TEXT_DEFAULT_COLOR)
            description.foreground = defaults.color;
        cui_empty_render_slot(ui, cui_content_child(id, 4), t, h->description, description);
        cui_end_box(ui);
    }
    cui_theme root_theme = *t;
    root_theme.text = root.foreground;
    cui_empty_render_slot(
        ui, cui_content_child(id, 5), t, o.content,
        cui_empty_default_style(&root_theme, CUI_EMPTY_CONTENT, CUI_EMPTY_MEDIA_DEFAULT, rem));
    if (o.children)
        o.children(ui, t, root.foreground, o.user);
    cui_end_box(ui);
    return true;
}

static cui_box cui_empty_plain_box(const cui_theme *t, float width) {
    return (cui_box){.width = width > 0 ? width : 0,
                     .padding = t->padding * 2,
                     .gap = t->gap,
                     .border = t->border,
                     .border_width = 1,
                     .radius = t->radius};
}

bool cui_empty_measure_text(cui_context *ui, const cui_theme *t, cui_str title, cui_str description,
                            cui_text_defaults_v2 defaults, float available, bool fit,
                            float *preferred, float *height) {
    if (height && (!isfinite(available) || available <= 0))
        return false;
    const cui_box box = cui_empty_plain_box(t, available);
    const float padding = 2 * truncf(box.padding);
    const cui_str texts[] = {title, description};
    const cui_control_label_type styles[] = {
        cui_control_label_typography(ui, defaults, t->font_size * 1.2f, 0, true),
        cui_control_label_typography(ui, defaults, t->font_size, 0, true),
    };
    float natural = 0, minimum = 0;
    for (size_t i = 0; i < sizeof texts / sizeof *texts; ++i) {
        if (!texts[i].length)
            continue;
        const cui_control_label_type style = styles[i];
        float width = 0;
        if (height && fit && style.style.letter_spacing == 0) {
            float word;
            if (!cui_core_fitting_text_widths(ui, texts[i], style.size, style.line_height,
                                              style.style, &width, &word))
                return false;
            minimum = fmaxf(minimum, word);
        } else if (preferred &&
                   !cui_core_preferred_wrapped_text_width(ui, texts[i], style.size,
                                                          style.line_height, style.style, &width)) {
            return false;
        }
        natural = fmaxf(natural, width);
    }
    if (preferred)
        *preferred = natural + padding;
    if (!height)
        return isfinite(natural + padding);
    const float inner = fmaxf(FLT_MIN, fmaxf(minimum, available - padding));
    float total = padding + (title.length && description.length ? truncf(box.gap) : 0);
    for (size_t i = 0; i < sizeof texts / sizeof *texts; ++i) {
        if (!texts[i].length)
            continue;
        const cui_control_label_type style = styles[i];
        float row;
        if (!cui_core_measure_wrapped_text_height(ui, texts[i], style.size, style.line_height,
                                                  style.style, inner, &row))
            return false;
        total += row;
    }
    *height = total;
    return isfinite(total);
}

void cui_empty(cui_context *ui, cui_id id, const cui_theme *t, cui_str title, cui_str description,
               float width) {
    if (!ui || !t)
        return;
    cui_begin_box(ui, id, cui_empty_plain_box(t, width));
    cui_content_semantic(ui, id, CUI_ROLE_GROUP, title, false, false, 0);
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    if (title.length) {
        const cui_control_label_type type =
            cui_control_label_typography(ui, defaults, t->font_size * 1.2f, 0, true);
        const cui_color ink = (defaults.fields & CUI_TEXT_DEFAULT_COLOR) ? defaults.color : t->text;
        cui_text_ex(ui, title, type.size, ink, type.line_height, type.style);
    }
    if (description.length) {
        const cui_control_label_type type =
            cui_control_label_typography(ui, defaults, t->font_size, 0, true);
        const cui_color ink =
            (defaults.fields & CUI_TEXT_DEFAULT_COLOR) ? defaults.color : t->muted;
        cui_text_ex(ui, description, type.size, ink, type.line_height, type.style);
    }
    cui_end_box(ui);
}
void cui_begin_group_box_layout(cui_context *ui, cui_id id, const cui_theme *t, cui_str title,
                                float width) {
    if (!ui || !t)
        return;
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .padding = t->padding,
                            .gap = t->gap,
                            .border = t->border,
                            .border_width = 1,
                            .radius = t->radius,
                            .background = t->surface});
    cui_content_semantic(ui, id, CUI_ROLE_GROUP, title, false, false, 0);
    if (title.length) {
        const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
        const cui_control_label_type type =
            cui_control_label_typography(ui, defaults, t->font_size, 0, true);
        const cui_color ink = (defaults.fields & CUI_TEXT_DEFAULT_COLOR) ? defaults.color : t->text;
        cui_text_ex(ui, title, type.size, ink, type.line_height, type.style);
    }
}
void cui_begin_group_box(cui_context *ui, cui_id id, const cui_theme *t, cui_str title,
                         float width) {
    cui_begin_group_box_layout(ui, id, t, title, width > 0 ? width : 0);
}
void cui_end_group_box(cui_context *ui) {
    cui_end_box(ui);
}
void cui_kbd(cui_context *ui, cui_id id, const cui_theme *t, cui_str chord) {
    if (!ui || !t)
        return;
    cui_begin_box(ui, id,
                  (cui_box){.padding = CUI_KBD_LITERAL_PADDING,
                            .radius = t->radius * .5f,
                            .background = t->background,
                            .border = t->border,
                            .border_width = 1});
    cui_content_semantic(ui, id, CUI_ROLE_LABEL, chord, false, false, 0);
    cui_text(ui, chord, t->font_size * .8f, t->text);
    cui_end_box(ui);
}
void cui_spinner(cui_context *ui, cui_id id, const cui_theme *t, float size, float phase,
                 bool reduced) {
    if (!ui || !t)
        return;
    size = cui_content_positive(size, 24);
    phase = isfinite(phase) ? phase - floorf(phase) : 0;
    unsigned head = reduced ? 0 : (unsigned)(phase * 8);
    const unsigned ring[9] = {0, 1, 2, 7, 8, 3, 6, 5, 4};
    cui_text_defaults defaults = cui_get_text_defaults(ui);
    cui_color tint = defaults.custom_color ? defaults.color : t->primary;
    cui_begin_box(ui, id, (cui_box){.width = size, .height = size});
    cui_content_semantic(ui, id, CUI_ROLE_STATUS, cui_string("Loading"), false, false, 0);
    for (unsigned y = 0; y < 3; ++y) {
        cui_begin_box(ui, cui_content_child(id, 1 + y),
                      (cui_box){.row = true, .width = size, .height = size / 3});
        for (unsigned x = 0; x < 3; ++x) {
            unsigned index = ring[y * 3 + x];
            cui_color color = tint;
            if (index == 8)
                color.a = 0;
            else
                color.a =
                    (uint8_t)(color.a * (.25f + .75f * (float)(8 - ((index + 8 - head) % 8)) / 8));
            cui_begin_box(ui, cui_content_child(id, 5 + y * 3 + x),
                          (cui_box){.width = size / 3, .height = size / 3, .padding = size / 12});
            cui_begin_box(ui, cui_content_child(id, 20 + y * 3 + x),
                          (cui_box){.width = size / 6,
                                    .height = size / 6,
                                    .radius = size / 12,
                                    .background = color});
            cui_end_box(ui);
            cui_end_box(ui);
        }
        cui_end_box(ui);
    }
    cui_end_box(ui);
    if (!reduced)
        cui_invalidate(ui);
}
void cui_skeleton(cui_context *ui, cui_id id, const cui_theme *t, float width, float height,
                  float radius, float phase, bool secondary, bool reduced) {
    if (!ui || !t)
        return;
    phase = isfinite(phase) ? phase - floorf(phase) : 0;
    float alpha = reduced ? 1 : .75f + .25f * cosf(phase * 6.283185307f);
    cui_color color = t->border;
    color.a = (uint8_t)(color.a * alpha * (secondary ? .5f : 1));
    cui_begin_box(ui, id,
                  (cui_box){.width = cui_content_positive(width, 160),
                            .height = cui_content_positive(height, 16),
                            .radius = isfinite(radius) && radius >= 0 ? radius : t->radius,
                            .background = color});
    cui_end_box(ui);
    if (!reduced)
        cui_invalidate(ui);
}
bool cui_spinner_resolve_size(cui_spinner_options o, float *size) {
    float value = o.size;
    if (o.sizing) {
        cui_spinner_sizing sizing = *o.sizing;
        if (sizing.size < CUI_SPINNER_CUSTOM || sizing.size > CUI_SPINNER_LARGE)
            return false;
        if (sizing.size == CUI_SPINNER_CUSTOM)
            value = sizing.pixels;
        else {
            if (!isfinite(sizing.rem_size) || sizing.rem_size < 0 || sizing.rem_size > 4096)
                return false;
            const float ratios[] = {0, .75f, .875f, 1, 1.5f};
            value = (sizing.rem_size ? sizing.rem_size : 16) * ratios[sizing.size];
        }
    }
    if (!isfinite(value) || value <= 0 || value > 4096)
        return false;
    *size = value;
    return true;
}
/* Preserve the shared sampler's clock validation/default quadratic behavior,
 * but do not impose Skeleton's bounded opacity policy on Spinner rotation. */
static bool cui_spinner_sample(cui_loading_motion *state, double now, float period, bool reduced,
                               cui_loading_ease_fn ease, void *user,
                               cui_loading_motion_result *out) {
    cui_loading_motion next = *state;
    cui_loading_motion_result result;
    if (!cui_loading_motion_sample(&next, now, period, reduced, false, NULL, NULL, &result))
        return false;
    if (ease) {
        float phase = reduced ? 0 : (float)(fmod(next.last_time - next.started, period) / period);
        float turns = ease(phase, user);
        if (!isfinite(turns))
            return false;
        result.phase = turns;
    }
    *state = next;
    *out = result;
    return true;
}
bool cui_spinner_ex(cui_context *ui, cui_id id, const cui_theme *theme, cui_loading_motion *state,
                    cui_spinner_options o, cui_loading_motion_result *out) {
    float size;
    if (!ui || !id || !theme || !state || !out || !cui_spinner_resolve_size(o, &size) ||
        !isfinite(o.duration) || o.duration < 0 || o.duration > 60)
        return false;
    cui_loading_motion next = *state;
    cui_loading_motion_result result;
    if (!cui_spinner_sample(&next, o.now_seconds, o.duration ? o.duration : .8f,
                            o.reduced_motion || cui_reduced_motion(ui), o.ease, o.ease_user,
                            &result))
        return false;
    cui_text_defaults defaults = cui_get_text_defaults(ui);
    cui_color color = o.custom_color          ? o.color
                      : defaults.custom_color ? defaults.color
                                              : theme->text;
    /* Reduce in double before multiplication: even FLT_MAX turns stay finite. */
    double turns = fmod((double)result.phase, 1.0);
    if (turns < 0)
        turns += 1;
    float radians = (float)(turns * 6.2831853071795864769);
    bool painted =
        o.paint ? o.paint(ui, id, theme, size, color, radians, o.paint_user)
                : cui_icon_named(ui, id, theme, cui_string("loader"),
                                 (cui_icon_options){.size = CUI_ICON_CUSTOM,
                                                    .custom_size = size,
                                                    .custom_color = true,
                                                    .color = color,
                                                    .custom_transform = true,
                                                    .transform = cui_icon_rotation(radians)}) ==
                      CUI_ICON_OK;
    if (!painted)
        return false;
    *state = next;
    *out = result;
    return true;
}
static bool cui_skeleton_color(cui_context *ui, cui_id id, const cui_color *source_color,
                               cui_loading_motion *state, cui_skeleton_options o,
                               cui_loading_motion_result *out) {
    if (!ui || !id || !state || !out || !isfinite(o.width) || o.width <= 0 || o.width > 4096 ||
        !isfinite(o.height) || o.height <= 0 || o.height > 4096 || !isfinite(o.radius) ||
        o.radius < 0 || o.radius > 4096 || !isfinite(o.duration) || o.duration < 0 ||
        o.duration > 60)
        return false;
    cui_loading_motion next = *state;
    cui_loading_motion_result result;
    if (!cui_loading_motion_sample(&next, o.now_seconds, o.duration ? o.duration : 2,
                                   o.reduced_motion || cui_reduced_motion(ui), true, o.ease,
                                   o.ease_user, &result))
        return false;
    /* Legacy ex reads theme color after the synchronous easing callback. */
    cui_color color = *source_color;
    /* The reference has no loading boolean, status role, or busy relationship. */
    color.a = (uint8_t)(color.a * result.opacity * (o.secondary ? .5f : 1));
    cui_begin_box(
        ui, id,
        (cui_box){.width = o.width, .height = o.height, .radius = o.radius, .background = color});
    cui_end_box(ui);
    *state = next;
    *out = result;
    return true;
}
bool cui_skeleton_ex(cui_context *ui, cui_id id, const cui_theme *theme, cui_loading_motion *state,
                     cui_skeleton_options o, cui_loading_motion_result *out) {
    return theme && cui_skeleton_color(ui, id, &theme->secondary, state, o, out);
}
bool cui_skeleton_with_palette(cui_context *ui, cui_id id, const cui_skeleton_palette *palette,
                               cui_loading_motion *state, cui_skeleton_options o,
                               cui_loading_motion_result *out) {
    if (!palette)
        return false;
    /* New owned-palette route deliberately snapshots before callbacks. */
    cui_color color = palette->background;
    return cui_skeleton_color(ui, id, &color, state, o, out);
}
void cui_divider(cui_context *ui, cui_id id, const cui_theme *t, float length, bool vertical) {
    if (!ui || !t)
        return;
    length = cui_content_positive(length, 160);
    cui_begin_box(ui, id,
                  (cui_box){.width = vertical ? 1 : length,
                            .height = vertical ? length : 1,
                            .background = t->border});
    cui_end_box(ui);
}
typedef struct {
    cui_rect viewport;
    float content_height, width, maximum, font_size, padding, gap;
    uint64_t revision;
    bool measured;
    cui_id trigger;
    uint64_t trigger_frame;
    cui_rect trigger_bounds;
    bool trigger_missing;
} cui_hover_panel_measurement;
typedef struct {
    cui_hover_panel_measurement *retained;
    float placed_height, maximum, padding, content_width;
    bool intrinsic;
    cui_id trigger;
    uint64_t frame;
    cui_rect placed_trigger;
} cui_hover_panel_measure;
static float cui_hover_panel_padding(float requested, float width) {
    float padding = isfinite(requested) ? requested : 0;
    return truncf(fminf(fminf(65535, width / 2), fmaxf(0, padding)));
}
static float cui_hover_panel_fit_height(float content, float padding, float maximum) {
    return fminf(maximum, fmaxf(0, content + 2 * padding));
}
static bool cui_hover_panel_measure_current(const cui_prepaint_info *info, const void *data,
                                            cui_prepaint_writer *writer) {
    const cui_hover_panel_measure *measure = data;
    cui_hover_panel_measurement *retained = measure->retained;
    if (measure->intrinsic) {
        /* The child's full height remains available when the portal clips it. */
        retained->content_height = info->bounds.h;
        retained->measured = true;
        float desired =
            cui_hover_panel_fit_height(info->bounds.h, measure->padding, measure->maximum);
        if (fabsf(desired - measure->placed_height) > .01f)
            cui_prepaint_request_frame(writer);
    }
    if (measure->trigger) {
        cui_rect current = {0};
        const cui_rect previous = measure->placed_trigger;
        const bool found = cui_core_prepaint_layout_bounds(writer, measure->trigger, &current) &&
                           current.w > 0 && current.h > 0;
        retained->trigger = measure->trigger;
        retained->trigger_frame = measure->frame;
        retained->trigger_bounds = current;
        retained->trigger_missing = !found;
        if (!found || fabsf(current.x - previous.x) > .01f ||
            fabsf(current.y - previous.y) > .01f || fabsf(current.w - previous.w) > .01f ||
            fabsf(current.h - previous.h) > .01f)
            cui_prepaint_request_frame(writer);
    }
    return true;
}
bool cui_content_hover_escape(cui_context *ui, cui_id id, const cui_event *events, size_t n,
                              cui_hover_card_scope scope) {
    for (size_t i = 0; i < n; ++i) {
        const cui_event e = events[i];
        if (e.type != CUI_EVENT_KEY_DOWN || e.key != CUI_KEY_ESCAPE)
            continue;
        if (scope != CUI_HOVER_CARD_ROUTED_SCOPE ||
            (cui_event_target(ui, i) == id && !cui_event_consumed(ui, i) && !e.repeat &&
             !e.ime_composing && !e.prefer_character_input))
            return true;
    }
    return false;
}
static void cui_content_hover_reduce(cui_context *ui, cui_id id, cui_hover_state *state,
                                     cui_hover_options o, bool card, cui_hover_card_scope scope) {
    size_t n = 0;
    const cui_event *events = cui_frame_events(ui, &n);
    bool escape = cui_content_hover_escape(ui, id, events, n, scope);
    cui_id focused = cui_focused(ui);
    bool inside_focus = false;
    if (card && state->open && focused && focused != o.trigger) {
        if (scope != CUI_HOVER_CARD_UNSCOPED)
            inside_focus = cui_focus_within(ui, id);
        else {
            cui_rect previous = cui_bounds(ui, id), focus_bounds = cui_bounds(ui, focused);
            inside_focus = focus_bounds.w > 0 && focus_bounds.h > 0 &&
                           focus_bounds.x >= previous.x && focus_bounds.y >= previous.y &&
                           focus_bounds.x + focus_bounds.w <= previous.x + previous.w &&
                           focus_bounds.y + focus_bounds.h <= previous.y + previous.h;
        }
    }
    bool changed = cui_hover_update(
        state, cui_hovered(ui, o.trigger), card && (cui_hovered(ui, id) || inside_focus),
        focused == o.trigger, escape, o.disabled, o.dt, o.open_delay, o.close_delay);
    if (changed || state->pending)
        cui_invalidate(ui);
}
typedef struct {
    float x, y, opacity;
} cui_tooltip_visual;
typedef struct {
    bool card, track_trigger;
    cui_hover_panel_measure *measure;
    const cui_popover_style *style;
    const cui_hover_card_placement *position;
    const cui_tooltip_visual *visual;
} cui_hover_panel_spec;
static bool cui_content_hover_panel(cui_context *ui, cui_id id, const cui_theme *t,
                                    cui_hover_state *state, cui_str name, cui_hover_options o,
                                    cui_hover_panel_spec spec) {
    const bool card = spec.card;
    cui_hover_panel_measure *measure = spec.measure;
    const cui_popover_style *panel = spec.style;
    const cui_hover_card_placement *position = spec.position;
    const cui_tooltip_visual *visual = spec.visual;
    if (!state->open)
        return false;
    if (!isfinite(o.viewport.x) || !isfinite(o.viewport.y) || !isfinite(o.viewport.w) ||
        !isfinite(o.viewport.h) || o.viewport.w <= 0 || o.viewport.h <= 0) {
        state->open = false;
        return false;
    }
    cui_rect anchor = cui_bounds(ui, o.trigger);
    bool track = position || visual || spec.track_trigger;
    uint64_t frame = track ? cui_frame_sequence(ui) : 0;
    bool intrinsic = measure && (!isfinite(o.height) || o.height <= 0);
    cui_hover_panel_measurement *measurement = NULL;
    if (!track && (anchor.w <= 0 || anchor.h <= 0)) {
        state->open = false;
        return false;
    }
    if (intrinsic || track) {
        measurement = cui_resource_get(ui, id, UINT64_C(0x29ca7264138d9517), sizeof(*measurement),
                                       NULL, NULL);
        if (!measurement)
            return false;
    }
    if (track && measurement->trigger == o.trigger && frame &&
        measurement->trigger_frame == frame - 1) {
        /* Clay's generic lookup can keep an omitted box's old geometry. */
        anchor = measurement->trigger_missing ? (cui_rect){0} : measurement->trigger_bounds;
    }
    if (anchor.w <= 0 || anchor.h <= 0) {
        state->open = false;
        return false;
    }
    float margin = fminf(position ? 8 : visual ? 4 : 0, .25f * fminf(o.viewport.w, o.viewport.h));
    cui_rect usable = {o.viewport.x + margin, o.viewport.y + margin, o.viewport.w - 2 * margin,
                       o.viewport.h - 2 * margin};
    float width = cui_content_positive(o.width, card ? 240 : 200);
    if (track)
        width = fminf(width, usable.w);
    float max_height = usable.h;
    if (intrinsic && isfinite(o.max_height) && o.max_height > 0)
        max_height = fminf(max_height, o.max_height);
    float height =
        cui_content_positive(o.height, card ? 120 : t->font_size * 1.5f + t->padding * 2);
    if (track)
        height = fminf(height, max_height);
    const float panel_width = fminf(width, o.viewport.w);
    float padding_limit =
        position || (measure && !card)
            ? fminf(panel_width, intrinsic ? max_height : fminf(height, max_height))
            : panel_width;
    float padding =
        measure ? cui_hover_panel_padding(panel ? panel->padding : t->padding, padding_limit)
                : fminf(t->padding,
                        fmaxf(0, (height - cui_measure_text(ui, name, t->font_size).height) / 2));
    if (intrinsic) {
        float content = measurement->measured ? measurement->content_height : t->font_size;
        height = cui_hover_panel_fit_height(content, padding, max_height);
        cui_rect previous_viewport = measurement->viewport;
        if (measurement->revision != o.content_revision ||
            (measurement->measured &&
             (previous_viewport.x != o.viewport.x || previous_viewport.y != o.viewport.y ||
              previous_viewport.w != o.viewport.w || previous_viewport.h != o.viewport.h ||
              measurement->width != width || measurement->maximum != max_height ||
              measurement->font_size != t->font_size || measurement->padding != padding ||
              measurement->gap != t->gap)))
            cui_invalidate(ui);
        measurement->viewport = o.viewport;
        measurement->width = width;
        measurement->maximum = max_height;
        measurement->font_size = t->font_size;
        measurement->padding = padding;
        measurement->gap = t->gap;
        measurement->revision = o.content_revision;
    }
    cui_rect bounds;
    if (position) {
        /* Give the solver a positive provisional size for an empty bare card. */
        float fit_height = height > 0 ? height : fminf(1, max_height);
        if (!position->resolve(anchor, (cui_size){width, fit_height}, o.viewport, margin,
                               position->position, &bounds)) {
            state->open = false;
            return false;
        }
    } else {
        bounds = cui_popup_place(anchor, (cui_size){width, height}, usable, o.side, o.gap).bounds;
    }
    if (visual) {
        bounds.x = fmaxf(usable.x, fminf(usable.x + usable.w - bounds.w, bounds.x + visual->x));
        bounds.y = fmaxf(usable.y, fminf(usable.y + usable.h - bounds.h, bounds.y + visual->y));
    }
    if (measure)
        *measure = (cui_hover_panel_measure){.retained = measurement,
                                             .placed_height = height,
                                             .maximum = max_height,
                                             .padding = padding,
                                             .content_width = panel_width - 2 * padding,
                                             .intrinsic = intrinsic,
                                             .trigger = track ? o.trigger : 0,
                                             .frame = frame,
                                             .placed_trigger = anchor};
    if (intrinsic) {
        /* The first content measurement is not known at begin. Keep that frame
         * within the viewport while retaining its actual fit height for the
         * scheduled collision-placement redraw. */
        float available = o.viewport.y + o.viewport.h - margin - bounds.y;
        max_height = fminf(max_height, fmaxf(0, available));
        bounds.h = 0;
    }
    cui_begin_portal(ui, id,
                     (cui_box){.padding = padding,
                               .max_height = intrinsic ? max_height : 0,
                               .fixed_height = intrinsic && max_height <= 0,
                               .gap = t->gap,
                               .align_x = card ? CUI_ALIGN_START : CUI_ALIGN_CENTER,
                               .align_y = card ? CUI_ALIGN_START : CUI_ALIGN_CENTER,
                               .radius = panel ? panel->radius : t->radius,
                               .background = panel ? panel->background : t->surface,
                               .border = panel ? panel->border : t->border,
                               .border_width = panel ? panel->border_width : 1,
                               .clip = true,
                               .custom_opacity = visual != NULL,
                               .opacity = visual ? visual->opacity : 1},
                     bounds, card ? 110 : 120);
    if (visual && cui_last_error(ui) != CUI_OK) {
        cui_end_box(ui);
        return false;
    }
    if (panel && panel->shadow_count)
        cui_set_box_shadows(
            ui, panel->shadows, panel->shadow_count,
            (cui_corner_radii){panel->radius, panel->radius, panel->radius, panel->radius});
    cui_content_semantic(ui, id, card ? CUI_ROLE_GROUP : CUI_ROLE_LABEL, name, false, false, 0);
    cui_set_semantic_details(ui, id, (cui_semantic_details){.parent = o.trigger});
    if (!card) {
        size_t semantic_count = 0;
        const cui_semantic *semantics = cui_semantics(ui, &semantic_count);
        for (size_t i = 0; i < semantic_count; ++i) {
            if (semantics[i].id == o.trigger) {
                cui_semantic_details details = semantics[i].details;
                details.description = name;
                cui_set_semantic_details(ui, o.trigger, details);
                break;
            }
        }
    }
    return true;
}
static void cui_hover_panel_track(cui_context *ui, const cui_hover_panel_measure *measure) {
    if (measure->retained)
        (void)cui_set_prepaint(ui,
                               (cui_prepaint_options){.callback = cui_hover_panel_measure_current,
                                                      .payload = measure,
                                                      .payload_bytes = sizeof(*measure),
                                                      .command_budget = 1});
}
static bool cui_tooltip_scoped_panel(cui_context *ui, cui_id id, const cui_theme *theme,
                                     cui_hover_state *state, cui_str text,
                                     cui_hover_options options, cui_control_label_type type,
                                     cui_color ink) {
    const cui_popover_style panel = {.background = theme->surface,
                                     .border = theme->border,
                                     .border_width = 1,
                                     .radius = theme->radius,
                                     .padding = theme->padding};
    if (!isfinite(options.width) || options.width <= 0) {
        float text_width = 0;
        const float maximum = 200;
        const float padding = cui_hover_panel_padding(panel.padding, maximum);
        if (cui_core_preferred_paragraph_width(ui, text, type.size, type.line_height, type.style,
                                               true, &text_width))
            options.width = fminf(maximum, fmaxf(1, ceilf(text_width) + 2 * padding));
    }
    cui_hover_panel_measure measure = {0};
    const cui_hover_panel_spec spec = {.track_trigger = true, .measure = &measure, .style = &panel};
    if (!cui_content_hover_panel(ui, id, theme, state, text, options, spec))
        return false;
    cui_begin_box(ui, cui_content_child(id, 17),
                  (cui_box){.width = measure.content_width, .fixed_width = true});
    if (text.length && measure.content_width > 0)
        (void)cui_text_paragraph(ui, text,
                                 (cui_text_paragraph_options){.font_size = type.size,
                                                              .line_height = type.line_height,
                                                              .style = type.style,
                                                              .alignment = CUI_TEXT_ALIGN_CENTER,
                                                              .paint.color = ink});
    cui_hover_panel_track(ui, &measure);
    cui_end_box(ui);
    cui_end_box(ui);
    return true;
}
bool cui_content_tooltip(cui_context *ui, cui_id id, const cui_theme *t, cui_hover_state *state,
                         cui_str text, cui_hover_options options, cui_text_defaults_v2 defaults) {
    if (!ui || !t || !state)
        return false;
    cui_content_hover_reduce(ui, id, state, options, false, CUI_HOVER_CARD_UNSCOPED);
    if (!state->open)
        return false;
    const cui_color ink = (defaults.fields & CUI_TEXT_DEFAULT_COLOR) ? defaults.color : t->text;
    if (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) {
        const cui_control_label_type type = cui_control_label_typography(
            ui, defaults, cui_content_positive(t->font_size, 16), 0, true);
        return cui_tooltip_scoped_panel(ui, id, t, state, text, options, type, ink);
    }
    if (!cui_content_hover_panel(ui, id, t, state, text, options, (cui_hover_panel_spec){0}))
        return false;
    cui_text(ui, text, t->font_size, ink);
    cui_end_box(ui);
    return true;
}
bool cui_tooltip(cui_context *ui, cui_id id, const cui_theme *t, cui_hover_state *state,
                 cui_str text, cui_hover_options options) {
    return cui_content_tooltip(ui, id, t, state, text, options, cui_get_text_defaults_v2(ui));
}
bool cui_content_begin_hover_card_model(cui_context *ui, cui_id id, const cui_theme *t,
                                        cui_hover_state *state, cui_str name,
                                        cui_hover_options options, bool update_model,
                                        const cui_popover_style *panel, bool text_override,
                                        const cui_hover_card_placement *placement,
                                        cui_hover_card_scope scope) {
    if (!ui || !t || !state)
        return false;
    if (update_model)
        cui_content_hover_reduce(ui, id, state, options, true, scope);
    const bool focus_scope = scope != CUI_HOVER_CARD_UNSCOPED;
    const cui_focus_scope_options_v1 focus = {
        .escape_trigger = scope == CUI_HOVER_CARD_ROUTED_SCOPE ? options.trigger : 0};
    if (focus_scope && (!state->open || !cui_begin_focus_scope_v1(ui, id, focus)))
        return false;
    cui_hover_panel_measure measure = {0};
    cui_hover_panel_spec spec = {
        .card = true, .measure = &measure, .style = panel, .position = placement};
    if (!cui_content_hover_panel(ui, id, t, state, name, options, spec)) {
        if (focus_scope)
            cui_end_focus_scope(ui);
        return false;
    }
    /* A clipping container permits horizontal overflow in Clay. Constrain a
     * non-scrolling inner content box so text actually reflows at card width. */
    cui_begin_box(ui, cui_content_child(id, 17),
                  (cui_box){.width = measure.content_width, .fixed_width = true, .gap = t->gap});
    if (text_override)
        cui_set_text_defaults(
            ui, (cui_text_defaults){.custom_color = true, .color = panel->foreground});
    cui_hover_panel_track(ui, &measure);
    if (focus_scope && cui_last_error(ui) != CUI_OK) {
        cui_end_hover_card(ui);
        cui_end_focus_scope(ui);
        return false;
    }
    return true;
}
bool cui_begin_hover_card(cui_context *ui, cui_id id, const cui_theme *t, cui_hover_state *state,
                          cui_str name, cui_hover_options options) {
    return cui_content_begin_hover_card_model(ui, id, t, state, name, options, true, NULL, false,
                                              NULL, CUI_HOVER_CARD_UNSCOPED);
}
void cui_end_hover_card(cui_context *ui) {
    cui_end_box(ui);
    cui_end_box(ui);
}

static cui_hover_event_result cui_content_hover_observe(cui_context *ui, cui_id id, uint64_t frame,
                                                        bool previous, bool open, bool admitted,
                                                        cui_hover_handler handler) {
    cui_hover_event_result result = {
        .valid = true, .control_result = admitted, .changed = previous != open};
    if (result.changed && frame && frame == cui_frame_sequence(ui) && handler.on_change) {
        cui_hover_lifecycle_event event = {0};
        (void)cui_component_event_init(&event.event, CUI_COMPONENT_EVENT_LIFECYCLE, id,
                                       CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
        event.event.flags = CUI_COMPONENT_EVENT_HAS_FRAME;
        event.event.frame_sequence = frame;
        event.previous_open = previous;
        event.open = open;
        result.change_count = 1;
        handler.on_change(handler.user, &event);
    }
    return result;
}
static cui_hover_event_result cui_content_hover_events(cui_context *ui, cui_id id,
                                                       const cui_theme *theme,
                                                       cui_hover_state *state, cui_str name,
                                                       cui_hover_options options,
                                                       cui_hover_handler handler, bool card) {
    if (!ui || !id || !theme || !state)
        return (cui_hover_event_result){0};
    bool previous = state->open;
    uint64_t frame = cui_frame_sequence(ui);
    bool admitted = card ? cui_begin_hover_card(ui, id, theme, state, name, options)
                         : cui_tooltip(ui, id, theme, state, name, options);
    return cui_content_hover_observe(ui, id, frame, previous, state->open, admitted, handler);
}
cui_hover_event_result cui_tooltip_events(cui_context *ui, cui_id id, const cui_theme *theme,
                                          cui_hover_state *state, cui_str text,
                                          cui_hover_options options, cui_hover_handler handler) {
    return cui_content_hover_events(ui, id, theme, state, text, options, handler, false);
}
cui_hover_event_result cui_begin_hover_card_events(cui_context *ui, cui_id id,
                                                   const cui_theme *theme, cui_hover_state *state,
                                                   cui_str name, cui_hover_options options,
                                                   cui_hover_handler handler) {
    return cui_content_hover_events(ui, id, theme, state, name, options, handler, true);
}

static bool cui_tooltip_composed_panel(cui_context *ui, cui_id id, const cui_theme *theme,
                                       cui_hover_state *state, cui_hover_options options,
                                       cui_tooltip_presentation_v1 p, cui_str description,
                                       const cui_tooltip_visual *visual) {
    const cui_text_defaults_v2 defaults = cui_get_text_defaults_v2(ui);
    const bool scoped = (defaults.fields & ~CUI_TEXT_DEFAULT_COLOR) != 0;
    const float font =
        cui_content_positive(defaults.font_size, cui_content_positive(theme->font_size, 16));
    const cui_control_label_type body =
        cui_control_label_typography(ui, defaults, font * .875f, 0, false);
    const cui_control_label_type hint =
        cui_control_label_typography(ui, defaults, font * .75f, 0, false);
    float text_width = p.content ? 64 : 0;
    float hint_width = 0;
    if (scoped) {
        if (!p.content)
            cui_core_preferred_wrapped_text_width(ui, p.text, body.size, body.line_height,
                                                  body.style, &text_width);
        if (p.shortcut.length)
            cui_core_preferred_wrapped_text_width(ui, p.shortcut, hint.size, hint.line_height,
                                                  hint.style, &hint_width);
    } else {
        if (!p.content)
            text_width = cui_measure_text(ui, p.text, body.size).width;
        if (p.shortcut.length)
            hint_width = cui_measure_text(ui, p.shortcut, hint.size).width;
    }
    text_width = ceilf(text_width);
    hint_width = ceilf(hint_width);
    const float gap = 8;
    cui_popover_style panel = {.background = theme->popover,
                               .foreground = theme->popover_foreground,
                               .border = theme->border,
                               .border_width = 1,
                               .radius = theme->radius,
                               .padding = 8};
    if (!isfinite(options.width) || options.width <= 0) {
        float preferred = 256;
        if (!p.content) {
            preferred = fminf(preferred, text_width + 2 * panel.padding +
                                             (p.shortcut.length ? gap + hint_width : 0));
        }
        options.width = preferred;
    }

    cui_hover_panel_measure measure = {0};
    cui_hover_panel_spec spec = {.measure = &measure, .style = &panel, .visual = visual};
    if (!cui_content_hover_panel(ui, id, theme, state, description, options, spec))
        return false;

    bool beside =
        p.shortcut.length && measure.content_width - hint_width - gap >= fminf(text_width, 64);
    float body_width = beside ? measure.content_width - hint_width - gap : measure.content_width;
    cui_begin_box(ui, cui_content_child(id, 17),
                  (cui_box){.width = measure.content_width,
                            .fixed_width = true,
                            .inert = true,
                            .row = beside,
                            .gap = beside ? gap : 4,
                            .align_y = CUI_ALIGN_CENTER});
    cui_hover_panel_track(ui, &measure);
    cui_set_text_defaults(ui, (cui_text_defaults){.font_size = body.size,
                                                  .custom_color = true,
                                                  .color = panel.foreground});
    cui_begin_box(ui, 0, (cui_box){.width = body_width, .fixed_width = true});
    if (p.content)
        p.content(ui, theme, panel.foreground, p.user);
    else
        cui_text_ex(ui, p.text, body.size, panel.foreground, body.line_height, body.style);
    cui_end_box(ui);
    if (p.shortcut.length) {
        cui_begin_box(
            ui, 0,
            (cui_box){.width = beside ? hint_width : measure.content_width, .fixed_width = true});
        cui_text_ex(ui, p.shortcut, hint.size, theme->muted, hint.line_height, hint.style);
        cui_end_box(ui);
    }
    cui_end_box(ui);
    cui_end_box(ui);
    return true;
}

static cui_str cui_tooltip_description(cui_tooltip_presentation_v1 p) {
    return p.description.length ? p.description : p.text;
}
static bool cui_tooltip_content_valid(cui_tooltip_presentation_v1 p) {
    cui_str description = cui_tooltip_description(p);
    return description.length && description.data && (!p.shortcut.length || p.shortcut.data) &&
           (p.content ? p.description.length != 0 : p.text.length && p.text.data);
}

cui_hover_event_result cui_tooltip_present_v1(cui_context *ui, cui_id id, const cui_theme *theme,
                                              cui_hover_state *state, cui_hover_options options,
                                              cui_tooltip_presentation_v1 p,
                                              cui_hover_handler handler) {
    if (!ui || !id || !theme || !state || !options.trigger || !cui_tooltip_content_valid(p))
        return (cui_hover_event_result){0};
    bool previous = state->open;
    uint64_t frame = cui_frame_sequence(ui);
    cui_content_hover_reduce(ui, id, state, options, false, CUI_HOVER_CARD_UNSCOPED);
    bool admitted = state->open && cui_tooltip_composed_panel(ui, id, theme, state, options, p,
                                                              cui_tooltip_description(p), NULL);
    return cui_content_hover_observe(ui, id, frame, previous, state->open, admitted, handler);
}

enum { CUI_TOOLTIP_MOTION_NONE, CUI_TOOLTIP_MOTION_ENTER, CUI_TOOLTIP_MOTION_SWITCH };

static bool cui_tooltip_target_valid(const cui_tooltip_target_v1 *target) {
    cui_rect viewport = target->hover.viewport;
    return target->panel && target->hover.trigger && target->panel != target->hover.trigger &&
           cui_tooltip_content_valid(target->content) && isfinite(viewport.x) &&
           isfinite(viewport.y) && isfinite(viewport.w) && isfinite(viewport.h) && viewport.w > 0 &&
           viewport.h > 0 && isfinite(viewport.x + viewport.w) && isfinite(viewport.y + viewport.h);
}

static bool cui_tooltip_trigger_enabled(cui_context *ui, const cui_tooltip_target_v1 *target) {
    if (target->hover.disabled)
        return false;
    size_t count;
    const cui_semantic *semantics = cui_semantics(ui, &count);
    for (size_t i = 0; i < count; ++i) {
        if (semantics[i].id == target->hover.trigger) {
            cui_rect bounds = cui_bounds(ui, target->hover.trigger);
            return !semantics[i].disabled && bounds.w > 0 && bounds.h > 0;
        }
    }
    return false;
}

static bool cui_tooltip_group_dismissed(cui_context *ui, const cui_tooltip_target_v1 *targets,
                                        size_t count) {
    size_t event_count;
    const cui_event *events = cui_frame_events(ui, &event_count);
    for (size_t i = 0; i < event_count; ++i) {
        const cui_event *event = &events[i];
        if (event->type == CUI_EVENT_KEY_DOWN && event->key == CUI_KEY_ESCAPE)
            return true;
        if (event->type != CUI_EVENT_POINTER_DOWN || event->pointer_type == CUI_POINTER_TOUCH ||
            event->pointer_button != CUI_POINTER_PRIMARY)
            continue;
        cui_id trigger = cui_event_target(ui, i);
        for (size_t j = 0; trigger && j < count; ++j)
            if (targets[j].hover.trigger == trigger && cui_tooltip_trigger_enabled(ui, &targets[j]))
                return true;
    }
    return false;
}

static void cui_tooltip_group_clear_wait(cui_tooltip_group_state_v1 *state) {
    state->waiting_panel = 0;
    state->waiting_trigger = 0;
    state->show_at = 0;
}

static const cui_tooltip_target_v1 *cui_tooltip_group_select(cui_context *ui,
                                                             cui_tooltip_group_state_v1 *state,
                                                             const cui_tooltip_target_v1 *active,
                                                             const cui_tooltip_target_v1 *candidate,
                                                             double now) {
    if (!active || (state->hide_at && now >= state->hide_at)) {
        active = NULL;
        state->hide_at = 0;
        state->motion = CUI_TOOLTIP_MOTION_NONE;
    }
    if (!candidate) {
        cui_tooltip_group_clear_wait(state);
        if (active && !state->hide_at)
            state->hide_at = now + .300;
        return active;
    }
    state->hide_at = 0;
    if (active) {
        if (active != candidate) {
            cui_rect previous = cui_bounds(ui, active->hover.trigger);
            cui_rect next = cui_bounds(ui, candidate->hover.trigger);
            state->switch_dx = (previous.x - next.x) + (previous.w - next.w) * .5f;
            state->motion_start = now;
            state->motion = fabsf(previous.y - next.y) < 10 && state->switch_dx != 0
                                ? CUI_TOOLTIP_MOTION_SWITCH
                                : CUI_TOOLTIP_MOTION_NONE;
        }
        return candidate;
    }
    if (state->waiting_panel != candidate->panel ||
        state->waiting_trigger != candidate->hover.trigger) {
        state->waiting_panel = candidate->panel;
        state->waiting_trigger = candidate->hover.trigger;
        state->show_at = now + .500;
    }
    if (now < state->show_at)
        return NULL;
    cui_tooltip_group_clear_wait(state);
    state->motion_start = now;
    state->motion = CUI_TOOLTIP_MOTION_ENTER;
    return candidate;
}

static cui_tooltip_visual
cui_tooltip_group_visual(cui_context *ui, cui_tooltip_group_state_v1 *state, bool reduced_motion) {
    cui_tooltip_visual visual = {.opacity = 1};
    bool entering = state->motion == CUI_TOOLTIP_MOTION_ENTER;
    double duration = entering ? .150 : .200;
    if (reduced_motion || state->now_seconds >= state->motion_start + duration)
        state->motion = CUI_TOOLTIP_MOTION_NONE;
    if (state->motion) {
        float progress = (float)((state->now_seconds - state->motion_start) / duration);
        if (entering) {
            float remaining = 1 - progress;
            float rest = remaining * remaining * remaining;
            visual.y = 4 * rest;
            visual.opacity = 1 - rest;
        } else {
            float half = progress < .5f ? progress : 1 - progress;
            float fraction = 4 * half * half * half;
            visual.x = state->switch_dx * (progress < .5f ? 1 - fraction : fraction);
        }
        cui_invalidate(ui);
    }
    return visual;
}

cui_tooltip_group_result_v1 cui_tooltip_group_v1(cui_context *ui, const cui_theme *theme,
                                                 cui_tooltip_group_state_v1 *state,
                                                 const cui_tooltip_target_v1 *targets, size_t count,
                                                 cui_tooltip_group_options_v1 options,
                                                 cui_tooltip_group_handler_v1 handler) {
    cui_tooltip_group_result_v1 result = {0};
    uint64_t frame = cui_frame_sequence(ui);
    double now = options.now_seconds;
    if (!frame || !theme || !state || state->frame == frame || (!targets && count) ||
        !isfinite(now) || now < 0)
        return result;
    for (size_t i = 0; i < count; ++i)
        if (!cui_tooltip_target_valid(&targets[i]))
            return result;
    cui_tooltip_group_state_v1 model = {0};
    if (state->frame && state->frame == frame - 1) {
        if (now < state->now_seconds)
            return result;
        model = *state;
    }
    cui_id previous_panel = model.panel, previous_trigger = model.trigger;
    bool enabled = !options.disabled && cui_pointer_scope_allowed(ui, 0);
    const cui_tooltip_target_v1 *active = NULL, *hovered = NULL, *focused = NULL;
    if (enabled && count) {
        cui_pointer_type source;
        bool pointer_hover = cui_pointer_source(ui, &source) && source != CUI_POINTER_TOUCH;
        cui_id focus = options.keyboard_focus ? cui_focused(ui) : 0;
        for (size_t i = 0; i < count; ++i) {
            const cui_tooltip_target_v1 *t = &targets[i];
            cui_id trigger = t->hover.trigger;
            if (!cui_tooltip_trigger_enabled(ui, t))
                continue;
            if (t->panel == model.panel && trigger == model.trigger)
                active = t;
            if (!hovered && pointer_hover && cui_hovered(ui, trigger))
                hovered = t;
            if (focus == trigger && cui_interaction_state(ui, trigger).focus_visible)
                focused = t;
        }
    }
    const cui_tooltip_target_v1 *candidate = hovered ? hovered : focused;
    cui_id candidate_id = candidate ? candidate->hover.trigger : 0;
    if (model.suppressed_trigger != candidate_id)
        model.suppressed_trigger = 0;
    if (enabled && count && cui_tooltip_group_dismissed(ui, targets, count)) {
        model.suppressed_trigger = candidate_id;
        active = NULL;
    }
    if (model.suppressed_trigger)
        candidate = NULL;
    active = cui_tooltip_group_select(ui, &model, active, candidate, now);
    model.frame = frame;
    model.now_seconds = now;
    model.panel = active ? active->panel : 0;
    model.trigger = active ? active->hover.trigger : 0;
    *state = model;
    bool admitted = false;
    if (active) {
        cui_tooltip_visual visual = cui_tooltip_group_visual(ui, state, options.reduced_motion);
        cui_hover_state open = {.open = true};
        admitted = cui_tooltip_composed_panel(ui, active->panel, theme, &open, active->hover,
                                              active->content,
                                              cui_tooltip_description(active->content), &visual);
    }
    result = (cui_tooltip_group_result_v1){
        .valid = true,
        .control_result = admitted,
        .changed = previous_panel != model.panel || previous_trigger != model.trigger,
        .panel = model.panel,
        .trigger = model.trigger,
        .next_wake_seconds = model.show_at ? model.show_at : model.hide_at};
    if (result.changed && handler.on_change && frame == cui_frame_sequence(ui)) {
        cui_tooltip_group_change_v1 event = {.previous_panel = previous_panel,
                                             .previous_trigger = previous_trigger,
                                             .panel = model.panel,
                                             .trigger = model.trigger};
        (void)cui_component_event_init(&event.event, CUI_COMPONENT_EVENT_LIFECYCLE,
                                       model.panel ? model.panel : previous_panel,
                                       CUI_COMPONENT_EVENT_SOURCE_UNKNOWN);
        event.event.flags = CUI_COMPONENT_EVENT_HAS_FRAME;
        event.event.frame_sequence = frame;
        result.change_count = 1;
        handler.on_change(handler.user, &event);
    }
    return result;
}
