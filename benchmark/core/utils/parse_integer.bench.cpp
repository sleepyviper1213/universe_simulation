#include "core/utils/parse_integer.hpp"

#include <benchmark/benchmark.h>

#include <string_view>

namespace {
void BM_parse_integer(benchmark::State &state, std::string_view text) {
	for (auto _ : state) {
		benchmark::DoNotOptimize(text);
		benchmark::DoNotOptimize(universe_simulation::parse_integer(text));
	}
}

BENCHMARK_CAPTURE(BM_parse_integer, one_digit, "7");
BENCHMARK_CAPTURE(BM_parse_integer, int64_max, "9223372036854775807");
} // namespace
