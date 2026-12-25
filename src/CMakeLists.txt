# One directory per target; dependencies point strictly downward:
#
#     render ──► scene ──► physics
#        └─────────┴──────────┴──► core
#
# render needs Metal, so it exists on macOS only.
#
# A header in the same directory is included by its name alone ("units.hpp"), any
# other by its path from src/ ("physics/units.hpp"). When you add a module, add it
# to scripts/ci/check_layering.sh too.
add_subdirectory(core)
add_subdirectory(physics)
add_subdirectory(scene)
if(UNIVERSE_SIMULATION_BUILD_APP)
    add_subdirectory(render)
endif()
