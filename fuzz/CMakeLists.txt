# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

set(FUZZ_DURATION
    "60"
    CACHE STRING "Duration in seconds for live fuzz targets")
set(FUZZ_TIMEOUT
    "5"
    CACHE STRING "Per-input timeout in seconds for live fuzz targets")
set(FUZZ_REPLAY_TIMEOUT
    "10"
    CACHE STRING "Per-input timeout in seconds for fuzz-replay")
set(FUZZ_WORK_DIR
    "${PROJECT_BINARY_DIR}/fuzz-work"
    CACHE PATH "Scratch working directory for local/CI fuzzing")
set(FUZZ_CACHE_DIR
    "${PROJECT_BINARY_DIR}/fuzz-cache"
    CACHE PATH "Cached corpus directory for merged fuzz corpora")

set(_fuzz_script "${PROJECT_SOURCE_DIR}/cmake/fuzz-run.cmake")

function(add_lob_fuzz_target exe_target slug corpus_name)
  add_executable("${exe_target}" "${exe_target}.cpp")
  target_link_libraries("${exe_target}" PRIVATE lob::lob)
  target_compile_features("${exe_target}" PRIVATE cxx_std_14)
  target_link_options("${exe_target}" PRIVATE
                      -fsanitize=fuzzer,address,undefined)

  add_custom_target(
    "fuzz-${slug}"
    COMMAND
      "${CMAKE_COMMAND}" -DMODE=fuzz "-DFUZZ_EXE=$<TARGET_FILE:${exe_target}>"
      "-DSEED_DIR=${PROJECT_SOURCE_DIR}/fuzz/corpus/${corpus_name}"
      "-DWORK_DIR=${FUZZ_WORK_DIR}/${corpus_name}"
      "-DCACHE_DIR=${FUZZ_CACHE_DIR}/${corpus_name}"
      "-DFUZZ_DURATION=${FUZZ_DURATION}" "-DFUZZ_TIMEOUT=${FUZZ_TIMEOUT}" -P
      "${_fuzz_script}"
    DEPENDS "${exe_target}"
    COMMENT "Running ${exe_target} live fuzzing session"
    USES_TERMINAL
    VERBATIM)

  add_custom_target(
    "fuzz-merge-${slug}"
    COMMAND
      "${CMAKE_COMMAND}" -DMODE=merge "-DFUZZ_EXE=$<TARGET_FILE:${exe_target}>"
      "-DWORK_DIR=${FUZZ_WORK_DIR}/${corpus_name}"
      "-DCACHE_DIR=${FUZZ_CACHE_DIR}/${corpus_name}" -P "${_fuzz_script}"
    DEPENDS "${exe_target}"
    COMMENT "Minimizing ${exe_target} working corpus into cache"
    USES_TERMINAL
    VERBATIM)
endfunction()

add_lob_fuzz_target(fuzz_builder_config builder-config builder_config)
add_lob_fuzz_target(fuzz_builder_tables builder-tables builder_tables)

add_custom_target(
  fuzz-replay
  COMMAND
    "${CMAKE_COMMAND}" -DMODE=replay
    "-DFUZZ_EXE=$<TARGET_FILE:fuzz_builder_config>"
    "-DSEED_DIR=${PROJECT_SOURCE_DIR}/fuzz/corpus/builder_config"
    "-DFUZZ_REPLAY_TIMEOUT=${FUZZ_REPLAY_TIMEOUT}" -P "${_fuzz_script}"
  COMMAND
    "${CMAKE_COMMAND}" -DMODE=replay
    "-DFUZZ_EXE=$<TARGET_FILE:fuzz_builder_tables>"
    "-DSEED_DIR=${PROJECT_SOURCE_DIR}/fuzz/corpus/builder_tables"
    "-DFUZZ_REPLAY_TIMEOUT=${FUZZ_REPLAY_TIMEOUT}" -P "${_fuzz_script}"
  DEPENDS fuzz_builder_config fuzz_builder_tables
  COMMENT "Replaying committed fuzz seed and regression corpora"
  USES_TERMINAL
  VERBATIM)

add_custom_target(
  fuzz
  DEPENDS fuzz-builder-config fuzz-builder-tables
  COMMENT "Completed all live fuzzing targets")

add_folders(Fuzz)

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
