#include "physics/black_hole.hpp"

#include "physics/units.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>

#include <concepts>
#include <numbers>
#include <utility>

using Catch::Matchers::WithinRel;
namespace physics = universe_simulation::physics;
using mp_units::iau::solar_mass;
using mp_units::si::metre;
using mp_units::si::radian;
using mp_units::si::second;
using physics::gravitational_radius;

// The hole's own units do not turn into SI ones without a mass.
static_assert(!std::convertible_to<physics::Length, physics::Metres>);
static_assert(!std::constructible_from<physics::Metres, physics::Length>);
static_assert(!std::convertible_to<physics::CoordinateTime, physics::Seconds>);
static_assert(!std::convertible_to<physics::Length, physics::CoordinateTime>);
static_assert(!std::convertible_to<double, physics::Length>);
// Light covers one of the hole's lengths in one of its times.
static_assert((1.0 * mp_units::si::si2019::speed_of_light_in_vacuum)
				  .numerical_value_in(gravitational_radius /
									  physics::gravitational_time) == 1.0);
// Quantities that share a unit but not a meaning do not mix.
static_assert(!std::convertible_to<physics::ImpactParameter, physics::Radius>);
static_assert(!std::convertible_to<physics::Radius, physics::PathParameter>);
static_assert(
	!std::convertible_to<physics::CoordinateTime, physics::ProperTime>);
static_assert(
	!std::convertible_to<decltype(std::declval<physics::PhysicalScale>().to_si(
							 std::declval<physics::CoordinateTime>())),
						 physics::WallTime>);

// The rates of clocks only turn times the way they are meant to.
template <typename From, typename Rate, typename To>
concept Turns =
	std::convertible_to<decltype(std::declval<Rate>() * std::declval<From>()),
						To>;
static_assert(
	Turns<physics::CoordinateTime, physics::ClockRate, physics::ProperTime>);
static_assert(!Turns<physics::CoordinateTime, physics::ClockRate,
					 physics::CoordinateTime>);
static_assert(
	Turns<physics::ProperTime, physics::FarAwayRate, physics::CoordinateTime>);
static_assert(
	!Turns<physics::ProperTime, physics::FarAwayRate, physics::ProperTime>);
static_assert(!std::convertible_to<physics::ClockRate, physics::FarAwayRate>);

TEST_CASE("A clock at rest slows towards the horizon", "[physics]") {
	CHECK(physics::clock_rate_at_rest(physics::HORIZON_RADIUS) == 0.0);
	CHECK_THAT(physics::clock_rate_at_rest(8.0 / 3.0 * gravitational_radius)
				   .numerical_value_in(mp_units::one),
			   WithinRel(0.5, 1e-12));
	CHECK_THAT(physics::clock_rate_at_rest(1e12 * gravitational_radius)
				   .numerical_value_in(mp_units::one),
			   WithinRel(1.0, 1e-11));
}

TEST_CASE("The shadow fills half the sky at the photon sphere", "[physics]") {
	using std::numbers::pi;
	CHECK_THAT(physics::shadow_angular_radius(physics::PHOTON_SPHERE_RADIUS)
				   .numerical_value_in(radian),
			   WithinRel(pi / 2.0, 1e-7));
	CHECK(physics::shadow_angular_radius(2.5 * gravitational_radius) >
		  pi / 2.0 * radian);
	// Far away it is the critical impact parameter over the distance.
	CHECK_THAT(physics::shadow_angular_radius(1e6 * gravitational_radius)
				   .numerical_value_in(radian),
			   WithinRel(physics::in_gravitational_radii(
							 physics::CRITICAL_IMPACT_PARAMETER) /
							 1e6,
						 1e-5));
}

TEST_CASE("The mass sets the physical scale", "[physics]") {
	const physics::PhysicalScale sun{1.0 * solar_mass};
	// The Sun's Schwarzschild radius is 2.95 km.
	CHECK_THAT(sun.to_si(physics::HORIZON_RADIUS).numerical_value_in(metre),
			   WithinRel(2953.25, 1e-5));
	CHECK_THAT(
		sun.to_si(physics::CoordinateTime(1.0 * physics::gravitational_time))
			.numerical_value_in(second),
		WithinRel(4.92549e-6, 1e-5));

	// Around ten solar masses, the last stable orbit takes 4.5 ms.
	const physics::PhysicalScale hole{10.0 * solar_mass};
	const auto period =
		hole.to_si(physics::orbital_period(physics::ISCO_RADIUS));
	CHECK_THAT(period.numerical_value_in(second), WithinRel(4.548e-3, 1e-3));
}
