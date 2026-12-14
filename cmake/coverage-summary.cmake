# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

# Format an LCOV 2.x tracefile (with MC/DC records) into a Markdown summary.
#
# Usage:
#   cmake -DCOVERAGE_INFO=build/coverage/coverage.info \
#         [-DSOURCE_ROOT=.] \
#         [-DSUMMARY_FILE=$GITHUB_STEP_SUMMARY] \
#         [-DREQUIRE_FULL_MCDC=ON] \
#         [-DREQUIRE_FULL_LINES=ON] \
#         -P cmake/coverage-summary.cmake

cmake_minimum_required(VERSION 3.14)

if(NOT DEFINED COVERAGE_INFO OR COVERAGE_INFO STREQUAL "")
  message(FATAL_ERROR "COVERAGE_INFO must be defined")
endif()

get_filename_component(_info_path "${COVERAGE_INFO}" ABSOLUTE)
if(NOT EXISTS "${_info_path}" OR IS_DIRECTORY "${_info_path}")
  message(FATAL_ERROR "Coverage tracefile not found: ${_info_path}")
endif()

set(_root_prefix "")
if(DEFINED SOURCE_ROOT AND NOT SOURCE_ROOT STREQUAL "")
  get_filename_component(_resolved_root "${SOURCE_ROOT}" REALPATH)
  if(NOT _resolved_root MATCHES "/$")
    set(_root_prefix "${_resolved_root}/")
  else()
    set(_root_prefix "${_resolved_root}")
  endif()
endif()

function(_fmt_pct hit total out_var)
  if(total EQUAL 0)
    set("${out_var}" "-" PARENT_SCOPE)
    return()
  endif()
  math(EXPR _tenths "(${hit} * 1000 + (${total} / 2)) / ${total}")
  math(EXPR _whole "${_tenths} / 10")
  math(EXPR _frac "${_tenths} % 10")
  set("${out_var}" "${_whole}.${_frac}% (${hit}/${total})" PARENT_SCOPE)
endfunction()

file(
  STRINGS "${_info_path}" _records
  REGEX "^(SF:|LF:|LH:|BRF:|BRH:|MCF:|MCH:|MCDC:|end_of_record)")

set(_file_count 0)
set(_total_lf 0)
set(_total_lh 0)
set(_total_brf 0)
set(_total_brh 0)
set(_total_mcf 0)
set(_total_mch 0)
set(_sort_keys "")

set(_in_file FALSE)
set(_cur_path "")
set(_cur_lf 0)
set(_cur_lh 0)
set(_cur_brf 0)
set(_cur_brh 0)
set(_cur_mcf 0)
set(_cur_mch 0)
set(_cur_uncovered "")

foreach(_line IN LISTS _records)
  if(_line MATCHES "^SF:(.+)$")
    set(_in_file TRUE)
    set(_cur_path "${CMAKE_MATCH_1}")
    if(NOT _root_prefix STREQUAL "")
      string(FIND "${_cur_path}" "${_root_prefix}" _pos)
      if(_pos EQUAL 0)
        string(LENGTH "${_root_prefix}" _plen)
        string(SUBSTRING "${_cur_path}" "${_plen}" -1 _cur_path)
      endif()
    endif()
    set(_cur_lf 0)
    set(_cur_lh 0)
    set(_cur_brf 0)
    set(_cur_brh 0)
    set(_cur_mcf 0)
    set(_cur_mch 0)
    set(_cur_uncovered "")
  elseif(_in_file AND _line MATCHES "^LF:([0-9]+)$")
    set(_cur_lf "${CMAKE_MATCH_1}")
  elseif(_in_file AND _line MATCHES "^LH:([0-9]+)$")
    set(_cur_lh "${CMAKE_MATCH_1}")
  elseif(_in_file AND _line MATCHES "^BRF:([0-9]+)$")
    set(_cur_brf "${CMAKE_MATCH_1}")
  elseif(_in_file AND _line MATCHES "^BRH:([0-9]+)$")
    set(_cur_brh "${CMAKE_MATCH_1}")
  elseif(_in_file AND _line MATCHES "^MCF:([0-9]+)$")
    set(_cur_mcf "${CMAKE_MATCH_1}")
  elseif(_in_file AND _line MATCHES "^MCH:([0-9]+)$")
    set(_cur_mch "${CMAKE_MATCH_1}")
  elseif(_in_file
         AND _line MATCHES
             "^MCDC:([0-9]+),([0-9]+),([tf]),([0-9]+),([0-9]+),(.*)$")
    set(_mc_line "${CMAKE_MATCH_1}")
    set(_mc_size "${CMAKE_MATCH_2}")
    set(_mc_sense "${CMAKE_MATCH_3}")
    set(_mc_cov "${CMAKE_MATCH_4}")
    set(_mc_term "${CMAKE_MATCH_5}")
    set(_mc_expr "${CMAKE_MATCH_6}")
    if(_mc_cov EQUAL 0)
      if(NOT _mc_expr STREQUAL "" AND NOT _mc_expr MATCHES "^[0-9]+$")
        string(
          APPEND
          _cur_uncovered
          "  - line ${_mc_line}: term ${_mc_term}/${_mc_size} = ${_mc_sense} (${_mc_expr})\n"
        )
      else()
        string(
          APPEND
          _cur_uncovered
          "  - line ${_mc_line}: term ${_mc_term}/${_mc_size} = ${_mc_sense}\n")
      endif()
    endif()
  elseif(_in_file AND _line STREQUAL "end_of_record")
    math(EXPR _file_count "${_file_count} + 1")
    math(EXPR _total_lf "${_total_lf} + ${_cur_lf}")
    math(EXPR _total_lh "${_total_lh} + ${_cur_lh}")
    math(EXPR _total_brf "${_total_brf} + ${_cur_brf}")
    math(EXPR _total_brh "${_total_brh} + ${_cur_brh}")
    math(EXPR _total_mcf "${_total_mcf} + ${_cur_mcf}")
    math(EXPR _total_mch "${_total_mch} + ${_cur_mch}")
    math(EXPR _cur_missed "${_cur_mcf} - ${_cur_mch}")

    _fmt_pct("${_cur_lh}" "${_cur_lf}" _line_str)
    _fmt_pct("${_cur_brh}" "${_cur_brf}" _br_str)
    _fmt_pct("${_cur_mch}" "${_cur_mcf}" _mc_str)

    set(_row_${_file_count}
        "| `${_cur_path}` | ${_line_str} | ${_br_str} | ${_mc_str} | ${_cur_missed} |"
    )
    set(_path_${_file_count} "${_cur_path}")
    set(_missed_${_file_count} "${_cur_missed}")
    set(_uncov_${_file_count} "${_cur_uncovered}")

    if(_cur_missed GREATER 99999999)
      set(_inv_missed 0)
    else()
      math(EXPR _inv_missed "99999999 - ${_cur_missed}")
    endif()
    string(LENGTH "${_inv_missed}" _inv_len)
    while(_inv_len LESS 8)
      set(_inv_missed "0${_inv_missed}")
      math(EXPR _inv_len "${_inv_len} + 1")
    endwhile()
    list(APPEND _sort_keys "${_inv_missed}|${_cur_path}|${_file_count}")
    set(_in_file FALSE)
  endif()
