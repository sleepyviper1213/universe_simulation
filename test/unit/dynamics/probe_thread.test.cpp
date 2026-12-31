#include "dynamics/probe_thread.hpp"

#include "dynamics/probe_set.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_orbit.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <memory>
#include <thread>

namespace physics = universe_simulation::physics;
using physics::geometric_length;
using physics::geometric_time;
using universe_simulation::dynamics::ProbeSet;
using universe_simulation::dynamics::ProbeSnapshot;
using universe_simulation::dynamics::ProbeThread;

namespace {
const physics::Spin NONE{0.0};

/// The way the hole rotates.
physics::LocalBodyState circular_orbit(physics::Radius radius,
									   physics::Spin spin = NONE) {
	return physics::circular_orbit(spin, physics::OrbitSense::Prograde, radius);
}

/// The first snapshot that \p accept takes. Null if none comes for a minute,
/// which only a hang explains.
template <typename Accept>
std::shared_ptr<const ProbeSnapshot> wait_for(const ProbeThread &thread,
											  const Accept &accept) {
	const auto deadline =
		std::chrono::steady_clock::now() + std::chrono::minutes{1};
	while (std::chrono::steady_clock::now() < deadline) {
		if (auto snapshot = thread.latest(); accept(*snapshot)) return snapshot;
		std::this_thread::sleep_for(std::chrono::milliseconds{1});
	}
	return nullptr;
}

auto reached(double time) {
	return [time](const ProbeSnapshot &snapshot) {
		return snapshot.time >= time * geometric_time;
	};
}
} // namespace

TEST_CASE("The thread moves probes as the set does", "[probe]") {
	const auto start = circular_orbit(10.0 * geometric_length);
	ProbeThread thread(NONE);
	const auto id = thread.add(start);
	thread.advance_to(95.0 * geometric_time);
	const auto snapshot = wait_for(thread, reached(95.0));
	REQUIRE(snapshot != nullptr);
	REQUIRE(snapshot->probes.size() == 1);
	CHECK(snapshot->probes[0].id == id);

	ProbeSet probes(NONE);
	probes.add(id, start);
	probes.advance_to(95.0 * geometric_time);
	CHECK(norm(snapshot->probes[0].state.position -
			   probes.now().probes.at(0).state.position) <
		  1e-6 * geometric_length);
}

TEST_CASE("Nobody waits for the probes", "[probe]") {
	ProbeThread thread(NONE);
	for (int i = 0; i < 50; ++i)
		thread.add(circular_orbit((7.0 + i) * geometric_length));
	const auto id = thread.add(circular_orbit(8.0 * geometric_length));
	// Hours of work. If any call waited for it, this test would not end.
	thread.advance_to(1e9 * geometric_time);
	CHECK(thread.latest()->time < 1e9 * geometric_time);

	// Changes get in meanwhile.
	thread.remove(id);
	CHECK(wait_for(thread, [](const ProbeSnapshot &snapshot) {
			  return snapshot.probes.size() == 50 &&
					 snapshot.time > 0.0 * geometric_time;
		  }) != nullptr);
	const auto kept = thread.latest();
	const auto time = kept->time;
	CHECK(wait_for(thread, [time](const ProbeSnapshot &snapshot) {
			  return snapshot.time > time;
		  }) != nullptr);
	CHECK(kept->time == time); // A snapshot in use stays as it is.
}

TEST_CASE("Another velocity reaches the thread", "[probe]") {
	ProbeThread thread(NONE);
	const auto id = thread.add(circular_orbit(10.0 * geometric_length));
	thread.set_velocity(
		id, physics::Vec3(2.0, 0.0, 0.0) * (geometric_length / geometric_time));
	thread.advance_to(200.0 * geometric_time);
	const auto snapshot = wait_for(thread, reached(200.0));
	REQUIRE(snapshot != nullptr);
	CHECK(radius_of(snapshot->probes.at(0).state.position) >
		  100.0 * geometric_length);
}

TEST_CASE("A reset takes the probes and the time away", "[probe]") {
	ProbeThread thread(NONE);
	thread.add(circular_orbit(10.0 * geometric_length));
	thread.advance_to(50.0 * geometric_time);
	REQUIRE(wait_for(thread, reached(50.0)) != nullptr);
	thread.reset();
	thread.advance_to(1.0 * geometric_time); // earlier than before
	const auto snapshot = wait_for(thread, [](const ProbeSnapshot &now) {
		return now.time == 1.0 * geometric_time;
	});
	REQUIRE(snapshot != nullptr);
	CHECK(snapshot->probes.empty());
}

TEST_CASE("Another spin reaches the thread, and outlives a reset", "[probe]") {
	const physics::Spin fast{0.998};
	ProbeThread thread(NONE);
	thread.set_spin(fast);
	// Only a fast hole has an orbit there.
	thread.add(circular_orbit(1.4 * geometric_length, fast));
	thread.advance_to(20.0 * geometric_time);
	const auto snapshot = wait_for(thread, reached(20.0));
	REQUIRE(snapshot != nullptr);
	CHECK(snapshot->spin == fast);
	CHECK_FALSE(snapshot->probes.at(0).captured);
	thread.reset();
	const auto later = wait_for(
		thread, [](const ProbeSnapshot &now) { return now.probes.empty(); });
	REQUIRE(later != nullptr);
	CHECK(later->spin == fast);
}
