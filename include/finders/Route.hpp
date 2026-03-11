#pragma once

#include "finders/Types.hpp"

#include<span>

namespace finders{

auto biome_route(u64 sd,int max_cr,std::span<const int> ban,
				 std::span<RouteStep> out,int mc=BIOME_ROUTE_DEFAULT_MC,
				 RouteStats*stats=nullptr) -> int;

inline auto biome_route(u64 sd,int max_cr,std::span<RouteStep> out,
						int mc=BIOME_ROUTE_DEFAULT_MC,
						RouteStats*stats=nullptr) -> int{
	return biome_route(sd,max_cr,std::span<const int>{},out,mc,stats);
}

} 
