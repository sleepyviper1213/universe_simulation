#include "scene.hpp"

#include "core/error/verify.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/units.hpp"

#include <mp-units/systems/si.h>

namespace universe_simulation::scene {

void Scene::advance(physics::WallTime elapsed) {
	UNIVERSE_SIMULATION_VERIFY(elapsed >= 0.0 * mp_units::si::second);
	if (settings.paused) return;
	const physics::CoordinateTime step = elapsed * settings.time_rate;
	time += step;
	camera_time +=
		physics::clock_rate_at_rest(settings.spin, camera.frame().position) *
		step;
}

} // namespace universe_simulation::scene
