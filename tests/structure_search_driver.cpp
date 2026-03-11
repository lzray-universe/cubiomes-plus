#include "gtest/gtest.h"
#include "finders.h"
#include "util.h"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

struct BrutePoint {
  Pos pos;
  Pos grid;
};

struct BrutePair {
  Pos first;
  Pos second;
  Pos firstGrid;
  Pos secondGrid;
  std::uint64_t distance2;
  std::uint64_t centerMetric;
};

struct BruteQuad {
  std::array<BrutePoint, 4> points;
  std::uint64_t distance1;
  std::uint32_t spanX;
  std::uint32_t spanZ;
};

auto sq64(std::int64_t v) -> std::uint64_t {
  return static_cast<std::uint64_t>(v * v);
}

auto dist2(Pos a, Pos b) -> std::uint64_t {
  return sq64((std::int64_t)a.x - b.x) + sq64((std::int64_t)a.z - b.z);
}

auto center_metric(Pos a, Pos b, int ox, int oz) -> std::uint64_t {
  return sq64((std::int64_t)a.x + b.x - 2LL * ox) +
         sq64((std::int64_t)a.z + b.z - 2LL * oz);
}

auto pos_less(Pos a, Pos b) -> bool {
  return a.x < b.x || (a.x == b.x && a.z < b.z);
}

auto point_less(const BrutePoint &a, const BrutePoint &b) -> bool {
  if (a.pos.x != b.pos.x)
    return a.pos.x < b.pos.x;
  if (a.pos.z != b.pos.z)
    return a.pos.z < b.pos.z;
  if (a.grid.x != b.grid.x)
    return a.grid.x < b.grid.x;
  return a.grid.z < b.grid.z;
}

auto entry_less(const StructureSearchEntry &a, const StructureSearchEntry &b)
    -> bool {
  if (a.distance2 != b.distance2)
    return a.distance2 < b.distance2;
  if (a.pos.x != b.pos.x)
    return a.pos.x < b.pos.x;
  if (a.pos.z != b.pos.z)
    return a.pos.z < b.pos.z;
  if (a.grid.x != b.grid.x)
    return a.grid.x < b.grid.x;
  return a.grid.z < b.grid.z;
}

auto pair_less(const BrutePair &a, const BrutePair &b) -> bool {
  if (a.distance2 != b.distance2)
    return a.distance2 < b.distance2;
  if (a.centerMetric != b.centerMetric)
    return a.centerMetric < b.centerMetric;
  if (a.first.x != b.first.x)
    return a.first.x < b.first.x;
  if (a.first.z != b.first.z)
    return a.first.z < b.first.z;
  if (a.second.x != b.second.x)
    return a.second.x < b.second.x;
  if (a.second.z != b.second.z)
    return a.second.z < b.second.z;
  if (a.firstGrid.x != b.firstGrid.x)
    return a.firstGrid.x < b.firstGrid.x;
  if (a.firstGrid.z != b.firstGrid.z)
    return a.firstGrid.z < b.firstGrid.z;
  if (a.secondGrid.x != b.secondGrid.x)
    return a.secondGrid.x < b.secondGrid.x;
  return a.secondGrid.z < b.secondGrid.z;
}

auto quad_less(const BruteQuad &a, const BruteQuad &b) -> bool {
  if (a.distance1 != b.distance1)
    return a.distance1 < b.distance1;
  if (a.spanX != b.spanX)
    return a.spanX < b.spanX;
  if (a.spanZ != b.spanZ)
    return a.spanZ < b.spanZ;
  for (size_t i = 0; i < a.points.size(); i++) {
    if (point_less(a.points[i], b.points[i]))
      return true;
    if (point_less(b.points[i], a.points[i]))
      return false;
  }
  return false;
}

