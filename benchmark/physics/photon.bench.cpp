#include "physics/photon.hpp"

#include "physics/units.hpp"
#include "physics/vec3.hpp"

#include <benchmark/benchmark.h>

namespace {
namespace physics = universe_simulation::physics;
using physics::geometric_length;

/// A photon that passes the hole at \p impact gravitational radii.
void BM_trace_photon(benchmark::State &state, double impact) {
	const physics::PhotonState start{
		.position = physics::hole_centre +
					physics::Vec3(-40.0, impact, 0.0) * geometric_length,
		.tangent  = physics::Vec3(1.0, 0.0, 0.0) * mp_units::one};
	for (auto _ : state) {
		benchmark::DoNotOptimize(
			physics::trace_photon(start, 50.0 * geometric_length));
	}
}

BENCHMARK_CAPTURE(BM_trace_photon, captured, 3.0);
BENCHMARK_CAPTURE(BM_trace_photon, escaped, 10.0);
} // namespace
