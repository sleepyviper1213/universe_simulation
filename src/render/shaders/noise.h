// Random numbers at lattice points, and smooth noise in between. Metal only.

#pragma once

#include "render/shader_types.h"

#include <metal_stdlib>

using namespace metal;
using namespace universe_simulation::render;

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

/// Random numbers in [0, 1] at lattice points, which repeat after NOISE_SIZE
/// points along each axis. The renderer makes them.
using NoiseTexture = texture3d<float>;

/// Smooth noise in between. Reading it is much quicker than hashing the eight
/// corners, which the texture unit blends by itself.
static float value_noise(float3 p, NoiseTexture lattice) {
	constexpr sampler blend(filter::linear, address::repeat);
	const float size  = float(NOISE_SIZE);
	const float3 base = floor(p);
	const float3 w    = smoothstep(float3(0.0f), float3(1.0f), p - base);
	// Into the first repetition here, where it is exact: p can be large.
	const float3 cell = fract(base / size);
	// The value of a texel is that at its centre.
	return lattice.sample(blend, cell + (w + 0.5f) / size, level(0.0f)).x;
}

/// Fractal noise in [0, 1), 0.5 on average.
static float fractal_noise(float3 p, NoiseTexture lattice) {
	float sum       = 0.0f;
	float amplitude = 0.5f;
	for (int octave = 0; octave < 4; ++octave) {
		sum += amplitude * value_noise(p, lattice);
		p = p * 2.03f + 17.0f;
		amplitude *= 0.5f;
	}
	return sum / 0.9375f;
}
