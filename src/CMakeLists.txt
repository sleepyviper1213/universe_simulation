# One directory per target; dependencies point strictly downward:
#
#     scene ──► physics ──► core
#
# A header in the same directory is included by its name alone ("units.hpp"), any
# other by its path from src/ ("physics/units.hpp"). When you add a module, add it
# to scripts/ci/check_layering.sh too.
add_subdirectory(core)
add_subdirectory(physics)
add_subdirectory(scene)
