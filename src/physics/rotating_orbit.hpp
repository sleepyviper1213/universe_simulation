#pragma once

#include "orbit.hpp"
#include "rotating_black_hole.hpp"
#include "units.hpp"
#include "vec3.hpp"

#include <mp-units/framework.h>
#include <mp-units/systems/isq/space_and_time.h>

/**
 * \file
 * \brief Paths of freely falling bodies around a rotating (Kerr) black hole.
 *
 * The hole rotates about the y axis, counter-clockwise seen from +y. The length
 * of a Position is the Boyer-Lindquist r, and its direction gives the angles
 * theta and phi. Without spin everything here equals its counterpart in
 * orbit.hpp, except that the velocity is another one.
 *
 * As there, the body is a point that does not act on the hole.
 */
namespace universe_simulation::physics {

/// How far a body gets on the rulers of a local observer, per unit of the
/// body's own time: gamma v, which can exceed c. That observer has no angular
/// momentum, and so is dragged around by the hole. dx/dtau would not do: close
/// to a fast hole, two motions can share it.
QUANTITY_SPEC(local_velocity, mp_units::isq::velocity,
			  mp_units::isq::displacement / proper_time);
using LocalVelocity =
	mp_units::quantity<local_velocity[geometric_length / geometric_time], Vec3>;

struct LocalBodyState {
	Position position;
	/// Its axes point along those of the coordinates.
	LocalVelocity velocity;
};

/// On a circular orbit of \p radius in the plane of the equator, starting on
/// the x axis. Closer in than isco_radius() it is unstable.
/// \pre \p radius is outside light_orbit_radius().
LocalBodyState circular_orbit(Spin spin, OrbitSense sense, Radius radius);

// The body has to be outside the horizon in everything below.

/// Conserved energy over the rest energy mc^2; below 1 the body is bound.
double specific_energy(Spin spin, const LocalBodyState &state);

/// Conserved angular momentum about the axis, in units of GM/c times the mass
/// of the body. Positive if it circles the way the hole rotates.
double axial_angular_momentum(Spin spin, const LocalBodyState &state);

/// How fast a clock the body carries runs against one far away.
ClockRate clock_rate(Spin spin, const LocalBodyState &state);

/// The z of light that the body sends straight away from the hole, as received
/// far away. On its way out the hole drags that light around: it follows a
/// principal null direction of the Kerr metric, which without spin is radial.
double redshift_outwards(Spin spin, const LocalBodyState &state);

/// How strongly the hole stretches the body, along the direction in which it
/// does so most.
TidalGradient tidal_stretch(Spin spin, const LocalBodyState &state);

struct LocalBodyStep {
	LocalBodyState state;
	ProperTime elapsed; ///< On the body's clock, at most what was asked for.
	CoordinateTime elapsed_far_away; ///< Meanwhile.
	ProperTime next;                 ///< What to ask for next.
};

/**
 * \brief Advance by one step of the Runge-Kutta-Fehlberg 4(5) method.
 *
 * Shortens \p step until the estimated error is at most \p tolerance. The body
 * never crosses the horizon, as in the time far away it never does: steps get
 * ever shorter there, so stop a little outside.
 * \pre \p step and \p tolerance are positive.
 */
LocalBodyStep advance_body(Spin spin, const LocalBodyState &state,
						   ProperTime step, double tolerance);

} // namespace universe_simulation::physics
