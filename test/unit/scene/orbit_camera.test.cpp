#include "scene/orbit_camera.hpp"

#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mp-units/framework.h>
#include <mp-units/systems/si.h>

#include <cmath>
#include <concepts>
#include <numbers>

using Catch::Matchers::WithinAbs;
using mp_units::one;
using mp_units::si::radian;
using universe_simulation::physics::Direction;
using universe_simulation::physics::gravitational_radius;
using universe_simulation::physics::hole_centre;
using universe_simulation::physics::make_direction;
using universe_simulation::physics::Vec3;
using universe_simulation::scene::OrbitCamera;
using universe_simulation::scene::Pitch;
using universe_simulation::scene::Yaw;

// Swapping the arguments of orbit() does not compile.
static_assert(!std::convertible_to<Yaw, Pitch>);
static_assert(!std::convertible_to<Pitch, Yaw>);

namespace {
constexpr double START_PITCH = 0.14;

void check_same(const Direction &actual, const Direction &expected) {
	CHECK_THAT(norm(actual - expected).numerical_value_in(one),
			   WithinAbs(0.0, 1e-12));
}

Vec3 value(const Direction &direction) {
	return direction.numerical_value_in(one);
}
} // namespace

TEST_CASE("Yaw and pitch are the camera's longitude and latitude", "[camera]") {
	OrbitCamera camera;
	camera.orbit(0.7 * radian, 0.4 * radian);
	const double pitch = START_PITCH + 0.4;
	const auto frame   = camera.frame();
	check_same(normalize(frame.position - hole_centre),
			   make_direction(std::cos(pitch) * std::sin(0.7),
							  std::sin(pitch),
							  std::cos(pitch) * std::cos(0.7)));
	check_same(frame.right, make_direction(std::cos(0.7), 0.0, -std::sin(0.7)));
}

TEST_CASE("The camera frame stays orthonormal and level", "[camera]") {
	OrbitCamera camera;
	for (int i = 0; i < 10000; ++i)
		camera.orbit(0.013 * radian, 0.031 * radian);
	const auto [position, right, up, forward] = camera.frame();
	CHECK_THAT(norm(right).numerical_value_in(one), WithinAbs(1.0, 1e-12));
	CHECK_THAT(norm(up).numerical_value_in(one), WithinAbs(1.0, 1e-12));
	check_same(Direction(cross(right, up)), -forward);
	CHECK_THAT(value(right).y(), WithinAbs(0.0, 1e-10));
	// It looks at the centre.
	CHECK_THAT(norm(cross(position - hole_centre, forward))
				   .numerical_value_in(gravitational_radius),
			   WithinAbs(0.0, 1e-10));
}

TEST_CASE("The camera passes over the pole without a jump", "[camera]") {
	OrbitCamera camera;
	camera.orbit(0.0 * radian,
				 (std::numbers::pi / 2.0 - START_PITCH - 1e-6) * radian);
	const auto before = camera.frame();
	camera.orbit(0.0 * radian, 2e-6 * radian);
	const auto after = camera.frame();
	CHECK(value(before.up).y() > 0.0);
	CHECK(value(after.up).y() < 0.0);
	CHECK(norm(after.up - before.up).numerical_value_in(one) < 1e-5);
	check_same(after.right, before.right);
}

TEST_CASE("Yaw moves the camera to its own right, even upside down",
		  "[camera]") {
	const double climb = GENERATE(0.0, 2.5);
	OrbitCamera camera;
	camera.orbit(0.3 * radian, climb * radian);
	const auto before = camera.frame();
	camera.orbit(0.01 * radian, 0.0 * radian);
	const auto moved = camera.frame().position - before.position;
	CHECK(dot(moved, before.right).numerical_value_in(gravitational_radius) >
		  0.0);
}

TEST_CASE("Zooming stops at the distance limits", "[camera]") {
	OrbitCamera camera;
	camera.zoom(1e-9);
	CHECK(camera.distance() == OrbitCamera::MIN_DISTANCE);
	camera.zoom(1e9);
	CHECK(camera.distance() == OrbitCamera::MAX_DISTANCE);
}
