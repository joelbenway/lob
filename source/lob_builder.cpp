// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

#include "boatright.hpp"
#include "calc.hpp"
#include "constants.hpp"
#include "eng_units.hpp"
#include "gauss_legendre.hpp"
#include "helpers.hpp"
#include "litz.hpp"
#include "lob/lob.h"
#include "solve_angle.hpp"
#include "splines.hpp"

namespace lob {

namespace {

enum class DragTableMode : uint8_t {
  kBcBands,
  kCustomTable,
  kNativeCoefs,
  kStandard,
};

enum class WindTableMode : uint8_t {
  kProfile,
  kUniform,
};

constexpr double kMinBallisticCoefficient = 1e-4;
constexpr double kMaxBallisticCoefficient = 1e5;
constexpr double kMinAirPressureInHg = 1e-2;
constexpr double kMaxAirPressureInHg = 1000.0;
constexpr double kMinFiringSiteTempDegF = -200.0;
constexpr double kMaxTemperatureDegF = 300.0;
constexpr double kMinWindPointHeightFt = 1e-3;
constexpr double kMaxWindSpeedFps = 1e5;
constexpr double kMaxOpticOffsetIn = 1e5;
constexpr double kMaxZeroImpactHeightIn = 1e5;
constexpr double kMaxZeroDistanceYds = 20000.0;
constexpr double kMaxTimeSec = 3600.0;
constexpr double kMinDiameterIn = 1e-2;
constexpr double kMaxDiameterIn = 1e3;
constexpr double kMinBaseDiameterIn = 1e-3;
constexpr double kMinLengthIn = 1e-2;
constexpr double kMaxLengthIn = 1e4;
constexpr double kMinMassGrains = 1e-2;
constexpr double kMaxMassGrains = 1e9;
constexpr double kMaxInitialVelocityFps = 65535.0;
constexpr double kMinOgiveRtR = 0.01;
constexpr double kMaxStabilityFactor = 1e6;
constexpr double kMaxBoatrightStability = 1e4;

bool HasLateralPerturbation(const LobContext& ctx) noexcept {
  if (std::fabs(ctx.coriolis.sin_l) > 0.0 ||
      std::fabs(ctx.coriolis.cos_l_cos_a) > 0.0) {
    return true;
  }
  return std::any_of(
      std::begin(ctx.wind_nodes), std::end(ctx.wind_nodes),
      [](const LobWindNode& node) { return std::fabs(node.z_fps) > 0.0; });
}

bool HasCoupledLateralZero(const LobContext& ctx) noexcept {
  return HasLateralPerturbation(ctx) ||
         (std::fabs(ctx.optic_offset) > 0.0 && !AreEqual(ctx.gravity.x, 0.0));
}

}  // namespace

class Impl {
 public:
  LbsPerCuFtT air_density_lbs_per_cu_ft{NaN()};
  FeetT altitude_ft{NaN()};
  FeetT altitude_of_barometer_ft{NaN()};
  FeetT altitude_of_thermometer_ft{NaN()};
  RadiansT azimuth_rad{NaN()};
  PmsiT ballistic_coefficient_psi{NaN()};
  InchT base_diameter_in{NaN()};
  InHgT air_pressure_in_hg{NaN()};
  InchT diameter_in{NaN()};
  RadiansT latitude_rad{NaN()};
  InchT length_in{NaN()};
  LbsT mass_lbs{NaN()};
  SecT max_time_sec{NaN()};
  InchT meplat_diameter_in{NaN()};
  FtLbsT minimum_energy_ft_lbs{NaN()};
  FpsT minimum_speed_fps{NaN()};
  InchT nose_length_in{NaN()};
  double ogive_rtr{NaN()};
  FeetT optic_height_ft{NaN()};
  FeetT optic_offset_ft{NaN()};
  RadiansT range_angle_rad{NaN()};
  PercentT relative_humidity_percent{NaN()};
  InchT tail_length_in{NaN()};
  DegFT temperature_deg_f{NaN()};
  InchPerTwistT twist_inches_per_turn{NaN()};
  FpsT velocity_fps{NaN()};
  RadiansT wind_heading_rad{NaN()};
  FpsT wind_speed_fps{NaN()};
  MoaT zero_angle_moa{NaN()};
  MoaT zero_azimuth_moa{NaN()};
  FeetT zero_distance_ft{NaN()};
  FeetT zero_impact_height{NaN()};

  const LobWindPoint* wind_profile_points{nullptr};
  size_t wind_profile_count{0};
  double wind_shear_exponent{0.0};
  size_t table_count{0};
  const float* table_xs{nullptr};
  const float* table_ys{nullptr};

  uint16_t step_size_in{0};
  LobAtmosphereReferenceT atmosphere_reference{
      kLobAtmosphereReferenceArmyStandardMetro};
  LobDragFunctionT drag_function{kLobDragFunctionG1};
  DragTableMode drag_table_mode{DragTableMode::kStandard};
  WindTableMode wind_table_mode{WindTableMode::kUniform};
  bool wind_profile_uses_heading{false};
};

namespace {

Impl* Pimpl(LobBuilder* pbuilder) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return reinterpret_cast<Impl*>(&pbuilder->buffer);
}

const Impl* Pimpl(const LobBuilder* pbuilder) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return reinterpret_cast<const Impl*>(&pbuilder->buffer);
}

// Copy-construct from a stack default so placement-new uses Impl's trivial
// copy constructor and avoids a throwing-default-ctor EH cleanup branch.
void ConstructDefaultImpl(LobBuilder* pbuilder) {
  const Impl kDefault{};
  ::new (&pbuilder->buffer) Impl(kDefault);
}

