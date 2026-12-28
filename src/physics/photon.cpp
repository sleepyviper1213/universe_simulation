#include "photon.hpp"

#include "black_hole.hpp"
#include "core/error/verify.hpp"
#include "runge_kutta.hpp"
#include "units.hpp"
#include "vec3.hpp"

#include <mp-units/framework.h>
#include <mp-units/systems/isq/base_quantities.h>
#include <mp-units/systems/si.h>

#include <algorithm>
#include <cmath>

namespace universe_simulation::physics {
namespace {
constexpr int MAX_STEPS = 100'000;
/// How far from 1 the length of a direction may be: well above rounding.
constexpr double LENGTH_TOLERANCE = 1e-6;

using Area = mp_units::quantity<mp_units::square(gravitational_radius)>;
/// Change of the tangent per unit of the path parameter: how the path bends.
/// Only for a parameter that measures arc length would it be the curvature.
using PathTangentRate = mp_units::quantity<
	PathTangent::reference / path_parameter[gravitational_radius], Vec3>;
static_assert(mp_units::QuantityOf<PathTangentRate,
								   mp_units::inverse(mp_units::isq::length)>);

struct Slope {
	PathTangent tangent;
	PathTangentRate tangent_rate;

	friend Slope operator+(const Slope &a, const Slope &b) {
		return {.tangent      = a.tangent + b.tangent,
				.tangent_rate = a.tangent_rate + b.tangent_rate};
	}

	friend Slope operator*(const Slope &slope, double factor) {
		return {.tangent      = slope.tangent * factor,
				.tangent_rate = slope.tangent_rate * factor};
	}

	[[nodiscard]] PhotonState applied_to(const PhotonState &state,
										 PathParameter step) const {
		return {.position = state.position + tangent * step,
				.tangent  = state.tangent + tangent_rate * step};
	}
};

/// -3 GM/c^2 h^2 x / r^5
PathTangentRate tangent_rate_at(const Position &position, Area h_squared) {
	const auto x         = position - hole_centre;
	const Length r       = norm(x);
	const Area r_squared = r * r;
	return PathTangentRate(x * (-3.0 * gravitational_radius * h_squared /
								(r_squared * r_squared * r)));
}

/// A point on a light path in its own plane, in units where G = c = M = 1.
struct OrbitPoint {
	double u;     ///< 1/r
	double slope; ///< Change of u per radian around the hole.
};

struct OrbitSlope {
	double u;
	double slope;

	friend OrbitSlope operator+(const OrbitSlope &a, const OrbitSlope &b) {
		return {.u = a.u + b.u, .slope = a.slope + b.slope};
	}

	friend OrbitSlope operator*(const OrbitSlope &rate, double factor) {
		return {.u = rate.u * factor, .slope = rate.slope * factor};
	}

	[[nodiscard]] OrbitPoint applied_to(const OrbitPoint &point,
										double angle) const {
		return {.u = point.u + u * angle, .slope = point.slope + slope * angle};
	}
};

/// (E/h)^2, the same all along a path.
double orbit_energy_squared(const OrbitPoint &at) {
	return at.slope * at.slope + at.u * at.u * (1.0 - 2.0 * at.u);
}
} // namespace

PhotonState launch_photon(const Position &position,
						  const Direction &direction) {
	UNIVERSE_SIMULATION_VERIFY(radius_of(position) > HORIZON_RADIUS);
	UNIVERSE_SIMULATION_VERIFY(
		std::abs(norm(direction).numerical_value_in(mp_units::one) - 1.0) <
			LENGTH_TOLERANCE,
		"a direction has length 1");
	const Direction radial       = normalize(position - hole_centre);
	const Direction along_radius = radial * dot(direction, radial);
	// A static observer's rulers agree with the coordinates across the radius
	// but its clock runs slow, which raises the impact parameter it infers.
	const Direction across =
		(direction - along_radius) / clock_rate_at_rest(radius_of(position))
										 .numerical_value_in(mp_units::one);
	return {.position = position,
			.tangent  = PathTangent(along_radius + across)};
}

double energy_squared(const PhotonState &state) {
	const auto x        = state.position - hole_centre;
	const auto &tangent = state.tangent;
	const auto h        = cross(x, tangent);
	const Length r      = norm(x);
	return (dot(tangent, tangent) -
			SCHWARZSCHILD_RADIUS * dot(h, h) / (r * r * r))
		.numerical_value_in(mp_units::one);
}

PhotonState advance_photon(const PhotonState &state, PathParameter step) {
	const auto h         = cross(state.position - hole_centre, state.tangent);
	const Area h_squared = dot(h, h);
	return rk4_step(state, step, [h_squared](const PhotonState &at) {
		return Slope{.tangent      = at.tangent,
					 .tangent_rate = tangent_rate_at(at.position, h_squared)};
	});
}

PhotonPath trace_photon(PhotonState state, Radius escape_radius,
						double relative_step) {
	UNIVERSE_SIMULATION_VERIFY(escape_radius > HORIZON_RADIUS);
	UNIVERSE_SIMULATION_VERIFY(relative_step > 0.0);
	for (int i = 0; i < MAX_STEPS; ++i) {
		const Radius radius = radius_of(state.position);
		if (radius <= HORIZON_RADIUS)
			return {.fate = PhotonFate::Captured, .end = state};
		const bool outwards = dot(state.position - hole_centre, state.tangent) >
							  0.0 * gravitational_radius;
		if (radius >= escape_radius && outwards)
			return {.fate = PhotonFate::Escaped, .end = state};
		state = advance_photon(state, Length(relative_step * radius));
	}
	return {.fate = PhotonFate::Undecided, .end = state};
}

double grazing_energy_drift(Radius observer, const OrbitStep &step) {
	UNIVERSE_SIMULATION_VERIFY(observer > PHOTON_SPHERE_RADIUS);
	UNIVERSE_SIMULATION_VERIFY(step.angle > 0.0 && step.max_change > 0.0);
	const double looking =
		1.01 * shadow_angular_radius(observer).numerical_value_in(
				   mp_units::si::radian);
	const double u = 1.0 / in_gravitational_radii(observer);
	const OrbitPoint start{
		.u = u,
		.slope =
			u * clock_rate_at_rest(observer).numerical_value_in(mp_units::one) /
			std::tan(looking)};

	OrbitPoint point = start;
	for (int i = 0; i < MAX_STEPS && point.u > 0.0; ++i) {
		const double angle =
			step.max_change /
			std::max(std::abs(point.slope), step.max_change / step.angle);
		point = rk4_step(point, angle, [](const OrbitPoint &at) {
			return OrbitSlope{.u     = at.slope,
							  .slope = at.u * (3.0 * at.u - 1.0)};
		});
	}
	return std::abs(
		std::sqrt(orbit_energy_squared(point) / orbit_energy_squared(start)) -
		1.0);
}

} // namespace universe_simulation::physics
