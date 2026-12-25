#include "core/utils/parse_integer.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <fmt/format.h>

#include <cstdint>
#include <limits>
#include <string_view>

using universe_simulation::parse_integer;
using universe_simulation::ParseKind;

TEST_CASE("Decimal integers parse, including the int64 bounds", "[parse]") {
	CHECK(parse_integer("0") == 0);
	CHECK(parse_integer("-7") == -7);
	CHECK(parse_integer("9223372036854775807") ==
		  std::numeric_limits<std::int64_t>::max());
	CHECK(parse_integer("-9223372036854775808") ==
		  std::numeric_limits<std::int64_t>::min());
}

TEST_CASE("Text that is not a whole integer is malformed", "[parse]") {
	const std::string_view text = GENERATE(as<std::string_view>{},
										   "",
										   "-",
										   "+1",
										   " 1",
										   "1.5",
										   "12abc",
										   "99999999999999999999-");
	CAPTURE(text);
	const auto result = parse_integer(text);
	REQUIRE_FALSE(result.has_value());
	CHECK(result.error().kind == ParseKind::Malformed);
	CHECK(result.error().quoted == text);
}

TEST_CASE("Integers outside int64 are out of range", "[parse]") {
	const std::string_view text = GENERATE(
		as<std::string_view>{}, "9223372036854775808", "-9223372036854775809");
	CAPTURE(text);
	const auto result = parse_integer(text);
	REQUIRE_FALSE(result.has_value());
	CHECK(result.error().kind == ParseKind::OutOfRange);
}

TEST_CASE("A parse error formats as a sentence", "[parse]") {
	const auto result = parse_integer("x");
	REQUIRE_FALSE(result.has_value());
	CHECK(fmt::format("{}", result.error()) == "'x' is not an integer");
}
