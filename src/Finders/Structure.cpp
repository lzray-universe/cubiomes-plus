#include "finders/Structure.hpp"

#include<array>

namespace finders{

namespace{

constexpr auto kMul=0x5deece66dULL;
constexpr auto kAdd=0xbULL;
constexpr auto kMask=(1ULL<<48)-1;

void seed_java(u64&sd,u64 v){ sd=(v^kMul)&kMask; }

auto next_java(u64&sd,int bits) -> int{
	sd=(sd*kMul+kAdd)&kMask;
	return static_cast<int>(static_cast<std::int64_t>(sd)>>(48-bits));
}

auto next_int(u64&sd,int n) -> int{
	const auto m=n-1;
	if((m&n)==0){
		const auto x=static_cast<u64>(n)*static_cast<u64>(next_java(sd,31));
		return static_cast<int>(static_cast<std::int64_t>(x)>>31);
	}

	int bits=0;
	int val=0;
	do{
		bits=next_java(sd,31);
		val=bits%n;
	}while(static_cast<std::int32_t>(static_cast<std::uint32_t>(bits-val+m))<0);
	return val;
}

} 

auto move_seed(u64 sd,int rx,int rz) noexcept -> u64{
	return (sd-rx*341873128712LL-rz*132897987541LL)&mask48;
}

auto cfg(Structure st,int mc) -> std::optional<Cfg>{
	Cfg cf{};
	if(!getStructureConfig(raw(st),mc,&cf))
		return std::nullopt;
	return cf;
}

auto pos(Structure st,int mc,u64 sd,int rx,int rz) -> std::optional<Pt>{
	Pt pt{};
	if(!getStructurePos(raw(st),mc,sd,rx,rz,&pt))
		return std::nullopt;
	return pt;
}

auto slime(u64 sd,int cx,int cz) noexcept -> bool{
	auto rnd=sd;
	rnd+=static_cast<int>(cx*0x5ac0db);
	rnd+=static_cast<int>(cx*cx*0x4c1906);
	rnd+=static_cast<int>(cz*0x5f24f);
	rnd+=static_cast<int>(cz*cz)*0x4307a7ULL;
	rnd^=0x3ad8025fULL;
	seed_java(rnd,rnd);
	return next_int(rnd,10)==0;
}

auto isles(int mc,u64 sd,int cx,int cz) -> std::vector<Isle>{
	std::array<Isle,2> tmp{};
	const auto n=getEndIslands(tmp.data(),mc,sd,cx,cz);
	return {tmp.begin(),tmp.begin()+n};
}

auto isle_height(std::span<float> ys,const EndNoise&en,u64 sd,int x,int z,int w,
				 int h,int sc) -> int{
	return mapEndIslandHeight(ys.data(),&en,sd,x,z,w,h,sc);
}

auto end_empty(const EndNoise&en,const SurfaceNoise&sn,u64 sd,int cx,int cz)
	-> bool{
	return isEndChunkEmpty(&en,&sn,sd,cx,cz)!=0;
}

auto fixed_gateways(int mc,u64 sd) -> std::array<Pt,20>{
	std::array<Pt,20> out{};
	getFixedEndGateways(mc,sd,out.data());
	return out;
}

auto linked_gateway_chunk(const EndNoise&en,const SurfaceNoise&sn,u64 sd,Pt src,
						  Pt*dst) -> Pt{
	return getLinkedGatewayChunk(&en,&sn,sd,src,dst);
}

auto linked_gateway_pos(const EndNoise&en,const SurfaceNoise&sn,u64 sd,Pt src)
	-> Pt{
	return getLinkedGatewayPos(&en,&sn,sd,src);
}

auto monuments_parallel(u64 sd,int rx0,int rz0,int rx1,int rz1,std::span<Pt> out,
						int mc,std::uint32_t fl,MonumentStats*stats) -> int{
	return findMonumentsParallel(sd,mc,rx0,rz0,rx1,rz1,out.data(),
								 static_cast<int>(out.size()),fl,stats);
}

auto structures_parallel(Structure st,u64 sd,int gx0,int gz0,int gx1,int gz1,
						 std::span<Pt> out,int mc,std::uint32_t fl,
						 SearchStats*stats) -> int{
	return findStructuresParallel(sd,mc,raw(st),gx0,gz0,gx1,gz1,out.data(),
								  static_cast<int>(out.size()),fl,stats);
}

auto nearest_structures_parallel(Structure st,u64 sd,Pt org,int gx0,int gz0,
								 int gx1,int gz1,std::span<SearchEntry> out,
								 int mc,std::uint32_t fl,SearchStats*stats)
	-> int{
	return findNearestStructuresParallel(sd,mc,raw(st),gx0,gz0,gx1,gz1,org.x,
										 org.z,out.data(),
										 static_cast<int>(out.size()),fl,stats);
}

auto nearest_structure_pairs_parallel(Structure st,u64 sd,Pt org,int gx0,int gz0,
									  int gx1,int gz1,std::span<Pair> out,
									  int max_pair_dist,int mc,std::uint32_t fl,
									  SearchStats*stats) -> int{
	return findNearestStructurePairsParallel(
		sd,mc,raw(st),gx0,gz0,gx1,gz1,org.x,org.z,out.data(),
		static_cast<int>(out.size()),max_pair_dist,fl,stats);
}

auto nearest_structure_quads_parallel(Structure st,u64 sd,int gx0,int gz0,
									  int gx1,int gz1,std::span<Quad> out,int mc,
									  std::uint32_t fl,SearchStats*stats) -> int{
	return findNearestStructureQuadsParallel(sd,mc,raw(st),gx0,gz0,gx1,gz1,
											 out.data(),
											 static_cast<int>(out.size()),fl,
											 stats);
}

} 
