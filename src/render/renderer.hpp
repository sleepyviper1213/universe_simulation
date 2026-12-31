#pragma once

#include "core/error/failure.hpp"
#include "shader_types.h"

#include <chrono>
#include <cstdint>
#include <expected>
#include <memory>
#include <string>

namespace universe_simulation::render {

/// What can go wrong setting up Metal.
enum class RenderErrorKind : std::uint8_t {
	NoDevice,      ///< The window is not drawn with Metal.
	Queue,         ///< No command queue for the tracing.
	ShaderLibrary, ///< The compiled shaders did not load; `quoted` says why.
	Pipeline,      ///< A shader was refused; `quoted` says why.
	Noise,         ///< No memory for the noise of the disk and the sky.
};

using RenderError = Failure<RenderErrorKind>;

/// The message for \p error; makes RenderError formattable with {fmt}.
std::string format_as(const RenderError &error);

struct PixelSize {
	std::uint32_t width;
	std::uint32_t height;

	friend bool operator==(const PixelSize &, const PixelSize &) = default;
};

/// How long the display shows a frame.
using DisplayInterval = std::chrono::duration<double>;

/// How much of each frame of the display tracing may fill. The rest is for the
/// window and the desktop: without it, even the mouse pointer lags.
inline constexpr double GPU_SHARE = 0.75;

/// The Metal objects of whoever owns the window. Untyped, as Qt hands them out.
struct MetalContext {
	void *device; ///< id<MTLDevice>
	void *queue;  ///< id<MTLCommandQueue>
};

/**
 * \brief Draws frames with Metal, as a guest in somebody else's.
 *
 * Tracing an image can take longer than the display shows a frame, so the host
 * does not wait for it: trace() works on a queue of its own, and composite()
 * shows the image finished last. Use it on one thread only, the one that
 * records the host's commands.
 */
class Renderer {
public:
	/// \param shader_library Path of the compiled .metallib.
	static std::expected<Renderer, RenderError>
	create(const MetalContext &context, const std::string &shader_library);

	Renderer(Renderer &&) noexcept;
	Renderer &operator=(Renderer &&) noexcept;
	/// Waits for the GPU to finish the host's frames committed so far.
	~Renderer();

	/// Go on tracing: first what earlier calls began, then the picture into an
	/// image of \p size, unless the last one already shows it. Call once a
	/// frame. Each call fills only part of the GPU's time, to leave some for
	/// the desktop, so a large image takes several.
	/// \return Whether an image was finished since the last call.
	/// \pre \p size is no larger than \p window, over which the image
	/// is stretched, and \p interval is positive.
	bool trace(const FrameUniforms &uniforms, PixelSize size, PixelSize window,
			   DisplayInterval interval);

	/// GPU time a pixel took in the image traced last. An image that reuses the
	/// rays of an earlier one takes much less, but does not count: the next
	/// move of the camera or change of size ends that.
	[[nodiscard]] double nanoseconds_per_pixel() const;

	/// Stretch the image finished last over \p viewport. Does nothing before
	/// there is one.
	/// \param command_buffer id<MTLCommandBuffer> that \p encoder records into.
	/// \param encoder id<MTLRenderCommandEncoder> of the window's main pass.
	void composite(void *command_buffer, void *encoder, PixelSize viewport);

	/// Name of the GPU in use.
	[[nodiscard]] std::string device_name() const;

private:
	struct Impl;
	explicit Renderer(std::unique_ptr<Impl> impl);

	std::unique_ptr<Impl> impl_;
};

} // namespace universe_simulation::render
