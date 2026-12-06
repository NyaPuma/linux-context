add_executable(tst_workspace_repository
    tst_workspace_repository.cpp
    ../src/infrastructure/workspace_repository.cpp
    ../src/infrastructure/workspace_repository.h
    ../src/infrastructure/database.h
    ../src/infrastructure/database.cpp
    ../src/domain/workspace.h
)

target_include_directories(tst_workspace_repository
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_workspace_repository
    PRIVATE
        Qt6::Core
        Qt6::Sql
        Qt6::Test
)

add_test(NAME workspace-repository COMMAND tst_workspace_repository)
set_tests_properties(workspace-repository PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_workspace_list_model
    tst_workspace_list_model.cpp
    ../src/application/workspace_serializer.cpp
    ../src/application/workspace_serializer.h
    ../src/presentation/workspace_list_model.cpp
    ../src/presentation/workspace_list_model.h
    ../src/infrastructure/workspace_repository.cpp
    ../src/infrastructure/workspace_repository.h
    ../src/infrastructure/database.h
    ../src/infrastructure/database.cpp
    ../src/domain/workspace.h
)

target_include_directories(tst_workspace_list_model
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_workspace_list_model
    PRIVATE
        Qt6::Core
        Qt6::Sql
        Qt6::Test
)

add_test(NAME workspace-list-model COMMAND tst_workspace_list_model)
set_tests_properties(workspace-list-model PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_workspace_serializer
    tst_workspace_serializer.cpp
    ../src/application/workspace_serializer.cpp
    ../src/application/workspace_serializer.h
    ../src/infrastructure/workspace_repository.cpp
    ../src/infrastructure/workspace_repository.h
    ../src/infrastructure/database.h
    ../src/infrastructure/database.cpp
    ../src/domain/workspace.h
    ../src/domain/launch_entry.h
    ../src/domain/window_layout.h
    ../src/domain/layout_profile.h
    ../src/domain/user_match_rule.h
    ../src/domain/automation.h
    ../src/domain/automation_action.h
    ../src/domain/automation_condition.h
    ../src/domain/automation_variable.h
)

target_include_directories(tst_workspace_serializer
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_workspace_serializer
    PRIVATE
        Qt6::Core
        Qt6::Sql
        Qt6::Test
)

add_test(NAME workspace-serializer COMMAND tst_workspace_serializer)
set_tests_properties(workspace-serializer PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_schema_migrations
    tst_schema_migrations.cpp
    ../src/infrastructure/workspace_repository.cpp
    ../src/infrastructure/workspace_repository.h
    ../src/infrastructure/database.h
    ../src/infrastructure/database.cpp
    ../src/domain/workspace.h
    ../src/domain/window_layout.h
    ../src/domain/layout_profile.h
    ../src/domain/user_match_rule.h
    ../src/domain/automation.h
    ../src/domain/automation_action.h
    ../src/domain/automation_condition.h
    ../src/domain/automation_variable.h
)

target_include_directories(tst_schema_migrations
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_schema_migrations
    PRIVATE
        Qt6::Core
        Qt6::Sql
        Qt6::Test
)

add_test(NAME schema-migrations COMMAND tst_schema_migrations)
set_tests_properties(schema-migrations PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_activation_service
    tst_activation_service.cpp
    ../src/application/activation_service.cpp
    ../src/application/activation_service.h
    ../src/application/layout_compatibility.cpp
    ../src/application/layout_compatibility.h
    ../src/application/window_matcher.cpp
    ../src/application/window_matcher.h
    ../src/application/window_startup_tracker.cpp
    ../src/application/window_startup_tracker.h
    ../src/application/workspace_serializer.cpp
    ../src/application/workspace_serializer.h
    ../src/domain/window_identity.h
    ../src/domain/window_layout.h
    ../src/infrastructure/compositor_backends.cpp
    ../src/infrastructure/compositor_backends.h
    ../src/infrastructure/desktop_environment.h
    ../src/domain/ports/application_launcher.h
    ../src/infrastructure/process_launcher.cpp
    ../src/infrastructure/process_launcher.h
    ../src/infrastructure/window_protocol.cpp
    ../src/infrastructure/window_protocol.h
    ../src/infrastructure/xdg_desktop_entry.cpp
    ../src/infrastructure/xdg_desktop_entry.h
    ../src/infrastructure/workspace_repository.cpp
    ../src/infrastructure/workspace_repository.h
    ../src/infrastructure/database.h
    ../src/infrastructure/database.cpp
    ../src/domain/workspace.h
    ../src/domain/launch_entry.h
)

