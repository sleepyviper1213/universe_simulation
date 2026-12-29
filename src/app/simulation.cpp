#include "simulation.hpp"

#include "core/error/verify.hpp"
#include "physics/black_hole.hpp"
#include "physics/photon.hpp"
#include "physics/roche.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_photon.hpp"
#include "physics/units.hpp"
#include "render/shader_types.h"
#include "scene/auto_scale.hpp"
#include "scene/orbit_camera.hpp"
#include "scene/scene.hpp"

#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>
#include <mp-units/systems/si/unit_symbols.h>
#include <spdlog/spdlog.h>

#include <QLocale>
#include <QString>
#include <QTimer>
#include <algorithm>
#include <chrono>

namespace universe_simulation::app {
namespace {
using namespace mp_units::si::unit_symbols;
using mp_units::iau::unit_symbols::au;
using mp_units::iau::unit_symbols::M_SUN;
using physics::geometric_length;
using physics::geometric_time;

constexpr std::chrono::milliseconds REFRESH_INTERVAL{250};
constexpr std::chrono::milliseconds LOG_INTERVAL{1000};
constexpr scene::Yaw YAW_PER_POINT     = 0.005 * rad;
constexpr scene::Pitch PITCH_PER_POINT = 0.005 * rad;
/// Longest step of the clock, so that it does not jump after a stall.
constexpr physics::WallTime MAX_FRAME_TIME = 0.1 * s;

/// Mean density of the Sun.
constexpr physics::Density STAR_DENSITY = 1410.0 * (kg / m3);

// Numbers are written as is usual where the user lives: some use a dot for
// thousands, so a decimal point next to those would mislead.

/// At least four significant digits, and never an exponent.
QString format_number(double value) {
	return value < 1000.0 ? QLocale().toString(value, 'g', 4)
						  : QStringLiteral("%L1").arg(value, 0, 'f', 0);
}

QString format_length(physics::Metres length) {
	if (length < 0.1 * au)
		return format_number(length.numerical_value_in(km)) +
			   QStringLiteral(" km");
	return format_number(length.numerical_value_in(au)) + QStringLiteral(" au");
}

QString format_duration(physics::Seconds time) {
	if (time < 1.0 * s)
		return QStringLiteral("%L1 ms").arg(
			time.numerical_value_in(ms), 0, 'g', 3);
	if (time < 2.0 * h)
		return QStringLiteral("%L1 s").arg(
			time.numerical_value_in(s), 0, 'f', 1);
	if (time < 2.0 * d)
		return QStringLiteral("%L1 h").arg(
			time.numerical_value_in(h), 0, 'f', 1);
	return QStringLiteral("%L1 days")
		.arg(time.numerical_value_in(d), 0, 'f', 1);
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
	const physics::WallTime elapsed = nanoseconds * ns;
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
		spdlog::info("{:.0f} fps, render scale {:.2f} of {:.2f}, camera at "
					 "{:.1f} GM/c²{}",
					 rate,
					 auto_scale_.current(),
					 max_render_scale(),
					 physics::in_gravitational_radii(scene_.camera.distance()),
					 is_paused() ? ", paused" : "");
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
		logged_.mass.numerical_value_in(M_SUN),
		now.mass.numerical_value_in(M_SUN));
	log("spin", logged_.spin.value(), now.spin.value());
	log("disk radius (GM/c²)",
		physics::in_gravitational_radii(logged_.disk_outer_radius),
		physics::in_gravitational_radii(now.disk_outer_radius));
	log("disk colour (K)",
		logged_.disk_temperature.numerical_value_in(K),
		now.disk_temperature.numerical_value_in(K));
	log("time rate (GM/c³ per s)",
		logged_.time_rate.numerical_value_in(geometric_time / s),
		now.time_rate.numerical_value_in(geometric_time / s));
	log("exposure", logged_.exposure, now.exposure);
	log("field of view (°)",
		logged_.field_of_view.numerical_value_in(deg),
		now.field_of_view.numerical_value_in(deg));
	log("max render scale", logged_.max_render_scale, now.max_render_scale);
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
	return scene_.settings.mass.numerical_value_in(M_SUN);
}

void Simulation::set_mass(double solar_masses) {
	UNIVERSE_SIMULATION_VERIFY(solar_masses > 0.0);
	assign(scene_.settings.mass, physics::Mass{solar_masses, M_SUN});
}

double Simulation::spin() const { return scene_.settings.spin.value(); }

void Simulation::set_spin(double value) {
	assign(scene_.settings.spin, physics::Spin{value});
}

double Simulation::disk_radius() const {
	return physics::in_gravitational_radii(scene_.settings.disk_outer_radius);
}

void Simulation::set_disk_radius(double gravitational_radii) {
	UNIVERSE_SIMULATION_VERIFY(
		gravitational_radii >
		physics::in_gravitational_radii(scene_.settings.disk_inner_radius()));
	assign(scene_.settings.disk_outer_radius,
		   physics::Radius{gravitational_radii, geometric_length});
}

double Simulation::disk_temperature() const {
	return scene_.settings.disk_temperature.numerical_value_in(K);
}

void Simulation::set_disk_temperature(double value) {
	UNIVERSE_SIMULATION_VERIFY(value > 0.0);
	assign(scene_.settings.disk_temperature, physics::Temperature{value, K});
}

double Simulation::time_rate() const {
	return scene_.settings.time_rate.numerical_value_in(geometric_time / s);
}

void Simulation::set_time_rate(double gravitational_times_per_second) {
	UNIVERSE_SIMULATION_VERIFY(gravitational_times_per_second >= 0.0);
	assign(scene_.settings.time_rate,
		   scene::TimeRate{gravitational_times_per_second, geometric_time / s});
}

double Simulation::field_of_view() const {
	return scene_.settings.field_of_view.numerical_value_in(deg);
}

void Simulation::set_field_of_view(double degrees) {
	UNIVERSE_SIMULATION_VERIFY(degrees > 0.0 && degrees < 180.0);
	assign(scene_.settings.field_of_view,
		   mp_units::quantity<deg>{degrees, deg});
}

double Simulation::exposure() const { return scene_.settings.exposure; }

void Simulation::set_exposure(double exposure) {
	UNIVERSE_SIMULATION_VERIFY(exposure > 0.0);
	assign(scene_.settings.exposure, exposure);
}

double Simulation::max_render_scale() const {
	return scene_.settings.max_render_scale;
}

void Simulation::set_max_render_scale(double scale) {
	UNIVERSE_SIMULATION_VERIFY(scale >= scene::AutoScale::MIN && scale <= 1.0);
	assign(scene_.settings.max_render_scale, scale);
}

bool Simulation::relativistic_shift() const {
	return scene_.settings.relativistic_shift;
}

void Simulation::set_relativistic_shift(bool on) {
	assign(scene_.settings.relativistic_shift, on);
}

bool Simulation::is_paused() const { return scene_.settings.paused; }

void Simulation::set_paused(bool paused) {
	assign(scene_.settings.paused, paused);
}

void Simulation::refresh_figures() {
	log_changes();
	log_frame_rate();
	const physics::PhysicalScale scale{scene_.settings.mass};
	const physics::Radius distance  = scene_.camera.distance();
	const scene::CameraFrame camera = scene_.camera.frame();
	const physics::Spin spin        = scene_.settings.spin;
	// Those that turn with the hole, as the disk does.
	constexpr auto SENSE       = physics::OrbitSense::Prograde;
	const physics::Radius isco = physics::isco_radius(spin, SENSE);
	const physics::Angle shadow_width =
		physics::shadow_width(spin, camera.position, camera.right);
	const auto length = [&scale](physics::Radius value) {
		return format_length(scale.to_si(value));
	};

	const auto elapsed = static_cast<double>(since_refresh_.restart());
	const double rate  = elapsed > 0.0 ? images_ * 1e3 / elapsed : 0.0;
	images_            = 0;

	figures_.horizon     = length(physics::horizon_radius(spin));
	figures_.light_orbit = length(physics::light_orbit_radius(spin, SENSE));
	figures_.isco        = length(isco);
	figures_.isco_period = format_duration(
		scale.to_si(physics::orbital_period(spin, SENSE, isco)));
	figures_.camera_distance =
		tr("%L1 GM/c² (%2)")
			.arg(physics::in_gravitational_radii(distance), 0, 'f', 1)
			.arg(length(distance));
	figures_.clock_rate =
		QLocale().toString(physics::clock_rate_at_rest(spin, camera.position)
							   .numerical_value_in(mp_units::one),
						   'f',
						   4);
	figures_.far_time    = format_duration(scale.to_si(scene_.time));
	figures_.camera_time = format_duration(scale.to_si(scene_.camera_time));
	const physics::Radius roche = physics::roche_limit(
		scene_.settings.mass, STAR_DENSITY, physics::Cohesion::Fluid);
	figures_.roche_limit = roche > physics::horizon_radius(spin)
							   ? length(roche)
							   : tr("inside the horizon");
	// Measured on the equations for a hole without spin.
	figures_.light_energy =
		spin.value() > 0.0
			? tr("only without spin")
			: tr("1 ± %L1").arg(
				  physics::grazing_energy_drift(
					  distance,
					  {.angle      = double{render::ANGLE_STEP},
					   .max_change = double{render::MAX_INVERSE_RADIUS_STEP}}),
				  0,
				  'e',
				  1);
	figures_.shadow_width =
		tr("%L1°").arg(shadow_width.numerical_value_in(deg), 0, 'f', 2);
	figures_.render_scale =
		tr("%L1× (auto)").arg(auto_scale_.current(), 0, 'f', 2);
	figures_.frame_rate = tr("%L1 fps").arg(rate, 0, 'f', 0);
	emit figures_changed();
}

} // namespace universe_simulation::app
