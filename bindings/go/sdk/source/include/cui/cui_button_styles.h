/* SPDX-License-Identifier: MIT */
#ifndef CUI_BUTTON_STYLES_H
#define CUI_BUTTON_STYLES_H
#include "cui_background.h"
#include "cui_components.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Fully initialized paint. Geometry, border widths, clipping, layout and input
 * fields of root are inspection-only; patches copy only the listed fields. */
typedef struct {
    cui_box root;
    cui_color foreground;
} cui_button_style_paint;
enum {
    CUI_BUTTON_PAINT_BACKGROUND = 1u << 0,
    CUI_BUTTON_PAINT_BORDER = 1u << 1,
    CUI_BUTTON_PAINT_FOREGROUND = 1u << 2,
    CUI_BUTTON_PAINT_RADIUS = 1u << 3,
    CUI_BUTTON_PAINT_CORNERS = 1u << 4,
    CUI_BUTTON_PAINT_OPACITY = 1u << 5
};
typedef struct {
    unsigned fields; /* Explicit presence: zero/transparent values are valid. */
    cui_button_style_paint paint;
} cui_button_paint_patch;
typedef enum {
    CUI_BUTTON_STYLE_INSTANCE = CUI_STATE_BACKGROUND_NORMAL,
    CUI_BUTTON_STYLE_HOVER = CUI_STATE_BACKGROUND_HOVERED,
    CUI_BUTTON_STYLE_ACTIVE = CUI_STATE_BACKGROUND_PRESSED,
    CUI_BUTTON_STYLE_SELECTED = CUI_STATE_BACKGROUND_SELECTED,
    CUI_BUTTON_STYLE_DISABLED = CUI_STATE_BACKGROUND_DISABLED,
    CUI_BUTTON_STYLE_FOCUS = CUI_STATE_BACKGROUND_FOCUSED
} cui_button_style_phase;
typedef struct {
    cui_id id;
    cui_button_style_phase phase;
    bool hovered, pressed, focus_visible;
    bool selected, open, disabled, loading;
} cui_button_style_info;
/* Synchronous borrowed pure paint calculation. Do not call CUI, queue/consume
 * input, submit children, mutate owner/options/styles, or reenter submission.
 * current/info/out expire on return; out starts zero. No callback/user retention.
 * Unknown masks or invalid present numeric values discard the whole patch;
 * geometry writes are ignored. Opacity must be finite0..1, radii finite>=0. */
typedef void (*cui_button_style_fn)(void *user, const cui_button_style_info *info,
                                    const cui_button_style_paint *current,
                                    cui_button_paint_patch *out);
typedef struct {
    cui_button_style_fn instance, hovered, active, selected, disabled, focused;
    void *user;
} cui_button_styles;
/* Component caller-instance replay: normal+instance; eligible pointer layer;
 * selected/open+selected callback+instance replay; disabled+disabled callback+
 * instance replay; loading fade; existing focus paint+focused callback. Instance
 * runs once, its value patch is replayed without calling it again. This differs
 * from Base/Checkbox state-over-instance ordering. Pressed suppresses hover;
 * disabled/loading suppress pointer callbacks; selected/open suppress both.
 * Loading multiplies root opacity by0.8 unless disabled. Focus follows existing
 * focus-visible/hide-focus-ring gates. Zero styles preserve legacy behavior.
 * CORNERS copies custom_corners+corner_radii; OPACITY sets custom_opacity=true.
 * No event-facade/group bridge, arbitrary Styled/layout/font/gradient/shadow API. */
bool cui_button_styled_ex(cui_context *, cui_id, const cui_theme *, cui_str, cui_button_options,
                          cui_button_styles);
/* Paint only: caller registers the Button; no input reduction or semantics. */
void cui_button_styled_paint(cui_context *, cui_id, const cui_theme *, cui_str, cui_button_options,
                             cui_button_styles);
/* Additive shadow-aware facade. Existing records above keep their ABI/rules.
 * New patches accept the six scalar bits plus SHADOWS; fixed arrays are owned
 * values, never retained callback pointers. No gradients/font/layout refinement. */
enum { CUI_BUTTON_SURFACE_SHADOWS = 1u << 6 };
typedef struct {
    unsigned rejected_phases; /* 1u << phase; zeroed on entry, independently of activation. */
} cui_button_surface_status;
typedef struct {
    cui_button_style_paint paint;
    size_t shadow_count;
    cui_box_shadow shadows[CUI_BOX_SHADOW_MAX];
} cui_button_surface_paint;
typedef struct {
    unsigned fields;
    cui_button_surface_paint value;
} cui_button_surface_patch;
/* Same borrowed pure-calculation rules as cui_button_style_fn. out starts zero.
 * Whole invalid patches are ignored and reported through optional status;
 * later eligible phases continue. Scalars use the old presence bits, but NEW
 * facade radii/corners are bounded to [0,16384]. Shadows: <=8 mixed layers,
 * sigma [0,256], offset/spread [-4096,4096], all finite and valid kinds.
 * A nonempty list requires final effective root radii within [0,16384], including
 * options-derived radii; otherwise the whole phase patch is rejected. Unused
 * entries/absent fields are ignored. No Core error for rejected phase patches. */
