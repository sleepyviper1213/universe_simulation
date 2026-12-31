// Runs the shader's light paths on the rays light_path.test.cpp gives it.

#include "render/shaders/light_path.h"
#include "test_ray.h"

#include <metal_stdlib>

using namespace metal;
using namespace universe_simulation::render;

/// No disk in the way.
struct NoDisk {
	bool meet(PathPoint, PathPoint, float, float, float) { return true; }
};

/// Remembers where the path last met the plane of the disk.
struct LastCrossing {
	float4 place; ///< As TestResult::crossing.

	bool meet(float, float u, float3 direction) {
		if (u > 0.0f) place = float4(direction / u, 1.0f);
		return true;
	}
};

kernel void trace_still_rays(device const TestRay *rays [[buffer(0)]],
							 device TestResult *results [[buffer(1)]],
							 uint i [[thread_position_in_grid]]) {
	const StillStart start =
		start_still(rays[i].position.xyz, rays[i].direction.xyz);
	NoDisk disk;
	const StillEnd end = follow_still(start, 1.0f / PHOTON_SPHERE_RADIUS, disk);
	results[i].direction =
		float4(still_direction(start, end.angle), float(int(end.fate)));
	results[i].crossing = float4(0.0f);
}

/// position.w is the spin of the hole, direction.w the 1/r of its closest orbit
/// of light.
kernel void trace_rotating_rays(device const TestRay *rays [[buffer(0)]],
								device TestResult *results [[buffer(1)]],
								uint i [[thread_position_in_grid]]) {
	// Followed backwards in time, the hole turns the other way.
	const RotatingStart start = start_rotating(
		rays[i].position.xyz, rays[i].direction.xyz, -rays[i].position.w);
	LastCrossing disk;
	disk.place            = float4(0.0f);
	const RotatingEnd end = follow_rotating(start, rays[i].direction.w, disk);
	results[i].direction  = float4(end.direction, float(int(end.fate)));
	results[i].crossing   = disk.place;
}
