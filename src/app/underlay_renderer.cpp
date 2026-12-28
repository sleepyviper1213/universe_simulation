#include "underlay_renderer.hpp"

#include "render/renderer.hpp"

#include <spdlog/spdlog.h>

#include <QCoreApplication>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <utility>

namespace universe_simulation::app {
namespace {
/// Where CMake put the compiled shaders in the bundle.
QString shader_library_path() {
	return QCoreApplication::applicationDirPath() +
		   QStringLiteral("/../Resources/black_hole.metallib");
}

void *resource(QQuickWindow &window, QSGRendererInterface::Resource which) {
	return window.rendererInterface()->getResource(&window, which);
}
} // namespace

UnderlayRenderer::UnderlayRenderer(QQuickWindow &window) : window_(window) {
	// Direct: these are emitted on the render thread, amid a frame.
	connect(
		&window,
		&QQuickWindow::beforeRendering,
		this,
		[this] { trace(); },
		Qt::DirectConnection);
	connect(
		&window,
		&QQuickWindow::beforeRenderPassRecording,
		this,
		[this] { composite(); },
		Qt::DirectConnection);
	spdlog::debug("underlay renderer created");
}

UnderlayRenderer::~UnderlayRenderer() {
	spdlog::debug("underlay renderer destroyed");
}

bool UnderlayRenderer::ensure_renderer() {
	if (renderer_) return true;
	if (failed_) return false;

	auto created = render::Renderer::create(
		{.device = resource(window_, QSGRendererInterface::DeviceResource),
		 .queue =
			 resource(window_, QSGRendererInterface::CommandQueueResource)},
		shader_library_path().toStdString());
	if (!created) {
		failed_ = true;
		spdlog::error("cannot render: {}", format_as(created.error()));
		emit failed(QString::fromStdString(format_as(created.error())));
		return false;
	}
	renderer_.emplace(std::move(*created));
	spdlog::info("rendering on {}", renderer_->device_name());
	return true;
}

void UnderlayRenderer::trace() {
	if (!frame_ || !ensure_renderer()) return;
	spdlog::trace(
		"frame: trace {}x{}", frame_->image.width, frame_->image.height);
	if (renderer_->trace(frame_->uniforms,
						 frame_->image,
						 frame_->viewport,
						 frame_->interval)) {
		++finished_.images;
		finished_.nanoseconds_per_pixel = renderer_->nanoseconds_per_pixel();
	}
}

void UnderlayRenderer::composite() {
	if (!frame_ || !renderer_) return;
	spdlog::trace("frame: composite");
	window_.beginExternalCommands();
	renderer_->composite(
		resource(window_, QSGRendererInterface::CommandListResource),
		resource(window_, QSGRendererInterface::CommandEncoderResource),
		frame_->viewport);
	window_.endExternalCommands();
}

} // namespace universe_simulation::app
