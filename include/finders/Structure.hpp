#pragma once

#include "finders/Types.hpp"

#include<array>
#include<optional>
#include<span>
#include<vector>

namespace finders{

[[nodiscard]] auto move_seed(u64 sd,int rx,int rz) noexcept -> u64;
[[nodiscard]] auto cfg(Structure st,int mc) -> std::optional<Cfg>;
[[nodiscard]] auto pos(Structure st,int mc,u64 sd,int rx,int rz)
	-> std::optional<Pt>;
[[nodiscard]] auto slime(u64 sd,int cx,int cz) noexcept -> bool;
[[nodiscard]] auto isles(int mc,u64 sd,int cx,int cz) -> std::vector<Isle>;
auto isle_height(std::span<float> ys,const EndNoise&en,u64 sd,int x,int z,int w,
				 int h,int sc) -> int;
[[nodiscard]] auto end_empty(const EndNoise&en,const SurfaceNoise&sn,u64 sd,
							 int cx,int cz) -> bool;
[[nodiscard]] auto fixed_gateways(int mc,u64 sd) -> std::array<Pt,20>;
[[nodiscard]] auto linked_gateway_chunk(const EndNoise&en,const SurfaceNoise&sn,
										u64 sd,Pt src,Pt*dst=nullptr) -> Pt;
[[nodiscard]] auto linked_gateway_pos(const EndNoise&en,const SurfaceNoise&sn,
									  u64 sd,Pt src) -> Pt;
auto monuments_parallel(u64 sd,int rx0,int rz0,int rx1,int rz1,
						std::span<Pt> out,int mc=MONUMENT_SCAN_DEFAULT_MC,
						std::uint32_t fl=MONUMENT_SCAN_REQUIRE_VIABLE,
						MonumentStats*stats=nullptr) -> int;
auto structures_parallel(Structure st,u64 sd,int gx0,int gz0,int gx1,int gz1,
						std::span<Pt> out,int mc=STRUCTURE_SEARCH_DEFAULT_MC,
						std::uint32_t fl=STRUCTURE_SEARCH_REQUIRE_VIABLE,
						SearchStats*stats=nullptr) -> int;
auto nearest_structures_parallel(Structure st,u64 sd,Pt org,int gx0,int gz0,
								 int gx1,int gz1,std::span<SearchEntry> out,
								 int mc=STRUCTURE_SEARCH_DEFAULT_MC,
								 std::uint32_t fl=STRUCTURE_SEARCH_REQUIRE_VIABLE,
								 SearchStats*stats=nullptr) -> int;
auto nearest_structure_pairs_parallel(Structure st,u64 sd,Pt org,int gx0,int gz0,
									  int gx1,int gz1,std::span<Pair> out,
									  int max_pair_dist=0,
									  int mc=STRUCTURE_SEARCH_DEFAULT_MC,
									  std::uint32_t fl=
										  STRUCTURE_SEARCH_REQUIRE_VIABLE,
									  SearchStats*stats=nullptr) -> int;
auto nearest_structure_quads_parallel(Structure st,u64 sd,int gx0,int gz0,
									  int gx1,int gz1,std::span<Quad> out,
									  int mc=STRUCTURE_SEARCH_DEFAULT_MC,
									  std::uint32_t fl=
										  STRUCTURE_SEARCH_REQUIRE_VIABLE,
									  SearchStats*stats=nullptr) -> int;

} 
