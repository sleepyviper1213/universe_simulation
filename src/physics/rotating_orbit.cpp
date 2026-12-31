#include "rotating_orbit.hpp"

#include "core/error/verify.hpp"
#include "orbit.hpp"
#include "rotating_black_hole.hpp"
#include "runge_kutta.hpp"
#include "units.hpp"
#include "vec3.hpp"

#include <Eigen/Core>
#include <Eigen/Geometry>
#include <mp-units/framework.h>
#include <mp-units/systems/si.h>

#include <cmath>
#include <complex>
#include <limits>

namespace universe_simulation::physics {
namespace {
using Eigen::Vector3d;

// In here G = c = M = 1, and `a` is the spin.
//
// The coordinates are x = r n, n being the direction with the Boyer-Lindquist
// angles theta and phi. Unlike the angles they are regular on the axis. With p
// the covariant momentum per mass that belongs to x, E the energy and
// L = (axis cross x).p the angular momentum about the axis, a body follows
//
//   2 H = r^2 p^2 + (a^2 - 2r) (x.p)^2 / r^2 - 2 a E L + a^2 E^2
//         + a^2 (1 - E^2) cos^2(theta) - W^2 / Delta + r^2 = 0,
//   W   = (r^2 + a^2) E - a L.
//
// That is Carter's separated equation (1968). Its parameter lambda goes with
// the body's time as dtau = Sigma dlambda.

Vector3d axis() { return Vector3d::UnitY(); }

/// What the metric is made of at one place.
struct Place {
	double r;
	Vector3d outwards;
	Vector3d around; ///< axis x outwards, as long as the sine of theta.
	double cosine;
	double sigma;
	double delta;
	double area; ///< The A of the literature.

	Place(const Vector3d &x, double a)
		: r(x.norm()),
		  outwards(x / r),
		  around(axis().cross(outwards)),
		  cosine(outwards.dot(axis())),
		  sigma(Eigen::Vector2d(r, a * cosine).squaredNorm()),
		  delta(r * r - 2.0 * r + a * a),
		  area((r * r + a * a) * (r * r + a * a) -
			   delta * a * a * around.squaredNorm()) {}

	/// How fast the local observer is dragged around, seen from far away.
	[[nodiscard]] double drag(double a) const { return 2.0 * a * r / area; }

	/// How fast the observer's clock runs.
	[[nodiscard]] double lapse() const {
		return std::sqrt(sigma * delta / area);
	}
};

/// A body, as the equations want it.
struct Motion {
	Vector3d position;
	Vector3d momentum; ///< Covariant.
};

struct MotionSlope {
	Vector3d position;
	Vector3d momentum;
	double far_away_rate;

	friend MotionSlope operator+(const MotionSlope &a, const MotionSlope &b) {
		return {.position      = a.position + b.position,
				.momentum      = a.momentum + b.momentum,
				.far_away_rate = a.far_away_rate + b.far_away_rate};
	}

	friend MotionSlope operator*(const MotionSlope &slope, double factor) {
		return {.position      = slope.position * factor,
				.momentum      = slope.momentum * factor,
				.far_away_rate = slope.far_away_rate * factor};
	}

