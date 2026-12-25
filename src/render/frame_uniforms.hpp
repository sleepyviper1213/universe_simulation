#pragma once

#include "scene/scene.hpp"
#include "shader_types.h"

namespace universe_simulation::render {

/// What the shader needs to know about \p scene.
FrameUniforms make_frame_uniforms(const scene::Scene &scene);

} // namespace universe_simulation::render
