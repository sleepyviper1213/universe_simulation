// The accretion disk: what a ray sees where it crosses it. Metal only. Units:
// G = c = M = 1.

#pragma once

#include "color.h"
#include "noise.h"
#include "render/shader_types.h"

#include <metal_stdlib>

using namespace metal;
using namespace universe_simulation::render;

/// Of the disk around a hole that does not rotate.
constant float STILL_INNER_RADIUS = 6.0f;

/// Density of the gas, 1 on average. The pattern turns with the gas; two copies
/// half a period apart take turns, each redrawn while it is invisible.
/// \param bearing Cosine and sine of the angle around the disk.
static float disk_turbulence(float radius, float2 bearing,
							 float angular_velocity, float phase,
							 NoiseTexture lattice) {
	float density = 0.0f;
	for (int copy = 0; copy < 2; ++copy) {
		const float shifted = phase + 0.5f * float(copy);
		const float cycle   = floor(shifted);
		const float age     = fract(shifted);
		// How far the gas has turned since, which is taken back.
		float c;
		const float s =
			sincos(angular_velocity * (age - 0.5f) * TURBULENCE_PERIOD, c);
		const float2 origin = float2(c * bearing.x + s * bearing.y,
									 c * bearing.y - s * bearing.x);
		const float seed =
			fmod(cycle, TURBULENCE_CYCLES) * 13.0f + 7.0f * float(copy);
		const float3 p =
			float3(origin.x * 3.0f + seed, origin.y * 3.0f, radius * 1.8f);
		density += (1.0f - abs(2.0f * age - 1.0f)) * fractal_noise(p, lattice);
	}
	return 2.0f * density;
}

/// Temperature of a Shakura-Sunyaev disk with no torque at its inner edge. It
/// peaks at 49/36 of the inner radius, and is given as a fraction of the peak
/// around a hole that does not rotate.
static float disk_temperature(float radius, float inner_radius) {
	const float x = inner_radius / radius;
	// The disk shines with T^4 over an area that goes with the square of its
	// inner radius. So this keeps the light of the whole disk the same.
	const float peak = sqrt(STILL_INNER_RADIUS / inner_radius);
	return peak * powr(x, 0.75f) * powr(saturate(1.0f - sqrt(x)), 0.25f) /
		   0.48797f;
}

/**
 * Observed over emitted frequency of light from the disk: the Doppler shift of
 * the gas, on circular orbits, times the gravitational one.
 * \param h_y Angular momentum about the disk's axis of the ray, which runs
 * backwards in time: hence the sign.
 */
static float disk_redshift(float h_y, float radius, float angular_velocity,
						   float3 observer, float spin) {
	// How far the hole's rotation counts, next to the orbit's own.
	const float drag     = spin / powr(radius, 1.5f);
	const float distance = length(observer);
	const float height   = spin * observer.y / distance;
	const float observer_rate =
		sqrt(1.0f - 2.0f * distance / length_squared(float2(distance, height)));
	return sqrt(1.0f - 3.0f / radius + 2.0f * drag) /
		   ((1.0f + drag) * (1.0f + angular_velocity * h_y) * observer_rate);
}

/// Light the disk adds where a ray crosses it at \p place, given by x and z,
/// and in w how much it hides of what lies behind. \p h_y is as for
/// disk_redshift(), \p spin that of the hole.
static float4 shade_disk(float2 place, float h_y, float spin,
						 constant FrameUniforms &frame, NoiseTexture lattice) {
	const float inner  = frame.disk.x;
	const float outer  = frame.disk.y;
	const float radius = length(place);
	if (radius <= inner || radius >= outer) return float4(0.0f);

	const float angular_velocity = 1.0f / (powr(radius, 1.5f) + spin);
	const float2 bearing         = float2(place.x, -place.y) / radius;
	const float density          = disk_turbulence(
		radius, bearing, angular_velocity, frame.disk.w, lattice);

	float shift = 1.0f;
	if (frame.look.y > 0.5f)
		shift = disk_redshift(
			h_y, radius, angular_velocity, frame.camera_position.xyz, spin);

	// A black body seen with its frequencies scaled by g is a black body at g
	// times the temperature, so g^4 times as bright.
	const float relative = shift * disk_temperature(radius, inner);
	const float3 color   = black_body_color(relative * frame.disk.z);
	const float power    = powr(relative, 4.0f);

	const float edge = smoothstep(inner, inner * 1.05f, radius) *
					   (1.0f - smoothstep(outer * 0.7f, outer, radius));
	const float opacity =
		clamp(edge * smoothstep(0.35f, 1.0f, density), 0.0f, 0.97f);
	return float4(color * power * density * density * 2.0f * opacity, opacity);
}
