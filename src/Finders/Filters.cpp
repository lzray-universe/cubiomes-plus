#include "finders/Filters.hpp"

namespace finders{

auto monte_carlo(Generator&g,Range r,u64&rng,double cov,double conf,EvalFn fn,
				 void*ctx) -> int{
	return monteCarloBiomes(&g,r,&rng,cov,conf,fn,ctx);
}

void make_filter(Filter&bf,int mc,std::uint32_t fl,const int*req,int req_n,
				 const int*ban,int ban_n,const int*any,int any_n){
	setupBiomeFilter(&bf,mc,fl,req,req_n,ban,ban_n,any,any_n);
}

auto check_biomes(Generator&g,int*buf,Range r,int dim,u64 sd,const Filter&bf,
				  volatile char*stop) -> int{
	return ::checkForBiomes(&g,buf,r,dim,sd,&bf,stop);
}

auto check_biomes_at_layer(LayerStack&ls,Layer&entry,int*buf,u64 sd,int x,int z,
						   unsigned w,unsigned h,const Filter&bf) -> int{
	return checkForBiomesAtLayer(&ls,&entry,buf,sd,x,z,w,h,&bf);
}

auto check_temps(LayerStack&ls,u64 sd,int x,int z,int w,int h,const int tc[9])
	-> int{
	return checkForTemps(&ls,sd,x,z,w,h,tc);
}

auto biome_centers(Pt*out,int*szs,int n,Generator&g,Range r,int id,int min_sz,
				   int tol,volatile char*stop) -> int{
	return getBiomeCenters(out,szs,n,&g,r,id,min_sz,tol,stop);
}

auto biome_may_gen(int layer_id,int mc,std::uint32_t fl,int id) -> int{
	return canBiomeGenerate(layer_id,mc,fl,id);
}

void biome_potential(u64*lo,u64*hi,int layer_id,int mc,std::uint32_t fl,int id){
	genPotential(lo,hi,layer_id,mc,fl,id);
}

void biome_set(u64*lo,u64*hi,int layer_id,int mc,std::uint32_t fl){
	getAvailableBiomes(lo,hi,layer_id,mc,fl);
}

auto para_minmax(const DoublePerlinNoise&pn,double*lo,double*hi,int x,int z,
				 int w,int h,void*ctx,int (*fn)(void*,int,int,double)) -> int{
	return getParaRange(&pn,lo,hi,x,z,w,h,ctx,fn);
}

auto biome_para_extremes(int mc) -> const int*{
	return getBiomeParaExtremes(mc);
}

auto biome_para_limits(int mc,int id) -> const int*{
	return getBiomeParaLimits(mc,id);
}

void possible_biomes(char ids[256],int mc,int lim[6][2]){
	getPossibleBiomesForLimits(ids,mc,lim);
}

auto largest_rect(int id,const int*ids,int sx,int sz,Pt*p0,Pt*p1) -> int{
	return getLargestRec(id,ids,sx,sz,p0,p1);
}

} 
