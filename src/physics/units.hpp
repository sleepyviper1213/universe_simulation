#pragma once

#include <mp-units/framework.h>
#include <mp-units/systems/iau.h>
#include <mp-units/systems/isq/base_quantities.h>
#include <mp-units/systems/isq/space_and_time.h>
#include <mp-units/systems/si.h>

/**
 * \file
 * \brief The units the simulation computes in, as types.
 *
 * Around a black hole of mass M, lengths are counted in GM/c^2 and times in
 * GM/c^3. How many metres or seconds that is depends on M, which is only known
 * at run time. So the length is a base unit of its own, the time follows from
 * it through c, and adding metres or seconds to them does not compile.
 * PhysicalScale is the only way across.
 *
 * Quantities that share a unit but not a meaning have types of their own too:
 * an impact parameter is no radius, although both are lengths. A bare number
 * with a unit, such as 3.0 * gravitational_radius, converts to any of them.
 */
namespace universe_simulation::physics {

/// GM/c^2, the gravitational radius: half the Schwarzschild radius. Some texts
/// use the name for the Schwarzschild radius itself.
inline constexpr struct gravitational_radius final
	: mp_units::named_unit<"r_g", mp_units::kind_of<mp_units::isq::length>> {
} gravitational_radius;

/// GM/c^3, the time light takes to cover a gravitational radius. Defined from
/// mp-units' own c, so that needs no second definition in these units: the
/// library knows that it is 1 r_g/t_g.
inline constexpr struct gravitational_time final
	: mp_units::named_unit<"t_g",
						   gravitational_radius /
							   mp_units::si::si2019::speed_of_light_in_vacuum,
						   mp_units::kind_of<mp_units::isq::time>> {
} gravitational_time;

/// The Schwarzschild r: a circle around the hole is 2 pi r long.
QUANTITY_SPEC(radial_coordinate, mp_units::isq::length);
/// How far from the centre light would pass if it were not deflected.
QUANTITY_SPEC(impact_parameter, mp_units::isq::length);
/// The affine parameter that counts progress along a light path.
QUANTITY_SPEC(path_parameter, mp_units::isq::length);
/// The time t of the simulation: what a clock at rest far away from the hole
/// shows. The disk and everything else that is drawn run on it.
QUANTITY_SPEC(coordinate_time, mp_units::isq::time);
/// The time tau of one observer or body: what a clock it carries shows. Runs
/// slower than coordinate time, near the hole and when moving.
QUANTITY_SPEC(proper_time, mp_units::isq::time);
/// Time in the room where the computer stands. Only sets the playback speed.
QUANTITY_SPEC(wall_time, mp_units::isq::time);
/// Half the angle that something round fills in the sky.
QUANTITY_SPEC(angular_radius, mp_units::isq::angular_measure);

using Radius = mp_units::quantity<radial_coordinate[gravitational_radius]>;
using ImpactParameter =
	mp_units::quantity<impact_parameter[gravitational_radius]>;
using PathParameter  = mp_units::quantity<path_parameter[gravitational_radius]>;
using CoordinateTime = mp_units::quantity<coordinate_time[gravitational_time]>;
using ProperTime     = mp_units::quantity<proper_time[gravitational_time]>;
using WallTime       = mp_units::quantity<wall_time[mp_units::si::second]>;
using AngularRadius  = mp_units::quantity<angular_radius[mp_units::si::radian]>;

/// Any length in the hole's own units. For formulas that mix several kinds;
/// functions should ask for one of the types above.
using Length = mp_units::quantity<gravitational_radius>;

/// dtau/dt: how fast a clock runs against one far away. Turns coordinate time
/// into proper time.
using ClockRate = mp_units::quantity<proper_time[gravitational_time] /
									 coordinate_time[gravitational_time]>;
/// dt/dtau, the inverse. Turns proper time into coordinate time.
using FarAwayRate = mp_units::quantity<coordinate_time[gravitational_time] /
									   proper_time[gravitational_time]>;
/// As seen from far away: an angle per coordinate time.
using AngularVelocity =
	mp_units::quantity<mp_units::isq::angular_measure[mp_units::si::radian] /
					   coordinate_time[gravitational_time]>;

using Angle       = mp_units::quantity<mp_units::si::radian>;
using Mass        = mp_units::quantity<mp_units::iau::solar_mass>;
using Temperature = mp_units::quantity<mp_units::si::kelvin>;
using Metres      = mp_units::quantity<mp_units::si::metre>;
using Seconds     = mp_units::quantity<mp_units::si::second>;

/// The bare number of gravitational radii, for formulas in which G = c = M = 1
/// and for code outside the type system: Eigen vectors and the GPU.
constexpr double in_gravitational_radii(Length length) {
	return length.numerical_value_in(gravitational_radius);
}

} // namespace universe_simulation::physics
