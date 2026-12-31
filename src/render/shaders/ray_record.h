// What a ray meets on its way, apart from what that looks like: the first only
// changes with the view, the second with every moment. Metal only.

#pragma once

#include "disk.h"
#include "noise.h"
#include "render/shader_types.h"

#include <metal_stdlib>

using namespace metal;
using namespace universe_simulation::render;

/// Times a ray may cross the disk. Any further image of it is a hair's breadth
/// from the shadow, and left out.
constant constexpr int MAX_CROSSINGS = 4;

struct RayRecord {
	float2 places[MAX_CROSSINGS]; ///< x and z where it crosses the disk.
	float seen[MAX_CROSSINGS];    ///< How much of the disk shows there.
	int count;
	float angular_momentum;       ///< As h_y of disk_redshift().
	float3 sky;                   ///< Light from behind it all.

	void add(float2 place, float how_much, constant FrameUniforms &frame) {
		const float square = length_squared(place);
		if (count == MAX_CROSSINGS || square <= frame.disk.x * frame.disk.x ||
			square >= frame.disk.y * frame.disk.y)
			return;
		places[count] = place;
		seen[count]   = how_much;
		++count;
	}
};

static RayRecord start_record(float angular_momentum) {
	RayRecord ray;
	ray.count            = 0;
	ray.angular_momentum = angular_momentum;
	ray.sky              = float3(0.0f);
	return ray;
}

/// The light that reaches the observer along \p ray.
static float3 shade(const thread RayRecord &ray, float spin,
					constant FrameUniforms &frame, NoiseTexture lattice) {
	float3 color        = float3(0.0f);
	float transmittance = 1.0f;
	for (int i = 0; i < ray.count; ++i) {
		const float4 layer =
			ray.seen[i] *
			shade_disk(
				ray.places[i], ray.angular_momentum, spin, frame, lattice);
		color += transmittance * layer.xyz;
		transmittance *= 1.0f - layer.w;
	}
	return color + transmittance * ray.sky;
}
