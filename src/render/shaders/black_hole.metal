// A black hole, rotating or not, with a thin accretion disk, one light ray per
// pixel. Units: G = c = M = 1, so without rotation the horizon is at r = 2. The
// disk lies in the plane y = 0 and turns counter-clockwise seen from +y.

#include "render/shader_types.h"

#include <metal_stdlib>

using namespace metal;
using namespace universe_simulation::render;

/// The kernel is compiled once for a hole that rotates and once for one that
/// does not: the latter is quicker to draw.
constant bool ROTATING [[function_constant(0)]];

/// As ANGLE_STEP and MAX_INVERSE_RADIUS_STEP, for a hole that rotates. A step
/// costs more there, and these still keep the error of a direction below the
/// size of a pixel.
constant float ROTATING_ANGLE_STEP              = 0.3f;
constant float MAX_ROTATING_INVERSE_RADIUS_STEP = 0.08f;

constant float HORIZON_RADIUS       = 2.0f;
constant float PHOTON_SPHERE_RADIUS = 3.0f;
/// Of the disk around a hole that does not rotate.
constant float STILL_INNER_RADIUS = 6.0f;
constant int MAX_STEPS            = 200;

/// Radius of a star, in radians.
constant float STAR_RADIUS = 0.0011f;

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

// ---------------------------------------------------------------------------
// Light paths. Each stays in a plane through the centre of the hole, where
// u = 1/r obeys u'' = 3u^2 - u, the prime being the derivative by the angle
// around the centre (see physics/photon.hpp). So two numbers are all there is
// to integrate, and u = 0 is infinitely far away.
// ---------------------------------------------------------------------------

struct PathPoint {
	float u;
	float slope; ///< u', the change of u per radian.
};

/// The equation u'' = u (first + second u + third u^2).
struct Bending {
	float first, second, third;

	float at(float u) const { return u * (first + u * (second + u * third)); }
};

/// Around a hole that does not rotate.
static Bending still_bending() {
	Bending bending;
	bending.first  = -1.0f;
	bending.second = 3.0f;
	bending.third  = 0.0f;
	return bending;
}

/// One fourth-order Runge-Kutta step.
static PathPoint advance_path(PathPoint p, Bending bending, float step) {
	const float half_step = 0.5f * step;
	const float bend1     = bending.at(p.u);
	const float slope2    = p.slope + bend1 * half_step;
	const float bend2     = bending.at(p.u + p.slope * half_step);
	const float slope3    = p.slope + bend2 * half_step;
	const float bend3     = bending.at(p.u + slope2 * half_step);
	const float slope4    = p.slope + bend3 * step;
	const float bend4     = bending.at(p.u + slope3 * step);
	PathPoint next;
	next.u =
		p.u + (p.slope + 2.0f * (slope2 + slope3) + slope4) * (step / 6.0f);
	next.slope =
		p.slope + (bend1 + 2.0f * (bend2 + bend3) + bend4) * (step / 6.0f);
	return next;
}

/// The cubic through both ends of a step that has their slopes. Its argument
/// runs from 0 to 1 over the step.
struct StepCubic {
	float a, b, c, d;

	StepCubic(PathPoint from, PathPoint to, float step) {
		const float rise = to.u - from.u;
		d                = from.u;
		c                = from.slope * step;
		b                = 3.0f * rise - 2.0f * c - to.slope * step;
		a                = c + to.slope * step - 2.0f * rise;
	}

	float at(float t) const { return ((a * t + b) * t + c) * t + d; }

	/// Where it is zero, for a step that ends at or below zero.
	float root() const {
		float t = d / -(a + b + c); // of the straight line
		for (int i = 0; i < 2; ++i) // Newton's method
			t -= at(t) / ((3.0f * a * t + 2.0f * b) * t + c);
		return t;
	}
};

