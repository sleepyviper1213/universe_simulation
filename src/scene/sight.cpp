#include "sight.hpp"

#include "orbit_camera.hpp"
#include "physics/photon.hpp"
#include "physics/rotating_photon.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"
#include "scene.hpp"

#include <mp-units/framework.h>
#include <mp-units/systems/si.h>

#include <algorithm>
#include <cmath>

namespace universe_simulation::scene {
namespace {
/// Outside every orbit of light: what moves outwards here escapes.
constexpr physics::Radius CLEAR = 10.0 * physics::geometric_length;
/// As a fraction of the radius. Far less than a pixel off.
constexpr double RELATIVE_STEP = 0.02;
} // namespace

Sight sight_at(const Scene &scene, const PicturePoint &point) {
	const Settings &settings = scene.settings;
	const CameraFrame camera = scene.camera.frame();
	const double half_height =
		std::tan((settings.field_of_view / 2.0)
					 .numerical_value_in(mp_units::si::radian));
	// As view_direction() in render/shaders/black_hole.metal.
	const physics::Direction direction{
		physics::Vec3(
			(physics::to_eigen(camera.forward) +
			 half_height * (point.right * physics::to_eigen(camera.right) +
							point.up * physics::to_eigen(camera.up)))
				.normalized()),
		mp_units::one};

	const physics::EquatorialRing disk{
		.inner = settings.disk_inner_radius(),
		.outer =
			std::max(settings.disk_outer_radius, settings.disk_inner_radius())};
	const physics::RingEncounter light =
		physics::trace_to_ring(settings.spin,
							   camera.position,
							   direction,
							   disk,
							   std::max(CLEAR, disk.outer),
							   RELATIVE_STEP);
	if (light.met)
		return {.kind = Sight::Kind::Disk, .disk_radius = *light.met};
	return {.kind = light.fate == physics::PhotonFate::Escaped
						? Sight::Kind::Sky
						: Sight::Kind::Shadow};
}

} // namespace universe_simulation::scene
