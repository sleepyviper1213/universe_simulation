#pragma once

#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <Eigen/Geometry>
#include <mp-units/framework.h>
#include <mp-units/systems/isq/space_and_time.h>
#include <mp-units/systems/si.h>

namespace universe_simulation::scene {

/// Around the hole's axis, towards the camera's right.
QUANTITY_SPEC(yaw_angle, mp_units::isq::angular_measure);
/// Up, over the disk.
QUANTITY_SPEC(pitch_angle, mp_units::isq::angular_measure);

using Yaw   = mp_units::quantity<yaw_angle[mp_units::si::radian]>;
using Pitch = mp_units::quantity<pitch_angle[mp_units::si::radian]>;

/// Where a camera is and which way it faces; the axes are orthonormal.
struct CameraFrame {
	physics::Position position;
	physics::Direction right;
	physics::Direction up;
	physics::Direction forward;
};

/// A camera held at rest on a sphere around the hole, looking at its centre.
/// The disk lies in the plane y = 0.
class OrbitCamera {
public:
	static constexpr physics::Radius MIN_DISTANCE =
		4.0 * physics::gravitational_radius;
	static constexpr physics::Radius MAX_DISTANCE =
		200.0 * physics::gravitational_radius;

	/// Move to the camera's right by \p yaw and up by \p pitch. Can go over
	/// the poles, upside down; the horizon stays level.
	void orbit(Yaw yaw, Pitch pitch);

	/// Multiply the distance by \p factor, within the limits above.
	/// \pre \p factor is not negative.
	void zoom(double factor);

	[[nodiscard]] physics::Radius distance() const { return distance_; }

	[[nodiscard]] CameraFrame frame() const;

private:
	/// Turns the camera's axes (x right, y up, z backward) into the world's.
	/// Starts slightly above the disk.
	Eigen::Quaterniond orientation_{
		Eigen::AngleAxisd(-0.14, Eigen::Vector3d::UnitX())};
	physics::Radius distance_ = 40.0 * physics::gravitational_radius;
};

} // namespace universe_simulation::scene
