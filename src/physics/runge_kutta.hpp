#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <numeric>
#include <span>
#include <type_traits>

/**
 * \file
 * \brief Runge-Kutta methods for state' = slope(state), whatever the state is.
 *
 * RK4 takes the step it is given. RKF45 also estimates the error it made, for
 * a caller that adapts the step. RKN5 is for second-order equations in which
 * the first derivative does not appear.
 */
namespace universe_simulation::physics {

/// A rate of change of \p State per unit of \p Step.
template <typename T, typename State, typename Step>
concept SlopeOf =
	requires(const T &slope, const State &state, const Step &step) {
		{ slope + slope } -> std::same_as<T>;
		{ slope * 1.0 } -> std::same_as<T>;
		/// Where \p state gets to after \p step at this slope.
		{ slope.applied_to(state, step) } -> std::same_as<State>;
	};

/// A function that gives the slope at a \p State.
template <typename F, typename State, typename Step>
concept SlopeFunction =
	std::regular_invocable<const F &, const State &> &&
	SlopeOf<std::invoke_result_t<const F &, const State &>, State, Step>;

/// Advance \p state by \p step with the classical fourth-order method.
/// \param slope_at Gives the slope at a state.
template <typename State, typename Step, SlopeFunction<State, Step> SlopeAt>
State rk4_step(const State &state, const Step &step, const SlopeAt &slope_at) {
	const auto k1 = slope_at(state);
	const auto k2 = slope_at(k1.applied_to(state, step / 2.0));
	const auto k3 = slope_at(k2.applied_to(state, step / 2.0));
	const auto k4 = slope_at(k3.applied_to(state, step));
	return ((k1 + k2 * 2.0 + k3 * 2.0 + k4) * (1.0 / 6.0))
		.applied_to(state, step);
}

/// A number and its rate of change.
struct RknState {
	double value;
	double rate;
};

/**
 * \brief Advance the solution of value'' = f(value) by \p step with the
 * fifth-order Runge-Kutta-Nystrom method of four stages.
 *
 * It needs f no more often than RK4 does. Not to be confused with Nystrom's
 * six-stage method for first-order equations.
 * \param second_derivative_at Gives f at a value.
 */
template <std::invocable<double> F>
RknState rkn5_step(const RknState &state, double step,
				   const F &second_derivative_at) {
	const auto [y, rate] = state;
	const double square  = step * step;
	// f after a part of the step, the path being bent by `bend` on the way.
	const auto f_after = [&](double part, double bend) {
		return second_derivative_at(y + part * step * rate + square * bend);
	};
	const double k1 = second_derivative_at(y);
	const double k2 = f_after(1.0 / 5.0, k1 / 50.0);
	const double k3 = f_after(2.0 / 3.0, (7.0 * k2 - k1) / 27.0);
	const double k4 = f_after(1.0, (21.0 * k1 - 4.0 * k2 + 18.0 * k3) / 70.0);
	return {.value = y + step * rate +
					 square * (7.0 * k1 + 50.0 * k2 + 27.0 * k3) / 168.0,
			.rate  = rate +
					 step * (14.0 * k1 + 125.0 * k2 + 162.0 * k3 + 35.0 * k4) /
						 336.0};
}

namespace detail {
// Fehlberg's coefficients (NASA TR R-315, 1969).
inline constexpr std::size_t RKF45_STAGES = 6;
/// Row i weighs the slopes found so far into the start of stage i + 1.
inline constexpr std::array<std::array<double, RKF45_STAGES - 1>,
							RKF45_STAGES - 1>
	RKF45_STAGE_WEIGHTS{{
		{1.0 / 4.0},
		{3.0 / 32.0, 9.0 / 32.0},
		{1932.0 / 2197.0, -7200.0 / 2197.0, 7296.0 / 2197.0},
		{439.0 / 216.0, -8.0, 3680.0 / 513.0, -845.0 / 4104.0},
		{-8.0 / 27.0, 2.0, -3544.0 / 2565.0, 1859.0 / 4104.0, -11.0 / 40.0},
	}};
inline constexpr std::array<double, RKF45_STAGES> RKF45_FIFTH_ORDER{
	16.0 / 135.0,
	0.0,
	6656.0 / 12825.0,
	28561.0 / 56430.0,
	-9.0 / 50.0,
	2.0 / 55.0,
};
/// The fifth-order result less the fourth-order one.
inline constexpr std::array<double, RKF45_STAGES> RKF45_DIFFERENCE{
	1.0 / 360.0,
	0.0,
	-128.0 / 4275.0,
	-2197.0 / 75240.0,
	1.0 / 50.0,
	2.0 / 55.0,
};

/// The sum of \p slopes, each times its weight. Further weights are ignored.
template <typename Slope>
Slope weigh(std::span<const Slope> slopes, std::span<const double> weights) {
	// Starts from the first product, as a slope has no zero to start from.
	return std::inner_product(slopes.begin() + 1,
							  slopes.end(),
							  weights.begin() + 1,
							  slopes[0] * weights[0]);
}
} // namespace detail

/// What a step of the Runge-Kutta-Fehlberg 4(5) method found.
template <typename Slope>
struct Rkf45Slopes {
	Slope mean;  ///< Over the step, to fifth order: apply it to the state.
	Slope error; ///< By how much the fourth-order mean differs from it.
};

/**
 * \brief Try a step of \p step from \p state.
 * \param first The slope at \p state: the same for every step tried from it.
 * \param slope_at Gives the slope at a state.
 */
template <typename State, typename Step, SlopeOf<State, Step> Slope,
		  SlopeFunction<State, Step> SlopeAt>
	requires std::same_as<std::invoke_result_t<const SlopeAt &, const State &>,
						  Slope>
Rkf45Slopes<Slope> rkf45_slopes(const State &state, const Slope &first,
								const Step &step, const SlopeAt &slope_at) {
	std::array<Slope, detail::RKF45_STAGES> slopes{first};
	const std::span<const Slope> all{slopes};
	for (std::size_t i = 1; i < slopes.size(); ++i)
		slopes[i] = slope_at(
			detail::weigh(all.first(i), detail::RKF45_STAGE_WEIGHTS[i - 1])
				.applied_to(state, step));
	return {.mean  = detail::weigh(all, detail::RKF45_FIFTH_ORDER),
			.error = detail::weigh(all, detail::RKF45_DIFFERENCE)};
}

/// What to multiply an RKF45 step by, if its error was \p error, to have the
/// next one stay within \p tolerance.
inline double rkf45_step_change(double error, double tolerance) {
	/// How much a step may shrink or grow at once, and the margin it is given.
	constexpr double MIN_CHANGE = 0.1;
	constexpr double MAX_CHANGE = 4.0;
	constexpr double SAFETY     = 0.9;
	if (error == 0.0) return MAX_CHANGE;
	// Not-a-number comes from a step that hit a singularity.
	if (!std::isfinite(error)) return MIN_CHANGE;
	return std::clamp(
		SAFETY * std::pow(tolerance / error, 0.2), MIN_CHANGE, MAX_CHANGE);
}

} // namespace universe_simulation::physics
