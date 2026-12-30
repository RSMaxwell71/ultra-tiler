# The Desktop Effects configure button: a launcher for ultra-tiler-settings. It keeps its
# plugin id so KWin's button still finds it. ultratiler.kcfg stays here: the app and tests read it.
kcoreaddons_add_plugin(kwin_ultratiler_config INSTALL_NAMESPACE "kwin/effects/configs")
target_sources(kwin_ultratiler_config PRIVATE ultratilerkcm.cpp)
target_link_libraries(kwin_ultratiler_config PRIVATE KF6::KCMUtils Qt6::Widgets)
