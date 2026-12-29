// Copyright (c) 2025  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

#ifndef LOB_H
#define LOB_H
// NOLINTBEGIN

#include <stddef.h>
#include <stdint.h>

#include "lob/lob_export.hpp"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup api_c C ABI (lob.h)
 * @brief Stable C99 narrow-waist ABI providing binary compatibility and foreign
 * function interface (FFI) bindings.
 * @{
 */

/** @brief The number of spline pieces comprising a drag function. */
#define LOB_SPLINE_SEGMENTS 15
/** @brief The size in bytes of the builder buffer. */
#define LOB_BUILDER_BUFFER_SIZE 320
/** @brief Total wind profile points, muzzle point included. */
#define LOB_WIND_POINTS 8

/** @brief Drag function type. */
typedef uint8_t LobDragFunctionT;
enum {
  kLobDragFunctionG1 = 1,  ///< @brief G1 drag function
  kLobDragFunctionG2 = 2,  ///< @brief G2 drag function
  kLobDragFunctionG5 = 5,  ///< @brief G5 drag function
  kLobDragFunctionG6 = 6,  ///< @brief G6 drag function
  kLobDragFunctionG7 = 7,  ///< @brief G7 drag function
  kLobDragFunctionG8 = 8   ///< @brief G8 drag function
};

/** @brief Atmosphere reference type. */
typedef uint8_t LobAtmosphereReferenceT;
enum {
  kLobAtmosphereReferenceArmyStandardMetro = 0,  ///< @brief Army Standard Metro
  kLobAtmosphereReferenceIcao =
      1  ///< @brief International Civil Aviation Organization (ICAO)
};

/** @brief Clock angle positions for wind direction. */
typedef uint8_t LobClockAngleT;
enum {
  kLobClockAngleI = 1,     ///< @brief one o'clock
  kLobClockAngleII = 2,    ///< @brief two o'clock
  kLobClockAngleIII = 3,   ///< @brief three o'clock
  kLobClockAngleIV = 4,    ///< @brief four o'clock
  kLobClockAngleV = 5,     ///< @brief five o'clock
  kLobClockAngleVI = 6,    ///< @brief six o'clock
  kLobClockAngleVII = 7,   ///< @brief seven o'clock
  kLobClockAngleVIII = 8,  ///< @brief eight o'clock
  kLobClockAngleIX = 9,    ///< @brief nine o'clock
  kLobClockAngleX = 10,    ///< @brief ten o'clock
  kLobClockAngleXI = 11,   ///< @brief eleven o'clock
  kLobClockAngleXII = 12   ///< @brief twelve o'clock
};

/**
 * @brief Error codes returned by the builder.
 * @note Error codes are append-only: add new codes immediately before
 * kLobErrorNumberOfErrors without renumbering or reusing existing values.
 */
typedef uint8_t LobErrorT;
enum {
  kLobErrorNone = 0,
  kLobErrorAirPressureOOR = 1,
  kLobErrorAltitudeOfBarometerOOR = 2,
  kLobErrorAltitudeOfFiringSiteOOR = 3,
  kLobErrorAltitudeOfThermometerOOR = 4,
  kLobErrorAzimuthOOR = 5,
  kLobErrorBallisticCoefficientOOR = 6,
  kLobErrorBallisticCoefficientRequired = 7,
  kLobErrorBaseDiameterOOR = 8,
  kLobErrorBcBandsInvalid = 9,
  kLobErrorBcBandsNotMonotonic = 10,
  kLobErrorBcBandsTooShort = 11,
  kLobErrorDiameterOOR = 12,
  kLobErrorHumidityOOR = 13,
  kLobErrorInitialVelocityRequired = 14,
  kLobErrorInternalError = 15,
  kLobErrorLatitudeOOR = 16,
  kLobErrorLaunchAngleRequired = 17,
  kLobErrorLengthOOR = 18,
  kLobErrorMachDragTableInvalid = 19,
  kLobErrorMachDragTableNotMonotonic = 20,
  kLobErrorMachDragTableTooShort = 21,
  kLobErrorMassOOR = 22,
  kLobErrorMaximumTimeOOR = 23,
  kLobErrorMeplatDiameterOOR = 24,
  kLobErrorNoseLengthOOR = 25,
  kLobErrorNotFormed = 26,
  kLobErrorOgiveRtROOR = 27,
  kLobErrorRangeAngleOOR = 28,
  kLobErrorSplineCoefsInvalid = 29,
  kLobErrorTailLengthOOR = 30,
  kLobErrorWindHeadingOOR = 31,
  kLobErrorWindProfileInvalid = 32,
  kLobErrorWindProfileNotMonotonic = 33,
  kLobErrorWindProfileTooLong = 34,
  kLobErrorZeroAngleOOR = 35,
  kLobErrorZeroDistanceOOR = 36,
  kLobErrorZeroUnreachable = 37,
  kLobErrorNumberOfErrors = 38  ///< @note Total number of enumerated Errors
};

/** @brief Gravity vector. */
typedef struct {
  double x;  ///< @brief Acceleration ft/s/s in the x-direction.
  double y;  ///< @brief Acceleration ft/s/s in the y-direction.
} LobGravity;

/** @brief Downrange wind profile point (horizontal-plane wind). */
typedef struct {
  double range_ft;    ///< @brief Downrange position in feet.
  double origin_deg;  ///< @brief Direction wind blows from in degrees (0
                      ///< headwind, 90 right-to-left from shooter's right,
                      ///< 180 tailwind, 270 left-to-right from shooter's
                      ///< left); wraps mod 360.
  double speed_mph;   ///< @brief Wind speed in miles per hour (effective
                      ///< height-normalized magnitude <= 1e5 fps).
  double height_ft;   ///< @brief Measurement height above ground in feet
                      ///< (>= 1e-3 ft, or NaN for 1-ft reference).
} LobWindPoint;

/** @brief Solver-ready wind profile node with frame-resolved components. */
typedef struct {
  uint32_t range_ft;  ///< @brief Downrange station in whole feet.
  double x_fps;       ///< @brief Wind in fps, frame X (downrange).
  double y_fps;       ///< @brief Wind in fps, frame Y (frame-up).
  double z_fps;       ///< @brief Wind in fps, lateral (+Z = shooter's right).
} LobWindNode;

/** @brief Coriolis effect parameters. */
typedef struct {
  double cos_l_sin_a;  ///< @brief 2*Omega*cos(latitude)*sin(azimuth)
  double sin_l;        ///< @brief 2*Omega*sin(latitude)
  double cos_l_cos_a;  ///< @brief 2*Omega*cos(latitude)*cos(azimuth)
} LobCoriolis;

/**
 * @brief Structure of parameters consumed by the solver.
 * @note This is not a user-friendly structure. Generate LobContext using the
 * provided LobBuilder.
 */
typedef struct {
  double drag_coeff;      ///< @brief Drag coefficient scaling factor.
  double speed_of_sound;  ///< @brief The local speed of sound in Fps.
  double mass;            ///< @brief Mass of the projectile in pounds.
  double optic_height;    ///< @brief Height of the optic above the bore.
  double optic_offset;    ///< @brief Lateral offset of the optic in feet (+Z =
                          ///< shooter's right).
  LobGravity gravity;     ///< @brief Gravity vector.
  LobCoriolis coriolis;   ///< @brief Coriolis effect parameters.
  double zero_angle;      ///< @brief Angle between sight and trajectory.
  double zero_azimuth;  ///< @brief Lateral angle between sight and trajectory.
  double stability_factor;  ///< @brief Miller stability factor.
  double aerodynamic_jump;  ///< @brief Aerodynamic jump effect in Moa.
  double spindrift_factor;  ///< @brief Spin drift factor.
  double k_lapse;           ///< @brief Projected linear density lapse coeff.
  double gravity_c1;        ///< @brief Linear Cassinis scale coeff per (p · g).
  double gravity_c2;  ///< @brief Quadratic Cassinis scale coeff per (p · g)^2.
  double max_time;    ///< @brief Max time of flight for solver.
  float drags[LOB_SPLINE_SEGMENTS * 4];     ///< @brief Drag curve coefficients.
  LobWindNode wind_nodes[LOB_WIND_POINTS];  ///< @brief Frame-resolved profile
                                            ///< nodes; [0] is the muzzle.
  double wind_shear_exponent;  ///< @brief Hellmann exponent alpha; scaling
                               ///< is always active, 0 disables it exactly.
  double velocity;         ///< @brief Initial velocity of projectile in Fps.
  uint16_t minimum_speed;  ///< @brief Minimum speed for solver.
  uint16_t step_size;      ///< @brief Solver step size in inches.
  LobErrorT error;         ///< @brief Error status after build.
  uint8_t wind_count;      ///< @brief Total wind points, 1..LOB_WIND_POINTS.
} LobContext;

/** @brief Structure holding the output results of a ballistic calculation. */
typedef struct {
  uint32_t range;    ///< @brief Associated range in feet.
  uint32_t energy;   ///< @brief Calculated energy in foot-pounds.
  double velocity;   ///< @brief Calculated velocity in feet per second.
  double elevation;  ///< @brief Elevation change in inches (forward-solution)
                     ///< or MOA adjustment (inverse-solution).
  double
      deflection;  ///< @brief Windage deflection in inches (forward-solution,
                   ///< + = bullet right of sight line) or MOA adjustment
                   ///< (inverse-solution, + = dial right).
  double time_of_flight;  ///< @brief Time of flight in seconds.
} LobOutput;

/** @brief Opaque builder type for constructing LobContext objects. */
typedef struct {
  union {
    double align_double;
    size_t align_size;
    uint8_t buffer[LOB_BUILDER_BUFFER_SIZE];
  } buffer;
} LobBuilder;

/** @brief Gets the library version in major.minor.patch format. */
LOB_EXPORT extern const char* LobVersion(void);

/**
 * @brief Gets the byte size of an opaque LobBuilder struct.
 * @return sizeof(LobBuilder) in bytes.
 */
LOB_EXPORT extern size_t LobBuilderSize(void);

/**
 * @brief Gets the byte size of a LobContext struct.
 * @return sizeof(LobContext) in bytes.
 */
LOB_EXPORT extern size_t LobContextSize(void);

/** @brief Initializes a builder to default state. No-op if pbuilder is null. */
LOB_EXPORT extern void LobBuilderInit(LobBuilder* pbuilder);
/** @brief Destroys a builder and releases resources. No-op if pbuilder is null.
 */
LOB_EXPORT extern void LobBuilderDestroy(LobBuilder* pbuilder);
/** @brief Copies builder state from src to dst. No-op if either is null. */
LOB_EXPORT extern void LobBuilderCopy(LobBuilder* dst, const LobBuilder* src);
/** @brief Resets a builder state by re-initializing. No-op if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderReset(LobBuilder* pbuilder);

/**
 * @brief Sets the ballistic coefficient (Psi).
 * @param pbuilder Pointer to the builder.
 * @param value The ballistic coefficient value in [1e-4, 1e5] psi (bounded
 * to prevent float reciprocal overflow in spline scaling).
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderBallisticCoefficientPsi(
    LobBuilder* pbuilder, double value);

/**
 * @brief Sets the atmosphere reference associated with ballistic coefficient.
 * @param pbuilder Pointer to the builder.
 * @param type The atmosphere reference type.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderBCAtmosphere(
    LobBuilder* pbuilder, LobAtmosphereReferenceT type);

/**
 * @brief Sets the drag function associated with ballistic coefficient.
 * @note Does not clear a table loaded via LobBuilderSplineFitTable,
 * LobBuilderBCVelocityBands, or LobBuilderSplineCoefficients; those override
 * the drag function at Build time. If multiple drag sources are configured,
 * the last call wins regardless of order. Call LobBuilderReset to return to
 * a standard drag function.
 * @param pbuilder Pointer to the builder.
 * @param type The drag function type.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderBCDragFunction(LobBuilder* pbuilder,
                                                       LobDragFunctionT type);

/**
 * @brief Sets the projectile diameter (caliber) in inches.
 * @param pbuilder Pointer to the builder.
 * @param value The diameter in inches, finite in [1e-2, 1e3].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderDiameterInch(LobBuilder* pbuilder,
                                                     double value);

/**
 * @brief Sets the projectile meplat diameter in inches.
 * @param pbuilder Pointer to the builder.
 * @param value The meplat in inches, finite in [0, 1e3] and strictly less than
 * diameter when diameter is set.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderMeplatDiameterInch(LobBuilder* pbuilder,
                                                           double value);

/**
 * @brief Sets the projectile base diameter in inches.
 * @param pbuilder Pointer to the builder.
 * @param value The base diameter in inches, finite in [1e-3, 1e3] and <=
 * diameter when diameter is set.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderBaseDiameterInch(LobBuilder* pbuilder,
                                                         double value);

/**
 * @brief Sets the projectile length in inches.
 * @param pbuilder Pointer to the builder.
 * @param value The length in inches, finite in [1e-2, 1e4].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderLengthInch(LobBuilder* pbuilder,
                                                   double value);

/**
 * @brief Sets the projectile nose length in inches.
 * @param pbuilder Pointer to the builder.
 * @param value The nose length in inches, finite in [0, 1e4] and <= length
 * when length is set.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderNoseLengthInch(LobBuilder* pbuilder,
                                                       double value);

/**
 * @brief Sets the projectile tail length in inches.
 * @param pbuilder Pointer to the builder.
 * @param value The tail length in inches, finite in [0, 1e4] with nose + tail
 * length <= length when length is set.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderTailLengthInch(LobBuilder* pbuilder,
                                                       double value);

/**
 * @brief Sets the Rt/R ratio of the projectile ogive.
 * @param pbuilder Pointer to the builder.
 * @param value The Rt/R ratio, finite in [0.01, 1.0].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderOgiveRtR(LobBuilder* pbuilder,
                                                 double value);

/**
 * @brief Loads a custom Mach vs Drag table for the projectile.
 * @details This is a direct alternative to using a ballistic coefficient and
 * a reference drag function.
 * @note If the table does not span Mach 0..5 it is extrapolated; if
 * extrapolation would produce invalid drag, Build returns
 * ::kLobErrorMachDragTableInvalid — pad the table with explicit entries at
 * 0 and/or 5.0 to define the desired edge behavior.
 * @warning The caller must keep pmachs and pdrags valid until LobBuilderBuild
 * is called. The builder copies no data; the pointers are referenced during
 * Build().
 * @param pbuilder Pointer to the builder.
 * @param pmachs Pointer to an array of mach values.
 * @param pdrags Pointer to an array of associated drag values.
 * @param size The number of mach-drag pairs in the table.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderSplineFitTable(LobBuilder* pbuilder,
                                                       const float* pmachs,
                                                       const float* pdrags,
                                                       size_t size);

/**
 * @brief Loads ballistic coefficients measured at multiple velocities.
 * @details A projectile's effective BC varies with velocity. Supplying BCs at
 * several velocities tailors the drag function set via
 * LobBuilderBCDragFunction to better fit the projectile's actual
 * velocity-dependent drag. A constant BC across all bands reproduces the
 * drag curve of LobBuilderBallisticCoefficientPsi with that BC.
 * @note The BCs use the same units as LobBuilderBallisticCoefficientPsi and
 * respect the atmosphere reference set via LobBuilderBCAtmosphere.
 * @warning The caller must keep pfps and pbcs valid until LobBuilderBuild
 * is called. The builder copies no data; the pointers are referenced during
 * Build().
 * @param pbuilder Pointer to the builder.
 * @param pfps Pointer to an array of velocity values in feet per second.
 * @param pbcs Pointer to an array of associated ballistic coefficients.
 * @param size The number of velocity-bc pairs. Must be at least 2 and at most
 * 16; velocities must be positive, strictly increasing in Mach, with the
 * highest velocity below Mach 5; BCs must be finite in [1e-4, 1e5] psi.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderBCVelocityBands(LobBuilder* pbuilder,
                                                        const float* pfps,
                                                        const float* pbcs,
                                                        size_t size);

/**
 * @brief Loads precomputed native spline coefficients for the drag curve.
 * @details Directly sets the 60 coefficients used by the solver, bypassing
 * Mach-vs-drag table fitting and BC scaling. This is the lowest-level drag
 * input, useful for round-tripping a previously built context or importing
 * coefficients from another lob instance. The array is `drags` as stored in
 * `LobContext.drags`.
 * @note This overrides any drag function, custom table, or BC bands; the last
 * drag-setting call wins. Call `LobBuilderReset` to return to a standard drag
 * function.
 * @warning The caller must keep `pcoefs` valid until `LobBuilderBuild` is
 * called. The builder copies no data; the pointer is referenced during
 * `Build()`.
 * @param pbuilder Pointer to the builder.
 * @param pcoefs Pointer to an array of `LOB_SPLINE_SEGMENTS * 4` finite
 * coefficients whose piecewise cubic segments remain non-negative across
 * Mach 0..5 (otherwise `Build` fails with ::kLobErrorSplineCoefsInvalid).
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderSplineCoefficients(LobBuilder* pbuilder,
                                                           const float* pcoefs);

/**
 * @brief Sets the projectile mass in grains.
 * @param pbuilder Pointer to the builder.
 * @param value The mass in grains, finite in [1e-2, 1e9].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderMassGrains(LobBuilder* pbuilder,
                                                   double value);

/**
 * @brief Sets the initial velocity of the projectile in feet per second.
 * @param pbuilder Pointer to the builder.
 * @param value The initial velocity in fps, finite in (0, 65535].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderInitialVelocityFps(LobBuilder* pbuilder,
                                                           double value);

/**
 * @brief Sets the height of the optic above the bore in inches.
 * @param pbuilder Pointer to the builder.
 * @param value The optic height in inches, finite in [-1e5, 1e5].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderOpticHeightInches(LobBuilder* pbuilder,
                                                          double value);

/**
 * @brief Sets the lateral offset of the optic from the bore in inches.
 * @note Positive indicates optic to the shooter's right of the bore (mapped
 * to frame Z as +value / 12 ft in LobContext.optic_offset, where +Z is right).
 * @param pbuilder Pointer to the builder.
 * @param value The lateral offset in inches, finite in [-1e5, 1e5].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderOpticLateralOffsetInches(
    LobBuilder* pbuilder, double value);

/**
 * @brief Sets the twist rate of the barrel in inches per turn.
 * @note Used to calculate adjustments for spin drift and aerodynamic jump.
 * @param pbuilder Pointer to the builder.
 * @param value The twist rate in inches per turn.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderTwistInchesPerTurn(LobBuilder* pbuilder,
                                                           double value);

/**
 * @brief Sets the angle between the sight and launch angle used to achieve
 * zero.
 * @note This is a portable zero value useful when firing conditions differ
 * from zeroing conditions.
 * @param pbuilder Pointer to the builder.
 * @param value The zero angle in MOA, finite in [-2700, 2700] (+/-45 deg).
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderZeroAngleMOA(LobBuilder* pbuilder,
                                                     double value);

/**
 * @brief Sets the lateral angle between the sight and launch vector used to
 * achieve zero (bypassing numerical zero search).
 * @note Useful for calibrated offset optics or when firing conditions differ
 * from zeroing conditions.
 * @param pbuilder Pointer to the builder.
 * @param value The zero azimuth angle in MOA, finite in [-2700, 2700]
 * (+/-45 deg; + = bore aimed right in frame Z, toward a right-offset optic).
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderZeroAzimuthMOA(LobBuilder* pbuilder,
                                                       double value);

/**
 * @brief Sets the zero distance in yards.
 * @param pbuilder Pointer to the builder.
 * @param value The zero distance in yards, finite in (0, 20000] when solving
 * for launch angle (bounds solver integration work).
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderZeroDistanceYds(LobBuilder* pbuilder,
                                                        double value);

/**
 * @brief Sets the zero impact height in inches.
 * @note This would be used if zeroing three inches high at 100 yards for
 * example.
 * @param pbuilder Pointer to the builder.
 * @param value The zero impact height in inches, finite in [-1e5, 1e5] when
 * solving for launch angle.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderZeroImpactHeightInches(
    LobBuilder* pbuilder, double value);

/**
 * @brief Sets the altitude of the firing site in feet.
 * @param pbuilder Pointer to the builder.
 * @param value The altitude in feet.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderAltitudeOfFiringSiteFt(
    LobBuilder* pbuilder, double value);

/**
 * @brief Sets the air pressure in inches of mercury (inHg).
 * @param pbuilder Pointer to the builder.
 * @param value The air pressure in inHg, finite in [1e-2, 1000] (prevents
 * near-vacuum underflow and extreme-pressure air-density overflow).
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderAirPressureInHg(LobBuilder* pbuilder,
                                                        double value);

/**
 * @brief Sets the altitude of the location where air pressure was taken in
 * feet.
 * @note This only has an effect if the air pressure was taken from a site
 * other than the firing site with a different altitude such as a nearby
 * weather station. When air pressure is set, the lapse-adjusted barometer
 * temperature must also stay in [-200, 300] deg F.
 * @param pbuilder Pointer to the builder.
 * @param value The altitude in feet.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderAltitudeOfBarometerFt(
    LobBuilder* pbuilder, double value);

/**
 * @brief Sets the temperature in degrees Fahrenheit.
 * @param pbuilder Pointer to the builder.
 * @param value The temperature in degrees F, finite in (-459.67, 300] with
 * lapse-adjusted firing-site temperature (and barometer temperature when air
 * pressure is set) in [-200, 300] deg F.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderTemperatureDegF(LobBuilder* pbuilder,
                                                        double value);

/**
 * @brief Sets the altitude of the location where temperature was taken in
 * feet.
 * @note This only has an effect if the temperature was taken from a site
 * other than the firing site with a different altitude such as a nearby
 * weather station.
 * @param pbuilder Pointer to the builder.
 * @param value The altitude in feet.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderAltitudeOfThermometerFt(
    LobBuilder* pbuilder, double value);

/**
 * @brief Sets the relative humidity at the firing site in percent.
 * @param pbuilder Pointer to the builder.
 * @param value The relative humidity in [0, 100] percent; must also keep
 * the dry-air humidity correction positive at the firing-site temperature.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderRelativeHumidityPercent(
    LobBuilder* pbuilder, double value);

/**
 * @brief Sets the wind heading (direction air blows toward) using a clock
 * angle.
 * @note 12 = tailwind (+X), 3 = left-to-right crosswind blowing toward
 * shooter's right (+Z), 6 = headwind (-X), 9 = right-to-left crosswind blowing
 * toward shooter's left (-Z).
 * @param pbuilder Pointer to the builder.
 * @param value The wind heading as a clock angle in [1, 12].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderWindHeading(LobBuilder* pbuilder,
                                                    LobClockAngleT value);

/**
 * @brief Sets the wind heading (direction air blows toward) in degrees.
 * @note 0 = tailwind (+X), 90 = left-to-right crosswind blowing toward
 * shooter's right (+Z), 180 = headwind (-X), 270 = right-to-left crosswind
 * blowing toward shooter's left (-Z).
 * @param pbuilder Pointer to the builder.
 * @param value The wind heading in degrees, finite in [-360, 360] deg.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderWindHeadingDeg(LobBuilder* pbuilder,
                                                       double value);

/**
 * @brief Sets the wind origin (direction air blows from) using a clock angle.
 * @note 12 = headwind (-X), 3 = right-to-left crosswind from shooter's right
 * (-Z), 6 = tailwind (+X), 9 = left-to-right crosswind from shooter's left
 * (+Z). Last setter wins against LobBuilderWindHeading*.
 * @param pbuilder Pointer to the builder.
 * @param value The wind origin as a clock angle in [1, 12].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderWindOrigin(LobBuilder* pbuilder,
                                                   LobClockAngleT value);

/**
 * @brief Sets the wind origin (direction air blows from) in degrees.
 * @note 0 = headwind (-X), 90 = right-to-left crosswind from shooter's right
 * (-Z), 180 = tailwind (+X), 270 = left-to-right crosswind from shooter's left
 * (+Z). Last setter wins against LobBuilderWindHeading*.
 * @param pbuilder Pointer to the builder.
 * @param value The wind origin in degrees, finite in [-360, 360] deg.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderWindOriginDeg(LobBuilder* pbuilder,
                                                      double value);

/**
 * @brief Sets the wind speed in feet per second.
 * @param pbuilder Pointer to the builder.
 * @param value The wind speed in fps, finite with |value| <= 1e5.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderWindSpeedFps(LobBuilder* pbuilder,
                                                     double value);

/**
 * @brief Sets the wind speed in miles per hour.
 * @param pbuilder Pointer to the builder.
 * @param value The wind speed in mph, finite with equivalent speed <= 1e5 fps.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderWindSpeedMph(LobBuilder* pbuilder,
                                                     double value);

/**
 * @brief Sets the downrange wind profile points (origin-based).
 * @note Each point's origin_deg is the direction air blows from (0 = headwind
 * -X, 90 = right-to-left -Z, 180 = tailwind +X, 270 = left-to-right +Z).
 * Each point's wind is normalized to the fixed 1-ft reference at Build via the
 * power law using its measurement height (>= 1e-3 ft, or NaN for the 1-ft
 * reference); normalized speed magnitude must not exceed 1e5 fps.
 * @param pbuilder Pointer to the builder.
 * @param ppoints Pointer to an array of wind profile points.
 * @param count The number of wind profile points.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderWindProfile(LobBuilder* pbuilder,
                                                    const LobWindPoint* ppoints,
                                                    size_t count);

/**
 * @brief Sets downrange wind profile points interpreting each point's
 * origin_deg field as wind heading (direction air blows toward).
 * @note Keeps LobWindPoint ABI unchanged; skips the +180 deg origin rotation.
 * Last setter wins against LobBuilderWindProfile and uniform wind setters.
 * @param pbuilder Pointer to the builder.
 * @param ppoints Pointer to an array of wind profile points.
 * @param count The number of wind profile points.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderWindProfileHeading(
    LobBuilder* pbuilder, const LobWindPoint* ppoints, size_t count);

/**
 * @brief Sets the Hellmann shear exponent for wind profile height scaling.
 * @details Wind shear follows the power law with this exponent; scaling is
 * off unless opted in with a nonzero value (0 disables it exactly).
 * Defaults to 0 when unset. Typical values when enabling: open water 0.10,
 * open grassland 0.143, farmland/crops 0.20, suburban 0.25, forest/urban
 * 0.30.
 * @param pbuilder Pointer to the builder.
 * @param value The shear exponent in [0, 1].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderWindShearExponent(LobBuilder* pbuilder,
                                                          double value);

/**
 * @brief Sets the azimuth (bearing) of the target in degrees.
 * @note Used for making coriolis effect corrections.
 * @param pbuilder Pointer to the builder.
 * @param value The azimuth in degrees, finite in [-360, 360].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderAzimuthDeg(LobBuilder* pbuilder,
                                                   double value);

/**
 * @brief Sets the latitude of the firing location in degrees.
 * @note Used for making coriolis effect corrections.
 * @param pbuilder Pointer to the builder.
 * @param value The latitude in degrees, finite in [-90, 90].
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderLatitudeDeg(LobBuilder* pbuilder,
                                                    double value);

/**
 * @brief Sets the range angle (inclination) to the target in degrees.
 * @param pbuilder Pointer to the builder.
 * @param value The range angle in degrees, finite in (-90, 90).
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderRangeAngleDeg(LobBuilder* pbuilder,
                                                      double value);

/**
 * @brief Sets the minimum speed threshold for the solver.
 * @param pbuilder Pointer to the builder.
 * @param value The minimum speed in feet per second (fps) at which the solver
 * will stop calculations.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderMinimumSpeed(LobBuilder* pbuilder,
                                                     uint16_t value);

/**
 * @brief Sets the minimum energy threshold for the solver.
 * @param pbuilder Pointer to the builder.
 * @param value The minimum energy in foot-pounds (ft*lbf) at which the solver
 * will stop calculations.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderMinimumEnergy(LobBuilder* pbuilder,
                                                      uint16_t value);

/**
 * @brief Sets the maximum time of flight for the solver.
 * @param pbuilder Pointer to the builder.
 * @param value The maximum time in seconds, finite in [0, 3600] (solver
 * also enforces a 100,000-step cap per trajectory).
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderMaximumTime(LobBuilder* pbuilder,
                                                    double value);

/**
 * @brief Sets the step size for the numerical solver.
 * @note If set to zero (the default) the solver uses a 1-yard step.
 * @param pbuilder Pointer to the builder.
 * @param value The spatial step size in inches. 0 = default.
 * @return Pointer to the builder, or nullptr if pbuilder is null.
 */
LOB_EXPORT extern LobBuilder* LobBuilderStepSize(LobBuilder* pbuilder,
                                                 uint16_t value);

/**
 * @brief Builds the LobContext object with the configured parameters.
 * @param pbuilder Pointer to the builder.
 * @param presult Pointer to the LobContext to populate. Null pointers are
 * ignored (the call is a no-op).
 */
LOB_EXPORT extern void LobBuilderBuild(LobBuilder* pbuilder,
                                       LobContext* presult);

/**
 * @brief Gets the build error status stored in a LobContext.
 * @param pctx Pointer to the LobContext to inspect.
 * @return The context's LobErrorT status, or kLobErrorInternalError if pctx is
 * null.
 */
LOB_EXPORT extern LobErrorT LobContextError(const LobContext* pctx);

/**
 * @brief Returns firing-site speed of sound in fps stored in a LobContext.
 * @param pctx Pointer to the LobContext to inspect.
 * @return Speed of sound in fps, or NaN if pctx is null or failed to build.
 */
LOB_EXPORT extern double LobContextSpeedOfSoundFps(const LobContext* pctx);

/**
 * @brief Returns firing-site air density in lb/ft^3 derived from the context.
 * @param pctx Pointer to the LobContext to inspect.
 * @return Air density in lb/ft^3, or NaN if pctx is null or failed to build.
 */
LOB_EXPORT extern double LobContextAirDensityLbsPerCuFt(const LobContext* pctx);

/**
 * @brief Returns firing-site gravity magnitude in ft/s^2 stored in a
 * LobContext.
 * @param pctx Pointer to the LobContext to inspect.
 * @return Gravity magnitude in ft/s^2, or NaN if pctx is null or failed to
 * build.
 */
LOB_EXPORT extern double LobContextGravityFpsSq(const LobContext* pctx);

/**
 * @brief Returns computed bore elevation zero angle in MOA.
 * @param pctx Pointer to the LobContext to inspect.
 * @return Zero elevation angle in MOA, or NaN if pctx is null or failed to
 * build.
 */
LOB_EXPORT extern double LobContextZeroAngleMoa(const LobContext* pctx);

/**
 * @brief Returns computed bore azimuth zero angle in MOA.
 * @param pctx Pointer to the LobContext to inspect.
 * @return Zero azimuth angle in MOA, or NaN if pctx is null or failed to build.
 */
LOB_EXPORT extern double LobContextZeroAzimuthMoa(const LobContext* pctx);

/**
 * @brief Returns computed Miller/Boatright gyroscopic stability factor (Sg).
 * @param pctx Pointer to the LobContext to inspect.
 * @return Stability factor, or NaN if pctx is null, failed to build, or unset.
 */
LOB_EXPORT extern double LobContextStabilityFactor(const LobContext* pctx);

/**
 * @brief Returns computed Litz aerodynamic jump in MOA.
 * @param pctx Pointer to the LobContext to inspect.
 * @return Aerodynamic jump in MOA (0.0 when no crosswind/spin), or NaN if pctx
 * is null or failed to build.
 */
LOB_EXPORT extern double LobContextAerodynamicJumpMoa(const LobContext* pctx);

/**
 * @brief Copies the lob-native pre-scaled drag spline coefficients into pcoefs.
 * @details Copies LOB_SPLINE_SEGMENTS * 4 (60) floats representing the exact
 * spline stored in pctx->drags with BC and atmosphere reference already baked
 * in. Pairs 1-to-1 with LobBuilderSplineCoefficients for caching fitted curves
 * across rebuilds. Because BC, atmosphere reference, and (for FPS-based BC
 * velocity bands) build-time speed of sound are baked in, exported coefficients
 * are not interchangeable across different BCs—or across speed-of-sound
 * changes for BC velocity bands—without refitting from the original inputs.
 * @param pctx Pointer to the LobContext to inspect.
 * @param pcoefs Destination buffer for at least count floats.
 * @param count Capacity of pcoefs in floats.
 * @return LOB_SPLINE_SEGMENTS * 4 on success, or 0 if pctx or pcoefs is null,
 * count < LOB_SPLINE_SEGMENTS * 4, or the context failed to build.
 */
LOB_EXPORT extern size_t LobContextSplineCoefficients(const LobContext* pctx,
                                                      float* pcoefs,
                                                      size_t count);

/**
 * @brief Solves the exterior ballistics problem for a given set of ranges.
 * Results contain a forward-solution.
 * @note A forward-solution solves for the expected change in elevation and
 * deflection (in inches) at a given range.
 * @param pctx Pointer to context parameters for the calculation.
 * @param pranges Pointer to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @param size The number of ranges to solve for.
 * @return The number of successful solutions.
 */
LOB_EXPORT extern size_t LobSolve(const LobContext* pctx,
                                  const uint32_t* pranges, LobOutput* pouts,
                                  size_t size);

/**
 * @brief Solves the exterior ballistics problem with lapse-scaled air.
 * Results contain a forward-solution.
 * @note Air density and the speed of sound are recomputed along the flight.
 * Use this path when altitude changes can matter, including extreme range or
 * high-arc shots. Ordinary short-range trajectories should use LobSolve.
 * @param pctx Pointer to context parameters for the calculation.
 * @param pranges Pointer to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @param size The number of ranges to solve for.
 * @return The number of successful solutions.
 */
LOB_EXPORT extern size_t LobSolveELR(const LobContext* pctx,
                                     const uint32_t* pranges, LobOutput* pouts,
                                     size_t size);

/**
 * @brief Solves the exterior ballistics problem for a given set of ranges.
 * Results contain an inverse-solution.
 * @note An inverse-solution solves for the adjustments (in MOA) required to
 * hit at a given range. This is one forward solve followed by the closed-form
 * geometric correction; it performs no iterative angle search. Entries with
 * zero range are counted and their adjustments are zeroed. Adjustments for
 * ranges the projectile cannot reach (fall-short solutions) are not produced;
 * solving stops at the first such entry.
 * @param pctx Pointer to context parameters for the calculation.
 * @param pranges Pointer to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @param size The number of ranges to solve for.
 * @return The number of successful solutions.
 */
LOB_EXPORT extern size_t LobSolveInverse(const LobContext* pctx,
                                         const uint32_t* pranges,
                                         LobOutput* pouts, size_t size);

/**
 * @brief Solves the exterior ballistics problem with lapse-scaled air.
 * Results contain an inverse-solution.
 * @note Starts from the cheap LobSolveInverse answer as a seed, then solves
 * every nonzero reached range with the lapse-scaled angle solver (no drop
 * threshold). Both elevation and the lapse-scaled arrival fields (velocity,
 * energy, deflection, time_of_flight) reflect the converged ELR shot.
 * Entries with zero range are counted and their adjustments
 * are zeroed; solving stops at the first unreachable or non-converging entry.
 * @param pctx Pointer to context parameters for the calculation.
 * @param pranges Pointer to an array of ranges (in feet) to solve for.
 * @param pouts Pointer to an array where the output results will be stored.
 * @param size The number of ranges to solve for.
 * @return The number of successful solutions.
 */
LOB_EXPORT extern size_t LobSolveInverseELR(const LobContext* pctx,
                                            const uint32_t* pranges,
                                            LobOutput* pouts, size_t size);

/** @brief Converts minutes of angle (MOA) to milliradians (MIL).
 * @param value Angle in MOA.
 * @return Equivalent angle in MIL.
 */
LOB_EXPORT extern double LobMoaToMil(double value);
/** @brief Converts minutes of angle (MOA) to degrees.
 * @param value Angle in MOA.
 * @return Equivalent angle in degrees.
 */
LOB_EXPORT extern double LobMoaToDeg(double value);
/** @brief Converts minutes of angle (MOA) to inches per hundred yards (IPHY).
 * @param value Angle in MOA.
 * @return Equivalent angle in IPHY.
 */
LOB_EXPORT extern double LobMoaToIphy(double value);
/**
 * @brief Converts minutes of angle (MOA) to projected inches at a given
 * range in feet.
 * @param value Angle in MOA.
 * @param range_ft Range in feet.
 * @return Equivalent projected inches.
 */
LOB_EXPORT extern double LobMoaToInch(double value, double range_ft);

/** @brief Converts milliradians (MIL) to minutes of angle (MOA).
 * @param value Angle in MIL.
 * @return Equivalent angle in MOA.
 */
LOB_EXPORT extern double LobMilToMoa(double value);
/** @brief Converts milliradians (MIL) to degrees.
 * @param value Angle in MIL.
 * @return Equivalent angle in degrees.
 */
LOB_EXPORT extern double LobMilToDeg(double value);
/** @brief Converts milliradians (MIL) to inches per hundred yards (IPHY).
 * @param value Angle in MIL.
 * @return Equivalent angle in IPHY.
 */
LOB_EXPORT extern double LobMilToIphy(double value);
/**
 * @brief Converts milliradians (MIL) to projected inches at a given
 * range in feet.
 * @param value Angle in MIL.
 * @param range_ft Range in feet.
 * @return Equivalent projected inches.
 */
LOB_EXPORT extern double LobMilToInch(double value, double range_ft);

/** @brief Converts degrees to minutes of angle (MOA).
 * @param value Angle in degrees.
 * @return Equivalent angle in MOA.
 */
LOB_EXPORT extern double LobDegToMoa(double value);
/** @brief Converts degrees to milliradians (MIL).
 * @param value Angle in degrees.
 * @return Equivalent angle in MIL.
 */
LOB_EXPORT extern double LobDegToMil(double value);

/**
 * @brief Inches of projection at a given range to minutes of angle (MOA).
 * @param value Projected inches.
 * @param range_ft Range in feet.
 * @return Equivalent angle in MOA.
 */
LOB_EXPORT extern double LobInchToMoa(double value, double range_ft);
/**
 * @brief Inches of projection at a given range to milliradians (MIL).
 * @param value Projected inches.
 * @param range_ft Range in feet.
 * @return Equivalent angle in MIL.
 */
LOB_EXPORT extern double LobInchToMil(double value, double range_ft);
/**
 * @brief Inches of projection at a given range to degrees.
 * @param value Projected inches.
 * @param range_ft Range in feet.
 * @return Equivalent angle in degrees.
 */
LOB_EXPORT extern double LobInchToDeg(double value, double range_ft);

/** @brief Converts joules to foot-pounds.
 * @param value Energy in joules.
 * @return Equivalent energy in foot-pounds.
 */
LOB_EXPORT extern double LobJToFtLbs(double value);
/** @brief Converts foot-pounds to joules.
 * @param value Energy in foot-pounds.
 * @return Equivalent energy in joules.
 */
LOB_EXPORT extern double LobFtLbsToJ(double value);

/** @brief Converts meters to yards.
 * @param value Length in meters.
 * @return Equivalent length in yards.
 */
LOB_EXPORT extern double LobMToYd(double value);
/** @brief Converts yards to feet.
 * @param value Length in yards.
 * @return Equivalent length in feet.
 */
LOB_EXPORT extern double LobYdToFt(double value);
/** @brief Converts meters to feet.
 * @param value Length in meters.
 * @return Equivalent length in feet.
 */
LOB_EXPORT extern double LobMToFt(double value);
/** @brief Converts feet to inches.
 * @param value Length in feet.
 * @return Equivalent length in inches.
 */
LOB_EXPORT extern double LobFtToIn(double value);
/** @brief Converts millimeters to inches.
 * @param value Length in millimeters.
 * @return Equivalent length in inches.
 */
LOB_EXPORT extern double LobMmToIn(double value);
/** @brief Converts centimeters to inches.
 * @param value Length in centimeters.
 * @return Equivalent length in inches.
 */
LOB_EXPORT extern double LobCmToIn(double value);
/** @brief Converts yards to meters.
 * @param value Length in yards.
 * @return Equivalent length in meters.
 */
LOB_EXPORT extern double LobYdToM(double value);
/** @brief Converts feet to meters.
 * @param value Length in feet.
 * @return Equivalent length in meters.
 */
LOB_EXPORT extern double LobFtToM(double value);
/** @brief Converts feet to yards.
 * @param value Length in feet.
 * @return Equivalent length in yards.
 */
LOB_EXPORT extern double LobFtToYd(double value);
/** @brief Converts inches to millimeters.
 * @param value Length in inches.
 * @return Equivalent length in millimeters.
 */
LOB_EXPORT extern double LobInToMm(double value);
/** @brief Converts inches to centimeters.
 * @param value Length in inches.
 * @return Equivalent length in centimeters.
 */
LOB_EXPORT extern double LobInToCm(double value);
/** @brief Converts inches to feet.
 * @param value Length in inches.
 * @return Equivalent length in feet.
 */
LOB_EXPORT extern double LobInToFt(double value);

/** @brief Converts pascals to inches of mercury.
 * @param value Pressure in pascals.
 * @return Equivalent pressure in inches of mercury.
 */
LOB_EXPORT extern double LobPaToInHg(double value);
/** @brief Converts millibars to inches of mercury.
 * @param value Pressure in millibars.
 * @return Equivalent pressure in inches of mercury.
 */
LOB_EXPORT extern double LobMbarToInHg(double value);
/** @brief Converts pounds per square inch (PSI) to inches of mercury.
 * @param value Pressure in PSI.
 * @return Equivalent pressure in inches of mercury.
 */
LOB_EXPORT extern double LobPsiToInHg(double value);

/** @brief Converts pounds to grains.
 * @param value Mass in pounds.
 * @return Equivalent mass in grains.
 */
LOB_EXPORT extern double LobLbsToGrain(double value);
/** @brief Converts grams to grains.
 * @param value Mass in grams.
 * @return Equivalent mass in grains.
 */
LOB_EXPORT extern double LobGToGrain(double value);
/** @brief Converts kilograms to grains.
 * @param value Mass in kilograms.
 * @return Equivalent mass in grains.
 */
LOB_EXPORT extern double LobKgToGrain(double value);

/**
 * @brief Converts kilograms per square meter to pounds mass per square inch.
 * @param value Sectional density in Kg/m^2.
 * @return Equivalent sectional density in lb/in^2.
 */
LOB_EXPORT extern double LobKgSqMToPmsi(double value);

/** @brief Converts feet per second to meters per second.
 * @param value Speed in feet per second.
 * @return Equivalent speed in meters per second.
 */
LOB_EXPORT extern double LobFpsToMps(double value);
/** @brief Converts meters per second to feet per second.
 * @param value Speed in meters per second.
 * @return Equivalent speed in feet per second.
 */
LOB_EXPORT extern double LobMpsToFps(double value);
/** @brief Converts kilometers per hour to miles per hour.
 * @param value Speed in kilometers per hour.
 * @return Equivalent speed in miles per hour.
 */
LOB_EXPORT extern double LobKphToMph(double value);
/** @brief Converts Knots to miles per hour.
 * @param value Speed in Knots.
 * @return Equivalent speed in miles per hour.
 */
LOB_EXPORT extern double LobKnToMph(double value);

/** @brief Converts milliseconds to seconds.
 * @param value Time in milliseconds.
 * @return Equivalent time in seconds.
 */
LOB_EXPORT extern double LobMsToS(double value);
/** @brief Converts microseconds to seconds.
 * @param value Time in microseconds.
 * @return Equivalent time in seconds.
 */
LOB_EXPORT extern double LobUsToS(double value);
/** @brief Converts seconds to milliseconds.
 * @param value Time in seconds.
 * @return Equivalent time in milliseconds.
 */
LOB_EXPORT extern double LobSToMs(double value);
/** @brief Converts seconds to microseconds.
 * @param value Time in seconds.
 * @return Equivalent time in microseconds.
 */
LOB_EXPORT extern double LobSToUs(double value);

/**
 * @brief Converts degrees celsius to degrees fahrenheit.
 * @param value Temperature in degrees celsius.
 * @return Equivalent temperature in degrees fahrenheit.
 */
LOB_EXPORT extern double LobDegCToDegF(double value);

/** @} */

#ifdef __cplusplus
}
#endif
// NOLINTEND
#endif  // LOB_H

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
