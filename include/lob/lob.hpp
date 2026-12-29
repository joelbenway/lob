// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "lob/lob.h"

namespace lob {

/**
 * @defgroup api_cpp C++ API (lob.hpp)
 * @brief Modern C++14 header-only interface with fluent Builder, RAII Context,
 * and unit conversions.
 * @{
 */

/** @brief The size in bytes of the builder buffer. */
constexpr size_t kLobBuilderBufferSize = LOB_BUILDER_BUFFER_SIZE;
/** @brief The size of spline coeffs in Context. */
constexpr size_t kLobCoeffsSize = LOB_SPLINE_SEGMENTS * static_cast<size_t>(4);
/** @brief Total wind profile points, muzzle point included. */
constexpr size_t kLobWindPoints = LOB_WIND_POINTS;

/** @brief Enumerates the supported drag functions. */
enum class DragFunctionT : LobDragFunctionT {
  kG1 = ::kLobDragFunctionG1,  ///< @brief G1 drag function
  kG2 = ::kLobDragFunctionG2,  ///< @brief G2 drag function
  kG5 = ::kLobDragFunctionG5,  ///< @brief G5 drag function
  kG6 = ::kLobDragFunctionG6,  ///< @brief G6 drag function
  kG7 = ::kLobDragFunctionG7,  ///< @brief G7 drag function
  kG8 = ::kLobDragFunctionG8   ///< @brief G8 drag function
};

/** @brief Enumerates the supported atmosphere reference types. */
enum class AtmosphereReferenceT : LobAtmosphereReferenceT {
  kArmyStandardMetro =
      ::kLobAtmosphereReferenceArmyStandardMetro,  ///< @brief Army Standard
                                                   ///< Metro
  kIcao = ::kLobAtmosphereReferenceIcao  ///< @brief International Civil
                                         ///< Aviation Organization (ICAO)
};

/**
 * @brief Enumerates clock angle positions.
 * @note Values are named with Roman numerals. This is used for reasoning about
 * wind direction.
 */
enum class ClockAngleT : LobClockAngleT {
  kI = ::kLobClockAngleI,        ///< @brief one o'clock
  kII = ::kLobClockAngleII,      ///< @brief two o'clock
  kIII = ::kLobClockAngleIII,    ///< @brief three o'clock
  kIV = ::kLobClockAngleIV,      ///< @brief four o'clock
  kV = ::kLobClockAngleV,        ///< @brief five o'clock
  kVI = ::kLobClockAngleVI,      ///< @brief six o'clock
  kVII = ::kLobClockAngleVII,    ///< @brief seven o'clock
  kVIII = ::kLobClockAngleVIII,  ///< @brief eight o'clock
  kIX = ::kLobClockAngleIX,      ///< @brief nine o'clock
  kX = ::kLobClockAngleX,        ///< @brief ten o'clock
  kXI = ::kLobClockAngleXI,      ///< @brief eleven o'clock
  kXII = ::kLobClockAngleXII     ///< @brief twelve o'clock
};

/**
 * @brief Error codes returned by the builder.
 * @note Values mirror @c LobErrorT; error codes in @c lob.h are append-only
 * before @c kLobErrorNumberOfErrors without renumbering or reusing existing
 * values.
 */
enum class ErrorT : LobErrorT {
  kNone = ::kLobErrorNone,
  kAirPressureOOR = ::kLobErrorAirPressureOOR,
  kAltitudeOfBarometerOOR = ::kLobErrorAltitudeOfBarometerOOR,
  kAltitudeOfFiringSiteOOR = ::kLobErrorAltitudeOfFiringSiteOOR,
  kAltitudeOfThermometerOOR = ::kLobErrorAltitudeOfThermometerOOR,
  kAzimuthOOR = ::kLobErrorAzimuthOOR,
  kBallisticCoefficientOOR = ::kLobErrorBallisticCoefficientOOR,
  kBallisticCoefficientRequired = ::kLobErrorBallisticCoefficientRequired,
  kBaseDiameterOOR = ::kLobErrorBaseDiameterOOR,
  kBcBandsInvalid = ::kLobErrorBcBandsInvalid,
  kBcBandsNotMonotonic = ::kLobErrorBcBandsNotMonotonic,
  kBcBandsTooShort = ::kLobErrorBcBandsTooShort,
  kDiameterOOR = ::kLobErrorDiameterOOR,
  kHumidityOOR = ::kLobErrorHumidityOOR,
  kInitialVelocityRequired = ::kLobErrorInitialVelocityRequired,
  kInternalError = ::kLobErrorInternalError,
  kLatitudeOOR = ::kLobErrorLatitudeOOR,
  kLaunchAngleRequired = ::kLobErrorLaunchAngleRequired,
  kLengthOOR = ::kLobErrorLengthOOR,
  kMachDragTableInvalid = ::kLobErrorMachDragTableInvalid,
  kMachDragTableNotMonotonic = ::kLobErrorMachDragTableNotMonotonic,
  kMachDragTableTooShort = ::kLobErrorMachDragTableTooShort,
  kMassOOR = ::kLobErrorMassOOR,
  kMaximumTimeOOR = ::kLobErrorMaximumTimeOOR,
  kMeplatDiameterOOR = ::kLobErrorMeplatDiameterOOR,
  kNoseLengthOOR = ::kLobErrorNoseLengthOOR,
  kNotFormed = ::kLobErrorNotFormed,
  kOgiveRtROOR = ::kLobErrorOgiveRtROOR,
  kRangeAngleOOR = ::kLobErrorRangeAngleOOR,
  kSplineCoefsInvalid = ::kLobErrorSplineCoefsInvalid,
  kTailLengthOOR = ::kLobErrorTailLengthOOR,
  kWindHeadingOOR = ::kLobErrorWindHeadingOOR,
  kWindProfileInvalid = ::kLobErrorWindProfileInvalid,
  kWindProfileNotMonotonic = ::kLobErrorWindProfileNotMonotonic,
  kWindProfileTooLong = ::kLobErrorWindProfileTooLong,
  kZeroAngleOOR = ::kLobErrorZeroAngleOOR,
  kZeroDistanceOOR = ::kLobErrorZeroDistanceOOR,
  kZeroUnreachable = ::kLobErrorZeroUnreachable,
};

/** @brief Gravity vector. See @c LobGravity for member details. */
using Gravity = ::LobGravity;
/** @brief Downrange wind profile point. See @c LobWindPoint for details. */
using WindPoint = ::LobWindPoint;
/** @brief Solver-ready wind profile node. See @c LobWindNode for details. */
using WindNode = ::LobWindNode;
/** @brief Coriolis effect parameters. See @c LobCoriolis for member details. */
using Coriolis = ::LobCoriolis;
/**
 * @brief Structure of parameters consumed by the solver.
 * @note This is not a user-friendly structure. Generate Context using the
 * provided Builder class. Layout-compatible with @c LobContext.
 */
struct Context {
  double drag_coeff;      ///< @brief Drag coefficient scaling factor.
  double speed_of_sound;  ///< @brief The local speed of sound in Fps.
  double mass;            ///< @brief Mass of the projectile in pounds.
  double optic_height;    ///< @brief Height of the optic above the bore.
  double optic_offset;    ///< @brief Lateral offset of the optic in feet (+Z =
                          ///< shooter's right).
  Gravity gravity;        ///< @brief Gravity vector.
  Coriolis coriolis;      ///< @brief Coriolis effect parameters.
  double zero_angle;      ///< @brief Angle between sight and trajectory.
  double zero_azimuth;  ///< @brief Lateral angle between sight and trajectory.
  double stability_factor;  ///< @brief Miller stability factor.
  double aerodynamic_jump;  ///< @brief Aerodynamic jump effect in Moa.
  double spindrift_factor;  ///< @brief Spin drift factor.
  double k_lapse;           ///< @brief Projected linear density lapse coeff.
  double gravity_c1;        ///< @brief Linear Cassinis scale coeff per (p · g).
  double gravity_c2;  ///< @brief Quadratic Cassinis scale coeff per (p · g)^2.
  double max_time;    ///< @brief Max time of flight for solver.
  std::array<float, kLobCoeffsSize> drags;  ///< @brief Drag curve coefficients.
  std::array<WindNode, LOB_WIND_POINTS>
      wind_nodes;              ///< @brief Frame-resolved nodes; [0] is muzzle.
  double wind_shear_exponent;  ///< @brief Hellmann exponent alpha; scaling
                               ///< is always active, 0 disables it exactly.
  double velocity;         ///< @brief Initial velocity of projectile in Fps.
  uint16_t minimum_speed;  ///< @brief Minimum speed for solver.
  uint16_t step_size;      ///< @brief Solver step size in inches.
  ErrorT error;            ///< @brief Error status after build.
  uint8_t wind_count;      ///< @brief Total wind points, 1..LOB_WIND_POINTS.
};

static_assert(sizeof(Context) == sizeof(::LobContext),
              "Context vs LobContext size mismatch");
static_assert(alignof(Context) == alignof(::LobContext),
              "Context vs LobContext alignment mismatch");
static_assert(offsetof(Context, drag_coeff) ==
                  offsetof(::LobContext, drag_coeff),
              "drag_coeff offset drift");
static_assert(offsetof(Context, speed_of_sound) ==
                  offsetof(::LobContext, speed_of_sound),
              "speed_of_sound offset drift");
static_assert(offsetof(Context, mass) == offsetof(::LobContext, mass),
              "mass offset drift");
static_assert(offsetof(Context, optic_height) ==
                  offsetof(::LobContext, optic_height),
              "optic_height offset drift");
static_assert(offsetof(Context, optic_offset) ==
                  offsetof(::LobContext, optic_offset),
              "optic_offset offset drift");
static_assert(offsetof(Context, gravity) == offsetof(::LobContext, gravity),
              "gravity offset drift");
static_assert(offsetof(Context, coriolis) == offsetof(::LobContext, coriolis),
              "coriolis offset drift");
static_assert(offsetof(Context, zero_angle) ==
                  offsetof(::LobContext, zero_angle),
              "zero_angle offset drift");
static_assert(offsetof(Context, zero_azimuth) ==
                  offsetof(::LobContext, zero_azimuth),
              "zero_azimuth offset drift");
static_assert(offsetof(Context, stability_factor) ==
                  offsetof(::LobContext, stability_factor),
              "stability_factor offset drift");
static_assert(offsetof(Context, aerodynamic_jump) ==
                  offsetof(::LobContext, aerodynamic_jump),
              "aerodynamic_jump offset drift");
static_assert(offsetof(Context, spindrift_factor) ==
                  offsetof(::LobContext, spindrift_factor),
              "spindrift_factor offset drift");
static_assert(offsetof(Context, k_lapse) == offsetof(::LobContext, k_lapse),
              "k_lapse offset drift");
static_assert(offsetof(Context, gravity_c1) ==
                  offsetof(::LobContext, gravity_c1),
              "gravity_c1 offset drift");
static_assert(offsetof(Context, gravity_c2) ==
                  offsetof(::LobContext, gravity_c2),
              "gravity_c2 offset drift");
static_assert(offsetof(Context, max_time) == offsetof(::LobContext, max_time),
              "max_time offset drift");
static_assert(offsetof(Context, drags) == offsetof(::LobContext, drags),
              "drags offset drift");
static_assert(offsetof(Context, wind_nodes) ==
                  offsetof(::LobContext, wind_nodes),
              "wind_nodes offset drift");
static_assert(offsetof(Context, wind_shear_exponent) ==
                  offsetof(::LobContext, wind_shear_exponent),
              "wind_shear_exponent offset drift");
static_assert(offsetof(Context, velocity) == offsetof(::LobContext, velocity),
              "velocity offset drift");
static_assert(offsetof(Context, minimum_speed) ==
                  offsetof(::LobContext, minimum_speed),
              "minimum_speed offset drift");
static_assert(offsetof(Context, step_size) == offsetof(::LobContext, step_size),
              "step_size offset drift");
static_assert(offsetof(Context, error) == offsetof(::LobContext, error),
              "error offset drift");
static_assert(offsetof(Context, wind_count) ==
                  offsetof(::LobContext, wind_count),
              "wind_count offset drift");
static_assert(static_cast<::LobErrorT>(ErrorT::kNone) == ::kLobErrorNone,
              "ErrorT kNone value drift");
static_assert(static_cast<::LobErrorT>(ErrorT::kNotFormed) ==
                  ::kLobErrorNotFormed,
              "ErrorT kNotFormed value drift");

/** @brief Structure holding output results. See @c LobOutput for member
 * details. */
using Output = ::LobOutput;

inline bool operator==(::LobErrorT a, ErrorT b) noexcept {
  return a == static_cast<::LobErrorT>(b);
}
inline bool operator!=(::LobErrorT a, ErrorT b) noexcept {
  return a != static_cast<::LobErrorT>(b);
}
inline bool operator==(ErrorT a, ::LobErrorT b) noexcept {
  return static_cast<::LobErrorT>(a) == b;
}
inline bool operator!=(ErrorT a, ::LobErrorT b) noexcept {
  return static_cast<::LobErrorT>(a) != b;
}

/**
 * @brief Builder class for constructing Context objects with a friendly
 * interface.
 */
class Builder {
 public:
  Builder() : builder_{} {
    ::LobBuilderInit(&builder_);
  }  ///< @brief Default constructor
  ~Builder() { ::LobBuilderDestroy(&builder_); }  ///< @brief Destructor

