#include "scene/scene.hpp"

#include "physics/black_hole.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/units.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mp-units/systems/si.h>

using Catch::Matchers::WithinRel;
using mp_units::si::second;
using universe_simulation::physics::geometric_time;
using universe_simulation::scene::Scene;

TEST_CASE("The camera's clock falls behind the one far away", "[scene]") {
	Scene scene;
	scene.advance(2.0 * second);
	const double far  = scene.time.numerical_value_in(geometric_time);
	const double near = scene.camera_time.numerical_value_in(geometric_time);
	CHECK_THAT(far, WithinRel(30.0, 1e-12));
	CHECK_THAT(near / far,
			   WithinRel(universe_simulation::physics::clock_rate_at_rest(
							 scene.camera.distance())
							 .numerical_value_in(mp_units::one),
						 1e-12));

	// Closer to the hole it runs slower still, and keeps what it has counted.
	scene.camera.zoom(0.2);
	scene.advance(2.0 * second);
	const double later =
		scene.camera_time.numerical_value_in(geometric_time) - near;
	CHECK(later > 0.0);
	CHECK(later < near);
}

TEST_CASE("Both clocks stand still while paused", "[scene]") {
	Scene scene;
	scene.settings.paused = true;
	scene.advance(1.0 * second);
	CHECK(scene.time == 0.0 * geometric_time);
	CHECK(scene.camera_time == 0.0 * geometric_time);
}

TEST_CASE("The disk reaches closer to a hole that rotates", "[scene]") {
	Scene scene;
	CHECK(scene.settings.disk_inner_radius() ==
		  universe_simulation::physics::ISCO_RADIUS);
	scene.settings.spin = universe_simulation::physics::Spin{0.9};
	CHECK_THAT(universe_simulation::physics::in_gravitational_radii(
				   scene.settings.disk_inner_radius()),
			   WithinRel(2.3209, 1e-4));
}