void BuildDynamicDensity(DegFT temperature_at_firing_site, LobContext* pout) {
  assert(pout != nullptr);
  constexpr double kInvLapseDenom =
      (1.0 / isa::kGasConstantAir) -
      (isa::kLapseDegFPerFt / kStandardGravityFtPerSecSq);
  const DegRT kTemp = DegRT(temperature_at_firing_site);
  assert(kTemp.Value() > 0.0);
  pout->k_lapse = kInvLapseDenom / kTemp.Value();
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void BuildEnvironment(Impl* pimpl, LobContext* pout,
                      FeetT* paltitude_of_firing_site) {
  assert(pimpl != nullptr && pout != nullptr &&
         paltitude_of_firing_site != nullptr);
  FeetT altitude_of_firing_site = FeetT(0);
  FeetT altitude_of_barometer = FeetT(0);
  FeetT altitude_of_thermometer = FeetT(0);
  DegFT temperature_at_firing_site = DegFT(isa::kSeaLevelDegF);
  DegFT temperature_at_barometer = DegFT(isa::kSeaLevelDegF);
  InHgT pressure_at_firing_site = InHgT(isa::kSeaLevelPressureInHg);

  if (std::isnan(pimpl->range_angle_rad)) {
    pimpl->range_angle_rad = RadiansT(DegreesT(0));
  }

  if (!std::isfinite(pimpl->range_angle_rad.Value())) {
    pout->error = kLobErrorRangeAngleOOR;
    return;
  }

  const bool kRangeAngleValid = pimpl->range_angle_rad > DegreesT(-90.0) &&
                                pimpl->range_angle_rad < DegreesT(90.0);
  if (!kRangeAngleValid) {
    pout->error = kLobErrorRangeAngleOOR;
    return;
  }

  auto is_altitude_valid = [](FeetT altitude) -> bool {
    return std::isfinite(altitude.Value()) &&
           FeetT(-isa::kStratosphereAltitudeFt) < altitude &&
           altitude < FeetT(isa::kStratosphereAltitudeFt);
  };

  if (!std::isnan(pimpl->altitude_ft)) {
    if (!is_altitude_valid(pimpl->altitude_ft)) {
      pout->error = kLobErrorAltitudeOfFiringSiteOOR;
      return;
    }
    altitude_of_firing_site = pimpl->altitude_ft;
  }

  if (!std::isnan(pimpl->altitude_of_barometer_ft)) {
    if (!is_altitude_valid(pimpl->altitude_of_barometer_ft)) {
      pout->error = kLobErrorAltitudeOfBarometerOOR;
      return;
    }
    altitude_of_barometer = pimpl->altitude_of_barometer_ft;
  } else {
    altitude_of_barometer = altitude_of_firing_site;
  }

  if (!std::isnan(pimpl->altitude_of_thermometer_ft)) {
    if (!is_altitude_valid(pimpl->altitude_of_thermometer_ft)) {
      pout->error = kLobErrorAltitudeOfThermometerOOR;
      return;
    }
    altitude_of_thermometer = pimpl->altitude_of_thermometer_ft;
  } else {
    altitude_of_thermometer = altitude_of_firing_site;
  }

  if (altitude_of_firing_site > FeetT(0) ||
      altitude_of_firing_site < FeetT(0)) {
    temperature_at_firing_site = CalculateTemperatureAtAltitude(
        altitude_of_firing_site, DegFT(isa::kSeaLevelDegF));
    if (std::isnan(pimpl->air_pressure_in_hg)) {
      pressure_at_firing_site = BarometricFormula(
          altitude_of_firing_site, InHgT(isa::kSeaLevelPressureInHg),
          DegFT(isa::kSeaLevelDegF));
    }
  }

  if (!std::isnan(pimpl->temperature_deg_f)) {
    if (!std::isfinite(pimpl->temperature_deg_f.Value()) ||
        pimpl->temperature_deg_f <= DegFT(kAbsoluteZeroDegF) ||
        pimpl->temperature_deg_f > DegFT(kMaxTemperatureDegF)) {
      pout->error = kLobErrorAltitudeOfThermometerOOR;
      return;
    }
    temperature_at_firing_site = CalculateTemperatureAtAltitude(
        altitude_of_firing_site - altitude_of_thermometer,
        pimpl->temperature_deg_f);
    temperature_at_barometer = CalculateTemperatureAtAltitude(
        altitude_of_barometer - altitude_of_thermometer,
        pimpl->temperature_deg_f);
  }

  if (!std::isnan(pimpl->air_pressure_in_hg)) {
    if (!std::isfinite(pimpl->air_pressure_in_hg.Value()) ||
        pimpl->air_pressure_in_hg < InHgT(kMinAirPressureInHg) ||
        pimpl->air_pressure_in_hg > InHgT(kMaxAirPressureInHg)) {
      pout->error = kLobErrorAirPressureOOR;
      return;
    }
    if (temperature_at_barometer < DegFT(kMinFiringSiteTempDegF) ||
        temperature_at_barometer > DegFT(kMaxTemperatureDegF)) {
      pout->error = kLobErrorAltitudeOfThermometerOOR;
      return;
    }
    pressure_at_firing_site =
        BarometricFormula(altitude_of_firing_site - altitude_of_barometer,
                          pimpl->air_pressure_in_hg, temperature_at_barometer);
  }

  assert(std::isfinite(pressure_at_firing_site.Value()) &&
         pressure_at_firing_site > InHgT(0.0));

  if (temperature_at_firing_site < DegFT(kMinFiringSiteTempDegF) ||
      temperature_at_firing_site > DegFT(kMaxTemperatureDegF)) {
    pout->error = kLobErrorAltitudeOfThermometerOOR;
    return;
  }

  if (std::isnan(pimpl->relative_humidity_percent)) {
    pimpl->relative_humidity_percent = PercentT(isa::kSeaLevelHumidityPercent);
  }

  if (!std::isfinite(pimpl->relative_humidity_percent.Value()) ||
      pimpl->relative_humidity_percent < PercentT(0.0) ||
      pimpl->relative_humidity_percent > PercentT(100.0)) {
    pout->error = kLobErrorHumidityOOR;
    return;
  }

  const double kAirDensityRatio = CalculateAirDensityRatio(
      pressure_at_firing_site, temperature_at_firing_site);

  const InHgT kWaterVaporSaturationPressureInHg =
      pimpl->relative_humidity_percent > PercentT(0.0)
          ? CalculateWaterVaporSaturationPressure(temperature_at_firing_site)
          : InHgT(0.0);
  const double kHumidityCorrection =
      pimpl->relative_humidity_percent > PercentT(0.0)
          ? CalculateAirDensityRatioHumidityCorrection(
                pimpl->relative_humidity_percent,
                kWaterVaporSaturationPressureInHg)
          : 1.0;
  if (kHumidityCorrection <= 0.0) {
    pout->error = kLobErrorHumidityOOR;
    return;
  }
  const double kSpeedOfSoundCorrection =
      pimpl->relative_humidity_percent > PercentT(0.0)
          ? CalculateSpeedOfSoundHumidityCorrection(
                pimpl->relative_humidity_percent,
                kWaterVaporSaturationPressureInHg)
          : 1.0;

  const LbsPerCuFtT kAirDensity(isa::kSeaLevelAirDensityLbsPerCuFt *
                                kAirDensityRatio * kHumidityCorrection);

  pimpl->air_density_lbs_per_cu_ft = kAirDensity;

  const FpsT kSpeedOfSound =
      CalculateSpeedOfSoundInAir(temperature_at_firing_site) *
      kSpeedOfSoundCorrection;

  pout->speed_of_sound = kSpeedOfSound.Value();

  *paltitude_of_firing_site = altitude_of_firing_site;
  BuildDynamicDensity(temperature_at_firing_site, pout);
}

void BuildGravity(const Impl* pimpl, FeetT altitude_of_firing_site,
                  LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);
  const bool kHasLat = !std::isnan(pimpl->latitude_rad);
  const bool kHasAlt = !std::isnan(pimpl->altitude_ft);
  double g_site_fps2 = kStandardGravityFtPerSecSq;

  if (kHasLat || kHasAlt) {
    const RadiansT kLat =
        kHasLat ? pimpl->latitude_rad : RadiansT(DegreesT(45.0));
    const FpsSqT kSeaLevelG = kHasLat ? CalculateNormalGravityWgs84(kLat)
                                      : FpsSqT(kStandardGravityFtPerSecSq);
    const FeetT kAlt = kHasAlt ? altitude_of_firing_site : FeetT(0.0);
    const FpsSqT kSiteG =
        CalculateGravityAtAltitudeCassinis(kAlt, kSeaLevelG, kLat);
    g_site_fps2 = kSiteG.Value();
    assert(std::isfinite(g_site_fps2) && g_site_fps2 > 0.0);

    const double kSinLat = std::sin(kLat.Value());
    const double kSin2 = kSinLat * kSinLat;
    const double kHeightM = MeterT(kAlt).Value();
    constexpr double kFtToM = MeterT(FeetT(1.0)).Value();
    const double kSiteMps2 = MeterT(FeetT(g_site_fps2)).Value();
    constexpr double kFtToM2 = kFtToM * kFtToM;
    constexpr double kFtToM4 = kFtToM2 * kFtToM2;
    const double kGrad = gravity::kCassinisA1 - (gravity::kCassinisA2 * kSin2) -
                         (2.0 * gravity::kCassinisB * kHeightM);
    pout->gravity_c1 = (kFtToM2 * kGrad) / (kSiteMps2 * kSiteMps2);
    pout->gravity_c2 =
        (kFtToM4 * gravity::kCassinisB) / (kSiteMps2 * kSiteMps2 * kSiteMps2);
  } else {
    pout->gravity_c1 = 0.0;
    pout->gravity_c2 = 0.0;
  }

  if (!(pimpl->range_angle_rad > RadiansT(0) ||
        pimpl->range_angle_rad < RadiansT(0))) {
    pout->gravity.x = 0.0;
    pout->gravity.y = -g_site_fps2;
  } else {
    pout->gravity.x = -g_site_fps2 * std::sin(pimpl->range_angle_rad.Value());
    pout->gravity.y = -g_site_fps2 * std::cos(pimpl->range_angle_rad.Value());
  }
}

double ContextGravityMagnitude(const LobContext& ctx) noexcept {
  return std::hypot(ctx.gravity.x, ctx.gravity.y);
}

RadiansT HeadingDegToRad(double value) {
  if (!std::isfinite(value)) {
    return RadiansT(value);
  }
  const double kFullTurn = static_cast<double>(kDegreesPerTurn);
  const double kQuarterTurn = kFullTurn / 4.0;
  double angle =
      std::fmod(-std::fmod(value, kFullTurn) + kQuarterTurn, kFullTurn);
  if (angle < 0.0) {
    angle += kFullTurn;
  }
  return RadiansT(DegreesT(angle));
}

RadiansT ValidatedHeadingDegToRad(double value) {
  if (std::isnan(value)) {
    return RadiansT(value);
  }
  if (!std::isfinite(value) ||
      std::fabs(value) > static_cast<double>(kDegreesPerTurn)) {
    return RadiansT(std::numeric_limits<double>::infinity());
  }
  return HeadingDegToRad(value);
}

RadiansT ValidatedOriginDegToRad(double value) {
  if (std::isnan(value)) {
    return RadiansT(value);
  }
  if (!std::isfinite(value) ||
      std::fabs(value) > static_cast<double>(kDegreesPerTurn)) {
    return RadiansT(std::numeric_limits<double>::infinity());
  }
  return HeadingDegToRad(value + (static_cast<double>(kDegreesPerTurn) / 2.0));
}

LobErrorT ValidateWindProfile(Impl* pimpl) {
  assert(pimpl != nullptr);
  if (pimpl->wind_profile_points == nullptr || pimpl->wind_profile_count == 0 ||
      pimpl->wind_profile_count > LOB_WIND_POINTS) {
    return pimpl->wind_profile_count > LOB_WIND_POINTS
               ? kLobErrorWindProfileTooLong
               : kLobErrorWindProfileInvalid;
  }
  for (size_t i = 0; i < pimpl->wind_profile_count; i++) {
    const LobWindPoint& point = pimpl->wind_profile_points[i];
    if (!std::isfinite(point.range_ft) || !std::isfinite(point.origin_deg) ||
        !std::isfinite(point.speed_mph) ||
        (!std::isnan(point.height_ft) && !std::isfinite(point.height_ft))) {
      return kLobErrorWindProfileInvalid;
    }
    if (i == 0) {
      if (std::fabs(point.range_ft) > 0.0) {
        return kLobErrorWindProfileNotMonotonic;
      }
    } else if (!(point.range_ft > pimpl->wind_profile_points[i - 1].range_ft)) {
      return kLobErrorWindProfileNotMonotonic;
    }
    // Whole feet within uint32 storage (monotonicity rules out negatives).
    const double kTruncatedRange = std::floor(point.range_ft);
    if (point.range_ft > kTruncatedRange ||
        !(point.range_ft <=
          static_cast<double>(std::numeric_limits<uint32_t>::max()))) {
      return kLobErrorWindProfileInvalid;
    }
    if (!std::isnan(point.height_ft) &&
        !(point.height_ft >= kMinWindPointHeightFt)) {
      return kLobErrorWindProfileInvalid;
    }
  }
  return kLobErrorNone;
}

LobErrorT ValidateCustomTable(Impl* pimpl) {
  assert(pimpl != nullptr);
  if (pimpl->table_count < 2) {
    return kLobErrorMachDragTableTooShort;
  }
  for (size_t i = 0; i < pimpl->table_count; i++) {
    const float kX = pimpl->table_xs[i];
    const float kY = pimpl->table_ys[i];
    if (kX < 0.0F || kY < 0.0F || !std::isfinite(kX) || !std::isfinite(kY)) {
      return kLobErrorMachDragTableInvalid;
    }
    if (i > 0 && kX <= pimpl->table_xs[i - 1]) {
      return kLobErrorMachDragTableNotMonotonic;
    }
  }
  return kLobErrorNone;
}

bool IsSplineValueValid(const float* seg, float t) {
  const float kVal = spline::detail::PolyVal(seg, t);
  return std::isfinite(kVal) && kVal >= 0.0F;
}

bool IsCriticalPointValid(const float* seg, float h, double t) {
  if (t <= 0.0 || t >= static_cast<double>(h)) {
    return true;
  }
  return IsSplineValueValid(seg, static_cast<float>(t));
}

