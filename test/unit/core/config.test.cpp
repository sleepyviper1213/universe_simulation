#include "core/config.hpp"

#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string>

namespace {

struct Empty {};

struct Packed {
	UNIVERSE_SIMULATION_NO_UNIQUE_ADDRESS Empty empty;
	long long value;
};

// Every name the list accepts, so each compiler parses its expansion.
UNIVERSE_SIMULATION_ATTRIBUTE(nodiscard("the sum is all it does"), const, hot,
							  flatten)

constexpr int
add(int a, int b) noexcept UNIVERSE_SIMULATION_NONBLOCKING {
	return a + b;
}

UNIVERSE_SIMULATION_ATTRIBUTE(nodiscard("reads only"), pure)

const std::string &
same(const std::string &text UNIVERSE_SIMULATION_LIFETIMEBOUND) {
	return text;
}

UNIVERSE_SIMULATION_ATTRIBUTE(noreturn, cold)

void fail() {
	UNIVERSE_SIMULATION_EH_THROW(std::runtime_error("expected"));
}

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage,bugprone-macro-parentheses)
#define UNIVERSE_SIMULATION_TEST_PLUS(x) +(x)
constexpr int SUM = 0 UNIVERSE_SIMULATION_PP_FOR_EACH(
	UNIVERSE_SIMULATION_TEST_PLUS, 1, 2, 3, 4);
#undef UNIVERSE_SIMULATION_TEST_PLUS

} // namespace

TEST_CASE("Exactly one compiler, system and architecture is detected",
		  "[config]") {
	STATIC_CHECK(UNIVERSE_SIMULATION_GCC + UNIVERSE_SIMULATION_CLANG +
					 UNIVERSE_SIMULATION_MSVC ==
				 1);
	STATIC_CHECK(UNIVERSE_SIMULATION_WINDOWS + UNIVERSE_SIMULATION_LINUX +
					 UNIVERSE_SIMULATION_APPLE ==
				 1);
	STATIC_CHECK(UNIVERSE_SIMULATION_X86_64 + UNIVERSE_SIMULATION_AARCH64 == 1);
}

TEST_CASE("An empty member marked no-unique-address takes no space",
		  "[config]") {
	STATIC_CHECK(sizeof(Packed) == sizeof(long long));
}

TEST_CASE("The macro loop visits every item", "[config]") {
	STATIC_CHECK(SUM == 10);
}

TEST_CASE("Attributed functions behave as written", "[config]") {
	const std::string text = "text";
	CHECK(add(2, 3) == 5);
	CHECK(&same(text) == &text);
}

TEST_CASE("The exception macros throw and catch", "[config]") {
	bool caught = false;
	UNIVERSE_SIMULATION_EH_TRY { fail(); }
	UNIVERSE_SIMULATION_EH_CATCH(const std::runtime_error &) { caught = true; }
	CHECK(caught);
}