target_include_directories(tst_activation_service
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_activation_service
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Sql
        Qt6::Test
)

add_test(NAME activation-service COMMAND tst_activation_service)
set_tests_properties(activation-service PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_window_protocol
    tst_window_protocol.cpp
    ../src/infrastructure/window_protocol.cpp
    ../src/infrastructure/window_protocol.h
    ../src/infrastructure/kwin/kwin_window_backend.cpp
    ../src/infrastructure/kwin/kwin_window_backend.h
    ../src/domain/ports/window_manager_backend.h
    ../src/domain/window_layout.h
)

set_target_properties(tst_window_protocol PROPERTIES AUTORCC ON)
target_sources(tst_window_protocol PRIVATE ../src/infrastructure/kwin/kwin_script.qrc)

target_include_directories(tst_window_protocol
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_window_protocol
    PRIVATE
        Qt6::Core
        Qt6::DBus
        Qt6::Test
)

add_test(NAME window-protocol COMMAND tst_window_protocol)
set_tests_properties(window-protocol PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_layout_compatibility
    tst_layout_compatibility.cpp
    ../src/application/layout_compatibility.cpp
    ../src/application/layout_compatibility.h
    ../src/domain/display_snapshot.h
    ../src/domain/layout_profile.h
    ../src/domain/ports/window_manager_backend.h
    ../src/domain/window_layout.h
    ../src/domain/window_identity.h
)

