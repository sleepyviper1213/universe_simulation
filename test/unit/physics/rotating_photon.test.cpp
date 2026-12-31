#include "physics/rotating_photon.hpp"

#include "physics/black_hole.hpp"
#include "physics/photon.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mp-units/systems/si.h>

#include <cmath>
#include <numbers>
#include <numeric>

using Catch::Matchers::WithinAbs;
namespace physics = universe_simulation::physics;
using physics::geometric_length;
using physics::in_gravitational_radii;
using physics::OrbitSense;
using physics::PhotonFate;
using physics::Spin;
using physics::Vec3;
using std::numbers::pi;

namespace {
constexpr physics::Radius FAR = 1e4 * geometric_length;
/// Outside every orbit of light: what moves outwards here escapes. Enough where
/// only the fate counts.
constexpr physics::Radius CLEAR = 10.0 * geometric_length;

/// Look from \p radius on the x axis, \p angle away from the centre towards
/// +z, in the plane of the equator.
physics::PhotonPath look_along_equator(Spin spin, double radius, double angle,
									   double relative_step          = 0.01,
									   physics::Radius escape_radius = FAR) {
	return physics::trace_rotating_photon(
		spin,
		physics::position_at(radius * geometric_length,
							 physics::make_direction(1.0, 0.0, 0.0)),
		physics::make_direction(-std::cos(angle), 0.0, std::sin(angle)),
		escape_radius,
		relative_step);
}

/// Where the shadow ends: the angle between \p inside, which is captured, and
/// \p outside, which escapes, at which that changes.
template <typename Look>
double shadow_edge(double inside, double outside, const Look &look) {
	// To about 1e-7, well within what the tests ask for.
	for (int i = 0; i < 24; ++i) {
		const double middle = std::midpoint(inside, outside);
		(look(middle).fate == PhotonFate::Escaped ? outside : inside) = middle;
	}
	return outside;
}

/// Impact parameter of the light seen \p angle from the centre along the
/// equator, positive if it circled the hole the way that rotates.
double impact_parameter(Spin spin, double radius, double angle) {
	const double a     = spin.value();
	const double rate  = 1.0 - 2.0 / radius;
	const double delta = radius * radius - 2.0 * radius + a * a;
	return (std::sin(angle) * std::sqrt(delta) - 2.0 * a / radius) / rate;
}

/// The angle through which light turns on its way in to the hole and out again,
/// from the equation for u = 1/r at the equator,
/// u'^2 = 1 + (a^2 - b^2) u^2 + 2 (b - a)^2 u^3.
double turn_by_radial_equation(double a, double b, double radius) {
	const auto phi_rate = [&](double u) {
		return b - a +
			   a * (1.0 + a * (a - b) * u * u) /
				   (1.0 - 2.0 * u + a * a * u * u);
	};
	const auto bend = [&](double u) {
		return (a * a - b * b) * u + 3.0 * (b - a) * (b - a) * u * u;
	};
	double u         = 1.0 / radius;
	double slope     = std::sqrt(1.0 + (a * a - b * b) * u * u +
								 2.0 * (b - a) * (b - a) * u * u * u);
	double phi       = 0.0;
	const double h   = 1e-5;
	const double end = 1.0 / in_gravitational_radii(FAR);
	while (u > end || slope > 0.0) {
		const double middle_slope = slope + 0.5 * h * bend(u);
		const double middle       = u + 0.5 * h * slope;
		phi += h * phi_rate(middle);
		u += h * middle_slope;
		slope += h * bend(middle);
	}
	return phi;
}
} // namespace

TEST_CASE("Without spin light goes as around a Schwarzschild hole",
		  "[rotating_photon]") {
	const double angle = GENERATE(0.05, 0.12, 0.2, 0.6, 2.0);
	CAPTURE(angle);
	const auto from = physics::position_at(
		40.0 * geometric_length, physics::make_direction(0.8, 0.36, -0.48));
	const Vec3 inwards(-0.8, -0.36, 0.48);
	const Vec3 sideways(0.6, -0.48, 0.64);
	const physics::Direction direction{
		inwards * std::cos(angle) + sideways * std::sin(angle), mp_units::one};
	// Both end up to a step beyond FAR, so the steps are short.
	constexpr double STEP = 0.001;
	const auto path =
		physics::trace_rotating_photon(Spin{0.0}, from, direction, FAR, STEP);
	const auto expected = physics::trace_photon(
		physics::launch_photon(from, direction), FAR, STEP);
	REQUIRE(path.fate == expected.fate);
	if (path.fate != PhotonFate::Escaped) return;
	CHECK_THAT(norm(normalize(path.end.position - physics::hole_centre) -
					normalize(expected.end.position - physics::hole_centre))
				   .numerical_value_in(mp_units::one),
			   WithinAbs(0.0, 3e-6));
}

