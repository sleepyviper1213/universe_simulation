#include "renderer.hpp"

#include "core/config.hpp"
#include "core/error/verify.hpp"
#include "frame_uniforms.hpp"
#include "pixel_size.hpp"
#include "shader_types.h"
#include "upscaler.hpp"

#include <Foundation/Foundation.hpp>
#include <Metal/Metal.hpp>
#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <expected>
#include <memory>
#include <optional>
#include <ratio>
#include <string>
#include <utility>
#include <vector>

namespace universe_simulation::render {
namespace {
/// GPU time to aim for in a strip. The desktop has about 8 ms for a frame on a
/// 120 Hz display, and may have to wait for a strip to end.
constexpr double STRIP_NANOSECONDS = 1e6;
/// Well below the 64 unfinished buffers at which a queue blocks.
constexpr double MAX_STRIPS = 32.0;
/// Images in the works at once: the time one leaves of a frame goes to the
/// next.
constexpr std::size_t MAX_RUNNING = 2;
/// Until the first image is measured.
constexpr double FIRST_GUESS_PER_PIXEL = 5.0;
constexpr double FIRST_GUESS_UPSCALE   = 1.5e6;
/// The most that upscaling may take of what tracing the whole window would.
/// Beyond that, the time is better spent on tracing more pixels.
constexpr double MAX_UPSCALE_SHARE = 0.1;
/// Images to judge that by. The first ones take longer.
constexpr int UPSCALE_TRIAL = 5;
/// Frames that the window must keep its size before there is an upscaler for
/// it: making one takes too long to do in every frame of a resize.
constexpr int SETTLED_FRAMES            = 15;
constexpr MTL::PixelFormat IMAGE_FORMAT = MTL::PixelFormatRGBA8Unorm;

double pixel_count(PixelSize size) {
	return static_cast<double>(size.width) * static_cast<double>(size.height);
}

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

/// What show_image() needs to show the top left corner of a texture: its size
/// as a fraction, and the last point that no pixel outside it bleeds into.
Float4 filled_part(PixelSize filled, PixelSize texture) {
	const auto width  = static_cast<float>(texture.width);
	const auto height = static_cast<float>(texture.height);
	return {.x = static_cast<float>(filled.width) / width,
			.y = static_cast<float>(filled.height) / height,
			.z = (static_cast<float>(filled.width) - 0.5F) / width,
			.w = (static_cast<float>(filled.height) - 0.5F) / height};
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
	case RenderErrorKind::Queue: return "Metal has no command queue left";
	case RenderErrorKind::ShaderLibrary:
		return fmt::format("cannot load the shaders: {}", error.quoted);
	case RenderErrorKind::Pipeline:
		return fmt::format("cannot build a pipeline: {}", error.quoted);
	}
	UNIVERSE_SIMULATION_UNREACHABLE();
}

struct Renderer::Impl {
	/// Room for an image of up to the size of the window. A smaller one fills
	/// the top left corner, so that the render scale can change at no cost.
	struct Image {
		NS::SharedPtr<MTL::Texture> traced;
		NS::SharedPtr<MTL::Texture> upscaled; ///< Null without an upscaler.
		PixelSize room;
	};

	/// An image to show.
	struct Picture {
		std::shared_ptr<const Image> image;
		PixelSize size; ///< Of what was traced.
		bool upscaled;
	};

	/// What an image shows, and how large.
	struct Subject {
		FrameUniforms uniforms;
		PixelSize size;
		PixelSize window;

		friend bool operator==(const Subject &a, const Subject &b) {
			return a.size == b.size && a.window == b.window &&
				   same_picture(a.uniforms, b.uniforms);
		}
	};

