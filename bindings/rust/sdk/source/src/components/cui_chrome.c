/* SPDX-License-Identifier: MIT */
#include "cui/cui_chrome.h"
#include "../core/cui_text_paint_internal.h"
#include "cui_chrome_layout_internal.h"
#include "cui_text_defaults_internal.h"
#include <math.h>
static cui_id cui_chrome_part(cui_id id, unsigned part) {
    return id ^ (UINT64_C(0x1cb2ea6581472f93) * (part + 1));
}
static bool cui_chrome_regions_valid(cui_id id, const cui_chrome_region regions[3]) {
    for (unsigned r = 0; r < 3; ++r) {
        if (regions[r].count && !regions[r].items)
            return false;
        for (size_t i = 0; i < regions[r].count; ++i) {
            cui_id item = regions[r].items[i].id;
            if (!item || item == id)
                return false;
            for (unsigned p = 0; p <= r; ++p)
                for (size_t j = 0; j < (p == r ? i : regions[p].count); ++j)
                    if (regions[p].items[j].id == item)
                        return false;
        }
    }
    return true;
}

typedef enum {
    CUI_CHROME_TEXT_LEGACY,
    CUI_CHROME_TEXT_PARAGRAPH,
    CUI_CHROME_TEXT_LINE
} cui_chrome_text_layout;

typedef struct {
    cui_control_label_type type;
    cui_color color;
    cui_chrome_text_layout layout;
} cui_chrome_text;

static cui_chrome_text cui_chrome_text_style(cui_context *ui, const cui_theme *theme,
                                             cui_text_defaults_v2 defaults, float line_height,
                                             cui_chrome_text_layout scoped) {
    return (cui_chrome_text){
        .type = cui_control_label_typography(ui, defaults, theme->font_size, line_height, true),
        .color = defaults.fields & CUI_TEXT_DEFAULT_COLOR ? defaults.color : theme->text,
        .layout = defaults.fields & ~CUI_TEXT_DEFAULT_COLOR ? scoped : CUI_CHROME_TEXT_LEGACY};
}

static void cui_chrome_item_draw(cui_context *ui, const cui_theme *theme,
                                 const cui_chrome_item *item, cui_chrome_text text, float width) {
    const bool fixed = width >= 0;
    cui_begin_box(ui, item->id, (cui_box){.width = fixed ? width : 0, .fixed_width = fixed});
    if (item->render)
        item->render(ui, theme, item->id, item->user);
    else {
        cui_interact(ui, item->id, CUI_ROLE_LABEL, item->text, false, false, 0);
        cui_set_tab_stop(ui, item->id, false);
        const cui_control_label_type type = text.type;
        if (text.layout == CUI_CHROME_TEXT_PARAGRAPH)
            (void)cui_text_paragraph_colored(ui, item->text, type.size, text.color,
                                             type.line_height, type.style, true, NULL, 0);
        else if (text.layout == CUI_CHROME_TEXT_LINE)
            cui_text_line(ui, item->text, type.size, text.color, type.line_height, type.style);
        else
            cui_text_ex(ui, item->text, type.size, text.color, type.line_height, type.style);
    }
    cui_end_box(ui);
}

static void cui_chrome_region_draw(cui_context *ui, cui_id id, const cui_theme *theme,
                                   cui_chrome_region region, float width, cui_align alignment,
                                   float gap, cui_chrome_text text, const float *label_widths) {
    cui_begin_box(ui, id,
                  (cui_box){.width = width,
                            .fixed_width = label_widths != NULL,
                            .row = true,
                            .align_x = alignment,
                            .align_y = CUI_ALIGN_CENTER,
                            .gap = gap});
    for (size_t i = 0; i < region.count; ++i)
        cui_chrome_item_draw(ui, theme, &region.items[i], text,
                             label_widths ? label_widths[i] : -1);
    cui_end_box(ui);
}

static cui_theme cui_status_bar_content_theme(const cui_theme *theme) {
    cui_theme content = *theme;
    content.font_size *= .75f;
    content.text = theme->muted;
    return content;
}

/* Preserve the narrower preferred widths and cap the widest at a common share
 * of the space left. Each pass removes at least one width from consideration. */
static void cui_status_bar_fit_widths(float *widths, size_t count, float available) {
    float sum = 0;
    for (size_t i = 0; i < count; ++i)
        sum += widths[i];
    if (sum <= available)
        return;
    float previous = 0;
    size_t remaining = count;
    while (remaining) {
        const float share = available / remaining;
        size_t fitted = 0;
        for (size_t i = 0; i < count; ++i) {
            if (widths[i] >= previous && widths[i] < share) {
                available -= widths[i];
                ++fitted;
            }
        }
        if (!fitted) {
            for (size_t i = 0; i < count; ++i)
                widths[i] = fminf(widths[i], share);
            return;
        }
        previous = share;
        remaining -= fitted;
    }
}

