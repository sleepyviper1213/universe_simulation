#include "render/frame_uniforms.hpp"

#include "physics/rotating_black_hole.hpp"
#include "scene/scene.hpp"

#include <catch2/catch_test_macros.hpp>
#include <mp-units/systems/iau.h>
#include <mp-units/systems/si.h>

using mp_units::si::second;
using universe_simulation::render::make_frame_uniforms;
using universe_simulation::render::same_paths;
using universe_simulation::render::same_picture;
using universe_simulation::scene::Scene;

TEST_CASE("Another mass needs no new image", "[render]") {
	Scene scene;
	const auto before   = make_frame_uniforms(scene);
	scene.settings.mass = 4.3e6 * mp_units::iau::solar_mass;
	CHECK(same_picture(before, make_frame_uniforms(scene)));
}

TEST_CASE("Light keeps its paths while time passes", "[render]") {
	Scene scene;
	const auto before = make_frame_uniforms(scene);
	scene.advance(1.0 * second);
	const auto after = make_frame_uniforms(scene);
	CHECK_FALSE(same_picture(before, after));
	CHECK(same_paths(before, after));
}

TEST_CASE("Light takes other paths around another spin", "[render]") {
	Scene scene;
	const auto before   = make_frame_uniforms(scene);
	scene.settings.spin = universe_simulation::physics::Spin{0.9};
	CHECK_FALSE(same_paths(before, make_frame_uniforms(scene)));
}
