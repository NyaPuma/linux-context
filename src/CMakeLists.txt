add_executable(linux-context)

ecm_add_qml_module(linux-context
    URI org.linuxcontext.app
)

target_sources(linux-context
    PRIVATE
        main.cpp
        application/workspace_serializer.h
        application/workspace_serializer.cpp
        domain/workspace.h
        domain/launch_entry.h
        domain/window_layout.h
        domain/automation.h
        infrastructure/database.h
        infrastructure/database.cpp
        infrastructure/workspace_repository.h
        infrastructure/workspace_repository.cpp
        presentation/workspace_list_model.h
        presentation/workspace_list_model.cpp
)

ecm_target_qml_sources(linux-context
    SOURCES
        qml/Main.qml
)

target_include_directories(linux-context
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(linux-context
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
        Qt6::QuickDialogs2QuickImpl
        Qt6::Sql
        Qt6::Widgets
        KF6::I18n
        KF6::I18nQml
        KF6::CoreAddons
        KF6::IconThemes
)

install(TARGETS linux-context ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
