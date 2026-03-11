#include "finders.h"
#include "util.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

namespace{

using Clock=std::chrono::steady_clock;

struct BenchResult{
	int sideCells;
	int found;
	StructureSearchStats stats;
	std::uint64_t bestMetric;
	double milliseconds;
};

auto structure_name(int structureType) -> const char*{
	switch(structureType){
	case Feature: return "feature";
	case Desert_Pyramid: return "desert_pyramid";
	case Jungle_Pyramid: return "jungle_temple";
	case Swamp_Hut: return "swamp_hut";
	case Igloo: return "igloo";
	case Village: return "village";
	case Ocean_Ruin: return "ocean_ruin";
	case Shipwreck: return "shipwreck";
	case Monument: return "monument";
	case Mansion: return "mansion";
	case Outpost: return "outpost";
	case Ruined_Portal: return "ruined_portal";
	case Ruined_Portal_N: return "ruined_portal_nether";
	case Ancient_City: return "ancient_city";
	case Treasure: return "treasure";
	case Mineshaft: return "mineshaft";
	case Desert_Well: return "desert_well";
	case Geode: return "geode";
	case Fortress: return "fortress";
	case Bastion: return "bastion";
	case End_City: return "end_city";
	case End_Gateway: return "end_gateway";
	case End_Island: return "end_island";
	case Trail_Ruins: return "trail_ruins";
	case Trial_Chambers: return "trial_chambers";
	default: return "unknown";
	}
}

auto parse_structure(const char*text) -> int{
	if(text==nullptr||*text=='\0')
		return Monument;

	char*end=nullptr;
	const long parsed=std::strtol(text,&end,10);
	if(end&&*end=='\0'&&parsed>=Feature&&parsed<FEATURE_NUM)
		return (int)parsed;

	std::string s=text;
	std::transform(s.begin(),s.end(),s.begin(),[](unsigned char ch){
		return (char)std::tolower(ch);
	});
	if(s=="feature") return Feature;
	if(s=="desert_pyramid") return Desert_Pyramid;
	if(s=="jungle_temple"||s=="jungle_pyramid") return Jungle_Pyramid;
	if(s=="swamp_hut") return Swamp_Hut;
	if(s=="igloo") return Igloo;
	if(s=="village") return Village;
	if(s=="ocean_ruin") return Ocean_Ruin;
	if(s=="shipwreck") return Shipwreck;
	if(s=="monument") return Monument;
	if(s=="mansion") return Mansion;
	if(s=="outpost") return Outpost;
	if(s=="ruined_portal") return Ruined_Portal;
	if(s=="ruined_portal_nether"||s=="ruined_portal_n") return Ruined_Portal_N;
	if(s=="ancient_city") return Ancient_City;
	if(s=="treasure") return Treasure;
	if(s=="mineshaft") return Mineshaft;
	if(s=="desert_well") return Desert_Well;
	if(s=="geode") return Geode;
	if(s=="fortress") return Fortress;
	if(s=="bastion") return Bastion;
	if(s=="end_city") return End_City;
	if(s=="end_gateway") return End_Gateway;
	if(s=="end_island") return End_Island;
	if(s=="trail_ruins") return Trail_Ruins;
	if(s=="trial_chambers") return Trial_Chambers;
	return -1;
}

auto run_pair_scan(std::uint64_t seed,int mc,int structureType,int topK,
				   int sideCells) -> BenchResult{
	const int half=sideCells/2;
	const int gridX0=-half;
	const int gridZ0=-half;
	const int gridX1=gridX0+sideCells-1;
	const int gridZ1=gridZ0+sideCells-1;

	std::vector<StructurePair> out(topK>0?topK:1);
	StructureSearchStats stats{};
	const auto t0=Clock::now();
	const int found=findNearestStructurePairsParallel(
		seed,mc,structureType,gridX0,gridZ0,gridX1,gridZ1,0,0,out.data(),topK,0,
		STRUCTURE_SEARCH_REQUIRE_VIABLE,&stats);
	const auto t1=Clock::now();
	const std::chrono::duration<double,std::milli> elapsed=t1-t0;
	const std::uint64_t bestMetric=
		found>0?out[0].distance2:std::numeric_limits<std::uint64_t>::max();
	return {sideCells,found,stats,bestMetric,elapsed.count()};
}

auto run_quad_scan(std::uint64_t seed,int mc,int structureType,int topK,
				   int sideCells) -> BenchResult{
	const int half=sideCells/2;
	const int gridX0=-half;
	const int gridZ0=-half;
	const int gridX1=gridX0+sideCells-1;
	const int gridZ1=gridZ0+sideCells-1;

	std::vector<StructureQuad> out(topK>0?topK:1);
	StructureSearchStats stats{};
	const auto t0=Clock::now();
	const int found=findNearestStructureQuadsParallel(
		seed,mc,structureType,gridX0,gridZ0,gridX1,gridZ1,out.data(),topK,
		STRUCTURE_SEARCH_REQUIRE_VIABLE,&stats);
	const auto t1=Clock::now();
	const std::chrono::duration<double,std::milli> elapsed=t1-t0;
	const std::uint64_t bestMetric=
		found>0?out[0].distance1:std::numeric_limits<std::uint64_t>::max();
	return {sideCells,found,stats,bestMetric,elapsed.count()};
}

template<typename RunFn>
auto run_budget_scan(RunFn&&run,int sideCells) -> BenchResult{
	BenchResult a=run(sideCells);
	BenchResult b=run(sideCells);
	return a.milliseconds>=b.milliseconds?a:b;
}

template<typename RunFn>
auto find_budget_limit(RunFn&&run,int low,int highMax) -> BenchResult{
	int lowSide=low;
	int highSide=low;
	BenchResult highResult=run_budget_scan(run,highSide);
	while(highResult.milliseconds<1000.0&&highSide<highMax){
		lowSide=highSide;
		highSide=std::min(highSide*2,highMax);
		highResult=run_budget_scan(run,highSide);
		if(highSide==highMax)
			break;
	}

	int best=lowSide;
	BenchResult bestResult=run_budget_scan(run,best);
	int left=lowSide;
	int right=highSide;
	while(left<=right){
		const int mid=left+(right-left)/2;
		const BenchResult result=run_budget_scan(run,mid);
		if(result.milliseconds<=1000.0){
			best=mid;
			bestResult=result;
			left=mid+1;
		}else{
			right=mid-1;
		}
	}
	return bestResult;
}

void print_pair_result(const BenchResult&result,const StructureConfig&conf,int mc,
					   std::uint64_t seed,int structureType,int topK){
	const int chunkSide=result.sideCells*std::max(1,(int)conf.regionSize);
	const int blockSide=chunkSide*16;
	std::printf(
		"PAIR_BENCH structure=%s mc=%s seed=%" PRIu64 " topk=%d cells=%d x %d "
		"chunks=%d x %d blocks=%d x %d threads=%d scanned=%d found=%d "
		"best_d2=%" PRIu64 " ms=%.3f\n",
		structure_name(structureType),mc2str(mc),seed,topK,result.sideCells,
		result.sideCells,chunkSide,chunkSide,blockSide,blockSide,
		result.stats.threadsUsed,result.stats.cellsScanned,result.found,
		result.bestMetric,result.milliseconds);
}

void print_quad_result(const BenchResult&result,const StructureConfig&conf,int mc,
					   std::uint64_t seed,int structureType,int topK){
	const int chunkSide=result.sideCells*std::max(1,(int)conf.regionSize);
	const int blockSide=chunkSide*16;
	std::printf(
		"QUAD_BENCH structure=%s mc=%s seed=%" PRIu64 " topk=%d cells=%d x %d "
		"chunks=%d x %d blocks=%d x %d threads=%d scanned=%d found=%d "
		"best_d1=%" PRIu64 " ms=%.3f\n",
		structure_name(structureType),mc2str(mc),seed,topK,result.sideCells,
		result.sideCells,chunkSide,chunkSide,blockSide,blockSide,
		result.stats.threadsUsed,result.stats.cellsScanned,result.found,
		result.bestMetric,result.milliseconds);
}

} // namespace

