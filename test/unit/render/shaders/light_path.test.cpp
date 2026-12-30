#include "physics/black_hole.hpp"
#include "physics/photon.hpp"
#include "physics/rotating_black_hole.hpp"
#include "physics/rotating_photon.hpp"
#include "physics/units.hpp"
#include "physics/vec3.hpp"
#include "test_ray.h"

#include <Foundation/Foundation.hpp>
#include <Metal/Metal.hpp>
#include <catch2/catch_test_macros.hpp>
#include <mp-units/systems/si.h>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <numbers>
#include <vector>

namespace physics = universe_simulation::physics;
namespace render  = universe_simulation::render;
using mp_units::si::radian;
using physics::geometric_length;
using physics::PhotonFate;
using render::TestRay;
using render::TestResult;

namespace {
/// PathFate in light_path.h is in the order of PhotonFate.
PhotonFate fate_of(const TestResult &result) {
	return static_cast<PhotonFate>(static_cast<int>(result.direction.w));
}

/// The rays through \p kernel_name. Empty if the machine has no GPU.
std::vector<TestResult> trace_on_gpu(const char *kernel_name,
									 const std::vector<TestRay> &rays) {
	const auto pool   = NS::TransferPtr(NS::AutoreleasePool::alloc()->init());
	const auto device = NS::TransferPtr(MTL::CreateSystemDefaultDevice());
	if (!device) return {};

	NS::Error *error   = nullptr;
	const auto library = NS::TransferPtr(
		device->newLibrary(NS::URL::fileURLWithPath(NS::String::string(
							   TEST_SHADER_LIBRARY, NS::UTF8StringEncoding)),
						   &error));
	REQUIRE(library);
	const auto kernel = NS::TransferPtr(library->newFunction(
		NS::String::string(kernel_name, NS::UTF8StringEncoding)));
	REQUIRE(kernel);
	const auto pipeline =
		NS::TransferPtr(device->newComputePipelineState(kernel.get(), &error));
	REQUIRE(pipeline);

	const std::size_t result_bytes = rays.size() * sizeof(TestResult);
	const auto input =
		NS::TransferPtr(device->newBuffer(rays.data(),
										  rays.size() * sizeof(TestRay),
										  MTL::ResourceStorageModeShared));
	const auto output = NS::TransferPtr(
		device->newBuffer(result_bytes, MTL::ResourceStorageModeShared));
	const auto queue = NS::TransferPtr(device->newCommandQueue());
	REQUIRE(input);
	REQUIRE(output);
	REQUIRE(queue);

	MTL::CommandBuffer *const buffer          = queue->commandBuffer();
	MTL::ComputeCommandEncoder *const encoder = buffer->computeCommandEncoder();
	encoder->setComputePipelineState(pipeline.get());
	encoder->setBuffer(input.get(), 0, 0);
	encoder->setBuffer(output.get(), 0, 1);
	encoder->dispatchThreads(MTL::Size::Make(rays.size(), 1, 1),
							 MTL::Size::Make(1, 1, 1));
	encoder->endEncoding();
	buffer->commit();
	buffer->waitUntilCompleted();
	REQUIRE(buffer->status() == MTL::CommandBufferStatusCompleted);

	std::vector<TestResult> results(rays.size());
	std::memcpy(results.data(), output->contents(), result_bytes);
	return results;
}

render::Float4 to_float4(const Eigen::Vector3d &v, double w = 0.0) {
	return {.x = static_cast<float>(v.x()),
			.y = static_cast<float>(v.y()),
			.z = static_cast<float>(v.z()),
			.w = static_cast<float>(w)};
}

/// Same fate, and for light that escapes much the same direction.
void check_agreement(const std::vector<TestResult> &traced,
					 const std::vector<physics::PhotonPath> &expected,
					 double tolerance) {
	for (std::size_t i = 0; i < expected.size(); ++i) {
		CAPTURE(i);
		CHECK(fate_of(traced[i]) == expected[i].fate);
		if (expected[i].fate != PhotonFate::Escaped) continue;

		const Eigen::Vector3d reference =
			expected[i]
				.end.tangent.numerical_value_in(mp_units::one)
				.eigen()
				.normalized();
		const Eigen::Vector3d actual = Eigen::Vector3f(traced[i].direction.x,
													   traced[i].direction.y,
													   traced[i].direction.z)
										   .cast<double>()
										   .normalized();
		// In radians; a pixel covers about 1e-3.
		CHECK(std::atan2(actual.cross(reference).norm(),
						 actual.dot(reference)) < tolerance);
	}
}
} // namespace

