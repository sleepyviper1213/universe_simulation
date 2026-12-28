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
 * render/shaders/black_hole.metal integrates the same equation in single
 * precision. This is the reference it is held to.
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

/// Length of an integration step as a fraction of the radius. It may grow with
/// the radius, for light bends ever less further out.
struct RelativeStep {
	double near_hole = 0.01;
	/// Fraction per GM/c^2 of radius, once that is more than \p near_hole.
	double growth = 0.0;
	/// Never more than this.
	double far_away = near_hole;

	[[nodiscard]] double at(Radius radius) const;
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
 * \pre \p escape_radius is outside the horizon and \p relative_step positive,
 * and no smaller far away than near the hole.
 */
PhotonPath trace_photon(PhotonState state, Radius escape_radius,
						const RelativeStep &relative_step = {});

/**
 * \brief Relative change of the conserved energy over a whole path, for light
 * that just misses the shadow as seen from \p observer: the hardest to follow.
 * \param relative_step As for trace_photon().
 * \pre \p observer is outside the photon sphere.
 */
double grazing_energy_drift(Radius observer, const RelativeStep &relative_step);

} // namespace universe_simulation::physics
