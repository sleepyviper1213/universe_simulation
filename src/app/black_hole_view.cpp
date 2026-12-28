#include "black_hole_view.hpp"

#include "render/frame_uniforms.hpp"
#include "render/renderer.hpp"
#include "simulation.hpp"
#include "underlay_renderer.hpp"

#include <spdlog/spdlog.h>

#include <QQuickWindow>
#include <QRunnable>
#include <QScreen>
#include <QSizeF>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <ratio>
#include <utility>

namespace universe_simulation::app {
namespace {
/// Images a second to choose the render scale for.
constexpr double TARGET_RATE = 60.0;

render::PixelSize to_pixels(const QSizeF &size) {
	// Metal has no empty textures.
	const auto count = [](double length) {
		return static_cast<std::uint32_t>(std::max(1.0, std::round(length)));
	};
	return {.width = count(size.width()), .height = count(size.height())};
}

render::DisplayInterval display_interval(const QQuickWindow &window) {
	constexpr double USUAL_RATE = 60.0;
	const QScreen *const screen = window.screen();
	const double rate = screen == nullptr ? 0.0 : screen->refreshRate();
	return render::DisplayInterval(1.0 / (rate > 0.0 ? rate : USUAL_RATE));
}
} // namespace

BlackHoleView::BlackHoleView(QQuickItem *parent) : QQuickItem(parent) {
	connect(this, &QQuickItem::windowChanged, this, &BlackHoleView::attach);
	spdlog::debug("view created");
}

BlackHoleView::~BlackHoleView() { spdlog::debug("view destroyed"); }

Simulation *BlackHoleView::simulation() const { return simulation_; }

void BlackHoleView::set_simulation(Simulation *simulation) {
	if (simulation_ == simulation) return;
	simulation_ = simulation;
	emit simulation_changed();
}

void BlackHoleView::attach(QQuickWindow *window) {
	if (window == nullptr) {
		spdlog::debug("view left its window");
		return;
	}
	spdlog::debug("view entered a window");
	// Both are emitted on the render thread while this one is blocked.
	connect(window,
			&QQuickWindow::beforeSynchronizing,
			this,
			&BlackHoleView::synchronize,
			Qt::DirectConnection);
	connect(window,
			&QQuickWindow::sceneGraphInvalidated,
			this,
			&BlackHoleView::invalidate,
			Qt::DirectConnection);
	// Every frame asks for the next one.
	connect(window, &QQuickWindow::frameSwapped, window, &QQuickWindow::update);
}

void BlackHoleView::synchronize() {
	// The signal may still come from a window this item has left.
	if (window() == nullptr || simulation_ == nullptr) return;
	spdlog::trace("frame: synchronize");

	if (renderer_ == nullptr) {
		renderer_ = new UnderlayRenderer(*window());
		connect(
			renderer_, &UnderlayRenderer::failed, this, &BlackHoleView::failed);
	}

	const UnderlayRenderer::Finished finished = renderer_->take_finished();
	simulation_->begin_frame(finished.images);
	const QSizeF viewport =
		QSizeF(window()->size()) * window()->effectiveDevicePixelRatio();
	const render::FrameUniforms uniforms =
		render::make_frame_uniforms(simulation_->scene());
	const render::DisplayInterval interval = display_interval(*window());

	if (finished.images > 0) {
		simulation_->auto_scale().add_image(
			finished.cost.nanoseconds_per_pixel);
		upscale_nanoseconds_ = finished.cost.upscale_nanoseconds;
	}
	// Aims for TARGET_RATE, or for what a slower display can show.
	const double seconds = std::max(interval.count(), 1.0 / TARGET_RATE);
	const double budget  = std::nano::den * render::GPU_SHARE * seconds;
	const double scale   = simulation_->auto_scale().choose(
		{.max_scale     = simulation_->max_render_scale(),
		 .window_pixels = std::max(1.0, viewport.width() * viewport.height()),
		 // Upscaling comes out of the same time, but must not take it all.
		 .nanoseconds = std::max(budget - upscale_nanoseconds_, budget / 2.0)},
		last_uniforms_ && render::same_picture(*last_uniforms_, uniforms));
	last_uniforms_ = uniforms;

	renderer_->set_frame({.uniforms = uniforms,
						  .image    = to_pixels(viewport * scale),
						  .viewport = to_pixels(viewport),
						  .interval = interval});
}

void BlackHoleView::invalidate() {
	spdlog::debug("scene graph invalidated");
	delete renderer_;
	renderer_ = nullptr;
}

void BlackHoleView::releaseResources() {
	// Called on the GUI thread; this item may be gone when the job runs.
	spdlog::debug("view releasing its renderer: {}",
				  renderer_ == nullptr ? "already gone"
									   : "left to the render thread");
	window()->scheduleRenderJob(
		QRunnable::create([renderer = std::exchange(renderer_, nullptr)] {
			delete renderer;
		}),
		QQuickWindow::BeforeSynchronizingStage);
}

} // namespace universe_simulation::app
