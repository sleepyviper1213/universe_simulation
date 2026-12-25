#include "photon.hpp"

#include "black_hole.hpp"
#include "core/error/verify.hpp"
#include "runge_kutta.hpp"
#include "units.hpp"
#include "vec3.hpp"

#include <mp-units/framework.h>
#include <mp-units/systems/si.h>

#include <algorithm>
#include <cmath>

namespace universe_simulation::physics {
namespace {
constexpr int MAX_STEPS = 100'000;
/// How far from 1 the length of a direction may be: well above rounding.
constexpr double LENGTH_TOLERANCE = 1e-6;

using Area = mp_units::quantity<mp_units::square(gravitational_radius)>;
using PathAcceleration = mp_units::quantity<
	PathVelocity::reference / path_parameter[gravitational_radius], Vec3>;

struct Slope {
	PathVelocity velocity;
	PathAcceleration acceleration;

	friend Slope operator+(const Slope &a, const Slope &b) {
		return {.velocity     = a.velocity + b.velocity,
				.acceleration = a.acceleration + b.acceleration};
	}

	friend Slope operator*(const Slope &slope, double factor) {
		return {.velocity     = slope.velocity * factor,
				.acceleration = slope.acceleration * factor};
	}

	[[nodiscard]] PhotonState applied_to(const PhotonState &state,
										 PathParameter step) const {
		return {.position = state.position + velocity * step,
				.velocity = state.velocity + acceleration * step};
	}
};

/// -3 GM/c^2 h^2 x / r^5
PathAcceleration acceleration(const Position &position, Area h_squared) {
	const auto x         = position - hole_centre;
	const Length r       = norm(x);
	const Area r_squared = r * r;
	return PathAcceleration(x * (-3.0 * gravitational_radius * h_squared /
								 (r_squared * r_squared * r)));
}
} // namespace

double RelativeStep::at(Radius radius) const {
	return std::clamp(
		growth * in_gravitational_radii(radius), near_hole, far_away);
}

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
			.velocity = PathVelocity(along_radius + across)};
}

double energy_squared(const PhotonState &state) {
	const auto x   = state.position - hole_centre;
	const auto &v  = state.velocity;
	const auto h   = cross(x, v);
	const Length r = norm(x);
	return (dot(v, v) - 2.0 * gravitational_radius * dot(h, h) / (r * r * r))
		.numerical_value_in(mp_units::one);
}

PhotonState advance_photon(const PhotonState &state, PathParameter step) {
	const auto h         = cross(state.position - hole_centre, state.velocity);
	const Area h_squared = dot(h, h);
	return rk4_step(state, step, [h_squared](const PhotonState &at) {
		return Slope{.velocity     = at.velocity,
					 .acceleration = acceleration(at.position, h_squared)};
	});
}

PhotonPath trace_photon(PhotonState state, Radius escape_radius,
						const RelativeStep &relative_step) {
	UNIVERSE_SIMULATION_VERIFY(escape_radius > HORIZON_RADIUS);
	UNIVERSE_SIMULATION_VERIFY(relative_step.near_hole > 0.0);
	UNIVERSE_SIMULATION_VERIFY(relative_step.far_away >=
							   relative_step.near_hole);
	for (int i = 0; i < MAX_STEPS; ++i) {
		const Radius radius = radius_of(state.position);
		if (radius <= HORIZON_RADIUS)
			return {.fate = PhotonFate::Captured, .end = state};
		const bool outwards = dot(state.position - hole_centre,
								  state.velocity) > 0.0 * gravitational_radius;
		if (radius >= escape_radius && outwards)
			return {.fate = PhotonFate::Escaped, .end = state};
		state =
			advance_photon(state, Length(relative_step.at(radius) * radius));
	}
	return {.fate = PhotonFate::Undecided, .end = state};
}

double grazing_energy_drift(Radius observer,
							const RelativeStep &relative_step) {
	UNIVERSE_SIMULATION_VERIFY(observer > PHOTON_SPHERE_RADIUS);
	const double angle =
		1.01 * shadow_angular_radius(observer).numerical_value_in(
				   mp_units::si::radian);
	const PhotonState start =
		launch_photon(position_at(observer, make_direction(0.0, 0.0, 1.0)),
					  make_direction(std::sin(angle), 0.0, -std::cos(angle)));
	const PhotonPath path =
		trace_photon(start, Length(2.0 * observer), relative_step);
	return std::abs(
		std::sqrt(energy_squared(path.end) / energy_squared(start)) - 1.0);
}

} // namespace universe_simulation::physics