	/// An image on its way. The completion handlers of its strips share it, on
	/// threads of Metal's.
	struct Trace {
		std::shared_ptr<const Image> image;
		PixelSize size{};
		FrameUniforms uniforms{};
		/// To use once it is traced, if any. The renderer may have another by
		/// then, as the window may have another size.
		std::shared_ptr<const Upscaler> upscaler;
		bool upscale_submitted         = false;
		std::uint32_t rows             = 0;   ///< In a strip.
		double nanoseconds_per_strip   = 0.0; ///< Expected.
		std::uint32_t strips_submitted = 0;
		std::uint32_t next_row         = 0;   ///< The first not submitted yet.
		/// Strips, and the upscaling, that are not finished, whether submitted
		/// or not.
		std::atomic<std::uint32_t> parts_left         = 0;
		std::atomic<std::uint32_t> strips_done        = 0;
		std::atomic<std::int64_t> gpu_nanoseconds     = 0; ///< Of the strips.
		std::atomic<std::int64_t> upscale_nanoseconds = 0;
		std::atomic<bool> upscale_done                = false;
		std::atomic<bool> failed                      = false;

		[[nodiscard]] bool is_traced() const { return next_row >= size.height; }

		[[nodiscard]] bool is_submitted() const {
			return is_traced() && (!upscaler || upscale_submitted);
		}
	};

	NS::SharedPtr<MTL::Device> device;
	NS::SharedPtr<MTL::CommandQueue> host_queue;
	/// Not the host's: its frames would wait there for the tracing to end.
	NS::SharedPtr<MTL::CommandQueue> trace_queue;
	NS::SharedPtr<MTL::ComputePipelineState> trace_pipeline;
	NS::SharedPtr<MTL::RenderPipelineState> composite_pipeline;

	std::shared_ptr<const Upscaler> upscaler; ///< Null if there is none (yet).
	PixelSize window{};
	int settled_frames  = 0;    ///< For which the window had this size.
	int upscaled_images = 0;
	bool upscaling_pays = true; ///< As far as is known.

	/// Every image for the current window. One is free when only this list
	/// holds it.
	std::vector<std::shared_ptr<const Image>> images;
	std::optional<Picture> finished;            ///< The one to show.
	std::deque<std::shared_ptr<Trace>> running; ///< Oldest first.
	std::optional<Subject> newest;              ///< Of the image begun last.
	double allowance = 0.0; ///< Nanoseconds of GPU time left to fill.
	double nanoseconds_per_pixel = FIRST_GUESS_PER_PIXEL;
	double upscale_nanoseconds   = FIRST_GUESS_UPSCALE;

	/**
	 * Block until the GPU is done with every frame the host committed so far.
	 *
	 * Qt's command buffers do not retain what they use, so nothing here may be
	 * released before that. A queue runs its buffers in order: once an empty
	 * one completes, so have those before it.
	 */
	void wait_for_host() const {
		spdlog::debug("waiting for the GPU");
		const auto pool                = make_pool();
		MTL::CommandBuffer *const last = host_queue->commandBuffer();
		last->commit();
		last->waitUntilCompleted();
	}

	/// Null if there is no memory for one.
	[[nodiscard]] NS::SharedPtr<MTL::Texture>
	new_texture(PixelSize size, MTL::TextureUsage usage) const {
		MTL::TextureDescriptor *const descriptor =
			MTL::TextureDescriptor::texture2DDescriptor(
				IMAGE_FORMAT, size.width, size.height, false);
		descriptor->setUsage(usage | MTL::TextureUsageShaderRead);
		descriptor->setStorageMode(MTL::StorageModePrivate);
		return NS::TransferPtr(device->newTexture(descriptor));
	}

	/// Keep the upscaler to the size of the window. Call once a frame.
	void fit_upscaler(PixelSize size) {
		settled_frames = size == window ? settled_frames + 1 : 0;
		window         = size;
		if (upscaler && upscaler->output() != size) upscaler.reset();
		// Once: where there is none, there will be none in the next frame.
		if (settled_frames != SETTLED_FRAMES || !upscaling_pays) return;
		upscaler = Upscaler::create(device.get(), size);
		if (!upscaler) {
			spdlog::debug("no MetalFX: stretching images instead");
			return;
		}
		spdlog::info(
			"upscaling to {}x{} with MetalFX", size.width, size.height);
		newest.reset(); // so that a still picture is upscaled too
	}

