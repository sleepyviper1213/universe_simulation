#include "scene/sight.hpp"

#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_photon.hpp"
#include "physics/units.hpp"
#include "scene/orbit_camera.hpp"
#include "scene/scene.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <mp-units/systems/si.h>

#include <cmath>

namespace physics = universe_simulation::physics;
using mp_units::si::radian;
using physics::geometric_length;
using universe_simulation::scene::Scene;
using universe_simulation::scene::Sight;
using universe_simulation::scene::sight_at;

TEST_CASE("The camera sees the hole, the disk and the sky", "[sight]") {
	Scene scene;
	scene.settings.spin = physics::Spin{GENERATE(0.0, 0.9)};
	CAPTURE(scene.settings.spin.value());
	CHECK(sight_at(scene, {.right = 0.0, .up = 0.0}).kind ==
		  Sight::Kind::Shadow);
	CHECK(sight_at(scene, {.right = 1.5, .up = 0.9}).kind == Sight::Kind::Sky);

	// In front of the hole, and the part behind it that is seen over its top.
	const double up = GENERATE(-0.15, 0.4);
	CAPTURE(up);
	const Sight disk = sight_at(scene, {.right = 0.0, .up = up});
	REQUIRE(disk.kind == Sight::Kind::Disk);
	CHECK(disk.disk_radius >= scene.settings.disk_inner_radius());
	CHECK(disk.disk_radius <= scene.settings.disk_outer_radius);
}

TEST_CASE("The disk is seen on the side it is on", "[sight]") {
	// Nearly from above, light far out hardly bends.
	Scene scene;
	scene.camera.orbit(0.0 * radian, 1.4 * radian);
	const double side        = GENERATE(-1.0, 1.0);
	const double half_height = std::tan(
		(scene.settings.field_of_view / 2.0).numerical_value_in(radian));
	const double right = side * 15.0 / 40.0 / half_height;
	const Sight sight  = sight_at(scene, {.right = right, .up = 0.0});
	REQUIRE(sight.kind == Sight::Kind::Disk);
	CHECK(sight.disk_radius > 12.0 * geometric_length);
	CHECK(sight.disk_radius < 18.0 * geometric_length);
}

TEST_CASE("The shadow is as wide as the figures say", "[sight]") {
	Scene scene;
	// With more spin the disk reaches in over the edge.
	scene.settings.spin = physics::Spin{GENERATE(0.0, 0.5)};
	// Over the pole, where the disk is out of the way and the shadow round.
	scene.camera.orbit(0.0 * radian, (1.5707 - 0.14) * radian);
	const auto camera        = scene.camera.frame();
	const double half_width  = physics::shadow_width(scene.settings.spin,
													 camera.position,
													 camera.right)
								   .numerical_value_in(radian) /
							   2.0;
	const double half_height = std::tan(
		(scene.settings.field_of_view / 2.0).numerical_value_in(radian));
	const double edge = std::tan(half_width) / half_height;
	CHECK(sight_at(scene, {.right = 0.98 * edge, .up = 0.0}).kind ==
		  Sight::Kind::Shadow);
	CHECK(sight_at(scene, {.right = 1.02 * edge, .up = 0.0}).kind !=
		  Sight::Kind::Shadow);
}
