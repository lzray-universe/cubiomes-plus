#pragma once

#include "finders/CAbi.hpp"

#include<cstdint>

namespace finders{

using u64=std::uint64_t;
using Cfg= ::StructureConfig;
using Pt= ::Pos;
using Pt3= ::Pos3;
using Sh= ::StrongholdIter;
using Var= ::StructureVariant;
using Pc= ::Piece;
using Isle= ::EndIsland;
using Filter= ::BiomeFilter;
using MonumentStats= ::MonumentSearchStats;
using SearchEntry= ::StructureSearchEntry;
using RouteStep= ::BiomeRouteStep;
using Pair= ::StructurePair;
using Quad= ::StructureQuad;
using SearchStats= ::StructureSearchStats;
using RouteStats= ::BiomeRouteStats;

enum class Structure : int{
	feature=0,
	desert_pyramid,
	jungle_temple,
	swamp_hut,
	igloo,
	village,
	ocean_ruin,
	shipwreck,
	monument,
	mansion,
	outpost,
	ruined_portal,
	ruined_portal_nether,
	ancient_city,
	treasure,
	mineshaft,
	desert_well,
	geode,
	fortress,
	bastion,
	end_city,
	end_gateway,
	end_island,
	trail_ruins,
	trial_chambers,
};

inline constexpr u64 mask48=(static_cast<u64>(1)<<48)-1;

[[nodiscard]] constexpr auto raw(Structure st) noexcept -> int{
	return static_cast<int>(st);
}

} 
