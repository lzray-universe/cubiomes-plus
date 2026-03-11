#include "Common.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace query{

namespace{

[[noreturn]] void bad(std::string_view what,std::string_view got){
	throw std::runtime_error(std::string("invalid ")+std::string(what)+": "+
							 std::string(got));
}

template<typename T>
auto parseInt(std::string_view s,std::string_view what) -> T{
	std::string tmp(s);
	char*end=nullptr;
	const long long val=std::strtoll(tmp.c_str(),&end,0);
	if(end==nullptr||*end!='\0')
		bad(what,s);
	return (T)val;
}

auto norm(std::string_view s) -> std::string{
	std::string out;
	out.reserve(s.size());
	for(char ch : s){
		if(ch=='-'||ch==' '||ch=='.')
			out.push_back('_');
		else
			out.push_back((char)std::tolower((unsigned char)ch));
	}
	return out;
}

template<typename Arr>
auto parseMask(std::string_view s,const Arr&names,std::string_view what)
	-> std::uint32_t{
	if(s.empty())
		return 0;
	std::uint32_t flags=0;
	for(const std::string&part : split(s,',')){
		const std::string cur=norm(part);
		bool ok=false;
		for(const auto&[name,bit] : names){
			if(cur==name){
				flags|=bit;
				ok=true;
				break;
			}
		}
		if(!ok)
			flags|=parseInt<std::uint32_t>(part,what);
	}
	return flags;
}

} 

auto lower(std::string_view s) -> std::string{
	std::string out;
	out.reserve(s.size());
	for(char ch : s)
		out.push_back((char)std::tolower((unsigned char)ch));
	return out;
}

auto split(std::string_view s,char sep) -> std::vector<std::string>{
	std::vector<std::string> out;
	std::string cur;
	for(char ch : s){
		if(ch==sep){
			out.push_back(cur);
			cur.clear();
		}else{
			cur.push_back(ch);
		}
	}
	out.push_back(cur);
	return out;
}

auto parseI32(std::string_view s,std::string_view what) -> int{
	return parseInt<int>(s,what);
}

auto parseU64(std::string_view s,std::string_view what) -> u64{
	std::string tmp(s);
	char*end=nullptr;
	const unsigned long long val=std::strtoull(tmp.c_str(),&end,0);
	if(end==nullptr||*end!='\0')
		bad(what,s);
	return (u64)val;
}

auto parseF64(std::string_view s,std::string_view what) -> double{
	std::string tmp(s);
	char*end=nullptr;
	const double val=std::strtod(tmp.c_str(),&end);
	if(end==nullptr||*end!='\0')
		bad(what,s);
	return val;
}

auto parseMc(std::string_view s) -> int{
	const int mc=str2mc(std::string(s).c_str());
	if(mc<=MC_UNDEF)
		bad("mc version",s);
	return mc;
}

auto parseBiome(std::string_view s,int mc) -> int{
	try{
		const int id=parseInt<int>(s,"biome");
		if(id>=0&&id<256&&biomeExists(mc,id))
			return id;
	}catch(const std::runtime_error&){
	}

	const std::string want=norm(s);
	for(int i=0;i<256;i++){
		const char*name=biome2str(mc,i);
		if(name&&norm(name)==want)
			return i;
	}
	for(int i=0;i<256;i++){
		const char*name=biome2str(MC_NEWEST,i);
		if(name&&norm(name)==want&&biomeExists(mc,i))
			return i;
	}
	bad("biome",s);
}

auto parseStruct(std::string_view s) -> int{
	try{
		const int id=parseInt<int>(s,"structure");
		if(id>=Feature&&id<FEATURE_NUM)
			return id;
	}catch(const std::runtime_error&){
	}

	const std::string want=norm(s);
	for(int i=Feature;i<FEATURE_NUM;i++){
		const char*name=struct2str(i);
		if(name&&norm(name)==want)
			return i;
	}
	bad("structure",s);
}

auto parseDim(std::string_view s) -> int{
	const std::string want=norm(s);
	if(want=="overworld"||want=="0")
		return DIM_OVERWORLD;
	if(want=="nether"||want=="-1")
		return DIM_NETHER;
	if(want=="end"||want=="1")
		return DIM_END;
	bad("dimension",s);
}

auto parsePos(std::string_view s) -> Pos{
	const auto parts=split(s,',');
	if(parts.size()!=2)
		bad("point",s);
	return {parseI32(parts[0],"x"),parseI32(parts[1],"z")};
}

auto parseI32List(std::string_view s) -> std::vector<int>{
	if(s.empty())
		return {};
	std::vector<int> out;
	for(const std::string&part : split(s,','))
		out.push_back(parseI32(part));
	return out;
}

auto parseBiomeList(std::string_view s,int mc) -> std::vector<int>{
	if(s.empty())
		return {};
	std::vector<int> out;
	for(const std::string&part : split(s,','))
		out.push_back(parseBiome(part,mc));
	return out;
}

