/* SPDX-License-Identifier: MIT */
#include "../base/cui_dialog_internal.h"
#include "../base/cui_root_internal.h"
#include "../core/cui_focus_entry_internal.h"
#include "cui/cui_dialog_composition_styled.h"
#include <math.h>
#include <string.h>

/* The existing callback field tags composed entries without changing the
 * caller-owned Root or stack record ABI. This callback is never submitted. */
static void cui_root_composed_dialog_marker(cui_context *ui, void *user) {
    (void)ui;
    (void)user;
}

bool cui_root_dialog_open_composed_v1(cui_root *root, cui_context *ui,
                                      cui_root_composed_dialog_v1 *dialog, cui_id trigger) {
    if (!ui || !dialog || !dialog->layout || !dialog->layout->surface ||
        dialog->layout->surface->overlay.open ||
        !cui_dialog_composition_valid_v1(dialog->composition) ||
        !isfinite(dialog->options.margin) || dialog->options.margin < 0)
        return false;
    cui_root_surface entry = {.surface = dialog->layout->surface,
                              .content = cui_root_composed_dialog_marker,
                              .user = dialog};
    if (!cui_root_dialog_register(root, entry))
        return false;
    if (cui_dialog_open_v1(ui, dialog->layout, trigger))
        return true;
    root->dialogs[--root->dialog_count] = (cui_root_surface){0};
    return false;
}

static cui_root_composed_sheet_v2 cui_root_read_composed_sheet(const cui_root_surface *entry) {
    if (entry->content == cui_root_composed_sheet_v2_marker)
        return *(const cui_root_composed_sheet_v2 *)entry->user;
    const cui_root_composed_sheet_v1 *sheet = entry->user;
    return (cui_root_composed_sheet_v2){.sheet = sheet->sheet,
                                        .composition =
                                            {
                                                .presentation = sheet->composition.presentation,
                                                .header = sheet->composition.header,
                                                .header_user = sheet->composition.header_user,
                                                .input = sheet->composition.nonmodal
                                                             ? CUI_SHEET_INPUT_NONMODAL_V1
                                                             : CUI_SHEET_INPUT_MODAL_V1,
                                            },
                                        .footer = sheet->footer,
                                        .footer_user = sheet->footer_user};
}
static bool cui_root_composed_sheet_valid(const cui_root_composed_sheet_v2 *sheet) {
    return cui_root_sheet_entry_valid(sheet->sheet) && !sheet->sheet.surface->overlay.open &&
           sheet->sheet.options.edge >= CUI_SHEET_LEFT &&
           sheet->sheet.options.edge <= CUI_SHEET_BOTTOM &&
           sheet->composition.input >= CUI_SHEET_INPUT_MODAL_V1 &&
           sheet->composition.input <= CUI_SHEET_INPUT_TRAPPED_FOCUS_V1 &&
           cui_sheet_style_valid_v1(sheet->composition.presentation.style) &&
           cui_sheet_insets_valid_v1(sheet->composition.presentation.insets);
}
static void cui_root_mount_composed_sheet(cui_root *root, cui_context *ui, cui_root_surface entry,
                                          const cui_root_composed_sheet_v2 *sheet, cui_id trigger) {
    cui_surface_state *surface = sheet->sheet.surface;
    entry.surface = surface;
    root->sheet = entry;
    surface->overlay.modal = sheet->composition.input == CUI_SHEET_INPUT_MODAL_V1;
    surface->on_close = sheet->sheet.options.on_close;
    surface->close_user = sheet->sheet.options.close_user;
    cui_surface_open(ui, surface, trigger);
}
static bool cui_root_register_composed_sheet(cui_root *root, cui_context *ui,
                                             cui_root_surface entry, cui_id trigger) {
    if (!root || !root->initialized || !ui || !entry.user ||
        cui_root_sheet_is_composed(&root->sheet) ||
        (root->sheet.surface && root->sheet.surface->overlay.open))
        return false;
    cui_root_composed_sheet_v2 sheet = cui_root_read_composed_sheet(&entry);
    if (!cui_root_composed_sheet_valid(&sheet))
        return false;
    cui_root_mount_composed_sheet(root, ui, entry, &sheet, trigger);
    return true;
}
bool cui_root_sheet_open_composed_v1(cui_root *root, cui_context *ui,
                                     cui_root_composed_sheet_v1 *sheet, cui_id trigger) {
    return cui_root_register_composed_sheet(root, ui, (cui_root_surface){.user = sheet}, trigger);
}
bool cui_root_sheet_open_composed_v2(cui_root *root, cui_context *ui,
                                     cui_root_composed_sheet_v2 *sheet, cui_id trigger) {
    return cui_root_register_composed_sheet(
        root, ui, (cui_root_surface){.content = cui_root_composed_sheet_v2_marker, .user = sheet},
        trigger);
}

