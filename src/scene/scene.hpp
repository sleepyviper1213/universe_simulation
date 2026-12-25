#pragma once

#include "core/error/verify.hpp"
#include "orbit_camera.hpp"
#include "physics/black_hole.hpp"
#include "physics/units.hpp"

#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>

namespace universe_simulation::scene {

/// Simulated time per second of wall clock.
using TimeRate =
	mp_units::quantity<physics::coordinate_time[physics::gravitational_time] /
					   physics::wall_time[mp_units::si::second]>;

/// What the user can change.
struct Settings {
	/// Sets the size in metres and seconds; the picture does not depend on it
	/// (see physics/black_hole.hpp).
	physics::Mass mass                = 10.0 * mp_units::iau::solar_mass;
	physics::Radius disk_outer_radius = 22.0 * physics::gravitational_radius;
	/// Of the hottest ring. Chosen for looks: the disk of a real stellar black
	/// hole shines in X-rays.
	physics::Temperature disk_temperature{4500.0, mp_units::si::kelvin};
	/// Doppler shift, gravitational redshift and the beaming they cause.
	bool relativistic_shift = true;
	TimeRate time_rate =
		15.0 * (physics::gravitational_time / mp_units::si::second);
	double exposure = 0.5;
	/// Vertical.
	mp_units::quantity<mp_units::si::degree> field_of_view =
		50.0 * mp_units::si::degree;
	/// Rendered pixels per screen pixel, along each axis.
	double resolution_scale = 1.0;
	/// Whether the clock stands still.
	bool paused = false;
};

inline constexpr physics::Radius DISK_INNER_RADIUS = physics::ISCO_RADIUS;

/// Everything a frame shows. Knows nothing about how it is drawn.
struct Scene {
	Settings settings;
	OrbitCamera camera;
	/// Since the start, on a clock far away.
	physics::CoordinateTime time = 0.0 * physics::gravitational_time;
	/// Since the start, on a clock the camera carries.
	physics::ProperTime camera_time = 0.0 * physics::gravitational_time;

	/// Let \p elapsed of wall clock pass. \pre It is not negative.
	void advance(physics::WallTime elapsed) {
		UNIVERSE_SIMULATION_VERIFY(elapsed >= 0.0 * mp_units::si::second);
		if (settings.paused) return;
		const physics::CoordinateTime step = elapsed * settings.time_rate;
		time += step;
		camera_time += physics::elapsed_at_rest(camera.distance(), step);
	}
};

} // namespace universe_simulation::scene
