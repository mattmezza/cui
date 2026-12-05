/* SPDX-License-Identifier: MIT */
#ifndef CUI_BRIDGE_H
#define CUI_BRIDGE_H
#include <stddef.h>
#include <stdint.h>
#if defined(_WIN32)
#if defined(CUI_BRIDGE_BUILD)
#define CUI_BRIDGE_API __declspec(dllexport)
#else
#define CUI_BRIDGE_API __declspec(dllimport)
#endif
#else
#define CUI_BRIDGE_API
#endif
#ifdef __cplusplus
extern "C" {
#endif

#define CUI_BRIDGE_ABI_VERSION 1u
#define CUI_BRIDGE_MAX_DEPTH 128u

typedef struct cui_bridge_app cui_bridge_app;
typedef struct {
    uint32_t slot, generation;
} cui_bridge_node;
typedef struct {
    float x, y, width, height;
} cui_bridge_rect;
/* Copied shadow authoring V1. Numeric RGBA is 0xRRGGBBAA; no borrowed fields.
 * The root setter accepts ROW/COLUMN/LABEL/BUTTON/INPUT/BADGE/BUTTON_GROUP.
 * The target setter uses this same record for its additional supported parts.
 * Layer size24: offsets0/4, sigma8, spread12, kind16, rgba20.
 * Style size224: header0/4/8/12, radii16/20/24/28, layers32.
 * Active layers require finite offsets/spread[-4096,4096], sigma[0,256],
 * kind0/1 and finite radii[0,16384]. Inactive layer slots are ignored.
 * Empty lists retain Core's permissive no-paint radii policy. */
typedef struct {
    float offset_x, offset_y, sigma, spread;
    uint32_t kind, rgba; /* kind0 DROP,1 INSET; sigma is NOT CSS blur radius. */
} cui_bridge_box_shadow_v1;
typedef struct {
    uint32_t struct_size, schema_version, count, reserved; /* exact size,1,0..8,0 */
    float top_left, top_right, bottom_left, bottom_right;
    cui_bridge_box_shadow_v1 layers[8];
} cui_bridge_box_shadows_v1;
/* Additive semantic targets. Query reports declared capability, never presence.
 * Record sizes16, schema1, reserved0. MAIN aliases one documented physical role.
 * Core control parts use the reviewed Row/Column ancestry (RadioGroup owns ITEM).
 * Old six-root setters and allowlist are unchanged. */
enum {
    CUI_BRIDGE_SHADOW_ROOT = 0,
    CUI_BRIDGE_SHADOW_MAIN = 1,
    CUI_BRIDGE_SHADOW_INDICATOR = 2,
    CUI_BRIDGE_SHADOW_TRACK = 3,
    CUI_BRIDGE_SHADOW_THUMB = 4,
    CUI_BRIDGE_SHADOW_CARD = 5,
    CUI_BRIDGE_SHADOW_POPUP = 6,
    CUI_BRIDGE_SHADOW_FILL = 7,
    CUI_BRIDGE_SHADOW_START_THUMB = 8,
    CUI_BRIDGE_SHADOW_END_THUMB = 9,
    CUI_BRIDGE_SHADOW_SEARCH = 10
};
enum {
    CUI_BRIDGE_SHADOW_SUPPORTED = 1,
    CUI_BRIDGE_SHADOW_NAMED_INDICATOR = 2,
    CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION = 4
};
typedef struct {
    uint32_t struct_size, schema_version, role, reserved;
} cui_bridge_shadow_target_v1;
typedef struct {
    uint32_t struct_size, schema_version, canonical_role, flags;
} cui_bridge_shadow_target_info_v1;
typedef enum {
    CUI_BRIDGE_OK = 0,
    CUI_BRIDGE_EMPTY,
    CUI_BRIDGE_CLOSED,
    CUI_BRIDGE_INVALID_ARGUMENT,
    CUI_BRIDGE_STALE_HANDLE,
    CUI_BRIDGE_CAPACITY,
    CUI_BRIDGE_OUT_OF_MEMORY,
    CUI_BRIDGE_INVALID_UTF8,
    CUI_BRIDGE_INVALID_STATE,
    CUI_BRIDGE_BACKEND_UNAVAILABLE,
    CUI_BRIDGE_CORE_ERROR
} cui_bridge_status;
typedef enum { CUI_BRIDGE_BACKEND_NONE = 0, CUI_BRIDGE_BACKEND_SDL = 1 } cui_bridge_backend;
CUI_BRIDGE_API uint32_t cui_bridge_theme_preset_count(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_theme_preset_name(uint32_t index, char *out_utf8,
                                                              uint32_t capacity,
                                                              uint32_t *out_length);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_theme_preset(cui_bridge_app *, uint32_t index);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_theme_preset(const cui_bridge_app *,
                                                             uint32_t *out_index);
/* Owner thread, between steps. Observe the SDL system color scheme and use the
 * supplied light and dark presets. An unknown scheme starts light and preserves
 * the previous direction while following. A successful set_theme_preset selects
 * an explicit override. The getter reports the selected palette preset, which
 * is also the active palette unless the app enables system high contrast.
 * Returns BACKEND_UNAVAILABLE on headless apps. Invalid pairs leave policy and
 * palette intact. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_follow_system_theme_v1(cui_bridge_app *,
                                                                   uint32_t light_preset,
                                                                   uint32_t dark_preset);
enum { CUI_BRIDGE_SYSTEM_HIGH_CONTRAST = 1u << 0, CUI_BRIDGE_SYSTEM_REDUCED_MOTION = 1u << 1 };
/* Owner thread, between steps. Follow the supplied preference bits on an SDL
 * app built with the optional Linux settings observer. Use zero to turn off
 * following and release the observer. Unknown settings keep the last applied
 * value while following, initially off. High contrast temporarily uses the
 * built-in high-contrast palette, independently of the selected preset and
 * its light/dark policy. Reduced motion applies through the Core context.
 * Unsupported nonzero requests and invalid masks leave the app unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_follow_system_accessibility_v1(cui_bridge_app *,
                                                                           uint32_t flags);
/* Copy the currently active preference bits. Failure leaves the output unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_active_system_accessibility_v1(cui_bridge_app *,
                                                                               uint32_t *out);
/* Clipboard calls must run on the SDL owner thread, outside a bridge step.
 * Headless apps report BACKEND_UNAVAILABLE. Reads copy before native storage expires. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_clipboard_set(cui_bridge_app *, const char *text_utf8);
CUI_BRIDGE_API cui_bridge_status cui_bridge_clipboard_get(cui_bridge_app *, char *out_utf8,
                                                          uint32_t capacity, uint32_t *out_length);
typedef enum {
    CUI_BRIDGE_ROW = 1,
    CUI_BRIDGE_COLUMN,
    CUI_BRIDGE_LABEL,
    CUI_BRIDGE_BUTTON,
    CUI_BRIDGE_CHECKBOX,
    CUI_BRIDGE_RADIO,
    CUI_BRIDGE_SWITCH,
    CUI_BRIDGE_TOGGLE,
    CUI_BRIDGE_SLIDER,
    CUI_BRIDGE_PROGRESS,
    CUI_BRIDGE_BADGE,
    CUI_BRIDGE_INPUT,
    CUI_BRIDGE_TEXTAREA,
    CUI_BRIDGE_NUMBER_INPUT,
    CUI_BRIDGE_COLLAPSIBLE,
    CUI_BRIDGE_ALERT,
    CUI_BRIDGE_RADIO_GROUP,
    CUI_BRIDGE_TABS,
    CUI_BRIDGE_ACCORDION,
    CUI_BRIDGE_ITEM,
    CUI_BRIDGE_SELECT,
    CUI_BRIDGE_COMBOBOX,
    CUI_BRIDGE_DROPDOWN_BUTTON,
    CUI_BRIDGE_DIALOG,
    CUI_BRIDGE_ALERT_DIALOG,
    CUI_BRIDGE_SHEET,
    CUI_BRIDGE_POPOVER,
    CUI_BRIDGE_TOOLTIP,
    CUI_BRIDGE_HOVER_CARD,
    CUI_BRIDGE_AVATAR,
    CUI_BRIDGE_BUBBLE,
    CUI_BRIDGE_EMPTY_VIEW,
    CUI_BRIDGE_GROUP_BOX,
    CUI_BRIDGE_KBD,
    CUI_BRIDGE_SKELETON,
    CUI_BRIDGE_SPINNER,
    CUI_BRIDGE_TAG,
    CUI_BRIDGE_MARKER,
    CUI_BRIDGE_SHIMMER,
    CUI_BRIDGE_LIST,
    CUI_BRIDGE_MENU,
    CUI_BRIDGE_PAGINATION,
    CUI_BRIDGE_RATING,
    CUI_BRIDGE_STEPPER,
    CUI_BRIDGE_DESCRIPTION_LIST,
    CUI_BRIDGE_SCROLLABLE,
    CUI_BRIDGE_STATUS_BAR,
    CUI_BRIDGE_TOOLBAR,
    CUI_BRIDGE_TITLE_BAR,
    CUI_BRIDGE_ICON,
    CUI_BRIDGE_MESSAGE,
    CUI_BRIDGE_ATTACHMENT,
    CUI_BRIDGE_IMAGE,
    CUI_BRIDGE_TREE,
    CUI_BRIDGE_TIME_FIELD,
    CUI_BRIDGE_COLOR_PICKER,
    CUI_BRIDGE_CALENDAR,
    CUI_BRIDGE_DATE_PICKER,
    CUI_BRIDGE_OTP_INPUT,
    CUI_BRIDGE_FORM,
    CUI_BRIDGE_INPUT_GROUP,
    CUI_BRIDGE_NOTIFICATION,
    CUI_BRIDGE_FOCUS_TRAP,
    CUI_BRIDGE_MESSAGE_SCROLLER,
    CUI_BRIDGE_CAROUSEL,
    CUI_BRIDGE_RESIZABLE,
    CUI_BRIDGE_TEXT_VIEW,
    CUI_BRIDGE_EDITOR,
    CUI_BRIDGE_CHART,
    CUI_BRIDGE_TABLE,
    CUI_BRIDGE_DATA_TABLE,
    CUI_BRIDGE_PLOT,
    CUI_BRIDGE_COMMAND,
    CUI_BRIDGE_VIRTUAL_LIST,
    CUI_BRIDGE_SIDEBAR,
    CUI_BRIDGE_ROOT_VIEW,
    CUI_BRIDGE_SPEECH,
    CUI_BRIDGE_QUESTIONNAIRE,
    CUI_BRIDGE_DOCK,
    CUI_BRIDGE_SETTINGS,
    CUI_BRIDGE_SLIDER_MODEL = 81,     /* Additive controlled route; use versioned factory. */
    CUI_BRIDGE_BADGE_CONFIGURED = 82, /* Use the Badge V1 factory. */
    CUI_BRIDGE_BUTTON_GROUP = 83,
    CUI_BRIDGE_DATE_TIME_PICKER = 84,
    CUI_BRIDGE_CLIPBOARD = 85
} cui_bridge_kind;
/* Use set_text for the accessible name and tooltip. Copy the value before
 * returning, up to 64 KiB of UTF-8. Activation requires a configured value,
 * which may be empty. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_clipboard_set_value_v1(cui_bridge_app *,
                                                                   cui_bridge_node,
                                                                   const char *value_utf8);
/* Off by default. Capture the result of each attempted write in the collection
 * FIFO. If capture overflows, step returns CAPACITY and the native write still
 * takes effect according to the host result. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_clipboard_set_capture_v1(cui_bridge_app *,
                                                                     cui_bridge_node,
                                                                     uint32_t enabled);
#define CUI_BRIDGE_INPUT_LAYOUT_V1 1u
enum { CUI_BRIDGE_INPUT_READONLY_V1 = 1u << 0 };
enum {
    CUI_BRIDGE_INPUT_ALIGN_START_V1,
    CUI_BRIDGE_INPUT_ALIGN_CENTER_V1,
    CUI_BRIDGE_INPUT_ALIGN_END_V1
};
typedef struct {
    uint32_t struct_size, schema_version; /* 32 bytes, version 1. */
    float width, height; /* Width -1 grows, 0 selects 280. Height 0 uses the size. */
    uint32_t design_size, flags, text_align, reserved;
} cui_bridge_input_layout_v1;
/* Configure a retained single-line Input on the owner thread between steps.
 * Layout is copied. NULL restores default layout and leaves the placeholder
 * in place. Positive sizes are logical pixels up to 4096. Design size uses
 * CUI_BRIDGE_SIZE_*, with INHERIT selecting the original Input metrics.
 * Reserved must be zero. Read-only permits selection and navigation.
 * In a definite ordinary Row, width -1 shares the remaining width and
 * a nonnegative width reserves its explicit or default width.
 * These options are for independently rendered Input nodes, including Form
 * children. A built-in Settings field uses the Settings renderer and rejects
 * the options with INVALID_STATE. Changes preserve the edit model and queue. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_input_configure_layout_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_input_layout_v1 *);
/* Returns the last configuration or a zero-filled default with size and
 * version set. On error output is unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_input_get_layout_v1(cui_bridge_app *, cui_bridge_node,
                                                                cui_bridge_input_layout_v1 *);
/* Copy a UTF-8 placeholder of at most 4096 bytes. Empty text clears it.
 * This uses the same node and lifetime rules as configure_layout_v1. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_input_set_placeholder_v1(cui_bridge_app *,
                                                                     cui_bridge_node,
                                                                     const char *text_utf8);
#define CUI_BRIDGE_TEXTAREA_LAYOUT_V1 1u
enum {
    CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1 = 1u << 0,
    CUI_BRIDGE_TEXTAREA_NO_WRAP_V1 = 1u << 1,
    CUI_BRIDGE_TEXTAREA_READONLY_V1 = 1u << 2,
    CUI_BRIDGE_TEXTAREA_NO_INDENT_V1 = 1u << 3
};
typedef struct {
    uint32_t struct_size, schema_version; /* 32 bytes, version 1. */
    float width, height;                  /* Width -1 grows, 0 selects 280. Height 0 uses rows. */
    uint32_t rows, min_rows, max_rows, flags;
} cui_bridge_textarea_layout_v1;
/* Configure an existing Textarea on the owner thread between steps. The
 * layout is copied, including on replacement. NULL restores legacy layout.
 * Positive dimensions are at most 4096 logical pixels. Row counts are at
 * most 512. Zero rows selects 3. Auto-grow defaults to min 1 and max 10,
 * with an omitted maximum raised to the effective minimum if necessary.
 * A positive height overrides row sizing. With no-indent, Tab moves focus.
 * In a definite ordinary Row, width -1 shares the remaining width and a
 * nonnegative width reserves its explicit or default width. Replacing the
 * layout or passing NULL requests a redraw.
 * Growing plain fields use the allocated width in the same paint frame when
 * the placeholder is at most one line. Visible and auto-hide overlays use the
 * resolved viewport on both axes. Visible paint uses the shared frame capacity.
 * Configuration does not mutate text, selection, history or the event queue.
 * Use set_detail_text to copy a placeholder (empty clears it). */
CUI_BRIDGE_API cui_bridge_status cui_bridge_textarea_configure_layout_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_textarea_layout_v1 *);
/* Returns the last configuration, or a zero-filled default with its size
 * and version set. On error output is unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_textarea_get_layout_v1(cui_bridge_app *,
                                                                   cui_bridge_node,
                                                                   cui_bridge_textarea_layout_v1 *);
/* Optional responsive presentation for the existing Skeleton kind35.
 * Without explicit configuration, legacy construction and visual size apply. */
#define CUI_BRIDGE_SKELETON_V1 1u
enum { CUI_BRIDGE_SKELETON_FIXED, CUI_BRIDGE_SKELETON_FRACTION, CUI_BRIDGE_SKELETON_GROW };
enum {
    CUI_BRIDGE_SKELETON_SECONDARY = 1u,
    CUI_BRIDGE_SKELETON_CUSTOM_COLOR = 2u,
    CUI_BRIDGE_SKELETON_REDUCED_MOTION = 4u
};
typedef struct {
    uint32_t struct_size, schema_version, flags, width_mode;
    /* FIXED: (0,16384], FRACTION: (0,1], GROW: 0. Height: (0,16384].
     * Max width/radius: [0,16384]; FRACTION requires zero max width.
     * Duration: [0,60] seconds; zero selects two. */
    float width, height, max_width, radius, duration;
    uint32_t background_rgba; /* Numeric 0xRRGGBBAA; zero if CUSTOM_COLOR is unset. */
} cui_bridge_skeleton_config_v1;
typedef struct {
    uint32_t struct_size, schema_version;
    uint64_t frame_sequence;
    double core_time, next_wake_seconds; /* Absolute Core clock; zero deadline means static. */
    float phase, opacity;
} cui_bridge_skeleton_presentation_v1;
CUI_BRIDGE_API uint32_t cui_bridge_skeleton_versions(void);
CUI_BRIDGE_API uint32_t cui_bridge_skeleton_config_size_v1(void);
CUI_BRIDGE_API uint32_t cui_bridge_skeleton_presentation_size_v1(void);
/* Existing Skeleton node, owner thread, outside step. Configuration is copied.
 * Period or reduced-motion changes restart motion; replacement styling preserves it.
 * The legacy visual-size setter rejects configured nodes. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_skeleton_configure_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_skeleton_config_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_skeleton_get_config_v1(cui_bridge_app *,
                                                                   cui_bridge_node,
                                                                   cui_bridge_skeleton_config_v1 *);
/* Read-only sample from the latest successful step. EMPTY until sampled, after
 * reconfiguration, omission, or a failed frame. All read errors leave output
 * untouched. The deadline does not change the native runner's cadence. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_skeleton_get_presentation_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_skeleton_presentation_v1 *);
/* Optional decorative rotating Icon presentation for the existing Spinner kind. */
#define CUI_BRIDGE_SPINNER_V1 1u
enum {
    CUI_BRIDGE_SPINNER_CUSTOM,
    CUI_BRIDGE_SPINNER_XSMALL,
    CUI_BRIDGE_SPINNER_SMALL,
    CUI_BRIDGE_SPINNER_MEDIUM,
    CUI_BRIDGE_SPINNER_LARGE
};
enum { CUI_BRIDGE_SPINNER_QUADRATIC, CUI_BRIDGE_SPINNER_LINEAR };
enum { CUI_BRIDGE_SPINNER_CUSTOM_COLOR = 1u, CUI_BRIDGE_SPINNER_REDUCED_MOTION = 2u };
enum { CUI_BRIDGE_SPINNER_ICON_BYTES = 64 };
typedef struct {
    uint32_t struct_size, schema_version, flags, size;
    /* CUSTOM: pixels in (0,4096], rem_size zero. Named: pixels zero, rem_size
     * in [0,4096]; zero selects 16. Resolved size must be in (0,4096].
     * Duration: [0,60] seconds; zero selects the default float value .8. */
    float pixels, rem_size, duration;
    uint32_t rgba, easing; /* Numeric 0xRRGGBBAA; rgba is zero without CUSTOM_COLOR. */
    /* NUL-terminated embedded catalog key. Empty selects Loader. */
    char icon[CUI_BRIDGE_SPINNER_ICON_BYTES];
} cui_bridge_spinner_config_v1;
typedef struct {
    uint32_t struct_size, schema_version;
    uint64_t frame_sequence;
    double core_time, next_wake_seconds; /* Absolute Core clock; zero deadline means static. */
    float phase;                         /* Eased turns. */
    uint32_t reserved;                   /* Always zero. */
} cui_bridge_spinner_presentation_v1;
CUI_BRIDGE_API uint32_t cui_bridge_spinner_versions(void);
CUI_BRIDGE_API uint32_t cui_bridge_spinner_config_size_v1(void);
CUI_BRIDGE_API uint32_t cui_bridge_spinner_presentation_size_v1(void);
/* Owner thread, outside step. Copies configuration. A different effective
 * period or explicit reduced-motion flag restarts motion. Other restyling
 * preserves it. Configured nodes reject the legacy visual-size setter. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_spinner_configure_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_spinner_config_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_spinner_get_config_v1(cui_bridge_app *, cui_bridge_node,
                                                                  cui_bridge_spinner_config_v1 *);
/* Latest painted sample from a successful step. EMPTY before sampling, after
 * reconfiguration, on omission or on frame failure. Errors leave output
 * untouched. The deadline is a hint and does not change the runner's cadence. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_spinner_get_presentation_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_spinner_presentation_v1 *);
/* Optional copied presentation for the existing Pagination kind. */
#define CUI_BRIDGE_PAGINATION_V1 1u
enum { CUI_BRIDGE_PAGINATION_LABEL_BYTES = 128 };
enum {
    CUI_BRIDGE_PAGINATION_COUNTER = 1u,
    CUI_BRIDGE_PAGINATION_ICON_ONLY = 2u,
    CUI_BRIDGE_PAGINATION_CHEVRONS = 4u,
    CUI_BRIDGE_PAGINATION_JUMP_MENU = 8u
};
typedef struct {
    uint32_t struct_size, schema_version, flags, visible_pages;
    /* Zero uses the default page window or a single row, respectively.
     * Otherwise visible_pages is 5..32 and available_width is in (0,32768]. */
    float available_width;
    /* Single-line UTF-8, NUL-terminated within each field. Empty uses a default name. */
    char group[CUI_BRIDGE_PAGINATION_LABEL_BYTES], first[CUI_BRIDGE_PAGINATION_LABEL_BYTES],
        previous[CUI_BRIDGE_PAGINATION_LABEL_BYTES], next[CUI_BRIDGE_PAGINATION_LABEL_BYTES],
        last[CUI_BRIDGE_PAGINATION_LABEL_BYTES], earlier_pages[CUI_BRIDGE_PAGINATION_LABEL_BYTES],
        later_pages[CUI_BRIDGE_PAGINATION_LABEL_BYTES];
} cui_bridge_pagination_config_v1;
CUI_BRIDGE_API uint32_t cui_bridge_pagination_versions(void);
CUI_BRIDGE_API uint32_t cui_bridge_pagination_config_size_v1(void);
/* Owner thread, outside step. Copies V1 or clears the override with NULL.
 * ICON_ONLY takes priority. CHEVRONS shows labeled arrows without First/Last.
 * Both arrow layouts show localized pointer hover labels inside the host viewport.
 * JUMP_MENU applies in numbered mode and uses the current host viewport.
 * The shared design-size setter, owner page, total and CHANGE event are independent. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_pagination_configure_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_pagination_config_v1 *);
/* Caller initializes size and schema. EMPTY if no override. Errors leave out untouched. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_pagination_get_config_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_pagination_config_v1 *);
/* Optional entry points, independent of the V1 wire and named design size.
 * Owner thread outside step. Set [1,512] logical px to override named sizing,
 * or zero to restore it. No change event. Get returns zero when cleared;
 * errors leave out untouched. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_pagination_set_custom_size(cui_bridge_app *,
                                                                       cui_bridge_node, float);
CUI_BRIDGE_API cui_bridge_status cui_bridge_pagination_get_custom_size(cui_bridge_app *,
                                                                       cui_bridge_node, float *);
/* Unreleased controlled Slider V1. Independent request FIFO; old Slider scalar
 * setters/events/CHANGE/autocommit are unchanged. All records own their values,
 * contain no pointers and require exact size/schema1/reserved0. New language
 * builders/native numeric delivery/V2 gradient adapters are not implemented. */
#define CUI_BRIDGE_SLIDER_MODEL_V1 1u
enum { CUI_BRIDGE_SLIDER_SINGLE, CUI_BRIDGE_SLIDER_RANGE };
enum { CUI_BRIDGE_SLIDER_LINEAR, CUI_BRIDGE_SLIDER_LOGARITHMIC };
enum { CUI_BRIDGE_SLIDER_HORIZONTAL, CUI_BRIDGE_SLIDER_VERTICAL };
enum { CUI_BRIDGE_SLIDER_FIXED, CUI_BRIDGE_SLIDER_PARENT };
enum {
    CUI_BRIDGE_SLIDER_REQUESTS = 1u,
    CUI_BRIDGE_SLIDER_READONLY = 2u,
    CUI_BRIDGE_SLIDER_REVERSE_FILL = 4u,
    CUI_BRIDGE_SLIDER_REDUCED_MOTION = 8u,
    CUI_BRIDGE_SLIDER_HIDE_FOCUS = 16u
};
enum {
    CUI_BRIDGE_SLIDER_BEGIN,
    CUI_BRIDGE_SLIDER_UPDATE,
    CUI_BRIDGE_SLIDER_COMMIT,
    CUI_BRIDGE_SLIDER_CANCEL
};
enum {
    CUI_BRIDGE_SLIDER_ROOT,
    CUI_BRIDGE_SLIDER_TRACK,
    CUI_BRIDGE_SLIDER_FILL,
    CUI_BRIDGE_SLIDER_START_THUMB,
    CUI_BRIDGE_SLIDER_END_THUMB
};
enum {
    CUI_BRIDGE_SLIDER_REASON_INPUT,
    CUI_BRIDGE_SLIDER_REASON_DISABLED,
    CUI_BRIDGE_SLIDER_REASON_READONLY,
    CUI_BRIDGE_SLIDER_REASON_ZERO_SPAN,
    CUI_BRIDGE_SLIDER_REASON_SOURCE_REPLACED,
    CUI_BRIDGE_SLIDER_REASON_DOMAIN_CHANGED,
    CUI_BRIDGE_SLIDER_REASON_MODE_CHANGED,
    CUI_BRIDGE_SLIDER_REASON_AXIS_CHANGED,
    CUI_BRIDGE_SLIDER_REASON_OMITTED,
    CUI_BRIDGE_SLIDER_REASON_CAPTURE_LOST
};
enum {
    CUI_BRIDGE_SLIDER_EVENT_REQUEST = 1,
    CUI_BRIDGE_SLIDER_EVENT_COMMIT = 3,
    CUI_BRIDGE_SLIDER_EVENT_LIFECYCLE = 5
};
enum {
    CUI_BRIDGE_SLIDER_SOURCE_UNKNOWN,
    CUI_BRIDGE_SLIDER_SOURCE_PROGRAMMATIC,
    CUI_BRIDGE_SLIDER_SOURCE_POINTER,
    CUI_BRIDGE_SLIDER_SOURCE_KEYBOARD,
    CUI_BRIDGE_SLIDER_SOURCE_ACCESSIBILITY
};
enum {
    CUI_BRIDGE_SLIDER_HAS_FRAME = 1u,
    CUI_BRIDGE_SLIDER_HAS_INDEX = 2u,
    CUI_BRIDGE_SLIDER_HAS_SOURCE = 4u
};
enum { CUI_BRIDGE_SLIDER_HAS_INPUT = 1u, CUI_BRIDGE_SLIDER_HAS_NUMERIC_VALUE = 2u };
enum {
    CUI_BRIDGE_SLIDER_INPUT_MOVE = 0,
    CUI_BRIDGE_SLIDER_INPUT_DOWN = 1,
    CUI_BRIDGE_SLIDER_INPUT_UP = 2,
    CUI_BRIDGE_SLIDER_INPUT_KEY = 3,
    CUI_BRIDGE_SLIDER_INPUT_CANCEL = 7,
    CUI_BRIDGE_SLIDER_INPUT_ACCESSIBILITY = 13
};
enum {
    CUI_BRIDGE_SLIDER_KEY_NONE = 0,
    CUI_BRIDGE_SLIDER_KEY_ESCAPE = 4,
    CUI_BRIDGE_SLIDER_KEY_LEFT = 5,
    CUI_BRIDGE_SLIDER_KEY_RIGHT = 6,
    CUI_BRIDGE_SLIDER_KEY_UP = 7,
    CUI_BRIDGE_SLIDER_KEY_DOWN = 8,
    CUI_BRIDGE_SLIDER_KEY_HOME = 9,
    CUI_BRIDGE_SLIDER_KEY_END = 10,
    CUI_BRIDGE_SLIDER_KEY_PAGEUP = 19,
    CUI_BRIDGE_SLIDER_KEY_PAGEDOWN = 20
};
enum { CUI_BRIDGE_SLIDER_MOUSE, CUI_BRIDGE_SLIDER_TOUCH, CUI_BRIDGE_SLIDER_PEN };
enum { CUI_BRIDGE_SLIDER_PRIMARY, CUI_BRIDGE_SLIDER_SECONDARY, CUI_BRIDGE_SLIDER_MIDDLE };
enum {
    CUI_BRIDGE_SLIDER_INCREMENT = 2,
    CUI_BRIDGE_SLIDER_DECREMENT = 3,
    CUI_BRIDGE_SLIDER_SET_VALUE = 4
};
enum {
    CUI_BRIDGE_SLIDER_RENDER_OK,
    CUI_BRIDGE_SLIDER_RENDER_INVALID_ARGUMENT,
    CUI_BRIDGE_SLIDER_RENDER_INVALID_STATE,
    CUI_BRIDGE_SLIDER_RENDER_UNSUPPORTED,
    CUI_BRIDGE_SLIDER_RENDER_BASE_REJECTED,
    CUI_BRIDGE_SLIDER_RENDER_CORE_FAILURE
};
typedef struct {
    uint32_t kind, reserved;
    double start, end;
} cui_bridge_slider_value_v1;
typedef struct {
    double minimum, maximum, step;
    uint32_t scale, reserved;
} cui_bridge_slider_domain_v1;
typedef struct {
    uint32_t struct_size, schema_version, flags, orientation;
    uint64_t source_generation;
    cui_bridge_slider_domain_v1 domain;
    float rem, length;
    uint32_t layout, reserved;
} cui_bridge_slider_config_v1;
typedef struct {
    uint32_t struct_size, schema_version, capacity, reserved;
} cui_bridge_slider_queue_options_v1;
typedef struct {
    uint32_t struct_size, schema_version;
    uint64_t app_epoch;
    cui_bridge_node node;
    uint64_t source_generation, configuration_revision, submission_frame, request_sequence;
} cui_bridge_slider_receipt_v1;
typedef struct {
    uint32_t type, flags, key, modifiers;
    /* modifiers uses the named CUI_BRIDGE_MOD_SHIFT/CTRL/ALT/META bits below;
     * unknown source bits fail publication rather than guessing a vocabulary. */
    float x, y;
    uint32_t repeat, pointer_type, pointer_button, accessibility_action;
    uint64_t pointer_id, pointer_device, accessibility_target;
    double accessibility_value;
} cui_bridge_slider_input_v1;
typedef struct {
    uint32_t struct_size, schema_version, phase, reason;
    uint32_t thumb, event_kind, event_source, event_flags;
    cui_bridge_slider_receipt_v1 receipt;
    uint64_t event_target, event_frame, event_index;
    cui_bridge_slider_value_v1 current, requested;
    cui_bridge_slider_domain_v1 domain, gesture_domain;
    cui_bridge_slider_input_v1 input;
} cui_bridge_slider_request_v1;
typedef struct {
    uint32_t struct_size, schema_version, render_status, reserved;
    double core_time, next_wake_seconds;
} cui_bridge_slider_presentation_v1;
CUI_BRIDGE_API uint32_t cui_bridge_slider_model_versions(void);
CUI_BRIDGE_API uint32_t cui_bridge_slider_config_v1_size(void);
CUI_BRIDGE_API uint32_t cui_bridge_slider_value_v1_size(void);
CUI_BRIDGE_API uint32_t cui_bridge_slider_receipt_v1_size(void);
CUI_BRIDGE_API uint32_t cui_bridge_slider_request_v1_size(void);
CUI_BRIDGE_API uint32_t cui_bridge_slider_presentation_v1_size(void);
/* Handles/receipts belong to one matching loaded bridge image/module instance;
 * cross-image mixing is unsupported. Epochs are unique within that instance,
 * not a process-global security boundary across duplicate libraries/modules.
 * UI-owner OS thread remains alive until destroy; serialize calls, never race
 * destroy. Enable lazily owns capacity1..4096 (0=>4096); same-size reenable is
 * idempotent. Default/shared WASM unsupported; explicit unshared builds require
 * actual FINAL module verification, not compiler flags alone. Versions bit0
 * advertises V1. Unsupported new operations return BACKEND_UNAVAILABLE. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_queue_enable_v1(
    cui_bridge_app *, uint32_t, const cui_bridge_slider_queue_options_v1 *);
/* Place under Rows and Columns, including named Notification Body and Actions
 * when the slot-kind probe accepts SLIDER_MODEL. A Notification admits
 * horizontal parent-fill and fixed lengths on either axis. The shared design
 * size setter overrides config.rem for presentation. INHERIT restores it. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_model_create_v1(
    cui_bridge_app *, cui_bridge_node parent, const char *key_utf8, uint32_t config_size,
    const cui_bridge_slider_config_v1 *, uint32_t value_size, const cui_bridge_slider_value_v1 *,
    cui_bridge_node *out);
/* Configure validates complete config+pair atomically; direct replacements
 * revise receipt authority, retaining the reducer for captured CANCEL. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_model_configure_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_slider_config_v1 *, uint32_t,
    const cui_bridge_slider_value_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_model_get_config_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t, cui_bridge_slider_config_v1 *out);
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_model_set_value_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_slider_value_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_model_get_value_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t, cui_bridge_slider_value_v1 *out);
/* Poll owns one immutable copy, never invokes a callback or drains legacy FIFO.
 * Invalid size preserves queue/output; valid poll may prune removed origins.
 * Copied readability survives frames/dispose; acceptance authority does not. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_poll_slider_request_v1(cui_bridge_app *, uint32_t, cui_bridge_slider_request_v1 *out);
/* UI thread outside step; after-frame is allowed. Checks live full receipt,
 * latest admitted painted state-frame, configuration/source and increasing
 * issued sequence. Explicit whole pair may differ from proposal. No autoaccept,
 * retroactive paint, CHANGE notification or rollback of already delivered work.
 * Invalid/stale/unsupported leaves output/queue/owner unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_accept_slider_request_v1(
    cui_bridge_app *, uint32_t, const cui_bridge_slider_receipt_v1 *, uint32_t,
    const cui_bridge_slider_value_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_model_get_presentation_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t, cui_bridge_slider_presentation_v1 *out);
/* Last completed actual geometry, never ID-derived presence. Absent=>EMPTY and
 * output unchanged. Presentation deadlines use absolute accumulated Core time. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_slider_model_part_bounds_v1(cui_bridge_app *,
                                                                        cui_bridge_node,
                                                                        uint32_t part,
                                                                        cui_bridge_rect *out);

/* A Settings group accepts Select with up to 64 leaf Items. Use set_selected
 * and get_selected on the field. The first admitted Settings frame captures
 * its default, and edits and resets use the ordinary Select Change record. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_set_query(cui_bridge_app *,
                                                               cui_bridge_node settings,
                                                               const char *query_utf8);
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_get_page(cui_bridge_app *,
                                                              cui_bridge_node settings,
                                                              cui_bridge_node *out_page);
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_set_page(cui_bridge_app *,
                                                              cui_bridge_node settings,
                                                              cui_bridge_node page);
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_reset_page(cui_bridge_app *,
                                                                cui_bridge_node settings,
                                                                cui_bridge_node page);
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_field_bounds(cui_bridge_app *,
                                                                  cui_bridge_node settings,
                                                                  cui_bridge_node field,
                                                                  cui_bridge_rect *out_bounds);
/* Enable (1) or disable (0) variable-height group virtualization between
 * steps. Overscan adds 0–32 groups on each side. Defaults off. The Settings
 * node owns and releases its workspace. Reconfiguration closes its menus.
 * Existing limits are 8 pages, 32 total groups and 128 total fields. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_set_virtualization_v1(cui_bridge_app *,
                                                                           cui_bridge_node settings,
                                                                           uint32_t enabled,
                                                                           uint32_t overscan);
/* Report the last successful submitted Settings viewport. Outputs are
 * required. Fields omitted by the viewport have no field bounds. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_get_viewport_v1(cui_bridge_app *,
                                                                     cui_bridge_node settings,
                                                                     uint32_t *out_virtualized,
                                                                     uint32_t *out_mounted_groups);
/* After the first successful step, select and reveal a matching group.
 * A page change emits the same record as set_page. Moving within a page
 * and re-revealing the current group are silent. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_jump_to_group_v1(cui_bridge_app *,
                                                                      cui_bridge_node settings,
                                                                      cui_bridge_node group);
/* Create one owned description on a direct Settings field. Pass ROW, COLUMN,
 * LABEL, BADGE, AVATAR, KBD, TAG, ICON, IMAGE or TEXT_VIEW. Layout roots accept
 * ordinary passive children. A TextView root fits the row, without selection,
 * resource loading or link actions. Set its copied document with set_text.
 * The rich row stacks its field below the description. Plain detail supplies
 * search and fallback. The description does not count as a Select option.
 * May be created, edited or removed on the owner thread between steps.
 * Removing its field or Settings owner invalidates all description handles.
 * No field value, default or Change record is affected. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_description_create_v1(
    cui_bridge_app *, cui_bridge_node field, cui_bridge_kind kind, const char *key_utf8,
    cui_bridge_node *out_description);
/* Create a live description in the same slot. Use a passive display kind,
 * Button, Checkbox, Switch, Toggle, Input, NumberInput, Textarea, Select, Combobox, Menu or
 * DropdownButton, DatePicker, DateTimePicker or palette ColorPicker as the
 * root or within Rows and Columns. Choice and menu controls own leaf Items.
 * A DropdownButton queues its primary action separately.
 * Children keep their own values and ordinary queue events. Disabling the
 * field disables the live controls. Fully clipped controls leave the focus
 * and accessibility snapshot. Moving the pane retires the old popup
 * and suspends any query editor for that submission. NumberInput and Textarea
 * fit the current description allocation. Pane scrolling suspends their input
 * for that submission. Hiding a NumberInput never commits its draft.
 * Plain detail supplies search and fallback. Reset applies to the standard
 * field. Lifetime and thread rules match the passive factory. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_settings_live_description_create_v1(
    cui_bridge_app *, cui_bridge_node field, cui_bridge_kind kind, const char *key_utf8,
    cui_bridge_node *out_description);
/* Allow ordinary Item create, rename and remove after the first Dock step.
 * New panels append to the reported active panel's group. Removing the
 * reported active panel chooses the group's survivor or the first surviving
 * group. Membership and title changes are silent. Existing splits are kept
 * until a group empties. Idempotent, owner thread, between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_enable_live_panels_v1(cui_bridge_app *,
                                                                       cui_bridge_node dock);
/* Expose a Close button and focused Ctrl/Command+W for a direct Item in an
 * opted-in live Dock. The app receives a typed request and owns removal. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_set_panel_closable_v1(cui_bridge_app *,
                                                                       cui_bridge_node panel,
                                                                       uint32_t closable);
enum {
    CUI_BRIDGE_DOCK_ZOOM_TOOLBAR_V1 = 0,
    CUI_BRIDGE_DOCK_ZOOM_MENU_V1,
    CUI_BRIDGE_DOCK_ZOOM_BOTH_V1,
    CUI_BRIDGE_DOCK_ZOOM_NONE_V1
};
enum {
    CUI_BRIDGE_DOCK_PANEL_MENU_V1 = 1u << 0,
    CUI_BRIDGE_DOCK_PANEL_CLOSE_MENU_ONLY_V1 = 1u << 1
};
/* Configure the built-in controls of one direct Dock Item, fixed or live.
 * Zoom defaults to Toolbar. Menu and Both imply Panel actions. Close menu
 * only also implies Panel actions and hides the tab Close icon. The
 * closable opt-in and Ctrl/Command+W are unchanged. Restore remains available
 * if the app hides Zoom while maximized. Owner thread, between steps.
 * Configuration is silent and stays with the Item, outside the layout packet. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_set_panel_controls_v1(cui_bridge_app *,
                                                                       cui_bridge_node panel,
                                                                       uint32_t zoom,
                                                                       uint32_t flags);
/* Create the one toolbar Row for a direct Dock Item, including a fixed roster.
 * Use ordinary Buttons, ButtonGroup, Checkbox, Switch, Toggle, Input,
 * InputGroup, NumberInput, Select, Combobox, Menu, DropdownButton, DatePicker,
 * DateTimePicker, ColorPicker or passive display children. Use compact sizes
 * and inline Item addons in the single-row toolbar. NumberInput and InputGroup
 * cap their authored width at the enclosing pane width. Toolbar DatePicker
 * omits its separate numeric entry. ColorPicker uses a compact popup palette.
 * Choice and command controls take direct, leaf Items. Only visible active panels submit
 * their toolbar. Children keep ordinary event records. A layout transition
 * retires transient editing and popups. Removing the Row clears the toolbar.
 * Removing the Item also removes the Row and its descendants.
 * Owner thread, between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_panel_toolbar_create_v1(
    cui_bridge_app *, cui_bridge_node panel, const char *key_utf8, cui_bridge_node *out_toolbar);
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_activate(cui_bridge_app *, cui_bridge_node dock,
                                                          cui_bridge_node panel);
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_move_split(
    cui_bridge_app *, cui_bridge_node dock, cui_bridge_node panel, cui_bridge_node reference,
    uint32_t axis, double ratio, uint32_t before); /* axis 0 horizontal, 1 vertical */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_get_active(cui_bridge_app *, cui_bridge_node dock,
                                                            cui_bridge_node *out_panel);
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_panel_bounds(cui_bridge_app *,
                                                              cui_bridge_node dock,
                                                              cui_bridge_node panel,
                                                              cui_bridge_rect *out_bounds);
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_serialize(cui_bridge_app *, cui_bridge_node dock,
                                                           char *destination, uint32_t capacity,
                                                           uint32_t *required_capacity);
#define CUI_BRIDGE_DOCK_LAYOUT_LIMIT_V1 524288u
/* Save the initialized Dock layout for use in a new app instance. Output is
 * binary. NULL or short output returns CAPACITY and sets the required bytes. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_save_layout_v1(cui_bridge_app *,
                                                                cui_bridge_node dock,
                                                                uint8_t *destination,
                                                                uint32_t capacity,
                                                                uint32_t *required_bytes);
/* Restore between steps, including before first display. Add the same Item
 * keys first, in any order. Bytes are borrowed for this call only. Failure
 * leaves the Dock unchanged. Success queues no events and keeps Item handles. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dock_restore_layout_v1(cui_bridge_app *,
                                                                   cui_bridge_node dock,
                                                                   const uint8_t *data,
                                                                   uint32_t bytes);
CUI_BRIDGE_API cui_bridge_status cui_bridge_questionnaire_set_question(cui_bridge_app *,
                                                                       cui_bridge_node question,
                                                                       uint32_t required,
                                                                       uint32_t multiple);
CUI_BRIDGE_API cui_bridge_status cui_bridge_questionnaire_get_state(cui_bridge_app *,
                                                                    cui_bridge_node questionnaire,
                                                                    cui_bridge_node *current,
                                                                    uint32_t *complete);
CUI_BRIDGE_API cui_bridge_status cui_bridge_questionnaire_choice_selected(cui_bridge_app *,
                                                                          cui_bridge_node choice,
                                                                          uint32_t *selected);
CUI_BRIDGE_API cui_bridge_status cui_bridge_questionnaire_next(cui_bridge_app *,
                                                               cui_bridge_node questionnaire);
CUI_BRIDGE_API cui_bridge_status cui_bridge_questionnaire_previous(cui_bridge_app *,
                                                                   cui_bridge_node questionnaire);
CUI_BRIDGE_API cui_bridge_status cui_bridge_questionnaire_submit(cui_bridge_app *,
                                                                 cui_bridge_node questionnaire);
CUI_BRIDGE_API cui_bridge_status cui_bridge_speech_start(cui_bridge_app *, cui_bridge_node);
CUI_BRIDGE_API cui_bridge_status cui_bridge_speech_report(cui_bridge_app *, cui_bridge_node,
                                                          const char *text_utf8,
                                                          uint32_t final_phrase);
CUI_BRIDGE_API cui_bridge_status cui_bridge_speech_finish(cui_bridge_app *, cui_bridge_node);
CUI_BRIDGE_API cui_bridge_status cui_bridge_speech_transcript(cui_bridge_app *, cui_bridge_node,
                                                              char *out_utf8, uint32_t capacity,
                                                              uint32_t *out_length);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_root_padding(cui_bridge_app *,
                                                             cui_bridge_node root_view,
                                                             float padding);
/* Command accepts direct action Items and one level of named groups. A group
 * is a passive Item that accepts action Items. Set its heading with set_text.
 * Each group and action uses one of the palette's 64 row slots. Owner thread,
 * between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_group_create_v1(cui_bridge_app *,
                                                                    cui_bridge_node command,
                                                                    const char *key_utf8,
                                                                    cui_bridge_node *out_group);
/* Insert a passive separator before a direct entry, or append when before is
 * empty. It uses one of the palette's 64 row slots, including while filtered
 * out. Separators have no action or focus target. Remove with node_remove.
 * Owner thread, between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_separator_create_v1(
    cui_bridge_app *, cui_bridge_node command, cui_bridge_node before, const char *key_utf8,
    cui_bridge_node *out_separator);
/* Copy an app action ID and optional resolved first shortcut into a direct or
 * grouped Command action Item. key_utf8 is a span of 1..128 bytes. With no key,
 * pass NULL, zero length, zero modifiers and zero flags. The only accepted flag
 * is CUI_BRIDGE_KBD_MAC_SYMBOLS_V1. Action zero with no key clears the action.
 * Custom rows own their shortcut presentation. Owner thread, between steps.
 * Failed updates leave the prior ID and hint intact. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_item_set_action_v1(
    cui_bridge_app *, cui_bridge_node item, uint64_t action, uint32_t modifiers, uint32_t flags,
    const char *key_utf8, size_t key_bytes);
enum {
    CUI_BRIDGE_COMMAND_HEADER_V1 = 1,
    CUI_BRIDGE_COMMAND_FOOTER_V1,
    CUI_BRIDGE_COMMAND_EMPTY_V1
};
/* Create one owned Column per role. Header precedes search and results.
 * Footer follows results. Empty replaces the default message when there are
 * no visible results and loading is off. Children keep their ordinary events.
 * These Columns accept retained container layout and responsive panes. An
 * authored positive Empty height reserves space inside the result viewport
 * up to the Command's maximum result height, including the viewport insets.
 * While a slot exists, list shortcuts are reserved for focus on the search
 * field or palette. Slot nodes do not use action/group capacity. Removing
 * a slot or palette frees its descendant nodes. Owner thread, between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_slot_create_v1(cui_bridge_app *,
                                                                   cui_bridge_node command,
                                                                   uint32_t role,
                                                                   const char *key_utf8,
                                                                   cui_bridge_node *out_slot);
/* Attach one passive Row to a direct or grouped Command action Item.
 * The Item's text and detail still determine the option name and filtering.
 * Content height is 0 for the default or up to 4096 logical pixels, before
 * standard result padding. Row, Column, Label, Badge, Avatar, Kbd, Tag, Icon
 * and Image may be added below the slot. Remove the slot to restore default
 * painting. Owner thread, between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_item_content_create_v1(
    cui_bridge_app *, cui_bridge_node item, float content_height, const char *key_utf8,
    cui_bridge_node *out_content);
/* Set busy state and the loading indicator between steps. Suppress the empty
 * message or slot while busy. Existing results remain usable. Queues no event. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_set_loading_v1(cui_bridge_app *,
                                                                   cui_bridge_node command,
                                                                   uint32_t loading);
enum {
    CUI_BRIDGE_COMMAND_HIDE_SEARCH_V1 = 1u << 0,
    CUI_BRIDGE_COMMAND_DISABLE_FILTER_V1 = 1u << 1,
    CUI_BRIDGE_COMMAND_BORDERLESS_V1 = 1u << 2
};
/* Set presentation between steps. Zero restores the searchable, locally
 * filtered, bordered default. Hidden search keeps the query for later reuse
 * and shows all supplied results. DISABLE_FILTER keeps the editor and its
 * ordinary query notifications so the app can supply results. Presentation
 * changes emit no notifications by themselves. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_set_presentation_v1(cui_bridge_app *,
                                                                        cui_bridge_node command,
                                                                        uint32_t flags);
/* Highlight and reveal an action Item, or clear with an empty handle. Applies
 * after query edits on the next enabled submission, with no notification.
 * A removed, disabled or filtered-out Item clears the highlight. Call between
 * steps. Use get_selected after a step to read the applied highlight. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_set_highlight_v1(cui_bridge_app *,
                                                                     cui_bridge_node command,
                                                                     cui_bridge_node item);
/* Request focus on the active Command control after the next step's input and
 * layout. The last app-wide request wins. The target must be visible, enabled
 * and eligible in the active keyboard scope. An ineligible request expires.
 * Owner thread, between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_request_focus_v1(cui_bridge_app *,
                                                                     cui_bridge_node command);
/* Opt in to an application-owned cancellation REQUEST on empty-query Escape.
 * Capture defaults off. Use the COMMAND_CANCEL wide collection capability.
 * A request neither consumes the key nor closes a host. A composed Dialog can
 * use NO_ESCAPE_DISMISS and let the app decide after polling. Owner thread,
 * between steps. Disabling capture leaves already queued requests intact. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_set_cancel_requests_v1(cui_bridge_app *,
                                                                           cui_bridge_node command,
                                                                           uint32_t enabled);
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_item_bounds(cui_bridge_app *,
                                                                cui_bridge_node command,
                                                                cui_bridge_node item,
                                                                cui_bridge_rect *out_bounds);
CUI_BRIDGE_API cui_bridge_status cui_bridge_virtual_list_item_bounds(cui_bridge_app *,
                                                                     cui_bridge_node list,
                                                                     cui_bridge_node item,
                                                                     cui_bridge_rect *out_bounds);
enum {
    CUI_BRIDGE_SIDEBAR_HEADER_V1 = 1,
    CUI_BRIDGE_SIDEBAR_FOOTER_V1 = 2,
    CUI_BRIDGE_SIDEBAR_COMPACT_HEADER_V1 = 3,
    CUI_BRIDGE_SIDEBAR_COMPACT_FOOTER_V1 = 4
};
/* Create one pinned Column per role in an existing Sidebar. Add Row, Column,
 * Label, Icon, Avatar, Button or Menu descendants. Expanded slots also accept
 * single-line Input, Select, Combobox and DropdownButton. Menus and choices
 * own direct Item leaves. Controls keep their ordinary events. Footers prefer
 * to open popups upward. Omitted slots close popups and keep committed values.
 * Pinned editors, choices and split buttons fill the content width by default.
 * Use Input layout or set_visual_size on a choice or split button to fit siblings.
 * Slots have their own handles and
 * do not count toward the 64 top-level Items. Icon collapse uses the compact
 * roles. Empty and inactive slots are omitted and keep their live handles.
 * Buttons emit ordinary Click records independently of the selected Item.
 * Disabling the Sidebar or slot disables its controls.
 *
 * Sidebar Items accept child Items and one decorative Icon via node_create.
 * A Sidebar supports 64 Items per sibling list and up to 32 Item levels within
 * the application's node and frame budgets. A catalog name or an owned SVG
 * supplies artwork. The Item's text labels the navigation target.
 *
 * Use set_open/get_open on an Item to control its branch independently of
 * activation. A user caret change queues a DISCLOSURE notification with the
 * Item as its origin and the Sidebar as owner. Icon collapse omits nested
 * Items and their carets while retaining branch state and selection. Use
 * set_selected/get_selected with any descendant Item. Row activation queues
 * Sidebar Change and then Item Click. Programmatic setters enqueue neither.
 *
 * Call between steps on the owner thread. Output is unchanged on failure. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_sidebar_slot_create_v1(cui_bridge_app *,
                                                                   cui_bridge_node sidebar,
                                                                   uint32_t role,
                                                                   const char *key_utf8,
                                                                   cui_bridge_node *out_slot);

enum { CUI_BRIDGE_VIRTUAL_LIST_VERTICAL, CUI_BRIDGE_VIRTUAL_LIST_HORIZONTAL };
/* Optional main-axis selection. Vertical is the default. An axis change takes
 * effect at the next step. The pixel offset and item handles are kept, with
 * normal clamping to the new range. set_value/get_value and CHANGE refer to the
 * active axis. Call between steps on the owning thread. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_virtual_list_set_axis_v1(cui_bridge_app *,
                                                                     cui_bridge_node list,
                                                                     uint32_t axis);
/* A complete projection of the list's existing direct Item children. The
 * bridge copies each main-axis extent (height or width) and uses array order.
 * Each Item must appear once. Extents are finite logical pixels between
 * 1 and 4096, or zero for the default 32. Existing handles stay live.
 * Create or remove membership through the node APIs before submitting the
 * projection. Count must match current membership (at most 64).
 * Pass sizeof(cui_bridge_virtual_list_row_v1) for row_size. Errors preserve
 * order and extents. Only call these APIs between steps on the owner thread. */
typedef struct {
    cui_bridge_node item;
    float extent;
} cui_bridge_virtual_list_row_v1;
CUI_BRIDGE_API cui_bridge_status
cui_bridge_virtual_list_set_rows_v1(cui_bridge_app *, cui_bridge_node list, uint32_t row_size,
                                    const cui_bridge_virtual_list_row_v1 *rows, uint32_t count);
/* Opt in to keeping the first visible Item and its within-row offset across
 * layout edits. The next surviving old successor (or preceding survivor)
 * starts at the leading edge if the anchor is removed. The viewport clamps all offsets.
 * Explicit set_value takes precedence until the next successful composition.
 * Automatic correction queues no change. The default keeps the pixel offset. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_virtual_list_preserve_anchor_v1(cui_bridge_app *,
                                                                            cui_bridge_node list,
                                                                            uint32_t enabled);

typedef struct {
    double x, y;
} cui_bridge_plot_point;
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_set_points(cui_bridge_app *, cui_bridge_node,
                                                            const cui_bridge_plot_point *points,
                                                            uint32_t count);
CUI_BRIDGE_API cui_bridge_status cui_bridge_plot_get_point(cui_bridge_app *, cui_bridge_node,
                                                           uint32_t index,
                                                           cui_bridge_plot_point *out_point);
typedef struct {
    const char *label_utf8;
    double value;
} cui_bridge_chart_datum;
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_set_data(cui_bridge_app *, cui_bridge_node,
                                                           const cui_bridge_chart_datum *,
                                                           uint32_t count);
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_set_kind(cui_bridge_app *, cui_bridge_node,
                                                           uint32_t kind);
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_get_datum(cui_bridge_app *, cui_bridge_node,
                                                            uint32_t index, char *label,
                                                            uint32_t capacity,
                                                            uint32_t *required_capacity,
                                                            double *value);
enum {
    CUI_BRIDGE_CHART_LINE_V1,
    CUI_BRIDGE_CHART_AREA_V1,
    CUI_BRIDGE_CHART_BAR_V1,
    CUI_BRIDGE_CHART_PIE_V1,
    CUI_BRIDGE_CHART_RADAR_V1,
    CUI_BRIDGE_CHART_CANDLESTICK_V1,
    CUI_BRIDGE_CHART_SANKEY_V1
};
enum {
    CUI_BRIDGE_CHART_MAX_DATA_V1 = 64,
    CUI_BRIDGE_CHART_MAX_EXTRA_SERIES_V1 = 7,
    CUI_BRIDGE_CHART_MAX_LINKS_V1 = 256
};
typedef struct {
    const char *label_utf8;
    double value, open, high, low, close;
    uint32_t color_rgba;
} cui_bridge_chart_datum_v1;
typedef struct {
    const char *name_utf8;
    const double *values;
    uint32_t count, color_rgba, fill_rgba;
} cui_bridge_chart_series_v1;
typedef struct {
    uint32_t source, target; /* Zero-based datum indices. */
    double value;
    uint32_t color_rgba;
} cui_bridge_chart_link_v1;
typedef struct {
    uint32_t struct_size, schema_version, kind;
    uint32_t datum_count, extra_series_count, link_count, primary_rgba;
    const cui_bridge_chart_datum_v1 *data;
    const cui_bridge_chart_series_v1 *extra_series;
    const cui_bridge_chart_link_v1 *links;
    const char *primary_name_utf8; /* NULL uses the default name. */
} cui_bridge_chart_model_v1;
/* Atomically copy a dataset and kind between steps on the owner thread.
 * Set struct_size to sizeof(cui_bridge_chart_model_v1) and schema_version to 1.
 * Labels and names are NUL-terminated UTF-8, at most 128 bytes. Numeric values
 * must be finite within +/-1e9. Colors are 0xRRGGBBAA, with zero alpha selecting
 * defaults. Extra series require Line/Area/Radar and one value per datum.
 * OHLC is used by Candlestick. Links require Sankey and an acyclic graph.
 * Zero datums with no series/links clears the chart. Errors leave data, kind
 * and hover unchanged. A successful install starts fresh hover without
 * enqueueing an event. The legacy datum getter reads the scalar value.
 * The legacy kind setter keeps scalar data and clears rich options. The legacy
 * data setter replaces scalar data and clears rich options on the four legacy
 * kinds. Select a legacy kind first to use the old data setter on other kinds. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_set_model_v1(cui_bridge_app *, cui_bridge_node,
                                                               const cui_bridge_chart_model_v1 *);
/* Enable (1) or disable (0) owning datum activations on a Chart node. Model V1
 * must paint before capture can start. Legacy scalar models stay hover-only.
 * Poll the collection FIFO with CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2.
 * Core must admit a primary pointer release. Its press and release must both
 * map to the same datum in the last successful step's Chart geometry.
 * This neither consumes input nor commits a selection. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_capture_activation_v1(cui_bridge_app *,
                                                                        cui_bridge_node,
                                                                        uint32_t enabled);
/* Enable (1) or disable (0) one datum browsing focus stop on a Model V1 Chart.
 * Arrows move in model order, Home/End jump, and navigation is silent. Enter,
 * Space and a targeted accessibility Activate publish the current datum via
 * COLLECTION_CHART_ACTIVATION_V2. Independent of pointer capture. A newly
 * installed model starts at datum zero. An enabled model must paint before
 * taking input. Set between steps on the owner thread. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_set_datum_navigation_v1(cui_bridge_app *,
                                                                          cui_bridge_node,
                                                                          uint32_t enabled);
/* Opt a nonempty Line, Area or Radar Model V1 Chart into individual series
 * activations. Pointer capture and datum navigation are enabled separately.
 * Primary press and release must identify the same point within 12 logical
 * pixels. Left/Right and Home/End browse datums, Up/Down browse visible series.
 * Poll COLLECTION_CHART_SERIES_ACTIVATION_V2 for copied source data.
 * Model replacement restores category mode. Set between steps on the owner
 * thread. Unsupported models return INVALID_STATE. Enabled must be 0 or 1. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_chart_set_series_activation_v1(cui_bridge_app *,
                                                                           cui_bridge_node,
                                                                           uint32_t enabled);
enum {
    CUI_BRIDGE_TABLE_HEADER_BACKGROUND_V1 = 1u << 0,
    CUI_BRIDGE_TABLE_BODY_BACKGROUND_V1 = 1u << 1,
    CUI_BRIDGE_TABLE_ALTERNATE_BACKGROUND_V1 = 1u << 2
};
typedef struct {
    uint32_t struct_size, schema_version, fields;
    uint32_t header_rgba, body_rgba, alternate_rgba;
} cui_bridge_table_row_style_v1;
/* Copy styles for a passive Table. The first direct row is the header.
 * In a sectioned Table, the header fill applies to Header rows. The
 * alternate fill applies to even Body rows across all Body groups.
 * Colors are 0xRRGGBBAA; set the corresponding field even for transparent.
 * Inactive color words must be zero. Exact size and schema 1. NULL or a
 * valid zero-field record clears the override. Owner thread, between steps.
 * Errors preserve the existing style. Changes emit no event. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_set_row_style_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_table_row_style_v1 *);
/* Initialize size and schema before reading. EMPTY means inherited.
 * EMPTY and errors leave the output unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_get_row_style_v1(cui_bridge_app *,
                                                                   cui_bridge_node,
                                                                   cui_bridge_table_row_style_v1 *);
enum {
    CUI_BRIDGE_TABLE_ALIGN_LEFT_V1,
    CUI_BRIDGE_TABLE_ALIGN_CENTER_V1,
    CUI_BRIDGE_TABLE_ALIGN_RIGHT_V1
};
#define CUI_BRIDGE_TABLE_MAX_COLUMNS_V1 64u
typedef struct {
    float minimum, grow;
    uint32_t header_align, cell_align;
} cui_bridge_table_column_style_v1;
/* Copy a prefix of displayed Table column styles. Minimum is [1,4096]
 * logical pixels and grow is [0,4096]. Zero grow fixes the width while
 * space permits. If the minima exceed the authored Table width, they
 * shrink proportionally. Unspecified columns grow equally from a 1px
 * minimum. Columns outside the current grid remain dormant. Use NULL/0
 * to restore the legacy layout. Pass the exact V1 size per element,
 * including at reset. Owner thread, between steps. Emits no event. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_configure_columns_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_table_column_style_v1 *styles,
    uint32_t count, uint32_t element_size);
enum {
    CUI_BRIDGE_TABLE_GRID_MINIMUM_PLUS_EXTRA_V1,
    CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_FIT_V1,
    CUI_BRIDGE_TABLE_GRID_PROPORTIONAL_OVERFLOW_V1
};
/* Copy the same column descriptors with an explicit shared-grid policy.
 * Proportional modes divide the available width by grow after holding any
 * fixed or minimum-bound tracks. FIT shrinks minima if necessary. OVERFLOW
 * preserves them and may make the Table wider than its authored visual
 * width. Use a horizontal scroll viewport to contain that overflow. The
 * largest possible grid, including dormant columns, must fit 65536 logical
 * pixels in OVERFLOW. NULL/0 restores unconfigured legacy layout. Owner
 * thread, between steps. Errors preserve the configuration. No events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_configure_grid_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_table_column_style_v1 *styles,
    uint32_t count, uint32_t element_size, uint32_t policy);
/* Read the configured policy. An unconfigured Table reports MINIMUM_PLUS_EXTRA. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_get_grid_policy_v1(cui_bridge_app *,
                                                                     cui_bridge_node,
                                                                     uint32_t *out);
/* Copy the authored style of a zero-based column. EMPTY means unconfigured.
 * EMPTY and errors leave the output unchanged. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_table_get_column_style_v1(cui_bridge_app *, cui_bridge_node, uint32_t column,
                                     cui_bridge_table_column_style_v1 *out, uint32_t out_size);
/* Set the number of adjacent columns occupied by a retained Table cell Item.
 * One restores a normal cell. A row can occupy at most 64 logical columns.
 * The cell inherits alignment from its first column. Owner thread, between
 * steps. Errors preserve the existing span. Changes emit no event. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_set_cell_span_v1(cui_bridge_app *,
                                                                   cui_bridge_node cell,
                                                                   uint32_t span);
/* Read the authored span. Unconfigured cells return one. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_get_cell_span_v1(cui_bridge_app *,
                                                                   cui_bridge_node cell,
                                                                   uint32_t *out);
enum {
    CUI_BRIDGE_TABLE_CELL_STYLE_PADDING_V1 = 1u << 0,
    CUI_BRIDGE_TABLE_CELL_STYLE_BACKGROUND_V1 = 1u << 1,
    CUI_BRIDGE_TABLE_CELL_STYLE_BORDER_V1 = 1u << 2,
    CUI_BRIDGE_TABLE_CELL_STYLE_CORNERS_V1 = 1u << 3,
    CUI_BRIDGE_TABLE_CELL_STYLE_TEXT_V1 = 1u << 4
};
typedef struct {
    uint32_t struct_size, schema_version, fields, reserved;
    float padding[4], border_widths[4];               /* L,R,T,B */
    float corners[4];                                 /* TL,TR,BL,BR */
    uint32_t background_rgba, border_rgba, text_rgba; /* 0xRRGGBBAA */
} cui_bridge_table_cell_style_v1;
/* Copy a retained Table cell Item's paint/style. Initialize the exact V1
 * size, schema_version=1 and reserved=0. Active lengths are finite [0,4096].
 * Set a field to use its value including explicit zero. NULL or zero fields
 * restores defaults. Owner thread between steps. Errors preserve the copy.
 * Grid, span and events stay unchanged. TEXT sets the built-in label color. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_set_cell_style_v1(
    cui_bridge_app *, cui_bridge_node cell, const cui_bridge_table_cell_style_v1 *);
/* Initialize the V1 size, schema and reserved field before querying.
 * EMPTY means no override. Errors and EMPTY leave the output unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_get_cell_style_v1(
    cui_bridge_app *, cui_bridge_node cell, cui_bridge_table_cell_style_v1 *);
typedef cui_bridge_table_cell_style_v1 cui_bridge_table_part_style_v1;
enum {
    CUI_BRIDGE_TABLE_PART_STYLE_BACKGROUND_V1 = CUI_BRIDGE_TABLE_CELL_STYLE_BACKGROUND_V1,
    CUI_BRIDGE_TABLE_PART_STYLE_BORDER_V1 = CUI_BRIDGE_TABLE_CELL_STYLE_BORDER_V1,
    CUI_BRIDGE_TABLE_PART_STYLE_CORNERS_V1 = CUI_BRIDGE_TABLE_CELL_STYLE_CORNERS_V1,
    CUI_BRIDGE_TABLE_PART_STYLE_TEXT_V1 = CUI_BRIDGE_TABLE_CELL_STYLE_TEXT_V1
};
/* Copy or query a V1 style on a static Table, section, row, cell or caption.
 * Same ownership, record, validation and reset rules as the cell API. Padding
 * remains cell-only. An explicit section fill backs rows without a configured
 * row fill. TEXT inherits through table, section and row to built-in labels;
 * a cell TEXT override applies to its fallback label. Caption TEXT overrides
 * an authored table TEXT, otherwise the caption uses the theme's muted color. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_set_part_style_v1(
    cui_bridge_app *, cui_bridge_node part, const cui_bridge_table_part_style_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_get_part_style_v1(
    cui_bridge_app *, cui_bridge_node part, cui_bridge_table_part_style_v1 *);
/* Create one retained Row for the passive contents of a Table cell Item.
 * Add Row, Column, Label, Badge, Avatar, Kbd, Tag, Icon or Image descendants.
 * Paint is clipped to the aligned cell content area and is inert. The Item
 * text remains the accessible name. An empty or removed slot restores the
 * built-in label. Removing the Item also removes the slot. The app owns the
 * nodes and keys. Owner thread, between steps. Errors leave out_slot and
 * the cell unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_cell_content_create_v1(cui_bridge_app *,
                                                                         cui_bridge_node cell,
                                                                         const char *key_utf8,
                                                                         cui_bridge_node *out_slot);
/* Create a live retained Row in a static Table cell. One passive or live
 * slot is permitted. The passive display kinds, Button, Checkbox, Switch,
 * Toggle, Slider, Input, NumberInput, Rating, Select, Combobox, Menu and
 * DropdownButton, DatePicker, DateTimePicker and palette ColorPicker may
 * be placed in the slot or nested Rows and Columns. Choices take Item
 * children. Choice and picker triggers fit the containing width. Their
 * nonmodal popups can extend beyond the cell and retire when the anchor
 * becomes unavailable. Children own their ordinary events and values.
 * The cell keeps its name and grid coordinates. Fully clipped controls leave
 * the completed focus and accessibility snapshot. Ownership, fallback and
 * failure rules match the passive factory. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_cell_live_content_create_v1(
    cui_bridge_app *, cui_bridge_node cell, const char *key_utf8, cui_bridge_node *out_slot);
enum {
    CUI_BRIDGE_TABLE_SECTION_HEADER_V1 = 1,
    CUI_BRIDGE_TABLE_SECTION_BODY_V1,
    CUI_BRIDGE_TABLE_SECTION_FOOTER_V1
};
/* Create an Item section on a static Table. Add Item rows under it and Item
 * cells under each row. At most one Header and one Footer. Body groups keep
 * insertion order. The Table mounts Header, Body groups, Footer, Caption.
 * Explicit sections cannot coexist with direct row Items. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_section_create_v1(cui_bridge_app *,
                                                                    cui_bridge_node table,
                                                                    uint32_t role,
                                                                    const char *key_utf8,
                                                                    cui_bridge_node *out_section);
/* Create the optional text-only Item below the grid. Set its text with
 * cui_bridge_set_text. The Table key stays the accessible table name.
 * Available for both direct and sectioned rows. Both factories take owned
 * copies of keys, use normal app node limits, leave outputs unchanged on
 * error, and run on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_table_caption_create_v1(cui_bridge_app *,
                                                                    cui_bridge_node table,
                                                                    const char *key_utf8,
                                                                    cui_bridge_node *out_caption);
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set(cui_bridge_app *, cui_bridge_node,
                                                           const char *const *headers,
                                                           uint32_t column_count,
                                                           const char *const *cells,
                                                           uint32_t row_count);
/* Transactionally copies headers, cells and distinct nonzero row keys. The
 * existing limits of 16 columns, 32 rows and 128 bytes per string apply.
 * Preserves vertical position by key and within-row offset (old index if
 * removed), clamped to the new viewport. Surviving selection, keyboard cursor
 * and sort column retain their identities. A replacement emits no event.
 * get_state and change events report the selected row key (zero if none).
 * Cell access and bounds still use zero-based indices in the supplied data.
 * The legacy setter keeps assigning keys 1..row_count and resetting state.
 * Scoped typography sizes built-in labels, rows, headings and automatic
 * summary height. A fixed body viewport height stays in logical pixels.
 * When row height changes, the visible logical row stays anchored within
 * the new scroll limits. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_keyed(
    cui_bridge_app *, cui_bridge_node, const char *const *headers, uint32_t column_count,
    const char *const *cells, const uint32_t *row_keys, uint32_t row_count);
/* Maximum per table, independent of available app-wide storage. A runtime
 * loaded provider supports this extension when it exports both V1 functions. */
CUI_BRIDGE_API uint32_t cui_bridge_data_table_max_row_capacity_v1(void);
/* Same copying and interaction rules as set_keyed. Owner thread, between
 * steps. Capacity must be nonzero and at least row_count. Pass NULL for
 * cells and keys with zero rows. Allocates for submitted rows, and preserves
 * the 16-column and 128-byte string limits. The provider row limit and the
 * app-wide 32 MiB retained opt-in allocation budget return CAPACITY when
 * exceeded. Allocation failure returns OUT_OF_MEMORY. Any failure preserves
 * the old matrix, interaction state and unclaimed paging edge. A successful
 * ordinary set/set_keyed replacement returns the table to capacity 32. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_keyed_capacity_v1(
    cui_bridge_app *, cui_bridge_node, const char *const *headers, uint32_t column_count,
    const char *const *cells, const uint32_t *row_keys, uint32_t row_count, uint32_t row_capacity);
/* Owner thread, between steps, on a DataTable with bound columns. Pass 0 or 1.
 * Loading replaces body rows with a busy status and suppresses interaction.
 * A transition clears the unclaimed load-more edge and re-arms paging for when
 * the table is ready. Applying the same value is a no-op. This flag survives
 * data replacement and does not change the matrix, selection or sort. It
 * emits no notification. The app owns pending work and its cancellation. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_loading_v1(cui_bridge_app *,
                                                                      cui_bridge_node,
                                                                      uint32_t loading);
#define CUI_BRIDGE_DATA_TABLE_MAX_CONTENT_SLOTS_V1 64u
/* Create a table-owned ROW for passive content between steps. row_key 0
 * addresses a column heading. A nonzero key addresses an existing row in a
 * keyed matrix. source_column is zero-based and independent of display order.
 * Each address admits one slot. Add Row, Column, Label, Badge, Avatar, Kbd,
 * Tag, Icon or Image descendants. Paint is clipped and inert. Matrix text
 * stays the accessible name. Removing the slot or all its children restores
 * default paint. Missing rows/columns and positional body data suspend their
 * slots until those keyed addresses return. Remove obsolete slots when
 * reusing any source identity. The output is unchanged on failure. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_content_create_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t row_key, uint32_t source_column,
    const char *key_utf8, cui_bridge_node *out_slot);
/* Place a retained Button in an existing keyed body cell. The column index is
 * zero-based in source order. A Button and passive slot share the same address
 * and capacity limits. The returned handle uses ordinary Button setters and
 * starts at size XS. Its height fits the padded cell. Pointer/key activation
 * addresses the Button independently of the Table. Loading, missing addresses
 * and fully clipped Button bounds suspend it. The output is unchanged on
 * failure. Call on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cell_button_create_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t row_key, uint32_t source_column,
    const char *key_utf8, cui_bridge_node *out_button);
/* Place a retained Checkbox, Switch or Toggle in an existing keyed body cell.
 * source_column is zero-based in source order. The control starts at size XS.
 * Ordinary Boolean setters and change notifications apply. The child shares
 * the address and capacity with Buttons and passive slots. It is suspended
 * while loading, absent or outside its visible cell region. The output is
 * unchanged on failure. Call on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cell_boolean_create_v1(
    cui_bridge_app *, cui_bridge_node table, uint32_t row_key, uint32_t source_column,
    cui_bridge_kind kind, const char *key_utf8, cui_bridge_node *out_control);
/* Place a retained single-line Input in an existing keyed body cell. It
 * starts at size XS. Its key supplies its accessible name. Ordinary Input
 * setters and notifications apply.
 * The padded cell caps the size. The field submits when its box fits in
 * the visible pane and retains its draft while suspended. It shares the
 * address and capacity with other cell content. The output is unchanged
 * on failure. Call on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cell_input_create_v1(
    cui_bridge_app *, cui_bridge_node table, uint32_t row_key, uint32_t source_column,
    const char *key_utf8, cui_bridge_node *out_input);
/* Mount a Textarea in a keyed body cell with ordinary Textarea settings and
 * copied TEXT Change notifications. It starts at XS and uses the node key as
 * its accessible name. The padded cell determines both dimensions, capped
 * by positive configured extents. The table owns row sizing. Overflow
 * scrolls within the editor. If the box cannot fit, the cell paints its
 * matrix text. Moving the cell within the table or omitting it retires its
 * input and preserves its draft. The output is unchanged on failure. Call
 * on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cell_textarea_create_v1(
    cui_bridge_app *, cui_bridge_node table, uint32_t row_key, uint32_t source_column,
    const char *key_utf8, cui_bridge_node *out_textarea);
/* Place a retained NumberInput in an existing keyed body cell. It starts at
 * size XS. Its key supplies its accessible name unless text is set. Ordinary
 * range, value, size and scalar Change APIs apply. Width 0 or -1 fills the
 * padded cell. A positive width caps the editor and both step controls.
 * If the box cannot fit in the visible pane, the matrix text appears instead.
 * Moving or omitting the box retires old input and preserves its draft and
 * value. It shares the address and capacity with other cell content. The
 * output is unchanged on failure. Call on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cell_number_input_create_v1(
    cui_bridge_app *, cui_bridge_node table, uint32_t row_key, uint32_t source_column,
    const char *key_utf8, cui_bridge_node *out_input);
/* Place a retained Select in an existing keyed body cell, with the key as its
 * accessible name. It starts at size XS and accepts ordinary leaf Item options
 * and Select notifications. The padded cell caps the trigger. Its popup closes
 * if the trigger is suspended, while selection is retained. It shares the
 * existing cell address and capacity limits. The output is unchanged on failure.
 * Call on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cell_select_create_v1(
    cui_bridge_app *, cui_bridge_node table, uint32_t row_key, uint32_t source_column,
    const char *key_utf8, cui_bridge_node *out_select);
/* Create a live retained Row in an existing keyed body cell. It shares the
 * address and capacity limits with the passive slot and dedicated controls.
 * The Row accepts live static Table cell children, Select, Combobox, Menu and
 * DropdownButton with leaf Items, DatePicker, DateTimePicker and palette
 * ColorPicker. Children keep their own focus and events. Popups can extend
 * beyond the table and close when their trigger is suspended. Picker popups
 * and command menus also close on cell movement. The previous row or column
 * position stops receiving input.
 * The slot is omitted when the cell is fully hidden or unavailable.
 * Completely clipped descendants leave the completed semantic snapshot.
 * Empty content restores the matrix label. Failure leaves the output unchanged.
 * Call on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cell_live_content_create_v1(
    cui_bridge_app *, cui_bridge_node table, uint32_t row_key, uint32_t source_column,
    const char *key_utf8, cui_bridge_node *out_slot);
/* Resolve a dedicated keyed control, a live cell Row or any of its descendants
 * to its table, row key and zero-based source column, including while suspended.
 * All three outputs are required and stay unchanged on failure. Call on the
 * owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cell_control_address_v1(
    cui_bridge_app *, cui_bridge_node control, cui_bridge_node *out_table, uint32_t *out_row_key,
    uint32_t *out_source_column);
/* Group levels are zero-based, consecutive and sorted. Within each level the
 * spans partition all columns in display order and cannot cross the pinned
 * boundary. A label is copied (up to 128 UTF-8 bytes). At most 16 levels and
 * 16 groups per level. NULL/0 clears. Keyed updates with the same number of
 * columns keep groups. Positional updates and a different count clear them.
 * The opt-in allocation is charged to the existing DataTable budget. Failure
 * preserves the applied layout. Call on the owner thread between steps. */
typedef struct {
    uint32_t level, span;
    const char *label_utf8;
} cui_bridge_data_table_group_v1;
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_configure_groups_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_data_table_group_v1 *groups, uint32_t count,
    uint32_t element_size);

enum {
    CUI_BRIDGE_DATA_TABLE_ROW_HEADING_V1 = 1,
    CUI_BRIDGE_DATA_TABLE_GROUP_HEADING_V1,
    CUI_BRIDGE_DATA_TABLE_EMPTY_CONTENT_V1,
    CUI_BRIDGE_DATA_TABLE_LOADING_CONTENT_V1,
    CUI_BRIDGE_DATA_TABLE_SUMMARY_FOOTER_V1
};
typedef struct {
    uint32_t kind, row_key, level, group;
} cui_bridge_data_table_region_v1;
/* Same ownership and total slot limit as content_create_v1. A row heading
 * uses a nonzero key in a bound keyed matrix. A group heading uses zero-based
 * level and group indices in the applied layout. All unused fields must be
 * zero. Status and footer regions use kind only. The passive footer opts the
 * table into header/body/footer Grid semantics. Its text (set_text, up to
 * 128 bytes) names the summary and paints it if the slot has no children.
 * Removing the footer restores legacy indexing. Other slots keep their
 * original names and actions and revert to default paint when empty.
 * Output is unchanged on failure. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_region_content_create_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_data_table_region_v1 *region,
    uint32_t region_size, const char *key_utf8, cui_bridge_node *out_slot);
/* Create a live Row in the fixed DataTable summary footer. It shares the
 * passive footer address and content slot limit. Height is in logical pixels
 * from 0 through 4096. Zero uses 48. The returned Row supports the passive
 * display kinds and the controls admitted by a live static Table cell.
 * Children use their ordinary values, events and focus. Loading and disabled
 * tables disable them. Clipped descendants leave the completed semantic
 * snapshot. The Row text is the summary cell name and the empty fallback.
 * Call on the owner thread between steps. Output is unchanged on failure. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_footer_live_content_create_v1(
    cui_bridge_app *, cui_bridge_node table, float height, const char *key_utf8,
    cui_bridge_node *out_slot);

/* Retained near-end demand, copied after a successful step. The visible
 * window is [visible_begin, visible_end) in the supplied matrix, without
 * overscan. The last row key is zero for an empty matrix. A local key does
 * not describe a remote service cursor. Capacity is the active matrix's
 * row capacity. The V1 record is 32 bytes. */
typedef struct {
    uint64_t frame;
    uint32_t row_count, visible_begin, visible_end, last_row_key, capacity, reserved;
} cui_bridge_data_table_load_more_v1;
CUI_BRIDGE_API uint32_t cui_bridge_data_table_load_more_size_v1(void);
/* Owner thread, between steps, on a DataTable with bound columns. Off by
 * default. Pass enabled 0 or 1 and threshold 0..32 remaining rows. Changing
 * policy clears an unclaimed edge; applying the same values is idempotent.
 * Successful data replacement preserves policy and clears the old edge.
 * Disabled, loading or full tables do not raise new edges. The application owns
 * in-flight work, cancellation and stale-response checks. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_configure_load_more_v1(cui_bridge_app *,
                                                                              cui_bridge_node,
                                                                              uint32_t enabled,
                                                                              uint32_t threshold);
/* Consumes one pending edge on OK. EMPTY or error leaves out unchanged.
 * Pass the exact V1 size. At most one unclaimed edge is retained per table.
 * Polling does not dispatch callbacks or change any interaction state. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_poll_load_more_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t out_size, cui_bridge_data_table_load_more_v1 *out);
typedef struct {
    uint64_t id;
    cui_bridge_data_table_load_more_v1 viewport;
} cui_bridge_data_table_page_request_v1;
/* Claim the next load-more edge on a bound keyed table, with at most one
 * in-flight request. Use either this claim or the ordinary load-more poll
 * to consume demand. On EMPTY or error, out is unchanged. Pass its exact
 * V1 size. The request can be copied. Claims have no renderer callbacks. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_data_table_claim_page_v1(cui_bridge_app *, cui_bridge_node table, uint32_t out_size,
                                    cui_bridge_data_table_page_request_v1 *out);
/* Copy row-major cells and distinct new nonzero keys, preserving bound
 * headers and keyed table state. Columns must match the live source count.
 * A non-final page requires at least one row. A final empty page is valid.
 * Failure preserves the claim and data. Success consumes the claim, rearms
 * demand if has_more=1 and disables demand if has_more=0. All page calls run
 * on the owner thread between steps. The host owns I/O and its cursor. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_append_page_v1(
    cui_bridge_app *, cui_bridge_node table, uint64_t request_id, uint32_t column_count,
    const char *const *cells, const uint32_t *row_keys, uint32_t row_count, uint32_t has_more);
/* End the matching claim. Retry=1 rearms demand, retry=0 turns paging off.
 * This is logical cancellation of the UI claim. Changed load-more policy,
 * a successful snapshot replacement or removal also invalidates a claim.
 * Mismatched or expired request IDs return STALE_HANDLE. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cancel_page_v1(cui_bridge_app *,
                                                                      cui_bridge_node table,
                                                                      uint64_t request_id,
                                                                      uint32_t retry);

#define CUI_BRIDGE_DATA_TABLE_WINDOW_ROW_LIMIT_V1 100000u
typedef struct {
    uint64_t id, frame;
    uint32_t logical_count, first, count, visible_begin, visible_end, reserved;
} cui_bridge_data_table_window_request_v1;
/* Start a new indexed source with no resident rows. Copy headers and keep
 * compatible column configuration. Reset vertical position and selection.
 * The logical count is independent of resident_capacity (1..max_row_capacity).
 * A zero logical count is empty. The window uses the DataTable byte budget.
 * Call between steps on the owner thread. Failure preserves the old source. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_window_source_v1(
    cui_bridge_app *, cui_bridge_node table, const char *const *headers, uint32_t column_count,
    uint32_t logical_count, uint32_t resident_capacity);
/* Scroll an indexed source to a zero-based logical position, clamped to
 * the last viewport. A changed offset or pending keyboard destination
 * retires the old window request. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_reveal_index_v1(cui_bridge_app *,
                                                                       cui_bridge_node table,
                                                                       uint32_t index);
/* Claim missing rows from the latest eligible successful step. The record
 * contains a buffered [first, first + count) and the original visible range.
 * A small window prioritizes the current or pending focused row. At most one
 * claim is current. EMPTY or error leaves out unchanged. Pass the exact
 * record size. A newly required range retires a claim that cannot cover it. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_data_table_claim_window_v1(cui_bridge_app *, cui_bridge_node table, uint32_t out_size,
                                      cui_bridge_data_table_window_request_v1 *out);
/* Copy a complete contiguous response in requested order and current source
 * column order. Pass exactly the claimed row count with distinct nonzero keys.
 * The app keeps keys stable for an item. Success replaces resident rows
 * silently and keeps selection and scroll. Input and allocation errors leave
 * the claim intact. A retired or foreign receipt returns STALE_HANDLE. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_complete_window_v1(
    cui_bridge_app *, cui_bridge_node table, uint64_t request_id, uint32_t column_count,
    const char *const *cells, const uint32_t *row_keys, uint32_t row_count);
/* Retire the matching receipt. Retry=1 allows an immediate fresh claim;
 * retry=0 suppresses demand until the visible or required range changes.
 * These calls are owner-thread only. Request records can be copied to a
 * worker. The host owns transport and cancellation. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cancel_window_v1(cui_bridge_app *,
                                                                        cui_bridge_node table,
                                                                        uint64_t request_id,
                                                                        uint32_t retry);
/* Rows are zero-based logical positions. A hole returns EMPTY without
 * changing destination or required_capacity. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_get_cell(cui_bridge_app *, cui_bridge_node,
                                                                uint32_t row, uint32_t column,
                                                                char *destination,
                                                                uint32_t capacity,
                                                                uint32_t *required_capacity);
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_get_state(cui_bridge_app *, cui_bridge_node,
                                                                 uint32_t *row, uint32_t *column,
                                                                 uint32_t *sort_column,
                                                                 uint32_t *sort_direction);
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_selection_mode(
    cui_bridge_app *, cui_bridge_node, uint32_t mode); /* 0 row, 1 column, 2 cell */
/* A hole in an indexed source returns EMPTY without changing out_bounds. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_cell_bounds(cui_bridge_app *,
                                                                   cui_bridge_node, uint32_t row,
                                                                   uint32_t column,
                                                                   cui_bridge_rect *out_bounds);
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_header_bounds(cui_bridge_app *,
                                                                     cui_bridge_node,
                                                                     uint32_t column,
                                                                     cui_bridge_rect *out_bounds);
/* Enable a numbered leading band on a bound table between steps. Width is
 * 0 for the Table default or 16..256 logical pixels. Disabling requires width
 * 0. Data replacement keeps the setting. Row mode allows selection; Cell and
 * Column modes keep the headers invokable without changing selection mode. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_configure_row_headers_v1(
    cui_bridge_app *, cui_bridge_node table, uint32_t enabled, float width);
/* Query the last completed box for a current stable row key, including mounted
 * overscan. An unknown key is INVALID_ARGUMENT. A hidden or unmounted header
 * is INVALID_STATE. Failure leaves the output untouched. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_row_header_bounds_v1(
    cui_bridge_app *, cui_bridge_node table, uint32_t row_key, cui_bridge_rect *out_bounds);
typedef struct {
    uint32_t row, column;
} cui_bridge_data_table_selection_pair_v1;
/* Configure between steps on a bound table. Zero returns to single selection.
 * Enabling or disabling clears the previous selection. A capacity change
 * preserves the set if it fits. The maximum is 4096 pairs. Positional or
 * different-column-count replacement clears it without disabling the feature.
 * A same-count keyed replacement keeps surviving pairs. No setter enqueues.
 * The existing state query returns the primary pair, which can be outside the
 * set after a modifier toggle. Use the set query to test membership. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_configure_multi_selection_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t capacity);
/* Copy the current set in reducer order, which has no semantic significance.
 * With multi-selection off, returns INVALID_STATE. A short/null nonempty
 * buffer reports required_count and copies nothing. Empty sets permit NULL. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_get_selection_set_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_data_table_selection_pair_v1 *items,
    uint32_t capacity, uint32_t *required_count);
/* Programmatically replace a live multi-selection. Pairs must be distinct,
 * have bound keys, and match the current selection mode. The last pair is
 * the primary and range anchor. Zero clears the set. Copies before returning
 * and enqueues nothing. Invalid or over-capacity input keeps the old set. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_replace_selection_set_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_data_table_selection_pair_v1 *items,
    uint32_t count);
/* Opt into complete applied set changes. Requires multi-selection when
 * enabling. Disabling capture leaves existing queued snapshots readable.
 * To receive them, use the collection poll's DATA_TABLE_SET flag. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_selection_set_events_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t enabled);
#define CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1 (1u << 0)
#define CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1 (1u << 1)
typedef struct {
    float width, minimum, maximum;
    uint32_t flags;
} cui_bridge_data_table_column_layout_v1;
/* Between steps on the owner thread. Pass the exact V1 element size and
 * one descriptor per bound column, in source order. Valid widths are
 * finite, at least max(16, minimum), and at most maximum (65536 when zero).
 * Minimum must be nonnegative and maximum cannot exceed 65536. A column
 * without MOVABLE also stops other columns from crossing it.
 * Copies the values, preserving display order. NULL with count 0 resets
 * widths to 100, minimums to 20, flags to 0 and restores source order.
 * Pin count is configured independently and applies to the resulting order.
 * On success, active resize/reorder gestures end without a notification.
 * Errors leave all columns intact. Keyed replacements with the same column
 * count retain layouts, order and active gestures. Other replacements reset
 * column layouts. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_configure_columns_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_data_table_column_layout_v1 *columns,
    uint32_t count, uint32_t element_size);
/* Both source_column and display_index are zero-based. Reports the current
 * width after any user resizing. Errors leave both outputs unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_get_column_layout_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t source_column, uint32_t out_size,
    cui_bridge_data_table_column_layout_v1 *out, uint32_t *display_index);
typedef struct {
    float left, right, top, bottom;
} cui_bridge_data_table_column_padding_v1;
/* Copy leaf-heading and body content insets for a bound, zero-based source
 * column. Owner thread, between steps. Pass the exact V1 size, including
 * when NULL restores inherited padding. Edges are finite in [0,4096].
 * Insets follow the column through moves, layout reset and same-count
 * keyed replacements. Other matrix replacements restore defaults.
 * Storage is charged to the app's DataTable budget and freed on the last
 * reset. Failure is atomic. Padding changes emit no interaction record. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_column_padding_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t source_column,
    const cui_bridge_data_table_column_padding_v1 *padding, uint32_t size);
/* Read an authored override before layout fitting. EMPTY means inherited
 * padding. EMPTY and errors leave out unchanged. Pass the exact V1 size. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_get_column_padding_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t source_column,
    cui_bridge_data_table_column_padding_v1 *out, uint32_t size);
/* Pin the first count columns in display order on a bound table, between steps.
 * Zero unpins all columns. count may equal the number of columns. A changed
 * count resets horizontal scroll and cancels horizontal scrollbar dragging.
 * Active column gestures continue against the applied boundary. Pinning
 * emits no events and leaves selection and sort intact.
 * Same-count keyed replacements retain pinning; other data replacements clear
 * it. Resetting layouts keeps count and restores source order. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_pinned_column_count_v1(cui_bridge_app *,
                                                                                  cui_bridge_node,
                                                                                  uint32_t count);
/* Read the applied count. Failure leaves out_count unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_get_pinned_column_count_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t *out_count);
typedef struct {
    uint32_t hour, minute, second;
} cui_bridge_time;
typedef struct {
    int32_t year, month, day;
} cui_bridge_date;
typedef struct {
    cui_bridge_date date; /* All zero when absent. */
    cui_bridge_time time; /* Local civil time, including when the date is absent. */
} cui_bridge_date_time_v1;
typedef struct {
    cui_bridge_date start, end;
} cui_bridge_date_range_v1;
/* Additive localized kind55 route. Owned fixed-width V1 records; no borrowed
 * pointers. All reserved/trailing bytes are zero. Version1 requires exact sizes.
 * Legacy unconfigured TimeField rendering/setters/events remain unchanged. */
#define CUI_BRIDGE_TIME_FIELD_VERSION_V1 UINT32_C(1)
#define CUI_BRIDGE_TIME_TOKEN_BYTES_V1 16u
#define CUI_BRIDGE_TIME_NAME_BYTES_V1 64u
#define CUI_BRIDGE_TIME_TEXT_BYTES_V1 160u
enum {
    CUI_BRIDGE_TIME_FIELD_DISABLED_V1 = 1u,
    CUI_BRIDGE_TIME_FIELD_READONLY_V1 = 2u,
    CUI_BRIDGE_TIME_FIELD_OWNER_INVALID_V1 = 4u
};
enum { CUI_BRIDGE_TIME_H23_V1 = 0, CUI_BRIDGE_TIME_H12_V1 = 1 };
enum { CUI_BRIDGE_TIME_MINUTE_V1 = 0, CUI_BRIDGE_TIME_SECOND_V1 = 1 };
enum { CUI_BRIDGE_TIME_HAS_MINIMUM_V1 = 1u, CUI_BRIDGE_TIME_HAS_MAXIMUM_V1 = 2u };
enum {
    CUI_BRIDGE_TIME_OK_V1 = 0,
    CUI_BRIDGE_TIME_INVALID_ARGUMENT_V1 = 1,
    CUI_BRIDGE_TIME_INVALID_CONFIG_V1 = 2,
    CUI_BRIDGE_TIME_INVALID_SYNTAX_V1 = 3,
    CUI_BRIDGE_TIME_INVALID_VALUE_V1 = 4,
    CUI_BRIDGE_TIME_OUT_OF_RANGE_V1 = 5,
    CUI_BRIDGE_TIME_BUFFER_TOO_SMALL_V1 = 6
};
typedef struct {
    uint32_t length;
    uint8_t bytes[CUI_BRIDGE_TIME_TOKEN_BYTES_V1];
} cui_bridge_time_token_v1;
typedef struct {
    uint32_t length;
    uint8_t bytes[CUI_BRIDGE_TIME_NAME_BYTES_V1];
} cui_bridge_time_name_v1;
typedef struct {
    uint32_t struct_size, version, flags, cycle, precision, bounds_flags, reserved[2];
    cui_bridge_time minimum, maximum;
    uint64_t edit_generation;
    /* digits0..9, separator, period_separator, am, pm; explicit even if inactive. */
    cui_bridge_time_token_v1 tokens[14];
    /* Hour, Minute, Second, Period; empty selects the C default name. */
    cui_bridge_time_name_v1 names[4];
} cui_bridge_time_field_config_v1;
typedef struct {
    uint32_t struct_size, version, reserved[2];
    cui_bridge_node node;
    uint64_t frame_sequence;
    uint32_t status, validation, changed, rejected_count;
    cui_bridge_time previous, value;
    uint32_t queued_change_count, frame_status;
} cui_bridge_time_field_result_v1;
typedef struct {
    uint32_t struct_size, version, frame_status, reserved;
    cui_bridge_node node;
    uint64_t frame_sequence;
    cui_bridge_time previous, value;
    uint32_t validation, rejected_count;
} cui_bridge_time_field_change_v1;
/* Native owner OS thread stays alive through destroy; serialize all calls.
 * Successful enable opts this app into the existing private owner check, without
 * enabling Slider. Destroy is unchecked/void: no concurrent/wrong-thread destroy.
 * Default/shared WASM and NO_TLS builds are unsupported. Explicit unshared WASM
 * reuses CUI_BRIDGE_SLIDER_WASM_UNSHARED and requires final-module verification.
 * Capacity1..4096 (0=>4096), immutable after enable. All configured live nodes
 * reserve one possible observation before time/poll/begin/input changes; drain
 * the independent FIFO to make room. No change is a controlled proposal.
 * Tokens are strict UTF8/no NUL/prefix-free1..16 bytes; names0..64. No locale
 * lookup/case folding. Same-day inclusive bounds; minute seconds must be zero.
 * Output records must be initialized with exact struct_size/version; other
 * input output-record fields are ignored. Failure leaves output unchanged.
 * Poll copies/consumes only on OK. Removal prunes unread records. Applied changes
 * survive later frame failure with actual frame_status, not proof of painting.
 * Result getters reject failed/omitted/unready frames; clear-error is no recovery.
 * No foreign callback inside step; drain after step/render, including errors.
 * Old set_time keeps its range checks on configured nodes; owner domain errors
 * render invalid, never clamp. Clear-validation changes only transient validation.
 * Config/strings copy synchronously. No public draft/state borrowing is exposed. */
CUI_BRIDGE_API uint32_t cui_bridge_time_field_versions(void);
CUI_BRIDGE_API uint32_t cui_bridge_time_field_config_size_v1(void);
CUI_BRIDGE_API uint32_t cui_bridge_time_field_result_size_v1(void);
CUI_BRIDGE_API uint32_t cui_bridge_time_field_change_size_v1(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_time_field_enable_v1(cui_bridge_app *, uint32_t);
CUI_BRIDGE_API cui_bridge_status cui_bridge_time_field_configure_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_time_field_config_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_time_field_get_config_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_time_field_config_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_time_field_get_result_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_time_field_result_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_time_field_clear_validation_v1(cui_bridge_app *,
                                                                           cui_bridge_node);
CUI_BRIDGE_API cui_bridge_status
cui_bridge_time_field_poll_change_v1(cui_bridge_app *, cui_bridge_time_field_change_v1 *);

typedef enum {
    CUI_BRIDGE_BUTTON_PRIMARY = 0,
    CUI_BRIDGE_BUTTON_SECONDARY,
    CUI_BRIDGE_BUTTON_OUTLINE,
    CUI_BRIDGE_BUTTON_GHOST
} cui_bridge_button_variant;
enum {
    CUI_BRIDGE_BUTTON_FOCUS_LEGACY_V1 = 0,
    CUI_BRIDGE_BUTTON_FOCUS_VARIANT_V1 = 1,
    CUI_BRIDGE_BUTTON_FOCUS_OUTER_RING_V1 = 2
};
typedef enum {
    CUI_BRIDGE_SIZE_INHERIT = 0,
    CUI_BRIDGE_SIZE_XS,
    CUI_BRIDGE_SIZE_SM,
    CUI_BRIDGE_SIZE_BASE,
    CUI_BRIDGE_SIZE_MD,
    CUI_BRIDGE_SIZE_LG,
    CUI_BRIDGE_SIZE_XL,
    CUI_BRIDGE_SIZE_2XL,
    CUI_BRIDGE_SIZE_3XL,
    CUI_BRIDGE_SIZE_4XL,
    CUI_BRIDGE_SIZE_5XL,
    CUI_BRIDGE_SIZE_6XL,
    CUI_BRIDGE_SIZE_7XL,
    CUI_BRIDGE_SIZE_8XL,
    CUI_BRIDGE_SIZE_9XL
} cui_bridge_button_size;
/* Shared scale. Existing Button size functions retain their Button-only
 * contract and enum values. */
typedef cui_bridge_button_size cui_bridge_design_size;
typedef enum {
    CUI_BRIDGE_ROUND_THEME = 0,
    CUI_BRIDGE_ROUND_NONE,
    CUI_BRIDGE_ROUND_SMALL,
    CUI_BRIDGE_ROUND_LARGE,
    CUI_BRIDGE_ROUND_CUSTOM
} cui_bridge_button_rounding;
typedef enum {
    CUI_BRIDGE_ATTACHMENT_PENDING = 0,
    CUI_BRIDGE_ATTACHMENT_UPLOADING,
    CUI_BRIDGE_ATTACHMENT_PROCESSING,
    CUI_BRIDGE_ATTACHMENT_FAILED,
    CUI_BRIDGE_ATTACHMENT_COMPLETE
} cui_bridge_attachment_status;
typedef enum {
    CUI_BRIDGE_POINTER_MOVE = 0,
    CUI_BRIDGE_POINTER_DOWN,
    CUI_BRIDGE_POINTER_UP
} cui_bridge_pointer_phase;
typedef enum {
    CUI_BRIDGE_POINTER_PRIMARY = 0,
    CUI_BRIDGE_POINTER_SECONDARY,
    CUI_BRIDGE_POINTER_MIDDLE
} cui_bridge_pointer_button;
typedef enum { CUI_BRIDGE_KEY_DOWN = 0, CUI_BRIDGE_KEY_UP = 1 } cui_bridge_key_phase;
typedef enum {
    CUI_BRIDGE_KEY_TAB = 1,
    CUI_BRIDGE_KEY_ENTER,
    CUI_BRIDGE_KEY_SPACE,
    CUI_BRIDGE_KEY_ESCAPE,
    CUI_BRIDGE_KEY_LEFT,
    CUI_BRIDGE_KEY_RIGHT,
    CUI_BRIDGE_KEY_UP_ARROW,
    CUI_BRIDGE_KEY_DOWN_ARROW,
    CUI_BRIDGE_KEY_HOME,
    CUI_BRIDGE_KEY_END,
    CUI_BRIDGE_KEY_BACKSPACE,
    CUI_BRIDGE_KEY_DELETE,
    CUI_BRIDGE_KEY_A,
    CUI_BRIDGE_KEY_Z,
    CUI_BRIDGE_KEY_Y,
    CUI_BRIDGE_KEY_C,
    CUI_BRIDGE_KEY_X,
    CUI_BRIDGE_KEY_V,
    CUI_BRIDGE_KEY_PAGE_UP,
    CUI_BRIDGE_KEY_PAGE_DOWN,
    CUI_BRIDGE_KEY_F10,
    CUI_BRIDGE_KEY_CONTEXT_MENU
} cui_bridge_key;
enum {
    CUI_BRIDGE_MOD_SHIFT = 1u,
    CUI_BRIDGE_MOD_CTRL = 2u,
    CUI_BRIDGE_MOD_ALT = 4u,
    CUI_BRIDGE_MOD_META = 8u
};
typedef struct {
    uint32_t key, modifiers; /* CUI_BRIDGE_KEY_* and a combination of CUI_BRIDGE_MOD_*. */
} cui_bridge_key_chord_v1;
#define CUI_BRIDGE_MAX_SUPPRESSED_EDIT_KEYS_V1 32u
/* Replace this field's copied list of suppressed editing shortcuts between
 * steps. Input, Textarea, Editor, Input Group, and NumberInput are supported,
 * including independent Form controls. Settings-owned fields are excluded.
 * Zero count restores defaults. Nonzero count requires a list. Arrows, Home,
 * End, Page Up/Down, Backspace and Delete accept any modifier combination.
 * A/Z/Y/C/X/V require CTRL or META. Matching is exact, including on repeats.
 * Only routed key-downs outside IME/preferred character input are consumed.
 * The setter leaves the text, selection, focus and notifications alone. It
 * does not intercept native default behavior or deliver a shortcut callback. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_suppressed_edit_keys_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_key_chord_v1 *, uint32_t count);
typedef enum {
    CUI_BRIDGE_EVENT_CLICK = 1,
    CUI_BRIDGE_EVENT_CHANGE = 2,
    CUI_BRIDGE_EVENT_CLOSE = 3,
    CUI_BRIDGE_EVENT_SUBMIT = 4,    /* Only when capture is enabled for a field. */
    CUI_BRIDGE_EVENT_LIFECYCLE = 5, /* Typed-only event; legacy pollers skip it. */
    CUI_BRIDGE_EVENT_COMMIT = 6,    /* Typed-only explicit confirmation. */
    CUI_BRIDGE_EVENT_REQUEST = 7    /* Typed-only proposal; does not apply a value. */
} cui_bridge_event_type;
typedef enum {
    CUI_BRIDGE_SURFACE_ACCEPTED = 1,
    CUI_BRIDGE_SURFACE_CANCELLED = 2,
    CUI_BRIDGE_SURFACE_CLOSED = 3
} cui_bridge_surface_result;
typedef struct {
    cui_bridge_event_type type;
    cui_bridge_node node;
    uint64_t frame_sequence;
} cui_bridge_event;
typedef struct {
    cui_bridge_event_type type;
    cui_bridge_node node;
    uint64_t frame_sequence;
    uint32_t checked;
    double value;
    uint32_t text_length;     /* Bytes excluding NUL. */
    cui_bridge_node selected; /* Full selected Item snapshot; zero when inapplicable. */
} cui_bridge_event_ex;
/* Additive queued NOTIFICATION schema; existing ABI/version and event structs
 * are unchanged. Tags/flags are fixed-width fields, not ABI-sized enums. */
#define CUI_BRIDGE_NOTIFICATION_V1 1u
#define CUI_BRIDGE_NOTIFY_ACTIVATE 1u
#define CUI_BRIDGE_NOTIFY_CHANGE 2u
#define CUI_BRIDGE_NOTIFY_LIFECYCLE 3u
#define CUI_BRIDGE_NOTIFY_SUBMIT 4u
#define CUI_BRIDGE_NOTIFY_REQUEST 5u /* opt-in application decision */
#define CUI_BRIDGE_NOTIFY_COMMIT 6u
#define CUI_BRIDGE_PAYLOAD_NONE 0u
#define CUI_BRIDGE_PAYLOAD_BOOLEAN 1u
#define CUI_BRIDGE_PAYLOAD_SCALAR 2u    /* opt-in only; old V1 poll returns LEGACY */
#define CUI_BRIDGE_PAYLOAD_TEXT 3u      /* opt-in plain-text snapshot */
#define CUI_BRIDGE_PAYLOAD_SELECTION 4u /* opt-in selected handle */
#define CUI_BRIDGE_PAYLOAD_TABLE 5u
#define CUI_BRIDGE_PAYLOAD_SURFACE 6u
#define CUI_BRIDGE_PAYLOAD_LEGACY 7u
#define CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION 8u /* opt-in activation snapshot */
#define CUI_BRIDGE_PAYLOAD_DIALOG_ACTION 9u     /* opt-in named Footer Button activation */
#define CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE 10u     /* opt-in built-in Dialog dismissal */
#define CUI_BRIDGE_PAYLOAD_COMBOBOX 11u         /* opt-in ComboBox change reason */
#define CUI_BRIDGE_PAYLOAD_MENU_COMMAND 12u     /* opt-in Menu or DropdownButton item activation */
#define CUI_BRIDGE_PAYLOAD_DATE 13u             /* opt-in Calendar or DatePicker change */
#define CUI_BRIDGE_PAYLOAD_TIME 14u             /* opt-in default TimeField change */
#define CUI_BRIDGE_PAYLOAD_COLOR_RGBA 15u       /* opt-in ColorPicker change */
#define CUI_BRIDGE_PAYLOAD_COMMAND 16u          /* opt-in Command change or Item activation */
#define CUI_BRIDGE_PAYLOAD_TREE 17u             /* opt-in Tree selection or expansion change */
#define CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION 18u  /* opt-in Tree Item invocation */
#define CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT 19u     /* opt-in Input or InputGroup submission */
#define CUI_BRIDGE_PAYLOAD_DISCLOSURE 20u       /* opt-in applied Accordion or Collapsible change */
#define CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION 21u /* opt-in ordered DataTable operation */
#define CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY 22u    /* opt-in width or display index change */
/* Collection poll only. The original V1 value capability mask omits this bit. */
#define CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET 23u
#define CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 (1u << CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET)
#define CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER 24u
#define CUI_BRIDGE_PAYLOAD_DATA_TABLE_CELL_BUTTON 25u
#define CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP 26u
#define CUI_BRIDGE_PAYLOAD_DATE_RANGE 27u
#define CUI_BRIDGE_PAYLOAD_DATE_TIME 28u
#define CUI_BRIDGE_PAYLOAD_COLOR_PICKER_POPUP 29u
#define CUI_BRIDGE_PAYLOAD_TABS_REORDER 30u
#define CUI_BRIDGE_PAYLOAD_POPOVER_DISMISS 31u
#define CUI_BRIDGE_PAYLOAD_DIALOG_DISMISS 32u
#define CUI_BRIDGE_PAYLOAD_NOTIFICATION_ACTIVATION 33u
#define CUI_BRIDGE_PAYLOAD_NOTIFICATION_CLOSE 34u
#define CUI_BRIDGE_PAYLOAD_PASSWORD_CHANGE 35u /* redacted Input or InputGroup change */
#define CUI_BRIDGE_PAYLOAD_SHEET_DISMISS 36u
#define CUI_BRIDGE_PAYLOAD_DOCK_CLOSE_REQUEST 37u
#define CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL 38u
#define CUI_BRIDGE_PAYLOAD_TREE_CONTEXT 39u
#define CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP 40u
#define CUI_BRIDGE_PAYLOAD_COMMAND_CANCEL 41u
#define CUI_BRIDGE_PAYLOAD_TREE_DROP 42u
#define CUI_BRIDGE_PAYLOAD_TREE_TRANSFER 43u
#define CUI_BRIDGE_PAYLOAD_COMMAND_ACTION 44u
#define CUI_BRIDGE_PAYLOAD_CHART_ACTIVATION 45u
#define CUI_BRIDGE_PAYLOAD_PLOT_ACTIVATION 46u
#define CUI_BRIDGE_PAYLOAD_PLOT_SERIES_ACTIVATION 47u
#define CUI_BRIDGE_PAYLOAD_CHART_SERIES_ACTIVATION 48u
#define CUI_BRIDGE_PAYLOAD_CLIPBOARD 49u
#define CUI_BRIDGE_PAYLOAD_QUESTIONNAIRE 50u
#define CUI_BRIDGE_COLLECTION_QUESTIONNAIRE_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_QUESTIONNAIRE)
#define CUI_BRIDGE_COLLECTION_CLIPBOARD_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_CLIPBOARD)
#define CUI_BRIDGE_COLLECTION_CHART_SERIES_ACTIVATION_V2                                           \
    (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_CHART_SERIES_ACTIVATION)
#define CUI_BRIDGE_COLLECTION_PLOT_SERIES_ACTIVATION_V2                                            \
    (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_PLOT_SERIES_ACTIVATION)
#define CUI_BRIDGE_COLLECTION_PLOT_ACTIVATION_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_PLOT_ACTIVATION)
#define CUI_BRIDGE_COLLECTION_CHART_ACTIVATION_V2                                                  \
    (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_CHART_ACTIVATION)
#define CUI_BRIDGE_COLLECTION_COMMAND_ACTION_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_COMMAND_ACTION)
#define CUI_BRIDGE_COLLECTION_TREE_TRANSFER_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_TREE_TRANSFER)
#define CUI_BRIDGE_COLLECTION_TREE_DROP_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_TREE_DROP)
#define CUI_BRIDGE_COLLECTION_COMMAND_CANCEL_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_COMMAND_CANCEL)
#define CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_TREE_MEMBERSHIP)
#define CUI_BRIDGE_COLLECTION_TREE_CONTEXT_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_TREE_CONTEXT)
#define CUI_BRIDGE_COLLECTION_MESSAGE_SCROLL_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_MESSAGE_SCROLL)
#define CUI_BRIDGE_COLLECTION_DOCK_CLOSE_REQUEST_V2                                                \
    (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_DOCK_CLOSE_REQUEST)
#define CUI_BRIDGE_COLLECTION_SHEET_DISMISS_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_SHEET_DISMISS)
#define CUI_BRIDGE_COLLECTION_PASSWORD_CHANGE_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_PASSWORD_CHANGE)
#define CUI_BRIDGE_COLLECTION_NOTIFICATION_ACTIVATION_V2                                           \
    (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_NOTIFICATION_ACTIVATION)
#define CUI_BRIDGE_COLLECTION_NOTIFICATION_CLOSE_V2                                                \
    (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_NOTIFICATION_CLOSE)
#define CUI_BRIDGE_COLLECTION_DIALOG_DISMISS_V2 (UINT64_C(1) << CUI_BRIDGE_PAYLOAD_DIALOG_DISMISS)
#define CUI_BRIDGE_NOTIFY_HAS_FRAME 1u
#define CUI_BRIDGE_TABLE_SELECTION 1u
#define CUI_BRIDGE_TABLE_SORT 2u
typedef struct {
    uint32_t reason, row, column, sort_column, sort_direction;
} cui_bridge_table_notification_v1;
enum {
    CUI_BRIDGE_ATTACHMENT_OPEN_V1 = 1u << 0,
    CUI_BRIDGE_ATTACHMENT_REMOVE_V1 = 1u << 1,
    CUI_BRIDGE_ATTACHMENT_RETRY_V1 = 1u << 2
};
enum {
    CUI_BRIDGE_ATTACHMENT_ACTION_PART_UNKNOWN_V1 = 0,
    CUI_BRIDGE_ATTACHMENT_ACTION_PART_CARD_V1,
    CUI_BRIDGE_ATTACHMENT_ACTION_PART_REMOVE_V1,
    CUI_BRIDGE_ATTACHMENT_ACTION_PART_MEDIA_RETRY_V1,
    CUI_BRIDGE_ATTACHMENT_ACTION_PART_DESCRIPTION_RETRY_V1
};
enum {
    CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1 = 0,
    CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 = 2,
    CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1 = 3,
    CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 = 4,
    CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 = 1u << 1,
    CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 = 1u << 2
};
/* Action is one mask bit. Part is UNKNOWN if the originating control is
 * ambiguous or unavailable. Source and event_index require their flags.
 * The index is local to the frame sequence of the enclosing notification. */
typedef struct {
    uint32_t action, part, source, flags, event_index;
} cui_bridge_attachment_action_v1;
/* Snapshot captured on a named composed Dialog/AlertDialog Footer Button's
 * existing Click. The enclosing node is the Button; dialog is its historical
 * owner handle. Role is CONFIRM/CANCEL/CLOSE from cui_bridge_dialog_action_v1.
 * CUI_BRIDGE_ACTIVATION_HAS_* qualify source and the frame-local event_index.
 * This activation does not indicate a completed close or its cause. */
typedef struct {
    cui_bridge_node dialog;
    uint32_t role;
    uint16_t source, flags;
    uint32_t event_index;
} cui_bridge_dialog_action_notice_v1;
enum {
    CUI_BRIDGE_DIALOG_CLOSE_CONFIRM_V1 = 1,
    CUI_BRIDGE_DIALOG_CLOSE_CANCEL_V1,
    CUI_BRIDGE_DIALOG_CLOSE_ICON_V1,
    CUI_BRIDGE_DIALOG_CLOSE_ESCAPE_V1,
    CUI_BRIDGE_DIALOG_CLOSE_OUTSIDE_PRESS_V1,
    CUI_BRIDGE_DIALOG_CLOSE_REQUEST_V1,
    CUI_BRIDGE_DIALOG_CLOSE_FOOTER_V1 /* Named Close action, dismissal proposals only. */
};
/* Existing completed CLOSE with an observed built-in cause. The enclosing
 * node is the Dialog or AlertDialog. Result is a cui_bridge_surface_result.
 * CUI_BRIDGE_ACTIVATION_HAS_* qualify source and the frame-local event_index.
 * Requests to close and ambiguous aggregate activations carry neither flag. */
typedef struct {
    uint32_t result, cause, source, flags, event_index;
} cui_bridge_dialog_close_notice_v1;
enum {
    CUI_BRIDGE_SHEET_DISMISS_CLOSE_V1 = 1,
    CUI_BRIDGE_SHEET_DISMISS_ESCAPE_V1,
    CUI_BRIDGE_SHEET_DISMISS_OUTSIDE_PRESS_V1
};
/* Admitted built-in Sheet dismissal before mutation. Uses the same result,
 * cause, source, flags and index fields with the Sheet-specific causes above. */
typedef cui_bridge_dialog_close_notice_v1 cui_bridge_sheet_dismiss_notice_v1;
enum {
    CUI_BRIDGE_DOCK_CLOSE_ICON_V1 = 1,
    CUI_BRIDGE_DOCK_CLOSE_SHORTCUT_V1,
    CUI_BRIDGE_DOCK_CLOSE_MENU_V1
};
/* REQUEST on the Dock. The historical panel handle may be stale at poll.
 * Source and frame-local index require CUI_BRIDGE_ACTIVATION_HAS_* flags.
 * Modifiers use CUI_BRIDGE_MOD_*. Pointer type is present for a recorded
 * pointer release. The app may remove a still-live panel between steps. */
typedef struct {
    cui_bridge_node panel;
    uint32_t event_index;
    uint16_t modifiers;
    uint8_t cause, source, flags, pointer_type;
    uint16_t reserved;
} cui_bridge_dock_close_notice_v1;
enum { CUI_BRIDGE_NOTIFICATION_ACTIVATE_CARD_V1 = 1, CUI_BRIDGE_NOTIFICATION_ACTIVATE_CLOSE_V1 };
/* Copied ACTIVATE on the Notification itself. Count covers accepted inputs
 * for this control in the frame. Test CUI_BRIDGE_ACTIVATION_HAS_* for optional
 * source and index. A batch with several inputs has no single source/index. */
typedef struct {
    uint32_t control, activation_count, source, flags, event_index;
} cui_bridge_notification_activation_notice_v1;
enum { CUI_BRIDGE_NOTIFICATION_CLOSE_EXPLICIT_V1 = 1, CUI_BRIDGE_NOTIFICATION_CLOSE_TIMEOUT_V1 };
/* Completed exit. Explicit includes built-in dismissal and an owner close.
 * The evidence in the envelope belongs to completion. No input is implied. */
typedef struct {
    uint32_t cause;
} cui_bridge_notification_close_notice_v1;
enum { CUI_BRIDGE_COMBOBOX_QUERY_V1 = 1, CUI_BRIDGE_COMBOBOX_SELECTION_V1 = 2 };
/* Existing ComboBox CHANGE with an aggregate query or selection reason. The
 * separate text buffer contains the query for either reason. Selected matches
 * legacy.selected. If both occur in one step, Query precedes Selection and
 * carries the selection captured before the bridge applied the new Item.
 * Handles are historical. {0,0} is possible for Query without a selection. */
typedef struct {
    uint32_t reason;
    cui_bridge_node selected;
} cui_bridge_combobox_notice_v1;
/* The final accepted Item of a retained Menu or DropdownButton command step.
 * Command matches legacy.selected. Source and event_index require the
 * CUI_BRIDGE_ACTIVATION_HAS_* flags. The index belongs to the enclosing frame.
 * The copied handle survives removal of the Item. */
typedef struct {
    cui_bridge_node command;
    uint32_t source, flags, event_index;
} cui_bridge_menu_command_notice_v1;
enum {
    CUI_BRIDGE_COMMAND_QUERY_V1 = 1,
    CUI_BRIDGE_COMMAND_SELECTION_V1,
    CUI_BRIDGE_COMMAND_ACTIVATE_V1
};
#define CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1 1u
/* QUERY and SELECTION are Command CHANGE records. related and the separate
 * text buffer contain the selected Item (possibly empty for QUERY) and the
 * query at enqueue. ACTIVATE is an Item CLICK with the historical Command as
 * related, and empty text. Source and event_index require the existing
 * CUI_BRIDGE_ACTIVATION_HAS_* flags. An index belongs to the enclosing frame.
 * PROGRAMMATIC has no index. The enclosing frame is the enqueue frame. A
 * query that clears selection can still carry the prior Item in legacy.selected. */
typedef struct {
    cui_bridge_node related;
    uint32_t reason;
    uint16_t source, flags;
    uint32_t event_index;
} cui_bridge_command_notice_v1;
/* Item ACTIVATE with an app action ID copied when queued. related is the
 * historical palette. The source and frame-local index use the existing
 * CUI_BRIDGE_ACTIVATION_HAS_* flags.
 * Older polls keep their ordinary Command ACTIVATE or untyped Click view. */
typedef struct {
    uint64_t action;
    cui_bridge_node related;
    uint16_t event_index;
    uint8_t source, flags;
} cui_bridge_command_action_notice_v1;
/* An empty-query Escape requesting cancellation from the Command owner.
 * The enclosing node is the palette. The text buffer is empty. The usual
 * CUI_BRIDGE_ACTIVATION_HAS_* flags qualify source and the frame-local index. */
typedef struct {
    uint32_t event_index;
    uint16_t source, flags;
} cui_bridge_command_cancel_notice_v1;
enum { CUI_BRIDGE_TREE_SELECTION_V1 = 1, CUI_BRIDGE_TREE_EXPANSION_V1 };
/* Both reasons are applied, net CHANGE records. For SELECTION the enclosing
 * node is the Tree, legacy.selected is the new Item, and related is the prior
 * Item or {0,0}. For EXPANSION the enclosing node is the branch Item, related
 * is its Tree, and legacy.checked is the final expanded flag (exactly 0 or 1).
 * Handles are historical. Source/index require CUI_BRIDGE_ACTIVATION_HAS_*.
 * They identify the last observed transition to the final value. An index can
 * be present without a source, for example when typeahead receives text. */
typedef struct {
    cui_bridge_node related;
    uint32_t reason;
    uint16_t source, flags;
    uint32_t event_index;
} cui_bridge_tree_notice_v1;
/* An invoked Item is the enclosing node. This is the historical owner Tree
 * and optional input evidence. Test CUI_BRIDGE_ACTIVATION_HAS_* before
 * reading source or event_index. The index belongs to the enclosing frame. */
typedef struct {
    cui_bridge_node tree;
    uint32_t source, flags, event_index;
} cui_bridge_tree_activation_notice_v1;
enum {
    CUI_BRIDGE_TREE_CONTEXT_HAS_ANCHOR_V1 = 1u << 4,
    CUI_BRIDGE_TREE_CONTEXT_HAS_INDEX_V1 = 1u << 5,
    CUI_BRIDGE_TREE_CONTEXT_POINTER_V1 = 1u << 6
};
/* A Tree context REQUEST. The enclosing node is the Item; tree identifies
 * its owner. flags includes the low four CUI_BRIDGE_MOD_* bits. The POINTER
 * flag selects input.pointer_type (CUI_BRIDGE_ACTIVATION_POINTER_*), otherwise
 * input.key is CUI_BRIDGE_KEY_*. HAS_ANCHOR qualifies the logical pointer
 * position or the lower left corner of the last laid-out row. HAS_INDEX
 * qualifies the input index in the enclosing frame. */
typedef struct {
    cui_bridge_node tree;
    float anchor_x, anchor_y;
    uint16_t event_index;
    uint8_t flags;
    union {
        uint8_t key, pointer_type;
    } input;
} cui_bridge_tree_context_notice_v1;
/* Exact membership CHANGE on the Tree. The Item handle is historical.
 * previous and selected are 0 or 1. Source and event_index are qualified
 * by CUI_BRIDGE_ACTIVATION_HAS_* and tied to the enclosing frame. */
typedef struct {
    cui_bridge_node item;
    uint32_t event_index;
    uint16_t source, flags;
    uint8_t previous, selected;
} cui_bridge_tree_membership_notice_v1;
/* Item REQUEST. The enclosing node is the dragged Item. Tree and anchor
 * handles are historical. The release index belongs to the enclosing frame
 * (UINT16_MAX when unavailable). pointer_type uses the ACTIVATION_POINTER
 * constants; placement is one CUI_BRIDGE_TREE_MOVE_*_V1 value. */
typedef struct {
    cui_bridge_node tree, anchor;
    uint16_t event_index;
    uint8_t pointer_type, placement;
} cui_bridge_tree_drop_notice_v1;
/* Item REQUEST. node is the dragged Item. destination and anchor are
 * copied handles at dispatch. A root drop uses the Tree for both.
 * Release index and pointer evidence use the same vocabulary as TREE_DROP. */
typedef struct {
    cui_bridge_node destination, anchor;
    uint16_t event_index;
    uint8_t pointer_type, placement;
} cui_bridge_tree_transfer_notice_v1;
#define CUI_BRIDGE_INPUT_SUBMIT_HAS_TEXT_V1 (1u << 3)
/* An Input or InputGroup SUBMIT. Source and event_index use the
 * CUI_BRIDGE_ACTIVATION_HAS_* flags. Modifiers are the CUI_BRIDGE_MOD_*
 * bits of the indexed Enter key. HAS_TEXT distinguishes an available
 * empty value from redacted text. The UTF-8 snapshot is copied separately. */
typedef struct {
    uint32_t source, flags, event_index, modifiers;
} cui_bridge_input_submit_notice_v1;
/* Existing aggregate CHANGE on an Accordion Item or Collapsible. Owner is
 * the historical Accordion handle or the Collapsible itself. Previous and
 * expanded are bools encoded as 0 or 1 for the start and end of submission.
 * Collapsible may report equal values after a batch of toggles. Expanded
 * matches legacy.checked. CUI_BRIDGE_ACTIVATION_HAS_* qualify the source and
 * frame-local event index of the last observed write to this item's value. */
typedef struct {
    cui_bridge_node owner;
    uint32_t event_index;
    uint16_t source, flags;
    uint16_t previous, expanded;
} cui_bridge_disclosure_notice_v1;
enum {
    CUI_BRIDGE_DATA_TABLE_SELECTION_V1 = 1,
    CUI_BRIDGE_DATA_TABLE_SORT_V1,
    CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1,
    CUI_BRIDGE_DATA_TABLE_CONTEXT_V1
};
enum { CUI_BRIDGE_DATA_TABLE_CELL_V1 = 1, CUI_BRIDGE_DATA_TABLE_COLUMN_HEADER_V1 };
/* A copied operation on the enclosing DataTable. Selection and sort are
 * applied CHANGE; cell invocation is ACTIVATE; context is REQUEST. Row fields
 * are stable keys, with zero for no row. Columns are one-based and zero means
 * none. Mode/direction use the DataTable selection and sort ordinals. Source
 * and event_index require CUI_BRIDGE_ACTIVATION_HAS_* flags. Reserved fields
 * are zero. The record carries no text and has no legacy counterpart. */
typedef struct {
    uint32_t event_index;
    uint8_t reason, source, flags, reserved;
    union {
        struct {
            uint32_t previous_row, row;
            uint8_t previous_column, column, mode, reserved;
        } selection;
        struct {
            uint8_t previous_column, column, previous_direction, direction;
        } sort;
        struct {
            uint32_t row;
            uint8_t column, area;
            uint16_t reserved;
        } target; /* ACTIVATE and CONTEXT */
    } value;
} cui_bridge_data_table_interaction_v1;
enum { CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1 = 1, CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1 };
/* Applied CHANGE with no text or legacy counterpart. Column is a one-based
 * source key; move indices are zero-based in display order at the operation.
 * Source and event_index require their CUI_BRIDGE_ACTIVATION_HAS_* flags. */
typedef struct {
    uint32_t event_index;
    uint8_t reason, source, flags, column;
    union {
        struct {
            float previous_width, width;
        } resize;
        struct {
            uint32_t previous_index, index;
        } move;
    } value;
} cui_bridge_data_table_geometry_v1;
enum {
    CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1 = 1,
    CUI_BRIDGE_DATA_TABLE_ROW_HEADER_CONTEXT_V1
};
/* ACTIVATE or context REQUEST for a stable key. No text or legacy event is
 * delivered. Source and event_index require their CUI_BRIDGE_ACTIVATION_HAS_*
 * flags. Activation does not imply any change to selection or its mode. */
typedef struct {
    uint32_t event_index, row;
    uint8_t reason, source, flags, reserved;
} cui_bridge_data_table_row_header_notice_v1;
enum {
    CUI_BRIDGE_ACTIVATION_POINTER_UNKNOWN_V1 = 0,
    CUI_BRIDGE_ACTIVATION_POINTER_MOUSE_V1,
    CUI_BRIDGE_ACTIVATION_POINTER_TOUCH_V1,
    CUI_BRIDGE_ACTIVATION_POINTER_PEN_V1
};
/* ACTIVATE for a live Button at a keyed DataTable address. The notification
 * node identifies the Button. The column key is one-based in source order.
 * Source and index require their CUI_BRIDGE_ACTIVATION_HAS_* flags. The
 * pointer type is nonzero only when a pointer release supplied evidence. */
typedef struct {
    cui_bridge_node table;
    uint32_t row, event_index;
    uint8_t column, source, flags, pointer_type;
} cui_bridge_data_table_cell_button_notice_v1;
/* Applied set CHANGE. Column keys are one-based. The set spans are copied
 * separately by the collection poll. The primary pair may be outside either
 * set after a toggle. Mode is 0 row, 1 column, or 2 cell. */
typedef struct {
    uint32_t event_index, previous_row, row;
    uint8_t previous_column, column, mode, source, flags, reserved[3];
} cui_bridge_data_table_set_notice_v1;
enum {
    CUI_BRIDGE_DATE_PICKER_POPUP_TRIGGER_V1 = 1,
    CUI_BRIDGE_DATE_PICKER_POPUP_ESCAPE_V1,
    CUI_BRIDGE_DATE_PICKER_POPUP_OUTSIDE_PRESS_V1,
    CUI_BRIDGE_DATE_PICKER_POPUP_SELECTION_V1,
    CUI_BRIDGE_DATE_PICKER_POPUP_DISABLED_V1,
    CUI_BRIDGE_DATE_PICKER_POPUP_INVALID_VIEWPORT_V1,
    CUI_BRIDGE_DATE_PICKER_POPUP_PRESET_V1,
    CUI_BRIDGE_DATE_PICKER_POPUP_CLEAR_V1
};
/* A net edge of a retained DatePicker or DateTime popup. open is 0 or 1. Source and
 * frame-local index require their CUI_BRIDGE_ACTIVATION_HAS_* flags. */
typedef struct {
    uint32_t open, reason, source, flags, event_index;
} cui_bridge_date_picker_popup_notice_v1;
enum {
    CUI_BRIDGE_COLOR_PICKER_POPUP_TRIGGER_V1 = 1,
    CUI_BRIDGE_COLOR_PICKER_POPUP_ESCAPE_V1,
    CUI_BRIDGE_COLOR_PICKER_POPUP_OUTSIDE_V1,
    CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1,
    CUI_BRIDGE_COLOR_PICKER_POPUP_HEX_V1
};
/* Source and frame-local index require their CUI_BRIDGE_ACTIVATION_HAS_* flags.
 * LIFECYCLE sets open. COMMIT carries packed RGBA before and after, with a
 * zero-based swatch_index only for SWATCH. Other inapplicable fields are zero. */
typedef struct {
    uint32_t event_index, previous_rgba, rgba, swatch_index;
    uint8_t reason, open, source, flags;
} cui_bridge_color_picker_popup_notice_v1;
/* A requested move within the Tabs node, with historical Item handles.
 * An all-zero before handle means append. HAS_SOURCE and HAS_INDEX qualify
 * the input source and the routed keydown or pointer release index. */
typedef struct {
    cui_bridge_node moved, before;
    uint16_t event_index;
    uint8_t source, flags;
} cui_bridge_tabs_reorder_notice_v1;
enum {
    CUI_BRIDGE_POPOVER_DISMISS_CLOSE_BUTTON_V1 = 1,
    CUI_BRIDGE_POPOVER_DISMISS_ESCAPE_V1,
    CUI_BRIDGE_POPOVER_DISMISS_OUTSIDE_PRESS_V1,
    CUI_BRIDGE_POPOVER_DISMISS_SECONDARY_TRIGGER_V1
};
/* REQUEST from an open Popover. result is the proposed cui_bridge_surface_result.
 * The owner may keep the Popover open or use set_open(0) for an ordinary CLOSE.
 * HAS_SOURCE and HAS_INDEX qualify source and the frame-local event_index.
 * x, y are logical coordinates for pointer source. modifiers uses CUI_BRIDGE_MOD_*
 * for pointer or keyboard. Fields for other sources are zero. */
typedef struct {
    uint32_t event_index, modifiers;
    float x, y;
    uint8_t cause, result, source, flags;
} cui_bridge_popover_dismiss_notice_v1;
enum {
    CUI_BRIDGE_MESSAGE_SCROLL_OFFSET_CHANGED_V1 = 1u << 0,
    CUI_BRIDGE_MESSAGE_SCROLL_FOLLOWING_CHANGED_V1 = 1u << 1
};
/* Applied CHANGE from one retained MessageScroller submission. Both policies
 * are 0 or 1. The flags distinguish offset from following-policy changes.
 * The aggregate has a frame but no input source or index. Reserved is zero. */
typedef struct {
    double previous_offset, offset;
    uint8_t previous_following, following, flags, reserved;
} cui_bridge_message_scroll_notice_v1;
/* Owning Chart ACTIVATE. Text contains the copied datum label. The hit value
 * is the primary value, candle close, or Sankey node throughput. Kind uses
 * CUI_BRIDGE_CHART_*_V1. Event index identifies the admitted input. Pointer
 * type is UNKNOWN for keyboard and accessibility activation.
 * Datum index belongs to the dataset at capture, not a later replacement. */
typedef struct {
    double value;
    uint32_t datum_index, event_index;
    uint8_t chart_kind, source, flags, pointer_type;
} cui_bridge_chart_activation_notice_v1;
/* Owning Chart point ACTIVATE. Text contains the copied datum label.
 * series_index is the original model slot (0 is primary), including any
 * hidden slots. Datum, series and raw value are captured before polling.
 * CUI_BRIDGE_ACTIVATION_HAS_* qualify source and the frame-local event index.
 * Pointer type is UNKNOWN for keyboard and accessibility. Reserved is zero. */
typedef struct {
    double value;
    uint32_t datum_index, event_index;
    uint8_t chart_kind, series_index, source, pointer_type, flags, reserved[3];
} cui_bridge_chart_series_activation_notice_v1;
/* Owning Plot point ACTIVATE. Coordinates are the captured data values.
 * Point index belongs to the point array in the last presented Plot.
 * CUI_BRIDGE_ACTIVATION_HAS_* qualify source and the frame-local event index.
 * Pointer type uses CUI_BRIDGE_ACTIVATION_POINTER_* and stays UNKNOWN for
 * keyboard and accessibility Activate. Reserved is zero. */
typedef struct {
    double x, y;
    uint16_t point_index, event_index;
    uint8_t source, pointer_type, flags, reserved;
} cui_bridge_plot_activation_notice_v1;
/* Owning Plot ACTIVATE for keyed series. Keys and source coordinates are
 * copied at capture. CUI_BRIDGE_ACTIVATION_HAS_* qualify source and event_index.
 * Pointer type is UNKNOWN for keyboard and accessibility. */
typedef struct {
    double x, y;
    uint16_t point_key, event_index;
    uint8_t series_key, source, pointer_type, flags;
} cui_bridge_plot_series_activation_notice_v1;
/* Gregorian year 1..9999. A zero record denotes an absent endpoint. */
typedef struct {
    uint16_t year;
    uint8_t month, day;
} cui_bridge_date_endpoint_v1;
typedef struct {
    cui_bridge_date_endpoint_v1 start, end;
} cui_bridge_date_range_notice_v1;
enum {
    CUI_BRIDGE_CLIPBOARD_COPIED_V1 = 2,
    CUI_BRIDGE_CLIPBOARD_DENIED_V1 = 3,
    CUI_BRIDGE_CLIPBOARD_UNAVAILABLE_V1 = 4,
    CUI_BRIDGE_CLIPBOARD_INVALID_VALUE_V1 = 5
};
/* A successful write emits COMMIT. Failure emits LIFECYCLE. Bytes counts the
 * UTF-8 supplied to the writer and is zero when no payload reached it. The
 * record carries no clipboard contents. Source and index require their
 * CUI_BRIDGE_ACTIVATION_HAS_* flags. */
typedef struct {
    uint32_t status, bytes, source, flags, event_index;
} cui_bridge_clipboard_notice_v1;
enum {
    CUI_BRIDGE_QUESTIONNAIRE_CURRENT_CHANGED_V1 = 0,
    CUI_BRIDGE_QUESTIONNAIRE_ANSWER_CHANGED_V1 = 1,
    CUI_BRIDGE_QUESTIONNAIRE_COMPLETED_V1 = 2,
    CUI_BRIDGE_QUESTIONNAIRE_SUBMIT_V1 = 3
};
/* Historical handles include their generation. related_question is the
 * previous question for CURRENT_CHANGED, the answered question for
 * ANSWER_CHANGED, and zero otherwise. Bit 0 represents the first defined
 * choice. selected_choices describes the new current question for
 * CURRENT_CHANGED and related_question for ANSWER_CHANGED. It is zero for
 * COMPLETED and SUBMIT. complete is exactly 0 or 1. Only the frame sequence
 * is available as input evidence. The text buffer still holds legacy JSON. */
typedef struct {
    cui_bridge_node current, related_question;
    uint16_t selected_choices;
    uint8_t reason, complete;
} cui_bridge_questionnaire_notice_v1;
typedef union {
    uint32_t boolean_value;   /* exactly0 or1 */
    double scalar_value;      /* opt-in scalar notification view */
    cui_bridge_node selected; /* opt-in full slot/generation snapshot */
    cui_bridge_table_notification_v1 table;
    uint32_t surface_result;
    cui_bridge_attachment_action_v1 attachment_action;
    cui_bridge_dialog_action_notice_v1 dialog_action;
    cui_bridge_dialog_close_notice_v1 dialog_close;
    cui_bridge_dialog_close_notice_v1 dialog_dismiss; /* Proposed result, wide poll only. */
    cui_bridge_sheet_dismiss_notice_v1 sheet_dismiss;
    cui_bridge_dock_close_notice_v1 dock_close_request;
    cui_bridge_notification_activation_notice_v1 notification_activation;
    cui_bridge_notification_close_notice_v1 notification_close;
    cui_bridge_combobox_notice_v1 combobox;
    cui_bridge_menu_command_notice_v1 menu_command;
    cui_bridge_date date; /* Gregorian year, month and day */
    cui_bridge_time time; /* Hour 0..23, minute and second 0..59 */
    uint32_t color_rgba;  /* RRGGBBAA, red in the high byte */
    cui_bridge_command_notice_v1 command;
    cui_bridge_command_action_notice_v1 command_action;
    cui_bridge_command_cancel_notice_v1 command_cancel;
    cui_bridge_tree_notice_v1 tree;
    cui_bridge_tree_activation_notice_v1 tree_activation;
    cui_bridge_tree_context_notice_v1 tree_context;
    cui_bridge_tree_membership_notice_v1 tree_membership;
    cui_bridge_tree_drop_notice_v1 tree_drop;
    cui_bridge_tree_transfer_notice_v1 tree_transfer;
    cui_bridge_input_submit_notice_v1 input_submit;
    cui_bridge_disclosure_notice_v1 disclosure;
    cui_bridge_data_table_interaction_v1 data_table_interaction;
    cui_bridge_data_table_geometry_v1 data_table_geometry;
    cui_bridge_data_table_set_notice_v1 data_table_set;
    cui_bridge_data_table_row_header_notice_v1 data_table_row_header;
    cui_bridge_data_table_cell_button_notice_v1 data_table_cell_button;
    cui_bridge_date_picker_popup_notice_v1 date_picker_popup;
    cui_bridge_date_range_notice_v1 date_range;
    cui_bridge_date_time_v1 date_time;
    cui_bridge_color_picker_popup_notice_v1 color_picker_popup;
    cui_bridge_tabs_reorder_notice_v1 tabs_reorder;
    cui_bridge_popover_dismiss_notice_v1 popover_dismiss;
    cui_bridge_message_scroll_notice_v1 message_scroll;
    cui_bridge_chart_activation_notice_v1 chart_activation;
    cui_bridge_chart_series_activation_notice_v1 chart_series_activation;
    cui_bridge_clipboard_notice_v1 clipboard;
    cui_bridge_questionnaire_notice_v1 questionnaire;
    cui_bridge_plot_activation_notice_v1 plot_activation;
    cui_bridge_plot_series_activation_notice_v1 plot_series_activation;
} cui_bridge_notification_value_v1;
typedef struct {
    uint32_t struct_size, schema_version;
    uint32_t kind, payload_kind, flags, node_kind;
    cui_bridge_node node;
    uint64_t frame_sequence;
    uint32_t text_length; /* excluding NUL; text copied separately */
    cui_bridge_notification_value_v1 payload;
    cui_bridge_event_ex legacy; /* complete extended-queue snapshot */
} cui_bridge_notification_v1;
CUI_BRIDGE_API uint32_t cui_bridge_notification_v1_size(void);
/* Bit0 advertises V1. Optional symbol lookup supports older libraries. */
CUI_BRIDGE_API uint32_t cui_bridge_notification_versions(void);
/* Drains the SAME queue as old polling, never broadcasts or dispatches callbacks.
 * Exact struct_size required. CAPACITY changes only required_capacity; a live
 * event stays queued, but preceding stale origins or unrequested new records
 * may already have been freed.
 * Other failures/EMPTY preserve all outputs. Success copies complete text plus
 * NUL, then consumes once. Payloads are notifications of existing behavior, never
 * requests. No source/index/evidence is invented; flags mark frame presence only.
 * Initial typed allowlist: CLICK, Checkbox/Switch/Toggle, DataTable, CLOSE.
 * Every other producer is LEGACY. No allocation, truncation or JSON parsing on
 * poll; caller provides readable/writable declared storage extents. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_poll_notification_v1(cui_bridge_app *,
                                                                 uint32_t struct_size,
                                                                 cui_bridge_notification_v1 *out,
                                                                 char *text, uint32_t capacity,
                                                                 uint32_t *required_capacity);
/* Opt-in categories for the SAME queue and unchanged V1 layout. Old V1 polling
 * retains each category's original NONE, LEGACY or SURFACE projection. */
#define CUI_BRIDGE_VALUE_SCALAR_V1 (1u << CUI_BRIDGE_PAYLOAD_SCALAR)
#define CUI_BRIDGE_VALUE_TEXT_V1 (1u << CUI_BRIDGE_PAYLOAD_TEXT)
#define CUI_BRIDGE_VALUE_SELECTION_V1 (1u << CUI_BRIDGE_PAYLOAD_SELECTION)
#define CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 (1u << CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION)
#define CUI_BRIDGE_VALUE_DIALOG_ACTION_V1 (1u << CUI_BRIDGE_PAYLOAD_DIALOG_ACTION)
#define CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1 (1u << CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE)
#define CUI_BRIDGE_VALUE_COMBOBOX_V1 (1u << CUI_BRIDGE_PAYLOAD_COMBOBOX)
#define CUI_BRIDGE_VALUE_MENU_COMMAND_V1 (1u << CUI_BRIDGE_PAYLOAD_MENU_COMMAND)
#define CUI_BRIDGE_VALUE_DATE_V1 (1u << CUI_BRIDGE_PAYLOAD_DATE)
#define CUI_BRIDGE_VALUE_TIME_V1 (1u << CUI_BRIDGE_PAYLOAD_TIME)
#define CUI_BRIDGE_VALUE_COLOR_RGBA_V1 (1u << CUI_BRIDGE_PAYLOAD_COLOR_RGBA)
#define CUI_BRIDGE_VALUE_COMMAND_V1 (1u << CUI_BRIDGE_PAYLOAD_COMMAND)
#define CUI_BRIDGE_VALUE_TREE_V1 (1u << CUI_BRIDGE_PAYLOAD_TREE)
#define CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1 (1u << CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION)
#define CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 (1u << CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT)
#define CUI_BRIDGE_VALUE_DISCLOSURE_V1 (1u << CUI_BRIDGE_PAYLOAD_DISCLOSURE)
#define CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 (1u << CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION)
#define CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 (1u << CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY)
#define CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1 (1u << CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER)
#define CUI_BRIDGE_VALUE_DATA_TABLE_CELL_BUTTON_V1 (1u << CUI_BRIDGE_PAYLOAD_DATA_TABLE_CELL_BUTTON)
#define CUI_BRIDGE_VALUE_DATE_PICKER_POPUP_V1 (1u << CUI_BRIDGE_PAYLOAD_DATE_PICKER_POPUP)
#define CUI_BRIDGE_VALUE_DATE_RANGE_V1 (1u << CUI_BRIDGE_PAYLOAD_DATE_RANGE)
#define CUI_BRIDGE_VALUE_DATE_TIME_V1 (1u << CUI_BRIDGE_PAYLOAD_DATE_TIME)
#define CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1 (1u << CUI_BRIDGE_PAYLOAD_COLOR_PICKER_POPUP)
#define CUI_BRIDGE_VALUE_TABS_REORDER_V1 (1u << CUI_BRIDGE_PAYLOAD_TABS_REORDER)
#define CUI_BRIDGE_VALUE_POPOVER_DISMISS_V1 (UINT32_C(1) << CUI_BRIDGE_PAYLOAD_POPOVER_DISMISS)
/* SCALAR: Slider/NumberInput/Rating/Pagination.
 * TEXT: plain Input/Textarea/Editor/InputGroup only, copied separately.
 * SELECTION: RadioGroup/Tabs/Select/List/Stepper only.
 * TABS_REORDER: opt-in Tabs REQUEST carrying moved and before handles. The
 * last eligible move per submission follows any Tabs selection event. The
 * request does not reorder Items or alter selection. Legacy polling and
 * typed polls without this bit skip the record.
 * POPOVER_DISMISS: opt-in typed REQUEST with a copied cause and input evidence.
 * Requests leave the panel open and are skipped by legacy or unnegotiated polls.
 * An explicit owner close uses the existing SURFACE payload and lifecycle.
 * ATTACHMENT_ACTION: opt-in Attachment ACTIVATE. The LEGACY view is a CLICK
 * with the same retained handle, frame and action code in legacy.value.
 * DIALOG_ACTION: named composed Footer Button ACTIVATE. Unrequested events
 * retain payload NONE, with the original Button Click and unchanged fields.
 * DATA_TABLE_CELL_BUTTON: Button ACTIVATE with its stable keyed cell address.
 * Unrequested records retain NONE and the ordinary Button Click.
 * DIALOG_CLOSE: optional built-in or programmatic Dialog/AlertDialog CLOSE
 * with a known cause. Unrequested or unclassified CLOSE retains SURFACE with
 * its original result. No extra event or evidence for an authored Footer.
 * COMBOBOX: query and selection reasons on the existing aggregate CHANGE.
 * Unrequested records retain LEGACY, including text and selected Item.
 * MENU_COMMAND: opt-in ACTIVATE for an Item command from Menu/DropdownButton.
 * Its legacy.type is CHANGE. Without the bit the record remains CHANGE/LEGACY.
 * The primary DropdownButton Click remains ACTIVATE/NONE.
 * DATE/TIME/COLOR_RGBA: copied values from existing Calendar/DatePicker,
 * default TimeField and ColorPicker CHANGE records. Unrequested changes retain
 * LEGACY, including text and scalar fields. Setters do not enqueue. Aggregate
 * records have no per-input source or index. Configured TimeField uses its
 * separately enabled change FIFO and publishes no duplicate here.
 * COMMAND: opt-in reasons and metadata on the existing root changes and
 * Item clicks. Without the bit, changes are LEGACY and activations are NONE.
 * A query setter can trigger a change on the next submission. No cancel record.
 * TREE: opt-in reasons on an existing Tree or Item CHANGE. Tree selection
 * precedes net expansion changes in Item preorder. Unrequested changes are
 * LEGACY. Setters and net-zero changes are silent.
 * TREE_ACTIVATION: a typed ACTIVATE view of an Item Click recorded only when
 * its Tree has enabled row activation. Unrequested Item Clicks have payload
 * NONE and a zeroed union.
 * INPUT_SUBMIT: per-Enter text and keyboard evidence when capture is enabled.
 * Original V1 and masks without this bit consume and skip SUBMIT records.
 * DISCLOSURE: opt-in typed view of existing Accordion Item and Collapsible
 * CHANGE records. Accordion reports net changes in Item order. Collapsible
 * reports one record for any toggles in its submission. Older views keep
 * LEGACY. Style, animation and checked setters alone do not enqueue changes.
 * DATA_TABLE_INTERACTION: individual selection, sort, cell activation and
 * context request records. Views without this bit consume and skip these
 * records. The existing aggregate TABLE records remain independently readable.
 * The field legacy has the same node and frame, and type CHANGE for a Context
 * REQUEST. Its value fields are zero. Use the typed payload for these records.
 * DATA_TABLE_GEOMETRY: applied width and display index changes in input order.
 * Views without this bit consume and skip these records. No legacy CHANGE is
 * added. The field legacy carries the enclosing table, frame and CHANGE type.
 * Capability queries may include additional bits. Request only understood bits. */
CUI_BRIDGE_API uint32_t cui_bridge_notification_value_payloads_v1(void);
/* Unsupported mask bits/invalid size fail before queue cleanup or consumption.
 * Existing categories retain their original projections when unrequested.
 * Capacity/lifetime/output rules match cui_bridge_poll_notification_v1. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_poll_value_notification_v1(
    cui_bridge_app *, uint32_t struct_size, uint32_t enabled_payloads,
    cui_bridge_notification_v1 *out, char *text, uint32_t capacity, uint32_t *required_capacity);

/* Configure a retained Tree between steps on the owner thread. The default is
 * zero. One enables a queued Item Click per accepted row invocation, including
 * an already selected row. Setters, navigation and toggles enqueue no Clicks.
 * The Tree enqueues its net changes first, then Clicks in invocation order.
 * A full queue retains its prefix and Step reports CUI_BRIDGE_CAPACITY.
 * Applied state survives. Disabling capture leaves queued Clicks intact.
 * Errors leave the setting unchanged. The first enable can allocate a
 * workspace bounded by max_events. The app owns it through destruction. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_set_row_activation_v1(cui_bridge_app *,
                                                                       cui_bridge_node tree,
                                                                       uint32_t enabled);
/* Optional retained Tree REQUEST capture on the owner thread between steps.
 * Default off. A secondary press, Menu, or Shift+F10 leaves selection,
 * expansion and focus alone. Poll using COLLECTION_TREE_CONTEXT_V2 after
 * Step. Net changes come first, then Requests and Item Clicks in input order.
 * Legacy and unnegotiated polls skip Requests. Disabling leaves queued
 * Requests intact. Removing their origin Item skips unread records. First
 * enable can allocate a scratch buffer bounded by max_events. Step reports
 * CAPACITY on overflow and retains the queued prefix. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_set_context_requests_v1(cui_bridge_app *,
                                                                         cui_bridge_node tree,
                                                                         uint32_t enabled);
enum {
    CUI_BRIDGE_TREE_DROP_OFF_V1,
    CUI_BRIDGE_TREE_DROP_MOUSE_PEN_V1,
    CUI_BRIDGE_TREE_DROP_MOUSE_PEN_TOUCH_V1
};
/* Optional capture between steps on the owner thread. Default OFF. The touch
 * mode prioritizes row drag over touch panning. Supported with either
 * selection mode; one source Item and its subtree are proposed per release.
 * Poll TREE_DROP_V2, then validate and apply the move explicitly if desired.
 * Changes to this setting leave queued requests readable. Legacy and
 * unnegotiated polls skip them. On overflow Step keeps the FIFO prefix and
 * returns CAPACITY. First enable allocates a per-Tree gesture workspace and
 * app scratch bounded by max_events. Invalid input leaves the mode intact. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_set_drop_requests_v1(cui_bridge_app *,
                                                                      cui_bridge_node tree,
                                                                      uint32_t mode);
/* Opt into transfer requests between enabled Trees in the same app with a
 * shared nonzero group. Enable drop requests first for each Tree. A touch
 * transfer requires touch mode at both ends. Group zero leaves local drops
 * enabled. Changing the group cancels an active drag and keeps queued records.
 * Poll TREE_TRANSFER_V2. Confirmed transfers follow ordinary frame records
 * in release order. Applications can apply them with tree_items_move_v1.
 * Call between steps on the owner thread. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_set_drop_group_v1(cui_bridge_app *,
                                                                   cui_bridge_node tree,
                                                                   uint32_t group);
enum { CUI_BRIDGE_TREE_SINGLE_SELECTION_V1 = 0, CUI_BRIDGE_TREE_MULTIPLE_SELECTION_V1 = 1 };
/* Set mode and selected Items atomically between steps on the owner thread.
 * Single permits zero or one Item. Multiple permits up to 64 distinct live
 * Item handles from the Tree, including disabled and hidden Items. Setting
 * the set and removing an Item are silent. The scalar set/get pair applies
 * to single mode. Multiple mode queues exact membership changes after net
 * expansion and before the matching Item Click, if enabled. Read them with
 * CUI_BRIDGE_COLLECTION_TREE_MEMBERSHIP_V2. Older readers skip those changes.
 * A full FIFO keeps its prefix and Step reports CAPACITY; selection is applied.
 * Get copies live handles in authored order. CAPACITY writes only count.
 * Empty sets permit NULL storage. All inputs and outputs must be disjoint. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_set_selection_v1(cui_bridge_app *,
                                                                  cui_bridge_node tree,
                                                                  uint32_t mode,
                                                                  const cui_bridge_node *selected,
                                                                  uint32_t count);
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_get_selection_v1(
    cui_bridge_app *, cui_bridge_node tree, uint32_t *mode, cui_bridge_node *selected,
    uint32_t capacity, uint32_t *required_count);
typedef uint32_t cui_bridge_tree_reveal_alignment_v1;
enum {
    CUI_BRIDGE_TREE_REVEAL_NEAREST_V1,
    CUI_BRIDGE_TREE_REVEAL_TOP_V1,
    CUI_BRIDGE_TREE_REVEAL_CENTER_V1,
    CUI_BRIDGE_TREE_REVEAL_BOTTOM_V1
};
/* Queue one reveal for a live Item authored by this Tree. Call between steps
 * on the owner thread. A valid request replaces the previous one. OK means
 * queued. Apply it once when the Tree next submits a valid snapshot and
 * filter, before input reduction. A stale or filtered-out target, or a
 * collapsed path without expand_ancestors, is discarded silently. Opening
 * ancestors updates the Items' checked state. Reveal emits no notifications
 * and leaves selection alone. Errors preserve a pending request. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_reveal_item_v1(
    cui_bridge_app *, cui_bridge_node tree, cui_bridge_node item,
    cui_bridge_tree_reveal_alignment_v1 alignment, uint32_t expand_ancestors);
enum { CUI_BRIDGE_TREE_FILTER_MAX_BYTES_V1 = 255 };
/* Copy a NUL-terminated UTF-8 label query onto a retained Tree. Empty clears
 * it. Applied on the next step against authored Items, including Items
 * added or edited before that step. Filtering preserves Item handles,
 * selected and checked values, and the event queue. Invalid UTF-8, capacity,
 * and allocation errors preserve the previous query. Call between steps on
 * the owner thread. The first nonempty query allocates one bounded buffer. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_set_filter_v1(cui_bridge_app *,
                                                               cui_bridge_node tree,
                                                               const char *query_utf8);
/* Tree Item branch hints. Auto (default) infers an expandable branch from
 * authored descendants. Unloaded and Loading are expandable without children.
 * An expanded Loading Item is busy. The setter preserves checked state and
 * emits no notification. Call between steps on the owning UI thread. */
typedef uint32_t cui_bridge_tree_branch_state_v1;
enum {
    CUI_BRIDGE_TREE_BRANCH_AUTO_V1 = 0,
    CUI_BRIDGE_TREE_BRANCH_UNLOADED_V1,
    CUI_BRIDGE_TREE_BRANCH_LOADING_V1
};
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_item_set_branch_state_v1(
    cui_bridge_app *, cui_bridge_node item, cui_bridge_tree_branch_state_v1 state);
/* Set a Tree Item's full painted height in logical pixels. Zero restores the
 * Tree default. Positive values must be in [1, 4096]. The height travels with
 * the Item when moved. Call between steps on the owner thread. This setter
 * dispatches no notifications. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_item_set_row_height_v1(cui_bridge_app *,
                                                                        cui_bridge_node item,
                                                                        float height);
/* Attach one passive Row to a retained Tree Item. Use Row, Column, Label,
 * Badge, Avatar, Kbd, Tag, Icon or Image as decoration. Its children stay
 * inside the fixed-height content lane. The Item still owns its name,
 * selection, expansion and events. Remove the Row to restore default paint.
 * This uses bridge node capacity independently of the Tree's Item limit.
 * Call between steps on the owner thread. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_item_content_create_v1(
    cui_bridge_app *, cui_bridge_node item, const char *key_utf8, cui_bridge_node *out_content);
/* Append a logical child after its parent's last descendant. The returned
 * Item is still a direct retained child of the Tree, with depth set to the
 * parent's depth plus one. Up to 64 Items and depth 63. Uses the ordinary
 * copied, unique keys. Other handles and state are unchanged. Call between
 * steps on the owning UI thread. Errors leave out_child and the Tree unchanged.
 * To remove a logical subtree, remove its descendants before the parent. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tree_item_append_child_v1(cui_bridge_app *,
                                                                      cui_bridge_node item,
                                                                      const char *key_utf8,
                                                                      cui_bridge_node *out_child);

typedef uint32_t cui_bridge_tree_move_placement_v1;
enum {
    CUI_BRIDGE_TREE_MOVE_BEFORE_V1,
    CUI_BRIDGE_TREE_MOVE_AFTER_V1,
    CUI_BRIDGE_TREE_MOVE_INTO_V1
};
/* Move one Item and its logical descendants within the same Tree. BEFORE
 * and AFTER place the block alongside an anchor Item, including its subtree.
 * INTO appends under an Item or at the end of the Tree's top-level Items.
 * Stale handles, cyclic moves and invalid authored depth leave the Tree
 * unchanged. Preserves all Item handles, selection and checked states.
 * The operation emits no notifications and allocates no memory. Call
 * between steps on the owner thread. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_tree_item_move_v1(cui_bridge_app *, cui_bridge_node item, cui_bridge_node anchor,
                             cui_bridge_tree_move_placement_v1 placement);

/* Move a nonempty array of up to 64 Items from one Tree, with their logical
 * subtrees. The anchor can belong to another Tree in the same app. Into can
 * also append at the root. Preserve source preorder regardless of array order.
 * A requested ancestor includes its descendants once. Duplicate handles,
 * anchors inside a moved subtree, invalid paths and capacity failures leave
 * both Trees unchanged. Handles and queued records remain valid. A transfer
 * removes moved members from the source selection and keeps the destination
 * selection. Call on the owner thread between steps. Borrows the array for the
 * call. No allocation or interaction notifications. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_tree_items_move_v1(cui_bridge_app *, const cui_bridge_node *items, uint32_t count,
                              cui_bridge_node anchor, cui_bridge_tree_move_placement_v1 placement);

/* Enable exact DataTable interaction capture between steps on the owner thread.
 * Accepts 0 or 1. Default is off. Requires bound columns. Successful matrix
 * replacement preserves the setting. Disabling leaves queued records readable.
 * Every record shares max_events. On overflow Step returns CAPACITY and
 * retains the queued prefix and applied state. A consumer can receive both
 * exact records and aggregate TABLE records. Choose one path for side effects. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_interactions_v1(cui_bridge_app *,
                                                                           cui_bridge_node table,
                                                                           uint32_t enabled);
/* Independent opt-in to column CHANGE records. Accepts 0 or 1. Default is off.
 * The same bound-table, replacement, queue and lifetime rules apply as for
 * set_interactions_v1. Use the DATA_TABLE_GEOMETRY mask when polling. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_column_events_v1(cui_bridge_app *,
                                                                            cui_bridge_node table,
                                                                            uint32_t enabled);
/* Independent opt-in to mounted row header activation and context requests.
 * Accepts 0 or 1, defaults off, and survives replacement. Older masks skip
 * these exact records. Disabling capture leaves pending records readable. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_data_table_set_row_header_events_v1(
    cui_bridge_app *, cui_bridge_node table, uint32_t enabled);

/* Enable DATE_PICKER_POPUP LIFECYCLE notifications for DatePicker or DateTime.
 * Accepts 0 or 1 between steps on the owner thread. Default is off.
 * Queue at most one net edge per step, after the existing DATE change.
 * Disabling leaves queued records intact. Legacy views and masks without
 * DATE_PICKER_POPUP consume and skip these records. The shared queue retains
 * its prefix on overflow and step reports CAPACITY. Applied state survives. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_picker_set_popup_events_v1(cui_bridge_app *,
                                                                            cui_bridge_node picker,
                                                                            uint32_t enabled);

/* Enable SUBMIT notifications for an Input or InputGroup between steps.
 * Accepts 0 or 1. Default is off. Settings-owned fields are excluded.
 * Each eligible non-repeated Enter enqueues a record. Plain fields copy the
 * text at submission. Password fields omit the text and its presence flag.
 * Those records precede the field's final aggregate CHANGE.
 * Disabling capture leaves pending records intact. poll_event_ex returns
 * SUBMIT for opted-in fields. Use the value poll and INPUT_SUBMIT mask
 * for input evidence. No setter, poll or observer changes input acceptance. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_input_set_submit_notifications_v1(cui_bridge_app *,
                                                                              cui_bridge_node field,
                                                                              uint32_t enabled);

enum { CUI_BRIDGE_INPUT_CURRENT_PASSWORD_V1 = 1u, CUI_BRIDGE_INPUT_NEW_PASSWORD_V1 = 2u };
/* Permanently mask an Input or InputGroup outside Settings. Opt in before the
 * first successful text write or field submission. Repeating the same purpose
 * succeeds. Changes carry no text or byte length. Undo history is disabled. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_input_enable_password_v1(cui_bridge_app *,
                                                                     cui_bridge_node field,
                                                                     uint32_t purpose);
/* Copy the enabled field's live password to caller-owned storage. CAPACITY
 * reports the required bytes including NUL and leaves destination untouched.
 * Keep the returned bytes private. This API does not guarantee memory erasure. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_input_copy_password_v1(cui_bridge_app *,
                                                                   cui_bridge_node field,
                                                                   char *destination,
                                                                   uint32_t capacity,
                                                                   uint32_t *required_capacity);

typedef struct {
    uint32_t struct_size; /* Must equal cui_bridge_options_size(). */
    uint32_t abi_version;
    cui_bridge_backend backend;
    uint32_t max_nodes, max_events;
    float width, height;        /* Logical pixels; positive, finite, <= 32768. */
    const char *title_utf8;     /* Copied during create; optional for headless. */
    const char *font_path_utf8; /* Required for SDL; borrowed only during create. */
} cui_bridge_options;

/* All calls for an app must be confined to one thread. Serialize all calls
 * across all apps: the core currently uses a process-global Clay context.
 * Strings are UTF-8,
 * NUL-terminated, and limited to 4096 bytes excluding NUL. */
CUI_BRIDGE_API uint32_t cui_bridge_abi_version(void);
CUI_BRIDGE_API uint32_t cui_bridge_options_size(void);
CUI_BRIDGE_API const char *cui_bridge_status_message(cui_bridge_status status);
CUI_BRIDGE_API cui_bridge_app *cui_bridge_create(const cui_bridge_options *options,
                                                 cui_bridge_status *out_status);
/* Independent v1 record: exact size/version, initially_hidden must be 0 or 1.
 * NULL window options mean visible defaults. Headless hidden requests return
 * BACKEND_UNAVAILABLE. Existing options layout and create ABI are unchanged. */
typedef struct {
    uint32_t struct_size, version, initially_hidden;
} cui_bridge_window_options;
CUI_BRIDGE_API uint32_t cui_bridge_window_options_size(void);
CUI_BRIDGE_API cui_bridge_app *
cui_bridge_create_with_window_options(const cui_bridge_options *, const cui_bridge_window_options *,
                                      cui_bridge_status *);
/* Owning native UI thread only, outside active Core stepping. After-frame run
 * callbacks are allowed. Headless returns BACKEND_UNAVAILABLE; closed returns
 * CLOSED. Flags must be 0/1; query output is unchanged on every error. Query
 * reports SDL's hidden flag, not occlusion/minimization or synchronous OS mapping. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_window_visible(cui_bridge_app *, uint32_t);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_window_visible(cui_bridge_app *, uint32_t *);
enum {
    CUI_BRIDGE_WINDOW_CLOSE_NATIVE_V1 = 1,
    CUI_BRIDGE_WINDOW_CLOSE_PLATFORM_QUIT_V1,
    CUI_BRIDGE_WINDOW_CLOSE_HOST_ACTION_V1
};
typedef struct {
    uint64_t request_id;
    uint32_t reason, reserved;
} cui_bridge_window_close_request_v1;
/* Native SDL owner thread, between steps or in the after-frame callback. The
 * default closes directly. Enable with 1 to keep one pending request outside
 * the component event queue. Get requires the exact record size and leaves
 * output intact on failure. EMPTY means no decision is pending. Repeated
 * attempts coalesce. Resolve with allow=0 to continue or 1 to close. A stale
 * ID, disabling while pending or unavailable guard storage returns
 * INVALID_STATE. CLOSED means approval has already taken effect. Headless
 * returns BACKEND_UNAVAILABLE. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_window_close_guard_v1(cui_bridge_app *,
                                                                      uint32_t enabled);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_window_close_request_v1(
    cui_bridge_app *, uint32_t out_size, cui_bridge_window_close_request_v1 *out);
CUI_BRIDGE_API cui_bridge_status cui_bridge_resolve_window_close_request_v1(cui_bridge_app *,
                                                                            uint64_t request_id,
                                                                            uint32_t allow);
/* Set between steps on the owning thread. Applies to the app's shared in-app
 * notification stack from the next step, including already open cards. 1 selects
 * wrapped cards with a dedicated Close target before hover; 0 restores the
 * original presentation (default). Existing CLICK/CLOSE events are unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_responsive_notifications_v1(cui_bridge_app *,
                                                                            uint32_t enabled);
/* Create the Notification's sole action as an ordinary retained Button. The
 * key is copied; failed creation leaves out_button untouched. Removing that
 * Button frees the slot, and removing the card removes the Button. Its click
 * is independent of the card body and Close, and leaves the card open unless
 * the application closes it. Action cards use a bounded row below the body. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_notification_action_create_v1(cui_bridge_app *, cui_bridge_node notification,
                                         const char *key_utf8, cui_bridge_node *out_button);
enum { CUI_BRIDGE_NOTIFICATION_BODY_V1 = 1, CUI_BRIDGE_NOTIFICATION_ACTIONS_V1 = 2 };
/* Create an optional Column below the wrapped message (BODY) or below the
 * complete body (ACTIONS). One of each is allowed. ACTIONS and the single
 * Button factory share one position. The bridge copies the key and owns the
 * slot and descendants. Errors leave out_slot unchanged. Closing the card
 * preserves the slots. Children use their normal events and styling.
 * Menu, Select and Combobox use nonmodal lists fitted to their triggers.
 * DropdownButton fits both halves with a nonmodal list the width of the pair.
 * DatePicker and DateTimePicker fit the slot and use a nonmodal,
 * viewport-bounded Calendar.
 * ColorPicker accepts the inline HSV control or a nonmodal palette popup.
 * Radio and RadioGroup use their ordinary value and selection events.
 * Input and Textarea fit the current slot width. A positive configured
 * width caps the field. Omission or dismissal preserves the edit model.
 * InputGroup fits the slot and keeps its ordinary text and addon events.
 * A positive visual width caps its width. A slot too narrow for the group
 * omits it. The edit and its Items survive closing the card.
 * TextView fits the slot with an optional positive visual width cap. Its
 * document, selection and scroll offset survive closing the card.
 * Clipboard uses its usual copy result capture and leaves the card open.
 * See NOTIFICATION_COMPOSITION.md for descendant and layout rules. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_notification_slot_create_v1(
    cui_bridge_app *, cui_bridge_node notification, uint32_t role, const char *key_utf8,
    cui_bridge_node *out_slot);
/* Query structural eligibility as a descendant of either Notification slot.
 * Returns 1 for an eligible cui_bridge_kind and 0 otherwise. Ordinary parent,
 * factory and capacity rules still apply. Items belong to Menu,
 * DropdownButton, Select, Combobox, RadioGroup or InputGroup. RadioGroup
 * Items can contain passive content. The other Items are leaves. No app or thread affinity
 * is needed. */
CUI_BRIDGE_API uint32_t cui_bridge_notification_slot_supports_kind_v1(uint32_t kind);
/* Configure the next opening of an in-app Notification. 0 is persistent
 * (the default) and 1 opts into five seconds of unpaused visible time after
 * entrance. Changing this setting while open leaves that lifetime intact.
 * Auto-hide emits the existing queued Close after exit and no body Click. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_notification_set_auto_hide_v1(
    cui_bridge_app *, cui_bridge_node notification, uint32_t enabled);
/* Enable an additional typed-only ACTIVATE for admitted inputs on the built-in
 * Close control. Ordinary child events, Card Click and completed Close keep
 * their existing behavior. Poll with COLLECTION_NOTIFICATION_ACTIVATION_V2. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_notification_set_close_activation_v1(
    cui_bridge_app *, cui_bridge_node notification, uint32_t enabled);
enum {
    CUI_BRIDGE_NOTIFICATION_CARD_FILL_V1 = 1u << 0,
    CUI_BRIDGE_NOTIFICATION_CARD_BORDER_COLOR_V1 = 1u << 1,
    CUI_BRIDGE_NOTIFICATION_CARD_BORDER_WIDTH_V1 = 1u << 2,
    CUI_BRIDGE_NOTIFICATION_CARD_CORNERS_V1 = 1u << 3
};
typedef struct {
    uint32_t struct_size, schema_version, fields, reserved;
    uint32_t fill_rgba, border_rgba, border_width, reserved_tail;
    float top_left, top_right, bottom_left, bottom_right;
} cui_bridge_notification_card_style_v1;
/* Copied appearance on the in-app CARD under Row, Column or Root View.
 * Exact 48-byte schema 1. Reserved words are zero. Numeric RGBA is 0xRRGGBBAA.
 * Active border width is integer [0,4096] logical pixels. Active corners are
 * finite [0,16384]. Unset fields inherit the current theme. An empty mask or
 * NULL with size 0 restores defaults. Each successful set replaces the whole
 * override, including while closed. Errors preserve the old value.
 * The card's resolved corners shape default shadows. Authored shadow styles,
 * content, Close and card events keep their own contracts. */
CUI_BRIDGE_API uint32_t cui_bridge_notification_card_style_v1_size(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_notification_set_card_style_v1(
    cui_bridge_app *, cui_bridge_node notification, uint32_t style_size,
    const cui_bridge_notification_card_style_v1 *);
typedef enum {
    CUI_BRIDGE_CURSOR_DEFAULT_V1 = 0,
    CUI_BRIDGE_CURSOR_POINTER_V1,
    CUI_BRIDGE_CURSOR_TEXT_V1,
    CUI_BRIDGE_CURSOR_RESIZE_HORIZONTAL_V1,
    CUI_BRIDGE_CURSOR_RESIZE_VERTICAL_V1,
    CUI_BRIDGE_CURSOR_MOVE_V1,
    CUI_BRIDGE_CURSOR_NOT_ALLOWED_V1,
    CUI_BRIDGE_CURSOR_CROSSHAIR_V1,
    CUI_BRIDGE_CURSOR_GRAB_V1,
    CUI_BRIDGE_CURSOR_GRABBING_V1,
    CUI_BRIDGE_CURSOR_ZOOM_IN_V1,
    CUI_BRIDGE_CURSOR_ZOOM_OUT_V1,
    CUI_BRIDGE_CURSOR_WAIT_V1,
    CUI_BRIDGE_CURSOR_HELP_V1
} cui_bridge_cursor_v1;
#define CUI_BRIDGE_CURSOR_INHERIT_V1 UINT32_MAX
/* Set a cursor override for Button, ButtonGroup, Checkbox, Switch, Toggle,
 * standalone Radio, Slider, SliderModel, Rating, Input, Textarea, InputGroup,
 * NumberInput, the MessageScroller jump Button, or a Collapsible, Select,
 * Combobox, Menu, DropdownButton, DatePicker or DateTimePicker trigger.
 * Both DropdownButton halves share the override. SliderModel applies it to the
 * track target and each present thumb. Rating applies it to the marks and
 * optional Clear. ButtonGroup applies it to segments that inherit.
 * An InputGroup setting applies to its field. Set cursors separately on its
 * Item actions and on Items owned by Accordion, RadioGroup or one of the
 * four choice controls. NumberInput applies it to the text field and both
 * step buttons. A date picker applies it to the trigger and optional Clear.
 * The date entry and controls inside the calendar popup keep their own cursors.
 * Use cui_bridge_cursor_v1 values. DEFAULT requests
 * the arrow and INHERIT restores the ordinary cursor, including any cursor
 * supplied by a disclosure trigger style. The setting survives
 * omission and applies while an enabled control is hit or captured. Focus,
 * activation, capture and events follow the existing control contract.
 * Call between steps on the owner thread. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_control_cursor_v1(cui_bridge_app *,
                                                                  cui_bridge_node control,
                                                                  uint32_t cursor);
enum {
    CUI_BRIDGE_NOTIFICATION_CLOSE_FILL_V1 = 1u << 0,
    CUI_BRIDGE_NOTIFICATION_CLOSE_HOVER_V1 = 1u << 1,
    CUI_BRIDGE_NOTIFICATION_CLOSE_PRESSED_V1 = 1u << 2,
    CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_COLOR_V1 = 1u << 3,
    CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_COLOR_V1 = 1u << 4,
    CUI_BRIDGE_NOTIFICATION_CLOSE_CURSOR_V1 = 1u << 5,
    CUI_BRIDGE_NOTIFICATION_CLOSE_FOCUS_MODE_V1 = 1u << 6,
    CUI_BRIDGE_NOTIFICATION_CLOSE_CORNERS_V1 = 1u << 7,
    CUI_BRIDGE_NOTIFICATION_CLOSE_ICON_V1 = 1u << 8
};
typedef struct {
    uint32_t struct_size, schema_version, fields, reserved;
    uint32_t fill_rgba, hover_rgba, pressed_rgba, icon_rgba, focus_rgba;
    uint32_t cursor, focus_mode, reserved_tail;
    float top_left, top_right, bottom_left, bottom_right;
    char icon_key[64];
} cui_bridge_notification_close_style_v1;
/* Copied appearance on the conditional in-app Close Button under Row,
 * Column or Root View. Exact 128-byte schema 1, reserved words zero. Numeric
 * RGBA is 0xRRGGBBAA. Each absent field inherits the theme or existing Button
 * default independently. Active corners are finite
 * [0,16384], cursor is cui_bridge_cursor_v1, focus_mode is the Button V1
 * treatment, and icon_key is a null-terminated embedded catalog name or path.
 * Empty mask or NULL with size zero restores defaults. Each set replaces the
 * whole Close style. Errors preserve it. Hit bounds, accessibility and queued
 * dismissal events use the existing Button and card lifecycle. */
CUI_BRIDGE_API uint32_t cui_bridge_notification_close_style_v1_size(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_notification_set_close_style_v1(
    cui_bridge_app *, cui_bridge_node notification, uint32_t style_size,
    const cui_bridge_notification_close_style_v1 *);
CUI_BRIDGE_API void cui_bridge_destroy(cui_bridge_app *app);
/* Zero parent creates the single root. Keys are copied, unique among live nodes;
 * stale handles never alias a replacement node within an app. Handle provenance
 * is app-scoped: callers must use each handle only with its creating app.
 * Mutations are rejected during step. Trees are limited to 128 levels including
 * the root; deeper creation returns CAPACITY without changing the tree. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_node_create(cui_bridge_app *app, cui_bridge_node parent,
                                                        cui_bridge_kind kind, const char *key_utf8,
                                                        cui_bridge_node *out_node);
/* Remove this node and its descendants. Removing a focused open surface
 * returns focus to the outermost removed scope's eligible surviving opener.
 * The next completed layout resolves focus against the remaining tree.
 * Removal does not queue a Close event. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_node_remove(cui_bridge_app *app, cui_bridge_node node);
/* Joined Button children, limited to 256 per group. Create with
 * cui_bridge_node_create. Default orientation is horizontal and focus is LEGACY.
 * Each accepted child activation queues the ordinary Button Click. Group
 * background does not activate. The group owns focus paint for its children. */
enum { CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN = 256, CUI_BRIDGE_BUTTON_GROUP_VERTICAL_V1 = 1u };
#define CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1 1u
#define CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1 2u
#define CUI_BRIDGE_BUTTON_GROUP_SHARED_STYLE_V1 4u
#define CUI_BRIDGE_BUTTON_GROUP_SHELL_V1 8u
CUI_BRIDGE_API uint32_t cui_bridge_button_group_versions(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_button_group_configure_v1(cui_bridge_app *,
                                                                      cui_bridge_node group,
                                                                      uint32_t flags,
                                                                      uint32_t focus_mode);
enum {
    CUI_BRIDGE_BUTTON_GROUP_OVERRIDE_VARIANT_V1 = 1u,
    CUI_BRIDGE_BUTTON_GROUP_COMPACT_V1 = 2u,
    CUI_BRIDGE_BUTTON_GROUP_OUTLINE_V1 = 4u
};
typedef struct {
    uint32_t struct_size, schema_version, flags, variant, design_size;
} cui_bridge_button_group_style_v1;
/* Copy shared segment style on the owner thread between steps. Set schema_version
 * to 1. The override flag enables variant, otherwise pass zero. INHERIT size
 * uses each child's design size. NULL restores the children's own defaults.
 * Group axis, focus, paint, selection and events are independent. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_button_group_set_style_v1(
    cui_bridge_app *, cui_bridge_node group, const cui_bridge_button_group_style_v1 *);

typedef struct {
    uint32_t struct_size, schema_version;
    float max_width, padding, radius, border_width;
    float segment_width, row_gap;
    uint32_t background_rgba, border_rgba; /* 0xRRGGBBAA. */
} cui_bridge_button_group_shell_v1;
/* Copy a group shell on the owner thread between steps. Use schema_version 1
 * and finite logical dimensions in [0,4096]. Zero max_width leaves width to
 * the container. A positive segment_width wraps horizontal joins. Use a zero
 * row_gap when wrapping is disabled. A direct Dialog or AlertDialog Footer
 * uses the current padded width and accounts for fitting sibling content.
 * In a named Notification slot, wrapping uses the current content width
 * minus ancestor padding.
 * Set max_width to cap the group or supply a width in an unresolved parent.
 * NULL restores the default shell. Invalid writes preserve it. Root box
 * shadows are authored independently with cui_bridge_set_box_shadows_v1. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_button_group_set_shell_v1(
    cui_bridge_app *, cui_bridge_node group, const cui_bridge_button_group_shell_v1 *);

enum {
    CUI_BRIDGE_BUTTON_GROUP_ACTION_V1 = 0,
    CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1 = 1,
    CUI_BRIDGE_BUTTON_GROUP_MULTIPLE_V1 = 2
};
/* Action is the default. Setting mode and selected children is atomic and silent.
 * Supply distinct live direct-child handles from this app, in any order. Single
 * permits zero or one. Action requires zero. Removing a child silently clears
 * its live selection. Disabled children can be selected programmatically.
 * Get copies live handles in child order. CAPACITY writes only required_count.
 * Success also writes mode. A zero-length selection permits a NULL destination.
 * Inputs and outputs must be valid, mutually disjoint storage. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_button_group_set_selection_v1(cui_bridge_app *, cui_bridge_node group, uint32_t mode,
                                         const cui_bridge_node *selected, uint32_t count);
CUI_BRIDGE_API cui_bridge_status cui_bridge_button_group_get_selection_v1(
    cui_bridge_app *, cui_bridge_node group, uint32_t *mode, cui_bridge_node *selected,
    uint32_t capacity, uint32_t *required_count);

typedef struct {
    cui_bridge_node activated;
    uint32_t mode, selected_count, source, flags, event_index;
} cui_bridge_button_group_change_v1;
typedef struct {
    uint32_t struct_size, schema_version;
    cui_bridge_notification_v1 notification;
    cui_bridge_button_group_change_v1 change;
} cui_bridge_button_group_notification_v1;
/* Drain the same FIFO as other pollers and opt into the same value_payload mask.
 * On a selection change, notification is the legacy CHANGE with the group handle,
 * selected count in legacy.value and (in Single) the selected handle. Change
 * holds the activation and mode. Flags qualify source/index. Selected receives
 * the committed handles in child order, even if a child was later removed.
 * The child Click comes immediately before its Change. Queue capacity or a
 * snapshot allocation failure rejects that activation's entire pair and value.
 * Other notifications copy zero change fields and require no selection buffer.
 * CAPACITY updates both required sizes without consuming the live event or
 * touching other outputs. EMPTY and errors other than CAPACITY preserve outputs.
 * Buffers, outputs and app storage must be valid and mutually disjoint. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_poll_button_group_notification_v1(
    cui_bridge_app *, uint32_t struct_size, uint32_t enabled_payloads,
    cui_bridge_button_group_notification_v1 *out, char *text, uint32_t text_capacity,
    uint32_t *required_text_capacity, cui_bridge_node *selected, uint32_t selection_capacity,
    uint32_t *required_selection_count);

typedef struct {
    uint32_t struct_size, schema_version;
    cui_bridge_notification_v1 notification;
    cui_bridge_button_group_change_v1 button_group;
} cui_bridge_collection_notification_v1;
typedef struct {
    cui_bridge_data_table_selection_pair_v1 *previous, *value;
    uint32_t previous_capacity, value_capacity;
    uint32_t required_previous_count, required_value_count;
} cui_bridge_data_table_set_buffers_v1;
/* Drain the existing FIFO with the ordinary V1 payload flags and optional
 * DATA_TABLE_SET. Use this poll for mixed ButtonGroup and DataTable snapshots.
 * With DATA_TABLE_SET, table_sets must be supplied. The two spans are ordered
 * by unsigned (row,column) and contain copied source keys. Other records
 * require zero set entries. Previous and value buffers may be NULL if empty.
 * CAPACITY updates all required lengths and keeps the record, with no partial
 * copies. Other failures and EMPTY preserve the caller's outputs. Declared
 * buffers, descriptors and outputs must be disjoint from each other and app
 * storage. Older polls skip exact set notifications. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_poll_collection_notification_v1(
    cui_bridge_app *, uint32_t struct_size, uint32_t enabled_payloads,
    cui_bridge_collection_notification_v1 *out, char *text, uint32_t text_capacity,
    uint32_t *required_text_capacity, cui_bridge_node *selected, uint32_t selection_capacity,
    uint32_t *required_selection_count, cui_bridge_data_table_set_buffers_v1 *table_sets);
/* Same FIFO, V1 record layout and buffer rules with a 64-bit capability mask.
 * The capability query includes DATA_TABLE_SET, which requires table_sets when
 * enabled. DIALOG_DISMISS and SHEET_DISMISS yield REQUEST. NOTIFICATION_ACTIVATION and
 * NOTIFICATION_CLOSE provide typed views of card Click and completed Close.
 * PASSWORD_CHANGE identifies redacted Input and InputGroup changes. Older
 * polls return those changes with empty text and no typed password tag.
 * COMMAND_ACTION adds an action ID to the same Item activation. COMMAND_CANCEL
 * yields a Command REQUEST. Older polls skip dismissal
 * proposals, Command cancel requests, Dock close requests and opt-in
 * Close-control activations. TREE_CONTEXT yields an Item REQUEST. TREE_MEMBERSHIP
 * yields a Tree CHANGE with a historical Item handle. TREE_DROP yields an Item
 * REQUEST and its historical owner and anchor handles. MESSAGE_SCROLL provides an exact
 * typed view of offset changes and additionally delivers following-only changes when enabled.
 * CHART_ACTIVATION, CHART_SERIES_ACTIVATION, PLOT_ACTIVATION and
 * PLOT_SERIES_ACTIVATION yield optional ACTIVATE records with copied source
 * data. CLIPBOARD yields a COMMIT or LIFECYCLE result when enabled on the
 * Clipboard node. Older polls skip these records. QUESTIONNAIRE provides a
 * typed view of the same retained CHANGE records. Its COMPLETED and SUBMIT
 * reasons project to COMMIT and SUBMIT while legacy.type remains CHANGE.
 * Polling has no effect on open state. */
CUI_BRIDGE_API uint64_t cui_bridge_collection_notification_payloads_v2(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_poll_collection_notification_v2(
    cui_bridge_app *, uint32_t struct_size, uint64_t enabled_payloads,
    cui_bridge_collection_notification_v1 *out, char *text, uint32_t text_capacity,
    uint32_t *required_text_capacity, cui_bridge_node *selected, uint32_t selection_capacity,
    uint32_t *required_selection_count, cui_bridge_data_table_set_buffers_v1 *table_sets);

/* Lifecycle/handle validation precedes kind then record validation. Unsupported
 * kinds and invalid records return INVALID_ARGUMENT without replacing old state.
 * Empty/NONE suppress both kinds each frame; reset restores component defaults.
 * Same mutation/callback/thread rules as other setters. Exactly 224 owned bytes
 * per node; input copied before return. No input/layout/semantic changes. */
CUI_BRIDGE_API uint32_t cui_bridge_box_shadows_v1_size(void);
/* Returns1 for the six supported root kinds, otherwise0; no app needed. */
CUI_BRIDGE_API uint32_t cui_bridge_box_shadows_supported_v1(uint32_t kind);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_box_shadows_v1(cui_bridge_app *, cui_bridge_node,
                                                               uint32_t struct_size,
                                                               const cui_bridge_box_shadows_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_reset_box_shadows(cui_bridge_app *, cui_bridge_node);
/* Pure factories; invalid arguments leave output unchanged. CSS radius[0,512]
 * converts to sigma=radius/2; offsets/spread[-4096,4096], sigma[0,256]. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_box_shadow_from_css_v1(float x, float y,
                                                                   float blur_radius, float spread,
                                                                   uint32_t rgba, uint32_t kind,
                                                                   uint32_t layer_size,
                                                                   cui_bridge_box_shadow_v1 *out);
CUI_BRIDGE_API cui_bridge_status cui_bridge_shadow_preset_v1(uint32_t preset, float top_left,
                                                             float top_right, float bottom_left,
                                                             float bottom_right,
                                                             uint32_t struct_size,
                                                             cui_bridge_box_shadows_v1 *out);
/* Handle/lifecycle, descriptor, capability, then style validation; invalid set
 * preserves all old values. Nonroot storage is allocated on first set (even []),
 * freed on last reset/removal; OUT_OF_MEMORY is atomic. No new options ABI.
 * Group named route names every peer when any ITEM indicator is authored, with
 * extra ID registration/capacity cost. Last indicator reset restores anonymity.
 * ROOT and parts are independent; aliases share one slot. [] clears, reset unsets.
 * Omitted/nonpainting owners retain values without lookup. Missing mandatory
 * targets in actual paint remain frame errors; frame failure does not undo input.
 * Legacy Slider has TRACK only, no THUMB. SliderModel exposes ROOT, TRACK,
 * FILL, START_THUMB and END_THUMB. MAIN aliases TRACK and END_THUMB aliases
 * THUMB. Thumb targets style the painted faces and are conditional.
 * Notification MAIN aliases CARD, which replaces the default in-app card
 * shadow and follows its transition opacity.
 * Command SEARCH addresses the search bar's painted box. The bar is conditional
 * and its shadow survives hiding and showing it.
 * Popover and composed Dialog/AlertDialog expose POPUP for the panel portal.
 * These owners have no ROOT target. Select, Combobox, Menu and DropdownButton
 * expose ROOT (also MAIN) and POPUP in supported layouts, surface bodies and
 * Item panels. Settings Select and keyed DataTable Select and Combobox
 * controls use the same roles.
 * DropdownButton ROOT is the split box and POPUP is the main menu.
 * DatePicker, DateTimePicker and popup ColorPicker use ROOT (also MAIN) on
 * their trigger and POPUP on their panel. Inline ColorPicker keeps both
 * overrides dormant until popup mode is configured again. CARD and POPUP
 * may be authored while closed. Command and its action Items expose
 * ROOT (also MAIN). Row shadows are painted only for submitted result rows.
 * Textarea, InputGroup, its Item actions and ordinary NumberInput use
 * conditional ROOT (also MAIN). NumberInput targets the full outer frame.
 * NumberInput fields owned by Settings use its separate presenter.
 * Alert, GroupBox and Bubble expose ROOT (also MAIN) for their painted
 * surface. Bubble's alignment row is outside that target.
 * Toggle uses ROOT (also MAIN) on its control face, including keyed DataTable
 * cells. Linear Progress exposes TRACK (also MAIN) and FILL. The FILL shadow
 * follows the visible segment, is clipped by the track and is omitted when
 * the segment has zero width. Successful style changes request a repaint.
 * See docs/BRIDGE_PART_SHADOWS.md. */
CUI_BRIDGE_API uint32_t cui_bridge_shadow_target_v1_size(void);
CUI_BRIDGE_API uint32_t cui_bridge_shadow_target_info_v1_size(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_shadow_target_query_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_shadow_target_v1 *, uint32_t,
    cui_bridge_shadow_target_info_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_target_box_shadows_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_shadow_target_v1 *, uint32_t,
    const cui_bridge_box_shadows_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_reset_target_box_shadows_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_shadow_target_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_text(cui_bridge_app *app, cui_bridge_node node,
                                                     const char *text_utf8);
enum {
    CUI_BRIDGE_KBD_PLAIN_V1 = 1u,
    CUI_BRIDGE_KBD_OUTLINE_V1 = 2u,
    CUI_BRIDGE_KBD_MAC_SYMBOLS_V1 = 4u
};
/* Optional typed single stroke for a KBD node. Modifiers are CUI_BRIDGE_MOD_*
 * bits. Zero flags gives a filled keycap; PLAIN takes precedence over OUTLINE.
 * The key (1..128 bytes) and optional accessible name (0..1024 bytes) must be
 * strict single-line UTF-8 without ASCII controls. Both are copied during this
 * call. An empty accessible name uses the formatted stroke. Invalid arguments
 * or allocation failure leave the current presentation intact.
 * Use zero masks with NULL key/name pointers and zero lengths to restore the
 * literal kept by set_text. This changes presentation on the next frame and
 * emits no event. get_text continues to read the stored literal. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_kbd_stroke_v1(cui_bridge_app *, cui_bridge_node,
                                                              uint32_t modifiers, uint32_t flags,
                                                              const char *key, size_t key_bytes,
                                                              const char *accessible_name,
                                                              size_t name_bytes);
enum {
    CUI_BRIDGE_KBD_STYLE_MAX_WIDTH = 1u << 0,
    CUI_BRIDGE_KBD_STYLE_FILL = 1u << 1,
    CUI_BRIDGE_KBD_STYLE_WRAP = 1u << 2,
    CUI_BRIDGE_KBD_STYLE_PADDING = 1u << 3,
    CUI_BRIDGE_KBD_STYLE_RADIUS = 1u << 4,
    CUI_BRIDGE_KBD_STYLE_BACKGROUND = 1u << 5,
    CUI_BRIDGE_KBD_STYLE_BORDER = 1u << 6,
    CUI_BRIDGE_KBD_STYLE_FONT_SIZE = 1u << 7,
    CUI_BRIDGE_KBD_STYLE_LINE_HEIGHT = 1u << 8,
    CUI_BRIDGE_KBD_STYLE_WEIGHT = 1u << 9,
    CUI_BRIDGE_KBD_STYLE_ITALIC = 1u << 10,
    CUI_BRIDGE_KBD_STYLE_MONOSPACE = 1u << 11,
    CUI_BRIDGE_KBD_STYLE_TEXT_COLOR = 1u << 12,
    CUI_BRIDGE_KBD_STYLE_TEXT_GRADIENT = 1u << 13
};
typedef struct {
    float position;
    uint32_t color_rgba;
} cui_bridge_text_gradient_stop_v1;
typedef cui_bridge_text_gradient_stop_v1 cui_bridge_kbd_stop_v1;
typedef struct {
    uint32_t struct_size, schema_version, fields, reserved;
    uint32_t background_rgba, border_rgba, text_rgba, weight;
    float max_width, padding_x, padding_y, radius, border_width, font_size, line_height;
    uint32_t stop_count;
    float x0, y0, x1, y1;
    cui_bridge_kbd_stop_v1 stops[8];
} cui_bridge_kbd_style_v1;
/* Optional style on literal and typed Kbd. Exact size, schema 1, reserved 0.
 * Values use logical pixels and numeric RGBA 0xRRGGBBAA. Fields select present
 * values, including transparent colors or zero padding, border or radius.
 * Dimensions are finite 0..4096. MAX_WIDTH must be positive. FILL grows
 * within its parent, subject to the cap. WRAP fits height to the lines.
 * FONT_SIZE is positive and <=512. LINE_HEIGHT zero uses natural metrics.
 * Weights are NORMAL=0, MEDIUM=1, SEMIBOLD=2, BOLD=3.
 * A block-anchored linear gradient takes 2..8 ordered stops and distinct
 * endpoints, all normalized to [0,1]. It is exclusive with TEXT_COLOR.
 * Plain typed hints ignore the style. The entire record is copied during the
 * call. NULL or no fields restores defaults. Failure preserves the old style.
 * Call between steps on the owner thread. Style changes emit no events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_kbd_style_v1(cui_bridge_app *, cui_bridge_node,
                                                             const cui_bridge_kbd_style_v1 *);
/* State setters apply to matching component kinds only. Boolean values must be 0 or 1.
 * Number ranges must be finite with minimum < maximum and positive step.
 * Setting a range clamps the current value into it atomically. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_checked(cui_bridge_app *, cui_bridge_node,
                                                        uint32_t checked);
/* Optional Radio or RadioGroup mark and fill animation. Use 0 for immediate
 * presentation (default) or 1 to retain motion per node. Enabling twice keeps an
 * active transition. Disabling or removal releases its state. Selection and
 * queued notifications keep their existing timing. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_radio_set_motion_v1(cui_bridge_app *, cui_bridge_node,
                                                                uint32_t enabled);
/* Optional signed keyboard order on a Radio or RadioGroup. enabled=1 stores
 * the index (including zero); enabled=0 restores default order and ignores the
 * index. Lower indices come first and ties follow submission order. A group
 * contributes a single Tab stop as focus moves among its Items. Disabled
 * targets stay ineligible. Call on the app's owner thread between steps. The
 * new order applies after the next successful submission. Errors preserve the
 * previous setting. No new bridge events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_radio_set_tab_index_v1(cui_bridge_app *,
                                                                   cui_bridge_node,
                                                                   uint32_t enabled,
                                                                   int32_t tab_index);
/* Optional decorative children for a direct RadioGroup Item. Disabled by default.
 * An enabled item accepts Row, Column, Label, plain Badge, Avatar, Kbd, Tag, Icon
 * and Image descendants. Enabling rejects existing unsupported descendants without
 * changing the item. Creating one under an enabled item also fails. Decorations
 * have layout bounds and paint in an inert subtree. The radio row owns input,
 * focus and semantics. Disabling hides the subtree and keeps its nodes. Boolean
 * is 0/1. Call on the app's owner thread outside a bridge step. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_radio_item_set_content_v1(cui_bridge_app *,
                                                                      cui_bridge_node item,
                                                                      uint32_t enabled);
/* Optional short hint on a Radio or direct RadioGroup Item. Copies up to 256
 * UTF-8 bytes before returning. NULL or empty text clears it. Opening delay is
 * 0–10000 ms and is ignored on clear. Follows hover and focus, dismisses on
 * Escape, and uses the current window bounds. An Item's explicit detail text
 * keeps precedence for its accessible description. No additional bridge
 * event or input target. Errors preserve the previous hint. Set from the
 * app's owner thread outside a bridge step. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_radio_set_tooltip_v1(cui_bridge_app *, cui_bridge_node,
                                                                 const char *text_utf8,
                                                                 uint32_t open_delay_ms);
/* Optional retained Radio paint, applied in the listed order. Hover, pressed
 * and focused layers require an enabled option. Disabled applies last. */
enum {
    CUI_BRIDGE_RADIO_PAINT_BASE = 0,
    CUI_BRIDGE_RADIO_PAINT_CHECKED,
    CUI_BRIDGE_RADIO_PAINT_HOVERED,
    CUI_BRIDGE_RADIO_PAINT_PRESSED,
    CUI_BRIDGE_RADIO_PAINT_FOCUSED,
    CUI_BRIDGE_RADIO_PAINT_DISABLED
};
enum {
    CUI_BRIDGE_RADIO_ROOT_BG = 1u << 0,
    CUI_BRIDGE_RADIO_ROOT_BORDER = 1u << 1,
    CUI_BRIDGE_RADIO_ROOT_BORDER_WIDTH = 1u << 2,
    CUI_BRIDGE_RADIO_ROOT_RADIUS = 1u << 3,
    CUI_BRIDGE_RADIO_ROOT_PADDING = 1u << 4,
    CUI_BRIDGE_RADIO_ROOT_GAP = 1u << 5,
    CUI_BRIDGE_RADIO_INDICATOR_BG = 1u << 6,
    CUI_BRIDGE_RADIO_INDICATOR_BORDER = 1u << 7,
    CUI_BRIDGE_RADIO_INDICATOR_BORDER_WIDTH = 1u << 8,
    CUI_BRIDGE_RADIO_INDICATOR_RADIUS = 1u << 9,
    CUI_BRIDGE_RADIO_INDICATOR_EXTENT = 1u << 10,
    CUI_BRIDGE_RADIO_MARK_COLOR = 1u << 11,
    CUI_BRIDGE_RADIO_LABEL_COLOR = 1u << 12,
    CUI_BRIDGE_RADIO_DESCRIPTION_COLOR = 1u << 13,
    CUI_BRIDGE_RADIO_LABEL_SIZE = 1u << 14,
    CUI_BRIDGE_RADIO_DESCRIPTION_SIZE = 1u << 15,
    CUI_BRIDGE_RADIO_LABEL_WEIGHT = 1u << 16,
    CUI_BRIDGE_RADIO_DESCRIPTION_WEIGHT = 1u << 17
};
typedef struct {
    uint32_t struct_size, schema_version, fields, reserved;
    uint32_t root_background_rgba, root_border_rgba, indicator_background_rgba,
        indicator_border_rgba, mark_rgba, label_rgba, description_rgba;
    float root_border_width, root_radius, root_padding, root_gap;
    float indicator_border_width, indicator_radius, indicator_extent;
    float label_size, description_size;
    uint32_t label_weight, description_weight;
} cui_bridge_radio_paint_v1;
/* Copy one layer on Radio, RadioGroup or a direct RadioGroup Item. NULL clears
 * that layer. Exact size, schema 1, reserved 0. fields selects present values,
 * including numeric RGBA 0xRRGGBBAA. Inactive fields are ignored. A zero mask is
 * equivalent to clear. Dimensions use logical pixels. Only BASE may set radius,
 * padding, gap, extent, text size or weight. Groups accept ROOT fields on BASE
 * and DISABLED only. Description fields apply to direct Items only. Weights
 * are normal=0, medium=1, semibold=2, bold=3. Errors preserve prior layers.
 * Set between steps on the owner thread. Paint never emits a notification. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_radio_set_paint_v1(cui_bridge_app *, cui_bridge_node,
                                                               uint32_t layer,
                                                               const cui_bridge_radio_paint_v1 *);
/* Optional retained Accordion and Collapsible presentation. */
enum {
    CUI_BRIDGE_DISCLOSURE_JOINED_V1 = 1u << 0,
    CUI_BRIDGE_DISCLOSURE_BORDERED_V1 = 1u << 1,
    CUI_BRIDGE_DISCLOSURE_SINGLE_V1 = 1u << 2,
    CUI_BRIDGE_DISCLOSURE_ALLOW_COLLAPSE_V1 = 1u << 3,
    CUI_BRIDGE_DISCLOSURE_CUSTOM_CARD_V1 = 1u << 4,
    CUI_BRIDGE_DISCLOSURE_CLIP_CARD_V1 = 1u << 5,
    CUI_BRIDGE_DISCLOSURE_BORDERLESS_V1 = 1u << 6
};
typedef struct {
    uint32_t struct_size, schema_version, flags, design_size;
    float width, card_radius, card_border_width, card_padding, card_gap;
    uint32_t card_background_rgba, card_border_rgba;
    char collapsed_icon[64], expanded_icon[64];
} cui_bridge_disclosure_config_v1;
/* Copies the configuration on Accordion or Collapsible. NULL restores legacy
 * policy and clears display options. Trigger and heading styles remain.
 * A separately installed divider becomes dormant when JOINED is reset.
 * Exact size and schema 1. Design size uses CUI_BRIDGE_SIZE_* and shares
 * the same setting as cui_bridge_set_design_size; the last write wins.
 * Clearing the configuration restores the inherited size.
 * Width is -1 to fill a definite Column or an allocated Row share, 0 to fit,
 * or a positive logical width up to 4096. Constrained panels size their content
 * using the current width. An unresolved fill uses ordinary grow layout.
 * A definite zero allocation omits the disclosure and preserves expansion.
 * Icon arrays must contain a NUL and name an embedded catalog icon or path. Empty
 * names use chevrons. BORDERED adds the theme outline to Accordion. JOINED puts
 * its sections inside one card. SINGLE closes siblings on opening an Item.
 * ALLOW_COLLAPSE lets an expanded Item close on activation. These four flags
 * apply only to Accordion. BORDERLESS removes the Collapsible trigger border.
 * CUSTOM_CARD replaces the outer card paint, padding and gap. Card dimensions
 * are 0–4096 logical pixels and colors are 0xRRGGBBAA. CLIP_CARD is valid with
 * CUSTOM_CARD. Inactive card fields are ignored. Configuration is silent.
 * Changes are accepted between steps on the owner thread. Errors preserve the
 * previous configuration and state. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_disclosure_configure_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_disclosure_config_v1 *);
enum {
    CUI_BRIDGE_DISCLOSURE_HOVER_V1 = 1u << 0,
    CUI_BRIDGE_DISCLOSURE_PRESSED_V1 = 1u << 1,
    CUI_BRIDGE_DISCLOSURE_EXPANDED_V1 = 1u << 2,
    CUI_BRIDGE_DISCLOSURE_DISABLED_V1 = 1u << 3,
    CUI_BRIDGE_DISCLOSURE_FOCUS_V1 = 1u << 4,
    CUI_BRIDGE_DISCLOSURE_CURSOR_V1 = 1u << 5
};
typedef enum {
    CUI_BRIDGE_DISCLOSURE_CURSOR_DEFAULT = CUI_BRIDGE_CURSOR_DEFAULT_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_POINTER = CUI_BRIDGE_CURSOR_POINTER_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_TEXT = CUI_BRIDGE_CURSOR_TEXT_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_RESIZE_HORIZONTAL = CUI_BRIDGE_CURSOR_RESIZE_HORIZONTAL_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_RESIZE_VERTICAL = CUI_BRIDGE_CURSOR_RESIZE_VERTICAL_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_MOVE = CUI_BRIDGE_CURSOR_MOVE_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_NOT_ALLOWED = CUI_BRIDGE_CURSOR_NOT_ALLOWED_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_CROSSHAIR = CUI_BRIDGE_CURSOR_CROSSHAIR_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_GRAB = CUI_BRIDGE_CURSOR_GRAB_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_GRABBING = CUI_BRIDGE_CURSOR_GRABBING_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_ZOOM_IN = CUI_BRIDGE_CURSOR_ZOOM_IN_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_ZOOM_OUT = CUI_BRIDGE_CURSOR_ZOOM_OUT_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_WAIT = CUI_BRIDGE_CURSOR_WAIT_V1,
    CUI_BRIDGE_DISCLOSURE_CURSOR_HELP = CUI_BRIDGE_CURSOR_HELP_V1
} cui_bridge_disclosure_cursor;
typedef struct {
    uint32_t struct_size, schema_version, fields, reserved;
    uint32_t hover_rgba, pressed_rgba, expanded_rgba, disabled_rgba, focus_rgba, cursor;
} cui_bridge_disclosure_trigger_style_v1;
/* Copies optional trigger style on Collapsible or a direct Accordion Item.
 * NULL or zero fields clears it. Exact size, schema 1, reserved 0. Fields select
 * present colors (0xRRGGBBAA, including zero) and a supported cursor value.
 * Inactive fields are ignored. Applies to the owning trigger, even without a
 * separate display configuration. Uses disabled, pressed, hovered, expanded
 * precedence and an independent focus outline. Cursor applies while enabled.
 * Styles are independent of configuration and of expansion state. Call between
 * steps on the owner thread. The setter emits no events and errors preserve the
 * previous style. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_disclosure_set_trigger_style_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_disclosure_trigger_style_v1 *);
enum {
    CUI_BRIDGE_DISCLOSURE_HEADING_NORMAL = 0,
    CUI_BRIDGE_DISCLOSURE_HEADING_EXPANDED,
    CUI_BRIDGE_DISCLOSURE_HEADING_DISABLED
};
enum {
    CUI_BRIDGE_DISCLOSURE_HEADING_BOX = 1u << 0,
    CUI_BRIDGE_DISCLOSURE_HEADING_TYPOGRAPHY = 1u << 1,
    CUI_BRIDGE_DISCLOSURE_HEADING_COLOR = 1u << 2
};
enum {
    CUI_BRIDGE_DISCLOSURE_TITLE_WRAP = 1u << 0,
    CUI_BRIDGE_DISCLOSURE_TITLE_ITALIC = 1u << 1,
    CUI_BRIDGE_DISCLOSURE_TITLE_MONOSPACE = 1u << 2
};
typedef struct {
    uint32_t struct_size, schema_version, fields, reserved;
    float font_size, line_height, letter_spacing;
    uint32_t weight, align, text_flags, title_rgba;
    float width, height, padding, gap, radius, border_width;
    uint32_t background_rgba, border_rgba;
} cui_bridge_disclosure_heading_v1;
/* Copy one heading layer on Accordion (shared), a direct Accordion Item,
 * or Collapsible. NULL or zero fields clears the layer. Exact size, schema 1,
 * reserved 0. Resolve each field normal, expanded, then disabled. At each
 * step an Item overrides its Accordion. BOX replaces the complete trigger
 * box with a vertically centered row. Width -1 fills, 0 fits; height 0 fits.
 * Active dimensions are 0–4096 logical pixels; font_size must be positive.
 * line_height 0 uses natural metrics. Signed letter_spacing is -4096–4096;
 * nonzero requires a capable host. Weight is normal=0 to bold=3, align is
 * left=0, center=1, right=2. WRAP reflows within a bounded width. MONOSPACE
 * selects the host's monospace face where available. Colors are 0xRRGGBBAA,
 * including transparent. Inactive fields are ignored. Independent of trigger
 * feedback, display configuration and queued events. Call between steps on
 * the owner thread. Errors preserve prior settings. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_disclosure_set_heading_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t layer, const cui_bridge_disclosure_heading_v1 *);
enum {
    CUI_BRIDGE_DISCLOSURE_TITLE_HOVERED = 0,
    CUI_BRIDGE_DISCLOSURE_TITLE_FOCUS_VISIBLE,
    CUI_BRIDGE_DISCLOSURE_TITLE_PRESSED
};
/* Optional title refinements for the same node kinds and wire as heading_v1.
 * Only TYPOGRAPHY and COLOR fields are allowed. NULL or zero fields clears
 * the state. Enabled titles apply hover, keyboard focus, then pressed over
 * their normal and expanded styles. Item values override shared per field.
 * Touch applies pressed while held. Reflow follows the resulting text metrics.
 * Call between steps on the owner thread. Errors preserve prior settings. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_disclosure_set_title_state_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t state, const cui_bridge_disclosure_heading_v1 *);
typedef struct {
    uint32_t struct_size, schema_version, reserved[2];
    float thickness, inset_left, inset_right;
    uint32_t color_rgba;
} cui_bridge_disclosure_divider_v1;
/* Copy an Accordion's joined divider. Exact size, schema 1, reserved zero.
 * Dimensions are 0–4096 logical pixels; zero thickness omits the divider.
 * NULL restores the themed divider. The style is dormant until JOINED is
 * enabled. Applies after each complete section except the last. Independent
 * of display configuration and queued events. Call between steps on the
 * owner thread. Errors preserve prior settings. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_disclosure_set_divider_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_disclosure_divider_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_disabled(cui_bridge_app *, cui_bridge_node,
                                                         uint32_t disabled);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_value(cui_bridge_app *, cui_bridge_node,
                                                      double value);
enum {
    CUI_BRIDGE_PROGRESS_IMMEDIATE_V1,
    CUI_BRIDGE_PROGRESS_ANIMATED_V1,
    CUI_BRIDGE_PROGRESS_INDETERMINATE_V1
};
/* Optional linear Progress motion. IMMEDIATE is the default and releases any
 * stored motion. ANIMATED takes duration in [0,60] seconds, zero selects 180ms.
 * Other modes require duration zero. A mode change starts fresh. Updating the
 * duration applies to the next value transition. Both modes follow context
 * reduced motion. Values and mode changes generate no notifications. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_progress_set_motion_v1(cui_bridge_app *,
                                                                   cui_bridge_node, uint32_t mode,
                                                                   float duration_seconds);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_range(cui_bridge_app *, cui_bridge_node,
                                                      double minimum, double maximum, double step);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_checked(cui_bridge_app *, cui_bridge_node,
                                                        uint32_t *out_checked);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_value(cui_bridge_app *, cui_bridge_node,
                                                      double *out_value);
/* Copies editable value and NUL. On CAPACITY, required_capacity receives bytes
 * including NUL and destination is unchanged. Password fields return INVALID_STATE. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_text(cui_bridge_app *, cui_bridge_node,
                                                     char *destination, uint32_t capacity,
                                                     uint32_t *required_capacity);
CUI_BRIDGE_API cui_bridge_status cui_bridge_queue_text(cui_bridge_app *, const char *text_utf8);
/* Set copied detail before the first step on direct Settings fields, including
 * Checkbox and Switch. Settings uses it for search and plain description. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_detail_text(cui_bridge_app *, cui_bridge_node,
                                                            const char *text_utf8);
enum {
    CUI_BRIDGE_SEVERITY_DEFAULT_V1 = 0,
    CUI_BRIDGE_SEVERITY_NEUTRAL_V1 = 1,
    CUI_BRIDGE_SEVERITY_INFO_V1 = 2,
    CUI_BRIDGE_SEVERITY_SUCCESS_V1 = 3,
    CUI_BRIDGE_SEVERITY_WARNING_V1 = 4,
    CUI_BRIDGE_SEVERITY_ERROR_V1 = 5
};
/* Select theme severity paint for an Alert or Bubble. DEFAULT preserves the
 * original informational Alert or filled Bubble. NEUTRAL uses a neutral
 * Alert or muted Bubble. The setter copies the scalar and queues no event.
 * Unknown severities and other node kinds leave the node unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_severity_v1(cui_bridge_app *, cui_bridge_node,
                                                            uint32_t severity);
/* An admitted close of a retained surface also retires its open Dialog,
 * AlertDialog, Sheet and Popover descendants, along with child choice and
 * picker popups. This includes controls in live owned slots. An animated
 * Sheet does this when exit begins. The ancestor reports its ordinary Close
 * and owns focus restoration. Descendants keep their nodes and values. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_open(cui_bridge_app *, cui_bridge_node,
                                                     uint32_t open);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_open(cui_bridge_app *, cui_bridge_node,
                                                     uint32_t *out_open);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_anchor(cui_bridge_app *, cui_bridge_node surface,
                                                       cui_bridge_node anchor);
/* Optional composed layout for retained Dialog and AlertDialog. */
enum {
    CUI_BRIDGE_DIALOG_CENTERED_V1 = 1u << 0,
    CUI_BRIDGE_DIALOG_NO_ESCAPE_DISMISS_V1 = 1u << 1,
    CUI_BRIDGE_DIALOG_NO_OUTSIDE_DISMISS_V1 = 1u << 2,
    CUI_BRIDGE_DIALOG_HIDE_CLOSE_V1 = 1u << 3,
    CUI_BRIDGE_ALERT_DIALOG_SHOW_CLOSE_V1 = 1u << 4,
    CUI_BRIDGE_ALERT_DIALOG_OUTSIDE_DISMISS_V1 = 1u << 5,
    CUI_BRIDGE_DIALOG_DISMISS_REQUESTS_V1 = 1u << 6
};
typedef struct {
    uint32_t flags, reserved;
    float width, height, margin;
} cui_bridge_dialog_config_v1;
typedef enum {
    CUI_BRIDGE_DIALOG_HEADER_V1 = 1,
    CUI_BRIDGE_DIALOG_TITLE_V1,
    CUI_BRIDGE_DIALOG_DESCRIPTION_V1,
    CUI_BRIDGE_DIALOG_CONTENT_V1,
    CUI_BRIDGE_DIALOG_BODY_V1,
    CUI_BRIDGE_DIALOG_FOOTER_V1
} cui_bridge_dialog_slot_v1;
typedef enum {
    CUI_BRIDGE_DIALOG_ACTION_NONE_V1 = 0,
    CUI_BRIDGE_DIALOG_ACTION_CONFIRM_V1,
    CUI_BRIDGE_DIALOG_ACTION_CANCEL_V1,
    CUI_BRIDGE_DIALOG_ACTION_CLOSE_V1
} cui_bridge_dialog_action_v1;
/* Copies a 20-byte v1 record between steps. Dimensions are finite in
 * [0,4096] logical units. Zero selects width 420, automatic height and
 * margin 16. Positive sizes are bounded by the viewport and the panel's
 * minimum height. The default placement is near the top. AlertDialog's
 * close icon and outside dismissal are opt-in. Enable/clear composition
 * while closed. NULL with size 0 clears only after removing named slots.
 * Reconfiguring an already composed dialog is allowed while open. Disabling
 * the owner disables its children and implicit dismiss controls; set_open
 * can still request closure. DISMISS_REQUESTS queues a typed proposal for each
 * admitted built-in or named dismiss activation and keeps the dialog open.
 * Removing an open owner retires it without CLOSE. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dialog_configure_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t config_size, const cui_bridge_dialog_config_v1 *);
/* Between steps, schedule ACCEPTED, CANCELLED or CLOSED for an open composed
 * Dialog or AlertDialog. The next admitted submission closes it with that result
 * and the programmatic REQUEST cause. The last scheduled result wins. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dialog_close_v1(cui_bridge_app *, cui_bridge_node,
                                                            uint32_t result);
enum {
    CUI_BRIDGE_DIALOG_PANEL_BACKGROUND_V1 = 1u << 0,
    CUI_BRIDGE_DIALOG_PANEL_BORDER_V1 = 1u << 1,
    CUI_BRIDGE_DIALOG_PANEL_RADIUS_V1 = 1u << 2,
    CUI_BRIDGE_DIALOG_PANEL_PADDING_V1 = 1u << 3,
    CUI_BRIDGE_DIALOG_PANEL_GAP_V1 = 1u << 4,
    CUI_BRIDGE_DIALOG_PANEL_BORDER_WIDTH_V1 = 1u << 5
};
enum {
    CUI_BRIDGE_DIALOG_SLOT_FOREGROUND_V1 = 1u << 0,
    CUI_BRIDGE_DIALOG_SLOT_FONT_SIZE_V1 = 1u << 1,
    CUI_BRIDGE_DIALOG_SLOT_PADDING_V1 = 1u << 2,
    CUI_BRIDGE_DIALOG_SLOT_GAP_V1 = 1u << 3,
    CUI_BRIDGE_DIALOG_SLOT_ALIGN_X_V1 = 1u << 4,
    CUI_BRIDGE_DIALOG_SLOT_ALIGN_Y_V1 = 1u << 5
};
typedef enum {
    CUI_BRIDGE_DIALOG_ALIGN_START_V1,
    CUI_BRIDGE_DIALOG_ALIGN_CENTER_V1,
    CUI_BRIDGE_DIALOG_ALIGN_END_V1
} cui_bridge_dialog_align_v1;
typedef struct {
    uint32_t fields, foreground_rgba;
    float font_size, padding, gap;
    uint32_t align_x, align_y, reserved;
} cui_bridge_dialog_slot_style_v1;
typedef struct {
    uint32_t panel_fields, background_rgba, border_rgba, reserved;
    float radius, padding, gap, border_width;
    cui_bridge_dialog_slot_style_v1 slots[CUI_BRIDGE_DIALOG_FOOTER_V1]; /* role minus one */
} cui_bridge_dialog_style_v1;
/* Copy a 224-byte refinement on a configured Dialog or AlertDialog, open
 * or closed, between steps. NULL and size 0 restore defaults. Active lengths
 * are finite in [0,4096], with positive font size. Reserved fields must be
 * zero. Numeric colors are 0xRRGGBBAA. Slot text paint affects the built-in
 * Title and Description; authored children keep their own styles. AlertDialog
 * centers its Footer by default unless its X alignment is explicitly set.
 * Failed updates preserve existing style. POPUP shadows are authored separately.
 * Clearing composition discards both style and POPUP shadows. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dialog_set_style_v1(cui_bridge_app *, cui_bridge_node,
                                                                uint32_t style_size,
                                                                const cui_bridge_dialog_style_v1 *);
/* Set a copied backdrop color (0xRRGGBBAA) on a configured Dialog or
 * AlertDialog between steps. use_custom must be 0 (use the default) or 1
 * (use rgba). Alpha zero hides its paint and preserves modal input and close
 * policy. Clearing composition discards the override. Panel and slot style
 * updates are independent. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dialog_set_backdrop_v1(cui_bridge_app *,
                                                                   cui_bridge_node,
                                                                   uint32_t use_custom,
                                                                   uint32_t rgba);
/* Create one container per role on a configured owner. Header, Title,
 * Description and Content precede the scrolling Body. Footer stays below
 * it. Ordinary direct Dialog children share Body in insertion order.
 * Title/Description slots replace the visible text fallback. An AlertDialog
 * without a Footer slot retains its default Confirm and Cancel buttons. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dialog_slot_create_v1(cui_bridge_app *, cui_bridge_node,
                                                                  uint32_t role,
                                                                  const char *key_utf8,
                                                                  cui_bridge_node *out);
/* Mark a Button directly under Footer or a Footer's direct Action-mode
 * ButtonGroup as a typed close action. Activation
 * queues its ordinary Click (with the optional DIALOG_ACTION view), reduces
 * the owner once, then queues the CLOSE result after submission. A group
 * dispatches in input order until the owner closes. NONE restores ordinary
 * Button behavior. Clear every named group role before changing to
 * selection mode. To gate
 * dismissal on application validation, use an ordinary Button and set_open
 * after accepting its event. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_dialog_set_action_v1(cui_bridge_app *, cui_bridge_node,
                                                                 uint32_t action);
typedef enum {
    CUI_BRIDGE_SHEET_LEFT_V1 = 0,
    CUI_BRIDGE_SHEET_RIGHT_V1,
    CUI_BRIDGE_SHEET_TOP_V1,
    CUI_BRIDGE_SHEET_BOTTOM_V1
} cui_bridge_sheet_edge_v1;
enum {
    CUI_BRIDGE_SHEET_NO_RESIZE_V1 = 1u << 0,
    CUI_BRIDGE_SHEET_HIDE_CLOSE_V1 = 1u << 1,
    CUI_BRIDGE_SHEET_NO_ESCAPE_DISMISS_V1 = 1u << 2,
    CUI_BRIDGE_SHEET_NO_OUTSIDE_DISMISS_V1 = 1u << 3,
    CUI_BRIDGE_SHEET_REDUCED_MOTION_V1 = 1u << 4,
    CUI_BRIDGE_SHEET_NONMODAL_V1 = 1u << 5,
    CUI_BRIDGE_SHEET_DISMISS_REQUESTS_V1 = 1u << 6,
    /* Keep keyboard focus in the Sheet with outside pointer actions enabled.
     * Mutually exclusive with NONMODAL. Both omit the backdrop. */
    CUI_BRIDGE_SHEET_TRAP_FOCUS_V1 = 1u << 7
};
typedef struct {
    uint32_t edge, flags;
    float thickness;         /* Logical pixels, 0 uses the Surface default. */
    float animation_seconds; /* [0, 10], with 0 disabling entry and exit motion. */
} cui_bridge_sheet_config_v1;
/* Closed Sheet only. Copies the record and clears any previous drag size.
 * Thickness is finite in [0, 4096] and sets width for left/right, height for
 * top/bottom. Pass (0, NULL) for the legacy left-edge, immediate Sheet.
 * Invalid calls preserve the previous configuration. The ordinary queued
 * CLOSE reports completion after any exit animation. get_open stays true
 * during exit, and set_open(..., 1) can reverse it. NONMODAL keeps the app
 * interactive outside the Sheet and omits the backdrop and outside dismissal.
 * DISMISS_REQUESTS keeps the Sheet open and queues typed-only proposals for
 * eligible built-in dismissal inputs. Use the wide collection poll. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_sheet_configure_v1(cui_bridge_app *, cui_bridge_node,
                                                               uint32_t config_size,
                                                               const cui_bridge_sheet_config_v1 *);
/* Schedule an explicit result on an open Sheet between steps. The last
 * pending result wins. The owner close bypasses dismissal requests and
 * reports ordinary Close on completion. A closed or exiting Sheet fails. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_sheet_close_v1(cui_bridge_app *, cui_bridge_node,
                                                           uint32_t result);
enum {
    CUI_BRIDGE_SHEET_BACKGROUND_V1 = 1u << 0,
    CUI_BRIDGE_SHEET_FOREGROUND_V1 = 1u << 1,
    CUI_BRIDGE_SHEET_BORDER_V1 = 1u << 2,
    CUI_BRIDGE_SHEET_BORDER_WIDTH_V1 = 1u << 3,
    CUI_BRIDGE_SHEET_RADIUS_V1 = 1u << 4,
    CUI_BRIDGE_SHEET_PADDING_V1 = 1u << 5,
    CUI_BRIDGE_SHEET_GAP_V1 = 1u << 6,
    CUI_BRIDGE_SHEET_BACKDROP_V1 = 1u << 7
};
typedef struct {
    uint32_t fields, background_rgba, foreground_rgba, border_rgba, backdrop_rgba;
    float border_width, radius, padding, gap;
} cui_bridge_sheet_style_v1;
/* Copies selected Sheet paint and layout fields between steps, including while
 * open. Active dimensions must be finite in [0, 4096]. Pass (0, NULL) to restore
 * theme defaults. Zero backdrop alpha preserves modal input and dismissal.
 * For a panel shadow use the conditional CUI_BRIDGE_SHADOW_POPUP target. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_sheet_set_style_v1(cui_bridge_app *, cui_bridge_node,
                                                               uint32_t style_size,
                                                               const cui_bridge_sheet_style_v1 *);
typedef struct {
    float top, right, bottom, left;
} cui_bridge_sheet_insets_v1;
/* Copy inset distances in logical pixels [0, 4096] between steps. This may
 * change while open. Pass (0, NULL) to clear the insets. The backdrop keeps
 * covering the app viewport and the Sheet keeps its existing close policy. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_sheet_set_insets_v1(cui_bridge_app *, cui_bridge_node,
                                                                uint32_t insets_size,
                                                                const cui_bridge_sheet_insets_v1 *);
/* Create the Sheet's one fixed-footer Row. Other direct children remain in
 * the scrolling body. The empty Row reserves no space. Use ordinary retained
 * children and removal. A footer Button queues Click and the app can request
 * close after validating it. The Sheet queues its usual completed Close.
 * cui_bridge_set_disabled on the Row makes its children inert and retires
 * their open popups silently on the next step. Layout and values persist. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_sheet_footer_create_v1(cui_bridge_app *,
                                                                   cui_bridge_node sheet,
                                                                   const char *key_utf8,
                                                                   cui_bridge_node *out_footer);
/* Create the Sheet's one fixed-header Row. Its children replace the visible
 * title, before the built-in Close and the scrolling body. The Sheet's text
 * remains its accessible name. An empty Row falls back to the text title.
 * The Row accepts cui_bridge_set_disabled just like the fixed footer. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_sheet_header_create_v1(cui_bridge_app *,
                                                                   cui_bridge_node sheet,
                                                                   const char *key_utf8,
                                                                   cui_bridge_node *out_header);
/* Positions name the Popover's own anchor. Top opens below its trigger,
 * Bottom above, LeftCenter to the right, and RightCenter to the left. */
typedef enum {
    CUI_BRIDGE_POPOVER_TOP_LEFT_V1 = 0,
    CUI_BRIDGE_POPOVER_TOP_CENTER_V1,
    CUI_BRIDGE_POPOVER_TOP_RIGHT_V1,
    CUI_BRIDGE_POPOVER_BOTTOM_LEFT_V1,
    CUI_BRIDGE_POPOVER_BOTTOM_CENTER_V1,
    CUI_BRIDGE_POPOVER_BOTTOM_RIGHT_V1,
    CUI_BRIDGE_POPOVER_LEFT_CENTER_V1,
    CUI_BRIDGE_POPOVER_RIGHT_CENTER_V1
} cui_bridge_popover_anchor_v1;
enum {
    CUI_BRIDGE_POPOVER_ARROW_V1 = 1u << 0,
    CUI_BRIDGE_POPOVER_HIDE_CLOSE_V1 = 1u << 1,
    CUI_BRIDGE_POPOVER_KEEP_POINTER_FOCUS_V1 = 1u << 2,
    CUI_BRIDGE_POPOVER_FOCUS_CONTENT_V1 = 1u << 3,
    CUI_BRIDGE_POPOVER_NO_ESCAPE_DISMISS_V1 = 1u << 4,
    CUI_BRIDGE_POPOVER_NO_OUTSIDE_DISMISS_V1 = 1u << 5,
    CUI_BRIDGE_POPOVER_CUSTOM_OFFSET_V1 = 1u << 6,
    CUI_BRIDGE_POPOVER_SECONDARY_TRIGGER_V1 = 1u << 7,
    CUI_BRIDGE_POPOVER_DISMISS_REQUESTS_V1 = 1u << 8
};
typedef struct {
    uint32_t anchor, flags;
    float width, height, margin, offset, reference_rem;
    uint32_t reserved;
} cui_bridge_popover_config_v1;
/* Opt into anchor placement and the Popover theme surface. Copies an exact
 * 32-byte v1 record. NULL with size 0 restores legacy presentation. Call
 * between steps on the owner thread. Errors preserve prior settings.
 * Width, height and margin are finite in [0,4096]. Zero width/height select
 * 420/260. Rem in [0,256], zero selects 16. Signed gap is in [-4096,4096]
 * and must be zero unless CUSTOM_OFFSET is enabled. The default gap is rem/4.
 * Use set_anchor and set_open as before. The first visible frame requires
 * a completed positive anchor rectangle. Changed anchor bounds schedule a
 * follow-up. A hidden anchor can omit paint without changing open status.
 * FOCUS_CONTENT requests first enabled body Tab stop on initial admission.
 * KEEP_POINTER_FOCUS preserves focus on an accepted outside primary press.
 * Escape and explicit close retain trigger restoration and the queued CLOSE
 * contract. Removing the node discards the panel and restores the trigger
 * if its body owned focus. Removal does not queue CLOSE. An admitted panel
 * links its trigger in the current semantics.
 * SECONDARY_TRIGGER toggles on a routed secondary press over the enabled
 * anchor. At most one toggle per anchor per step; the first eligible Popover
 * in retained node-slot order claims a shared trigger. The next frame presents
 * the open panel or queues the usual CLOSE (closed) result. Primary, touch,
 * keyboard and accessibility activation are still handled by the application.
 * The option is available with cui_bridge_queue_pointer_button_v1.
 * DISMISS_REQUESTS queues proposals for enabled Close, Escape, outside press
 * and the optional secondary trigger while open. It leaves the panel open.
 * The owner can accept after step with set_open(0), which applies the usual
 * explicit close and focus policy. Removing the anchor still closes. The
 * secondary trigger still opens a closed panel. Negotiate POPOVER_DISMISS
 * when polling. The bounds query fails while the panel is omitted. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_popover_configure_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t config_size, const cui_bridge_popover_config_v1 *);
enum {
    CUI_BRIDGE_POPOVER_STYLE_AUTO_V1 = 0,
    CUI_BRIDGE_POPOVER_STYLE_LEGACY_V1,
    CUI_BRIDGE_POPOVER_STYLE_THEMED_V1,
    CUI_BRIDGE_POPOVER_STYLE_BARE_V1
};
enum {
    CUI_BRIDGE_POPOVER_FILL_V1 = 1u << 0,
    CUI_BRIDGE_POPOVER_TITLE_COLOR_V1 = 1u << 1,
    CUI_BRIDGE_POPOVER_RADIUS_V1 = 1u << 2,
    CUI_BRIDGE_POPOVER_PADDING_V1 = 1u << 3,
    CUI_BRIDGE_POPOVER_BORDER_V1 = 1u << 4
};
typedef struct {
    uint32_t appearance, flags, fill_rgba, title_rgba, border_rgba;
    float radius, padding, border_width;
} cui_bridge_popover_style_v1;
/* Copies panel appearance. AUTO follows the placement default. Active
 * lengths are finite in [0,4096] and colors are 0xRRGGBBAA. Title color
 * applies to the built-in title. Use POPUP for shadows. NULL with size 0
 * restores default appearance. Neither operation changes placement,
 * focus, open state or pending events. Call between steps on the owner
 * thread. Errors preserve the previous style. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_popover_set_style_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t style_size, const cui_bridge_popover_style_v1 *);
enum {
    CUI_BRIDGE_HOVER_CARD_ANCHORED_V1 = 1u << 0,
    CUI_BRIDGE_HOVER_CARD_FOCUS_SCOPE_V1 = 1u << 1,
    CUI_BRIDGE_HOVER_CARD_RELATIONSHIP_V1 = 1u << 2,
    CUI_BRIDGE_HOVER_CARD_TAP_TOGGLE_V1 = 1u << 3,
    CUI_BRIDGE_HOVER_CARD_OUTSIDE_TAP_V1 = 1u << 4,
    CUI_BRIDGE_HOVER_CARD_RAW_RELEASE_V1 = 1u << 5,
    CUI_BRIDGE_HOVER_CARD_ROUTED_ESCAPE_V1 = 1u << 6
};
typedef struct {
    uint32_t flags, anchor; /* CUI_BRIDGE_POPOVER_* anchor, zero in automatic placement. */
    float width, height, max_height, gap;
    float open_delay, close_delay; /* Finite nonnegative seconds. Zero opens/closes immediately. */
    cui_bridge_popover_style_v1 panel; /* TITLE_COLOR supplies a scoped child text default. */
} cui_bridge_hover_card_config_v1;
/* Copy a 64-byte desktop HoverCard configuration between steps. NULL with
 * size 0 restores the original behavior. Invalid updates preserve the record.
 * Default width is 240. Zero height fits the body, with an optional max_height.
 * Dimensions are in [0,4096]. An anchored gap may be signed in [-4096,4096].
 * Automatic placement accepts a nonnegative gap in [0,4096].
 * Set the anchor separately and submit it before the card for focus scope and
 * semantic relationship. A scope keeps the open card up while a child owns
 * focus and returns focus to an eligible anchor when the card closes. Tab can
 * leave the scope. TAP_TOGGLE requires a Button anchor submitted before the
 * card. At least one accepted Button activation in the step toggles once
 * from entry-open. Each Button Click retains its usual queue behavior.
 * Tap mode ignores hover, focus and delays. Select at most one outside policy.
 * OUTSIDE_TAP requires a matched primary outside tap with less than 8 logical
 * pixels of movement. RAW_RELEASE accepts an unconsumed primary release outside
 * the prior panel. Submit after relevant input consumers. Neither policy captures
 * or consumes input. Disabled and Escape close. ROUTED_ESCAPE requires
 * FOCUS_SCOPE and observes only unconsumed, non-repeated Escape addressed to
 * the card outside IME/character input. Configuration and anchor changes
 * clear pending contact. The existing Change reports applied open/closed state.
 * Configuration and removal queue no event. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_hover_card_configure_v1(cui_bridge_app *, cui_bridge_node, uint32_t config_size,
                                   const cui_bridge_hover_card_config_v1 *);
enum {
    CUI_BRIDGE_MESSAGE_AVATAR_V1 = 1,
    CUI_BRIDGE_MESSAGE_HEADER_V1,
    CUI_BRIDGE_MESSAGE_BODY_V1,
    CUI_BRIDGE_MESSAGE_FOOTER_V1
};
enum { CUI_BRIDGE_MESSAGE_START_V1, CUI_BRIDGE_MESSAGE_END_V1 };
enum {
    CUI_BRIDGE_MESSAGE_FILLED_V1,
    CUI_BRIDGE_MESSAGE_SECONDARY_V1,
    CUI_BRIDGE_MESSAGE_MUTED_V1,
    CUI_BRIDGE_MESSAGE_TINTED_V1,
    CUI_BRIDGE_MESSAGE_OUTLINE_V1,
    CUI_BRIDGE_MESSAGE_GHOST_V1,
    CUI_BRIDGE_MESSAGE_DESTRUCTIVE_V1,
    CUI_BRIDGE_MESSAGE_INFO_V1,
    CUI_BRIDGE_MESSAGE_SUCCESS_V1,
    CUI_BRIDGE_MESSAGE_WARNING_V1,
    CUI_BRIDGE_MESSAGE_ERROR_V1,
    CUI_BRIDGE_MESSAGE_PLAIN_V1
};
enum {
    CUI_BRIDGE_MESSAGE_INSET_DEFAULT_V1,
    CUI_BRIDGE_MESSAGE_INSET_ON_V1,
    CUI_BRIDGE_MESSAGE_INSET_OFF_V1
};
enum { CUI_BRIDGE_MESSAGE_LIST_ITEM_V1 = 1u << 0 };
typedef struct {
    uint32_t flags, alignment, body, header_inset, footer_inset;
    float max_body_width, avatar_width;
} cui_bridge_message_style_v1;
/* Copies a style for Message. NULL with size 0 resets to the default style.
 * Widths are in logical pixels. Body cap [0,4096], avatar reserve [0,512].
 * Zero uses the available body width or a 40px avatar reserve respectively.
 * LIST_ITEM exposes a passive semantic item with the Message text or key.
 * Standalone width uses set_visual_size. MessageScroller supplies its row width.
 * Calls are silent and invalid updates leave existing styles and slots intact. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_set_style_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t style_size, const cui_bridge_message_style_v1 *);
/* Mount a normal Column in one named Message slot. One live slot per role.
 * Its children retain their ordinary events and focus. Disabling the Message
 * disables interaction in its slots. Empty or removed
 * Header and Body restore the Message detail and text. Avatar and Footer
 * are optional. Removing a slot removes its subtree. MessageScroller accepts
 * either Message or legacy Item rows within its existing 64-row bound. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_slot_create_v1(cui_bridge_app *,
                                                                   cui_bridge_node, uint32_t role,
                                                                   const char *key_utf8,
                                                                   cui_bridge_node *out_slot);

/* Opt in before first submission. After enabling, ordinary append and removal
 * preserve the first visible surviving row and its offset, within viewport
 * limits. Removing the anchor selects the next row or the preceding last row.
 * A tail-following reader keeps following. Repeated enable calls are safe. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_message_scroller_enable_anchor_edits_v1(cui_bridge_app *, cui_bridge_node scroller);
/* Anchor mode only. The reference must be a direct live row of the scroller.
 * New rows may be Message or Item, within the shared 64-row capacity. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_scroller_insert_row_v1(
    cui_bridge_app *, cui_bridge_node scroller, cui_bridge_node before, cui_bridge_kind kind,
    const char *key_utf8, cui_bridge_node *out_row);
/* Anchor mode only. Move a live direct row before another or pass an all-zero
 * destination to append. Before self or the current successor is a no-op.
 * Preserves row and descendant handles, measurements and the reader's anchor or
 * tail following within scroll limits. Calls run between steps and are silent.
 * The next submission retains normal scroll Change delivery. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_scroller_move_row_v1(cui_bridge_app *,
                                                                         cui_bridge_node scroller,
                                                                         cui_bridge_node row,
                                                                         cui_bridge_node before);
typedef struct {
    uint32_t kind; /* CUI_BRIDGE_MESSAGE or CUI_BRIDGE_ITEM */
    const char *key_utf8, *text_utf8, *detail_utf8;
} cui_bridge_message_scroller_row_v1;
/* Anchor mode only. Replace [first, past_last) in pre-edit order. Either
 * boundary can be all-zero to name the end. Equal boundaries insert.
 * Pass sizeof(cui_bridge_message_scroller_row_v1) as row_size. For deletion
 * only, pass count 0 and NULL arrays. Otherwise out_rows has count entries.
 * Copies a nonempty key and optional text/detail (NULL means empty). Keys
 * must be unique among the final live nodes. Removed handles become stale.
 * Surviving rows and children retain their handles. On any failure the tree,
 * viewport and out_rows stay unchanged. Call between steps. No edit event is
 * emitted. Usual scroll Change delivery continues on the next submission. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_scroller_splice_rows_v1(
    cui_bridge_app *, cui_bridge_node scroller, cui_bridge_node first, cui_bridge_node past_last,
    uint32_t row_size, const cui_bridge_message_scroller_row_v1 *rows, uint32_t count,
    cui_bridge_node *out_rows);
enum { CUI_BRIDGE_MESSAGE_JUMP_HIDDEN_V1 = 1u << 0 };
typedef struct {
    uint32_t flags, focus_mode;
    float width, height, font_size;
    char text[96], label[96], icon_key[64];
} cui_bridge_message_jump_v1;
/* Customize the built-in jump Button. Zero geometry inherits the current
 * defaults. text is visible, label is accessible ("Jump to latest" when
 * empty), and icon_key optionally names embedded artwork. Strings must be
 * terminated UTF-8. Focus uses CUI_BRIDGE_BUTTON_FOCUS_*_V1. NULL with size
 * zero clears this descriptor. Jump paint, brushes and cursor are independent.
 * Calls copy inputs, preserve existing options on failure and emit no events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_scroller_configure_jump_v1(
    cui_bridge_app *, cui_bridge_node scroller, uint32_t config_size,
    const cui_bridge_message_jump_v1 *);
/* Anchor mode only. Scroll to the direct row, or pass a zero handle to follow
 * the latest messages. Works before the first step after enabling. Calls
 * do not dispatch. The next frame retains normal scroll Change delivery. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_scroller_scroll_to_v1(cui_bridge_app *,
                                                                          cui_bridge_node scroller,
                                                                          cui_bridge_node row);
/* Opt into applied CHANGE snapshots on the shared FIFO. Pass 0 or 1. Poll
 * COLLECTION_MESSAGE_SCROLL_V2. The final submission reports up to one record;
 * following-only records are skipped by legacy and unnegotiated polls. Offset
 * changes retain their ordinary scalar projection. Queued records stay valid. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_scroller_set_scroll_notifications_v1(
    cui_bridge_app *, cui_bridge_node scroller, uint32_t enabled);
/* Last submitted following policy, initially 1. Mutations between steps do
 * not change this snapshot until submission. A read never drains the FIFO. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_scroller_get_following_v1(
    cui_bridge_app *, cui_bridge_node scroller, uint32_t *following);

/* Ordinary non-root Rows and Columns accept positive logical dimensions,
 * zero to fit content and -1 to grow on either axis. A responsive parent
 * assigns its direct panes' widths. A growing layout inside a definite
 * column passes its width to its children during submission. A definite Row
 * can divide its remaining width after padding and gaps equally among growing
 * Rows, Columns, Labels, TextViews, Settings, Charts, Commands, Forms,
 * InputGroups, Trees, DescriptionLists, Pagination, Tables and DataTables.
 * Fixed layout siblings, Labels, standard Buttons and fitting containers of
 * these controls supply known widths.
 * When content-sized siblings fit, their current widths are measured before
 * submission. Growing panes with zero allocated width are omitted.
 * The named Body of a composed Dialog or AlertDialog and the Header, Footer
 * and Empty of a retained Command also accept layout sizes. Width -1
 * follows the current panel or palette width after the slot insets.
 * Other component-owned slot roots use their component's sizing policy.
 * Command, Form, Settings, TextView, Table and DataTable accept width -1. TextView
 * reflows in the current frame inside a definite-width column, such as a
 * responsive pane.
 * Zero retains component defaults. TextView defaults to 360 by 200.
 * TextView height -1 fills the inner height of a definite Row or shares
 * the remaining height of a definite Column with measurable siblings.
 * An ordinary filling Row above a growing Textarea passes its final height
 * to supported filling viewports at fixed or resolvable shared widths.
 * Unresolved height uses 200. A definite zero height omits the document
 * and ends active gestures while preserving its selection and scroll offsets.
 * Table and DataTable width -1 use the definite column's inner width or their
 * share in a definite Row, up to
 * CUI_TABLE_GRID_MAX_WIDTH_V1. An unresolved allocation uses its 480-pixel
 * default. A definite zero inner width omits the component from that frame.
 * The selected grid policy can still expand a static Table to fit column
 * minima. DataTable keeps its authored column widths and scrolls its viewport.
 * DataTable height -1 fills the inner height of a definite Row or shares
 * the remaining height of a definite Column with measurable siblings.
 * The allocation includes headings and the optional summary. A grid with
 * less than one logical pixel left for its scrolling body keeps its flow
 * allocation and omits interactive content for that frame. Selection and
 * scroll offsets survive the omission. Positive height sizes the body
 * alone. Zero or unresolved height uses the 240-pixel body default.
 * A single filling DataTable before an auto-growing Textarea in an ordinary
 * definite Column updates its viewport and row requests on the edit frame.
 * DescriptionList accepts a fixed width or 0/-1 to fill. Its height is
 * intrinsic, so pass zero for height. Default labels narrow with the cells
 * at a definite width. A definite zero width omits the list for the frame.
 * Settings height -1 fills a definite Row or shares the remaining height of
 * a definite Column with measurable siblings. Zero or unresolved height uses
 * the window height minus the standard root insets. A definite zero allocation
 * omits the pane and dismisses its popups, preserving fields, selection and scroll.
 * A single filling Settings pane before an auto-growing Textarea in an ordinary
 * definite Column fits its navigation, page and scrollbars on the edit frame.
 * Form width -1 uses the current definite column or Row allocation, or its
 * 480-pixel default if unresolved. A definite zero width omits that frame.
 * InputGroup width -1 fits the current definite column or Row allocation.
 * Its default width is 280 if unresolved. Available widths of two logical
 * units or less omit the field and its addons for that frame.
 * Tree width -1 fits the current definite column or Row allocation, or uses
 * the 240-pixel default if unresolved. A definite zero width omits that frame.
 * Tree and MessageScroller height -1 fill a definite Row or share the height
 * left by measurable fixed siblings in a definite Column. Zero or unresolved
 * height uses 200. A definite zero allocation omits the viewport and retires
 * active drags. Tree preserves selection and pending reveals. MessageScroller
 * preserves history and the following policy. Scroll offsets are clamped
 * against the viewport when it returns.
 * A single filling Tree before an auto-growing Textarea in an ordinary
 * definite Column updates its rows, scroll range and visible Item reveals
 * on the edit frame.
 * A single filling MessageScroller in that layout updates its clipped rows,
 * scrollbar and jump position on the edit frame. It follows the tail or
 * preserves the reading position within the new scroll limits.
 * VirtualList and Scrollable width -1 fill a definite Column or allocated
 * Row share. Height -1 fills a definite Row or shares the remaining height
 * of a definite Column with measurable fixed siblings. A definite zero
 * allocation omits the viewport and ends scrollbar drags. Scroll offsets
 * and the virtual model are preserved. Zero or unresolved fill uses 300 by
 * 160 for VirtualList and 200 by 100 for Scrollable. In Scrollable fill
 * mode, zero content extents use the inner viewport dimensions on their
 * respective axes. Width fill also fits an omitted vertical content extent.
 * Message and MessageScroller width -1 use the inner width of a definite
 * Column or their share in a definite Row. A definite zero width omits the
 * pane. MessageScroller ends an active scrollbar drag and keeps its history.
 * Width zero or unresolved fill uses 300 for Message and 320 for
 * MessageScroller. Message height is intrinsic. Messages inside a scroller
 * use its inner row width.
 * Chart width -1 fits the current definite allocation up to 512 logical
 * pixels, or uses 320 if unresolved. The raster rounds width up to a full pixel.
 * A definite zero width omits the chart for that frame. A narrow Sankey can
 * omit its node labels or its entire graph until the allocation grows.
 * Positive Chart dimensions keep the existing 512-pixel limit per axis.
 * Height zero keeps the 200-pixel default. Chart height must be nonnegative.
 * Dock accepts -1 on either axis. A root Row or Column can resolve the
 * allocation immediately when its other in-flow children have known sizes.
 * A filling Dock with a known width uses the edit frame's height for tabs
 * and nested splits when a trailing Textarea grows in a definite Column.
 * Divider geometry and accessible ranges use the same pane sizes.
 * A measured container can require a follow-up frame. Positive Dock sizes
 * fix that axis and zero keeps its window-based default.
 * Sidebar height -1 fills a definite Row or shares the remaining height of
 * a definite Column. An intrinsic parent uses measured layout. A zero
 * allocation omits the controls and preserves selection. Height zero keeps
 * the 320-pixel default. Expanded and compact widths follow the usual policy.
 * A single filling Sidebar before an auto-growing Textarea in an ordinary
 * definite Column fits its body, scrollbar and pinned footer on the edit frame.
 * Combobox accepts an explicit query width and height in logical pixels. Its
 * suggestion panel can widen to match the query, within the viewport.
 * The ordinary Slider accepts a positive width, -1 to fill a definite
 * Column or allocated Row share, or zero to reset. Pass zero for height.
 * Notification slots fit the Slider to the current width and treat a
 * positive width as its cap.
 * Ordinary NumberInput accepts width -1 in a definite Column or allocated
 * Row share, or a positive width in logical pixels. Pass zero for height.
 * Width zero restores automatic sizing. Notification slots fit NumberInput
 * to the current width and treat a positive width as its cap. Settings
 * manages its own fields.
 * Linear Progress accepts positive width and height in logical pixels.
 * Width -1 fills a definite Column or allocated Row share. Unresolved width
 * falls back to 160. A definite zero allocation omits the bar for that
 * frame. Width zero restores 160. Height zero uses the selected design size.
 * Pagination width -1 uses a definite Column or allocated Row share. A
 * positive width fixes the pager's width. Whole controls wrap at that width
 * or the smaller positive V1 available_width, with overflow clipped to the
 * pager. Width zero or unresolved fill uses the original V1 sizing policy.
 * A definite zero allocation omits the pager. Pass zero for height.
 * Resizable width -1 fills a definite Column or allocated Row share.
 * Height -1 fills the height allocated by a definite Column or Row.
 * Zero or unresolved fill uses 420 for width and 160 for height. A definite
 * zero allocation on either axis hides the split and ends an active drag
 * while preserving pane sizes. Inside a Resizable Item, height-filling
 * children share the space below the wrapped title and fixed siblings.
 * A single filling Resizable before an auto-growing Textarea in an ordinary
 * definite Column fits its panes and divider on the edit frame. A filling
 * TextView can follow the pane height directly or inside a plain Column.
 * GroupBox width -1 fills a definite Column or allocated Row share.
 * Content uses the current width minus theme padding. An unresolved allocation
 * uses ordinary grow layout. A definite zero allocation omits the GroupBox and
 * its children for that frame. Zero width still sizes to content.
 * Empty width -1 fills a definite Column or allocated Row share. Zero or
 * unresolved width fits the title, description and padding. A definite zero
 * allocation omits the card. The text determines height, so pass zero for it.
 * In a Dock toolbar or keyed DataTable body cell, Menu accepts trigger width
 * and height. For DropdownButton in those containers, set the combined width
 * of both halves and pass zero for height. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_visual_size(cui_bridge_app *, cui_bridge_node,
                                                            float width, float height);
#define CUI_BRIDGE_FORM_LAYOUT_V1 1u
typedef struct {
    uint32_t struct_size, schema_version;
    float label_width, inline_min_width;
} cui_bridge_form_layout_v1;
/* Place labels beside controls at or above inline_min_width logical pixels
 * of Form width. Below it, place labels above controls. Pass
 * 0 < label_width < inline_min_width <= 4096. The threshold includes the
 * label lane, gap, and room for the controls. Use width -1 in the visual-size
 * setter to resolve it against a definite padded Column or responsive pane.
 * This copies the descriptor on the owner thread between steps. NULL
 * restores always-stacked labels. Layout changes emit no events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_form_configure_layout_v1(
    cui_bridge_app *, cui_bridge_node form, const cui_bridge_form_layout_v1 *);
/* Optional Carousel operation. Item must be a direct child of a Carousel.
 * Basis is a finite fraction in [0,1]. Zero restores the full-viewport extent.
 * Setting any valid basis clears content sizing on that Item.
 * With any positive basis, an unset or zero Carousel visual width grows to the
 * layout allocation. An explicit positive width still fixes the viewport.
 * This changes layout only and never queues a selection event. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_carousel_slide_basis_v1(cui_bridge_app *,
                                                                        cui_bridge_node item,
                                                                        float basis);
/* Optional retained content sizing for a direct Carousel Item. Set enabled
 * to 1 to replace its basis with the measured in-flow content extent, or 0
 * to disable content sizing. Disabling an already non-fit Item preserves its
 * basis. The bridge owns measurement storage. An auto-width Carousel with a
 * fitted Item grows to the layout allocation. A measured extent is applied
 * on a follow-up frame. Selection is preserved and no event is queued. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_carousel_slide_fit_v1(cui_bridge_app *,
                                                                      cui_bridge_node item,
                                                                      uint32_t enabled);
/* Navigate from application-owned controls using the Carousel's last laid out
 * snap geometry (0 previous, 1 next). Both calls return OK and a zero handle
 * for an unavailable direction, disabled/omitted Carousel, or until it has
 * rendered its current slide order, axis and looping policy. In-flow size
 * changes take effect after the corresponding layout has been submitted.
 * A pending programmatic selection uses the same geometry on this path.
 * Adjacent is read-only. Step updates selection and queues one existing
 * Carousel change with a copied Item handle and the geometry frame sequence.
 * No callback runs inside these calls. On error, including a full event queue,
 * Step leaves selection, event queue and the output unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_carousel_adjacent_v1(cui_bridge_app *,
                                                                 cui_bridge_node carousel,
                                                                 uint32_t next,
                                                                 cui_bridge_node *out_item);
CUI_BRIDGE_API cui_bridge_status cui_bridge_carousel_step_v1(cui_bridge_app *,
                                                             cui_bridge_node carousel,
                                                             uint32_t next,
                                                             cui_bridge_node *out_item);
enum { CUI_BRIDGE_CAROUSEL_HORIZONTAL, CUI_BRIDGE_CAROUSEL_VERTICAL };
/* Optional Carousel axis operation. Horizontal is the default. An axis change
 * takes effect on the next submission, cancels active Carousel gestures and
 * preserves selection without emitting an event. Vertical slide basis uses
 * the visual height (200 logical pixels when unset). */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_carousel_axis_v1(cui_bridge_app *,
                                                                 cui_bridge_node carousel,
                                                                 uint32_t axis);
/* Optional Carousel looping operation. Zero disables looping (the default);
 * any nonzero value enables wrapping when the track spans the viewport and
 * contains multiple slides. Short tracks remain finite. Changes apply on the
 * next submission, end active gestures and preserve selection without events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_carousel_looping_v1(cui_bridge_app *,
                                                                    cui_bridge_node carousel,
                                                                    uint32_t looping);
enum { CUI_BRIDGE_CAROUSEL_ARROWS_V1 = 1u << 0, CUI_BRIDGE_CAROUSEL_PAGINATION_V1 = 1u << 1 };
/* Combine the requested control groups. Zero (the default) omits both.
 * Controls are rendered below the viewport and inherit Carousel disabled
 * state. Updates take effect on the next submission without changing
 * selection or emitting an event. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_carousel_controls_v1(cui_bridge_app *,
                                                                     cui_bridge_node carousel,
                                                                     uint32_t mask);
/* Configure both control groups using CUI_BRIDGE_SIZE_* values. INHERIT
 * restores 32px arrows or 24px markers. Named sizes use the shared control
 * height for square buttons, capped at the viewport width. Controls reflow
 * as needed. Configuration preserves selection and emits no events. Either
 * invalid size leaves both settings intact. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_carousel_control_sizes_v1(cui_bridge_app *,
                                                                          cui_bridge_node carousel,
                                                                          uint32_t arrows,
                                                                          uint32_t pagination);
enum {
    CUI_BRIDGE_CAROUSEL_SLOT_PREVIOUS_V1 = 1,
    CUI_BRIDGE_CAROUSEL_SLOT_NEXT_V1,
    CUI_BRIDGE_CAROUSEL_SLOT_MARKER_V1
};
/* Create a passive content row. Previous/Next belong to a Carousel, and a
 * Marker belongs to a direct slide Item. One slot per owner and role. Keys
 * follow ordinary node ownership and uniqueness. Set its text to override
 * the button's accessible name; empty uses the default. Allowed descendants
 * are Row, Column, Label, Badge, Avatar, Kbd, Tag, Icon and Image. Contents
 * paint within the built-in control's bounds. Empty slots keep built-in
 * artwork. Slots render only when their control group is enabled. Removing
 * a slot restores the built-in presentation. Activation still belongs to
 * the control, and selection still reports the slide handle. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_carousel_slot_create_v1(cui_bridge_app *,
                                                                    cui_bridge_node owner,
                                                                    uint32_t role,
                                                                    const char *key_utf8,
                                                                    cui_bridge_node *out_slot);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_total(cui_bridge_app *, cui_bridge_node,
                                                      uint32_t total);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_step_status(cui_bridge_app *, cui_bridge_node item,
                                                            uint32_t status);
/* Attachment progress passed via set_value is a fraction in [0,1]. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_attachment_status(
    cui_bridge_app *, cui_bridge_node attachment, cui_bridge_attachment_status status);
enum {
    CUI_BRIDGE_ATTACHMENT_VERTICAL_V1 = 1u << 0,
    CUI_BRIDGE_ATTACHMENT_MEDIA_V1 = 1u << 1,
    CUI_BRIDGE_ATTACHMENT_INDETERMINATE_V1 = 1u << 2,
    CUI_BRIDGE_ATTACHMENT_TITLE_STATUS_V1 = 1u << 3,
    CUI_BRIDGE_ATTACHMENT_DESCRIPTION_STATUS_V1 = 1u << 4
};
enum {
    CUI_BRIDGE_ATTACHMENT_TEXT_STYLE_V1 = 1u << 0,
    CUI_BRIDGE_ATTACHMENT_TEXT_COLOR_V1 = 1u << 1,
    CUI_BRIDGE_ATTACHMENT_TEXT_ITALIC_V1 = 1u << 2,
    CUI_BRIDGE_ATTACHMENT_TEXT_MONOSPACE_V1 = 1u << 3
};
typedef struct {
    uint32_t flags, weight;
    float font_size, letter_spacing;
    uint32_t color_rgba, reserved;
} cui_bridge_attachment_text_v1;
typedef struct {
    uint32_t struct_size, schema_version, flags, reserved;
    float media_aspect;
    uint32_t title_status, description_status, reserved2;
    cui_bridge_attachment_text_v1 title, description;
} cui_bridge_attachment_config_v1;
/* Copy the Attachment presentation. Exact struct_size, schema 1, reserved zero.
 * A non-NULL record opts into one-line ellipsis with full semantic labels. It
 * requires CR/LF-free title and detail, including subsequent text updates.
 * Empty labels are omitted. Width comes from the existing visual-size setter
 * and named sizes from the design-size setter. MEDIA keeps a preview slot even
 * when no pixels are installed. Vertical media aspect 0 is square; nonzero
 * is width/height (1/16 through 16). Indeterminate applies during Uploading.
 * Child statuses inherit unless their flags are set. Title/detail font size 0
 * inherits, otherwise set logical pixels up to 4096. STYLE enables weight 0–3,
 * optional italic/monospace and tracking -4096–4096 (nonzero needs host support).
 * COLOR sets 0xRRGGBBAA, including transparent. Inactive fields are ignored.
 * NULL restores legacy metadata/layout while preview pixels and design size
 * remain independently configurable. Call between steps on the owner thread.
 * Errors preserve prior settings. No events are enqueued by these setters. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_attachment_configure_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_attachment_config_v1 *);
/* Copy decoded straight RGBA8 for Attachment's cover-fitted preview. Same
 * dimensions/stride/16 MiB bound as set_image_rgba. NULL with four zero sizes
 * clears it. The bridge owns pixels through replacement, clear or removal.
 * No I/O, decoding or lifecycle changes occur. Errors preserve the preview. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_attachment_set_preview_rgba_v1(
    cui_bridge_app *, cui_bridge_node, const uint8_t *pixels, uint32_t width, uint32_t height,
    uint32_t stride, uint32_t byte_count);
/* Opt into the supplied Open/Remove/Retry mask. Zero clears all actions.
 * Open is keyboard-focusable, Remove stays visible, and Retry needs Failed.
 * Disabled Attachments are inert. Capture is queued once per enabled category,
 * in Open/Remove/Retry order per card and frame. Existing queued actions stay
 * readable until polled or their node is removed. Applications own all file
 * operations and lifecycle changes. Call between steps on the owner thread. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_attachment_set_actions_v1(cui_bridge_app *,
                                                                      cui_bridge_node,
                                                                      uint32_t actions);
enum {
    CUI_BRIDGE_ATTACHMENT_SLOT_MEDIA_V1 = 1,
    CUI_BRIDGE_ATTACHMENT_SLOT_OVERLAY_V1,
    CUI_BRIDGE_ATTACHMENT_SLOT_METADATA_V1,
    CUI_BRIDGE_ATTACHMENT_SLOT_ACTIONS_V1
};
/* Create a retained container under an Attachment. One per role, with a
 * copied, unique key. Use standard child creation and node removal. Actions
 * is a row and takes a preferred width in (0, 4096] logical pixels; other
 * roles are columns and require width 0. Media is the fallback when the card
 * has no image or competing lifecycle feedback. Overlay sits over the
 * preview; metadata follows the title and description. Card or slot
 * disablement makes the slot's contents inert. Child events retain their
 * ordinary payload and handle. Call between steps on the owner thread.
 * Failure leaves the tree and *out_slot unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_attachment_slot_create_v1(
    cui_bridge_app *, cui_bridge_node attachment, uint32_t role, const char *key_utf8,
    float preferred_width, cui_bridge_node *out_slot);
/* Opt-in Stepper visual composition. Density: 0 MD, 1 XS, 2 SM, 3 LG.
 * Legacy is default; bridge remains selection-owned with aggregate CHANGE.
 * Visual paint snapshots selection until the next frame. Group cap remains 64. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_stepper_visual(cui_bridge_app *, cui_bridge_node,
                                                               uint32_t enabled, uint32_t vertical,
                                                               uint32_t density);
/* Opt in to non-centered fill connectors and indicator hover/press feedback.
 * vertical is 0/1 and density uses the visual setter's values. Logical extents
 * must be finite and within [0,4096]. Width 0 grows to available parent space;
 * height 0 is intrinsic. This call copies settings without emitting events.
 * The visual setter replaces Fill with fixed connectors or legacy buttons.
 * Selection, copied Item icons, and aggregate CHANGE follow the visual mode.
 * Call between steps on the owner thread. Errors preserve the prior settings. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_stepper_fill(cui_bridge_app *, cui_bridge_node,
                                                             uint32_t vertical, uint32_t density,
                                                             float width, float height);
/* Optional wrapped Fill with the same arguments and selection/event contract.
 * Horizontal steps divide the current width equally. Vertical text wraps beside
 * the indicator. Width 0 grows to the parent. Height 0 fits wrapped rows.
 * Like Fill, this replaces the previous Stepper presentation. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_stepper_wrapped_fill_v1(cui_bridge_app *,
                                                                        cui_bridge_node,
                                                                        uint32_t vertical,
                                                                        uint32_t density,
                                                                        float width, float height);
/* Optional centered Fill. Same arguments, UTF-8 wrapping, ownership and
 * selection/event contract as wrapped Fill. Horizontal markers and captions
 * share a lane center. Vertical markers center beside their captions.
 * Connectors span adjacent marker edges at the current layout, with gaps.
 * Success replaces the previous presentation; errors preserve it. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_stepper_centered_fill_v1(cui_bridge_app *,
                                                                         cui_bridge_node,
                                                                         uint32_t vertical,
                                                                         uint32_t density,
                                                                         float width, float height);
/* Copies a tightly packed or padded RGBA8 image (at most 16 MiB).
 * Also accepts Item children of Stepper as optional tinted visual icons.
 * Item icon bytes remain owned through replacement/removal; other parents reject. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_image_rgba(cui_bridge_app *, cui_bridge_node image,
                                                           const uint8_t *pixels, uint32_t width,
                                                           uint32_t height, uint32_t stride,
                                                           uint32_t byte_count);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_time(cui_bridge_app *, cui_bridge_node,
                                                     cui_bridge_time);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_time(cui_bridge_app *, cui_bridge_node,
                                                     cui_bridge_time *out_time);
/* Packed color is 0xRRGGBBAA. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_color_rgba(cui_bridge_app *, cui_bridge_node,
                                                           uint32_t rgba);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_color_rgba(cui_bridge_app *, cui_bridge_node,
                                                           uint32_t *out_rgba);
#define CUI_BRIDGE_COLOR_PICKER_PALETTE_LIMIT_V1 24u
enum { CUI_BRIDGE_COLOR_PICKER_POPUP_HSLA_V1 = 1u, CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1 = 2u };
typedef struct {
    uint32_t struct_size, flags, palette_count;
    uint32_t palette_rgba[CUI_BRIDGE_COLOR_PICKER_PALETTE_LIMIT_V1];
} cui_bridge_color_picker_popup_config_v1;
/* Copy an optional popup palette and options on the app owner thread between
 * steps. NULL returns to inline mode outside live Table and DataTable cells,
 * Dock toolbars and live Settings descriptions. In these slots, ColorPicker
 * starts with an XS theme palette. NULL restores that palette. A successful config change closes
 * an open palette silently. Zero palette_count uses theme swatches. The
 * node owns all popup state. The existing RGBA setter replaces the draft silently. Use
 * cui_bridge_set_design_size for popup control metrics.
 *
 * Capture records user lifecycle and commit on the same FIFO as RGBA CHANGE.
 * A submission orders its CHANGE, LIFECYCLE and COMMIT records in that order.
 * Confirmation can commit the current color. Disable, omission and owner
 * updates are silent. Poll with COLOR_PICKER_POPUP to see the optional
 * records. Legacy pollers consume and skip them. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_color_picker_set_popup_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_color_picker_popup_config_v1 *);
/* Inline saturation/value, hue and alpha bounds, parts 1 through 3. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_color_part_bounds(cui_bridge_app *, cui_bridge_node,
                                                              uint32_t part,
                                                              cui_bridge_rect *out_bounds);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_date(cui_bridge_app *, cui_bridge_node,
                                                     cui_bridge_date);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_date(cui_bridge_app *, cui_bridge_node,
                                                     cui_bridge_date *out_date);
#define CUI_BRIDGE_DATE_PRESENTATION_VERSION_V1 1u
#define CUI_BRIDGE_DATE_PATTERN_BYTES_V1 96u
enum {
    CUI_BRIDGE_DATE_LOCALE_ISO_V1 = 0,
    CUI_BRIDGE_DATE_LOCALE_EN_US_V1,
    CUI_BRIDGE_DATE_LOCALE_EN_GB_V1,
    CUI_BRIDGE_DATE_LOCALE_IT_V1,
    CUI_BRIDGE_DATE_LOCALE_FR_V1,
    CUI_BRIDGE_DATE_LOCALE_DE_V1,
    CUI_BRIDGE_DATE_LOCALE_ES_V1,
    CUI_BRIDGE_DATE_LOCALE_JA_V1
};
enum {
    CUI_BRIDGE_DATE_PRESENTATION_MINIMAL_V1 = 1u << 0,
    CUI_BRIDGE_DATE_PRESENTATION_HIDE_FOCUS_RING_V1 = 1u << 1
};
typedef struct {
    uint32_t struct_size, schema_version, locale, flags;
    uint32_t pattern_length; /* Counted UTF-8 bytes; zero uses the locale's numeric format. */
    char pattern[CUI_BRIDGE_DATE_PATTERN_BYTES_V1];
} cui_bridge_date_presentation_v1;
/* Calendar and DatePicker, between steps. Only DatePicker accepts a pattern
 * and flags. NULL resets display. Copies the active record. Presentation does
 * not change the selection, open state or canonical ISO event text. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_date_presentation_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_date_presentation_v1 *);
#define CUI_BRIDGE_DATE_PICKER_ACTIONS_VERSION_V1 1u
#define CUI_BRIDGE_DATE_PICKER_PRESET_LIMIT_V1 8u
#define CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1 96u
enum {
    CUI_BRIDGE_DATE_PICKER_DELETE_OFF_V1 = 0,
    CUI_BRIDGE_DATE_PICKER_DELETE_TRIGGER_V1,
    CUI_BRIDGE_DATE_PICKER_DELETE_SCOPE_V1
};
typedef struct {
    cui_bridge_date_range_v1 dates; /* Valid start, zero end for a single date. */
    uint32_t label_length;
    char label[CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1];
} cui_bridge_date_picker_preset_v1;
typedef struct {
    uint32_t struct_size, schema_version, cleanable, delete_policy;
    uint32_t preset_count, clear_label_length; /* Empty clear label uses "Clear date". */
    char clear_label[CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1];
} cui_bridge_date_picker_actions_config_v1;
/* Owner thread, between steps. Copies the config and preset_count records.
 * Pass NULL presets when preset_count is zero. Labels are counted UTF-8
 * without embedded NULs. Presets match the current mode by endpoint count.
 * A successful replacement closes the popup silently. Pass NULL for both
 * config and presets to remove actions. Errors preserve the old configuration.
 * User clearing preserves mode and reports zero dates, zero scalar and
 * empty text, followed by a CLEAR lifecycle edge if the popup closed. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_picker_set_actions_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_date_picker_actions_config_v1 *,
    const cui_bridge_date_picker_preset_v1 *presets);
#define CUI_BRIDGE_DATE_PICKER_ENTRY_VERSION_V1 1u
#define CUI_BRIDGE_DATE_PICKER_ENTRY_TEXT_BYTES_V1 191u
typedef struct {
    uint32_t struct_size, schema_version, name_length, invalid_message_length;
    char name[CUI_BRIDGE_DATE_PICKER_ENTRY_TEXT_BYTES_V1];
    char invalid_message[CUI_BRIDGE_DATE_PICKER_ENTRY_TEXT_BYTES_V1];
} cui_bridge_date_picker_entry_config_v1;
/* Copy optional counted UTF-8 strings for an editable field above the trigger.
 * Empty strings use the built-in accessible name and format guidance. The
 * field shares the Calendar locale, width, size and disabled state. Enter
 * commits a valid single date or a complete ordered "start .. end" range
 * through the ordinary value queue. Typing and failed submissions are silent.
 * Configure between steps on the owner thread. NULL removes the field. New
 * configuration drops the old draft. Invalid options leave it unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_picker_set_entry_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_date_picker_entry_config_v1 *);
/* Latest completed field bounds. INVALID_STATE until the current field has
 * been laid out. cui_bridge_node_bounds continues to report the trigger. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_picker_entry_bounds_v1(cui_bridge_app *,
                                                                        cui_bridge_node,
                                                                        cui_bridge_rect *);
#define CUI_BRIDGE_DATE_TIME_PICKER_CONFIG_VERSION_V1 1u
enum { CUI_BRIDGE_DATE_TIME_MINUTE_V1 = 0, CUI_BRIDGE_DATE_TIME_SECOND_V1 };
enum { CUI_BRIDGE_DATE_TIME_TWELVE_HOUR_V1 = 1u << 0, CUI_BRIDGE_DATE_TIME_CLEANABLE_V1 = 1u << 1 };
typedef struct {
    cui_bridge_date_time_v1 value; /* Presets require a valid date. */
    uint32_t has_time, label_length;
    char label[CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1];
} cui_bridge_date_time_picker_preset_v1;
typedef struct {
    uint32_t struct_size, schema_version, precision, flags;
    cui_bridge_time default_time;
    uint32_t delete_policy, preset_count, time_label_length, clear_label_length;
    char time_label[CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1];
    char clear_label[CUI_BRIDGE_DATE_PICKER_ACTION_LABEL_BYTES_V1];
} cui_bridge_date_time_picker_config_v1;
/* DateTimePicker leaf only, between steps. Copy the options and up to eight
 * presets. NULL/NULL restores defaults. A replacement closes silently.
 * Changes to precision and default time apply on the next step. Empty
 * action labels use "Time" and "Clear date". Preset labels must be nonempty
 * counted UTF-8. has_time=0 preserves the currently applied time. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_time_picker_configure_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_date_time_picker_config_v1 *,
    const cui_bridge_date_time_picker_preset_v1 *);
/* Assign a civil value without queueing a notification. A zero date uses
 * configured default time. Minute precision stores zero seconds. An applied
 * user change queues DATE_TIME with YYYY-MM-DDTHH:MM:SS text. Clearing
 * resets the time to its default, date and legacy scalar to zero, text to
 * empty. Unrequested DATE_TIME records keep the LEGACY projection. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_time_picker_set_value_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_date_time_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_time_picker_get_value_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_date_time_v1 *);
/* Completed bounds for hour (0), minute (1), second (2), or period (3).
 * Unmounted segments report INVALID_STATE and leave the result unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_time_picker_time_bounds_v1(cui_bridge_app *,
                                                                            cui_bridge_node,
                                                                            uint32_t segment,
                                                                            cui_bridge_rect *);
/* DatePicker only, between steps. Copies an empty, partial or ordered inclusive
 * range; all-zero dates denote absent endpoints. NULL leaves range mode with
 * the start as the selected date, or 2000-01-01 when empty. Mode switches close
 * the popup. Owner assignments are silent. Single-date APIs require single mode. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_picker_set_range_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_date_range_v1 *range);
/* Reads an owned snapshot. Requires range mode. Failure leaves output unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_picker_get_range_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_date_range_v1 *out_range);
#define CUI_BRIDGE_DATE_AVAILABILITY_VERSION_V1 1u
#define CUI_BRIDGE_DATE_BLACKOUT_LIMIT_V1 32u
typedef struct {
    uint32_t struct_size, schema_version, blackout_count;
    cui_bridge_date minimum, maximum; /* Inclusive. All-zero date means unbounded. */
} cui_bridge_date_availability_v1;
/* Calendar, DatePicker and DateTime. Copy this policy and up to 32 inclusive
 * blackout spans, supplied in any order. Each span requires two valid
 * Gregorian endpoints. NULL/NULL restores unrestricted selection.
 *
 * The current nonempty date and range endpoints must remain eligible or the
 * call returns INVALID_STATE without changes. Programmatic date assignments
 * respect the installed policy. Range eligibility checks endpoints. Unavailable
 * presets are hidden. A successful replacement preserves the value, closes
 * the popup silently, and updates browsing. Call on the owner thread between
 * steps. Errors preserve the current popup and selection. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_date_availability_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_date_availability_v1 *,
    const cui_bridge_date_range_v1 *blackouts);
/* Check the date against the node's copied policy, independent of focus,
 * popup visibility and disabled state. Success writes exactly 0 or 1. A
 * malformed Gregorian date returns INVALID_ARGUMENT and preserves output. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_date_is_available_v1(cui_bridge_app *, cui_bridge_node,
                                                                 cui_bridge_date,
                                                                 uint32_t *out_available);
CUI_BRIDGE_API cui_bridge_status cui_bridge_calendar_day_bounds(cui_bridge_app *,
                                                                cui_bridge_node calendar,
                                                                cui_bridge_date day,
                                                                cui_bridge_rect *out_bounds);
enum {
    CUI_BRIDGE_SCROLLBAR_INHERIT_V1 = 0,
    CUI_BRIDGE_SCROLLBAR_VISIBLE_V1 = 1,
    CUI_BRIDGE_SCROLLBAR_HIDDEN_V1 = 2,
    CUI_BRIDGE_SCROLLBAR_AUTO_HIDE_V1 = 3
};
enum {
    CUI_BRIDGE_SCROLLBAR_NO_TRACK_V1 = 1u << 0,
    CUI_BRIDGE_SCROLLBAR_THUMB_COLOR_V1 = 1u << 1,
    CUI_BRIDGE_SCROLLBAR_TRACK_COLOR_V1 = 1u << 2,
    CUI_BRIDGE_SCROLLBAR_NO_FADE_V1 = 1u << 3,
    CUI_BRIDGE_SCROLLBAR_REDUCED_MOTION_V1 = 1u << 4
};
typedef struct {
    uint32_t struct_size, schema_version; /* Exact size and version 1. */
    uint32_t visibility, flags;
    float thickness, min_thumb, thumb_radius, track_radius; /* Logical pixels, 0..4096. */
    float idle_seconds, fade_seconds; /* 0..60 and 0..5. Zero uses the shared defaults. */
    uint32_t thumb_rgba, track_rgba;  /* 0xRRGGBBAA, used only with their color flags. */
} cui_bridge_scrollbar_style_v1;
/* The override applies to the target's own scrolling viewport. A NULL style
 * restores the app theme. The bridge copies the record between steps. Invalid
 * calls leave the current override intact. HIDDEN preserves content scrolling.
 * A style does not create an overflow region or alter the event queue. */
CUI_BRIDGE_API uint32_t cui_bridge_scrollbar_style_supported_v1(uint32_t kind);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_scrollbar_style_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_scrollbar_style_v1 *);
enum {
    CUI_BRIDGE_TABS_VERTICAL_V1 = 1u << 0,
    CUI_BRIDGE_TABS_MANUAL_ACTIVATION_V1 = 1u << 1,
    CUI_BRIDGE_TABS_OVERFLOW_MENU_V1 = 1u << 2
};
typedef struct {
    uint32_t struct_size, schema_version; /* Exact size and version 1. */
    uint32_t flags;
    float extent; /* Strip width or height in logical pixels, positive and at most 16384. */
} cui_bridge_tabs_layout_v1;
/* Copies a bounded tab strip layout between steps. The extent excludes the
 * overflow button and the selected panel. NULL restores the unbounded strip. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tabs_set_layout_v1(cui_bridge_app *, cui_bridge_node,
                                                               const cui_bridge_tabs_layout_v1 *);
/* Independently enable pointer-driven reorder requests on a retained Tabs
 * node, including unbounded strips. Bounded strips autoscroll at their edges
 * during a captured drag. Set enabled to 0 or 1. Disabling cancels the gesture. Owner thread,
 * between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tabs_set_drag_reorder_v1(cui_bridge_app *,
                                                                     cui_bridge_node tabs,
                                                                     uint32_t enabled);
/* Independently enable Alt+Shift+Arrow moves of the focused tab along the
 * strip axis. Use the existing typed reorder request and apply between steps.
 * Set enabled to 0 or 1 on the owner thread. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tabs_set_keyboard_reorder_v1(cui_bridge_app *,
                                                                         cui_bridge_node tabs,
                                                                         uint32_t enabled);
/* Place a retained Tabs Item before another direct Item child, or append
 * when before is all zero. Keep the Item identity, panel and selection.
 * The move is silent and may be used without enabling gestures. Same-item
 * and already-satisfied moves succeed quietly. Errors leave the order intact.
 * Owner thread, between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_tabs_move_before_v1(cui_bridge_app *,
                                                                cui_bridge_node tabs,
                                                                cui_bridge_node moved,
                                                                cui_bridge_node before);
/* Limit List to 1..64 visible Item rows. Zero restores the unbounded list.
 * Layout and scrolling do not change the current selection. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_list_set_visible_rows_v1(cui_bridge_app *,
                                                                     cui_bridge_node,
                                                                     uint32_t rows);
enum { CUI_BRIDGE_SCROLLABLE_HORIZONTAL_V1 = 1u << 0, CUI_BRIDGE_SCROLLABLE_VERTICAL_V1 = 1u << 1 };
/* Set axes on a retained Scrollable. Zero restores vertical-only behavior.
 * Disabled axes reset their offsets. Use set_scroll_extent for the content
 * size. Existing value and CHANGE records continue to represent vertical y.
 * Owner thread, between steps. Errors preserve the configuration. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_scrollable_set_axes_v1(cui_bridge_app *,
                                                                   cui_bridge_node, uint32_t axes);
/* Enable a viewport Tab stop and keyboard scrolling on a retained Scrollable.
 * Set enabled to 0 or 1, on the owner thread between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_scrollable_set_keyboard_v1(cui_bridge_app *,
                                                                       cui_bridge_node,
                                                                       uint32_t enabled);
/* Horizontal content widths up to 65536 while the horizontal axis is enabled.
 * Otherwise width is limited to 32768. Height is limited to 32768. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_scroll_extent(cui_bridge_app *, cui_bridge_node,
                                                              float width, float height);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_selected(cui_bridge_app *, cui_bridge_node group,
                                                         cui_bridge_node item);
CUI_BRIDGE_API cui_bridge_status cui_bridge_get_selected(cui_bridge_app *, cui_bridge_node group,
                                                         cui_bridge_node *out_item);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_gap(cui_bridge_app *app, cui_bridge_node node,
                                                    float gap);
enum {
    CUI_BRIDGE_CONTAINER_LAYOUT_V1 = 1,
    CUI_BRIDGE_CONTAINER_ALIGN_START_V1 = 0,
    CUI_BRIDGE_CONTAINER_ALIGN_CENTER_V1 = 1,
    CUI_BRIDGE_CONTAINER_ALIGN_END_V1 = 2
};
typedef struct {
    uint32_t struct_size, schema_version;
    uint32_t align_x, align_y;
    float padding_left, padding_right, padding_top, padding_bottom;
} cui_bridge_container_layout_v1;
/* Ordinary retained Rows and Columns, including the root, a composed
 * Dialog or AlertDialog Body in ordinary retained layout, and Command
 * Header, Footer and Empty. Align on the physical axes. Padding is finite
 * 0..4096 logical units per side and is
 * truncated to whole units. A supplied record replaces all four sides,
 * including zero. NULL restores start alignment and the usual padding
 * (16 on the root, zero elsewhere). Responsive panes fit the inner width.
 * The bridge copies the record. Call between steps on the owner thread.
 * Invalid calls preserve the previous layout. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_container_layout_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_container_layout_v1 *);
enum {
    CUI_BRIDGE_LABEL_LAYOUT_V1 = 1,
    CUI_BRIDGE_LABEL_ALIGN_LEFT_V1 = 0,
    CUI_BRIDGE_LABEL_ALIGN_CENTER_V1 = 1,
    CUI_BRIDGE_LABEL_ALIGN_RIGHT_V1 = 2,
    CUI_BRIDGE_LABEL_ALIGN_START_V1 = 3,
    CUI_BRIDGE_LABEL_ALIGN_END_V1 = 4
};
enum {
    CUI_BRIDGE_LABEL_NO_WRAP_V1 = 1u << 0,
    CUI_BRIDGE_LABEL_CLIP_V1 = 1u << 1,
    CUI_BRIDGE_LABEL_WRAP_ANYWHERE_V1 = 1u << 2,
    CUI_BRIDGE_LABEL_ELLIPSIS_V1 = 1u << 3
};
typedef struct {
    uint32_t struct_size, schema_version, alignment, flags;
    float width;
    uint32_t reserved;
} cui_bridge_label_layout_v1;
/* Opt a retained Label into paragraph layout. Start and End follow the first
 * strong direction of each paragraph outside isolates and default to LTR.
 * Width is -1 to grow, zero to fit, or a positive logical size up to 4096.
 * Use NO_WRAP for explicit breaks only or WRAP_ANYWHERE to fill every line
 * at grapheme or shaped-cluster boundaries. ELLIPSIS shows a single-line
 * preview at a growing or fixed width, clips the ink and keeps the full
 * accessible name. It adds a marker at the first line's reading end when
 * the line is too wide or another line follows. The three policies are
 * exclusive. CLIP limits paint to a growing or fixed Label's bounds.
 * Text inherits scoped typography.
 * A paragraph Label in a definite Column with a height-filling sibling
 * reserves its wrapped height in the same frame. Fitting and growing widths
 * need a definite positive inner width.
 * The bridge copies the record. NULL restores the original Label layout.
 * Call between steps on the owner thread. Errors preserve the old layout. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_label_configure_layout_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_label_layout_v1 *);
enum { CUI_BRIDGE_LABEL_LAYOUT_V2 = 2, CUI_BRIDGE_LABEL_MAX_LINES_V2 = 64 };
typedef struct {
    uint32_t struct_size, schema_version, alignment, flags;
    float width;
    uint32_t max_lines;
} cui_bridge_label_layout_v2;
/* Limit a wrapping Label to 1..64 visual rows. Choose a positive fixed width
 * or -1 for a definite allocated width. Only WRAP_ANYWHERE and CLIP flags
 * are accepted. The preview always clips and adds an ellipsis when more rows
 * follow. Typography, paint and the full accessible name survive resize.
 * NULL resets the layout. A subsequent V1 configuration replaces the limit.
 * Call between steps on the owner thread. Errors preserve the old layout. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_label_configure_layout_v2(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_label_layout_v2 *);
enum {
    CUI_BRIDGE_TEXT_GRADIENT_V1 = 1,
    CUI_BRIDGE_TEXT_GRADIENT_BLOCK_V1 = 0,
    CUI_BRIDGE_TEXT_GRADIENT_LINE_V1 = 1
};
typedef struct {
    uint32_t struct_size, schema_version, anchor, stop_count;
    float x0, y0, x1, y1;
    cui_bridge_text_gradient_stop_v1 stops[8];
} cui_bridge_text_gradient_v1;
/* Paint a retained Label's glyphs with a linear gradient. Endpoints must
 * differ and lie in [0,1]. Supply two to eight nondecreasing stops in
 * [0,1], with colors in 0xRRGGBBAA. Anchor to the whole text block or
 * restart at each aligned visual line. The gradient takes precedence over
 * the solid color. It uses the label's layout and inherited typography.
 * With no layout option it uses a fitting, left-aligned wrapping paragraph.
 * Requires a renderer that supports linear text paint. The bridge copies
 * the record. NULL restores solid paint. Call on the owner thread between
 * steps. Failed calls preserve the old paint. Changes emit no events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_label_set_text_gradient_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_text_gradient_v1 *);
enum {
    CUI_BRIDGE_COMMAND_TEXT_NORMAL_V1 = 0,
    CUI_BRIDGE_COMMAND_TEXT_SELECTED_V1 = 1,
    CUI_BRIDGE_COMMAND_TEXT_DISABLED_V1 = 2
};
/* Copy a gradient onto single-line built-in result titles for one phase.
 * Disabled takes precedence over selected. Use NULL to restore the phase's
 * fallback foreground. Requires linear text paint support from the renderer.
 * Call between steps. Failed calls preserve the old paint. Changes emit no
 * events and keep row geometry and full accessible titles. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_set_result_text_gradient_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t phase, const cui_bridge_text_gradient_v1 *);
#define CUI_BRIDGE_RESPONSIVE_MAX_PANES_V1 32u
typedef struct {
    cui_bridge_node pane;
    float minimum, grow;
} cui_bridge_responsive_pane_v1;
/* Opt an ordinary Row or Column into width-based layout. This includes
 * named Dialog/AlertDialog Body and Command Header, Footer and Empty.
 * Each pane is an ordinary direct Row or Column. Tooltip, HoverCard, Dialog,
 * AlertDialog, Sheet and Popover may also be direct children. They take no
 * width or gap and do not count toward the pane limit. Copy up to 32 hints
 * for unique, live panes.
 * Unlisted and newly mounted panes default to minimum 0 and grow 1. A
 * grow weight of zero keeps a pane fixed at its minimum in a row. Use the
 * existing gap. Panes stack at the container's inner width when their minima
 * and gaps do not fit. A filling group of definite width above a growing
 * Textarea in a definite Column uses the edit frame's height. Filling panes
 * share the remaining height equally in the stacked layout. An unresolved
 * parent uses intrinsic stacked layout. Reset with NULL
 * and count 0. Use between steps on the owner thread. Errors preserve layout. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_set_responsive_panes_v1(cui_bridge_app *, cui_bridge_node container,
                                   const cui_bridge_responsive_pane_v1 *, uint32_t count);
enum { CUI_BRIDGE_RESPONSIVE_FIT_CONTENT_V2 = 1u << 0 };
typedef struct {
    cui_bridge_node pane;
    float minimum, grow;
    uint32_t flags;
} cui_bridge_responsive_pane_v2;
/* Same ownership and validation as V1. FIT_CONTENT raises the numeric
 * minimum to the pane's current preferred width, including padding,
 * supported children and inherited typography. The measurement uses
 * current retained data without submitting controls. A pane whose preferred
 * width cannot be determined during submission forces the group to stack.
 * Numeric minima apply to side-by-side layout. Stacked panes receive the
 * available width. With zero flags, this matches V1. */
CUI_BRIDGE_API cui_bridge_status
cui_bridge_set_responsive_panes_v2(cui_bridge_app *, cui_bridge_node container,
                                   const cui_bridge_responsive_pane_v2 *, uint32_t count);
/* Optional retained Row, Column, Notification or Tooltip defaults. Call between steps. A zero font
 * size or custom_color=0 inherits that field. Size must be finite and in [0,4096]. custom_color=1
 * sets RGBA in 0xRRGGBBAA order, including transparent zero. Passing zero size and no custom color
 * clears this box's size and tint. Other refinements set through V2 stay active. Values are copied.
 * Invalid calls preserve the previous defaults. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_text_defaults_v1(cui_bridge_app *, cui_bridge_node,
                                                                 float font_size,
                                                                 uint32_t color_rgba,
                                                                 uint32_t custom_color);
enum {
    CUI_BRIDGE_TEXT_DEFAULTS_V2 = 2,
    CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE = 1u << 0,
    CUI_BRIDGE_TEXT_DEFAULT_COLOR = 1u << 1,
    CUI_BRIDGE_TEXT_DEFAULT_FAMILY = 1u << 2,
    CUI_BRIDGE_TEXT_DEFAULT_WEIGHT = 1u << 3,
    CUI_BRIDGE_TEXT_DEFAULT_ITALIC = 1u << 4,
    CUI_BRIDGE_TEXT_DEFAULT_MONOSPACE = 1u << 5,
    CUI_BRIDGE_TEXT_DEFAULT_LETTER_SPACING = 1u << 6,
    CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT = 1u << 7
};
enum {
    CUI_BRIDGE_FONT_WEIGHT_NORMAL,
    CUI_BRIDGE_FONT_WEIGHT_MEDIUM,
    CUI_BRIDGE_FONT_WEIGHT_SEMIBOLD,
    CUI_BRIDGE_FONT_WEIGHT_BOLD,
    CUI_BRIDGE_FONT_WEIGHT_THIN,
    CUI_BRIDGE_FONT_WEIGHT_EXTRA_LIGHT,
    CUI_BRIDGE_FONT_WEIGHT_LIGHT,
    CUI_BRIDGE_FONT_WEIGHT_EXTRA_BOLD,
    CUI_BRIDGE_FONT_WEIGHT_BLACK,
    CUI_BRIDGE_FONT_WEIGHT_COUNT
};
typedef struct {
    uint32_t struct_size, schema_version, fields, color_rgba;
    float font_size, line_height, letter_spacing;
    uint32_t family, weight, italic, monospace;
} cui_bridge_text_defaults_v2;
/* Replace the local typography of a Row, Column, Notification or Tooltip. NULL or zero fields
 * restores inheritance. Each selected field overrides the parent, including
 * zero family, regular weight, false italic/monospace, component-default
 * size (0) and natural line height (0) or tracking (0). RGBA is 0xRRGGBBAA.
 * Active sizes must be finite in [0,4096], line heights in [0,65535], flags
 * 0 or 1 and tracking finite. Nonzero tracking requires a capable text
 * provider, otherwise returns CUI_BRIDGE_BACKEND_UNAVAILABLE. Inactive
 * fields are ignored. The fixed-size record is copied.
 * Call on the owner thread between steps. Errors preserve the prior scope.
 * Applies to descendants that accept box typography. A Notification inherits
 * from its logical ancestors, including when the card is rendered in a portal.
 * The card's built-in title and message use the resolved typography. A Tooltip
 * uses its resolved text style to fit and center the hint beside its trigger. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_text_defaults_v2(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_text_defaults_v2 *);
enum {
    CUI_BRIDGE_COMMAND_TYPOGRAPHY_SEARCH_V1,
    CUI_BRIDGE_COMMAND_TYPOGRAPHY_RESULT_V1,
    CUI_BRIDGE_COMMAND_TYPOGRAPHY_GROUP_V1,
    CUI_BRIDGE_COMMAND_TYPOGRAPHY_EMPTY_V1
};
/* Copy an override for one built-in Command text role. NULL or zero fields
 * restores that role's ordinary inheritance. Uses the validation and reset
 * rules of text_defaults_v2. Call between steps. Rejected input keeps the
 * previous role style. Set result state paint through the separate gradient
 * setter. Custom content and shortcut hints retain their own styling. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_command_set_typography_v1(
    cui_bridge_app *, cui_bridge_node, uint32_t part, const cui_bridge_text_defaults_v2 *);
/* Optional Button focus treatment, including named Dialog and Notification
 * actions. Mode zero restores classic paint. Call between steps on the app's
 * owner thread. Rejected calls preserve the mode. Applies to focus-visible paint;
 * layout, focus policy, queued clicks and Dialog action reduction are unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_button_focus_v1(cui_bridge_app *, cui_bridge_node,
                                                                uint32_t mode);
enum {
    CUI_BRIDGE_BUTTON_PAINT_INSTANCE_V1 = 0,
    CUI_BRIDGE_BUTTON_PAINT_HOVER_V1,
    CUI_BRIDGE_BUTTON_PAINT_ACTIVE_V1,
    CUI_BRIDGE_BUTTON_PAINT_SELECTED_V1,
    CUI_BRIDGE_BUTTON_PAINT_DISABLED_V1,
    CUI_BRIDGE_BUTTON_PAINT_FOCUS_V1
};
enum {
    CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1 = 1u << 0,
    CUI_BRIDGE_BUTTON_PAINT_BORDER_V1 = 1u << 1,
    CUI_BRIDGE_BUTTON_PAINT_FOREGROUND_V1 = 1u << 2,
    CUI_BRIDGE_BUTTON_PAINT_RADIUS_V1 = 1u << 3,
    CUI_BRIDGE_BUTTON_PAINT_CORNERS_V1 = 1u << 4,
    CUI_BRIDGE_BUTTON_PAINT_OPACITY_V1 = 1u << 5,
    CUI_BRIDGE_BUTTON_PAINT_SHADOWS_V1 = 1u << 6
};
typedef struct {
    uint32_t struct_size, schema_version, fields, reserved;
    uint32_t background_rgba, border_rgba, foreground_rgba, shadow_count;
    float radius, top_left, top_right, bottom_left, bottom_right, opacity;
    cui_bridge_box_shadow_v1 shadows[8];
} cui_bridge_button_paint_v1;
/* Copy one phase on a Button, including joined members and named actions.
 * Between steps, on the owner thread. Exact size (248), schema 1, reserved 0.
 * NULL or a valid zero mask clears the phase. Present colors use 0xRRGGBBAA.
 * Radii are [0,16384] and opacity is [0,1], all finite. Explicit corners win
 * over a uniform radius in the same phase. Joined sides stay square.
 * SHADOWS replaces the list (0..8) using the Button's effective corners.
 * The separate root shadow setter takes precedence over these shadow lists.
 * Inactive fields are ignored. Errors preserve existing paint. Paint affects
 * neither layout nor events. Order follows the immediate Button surface API. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_button_set_paint_v1(cui_bridge_app *, cui_bridge_node,
                                                                uint32_t phase,
                                                                const cui_bridge_button_paint_v1 *);
/* Copy a shared segment paint layer or clear it with NULL. In each phase,
 * authored child fields refine the group defaults. A child radius replaces
 * inherited corners and a child shadow list replaces the inherited list.
 * Joined-edge masks and ordinary Button phase ordering still apply.
 * This does not paint a separate group shell. Owner thread, between steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_button_group_set_paint_v1(
    cui_bridge_app *, cui_bridge_node group, uint32_t phase, const cui_bridge_button_paint_v1 *);
/* Copy a Button paint phase for the embedded MessageScroller jump. SELECTED
 * is invalid for this action. NULL clears the phase. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_message_scroller_set_jump_paint_v1(
    cui_bridge_app *, cui_bridge_node scroller, uint32_t phase, const cui_bridge_button_paint_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_button_variant(cui_bridge_app *app,
                                                               cui_bridge_node node,
                                                               cui_bridge_button_variant variant);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_button_size(cui_bridge_app *app,
                                                            cui_bridge_node node,
                                                            cui_bridge_button_size size);
/* Set the shared size of Button, ButtonGroup, Avatar, Stepper, Pagination,
 * Rating, Attachment, both Badge kinds, Tabs, List, Menu, DropdownButton,
 * Select, ComboBox, Checkbox, Switch, Toggle, Radio, RadioGroup, Slider, SliderModel, Input,
 * Textarea, NumberInput, OtpInput, InputGroup, ColorPicker, DatePicker, DateTimePicker, Form,
 * Settings, Progress, Tag, DescriptionList, Toolbar, Table, DataTable, Icon, Spinner, Accordion and
 * Collapsible. INHERIT restores legacy metrics or the child sizes in ButtonGroup. Settings-owned
 * fields take their owner's size. Explicit Avatar sizes win over visual_size. Configured Badge and
 * Rating update their V1 config size. Input layout V1 and ButtonGroup style V1 write the same
 * scalar. Size changes are silent. Configured Icon updates its copied design_size, with the usual
 * explicit-axis rules for artwork. Spinner uses the shared indicator extent
 * without changing its stored sizing fallback or motion. SliderModel uses the
 * shared indicator extent for rem and preserves the stored layout and rem.
 * The setter leaves issued receipts valid under their existing rules.
 * Toolbar sizes its
 * chrome and built-in labels. DataTable uses the scale for its row and heading
 * minimums and default built-in text. Scoped typography and authored controls
 * keep their sizing rules. Accordion sizes its triggers and Collapsible
 * sizes its own trigger. Their configured width, icons and expansion policy
 * stay intact. Ordinary children in Item slots keep their configured sizes. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_design_size(cui_bridge_app *, cui_bridge_node,
                                                            cui_bridge_design_size);
enum { CUI_BRIDGE_TOGGLE_GHOST_V1, CUI_BRIDGE_TOGGLE_OUTLINE_V1 };
enum {
    CUI_BRIDGE_TOGGLE_FOCUS_LEGACY_V1,
    CUI_BRIDGE_TOGGLE_FOCUS_RING_V1,
    CUI_BRIDGE_TOGGLE_FOCUS_NONE_V1
};
/* Configure a Toggle's surface. The default is Ghost with legacy focus paint
 * (a ring for a DataTable cell). NONE suppresses only the paint. RING also
 * enables an authored Draw V2 focus fill while focus is visible. Call on the
 * owner thread between steps. Invalid arguments leave appearance unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_toggle_set_appearance_v1(cui_bridge_app *,
                                                                     cui_bridge_node,
                                                                     uint32_t variant,
                                                                     uint32_t focus);
/* Avatar only. Flags are 0/1; custom hue is 0..11. No other palette/ring API. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_avatar_identity(cui_bridge_app *, cui_bridge_node,
                                                                uint32_t enabled,
                                                                uint32_t custom_hue, uint32_t hue);
/* Avatar only. Copies valid UTF-8, at most 4096 bytes, transactionally. Empty
 * name selects the default user SVG. Used only for an empty accessible name;
 * named initials take precedence. No borrowed icon-state pointer is accepted. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_avatar_placeholder(cui_bridge_app *,
                                                                   cui_bridge_node,
                                                                   uint32_t enabled,
                                                                   const char *name_utf8);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_button_rounding(cui_bridge_app *app,
                                                                cui_bridge_node node,
                                                                cui_bridge_button_rounding rounding,
                                                                float custom_radius);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_button_disabled(cui_bridge_app *app,
                                                                cui_bridge_node node,
                                                                uint32_t disabled);
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_button_hover_rgba(cui_bridge_app *app,
                                                                  cui_bridge_node node, uint8_t r,
                                                                  uint8_t g, uint8_t b, uint8_t a);
/* Host events are queued before step. SDL step also polls its own native queue.
 * Clicks are copied into a bounded queue; language callbacks run after step. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_queue_pointer(cui_bridge_app *app,
                                                          cui_bridge_pointer_phase phase, float x,
                                                          float y);
/* Explicit mouse button for a down/up. Use PRIMARY for movement. The legacy
 * pointer entry point is equivalent to always passing PRIMARY. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_queue_pointer_button_v1(cui_bridge_app *,
                                                                    cui_bridge_pointer_phase,
                                                                    cui_bridge_pointer_button,
                                                                    float x, float y);
CUI_BRIDGE_API cui_bridge_status cui_bridge_queue_key(cui_bridge_app *app,
                                                      cui_bridge_key_phase phase,
                                                      cui_bridge_key key, uint32_t modifiers,
                                                      uint32_t repeat);
CUI_BRIDGE_API cui_bridge_status cui_bridge_queue_scroll(cui_bridge_app *, float x, float y,
                                                         float dx, float dy);
/* SDL-only. Installs an owned, transactional fallback font chain for missing glyphs.
 * Count 0 clears the chain. Paths are copied by the native font loader. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_font_fallbacks(cui_bridge_app *,
                                                               const char *const *paths_utf8,
                                                               uint32_t count);
/* SDL-only. Load or replace an owned face for the family/weight/italic/
 * monospace combination. Family 0 is the default family. Its regular
 * non-monospace face comes from Create and cannot be replaced here.
 * At most 64 additional face combinations per app. Replacement preserves
 * the old face on failure. Path is nonempty UTF-8 and borrowed for this call.
 * Call on the owner thread between steps. Successful calls refresh metrics. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_register_font_face_v1(cui_bridge_app *, uint32_t family,
                                                                  uint32_t weight, uint32_t italic,
                                                                  uint32_t monospace,
                                                                  const char *path_utf8);
enum { CUI_BRIDGE_FONT_AXIS_MAX_V1 = 32 };
typedef struct {
    uint32_t tag; /* Four ASCII bytes in OpenType order, e.g. 0x77676874 for wght. */
    float value;
} cui_bridge_font_axis_v1;
/* SDL-only. Register an immutable variable-font instance in the same style
 * slots as register_font_face_v1. Pass at most 32 axes. The array and path are
 * borrowed for this call. Count zero selects the font defaults. An invalid
 * axis or font leaves the existing face and metrics unchanged. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_register_font_face_with_axes_v1(
    cui_bridge_app *, uint32_t family, uint32_t weight, uint32_t italic, uint32_t monospace,
    const char *path_utf8, const cui_bridge_font_axis_v1 *, uint32_t axis_count);
/* As with the V1 registration, the bridge owns the resulting face and
 * refreshes metrics on success. Collection faces are zero-based. Named
 * variable-font instances are one-based (1..32767) or zero for defaults.
 * Explicit axes override the selected instance's coordinates. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_register_font_face_with_axes_v2(
    cui_bridge_app *, uint32_t family, uint32_t weight, uint32_t italic, uint32_t monospace,
    const char *path_utf8, uint16_t collection_index, uint16_t named_instance,
    const cui_bridge_font_axis_v1 *, uint32_t axis_count);
/* Query support on this app. SDL with bidi text supports placeholders. Headless
 * apps report 0. Errors preserve out_supported. Call on the owning UI thread. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_font_placeholders_supported_v1(cui_bridge_app *,
                                                                           uint32_t *out_supported);
/* Enable (1) the primary font's missing-glyph placeholder after all whole-run
 * fallback attempts, or restore strict coverage (0, the default). Call between
 * frames on the owning UI thread. Success invalidates affected text layout.
 * Other values are invalid. Unsupported hosts return BACKEND_UNAVAILABLE. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_font_placeholders_v1(cui_bridge_app *,
                                                                     uint32_t enabled);
CUI_BRIDGE_API cui_bridge_status cui_bridge_resizable_handle_bounds(cui_bridge_app *,
                                                                    cui_bridge_node group,
                                                                    cui_bridge_node preceding_item,
                                                                    cui_bridge_rect *out_bounds);
/* Reparse existing source immediately and schedule redraw on success when the
 * format changes (0 Markdown, 1 HTML, 2 plain). See cui_text_view_set_format
 * for selection and failure behavior. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_set_text_view_format(cui_bridge_app *, cui_bridge_node,
                                                                 uint32_t format);
/* Choose the host-registered monospace family for inline code and code
 * blocks in this TextView. Zero restores the default. Call between steps
 * on the owner thread. Changing the family invalidates layout and emits no event. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_text_view_set_code_family_v1(cui_bridge_app *,
                                                                         cui_bridge_node,
                                                                         uint32_t family);
enum {
    CUI_BRIDGE_TEXT_VIEW_REFLOW_DEFAULT_V1,
    CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_OFFSET_V1,
    CUI_BRIDGE_TEXT_VIEW_REFLOW_KEEP_LINE_V1
};
/* Choose how a scrollable TextView adjusts its vertical offset as width or
 * text metrics reflow it. DEFAULT keeps a line when visual height is -1 and keeps
 * the pixel offset otherwise. KEEP_LINE anchors a visible line at either
 * height; KEEP_OFFSET clamps the existing pixel offset to the new range.
 * Line anchoring also applies when a zero-sized pane reopens at a new width.
 * Live gestures and explicit reveal requests take precedence. Set between
 * steps on the owner thread. A policy change requests redraw without an event.
 * Passive Settings descriptions return INVALID_STATE. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_text_view_set_reflow_policy_v1(cui_bridge_app *,
                                                                           cui_bridge_node,
                                                                           uint32_t policy);
CUI_BRIDGE_API cui_bridge_status cui_bridge_text_view_select(cui_bridge_app *, cui_bridge_node,
                                                             uint32_t anchor, uint32_t cursor);
CUI_BRIDGE_API cui_bridge_status cui_bridge_text_view_copy_selection(cui_bridge_app *,
                                                                     cui_bridge_node,
                                                                     char *destination,
                                                                     uint32_t capacity,
                                                                     uint32_t *required_capacity);
CUI_BRIDGE_API cui_bridge_status cui_bridge_step(cui_bridge_app *app, float dt);
/* Main-thread native callback loop; SDL owns modal live-resize scheduling.
 * after_frame dispatches application events after each completed step, returning
 * OK to continue or another status to stop. Do not nest run/step from this callback
 * (INVALID_STATE). Destroy during a callback requests close and defers release until run exits; do
 * not reuse app afterwards. Foreign exceptions must be caught before returning through C. Window
 * close returns CLOSED. Native resources are released on return; app remains valid for destroy.
 * Portable builds return BACKEND_UNAVAILABLE. Existing step/manual loops remain supported, without
 * modal-resize iteration. */
typedef cui_bridge_status (*cui_bridge_run_callback)(void *user);
CUI_BRIDGE_API cui_bridge_status cui_bridge_run(cui_bridge_app *, cui_bridge_run_callback,
                                                void *user);

CUI_BRIDGE_API cui_bridge_status cui_bridge_poll_event(cui_bridge_app *app,
                                                       cui_bridge_event *out_event);
/* CHANGE snapshots retain their value from the triggering frame. Text is copied
 * to destination including NUL. On CAPACITY, required_capacity is set while the
 * event remains queued and other outputs are preserved. Clicks have empty text.
 * The legacy poll_event consumes only CLICK events and skips CHANGE events. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_poll_event_ex(cui_bridge_app *,
                                                          cui_bridge_event_ex *out_event,
                                                          char *destination, uint32_t capacity,
                                                          uint32_t *required_capacity);
CUI_BRIDGE_API cui_bridge_status cui_bridge_node_bounds(cui_bridge_app *app, cui_bridge_node node,
                                                        cui_bridge_rect *out_bounds);
CUI_BRIDGE_API cui_bridge_status cui_bridge_dropdown_part_bounds(cui_bridge_app *, cui_bridge_node,
                                                                 uint32_t menu_part,
                                                                 cui_bridge_rect *out_bounds);
/* NumberInput step buttons are Decrement (1) and Increment (2).
 * Carousel parts are Previous (1), Next (2), and the marker for zero-based
 * slide index i (3+i). Bounds are available from the most recent layout.
 * Disabled controls still have bounds. Absent controls return INVALID_STATE. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_numeric_part_bounds(cui_bridge_app *, cui_bridge_node,
                                                                uint32_t part,
                                                                cui_bridge_rect *out_bounds);
/* Optional owned Icon resources; native-endian fixed-width records.
 * Handles are scoped to the matching app; C callers must retain that app.
 * Foreign wrappers must additionally retain/check owner identity. No raw state,
 * callbacks or bitmap pointers cross this interface. Zero limits select C defaults.
 * Serialized owner thread only, outside step/render; default/shared WASM and
 * CUI_BRIDGE_SLIDER_NO_TLS are unsupported. Same explicit unshared opt-in as Slider.
 * Copy CAPACITY changes only required sizes; other errors leave outputs unchanged.
 * Input/output ranges must be valid, stable and mutually disjoint, including the
 * app/resource graph. Output records require exact size/version initialized; other prior bytes are
 * ignored and success writes canonical zero reserved fields. INPUT reserved
 * words reject.
 * Destroy rejects referenced resources. This group advertises resource utilities.
 * Query Icon presentation separately. Arbitrary loader callbacks stay in direct C. */
typedef struct {
    uint32_t slot, generation;
} cui_bridge_icon_handle_v1;

typedef struct {
    uint32_t struct_size, schema_version, reserved[2];
    uint64_t max_svg_bytes, max_pixels, max_cache_bytes, max_versions;
} cui_bridge_icon_limits_v1;
typedef struct {
    uint32_t struct_size, schema_version, icon_error, reference_count;
    uint64_t parse_count, raster_count, cache_bytes, cache_versions, source_revision;
    uint32_t source_kind, flags;
    cui_bridge_icon_handle_v1 handle;
    uint64_t reserved;
} cui_bridge_icon_info_v1;
typedef struct {
    uint32_t struct_size, schema_version, format, reserved;
    uint32_t width, height, stride, reserved2;
    uint64_t required_bytes, revision;
    float paint_x, paint_y, paint_width, paint_height;
} cui_bridge_icon_bitmap_v1;
enum {
    CUI_BRIDGE_ICON_EMPTY_V1 = 0,
    CUI_BRIDGE_ICON_NAME_V1 = 1,
    CUI_BRIDGE_ICON_PATH_V1 = 2,
    CUI_BRIDGE_ICON_DATA_V1 = 3
};
enum {
    CUI_BRIDGE_ICON_LIMITS_RECORD_V1 = 3,
    CUI_BRIDGE_ICON_INFO_RECORD_V1 = 4,
    CUI_BRIDGE_ICON_BITMAP_RECORD_V1 = 5
};
/* bit0: complete resource/utilities group only. Record kinds3/4/5 are limits,
 * info, bitmap. Other/future kinds return0; no Badge capability or declarations. */
CUI_BRIDGE_API uint32_t cui_bridge_icon_versions(void);
CUI_BRIDGE_API uint32_t cui_bridge_icon_record_size_v1(uint32_t record_kind);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_default_limits_v1(cui_bridge_icon_limits_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_create_v1(cui_bridge_app *,
                                                           const cui_bridge_icon_limits_v1 *,
                                                           cui_bridge_icon_handle_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_destroy_v1(cui_bridge_app *,
                                                            cui_bridge_icon_handle_v1);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_get_info_v1(cui_bridge_app *,
                                                             cui_bridge_icon_handle_v1,
                                                             cui_bridge_icon_info_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_get_limits_v1(cui_bridge_app *,
                                                               cui_bridge_icon_handle_v1,
                                                               cui_bridge_icon_limits_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_set_limits_v1(cui_bridge_app *,
                                                               cui_bridge_icon_handle_v1,
                                                               const cui_bridge_icon_limits_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_set_source_v1(cui_bridge_app *,
                                                               cui_bridge_icon_handle_v1,
                                                               uint32_t kind, const char *,
                                                               uint32_t byte_length);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_get_source_v1(cui_bridge_app *,
                                                               cui_bridge_icon_handle_v1,
                                                               uint32_t *kind, char *,
                                                               uint32_t capacity,
                                                               uint32_t *required);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_reload_v1(cui_bridge_app *,
                                                           cui_bridge_icon_handle_v1);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_collect_v1(cui_bridge_app *,
                                                            cui_bridge_icon_handle_v1);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_asset_put_v1(cui_bridge_app *,
                                                              cui_bridge_icon_handle_v1,
                                                              const char *path, uint32_t path_bytes,
                                                              const char *svg, uint32_t svg_bytes);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_asset_remove_v1(cui_bridge_app *,
                                                                 cui_bridge_icon_handle_v1,
                                                                 const char *path,
                                                                 uint32_t path_bytes);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_asset_clear_v1(cui_bridge_app *,
                                                                cui_bridge_icon_handle_v1);
CUI_BRIDGE_API uint32_t cui_bridge_icon_catalog_count_v1(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_catalog_entry_v1(
    uint32_t index, uint32_t *is_default, char *name, uint32_t name_capacity,
    uint32_t *name_required, char *path, uint32_t path_capacity, uint32_t *path_required);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_query_v1(const char *, uint32_t,
                                                          uint32_t *availability);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_asset_copy_v1(const char *, uint32_t, char *,
                                                               uint32_t capacity,
                                                               uint32_t *required);
/* Operational prepare errors return bridge OK plus exact cui_icon_error0..5.
 * Returned bitmap is an owned copy of packed straight RGBA8 rows, never a view. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_prepare_v1(cui_bridge_app *,
                                                            cui_bridge_icon_handle_v1, float width,
                                                            float height, const float transform[6],
                                                            uint32_t *icon_error);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_bitmap_copy_v1(cui_bridge_app *,
                                                                cui_bridge_icon_handle_v1,
                                                                cui_bridge_icon_bitmap_v1 *,
                                                                unsigned char *, uint32_t capacity,
                                                                uint32_t *required);

/* Optional resource artwork for an already configured Spinner. Bit 0
 * advertises both V1 accessors. A same-app Icon handle overrides the
 * configured catalog key. Pass {0,0} to restore that key or the default
 * Loader. The Spinner holds a reference until replacement, clear or removal.
 * Actual changes clear its current sample and preserve its motion clock.
 * Reads return EMPTY without a bound resource and leave output untouched on
 * error. Call on the app owner thread outside step. After each successful
 * frame begin, the bridge collects older raster variants on bound resources.
 * Size the cache for the preceding active raster and this frame's variants.
 * Artwork errors leave an empty square and no current sample. The next
 * painted submission restarts motion after such a gap. */
CUI_BRIDGE_API uint32_t cui_bridge_spinner_icon_resource_versions(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_spinner_set_icon_resource_v1(cui_bridge_app *,
                                                                         cui_bridge_node,
                                                                         cui_bridge_icon_handle_v1);
CUI_BRIDGE_API cui_bridge_status cui_bridge_spinner_get_icon_resource_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_icon_handle_v1 *);

enum {
    CUI_BRIDGE_RATING_HALF_STEPS_V1 = 1u << 0,
    CUI_BRIDGE_RATING_HOVER_PREVIEW_V1 = 1u << 1,
    CUI_BRIDGE_RATING_STEP_DOWN_FILLED_V1 = 1u << 2,
    CUI_BRIDGE_RATING_CLEARABLE_V1 = 1u << 3,
    CUI_BRIDGE_RATING_READONLY_V1 = 1u << 4,
    CUI_BRIDGE_RATING_CUSTOM_FILL_V1 = 1u << 5,
    CUI_BRIDGE_RATING_CUSTOM_OUTLINE_V1 = 1u << 6,
    CUI_BRIDGE_RATING_CUSTOM_PREVIEW_V1 = 1u << 7
};
typedef struct {
    uint32_t struct_size, schema_version, flags, design_size;
    float width;
    uint32_t fill_rgba, outline_rgba, preview_rgba;
    cui_bridge_icon_handle_v1 outline_icon, fill_icon;
} cui_bridge_rating_config_v1;
/* Optional retained Rating presenter. Exact size and schema 1. Use the
 * shared design size values (0 inherits). Width 0 uses natural layout;
 * explicit widths are finite logical pixels in [1,4096].
 * Color words use 0xRRGGBBAA. Absent overrides require zero words.
 * {0,0} selects the built-in star for that mask. Each nonzero handle must
 * belong to this app and pins one resource reference until changed or reset.
 * Unpreparable masks fall back independently to stars.
 * Copy configuration between steps on the owner thread. NULL resets to the
 * legacy integer presenter and inherited size. The shared design-size
 * setter also updates the copied size. The existing value, maximum and
 * queued aggregate CHANGE rules apply, including normalization on the next step.
 * Get requires an initialized size/version and returns EMPTY when unconfigured.
 * Errors preserve config, references and outputs. */
CUI_BRIDGE_API uint32_t cui_bridge_rating_config_size_v1(void);
CUI_BRIDGE_API cui_bridge_status cui_bridge_rating_configure_v1(
    cui_bridge_app *, cui_bridge_node, const cui_bridge_rating_config_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_rating_get_config_v1(cui_bridge_app *, cui_bridge_node,
                                                                 cui_bridge_rating_config_v1 *);

/* Optional configured presentation for a retained Icon. Fixed-width,
 * native-endian records use exact size and schema_version=1. RGBA numbers
 * are 0xRRGGBBAA. Flags express presence, including explicit zero. */
enum {
    CUI_BRIDGE_ICON_WIDTH_V1 = 1u << 0,
    CUI_BRIDGE_ICON_HEIGHT_V1 = 1u << 1,
    CUI_BRIDGE_ICON_COLOR_V1 = 1u << 2,
    CUI_BRIDGE_ICON_INHERITED_COLOR_V1 = 1u << 3,
    CUI_BRIDGE_ICON_OPACITY_V1 = 1u << 4,
    CUI_BRIDGE_ICON_TRANSFORM_V1 = 1u << 5,
    CUI_BRIDGE_ICON_DECORATIVE_V1 = 1u << 6,
    CUI_BRIDGE_ICON_STYLE_V1 = 1u << 7,
    CUI_BRIDGE_ICON_CONSTRAINTS_V1 = 1u << 8,
    CUI_BRIDGE_ICON_DEBUG_PLACEHOLDER_V1 = 1u << 9
};
enum {
    CUI_BRIDGE_ICON_BOX_ROW_V1 = 1u << 0,
    CUI_BRIDGE_ICON_BOX_CLIP_V1 = 1u << 1,
    CUI_BRIDGE_ICON_BOX_CORNERS_V1 = 1u << 2,
    CUI_BRIDGE_ICON_BOX_BORDER_EDGES_V1 = 1u << 3,
    CUI_BRIDGE_ICON_BOX_FIXED_WIDTH_V1 = 1u << 4,
    CUI_BRIDGE_ICON_BOX_FIXED_HEIGHT_V1 = 1u << 5,
    CUI_BRIDGE_ICON_BOX_LAYOUT_ONLY_V1 = 1u << 6,
    CUI_BRIDGE_ICON_BOX_INERT_V1 = 1u << 7,
    CUI_BRIDGE_ICON_BOX_OPACITY_V1 = 1u << 8,
    CUI_BRIDGE_ICON_BOX_WIDTH_PERCENT_V1 = 1u << 9,
    CUI_BRIDGE_ICON_BOX_HEIGHT_PERCENT_V1 = 1u << 10,
    CUI_BRIDGE_ICON_BOX_PADDING_EDGES_V1 = 1u << 11
};
enum {
    CUI_BRIDGE_ICON_MIN_WIDTH_V1 = 1u << 0,
    CUI_BRIDGE_ICON_MIN_HEIGHT_V1 = 1u << 1,
    CUI_BRIDGE_ICON_MAX_WIDTH_V1 = 1u << 2,
    CUI_BRIDGE_ICON_MAX_HEIGHT_V1 = 1u << 3
};
typedef struct {
    uint32_t struct_size, schema_version, flags, reserved;
    float width, height, padding, gap, radius;
    uint32_t background_rgba, border_rgba;
    float border_width;
    uint32_t align_x, align_y; /* START=0, CENTER=1, END=2 */
    float offset_x, offset_y;
    float corners[4], border_edges[4];                      /* TL,TR,BL,BR and L,R,T,B */
    float max_width, max_height, opacity, padding_edges[4]; /* L,R,T,B */
    uint32_t reserved_tail;
} cui_bridge_icon_style_v1;
typedef struct {
    uint32_t struct_size, schema_version, flags, reserved;
    float min_width, min_height, max_width, max_height;
} cui_bridge_icon_constraints_v1;
typedef struct {
    uint32_t struct_size, schema_version, flags, size, design_size, reserved[3];
    float custom_size, inherited_text_size, width, height, opacity, rem_size;
    uint32_t color_rgba, inherited_color_rgba;
    float transform[6]; /* a,b,c,d,tx,ty */
    cui_bridge_icon_style_v1 style;
    cui_bridge_icon_constraints_v1 constraints;
    uint32_t reserved_tail[2];
} cui_bridge_icon_options_v1;
typedef struct {
    uint32_t struct_size, schema_version, icon_error, frame_status;
    cui_bridge_node node;
    uint64_t frame_sequence, reserved;
} cui_bridge_icon_result_v1;
enum {
    CUI_BRIDGE_ICON_STYLE_RECORD_V1 = 0,
    CUI_BRIDGE_ICON_CONSTRAINTS_RECORD_V1 = 1,
    CUI_BRIDGE_ICON_OPTIONS_RECORD_V1 = 2,
    CUI_BRIDGE_ICON_RESULT_RECORD_V1 = 3
};
/* bit0: all V1 presentation operations. Independent of resource size indices. */
CUI_BRIDGE_API uint32_t cui_bridge_icon_presentation_versions(void);
CUI_BRIDGE_API uint32_t cui_bridge_icon_presentation_record_size_v1(uint32_t kind);
/* Size is INHERITED=0 through CUSTOM=5. Design size follows CUI_DESIGN_*.
 * Copy options and strict UTF-8 name (<=4096 bytes, no NUL in the span).
 * Absent nested records are all zero. Present records have their own headers.
 * See the Icon component for layout/paint precedence and ignored box fields.
 * Resource references survive frames. Legacy text/visual-size setters reject
 * until reset. All entry points require serialized use on the app owner thread. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_configure_node_v1(
    cui_bridge_app *, cui_bridge_node, cui_bridge_icon_handle_v1,
    const cui_bridge_icon_options_v1 *, const char *name, uint32_t name_bytes);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_get_node_config_v1(cui_bridge_app *,
                                                                    cui_bridge_node,
                                                                    cui_bridge_icon_handle_v1 *,
                                                                    cui_bridge_icon_options_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_copy_node_name_v1(cui_bridge_app *,
                                                                   cui_bridge_node, char *,
                                                                   uint32_t capacity,
                                                                   uint32_t *required);
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_reset_node_v1(cui_bridge_app *, cui_bridge_node);
/* EMPTY until invoked in the latest admitted step. The copied Icon error and
 * whole-frame status are independent. Reads never prepare or paint. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_icon_get_node_result_v1(cui_bridge_app *,
                                                                    cui_bridge_node,
                                                                    cui_bridge_icon_result_v1 *);

/* Optional zero-flow Badge indicator around ordinary retained children.
 * Size follows C control sizes: medium=0, small=1, large=2, xsmall=3.
 * Design size follows CUI_DESIGN_*. V1 records are exact-size, native-endian.
 * RGBA numbers are 0xRRGGBBAA; custom color includes transparent black.
 * Count and maximum must fit the target's size_t. Count=0 omits the indicator.
 * ICON accepts an owned resource with Icon options, or a nonempty catalog name.
 * COUNT and DOT use neither. The optional copied name labels the indicator. */
enum {
    CUI_BRIDGE_BADGE_COUNT_V1 = 0,
    CUI_BRIDGE_BADGE_DOT_V1 = 1,
    CUI_BRIDGE_BADGE_ICON_V1 = 2,
    CUI_BRIDGE_BADGE_CUSTOM_COLOR_V1 = 1u << 0,
    CUI_BRIDGE_BADGE_ICON_OBSERVED_V1 = 1u << 0
};
typedef struct {
    uint32_t struct_size, schema_version, reserved[2];
    uint32_t variant, size, design_size, flags;
    uint64_t count, maximum;
    uint32_t color_rgba, reserved_tail;
    cui_bridge_icon_handle_v1 artwork;
} cui_bridge_badge_config_v1;
typedef struct {
    uint32_t struct_size, schema_version, submitted, icon_error;
    cui_bridge_node node;
    uint64_t frame_sequence;
    uint32_t frame_status, flags;
} cui_bridge_badge_result_v1;
enum {
    CUI_BRIDGE_BADGE_CONFIG_RECORD_V1 = 0,
    CUI_BRIDGE_BADGE_RESULT_RECORD_V1 = 1,
    CUI_BRIDGE_BADGE_NAME_V1 = 0,
    CUI_BRIDGE_BADGE_NAMED_ICON_V1 = 1
};
/* bit0: complete configured Badge V1 group. */
CUI_BRIDGE_API uint32_t cui_bridge_badge_versions(void);
CUI_BRIDGE_API uint32_t cui_bridge_badge_record_size_v1(uint32_t kind);
CUI_BRIDGE_API cui_bridge_status cui_bridge_badge_default_config_v1(cui_bridge_badge_config_v1 *);
/* Create or replace atomically. Strings copy strict UTF-8, at most 4096 bytes
 * each, excluding NUL. Supply artwork options only with a nonzero handle.
 * Use the matching app on its owner thread, outside steps. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_badge_create_v1(
    cui_bridge_app *, cui_bridge_node parent, const char *key, const cui_bridge_badge_config_v1 *,
    const cui_bridge_icon_options_v1 *, const char *name, uint32_t name_bytes,
    const char *named_icon, uint32_t icon_bytes, cui_bridge_node *);
CUI_BRIDGE_API cui_bridge_status
cui_bridge_badge_configure_v1(cui_bridge_app *, cui_bridge_node, const cui_bridge_badge_config_v1 *,
                              const cui_bridge_icon_options_v1 *, const char *name,
                              uint32_t name_bytes, const char *named_icon, uint32_t icon_bytes);
/* Both output records need their exact headers. When no owned artwork is
 * configured, the output Icon options contain only their header. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_badge_get_config_v1(cui_bridge_app *, cui_bridge_node,
                                                                cui_bridge_badge_config_v1 *,
                                                                cui_bridge_icon_options_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_badge_copy_text_v1(cui_bridge_app *, cui_bridge_node,
                                                               uint32_t field, char *,
                                                               uint32_t capacity,
                                                               uint32_t *required);
/* Result is EMPTY until invoked in the latest admitted step. Inspect the flag
 * before interpreting icon_error. Frame status and submission are separate. */
CUI_BRIDGE_API cui_bridge_status cui_bridge_badge_get_result_v1(cui_bridge_app *, cui_bridge_node,
                                                                cui_bridge_badge_result_v1 *);
CUI_BRIDGE_API cui_bridge_status cui_bridge_badge_indicator_bounds_v1(cui_bridge_app *,
                                                                      cui_bridge_node,
                                                                      cui_bridge_rect *);

CUI_BRIDGE_API cui_bridge_status cui_bridge_request_close(cui_bridge_app *app);

#ifdef __cplusplus
}
#endif
#endif
