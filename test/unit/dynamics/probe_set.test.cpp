#include "dynamics/probe_set.hpp"

#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_orbit.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace physics = universe_simulation::physics;
using physics::geometric_length;
using physics::geometric_time;
using universe_simulation::dynamics::can_start;
using universe_simulation::dynamics::ProbeId;
using universe_simulation::dynamics::ProbeSet;

namespace {
const physics::Spin NONE{0.0};

/// The way the hole rotates.
physics::LocalBodyState circular_orbit(physics::Radius radius,
									   physics::Spin spin = NONE) {
	return physics::circular_orbit(spin, physics::OrbitSense::Prograde, radius);
}

constexpr ProbeId FIRST{0};
constexpr ProbeId SECOND{1};

physics::LocalVelocity velocity(double x, double y, double z) {
	return physics::Vec3(x, y, z) * (geometric_length / geometric_time);
}

double distance(const physics::Position &a, const physics::Position &b) {
	return norm(a - b).numerical_value_in(geometric_length);
}
} // namespace

TEST_CASE("Probes are back after the period seen from far away", "[probe]") {
	const double r   = GENERATE(8.0, 20.0, 1000.0);
	const int frames = GENERATE(1, 1000);
	const physics::Spin spin{GENERATE(0.0, 0.998)};
	const auto start    = circular_orbit(r * geometric_length, spin);
	const double period = physics::orbital_period(spin,
												  physics::OrbitSense::Prograde,
												  r * geometric_length)
							  .numerical_value_in(geometric_time);
	const double rate =
		physics::clock_rate(spin, start).numerical_value_in(mp_units::one);
	CAPTURE(r, frames, spin.value());
	ProbeSet probes(spin);
	probes.add(FIRST, start);
	for (int i = 1; i <= frames; ++i)
		probes.advance_to(period * i / frames * geometric_time);

	const auto &probe = probes.now().probes.at(0);
	CHECK_THAT(distance(probe.state.position, start.position) / r,
			   WithinAbs(0.0, 1e-6));
	CHECK_THAT(probe.time.numerical_value_in(geometric_time),
			   WithinRel(period, 1e-9));
	CHECK_THAT(probe.clock.numerical_value_in(geometric_time),
			   WithinRel(period * rate, 1e-8));
}

TEST_CASE("A probe that falls in stops just outside the horizon", "[probe]") {
	ProbeSet probes(NONE);
	probes.add(FIRST,
			   {.position = physics::hole_centre +
							physics::Vec3(20.0, 0.0, 0.0) * geometric_length,
				.velocity = velocity(-1.0 / 3.0, 0.0, 0.0)});
	// From the textbook: about 58 from 20 GM/c^2 to 2.5, then a creep.
	probes.advance_to(50.0 * geometric_time);
	CHECK_FALSE(probes.now().probes.at(0).captured);
	probes.advance_to(1e4 * geometric_time);
	const auto probe = probes.now().probes.at(0);
	CHECK(probe.captured);
	CHECK(radius_of(probe.state.position) > physics::horizon_radius(NONE));
	CHECK(probe.time < 200.0 * geometric_time);

	// Nothing gets it out again.
	probes.set_velocity(FIRST, velocity(5.0, 0.0, 0.0));
	probes.advance_to(2e4 * geometric_time);
	CHECK(probes.now().probes.at(0).state.position == probe.state.position);
}

TEST_CASE("Probes do not feel each other", "[probe]") {
	const auto start = circular_orbit(10.0 * geometric_length);
	ProbeSet alone(NONE);
	alone.add(FIRST, start);
	alone.advance_to(300.0 * geometric_time);
	ProbeSet together(NONE);
	together.add(FIRST, start);
	together.add(SECOND, circular_orbit(10.001 * geometric_length));
	together.advance_to(300.0 * geometric_time);
	CHECK(alone.now().probes.at(0).state.position ==
		  together.now().probes.at(0).state.position);
}

