#pragma once

#include <fmt/format.h>

#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <string_view>

/// Abort, which is how a harness reports a finding, unless \p holds. Unlike
/// assert() it also checks in Release.
inline void
require(bool holds, std::string_view what,
		const std::source_location &where = std::source_location::current()) {
	if (holds) return;
	fmt::println(stderr, "{}:{}: {}", where.file_name(), where.line(), what);
	std::abort();
}
