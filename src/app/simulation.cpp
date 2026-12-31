#include "simulation.hpp"

#include "core/error/verify.hpp"
#include "dynamics/probe_set.hpp"
#include "physics/black_hole.hpp"
#include "physics/photon.hpp"
#include "physics/roche.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_orbit.hpp"
#include "physics/rotating_photon.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"
#include "render/shader_types.h"
#include "scene/auto_scale.hpp"
#include "scene/orbit_camera.hpp"
#include "scene/scene.hpp"
#include "scene/sight.hpp"

#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>
#include <mp-units/systems/si/unit_symbols.h>
#include <spdlog/spdlog.h>

#include <QLocale>
#include <QPointF>
#include <QSizeF>
#include <QString>
#include <QTimer>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <utility>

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

/// Of somebody on board, along whom the tide pulls.
constexpr mp_units::quantity BODY_HEIGHT = 2.0 * m;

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

/// Null if there is none.
const dynamics::Probe *find(const dynamics::ProbeSnapshot &snapshot,
							std::optional<dynamics::ProbeId> id) {
	const auto probe =
		std::ranges::find(snapshot.probes, id, [](const dynamics::Probe &each) {
			return std::optional(each.id);
		});
	return probe == snapshot.probes.end() ? nullptr : &*probe;
}

/// Of the tide between the head and the feet of somebody on board, in g.
double tide_on_body(physics::TidalGradient stretch,
					const physics::PhysicalScale &scale) {
	const mp_units::quantity unit =
		scale.to_si(physics::ProperTime{1.0 * geometric_time});
	return stretch.numerical_value_in(mp_units::one / square(geometric_time)) *
		   (BODY_HEIGHT / (unit * unit))
			   .numerical_value_in(mp_units::si::standard_gravity);
}

/// With an exponent if it is large.
QString format_mass(double solar_masses) {
	if (solar_masses < 1e5) return format_number(solar_masses);
	const int exponent = static_cast<int>(std::floor(std::log10(solar_masses)));
	QString raised;
	for (const QChar digit : QString::number(exponent))
		raised += QStringLiteral("⁰¹²³⁴⁵⁶⁷⁸⁹").at(digit.digitValue());
	return QStringLiteral("%L1×10%2")
		.arg(solar_masses / std::pow(10.0, exponent), 0, 'f', 2)
		.arg(raised);
}
} // namespace

