// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

#include "lob/lob.h"

namespace tests {

namespace {

void ExpectWindTailZeroed(const LobContext& ctx) {
  const LobWindNode* nodes = &ctx.wind_nodes[0];
  for (size_t i = ctx.wind_count; i < LOB_WIND_POINTS; ++i) {
    EXPECT_EQ(nodes[i].range_ft, 0U);
    EXPECT_DOUBLE_EQ(nodes[i].x_fps, 0.0);
    EXPECT_DOUBLE_EQ(nodes[i].y_fps, 0.0);
    EXPECT_DOUBLE_EQ(nodes[i].z_fps, 0.0);
  }
}

LobContext BuildValidSolveContext() {
  constexpr double kTestBc = 0.436;
  constexpr uint16_t kTestVelocityFps = 3100U;
  constexpr double kTestZeroAngleMoa = 6.11;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBc);
  LobBuilderInitialVelocityFps(&builder, kTestVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngleMoa);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  return ctx;
}

void ExpectAllSolversReturnZero(const LobContext& ctx) {
  constexpr uint32_t kRange = 300U;
  LobOutput out{};
  EXPECT_EQ(LobSolve(&ctx, &kRange, &out, 1U), 0U);
  EXPECT_EQ(LobSolveELR(&ctx, &kRange, &out, 1U), 0U);
  EXPECT_EQ(LobSolveInverse(&ctx, &kRange, &out, 1U), 0U);
  EXPECT_EQ(LobSolveInverseELR(&ctx, &kRange, &out, 1U), 0U);
}

void ExpectSolversStopAtLaunch(const LobContext& ctx) {
  constexpr uint32_t kRange = 300U;
  LobOutput out{};
  EXPECT_EQ(LobSolve(&ctx, &kRange, &out, 1U), 1U);
  EXPECT_EQ(out.range, 0U);
  EXPECT_DOUBLE_EQ(out.time_of_flight, 0.0);

  out = {};
  EXPECT_EQ(LobSolveELR(&ctx, &kRange, &out, 1U), 1U);
  EXPECT_EQ(out.range, 0U);
  EXPECT_DOUBLE_EQ(out.time_of_flight, 0.0);
}

}  // namespace

