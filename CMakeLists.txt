cmake_minimum_required(VERSION 3.20)
project(ultra-tiler VERSION 0.2.0 LANGUAGES CXX)

set(QT_MAJOR_VERSION 6)
find_package(ECM 6.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
# moc must see the plugin factory class these macros expand to
list(APPEND CMAKE_AUTOMOC_MACRO_NAMES KWIN_EFFECT_FACTORY KWIN_EFFECT_FACTORY_SUPPORTED)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus Test Quick QuickControls2)
find_package(KF6 REQUIRED COMPONENTS CoreAddons Config GlobalAccel KCMUtils WidgetsAddons ColorScheme)
find_package(KWin REQUIRED)
find_package(PlasmaActivities REQUIRED) # KWin's activities.h includes it

enable_testing()
add_subdirectory(src/core)
include_directories(src) # "core/..." and "effect/..."
add_subdirectory(src/effect)
add_subdirectory(src/kcm)
add_subdirectory(src/app)
add_subdirectory(tests)
