// Light paths around the hole, rotating or not. Metal only. Apart from
// black_hole.metal, so that a test can run them on rays of its own
// (test/unit/render). Units: G = c = M = 1.

#pragma once

#include "render/shader_types.h"

#include <metal_stdlib>

using namespace metal;
using namespace universe_simulation::render;

constant float HORIZON_RADIUS       = 2.0f;
constant float PHOTON_SPHERE_RADIUS = 3.0f;
constant int MAX_STEPS              = 200;
/// As ANGLE_STEP and MAX_INVERSE_RADIUS_STEP, for a hole that rotates. A step
/// costs more there, and these still keep the error of a direction below the
/// size of a pixel.
constant float ROTATING_ANGLE_STEP              = 0.45f;
constant float MAX_ROTATING_INVERSE_RADIUS_STEP = 0.12f;

// ---------------------------------------------------------------------------
// Each path stays in a plane, where u = 1/r obeys u'' = 3u^2 - u, the prime
// being the derivative by the angle around the centre (see physics/photon.hpp).
// So two numbers are all there is to integrate, and u = 0 is infinitely far
// away.
// ---------------------------------------------------------------------------

struct PathPoint {
	float u;
	float slope; ///< u', the change of u per radian.
};

/// The equation u'' = u (first + second u + third u^2).
struct Bending {
	float first, second, third;

	float at(float u) const { return u * (first + u * (second + u * third)); }
};

/// Around a hole that does not rotate.
static Bending still_bending() {
	Bending bending;
	bending.first  = -1.0f;
	bending.second = 3.0f;
	bending.third  = 0.0f;
	return bending;
}

/// One step of the fifth-order Runge-Kutta-Nystrom method, for equations like
/// this one in which the slope does not appear. It costs as much as a
/// fourth-order Runge-Kutta step. See rkn5_step() in physics/runge_kutta.hpp,
/// which has a test.
static PathPoint advance_path(PathPoint p, Bending bending, float step) {
	const float square = step * step;
	const float bend1  = bending.at(p.u);
	const float bend2 =
		bending.at(p.u + p.slope * (step / 5.0f) + bend1 * (square / 50.0f));
	const float bend3 = bending.at(p.u + p.slope * (step / 1.5f) +
								   (7.0f * bend2 - bend1) * (square / 27.0f));
	const float bend4 = bending.at(
		p.u + p.slope * step +
		(21.0f * bend1 - 4.0f * bend2 + 18.0f * bend3) * (square / 70.0f));
	PathPoint next;
	next.u = p.u + p.slope * step +
			 (7.0f * bend1 + 50.0f * bend2 + 27.0f * bend3) * (square / 168.0f);
	next.slope = p.slope + (14.0f * bend1 + 125.0f * bend2 + 162.0f * bend3 +
							35.0f * bend4) *
							   (step / 336.0f);
	return next;
}

/// The cubic through both ends of a step that has their slopes. Its argument
/// runs from 0 to 1 over the step.
struct StepCubic {
	float a, b, c, d;

	StepCubic(PathPoint from, PathPoint to, float step) {
		const float rise = to.u - from.u;
		d                = from.u;
		c                = from.slope * step;
		b                = 3.0f * rise - 2.0f * c - to.slope * step;
		a                = c + to.slope * step - 2.0f * rise;
	}

	float at(float t) const { return ((a * t + b) * t + c) * t + d; }

	/// Where it is zero, for a step that ends at or below zero.
	float root() const {
		float t = d / -(a + b + c); // of the straight line
		for (int i = 0; i < 2; ++i) // Newton's method
			t -= at(t) / ((3.0f * a * t + 2.0f * b) * t + c);
		return t;
	}
};

// ---------------------------------------------------------------------------
// Around a hole that does not rotate
// ---------------------------------------------------------------------------

/// Angle, in (0, pi], from \p outward towards \p sideways at which their plane
/// meets the disk's.
static float first_disk_crossing(float3 outward, float3 sideways) {
	if (outward.y == 0.0f) return M_PI_F;
	return outward.y > 0.0f ? atan2(outward.y, -sideways.y)
							: atan2(-outward.y, sideways.y);
}

