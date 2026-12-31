#pragma once

#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_orbit.hpp"
#include "physics/units.hpp"
#include "probe_set.hpp"

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace universe_simulation::dynamics {

/**
 * \brief Moves probes on a thread of its own.
 *
 * No call but the destructor waits for a step: changes are queued, and latest()
 * gives what was finished last. So whoever draws the probes is never held up by
 * them. If they take longer than there is time for, they fall behind the clock
 * instead, and ProbeSnapshot::time says how far.
 *
 * Any thread may call it. Changes happen in the order of the calls, at the time
 * the probes have got to by then.
 */
class ProbeThread {
public:
	/// \param spin Of the hole.
	explicit ProbeThread(physics::Spin spin);
	/// Waits for the steps under way, which cover a short time only.
	~ProbeThread();
	ProbeThread(const ProbeThread &)            = delete;
	ProbeThread &operator=(const ProbeThread &) = delete;
	ProbeThread(ProbeThread &&)                 = delete;
	ProbeThread &operator=(ProbeThread &&)      = delete;

	/// See ProbeSet::set_spin().
	void set_spin(physics::Spin spin);

	/// \pre can_start(), at the spin set last.
	ProbeId add(const physics::LocalBodyState &state);

	/// See ProbeSet::remove().
	void remove(ProbeId id);

	/// See ProbeSet::set_velocity().
	void set_velocity(ProbeId id, const physics::LocalVelocity &velocity);

	/// See ProbeSet::boost().
	void boost(ProbeId id, double factor);

	/// Let the probes move on to \p time, that of the scene.
	/// \pre It is not before the last one asked for since the last reset().
	void advance_to(physics::CoordinateTime time);

	/// Remove every probe and set the clock back to 0. The hole stays.
	void reset();

	/// Never null. May be from before the last changes, even a reset().
	[[nodiscard]] std::shared_ptr<const ProbeSnapshot> latest() const;

private:
	using Change = std::function<void(ProbeSet &)>;

	void push(Change change);
	void run();

	/// Guards what follows, up to the thread. Held only to hand things over,
	/// never during a step.
	mutable std::mutex mutex_;
	std::condition_variable wake_;
	std::vector<Change> changes_;
	physics::CoordinateTime goal_ = 0.0 * physics::geometric_time;
	physics::Spin spin_; ///< Set last. The probes may not be there yet.
	std::uint32_t next_id_ = 0;
	bool stopping_         = false;
	std::shared_ptr<const ProbeSnapshot> latest_;

	std::thread thread_; ///< Last: it uses all of the above.
};

} // namespace universe_simulation::dynamics
