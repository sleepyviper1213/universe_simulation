#include "probe_set.hpp"

#include "core/error/verify.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_orbit.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <mp-units/framework.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace universe_simulation::dynamics {
namespace {
using physics::geometric_time;

constexpr double STEP_TOLERANCE = 1e-10;
/// How close to the time asked for a probe has to get. It keeps its own time,
/// so what is missing does not add up.
constexpr physics::CoordinateTime TIME_TOLERANCE = 1e-9 * geometric_time;

bool is_allowed(const physics::LocalVelocity &velocity) {
	return norm(velocity) <= MAX_SPEED; // false for not-a-number
}

/// One step that ends at most \p left later, far away.
physics::LocalBodyStep step_within(physics::Spin spin,
								   const physics::LocalBodyState &state,
								   physics::ProperTime longest,
								   physics::CoordinateTime left) {
	physics::ProperTime step =
		std::min(longest, physics::ProperTime{left * clock_rate(spin, state)});
	for (;;) {
		const physics::LocalBodyStep done =
			physics::advance_body(spin, state, step, STEP_TOLERANCE);
		if (done.elapsed_far_away <= left + TIME_TOLERANCE) return done;
		// The probe's clock slowed down meanwhile.
		const double ratio =
			(left / done.elapsed_far_away).numerical_value_in(mp_units::one);
		step = done.elapsed * ratio;
	}
}

void advance(physics::Spin spin, Probe &probe, physics::CoordinateTime time) {
	physics::ProperTime longest =
		std::numeric_limits<double>::infinity() * geometric_time;
	while (!probe.captured && time - probe.time > TIME_TOLERANCE) {
		const physics::LocalBodyStep done =
			step_within(spin, probe.state, longest, time - probe.time);
		probe.state = done.state;
		probe.time += done.elapsed_far_away;
		probe.clock += done.elapsed;
		probe.captured =
			radius_of(probe.state.position) <= capture_radius(spin);
		longest = done.next;
	}
}
} // namespace

physics::Radius capture_radius(physics::Spin spin) {
	return 1.001 * horizon_radius(spin);
}

bool can_start(physics::Spin spin, const physics::LocalBodyState &state) {
	const physics::Radius r = radius_of(state.position);
	return r > capture_radius(spin) &&
		   r < std::numeric_limits<double>::infinity() *
				   physics::geometric_length &&
		   is_allowed(state.velocity);
}

void ProbeSet::set_spin(physics::Spin spin) {
	now_.spin = spin;
	for (Probe &probe : now_.probes)
		probe.captured = probe.captured || radius_of(probe.state.position) <=
											   capture_radius(spin);
}

void ProbeSet::add(ProbeId id, const physics::LocalBodyState &state) {
	UNIVERSE_SIMULATION_VERIFY(can_start(now_.spin, state));
	UNIVERSE_SIMULATION_VERIFY(
		!std::ranges::contains(now_.probes, id, &Probe::id));
	now_.probes.push_back({.id = id, .state = state, .time = now_.time});
}

void ProbeSet::remove(ProbeId id) {
	std::erase_if(now_.probes,
				  [id](const Probe &probe) { return probe.id == id; });
}

void ProbeSet::set_velocity(ProbeId id,
							const physics::LocalVelocity &velocity) {
	UNIVERSE_SIMULATION_VERIFY(is_allowed(velocity));
	const auto probe = std::ranges::find(now_.probes, id, &Probe::id);
	if (probe == now_.probes.end() || probe->captured) return;
	probe->state.velocity = velocity;
}

void ProbeSet::boost(ProbeId id, double factor) {
	UNIVERSE_SIMULATION_VERIFY(std::isfinite(factor));
	const auto probe = std::ranges::find(now_.probes, id, &Probe::id);
	if (probe == now_.probes.end()) return;
	const physics::LocalVelocity velocity = probe->state.velocity * factor;
	if (is_allowed(velocity)) set_velocity(id, velocity);
}

void ProbeSet::advance_to(physics::CoordinateTime time) {
	UNIVERSE_SIMULATION_VERIFY(time >= now_.time);
	for (Probe &probe : now_.probes) advance(now_.spin, probe, time);
	now_.time = time;
}

} // namespace universe_simulation::dynamics
