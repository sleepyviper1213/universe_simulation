#include "physics/rotating_black_hole.hpp"

#include "physics/black_hole.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mp-units/systems/si.h>

#include <cmath>
#include <numbers>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace physics = universe_simulation::physics;
using physics::geometric_length;
using physics::in_gravitational_radii;
using physics::OrbitSense;
using physics::Spin;

namespace {
double angular_velocity(Spin spin, OrbitSense sense, double radius) {
	return physics::orbital_angular_velocity(
			   spin, sense, radius * geometric_length)
		.numerical_value_in(mp_units::si::radian / physics::geometric_time);
}

/// The Kerr metric at the equator, as the squared length of a step dt = 1,
/// dphi = \p turn. It is 0 for light and negative for a body.
double interval(double spin, double radius, double turn) {
	return -(1.0 - 2.0 / radius) - 4.0 * spin / radius * turn +
		   (radius * radius + spin * spin + 2.0 * spin * spin / radius) * turn *
			   turn;
}

/// Energy of a unit of mass on a circular orbit, from the metric alone.
double orbital_energy(Spin spin, OrbitSense sense, double radius) {
	const double a    = spin.value();
	const double turn = angular_velocity(spin, sense, radius);
	return (1.0 - 2.0 / radius + 2.0 * a / radius * turn) /
		   std::sqrt(-interval(a, radius, turn));
}
} // namespace

TEST_CASE("Without spin the hole is a Schwarzschild one",
		  "[rotating_black_hole]") {
	const Spin none{0.0};
	const OrbitSense sense =
		GENERATE(OrbitSense::Prograde, OrbitSense::Retrograde);
	CHECK(physics::horizon_radius(none) == physics::HORIZON_RADIUS);
	CHECK_THAT(in_gravitational_radii(physics::light_orbit_radius(none, sense)),
			   WithinRel(in_gravitational_radii(physics::PHOTON_SPHERE_RADIUS),
						 1e-12));
	CHECK_THAT(
		in_gravitational_radii(physics::critical_impact_parameter(none, sense)),
		WithinRel(in_gravitational_radii(physics::CRITICAL_IMPACT_PARAMETER),
				  1e-12));
	CHECK_THAT(in_gravitational_radii(physics::isco_radius(none, sense)),
			   WithinRel(in_gravitational_radii(physics::ISCO_RADIUS), 1e-12));
	CHECK_THAT(
		std::abs(angular_velocity(none, sense, 10.0)),
		WithinRel(physics::orbital_angular_velocity(10.0 * geometric_length)
					  .numerical_value_in(mp_units::si::radian /
										  physics::geometric_time),
				  1e-12));
}

TEST_CASE("Spin moves the horizon and the orbits as published",
		  "[rotating_black_hole]") {
	const Spin fast{0.9};
	CHECK_THAT(in_gravitational_radii(physics::horizon_radius(fast)),
			   WithinAbs(1.4359, 1e-4));
	CHECK_THAT(in_gravitational_radii(
				   physics::isco_radius(fast, OrbitSense::Prograde)),
			   WithinAbs(2.3209, 1e-4));
	CHECK_THAT(in_gravitational_radii(
				   physics::isco_radius(fast, OrbitSense::Retrograde)),
			   WithinAbs(8.7174, 1e-4));
	CHECK_THAT(in_gravitational_radii(
				   physics::light_orbit_radius(fast, OrbitSense::Prograde)),
			   WithinAbs(1.5578, 1e-4));
	CHECK_THAT(in_gravitational_radii(
				   physics::light_orbit_radius(fast, OrbitSense::Retrograde)),
			   WithinAbs(3.9103, 1e-4));
	// About the fastest that a hole fed by a disk gets.
	CHECK_THAT(in_gravitational_radii(
				   physics::isco_radius(Spin{0.998}, OrbitSense::Prograde)),
			   WithinAbs(1.2370, 1e-4));
}

TEST_CASE("Spin has a limit in which orbits take round numbers",
		  "[rotating_black_hole]") {
	const Spin limit{std::nextafter(1.0, 0.0)};
	CHECK_THAT(in_gravitational_radii(
				   physics::light_orbit_radius(limit, OrbitSense::Retrograde)),
			   WithinRel(4.0, 1e-6));
	CHECK_THAT(in_gravitational_radii(physics::critical_impact_parameter(
				   limit, OrbitSense::Prograde)),
			   WithinRel(2.0, 1e-6));
	CHECK_THAT(in_gravitational_radii(physics::critical_impact_parameter(
				   limit, OrbitSense::Retrograde)),
			   WithinRel(7.0, 1e-6));
	CHECK_THAT(in_gravitational_radii(
				   physics::isco_radius(limit, OrbitSense::Retrograde)),
			   WithinRel(9.0, 1e-6));
}

TEST_CASE("Light circles the hole at the speed of light",
		  "[rotating_black_hole]") {
	const Spin spin{GENERATE(0.0, 0.3, 0.7, 0.9, 0.998)};
	const OrbitSense sense =
		GENERATE(OrbitSense::Prograde, OrbitSense::Retrograde);
	const double radius =
		in_gravitational_radii(physics::light_orbit_radius(spin, sense));
	const double b =
		in_gravitational_radii(physics::critical_impact_parameter(spin, sense));
	const double turn = (sense == OrbitSense::Prograde ? 1.0 : -1.0) / b;
	CHECK_THAT(interval(spin.value(), radius, turn), WithinAbs(0.0, 1e-12));
}

TEST_CASE("A circular orbit has the least energy at the innermost stable one",
		  "[rotating_black_hole]") {
	const Spin spin{GENERATE(0.0, 0.3, 0.7, 0.9, 0.998)};
	const OrbitSense sense =
		GENERATE(OrbitSense::Prograde, OrbitSense::Retrograde);
	const double isco =
		in_gravitational_radii(physics::isco_radius(spin, sense));
	const double least = orbital_energy(spin, sense, isco);
	CHECK(orbital_energy(spin, sense, 0.99 * isco) > least);
	CHECK(orbital_energy(spin, sense, 1.01 * isco) > least);
}

TEST_CASE("Orbits with and against the spin take different times",
		  "[rotating_black_hole]") {
	const auto period = [](OrbitSense sense) {
		return physics::orbital_period(
				   Spin{0.9}, sense, 10.0 * geometric_length)
			.numerical_value_in(physics::geometric_time);
	};
	// By 4 pi a at any radius: the hole drags them along.
	CHECK_THAT(period(OrbitSense::Prograde) - period(OrbitSense::Retrograde),
			   WithinRel(4.0 * std::numbers::pi * 0.9, 1e-12));
}

TEST_CASE("A clock at rest notices the spin only off the equator",
		  "[rotating_black_hole]") {
	const auto rate = [](double spin, double x, double y) {
		return physics::clock_rate_at_rest(
				   Spin{spin},
				   physics::position_at(5.0 * geometric_length,
										physics::make_direction(x, y, 0.0)))
			.numerical_value_in(mp_units::one);
	};
	const double still = physics::clock_rate_at_rest(5.0 * geometric_length)
							 .numerical_value_in(mp_units::one);
	CHECK_THAT(rate(0.0, 0.6, 0.8), WithinRel(still, 1e-12));
	CHECK_THAT(rate(0.9, 1.0, 0.0), WithinRel(still, 1e-12));
	// On the axis, 1 - 2 r / (r^2 + a^2).
	CHECK_THAT(rate(0.9, 0.0, 1.0),
			   WithinRel(std::sqrt(1.0 - 10.0 / 25.81), 1e-12));
}
