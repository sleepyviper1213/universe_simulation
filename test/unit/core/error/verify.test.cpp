#include "core/error/verify.hpp"

#include <catch2/catch_test_macros.hpp>

// The failing side aborts the process, so verify_abort.cpp covers it.
TEST_CASE("A condition that holds is evaluated once and execution continues",
		  "[verify]") {
	int evaluations = 0;
	MY_PROJECT_VERIFY(++evaluations == 1);
	CHECK(evaluations == 1);
	MY_PROJECT_VERIFY(evaluations == 1, "with a message");
	CHECK(evaluations == 1);
}