bool IsSegmentValid(const float* seg, float h) {
  if (!IsSplineValueValid(seg, 0.0F) || !IsSplineValueValid(seg, h)) {
    return false;
  }
  const double kA = 3.0 * static_cast<double>(seg[3]);
  const double kB = 2.0 * static_cast<double>(seg[2]);
  const auto kC = static_cast<double>(seg[1]);
  // Ordered float comparisons avoid -Werror=float-equal.
  if (kA > 0.0 || kA < 0.0) {
    // Inner Horner quadratic c1 + t*(c2 + t*c3) peaks/dips at -c2 / (2*c3).
    constexpr double kTwo = 2.0;
    const double kInflect =
        -static_cast<double>(seg[2]) / (kTwo * static_cast<double>(seg[3]));
    if (!IsCriticalPointValid(seg, h, kInflect)) {
      return false;
    }
    const double kDisc = (kB * kB) - (4.0 * kA * kC);
    if (kDisc >= 0.0) {
      const double kSqrtDisc = std::sqrt(kDisc);
      const double kQ = -0.5 * (kB + std::copysign(kSqrtDisc, kB));
      if ((kQ > 0.0 || kQ < 0.0) && (!IsCriticalPointValid(seg, h, kQ / kA) ||
                                     !IsCriticalPointValid(seg, h, kC / kQ))) {
        return false;
      }
    }
    return true;
  }
  if (kB > 0.0 || kB < 0.0) {
    return IsCriticalPointValid(seg, h, -kC / kB);
  }
  return true;
}

bool HasValidNonNegativeSpline(const float* coefs) {
  if (std::any_of(coefs, coefs + spline::kCoefsSize,
                  [](float v) { return !std::isfinite(v); })) {
    return false;
  }
  for (size_t i = 0; i < spline::kSegmentCount; ++i) {
    const float kH = spline::kKnots.at(i + 1) - spline::kKnots.at(i);
    if (!IsSegmentValid(&coefs[4 * i], kH)) {
      return false;
    }
  }
  return true;
}

LobErrorT BuildCustomTableSpline(Impl* pimpl, LobContext* pout) {
  spline::Build(pimpl->table_xs, pimpl->table_ys, pimpl->table_count,
                spline::kKnots.data(), spline::kKnotCount, &pout->drags[0]);
  if (!HasValidNonNegativeSpline(&pout->drags[0])) {
    return kLobErrorMachDragTableInvalid;
  }
  return kLobErrorNone;
}

LobErrorT ValidateBcBands(Impl* pimpl) {
  assert(pimpl != nullptr);
  if (pimpl->table_count < 2) {
    return kLobErrorBcBandsTooShort;
  }
  if (pimpl->table_count > spline::kKnotCount) {
    return kLobErrorBcBandsInvalid;
  }
  for (size_t i = 0; i < pimpl->table_count; i++) {
    const float kX = pimpl->table_xs[i];
    const float kY = pimpl->table_ys[i];
    if (!std::isfinite(kX) || !std::isfinite(kY) || kX <= 0.0F ||
        kY < static_cast<float>(kMinBallisticCoefficient) ||
        kY > static_cast<float>(kMaxBallisticCoefficient)) {
      return kLobErrorBcBandsInvalid;
    }
    if (i > 0 && kX <= pimpl->table_xs[i - 1]) {
      return kLobErrorBcBandsNotMonotonic;
    }
  }
  return kLobErrorNone;
}

LobErrorT BuildBcBandsSpline(
    Impl* pimpl, LobContext* pout,
    const std::array<float, spline::kCoefsSize>* coefs) {
  const auto kSos = static_cast<float>(pout->speed_of_sound);
  if (pimpl->table_xs[pimpl->table_count - 1] / kSos >= spline::kKnots.back()) {
    return kLobErrorBcBandsInvalid;
  }
  const auto kConvert =
      pimpl->atmosphere_reference == kLobAtmosphereReferenceArmyStandardMetro
          ? static_cast<float>(kArmyToIcaoBcConversionFactor)
          : 1.0F;
  std::array<float, spline::kKnotCount> machs{};
  std::array<float, spline::kKnotCount> bcs{};
  for (size_t i = 0; i < pimpl->table_count; i++) {
    machs.at(i) = pimpl->table_xs[i] / kSos;
    bcs.at(i) = pimpl->table_ys[i] * kConvert;
  }
  if (!(machs[0] > 0.0F)) {
    return kLobErrorBcBandsInvalid;
  }
  for (size_t i = 1; i < pimpl->table_count; i++) {
    if (!(machs.at(i) > machs.at(i - 1))) {
      return kLobErrorBcBandsInvalid;
    }
  }
  std::array<float, spline::kCoefsSize> scale_coefs{};
  spline::MakeRetardationCoefs(machs.data(), bcs.data(), pimpl->table_count,
                               scale_coefs.data());
  spline::CurveView scaling_curve(spline::kKnots, scale_coefs);
  spline::CurveView drag_curve(spline::kKnots, *coefs);
  auto merged_curve = spline::Merge(scaling_curve, drag_curve);
  std::copy_n(merged_curve.data(), spline::kCoefsSize, &pout->drags[0]);
  if (!HasValidNonNegativeSpline(&pout->drags[0])) {
    return kLobErrorBcBandsInvalid;
  }
  return kLobErrorNone;
}

LobErrorT BuildNativeSpline(const float* src, LobContext* pout) {
  assert(src != nullptr && pout != nullptr);
  if (!HasValidNonNegativeSpline(src)) {
    return kLobErrorSplineCoefsInvalid;
  }
  std::copy_n(src, spline::kCoefsSize, &pout->drags[0]);
  return kLobErrorNone;
}

void BuildSpline(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  const std::array<float, spline::kCoefsSize>* coefs{nullptr};
  switch (pimpl->drag_function) {
    case kLobDragFunctionG2:
      coefs = &spline::kG2Coefs;
      break;
    case kLobDragFunctionG5:
      coefs = &spline::kG5Coefs;
      break;
    case kLobDragFunctionG6:
      coefs = &spline::kG6Coefs;
      break;
    case kLobDragFunctionG7:
      coefs = &spline::kG7Coefs;
      break;
    case kLobDragFunctionG8:
      coefs = &spline::kG8Coefs;
      break;
    default:
      coefs = &spline::kG1Coefs;
      break;
  }

  if (pimpl->drag_table_mode == DragTableMode::kCustomTable) {
    const LobErrorT kErr = ValidateCustomTable(pimpl);
    if (kErr != kLobErrorNone) {
      pout->error = kErr;
      return;
    }
    const LobErrorT kBuildErr = BuildCustomTableSpline(pimpl, pout);
    if (kBuildErr != kLobErrorNone) {
      pout->error = kBuildErr;
      return;
    }
    return;
  }

  if (pimpl->drag_table_mode == DragTableMode::kBcBands) {
    const LobErrorT kErr = ValidateBcBands(pimpl);
    if (kErr != kLobErrorNone) {
      pout->error = kErr;
      return;
    }
    const LobErrorT kBuildErr = BuildBcBandsSpline(pimpl, pout, coefs);
    if (kBuildErr != kLobErrorNone) {
      pout->error = kBuildErr;
      return;
    }
    return;
  }

  if (pimpl->drag_table_mode == DragTableMode::kNativeCoefs) {
    assert(pimpl->table_ys != nullptr);
    const LobErrorT kErr = BuildNativeSpline(pimpl->table_ys, pout);
    if (kErr != kLobErrorNone) {
      pout->error = kErr;
      return;
    }
    return;
  }

  if (pimpl->ballistic_coefficient_psi.IsNaN()) {
    pout->error = kLobErrorBallisticCoefficientRequired;
    return;
  }

  if (!std::isfinite(pimpl->ballistic_coefficient_psi.Value()) ||
      pimpl->ballistic_coefficient_psi < PmsiT(kMinBallisticCoefficient) ||
      pimpl->ballistic_coefficient_psi > PmsiT(kMaxBallisticCoefficient)) {
    pout->error = kLobErrorBallisticCoefficientOOR;
    return;
  }

  const double kConvert =
      pimpl->atmosphere_reference == kLobAtmosphereReferenceArmyStandardMetro
          ? kArmyToIcaoBcConversionFactor
          : 1.0;

  const float kScale =
      (pimpl->ballistic_coefficient_psi * kConvert).Inverse().Float();

  for (size_t i = 0; i < spline::kCoefsSize; ++i) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
    pout->drags[i] = (*coefs)[i] * kScale;
  }
}

void BuildCoefficients(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  assert(!pimpl->air_density_lbs_per_cu_ft.IsNaN());
  constexpr double kDragScale =
      CalculateCdCoefficient(LbsPerCuFtT(1), PmsiT(1));
  pout->drag_coeff = pimpl->air_density_lbs_per_cu_ft.Value() * kDragScale;
}
void BuildProfileWind(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  const LobErrorT kErr = ValidateWindProfile(pimpl);
  if (kErr != kLobErrorNone) {
    pout->error = kErr;
    return;
  }

  const double kCos = std::cos(pimpl->range_angle_rad.Value());
  const double kSin = std::sin(pimpl->range_angle_rad.Value());

  // Raw pointer: count is runtime-validated (pro-bounds-constant-array-index).
  LobWindNode* wind_nodes = &pout->wind_nodes[0];

  for (size_t i = 0; i < pimpl->wind_profile_count; i++) {
    const LobWindPoint& point = pimpl->wind_profile_points[i];
    const double kHeightFactor =
        std::isnan(point.height_ft)
            ? 1.0
            : CalculatePowerLawWindFactor(FeetT(kWindReferenceHeightFt),
                                          FeetT(point.height_ft),
                                          pimpl->wind_shear_exponent);
    const double kSpeedFps = FpsT(MphT(point.speed_mph)).Value();
    const double kEffectiveSpeedFps = kSpeedFps * kHeightFactor;
    if (!std::isfinite(kEffectiveSpeedFps) ||
        std::abs(kEffectiveSpeedFps) > kMaxWindSpeedFps) {
      pout->error = kLobErrorWindProfileInvalid;
      return;
    }
    double hx = 0.0;
    double hz = 0.0;
    if (std::fabs(kSpeedFps) > 0.0) {
      const double kFullTurn = static_cast<double>(kDegreesPerTurn);
      const double kWrappedDeg = std::fmod(point.origin_deg, kFullTurn);
      const double kPointDeg =
          kWrappedDeg +
          (pimpl->wind_profile_uses_heading ? 0.0 : kFullTurn / 2.0);
      const double kHeadingRad = HeadingDegToRad(kPointDeg).Value();
      hx = FpsT(kSpeedFps * std::sin(kHeadingRad)).Value() * kHeightFactor;
      hz = FpsT(kSpeedFps * std::cos(kHeadingRad)).Value() * kHeightFactor;
    }
    wind_nodes[i].range_ft = static_cast<uint32_t>(point.range_ft);
    wind_nodes[i].x_fps = hx * kCos;
    wind_nodes[i].y_fps = -hx * kSin;
    wind_nodes[i].z_fps = hz;
  }
  pout->wind_count = static_cast<uint8_t>(pimpl->wind_profile_count);
}

