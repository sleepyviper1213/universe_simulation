#include "renderer.hpp"

#include "core/config.hpp"
#include "core/error/verify.hpp"
#include "frame_uniforms.hpp"
#include "shader_types.h"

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
#include <functional>
#include <memory>
#include <numeric>
#include <optional>
#include <random>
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

/// Random numbers for value_noise() in noise.h, the same in every run. Null if
/// there is no memory for them.
NS::SharedPtr<MTL::Texture> make_noise(MTL::Device &device) {
	constexpr std::size_t SIZE = NOISE_SIZE;
	std::vector<std::uint8_t> values(SIZE * SIZE * SIZE);
	// Not std::uniform_int_distribution, which differs between libraries.
	std::mt19937 random; // NOLINT(cert-msc32-c,cert-msc51-cpp): no secret
	std::ranges::generate(
		values, [&] { return static_cast<std::uint8_t>(random() >> 24U); });

	const auto descriptor =
		NS::TransferPtr(MTL::TextureDescriptor::alloc()->init());
	descriptor->setTextureType(MTL::TextureType3D);
	descriptor->setPixelFormat(MTL::PixelFormatR8Unorm);
	descriptor->setWidth(SIZE);
	descriptor->setHeight(SIZE);
	descriptor->setDepth(SIZE);
	descriptor->setUsage(MTL::TextureUsageShaderRead);
	descriptor->setStorageMode(MTL::StorageModeShared);
	auto texture = NS::TransferPtr(device.newTexture(descriptor.get()));
	if (texture)
		texture->replaceRegion(MTL::Region::Make3D(0, 0, 0, SIZE, SIZE, SIZE),
							   0,
							   0,
							   values.data(),
							   SIZE,
							   SIZE * SIZE);
	return texture;
}

/// What to do about the rays of an image.
enum class RayUse : std::uint8_t {
	Trace,  ///< Trace them.
	Record, ///< Trace them and keep them.
	Replay, ///< Take those kept, and only shade the disk again.
};

/// The kernels of black_hole.metal.
struct Kernels {
	using Pipeline = NS::SharedPtr<MTL::ComputePipelineState>;

	Pipeline trace;
	Pipeline record;
	Pipeline replay;

	[[nodiscard]] const MTL::ComputePipelineState *get(RayUse use) const {
		switch (use) {
		case RayUse::Trace: return trace.get();
		case RayUse::Record: return record.get();
		case RayUse::Replay: return replay.get();
		}
		UNIVERSE_SIMULATION_UNREACHABLE();
	}
};

std::expected<Kernels::Pipeline, RenderError>
make_kernel(MTL::Device &device, MTL::Library &library, const char *name,
			bool rotating, bool recording) {
	const auto constants =
		NS::TransferPtr(MTL::FunctionConstantValues::alloc()->init());
	constants->setConstantValue(&rotating, MTL::DataTypeBool, NS::UInteger{0});
	constants->setConstantValue(&recording, MTL::DataTypeBool, NS::UInteger{1});
	NS::Error *error  = nullptr;
	const auto kernel = NS::TransferPtr(
		library.newFunction(to_ns_string(name), constants.get(), &error));
	if (!kernel)
		return std::unexpected(make_error(RenderErrorKind::Pipeline, error));
	auto pipeline =
		NS::TransferPtr(device.newComputePipelineState(kernel.get(), &error));
	if (!pipeline)
		return std::unexpected(make_error(RenderErrorKind::Pipeline, error));
	return pipeline;
}

/// \param rotating Whether they are for a hole that rotates.
std::expected<Kernels, RenderError>
make_kernels(MTL::Device &device, MTL::Library &library, bool rotating) {
	auto trace =
		make_kernel(device, library, "render_black_hole", rotating, false);
	if (!trace) return std::unexpected(trace.error());
	auto record =
		make_kernel(device, library, "render_black_hole", rotating, true);
	if (!record) return std::unexpected(record.error());
	auto replay =
		make_kernel(device, library, "replay_black_hole", rotating, false);
	if (!replay) return std::unexpected(replay.error());
	return Kernels{.trace  = std::move(*trace),
				   .record = std::move(*record),
				   .replay = std::move(*replay)};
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
	case RenderErrorKind::Noise: return "no memory for the noise";
	}
	UNIVERSE_SIMULATION_UNREACHABLE();
}

