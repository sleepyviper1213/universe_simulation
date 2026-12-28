#include "auto_scale.hpp"

#include "core/error/verify.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace universe_simulation::scene {
namespace {
/// How much of the time a newly chosen scale should take. The rest is a margin:
/// without it, the next slow image would change the scale again.
constexpr double COMFORTABLE = 0.95;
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

double AutoScale::fitting(const Limits &limits, double nanoseconds) const {
	const double per_pixel =
		std::accumulate(history_.begin(), history_.end(), 0.0) /
		static_cast<double>(history_.size());
	const double scale =
		std::sqrt(nanoseconds / (per_pixel * limits.window_pixels));
	if (scale >= limits.max_scale) return limits.max_scale;
	// Rounding must not cost a scale that fits exactly.
	constexpr double ROUNDING = 1e-9;
	return std::max(MIN, std::floor(scale / STEP + ROUNDING) * STEP);
}

void AutoScale::adapt(const Limits &limits) {
	const double comfortable =
		fitting(limits, COMFORTABLE * limits.nanoseconds);
	if (fitting(limits, limits.nanoseconds) < moving_) {
		moving_      = comfortable;
		calm_images_ = 0;
	} else if (comfortable <= moving_) {
		calm_images_ = 0;
	} else if (++calm_images_ >= CALM_IMAGES) {
		moving_      = comfortable;
		calm_images_ = 0;
	}
}

} // namespace universe_simulation::scene
