/* SPDX-License-Identifier: MIT */
#include "cui/cui_clipboard.h"
#include "../core/cui_redraw_internal.h"
#include "../core/cui_text_input_internal.h"
#include <math.h>

bool cui_clipboard_complete(cui_clipboard_state *state, uint64_t ticket, bool copied) {
    if (!state || state->dispatching || !ticket || ticket != state->ticket ||
        state->pending_status != CUI_CLIPBOARD_PENDING)
        return false;
    state->pending_status = copied ? CUI_CLIPBOARD_COPIED : CUI_CLIPBOARD_DENIED;
    return true;
}
void cui_clipboard_cancel(cui_clipboard_state *state) {
    if (!state || state->dispatching)
        return;
    const uint64_t ticket = state->ticket;
    *state = (cui_clipboard_state){.ticket = ticket};
}

static void cui_clipboard_observe(cui_clipboard_state *state, cui_clipboard_result *result,
                                  cui_clipboard_behavior options, cui_clipboard_event event,
                                  double now) {
    result->status = event.status;
    ++result->completions;
    if (event.status == CUI_CLIPBOARD_COPIED) {
        state->copied_until = now + (options.feedback_seconds ? options.feedback_seconds : 2);
        event.event.kind = CUI_COMPONENT_EVENT_COMMIT;
    } else {
        event.event.kind = CUI_COMPONENT_EVENT_LIFECYCLE;
    }
    if (options.on_result)
        options.on_result(options.user, &event);
}

static void cui_clipboard_write(cui_clipboard_state *state, cui_clipboard_result *result,
                                cui_clipboard_behavior options, const cui_platform *platform,
                                cui_component_event_metadata evidence, double now) {
    if (!++state->ticket)
        ++state->ticket;
    cui_clipboard_event event = {.event = evidence, .ticket = state->ticket};
    ++result->attempts;
    cui_str value = options.value;
    if (!options.write && (!platform || !(platform->capabilities & CUI_PLATFORM_CLIPBOARD) ||
                           !platform->clipboard_set)) {
        event.status = CUI_CLIPBOARD_UNAVAILABLE;
    } else if ((options.get_value && !options.get_value(options.user, &value)) ||
               value.length > CUI_CLIPBOARD_MAX_BYTES || !cui_edit_valid_utf8(value)) {
        event.status = CUI_CLIPBOARD_INVALID_VALUE;
    } else {
        if (!value.data)
            value = cui_string("");
        event.bytes = value.length;
        if (options.write) {
            const cui_clipboard_request request = {evidence, state->ticket, value};
            event.status = options.write(options.user, &request);
        } else {
            event.status = platform->clipboard_set(platform->user, value) ? CUI_CLIPBOARD_COPIED
                                                                          : CUI_CLIPBOARD_DENIED;
        }
        if (event.status == CUI_CLIPBOARD_PENDING) {
            state->pending_status = result->status = CUI_CLIPBOARD_PENDING;
            state->pending_event = evidence;
            state->pending_bytes = event.bytes;
            return;
        }
        if (event.status == CUI_CLIPBOARD_COPIED)
            event.value = value;
        else
            event.status = CUI_CLIPBOARD_DENIED;
    }
    cui_clipboard_observe(state, result, options, event, now);
}

cui_clipboard_result cui_base_clipboard(cui_context *ui, cui_id id, cui_clipboard_state *state,
                                        cui_clipboard_behavior options) {
    cui_clipboard_result result = {0};
    if (!id || !state || state->dispatching || !cui_frame_is_submitting(ui) ||
        !isfinite(options.feedback_seconds) || options.feedback_seconds < 0 ||
        (options.accessibility_label.length && !options.accessibility_label.data))
        return result;
    const uint64_t frame = cui_frame_sequence(ui);
    if (!frame) {
        result.valid = true;
        return result;
    }
    if (state->frame == frame)
        return result;
    result.valid = true;
    const uint64_t next = state->frame == UINT64_MAX ? 1 : state->frame + 1;
    if (state->owner != id || frame != next || options.disabled)
        cui_clipboard_cancel(state);
    state->owner = id;
    state->frame = frame;
    state->dispatching = true;

    const double now = cui_frame_time(ui);
    const cui_str label =
        options.accessibility_label.length ? options.accessibility_label : cui_string("Copy");
    const cui_interaction trigger = cui_base_button(ui, id, label, options.disabled);
    if (state->pending_status >= CUI_CLIPBOARD_COPIED) {
        const cui_clipboard_event event = {.event = state->pending_event,
                                           .ticket = state->ticket,
                                           .status = state->pending_status,
                                           .bytes = state->pending_bytes};
        state->pending_status = CUI_CLIPBOARD_NONE;
        cui_clipboard_observe(state, &result, options, event, now);
    }
    const cui_platform *platform =
        options.platform ? options.platform : cui_core_edit_clipboard(ui);
    size_t count;
    (void)cui_frame_events(ui, &count);
    for (size_t i = 0; trigger.activated && i < count; ++i) {
        if (cui_event_accepted_activation(ui, i) != id)
            continue;
        cui_activation_snapshot snapshot;
        cui_component_event_metadata evidence;
        if (cui_event_activation_snapshot(ui, i, &snapshot) &&
            cui_component_event_from_activation(&evidence, CUI_COMPONENT_EVENT_REQUEST,
                                                &snapshot)) {
            cui_consume_event(ui, i);
            if (!state->pending_status && state->copied_until <= now)
                cui_clipboard_write(state, &result, options, platform, evidence, now);
        }
    }
    state->dispatching = false;
    result.pending = state->pending_status == CUI_CLIPBOARD_PENDING;
    result.copied = state->copied_until > now;
    cui_set_semantic_details(
        ui, id,
        (cui_semantic_details){.busy = result.pending,
                               .blocks_pointer_activation = options.disabled,
                               .description = result.copied ? cui_string("Copied") : (cui_str){0}});
    if (result.copied)
        cui_core_schedule_redraw(ui, state->copied_until - now);
    return result;
}