// A test for each spin, in thousandths, so that CTest runs them side by side.
TEMPLATE_TEST_CASE_SIG("The shadow ends where light circles a rotating hole",
					   "[rotating_photon]", ((int SPIN), SPIN), 0, 500, 900,
					   998) {
	const Spin spin{SPIN / 1000.0};
	const double radius = GENERATE(8.0, 40.0);
	CAPTURE(spin.value(), radius);
	const auto look = [&](double angle) {
		return look_along_equator(spin, radius, angle, 0.01, CLEAR);
	};
	// The side that rotates towards the observer is at +z.
	const double near_edge = shadow_edge(0.0, pi / 2.0, look);
	const double far_edge  = shadow_edge(0.0, -pi / 2.0, look);
	CHECK_THAT(
		impact_parameter(spin, radius, near_edge),
		WithinAbs(in_gravitational_radii(physics::critical_impact_parameter(
					  spin, OrbitSense::Prograde)),
				  1e-4));
	CHECK_THAT(
		impact_parameter(spin, radius, far_edge),
		WithinAbs(-in_gravitational_radii(physics::critical_impact_parameter(
					  spin, OrbitSense::Retrograde)),
				  1e-4));
}

TEST_CASE("Light at the equator turns as the equation for 1/r says",
		  "[rotating_photon]") {
	const double angle = GENERATE(-0.4, -0.2, 0.2, 0.4);
	const Spin spin{0.9};
	const double radius = 40.0;
	CAPTURE(angle);
	const auto path = look_along_equator(spin, radius, angle);
	REQUIRE(path.fate == PhotonFate::Escaped);
	const Vec3 end = (path.end.position - physics::hole_centre)
						 .numerical_value_in(geometric_length);
	// Backwards in time, light that went with the rotation goes against it:
	// clockwise seen from +y, from x towards z.
	const double turn = turn_by_radial_equation(
		spin.value(), impact_parameter(spin, radius, angle), radius);
	const double difference = std::atan2(end.z(), end.x()) - turn;
	CHECK_THAT(std::remainder(difference, 2.0 * pi), WithinAbs(0.0, 1e-3));
}

TEST_CASE("Seen along the axis the shadow is round", "[rotating_photon]") {
	// At the limit of spin its radius is 2 (1 + sqrt 2).
	const Spin limit{1.0 - 1e-9};
	const double radius = 1000.0;
	const double around = GENERATE(0.0, 1.0, 4.0);
	CAPTURE(around);
	const double edge = shadow_edge(0.0, 0.1, [&](double angle) {
		return physics::trace_rotating_photon(
			limit,
			physics::position_at(radius * geometric_length,
								 physics::make_direction(0.0, 1.0, 0.0)),
			physics::make_direction(std::sin(angle) * std::cos(around),
									-std::cos(angle),
									std::sin(angle) * std::sin(around)),
			CLEAR);
	});
	CHECK_THAT(radius * std::sin(edge) / std::sqrt(1.0 - 2.0 / radius),
			   WithinAbs(2.0 * (1.0 + std::numbers::sqrt2), 1e-4));
}

TEST_CASE("Shorter steps hardly change a path", "[rotating_photon]") {
	const double angle = GENERATE(-0.2, 0.1, 0.4);
	CAPTURE(angle);
	const auto coarse = look_along_equator(Spin{0.9}, 40.0, angle);
	const auto fine   = look_along_equator(Spin{0.9}, 40.0, angle, 0.005);
	REQUIRE(coarse.fate == PhotonFate::Escaped);
	CHECK_THAT(norm(coarse.end.tangent - fine.end.tangent)
				   .numerical_value_in(mp_units::one),
			   WithinAbs(0.0, 1e-5));
}

