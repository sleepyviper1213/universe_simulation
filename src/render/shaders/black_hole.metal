// A black hole, rotating or not, with a thin accretion disk, one light ray per
// pixel. Units: G = c = M = 1, so without rotation the horizon is at r = 2. The
// disk lies in the plane y = 0 and turns counter-clockwise seen from +y.

#include "color.h"
#include "disk.h"
#include "light_path.h"
#include "noise.h"
#include "render/shader_types.h"
#include "sky.h"

#include <metal_stdlib>

using namespace metal;
using namespace universe_simulation::render;

/// The kernel is compiled once for a hole that rotates and once for one that
/// does not: the latter is quicker to draw.
constant bool ROTATING [[function_constant(0)]];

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

/// What a path around a hole that does not rotate picks up from the disk.
struct StillLight {
	constant FrameUniforms *frame;
	thread NoiseTexture *lattice;
	StillStart start;
	float h_y;         ///< As for disk_redshift().
	float pixel_width; ///< In impact parameter.
	float3 color;
	float transmittance;

	/// See follow_still().
	bool meet(PathPoint from, PathPoint to, float step, float angle,
			  float crossing) {
		// A ring too thin for the rays of a pixel would break into dots, so it
		// fades out before that.
		const float ring = RING_WIDTH * exp(2.0f * M_PI_F - crossing);
		const float seen = smoothstep(0.15f, 0.4f, ring / pixel_width);
		if (seen == 0.0f) return false;
		const float u = StepCubic(from, to, step).at((crossing - angle) / step);
		if (u > 0.0f) { // otherwise it escapes first
			const float3 place = still_direction(start, crossing) / u;
			const float4 layer =
				seen * shade_disk(place, h_y, 0.0f, *frame, *lattice);
			color += transmittance * layer.xyz;
			transmittance *= 1.0f - layer.w;
		}
		return true;
	}
};

/// The light an observer at rest at \p position sees along \p direction,
/// followed backwards in time. \p pixel is the angle a pixel covers.
static float3 trace_still(float3 position, float3 direction, float pixel,
						  constant FrameUniforms &frame,
						  NoiseTexture lattice) {
	const StillStart start = start_still(position, direction);
	StillLight light;
	light.frame         = &frame;
	light.lattice       = &lattice;
	light.start         = start;
	light.h_y           = start.radius * start.sine / start.clock_rate *
				cross(start.outward, start.sideways).y;
	light.pixel_width   = start.radius / start.clock_rate * pixel;
	light.color         = float3(0.0f);
	light.transmittance = 1.0f;

	const StillEnd end = follow_still(start, light);
	// Here and not in the loop, so that neighbouring rays do it together. One
	// still circling the photon sphere is as good as captured.
	if (end.fate == PathFate::Escaped)
		light.color += light.transmittance *
					   sky(still_direction(start, end.angle), pixel, lattice);
	return light.color;
}

/// What a path around a hole that rotates picks up from the disk.
struct RotatingLight {
	constant FrameUniforms *frame;
	thread NoiseTexture *lattice;
	float angular_momentum; ///< As h_y of disk_redshift().
	float pixel_width;      ///< In impact parameter.
	float3 color;
	float transmittance;

	/// See follow_rotating().
	bool meet(float angle, float u, float3 direction) {
		const float ring = RING_WIDTH * exp(2.0f * M_PI_F - angle);
		const float seen = smoothstep(0.15f, 0.4f, ring / pixel_width);
		if (seen == 0.0f) return false;
		if (u > 0.0f) {
			const float4 layer =
				seen * shade_disk(direction / u,
								  angular_momentum,
								  frame->look.z,
								  *frame,
								  *lattice);
			color += transmittance * layer.xyz;
			transmittance *= 1.0f - layer.w;
		}
		return true;
	}
};

/// The same for a hole that rotates.
static float3 trace_rotating(float3 position, float3 direction, float pixel,
							 constant FrameUniforms &frame,
							 NoiseTexture lattice) {
	const RotatingStart start =
		start_rotating(position, direction, -frame.look.z);
	const float radius = length(position);
	RotatingLight light;
	light.frame            = &frame;
	light.lattice          = &lattice;
	light.angular_momentum = start.path.angular_momentum;
	light.pixel_width      = radius * rsqrt(1.0f - 2.0f / radius) * pixel;
	light.color            = float3(0.0f);
	light.transmittance    = 1.0f;

	const RotatingEnd end = follow_rotating(start, frame.look.w, light);
	if (end.fate == PathFate::Escaped)
		light.color +=
			light.transmittance * sky(end.direction, pixel, lattice);
	return light.color;
}

static float3 trace(float3 position, float3 direction, float pixel,
					constant FrameUniforms &frame, NoiseTexture lattice) {
	return ROTATING
			   ? trace_rotating(position, direction, pixel, frame, lattice)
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

/// Traces a strip of the image, starting at \p first_row. The image fills the
/// top left corner of \p output.
kernel void render_black_hole(constant FrameUniforms &frame [[buffer(0)]],
							  constant uint &first_row [[buffer(1)]],
							  constant uint2 &image_size [[buffer(2)]],
							  texture2d<float, access::write> output
							  [[texture(0)]],
							  NoiseTexture lattice [[texture(1)]],
							  uint2 in_strip [[thread_position_in_grid]]) {
	const uint2 pixel = uint2(in_strip.x, in_strip.y + first_row);
	const float2 size = float2(image_size);
	const float angle = 2.0f * frame.camera_position.w / size.y; // of a pixel
	const float3 position = frame.camera_position.xyz;
	const float2 corner   = float2(pixel);

	const int rays =
		on_ring(
			position, view_direction(corner + 0.5f, size, frame), angle, frame)
			? RING_RAYS
			: 1;
	float3 color = float3(0.0f);
	for (int i = 0; i < rays; ++i) {
		// Spread evenly over the pixel; a single one goes through its centre.
		const float2 place = float2((float(i) + 0.5f) / float(rays),
									fract(0.5f + float(i) * 0.618034f));
		const float3 light = trace(position,
								   view_direction(corner + place, size, frame),
								   angle,
								   frame,
								   lattice);
		// Tone mapped first: a ray much brighter than white must not outweigh
		// the others.
		color += tone_map(light * frame.look.x);
	}
	output.write(float4(encode_srgb(color / float(rays)), 1.0f), pixel);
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