	[[nodiscard]] Motion applied_to(const Motion &motion, double step) const {
		return {.position = motion.position + position * step,
				.momentum = motion.momentum + momentum * step};
	}
};

/// By how much L turns the tangential velocity from that along the momentum.
double twist(const Place &at, double a) {
	const double root = std::sqrt(at.area);
	return a * a * (at.sigma + 2.0 * at.r) / (root * (at.sigma + root));
}

double momentum_about_axis(const Motion &motion) {
	return axis().cross(motion.position).dot(motion.momentum);
}

Vector3d velocity_of(const LocalBodyState &state) {
	return state.velocity.numerical_value_in(geometric_length / geometric_time)
		.eigen();
}

/// \pre \p velocity is that of a body outside the horizon.
Motion to_motion(const Vector3d &position, const Vector3d &velocity, double a) {
	const Place at(position, a);
	const double root     = std::sqrt(at.sigma);
	const double outwards = velocity.dot(at.outwards);
	const double about_axis =
		velocity.dot(at.around) * std::sqrt(at.area) / root;
	const Vector3d tangential = (root * (velocity - outwards * at.outwards) +
								 twist(at, a) * about_axis * at.around) /
								at.r;
	return {.position = position,
			.momentum = root * outwards / std::sqrt(at.delta) * at.outwards +
						tangential};
}

/// The inverse.
LocalBodyState to_state(const Motion &motion, double a) {
	const Place at(motion.position, a);
	const double outwards = motion.momentum.dot(at.outwards);
	const Vector3d velocity =
		(std::sqrt(at.delta) * outwards * at.outwards +
		 at.r * (motion.momentum - outwards * at.outwards) -
		 twist(at, a) * momentum_about_axis(motion) * at.around) /
		std::sqrt(at.sigma);
	return {.position = hole_centre + Vec3(motion.position) * geometric_length,
			.velocity = Vec3(velocity) * (geometric_length / geometric_time)};
}

/// A body with what it conserves.
struct Body {
	Place at;
	Motion motion;
	double gamma; ///< For the local observer.
	double about_axis;
	double energy;

	Body(const LocalBodyState &state, double a)
		: at(to_eigen(state.position), a),
		  motion(to_motion(to_eigen(state.position), velocity_of(state), a)),
		  gamma(std::hypot(1.0, velocity_of(state).norm())),
		  about_axis(momentum_about_axis(motion)),
		  energy(at.drag(a) * about_axis + at.lapse() * gamma) {}

