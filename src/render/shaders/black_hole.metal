// A Schwarzschild black hole with a thin accretion disk, one light ray per
// pixel. Units: G = c = M = 1, so the horizon is at r = 2. The disk lies in the
// plane y = 0 and turns counter-clockwise seen from +y.

#include "render/shader_types.h"

#include <metal_stdlib>

using namespace metal;
using namespace universe_simulation::render;

constant float HORIZON_RADIUS = 2.0f;
constant int MAX_STEPS        = 400;

// ---------------------------------------------------------------------------
// Light paths. The equation is derived in physics/photon.hpp.
// ---------------------------------------------------------------------------

struct Photon {
	float3 position;
	float3 velocity;
};

static float3 acceleration(float3 position, float h_squared) {
	const float r_squared = dot(position, position);
	return position *
		   (-3.0f * h_squared / (r_squared * r_squared * sqrt(r_squared)));
}

/// The ray seen along \p direction by an observer at rest at \p position.
static Photon launch_photon(float3 position, float3 direction) {
	const float r             = length(position);
	const float3 radial       = position / r;
	const float3 along_radius = radial * dot(direction, radial);
	Photon photon;
	photon.position = position;
	photon.velocity = along_radius + (direction - along_radius) /
										 sqrt(1.0f - HORIZON_RADIUS / r);
	return photon;
}

/// One fourth-order Runge-Kutta step.
static Photon advance_photon(Photon p, float h_squared, float dt) {
	const float3 x  = p.position;
	const float3 v  = p.velocity;
	const float3 a1 = acceleration(x, h_squared);
	const float3 v2 = v + a1 * (dt * 0.5f);
	const float3 a2 = acceleration(x + v * (dt * 0.5f), h_squared);
	const float3 v3 = v + a2 * (dt * 0.5f);
	const float3 a3 = acceleration(x + v2 * (dt * 0.5f), h_squared);
	const float3 v4 = v + a3 * dt;
	const float3 a4 = acceleration(x + v3 * dt, h_squared);
	Photon next;
	next.position = x + (v + (v2 + v3) * 2.0f + v4) * (dt / 6.0f);
	next.velocity = v + (a1 + (a2 + a3) * 2.0f + a4) * (dt / 6.0f);
	return next;
}

/// Where the step of length \p dt from \p a to \p b passes the plane y = 0. The
/// steps are too long for a straight line: this follows the cubic through both
/// ends that has their velocities.
static Photon cross_disk_plane(Photon a, Photon b, float dt) {
	const float3 chord = b.position - a.position;
	const float3 start = a.velocity * dt;
	const float3 bend  = 3.0f * chord - 2.0f * start - b.velocity * dt;
	const float3 twist = start + b.velocity * dt - 2.0f * chord;

	float t = -a.position.y / chord.y;
	for (int i = 0; i < 2; ++i) { // Newton's method
		const float y =
			((twist.y * t + bend.y) * t + start.y) * t + a.position.y;
		const float slope = (3.0f * twist.y * t + 2.0f * bend.y) * t + start.y;
		t                 = clamp(t - y / slope, 0.0f, 1.0f);
	}
	Photon hit;
	hit.position = ((twist * t + bend) * t + start) * t + a.position;
	hit.velocity = ((3.0f * twist * t + 2.0f * bend) * t + start) / dt;
	return hit;
}

// ---------------------------------------------------------------------------
// Noise
// ---------------------------------------------------------------------------

/// Three uniform numbers in [0, 1) for a lattice point (pcg3d, Jarzynski and
/// Olano 2020).
static float3 hash(int3 cell) {
	uint3 v = uint3(cell) * 1'664'525u + 1'013'904'223u;
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	v = v ^ (v >> 16u);
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	return float3(v >> 8u) * (1.0f / 16777216.0f);
}