auto parseGenFlags(std::string_view s) -> std::uint32_t{
	static constexpr std::array names={
		std::pair{"large_biomes",LARGE_BIOMES},
		std::pair{"large",LARGE_BIOMES},
		std::pair{"no_beta_ocean",NO_BETA_OCEAN},
		std::pair{"beta_no_ocean",NO_BETA_OCEAN},
		std::pair{"forced_ocean",FORCE_OCEAN_VARIANTS},
		std::pair{"force_ocean_variants",FORCE_OCEAN_VARIANTS},
	};
	return parseMask(s,names,"generator flags");
}

auto parseSearchFlags(std::string_view s) -> std::uint32_t{
	static constexpr std::array names={
		std::pair{"viable",STRUCTURE_SEARCH_REQUIRE_VIABLE},
	};
	return parseMask(s,names,"search flags");
}

auto parseFilterFlags(std::string_view s) -> std::uint32_t{
	static constexpr std::array names={
		std::pair{"approx",BF_APPROX},
		std::pair{"forced_ocean",BF_FORCED_OCEAN},
	};
	return parseMask(s,names,"filter flags");
}

auto parseParam(std::string_view s) -> int{
	const std::string want=norm(s);
	if(want=="temperature"||want=="temp")
		return NP_TEMPERATURE;
	if(want=="humidity"||want=="humid")
		return NP_HUMIDITY;
	if(want=="continentalness"||want=="cont")
		return NP_CONTINENTALNESS;
	if(want=="erosion")
		return NP_EROSION;
	if(want=="shift"||want=="depth")
		return NP_SHIFT;
	if(want=="weirdness"||want=="weird")
		return NP_WEIRDNESS;
	bad("climate parameter",s);
}

auto parseLimits(std::string_view s) -> std::array<std::array<int,2>,6>{
	std::array<std::array<int,2>,6> out{};
	const auto parts=split(s,',');
	if(parts.size()!=6)
		bad("limits",s);
	for(std::size_t i=0;i<6;i++){
		const auto lr=split(parts[i],':');
		if(lr.size()!=2)
			bad("limits",s);
		out[i][0]=parseI32(lr[0],"limit lo");
		out[i][1]=parseI32(lr[1],"limit hi");
	}
	return out;
}

auto parseTemps(std::string_view s) -> std::array<int,9>{
	std::array<int,9> out{};
	const auto parts=split(s,',');
	if(parts.size()!=9)
		bad("temp counts",s);
	for(std::size_t i=0;i<out.size();i++)
		out[i]=parseI32(parts[i],"temp count");
	return out;
}

auto biomeName(int mc,int id) -> std::string{
	const char*name=biome2str(mc,id);
	if(name)
		return name;
	return "unknown";
}

auto structName(int st) -> std::string{
	const char*name=struct2str(st);
	if(name)
		return name;
	return "unknown";
}

auto dimName(int dim) -> std::string_view{
	switch(dim){
	case DIM_OVERWORLD: return "overworld";
	case DIM_NETHER: return "nether";
	case DIM_END: return "end";
	default: return "unknown";
	}
}

void initGen(Generator*g,int mc,std::uint32_t genFlags,int dim,u64 seed){
	setupGenerator(g,mc,genFlags);
	applySeed(g,dim,seed);
}

void initEnd(Generator*g,SurfaceNoise*sn,int mc,u64 seed){
	setupGenerator(g,mc,0);
	applySeed(g,DIM_END,seed);
	initSurfaceNoise(sn,DIM_END,seed);
}

void printPos(const Pos&pos){
	std::cout<<"x="<<pos.x<<" z="<<pos.z;
}

void printPos3(const Pos3&pos){
	std::cout<<"x="<<pos.x<<" y="<<pos.y<<" z="<<pos.z;
}

void printStats(const StructureSearchStats*stats){
	if(stats==nullptr)
		return;
	std::cout<<"threads="<<stats->threadsUsed<<" scanned="<<stats->cellsScanned
			 <<" candidates="<<stats->candidatesFound
			 <<" found="<<stats->structuresFound
			 <<" groups="<<stats->groupsFound<<"\n";
}

void printStats(const MonumentSearchStats*stats){
	if(stats==nullptr)
		return;
	std::cout<<"threads="<<stats->threadsUsed<<" scanned="<<stats->regionsScanned
			 <<" candidates="<<stats->candidatesFound
			 <<" found="<<stats->monumentsFound<<"\n";
}

void printStats(const BiomeRouteStats*stats){
	if(stats==nullptr)
		return;
	std::cout<<"spawn="<<stats->spawn.x<<","<<stats->spawn.z
			 <<" chunk_radius="<<stats->chunkRadius
			 <<" chunks="<<stats->chunksScanned
			 <<" solid="<<stats->solidChunks
			 <<" wanted="<<stats->biomesWanted
			 <<" found="<<stats->biomesFound
			 <<" missed="<<stats->biomesMissed
			 <<" exact="<<stats->routeExact
			 <<" dist="<<stats->totalDist<<"\n";
}

auto parseBool01(int v) -> std::string_view{
	return v?"yes":"no";
}

} 
