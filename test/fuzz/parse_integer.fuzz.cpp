// Fuzzes parse_integer: an accepted input means the same number when it is
// printed and read back, and a rejected one is quoted in the error.

#include "core/utils/parse_integer.hpp"

#include "require.hpp"

#include <fmt/format.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): libFuzzer passes bytes as uint8_t
	const std::string_view input(reinterpret_cast<const char *>(data), size);
	const auto parsed = universe_simulation::parse_integer(input);
	if (!parsed) {
		require(parsed.error().quoted == input, "the error quotes other text");
		return 0;
	}
	require(universe_simulation::parse_integer(fmt::format("{}", *parsed)) ==
				*parsed,
			"an accepted integer changed going through print and parse");
	return 0;
}
