#pragma once

#include "core/config.hpp"

#include <fmt/format.h>

#include <cstdio>
#include <source_location>
#include <string_view>

// An assertion that stays on in release builds.
//
// assert() vanishes under NDEBUG, so a broken invariant goes unnoticed in the
// build that runs in production. UNIVERSE_SIMULATION_VERIFY states a condition
// the program cannot continue without: if it is false the process reports where
// and why, then aborts. Use it for broken invariants, never for a failure the
// caller can handle: that is a std::expected.
//
//   UNIVERSE_SIMULATION_VERIFY(index < size_);
//   UNIVERSE_SIMULATION_VERIFY(fd >= 0, "the log is opened at start-up");
//
// The condition is evaluated exactly once. The message is optional and must be
// a string literal or string_view.
namespace universe_simulation::detail {

// Not UNIVERSE_SIMULATION_ATTRIBUTE: this header is installed (see
// core/config.hpp).
[[noreturn]] UNIVERSE_SIMULATION_COLD_FN inline void
verify_failed(const char *condition, std::string_view message,
			  const std::source_location &where) {
	fmt::println(stderr,
				 "\nVERIFY failed: {}\n  at {}:{} in {}",
				 condition,
				 where.file_name(),
				 where.line(),
				 where.function_name());
	if (!message.empty()) fmt::println(stderr, "  {}", message);
	(void)std::fflush(stderr);
	UNIVERSE_SIMULATION_TERMINATE();
}

} // namespace universe_simulation::detail

#define UNIVERSE_SIMULATION_VERIFY(condition, ...)                             \
	do {                                                                       \
		if (!(condition)) [[unlikely]]                                         \
			::universe_simulation::detail::verify_failed(                      \
				#condition,                                                    \
				::std::string_view{__VA_ARGS__},                               \
				::std::source_location::current());                            \
	} while (false)
