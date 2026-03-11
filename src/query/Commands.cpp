#include "App.hpp"
#include "Common.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <vector>

namespace query{

namespace{

template<typename Fn>
auto runCmd(Args args,ArgParser p,Fn&&fn) -> int{
	try{
		const ParseResult res=p.parse(args);
		if(!res.ok){
			std::cerr<<res.err<<"\n\n"<<p.helpText();
			return 2;
		}
		if(res.help){
			std::cout<<p.helpText();
			return 0;
		}
		return fn();
	}catch(const std::exception&e){
		std::cerr<<e.what()<<"\n";
		return 2;
	}
}

auto needCfg(int st,int mc) -> finders::Cfg{
	const auto conf=finders::cfg((finders::Structure)st,mc);
	if(!conf)
		throw std::runtime_error("structure config unavailable for that version");
	return *conf;
}

void printPtLine(const Pos&pt){
	printPos(pt);
	std::cout<<"\n";
}

void printSearchEntry(const StructureSearchEntry&it){
	std::cout<<"pos="<<it.pos.x<<","<<it.pos.z<<" grid="<<it.grid.x<<","<<it.grid.z
			 <<" d2="<<it.distance2<<"\n";
}

void printPairEntry(const StructurePair&it){
	std::cout<<"first="<<it.first.x<<","<<it.first.z
			 <<" second="<<it.second.x<<","<<it.second.z
			 <<" grid1="<<it.firstGrid.x<<","<<it.firstGrid.z
			 <<" grid2="<<it.secondGrid.x<<","<<it.secondGrid.z
			 <<" d2="<<it.distance2<<"\n";
}

void printQuadEntry(const StructureQuad&it){
	std::cout<<"a="<<it.first.x<<","<<it.first.z
			 <<" b="<<it.second.x<<","<<it.second.z
			 <<" c="<<it.third.x<<","<<it.third.z
			 <<" d="<<it.fourth.x<<","<<it.fourth.z
			 <<" d1="<<it.distance1
			 <<" span="<<it.spanX<<","<<it.spanZ<<"\n";
}

void printPiece(const Piece&pc){
	std::cout<<"name="<<(pc.name?pc.name:"")
			 <<" pos="<<pc.pos.x<<","<<pc.pos.y<<","<<pc.pos.z
			 <<" bb0="<<pc.bb0.x<<","<<pc.bb0.y<<","<<pc.bb0.z
			 <<" bb1="<<pc.bb1.x<<","<<pc.bb1.y<<","<<pc.bb1.z
			 <<" rot="<<(int)pc.rot
			 <<" depth="<<(int)pc.depth
			 <<" type="<<(int)pc.type<<"\n";
}

void addInfo(App&app){
	app.add(
		"info versions","list supported Minecraft versions",
		[](Args args) -> int{
			bool raw=false;
			ArgParser p("cubiomes_query info versions","List all supported versions.",
						"Outputs every compiled MC version id together with its string "
						"name. Use this to feed other commands.");
			p.flag({"--raw"},"print only '<id> <name>'",[&]{ raw=true; });
			return runCmd(args,std::move(p),[&]{
				for(int mc=MC_B1_7;mc<=MC_NEWEST;mc++){
					if(raw)
						std::cout<<mc<<" "<<mc2str(mc)<<"\n";
					else
						std::cout<<"mc="<<mc<<" name="<<mc2str(mc)<<"\n";
				}
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query info versions","List all supported versions.");
			p.flag({"--raw"},"print only '<id> <name>'",[]{}); 
			return p.helpText();
		});

	app.add(
		"info biomes","list biomes for one version",
		[](Args args) -> int{
			int mc=MC_NEWEST;
			bool idsOnly=false;
			ArgParser p("cubiomes_query info biomes","List biomes available in one version.",
						"Biomes are filtered by biomeExists(mc,id).");
			p.opt({"--mc"},"VER","Minecraft version, e.g. 1.21.3",
				  [&](std::string_view v){ mc=parseMc(v); });
			p.flag({"--ids-only"},"print only biome ids", [&]{ idsOnly=true; });
			return runCmd(args,std::move(p),[&]{
				for(int id=0;id<256;id++){
					if(!biomeExists(mc,id))
						continue;
					if(idsOnly)
						std::cout<<id<<"\n";
					else
						std::cout<<"id="<<id<<" name="<<biomeName(mc,id)
								 <<" dim="<<dimName(getDimension(id))<<"\n";
				}
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query info biomes","List biomes available in one version.");
			p.opt({"--mc"},"VER","Minecraft version, e.g. 1.21.3",[](std::string_view){});
			p.flag({"--ids-only"},"print only biome ids",[]{}); 
			return p.helpText();
		});

	app.add(
		"info structures","list all structure kinds",
		[](Args args) -> int{
			ArgParser p("cubiomes_query info structures","List all structure ids.");
			return runCmd(args,std::move(p),[&]{
				for(int st=Feature;st<FEATURE_NUM;st++)
					std::cout<<"id="<<st<<" name="<<structName(st)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query info structures","List all structure ids.");
			return p.helpText();
		});
}

void addBiome(App&app){
	app.add(
		"biome at","query one biome sample",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST;
			int dim=DIM_OVERWORLD;
			int scale=4;
			int x=0,y=64,z=0;
			std::uint32_t gfl=0;
			ArgParser p("cubiomes_query biome at","Query a biome at one coordinate.",
						"Scale 1 gives full resolution and scale 4 matches biome cells.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--dim"},"DIM","overworld|nether|end",[&](std::string_view v){ dim=parseDim(v); });
			p.opt({"--scale"},"N","sample scale",[&](std::string_view v){ scale=parseI32(v,"scale"); });
			p.opt({"--x"},"N","block x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--y"},"N","block y",[&](std::string_view v){ y=parseI32(v,"y"); });
			p.opt({"--z"},"N","block z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--gen-flags"},"LIST","large_biomes,no_beta_ocean,forced_ocean",
				  [&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				initGen(&g,mc,gfl,dim,seed);
				const int id=getBiomeAt(&g,scale,x,y,z);
				std::cout<<"id="<<id<<" name="<<biomeName(mc,id)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query biome at","Query a biome at one coordinate.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--dim"},"DIM","overworld|nether|end",[](std::string_view){});
			p.opt({"--scale"},"N","sample scale",[](std::string_view){});
			p.opt({"--x"},"N","block x",[](std::string_view){});
			p.opt({"--y"},"N","block y",[](std::string_view){});
			p.opt({"--z"},"N","block z",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","large_biomes,no_beta_ocean,forced_ocean",
				  [](std::string_view){});
			return p.helpText();
		});

	app.add(
		"biome area","generate a biome grid",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST;
			int dim=DIM_OVERWORLD;
			int scale=4;
			int x=0,z=0,sx=8,sz=8,y=0,sy=1;
			std::uint32_t gfl=0;
			ArgParser p("cubiomes_query biome area","Generate a 2D or 3D biome area.",
						"Prints rows as biome ids with names in a compact, scriptable form.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--dim"},"DIM","overworld|nether|end",[&](std::string_view v){ dim=parseDim(v); });
			p.opt({"--scale"},"N","area scale",[&](std::string_view v){ scale=parseI32(v,"scale"); });
			p.opt({"--x"},"N","range x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","range z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--sx"},"N","width",[&](std::string_view v){ sx=parseI32(v,"sx"); });
			p.opt({"--sz"},"N","height",[&](std::string_view v){ sz=parseI32(v,"sz"); });
			p.opt({"--y"},"N","range y",[&](std::string_view v){ y=parseI32(v,"y"); });
			p.opt({"--sy"},"N","depth",[&](std::string_view v){ sy=parseI32(v,"sy"); });
			p.opt({"--gen-flags"},"LIST","large_biomes,no_beta_ocean,forced_ocean",
				  [&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				initGen(&g,mc,gfl,dim,seed);
				const Range r={scale,x,z,sx,sz,y,sy};
				std::vector<int> ids(getMinCacheSize(&g,scale,sx,sy,sz));
				if(genBiomes(&g,ids.data(),r)!=0)
					throw std::runtime_error("genBiomes failed");
				for(int iy=0;iy<sy;iy++){
					if(sy>1)
						std::cout<<"slice_y="<<(y+iy)<<"\n";
					for(int rz=0;rz<sz;rz++){
						for(int rx=0;rx<sx;rx++){
							const int id=ids[iy*sx*sz+rz*sx+rx];
							if(rx)
								std::cout<<' ';
							std::cout<<id;
						}
						std::cout<<"\n";
					}
				}
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query biome area","Generate a 2D or 3D biome area.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--dim"},"DIM","overworld|nether|end",[](std::string_view){});
			p.opt({"--scale"},"N","area scale",[](std::string_view){});
			p.opt({"--x"},"N","range x",[](std::string_view){});
			p.opt({"--z"},"N","range z",[](std::string_view){});
			p.opt({"--sx"},"N","width",[](std::string_view){});
			p.opt({"--sz"},"N","height",[](std::string_view){});
			p.opt({"--y"},"N","range y",[](std::string_view){});
			p.opt({"--sy"},"N","depth",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","large_biomes,no_beta_ocean,forced_ocean",
				  [](std::string_view){});
			return p.helpText();
		});

	app.add(
		"biome centers","find continuous biome centers",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST;
			int id=plains;
			int x=0,z=0,sx=64,sz=64,y=0,sy=1,scale=4,minSz=1,tol=0,limit=16;
			std::uint32_t gfl=0;
			ArgParser p("cubiomes_query biome centers","Find centers of one biome.",
						"Uses getBiomeCenters through the C++ wrapper.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--biome"},"ID|NAME","target biome",[&](std::string_view v){ id=parseBiome(v,mc); });
			p.opt({"--x"},"N","range x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","range z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--sx"},"N","range width",[&](std::string_view v){ sx=parseI32(v,"sx"); });
			p.opt({"--sz"},"N","range height",[&](std::string_view v){ sz=parseI32(v,"sz"); });
			p.opt({"--scale"},"N","range scale",[&](std::string_view v){ scale=parseI32(v,"scale"); });
			p.opt({"--y"},"N","range y",[&](std::string_view v){ y=parseI32(v,"y"); });
			p.opt({"--sy"},"N","range sy",[&](std::string_view v){ sy=parseI32(v,"sy"); });
			p.opt({"--min-size"},"N","minimum region size",[&](std::string_view v){ minSz=parseI32(v,"min-size"); });
			p.opt({"--tol"},"N","merge tolerance",[&](std::string_view v){ tol=parseI32(v,"tol"); });
			p.opt({"--limit"},"N","max centers",[&](std::string_view v){ limit=parseI32(v,"limit"); });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				initGen(&g,mc,gfl,DIM_OVERWORLD,seed);
				std::vector<Pos> pts(limit>0?limit:1);
				std::vector<int> szs(limit>0?limit:1);
				const Range r={scale,x,z,sx,sz,y,sy};
				const int n=finders::biome_centers(pts.data(),szs.data(),limit,g,r,id,minSz,tol);
				for(int i=0;i<n;i++)
					std::cout<<"center="<<pts[i].x<<","<<pts[i].z<<" size="<<szs[i]<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query biome centers","Find centers of one biome.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--biome"},"ID|NAME","target biome",[](std::string_view){});
			p.opt({"--x"},"N","range x",[](std::string_view){});
			p.opt({"--z"},"N","range z",[](std::string_view){});
			p.opt({"--sx"},"N","range width",[](std::string_view){});
			p.opt({"--sz"},"N","range height",[](std::string_view){});
			p.opt({"--scale"},"N","range scale",[](std::string_view){});
			p.opt({"--y"},"N","range y",[](std::string_view){});
			p.opt({"--sy"},"N","range sy",[](std::string_view){});
			p.opt({"--min-size"},"N","minimum region size",[](std::string_view){});
			p.opt({"--tol"},"N","merge tolerance",[](std::string_view){});
			p.opt({"--limit"},"N","max centers",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"biome limits","print climate limits for one biome",
		[](Args args) -> int{
			int mc=MC_NEWEST;
			int id=plains;
			ArgParser p("cubiomes_query biome limits","Print getBiomeParaLimits().");
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--biome"},"ID|NAME","target biome",[&](std::string_view v){ id=parseBiome(v,mc); });
			return runCmd(args,std::move(p),[&]{
				const int*lim=finders::biome_para_limits(mc,id);
				static constexpr std::array<const char*,6> names={
					"temp","humid","cont","erosion","shift","weird"};
				for(int i=0;i<6;i++)
					std::cout<<names[i]<<"="<<lim[i*2]<<":"<<lim[i*2+1]<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query biome limits","Print getBiomeParaLimits().");
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--biome"},"ID|NAME","target biome",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"biome extremes","print climate extremes for one version",
		[](Args args) -> int{
			int mc=MC_NEWEST;
			ArgParser p("cubiomes_query biome extremes","Print getBiomeParaExtremes().");
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			return runCmd(args,std::move(p),[&]{
				const int*lim=finders::biome_para_extremes(mc);
				static constexpr std::array<const char*,6> names={
					"temp","humid","cont","erosion","shift","weird"};
				for(int i=0;i<6;i++)
					std::cout<<names[i]<<"="<<lim[i*2]<<":"<<lim[i*2+1]<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query biome extremes","Print getBiomeParaExtremes().");
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"biome possible","list possible biomes for climate limits",
		[](Args args) -> int{
			int mc=MC_NEWEST;
			std::array<std::array<int,2>,6> lim{};
			bool got=false;
			ArgParser p("cubiomes_query biome possible",
						"List biomes that fit six climate ranges.",
						"Use --limits 'lo:hi,lo:hi,lo:hi,lo:hi,lo:hi,lo:hi' for "
						"temp,humid,cont,erosion,shift,weird.");
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--limits"},"SPEC","six comma-separated lo:hi pairs",
				  [&](std::string_view v){ lim=parseLimits(v); got=true; });
			return runCmd(args,std::move(p),[&]{
				if(!got)
					throw std::runtime_error("missing --limits");
				char ids[256]{};
				int raw[6][2]{};
				for(int i=0;i<6;i++){
					raw[i][0]=lim[i][0];
					raw[i][1]=lim[i][1];
				}
				finders::possible_biomes(ids,mc,raw);
				for(int i=0;i<256;i++){
					if(ids[i])
						std::cout<<"id="<<i<<" name="<<biomeName(mc,i)<<"\n";
				}
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query biome possible",
						"List biomes that fit six climate ranges.");
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--limits"},"SPEC","six comma-separated lo:hi pairs",
				  [](std::string_view){});
			return p.helpText();
		});

	app.add(
		"biome rect","find the largest rectangle of one biome in a generated area",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST;
			int dim=DIM_OVERWORLD;
			int scale=4;
			int x=0,z=0,sx=64,sz=64,y=0;
			int id=plains;
			std::uint32_t gfl=0;
			ArgParser p("cubiomes_query biome rect",
						"Find the largest axis-aligned rectangle of one biome.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--dim"},"DIM","overworld|nether|end",[&](std::string_view v){ dim=parseDim(v); });
			p.opt({"--biome"},"ID|NAME","target biome",[&](std::string_view v){ id=parseBiome(v,mc); });
			p.opt({"--scale"},"N","area scale",[&](std::string_view v){ scale=parseI32(v,"scale"); });
			p.opt({"--x"},"N","range x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","range z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--sx"},"N","width",[&](std::string_view v){ sx=parseI32(v,"sx"); });
			p.opt({"--sz"},"N","height",[&](std::string_view v){ sz=parseI32(v,"sz"); });
			p.opt({"--y"},"N","range y",[&](std::string_view v){ y=parseI32(v,"y"); });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				initGen(&g,mc,gfl,dim,seed);
				const Range r={scale,x,z,sx,sz,y,1};
				std::vector<int> ids(getMinCacheSize(&g,scale,sx,1,sz));
				if(genBiomes(&g,ids.data(),r)!=0)
					throw std::runtime_error("genBiomes failed");
				Pos p0{},p1{};
				const int area=finders::largest_rect(id,ids.data(),sx,sz,&p0,&p1);
				std::cout<<"area="<<area<<" p0="<<p0.x<<","<<p0.z<<" p1="<<p1.x<<","
						 <<p1.z<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query biome rect",
						"Find the largest axis-aligned rectangle of one biome.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--dim"},"DIM","overworld|nether|end",[](std::string_view){});
			p.opt({"--biome"},"ID|NAME","target biome",[](std::string_view){});
			p.opt({"--scale"},"N","area scale",[](std::string_view){});
			p.opt({"--x"},"N","range x",[](std::string_view){});
			p.opt({"--z"},"N","range z",[](std::string_view){});
			p.opt({"--sx"},"N","width",[](std::string_view){});
			p.opt({"--sz"},"N","height",[](std::string_view){});
			p.opt({"--y"},"N","range y",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"filter check","run a biome filter over a range",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST;
			int dim=DIM_OVERWORLD;
			int x=0,z=0,sx=64,sz=64,y=0,sy=1,scale=4;
			std::uint32_t gfl=0,ffl=0;
			std::vector<int> req,ban,any;
			ArgParser p("cubiomes_query filter check","Run check_biomes with a BiomeFilter.",
						"req/ban/any accept comma-separated biome ids or names.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--dim"},"DIM","overworld|nether|end",[&](std::string_view v){ dim=parseDim(v); });
			p.opt({"--x"},"N","range x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","range z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--sx"},"N","range width",[&](std::string_view v){ sx=parseI32(v,"sx"); });
			p.opt({"--sz"},"N","range height",[&](std::string_view v){ sz=parseI32(v,"sz"); });
			p.opt({"--scale"},"N","range scale",[&](std::string_view v){ scale=parseI32(v,"scale"); });
			p.opt({"--y"},"N","range y",[&](std::string_view v){ y=parseI32(v,"y"); });
			p.opt({"--sy"},"N","range sy",[&](std::string_view v){ sy=parseI32(v,"sy"); });
			p.opt({"--req"},"LIST","required biomes",[&](std::string_view v){ req=parseBiomeList(v,mc); });
			p.opt({"--ban"},"LIST","excluded biomes",[&](std::string_view v){ ban=parseBiomeList(v,mc); });
			p.opt({"--any"},"LIST","at least one of these biomes",[&](std::string_view v){ any=parseBiomeList(v,mc); });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			p.opt({"--filter-flags"},"LIST","approx,forced_ocean",[&](std::string_view v){ ffl=parseFilterFlags(v); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				setupGenerator(&g,mc,gfl);
				finders::Filter flt{};
				finders::make_filter(flt,mc,ffl,req.data(),(int)req.size(),
									 ban.data(),(int)ban.size(),any.data(),
									 (int)any.size());
				const Range r={scale,x,z,sx,sz,y,sy};
				const int ok=finders::check_biomes(g,nullptr,r,dim,seed,flt);
				std::cout<<"match="<<ok<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query filter check","Run check_biomes with a BiomeFilter.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--dim"},"DIM","overworld|nether|end",[](std::string_view){});
			p.opt({"--x"},"N","range x",[](std::string_view){});
			p.opt({"--z"},"N","range z",[](std::string_view){});
			p.opt({"--sx"},"N","range width",[](std::string_view){});
			p.opt({"--sz"},"N","range height",[](std::string_view){});
			p.opt({"--scale"},"N","range scale",[](std::string_view){});
			p.opt({"--y"},"N","range y",[](std::string_view){});
			p.opt({"--sy"},"N","range sy",[](std::string_view){});
			p.opt({"--req"},"LIST","required biomes",[](std::string_view){});
			p.opt({"--ban"},"LIST","excluded biomes",[](std::string_view){});
			p.opt({"--any"},"LIST","at least one of these biomes",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			p.opt({"--filter-flags"},"LIST","approx,forced_ocean",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"filter may-gen","check if one biome can generate on a layer",
		[](Args args) -> int{
			int layer=0,mc=MC_NEWEST,id=plains;
			std::uint32_t flags=0;
			ArgParser p("cubiomes_query filter may-gen","Run canBiomeGenerate().");
			p.opt({"--layer"},"N","layer id",[&](std::string_view v){ layer=parseI32(v,"layer"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--biome"},"ID|NAME","biome",[&](std::string_view v){ id=parseBiome(v,mc); });
			p.opt({"--filter-flags"},"LIST","approx,forced_ocean",[&](std::string_view v){ flags=parseFilterFlags(v); });
			return runCmd(args,std::move(p),[&]{
				std::cout<<"can="<<finders::biome_may_gen(layer,mc,flags,id)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query filter may-gen","Run canBiomeGenerate().");
			p.opt({"--layer"},"N","layer id",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--biome"},"ID|NAME","biome",[](std::string_view){});
			p.opt({"--filter-flags"},"LIST","approx,forced_ocean",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"filter potential","run genPotential()",
		[](Args args) -> int{
			int layer=0,mc=MC_NEWEST,id=plains;
			std::uint32_t flags=0;
			ArgParser p("cubiomes_query filter potential","Compute layer potential masks.");
			p.opt({"--layer"},"N","layer id",[&](std::string_view v){ layer=parseI32(v,"layer"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--biome"},"ID|NAME","biome",[&](std::string_view v){ id=parseBiome(v,mc); });
			p.opt({"--filter-flags"},"LIST","approx,forced_ocean",[&](std::string_view v){ flags=parseFilterFlags(v); });
			return runCmd(args,std::move(p),[&]{
				u64 lo=0,hi=0;
				finders::biome_potential(&lo,&hi,layer,mc,flags,id);
				std::cout<<"lo="<<lo<<" hi="<<hi<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query filter potential","Compute layer potential masks.");
			p.opt({"--layer"},"N","layer id",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--biome"},"ID|NAME","biome",[](std::string_view){});
			p.opt({"--filter-flags"},"LIST","approx,forced_ocean",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"filter set","run getAvailableBiomes()",
		[](Args args) -> int{
			int layer=0,mc=MC_NEWEST;
			std::uint32_t flags=0;
			ArgParser p("cubiomes_query filter set","Compute available biome masks for one layer.");
			p.opt({"--layer"},"N","layer id",[&](std::string_view v){ layer=parseI32(v,"layer"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--filter-flags"},"LIST","approx,forced_ocean",[&](std::string_view v){ flags=parseFilterFlags(v); });
			return runCmd(args,std::move(p),[&]{
				u64 lo=0,hi=0;
				finders::biome_set(&lo,&hi,layer,mc,flags);
				std::cout<<"lo="<<lo<<" hi="<<hi<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query filter set","Compute available biome masks for one layer.");
			p.opt({"--layer"},"N","layer id",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--filter-flags"},"LIST","approx,forced_ocean",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"filter temps","run check_temps() on a pre-1.18 layer stack",
		[](Args args) -> int{
			int mc=MC_1_12,x=0,z=0,w=16,h=16;
			u64 seed=0;
			std::uint32_t gfl=0;
			std::array<int,9> tc{};
			bool got=false;
			ArgParser p("cubiomes_query filter temps","Run check_temps() for layer-stack worlds.",
						"Only valid for MC_B1_8 through MC_1_17.");
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--x"},"N","x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--w"},"N","width",[&](std::string_view v){ w=parseI32(v,"w"); });
			p.opt({"--h"},"N","height",[&](std::string_view v){ h=parseI32(v,"h"); });
			p.opt({"--counts"},"LIST","nine comma-separated counts",
				  [&](std::string_view v){ tc=parseTemps(v); got=true; });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				if(mc<MC_B1_8||mc>MC_1_17)
					throw std::runtime_error("check_temps only supports MC_B1_8..MC_1_17");
				if(!got)
					throw std::runtime_error("missing --counts");
				Generator g{};
				setupGenerator(&g,mc,gfl);
				std::cout<<"match="<<finders::check_temps(g.ls,seed,x,z,w,h,tc.data())<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query filter temps","Run check_temps() for layer-stack worlds.");
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--x"},"N","x",[](std::string_view){});
			p.opt({"--z"},"N","z",[](std::string_view){});
			p.opt({"--w"},"N","width",[](std::string_view){});
			p.opt({"--h"},"N","height",[](std::string_view){});
			p.opt({"--counts"},"LIST","nine comma-separated counts",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"filter para-range","run getParaRange() on one climate parameter",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST,param=NP_TEMPERATURE,x=0,z=0,w=64,h=64;
			std::uint32_t gfl=0;
			ArgParser p("cubiomes_query filter para-range","Run getParaRange() on climate noise.",
						"Only valid for MC_1_18+ overworld noise.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--param"},"NAME","temp|humid|cont|erosion|shift|weird",
				  [&](std::string_view v){ param=parseParam(v); });
			p.opt({"--x"},"N","x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--w"},"N","width",[&](std::string_view v){ w=parseI32(v,"w"); });
			p.opt({"--h"},"N","height",[&](std::string_view v){ h=parseI32(v,"h"); });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				if(mc<MC_1_18)
					throw std::runtime_error("para-range needs MC_1_18+");
				Generator g{};
				initGen(&g,mc,gfl,DIM_OVERWORLD,seed);
				double lo=0,hi=0;
				if(finders::para_minmax(g.bn.climate[param],&lo,&hi,x,z,w,h,nullptr,nullptr)!=0)
					throw std::runtime_error("getParaRange failed");
				std::cout<<"min="<<lo<<" max="<<hi<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query filter para-range","Run getParaRange() on climate noise.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--param"},"NAME","temp|humid|cont|erosion|shift|weird",[](std::string_view){});
			p.opt({"--x"},"N","x",[](std::string_view){});
			p.opt({"--z"},"N","z",[](std::string_view){});
			p.opt({"--w"},"N","width",[](std::string_view){});
			p.opt({"--h"},"N","height",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			return p.helpText();
		});
}

void addSpawn(App&app){
	app.add(
		"spawn exact","compute the exact spawn point",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST;
			std::uint32_t gfl=0;
			ArgParser p("cubiomes_query spawn exact","Compute exact spawn.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				initGen(&g,mc,gfl,DIM_OVERWORLD,seed);
				printPtLine(finders::spawn(g));
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query spawn exact","Compute exact spawn.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"spawn estimate","compute the estimated spawn point",
		[](Args args) -> int{
			u64 seed=0,rng=0;
			int mc=MC_NEWEST;
			bool haveRng=false;
			std::uint32_t gfl=0;
			ArgParser p("cubiomes_query spawn estimate","Compute estimated spawn.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--rng"},"SEED","optional RNG state seed",[&](std::string_view v){ rng=parseU64(v,"rng"); haveRng=true; });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				initGen(&g,mc,gfl,DIM_OVERWORLD,seed);
				u64*prng=haveRng?&rng:nullptr;
				printPtLine(finders::est_spawn(g,prng));
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query spawn estimate","Compute estimated spawn.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--rng"},"SEED","optional RNG state seed",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"spawn strongholds","iterate strongholds from the spawn algorithm",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST,count=3;
			std::uint32_t gfl=0;
			ArgParser p("cubiomes_query spawn strongholds","Iterate stronghold positions.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--count"},"N","how many strongholds",[&](std::string_view v){ count=parseI32(v,"count"); });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				initGen(&g,mc,gfl,DIM_OVERWORLD,seed);
				finders::Sh sh{};
				Pos p0=finders::first_stronghold(&sh,mc,seed&finders::mask48);
				std::cout<<"first="<<p0.x<<","<<p0.z<<"\n";
				for(int i=0;i<count;i++){
					if(!finders::next_stronghold(sh,&g))
						break;
					std::cout<<"idx="<<i<<" pos="<<sh.pos.x<<","<<sh.pos.z<<"\n";
				}
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query spawn strongholds","Iterate stronghold positions.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--count"},"N","how many strongholds",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			return p.helpText();
		});
}

void addStruct(App&app){
	app.add(
		"struct cfg","print structure config",
		[](Args args) -> int{
			int st=Monument,mc=MC_NEWEST;
			ArgParser p("cubiomes_query struct cfg","Print structure config.");
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			return runCmd(args,std::move(p),[&]{
				const auto cfg=needCfg(st,mc);
				std::cout<<"type="<<structName(st)<<" salt="<<cfg.salt
						 <<" region="<<(int)cfg.regionSize
						 <<" range="<<(int)cfg.chunkRange
						 <<" dim="<<dimName(cfg.dim)
						 <<" rarity="<<cfg.rarity<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query struct cfg","Print structure config.");
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"struct pos","compute one structure position from grid coordinates",
		[](Args args) -> int{
			u64 seed=0;
			int st=Monument,mc=MC_NEWEST,gx=0,gz=0;
			ArgParser p("cubiomes_query struct pos","Compute one structure candidate position.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--gx"},"N","grid x",[&](std::string_view v){ gx=parseI32(v,"gx"); });
			p.opt({"--gz"},"N","grid z",[&](std::string_view v){ gz=parseI32(v,"gz"); });
			return runCmd(args,std::move(p),[&]{
				const auto pt=finders::pos((finders::Structure)st,mc,seed,gx,gz);
				if(!pt){
					std::cout<<"found=0\n";
					return 0;
				}
				std::cout<<"found=1 ";
				printPtLine(*pt);
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query struct pos","Compute one structure candidate position.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--gx"},"N","grid x",[](std::string_view){});
			p.opt({"--gz"},"N","grid z",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"struct scan","scan all structure hits in a grid window",
		[](Args args) -> int{
			u64 seed=0;
			int st=Monument,mc=MC_NEWEST,gx0=-4,gz0=-4,gx1=4,gz1=4,limit=64;
			std::uint32_t fl=STRUCTURE_SEARCH_REQUIRE_VIABLE;
			ArgParser p("cubiomes_query struct scan","Scan all structures in a grid window.",
						"Grid coordinates are structure-grid units: regions for region "
						"structures, chunks for chunk-based ones.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--gx0"},"N","grid x0",[&](std::string_view v){ gx0=parseI32(v,"gx0"); });
			p.opt({"--gz0"},"N","grid z0",[&](std::string_view v){ gz0=parseI32(v,"gz0"); });
			p.opt({"--gx1"},"N","grid x1",[&](std::string_view v){ gx1=parseI32(v,"gx1"); });
			p.opt({"--gz1"},"N","grid z1",[&](std::string_view v){ gz1=parseI32(v,"gz1"); });
			p.opt({"--limit"},"N","max stored hits",[&](std::string_view v){ limit=parseI32(v,"limit"); });
			p.opt({"--flags"},"LIST","viable",[&](std::string_view v){ fl=parseSearchFlags(v); });
			return runCmd(args,std::move(p),[&]{
				std::vector<Pos> out(limit>0?limit:1);
				StructureSearchStats stats{};
				const int total=finders::structures_parallel((finders::Structure)st,seed,gx0,gz0,gx1,gz1,out,mc,fl,&stats);
				const int shown=std::min(limit,total);
				for(int i=0;i<shown;i++)
					printPtLine(out[i]);
				std::cout<<"total="<<total<<"\n";
				printStats(&stats);
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query struct scan","Scan all structures in a grid window.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--gx0"},"N","grid x0",[](std::string_view){});
			p.opt({"--gz0"},"N","grid z0",[](std::string_view){});
			p.opt({"--gx1"},"N","grid x1",[](std::string_view){});
			p.opt({"--gz1"},"N","grid z1",[](std::string_view){});
			p.opt({"--limit"},"N","max stored hits",[](std::string_view){});
			p.opt({"--flags"},"LIST","viable",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"struct near","find nearest structure hits",
		[](Args args) -> int{
			u64 seed=0;
			int st=Monument,mc=MC_NEWEST,gx0=-16,gz0=-16,gx1=16,gz1=16,k=16;
			Pos org{0,0};
			std::uint32_t fl=STRUCTURE_SEARCH_REQUIRE_VIABLE;
			ArgParser p("cubiomes_query struct near","Find the nearest structures to one origin.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--gx0"},"N","grid x0",[&](std::string_view v){ gx0=parseI32(v,"gx0"); });
			p.opt({"--gz0"},"N","grid z0",[&](std::string_view v){ gz0=parseI32(v,"gz0"); });
			p.opt({"--gx1"},"N","grid x1",[&](std::string_view v){ gx1=parseI32(v,"gx1"); });
			p.opt({"--gz1"},"N","grid z1",[&](std::string_view v){ gz1=parseI32(v,"gz1"); });
			p.opt({"--origin"},"X,Z","origin point",[&](std::string_view v){ org=parsePos(v); });
			p.opt({"--topk"},"N","result count",[&](std::string_view v){ k=parseI32(v,"topk"); });
			p.opt({"--flags"},"LIST","viable",[&](std::string_view v){ fl=parseSearchFlags(v); });
			return runCmd(args,std::move(p),[&]{
				std::vector<StructureSearchEntry> out(k>0?k:1);
				StructureSearchStats stats{};
				const int n=finders::nearest_structures_parallel((finders::Structure)st,seed,org,gx0,gz0,gx1,gz1,out,mc,fl,&stats);
				for(int i=0;i<n;i++)
					printSearchEntry(out[i]);
				printStats(&stats);
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query struct near","Find the nearest structures to one origin.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--gx0"},"N","grid x0",[](std::string_view){});
			p.opt({"--gz0"},"N","grid z0",[](std::string_view){});
			p.opt({"--gx1"},"N","grid x1",[](std::string_view){});
			p.opt({"--gz1"},"N","grid z1",[](std::string_view){});
			p.opt({"--origin"},"X,Z","origin point",[](std::string_view){});
			p.opt({"--topk"},"N","result count",[](std::string_view){});
			p.opt({"--flags"},"LIST","viable",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"struct pairs","find nearest structure pairs",
		[](Args args) -> int{
			u64 seed=0;
			int st=Monument,mc=MC_NEWEST,gx0=-32,gz0=-32,gx1=32,gz1=32,k=16,maxd=0;
			Pos org{0,0};
			std::uint32_t fl=STRUCTURE_SEARCH_REQUIRE_VIABLE;
			ArgParser p("cubiomes_query struct pairs","Find nearest structure pairs.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--gx0"},"N","grid x0",[&](std::string_view v){ gx0=parseI32(v,"gx0"); });
			p.opt({"--gz0"},"N","grid z0",[&](std::string_view v){ gz0=parseI32(v,"gz0"); });
			p.opt({"--gx1"},"N","grid x1",[&](std::string_view v){ gx1=parseI32(v,"gx1"); });
			p.opt({"--gz1"},"N","grid z1",[&](std::string_view v){ gz1=parseI32(v,"gz1"); });
			p.opt({"--origin"},"X,Z","origin point",[&](std::string_view v){ org=parsePos(v); });
			p.opt({"--topk"},"N","result count",[&](std::string_view v){ k=parseI32(v,"topk"); });
			p.opt({"--max-pair-dist"},"N","optional distance cap",[&](std::string_view v){ maxd=parseI32(v,"max-pair-dist"); });
			p.opt({"--flags"},"LIST","viable",[&](std::string_view v){ fl=parseSearchFlags(v); });
			return runCmd(args,std::move(p),[&]{
				std::vector<StructurePair> out(k>0?k:1);
				StructureSearchStats stats{};
				const int n=finders::nearest_structure_pairs_parallel((finders::Structure)st,seed,org,gx0,gz0,gx1,gz1,out,maxd,mc,fl,&stats);
				for(int i=0;i<n;i++)
					printPairEntry(out[i]);
				printStats(&stats);
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query struct pairs","Find nearest structure pairs.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--gx0"},"N","grid x0",[](std::string_view){});
			p.opt({"--gz0"},"N","grid z0",[](std::string_view){});
			p.opt({"--gx1"},"N","grid x1",[](std::string_view){});
			p.opt({"--gz1"},"N","grid z1",[](std::string_view){});
			p.opt({"--origin"},"X,Z","origin point",[](std::string_view){});
			p.opt({"--topk"},"N","result count",[](std::string_view){});
			p.opt({"--max-pair-dist"},"N","optional distance cap",[](std::string_view){});
			p.opt({"--flags"},"LIST","viable",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"struct quads","find nearest structure quads",
		[](Args args) -> int{
			u64 seed=0;
			int st=Monument,mc=MC_NEWEST,gx0=-32,gz0=-32,gx1=32,gz1=32,k=16;
			std::uint32_t fl=STRUCTURE_SEARCH_REQUIRE_VIABLE;
			ArgParser p("cubiomes_query struct quads","Find nearest structure quads.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--gx0"},"N","grid x0",[&](std::string_view v){ gx0=parseI32(v,"gx0"); });
			p.opt({"--gz0"},"N","grid z0",[&](std::string_view v){ gz0=parseI32(v,"gz0"); });
			p.opt({"--gx1"},"N","grid x1",[&](std::string_view v){ gx1=parseI32(v,"gx1"); });
			p.opt({"--gz1"},"N","grid z1",[&](std::string_view v){ gz1=parseI32(v,"gz1"); });
			p.opt({"--topk"},"N","result count",[&](std::string_view v){ k=parseI32(v,"topk"); });
			p.opt({"--flags"},"LIST","viable",[&](std::string_view v){ fl=parseSearchFlags(v); });
			return runCmd(args,std::move(p),[&]{
				std::vector<StructureQuad> out(k>0?k:1);
				StructureSearchStats stats{};
				const int n=finders::nearest_structure_quads_parallel((finders::Structure)st,seed,gx0,gz0,gx1,gz1,out,mc,fl,&stats);
				for(int i=0;i<n;i++)
					printQuadEntry(out[i]);
				printStats(&stats);
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query struct quads","Find nearest structure quads.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--gx0"},"N","grid x0",[](std::string_view){});
			p.opt({"--gz0"},"N","grid z0",[](std::string_view){});
			p.opt({"--gx1"},"N","grid x1",[](std::string_view){});
			p.opt({"--gz1"},"N","grid z1",[](std::string_view){});
			p.opt({"--topk"},"N","result count",[](std::string_view){});
			p.opt({"--flags"},"LIST","viable",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"struct monument","use the dedicated monument scanner",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MONUMENT_SCAN_DEFAULT_MC,rx0=-8,rz0=-8,rx1=8,rz1=8,limit=64;
			std::uint32_t fl=MONUMENT_SCAN_REQUIRE_VIABLE;
			ArgParser p("cubiomes_query struct monument","Run the dedicated monument scanner.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--rx0"},"N","region x0",[&](std::string_view v){ rx0=parseI32(v,"rx0"); });
			p.opt({"--rz0"},"N","region z0",[&](std::string_view v){ rz0=parseI32(v,"rz0"); });
			p.opt({"--rx1"},"N","region x1",[&](std::string_view v){ rx1=parseI32(v,"rx1"); });
			p.opt({"--rz1"},"N","region z1",[&](std::string_view v){ rz1=parseI32(v,"rz1"); });
			p.opt({"--limit"},"N","max stored hits",[&](std::string_view v){ limit=parseI32(v,"limit"); });
			p.opt({"--flags"},"N","scanner flags",[&](std::string_view v){ fl=parseI32(v,"flags"); });
			return runCmd(args,std::move(p),[&]{
				std::vector<Pos> out(limit>0?limit:1);
				MonumentSearchStats stats{};
				const int total=findMonumentsParallel(seed,mc,rx0,rz0,rx1,rz1,out.data(),limit,fl,&stats);
				const int shown=std::min(limit,total);
				for(int i=0;i<shown;i++)
					printPtLine(out[i]);
				std::cout<<"total="<<total<<"\n";
				printStats(&stats);
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query struct monument","Run the dedicated monument scanner.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--rx0"},"N","region x0",[](std::string_view){});
			p.opt({"--rz0"},"N","region z0",[](std::string_view){});
			p.opt({"--rx1"},"N","region x1",[](std::string_view){});
			p.opt({"--rz1"},"N","region z1",[](std::string_view){});
			p.opt({"--limit"},"N","max stored hits",[](std::string_view){});
			p.opt({"--flags"},"N","scanner flags",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"struct slime","check if one chunk is a slime chunk",
		[](Args args) -> int{
			u64 seed=0;
			int cx=0,cz=0;
			ArgParser p("cubiomes_query struct slime","Check a slime chunk.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--cx"},"N","chunk x",[&](std::string_view v){ cx=parseI32(v,"cx"); });
			p.opt({"--cz"},"N","chunk z",[&](std::string_view v){ cz=parseI32(v,"cz"); });
			return runCmd(args,std::move(p),[&]{
				std::cout<<"slime="<<finders::slime(seed,cx,cz)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query struct slime","Check a slime chunk.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--cx"},"N","chunk x",[](std::string_view){});
			p.opt({"--cz"},"N","chunk z",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"struct move-seed","apply moveStructure()",
		[](Args args) -> int{
			u64 seed=0;
			int rx=0,rz=0;
			ArgParser p("cubiomes_query struct move-seed","Shift a structure seed by grid coords.");
			p.opt({"--seed"},"SEED","base structure seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--rx"},"N","grid x",[&](std::string_view v){ rx=parseI32(v,"rx"); });
			p.opt({"--rz"},"N","grid z",[&](std::string_view v){ rz=parseI32(v,"rz"); });
			return runCmd(args,std::move(p),[&]{
				std::cout<<finders::move_seed(seed,rx,rz)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query struct move-seed","Shift a structure seed by grid coords.");
			p.opt({"--seed"},"SEED","base structure seed",[](std::string_view){});
			p.opt({"--rx"},"N","grid x",[](std::string_view){});
			p.opt({"--rz"},"N","grid z",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"end isles","get end islands for one chunk",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST,cx=0,cz=0;
			ArgParser p("cubiomes_query end isles","Get end islands for one chunk.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--cx"},"N","chunk x",[&](std::string_view v){ cx=parseI32(v,"cx"); });
			p.opt({"--cz"},"N","chunk z",[&](std::string_view v){ cz=parseI32(v,"cz"); });
			return runCmd(args,std::move(p),[&]{
				for(const EndIsland&it : finders::isles(mc,seed,cx,cz))
					std::cout<<"x="<<it.x<<" y="<<it.y<<" z="<<it.z<<" r="<<it.r<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query end isles","Get end islands for one chunk.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--cx"},"N","chunk x",[](std::string_view){});
			p.opt({"--cz"},"N","chunk z",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"end empty","check whether an end chunk is empty",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST,cx=0,cz=0;
			ArgParser p("cubiomes_query end empty","Check whether an end chunk is empty.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--cx"},"N","chunk x",[&](std::string_view v){ cx=parseI32(v,"cx"); });
			p.opt({"--cz"},"N","chunk z",[&](std::string_view v){ cz=parseI32(v,"cz"); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				SurfaceNoise sn{};
				initEnd(&g,&sn,mc,seed);
				std::cout<<"empty="<<finders::end_empty(g.en,sn,seed,cx,cz)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query end empty","Check whether an end chunk is empty.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--cx"},"N","chunk x",[](std::string_view){});
			p.opt({"--cz"},"N","chunk z",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"end gateways","print the twenty fixed end gateways",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST;
			ArgParser p("cubiomes_query end gateways","Print the twenty fixed end gateways.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			return runCmd(args,std::move(p),[&]{
				const auto pts=finders::fixed_gateways(mc,seed);
				for(std::size_t i=0;i<pts.size();i++)
					std::cout<<"idx="<<i<<" pos="<<pts[i].x<<","<<pts[i].z<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query end gateways","Print the twenty fixed end gateways.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"end link","link one gateway source to a landing chunk and position",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST;
			Pos src{};
			bool got=false;
			ArgParser p("cubiomes_query end link","Link an end gateway source point.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--src"},"X,Z","gateway source position",[&](std::string_view v){ src=parsePos(v); got=true; });
			return runCmd(args,std::move(p),[&]{
				if(!got)
					throw std::runtime_error("missing --src");
				Generator g{};
				SurfaceNoise sn{};
				initEnd(&g,&sn,mc,seed);
				Pos dst{};
				const Pos ck=finders::linked_gateway_chunk(g.en,sn,seed,src,&dst);
				const Pos wp=finders::linked_gateway_pos(g.en,sn,seed,src);
				std::cout<<"chunk="<<ck.x<<","<<ck.z<<" dst="<<dst.x<<","<<dst.z
						 <<" pos="<<wp.x<<","<<wp.z<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query end link","Link an end gateway source point.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--src"},"X,Z","gateway source position",[](std::string_view){});
			return p.helpText();
		});
}

void addProps(App&app){
	app.add(
		"props variant","query a structure variant",
		[](Args args) -> int{
			u64 seed=0;
			int st=Village,mc=MC_NEWEST,x=0,z=0,id=plains;
			ArgParser p("cubiomes_query props variant","Query one structure variant.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--x"},"N","block x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","block z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--biome"},"ID|NAME","biome id",[&](std::string_view v){ id=parseBiome(v,mc); });
			return runCmd(args,std::move(p),[&]{
				finders::Var v{};
				const int ok=finders::variant(v,(finders::Structure)st,mc,seed,x,z,id);
				std::cout<<"ok="<<ok<<" biome="<<v.biome<<" rot="<<(int)v.rotation
						 <<" mirror="<<(int)v.mirror<<" size="<<(int)v.size
						 <<" start="<<(int)v.start<<" box="<<v.x<<","<<v.y<<","<<v.z
						 <<"+"<<v.sx<<","<<v.sy<<","<<v.sz<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query props variant","Query one structure variant.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--x"},"N","block x",[](std::string_view){});
			p.opt({"--z"},"N","block z",[](std::string_view){});
			p.opt({"--biome"},"ID|NAME","biome id",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"props fortress","list fortress pieces",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST,cx=0,cz=0,limit=256;
			ArgParser p("cubiomes_query props fortress","List fortress pieces for one chunk.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--cx"},"N","chunk x",[&](std::string_view v){ cx=parseI32(v,"cx"); });
			p.opt({"--cz"},"N","chunk z",[&](std::string_view v){ cz=parseI32(v,"cz"); });
			p.opt({"--limit"},"N","piece cap",[&](std::string_view v){ limit=parseI32(v,"limit"); });
			return runCmd(args,std::move(p),[&]{
				std::vector<Piece> pcs(limit>0?limit:1);
				const int n=finders::fortress_pieces(pcs,mc,seed,cx,cz);
				for(int i=0;i<n;i++)
					printPiece(pcs[i]);
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query props fortress","List fortress pieces for one chunk.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--cx"},"N","chunk x",[](std::string_view){});
			p.opt({"--cz"},"N","chunk z",[](std::string_view){});
			p.opt({"--limit"},"N","piece cap",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"props end-city","list end city pieces",
		[](Args args) -> int{
			u64 seed=0;
			int cx=0,cz=0,limit=256;
			ArgParser p("cubiomes_query props end-city","List end city pieces for one chunk.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--cx"},"N","chunk x",[&](std::string_view v){ cx=parseI32(v,"cx"); });
			p.opt({"--cz"},"N","chunk z",[&](std::string_view v){ cz=parseI32(v,"cz"); });
			p.opt({"--limit"},"N","piece cap",[&](std::string_view v){ limit=parseI32(v,"limit"); });
			return runCmd(args,std::move(p),[&]{
				std::vector<Piece> pcs(limit>0?limit:1);
				const int n=finders::end_city_pieces(pcs,seed,cx,cz);
				for(int i=0;i<n;i++)
					printPiece(pcs[i]);
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query props end-city","List end city pieces for one chunk.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--cx"},"N","chunk x",[](std::string_view){});
			p.opt({"--cz"},"N","chunk z",[](std::string_view){});
			p.opt({"--limit"},"N","piece cap",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"props houses","list village house counts",
		[](Args args) -> int{
			u64 seed=0;
			int cx=0,cz=0;
			ArgParser p("cubiomes_query props houses","List village house counts for one chunk.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--cx"},"N","chunk x",[&](std::string_view v){ cx=parseI32(v,"cx"); });
			p.opt({"--cz"},"N","chunk z",[&](std::string_view v){ cz=parseI32(v,"cz"); });
			return runCmd(args,std::move(p),[&]{
				std::array<int,HOUSE_NUM> out{};
				const u64 tail=finders::house_list(out,seed,cx,cz);
				static constexpr std::array<const char*,HOUSE_NUM> names={
					"house_small","church","library","wood_hut","butcher",
					"farm_large","farm_small","blacksmith","house_large"};
				for(std::size_t i=0;i<out.size();i++)
					std::cout<<names[i]<<"="<<out[i]<<"\n";
				std::cout<<"tail="<<tail<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query props houses","List village house counts for one chunk.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--cx"},"N","chunk x",[](std::string_view){});
			p.opt({"--cz"},"N","chunk z",[](std::string_view){});
			return p.helpText();
		});
}

void addCheck(App&app){
	app.add(
		"check biome-ok","check if a biome is valid for a structure",
		[](Args args) -> int{
			int mc=MC_NEWEST,st=Village,id=plains;
			ArgParser p("cubiomes_query check biome-ok","Run biome_ok().");
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--biome"},"ID|NAME","biome",[&](std::string_view v){ id=parseBiome(v,mc); });
			return runCmd(args,std::move(p),[&]{
				std::cout<<"ok="<<finders::biome_ok(mc,(finders::Structure)st,id)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query check biome-ok","Run biome_ok().");
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--biome"},"ID|NAME","biome",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"check pos-ok","check if a structure position is viable",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST,st=Village,x=0,z=0;
			std::uint32_t gfl=0,fl=0;
			ArgParser p("cubiomes_query check pos-ok","Run pos_ok().");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--x"},"N","block x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","block z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--flags"},"N","validation flags",[&](std::string_view v){ fl=parseI32(v,"flags"); });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				const auto cfg=needCfg(st,mc);
				Generator g{};
				initGen(&g,mc,gfl,cfg.dim,seed);
				std::cout<<"ok="<<finders::pos_ok((finders::Structure)st,g,x,z,fl)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query check pos-ok","Run pos_ok().");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--x"},"N","block x",[](std::string_view){});
			p.opt({"--z"},"N","block z",[](std::string_view){});
			p.opt({"--flags"},"N","validation flags",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"check terrain-ok","check terrain viability for a structure",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST,st=Village,x=0,z=0;
			std::uint32_t gfl=0;
			ArgParser p("cubiomes_query check terrain-ok","Run terrain_ok().");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--type"},"ID|NAME","structure",[&](std::string_view v){ st=parseStruct(v); });
			p.opt({"--x"},"N","block x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","block z",[&](std::string_view v){ z=parseI32(v,"z"); });
			p.opt({"--gen-flags"},"LIST","generator flags",[&](std::string_view v){ gfl=parseGenFlags(v); });
			return runCmd(args,std::move(p),[&]{
				const auto cfg=needCfg(st,mc);
				Generator g{};
				initGen(&g,mc,gfl,cfg.dim,seed);
				std::cout<<"ok="<<finders::terrain_ok((finders::Structure)st,g,x,z)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query check terrain-ok","Run terrain_ok().");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--type"},"ID|NAME","structure",[](std::string_view){});
			p.opt({"--x"},"N","block x",[](std::string_view){});
			p.opt({"--z"},"N","block z",[](std::string_view){});
			p.opt({"--gen-flags"},"LIST","generator flags",[](std::string_view){});
			return p.helpText();
		});

	app.add(
		"check end-city-terrain","check end city terrain viability",
		[](Args args) -> int{
			u64 seed=0;
			int mc=MC_NEWEST,x=0,z=0;
			ArgParser p("cubiomes_query check end-city-terrain","Run end_city_terrain_ok().");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--x"},"N","block x",[&](std::string_view v){ x=parseI32(v,"x"); });
			p.opt({"--z"},"N","block z",[&](std::string_view v){ z=parseI32(v,"z"); });
			return runCmd(args,std::move(p),[&]{
				Generator g{};
				SurfaceNoise sn{};
				initEnd(&g,&sn,mc,seed);
				std::cout<<"ok="<<finders::end_city_terrain_ok(g,sn,x,z)<<"\n";
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query check end-city-terrain","Run end_city_terrain_ok().");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--x"},"N","block x",[](std::string_view){});
			p.opt({"--z"},"N","block z",[](std::string_view){});
			return p.helpText();
		});
}

void addRoute(App&app){
	app.add(
		"route plan","plan a biome route from spawn",
		[](Args args) -> int{
			u64 seed=0;
			int mc=BIOME_ROUTE_DEFAULT_MC,maxCr=64,top=0;
			std::vector<int> ban;
			ArgParser p("cubiomes_query route plan","Plan the biome route from spawn.",
						"By default the planner targets all existing overworld biomes for "
						"the selected version. Use --ban to exclude any subset.");
			p.opt({"--seed"},"SEED","world seed",[&](std::string_view v){ seed=parseU64(v,"seed"); });
			p.opt({"--mc"},"VER","Minecraft version",[&](std::string_view v){ mc=parseMc(v); });
			p.opt({"--max-cr"},"N","max chunk radius",[&](std::string_view v){ maxCr=parseI32(v,"max-cr"); });
			p.opt({"--ban"},"LIST","comma-separated biome ids or names",
				  [&](std::string_view v){ ban=parseBiomeList(v,mc); });
			p.opt({"--top"},"N","print only the first N steps",[&](std::string_view v){ top=parseI32(v,"top"); });
			return runCmd(args,std::move(p),[&]{
				BiomeRouteStats stats{};
				const int total=planBiomeRoute(seed,mc,maxCr,ban.data(),(int)ban.size(),
											 nullptr,0,&stats);
				std::vector<BiomeRouteStep> out(total>0?total:1);
				planBiomeRoute(seed,mc,maxCr,ban.data(),(int)ban.size(),out.data(),
							  total,&stats);
				const int shown=top>0?std::min(top,total):total;
				for(int i=0;i<shown;i++){
					const auto&step=out[i];
					std::cout<<"idx="<<i<<" biome="<<step.biome<<"("
							 <<biomeName(mc,step.biome)<<") chunk="
							 <<step.chunk.x<<","<<step.chunk.z<<" pos="
							 <<step.pos.x<<","<<step.pos.y<<","<<step.pos.z
							 <<" step="<<step.stepDist<<" total="<<step.totalDist
							 <<"\n";
				}
				printStats(&stats);
				return 0;
			});
		},
		[]() -> std::string{
			ArgParser p("cubiomes_query route plan","Plan the biome route from spawn.");
			p.opt({"--seed"},"SEED","world seed",[](std::string_view){});
			p.opt({"--mc"},"VER","Minecraft version",[](std::string_view){});
			p.opt({"--max-cr"},"N","max chunk radius",[](std::string_view){});
			p.opt({"--ban"},"LIST","comma-separated biome ids or names",[](std::string_view){});
			p.opt({"--top"},"N","print only the first N steps",[](std::string_view){});
			return p.helpText();
		});
}

} 

void addCommands(App&app){
	addInfo(app);
	addBiome(app);
	addSpawn(app);
	addStruct(app);
	addProps(app);
	addCheck(app);
	addRoute(app);
}

} 
