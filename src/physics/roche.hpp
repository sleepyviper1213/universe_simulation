#pragma once

#include "units.hpp"

#include <mp-units/systems/isq/mechanics.h>
#include <mp-units/systems/si.h>

#include <cstdint>

/**
 * \file
 * \brief Where the tides of the hole tear a body apart.
 */
namespace universe_simulation::physics {

using Density = mp_units::quantity<
	mp_units::isq::mass_density[mp_units::si::kilogram /
								mp_units::cubic(mp_units::si::metre)]>;

/// How a body answers to tides.
enum class Cohesion : std::uint8_t {
	Rigid, ///< Keeps its shape until it breaks: a small rock.
	Fluid, ///< Stretches first, and so breaks farther out: a star, a planet.
};

/**
 * \brief The Roche limit: the distance within which a body that only its own
 * gravity holds together is torn apart.
 *
 * Newton's result. Near the horizon it is an estimate. Below HORIZON_RADIUS it
 * means that the hole swallows the body whole.
 * \param density Mean density of the body; its size does not matter.
 * \pre \p hole and \p density are positive.
 */
Radius roche_limit(Mass hole, Density density, Cohesion cohesion);

} // namespace universe_simulation::physics
