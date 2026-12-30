# Tiling logic with no KWin dependency.
add_library(ultratiler_core STATIC config.cpp filter.cpp layout.cpp state.cpp)
target_link_libraries(ultratiler_core PUBLIC Qt6::Core)
target_include_directories(ultratiler_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
set_target_properties(ultratiler_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Profiles need KConfig; kept out of the KF-free core above.
add_library(ultratiler_profile STATIC profile.cpp)
target_link_libraries(ultratiler_profile PUBLIC ultratiler_core KF6::ConfigCore)
set_target_properties(ultratiler_profile PROPERTIES POSITION_INDEPENDENT_CODE ON)
