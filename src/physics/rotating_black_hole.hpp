#pragma once

#include "units.hpp"
#include "vec3.hpp"

#include <cstdint>

/**
 * \file
 * \brief A rotating (Kerr) black hole, and orbits in the plane of its equator.
 * It rotates about the y axis, counter-clockwise seen from +y.
 *
 * The radius is the Boyer-Lindquist r. Without rotation that is the
 * Schwarzschild r, and everything here equals its counterpart in
 * black_hole.hpp.
 */
namespace universe_simulation::physics {

/// How fast a black hole rotates: its angular momentum in units of GM^2/c, the
/// a in formulas. 0 is no rotation. At 1 the horizon would be gone.
class Spin {
public:
	/// \pre \p value is at least 0 and below 1.
	explicit Spin(double value);

	[[nodiscard]] double value() const { return value_; }

	friend bool operator==(Spin, Spin) = default;

private:
	double value_;
};

/// Which way something circles the hole.
enum class OrbitSense : std::uint8_t {
	Prograde,   ///< The way the hole rotates.
	Retrograde, ///< Against it.
};

/// The event horizon.
Radius horizon_radius(Spin spin);

/// Where light can circle the hole, on an unstable orbit. Nothing can circle it
/// closer in.
Radius light_orbit_radius(Spin spin, OrbitSense sense);

/**
 * \brief Light in the plane of the equator that is aimed closer than this to
 * the centre, from far away, is captured.
 *
 * Seen from the equator, these are the distances of the two sides of the shadow
 * from the centre.
 */
ImpactParameter critical_impact_parameter(Spin spin, OrbitSense sense);

/// The innermost stable circular orbit, where a thin disk ends.
Radius isco_radius(Spin spin, OrbitSense sense);

/// Angular velocity of a circular orbit, as seen from far away: negative if it
/// is retrograde.
/// \pre \p radius is outside the light orbit.
AngularVelocity orbital_angular_velocity(Spin spin, OrbitSense sense,
										 Radius radius);

/// Time a circular orbit takes, as seen from far away.
/// \pre \p radius is outside the light orbit.
CoordinateTime orbital_period(Spin spin, OrbitSense sense, Radius radius);

/**
 * \brief How fast a clock at rest at \p position runs against one far away.
 * \pre \p position is not inside the ergosphere, in which nothing stays at
 * rest: 2 GM/c^2 is far enough.
 */
ClockRate clock_rate_at_rest(Spin spin, const Position &position);

} // namespace universe_simulation::physics
