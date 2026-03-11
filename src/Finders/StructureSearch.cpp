#include "BackendInternal.h"
#include "biomes.h"
#include "finders.h"
#include "simd.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>
#include <queue>
#include <thread>
#include <vector>

namespace cubiomes::structure_detail {

constexpr std::uint64_t kMonumentBiomes =
    (1ULL << ocean) | (1ULL << deep_ocean) | (1ULL << river) |
    (1ULL << frozen_river) | (1ULL << frozen_ocean) |
    (1ULL << deep_frozen_ocean) | (1ULL << cold_ocean) |
    (1ULL << deep_cold_ocean) | (1ULL << lukewarm_ocean) |
    (1ULL << deep_lukewarm_ocean) | (1ULL << warm_ocean) |
    (1ULL << deep_warm_ocean);
constexpr int kBatchSize = 64;
constexpr int kPairSeedFloor = 64;
constexpr int kPairSeedWindow = 64;

struct SearchPoint {
  Pos pos;
  Pos grid;
};

struct WorkerParams {
  std::uint64_t seed;
  StructureConfig conf;
  int structureType;
  int mc;
  int gridX0;
  int gridX1;
  int gridZ0;
  int gridZ1;
  bool requireViable;
  bool storePositions;
};

struct WorkerResult {
  std::vector<SearchPoint> points;
  int cellsScanned = 0;
  int candidatesFound = 0;
  int structuresFound = 0;
};

struct SearchSummary {
  std::vector<SearchPoint> points;
  int threadsUsed = 0;
  int cellsScanned = 0;
  int candidatesFound = 0;
  int structuresFound = 0;
};

struct RankedEntry {
  Pos pos;
  Pos grid;
  std::uint64_t distance2;
};

struct RankedPair {
  Pos first;
  Pos second;
  Pos firstGrid;
  Pos secondGrid;
  std::uint64_t distance2;
  std::uint64_t centerMetric;
};

struct RankedQuad {
  std::array<SearchPoint, 4> points;
  std::uint64_t distance1;
  std::uint32_t spanX;
  std::uint32_t spanZ;
};

struct ValCtx {
  std::uint64_t seed;
  int structureType;
  int mc;
  int dim;
  bool requireViable;
};

auto sq64(std::int64_t v) noexcept -> std::uint64_t {
  return static_cast<std::uint64_t>(v * v);
}

auto distance2(const Pos &a, const Pos &b) noexcept -> std::uint64_t {
  return sq64((std::int64_t)a.x - b.x) + sq64((std::int64_t)a.z - b.z);
}

auto centerMetric(const Pos &a, const Pos &b, int originX, int originZ) noexcept
    -> std::uint64_t {
  const std::int64_t dx = (std::int64_t)a.x + b.x - 2LL * originX;
  const std::int64_t dz = (std::int64_t)a.z + b.z - 2LL * originZ;
  return sq64(dx) + sq64(dz);
}

auto posLess(const Pos &a, const Pos &b) noexcept -> bool {
  return a.x < b.x || (a.x == b.x && a.z < b.z);
}

auto pointLess(const SearchPoint &a, const SearchPoint &b) noexcept -> bool {
  if (a.pos.x != b.pos.x)
    return a.pos.x < b.pos.x;
  if (a.pos.z != b.pos.z)
    return a.pos.z < b.pos.z;
  if (a.grid.x != b.grid.x)
    return a.grid.x < b.grid.x;
  return a.grid.z < b.grid.z;
}

auto entryLess(const RankedEntry &a, const RankedEntry &b) noexcept -> bool {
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

struct EntryHeapLess {
  auto operator()(const RankedEntry &a, const RankedEntry &b) const noexcept
      -> bool {
    return entryLess(a, b);
  }
};

auto pairLess(const RankedPair &a, const RankedPair &b) noexcept -> bool {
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

struct PairHeapLess {
  auto operator()(const RankedPair &a, const RankedPair &b) const noexcept
      -> bool {
    return pairLess(a, b);
  }
};

auto quadLess(const RankedQuad &a, const RankedQuad &b) noexcept -> bool {
  if (a.distance1 != b.distance1)
    return a.distance1 < b.distance1;
  if (a.spanX != b.spanX)
    return a.spanX < b.spanX;
  if (a.spanZ != b.spanZ)
    return a.spanZ < b.spanZ;
  for (size_t i = 0; i < a.points.size(); i++) {
    if (pointLess(a.points[i], b.points[i]))
      return true;
    if (pointLess(b.points[i], a.points[i]))
      return false;
  }
  return false;
}

struct QuadHeapLess {
  auto operator()(const RankedQuad &a, const RankedQuad &b) const noexcept
      -> bool {
    return quadLess(a, b);
  }
};

auto canCheckViability(int structureType) noexcept -> bool {
  switch (structureType) {
  case Feature:
  case End_Island:
    return false;
  default:
    return true;
  }
}

auto monumentViableFast(Generator *g, int mc, int blockX, int blockZ) -> bool {
  if (mc < MC_1_18)
    return isViableStructurePos(Monument, g, blockX, blockZ, 0) != 0;
  const int chunkX = blockX >> 4;
  const int chunkZ = blockZ >> 4;
  const int sampleX = chunkX * 16 + 8;
  const int sampleZ = chunkZ * 16 + 8;
  const int id = getBiomeAt(g, 4, sampleX >> 2, 36 >> 2, sampleZ >> 2);
  if (id < 0 || !isDeepOcean(id))
    return false;
  return areBiomesViable(g, sampleX, 63, sampleZ, 29, kMonumentBiomes, 0, 0) !=
         0;
}

auto candidateViable(int structureType, int mc, bool requireViable,
                     Generator *g, int blockX, int blockZ) -> bool {
  if (!requireViable || g == nullptr || !canCheckViability(structureType))
    return true;
  if (structureType == Monument)
    return monumentViableFast(g, mc, blockX, blockZ);
  return isViableStructurePos(structureType, g, blockX, blockZ, 0) != 0;
}

auto candidateViable(const WorkerParams &params, Generator *g, int blockX,
                     int blockZ) -> bool {
  return candidateViable(params.structureType, params.mc, params.requireViable,
                         g, blockX, blockZ);
}

void pushPoint(WorkerResult *result, const Pos &pos, int gridX, int gridZ) {
  result->structuresFound++;
  if (result->points.empty())
    result->points.reserve(256);
  result->points.push_back({pos, {gridX, gridZ}});
}

void batchRegionCandidate(const WorkerParams &params, int gridX, int gridZ,
                          int *chunkX, int *chunkZ, bool *valid) {
  *valid = false;
  switch (params.structureType) {
  case Feature:
  case Desert_Pyramid:
  case Jungle_Pyramid:
  case Swamp_Hut:
  case Igloo:
  case Village:
  case Ocean_Ruin:
  case Shipwreck:
  case Ruined_Portal:
  case Ruined_Portal_N:
  case Ancient_City:
  case Trail_Ruins:
  case Trial_Chambers: {
    const Pos p =
        getFeatureChunkInRegion(params.conf, params.seed, gridX, gridZ);
    *chunkX = p.x;
    *chunkZ = p.z;
    *valid = true;
    return;
  }
  case Monument:
  case Mansion: {
    const Pos p =
        getLargeStructureChunkInRegion(params.conf, params.seed, gridX, gridZ);
    *chunkX = p.x;
    *chunkZ = p.z;
    *valid = true;
    return;
  }
  case End_City: {
    const Pos p =
        getLargeStructureChunkInRegion(params.conf, params.seed, gridX, gridZ);
    const std::int64_t bx = ((std::int64_t)gridX * params.conf.regionSize + p.x)
                            << 4;
    const std::int64_t bz = ((std::int64_t)gridZ * params.conf.regionSize + p.z)
                            << 4;
    *chunkX = p.x;
    *chunkZ = p.z;
    *valid = bx * bx + bz * bz >= 1008LL * 1008LL;
    return;
  }
  case Outpost: {
    const Pos p =
        getFeatureChunkInRegion(params.conf, params.seed, gridX, gridZ);
    const int absChunkX = gridX * params.conf.regionSize + p.x;
    const int absChunkZ = gridZ * params.conf.regionSize + p.z;
    std::uint64_t rng = params.seed;
    setAttemptSeed(&rng, absChunkX, absChunkZ);
    *chunkX = p.x;
    *chunkZ = p.z;
    *valid = nextInt(&rng, 5) == 0;
    return;
  }
  case Fortress:
    if (params.mc >= MC_1_18) {
      const Pos p =
          getFeatureChunkInRegion(params.conf, params.seed, gridX, gridZ);
      *chunkX = p.x;
      *chunkZ = p.z;
      *valid = true;
      return;
    }
    if (params.mc >= MC_1_16_1) {
      std::uint64_t rng = params.seed;
      setSeed(&rng, gridX * 341873128712ULL + gridZ * 132897987541ULL + rng +
                        params.conf.salt);
      *chunkX = nextInt(&rng, params.conf.chunkRange);
      *chunkZ = nextInt(&rng, params.conf.chunkRange);
      *valid = nextInt(&rng, 5) < 2;
    }
    return;
  case Bastion:
    if (params.mc >= MC_1_18) {
      const Pos p =
          getFeatureChunkInRegion(params.conf, params.seed, gridX, gridZ);
      const int absChunkX = gridX * params.conf.regionSize + p.x;
      const int absChunkZ = gridZ * params.conf.regionSize + p.z;
      std::uint64_t rng = chunkGenerateRnd(params.seed, absChunkX, absChunkZ);
      *chunkX = p.x;
      *chunkZ = p.z;
      *valid = nextInt(&rng, 5) >= 2;
      return;
    }
    if (params.mc >= MC_1_16_1) {
      std::uint64_t rng = params.seed;
      setSeed(&rng, gridX * 341873128712ULL + gridZ * 132897987541ULL + rng +
                        params.conf.salt);
      *chunkX = nextInt(&rng, params.conf.chunkRange);
      *chunkZ = nextInt(&rng, params.conf.chunkRange);
      *valid = nextInt(&rng, 5) >= 2;
    }
    return;
  default:
    return;
  }
}

auto canBatchRegionCandidate(const WorkerParams &params) noexcept -> bool {
  switch (params.structureType) {
  case Feature:
  case Desert_Pyramid:
  case Jungle_Pyramid:
  case Swamp_Hut:
  case Igloo:
  case Village:
  case Ocean_Ruin:
  case Shipwreck:
  case Monument:
  case Mansion:
  case Outpost:
  case Ruined_Portal:
  case Ruined_Portal_N:
  case Ancient_City:
  case End_City:
  case Trail_Ruins:
  case Trial_Chambers:
    return true;
  case Fortress:
    return params.mc >= MC_1_16_1;
  case Bastion:
    return params.mc >= MC_1_16_1;
  default:
    return false;
  }
}

void flushBatch(const WorkerParams &params, Generator *g,
                std::array<int, kBatchSize> &gridX,
                std::array<int, kBatchSize> &gridZ,
                std::array<int, kBatchSize> &chunkX,
                std::array<int, kBatchSize> &chunkZ,
                std::array<int, kBatchSize> &blockX,
                std::array<int, kBatchSize> &blockZ, int *count,
                WorkerResult *result) {
  if (*count <= 0)
    return;

  const auto &dispatch = cubiomes::simd_detail::getSimdDispatch();
  dispatch.gridTransform(gridX.data(), gridZ.data(), chunkX.data(),
                         chunkZ.data(), *count, params.conf.regionSize,
                         blockX.data(), blockZ.data());
  result->candidatesFound += *count;

  for (int i = 0; i < *count; i++) {
    const Pos pos{blockX[i], blockZ[i]};
    if (!candidateViable(params, g, pos.x, pos.z))
      continue;
    if (params.storePositions)
      pushPoint(result, pos, gridX[i], gridZ[i]);
    else
      result->structuresFound++;
  }

  *count = 0;
}

auto scanSlice(const WorkerParams &params) -> WorkerResult {
  WorkerResult result;
  Generator g{};
  Generator *gp = nullptr;

  if (params.requireViable && canCheckViability(params.structureType)) {
    setupGenerator(&g, params.mc, 0);
    applySeed(&g, params.conf.dim, params.seed);
    gp = &g;
  }

  std::array<int, kBatchSize> gridX{};
  std::array<int, kBatchSize> gridZ{};
  std::array<int, kBatchSize> chunkX{};
  std::array<int, kBatchSize> chunkZ{};
  std::array<int, kBatchSize> blockX{};
  std::array<int, kBatchSize> blockZ{};
  int count = 0;

  for (int gz = params.gridZ0; gz <= params.gridZ1; gz++) {
    for (int gx = params.gridX0; gx <= params.gridX1; gx++) {
      result.cellsScanned++;
      if (canBatchRegionCandidate(params)) {
        int cx = 0;
        int cz = 0;
        bool valid = false;
        batchRegionCandidate(params, gx, gz, &cx, &cz, &valid);
        if (valid) {
          gridX[count] = gx;
          gridZ[count] = gz;
          chunkX[count] = cx;
          chunkZ[count] = cz;
          count++;
          if (count == kBatchSize)
            flushBatch(params, gp, gridX, gridZ, chunkX, chunkZ, blockX, blockZ,
                       &count, &result);
        }
        continue;
      }

      Pos pos{};
      if (!getStructurePos(params.structureType, params.mc, params.seed, gx, gz,
                           &pos))
        continue;
      result.candidatesFound++;
      if (!candidateViable(params, gp, pos.x, pos.z))
        continue;
      if (params.storePositions)
        pushPoint(&result, pos, gx, gz);
      else
        result.structuresFound++;
    }
  }

  flushBatch(params, gp, gridX, gridZ, chunkX, chunkZ, blockX, blockZ, &count,
             &result);
  return result;
}

auto runSearch(std::uint64_t seed, int mc, int structureType, int gridX0,
               int gridZ0, int gridX1, int gridZ1, std::uint32_t flags,
               bool storePositions) -> SearchSummary {
  if (mc <= MC_UNDEF)
    mc = STRUCTURE_SEARCH_DEFAULT_MC;
  if (gridX0 > gridX1)
    std::swap(gridX0, gridX1);
  if (gridZ0 > gridZ1)
    std::swap(gridZ0, gridZ1);

  SearchSummary summary;
  StructureConfig conf{};
  if (!getStructureConfig(structureType, mc, &conf))
    return summary;

  const bool requireViable = (flags & STRUCTURE_SEARCH_REQUIRE_VIABLE) != 0;
  const int totalRows = gridZ1 - gridZ0 + 1;
  unsigned threadCount = std::thread::hardware_concurrency();
  if (threadCount == 0)
    threadCount = 1;
  if ((int)threadCount > totalRows)
    threadCount = (unsigned)totalRows;
  if (threadCount == 0)
    threadCount = 1;

  std::vector<WorkerParams> params(threadCount);
  std::vector<WorkerResult> results(threadCount);
  std::vector<std::thread> workers;
  workers.reserve(threadCount > 0 ? threadCount - 1 : 0);

  for (unsigned t = 0; t < threadCount; t++) {
    const int z0 = gridZ0 + (int)((std::int64_t)totalRows * t / threadCount);
    const int z1 =
        gridZ0 + (int)((std::int64_t)totalRows * (t + 1) / threadCount) - 1;
    params[t] = {seed, conf,          structureType, mc, gridX0, gridX1, z0,
                 z1,   requireViable, storePositions};
  }

  for (unsigned t = 1; t < threadCount; t++) {
    workers.emplace_back(
        [&results, &params, t]() { results[t] = scanSlice(params[t]); });
  }
  results[0] = scanSlice(params[0]);
  for (auto &worker : workers)
    worker.join();

  summary.threadsUsed = (int)threadCount;
  for (unsigned t = 0; t < threadCount; t++) {
    summary.cellsScanned += results[t].cellsScanned;
    summary.candidatesFound += results[t].candidatesFound;
    summary.structuresFound += results[t].structuresFound;
    if (!storePositions)
      continue;
    summary.points.insert(summary.points.end(), results[t].points.begin(),
                          results[t].points.end());
  }
  return summary;
}

void fillStats(const SearchSummary &summary, StructureSearchStats *stats,
               int groupsFound) {
  if (!stats)
    return;
  stats->threadsUsed = summary.threadsUsed;
  stats->cellsScanned = summary.cellsScanned;
  stats->candidatesFound = summary.candidatesFound;
  stats->structuresFound = summary.structuresFound;
  stats->groupsFound = groupsFound;
}

void fillMonumentStats(const SearchSummary &summary,
                       MonumentSearchStats *stats) {
  if (!stats)
    return;
  stats->threadsUsed = summary.threadsUsed;
  stats->regionsScanned = summary.cellsScanned;
  stats->candidatesFound = summary.candidatesFound;
  stats->monumentsFound = summary.structuresFound;
}

auto makeValCtx(std::uint64_t seed, int mc, int structureType,
                std::uint32_t flags) -> ValCtx {
  StructureConfig conf{};
  (void)getStructureConfig(structureType, mc, &conf);
  return {seed, structureType, mc, conf.dim,
          (flags & STRUCTURE_SEARCH_REQUIRE_VIABLE) != 0};
}

auto needVal(const ValCtx &ctx) noexcept -> bool {
  return ctx.requireViable && canCheckViability(ctx.structureType);
}

auto makeValGen(const ValCtx &ctx, Generator *g) -> Generator * {
  if (!needVal(ctx))
    return nullptr;
  setupGenerator(g, ctx.mc, 0);
  applySeed(g, ctx.dim, ctx.seed);
  return g;
}

auto ensurePtOk(const ValCtx &ctx,
                std::vector<std::atomic<std::uint8_t>> *states, int idx,
                const SearchPoint &point, Generator *g) -> bool {
  if (!needVal(ctx) || states == nullptr)
    return true;

  auto &state = (*states)[idx];
  const auto cached = state.load(std::memory_order_relaxed);
  if (cached == 1)
    return true;
  if (cached == 2)
    return false;

  const bool viable = candidateViable(ctx.structureType, ctx.mc, true, g,
                                      point.pos.x, point.pos.z);
  state.store((std::uint8_t)(viable ? 1 : 2), std::memory_order_relaxed);
  return viable;
}

void tightenBound(std::atomic<std::uint64_t> *bound, std::uint64_t value) {
  auto current = bound->load(std::memory_order_relaxed);
  while (value < current && !bound->compare_exchange_weak(
                                current, value, std::memory_order_relaxed)) {
  }
}

void sortPointsByX(std::vector<SearchPoint> *points) {
  std::sort(points->begin(), points->end(),
            [](const SearchPoint &a, const SearchPoint &b) {
              if (a.pos.x != b.pos.x)
                return a.pos.x < b.pos.x;
              if (a.pos.z != b.pos.z)
                return a.pos.z < b.pos.z;
              if (a.grid.x != b.grid.x)
                return a.grid.x < b.grid.x;
              return a.grid.z < b.grid.z;
            });
}

void sortPointsByZ(std::vector<SearchPoint> *points) {
  std::sort(points->begin(), points->end(),
            [](const SearchPoint &a, const SearchPoint &b) {
              if (a.pos.z != b.pos.z)
                return a.pos.z < b.pos.z;
              if (a.pos.x != b.pos.x)
                return a.pos.x < b.pos.x;
              if (a.grid.z != b.grid.z)
                return a.grid.z < b.grid.z;
              return a.grid.x < b.grid.x;
            });
}

auto makeQuad(const SearchPoint &a, const SearchPoint &b, const SearchPoint &c,
              const SearchPoint &d) -> RankedQuad {
  RankedQuad quad{{a, b, c, d}, 0, 0, 0};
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
  std::sort(quad.points.begin(), quad.points.end(), pointLess);
  quad.spanX = (std::uint32_t)(maxX - minX);
  quad.spanZ = (std::uint32_t)(maxZ - minZ);
  quad.distance1 = (std::uint64_t)quad.spanX + quad.spanZ;
  return quad;
}

template <typename T, typename Cmp>
void pushTopN(std::priority_queue<T, std::vector<T>, Cmp> *heap, T value,
              int limit) {
  if (limit <= 0)
    return;
  if ((int)heap->size() < limit) {
    heap->push(std::move(value));
    return;
  }
  if (Cmp{}(value, heap->top())) {
    heap->pop();
    heap->push(std::move(value));
  }
}

auto writeNearest(const SearchSummary &summary, int originX, int originZ,
                  StructureSearchEntry *out, int nout) -> int {
  if (out == nullptr || nout <= 0 || summary.points.empty())
    return 0;

  std::priority_queue<RankedEntry, std::vector<RankedEntry>, EntryHeapLess>
      heap;
  for (const SearchPoint &point : summary.points) {
    pushTopN(&heap,
             RankedEntry{point.pos, point.grid,
                         distance2(point.pos, {originX, originZ})},
             nout);
  }

  std::vector<RankedEntry> ranked;
  ranked.reserve(heap.size());
  while (!heap.empty()) {
    ranked.push_back(heap.top());
    heap.pop();
  }
  std::sort(ranked.begin(), ranked.end(), entryLess);
  for (size_t i = 0; i < ranked.size(); i++)
    out[i] = {ranked[i].pos, ranked[i].grid, ranked[i].distance2};
  return static_cast<int>(ranked.size());
}

void seedPairHeapFromOrder(
    const std::vector<SearchPoint> &points, int window, int originX,
    int originZ, std::uint64_t maxPairSq,
    std::priority_queue<RankedPair, std::vector<RankedPair>, PairHeapLess>
        *heap,
    int limit) {
  const int n = static_cast<int>(points.size());
  for (int i = 0; i < n; i++) {
    const int end = std::min(n, i + 1 + window);
    for (int j = i + 1; j < end; j++) {
      RankedPair pair{
          points[i].pos,
          points[j].pos,
          points[i].grid,
          points[j].grid,
          distance2(points[i].pos, points[j].pos),
          centerMetric(points[i].pos, points[j].pos, originX, originZ)};
      if (maxPairSq != std::numeric_limits<std::uint64_t>::max() &&
          pair.distance2 > maxPairSq)
        continue;
      if (posLess(pair.second, pair.first)) {
        std::swap(pair.first, pair.second);
        std::swap(pair.firstGrid, pair.secondGrid);
      }
      pushTopN(heap, pair, limit);
    }
  }
}

auto findPairBound(const std::vector<SearchPoint> &points, int originX,
                   int originZ, int nout, int maxPairDistance)
    -> std::uint64_t {
  if (points.size() < 2 || nout <= 0)
    return 0;

  const std::uint64_t maxPairSq =
      maxPairDistance > 0 ? sq64(maxPairDistance)
                          : std::numeric_limits<std::uint64_t>::max();
  std::priority_queue<RankedPair, std::vector<RankedPair>, PairHeapLess> heap;
  const int seedLimit = std::max(nout, kPairSeedFloor);

  if (points.size() <= 4096) {
    seedPairHeapFromOrder(points, static_cast<int>(points.size()), originX,
                          originZ, maxPairSq, &heap, seedLimit);
    if (heap.empty())
      return 0;
    if (maxPairSq < std::numeric_limits<std::uint64_t>::max())
      return std::min(maxPairSq, heap.top().distance2);
    return heap.top().distance2;
  }

  const int window = std::min<int>(static_cast<int>(points.size()) - 1,
                                   std::max(kPairSeedWindow, nout * 4));
  seedPairHeapFromOrder(points, window, originX, originZ, maxPairSq, &heap,
                        seedLimit);
  std::vector<SearchPoint> byZ = points;
  std::sort(byZ.begin(), byZ.end(),
            [](const SearchPoint &a, const SearchPoint &b) {
              if (a.pos.z != b.pos.z)
                return a.pos.z < b.pos.z;
              return a.pos.x < b.pos.x;
            });
  seedPairHeapFromOrder(byZ, window, originX, originZ, maxPairSq, &heap,
                        seedLimit);
  if (heap.empty())
    return 0;
  if (maxPairSq < std::numeric_limits<std::uint64_t>::max())
    return std::min(maxPairSq, heap.top().distance2);
  return heap.top().distance2;
}

auto maxPairSearchLimit(const std::vector<SearchPoint> &points,
                        int maxPairDistance) -> std::uint64_t {
  if (points.size() < 2)
    return 0;
  if (maxPairDistance > 0)
    return sq64(maxPairDistance);
  int minZ = points[0].pos.z;
  int maxZ = points[0].pos.z;
  for (const SearchPoint &point : points) {
    minZ = std::min(minZ, point.pos.z);
    maxZ = std::max(maxZ, point.pos.z);
  }
  return sq64((std::int64_t)points.back().pos.x - points.front().pos.x) +
         sq64((std::int64_t)maxZ - minZ);
}

auto estimatedPairStartBound(const std::vector<SearchPoint> &points,
                             std::uint64_t maxSq) -> std::uint64_t {
  if (points.size() < 2 || maxSq == 0)
    return 0;
  int minZ = points[0].pos.z;
  int maxZ = points[0].pos.z;
  for (const SearchPoint &point : points) {
    minZ = std::min(minZ, point.pos.z);
    maxZ = std::max(maxZ, point.pos.z);
  }
  const long double spanX = (long double)std::max<std::int64_t>(
      1, (std::int64_t)points.back().pos.x - points.front().pos.x);
  const long double spanZ =
      (long double)std::max<std::int64_t>(1, (std::int64_t)maxZ - minZ);
  const long double area = spanX * spanZ;
  const long double dist = std::max<long double>(
      32.0L, std::sqrt(area / (long double)points.size()) * 2.0L);
  const std::uint64_t estimate = (std::uint64_t)std::llround(dist * dist);
  return std::min(maxSq, std::max<std::uint64_t>(1, estimate));
}

auto growPairBound(std::uint64_t boundSq, std::uint64_t maxSq)
    -> std::uint64_t {
  if (boundSq >= maxSq)
    return maxSq;
  if (boundSq == 0)
    return std::min<std::uint64_t>(maxSq, 4096);
  const long double bound = std::sqrt((long double)boundSq);
  const long double nextBound = bound * 2.0L + 64.0L;
  const std::uint64_t nextSq =
      (std::uint64_t)std::llround(nextBound * nextBound);
  const std::uint64_t next = std::min(maxSq, std::max(boundSq + 1, nextSq));
  return next <= boundSq ? maxSq : next;
}

auto collectPairsWithinBound(const std::vector<SearchPoint> &points,
                             const ValCtx &ctx, int originX, int originZ,
                             int nout, std::uint64_t searchBoundSq,
                             int threadsUsed,
                             std::vector<std::atomic<std::uint8_t>> *states)
    -> std::vector<RankedPair> {
  unsigned threadCount = threadsUsed > 0 ? (unsigned)threadsUsed : 1;
  if (threadCount > points.size())
    threadCount = (unsigned)points.size();
  if (threadCount == 0)
    threadCount = 1;

  std::atomic<std::uint64_t> globalBound(searchBoundSq);
  std::vector<
      std::priority_queue<RankedPair, std::vector<RankedPair>, PairHeapLess>>
      localHeaps(threadCount);
  std::vector<std::thread> workers;
  workers.reserve(threadCount > 0 ? threadCount - 1 : 0);

  auto runRange = [&](unsigned tid) {
    Generator generator{};
    Generator *gp = makeValGen(ctx, &generator);
    const int n = static_cast<int>(points.size());
    const int begin = (int)((std::int64_t)n * tid / threadCount);
    const int end = (int)((std::int64_t)n * (tid + 1) / threadCount);
    auto &heap = localHeaps[tid];
    for (int i = begin; i < end; i++) {
      const SearchPoint &a = points[i];
      bool checkedA = false;
      bool validA = false;
      for (int j = i + 1; j < n; j++) {
        const std::uint64_t bound = globalBound.load(std::memory_order_relaxed);
        const std::int64_t dx = (std::int64_t)points[j].pos.x - a.pos.x;
        const std::uint64_t dxSq = sq64(dx);
        if (dxSq > bound)
          break;
        const std::uint64_t dzSq =
            sq64((std::int64_t)points[j].pos.z - a.pos.z);
        if (dzSq > bound)
          continue;
        const std::uint64_t pairSq = dxSq + dzSq;
        if (pairSq > bound)
          continue;
        if (!checkedA) {
          validA = ensurePtOk(ctx, states, i, a, gp);
          checkedA = true;
          if (!validA)
            break;
        }
        if (!ensurePtOk(ctx, states, j, points[j], gp))
          continue;
        RankedPair pair{
            a.pos,  points[j].pos,
            a.grid, points[j].grid,
            pairSq, centerMetric(a.pos, points[j].pos, originX, originZ)};
        if (posLess(pair.second, pair.first)) {
          std::swap(pair.first, pair.second);
          std::swap(pair.firstGrid, pair.secondGrid);
        }
        pushTopN(&heap, pair, nout);
        if ((int)heap.size() >= nout)
          tightenBound(&globalBound, heap.top().distance2);
      }
    }
  };

  for (unsigned t = 1; t < threadCount; t++)
    workers.emplace_back(runRange, t);
  runRange(0);
  for (auto &worker : workers)
    worker.join();

  std::priority_queue<RankedPair, std::vector<RankedPair>, PairHeapLess> heap;
  for (auto &local : localHeaps) {
    while (!local.empty()) {
      pushTopN(&heap, local.top(), nout);
      local.pop();
    }
  }

  std::vector<RankedPair> ranked;
  ranked.reserve(heap.size());
  while (!heap.empty()) {
    ranked.push_back(heap.top());
    heap.pop();
  }
  std::sort(ranked.begin(), ranked.end(), pairLess);
  return ranked;
}

auto findNearestPairs(const SearchSummary &summary, std::uint64_t seed, int mc,
                      int structureType, std::uint32_t flags, int originX,
                      int originZ, StructurePair *out, int nout,
                      int maxPairDistance, int threadsUsed) -> int {
  if (out == nullptr || nout <= 0 || summary.points.size() < 2)
    return 0;

  std::vector<SearchPoint> points = summary.points;
  sortPointsByX(&points);
  const ValCtx ctx = makeValCtx(seed, mc, structureType, flags);
  std::vector<std::atomic<std::uint8_t>> states(points.size());
  for (auto &state : states)
    state.store(0, std::memory_order_relaxed);

  const std::uint64_t maxSq = maxPairSearchLimit(points, maxPairDistance);
  if (maxSq == 0)
    return 0;
  std::uint64_t boundSq = std::min(
      findPairBound(points, originX, originZ, nout, maxPairDistance), maxSq);
  if (boundSq == 0)
    boundSq = estimatedPairStartBound(points, maxSq);

  std::vector<RankedPair> ranked;
  for (;;) {
    ranked = collectPairsWithinBound(points, ctx, originX, originZ, nout,
                                     boundSq, threadsUsed, &states);
    if ((int)ranked.size() >= nout || boundSq >= maxSq)
      break;
    boundSq = growPairBound(boundSq, maxSq);
  }

  for (size_t i = 0; i < ranked.size(); i++) {
    out[i] = {
        ranked[i].first,      ranked[i].second,    ranked[i].firstGrid,
        ranked[i].secondGrid, ranked[i].distance2,
    };
  }
  return static_cast<int>(ranked.size());
}

void seedQuadHeapFromOrder(
    const std::vector<SearchPoint> &points, int window,
    std::priority_queue<RankedQuad, std::vector<RankedQuad>, QuadHeapLess>
        *heap,
    int limit) {
  if (limit <= 0)
    return;
  const int n = static_cast<int>(points.size());
  window = std::min(window, n);
  for (int i = 0; i + 3 < n; i++) {
    const int end = std::min(n, i + window);
    for (int j = i + 1; j + 2 < end; j++) {
      for (int k = j + 1; k + 1 < end; k++) {
        for (int l = k + 1; l < end; l++)
          pushTopN(heap, makeQuad(points[i], points[j], points[k], points[l]),
                   limit);
      }
    }
  }
}

auto findQuadBound(const std::vector<SearchPoint> &points, int nout)
    -> std::uint64_t {
  if (points.size() < 4 || nout <= 0)
    return std::numeric_limits<std::uint64_t>::max();

  constexpr int kSeedWindow = 12;
  std::priority_queue<RankedQuad, std::vector<RankedQuad>, QuadHeapLess> heap;
  seedQuadHeapFromOrder(points, kSeedWindow, &heap, nout);
  if (heap.size() < (size_t)nout && points.size() <= 24)
    seedQuadHeapFromOrder(points, (int)points.size(), &heap, nout);
  return heap.size() < (size_t)nout ? std::numeric_limits<std::uint64_t>::max()
                                    : heap.top().distance1;
}

auto findNearestQuads(const SearchSummary &summary, StructureQuad *out,
                      int nout, int threadsUsed) -> int {
  if (out == nullptr || nout <= 0 || summary.points.size() < 4)
    return 0;

  std::vector<SearchPoint> points = summary.points;
  sortPointsByX(&points);

  const std::uint64_t initialBound = findQuadBound(points, nout);
  std::atomic<std::uint64_t> globalBound(initialBound);

  unsigned threadCount = threadsUsed > 0 ? (unsigned)threadsUsed : 1;
  if (threadCount > points.size())
    threadCount = (unsigned)points.size();
  if (threadCount == 0)
    threadCount = 1;

  std::vector<
      std::priority_queue<RankedQuad, std::vector<RankedQuad>, QuadHeapLess>>
      localHeaps(threadCount);
  std::vector<std::thread> workers;
  workers.reserve(threadCount > 0 ? threadCount - 1 : 0);

  auto runRange = [&](unsigned tid) {
    const int n = static_cast<int>(points.size());
    const int begin = (int)((std::int64_t)n * tid / threadCount);
    const int end = (int)((std::int64_t)n * (tid + 1) / threadCount);
    auto &heap = localHeaps[tid];
    std::vector<int> candidates;
    candidates.reserve(256);

    for (int i = begin; i < end; i++) {
      if (n - i < 4)
        break;

      std::uint64_t bound = globalBound.load(std::memory_order_relaxed);
      int limitX = n;
      if (bound != std::numeric_limits<std::uint64_t>::max()) {
        const std::int64_t maxX =
            (std::int64_t)points[i].pos.x + (std::int64_t)bound;
        limitX = (int)(std::upper_bound(
                           points.begin() + i + 1, points.end(), maxX,
                           [](std::int64_t value, const SearchPoint &point) {
                             return value < point.pos.x;
                           }) -
                       points.begin());
      }

      candidates.clear();
      for (int j = i + 1; j < limitX; j++) {
        bound = globalBound.load(std::memory_order_relaxed);
        if (bound != std::numeric_limits<std::uint64_t>::max()) {
          const std::int64_t dz =
              (std::int64_t)points[j].pos.z - points[i].pos.z;
          const std::uint64_t adz = (std::uint64_t)(dz < 0 ? -dz : dz);
          if (adz > bound)
            continue;
        }
        candidates.push_back(j);
      }
      if (candidates.size() < 3)
        continue;

      for (int rc = 2; rc < (int)candidates.size(); rc++) {
        const int idxC = candidates[rc];
        bound = globalBound.load(std::memory_order_relaxed);
        const std::uint64_t width =
            (std::uint64_t)((std::int64_t)points[idxC].pos.x - points[i].pos.x);
        if (bound != std::numeric_limits<std::uint64_t>::max() && width > bound)
          break;

        const int minZIC = std::min(points[i].pos.z, points[idxC].pos.z);
        const int maxZIC = std::max(points[i].pos.z, points[idxC].pos.z);
        const std::uint64_t base = width + (std::uint64_t)(maxZIC - minZIC);
        if (bound != std::numeric_limits<std::uint64_t>::max() && base > bound)
          continue;

        for (int ra = 0; ra < rc - 1; ra++) {
          const int idxA = candidates[ra];
          const int minZA = std::min(minZIC, points[idxA].pos.z);
          const int maxZA = std::max(maxZIC, points[idxA].pos.z);
          bound = globalBound.load(std::memory_order_relaxed);
          const std::uint64_t partial = width + (std::uint64_t)(maxZA - minZA);
          if (bound != std::numeric_limits<std::uint64_t>::max() &&
              partial > bound)
            continue;

          for (int rb = ra + 1; rb < rc; rb++) {
            const int idxB = candidates[rb];
            const int minZ = std::min(minZA, points[idxB].pos.z);
            const int maxZ = std::max(maxZA, points[idxB].pos.z);
            bound = globalBound.load(std::memory_order_relaxed);
            const std::uint64_t distance1 =
                width + (std::uint64_t)(maxZ - minZ);
            if (bound != std::numeric_limits<std::uint64_t>::max() &&
                distance1 > bound)
              continue;

            pushTopN(
                &heap,
                makeQuad(points[i], points[idxA], points[idxB], points[idxC]),
                nout);
            if ((int)heap.size() >= nout)
              tightenBound(&globalBound, heap.top().distance1);
          }
        }
      }
    }
  };

  for (unsigned t = 1; t < threadCount; t++)
    workers.emplace_back(runRange, t);
  runRange(0);
  for (auto &worker : workers)
    worker.join();

  std::priority_queue<RankedQuad, std::vector<RankedQuad>, QuadHeapLess> heap;
  for (auto &local : localHeaps) {
    while (!local.empty()) {
      pushTopN(&heap, local.top(), nout);
      local.pop();
    }
  }

  std::vector<RankedQuad> ranked;
  ranked.reserve(heap.size());
  while (!heap.empty()) {
    ranked.push_back(heap.top());
    heap.pop();
  }
  std::sort(ranked.begin(), ranked.end(), quadLess);
  for (size_t i = 0; i < ranked.size(); i++) {
    out[i] = {
        ranked[i].points[0].pos,  ranked[i].points[1].pos,
        ranked[i].points[2].pos,  ranked[i].points[3].pos,
        ranked[i].points[0].grid, ranked[i].points[1].grid,
        ranked[i].points[2].grid, ranked[i].points[3].grid,
        ranked[i].distance1,      ranked[i].spanX,
        ranked[i].spanZ,
    };
  }
  return static_cast<int>(ranked.size());
}

} // namespace cubiomes::structure_detail

extern "C" int findStructuresParallel(std::uint64_t seed, int mc,
                                      int structureType, int gridX0, int gridZ0,
                                      int gridX1, int gridZ1, Pos *out,
                                      int nout, std::uint32_t flags,
                                      StructureSearchStats *stats) {
  const bool storePositions = out != nullptr && nout > 0;
  const auto summary = cubiomes::structure_detail::runSearch(
      seed, mc, structureType, gridX0, gridZ0, gridX1, gridZ1, flags,
      storePositions);
  cubiomes::structure_detail::fillStats(summary, stats, 0);
  if (storePositions) {
    const int written = std::min(nout, (int)summary.points.size());
    for (int i = 0; i < written; i++)
      out[i] = summary.points[i].pos;
  }
  return summary.structuresFound;
}

extern "C" int findNearestStructuresParallel(
    std::uint64_t seed, int mc, int structureType, int gridX0, int gridZ0,
    int gridX1, int gridZ1, int originX, int originZ, StructureSearchEntry *out,
    int nout, std::uint32_t flags, StructureSearchStats *stats) {
  const auto summary = cubiomes::structure_detail::runSearch(
      seed, mc, structureType, gridX0, gridZ0, gridX1, gridZ1, flags, true);
  const int written = cubiomes::structure_detail::writeNearest(
      summary, originX, originZ, out, nout);
  cubiomes::structure_detail::fillStats(summary, stats, 0);
  return written;
}

extern "C" int findNearestStructurePairsParallel(
    std::uint64_t seed, int mc, int structureType, int gridX0, int gridZ0,
    int gridX1, int gridZ1, int originX, int originZ, StructurePair *out,
    int nout, int maxPairDistance, std::uint32_t flags,
    StructureSearchStats *stats) {
  const std::uint32_t scanFlags = flags & ~STRUCTURE_SEARCH_REQUIRE_VIABLE;
  const auto summary = cubiomes::structure_detail::runSearch(
      seed, mc, structureType, gridX0, gridZ0, gridX1, gridZ1, scanFlags, true);
  const int written = cubiomes::structure_detail::findNearestPairs(
      summary, seed, mc, structureType, flags, originX, originZ, out, nout,
      maxPairDistance, summary.threadsUsed);
  cubiomes::structure_detail::fillStats(summary, stats, written);
  return written;
}

extern "C" int findNearestStructureQuadsParallel(std::uint64_t seed, int mc,
                                                 int structureType, int gridX0,
                                                 int gridZ0, int gridX1,
                                                 int gridZ1, StructureQuad *out,
                                                 int nout, std::uint32_t flags,
                                                 StructureSearchStats *stats) {
  const auto summary = cubiomes::structure_detail::runSearch(
      seed, mc, structureType, gridX0, gridZ0, gridX1, gridZ1, flags, true);
  const int written = cubiomes::structure_detail::findNearestQuads(
      summary, out, nout, summary.threadsUsed);
  cubiomes::structure_detail::fillStats(summary, stats, written);
  return written;
}
