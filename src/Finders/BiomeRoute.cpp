#include "biomenoise.h"
#include "finders.h"
#include "generator.h"
#include "simd.h"
#include "util.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>
#include <thread>
#include <vector>

namespace cubiomes::route_detail {

constexpr int kTile = 16;
constexpr int kNearCand = 8;
constexpr int kSpreadCand = 8;
constexpr int kCand = kNearCand + kSpreadCand;
constexpr int kExactBio = 12;
constexpr int kStartY = 64;
constexpr int kCoarseScale = 4;
constexpr int kUnderRad = 8;
constexpr int kSurfPad = 16;
constexpr int kSpreadCellMin = 4;
constexpr int kSpreadCellMax = 64;
constexpr int kModelMinCover = 4;
constexpr int kModelMinCenter = 2;
constexpr int kModelMainHits = 2;
constexpr int kModelAnchoredHits = 1;
constexpr int kSurfBucketStep = 16;
constexpr int kAnchoredSurfBucketStep = 8;
constexpr std::array<int, 1> kSurfProbeOffsets{0};
constexpr std::array<int, 3> kAnchoredSurfProbeOffsets{0, -8, 8};
enum SurfProbeMode : std::uint8_t {
  kSurfProbeAuto = 0,
  kSurfProbeCoarse = 1,
  kSurfProbePrecise = 2,
};

struct Hit {
  int biome;
  Pos chunk;
  Pos3 pos;
  std::uint64_t fromStart;
  int ring;
  int anchor;
};

struct Route {
  std::vector<BiomeRouteStep> steps;
  std::uint64_t totalDist = 0;
  bool exact = false;
};

struct Tile {
  int cx0;
  int cz0;
  int w;
  int h;
};

struct NeedSet {
  std::array<std::uint8_t, 256> surf{};
  std::array<std::uint8_t, 256> mount{};
  std::array<std::uint8_t, 256> under{};
  std::vector<int> surfIds;
  std::vector<int> mountIds;
  std::vector<int> underIds;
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
  std::uint8_t surfProbeMode = kSurfProbeAuto;
  std::array<std::uint8_t, 256> need{};
  std::array<int, 256> near{};
  std::array<std::vector<Hit>, 256> hits;
  std::vector<int> ids;
  std::vector<int> ys;
  std::vector<Pos3> anchors;
  int chunks = 0;
  int solid = 0;
};

struct LocalScan {
  Generator g{};
  SurfaceNoise sn{};
  std::array<int, 256> near{};
  std::array<std::vector<Hit>, 256> hits;
  std::vector<int> coarse;
  std::vector<int> fine;
  std::vector<float> surf;
  int chunks = 0;
  int solid = 0;
};

struct Node {
  int bio;
  const Hit *hit;
};

struct TileSpan {
  int tx;
  int tz;
  int cx0;
  int cz0;
  int cx1;
  int cz1;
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

auto chunkPos(int cx, int cz, int y) -> Pos3 {
  return {cx * 16 + 8, y, cz * 16 + 8};
}

auto ringOf(const Scan &sc, int cx, int cz) -> int {
  return std::max(std::abs(cx - sc.scx), std::abs(cz - sc.scz));
}

auto makeYs(int mc) -> std::vector<int> {
  if (mc < MC_1_18)
    return {kStartY};

  std::vector<int> ys;
  ys.reserve(96);
  for (int y = -64; y <= 316; y += 4)
    ys.push_back(y);
  return ys;
}

auto alignDown4(int y) -> int { return fdiv(y, 4) * 4; }

auto alignUp4(int y) -> int {
  const int down = alignDown4(y);
  return down < y ? down + 4 : down;
}

auto alignDownStep(int y, int step) -> int { return fdiv(y, step) * step; }

auto surfaceBucketY(const Scan &sc, int y) -> int {
  int step = kSurfBucketStep;
  if (sc.surfProbeMode == kSurfProbePrecise) {
    step = kAnchoredSurfBucketStep;
  } else if (sc.surfProbeMode == kSurfProbeAuto && !sc.anchors.empty()) {
    step = kAnchoredSurfBucketStep;
  }
  return std::clamp(alignDownStep(y, step), -64, 316);
}

auto isUnderBiome(int mc, int id) -> bool {
  switch (id) {
  case dripstone_caves:
  case lush_caves:
    return mc >= MC_1_18;
  case deep_dark:
    return mc >= MC_1_19_2;
  default:
    return false;
  }
}

auto isMountainBiome(int mc, int id) -> bool {
  if (mc < MC_1_18)
    return false;
  switch (id) {
  case mountains:
  case mountain_edge:
  case wooded_mountains:
  case gravelly_mountains:
  case modified_gravelly_mountains:
  case meadow:
  case grove:
  case snowy_slopes:
  case jagged_peaks:
  case frozen_peaks:
  case stony_peaks:
  case cherry_grove:
    return true;
  default:
    return false;
  }
}

auto loadNeed(int mc, const int *ban, int banLen, NeedSet *set) -> bool {
  if (set == nullptr || mc <= MC_UNDEF || mc > MC_NEWEST || banLen < 0 ||
      (banLen > 0 && ban == nullptr))
    return false;

  std::array<std::uint8_t, 256> blocked{};
  blocked.fill(0);
  for (int i = 0; i < banLen; i++) {
    if (ban[i] < 0 || ban[i] >= 256)
      return false;
    blocked[ban[i]] = 1;
  }

  set->surf.fill(0);
  set->mount.fill(0);
  set->under.fill(0);
  set->surfIds.clear();
  set->mountIds.clear();
  set->underIds.clear();
  for (int id = 0; id < 256; id++) {
    if (blocked[id] || !biomeExists(mc, id) || !isOverworld(mc, id))
      continue;
    if (isUnderBiome(mc, id)) {
      set->under[id] = 1;
      set->underIds.push_back(id);
    } else if (isMountainBiome(mc, id)) {
      set->mount[id] = 1;
      set->mountIds.push_back(id);
    } else {
      set->surf[id] = 1;
      set->surfIds.push_back(id);
    }
  }
  return true;
}

auto wantCount(const NeedSet &set) -> int {
  return (int)set.surfIds.size() + (int)set.mountIds.size() +
         (int)set.underIds.size();
}

void makeAllNeed(const NeedSet &set, std::array<std::uint8_t, 256> *need,
                 std::vector<int> *ids) {
  need->fill(0);
  ids->clear();
  ids->reserve(set.surfIds.size() + set.mountIds.size() + set.underIds.size());
  for (int id : set.surfIds) {
    (*need)[id] = 1;
    ids->push_back(id);
  }
  for (int id : set.mountIds) {
    (*need)[id] = 1;
    ids->push_back(id);
  }
  for (int id : set.underIds) {
    (*need)[id] = 1;
    ids->push_back(id);
  }
}

void initScan(Scan *sc, int mc, std::uint64_t seed, Pos spawn, int maxRad,
              const std::array<std::uint8_t, 256> &need,
              const std::vector<int> &ids, bool fullSweep, bool surfY,
              bool requireSolid = false,
              std::uint8_t surfProbeMode = kSurfProbeAuto,
              const std::vector<Pos3> *anchors = nullptr) {
  sc->spawn = spawn;
  sc->start = {spawn.x, kStartY, spawn.z};
  sc->mc = mc;
  sc->seed = seed;
  sc->scx = fdiv(spawn.x, 16);
  sc->scz = fdiv(spawn.z, 16);
  sc->maxRad = maxRad;
  sc->fullSweep = fullSweep;
  sc->surfY = surfY;
  sc->requireSolid = requireSolid;
  sc->surfProbeMode = surfProbeMode;
  sc->need = need;
  sc->near.fill(std::numeric_limits<int>::max());
  sc->ids = ids;
  sc->ys = makeYs(mc);
  sc->anchors.clear();
  if (anchors != nullptr)
    sc->anchors = *anchors;
  sc->chunks = 0;
  sc->solid = 0;
  for (int id = 0; id < 256; id++)
    sc->hits[id].clear();
}

auto hitLess(const Hit &a, const Hit &b) -> bool {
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

auto candidateCap(const Scan &sc) -> int {
  if (sc.fullSweep)
    return 0;
  return sc.anchors.empty() ? kCand : kNearCand;
}

auto useSpreadPool(const Scan &sc) -> bool {
  return !sc.fullSweep && sc.anchors.empty();
}

auto spreadCellSpan(const Scan &sc) -> int {
  if (!useSpreadPool(sc))
    return kSpreadCellMin;
  return std::clamp(sc.maxRad / 8, kSpreadCellMin, kSpreadCellMax);
}

auto spreadBucket(const Scan &sc, const Hit &hit) -> Pos {
  const int span = spreadCellSpan(sc);
  return {fdiv(hit.chunk.x - sc.scx, span), fdiv(hit.chunk.z - sc.scz, span)};
}

auto sameSpreadBucket(const Scan &sc, const Hit &a, const Hit &b) -> bool {
  const Pos ab = spreadBucket(sc, a);
  const Pos bb = spreadBucket(sc, b);
  return ab.x == bb.x && ab.z == bb.z;
}

void sortHits(std::vector<Hit> *dst) {
  std::sort(dst->begin(), dst->end(),
            [](const Hit &a, const Hit &b) { return hitLess(a, b); });
}

auto saturatingAdd(std::uint64_t a, std::uint64_t b) -> std::uint64_t {
  const std::uint64_t limit = std::numeric_limits<std::uint64_t>::max();
  return a > limit - b ? limit : a + b;
}

void trimHits(const Scan &sc, std::vector<Hit> *dst) {
  const int cap = candidateCap(sc);
  if (cap <= 0 || (int)dst->size() <= cap)
    return;
  if (!useSpreadPool(sc)) {
    dst->resize(cap);
    return;
  }

  const int nearN = std::min<int>(kNearCand, (int)dst->size());
  std::vector<std::uint8_t> keep(dst->size(), 0);
  int kept = 0;
  for (int i = 0; i < nearN; i++) {
    keep[i] = 1;
    kept++;
  }

  for (int i = nearN; i < (int)dst->size() && kept < cap; i++) {
    bool seen = false;
    for (int j = 0; j < i; j++) {
      if (!keep[j])
        continue;
      if (sameSpreadBucket(sc, (*dst)[i], (*dst)[j])) {
        seen = true;
        break;
      }
    }
    if (seen)
      continue;
    keep[i] = 1;
    kept++;
  }

  for (int i = nearN; i < (int)dst->size() && kept < cap; i++) {
    if (keep[i])
      continue;
    keep[i] = 1;
    kept++;
  }

  std::vector<Hit> picked;
  picked.reserve(cap);
  for (int i = 0; i < (int)dst->size(); i++) {
    if (keep[i])
      picked.push_back((*dst)[i]);
  }
  dst->swap(picked);
}

auto addHit(const Scan &sc, std::vector<Hit> *dst, const Hit &hit) -> bool {
  for (std::size_t i = 0; i < dst->size(); i++) {
    Hit &cur = (*dst)[i];
    if (cur.chunk.x != hit.chunk.x || cur.chunk.z != hit.chunk.z)
      continue;
    if (!hitLess(hit, cur))
      return false;
    dst->erase(dst->begin() + (int)i);
    break;
  }

  auto it = dst->begin();
  while (it != dst->end() && hitLess(*it, hit))
    ++it;
  dst->insert(it, hit);
  trimHits(sc, dst);
  return true;
}

auto rowEq4(const int *row, int id) -> bool {
  return row[0] == id && row[1] == id && row[2] == id && row[3] == id;
}

auto coarseOk(const int *slice, int sx, int base, int id) -> bool {
  const int *row0 = slice + base;
  const int *row1 = row0 + sx;
  const int *row2 = row1 + sx;
  const int *row3 = row2 + sx;
  return rowEq4(row0, id) && rowEq4(row1, id) && rowEq4(row2, id) &&
         rowEq4(row3, id);
}

struct ChunkModelHit {
  int biome;
  int cover;
  int center;
};

auto chunkModelHitLess(const ChunkModelHit &a, const ChunkModelHit &b) -> bool {
  if (a.cover != b.cover)
    return a.cover > b.cover;
  if (a.center != b.center)
    return a.center > b.center;
  return a.biome < b.biome;
}

auto modelHitCap(const Scan &sc) -> int {
  return sc.anchors.empty() ? kModelMainHits : kModelAnchoredHits;
}

auto collectChunkModelHits(const Scan &sc, const int *slice, int sx, int base,
                           ChunkModelHit *out, int cap) -> int {
  std::array<ChunkModelHit, 16> picks{};
  int count = 0;
  for (int dz = 0; dz < kCoarseScale; dz++) {
    const int *row = slice + base + dz * sx;
    for (int dx = 0; dx < kCoarseScale; dx++) {
      const int id = row[dx];
      if (id < 0 || id >= 256 || !sc.need[id])
        continue;

      int idx = -1;
      for (int i = 0; i < count; i++) {
        if (picks[i].biome == id) {
          idx = i;
          break;
        }
      }
      if (idx < 0) {
        idx = count++;
        picks[idx] = {id, 0, 0};
      }
      picks[idx].cover++;
      if (dx > 0 && dx + 1 < kCoarseScale && dz > 0 && dz + 1 < kCoarseScale)
        picks[idx].center++;
    }
  }

  int outCount = 0;
  for (int i = 0; i < count; i++) {
    const ChunkModelHit cur = picks[i];
    if (cur.cover < kModelMinCover && cur.center < kModelMinCenter)
      continue;

    int idx = -1;
    if (outCount < cap) {
      out[outCount++] = cur;
      idx = outCount - 1;
    } else if (chunkModelHitLess(cur, out[cap - 1])) {
      out[cap - 1] = cur;
      idx = cap - 1;
    } else {
      continue;
    }

    while (idx > 0 && chunkModelHitLess(out[idx], out[idx - 1])) {
      std::swap(out[idx], out[idx - 1]);
      idx--;
    }
  }
  return outCount;
}

auto scorePos(const Scan &sc, const Pos3 &pos, int *anchor) -> std::uint64_t {
  if (sc.anchors.empty()) {
    if (anchor != nullptr)
      *anchor = -1;
    return dist3(sc.start, pos);
  }

  int bestIdx = 0;
  std::uint64_t best = std::numeric_limits<std::uint64_t>::max();
  for (std::size_t i = 0; i < sc.anchors.size(); i++) {
    const std::uint64_t cur = dist3(sc.anchors[i], pos);
    if (cur < best) {
      best = cur;
      bestIdx = (int)i;
    }
  }
  if (anchor != nullptr)
    *anchor = bestIdx;
  return best;
}

auto chunkOk(const Generator *g,
             const cubiomes::simd_detail::SimdDispatch &simd, int biome, int cx,
             int cz, int y, std::vector<int> *buf) -> bool {
  const size_t n = getMinCacheSize(g, 1, 16, 1, 16);
  if (n == 0)
    return false;
  if (buf->size() < n)
    buf->resize(n);

  const Range r = {1, cx * 16, cz * 16, 16, 16, y, 1};
  if (genBiomes(g, buf->data(), r) != 0)
    return false;
  return simd.allEq32(buf->data(), 16 * 16, biome);
}

auto allFound(const Scan &sc) -> bool {
  for (int id : sc.ids) {
    if (sc.hits[id].empty())
      return false;
  }
  return true;
}

auto allFull(const Scan &sc) -> bool {
  const int cap = candidateCap(sc);
  if (cap <= 0)
    return false;
  for (int id : sc.ids) {
    if ((int)sc.hits[id].size() < cap)
      return false;
  }
  return true;
}

auto goalRad(const Scan &sc) -> int {
  int rad = 0;
  for (int id : sc.ids) {
    if (sc.near[id] == std::numeric_limits<int>::max())
      return std::numeric_limits<int>::max();
    rad = std::max(rad, sc.near[id]);
  }
  return rad;
}

void initLocal(const Scan &sc, LocalScan *local) {
  local->near.fill(std::numeric_limits<int>::max());
  for (auto &vec : local->hits)
    vec.clear();
  local->coarse.clear();
  local->fine.clear();
  local->surf.clear();
  local->chunks = 0;
  local->solid = 0;
  setupGenerator(&local->g, sc.mc, 0);
  applySeed(&local->g, DIM_OVERWORLD, sc.seed);
  if (sc.surfY)
    initSurfaceNoise(&local->sn, DIM_OVERWORLD, sc.seed);
  if (!sc.fullSweep) {
    const int cap = candidateCap(sc);
    for (int id : sc.ids)
      local->hits[id].reserve(cap);
  }
}

auto makeBaseCut(const Scan &sc) -> std::array<std::uint64_t, 256> {
  std::array<std::uint64_t, 256> cut{};
  cut.fill(std::numeric_limits<std::uint64_t>::max());
  if (sc.fullSweep)
    return cut;
  const int cap = candidateCap(sc);
  const std::uint64_t slack =
      useSpreadPool(sc) ? (std::uint64_t)spreadCellSpan(sc) * 16U * 4U : 0;
  for (int id : sc.ids) {
    if ((int)sc.hits[id].size() >= cap)
      cut[id] = saturatingAdd(sc.hits[id].back().fromStart, slack);
  }
  return cut;
}

auto curCut(const Scan &sc, const std::vector<Hit> &hits, std::uint64_t base)
    -> std::uint64_t {
  const int cap = candidateCap(sc);
  if ((int)hits.size() < cap)
    return base;
  const std::uint64_t slack =
      useSpreadPool(sc) ? (std::uint64_t)spreadCellSpan(sc) * 16U * 4U : 0;
  return std::min(base, saturatingAdd(hits.back().fromStart, slack));
}

void buildTileYs(const Scan &sc, LocalScan *local, const Tile &tile, int sx,
                 int sz, std::vector<int> *ys) {
  if (!sc.surfY || sc.mc < MC_1_18) {
    *ys = sc.ys;
    return;
  }

  const size_t n = (size_t)sx * sz;
  if (local->surf.size() < n)
    local->surf.resize(n);
  if (mapApproxHeight(local->surf.data(), nullptr, &local->g, &local->sn,
                      tile.cx0 * kCoarseScale, tile.cz0 * kCoarseScale, sx,
                      sz) != 0) {
    *ys = sc.ys;
    return;
  }

  float lo = std::numeric_limits<float>::infinity();
  float hi = -std::numeric_limits<float>::infinity();
  for (size_t i = 0; i < n; i++) {
    const float y = local->surf[i];
    if (!(y == y))
      continue;
    lo = std::min(lo, y);
    hi = std::max(hi, y);
  }
  if (!(lo <= hi)) {
    *ys = sc.ys;
    return;
  }

  int y0 = alignDown4((int)std::floor(lo) - kSurfPad);
  int y1 = alignUp4((int)std::ceil(hi) + kSurfPad);
  y0 = std::max(-64, std::min(316, y0));
  y1 = std::max(-64, std::min(316, y1));
  ys->clear();
  for (int y = y0; y <= y1; y += 4)
    ys->push_back(y);
}

auto buildTileSurfaceHeights(const Scan &sc, LocalScan *local, const Tile &tile,
                             int sx, int sz) -> bool {
  if (!sc.surfY || sc.mc < MC_1_18)
    return false;
  const size_t n = (size_t)sx * sz;
  if (local->surf.size() < n)
    local->surf.resize(n);
  return mapApproxHeight(local->surf.data(), nullptr, &local->g, &local->sn,
                         tile.cx0 * kCoarseScale, tile.cz0 * kCoarseScale, sx,
                         sz) == 0;
}

auto estimateChunkSurfaceY(const LocalScan &local, int sx, int lx, int lz)
    -> int {
  float sum = 0;
  int count = 0;
  const int qx = lx * kCoarseScale;
  const int qz = lz * kCoarseScale;
  for (int dz = 0; dz < kCoarseScale; dz++) {
    const float *row = local.surf.data() + (size_t)(qz + dz) * sx + (size_t)qx;
    for (int dx = 0; dx < kCoarseScale; dx++) {
      const float y = row[dx];
      if (!(y == y))
        continue;
      sum += y;
      count++;
    }
  }
  if (count <= 0)
    return kStartY;
  return std::clamp(alignDown4((int)std::lround(sum / count)), -64, 316);
}

void scanTileSlice(const Scan &sc,
                   const cubiomes::simd_detail::SimdDispatch &simd,
                   const std::array<std::uint64_t, 256> &baseCut,
                   LocalScan *local, const Tile &tile, int sx, int sz, int y,
                   const int *matchY = nullptr) {
  const size_t coarseN = getMinCacheSize(&local->g, kCoarseScale, sx, 1, sz);
  if (coarseN == 0)
    return;
  if (local->coarse.size() < coarseN)
    local->coarse.resize(coarseN);

  const Range r4 = {kCoarseScale,
                    tile.cx0 * kCoarseScale,
                    tile.cz0 * kCoarseScale,
                    sx,
                    sz,
                    fdiv(y, kCoarseScale),
                    1};
  if (genBiomes(&local->g, local->coarse.data(), r4) != 0)
    return;

  const int *slice = local->coarse.data();
  for (int lz = 0; lz < tile.h; lz++) {
    const int rowBase = lz * kCoarseScale * sx;
    for (int lx = 0; lx < tile.w; lx++) {
      const int chunkIdx = lz * tile.w + lx;
      if (matchY != nullptr && matchY[chunkIdx] != y)
        continue;
      const int base = rowBase + lx * kCoarseScale;
      const int cx = tile.cx0 + lx;
      const int cz = tile.cz0 + lz;
      if (sc.requireSolid) {
        const int id = slice[base];
        if (id < 0 || id >= 256 || !sc.need[id] ||
            !coarseOk(slice, sx, base, id))
          continue;

        const Pos3 pos = chunkPos(cx, cz, y);
        int anchor = -1;
        const std::uint64_t d = scorePos(sc, pos, &anchor);
        auto &hits = local->hits[id];
        if (!sc.fullSweep && d >= curCut(sc, hits, baseCut[id]))
          continue;
        if (!chunkOk(&local->g, simd, id, cx, cz, y, &local->fine))
          continue;

        if (addHit(sc, &hits,
                   {id, {cx, cz}, pos, d, ringOf(sc, cx, cz), anchor})) {
          local->solid++;
          local->near[id] = std::min(local->near[id], ringOf(sc, cx, cz));
        }
        continue;
      }

      std::array<ChunkModelHit, kModelMainHits> picks{};
      const int pickCount = collectChunkModelHits(
          sc, slice, sx, base, picks.data(), modelHitCap(sc));
      if (pickCount <= 0)
        continue;

      const Pos3 pos = chunkPos(cx, cz, y);
      int anchor = -1;
      const std::uint64_t d = scorePos(sc, pos, &anchor);
      for (int i = 0; i < pickCount; i++) {
        const int id = picks[i].biome;
        auto &hits = local->hits[id];
        if (!sc.fullSweep && d >= curCut(sc, hits, baseCut[id]))
          continue;
        if (addHit(sc, &hits,
                   {id, {cx, cz}, pos, d, ringOf(sc, cx, cz), anchor})) {
          local->solid++;
          local->near[id] = std::min(local->near[id], ringOf(sc, cx, cz));
        }
      }
    }
  }
}

void scanTileLegacy(const Scan &sc,
                    const cubiomes::simd_detail::SimdDispatch &simd,
                    const std::array<std::uint64_t, 256> &baseCut,
                    LocalScan *local, const Tile &tile) {
  const int sx = tile.w * kCoarseScale;
  const int sz = tile.h * kCoarseScale;
  std::vector<int> tileYs;
  buildTileYs(sc, local, tile, sx, sz, &tileYs);
  if (tileYs.empty())
    return;

  local->chunks += tile.w * tile.h;
  for (int y : tileYs)
    scanTileSlice(sc, simd, baseCut, local, tile, sx, sz, y);
}

void scanTileSurface(const Scan &sc,
                     const cubiomes::simd_detail::SimdDispatch &simd,
                     const std::array<std::uint64_t, 256> &baseCut,
                     LocalScan *local, const Tile &tile) {
  const int sx = tile.w * kCoarseScale;
  const int sz = tile.h * kCoarseScale;
  if (!buildTileSurfaceHeights(sc, local, tile, sx, sz)) {
    scanTileLegacy(sc, simd, baseCut, local, tile);
    return;
  }

  std::vector<int> baseYs((size_t)tile.w * tile.h, kStartY);
  for (int lz = 0; lz < tile.h; lz++) {
    for (int lx = 0; lx < tile.w; lx++)
      baseYs[(size_t)lz * tile.w + lx] =
          estimateChunkSurfaceY(*local, sx, lx, lz);
  }

  local->chunks += tile.w * tile.h;
  std::vector<int> probeYs(baseYs.size(), kStartY);
  const auto runOffsets = [&](const auto &offsets) {
    std::array<std::uint8_t, 96> used{};
    for (int off : offsets) {
      used.fill(0);
      for (std::size_t i = 0; i < baseYs.size(); i++) {
        const int y = surfaceBucketY(sc, baseYs[i] + off);
        probeYs[i] = y;
        used[(y + 64) / 4] = 1;
      }
      for (int bucket = 0; bucket < (int)used.size(); bucket++) {
        if (!used[bucket])
          continue;
        scanTileSlice(sc, simd, baseCut, local, tile, sx, sz, bucket * 4 - 64,
                      probeYs.data());
      }
    }
  };

  const bool precise =
      sc.surfProbeMode == kSurfProbePrecise ||
      (sc.surfProbeMode == kSurfProbeAuto && !sc.anchors.empty());
  if (!precise)
    runOffsets(kSurfProbeOffsets);
  else
    runOffsets(kAnchoredSurfProbeOffsets);
}

void scanTile(const Scan &sc, const cubiomes::simd_detail::SimdDispatch &simd,
              const std::array<std::uint64_t, 256> &baseCut, LocalScan *local,
              const Tile &tile) {
  if (sc.surfY && sc.mc >= MC_1_18) {
    scanTileSurface(sc, simd, baseCut, local, tile);
    return;
  }
  scanTileLegacy(sc, simd, baseCut, local, tile);
}

auto scanThreads(std::size_t jobs) -> unsigned {
  if (jobs <= 1)
    return 1;
  unsigned tc = std::thread::hardware_concurrency();
  if (tc == 0)
    tc = 1;
  if (tc > jobs)
    tc = (unsigned)jobs;
  return tc;
}

void mergeLocal(Scan *sc, const LocalScan &local) {
  sc->chunks += local.chunks;
  sc->solid += local.solid;
  for (int id = 0; id < 256; id++) {
    sc->near[id] = std::min(sc->near[id], local.near[id]);
    const auto &src = local.hits[id];
    if (src.empty())
      continue;
    auto &dst = sc->hits[id];
    if (sc->fullSweep) {
      dst.insert(dst.end(), src.begin(), src.end());
      continue;
    }
    for (const Hit &hit : src)
      addHit(*sc, &dst, hit);
  }
}

void scanTiles(Scan *sc, const std::vector<Tile> &tiles) {
  if (sc->ids.empty() || tiles.empty())
    return;

  const auto &simd = cubiomes::simd_detail::getSimdDispatch();
  const auto baseCut = makeBaseCut(*sc);
  const unsigned tc = scanThreads(tiles.size());
  if (tc <= 1) {
    LocalScan local{};
    initLocal(*sc, &local);
    for (const Tile &tile : tiles)
      scanTile(*sc, simd, baseCut, &local, tile);
    mergeLocal(sc, local);
    return;
  }

  std::vector<LocalScan> locals(tc);
  std::vector<std::thread> pool;
  std::atomic<std::size_t> next{0};
  pool.reserve(tc);
  for (unsigned tid = 0; tid < tc; tid++) {
    pool.emplace_back([&, tid] {
      initLocal(*sc, &locals[tid]);
      for (;;) {
        const std::size_t idx = next.fetch_add(1, std::memory_order_relaxed);
        if (idx >= tiles.size())
          break;
        scanTile(*sc, simd, baseCut, &locals[tid], tiles[idx]);
      }
    });
  }
  for (auto &th : pool)
    th.join();
  for (const LocalScan &local : locals)
    mergeLocal(sc, local);
}

void scanAll(Scan *sc) {
  if (sc->ids.empty())
    return;

  const int minCx = sc->scx - sc->maxRad;
  const int maxCx = sc->scx + sc->maxRad;
  const int minCz = sc->scz - sc->maxRad;
  const int maxCz = sc->scz + sc->maxRad;
  const int minTx = fdiv(minCx, kTile);
  const int maxTx = fdiv(maxCx, kTile);
  const int minTz = fdiv(minCz, kTile);
  const int maxTz = fdiv(maxCz, kTile);
  const int stx = fdiv(sc->scx, kTile);
  const int stz = fdiv(sc->scz, kTile);
  const int maxTr = std::max({std::abs(minTx - stx), std::abs(maxTx - stx),
                              std::abs(minTz - stz), std::abs(maxTz - stz)});
  const int sweepPad = useSpreadPool(*sc) ? std::clamp(spreadCellSpan(*sc) * 2,
                                                       kTile * 2, kTile * 8)
                                          : kTile;

  for (int tr = 0; tr <= maxTr; tr++) {
    std::vector<Tile> tiles;
    tiles.reserve(tr == 0 ? 1 : tr * 8);
    for (int tz = stz - tr; tz <= stz + tr; tz++) {
      for (int tx = stx - tr; tx <= stx + tr; tx++) {
        if (std::max(std::abs(tx - stx), std::abs(tz - stz)) != tr)
          continue;
        if (tx < minTx || tx > maxTx || tz < minTz || tz > maxTz)
          continue;

        const int cx0 = std::max(minCx, tx * kTile);
        const int cz0 = std::max(minCz, tz * kTile);
        const int cx1 = std::min(maxCx, tx * kTile + kTile - 1);
        const int cz1 = std::min(maxCz, tz * kTile + kTile - 1);
        if (cx0 > cx1 || cz0 > cz1)
          continue;
        tiles.push_back({cx0, cz0, cx1 - cx0 + 1, cz1 - cz0 + 1});
      }
    }

    scanTiles(sc, tiles);
    if (!sc->fullSweep && allFound(*sc)) {
      if (allFull(*sc))
        break;
      const int goal = goalRad(*sc);
      if (goal != std::numeric_limits<int>::max() &&
          tr * kTile > std::min(sc->maxRad, goal + sweepPad))
        break;
    }
  }

  if (sc->fullSweep) {
    for (int id : sc->ids)
      sortHits(&sc->hits[id]);
  }
}

void addTileSpan(std::vector<TileSpan> *dst, int tx, int tz, int cx0, int cz0,
                 int cx1, int cz1) {
  for (TileSpan &cur : *dst) {
    if (cur.tx != tx || cur.tz != tz)
      continue;
    cur.cx0 = std::min(cur.cx0, cx0);
    cur.cz0 = std::min(cur.cz0, cz0);
    cur.cx1 = std::max(cur.cx1, cx1);
    cur.cz1 = std::max(cur.cz1, cz1);
    return;
  }
  dst->push_back({tx, tz, cx0, cz0, cx1, cz1});
}

auto undergroundRad(int maxRad) -> int {
  return std::clamp(maxRad, 2, kUnderRad);
}

auto mountainRad(int maxRad) -> int { return std::clamp(maxRad / 4, 6, 24); }

auto collectRouteTiles(const Scan &base, const Route &route, int rad)
    -> std::vector<Tile> {
  std::vector<TileSpan> spans;
  spans.reserve((int)route.steps.size() * 4 + 4);
  const auto addAround = [&](int cx, int cz) {
    const int minCx = cx - rad;
    const int maxCx = cx + rad;
    const int minCz = cz - rad;
    const int maxCz = cz + rad;
    const int minTx = fdiv(minCx, kTile);
    const int maxTx = fdiv(maxCx, kTile);
    const int minTz = fdiv(minCz, kTile);
    const int maxTz = fdiv(maxCz, kTile);
    for (int tz = minTz; tz <= maxTz; tz++) {
      for (int tx = minTx; tx <= maxTx; tx++) {
        const int cx0 = std::max(minCx, tx * kTile);
        const int cz0 = std::max(minCz, tz * kTile);
        const int cx1 = std::min(maxCx, tx * kTile + kTile - 1);
        const int cz1 = std::min(maxCz, tz * kTile + kTile - 1);
        if (cx0 <= cx1 && cz0 <= cz1)
          addTileSpan(&spans, tx, tz, cx0, cz0, cx1, cz1);
      }
    }
  };

  addAround(base.scx, base.scz);
  for (const BiomeRouteStep &step : route.steps)
    addAround(step.chunk.x, step.chunk.z);

  std::vector<Tile> out;
  out.reserve(spans.size());
  for (const TileSpan &span : spans)
    out.push_back(
        {span.cx0, span.cz0, span.cx1 - span.cx0 + 1, span.cz1 - span.cz0 + 1});
  return out;
}

auto collectUnderTiles(const Scan &base, const Route &route)
    -> std::vector<Tile> {
  return collectRouteTiles(base, route, undergroundRad(base.maxRad));
}

auto collectMountainTiles(const Scan &base, const Route &route)
    -> std::vector<Tile> {
  return collectRouteTiles(base, route, mountainRad(base.maxRad));
}

auto collectAnchors(const Scan &base, const Route &route) -> std::vector<Pos3> {
  std::vector<Pos3> out;
  out.reserve(route.steps.size() + 1);
  out.push_back(base.start);
  for (const BiomeRouteStep &step : route.steps)
    out.push_back(step.pos);
  return out;
}

auto makeRoute(const Pos3 &start, const std::vector<const Hit *> &seq,
               bool exact) -> Route {
  Route out{};
  out.exact = exact;
  out.steps.reserve(seq.size());

  Pos3 cur = start;
  std::uint64_t total = 0;
  for (std::size_t i = 0; i < seq.size(); i++) {
    const Hit *hit = seq[i];
    const std::uint64_t step =
        i == 0 ? dist3(start, hit->pos) : dist3(cur, hit->pos);
    total += step;
    out.steps.push_back({hit->biome, hit->chunk, hit->pos, step, total});
    cur = hit->pos;
  }
  out.totalDist = total;
  return out;
}

auto exactRoute(const Scan &sc, const std::vector<int> &ids) -> Route {
  std::size_t reserve = 0;
  for (int id : ids)
    reserve += sc.hits[id].size();

  std::vector<Node> nodes;
  nodes.reserve(reserve);
  for (std::size_t bio = 0; bio < ids.size(); bio++) {
    for (const Hit &hit : sc.hits[ids[bio]])
      nodes.push_back({(int)bio, &hit});
  }

  const std::uint64_t work =
      (std::uint64_t(1) << ids.size()) * nodes.size() * nodes.size();
  if (nodes.empty() || (int)ids.size() > kExactBio ||
      work > UINT64_C(300000000))
    return {};

  const int bcnt = (int)ids.size();
  const int ncnt = (int)nodes.size();
  const int full = (1 << bcnt) - 1;
  const std::uint64_t inf = std::numeric_limits<std::uint64_t>::max() / 4;
  std::vector<std::uint64_t> start(ncnt);
  std::vector<std::uint64_t> cost((size_t)ncnt * ncnt, 0);
  for (int i = 0; i < ncnt; i++) {
    start[i] = nodes[i].hit->fromStart;
    for (int j = i + 1; j < ncnt; j++) {
      const std::uint64_t d = dist3(nodes[i].hit->pos, nodes[j].hit->pos);
      cost[(size_t)i * ncnt + j] = d;
      cost[(size_t)j * ncnt + i] = d;
    }
  }

  std::vector<std::uint64_t> dp((size_t)(full + 1) * ncnt, inf);
  std::vector<int> prev((size_t)(full + 1) * ncnt, -1);
  for (int i = 0; i < ncnt; i++) {
    const int mask = 1 << nodes[i].bio;
    dp[(size_t)mask * ncnt + i] = start[i];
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
        const int nextMask = mask | bit;
        const std::uint64_t next = cur + cost[(size_t)i * ncnt + j];
        auto &slot = dp[(size_t)nextMask * ncnt + j];
        if (next < slot) {
          slot = next;
          prev[(size_t)nextMask * ncnt + j] = i;
        }
      }
    }
  }

