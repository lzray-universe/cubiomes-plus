// Based on cubiomes (https://github.com/Cubitect/cubiomes)
// Original work Copyright (c) 2020 Cubitect, licensed under MIT
// Modified work Copyright (c) 2025 lzray-universe

#include "biomes.h"

#include<array>
#include<cstdint>

namespace{

template<typename T,std::size_t N>
[[nodiscard]] constexpr auto contains(const std::array<T,N>&values,
									  int id) noexcept -> bool{
	for(const auto value : values){
		if(static_cast<int>(value)==id){
			return true;
		}
	}
	return false;
}

[[nodiscard]] auto exists_modern(int mc,int id) noexcept -> int{
	if(id>=soul_sand_valley&&id<=basalt_deltas){
		return 1;
	}
	if(id>=small_end_islands&&id<=end_barrens){
		return 1;
	}
	if(id==pale_garden){
		return mc>=MC_1_21_WD;
	}
	if(id==cherry_grove){
		return mc>=MC_1_20;
	}
	if(id==deep_dark||id==mangrove_swamp){
		return mc>=MC_1_19_2;
	}

	static constexpr std::array modern_ids{ocean,
										   plains,
										   desert,
										   mountains,
										   forest,
										   taiga,
										   swamp,
										   river,
										   nether_wastes,
										   the_end,
										   frozen_ocean,
										   frozen_river,
										   snowy_tundra,
										   mushroom_fields,
										   beach,
										   jungle,
										   jungle_edge,
										   deep_ocean,
										   stone_shore,
										   snowy_beach,
										   birch_forest,
										   dark_forest,
										   snowy_taiga,
										   giant_tree_taiga,
										   wooded_mountains,
										   savanna,
										   savanna_plateau,
										   badlands,
										   wooded_badlands_plateau,
										   warm_ocean,
										   lukewarm_ocean,
										   cold_ocean,
										   deep_warm_ocean,
										   deep_lukewarm_ocean,
										   deep_cold_ocean,
										   deep_frozen_ocean,
										   sunflower_plains,
										   gravelly_mountains,
										   flower_forest,
										   ice_spikes,
										   tall_birch_forest,
										   giant_spruce_taiga,
										   shattered_savanna,
										   eroded_badlands,
										   bamboo_jungle,
										   dripstone_caves,
										   lush_caves,
										   meadow,
										   grove,
										   snowy_slopes,
										   stony_peaks,
										   jagged_peaks,
										   frozen_peaks};
	return contains(modern_ids,id)?1:0;
}

[[nodiscard]] auto exists_legacy_beta(int id) noexcept -> int{
	static constexpr std::array beta_ids{
		plains, desert,			forest,	   taiga,	 swamp,snowy_tundra,
		savanna,seasonal_forest,rainforest,shrubland,ocean,frozen_ocean};
	return contains(beta_ids,id)?1:0;
}

} 