struct Renderer::Impl {
	/// Room for an image of up to the size of the window. A smaller one fills
	/// the top left corner, so that the render scale can change at no cost.
	struct Image {
		NS::SharedPtr<MTL::Texture> texture;
		PixelSize room;
	};

	/// An image to show.
	struct Picture {
		std::shared_ptr<const Image> image;
		PixelSize size;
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

		/// Whether the rays of one image serve for the other.
		[[nodiscard]] bool shares_rays_with(const Subject &other) const {
			return size == other.size && same_paths(uniforms, other.uniforms);
		}
	};

	/// An image on its way. The completion handlers of its strips share it, on
	/// threads of Metal's.
	struct Trace {
		std::shared_ptr<const Image> image;
		PixelSize size{};
		FrameUniforms uniforms{};
		RayUse use                                = RayUse::Trace;
		const MTL::ComputePipelineState *pipeline = nullptr;
		std::uint32_t rows                        = 0;   ///< In a strip.
		double nanoseconds_per_strip              = 0.0; ///< Expected.
		std::uint32_t strips_submitted            = 0;
		std::uint32_t next_row = 0; ///< The first not submitted yet.
		/// Not finished, whether submitted or not.
		std::atomic<std::uint32_t> strips_left    = 0;
		std::atomic<std::uint32_t> strips_done    = 0;
		std::atomic<std::int64_t> gpu_nanoseconds = 0;
		std::atomic<bool> failed                  = false;

		[[nodiscard]] bool is_submitted() const {
			return next_row >= size.height;
		}
	};

	NS::SharedPtr<MTL::Device> device;
	NS::SharedPtr<MTL::CommandQueue> host_queue;
	/// Not the host's: its frames would wait there for the tracing to end.
	NS::SharedPtr<MTL::CommandQueue> trace_queue;
	Kernels still_kernels;
	Kernels rotating_kernels;
	NS::SharedPtr<MTL::RenderPipelineState> composite_pipeline;
	NS::SharedPtr<MTL::Texture> noise;
	/// A CachedRay for each pixel of `recorded`. Null until the camera first
	/// rests. Metal keeps the images that write and read it in order.
	NS::SharedPtr<MTL::Buffer> rays;

	/// Every image for the current window. One is free when only this list
	/// holds it.
	std::vector<std::shared_ptr<const Image>> images;
	std::optional<Picture> finished;            ///< The one to show.
	std::deque<std::shared_ptr<Trace>> running; ///< Oldest first.
	std::optional<Subject> newest;              ///< Of the image begun last.
	std::optional<Subject> recorded;            ///< Whose rays are kept.
	double allowance = 0.0; ///< Nanoseconds of GPU time left to fill.
	double nanoseconds_per_pixel        = FIRST_GUESS_PER_PIXEL; ///< Traced.
	double replay_nanoseconds_per_pixel = FIRST_GUESS_PER_PIXEL;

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

	/// An image for \p window that neither a trace nor the window uses. Null if
	/// there is no memory for one.
	std::shared_ptr<const Image> free_image(PixelSize window) {
		// Whoever else holds one keeps it alive.
		std::erase_if(images,
					  [&](const auto &image) { return image->room != window; });
		// Only this thread hands out references, so a count of one stays one.
		const auto free = std::ranges::find_if(
			images, [](const auto &image) { return image.use_count() == 1; });
		if (free != images.end()) return *free;

		MTL::TextureDescriptor *const descriptor =
			MTL::TextureDescriptor::texture2DDescriptor(
				MTL::PixelFormatRGBA8Unorm, window.width, window.height, false);
		descriptor->setUsage(MTL::TextureUsageShaderRead |
							 MTL::TextureUsageShaderWrite);
		descriptor->setStorageMode(MTL::StorageModePrivate);
		auto texture = NS::TransferPtr(device->newTexture(descriptor));
		if (!texture) return nullptr;
		spdlog::debug("new image, {}x{}", window.width, window.height);
		return images.emplace_back(std::make_shared<const Image>(
			Image{.texture = std::move(texture), .room = window}));
	}