	/// Give up upscaling for good if it costs more than it is worth. Both costs
	/// are of the same image, so the speed the GPU runs at does not matter.
	void judge_upscaling() {
		const double share =
			upscale_nanoseconds / (nanoseconds_per_pixel * pixel_count(window));
		upscaling_pays = share <= MAX_UPSCALE_SHARE;
		spdlog::info("MetalFX takes {:.0f}% of the time to trace the whole "
					 "window: {}",
					 share * 100.0,
					 upscaling_pays ? "worth it" : "tracing more instead");
		if (!upscaling_pays) upscaler.reset();
	}

	/// An image for the window that neither a trace nor the window uses. Null
	/// if there is no memory for one.
	std::shared_ptr<const Image> free_image() {
		const bool upscaled = upscaler != nullptr;
		// Whoever else holds one keeps it alive.
		std::erase_if(images, [&](const auto &image) {
			return image->room != window ||
				   static_cast<bool>(image->upscaled) != upscaled;
		});
		// Only this thread hands out references, so a count of one stays one.
		const auto free = std::ranges::find_if(
			images, [](const auto &image) { return image.use_count() == 1; });
		if (free != images.end()) return *free;

		Image image{
			.traced = new_texture(window,
								  MTL::TextureUsageShaderWrite |
									  (upscaled ? upscaler->input_usage() : 0)),
			.upscaled = {},
			.room     = window};
		if (upscaled)
			image.upscaled = new_texture(window, upscaler->output_usage());
		if (!image.traced || (upscaled && !image.upscaled)) return nullptr;
		spdlog::debug("new image, {}x{}", window.width, window.height);
		return images.emplace_back(
			std::make_shared<const Image>(std::move(image)));
	}

	/// Take over the traces that the GPU is done with.
	/// \return Whether there is a new image to show.
	bool collect() {
		bool any = false;
		while (!running.empty() && running.front()->parts_left.load(
									   std::memory_order_acquire) == 0) {
			const std::shared_ptr<Trace> done = running.front();
			running.pop_front();
			if (done->failed) {
				spdlog::error("the GPU gave up on an image");
				newest.reset(); // so that it is tried again
				continue;
			}
			const auto nanoseconds =
				static_cast<double>(done->gpu_nanoseconds.load());
			nanoseconds_per_pixel = nanoseconds / pixel_count(done->size);
			finished = Picture{.image    = done->image,
							   .size     = done->size,
							   .upscaled = done->upscaler != nullptr};
			if (done->upscaler)
				upscale_nanoseconds =
					static_cast<double>(done->upscale_nanoseconds.load());
			if (done->upscaler && ++upscaled_images == UPSCALE_TRIAL)
				judge_upscaling();
			any = true;
			spdlog::trace(
				"image finished, {:.1f} ms of GPU time and {:.1f} to upscale",
				nanoseconds * 1e-6,
				static_cast<double>(done->upscale_nanoseconds.load()) * 1e-6);
		}
		return any;
	}

	/// Rows in a threadgroup as wide as the GPU executes at once.
	[[nodiscard]] std::uint32_t group_height() const {
		return static_cast<std::uint32_t>(
			trace_pipeline->maxTotalThreadsPerThreadgroup() /
			trace_pipeline->threadExecutionWidth());
	}

	/// How to cut an image so that a strip takes about STRIP_NANOSECONDS.
	[[nodiscard]] std::uint32_t
	rows_per_strip(PixelSize size, std::uint32_t group_height) const {
		const double expected = nanoseconds_per_pixel * pixel_count(size);
		const double strips   = std::clamp(
			std::ceil(expected / STRIP_NANOSECONDS), 1.0, MAX_STRIPS);
		const auto rows =
			static_cast<std::uint32_t>(std::ceil(size.height / strips));
		// Whole threadgroups, which use the GPU best.
		return (rows + group_height - 1) / group_height * group_height;
	}

	/// Prepare an image that shows \p subject. The GPU has no work on it yet.
	/// \return Whether there was memory for one.
	bool start(const Subject &subject) {
		const PixelSize size = subject.size;
		auto image           = free_image();
		if (!image) {
			spdlog::error(
				"no memory for an image of {}x{}", size.width, size.height);
			return false;
		}
		const auto trace = std::make_shared<Trace>();
		// One of the full size has nothing to gain.
		if (image->upscaled && size != window) trace->upscaler = upscaler;
		trace->image    = std::move(image);
		trace->size     = size;
		trace->uniforms = subject.uniforms;
		trace->rows     = rows_per_strip(size, group_height());
		const std::uint32_t strips =
			(size.height + trace->rows - 1) / trace->rows;
		trace->parts_left = strips + (trace->upscaler ? 1 : 0);
		trace->nanoseconds_per_strip =
			nanoseconds_per_pixel * pixel_count(size) / strips;
		running.push_back(trace);
		newest = subject;
		return true;
	}

