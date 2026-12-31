#include "probe_thread.hpp"

#include "core/error/verify.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_orbit.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"
#include "probe_set.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace universe_simulation::dynamics {
namespace {
/// The probes move on by at most this much between two looks at the queue.
constexpr physics::CoordinateTime MAX_ADVANCE = 10.0 * physics::geometric_time;
} // namespace

ProbeThread::ProbeThread(physics::Spin spin)
	: spin_(spin),
	  latest_(std::make_shared<const ProbeSnapshot>(
		  ProbeSnapshot{.spin = spin, .probes = {}})),
	  thread_([this] { run(); }) {}

ProbeThread::~ProbeThread() {
	{
		const std::scoped_lock lock(mutex_);
		stopping_ = true;
	}
	wake_.notify_one();
	thread_.join();
}

void ProbeThread::set_spin(physics::Spin spin) {
	{
		const std::scoped_lock lock(mutex_);
		spin_ = spin;
		changes_.emplace_back(
			[spin](ProbeSet &probes) { probes.set_spin(spin); });
	}
	wake_.notify_one();
}

ProbeId ProbeThread::add(const physics::LocalBodyState &state) {
	ProbeId id{};
	{
		const std::scoped_lock lock(mutex_);
		// Here, where the caller can still be seen.
		UNIVERSE_SIMULATION_VERIFY(can_start(spin_, state));
		id = ProbeId{next_id_++};
		changes_.emplace_back(
			[id, state](ProbeSet &probes) { probes.add(id, state); });
	}
	wake_.notify_one();
	return id;
}

void ProbeThread::remove(ProbeId id) {
	push([id](ProbeSet &probes) { probes.remove(id); });
}

void ProbeThread::set_velocity(ProbeId id,
							   const physics::LocalVelocity &velocity) {
	UNIVERSE_SIMULATION_VERIFY(norm(velocity) <= MAX_SPEED);
	push([id, velocity](ProbeSet &probes) {
		probes.set_velocity(id, velocity);
	});
}

void ProbeThread::boost(ProbeId id, double factor) {
	UNIVERSE_SIMULATION_VERIFY(std::isfinite(factor));
	push([id, factor](ProbeSet &probes) { probes.boost(id, factor); });
}

void ProbeThread::advance_to(physics::CoordinateTime time) {
	{
		const std::scoped_lock lock(mutex_);
		UNIVERSE_SIMULATION_VERIFY(time >= goal_);
		goal_ = time;
	}
	wake_.notify_one();
}

void ProbeThread::reset() {
	{
		const std::scoped_lock lock(mutex_);
		changes_.clear();
		changes_.emplace_back(
			[spin = spin_](ProbeSet &probes) { probes = ProbeSet(spin); });
		goal_ = 0.0 * physics::geometric_time;
	}
	wake_.notify_one();
}

std::shared_ptr<const ProbeSnapshot> ProbeThread::latest() const {
	const std::scoped_lock lock(mutex_);
	return latest_;
}

void ProbeThread::push(Change change) {
	{
		const std::scoped_lock lock(mutex_);
		changes_.push_back(std::move(change));
	}
	wake_.notify_one();
}

void ProbeThread::run() {
	ProbeSet probes(latest()->spin);
	for (;;) {
		std::vector<Change> changes;
		physics::CoordinateTime goal = 0.0 * physics::geometric_time;
		{
			std::unique_lock lock(mutex_);
			wake_.wait(lock, [&] {
				return stopping_ || !changes_.empty() ||
					   goal_ > probes.now().time;
			});
			if (stopping_) return;
			changes.swap(changes_);
			goal = goal_;
		}
		for (const Change &change : changes) change(probes);
		probes.advance_to(std::min(goal, probes.now().time + MAX_ADVANCE));

		auto snapshot = std::make_shared<const ProbeSnapshot>(probes.now());
		// Swapped, so that the old one is freed after the lock.
		const std::scoped_lock lock(mutex_);
		latest_.swap(snapshot);
	}
}

} // namespace universe_simulation::dynamics
