#include "BackendInternal.h"
#include "biomes.h"
#include "finders.h"
#include "simd.h"

#include <algorithm>
#include <array>
#include <thread>
#include <vector>

namespace cubiomes::monument_detail{

constexpr std::uint64_t kMonumentBiomes1=
	(1ULL<<ocean)|(1ULL<<deep_ocean)|(1ULL<<river)|(1ULL<<frozen_river)|
	(1ULL<<frozen_ocean)|(1ULL<<deep_frozen_ocean)|(1ULL<<cold_ocean)|
	(1ULL<<deep_cold_ocean)|(1ULL<<lukewarm_ocean)|
	(1ULL<<deep_lukewarm_ocean)|(1ULL<<warm_ocean)|
	(1ULL<<deep_warm_ocean);
constexpr int kBatchSize=64;

struct WorkerParams{
	std::uint64_t seed;
	StructureConfig conf;
	int mc;
	int regX0;
	int regX1;
	int regZ0;
	int regZ1;
	bool requireViable;
	bool storePositions;
};

struct WorkerResult{
	std::vector<Pos> positions;
	int regionsScanned=0;
	int candidatesFound=0;
	int monumentsFound=0;
};

bool monumentViableFast(Generator*g,int mc,int blockX,int blockZ){
	if(mc<MC_1_18)
		return isViableStructurePos(Monument,g,blockX,blockZ,0)!=0;

	const int chunkX=blockX>>4;
	const int chunkZ=blockZ>>4;
	const int sampleX=chunkX*16+8;
	const int sampleZ=chunkZ*16+8;
	const int id=getBiomeAt(g,4,sampleX>>2,36>>2,sampleZ>>2);
	if(id<0||!isDeepOcean(id))
		return false;
	return areBiomesViable(g,sampleX,63,sampleZ,29,kMonumentBiomes1,0,0)!=0;
}

void flushBatch(const WorkerParams&params,Generator*g,std::array<int,kBatchSize>&regX,
				std::array<int,kBatchSize>&regZ,
				std::array<int,kBatchSize>&chunkX,
				std::array<int,kBatchSize>&chunkZ,
				std::array<int,kBatchSize>&blockX,
				std::array<int,kBatchSize>&blockZ,int*count,WorkerResult*result){
	if(*count<=0)
		return;

	const auto&dispatch=cubiomes::simd_detail::getSimdDispatch();
	dispatch.gridTransform(regX.data(),regZ.data(),chunkX.data(),chunkZ.data(),
						   *count,params.conf.regionSize,blockX.data(),
						   blockZ.data());
	result->candidatesFound+=*count;

	for(int i=0;i<*count;i++){
		if(params.requireViable&&!monumentViableFast(g,params.mc,blockX[i],blockZ[i]))
			continue;
		result->monumentsFound++;
		if(params.storePositions)
			result->positions.push_back({blockX[i],blockZ[i]});
	}

	*count=0;
}

WorkerResult scanSlice(const WorkerParams&params){
	WorkerResult result;
	Generator g{};
	Generator*gp=nullptr;

	if(params.requireViable){
		setupGenerator(&g,params.mc,0);
		applySeed(&g,DIM_OVERWORLD,params.seed);
		gp=&g;
	}

	std::array<int,kBatchSize> regX{};
	std::array<int,kBatchSize> regZ{};
	std::array<int,kBatchSize> chunkX{};
	std::array<int,kBatchSize> chunkZ{};
	std::array<int,kBatchSize> blockX{};
	std::array<int,kBatchSize> blockZ{};
	int count=0;

	for(int rz=params.regZ0;rz<=params.regZ1;rz++){
		for(int rx=params.regX0;rx<=params.regX1;rx++){
			const Pos chunk=
				getLargeStructureChunkInRegion(params.conf,params.seed,rx,rz);
			regX[count]=rx;
			regZ[count]=rz;
			chunkX[count]=chunk.x;
			chunkZ[count]=chunk.z;
			count++;
			result.regionsScanned++;
			if(count==kBatchSize)
				flushBatch(params,gp,regX,regZ,chunkX,chunkZ,blockX,blockZ,
						   &count,&result);
		}
	}

	flushBatch(params,gp,regX,regZ,chunkX,chunkZ,blockX,blockZ,&count,&result);
	return result;
}

} // namespace cubiomes::monument_detail

extern "C" int findMonumentsParallel(
	std::uint64_t seed,int mc,int regX0,int regZ0,int regX1,int regZ1,Pos*out,
	int nout,std::uint32_t flags,MonumentSearchStats*stats){
	if(mc<=MC_UNDEF)
		mc=MONUMENT_SCAN_DEFAULT_MC;
	if(regX0>regX1)
		std::swap(regX0,regX1);
	if(regZ0>regZ1)
		std::swap(regZ0,regZ1);

	if(stats)
		*stats={0,0,0,0};

	StructureConfig conf{};
	if(!getStructureConfig(Monument,mc,&conf))
		return 0;

	const bool requireViable=(flags&MONUMENT_SCAN_REQUIRE_VIABLE)!=0;
	const bool storePositions=out!=nullptr&&nout>0;
	const int totalRows=regZ1-regZ0+1;
	unsigned threadCount=std::thread::hardware_concurrency();
	if(threadCount==0)
		threadCount=1;
	if((int)threadCount>totalRows)
		threadCount=(unsigned)totalRows;

	std::vector<cubiomes::monument_detail::WorkerParams> params(threadCount);
	std::vector<cubiomes::monument_detail::WorkerResult> results(threadCount);
	std::vector<std::thread> workers;
	workers.reserve(threadCount>0?threadCount-1:0);

	for(unsigned t=0;t<threadCount;t++){
		const int z0=regZ0+(int)((std::int64_t)totalRows*t/threadCount);
		const int z1=regZ0+(int)((std::int64_t)totalRows*(t+1)/threadCount)-1;
		params[t]={seed,conf,mc,regX0,regX1,z0,z1,requireViable,storePositions};
	}

	for(unsigned t=1;t<threadCount;t++){
		workers.emplace_back([&results,&params,t](){
			results[t]=cubiomes::monument_detail::scanSlice(params[t]);
		});
	}
	results[0]=cubiomes::monument_detail::scanSlice(params[0]);
	for(auto&worker:workers)
		worker.join();

	int totalFound=0;
	int written=0;
	for(unsigned t=0;t<threadCount;t++){
		totalFound+=results[t].monumentsFound;
		if(!stats&&(!storePositions||written>=nout))
			continue;
		if(stats){
			stats->regionsScanned+=results[t].regionsScanned;
			stats->candidatesFound+=results[t].candidatesFound;
			stats->monumentsFound+=results[t].monumentsFound;
		}
		if(!storePositions||written>=nout)
			continue;
		for(const Pos&pos:results[t].positions){
			if(written>=nout)
				break;
			out[written++]=pos;
		}
	}

	if(stats)
		stats->threadsUsed=(int)threadCount;

	return totalFound;
}
