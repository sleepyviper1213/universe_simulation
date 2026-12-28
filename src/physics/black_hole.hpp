#pragma once

#include "units.hpp"

#include <mp-units/systems/si.h>

#include <numbers>

/**
 * \file
 * \brief A non-rotating (Schwarzschild) black hole. For the other kind see
 * rotating_black_hole.hpp.
 *
 * In the units of physics/units.hpp its geometry has no free parameter: the
 * mass only sets how many metres and seconds a unit is, which is what
 * PhysicalScale converts.
 */
namespace universe_simulation::physics {

/// GM/c^2, the r_g in formulas: 1 by the choice of units. Some texts use the
/// name for the Schwarzschild radius.
inline constexpr Radius GRAVITATIONAL_RADIUS = 1.0 * geometric_length;
/// 2 GM/c^2, the r_s in formulas. Follows from the mass alone.
inline constexpr Radius SCHWARZSCHILD_RADIUS = 2.0 * GRAVITATIONAL_RADIUS;
/// The event horizon. Only without rotation is it at the Schwarzschild radius.
inline constexpr Radius HORIZON_RADIUS = SCHWARZSCHILD_RADIUS;
/// Where light can circle the hole, on an unstable orbit.
inline constexpr Radius PHOTON_SPHERE_RADIUS = 3.0 * GRAVITATIONAL_RADIUS;
/// The innermost stable circular orbit, where a thin disk ends.
inline constexpr Radius ISCO_RADIUS = 6.0 * GRAVITATIONAL_RADIUS;
/// Light aimed closer than this to the centre, from far away, is captured.
inline constexpr ImpactParameter CRITICAL_IMPACT_PARAMETER =
	3.0 * std::numbers::sqrt3 * geometric_length;

/**
 * \brief How fast a clock at rest at \p radius runs against one far away:
 * 1 far away and 0 at the horizon. For a moving clock see orbit.hpp.
 * \pre \p radius is not inside the horizon.
 */
ClockRate clock_rate_at_rest(Radius radius);

/**
 * \brief From the time far away to the time on a clock at rest near the hole.
 * \param clock Where the clock is. \pre Not inside the horizon.
 * \param elapsed_far_away What a clock far away counted.
 * \return What the clock near the hole counted meanwhile, which is less.
 */
ProperTime elapsed_at_rest(Radius clock, CoordinateTime elapsed_far_away);

/// Angular velocity of a circular orbit, as seen from far away.
/// \pre \p radius is outside the photon sphere.
AngularVelocity orbital_angular_velocity(Radius radius);

/// Time a circular orbit takes, as seen from far away.
/// \pre \p radius is outside the photon sphere.
CoordinateTime orbital_period(Radius radius);

/**
 * \brief Angular radius of the shadow for an observer at rest at \p radius.
 * Past a quarter turn, the shadow covers more than half the sky.
 * \pre \p radius is not inside the horizon.
 */
AngularRadius shadow_angular_radius(Radius radius);

/// What the hole's own units are worth for a given mass.
class PhysicalScale {
public:
	/// \pre \p mass is positive.
	explicit PhysicalScale(Mass mass);

	[[nodiscard]] mp_units::quantity<radial_coordinate[mp_units::si::metre]>
	to_si(Radius radius) const;
	[[nodiscard]] mp_units::quantity<coordinate_time[mp_units::si::second]>
	to_si(CoordinateTime time) const;
	[[nodiscard]] mp_units::quantity<proper_time[mp_units::si::second]>
	to_si(ProperTime time) const;
	[[nodiscard]] Radius
	from_si(mp_units::quantity<radial_coordinate[mp_units::si::metre]> radius)
		const;

private:
	/// Scales times too: both units hang together through c.
	mp_units::quantity<mp_units::si::metre / geometric_length> length_scale_;
};

} // namespace universe_simulation::physics
