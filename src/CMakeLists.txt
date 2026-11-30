add_executable(linux-context)

ecm_add_qml_module(linux-context
    URI org.linuxcontext.app
)

target_sources(linux-context
    PRIVATE
        main.cpp
        application/activation_service.h
        application/activation_service.cpp
        application/automation_engine.h
        application/automation_engine.cpp
        application/automation_trigger_dispatcher.h
        application/automation_trigger_dispatcher.cpp
        application/global_shortcut_manager.h
        application/global_shortcut_manager.cpp
        application/instance_controller.h
        application/instance_controller.cpp
        application/layout_compatibility.h
        application/layout_compatibility.cpp
        application/window_matcher.h
        application/window_matcher.cpp
        application/window_startup_tracker.h
        application/window_startup_tracker.cpp
        application/workspace_serializer.h
        application/workspace_serializer.cpp
        domain/workspace.h
        domain/window_selector_json.h
        domain/launch_entry.h
        domain/ports/application_launcher.h
        domain/window_layout.h
        domain/layout_profile.h
        domain/user_match_rule.h
        domain/ports/window_manager_backend.h
        domain/automation.h
        domain/automation_action.h
        domain/automation_condition.h
        domain/automation_variable.h
        domain/plugin_manifest.h
        infrastructure/automation_repository.h
        infrastructure/automation_repository.cpp
        infrastructure/desktop_environment.h
        infrastructure/desktop_environment.cpp
        infrastructure/compositor_backends.h
        infrastructure/compositor_backends.cpp
        infrastructure/window_protocol.h
        infrastructure/window_protocol.cpp
        infrastructure/kwin/kwin_window_backend.h
        infrastructure/kwin/kwin_window_backend.cpp
        infrastructure/database.h
        infrastructure/database.cpp
        infrastructure/process_launcher.h
        infrastructure/process_launcher.cpp
        infrastructure/workspace_repository.h
        infrastructure/workspace_repository.cpp
        infrastructure/xdg_desktop_entry.h
        infrastructure/xdg_desktop_entry.cpp
        infrastructure/settings.h
        infrastructure/settings.cpp
        infrastructure/plugin_registry.h
        infrastructure/plugin_registry.cpp
        presentation/workspace_list_model.h
        presentation/workspace_list_model.cpp
        presentation/settings_model.h
        presentation/settings_model.cpp
)

set_source_files_properties(qml/theme/AppTheme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

ecm_target_qml_sources(linux-context
    SOURCES
        qml/Main.qml
        qml/pages/OverviewPage.qml
        qml/pages/ContextsPage.qml
        qml/pages/ContextOverviewPage.qml
        qml/pages/LaunchActionsPage.qml
        qml/pages/WindowLayoutPage.qml
        qml/pages/AutomationsPage.qml
        qml/pages/PluginsPage.qml
        qml/pages/PreferencesPage.qml
        qml/pages/LaunchEditor.qml
        qml/pages/Preferences.qml
        qml/pages/AutomationEditor.qml
        qml/pages/LayoutEditor.qml
        qml/pages/Plugins.qml
        qml/theme/AppTheme.qml
        qml/components/Surface.qml
        qml/components/AppHeader.qml
        qml/components/SectionHeader.qml
        qml/components/ContextCard.qml
        qml/components/SearchField.qml
        qml/components/StatusBadge.qml
        qml/components/EmptyState.qml
        qml/components/NavButton.qml
        qml/components/AppSidebar.qml
        qml/components/WorkspaceSelectionGuard.qml
        qml/components/NavigationHistory.qml
        qml/components/NavigationController.qml
        qml/dialogs/ContextEditorDialog.qml
        qml/dialogs/RemoveContextDialog.qml
        qml/dialogs/ActivationPreviewDialog.qml
        qml/dialogs/ActivationResultsDialog.qml
)

set_target_properties(linux-context PROPERTIES AUTORCC ON)
target_sources(linux-context PRIVATE infrastructure/kwin/kwin_script.qrc)

target_include_directories(linux-context
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(linux-context
    PRIVATE
        Qt6::Core
        Qt6::DBus
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
        Qt6::QuickDialogs2QuickImpl
        Qt6::Sql
        Qt6::Widgets
        KF6::GlobalAccel
        KF6::I18n
        KF6::I18nQml
        KF6::CoreAddons
        KF6::IconThemes
        KF6::ConfigCore
        KF6::ConfigGui
        KF6::ColorScheme
)

install(TARGETS linux-context ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