typedef void (*cui_button_surface_fn)(void *user, const cui_button_style_info *info,
                                      const cui_button_surface_paint *current,
                                      cui_button_surface_patch *out);
typedef struct {
    cui_button_surface_fn instance, hovered, active, selected, disabled, focused;
    void *user;
} cui_button_surface_styles;
/* Normal+instance; eligible pointer phase; selected/open+callback+instance replay;
 * disabled colors+shadow clear+callback+instance replay; loading opacity *0.8;
 * existing focus paint+focused callback. Instance runs once. Present SHADOWS
 * replaces the entire list (zero clears DROP+INSET); absent inherits. Frame-local,
 * no builtin/default shadow. Resolved root corners are used for every layer.
 * status may be NULL; bool remains the existing aggregate activation result.
 * Input/semantics/actions/content retain their existing exactly-once behavior.
 * Later element setters/bridge overrides replace this decoration normally.
 * Existing event APIs and retained builders do not accept these callbacks. */
bool cui_button_surface_ex(cui_context *, cui_id, const cui_theme *, cui_str, cui_button_options,
                           cui_button_surface_styles, cui_button_surface_status *);
/* Independently registered owner, paint only: no semantics/input reduction. */
void cui_button_surface_paint_only(cui_context *, cui_id, const cui_theme *, cui_str,
                                   cui_button_options, cui_button_surface_styles,
                                   cui_button_surface_status *);
typedef enum {
    CUI_BUTTON_FOCUS_LEGACY,
    CUI_BUTTON_FOCUS_VARIANT,
    CUI_BUTTON_FOCUS_OUTER_RING
} cui_button_focus_mode;
/* Same activation and geometry as cui_button_ex. VARIANT tints an existing
 * explicit, Default or Outline border without resizing it. Borderless Ghost
 * draws on the edge, Link/Text outside, and filled variants inside the fill.
 * OUTER_RING adds a translucent outside band and tints structural borders.
 * Both modes honor focus-visible and hide_focus_ring. Invalid mode omits the
 * button and returns false. Legacy callers keep their existing focus paint. */
bool cui_button_focus_ex(cui_context *, cui_id, const cui_theme *, cui_str, cui_button_options,
                         cui_button_focus_mode);
/* The selected treatment runs before the focused callback. The callback
 * refines the resolved paint and shadow layers. BORDER refers to the
 * structural border; the focus band uses the mode's color. Resolved corner
 * radii and opacity apply to the decoration. Invalid modes omit submission
 * and callbacks. Surface variants still zero the optional status on entry. */
bool cui_button_styled_focus_ex(cui_context *, cui_id, const cui_theme *, cui_str,
                                cui_button_options, cui_button_styles, cui_button_focus_mode);
void cui_button_styled_focus_paint(cui_context *, cui_id, const cui_theme *, cui_str,
                                   cui_button_options, cui_button_styles, cui_button_focus_mode);
bool cui_button_surface_focus_ex(cui_context *, cui_id, const cui_theme *, cui_str,
                                 cui_button_options, cui_button_surface_styles,
                                 cui_button_focus_mode, cui_button_surface_status *);
void cui_button_surface_focus_paint_only(cui_context *, cui_id, const cui_theme *, cui_str,
                                         cui_button_options, cui_button_surface_styles,
                                         cui_button_focus_mode, cui_button_surface_status *);
/* Optional root background overrides. NULL uses the fallback for that state.
 * Each brush is copied before input callbacks. No pointers survive submission. */
typedef cui_state_backgrounds cui_button_backgrounds;
typedef struct {
    cui_button_surface_styles styles;
    cui_button_backgrounds backgrounds;
    cui_button_focus_mode focus_mode;
} cui_button_surface_v2_options;
/* In a frame with V2 backgrounds enabled, paint the disabled brush if
 * disabled. Otherwise a visible focus brush takes precedence when the focus
 * ring is visible. Then choose selected/open, eligible press, eligible hover,
 * or normal. Missing non-disabled brushes fall back to normal. Missing
 * disabled/normal use the resolved surface fill. A present transparent brush
 * replaces the fill. Brushes only affect the root fill, after scalar styles;
 * corner, opacity, shadow and focus decoration continue to compose.
 *
 * V1 and V2 without background support use the ordinary surface colors.
 * Invalid supplied brushes are omitted and OR their phase into rejected_phases
 * (normal is INSTANCE). This does not suppress activation or valid styles. */
