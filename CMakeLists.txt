# Copyright (c) 2025  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

cmake_minimum_required(VERSION 3.14)

if(POLICY CMP0091)
  cmake_policy(SET CMP0091 NEW)
endif()

include(cmake/prelude.cmake)

project(
  lob
  VERSION 0.16.1
  DESCRIPTION "an exterior ballistics calculation library"
  HOMEPAGE_URL "https://github.com/joelbenway/lob"
  LANGUAGES CXX)

set(PROJECT_VERSION "${PROJECT_VERSION}")

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/source/version.hpp.in"
               "${CMAKE_CURRENT_BINARY_DIR}/include/version.hpp")

include(cmake/project-is-top-level.cmake)

option(LOB_PYTHON "Build shared library for Python bindings." OFF)
if(DEFINED SKBUILD)
  set(LOB_PYTHON
      ON
      CACHE BOOL "Build shared library for Python bindings." FORCE)
endif()
if(LOB_PYTHON)
  set(BUILD_SHARED_LIBS
      ON
      CACHE BOOL "Build shared libs." FORCE)
endif()

include(cmake/variables.cmake)

# ---- Declare library ----
# cmake-format: off
add_library(lob_lob
  source/lob_builder.cpp
  source/lob_convert.cpp
  source/lob_solve.cpp
  source/solve_step.cpp
  source/wind.cpp)
# cmake-format: on
add_library(lob::lob ALIAS lob_lob)

include(GenerateExportHeader)
generate_export_header(
  lob_lob
  BASE_NAME
  lob
  EXPORT_FILE_NAME
  export/lob/lob_export.hpp
  CUSTOM_CONTENT_FROM_VARIABLE
  pragma_suppress_c4251)

if(NOT BUILD_SHARED_LIBS)
  target_compile_definitions(lob_lob PUBLIC LOB_STATIC_DEFINE)
endif()

set_target_properties(
  lob_lob
  PROPERTIES CXX_VISIBILITY_PRESET hidden
             VISIBILITY_INLINES_HIDDEN YES
             EXPORT_NAME lob
             OUTPUT_NAME lob)

if(NOT LOB_PYTHON)
  if(PROJECT_VERSION_MAJOR EQUAL 0)
    set(LOB_SOVERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
  else()
    set(LOB_SOVERSION "${PROJECT_VERSION_MAJOR}")
  endif()
  set_target_properties(
    lob_lob PROPERTIES VERSION "${PROJECT_VERSION}"
                       SOVERSION "${LOB_SOVERSION}")
endif()

if(LOB_PYTHON AND MSVC)
  set_property(TARGET lob_lob PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()

target_include_directories(
  lob_lob ${warning_guard}
  PUBLIC "\$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>")

target_include_directories(
  lob_lob ${warning_guard}
  PUBLIC "\$<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>")

target_include_directories(
  lob_lob SYSTEM PUBLIC "\$<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/export>")

target_compile_features(lob_lob PUBLIC cxx_std_14)

# ---- Wasm library ----

if(PROJECT_IS_TOP_LEVEL AND EMSCRIPTEN)
  add_subdirectory(wasm)
endif()

# ---- Install rules ----

if(LOB_PYTHON)
  install(
    TARGETS lob_lob
    LIBRARY DESTINATION .
    RUNTIME DESTINATION .)
elseif(NOT CMAKE_SKIP_INSTALL_RULES)
  include(cmake/install-rules.cmake)
endif()

# ---- Examples ----

if(PROJECT_IS_TOP_LEVEL)
  option(BUILD_EXAMPLES "Build examples tree." "${LOB_DEVELOPER_MODE}")
  if(BUILD_EXAMPLES)
    enable_testing()
    add_subdirectory(example)
  endif()
endif()

# ---- Benchmarks ----

if(PROJECT_IS_TOP_LEVEL)
  option(BUILD_BENCHMARKS "Build benchmarks tree." "${LOB_DEVELOPER_MODE}")
  if(BUILD_BENCHMARKS)
    add_subdirectory(benchmark)
  endif()
endif()

# ---- Tools ----

if(PROJECT_IS_TOP_LEVEL)
  option(BUILD_TOOLS "Build tools tree." "${LOB_DEVELOPER_MODE}")
  if(BUILD_TOOLS)
    add_subdirectory(tools)
  endif()
endif()

# ---- Developer mode ----

if(NOT LOB_DEVELOPER_MODE)
  return()
elseif(NOT PROJECT_IS_TOP_LEVEL)
  message(AUTHOR_WARNING "Developer mode is intended for developers of lob")
endif()

include(cmake/dev-mode.cmake)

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
