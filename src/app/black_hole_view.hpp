#pragma once

#include "simulation.hpp"

#include <QtQmlIntegration/qqmlintegration.h>

#include <QQuickItem>
#include <QString>

class QQuickWindow;

namespace universe_simulation::app {

class UnderlayRenderer;

/// Shows a simulation behind everything else in its window, whatever its own
/// size, and keeps the window redrawing.
class BlackHoleView : public QQuickItem {
	Q_OBJECT
	QML_ELEMENT
	Q_PROPERTY(universe_simulation::app::Simulation *simulation READ simulation
				   WRITE set_simulation NOTIFY simulation_changed REQUIRED)

public:
	explicit BlackHoleView(QQuickItem *parent = nullptr);
	~BlackHoleView() override;
	Q_DISABLE_COPY_MOVE(BlackHoleView)

	[[nodiscard]] Simulation *simulation() const;

	void set_simulation(Simulation *simulation);

signals:
	void simulation_changed();
	/// Metal is not available, so nothing is drawn.
	void failed(const QString &reason);

protected:
	void releaseResources() override;

private:
	void attach(QQuickWindow *window);
	void synchronize();
	void invalidate();

	Simulation *simulation_ = nullptr;
	/// Belongs to the render thread, which creates and deletes it.
	UnderlayRenderer *renderer_ = nullptr;
};

} // namespace universe_simulation::app