// ---------------------------------------------------------------------------
// Light paths around a rotating hole. They leave the plane, but the distance
// and the direction from the centre can still be followed apart from each other
// (Carter 1968, in Mino's parameter): u = 1/r obeys an equation like the one
// above, and the direction moves over the unit sphere, drawn to the axis a
// little. On top of that everything turns about the axis with the hole.
//
// Light followed backwards in time sees a hole that rotates the other way, so
// `spin` is negative here. physics/rotating_photon.hpp is the reference.
// ---------------------------------------------------------------------------

/// What a path has to do with the hole. Scaled so that the parameter along the
/// path is about the angle around the hole, as it is without rotation.
struct RotatingPath {
	Bending bending;
	float spin;
	float angular_momentum; ///< About the axis, for light of energy 1.
	float pull;             ///< Of the axis on the direction.
	float stiffness;        ///< Keeps the direction on the unit sphere.
	float turn_scale;

	/// Second derivative of the direction.
	float3 swerve(float3 direction) const {
		const float towards_axis = pull * direction.y;
		return float3(0.0f, towards_axis, 0.0f) -
			   (stiffness + 2.0f * towards_axis * direction.y) * direction;
	}

	/// Rate at which the hole drags the light about the axis.
	float turn(float u) const {
		return turn_scale * u * (2.0f - spin * angular_momentum * u) /
			   (1.0f + u * (spin * spin * u - 2.0f));
	}
};

struct Bearing {
	float3 direction; ///< From the centre of the hole.
	float3 slope;
};

/// The same method as in advance_path().
static Bearing advance_bearing(Bearing p, RotatingPath path, float step) {
	const float half_step = 0.5f * step;
	const float3 swerve1  = path.swerve(p.direction);
	const float3 slope2   = p.slope + swerve1 * half_step;
	const float3 swerve2  = path.swerve(p.direction + p.slope * half_step);
	const float3 slope3   = p.slope + swerve2 * half_step;
	const float3 swerve3  = path.swerve(p.direction + slope2 * half_step);
	const float3 slope4   = p.slope + swerve3 * step;
	const float3 swerve4  = path.swerve(p.direction + slope3 * step);
	Bearing next;
	next.direction =
		p.direction +
		(p.slope + 2.0f * (slope2 + slope3) + slope4) * (step / 6.0f);
	next.slope = p.slope + (swerve1 + 2.0f * (swerve2 + swerve3) + swerve4) *
							   (step / 6.0f);
	return next;
}

struct RotatingStart {
	RotatingPath path;
	PathPoint point;
	Bearing bearing;
	float norm; ///< Of the equation for u: 1 over the square of its scale.
};

/// The path that an observer at rest at \p position sees along \p direction.
static RotatingStart start_rotating(float3 position, float3 direction,
									float spin) {
	const float radius   = length(position);
	const float3 outward = position / radius;
	const float square   = spin * spin;
	const float sigma    = radius * radius + square * outward.y * outward.y;
	const float delta    = radius * (radius - 2.0f) + square;
	const float rate = 1.0f - 2.0f * radius / sigma; // of its clock, squared

	const float cosine   = dot(direction, outward);
	const float3 about   = float3(outward.z, 0.0f, -outward.x); // the axis
	const float sine     = max(length(about), 1e-6f);           // from the axis
	const float3 east    = about / sine;
	const float eastward = dot(direction, east);
	const float scale    = sqrt(sigma / rate);

	RotatingStart start;
	// Only the part around the axis notices the rotation.
	const float dragged =
		(eastward * sqrt(delta) - 2.0f * spin * radius * sine / sigma) / rate;
	const float3 slope   = (direction - cosine * outward) * scale +
						   (dragged - eastward * scale) * east;
	const float momentum = dragged * sine;
	const float energy   = dot(slope, slope);
	const float pull     = square * outward.y * outward.y;
	const float norm     = 1.0f / max(energy - pull + square, 1e-12f);
	const float root     = sqrt(norm);
	const float rest     = energy - pull - momentum * momentum;

	start.path.bending.first = (square - energy + pull) * norm;
	start.path.bending.second =
		3.0f * norm * ((momentum - spin) * (momentum - spin) + rest);
	start.path.bending.third    = -2.0f * square * rest * norm;
	start.path.spin             = spin;
	start.path.angular_momentum = momentum;
	start.path.pull             = square * norm;
	start.path.stiffness        = (energy - pull) * norm;
	start.path.turn_scale       = spin * root;

	start.point.u           = 1.0f / radius;
	start.point.slope       = -cosine * sqrt(sigma * delta / rate) * root *
							  start.point.u * start.point.u;
	start.bearing.direction = outward;
	start.bearing.slope     = slope * root;
	start.norm              = norm;
	return start;
}

