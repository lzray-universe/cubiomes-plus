#pragma once

#include "biomenoise.h"
#include "finders/Finders.hpp"
#include "generator.h"
#include "util.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace query{

using u64=std::uint64_t;

auto lower(std::string_view s) -> std::string;
auto split(std::string_view s,char sep) -> std::vector<std::string>;

auto parseI32(std::string_view s,std::string_view what="int") -> int;
auto parseU64(std::string_view s,std::string_view what="u64") -> u64;
auto parseF64(std::string_view s,std::string_view what="number") -> double;
auto parseMc(std::string_view s) -> int;
auto parseBiome(std::string_view s,int mc) -> int;
auto parseStruct(std::string_view s) -> int;
auto parseDim(std::string_view s) -> int;
auto parsePos(std::string_view s) -> Pos;
auto parseI32List(std::string_view s) -> std::vector<int>;
auto parseBiomeList(std::string_view s,int mc) -> std::vector<int>;
auto parseGenFlags(std::string_view s) -> std::uint32_t;
auto parseSearchFlags(std::string_view s) -> std::uint32_t;
auto parseFilterFlags(std::string_view s) -> std::uint32_t;
auto parseParam(std::string_view s) -> int;
auto parseLimits(std::string_view s) -> std::array<std::array<int,2>,6>;
auto parseTemps(std::string_view s) -> std::array<int,9>;

auto biomeName(int mc,int id) -> std::string;
auto structName(int st) -> std::string;
auto dimName(int dim) -> std::string_view;

void initGen(Generator*g,int mc,std::uint32_t genFlags,int dim,u64 seed);
void initEnd(Generator*g,SurfaceNoise*sn,int mc,u64 seed);

void printPos(const Pos&pos);
void printPos3(const Pos3&pos);
void printStats(const StructureSearchStats*stats);
void printStats(const MonumentSearchStats*stats);
void printStats(const BiomeRouteStats*stats);

auto parseBool01(int v) -> std::string_view;

} 
