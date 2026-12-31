#pragma once

#include "physics/units.hpp"
#include "scene.hpp"

#include <cstdint>

namespace universe_simulation::scene {

/// A point of the picture, from its middle, in units of half its height.
struct PicturePoint {
	double right;
	double up;
};

/// What the camera sees at a point of the picture.
struct Sight {
	enum class Kind : std::uint8_t {
		Shadow, ///< No light: it would have had to come out of the hole.
		Disk,
		Sky,
	};

	Kind kind;
	/// From the centre to the gas that is seen there. Only for the disk.
	physics::Radius disk_radius = 0.0 * physics::geometric_length;
};

/**
 * \brief What the camera sees at \p point.
 *
 * Follows one ray of light, by the accurate method and not the one the pictures
 * are drawn with. Gaps in the gas count as disk.
 */
Sight sight_at(const Scene &scene, const PicturePoint &point);

} // namespace universe_simulation::scene
