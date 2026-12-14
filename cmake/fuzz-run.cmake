# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

cmake_minimum_required(VERSION 3.14)

if(NOT DEFINED MODE)
  message(FATAL_ERROR "MODE must be defined (replay, fuzz, or merge)")
endif()
if(NOT DEFINED FUZZ_EXE OR NOT EXISTS "${FUZZ_EXE}")
  message(FATAL_ERROR "FUZZ_EXE not found: '${FUZZ_EXE}'")
endif()

if(NOT DEFINED ENV{ASAN_OPTIONS} OR "$ENV{ASAN_OPTIONS}" STREQUAL "")
  set(ENV{ASAN_OPTIONS}
      "detect_leaks=1:detect_stack_use_after_return=1:abort_on_error=1")
endif()
if(NOT DEFINED ENV{UBSAN_OPTIONS} OR "$ENV{UBSAN_OPTIONS}" STREQUAL "")
  set(ENV{UBSAN_OPTIONS} "print_stacktrace=1:halt_on_error=1")
endif()

function(resolve_positive_int var_name env_name default_val out_var)
  set(val "${default_val}")
  if(DEFINED ENV{${env_name}} AND NOT "$ENV{${env_name}}" STREQUAL "")
    set(val "$ENV{${env_name}}")
  elseif(DEFINED "${var_name}" AND NOT "${${var_name}}" STREQUAL "")
    set(val "${${var_name}}")
  endif()
  if(NOT val MATCHES "^[1-9][0-9]*$")
    message(
      FATAL_ERROR
        "${env_name}/${var_name} must be a positive integer, got: '${val}'")
  endif()
  set("${out_var}" "${val}" PARENT_SCOPE)
endfunction()

if(MODE STREQUAL "replay")
  if(NOT DEFINED SEED_DIR OR NOT IS_DIRECTORY "${SEED_DIR}")
    message(FATAL_ERROR "SEED_DIR does not exist: '${SEED_DIR}'")
  endif()
  resolve_positive_int(FUZZ_REPLAY_TIMEOUT FUZZ_REPLAY_TIMEOUT "10"
                       timeout_seconds)
  file(GLOB seed_files LIST_DIRECTORIES false "${SEED_DIR}/*")
  list(LENGTH seed_files seed_count)
  if(seed_count EQUAL 0)
    message(FATAL_ERROR "No seed corpus files found in ${SEED_DIR}")
  endif()
  list(SORT seed_files)
  execute_process(
    COMMAND "${FUZZ_EXE}" -runs=0 "-timeout=${timeout_seconds}" ${seed_files}
    RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "Fuzz replay failed for ${FUZZ_EXE} (exit ${result})")
  endif()
elseif(MODE STREQUAL "fuzz")
  if(NOT DEFINED SEED_DIR OR NOT IS_DIRECTORY "${SEED_DIR}")
    message(FATAL_ERROR "SEED_DIR does not exist: '${SEED_DIR}'")
  endif()
  if(NOT DEFINED WORK_DIR OR "${WORK_DIR}" STREQUAL "")
    message(FATAL_ERROR "WORK_DIR must be defined for MODE=fuzz")
  endif()
  resolve_positive_int(FUZZ_DURATION FUZZ_DURATION "60" duration_seconds)
  resolve_positive_int(FUZZ_TIMEOUT FUZZ_TIMEOUT "5" timeout_seconds)

  set(working_corpus "${WORK_DIR}/working_corpus")
  set(artifacts "${WORK_DIR}/artifacts")
  file(MAKE_DIRECTORY "${working_corpus}" "${artifacts}")

  if(DEFINED CACHE_DIR AND IS_DIRECTORY "${CACHE_DIR}")
    file(GLOB cached_files LIST_DIRECTORIES false "${CACHE_DIR}/*")
    if(cached_files)
      file(COPY ${cached_files} DESTINATION "${working_corpus}")
    endif()
  endif()

  file(GLOB seed_files LIST_DIRECTORIES false "${SEED_DIR}/*")
  list(LENGTH seed_files seed_count)
  if(seed_count EQUAL 0)
    message(FATAL_ERROR "No seed corpus files found in ${SEED_DIR}")
  endif()
  file(COPY ${seed_files} DESTINATION "${working_corpus}")

  execute_process(
    COMMAND
      "${FUZZ_EXE}" "${working_corpus}" "-max_total_time=${duration_seconds}"
      "-timeout=${timeout_seconds}" "-artifact_prefix=${artifacts}/"
      -print_final_stats=1
    RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "Fuzzing failed for ${FUZZ_EXE} (exit ${result})")
  endif()
elseif(MODE STREQUAL "merge")
  if(NOT DEFINED WORK_DIR OR "${WORK_DIR}" STREQUAL "")
    message(FATAL_ERROR "WORK_DIR must be defined for MODE=merge")
  endif()
  if(NOT DEFINED CACHE_DIR OR "${CACHE_DIR}" STREQUAL "")
    message(FATAL_ERROR "CACHE_DIR must be defined for MODE=merge")
  endif()
  set(working_corpus "${WORK_DIR}/working_corpus")
  set(merged_corpus "${WORK_DIR}/merged_corpus")
  if(NOT IS_DIRECTORY "${working_corpus}")
    message(FATAL_ERROR "Working corpus does not exist: '${working_corpus}'")
  endif()
  file(REMOVE_RECURSE "${merged_corpus}")
  file(MAKE_DIRECTORY "${merged_corpus}")
  execute_process(
    COMMAND "${FUZZ_EXE}" -merge=1 "${merged_corpus}" "${working_corpus}"
    RESULT_VARIABLE result)
  if(NOT result EQUAL 0)
    message(
      FATAL_ERROR "Fuzz corpus merge failed for ${FUZZ_EXE} (exit ${result})")
  endif()
  file(REMOVE_RECURSE "${CACHE_DIR}")
  file(MAKE_DIRECTORY "${CACHE_DIR}")
  file(GLOB merged_files LIST_DIRECTORIES false "${merged_corpus}/*")
  if(merged_files)
    file(COPY ${merged_files} DESTINATION "${CACHE_DIR}")
  endif()
else()
  message(FATAL_ERROR "Unsupported MODE: '${MODE}' (expected replay, fuzz, or merge)")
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
