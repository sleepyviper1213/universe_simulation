#pragma once

#include "core/error/verify.hpp"
#include "units.hpp"

#include <Eigen/Core>
#include <Eigen/Geometry> // cross()
#include <mp-units/framework.h>
#include <mp-units/systems/isq/space_and_time.h>

namespace universe_simulation::physics {

/**
 * \brief Eigen's vector, as a number that mp-units can attach a unit to.
 *
 * Eigen's own type cannot be used directly. Adding two of them yields an
 * expression that refers to its operands, and quantity's operators would return
 * that expression after the operands, which are locals there, are gone. Every
 * operator here evaluates its result instead.
 */
class Vec3 {
public:
	using value_type = double; // tells mp-units that it scales like a double

	Vec3() = default;

	Vec3(double x, double y, double z) : value_(x, y, z) {}

	/// From any Eigen expression, evaluated here and now.
	template <typename Derived>
	explicit Vec3(const Eigen::MatrixBase<Derived> &value) : value_(value) {}

	[[nodiscard]] double x() const { return value_.x(); }

	[[nodiscard]] double y() const { return value_.y(); }

	[[nodiscard]] double z() const { return value_.z(); }

	/// See to_eigen().
	[[nodiscard]] const Eigen::Vector3d &eigen() const { return value_; }

	/// The name mp-units looks for in a vector.
	[[nodiscard]] double magnitude() const { return value_.norm(); }

	[[nodiscard]] double squared_magnitude() const {
		return value_.squaredNorm();
	}

	[[nodiscard]] double dot(const Vec3 &other) const {
		return value_.dot(other.value_);
	}

	[[nodiscard]] Vec3 cross(const Vec3 &other) const {
		return Vec3(value_.cross(other.value_));
	}

	friend bool operator==(const Vec3 &a, const Vec3 &b) {
		return a.value_ == b.value_;
	}

	friend Vec3 operator-(const Vec3 &v) { return Vec3(-v.value_); }

	friend Vec3 operator+(const Vec3 &a, const Vec3 &b) {
		return Vec3(a.value_ + b.value_);
	}

	friend Vec3 operator-(const Vec3 &a, const Vec3 &b) {
		return Vec3(a.value_ - b.value_);
	}

	friend Vec3 operator*(const Vec3 &v, double s) {
		return Vec3(v.value_ * s);
	}

	friend Vec3 operator*(double s, const Vec3 &v) {
		return Vec3(s * v.value_);
	}

	friend Vec3 operator/(const Vec3 &v, double s) {
		return Vec3(v.value_ / s);
	}

private:
	Eigen::Vector3d value_ = Eigen::Vector3d::Zero();
};

/// Where the hole is, and what places are measured from.
inline constexpr struct hole_centre final
	: mp_units::absolute_point_origin<mp_units::isq::displacement> {
} hole_centre;

/// A place. Places cannot be added or scaled. Their difference is a
/// displacement, and so is position - hole_centre.
using Position =
	mp_units::quantity_point<mp_units::isq::displacement[geometric_length],
							 hole_centre, Vec3>;

/// Which way something points: a vector of length 1, without a unit.
QUANTITY_SPEC(unit_vector, mp_units::dimensionless,
			  mp_units::quantity_character::vector);
using Direction = mp_units::quantity<unit_vector[mp_units::one], Vec3>;

/// The length of \p v. A scalar, so of the vector's type only the unit is left.
template <auto Reference>
[[nodiscard]] mp_units::quantity<mp_units::get_unit(Reference)>
norm(const mp_units::quantity<Reference, Vec3> &v) {
	constexpr auto UNIT = mp_units::get_unit(Reference);
	return {v.numerical_value_in(UNIT).magnitude(), UNIT};
}

/// The square of norm().
template <auto Reference>
[[nodiscard]] mp_units::quantity<
	mp_units::square(mp_units::get_unit(Reference))>
squared_norm(const mp_units::quantity<Reference, Vec3> &v) {
	constexpr auto UNIT = mp_units::get_unit(Reference);
	return {v.numerical_value_in(UNIT).squared_magnitude(),
			mp_units::square(UNIT)};
}

/// A scalar too.
template <auto R1, auto R2>
[[nodiscard]] mp_units::quantity<mp_units::get_unit(R1) *
								 mp_units::get_unit(R2)>
dot(const mp_units::quantity<R1, Vec3> &a,
	const mp_units::quantity<R2, Vec3> &b) {
	constexpr auto U1 = mp_units::get_unit(R1);
	constexpr auto U2 = mp_units::get_unit(R2);
	return {a.numerical_value_in(U1).dot(b.numerical_value_in(U2)), U1 * U2};
}

template <auto R1, auto R2>
[[nodiscard]] mp_units::quantity<R1 * R2, Vec3>
cross(const mp_units::quantity<R1, Vec3> &a,
	  const mp_units::quantity<R2, Vec3> &b) {
	return {a.numerical_value_in(mp_units::get_unit(R1))
				.cross(b.numerical_value_in(mp_units::get_unit(R2))),
			R1 * R2};
}

/// The radial coordinate of \p position.
[[nodiscard]] inline Radius radius_of(const Position &position) {
	return norm(position - hole_centre);
}

/// The direction \p v points in. \pre \p v is not zero.
template <auto Reference>
[[nodiscard]] Direction
normalize(const mp_units::quantity<Reference, Vec3> &v) {
	const Vec3 value    = v.numerical_value_in(mp_units::get_unit(Reference));
	const double length = value.magnitude();
	UNIVERSE_SIMULATION_VERIFY(length > 0.0, "a zero vector has no direction");
	return {value / length, mp_units::one};
}

/// \pre The numbers are those of a vector of length 1.
[[nodiscard]] inline Direction make_direction(double x, double y, double z) {
	return {Vec3(x, y, z), mp_units::one};
}

/// For code without units: the bare numbers, in units of geometric_length.
[[nodiscard]] inline Eigen::Vector3d to_eigen(const Position &position) {
	return (position - hole_centre)
		.numerical_value_in(geometric_length)
		.eigen();
}

[[nodiscard]] inline Eigen::Vector3d to_eigen(const Direction &direction) {
	return direction.numerical_value_in(mp_units::one).eigen();
}

/// The place at \p radius from the hole, in \p direction from its centre.
[[nodiscard]] inline Position position_at(Radius radius,
										  const Direction &direction) {
	return hole_centre + direction.numerical_value_in(mp_units::one) *
							 in_gravitational_radii(radius) * geometric_length;
}

} // namespace universe_simulation::physics
