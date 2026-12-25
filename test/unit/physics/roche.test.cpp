#include "physics/roche.hpp"

#include "physics/black_hole.hpp"
#include "physics/units.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>

using Catch::Matchers::WithinRel;
namespace physics = universe_simulation::physics;
using mp_units::iau::solar_mass;
using mp_units::si::kilogram;
using mp_units::si::metre;
using physics::Cohesion;

namespace {
constexpr physics::Density SUN = 1410.0 * (kilogram / cubic(metre));
}

TEST_CASE("The Roche limit of one Sun for another is 2.44 radii", "[roche]") {
	const physics::Mass hole = 1.0 * solar_mass;
	CHECK_THAT(physics::PhysicalScale(hole)
				   .to_si(physics::roche_limit(hole, SUN, Cohesion::Fluid))
				   .numerical_value_in(metre),
			   WithinRel(2.44 * 6.957e8, 1e-3));
}

TEST_CASE("A rigid body survives closer in than a fluid one", "[roche]") {
	const physics::Mass hole = 10.0 * solar_mass;
	CHECK(physics::roche_limit(hole, SUN, Cohesion::Rigid) <
		  physics::roche_limit(hole, SUN, Cohesion::Fluid));
}

TEST_CASE("Only light enough holes tear a star apart", "[roche]") {
	// The hole in the centre of the Milky Way does, that of M87 does not.
	CHECK(physics::roche_limit(4.3e6 * solar_mass, SUN, Cohesion::Fluid) >
		  physics::HORIZON_RADIUS);
	CHECK(physics::roche_limit(6.5e9 * solar_mass, SUN, Cohesion::Fluid) <
		  physics::HORIZON_RADIUS);
}
