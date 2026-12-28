#include "scene/auto_scale.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>

using Catch::Matchers::WithinAbs;
using universe_simulation::scene::AutoScale;

namespace {
/// A window in which an image at scale 1 takes as many milliseconds as a pixel
/// takes nanoseconds, and 12.5 ms for an image.
constexpr AutoScale::Limits LIMITS{
	.max_scale = 1.0, .window_pixels = 1e6, .nanoseconds = 12.5e6};

/// Show \p images moving pictures that take \p milliseconds at scale 1.
double run(AutoScale &scale, double milliseconds, int images,
		   const AutoScale::Limits &limits = LIMITS) {
	for (int i = 0; i < images; ++i) {
		scale.add_image(milliseconds);
		scale.choose(limits, false);
	}
	return scale.current();
}
} // namespace

TEST_CASE("The scale settles where an image fits its time", "[auto_scale]") {
	AutoScale scale;
	CHECK(scale.choose(LIMITS, false) == AutoScale::START);
	// 0.75^2 * 19 = 10.7 ms; at 0.8 it would be 12.2, too close to the limit.
	CHECK_THAT(run(scale, 19.0, 100), WithinAbs(0.75, 1e-12));
	CHECK_THAT(run(scale, 19.0, 1000), WithinAbs(0.75, 1e-12));
}

TEST_CASE("The scale goes one step at a time", "[auto_scale]") {
	AutoScale scale;
	CHECK(run(scale, 19.0, AutoScale::MIN_WAIT - 1) == AutoScale::START);
	CHECK_THAT(run(scale, 19.0, 1),
			   WithinAbs(AutoScale::START + AutoScale::STEP, 1e-12));
	const double before = run(scale, 19.0, 100);
	CHECK_THAT(run(scale, 100.0, int{AutoScale::HISTORY}),
			   WithinAbs(before - AutoScale::STEP, 1e-12));
}

TEST_CASE("The scale recovers from a load", "[auto_scale]") {
	AutoScale scale;
	const double before = run(scale, 19.0, 200);
	const double loaded = run(scale, 28.0, 100);
	CHECK(loaded < before);
	CHECK(loaded * loaded * 28.0 <= 12.5);
	CHECK_THAT(run(scale, 19.0, 100), WithinAbs(before, 1e-12));
}

TEST_CASE("The scale is not kept down by an idling GPU", "[auto_scale]") {
	// A pixel costs up to twice as much while images leave the GPU idle.
	AutoScale scale;
	for (int i = 0; i < 300; ++i) {
		const double at_full_speed = 19.0 * scale.current() * scale.current();
		const double slowdown      = i % 8 < 2 ? 1.0 : 12.0 / at_full_speed;
		run(scale, 19.0 * std::clamp(slowdown, 1.0, 2.0), 1);
	}
	CHECK_THAT(scale.current(), WithinAbs(0.75, 1e-12));
}

TEST_CASE("The scale seldom repeats what did not work", "[auto_scale]") {
	// 0.75 looks fine from below, and is too slow.
	AutoScale scale;
	int changes = 0;
	for (int i = 0; i < 5000; ++i) {
		const double before = scale.current();
		run(scale, before > 0.72 ? 25.0 : 19.0, 1);
		if (scale.current() != before) ++changes;
	}
	CHECK(changes < 40);
	CHECK(scale.current() > 0.69);
}

TEST_CASE("The scale does not flicker between two", "[auto_scale]") {
	AutoScale scale;
	const auto cost = [](int i) { return i % 2 == 0 ? 18.5 : 19.5; };
	for (int i = 0; i < 200; ++i) run(scale, cost(i), 1);
	const double settled = scale.current();
	for (int i = 0; i < 500; ++i) CHECK(run(scale, cost(i), 1) == settled);
}

TEST_CASE("The scale stays within its limits", "[auto_scale]") {
	AutoScale scale;
	AutoScale::Limits limits = LIMITS;
	CHECK(run(scale, 1.0, 200) == 1.0);
	// Not a multiple of the step.
	limits.max_scale = 0.62;
	CHECK(run(scale, 1.0, 1, limits) == 0.62);
	CHECK_THAT(run(scale, 1000.0, int{AutoScale::HISTORY}, limits),
			   WithinAbs(0.6, 1e-12));
	CHECK(run(scale, 1000.0, 200, limits) == AutoScale::MIN);
}

TEST_CASE("A still picture is drawn at the largest scale", "[auto_scale]") {
	AutoScale scale;
	const double moving = run(scale, 19.0, 100);
	for (int i = 1; i < AutoScale::STILL_FRAMES; ++i)
		CHECK(scale.choose(LIMITS, true) == moving);
	CHECK(scale.choose(LIMITS, true) == 1.0);

	// What it costs then is not held against it.
	scale.add_image(100.0);
	CHECK(scale.choose(LIMITS, true) == 1.0);
	CHECK(scale.choose(LIMITS, false) == moving);
}
