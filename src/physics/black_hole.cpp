#include "black_hole.hpp"

#include "core/error/verify.hpp"
#include "units.hpp"

#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace universe_simulation::physics {
namespace {
using mp_units::iau::solar_mass;
using mp_units::si::metre;
using mp_units::si::radian;

/// GM/c^2 of the Sun. Known far better than G and M are separately.
constexpr auto RADIUS_PER_MASS =
	1476.625 * (metre / gravitational_radius / solar_mass);
} // namespace

double clock_rate_at_rest(Radius radius) {
	UNIVERSE_SIMULATION_VERIFY(radius >= HORIZON_RADIUS,
							   "nothing rests inside the horizon");
	const double ratio =
		(HORIZON_RADIUS / radius).numerical_value_in(mp_units::one);
	return std::sqrt(1.0 - ratio);
}

ProperTime elapsed_at_rest(Radius clock, CoordinateTime elapsed_far_away) {
	return {clock_rate_at_rest(clock) *
				elapsed_far_away.numerical_value_in(gravitational_time),
			gravitational_time};
}

AngularVelocity orbital_angular_velocity(Radius radius) {
	UNIVERSE_SIMULATION_VERIFY(radius > PHOTON_SPHERE_RADIUS,
							   "no circular orbits this close in");
	const double r = in_gravitational_radii(radius);
	return 1.0 / (r * std::sqrt(r)) * (radian / gravitational_time);
}

CoordinateTime orbital_period(Radius radius) {
	return 2.0 * std::numbers::pi * radian / orbital_angular_velocity(radius);
}

AngularRadius shadow_angular_radius(Radius radius) {
	const double ratio =
		(CRITICAL_IMPACT_PARAMETER / radius).numerical_value_in(mp_units::one);
	// Rounding can push the sine past 1 at the photon sphere, where it peaks.
	const double angle =
		std::asin(std::min(1.0, ratio * clock_rate_at_rest(radius)));
	return (radius < PHOTON_SPHERE_RADIUS ? std::numbers::pi - angle : angle) *
		   radian;
}

PhysicalScale::PhysicalScale(Mass mass)
	: length_scale_(RADIUS_PER_MASS * mass) {
	UNIVERSE_SIMULATION_VERIFY(mass > 0.0 * solar_mass);
}

mp_units::quantity<radial_coordinate[metre]>
PhysicalScale::to_si(Radius radius) const {
	return radius * length_scale_;
}

mp_units::quantity<coordinate_time[mp_units::si::second]>
PhysicalScale::to_si(CoordinateTime time) const {
	return time * length_scale_;
}

mp_units::quantity<proper_time[mp_units::si::second]>
PhysicalScale::to_si(ProperTime time) const {
	return time * length_scale_;
}

Radius PhysicalScale::from_si(
	mp_units::quantity<radial_coordinate[metre]> radius) const {
	return radius / length_scale_;
}

} // namespace universe_simulation::physics
