#include "simulation.hpp"

#include "core/error/verify.hpp"
#include "physics/black_hole.hpp"
#include "physics/photon.hpp"
#include "physics/roche.hpp"
#include "physics/units.hpp"
#include "render/shader_types.h"
#include "scene/orbit_camera.hpp"
#include "scene/scene.hpp"

#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>
#include <spdlog/spdlog.h>

#include <QString>
#include <QTimer>
#include <algorithm>
#include <chrono>

namespace universe_simulation::app {
namespace {
using mp_units::iau::astronomical_unit;
using mp_units::iau::solar_mass;
using mp_units::si::day;
using mp_units::si::degree;
using mp_units::si::hour;
using mp_units::si::kelvin;
using mp_units::si::kilo;
using mp_units::si::metre;
using mp_units::si::milli;
using mp_units::si::nano;
using mp_units::si::radian;
using mp_units::si::second;
using physics::gravitational_radius;
using physics::gravitational_time;

constexpr std::chrono::milliseconds REFRESH_INTERVAL{250};
constexpr std::chrono::milliseconds LOG_INTERVAL{1000};
constexpr scene::Yaw YAW_PER_POINT     = 0.005 * radian;
constexpr scene::Pitch PITCH_PER_POINT = 0.005 * radian;
/// Longest step of the clock, so that it does not jump after a stall.
constexpr physics::WallTime MAX_FRAME_TIME = 0.1 * second;

/// Mean density of the Sun.
constexpr physics::Density STAR_DENSITY =
	1410.0 * (mp_units::si::kilogram / mp_units::cubic(metre));

/// At least four significant digits, and never an exponent.
QString format_number(double value) {
	return value < 1000.0 ? QString::number(value, 'g', 4)
						  : QStringLiteral("%L1").arg(value, 0, 'f', 0);
}

QString format_length(physics::Metres length) {
	if (length < 0.1 * astronomical_unit)
		return format_number(length.numerical_value_in(kilo<metre>)) +
			   QStringLiteral(" km");
	return format_number(length.numerical_value_in(astronomical_unit)) +
		   QStringLiteral(" au");
}

QString format_duration(physics::Seconds time) {
	if (time < 1.0 * second)
		return QStringLiteral("%1 ms").arg(
			time.numerical_value_in(milli<second>), 0, 'g', 3);
	if (time < 2.0 * hour)
		return QStringLiteral("%1 s").arg(
			time.numerical_value_in(second), 0, 'f', 1);
	if (time < 2.0 * day)
		return QStringLiteral("%1 h").arg(
			time.numerical_value_in(hour), 0, 'f', 1);
	return QStringLiteral("%1 days").arg(
		time.numerical_value_in(day), 0, 'f', 1);
}
} // namespace

Simulation::Simulation(QObject *parent) : QObject(parent) {
	auto *timer = new QTimer(this);
	connect(timer, &QTimer::timeout, this, &Simulation::refresh_figures);
	timer->start(REFRESH_INTERVAL);
	since_refresh_.start();
	since_log_.start();
	refresh_figures();
	spdlog::debug("simulation created");
}

Simulation::~Simulation() { spdlog::debug("simulation destroyed"); }

void Simulation::begin_frame(int new_images) {
	const auto nanoseconds =
		since_last_frame_.isValid()
			? static_cast<double>(since_last_frame_.nsecsElapsed())
			: 0.0;
	since_last_frame_.start();
	const physics::WallTime elapsed = nanoseconds * nano<second>;
	scene_.advance(std::min(elapsed, MAX_FRAME_TIME));
	images_ += new_images;
	images_to_log_ += new_images;
}

void Simulation::log_frame_rate() {
	const qint64 elapsed = since_log_.elapsed();
	if (elapsed < LOG_INTERVAL.count()) return;
	const double rate = static_cast<double>(images_to_log_) * 1e3 /
						static_cast<double>(elapsed);
	// Once is enough for a picture that stands still.
	if (images_to_log_ > 0 || !logged_still_)
		spdlog::info(
			"{:.0f} fps, render scale {:.2f}, camera at {:.1f} GM/c²{}",
			rate,
			render_scale(),
			physics::in_gravitational_radii(scene_.camera.distance()),
			paused() ? ", paused" : "");
	logged_still_  = images_to_log_ == 0;
	images_to_log_ = 0;
	since_log_.start();
}

void Simulation::log_changes() {
	const scene::Settings &now = scene_.settings;
	// A slider on the move changes with every frame: wait until it rests.
	const bool resting = now == last_seen_;
	last_seen_         = now;
	if (!resting || now == logged_) return;

	const auto log = [](const char *name, double before, double after) {
		if (before != after)
			spdlog::info("{}: {:g} -> {:g}", name, before, after);
	};
	log("mass (solar masses)",
		logged_.mass.numerical_value_in(solar_mass),
		now.mass.numerical_value_in(solar_mass));
	log("disk radius (GM/c²)",
		physics::in_gravitational_radii(logged_.disk_outer_radius),
		physics::in_gravitational_radii(now.disk_outer_radius));
	log("disk colour (K)",
		logged_.disk_temperature.numerical_value_in(kelvin),
		now.disk_temperature.numerical_value_in(kelvin));
	log("time rate (GM/c³ per s)",
		logged_.time_rate.numerical_value_in(gravitational_time / second),
		now.time_rate.numerical_value_in(gravitational_time / second));
	log("exposure", logged_.exposure, now.exposure);
	log("field of view (°)",
		logged_.field_of_view.numerical_value_in(degree),
		now.field_of_view.numerical_value_in(degree));
	log("render scale", logged_.render_scale, now.render_scale);
	if (logged_.relativistic_shift != now.relativistic_shift)
		spdlog::info("doppler and redshift {}",
					 now.relativistic_shift ? "on" : "off");
	if (logged_.paused != now.paused)
		spdlog::info(now.paused ? "paused" : "resumed");
	logged_ = now;
}

void Simulation::orbit(double dx, double dy) {
	scene_.camera.orbit(-dx * YAW_PER_POINT, dy * PITCH_PER_POINT);
}

void Simulation::zoom(double factor) { scene_.camera.zoom(factor); }

void Simulation::reset() {
	spdlog::info("reset");
	scene_ = {};
	emit settings_changed();
	refresh_figures();
}

double Simulation::mass() const {
	return scene_.settings.mass.numerical_value_in(solar_mass);
}

void Simulation::set_mass(double solar_masses) {
	UNIVERSE_SIMULATION_VERIFY(solar_masses > 0.0);
	assign(scene_.settings.mass, physics::Mass{solar_masses, solar_mass});
}

double Simulation::disk_radius() const {
	return physics::in_gravitational_radii(scene_.settings.disk_outer_radius);
}

void Simulation::set_disk_radius(double gravitational_radii) {
	UNIVERSE_SIMULATION_VERIFY(
		gravitational_radii >
		physics::in_gravitational_radii(scene::DISK_INNER_RADIUS));
	assign(scene_.settings.disk_outer_radius,
		   physics::Radius{gravitational_radii, gravitational_radius});
}

double Simulation::disk_temperature() const {
	return scene_.settings.disk_temperature.numerical_value_in(kelvin);
}

void Simulation::set_disk_temperature(double value) {
	UNIVERSE_SIMULATION_VERIFY(value > 0.0);
	assign(scene_.settings.disk_temperature,
		   physics::Temperature{value, kelvin});
}

double Simulation::time_rate() const {
	return scene_.settings.time_rate.numerical_value_in(gravitational_time /
														second);
}

void Simulation::set_time_rate(double gravitational_times_per_second) {
	UNIVERSE_SIMULATION_VERIFY(gravitational_times_per_second >= 0.0);
	assign(scene_.settings.time_rate,
		   scene::TimeRate{gravitational_times_per_second,
						   gravitational_time / second});
}

double Simulation::field_of_view() const {
	return scene_.settings.field_of_view.numerical_value_in(degree);
}

void Simulation::set_field_of_view(double degrees) {
	UNIVERSE_SIMULATION_VERIFY(degrees > 0.0 && degrees < 180.0);
	assign(scene_.settings.field_of_view,
		   mp_units::quantity<degree>{degrees, degree});
}

double Simulation::exposure() const { return scene_.settings.exposure; }

void Simulation::set_exposure(double exposure) {
	UNIVERSE_SIMULATION_VERIFY(exposure > 0.0);
	assign(scene_.settings.exposure, exposure);
}

double Simulation::render_scale() const { return scene_.settings.render_scale; }

void Simulation::set_render_scale(double scale) {
	UNIVERSE_SIMULATION_VERIFY(scale > 0.0 && scale <= 1.0);
	assign(scene_.settings.render_scale, scale);
}

bool Simulation::relativistic_shift() const {
	return scene_.settings.relativistic_shift;
}

void Simulation::set_relativistic_shift(bool on) {
	assign(scene_.settings.relativistic_shift, on);
}

bool Simulation::paused() const { return scene_.settings.paused; }

void Simulation::set_paused(bool paused) {
	assign(scene_.settings.paused, paused);
}

void Simulation::refresh_figures() {
	log_changes();
	log_frame_rate();
	const physics::PhysicalScale scale{scene_.settings.mass};
	const physics::Radius distance = scene_.camera.distance();
	const physics::Angle shadow_diameter =
		2.0 * physics::shadow_angular_radius(distance);
	const auto length = [&scale](physics::Radius value) {
		return format_length(scale.to_si(value));
	};

	const auto elapsed = static_cast<double>(since_refresh_.restart());
	const double rate  = elapsed > 0.0 ? images_ * 1e3 / elapsed : 0.0;
	images_            = 0;

	figures_.horizon       = length(physics::HORIZON_RADIUS);
	figures_.photon_sphere = length(physics::PHOTON_SPHERE_RADIUS);
	figures_.isco          = length(physics::ISCO_RADIUS);
	figures_.isco_period   = format_duration(
		scale.to_si(physics::orbital_period(physics::ISCO_RADIUS)));
	figures_.camera_distance =
		tr("%1 GM/c² (%2)")
			.arg(physics::in_gravitational_radii(distance), 0, 'f', 1)
			.arg(length(distance));
	figures_.clock_rate = QString::number(
		physics::clock_rate_at_rest(distance).numerical_value_in(mp_units::one),
		'f',
		4);
	figures_.far_time    = format_duration(scale.to_si(scene_.time));
	figures_.camera_time = format_duration(scale.to_si(scene_.camera_time));
	const physics::Radius roche = physics::roche_limit(
		scene_.settings.mass, STAR_DENSITY, physics::Cohesion::Fluid);
	figures_.roche_limit  = roche > physics::HORIZON_RADIUS
								? length(roche)
								: tr("inside the horizon");
	figures_.light_energy = tr("1 ± %1").arg(
		physics::grazing_energy_drift(
			distance,
			{.angle      = double{render::ANGLE_STEP},
			 .max_change = double{render::MAX_INVERSE_RADIUS_STEP}}),
		0,
		'e',
		1);
	figures_.shadow_diameter =
		tr("%1°").arg(shadow_diameter.numerical_value_in(degree), 0, 'f', 2);
	figures_.frame_rate = tr("%1 fps").arg(rate, 0, 'f', 0);
	emit figures_changed();
}

} // namespace universe_simulation::app
