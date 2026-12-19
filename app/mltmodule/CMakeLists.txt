# Copyright (c) 2026 Patti'studio
# SPDX-License-Identifier: GPL-3.0-or-later
#
# libmltpattistudio: the MLT module with the Gaming Toolkit filters
# (Animated Path, Callout, Card). Built on its own against the same MLT and Qt as
# the app, and installed next to MLT's modules (lib/mlt, share/mlt).
# Builds on its own (cmake -S app/mltmodule) or as part of the app.
cmake_minimum_required(VERSION 3.16)
project(mltpattistudio LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(MLT REQUIRED IMPORTED_TARGET mlt-framework-7)
find_package(Qt6 REQUIRED COMPONENTS Core Gui)

add_library(mltpattistudio MODULE
    factory.cpp filter_path.cpp filter_callout.cpp filter_card.cpp filter_sweep.cpp filter_glow.cpp filter_slash.cpp filter_fog.cpp
    atmos.cpp filter_fogdrift.cpp filter_particles.cpp filter_colorlight.cpp filter_sidefade.cpp filter_runecircle.cpp
    pathgeometry.cpp render.cpp)
target_link_libraries(mltpattistudio PRIVATE PkgConfig::MLT Qt6::Core Qt6::Gui)
set_target_properties(mltpattistudio PROPERTIES PREFIX "lib")

if(SHOTCUT_BUILD_TESTS OR NOT DEFINED SHOTCUT_BUILD_TESTS)
  enable_testing()
  add_executable(test_pathgeometry tests/test_pathgeometry.cpp pathgeometry.cpp)
  target_link_libraries(test_pathgeometry PRIVATE Qt6::Core Qt6::Gui)
  add_test(NAME pathgeometry COMMAND test_pathgeometry)
endif()

install(TARGETS mltpattistudio LIBRARY DESTINATION lib/mlt RUNTIME DESTINATION lib/mlt)
install(FILES filter_pattistudio_path.yml filter_pattistudio_callout.yml filter_pattistudio_card.yml filter_pattistudio_sweep.yml filter_pattistudio_glow.yml filter_pattistudio_slash.yml filter_pattistudio_fog.yml
    filter_pattistudio_fogdrift.yml filter_pattistudio_particles.yml filter_pattistudio_colorlight.yml filter_pattistudio_sidefade.yml filter_pattistudio_runecircle.yml DESTINATION share/mlt/pattistudio)