	/// Hand the GPU the next strip of \p trace.
	void submit_strip(const std::shared_ptr<Trace> &trace) {
		const PixelSize size      = trace->size;
		const std::uint32_t first = trace->next_row;
		trace->next_row += trace->rows;
		// Each strip in a buffer of its own: between two of them the GPU can
		// turn to other work, such as the rest of the desktop.
		MTL::CommandBuffer *const buffer = trace_queue->commandBuffer();
		MTL::ComputeCommandEncoder *const encoder =
			buffer->computeCommandEncoder();
		encoder->setComputePipelineState(trace_pipeline.get());
		encoder->setBytes(&trace->uniforms, sizeof trace->uniforms, 0);
		encoder->setBytes(&first, sizeof first, 1);
		encoder->setBytes(&size, sizeof size, 2);
		encoder->setTexture(trace->image->traced.get(), 0);
		encoder->dispatchThreads(
			MTL::Size::Make(
				size.width, std::min(trace->rows, size.height - first), 1),
			MTL::Size::Make(
				trace_pipeline->threadExecutionWidth(), group_height(), 1));
		encoder->endEncoding();
		++trace->strips_submitted;
		buffer->addCompletedHandler([trace](MTL::CommandBuffer *done) {
			if (done->status() == MTL::CommandBufferStatusError)
				trace->failed = true;
			trace->gpu_nanoseconds += static_cast<std::int64_t>(
				(done->GPUEndTime() - done->GPUStartTime()) * 1e9);
			++trace->strips_done;
			// Last: collect() reads the others once this is zero.
			trace->parts_left.fetch_sub(1, std::memory_order_release);
		});
		buffer->commit();
	}

	/// Have the GPU enlarge the image of \p trace, after its strips.
	void submit_upscale(const std::shared_ptr<Trace> &trace) {
		MTL::CommandBuffer *const buffer = trace_queue->commandBuffer();
		trace->upscaler->encode(buffer,
								trace->image->traced.get(),
								trace->size,
								trace->image->upscaled.get());
		trace->upscale_submitted = true;
		buffer->addCompletedHandler([trace](MTL::CommandBuffer *done) {
			if (done->status() == MTL::CommandBufferStatusError)
				trace->failed = true;
			trace->upscale_nanoseconds = static_cast<std::int64_t>(
				(done->GPUEndTime() - done->GPUStartTime()) * 1e9);
			trace->upscale_done = true;
			trace->parts_left.fetch_sub(1, std::memory_order_release);
		});
		buffer->commit();
	}

	/// GPU time that what was submitted and is not finished should still take.
	[[nodiscard]] double backlog_nanoseconds() const {
		double sum = 0.0;
		for (const auto &trace : running) {
			sum += trace->nanoseconds_per_strip *
				   (trace->strips_submitted - trace->strips_done);
			if (trace->upscale_submitted && !trace->upscale_done)
				sum += upscale_nanoseconds;
		}
		return sum;
	}