bool cui_root_sheet_replace_composed_v2(cui_root *root, cui_context *ui,
                                        cui_root_composed_sheet_v2 *next) {
    if (!root || !root->initialized || !next || !cui_root_sheet_is_composed(&root->sheet) ||
        !root->sheet.surface->overlay.open || !cui_root_composed_sheet_valid(next))
        return false;
    cui_surface_state *outgoing = root->sheet.surface;
    cui_id trigger = outgoing->overlay.trigger;
    cui_id restore = next->composition.input == CUI_SHEET_INPUT_NONMODAL_V1 ? trigger : 0;
    if (!cui_core_replace_unsubmitted_scope(ui, outgoing->overlay.id,
                                            next->sheet.surface->overlay.id, restore))
        return false;
    cui_surface_closed_fn close = outgoing->on_close;
    void *user = outgoing->close_user;
    cui_root_release_composed_sheet(root);
    cui_surface_result result = cui_sheet_finish_replacement(ui, outgoing);
    cui_root_mount_composed_sheet(
        root, ui, (cui_root_surface){.content = cui_root_composed_sheet_v2_marker, .user = next},
        next, trigger);
    /* Preserve an absent original opener as well as an explicit one. */
    next->sheet.surface->overlay.trigger = trigger;
    if (close) {
        cui_core_borrow_frame_for_callback(ui, true);
        close(user, result);
        cui_core_borrow_frame_for_callback(ui, false);
    }
    return true;
}

static void cui_root_reclaim_composed_dialogs(cui_root *root) {
    size_t remaining = 0;
    for (size_t i = 0; i < root->dialog_count; ++i) {
        cui_root_surface entry = root->dialogs[i];
        if (entry.content != cui_root_composed_dialog_marker || entry.surface->overlay.open)
            root->dialogs[remaining++] = entry;
    }
    while (root->dialog_count > remaining)
        root->dialogs[--root->dialog_count] = (cui_root_surface){0};
}

static bool cui_root_render_dialog(cui_context *ui, const cui_theme *theme, cui_rect viewport,
                                   int16_t layer, cui_root_surface entry) {
    if (entry.content == cui_root_composed_dialog_marker) {
        const cui_root_composed_dialog_v1 *dialog = entry.user;
        cui_surface_options options = dialog->options;
        options.viewport = viewport;
        options.layer = layer;
        if (!isfinite(options.margin) || options.margin < 0 || !dialog->layout ||
            dialog->layout->surface != entry.surface) {
            cui_report_diagnostic(ui, &(cui_diagnostic){.error = CUI_ERROR_INVALID_ACTION});
            return false;
        }
        options.margin = fminf(options.margin, fminf(viewport.w, viewport.h) * .49f);
        cui_dialog_sizing_v1 sizing;
        if (!cui_dialog_sizing_default_v1(options, &sizing))
            return false;
        if (dialog->refine_sizing)
            dialog->refine_sizing(viewport, &sizing, dialog->sizing_user);
        return cui_dialog_compose_v1(ui, theme, dialog->layout, options, &sizing,
                                     dialog->composition)
            .valid;
    }
    entry.options.viewport = viewport;
    entry.options.layer = layer;
    if (cui_surface_begin(ui, theme, entry.surface, entry.title, entry.description,
                          entry.options)) {
        entry.content(ui, entry.user);
        cui_surface_end(ui);
    }
    return true;
}