bool cui_status_bar_fit_labels(cui_context *ui, const cui_theme *theme,
                               const cui_chrome_region regions[3], cui_text_defaults_v2 defaults,
                               float width, bool measure_height, cui_status_bar_fit *fit) {
    if (width <= 0 || !isfinite(width))
        return false;
    const cui_theme content = cui_status_bar_content_theme(theme);
    const cui_chrome_text text = cui_chrome_text_style(
        ui, &content, defaults, content.font_size * 1.618034f, CUI_CHROME_TEXT_PARAGRAPH);
    const cui_control_label_type type = text.type;
    const float density = theme->font_size / 16;
    size_t outer_gaps = (regions[0].count != 0) + (regions[2].count != 0);
    size_t gaps = outer_gaps;
    for (unsigned r = 0; r < 3; ++r) {
        if (regions[r].count > CUI_STATUS_BAR_FIT_REGION_LIMIT)
            return false;
        if (regions[r].count)
            gaps += regions[r].count - 1;
    }
    const float spacing = fminf(8 * density, width / (2 * (gaps + 2)));
    *fit = (cui_status_bar_fit){.width = width, .inset = spacing, .gap = truncf(spacing)};
    /* Fit the label widths first, so even unusually narrow allocations leave
     * room for the actual gaps of each region. */
    const float available = width - 2 * fit->inset - gaps * fit->gap;
    for (unsigned r = 0; r < 3; ++r) {
        for (size_t i = 0; i < regions[r].count; ++i) {
            const cui_chrome_item *item = &regions[r].items[i];
            float *wanted = &fit->label_widths[r][i];
            if (item->render ||
                !cui_core_preferred_paragraph_width(ui, item->text, type.size, type.line_height,
                                                    type.style, true, wanted))
                return false;
            fit->region_widths[r] += *wanted;
        }
    }
    cui_status_bar_fit_widths(fit->region_widths, 3, available);
    for (unsigned r = 0; r < 3; ++r) {
        const size_t count = regions[r].count;
        cui_status_bar_fit_widths(fit->label_widths[r], count, fit->region_widths[r]);
        if (count)
            fit->region_widths[r] += (count - 1) * fit->gap;
    }
    /* The middle region gets all surplus so it can align between the ends. */
    fit->region_widths[1] = fmaxf(0, width - 2 * fit->inset - outer_gaps * fit->gap -
                                         fit->region_widths[0] - fit->region_widths[2]);
    if (measure_height) {
        float tallest = 0;
        for (unsigned r = 0; r < 3; ++r) {
            for (size_t i = 0; i < regions[r].count; ++i) {
                const cui_str label = regions[r].items[i].text;
                const float pixels = fmaxf(fit->label_widths[r][i], .001f);
                float height;
                if (!cui_core_measure_paragraph_height(ui, label, type.size, type.line_height,
                                                       type.style, CUI_TEXT_WRAP_WORDS, pixels,
                                                       &height))
                    return false;
                tallest = fmaxf(tallest, height);
            }
        }
        fit->height = tallest + 8 * density + 1;
    }
    return true;
}

