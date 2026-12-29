#pragma once

#include "orbit_camera.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/units.hpp"

#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>

namespace universe_simulation::scene {

/// Simulated time per second of wall clock.
using TimeRate =
	mp_units::quantity<physics::coordinate_time[physics::geometric_time] /
					   physics::wall_time[mp_units::si::second]>;

/// What the user can change.
struct Settings {
	/// Sets the size in metres and seconds; the picture does not depend on it
	/// (see physics/black_hole.hpp).
	physics::Mass mass = 10.0 * mp_units::iau::solar_mass;
	/// The axis is that of the disk, and both turn the same way.
	physics::Spin spin{0.0};
	physics::Radius disk_outer_radius = 22.0 * physics::geometric_length;
	/// Of the hottest ring if the hole did not rotate. With spin the disk gets
	/// closer in and hotter there, and gives off as much light in all. Chosen
	/// for looks: the disk of a real stellar black hole shines in X-rays.
	physics::Temperature disk_temperature{4500.0, mp_units::si::kelvin};
	/// Doppler shift, gravitational redshift and the beaming they cause.
	bool relativistic_shift = true;
	TimeRate time_rate =
		15.0 * (physics::geometric_time / mp_units::si::second);
	double exposure = 0.5;
	/// Vertical.
	mp_units::quantity<mp_units::si::degree> field_of_view =
		50.0 * mp_units::si::degree;
	/// Rendered pixels per screen pixel, along each axis, at most: AutoScale
	/// chooses how many it is.
	double max_render_scale = 1.0;
	/// Whether the clock stands still.
	bool paused = false;

	/// The disk ends where orbits stop being stable.
	[[nodiscard]] physics::Radius disk_inner_radius() const {
		return physics::isco_radius(spin, physics::OrbitSense::Prograde);
	}

	friend bool operator==(const Settings &, const Settings &) = default;
};

/// Everything a frame shows. Knows nothing about how it is drawn.
struct Scene {
	Settings settings;
	OrbitCamera camera;
	/// Since the start, on a clock far away.
	physics::CoordinateTime time = 0.0 * physics::geometric_time;
	/// Since the start, on a clock the camera carries.
	physics::ProperTime camera_time = 0.0 * physics::geometric_time;

	/// Let \p elapsed of wall clock pass. \pre It is not negative.
	void advance(physics::WallTime elapsed);
};

} // namespace universe_simulation::scene
