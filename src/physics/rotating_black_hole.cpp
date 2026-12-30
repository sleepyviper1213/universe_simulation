#include "rotating_black_hole.hpp"

#include "core/error/verify.hpp"
#include "units.hpp"
#include "vec3.hpp"

#include <Eigen/Core>
#include <mp-units/math.h>
#include <mp-units/systems/si.h>

#include <cmath>
#include <numbers>

namespace universe_simulation::physics {
namespace {
/// The spin as the orbit sees it: negative if it goes against it. Formulas for
/// prograde orbits then hold for both.
double signed_spin(Spin spin, OrbitSense sense) {
	return sense == OrbitSense::Prograde ? spin.value() : -spin.value();
}

/// Time in which a circular orbit turns by a radian. Kepler's third law, and
/// how much the rotating hole drags the orbit along.
double time_per_radian(double radius, double spin) {
	return std::pow(radius, 1.5) + spin;
}
} // namespace

// The formulas are those of Bardeen, Press and Teukolsky, Astrophysical Journal
// 178, 347 (1972), section II.

Spin::Spin(double value) : value_(value) {
	UNIVERSE_SIMULATION_VERIFY(value >= 0.0 && value < 1.0);
}

Radius horizon_radius(Spin spin) {
	const double a = spin.value();
	return (1.0 + std::sqrt((1.0 - a) * (1.0 + a))) * geometric_length;
}

Radius light_orbit_radius(Spin spin, OrbitSense sense) {
	const double a = signed_spin(spin, sense);
	return 2.0 * (1.0 + std::cos(2.0 / 3.0 * std::acos(-a))) * geometric_length;
}

ImpactParameter critical_impact_parameter(Spin spin, OrbitSense sense) {
	// Light that circles the hole has the angular momentum b and the energy 1,
	// and turns by a radian in the time b.
	const double r = in_gravitational_radii(light_orbit_radius(spin, sense));
	return time_per_radian(r, signed_spin(spin, sense)) * geometric_length;
}

Radius isco_radius(Spin spin, OrbitSense sense) {
	const double a    = signed_spin(spin, sense);
	const double z1   = 1.0 + std::cbrt((1.0 - a) * (1.0 + a)) *
								  (std::cbrt(1.0 + a) + std::cbrt(1.0 - a));
	const double z2   = std::hypot(std::numbers::sqrt3 * a, z1);
	const double root = std::sqrt((3.0 - z1) * (3.0 + z1 + 2.0 * z2));
	return (3.0 + z2 - std::copysign(root, a)) * geometric_length;
}

AngularVelocity orbital_angular_velocity(Spin spin, OrbitSense sense,
										 Radius radius) {
	UNIVERSE_SIMULATION_VERIFY(radius > light_orbit_radius(spin, sense),
							   "no circular orbits this close in");
	const double time      = time_per_radian(in_gravitational_radii(radius),
											 signed_spin(spin, sense));
	const double direction = sense == OrbitSense::Prograde ? 1.0 : -1.0;
	return direction / time * (mp_units::si::radian / geometric_time);
}

CoordinateTime orbital_period(Spin spin, OrbitSense sense, Radius radius) {
	return 2.0 * std::numbers::pi * mp_units::si::radian /
		   mp_units::abs(orbital_angular_velocity(spin, sense, radius));
}

ClockRate clock_rate_at_rest(Spin spin, const Position &position) {
	const Eigen::Vector3d place = to_eigen(position);
	const double r              = place.norm();
	const double height         = spin.value() * place.y() / r;
	const double squared =
		1.0 - 2.0 * r / Eigen::Vector2d(r, height).squaredNorm();
	UNIVERSE_SIMULATION_VERIFY(squared >= 0.0,
							   "nothing rests inside the ergosphere");
	return std::sqrt(squared);
}

} // namespace universe_simulation::physics