target_include_directories(tst_layout_compatibility
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_layout_compatibility
    PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(NAME layout-compatibility COMMAND tst_layout_compatibility)
set_tests_properties(layout-compatibility PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_settings
    tst_settings.cpp
    ../src/application/global_shortcut_manager.cpp
    ../src/application/global_shortcut_manager.h
    ../src/infrastructure/settings.cpp
    ../src/infrastructure/settings.h
    ../src/presentation/settings_model.cpp
    ../src/presentation/settings_model.h
)

target_include_directories(tst_settings
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_settings
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Test
        Qt6::Widgets
        KF6::GlobalAccel
        KF6::ConfigCore
        KF6::ColorScheme
)

add_test(NAME settings COMMAND tst_settings)
set_tests_properties(settings PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_automation_engine
    tst_automation_engine.cpp
    ../src/application/automation_engine.cpp
    ../src/application/automation_engine.h
    ../src/infrastructure/automation_repository.cpp
    ../src/infrastructure/automation_repository.h
    ../src/infrastructure/database.h
    ../src/infrastructure/database.cpp
    ../src/infrastructure/workspace_repository.h
    ../src/infrastructure/workspace_repository.cpp
    ../src/domain/ports/application_launcher.h
    ../src/domain/automation.h
    ../src/domain/automation_action.h
    ../src/domain/automation_condition.h
    ../src/domain/automation_variable.h
    ../src/domain/launch_entry.h
    ../src/domain/window_layout.h
    ../src/domain/workspace.h
)

target_include_directories(tst_automation_engine
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_automation_engine
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Sql
        Qt6::Test
)

add_test(NAME automation-engine COMMAND tst_automation_engine)
set_tests_properties(automation-engine PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_plugin_registry
    tst_plugin_registry.cpp
    ../src/domain/plugin_manifest.h
    ../src/infrastructure/plugin_registry.cpp
    ../src/infrastructure/plugin_registry.h
)

target_include_directories(tst_plugin_registry
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_plugin_registry
    PRIVATE
        Qt6::Core
        Qt6::Test
        KF6::ConfigCore
)

add_test(NAME plugin-registry COMMAND tst_plugin_registry)
set_tests_properties(plugin-registry PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_desktop_environment
    tst_desktop_environment.cpp
    ../src/infrastructure/desktop_environment.cpp
    ../src/infrastructure/desktop_environment.h
    ../src/infrastructure/compositor_backends.cpp
    ../src/infrastructure/compositor_backends.h
    ../src/infrastructure/gnome/gnome_backend.cpp
    ../src/infrastructure/gnome/gnome_backend.h
    ../src/domain/ports/window_manager_backend.h
    ../src/domain/window_layout.h
)

target_include_directories(tst_desktop_environment
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_desktop_environment
    PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(NAME desktop-environment COMMAND tst_desktop_environment)
set_tests_properties(desktop-environment PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_compositor_backends
    tst_compositor_backends.cpp
    ../src/infrastructure/compositor_backends.cpp
    ../src/infrastructure/compositor_backends.h
    ../src/infrastructure/hyprland/hyprland_backend.cpp
    ../src/infrastructure/hyprland/hyprland_backend.h
    ../src/infrastructure/hyprland/hyprland_command_builder.h
    ../src/infrastructure/desktop_environment.h
    ../src/domain/ports/window_manager_backend.h
    ../src/domain/window_layout.h
)

target_include_directories(tst_compositor_backends
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_compositor_backends
    PRIVATE
        Qt6::Core
        Qt6::Network
        Qt6::Test
)

add_test(NAME compositor-backends COMMAND tst_compositor_backends)
set_tests_properties(compositor-backends PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_window_identity
    tst_window_identity.cpp
    ../src/domain/window_identity.h
    ../src/domain/ports/window_manager_backend.h
    ../src/domain/window_layout.h
)

target_include_directories(tst_window_identity
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_window_identity
    PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(NAME window-identity COMMAND tst_window_identity)
set_tests_properties(window-identity PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_window_matcher
    tst_window_matcher.cpp
    ../src/application/window_matcher.cpp
    ../src/application/window_matcher.h
    ../src/domain/window_identity.h
    ../src/domain/ports/window_manager_backend.h
    ../src/domain/window_layout.h
)

target_include_directories(tst_window_matcher
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_window_matcher
    PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(NAME window-matcher COMMAND tst_window_matcher)
set_tests_properties(window-matcher PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_window_startup_tracker
    tst_window_startup_tracker.cpp
    ../src/application/window_startup_tracker.cpp
    ../src/application/window_startup_tracker.h
    ../src/application/window_matcher.cpp
    ../src/application/window_matcher.h
    ../src/domain/window_identity.h
    ../src/domain/ports/window_manager_backend.h
    ../src/domain/window_layout.h
)

target_include_directories(tst_window_startup_tracker
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_window_startup_tracker
    PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(NAME window-startup-tracker COMMAND tst_window_startup_tracker)
set_tests_properties(window-startup-tracker PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_instance_controller
    tst_instance_controller.cpp
    ../src/application/instance_controller.cpp
    ../src/application/instance_controller.h
)

target_include_directories(tst_instance_controller
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_instance_controller
    PRIVATE
        Qt6::Core
        Qt6::DBus
        Qt6::Test
)

add_test(NAME instance-controller COMMAND tst_instance_controller)
set_tests_properties(instance-controller PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_automation_triggers
    tst_automation_triggers.cpp
    ../src/application/automation_engine.cpp
    ../src/application/automation_engine.h
    ../src/application/automation_trigger_dispatcher.cpp
    ../src/application/automation_trigger_dispatcher.h
    ../src/infrastructure/automation_repository.cpp
    ../src/infrastructure/automation_repository.h
    ../src/infrastructure/database.h
    ../src/infrastructure/database.cpp
    ../src/infrastructure/workspace_repository.h
    ../src/infrastructure/workspace_repository.cpp
    ../src/domain/ports/application_launcher.h
    ../src/domain/automation.h
    ../src/domain/automation_action.h
    ../src/domain/automation_condition.h
    ../src/domain/automation_variable.h
    ../src/domain/launch_entry.h
    ../src/domain/window_layout.h
    ../src/domain/workspace.h
)

target_include_directories(tst_automation_triggers
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_automation_triggers
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Sql
        Qt6::Test
)

add_test(NAME automation-triggers COMMAND tst_automation_triggers)
set_tests_properties(automation-triggers PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_global_shortcuts
    tst_global_shortcuts.cpp
    ../src/application/global_shortcut_manager.cpp
    ../src/application/global_shortcut_manager.h
)

target_include_directories(tst_global_shortcuts
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_global_shortcuts
    PRIVATE
        Qt6::Core
        Qt6::DBus
        Qt6::Gui
        Qt6::Test
        Qt6::Widgets
        KF6::GlobalAccel
        KF6::ConfigCore
)

add_test(NAME global-shortcuts COMMAND tst_global_shortcuts)
set_tests_properties(global-shortcuts PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_plugin_tool tst_plugin_tool.cpp)
add_dependencies(tst_plugin_tool plugin_tool)
target_include_directories(tst_plugin_tool
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)
target_compile_definitions(tst_plugin_tool
    PRIVATE
        PLUGIN_TOOL_PATH=\"$<TARGET_FILE:plugin_tool>\"
)
target_link_libraries(tst_plugin_tool
    PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(NAME plugin-tool COMMAND tst_plugin_tool)
set_tests_properties(plugin-tool PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_sway_backend
    tst_sway_backend.cpp
    ../src/infrastructure/sway/sway_backend.cpp
    ../src/infrastructure/sway/sway_backend.h
    ../src/domain/ports/window_manager_backend.h
    ../src/domain/window_layout.h
    ../src/domain/window_identity.h
)

target_include_directories(tst_sway_backend
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_sway_backend
    PRIVATE
        Qt6::Core
        Qt6::Network
        Qt6::Test
)

add_test(NAME sway-backend COMMAND tst_sway_backend)
set_tests_properties(sway-backend PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_hyprland_backend
    tst_hyprland_backend.cpp
    ../src/infrastructure/hyprland/hyprland_backend.cpp
    ../src/infrastructure/hyprland/hyprland_backend.h
    ../src/domain/ports/window_manager_backend.h
    ../src/domain/window_layout.h
    ../src/domain/window_identity.h
)

target_include_directories(tst_hyprland_backend
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_hyprland_backend
    PRIVATE
        Qt6::Core
        Qt6::Network
        Qt6::Test
)

add_test(NAME hyprland-backend COMMAND tst_hyprland_backend)
set_tests_properties(hyprland-backend PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_executable(tst_xdg_desktop_entry
    tst_xdg_desktop_entry.cpp
    ../src/infrastructure/xdg_desktop_entry.cpp
    ../src/infrastructure/xdg_desktop_entry.h
    ../src/domain/launch_entry.h
)

target_include_directories(tst_xdg_desktop_entry
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(tst_xdg_desktop_entry
    PRIVATE
        Qt6::Core
        Qt6::Test
)

add_test(NAME xdg-desktop-entry COMMAND tst_xdg_desktop_entry)
set_tests_properties(xdg-desktop-entry PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

add_subdirectory(qml)

find_program(NODE_EXECUTABLE node)
if(NODE_EXECUTABLE)
    add_test(NAME kwin-js-restore-atomicity
             COMMAND ${NODE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/js/kwin-restore-atomicity.cjs)
endif()
