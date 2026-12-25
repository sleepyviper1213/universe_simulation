#include "roche.hpp"

#include "black_hole.hpp"
#include "core/error/verify.hpp"
#include "units.hpp"

#include <mp-units/framework.h>
#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>

#include <cmath>
#include <numbers>

namespace universe_simulation::physics {

Radius roche_limit(Mass hole, Density density, Cohesion cohesion) {
	using mp_units::cubic;
	using mp_units::si::metre;
	UNIVERSE_SIMULATION_VERIFY(hole > 0.0 * mp_units::iau::solar_mass);
	UNIVERSE_SIMULATION_VERIFY(density > Density::zero());
	// Of the ball that the hole's mass would fill at the body's density.
	const double ball_radius =
		std::cbrt(3.0 / (4.0 * std::numbers::pi) *
				  (hole / density).numerical_value_in(cubic(metre)));
	const double factor = cohesion == Cohesion::Fluid ? 2.44 : std::cbrt(2.0);
	return PhysicalScale(hole).from_si(factor * ball_radius * metre);
}

} // namespace universe_simulation::physics
