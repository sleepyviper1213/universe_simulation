// A black hole, rotating or not, with a thin accretion disk, one light ray per
// pixel. Units: G = c = M = 1, so without rotation the horizon is at r = 2. The
// disk lies in the plane y = 0 and turns counter-clockwise seen from +y.

#include "color.h"
#include "light_path.h"
#include "noise.h"
#include "ray_record.h"
#include "render/shader_types.h"
#include "sky.h"

#include <metal_stdlib>

using namespace metal;
using namespace universe_simulation::render;

/// The kernel is compiled once for a hole that rotates and once for one that
/// does not: the latter is quicker to draw.
constant bool ROTATING [[function_constant(0)]];
/// Whether to keep the rays for replay_black_hole().
constant bool RECORDING [[function_constant(1)]];

/// Light that circles the hole before it crosses the disk shows as a thin ring
/// around the shadow, between these impact parameters.
constant float RING_INNER = 5.195f;
constant float RING_OUTER = 5.32f;
/// Width, in impact parameter, of the ring of light that has turned by one
/// circle. The width falls by a factor of e with every further radian.
constant float RING_WIDTH = 0.08f;
/// Rays for a pixel on the ring, if it is wider than this in impact parameter.
/// Otherwise one is enough.
constant int RING_RAYS      = 4;
constant float COARSE_PIXEL = 0.008f;
/// Light aimed farther from the centre than this is never near to circling the
/// hole, however that rotates.
constant float MAX_CRITICAL_IMPACT = 7.5f;
/// Light aimed closer than this at a hole that does not rotate is captured, if
/// it heads inwards: the square root of 27, rounded down.
constant float CRITICAL_IMPACT = 5.196f;

/// How much shows of the disk where a path meets it after \p angle around the
/// hole. A ring too thin for the rays of a pixel would break into dots, so it
/// fades out before that. \p pixel_width is in impact parameter.
static float ring_visibility(float angle, float pixel_width) {
	const float ring = RING_WIDTH * exp(2.0f * M_PI_F - angle);
	return smoothstep(0.15f, 0.4f, ring / pixel_width);
}

/// Notes where a path around a hole that does not rotate crosses the disk.
struct StillCrossings {
	constant FrameUniforms *frame;
	thread RayRecord *ray;
	StillStart start;
	float pixel_width; ///< In impact parameter.

	/// See follow_still().
	bool meet(PathPoint from, PathPoint to, float step, float angle,
			  float crossing) {
		const float seen = ring_visibility(crossing, pixel_width);
		if (seen == 0.0f) return false;
		const float u = StepCubic(from, to, step).at((crossing - angle) / step);
		if (u > 0.0f) // otherwise it escapes first
			ray->add(still_direction(start, crossing).xz / u, seen, *frame);
		return true;
	}
};

/// What the light meets that an observer at rest at \p position sees along
/// \p direction, followed backwards in time. \p pixel is the angle a pixel
/// covers.
static RayRecord trace_still(float3 position, float3 direction, float pixel,
							 constant FrameUniforms &frame,
							 NoiseTexture lattice) {
	const StillStart start = start_still(position, direction);
	const float impact     = start.radius * start.sine / start.clock_rate;
	RayRecord ray =
		start_record(impact * cross(start.outward, start.sideways).y);
	StillCrossings crossings;
	crossings.frame       = &frame;
	crossings.ray         = &ray;
	crossings.start       = start;
	crossings.pixel_width = start.radius / start.clock_rate * pixel;

	// Light that is bound to be captured is done with the disk at its inner
	// edge.
	float capture_u = 1.0f / PHOTON_SPHERE_RADIUS;
	if (impact < CRITICAL_IMPACT)
		capture_u = min(capture_u, 1.0f / frame.disk.x);

	const StillEnd end = follow_still(start, capture_u, crossings);
	// Here and not in the loop, so that neighbouring rays do it together. One
	// still circling the photon sphere is as good as captured.
	if (end.fate == PathFate::Escaped)
		ray.sky = sky(still_direction(start, end.angle), pixel, lattice);
	return ray;
}

/// Notes where a path around a hole that rotates crosses the disk.
struct RotatingCrossings {
	constant FrameUniforms *frame;
	thread RayRecord *ray;
	float pixel_width; ///< In impact parameter.

