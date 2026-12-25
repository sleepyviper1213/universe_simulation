#pragma once

#include "core/error/failure.hpp"

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace universe_simulation {

/// What can go wrong reading a number.
enum class ParseKind : std::uint8_t {
	Malformed,  ///< Not a decimal integer; `quoted` is the input.
	OutOfRange, ///< An integer outside int64; `quoted` is the input.
};

using ParseError = Failure<ParseKind>;

/// The message for \p error; makes ParseError formattable with {fmt}.
std::string format_as(const ParseError &error);

/**
 * \brief Parse a signed 64-bit integer from decimal ASCII.
 *
 * The whole of \p text must be the number: no spaces, no '+', no trailing
 * characters.
 */
[[nodiscard("the error is the only sign parsing failed")]]
std::expected<std::int64_t, ParseError> parse_integer(std::string_view text);

} // namespace universe_simulation