int main(int argc,char**argv){
	int structureType=Monument;
	std::uint64_t seed=UINT64_C(0x123456789abcdef);
	int mc=MC_1_21_3;
	int topK=16;

	if(argc>=2){
		structureType=parse_structure(argv[1]);
		if(structureType<Feature||structureType>=FEATURE_NUM){
			std::fprintf(stderr,"unknown structure: %s\n",argv[1]);
			return 1;
		}
	}
	if(argc>=3)
		seed=static_cast<std::uint64_t>(std::strtoull(argv[2],nullptr,0));
	if(argc>=4){
		const int parsed=str2mc(argv[3]);
		if(parsed!=MC_UNDEF)
			mc=parsed;
	}
	if(argc>=5){
		topK=std::max(1,std::atoi(argv[4]));
	}

	StructureConfig conf{};
	if(!getStructureConfig(structureType,mc,&conf)){
		std::fprintf(stderr,"structure %s is unavailable in %s\n",
					 structure_name(structureType),mc2str(mc));
		return 1;
	}

	const int low=conf.regionSize>1?8:64;
	const int highMax=conf.regionSize>1?4096:8192;
	auto pairRun=[&](int sideCells){
		return run_pair_scan(seed,mc,structureType,topK,sideCells);
	};
	auto quadRun=[&](int sideCells){
		return run_quad_scan(seed,mc,structureType,topK,sideCells);
	};

	(void)pairRun(low);
	(void)quadRun(std::max(4,low/2));

	const BenchResult pairResult=find_budget_limit(pairRun,low,highMax);
	const BenchResult quadResult=find_budget_limit(quadRun,std::max(4,low/2),
												  highMax);

	std::puts("=== cubiomes structure group bench ===");
	print_pair_result(pairResult,conf,mc,seed,structureType,topK);
	print_quad_result(quadResult,conf,mc,seed,structureType,topK);
	return 0;
}