	/// Take over the traces that the GPU is done with.
	/// \return Whether there is a new image to show.
	bool collect() {
		bool any = false;
		while (!running.empty() && running.front()->strips_left.load(
									   std::memory_order_acquire) == 0) {
			const std::shared_ptr<Trace> done = running.front();
			running.pop_front();
			if (done->failed) {
				spdlog::error("the GPU gave up on an image");
				newest.reset(); // so that it is tried again
				recorded.reset();
				continue;
			}
			const auto nanoseconds =
				static_cast<double>(done->gpu_nanoseconds.load());
			cost_per_pixel(done->use) = nanoseconds / pixel_count(done->size);
			finished = Picture{.image = done->image, .size = done->size};
			any      = true;
			spdlog::trace("image finished, {:.1f} ms of GPU time",
						  nanoseconds * 1e-6);
		}
		return any;
	}

	double &cost_per_pixel(RayUse use) {
		return use == RayUse::Replay ? replay_nanoseconds_per_pixel
									 : nanoseconds_per_pixel;
	}

	/// Make room for the rays of an image of \p size.
	/// \return Whether there was memory for them.
	bool reserve_rays(PixelSize size) {
		const NS::UInteger bytes =
			NS::UInteger{size.width} * size.height * CACHED_RAY_BYTES;
		if (rays && rays->length() >= bytes) return true;
		rays = NS::TransferPtr(
			device->newBuffer(bytes, MTL::ResourceStorageModePrivate));
		if (!rays) spdlog::warn("no memory to keep {} bytes of rays", bytes);
		return static_cast<bool>(rays);
	}

	/// Decide about the rays of an image that shows \p subject, the next to
	/// begin. They are kept from the second image of a view on, so that a
	/// moving camera does not pay for it.
	RayUse choose_use(const Subject &subject) {
		if (recorded && recorded->shares_rays_with(subject))
			return RayUse::Replay;
		if (!newest || !newest->shares_rays_with(subject)) return RayUse::Trace;
		recorded.reset(); // about to be overwritten
		if (!reserve_rays(subject.size)) return RayUse::Trace;
		recorded = subject;
		return RayUse::Record;
	}

	/// Rows in a threadgroup as wide as the GPU executes at once.
	static std::uint32_t
	group_height(const MTL::ComputePipelineState &pipeline) {
		return static_cast<std::uint32_t>(
			pipeline.maxTotalThreadsPerThreadgroup() /
			pipeline.threadExecutionWidth());
	}

	/// How to cut an image so that a strip takes about STRIP_NANOSECONDS.
	/// \param nanoseconds That it is expected to take in all.
	static std::uint32_t rows_per_strip(PixelSize size, double nanoseconds,
										std::uint32_t group_height) {
		const double strips = std::clamp(
			std::ceil(nanoseconds / STRIP_NANOSECONDS), 1.0, MAX_STRIPS);
		const auto rows =
			static_cast<std::uint32_t>(std::ceil(size.height / strips));
		// Whole threadgroups, which use the GPU best.
		return (rows + group_height - 1) / group_height * group_height;
	}