Simulation::Simulation(QObject *parent)
	: QObject(parent), probes_(scene_.settings.spin) {
	auto *timer = new QTimer(this);
	connect(timer, &QTimer::timeout, this, &Simulation::refresh_figures);
	timer->start(REFRESH_INTERVAL);
	// The slider of the mass, for one, changes what the probe feels.
	connect(
		this, &Simulation::settings_changed, this, &Simulation::refresh_probe);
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
	probes_.advance_to(scene_.time); // does not wait for them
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

void Simulation::launch(const physics::LocalBodyState &start) {
	if (probe_) probes_.remove(*probe_);
	probe_    = probes_.add(start);
	launched_ = start;
	refresh_probe();
}

void Simulation::hold_probe() {
	if (probe_) probes_.remove(*std::exchange(probe_, std::nullopt));
	refresh_probe();
}

void Simulation::drop_probe() {
	spdlog::info("probe dropped from {:g} GM/c²", probe_distance());
	launch(probe_at_rest());
}

void Simulation::orbit_probe() {
	UNIVERSE_SIMULATION_VERIFY(can_orbit());
	spdlog::info("probe in orbit at {:g} GM/c²", probe_distance());
	launch(physics::circular_orbit(scene_.settings.spin,
								   physics::OrbitSense::Prograde,
								   probe_distance() * geometric_length));
}

physics::LocalBodyState Simulation::probe_at_rest() const {
	return {.position =
				physics::position_at(probe_distance() * geometric_length,
									 physics::make_direction(1.0, 0.0, 0.0)),
			.velocity = physics::Vec3(0.0, 0.0, 0.0) *
						(geometric_length / geometric_time)};
}

QString Simulation::explain_picture(QPointF point, QSizeF size) const {
	if (size.isEmpty()) return {};
	const double half_height = size.height() / 2.0;
	const scene::Sight sight = scene::sight_at(
		scene_,
		{.right = (point.x() - size.width() / 2.0) / half_height,
		 .up    = (half_height - point.y()) / half_height});
	switch (sight.kind) {
	case scene::Sight::Kind::Shadow:
		return tr(
			"The shadow of the black hole. Any light from here would have "
			"had to come out of the horizon. It looks larger than the "
			"horizon, as the hole bends the light around it.");
	case scene::Sight::Kind::Disk:
		return tr("Hot gas of the disk, %1 from the centre. The hole bends its "
				  "light, so the part behind the hole shows above and below "
				  "it.")
			.arg(format_length(
				physics::PhysicalScale{scene_.settings.mass}.to_si(
					sight.disk_radius)));
	case scene::Sight::Kind::Sky:
		return tr("The sky far behind the hole. Close to the shadow the stars "
				  "are out of place, as the hole bends their light.");
	}
	return {};
}

QString Simulation::describe_hole(double solar_masses) const {
	const physics::PhysicalScale scale{physics::Mass{solar_masses, M_SUN}};
	return tr("%1 M☉, Rs = %2")
		.arg(format_mass(solar_masses),
			 format_length(scale.to_si(physics::SCHWARZSCHILD_RADIUS)));
}

void Simulation::boost_probe(double factor) {
	if (!probe_) return;
	spdlog::info("probe speed times {:g}", factor);
	probes_.boost(*probe_, factor);
}

void Simulation::reset() {
	spdlog::info("reset");
	scene_ = {};
	probes_.set_spin(scene_.settings.spin);
	probes_.reset();
	probe_.reset();
	probe_distance_  = START_DISTANCE;
	sent_wavelength_ = GREEN;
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
	const physics::Spin spin{value};
	if (spin != scene_.settings.spin) probes_.set_spin(spin);
	assign(scene_.settings.spin, spin);
}

double Simulation::probe_distance() const {
	// The horizon may have grown since it was set.
	return std::max(probe_distance_, min_probe_distance());
}

void Simulation::set_probe_distance(double gravitational_radii) {
	UNIVERSE_SIMULATION_VERIFY(std::isfinite(gravitational_radii));
	hold_probe();
	assign(probe_distance_, gravitational_radii);
}

double Simulation::min_probe_distance() const {
	constexpr double MARGIN = 1.01;
	return MARGIN * physics::in_gravitational_radii(
						physics::horizon_radius(scene_.settings.spin));
}

bool Simulation::can_orbit() const {
	// Any closer, a circular orbit takes nearly the speed of light.
	constexpr double MARGIN = 1.1;
	return probe_distance() * geometric_length >
		   MARGIN * physics::light_orbit_radius(scene_.settings.spin,
												physics::OrbitSense::Prograde);
}

void Simulation::set_sent_wavelength(double nanometres) {
	UNIVERSE_SIMULATION_VERIFY(nanometres > 0.0);
	assign(sent_wavelength_, nanometres);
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
	refresh_probe();
	emit figures_changed();
}

Simulation::Shown Simulation::shown_probe() const {
	const auto snapshot     = probes_.latest();
	const auto *const probe = probe_ ? find(*snapshot, probe_) : nullptr;
	if (probe == nullptr)
		return {.spin  = scene_.settings.spin,
				.state = probe_ ? launched_ : probe_at_rest(),
				.held  = !probe_};
	// The spin of the snapshot: the slider may be ahead of it.
	Shown shown{.spin = snapshot->spin, .state = {}, .clock = probe->clock};
	if (!probe->captured) shown.state = probe->state;
	return shown;
}

ProbeMap Simulation::probe_map(double edge) const {
	constexpr auto SENSE      = physics::OrbitSense::Prograde;
	constexpr int LIGHT_PARTS = 96;

	const Shown probe        = shown_probe();
	const physics::Spin spin = probe.spin;
	ProbeMap map;
	map.horizon =
		physics::in_gravitational_radii(physics::horizon_radius(spin));
	map.light_orbit = physics::in_gravitational_radii(
		physics::light_orbit_radius(spin, SENSE));
	map.isco =
		physics::in_gravitational_radii(physics::isco_radius(spin, SENSE));
	map.disk_radius = disk_radius();
	if (!probe.state) return map;

	// Probes start in the plane of the equator and so stay in it.
	const auto place  = physics::to_eigen(probe.state->position);
	const double r    = place.norm();
	const double end  = std::max(edge, r);
	const auto turned = [&](double to) {
		return physics::outward_turn(
				   spin, r * geometric_length, to * geometric_length)
			.numerical_value_in(rad);
	};
	// Held, it may be anywhere around the hole: where its light ends up on the
	// right.
	const double phi =
		probe.held ? -turned(end) : std::atan2(-place.z(), place.x());
	map.light.reserve(LIGHT_PARTS + 1);
	// Closer together near the horizon, where the light bends.
	const double start = r - map.horizon;
	for (int i = 0; i <= LIGHT_PARTS; ++i) {
		const double part = static_cast<double>(i) / LIGHT_PARTS;
		const double at   = std::max(
			map.horizon + start * std::pow((end - map.horizon) / start, part),
			r);
		const double angle = phi + turned(at);
		map.light.emplace_back(at * std::cos(angle), -at * std::sin(angle));
	}
	map.probe = map.light.front();
	return map;
}

ProbeFigures Simulation::describe_probe() const {
	const Shown probe = shown_probe();
	ProbeFigures figures;
	if (!probe.state) {
		figures.captured = true;
		figures.status   = tr("Captured by the hole");
		return figures;
	}
	const physics::PhysicalScale scale{scene_.settings.mass};
	const physics::Radius distance = radius_of(probe.state->position);
	const double slowdown = 1.0 / physics::clock_rate(probe.spin, *probe.state)
									  .numerical_value_in(mp_units::one);
	const double z = physics::redshift_outwards(probe.spin, *probe.state);
	const double tide =
		tide_on_body(physics::tidal_stretch(probe.spin, *probe.state), scale);

	figures.held   = probe.held;
	figures.flying = !probe.held;
	figures.status = probe.held
						 ? tr("Held still, %1 from the centre")
							   .arg(format_length(scale.to_si(distance)))
						 : tr("In free fall, %1 from the centre, %2 on board")
							   .arg(format_length(scale.to_si(distance)),
									format_duration(scale.to_si(probe.clock)));
	figures.distance =
		tr("%L1 Rs").arg((distance / physics::SCHWARZSCHILD_RADIUS)
							 .numerical_value_in(mp_units::one),
						 0,
						 'f',
						 2);
	figures.time_dilation =
		tr("1 s probe = %1 s observer").arg(format_number(slowdown));
	figures.slowdown = tr("%1× slower on probe").arg(format_number(slowdown));
	figures.redshift =
		QStringLiteral("%1%L2").arg(z < 0.0 ? "" : "+").arg(z, 0, 'f', 3);
	figures.received_wavelength = sent_wavelength_ * (1.0 + z);
	figures.tide = tide < 1e-3 ? tr("< %L1 g over 2 m").arg(1e-3)
							   : tr("%1 g over 2 m").arg(format_number(tide));
	// Pilots bear some 9 g for a short time.
	figures.tide_grade = tide < 1.0   ? tr("Gentle")
						 : tide < 9.0 ? tr("Survivable")
									  : tr("Deadly");
	return figures;
}

void Simulation::refresh_probe() {
	probe_figures_ = describe_probe();
	emit probe_changed();
}

} // namespace universe_simulation::app
