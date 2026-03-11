#include "gtest/gtest.h"
#include "finders.h"
#include "generator.h"
#include "util.h"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>

namespace cubiomes::route_detail {

struct Hit {
  int biome;
  Pos chunk;
  Pos3 pos;
  std::uint64_t fromStart;
  int ring;
  int anchor;
};

struct Scan {
  Pos spawn{};
  Pos3 start{};
  int mc = MC_UNDEF;
  std::uint64_t seed = 0;
  int scx = 0;
  int scz = 0;
  int maxRad = 0;
  bool fullSweep = false;
  bool surfY = false;
  bool requireSolid = false;
  std::uint8_t surfProbeMode = 0;
  std::array<std::uint8_t, 256> need{};
  std::array<int, 256> near{};
  std::array<std::vector<Hit>, 256> hits;
  std::vector<int> ids;
  std::vector<int> ys;
  std::vector<Pos3> anchors;
  int chunks = 0;
  int solid = 0;
};

void trimHits(const Scan &sc, std::vector<Hit> *dst);

} // namespace cubiomes::route_detail

namespace {

constexpr int kModelMinCover = 4;
constexpr int kModelMinCenter = 2;

struct Hit {
  int biome;
  Pos chunk;
  Pos3 pos;
};

int fdiv(int a, int b) {
  const int q = a / b;
  const int r = a % b;
  return r < 0 ? q - 1 : q;
}

auto dist3(const Pos3 &a, const Pos3 &b) -> std::uint64_t {
  const double dx = (double)a.x - b.x;
  const double dy = (double)a.y - b.y;
  const double dz = (double)a.z - b.z;
  return (std::uint64_t)std::llround(std::sqrt(dx * dx + dy * dy + dz * dz));
}

auto make_ys(int mc) -> std::vector<int> {
  if (mc < MC_1_18)
    return {64};

  std::vector<int> ys;
  ys.reserve(96);
  for (int y = -64; y <= 316; y += 4)
    ys.push_back(y);
  return ys;
}

auto chunk_pos(int cx, int cz, int y) -> Pos3 {
  return {cx * 16 + 8, y, cz * 16 + 8};
}

auto is_under_biome(int id) -> bool;
void validate_steps(int mc, std::uint64_t seed, const std::vector<int> &pick,
                    const std::vector<BiomeRouteStep> &steps,
                    bool require_solid);

[[noreturn]] void fail(int mc, const char *msg, std::uint64_t seed = 0) {
  char buf[256];
  if (seed != 0) {
    std::snprintf(buf, sizeof(buf), "biome_route_test failed: %s mc=%s seed=%" PRIu64,
                  msg, mc2str(mc), seed);
  } else {
    std::snprintf(buf, sizeof(buf), "biome_route_test failed: %s mc=%s", msg,
                  mc2str(mc));
  }
  throw std::runtime_error(buf);
}

auto solid_chunk(Generator *g, int biome, int cx, int cz, int y,
                 std::vector<int> *buf) -> bool {
  const size_t n = getMinCacheSize(g, 1, 16, 1, 16);
  if (n == 0)
    return false;
  if (buf->size() < n)
    buf->resize(n);

  const Range r = {1, cx * 16, cz * 16, 16, 16, y, 1};
  if (genBiomes(g, buf->data(), r) != 0)
    return false;
  for (int i = 0; i < 16 * 16; i++) {
    if ((*buf)[i] != biome)
      return false;
  }
  return true;
}

auto modeled_chunk(Generator *g, int biome, int cx, int cz, int y,
                   std::vector<int> *buf) -> bool {
  const size_t n = getMinCacheSize(g, 4, 4, 1, 4);
  if (n == 0)
    return false;
  if (buf->size() < n)
    buf->resize(n);

  const Range r = {4, cx * 4, cz * 4, 4, 4, fdiv(y, 4), 1};
  if (genBiomes(g, buf->data(), r) != 0)
    return false;

  int cover = 0;
  int center = 0;
  for (int dz = 0; dz < 4; dz++) {
    for (int dx = 0; dx < 4; dx++) {
      if ((*buf)[dz * r.sx + dx] != biome)
        continue;
      cover++;
      if (dx > 0 && dx < 3 && dz > 0 && dz < 3)
        center++;
    }
  }
  return cover >= kModelMinCover || center >= kModelMinCenter;
}

auto scan_hits(int mc, std::uint64_t seed, int max_rad, Pos *spawn_out)
    -> std::array<std::vector<Hit>, 256> {
  std::array<std::vector<Hit>, 256> hits{};
  Generator g{};
  setupGenerator(&g, mc, 0);
  applySeed(&g, DIM_OVERWORLD, seed);

  const Pos spawn = getSpawn(&g);
  if (spawn_out != nullptr)
    *spawn_out = spawn;
  const Pos3 start = {spawn.x, 64, spawn.z};

  const int scx = fdiv(spawn.x, 16);
  const int scz = fdiv(spawn.z, 16);
  const std::vector<int> ys = make_ys(mc);
  std::vector<int> coarse;
  std::vector<int> fine;

  for (int cz = scz - max_rad; cz <= scz + max_rad; cz += 16) {
    for (int cx = scx - max_rad; cx <= scx + max_rad; cx += 16) {
      const int w = std::min(16, scx + max_rad - cx + 1);
      const int h = std::min(16, scz + max_rad - cz + 1);
      if (w <= 0 || h <= 0)
        continue;

      const int sx = w * 4;
      const int sz = h * 4;
      const size_t coarse_n = getMinCacheSize(&g, 4, sx, 1, sz);
      if (coarse_n == 0)
        continue;
      coarse.resize(coarse_n);

      for (int y : ys) {
        const Range r4 = {4, cx * 4, cz * 4, sx, sz, fdiv(y, 4), 1};
        if (genBiomes(&g, coarse.data(), r4) != 0)
          continue;
        for (int lz = 0; lz < h; lz++) {
          for (int lx = 0; lx < w; lx++) {
            const int base = (lz * 4) * r4.sx + lx * 4;
            const int id = coarse[base];
            if (id < 0 || id >= 256 || !biomeExists(mc, id) ||
                !isOverworld(mc, id))
              continue;
            bool same = true;
            for (int dz = 0; dz < 4 && same; dz++) {
              for (int dx = 0; dx < 4; dx++) {
                if (coarse[base + dz * r4.sx + dx] != id) {
                  same = false;
                  break;
                }
              }
            }
            if (!same)
              continue;

            const int hit_cx = cx + lx;
            const int hit_cz = cz + lz;
            if (!solid_chunk(&g, id, hit_cx, hit_cz, y, &fine))
              continue;

            bool keep = true;
            const Pos3 pos = chunk_pos(hit_cx, hit_cz, y);
            const std::uint64_t cur_d = dist3(start, pos);
            for (Hit &cur : hits[id]) {
              if (cur.chunk.x != hit_cx || cur.chunk.z != hit_cz)
                continue;
              if (cur_d < dist3(start, cur.pos))
                cur = {id, {hit_cx, hit_cz}, pos};
              keep = false;
              break;
            }
            if (keep)
              hits[id].push_back({id, {hit_cx, hit_cz}, pos});
          }
        }
      }
    }
  }
  return hits;
}

void sort_hits(Pos spawn, std::array<std::vector<Hit>, 256> *hits) {
  const Pos3 start = {spawn.x, 64, spawn.z};
  for (auto &vec : *hits) {
    std::sort(vec.begin(), vec.end(), [&](const Hit &a, const Hit &b) {
      const std::uint64_t da = dist3(start, a.pos);
      const std::uint64_t db = dist3(start, b.pos);
      if (da != db)
        return da < db;
      if (a.biome != b.biome)
        return a.biome < b.biome;
      if (a.chunk.x != b.chunk.x)
        return a.chunk.x < b.chunk.x;
      if (a.chunk.z != b.chunk.z)
        return a.chunk.z < b.chunk.z;
      return a.pos.y < b.pos.y;
    });
  }
}

auto pick_biomes(Pos spawn, const std::array<std::vector<Hit>, 256> &hits,
                 int need) -> std::vector<int> {
  struct Pick {
    int biome;
    std::uint64_t d;
  };
  const Pos3 start = {spawn.x, 64, spawn.z};
  std::vector<Pick> picks;
  for (int id = 0; id < 256; id++) {
    if (hits[id].empty())
      continue;
    picks.push_back({id, dist3(start, hits[id][0].pos)});
  }
  std::sort(picks.begin(), picks.end(), [](const Pick &a, const Pick &b) {
    if (a.d != b.d)
      return a.d < b.d;
    return a.biome < b.biome;
  });

  std::vector<int> out;
  for (const Pick &pick : picks) {
    out.push_back(pick.biome);
    if ((int)out.size() >= need)
      break;
  }
  return out;
}

auto pick_surface_biomes(Pos spawn,
                         const std::array<std::vector<Hit>, 256> &hits,
                         int need) -> std::vector<int> {
  struct Pick {
    int biome;
    std::uint64_t d;
  };
  const Pos3 start = {spawn.x, 64, spawn.z};
  std::vector<Pick> picks;
  for (int id = 0; id < 256; id++) {
    if (is_under_biome(id) || hits[id].empty())
      continue;
    picks.push_back({id, dist3(start, hits[id][0].pos)});
  }
  std::sort(picks.begin(), picks.end(), [](const Pick &a, const Pick &b) {
    if (a.d != b.d)
      return a.d < b.d;
    return a.biome < b.biome;
  });

  std::vector<int> out;
  for (const Pick &pick : picks) {
    out.push_back(pick.biome);
    if ((int)out.size() >= need)
      break;
  }
  return out;
}

auto exact_dist(Pos spawn, const std::array<std::vector<Hit>, 256> &hits,
                const std::vector<int> &ids) -> std::uint64_t {
  struct Node {
    int bio;
    const Hit *hit;
  };

  const Pos3 start = {spawn.x, 64, spawn.z};
  std::vector<Node> nodes;
  for (size_t bio = 0; bio < ids.size(); bio++) {
    for (const Hit &hit : hits[ids[bio]])
      nodes.push_back({(int)bio, &hit});
  }
  if (nodes.empty())
    return 0;

  const int bcnt = (int)ids.size();
  const int ncnt = (int)nodes.size();
  const int full = (1 << bcnt) - 1;
  const std::uint64_t inf = std::numeric_limits<std::uint64_t>::max() / 4;
  std::vector<std::uint64_t> start_d(ncnt);
  std::vector<std::uint64_t> cost((size_t)ncnt * ncnt);
  for (int i = 0; i < ncnt; i++) {
    start_d[i] = dist3(start, nodes[i].hit->pos);
    for (int j = 0; j < ncnt; j++)
      cost[(size_t)i * ncnt + j] = dist3(nodes[i].hit->pos, nodes[j].hit->pos);
  }

  std::vector<std::uint64_t> dp((size_t)(full + 1) * ncnt, inf);
  for (int i = 0; i < ncnt; i++) {
    const int mask = 1 << nodes[i].bio;
    dp[(size_t)mask * ncnt + i] = start_d[i];
  }

  for (int mask = 1; mask <= full; mask++) {
    for (int i = 0; i < ncnt; i++) {
      const std::uint64_t cur = dp[(size_t)mask * ncnt + i];
      if (cur >= inf)
        continue;
      for (int j = 0; j < ncnt; j++) {
        const int bit = 1 << nodes[j].bio;
        if (mask & bit)
          continue;
        const int next_mask = mask | bit;
        const std::uint64_t next = cur + cost[(size_t)i * ncnt + j];
        auto &slot = dp[(size_t)next_mask * ncnt + j];
        if (next < slot)
          slot = next;
      }
    }
  }

  std::uint64_t best = inf;
  for (int i = 0; i < ncnt; i++)
    best = std::min(best, dp[(size_t)full * ncnt + i]);
  return best;
}

auto make_ban(int mc, const std::vector<int> &keep) -> std::vector<int> {
  std::array<std::uint8_t, 256> want{};
  for (int id : keep)
    want[id] = 1;

  std::vector<int> ban;
  for (int id = 0; id < 256; id++) {
    if (biomeExists(mc, id) && isOverworld(mc, id) && !want[id])
      ban.push_back(id);
  }
  return ban;
}

auto is_under_biome(int id) -> bool {
  switch (id) {
  case dripstone_caves:
  case lush_caves:
  case deep_dark:
    return true;
  default:
    return false;
  }
}

void check_surface_first_case(std::uint64_t seed, int rad) {
  static constexpr int ban_under[] = {dripstone_caves, lush_caves, deep_dark};
  BiomeRouteStats full_stats{};
  const int full_n =
      planBiomeRoute(seed, MC_1_21_3, rad, nullptr, 0, nullptr, 0, &full_stats);
  if (full_n < 0)
    fail(MC_1_21_3, "full route failed", seed);
  std::vector<BiomeRouteStep> full(full_n > 0 ? full_n : 1);
  planBiomeRoute(seed, MC_1_21_3, rad, nullptr, 0, full.data(), full_n,
                 &full_stats);

  BiomeRouteStats surf_stats{};
  const int surf_n = planBiomeRoute(
      seed, MC_1_21_3, rad, ban_under,
      (int)(sizeof(ban_under) / sizeof(ban_under[0])), nullptr, 0, &surf_stats);
  if (surf_n < 0)
    fail(MC_1_21_3, "surface-only route failed", seed);
  std::vector<BiomeRouteStep> surf(surf_n > 0 ? surf_n : 1);
  planBiomeRoute(seed, MC_1_21_3, rad, ban_under,
                 (int)(sizeof(ban_under) / sizeof(ban_under[0])), surf.data(),
                 surf_n, &surf_stats);

  std::vector<BiomeRouteStep> full_surf;
  full_surf.reserve(full.size());
  for (const BiomeRouteStep &step : full) {
    if (!is_under_biome(step.biome))
      full_surf.push_back(step);
  }
  if ((int)full_surf.size() != surf_n)
    fail(MC_1_21_3, "surface route length changed by underground attach", seed);
  for (int i = 0; i < surf_n; i++) {
    const auto &a = full_surf[i];
    const auto &b = surf[i];
    if (a.biome != b.biome || a.chunk.x != b.chunk.x ||
        a.chunk.z != b.chunk.z || a.pos.x != b.pos.x || a.pos.y != b.pos.y ||
        a.pos.z != b.pos.z)
      fail(MC_1_21_3, "surface route order changed by underground attach",
           seed);
  }
}

void check_surface_height_case(std::uint64_t seed, int rad, int need) {
  Pos spawn{};
  auto hits = scan_hits(MC_1_21_3, seed, rad, &spawn);
  sort_hits(spawn, &hits);

  const auto pick = pick_surface_biomes(spawn, hits, need);
  if ((int)pick.size() < need)
    fail(MC_1_21_3, "not enough surface biomes for height case", seed);

  const auto ban = make_ban(MC_1_21_3, pick);
  BiomeRouteStats stats{};
  const int total = planBiomeRoute(seed, MC_1_21_3, rad, ban.data(),
                                   (int)ban.size(), nullptr, 0, &stats);
  if (total != need || stats.biomesWanted != need ||
      stats.biomesFound != need || stats.biomesMissed != 0) {
    std::fprintf(stderr,
                 "surface height mismatch seed=%" PRIu64
                 " total=%d want=%d found=%d miss=%d exact=%d\n",
                 seed, total, stats.biomesWanted, stats.biomesFound,
                 stats.biomesMissed, stats.routeExact);
    fail(MC_1_21_3, "surface height route missed biome", seed);
  }

  std::vector<BiomeRouteStep> out(total);
  const int total2 = planBiomeRoute(seed, MC_1_21_3, rad, ban.data(),
                                    (int)ban.size(), out.data(), total, &stats);
  if (total2 != total)
    fail(MC_1_21_3, "surface height route count mismatch", seed);
  validate_steps(MC_1_21_3, seed, pick, out, false);
}

void check_seed0_full_coverage_case() {
  BiomeRouteStats stats{};
  const int total =
      planBiomeRoute(0, MC_1_21_3, 600, nullptr, 0, nullptr, 0, &stats);
  if (total != stats.biomesWanted || stats.biomesFound != stats.biomesWanted ||
      stats.biomesMissed != 0) {
    std::fprintf(stderr,
                 "seed0 coverage mismatch total=%d want=%d found=%d miss=%d "
                 "exact=%d dist=%" PRIu64 "\n",
                 total, stats.biomesWanted, stats.biomesFound,
                 stats.biomesMissed, stats.routeExact, stats.totalDist);
    fail(MC_1_21_3, "seed0 route missed biomes", 0);
  }
}

void validate_steps(int mc, std::uint64_t seed, const std::vector<int> &pick,
                    const std::vector<BiomeRouteStep> &steps,
                    bool require_solid) {
  Generator g{};
  setupGenerator(&g, mc, 0);
  applySeed(&g, DIM_OVERWORLD, seed);
  std::vector<int> buf;
  std::array<std::uint8_t, 256> seen{};
  for (const BiomeRouteStep &step : steps) {
    if (std::find(pick.begin(), pick.end(), step.biome) == pick.end())
      fail(mc, "unexpected biome in route", seed);
    if (seen[step.biome])
      fail(mc, "duplicate biome in route", seed);
    seen[step.biome] = 1;
    const bool ok = require_solid
                        ? solid_chunk(&g, step.biome, step.chunk.x,
                                      step.chunk.z, step.pos.y, &buf)
                        : modeled_chunk(&g, step.biome, step.chunk.x,
                                        step.chunk.z, step.pos.y, &buf);
    if (!ok)
      fail(mc,
           require_solid ? "route step chunk not solid biome"
                         : "route step chunk not modeled biome",
           seed);
  }
}

void check_exact_case(int mc, std::uint64_t seed, int rad, int need) {
  Pos spawn{};
  auto hits = scan_hits(mc, seed, rad, &spawn);
  sort_hits(spawn, &hits);

  const auto pick = pick_biomes(spawn, hits, need);
  if ((int)pick.size() < need)
    fail(mc, "not enough solid biomes for exact case", seed);

  const auto ban = make_ban(mc, pick);
  const std::uint64_t best = exact_dist(spawn, hits, pick);
  if (best == 0)
    fail(mc, "exact solver found no route", seed);
  int node_cnt = 0;
  for (int id : pick)
    node_cnt += (int)hits[id].size();
  const std::uint64_t work =
      (std::uint64_t(1) << pick.size()) * (std::uint64_t)node_cnt * node_cnt;

  BiomeRouteStats stats{};
  const int total = planBiomeRoute(seed, mc, rad, ban.data(), (int)ban.size(),
                                   nullptr, 0, &stats);
  if (total != need || stats.biomesWanted != need ||
      stats.biomesFound != need || stats.biomesMissed != 0 ||
      stats.routeExact != 1 || stats.totalDist != best) {
    std::fprintf(stderr,
                 "exact mismatch mc=%s seed=%" PRIu64
                 " total=%d want=%d found=%d "
                 "miss=%d exact=%d got=%" PRIu64 " best=%" PRIu64
                 " nodes=%d work=%" PRIu64 "\n",
                 mc2str(mc), seed, total, stats.biomesWanted, stats.biomesFound,
                 stats.biomesMissed, stats.routeExact, stats.totalDist, best,
                 node_cnt, work);
    fail(mc, "exact route stats mismatch", seed);
  }

  std::vector<BiomeRouteStep> out(total);
  const int total2 = planBiomeRoute(seed, mc, rad, ban.data(), (int)ban.size(),
                                    out.data(), total, &stats);
  if (total2 != total)
    fail(mc, "exact route count mismatch", seed);
  validate_steps(mc, seed, pick, out, true);
}

auto route_detail_hit_less(const cubiomes::route_detail::Hit &a,
                           const cubiomes::route_detail::Hit &b) -> bool {
  if (a.fromStart != b.fromStart)
    return a.fromStart < b.fromStart;
  if (a.chunk.x != b.chunk.x)
    return a.chunk.x < b.chunk.x;
  if (a.chunk.z != b.chunk.z)
    return a.chunk.z < b.chunk.z;
  if (a.pos.y != b.pos.y)
    return a.pos.y < b.pos.y;
  return a.biome < b.biome;
}

auto route_detail_bucket(const cubiomes::route_detail::Scan &sc,
                         const cubiomes::route_detail::Hit &hit) -> Pos {
  const int span = std::clamp(sc.maxRad / 8, 4, 64);
  return {fdiv(hit.chunk.x - sc.scx, span), fdiv(hit.chunk.z - sc.scz, span)};
}

void check_spread_trim_case() {
  cubiomes::route_detail::Scan sc{};
  sc.scx = 0;
  sc.scz = 0;
  sc.maxRad = 128;
  std::vector<cubiomes::route_detail::Hit> hits;
  hits.reserve(19);
  for (int i = 0; i < 16; i++) {
    const int cx = i & 3;
    const int cz = (i >> 2) * 3;
    hits.push_back({plains,
                    {cx, cz},
                    {cx * 16 + 8, 64, cz * 16 + 8},
                    UINT64_C(100) + i,
                    0,
                    -1});
  }
  hits.push_back({desert, {32, 0}, {32 * 16 + 8, 64, 8}, 240, 0, -1});
  hits.push_back({forest, {-32, 0}, {-32 * 16 + 8, 64, 8}, 260, 0, -1});
  hits.push_back({savanna, {0, 32}, {8, 64, 32 * 16 + 8}, 280, 0, -1});
  std::sort(hits.begin(), hits.end(), route_detail_hit_less);
  cubiomes::route_detail::trimHits(sc, &hits);
  if ((int)hits.size() != 16)
    fail(MC_1_21_3, "spread trim size mismatch");

  std::vector<Pos> buckets;
  for (const auto &hit : hits) {
    const Pos bucket = route_detail_bucket(sc, hit);
    if (std::find_if(buckets.begin(), buckets.end(), [&](Pos cur) {
          return cur.x == bucket.x && cur.z == bucket.z;
        }) == buckets.end()) {
      buckets.push_back(bucket);
    }
  }
  if ((int)buckets.size() < 4)
    fail(MC_1_21_3, "spread trim lost distant buckets");
}

void check_smoke_all_versions(std::uint64_t seed) {
  for (int mc = MC_B1_8; mc <= MC_NEWEST; mc++) {
    BiomeRouteStats stats{};
    const int total =
        planBiomeRoute(seed, mc, 4, nullptr, 0, nullptr, 0, &stats);
    if (total < 0 || stats.biomesWanted < stats.biomesFound ||
        stats.biomesMissed < 0)
      fail(mc, "smoke route failed", seed);
  }
}

TEST(BiomeRouteTest, SpreadTrim) { check_spread_trim_case(); }

TEST(BiomeRouteTest, SmokeAllVersions) {
  check_smoke_all_versions(UINT64_C(0x123456789abcdef));
}

TEST(BiomeRouteTest, ExactRoutes) {
  check_exact_case(MC_1_12, UINT64_C(0x123456789abcdef), 20, 4);
  check_exact_case(MC_1_21_3, UINT64_C(0x123456789abcdef), 20, 4);
}

TEST(BiomeRouteTest, SurfaceRouting) {
  check_surface_first_case(UINT64_C(0x123456789abcdef), 32);
  check_surface_height_case(UINT64_C(0x123456789abcdef), 32, 13);
}

TEST(BiomeRouteTest, Seed0Coverage) { check_seed0_full_coverage_case(); }

} // namespace
