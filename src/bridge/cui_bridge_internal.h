/* SPDX-License-Identifier: MIT */
#ifndef CUI_BRIDGE_INTERNAL_H
#define CUI_BRIDGE_INTERNAL_H
#include "cui/cui_bridge.h"
#include "cui/cui_button_styles.h"
#include "cui/cui_carousel.h"
#include "cui/cui_chart.h"
#include "cui/cui_clipboard.h"
#include "cui/cui_command_events.h"
#include "cui/cui_components.h"
#include "cui/cui_dock.h"
#include "cui/cui_draw_v2.h"
#include "cui/cui_editor.h"
#include "cui/cui_media.h"
#include "cui/cui_message.h"
#include "cui/cui_platform.h"
#include "cui/cui_plot_view.h"
#include "cui/cui_questionnaire.h"
#include "cui/cui_resizable.h"
#include "cui/cui_root.h"
#include "cui/cui_settings.h"
#include "cui/cui_sidebar.h"
#include "cui/cui_speech.h"
#include "cui/cui_table.h"
#include "cui/cui_text.h"
#include "cui/cui_text_view.h"
#include "cui/cui_tree_events.h"
#include "cui/cui_virtual_scroll.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct bridge_slider_app bridge_slider_app;
typedef struct bridge_time_app bridge_time_app;
typedef struct bridge_icon_app bridge_icon_app;
typedef struct bridge_skeleton_app bridge_skeleton_app;
typedef struct bridge_spinner_app bridge_spinner_app;
typedef struct bridge_radio_hint bridge_radio_hint;
typedef struct bridge_text_view_owned bridge_text_view_owned;
typedef struct bridge_chart_owned bridge_chart_owned;
typedef struct bridge_chart_tooltip_owned bridge_chart_tooltip_owned;
typedef struct bridge_plot_viewport_owned bridge_plot_viewport_owned;
typedef struct bridge_sidebar_owned bridge_sidebar_owned;
typedef struct bridge_speech_owned bridge_speech_owned;
typedef struct bridge_questionnaire_owned bridge_questionnaire_owned;
typedef struct bridge_part_shadows bridge_part_shadows;
typedef struct bridge_radio_paints bridge_radio_paints;
typedef struct bridge_button_paints bridge_button_paints;
typedef struct bridge_button_group_draw_v2 bridge_button_group_draw_v2;
typedef struct bridge_radio_group_draw_v2 bridge_radio_group_draw_v2;
typedef struct bridge_dock_owned bridge_dock_owned;
typedef struct bridge_dock_toolbar_layout bridge_dock_toolbar_layout;
typedef struct bridge_settings_owned bridge_settings_owned;
typedef struct {
    cui_clipboard_state state;
    char *value;
    size_t value_length;
    bool capture;
} bridge_clipboard_owned;
typedef struct bridge_data_table_owned bridge_data_table_owned;
typedef struct bridge_table_columns bridge_table_columns;
typedef struct bridge_rating_configured bridge_rating_configured;
typedef struct bridge_disclosure_headings bridge_disclosure_headings;
typedef struct bridge_disclosure_titles bridge_disclosure_titles;
typedef struct bridge_kbd_owned bridge_kbd_owned;
typedef struct bridge_dialog_owned bridge_dialog_owned;
typedef struct bridge_date_actions bridge_date_actions;
typedef struct bridge_date_entry bridge_date_entry;
typedef struct bridge_date_time bridge_date_time;
typedef struct bridge_date_availability bridge_date_availability;
typedef struct bridge_color_popup bridge_color_popup;
typedef struct bridge_popover_owned bridge_popover_owned;
typedef struct bridge_hover_card_owned bridge_hover_card_owned;
typedef struct bridge_tabs_owned bridge_tabs_owned;
typedef struct bridge_command_groups bridge_command_groups;
typedef struct bridge_responsive_panes bridge_responsive_panes;
typedef struct bridge_flow_scroll bridge_flow_scroll;
enum { BRIDGE_TREE_ITEM_LIMIT = 64 };
typedef struct {
    cui_tree_selection set;
    cui_id keys[BRIDGE_TREE_ITEM_LIMIT];
} bridge_tree_selection;
typedef enum {
    BRIDGE_STEPPER_BUTTONS,
    BRIDGE_STEPPER_FIXED,
    BRIDGE_STEPPER_FILL,
    BRIDGE_STEPPER_WRAPPED_FILL,
    BRIDGE_STEPPER_CENTERED_FILL
} bridge_stepper_layout;
typedef struct {
    cui_bridge_input_layout_v1 layout;
    char *placeholder;
} bridge_input_presentation;
typedef struct {
    uint16_t modifier_masks[CUI_BRIDGE_KEY_PAGE_DOWN + 1];
} bridge_edit_shortcuts;