	/// Fill this frame's share of the GPU: first with the rest of the images
	/// begun, then with a new one, if it would show anything new.
	void submit(const Subject &subject, DisplayInterval interval) {
		const double share = std::nano::den * GPU_SHARE * interval.count();
		// What is too little for a strip is kept for the next frame. No more
		// than that: unused time does not add up to a burst.
		allowance   = std::min(allowance, STRIP_NANOSECONDS) + share;
		double room = std::min(
			allowance, share + STRIP_NANOSECONDS - backlog_nanoseconds());
		while (true) {
			if (running.empty() || running.back()->is_submitted()) {
				// Begun without room to go on, it would be out of date.
				if (room < STRIP_NANOSECONDS) return;
				if (running.size() >= MAX_RUNNING || newest == subject ||
					!start(subject))
					return;
			}
			const std::shared_ptr<Trace> &trace = running.back();
			// A part longer than the share gets a frame to itself.
			const double cost =
				std::min(trace->is_traced() ? upscale_nanoseconds
											: trace->nanoseconds_per_strip,
						 share);
			if (cost > room) return;
			if (trace->is_traced()) submit_upscale(trace);
			else submit_strip(trace);
			room -= cost;
			allowance -= cost;
		}
	}
};

Renderer::Renderer(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

Renderer::Renderer(Renderer &&) noexcept            = default;
Renderer &Renderer::operator=(Renderer &&) noexcept = default;

Renderer::~Renderer() {
	// Null after a move: then another object owns the Metal objects.
	if (!impl_) return;
	impl_->wait_for_host();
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
	impl->host_queue =
		NS::RetainPtr(static_cast<MTL::CommandQueue *>(context.queue));
	impl->trace_queue = NS::TransferPtr(impl->device->newCommandQueue());
	if (!impl->trace_queue)
		return std::unexpected(make_error(RenderErrorKind::Queue));
	impl->trace_queue->setLabel(to_ns_string("Black hole tracing"));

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

bool Renderer::trace(const FrameUniforms &uniforms, PixelSize size,
					 PixelSize window, DisplayInterval interval) {
	UNIVERSE_SIMULATION_VERIFY(impl_ != nullptr, "moved from");
	UNIVERSE_SIMULATION_VERIFY(size.width > 0 && size.height > 0,
							   "Metal has no empty textures");
	UNIVERSE_SIMULATION_VERIFY(size.width <= window.width &&
							   size.height <= window.height);
	UNIVERSE_SIMULATION_VERIFY(interval.count() > 0.0);
	const auto pool     = make_pool();
	const bool finished = impl_->collect();
	impl_->fit_upscaler(window);
	impl_->submit({.uniforms = uniforms, .size = size, .window = window},
				  interval);
	return finished;
}

ImageCost Renderer::cost() const {
	UNIVERSE_SIMULATION_VERIFY(impl_ != nullptr, "moved from");
	return {.nanoseconds_per_pixel = impl_->nanoseconds_per_pixel,
			.upscale_nanoseconds =
				impl_->upscaler ? impl_->upscale_nanoseconds : 0.0};
}

void Renderer::composite(void *command_buffer, void *encoder,
						 PixelSize viewport) {
	UNIVERSE_SIMULATION_VERIFY(impl_ != nullptr, "moved from");
	UNIVERSE_SIMULATION_VERIFY(command_buffer != nullptr);
	UNIVERSE_SIMULATION_VERIFY(encoder != nullptr);
	if (!impl_->finished) return;
	// Holds the image until the GPU has drawn this frame: until then no trace
	// may write to it, and it must not be released.
	static_cast<MTL::CommandBuffer *>(command_buffer)
		->addCompletedHandler(
			[image = impl_->finished->image](MTL::CommandBuffer * /*done*/) {});
	auto *const pass = static_cast<MTL::RenderCommandEncoder *>(encoder);
	pass->setViewport({.originX = 0.0,
					   .originY = 0.0,
					   .width   = static_cast<double>(viewport.width),
					   .height  = static_cast<double>(viewport.height),
					   .znear   = 0.0,
					   .zfar    = 1.0});
	pass->setRenderPipelineState(impl_->composite_pipeline.get());
	const Impl::Picture &picture = *impl_->finished;
	const Impl::Image &image     = *picture.image;
	pass->setFragmentTexture(
		picture.upscaled ? image.upscaled.get() : image.traced.get(), 0);
	const Float4 part =
		filled_part(picture.upscaled ? image.room : picture.size, image.room);
	pass->setFragmentBytes(&part, sizeof part, 0);
	pass->drawPrimitives(
		MTL::PrimitiveTypeTriangle, NS::UInteger{0}, NS::UInteger{3});
}

std::string Renderer::device_name() const {
	UNIVERSE_SIMULATION_VERIFY(impl_ != nullptr, "moved from");
	const auto pool = make_pool();
	return impl_->device->name()->utf8String();
}

} // namespace universe_simulation::render
