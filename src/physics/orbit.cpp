#include "orbit.hpp"

#include "black_hole.hpp"
#include "core/error/verify.hpp"
#include "runge_kutta.hpp"
#include "units.hpp"
#include "vec3.hpp"

#include <mp-units/framework.h>
#include <mp-units/math.h>
#include <mp-units/systems/si.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace universe_simulation::physics {
namespace {
using mp_units::one;
using mp_units::square;
using mp_units::si::si2019::speed_of_light_in_vacuum;

constexpr int MAX_STEPS = 1'000'000;

/// When a body crosses the horizon, on a clock far away.
constexpr CoordinateTime NEVER =
	std::numeric_limits<double>::infinity() * geometric_time;

/// What makes GM/c^2 the gravitational radius.
constexpr auto GM = 1.0 * (geometric_length * square(speed_of_light_in_vacuum));

/// Change of the velocity per proper time. Not what relativity calls proper
/// acceleration: that is what a body feels, which in free fall is nothing.
using OrbitAcceleration =
	mp_units::quantity<ProperVelocity::reference / proper_time[geometric_time],
					   Vec3>;

struct Slope {
	ProperVelocity velocity;
	OrbitAcceleration acceleration;
	FarAwayRate far_away_rate = 0.0;

	friend Slope operator+(const Slope &a, const Slope &b) {
		return {.velocity      = a.velocity + b.velocity,
				.acceleration  = a.acceleration + b.acceleration,
				.far_away_rate = a.far_away_rate + b.far_away_rate};
	}

	friend Slope operator*(const Slope &slope, double factor) {
		return {.velocity      = slope.velocity * factor,
				.acceleration  = slope.acceleration * factor,
				.far_away_rate = slope.far_away_rate * factor};
	}

	[[nodiscard]] BodyState applied_to(const BodyState &state,
									   ProperTime dt) const {
		return {.position = state.position + velocity * dt,
				.velocity = state.velocity + acceleration * dt};
	}
};

/// From the conserved energy: E = (1 - 2 GM/(c^2 r)) dt/dtau.
FarAwayRate far_away_rate(Radius r, double energy) {
	return energy / (1.0 - (SCHWARZSCHILD_RADIUS / r).numerical_value_in(one));
}

/// Of a body with the conserved \p energy.
Slope slope_at(const BodyState &state, double energy) {
	const auto x   = state.position - hole_centre;
	const auto &v  = state.velocity;
	const Length r = norm(x);
	const auto h   = cross(x, v);
	const auto relativistic =
		3.0 * squared_norm(h) / square(speed_of_light_in_vacuum);
	const auto over_r_squared = 1.0 / mp_units::pow<2>(r);
	const auto pull =
		GM * over_r_squared / r * (1.0 + relativistic * over_r_squared);
	return {.velocity      = v,
			.acceleration  = OrbitAcceleration(-(x * pull)),
			.far_away_rate = far_away_rate(r, energy)};
}

/// Size of an error in the state, relative to the distance and orbital speed.
/// \param clock_error Relative error of the body's clock.
double relative_error(const BodyState &state, const Slope &error,
					  double clock_error, ProperTime dt) {
	const Length r           = radius_of(state.position);
	const auto orbital_speed = sqrt(GM / r);
	return (norm(error.velocity) * dt / r).numerical_value_in(one) +
		   (norm(error.acceleration) * dt /
			(norm(state.velocity) + orbital_speed))
			   .numerical_value_in(one) +
		   std::abs(clock_error *
					(dt * orbital_speed / r).numerical_value_in(one));
}

/// Starting on the x axis, moving along -z: counter-clockwise seen from +y, the
/// way the disk turns.
BodyState at_turning_point(Radius radius, double angular_momentum) {
	const double r = in_gravitational_radii(radius);
	return {.position = position_at(radius, make_direction(1.0, 0.0, 0.0)),
			.velocity = Vec3(0.0, 0.0, -angular_momentum / r) *
						(geometric_length / geometric_time)};
}
} // namespace

BodyState circular_orbit(Radius radius) {
	UNIVERSE_SIMULATION_VERIFY(radius > PHOTON_SPHERE_RADIUS,
							   "no circular orbits this close in");
	const double r = in_gravitational_radii(radius);
	return at_turning_point(radius, r / std::sqrt(r - 3.0));
}

bool bound_orbit_exists(Radius periapsis, Radius apoapsis) {
	// The squared energy (1 - 2/r)(1 + h^2/r^2) is the same at both ends, and
	// at a third distance, 1/r = 1/2 - near - far. The body only turns round at
	// periapsis if that one lies closer in.
	const double near = 1.0 / in_gravitational_radii(periapsis);
	const double far  = 1.0 / in_gravitational_radii(apoapsis);
	return HORIZON_RADIUS < periapsis && periapsis < apoapsis &&
		   2.0 * near + far < 0.5;
}

