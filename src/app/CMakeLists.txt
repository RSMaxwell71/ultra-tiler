# ultra-tiler-settings: settings window and profile command line.
add_executable(ultra-tiler-settings main.cpp cli.cpp settingsmodel.cpp ${CMAKE_SOURCE_DIR}/src/effect/settings.cpp)
qt_add_resources(ultra-tiler-settings app_files PREFIX "/" FILES main.qml)
qt_add_resources(ultra-tiler-settings kcfg_file PREFIX "/" BASE ${CMAKE_SOURCE_DIR}/src/kcm FILES ${CMAKE_SOURCE_DIR}/src/kcm/ultratiler.kcfg)
target_include_directories(ultra-tiler-settings PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(ultra-tiler-settings PRIVATE ultratiler_profile Qt6::Widgets Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
install(TARGETS ultra-tiler-settings DESTINATION ${KDE_INSTALL_BINDIR})
install(FILES org.kde.ultratiler.settings.desktop DESTINATION ${KDE_INSTALL_APPDIR})
