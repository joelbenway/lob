# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

# Stage a self-contained pub.dev package for `lob` from CMakeLists.txt.
#
# Usage:
#   cmake -DWASM_PATH=build/wasm/lob_standalone.wasm \
#         [-DOUT_DIR=build/dart] \
#         -P cmake/stage-dart.cmake

cmake_minimum_required(VERSION 3.14)

if(NOT DEFINED WASM_PATH OR WASM_PATH STREQUAL "")
  message(FATAL_ERROR "WASM_PATH must be defined (path to lob_standalone.wasm)")
endif()

get_filename_component(_repo_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(_dart_dir "${_repo_root}/dart")
set(_cmake_lists "${_repo_root}/CMakeLists.txt")

get_filename_component(_wasm_path "${WASM_PATH}" ABSOLUTE)
if(DEFINED OUT_DIR AND NOT OUT_DIR STREQUAL "")
  get_filename_component(_out_dir "${OUT_DIR}" ABSOLUTE)
else()
  set(_out_dir "${_repo_root}/build/dart")
endif()

# ---- Extract PROJECT_VERSION from CMakeLists.txt ----

file(READ "${_cmake_lists}" _cmake_content)
if(NOT _cmake_content MATCHES
   "(^|\n)[ \t]*VERSION[ \t]+([0-9]+)\\.([0-9]+)\\.([0-9]+)[ \t]*(\r?\n|$)")
  message(FATAL_ERROR "Could not find PROJECT_VERSION in ${_cmake_lists}")
endif()
set(_major "${CMAKE_MATCH_2}")
set(_minor "${CMAKE_MATCH_3}")
set(_patch "${CMAKE_MATCH_4}")
set(PROJECT_VERSION "${_major}.${_minor}.${_patch}")

# ---- Verify dart/pubspec.yaml version matches PROJECT_VERSION ----

set(_pubspec_src "${_dart_dir}/pubspec.yaml")
file(READ "${_pubspec_src}" _pubspec_content)
if(_pubspec_content MATCHES "(^|\n)publish_to:[ \t]*")
  message(
    FATAL_ERROR
      "${_pubspec_src} must not set publish_to (breaks pub.dev pana repo checks)"
  )
endif()
set(_pubspec_version_re
    "(^|\n)version:[ \t]*([0-9]+\\.[0-9]+\\.[0-9]+)([ \t]+#[^\r\n]*)?[ \t]*(\r?\n|$)"
)
string(REGEX MATCHALL "${_pubspec_version_re}" _version_matches
              "${_pubspec_content}")
list(LENGTH _version_matches _version_count)
if(NOT _version_count EQUAL 1)
  message(
    FATAL_ERROR
      "Expected exactly one semantic 'version:' line in ${_pubspec_src}")
endif()
if(NOT _pubspec_content MATCHES "${_pubspec_version_re}")
  message(FATAL_ERROR "Failed to parse version in ${_pubspec_src}")
endif()
set(_pubspec_version "${CMAKE_MATCH_2}")
if(NOT _pubspec_version STREQUAL PROJECT_VERSION)
  message(
    FATAL_ERROR
      "${_pubspec_src} version is '${_pubspec_version}', "
      "expected ${PROJECT_VERSION} from CMakeLists.txt")
endif()

# ---- Verify dart/CHANGELOG.md top heading matches PROJECT_VERSION ----

set(_changelog_src "${_dart_dir}/CHANGELOG.md")
file(READ "${_changelog_src}" _changelog_content)
if(NOT _changelog_content MATCHES "(^|\n)##[ \t]+([^\r\n]+)")
  message(
    FATAL_ERROR
      "Could not find top level-2 heading (## ...) in ${_changelog_src}")
endif()
string(STRIP "${CMAKE_MATCH_2}" _first_heading)
string(REPLACE "." "\\." _escaped_version "${PROJECT_VERSION}")
if(NOT _first_heading MATCHES "^\\[?${_escaped_version}\\]?([ \t]+.*)?$")
  message(
    FATAL_ERROR
      "${_changelog_src} top heading is '${_first_heading}', "
      "expected ${PROJECT_VERSION} from CMakeLists.txt")
endif()

# ---- Verify dart/lib/src/abi_version.dart matches major.minor ----

set(_abi_file "${_dart_dir}/lib/src/abi_version.dart")
file(READ "${_abi_file}" _abi_content)
if(NOT _abi_content MATCHES
   "const[ \t]+int[ \t]+expectedAbiMajor[ \t]*=[ \t]*([0-9]+)[ \t]*;")
  message(FATAL_ERROR "Could not find expectedAbiMajor in ${_abi_file}")
endif()
set(_actual_major "${CMAKE_MATCH_1}")
if(NOT _abi_content MATCHES
   "const[ \t]+int[ \t]+expectedAbiMinor[ \t]*=[ \t]*([0-9]+)[ \t]*;")
  message(FATAL_ERROR "Could not find expectedAbiMinor in ${_abi_file}")
endif()
set(_actual_minor "${CMAKE_MATCH_1}")
if(NOT (_actual_major STREQUAL _major AND _actual_minor STREQUAL _minor))
  message(
    FATAL_ERROR
      "${_abi_file} expects ABI ${_actual_major}.${_actual_minor}, "
      "expected ${_major}.${_minor} from CMakeLists.txt")
endif()

# ---- Validate and base64-encode lob_standalone.wasm ----

if(NOT EXISTS "${_wasm_path}" OR IS_DIRECTORY "${_wasm_path}")
  message(FATAL_ERROR "WASM binary not found: ${_wasm_path}")
endif()
file(READ "${_wasm_path}" _wasm_magic LIMIT 4 HEX)
if(NOT _wasm_magic STREQUAL "0061736d")
  message(FATAL_ERROR "Invalid WebAssembly binary: ${_wasm_path}")
endif()

find_program(_base64_exe NAMES base64)
if(NOT _base64_exe)
  message(FATAL_ERROR "base64 executable was not found in PATH")
endif()
execute_process(
  COMMAND "${_base64_exe}"
  INPUT_FILE "${_wasm_path}"
  OUTPUT_VARIABLE _wasm_b64
  RESULT_VARIABLE _b64_rc)
if(NOT _b64_rc EQUAL 0)
  message(
    FATAL_ERROR
      "Failed to base64-encode ${_wasm_path} (exit status ${_b64_rc})")
endif()
string(REGEX REPLACE "[ \t\r\n]+" "" _wasm_b64 "${_wasm_b64}")
if(_wasm_b64 STREQUAL "")
  message(FATAL_ERROR "Empty base64 output for ${_wasm_path}")
endif()

# ---- Protect repository root, ancestors, and source trees ----

function(_resolve_path path out_var)
  get_filename_component(_cur "${path}" ABSOLUTE)
  set(_tail "")
  while(NOT EXISTS "${_cur}")
    get_filename_component(_parent "${_cur}" DIRECTORY)
    if(_parent STREQUAL _cur)
      break()
    endif()
    get_filename_component(_leaf "${_cur}" NAME)
    if(_tail STREQUAL "")
      set(_tail "${_leaf}")
    else()
      set(_tail "${_leaf}/${_tail}")
    endif()
    set(_cur "${_parent}")
  endwhile()
  get_filename_component(_real "${_cur}" REALPATH)
  if(NOT _tail STREQUAL "")
    if(_real MATCHES "/$")
      set(_real "${_real}${_tail}")
    else()
      set(_real "${_real}/${_tail}")
    endif()
  endif()
  set("${out_var}" "${_real}" PARENT_SCOPE)
endfunction()

get_filename_component(_resolved_root "${_repo_root}" REALPATH)
_resolve_path("${_out_dir}" _resolved_out)
get_filename_component(_resolved_out_parent "${_resolved_out}" DIRECTORY)
if(_resolved_out_parent STREQUAL _resolved_out)
  message(
    FATAL_ERROR
      "Refusing to stage into filesystem root: ${_resolved_out}")
endif()
if(_resolved_out STREQUAL _resolved_root)
  message(
    FATAL_ERROR
      "Refusing to stage into repository root: ${_resolved_out}")
endif()
string(FIND "${_resolved_root}/" "${_resolved_out}/" _ancestor_pos)
if(_ancestor_pos EQUAL 0)
  message(
    FATAL_ERROR
      "Refusing to stage into repository ancestor: ${_resolved_out}")
endif()
foreach(
  _rel
  IN
  ITEMS dart
        source
        include
        docs
        .git
        wasm
        python
        test
        .github
        cmake)
  get_filename_component(_protected "${_resolved_root}/${_rel}" REALPATH)
  if(_resolved_out STREQUAL _protected)
    message(
      FATAL_ERROR
        "Refusing to stage into protected directory: ${_resolved_out}")
  endif()
  string(FIND "${_resolved_out}/" "${_protected}/" _sub_pos)
  if(_sub_pos EQUAL 0)
    message(
      FATAL_ERROR
        "Refusing to stage into protected directory: ${_resolved_out}")
  endif()
endforeach()

# ---- Assemble self-contained Dart package ----

if((EXISTS "${_out_dir}" OR IS_SYMLINK "${_out_dir}")
   AND NOT IS_DIRECTORY "${_out_dir}")
  message(FATAL_ERROR "Refusing to overwrite non-directory path: ${_out_dir}")
endif()
file(REMOVE_RECURSE "${_out_dir}")
file(MAKE_DIRECTORY "${_out_dir}")

configure_file("${_pubspec_src}" "${_out_dir}/pubspec.yaml" COPYONLY)
configure_file("${_repo_root}/COPYING.md" "${_out_dir}/LICENSE" COPYONLY)
foreach(_name IN ITEMS README.md CHANGELOG.md analysis_options.yaml .pubignore)
  configure_file("${_dart_dir}/${_name}" "${_out_dir}/${_name}" COPYONLY)
endforeach()

foreach(_dir IN ITEMS hook lib test)
  file(COPY "${_dart_dir}/${_dir}" DESTINATION "${_out_dir}")
endforeach()
if(IS_DIRECTORY "${_dart_dir}/example")
  file(COPY "${_dart_dir}/example" DESTINATION "${_out_dir}")
endif()

file(
  WRITE "${_out_dir}/lib/src/wasm_bytes.dart"
  "// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

/// Base64-encoded standalone `lob_standalone.wasm` binary populated by
/// `cmake/stage-dart.cmake`.
const String lobWasmBase64 =
    '${_wasm_b64}';

// This file is part of lob.
//
// lob is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// lob is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// lob. If not, see <https://www.gnu.org/licenses/>.
")

# ---- Native C++ sources and generated headers for hook/build.dart ----

file(GLOB _native_sources "${_repo_root}/source/*.cpp"
     "${_repo_root}/source/*.hpp")
file(MAKE_DIRECTORY "${_out_dir}/native/source")
file(COPY ${_native_sources} DESTINATION "${_out_dir}/native/source")

configure_file("${_repo_root}/include/lob/lob.h"
               "${_out_dir}/native/include/lob/lob.h" COPYONLY)

configure_file("${_repo_root}/source/version.hpp.in"
               "${_out_dir}/native/generated/version.hpp" @ONLY)

file(
  WRITE "${_out_dir}/native/generated/lob/lob_export.hpp"
  "// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LOB_EXPORT_HPP
#define LOB_EXPORT_HPP

#ifdef LOB_STATIC_DEFINE
#  define LOB_EXPORT
#  define LOB_NO_EXPORT
#else
#  if defined(_WIN32) || defined(__CYGWIN__)
#    ifdef LOB_BUILDING_DLL
#      define LOB_EXPORT __declspec(dllexport)
#    else
#      define LOB_EXPORT __declspec(dllimport)
#    endif
#    define LOB_NO_EXPORT
#  elif (defined(__GNUC__) && __GNUC__ >= 4) || defined(__clang__)
#    define LOB_EXPORT __attribute__((visibility(\"default\")))
#    define LOB_NO_EXPORT __attribute__((visibility(\"hidden\")))
#  else
#    define LOB_EXPORT
#    define LOB_NO_EXPORT
#  endif
#endif

#endif  // LOB_EXPORT_HPP
")

# This file is part of lob.
#
# lob is free software: you can redistribute it and/or modify it under the
# terms of the GNU General Public License as published by the Free Software
# Foundation, either version 3 of the License, or (at your option) any later
# version.
#
# lob is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
# A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with
# lob. If not, see <https://www.gnu.org/licenses/>.