static bool cui_status_bar_draw(cui_context *ui, cui_id id, const cui_theme *theme,
                                const cui_chrome_region regions[3], cui_status_bar_options o,
                                const cui_status_bar_fit *fit) {
    if (!ui || !id || !theme || !isfinite(theme->font_size) || theme->font_size <= 0 ||
        !isfinite(o.width) || o.width < -1 || !cui_chrome_regions_valid(id, regions))
        return false;
    float density = theme->font_size / 16;
    cui_box box = {.width = o.width > 0 ? o.width : -1,
                   .background = theme->status_bar,
                   .border = theme->status_bar_border,
                   .custom_border_edges = true,
                   .border_edges = {.top = 1},
                   .clip = true};
    if (o.style)
        box = *o.style;
    if (fit) {
        box.width = fit->width;
        box.fixed_width = true;
    }
    cui_begin_box(ui, id, box);
    cui_interact(ui, id, CUI_ROLE_GROUP, o.name, false, false, 0);
    cui_set_tab_stop(ui, id, false);
    cui_begin_box(ui, cui_chrome_part(id, 0), (cui_box){.height = 4 * density + (o.style ? 0 : 1)});
    cui_end_box(ui);
    /* The outer clip otherwise lets a growing child retain its natural width.
     * Make the row follow the bar's allocation so it can shrink its regions. */
    const bool bounded = box.clip && !box.row && (box.width != 0 || box.fixed_width);
    cui_begin_box(ui, cui_chrome_part(id, 1),
                  (cui_box){.width = bounded ? 1 : -1, .width_percent = bounded, .row = true});
    const float inset = fit ? fit->inset : 8 * density;
    const float gap = fit ? fit->gap : 8 * density;
    cui_begin_box(ui, cui_chrome_part(id, 2), (cui_box){.width = inset});
    cui_end_box(ui);
    cui_begin_box(ui, cui_chrome_part(id, 3),
                  (cui_box){.width = -1, .row = true, .align_y = CUI_ALIGN_CENTER, .gap = gap});
    const cui_theme content = cui_status_bar_content_theme(theme);
    cui_chrome_text text =
        cui_chrome_text_style(ui, &content, cui_get_text_defaults_v2(ui),
                              content.font_size * 1.618034f, CUI_CHROME_TEXT_PARAGRAPH);
    if (fit)
        text.layout = CUI_CHROME_TEXT_PARAGRAPH;
    for (unsigned r = 0; r < 3; ++r) {
        if (r != 1 && !regions[r].count)
            continue;
        const cui_align align =
            r == 1 ? cui_status_bar_center_alignment(regions[0].count != 0, regions[2].count != 0)
                   : CUI_ALIGN_START;
        cui_chrome_region_draw(ui, cui_chrome_part(id, 4 + r), &content, regions[r],
                               fit      ? fit->region_widths[r]
                               : r == 1 ? -1
                                        : 0,
                               align, gap, text, fit ? fit->label_widths[r] : NULL);
    }
    cui_end_box(ui);
    cui_begin_box(ui, cui_chrome_part(id, 7), (cui_box){.width = inset});
    cui_end_box(ui);
    cui_end_box(ui);
    cui_begin_box(ui, cui_chrome_part(id, 8), (cui_box){.height = 4 * density});
    cui_end_box(ui);
    cui_end_box(ui);
    return true;
}

bool cui_status_bar(cui_context *ui, cui_id id, const cui_theme *theme, cui_chrome_region left,
                    cui_chrome_region center, cui_chrome_region right, cui_status_bar_options o) {
    return cui_status_bar_draw(ui, id, theme, (cui_chrome_region[]){left, center, right}, o, NULL);
}

bool cui_status_bar_draw_fit(cui_context *ui, cui_id id, const cui_theme *theme,
                             const cui_chrome_region regions[3], cui_str name,
                             const cui_status_bar_fit *fit) {
    return cui_status_bar_draw(ui, id, theme, regions, (cui_status_bar_options){.name = name}, fit);
}

/* A one-pixel-wide immutable strip retains the source vertical gradient while
 * using the existing bitmap renderer and per-context resource lifetime. */
