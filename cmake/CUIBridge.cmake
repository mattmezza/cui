# Shared by the optional root target and standalone language projects.
get_filename_component(CUI_BRIDGE_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
function(cui_add_bridge target)
 add_library(${target} SHARED ${ARGN} ${CUI_BRIDGE_ROOT}/src/bridge/cui_bridge.c)
 target_compile_definitions(${target} PRIVATE CUI_BRIDGE_BUILD=1)
 target_include_directories(${target} PUBLIC ${CUI_BRIDGE_ROOT}/include PRIVATE ${CUI_BRIDGE_ROOT}/src/bridge)
 target_link_libraries(${target} PRIVATE cui)
 if(TARGET cui_sdl3)
  target_sources(${target} PRIVATE ${CUI_BRIDGE_ROOT}/src/bridge/cui_bridge_sdl.c)
  target_compile_definitions(${target} PRIVATE CUI_BRIDGE_WITH_SDL=1)
  target_link_libraries(${target} PRIVATE cui_sdl3)
  if(TARGET cui_accessibility)
   target_compile_definitions(${target} PRIVATE CUI_BRIDGE_WITH_ACCESSKIT=1)
   target_link_libraries(${target} PRIVATE cui_accessibility)
   target_link_options(${target} PRIVATE
    "LINKER:--exclude-libs,libaccesskit.a" "LINKER:--exclude-libs,libcui_accessibility.a")
  endif()
 endif()
 cui_warnings(${target})
endfunction()
cui_add_bridge(cui_bridge)
if(TARGET cui_sdl3 AND TARGET cui_accessibility AND PkgConfig_FOUND
   AND CUI_ACCESSKIT_DBUS AND CUI_ACCESSKIT_XVFB AND CUI_ACCESSKIT_GDBUS)
 pkg_check_modules(CUI_BRIDGE_ATSPI QUIET IMPORTED_TARGET atspi-2 gobject-2.0)
 if(CUI_BRIDGE_ATSPI_FOUND)
  add_executable(test_bridge_accessibility ${CUI_BRIDGE_ROOT}/tests/integration/test_bridge_accessibility.c)
  target_compile_definitions(test_bridge_accessibility PRIVATE
   CUI_TEST_FONT="${CUI_BRIDGE_ROOT}/third_party/inter/Inter-Regular.otf")
  target_link_libraries(test_bridge_accessibility PRIVATE
   cui_bridge ${CUI_SDL_TARGET} PkgConfig::CUI_BRIDGE_ATSPI Threads::Threads)
  cui_warnings(test_bridge_accessibility)
  add_test(NAME bridge_accessibility_native
   COMMAND ${CUI_BRIDGE_ROOT}/backends/accesskit/run_native.sh $<TARGET_FILE:test_bridge_accessibility>)
  set_tests_properties(bridge_accessibility_native PROPERTIES TIMEOUT 30
   ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
 endif()
endif()
add_executable(test_bridge_core ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_core.c)
target_link_libraries(test_bridge_core PRIVATE cui_bridge)
cui_warnings(test_bridge_core)
add_test(NAME bridge_core COMMAND test_bridge_core)
add_executable(test_bridge_control_cursor ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_control_cursor.c)
target_link_libraries(test_bridge_control_cursor PRIVATE cui)
cui_warnings(test_bridge_control_cursor)
add_test(NAME bridge_control_cursor COMMAND test_bridge_control_cursor)
add_executable(test_bridge_color_picker_popup
 ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_color_picker_popup.c)
target_link_libraries(test_bridge_color_picker_popup PRIVATE cui)
cui_warnings(test_bridge_color_picker_popup)
add_test(NAME bridge_color_picker_popup COMMAND test_bridge_color_picker_popup)
add_executable(bridge_color_picker_preferences_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/color_picker_preferences.c)
target_link_libraries(bridge_color_picker_preferences_example PRIVATE cui_bridge)
cui_warnings(bridge_color_picker_preferences_example)
add_test(NAME bridge_color_picker_preferences_example COMMAND bridge_color_picker_preferences_example)
add_test(NAME bridge_color_picker_notification_example
    COMMAND bridge_color_picker_preferences_example --notification)
add_test(NAME bridge_color_picker_datatable_example
    COMMAND bridge_color_picker_preferences_example --datatable)
add_executable(test_bridge_kbd ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_kbd.c)
target_link_libraries(test_bridge_kbd PRIVATE cui)
cui_warnings(test_bridge_kbd)
add_test(NAME bridge_kbd COMMAND test_bridge_kbd)
add_executable(test_bridge_skeleton ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_skeleton.c)
target_link_libraries(test_bridge_skeleton PRIVATE cui_software)
cui_warnings(test_bridge_skeleton)
add_test(NAME bridge_skeleton COMMAND test_bridge_skeleton)
add_executable(test_bridge_spinner ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_spinner.c)
target_link_libraries(test_bridge_spinner PRIVATE cui_software)
cui_warnings(test_bridge_spinner)
add_test(NAME bridge_spinner COMMAND test_bridge_spinner)
add_executable(bridge_spinner_status_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/spinner_status.c)
target_link_libraries(bridge_spinner_status_example PRIVATE cui_bridge)
cui_warnings(bridge_spinner_status_example)
add_test(NAME bridge_spinner_status_example COMMAND bridge_spinner_status_example)
add_executable(test_bridge_pagination ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_pagination.c)
target_link_libraries(test_bridge_pagination PRIVATE cui)
cui_warnings(test_bridge_pagination)
add_test(NAME bridge_pagination COMMAND test_bridge_pagination)
add_executable(test_bridge_disclosure ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_disclosure.c)
target_link_libraries(test_bridge_disclosure PRIVATE cui_software)
cui_warnings(test_bridge_disclosure)
add_test(NAME bridge_disclosure COMMAND test_bridge_disclosure)
add_executable(test_bridge_attachment ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_attachment.c)
target_link_libraries(test_bridge_attachment PRIVATE cui_software)
cui_warnings(test_bridge_attachment)
add_test(NAME bridge_attachment COMMAND test_bridge_attachment)
add_executable(test_bridge_attachment_actions ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_attachment_actions.c)
target_link_libraries(test_bridge_attachment_actions PRIVATE cui)
cui_warnings(test_bridge_attachment_actions)
add_test(NAME bridge_attachment_actions COMMAND test_bridge_attachment_actions)
add_executable(test_bridge_attachment_slots ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_attachment_slots.c)
target_link_libraries(test_bridge_attachment_slots PRIVATE cui)
cui_warnings(test_bridge_attachment_slots)
add_test(NAME bridge_attachment_slots COMMAND test_bridge_attachment_slots)
add_executable(test_bridge_sidebar_slots ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_sidebar_slots.c)
target_link_libraries(test_bridge_sidebar_slots PRIVATE cui)
cui_warnings(test_bridge_sidebar_slots)
add_test(NAME bridge_sidebar_slots COMMAND test_bridge_sidebar_slots)
add_executable(test_bridge_chart_model ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_chart_model.c)
target_link_libraries(test_bridge_chart_model PRIVATE cui_software)
cui_warnings(test_bridge_chart_model)
add_test(NAME bridge_chart_model COMMAND test_bridge_chart_model)
add_executable(bridge_chart_workspace_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/chart_workspace.c)
target_link_libraries(bridge_chart_workspace_example PRIVATE cui_bridge)
cui_warnings(bridge_chart_workspace_example)
add_test(NAME bridge_chart_workspace_example COMMAND bridge_chart_workspace_example)
add_executable(test_bridge_plot_viewport ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_plot_viewport.c)
target_link_libraries(test_bridge_plot_viewport PRIVATE cui_software)
cui_warnings(test_bridge_plot_viewport)
add_test(NAME bridge_plot_viewport COMMAND test_bridge_plot_viewport)
add_executable(bridge_plot_viewport_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/plot_viewport_workspace.c)
target_link_libraries(bridge_plot_viewport_example PRIVATE cui_bridge)
cui_warnings(bridge_plot_viewport_example)
add_test(NAME bridge_plot_viewport_example COMMAND bridge_plot_viewport_example)
add_test(NAME bridge_plot_categories_example COMMAND bridge_plot_viewport_example --categories)
add_test(NAME bridge_plot_bars_example COMMAND bridge_plot_viewport_example --categories --bars)
add_test(NAME bridge_plot_line_example COMMAND bridge_plot_viewport_example --line)
add_test(NAME bridge_plot_area_example COMMAND bridge_plot_viewport_example --categories --area)
add_test(NAME bridge_plot_natural_example COMMAND bridge_plot_viewport_example --categories --area --natural)
add_test(NAME bridge_plot_series_example COMMAND bridge_plot_viewport_example --categories --series)
add_test(NAME bridge_plot_grouped_example COMMAND bridge_plot_viewport_example --categories --grouped)
add_test(NAME bridge_plot_stacked_example COMMAND bridge_plot_viewport_example --categories --stacked)
add_executable(test_bridge_scrollbar_style ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_scrollbar_style.c)
target_link_libraries(test_bridge_scrollbar_style PRIVATE cui_software)
cui_warnings(test_bridge_scrollbar_style)
add_test(NAME bridge_scrollbar_style COMMAND test_bridge_scrollbar_style)
add_executable(test_bridge_choice_sizes ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_choice_sizes.c)
target_link_libraries(test_bridge_choice_sizes PRIVATE cui_bridge cui)
cui_warnings(test_bridge_choice_sizes)
add_test(NAME bridge_choice_sizes COMMAND test_bridge_choice_sizes)
add_executable(test_bridge_tabs_reorder ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_tabs_reorder.c)
target_link_libraries(test_bridge_tabs_reorder PRIVATE cui)
cui_warnings(test_bridge_tabs_reorder)
add_test(NAME bridge_tabs_reorder COMMAND test_bridge_tabs_reorder)
add_executable(test_bridge_dock_close ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_dock_close.c)
target_link_libraries(test_bridge_dock_close PRIVATE cui)
cui_warnings(test_bridge_dock_close)
add_test(NAME bridge_dock_close COMMAND test_bridge_dock_close)
add_executable(test_bridge_status_sizes ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_status_sizes.c)
target_link_libraries(test_bridge_status_sizes PRIVATE cui_bridge cui)
cui_warnings(test_bridge_status_sizes)
add_test(NAME bridge_status_sizes COMMAND test_bridge_status_sizes)
add_executable(bridge_sidebar_workspace_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/sidebar_workspace.c)
target_link_libraries(bridge_sidebar_workspace_example PRIVATE cui_bridge)
cui_warnings(bridge_sidebar_workspace_example)
add_test(NAME bridge_sidebar_workspace_example COMMAND bridge_sidebar_workspace_example)
add_executable(bridge_choice_workspace_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/choice_workspace.c)
target_link_libraries(bridge_choice_workspace_example PRIVATE cui_bridge)
cui_warnings(bridge_choice_workspace_example)
add_test(NAME bridge_choice_workspace_example COMMAND bridge_choice_workspace_example)
add_executable(bridge_button_group_style_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/button_group_style.c)
target_link_libraries(bridge_button_group_style_example PRIVATE cui_bridge)
cui_warnings(bridge_button_group_style_example)
add_test(NAME bridge_button_group_style_example COMMAND bridge_button_group_style_example)
add_test(NAME bridge_button_group_notification_example
    COMMAND bridge_button_group_style_example --notification)
add_executable(bridge_typography_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/typography.c)
target_link_libraries(bridge_typography_example PRIVATE cui_bridge)
cui_warnings(bridge_typography_example)
add_test(NAME bridge_typography_example COMMAND bridge_typography_example)
if(TARGET cui_sdl3)
 add_test(NAME bridge_typography_native COMMAND bridge_typography_example --check-native
  ${CUI_BRIDGE_ROOT}/third_party/inter/Inter-Regular.otf
  ${CUI_BRIDGE_ROOT}/third_party/inter/Inter-Bold.otf)
 add_test(NAME bridge_typography_axes COMMAND bridge_typography_example --check-axes
  ${CUI_BRIDGE_ROOT}/third_party/inter/Inter-Regular.otf
  ${CUI_BRIDGE_ROOT}/tests/fixtures/text_variations/CuiTestVariable.ttf)
 add_test(NAME bridge_typography_width COMMAND bridge_typography_example --check-width
  ${CUI_BRIDGE_ROOT}/third_party/inter/Inter-Regular.otf
  ${CUI_BRIDGE_ROOT}/tests/fixtures/text_variations/CuiTestVariable.ttf)
 add_test(NAME bridge_typography_collection COMMAND bridge_typography_example --check-collection
  ${CUI_BRIDGE_ROOT}/third_party/inter/Inter-Regular.otf
  ${CUI_BRIDGE_ROOT}/tests/fixtures/text_variations/CuiTestCollection.ttc)
 set_tests_properties(bridge_typography_native bridge_typography_axes bridge_typography_width
  bridge_typography_collection
  PROPERTIES TIMEOUT 20
  ENVIRONMENT "SDL_RENDER_DRIVER=software")
 if(TARGET cui_bidi)
  set_property(TEST bridge_typography_native APPEND PROPERTY ENVIRONMENT "CUI_TEST_BRIDGE_TRACKING=1")
 endif()
endif()
add_executable(bridge_form_sizes_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/form_sizes.c)
target_link_libraries(bridge_form_sizes_example PRIVATE cui_bridge)
cui_warnings(bridge_form_sizes_example)
add_test(NAME bridge_form_sizes_example COMMAND bridge_form_sizes_example)
add_test(NAME bridge_form_sizes_narrow COMMAND bridge_form_sizes_example --narrow)
add_executable(bridge_table_summary_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/table_summary.c)
target_link_libraries(bridge_table_summary_example PRIVATE cui_bridge)
cui_warnings(bridge_table_summary_example)
add_test(NAME bridge_table_summary_example COMMAND bridge_table_summary_example)
add_executable(bridge_popover_panel_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/popover_panel.c)
target_link_libraries(bridge_popover_panel_example PRIVATE cui_bridge)
cui_warnings(bridge_popover_panel_example)
add_test(NAME bridge_popover_panel_example COMMAND bridge_popover_panel_example)
add_executable(bridge_tree_context_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/tree_context_actions.c)
target_link_libraries(bridge_tree_context_example PRIVATE cui_bridge)
cui_warnings(bridge_tree_context_example)
add_test(NAME bridge_tree_context_example COMMAND bridge_tree_context_example)
add_executable(bridge_tree_selection_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/tree_multi_selection.c)
target_link_libraries(bridge_tree_selection_example PRIVATE cui_bridge)
cui_warnings(bridge_tree_selection_example)
add_test(NAME bridge_tree_selection_example COMMAND bridge_tree_selection_example)

add_executable(bridge_hover_card_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/hover_card.c)
target_link_libraries(bridge_hover_card_example PRIVATE cui_bridge)
cui_warnings(bridge_hover_card_example)
add_test(NAME bridge_hover_card_example COMMAND bridge_hover_card_example)
add_test(NAME bridge_hover_card_tap_example COMMAND bridge_hover_card_example --tap)
if(TARGET cui_sdl3 AND CUI_SDL_TARGET)
 add_executable(test_bridge_hover_card_sdl
  ${CUI_BRIDGE_ROOT}/tests/integration/test_bridge_hover_card_sdl.c)
 target_link_libraries(test_bridge_hover_card_sdl PRIVATE cui_bridge ${CUI_SDL_TARGET})
 cui_warnings(test_bridge_hover_card_sdl)
 add_test(NAME bridge_hover_card_sdl COMMAND test_bridge_hover_card_sdl
  "${CUI_BRIDGE_ROOT}/third_party/inter/Inter-Regular.otf")
 set_tests_properties(bridge_hover_card_sdl PROPERTIES ENVIRONMENT "SDL_RENDER_DRIVER=software")
endif()
add_executable(bridge_dialog_panel_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/dialog_panel.c)
target_link_libraries(bridge_dialog_panel_example PRIVATE cui_bridge)
cui_warnings(bridge_dialog_panel_example)
add_test(NAME bridge_dialog_panel_example COMMAND bridge_dialog_panel_example)
add_executable(bridge_sheet_drawer_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/sheet_drawer.c)
target_link_libraries(bridge_sheet_drawer_example PRIVATE cui_bridge)
cui_warnings(bridge_sheet_drawer_example)
add_test(NAME bridge_sheet_drawer_example COMMAND bridge_sheet_drawer_example)
add_test(NAME bridge_sheet_trapped_focus_example COMMAND bridge_sheet_drawer_example --trap-focus)
add_executable(bridge_settings_choices_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/settings_choices.c)
target_link_libraries(bridge_settings_choices_example PRIVATE cui_bridge)
cui_warnings(bridge_settings_choices_example)
add_test(NAME bridge_settings_choices_example COMMAND bridge_settings_choices_example)
add_executable(bridge_command_workspace_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/command_workspace.c)
target_link_libraries(bridge_command_workspace_example PRIVATE cui_bridge)
cui_warnings(bridge_command_workspace_example)
add_test(NAME bridge_command_workspace_example COMMAND bridge_command_workspace_example)
add_test(NAME bridge_command_workspace_quick_actions
 COMMAND bridge_command_workspace_example --quick-actions)
add_test(NAME bridge_command_workspace_app_filtered
 COMMAND bridge_command_workspace_example --app-filtered)
add_executable(bridge_dock_workspace_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/dock_workspace.c)
target_link_libraries(bridge_dock_workspace_example PRIVATE cui_bridge)
cui_warnings(bridge_dock_workspace_example)
add_test(NAME bridge_dock_workspace_example COMMAND bridge_dock_workspace_example)
add_executable(bridge_dock_toolbar_editors_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/dock_toolbar_editors.c)
target_link_libraries(bridge_dock_toolbar_editors_example PRIVATE cui_bridge)
cui_warnings(bridge_dock_toolbar_editors_example)
add_test(NAME bridge_dock_toolbar_editors_example COMMAND bridge_dock_toolbar_editors_example)
add_executable(test_bridge_responsive_panes
 ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_responsive_panes.c)
target_link_libraries(test_bridge_responsive_panes PRIVATE cui cui_software)
cui_warnings(test_bridge_responsive_panes)
add_test(NAME bridge_responsive_panes COMMAND test_bridge_responsive_panes)
add_executable(bridge_responsive_workspace_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/responsive_workspace.c)
target_link_libraries(bridge_responsive_workspace_example PRIVATE cui_bridge)
cui_warnings(bridge_responsive_workspace_example)
add_test(NAME bridge_responsive_workspace_wide COMMAND bridge_responsive_workspace_example)
add_test(NAME bridge_responsive_workspace_narrow
 COMMAND bridge_responsive_workspace_example --narrow)
add_executable(test_bridge_message ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_message.c)
target_link_libraries(test_bridge_message PRIVATE cui_software)
cui_warnings(test_bridge_message)
add_test(NAME bridge_message COMMAND test_bridge_message)
add_executable(bridge_message_conversation_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/message_conversation.c)
target_link_libraries(bridge_message_conversation_example PRIVATE cui_bridge)
cui_warnings(bridge_message_conversation_example)
add_test(NAME bridge_message_conversation_example COMMAND bridge_message_conversation_example)
add_executable(test_bridge_notification_action ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_notification_action.c)
target_link_libraries(test_bridge_notification_action PRIVATE cui cui_software)
cui_warnings(test_bridge_notification_action)
add_test(NAME bridge_notification_action COMMAND test_bridge_notification_action)
add_executable(bridge_notification_composition_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/notification_composition.c)
target_link_libraries(bridge_notification_composition_example PRIVATE cui_bridge)
cui_warnings(bridge_notification_composition_example)
add_test(NAME bridge_notification_composition_example COMMAND bridge_notification_composition_example)
add_executable(bridge_clipboard_share_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/clipboard_share.c)
target_link_libraries(bridge_clipboard_share_example PRIVATE cui_bridge)
cui_warnings(bridge_clipboard_share_example)
add_executable(bridge_questionnaire_profile_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/questionnaire_profile.c)
target_link_libraries(bridge_questionnaire_profile_example PRIVATE cui_bridge)
cui_warnings(bridge_questionnaire_profile_example)
add_test(NAME bridge_questionnaire_profile_example COMMAND bridge_questionnaire_profile_example)
add_executable(bridge_password_input_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/password_input.c)
target_link_libraries(bridge_password_input_example PRIVATE cui_bridge)
cui_warnings(bridge_password_input_example)
add_test(NAME bridge_password_input_example COMMAND bridge_password_input_example)
add_executable(bridge_attachment_slots_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/attachment_slots.c)
target_link_libraries(bridge_attachment_slots_example PRIVATE cui_bridge)
cui_warnings(bridge_attachment_slots_example)
add_test(NAME bridge_attachment_slots_example COMMAND bridge_attachment_slots_example)
add_executable(bridge_disclosure_preferences_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/disclosure_preferences.c)
target_link_libraries(bridge_disclosure_preferences_example PRIVATE cui_bridge)
cui_warnings(bridge_disclosure_preferences_example)
add_test(NAME bridge_disclosure_preferences_example COMMAND bridge_disclosure_preferences_example)

add_executable(bridge_date_picker_popup_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/date_picker_popup.c)
target_link_libraries(bridge_date_picker_popup_example PRIVATE cui_bridge)
cui_warnings(bridge_date_picker_popup_example)
add_test(NAME bridge_date_picker_popup_example COMMAND bridge_date_picker_popup_example)
add_test(NAME bridge_date_picker_range_example COMMAND bridge_date_picker_popup_example --range)
add_test(NAME bridge_date_picker_locale_example COMMAND bridge_date_picker_popup_example --range --de)
add_test(NAME bridge_date_picker_actions_example COMMAND bridge_date_picker_popup_example --range --de --actions)
add_test(NAME bridge_date_picker_entry_example COMMAND bridge_date_picker_popup_example --entry)
add_test(NAME bridge_date_picker_range_entry_example COMMAND bridge_date_picker_popup_example --range --de --actions --entry)
add_test(NAME bridge_date_picker_short_example COMMAND bridge_date_picker_popup_example --range --actions --short)
add_test(NAME bridge_date_picker_availability_example COMMAND bridge_date_picker_popup_example --range --actions --entry --availability)
add_executable(bridge_date_time_appointment_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/date_time_appointment.c)
target_link_libraries(bridge_date_time_appointment_example PRIVATE cui_bridge)
cui_warnings(bridge_date_time_appointment_example)
add_test(NAME bridge_date_time_appointment_example COMMAND bridge_date_time_appointment_example)
add_test(NAME bridge_date_time_notification_example
    COMMAND bridge_date_time_appointment_example --notification)
add_test(NAME bridge_date_time_datatable_example
    COMMAND bridge_date_time_appointment_example --datatable)
add_test(NAME bridge_date_time_table_example
    COMMAND bridge_date_time_appointment_example --table)
add_executable(test_bridge_date_presentation
 ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_date_presentation.c)
target_link_libraries(test_bridge_date_presentation PRIVATE cui)
cui_warnings(test_bridge_date_presentation)
add_test(NAME bridge_date_presentation COMMAND test_bridge_date_presentation)
add_executable(test_bridge_date_availability
 ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_date_availability.c)
target_link_libraries(test_bridge_date_availability PRIVATE cui)
cui_warnings(test_bridge_date_availability)
add_test(NAME bridge_date_availability COMMAND test_bridge_date_availability)
add_executable(test_bridge_slider_model ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_slider_model.c)
target_link_libraries(test_bridge_slider_model PRIVATE cui_bridge)
cui_warnings(test_bridge_slider_model)
add_test(NAME bridge_slider_model COMMAND test_bridge_slider_model)
add_executable(test_bridge_slider_model_abi ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_slider_model_abi.c)
cui_warnings(test_bridge_slider_model_abi)
target_include_directories(test_bridge_slider_model_abi PRIVATE ${CUI_BRIDGE_ROOT}/include)
add_test(NAME bridge_slider_model_abi COMMAND test_bridge_slider_model_abi)
add_executable(test_bridge_slider_model_internal ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_slider_model_internal.c)
target_include_directories(test_bridge_slider_model_internal PRIVATE ${CUI_BRIDGE_ROOT}/include)
target_link_libraries(test_bridge_slider_model_internal PRIVATE cui)
cui_warnings(test_bridge_slider_model_internal)
add_test(NAME bridge_slider_model_internal COMMAND test_bridge_slider_model_internal)
add_executable(test_bridge_slider_model_unsupported ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_slider_model_unsupported.c)
target_include_directories(test_bridge_slider_model_unsupported PRIVATE ${CUI_BRIDGE_ROOT}/include)
target_link_libraries(test_bridge_slider_model_unsupported PRIVATE cui)
cui_warnings(test_bridge_slider_model_unsupported)
add_test(NAME bridge_slider_model_unsupported COMMAND test_bridge_slider_model_unsupported)
add_executable(test_bridge_slider_legacy_trace ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_slider_legacy_trace.c)
target_link_libraries(test_bridge_slider_legacy_trace PRIVATE cui_bridge)
cui_warnings(test_bridge_slider_legacy_trace)
add_test(NAME bridge_slider_legacy_trace COMMAND test_bridge_slider_legacy_trace)
add_test(NAME bridge_slider_legacy_frozen COMMAND ${Python3_EXECUTABLE}
 ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_slider_legacy_frozen.py $<TARGET_FILE:test_bridge_slider_legacy_trace>)
add_test(NAME bridge_slider_model_thread COMMAND ${Python3_EXECUTABLE}
 ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_slider_model_thread.py $<TARGET_FILE:cui_bridge>)
add_executable(bridge_slider_model_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/slider_model.c)
target_link_libraries(bridge_slider_model_example PRIVATE cui_bridge)
cui_warnings(bridge_slider_model_example)
add_test(NAME bridge_slider_model_example_accept COMMAND bridge_slider_model_example)
add_test(NAME bridge_slider_model_example_reject COMMAND bridge_slider_model_example --reject)
add_test(NAME bridge_slider_model_example_notification COMMAND bridge_slider_model_example --notification)
add_executable(test_bridge_components ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_components.c)
target_link_libraries(test_bridge_components PRIVATE cui_bridge)
cui_warnings(test_bridge_components)
add_test(NAME bridge_components COMMAND test_bridge_components)
add_executable(test_bridge_sheet ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_sheet.c)
target_link_libraries(test_bridge_sheet PRIVATE cui_bridge)
cui_warnings(test_bridge_sheet)
add_test(NAME bridge_sheet COMMAND test_bridge_sheet)
add_executable(test_bridge_input_layout ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_input_layout.c)
target_link_libraries(test_bridge_input_layout PRIVATE cui)
cui_warnings(test_bridge_input_layout)
add_test(NAME bridge_input_layout COMMAND test_bridge_input_layout)
add_executable(bridge_virtual_inbox_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/virtual_inbox.c)
target_link_libraries(bridge_virtual_inbox_example PRIVATE cui_bridge)
cui_warnings(bridge_virtual_inbox_example)
add_test(NAME bridge_virtual_inbox_example COMMAND bridge_virtual_inbox_example)
add_test(NAME bridge_virtual_inbox_horizontal_example COMMAND bridge_virtual_inbox_example --horizontal)
add_executable(test_bridge_data_table_capacity
 ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_data_table_capacity.c)
target_link_libraries(test_bridge_data_table_capacity PRIVATE cui_bridge)
cui_warnings(test_bridge_data_table_capacity)
add_test(NAME bridge_data_table_capacity COMMAND test_bridge_data_table_capacity)
add_executable(test_bridge_data_table_geometry
 ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_data_table_geometry.c)
target_link_libraries(test_bridge_data_table_geometry PRIVATE cui_bridge)
cui_warnings(test_bridge_data_table_geometry)
add_test(NAME bridge_data_table_geometry COMMAND test_bridge_data_table_geometry)
add_executable(test_bridge_data_table_row_headers
 ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_data_table_row_headers.c)
target_link_libraries(test_bridge_data_table_row_headers PRIVATE cui)
cui_warnings(test_bridge_data_table_row_headers)
add_test(NAME bridge_data_table_row_headers COMMAND test_bridge_data_table_row_headers)
add_executable(test_bridge_data_table_selection_set
 ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_data_table_selection_set.c)
target_link_libraries(test_bridge_data_table_selection_set PRIVATE cui_bridge)
cui_warnings(test_bridge_data_table_selection_set)
add_test(NAME bridge_data_table_selection_set COMMAND test_bridge_data_table_selection_set)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
 add_executable(test_bridge_data_table_capacity_allocations
  ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_data_table_capacity.c)
 target_compile_definitions(test_bridge_data_table_capacity_allocations
  PRIVATE CUI_TEST_DATA_TABLE_ALLOCATIONS=1)
 target_link_libraries(test_bridge_data_table_capacity_allocations PRIVATE cui)
 target_link_options(test_bridge_data_table_capacity_allocations PRIVATE
  LINKER:--wrap=malloc LINKER:--wrap=calloc LINKER:--wrap=free)
 cui_warnings(test_bridge_data_table_capacity_allocations)
 add_test(NAME bridge_data_table_capacity_allocations
  COMMAND test_bridge_data_table_capacity_allocations)
endif()
add_executable(bridge_data_table_paging_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_paging.c)
target_link_libraries(bridge_data_table_paging_example PRIVATE cui_bridge)
cui_warnings(bridge_data_table_paging_example)
add_test(NAME bridge_data_table_paging_example COMMAND bridge_data_table_paging_example)
add_test(NAME bridge_data_table_capacity_example COMMAND bridge_data_table_paging_example --larger)
add_executable(bridge_data_table_window_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_window.c)
target_link_libraries(bridge_data_table_window_example PRIVATE cui_bridge)
cui_warnings(bridge_data_table_window_example)
add_test(NAME bridge_data_table_window_example COMMAND bridge_data_table_window_example)
if(CUI_BRIDGE_NATIVE_TESTS AND TARGET cui_sdl3 AND CUI_TEST_FONT)
 add_test(NAME bridge_data_table_window_native COMMAND ${CMAKE_COMMAND} -E env
  SDL_RENDER_DRIVER=software $<TARGET_FILE:bridge_data_table_window_example> --smoke ${CUI_TEST_FONT})
 set_tests_properties(bridge_data_table_window_native PROPERTIES TIMEOUT 30)
endif()
add_executable(bridge_data_table_interactions_example
 ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_interactions.c)
target_link_libraries(bridge_data_table_interactions_example PRIVATE cui_bridge)
cui_warnings(bridge_data_table_interactions_example)
add_test(NAME bridge_data_table_interactions_example COMMAND bridge_data_table_interactions_example)
add_test(NAME bridge_data_table_selection_set_example COMMAND bridge_data_table_interactions_example --multi)
add_test(NAME bridge_data_table_pinned_columns_example COMMAND bridge_data_table_interactions_example --pin)
add_test(NAME bridge_data_table_content_example COMMAND bridge_data_table_interactions_example --content)
add_test(NAME bridge_data_table_select_example COMMAND bridge_data_table_interactions_example --select)
add_test(NAME bridge_data_table_live_footer_example COMMAND bridge_data_table_interactions_example --footer)
add_test(NAME bridge_data_table_live_cell_example COMMAND bridge_data_table_interactions_example --cell-layout)
add_test(NAME bridge_python
 COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python
  CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_bridge.py)
add_test(NAME bridge_python_text_defaults_authoring COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_text_defaults.py)
add_test(NAME bridge_python_text_defaults_live COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_text_defaults_live.py)
add_test(NAME bridge_python_button_focus COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_EXPECT_BUTTON_FOCUS=1
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_button_focus.py)
add_test(NAME bridge_python_button_group COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_button_group.py)
add_test(NAME bridge_python_button_group_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/button_group.py)
add_test(NAME bridge_python_dialog_composition COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_dialog_composition.py)
add_test(NAME bridge_python_dialog_composition_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/dialog_composition.py)
set(CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY "" CACHE FILEPATH "Optional composed Dialog bridge without typed action notices")
add_test(NAME bridge_python_dialog_action_notifications COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY=${CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_dialog_action_notifications.py)
add_test(NAME bridge_python_dialog_action_notifications_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/dialog_actions.py)
set(CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY "" CACHE FILEPATH "Optional composed Dialog bridge with actions and without typed close causes")
add_test(NAME bridge_python_dialog_close_notifications COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY=${CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_dialog_close_notifications.py)
add_test(NAME bridge_python_dialog_close_notifications_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/dialog_close_causes.py)
add_test(NAME bridge_python_dialog_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY=${CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY}
 CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY=${CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_dialog_callbacks.py)
add_test(NAME bridge_python_dialog_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/dialog_callbacks.py)
add_test(NAME bridge_python_pagination COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_pagination_options.py)
add_test(NAME bridge_python_pagination_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/pagination.py)
add_test(NAME bridge_python_rating COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_RATING_UNSUPPORTED=0 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_rating_options.py)
add_test(NAME bridge_python_rating_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/rating_options.py)
add_test(NAME bridge_python_virtual_list_rows COMMAND ${CMAKE_COMMAND} -E env
 CUI_EXPECT_VIRTUAL_AXIS=1
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_virtual_list_rows.py)
add_test(NAME bridge_python_virtual_list_inbox COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/virtual_list_inbox.py)
set(CUI_PYTHON_SKELETON_LEGACY_LIBRARY "" CACHE FILEPATH "Optional published pre-presentation bridge")
set(CUI_PYTHON_SKELETON_PARTIAL_LIBRARY "" CACHE FILEPATH "Optional bridge with incomplete Skeleton symbols")
add_test(NAME bridge_python_skeleton COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_SKELETON_LEGACY_LIBRARY=${CUI_PYTHON_SKELETON_LEGACY_LIBRARY}
 CUI_SKELETON_PARTIAL_LIBRARY=${CUI_PYTHON_SKELETON_PARTIAL_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_skeleton_presentation.py)
add_test(NAME bridge_python_skeleton_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/skeleton_profile.py)
set(CUI_PYTHON_ICON_BADGE_LEGACY_LIBRARY "" CACHE FILEPATH "Optional published alpha.4 bridge")
set(CUI_PYTHON_ICON_BADGE_PARTIAL_LIBRARY "" CACHE FILEPATH "Optional bridge with incomplete Badge symbols")
add_test(NAME bridge_python_icons COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_ICON_BADGE_LEGACY_LIBRARY=${CUI_PYTHON_ICON_BADGE_LEGACY_LIBRARY}
 CUI_ICON_BADGE_PARTIAL_LIBRARY=${CUI_PYTHON_ICON_BADGE_PARTIAL_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_icons.py)
add_test(NAME bridge_python_icon_badge_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/icon_badge_inbox.py)
option(CUI_BRIDGE_NATIVE_TESTS "Register opt-in Linux invisible native binding checks" OFF)
option(CUI_GO_BUTTON_GROUP_TESTS "Check retained ButtonGroup with Go on Linux" OFF)
if(CUI_GO_BUTTON_GROUP_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Go ButtonGroup provider tests currently support Linux only")
 endif()
 find_program(CUI_GO_BUTTON_GROUP_EXECUTABLE go REQUIRED)
 function(cui_go_button_group_test suffix library legacy)
  add_test(NAME bridge_go_button_group_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   GOMAXPROCS=1 GOFLAGS=-p=1 GOPROXY=off GOSUMDB=off GOTOOLCHAIN=local
   CUI_BRIDGE_LIBRARY=${library} CUI_TEST_BUTTON_GROUP_LEGACY=${legacy}
   ${CUI_GO_BUTTON_GROUP_EXECUTABLE} ${ARGN})
  set_tests_properties(bridge_go_button_group_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/go" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 cui_go_button_group_test(dynamic $<TARGET_FILE:cui_bridge> 0
  test -tags cui_dynamic ./cui -count=1 -run "^Test(ButtonGroup|ButtonFocus|ClickMutationAndDisabled|KeyboardAndCallbackPanic)")
 cui_go_button_group_test(static "" 0
  test ./cui -count=1 -run "^Test(ButtonGroup|ButtonFocus|ClickMutationAndDisabled|KeyboardAndCallbackPanic)")
 cui_go_button_group_test(example $<TARGET_FILE:cui_bridge> 0
  run -tags cui_dynamic ./examples/button_group)
 set(CUI_GO_BUTTON_GROUP_LEGACY_LIBRARY "" CACHE FILEPATH "Optional bridge without retained ButtonGroup")
 if(CUI_GO_BUTTON_GROUP_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_GO_BUTTON_GROUP_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_GO_BUTTON_GROUP_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_GO_BUTTON_GROUP_LEGACY_LIBRARY must name an existing provider")
  endif()
  cui_go_button_group_test(legacy "${CUI_GO_BUTTON_GROUP_LEGACY_LIBRARY}" 1
   test -tags cui_dynamic ./cui -count=1 -run "^TestButtonGroupLegacyProvider$")
 endif()
endif()
set(CUI_COMMAND_CALLBACKS_LEGACY_LIBRARY "" CACHE FILEPATH "Optional shared provider without typed Command notifications")
if(CUI_COMMAND_CALLBACKS_LEGACY_LIBRARY)
 if(NOT EXISTS "${CUI_COMMAND_CALLBACKS_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_COMMAND_CALLBACKS_LEGACY_LIBRARY}")
  message(FATAL_ERROR "CUI_COMMAND_CALLBACKS_LEGACY_LIBRARY must name an existing shared provider")
 endif()
endif()

set(CUI_PICKER_CALLBACKS_LEGACY_LIBRARY "" CACHE FILEPATH "Optional shared provider without typed picker notifications")
if(CUI_PICKER_CALLBACKS_LEGACY_LIBRARY)
 if(NOT EXISTS "${CUI_PICKER_CALLBACKS_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_PICKER_CALLBACKS_LEGACY_LIBRARY}")
  message(FATAL_ERROR "CUI_PICKER_CALLBACKS_LEGACY_LIBRARY must name an existing shared provider")
 endif()
endif()

set(CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY "" CACHE FILEPATH "Optional shared provider without typed ComboBox notifications")
if(CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY)
 if(NOT EXISTS "${CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY}")
  message(FATAL_ERROR "CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY must name an existing shared provider")
 endif()
endif()

set(CUI_TREE_CALLBACKS_LEGACY_LIBRARY "" CACHE FILEPATH "Optional shared provider without typed Tree notifications")
if(CUI_TREE_CALLBACKS_LEGACY_LIBRARY)
 if(NOT EXISTS "${CUI_TREE_CALLBACKS_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_TREE_CALLBACKS_LEGACY_LIBRARY}")
  message(FATAL_ERROR "CUI_TREE_CALLBACKS_LEGACY_LIBRARY must name an existing shared provider")
 endif()
endif()

function(cui_boolean_notification_test_providers)
 if(TARGET cui_boolean_notification_provider)
  return()
 endif()
 add_library(cui_boolean_notification_provider SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/notification_v1_fixture.c)
 target_link_options(cui_boolean_notification_provider PRIVATE "LINKER:--no-as-needed")
 target_link_libraries(cui_boolean_notification_provider PRIVATE cui_bridge)
 cui_warnings(cui_boolean_notification_provider)
 add_library(cui_initial_notification_provider SHARED ${CUI_BRIDGE_ROOT}/bindings/node/test/value-notifications-provider.c)
 target_link_options(cui_initial_notification_provider PRIVATE "LINKER:--no-as-needed")
 target_link_libraries(cui_initial_notification_provider PRIVATE cui_bridge)
 cui_warnings(cui_initial_notification_provider)
endfunction()

option(CUI_GO_DIALOG_ACTION_TESTS "Check typed retained Dialog notifications with Go on Linux" OFF)
if(CUI_GO_DIALOG_ACTION_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Go Dialog notification provider tests currently support Linux only")
 endif()
 find_program(CUI_GO_DIALOG_ACTION_EXECUTABLE go REQUIRED)
 function(cui_go_dialog_action_test suffix provider)
  add_test(NAME bridge_go_dialog_action_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   GOMAXPROCS=1 GOFLAGS=-p=1 GOPROXY=off GOSUMDB=off GOTOOLCHAIN=local
   CUI_BRIDGE_LIBRARY=${provider} ${CUI_GO_DIALOG_ACTION_EXECUTABLE} ${ARGN})
  set_tests_properties(bridge_go_dialog_action_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/go" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 cui_go_dialog_action_test(dynamic $<TARGET_FILE:cui_bridge>
  test -tags cui_dynamic ./cui -count=1 -run "^Test(Dialog(ActionNotification|CloseNotification|Composition|Callbacks)|AttachmentActions|ValueNotificationV1|MenuCallbacks|MenuCommandNotificationV1|ComboBoxCallbacks|ComboBoxNotificationV1|CommandCallbacks|TreeCallbacks|InputSubmit|ButtonGroup)")
 set_tests_properties(bridge_go_dialog_action_dynamic PROPERTIES ENVIRONMENT "CUI_VALUE_REAL=1")
 cui_go_dialog_action_test(static ""
  test ./cui -count=1 -run "^Test(Dialog(ActionNotification|CloseNotification|Composition|Callbacks)|AttachmentActions|ValueNotificationV1|MenuCallbacks|MenuCommandNotificationV1|ComboBoxCallbacks|ComboBoxNotificationV1|CommandCallbacks|TreeCallbacks|InputSubmit|ButtonGroup)")
 set_tests_properties(bridge_go_dialog_action_static PROPERTIES ENVIRONMENT "CUI_VALUE_REAL=1")
 cui_go_dialog_action_test(example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/dialog_actions)
 cui_go_dialog_action_test(example_static ""
  run ./examples/dialog_actions)
 cui_go_dialog_action_test(close_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/dialog_close_causes)
 cui_go_dialog_action_test(close_example_static ""
  run ./examples/dialog_close_causes)
 cui_go_dialog_action_test(callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/dialog_callbacks)
 cui_go_dialog_action_test(callbacks_example_static ""
  run ./examples/dialog_callbacks)
 cui_go_dialog_action_test(menu_callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/menu_callbacks)
 cui_go_dialog_action_test(menu_callbacks_example_static ""
  run ./examples/menu_callbacks)
 cui_go_dialog_action_test(command_callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/command_callbacks)
 cui_go_dialog_action_test(command_callbacks_example_static ""
  run ./examples/command_callbacks)
 cui_go_dialog_action_test(picker_callbacks $<TARGET_FILE:cui_bridge>
  test -tags cui_dynamic ./cui -count=1 -run "^TestPickerCallbacks(OrderedAppliedValues|FallbackManualPollAndRemove|LocalTimeAndCloseDuringDispatch)$")
 cui_go_dialog_action_test(picker_callbacks_static ""
  test ./cui -count=1 -run "^TestPickerCallbacks(OrderedAppliedValues|FallbackManualPollAndRemove|LocalTimeAndCloseDuringDispatch)$")
 cui_go_dialog_action_test(picker_callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/picker_callbacks)
 cui_go_dialog_action_test(picker_callbacks_example_static ""
  run ./examples/picker_callbacks)
 cui_go_dialog_action_test(boolean_callbacks $<TARGET_FILE:cui_bridge>
  test -tags cui_dynamic ./cui -count=1 -run "^TestBooleanCallbacks(OrderedAppliedValues|FallbackManualPollAndRemove|CloseWhileDispatching|SettingsResetWithoutFrame)$")
 cui_go_dialog_action_test(boolean_callbacks_static ""
  test ./cui -count=1 -run "^TestBooleanCallbacks(OrderedAppliedValues|FallbackManualPollAndRemove|CloseWhileDispatching|SettingsResetWithoutFrame)$")
 cui_go_dialog_action_test(boolean_callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/boolean_callbacks)
 cui_go_dialog_action_test(boolean_callbacks_example_static ""
  run ./examples/boolean_callbacks)
 cui_boolean_notification_test_providers()
 foreach(mode capacity unavailable)
  cui_go_dialog_action_test(boolean_callbacks_${mode} $<TARGET_FILE:cui_boolean_notification_provider>
   test -tags cui_dynamic ./cui -count=1 -run "^TestBooleanCallbacksProvider$")
  set_tests_properties(bridge_go_dialog_action_boolean_callbacks_${mode} PROPERTIES
   ENVIRONMENT "CUI_NOTIFICATION_FIXTURE=${mode};CUI_BOOLEAN_PROVIDER=${mode}")
 endforeach()
 cui_go_dialog_action_test(boolean_callbacks_initial $<TARGET_FILE:cui_initial_notification_provider>
  test -tags cui_dynamic ./cui -count=1 -run "^TestBooleanCallbacksProvider$")
 set_tests_properties(bridge_go_dialog_action_boolean_callbacks_initial PROPERTIES
  ENVIRONMENT "CUI_VALUE_FIXTURE=base-only;CUI_BOOLEAN_PROVIDER=base-only")
 cui_go_dialog_action_test(scalar_callbacks $<TARGET_FILE:cui_bridge>
  test -tags cui_dynamic ./cui -count=1 -run "^TestScalarCallbacks(OrderedAppliedValues|FallbackManualPollAndRemove|SettingsResetAndClose)$")
 cui_go_dialog_action_test(scalar_callbacks_static ""
  test ./cui -count=1 -run "^TestScalarCallbacks(OrderedAppliedValues|FallbackManualPollAndRemove|SettingsResetAndClose)$")
 cui_go_dialog_action_test(scalar_callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/scalar_callbacks)
 cui_go_dialog_action_test(scalar_callbacks_example_static ""
  run ./examples/scalar_callbacks)
 foreach(mode base-only scalar-callback-capacity)
  cui_go_dialog_action_test(scalar_callbacks_${mode} $<TARGET_FILE:cui_initial_notification_provider>
   test -tags cui_dynamic ./cui -count=1 -run "^TestScalarCallbacksProvider$")
  set_tests_properties(bridge_go_dialog_action_scalar_callbacks_${mode} PROPERTIES
   ENVIRONMENT "CUI_VALUE_FIXTURE=${mode}")
 endforeach()
 cui_go_dialog_action_test(text_callbacks $<TARGET_FILE:cui_bridge>
  test -tags cui_dynamic ./cui -count=1 -run "^TestTextCallbacks(OwnedSnapshots|SharedFIFO|FallbackManualPollAndRemove|SettingsResetAndClose)$")
 cui_go_dialog_action_test(text_callbacks_static ""
  test ./cui -count=1 -run "^TestTextCallbacks(OwnedSnapshots|SharedFIFO|FallbackManualPollAndRemove|SettingsResetAndClose)$")
 cui_go_dialog_action_test(text_callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/text_callbacks)
 cui_go_dialog_action_test(text_callbacks_example_static ""
  run ./examples/text_callbacks)
 foreach(mode base-only text-callback-capacity text-callback-bad-owner)
  cui_go_dialog_action_test(text_callbacks_${mode} $<TARGET_FILE:cui_initial_notification_provider>
   test -tags cui_dynamic ./cui -count=1 -run "^TestTextCallbacksProvider$")
  set_tests_properties(bridge_go_dialog_action_text_callbacks_${mode} PROPERTIES
   ENVIRONMENT "CUI_VALUE_FIXTURE=${mode}")
 endforeach()
 set(_go_selection_checks "^TestSelectionCallbacks(Owners|HistoricalItemAndTeardown|SharedFIFO|HandlerMutation|SelectNetZeroAndUnsupportedOwners)$")
 cui_go_dialog_action_test(selection_callbacks $<TARGET_FILE:cui_bridge>
  test -tags cui_dynamic ./cui -count=1 -run "${_go_selection_checks}")
 cui_go_dialog_action_test(selection_callbacks_static ""
  test ./cui -count=1 -run "${_go_selection_checks}")
 cui_go_dialog_action_test(selection_callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/selection_callbacks)
 cui_go_dialog_action_test(selection_callbacks_example_static ""
  run ./examples/selection_callbacks)
 foreach(mode base-only selection-callback-capacity selection-callback-bad-owner selection-callback-bad-slot)
  cui_go_dialog_action_test(selection_callbacks_${mode} $<TARGET_FILE:cui_initial_notification_provider>
   test -tags cui_dynamic ./cui -count=1 -run "^TestSelectionCallbacksProvider$")
  set_tests_properties(bridge_go_dialog_action_selection_callbacks_${mode} PROPERTIES
   ENVIRONMENT "CUI_VALUE_FIXTURE=${mode}")
 endforeach()
 if(CUI_PICKER_CALLBACKS_LEGACY_LIBRARY)
  cui_go_dialog_action_test(picker_callbacks_legacy "${CUI_PICKER_CALLBACKS_LEGACY_LIBRARY}"
   test -tags cui_dynamic ./cui -count=1 -run "^TestPickerCallbacksLegacyProvider$")
  set_tests_properties(bridge_go_dialog_action_picker_callbacks_legacy PROPERTIES ENVIRONMENT "CUI_EXPECT_OLD_PICKER_CALLBACKS=1")
 endif()
 cui_go_dialog_action_test(combobox_callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/combobox_callbacks)
 cui_go_dialog_action_test(combobox_callbacks_example_static ""
  run ./examples/combobox_callbacks)
 if(CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY)
  cui_go_dialog_action_test(combobox_callbacks_legacy "${CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY}"
   test -tags cui_dynamic ./cui -count=1 -run "^Test(ComboBoxCallbacksLegacyProvider|ComboBoxNotificationV1)$")
  set_tests_properties(bridge_go_dialog_action_combobox_callbacks_legacy PROPERTIES ENVIRONMENT "CUI_EXPECT_OLD_COMBOBOX=1")
 endif()
 cui_go_dialog_action_test(tree_callbacks_example $<TARGET_FILE:cui_bridge>
  run -tags cui_dynamic ./examples/tree_callbacks)
 cui_go_dialog_action_test(tree_callbacks_example_static ""
  run ./examples/tree_callbacks)
 if(CUI_TREE_CALLBACKS_LEGACY_LIBRARY)
  cui_go_dialog_action_test(tree_callbacks_legacy "${CUI_TREE_CALLBACKS_LEGACY_LIBRARY}"
   test -tags cui_dynamic ./cui -count=1 -run "^TestTreeCallbacksLegacyProvider$")
  set_tests_properties(bridge_go_dialog_action_tree_callbacks_legacy PROPERTIES ENVIRONMENT "CUI_EXPECT_OLD_TREE_CALLBACKS=1")
 endif()
 if(CUI_COMMAND_CALLBACKS_LEGACY_LIBRARY)
  cui_go_dialog_action_test(command_callbacks_legacy "${CUI_COMMAND_CALLBACKS_LEGACY_LIBRARY}"
   test -tags cui_dynamic ./cui -count=1 -run "^TestCommandCallbacksLegacyProvider$")
  set_tests_properties(bridge_go_dialog_action_command_callbacks_legacy PROPERTIES ENVIRONMENT "CUI_EXPECT_OLD_COMMAND_CALLBACKS=1")
 endif()
 set(CUI_MENU_COMMAND_LEGACY_LIBRARY "" CACHE FILEPATH "Optional shared provider without typed Menu commands")
 if(CUI_MENU_COMMAND_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_MENU_COMMAND_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_MENU_COMMAND_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_MENU_COMMAND_LEGACY_LIBRARY must name an existing shared provider")
  endif()
  cui_go_dialog_action_test(menu_callbacks_legacy "${CUI_MENU_COMMAND_LEGACY_LIBRARY}"
   test -tags cui_dynamic ./cui -count=1 -run "^Test(MenuCallbacksLegacyProvider|MenuCommandNotificationV1)$")
  set_tests_properties(bridge_go_dialog_action_menu_callbacks_legacy PROPERTIES ENVIRONMENT "CUI_EXPECT_OLD_MENU_COMMAND=1")
 endif()
 set(CUI_GO_DIALOG_ACTION_LEGACY_LIBRARY "" CACHE FILEPATH "Optional composed Dialog bridge without typed action notices")
 if(CUI_GO_DIALOG_ACTION_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_GO_DIALOG_ACTION_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_GO_DIALOG_ACTION_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_GO_DIALOG_ACTION_LEGACY_LIBRARY must name an existing shared provider")
  endif()
  cui_go_dialog_action_test(legacy "${CUI_GO_DIALOG_ACTION_LEGACY_LIBRARY}"
   test -tags cui_dynamic ./cui -count=1 -run "^TestDialog(ActionNotification|Callbacks)LegacyProvider$")
  set_tests_properties(bridge_go_dialog_action_legacy PROPERTIES ENVIRONMENT "CUI_EXPECT_LEGACY_DIALOG_ACTIONS=1")
 endif()
 set(CUI_GO_DIALOG_CLOSE_LEGACY_LIBRARY "" CACHE FILEPATH "Optional Dialog provider with named actions and no close causes")
 if(CUI_GO_DIALOG_CLOSE_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_GO_DIALOG_CLOSE_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_GO_DIALOG_CLOSE_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_GO_DIALOG_CLOSE_LEGACY_LIBRARY must name an existing shared provider")
  endif()
  cui_go_dialog_action_test(close_legacy "${CUI_GO_DIALOG_CLOSE_LEGACY_LIBRARY}"
   test -tags cui_dynamic ./cui -count=1 -run "^TestDialog(CloseNotification|Callbacks)LegacyProvider$")
  set_tests_properties(bridge_go_dialog_action_close_legacy PROPERTIES ENVIRONMENT "CUI_EXPECT_LEGACY_DIALOG_CLOSE=1")
 endif()
 add_library(cui_go_dialog_action_provider SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/dialog_action_notifications_fixture.c)
 target_link_options(cui_go_dialog_action_provider PRIVATE "LINKER:--no-as-needed")
 target_link_libraries(cui_go_dialog_action_provider PRIVATE cui_bridge)
 cui_warnings(cui_go_dialog_action_provider)
 foreach(mode valid index-only source-only bad-role bad-source extra-flags unflagged-index
              same-owner zero-generation bad-origin legacy-value unrequested)
  cui_go_dialog_action_test(protocol_${mode} $<TARGET_FILE:cui_go_dialog_action_provider>
   test -tags cui_dynamic ./cui -count=1 -run "^TestDialogActionNotificationProtocol$")
  set_tests_properties(bridge_go_dialog_action_protocol_${mode} PROPERTIES
   ENVIRONMENT "CUI_DIALOG_ACTION_FIXTURE=${mode}")
 endforeach()
 add_library(cui_go_dialog_close_provider SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/dialog_close_notifications_fixture.c)
 target_link_options(cui_go_dialog_close_provider PRIVATE "LINKER:--no-as-needed")
 target_link_libraries(cui_go_dialog_close_provider PRIVATE cui_bridge)
 cui_warnings(cui_go_dialog_close_provider)
 foreach(mode valid index-only source-only close-only request bad-cause wide-cause bad-source wide-source
              extra-flags wide-flags unflagged-index bad-request zero-generation bad-origin legacy-value unrequested)
  cui_go_dialog_action_test(close_protocol_${mode} $<TARGET_FILE:cui_go_dialog_close_provider>
   test -tags cui_dynamic ./cui -count=1 -run "^TestDialogCloseNotificationProtocol$")
  set_tests_properties(bridge_go_dialog_action_close_protocol_${mode} PROPERTIES
   ENVIRONMENT "CUI_DIALOG_CLOSE_FIXTURE=${mode}")
 endforeach()
endif()
option(CUI_GO_NOTIFICATION_TESTS "Check retained Notification composition with Go on Linux" OFF)
if(CUI_GO_NOTIFICATION_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Go Notification provider tests currently support Linux only")
 endif()
 find_program(CUI_GO_NOTIFICATION_EXECUTABLE go REQUIRED)
 function(cui_go_notification_test suffix provider expect_slots expect_expanded_slots)
  add_test(NAME bridge_go_notification_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   GOMAXPROCS=1 GOFLAGS=-p=1 GOPROXY=off GOSUMDB=off GOTOOLCHAIN=local
   CUI_BRIDGE_LIBRARY=${provider} CUI_EXPECT_NOTIFICATION_SLOTS=${expect_slots}
   CUI_EXPECT_EXPANDED_NOTIFICATION_SLOTS=${expect_expanded_slots}
   CUI_EXPECT_NOTIFICATION_CARD_STYLE=${expect_slots} CUI_EXPECT_NOTIFICATION_CLOSE_STYLE=${expect_slots}
   CUI_EXPECT_NOTIFICATION_ACTION=1
   ${CUI_GO_NOTIFICATION_EXECUTABLE} ${ARGN})
  set_tests_properties(bridge_go_notification_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/go" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 set(notification_go_tests "^TestNotification(Action|AutoHide|Composition)")
 cui_go_notification_test(dynamic $<TARGET_FILE:cui_bridge> 1 1
  test -tags cui_dynamic ./cui -count=1 -run "${notification_go_tests}")
 cui_go_notification_test(static "" 1 1 test ./cui -count=1 -run "${notification_go_tests}")
 cui_go_notification_test(example $<TARGET_FILE:cui_bridge> 1 1
  run -tags cui_dynamic ./examples/notification_composition)
 cui_go_notification_test(example_static "" 1 1 run ./examples/notification_composition)
 set(CUI_GO_NOTIFICATION_SLOT_LEGACY_LIBRARY "" CACHE FILEPATH "Existing Go bridge with a single Notification action and without named slots")
 if(CUI_GO_NOTIFICATION_SLOT_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_GO_NOTIFICATION_SLOT_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_GO_NOTIFICATION_SLOT_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_GO_NOTIFICATION_SLOT_LEGACY_LIBRARY must name an existing shared provider")
  endif()
  cui_go_notification_test(legacy "${CUI_GO_NOTIFICATION_SLOT_LEGACY_LIBRARY}" 0 0
   test -tags cui_dynamic ./cui -count=1 -run "^TestNotification(CompositionProvider|CompositionCardStyle|CompositionCloseStyle|Action)$")
 endif()
 set(CUI_GO_NOTIFICATION_ORIGINAL_SLOT_LIBRARY "" CACHE FILEPATH "Existing Go bridge with named Notification slots and no slot-kind query")
 if(CUI_GO_NOTIFICATION_ORIGINAL_SLOT_LIBRARY)
  if(NOT EXISTS "${CUI_GO_NOTIFICATION_ORIGINAL_SLOT_LIBRARY}" OR IS_DIRECTORY "${CUI_GO_NOTIFICATION_ORIGINAL_SLOT_LIBRARY}")
   message(FATAL_ERROR "CUI_GO_NOTIFICATION_ORIGINAL_SLOT_LIBRARY must name an existing shared provider")
  endif()
  cui_go_notification_test(original "${CUI_GO_NOTIFICATION_ORIGINAL_SLOT_LIBRARY}" 1 0
   test -tags cui_dynamic ./cui -count=1 -run "${notification_go_tests}")
  cui_go_notification_test(example_original "${CUI_GO_NOTIFICATION_ORIGINAL_SLOT_LIBRARY}" 1 0
   run -tags cui_dynamic ./examples/notification_composition)
 endif()
endif()
option(CUI_GO_ICON_TESTS "Check owned Icon resources and retained Icon/Badge with Go on Linux" OFF)
if(CUI_GO_ICON_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Go Icon and Badge provider tests currently support Linux only")
 endif()
 find_program(CUI_GO_ICON_EXECUTABLE go REQUIRED)
 function(cui_go_icon_test suffix library unsupported presentation)
  add_test(NAME bridge_go_icon_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   GOMAXPROCS=1 GOFLAGS=-p=1 GOPROXY=off GOSUMDB=off GOTOOLCHAIN=local
   CUI_BRIDGE_LIBRARY=${library} CUI_TEST_ICON_RESOURCE_UNSUPPORTED=${unsupported}
   CUI_TEST_ICON_BADGE_PROVIDER=${presentation}
   ${CUI_GO_ICON_EXECUTABLE} ${ARGN})
  set_tests_properties(bridge_go_icon_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/go" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 cui_go_icon_test(dynamic $<TARGET_FILE:cui_bridge> 0 current
  test -tags cui_dynamic ./cui -count=1 -run "^Test(Icon(Resource|AndMessage)|Configured(Icon|Badge))")
 cui_go_icon_test(static "" 0 current
  test ./cui -count=1 -run "^Test(Icon(Resource|AndMessage)|Configured(Icon|Badge))")
 cui_go_icon_test(example "" 0 current run ./examples/icon_resource)
 cui_go_icon_test(inbox "" 0 current run ./examples/icon_badge_inbox)
 set(CUI_GO_ICON_LEGACY_LIBRARY "" CACHE FILEPATH "Optional pre-resource Go bridge provider")
 if(CUI_GO_ICON_LEGACY_LIBRARY)
  cui_go_icon_test(legacy "${CUI_GO_ICON_LEGACY_LIBRARY}" 1 legacy
   test -tags cui_dynamic ./cui -count=1 -run "^Test(Icon(ResourceOptionalProvider|AndMessage)|ConfiguredIconBadgeProvider)$")
 endif()
 set(CUI_GO_ICON_ALPHA4_LIBRARY "" CACHE FILEPATH "Optional published alpha.4 Go bridge provider")
 if(CUI_GO_ICON_ALPHA4_LIBRARY)
  cui_go_icon_test(alpha4 "${CUI_GO_ICON_ALPHA4_LIBRARY}" 0 alpha4
   test -tags cui_dynamic ./cui -count=1 -run "^Test(Icon(Resource|AndMessage)|ConfiguredIconBadgeProvider)")
 endif()
 set(CUI_GO_ICON_PARTIAL_BADGE_LIBRARY "" CACHE FILEPATH "Optional Go bridge provider with an incomplete Badge group")
 if(CUI_GO_ICON_PARTIAL_BADGE_LIBRARY)
  cui_go_icon_test(partial_badge "${CUI_GO_ICON_PARTIAL_BADGE_LIBRARY}" 0 partial-badge
   test -tags cui_dynamic ./cui -count=1 -run "^TestConfiguredIconBadgeProvider$")
 endif()
 if(CUI_BRIDGE_NATIVE_TESTS)
  cui_go_icon_test(native $<TARGET_FILE:cui_bridge> 0 current
   run -tags cui_dynamic ./examples/icon_badge_inbox --font ${CUI_TEST_FONT} --smoke)
 endif()
endif()
option(CUI_GO_SKELETON_TESTS "Check responsive Skeleton authoring with Go on Linux" OFF)
if(CUI_GO_SKELETON_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Go Skeleton provider tests currently support Linux only")
 endif()
 find_program(CUI_GO_SKELETON_EXECUTABLE go REQUIRED)
 set(_cui_go_env GOMAXPROCS=1 GOFLAGS=-p=1 GOPROXY=off GOSUMDB=off GOTOOLCHAIN=local)
 function(cui_go_skeleton_test suffix library unsupported)
  add_test(NAME bridge_go_skeleton_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   ${_cui_go_env} CUI_BRIDGE_LIBRARY=${library} CUI_TEST_UNSUPPORTED_SKELETON=${unsupported}
   ${CUI_GO_SKELETON_EXECUTABLE} ${ARGN})
  set_tests_properties(bridge_go_skeleton_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/go" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 cui_go_skeleton_test(dynamic $<TARGET_FILE:cui_bridge> 0
  test -tags cui_dynamic ./cui -count=1 -run "^TestResponsiveSkeleton")
 cui_go_skeleton_test(static "" 0 test ./cui -count=1 -run "^TestResponsiveSkeleton")
 cui_go_skeleton_test(example "" 0 run ./examples/skeleton_profile)
 foreach(provider LEGACY PARTIAL)
  set(CUI_GO_SKELETON_${provider}_LIBRARY "" CACHE FILEPATH "Optional Go Skeleton ${provider} provider")
  if(CUI_GO_SKELETON_${provider}_LIBRARY)
   string(TOLOWER ${provider} suffix)
   cui_go_skeleton_test(${suffix} "${CUI_GO_SKELETON_${provider}_LIBRARY}" 1
    test -tags cui_dynamic ./cui -count=1 -run "^TestResponsiveSkeletonOptionalProvider$")
  endif()
 endforeach()
 if(CUI_BRIDGE_NATIVE_TESTS)
  cui_go_skeleton_test(native $<TARGET_FILE:cui_bridge> 0
   run -tags cui_dynamic ./examples/skeleton_profile --font ${CUI_TEST_FONT} --smoke)
 endif()
endif()
option(CUI_GO_KEYED_DATA_TABLE_TESTS "Check keyed DataTable authoring and paging with Go on Linux" OFF)
option(CUI_GO_DATA_TABLE_INTERACTION_TESTS "Check exact DataTable interactions with Go on Linux" OFF)
option(CUI_RUST_DATA_TABLE_INTERACTION_TESTS "Check exact DataTable interactions with Rust on Linux" OFF)
if(CUI_GO_DATA_TABLE_INTERACTION_TESTS OR CUI_RUST_DATA_TABLE_INTERACTION_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Exact DataTable provider tests currently support Linux only")
 endif()
 add_library(cui_data_table_interaction_fixture SHARED
  ${CUI_BRIDGE_ROOT}/bindings/tests/data_table_interaction_provider.c)
 target_include_directories(cui_data_table_interaction_fixture PRIVATE ${CUI_BRIDGE_ROOT}/include)
 target_link_libraries(cui_data_table_interaction_fixture PRIVATE
  "-Wl,--no-as-needed" cui_bridge "-Wl,--as-needed")
 cui_warnings(cui_data_table_interaction_fixture)
endif()
if(CUI_GO_KEYED_DATA_TABLE_TESTS OR CUI_GO_DATA_TABLE_INTERACTION_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Go DataTable provider tests currently support Linux only")
 endif()
 find_program(CUI_GO_KEYED_DATA_TABLE_EXECUTABLE go REQUIRED)
 function(cui_go_data_table_test name library legacy)
  add_test(NAME bridge_go_${name} COMMAND ${CMAKE_COMMAND} -E env
   GOMAXPROCS=1 GOFLAGS=-p=1 GOPROXY=off GOSUMDB=off GOTOOLCHAIN=local
   CUI_BRIDGE_LIBRARY=${library} CUI_KEYED_DATA_TABLE_LEGACY=${legacy} SDL_RENDER_DRIVER=software
   ${CUI_GO_KEYED_DATA_TABLE_EXECUTABLE} ${ARGN})
  set_tests_properties(bridge_go_${name} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/go" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
endif()

if(CUI_GO_DATA_TABLE_INTERACTION_TESTS)
 set(_go_table_interaction_tests "^Test(DataTableInteraction(Callbacks|Manual)|DataTableColumn(Geometry|Pinning)|DataTableContent|DataTableLoading|DataTableRowHeaders|DataTableSelectionSet(Dispatch|Management|Manual)|InteractionNotificationV1MixedFIFO)$")
 cui_go_data_table_test(data_table_interactions_dynamic $<TARGET_FILE:cui_bridge> 0
  test -tags cui_dynamic ./cui -count=1 -run "${_go_table_interaction_tests}")
 cui_go_data_table_test(data_table_interactions_static "" 0
  test ./cui -count=1 -run "${_go_table_interaction_tests}")
 set_tests_properties(bridge_go_data_table_interactions_dynamic bridge_go_data_table_interactions_static
  PROPERTIES ENVIRONMENT "CUI_VALUE_REAL=1")
 cui_go_data_table_test(data_table_interactions_example "" 0 run ./examples/data_table_interactions)
 cui_go_data_table_test(data_table_content_example "" 0 run ./examples/data_table_interactions -content)
 cui_go_data_table_test(data_table_selection_set_example "" 0 run ./examples/data_table_interactions -multi)
 set(CUI_GO_DATA_TABLE_SELECTION_LEGACY_LIBRARY "" CACHE FILEPATH
  "Optional existing bridge with ButtonGroup but without DataTable selection sets")
 if(CUI_GO_DATA_TABLE_SELECTION_LEGACY_LIBRARY)
  cui_go_data_table_test(data_table_row_headers_legacy "${CUI_GO_DATA_TABLE_SELECTION_LEGACY_LIBRARY}" 0
   test -tags cui_dynamic ./cui -count=1 -run "^TestDataTableRowHeaderProvider$")
  set_tests_properties(bridge_go_data_table_row_headers_legacy PROPERTIES ENVIRONMENT
   "CUI_DATA_TABLE_INTERACTION_FIXTURE=row-header-legacy")
  cui_go_data_table_test(data_table_selection_set_legacy "${CUI_GO_DATA_TABLE_SELECTION_LEGACY_LIBRARY}" 0
   test -tags cui_dynamic ./cui -count=1 -run "^TestDataTableSelectionSetLegacy$")
  set_tests_properties(bridge_go_data_table_selection_set_legacy PROPERTIES ENVIRONMENT
   "CUI_EXPECT_LEGACY_DATA_TABLE_SELECTION=1")
 endif()
 foreach(provider protocol no-category)
  cui_go_data_table_test(data_table_interactions_${provider} $<TARGET_FILE:cui_data_table_interaction_fixture> 0
   test -tags cui_dynamic ./cui -count=1 -run "^Test(DataTableInteractionProvider|DataTableSelectionSetProtocol)$")
  set_tests_properties(bridge_go_data_table_interactions_${provider} PROPERTIES ENVIRONMENT
   "CUI_TEST_DATA_TABLE_INTERACTION_PROVIDER=${provider};CUI_DATA_TABLE_INTERACTION_FIXTURE=${provider}")
 endforeach()
 foreach(mode no-category row-header-context row-header-accessibility row-header-invalid-source
              row-header-reserved row-header-zero-key row-header-wrong-phase)
  cui_go_data_table_test(data_table_row_headers_${mode} $<TARGET_FILE:cui_data_table_interaction_fixture> 0
   test -tags cui_dynamic ./cui -count=1 -run "^TestDataTableRowHeaderProvider$")
  set_tests_properties(bridge_go_data_table_row_headers_${mode} PROPERTIES ENVIRONMENT
   "CUI_DATA_TABLE_INTERACTION_FIXTURE=${mode}")
 endforeach()
 foreach(mode no-category geometry-valid geometry-nan)
  cui_go_data_table_test(data_table_columns_${mode} $<TARGET_FILE:cui_data_table_interaction_fixture> 0
   test -tags cui_dynamic ./cui -count=1 -run "^TestDataTableColumnProvider$")
  set_tests_properties(bridge_go_data_table_columns_${mode} PROPERTIES ENVIRONMENT
   "CUI_DATA_TABLE_INTERACTION_FIXTURE=${mode}")
 endforeach()
endif()

if(CUI_GO_KEYED_DATA_TABLE_TESTS)
 set(CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY "" CACHE FILEPATH "Optional existing bridge without keyed tables")
 cui_go_data_table_test(keyed_data_table_dynamic $<TARGET_FILE:cui_bridge> 0
  test -tags cui_dynamic ./cui -count=1 -run "^Test(KeyedDataTable|DataTable)$")
 cui_go_data_table_test(keyed_data_table_static "" 0
  test ./cui -count=1 -run "^Test(KeyedDataTable|DataTable)$")
 cui_go_data_table_test(keyed_data_table_example "" 0 run ./examples/data_table_live)
 cui_go_data_table_test(data_table_paging_dynamic $<TARGET_FILE:cui_bridge> 0
  test -tags cui_dynamic ./cui -count=1 -run "^TestDataTablePaging(EmptyAndOwnerThread)?$")
 cui_go_data_table_test(data_table_paging_static "" 0
  test ./cui -count=1 -run "^TestDataTablePaging(EmptyAndOwnerThread)?$")
 cui_go_data_table_test(data_table_paging_example "" 0 run ./examples/data_table_paging)
 cui_go_data_table_test(data_table_capacity_dynamic $<TARGET_FILE:cui_bridge> 0
  test -tags cui_dynamic ./cui -count=1 -run "^TestDataTableCapacity(Limits)?$")
 cui_go_data_table_test(data_table_capacity_static "" 0
  test ./cui -count=1 -run "^TestDataTableCapacity(Limits)?$")
 cui_go_data_table_test(data_table_capacity_example "" 0
  run ./examples/data_table_paging --larger)

 function(cui_go_capacity_fixture target provider)
  add_library(${target} SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/data_table_capacity_provider.c)
  target_include_directories(${target} PRIVATE ${CUI_BRIDGE_ROOT}/include)
  target_link_libraries(${target} PRIVATE "-Wl,--no-as-needed" ${provider} "-Wl,--as-needed")
  if(ARGN)
   target_compile_definitions(${target} PRIVATE ${ARGN})
  endif()
  cui_warnings(${target})
 endfunction()
 cui_go_capacity_fixture(cui_go_capacity_query_fixture cui_bridge)
 cui_go_capacity_fixture(cui_go_capacity_rejected_fixture cui_bridge CUI_TEST_CAPACITY_SETTER_ONLY)
 foreach(mode limited zero large rejected)
  if(mode STREQUAL "rejected")
   set(_go_capacity_fixture cui_go_capacity_rejected_fixture)
  else()
   set(_go_capacity_fixture cui_go_capacity_query_fixture)
  endif()
  cui_go_data_table_test(data_table_capacity_${mode} $<TARGET_FILE:${_go_capacity_fixture}> 0
   test -tags cui_dynamic ./cui -count=1 -run "^TestDataTableCapacityProvider$")
  set_property(TEST bridge_go_data_table_capacity_${mode} PROPERTY
   ENVIRONMENT "CUI_DATA_TABLE_CAPACITY_FIXTURE=${mode}")
 endforeach()

 add_library(cui_go_paging_fixture SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/data_table_paging_provider.c)
 target_include_directories(cui_go_paging_fixture PRIVATE ${CUI_BRIDGE_ROOT}/include)
 target_link_libraries(cui_go_paging_fixture PRIVATE "-Wl,--no-as-needed" cui_bridge "-Wl,--as-needed")
 cui_warnings(cui_go_paging_fixture)
 foreach(mode exact frame reserved window visible capacity different_capacity explicit_capacity key size)
  cui_go_data_table_test(data_table_paging_${mode} $<TARGET_FILE:cui_go_paging_fixture> 0
   test -tags cui_dynamic ./cui -count=1 -run "^TestDataTablePaging(Fallback|Protocol)$")
  set_property(TEST bridge_go_data_table_paging_${mode} PROPERTY
   ENVIRONMENT "CUI_DATA_TABLE_PAGING_FIXTURE=${mode}")
 endforeach()
 if(CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY must name an existing bridge")
  endif()
  cui_go_data_table_test(keyed_data_table_legacy "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}" 1
   test -tags cui_dynamic ./cui -count=1 -run "^Test(KeyedDataTableLegacyProvider|DataTable)$")
  cui_go_data_table_test(keyed_data_table_legacy_bundled "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}" 1
   test ./cui -count=1 -run "^Test(KeyedDataTableLegacyProvider|DataTable)$")
  cui_go_data_table_test(data_table_paging_legacy "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}" 1
   test -tags cui_dynamic ./cui -count=1 -run "^TestDataTablePagingFallback$")
  cui_go_data_table_test(data_table_paging_legacy_bundled "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}" 1
   test ./cui -count=1 -run "^TestDataTablePagingFallback$")
  set_tests_properties(bridge_go_data_table_paging_legacy bridge_go_data_table_paging_legacy_bundled
   PROPERTIES ENVIRONMENT "CUI_DATA_TABLE_PAGING_FIXTURE=legacy")
  set(_go_paging_provider_dir "${CMAKE_CURRENT_BINARY_DIR}/go-data-table-paging-legacy")
  file(MAKE_DIRECTORY "${_go_paging_provider_dir}")
  file(CREATE_LINK "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}"
   "${_go_paging_provider_dir}/libcui_bridge.so" SYMBOLIC)
  add_library(cui_go_partial_paging_fixture SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/data_table_paging_provider.c)
  target_include_directories(cui_go_partial_paging_fixture PRIVATE ${CUI_BRIDGE_ROOT}/include)
  target_compile_definitions(cui_go_partial_paging_fixture PRIVATE CUI_TEST_PARTIAL_PAGING_PROVIDER)
  target_link_libraries(cui_go_partial_paging_fixture PRIVATE "-Wl,--no-as-needed"
   "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}" "-Wl,--as-needed")
  set_target_properties(cui_go_partial_paging_fixture PROPERTIES BUILD_RPATH "${_go_paging_provider_dir}")
  cui_warnings(cui_go_partial_paging_fixture)
  cui_go_data_table_test(data_table_paging_partial $<TARGET_FILE:cui_go_partial_paging_fixture> 1
   test -tags cui_dynamic ./cui -count=1 -run "^TestDataTablePagingFallback$")
  set_property(TEST bridge_go_data_table_paging_partial PROPERTY
   ENVIRONMENT "CUI_DATA_TABLE_PAGING_FIXTURE=partial")
  cui_go_data_table_test(data_table_capacity_legacy "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}" 1
   test -tags cui_dynamic ./cui -count=1 -run "^TestDataTableCapacityProvider$")
  set_property(TEST bridge_go_data_table_capacity_legacy PROPERTY
   ENVIRONMENT "CUI_DATA_TABLE_CAPACITY_FIXTURE=legacy")
  cui_go_capacity_fixture(cui_go_capacity_query_legacy_fixture "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}")
  cui_go_capacity_fixture(cui_go_capacity_setter_legacy_fixture "${CUI_GO_KEYED_DATA_TABLE_LEGACY_LIBRARY}"
   CUI_TEST_CAPACITY_SETTER_ONLY)
  foreach(mode query setter)
   set_target_properties(cui_go_capacity_${mode}_legacy_fixture PROPERTIES BUILD_RPATH "${_go_paging_provider_dir}")
   cui_go_data_table_test(data_table_capacity_${mode}_only $<TARGET_FILE:cui_go_capacity_${mode}_legacy_fixture> 1
    test -tags cui_dynamic ./cui -count=1 -run "^TestDataTableCapacityProvider$")
   set_property(TEST bridge_go_data_table_capacity_${mode}_only PROPERTY
    ENVIRONMENT "CUI_DATA_TABLE_CAPACITY_FIXTURE=${mode}-only")
  endforeach()
 endif()
 if(CUI_BRIDGE_NATIVE_TESTS)
  cui_go_data_table_test(keyed_data_table_native $<TARGET_FILE:cui_bridge> 0
   run -tags cui_dynamic ./examples/data_table_live --font ${CUI_TEST_FONT} --smoke)
  cui_go_data_table_test(data_table_paging_native $<TARGET_FILE:cui_bridge> 0
   run -tags cui_dynamic ./examples/data_table_paging --font ${CUI_TEST_FONT} --smoke)
  cui_go_data_table_test(data_table_paging_native_bundled "" 0
   run -tags cui_native ./examples/data_table_paging --font ${CUI_TEST_FONT} --smoke)
  cui_go_data_table_test(data_table_capacity_native $<TARGET_FILE:cui_bridge> 0
   run -tags cui_dynamic ./examples/data_table_paging --font ${CUI_TEST_FONT} --smoke --larger)
  cui_go_data_table_test(data_table_capacity_native_bundled "" 0
   run -tags cui_native ./examples/data_table_paging --font ${CUI_TEST_FONT} --smoke --larger)
  cui_go_data_table_test(data_table_paging_run $<TARGET_FILE:cui_bridge> 0
   test -tags cui_dynamic ./cui -count=1 -run "^TestNativeRun(Lifecycle|AfterFrame)$")
  set_property(TEST bridge_go_data_table_paging_run PROPERTY ENVIRONMENT "CUI_TEST_FONT=${CUI_TEST_FONT}")
 endif()
endif()

option(CUI_RUST_SKELETON_TESTS "Check responsive Skeleton authoring with Rust on Linux" OFF)
set(CUI_RUST_SKELETON_TARGET_DIR "${CMAKE_BINARY_DIR}/rust-skeleton-target" CACHE PATH "Reusable Cargo cache for dynamic Skeleton checks")
set(CUI_RUST_SKELETON_STATIC_TARGET_DIR "${CMAKE_BINARY_DIR}/rust-skeleton-static-target" CACHE PATH "Reusable Cargo cache for bundled Skeleton checks")
include("${CMAKE_CURRENT_LIST_DIR}/CUIPaginationBindingTests.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/CUIRatingBindingTests.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/CUIDisclosureBindingTests.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/CUIAttachmentBindingTests.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/CUIVirtualListBindingTests.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/CUISpinnerBindingTests.cmake")
if(CUI_RUST_SKELETON_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Rust Skeleton provider tests currently support Linux only")
 endif()
 find_program(CUI_RUST_SKELETON_CARGO cargo REQUIRED)
 function(cui_rust_skeleton_test suffix target library_dir unsupported)
  add_test(NAME bridge_rust_skeleton_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   --unset=CUI_BRIDGE_LIB_DIR --unset=LD_LIBRARY_PATH
   CARGO_TARGET_DIR=${target} RUSTFLAGS=-Dwarnings
   CUI_TEST_UNSUPPORTED_SKELETON=${unsupported} ${library_dir}
   ${CUI_RUST_SKELETON_CARGO} ${ARGN})
  set_tests_properties(bridge_rust_skeleton_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/rust" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 set(_cui_rust_current CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>)
 cui_rust_skeleton_test(dynamic "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_current}" 0
  test --offline --locked -j1 --test skeleton_presentation -- --test-threads=1)
 cui_rust_skeleton_test(static "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  test --offline --locked -j1 --test skeleton_presentation -- --test-threads=1)
 cui_rust_skeleton_test(example "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example skeleton_profile)
 foreach(provider LEGACY PARTIAL)
  set(CUI_RUST_SKELETON_${provider}_LIBRARY "" CACHE FILEPATH "Optional Rust Skeleton ${provider} provider")
  if(CUI_RUST_SKELETON_${provider}_LIBRARY)
   set(lib "${CUI_RUST_SKELETON_${provider}_LIBRARY}")
   if(NOT EXISTS "${lib}" OR IS_DIRECTORY "${lib}")
    message(FATAL_ERROR "CUI_RUST_SKELETON_${provider}_LIBRARY must name an existing provider")
   endif()
   string(TOLOWER ${provider} suffix)
   set(provider_dir "${CMAKE_CURRENT_BINARY_DIR}/rust-skeleton-providers/${suffix}")
   file(MAKE_DIRECTORY "${provider_dir}")
   file(CREATE_LINK "${lib}" "${provider_dir}/libcui_bridge.so" SYMBOLIC)
   cui_rust_skeleton_test(${suffix} "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_current};LD_LIBRARY_PATH=${provider_dir}" 1
    test --offline --locked -j1 --test skeleton_presentation -- --exact optional_provider_preserves_legacy)
  endif()
 endforeach()
 if(CUI_BRIDGE_NATIVE_TESTS)
  cui_rust_skeleton_test(native "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_current}" 0
   run --offline --locked -j1 --example skeleton_profile -- --font ${CUI_TEST_FONT} --smoke)
 endif()
endif()
option(CUI_RUST_ICON_TESTS "Check owned Icon resources and retained Icon/Badge with Rust on Linux" OFF)
if(CUI_RUST_ICON_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Rust Icon provider tests currently support Linux only")
 endif()
 find_program(CUI_RUST_ICON_CARGO cargo REQUIRED)
 set(CUI_RUST_ICON_TARGET_DIR "${CUI_RUST_SKELETON_TARGET_DIR}" CACHE PATH "Reusable Cargo cache for shared Rust Icon tests")
 set(CUI_RUST_ICON_STATIC_TARGET_DIR "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" CACHE PATH "Reusable Cargo cache for bundled Rust Icon tests")
 function(cui_rust_icon_test suffix target library_dir unsupported)
  string(REGEX REPLACE "^badge_" "" provider "${suffix}")
  add_test(NAME bridge_rust_icon_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   --unset=CUI_BRIDGE_LIB_DIR --unset=LD_LIBRARY_PATH
   CARGO_TARGET_DIR=${target} RUSTFLAGS=-Dwarnings
   CUI_TEST_ICON_RESOURCE_UNSUPPORTED=${unsupported}
   CUI_TEST_ICON_BADGE_PROVIDER=${provider} ${library_dir}
   ${CUI_RUST_ICON_CARGO} ${ARGN})
  set_tests_properties(bridge_rust_icon_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/rust" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 set(_cui_rust_icon_shared CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>)
 cui_rust_icon_test(dynamic "${CUI_RUST_ICON_TARGET_DIR}" "${_cui_rust_icon_shared}" 0
  test --offline --locked -j1 --test icon_resources -- --test-threads=1)
 cui_rust_icon_test(static "${CUI_RUST_ICON_STATIC_TARGET_DIR}" "" 0
  test --offline --locked -j1 --test icon_resources -- --test-threads=1)
 cui_rust_icon_test(example "${CUI_RUST_ICON_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example icon_resource)
 cui_rust_icon_test(badge_dynamic "${CUI_RUST_ICON_TARGET_DIR}" "${_cui_rust_icon_shared}" 0
  test --offline --locked -j1 --test icon_badge -- --test-threads=1)
 cui_rust_icon_test(badge_static "${CUI_RUST_ICON_STATIC_TARGET_DIR}" "" 0
  test --offline --locked -j1 --test icon_badge -- --test-threads=1)
 cui_rust_icon_test(badge_inbox "${CUI_RUST_ICON_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example icon_badge_inbox)
 if(CUI_BRIDGE_NATIVE_TESTS)
  cui_rust_icon_test(badge_native "${CUI_RUST_ICON_TARGET_DIR}" "${_cui_rust_icon_shared}" 0
   run --offline --locked -j1 --example icon_badge_inbox -- --font ${CUI_TEST_FONT} --smoke)
 endif()
 foreach(provider LEGACY ALPHA4 PARTIAL_BADGE)
  set(CUI_RUST_ICON_${provider}_LIBRARY "" CACHE FILEPATH "Optional Rust Icon ${provider} provider")
  if(CUI_RUST_ICON_${provider}_LIBRARY)
   set(lib "${CUI_RUST_ICON_${provider}_LIBRARY}")
   if(NOT EXISTS "${lib}" OR IS_DIRECTORY "${lib}")
    message(FATAL_ERROR "CUI_RUST_ICON_${provider}_LIBRARY must name an existing provider")
   endif()
   string(TOLOWER ${provider} suffix)
   set(provider_dir "${CMAKE_CURRENT_BINARY_DIR}/rust-icon-providers/${suffix}")
   file(MAKE_DIRECTORY "${provider_dir}")
   file(CREATE_LINK "${lib}" "${provider_dir}/libcui_bridge.so" SYMBOLIC)
   set(selection)
   set(unsupported 0)
   if(provider STREQUAL "LEGACY")
    set(selection --exact optional_provider_preserves_legacy)
    set(unsupported 1)
   endif()
   set(library "${_cui_rust_icon_shared};LD_LIBRARY_PATH=${provider_dir}")
   if(NOT provider STREQUAL "PARTIAL_BADGE")
    cui_rust_icon_test(${suffix} "${CUI_RUST_ICON_TARGET_DIR}" "${library}" ${unsupported}
     test --offline --locked -j1 --test icon_resources -- --test-threads=1 ${selection})
   endif()
   cui_rust_icon_test(badge_${suffix} "${CUI_RUST_ICON_TARGET_DIR}" "${library}" ${unsupported}
    test --offline --locked -j1 --test icon_badge -- --exact optional_provider_preserves_legacy)
  endif()
 endforeach()
endif()
option(CUI_RUST_KEYED_DATA_TABLE_TESTS "Check keyed DataTable authoring and paging with Rust on Linux" OFF)
if(CUI_RUST_KEYED_DATA_TABLE_TESTS OR CUI_RUST_DATA_TABLE_INTERACTION_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Rust DataTable provider tests currently support Linux only")
 endif()
 find_program(CUI_RUST_KEYED_DATA_TABLE_CARGO cargo REQUIRED)
 function(cui_rust_data_table_test name target library legacy)
  add_test(NAME bridge_rust_${name} COMMAND ${CMAKE_COMMAND} -E env
   --unset=CUI_BRIDGE_LIB_DIR --unset=LD_LIBRARY_PATH --unset=LD_PRELOAD
   CARGO_TARGET_DIR=${target} RUSTFLAGS=-Dwarnings SDL_RENDER_DRIVER=software
   CUI_RUST_KEYED_DATA_TABLE_LEGACY=${legacy} ${library}
   ${CUI_RUST_KEYED_DATA_TABLE_CARGO} ${ARGN})
  set_tests_properties(bridge_rust_${name} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/rust" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 set(_cui_rust_table_shared CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>)
endif()

if(CUI_RUST_DATA_TABLE_INTERACTION_TESTS)
 set(CUI_RUST_DATA_TABLE_SELECTION_LEGACY_LIBRARY "" CACHE FILEPATH "Optional existing Linux bridge without DataTable multi-selection")
 foreach(provider dynamic static)
  set(target "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}")
  set(library "")
  if(provider STREQUAL "dynamic")
   set(target "${CUI_RUST_SKELETON_TARGET_DIR}")
   set(library "${_cui_rust_table_shared}")
  endif()
  cui_rust_data_table_test(data_table_interactions_${provider} "${target}" "${library}" 0
   test --offline --locked -j1 --test data_table_interactions --test data_table_selection_sets --test value_notifications_v1 -- --test-threads=1)
  set_tests_properties(bridge_rust_data_table_interactions_${provider} PROPERTIES ENVIRONMENT CUI_VALUE_REAL=1)
 endforeach()
 cui_rust_data_table_test(data_table_interactions_example "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example data_table_interactions)
 cui_rust_data_table_test(data_table_content_example "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example data_table_interactions -- --content)
 cui_rust_data_table_test(data_table_selection_example "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example data_table_interactions -- --multi)
 foreach(mode valid index-only wrong-phase wrong-target unknown-source no-category)
  cui_rust_data_table_test(data_table_interactions_${mode} "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_shared};LD_PRELOAD=$<TARGET_FILE:cui_data_table_interaction_fixture>;CUI_DATA_TABLE_INTERACTION_FIXTURE=${mode}" 0
   test --offline --locked -j1 --test data_table_interactions -- --exact optional_provider_and_wire_validation)
 endforeach()
 foreach(mode no-category row-header-context row-header-accessibility row-header-invalid-source
              row-header-reserved row-header-zero-key row-header-wrong-phase)
  cui_rust_data_table_test(data_table_row_headers_${mode} "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_shared};LD_PRELOAD=$<TARGET_FILE:cui_data_table_interaction_fixture>;CUI_DATA_TABLE_INTERACTION_FIXTURE=${mode}" 0
   test --offline --locked -j1 --test data_table_interactions -- --exact row_header_optional_provider)
 endforeach()
 foreach(mode no-category geometry-valid geometry-nan)
  cui_rust_data_table_test(data_table_columns_${mode} "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_shared};LD_PRELOAD=$<TARGET_FILE:cui_data_table_interaction_fixture>;CUI_DATA_TABLE_INTERACTION_FIXTURE=${mode}" 0
   test --offline --locked -j1 --test data_table_interactions -- --exact column_optional_provider)
 endforeach()
 foreach(mode no-category set-valid set-duplicate set-no-op set-size set-count set-overflow)
  cui_rust_data_table_test(data_table_selection_${mode} "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_shared};LD_PRELOAD=$<TARGET_FILE:cui_data_table_interaction_fixture>;CUI_DATA_TABLE_INTERACTION_FIXTURE=${mode}" 0
   test --offline --locked -j1 --test data_table_selection_sets -- --exact optional_provider_and_wire_validation)
 endforeach()
 if(CUI_RUST_DATA_TABLE_SELECTION_LEGACY_LIBRARY)
  set(provider_dir "${CMAKE_CURRENT_BINARY_DIR}/rust-table-selection-legacy")
  file(MAKE_DIRECTORY "${provider_dir}")
  file(CREATE_LINK "${CUI_RUST_DATA_TABLE_SELECTION_LEGACY_LIBRARY}"
   "${provider_dir}/libcui_bridge.so" SYMBOLIC)
  cui_rust_data_table_test(data_table_row_headers_legacy "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_shared};LD_LIBRARY_PATH=${provider_dir};CUI_DATA_TABLE_INTERACTION_FIXTURE=row-header-legacy" 0
   test --offline --locked -j1 --test data_table_interactions -- --exact row_header_optional_provider)
  cui_rust_data_table_test(data_table_selection_legacy "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_shared};LD_LIBRARY_PATH=${provider_dir};CUI_DATA_TABLE_INTERACTION_FIXTURE=set-legacy" 0
   test --offline --locked -j1 --test data_table_selection_sets -- --exact optional_provider_and_wire_validation)
 endif()
endif()

if(CUI_RUST_KEYED_DATA_TABLE_TESTS)
 set(CUI_RUST_KEYED_DATA_TABLE_LEGACY_LIBRARY "" CACHE FILEPATH "Optional existing bridge without keyed tables")
 cui_rust_data_table_test(keyed_data_table_dynamic "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_table_shared}" 0
  test --offline --locked -j1 --test data_table_keyed)
 cui_rust_data_table_test(keyed_data_table_static "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  test --offline --locked -j1 --test data_table_keyed)
 cui_rust_data_table_test(keyed_data_table_example "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example data_table_live)
 cui_rust_data_table_test(data_table_paging_dynamic "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_table_shared}" 0
  test --offline --locked -j1 --test data_table_paging)
 cui_rust_data_table_test(data_table_paging_static "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  test --offline --locked -j1 --test data_table_paging)
 cui_rust_data_table_test(data_table_paging_example "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example data_table_paging)
 cui_rust_data_table_test(data_table_capacity_dynamic "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_table_shared}" 0
  test --offline --locked -j1 --test data_table_capacity -- --test-threads=1)
 cui_rust_data_table_test(data_table_capacity_static "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  test --offline --locked -j1 --test data_table_capacity -- --test-threads=1)
 cui_rust_data_table_test(data_table_capacity_removal "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  test --offline --locked -j1 --lib -- --exact data_table_capacity_tests::removes_capacity_records_for_entire_subtrees)
 cui_rust_data_table_test(data_table_capacity_example "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example data_table_paging -- --larger)
 add_library(cui_rust_capacity_query_fixture SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/data_table_capacity_provider.c)
 add_library(cui_rust_capacity_setter_fixture SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/data_table_capacity_provider.c)
 target_compile_definitions(cui_rust_capacity_setter_fixture PRIVATE CUI_TEST_CAPACITY_SETTER_ONLY)
 foreach(export query setter)
  target_include_directories(cui_rust_capacity_${export}_fixture PRIVATE ${CUI_BRIDGE_ROOT}/include)
  cui_warnings(cui_rust_capacity_${export}_fixture)
 endforeach()
 foreach(mode limited zero large rejected)
  set(fixture cui_rust_capacity_query_fixture)
  if(mode STREQUAL "rejected")
   set(fixture cui_rust_capacity_setter_fixture)
  endif()
  cui_rust_data_table_test(data_table_capacity_${mode} "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_shared};LD_PRELOAD=$<TARGET_FILE:${fixture}>;CUI_DATA_TABLE_CAPACITY_FIXTURE=${mode}" 0
   test --offline --locked -j1 --test data_table_capacity -- --exact optional_provider_preserves_ordinary_tables)
 endforeach()
 add_library(cui_rust_paging_fixture SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/data_table_paging_provider.c)
 target_include_directories(cui_rust_paging_fixture PRIVATE ${CUI_BRIDGE_ROOT}/include)
 cui_warnings(cui_rust_paging_fixture)
 foreach(mode exact frame reserved window visible capacity different_capacity explicit_capacity key size)
  set(selection copied_record_is_validated)
  if(mode STREQUAL "size")
   set(selection incompatible_provider_leaves_positional_tables_usable)
  endif()
  cui_rust_data_table_test(data_table_paging_${mode} "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_shared};LD_PRELOAD=$<TARGET_FILE:cui_rust_paging_fixture>;CUI_DATA_TABLE_PAGING_FIXTURE=${mode}" 0
   test --offline --locked -j1 --test data_table_paging -- --exact ${selection})
 endforeach()
 if(CUI_RUST_KEYED_DATA_TABLE_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_RUST_KEYED_DATA_TABLE_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_RUST_KEYED_DATA_TABLE_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_RUST_KEYED_DATA_TABLE_LEGACY_LIBRARY must name an existing bridge")
  endif()
  set(provider_dir "${CMAKE_CURRENT_BINARY_DIR}/rust-keyed-data-table-legacy")
  file(MAKE_DIRECTORY "${provider_dir}")
  file(CREATE_LINK "${CUI_RUST_KEYED_DATA_TABLE_LEGACY_LIBRARY}" "${provider_dir}/libcui_bridge.so" SYMBOLIC)
  cui_rust_data_table_test(keyed_data_table_legacy "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_table_shared};LD_LIBRARY_PATH=${provider_dir}" 1
   test --offline --locked -j1 --test data_table_keyed -- --exact legacy_provider_keeps_positional_tables_usable)
  set(_cui_rust_table_older "CUI_BRIDGE_LIB_DIR=${provider_dir};LD_LIBRARY_PATH=${provider_dir}")
  cui_rust_data_table_test(data_table_paging_legacy "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_older};CUI_DATA_TABLE_PAGING_FIXTURE=legacy" 1
   test --offline --locked -j1 --test data_table_paging -- --exact incompatible_provider_leaves_positional_tables_usable)
  add_library(cui_rust_partial_paging_fixture SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/data_table_paging_provider.c)
  target_include_directories(cui_rust_partial_paging_fixture PRIVATE ${CUI_BRIDGE_ROOT}/include)
  target_compile_definitions(cui_rust_partial_paging_fixture PRIVATE CUI_TEST_PARTIAL_PAGING_PROVIDER)
  cui_warnings(cui_rust_partial_paging_fixture)
  cui_rust_data_table_test(data_table_paging_partial "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_older};LD_PRELOAD=$<TARGET_FILE:cui_rust_partial_paging_fixture>;CUI_DATA_TABLE_PAGING_FIXTURE=partial" 1
   test --offline --locked -j1 --test data_table_paging -- --exact incompatible_provider_leaves_positional_tables_usable)
  cui_rust_data_table_test(data_table_capacity_legacy "${CUI_RUST_SKELETON_TARGET_DIR}"
   "${_cui_rust_table_older};CUI_DATA_TABLE_CAPACITY_FIXTURE=legacy" 1
   test --offline --locked -j1 --test data_table_capacity -- --exact optional_provider_preserves_ordinary_tables)
  foreach(export query setter)
   cui_rust_data_table_test(data_table_capacity_${export}_only "${CUI_RUST_SKELETON_TARGET_DIR}"
    "${_cui_rust_table_older};LD_PRELOAD=$<TARGET_FILE:cui_rust_capacity_${export}_fixture>;CUI_DATA_TABLE_CAPACITY_FIXTURE=${export}-only" 1
    test --offline --locked -j1 --test data_table_capacity -- --exact optional_provider_preserves_ordinary_tables)
  endforeach()
 endif()
 if(CUI_BRIDGE_NATIVE_TESTS)
  cui_rust_data_table_test(keyed_data_table_native "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_table_shared}" 0
   run --offline --locked -j1 --example data_table_live -- --font ${CUI_TEST_FONT} --smoke)
  cui_rust_data_table_test(data_table_paging_native "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_table_shared}" 0
   run --offline --locked -j1 --example data_table_paging -- --font ${CUI_TEST_FONT} --smoke)
  cui_rust_data_table_test(data_table_paging_native_bundled "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
   run --offline --locked -j1 --features native --example data_table_paging -- --font ${CUI_TEST_FONT} --smoke)
  cui_rust_data_table_test(data_table_capacity_native "${CUI_RUST_SKELETON_TARGET_DIR}" "${_cui_rust_table_shared}" 0
   run --offline --locked -j1 --example data_table_paging -- --font ${CUI_TEST_FONT} --smoke --larger)
  cui_rust_data_table_test(data_table_capacity_native_bundled "${CUI_RUST_SKELETON_STATIC_TARGET_DIR}" "" 0
   run --offline --locked -j1 --features native --example data_table_paging -- --font ${CUI_TEST_FONT} --smoke --larger)
 endif()
endif()
if(CUI_BRIDGE_NATIVE_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT TARGET cui_sdl3 OR NOT CUI_TEST_FONT)
  message(FATAL_ERROR "Binding native checks require Linux, SDL/text adapters and CUI_TEST_FONT")
 endif()
 foreach(tool xwininfo xwd xdotool convert)
  find_program(CUI_BRIDGE_${tool} ${tool} REQUIRED)
 endforeach()
 add_test(NAME bridge_python_native COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python
  CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge> CUI_TEST_FONT=${CUI_TEST_FONT}
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_native_virtual.py)
 add_test(NAME bridge_python_skeleton_native COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/skeleton_profile.py
  --font ${CUI_TEST_FONT} --smoke)
 add_test(NAME bridge_python_keyed_data_table_native COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
  SDL_RENDER_DRIVER=software
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_live.py
  --font ${CUI_TEST_FONT} --smoke)
 add_test(NAME bridge_python_data_table_paging_native COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
  SDL_RENDER_DRIVER=software
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_paging.py
  --font ${CUI_TEST_FONT} --smoke)
 set_tests_properties(bridge_python_data_table_paging_native PROPERTIES TIMEOUT 30)
 add_test(NAME bridge_python_data_table_capacity_native COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
  SDL_RENDER_DRIVER=software
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_paging.py
  --font ${CUI_TEST_FONT} --smoke --larger)
 set_tests_properties(bridge_python_data_table_capacity_native PROPERTIES TIMEOUT 30)
 add_test(NAME bridge_python_icon_badge_native COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
  SDL_RENDER_DRIVER=software
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/icon_badge_inbox.py
  --font ${CUI_TEST_FONT} --smoke)
endif()

add_test(NAME bridge_python_components COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_components.py)
add_test(NAME bridge_python_radio_delivery_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/radio_delivery.py)

option(CUI_GO_RADIO_MOTION_TESTS "Check retained Radio presentation with Go on Linux" OFF)
if(CUI_GO_RADIO_MOTION_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Go Radio motion provider tests currently support Linux only")
 endif()
 find_program(CUI_GO_RADIO_MOTION_EXECUTABLE go REQUIRED)
 function(cui_go_radio_motion_test suffix library legacy)
  add_test(NAME bridge_go_radio_motion_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   CUI_BRIDGE_LIBRARY=${library} CUI_TEST_RADIO_MOTION_LEGACY=${legacy}
   CUI_TEST_RADIO_CONTENT_LEGACY=${legacy}
   CUI_TEST_RADIO_TOOLTIP_LEGACY=${legacy}
   CUI_TEST_RADIO_TAB_INDEX_LEGACY=${legacy} CUI_TEST_RADIO_PAINT_LEGACY=${legacy}
   SDL_RENDER_DRIVER=software
   ${CUI_GO_RADIO_MOTION_EXECUTABLE} ${ARGN})
  set_tests_properties(bridge_go_radio_motion_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/go" RUN_SERIAL TRUE TIMEOUT 300)
 endfunction()
 cui_go_radio_motion_test(dynamic $<TARGET_FILE:cui_bridge> 0
  test -p=1 -tags cui_dynamic ./cui -run ^TestRadio -count=1)
 cui_go_radio_motion_test(static "" 0
  test -p=1 ./cui -run ^TestRadio -count=1)
 cui_go_radio_motion_test(example "" 0 run -p=1 ./examples/radio_delivery)
 set(CUI_GO_RADIO_LEGACY_LIBRARY "" CACHE FILEPATH "Optional bridge without retained Radio motion")
 if(CUI_GO_RADIO_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_GO_RADIO_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_GO_RADIO_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_GO_RADIO_LEGACY_LIBRARY must name an existing provider")
  endif()
  cui_go_radio_motion_test(legacy "${CUI_GO_RADIO_LEGACY_LIBRARY}" 1
   test -p=1 -tags cui_dynamic ./cui -run ^TestRadio -count=1)
  cui_go_radio_motion_test(legacy_bundled "${CUI_GO_RADIO_LEGACY_LIBRARY}" 1
   test -p=1 ./cui -run ^TestRadio -count=1)
 endif()
 if(CUI_BRIDGE_NATIVE_TESTS)
  cui_go_radio_motion_test(native $<TARGET_FILE:cui_bridge> 0
   run -p=1 -tags cui_dynamic ./examples/radio_delivery --font ${CUI_TEST_FONT} --smoke)
 endif()
endif()

option(CUI_RUST_BUTTON_GROUP_TESTS "Check retained ButtonGroup with Rust on Linux" OFF)
if(CUI_RUST_BUTTON_GROUP_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Rust ButtonGroup provider tests currently support Linux only")
 endif()
 find_program(CUI_RUST_BUTTON_GROUP_CARGO cargo REQUIRED)
 set(CUI_RUST_BUTTON_GROUP_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/rust-button-group-shared" CACHE PATH "Cargo targets for shared ButtonGroup tests")
 set(CUI_RUST_BUTTON_GROUP_STATIC_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/rust-button-group-static" CACHE PATH "Cargo targets for bundled ButtonGroup tests")
 function(cui_rust_button_group_test suffix target env legacy)
  add_test(NAME bridge_rust_button_group_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   --unset=CUI_BRIDGE_LIB_DIR --unset=LD_LIBRARY_PATH CARGO_TARGET_DIR=${target}
   RUSTFLAGS=-Dwarnings SDL_RENDER_DRIVER=software
   CUI_TEST_BUTTON_GROUP_LEGACY=${legacy} ${env}
   ${CUI_RUST_BUTTON_GROUP_CARGO} ${ARGN})
  set_tests_properties(bridge_rust_button_group_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/rust" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 set(_button_group_shared
  "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=$<TARGET_FILE_DIR:cui_bridge>")
 cui_rust_button_group_test(dynamic "${CUI_RUST_BUTTON_GROUP_TARGET_DIR}" "${_button_group_shared}" 0
  test --offline --locked -j1 --test button_group --test button_focus --test callback_panic
  --test notifications_v1 --test value_notifications_v1 -- --test-threads=1)
 cui_rust_button_group_test(static "${CUI_RUST_BUTTON_GROUP_STATIC_TARGET_DIR}" "" 0
  test --offline --locked -j1 --test button_group -- --test-threads=1)
 cui_rust_button_group_test(example "${CUI_RUST_BUTTON_GROUP_STATIC_TARGET_DIR}" "" 0
  run --offline --locked -j1 --example button_group)
 set(CUI_RUST_BUTTON_GROUP_LEGACY_LIBRARY "" CACHE FILEPATH "Optional bridge without retained ButtonGroup")
 if(CUI_RUST_BUTTON_GROUP_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_RUST_BUTTON_GROUP_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_RUST_BUTTON_GROUP_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_RUST_BUTTON_GROUP_LEGACY_LIBRARY must name an existing provider")
  endif()
  set(_button_group_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-button-group-legacy")
  file(MAKE_DIRECTORY "${_button_group_legacy}")
  file(CREATE_LINK "${CUI_RUST_BUTTON_GROUP_LEGACY_LIBRARY}" "${_button_group_legacy}/libcui_bridge.so" SYMBOLIC)
  cui_rust_button_group_test(legacy "${CUI_RUST_BUTTON_GROUP_TARGET_DIR}"
   "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_button_group_legacy}" 1
   test --offline --locked -j1 --test button_group older_provider_runs_ordinary_buttons -- --test-threads=1)
 endif()
 if(CUI_BRIDGE_NATIVE_TESTS)
  cui_rust_button_group_test(native "${CUI_RUST_BUTTON_GROUP_TARGET_DIR}" "${_button_group_shared}" 0
   run --offline --locked -j1 --example button_group -- --font ${CUI_TEST_FONT} --smoke)
 endif()
endif()

option(CUI_RUST_DIALOG_ACTION_TESTS "Check typed retained Dialog notifications with Rust on Linux" OFF)
if(CUI_RUST_DIALOG_ACTION_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Rust Dialog notification provider tests currently support Linux only")
 endif()
 find_program(CUI_RUST_DIALOG_ACTION_CARGO cargo REQUIRED)
 set(CUI_RUST_DIALOG_ACTION_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/rust-dialog-action-shared" CACHE PATH "Cargo targets for shared Dialog action tests")
 set(CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/rust-dialog-action-static" CACHE PATH "Cargo targets for bundled Dialog action tests")
 function(cui_rust_dialog_action_test suffix target env)
  add_test(NAME bridge_rust_dialog_action_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   --unset=CUI_BRIDGE_LIB_DIR --unset=LD_LIBRARY_PATH CARGO_TARGET_DIR=${target}
   RUSTFLAGS=-Dwarnings ${env} ${CUI_RUST_DIALOG_ACTION_CARGO} ${ARGN})
  set_tests_properties(bridge_rust_dialog_action_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/rust" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 set(_dialog_action_shared
  "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=$<TARGET_FILE_DIR:cui_bridge>")
 cui_rust_dialog_action_test(dynamic "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared};CUI_VALUE_REAL=1"
  test --offline --locked -j1 --test dialog_actions --test dialog_close --test dialog_callbacks --test dialog_composition --test attachment
  --test input_submit --test button_group --test notifications_v1 --test value_notifications_v1
  --test menu_callbacks --test command_callbacks --test tree_callbacks --test combobox_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" "CUI_VALUE_REAL=1"
  test --offline --locked -j1 --test dialog_actions --test dialog_close --test dialog_callbacks --test dialog_composition --test attachment
  --test input_submit --test button_group --test notifications_v1 --test value_notifications_v1
  --test menu_callbacks --test command_callbacks --test tree_callbacks --test combobox_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example dialog_actions)
 cui_rust_dialog_action_test(example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example dialog_actions)
 cui_rust_dialog_action_test(close_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example dialog_close_causes)
 cui_rust_dialog_action_test(close_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example dialog_close_causes)
 cui_rust_dialog_action_test(callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example dialog_callbacks)
 cui_rust_dialog_action_test(callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example dialog_callbacks)
 cui_rust_dialog_action_test(menu_callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example menu_callbacks)
 cui_rust_dialog_action_test(menu_callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example menu_callbacks)
 cui_rust_dialog_action_test(command_callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example command_callbacks)
 cui_rust_dialog_action_test(command_callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example command_callbacks)
 cui_rust_dialog_action_test(picker_callbacks "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  test --offline --locked -j1 --test picker_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(picker_callbacks_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  test --offline --locked -j1 --test picker_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(picker_callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example picker_callbacks)
 cui_rust_dialog_action_test(picker_callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example picker_callbacks)
 cui_rust_dialog_action_test(boolean_callbacks "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  test --offline --locked -j1 --test boolean_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(boolean_callbacks_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  test --offline --locked -j1 --test boolean_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(boolean_callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example boolean_callbacks)
 cui_rust_dialog_action_test(boolean_callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example boolean_callbacks)
 cui_boolean_notification_test_providers()
 foreach(mode capacity unavailable)
  cui_rust_dialog_action_test(boolean_callbacks_${mode} "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}"
   "${_dialog_action_shared};LD_PRELOAD=$<TARGET_FILE:cui_boolean_notification_provider>;CUI_NOTIFICATION_FIXTURE=${mode};CUI_BOOLEAN_PROVIDER=${mode}"
   test --offline --locked -j1 --test boolean_callbacks provider_capability_and_capacity -- --exact)
 endforeach()
 cui_rust_dialog_action_test(boolean_callbacks_initial "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}"
  "${_dialog_action_shared};LD_PRELOAD=$<TARGET_FILE:cui_initial_notification_provider>;CUI_VALUE_FIXTURE=base-only;CUI_BOOLEAN_PROVIDER=base-only"
  test --offline --locked -j1 --test boolean_callbacks provider_capability_and_capacity -- --exact)
 cui_rust_dialog_action_test(scalar_callbacks "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  test --offline --locked -j1 --test scalar_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(scalar_callbacks_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  test --offline --locked -j1 --test scalar_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(scalar_callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example scalar_callbacks)
 cui_rust_dialog_action_test(scalar_callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example scalar_callbacks)
 foreach(mode base-only scalar-callback-capacity)
  cui_rust_dialog_action_test(scalar_callbacks_${mode} "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}"
   "${_dialog_action_shared};LD_PRELOAD=$<TARGET_FILE:cui_initial_notification_provider>;CUI_VALUE_FIXTURE=${mode}"
   test --offline --locked -j1 --test scalar_callbacks provider_capability_and_capacity -- --exact)
 endforeach()
 cui_rust_dialog_action_test(text_callbacks "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  test --offline --locked -j1 --test text_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(text_callbacks_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  test --offline --locked -j1 --test text_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(text_callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example text_callbacks)
 cui_rust_dialog_action_test(text_callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example text_callbacks)
 foreach(mode base-only text-callback-capacity text-callback-bad-owner)
  cui_rust_dialog_action_test(text_callbacks_${mode} "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}"
   "${_dialog_action_shared};LD_PRELOAD=$<TARGET_FILE:cui_initial_notification_provider>;CUI_VALUE_FIXTURE=${mode}"
   test --offline --locked -j1 --test text_callbacks provider_capability_and_capacity -- --exact)
 endforeach()
 cui_rust_dialog_action_test(selection_callbacks "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  test --offline --locked -j1 --test selection_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(selection_callbacks_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  test --offline --locked -j1 --test selection_callbacks -- --test-threads=1)
 cui_rust_dialog_action_test(selection_callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example selection_callbacks)
 cui_rust_dialog_action_test(selection_callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example selection_callbacks)
 foreach(mode base-only selection-callback-capacity selection-callback-bad-owner selection-callback-bad-slot)
  cui_rust_dialog_action_test(selection_callbacks_${mode} "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}"
   "${_dialog_action_shared};LD_PRELOAD=$<TARGET_FILE:cui_initial_notification_provider>;CUI_VALUE_FIXTURE=${mode}"
   test --offline --locked -j1 --test selection_callbacks provider_capability_and_capacity -- --exact)
 endforeach()
 if(CUI_PICKER_CALLBACKS_LEGACY_LIBRARY)
  set(_picker_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-picker-callbacks-legacy")
  file(MAKE_DIRECTORY "${_picker_legacy}")
  file(CREATE_LINK "${CUI_PICKER_CALLBACKS_LEGACY_LIBRARY}" "${_picker_legacy}/libcui_bridge.so" SYMBOLIC)
  set(_picker_legacy_env "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_picker_legacy};CUI_EXPECT_OLD_PICKER_CALLBACKS=1")
  cui_rust_dialog_action_test(picker_callbacks_legacy "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_picker_legacy_env}"
   test --offline --locked -j1 --test picker_callbacks older_provider_preserves_ordinary_picker_delivery -- --exact)
 endif()
 cui_rust_dialog_action_test(combobox_callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example combobox_callbacks)
 cui_rust_dialog_action_test(combobox_callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example combobox_callbacks)
 if(CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY)
  set(_combobox_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-combobox-callbacks-legacy")
  file(MAKE_DIRECTORY "${_combobox_legacy}")
  file(CREATE_LINK "${CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY}" "${_combobox_legacy}/libcui_bridge.so" SYMBOLIC)
  set(_combobox_legacy_env "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_combobox_legacy};CUI_EXPECT_OLD_COMBOBOX=1")
  cui_rust_dialog_action_test(combobox_callbacks_legacy "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_combobox_legacy_env}"
   test --offline --locked -j1 --test combobox_callbacks older_provider_preserves_ordinary_combobox_delivery -- --exact)
 endif()
 cui_rust_dialog_action_test(tree_callbacks_example "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_dialog_action_shared}"
  run --offline --locked -j1 --example tree_callbacks)
 cui_rust_dialog_action_test(tree_callbacks_example_static "${CUI_RUST_DIALOG_ACTION_STATIC_TARGET_DIR}" ""
  run --offline --locked -j1 --example tree_callbacks)
 if(CUI_TREE_CALLBACKS_LEGACY_LIBRARY)
  set(_tree_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-tree-callbacks-legacy")
  file(MAKE_DIRECTORY "${_tree_legacy}")
  file(CREATE_LINK "${CUI_TREE_CALLBACKS_LEGACY_LIBRARY}" "${_tree_legacy}/libcui_bridge.so" SYMBOLIC)
  set(_tree_legacy_env "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_tree_legacy};CUI_EXPECT_OLD_TREE_CALLBACKS=1")
  cui_rust_dialog_action_test(tree_callbacks_legacy "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_tree_legacy_env}"
   test --offline --locked -j1 --test tree_callbacks older_provider_preserves_ordinary_tree_delivery -- --exact)
 endif()
 if(CUI_COMMAND_CALLBACKS_LEGACY_LIBRARY)
  set(_command_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-command-callbacks-legacy")
  file(MAKE_DIRECTORY "${_command_legacy}")
  file(CREATE_LINK "${CUI_COMMAND_CALLBACKS_LEGACY_LIBRARY}" "${_command_legacy}/libcui_bridge.so" SYMBOLIC)
  set(_command_legacy_env "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_command_legacy};CUI_EXPECT_OLD_COMMAND_CALLBACKS=1")
  cui_rust_dialog_action_test(command_callbacks_legacy "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_command_legacy_env}"
   test --offline --locked -j1 --test command_callbacks older_provider_preserves_change_and_click -- --exact)
 endif()
 set(CUI_MENU_COMMAND_LEGACY_LIBRARY "" CACHE FILEPATH "Optional shared provider without typed Menu commands")
 if(CUI_MENU_COMMAND_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_MENU_COMMAND_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_MENU_COMMAND_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_MENU_COMMAND_LEGACY_LIBRARY must name an existing shared provider")
  endif()
  set(_menu_command_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-menu-command-legacy")
  file(MAKE_DIRECTORY "${_menu_command_legacy}")
  file(CREATE_LINK "${CUI_MENU_COMMAND_LEGACY_LIBRARY}" "${_menu_command_legacy}/libcui_bridge.so" SYMBOLIC)
  set(_menu_command_legacy_env "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_menu_command_legacy};CUI_EXPECT_OLD_MENU_COMMAND=1")
  cui_rust_dialog_action_test(menu_callbacks_legacy "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_menu_command_legacy_env}"
   test --offline --locked -j1 --test menu_callbacks older_provider_preserves_change_delivery -- --exact)
  cui_rust_dialog_action_test(menu_poll_legacy "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}" "${_menu_command_legacy_env}"
   test --offline --locked -j1 --test value_notifications_v1 real_menu_command_notification_v1 -- --exact)
 endif()
 set(CUI_RUST_DIALOG_ACTION_LEGACY_LIBRARY "" CACHE FILEPATH "Optional composed Dialog bridge without typed action notices")
 if(CUI_RUST_DIALOG_ACTION_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_RUST_DIALOG_ACTION_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_RUST_DIALOG_ACTION_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_RUST_DIALOG_ACTION_LEGACY_LIBRARY must name an existing shared provider")
  endif()
  set(_dialog_action_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-dialog-action-legacy")
  file(MAKE_DIRECTORY "${_dialog_action_legacy}")
  file(CREATE_LINK "${CUI_RUST_DIALOG_ACTION_LEGACY_LIBRARY}" "${_dialog_action_legacy}/libcui_bridge.so" SYMBOLIC)
  cui_rust_dialog_action_test(legacy "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}"
   "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_dialog_action_legacy};CUI_EXPECT_LEGACY_DIALOG_ACTIONS=1"
   test --offline --locked -j1 --test dialog_actions --test dialog_callbacks older_ -- --test-threads=1)
 endif()
 set(CUI_RUST_DIALOG_CLOSE_LEGACY_LIBRARY "" CACHE FILEPATH "Optional Dialog provider with named actions and no close causes")
 if(CUI_RUST_DIALOG_CLOSE_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_RUST_DIALOG_CLOSE_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_RUST_DIALOG_CLOSE_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_RUST_DIALOG_CLOSE_LEGACY_LIBRARY must name an existing shared provider")
  endif()
  set(_dialog_close_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-dialog-close-legacy")
  file(MAKE_DIRECTORY "${_dialog_close_legacy}")
  file(CREATE_LINK "${CUI_RUST_DIALOG_CLOSE_LEGACY_LIBRARY}" "${_dialog_close_legacy}/libcui_bridge.so" SYMBOLIC)
  cui_rust_dialog_action_test(close_legacy "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}"
   "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_dialog_close_legacy};CUI_EXPECT_LEGACY_DIALOG_CLOSE=1"
   test --offline --locked -j1 --test dialog_close --test dialog_callbacks older_ -- --test-threads=1)
 endif()
 add_library(cui_rust_dialog_action_fixture SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/dialog_action_notifications_fixture.c)
 target_include_directories(cui_rust_dialog_action_fixture PRIVATE ${CUI_BRIDGE_ROOT}/include)
 cui_warnings(cui_rust_dialog_action_fixture)
 foreach(mode valid index-only source-only bad-role bad-source extra-flags unflagged-index
              same-owner zero-generation bad-origin legacy-value unrequested)
  cui_rust_dialog_action_test(protocol_${mode} "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}"
   "${_dialog_action_shared};LD_PRELOAD=$<TARGET_FILE:cui_rust_dialog_action_fixture>;CUI_DIALOG_ACTION_FIXTURE=${mode}"
   test --offline --locked -j1 --test dialog_actions dialog_action_protocol -- --exact)
 endforeach()
 add_library(cui_rust_dialog_close_fixture SHARED ${CUI_BRIDGE_ROOT}/bindings/tests/dialog_close_notifications_fixture.c)
 target_include_directories(cui_rust_dialog_close_fixture PRIVATE ${CUI_BRIDGE_ROOT}/include)
 cui_warnings(cui_rust_dialog_close_fixture)
 foreach(mode valid index-only source-only close-only request bad-cause wide-cause bad-source wide-source
              extra-flags wide-flags unflagged-index bad-request zero-generation bad-origin legacy-value unrequested)
  cui_rust_dialog_action_test(close_protocol_${mode} "${CUI_RUST_DIALOG_ACTION_TARGET_DIR}"
   "${_dialog_action_shared};LD_PRELOAD=$<TARGET_FILE:cui_rust_dialog_close_fixture>;CUI_DIALOG_CLOSE_FIXTURE=${mode}"
   test --offline --locked -j1 --test dialog_close dialog_close_protocol -- --exact)
 endforeach()
endif()

option(CUI_RUST_NOTIFICATION_TESTS "Check retained Notification composition with Rust on Linux" OFF)
if(CUI_RUST_NOTIFICATION_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Rust Notification provider tests currently support Linux only")
 endif()
 find_program(CUI_RUST_NOTIFICATION_CARGO cargo REQUIRED)
 set(CUI_RUST_NOTIFICATION_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/rust-notification-shared" CACHE PATH "Cargo targets for shared Notification tests")
 set(CUI_RUST_NOTIFICATION_STATIC_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/rust-notification-static" CACHE PATH "Cargo targets for bundled Notification tests")
 function(cui_rust_notification_test suffix target expect_slots expect_expanded_slots env)
  add_test(NAME bridge_rust_notification_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   --unset=CUI_BRIDGE_LIB_DIR --unset=LD_LIBRARY_PATH CARGO_TARGET_DIR=${target}
   RUSTFLAGS=-Dwarnings CUI_EXPECT_NOTIFICATION_SLOTS=${expect_slots}
   CUI_EXPECT_EXPANDED_NOTIFICATION_SLOTS=${expect_expanded_slots}
   CUI_EXPECT_NOTIFICATION_CARD_STYLE=${expect_slots} CUI_EXPECT_NOTIFICATION_CLOSE_STYLE=${expect_slots}
   CUI_EXPECT_NOTIFICATION_ACTION=1
   ${env} ${CUI_RUST_NOTIFICATION_CARGO} ${ARGN})
  set_tests_properties(bridge_rust_notification_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/rust" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 set(_notification_shared
  "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=$<TARGET_FILE_DIR:cui_bridge>")
 cui_rust_notification_test(dynamic "${CUI_RUST_NOTIFICATION_TARGET_DIR}" 1 1 "${_notification_shared}"
  test --offline --locked -j1 --test notification_slots --test notification_action --test notification_auto_hide -- --test-threads=1)
 cui_rust_notification_test(static "${CUI_RUST_NOTIFICATION_STATIC_TARGET_DIR}" 1 1 ""
  test --offline --locked -j1 --test notification_slots --test notification_action --test notification_auto_hide -- --test-threads=1)
 cui_rust_notification_test(example "${CUI_RUST_NOTIFICATION_TARGET_DIR}" 1 1 "${_notification_shared}"
  run --offline --locked -j1 --example notification_composition)
 cui_rust_notification_test(example_static "${CUI_RUST_NOTIFICATION_STATIC_TARGET_DIR}" 1 1 ""
  run --offline --locked -j1 --example notification_composition)
 set(CUI_RUST_NOTIFICATION_SLOT_LEGACY_LIBRARY "" CACHE FILEPATH "Existing Rust bridge with a single Notification action and without named slots")
 if(CUI_RUST_NOTIFICATION_SLOT_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_RUST_NOTIFICATION_SLOT_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_RUST_NOTIFICATION_SLOT_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_RUST_NOTIFICATION_SLOT_LEGACY_LIBRARY must name an existing shared provider")
  endif()
  set(_notification_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-notification-legacy")
  file(MAKE_DIRECTORY "${_notification_legacy}")
  file(CREATE_LINK "${CUI_RUST_NOTIFICATION_SLOT_LEGACY_LIBRARY}" "${_notification_legacy}/libcui_bridge.so" SYMBOLIC)
  cui_rust_notification_test(legacy "${CUI_RUST_NOTIFICATION_TARGET_DIR}" 0 0
   "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_notification_legacy}"
   test --offline --locked -j1 --test notification_slots -- --test-threads=1)
 endif()
 set(CUI_RUST_NOTIFICATION_ORIGINAL_SLOT_LIBRARY "" CACHE FILEPATH "Existing Rust bridge with named Notification slots and no slot-kind query")
 if(CUI_RUST_NOTIFICATION_ORIGINAL_SLOT_LIBRARY)
  if(NOT EXISTS "${CUI_RUST_NOTIFICATION_ORIGINAL_SLOT_LIBRARY}" OR IS_DIRECTORY "${CUI_RUST_NOTIFICATION_ORIGINAL_SLOT_LIBRARY}")
   message(FATAL_ERROR "CUI_RUST_NOTIFICATION_ORIGINAL_SLOT_LIBRARY must name an existing shared provider")
  endif()
  set(_notification_original "${CMAKE_CURRENT_BINARY_DIR}/rust-notification-original")
  file(MAKE_DIRECTORY "${_notification_original}")
  file(CREATE_LINK "${CUI_RUST_NOTIFICATION_ORIGINAL_SLOT_LIBRARY}" "${_notification_original}/libcui_bridge.so" SYMBOLIC)
  set(_notification_original_env
   "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_notification_original}")
  cui_rust_notification_test(original "${CUI_RUST_NOTIFICATION_TARGET_DIR}" 1 0 "${_notification_original_env}"
   test --offline --locked -j1 --test notification_slots -- --test-threads=1)
  cui_rust_notification_test(example_original "${CUI_RUST_NOTIFICATION_TARGET_DIR}" 1 0 "${_notification_original_env}"
   run --offline --locked -j1 --example notification_composition)
 endif()
endif()
option(CUI_RUST_RADIO_MOTION_TESTS "Check retained Radio presentation with Rust on Linux" OFF)
if(CUI_RUST_RADIO_MOTION_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Rust Radio motion provider tests currently support Linux only")
 endif()
 find_program(CUI_RUST_RADIO_MOTION_CARGO cargo REQUIRED)
 set(CUI_RUST_RADIO_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/rust-radio-shared" CACHE PATH "Cargo targets for shared Radio motion tests")
 set(CUI_RUST_RADIO_STATIC_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/rust-radio-static" CACHE PATH "Cargo targets for bundled Radio motion tests")
 function(cui_rust_radio_motion_test suffix target env supported)
  add_test(NAME bridge_rust_radio_motion_${suffix} COMMAND ${CMAKE_COMMAND} -E env
   --unset=CUI_BRIDGE_LIB_DIR --unset=LD_LIBRARY_PATH
   CARGO_TARGET_DIR=${target} RUSTFLAGS=-Dwarnings SDL_RENDER_DRIVER=software
   CUI_TEST_RADIO_MOTION=${supported} CUI_TEST_RADIO_PAINT=${supported} ${env}
   ${CUI_RUST_RADIO_MOTION_CARGO} ${ARGN})
  set_tests_properties(bridge_rust_radio_motion_${suffix} PROPERTIES
   WORKING_DIRECTORY "${CUI_BRIDGE_ROOT}/bindings/rust" RUN_SERIAL TRUE TIMEOUT 600)
 endfunction()
 set(_radio_shared
  "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=$<TARGET_FILE_DIR:cui_bridge>")
 # The layout engine uses a process-wide current context.
 cui_rust_radio_motion_test(dynamic "${CUI_RUST_RADIO_TARGET_DIR}" "${_radio_shared}" 1
  test --offline --locked -j1 --test radio_motion --test radio_paint -- --test-threads=1)
 cui_rust_radio_motion_test(static "${CUI_RUST_RADIO_STATIC_TARGET_DIR}" "" 1
  test --offline --locked -j1 --test radio_motion --test radio_paint -- --test-threads=1)
 cui_rust_radio_motion_test(example "${CUI_RUST_RADIO_STATIC_TARGET_DIR}" "" 1
  run --offline --locked -j1 --example radio_delivery)
 set(CUI_RUST_RADIO_LEGACY_LIBRARY "" CACHE FILEPATH "Optional bridge without retained Radio motion")
 if(CUI_RUST_RADIO_LEGACY_LIBRARY)
  if(NOT EXISTS "${CUI_RUST_RADIO_LEGACY_LIBRARY}" OR IS_DIRECTORY "${CUI_RUST_RADIO_LEGACY_LIBRARY}")
   message(FATAL_ERROR "CUI_RUST_RADIO_LEGACY_LIBRARY must name an existing provider")
  endif()
  set(_radio_legacy "${CMAKE_CURRENT_BINARY_DIR}/rust-radio-legacy")
  file(MAKE_DIRECTORY "${_radio_legacy}")
  file(CREATE_LINK "${CUI_RUST_RADIO_LEGACY_LIBRARY}" "${_radio_legacy}/libcui_bridge.so" SYMBOLIC)
  cui_rust_radio_motion_test(legacy "${CUI_RUST_RADIO_TARGET_DIR}"
   "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_radio_legacy}" 0
   test --offline --locked -j1 --test radio_motion --test radio_paint -- --test-threads=1)
  cui_rust_radio_motion_test(legacy_example "${CUI_RUST_RADIO_TARGET_DIR}"
   "CUI_BRIDGE_LIB_DIR=$<TARGET_FILE_DIR:cui_bridge>;LD_LIBRARY_PATH=${_radio_legacy}" 0
   run --offline --locked -j1 --example radio_delivery)
 endif()
 if(CUI_BRIDGE_NATIVE_TESTS)
  cui_rust_radio_motion_test(native "${CUI_RUST_RADIO_TARGET_DIR}" "${_radio_shared}" 1
   run --offline --locked -j1 --example radio_delivery -- --font ${CUI_TEST_FONT} --smoke)
 endif()
endif()

add_test(NAME bridge_python_slider_model COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_slider_model.py)
foreach(mode accept reject_vertical single)
 if(mode STREQUAL "reject_vertical")
  set(slider_example_args --reject --vertical)
 elseif(mode STREQUAL "single")
  set(slider_example_args --single)
 else()
  set(slider_example_args)
 endif()
 add_test(NAME bridge_python_slider_example_${mode} COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/slider_model.py ${slider_example_args})
endforeach()

# ASan instrumentation has a separate stack budget; native Windows defaults to 1 MB.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CUI_SANITIZE)
 add_test(NAME bridge_small_stack COMMAND ${Python3_EXECUTABLE}
  ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_small_stack.py
  $<TARGET_FILE:test_bridge_core> $<TARGET_FILE:test_bridge_components>)
endif()
add_test(NAME bridge_python_extended COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_extended_components.py)
add_test(NAME bridge_python_models COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_model_components.py)
add_test(NAME bridge_python_popover_options COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_popover_options.py)
add_test(NAME bridge_python_popover_account_menu COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/account_menu.py)
add_test(NAME bridge_python_carousel_slots COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_carousel_slots.py)
add_test(NAME bridge_python_kbd_stroke COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge> CUI_EXPECT_KBD_STROKE=1 CUI_EXPECT_KBD_STYLE=1
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_kbd_stroke.py)
add_test(NAME bridge_python_keyed_data_table_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_live.py)
set(CUI_PYTHON_DATA_TABLE_LEGACY_LIBRARY "" CACHE FILEPATH "Optional published pre-keyed DataTable Python bridge")
add_test(NAME bridge_python_data_table_paging COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_DATA_TABLE_LEGACY_LIBRARY=${CUI_PYTHON_DATA_TABLE_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_data_table_paging.py)
add_test(NAME bridge_python_data_table_interactions COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_data_table_interactions.py)
add_test(NAME bridge_python_data_table_selection_set COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_data_table_selection_set.py)
add_test(NAME bridge_python_data_table_interactions_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_interactions.py)
add_test(NAME bridge_python_data_table_content_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_interactions.py --content)
add_test(NAME bridge_python_data_table_selection_set_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_interactions.py --multi)
add_test(NAME bridge_python_data_table_paging_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_paging.py)
add_test(NAME bridge_python_data_table_capacity_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/data_table_paging.py --larger)
add_test(NAME bridge_python_run COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_run.py)
add_test(NAME bridge_python_workspace COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/workspace.py --headless)

if(TARGET cui_sdl3 AND CUI_BRIDGE_NATIVE_TESTS AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
 # Exercise the current bridge dependencies with the older ABI1 export set.
 set(visibility_exports ${CUI_BRIDGE_ROOT}/bindings/tests/window_visibility_legacy.map)
 cui_add_bridge(cui_bridge_visibility_legacy EXCLUDE_FROM_ALL)
 target_link_options(cui_bridge_visibility_legacy PRIVATE
  "LINKER:-z,defs" "LINKER:--version-script=${visibility_exports}")
 set_target_properties(cui_bridge_visibility_legacy PROPERTIES
  LINK_DEPENDS "${visibility_exports}" OUTPUT_NAME visibility-legacy PREFIX "")
 if(CUI_TEST_FONT)
  add_test(NAME bridge_components_clipboard_sdl COMMAND ${CMAKE_COMMAND} -E env
   CUI_BRIDGE_NATIVE_FONT=${CUI_TEST_FONT} SDL_RENDER_DRIVER=software
   $<TARGET_FILE:test_bridge_components>)
 endif()
 add_executable(test_bridge_notification_idle_sdl
  ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_notification_idle_sdl.c)
 target_link_libraries(test_bridge_notification_idle_sdl PRIVATE cui_bridge cui_sdl3_dependency)
 cui_warnings(test_bridge_notification_idle_sdl)
 add_test(NAME bridge_notification_idle_sdl COMMAND ${CMAKE_COMMAND} -E env
  CUI_TEST_FONT=${CUI_TEST_FONT} SDL_RENDER_DRIVER=software
  $<TARGET_FILE:test_bridge_notification_idle_sdl>)
 set_tests_properties(bridge_notification_idle_sdl PROPERTIES TIMEOUT 15)
 add_executable(test_bridge_popover_secondary_sdl
  ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_popover_secondary_sdl.c)
 target_link_libraries(test_bridge_popover_secondary_sdl PRIVATE cui_bridge cui_sdl3_dependency)
 cui_warnings(test_bridge_popover_secondary_sdl)
 add_test(NAME bridge_popover_secondary_sdl COMMAND ${CMAKE_COMMAND} -E env
  CUI_TEST_FONT=${CUI_TEST_FONT} SDL_RENDER_DRIVER=software
  $<TARGET_FILE:test_bridge_popover_secondary_sdl>)
 set_tests_properties(bridge_popover_secondary_sdl PROPERTIES TIMEOUT 15)
endif()
if(TARGET cui_sdl3)
 add_executable(test_bridge_components_sdl ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_components_sdl.c)
 target_link_libraries(test_bridge_components_sdl PRIVATE cui_bridge)
 cui_warnings(test_bridge_components_sdl)
 if(CUI_BRIDGE_NATIVE_TESTS)
  add_test(NAME bridge_components_sdl COMMAND test_bridge_components_sdl)
  set_tests_properties(bridge_components_sdl PROPERTIES SKIP_RETURN_CODE 77)
 endif()
endif()
if(CUI_BRIDGE_NATIVE_TESTS)
 add_test(NAME bridge_python_image_native COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
  CUI_TEST_FONT=${CUI_TEST_FONT}
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_image_native_virtual.py)
endif()

if(CUI_BRIDGE_NATIVE_TESTS)
 add_test(NAME bridge_python_clipboard_native COMMAND ${CMAKE_COMMAND} -E env
  PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
  CUI_TEST_FONT=${CUI_TEST_FONT}
  ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_clipboard_native_virtual.py)
endif()

add_test(NAME bridge_python_sidebar_workspace COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/sidebar_workspace.py --headless)

add_test(NAME bridge_python_notifications_v1 COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_notifications_v1.py)
add_test(NAME bridge_python_boolean_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_boolean_callbacks.py)
add_test(NAME bridge_python_boolean_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/boolean_callbacks.py)

add_test(NAME bridge_python_scalar_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_scalar_callbacks.py)
add_test(NAME bridge_python_scalar_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/scalar_callbacks.py)

add_test(NAME bridge_python_text_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_text_callbacks.py)
add_test(NAME bridge_python_text_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/text_callbacks.py)

add_test(NAME bridge_python_selection_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_selection_callbacks.py)
add_test(NAME bridge_python_selection_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/selection_callbacks.py)

set(CUI_PY_MENU_COMMAND_LEGACY_LIBRARY "" CACHE FILEPATH "Optional retained Menu bridge without typed command notices")
add_test(NAME bridge_python_value_notifications COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_MENU_COMMAND_OLD_LIBRARY=${CUI_PY_MENU_COMMAND_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_value_notifications_v1.py)
add_test(NAME bridge_python_menu_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_MENU_COMMAND_OLD_LIBRARY=${CUI_PY_MENU_COMMAND_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_menu_callbacks.py)
add_test(NAME bridge_python_menu_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/menu_callbacks.py)
set(CUI_PY_COMMAND_CALLBACKS_LEGACY_LIBRARY "" CACHE FILEPATH "Optional retained Command bridge without the typed Command category")
add_test(NAME bridge_python_command_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_COMMAND_CALLBACKS_OLD_LIBRARY=${CUI_PY_COMMAND_CALLBACKS_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_command_callbacks.py)
add_test(NAME bridge_python_command_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/command_callbacks.py)
add_test(NAME bridge_python_picker_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_PICKER_OLD_LIBRARY=${CUI_PICKER_CALLBACKS_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_picker_callbacks.py)
add_test(NAME bridge_python_picker_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/picker_callbacks.py)
add_test(NAME bridge_python_combobox_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_COMBOBOX_OLD_LIBRARY=${CUI_COMBOBOX_CALLBACKS_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_combobox_callbacks.py)
add_test(NAME bridge_python_combobox_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/combobox_callbacks.py)
add_test(NAME bridge_python_tree_callbacks COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_tree_callbacks.py)
add_test(NAME bridge_python_tree_callbacks_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/examples/tree_callbacks.py)
add_test(NAME bridge_python_input_submit COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_input_submit.py)
add_test(NAME bridge_python_responsive_notifications COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_EXPECT_RESPONSIVE_NOTIFICATIONS=1
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_responsive_notifications.py)
add_test(NAME bridge_python_notification_auto_hide COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_EXPECT_NOTIFICATION_AUTO_HIDE=1
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_notification_auto_hide.py)
add_test(NAME bridge_python_notification_action COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_EXPECT_NOTIFICATION_ACTION=1
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_notification_action.py)
set(CUI_PY_NOTIFICATION_SLOT_LEGACY_LIBRARY "" CACHE FILEPATH "Optional bridge with a single Notification action and without named slots")
add_test(NAME bridge_python_notification_composition COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_PY_NOTIFICATION_SLOT_LEGACY_LIBRARY=${CUI_PY_NOTIFICATION_SLOT_LEGACY_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_notification_composition.py)
add_test(NAME bridge_python_notification_composition_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/notification_composition.py)
add_test(NAME bridge_python_notification_workspace COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/notification_workspace.py)
add_test(NAME bridge_python_notification_workspace_auto_hide COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/notification_workspace.py --auto-hide)

add_executable(test_bridge_window_visibility ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_window_visibility.c)
target_link_libraries(test_bridge_window_visibility PRIVATE cui_bridge)
cui_warnings(test_bridge_window_visibility)
add_test(NAME bridge_window_visibility COMMAND test_bridge_window_visibility)
add_executable(test_bridge_system_theme ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_system_theme.c)
target_link_libraries(test_bridge_system_theme PRIVATE cui)
cui_warnings(test_bridge_system_theme)
add_test(NAME bridge_system_theme COMMAND test_bridge_system_theme)
if(TARGET cui_sdl3 AND CUI_BUILD_LINUX_PREFERENCES)
 add_executable(bridge_system_preferences_example
  ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/system_preferences.c)
 target_link_libraries(bridge_system_preferences_example PRIVATE cui_bridge)
 cui_warnings(bridge_system_preferences_example)
 if(CUI_DBUS_RUN_SESSION)
  add_test(NAME bridge_system_preferences_example COMMAND "${CUI_DBUS_RUN_SESSION}" --
   $<TARGET_FILE:bridge_system_preferences_example>
   "${CUI_BRIDGE_ROOT}/third_party/inter/Inter-Regular.otf" --smoke)
  set_tests_properties(bridge_system_preferences_example PROPERTIES TIMEOUT 15
   ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software")
 endif()
endif()
if(TARGET cui_sdl3)
 add_executable(test_bridge_window_visibility_sdl ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_window_visibility_sdl.c)
 target_link_libraries(test_bridge_window_visibility_sdl PRIVATE cui_bridge cui_sdl3_dependency)
 cui_warnings(test_bridge_window_visibility_sdl)
 if(CUI_BRIDGE_NATIVE_TESTS)
  add_executable(test_bridge_system_theme_sdl
   ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_system_theme_sdl.c)
  target_link_libraries(test_bridge_system_theme_sdl PRIVATE cui_bridge cui_sdl3_dependency)
  if(NOT CUI_BUILD_LINUX_PREFERENCES)
   target_compile_definitions(test_bridge_system_theme_sdl PRIVATE CUI_TEST_NO_LINUX_PREFERENCES)
  endif()
  cui_warnings(test_bridge_system_theme_sdl)
  add_test(NAME bridge_system_theme_sdl COMMAND ${CMAKE_COMMAND} -E env
   CUI_TEST_FONT=${CUI_TEST_FONT} $<TARGET_FILE:test_bridge_system_theme_sdl>)
  set_tests_properties(bridge_system_theme_sdl PROPERTIES TIMEOUT 15)
  add_executable(test_bridge_window_close_guard_sdl
   ${CUI_BRIDGE_ROOT}/bindings/bridge/tests/test_bridge_window_close_guard_sdl.c)
  target_link_libraries(test_bridge_window_close_guard_sdl PRIVATE cui_bridge cui_sdl3_dependency)
  cui_warnings(test_bridge_window_close_guard_sdl)
  foreach(mode IN ITEMS manual callback)
   add_test(NAME bridge_window_close_guard_${mode} COMMAND ${CMAKE_COMMAND} -E env
    CUI_TEST_FONT=${CUI_TEST_FONT} $<TARGET_FILE:test_bridge_window_close_guard_sdl> ${mode})
   set_tests_properties(bridge_window_close_guard_${mode} PROPERTIES TIMEOUT 15)
  endforeach()
  add_test(NAME bridge_window_visibility_sdl COMMAND ${CMAKE_COMMAND} -E env CUI_TEST_FONT=${CUI_TEST_FONT} $<TARGET_FILE:test_bridge_window_visibility_sdl>)
  add_test(NAME bridge_python_window_visibility COMMAND ${CMAKE_COMMAND} -E env
   PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
   CUI_TEST_FONT=${CUI_TEST_FONT} ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_window_visibility_native_virtual.py)
 endif()
endif()

add_test(NAME bridge_python_shadows COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_shadows.py)

add_test(NAME bridge_python_part_shadows COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_part_shadows.py)

# Optional actual-old-module proof. No historical binary is downloaded or vendored.
set(CUI_GO_SLIDER_OLD_LIBRARY "" CACHE FILEPATH "Actual pre-typed-Slider library for optional Go protocol checks")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CUI_GO_SLIDER_OLD_LIBRARY)
 if(NOT EXISTS "${CUI_GO_SLIDER_OLD_LIBRARY}")
  message(FATAL_ERROR "CUI_GO_SLIDER_OLD_LIBRARY must name an existing actual older bridge")
 endif()
 find_program(CUI_GO_SLIDER_EXECUTABLE go REQUIRED)
 add_test(NAME bridge_go_slider_protocol COMMAND ${Python3_EXECUTABLE}
  ${CUI_BRIDGE_ROOT}/bindings/go/tests/test_slider_protocol.py
  --build-dir ${CMAKE_BINARY_DIR} --library $<TARGET_FILE:cui_bridge>
  --old-library ${CUI_GO_SLIDER_OLD_LIBRARY}
  --go ${CUI_GO_SLIDER_EXECUTABLE} --cc ${CMAKE_C_COMPILER})
endif()

# Optional actual-old-module Rust protocol proof; uses existing tools offline.
set(CUI_RUST_SLIDER_OLD_LIBRARY "" CACHE FILEPATH "Actual pre-typed-Slider library for optional Rust protocol checks")
set(CUI_RUST_SLIDER_TARGET_DIR "${CMAKE_BINARY_DIR}/rust-slider-target" CACHE PATH "Reused Cargo target directory for optional Rust protocol checks")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CUI_RUST_SLIDER_OLD_LIBRARY)
 if(NOT EXISTS "${CUI_RUST_SLIDER_OLD_LIBRARY}")
  message(FATAL_ERROR "CUI_RUST_SLIDER_OLD_LIBRARY must name an existing actual older bridge")
 endif()
 find_program(CUI_RUST_SLIDER_CARGO cargo REQUIRED)
 file(MAKE_DIRECTORY "${CUI_RUST_SLIDER_TARGET_DIR}")
 add_test(NAME bridge_rust_slider_protocol COMMAND ${Python3_EXECUTABLE}
  ${CUI_BRIDGE_ROOT}/bindings/rust/tests/test_slider_protocol.py
  --build-dir ${CMAKE_BINARY_DIR} --target-dir ${CUI_RUST_SLIDER_TARGET_DIR}
  --old-library ${CUI_RUST_SLIDER_OLD_LIBRARY}
  --cargo ${CUI_RUST_SLIDER_CARGO} --cc ${CMAKE_C_COMPILER})
endif()

# Additive localized kind55 route; tests use a simulated host, never a desktop window.
add_executable(test_bridge_time_field ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_time_field.c)
target_include_directories(test_bridge_time_field PRIVATE ${CUI_BRIDGE_ROOT}/include)
target_link_libraries(test_bridge_time_field PRIVATE cui)
cui_warnings(test_bridge_time_field)
add_test(NAME bridge_time_field COMMAND test_bridge_time_field)
add_executable(test_bridge_time_field_unsupported ${CUI_BRIDGE_ROOT}/tests/unit/test_bridge_time_field_unsupported.c)
target_include_directories(test_bridge_time_field_unsupported PRIVATE ${CUI_BRIDGE_ROOT}/include)
target_link_libraries(test_bridge_time_field_unsupported PRIVATE cui)
cui_warnings(test_bridge_time_field_unsupported)
add_test(NAME bridge_time_field_unsupported COMMAND test_bridge_time_field_unsupported)
add_executable(test_bridge_time_field_abi ${CUI_BRIDGE_ROOT}/tests/fixtures/time_field_bridge/abi.c)
target_include_directories(test_bridge_time_field_abi PRIVATE ${CUI_BRIDGE_ROOT}/include)
cui_warnings(test_bridge_time_field_abi)
add_test(NAME bridge_time_field_abi COMMAND test_bridge_time_field_abi)
add_test(NAME bridge_time_field_thread COMMAND ${Python3_EXECUTABLE}
 ${CUI_BRIDGE_ROOT}/tests/fixtures/time_field_bridge/thread.py $<TARGET_FILE:cui_bridge>)
add_executable(test_bridge_time_field_legacy ${CUI_BRIDGE_ROOT}/tests/fixtures/time_field_bridge/legacy.c)
target_link_libraries(test_bridge_time_field_legacy PRIVATE cui_bridge)
cui_warnings(test_bridge_time_field_legacy)
add_test(NAME bridge_time_field_legacy COMMAND test_bridge_time_field_legacy)
add_executable(bridge_time_field_example ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/time_field_localized.c)
target_link_libraries(bridge_time_field_example PRIVATE cui_bridge)
cui_warnings(bridge_time_field_example)
add_test(NAME bridge_time_field_example COMMAND bridge_time_field_example)
add_test(NAME bridge_time_field_source_closure COMMAND ${Python3_EXECUTABLE}
 ${CUI_BRIDGE_ROOT}/tests/fixtures/time_field_bridge/closure.py)
get_property(_cui_bridge_languages GLOBAL PROPERTY ENABLED_LANGUAGES)
if("CXX" IN_LIST _cui_bridge_languages)
 foreach(order bridge_first widget_first)
  add_executable(test_bridge_time_field_header_${order} ${CUI_BRIDGE_ROOT}/tests/fixtures/time_field_bridge/header.cpp)
  target_include_directories(test_bridge_time_field_header_${order} PRIVATE ${CUI_BRIDGE_ROOT}/include)
  set_property(TARGET test_bridge_time_field_header_${order} PROPERTY CXX_STANDARD 11)
  if(order STREQUAL "widget_first")
   target_compile_definitions(test_bridge_time_field_header_${order} PRIVATE CUI_TIME_BRIDGE_WIDGET_FIRST=1)
  endif()
  cui_warnings(test_bridge_time_field_header_${order})
  add_test(NAME bridge_time_field_header_${order} COMMAND test_bridge_time_field_header_${order})
 endforeach()
endif()
# Matching Linux static source closure, distinct from installed Go/Rust API proof.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
 add_executable(bridge_time_field_example_static
  ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/time_field_localized.c
  ${CUI_BRIDGE_ROOT}/src/bridge/cui_bridge.c)
 target_include_directories(bridge_time_field_example_static PRIVATE ${CUI_BRIDGE_ROOT}/include)
 target_compile_definitions(bridge_time_field_example_static PRIVATE CUI_BRIDGE_BUILD=1)
 target_link_libraries(bridge_time_field_example_static PRIVATE cui)
 cui_warnings(bridge_time_field_example_static)
 add_test(NAME bridge_time_field_example_static COMMAND bridge_time_field_example_static)
endif()
# Optional independent pre-feature trace: build from the bounded freezer first.
set(CUI_TIME_FIELD_FROZEN_LEGACY_EXECUTABLE "" CACHE FILEPATH "Pre-localized bridge legacy trace executable")
set(CUI_TIME_FIELD_FROZEN_LEGACY_LIBRARY_DIR "" CACHE PATH "Directory of matching old libcui_bridge.so")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CUI_TIME_FIELD_FROZEN_LEGACY_EXECUTABLE)
 if(NOT EXISTS "${CUI_TIME_FIELD_FROZEN_LEGACY_EXECUTABLE}" OR NOT EXISTS "${CUI_TIME_FIELD_FROZEN_LEGACY_LIBRARY_DIR}/libcui_bridge.so")
  message(FATAL_ERROR "Frozen TimeField trace needs existing old executable and matching library directory")
 endif()
 add_test(NAME bridge_time_field_frozen_wrapped COMMAND ${Python3_EXECUTABLE}
  ${CUI_BRIDGE_ROOT}/tests/fixtures/time_field_bridge/legacy_compare.py
  --old-executable ${CUI_TIME_FIELD_FROZEN_LEGACY_EXECUTABLE}
  --new-executable $<TARGET_FILE:test_bridge_time_field_legacy>
  --old-library-dir ${CUI_TIME_FIELD_FROZEN_LEGACY_LIBRARY_DIR}
  --new-library-dir $<TARGET_FILE_DIR:cui_bridge>)
endif()

# Localized TimeField remains an independent optional symbol group.
set(CUI_PYTHON_TIME_FIELD_OLD_LIBRARY "" CACHE FILEPATH "Optional pre-localized bridge for Python compatibility proof")
set(CUI_PYTHON_TIME_FIELD_PARTIAL_LIBRARY "" CACHE FILEPATH "Optional partial-symbol bridge for Python compatibility proof")
add_test(NAME bridge_python_time_field COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 CUI_TIME_FIELD_OLD_LIBRARY=${CUI_PYTHON_TIME_FIELD_OLD_LIBRARY}
 CUI_TIME_FIELD_PARTIAL_LIBRARY=${CUI_PYTHON_TIME_FIELD_PARTIAL_LIBRARY}
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/python/test_time_field.py)
add_test(NAME bridge_python_time_field_example COMMAND ${CMAKE_COMMAND} -E env
 PYTHONPATH=${CUI_BRIDGE_ROOT}/bindings/python CUI_BRIDGE_LIBRARY=$<TARGET_FILE:cui_bridge>
 ${Python3_EXECUTABLE} ${CUI_BRIDGE_ROOT}/bindings/bridge/examples/time_field_localized.py)

# Opt-in localized facade acceptance: supplied historical/partial providers only.
# Builds language consumers offline, never another C engine or a desktop window.
option(CUI_TIME_FIELD_BINDING_TESTS "Validate Go/Rust localized TimeField against existing providers" OFF)
set(CUI_TIME_FIELD_OLD_LIBRARY "" CACHE FILEPATH "Actual pre-localized-TimeField bridge")
set(CUI_TIME_FIELD_PARTIAL_LIBRARY "" CACHE FILEPATH "Actual bridge with incomplete localized optional group")
set(CUI_TIME_FIELD_RUST_TARGET_DIR "${CMAKE_BINARY_DIR}/rust-time-field-target" CACHE PATH "Reusable Cargo target directory")
if(CUI_TIME_FIELD_BINDING_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Localized facade provider acceptance currently supports Linux only")
 endif()
 foreach(provider CUI_TIME_FIELD_OLD_LIBRARY CUI_TIME_FIELD_PARTIAL_LIBRARY)
  if(NOT EXISTS "${${provider}}" OR IS_DIRECTORY "${${provider}}")
   message(FATAL_ERROR "${provider} must name an existing provider; no download is performed")
  endif()
 endforeach()
 find_program(CUI_TIME_FIELD_GO go REQUIRED)
 find_program(CUI_TIME_FIELD_CARGO cargo REQUIRED)
 foreach(language go rust)
  add_test(NAME bridge_${language}_time_localized COMMAND ${Python3_EXECUTABLE}
   ${CUI_BRIDGE_ROOT}/bindings/go/tests/test_time_localized.py
   --language ${language} --build-dir ${CMAKE_BINARY_DIR}
   --library $<TARGET_FILE:cui_bridge>
   --old-library ${CUI_TIME_FIELD_OLD_LIBRARY}
   --partial-library ${CUI_TIME_FIELD_PARTIAL_LIBRARY}
   --target-dir ${CUI_TIME_FIELD_RUST_TARGET_DIR}
   --go ${CUI_TIME_FIELD_GO} --cargo ${CUI_TIME_FIELD_CARGO})
  set_tests_properties(bridge_${language}_time_localized PROPERTIES RUN_SERIAL TRUE TIMEOUT 300)
 endforeach()
endif()
add_test(NAME bridge_time_localized_runner_offline COMMAND ${Python3_EXECUTABLE}
 ${CUI_BRIDGE_ROOT}/bindings/go/tests/test_time_localized_runner.py)

option(CUI_TIME_FIELD_STATIC_BINDING_TESTS "Validate Go/Rust localized TimeField bundled source consumers" OFF)
set(CUI_TIME_FIELD_STATIC_RUST_TARGET_DIR "${CMAKE_BINARY_DIR}/rust-time-field-static-target" CACHE PATH "Reusable Cargo cache for bundled static localized consumers")
if(CUI_TIME_FIELD_STATIC_BINDING_TESTS)
 if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "Static localized facade acceptance currently supports Linux only")
 endif()
 find_program(CUI_TIME_FIELD_GO go REQUIRED)
 find_program(CUI_TIME_FIELD_CARGO cargo REQUIRED)
 find_program(CUI_TIME_FIELD_READELF readelf REQUIRED)
 file(MAKE_DIRECTORY "${CUI_TIME_FIELD_STATIC_RUST_TARGET_DIR}")
 foreach(language go rust)
  add_test(NAME bridge_${language}_time_localized_static COMMAND ${Python3_EXECUTABLE}
   ${CUI_BRIDGE_ROOT}/bindings/go/tests/test_time_localized.py
   --language ${language} --linkage static --build-dir ${CMAKE_BINARY_DIR}
   --target-dir ${CUI_TIME_FIELD_STATIC_RUST_TARGET_DIR}
   --go ${CUI_TIME_FIELD_GO} --cargo ${CUI_TIME_FIELD_CARGO}
   --readelf ${CUI_TIME_FIELD_READELF})
  set_tests_properties(bridge_${language}_time_localized_static PROPERTIES RUN_SERIAL TRUE TIMEOUT 600)
 endforeach()
endif()
