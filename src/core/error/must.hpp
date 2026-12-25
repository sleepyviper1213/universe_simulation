#pragma once

#include "core/config.hpp"
#include "core/error/verify.hpp"

#include <fmt/format.h>

#include <source_location>
#include <string_view>
#include <type_traits>
#include <utility>

// Take the value out of a std::expected that must hold one, or abort.
//
// Rust's unwrap() and expect(), for the spots where an error means a broken
// assumption, not a failure to report: a call whose input was just validated,
// a lookup of a key that was just inserted. Where the error can happen, handle
// it or pass it on.
//
//   const auto port = UNIVERSE_SIMULATION_MUST(parse_integer("6379"));
//   const auto size = UNIVERSE_SIMULATION_EXPECT(parse_integer(text), "checked
//   above");
//
// std::expected::value() throws on an error, and operator* is undefined
// behaviour. These report the expression, the error (if its type can be
// formatted with {fmt}) and the message, then abort as
// UNIVERSE_SIMULATION_VERIFY does.
//
// The expression is evaluated once. The value is returned by value: moved out
// of a temporary, copied from a variable.
namespace universe_simulation::detail {

template <typename E>
[[noreturn]] UNIVERSE_SIMULATION_COLD_FN void
must_failed(const char *expression, const E &error, std::string_view message,
			const std::source_location &where) {
	const std::string_view separator = message.empty() ? "" : "\n  ";
	if constexpr (fmt::is_formattable<E>::value) {
		verify_failed(expression,
					  fmt::format("{}{}error: {}", message, separator, error),
					  where);
	} else {
		verify_failed(expression,
					  fmt::format("{}{}(error type has no formatter)",
								  message,
								  separator),
					  where);
	}
}

template <typename Expected>
std::remove_cvref_t<Expected>::value_type
must(Expected &&result, const char *expression, std::string_view message,
	 const std::source_location &where) {
	if (!result.has_value()) [[unlikely]]
		must_failed(expression, result.error(), message, where);
	return *std::forward<Expected>(result);
}

} // namespace universe_simulation::detail

// Macros so that the report can quote the expression.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)

/// The value of \p expression; \p message says why it cannot be an error.
#define UNIVERSE_SIMULATION_EXPECT(expression, message)                        \
	::universe_simulation::detail::must((expression),                          \
										#expression,                           \
										(message),                             \
										::std::source_location::current())

/// UNIVERSE_SIMULATION_EXPECT without a message.
#define UNIVERSE_SIMULATION_MUST(...)                                          \
	::universe_simulation::detail::must((__VA_ARGS__),                         \
										#__VA_ARGS__,                          \
										::std::string_view{},                  \
										::std::source_location::current())

// NOLINTEND(cppcoreguidelines-macro-usage)
