// Noise from hashed lattice points. Metal only.

#pragma once

#include <metal_stdlib>

using namespace metal;

constant uint HASH_FACTOR = 1'664'525u;

/// What hash() starts from. One cell further along an axis, it is HASH_FACTOR
/// more there.
static uint3 hash_seed(int3 cell) {
	return uint3(cell) * HASH_FACTOR + 1'013'904'223u;
}

/// The first round of hash(), and the bits it mixes in.
static uint3 hash_round(uint3 v) {
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	return v ^ (v >> 16u);
}

/// Three uniform numbers in [0, 1) for a lattice point (pcg3d, Jarzynski and
/// Olano 2020).
static float3 hash(int3 cell) {
	uint3 v = hash_round(hash_seed(cell));
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	return float3(v >> 8u) * (1.0f / 16777216.0f);
}

/// The first of the numbers hash() gives, from its seed.
static float hash_x(uint x, uint y, uint z) {
	const uint3 v = hash_round(uint3(x, y, z));
	return float((v.x + v.y * v.z) >> 8u) * (1.0f / 16777216.0f);
}

/// Noise is about half the work in a picture, and most of that is hashing: the
/// eight corners share what they can.
static float value_noise(float3 p) {
	const float3 base = floor(p);
	const float3 f    = p - base;
	const float3 w    = f * f * (3.0f - 2.0f * f);
	const uint3 a     = hash_seed(int3(base));
	const uint3 b     = a + HASH_FACTOR;
	const float y0z0  = mix(hash_x(a.x, a.y, a.z), hash_x(b.x, a.y, a.z), w.x);
	const float y1z0  = mix(hash_x(a.x, b.y, a.z), hash_x(b.x, b.y, a.z), w.x);
	const float y0z1  = mix(hash_x(a.x, a.y, b.z), hash_x(b.x, a.y, b.z), w.x);
	const float y1z1  = mix(hash_x(a.x, b.y, b.z), hash_x(b.x, b.y, b.z), w.x);
	return mix(mix(y0z0, y1z0, w.y), mix(y0z1, y1z1, w.y), w.z);
}

/// Fractal noise in [0, 1), 0.5 on average.
static float fractal_noise(float3 p) {
	float sum       = 0.0f;
	float amplitude = 0.5f;
	for (int octave = 0; octave < 4; ++octave) {
		sum += amplitude * value_noise(p);
		p = p * 2.03f + 17.0f;
		amplitude *= 0.5f;
	}
	return sum / 0.9375f;
}