auto make_quad(const BrutePoint &a, const BrutePoint &b, const BrutePoint &c,
               const BrutePoint &d) -> BruteQuad {
  BruteQuad quad{{a, b, c, d}, 0, 0, 0};
  int minX = a.pos.x;
  int maxX = a.pos.x;
  int minZ = a.pos.z;
  int maxZ = a.pos.z;
  for (size_t i = 1; i < quad.points.size(); i++) {
    minX = std::min(minX, quad.points[i].pos.x);
    maxX = std::max(maxX, quad.points[i].pos.x);
    minZ = std::min(minZ, quad.points[i].pos.z);
    maxZ = std::max(maxZ, quad.points[i].pos.z);
  }
  std::sort(quad.points.begin(), quad.points.end(), point_less);
  quad.spanX = (std::uint32_t)(maxX - minX);
  quad.spanZ = (std::uint32_t)(maxZ - minZ);
  quad.distance1 = (std::uint64_t)quad.spanX + quad.spanZ;
  return quad;
}

auto supports_viable(int structureType) -> bool {
  return structureType != Feature && structureType != End_Island;
}

auto structure_name(int structureType) -> const char * {
  switch (structureType) {
  case Feature:
    return "Feature";
  case Desert_Pyramid:
    return "Desert_Pyramid";
  case Jungle_Pyramid:
    return "Jungle_Pyramid";
  case Swamp_Hut:
    return "Swamp_Hut";
  case Igloo:
    return "Igloo";
  case Village:
    return "Village";
  case Ocean_Ruin:
    return "Ocean_Ruin";
  case Shipwreck:
    return "Shipwreck";
  case Monument:
    return "Monument";
  case Mansion:
    return "Mansion";
  case Outpost:
    return "Outpost";
  case Ruined_Portal:
    return "Ruined_Portal";
  case Ruined_Portal_N:
    return "Ruined_Portal_N";
  case Ancient_City:
    return "Ancient_City";
  case Treasure:
    return "Treasure";
  case Mineshaft:
    return "Mineshaft";
  case Desert_Well:
    return "Desert_Well";
  case Geode:
    return "Geode";
  case Fortress:
    return "Fortress";
  case Bastion:
    return "Bastion";
  case End_City:
    return "End_City";
  case End_Gateway:
    return "End_Gateway";
  case End_Island:
    return "End_Island";
  case Trail_Ruins:
    return "Trail_Ruins";
  case Trial_Chambers:
    return "Trial_Chambers";
  default:
    return "Unknown";
  }
}

void fail(int mc, int structureType, const char *what) {
  char buf[256];
  std::snprintf(buf, sizeof(buf), "FAIL mc=%s structure=%s %s", mc2str(mc),
                structure_name(structureType), what);
  throw std::runtime_error(buf);
}

auto brute_scan(int mc, std::uint64_t seed, int structureType, int gx0, int gz0,
                int gx1, int gz1, bool requireViable)
    -> std::vector<BrutePoint> {
  StructureConfig conf{};
  if (!getStructureConfig(structureType, mc, &conf))
    return {};

  if (gx0 > gx1)
    std::swap(gx0, gx1);
  if (gz0 > gz1)
    std::swap(gz0, gz1);

  Generator g{};
  Generator *gp = nullptr;
  if (requireViable && supports_viable(structureType)) {
    setupGenerator(&g, mc, 0);
    applySeed(&g, conf.dim, seed);
    gp = &g;
  }

  std::vector<BrutePoint> out;
  for (int gz = gz0; gz <= gz1; gz++) {
    for (int gx = gx0; gx <= gx1; gx++) {
      Pos pos{};
      if (!getStructurePos(structureType, mc, seed, gx, gz, &pos))
        continue;
      if (gp && isViableStructurePos(structureType, gp, pos.x, pos.z, 0) == 0)
        continue;
      out.push_back({pos, {gx, gz}});
    }
  }
  return out;
}

