#include "auto_scale.hpp"

#include "core/error/verify.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace universe_simulation::scene {
namespace {
/// How much of the time an image of the next larger scale may be expected to
/// take. The rest is a margin.
constexpr double COMFORTABLE = 0.95;
/// Rounding must not add or lose a step.
constexpr double ROUNDING = 1e-9;

double step_above(double scale) {
	return (std::floor(scale / AutoScale::STEP + ROUNDING) + 1.0) *
		   AutoScale::STEP;
}

double step_below(double scale) {
	return (std::ceil(scale / AutoScale::STEP - ROUNDING) - 1.0) *
		   AutoScale::STEP;
}
} // namespace

void AutoScale::add_image(double nanoseconds_per_pixel) {
	// A picture that stands still may be drawn on an idling, slower GPU.
	if (still_frames_ >= STILL_FRAMES || !(nanoseconds_per_pixel > 0.0)) return;
	history_.push_back(nanoseconds_per_pixel);
	if (history_.size() > HISTORY) history_.pop_front();
	measured_ = true;
}

double AutoScale::choose(const Limits &limits, bool still) {
	UNIVERSE_SIMULATION_VERIFY(limits.max_scale >= MIN);
	UNIVERSE_SIMULATION_VERIFY(limits.window_pixels > 0.0 &&
							   limits.nanoseconds > 0.0);
	still_frames_ = still ? std::min(still_frames_ + 1, STILL_FRAMES) : 0;
	if (measured_) adapt(limits);
	measured_ = false;
	moving_   = std::min(moving_, limits.max_scale);
	current_  = still_frames_ >= STILL_FRAMES ? limits.max_scale : moving_;
	return current_;
}

void AutoScale::adapt(const Limits &limits) {
	++images_;
	if (history_.size() < HISTORY) return;
	const auto time_at = [&](double nanoseconds_per_pixel, double scale) {
		return nanoseconds_per_pixel * limits.window_pixels * scale * scale;
	};

	const double average =
		std::accumulate(history_.begin(), history_.end(), 0.0) /
		static_cast<double>(history_.size());
	if (time_at(average, moving_) > limits.nanoseconds) {
		if (moving_ <= MIN) return;
		const bool failed = climbed_ && images_ <= TRIAL;
		wait_             = failed ? std::min(2 * wait_, MAX_WAIT) : MIN_WAIT;
		climbed_          = false;
		move_to(std::max(step_below(moving_), MIN));
		return;
	}

	if (images_ < wait_ || moving_ >= limits.max_scale) return;
	const double larger = std::min(step_above(moving_), limits.max_scale);
	// The fastest shows best what the GPU can do when it is busy.
	const double fastest = std::ranges::min(history_);
	if (time_at(fastest, larger) > COMFORTABLE * limits.nanoseconds) return;
	climbed_ = true;
	move_to(larger);
}

void AutoScale::move_to(double scale) {
	moving_ = scale;
	images_ = 0;
	history_.clear();
}

} // namespace universe_simulation::scene