static float value_noise(float3 p) {
	const float3 base = floor(p);
	const int3 i      = int3(base);
	const float3 f    = p - base;
	const float3 w    = f * f * (3.0f - 2.0f * f);
	const float y0z0  = mix(hash(i).x, hash(i + int3(1, 0, 0)).x, w.x);
	const float y1z0 =
		mix(hash(i + int3(0, 1, 0)).x, hash(i + int3(1, 1, 0)).x, w.x);
	const float y0z1 =
		mix(hash(i + int3(0, 0, 1)).x, hash(i + int3(1, 0, 1)).x, w.x);
	const float y1z1 =
		mix(hash(i + int3(0, 1, 1)).x, hash(i + int3(1, 1, 1)).x, w.x);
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

// ---------------------------------------------------------------------------
// Colour
// ---------------------------------------------------------------------------

/// Linear sRGB colour of a black body, scaled to unit luminance. Chromaticity
/// from the cubic fit of Kim et al. (2002), valid from 1667 K to 25000 K.
static float3 black_body_color(float kelvin) {
	const float t = 1000.0f / clamp(kelvin, 1667.0f, 25000.0f);
	const float x =
		t > 0.25f
			? ((-0.2661239f * t - 0.2343589f) * t + 0.8776956f) * t + 0.179910f
			: ((-3.0258469f * t + 2.1070379f) * t + 0.2226347f) * t + 0.240390f;
	float y;
	if (t > 1000.0f / 2222.0f)
		y = ((-1.1063814f * x - 1.34811020f) * x + 2.18555832f) * x -
			0.20219683f;
	else if (t > 0.25f)
		y = ((-0.9549476f * x - 1.37418593f) * x + 2.09137015f) * x -
			0.16748867f;
	else
		y = ((3.0817580f * x - 5.87338670f) * x + 3.75112997f) * x -
			0.37001483f;

	const float X    = x / y;
	const float Z    = (1.0f - x - y) / y;
	const float3 rgb = float3(3.2404542f * X - 1.5371385f - 0.4985314f * Z,
							  -0.9692660f * X + 1.8760108f + 0.0415560f * Z,
							  0.0556434f * X - 0.2040259f + 1.0572252f * Z);
	return max(rgb, float3(0.0f));
}

/// Narkowicz's fit of the ACES film curve.
static float3 tone_map(float3 color) {
	const float3 mapped = (color * (2.51f * color + 0.03f)) /
						  (color * (2.43f * color + 0.59f) + 0.14f);
	return clamp(mapped, 0.0f, 1.0f);
}

static float3 encode_srgb(float3 color) {
	return select(
		1.055f * pow(max(color, float3(0.0031308f)), float3(1.0f / 2.4f)) -
			0.055f,
		12.92f * color,
		color <= float3(0.0031308f));
}

// ---------------------------------------------------------------------------
// The accretion disk
// ---------------------------------------------------------------------------

/// Density of the gas, 1 on average. The pattern turns with the gas; two copies
/// half a period apart take turns, each redrawn while it is invisible.
static float disk_turbulence(float radius, float angle, float angular_velocity,
							 float phase) {
	float density = 0.0f;
	for (int copy = 0; copy < 2; ++copy) {
		const float shifted = phase + 0.5f * float(copy);
		const float cycle   = floor(shifted);
		const float age     = shifted - cycle; // 0 to 1
		const float turned =
			angle - angular_velocity * (age - 0.5f) * TURBULENCE_PERIOD;
		const float seed =
			fmod(cycle, TURBULENCE_CYCLES) * 13.0f + 7.0f * float(copy);
		const float3 p = float3(
			cos(turned) * 3.0f + seed, sin(turned) * 3.0f, radius * 1.8f);
		density += (1.0f - abs(2.0f * age - 1.0f)) * fractal_noise(p);
	}
	return 2.0f * density;
}

/// Temperature of a Shakura-Sunyaev disk with no torque at its inner edge, as a
/// fraction of its peak, which it reaches at 49/36 of the inner radius.
static float disk_temperature(float radius, float inner_radius) {
	const float x = inner_radius / radius;
	return pow(x, 0.75f) * pow(max(1.0f - sqrt(x), 0.0f), 0.25f) / 0.48797f;
}

/**
 * Observed over emitted frequency of the light \p ray brings from the disk:
 * the Doppler shift of the gas, on circular orbits, times the gravitational
 * one. The ray runs backwards in time, hence the sign of the angular momentum.
 */
static float disk_redshift(Photon ray, float radius, float angular_velocity,
						   float observer_radius) {
	const float h_y = cross(ray.position, ray.velocity).y;
	return sqrt(1.0f - 3.0f / radius) /
		   ((1.0f + angular_velocity * h_y) *
			sqrt(1.0f - HORIZON_RADIUS / observer_radius));
}

/// Light the disk adds where \p ray crosses it, and in w how much it hides of
/// what lies behind.
static float4 shade_disk(Photon ray, constant FrameUniforms &frame) {
	const float inner  = frame.disk.x;
	const float outer  = frame.disk.y;
	const float radius = length(ray.position);
	if (radius <= inner || radius >= outer) return float4(0.0f);

	const float angular_velocity = 1.0f / (radius * sqrt(radius));
	const float angle            = atan2(-ray.position.z, ray.position.x);
	const float density =
		disk_turbulence(radius, angle, angular_velocity, frame.disk.w);

	float shift = 1.0f;
	if (frame.look.y > 0.5f)
		shift = disk_redshift(
			ray, radius, angular_velocity, length(frame.camera_position.xyz));

	// A black body seen with its frequencies scaled by g is a black body at g
	// times the temperature, so g^4 times as bright.
	const float relative = shift * disk_temperature(radius, inner);
	const float3 color   = black_body_color(relative * frame.disk.z);
	const float power    = relative * relative * relative * relative;

	const float edge = smoothstep(inner, inner * 1.05f, radius) *
					   (1.0f - smoothstep(outer * 0.7f, outer, radius));
	const float opacity =
		clamp(edge * smoothstep(0.35f, 1.0f, density), 0.0f, 0.97f);
	return float4(color * power * density * density * 2.0f * opacity, opacity);
}

// ---------------------------------------------------------------------------
// The sky
// ---------------------------------------------------------------------------

/// Stars scattered over the faces of a cube, at most one to a cell.
static float3 star_layer(float3 direction, float cells, float probability,
						 float salt) {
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
	const float offset  = length(scaled - center) / cells;
	const float glow    = exp(-offset * offset / (0.0011f * 0.0011f));
	return black_body_color(mix(2800.0f, 12000.0f, b.y * b.y)) *
		   (glow * (0.15f + 3.0f * pow(b.x, 8.0f)));
}

static float3 sky(float3 direction) {
	const float from_plane =
		dot(direction, normalize(float3(0.35f, 0.8f, 0.5f)));
	const float band   = exp(-14.0f * from_plane * from_plane);
	const float clouds = fractal_noise(direction * 5.0f + 40.0f);
	const float3 milky_way =
		float3(0.85f, 0.75f, 0.7f) * (0.10f * band * clouds * clouds);
	return milky_way + star_layer(direction, 60.0f, 0.08f, 0.0f) +
		   star_layer(direction, 150.0f, 0.06f + 0.2f * band, 10.0f) * 0.4f;
}

// ---------------------------------------------------------------------------

static float3 trace(Photon photon, constant FrameUniforms &frame) {
	const float3 h            = cross(photon.position, photon.velocity);
	const float h_squared     = dot(h, h);
	const float escape_radius = max(100.0f, 2.0f * length(photon.position));

	float3 color        = float3(0.0f);
	float transmittance = 1.0f;
	for (int i = 0; i < MAX_STEPS; ++i) {
		const float radius = length(photon.position);
		if (radius <= HORIZON_RADIUS) return color;
		if (radius >= escape_radius &&
			dot(photon.position, photon.velocity) > 0.0f)
			return color + transmittance * sky(normalize(photon.velocity));

		const float dt    = radius * clamp(RELATIVE_STEP_GROWTH * radius,
										   RELATIVE_STEP,
										   MAX_RELATIVE_STEP);
		const Photon next = advance_photon(photon, h_squared, dt);
		if ((photon.position.y > 0.0f) != (next.position.y > 0.0f)) {
			const float4 layer =
				shade_disk(cross_disk_plane(photon, next, dt), frame);
			color += transmittance * layer.xyz;
			transmittance *= 1.0f - layer.w;
		}
		photon = next;
	}
	return color; // still circling the photon sphere: as good as captured
}

/// Traces a strip of the image, starting at \p first_row.
kernel void render_black_hole(constant FrameUniforms &frame [[buffer(0)]],
							  constant uint &first_row [[buffer(1)]],
							  texture2d<float, access::write> output
							  [[texture(0)]],
							  uint2 in_strip [[thread_position_in_grid]]) {
	const uint2 pixel = uint2(in_strip.x, in_strip.y + first_row);
	const float2 size = float2(output.get_width(), output.get_height());
	// Centre of the pixel, in units of half the height, y upwards.
	const float2 ndc   = (2.0f * (float2(pixel) + 0.5f) - size) / size.y;
	const float2 plane = float2(ndc.x, -ndc.y) * frame.camera_position.w;
	const float3 direction =
		normalize(frame.camera_forward.xyz + plane.x * frame.camera_right.xyz +
				  plane.y * frame.camera_up.xyz);

	const float3 light =
		trace(launch_photon(frame.camera_position.xyz, direction), frame);
	output.write(float4(encode_srgb(tone_map(light * frame.look.x)), 1.0f),
				 pixel);
}

// ---------------------------------------------------------------------------
// Showing the traced image, stretched over the window
// ---------------------------------------------------------------------------

struct ScreenPoint {
	float4 position [[position]];
	float2 uv;
};

/// One triangle that covers the whole viewport.
vertex ScreenPoint cover_window(uint index [[vertex_id]]) {
	const float2 corner = float2(float((index << 1u) & 2u), float(index & 2u));
	ScreenPoint point;
	point.position = float4(corner * 2.0f - 1.0f, 0.0f, 1.0f);
	point.uv       = float2(corner.x, 1.0f - corner.y);
	return point;
}

fragment float4 show_image(ScreenPoint point [[stage_in]],
						   texture2d<float> image [[texture(0)]]) {
	constexpr sampler bilinear(filter::linear);
	return image.sample(bilinear, point.uv);
}
