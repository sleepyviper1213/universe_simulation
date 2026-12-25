#include "core/config.hpp"

#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string>

namespace {

struct Empty {};

struct Packed {
	MY_PROJECT_NO_UNIQUE_ADDRESS Empty empty;
	long long value;
};

// Every name the list accepts, so each compiler parses its expansion.
MY_PROJECT_ATTRIBUTE(nodiscard("the sum is all it does"), const, hot, flatten)

constexpr int
add(int a, int b) noexcept MY_PROJECT_NONBLOCKING {
	return a + b;
}

MY_PROJECT_ATTRIBUTE(nodiscard("reads only"), pure)

const std::string &
same(const std::string &text MY_PROJECT_LIFETIMEBOUND) {
	return text;
}

MY_PROJECT_ATTRIBUTE(noreturn, cold)

void fail() {
	MY_PROJECT_EH_THROW(std::runtime_error("expected"));
}

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage,bugprone-macro-parentheses)
#define MY_PROJECT_TEST_PLUS(x) +(x)
constexpr int SUM = 0 MY_PROJECT_PP_FOR_EACH(MY_PROJECT_TEST_PLUS, 1, 2, 3, 4);
#undef MY_PROJECT_TEST_PLUS

} // namespace

TEST_CASE("Exactly one compiler, system and architecture is detected",
		  "[config]") {
	STATIC_CHECK(MY_PROJECT_GCC + MY_PROJECT_CLANG + MY_PROJECT_MSVC == 1);
	STATIC_CHECK(MY_PROJECT_WINDOWS + MY_PROJECT_LINUX + MY_PROJECT_APPLE == 1);
	STATIC_CHECK(MY_PROJECT_X86_64 + MY_PROJECT_AARCH64 == 1);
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
	MY_PROJECT_EH_TRY { fail(); }
	MY_PROJECT_EH_CATCH(const std::runtime_error &) { caught = true; }
	CHECK(caught);
}
