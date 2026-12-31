#include "rotating_photon.hpp"

#include "core/error/verify.hpp"
#include "photon.hpp"
#include "rotating_black_hole.hpp"
#include "runge_kutta.hpp"
#include "units.hpp"
#include "vec3.hpp"

#include <Eigen/Core>
#include <Eigen/Geometry>
#include <Eigen/LU> // inverse()
#include <mp-units/framework.h>
#include <mp-units/systems/si.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <optional>

namespace universe_simulation::physics {
namespace {
using Eigen::AngleAxisd;
using Eigen::Quaterniond;
using Eigen::Vector3d;

// In here G = c = M = 1, and z is the axis of rotation: the custom in the
// literature, and what the formulas below are written for.
//
// The path is integrated in ingoing Kerr-Schild coordinates, which are regular
// at the horizon and on the axis. The metric there is that of flat space plus
// f l l, l being a null vector, and light follows the Hamiltonian
// H = (p^2 - E^2 - f (E + l.p)^2) / 2 = 0.
//
// Light followed backwards in time around a hole is light followed forwards
// around one that rotates the other way. That one is what is computed, as light
// can cross the horizon only forwards in time. Its spin is `a`.

constexpr int MAX_STEPS = 100'000;
/// How far from 1 the length of a direction may be: well above rounding.
constexpr double LENGTH_TOLERANCE = 1e-6;
/// On the axis phi has no meaning, so stay off it by a hair.
constexpr double MIN_THETA = 1e-9;
/// In radians.
constexpr double SHADOW_TOLERANCE = 1e-9;

/// From the axes of the caller, where the hole rotates about y.
Quaterniond to_axis_z() {
	return Quaterniond::FromTwoVectors(Vector3d::UnitY(), Vector3d::UnitZ());
}

/// Turns z into the direction with the angles \p theta and \p phi, x into that
/// in which theta grows, and y into that in which phi does.
Quaterniond turn_to(double theta, double phi) {
	return AngleAxisd(phi, Vector3d::UnitZ()) *
		   AngleAxisd(theta, Vector3d::UnitY());
}

double theta_of(const Vector3d &x) {
	return std::atan2(x.head<2>().norm(), x.z());
}

double phi_of(const Vector3d &x) { return std::atan2(x.y(), x.x()); }

/// The Boyer-Lindquist r of a place in Kerr-Schild coordinates.
double radius_at(const Vector3d &x, double a) {
	const double w = 0.5 * (x.squaredNorm() - a * a);
	return std::sqrt(w + std::hypot(w, a * x.z()));
}

/// Kerr-Schild less Boyer-Lindquist phi. Goes to 0 far away.
double phi_offset(double radius, double a) {
	const double root = std::sqrt((1.0 - a) * (1.0 + a));
	return a / (2.0 * root) *
		   std::log((radius - 1.0 - root) / (radius - 1.0 + root));
}

struct Photon {
	Vector3d position;
	Vector3d momentum; ///< Covariant.
};

struct PhotonSlope {
	Vector3d position;
	Vector3d momentum;

	friend PhotonSlope operator+(const PhotonSlope &a, const PhotonSlope &b) {
		return {.position = a.position + b.position,
				.momentum = a.momentum + b.momentum};
	}

	friend PhotonSlope operator*(const PhotonSlope &slope, double factor) {
		return {.position = slope.position * factor,
				.momentum = slope.momentum * factor};
	}

