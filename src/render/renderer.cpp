#include "renderer.hpp"

#include "core/config.hpp"
#include "core/error/verify.hpp"
#include "shader_types.h"

#include <Foundation/Foundation.hpp>
#include <Metal/Metal.hpp>
#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include <cstdint>
#include <expected>
#include <memory>
#include <string>
#include <utility>

namespace universe_simulation::render {
namespace {
NS::SharedPtr<NS::AutoreleasePool> make_pool() {
	return NS::TransferPtr(NS::AutoreleasePool::alloc()->init());
}

NS::String *to_ns_string(const std::string &text) {
	return NS::String::string(text.c_str(), NS::UTF8StringEncoding);
}

RenderError make_error(RenderErrorKind kind, const NS::Error *error = nullptr) {
	std::string reason = "no reason given";
	if (error != nullptr) reason = error->localizedDescription()->utf8String();
	return {.kind = kind, .quoted = std::move(reason)};
}

std::expected<NS::SharedPtr<MTL::ComputePipelineState>, RenderError>
make_trace_pipeline(MTL::Device &device, MTL::Library &library) {
	const auto kernel =
		NS::TransferPtr(library.newFunction(to_ns_string("render_black_hole")));
	if (!kernel) return std::unexpected(make_error(RenderErrorKind::Pipeline));
	NS::Error *error = nullptr;
	auto pipeline =
		NS::TransferPtr(device.newComputePipelineState(kernel.get(), &error));
	if (!pipeline)
		return std::unexpected(make_error(RenderErrorKind::Pipeline, error));
	return pipeline;
}

std::expected<NS::SharedPtr<MTL::RenderPipelineState>, RenderError>
make_composite_pipeline(MTL::Device &device, MTL::Library &library) {
	const auto vertex =
		NS::TransferPtr(library.newFunction(to_ns_string("cover_window")));
	const auto fragment =
		NS::TransferPtr(library.newFunction(to_ns_string("show_image")));
	if (!vertex || !fragment)
		return std::unexpected(make_error(RenderErrorKind::Pipeline));
	const auto descriptor =
		NS::TransferPtr(MTL::RenderPipelineDescriptor::alloc()->init());
	descriptor->setVertexFunction(vertex.get());
	descriptor->setFragmentFunction(fragment.get());
	// These must equal the formats of the pass it draws in, which are the ones
	// Qt gives a window (QMetalSwapChain in qrhimetal.mm).
	descriptor->colorAttachments()->object(0)->setPixelFormat(
		MTL::PixelFormatBGRA8Unorm);
	const auto depth_stencil = device.depth24Stencil8PixelFormatSupported()
								   ? MTL::PixelFormatDepth24Unorm_Stencil8
								   : MTL::PixelFormatDepth32Float_Stencil8;
	descriptor->setDepthAttachmentPixelFormat(depth_stencil);
	descriptor->setStencilAttachmentPixelFormat(depth_stencil);

	NS::Error *error = nullptr;
	auto pipeline    = NS::TransferPtr(
		device.newRenderPipelineState(descriptor.get(), &error));
	if (!pipeline)
		return std::unexpected(make_error(RenderErrorKind::Pipeline, error));
	return pipeline;
}
} // namespace

std::string format_as(const RenderError &error) {
	switch (error.kind) {
	case RenderErrorKind::NoDevice: return "the window is not drawn with Metal";
	case RenderErrorKind::ShaderLibrary:
		return fmt::format("cannot load the shaders: {}", error.quoted);
	case RenderErrorKind::Pipeline:
		return fmt::format("cannot build a pipeline: {}", error.quoted);
	}
	UNIVERSE_SIMULATION_UNREACHABLE();
}

struct Renderer::Impl {
	NS::SharedPtr<MTL::Device> device;
	NS::SharedPtr<MTL::CommandQueue> queue;
	NS::SharedPtr<MTL::ComputePipelineState> trace_pipeline;
	NS::SharedPtr<MTL::RenderPipelineState> composite_pipeline;
	NS::SharedPtr<MTL::Texture> image;

	/**
	 * Block until the GPU is done with every frame committed so far.
	 *
	 * Qt's command buffers do not retain what they use, so nothing here may be
	 * released before that. A queue runs its buffers in order: once an empty
	 * one completes, so have those before it.
	 */
	void wait_until_idle() const {
		spdlog::debug("waiting for the GPU");
		const auto pool                = make_pool();
		MTL::CommandBuffer *const last = queue->commandBuffer();
		last->commit();
		last->waitUntilCompleted();
	}

