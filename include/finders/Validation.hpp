#pragma once

#include "finders/Types.hpp"

namespace finders{

[[nodiscard]] auto biome_ok(int mc,Structure st,int id) -> bool;
[[nodiscard]] auto pos_ok(Structure st,Generator&g,int x,int z,
						  std::uint32_t fl=0) -> int;
[[nodiscard]] auto terrain_ok(Structure st,Generator&g,int x,int z) -> int;
[[nodiscard]] auto end_city_terrain_ok(const Generator&g,const SurfaceNoise&sn,
									   int x,int z) -> int;

} 
