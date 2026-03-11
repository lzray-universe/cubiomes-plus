#pragma once

#include "finders/Types.hpp"

namespace finders{

[[nodiscard]] auto locate(const Generator&g,int x,int y,int z,int rad,u64 bi,
						  u64 bm,u64*rng=nullptr,int*hits=nullptr) -> Pt;
[[nodiscard]] auto first_stronghold(Sh*sh,int mc,u64 s48) -> Pt;
auto next_stronghold(Sh&sh,const Generator*g) -> int;
[[nodiscard]] auto est_spawn(const Generator&g,u64*rng=nullptr) -> Pt;
[[nodiscard]] auto spawn(const Generator&g) -> Pt;

} 
