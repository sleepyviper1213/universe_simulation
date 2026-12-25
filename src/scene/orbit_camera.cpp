#include "orbit_camera.hpp"

#include "core/error/verify.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <Eigen/Geometry>
#include <mp-units/framework.h>
#include <mp-units/systems/si.h>

#include <algorithm>
#include <cmath>

namespace universe_simulation::scene {
namespace {
using Eigen::AngleAxisd;
using Eigen::Vector3d;
using mp_units::si::radian;

physics::Direction rotated(const Eigen::Quaterniond &rotation,
						   const Vector3d &axis) {
	return {physics::Vec3(rotation * axis), mp_units::one};
}
} // namespace

void OrbitCamera::orbit(Yaw yaw, Pitch pitch) {
	// Upside down, the camera's right is the other way around the hole.
	const bool upside_down = (orientation_ * Vector3d::UnitY()).y() < 0.0;
	const double turn  = (upside_down ? -yaw : yaw).numerical_value_in(radian);
	const double climb = pitch.numerical_value_in(radian);
	UNIVERSE_SIMULATION_VERIFY(std::isfinite(turn) && std::isfinite(climb));

	// Yaw about the world's axis and pitch about the camera's own: any other
	// order would tilt the horizon. Normalizing stops rounding from adding up.
	orientation_ = (AngleAxisd(turn, Vector3d::UnitY()) * orientation_ *
					AngleAxisd(-climb, Vector3d::UnitX()))
					   .normalized();
}

void OrbitCamera::zoom(double factor) {
	UNIVERSE_SIMULATION_VERIFY(factor >= 0.0);
	distance_ = std::clamp(distance_ * factor, MIN_DISTANCE, MAX_DISTANCE);
}

CameraFrame OrbitCamera::frame() const {
	const physics::Direction backward =
		rotated(orientation_, Vector3d::UnitZ());
	return {.position = physics::position_at(distance_, backward),
			.right    = rotated(orientation_, Vector3d::UnitX()),
			.up       = rotated(orientation_, Vector3d::UnitY()),
			.forward  = -backward};
}

} // namespace universe_simulation::scene