typedef struct {
    cui_tree_drop_state state;
    uint32_t mode, group;
} bridge_tree_drag;
typedef struct {
    uint32_t generation;
    bool live;
    cui_bridge_kind kind;
    uint32_t parent, first_child, last_child, next_sibling;
    cui_id id;
    char *key, *text, *detail;
    bridge_clipboard_owned *clipboard;
    bridge_kbd_owned *kbd;
    cui_bridge_kbd_style_v1 *kbd_style;
    float gap, custom_radius;
    bridge_responsive_panes *responsive_panes;
    cui_bridge_container_layout_v1 *container_layout;
    cui_bridge_label_layout_v1 *label_layout;
    uint32_t label_max_lines;
    cui_bridge_text_gradient_v1 *label_gradient;
    cui_bridge_button_variant variant;
    cui_bridge_button_size size;
    char *avatar_placeholder;
    bool avatar_identity, avatar_custom_hue, avatar_anonymous;
    unsigned avatar_hue;
    bridge_stepper_layout stepper_layout;
    unsigned stepper_density;
    bool stepper_vertical;
    cui_bridge_button_rounding rounding;
    bool disabled, custom_hover, radio_item_content, radio_custom_tab_index;
    bool notification_auto_hide, notification_close_activation, dock_panel_closable;
    uint8_t scroll_axes, status_severity;
    bool scroll_keyboard;
    uint8_t notification_slot_role, sidebar_slot_role, table_cell_span, table_part,
        message_slot_role;
    cui_bridge_notification_card_style_v1 *notification_card_style;
    cui_bridge_notification_close_style_v1 *notification_close_style;
    cui_color hover;
    cui_bridge_box_shadows_v1 shadows;
    bridge_part_shadows *part_shadows;
    bridge_radio_paints *radio_paints;
    bridge_button_paints *button_paints;
    /* One palette per target, or an array for a control with styled parts. */
    cui_state_background_snapshot *state_backgrounds;
    cui_command_part_style_v1 *command_part_styles;
    cui_bridge_text_gradient_v1 *command_text_gradients;
    cui_command_typography_v1 *command_typography;
    cui_bridge_disclosure_config_v1 *disclosure_config;
    cui_disclosure_trigger_style *disclosure_style;
    bridge_disclosure_headings *disclosure_headings;
    bridge_disclosure_titles *disclosure_titles;
    cui_disclosure_separator_style *disclosure_divider;
    cui_button_state button_state;
    uint64_t button_activation_frame;
    cui_checkbox_state checkbox_state;
    cui_switch_state switch_state;
    cui_hover_state toggle_state;
    bool checked;
    double value, minimum, maximum, step;
    cui_edit *edit;
    char *edit_buffer;
    cui_input_state input_state;
    bridge_input_presentation *input_presentation;
    bridge_edit_shortcuts *suppressed_edit_keys;
    cui_text_input_purpose input_password_purpose;
    bool input_submit_notifications, input_used;
    cui_textarea_state textarea_state;
    cui_textarea_line *textarea_lines;
    cui_bridge_textarea_layout_v1 *textarea_layout;
    cui_number_state number_state;
    cui_radio_group_state radio_group_state;
    cui_choice_popup choice_popup;
    cui_menu_tree_state menu_state;
    cui_surface_state surface_state;
    bridge_dialog_owned *dialog;
    cui_bridge_sheet_config_v1 *sheet;
    cui_sheet_style_v1 *sheet_style;
    cui_sheet_insets_v1 *sheet_insets;
    uint8_t sheet_slot;
    uint8_t dialog_slot_role, dialog_action;
    cui_bridge_node anchor;
    bridge_popover_owned *popover;
    cui_bridge_popover_style_v1 *popover_style;
    cui_rect tracked_popover_anchor;
    uint64_t popover_measure_frame, popover_bounds_frame, popover_link_frame;
    uint32_t popover_link_slot;
    bool popover_focus_pending;
    cui_hover_state hover_state;
    bridge_hover_card_owned *hover_card;
    cui_marker_state marker_state;
    cui_shimmer_state shimmer_state;
    float visual_width, visual_height;
    float flow_height_reservation;
    float form_label_width, form_inline_min_width;
    cui_list_state list_state;
    bridge_rating_configured *rating;
    uint32_t total;
    uint32_t step_status;
    cui_scroll_state scroll_state;
    float content_width, content_height;
    cui_title_bar_state title_bar_state;
    cui_attachment_state *attachment_state;
    uint32_t attachment_actions;
    uint32_t attachment_role;
    cui_bridge_attachment_status attachment_status;
    cui_bridge_attachment_config_v1 *attachment_config;
    cui_image_state image_state;
    cui_image_frame image_frame;
    unsigned char *image_pixels;
    cui_tree_model *tree_model;
    cui_tree_node *tree_nodes;
    bool *tree_expanded;
    cui_tree_branch_state *tree_branches;
    float *tree_row_heights;
    char *tree_filter;
    bridge_tree_selection *tree_selection;
    bridge_tree_drag *tree_drag;
    cui_tree_state tree_state;
    cui_bridge_node tree_reveal_item;
    cui_tree_reveal_alignment tree_reveal_alignment;
    bool tree_reveal_expand, tree_row_activation, date_picker_popup_events, date_picker_range,
        date_picker_range_refocus;
    cui_time_state time_state;
    cui_time time;
    cui_color_state color_state;
    cui_color color;
    bridge_color_popup *color_popup;
    cui_bridge_date_presentation_v1 *date_presentation;
    bridge_date_actions *date_actions;
    bridge_date_entry *date_entry;
    bridge_date_time *date_time;
    bridge_date_availability *date_availability;
    cui_date_selection date_selection;
    cui_calendar_state calendar_state;
    cui_date_picker_state date_picker_state;
    cui_otp_state otp_state;
    char *otp_buffer;
    cui_input_group_state input_group_state;
    cui_bridge_message_style_v1 *message_style;
    cui_message_scroller_state *message_scroller;
    cui_bridge_message_jump_v1 *message_jump;
    bool message_anchor_edits, message_reading_history, message_capture_scroll;
    cui_carousel_state *carousel_state;
    cui_carousel_geometry *carousel_geometry;
    cui_carousel_fit *carousel_fit;
    uint64_t carousel_layout_frame;
    float carousel_basis;
    uint32_t carousel_axis, carousel_controls, carousel_slot_role;
    uint32_t carousel_arrow_size, carousel_marker_size;
    bool carousel_looping;
    cui_resizable_state *resizable_state;
    cui_resizable_slot *resizable_slots;
    bridge_text_view_owned *text_view;
    cui_editor_state editor_state;
    bridge_chart_owned *chart;
    bridge_chart_tooltip_owned *chart_tooltip;
    bridge_data_table_owned *data_table;
    cui_bridge_table_row_style_v1 *table_row_style;
    cui_bridge_table_part_style_v1 *table_part_style;
    bridge_table_columns *table_columns;
    uint32_t table_selection_mode;
    cui_plot_sample *plot_samples;
    bridge_plot_viewport_owned *plot_viewport;
    uint32_t plot_count;
    cui_command_state command_state;
    cui_command_row *command_rows;
    cui_command_entry *command_entries;
    cui_str *command_keywords;
    uint32_t *command_slots;
    bridge_command_groups *command_groups;
    uint64_t command_action;
    uint32_t command_content_slots[CUI_BRIDGE_COMMAND_EMPTY_V1];
    uint32_t item_content;
    bool command_group, in_command_slot, in_passive_item_content, command_cancel_requests;
    uint8_t command_presentation;
    bool command_search_hidden, command_use_item_ids, command_separator;
    cui_virtual_list *virtual_list;
    cui_virtual_widget_state virtual_state;
    float virtual_extent;
    bool virtual_keep_anchor, virtual_scroll_requested, virtual_horizontal;
    cui_sidebar_state sidebar_state;
    bridge_sidebar_owned *sidebar;
    cui_sidebar_item_state sidebar_item_state;
    bridge_speech_owned *speech;
    bridge_questionnaire_owned *questionnaire;
    bridge_dock_owned *dock;
    uint32_t dock_toolbar;
    bridge_dock_toolbar_layout *dock_toolbar_layout;
    uint8_t dock_panel_zoom, dock_panel_controls;
    bool in_dock_toolbar;
    bridge_settings_owned *settings;
    uint32_t settings_description;
    uint8_t settings_description_content;
    cui_bridge_app *owner;
    uint32_t own_slot;
    float pagination_custom_size;
    int radio_tab_index;
    cui_text_defaults_v2 text_defaults;
    uint8_t button_focus_mode, button_group_mode, button_group_style_flags;
    bool button_group_vertical;
    cui_bridge_button_group_shell_v1 *button_group_shell;
    uint8_t table_content;
    uint16_t data_table_region;
    uint8_t control_cursor; /* Zero inherits; other values encode cursor + 1. */
    uint8_t toggle_variant, toggle_focus;
    uint32_t data_table_row_key;
    cui_scrollbar_style *scrollbar_style;
    bridge_tabs_owned *tabs;
    uint32_t list_visible_rows;
    bool tree_context_requests;
    bool chart_capture_activation, chart_datum_navigation;
    cui_tree_branch_state tree_branch_state;
    float tree_item_row_height;
    bool command_highlight_wait_for_motion;
    cui_id command_highlight;
} cui_bridge_node_record;
typedef struct {
    cui_bridge_button_group_change_v1 change;
    cui_bridge_node selected[];
} bridge_button_group_snapshot;
typedef struct {
    uint32_t previous_count, value_count;
    cui_bridge_data_table_selection_pair_v1 items[];
} bridge_data_table_set_snapshot;
typedef struct {
    uint32_t node_kind, payload_kind;
    cui_bridge_notification_value_v1 notification;
    uint32_t checked;
    bool has_button_group;
    double value;
    union {
        char *text;
        bridge_button_group_snapshot *button_group;
        bridge_data_table_set_snapshot *table_set;
    };
    uint32_t text_length; /* Zero for collection snapshots. */
    cui_bridge_node selected;
} cui_bridge_event_payload;
typedef struct {
    uint32_t slot, source, flags, event_index;
    size_t order;
} bridge_tree_invocation;
typedef struct {
    cui_bridge_tree_context_notice_v1 notice;
    uint32_t slot;
    size_t order;
} bridge_tree_context;
typedef struct {
    cui_bridge_tree_drop_notice_v1 notice;
    uint32_t slot, anchor_slot;
    size_t order;
} bridge_tree_drop;
typedef struct {
    cui_bridge_node item;
    cui_bridge_tree_transfer_notice_v1 notice;
} bridge_tree_transfer;
typedef struct {
    uint32_t tree;
    cui_id item;
    cui_pointer_type type;
    float x, y;
} bridge_tree_transfer_motion;
typedef struct {
    cui_bridge_tree_membership_notice_v1 notice;
    uint32_t item_slot;
    size_t order;
} bridge_tree_membership;
struct cui_bridge_app {
    /* The legacy layout through time_fields is covered by a frozen test. */
    cui_context *ui;
    cui_theme theme;
    cui_root root_view;
    uint32_t theme_preset_index;
    cui_bridge_node_record *nodes;
    uint32_t max_nodes, root;
    uint64_t next_id;
    uint64_t last_core_frame; /* Actual Core sequence captured inside bridge begin. */
    cui_bridge_event *events;
    cui_bridge_event_payload *event_payloads;
    uint32_t max_events, event_head, event_count;
    cui_bridge_status frame_error;
    bool render_disabled;
    bool stepping, closed;
    bool running, run_dispatching, destroy_requested;
    bool responsive_notifications;
    float width, height;
    double now_seconds;
    cui_notification_state *notifications;
    cui_notification_entry *notification_entries;
    cui_bridge_backend backend;
    void *native;
    bridge_slider_app *slider;                    /* Lazy controlled route; no old node growth. */
    bridge_time_app *time_fields;                 /* Lazy localized kind55 route. */
    bridge_icon_app *icons;                       /* Lazy owned resources; no legacy allocation. */
    bridge_skeleton_app *skeletons;               /* Lazy responsive presentation. */
    bridge_spinner_app *spinners;                 /* Lazy rotating Icon presentation. */
    void **control_motions;                       /* Lazy opt-in presentation motion by slot. */
    bridge_radio_hint **radio_tooltips;           /* Lazy state and text for options. */
    cui_bridge_pagination_config_v1 **pagination; /* Lazily copied per node. */
    bridge_data_table_owned *staged_table_load_more;                /* Only during a step. */
    const struct bridge_data_table_live_cell *data_table_live_cell; /* During child submission. */
    size_t data_table_capacity_bytes; /* Committed opt-in matrices and grouped headings. */
    cui_id removed_focus_scope, removed_focus_trigger;
    double presentation_wake_seconds;
    bool popover_anchor_requested, bounded_choice_open;
    bool static_table_cell, static_table_cell_resized, scrollable_moved;
    bridge_flow_scroll *flow_scroll;
    const struct cui_settings_description_pane_internal *settings_description_pane;
    cui_button_group_surface_workspace *button_group_workspace;
    bridge_tree_invocation *tree_invocations; /* Shared scratch for one opted-in Tree. */
    bool (*set_font_placeholders)(void *native, bool enabled);
    cui_text_line_baseline_fn text_line_baseline;
    cui_bridge_status (*register_font_face)(void *native, cui_text_style, const char *path,
                                            uint16_t collection_index, uint16_t named_instance,
                                            const cui_bridge_font_axis_v1 *, uint32_t count);
    size_t data_table_selection_bytes;        /* Mutable sets plus undrained snapshots. */
    bridge_tree_membership *tree_memberships; /* Shared scratch for multiple selection. */
    bridge_tree_context *tree_contexts;       /* Shared scratch for context-enabled Trees. */
    bridge_tree_drop *tree_drops;             /* Shared scratch for drop-enabled Trees. */
    bridge_tree_transfer *tree_transfers;     /* Indexed by the Core dispatch position. */
    size_t tree_transfer_count;
    bridge_tree_transfer_motion tree_transfer_motion;
    cui_platform edit_clipboard;
    bool native_draw_v2;
    cui_draw_v2_support step_draw_v2_support;
    cui_bridge_status (*native_draw_v2_options)(cui_bridge_app *, cui_frame_v2_options *);
    cui_bridge_status (*native_draw_v2_render)(cui_bridge_app *, const cui_draw_list_v2 *);
    bridge_button_group_draw_v2 *button_group_draw_v2;
    bridge_radio_group_draw_v2 *radio_group_draw_v2;
    uint64_t last_paint_frame; /* Cleared on a failed step. */
    float notification_slot_width;
    bool notification_slot_ending, dock_toolbar_input_suspended;
    bool building_tooltip, tooltip_paint_failed;
    cui_bridge_node command_focus_request;
    bool follow_system_theme;
    uint32_t system_light_preset, system_dark_preset;
    bool (*native_appearance)(void *native, cui_platform_appearance *);
    uint32_t system_accessibility_flags, active_system_accessibility;
    bool (*native_observe_accessibility_preferences)(void *native, bool enabled);
    bool (*native_accessibility_preferences)(void *native,
                                             cui_platform_accessibility_preferences_v1 *);
};
/* Native functions are implemented only in the optional SDL bridge target. */
cui_bridge_status cui_bridge_native_create(cui_bridge_app *, const char *, const char *,
                                           cui_config *, bool);
