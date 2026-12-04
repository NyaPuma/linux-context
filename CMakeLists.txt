cmake_minimum_required(VERSION 3.25)

project(LinuxContext
    VERSION 0.1.0
    DESCRIPTION "Work context and productivity manager for Linux"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(ECM 6.0.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMFindQmlModule)
include(ECMQmlModule)

find_package(Qt6 6.8 REQUIRED COMPONENTS
    Core
    DBus
    Gui
    Network
    Qml
    Quick
    QuickControls2
    QuickDialogs2
    QuickDialogs2QuickImpl
    Sql
    Test
    Widgets
)

find_package(KF6 REQUIRED COMPONENTS
    GlobalAccel
    Kirigami
    I18n
    CoreAddons
    QQC2DesktopStyle
    IconThemes
    Config
    ColorScheme
)

ecm_find_qmlmodule(org.kde.kirigami REQUIRED)

include(CTest)
add_subdirectory(src)

add_executable(plugin_tool tools/plugin_tool.cpp)
target_include_directories(plugin_tool PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(plugin_tool PRIVATE Qt6::Core)

if(BUILD_TESTING)
    find_package(Qt6 COMPONENTS QuickTest REQUIRED)
    add_subdirectory(tests)
endif()

install(
    PROGRAMS org.linuxcontext.LinuxContext.desktop
    DESTINATION ${KDE_INSTALL_APPDIR}
)

install(
    FILES org.linuxcontext.LinuxContext.metainfo.xml
    DESTINATION ${KDE_INSTALL_METAINFODIR}
)

install(
    FILES icons/hicolor/scalable/apps/org.linuxcontext.LinuxContext.svg
    DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps
)

feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
