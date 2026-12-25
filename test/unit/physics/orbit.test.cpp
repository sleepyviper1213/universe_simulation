#include "physics/orbit.hpp"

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
using physics::BodyFate;
using physics::BodyState;
using physics::gravitational_radius;
using physics::gravitational_time;

namespace {
double radial_motion(const BodyState &state) {
	return dot(state.position - physics::hole_centre, state.velocity)
		.numerical_value_in(square(gravitational_radius) / gravitational_time);
}

/// Follow \p state, at periapsis, to the next periapsis.
BodyState next_periapsis(BodyState state) {
	physics::ProperTime step = 1.0 * gravitational_time;
	bool inwards             = false;
	for (;;) {
		const auto taken = physics::advance_body(state, step, 1e-13);
		if (inwards && radial_motion(taken.state) >= 0.0) {
			// Passed it: halve the last step until it ends there.
			physics::ProperTime before = 0.0 * gravitational_time;
			physics::ProperTime after  = taken.elapsed;
			for (int i = 0; i < 60; ++i) {
				const physics::ProperTime middle = (before + after) / 2.0;
				const auto part = physics::advance_body(state, middle, 1e-12);
				(radial_motion(part.state) < 0.0 ? before : after) = middle;
			}
			return physics::advance_body(state, after, 1e-12).state;
		}
		state   = taken.state;
		step    = taken.next;
		inwards = radial_motion(state) < 0.0;
	}
}
} // namespace

TEST_CASE("A circular orbit closes after its period", "[orbit]") {
	const double r = GENERATE(8.0, 20.0, 1000.0);
	CAPTURE(r);
	const physics::Radius radius = r * gravitational_radius;
	const BodyState start        = physics::circular_orbit(radius);
	// The body's clock against the one far away, on a circular orbit.
	const physics::ProperTime period =
		std::sqrt(1.0 - 3.0 / r) *
		physics::orbital_period(radius).numerical_value_in(gravitational_time) *
		gravitational_time;
	const auto path = physics::follow_body(start, period, 1e-12);
	REQUIRE(path.fate == BodyFate::Falling);
	CHECK_THAT(norm(path.end.position - start.position)
					   .numerical_value_in(gravitational_radius) /
				   r,
			   WithinAbs(0.0, 1e-8));
}

TEST_CASE("A body on a circular orbit ages less than one at rest", "[orbit]") {
	const double r               = GENERATE(8.0, 20.0, 1000.0);
	const physics::Radius radius = r * gravitational_radius;
	const BodyState body         = physics::circular_orbit(radius);
	CHECK_THAT(physics::clock_rate(body).numerical_value_in(mp_units::one),
			   WithinRel(std::sqrt(1.0 - 3.0 / r), 1e-12));
	CHECK(physics::clock_rate(body) < physics::clock_rate_at_rest(radius));
	const auto path =
		physics::follow_body(body, 100.0 * gravitational_time, 1e-12);
	CHECK_THAT(path.elapsed_far_away.numerical_value_in(gravitational_time),
			   WithinRel(100.0 / std::sqrt(1.0 - 3.0 / r), 1e-10));
}

TEST_CASE("A fall from far away takes the textbook times", "[orbit]") {
	// Starting from rest at infinity; both clocks at 0 at the centre.
	const auto proper = [](double r) {
		return -4.0 / 3.0 * std::pow(r / 2.0, 1.5);
	};
	const auto far_away = [&](double r) {
		const double u = std::sqrt(r / 2.0);
		return proper(r) - 4.0 * u + 2.0 * std::log((u + 1.0) / (u - 1.0));
	};
	const double end = GENERATE(10.0, 2.5, 2.001);
	CAPTURE(end);
	const BodyState start{
		.position = physics::hole_centre +
					physics::Vec3(20.0, 0.0, 0.0) * gravitational_radius,
		.velocity = physics::Vec3(-std::sqrt(0.1), 0.0, 0.0) *
					(gravitational_radius / gravitational_time)};
	const auto path = physics::follow_body(
		start, (proper(end) - proper(20.0)) * gravitational_time, 1e-12);
	REQUIRE(path.fate == BodyFate::Falling);
	CHECK_THAT(
		physics::in_gravitational_radii(physics::radius_of(path.end.position)),
		WithinRel(end, 1e-9));
	CHECK_THAT(path.elapsed_far_away.numerical_value_in(gravitational_time),
			   WithinRel(far_away(end) - far_away(20.0), 1e-6));
}

