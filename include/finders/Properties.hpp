#pragma once

#include "finders/Types.hpp"

#include<span>

namespace finders{

auto variant(Var&v,Structure st,int mc,u64 sd,int x,int z,int id) -> int;
auto end_city_pieces(std::span<Pc> pcs,u64 sd,int cx,int cz) -> int;
auto fortress_pieces(std::span<Pc> pcs,int mc,u64 sd,int cx,int cz) -> int;
auto house_list(std::span<int,HOUSE_NUM> out,u64 sd,int cx,int cz) -> u64;

} 