void check_scan_case(int mc, std::uint64_t seed, int structureType,
                     int radius) {
  const int gx0 = -radius;
  const int gz0 = -radius;
  const int gx1 = radius;
  const int gz1 = radius;
  const auto brute =
      brute_scan(mc, seed, structureType, gx0, gz0, gx1, gz1, true);

  StructureSearchStats stats{};
  const int total = findStructuresParallel(
      seed, mc, structureType, gx0, gz0, gx1, gz1, nullptr, 0,
      STRUCTURE_SEARCH_REQUIRE_VIABLE, &stats);
  if (total != (int)brute.size())
    fail(mc, structureType, "count mismatch");
  if (stats.structuresFound != total)
    fail(mc, structureType, "stats mismatch");

  std::vector<Pos> out(brute.empty() ? 1 : brute.size());
  const int total2 = findStructuresParallel(
      seed, mc, structureType, gx0, gz0, gx1, gz1, out.data(), (int)out.size(),
      STRUCTURE_SEARCH_REQUIRE_VIABLE, nullptr);
  if (total2 != total)
    fail(mc, structureType, "repeat count mismatch");
  for (size_t i = 0; i < brute.size(); i++) {
    if (out[i].x != brute[i].pos.x || out[i].z != brute[i].pos.z)
      fail(mc, structureType, "scan position mismatch");
  }

  const Pos origin{radius * 8, -radius * 11};
  const int topk = std::min<int>(8, (int)brute.size());
  std::vector<StructureSearchEntry> nearest(topk > 0 ? topk : 1);
  const int written = findNearestStructuresParallel(
      seed, mc, structureType, gx0, gz0, gx1, gz1, origin.x, origin.z,
      topk > 0 ? nearest.data() : nullptr, topk,
      STRUCTURE_SEARCH_REQUIRE_VIABLE, nullptr);
  if (written != topk)
    fail(mc, structureType, "nearest count mismatch");

  std::vector<StructureSearchEntry> bruteNearest;
  bruteNearest.reserve(brute.size());
  for (const BrutePoint &point : brute) {
    bruteNearest.push_back({point.pos, point.grid, dist2(point.pos, origin)});
  }
  std::sort(bruteNearest.begin(), bruteNearest.end(), entry_less);
  for (int i = 0; i < written; i++) {
    if (nearest[i].pos.x != bruteNearest[i].pos.x ||
        nearest[i].pos.z != bruteNearest[i].pos.z ||
        nearest[i].grid.x != bruteNearest[i].grid.x ||
        nearest[i].grid.z != bruteNearest[i].grid.z ||
        nearest[i].distance2 != bruteNearest[i].distance2)
      fail(mc, structureType, "nearest mismatch");
  }
}

void check_pair_case(int mc, std::uint64_t seed, int structureType,
                     int radius) {
  const int gx0 = -radius;
  const int gz0 = -radius;
  const int gx1 = radius;
  const int gz1 = radius;
  const auto brute =
      brute_scan(mc, seed, structureType, gx0, gz0, gx1, gz1, true);
  const Pos origin{radius * 5, -radius * 7};

  std::vector<BrutePair> pairs;
  for (size_t i = 0; i < brute.size(); i++) {
    for (size_t j = i + 1; j < brute.size(); j++) {
      BrutePair pair{
          brute[i].pos,
          brute[j].pos,
          brute[i].grid,
          brute[j].grid,
          dist2(brute[i].pos, brute[j].pos),
          center_metric(brute[i].pos, brute[j].pos, origin.x, origin.z),
      };
      if (pos_less(pair.second, pair.first)) {
        std::swap(pair.first, pair.second);
        std::swap(pair.firstGrid, pair.secondGrid);
      }
      pairs.push_back(pair);
    }
  }
  std::sort(pairs.begin(), pairs.end(), pair_less);

  const int topk = std::min<int>(8, (int)pairs.size());
  std::vector<StructurePair> out(topk > 0 ? topk : 1);
  const int written = findNearestStructurePairsParallel(
      seed, mc, structureType, gx0, gz0, gx1, gz1, origin.x, origin.z,
      topk > 0 ? out.data() : nullptr, topk, 0, STRUCTURE_SEARCH_REQUIRE_VIABLE,
      nullptr);
  if (written != topk)
    fail(mc, structureType, "pair count mismatch");
  for (int i = 0; i < written; i++) {
    if (out[i].first.x != pairs[i].first.x ||
        out[i].first.z != pairs[i].first.z ||
        out[i].second.x != pairs[i].second.x ||
        out[i].second.z != pairs[i].second.z ||
        out[i].firstGrid.x != pairs[i].firstGrid.x ||
        out[i].firstGrid.z != pairs[i].firstGrid.z ||
        out[i].secondGrid.x != pairs[i].secondGrid.x ||
        out[i].secondGrid.z != pairs[i].secondGrid.z ||
        out[i].distance2 != pairs[i].distance2)
      fail(mc, structureType, "pair mismatch");
  }
}