TEST(LobCAPITest, BuilderNullptrReturnsNullptr) {
  const uint8_t kDummy = 4U;
  EXPECT_EQ(LobBuilderBallisticCoefficientPsi(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderBCAtmosphere(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderBCDragFunction(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderDiameterInch(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderMeplatDiameterInch(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderBaseDiameterInch(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderLengthInch(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderNoseLengthInch(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderTailLengthInch(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderOgiveRtR(nullptr, kDummy), nullptr);

  const size_t kSize = 3;
  const std::array<float, kSize> kMachs = {kDummy, kDummy, kDummy};
  const std::array<float, kSize> kDrags = {kDummy, kDummy, kDummy};

  EXPECT_EQ(
      LobBuilderSplineFitTable(nullptr, kMachs.data(), kDrags.data(), kSize),
      nullptr);
  LobBuilder builder;
  EXPECT_EQ(LobBuilderSplineFitTable(&builder, nullptr, kDrags.data(), kSize),
            &builder);
  EXPECT_EQ(LobBuilderSplineFitTable(&builder, kMachs.data(), nullptr, kSize),
            &builder);

  const std::array<float, kSize> kFps = {kDummy, kDummy, kDummy};

  EXPECT_EQ(
      LobBuilderBCVelocityBands(nullptr, kFps.data(), kDrags.data(), kSize),
      nullptr);
  EXPECT_EQ(LobBuilderBCVelocityBands(&builder, nullptr, kDrags.data(), kSize),
            &builder);
  EXPECT_EQ(LobBuilderBCVelocityBands(&builder, kFps.data(), nullptr, kSize),
            &builder);

  const std::array<float, LOB_SPLINE_SEGMENTS * 4> kDummyCoefs = {};
  EXPECT_EQ(LobBuilderSplineCoefficients(nullptr, kDummyCoefs.data()), nullptr);
  EXPECT_EQ(LobBuilderSplineCoefficients(nullptr, nullptr), nullptr);

  EXPECT_EQ(LobBuilderMassGrains(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderInitialVelocityFps(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderOpticHeightInches(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderOpticLateralOffsetInches(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderTwistInchesPerTurn(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderZeroAngleMOA(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderZeroAzimuthMOA(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderZeroDistanceYds(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderZeroImpactHeightInches(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderAltitudeOfFiringSiteFt(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderAirPressureInHg(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderAltitudeOfBarometerFt(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderTemperatureDegF(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderAltitudeOfThermometerFt(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderRelativeHumidityPercent(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderWindHeading(nullptr, kLobClockAngleXII), nullptr);
  EXPECT_EQ(LobBuilderWindHeadingDeg(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderWindSpeedFps(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderWindSpeedMph(nullptr, kDummy), nullptr);

  const std::array<LobWindPoint, 2> kWindPts{};
  EXPECT_EQ(LobBuilderWindProfile(nullptr, kWindPts.data(), kWindPts.size()),
            nullptr);
  EXPECT_EQ(LobBuilderWindProfile(&builder, nullptr, kWindPts.size()),
            &builder);
  EXPECT_EQ(LobBuilderWindShearExponent(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderAzimuthDeg(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderLatitudeDeg(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderRangeAngleDeg(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderMinimumSpeed(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderMinimumEnergy(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderMaximumTime(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderStepSize(nullptr, kDummy), nullptr);
  EXPECT_EQ(LobBuilderReset(nullptr), nullptr);
  LobBuilderInit(nullptr);
  LobBuilderBuild(nullptr, nullptr);
  LobContext ctx{};
  LobBuilderBuild(nullptr, &ctx);
}

TEST(LobCAPITest, SolveFunctionsNullptrReturnsZero) {
  const uint32_t kRange = 300U;
  LobOutput out{};
  const LobContext kCtx{};
  EXPECT_EQ(LobSolve(nullptr, &kRange, &out, 1U), 0U);
  EXPECT_EQ(LobSolve(&kCtx, nullptr, &out, 1U), 0U);
  EXPECT_EQ(LobSolve(&kCtx, &kRange, nullptr, 1U), 0U);
  EXPECT_EQ(LobSolve(&kCtx, &kRange, &out, 0U), 0U);

  EXPECT_EQ(LobSolveELR(nullptr, &kRange, &out, 1U), 0U);
  EXPECT_EQ(LobSolveELR(&kCtx, nullptr, &out, 1U), 0U);
  EXPECT_EQ(LobSolveELR(&kCtx, &kRange, nullptr, 1U), 0U);
  EXPECT_EQ(LobSolveELR(&kCtx, &kRange, &out, 0U), 0U);

  EXPECT_EQ(LobSolveInverse(nullptr, &kRange, &out, 1U), 0U);
  EXPECT_EQ(LobSolveInverse(&kCtx, nullptr, &out, 1U), 0U);
  EXPECT_EQ(LobSolveInverse(&kCtx, &kRange, nullptr, 1U), 0U);
  EXPECT_EQ(LobSolveInverse(&kCtx, &kRange, &out, 0U), 0U);
}

TEST(LobCAPITest, SolveFunctionsRejectIndividualContextFieldGuards) {
  constexpr uint32_t kRange = 300U;
  const double kNaN = std::numeric_limits<double>::quiet_NaN();
  const LobContext kValidCtx = BuildValidSolveContext();
  ASSERT_EQ(kValidCtx.error, kLobErrorNone);

  LobContext error_ctx = kValidCtx;
  error_ctx.error = kLobErrorBallisticCoefficientRequired;
  ExpectAllSolversReturnZero(error_ctx);

  LobContext zero_vel_ctx = kValidCtx;
  zero_vel_ctx.velocity = 0.0;
  ExpectAllSolversReturnZero(zero_vel_ctx);

  LobContext neg_vel_ctx = kValidCtx;
  neg_vel_ctx.velocity = -100.0;
  ExpectAllSolversReturnZero(neg_vel_ctx);

  LobContext nan_vel_ctx = kValidCtx;
  nan_vel_ctx.velocity = kNaN;
  ExpectAllSolversReturnZero(nan_vel_ctx);

  LobOutput out{};
  LobContext zero_sos_ctx = kValidCtx;
  zero_sos_ctx.speed_of_sound = 0.0;
  EXPECT_EQ(LobSolve(&zero_sos_ctx, &kRange, &out, 1U), 0U);
  EXPECT_EQ(LobSolveELR(&zero_sos_ctx, &kRange, &out, 1U), 0U);

  LobContext neg_sos_ctx = kValidCtx;
  neg_sos_ctx.speed_of_sound = -1.0;
  EXPECT_EQ(LobSolve(&neg_sos_ctx, &kRange, &out, 1U), 0U);
  EXPECT_EQ(LobSolveELR(&neg_sos_ctx, &kRange, &out, 1U), 0U);

  LobContext nan_angle_ctx = kValidCtx;
  nan_angle_ctx.zero_angle = kNaN;
  ExpectAllSolversReturnZero(nan_angle_ctx);
}

TEST(LobCAPITest, SteepOrStalledLaunchAngleStopsAtLaunch) {
  constexpr double kSteepLaunchMoa = 89.0 * 60.0;
  constexpr double kStalledLaunchMoa = 91.0 * 60.0;
  const LobContext kBaseCtx = BuildValidSolveContext();
  ASSERT_EQ(kBaseCtx.error, kLobErrorNone);

  LobContext steep_ctx = kBaseCtx;
  steep_ctx.zero_angle = kSteepLaunchMoa;
  ExpectSolversStopAtLaunch(steep_ctx);

  LobContext stalled_ctx = kBaseCtx;
  stalled_ctx.zero_angle = kStalledLaunchMoa;
  ExpectSolversStopAtLaunch(stalled_ctx);
}

TEST(LobCAPITest, BuilderDestroyNullptrIsNoOp) { LobBuilderDestroy(nullptr); }

TEST(LobCAPITest, BuilderCopyNullptrIsNoOp) {
  LobBuilder builder;
  LobBuilderInit(&builder);
  LobBuilderCopy(nullptr, &builder);
  LobBuilder dst;
  LobBuilderInit(&dst);
  LobBuilderCopy(&dst, nullptr);
  LobBuilderCopy(nullptr, nullptr);
  LobBuilderDestroy(&dst);
  LobBuilderDestroy(&builder);
}

TEST(LobCAPITest, BuilderCopySelfIsNoOp) {
  constexpr double kTestBc = 0.436;
  constexpr uint16_t kTestVelocityFps = 3100U;
  constexpr double kTestZeroAngleMoa = 6.11;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBc);
  LobBuilderInitialVelocityFps(&builder, kTestVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngleMoa);

  LobContext before{};
  LobBuilderBuild(&builder, &before);
  ASSERT_EQ(before.error, kLobErrorNone);

  LobBuilderCopy(&builder, &builder);

  LobContext after{};
  LobBuilderBuild(&builder, &after);
  LobBuilderDestroy(&builder);
  ASSERT_EQ(after.error, kLobErrorNone);
  EXPECT_DOUBLE_EQ(after.velocity, before.velocity);
  EXPECT_DOUBLE_EQ(after.zero_angle, before.zero_angle);
  EXPECT_DOUBLE_EQ(after.drag_coeff, before.drag_coeff);
}

TEST(LobCAPITest, BuilderBuildNullResultIsNoOp) {
  constexpr double kTestBc = 0.436;
  constexpr uint16_t kTestVelocityFps = 3100U;
  constexpr double kTestZeroAngleMoa = 6.11;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kTestBc);
  LobBuilderInitialVelocityFps(&builder, kTestVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kTestZeroAngleMoa);

  LobBuilderBuild(&builder, nullptr);

  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  EXPECT_EQ(ctx.error, kLobErrorNone);
}

TEST(LobCAPITest, WindProfileCapacityConstant) {
  EXPECT_EQ(LOB_WIND_POINTS, 8);
}

TEST(LobCAPITest, WindNodeLayout) {
  EXPECT_EQ(sizeof(LobWindNode), 4 * sizeof(double));
  EXPECT_EQ(offsetof(LobWindNode, range_ft), 0U);
  EXPECT_EQ(offsetof(LobWindNode, x_fps), sizeof(double));
  EXPECT_EQ(offsetof(LobWindNode, y_fps), 2 * sizeof(double));
  EXPECT_EQ(offsetof(LobWindNode, z_fps), 3 * sizeof(double));
}

TEST(LobCAPITest, WindContextPacksWithoutWaste) {
  EXPECT_EQ(offsetof(LobContext, wind_nodes),
            offsetof(LobContext, drags) + sizeof(LobContext::drags));
  EXPECT_EQ(offsetof(LobContext, velocity),
            offsetof(LobContext, wind_shear_exponent) + sizeof(double));
  constexpr size_t kTailEnd =
      offsetof(LobContext, wind_count) + sizeof(uint8_t);
  constexpr size_t kAlignedSize =
      ((kTailEnd + alignof(double) - 1U) / alignof(double)) * alignof(double);
  EXPECT_EQ(sizeof(LobContext), kAlignedSize);
}

TEST(LobCAPITest, WindProfileErrorCodesAppended) {
  EXPECT_LT(kLobErrorWindHeadingOOR, kLobErrorWindProfileInvalid);
  EXPECT_LT(kLobErrorWindProfileInvalid, kLobErrorWindProfileNotMonotonic);
  EXPECT_LT(kLobErrorWindProfileNotMonotonic, kLobErrorWindProfileTooLong);
  EXPECT_LT(kLobErrorWindProfileTooLong, kLobErrorZeroAngleOOR);
}

TEST(LobCAPITest, WindProfileBuildZeroesUnusedTail) {
  const double kBcPsi = 0.372;
  const uint16_t kVelocityFps = 2720U;
  const double kZeroAngleMoa = 4.78;
  const int kGarbageByte = 0xAB;
  LobBuilder builder;
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBcPsi);
  LobBuilderInitialVelocityFps(&builder, kVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kZeroAngleMoa);
  const std::array<LobWindPoint, 2> kPts = {{
      {0.0, 90.0, 5.0, std::numeric_limits<double>::quiet_NaN()},
      {1500.0, 90.0, 6.0, std::numeric_limits<double>::quiet_NaN()},
  }};
  LobBuilderWindProfile(&builder, kPts.data(), kPts.size());
  LobContext ctx;
  std::memset(&ctx, kGarbageByte, sizeof(ctx));
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  ASSERT_EQ(ctx.error, kLobErrorNone);
  ASSERT_EQ(ctx.wind_count, 2U);
  ExpectWindTailZeroed(ctx);
}

TEST(CApiTest, OpticLateralOffsetEntryPoints) {
  constexpr double kOffsetInches = 1.5;
  constexpr double kAzimuthMoa = -2.5;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  EXPECT_NE(LobBuilderOpticLateralOffsetInches(&builder, kOffsetInches),
            nullptr);
  EXPECT_NE(LobBuilderZeroAzimuthMOA(&builder, kAzimuthMoa), nullptr);
  LobBuilderDestroy(&builder);
}

TEST(CApiTest, LobBuilderBuildFullyInitializesPresultAndPreventsStaleReuse) {
  constexpr double kDiameter = 0.308;
  constexpr double kLength = 1.25;
  constexpr double kMassGrains = 175.0;
  constexpr double kTwist = 10.0;
  constexpr uint16_t kVelocity = 2600U;
  constexpr double kZeroDistanceYds = 100.0;
  constexpr double kBc = 0.505;

  LobBuilder b1{};
  LobBuilderInit(&b1);
  LobBuilderDiameterInch(&b1, kDiameter);
  LobBuilderLengthInch(&b1, kLength);
  LobBuilderMassGrains(&b1, kMassGrains);
  LobBuilderTwistInchesPerTurn(&b1, kTwist);
  LobBuilderInitialVelocityFps(&b1, kVelocity);
  LobBuilderZeroDistanceYds(&b1, kZeroDistanceYds);
  LobBuilderBallisticCoefficientPsi(&b1, kBc);

  LobContext ctx{};
  LobBuilderBuild(&b1, &ctx);
  LobBuilderDestroy(&b1);

  ASSERT_EQ(ctx.error, kLobErrorNone);
  EXPECT_FALSE(std::isnan(ctx.stability_factor));
  EXPECT_GT(ctx.stability_factor, 1.0);

  // Build 2 reusing the SAME ctx with a builder that has no twist/diameter/mass
  // and temperature 0 deg F (speed of sound ~1052 fps)
  LobBuilder b2{};
  LobBuilderInit(&b2);
  LobBuilderTemperatureDegF(&b2, 0.0);
  LobBuilderInitialVelocityFps(&b2, kVelocity);
  LobBuilderZeroDistanceYds(&b2, kZeroDistanceYds);
  LobBuilderBallisticCoefficientPsi(&b2, kBc);

  LobBuilderBuild(&b2, &ctx);
  LobBuilderDestroy(&b2);

  ASSERT_EQ(ctx.error, kLobErrorNone);
  EXPECT_TRUE(std::isnan(ctx.stability_factor));
  EXPECT_NEAR(ctx.speed_of_sound, 1052.0, 5.0);

  // Build 3 reusing the SAME ctx with an invalid BC
  LobBuilder b3{};
  LobBuilderInit(&b3);
  LobBuilderInitialVelocityFps(&b3, kVelocity);
  LobBuilderZeroDistanceYds(&b3, kZeroDistanceYds);
  LobBuilderBallisticCoefficientPsi(&b3, -1.0);

  LobBuilderBuild(&b3, &ctx);
  LobBuilderDestroy(&b3);

  EXPECT_EQ(ctx.error, kLobErrorBallisticCoefficientOOR);
  EXPECT_TRUE(std::isnan(ctx.drag_coeff));
  EXPECT_FLOAT_EQ(ctx.drags[0], 0.0F);
  EXPECT_TRUE(std::isnan(ctx.speed_of_sound));

  // Build 4 reusing the SAME ctx with early environment failure
  LobBuilder b4{};
  LobBuilderInit(&b4);
  LobBuilderAirPressureInHg(&b4, -1.0);

  LobBuilderBuild(&b4, &ctx);
  LobBuilderDestroy(&b4);

  EXPECT_EQ(ctx.error, kLobErrorAirPressureOOR);
  EXPECT_TRUE(std::isnan(ctx.speed_of_sound));
  EXPECT_TRUE(std::isnan(ctx.drag_coeff));
  EXPECT_FLOAT_EQ(ctx.drags[0], 0.0F);
}

TEST(LobCAPITest, SizeErrorAndAlignmentQueries) {
  static_assert(alignof(LobBuilder) <= alignof(double),
                "LobBuilder alignment exceeds double");
  static_assert(alignof(LobContext) <= alignof(double),
                "LobContext alignment exceeds double");

  EXPECT_EQ(LobBuilderSize(), sizeof(LobBuilder));
  EXPECT_EQ(LobContextSize(), sizeof(LobContext));
  EXPECT_EQ(LobContextError(nullptr), kLobErrorInternalError);

  LobBuilder builder{};
  LobContext ctx{};

  constexpr double kBc = 0.505;
  constexpr uint16_t kVelocity = 2600U;
  constexpr double kZeroDistanceYds = 100.0;

  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBc);
  LobBuilderBuild(&builder, &ctx);
  EXPECT_EQ(ctx.error, kLobErrorInitialVelocityRequired);
  EXPECT_EQ(LobContextError(&ctx), ctx.error);

  LobBuilderInitialVelocityFps(&builder, kVelocity);
  LobBuilderBuild(&builder, &ctx);
  EXPECT_EQ(ctx.error, kLobErrorLaunchAngleRequired);
  EXPECT_EQ(LobContextError(&ctx), ctx.error);

  LobBuilderZeroDistanceYds(&builder, kZeroDistanceYds);
  LobBuilderBuild(&builder, &ctx);
  EXPECT_EQ(ctx.error, kLobErrorNone);
  EXPECT_EQ(LobContextError(&ctx), ctx.error);

  LobBuilderDestroy(&builder);
}

TEST(LobCAPITest, PublicStructLayoutsAndPinnedErrorValues) {
  constexpr size_t kOutputElevationOffset =
      (2U * sizeof(uint32_t)) + sizeof(double);

  EXPECT_EQ(sizeof(LobGravity), 2U * sizeof(double));
  EXPECT_EQ(offsetof(LobGravity, x), 0U);
  EXPECT_EQ(offsetof(LobGravity, y), sizeof(double));

  EXPECT_EQ(sizeof(LobCoriolis), 3U * sizeof(double));
  EXPECT_EQ(offsetof(LobCoriolis, cos_l_sin_a), 0U);
  EXPECT_EQ(offsetof(LobCoriolis, sin_l), sizeof(double));
  EXPECT_EQ(offsetof(LobCoriolis, cos_l_cos_a), 2U * sizeof(double));

  EXPECT_EQ(sizeof(LobWindPoint), 4U * sizeof(double));
  EXPECT_EQ(offsetof(LobWindPoint, range_ft), 0U);
  EXPECT_EQ(offsetof(LobWindPoint, origin_deg), sizeof(double));
  EXPECT_EQ(offsetof(LobWindPoint, speed_mph), 2U * sizeof(double));
  EXPECT_EQ(offsetof(LobWindPoint, height_ft), 3U * sizeof(double));

  EXPECT_EQ(offsetof(LobOutput, range), 0U);
  EXPECT_EQ(offsetof(LobOutput, energy), sizeof(uint32_t));
  EXPECT_EQ(offsetof(LobOutput, velocity), 2U * sizeof(uint32_t));
  EXPECT_EQ(offsetof(LobOutput, elevation), kOutputElevationOffset);
  EXPECT_EQ(offsetof(LobOutput, deflection),
            kOutputElevationOffset + sizeof(double));
  EXPECT_EQ(offsetof(LobOutput, time_of_flight),
            kOutputElevationOffset + (2U * sizeof(double)));
  EXPECT_EQ(sizeof(LobOutput), 40U);

  EXPECT_EQ(sizeof(LobBuilder), static_cast<size_t>(LOB_BUILDER_BUFFER_SIZE));

  constexpr LobErrorT kExpectedNone = 0U;
  constexpr LobErrorT kExpectedNotFormed = 26U;
  constexpr LobErrorT kExpectedZeroUnreachable = 37U;
  constexpr LobErrorT kExpectedNumberOfErrors = 38U;
  EXPECT_EQ(kLobErrorNone, kExpectedNone);
  EXPECT_EQ(kLobErrorNotFormed, kExpectedNotFormed);
  EXPECT_EQ(kLobErrorZeroUnreachable, kExpectedZeroUnreachable);
  EXPECT_EQ(kLobErrorNumberOfErrors, kExpectedNumberOfErrors);
}

namespace {
LobContext BuildWithVelocity(double mv, bool use_zero_angle = false) {
  constexpr double kBc = 0.243;
  constexpr double kZeroDistYds = 100.0;
  constexpr double kMassGrains = 168.0;
  constexpr double kDiameterIn = 0.308;
  constexpr double kZeroAngleMoa = 10.0;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBc);
  LobBuilderBCDragFunction(&builder, kLobDragFunctionG7);
  LobBuilderDiameterInch(&builder, kDiameterIn);
  LobBuilderMassGrains(&builder, kMassGrains);
  if (use_zero_angle) {
    LobBuilderZeroAngleMOA(&builder, kZeroAngleMoa);
  } else {
    LobBuilderZeroDistanceYds(&builder, kZeroDistYds);
  }
  LobBuilderInitialVelocityFps(&builder, mv);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  return ctx;
}
}  // namespace

TEST(LobCAPITest, FloatInitialVelocityRejectsInvalidValues) {
  constexpr double kTooFastVelocity = 65535.1;
  constexpr double kNegativeVelocity = -10.0;
  const double kNaN = std::numeric_limits<double>::quiet_NaN();
  const double kInfinity = std::numeric_limits<double>::infinity();
  const std::array<double, 6> kInvalidVelocities = {
      kNaN, kInfinity, -kInfinity, 0.0, kNegativeVelocity, kTooFastVelocity};

  for (const double kMv : kInvalidVelocities) {
    EXPECT_EQ(BuildWithVelocity(kMv).error, kLobErrorInitialVelocityRequired);
  }
}

TEST(LobCAPITest, FloatInitialVelocityBoundsAndSubFpsSensitivity) {
  constexpr double kMaxValidVelocity = 65535.0;
  constexpr double kMinValidVelocity = 0.5;
  constexpr double kMvA = 2700.0;
  constexpr double kMvB = 2700.5;
  constexpr uint32_t kFarRangeFt = 1500U;

  const LobContext kMaxCtx = BuildWithVelocity(kMaxValidVelocity);
  EXPECT_EQ(kMaxCtx.error, kLobErrorNone);
  EXPECT_DOUBLE_EQ(kMaxCtx.velocity, kMaxValidVelocity);

  const LobContext kMinCtx =
      BuildWithVelocity(kMinValidVelocity, /*use_zero_angle=*/true);
  EXPECT_EQ(kMinCtx.error, kLobErrorNone);
  EXPECT_DOUBLE_EQ(kMinCtx.velocity, kMinValidVelocity);

  const LobContext kCtxA = BuildWithVelocity(kMvA);
  const LobContext kCtxB = BuildWithVelocity(kMvB);
  ASSERT_EQ(kCtxA.error, kLobErrorNone);
  ASSERT_EQ(kCtxB.error, kLobErrorNone);

  LobOutput fwd_a{};
  LobOutput fwd_b{};
  ASSERT_EQ(LobSolve(&kCtxA, &kFarRangeFt, &fwd_a, 1U), 1U);
  ASSERT_EQ(LobSolve(&kCtxB, &kFarRangeFt, &fwd_b, 1U), 1U);
  EXPECT_GT(fwd_b.velocity, fwd_a.velocity);
  EXPECT_GT(fwd_b.elevation, fwd_a.elevation);
}

TEST(LobCAPITest, OutputFloatVelocityAndMach) {
  constexpr double kBc = 0.243;
  constexpr double kZeroDistYds = 100.0;
  constexpr double kMassGrains = 168.0;
  constexpr double kDiameterIn = 0.308;
  constexpr double kMvB = 2700.5;
  constexpr double kSteepLaunchMoa = 1800.0;
  constexpr double kMachTol = 1e-12;
  constexpr uint32_t kElrRangeFt = 3000U;

  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBc);
  LobBuilderBCDragFunction(&builder, kLobDragFunctionG7);
  LobBuilderDiameterInch(&builder, kDiameterIn);
  LobBuilderMassGrains(&builder, kMassGrains);
  LobBuilderZeroDistanceYds(&builder, kZeroDistYds);
  LobBuilderInitialVelocityFps(&builder, kMvB);

  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  ASSERT_EQ(ctx.error, kLobErrorNone);

  const std::array<uint32_t, 2> kRanges = {0U, 1500U};
  std::array<LobOutput, 2> fwd{};
  std::array<LobOutput, 2> inv{};
  ASSERT_EQ(LobSolve(&ctx, kRanges.data(), fwd.data(), 2U), 2U);
  ASSERT_EQ(LobSolveInverse(&ctx, kRanges.data(), inv.data(), 2U), 2U);

  EXPECT_DOUBLE_EQ(fwd[0].velocity, kMvB);
  const double kSos = LobContextSpeedOfSoundFps(&ctx);
  EXPECT_DOUBLE_EQ(kSos, ctx.speed_of_sound);
  EXPECT_NEAR(fwd[0].velocity / kSos, kMvB / ctx.speed_of_sound, kMachTol);
  EXPECT_NEAR(inv[1].velocity, fwd[1].velocity, kMachTol);
  EXPECT_EQ(sizeof(LobOutput), 40U);

  // Steep upward ELR shot preserves valid arrival velocity with firing-site SOS
  // exposed on context.
  LobBuilderZeroAngleMOA(&builder, kSteepLaunchMoa);
  LobContext elr_ctx{};
  LobBuilderBuild(&builder, &elr_ctx);
  ASSERT_EQ(elr_ctx.error, kLobErrorNone);
  LobOutput elr_out{};
  ASSERT_EQ(LobSolveELR(&elr_ctx, &kElrRangeFt, &elr_out, 1U), 1U);
  EXPECT_GT(elr_out.velocity / LobContextSpeedOfSoundFps(&elr_ctx), 0.0);

  LobBuilderDestroy(&builder);
}

TEST(LobCAPITest, TinyPositiveVelocityPreservedInLaunchRow) {
  constexpr double kTinyVelocity = 1e-200;
  constexpr double kBc = 0.243;
  constexpr double kDiameterIn = 0.308;
  constexpr double kMassGrains = 168.0;
  constexpr uint32_t kRangeFt = 0U;

  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBc);
  LobBuilderBCDragFunction(&builder, kLobDragFunctionG7);
  LobBuilderDiameterInch(&builder, kDiameterIn);
  LobBuilderMassGrains(&builder, kMassGrains);
  LobBuilderZeroAngleMOA(&builder, 0.0);
  LobBuilderInitialVelocityFps(&builder, kTinyVelocity);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  ASSERT_EQ(ctx.error, kLobErrorNone);

  LobOutput out{};
  ASSERT_EQ(LobSolve(&ctx, &kRangeFt, &out, 1U), 1U);
  EXPECT_DOUBLE_EQ(out.velocity, kTinyVelocity);
  EXPECT_GT(out.velocity / LobContextSpeedOfSoundFps(&ctx), 0.0);
}

TEST(LobCAPITest, SubnormalVelocityDoesNotEmitNanOrInfAtNonzeroRange) {
  constexpr double kSubnormalVelocity = 1e-310;
  constexpr double kBc = 0.243;
  constexpr double kDiameterIn = 0.308;
  constexpr double kMassGrains = 168.0;
  constexpr std::array<uint32_t, 2> kRanges = {0U, 1U};

  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBc);
  LobBuilderBCDragFunction(&builder, kLobDragFunctionG7);
  LobBuilderDiameterInch(&builder, kDiameterIn);
  LobBuilderMassGrains(&builder, kMassGrains);
  LobBuilderZeroAngleMOA(&builder, 0.0);
  LobBuilderInitialVelocityFps(&builder, kSubnormalVelocity);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  ASSERT_EQ(ctx.error, kLobErrorNone);

  std::array<LobOutput, 2> outs{};
  ASSERT_EQ(LobSolve(&ctx, kRanges.data(), outs.data(), kRanges.size()), 2U);
  EXPECT_DOUBLE_EQ(outs[0].velocity, kSubnormalVelocity);
  EXPECT_GT(outs[0].velocity / LobContextSpeedOfSoundFps(&ctx), 0.0);
  EXPECT_TRUE(std::isfinite(outs[1].velocity));
  EXPECT_TRUE(std::isfinite(outs[1].elevation));
  EXPECT_TRUE(std::isfinite(outs[1].deflection));
  EXPECT_TRUE(std::isfinite(outs[1].time_of_flight));
}

TEST(LobCAPITest, TinyVelocityCrossingDoesNotExceedMaximumTime) {
  constexpr double kTinyVelocity = 1e-10;
  constexpr double kMaxTimeSec = 1.0;
  constexpr double kBc = 0.5;
  constexpr double kDiameterIn = 0.308;
  constexpr double kMassGrains = 168.0;
  constexpr std::array<uint32_t, 2> kRanges = {0U, 100U};

  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBc);
  LobBuilderBCDragFunction(&builder, kLobDragFunctionG1);
  LobBuilderDiameterInch(&builder, kDiameterIn);
  LobBuilderMassGrains(&builder, kMassGrains);
  LobBuilderZeroAngleMOA(&builder, 0.0);
  LobBuilderInitialVelocityFps(&builder, kTinyVelocity);
  LobBuilderMinimumSpeed(&builder, 0U);
  LobBuilderMaximumTime(&builder, kMaxTimeSec);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  ASSERT_EQ(ctx.error, kLobErrorNone);

  std::array<LobOutput, 2> outs{};
  ASSERT_EQ(LobSolve(&ctx, kRanges.data(), outs.data(), kRanges.size()), 2U);
  EXPECT_DOUBLE_EQ(outs[0].time_of_flight, 0.0);
  EXPECT_TRUE(std::isfinite(outs[1].time_of_flight));
  EXPECT_LE(outs[1].time_of_flight, kMaxTimeSec);
  EXPECT_TRUE(std::isfinite(outs[1].velocity));
  EXPECT_TRUE(std::isfinite(outs[1].elevation));
}

TEST(CApiTest, ContextAccessorsRejectNullAndFailedContext) {
  EXPECT_TRUE(std::isnan(LobContextSpeedOfSoundFps(nullptr)));
  EXPECT_TRUE(std::isnan(LobContextAirDensityLbsPerCuFt(nullptr)));
  EXPECT_TRUE(std::isnan(LobContextGravityFpsSq(nullptr)));
  EXPECT_TRUE(std::isnan(LobContextZeroAngleMoa(nullptr)));
  EXPECT_TRUE(std::isnan(LobContextZeroAzimuthMoa(nullptr)));
  EXPECT_TRUE(std::isnan(LobContextStabilityFactor(nullptr)));
  EXPECT_TRUE(std::isnan(LobContextAerodynamicJumpMoa(nullptr)));
  constexpr float kSentinelCoef = 123.0F;
  constexpr double kFakeSpeedOfSound = 1116.45;
  constexpr double kFakeGravity = -32.17405;
  constexpr double kFakeZeroAngle = 4.2;
  constexpr double kFakeZeroAzimuth = -0.3;
  constexpr double kFakeStabilityFactor = 1.7;
  constexpr double kFakeAeroJump = 0.25;
  constexpr float kFakeDrag = 99.0F;
  std::array<float, LOB_SPLINE_SEGMENTS * 4U> coefs{};
  coefs.fill(kSentinelCoef);
  EXPECT_EQ(LobContextSplineCoefficients(nullptr, coefs.data(), coefs.size()),
            0U);
  EXPECT_FLOAT_EQ(coefs[0], kSentinelCoef);

  LobContext failed{};
  failed.error = kLobErrorBallisticCoefficientRequired;
  failed.speed_of_sound = kFakeSpeedOfSound;
  failed.drag_coeff = 1.0;
  failed.gravity = {0.0, kFakeGravity};
  failed.zero_angle = kFakeZeroAngle;
  failed.zero_azimuth = kFakeZeroAzimuth;
  failed.stability_factor = kFakeStabilityFactor;
  failed.aerodynamic_jump = kFakeAeroJump;
  failed.drags[1] = kFakeDrag;

  EXPECT_TRUE(std::isnan(LobContextSpeedOfSoundFps(&failed)));
  EXPECT_TRUE(std::isnan(LobContextAirDensityLbsPerCuFt(&failed)));
  EXPECT_TRUE(std::isnan(LobContextGravityFpsSq(&failed)));
  EXPECT_TRUE(std::isnan(LobContextZeroAngleMoa(&failed)));
  EXPECT_TRUE(std::isnan(LobContextZeroAzimuthMoa(&failed)));
  EXPECT_TRUE(std::isnan(LobContextStabilityFactor(&failed)));
  EXPECT_TRUE(std::isnan(LobContextAerodynamicJumpMoa(&failed)));
  EXPECT_EQ(LobContextSplineCoefficients(&failed, coefs.data(), coefs.size()),
            0U);
  EXPECT_FLOAT_EQ(coefs[1], kSentinelCoef);
}

namespace {

LobContext BuildValidAccessorGuardContext() {
  constexpr double kBc = 0.25;
  constexpr double kInitialVelocityFps = 2800.0;
  constexpr double kZeroAngleMoa = 5.0;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBc);
  LobBuilderBCDragFunction(&builder, kLobDragFunctionG7);
  LobBuilderInitialVelocityFps(&builder, kInitialVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kZeroAngleMoa);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  return ctx;
}

void ExpectAccessorsRejectContext(const LobContext& ctx) {
  constexpr float kSentinelCoef = 42.0F;
  std::array<float, LOB_SPLINE_SEGMENTS * 4U> coefs{};
  coefs.fill(kSentinelCoef);
  EXPECT_TRUE(std::isnan(LobContextSpeedOfSoundFps(&ctx)));
  EXPECT_TRUE(std::isnan(LobContextAirDensityLbsPerCuFt(&ctx)));
  EXPECT_TRUE(std::isnan(LobContextGravityFpsSq(&ctx)));
  EXPECT_EQ(LobContextSplineCoefficients(&ctx, coefs.data(), coefs.size()), 0U);
  EXPECT_FLOAT_EQ(coefs[0], kSentinelCoef);
}

void ExpectAccessorsRejectCorruptedField(const LobContext& base,
                                         void (*corrupt)(LobContext*)) {
  LobContext bad = base;
  corrupt(&bad);
  EXPECT_TRUE(std::isnan(LobContextSpeedOfSoundFps(&bad)));
}

}  // namespace

TEST(CApiTest, ContextAccessorsRejectZeroInitAndCorruptedFields) {
  const LobContext kZero{};
  ExpectAccessorsRejectContext(kZero);

  const LobContext kBase = BuildValidAccessorGuardContext();
  ASSERT_EQ(kBase.error, kLobErrorNone);
  EXPECT_TRUE(std::isfinite(LobContextSpeedOfSoundFps(&kBase)));

  ExpectAccessorsRejectCorruptedField(
      kBase, [](LobContext* ctx) { ctx->velocity = 0.0; });
  ExpectAccessorsRejectCorruptedField(kBase, [](LobContext* ctx) {
    ctx->velocity = std::numeric_limits<double>::quiet_NaN();
  });
  ExpectAccessorsRejectCorruptedField(
      kBase, [](LobContext* ctx) { ctx->speed_of_sound = 0.0; });
  ExpectAccessorsRejectCorruptedField(kBase, [](LobContext* ctx) {
    ctx->speed_of_sound = std::numeric_limits<double>::quiet_NaN();
  });
  ExpectAccessorsRejectCorruptedField(
      kBase, [](LobContext* ctx) { ctx->drag_coeff = 0.0; });
  ExpectAccessorsRejectCorruptedField(kBase, [](LobContext* ctx) {
    ctx->drag_coeff = std::numeric_limits<double>::quiet_NaN();
  });
  ExpectAccessorsRejectCorruptedField(kBase, [](LobContext* ctx) {
    ctx->gravity.x = std::numeric_limits<double>::infinity();
  });
  ExpectAccessorsRejectCorruptedField(kBase, [](LobContext* ctx) {
    ctx->gravity.y = std::numeric_limits<double>::quiet_NaN();
  });
  ExpectAccessorsRejectCorruptedField(
      kBase, [](LobContext* ctx) { ctx->gravity = {0.0, 0.0}; });
  ExpectAccessorsRejectCorruptedField(kBase, [](LobContext* ctx) {
    ctx->zero_angle = std::numeric_limits<double>::quiet_NaN();
  });
  ExpectAccessorsRejectCorruptedField(
      kBase, [](LobContext* ctx) { ctx->wind_count = 0U; });
  ExpectAccessorsRejectCorruptedField(kBase, [](LobContext* ctx) {
    ctx->wind_count = static_cast<uint8_t>(LOB_WIND_POINTS + 1U);
  });
}

namespace {

LobContext BuildNonStandardAtmosphereContext() {
  constexpr double kBc = 0.25;
  constexpr double kInitialVelocityFps = 2800.0;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kAltitudeFt = 5000.0;
  constexpr double kTempDegF = 20.0;
  constexpr double kHumidityPct = 80.0;
  LobBuilder builder{};
  LobBuilderInit(&builder);
  LobBuilderBallisticCoefficientPsi(&builder, kBc);
  LobBuilderBCDragFunction(&builder, kLobDragFunctionG7);
  LobBuilderInitialVelocityFps(&builder, kInitialVelocityFps);
  LobBuilderZeroAngleMOA(&builder, kZeroAngleMoa);
  LobBuilderAltitudeOfFiringSiteFt(&builder, kAltitudeFt);
  LobBuilderTemperatureDegF(&builder, kTempDegF);
  LobBuilderRelativeHumidityPercent(&builder, kHumidityPct);
  LobContext ctx{};
  LobBuilderBuild(&builder, &ctx);
  LobBuilderDestroy(&builder);
  return ctx;
}

void ExpectContextAtmosphereFields(const LobContext& ctx) {
  constexpr double kStandardSos = 1116.45;
  constexpr double kDragScale = 3.14159265358979323846 / (144.0 * 8.0);
  EXPECT_DOUBLE_EQ(LobContextSpeedOfSoundFps(&ctx), ctx.speed_of_sound);
  EXPECT_NE(LobContextSpeedOfSoundFps(&ctx), kStandardSos);
  const double kDensity = LobContextAirDensityLbsPerCuFt(&ctx);
  EXPECT_GT(kDensity, 0.0);
  EXPECT_NEAR(kDensity, ctx.drag_coeff / kDragScale, 1e-12);
}

void ExpectContextMatchesFields(const LobContext& ctx) {
  ExpectContextAtmosphereFields(ctx);
  EXPECT_DOUBLE_EQ(LobContextGravityFpsSq(&ctx),
                   std::hypot(ctx.gravity.x, ctx.gravity.y));
  EXPECT_DOUBLE_EQ(LobContextZeroAngleMoa(&ctx), ctx.zero_angle);
  EXPECT_DOUBLE_EQ(LobContextZeroAzimuthMoa(&ctx), ctx.zero_azimuth);
  EXPECT_TRUE(std::isnan(LobContextStabilityFactor(&ctx)));
  EXPECT_DOUBLE_EQ(LobContextAerodynamicJumpMoa(&ctx), 0.0);
}

void ExpectSplineBufferRejectionsAndCopy(const LobContext& ctx) {
  constexpr float kSentinelCoef = -7.0F;
  std::array<float, LOB_SPLINE_SEGMENTS * 4U> coefs{};
  coefs.fill(kSentinelCoef);
  EXPECT_EQ(LobContextSplineCoefficients(&ctx, nullptr, coefs.size()), 0U);
  EXPECT_EQ(LobContextSplineCoefficients(&ctx, coefs.data(), coefs.size() - 1U),
            0U);
  EXPECT_FLOAT_EQ(coefs[0], kSentinelCoef);
  EXPECT_EQ(LobContextSplineCoefficients(&ctx, coefs.data(), coefs.size()),
            coefs.size());
  EXPECT_TRUE(std::equal(coefs.begin(), coefs.end(), &ctx.drags[0]));
}

void ExpectOutputRowEqual(const LobOutput& actual, const LobOutput& expected,
                          bool check_deflection) {
  EXPECT_DOUBLE_EQ(actual.velocity, expected.velocity);
  EXPECT_DOUBLE_EQ(actual.elevation, expected.elevation);
  if (check_deflection) {
    EXPECT_DOUBLE_EQ(actual.deflection, expected.deflection);
  }
  EXPECT_DOUBLE_EQ(actual.time_of_flight, expected.time_of_flight);
}

void ExpectForwardEqual(const LobContext& src, const LobContext& dst) {
  const std::array<uint32_t, 3> kRanges = {0U, 900U, 3000U};
  std::array<LobOutput, 3> src_fwd{};
  std::array<LobOutput, 3> dst_fwd{};
  EXPECT_EQ(LobSolve(&src, kRanges.data(), src_fwd.data(), kRanges.size()), 3U);
  EXPECT_EQ(LobSolve(&dst, kRanges.data(), dst_fwd.data(), kRanges.size()), 3U);
  for (size_t i = 0; i < 3U; ++i) {
    ExpectOutputRowEqual(dst_fwd.at(i), src_fwd.at(i),
                         /*check_deflection=*/true);
  }
}

void ExpectElrEqual(const LobContext& src, const LobContext& dst) {
  const std::array<uint32_t, 3> kRanges = {0U, 900U, 3000U};
  std::array<LobOutput, 3> src_elr{};
  std::array<LobOutput, 3> dst_elr{};
  EXPECT_EQ(LobSolveELR(&src, kRanges.data(), src_elr.data(), kRanges.size()),
            3U);
  EXPECT_EQ(LobSolveELR(&dst, kRanges.data(), dst_elr.data(), kRanges.size()),
            3U);
  for (size_t i = 0; i < 3U; ++i) {
    ExpectOutputRowEqual(dst_elr.at(i), src_elr.at(i),
                         /*check_deflection=*/false);
  }
}

void VerifySplineRoundTrip(const LobContext& src) {
  ASSERT_EQ(src.error, kLobErrorNone);
  std::array<float, LOB_SPLINE_SEGMENTS * 4U> coefs{};
  ASSERT_EQ(LobContextSplineCoefficients(&src, coefs.data(), coefs.size()),
            coefs.size());

  LobBuilder rebuilt_builder{};
  LobBuilderInit(&rebuilt_builder);
  LobBuilderSplineCoefficients(&rebuilt_builder, coefs.data());
  LobBuilderInitialVelocityFps(&rebuilt_builder, src.velocity);
  LobBuilderZeroAngleMOA(&rebuilt_builder, src.zero_angle);
  LobContext dst{};
  LobBuilderBuild(&rebuilt_builder, &dst);
  LobBuilderDestroy(&rebuilt_builder);
  ASSERT_EQ(dst.error, kLobErrorNone);

  ExpectForwardEqual(src, dst);
  ExpectElrEqual(src, dst);
}

}  // namespace

TEST(CApiTest, ContextAccessorsReturnExactValuesAndRejectShortBuffer) {
  const LobContext kCtx = BuildNonStandardAtmosphereContext();
  ASSERT_EQ(kCtx.error, kLobErrorNone);
  ExpectContextMatchesFields(kCtx);
  ExpectSplineBufferRejectionsAndCopy(kCtx);
}

TEST(CApiTest, ContextSplineCoefficientsRoundTripBitIdentical) {
  constexpr double kInitialVelocityFps = 2850.0;
  constexpr double kZeroAngleMoa = 5.0;
  constexpr double kG7Bc = 0.275;
  constexpr double kTableBc = 0.5;

  {
    LobBuilder b{};
    LobBuilderInit(&b);
    LobBuilderBallisticCoefficientPsi(&b, kG7Bc);
    LobBuilderBCDragFunction(&b, kLobDragFunctionG7);
    LobBuilderInitialVelocityFps(&b, kInitialVelocityFps);
    LobBuilderZeroAngleMOA(&b, kZeroAngleMoa);
    LobContext ctx{};
    LobBuilderBuild(&b, &ctx);
    LobBuilderDestroy(&b);
    VerifySplineRoundTrip(ctx);
  }
  {
    const std::array<float, 4> kMachs = {0.5F, 1.0F, 1.5F, 3.0F};
    const std::array<float, 4> kDrags = {0.14F, 0.36F, 0.32F, 0.24F};
    LobBuilder b{};
    LobBuilderInit(&b);
    LobBuilderSplineFitTable(&b, kMachs.data(), kDrags.data(), kMachs.size());
    LobBuilderBallisticCoefficientPsi(&b, kTableBc);
    LobBuilderInitialVelocityFps(&b, kInitialVelocityFps);
    LobBuilderZeroAngleMOA(&b, kZeroAngleMoa);
    LobContext ctx{};
    LobBuilderBuild(&b, &ctx);
    LobBuilderDestroy(&b);
    VerifySplineRoundTrip(ctx);
  }
  {
    const std::array<float, 3> kMaxFps = {1800.0F, 2400.0F, 3000.0F};
    const std::array<float, 3> kBcs = {0.25F, 0.27F, 0.29F};
    LobBuilder b{};
    LobBuilderInit(&b);
    LobBuilderBCDragFunction(&b, kLobDragFunctionG7);
    LobBuilderBCVelocityBands(&b, kMaxFps.data(), kBcs.data(), kMaxFps.size());
    LobBuilderInitialVelocityFps(&b, kInitialVelocityFps);
    LobBuilderZeroAngleMOA(&b, kZeroAngleMoa);
    LobContext ctx{};
    LobBuilderBuild(&b, &ctx);
    LobBuilderDestroy(&b);
    VerifySplineRoundTrip(ctx);
  }
}

}  // namespace tests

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