void BuildUniformWind(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  if (std::isnan(pimpl->wind_heading_rad)) {
    pimpl->wind_heading_rad = HeadingDegToRad(0.0);
  }

  const DegreesT kFullTurn(kDegreesPerTurn);
  if (!std::isfinite(pimpl->wind_heading_rad.Value()) ||
      pimpl->wind_heading_rad > kFullTurn ||
      pimpl->wind_heading_rad < kFullTurn * -1) {
    pout->error = kLobErrorWindHeadingOOR;
    return;
  }

  if (std::isnan(pimpl->wind_speed_fps)) {
    pimpl->wind_speed_fps = FpsT(0);
  }

  if (!std::isfinite(pimpl->wind_speed_fps.Value()) ||
      std::abs(pimpl->wind_speed_fps.Value()) > kMaxWindSpeedFps) {
    pout->error = kLobErrorWindProfileInvalid;
    return;
  }

  LobWindNode* wind_nodes = &pout->wind_nodes[0];
  wind_nodes[0].range_ft = 0U;

  if (!(pimpl->wind_speed_fps > FpsT(0) || pimpl->wind_speed_fps < FpsT(0))) {
    wind_nodes[0].x_fps = 0.0;
    wind_nodes[0].y_fps = 0.0;
    wind_nodes[0].z_fps = 0.0;
  } else {
    const double kWindXFps =
        FpsT(pimpl->wind_speed_fps * std::sin(pimpl->wind_heading_rad.Value()))
            .Value();
    const double kWindZFps =
        FpsT(pimpl->wind_speed_fps * std::cos(pimpl->wind_heading_rad.Value()))
            .Value();
    wind_nodes[0].z_fps = kWindZFps;
    if (!(pimpl->range_angle_rad > RadiansT(0) ||
          pimpl->range_angle_rad < RadiansT(0))) {
      wind_nodes[0].x_fps = kWindXFps;
      wind_nodes[0].y_fps = 0.0;
    } else {
      const double kCos = std::cos(pimpl->range_angle_rad.Value());
      const double kSin = std::sin(pimpl->range_angle_rad.Value());
      wind_nodes[0].x_fps = kWindXFps * kCos;
      wind_nodes[0].y_fps = -kWindXFps * kSin;
    }
  }
  pout->wind_count = 1;
}

void BuildWind(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  constexpr double kMinWindShearExponent = 0.0;
  constexpr double kMaxWindShearExponent = 1.0;
  if (!std::isfinite(pimpl->wind_shear_exponent) ||
      pimpl->wind_shear_exponent < kMinWindShearExponent ||
      pimpl->wind_shear_exponent > kMaxWindShearExponent) {
    pout->error = kLobErrorWindProfileInvalid;
    return;
  }
  pout->wind_shear_exponent = pimpl->wind_shear_exponent;

  if (pimpl->wind_table_mode == WindTableMode::kProfile) {
    BuildProfileWind(pimpl, pout);
  } else {
    BuildUniformWind(pimpl, pout);
  }
  if (pout->error != kLobErrorNotFormed) {
    return;
  }

  if (pout->wind_count < LOB_WIND_POINTS) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-constant-array-index)
    std::memset(&pout->wind_nodes[pout->wind_count], 0,
                (LOB_WIND_POINTS - pout->wind_count) * sizeof(LobWindNode));
  }
}

void BuildOpticHeight(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);
  const FeetT kMaxOpticOffsetFt = InchT(kMaxOpticOffsetIn);
  if (!std::isnan(pimpl->optic_height_ft)) {
    if (!std::isfinite(pimpl->optic_height_ft.Value()) ||
        std::abs(pimpl->optic_height_ft.Value()) > kMaxOpticOffsetFt.Value()) {
      pout->error = kLobErrorZeroAngleOOR;
      return;
    }
    pout->optic_height = pimpl->optic_height_ft.Value();
  } else {
    constexpr FeetT kDefaultOpticHeight = InchT(1.5);
    pout->optic_height = kDefaultOpticHeight.Value();
  }
  if (!std::isnan(pimpl->optic_offset_ft)) {
    if (!std::isfinite(pimpl->optic_offset_ft.Value()) ||
        std::abs(pimpl->optic_offset_ft.Value()) > kMaxOpticOffsetFt.Value()) {
      pout->error = kLobErrorZeroAngleOOR;
      return;
    }
    pout->optic_offset = pimpl->optic_offset_ft.Value();
  } else {
    pout->optic_offset = 0.0;
  }
}

void BuildStability(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  if (!std::isfinite(pimpl->velocity_fps.Value()) ||
      pimpl->velocity_fps <= FpsT(0) ||
      pimpl->velocity_fps > FpsT(kMaxInitialVelocityFps)) {
    pout->error = kLobErrorInitialVelocityRequired;
    return;
  }

  if (!pimpl->diameter_in.IsNaN() &&
      (!std::isfinite(pimpl->diameter_in.Value()) ||
       pimpl->diameter_in < InchT(kMinDiameterIn) ||
       pimpl->diameter_in > InchT(kMaxDiameterIn))) {
    pout->error = kLobErrorDiameterOOR;
    return;
  }

  if (!pimpl->length_in.IsNaN() && (!std::isfinite(pimpl->length_in.Value()) ||
                                    pimpl->length_in < InchT(kMinLengthIn) ||
                                    pimpl->length_in > InchT(kMaxLengthIn))) {
    pout->error = kLobErrorLengthOOR;
    return;
  }

  if (!pimpl->mass_lbs.IsNaN() &&
      (!std::isfinite(pimpl->mass_lbs.Value()) ||
       pimpl->mass_lbs < LbsT(GrainT(kMinMassGrains)) ||
       pimpl->mass_lbs > LbsT(GrainT(kMaxMassGrains)))) {
    pout->error = kLobErrorMassOOR;
    return;
  }

  if (pimpl->diameter_in.IsNaN() || pimpl->length_in.IsNaN() ||
      pimpl->mass_lbs.IsNaN() || pimpl->twist_inches_per_turn.IsNaN() ||
      !std::isfinite(pimpl->twist_inches_per_turn.Value()) ||
      AreEqual(pimpl->twist_inches_per_turn, InchPerTwistT(0))) {
    return;
  }

  const double kFtp = CalculateMillerTwistRuleCorrectionFactor(
      pimpl->air_density_lbs_per_cu_ft);
  const double kSg =
      kFtp * CalculateMillerTwistRuleStabilityFactor(
                 pimpl->diameter_in, GrainT(pimpl->mass_lbs), pimpl->length_in,
                 pimpl->twist_inches_per_turn, pimpl->velocity_fps);
  assert(std::isfinite(kSg));
  if (HasGyroscopicSpin(kSg) && std::abs(kSg) <= kMaxStabilityFactor) {
    pout->stability_factor = kSg;
  }
}

void BuildCoriolis(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  if (!std::isnan(pimpl->azimuth_rad)) {
    const DegreesT kAzimuthLimit(kDegreesPerTurn);
    if (!std::isfinite(pimpl->azimuth_rad.Value()) ||
        pimpl->azimuth_rad > kAzimuthLimit ||
        pimpl->azimuth_rad < kAzimuthLimit * -1) {
      pout->error = kLobErrorAzimuthOOR;
      return;
    }
  }

  if (!std::isnan(pimpl->latitude_rad)) {
    const DegreesT kLatitudeLimit(90);
    if (!std::isfinite(pimpl->latitude_rad.Value()) ||
        pimpl->latitude_rad > kLatitudeLimit ||
        pimpl->latitude_rad < kLatitudeLimit * -1) {
      pout->error = kLobErrorLatitudeOOR;
      return;
    }
  }

  if (!pimpl->azimuth_rad.IsNaN() && !pimpl->latitude_rad.IsNaN()) {
    constexpr double k2Omega = 2.0 * kAngularVelocityOfEarthRadPerSec;
    const double kSinL = std::sin(pimpl->latitude_rad.Value());
    const double kCosL = std::cos(pimpl->latitude_rad.Value());
    const double kSinA = std::sin(pimpl->azimuth_rad.Value());
    const double kCosA = std::cos(pimpl->azimuth_rad.Value());
    const double kCosL2Omega = k2Omega * kCosL;

    pout->coriolis.cos_l_sin_a = kCosL2Omega * kSinA;
    pout->coriolis.sin_l = k2Omega * kSinL;
    pout->coriolis.cos_l_cos_a = kCosL2Omega * kCosA;
  }
}

// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void BuildBoatright(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  if (!std::isnan(pimpl->meplat_diameter_in) &&
      (!std::isfinite(pimpl->meplat_diameter_in.Value()) ||
       pimpl->meplat_diameter_in < InchT(0) ||
       pimpl->meplat_diameter_in > InchT(kMaxDiameterIn))) {
    pout->error = kLobErrorMeplatDiameterOOR;
    return;
  }
  if (!pimpl->meplat_diameter_in.IsNaN() && !pimpl->diameter_in.IsNaN() &&
      pimpl->meplat_diameter_in >= pimpl->diameter_in) {
    pout->error = kLobErrorMeplatDiameterOOR;
    return;
  }

  if (!std::isnan(pimpl->base_diameter_in) &&
      (!std::isfinite(pimpl->base_diameter_in.Value()) ||
       pimpl->base_diameter_in < InchT(kMinBaseDiameterIn) ||
       pimpl->base_diameter_in > InchT(kMaxDiameterIn))) {
    pout->error = kLobErrorBaseDiameterOOR;
    return;
  }
  if (!pimpl->base_diameter_in.IsNaN() && !pimpl->diameter_in.IsNaN() &&
      pimpl->base_diameter_in > pimpl->diameter_in) {
    pout->error = kLobErrorBaseDiameterOOR;
    return;
  }

  if (!std::isnan(pimpl->nose_length_in) &&
      (!std::isfinite(pimpl->nose_length_in.Value()) ||
       pimpl->nose_length_in < InchT(0) ||
       pimpl->nose_length_in > InchT(kMaxLengthIn))) {
    pout->error = kLobErrorNoseLengthOOR;
    return;
  }
  if (!pimpl->nose_length_in.IsNaN() && !pimpl->length_in.IsNaN() &&
      pimpl->nose_length_in > pimpl->length_in) {
    pout->error = kLobErrorNoseLengthOOR;
    return;
  }

  if (!std::isnan(pimpl->tail_length_in) &&
      (!std::isfinite(pimpl->tail_length_in.Value()) ||
       pimpl->tail_length_in < InchT(0) ||
       pimpl->tail_length_in > InchT(kMaxLengthIn))) {
    pout->error = kLobErrorTailLengthOOR;
    return;
  }
  if (!pimpl->tail_length_in.IsNaN() && !pimpl->length_in.IsNaN()) {
    const InchT kNoseLen =
        pimpl->nose_length_in.IsNaN() ? InchT(0) : pimpl->nose_length_in;
    if (kNoseLen + pimpl->tail_length_in > pimpl->length_in) {
      pout->error = kLobErrorTailLengthOOR;
      return;
    }
  }

  if (!std::isnan(pimpl->ogive_rtr) &&
      (pimpl->ogive_rtr < kMinOgiveRtR || pimpl->ogive_rtr > 1.0)) {
    pout->error = kLobErrorOgiveRtROOR;
    return;
  }

  // Fast path: skip heavy Caliber math if geometry incomplete or Boatright
  // supersonic epicyclic model is inapplicable.
  // Prior stages (BuildEnvironment, BuildSpline, BuildStability) already
  // guarantee finite speed_of_sound, velocity_fps > 0, and valid kStandard BC.
  if (pimpl->diameter_in.IsNaN() || pimpl->length_in.IsNaN() ||
      pimpl->mass_lbs.IsNaN() || pimpl->twist_inches_per_turn.IsNaN() ||
      AreEqual(pimpl->twist_inches_per_turn, InchPerTwistT(0)) ||
      std::isnan(pout->stability_factor) ||
      std::abs(pout->stability_factor) <= 1.0 ||
      std::abs(pout->stability_factor) > kMaxBoatrightStability) {
    return;
  }
  assert(!std::isnan(pout->speed_of_sound));
  assert(pimpl->velocity_fps > FpsT(0));
  assert(pimpl->drag_table_mode != DragTableMode::kStandard ||
         (!pimpl->ballistic_coefficient_psi.IsNaN() &&
          std::isfinite(pimpl->ballistic_coefficient_psi.Value())));

  const InchT kD(pimpl->diameter_in);
  const double kInvD = 1.0 / kD.Value();
  const CaliberT kDM(pimpl->meplat_diameter_in.Value() * kInvD);
  const CaliberT kDB(pimpl->base_diameter_in.Value() * kInvD);
  const CaliberT kL(pimpl->length_in.Value() * kInvD);
  const CaliberT kLN(pimpl->nose_length_in.Value() * kInvD);
  const CaliberT kLBT(pimpl->tail_length_in.Value() * kInvD);
  const auto kRTR(pimpl->ogive_rtr);
  const FpsT kVelocity(pimpl->velocity_fps);
  const FpsT kSos(pout->speed_of_sound);
  const GrainT kMass = pimpl->mass_lbs;
  const InchPerTwistT kTwist(pimpl->twist_inches_per_turn);
  const double kSg(pout->stability_factor);
  const PmsiT kBc(pimpl->drag_table_mode == DragTableMode::kStandard
                      ? pimpl->ballistic_coefficient_psi
                      : PmsiT(1));
  const FpsT kZWind(pout->wind_nodes[0].z_fps);
  const LbsPerCuFtT kAirDensity = pimpl->air_density_lbs_per_cu_ft;
  const FpsT kTransonicBarrier(MachT(1.2), kSos);

  if (kDM.IsNaN() || kDB.IsNaN() || kLN.IsNaN() || kLBT.IsNaN() ||
      std::isnan(kRTR)) {
    return;
  }
  assert(!kD.IsNaN() && !kL.IsNaN() && kVelocity > FpsT(0) && !kSos.IsNaN() &&
         !kMass.IsNaN() && !kTwist.IsNaN() && !std::isnan(kSg) &&
         !kBc.IsNaN() && !kAirDensity.IsNaN() && !kZWind.IsNaN());

  if (!(kLN > CaliberT(0))) {
    return;
  }

  constexpr double kHalfCaliberSq = 0.25;
  constexpr double kOgiveTolRel = 1e-12;
  constexpr double kChordDiameterMultiple = 2.0;
  const CaliberT kRT = boatright::CalculateRadiusOfTangentOgive(kLN, kDM);
  if (!(kRT.Value() > kHalfCaliberSq)) {
    return;
  }
  const CaliberT kRawLFN =
      boatright::CalculateFullNoseLength(kLN, kDM, kRT, kRTR);
  // Allow IEEE-754 rounding slack (1e-12 * max(1, kLN)) when meplat == 0 causes
  // kLFT = sqrt((kLN^2 + 0.25) - 0.25) to drop 1 ULP below kLN, while clamping
  // kLFN >= kLN so CalculateOgiveVolume keeps non-negative integration bounds.
  const double kOgiveTol = kOgiveTolRel * std::max(1.0, kLN.Value());
  const CaliberT kLFN(std::max(kRawLFN.Value(), kLN.Value()));
  const CaliberT kRhoOgive = kRT / kRTR;
  const double kChord =
      std::sqrt(kHalfCaliberSq + (kLFN.Value() * kLFN.Value()));
  if (!(kRawLFN.Value() + kOgiveTol >= kLN.Value()) ||
      !(kChord < kChordDiameterMultiple * kRhoOgive.Value())) {
    return;
  }
  const auto kAR = boatright::CalculateAspectRatio(kL, kLFN, kLBT, kDB);
  if (!(kAR > 0.0)) {
    return;
  }
  if (!(kVelocity > kTransonicBarrier)) {
    pout->spindrift_factor = 0.0;
    return;
  }
  const PsiT kQ = boatright::CalculateDynamicPressure(kAirDensity, kVelocity);
  const SqInT kS = CalculateProjectileReferenceArea(kD);
  const auto kM = MachT(kVelocity, kSos.Inverse());
  spline::CurveView drag_curve(spline::kKnots.data(), &pout->drags[0]);
  const auto kCdRef = drag_curve.Eval(kM);
  const auto kCL = boatright::CalculateCoefficientOfLift(kLFN, kM);
  const auto kCDa = boatright::CalculateYawDragCoefficient(kM, kCL, kAR);
  const auto kRho = boatright::CalculateAverageDensity(
      kD, kL, kLN, kLFN, kRhoOgive, kDB, kLBT, kMass);
  const auto kIyOverIx =
      boatright::CalculateInertialRatio(kD, kL, kLN, kLFN, kMass, kRho);
  const auto kP = boatright::CalculateSpinRate(kVelocity, kTwist);
  const auto kR = boatright::CalculateEpicyclicRatio(kSg);
  const auto kN = boatright::CalculateNutationCyclesNeeded(kR);
  const auto kF1F2Sum = boatright::CalculateGyroscopicRateSum(kP, kIyOverIx);
  const auto kF2 = boatright::CalculateGyroscopicRateF2(kF1F2Sum, kR);
  const auto kTn = boatright::CalculateFirstNutationPeriod(kF1F2Sum - kF2, kF2);
  const auto kGamma =
      boatright::CalculateCrosswindAngleGamma(kZWind, kVelocity);
  const auto kCD0 =
      pimpl->drag_table_mode == DragTableMode::kCustomTable ||
              pimpl->drag_table_mode == DragTableMode::kNativeCoefs
          ? static_cast<double>(kCdRef)
          : boatright::CalculateZeroYawDragCoefficientOfDrag(kCdRef, kMass, kD,
                                                             PmsiT(1));
  const double kCD =
      (kGamma < 0.0 || kGamma > 0.0)
          ? kCD0 + boatright::CalculateYawDragAdjustment(kGamma, kR, kCDa)
          : kCD0;
  const double kPitch = (kGamma < 0.0 || kGamma > 0.0)
                            ? boatright::CalculateVerticalPitch(kGamma, kR, kN)
                            : 0.0;
  const double kJv = (kGamma < 0.0 || kGamma > 0.0)
                         ? boatright::CalculateVerticalImpulse(
                               kTwist, kN, kTn, kQ, kS, kCL, kCD, kPitch)
                         : 0.0;
  const auto kMOM = boatright::CalculateMagnitudeOfMomentum(kMass, kVelocity);
  const MoaT kJump = (kGamma < 0.0 || kGamma > 0.0)
                         ? MoaT(RadiansT(-1 * kJv / kMOM))
                         : MoaT(0);

  const double kIntegral = lob::IntegrateGaussLegendre<8>(
      kTransonicBarrier.Value(), kVelocity.Value(), [&](double v) {
        const auto kMach = static_cast<float>(v / kSos.Value());
        const auto kCd =
            static_cast<double>(drag_curve.Eval(kMach)) * pout->drag_coeff;
        return 1.0 / (v * v * kCd);
      });
  if (!std::isfinite(kIntegral)) {
    return;
  }
  const SecT kTof(kIntegral);

  const auto kV = boatright::CalculateKV(kVelocity, kTransonicBarrier);
  const auto kOmega = boatright::CalculateKOmega(kD, kTof);
  const double kQTS = boatright::CalculatePotentialDragForce(
      kD, pimpl->air_density_lbs_per_cu_ft, kTransonicBarrier);
  const auto kBetaROfT = boatright::CalculateYawOfRepose(
      kVelocity, kTwist, kIyOverIx, kR, kOmega, kV,
      FpsSqT(ContextGravityMagnitude(*pout)));

  PmsiT bc_g7(0);
  if (pimpl->drag_table_mode == DragTableMode::kStandard &&
      pimpl->drag_function == kLobDragFunctionG7) {
    bc_g7 = kBc;
  } else {
    const double kFormFactor =
        litz::CalculateG7FormFactorPrediction(kD, kLN, kRTR, kDM, kLBT, kDB);
    if (!(kFormFactor > 0.0)) {
      return;
    }
    bc_g7 = litz::CalculateBallisticCoefficient(kMass, kD, kFormFactor);
  }
  const double kClBoattailAdjustment =
      boatright::CalculateCLBoattailAdjustmentFactor(bc_g7);
  const double kClOf0 = kClBoattailAdjustment * kCL;
  const auto kClOfT =
      boatright::CalculateCoefficientOfLiftAtT(kClOf0, kVelocity, kTof);
  const double kSpinDriftFactor =
      boatright::CalculateSpinDriftScaleFactor(kQTS, kBetaROfT, kClOfT, kMass);
  if (!std::isfinite(kSpinDriftFactor)) {
    return;
  }
  pout->aerodynamic_jump = kJump.Value();
  pout->spindrift_factor = kSpinDriftFactor;
}