endforeach()

if(_file_count EQUAL 0)
  message(
    FATAL_ERROR "No source file records (SF:) found in ${_info_path}")
endif()

list(SORT _sort_keys)

_fmt_pct("${_total_lh}" "${_total_lf}" _tot_line_str)
_fmt_pct("${_total_brh}" "${_total_brf}" _tot_br_str)
_fmt_pct("${_total_mch}" "${_total_mcf}" _tot_mc_str)
math(EXPR _total_missed "${_total_mcf} - ${_total_mch}")

set(_md "## Coverage Summary (MC/DC)\n\n")
string(
  APPEND
  _md
  "- **Lines:** ${_tot_line_str}\n"
  "- **Branches:** ${_tot_br_str}\n"
  "- **MC/DC:** ${_tot_mc_str} (${_total_missed} uncovered)\n\n"
  "| File | Lines | Branches | MC/DC | Uncovered MC/DC |\n"
  "|---|---:|---:|---:|---:|\n")

set(_details_body "")
foreach(_key IN LISTS _sort_keys)
  string(REGEX REPLACE "^[^|]+\\|[^|]+\\|([0-9]+)$" "\\1" _idx "${_key}")
  string(APPEND _md "${_row_${_idx}}\n")
  if(_missed_${_idx} GREATER 0)
    string(
      APPEND
      _details_body
      "- **`${_path_${_idx}}`** (${_missed_${_idx}} uncovered)\n"
      "${_uncov_${_idx}}")
  endif()
endforeach()

string(
  APPEND
  _md
  "| **Total** | **${_tot_line_str}** | **${_tot_br_str}** | **${_tot_mc_str}** | **${_total_missed}** |\n"
)

if(_total_missed GREATER 0)
  string(
    APPEND
    _md
    "\n<details>\n<summary>Uncovered MC/DC conditions (${_total_missed})</summary>\n\n"
    "${_details_body}\n</details>\n")
endif()

if(DEFINED SUMMARY_FILE AND NOT SUMMARY_FILE STREQUAL "")
  file(APPEND "${SUMMARY_FILE}" "${_md}")
  message(
    STATUS
      "Wrote MC/DC coverage summary to ${SUMMARY_FILE}: "
      "Lines ${_tot_line_str}, Branches ${_tot_br_str}, MC/DC ${_tot_mc_str}")
else()
  message("${_md}")
endif()

if(REQUIRE_FULL_MCDC)
  if(_total_mcf EQUAL 0)
    message(
      FATAL_ERROR
        "MC/DC gate failed: no MC/DC conditions found (MCF=0) in ${_info_path}"
    )
  endif()
  if(_total_missed GREATER 0)
    message(
      FATAL_ERROR
        "MC/DC gate failed: ${_total_missed} uncovered MC/DC condition(s) (${_tot_mc_str}):\n${_details_body}"
    )
  endif()
endif()

if(REQUIRE_FULL_LINES)
  math(EXPR _total_missed_lines "${_total_lf} - ${_total_lh}")
  if(_total_lf EQUAL 0 OR _total_missed_lines GREATER 0)
    message(FATAL_ERROR "Line coverage gate failed: ${_tot_line_str}")
  endif()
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
