#include "finders/Route.hpp"

namespace finders{

auto biome_route(u64 sd,int max_cr,std::span<const int> ban,
				 std::span<RouteStep> out,int mc,RouteStats*stats) -> int{
	return planBiomeRoute(sd,mc,max_cr,ban.data(),static_cast<int>(ban.size()),
						  out.data(),static_cast<int>(out.size()),stats);
}

} 