bool cui_button_surface_ex_v2(cui_context *, cui_id, const cui_theme *, cui_str, cui_button_options,
                              cui_button_surface_v2_options, cui_button_surface_status *);
/* Paint an independently registered Button with surface styles and Draw V2
 * brushes. This submits no semantics and does not reduce events. */
void cui_button_surface_paint_only_v2(cui_context *, cui_id, const cui_theme *, cui_str,
                                      cui_button_options, cui_button_surface_v2_options,
                                      cui_button_surface_status *);
/* Shared focus treatment for the joined children of cui_button_group_ex.
 * Existing edge widths are preserved in opt-in modes. The outside band paints
 * in sibling order and uses ancestor clipping. A one-child group uses the
 * standalone treatment. Invalid mode returns false before submission. */
bool cui_button_group_focus_ex(cui_context *, cui_id, const cui_theme *,
                               const cui_button_group_styled_item *, bool *selected, size_t count,
                               cui_button_group_style_workspace *, cui_button_group_style_options,
                               cui_button_focus_mode, cui_button_group_result *);
/* Allocate and zero once. The group and style snapshots are scratch space.
 * Inspect status[0..count) after submission. Each entry is cleared before use. */
typedef struct {
    cui_button_group_style_workspace group;
    cui_button_surface_styles styles[CUI_BUTTON_GROUP_MAX_ITEMS];
    cui_button_surface_status status[CUI_BUTTON_GROUP_MAX_ITEMS];
} cui_button_group_surface_workspace;
/* Same input, selection, layout and focus contract as cui_button_group_focus_ex.
 * Pass count parallel style descriptors, or NULL for default paint. Descriptors
 * are copied before dispatch. Callbacks and userdata are borrowed until return.
 * Selection paint sees the final controlled value. Joined sides stay square;
 * radius and corner patches only affect the exposed corners. Border widths
 * stay under group control. Each child paints its own shadows in group order.
 * Layout-only submissions skip paint callbacks. Inert children can still paint.
 * Status is independent of activation and selection. Workspace, selected and
 * result storage must be disjoint. Do not reuse a workspace during callbacks. */
bool cui_button_group_surface_ex(cui_context *, cui_id, const cui_theme *,
                                 const cui_button_group_styled_item *, bool *selected, size_t count,
                                 const cui_button_surface_styles *,
                                 cui_button_group_surface_workspace *,
                                 cui_button_group_style_options, cui_button_focus_mode,
                                 cui_button_group_result *);
typedef struct {
    const cui_button_surface_styles *styles;
    const cui_button_backgrounds *backgrounds;
    cui_button_focus_mode focus_mode;
} cui_button_group_surface_v2_options;
/* Scratch storage for copied background values. */
typedef cui_state_background_snapshot cui_button_background_snapshot;
/* Zero the group workspace before first use. Inspect surface.status[0..count)
 * after submission. All other fields are scratch storage. */
typedef struct {
    cui_button_group_surface_workspace surface;
    cui_button_background_snapshot backgrounds[CUI_BUTTON_GROUP_MAX_ITEMS];
} cui_button_group_surface_v2_workspace;
/* Same joins, selection and callback order as cui_button_group_surface_ex.
 * Optional styles and backgrounds each have count entries in item order.
 * Descriptors and brushes are copied before any selection or action callback.
 * A segment uses the standalone V2 precedence and V1 fallback. Its own final
 * box anchors a gradient and joined edges stay square. Each status combines
 * invalid background and style phase bits, independently of selection.
 * Workspace, selection, descriptors, brushes and result must occupy separate
 * storage. Never reuse the workspace during a callback. */
bool cui_button_group_surface_ex_v2(cui_context *, cui_id, const cui_theme *,
                                    const cui_button_group_styled_item *, bool *selected,
                                    size_t count, cui_button_group_surface_v2_workspace *,
                                    cui_button_group_style_options,
                                    cui_button_group_surface_v2_options, cui_button_group_result *);
/* Horizontal join that flows into rows. A positive child width overrides the
 * nominal segment width (finite, in (0,4096] logical px). Explicit box width,
 * max_width or a resolvable column width determines the available space.
 * In an unresolved parent without an explicit width or cap, use one row.
 * Segments wider than the inner width shrink to fit alone. box.gap is the
 * vertical row gap. Each row has independent joins. Child IDs, activation
 * order, callback lifetimes and V2 paint rules are the same as above. */
bool cui_button_group_wrap_ex(cui_context *, cui_id, const cui_theme *,
                              const cui_button_group_styled_item *, bool *selected, size_t count,
                              cui_button_group_surface_v2_workspace *,
                              cui_button_group_style_options, float segment_width,
                              cui_button_group_surface_v2_options, cui_button_group_result *);
#ifdef __cplusplus
}
#endif
#endif