/// Where a path starts, and the axes of the plane it stays in.
struct StillStart {
	float3 outward;  ///< From the centre of the hole to the observer.
	float3 sideways; ///< At right angles to it, the way the ray heads.
	PathPoint point;
	float radius;    ///< Of the observer.
	float sine;      ///< Of the angle between the ray and outward.
	float clock_rate;
};

/// The path that an observer at rest at \p position sees along \p direction.
static StillStart start_still(float3 position, float3 direction) {
	StillStart start;
	start.radius        = length(position);
	start.outward       = normalize(position);
	const float cosine  = dot(direction, start.outward);
	const float3 across = direction - cosine * start.outward;
	start.sine          = max(length(across), 1e-6f);
	start.sideways      = across / start.sine;
	start.clock_rate    = sqrt(1.0f - HORIZON_RADIUS / start.radius);
	start.point.u       = 1.0f / start.radius;
	start.point.slope = -start.point.u * start.clock_rate * cosine / start.sine;
	return start;
}

/// The direction from the centre of the hole, \p angle along the path. Where
/// the path has escaped, also the direction the light comes from.
static float3 still_direction(StillStart start, float angle) {
	float cosine;
	const float sine = sincos(angle, cosine);
	return cosine * start.outward + sine * start.sideways;
}

enum class PathFate : int { Captured, Escaped, Undecided };

struct StillEnd {
	float angle; ///< Around the hole, from the observer.
	PathFate fate;
};

/**
 * \brief Follow a path until it escapes or is bound to cross the horizon.
 * \param capture_u Going inwards past this 1/r, the path does not matter any
 * more. At most that of the photon sphere, from where there is no way back.
 * \param disk Its `bool meet(PathPoint from, PathPoint to, float step, float
 * angle, float crossing)` is called for each step, from \p angle on, in which
 * the path meets the plane of the disk at \p crossing. False gives the path up.
 */
template <typename Disk>
static StillEnd follow_still(StillStart start, float capture_u,
							 thread Disk &disk) {
	PathPoint point = start.point;
	float angle     = 0.0f; // from outward towards sideways
	float crossing  = first_disk_crossing(start.outward, start.sideways);
	StillEnd end;
	end.fate = PathFate::Undecided;
	for (int i = 0; i < MAX_STEPS; ++i) {
		// ANGLE_STEP, or less where that would change u by too much.
		const float step =
			MAX_INVERSE_RADIUS_STEP /
			max(abs(point.slope), MAX_INVERSE_RADIUS_STEP / ANGLE_STEP);
		const PathPoint next = advance_path(point, still_bending(), step);

		// A step is shorter than the half turn between two crossings.
		if (crossing <= angle + step) {
			if (!disk.meet(point, next, step, angle, crossing)) {
				end.fate = PathFate::Captured;
				break;
			}
			crossing += M_PI_F;
		}

		if (next.u <= 0.0f) {
			end.fate = PathFate::Escaped;
			angle += StepCubic(point, next, step).root() * step;
			break;
		}
		if (next.u > capture_u && next.slope > 0.0f) {
			end.fate = PathFate::Captured;
			break;
		}
		point = next;
		angle += step;
	}
	end.angle = angle;
	return end;
}

// ---------------------------------------------------------------------------
// Light paths around a rotating hole. They leave the plane, but the distance
// and the direction from the centre can still be followed apart from each other
// (Carter 1968, in Mino's parameter): u = 1/r obeys an equation like the one
// above, and the direction moves over the unit sphere, drawn to the
// axis a little. On top of that everything turns about the axis with the hole.
//
// Light followed backwards in time sees a hole that rotates the other way, so
// `spin` is negative here. physics/rotating_photon.hpp is the reference.
// ---------------------------------------------------------------------------

/// What a path has to do with the hole. Scaled so that the parameter along the
/// path is about the angle around the hole, as it is without rotation.
struct RotatingPath {
	Bending bending;
	float spin;
	float angular_momentum; ///< About the axis, for light of energy 1.
	float pull;             ///< Of the axis on the direction.
	float stiffness;        ///< Keeps the direction on the unit sphere.
	float turn_scale;