	void resize_image(PixelSize size) {
		if (image) {
			if (image->width() == size.width && image->height() == size.height)
				return;
			wait_until_idle();
		}
		MTL::TextureDescriptor *const descriptor =
			MTL::TextureDescriptor::texture2DDescriptor(
				MTL::PixelFormatRGBA8Unorm, size.width, size.height, false);
		descriptor->setUsage(MTL::TextureUsageShaderRead |
							 MTL::TextureUsageShaderWrite);
		descriptor->setStorageMode(MTL::StorageModePrivate);
		image = NS::TransferPtr(device->newTexture(descriptor));
		spdlog::debug("image is now {}x{}", size.width, size.height);
	}
};

Renderer::Renderer(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

Renderer::Renderer(Renderer &&) noexcept            = default;
Renderer &Renderer::operator=(Renderer &&) noexcept = default;

Renderer::~Renderer() {
	// Null after a move: then another object owns the Metal objects.
	if (!impl_) return;
	impl_->wait_until_idle();
	spdlog::debug("Metal renderer destroyed");
}

std::expected<Renderer, RenderError>
Renderer::create(const MetalContext &context,
				 const std::string &shader_library) {
	if (context.device == nullptr || context.queue == nullptr)
		return std::unexpected(make_error(RenderErrorKind::NoDevice));

	const auto pool = make_pool();
	auto impl       = std::make_unique<Impl>();
	impl->device    = NS::RetainPtr(static_cast<MTL::Device *>(context.device));
	impl->queue =
		NS::RetainPtr(static_cast<MTL::CommandQueue *>(context.queue));

	NS::Error *error   = nullptr;
	const auto library = NS::TransferPtr(impl->device->newLibrary(
		NS::URL::fileURLWithPath(to_ns_string(shader_library)), &error));
	if (!library)
		return std::unexpected(
			make_error(RenderErrorKind::ShaderLibrary, error));

	auto trace_pipeline =
		make_trace_pipeline(*impl->device.get(), *library.get());
	if (!trace_pipeline) return std::unexpected(trace_pipeline.error());
	impl->trace_pipeline = std::move(*trace_pipeline);

	auto composite_pipeline =
		make_composite_pipeline(*impl->device.get(), *library.get());
	if (!composite_pipeline) return std::unexpected(composite_pipeline.error());
	impl->composite_pipeline = std::move(*composite_pipeline);

	spdlog::debug("Metal renderer created");
	return Renderer(std::move(impl));
}

void Renderer::trace(void *command_buffer, const FrameUniforms &uniforms,
					 PixelSize size) {
	UNIVERSE_SIMULATION_VERIFY(impl_ != nullptr, "moved from");
	UNIVERSE_SIMULATION_VERIFY(command_buffer != nullptr);
	UNIVERSE_SIMULATION_VERIFY(size.width > 0 && size.height > 0,
							   "Metal has no empty textures");
	const auto pool = make_pool();
	impl_->resize_image(size);
	if (!impl_->image) return;

	const MTL::ComputePipelineState &pipeline = *impl_->trace_pipeline.get();
	MTL::ComputeCommandEncoder *const encoder =
		static_cast<MTL::CommandBuffer *>(command_buffer)
			->computeCommandEncoder();
	encoder->setComputePipelineState(&pipeline);
	encoder->setBytes(&uniforms, sizeof uniforms, 0);
	encoder->setTexture(impl_->image.get(), 0);
	const NS::UInteger group_width = pipeline.threadExecutionWidth();
	const NS::UInteger group_height =
		pipeline.maxTotalThreadsPerThreadgroup() / group_width;
	encoder->dispatchThreads(MTL::Size::Make(size.width, size.height, 1),
							 MTL::Size::Make(group_width, group_height, 1));
	encoder->endEncoding();
}

void Renderer::composite(void *encoder, PixelSize viewport) {
	UNIVERSE_SIMULATION_VERIFY(impl_ != nullptr, "moved from");
	UNIVERSE_SIMULATION_VERIFY(encoder != nullptr);
	if (!impl_->image) return;
	auto *const pass = static_cast<MTL::RenderCommandEncoder *>(encoder);
	pass->setViewport({.originX = 0.0,
					   .originY = 0.0,
					   .width   = static_cast<double>(viewport.width),
					   .height  = static_cast<double>(viewport.height),
					   .znear   = 0.0,
					   .zfar    = 1.0});
	pass->setRenderPipelineState(impl_->composite_pipeline.get());
	pass->setFragmentTexture(impl_->image.get(), 0);
	pass->drawPrimitives(
		MTL::PrimitiveTypeTriangle, NS::UInteger{0}, NS::UInteger{3});
}

std::string Renderer::device_name() const {
	UNIVERSE_SIMULATION_VERIFY(impl_ != nullptr, "moved from");
	const auto pool = make_pool();
	return impl_->device->name()->utf8String();
}

} // namespace universe_simulation::render
