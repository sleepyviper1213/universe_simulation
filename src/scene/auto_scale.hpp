#pragma once

#include <cstddef>
#include <deque>

namespace universe_simulation::scene {

/**
 * \brief Chooses how large to render, so that an image keeps to its time.
 *
 * Remembers what a pixel cost in the last few images. That does not depend on
 * their size, so it tells what an image would take at any scale. The scale goes
 * down as soon as images take too long, and up only after a run of images that
 * leave enough time, or it would flicker between two.
 */
class AutoScale {
public:
	/// Between the scales it chooses from.
	static constexpr double STEP = 0.05;
	static constexpr double MIN  = 0.25;
	/// Until the first image is measured.
	static constexpr double START = 0.5;
	/// Images the cost of a pixel is averaged over.
	static constexpr std::size_t HISTORY = 6;
	/// Images in a row that must allow a larger scale: half a second of them.
	static constexpr int CALM_IMAGES = 30;
	/// Frames in a row without a change that make a still picture.
	static constexpr int STILL_FRAMES = 15;

	/// What a frame allows.
	struct Limits {
		double max_scale;     ///< At least MIN.
		double window_pixels; ///< In an image at scale 1.
		double nanoseconds;   ///< Of GPU time for an image.
	};

	/// Take note of an image that took \p nanoseconds_per_pixel of GPU time.
	void add_image(double nanoseconds_per_pixel);

	/// Choose the scale for the next image. Call once a frame.
	/// \param still Whether the picture is the same as in the frame before. If
	/// it stays so, time does not matter and the scale is the largest allowed.
	/// \pre Every limit is positive.
	double choose(const Limits &limits, bool still);

	/// What choose() returned last.
	[[nodiscard]] double current() const { return current_; }

private:
	/// The largest scale whose images should take no longer than \p
	/// nanoseconds.
	[[nodiscard]] double fitting(const Limits &limits,
								 double nanoseconds) const;
	void adapt(const Limits &limits);

	std::deque<double> history_; ///< Nanoseconds per pixel, oldest first.
	bool measured_    = false;   ///< Whether there is an image to react to.
	int calm_images_  = 0;
	int still_frames_ = 0;
	double moving_    = START;   ///< For a picture that changes.
	double current_   = START;
};

} // namespace universe_simulation::scene
