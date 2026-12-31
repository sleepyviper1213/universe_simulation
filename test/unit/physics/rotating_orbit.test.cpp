#include "physics/rotating_orbit.hpp"

#include "physics/orbit.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mp-units/systems/si.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace physics = universe_simulation::physics;
using physics::geometric_length;
using physics::geometric_time;
using physics::in_gravitational_radii;
using physics::LocalBodyState;
using physics::OrbitSense;
using physics::Spin;
using physics::Vec3;

namespace {
physics::LocalVelocity velocity(double x, double y, double z) {
	return Vec3(x, y, z) * (geometric_length / geometric_time);
}

double distance(const physics::Position &a, const physics::Position &b) {
	return norm(a - b).numerical_value_in(geometric_length);
}

double tide(Spin spin, const LocalBodyState &state) {
	return physics::tidal_stretch(spin, state)
		.numerical_value_in(mp_units::one / square(geometric_time));
}

struct Path {
	LocalBodyState end;
	double far_away = 0.0; ///< Time.
	double nearest  = 0.0;
	double farthest = 0.0;
};

/// Follow \p state for \p duration of its own time.
Path follow(Spin spin, const LocalBodyState &state, double duration) {
	const double start = in_gravitational_radii(radius_of(state.position));
	Path path{.end = state, .nearest = start, .farthest = start};
	physics::ProperTime left = duration * geometric_time;
	physics::ProperTime step = left;
	while (left > 0.0 * geometric_time) {
		const auto done =
			physics::advance_body(spin, path.end, std::min(step, left), 1e-12);
		path.end = done.state;
		path.far_away +=
			done.elapsed_far_away.numerical_value_in(geometric_time);
		const double r = in_gravitational_radii(radius_of(path.end.position));
		REQUIRE(r >
				1.001 * in_gravitational_radii(physics::horizon_radius(spin)));
		path.nearest  = std::min(path.nearest, r);
		path.farthest = std::max(path.farthest, r);
		left -= done.elapsed;
		step = done.next;
	}
	return path;
}

/// Carter's constant, from what a body does at the moment. Written with the
/// velocity along theta, unlike the equations that are tested.
double carter_constant(Spin spin, const LocalBodyState &state) {
	const double a      = spin.value();
	const auto place    = to_eigen(state.position);
	const double r      = place.norm();
	const double cosine = place.y() / r;
	const double sine   = std::sqrt(1.0 - cosine * cosine);
	const Eigen::Vector3d u =
		state.velocity.numerical_value_in(geometric_length / geometric_time)
			.eigen();
	const Eigen::Vector3d down =
		(cosine * place / r - Eigen::Vector3d::UnitY()) / sine;
	const double along = u.dot(down);
	const double l     = physics::axial_angular_momentum(spin, state) / sine;
	const double e     = physics::specific_energy(spin, state);
	return along * along * (r * r + a * a * cosine * cosine) +
		   cosine * cosine * (a * a * (1.0 - e * e) + l * l);
}
} // namespace

TEST_CASE("Circular orbits around a rotating hole close", "[rotating_orbit]") {
	const Spin spin{GENERATE(0.0, 0.5, 0.9, 0.998)};
	const OrbitSense sense =
		GENERATE(OrbitSense::Prograde, OrbitSense::Retrograde);
	// The first of these is inside the ergosphere of a fast hole.
	const double r = GENERATE(1.2, 5.0) *
					 in_gravitational_radii(physics::isco_radius(spin, sense));
	CAPTURE(spin.value(), r);
	const auto radius   = r * geometric_length;
	const auto start    = physics::circular_orbit(spin, sense, radius);
	const double period = physics::orbital_period(spin, sense, radius)
							  .numerical_value_in(geometric_time);
	const double rate =
		physics::clock_rate(spin, start).numerical_value_in(mp_units::one);
	const Path path = follow(spin, start, period * rate);
	CHECK_THAT(distance(path.end.position, start.position) / r,
			   WithinAbs(0.0, 1e-7));
	CHECK_THAT(path.far_away, WithinRel(period, 1e-9));
}

