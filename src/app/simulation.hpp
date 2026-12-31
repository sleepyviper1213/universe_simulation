#pragma once

#include "dynamics/probe_set.hpp"
#include "dynamics/probe_thread.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_orbit.hpp"
#include "physics/units.hpp"
#include "scene/auto_scale.hpp"
#include "scene/scene.hpp"

#include <QtQmlIntegration/qqmlintegration.h>

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QSizeF>
#include <QString>
#include <optional>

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

/// What there is to say about the probe. Of the three flags one is set.
struct ProbeFigures {
	Q_GADGET
	QML_ANONYMOUS
	Q_PROPERTY(bool held MEMBER held)
	Q_PROPERTY(bool flying MEMBER flying)
	Q_PROPERTY(bool captured MEMBER captured)
	Q_PROPERTY(QString status MEMBER status)
	Q_PROPERTY(QString distance MEMBER distance)
	Q_PROPERTY(QString timeDilation MEMBER time_dilation)
	Q_PROPERTY(QString slowdown MEMBER slowdown)
	Q_PROPERTY(QString redshift MEMBER redshift)
	Q_PROPERTY(double receivedWavelength MEMBER received_wavelength)
	Q_PROPERTY(QString tide MEMBER tide)
	Q_PROPERTY(QString tideGrade MEMBER tide_grade)

public:
	bool held     = false; ///< At its distance, by engines.
	bool flying   = false; ///< In free fall.
	bool captured = false; ///< Then the figures below are dashes, or 0.
	QString status;
	QString distance      = QStringLiteral("–"); ///< In Schwarzschild radii.
	QString time_dilation = QStringLiteral("–");
	QString slowdown;
	QString redshift           = QStringLiteral("–");
	double received_wavelength = 0.0;         ///< Far away, in nanometres.
	QString tide;
	QString tide_grade = QStringLiteral("–"); ///< What it does to a person.
};

/// The hole and the probe seen from above, the hole rotating counter-clockwise.
/// Lengths are in GM/c^2 from the centre; y points down, as on the screen.
struct ProbeMap {
	Q_GADGET
	QML_ANONYMOUS
	Q_PROPERTY(double horizon MEMBER horizon)
	Q_PROPERTY(double lightOrbit MEMBER light_orbit)
	Q_PROPERTY(double isco MEMBER isco)
	Q_PROPERTY(double diskRadius MEMBER disk_radius)
	Q_PROPERTY(QPointF probe MEMBER probe)
	Q_PROPERTY(QList<QPointF> light MEMBER light)

public:
	double horizon     = 0.0;
	double light_orbit = 0.0; ///< The closest.
	double isco        = 0.0;
	double disk_radius = 0.0;
	QPointF probe;
	/// The way of light sent straight outwards, from the probe on. Empty if the
	/// hole has captured the probe.
	QList<QPointF> light;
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
	/// Where the probe is held or starts from, in GM/c^2. To set it takes the
	/// probe back there.
	Q_PROPERTY(double probeDistance READ probe_distance WRITE set_probe_distance
				   NOTIFY settings_changed)
	/// The closest that can be, just outside the horizon.
	Q_PROPERTY(
		double minProbeDistance READ min_probe_distance NOTIFY settings_changed)
	/// Whether there is a circular orbit at that distance.
	Q_PROPERTY(bool canOrbit READ can_orbit NOTIFY settings_changed)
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
	/// Nanometres, of the light the probe sends.
	Q_PROPERTY(double sentWavelength READ sent_wavelength WRITE
				   set_sent_wavelength NOTIFY settings_changed)
	/// Recomputed a few times a second.
	Q_PROPERTY(universe_simulation::app::Figures figures READ figures NOTIFY
				   figures_changed)
	/// As often, and whenever a setting changes.
	Q_PROPERTY(universe_simulation::app::ProbeFigures probe READ probe_figures
				   NOTIFY probe_changed)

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

	/// Take the probe back to its distance, and keep it there.
	Q_INVOKABLE void hold_probe();
	/// Let go of the probe at its distance: it falls straight in, but for the
	/// drag of the hole.
	Q_INVOKABLE void drop_probe();
	/// Send the probe on a circular orbit at its distance, the way the disk
	/// turns. \pre can_orbit().
	Q_INVOKABLE void orbit_probe();
	/// Multiply the speed of the probe, if it flies, by \p factor.
	Q_INVOKABLE void boost_probe(double factor);

	/// As of now, for a picture that moves. The light ends \p edge from the
	/// centre, in GM/c^2, or at the probe if that is farther out.
	[[nodiscard]] Q_INVOKABLE universe_simulation::app::ProbeMap
	probe_map(double edge) const;

	/// Explains what the picture shows at \p point, if it is \p size large.
	/// Both are in points, from the top left.
	[[nodiscard]] Q_INVOKABLE QString explain_picture(QPointF point,
													  QSizeF size) const;

	/// Such as "10 M☉, Rs = 29.53 km".
	[[nodiscard]] Q_INVOKABLE QString describe_hole(double solar_masses) const;

	/// Back to how the program starts: settings, camera, clock and probe.
	Q_INVOKABLE void reset();

	[[nodiscard]] double mass() const;
	void set_mass(double solar_masses);
	[[nodiscard]] double spin() const;
	/// The probe flies on around the hole as it is now, unless the horizon has
	/// grown over it.
	void set_spin(double value);
	[[nodiscard]] double probe_distance() const;
	void set_probe_distance(double gravitational_radii);
	[[nodiscard]] double min_probe_distance() const;
	[[nodiscard]] bool can_orbit() const;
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

	[[nodiscard]] double sent_wavelength() const { return sent_wavelength_; }

	void set_sent_wavelength(double nanometres);

	[[nodiscard]] const Figures &figures() const { return figures_; }

	[[nodiscard]] const ProbeFigures &probe_figures() const {
		return probe_figures_;
	}

signals:
	void settings_changed();
	void figures_changed();
	void probe_changed();

private:
	void refresh_figures();

	/// The probe as it is to be shown.
	struct Shown {
		physics::Spin spin; ///< Of the hole it flies around.
		/// None if the hole has captured it.
		std::optional<physics::LocalBodyState> state;
		physics::ProperTime clock = 0.0 * physics::geometric_time;
		bool held                 = false;
	};

	[[nodiscard]] Shown shown_probe() const;
	[[nodiscard]] ProbeFigures describe_probe() const;
	void refresh_probe();
	/// In place of the one that flies.
	void launch(const physics::LocalBodyState &start);
	/// At rest for the local observer.
	[[nodiscard]] physics::LocalBodyState probe_at_rest() const;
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
	/// Its clock follows that of the scene.
	dynamics::ProbeThread probes_;
	std::optional<dynamics::ProbeId> probe_; ///< None while it is held.
	/// How it was launched, to show until the thread has got to it.
	std::optional<physics::LocalBodyState> launched_;
	static constexpr double START_DISTANCE = 6.0;
	double probe_distance_                 = START_DISTANCE; ///< GM/c^2.
	static constexpr double GREEN          = 500.0;
	double sent_wavelength_                = GREEN;          ///< Nanometres.
	QElapsedTimer since_last_frame_;

	Figures figures_;
	ProbeFigures probe_figures_;
	int images_ = 0;
	QElapsedTimer since_refresh_;

	scene::Settings last_seen_; ///< By log_changes().
	scene::Settings logged_;
	int images_to_log_ = 0;
	bool logged_still_ = false; ///< Whether the last rate logged was 0.
	QElapsedTimer since_log_;
};

} // namespace universe_simulation::app
