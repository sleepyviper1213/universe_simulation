#pragma once

#include "physics/units.hpp"
#include "scene/auto_scale.hpp"
#include "scene/scene.hpp"

#include <QtQmlIntegration/qqmlintegration.h>

#include <QElapsedTimer>
#include <QObject>
#include <QString>

namespace universe_simulation::app {

/// What the physics says about the scene, ready to be shown.
struct Figures {
	Q_GADGET
	QML_ANONYMOUS
	Q_PROPERTY(QString horizon MEMBER horizon)
	Q_PROPERTY(QString lightOrbit MEMBER light_orbit)
	Q_PROPERTY(QString isco MEMBER isco)
	Q_PROPERTY(QString iscoPeriod MEMBER isco_period)
	Q_PROPERTY(QString cameraDistance MEMBER camera_distance)
	Q_PROPERTY(QString clockRate MEMBER clock_rate)
	Q_PROPERTY(QString farTime MEMBER far_time)
	Q_PROPERTY(QString cameraTime MEMBER camera_time)
	Q_PROPERTY(QString rocheLimit MEMBER roche_limit)
	Q_PROPERTY(QString lightEnergy MEMBER light_energy)
	Q_PROPERTY(QString shadowWidth MEMBER shadow_width)
	Q_PROPERTY(QString renderScale MEMBER render_scale)
	Q_PROPERTY(QString frameRate MEMBER frame_rate)

public:
	QString horizon;
	QString light_orbit;
	QString isco;
	QString isco_period;
	QString camera_distance;
	QString clock_rate;
	QString far_time;
	QString camera_time;
	QString roche_limit;
	QString light_energy;
	QString shadow_width;
	QString render_scale;
	QString frame_rate;
};

/**
 * \brief The scene, as QML sees it.
 *
 * QML has no units, so this is where they stop: each property is a plain number
 * in the unit its comment gives.
 */
class Simulation : public QObject {
	Q_OBJECT
	QML_ELEMENT
	/// Solar masses.
	Q_PROPERTY(double mass READ mass WRITE set_mass NOTIFY settings_changed)
	/// Of the hole, from 0 to below 1: see physics::Spin.
	Q_PROPERTY(double spin READ spin WRITE set_spin NOTIFY settings_changed)
	/// GM/c^2.
	Q_PROPERTY(double diskRadius READ disk_radius WRITE set_disk_radius NOTIFY
				   settings_changed)
	/// Kelvin.
	Q_PROPERTY(double diskTemperature READ disk_temperature WRITE
				   set_disk_temperature NOTIFY settings_changed)
	/// GM/c^3 per second.
	Q_PROPERTY(double timeRate READ time_rate WRITE set_time_rate NOTIFY
				   settings_changed)
	/// Degrees, vertically.
	Q_PROPERTY(double fieldOfView READ field_of_view WRITE set_field_of_view
				   NOTIFY settings_changed)
	Q_PROPERTY(double exposure READ exposure WRITE set_exposure NOTIFY
				   settings_changed)
	/// The scale in use may be smaller: see Figures.
	Q_PROPERTY(double maxRenderScale READ max_render_scale WRITE
				   set_max_render_scale NOTIFY settings_changed)
	Q_PROPERTY(bool relativisticShift READ relativistic_shift WRITE
				   set_relativistic_shift NOTIFY settings_changed)
	Q_PROPERTY(
		bool paused READ is_paused WRITE set_paused NOTIFY settings_changed)
	/// Recomputed a few times a second.
	Q_PROPERTY(universe_simulation::app::Figures figures READ figures NOTIFY
				   figures_changed)

public:
	explicit Simulation(QObject *parent = nullptr);
	~Simulation() override;
	Q_DISABLE_COPY_MOVE(Simulation)

	[[nodiscard]] const scene::Scene &scene() const { return scene_; }

	/// Chooses the render scale, up to max_render_scale().
	scene::AutoScale &auto_scale() { return auto_scale_; }

	/// Advance the clock to now, for a frame about to be drawn.
	/// \param new_images Pictures finished since the last call. The window is
	/// drawn more often than a slow picture in it.
	void begin_frame(int new_images);

	/// Turn the camera as a drag by \p dx, \p dy points asks for.
	Q_INVOKABLE void orbit(double dx, double dy);
	/// Multiply the camera's distance by \p factor.
	Q_INVOKABLE void zoom(double factor);

	/// Back to how the program starts: settings, camera and clock.
	Q_INVOKABLE void reset();

	[[nodiscard]] double mass() const;
	void set_mass(double solar_masses);
	[[nodiscard]] double spin() const;
	void set_spin(double value);
	[[nodiscard]] double disk_radius() const;
	void set_disk_radius(double gravitational_radii);
	[[nodiscard]] double disk_temperature() const;
	void set_disk_temperature(double kelvin);
	[[nodiscard]] double time_rate() const;
	void set_time_rate(double gravitational_times_per_second);
	[[nodiscard]] double field_of_view() const;
	void set_field_of_view(double degrees);
	[[nodiscard]] double exposure() const;
	void set_exposure(double exposure);
	[[nodiscard]] double max_render_scale() const;
	void set_max_render_scale(double scale);
	[[nodiscard]] bool relativistic_shift() const;
	void set_relativistic_shift(bool on);
	[[nodiscard]] bool is_paused() const;
	void set_paused(bool paused);

	[[nodiscard]] const Figures &figures() const { return figures_; }

signals:
	void settings_changed();
	void figures_changed();

private:
	void refresh_figures();
	/// The settings that are new since the last call that logged any.
	void log_changes();
	/// Once a second, while there are new pictures.
	void log_frame_rate();

	/// Store \p value and tell QML, if it is a new one.
	template <typename T>
	void assign(T &setting, const T &value) {
		if (setting == value) return;
		setting = value;
		emit settings_changed();
	}

	scene::Scene scene_;
	scene::AutoScale auto_scale_;
	QElapsedTimer since_last_frame_;

	Figures figures_;
	int images_ = 0;
	QElapsedTimer since_refresh_;

	scene::Settings last_seen_; ///< By log_changes().
	scene::Settings logged_;
	int images_to_log_ = 0;
	bool logged_still_ = false; ///< Whether the last rate logged was 0.
	QElapsedTimer since_log_;
};

} // namespace universe_simulation::app