/// \p v turned about the axis of the hole, counter-clockwise seen from +y.
static float3 turn_about_axis(float3 v, float angle) {
	const float c = cos(angle);
	const float s = sin(angle);
	return float3(c * v.x + s * v.z, v.y, c * v.z - s * v.x);
}

static PathPoint make_path_point(float u, float slope) {
	PathPoint point;
	point.u     = u;
	point.slope = slope;
	return point;
}

// ---------------------------------------------------------------------------
// Noise
// ---------------------------------------------------------------------------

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

/// Temperature of a Shakura-Sunyaev disk with no torque at its inner edge. It
/// peaks at 49/36 of the inner radius, and is given as a fraction of the peak
/// around a hole that does not rotate.
static float disk_temperature(float radius, float inner_radius) {
	const float x = inner_radius / radius;
	// The disk shines with T^4 over an area that goes with the square of its
	// inner radius. So this keeps the light of the whole disk the same.
	const float peak = sqrt(STILL_INNER_RADIUS / inner_radius);
	return peak * pow(x, 0.75f) * pow(max(1.0f - sqrt(x), 0.0f), 0.25f) /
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
	const float drag     = spin / (radius * sqrt(radius));
	const float distance = length(observer);
	const float height   = spin * observer.y / distance;
	const float observer_rate =
		sqrt(1.0f - 2.0f * distance / (distance * distance + height * height));
	return sqrt(1.0f - 3.0f / radius + 2.0f * drag) /
		   ((1.0f + drag) * (1.0f + angular_velocity * h_y) * observer_rate);
}

/// Light the disk adds where a ray crosses it at \p position, and in w how much
/// it hides of what lies behind. \p h_y is as for disk_redshift().
static float4 shade_disk(float3 position, float h_y,
						 constant FrameUniforms &frame) {
	const float inner  = frame.disk.x;
	const float outer  = frame.disk.y;
	const float radius = length(position);
	if (radius <= inner || radius >= outer) return float4(0.0f);

	const float spin             = ROTATING ? frame.look.z : 0.0f;
	const float angular_velocity = 1.0f / (radius * sqrt(radius) + spin);
	const float angle            = atan2(-position.z, position.x);
	const float density =
		disk_turbulence(radius, angle, angular_velocity, frame.disk.w);

	float shift = 1.0f;
	if (frame.look.y > 0.5f)
		shift = disk_redshift(
			h_y, radius, angular_velocity, frame.camera_position.xyz, spin);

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
	const float offset  = length(scaled - center) / cells;
	// A larger one is as much fainter.
	const float spread = max(STAR_RADIUS, pixel);
	const float shrink = STAR_RADIUS / spread;
	const float glow =
		shrink * shrink * exp(-offset * offset / (spread * spread));
	return black_body_color(mix(2800.0f, 12000.0f, b.y * b.y)) *
		   (glow * (0.15f + 3.0f * pow(b.x, 8.0f)));
}

static float3 sky(float3 direction, float pixel) {
	const float from_plane =
		dot(direction, normalize(float3(0.35f, 0.8f, 0.5f)));
	const float band = exp(-14.0f * from_plane * from_plane);
	float3 milky_way = float3(0.0f);
	if (band > 0.01f) { // too dark to see otherwise
		const float clouds = fractal_noise(direction * 5.0f + 40.0f);
		milky_way =
			float3(0.85f, 0.75f, 0.7f) * (0.10f * band * clouds * clouds);
	}
	return milky_way + star_layer(direction, 60.0f, 0.08f, 0.0f, pixel) +
		   star_layer(direction, 150.0f, 0.06f + 0.2f * band, 10.0f, pixel) *
			   0.4f;
}

