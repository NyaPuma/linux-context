qt_add_executable(tst_layout_editor
    tst_layout_editor.cpp
    ../../src/application/workspace_serializer.cpp
    ../../src/application/workspace_serializer.h
    ../../src/application/global_shortcut_manager.cpp
    ../../src/application/global_shortcut_manager.h
    ../../src/infrastructure/database.h
    ../../src/infrastructure/database.cpp
    ../../src/infrastructure/file_permissions.h
    ../../src/infrastructure/settings.h
    ../../src/infrastructure/settings.cpp
    ../../src/infrastructure/workspace_repository.h
    ../../src/infrastructure/workspace_repository.cpp
    ../../src/presentation/settings_model.cpp
    ../../src/presentation/settings_model.h
    ../../src/presentation/workspace_list_model.cpp
    ../../src/presentation/workspace_list_model.h
    ../../src/domain/automation.h
    ../../src/domain/automation_action.h
    ../../src/domain/automation_condition.h
    ../../src/domain/automation_variable.h
    ../../src/domain/launch_entry.h
    ../../src/domain/layout_profile.h
    ../../src/domain/user_match_rule.h
    ../../src/domain/window_layout.h
    ../../src/domain/workspace.h
)

target_include_directories(tst_layout_editor
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../src
)

target_compile_definitions(tst_layout_editor
    PRIVATE
        P11_QML_DIR=\"${CMAKE_SOURCE_DIR}/src/qml/pages\"
)

target_link_libraries(tst_layout_editor
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickTest
        Qt6::Sql
        Qt6::Test
        KF6::ConfigCore
        KF6::ColorScheme
        KF6::GlobalAccel
)

file(MAKE_DIRECTORY
    ${CMAKE_CURRENT_BINARY_DIR}/xdg-config
    ${CMAKE_CURRENT_BINARY_DIR}/xdg-data
)

add_test(NAME qml-layout-editor COMMAND tst_layout_editor)
set_tests_properties(qml-layout-editor PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/xdg-config;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/xdg-data"
)

qt_add_executable(tst_navigation
    tst_navigation.cpp
    ../../src/application/global_shortcut_manager.cpp
    ../../src/application/global_shortcut_manager.h
    ../../src/application/workspace_serializer.cpp
    ../../src/application/workspace_serializer.h
    ../../src/infrastructure/database.h
    ../../src/infrastructure/database.cpp
    ../../src/infrastructure/file_permissions.h
    ../../src/infrastructure/settings.h
    ../../src/infrastructure/settings.cpp
    ../../src/infrastructure/workspace_repository.h
    ../../src/infrastructure/workspace_repository.cpp
    ../../src/presentation/settings_model.cpp
    ../../src/presentation/settings_model.h
    ../../src/presentation/workspace_list_model.cpp
    ../../src/presentation/workspace_list_model.h
    ../../src/domain/automation.h
    ../../src/domain/automation_action.h
    ../../src/domain/automation_condition.h
    ../../src/domain/automation_variable.h
    ../../src/domain/launch_entry.h
    ../../src/domain/layout_profile.h
    ../../src/domain/user_match_rule.h
    ../../src/domain/window_layout.h
    ../../src/domain/workspace.h
)

target_include_directories(tst_navigation PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
target_compile_definitions(tst_navigation PRIVATE P12_QML_IMPORT_DIR=\"${CMAKE_BINARY_DIR}/bin\" P12_QML_SRC_DIR=\"${CMAKE_SOURCE_DIR}/src/qml\")

target_link_libraries(tst_navigation
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickTest
        Qt6::Sql
        Qt6::Test
        Qt6::DBus
        KF6::ConfigCore
        KF6::ColorScheme
        KF6::GlobalAccel
)

add_dependencies(tst_navigation linux-context)

add_test(NAME qml-navigation COMMAND tst_navigation)
set_tests_properties(qml-navigation PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/xdg-config;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/xdg-data"
)

qt_add_executable(tst_contexts_page
    tst_contexts_page.cpp
    ../../src/application/global_shortcut_manager.cpp
    ../../src/application/global_shortcut_manager.h
    ../../src/application/workspace_serializer.cpp
    ../../src/application/workspace_serializer.h
    ../../src/infrastructure/database.h
    ../../src/infrastructure/database.cpp
    ../../src/infrastructure/file_permissions.h
    ../../src/infrastructure/settings.h
    ../../src/infrastructure/settings.cpp
    ../../src/infrastructure/workspace_repository.h
    ../../src/infrastructure/workspace_repository.cpp
    ../../src/presentation/settings_model.cpp
    ../../src/presentation/settings_model.h
    ../../src/presentation/workspace_list_model.cpp
    ../../src/presentation/workspace_list_model.h
    ../../src/domain/automation.h
    ../../src/domain/automation_action.h
    ../../src/domain/automation_condition.h
    ../../src/domain/automation_variable.h
    ../../src/domain/launch_entry.h
    ../../src/domain/layout_profile.h
    ../../src/domain/user_match_rule.h
    ../../src/domain/window_layout.h
    ../../src/domain/workspace.h
)

target_include_directories(tst_contexts_page PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
target_compile_definitions(tst_contexts_page PRIVATE P13_QML_SRC_DIR=\"${CMAKE_SOURCE_DIR}/src/qml\")

target_link_libraries(tst_contexts_page
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickTest
        Qt6::Sql
        Qt6::Test
        Qt6::DBus
        KF6::ConfigCore
        KF6::ColorScheme
        KF6::GlobalAccel
)

add_dependencies(tst_contexts_page linux-context)

add_test(NAME qml-contexts-page COMMAND tst_contexts_page)
set_tests_properties(qml-contexts-page PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/xdg-config;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/xdg-data"
)
