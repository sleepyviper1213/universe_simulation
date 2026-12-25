#!/usr/bin/env bash
# Fuzz every harness of test/fuzz for a fixed time. Linux and Clang.
#
#     cmake --workflow --preset x86_64-linux-gnu-clang-fuzz
#     scripts/fuzz.sh [seconds per harness, default 60]
#
# New inputs go to build/<preset>/fuzz-work/<harness>/; the checked-in corpus is
# only read. A crashing input is written to fuzz-artifacts/ and the script fails.
# Add it to the harness's directory under test/fuzz/corpus/ and fix the bug: from
# then on CTest replays it in every preset.
set -euo pipefail
cd "$(dirname "$0")/.."

seconds="${1:-60}"
preset=x86_64-linux-gnu-clang-fuzz
mkdir -p fuzz-artifacts
export ASAN_OPTIONS="abort_on_error=1:halt_on_error=1:detect_stack_use_after_return=1"
export UBSAN_OPTIONS="halt_on_error=1:print_stacktrace=1"

for source in test/fuzz/*.fuzz.cpp; do
    harness="$(basename "$source" .fuzz.cpp)"
    binary="build/$preset/test/fuzz/AddressSanitizer/universe_simulation_fuzz_$harness"
    if [ ! -x "$binary" ]; then
        echo "error: $binary not found. Build it first: cmake --workflow --preset $preset" >&2
        exit 1
    fi
    work="build/$preset/fuzz-work/$harness"
    mkdir -p "$work"
    echo "== $harness: ${seconds}s"
    "$binary" "$work" "test/fuzz/corpus/$harness" \
        -max_total_time="$seconds" -max_len=4096 -rss_limit_mb=2048 -timeout=10 \
        -print_final_stats=1 -artifact_prefix="fuzz-artifacts/$harness-"
done