TEST_CASE("Circular orbits have the textbook energy", "[rotating_orbit]") {
	// Bardeen, Press and Teukolsky (1972), equations 2.12 and 2.13.
	const double a = GENERATE(0.0, 0.5, 0.998);
	const OrbitSense sense =
		GENERATE(OrbitSense::Prograde, OrbitSense::Retrograde);
	const double sign = sense == OrbitSense::Prograde ? 1.0 : -1.0;
	const double r    = 10.0;
	const auto state =
		physics::circular_orbit(Spin{a}, sense, r * geometric_length);
	const double over =
		std::sqrt(1.0 - 3.0 / r + sign * 2.0 * a / std::pow(r, 1.5));
	CHECK_THAT(
		physics::specific_energy(Spin{a}, state),
		WithinRel((1.0 - 2.0 / r + sign * a / std::pow(r, 1.5)) / over, 1e-12));
	CHECK_THAT(physics::axial_angular_momentum(Spin{a}, state),
			   WithinRel(sign * std::sqrt(r) *
							 (1.0 - sign * 2.0 * a / std::pow(r, 1.5) +
							  a * a / (r * r)) /
							 over,
						 1e-12));
}

TEST_CASE("Without spin bodies fall as around a Schwarzschild hole",
		  "[rotating_orbit]") {
	const Spin none{0.0};
	const Vec3 place(6.0, 5.0, -4.0);
	const Vec3 moving(-0.1, 0.2, 0.25);
	const double r        = place.magnitude();
	const double f        = 1.0 - 2.0 / r;
	const double outwards = place.dot(moving) / r;
	// The local rulers are longer than the coordinate says, outwards.
	const Vec3 local(moving.eigen() +
					 place.eigen() / r * outwards * (1.0 / std::sqrt(f) - 1.0));
	const LocalBodyState state{
		.position = physics::hole_centre + place * geometric_length,
		.velocity = local * (geometric_length / geometric_time)};
	const physics::BodyState still{
		.position = state.position,
		.velocity = moving * (geometric_length / geometric_time)};

	CHECK_THAT(physics::specific_energy(none, state),
			   WithinRel(physics::specific_energy(still), 1e-12));
	CHECK_THAT(
		physics::clock_rate(none, state).numerical_value_in(mp_units::one),
		WithinRel(physics::clock_rate(still).numerical_value_in(mp_units::one),
				  1e-12));
	CHECK_THAT(physics::redshift_outwards(none, state),
			   WithinRel(physics::redshift_outwards(still), 1e-12));
	CHECK_THAT(tide(none, state),
			   WithinRel(physics::tidal_stretch(still).numerical_value_in(
							 mp_units::one / square(geometric_time)),
						 1e-12));

	const Path path = follow(none, state, 30.0);
	const auto other =
		physics::follow_body(still, 30.0 * geometric_time, 1e-12);
	REQUIRE(other.fate == physics::BodyFate::Falling);
	CHECK(distance(path.end.position, other.end.position) < 1e-8);
	CHECK_THAT(
		path.far_away,
		WithinRel(other.elapsed_far_away.numerical_value_in(geometric_time),
				  1e-9));
}

