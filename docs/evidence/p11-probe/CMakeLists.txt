cmake_minimum_required(VERSION 3.25)
project(p11-shortcut-probe LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(ECM 6.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")
find_package(Qt6 REQUIRED COMPONENTS Core Gui DBus)
find_package(KF6 REQUIRED COMPONENTS GlobalAccel Config)

# O caminho é relativo a docs/evidence/p11-probe/ neste worktree.
add_executable(p11-shortcut-probe
    ../p11-shortcut-probe.cpp
    ../../../src/application/global_shortcut_manager.cpp
    ../../../src/application/global_shortcut_manager.h)
target_include_directories(p11-shortcut-probe PRIVATE ../../../src)
target_link_libraries(p11-shortcut-probe PRIVATE
    Qt6::Core Qt6::Gui Qt6::DBus KF6::GlobalAccel KF6::ConfigCore)
