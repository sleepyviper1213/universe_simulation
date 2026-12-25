#include "physics/photon.hpp"

#include "physics/black_hole.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mp-units/systems/si.h>

#include <cmath>
#include <concepts>
#include <numbers>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace physics = universe_simulation::physics;
using mp_units::si::radian;
using physics::gravitational_radius;
using physics::Length;
using physics::PhotonFate;
using physics::Vec3;

// A place is not a displacement, nor a velocity a direction.
template <typename T>
concept Addable = requires(T a, T b) { a + b; };
static_assert(!Addable<physics::Position>);
static_assert(!std::convertible_to<physics::PathVelocity, physics::Direction>);
static_assert(!std::convertible_to<physics::Direction, physics::PathVelocity>);

namespace {
/// A photon looked at from \p radius, \p angle away from the hole's centre.
physics::PhotonState look(physics::Radius radius, physics::Angle angle) {
	const double a = angle.numerical_value_in(radian);
	return physics::launch_photon(
		physics::position_at(radius, physics::make_direction(1.0, 0.0, 0.0)),
		physics::make_direction(-std::cos(a), std::sin(a), 0.0));
}
} // namespace

TEST_CASE("Light aimed inside the shadow is captured, outside it escapes",
		  "[photon]") {
	const double r = GENERATE(2.5, 4.0, 10.0, 100.0);
	CAPTURE(r);
	const physics::Radius radius = r * gravitational_radius;
	const physics::Angle edge    = physics::shadow_angular_radius(radius);
	CHECK(physics::trace_photon(look(radius, edge - 1e-4 * radian),
								200.0 * gravitational_radius)
			  .fate == PhotonFate::Captured);
	CHECK(physics::trace_photon(look(radius, edge + 1e-4 * radian),
								200.0 * gravitational_radius)
			  .fate == PhotonFate::Escaped);
}

TEST_CASE("Weak deflection matches the post-Newtonian series", "[photon]") {
	// 4/b + (15 pi/4)/b^2 + O(b^-3), the leading term being Einstein's.
	const double impact = GENERATE(100.0, 1000.0);
	CAPTURE(impact);
	const double far = 1e4 * impact;
	const auto path  = physics::trace_photon(
		{.position = physics::hole_centre +
					 Vec3(-far, impact, 0.0) * gravitational_radius,
		 .velocity = Vec3(1.0, 0.0, 0.0) * mp_units::one},
		far * gravitational_radius);
	REQUIRE(path.fate == PhotonFate::Escaped);

	const Vec3 out = path.end.velocity.numerical_value_in(mp_units::one);
	const double deflection = std::atan2(-out.y(), out.x());
	const double series =
		4.0 / impact + 15.0 * std::numbers::pi / 4.0 / (impact * impact);
	CHECK_THAT(deflection, WithinRel(series, 200.0 / (impact * impact)));
}

TEST_CASE("The photon sphere is a circular orbit", "[photon]") {
	const physics::PhotonState start =
		look(physics::PHOTON_SPHERE_RADIUS, std::numbers::pi / 2.0 * radian);
	physics::PhotonState state = start;
	// The orbit is unstable: an error grows e^(2 pi)-fold per turn, so the
	// tolerance is loose for a method that is accurate to about 1e-10 here.
	constexpr int STEPS = 1000;
	const Length step = 2.0 * std::numbers::pi * physics::PHOTON_SPHERE_RADIUS /
						(norm(state.velocity) * STEPS);
	for (int i = 0; i < STEPS; ++i)
		state = physics::advance_photon(state, step);
	CHECK_THAT(norm(state.position - start.position)
				   .numerical_value_in(gravitational_radius),
			   WithinAbs(0.0, 1e-6));
}

TEST_CASE("Light keeps its energy along the way", "[photon]") {
	const double r     = GENERATE(2.5, 6.0, 40.0);
	const double angle = GENERATE(0.0, 0.4, 1.5, 3.0);
	CAPTURE(r, angle);
	const auto start = look(r * gravitational_radius, angle * radian);
	CHECK_THAT(physics::energy_squared(start), WithinAbs(1.0, 1e-12));
}

TEST_CASE("The energy drift shrinks with the step", "[photon]") {
	const physics::Radius observer = 40.0 * gravitational_radius;
	const double coarse =
		physics::grazing_energy_drift(observer, {.near_hole = 0.08});
	const double fine =
		physics::grazing_energy_drift(observer, {.near_hole = 0.02});
	CHECK(coarse < 1e-3);
	CHECK(fine < coarse / 100.0);
}

TEST_CASE("A step grows with the radius, within its limits", "[photon]") {
	const physics::RelativeStep step{
		.near_hole = 0.08, .growth = 0.01, .far_away = 0.25};
	CHECK_THAT(step.at(3.0 * gravitational_radius), WithinAbs(0.08, 1e-12));
	CHECK_THAT(step.at(20.0 * gravitational_radius), WithinAbs(0.2, 1e-12));
	CHECK_THAT(step.at(90.0 * gravitational_radius), WithinAbs(0.25, 1e-12));
	CHECK(physics::grazing_energy_drift(40.0 * gravitational_radius, step) <
		  1e-3);
}
