#include "finders.h"
#include "util.h"

#include <chrono>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace{

using Clock=std::chrono::steady_clock;

struct BenchResult{
	int sideRegions;
	int found;
	MonumentSearchStats stats;
	double milliseconds;
};

auto run_scan(std::uint64_t seed,int mc,int sideRegions) -> BenchResult{
	const int half=sideRegions/2;
	const int regX0=-half;
	const int regZ0=-half;
	const int regX1=regX0+sideRegions-1;
	const int regZ1=regZ0+sideRegions-1;

	MonumentSearchStats stats{};
	const auto t0=Clock::now();
	const int found=findMonumentsParallel(
		seed,mc,regX0,regZ0,regX1,regZ1,nullptr,0,MONUMENT_SCAN_REQUIRE_VIABLE,
		&stats);
	const auto t1=Clock::now();
	const std::chrono::duration<double,std::milli> elapsed=t1-t0;
	return {sideRegions,found,stats,elapsed.count()};
}

auto run_budget_scan(std::uint64_t seed,int mc,int sideRegions) -> BenchResult{
	BenchResult a=run_scan(seed,mc,sideRegions);
	BenchResult b=run_scan(seed,mc,sideRegions);
	return a.milliseconds>=b.milliseconds?a:b;
}

void print_result(const BenchResult&result,int mc,std::uint64_t seed){
	const int chunkSide=result.sideRegions*32;
	const int blockSide=chunkSide*16;
	std::printf(
		"MONUMENT_BENCH mc=%s seed=%" PRIu64 " regions=%d x %d chunks=%d x %d "
		"blocks=%d x %d threads=%d scanned=%d found=%d ms=%.3f\n",
		mc2str(mc),seed,result.sideRegions,result.sideRegions,chunkSide,chunkSide,
		blockSide,blockSide,result.stats.threadsUsed,result.stats.regionsScanned,
		result.found,result.milliseconds);
}

} // namespace

int main(int argc,char**argv){
	std::uint64_t seed=UINT64_C(0x123456789abcdef);
	int mc=MC_1_21_3;

	if(argc>=2)
		seed=static_cast<std::uint64_t>(std::strtoull(argv[1],nullptr,0));
	if(argc>=3){
		const int parsed=str2mc(argv[2]);
		if(parsed!=MC_UNDEF)
			mc=parsed;
	}

	(void)run_scan(seed,mc,8);

	int low=8;
	int high=8;
	BenchResult highResult=run_budget_scan(seed,mc,high);
	while(highResult.milliseconds<1000.0&&high<4096){
		low=high;
		high*=2;
		highResult=run_budget_scan(seed,mc,high);
	}

	int best=low;
	BenchResult bestResult=run_budget_scan(seed,mc,best);
	int left=low;
	int right=high;
	while(left<=right){
		const int mid=left+(right-left)/2;
		const BenchResult result=run_budget_scan(seed,mc,mid);
		if(result.milliseconds<=1000.0){
			best=mid;
			bestResult=result;
			left=mid+1;
		}else{
			right=mid-1;
		}
	}

	std::puts("=== cubiomes monument bench ===");
	print_result(bestResult,mc,seed);
	return 0;
}