// ---------------------------------------------------------------------------

/// Angle, in (0, pi], from \p outward towards \p sideways at which their plane
/// meets the disk's.
static float first_disk_crossing(float3 outward, float3 sideways) {
	if (outward.y == 0.0f) return M_PI_F;
	return outward.y > 0.0f ? atan2(outward.y, -sideways.y)
							: atan2(-outward.y, sideways.y);
}

/// The light an observer at rest at \p position sees along \p direction,
/// followed backwards in time. \p pixel is the angle a pixel covers.
static float3 trace_still(float3 position, float3 direction, float pixel,
						  constant FrameUniforms &frame) {
	// Axes of the plane the path stays in.
	const float radius     = length(position);
	const float3 outward   = position / radius;
	const float cosine     = dot(direction, outward);
	const float3 across    = direction - cosine * outward;
	const float sine       = max(length(across), 1e-6f);
	const float3 sideways  = across / sine;
	const float clock_rate = sqrt(1.0f - HORIZON_RADIUS / radius);
	const float h_y = radius * sine / clock_rate * cross(outward, sideways).y;

	PathPoint point;
	point.u     = 1.0f / radius;
	point.slope = -point.u * clock_rate * cosine / sine;

	float angle             = 0.0f; // from outward towards sideways
	float crossing          = first_disk_crossing(outward, sideways);
	float3 color            = float3(0.0f);
	float transmittance     = 1.0f;
	bool escaped            = false;
	const float pixel_width = radius / clock_rate * pixel;
	for (int i = 0; i < MAX_STEPS; ++i) {
		// ANGLE_STEP, or less where that would change u by too much.
		const float step =
			MAX_INVERSE_RADIUS_STEP /
			max(abs(point.slope), MAX_INVERSE_RADIUS_STEP / ANGLE_STEP);
		const PathPoint next = advance_path(point, still_bending(), step);

		// A step is shorter than the half turn between two crossings.
		if (crossing <= angle + step) {
			// A ring too thin for the rays of a pixel would break into dots, so
			// it fades out before that.
			const float ring = RING_WIDTH * exp(2.0f * M_PI_F - crossing);
			const float seen = smoothstep(0.15f, 0.4f, ring / pixel_width);
			if (seen == 0.0f) break;
			const float u =
				StepCubic(point, next, step).at((crossing - angle) / step);
			if (u > 0.0f) { // otherwise it escapes first
				const float3 place =
					(cos(crossing) * outward + sin(crossing) * sideways) / u;
				const float4 layer = seen * shade_disk(place, h_y, frame);
				color += transmittance * layer.xyz;
				transmittance *= 1.0f - layer.w;
			}
			crossing += M_PI_F;
		}

		if (next.u <= 0.0f) {
			escaped = true;
			angle += StepCubic(point, next, step).root() * step;
			break;
		}
		// Inwards inside the photon sphere: no way back, and no disk there.
		if (next.u > 1.0f / PHOTON_SPHERE_RADIUS && next.slope > 0.0f) break;
		point = next;
		angle += step;
	}
	// Here and not in the loop, so that neighbouring rays do it together. One
	// still circling the photon sphere is as good as captured.
	if (escaped)
		color += transmittance *
				 sky(cos(angle) * outward + sin(angle) * sideways, pixel);
	return color;
}

