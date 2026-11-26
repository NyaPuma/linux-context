add_executable(tst_workspace_repository
    tst_workspace_repository.cpp
    ../src/infrastructure/workspace_repository.cpp
    ../src/infrastructure/workspace_repository.h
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
