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

/// Crossings there is room for in a CachedRay.
constant constexpr int CACHED_CROSSINGS = 2;
/// Instead of a count: this pixel is to be traced each time. Few are.
constant ushort NOT_CACHED = 0xffff;

/// The record of a pixel's only ray, kept for later images of the same view.
struct CachedRay {
	float2 places[CACHED_CROSSINGS];
	float angular_momentum;
	half seen[CACHED_CROSSINGS];
	half sky[3];
	ushort count;
};

static_assert(sizeof(CachedRay) == CACHED_RAY_BYTES,
			  "the renderer makes room for them");

static CachedRay pack_ray(const thread RayRecord &ray) {
	CachedRay cached;
	cached.count =
		ray.count > CACHED_CROSSINGS ? NOT_CACHED : ushort(ray.count);
	cached.angular_momentum = ray.angular_momentum;
	for (int i = 0; i < CACHED_CROSSINGS; ++i) {
		cached.places[i] = i < ray.count ? ray.places[i] : float2(0.0f);
		cached.seen[i]   = i < ray.count ? half(ray.seen[i]) : half(0.0f);
	}
	for (int i = 0; i < 3; ++i) cached.sky[i] = half(ray.sky[i]);
	return cached;
}

static RayRecord unpack_ray(CachedRay cached) {
	RayRecord ray = start_record(cached.angular_momentum);
	ray.count     = min(int(cached.count), CACHED_CROSSINGS);
	for (int i = 0; i < CACHED_CROSSINGS; ++i) {
		ray.places[i] = cached.places[i];
		ray.seen[i]   = float(cached.seen[i]);
	}
	ray.sky = float3(cached.sky[0], cached.sky[1], cached.sky[2]);
	return ray;
}