	/// The W of the equations.
	[[nodiscard]] double w(double a) const {
		return (at.r * at.r + a * a) * energy - a * about_axis;
	}
};

Body body_of(Spin spin, const LocalBodyState &state) {
	UNIVERSE_SIMULATION_VERIFY(radius_of(state.position) >
							   horizon_radius(spin));
	return {state, spin.value()};
}

/// Hamilton's equations, per proper time.
MotionSlope slope_at(const Motion &motion, double energy, double a) {
	const Place at(motion.position, a);
	const Vector3d &x   = motion.position;
	const Vector3d &p   = motion.momentum;
	const double r      = at.r;
	const double r2     = r * r;
	const double a2     = a * a;
	const double l      = momentum_about_axis(motion);
	const double w      = (r2 + a2) * energy - a * l;
	const double w_part = w / at.delta;
	const double radial = x.dot(p) / r2;
	const double bend   = a2 - 2.0 * r;
	const double turn   = a * (w_part - energy); // dH/dL
	const double height = a2 * (1.0 - energy * energy) * at.cosine / r;

	const Vector3d by_momentum =
		r2 * p + bend * radial * x + turn * axis().cross(x);
	const Vector3d by_position =
		p.squaredNorm() * x + bend * radial * p +
		radial * radial * r * (r - a2) * at.outwards + turn * p.cross(axis()) +
		height * (axis() - at.cosine * at.outwards) +
		(r - 2.0 * r * energy * w_part + w_part * w_part * (r - 1.0)) *
			at.outwards;
	const double time =
		a * (l - a * energy * at.around.squaredNorm()) + (r2 + a2) * w_part;
	return {.position      = by_momentum / at.sigma,
			.momentum      = -by_position / at.sigma,
			.far_away_rate = time / at.sigma};
}

/// Size of an error in the motion, relative to the distance, the momentum and
/// the orbital speed.
double relative_error(const Motion &motion, const MotionSlope &error,
					  double first_rate, double step) {
	const double r             = motion.position.norm();
	const double orbital_speed = 1.0 / std::sqrt(r);
	return error.position.norm() * step / r +
		   error.momentum.norm() * step /
			   (motion.momentum.norm() + orbital_speed) +
		   std::abs(error.far_away_rate / first_rate) * step * orbital_speed /
			   r;
}
} // namespace

LocalBodyState circular_orbit(Spin spin, OrbitSense sense, Radius radius) {
	const double turn =
		orbital_angular_velocity(spin, sense, radius)
			.numerical_value_in(mp_units::si::radian / geometric_time);
	const Position start = position_at(radius, make_direction(1.0, 0.0, 0.0));
	const Place at(to_eigen(start), spin.value());
	// Against the local observer, over c.
	const double speed = (turn - at.drag(spin.value())) *
						 std::sqrt(at.area / at.sigma) / at.lapse();
	const double gamma = 1.0 / std::sqrt((1.0 - speed) * (1.0 + speed));
	return {.position = start,
			.velocity = Vec3(gamma * speed * at.around) *
						(geometric_length / geometric_time)};
}

double specific_energy(Spin spin, const LocalBodyState &state) {
	return body_of(spin, state).energy;
}

double axial_angular_momentum(Spin spin, const LocalBodyState &state) {
	return body_of(spin, state).about_axis;
}

ClockRate clock_rate(Spin spin, const LocalBodyState &state) {
	const Body body = body_of(spin, state);
	return body.at.lapse() / body.gamma;
}

double redshift_outwards(Spin spin, const LocalBodyState &state) {
	const double a    = spin.value();
	const Body body   = body_of(spin, state);
	const double r    = body.at.r;
	const double rate = body.at.delta / body.at.sigma *
						body.motion.momentum.dot(body.at.outwards); // dr/dtau
	return (body.w(a) - (r * r + a * a) * rate) / body.at.delta - 1.0;
}

TidalGradient tidal_stretch(Spin spin, const LocalBodyState &state) {
	const double a  = spin.value();
	const Body body = body_of(spin, state);
	const Place &at = body.at;
	// The velocity across the direction to the hole, for the observer of Carter
	// (1968): to that one the tides look as without spin, but with a complex
	// distance. For the body it is the least eigenvalue that counts, with the
	// sign changed.
	const Vector3d &p     = body.motion.momentum;
	const Vector3d across = (at.r * (p - p.dot(at.outwards) * at.outwards) -
							 a * body.energy * at.around) /
							std::sqrt(at.sigma);
	const double squared  = across.squaredNorm();
	const std::complex<double> distance(at.r, a * at.cosine);
	const std::complex<double> tide = 1.0 / (distance * distance * distance);
	const double stretch =
		0.5 * tide.real() +
		std::hypot(1.5 * tide.real() * (1.0 + 2.0 * squared),
				   3.0 * tide.imag() * std::sqrt(squared * (1.0 + squared)));
	return stretch * (mp_units::one / square(geometric_time));
}

LocalBodyStep advance_body(Spin spin, const LocalBodyState &state,
						   ProperTime step, double tolerance) {
	UNIVERSE_SIMULATION_VERIFY(step > 0.0 * geometric_time);
	UNIVERSE_SIMULATION_VERIFY(tolerance > 0.0);
	const double a       = spin.value();
	const double horizon = in_gravitational_radii(horizon_radius(spin));
	const Body body      = body_of(spin, state);
	UNIVERSE_SIMULATION_VERIFY(std::isfinite(body.energy));
	const auto slope = [&](const Motion &at) {
		return slope_at(at, body.energy, a);
	};
	const MotionSlope first = slope(body.motion);

	for (double dt = step.numerical_value_in(geometric_time);;) {
		const auto [mean, off] = rkf45_slopes(body.motion, first, dt, slope);
		const Motion end       = mean.applied_to(body.motion, dt);
		// The equations do not hold any further in.
		const double error =
			end.position.norm() > horizon
				? relative_error(body.motion, off, first.far_away_rate, dt)
				: std::numeric_limits<double>::infinity();
		const double next = dt * rkf45_step_change(error, tolerance);
		if (error <= tolerance)
			return {.state   = to_state(end, a),
					.elapsed = dt * geometric_time,
					.elapsed_far_away =
						mean.far_away_rate * dt * geometric_time,
					.next = next * geometric_time};
		dt = next;
		UNIVERSE_SIMULATION_VERIFY(dt > 0.0, "no step is short enough");
	}
}

} // namespace universe_simulation::physics
