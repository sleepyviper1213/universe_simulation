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

	/// The name mp-units looks for in a vector.
	[[nodiscard]] double magnitude() const { return value_.norm(); }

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

/// A place, seen from the centre of the hole.
using Position =
	mp_units::quantity<mp_units::isq::position_vector[gravitational_radius],
					   Vec3>;
/// A vector without a unit: an axis, or a velocity as a fraction of light's.
using Direction = mp_units::quantity<mp_units::one, Vec3>;

template <auto Reference>
[[nodiscard]] mp_units::quantity<Reference>
norm(const mp_units::quantity<Reference, Vec3> &v) {
	constexpr auto UNIT = mp_units::get_unit(Reference);
	return {v.numerical_value_in(UNIT).magnitude(), Reference};
}

template <auto R1, auto R2>
[[nodiscard]] mp_units::quantity<R1 * R2>
dot(const mp_units::quantity<R1, Vec3> &a,
	const mp_units::quantity<R2, Vec3> &b) {
	return {a.numerical_value_in(mp_units::get_unit(R1))
				.dot(b.numerical_value_in(mp_units::get_unit(R2))),
			R1 * R2};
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
	return {position.numerical_value_in(gravitational_radius).magnitude(),
			gravitational_radius};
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

[[nodiscard]] inline Direction make_direction(double x, double y, double z) {
	return {Vec3(x, y, z), mp_units::one};
}

} // namespace universe_simulation::physics