	/// See follow_rotating().
	bool meet(float angle, float u, float3 direction) {
		const float seen = ring_visibility(angle, pixel_width);
		if (seen == 0.0f) return false;
		if (u > 0.0f) ray->add(direction.xz / u, seen, *frame);
		return true;
	}
};

/// The same for a hole that rotates.
static RayRecord trace_rotating(float3 position, float3 direction, float pixel,
								constant FrameUniforms &frame,
								NoiseTexture lattice) {
	const RotatingStart start =
		start_rotating(position, direction, -frame.look.z);
	const float radius = length(position);
	RayRecord ray      = start_record(start.path.angular_momentum);
	RotatingCrossings crossings;
	crossings.frame       = &frame;
	crossings.ray         = &ray;
	crossings.pixel_width = radius * rsqrt(1.0f - 2.0f / radius) * pixel;

	const RotatingEnd end = follow_rotating(start, frame.look.w, crossings);
	if (end.fate == PathFate::Escaped)
		ray.sky = sky(end.direction, pixel, lattice);
	return ray;
}

static RayRecord trace(float3 position, float3 direction, float pixel,
					   constant FrameUniforms &frame, NoiseTexture lattice) {
	return ROTATING ? trace_rotating(position, direction, pixel, frame, lattice)
					: trace_still(position, direction, pixel, frame, lattice);
}

/// Whether the pixel around \p direction may show the ring, which is too thin
/// for one ray to a pixel: most would miss it, and leave a dashed line.
static bool on_ring(float3 position, float3 direction, float pixel,
					constant FrameUniforms &frame) {
	const float radius = length(position);
	if (radius <= PHOTON_SPHERE_RADIUS || dot(direction, position) >= 0.0f)
		return false;
	const float scale = radius * rsqrt(1.0f - HORIZON_RADIUS / radius);
	float impact      = scale * length(cross(direction, normalize(position)));
	float width       = scale * pixel;
	if (width <= COARSE_PIXEL || impact > MAX_CRITICAL_IMPACT + width)
		return false;
	if (ROTATING) {
		// The impact parameter at which a hole that does not rotate lets light
		// get as close to circling it.
		const RotatingStart start =
			start_rotating(position, direction, -frame.look.z);
		const Bending b = start.path.bending;
		const float u =
			-2.0f * b.first /
			(b.second +
			 sqrt(max(b.second * b.second - 4.0f * b.first * b.third, 0.0f)));
		const float equal =
			sqrt(max(-27.0f / start.norm * u * u *
						 (b.first + u * (b.second / 1.5f + 0.5f * u * b.third)),
					 0.0f));
		width *= max(equal / max(impact, 1.0f), 1.0f);
		impact = equal;
	}
	return impact > RING_INNER - width && impact < RING_OUTER + width;
}

/// Direction in which the camera sees the point \p at of an image of \p size
/// pixels.
static float3 view_direction(float2 at, float2 size,
							 constant FrameUniforms &frame) {
	// In units of half the height, y upwards.
	const float2 ndc   = (2.0f * at - size) / size.y;
	const float2 plane = float2(ndc.x, -ndc.y) * frame.camera_position.w;
	return normalize(frame.camera_forward.xyz +
					 plane.x * frame.camera_right.xyz +
					 plane.y * frame.camera_up.xyz);
}

/// What a pixel of an image has to know about where it is.
struct Pixel {
	uint2 place;
	float2 size; ///< Of the image, in pixels.
	float angle; ///< That it covers.
};

static Pixel locate(uint2 in_strip, uint first_row, uint2 image_size,
					constant FrameUniforms &frame) {
	Pixel pixel;
	pixel.place = uint2(in_strip.x, in_strip.y + first_row);
	pixel.size  = float2(image_size);
	pixel.angle = 2.0f * frame.camera_position.w / pixel.size.y;
	return pixel;
}

/// The ray through the point \p within of \p pixel, from 0 to 1 each way.
static RayRecord trace_through(Pixel pixel, float2 within,
							   constant FrameUniforms &frame,
							   NoiseTexture lattice) {
	return trace(
		frame.camera_position.xyz,
		view_direction(float2(pixel.place) + within, pixel.size, frame),
		pixel.angle,
		frame,
		lattice);
}

