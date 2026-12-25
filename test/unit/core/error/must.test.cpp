#include "core/error/must.hpp"

#include <catch2/catch_test_macros.hpp>

#include <expected>
#include <memory>
#include <string>

// The failing side aborts the process, so verify_abort.cpp covers it.
namespace {

struct Unformattable {};

std::expected<std::unique_ptr<int>, int> boxed() {
	return std::make_unique<int>(7);
}

std::expected<void, Unformattable> nothing() { return {}; }

} // namespace

TEST_CASE("MUST and EXPECT give the value and evaluate once", "[must]") {
	int evaluations = 0;
	const auto next = [&evaluations]() -> std::expected<int, std::string> {
		return ++evaluations;
	};
	CHECK(MY_PROJECT_MUST(next()) == 1);
	CHECK(MY_PROJECT_EXPECT(next(), "known good") == 2);
	CHECK(evaluations == 2);
}

TEST_CASE("A move-only value is moved out of a temporary", "[must]") {
	const auto box = MY_PROJECT_MUST(boxed());
	REQUIRE(box != nullptr);
	CHECK(*box == 7);
}

TEST_CASE("A value is copied from a variable, which keeps it", "[must]") {
	const std::expected<std::string, int> kept = "kept";
	CHECK(MY_PROJECT_MUST(kept) == "kept");
	CHECK(kept == "kept");
}

TEST_CASE("An expected<void> and an unformattable error are accepted",
		  "[must]") {
	MY_PROJECT_MUST(nothing());
	MY_PROJECT_EXPECT(nothing(), "nothing to give");
	SUCCEED();
}
