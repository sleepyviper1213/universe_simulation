#pragma once

#include "render/renderer.hpp"
#include "render/shader_types.h"

#include <QObject>
#include <QString>
#include <optional>
#include <utility>

class QQuickWindow;

namespace universe_simulation::app {

/// Draws the black hole into a Qt Quick window, beneath the QML items. Lives on
/// the scene graph's render thread.
class UnderlayRenderer final : public QObject {
	Q_OBJECT

public:
	struct Frame {
		render::FrameUniforms uniforms;
		render::PixelSize image;    ///< To trace.
		render::PixelSize viewport; ///< To stretch it over.
		render::DisplayInterval interval;
	};

	/// \param window Must outlive the renderer.
	explicit UnderlayRenderer(QQuickWindow &window);
	~UnderlayRenderer() override;
	Q_DISABLE_COPY_MOVE(UnderlayRenderer)

	/// Set what to draw from now on. Call while the GUI thread is blocked.
	void set_frame(const Frame &frame) { frame_ = frame; }

	/// Images finished since the last call. Call while the GUI thread is
	/// blocked.
	[[nodiscard]] int take_finished_images() {
		return std::exchange(finished_images_, 0);
	}

signals:
	/// Metal is not available. Emitted once; nothing is drawn after it.
	void failed(const QString &reason);

private:
	bool ensure_renderer();
	void trace();
	void composite();

	QQuickWindow &window_;
	std::optional<render::Renderer> renderer_;
	bool failed_ = false;
	std::optional<Frame> frame_;
	int finished_images_ = 0;
};

} // namespace universe_simulation::app
