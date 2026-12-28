#include "rotating_black_hole.hpp"

#include "core/error/verify.hpp"
#include "units.hpp"

#include <mp-units/systems/si.h>

#include <cmath>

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
	return radius * std::sqrt(radius) + spin;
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
	const double z2   = std::sqrt(3.0 * a * a + z1 * z1);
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

} // namespace universe_simulation::physics