void BuildLitzAerodynamicJump(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  if (!std::isnan(pout->aerodynamic_jump)) {
    return;
  }

  const double kMuzzleCrosswindFps = pout->wind_nodes[0].z_fps;

  if (AreEqual(kMuzzleCrosswindFps, 0.0)) {
    pout->aerodynamic_jump = MoaT(0).Value();
    return;
  }

  if (HasGyroscopicSpin(pout->stability_factor)) {
    assert(!std::isnan(pimpl->diameter_in) && !std::isnan(pimpl->length_in) &&
           !pimpl->twist_inches_per_turn.IsNaN() &&
           !AreEqual(pimpl->twist_inches_per_turn, InchPerTwistT(0)));
    pout->aerodynamic_jump =
        litz::CalculateAerodynamicJump(pout->stability_factor,
                                       pimpl->diameter_in, pimpl->length_in,
                                       MphT(FpsT(kMuzzleCrosswindFps)))
            .Value();
    return;
  }

  pout->aerodynamic_jump = MoaT(0).Value();
}

void AssignGeometricZeroAzimuth(double optic_offset, FeetT zero_distance_ft,
                                LobContext* pout) {
  const RadiansT kGeoAzimuth(
      std::atan(optic_offset / zero_distance_ft.Value()));
  // BuildOpticHeight guarantees finite optic_offset and callers ensure
  // zero_distance_ft > 0, so atan maps into [-pi/2, pi/2] (always finite).
  assert(std::isfinite(kGeoAzimuth.Value()));
  if (kGeoAzimuth > constant::kMaxAngle || kGeoAzimuth < constant::kMinAngle) {
    pout->error = kLobErrorZeroAngleOOR;
    return;
  }
  pout->zero_azimuth = MoaT(kGeoAzimuth).Value();
}

void BuildZeroAzimuth(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  if (!std::isnan(pimpl->zero_azimuth_moa)) {
    if (!std::isfinite(pimpl->zero_azimuth_moa.Value()) ||
        pimpl->zero_azimuth_moa > constant::kMaxAngle ||
        pimpl->zero_azimuth_moa < constant::kMinAngle) {
      pout->error = kLobErrorZeroAngleOOR;
      return;
    }
    pout->zero_azimuth = pimpl->zero_azimuth_moa.Value();
    return;
  }

  if (!std::isnan(pimpl->zero_angle_moa)) {
    // Portable zero path
    if (pimpl->zero_distance_ft.IsNaN() ||
        pimpl->zero_distance_ft <= FeetT(0)) {
      pout->zero_azimuth = 0.0;
      return;
    }
    // Explicit angle + zero distance: geometric solve without air
    AssignGeometricZeroAzimuth(pout->optic_offset, pimpl->zero_distance_ft,
                               pout);
    return;
  }

  if (pimpl->zero_distance_ft.IsNaN() ||
      !std::isfinite(pimpl->zero_distance_ft.Value()) ||
      pimpl->zero_distance_ft <= FeetT(0)) {
    pout->zero_azimuth = 0.0;
    return;
  }

  // Fast path: when no lateral forces (crosswind, Coriolis) act on the bullet,
  // the horizontal trajectory is a straight line. For centered optics
  // (optic_offset = 0), zero_azimuth is identically 0.0. For offset optics,
  // the analytic closed-form geometric angle is exact.
  if (!HasCoupledLateralZero(*pout)) {
    if (std::fabs(pout->optic_offset) <= 0.0) {
      pout->zero_azimuth = 0.0;
    } else {
      AssignGeometricZeroAzimuth(pout->optic_offset, pimpl->zero_distance_ft,
                                 pout);
    }
    return;
  }

  pout->zero_azimuth =
      MoaT(EstimateAzimuthSeed(*pout, pimpl->zero_distance_ft)).Value();
}

inline void ValidateExplicitZeroAngle(MoaT zero_angle_moa, LobContext* pout) {
  if (!std::isfinite(zero_angle_moa.Value()) ||
      zero_angle_moa > constant::kMaxAngle ||
      zero_angle_moa < constant::kMinAngle) {
    pout->error = kLobErrorZeroAngleOOR;
  }
}

void BuildZeroAngle(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  if (pimpl->zero_distance_ft.IsNaN()) {
    pout->error = kLobErrorLaunchAngleRequired;
    return;
  }

  if (!std::isfinite(pimpl->zero_distance_ft.Value()) ||
      pimpl->zero_distance_ft <= FeetT(0) ||
      pimpl->zero_distance_ft > FeetT(YardT(kMaxZeroDistanceYds))) {
    pout->error = kLobErrorZeroDistanceOOR;
    return;
  }

  assert(!std::isnan(pout->aerodynamic_jump));

  if (std::isnan(pimpl->zero_impact_height)) {
    pimpl->zero_impact_height = FeetT(0.0);
  }

  const FeetT kMaxImpactHeightFt = InchT(kMaxZeroImpactHeightIn);
  if (!std::isfinite(pimpl->zero_impact_height.Value()) ||
      std::abs(pimpl->zero_impact_height.Value()) >
          kMaxImpactHeightFt.Value()) {
    pout->error = kLobErrorZeroUnreachable;
    return;
  }

  size_t step_budget = constant::kMaxZeroSearchSteps;
  if (std::isnan(pimpl->zero_azimuth_moa) && HasCoupledLateralZero(*pout)) {
    const ZeroAngles kAngles = SolveZeroAngles(
        *pout, pimpl->zero_distance_ft, pimpl->zero_impact_height,
        RadiansT(NaN()), RadiansT(MoaT(pout->zero_azimuth)),
        constant::kDefaultAngleTolerance, &step_budget);
    if (std::isnan(kAngles.elevation)) {
      pout->error = kLobErrorZeroUnreachable;
      return;
    }
    pout->zero_angle = kAngles.elevation.Value();
    pout->zero_azimuth = kAngles.azimuth.Value();
    return;
  }

  const MoaT kAngle = SolveAngle(
      *pout, pimpl->zero_distance_ft, pimpl->zero_impact_height,
      RadiansT(NaN()), constant::kDefaultAngleTolerance, &step_budget);
  if (std::isnan(kAngle)) {
    pout->error = kLobErrorZeroUnreachable;
    return;
  }
  pout->zero_angle = kAngle.Value();
}

void BuildOptions(Impl* pimpl, LobContext* pout) {
  assert(pimpl != nullptr && pout != nullptr);

  if (!std::isnan(pimpl->max_time_sec) &&
      (!std::isfinite(pimpl->max_time_sec.Value()) || pout->max_time < 0.0 ||
       pout->max_time > kMaxTimeSec)) {
    pout->error = kLobErrorMaximumTimeOOR;
    return;
  }

  if (!pimpl->minimum_energy_ft_lbs.IsNaN()) {
    const FpsT kMinSpeed = CalculateVelocityFromKineticEnergy(
        pimpl->minimum_energy_ft_lbs, SlugT(pimpl->mass_lbs));
    pout->minimum_speed = std::max(pout->minimum_speed, kMinSpeed.U16());
  }
}

void CleanFailureState(LobContext* presult) noexcept {
  assert(presult != nullptr);
  presult->stability_factor = NaN();
  presult->aerodynamic_jump = NaN();
  presult->spindrift_factor = NaN();
  presult->optic_height = NaN();
  presult->optic_offset = NaN();
  presult->k_lapse = 0.0;
  presult->gravity_c1 = 0.0;
  presult->gravity_c2 = 0.0;
  presult->speed_of_sound = NaN();
  presult->drag_coeff = NaN();
  presult->coriolis = LobCoriolis{};
  presult->drags[0] = 0.0F;
}

}  // namespace
}  // namespace lob