	[[nodiscard]] Photon applied_to(const Photon &photon, double step) const {
		return {.position = photon.position + position * step,
				.momentum = photon.momentum + momentum * step};
	}
};

/// Hamilton's equations. The energy is that of light with energy 1 far away.
PhotonSlope slope_at(const Photon &photon, double a) {
	const Vector3d &x         = photon.position;
	const Vector3d &p         = photon.momentum;
	const Vector3d axis       = Vector3d::UnitZ();
	const double r            = radius_at(x, a);
	const double r2           = r * r;
	const double a2           = a * a;
	const double q            = r2 + a2;
	const double d            = r2 * r2 + a2 * x.z() * x.z();
	const Vector3d r_gradient = (r2 * x + a2 * x.z() * axis) * (r / d);

	const double f = 2.0 * r2 * r / d;
	const Vector3d f_gradient =
		r_gradient * (f * (3.0 / r - 4.0 * r2 * r / d)) -
		axis * (f * 2.0 * a2 * x.z() / d);

	const Vector3d l = (r * x + a * x.cross(axis) + a2 * x.z() / r * axis) / q;
	const double lp  = l.dot(p);
	// Of l.p, at constant p.
	const Vector3d lp_gradient =
		r_gradient * ((x.dot(p) - a2 * x.z() * p.z() / r2 - 2.0 * r * lp) / q) +
		(r * p + a * axis.cross(p) + a2 * p.z() / r * axis) / q;

	const double s = 1.0 + lp;
	return {.position = p - l * (f * s),
			.momentum = f_gradient * (0.5 * s * s) + lp_gradient * (f * s)};
}

/// Of a place outside the horizon, in Boyer-Lindquist coordinates.
double launch_theta(const Vector3d &position) {
	return std::clamp(
		theta_of(position), MIN_THETA, std::numbers::pi - MIN_THETA);
}

/// Covariant momentum in Boyer-Lindquist coordinates, over the energy far away,
/// of the light that leaves an observer at rest along \p direction. Its
/// components are those along theta, phi and r, in that order.
Vector3d launch_momentum(const Vector3d &position, const Vector3d &direction,
						 double a) {
	const double r      = position.norm();
	const double theta  = launch_theta(position);
	const double cosine = std::cos(theta);
	const double sine   = std::sin(theta);
	const double sigma  = Eigen::Vector2d(r, a * cosine).squaredNorm();
	const double delta  = r * r - 2.0 * r + a * a;
	const double rate   = 1.0 - 2.0 * r / sigma; // of clocks at rest, squared
	UNIVERSE_SIMULATION_VERIFY(rate > 0.0 && delta > 0.0,
							   "nothing rests inside the ergosphere");

	const Vector3d local =
		turn_to(theta, phi_of(position)).conjugate() * direction;
	// The observer's rulers and clock, and how the hole drags them.
	const Vector3d rulers(std::sqrt(sigma / rate),
						  std::sqrt(delta) * sine / rate,
						  std::sqrt(sigma / (delta * rate)));
	const Vector3d drag =
		Vector3d::UnitY() * (2.0 * a * r * sine * sine / (sigma * rate));
	return rulers.asDiagonal() * local - drag;
}

/// The light that leaves an observer at rest along \p direction.
Photon launch(const Vector3d &position, const Vector3d &direction, double a) {
	const double r      = position.norm();
	const double theta  = launch_theta(position);
	const double phi    = phi_of(position);
	const double cosine = std::cos(theta);
	const double sine   = std::sin(theta);
	const double delta  = r * r - 2.0 * r + a * a;

	Vector3d momentum = launch_momentum(position, direction, a);
	// In Kerr-Schild coordinates, whose t and phi depend on r.
	momentum += Vector3d::UnitZ() * ((2.0 * r - a * momentum.y()) / delta);

	// The place, and how it changes with the coordinates.
	const Vector3d place(r * sine, a * sine, r * cosine);
	Eigen::Matrix3d change;
	change.col(0) = Vector3d(r * cosine, a * cosine, -r * sine);
	change.col(1) = Vector3d::UnitZ().cross(place);
	change.col(2) = Vector3d(sine, 0.0, cosine);
	momentum      = change.transpose().inverse() * momentum;

	const AngleAxisd turn(phi + phi_offset(r, a), Vector3d::UnitZ());
	return {.position = turn * place, .momentum = turn * momentum};
}

/**
 * Whether light that starts inwards at \p position, outside every light orbit,
 * crosses the horizon.
 *
 * Exact, from what the light conserves (Carter 1968): its angular momentum
 * about the axis and Carter's constant. The speed of u = 1/r, squared, is
 * 1 + first u^2 + 2 second u^3 - third u^4 but for a factor. Where that is 0
 * the light turns back.
 */
bool is_captured(const Vector3d &position, const Vector3d &direction,
				 double a) {
	const Vector3d momentum = launch_momentum(position, direction, a);
	const double theta      = launch_theta(position);
	const double height     = std::cos(theta) * a;
	const double spun       = momentum.y() / std::tan(theta);
	const double about_axis = momentum.y();
	const double carter =
		Eigen::Vector2d(momentum.x(), spun).squaredNorm() - height * height;

	const double first  = a * a - about_axis * about_axis - carter;
	const double second = (about_axis - a) * (about_axis - a) + carter;
	const double third  = a * a * carter;
	if (first >= 0.0) return true; // Never slows down.
	// Where the speed is least.
	const double root =
		std::sqrt(std::max(9.0 * second * second + 8.0 * first * third, 0.0));
	const double u       = -2.0 * first / (3.0 * second + root);
	const double horizon = 1.0 + std::sqrt((1.0 - a) * (1.0 + a));
	return u * horizon >= 1.0 ||
		   1.0 + u * u * (first + u * (2.0 * second - u * third)) > 0.0;
}

/// The result as the caller knows it.
PhotonPath finish(PhotonFate fate, const Photon &photon, double a) {
	const double r         = radius_at(photon.position, a);
	const Vector3d tangent = slope_at(photon, a).position;
	// Inside the horizon phi has no counterpart outside. Leave it as it is.
	const double offset =
		std::atan2(a, r) +
		(fate == PhotonFate::Captured ? 0.0 : phi_offset(r, a));
	const double theta =
		std::acos(std::clamp(photon.position.z() / r, -1.0, 1.0));
	const Quaterniond to_caller = to_axis_z().conjugate();
	const Vector3d position = to_caller *
							  turn_to(theta, phi_of(photon.position) - offset) *
							  Vector3d::UnitZ() * r;
	const Vector3d end_tangent =
		to_caller * AngleAxisd(-offset, Vector3d::UnitZ()) * tangent;
	return {.fate = fate,
			.end = {.position = hole_centre + Vec3(position) * geometric_length,
					.tangent  = Vec3(end_tangent) * mp_units::one}};
}

struct Followed {
	PhotonFate fate;
	Photon end;
};

/// Follow the light for trace_rotating_photon(), whose parameters these are,
/// until it ends or \p stops says so, given both ends of a step.
template <typename Stops>
Followed follow(Spin spin, const Position &position, const Direction &direction,
				Radius escape_radius, double relative_step,
				const Stops &stops) {
	UNIVERSE_SIMULATION_VERIFY(std::abs(to_eigen(direction).norm() - 1.0) <
								   LENGTH_TOLERANCE,
							   "a direction has length 1");
	UNIVERSE_SIMULATION_VERIFY(escape_radius > horizon_radius(spin));
	UNIVERSE_SIMULATION_VERIFY(relative_step > 0.0);
	const double a       = -spin.value();
	const double horizon = in_gravitational_radii(horizon_radius(spin));
	const double escape  = in_gravitational_radii(escape_radius);

	Photon photon = launch(
		to_axis_z() * to_eigen(position), to_axis_z() * to_eigen(direction), a);
	for (int i = 0; i < MAX_STEPS; ++i) {
		const double r = radius_at(photon.position, a);
		if (r <= horizon) return {PhotonFate::Captured, photon};
		const Vector3d tangent = slope_at(photon, a).position;
		if (r >= escape && photon.position.dot(tangent) > 0.0)
			return {PhotonFate::Escaped, photon};
		// Close to a fast hole the tangent gets much longer than 1.
		const double step = relative_step * r / tangent.norm();
		const Photon next = rk4_step(
			photon, step, [a](const Photon &at) { return slope_at(at, a); });
		if (stops(photon.position, next.position))
			return {PhotonFate::Undecided, next};
		photon = next;
	}
	return {PhotonFate::Undecided, photon};
}
} // namespace

PhotonPath trace_rotating_photon(Spin spin, const Position &position,
								 const Direction &direction,
								 Radius escape_radius, double relative_step) {
	const Followed light =
		follow(spin,
			   position,
			   direction,
			   escape_radius,
			   relative_step,
			   [](const Vector3d &, const Vector3d &) { return false; });
	return finish(light.fate, light.end, -spin.value());
}

RingEncounter trace_to_ring(Spin spin, const Position &position,
							const Direction &direction,
							const EquatorialRing &ring, Radius escape_radius,
							double relative_step) {
	UNIVERSE_SIMULATION_VERIFY(ring.inner > horizon_radius(spin) &&
							   ring.outer >= ring.inner &&
							   escape_radius >= ring.outer);
	std::optional<Radius> met;
	const auto meets = [&](const Vector3d &from, const Vector3d &to) {
		if (from.z() == 0.0 || from.z() * to.z() > 0.0) return false;
		// The steps are short, so the way between their ends is about straight.
		const Vector3d crossing =
			from + (to - from) * (from.z() / (from.z() - to.z()));
		const Radius radius =
			radius_at(crossing, spin.value()) * geometric_length;
		if (radius < ring.inner || radius > ring.outer) return false;
		met = radius;
		return true;
	};
	const Followed light =
		follow(spin, position, direction, escape_radius, relative_step, meets);
	return {.met = met, .fate = light.fate};
}

Angle outward_turn(Spin spin, Radius from, Radius to) {
	UNIVERSE_SIMULATION_VERIFY(from > horizon_radius(spin) && to >= from);
	// dphi/dr is a / Delta, which is also what sets the two phi apart.
	const double a = spin.value();
	return (phi_offset(in_gravitational_radii(to), a) -
			phi_offset(in_gravitational_radii(from), a)) *
		   mp_units::si::radian;
}

Angle shadow_width(Spin spin, const Position &position,
				   const Direction &across) {
	UNIVERSE_SIMULATION_VERIFY(
		radius_of(position) > light_orbit_radius(spin, OrbitSense::Retrograde));
	const Vector3d place    = to_axis_z() * to_eigen(position);
	const Vector3d inwards  = -place.normalized();
	const Vector3d sideways = to_axis_z() * to_eigen(across);
	UNIVERSE_SIMULATION_VERIFY(
		std::abs(sideways.norm() - 1.0) < LENGTH_TOLERANCE &&
			std::abs(sideways.dot(inwards)) < LENGTH_TOLERANCE,
		"not across the line of sight");
	const Vector3d axis = inwards.cross(sideways);
	// The angle from the centre to the edge, by halving.
	const auto edge = [&](double sign) {
		double inside  = 0.0;
		double outside = std::numbers::pi / 2.0;
		while (outside - inside > SHADOW_TOLERANCE) {
			const double middle = std::midpoint(inside, outside);
			const Vector3d direction =
				AngleAxisd(sign * middle, axis) * inwards;
			(is_captured(place, direction, -spin.value()) ? inside : outside) =
				middle;
		}
		return outside;
	};
	return (edge(1.0) + edge(-1.0)) * mp_units::si::radian;
}

} // namespace universe_simulation::physics
