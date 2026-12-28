#pragma once

#include "units.hpp"
#include "vec3.hpp"

#include <mp-units/framework.h>
#include <mp-units/systems/isq/space_and_time.h>

#include <cstdint>

/**
 * \file
 * \brief Light paths around a Schwarzschild black hole, in geometric units.
 *
 * A null geodesic stays in a plane and obeys, with u = 1/r,
 * u'' + u = 3u^2. That is also the orbit of a Newtonian particle under the
 * central acceleration -3 h^2 x / r^5 (G = c = M = 1), where h = |x × x'| is
 * conserved, so a path can be integrated in Cartesian coordinates with no
 * singularity at the poles or at the horizon. The parameter along the path is
 * an affine one, not the coordinate time, so x' is the tangent of the path and
 * no velocity.
 *
 * render/shaders/black_hole.metal integrates the equation for u instead, in
 * single precision: fewer numbers, and enough to draw with.
 * grazing_energy_drift() tells how accurate its steps are.
 */
namespace universe_simulation::physics {

/// Change of position per unit of the path parameter. That is a length, not a
/// time, so this is a bare number and no velocity.
using PathTangent =
	mp_units::quantity<mp_units::isq::displacement[gravitational_radius] /
						   path_parameter[gravitational_radius],
					   Vec3>;
static_assert(mp_units::QuantityOf<PathTangent, mp_units::dimensionless>);

/// A point on a light path. Scaled so that |position × tangent| is the impact
/// parameter and the tangent has length 1 far away.
struct PhotonState {
	Position position;
	PathTangent tangent;
};

enum class PhotonFate : std::uint8_t {
	Captured,  ///< Crossed the horizon.
	Escaped,   ///< Left the sphere it was traced in.
	Undecided, ///< Still circling the hole when the step budget ran out.
};

struct PhotonPath {
	PhotonFate fate = PhotonFate::Undecided;
	PhotonState end;
};

/// Length of a step of the equation for u = 1/r.
struct OrbitStep {
	double angle; ///< Around the hole, in radians.
	/// Shortens the step where u, in units of c^2/GM, would change by more.
	double max_change;
};

/**
 * \brief The light ray an observer at rest at \p position sees when looking
 * along \p direction, followed backwards in time.
 * \param direction In the observer's own frame.
 * \pre \p position is outside the horizon.
 */
PhotonState launch_photon(const Position &position, const Direction &direction);

/**
 * \brief Square of the conserved energy of the light: |x'|^2 - 2 h^2 / r^3.
 *
 * It is 1 for every photon that launch_photon() returns, and stays so along the
 * exact path. The integrator does not enforce that, so what it differs by is a
 * measure of the integrator's error.
 */
double energy_squared(const PhotonState &state);

/// Advance by \p step with the classical fourth-order Runge-Kutta method.
PhotonState advance_photon(const PhotonState &state, PathParameter step);

/**
 * \brief Follow a photon until it crosses the horizon or, moving outwards,
 * passes \p escape_radius.
 * \param relative_step Length of a step as a fraction of the radius.
 * \pre \p escape_radius is outside the horizon and \p relative_step positive.
 */
PhotonPath trace_photon(PhotonState state, Radius escape_radius,
						double relative_step = 0.01);

/**
 * \brief Relative change of the conserved energy over a whole path, for light
 * that just misses the shadow as seen from \p observer: the hardest to follow.
 *
 * Integrates the equation for u, as the renderer does. The energy squared, over
 * h^2, is then u'^2 + u^2 (1 - 2u).
 * \pre \p observer is outside the photon sphere and \p step positive.
 */
double grazing_energy_drift(Radius observer, const OrbitStep &step);

} // namespace universe_simulation::physics