void check_pair_large_cap_case(int mc, std::uint64_t seed, int structureType,
                               int radius, int maxPairDistance) {
  const int gx0 = -radius;
  const int gz0 = -radius;
  const int gx1 = radius;
  const int gz1 = radius;
  const Pos origin{radius * 5, -radius * 7};
  constexpr int topk = 8;
  std::vector<StructurePair> uncapped(topk);
  std::vector<StructurePair> capped(topk);
  const int baseCount = findNearestStructurePairsParallel(
      seed, mc, structureType, gx0, gz0, gx1, gz1, origin.x, origin.z,
      uncapped.data(), topk, 0, STRUCTURE_SEARCH_REQUIRE_VIABLE, nullptr);
  const int capCount = findNearestStructurePairsParallel(
      seed, mc, structureType, gx0, gz0, gx1, gz1, origin.x, origin.z,
      capped.data(), topk, maxPairDistance, STRUCTURE_SEARCH_REQUIRE_VIABLE,
      nullptr);
  if (capCount != baseCount)
    fail(mc, structureType, "large-cap pair count mismatch");
  for (int i = 0; i < baseCount; i++) {
    if (capped[i].first.x != uncapped[i].first.x ||
        capped[i].first.z != uncapped[i].first.z ||
        capped[i].second.x != uncapped[i].second.x ||
        capped[i].second.z != uncapped[i].second.z ||
        capped[i].firstGrid.x != uncapped[i].firstGrid.x ||
        capped[i].firstGrid.z != uncapped[i].firstGrid.z ||
        capped[i].secondGrid.x != uncapped[i].secondGrid.x ||
        capped[i].secondGrid.z != uncapped[i].secondGrid.z ||
        capped[i].distance2 != uncapped[i].distance2)
      fail(mc, structureType, "large-cap pair mismatch");
  }
}

void check_quad_case(int mc, std::uint64_t seed, int structureType,
                     int radius) {
  const int gx0 = -radius;
  const int gz0 = -radius;
  const int gx1 = radius;
  const int gz1 = radius;
  const auto brute =
      brute_scan(mc, seed, structureType, gx0, gz0, gx1, gz1, true);

  std::vector<BruteQuad> quads;
  for (size_t i = 0; i < brute.size(); i++) {
    for (size_t j = i + 1; j < brute.size(); j++) {
      for (size_t k = j + 1; k < brute.size(); k++) {
        for (size_t l = k + 1; l < brute.size(); l++)
          quads.push_back(make_quad(brute[i], brute[j], brute[k], brute[l]));
      }
    }
  }
  std::sort(quads.begin(), quads.end(), quad_less);

  const int topk = std::min<int>(8, (int)quads.size());
  std::vector<StructureQuad> out(topk > 0 ? topk : 1);
  const int written = findNearestStructureQuadsParallel(
      seed, mc, structureType, gx0, gz0, gx1, gz1,
      topk > 0 ? out.data() : nullptr, topk, STRUCTURE_SEARCH_REQUIRE_VIABLE,
      nullptr);
  if (written != topk)
    fail(mc, structureType, "quad count mismatch");
  for (int i = 0; i < written; i++) {
    const auto &want = quads[i];
    const auto &got = out[i];
    if (got.distance1 != want.distance1 || got.spanX != want.spanX ||
        got.spanZ != want.spanZ || got.first.x != want.points[0].pos.x ||
        got.first.z != want.points[0].pos.z ||
        got.second.x != want.points[1].pos.x ||
        got.second.z != want.points[1].pos.z ||
        got.third.x != want.points[2].pos.x ||
        got.third.z != want.points[2].pos.z ||
        got.fourth.x != want.points[3].pos.x ||
        got.fourth.z != want.points[3].pos.z ||
        got.firstGrid.x != want.points[0].grid.x ||
        got.firstGrid.z != want.points[0].grid.z ||
        got.secondGrid.x != want.points[1].grid.x ||
        got.secondGrid.z != want.points[1].grid.z ||
        got.thirdGrid.x != want.points[2].grid.x ||
        got.thirdGrid.z != want.points[2].grid.z ||
        got.fourthGrid.x != want.points[3].grid.x ||
        got.fourthGrid.z != want.points[3].grid.z)
      fail(mc, structureType, "quad mismatch");
  }
}