	/// Prepare an image that shows \p subject. The GPU has no work on it yet.
	/// \return Whether there was memory for one.
	bool start(const Subject &subject) {
		const PixelSize size = subject.size;
		auto image           = free_image(subject.window);
		if (!image) {
			spdlog::error(
				"no memory for an image of {}x{}", size.width, size.height);
			return false;
		}
		const auto trace = std::make_shared<Trace>();
		trace->image     = std::move(image);
		trace->size      = size;
		trace->uniforms  = subject.uniforms;
		trace->use       = choose_use(subject);
		trace->pipeline =
			(subject.uniforms.look.z > 0.0F ? rotating_kernels : still_kernels)
				.get(trace->use);
		const double expected = cost_per_pixel(trace->use) * pixel_count(size);
		trace->rows =
			rows_per_strip(size, expected, group_height(*trace->pipeline));
		trace->strips_left = (size.height + trace->rows - 1) / trace->rows;
		trace->nanoseconds_per_strip = expected / trace->strips_left;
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
		encoder->setComputePipelineState(trace->pipeline);
		encoder->setBytes(&trace->uniforms, sizeof trace->uniforms, 0);
		encoder->setBytes(&first, sizeof first, 1);
		encoder->setBytes(&size, sizeof size, 2);
		if (trace->use != RayUse::Trace) encoder->setBuffer(rays.get(), 0, 3);
		encoder->setTexture(trace->image->texture.get(), 0);
		encoder->setTexture(noise.get(), 1);
		encoder->dispatchThreads(
			MTL::Size::Make(
				size.width, std::min(trace->rows, size.height - first), 1),
			MTL::Size::Make(trace->pipeline->threadExecutionWidth(),
							group_height(*trace->pipeline),
							1));
		encoder->endEncoding();
		++trace->strips_submitted;
		buffer->addCompletedHandler([trace](MTL::CommandBuffer *done) {
			if (done->status() == MTL::CommandBufferStatusError)
				trace->failed = true;
			trace->gpu_nanoseconds += static_cast<std::int64_t>(
				(done->GPUEndTime() - done->GPUStartTime()) * 1e9);
			++trace->strips_done;
			// Last: collect() reads the others once this is zero.
			trace->strips_left.fetch_sub(1, std::memory_order_release);
		});
		buffer->commit();
	}

	/// GPU time that what was submitted and is not finished should still take.
	[[nodiscard]] double backlog_nanoseconds() const {
		return std::transform_reduce(running.begin(),
									 running.end(),
									 0.0,
									 std::plus{},
									 [](const std::shared_ptr<Trace> &trace) {
										 return trace->nanoseconds_per_strip *
												(trace->strips_submitted -
												 trace->strips_done);
									 });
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
			// A strip longer than the share gets a frame to itself.
			const double cost = std::min(trace->nanoseconds_per_strip, share);
			if (cost > room) return;
			submit_strip(trace);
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

	auto still_kernels =
		make_kernels(*impl->device.get(), *library.get(), false);
	if (!still_kernels) return std::unexpected(still_kernels.error());
	impl->still_kernels = std::move(*still_kernels);

	auto rotating_kernels =
		make_kernels(*impl->device.get(), *library.get(), true);
	if (!rotating_kernels) return std::unexpected(rotating_kernels.error());
	impl->rotating_kernels = std::move(*rotating_kernels);

	auto composite_pipeline =
		make_composite_pipeline(*impl->device.get(), *library.get());
	if (!composite_pipeline) return std::unexpected(composite_pipeline.error());
	impl->composite_pipeline = std::move(*composite_pipeline);

	impl->noise = make_noise(*impl->device.get());
	if (!impl->noise)
		return std::unexpected(make_error(RenderErrorKind::Noise));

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
	impl_->submit({.uniforms = uniforms, .size = size, .window = window},
				  interval);
	return finished;
}

double Renderer::nanoseconds_per_pixel() const {
	UNIVERSE_SIMULATION_VERIFY(impl_ != nullptr, "moved from");
	return impl_->nanoseconds_per_pixel;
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
	const Float4 part = filled_part(picture.size, picture.image->room);
	pass->setFragmentTexture(picture.image->texture.get(), 0);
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
