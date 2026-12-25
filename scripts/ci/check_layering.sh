#!/usr/bin/env bash
# Fail if a module includes a header from a module above it (src/CMakeLists.txt).
# Include paths are rooted at src/, so the compiler would accept it.
set -euo pipefail
cd "$(dirname "$0")/../.."

# module: modules it may include, besides itself
declare -A allowed=(
    [core]=""
    [physics]="core"
    [scene]="core physics"
    [render]="core physics scene"
    [app]="core physics scene render"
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

[ "$status" -eq 0 ] && echo "layering holds"
exit "$status"
