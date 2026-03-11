#include "finders/Validation.hpp"

namespace finders{

auto biome_ok(int mc,Structure st,int id) -> bool{
	return isViableFeatureBiome(mc,raw(st),id)!=0;
}

auto pos_ok(Structure st,Generator&g,int x,int z,std::uint32_t fl) -> int{
	return isViableStructurePos(raw(st),&g,x,z,fl);
}

auto terrain_ok(Structure st,Generator&g,int x,int z) -> int{
	return isViableStructureTerrain(raw(st),&g,x,z);
}

auto end_city_terrain_ok(const Generator&g,const SurfaceNoise&sn,int x,int z)
	-> int{
	return isViableEndCityTerrain(&g,&sn,x,z);
}

} 
