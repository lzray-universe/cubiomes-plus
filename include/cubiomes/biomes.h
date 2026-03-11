#pragma once



enum MCVersion{
	MC_UNDEF=0,
	MC_B1_7=1,
	MC_B1_8=2,
	MC_1_0_0=3,
	MC_1_0=MC_1_0_0,
	MC_1_1_0=4,
	MC_1_1=MC_1_1_0,
	MC_1_2_5=5,
	MC_1_2=MC_1_2_5,
	MC_1_3_2=6,
	MC_1_3=MC_1_3_2,
	MC_1_4_7=7,
	MC_1_4=MC_1_4_7,
	MC_1_5_2=8,
	MC_1_5=MC_1_5_2,
	MC_1_6_4=9,
	MC_1_6=MC_1_6_4,
	MC_1_7_10=10,
	MC_1_7=MC_1_7_10,
	MC_1_8_9=11,
	MC_1_8=MC_1_8_9,
	MC_1_9_4=12,
	MC_1_9=MC_1_9_4,
	MC_1_10_2=13,
	MC_1_10=MC_1_10_2,
	MC_1_11_2=14,
	MC_1_11=MC_1_11_2,
	MC_1_12_2=15,
	MC_1_12=MC_1_12_2,
	MC_1_13_2=16,
	MC_1_13=MC_1_13_2,
	MC_1_14_4=17,
	MC_1_14=MC_1_14_4,
	MC_1_15_2=18,
	MC_1_15=MC_1_15_2,
	MC_1_16_1=19,
	MC_1_16_5=20,
	MC_1_16=MC_1_16_5,
	MC_1_17_1=21,
	MC_1_17=MC_1_17_1,
	MC_1_18_2=22,
	MC_1_18=MC_1_18_2,
	MC_1_19_2=23,
	MC_1_19_4=24,
	MC_1_19=MC_1_19_4,
	MC_1_20_6=25,
	MC_1_20=MC_1_20_6,
	MC_1_21_1=26,
	MC_1_21_3=27,
	MC_1_21_WD=28,
	MC_1_21=MC_1_21_WD,
	MC_NEWEST=MC_1_21,
};

enum Dimension{
	DIM_NETHER=-1,
	DIM_OVERWORLD=0,
	DIM_END=+1,
	DIM_UNDEF=1000,
};

enum BiomeID{
	none=-1,

	ocean=0,
	plains=1,
	desert=2,
	mountains=3,
	forest=4,
	taiga=5,
	swamp=6,
	river=7,
	nether_wastes=8,
	the_end=9,

	frozen_ocean=10,
	frozen_river=11,
	snowy_tundra=12,
	snowy_mountains=13,
	mushroom_fields=14,
	mushroom_field_shore=15,
	beach=16,
	desert_hills=17,
	wooded_hills=18,
	taiga_hills=19,

	mountain_edge=20,
	jungle=21,
	jungle_hills=22,
	jungle_edge=23,
	deep_ocean=24,
	stone_shore=25,
	snowy_beach=26,
	birch_forest=27,
	birch_forest_hills=28,
	dark_forest=29,

	snowy_taiga=30,
	snowy_taiga_hills=31,
	giant_tree_taiga=32,
	giant_tree_taiga_hills=33,
	wooded_mountains=34,
	savanna=35,
	savanna_plateau=36,
	badlands=37,
	wooded_badlands_plateau=38,
	badlands_plateau=39,

	small_end_islands=40,
	end_midlands=41,
	end_highlands=42,
	end_barrens=43,
	warm_ocean=44,
	lukewarm_ocean=45,
	cold_ocean=46,
	deep_warm_ocean=47,
	deep_lukewarm_ocean=48,
	deep_cold_ocean=49,
	deep_frozen_ocean=50,

	seasonal_forest=51,
	rainforest=52,
	shrubland=53,

	the_void=127,

	sunflower_plains=129,
	desert_lakes=130,
	gravelly_mountains=131,
	flower_forest=132,
	taiga_mountains=133,
	swamp_hills=134,
	ice_spikes=140,
	modified_jungle=149,
	modified_jungle_edge=151,
	tall_birch_forest=155,
	tall_birch_hills=156,
	dark_forest_hills=157,
	snowy_taiga_mountains=158,
	giant_spruce_taiga=160,
	giant_spruce_taiga_hills=161,
	modified_gravelly_mountains=162,
	shattered_savanna=163,
	shattered_savanna_plateau=164,
	eroded_badlands=165,
	modified_wooded_badlands_plateau=166,
	modified_badlands_plateau=167,

	bamboo_jungle=168,
	bamboo_jungle_hills=169,

	soul_sand_valley=170,
	crimson_forest=171,
	warped_forest=172,
	basalt_deltas=173,

	dripstone_caves=174,
	lush_caves=175,

	meadow=177,
	grove=178,
	snowy_slopes=179,
	jagged_peaks=180,
	frozen_peaks=181,
	stony_peaks=182,
	deep_dark=183,
	mangrove_swamp=184,
	cherry_grove=185,
	pale_garden=186,
};


#define extremeHills mountains
#define swampland swamp
#define hell nether_wastes
#define sky the_end
#define frozenOcean frozen_ocean
#define frozenRiver frozen_river
#define icePlains snowy_tundra
#define iceMountains snowy_mountains
#define mushroomIsland mushroom_fields
#define mushroomIslandShore mushroom_field_shore
#define desertHills desert_hills
#define forestHills wooded_hills
#define taigaHills taiga_hills
#define extremeHillsEdge mountain_edge
#define jungleHills jungle_hills
#define jungleEdge jungle_edge
#define deepOcean deep_ocean
#define stoneBeach stone_shore
#define coldBeach snowy_beach
#define birchForest birch_forest
#define birchForestHills birch_forest_hills
#define roofedForest dark_forest
#define coldTaiga snowy_taiga
#define coldTaigaHills snowy_taiga_hills
#define megaTaiga giant_tree_taiga
#define megaTaigaHills giant_tree_taiga_hills
#define extremeHillsPlus wooded_mountains
#define savannaPlateau savanna_plateau
#define mesa badlands
#define mesaPlateau_F wooded_badlands_plateau
#define mesaPlateau badlands_plateau
#define warmOcean warm_ocean
#define lukewarmOcean lukewarm_ocean
#define coldOcean cold_ocean
#define warmDeepOcean deep_warm_ocean
#define lukewarmDeepOcean deep_lukewarm_ocean
#define coldDeepOcean deep_cold_ocean
#define frozenDeepOcean deep_frozen_ocean
#define old_growth_birch_forest tall_birch_forest
#define old_growth_pine_taiga giant_tree_taiga
#define old_growth_spruce_taiga giant_spruce_taiga
#define snowy_plains snowy_tundra
#define sparse_jungle jungle_edge
#define stony_shore stone_shore
#define windswept_hills mountains
#define windswept_forest wooded_mountains
#define windswept_gravelly_hills gravelly_mountains
#define windswept_savanna shattered_savanna
#define wooded_badlands wooded_badlands_plateau

#if defined(__cplusplus)
extern "C"{
#endif

int biomeExists(int mc,int id);
int isOverworld(int mc,int id);
int getDimension(int id);
int getMutated(int mc,int id);
int getCategory(int mc,int id);
int areSimilar(int mc,int id1,int id2);
int isMesa(int id);
int isShallowOcean(int id);
int isDeepOcean(int id);
int isOceanic(int id);
int isSnowy(int id);

#if defined(__cplusplus)
}
#endif
