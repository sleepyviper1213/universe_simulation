#include "frame_uniforms.hpp"

#include "physics/rotating_black_hole.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"
#include "scene/orbit_camera.hpp"
#include "scene/scene.hpp"
#include "shader_types.h"

#include <mp-units/systems/si.h>

#include <cmath>
#include <cstring>

namespace universe_simulation::render {
namespace {
Float4 pack(const physics::Vec3 &v, double w = 0.0) {
	return {.x = static_cast<float>(v.x()),
			.y = static_cast<float>(v.y()),
			.z = static_cast<float>(v.z()),
			.w = static_cast<float>(w)};
}

Float4 pack(const physics::Direction &v) {
	return pack(v.numerical_value_in(mp_units::one));
}

/// Without what only changes how the disk looks, or how bright it all is.
FrameUniforms paths_only(FrameUniforms uniforms) {
	uniforms.disk.z = 0.0F; // temperature
	uniforms.disk.w = 0.0F; // turbulence phase
	uniforms.look.x = 0.0F; // exposure
	uniforms.look.y = 0.0F; // relativistic shift
	return uniforms;
}
} // namespace

FrameUniforms make_frame_uniforms(const scene::Scene &scene) {
	const scene::Settings &settings = scene.settings;
	const scene::CameraFrame camera = scene.camera.frame();
	const double half_field =
		(settings.field_of_view / 2.0).numerical_value_in(mp_units::si::radian);
	// Reduced here, in double precision, while the time can still be large.
	const double phase =
		std::fmod(scene.time.numerical_value_in(physics::geometric_time) /
					  double{TURBULENCE_PERIOD},
				  double{TURBULENCE_CYCLES});

	return {
		.camera_position =
			pack((camera.position - physics::hole_centre)
					 .numerical_value_in(physics::geometric_length),
				 std::tan(half_field)),
		.camera_right   = pack(camera.right),
		.camera_up      = pack(camera.up),
		.camera_forward = pack(camera.forward),
		.disk           = pack(
			physics::Vec3{
				physics::in_gravitational_radii(settings.disk_inner_radius()),
				physics::in_gravitational_radii(settings.disk_outer_radius),
				settings.disk_temperature.numerical_value_in(
					mp_units::si::kelvin)},
			phase),
		.look = pack(
			{settings.exposure,
			 settings.relativistic_shift ? 1.0 : 0.0,
			 settings.spin.value()},
			1.0 / physics::in_gravitational_radii(physics::light_orbit_radius(
					  settings.spin, physics::OrbitSense::Prograde))),
	};
}

bool same_picture(const FrameUniforms &a, const FrameUniforms &b) {
	// Nothing but floats, without padding.
	return std::memcmp(&a, &b, sizeof a) == 0;
}

bool same_paths(const FrameUniforms &a, const FrameUniforms &b) {
	return same_picture(paths_only(a), paths_only(b));
}

} // namespace universe_simulation::render
