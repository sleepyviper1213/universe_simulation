# One directory per target; dependencies point strictly downward:
#
#     app ──► render ──► scene ──► physics
#      └────────┴───────────┴──────────┴──► core
#
#     dynamics ──► physics, core
#
# render must not include dynamics: tracing never waits for bodies to move.
# render and app need Metal, so they exist on macOS only.
#
# A header in the same directory is included by its name alone ("vec3.hpp"), any
# other by its path from src/ ("physics/vec3.hpp"). When you add a module, add it
# to scripts/ci/check_layering.sh too.
add_subdirectory(core)
add_subdirectory(physics)
add_subdirectory(dynamics)
add_subdirectory(scene)
if(UNIVERSE_SIMULATION_BUILD_APP)
    add_subdirectory(render)
    add_subdirectory(app)
endif()