  Builder(const Builder& other) : builder_{} {  ///< @brief Copy constructor
    ::LobBuilderCopy(&builder_, &other.builder_);
  }

  Builder(Builder&& other) noexcept : builder_{} {  ///< @brief Move constructor
    ::LobBuilderCopy(&builder_, &other.builder_);
    ::LobBuilderReset(&other.builder_);
  }

  /** @brief Copy assignment operator. */
  Builder& operator=(const Builder& rhs) {
    if (this != &rhs) {
      ::LobBuilderCopy(&builder_, &rhs.builder_);
    }
    return *this;
  }

  /** @brief Move assignment operator. */
  Builder& operator=(Builder&& rhs) noexcept {
    if (this != &rhs) {
      ::LobBuilderCopy(&builder_, &rhs.builder_);
      ::LobBuilderReset(&rhs.builder_);
    }
    return *this;
  }

  /**
   * @brief Sets the ballistic coefficient (Psi).
   * @param value The ballistic coefficient value in [1e-4, 1e5] psi (bounded
   * to prevent float reciprocal overflow in spline scaling).
   * @return A reference to the Builder object.
   */
  Builder& BallisticCoefficientPsi(double value) {
    ::LobBuilderBallisticCoefficientPsi(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the atmosphere reference associated with ballistic coefficient.
   * @param type The atmosphere reference type.
   * @return A reference to the Builder object.
   */
  Builder& BCAtmosphere(AtmosphereReferenceT type) {
    ::LobBuilderBCAtmosphere(&builder_,
                             static_cast<::LobAtmosphereReferenceT>(type));
    return *this;
  }

  /**
   * @brief Sets the atmosphere reference associated with ballistic coefficient.
   * @param type The atmosphere reference type.
   * @return A reference to the Builder object.
   */
  Builder& BCAtmosphere(LobAtmosphereReferenceT type) {
    ::LobBuilderBCAtmosphere(&builder_, type);
    return *this;
  }

  /**
   * @brief Sets the drag function associated with ballistic coefficient.
   * @note Does not clear a table loaded via MachVsDragTable,
   * BCVelocityBands, or SplineCoefficients; those override the drag function at
   * Build time. If multiple drag sources are configured, the last call wins
   * regardless of order. Call Reset to return to a standard drag function.
   * @param type The drag function type.
   * @return A reference to the Builder object.
   */
  Builder& BCDragFunction(DragFunctionT type) {
    ::LobBuilderBCDragFunction(&builder_,
                               static_cast<::LobDragFunctionT>(type));
    return *this;
  }

  /**
   * @brief Sets the drag function associated with ballistic coefficient.
   * @note Does not clear a table loaded via MachVsDragTable,
   * BCVelocityBands, or SplineCoefficients; those override the drag function at
   * Build time. If multiple drag sources are configured, the last call wins
   * regardless of order. Call Reset to return to a standard drag function.
   * @param type The drag function type.
   * @return A reference to the Builder object.
   */
  Builder& BCDragFunction(LobDragFunctionT type) {
    ::LobBuilderBCDragFunction(&builder_, type);
    return *this;
  }

  /**
   * @brief Sets the projectile diameter (caliber) in inches.
   * @param value The diameter in inches, finite in [1e-2, 1e3].
   * @return A reference to the Builder object.
   */
  Builder& DiameterInch(double value) {
    ::LobBuilderDiameterInch(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the projectile meplat diameter in inches.
   * @param value The meplat in inches, finite in [0, 1e3] and strictly less
   * than diameter when diameter is set.
   * @return A reference to the Builder object.
   */
  Builder& MeplatDiameterInch(double value) {
    ::LobBuilderMeplatDiameterInch(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the projectile base diameter in inches.
   * @param value The base diameter in inches, finite in [1e-3, 1e3] and <=
   * diameter when diameter is set.
   * @return A reference to the Builder object.
   */
  Builder& BaseDiameterInch(double value) {
    ::LobBuilderBaseDiameterInch(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the projectile length in inches.
   * @param value The length in inches, finite in [1e-2, 1e4].
   * @return A reference to the Builder object.
   */
  Builder& LengthInch(double value) {
    ::LobBuilderLengthInch(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the projectile nose length in inches.
   * @param value The nose length in inches, finite in [0, 1e4] and <= length
   * when length is set.
   * @return A reference to the Builder object.
   */
  Builder& NoseLengthInch(double value) {
    ::LobBuilderNoseLengthInch(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the projectile tail length in inches.
   * @param value The tail length in inches, finite in [0, 1e4] with nose + tail
   * length <= length when length is set.
   * @return A reference to the Builder object.
   */
  Builder& TailLengthInch(double value) {
    ::LobBuilderTailLengthInch(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the Rt/R ratio of the projectile ogive.
   * @param value The Rt/R ratio, finite in [0.01, 1.0].
   * @return A reference to the Builder object.
   */
  Builder& OgiveRtR(double value) {
    ::LobBuilderOgiveRtR(&builder_, value);
    return *this;
  }

  /**
   * @brief Loads a custom Mach vs Drag table for the projectile.
   * @details This is a direct alternative to using a ballistic coefficient
   * and a reference drag function.
   * @note If the table does not span Mach 0..5 it is extrapolated; if
   * extrapolation would produce invalid drag, Build returns
   * ErrorT::kMachDragTableInvalid — pad the table with explicit entries at
   * 0 and/or 5.0 to define the desired edge behavior.
   * @warning The caller must keep pmachs and pdrags valid until Build is
   * called. The builder copies no data; the pointers are referenced during
   * Build().
   * @param pmachs Pointer to an array of mach values.
   * @param pdrags Pointer to an array of associated drag values.
   * @param size The number of mach-drag pairs in the table.
   * @return A reference to the Builder object.
   */
  Builder& MachVsDragTable(const float* pmachs, const float* pdrags,
                           size_t size) {
    ::LobBuilderSplineFitTable(&builder_, pmachs, pdrags, size);
    return *this;
  }

  /**
   * @brief Loads a custom Mach vs Drag table for the projectile.
   * @details This is a direct alternative to using a ballistic coefficient
   * and a reference drag function.
   * @note If the table does not span Mach 0..5 it is extrapolated; if
   * extrapolation would produce invalid drag, Build returns
   * ErrorT::kMachDragTableInvalid — pad the table with explicit entries at
   * 0 and/or 5.0 to define the desired edge behavior.
   * @warning The arrays must remain valid until Build is called; the builder
   * copies no data and references them during Build(). Temporaries are
   * rejected at compile time.
   * @tparam N The number of mach-drag pairs in the table.
   * @param machs Reference to an array of mach values.
   * @param drags Reference to an array of associated drag values.
   * @return A reference to the Builder object.
   */
  template <size_t N>
  Builder& MachVsDragTable(const std::array<float, N>& machs,
                           const std::array<float, N>& drags) {
    ::LobBuilderSplineFitTable(&builder_, machs.data(), drags.data(), N);
    return *this;
  }
  template <size_t N>
  Builder& MachVsDragTable(const std::array<float, N>&& machs,
                           const std::array<float, N>& drags) = delete;
  template <size_t N>
  Builder& MachVsDragTable(const std::array<float, N>& machs,
                           const std::array<float, N>&& drags) = delete;
  template <size_t N>
  Builder& MachVsDragTable(const std::array<float, N>&& machs,
                           const std::array<float, N>&& drags) = delete;

  /**
   * @brief Loads ballistic coefficients measured at multiple velocities.
   * @details A projectile's effective BC varies with velocity. Supplying BCs
   * at several velocities tailors the drag function set via BCDragFunction to
   * better fit the projectile's actual velocity-dependent drag. A constant BC
   * across all bands reproduces the drag curve of BallisticCoefficientPsi with
   * that BC.
   * @note The BCs use the same units as BallisticCoefficientPsi and respect
   * the atmosphere reference set via BCAtmosphere.
   * @warning The caller must keep pfps and pbcvs valid until Build is called.
   * The builder copies no data; the pointers are referenced during Build().
   * @param pfps Pointer to an array of velocity values in fps.
   * @param pbcvs Pointer to an array of associated BC values.
   * @param size The number of fps-BC pairs in the table. Must be at least 2
   * and at most 16; velocities must be positive and strictly increasing in Mach
   * with the highest below Mach 5; BCs must be finite in [1e-4, 1e5] psi.
   * @return A reference to the Builder object.
   */
  Builder& BCVelocityBands(const float* pfps, const float* pbcvs, size_t size) {
    ::LobBuilderBCVelocityBands(&builder_, pfps, pbcvs, size);
    return *this;
  }

  /**
   * @brief Loads ballistic coefficients measured at multiple velocities.
   * @details A projectile's effective BC varies with velocity. Supplying BCs
   * at several velocities tailors the drag function set via BCDragFunction to
   * better fit the projectile's actual velocity-dependent drag. A constant BC
   * across all bands reproduces the drag curve of BallisticCoefficientPsi with
   * that BC.
   * @note The BCs use the same units as BallisticCoefficientPsi and respect
   * the atmosphere reference set via BCAtmosphere.
   * @warning The arrays must remain valid until Build is called; the builder
   * copies no data and references them during Build(). Temporaries are
   * rejected at compile time.
   * @tparam N The number of fps-BC pairs in the table. Must be at least 2 and
   * at most 16; velocities must be positive and strictly increasing in Mach
   * with the highest below Mach 5; BCs must be finite in [1e-4, 1e5] psi.
   * @param fps Reference to an array of velocity values in fps.
   * @param bcvs Reference to an array of associated BC values.
   * @return A reference to the Builder object.
   */
  template <size_t N>
  Builder& BCVelocityBands(const std::array<float, N>& fps,
                           const std::array<float, N>& bcvs) {
    ::LobBuilderBCVelocityBands(&builder_, fps.data(), bcvs.data(), N);
    return *this;
  }
  template <size_t N>
  Builder& BCVelocityBands(const std::array<float, N>&& fps,
                           const std::array<float, N>& bcvs) = delete;
  template <size_t N>
  Builder& BCVelocityBands(const std::array<float, N>& fps,
                           const std::array<float, N>&& bcvs) = delete;
  template <size_t N>
  Builder& BCVelocityBands(const std::array<float, N>&& fps,
                           const std::array<float, N>&& bcvs) = delete;

  /**
   * @brief Loads precomputed native spline coefficients for the drag curve.
   * @details Directly sets the 60 coefficients used by the solver, bypassing
   * Mach-vs-drag table fitting and BC scaling. This is the lowest-level drag
   * input, useful for round-tripping a previously built context or importing
   * coefficients from another lob instance. The array is `drags` as stored in
   * `LobContext.drags`.
   * @note This overrides any drag function, custom table, or BC bands; the last
   * drag-setting call wins. Call `Reset` to return to a standard drag function.
   * @warning The caller must keep `pcoefs` valid until `Build` is called. The
   * builder copies no data; the pointer is referenced during `Build()`.
   * @param pcoefs Pointer to an array of `kLobCoeffsSize` finite coefficients
   * whose piecewise cubic segments remain non-negative across Mach 0..5
   * (otherwise `Build` fails with ErrorT::kSplineCoefsInvalid).
   * @return A reference to the Builder object.
   */
  Builder& SplineCoefficients(const float* pcoefs) {
    ::LobBuilderSplineCoefficients(&builder_, pcoefs);
    return *this;
  }

  /**
   * @brief Loads precomputed native spline coefficients for the drag curve.
   * @details Directly sets the 60 coefficients used by the solver, bypassing
   * Mach-vs-drag table fitting and BC scaling. This is the lowest-level drag
   * input, useful for round-tripping a previously built context or importing
   * coefficients from another lob instance. The array is `drags` as stored in
   * `LobContext.drags`.
   * @note This overrides any drag function, custom table, or BC bands; the last
   * drag-setting call wins. Call `Reset` to return to a standard drag function.
   * @warning The array must remain valid until `Build` is called; temporaries
   * are rejected at compile time.
   * @param coefs Reference to an array of `kLobCoeffsSize` finite coefficients
   * whose piecewise cubic segments remain non-negative across Mach 0..5
   * (otherwise `Build` fails with ErrorT::kSplineCoefsInvalid).
   * @return A reference to the Builder object.
   */
  Builder& SplineCoefficients(const std::array<float, kLobCoeffsSize>& coefs) {
    ::LobBuilderSplineCoefficients(&builder_, coefs.data());
    return *this;
  }
  Builder& SplineCoefficients(const std::array<float, kLobCoeffsSize>&& coefs) =
      delete;

  /**
   * @brief Sets the projectile mass in grains.
   * @param value The mass in grains, finite in [1e-2, 1e9].
   * @return A reference to the Builder object.
   */
  Builder& MassGrains(double value) {
    ::LobBuilderMassGrains(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the initial velocity of the projectile in feet per second.
   * @param value The initial velocity in fps, finite in (0, 65535].
   * @return A reference to the Builder object.
   */
  Builder& InitialVelocityFps(double value) {
    ::LobBuilderInitialVelocityFps(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the height of the optic above the bore in inches.
   * @param value The optic height in inches, finite in [-1e5, 1e5].
   * @return A reference to the Builder object.
   */
  Builder& OpticHeightInches(double value) {
    ::LobBuilderOpticHeightInches(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the lateral offset of the optic from the bore in inches.
   * @note Positive indicates optic to the shooter's right of the bore (mapped
   * to frame Z as +value / 12 ft in LobContext.optic_offset, where +Z is
   * right).
   * @param value The lateral offset in inches, finite in [-1e5, 1e5].
   * @return A reference to the Builder object.
   */
  Builder& OpticLateralOffsetInches(double value) {
    ::LobBuilderOpticLateralOffsetInches(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the twist rate of the barrel in inches per turn.
   * @note Used to calculate adjustments for spin drift and aerodynamic jump.
   * @param value The twist rate in inches per turn.
   * @return A reference to the Builder object.
   */
  Builder& TwistInchesPerTurn(double value) {
    ::LobBuilderTwistInchesPerTurn(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the angle between the sight and launch angle used to achieve
   * zero.
   * @note This is a portable zero value useful when firing conditions differ
   * from zeroing conditions.
   * @param value The zero angle in MOA, finite in [-2700, 2700] (+/-45 deg).
   * @return A reference to the Builder object.
   */
  Builder& ZeroAngleMOA(double value) {
    ::LobBuilderZeroAngleMOA(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the lateral angle between the sight and launch vector used to
   * achieve zero (bypassing numerical zero search).
   * @note Useful for calibrated offset optics or when firing conditions differ
   * from zeroing conditions.
   * @param value The zero azimuth angle in MOA, finite in [-2700, 2700]
   * (+/-45 deg; + = bore aimed to the right in frame Z, pointing toward a
   * right-offset optic).
   * @return A reference to the Builder object.
   */
  Builder& ZeroAzimuthMOA(double value) {
    ::LobBuilderZeroAzimuthMOA(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the zero distance in yards.
   * @param value The zero distance in yards, finite in (0, 20000] when solving
   * for launch angle (bounds solver integration work).
   * @return A reference to the Builder object.
   */
  Builder& ZeroDistanceYds(double value) {
    ::LobBuilderZeroDistanceYds(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the zero impact height in inches.
   * @note This would be used if zeroing three inches high at 100 yards for
   * example.
   * @param value The zero impact height in inches, finite in [-1e5, 1e5] when
   * solving for launch angle.
   * @return A reference to the Builder object.
   */
  Builder& ZeroImpactHeightInches(double value) {
    ::LobBuilderZeroImpactHeightInches(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the altitude of the firing site in feet.
   * @param value The altitude in feet.
   * @return A reference to the Builder object.
   */
  Builder& AltitudeOfFiringSiteFt(double value) {
    ::LobBuilderAltitudeOfFiringSiteFt(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the air pressure in inches of mercury (inHg).
   * @param value The air pressure in inHg, finite in [1e-2, 1000] (prevents
   * near-vacuum underflow and extreme-pressure air-density overflow).
   * @return A reference to the Builder object.
   */
  Builder& AirPressureInHg(double value) {
    ::LobBuilderAirPressureInHg(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the altitude of the location where air pressure was taken in
   * feet.
   * @note This only has an effect if the air pressure was taken from a site
   * other than the firing site with a different altitude such as a nearby
   * weather station. When air pressure is set, the lapse-adjusted barometer
   * temperature must also stay in [-200, 300] deg F.
   * @param value The altitude in feet.
   * @return A reference to the Builder object.
   */
  Builder& AltitudeOfBarometerFt(double value) {
    ::LobBuilderAltitudeOfBarometerFt(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the temperature in degrees Fahrenheit.
   * @param value The temperature in degrees F, finite in (-459.67, 300] with
   * lapse-adjusted firing-site temperature (and barometer temperature when air
   * pressure is set) in [-200, 300] deg F.
   * @return A reference to the Builder object.
   */
  Builder& TemperatureDegF(double value) {
    ::LobBuilderTemperatureDegF(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the altitude of the location where temperature was taken in
   * feet.
   * @note This only has an effect if the temperature was taken from a site
   * other than the firing site with a different altitude such as a nearby
   * weather station.
   * @param value The altitude in feet.
   * @return A reference to the Builder object.
   */
  Builder& AltitudeOfThermometerFt(double value) {
    ::LobBuilderAltitudeOfThermometerFt(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the relative humidity at the firing site in percent.
   * @param value The relative humidity in [0, 100] percent; must also keep
   * the dry-air humidity correction positive at the firing-site temperature.
   * @return A reference to the Builder object.
   */
  Builder& RelativeHumidityPercent(double value) {
    ::LobBuilderRelativeHumidityPercent(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the wind heading (direction air blows toward) using a clock
   * angle.
   * @note 12 = tailwind (+X), 3 = left-to-right crosswind blowing toward
   * shooter's right (+Z), 6 = headwind (-X), 9 = right-to-left crosswind
   * blowing toward shooter's left (-Z).
   * @param value The wind heading as a clock angle in [1, 12].
   * @return A reference to the Builder object.
   */
  Builder& WindHeading(ClockAngleT value) {
    ::LobBuilderWindHeading(&builder_, static_cast<::LobClockAngleT>(value));
    return *this;
  }

  /**
   * @brief Sets the wind heading (direction air blows toward) using a clock
   * angle.
   * @note 12 = tailwind (+X), 3 = left-to-right crosswind blowing toward
   * shooter's right (+Z), 6 = headwind (-X), 9 = right-to-left crosswind
   * blowing toward shooter's left (-Z).
   * @param value The wind heading as a clock angle in [1, 12].
   * @return A reference to the Builder object.
   */
  Builder& WindHeading(LobClockAngleT value) {
    ::LobBuilderWindHeading(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the wind heading (direction air blows toward) in degrees.
   * @note 0 = tailwind (+X), 90 = left-to-right crosswind blowing toward
   * shooter's right (+Z), 180 = headwind (-X), 270 = right-to-left crosswind
   * blowing toward shooter's left (-Z).
   * @param value The wind heading in degrees, finite in [-360, 360] deg.
   * @return A reference to the Builder object.
   */
  Builder& WindHeadingDeg(double value) {
    ::LobBuilderWindHeadingDeg(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the wind origin (direction air blows from) using a clock angle.
   * @note 12 = headwind (-X), 3 = right-to-left (-Z), 6 = tailwind (+X),
   * 9 = left-to-right (+Z). Last setter wins against WindHeading*.
   */
  Builder& WindOrigin(ClockAngleT value) {
    ::LobBuilderWindOrigin(&builder_, static_cast<::LobClockAngleT>(value));
    return *this;
  }

  /**
   * @brief Sets the wind origin (direction air blows from) using a clock angle.
   */
  Builder& WindOrigin(LobClockAngleT value) {
    ::LobBuilderWindOrigin(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the wind origin (direction air blows from) in degrees.
   * @note 0 = headwind (-X), 90 = right-to-left (-Z), 180 = tailwind (+X),
   * 270 = left-to-right (+Z). Finite in [-360, 360] deg.
   */
  Builder& WindOriginDeg(double value) {
    ::LobBuilderWindOriginDeg(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the wind speed in feet per second.
   * @param value The wind speed in fps, finite with |value| <= 1e5.
   * @return A reference to the Builder object.
   */
  Builder& WindSpeedFps(double value) {
    ::LobBuilderWindSpeedFps(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the wind speed in miles per hour.
   * @param value The wind speed in mph, finite with equivalent speed <= 1e5
   * fps.
   * @return A reference to the Builder object.
   */
  Builder& WindSpeedMph(double value) {
    ::LobBuilderWindSpeedMph(&builder_, value);
    return *this;
  }

  /**
   * @brief Loads a downrange wind profile for the projectile.
   * @details Point 0 sets the muzzle wind; all points are validated,
   * normalized to the fixed 1-ft reference, resolved into the shooting
   * frame, and stored as solver-ready nodes. A NaN measurement height
   * assumes measurement at the 1-ft reference. The last
   * wind-setting call wins: this overrides any uniform wind heading/speed, and
   * those override this.
   * @warning The caller must keep ppoints valid until Build is called. The
   * builder copies no data; the pointer is referenced during Build().
   * @param ppoints Pointer to an array of wind profile points. First range
   * must be 0 with strictly increasing whole-foot ranges; origins finite
   * degrees (direction air blows from), speeds finite mph (normalized
   * magnitude <= 1e5 fps), heights >= 1e-3 ft or NaN.
   * @param count The number of points. Must be 1..LOB_WIND_POINTS.
   * @return A reference to the Builder object.
   */
  Builder& WindProfile(const LobWindPoint* ppoints, size_t count) {
    ::LobBuilderWindProfile(&builder_, ppoints, count);
    return *this;
  }

  /**
   * @brief Loads a downrange wind profile for the projectile.
   * @details Point 0 sets the muzzle wind; all points are validated,
   * normalized to the fixed 1-ft reference, resolved into the shooting
   * frame, and stored as solver-ready nodes. A NaN measurement height
   * assumes measurement at the 1-ft reference. The last
   * wind-setting call wins: this overrides any uniform wind heading/speed, and
   * those override this.
   * @warning The array must remain valid until Build is called; the builder
   * copies no data and references it during Build(). Temporaries are rejected
   * at compile time.
   * @tparam N The number of wind profile points. Must be 1..LOB_WIND_POINTS.
   * @param points Reference to an array of wind profile points. First range
   * must be 0 with strictly increasing whole-foot ranges; origins finite
   * degrees (direction air blows from), speeds finite mph (normalized
   * magnitude <= 1e5 fps), heights >= 1e-3 ft or NaN.
   * @return A reference to the Builder object.
   */
  template <size_t N>
  Builder& WindProfile(const std::array<LobWindPoint, N>& points) {
    ::LobBuilderWindProfile(&builder_, points.data(), points.size());
    return *this;
  }
  template <size_t N>
  Builder& WindProfile(const std::array<LobWindPoint, N>&& points) = delete;

  /**
   * @brief Loads a downrange wind profile interpreting origin_deg as heading
   * (direction air blows toward). Keeps LobWindPoint unchanged.
   */
  Builder& WindProfileHeading(const LobWindPoint* ppoints, size_t count) {
    ::LobBuilderWindProfileHeading(&builder_, ppoints, count);
    return *this;
  }

  /** @brief Loads a downrange wind profile interpreting origin_deg as heading.
   */
  template <size_t N>
  Builder& WindProfileHeading(const std::array<LobWindPoint, N>& points) {
    ::LobBuilderWindProfileHeading(&builder_, points.data(), points.size());
    return *this;
  }
  template <size_t N>
  Builder& WindProfileHeading(const std::array<LobWindPoint, N>&& points) =
      delete;

  /**
   * @brief Sets the Hellmann shear exponent for wind profile height scaling.
   * @details Wind shear follows the power law with this exponent; scaling
   * is off unless opted in with a nonzero value (0 disables it exactly).
   * Defaults to 0 when unset. Typical values when enabling: open water
   * 0.10, open grassland 0.143, farmland/crops 0.20, suburban 0.25,
   * forest/urban 0.30.
   * @param value The shear exponent in [0, 1].
   * @return A reference to the Builder object.
   */
  Builder& WindShearExponent(double value) {
    ::LobBuilderWindShearExponent(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the azimuth (bearing) of the target in degrees.
   * @note Used for making coriolis effect corrections.
   * @param value The azimuth in degrees, finite in [-360, 360].
   * @return A reference to the Builder object.
   */
  Builder& AzimuthDeg(double value) {
    ::LobBuilderAzimuthDeg(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the latitude of the firing location in degrees.
   * @note Used for making coriolis effect corrections.
   * @param value The latitude in degrees, finite in [-90, 90].
   * @return A reference to the Builder object.
   */
  Builder& LatitudeDeg(double value) {
    ::LobBuilderLatitudeDeg(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the range angle (inclination) to the target in degrees.
   * @param value The range angle in degrees, finite in (-90, 90).
   * @return A reference to the Builder object.
   */
  Builder& RangeAngleDeg(double value) {
    ::LobBuilderRangeAngleDeg(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the minimum speed threshold for the solver.
   * @param value The minimum speed in feet per second (fps) at which the
   * solver will stop calculations.
   * @return A reference to the Builder object.
   */
  Builder& MinimumSpeed(uint16_t value) {
    ::LobBuilderMinimumSpeed(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the minimum energy threshold for the solver.
   * @param value The minimum energy in foot-pounds (ft*lbf) at which the
   * solver will stop calculations.
   * @return A reference to the Builder object.
   */
  Builder& MinimumEnergy(uint16_t value) {
    ::LobBuilderMinimumEnergy(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the maximum time of flight for the solver.
   * @param value The maximum time in seconds, finite in [0, 3600] (solver
   * also enforces a 100,000-step cap per trajectory).
   * @return A reference to the Builder object.
   */
  Builder& MaximumTime(double value) {
    ::LobBuilderMaximumTime(&builder_, value);
    return *this;
  }

  /**
   * @brief Sets the step size for the numerical solver.
   * @note If set to zero (the default) the solver uses a 1-yard step.
   * @param value The spatial step size in inches. 0 = default.
   * @return A reference to the Builder object.
   */
  Builder& StepSize(uint16_t value) {
    ::LobBuilderStepSize(&builder_, value);
    return *this;
  }

  /**
   * @brief Resets the builder state by re-initializing.
   * @return A reference to the Builder object.
   */
  Builder& Reset() noexcept {
    ::LobBuilderReset(&builder_);
    return *this;
  }

  /**
   * @brief Builds the Context object with the configured parameters.
   * @return The constructed Context object.
   */
  Context Build() {
    Context result{};
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    ::LobBuilderBuild(&builder_, reinterpret_cast<::LobContext*>(&result));
    return result;
  }

 private:
  ::LobBuilder builder_;
};

/**
 * @brief Solves the exterior ballistics problem for a given set of ranges.
 * Results contain a forward-solution.
 * @note A forward-solution solves for the expected change in elevation and
 * deflection (in inches) at a given range.
 * @param ctx Context parameters for the calculation.
 * @param pranges Pointer to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @param size The number of ranges to solve for.
 * @return The number of successful solutions.
 */
inline size_t Solve(const Context& ctx, const uint32_t* pranges, Output* pouts,
                    size_t size) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolve(reinterpret_cast<const ::LobContext*>(&ctx), pranges, pouts,
                    size);
}

/** @brief Returns firing-site speed of sound in fps, or NaN if invalid. */
inline double ContextSpeedOfSoundFps(const Context& ctx) noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobContextSpeedOfSoundFps(
      reinterpret_cast<const ::LobContext*>(&ctx));
}

/** @brief Returns firing-site air density in lb/ft^3, or NaN if invalid. */
inline double ContextAirDensityLbsPerCuFt(const Context& ctx) noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobContextAirDensityLbsPerCuFt(
      reinterpret_cast<const ::LobContext*>(&ctx));
}

/** @brief Returns firing-site gravity magnitude in ft/s^2, or NaN if invalid.
 */
inline double ContextGravityFpsSq(const Context& ctx) noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobContextGravityFpsSq(reinterpret_cast<const ::LobContext*>(&ctx));
}

/** @brief Returns computed bore elevation zero angle in MOA, or NaN if invalid.
 */
inline double ContextZeroAngleMoa(const Context& ctx) noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobContextZeroAngleMoa(reinterpret_cast<const ::LobContext*>(&ctx));
}

/** @brief Returns computed bore azimuth zero angle in MOA, or NaN if invalid.
 */
inline double ContextZeroAzimuthMoa(const Context& ctx) noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobContextZeroAzimuthMoa(
      reinterpret_cast<const ::LobContext*>(&ctx));
}

/** @brief Returns gyroscopic stability factor (Sg), or NaN if invalid/unset. */
inline double ContextStabilityFactor(const Context& ctx) noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobContextStabilityFactor(
      reinterpret_cast<const ::LobContext*>(&ctx));
}

/** @brief Returns Litz aerodynamic jump in MOA (0.0 if unset), or NaN if
 * invalid. */
inline double ContextAerodynamicJumpMoa(const Context& ctx) noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobContextAerodynamicJumpMoa(
      reinterpret_cast<const ::LobContext*>(&ctx));
}

/**
 * @brief Copies pre-scaled lob-native drag spline coefficients into pcoefs.
 * @return kLobCoeffsSize on success, or 0 if invalid or count too small.
 */
inline size_t ContextSplineCoefficients(const Context& ctx, float* pcoefs,
                                        size_t count) noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobContextSplineCoefficients(
      reinterpret_cast<const ::LobContext*>(&ctx), pcoefs, count);
}

/**
 * @brief Copies pre-scaled lob-native drag spline coefficients into pcoefs.
 * @return kLobCoeffsSize on success, or 0 if invalid or pcoefs is null.
 */
inline size_t ContextSplineCoefficients(
    const Context& ctx, std::array<float, kLobCoeffsSize>* pcoefs) noexcept {
  if (pcoefs == nullptr) {
    return 0U;
  }
  return ContextSplineCoefficients(ctx, pcoefs->data(), pcoefs->size());
}

/**
 * @brief Solves the exterior ballistics problem for a given set of ranges.
 * Results contain a forward-solution.
 * @tparam N The number of ranges to solve for.
 * @param ctx Context parameters for the calculation.
 * @param ranges Reference to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @return The number of successful solutions.
 */
template <size_t N>
inline size_t Solve(const Context& ctx, const std::array<uint32_t, N>& ranges,
                    std::array<Output, N>* pouts) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolve(reinterpret_cast<const ::LobContext*>(&ctx), ranges.data(),
                    pouts->data(), N);
}

/**
 * @brief Solves the exterior ballistics problem for a single range.
 * Results contain a forward-solution.
 * @param ctx Context parameters for the calculation.
 * @param range Ranges (in feet) to solve for.
 * @param pout Pointer to an output where results will be stored.
 * @return The number of successful solutions.
 */
inline size_t Solve(const Context& ctx, uint32_t range, Output* pout) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolve(reinterpret_cast<const ::LobContext*>(&ctx), &range, pout,
                    1);
}

/**
 * @brief Solves the exterior ballistics problem with lapse-scaled air.
 * Results contain a forward-solution.
 * @note Air density and the speed of sound are recomputed along the flight.
 * Use this path when altitude changes can matter, including extreme range or
 * high-arc shots. Ordinary short-range trajectories should use Solve.
 * @param ctx Context parameters for the calculation.
 * @param pranges Pointer to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @param size The number of ranges to solve for.
 * @return The number of successful solutions.
 */
inline size_t SolveELR(const Context& ctx, const uint32_t* pranges,
                       Output* pouts, size_t size) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolveELR(reinterpret_cast<const ::LobContext*>(&ctx), pranges,
                       pouts, size);
}

/**
 * @brief Solves the exterior ballistics problem with lapse-scaled air.
 * Results contain a forward-solution.
 * @tparam N The number of ranges to solve for.
 * @param ctx Context parameters for the calculation.
 * @param ranges Reference to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @return The number of successful solutions.
 */
template <size_t N>
inline size_t SolveELR(const Context& ctx,
                       const std::array<uint32_t, N>& ranges,
                       std::array<Output, N>* pouts) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolveELR(reinterpret_cast<const ::LobContext*>(&ctx),
                       ranges.data(), pouts->data(), N);
}

/**
 * @brief Solves the exterior ballistics problem with lapse-scaled air.
 * Results contain a forward-solution.
 * @param ctx Context parameters for the calculation.
 * @param range Ranges (in feet) to solve for.
 * @param pout Pointer to an output where results will be stored.
 * @return The number of successful solutions.
 */
inline size_t SolveELR(const Context& ctx, uint32_t range, Output* pout) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolveELR(reinterpret_cast<const ::LobContext*>(&ctx), &range,
                       pout, 1);
}

/**
 * @brief Solves the exterior ballistics problem for a given set of ranges.
 * Results contain an inverse-solution.
 * @note An inverse-solution solves for the adjustments (in MOA) required to
 * hit at a given range. This is one forward solve followed by the closed-form
 * geometric correction; it performs no iterative angle search. Entries with
 * zero range are counted and their adjustments are zeroed. Adjustments for
 * ranges the projectile cannot reach (fall-short solutions) are not produced;
 * solving stops at the first such entry.
 * @param ctx Context parameters for the calculation.
 * @param pranges Pointer to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @param size The number of ranges to solve for.
 * @return The number of successful solutions.
 */
inline size_t SolveInverse(const Context& ctx, const uint32_t* pranges,
                           Output* pouts, size_t size) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolveInverse(reinterpret_cast<const ::LobContext*>(&ctx), pranges,
                           pouts, size);
}

/**
 * @brief Solves the exterior ballistics problem for a given set of ranges.
 * Results contain an inverse-solution.
 * @tparam N The number of ranges to solve for.
 * @param ctx Context parameters for the calculation.
 * @param ranges Reference to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @return The number of successful solutions.
 */
template <size_t N>
inline size_t SolveInverse(const Context& ctx,
                           const std::array<uint32_t, N>& ranges,
                           std::array<Output, N>* pouts) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolveInverse(reinterpret_cast<const ::LobContext*>(&ctx),
                           ranges.data(), pouts->data(), N);
}

/**
 * @brief Solves the exterior ballistics problem for a single range.
 * Results contain an inverse-solution.
 * @param ctx Context parameters for the calculation.
 * @param range Range (in feet) to solve for.
 * @param pout Pointer to an output where results will be stored.
 * @return The number of successful solutions (0 or 1).
 */
inline size_t SolveInverse(const Context& ctx, uint32_t range, Output* pout) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolveInverse(reinterpret_cast<const ::LobContext*>(&ctx), &range,
                           pout, 1);
}

/**
 * @brief Solves the exterior ballistics problem with lapse-scaled air.
 * Results contain an inverse-solution.
 * @note Starts from the cheap SolveInverse answer as a seed, then solves
 * every nonzero reached range with the lapse-scaled angle solver (no drop
 * threshold). Both elevation and the lapse-scaled arrival fields (velocity,
 * energy, deflection, time_of_flight) reflect the converged ELR shot.
 * Entries with zero range are counted and their adjustments are zeroed;
 * solving stops at the first unreachable or non-converging entry.
 * @param ctx Context parameters for the calculation.
 * @param pranges Pointer to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @param size The number of ranges to solve for.
 * @return The number of successful solutions.
 */
inline size_t SolveInverseELR(const Context& ctx, const uint32_t* pranges,
                              Output* pouts, size_t size) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolveInverseELR(reinterpret_cast<const ::LobContext*>(&ctx),
                              pranges, pouts, size);
}

/**
 * @brief Solves the exterior ballistics problem with lapse-scaled air.
 * Results contain an inverse-solution.
 * @tparam N The number of ranges to solve for.
 * @param ctx Context parameters for the calculation.
 * @param ranges Reference to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @return The number of successful solutions.
 */
template <size_t N>
inline size_t SolveInverseELR(const Context& ctx,
                              const std::array<uint32_t, N>& ranges,
                              std::array<Output, N>* pouts) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolveInverseELR(reinterpret_cast<const ::LobContext*>(&ctx),
                              ranges.data(), pouts->data(), N);
}

/**
 * @brief Solves the exterior ballistics problem with lapse-scaled air.
 * Results contain an inverse-solution.
 * @param ctx Context parameters for the calculation.
 * @param range Range (in feet) to solve for.
 * @param pout Pointer to an output where results will be stored.
 * @return The number of successful solutions (0 or 1).
 */
inline size_t SolveInverseELR(const Context& ctx, uint32_t range,
                              Output* pout) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return ::LobSolveInverseELR(reinterpret_cast<const ::LobContext*>(&ctx),
                              &range, pout, 1);
}

/**
 * @brief Gets the library version in major.minor.patch format.
 * @return Version string.
 */
inline const char* Version() { return ::LobVersion(); }

/**
 * @brief Converts minutes of angle (MOA) to milliradians (MIL).
 * @param value Angle in MOA.
 * @return Equivalent angle in MIL.
 */
inline double MoaToMil(double value) { return ::LobMoaToMil(value); }
/**
 * @brief Converts minutes of angle (MOA) to degrees.
 * @param value Angle in MOA.
 * @return Equivalent angle in degrees.
 */
inline double MoaToDeg(double value) { return ::LobMoaToDeg(value); }
/**
 * @brief Converts minutes of angle (MOA) to inches per hundred yards (IPHY).
 * @param value Angle in MOA.
 * @return Equivalent angle in IPHY.
 */
inline double MoaToIphy(double value) { return ::LobMoaToIphy(value); }
/**
 * @brief Converts minutes of angle (MOA) to projected inches at a given
 * range in feet.
 * @param value Angle in MOA.
 * @param range_ft Range in feet.
 * @return Equivalent projected inches.
 */
inline double MoaToInch(double value, double range_ft) {
  return ::LobMoaToInch(value, range_ft);
}

/**
 * @brief Converts milliradians (MIL) to minutes of angle (MOA).
 * @param value Angle in MIL.
 * @return Equivalent angle in MOA.
 */
inline double MilToMoa(double value) { return ::LobMilToMoa(value); }
/**
 * @brief Converts milliradians (MIL) to degrees.
 * @param value Angle in MIL.
 * @return Equivalent angle in degrees.
 */
inline double MilToDeg(double value) { return ::LobMilToDeg(value); }
/**
 * @brief Converts milliradians (MIL) to inches per hundred yards (IPHY).
 * @param value Angle in MIL.
 * @return Equivalent angle in IPHY.
 */
inline double MilToIphy(double value) { return ::LobMilToIphy(value); }
/**
 * @brief Converts milliradians (MIL) to projected inches at a given
 * range in feet.
 * @param value Angle in MIL.
 * @param range_ft Range in feet.
 * @return Equivalent projected inches.
 */
inline double MilToInch(double value, double range_ft) {
  return ::LobMilToInch(value, range_ft);
}

/**
 * @brief Converts degrees to minutes of angle (MOA).
 * @param value Angle in degrees.
 * @return Equivalent angle in MOA.
 */
inline double DegToMoa(double value) { return ::LobDegToMoa(value); }
/**
 * @brief Converts degrees to milliradians (MIL).
 * @param value Angle in degrees.
 * @return Equivalent angle in MIL.
 */
inline double DegToMil(double value) { return ::LobDegToMil(value); }

/**
 * @brief Inches of projection at a given range to minutes of angle (MOA).
 * @param value Projected inches.
 * @param range_ft Range in feet.
 * @return Equivalent angle in MOA.
 */
inline double InchToMoa(double value, double range_ft) {
  return ::LobInchToMoa(value, range_ft);
}
/**
 * @brief Inches of projection at a given range to milliradians (MIL).
 * @param value Projected inches.
 * @param range_ft Range in feet.
 * @return Equivalent angle in MIL.
 */
inline double InchToMil(double value, double range_ft) {
  return ::LobInchToMil(value, range_ft);
}
/**
 * @brief Inches of projection at a given range to degrees.
 * @param value Projected inches.
 * @param range_ft Range in feet.
 * @return Equivalent angle in degrees.
 */
inline double InchToDeg(double value, double range_ft) {
  return ::LobInchToDeg(value, range_ft);
}

/**
 * @brief Converts joules to foot-pounds.
 * @param value Energy in joules.
 * @return Equivalent energy in foot-pounds.
 */
inline double JToFtLbs(double value) { return ::LobJToFtLbs(value); }
/**
 * @brief Converts foot-pounds to joules.
 * @param value Energy in foot-pounds.
 * @return Equivalent energy in joules.
 */
inline double FtLbsToJ(double value) { return ::LobFtLbsToJ(value); }

/**
 * @brief Converts meters to yards.
 * @param value Length in meters.
 * @return Equivalent length in yards.
 */
inline double MToYd(double value) { return ::LobMToYd(value); }

/**
 * @brief Converts yards to feet.
 * @param value Length in yards.
 * @return Equivalent length in feet.
 */
inline double YdToFt(double value) { return ::LobYdToFt(value); }
/**
 * @brief Converts meters to feet.
 * @param value Length in meters.
 * @return Equivalent length in feet.
 */
inline double MToFt(double value) { return ::LobMToFt(value); }
/**
 * @brief Converts feet to inches.
 * @param value Length in feet.
 * @return Equivalent length in inches.
 */
inline double FtToIn(double value) { return ::LobFtToIn(value); }
/**
 * @brief Converts millimeters to inches.
 * @param value Length in millimeters.
 * @return Equivalent length in inches.
 */
inline double MmToIn(double value) { return ::LobMmToIn(value); }
/**
 * @brief Converts centimeters to inches.
 * @param value Length in centimeters.
 * @return Equivalent length in inches.
 */
inline double CmToIn(double value) { return ::LobCmToIn(value); }
/**
 * @brief Converts yards to meters.
 * @param value Length in yards.
 * @return Equivalent length in meters.
 */
inline double YdToM(double value) { return ::LobYdToM(value); }
/**
 * @brief Converts feet to meters.
 * @param value Length in feet.
 * @return Equivalent length in meters.
 */
inline double FtToM(double value) { return ::LobFtToM(value); }
/**
 * @brief Converts feet to yards.
 * @param value Length in feet.
 * @return Equivalent length in yards.
 */
inline double FtToYd(double value) { return ::LobFtToYd(value); }
/**
 * @brief Converts inches to millimeters.
 * @param value Length in inches.
 * @return Equivalent length in millimeters.
 */
inline double InToMm(double value) { return ::LobInToMm(value); }
/**
 * @brief Converts inches to centimeters.
 * @param value Length in inches.
 * @return Equivalent length in centimeters.
 */
inline double InToCm(double value) { return ::LobInToCm(value); }
/**
 * @brief Converts inches to feet.
 * @param value Length in inches.
 * @return Equivalent length in feet.
 */
inline double InToFt(double value) { return ::LobInToFt(value); }

/**
 * @brief Converts pascals to inches of mercury.
 * @param value Pressure in pascals.
 * @return Equivalent pressure in inches of mercury.
 */
inline double PaToInHg(double value) { return ::LobPaToInHg(value); }
/**
 * @brief Converts millibars to inches of mercury.
 * @param value Pressure in millibars.
 * @return Equivalent pressure in inches of mercury.
 */
inline double MbarToInHg(double value) { return ::LobMbarToInHg(value); }
/**
 * @brief Converts pounds per square inch (PSI) to inches of mercury.
 * @param value Pressure in PSI.
 * @return Equivalent pressure in inches of mercury.
 */
inline double PsiToInHg(double value) { return ::LobPsiToInHg(value); }

/**
 * @brief Converts pounds to grains.
 * @param value Mass in pounds.
 * @return Equivalent mass in grains.
 */
inline double LbsToGrain(double value) { return ::LobLbsToGrain(value); }
/**
 * @brief Converts grams to grains.
 * @param value Mass in grams.
 * @return Equivalent mass in grains.
 */
inline double GToGrain(double value) { return ::LobGToGrain(value); }
/**
 * @brief Converts kilograms to grains.
 * @param value Mass in kilograms.
 * @return Equivalent mass in grains.
 */
inline double KgToGrain(double value) { return ::LobKgToGrain(value); }

/**
 * @brief Converts kilograms per square meter to pounds mass per square inch.
 * @param value Sectional density in Kg/m^2.
 * @return Equivalent sectional density in lb/in^2.
 */
inline double KgSqMToPmsi(double value) { return ::LobKgSqMToPmsi(value); }

/**
 * @brief Converts feet per second to meters per second.
 * @param value Speed in feet per second.
 * @return Equivalent speed in meters per second.
 */
inline double FpsToMps(double value) { return ::LobFpsToMps(value); }
/**
 * @brief Converts meters per second to feet per second.
 * @param value Speed in meters per second.
 * @return Equivalent speed in feet per second.
 */
inline double MpsToFps(double value) { return ::LobMpsToFps(value); }
/**
 * @brief Converts kilometers per hour to miles per hour.
 * @param value Speed in kilometers per hour.
 * @return Equivalent speed in miles per hour.
 */
inline double KphToMph(double value) { return ::LobKphToMph(value); }
/**
 * @brief Converts Knots to miles per hour.
 * @param value Speed in Knots.
 * @return Equivalent speed in miles per hour.
 */
inline double KnToMph(double value) { return ::LobKnToMph(value); }

/**
 * @brief Converts milliseconds to seconds.
 * @param value Time in milliseconds.
 * @return Equivalent time in seconds.
 */
inline double MsToS(double value) { return ::LobMsToS(value); }
/**
 * @brief Converts microseconds to seconds.
 * @param value Time in microseconds.
 * @return Equivalent time in seconds.
 */
inline double UsToS(double value) { return ::LobUsToS(value); }
/**
 * @brief Converts seconds to milliseconds.
 * @param value Time in seconds.
 * @return Equivalent time in milliseconds.
 */
inline double SToMs(double value) { return ::LobSToMs(value); }
/**
 * @brief Converts seconds to microseconds.
 * @param value Time in seconds.
 * @return Equivalent time in microseconds.
 */
inline double SToUs(double value) { return ::LobSToUs(value); }

/**
 * @brief Converts degrees celsius to degrees fahrenheit.
 * @param value Temperature in degrees celsius.
 * @return Equivalent temperature in degrees fahrenheit.
 */
inline double DegCToDegF(double value) { return ::LobDegCToDegF(value); }

/** @} */

}  // namespace lob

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
