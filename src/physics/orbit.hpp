#pragma once

#include "units.hpp"
#include "vec3.hpp"

#include <mp-units/framework.h>
#include <mp-units/systems/isq/space_and_time.h>

#include <cstdint>

/**
 * \file
 * \brief Paths of freely falling bodies around a Schwarzschild black hole.
 *
 * As for light (photon.hpp), a path stays in a plane and has the shape of a
 * Newtonian one, under the acceleration
 * -GM x / r^3 - 3 GM h^2 x / (c^2 r^5), h = x × v. Bodies are stepped in their
 * own proper time tau; the time t that passes far away meanwhile is added up
 * along the way. The first term is
 * Newton's, the second makes orbits precess and lets the hole capture.
 *
 * The body is a point: it neither pulls on the hole nor loses energy to
 * gravitational waves.
 */
namespace universe_simulation::physics {

/// dx/dtau: how far a body gets, on the map of the simulation, per unit of its
/// own time. Unlike dx/dt this can exceed c.
QUANTITY_SPEC(proper_velocity, mp_units::isq::velocity,
			  mp_units::isq::displacement / proper_time);
using ProperVelocity =
	mp_units::quantity<proper_velocity[geometric_length / geometric_time],
					   Vec3>;

struct BodyState {
	Position position;
	ProperVelocity velocity;
};

/// On a circular orbit of \p radius. \pre \p radius is outside the photon
/// sphere: closer in there are none. Inside the ISCO it is unstable.
BodyState circular_orbit(Radius radius);

/// Whether a body can orbit between these two distances. With a and b their
/// numbers of gravitational radii, that takes a < b and 2/a + 1/b < 1/2: closer
/// in the hole captures it.
bool bound_orbit_exists(Radius periapsis, Radius apoapsis);

/// At the closest point of the orbit between two distances.
/// \pre bound_orbit_exists().
BodyState bound_orbit(Radius periapsis, Radius apoapsis);

/// Conserved energy over the rest energy mc^2; below 1 the body is bound.
double specific_energy(const BodyState &state);

/// How fast a clock the body carries runs against one far away, slowed by both
/// the hole and the motion. \pre The body is outside the horizon.
ClockRate clock_rate(const BodyState &state);

/// The z of light that the body sends straight away from the hole, as received
/// far away: wavelengths arrive 1 + z times as long. Counts gravity and the
/// body's motion. Light sent another way arrives with another z.
/// \pre The body is outside the horizon.
double redshift_outwards(const BodyState &state);

/// Acceleration per length.
using TidalGradient =
	mp_units::quantity<mp_units::one / square(geometric_time)>;

/// How strongly the hole stretches the body, along the direction in which it
/// does so most. For a body much smaller than its distance.
TidalGradient tidal_stretch(const BodyState &state);

struct BodyStep {
	BodyState state;
	ProperTime elapsed; ///< On the body's clock, at most what was asked for.
	/// Meanwhile far away. Infinite if the step ends inside the horizon: seen
	/// from far away the body never gets there.
	CoordinateTime elapsed_far_away;
	ProperTime next; ///< What to ask for next.
};

/**
 * \brief Advance by one step of the Runge-Kutta-Fehlberg 4(5) method.
 *
 * Shortens \p step until the estimated error, relative to the distance and the
 * orbital speed, is at most \p tolerance.
 * \pre The body is outside the horizon; \p step and \p tolerance are positive.
 */
BodyStep advance_body(const BodyState &state, ProperTime step,
					  double tolerance);

enum class BodyFate : std::uint8_t {
	Captured,  ///< Crossed the horizon.
	Falling,   ///< Still outside when the time was up.
	Undecided, ///< The step budget ran out first.
};

struct BodyPath {
	BodyFate fate = BodyFate::Undecided;
	BodyState end;
	ProperTime elapsed = 0.0 * geometric_time; ///< On the body's clock.
	/// Meanwhile far away; infinite for a captured body.
	CoordinateTime elapsed_far_away = 0.0 * geometric_time;
};

/// Follow a body for \p duration of its own time, or into the hole.
/// \pre \p duration is not negative and \p tolerance is positive.
BodyPath follow_body(BodyState state, ProperTime duration,
					 double tolerance = 1e-10);

} // namespace universe_simulation::physics
