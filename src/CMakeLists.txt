# One directory per target; dependencies point strictly downward:
#
#     app ──► core
#
# Include paths are rooted at src/, so a header is always included by its
# module-qualified path ("core/utils/parse_integer.hpp"). When you add a module,
# add it to scripts/ci/check_layering.sh too.
add_subdirectory(core)
add_subdirectory(app)
