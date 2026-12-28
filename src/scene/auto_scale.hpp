#pragma once

#include <cstddef>
#include <deque>

namespace universe_simulation::scene {

/**
 * \brief Chooses the render scale: the largest at which an image is ready in
 * time.
 *
 * It moves one step at a time and goes by how the images turn out. What a pixel
 * costs does not say how large they can be: a GPU with little to do slows down,
 * so that small images seem dearer than they are.
 */
class AutoScale {
public:
	/// Between the scales it chooses from.
	static constexpr double STEP = 0.05;
	static constexpr double MIN  = 0.25;
	/// Until the first image is measured.
	static constexpr double START = 0.5;
	/// Images the cost of a pixel is averaged over.
	static constexpr std::size_t HISTORY = 10;
	/// Images at one scale before it tries the next larger one. Twice as many
	/// each time that did not work out, up to the maximum.
	static constexpr int MIN_WAIT = 10;
	static constexpr int MAX_WAIT = 640;
	/// A drop within so many images of a climb means that it did not work out.
	static constexpr int TRIAL = 60;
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
	void adapt(const Limits &limits);
	void move_to(double scale);

	/// Nanoseconds per pixel at this scale, oldest first.
	std::deque<double> history_;
	bool measured_    = false; ///< Whether there is an image to react to.
	int images_       = 0;     ///< At this scale.
	int wait_         = MIN_WAIT;
	bool climbed_     = false; ///< To this scale, not dropped.
	int still_frames_ = 0;
	double moving_    = START; ///< For a picture that changes.
	double current_   = START;
};

} // namespace universe_simulation::scene
