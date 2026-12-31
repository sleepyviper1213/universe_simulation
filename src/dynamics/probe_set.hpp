#pragma once

#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_orbit.hpp"
#include "physics/units.hpp"

#include <cstdint>
#include <vector>

/**
 * \file
 * \brief Probes that fall freely around a black hole, which may rotate.
 *
 * They do not pull on each other or on the hole, so their own mass does not
 * matter. Neither does that of the hole: it only sets how many metres and
 * seconds a unit is (physics/black_hole.hpp), so another one needs no step to
 * be done again.
 */
namespace universe_simulation::dynamics {

enum class ProbeId : std::uint32_t {};

/// Where a probe counts as captured. Seen from far away it never crosses the
/// horizon: it only creeps closer, ever fainter, so its steps would not end.
physics::Radius capture_radius(physics::Spin spin);

/// The fastest a probe may be sent off, far beyond what any orbit needs.
inline constexpr mp_units::quantity MAX_SPEED =
	1000.0 * (physics::geometric_length / physics::geometric_time);

struct Probe {
	ProbeId id{};
	physics::LocalBodyState state;
	/// Far away, when it is at `state`. Stops at the capture.
	physics::CoordinateTime time = 0.0 * physics::geometric_time;
	/// Since the probe was added, on a clock it carries.
	physics::ProperTime clock = 0.0 * physics::geometric_time;
	bool captured             = false;
};

/// Every probe at one time.
struct ProbeSnapshot {
	/// Of the hole. The state of a probe that is not captured is outside its
	/// horizon; one captured earlier, at another spin, may be inside.
	physics::Spin spin;
	physics::CoordinateTime time = 0.0 * physics::geometric_time;
	std::vector<Probe> probes; ///< In the order they were added.
};

/// Whether a probe can start like this: outside capture_radius() and no
/// faster than MAX_SPEED.
bool can_start(physics::Spin spin, const physics::LocalBodyState &state);

/// Steps the probes, on the thread that calls it. See ProbeThread for one that
/// does not hold up its caller.
class ProbeSet {
public:
	/// \param spin Of the hole.
	explicit ProbeSet(physics::Spin spin) : now_{.spin = spin, .probes = {}} {}

	/// Change the spin of the hole. Every probe keeps its place and its
	/// velocity for the local observer, unless the horizon has grown over it:
	/// then it is captured.
	void set_spin(physics::Spin spin);

	/// \pre can_start(), and no other probe has this \p id.
	void add(ProbeId id, const physics::LocalBodyState &state);

	/// Does nothing if there is no such probe.
	void remove(ProbeId id);

	/// Give a probe another velocity where it is now. Does nothing if there is
	/// no such probe, or the hole has captured it.
	/// \pre \p velocity is no faster than MAX_SPEED.
	void set_velocity(ProbeId id, const physics::LocalVelocity &velocity);

	/// Multiply the velocity of a probe by \p factor where it is now. Does
	/// nothing if there is no such probe, the hole has captured it, or it would
	/// get faster than MAX_SPEED.
	/// \pre \p factor is finite.
	void boost(ProbeId id, double factor);

	/// Move every probe on to \p time. \pre It is not in the past.
	void advance_to(physics::CoordinateTime time);

	[[nodiscard]] const ProbeSnapshot &now() const { return now_; }

private:
	ProbeSnapshot now_;
};

} // namespace universe_simulation::dynamics