#include "cui/cui_icon.h"
typedef struct {
    unsigned char pixels[34 * 4];
    bool initialized;
} cui_title_gradient;
static bool cui_title_background(cui_context *ui, cui_id id, const cui_theme *theme) {
    cui_color bottom = theme->title_bar;
    cui_color top = {(uint8_t)((55u * bottom.r + 45u * theme->background.r) / 100u),
                     (uint8_t)((55u * bottom.g + 45u * theme->background.g) / 100u),
                     (uint8_t)((55u * bottom.b + 45u * theme->background.b) / 100u),
                     (uint8_t)((55u * bottom.a + 45u * theme->background.a) / 100u)};
    const unsigned char colors[] = {top.r,    top.g,    top.b,    top.a,
                                    bottom.r, bottom.g, bottom.b, bottom.a};
    uint64_t key = UINT64_C(0x291753bac4035ef1);
    for (size_t i = 0; i < sizeof colors; ++i)
        key = (key ^ colors[i]) * UINT64_C(1099511628211);
    if (!key)
        key = 1;
    cui_title_gradient *gradient = cui_resource_get(ui, id, key, sizeof(*gradient), NULL, NULL);
    if (!gradient)
        return false;
    if (!gradient->initialized) {
        for (unsigned y = 0; y < 34; ++y)
            for (unsigned channel = 0; channel < 4; ++channel)
                gradient->pixels[y * 4 + channel] =
                    (unsigned char)((colors[channel] * (33u - y) + colors[channel + 4] * y) / 33u);
        gradient->initialized = true;
    }
    return cui_set_bitmap_underlay(
        ui, (cui_underlay_layout){.grow_width = true, .grow_height = true},
        (cui_bitmap_paint){.bitmap = {gradient->pixels, 1, 34, 4, key}, .opacity = 1},
        (cui_corner_radii){0});
}
static bool cui_title_control(cui_context *ui, cui_id id, const cui_theme *theme,
                              cui_window_info info, cui_title_bar_options o,
                              cui_window_action action, const char *name, const char *icon) {
    cui_interaction input =
        cui_interact(ui, id, CUI_ROLE_BUTTON, cui_string(name), false, false, 0);
    bool close = action == CUI_WINDOW_CLOSE;
    cui_color foreground = theme->text, background = {0};
    if (input.pressed || input.hovered) {
        foreground = close ? theme->on_danger : theme->secondary_foreground;
        background =
            close ? input.pressed ? theme->buttons[CUI_THEME_BUTTON_DANGER].active : theme->danger
            : input.pressed ? theme->buttons[CUI_THEME_BUTTON_SECONDARY].active
                            : theme->secondary_hover;
    }
    cui_begin_box(ui, id,
                  (cui_box){.width = 34,
                            .height = -1,
                            .align_x = CUI_ALIGN_CENTER,
                            .align_y = CUI_ALIGN_CENTER,
                            .background = background});
    cui_icon_named(
        ui, cui_chrome_part(id, 14), theme, cui_string(icon),
        (cui_icon_options){.size = CUI_ICON_SMALL, .color = foreground, .custom_color = true});
    cui_end_box(ui);
    if (!input.activated)
        return false;
    if (close && o.on_close) {
        o.on_close(o.close_user);
        return true;
    }
    return (info.actions & (1u << action)) && o.host && o.host->perform &&
           o.host->perform(o.host->user, action, 0, 0);
}
bool cui_title_bar(cui_context *ui, cui_id id, const cui_theme *theme, cui_title_bar_state *state,
                   const cui_chrome_item *items, size_t count, cui_title_bar_options o) {
    cui_chrome_region regions[] = {{items, count}, {0}, {0}};
    if (!ui || !id || !theme || !state || !isfinite(o.width) || o.width < -1 ||
        !cui_chrome_regions_valid(id, regions))
        return false;
    cui_window_info info = {0};
    if (o.host && o.host->query)
        info = o.host->query(o.host->user);
    bool acted = cui_base_title_bar(ui, id, state, info, o);
    cui_box box = {.width = o.width > 0 ? o.width : -1,
                   .height = CUI_TITLE_BAR_DEFAULT_HEIGHT,
                   .row = true,
                   .align_y = CUI_ALIGN_CENTER,
                   .border = theme->title_bar_border,
                   .custom_border_edges = true,
                   .border_edges = {.bottom = 1}};
    if (o.style)
        box = *o.style;
    cui_begin_box(ui, id, box);
    if (!o.style)
        cui_title_background(ui, id, theme);
    float left = info.decoration == CUI_WINDOW_NATIVE_TRAFFIC_LIGHTS ? 80 : 12;
    cui_begin_box(ui, cui_chrome_part(id, 20), (cui_box){.width = left});
    cui_end_box(ui);
    const cui_chrome_text text =
        cui_chrome_text_style(ui, theme, cui_get_text_defaults_v2(ui), 0, CUI_CHROME_TEXT_LINE);
    cui_begin_box(ui, cui_chrome_part(id, 21),
                  (cui_box){.width = -1,
                            .height = -1,
                            .row = true,
                            .align_y = CUI_ALIGN_CENTER,
                            .clip = text.layout == CUI_CHROME_TEXT_LINE});
    if (info.fullscreen && info.decoration != CUI_WINDOW_BROWSER) {
        cui_begin_box(ui, cui_chrome_part(id, 22), (cui_box){.width = 12});
        cui_end_box(ui);
    }
    for (size_t i = 0; i < count; ++i) {
        const cui_chrome_item *item = &items[i];
        cui_chrome_item_draw(ui, theme, item, text, -1);
        if (i + 1 < count) {
            cui_begin_box(ui, cui_chrome_part(item->id, 24), (cui_box){.width = -1});
            cui_end_box(ui);
        }
    }
    cui_end_box(ui);
    if (info.decoration == CUI_WINDOW_CLIENT_DECORATED) {
        if (info.actions & (1u << CUI_WINDOW_MINIMIZE))
            acted |= cui_title_control(ui, cui_title_bar_control_id(id, 0), theme, info, o,
                                       CUI_WINDOW_MINIMIZE, "Minimize window", "window-minimize");
        cui_window_action zoom = info.maximized ? CUI_WINDOW_RESTORE : CUI_WINDOW_MAXIMIZE;
        if (info.actions & (1u << zoom))
            acted |= cui_title_control(ui, cui_title_bar_control_id(id, 1), theme, info, o, zoom,
                                       info.maximized ? "Restore window" : "Maximize window",
                                       info.maximized ? "window-restore" : "window-maximize");
        if ((info.actions & (1u << CUI_WINDOW_CLOSE)) || o.on_close)
            acted |= cui_title_control(ui, cui_title_bar_control_id(id, 2), theme, info, o,
                                       CUI_WINDOW_CLOSE, "Close window", "window-close");
    }
    cui_end_box(ui);
    return acted;
}
