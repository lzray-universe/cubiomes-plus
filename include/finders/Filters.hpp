#pragma once

#include "finders/Types.hpp"

namespace finders{

using EvalFn=int (*)(Generator*,int,int,int,int,void*);

auto monte_carlo(Generator&g,Range r,u64&rng,double cov,double conf,EvalFn fn,
				 void*ctx) -> int;
void make_filter(Filter&bf,int mc,std::uint32_t fl,const int*req,int req_n,
				 const int*ban,int ban_n,const int*any,int any_n);
auto check_biomes(Generator&g,int*buf,Range r,int dim,u64 sd,const Filter&bf,
				  volatile char*stop=nullptr) -> int;
auto check_biomes_at_layer(LayerStack&ls,Layer&entry,int*buf,u64 sd,int x,int z,
						   unsigned w,unsigned h,const Filter&bf) -> int;
auto check_temps(LayerStack&ls,u64 sd,int x,int z,int w,int h,const int tc[9])
	-> int;
auto biome_centers(Pt*out,int*szs,int n,Generator&g,Range r,int id,int min_sz,
				   int tol,volatile char*stop=nullptr) -> int;
auto biome_may_gen(int layer_id,int mc,std::uint32_t fl,int id) -> int;
void biome_potential(u64*lo,u64*hi,int layer_id,int mc,std::uint32_t fl,int id);
void biome_set(u64*lo,u64*hi,int layer_id,int mc,std::uint32_t fl);
auto para_minmax(const DoublePerlinNoise&pn,double*lo,double*hi,int x,int z,
				 int w,int h,void*ctx,int (*fn)(void*,int,int,double)) -> int;
[[nodiscard]] auto biome_para_extremes(int mc) -> const int*;
[[nodiscard]] auto biome_para_limits(int mc,int id) -> const int*;
void possible_biomes(char ids[256],int mc,int lim[6][2]);
auto largest_rect(int id,const int*ids,int sx,int sz,Pt*p0,Pt*p1) -> int;

} 
