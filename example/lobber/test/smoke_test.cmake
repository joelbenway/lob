# Copyright (c) 2025  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

get_filename_component(FIXTURE_STEM "${FIXTURE}" NAME_WE)
set(NO_WIND_TEMP "no_wind_${FIXTURE_STEM}_temp.json")
set(LATERAL_OFFSET_TEMP "lateral_offset_${FIXTURE_STEM}_temp.json")

# --version
execute_process(
  COMMAND "${LOBBER}" --version
  RESULT_VARIABLE RES
  OUTPUT_VARIABLE OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT RES EQUAL 0)
  message(FATAL_ERROR "--version exited ${RES}")
endif()
string(REGEX MATCH "Lobber version:" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--version missing 'Lobber version:'")
endif()
string(REGEX MATCH "Lob version:" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--version missing 'Lob version:'")
endif()
message(STATUS "PASS: --version")

# --help
execute_process(
  COMMAND "${LOBBER}" --help
  RESULT_VARIABLE RES
  OUTPUT_VARIABLE OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT RES EQUAL 0)
  message(FATAL_ERROR "--help exited ${RES}")
endif()
string(REGEX MATCH "Usage:" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--help missing 'Usage:'")
endif()
message(STATUS "PASS: --help")

# --json with fixture
execute_process(
  COMMAND "${LOBBER}" --json
  INPUT_FILE "${FIXTURE}"
  RESULT_VARIABLE RES
  OUTPUT_VARIABLE OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT RES EQUAL 0)
  message(FATAL_ERROR "--json exited ${RES}")
endif()
string(REGEX MATCH "^\\[.*\\]$" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--json output not a JSON array")
endif()
foreach(
  FIELD
  range velocity mach energy elevation
  deflection time_of_flight)
  string(REGEX MATCH "\"${FIELD}\"" FOUND "${OUT}")
  if(NOT FOUND)
    message(FATAL_ERROR "--json output missing field '${FIELD}'")
  endif()
endforeach()
file(READ "${FIXTURE}" FIXTURE_CONTENT)
string(FIND "${FIXTURE_CONTENT}" "WindProfile" HAS_WIND)
if(NOT HAS_WIND EQUAL -1)
  string(REPLACE "\"WindProfile\"" "\"DisabledWindProfile\"" NO_WIND_JSON "${FIXTURE_CONTENT}")
  file(WRITE "${NO_WIND_TEMP}" "${NO_WIND_JSON}")
  execute_process(
    COMMAND "${LOBBER}" --json
    INPUT_FILE "${NO_WIND_TEMP}"
    RESULT_VARIABLE NO_WIND_RES
    OUTPUT_VARIABLE NO_WIND_OUT
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  file(REMOVE "${NO_WIND_TEMP}")
  if(NOT NO_WIND_RES EQUAL 0)
    message(FATAL_ERROR "no-wind solve exited ${NO_WIND_RES}")
  endif()
  if("${OUT}" STREQUAL "${NO_WIND_OUT}")
    message(FATAL_ERROR "WindProfile had no effect on trajectory output")
  endif()
endif()
message(STATUS "PASS: --json")

# --json with optic lateral offset and fractional initial velocity
file(WRITE "${LATERAL_OFFSET_TEMP}" "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2700.5,\"OpticHeightInches\":1.5,\"OpticLateralOffsetInches\":1.5,\"ZeroDistanceYds\":100,\"Ranges\":[0,100]}")
execute_process(
  COMMAND "${LOBBER}" --json
  INPUT_FILE "${LATERAL_OFFSET_TEMP}"
  RESULT_VARIABLE LAT_RES
  OUTPUT_VARIABLE LAT_OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
file(REMOVE "${LATERAL_OFFSET_TEMP}")
if(NOT LAT_RES EQUAL 0)
  message(FATAL_ERROR "lateral offset solve exited ${LAT_RES}")
endif()
string(REGEX MATCH "\"deflection\":[ ]*-1\\.5" FOUND_LAT "${LAT_OUT}")
if(NOT FOUND_LAT)
  message(FATAL_ERROR "lateral offset expected deflection -1.5 at range 0, got ${LAT_OUT}")
endif()
string(REGEX MATCH "\"velocity\":[ ]*2700\\.5([^0-9.]|$)" FOUND_VEL "${LAT_OUT}")
if(NOT FOUND_VEL)
  message(FATAL_ERROR "expected fractional velocity 2700.5 at range 0, got ${LAT_OUT}")
endif()
string(REGEX MATCH "\"mach\":[ ]*[1-9][0-9]*\\.[0-9]+" FOUND_MACH "${LAT_OUT}")
if(NOT FOUND_MACH)
  message(FATAL_ERROR "expected positive mach at range 0, got ${LAT_OUT}")
endif()
message(STATUS "PASS: optic lateral offset and fractional velocity")

function(assert_lobber_ranges json_output expected_ranges context_label)
  string(REGEX MATCH "^\\[.*\\]$" is_json_array "${json_output}")
  if(NOT is_json_array)
    message(FATAL_ERROR "${context_label} expected JSON array, got: ${json_output}")
  endif()
  string(REGEX MATCHALL "\"range\":[ ]*[0-9]+" range_matches "${json_output}")
  set(actual_ranges "")
  foreach(entry IN LISTS range_matches)
    string(REGEX REPLACE "\"range\":[ ]*" "" range_val "${entry}")
    list(APPEND actual_ranges "${range_val}")
  endforeach()
  if(NOT "${actual_ranges}" STREQUAL "${expected_ranges}")
    message(
      FATAL_ERROR
        "${context_label} expected ranges [${expected_ranges}], got [${actual_ranges}]: ${json_output}"
    )
  endif()
endfunction()

# --json bridge fixes: fractional SpanRanges deduplication, WindHeadingDeg, negative Twist, paired ZeroAngleMOA + ZeroDistanceYds
set(BRIDGE_FIX_TEMP "bridge_fix_${FIXTURE_STEM}_temp.json")
file(WRITE "${BRIDGE_FIX_TEMP}" "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"MassGrains\":168,\"InitialVelocityFps\":2700,\"DiameterInch\":0.308,\"LengthInch\":1.24,\"TwistInchesPerTurn\":-10,\"OpticHeightInches\":1.5,\"OpticLateralOffsetInches\":1.5,\"ZeroAngleMOA\":3.5,\"ZeroDistanceYds\":100,\"WindSpeedMph\":10,\"WindHeadingDeg\":90,\"MaxYds\":100.1,\"StepYds\":100}")
execute_process(
  COMMAND "${LOBBER}" --json
  INPUT_FILE "${BRIDGE_FIX_TEMP}"
  RESULT_VARIABLE BF_RES
  OUTPUT_VARIABLE BF_OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
file(REMOVE "${BRIDGE_FIX_TEMP}")
if(NOT BF_RES EQUAL 0)
  message(FATAL_ERROR "bridge fix solve exited ${BF_RES}")
endif()
assert_lobber_ranges("${BF_OUT}" "0;300" "fractional MaxYds solve")

# --json explicit ranges rounding collision deduplication and decreasing rejection
set(COLLIDE_TEMP "collide_${FIXTURE_STEM}_temp.json")
file(WRITE "${COLLIDE_TEMP}" "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2700,\"ZeroDistanceYds\":100,\"Ranges\":[0,100.5,100.75]}")
execute_process(
  COMMAND "${LOBBER}" --json
  INPUT_FILE "${COLLIDE_TEMP}"
  RESULT_VARIABLE COL_RES
  OUTPUT_VARIABLE COL_OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
file(REMOVE "${COLLIDE_TEMP}")
if(NOT COL_RES EQUAL 0)
  message(FATAL_ERROR "explicit rounding collision solve exited ${COL_RES}")
endif()
assert_lobber_ranges("${COL_OUT}" "0;302" "explicit rounding collision")

# --json velocityFps alias: a non-positive InitialVelocityFps falls back
set(VEL_ALIAS_TEMP "vel_alias_${FIXTURE_STEM}_temp.json")
file(WRITE "${VEL_ALIAS_TEMP}" "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":0,\"velocityFps\":2700,\"ZeroDistanceYds\":100,\"Ranges\":[0,100]}")
execute_process(
  COMMAND "${LOBBER}" --json
  INPUT_FILE "${VEL_ALIAS_TEMP}"
  RESULT_VARIABLE VA_RES
  OUTPUT_VARIABLE VA_OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
file(REMOVE "${VEL_ALIAS_TEMP}")
if(NOT VA_RES EQUAL 0)
  message(FATAL_ERROR "velocityFps alias solve exited ${VA_RES}")
endif()
assert_lobber_ranges("${VA_OUT}" "0;300" "velocityFps alias")

set(DECREASING_TEMP "decreasing_${FIXTURE_STEM}_temp.json")
file(WRITE "${DECREASING_TEMP}" "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2700,\"ZeroDistanceYds\":100,\"Ranges\":[100,50]}")
execute_process(
  COMMAND "${LOBBER}" --json
  INPUT_FILE "${DECREASING_TEMP}"
  RESULT_VARIABLE DEC_RES
  OUTPUT_VARIABLE DEC_OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
file(REMOVE "${DECREASING_TEMP}")
if(DEC_RES EQUAL 0)
  message(FATAL_ERROR "decreasing explicit ranges should have failed, got: ${DEC_OUT}")
endif()
message(STATUS "PASS: lobber JSON bridge fixes")

# --json wind origin vs legacy heading sign semantics
function(assert_lobber_wind_sign json_payload expected_sign context_label)
  set(wind_temp "wind_sign_${FIXTURE_STEM}_temp.json")
  file(WRITE "${wind_temp}" "${json_payload}")
  execute_process(
    COMMAND "${LOBBER}" --json
    INPUT_FILE "${wind_temp}"
    RESULT_VARIABLE wind_res
    OUTPUT_VARIABLE wind_out
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  file(REMOVE "${wind_temp}")
  if(NOT wind_res EQUAL 0)
    message(FATAL_ERROR "${context_label} exited ${wind_res}")
  endif()
  if("${expected_sign}" STREQUAL "neg")
    string(REGEX MATCH "\"deflection\":[ ]*-[0-9]" found_sign "${wind_out}")
  else()
    string(REGEX MATCH "\"deflection\":[ ]*[1-9][0-9]*\\.|\"deflection\":[ ]*0\\.[0-9]*[1-9]" found_sign "${wind_out}")
  endif()
  if(NOT found_sign)
    message(FATAL_ERROR "${context_label} expected ${expected_sign} deflection, got: ${wind_out}")
  endif()
endfunction()

assert_lobber_wind_sign(
  "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2700,\"ZeroDistanceYds\":100,\"WindProfile\":[{\"range_ft\":0,\"origin_deg\":90,\"speed_mph\":10}],\"Ranges\":[500]}"
  "neg"
  "profile origin_deg=90 (from right, -Z)")
assert_lobber_wind_sign(
  "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2700,\"ZeroDistanceYds\":100,\"WindProfile\":[{\"range_ft\":0,\"heading_deg\":90,\"speed_mph\":10}],\"Ranges\":[500]}"
  "pos"
  "profile legacy heading_deg=90 (toward right, +Z)")
assert_lobber_wind_sign(
  "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2700,\"ZeroDistanceYds\":100,\"WindProfile\":[{\"range_ft\":0,\"heading\":90,\"speed_mph\":10}],\"Ranges\":[500]}"
  "pos"
  "profile legacy heading=90 (toward right, +Z)")
assert_lobber_wind_sign(
  "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2700,\"ZeroDistanceYds\":100,\"WindSpeedMph\":10,\"WindOriginDeg\":90,\"Ranges\":[500]}"
  "neg"
  "uniform WindOriginDeg=90 (from right, -Z)")
message(STATUS "PASS: wind origin vs legacy heading signs")

# --json latitude-only input reaches local gravity independently of azimuth
set(LAT_EQ_TEMP "lat_eq_${FIXTURE_STEM}_temp.json")
set(LAT_POLE_TEMP "lat_pole_${FIXTURE_STEM}_temp.json")
file(WRITE "${LAT_EQ_TEMP}" "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2700,\"ZeroDistanceYds\":100,\"LatitudeDeg\":0,\"Ranges\":[1000]}")
file(WRITE "${LAT_POLE_TEMP}" "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2700,\"ZeroDistanceYds\":100,\"LatitudeDeg\":90,\"Ranges\":[1000]}")
execute_process(COMMAND "${LOBBER}" --json INPUT_FILE "${LAT_EQ_TEMP}" RESULT_VARIABLE EQ_RES OUTPUT_VARIABLE EQ_OUT ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
execute_process(COMMAND "${LOBBER}" --json INPUT_FILE "${LAT_POLE_TEMP}" RESULT_VARIABLE POLE_RES OUTPUT_VARIABLE POLE_OUT ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
file(REMOVE "${LAT_EQ_TEMP}" "${LAT_POLE_TEMP}")
if(NOT EQ_RES EQUAL 0 OR NOT POLE_RES EQUAL 0)
  message(FATAL_ERROR "latitude-only solve failed (eq=${EQ_RES}, pole=${POLE_RES})")
endif()
if("${EQ_OUT}" STREQUAL "${POLE_OUT}")
  message(FATAL_ERROR "latitude-only input had no effect on trajectory output")
endif()
message(STATUS "PASS: latitude-only local gravity")

# forward table mode
execute_process(
  COMMAND "${LOBBER}"
  INPUT_FILE "${FIXTURE}"
  RESULT_VARIABLE RES
  OUTPUT_VARIABLE OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT RES EQUAL 0)
  message(FATAL_ERROR "forward solve exited ${RES}")
endif()
string(REGEX MATCH "Forward Solution" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "forward solve missing 'Forward Solution'")
endif()
set(OUT_FORWARD "${OUT}")
message(STATUS "PASS: forward solve table")

# --inverse mode
execute_process(
  COMMAND "${LOBBER}" --inverse
  INPUT_FILE "${FIXTURE}"
  RESULT_VARIABLE RES
  OUTPUT_VARIABLE OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT RES EQUAL 0)
  message(FATAL_ERROR "--inverse exited ${RES}")
endif()
string(REGEX MATCH "Inverse Solution" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--inverse missing 'Inverse Solution'")
endif()
string(REGEX MATCH "Hold MOA" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--inverse missing 'Hold MOA'")
endif()
set(OUT_INVERSE "${OUT}")
message(STATUS "PASS: --inverse solve")

# --inverse --mil mode
execute_process(
  COMMAND "${LOBBER}" --inverse --mil
  INPUT_FILE "${FIXTURE}"
  RESULT_VARIABLE RES
  OUTPUT_VARIABLE OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT RES EQUAL 0)
  message(FATAL_ERROR "--inverse --mil exited ${RES}")
endif()
string(REGEX MATCH "FtLbs.*Hold MIL.*Hold MOA" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--inverse --mil missing ordered 'FtLbs', 'Hold MIL', 'Hold MOA' headers")
endif()
message(STATUS "PASS: --inverse --mil solve")

# --elr mode
execute_process(
  COMMAND "${LOBBER}" --elr
  INPUT_FILE "${FIXTURE}"
  RESULT_VARIABLE RES
  OUTPUT_VARIABLE OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT RES EQUAL 0)
  message(FATAL_ERROR "--elr exited ${RES}")
endif()
string(REGEX MATCH "Forward Solution" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--elr missing 'Forward Solution'")
endif()
if("${OUT}" STREQUAL "${OUT_FORWARD}")
  message(FATAL_ERROR "--elr produced identical output to forward solve")
endif()
set(OUT_ELR "${OUT}")
message(STATUS "PASS: --elr solve")

# --inverse --elr mode
execute_process(
  COMMAND "${LOBBER}" --inverse --elr
  INPUT_FILE "${FIXTURE}"
  RESULT_VARIABLE RES
  OUTPUT_VARIABLE OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT RES EQUAL 0)
  message(FATAL_ERROR "--inverse --elr exited ${RES}")
endif()
string(REGEX MATCH "Inverse Solution" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--inverse --elr missing 'Inverse Solution'")
endif()
string(REGEX MATCH "Hold MOA" FOUND "${OUT}")
if(NOT FOUND)
  message(FATAL_ERROR "--inverse --elr missing 'Hold MOA'")
endif()
if("${OUT}" STREQUAL "${OUT_INVERSE}")
  message(FATAL_ERROR "--inverse --elr produced identical output to --inverse solve")
endif()
if("${OUT}" STREQUAL "${OUT_ELR}")
  message(FATAL_ERROR "--inverse --elr did not distinguish from forward ELR solve")
endif()
message(STATUS "PASS: --inverse --elr solve")

# text mode preserves sub-1 fps fractional velocity
set(SUB_ONE_TEMP "sub_one_${FIXTURE_STEM}_temp.json")
file(WRITE "${SUB_ONE_TEMP}" "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":0.25,\"ZeroAngleMOA\":0,\"Ranges\":[0]}")
execute_process(
  COMMAND "${LOBBER}"
  INPUT_FILE "${SUB_ONE_TEMP}"
  RESULT_VARIABLE SUB_RES
  OUTPUT_VARIABLE SUB_OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
file(REMOVE "${SUB_ONE_TEMP}")
if(NOT SUB_RES EQUAL 0)
  message(FATAL_ERROR "sub-1 fps text solve exited ${SUB_RES}")
endif()
string(REGEX MATCH "0\\.25" FOUND_SUB "${SUB_OUT}")
if(NOT FOUND_SUB)
  message(FATAL_ERROR "expected text output to preserve 0.25 fps velocity, got:\n${SUB_OUT}")
endif()
message(STATUS "PASS: sub-1 fps text output")

# Null and "nan" WindOrigin/windOriginClock aliases fall through to WindHeadingDeg;
# explicit numeric values still take precedence over WindHeadingDeg.
set(WIND_ALIAS_TEMP "wind_alias_${FIXTURE_STEM}_temp.json")
set(WIND_BASE "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2800,\"ZeroDistanceYds\":100,\"WindSpeedMph\":10,\"WindHeadingDeg\":90,\"Ranges\":[100]}")

function(run_wind_alias_json extra_field out_var label)
  if("${extra_field}" STREQUAL "")
    set(payload "${WIND_BASE}")
  else()
    string(REPLACE "\"WindHeadingDeg\":90" "${extra_field},\"WindHeadingDeg\":90" payload "${WIND_BASE}")
  endif()
  file(WRITE "${WIND_ALIAS_TEMP}" "${payload}")
  execute_process(
    COMMAND "${LOBBER}" --json
    INPUT_FILE "${WIND_ALIAS_TEMP}"
    RESULT_VARIABLE alias_res
    OUTPUT_VARIABLE alias_out
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  file(REMOVE "${WIND_ALIAS_TEMP}")
  if(NOT alias_res EQUAL 0)
    message(FATAL_ERROR "${label} exited ${alias_res}")
  endif()
  set(${out_var} "${alias_out}" PARENT_SCOPE)
endfunction()

run_wind_alias_json("" WIND_HEADING_REF "wind alias baseline (absent)")
string(REGEX MATCH "\"deflection\":[ ]*([1-9][0-9]*(\\.[0-9]+)?|0\\.[0-9]*[1-9][0-9]*)" FOUND_POS_DEFL "${WIND_HEADING_REF}")
if(NOT FOUND_POS_DEFL)
  message(FATAL_ERROR "WindHeadingDeg:90 expected positive deflection, got ${WIND_HEADING_REF}")
endif()

foreach(ALIAS IN ITEMS "WindOrigin" "windOriginClock")
  foreach(UNSET_VAL IN ITEMS "null" "\"nan\"")
    run_wind_alias_json("\"${ALIAS}\":${UNSET_VAL}" ALIAS_UNSET_OUT "${ALIAS}:${UNSET_VAL}")
    if(NOT "${ALIAS_UNSET_OUT}" STREQUAL "${WIND_HEADING_REF}")
      message(FATAL_ERROR "${ALIAS}:${UNSET_VAL} did not fall through to WindHeadingDeg:90 (got ${ALIAS_UNSET_OUT}, expected ${WIND_HEADING_REF})")
    endif()
  endforeach()
  run_wind_alias_json("\"${ALIAS}\":12" ALIAS_NUM_OUT "${ALIAS}:12")
  if("${ALIAS_NUM_OUT}" STREQUAL "${WIND_HEADING_REF}")
    message(FATAL_ERROR "${ALIAS}:12 did not override WindHeadingDeg:90")
  endif()
endforeach()
message(STATUS "PASS: WindOrigin/windOriginClock unset vs numeric precedence")

# Null and "nan" WindHeading fall through to windClock:3 (left-to-right +Z).
set(WIND_HEADING_FALLBACK_TEMP "wind_heading_fb_${FIXTURE_STEM}_temp.json")
set(WIND_CLOCK_BASE "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2800,\"ZeroDistanceYds\":100,\"WindSpeedMph\":10,\"windClock\":3,\"Ranges\":[100]}")
file(WRITE "${WIND_HEADING_FALLBACK_TEMP}" "${WIND_CLOCK_BASE}")
execute_process(
  COMMAND "${LOBBER}" --json
  INPUT_FILE "${WIND_HEADING_FALLBACK_TEMP}"
  RESULT_VARIABLE WH_REF_RES
  OUTPUT_VARIABLE WH_REF_OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT WH_REF_RES EQUAL 0)
  file(REMOVE "${WIND_HEADING_FALLBACK_TEMP}")
  message(FATAL_ERROR "windClock baseline exited ${WH_REF_RES}")
endif()
foreach(UNSET_VAL IN ITEMS "null" "\"nan\"")
  string(REPLACE "\"windClock\":3" "\"WindHeading\":${UNSET_VAL},\"windClock\":3" WH_PAYLOAD "${WIND_CLOCK_BASE}")
  file(WRITE "${WIND_HEADING_FALLBACK_TEMP}" "${WH_PAYLOAD}")
  execute_process(
    COMMAND "${LOBBER}" --json
    INPUT_FILE "${WIND_HEADING_FALLBACK_TEMP}"
    RESULT_VARIABLE WH_RES
    OUTPUT_VARIABLE WH_OUT
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT WH_RES EQUAL 0 OR NOT "${WH_OUT}" STREQUAL "${WH_REF_OUT}")
    file(REMOVE "${WIND_HEADING_FALLBACK_TEMP}")
    message(FATAL_ERROR "WindHeading:${UNSET_VAL} did not fall through to windClock:3 (got ${WH_OUT}, expected ${WH_REF_OUT})")
  endif()
endforeach()
file(REMOVE "${WIND_HEADING_FALLBACK_TEMP}")
message(STATUS "PASS: WindHeading null/nan falls through to windClock")

# WindProfile object short alias "origin" and camelCase "originDeg" match "origin_deg".
set(WIND_OBJ_TEMP "wind_obj_${FIXTURE_STEM}_temp.json")
set(WIND_OBJ_BASE "{\"DragSource\":\"bc\",\"BCDragFunction\":5,\"BallisticCoefficientPsi\":0.243,\"InitialVelocityFps\":2800,\"ZeroDistanceYds\":100,\"WindProfile\":[{\"range\":0,\"origin_deg\":90,\"speed\":10}],\"Ranges\":[100]}")
file(WRITE "${WIND_OBJ_TEMP}" "${WIND_OBJ_BASE}")
execute_process(
  COMMAND "${LOBBER}" --json
  INPUT_FILE "${WIND_OBJ_TEMP}"
  RESULT_VARIABLE WO_REF_RES
  OUTPUT_VARIABLE WO_REF_OUT
  ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT WO_REF_RES EQUAL 0)
  file(REMOVE "${WIND_OBJ_TEMP}")
  message(FATAL_ERROR "WindProfile origin_deg baseline exited ${WO_REF_RES}")
endif()
foreach(KEY IN ITEMS "origin" "originDeg")
  string(REPLACE "\"origin_deg\":90" "\"${KEY}\":90" WO_PAYLOAD "${WIND_OBJ_BASE}")
  file(WRITE "${WIND_OBJ_TEMP}" "${WO_PAYLOAD}")
  execute_process(
    COMMAND "${LOBBER}" --json
    INPUT_FILE "${WIND_OBJ_TEMP}"
    RESULT_VARIABLE WO_RES
    OUTPUT_VARIABLE WO_OUT
    ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT WO_RES EQUAL 0 OR NOT "${WO_OUT}" STREQUAL "${WO_REF_OUT}")
    file(REMOVE "${WIND_OBJ_TEMP}")
    message(FATAL_ERROR "WindProfile ${KEY} did not match origin_deg (got ${WO_OUT}, expected ${WO_REF_OUT})")
  endif()
endforeach()
file(REMOVE "${WIND_OBJ_TEMP}")
message(STATUS "PASS: WindProfile origin and originDeg aliases")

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
