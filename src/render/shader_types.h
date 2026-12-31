#pragma once

/**
 * \file
 * \brief What the CPU hands the shader. Compiled as C++ and as Metal Shading
 * Language: only four-float vectors, whose layout is the same in both.
 */

#ifdef __METAL_VERSION__
#include <metal_stdlib>
/// Metal wants an address space on a constant at namespace scope.
#define SHARED_CONSTANT constant constexpr
#else
#define SHARED_CONSTANT inline constexpr
#endif

namespace universe_simulation::render {

#ifdef __METAL_VERSION__
using Float4 = metal::float4;
#else
struct alignas(16) Float4 {
	float x, y, z, w;
};
#endif

/// Lengths are in units of GM/c^2.
struct FrameUniforms {
	Float4 camera_position; ///< w: tangent of half the vertical field of view.
	Float4 camera_right;
	Float4 camera_up;
	Float4 camera_forward;
	/// Inner radius, outer radius, peak temperature without spin (K),
	/// turbulence phase.
	Float4 disk;
	/// Exposure, whether to apply the relativistic shift (0 or 1), spin of the
	/// hole, 1/r of the closest orbit of light.
	Float4 look;
};

static_assert(sizeof(FrameUniforms) == 6 * 16);

/// Angle around the hole that an integration step covers.
SHARED_CONSTANT float ANGLE_STEP = 0.3F;
/// Less if 1/r would change by more than about this over the step, as it does
/// for light that heads almost straight for the hole.
SHARED_CONSTANT float MAX_INVERSE_RADIUS_STEP = 0.075F;

/// The disk's pattern is drawn afresh over this many units of time: rotating it
/// for longer would shear it into ever thinner spirals.
SHARED_CONSTANT float TURBULENCE_PERIOD = 180.0F;
/// Patterns before the first one comes back. Keeps the phase small enough for
/// a float.
SHARED_CONSTANT float TURBULENCE_CYCLES = 1024.0F;

/// Lattice points along each axis of the noise before it repeats. A power of
/// two, by which a float divides exactly.
SHARED_CONSTANT unsigned NOISE_SIZE = 64;

/// Of a CachedRay in ray_record.h, one for each pixel of an image.
SHARED_CONSTANT unsigned CACHED_RAY_BYTES = 32;

} // namespace universe_simulation::render

#undef SHARED_CONSTANT