TEST_CASE("A tilted orbit keeps energy, momentum and Carter's constant",
		  "[rotating_orbit]") {
	const Spin spin{GENERATE(0.5, 0.998)};
	const LocalBodyState start{.position =
								   physics::hole_centre +
								   Vec3(8.0, 3.0, 0.0) * geometric_length,
							   .velocity = velocity(0.05, 0.3, -0.35)};
	const Path path = follow(spin, start, 5'000.0);
	CHECK(path.farthest > 1.1 * path.nearest);
	CHECK_THAT(physics::specific_energy(spin, path.end),
			   WithinRel(physics::specific_energy(spin, start), 1e-8));
	CHECK_THAT(physics::axial_angular_momentum(spin, path.end),
			   WithinRel(physics::axial_angular_momentum(spin, start), 1e-8));
	CHECK_THAT(carter_constant(spin, path.end),
			   WithinRel(carter_constant(spin, start), 1e-7));
}

TEST_CASE("A body on the axis stays on it", "[rotating_orbit]") {
	const Spin spin{0.9};
	const LocalBodyState start{.position =
								   physics::hole_centre +
								   Vec3(0.0, 8.0, 0.0) * geometric_length,
							   .velocity = velocity(0.0, 0.0, 0.0)};
	const auto end = to_eigen(follow(spin, start, 20.0).end.position);
	CHECK_THAT(end.x(), WithinAbs(0.0, 1e-12));
	CHECK_THAT(end.z(), WithinAbs(0.0, 1e-12));
	CHECK(end.y() < 8.0);
	// Two tides of 1/r^3, for the complex distance r + ia.
	const double q = 64.0 + 0.81;
	CHECK_THAT(tide(spin, start),
			   WithinRel(2.0 * 8.0 * (64.0 - 3.0 * 0.81) / (q * q * q), 1e-12));
}

TEST_CASE("The hole drags along what falls straight in", "[rotating_orbit]") {
	const Spin spin{0.9};
	const LocalBodyState start{.position =
								   physics::hole_centre +
								   Vec3(6.0, 0.0, 0.0) * geometric_length,
							   .velocity = velocity(0.0, 0.0, 0.0)};
	CHECK_THAT(physics::axial_angular_momentum(spin, start),
			   WithinAbs(0.0, 1e-15));
	const Path path = follow(spin, start, 12.0);
	// Towards -z from +x: the way the hole rotates.
	CHECK(to_eigen(path.end.position).z() < -0.1);
	CHECK_THAT(physics::axial_angular_momentum(spin, path.end),
			   WithinAbs(0.0, 1e-10));
}

TEST_CASE("Tides around a rotating hole follow from its curvature",
		  "[rotating_orbit]") {
	// From the Riemann tensor of the metric, by numerical differentiation with
	// 60 digits. The velocity is given along r, theta and phi.
	struct Case {
		double r, theta, spin;
		Eigen::Vector3d velocity;
		double stretch;
	};

	const Case at =
		GENERATE(Case{3.0, 0.7, 0.9, {-0.3, 0.5, 0.4}, 0.09109809230910052},
				 Case{1.5,
					  std::numbers::pi / 2.0 - 0.5,
					  0.998,
					  {0.2, -0.6, 0.7},
					  0.89030732820234});
	const double s = std::sin(at.theta);
	const double c = std::cos(at.theta);
	// At phi = 0, where phi grows towards -z.
	Eigen::Matrix3d axes;
	axes << s, c, 0.0, c, -s, 0.0, 0.0, 0.0, -1.0;
	const LocalBodyState state{
		.position = physics::position_at(at.r * geometric_length,
										 physics::make_direction(s, c, 0.0)),
		.velocity =
			Vec3(axes * at.velocity) * (geometric_length / geometric_time)};
	CHECK_THAT(tide(Spin{at.spin}, state), WithinRel(at.stretch, 1e-12));
}

TEST_CASE("Light from a body on the axis is reddened by the hole alone",
		  "[rotating_orbit]") {
	const Spin spin{0.9};
	const LocalBodyState state{.position =
								   physics::hole_centre +
								   Vec3(0.0, 3.0, 0.0) * geometric_length,
							   .velocity = velocity(0.0, 0.0, 0.0)};
	CHECK_THAT(1.0 + physics::redshift_outwards(spin, state),
			   WithinRel(1.0 / physics::clock_rate_at_rest(spin, state.position)
								   .numerical_value_in(mp_units::one),
						 1e-12));
}