extern "C" {
using namespace lob;  // NOLINT(google-build-using-namespace)

size_t LobBuilderSize(void) { return sizeof(LobBuilder); }

size_t LobContextSize(void) { return sizeof(LobContext); }

void LobBuilderInit(LobBuilder* pbuilder) {
  static_assert(sizeof(Impl) <= LOB_BUILDER_BUFFER_SIZE,
                "LOB_BUILDER_BUFFER_SIZE too small");
  static_assert(alignof(Impl) <= alignof(LobBuilder),
                "LobBuilder alignment too small for Impl");
  static_assert(sizeof(LobBuilder) == LOB_BUILDER_BUFFER_SIZE,
                "LobBuilder size drifted from LOB_BUILDER_BUFFER_SIZE");
  static_assert(std::is_standard_layout<LobGravity>::value,
                "LobGravity must remain standard-layout");
  static_assert(std::is_trivially_copyable<LobGravity>::value,
                "LobGravity must remain trivially copyable");
  static_assert(std::is_standard_layout<LobCoriolis>::value,
                "LobCoriolis must remain standard-layout");
  static_assert(std::is_trivially_copyable<LobCoriolis>::value,
                "LobCoriolis must remain trivially copyable");
  static_assert(std::is_standard_layout<LobWindPoint>::value,
                "LobWindPoint must remain standard-layout");
  static_assert(std::is_trivially_copyable<LobWindPoint>::value,
                "LobWindPoint must remain trivially copyable");
  static_assert(std::is_standard_layout<LobWindNode>::value,
                "LobWindNode must remain standard-layout");
  static_assert(std::is_trivially_copyable<LobWindNode>::value,
                "LobWindNode must remain trivially copyable");
  static_assert(std::is_standard_layout<LobOutput>::value,
                "LobOutput must remain standard-layout");
  static_assert(std::is_trivially_copyable<LobOutput>::value,
                "LobOutput must remain trivially copyable");
  static_assert(std::is_standard_layout<LobContext>::value,
                "LobContext must remain standard-layout");
  static_assert(std::is_trivially_copyable<LobContext>::value,
                "LobContext must remain trivially copyable");
  static_assert(sizeof(LobGravity) == 2U * sizeof(double) &&
                    offsetof(LobGravity, x) == 0U &&
                    offsetof(LobGravity, y) == sizeof(double),
                "LobGravity ABI layout drift");
  static_assert(sizeof(LobCoriolis) == 3U * sizeof(double) &&
                    offsetof(LobCoriolis, cos_l_sin_a) == 0U &&
                    offsetof(LobCoriolis, sin_l) == sizeof(double) &&
                    offsetof(LobCoriolis, cos_l_cos_a) == 2U * sizeof(double),
                "LobCoriolis ABI layout drift");
  static_assert(sizeof(LobWindPoint) == 4U * sizeof(double) &&
                    offsetof(LobWindPoint, range_ft) == 0U &&
                    offsetof(LobWindPoint, origin_deg) == sizeof(double) &&
                    offsetof(LobWindPoint, speed_mph) == 2U * sizeof(double) &&
                    offsetof(LobWindPoint, height_ft) == 3U * sizeof(double),
                "LobWindPoint ABI layout drift");
  constexpr size_t kDoubleAlign = alignof(double);
  constexpr size_t kWindNodeXOffset =
      ((sizeof(uint32_t) + kDoubleAlign - 1U) / kDoubleAlign) * kDoubleAlign;
  static_assert(
      offsetof(LobWindNode, range_ft) == 0U &&
          offsetof(LobWindNode, x_fps) == kWindNodeXOffset &&
          offsetof(LobWindNode, y_fps) == kWindNodeXOffset + sizeof(double) &&
          offsetof(LobWindNode, z_fps) ==
              kWindNodeXOffset + (2U * sizeof(double)) &&
          sizeof(LobWindNode) == kWindNodeXOffset + (3U * sizeof(double)),
      "LobWindNode ABI layout drift");
  constexpr size_t kOutputElevationOffset =
      (2U * sizeof(uint32_t)) + sizeof(double);
  static_assert(
      offsetof(LobOutput, range) == 0U &&
          offsetof(LobOutput, energy) == sizeof(uint32_t) &&
          offsetof(LobOutput, velocity) == 2U * sizeof(uint32_t) &&
          offsetof(LobOutput, elevation) == kOutputElevationOffset &&
          offsetof(LobOutput, deflection) ==
              kOutputElevationOffset + sizeof(double) &&
          offsetof(LobOutput, time_of_flight) ==
              kOutputElevationOffset + (2U * sizeof(double)) &&
          sizeof(LobOutput) == kOutputElevationOffset + (3U * sizeof(double)),
      "LobOutput ABI layout drift");
  static_assert(sizeof(LobDragFunctionT) == 1U &&
                    sizeof(LobAtmosphereReferenceT) == 1U &&
                    sizeof(LobClockAngleT) == 1U && sizeof(LobErrorT) == 1U,
                "Public enum typedefs must remain 1-byte fixed width");
  if (pbuilder == nullptr) {
    return;
  }
  ConstructDefaultImpl(pbuilder);
}

void LobBuilderDestroy(LobBuilder* pbuilder) {
  if (pbuilder != nullptr) {
    Pimpl(pbuilder)->~Impl();
  }
}

void LobBuilderCopy(LobBuilder* dst, const LobBuilder* src) {
  if (dst == nullptr || src == nullptr) {
    return;
  }
  if (dst != src) {
    Pimpl(dst)->~Impl();
    ::new (&dst->buffer) Impl(*Pimpl(src));
  }
}

LobBuilder* LobBuilderReset(LobBuilder* pbuilder) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->~Impl();
  ConstructDefaultImpl(pbuilder);
  return pbuilder;
}

LobBuilder* LobBuilderBallisticCoefficientPsi(LobBuilder* pbuilder,
                                              double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->ballistic_coefficient_psi = PmsiT(value);
  return pbuilder;
}

LobBuilder* LobBuilderBCAtmosphere(LobBuilder* pbuilder,
                                   LobAtmosphereReferenceT type) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->atmosphere_reference = type;
  return pbuilder;
}

LobBuilder* LobBuilderBCDragFunction(LobBuilder* pbuilder,
                                     LobDragFunctionT type) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->drag_function = type;
  return pbuilder;
}

LobBuilder* LobBuilderDiameterInch(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->diameter_in = InchT(value);
  return pbuilder;
}

LobBuilder* LobBuilderMeplatDiameterInch(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->meplat_diameter_in = InchT(value);
  return pbuilder;
}

LobBuilder* LobBuilderBaseDiameterInch(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->base_diameter_in = InchT(value);
  return pbuilder;
}

LobBuilder* LobBuilderLengthInch(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->length_in = InchT(value);
  return pbuilder;
}

LobBuilder* LobBuilderNoseLengthInch(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->nose_length_in = InchT(value);
  return pbuilder;
}

LobBuilder* LobBuilderTailLengthInch(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->tail_length_in = InchT(value);
  return pbuilder;
}

LobBuilder* LobBuilderOgiveRtR(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->ogive_rtr = value;
  return pbuilder;
}

