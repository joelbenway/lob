# Copyright (c) 2025  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
cmake_minimum_required(VERSION 3.14)

project(lobTests LANGUAGES CXX)

include(../cmake/project-is-top-level.cmake)
include(../cmake/folders.cmake)

# ---- Dependencies ----

if(PROJECT_IS_TOP_LEVEL)
  find_package(lob REQUIRED)
  enable_testing()
endif()

include(../cmake/gtest.cmake)

include(../cmake/nlohmann-json.cmake)

# ---- Tests ----
# cmake-format: off
set(LOB_TEST_SOURCES
    source/c_api_test.cpp
    source/lob_api_test.cpp
    source/lob_builder_test.cpp
    source/lob_coriolis_test.cpp
    source/lob_cwaj_test.cpp
    source/lob_offset_test.cpp
    source/lob_env_test.cpp
    source/lob_inverse_test.cpp
    source/lob_spin_drift_test.cpp
    source/lob_test.cpp
    source/lob_wind_test.cpp
    source/lob_wind_profile_test.cpp
    source/validation_convergence_test.cpp
    source/validation_mc_smoke_test.cpp
    source/validation_reference_test.cpp
    source/validation_sensitivity_test.cpp
    source/validation_budget_test.cpp
    source/validation_signal_test.cpp
    )
# Manifests resolve under the same LOB_VALIDATION_CASES_DIR tree (validation/manifests).

set(HELPER_TEST_SOURCES
    source/boatright_test.cpp
    source/calc_test.cpp
    source/cartesian_test.cpp
    source/eng_units_test.cpp
    source/gauss_legendre_test.cpp
    source/helpers_test.cpp
    source/litz_test.cpp
    source/ode_test.cpp
    source/solve_angle_test.cpp
    source/solve_step_test.cpp
    source/splines_test.cpp
    source/validation_convergence_angle_test.cpp # static-only: internal solver headers
    source/validation_signal_probes_test.cpp # static-only: internal solver headers
    source/wind_test.cpp # static-only: internal wind header
    )
# cmake-format: on

if(BUILD_SHARED_LIBS)
  add_executable(lob_test ${LOB_TEST_SOURCES})
else()
  add_executable(lob_test ${LOB_TEST_SOURCES} ${HELPER_TEST_SOURCES})
endif()

target_include_directories(lob_test
                           PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../source)

target_compile_features(lob_test PRIVATE cxx_std_14)

target_link_libraries(lob_test PRIVATE lob::lob nlohmann_json::nlohmann_json GTest::gmock GTest::gtest GTest::gtest_main)

file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/validation")
execute_process(COMMAND git rev-parse --short=12 HEAD
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" OUTPUT_VARIABLE LOB_GIT_SHA
  OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT LOB_GIT_SHA)
  set(LOB_GIT_SHA "unknown")
endif()
target_compile_definitions(lob_test PRIVATE
  LOB_VALIDATION_DIR="${CMAKE_BINARY_DIR}/validation"
  LOB_VALIDATION_CASES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/validation/cases"
  LOB_MANIFESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/validation/manifests"
  LOB_GIT_SHA="${LOB_GIT_SHA}"
  LOB_PROJECT_VERSION="${lob_VERSION}")

include(GoogleTest)

gtest_discover_tests(lob_test)

# ---- End-of-file commands ----

add_folders(Test)

# This file is part of lob.
#
# lob is free software: you can redistribute it and/or modify it under the terms
# of the GNU General Public License as published by the Free Software
# Foundation, either version 3 of the License, or (at your option) any later
# version.
#
# lob is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
# A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with
# lob. If not, see <https://www.gnu.org/licenses/>.
