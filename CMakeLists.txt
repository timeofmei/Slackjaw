cmake_minimum_required(VERSION 3.21)

project(Slackjaw LANGUAGES CXX)

get_property(slackjaw_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT slackjaw_multi_config AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
elseif(CMAKE_GENERATOR STREQUAL "Ninja Multi-Config"
       AND NOT DEFINED CMAKE_DEFAULT_BUILD_TYPE
       AND "Release" IN_LIST CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_DEFAULT_BUILD_TYPE Release)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS DBus Network Widgets)
include(GNUInstallDirs)

qt_add_executable(slackjaw
    src/main.cpp
    src/deepseekclient.cpp
    src/portalclient.cpp
    src/window.cpp
)
set_target_properties(slackjaw PROPERTIES AUTOMOC ON)
target_compile_features(slackjaw PRIVATE cxx_std_17)
target_link_libraries(slackjaw PRIVATE Qt6::DBus Qt6::Network Qt6::Widgets)

if(NOT DEFINED CMAKE_INTERPROCEDURAL_OPTIMIZATION
   AND NOT DEFINED CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT slackjaw_ipo_supported LANGUAGES CXX)
    if(slackjaw_ipo_supported)
        set_property(TARGET slackjaw PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
    endif()
endif()

set(slackjaw_icon data/icons/128x128/apps/com.timeofmei.slackjaw.png)
set_source_files_properties(${slackjaw_icon} PROPERTIES QT_RESOURCE_ALIAS slackjaw.png)
qt_add_resources(slackjaw app_assets PREFIX "/" FILES ${slackjaw_icon})

install(TARGETS slackjaw RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
configure_file(cmake/InstallDesktopEntry.cmake.in InstallDesktopEntry.cmake @ONLY)
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/InstallDesktopEntry.cmake")
install(DIRECTORY data/icons/ DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
