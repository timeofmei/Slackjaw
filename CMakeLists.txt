cmake_minimum_required(VERSION 3.21)

project(Slackjaw LANGUAGES CXX)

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

set(slackjaw_icon data/icons/128x128/apps/com.timeofmei.slackjaw.png)
set_source_files_properties(${slackjaw_icon} PROPERTIES QT_RESOURCE_ALIAS slackjaw.png)
qt_add_resources(slackjaw app_assets PREFIX "/" FILES ${slackjaw_icon})

install(TARGETS slackjaw RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
configure_file(cmake/InstallDesktopEntry.cmake.in InstallDesktopEntry.cmake @ONLY)
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/InstallDesktopEntry.cmake")
install(DIRECTORY data/icons/ DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
