#pragma once

#include "photon.hpp"
#include "rotating_black_hole.hpp"
#include "units.hpp"
#include "vec3.hpp"

#include <optional>

/**
 * \file
 * \brief Light paths around a rotating (Kerr) black hole.
 *
 * Slow and accurate: a reference to check the renderer against. The hole
 * rotates about the y axis, counter-clockwise seen from +y, as the disk does.
 *
 * The length of a Position is the Boyer-Lindquist r, and its direction gives
 * the angles theta and phi. Far away these are ordinary spherical coordinates.
 */
namespace universe_simulation::physics {

/**
 * \brief Follow the light that an observer at rest at \p position sees when
 * looking along \p direction, backwards in time, until it crosses the horizon
 * or, moving outwards, passes \p escape_radius.
 * \param direction In the observer's own frame, whose axes point along those of
 * the coordinates.
 * \param relative_step Length of a step as a fraction of the radius.
 * \return Where it ends. The tangent there is meaningful only far away.
 * \pre \p position is outside the ergosphere, in which nothing stays at rest:
 * 2 GM/c^2 is far enough. \p direction has length 1, \p escape_radius is
 * outside the horizon and \p relative_step positive.
 */
PhotonPath trace_rotating_photon(Spin spin, const Position &position,
								 const Direction &direction,
								 Radius escape_radius,
								 double relative_step = 0.01);

/// A flat ring in the plane of the equator, around the hole.
struct EquatorialRing {
	Radius inner;
	Radius outer;
};

/// What light followed by trace_to_ring() came to.
struct RingEncounter {
	/// Where it first met the ring; none if it never did.
	std::optional<Radius> met;
	/// What became of it, if it did not meet the ring.
	PhotonFate fate = PhotonFate::Undecided;
};

/**
 * \brief As trace_rotating_photon(), but the light ends where it first meets
 * \p ring. Light that starts in the plane of the ring does not meet it there.
 * \pre \p ring lies outside the horizon and is not wider inside than outside.
 * \p escape_radius is not smaller than that of the ring.
 */
RingEncounter trace_to_ring(Spin spin, const Position &position,
							const Direction &direction,
							const EquatorialRing &ring, Radius escape_radius,
							double relative_step = 0.01);

/**
 * \brief By how much the hole turns light around itself, the way it rotates,
 * while that light goes straight outwards in the plane of the equator.
 *
 * It follows a principal null direction, as in redshift_outwards(). Without
 * spin it is not turned at all.
 * \pre \p from is outside the horizon, and \p to not closer in.
 */
Angle outward_turn(Spin spin, Radius from, Radius to);

/**
 * \brief How wide the shadow is for an observer at rest at \p position: the
 * angle between its two edges, on a line through the centre of the hole.
 * \param across Direction of that line. The shadow of a rotating hole is not
 * round, and is off centre.
 * \pre \p position is outside every light orbit: 4 GM/c^2 is far enough.
 * \p across has length 1 and is perpendicular to the line of sight.
 */
Angle shadow_width(Spin spin, const Position &position,
				   const Direction &across);

} // namespace universe_simulation::physics
