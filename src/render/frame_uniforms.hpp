#pragma once

#include "scene/scene.hpp"
#include "shader_types.h"

namespace universe_simulation::render {

/// What the shader needs to know about \p scene.
FrameUniforms make_frame_uniforms(const scene::Scene &scene);

/// Whether two frames look the same. Takes 0 and -0 for different, which only
/// costs an image.
bool same_picture(const FrameUniforms &a, const FrameUniforms &b);

/// Whether light takes the same paths to the camera in two frames, and meets
/// the disk in the same places. The disk itself may look different.
bool same_paths(const FrameUniforms &a, const FrameUniforms &b);

} // namespace universe_simulation::render
