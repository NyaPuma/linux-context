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
    ../src/domain/automation.h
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
    ../src/domain/ports/application_launcher.h
    ../src/infrastructure/process_launcher.cpp
    ../src/infrastructure/process_launcher.h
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
