foreach(name config filter layout state)
    add_executable(test_${name} test_${name}.cpp)
    target_link_libraries(test_${name} PRIVATE ultratiler_core Qt6::Test)
    add_test(NAME ${name} COMMAND test_${name})
endforeach()

# Fake pointer for testing drags in the nested KWin. Not installed; skipped without KWayland.
find_package(KWayland QUIET)
if(KWayland_FOUND)
    add_executable(ut-input tools/ut-input.cpp)
    target_link_libraries(ut-input PRIVATE Plasma::KWaylandClient Qt6::Gui)
endif()

# Settings loading and migration: KConfig, no KWin.
add_executable(test_settings test_settings.cpp ${CMAKE_SOURCE_DIR}/src/effect/settings.cpp)
target_link_libraries(test_settings PRIVATE ultratiler_core Qt6::Test KF6::ConfigCore)
target_compile_definitions(test_settings PRIVATE KCFG_FILE="${CMAKE_SOURCE_DIR}/src/kcm/ultratiler.kcfg")
add_test(NAME settings COMMAND test_settings)

# Profiles: names, files and diffs.
add_executable(test_profile test_profile.cpp)
target_link_libraries(test_profile PRIVATE ultratiler_profile Qt6::Test)
target_compile_definitions(test_profile PRIVATE KCFG_FILE="${CMAKE_SOURCE_DIR}/src/kcm/ultratiler.kcfg")
add_test(NAME profile COMMAND test_profile)

add_executable(test_profile_cli test_profile_cli.cpp ${CMAKE_SOURCE_DIR}/src/app/cli.cpp)
target_link_libraries(test_profile_cli PRIVATE ultratiler_profile Qt6::Test)
target_compile_definitions(test_profile_cli PRIVATE UT_NO_DBUS)
target_include_directories(test_profile_cli PRIVATE ${CMAKE_SOURCE_DIR}/src)
add_test(NAME profile_cli COMMAND test_profile_cli)

add_executable(test_settings_model test_settings_model.cpp ${CMAKE_SOURCE_DIR}/src/app/settingsmodel.cpp ${CMAKE_SOURCE_DIR}/src/effect/settings.cpp)
target_link_libraries(test_settings_model PRIVATE ultratiler_profile Qt6::Test)
target_include_directories(test_settings_model PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_definitions(test_settings_model PRIVATE KCFG_FILE="${CMAKE_SOURCE_DIR}/src/kcm/ultratiler.kcfg" QML_FILE="${CMAKE_SOURCE_DIR}/src/app/main.qml")
add_test(NAME settings_model COMMAND test_settings_model)
