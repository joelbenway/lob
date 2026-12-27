# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

add_executable(lob_wasm wasm.cpp)
target_link_libraries(lob_wasm PRIVATE lob::lob)
target_compile_features(lob_wasm PRIVATE cxx_std_14)

if(EMSCRIPTEN)
  set_target_properties(
    lob_wasm
    PROPERTIES SUFFIX ".mjs"
               OUTPUT_NAME lob
               RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

  file(STRINGS "${PROJECT_SOURCE_DIR}/include/lob/lob.h" _lob_export_lines
       REGEX "^LOB_EXPORT")
  set(_lob_exports "")
  foreach(_line IN LISTS _lob_export_lines)
    string(REGEX MATCHALL "Lob[A-Za-z0-9_]+\\(" _names "${_line}")
    foreach(_name IN LISTS _names)
      string(REGEX REPLACE "\\(" "" _name "${_name}")
      list(APPEND _lob_exports "_${_name}")
    endforeach()
  endforeach()
  list(
    APPEND
    _lob_exports
    _malloc
    _free
    _LobWasmWindPointSize
    _LobWasmOutputSize
    _LobWasmOutputsToDoubles)
  list(JOIN _lob_exports "," _lob_exports_list)
  target_link_options(lob_wasm PRIVATE
                      "-sEXPORTED_FUNCTIONS=${_lob_exports_list}")

  add_executable(lob_wasm_standalone wasm.cpp)
  target_link_libraries(lob_wasm_standalone PRIVATE lob::lob)
  target_compile_features(lob_wasm_standalone PRIVATE cxx_std_14)
  target_compile_options(lob_wasm_standalone PRIVATE -fno-exceptions)
  set_target_properties(
    lob_wasm_standalone
    PROPERTIES SUFFIX ".wasm"
               OUTPUT_NAME lob_standalone
               RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
  target_link_options(
    lob_wasm_standalone
    PRIVATE
    --no-entry
    -Wno-unused-command-line-argument
    -sSTANDALONE_WASM=1
    -sALLOW_MEMORY_GROWTH=1
    "-sEXPORTED_FUNCTIONS=${_lob_exports_list}")

  add_custom_target(
    lob_loblab ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/loblab"
    COMMAND
      ${CMAKE_COMMAND} -E copy_if_different
      "${PROJECT_SOURCE_DIR}/example/loblab/index.html"
      "${PROJECT_SOURCE_DIR}/example/loblab/style.css"
      "${PROJECT_SOURCE_DIR}/example/loblab/app.mjs"
      "${PROJECT_SOURCE_DIR}/example/loblab/format.mjs"
      "${PROJECT_SOURCE_DIR}/example/loblab/inputs.mjs"
      "${PROJECT_SOURCE_DIR}/example/loblab/plot.mjs"
      "${CMAKE_BINARY_DIR}/index.mjs" "${CMAKE_BINARY_DIR}/lob.mjs"
      "${CMAKE_BINARY_DIR}/lob.wasm" "${CMAKE_BINARY_DIR}/loblab"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/solver"
    COMMAND
      ${CMAKE_COMMAND} -E copy_directory
      "${CMAKE_BINARY_DIR}/loblab" "${CMAKE_BINARY_DIR}/solver"
    DEPENDS lob_wasm
    COMMENT "Assembling the browser loblab example")

  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/package.json.in"
                 "${CMAKE_BINARY_DIR}/package.json" @ONLY)
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/index.mjs"
                 "${CMAKE_BINARY_DIR}/index.mjs" COPYONLY)
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/index.d.ts"
                 "${CMAKE_BINARY_DIR}/index.d.ts" COPYONLY)
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/lob.d.ts"
                 "${CMAKE_BINARY_DIR}/lob.d.ts" COPYONLY)
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/README.md"
                 "${CMAKE_BINARY_DIR}/README.md" COPYONLY)
  configure_file("${PROJECT_SOURCE_DIR}/COPYING.md"
                 "${CMAKE_BINARY_DIR}/COPYING.md" COPYONLY)
endif()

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