/// The same for a hole that rotates.
static float3 trace_rotating(float3 position, float3 direction, float pixel,
							 constant FrameUniforms &frame) {
	const RotatingStart start =
		start_rotating(position, direction, -frame.look.z);
	const RotatingPath path = start.path;
	PathPoint point         = start.point;
	Bearing bearing         = start.bearing;
	float turned            = 0.0f; // about the axis, by the hole
	float turn_rate         = path.turn(point.u);

	float angle             = 0.0f;
	float3 color            = float3(0.0f);
	float transmittance     = 1.0f;
	bool escaped            = false;
	const float radius      = length(position);
	const float pixel_width = radius / sqrt(1.0f - 2.0f / radius) * pixel;
	for (int i = 0; i < MAX_STEPS; ++i) {
		const float step =
			MAX_ROTATING_INVERSE_RADIUS_STEP /
			max(abs(point.slope),
				MAX_ROTATING_INVERSE_RADIUS_STEP / ROTATING_ANGLE_STEP);
		const PathPoint next       = advance_path(point, path.bending, step);
		const Bearing next_bearing = advance_bearing(bearing, path, step);
		const StepCubic inverse_radius = StepCubic(point, next, step);

		escaped = next.u <= 0.0f;
		// How much of the step is left before it escapes.
		const float part = escaped ? inverse_radius.root() : 1.0f;
		// Simpson's rule.
		const float next_turn_rate = path.turn(max(next.u, 0.0f));
		const float next_turned =
			turned +
			(turn_rate + 4.0f * path.turn(inverse_radius.at(0.5f * part)) +
			 next_turn_rate) *
				(part * step / 6.0f);

		const float height      = bearing.direction.y;
		const float next_height = next_bearing.direction.y;
		if (height != 0.0f && (height > 0.0f) != (next_height > 0.0f)) {
			const StepCubic heights =
				StepCubic(make_path_point(height, bearing.slope.y),
						  make_path_point(next_height, next_bearing.slope.y),
						  step);
			const float t = heights.root();
			const float ring =
				RING_WIDTH * exp(2.0f * M_PI_F - angle - t * step);
			const float seen = smoothstep(0.15f, 0.4f, ring / pixel_width);
			if (seen == 0.0f) {
				escaped = false;
				break;
			}
			const float u = inverse_radius.at(t);
			if (u > 0.0f) {
				const float x =
					StepCubic(
						make_path_point(bearing.direction.x, bearing.slope.x),
						make_path_point(next_bearing.direction.x,
										next_bearing.slope.x),
						step)
						.at(t);
				const float z =
					StepCubic(
						make_path_point(bearing.direction.z, bearing.slope.z),
						make_path_point(next_bearing.direction.z,
										next_bearing.slope.z),
						step)
						.at(t);
				const float3 place =
					turn_about_axis(float3(x, 0.0f, z),
									mix(turned, next_turned, t / part)) /
					u;
				const float4 layer =
					seen * shade_disk(place, path.angular_momentum, frame);
				color += transmittance * layer.xyz;
				transmittance *= 1.0f - layer.w;
			}
		}
		turned    = next_turned;
		turn_rate = next_turn_rate;
		if (escaped) {
			bearing = advance_bearing(bearing, path, part * step);
			break;
		}
		// Inwards inside the closest orbit of light: no way back.
		if (next.u > frame.look.w && next.slope > 0.0f) break;
		point   = next;
		bearing = next_bearing;
		angle += step;
	}
	if (escaped)
		color +=
			transmittance *
			sky(turn_about_axis(normalize(bearing.direction), turned), pixel);
	return color;
}

static float3 trace(float3 position, float3 direction, float pixel,
					constant FrameUniforms &frame) {
	return ROTATING ? trace_rotating(position, direction, pixel, frame)
					: trace_still(position, direction, pixel, frame);
}

/// Whether the pixel around \p direction may show the ring, which is too thin
/// for one ray to a pixel: most would miss it, and leave a dashed line.
static bool on_ring(float3 position, float3 direction, float pixel,
					constant FrameUniforms &frame) {
	const float radius = length(position);
	const float cosine = dot(direction, position) / radius;
	if (radius <= PHOTON_SPHERE_RADIUS || cosine >= 0.0f) return false;
	const float scale = radius / sqrt(1.0f - HORIZON_RADIUS / radius);
	float impact      = scale * sqrt(max(1.0f - cosine * cosine, 0.0f));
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
								   frame);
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