static float3 shade(const thread RayRecord &ray, constant FrameUniforms &frame,
					NoiseTexture lattice) {
	return tone_map(shade(ray, ROTATING ? frame.look.z : 0.0f, frame, lattice) *
					frame.look.x);
}

/// Colour of a pixel on the ring, from rays spread evenly over it.
static float3 shade_ring(Pixel pixel, constant FrameUniforms &frame,
						 NoiseTexture lattice) {
	float3 color = float3(0.0f);
	for (int i = 0; i < RING_RAYS; ++i) {
		const float2 within = float2((float(i) + 0.5f) / float(RING_RAYS),
									 fract(0.5f + float(i) * 0.618034f));
		const RayRecord ray = trace_through(pixel, within, frame, lattice);
		// Tone mapped first: a ray much brighter than white must not outweigh
		// the others.
		color += shade(ray, frame, lattice);
	}
	return color / float(RING_RAYS);
}

/// Traces a strip of the image, starting at \p first_row. The image fills the
/// top left corner of \p output. If RECORDING, \p cache gets its rays.
kernel void render_black_hole(constant FrameUniforms &frame [[buffer(0)]],
							  constant uint &first_row [[buffer(1)]],
							  constant uint2 &image_size [[buffer(2)]],
							  device CachedRay *cache
							  [[buffer(3), function_constant(RECORDING)]],
							  texture2d<float, access::write> output
							  [[texture(0)]],
							  NoiseTexture lattice [[texture(1)]],
							  uint2 in_strip [[thread_position_in_grid]]) {
	const Pixel pixel = locate(in_strip, first_row, image_size, frame);
	const uint index  = pixel.place.y * image_size.x + pixel.place.x;
	const float3 centre =
		view_direction(float2(pixel.place) + 0.5f, pixel.size, frame);

	float3 color;
	if (on_ring(frame.camera_position.xyz, centre, pixel.angle, frame)) {
		color = shade_ring(pixel, frame, lattice);
		if (RECORDING) cache[index].count = NOT_CACHED;
	} else {
		const RayRecord ray =
			trace_through(pixel, float2(0.5f), frame, lattice);
		color = shade(ray, frame, lattice);
		if (RECORDING) cache[index] = pack_ray(ray);
	}
	output.write(float4(encode_srgb(color), 1.0f), pixel.place);
}

/// The same for a view that render_black_hole() recorded: only what the disk
/// looks like by now is worked out again.
kernel void replay_black_hole(constant FrameUniforms &frame [[buffer(0)]],
							  constant uint &first_row [[buffer(1)]],
							  constant uint2 &image_size [[buffer(2)]],
							  device const CachedRay *cache [[buffer(3)]],
							  texture2d<float, access::write> output
							  [[texture(0)]],
							  NoiseTexture lattice [[texture(1)]],
							  uint2 in_strip [[thread_position_in_grid]]) {
	const Pixel pixel = locate(in_strip, first_row, image_size, frame);
	const CachedRay cached =
		cache[pixel.place.y * image_size.x + pixel.place.x];

	float3 color;
	if (cached.count != NOT_CACHED) {
		color = shade(unpack_ray(cached), frame, lattice);
	} else if (on_ring(frame.camera_position.xyz,
					   view_direction(
						   float2(pixel.place) + 0.5f, pixel.size, frame),
					   pixel.angle,
					   frame)) {
		color = shade_ring(pixel, frame, lattice);
	} else {
		color = shade(
			trace_through(pixel, float2(0.5f), frame, lattice), frame, lattice);
	}
	output.write(float4(encode_srgb(color), 1.0f), pixel.place);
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

/// Shows the top left corner of \p image. \p part holds its size as a fraction,
/// then the last point to sample.
fragment float4 show_image(ScreenPoint point [[stage_in]],
						   constant Float4 &part [[buffer(0)]],
						   texture2d<float> image [[texture(0)]]) {
	constexpr sampler bilinear(filter::linear);
	return image.sample(bilinear, min(point.uv * part.xy, part.zw));
}
