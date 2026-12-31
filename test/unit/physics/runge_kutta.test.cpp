#include "physics/runge_kutta.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using Catch::Matchers::WithinRel;
namespace physics = universe_simulation::physics;

namespace {
struct Rate {
	double value;

	friend Rate operator+(Rate a, Rate b) { return {a.value + b.value}; }

	friend Rate operator*(Rate rate, double factor) {
		return {rate.value * factor};
	}

	[[nodiscard]] double applied_to(double state, double step) const {
		return state + value * step;
	}
};

/// y' = -y^2, which 1 / (1 + t) solves.
Rate slope_at(double y) { return {-y * y}; }

double exact(double step) { return 1.0 / (1.0 + step); }

double rk4_error(double step) {
	return std::abs(physics::rk4_step(1.0, step, slope_at) - exact(step));
}

/// After one step along y'' = 6 y^2, which 1 / (1 + t)^2 solves.
physics::RknState rkn5_errors(double step) {
	const auto [value, rate] =
		physics::rkn5_step({.value = 1.0, .rate = -2.0}, step, [](double y) {
			return 6.0 * y * y;
		});
	return {.value = std::abs(value - std::pow(1.0 + step, -2.0)),
			.rate  = std::abs(rate + 2.0 * std::pow(1.0 + step, -3.0))};
}

struct Rkf45Errors {
	double fourth_order;
	double fifth_order;
};

Rkf45Errors rkf45_errors(double step) {
	const auto [mean, error] =
		physics::rkf45_slopes(1.0, slope_at(1.0), step, slope_at);
	const double fifth  = mean.applied_to(1.0, step);
	const double fourth = (mean + error * -1.0).applied_to(1.0, step);
	return {.fourth_order = std::abs(fourth - exact(step)),
			.fifth_order  = std::abs(fifth - exact(step))};
}
} // namespace

// A method of order n is off by step^(n + 1) after one step, so halving the
// step divides that by 2^(n + 1). A single wrong coefficient breaks this.
TEST_CASE("RK4 is of fourth order", "[runge_kutta]") {
	CHECK_THAT(std::log2(rk4_error(0.02) / rk4_error(0.01)),
			   WithinRel(5.0, 0.03));
}

TEST_CASE("RKN5 is of fifth order", "[runge_kutta]") {
	const auto [value, rate]           = rkn5_errors(0.02);
	const auto [value_half, rate_half] = rkn5_errors(0.01);
	CHECK_THAT(std::log2(value / value_half), WithinRel(6.0, 0.05));
	CHECK_THAT(std::log2(rate / rate_half), WithinRel(6.0, 0.05));
}

TEST_CASE("RKF45 is of fifth order, with a fourth-order one inside",
		  "[runge_kutta]") {
	const auto [fourth, fifth]           = rkf45_errors(0.04);
	const auto [fourth_half, fifth_half] = rkf45_errors(0.02);
	CHECK_THAT(std::log2(fourth / fourth_half), WithinRel(5.0, 0.05));
	CHECK_THAT(std::log2(fifth / fifth_half), WithinRel(6.0, 0.05));
}

TEST_CASE("The step follows the error, within bounds", "[runge_kutta]") {
	CHECK(physics::rkf45_step_change(1e-12, 1e-9) > 1.0);
	CHECK(physics::rkf45_step_change(1e-6, 1e-9) < 1.0);
	CHECK(physics::rkf45_step_change(0.0, 1e-9) ==
		  physics::rkf45_step_change(1e-100, 1e-9));
	CHECK(physics::rkf45_step_change(std::nan(""), 1e-9) ==
		  physics::rkf45_step_change(1e100, 1e-9));
}