static cui_rect cui_root_reserve_composed_sheet(cui_rect viewport, cui_rect panel,
                                                cui_sheet_edge edge) {
    float x = fmaxf(viewport.x, panel.x);
    float y = fmaxf(viewport.y, panel.y);
    float right = fminf(viewport.x + viewport.w, panel.x + panel.w);
    float bottom = fminf(viewport.y + viewport.h, panel.y + panel.h);
    if (right <= x || bottom <= y)
        return viewport;
    switch (edge) {
    case CUI_SHEET_LEFT:
        viewport.w -= right - viewport.x;
        viewport.x = right;
        break;
    case CUI_SHEET_RIGHT:
        viewport.w = x - viewport.x;
        break;
    case CUI_SHEET_TOP:
        viewport.h -= bottom - viewport.y;
        viewport.y = bottom;
        break;
    case CUI_SHEET_BOTTOM:
        viewport.h = y - viewport.y;
        break;
    }
    return viewport;
}

static void cui_root_render_sheet(cui_context *ui, const cui_theme *theme, cui_root_surface entry,
                                  cui_rect *notification_viewport) {
    if (!entry.surface || !entry.surface->overlay.open)
        return;
    bool composed = cui_root_sheet_is_composed(&entry);
    cui_root_composed_sheet_v2 descriptor = composed ? cui_root_read_composed_sheet(&entry)
                                                     : (cui_root_composed_sheet_v2){.sheet = entry};
    cui_root_surface sheet = descriptor.sheet;
    sheet.options.viewport = *notification_viewport;
    sheet.options.layer = 1;
    bool shown = composed ? cui_sheet_begin_composed_v2(ui, theme, sheet.surface, sheet.title,
                                                        sheet.description, sheet.options,
                                                        descriptor.composition)
                          : cui_surface_begin(ui, theme, sheet.surface, sheet.title,
                                              sheet.description, sheet.options);
    if (!shown)
        return;
    if (composed)
        *notification_viewport = cui_root_reserve_composed_sheet(
            *notification_viewport, sheet.surface->overlay.bounds, sheet.options.edge);
    sheet.content(ui, sheet.user);
    if (descriptor.footer) {
        cui_surface_footer_begin(ui, theme);
        descriptor.footer(ui, descriptor.footer_user);
    }
    cui_surface_end(ui);
}