void cui_bridge_native_destroy(cui_bridge_app *);
cui_bridge_status cui_bridge_native_run(cui_bridge_app *, cui_bridge_run_callback, void *);
cui_bridge_status cui_bridge_native_poll(cui_bridge_app *);
cui_bridge_status cui_bridge_native_render(cui_bridge_app *, const cui_draw_list *);
cui_bridge_status cui_bridge_native_set_font_fallbacks(cui_bridge_app *, const char *const *,
                                                       uint32_t);
cui_bridge_status cui_bridge_native_clipboard_set(cui_bridge_app *, cui_str);
cui_bridge_status cui_bridge_native_clipboard_get(cui_bridge_app *, char *, uint32_t, uint32_t *);
cui_bridge_status cui_bridge_native_set_window_visible(cui_bridge_app *, uint32_t);
cui_bridge_status cui_bridge_native_get_window_visible(cui_bridge_app *, uint32_t *);
cui_bridge_status cui_bridge_native_set_window_close_guard(cui_bridge_app *, bool);
cui_bridge_status cui_bridge_native_get_window_close_request(cui_bridge_app *,
                                                             cui_bridge_window_close_request_v1 *);
cui_bridge_status cui_bridge_native_resolve_window_close_request(cui_bridge_app *, uint64_t, bool);
#endif