BodyState bound_orbit(Radius periapsis, Radius apoapsis) {
	UNIVERSE_SIMULATION_VERIFY(bound_orbit_exists(periapsis, apoapsis));
	const double near = 1.0 / in_gravitational_radii(periapsis);
	const double far  = 1.0 / in_gravitational_radii(apoapsis);
	// From the squared energy being the same at both ends.
	const double h_squared =
		2.0 * (near - far) /
		(near * near * (1.0 - 2.0 * near) - far * far * (1.0 - 2.0 * far));
	return at_turning_point(periapsis, std::sqrt(h_squared));
}

double specific_energy(const BodyState &state) {
	const auto x   = state.position - hole_centre;
	const auto &v  = state.velocity;
	const Length r = norm(x);
	const auto h   = cross(x, v);
	const auto excess =
		squared_norm(v) - 2.0 * GM / r *
							  (1.0 + squared_norm(h) / mp_units::pow<2>(r) /
										 square(speed_of_light_in_vacuum));
	return std::sqrt(
		1.0 + excess.numerical_value_in(square(speed_of_light_in_vacuum)));
}

ClockRate clock_rate(const BodyState &state) {
	UNIVERSE_SIMULATION_VERIFY(radius_of(state.position) > HORIZON_RADIUS);
	return 1.0 /
		   far_away_rate(radius_of(state.position), specific_energy(state));
}

double redshift_outwards(const BodyState &state) {
	const Radius r = radius_of(state.position);
	UNIVERSE_SIMULATION_VERIFY(r > HORIZON_RADIUS);
	const double outwards =
		(dot(state.position - hole_centre, state.velocity) / r)
			.numerical_value_in(speed_of_light_in_vacuum);
	return (specific_energy(state) - outwards) /
			   (1.0 - (SCHWARZSCHILD_RADIUS / r).numerical_value_in(one)) -
		   1.0;
}

TidalGradient tidal_stretch(const BodyState &state) {
	const auto x   = state.position - hole_centre;
	const Length r = norm(x);
	const auto h   = cross(x, state.velocity);
	// The largest eigenvalue of the tidal tensor (Marck 1983).
	return GM / mp_units::pow<3>(r) *
		   (2.0 + 3.0 * squared_norm(h) / mp_units::pow<2>(r) /
					  square(speed_of_light_in_vacuum));
}

BodyStep advance_body(const BodyState &state, ProperTime step,
					  double tolerance) {
	const double energy = specific_energy(state);
	UNIVERSE_SIMULATION_VERIFY(radius_of(state.position) > HORIZON_RADIUS);
	UNIVERSE_SIMULATION_VERIFY(std::isfinite(energy));
	UNIVERSE_SIMULATION_VERIFY(step > 0.0 * geometric_time);
	UNIVERSE_SIMULATION_VERIFY(tolerance > 0.0);
	const auto slope = [energy](const BodyState &at) {
		return slope_at(at, energy);
	};
	const Slope first = slope(state);

	for (ProperTime dt = step;;) {
		const auto [mean, off] = rkf45_slopes(state, first, dt, slope);
		const BodyState end    = mean.applied_to(state, dt);
		const bool outside     = radius_of(end.position) > HORIZON_RADIUS;
		// As an error of the body's own time: far away it would grow without
		// bound at the horizon, and no step would ever get across.
		const double clock_error =
			outside ? (off.far_away_rate / first.far_away_rate)
						  .numerical_value_in(one)
					: 0.0;

		const double error    = relative_error(state, off, clock_error, dt);
		const ProperTime next = dt * rkf45_step_change(error, tolerance);
		if (error <= tolerance)
			return {.state   = end,
					.elapsed = dt,
					.elapsed_far_away =
						outside ? mean.far_away_rate * dt : NEVER,
					.next = next};
		dt = next;
		UNIVERSE_SIMULATION_VERIFY(dt > 0.0 * geometric_time,
								   "no step is short enough");
	}
}

BodyPath follow_body(BodyState state, ProperTime duration, double tolerance) {
	UNIVERSE_SIMULATION_VERIFY(duration >= 0.0 * geometric_time);
	BodyPath path{.end = state};
	ProperTime step = 1.0 * geometric_time;
	for (int i = 0; i < MAX_STEPS; ++i) {
		if (radius_of(path.end.position) <= HORIZON_RADIUS) {
			path.fate = BodyFate::Captured;
			return path;
		}
		const ProperTime left = duration - path.elapsed;
		if (left <= 0.0 * geometric_time) {
			path.fate = BodyFate::Falling;
			return path;
		}
		const BodyStep done =
			advance_body(path.end, std::min(step, left), tolerance);
		path.end = done.state;
		path.elapsed += done.elapsed;
		path.elapsed_far_away += done.elapsed_far_away;
		step = done.next;
	}
	return path;
}

} // namespace universe_simulation::physics