	/// Second derivative of the direction.
	float3 swerve(float3 direction) const {
		const float towards_axis = pull * direction.y;
		return float3(0.0f, towards_axis, 0.0f) -
			   (stiffness + 2.0f * towards_axis * direction.y) * direction;
	}

	/// Rate at which the hole drags the light about the axis.
	float turn(float u) const {
		return turn_scale * u * (2.0f - spin * angular_momentum * u) /
			   (1.0f + u * (spin * spin * u - 2.0f));
	}
};

struct Bearing {
	float3 direction; ///< From the centre of the hole.
	float3 slope;
};

/// The same method as in advance_path().
static Bearing advance_bearing(Bearing p, RotatingPath path, float step) {
	const float square   = step * step;
	const float3 swerve1 = path.swerve(p.direction);
	const float3 swerve2 = path.swerve(p.direction + p.slope * (step / 5.0f) +
									   swerve1 * (square / 50.0f));
	const float3 swerve3 =
		path.swerve(p.direction + p.slope * (step / 1.5f) +
					(7.0f * swerve2 - swerve1) * (square / 27.0f));
	const float3 swerve4 =
		path.swerve(p.direction + p.slope * step +
					(21.0f * swerve1 - 4.0f * swerve2 + 18.0f * swerve3) *
						(square / 70.0f));
	Bearing next;
	next.direction = p.direction + p.slope * step +
					 (7.0f * swerve1 + 50.0f * swerve2 + 27.0f * swerve3) *
						 (square / 168.0f);
	next.slope     = p.slope + (14.0f * swerve1 + 125.0f * swerve2 +
								162.0f * swerve3 + 35.0f * swerve4) *
								   (step / 336.0f);
	return next;
}

struct RotatingStart {
	RotatingPath path;
	PathPoint point;
	Bearing bearing;
	float norm; ///< Of the equation for u: 1 over the square of its scale.
};

/// The path that an observer at rest at \p position sees along \p direction.
static RotatingStart start_rotating(float3 position, float3 direction,
									float spin) {
	const float radius   = length(position);
	const float3 outward = normalize(position);
	const float square   = spin * spin;
	const float sigma    = radius * radius + square * outward.y * outward.y;
	const float delta    = radius * (radius - 2.0f) + square;
	const float rate = 1.0f - 2.0f * radius / sigma; // of its clock, squared

	const float cosine   = dot(direction, outward);
	const float3 about   = cross(float3(0.0f, 1.0f, 0.0f), outward); // the axis
	const float sine     = max(length(about), 1e-6f); // from the axis
	const float3 east    = about / sine;
	const float eastward = dot(direction, east);
	const float scale    = sqrt(sigma / rate);

	RotatingStart start;
	// Only the part around the axis notices the rotation.
	const float dragged =
		(eastward * sqrt(delta) - 2.0f * spin * radius * sine / sigma) / rate;
	const float3 slope   = (direction - cosine * outward) * scale +
						   (dragged - eastward * scale) * east;
	const float momentum = dragged * sine;
	const float energy   = length_squared(slope);
	const float pull     = square * outward.y * outward.y;
	const float norm     = 1.0f / max(energy - pull + square, 1e-12f);
	const float root     = sqrt(norm);
	const float rest     = energy - pull - momentum * momentum;

	start.path.bending.first = (square - energy + pull) * norm;
	start.path.bending.second =
		3.0f * norm * ((momentum - spin) * (momentum - spin) + rest);
	start.path.bending.third    = -2.0f * square * rest * norm;
	start.path.spin             = spin;
	start.path.angular_momentum = momentum;
	start.path.pull             = square * norm;
	start.path.stiffness        = (energy - pull) * norm;
	start.path.turn_scale       = spin * root;

	start.point.u           = 1.0f / radius;
	start.point.slope       = -cosine * sqrt(sigma * delta / rate) * root *
							  start.point.u * start.point.u;
	start.bearing.direction = outward;
	start.bearing.slope     = slope * root;
	start.norm              = norm;
	return start;
}

