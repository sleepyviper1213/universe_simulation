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
	/// Inner radius, outer radius, peak temperature (K), turbulence phase.
	Float4 disk;
	/// Exposure, whether to apply the relativistic shift (0 or 1).
	Float4 look;
};

static_assert(sizeof(FrameUniforms) == 6 * 16);

/// Length of an integration step near the hole, as a fraction of the radius.
SHARED_CONSTANT float RELATIVE_STEP = 0.08F;
/// Further out it is this times the radius, up to a limit: light bends less
/// there, and the longer steps halve the work.
SHARED_CONSTANT float RELATIVE_STEP_GROWTH = 0.01F;
SHARED_CONSTANT float MAX_RELATIVE_STEP    = 0.25F;

/// The disk's pattern is drawn afresh over this many units of time: rotating it
/// for longer would shear it into ever thinner spirals.
SHARED_CONSTANT float TURBULENCE_PERIOD = 180.0F;
/// Patterns before the first one comes back. Keeps the phase small enough for
/// a float.
SHARED_CONSTANT float TURBULENCE_CYCLES = 1024.0F;

} // namespace universe_simulation::render

#undef SHARED_CONSTANT