extern "C"{

int biomeExists(int mc,int id){
	if(mc>=MC_1_18){
		return exists_modern(mc,id);
	}

	if(mc<=MC_B1_7){
		return exists_legacy_beta(id);
	}

	if(mc<=MC_B1_8){
		switch(id){
		case frozen_ocean:
		case frozen_river:
		case snowy_tundra:
		case mushroom_fields:
		case mushroom_field_shore:
		case the_end:
			return 0;
		default:
			break;
		}
	}

	if(mc<=MC_1_0){
		switch(id){
		case snowy_mountains:
		case beach:
		case desert_hills:
		case wooded_hills:
		case taiga_hills:
		case mountain_edge:
			return 0;
		default:
			break;
		}
	}

	if(id>=ocean&&id<=mountain_edge)
		return 1;
	if(id>=jungle&&id<=jungle_hills)
		return mc>=MC_1_2;
	if(id>=jungle_edge&&id<=badlands_plateau)
		return mc>=MC_1_7;
	if(id>=small_end_islands&&id<=end_barrens)
		return mc>=MC_1_9;
	if(id>=warm_ocean&&id<=deep_frozen_ocean)
		return mc>=MC_1_13;

	switch(id){
	case the_void:
		return mc>=MC_1_9;
	case sunflower_plains:
	case desert_lakes:
	case gravelly_mountains:
	case flower_forest:
	case taiga_mountains:
	case swamp_hills:
	case ice_spikes:
	case modified_jungle:
	case modified_jungle_edge:
	case tall_birch_forest:
	case tall_birch_hills:
	case dark_forest_hills:
	case snowy_taiga_mountains:
	case giant_spruce_taiga:
	case giant_spruce_taiga_hills:
	case modified_gravelly_mountains:
	case shattered_savanna:
	case shattered_savanna_plateau:
	case eroded_badlands:
	case modified_wooded_badlands_plateau:
	case modified_badlands_plateau:
		return mc>=MC_1_7;
	case bamboo_jungle:
	case bamboo_jungle_hills:
		return mc>=MC_1_14;
	case soul_sand_valley:
	case crimson_forest:
	case warped_forest:
	case basalt_deltas:
		return mc>=MC_1_16_1;
	case dripstone_caves:
	case lush_caves:
		return mc>=MC_1_17;
	default:
		return 0;
	}
}

int isOverworld(int mc,int id){
	if(!biomeExists(mc,id)){
		return 0;
	}

	if(id>=small_end_islands&&id<=end_barrens)
		return 0;
	if(id>=soul_sand_valley&&id<=basalt_deltas)
		return 0;

	switch(id){
	case nether_wastes:
	case the_end:
		return 0;
	case frozen_ocean:
		return mc<=MC_1_6||mc>=MC_1_13;
	case mountain_edge:
		return mc<=MC_1_6;
	case deep_warm_ocean:
	case the_void:
		return 0;
	case tall_birch_forest:
		return mc<=MC_1_8||mc>=MC_1_11;
	case dripstone_caves:
	case lush_caves:
		return mc>=MC_1_18;
	default:
		return 1;
	}
}

int getDimension(int id){
	if(id>=small_end_islands&&id<=end_barrens)
		return DIM_END;
	if(id>=soul_sand_valley&&id<=basalt_deltas)
		return DIM_NETHER;
	if(id==the_end)
		return DIM_END;
	if(id==nether_wastes)
		return DIM_NETHER;
	return DIM_OVERWORLD;
}

int getMutated(int mc,int id){
	switch(id){
	case plains:
		return sunflower_plains;
	case desert:
		return desert_lakes;
	case mountains:
		return gravelly_mountains;
	case forest:
		return flower_forest;
	case taiga:
		return taiga_mountains;
	case swamp:
		return swamp_hills;
	case snowy_tundra:
		return ice_spikes;
	case jungle:
		return modified_jungle;
	case jungle_edge:
		return modified_jungle_edge;
	case birch_forest:
		return (mc>=MC_1_9&&mc<=MC_1_10)?tall_birch_hills:tall_birch_forest;
	case birch_forest_hills:
		return (mc>=MC_1_9&&mc<=MC_1_10)?none:tall_birch_hills;
	case dark_forest:
		return dark_forest_hills;
	case snowy_taiga:
		return snowy_taiga_mountains;
	case giant_tree_taiga:
		return giant_spruce_taiga;
	case giant_tree_taiga_hills:
		return giant_spruce_taiga_hills;
	case wooded_mountains:
		return modified_gravelly_mountains;
	case savanna:
		return shattered_savanna;
	case savanna_plateau:
		return shattered_savanna_plateau;
	case badlands:
		return eroded_badlands;
	case wooded_badlands_plateau:
		return modified_wooded_badlands_plateau;
	case badlands_plateau:
		return modified_badlands_plateau;
	default:
		return none;
	}
}

int getCategory(int mc,int id){
	switch(id){
	case beach:
	case snowy_beach:
		return beach;

	case desert:
	case desert_hills:
	case desert_lakes:
		return desert;

	case mountains:
	case mountain_edge:
	case wooded_mountains:
	case gravelly_mountains:
	case modified_gravelly_mountains:
		return mountains;

	case forest:
	case wooded_hills:
	case birch_forest:
	case birch_forest_hills:
	case dark_forest:
	case flower_forest:
	case tall_birch_forest:
	case tall_birch_hills:
	case dark_forest_hills:
		return forest;

	case snowy_tundra:
	case snowy_mountains:
	case ice_spikes:
		return snowy_tundra;

	case jungle:
	case jungle_hills:
	case jungle_edge:
	case modified_jungle:
	case modified_jungle_edge:
	case bamboo_jungle:
	case bamboo_jungle_hills:
		return jungle;

	case badlands:
	case eroded_badlands:
	case modified_wooded_badlands_plateau:
	case modified_badlands_plateau:
		return mesa;

	case wooded_badlands_plateau:
	case badlands_plateau:
		return mc<=MC_1_15?mesa:badlands_plateau;

	case mushroom_fields:
	case mushroom_field_shore:
		return mushroom_fields;

	case stone_shore:
		return stone_shore;

	case ocean:
	case frozen_ocean:
	case deep_ocean:
	case warm_ocean:
	case lukewarm_ocean:
	case cold_ocean:
	case deep_warm_ocean:
	case deep_lukewarm_ocean:
	case deep_cold_ocean:
	case deep_frozen_ocean:
		return ocean;

	case plains:
	case sunflower_plains:
		return plains;

	case river:
	case frozen_river:
		return river;

	case savanna:
	case savanna_plateau:
	case shattered_savanna:
	case shattered_savanna_plateau:
		return savanna;

	case swamp:
	case swamp_hills:
		return swamp;

	case taiga:
	case taiga_hills:
	case snowy_taiga:
	case snowy_taiga_hills:
	case giant_tree_taiga:
	case giant_tree_taiga_hills:
	case taiga_mountains:
	case snowy_taiga_mountains:
	case giant_spruce_taiga:
	case giant_spruce_taiga_hills:
		return taiga;

	case nether_wastes:
	case soul_sand_valley:
	case crimson_forest:
	case warped_forest:
	case basalt_deltas:
		return nether_wastes;

	default:
		return none;
	}
}

int areSimilar(int mc,int id1,int id2){
	if(id1==id2)
		return 1;

	if(mc<=MC_1_15&&(id1==wooded_badlands_plateau||id1==badlands_plateau)){
		return id2==wooded_badlands_plateau||id2==badlands_plateau;
	}

	return getCategory(mc,id1)==getCategory(mc,id2);
}

int isMesa(int id){
	switch(id){
	case badlands:
	case eroded_badlands:
	case modified_wooded_badlands_plateau:
	case modified_badlands_plateau:
	case wooded_badlands_plateau:
	case badlands_plateau:
		return 1;
	default:
		return 0;
	}
}

int isShallowOcean(int id){
	constexpr std::uint64_t shallow_bits=
		(1ULL<<ocean)|(1ULL<<frozen_ocean)|(1ULL<<warm_ocean)|
		(1ULL<<lukewarm_ocean)|(1ULL<<cold_ocean);
	return static_cast<std::uint32_t>(id)<64&&((1ULL<<id)&shallow_bits);
}

int isDeepOcean(int id){
	constexpr std::uint64_t deep_bits=
		(1ULL<<deep_ocean)|(1ULL<<deep_warm_ocean)|(1ULL<<deep_lukewarm_ocean)|
		(1ULL<<deep_cold_ocean)|(1ULL<<deep_frozen_ocean);
	return static_cast<std::uint32_t>(id)<64&&((1ULL<<id)&deep_bits);
}

int isOceanic(int id){
	constexpr std::uint64_t ocean_bits=
		(1ULL<<ocean)|(1ULL<<frozen_ocean)|(1ULL<<warm_ocean)|
		(1ULL<<lukewarm_ocean)|(1ULL<<cold_ocean)|(1ULL<<deep_ocean)|
		(1ULL<<deep_warm_ocean)|(1ULL<<deep_lukewarm_ocean)|
		(1ULL<<deep_cold_ocean)|(1ULL<<deep_frozen_ocean);
	return static_cast<std::uint32_t>(id)<64&&((1ULL<<id)&ocean_bits);
}

int isSnowy(int id){
	switch(id){
	case frozen_ocean:
	case frozen_river:
	case snowy_tundra:
	case snowy_mountains:
	case snowy_beach:
	case snowy_taiga:
	case snowy_taiga_hills:
	case ice_spikes:
	case snowy_taiga_mountains:
		return 1;
	default:
		return 0;
	}
}

} 
