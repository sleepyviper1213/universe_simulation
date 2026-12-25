#include "core/utils/parse_integer.hpp"
#include "core/version.hpp"

#include <CLI/CLI.hpp>
#include <fmt/base.h>
#include <spdlog/spdlog.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

namespace {
/// Print every number that parses. \return The process exit code.
int print_integers(const std::vector<std::string> &inputs) {
	int status = EXIT_SUCCESS;
	for (const std::string &input : inputs) {
		const auto value = universe_simulation::parse_integer(input);
		if (value) {
			fmt::println("{}", *value);
			continue;
		}
		spdlog::error("{}", format_as(value.error()));
		status = EXIT_FAILURE;
	}
	return status;
}

int run(int argc, char **argv) {
	CLI::App app{"Reads integers and prints them back"};
	app.set_version_flag("--version",
						 std::string(universe_simulation::VERSION));
	std::vector<std::string> inputs;
	app.add_option("integers", inputs, "Integers to read")->required();
	CLI11_PARSE(app, argc, argv);
	return print_integers(inputs);
}
} // namespace

int main(int argc, char **argv) {
	try {
		return run(argc, argv);
	} catch (const std::exception &error) {
		fmt::println(stderr, "fatal: {}", error.what());
		return EXIT_FAILURE;
	}
}
