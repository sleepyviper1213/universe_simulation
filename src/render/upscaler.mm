// Compiled without automatic reference counting: what new... returns is owned,
// and released by hand.
#include "upscaler.hpp"

#include <memory>

#if __has_include(<MetalFX/MetalFX.h>)
#import <Metal/Metal.h>
#import <MetalFX/MetalFX.h>

namespace universe_simulation::render {
namespace {
id<MTLFXSpatialScaler> typed(void *scaler) {
	return static_cast<id<MTLFXSpatialScaler>>(scaler);
}
} // namespace

std::unique_ptr<Upscaler> Upscaler::create(void *device, PixelSize output) {
	const id<MTLDevice> gpu = static_cast<id<MTLDevice>>(device);
	if (![MTLFXSpatialScalerDescriptor supportsDevice:gpu]) return nullptr;

	MTLFXSpatialScalerDescriptor *const descriptor =
		[[MTLFXSpatialScalerDescriptor alloc] init];
	descriptor.colorTextureFormat  = MTLPixelFormatRGBA8Unorm;
	descriptor.outputTextureFormat = MTLPixelFormatRGBA8Unorm;
	// The largest: each image tells how much of it it fills, so that one scaler
	// serves every render scale.
	descriptor.inputWidth   = output.width;
	descriptor.inputHeight  = output.height;
	descriptor.outputWidth  = output.width;
	descriptor.outputHeight = output.height;
	// Tone mapped and sRGB encoded.
	descriptor.colorProcessingMode =
		MTLFXSpatialScalerColorProcessingModePerceptual;
	const id<MTLFXSpatialScaler> scaler =
		[descriptor newSpatialScalerWithDevice:gpu];
	[descriptor release];
	if (scaler == nil) return nullptr;
	return std::unique_ptr<Upscaler>(new Upscaler(scaler, output));
}

Upscaler::~Upscaler() { [typed(scaler_) release]; }

unsigned long Upscaler::input_usage() const {
	return typed(scaler_).colorTextureUsage;
}

unsigned long Upscaler::output_usage() const {
	return typed(scaler_).outputTextureUsage;
}

void Upscaler::encode(void *command_buffer, void *from, PixelSize size,
					  void *to) const {
	const id<MTLFXSpatialScaler> scaler = typed(scaler_);
	scaler.colorTexture                 = static_cast<id<MTLTexture>>(from);
	scaler.inputContentWidth            = size.width;
	scaler.inputContentHeight           = size.height;
	scaler.outputTexture                = static_cast<id<MTLTexture>>(to);
	[scaler encodeToCommandBuffer:static_cast<id<MTLCommandBuffer>>(
								   command_buffer)];
	// Or it would keep them alive.
	scaler.colorTexture  = nil;
	scaler.outputTexture = nil;
}

} // namespace universe_simulation::render

#else // a toolchain without MetalFX: there is never an upscaler

namespace universe_simulation::render {

std::unique_ptr<Upscaler> Upscaler::create(void *, PixelSize) {
	return nullptr;
}
Upscaler::~Upscaler() = default;
unsigned long Upscaler::input_usage() const { return 0; }
unsigned long Upscaler::output_usage() const { return 0; }
void Upscaler::encode(void *, void *, PixelSize, void *) const {}

} // namespace universe_simulation::render

#endif
