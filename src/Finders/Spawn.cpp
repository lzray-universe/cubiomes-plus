#include "finders/Spawn.hpp"

namespace finders{

auto locate(const Generator&g,int x,int y,int z,int rad,u64 bi,u64 bm,u64*rng,
			int*hits) -> Pt{
	u64 s=0;
	auto*rp=rng?rng:&s;
	return locateBiome(&g,x,y,z,rad,bi,bm,rp,hits);
}

auto first_stronghold(Sh*sh,int mc,u64 s48) -> Pt{
	return initFirstStronghold(sh,mc,s48);
}

auto next_stronghold(Sh&sh,const Generator*g) -> int{
	return ::nextStronghold(&sh,g);
}

auto est_spawn(const Generator&g,u64*rng) -> Pt{ return estimateSpawn(&g,rng); }

auto spawn(const Generator&g) -> Pt{ return getSpawn(&g); }

} 
