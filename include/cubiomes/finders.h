#pragma once



#include "generator.h"

#if defined(__cplusplus)
extern "C"{
#endif

#define MASK48 (((int64_t)1<<48)-1)


enum StructureType{
	Feature,
	Desert_Pyramid,
	Jungle_Temple,
	Jungle_Pyramid=Jungle_Temple,
	Swamp_Hut,
	Igloo,
	Village,
	Ocean_Ruin,
	Shipwreck,
	Monument,
	Mansion,
	Outpost,
	Ruined_Portal,
	Ruined_Portal_N,
	Ancient_City,
	Treasure,
	Mineshaft,
	Desert_Well,
	Geode,
	Fortress,
	Bastion,
	End_City,
	End_Gateway,
	End_Island,
	Trail_Ruins,
	Trial_Chambers,
	FEATURE_NUM
};

STRUCT(StructureConfig){
	int32_t salt;
	int8_t regionSize;
	int8_t chunkRange;
	uint8_t structType;
	int8_t dim;
	float rarity;
};

STRUCT(Pos){ int x,z; };
STRUCT(Pos3){ int x,y,z; };
STRUCT(MonumentSearchStats){
	int threadsUsed;
	int regionsScanned;
	int candidatesFound;
	int monumentsFound;
};
STRUCT(StructureSearchEntry){
	Pos pos;
	Pos grid;
	uint64_t distance2;
};
STRUCT(BiomeRouteStep){
	int biome;
	Pos chunk;
	Pos3 pos;
	uint64_t stepDist;
	uint64_t totalDist;
};
STRUCT(StructurePair){
	Pos first;
	Pos second;
	Pos firstGrid;
	Pos secondGrid;
	uint64_t distance2;
};
STRUCT(StructureQuad){
	Pos first;
	Pos second;
	Pos third;
	Pos fourth;
	Pos firstGrid;
	Pos secondGrid;
	Pos thirdGrid;
	Pos fourthGrid;
	uint64_t distance1;
	uint32_t spanX;
	uint32_t spanZ;
};
STRUCT(StructureSearchStats){
	int threadsUsed;
	int cellsScanned;
	int candidatesFound;
	int structuresFound;
	int groupsFound;
};
STRUCT(BiomeRouteStats){
	Pos spawn;
	int chunkRadius;
	int chunksScanned;
	int solidChunks;
	int biomesWanted;
	int biomesFound;
	int biomesMissed;
	int routeExact;
	uint64_t totalDist;
};

STRUCT(StrongholdIter){
	Pos pos;
	Pos nextapprox;
	int index;
	int ringnum;
	int ringmax;
	int ringidx;
	double angle;
	double dist;
	uint64_t rnds;
	int mc;
};

STRUCT(StructureVariant){
	uint8_t abandoned : 1;
	uint8_t giant : 1;
	uint8_t underground : 1;
	uint8_t airpocket : 1;
	uint8_t basement : 1;
	uint8_t cracked : 1;
	uint8_t size;
	uint8_t start;
	short biome;
	uint8_t rotation;
	uint8_t mirror;
	int16_t x,y,z;
	int16_t sx,sy,sz;
};

STRUCT(Piece){
	const char*name;
	Pos3 pos,bb0,bb1;
	uint8_t rot;
	int8_t depth;
	int8_t type;
	Piece*next;
};

STRUCT(EndIsland){
	int x,y,z;
	int r;
};

enum{
	BF_APPROX=0x01,
	BF_FORCED_OCEAN=FORCE_OCEAN_VARIANTS,
};

enum{
	MONUMENT_SCAN_REQUIRE_VIABLE=0x1,
	MONUMENT_SCAN_DEFAULT_MC=MC_1_21_3,
};
enum{
	STRUCTURE_SEARCH_REQUIRE_VIABLE=0x1,
	STRUCTURE_SEARCH_DEFAULT_MC=MC_1_21_3,
};
enum{
	BIOME_ROUTE_DEFAULT_MC=MC_1_21_3,
};
STRUCT(BiomeFilter){

	uint64_t tempsToFind;
	uint64_t otempToFind;
	uint64_t majorToFind;
	uint64_t edgesToFind;

	uint64_t raresToFind,raresToFindM;
	uint64_t shoreToFind,shoreToFindM;
	uint64_t riverToFind,riverToFindM;
	uint64_t oceanToFind;

	int specialCnt;

	uint32_t flags;

	uint64_t tempsToExcl;
	uint64_t majorToExcl;
	uint64_t edgesToExcl;
	uint64_t raresToExcl,raresToExclM;
	uint64_t shoreToExcl,shoreToExclM;
	uint64_t riverToExcl,riverToExclM;

	uint64_t biomeToExcl,biomeToExclM;
	uint64_t biomeToFind,biomeToFindM;
	uint64_t biomeToPick,biomeToPickM;
};


static inline uint64_t moveStructure(uint64_t baseSeed,int regX,int regZ){
	return (baseSeed-regX*341873128712-regZ*132897987541)&0xffffffffffff;
}

int getStructureConfig(int structureType,int mc,StructureConfig*sconf);

#if STRUCT_CONFIG_OVERRIDE
int getStructureConfig_override(int stype,int mc,StructureConfig*sconf);
#endif

int getStructurePos(int structureType,int mc,uint64_t seed,int regX,int regZ,
					Pos*pos);

static inline ATTR(const) Pos
	getFeaturePos(StructureConfig config,uint64_t seed,int regX,int regZ);

static inline ATTR(const) Pos
	getFeatureChunkInRegion(StructureConfig config,uint64_t seed,int regX,
							int regZ);

static inline ATTR(const) Pos
	getLargeStructurePos(StructureConfig config,uint64_t seed,int regX,
						 int regZ);

static inline ATTR(const) Pos
	getLargeStructureChunkInRegion(StructureConfig config,uint64_t seed,
								   int regX,int regZ);

int getMineshafts(int mc,uint64_t seed,int chunkX,int chunkZ,int chunkW,
				  int chunkH,Pos*out,int nout);

int findMonumentsParallel(
	uint64_t seed,int mc,int regX0,int regZ0,int regX1,int regZ1,Pos*out,
	int nout,uint32_t flags,MonumentSearchStats*stats);
int findStructuresParallel(
	uint64_t seed,int mc,int structureType,int gridX0,int gridZ0,int gridX1,
	int gridZ1,Pos*out,int nout,uint32_t flags,StructureSearchStats*stats);
int findNearestStructuresParallel(
	uint64_t seed,int mc,int structureType,int gridX0,int gridZ0,int gridX1,
	int gridZ1,int originX,int originZ,StructureSearchEntry*out,int nout,
	uint32_t flags,StructureSearchStats*stats);
int findNearestStructurePairsParallel(
	uint64_t seed,int mc,int structureType,int gridX0,int gridZ0,int gridX1,
	int gridZ1,int originX,int originZ,StructurePair*out,int nout,
	int maxPairDistance,uint32_t flags,StructureSearchStats*stats);
int findNearestStructureQuadsParallel(
	uint64_t seed,int mc,int structureType,int gridX0,int gridZ0,int gridX1,
	int gridZ1,StructureQuad*out,int nout,uint32_t flags,
	StructureSearchStats*stats);
int planBiomeRoute(
	uint64_t seed,int mc,int maxChunkRad,const int*ban,int banLen,
	BiomeRouteStep*out,int nout,BiomeRouteStats*stats);

static inline ATTR(const) int isSlimeChunk(uint64_t seed,int chunkX,int chunkZ){
	uint64_t rnd=seed;
	rnd+=(int)(chunkX*0x5ac0db);
	rnd+=(int)(chunkX*chunkX*0x4c1906);
	rnd+=(int)(chunkZ*0x5f24f);
	rnd+=(int)(chunkZ*chunkZ)*0x4307a7ULL;
	rnd^=0x3ad8025fULL;
	setSeed(&rnd,rnd);
	return nextInt(&rnd,10)==0;
}

int getEndIslands(EndIsland islands[2],int mc,uint64_t seed,int chunkX,
				  int chunkZ);

int mapEndIslandHeight(float*y,const EndNoise*en,uint64_t seed,int x,int z,
					   int w,int h,int scale);

int isEndChunkEmpty(const EndNoise*en,const SurfaceNoise*sn,uint64_t seed,
					int chunkX,int chunkZ);

Pos initFirstStronghold(StrongholdIter*sh,int mc,uint64_t s48);

int nextStronghold(StrongholdIter*sh,const Generator*g);

Pos estimateSpawn(const Generator*g,uint64_t*rng);

Pos getSpawn(const Generator*g);

Pos locateBiome(const Generator*g,int x,int y,int z,int radius,uint64_t validB,
				uint64_t validM,uint64_t*rng,int*passes);

static inline uint64_t getShadow(uint64_t seed){
	return -7379792620528906219LL-seed;
}

int isViableStructurePos(int structType,Generator*g,int blockX,int blockZ,
						 uint32_t flags);

int isViableFeatureBiome(int mc,int structureType,int biomeID);

int isViableStructureTerrain(int structType,Generator*g,int blockX,int blockZ);

int isViableEndCityTerrain(const Generator*g,const SurfaceNoise*sn,int blockX,
						   int blockZ);

inline static uint64_t chunkGenerateRnd(uint64_t worldSeed,int chunkX,
										int chunkZ){
	uint64_t rnd;
	setSeed(&rnd,worldSeed);
	rnd=(nextLong(&rnd)*chunkX)^(nextLong(&rnd)*chunkZ)^worldSeed;
	setSeed(&rnd,rnd);
	return rnd;
}

int getVariant(StructureVariant*sv,int structType,int mc,uint64_t seed,
			   int blockX,int blockZ,int biomeID);

int getEndCityPieces(Piece*pieces,uint64_t seed,int chunkX,int chunkZ);
enum{
	BASE_FLOOR,
	BASE_ROOF,
	BRIDGE_END,
	BRIDGE_GENTLE_STAIRS,
	BRIDGE_PIECE,
	BRIDGE_STEEP_STAIRS,
	FAT_TOWER_BASE,
	FAT_TOWER_MIDDLE,
	FAT_TOWER_TOP,
	SECOND_FLOOR_1,
	SECOND_FLOOR_2,
	SECOND_ROOF,
	END_SHIP,
	THIRD_FLOOR_1,
	THIRD_FLOOR_2,
	THIRD_ROOF,
	TOWER_BASE,
	TOWER_FLOOR,
	TOWER_PIECE,
	TOWER_TOP,
	END_CITY_PIECES_MAX=421
};

int getFortressPieces(Piece*list,int n,int mc,uint64_t seed,int chunkX,
					  int chunkZ);
enum{
	FORTRESS_START,
	BRIDGE_STRAIGHT,
	BRIDGE_CROSSING,
	BRIDGE_FORTIFIED_CROSSING,
	BRIDGE_STAIRS,
	BRIDGE_SPAWNER,
	BRIDGE_CORRIDOR_ENTRANCE,
	CORRIDOR_STRAIGHT,
	CORRIDOR_CROSSING,
	CORRIDOR_TURN_RIGHT,
	CORRIDOR_TURN_LEFT,
	CORRIDOR_STAIRS,
	CORRIDOR_T_CROSSING,
	CORRIDOR_NETHER_WART,
	FORTRESS_END,
	PIECE_COUNT,
};

void getFixedEndGateways(int mc,uint64_t seed,Pos src[20]);

Pos getLinkedGatewayChunk(const EndNoise*en,const SurfaceNoise*sn,uint64_t seed,
						  Pos src,Pos*dst);
Pos getLinkedGatewayPos(const EndNoise*en,const SurfaceNoise*sn,uint64_t seed,
						Pos src);

enum{
	HouseSmall,
	Church,
	Library,
	WoodHut,
	Butcher,
	FarmLarge,
	FarmSmall,
	Blacksmith,
	HouseLarge,
	HOUSE_NUM
};
uint64_t getHouseList(int*houses,uint64_t seed,int chunkX,int chunkZ);

static inline void idSetAdd(uint64_t*mL,uint64_t*mM,int id){
	switch(id&~0x3f){
	case 0:
		*mL|=1ULL<<id;
		break;
	case 128:
		*mM|=1ULL<<(id-128);
		break;
	}
}

static inline int idSetTest(uint64_t mL,uint64_t mM,int id){
	switch(id&~0x3f){
	case 0:
		return !!(mL&(1ULL<<id));
	case 128:
		return !!(mM&(1ULL<<(id-128)));
	}
	return 0;
}

int monteCarloBiomes(
	Generator*g,Range r,uint64_t*rng,double coverage,double confidence,
	int (*eval)(Generator*g,int scale,int x,int y,int z,void*data),void*data);

void setupBiomeFilter(BiomeFilter*bf,int mc,uint32_t flags,const int*required,
					  int requiredLen,const int*excluded,int excludedLen,
					  const int*matchany,int matchanyLen);

int checkForBiomes(Generator*g,int*cache,Range r,int dim,uint64_t seed,
				   const BiomeFilter*filter,volatile char*stop);

int checkForBiomesAtLayer(LayerStack*ls,Layer*entry,int*cache,uint64_t seed,
						  int x,int z,unsigned int w,unsigned int h,
						  const BiomeFilter*filter);

int checkForTemps(LayerStack*g,uint64_t seed,int x,int z,int w,int h,
				  const int tc[9]);

int getBiomeCenters(Pos*pos,int*siz,int nmax,Generator*g,Range r,int match,
					int minsiz,int tol,volatile char*stop);

int canBiomeGenerate(int layerId,int mc,uint32_t flags,int biomeID);

void genPotential(uint64_t*mL,uint64_t*mM,int layerId,int mc,uint32_t flags,
				  int biomeID);

void getAvailableBiomes(uint64_t*mL,uint64_t*mM,int layerId,int mc,
						uint32_t flags);

double getParaDescent(const DoublePerlinNoise*para,double factor,int x,int z,
					  int w,int h,int i0,int j0,int maxrad,int maxiter,
					  double alpha,void*data,int (*func)(void*,int,int,double));

int getParaRange(const DoublePerlinNoise*para,double*pmin,double*pmax,int x,
				 int z,int w,int h,void*data,int (*func)(void*,int,int,double));

const int*getBiomeParaExtremes(int mc);

const int*getBiomeParaLimits(int mc,int id);

void getPossibleBiomesForLimits(char ids[256],int mc,int limits[6][2]);

int getLargestRec(int match,const int*ids,int sx,int sz,Pos*p0,Pos*p1);

static inline ATTR(const) Pos
	getFeatureChunkInRegion(StructureConfig config,uint64_t seed,int regX,
							int regZ){

	Pos pos;
	const uint64_t K=0x5deece66dULL;
	const uint64_t M=(1ULL<<48)-1;
	const uint64_t b=0xb;

	seed=seed+regX*341873128712ULL+regZ*132897987541ULL+config.salt;
	seed=(seed^K);
	seed=(seed*K+b)&M;

	uint64_t r=config.chunkRange;
	if(r&(r-1)){
		pos.x=(int)(seed>>17)%r;
		seed=(seed*K+b)&M;
		pos.z=(int)(seed>>17)%r;
	}else{

		pos.x=(int)((r*(seed>>17))>>31);
		seed=(seed*K+b)&M;
		pos.z=(int)((r*(seed>>17))>>31);
	}

	return pos;
}

static inline ATTR(const) Pos
	getFeaturePos(StructureConfig config,uint64_t seed,int regX,int regZ){
	Pos pos=getFeatureChunkInRegion(config,seed,regX,regZ);

	pos.x=(int)(((uint64_t)regX*config.regionSize+pos.x)<<4);
	pos.z=(int)(((uint64_t)regZ*config.regionSize+pos.z)<<4);
	return pos;
}

static inline ATTR(const) Pos
	getLargeStructureChunkInRegion(StructureConfig config,uint64_t seed,
								   int regX,int regZ){
	Pos pos;
	const uint64_t K=0x5deece66dULL;
	const uint64_t M=(1ULL<<48)-1;
	const uint64_t b=0xb;

	seed=seed+regX*341873128712ULL+regZ*132897987541ULL+config.salt;
	seed=(seed^K);

	seed=(seed*K+b)&M;
	pos.x=(int)(seed>>17)%config.chunkRange;
	seed=(seed*K+b)&M;
	pos.x+=(int)(seed>>17)%config.chunkRange;

	seed=(seed*K+b)&M;
	pos.z=(int)(seed>>17)%config.chunkRange;
	seed=(seed*K+b)&M;
	pos.z+=(int)(seed>>17)%config.chunkRange;

	pos.x>>=1;
	pos.z>>=1;

	return pos;
}

static inline ATTR(const) Pos
	getLargeStructurePos(StructureConfig config,uint64_t seed,int regX,
						 int regZ){
	Pos pos=getLargeStructureChunkInRegion(config,seed,regX,regZ);

	pos.x=(int)(((uint64_t)regX*config.regionSize+pos.x)<<4);
	pos.z=(int)(((uint64_t)regZ*config.regionSize+pos.z)<<4);
	return pos;
}

#if defined(__cplusplus)
}
#endif
