// Fails the check its argument names: verify, must or expect. Exits with 0 only
// if that aborted; CTest also checks the report it printed
// (test/CMakeLists.txt).
#include "core/error/must.hpp"
#include "core/error/verify.hpp"
#include "core/utils/parse_integer.hpp"

#include <csignal>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string_view>

namespace {
// CTest fails a program killed by a signal whatever it printed, so the abort
// is turned into an ordinary exit.
extern "C" void on_abort(int /*signal*/) { std::_Exit(EXIT_SUCCESS); }
} // namespace

int main(int argc, char **argv) {
#ifdef _MSC_VER
	// The debug runtime's abort() would wait on a message box.
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
	if (std::signal(SIGABRT, on_abort) == SIG_ERR) return EXIT_FAILURE;
	const std::span args(argv, static_cast<std::size_t>(argc));
	const std::string_view check = args.back();
	if (check == "verify") UNIVERSE_SIMULATION_VERIFY(argc < 0, "the reason");
	if (check == "must")
		UNIVERSE_SIMULATION_MUST(universe_simulation::parse_integer("x"));
	if (check == "expect")
		UNIVERSE_SIMULATION_EXPECT(universe_simulation::parse_integer("x"),
								   "the reason");
	(void)std::puts("continued after the check");
	return EXIT_FAILURE;
}
