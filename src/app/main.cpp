#include "core/version.hpp"

#include <spdlog/cfg/env.h>
#include <spdlog/spdlog.h>

#include <QColorSpace>
#include <QGuiApplication>
#include <QLatin1StringView>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSurfaceFormat>
#include <cstdlib>

int main(int argc, char **argv) {
	// With the thread: the GUI and the render thread hand objects over.
	spdlog::set_pattern("[%H:%M:%S.%e] [thread %t] [%^%l%$] %v");
	spdlog::cfg::load_env_levels(); // SPDLOG_LEVEL=debug, or trace
	spdlog::debug("starting version {}", universe_simulation::VERSION);

	// The shader writes sRGB. Without this, a wide-gamut display shows its
	// numbers as its own, more saturated colours.
	QSurfaceFormat format = QSurfaceFormat::defaultFormat();
	format.setColorSpace(QColorSpace(QColorSpace::SRgb));
	QSurfaceFormat::setDefaultFormat(format);
	QQuickWindow::setGraphicsApi(QSGRendererInterface::Metal);

	const QGuiApplication application(argc, argv);
	QCoreApplication::setApplicationName(QStringLiteral("Universe Simulation"));
	QCoreApplication::setApplicationVersion(
		QLatin1StringView(universe_simulation::VERSION));

	QQmlApplicationEngine engine;
	QObject::connect(
		&engine,
		&QQmlApplicationEngine::objectCreationFailed,
		&application,
		[] { QCoreApplication::exit(EXIT_FAILURE); },
		Qt::QueuedConnection);
	engine.loadFromModule("UniverseSimulation", "Main");
	const int status = QGuiApplication::exec();
	spdlog::debug("event loop ended with status {}", status);
	return status;
}