auto compatibility_radius(const StructureConfig &conf) -> int {
  return conf.regionSize > 1 ? 3 : 2;
}

TEST(StructureSearchTest, CompatibilitySweep) {
  constexpr std::uint64_t compatibilitySeed = UINT64_C(0x123456789abcdef);
  for (int mc = MC_B1_8; mc <= MC_NEWEST; mc++) {
    for (int structureType = Feature; structureType < FEATURE_NUM;
         structureType++) {
      StructureConfig conf{};
      if (!getStructureConfig(structureType, mc, &conf))
        continue;
      const int radius = compatibility_radius(conf);
      check_scan_case(mc, compatibilitySeed, structureType, radius);
      check_pair_case(mc, compatibilitySeed, structureType, radius);
      check_quad_case(mc, compatibilitySeed, structureType, radius);
    }
  }
}

TEST(StructureSearchTest, ExpandedScanSeeds) {
  constexpr std::array<int, 4> versions = {
      MC_1_12,
      MC_1_16_1,
      MC_1_18,
      MC_1_21_3,
  };
  constexpr std::array<std::uint64_t, 2> seeds = {
      1ULL,
      UINT64_C(0x123456789abcdef),
  };
  for (int mc : versions) {
    for (int structureType = Feature; structureType < FEATURE_NUM;
         structureType++) {
      StructureConfig conf{};
      if (!getStructureConfig(structureType, mc, &conf))
        continue;
      const int radius = conf.regionSize > 1 ? 6 : 24;
      for (std::uint64_t seed : seeds)
        check_scan_case(mc, seed, structureType, radius);
    }
  }
}

TEST(StructureSearchTest, PairQueries) {
  constexpr std::array<std::pair<int, int>, 9> pairCases = {{
      {Monument, 6},
      {Village, 6},
      {Mansion, 5},
      {Outpost, 6},
      {Fortress, 6},
      {Bastion, 6},
      {Treasure, 24},
      {Mineshaft, 24},
      {Trial_Chambers, 6},
  }};
  for (const auto &[structureType, radius] : pairCases) {
    check_pair_case(MC_1_21_3, UINT64_C(0x123456789abcdef), structureType,
                    radius);
  }
  check_pair_case(MC_1_16_1, UINT64_C(0x123456789abcdef), Fortress, 6);
  check_pair_case(MC_1_18, UINT64_C(0x123456789abcdef), Monument, 6);
  check_pair_large_cap_case(MC_1_21_3, UINT64_C(0x123456789abcdef), Monument,
                            96, 10000000);
}

TEST(StructureSearchTest, QuadQueries) {
  constexpr std::array<std::pair<int, int>, 8> quadCases = {{
      {Monument, 5},
      {Village, 5},
      {Mansion, 5},
      {Outpost, 6},
      {Fortress, 6},
      {Treasure, 24},
      {Mineshaft, 24},
      {Trial_Chambers, 5},
  }};
  for (const auto &[structureType, radius] : quadCases)
    check_quad_case(MC_1_21_3, UINT64_C(0x123456789abcdef), structureType,
                    radius);
  check_quad_case(MC_1_16_1, UINT64_C(0x123456789abcdef), Fortress, 6);
  check_quad_case(MC_1_18, UINT64_C(0x123456789abcdef), Monument, 5);
}

} // namespace
