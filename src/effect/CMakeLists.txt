kcoreaddons_add_plugin(ultratiler INSTALL_NAMESPACE "kwin/effects/plugins")
target_sources(ultratiler PRIVATE ultratilereffect.cpp visuals.cpp shadowitem.cpp settings.cpp)
target_link_libraries(ultratiler PRIVATE ultratiler_core KWin::kwin KF6::ConfigCore KF6::GlobalAccel KF6::ColorScheme Plasma::Activities)

# Version guard. FAKE_KWIN_VERSION is only for testing the guard; it is
# not cached by default, so a rebuild after a KWin update always records the new version.
set(built_for "${KWin_VERSION}")
if(FAKE_KWIN_VERSION)
    set(built_for "${FAKE_KWIN_VERSION}")
endif()
target_compile_definitions(ultratiler PRIVATE ULTRATILER_BUILT_FOR_KWIN="${built_for}")

# KDebugSettings lists the category, so the user can switch it between info, debug, warning and off
install(FILES ultratiler.categories DESTINATION ${KDE_INSTALL_LOGGINGCATEGORIESDIR})
