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
#include <utility>

namespace universe_simulation::app {
namespace {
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

	simulation_->begin_frame(renderer_->take_finished_images());
	const QSizeF viewport =
		QSizeF(window()->size()) * window()->effectiveDevicePixelRatio();
	renderer_->set_frame(
		{.uniforms = render::make_frame_uniforms(simulation_->scene()),
		 .image    = to_pixels(viewport * simulation_->render_scale()),
		 .viewport = to_pixels(viewport),
		 .interval = display_interval(*window())});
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
