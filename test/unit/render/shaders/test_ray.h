#pragma once

// What light_path.test.cpp and its kernel hand each other. Compiled as C++ and
// as Metal Shading Language.

#include "render/shader_types.h"

namespace universe_simulation::render {

struct TestRay {
	Float4 position;  ///< Of the observer. w: see the kernel.
	Float4 direction; ///< In the observer's frame, of length 1. w: likewise.
};

struct TestResult {
	/// Where the light comes from, if it escaped. w: the PathFate.
	Float4 direction;
	/// Where it last met the plane of the disk. w: 1 if it did, else 0. Only
	/// for a hole that rotates.
	Float4 crossing;
};

} // namespace universe_simulation::render