TEST_CASE("The shader's light paths agree with trace_photon", "[shader]") {
	// Out of the plane of the disk, so that no coordinate is zero.
	const Eigen::Vector3d outward =
		Eigen::Vector3d(1.0, 0.4, -0.3).normalized();
	const Eigen::Vector3d sideways =
		outward.cross(Eigen::Vector3d::UnitY()).normalized();

	std::vector<TestRay> rays;
	std::vector<physics::PhotonPath> expected;
	for (const double radius : {4.0, 10.0, 40.0}) {
		const double shadow =
			physics::shadow_angular_radius(radius * geometric_length)
				.numerical_value_in(radian);
		// Angles from the centre of the hole, in shadow radii. None near 1:
		// there the smallest error decides the fate.
		for (const double part : {0.0, 0.5, 0.9, 1.1, 1.5, 2.0}) {
			const double angle             = part * shadow;
			const Eigen::Vector3d position = radius * outward;
			const Eigen::Vector3d direction =
				-std::cos(angle) * outward + std::sin(angle) * sideways;
			rays.push_back({.position  = to_float4(position),
							.direction = to_float4(direction)});
			// Far enough that the path hardly bends any more.
			expected.push_back(physics::trace_photon(
				physics::launch_photon(
					physics::position_at(radius * geometric_length,
										 physics::make_direction(outward.x(),
																 outward.y(),
																 outward.z())),
					physics::make_direction(
						direction.x(), direction.y(), direction.z())),
				1000.0 * geometric_length));
		}
	}

	const std::vector<TestResult> traced =
		trace_on_gpu("trace_still_rays", rays);
	if (traced.empty()) SKIP("no Metal device");

	check_agreement(traced, expected, 2e-4);
}

TEST_CASE("The shader's light paths agree with trace_rotating_photon",
		  "[shader]") {
	const Eigen::Vector3d outward =
		Eigen::Vector3d(1.0, 0.4, -0.3).normalized();
	// Two planes to look in: mostly along the equator, and mostly along the
	// axis. Each way, as the two sides of the shadow differ.
	const Eigen::Vector3d east =
		outward.cross(Eigen::Vector3d::UnitY()).normalized();
	const Eigen::Vector3d north = east.cross(outward);

	std::vector<TestRay> rays;
	std::vector<physics::PhotonPath> expected;
	for (const double spin_value : {0.5, 0.998}) {
		const physics::Spin spin{spin_value};
		const double capture_u =
			1.0 / physics::in_gravitational_radii(physics::light_orbit_radius(
					  spin, physics::OrbitSense::Prograde));
		for (const double radius : {6.0, 40.0}) {
			const physics::Position position = physics::position_at(
				radius * geometric_length,
				physics::make_direction(outward.x(), outward.y(), outward.z()));
			for (const Eigen::Vector3d &sideways : {east,
													Eigen::Vector3d(-east),
													north,
													Eigen::Vector3d(-north)}) {
				const auto towards = [&](double angle) -> Eigen::Vector3d {
					return -std::cos(angle) * outward +
						   std::sin(angle) * sideways;
				};
				const auto trace = [&](double angle) {
					const Eigen::Vector3d direction = towards(angle);
					return physics::trace_rotating_photon(
						spin,
						position,
						physics::make_direction(
							direction.x(), direction.y(), direction.z()),
						1000.0 * geometric_length);
				};
				// The edge of the shadow on this side, by halving.
				double inside  = 0.0;
				double outside = std::numbers::pi / 2.0;
				for (int i = 0; i < 20; ++i) {
					const double middle = 0.5 * (inside + outside);
					(trace(middle).fate == PhotonFate::Escaped ? outside
															   : inside) =
						middle;
				}
				for (const double part : {0.0, 0.5, 0.9, 1.1, 1.5, 2.0}) {
					const double angle = part * outside;
					rays.push_back(
						{.position  = to_float4(radius * outward, spin.value()),
						 .direction = to_float4(towards(angle), capture_u)});
					expected.push_back(trace(angle));
				}
			}
		}
	}

	const std::vector<TestResult> traced =
		trace_on_gpu("trace_rotating_rays", rays);
	if (traced.empty()) SKIP("no Metal device");

	// Looser than without spin, as the shader takes longer steps, but still
	// about a pixel at most.
	check_agreement(traced, expected, 1e-3);
}