  int bestIdx = -1;
  std::uint64_t best = inf;
  for (int i = 0; i < ncnt; i++) {
    const std::uint64_t cur = dp[(size_t)full * ncnt + i];
    if (cur < best) {
      best = cur;
      bestIdx = i;
    }
  }
  if (bestIdx < 0)
    return {};

  std::vector<const Hit *> seq;
  seq.reserve(ids.size());
  for (int mask = full, cur = bestIdx; cur >= 0;) {
    seq.push_back(nodes[cur].hit);
    const int p = prev[(size_t)mask * ncnt + cur];
    mask ^= 1 << nodes[cur].bio;
    cur = p;
  }
  std::reverse(seq.begin(), seq.end());
  return makeRoute(sc.start, seq, true);
}

auto nnOrder(const Scan &sc, const std::vector<const Hit *> &sel)
    -> std::vector<int> {
  std::vector<int> ord;
  std::vector<std::uint8_t> used(sel.size(), 0);
  ord.reserve(sel.size());

  Pos3 cur = sc.start;
  for (std::size_t step = 0; step < sel.size(); step++) {
    int best = -1;
    std::uint64_t bestDist = std::numeric_limits<std::uint64_t>::max();
    for (std::size_t i = 0; i < sel.size(); i++) {
      if (used[i])
        continue;
      const std::uint64_t d =
          step == 0 ? sel[i]->fromStart : dist3(cur, sel[i]->pos);
      if (d < bestDist) {
        bestDist = d;
        best = (int)i;
      }
    }
    if (best < 0)
      break;
    used[best] = 1;
    ord.push_back(best);
    cur = sel[best]->pos;
  }
  return ord;
}

void twoOpt(const Scan &sc, std::vector<int> *ord,
            const std::vector<const Hit *> &sel) {
  if (ord->size() < 3)
    return;

  bool changed = true;
  while (changed) {
    changed = false;
    for (std::size_t i = 0; i + 1 < ord->size(); i++) {
      for (std::size_t k = i + 1; k < ord->size(); k++) {
        const Pos3 a = i == 0 ? sc.start : sel[(*ord)[i - 1]]->pos;
        const Pos3 b = sel[(*ord)[i]]->pos;
        const Pos3 c = sel[(*ord)[k]]->pos;
        const bool hasD = k + 1 < ord->size();
        const Pos3 d = hasD ? sel[(*ord)[k + 1]]->pos : Pos3{};
        const std::uint64_t before =
            (i == 0 ? sel[(*ord)[i]]->fromStart : dist3(a, b)) +
            (hasD ? dist3(c, d) : 0);
        const std::uint64_t after =
            (i == 0 ? sel[(*ord)[k]]->fromStart : dist3(a, c)) +
            (hasD ? dist3(b, d) : 0);
        if (after < before) {
          std::reverse(ord->begin() + i, ord->begin() + k + 1);
          changed = true;
        }
      }
    }
  }
}

auto localCost(const std::vector<int> &ord, const std::vector<const Hit *> &sel,
               std::size_t at, const Hit *cand) -> std::uint64_t {
  std::uint64_t total =
      at == 0 ? cand->fromStart : dist3(sel[ord[at - 1]]->pos, cand->pos);
  if (at + 1 < ord.size())
    total += dist3(cand->pos, sel[ord[at + 1]]->pos);
  return total;
}

auto greedyRoute(const Scan &sc, const std::vector<int> &ids) -> Route {
  std::vector<const Hit *> sel(ids.size(), nullptr);
  for (std::size_t i = 0; i < ids.size(); i++)
    sel[i] = &sc.hits[ids[i]][0];

  std::vector<int> ord = nnOrder(sc, sel);
  twoOpt(sc, &ord, sel);

  for (int pass = 0; pass < 4; pass++) {
    bool changed = false;
    for (std::size_t at = 0; at < ord.size(); at++) {
      const int bio = ord[at];
      const Hit *best = sel[bio];
      std::uint64_t bestCost = localCost(ord, sel, at, best);
      for (const Hit &cand : sc.hits[ids[bio]]) {
        const std::uint64_t cur = localCost(ord, sel, at, &cand);
        if (cur < bestCost) {
          best = &cand;
          bestCost = cur;
          changed = true;
        }
      }
      sel[bio] = best;
    }
    if (!changed)
      break;
    twoOpt(sc, &ord, sel);
  }

  std::vector<const Hit *> seq;
  seq.reserve(ord.size());
  for (int idx : ord)
    seq.push_back(sel[idx]);
  return makeRoute(sc.start, seq, false);
}

auto plan(const Scan &sc) -> Route {
  std::vector<int> ids;
  ids.reserve(sc.ids.size());
  for (int id : sc.ids) {
    if (!sc.hits[id].empty())
      ids.push_back(id);
  }
  if (ids.empty())
    return {};

  if ((int)ids.size() <= kExactBio) {
    Route exact = exactRoute(sc, ids);
    if (!exact.steps.empty())
      return exact;
  }
  return greedyRoute(sc, ids);
}

auto collectMissingIds(const Scan &sc, const std::vector<int> &ids)
    -> std::vector<int> {
  std::vector<int> missing;
  missing.reserve(ids.size());
  for (int id : ids) {
    if (sc.hits[id].empty())
      missing.push_back(id);
  }
  return missing;
}

void makeNeed(const std::vector<int> &ids,
              std::array<std::uint8_t, 256> *need) {
  need->fill(0);
  for (int id : ids)
    (*need)[id] = 1;
}

void absorbScan(Scan *dst, const Scan &src) {
  dst->chunks += src.chunks;
  dst->solid += src.solid;
  for (int id : src.ids) {
    dst->near[id] = std::min(dst->near[id], src.near[id]);
    for (const Hit &hit : src.hits[id])
      addHit(*dst, &dst->hits[id], hit);
  }
}

auto planMountains(const NeedSet &need, const Scan &base, const Route &route)
    -> Scan {
  Scan mount{};
  if (need.mountIds.empty())
    return mount;

  const std::vector<Pos3> anchors = collectAnchors(base, route);
  initScan(&mount, base.mc, base.seed, base.spawn, base.maxRad, need.mount,
           need.mountIds, false, base.mc >= MC_1_18, false, kSurfProbePrecise,
           &anchors);
  scanTiles(&mount, collectMountainTiles(base, route));

  std::vector<int> missing = collectMissingIds(mount, need.mountIds);
  if (!missing.empty()) {
    std::array<std::uint8_t, 256> retryNeed{};
    makeNeed(missing, &retryNeed);
    Scan retry{};
    initScan(&retry, base.mc, base.seed, base.spawn, base.maxRad, retryNeed,
             missing, false, base.mc >= MC_1_18, false, kSurfProbeCoarse,
             &anchors);
    scanAll(&retry);
    absorbScan(&mount, retry);
  }
  return mount;
}

auto planUnderground(const NeedSet &need, const Scan &base, const Route &route)
    -> Scan {
  Scan under{};
  if (need.underIds.empty())
    return under;

  const std::vector<Pos3> anchors = collectAnchors(base, route);
  initScan(&under, base.mc, base.seed, base.spawn, base.maxRad, need.under,
           need.underIds, false, false, false, kSurfProbeAuto, &anchors);
  scanTiles(&under, collectUnderTiles(base, route));
  return under;
}

auto mergeAnchored(const Scan &base, const Route &route,
                   const std::vector<const Scan *> &extraScans) -> Route {
  std::size_t extraCount = 0;
  for (const Scan *scan : extraScans) {
    if (scan == nullptr)
      continue;
    for (int id : scan->ids) {
      if (!scan->hits[id].empty())
        extraCount++;
    }
  }

  std::vector<Hit> order;
  order.reserve(route.steps.size() + extraCount);
  std::vector<std::vector<const Hit *>> extra(route.steps.size() + 1);
  for (const Scan *scan : extraScans) {
    if (scan == nullptr)
      continue;
    for (int id : scan->ids) {
      if (scan->hits[id].empty())
        continue;
      const Hit *hit = &scan->hits[id][0];
      int idx = hit->anchor;
      if (idx < 0)
        idx = 0;
      if (idx >= (int)extra.size())
        idx = (int)extra.size() - 1;
      extra[idx].push_back(hit);
    }
  }
  for (auto &vec : extra) {
    std::sort(vec.begin(), vec.end(),
              [](const Hit *a, const Hit *b) { return hitLess(*a, *b); });
  }

  for (const Hit *hit : extra[0])
    order.push_back(*hit);
  for (std::size_t i = 0; i < route.steps.size(); i++) {
    const BiomeRouteStep &step = route.steps[i];
    order.push_back(
        {step.biome, step.chunk, step.pos, dist3(base.start, step.pos), 0, -1});
    for (const Hit *hit : extra[i + 1])
      order.push_back(*hit);
  }

  std::vector<const Hit *> refs;
  refs.reserve(order.size());
  for (const Hit &hit : order)
    refs.push_back(&hit);
  return makeRoute(base.start, refs,
                   route.exact && refs.size() == route.steps.size());
}

} // namespace cubiomes::route_detail

