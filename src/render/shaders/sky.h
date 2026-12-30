// The stars and the Milky Way. Metal only.

#pragma once

#include "color.h"
#include "noise.h"

#include <metal_stdlib>

using namespace metal;

/// Radius of a star, in radians.
constant float STAR_RADIUS = 0.0011f;

/// Stars scattered over the faces of a cube, at most one to a cell. None is
/// smaller than \p pixel, the angle a pixel covers: it would flicker.
static float3 star_layer(float3 direction, float cells, float probability,
						 float salt, float pixel) {
	const float3 size = abs(direction);
	float3 face; // the two coordinates on the face, then its number
	if (size.x >= size.y && size.x >= size.z)
		face = float3(direction.yz / size.x, direction.x > 0.0f ? 0.0f : 1.0f);
	else if (size.y >= size.z)
		face = float3(direction.xz / size.y, direction.y > 0.0f ? 2.0f : 3.0f);
	else face = float3(direction.xy / size.z, direction.z > 0.0f ? 4.0f : 5.0f);

	const float2 scaled = face.xy * cells;
	const float2 cell   = floor(scaled);
	const int3 id       = int3(int2(cell), int(face.z + salt));
	const float3 a      = hash(id);
	if (a.z > probability) return float3(0.0f);

	const float3 b      = hash(id + int3(0, 0, 100));
	const float2 center = cell + 0.2f + 0.6f * a.xy;
	const float offset  = distance(scaled, center) / cells;
	// A larger one is as much fainter.
	const float spread = max(STAR_RADIUS, pixel);
	const float shrink = STAR_RADIUS / spread;
	const float glow =
		shrink * shrink * exp(-offset * offset / (spread * spread));
	return black_body_color(mix(2800.0f, 12000.0f, b.y * b.y)) *
		   (glow * (0.15f + 3.0f * pow(b.x, 8.0f)));
}

static float3 sky(float3 direction, float pixel, NoiseTexture lattice) {
	const float from_plane =
		dot(direction, normalize(float3(0.35f, 0.8f, 0.5f)));
	const float band = exp(-14.0f * from_plane * from_plane);
	float3 milky_way = float3(0.0f);
	if (band > 0.01f) { // too dark to see otherwise
		const float clouds = fractal_noise(direction * 5.0f + 40.0f, lattice);
		milky_way =
			float3(0.85f, 0.75f, 0.7f) * (0.10f * band * clouds * clouds);
	}
	return milky_way + star_layer(direction, 60.0f, 0.08f, 0.0f, pixel) +
		   star_layer(direction, 150.0f, 0.06f + 0.2f * band, 10.0f, pixel) *
			   0.4f;
}