typedef struct {
    cui_root *root;
    const cui_theme *theme;
    cui_rect viewport;
    cui_id id;
    double now_seconds;
    bool responsive_notifications;
    bool notifications_submitted;
    bool dialogs_valid;
    cui_notification_advance notification_advance;
    cui_notification_handlers notification_handlers;
} cui_root_facility_frame;
static void cui_root_facilities(cui_context *ui, void *user) {
    cui_root_facility_frame *frame = user;
    cui_root *root = frame->root;
    cui_rect notification_viewport = frame->viewport;
    cui_root_render_sheet(ui, frame->theme, root->sheet, &notification_viewport);
    /* Take the snapshot before a facility callback can open another dialog.
     * Application and Sheet content ran first and can mount immediately. */
    size_t count = root->dialog_count;
    cui_root_surface dialogs[8];
    if (count)
        memcpy(dialogs, root->dialogs, count * sizeof dialogs[0]);
    for (size_t i = 0; i < count; i++) {
        cui_root_surface dialog = dialogs[i];
        if (dialog.surface && dialog.surface->overlay.open &&
            !cui_root_render_dialog(ui, frame->theme, frame->viewport, (int16_t)(3 + i * 2),
                                    dialog))
            frame->dialogs_valid = false;
    }
    cui_root_reclaim_composed_dialogs(root);
    if (root->sheet.surface && !root->sheet.surface->overlay.open)
        cui_root_release_composed_sheet(root);
    if (root->sheet.surface && root->sheet.surface->overlay.open &&
        !cui_root_sheet_is_composed(&root->sheet)) {
        cui_surface_options options = root->sheet.options;
        options.viewport = frame->viewport;
        cui_rect sheet = cui_surface_current_geometry(root->sheet.surface, options);
        switch (options.edge) {
        case CUI_SHEET_LEFT:
            notification_viewport.x += sheet.w;
            notification_viewport.w -= sheet.w;
            break;
        case CUI_SHEET_RIGHT:
            notification_viewport.w -= sheet.w;
            break;
        case CUI_SHEET_TOP:
            notification_viewport.y += sheet.h;
            notification_viewport.h -= sheet.h;
            break;
        case CUI_SHEET_BOTTOM:
            notification_viewport.h -= sheet.h;
            break;
        }
    }
    if (root->notifications) {
        cui_id scope = frame->id ^ UINT64_C(0x94fbd6a19873c20e);
        if (frame->notification_handlers.activation.fn || frame->notification_handlers.close.fn) {
            frame->notifications_submitted = cui_notifications_with_events(
                ui, scope, frame->theme, root->notifications, notification_viewport,
                frame->now_seconds, frame->responsive_notifications, frame->notification_handlers,
                &frame->notification_advance);
            return;
        }
        frame->notifications_submitted =
            frame->responsive_notifications
                ? cui_notifications_responsive(ui, scope, frame->theme, root->notifications,
                                               notification_viewport, frame->now_seconds,
                                               &frame->notification_advance)
                : cui_notifications_checked(ui, scope, frame->theme, root->notifications,
                                            notification_viewport, frame->now_seconds,
                                            &frame->notification_advance);
    }
}
bool cui_root_render_with_notification_events(cui_context *ui, cui_id id, cui_root *root,
                                              const cui_theme *theme, cui_rect viewport,
                                              const cui_root_style_override *instance_override,
                                              cui_root_content_fn content, void *content_user,
                                              double now_seconds, cui_root_render_options options,
                                              cui_notification_handlers notification_handlers) {
    if (!theme || !cui_root_dialog_stack_valid(root))
        return false;
    cui_root_facility_frame frame = {.root = root,
                                     .theme = theme,
                                     .viewport = viewport,
                                     .id = id,
                                     .dialogs_valid = true,
                                     .now_seconds = now_seconds,
                                     .responsive_notifications = options.responsive_notifications,
                                     .notification_handlers = notification_handlers};
    cui_root_style defaults = {.background = theme->background, .foreground = theme->text};
    bool rendered = cui_base_root_render(ui, id, root, viewport, defaults, instance_override,
                                         content, content_user, cui_root_facilities, &frame);
    if (rendered && frame.dialogs_valid && frame.notifications_submitted &&
        options.notification_advance)
        *options.notification_advance = frame.notification_advance;
    return rendered && frame.dialogs_valid;
}
bool cui_root_render_observe_notifications(cui_context *ui, cui_id id, cui_root *root,
                                           const cui_theme *theme, cui_rect viewport,
                                           const cui_root_style_override *instance_override,
                                           cui_root_content_fn content, void *content_user,
                                           double now_seconds, cui_root_render_options options,
                                           cui_notification_close_handler close_observer) {
    return cui_root_render_with_notification_events(
        ui, id, root, theme, viewport, instance_override, content, content_user, now_seconds,
        options, (cui_notification_handlers){.close = close_observer});
}
bool cui_root_render_with_options(cui_context *ui, cui_id id, cui_root *root,
                                  const cui_theme *theme, cui_rect viewport,
                                  const cui_root_style_override *instance_override,
                                  cui_root_content_fn content, void *content_user,
                                  double now_seconds, cui_root_render_options options) {
    return cui_root_render_with_notification_events(
        ui, id, root, theme, viewport, instance_override, content, content_user, now_seconds,
        options, (cui_notification_handlers){0});
}
bool cui_root_render(cui_context *ui, cui_id id, cui_root *root, const cui_theme *theme,
                     cui_rect viewport, const cui_root_style_override *instance_override,
                     cui_root_content_fn content, void *content_user, double now_seconds) {
    return cui_root_render_with_options(ui, id, root, theme, viewport, instance_override, content,
                                        content_user, now_seconds, (cui_root_render_options){0});
}
