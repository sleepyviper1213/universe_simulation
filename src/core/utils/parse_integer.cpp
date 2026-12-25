#include "core/utils/parse_integer.hpp"

#include "core/config.hpp"

#include <fmt/format.h>

#include <charconv>
#include <cstdint>
#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>

namespace universe_simulation {
namespace {
UNIVERSE_SIMULATION_ATTRIBUTE(cold) std::unexpected<ParseError>
fail(ParseKind kind, std::string_view text) {
	return std::unexpected(
		ParseError{.kind = kind, .quoted = std::string(text)});
}
} // namespace

std::string format_as(const ParseError &error) {
	switch (error.kind) {
	case ParseKind::Malformed:
		return fmt::format("'{}' is not an integer", error.quoted);
	case ParseKind::OutOfRange:
		return fmt::format("'{}' does not fit in 64 bits", error.quoted);
	}
	UNIVERSE_SIMULATION_UNREACHABLE();
}

std::expected<std::int64_t, ParseError> parse_integer(std::string_view text) {
	std::int64_t value{};
	const char *const first = std::to_address(text.begin());
	const char *const last  = std::to_address(text.end());
	const auto [end, ec]    = std::from_chars(first, last, value);
	// Trailing garbage is malformed whatever the prefix was, so it is checked
	// before an overflowing prefix is reported as out of range.
	if (ec == std::errc::invalid_argument || end != last)
		return fail(ParseKind::Malformed, text);
	if (ec != std::errc{}) return fail(ParseKind::OutOfRange, text);
	return value;
}

} // namespace universe_simulation
