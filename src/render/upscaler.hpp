#pragma once

#include "pixel_size.hpp"

#include <memory>

namespace universe_simulation::render {

/**
 * \brief Enlarges images with MetalFX, which keeps edges sharper than
 * stretching them.
 *
 * In Objective-C++, for the metal-cpp in use has no MetalFX. The Metal objects
 * are untyped, as both languages can pass those on. The images are RGBA8Unorm
 * and hold sRGB values.
 */
class Upscaler {
public:
	/// \param device id<MTLDevice>
	/// \param output Of the enlarged images, and the largest that the images to
	/// enlarge may be.
	/// \return Null if the GPU or the toolchain does not support it.
	static std::unique_ptr<Upscaler> create(void *device, PixelSize output);

	Upscaler(const Upscaler &)            = delete;
	Upscaler &operator=(const Upscaler &) = delete;
	~Upscaler();

	[[nodiscard]] PixelSize output() const { return output_; }

	/// MTLTextureUsage that the textures need for this, besides their others.
	[[nodiscard]] unsigned long input_usage() const;
	[[nodiscard]] unsigned long output_usage() const;

	/// \param command_buffer id<MTLCommandBuffer> with no open encoder.
	/// \param from id<MTLTexture> of the size output(), the image in its top
	/// left corner.
	/// \param size Of that image.
	/// \param to id<MTLTexture> of the size output().
	void encode(void *command_buffer, void *from, PixelSize size,
				void *to) const;

private:
	Upscaler(void *scaler, PixelSize output)
		: scaler_(scaler), output_(output) {}

	/// id<MTLFXSpatialScaler>, owned. Unused without MetalFX.
	[[maybe_unused]] void *scaler_;
	PixelSize output_;
};

} // namespace universe_simulation::render