extern "C" int planBiomeRoute(std::uint64_t seed, int mc, int maxChunkRad,
                              const int *ban, int banLen, BiomeRouteStep *out,
                              int nout, BiomeRouteStats *stats) {
  if (maxChunkRad < 0 || nout < 0 || (nout > 0 && out == nullptr))
    return -1;

  cubiomes::route_detail::NeedSet need{};
  if (!cubiomes::route_detail::loadNeed(mc, ban, banLen, &need))
    return -1;

  Generator g{};
  setupGenerator(&g, mc, 0);
  applySeed(&g, DIM_OVERWORLD, seed);
  const Pos spawn = getSpawn(&g);

  const int wanted = cubiomes::route_detail::wantCount(need);
  cubiomes::route_detail::Route route{};
  cubiomes::route_detail::Scan surf{};
  cubiomes::route_detail::Scan mount{};
  cubiomes::route_detail::Scan under{};
  if (wanted <= cubiomes::route_detail::kExactBio) {
    std::array<std::uint8_t, 256> all_need{};
    std::vector<int> all_ids;
    cubiomes::route_detail::makeAllNeed(need, &all_need, &all_ids);
    cubiomes::route_detail::initScan(&surf, mc, seed, spawn, maxChunkRad,
                                     all_need, all_ids, true, false, true,
                                     cubiomes::route_detail::kSurfProbeAuto);
    cubiomes::route_detail::scanAll(&surf);
    route = cubiomes::route_detail::plan(surf);
  } else {
    cubiomes::route_detail::initScan(
        &surf, mc, seed, spawn, maxChunkRad, need.surf, need.surfIds,
        need.surfIds.size() <= cubiomes::route_detail::kExactBio, mc >= MC_1_18,
        need.surfIds.size() <= cubiomes::route_detail::kExactBio,
        cubiomes::route_detail::kSurfProbeAuto);
    cubiomes::route_detail::scanAll(&surf);
    const auto surfRoute = cubiomes::route_detail::plan(surf);
    mount = cubiomes::route_detail::planMountains(need, surf, surfRoute);
    under = cubiomes::route_detail::planUnderground(need, surf, surfRoute);
    std::vector<const cubiomes::route_detail::Scan *> extras;
    if (!mount.ids.empty())
      extras.push_back(&mount);
    if (!under.ids.empty())
      extras.push_back(&under);
    route = cubiomes::route_detail::mergeAnchored(surf, surfRoute, extras);
  }
  const int total = (int)route.steps.size();

  if (out != nullptr && nout > 0) {
    const int wr = std::min(nout, total);
    for (int i = 0; i < wr; i++)
      out[i] = route.steps[i];
  }

  if (stats != nullptr) {
    *stats = {spawn,
              maxChunkRad,
              surf.chunks + mount.chunks + under.chunks,
              surf.solid + mount.solid + under.solid,
              wanted,
              total,
              wanted - total,
              route.exact ? 1 : 0,
              route.totalDist};
  }
  return total;
}
