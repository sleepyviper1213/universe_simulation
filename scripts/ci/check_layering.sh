#!/usr/bin/env bash
# Fail if a module includes a header from a module above it (src/CMakeLists.txt).
# Include paths are rooted at src/, so the compiler would accept it.
# Also fail if light and freely falling bodies get mixed up: they change at
# different rates, and tracing must not wait for bodies to move.
set -euo pipefail
cd "$(dirname "$0")/../.."

# module: modules it may include, besides itself
declare -A allowed=(
    [core]=""
    [physics]="core"
    [dynamics]="core physics"
    [scene]="core physics"
    [render]="core physics scene"
    [app]="core physics dynamics scene render"
)
status=0

for dir in src/*/; do
    module="$(basename "$dir")"
    if [ -z "${allowed[$module]+set}" ]; then
        echo "src/$module is not listed in scripts/ci/check_layering.sh" >&2
        status=1
        continue
    fi
    for other in "${!allowed[@]}"; do
        case " $module ${allowed[$module]} " in *" $other "*) continue ;; esac
        if grep -rnE "^[[:space:]]*#[[:space:]]*include[[:space:]]+\"$other/" "$dir" >&2; then
            echo "src/$module must not include $other/" >&2
            status=1
        fi
    done
done

# forbid_include <header in src/physics> <why> <file or directory>...
forbid_include() {
    local header="$1" why="$2"
    shift 2
    if grep -rnE "^[[:space:]]*#[[:space:]]*include[[:space:]]+\"(physics/)?$header\"" "$@" >&2; then
        echo "$why" >&2
        status=1
    fi
}
forbid_include '(rotating_)?orbit\.hpp' "light must not depend on the paths of bodies" \
    src/render src/physics/*photon.*
forbid_include '(rotating_)?photon\.hpp' "the paths of bodies must not depend on light" \
    src/physics/*orbit.* src/dynamics

[ "$status" -eq 0 ] && echo "layering holds"
exit "$status"