TEST_CASE("Another velocity changes only that probe", "[probe]") {
	const auto start = circular_orbit(10.0 * geometric_length);
	ProbeSet probes(NONE);
	probes.add(FIRST, start);
	probes.add(SECOND, start);
	probes.advance_to(5.0 * geometric_time);
	probes.set_velocity(SECOND, velocity(2.0, 0.0, 0.0));
	CHECK(probes.now().probes.at(0).state.position ==
		  probes.now().probes.at(1).state.position);
	probes.advance_to(300.0 * geometric_time);
	const auto &now = probes.now().probes;
	CHECK_THAT(
		physics::in_gravitational_radii(radius_of(now.at(0).state.position)),
		WithinRel(10.0, 1e-6));
	CHECK(radius_of(now.at(1).state.position) > 100.0 * geometric_length);

	probes.remove(FIRST);
	REQUIRE(now.size() == 1);
	CHECK(now.at(0).id == SECOND);
}

TEST_CASE("A probe added later starts at that time", "[probe]") {
	ProbeSet probes(NONE);
	probes.advance_to(100.0 * geometric_time);
	probes.add(FIRST, circular_orbit(10.0 * geometric_length));
	probes.advance_to(110.0 * geometric_time);
	CHECK_THAT(
		probes.now().probes.at(0).clock.numerical_value_in(geometric_time),
		WithinRel(10.0 * std::sqrt(0.7), 1e-8));
}

TEST_CASE("Probes can only start outside and at a finite speed", "[probe]") {
	auto state = circular_orbit(10.0 * geometric_length);
	CHECK(can_start(NONE, state));
	state.velocity = velocity(1e4, 0.0, 0.0);
	CHECK_FALSE(can_start(NONE, state));
	state.velocity =
		velocity(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0);
	CHECK_FALSE(can_start(NONE, state));
	CHECK_FALSE(
		can_start(NONE,
				  {.position = physics::hole_centre +
							   physics::Vec3(2.0, 0.0, 0.0) * geometric_length,
				   .velocity = velocity(0.0, 0.0, 0.0)}));
}

TEST_CASE("A boost changes the speed but not the direction", "[probe]") {
	const auto start = circular_orbit(10.0 * geometric_length);
	ProbeSet probes(NONE);
	probes.add(FIRST, start);
	probes.boost(FIRST, 1.1);
	const auto &probe = probes.now().probes.at(0);
	CHECK(norm(probe.state.velocity - start.velocity * 1.1) <
		  1e-12 * (geometric_length / geometric_time));
	probes.boost(FIRST, 1e6);  // too fast
	CHECK(norm(probe.state.velocity - start.velocity * 1.1) <
		  1e-12 * (geometric_length / geometric_time));
	probes.boost(SECOND, 1.1); // no such probe
	CHECK(probes.now().probes.size() == 1);
}

TEST_CASE("A fast hole keeps probes that another one captures", "[probe]") {
	const physics::Spin fast{0.998};
	ProbeSet probes(fast);
	// Within the horizon of a hole without spin.
	probes.add(FIRST, circular_orbit(1.4 * geometric_length, fast));
	probes.add(SECOND, circular_orbit(10.0 * geometric_length, fast));
	probes.advance_to(200.0 * geometric_time);
	CHECK_THAT(physics::in_gravitational_radii(
				   radius_of(probes.now().probes.at(0).state.position)),
			   WithinRel(1.4, 1e-6));

	probes.set_spin(NONE);
	CHECK(probes.now().spin == NONE);
	CHECK(probes.now().probes.at(0).captured);
	CHECK_FALSE(probes.now().probes.at(1).captured);
	probes.advance_to(300.0 * geometric_time);
	probes.set_spin(fast); // Does not give it back.
	probes.advance_to(400.0 * geometric_time);
	CHECK(probes.now().probes.at(0).captured);
	CHECK(probes.now().probes.at(1).time > 399.0 * geometric_time);
}

TEST_CASE("Probes creep towards the horizon of any hole", "[probe]") {
	const physics::Spin spin{GENERATE(0.0, 0.5, 0.998)};
	ProbeSet probes(spin);
	auto start     = circular_orbit(6.0 * geometric_length, spin);
	start.velocity = velocity(0.0, 0.0, 0.0);
	probes.add(FIRST, start);
	for (int i = 1; i <= 1000; ++i)
		probes.advance_to(0.25 * i * geometric_time);
	const auto &probe = probes.now().probes.at(0);
	CHECK(probe.captured);
	CHECK(radius_of(probe.state.position) > physics::horizon_radius(spin));
}