TEST_CASE("The innermost stable orbit has the textbook energy", "[orbit]") {
	CHECK_THAT(
		physics::specific_energy(physics::circular_orbit(physics::ISCO_RADIUS)),
		WithinRel(std::sqrt(8.0 / 9.0), 1e-14));
}

TEST_CASE("An orbit keeps its energy and its turning points", "[orbit]") {
	const BodyState start = physics::bound_orbit(10.0 * gravitational_radius,
												 50.0 * gravitational_radius);
	const auto path =
		physics::follow_body(start, 20'000.0 * gravitational_time, 1e-12);
	REQUIRE(path.fate == BodyFate::Falling);
	CHECK_THAT(physics::specific_energy(path.end),
			   WithinRel(physics::specific_energy(start), 1e-10));
	const double r =
		physics::in_gravitational_radii(physics::radius_of(path.end.position));
	CHECK(r > 10.0 - 1e-6);
	CHECK(r < 50.0 + 1e-6);
}

TEST_CASE("Orbits precess as Einstein found for Mercury", "[orbit]") {
	const double periapsis = GENERATE(1e3, 1e4);
	CAPTURE(periapsis);
	const double apoapsis = 1.5 * periapsis;
	const BodyState end   = next_periapsis(physics::bound_orbit(
		periapsis * gravitational_radius, apoapsis * gravitational_radius));
	const physics::Vec3 x = (end.position - physics::hole_centre)
								.numerical_value_in(gravitational_radius);
	// 6 pi GM / (c^2 p), to first order in 1/p.
	const double p = 2.0 * periapsis * apoapsis / (periapsis + apoapsis);
	CHECK_THAT(std::atan2(-x.z(), x.x()),
			   WithinRel(6.0 * std::numbers::pi / p, 20.0 / p));
}

TEST_CASE("A bound orbit exists down to a limit", "[orbit]") {
	const auto exists = [](double periapsis, double apoapsis) {
		return physics::bound_orbit_exists(periapsis * gravitational_radius,
										   apoapsis * gravitational_radius);
	};
	// 2/5 + 1/10 = 1/2
	CHECK(exists(5.0, 10.01));
	CHECK_FALSE(exists(5.0, 9.99));
	// Close to circular, the limit is the ISCO.
	CHECK(exists(6.001, 6.002));
	CHECK_FALSE(exists(5.998, 5.999));
	CHECK_FALSE(exists(50.0, 10.0));
	CHECK_FALSE(exists(1.0, 10.0));
	CHECK_FALSE(exists(std::nan(""), 10.0));

	// On the near side of the limit, the body really does turn round.
	const BodyState start = physics::bound_orbit(5.0 * gravitational_radius,
												 10.01 * gravitational_radius);
	CHECK(physics::follow_body(start, 500.0 * gravitational_time).fate ==
		  BodyFate::Falling);
}

TEST_CASE("A body pushed off an unstable orbit falls in", "[orbit]") {
	BodyState state = physics::circular_orbit(5.0 * gravitational_radius);
	state.velocity  = state.velocity * 0.99;
	const auto path = physics::follow_body(state, 1e4 * gravitational_time);
	CHECK(path.fate == BodyFate::Captured);
	// Seen from far away, it never gets there.
	CHECK(std::isinf(
		path.elapsed_far_away.numerical_value_in(gravitational_time)));
}
