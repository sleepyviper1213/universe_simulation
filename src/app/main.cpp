#include "core/version.hpp"

#include <spdlog/cfg/env.h>
#include <spdlog/common.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/spdlog.h>

#include <QColorSpace>
#include <QDir>
#include <QGuiApplication>
#include <QLatin1StringView>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSurfaceFormat>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <utility>

namespace {
/// Keep the log in a file too, in the folder the Console application shows. An
/// application started from the Finder has no terminal to print to.
void log_to_file() {
	constexpr std::size_t MAX_BYTES = std::size_t{5} * 1024 * 1024;
	constexpr std::size_t OLD_FILES = 2;
	const QString path =
		QDir::homePath() + QStringLiteral("/Library/Logs/Universe Simulation/"
										  "universe_simulation.log");
	try {
		auto file = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
			path.toStdString(), MAX_BYTES, OLD_FILES);
		// With the date: the file outlives the run.
		file->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [thread %t] [%l] %v");
		spdlog::default_logger()->sinks().push_back(std::move(file));
		// So that a crash loses little.
		spdlog::flush_on(spdlog::level::debug);
	} catch (const spdlog::spdlog_ex &error) {
		spdlog::warn("no log file: {}", error.what());
	}
}
} // namespace

int main(int argc, char **argv) {
	// With the thread: the GUI and the render thread hand objects over.
	spdlog::set_pattern("[%H:%M:%S.%e] [thread %t] [%^%l%$] %v");
	spdlog::cfg::load_env_levels(); // SPDLOG_LEVEL=debug, or trace
	log_to_file();                  // before any other thread logs
	spdlog::info("starting version {}", universe_simulation::VERSION);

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