LobBuilder* LobBuilderSplineFitTable(LobBuilder* pbuilder, const float* pmachs,
                                     const float* pdrags, size_t size) {
  if (pbuilder == nullptr || pmachs == nullptr || pdrags == nullptr) {
    return pbuilder;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->table_xs = pmachs;
  pimpl->table_ys = pdrags;
  pimpl->table_count = size;
  pimpl->drag_table_mode = DragTableMode::kCustomTable;
  return pbuilder;
}

LobBuilder* LobBuilderBCVelocityBands(LobBuilder* pbuilder, const float* pfps,
                                      const float* pbcs, size_t size) {
  if (pbuilder == nullptr || pfps == nullptr || pbcs == nullptr) {
    return pbuilder;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->table_xs = pfps;
  pimpl->table_ys = pbcs;
  pimpl->table_count = size;
  pimpl->drag_table_mode = DragTableMode::kBcBands;
  return pbuilder;
}

LobBuilder* LobBuilderSplineCoefficients(LobBuilder* pbuilder,
                                         const float* pcoefs) {
  if (pbuilder == nullptr || pcoefs == nullptr) {
    return pbuilder;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->table_ys = pcoefs;
  pimpl->table_xs = nullptr;
  pimpl->table_count = 0;
  pimpl->drag_table_mode = DragTableMode::kNativeCoefs;
  return pbuilder;
}

LobBuilder* LobBuilderMassGrains(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->mass_lbs = LbsT(GrainT(value));
  return pbuilder;
}

LobBuilder* LobBuilderInitialVelocityFps(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->velocity_fps = FpsT(value);
  return pbuilder;
}

LobBuilder* LobBuilderOpticHeightInches(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->optic_height_ft = FeetT(InchT(value));
  return pbuilder;
}

LobBuilder* LobBuilderOpticLateralOffsetInches(LobBuilder* pbuilder,
                                               double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->optic_offset_ft =
      std::isnan(value) ? FeetT(NaN()) : FeetT(InchT(value));
  return pbuilder;
}

LobBuilder* LobBuilderTwistInchesPerTurn(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->twist_inches_per_turn = InchPerTwistT(value);
  return pbuilder;
}

LobBuilder* LobBuilderZeroAngleMOA(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->zero_angle_moa = MoaT(value);
  return pbuilder;
}

LobBuilder* LobBuilderZeroAzimuthMOA(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->zero_azimuth_moa = MoaT(value);
  return pbuilder;
}

LobBuilder* LobBuilderZeroDistanceYds(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->zero_distance_ft = YardT(value);
  return pbuilder;
}

LobBuilder* LobBuilderZeroImpactHeightInches(LobBuilder* pbuilder,
                                             double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->zero_impact_height = InchT(value);
  return pbuilder;
}

LobBuilder* LobBuilderAltitudeOfFiringSiteFt(LobBuilder* pbuilder,
                                             double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->altitude_ft = FeetT(value);
  return pbuilder;
}

LobBuilder* LobBuilderAirPressureInHg(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->air_pressure_in_hg = InHgT(value);
  return pbuilder;
}

LobBuilder* LobBuilderAltitudeOfBarometerFt(LobBuilder* pbuilder,
                                            double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->altitude_of_barometer_ft = FeetT(value);
  return pbuilder;
}

LobBuilder* LobBuilderTemperatureDegF(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->temperature_deg_f = DegFT(value);
  return pbuilder;
}

LobBuilder* LobBuilderAltitudeOfThermometerFt(LobBuilder* pbuilder,
                                              double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->altitude_of_thermometer_ft = FeetT(value);
  return pbuilder;
}

LobBuilder* LobBuilderRelativeHumidityPercent(LobBuilder* pbuilder,
                                              double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->relative_humidity_percent = PercentT(value);
  return pbuilder;
}

LobBuilder* LobBuilderWindHeading(LobBuilder* pbuilder, LobClockAngleT value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  const auto kClock = static_cast<uint8_t>(value);
  if (kClock < kLobClockAngleI || kClock > kLobClockAngleXII) {
    pimpl->wind_heading_rad = RadiansT(std::numeric_limits<double>::infinity());
    pimpl->wind_table_mode = WindTableMode::kUniform;
    return pbuilder;
  }
  const DegreesT kDegreesPerClockNumber = DegreesT(kDegreesPerTurn) / 12;
  const DegreesT kPosition(3 - kClock);
  if (kPosition.Value() > 0) {
    pimpl->wind_heading_rad = kDegreesPerClockNumber * kPosition;
  } else {
    pimpl->wind_heading_rad =
        kDegreesPerClockNumber * kPosition + kDegreesPerTurn;
  }
  pimpl->wind_table_mode = WindTableMode::kUniform;
  return pbuilder;
}

LobBuilder* LobBuilderWindHeadingDeg(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->wind_heading_rad = ValidatedHeadingDegToRad(value);
  pimpl->wind_table_mode = WindTableMode::kUniform;
  return pbuilder;
}

LobBuilder* LobBuilderWindOrigin(LobBuilder* pbuilder, LobClockAngleT value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  const auto kClock = static_cast<uint8_t>(value);
  if (kClock < kLobClockAngleI || kClock > kLobClockAngleXII) {
    auto* pimpl = Pimpl(pbuilder);
    pimpl->wind_heading_rad = RadiansT(std::numeric_limits<double>::infinity());
    pimpl->wind_table_mode = WindTableMode::kUniform;
    return pbuilder;
  }
  const auto kRotated =
      static_cast<LobClockAngleT>(((kClock - 1U + 6U) % 12U) + 1U);
  return LobBuilderWindHeading(pbuilder, kRotated);
}

LobBuilder* LobBuilderWindOriginDeg(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->wind_heading_rad = ValidatedOriginDegToRad(value);
  pimpl->wind_table_mode = WindTableMode::kUniform;
  return pbuilder;
}

LobBuilder* LobBuilderWindSpeedFps(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->wind_speed_fps = FpsT(value);
  pimpl->wind_table_mode = WindTableMode::kUniform;
  return pbuilder;
}

LobBuilder* LobBuilderWindSpeedMph(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->wind_speed_fps = MphT(value);
  pimpl->wind_table_mode = WindTableMode::kUniform;
  return pbuilder;
}

LobBuilder* LobBuilderWindProfile(LobBuilder* pbuilder,
                                  const LobWindPoint* ppoints, size_t count) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->wind_profile_points = ppoints;
  pimpl->wind_profile_count = count;
  pimpl->wind_table_mode = WindTableMode::kProfile;
  pimpl->wind_profile_uses_heading = false;
  return pbuilder;
}

LobBuilder* LobBuilderWindProfileHeading(LobBuilder* pbuilder,
                                         const LobWindPoint* ppoints,
                                         size_t count) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->wind_profile_points = ppoints;
  pimpl->wind_profile_count = count;
  pimpl->wind_table_mode = WindTableMode::kProfile;
  pimpl->wind_profile_uses_heading = true;
  return pbuilder;
}

LobBuilder* LobBuilderWindShearExponent(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->wind_shear_exponent = value;
  return pbuilder;
}

LobBuilder* LobBuilderAzimuthDeg(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->azimuth_rad = DegreesT(value);
  return pbuilder;
}

LobBuilder* LobBuilderLatitudeDeg(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->latitude_rad = DegreesT(value);
  return pbuilder;
}

LobBuilder* LobBuilderRangeAngleDeg(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->range_angle_rad = RadiansT(DegreesT(value));
  return pbuilder;
}

LobBuilder* LobBuilderMinimumSpeed(LobBuilder* pbuilder, uint16_t value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->minimum_speed_fps = FpsT(value);
  return pbuilder;
}

LobBuilder* LobBuilderMinimumEnergy(LobBuilder* pbuilder, uint16_t value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->minimum_energy_ft_lbs = FtLbsT(value);
  return pbuilder;
}

LobBuilder* LobBuilderMaximumTime(LobBuilder* pbuilder, double value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->max_time_sec = SecT(value);
  return pbuilder;
}

LobBuilder* LobBuilderStepSize(LobBuilder* pbuilder, uint16_t value) {
  if (pbuilder == nullptr) {
    return nullptr;
  }
  auto* pimpl = Pimpl(pbuilder);
  pimpl->step_size_in = value;
  return pbuilder;
}

void LobBuilderBuild(LobBuilder* pbuilder, LobContext* presult) {
  if (pbuilder == nullptr || presult == nullptr) {
    return;
  }
  auto* pimpl = Pimpl(pbuilder);

  presult->error = kLobErrorNotFormed;
  presult->stability_factor = NaN();
  presult->aerodynamic_jump = NaN();
  presult->spindrift_factor = NaN();
  presult->k_lapse = 0.0;
  presult->gravity_c1 = 0.0;
  presult->gravity_c2 = 0.0;
  presult->speed_of_sound = NaN();
  presult->drag_coeff = NaN();
  presult->coriolis = LobCoriolis{};

  presult->mass = pimpl->mass_lbs.Value();
  presult->velocity = pimpl->velocity_fps.Value();
  presult->minimum_speed = pimpl->minimum_speed_fps.U16();
  presult->step_size = pimpl->step_size_in;
  presult->max_time = pimpl->max_time_sec.Value();
  presult->zero_angle = pimpl->zero_angle_moa.Value();
  presult->zero_azimuth =
      pimpl->zero_azimuth_moa.IsNaN() ? 0.0 : pimpl->zero_azimuth_moa.Value();

  FeetT altitude_of_firing_site(0.0);
  BuildEnvironment(pimpl, presult, &altitude_of_firing_site);
  if (presult->error == kLobErrorNotFormed) {
    BuildSpline(pimpl, presult);
  }
  if (presult->error == kLobErrorNotFormed) {
    BuildCoefficients(pimpl, presult);
  }
  if (presult->error == kLobErrorNotFormed) {
    BuildWind(pimpl, presult);
  }
  if (presult->error == kLobErrorNotFormed) {
    BuildOpticHeight(pimpl, presult);
    BuildStability(pimpl, presult);
  }
  if (presult->error == kLobErrorNotFormed) {
    BuildCoriolis(pimpl, presult);
  }
  if (presult->error == kLobErrorNotFormed) {
    BuildGravity(pimpl, altitude_of_firing_site, presult);
  }
  if (presult->error == kLobErrorNotFormed) {
    BuildBoatright(pimpl, presult);
  }
  if (presult->error == kLobErrorNotFormed) {
    BuildLitzAerodynamicJump(pimpl, presult);
    BuildOptions(pimpl, presult);
  }
  if (presult->error == kLobErrorNotFormed) {
    BuildZeroAzimuth(pimpl, presult);
  }
  if (presult->error == kLobErrorNotFormed) {
    if (!std::isnan(pimpl->zero_angle_moa)) {
      ValidateExplicitZeroAngle(pimpl->zero_angle_moa, presult);
    } else {
      BuildZeroAngle(pimpl, presult);
    }
  }

  if (presult->error == kLobErrorNotFormed) {
    presult->error = kLobErrorNone;
    return;
  }

  CleanFailureState(presult);
}

LobErrorT LobContextError(const LobContext* pctx) {
  if (pctx == nullptr) {
    return kLobErrorInternalError;
  }
  return pctx->error;
}

namespace {
bool IsValidContext(const LobContext* pctx) noexcept {
  return pctx != nullptr && pctx->error == kLobErrorNone;
}
}  // namespace

double LobContextSpeedOfSoundFps(const LobContext* pctx) {
  if (!IsValidContext(pctx)) {
    return NaN();
  }
  return pctx->speed_of_sound;
}

double LobContextAirDensityLbsPerCuFt(const LobContext* pctx) {
  if (!IsValidContext(pctx)) {
    return NaN();
  }
  constexpr double kDragScale =
      CalculateCdCoefficient(LbsPerCuFtT(1), PmsiT(1));
  return pctx->drag_coeff / kDragScale;
}

double LobContextGravityFpsSq(const LobContext* pctx) {
  if (!IsValidContext(pctx)) {
    return NaN();
  }
  return ContextGravityMagnitude(*pctx);
}

double LobContextZeroAngleMoa(const LobContext* pctx) {
  if (!IsValidContext(pctx)) {
    return NaN();
  }
  return pctx->zero_angle;
}

double LobContextZeroAzimuthMoa(const LobContext* pctx) {
  if (!IsValidContext(pctx)) {
    return NaN();
  }
  return pctx->zero_azimuth;
}

double LobContextStabilityFactor(const LobContext* pctx) {
  if (!IsValidContext(pctx)) {
    return NaN();
  }
  return pctx->stability_factor;
}

double LobContextAerodynamicJumpMoa(const LobContext* pctx) {
  if (!IsValidContext(pctx)) {
    return NaN();
  }
  return pctx->aerodynamic_jump;
}

size_t LobContextSplineCoefficients(const LobContext* pctx, float* pcoefs,
                                    size_t count) {
  if (!IsValidContext(pctx) || pcoefs == nullptr ||
      count < spline::kCoefsSize) {
    return 0U;
  }
  std::memcpy(pcoefs, &pctx->drags[0], spline::kCoefsSize * sizeof(float));
  return spline::kCoefsSize;
}

}  // extern "C"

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
