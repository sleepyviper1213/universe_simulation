#include "scene/auto_scale.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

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
	CHECK_THAT(run(scale, 19.0, 40), WithinAbs(0.75, 1e-12));
	CHECK_THAT(run(scale, 19.0, 400), WithinAbs(0.75, 1e-12));
}

TEST_CASE("The scale drops at once and climbs after a while", "[auto_scale]") {
	AutoScale scale;
	const double before = run(scale, 19.0, 100);
	const double loaded = run(scale, 28.0, AutoScale::HISTORY);
	CHECK(loaded < before);
	CHECK(loaded * loaded * 28.0 <= 12.5);

	CHECK(run(scale, 19.0, AutoScale::CALM_IMAGES - 1) == loaded);
	CHECK(run(scale, 19.0, AutoScale::CALM_IMAGES) == before);
}

TEST_CASE("The scale does not flicker between two", "[auto_scale]") {
	AutoScale scale;
	const double before = run(scale, 19.0, 100);
	for (int i = 0; i < 500; ++i)
		CHECK(run(scale, i % 2 == 0 ? 18.0 : 20.0, 1) == before);
}

TEST_CASE("The scale stays within its limits", "[auto_scale]") {
	AutoScale scale;
	AutoScale::Limits limits = LIMITS;
	CHECK(run(scale, 1.0, 100) == 1.0);
	// Not a multiple of the step.
	limits.max_scale = 0.62;
	CHECK(run(scale, 1.0, 1, limits) == 0.62);
	CHECK(run(scale, 1000.0, 100, limits) == AutoScale::MIN);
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