/// \p v turned about the axis of the hole, counter-clockwise seen from +y.
static float3 turn_about_axis(float3 v, float angle) {
	float c;
	const float s = sincos(angle, c);
	return float3(c * v.x + s * v.z, v.y, c * v.z - s * v.x);
}

static PathPoint make_path_point(float u, float slope) {
	PathPoint point;
	point.u     = u;
	point.slope = slope;
	return point;
}

struct RotatingEnd {
	/// Where the light comes from. Only meaningful if it escaped.
	float3 direction;
	PathFate fate;
};

/**
 * \brief Follow a path until it escapes or is bound to cross the horizon.
 * \param capture_u 1/r of the closest orbit of light: inwards of it there is no
 * way back.
 * \param disk Its `bool meet(float angle, float u, float3 direction)` is called
 * each time the path meets the plane of the disk: after \p angle of the path,
 * at 1/r = \p u, in \p direction from the centre. \p u is not positive if the
 * path escapes first. False gives the path up.
 */
template <typename Disk>
static RotatingEnd follow_rotating(RotatingStart start, float capture_u,
								   thread Disk &disk) {
	const RotatingPath path = start.path;
	PathPoint point         = start.point;
	Bearing bearing         = start.bearing;
	float turned            = 0.0f; // about the axis, by the hole
	float turn_rate         = path.turn(point.u);
	float angle             = 0.0f;
	RotatingEnd end;
	end.direction = float3(0.0f);
	end.fate      = PathFate::Undecided;
	for (int i = 0; i < MAX_STEPS; ++i) {
		const float step =
			MAX_ROTATING_INVERSE_RADIUS_STEP /
			max(abs(point.slope),
				MAX_ROTATING_INVERSE_RADIUS_STEP / ROTATING_ANGLE_STEP);
		const PathPoint next       = advance_path(point, path.bending, step);
		const Bearing next_bearing = advance_bearing(bearing, path, step);
		const StepCubic inverse_radius = StepCubic(point, next, step);

		const bool escaped = next.u <= 0.0f;
		// How much of the step is left before it escapes.
		const float part = escaped ? inverse_radius.root() : 1.0f;
		// Simpson's rule.
		const float next_turn_rate = path.turn(max(next.u, 0.0f));
		const float next_turned =
			turned +
			(turn_rate + 4.0f * path.turn(inverse_radius.at(0.5f * part)) +
			 next_turn_rate) *
				(part * step / 6.0f);

		const float height      = bearing.direction.y;
		const float next_height = next_bearing.direction.y;
		if (height != 0.0f && (height > 0.0f) != (next_height > 0.0f)) {
			const StepCubic heights =
				StepCubic(make_path_point(height, bearing.slope.y),
						  make_path_point(next_height, next_bearing.slope.y),
						  step);
			const float t = heights.root();
			const float x =
				StepCubic(make_path_point(bearing.direction.x, bearing.slope.x),
						  make_path_point(next_bearing.direction.x,
										  next_bearing.slope.x),
						  step)
					.at(t);
			const float z =
				StepCubic(make_path_point(bearing.direction.z, bearing.slope.z),
						  make_path_point(next_bearing.direction.z,
										  next_bearing.slope.z),
						  step)
					.at(t);
			// Not a straight line: close to the hole the rate changes a lot
			// within a step.
			const float turned_there =
				StepCubic(make_path_point(turned, turn_rate),
						  make_path_point(next_turned, next_turn_rate),
						  part * step)
					.at(t / part);
			if (!disk.meet(angle + t * step,
						   inverse_radius.at(t),
						   turn_about_axis(float3(x, 0.0f, z), turned_there))) {
				end.fate = PathFate::Captured;
				break;
			}
		}
		turned    = next_turned;
		turn_rate = next_turn_rate;
		if (escaped) {
			bearing = advance_bearing(bearing, path, part * step);
			end.direction =
				turn_about_axis(normalize(bearing.direction), turned);
			end.fate = PathFate::Escaped;
			break;
		}
		if (next.u > capture_u && next.slope > 0.0f) {
			end.fate = PathFate::Captured;
			break;
		}
		point   = next;
		bearing = next_bearing;
		angle += step;
	}
	return end;
}