// The same for each spin and distance.
TEMPLATE_TEST_CASE_SIG(
	"The width of the shadow is that of the light that is captured",
	"[rotating_photon]", ((int SPIN, int RADIUS), SPIN, RADIUS), (0, 5),
	(0, 40), (500, 5), (500, 40), (998, 5), (998, 40)) {
	const Spin spin{SPIN / 1000.0};
	const double radius = RADIUS;
	const double height = GENERATE(0.0, 0.6, 1.0);
	CAPTURE(spin.value(), radius, height);
	const double side   = std::sqrt(1.0 - height * height);
	const auto position = physics::position_at(
		radius * geometric_length, physics::make_direction(side, height, 0.0));
	const auto edge = [&](double sign) {
		return shadow_edge(0.0, pi / 2.0, [&](double angle) {
			return physics::trace_rotating_photon(
				spin,
				position,
				physics::make_direction(-std::cos(angle) * side,
										-std::cos(angle) * height,
										sign * std::sin(angle)),
				CLEAR);
		});
	};
	CHECK_THAT(physics::shadow_width(
				   spin, position, physics::make_direction(0.0, 0.0, 1.0))
				   .numerical_value_in(mp_units::si::radian),
			   WithinAbs(edge(1.0) + edge(-1.0), 1e-5));
}

TEST_CASE("Without spin the shadow is as wide as a Schwarzschild one",
		  "[rotating_photon]") {
	const auto radius = GENERATE(4.0, 40.0, 200.0) * geometric_length;
	CHECK_THAT(physics::shadow_width(
				   Spin{0.0},
				   physics::position_at(radius,
										physics::make_direction(0.6, 0.8, 0.0)),
				   physics::make_direction(0.0, 0.0, 1.0))
				   .numerical_value_in(mp_units::si::radian),
			   WithinAbs(2.0 * physics::shadow_angular_radius(radius)
								   .numerical_value_in(mp_units::si::radian),
						 1e-7));
}

TEST_CASE("Light going straight out is turned as its equation says",
		  "[rotating_photon]") {
	const double a    = GENERATE(0.0, 0.5, 0.998);
	const double from = GENERATE(1.3, 6.0) + (a < 0.9 ? 1.0 : 0.0);
	const double to   = 40.0;
	// The sum of dphi = a dr / (r^2 - 2r + a^2), by the midpoint rule in log r.
	constexpr int PARTS = 20000;
	const double part   = std::log(to / from) / PARTS;
	double turn         = 0.0;
	for (int i = 0; i < PARTS; ++i) {
		const double r = from * std::exp((i + 0.5) * part);
		turn += a / (r * r - 2.0 * r + a * a) * r * part;
	}
	CHECK_THAT(universe_simulation::physics::outward_turn(
				   universe_simulation::physics::Spin{a},
				   from * universe_simulation::physics::geometric_length,
				   to * universe_simulation::physics::geometric_length)
				   .numerical_value_in(mp_units::si::radian),
			   Catch::Matchers::WithinAbs(turn, 1e-6));
}

TEST_CASE("Without spin light meets a ring where a Schwarzschild path does",
		  "[rotating_photon]") {
	const double angle = GENERATE(0.2, 0.3, 0.5);
	CAPTURE(angle);
	const auto from = physics::position_at(
		40.0 * geometric_length, physics::make_direction(0.8, 0.6, 0.0));
	const physics::Direction direction{Vec3(-0.8, -0.6, 0.0) * std::cos(angle) +
										   Vec3(0.0, 0.0, 1.0) *
											   std::sin(angle),
									   mp_units::one};
	const auto height = [](const physics::PhotonState &state) {
		return physics::to_eigen(state.position).y();
	};
	auto light = physics::launch_photon(from, direction);
	while (height(light) > 0.0)
		light = physics::advance_photon(light, 1e-3 * geometric_length);
	const double expected =
		in_gravitational_radii(physics::radius_of(light.position));

	const auto look = [&](double inner, double outer) {
		return physics::trace_to_ring(Spin{0.0},
									  from,
									  direction,
									  {.inner = inner * geometric_length,
									   .outer = outer * geometric_length},
									  FAR);
	};
	const auto encounter = look(3.0, 60.0);
	REQUIRE(encounter.met.has_value());
	CHECK_THAT(in_gravitational_radii(*encounter.met),
			   WithinAbs(expected, 5e-3));
	// Past the ring it goes on.
	const auto missed = look(expected + 1.0, expected + 2.0);
	CHECK_FALSE(missed.met.has_value());
	CHECK(missed.fate == PhotonFate::Escaped);
}
