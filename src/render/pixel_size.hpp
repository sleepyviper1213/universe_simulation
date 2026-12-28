#pragma once

#include <cstdint>

namespace universe_simulation::render {

/// The shader reads it as a uint2.
struct PixelSize {
	std::uint32_t width;
	std::uint32_t height;

	friend bool operator==(const PixelSize &, const PixelSize &) = default;
};

} // namespace universe_simulation::render
