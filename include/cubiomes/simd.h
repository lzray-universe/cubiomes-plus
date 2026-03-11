#pragma once

#include "rng.h"

#if defined(__cplusplus)

#include <cstdint>

namespace cubiomes::simd_detail{

enum class SimdKind : std::uint32_t{
	Scalar=0,
	Avx2=1,
	Avx512=2,
};

using Dist6Fn=std::uint64_t (*)(const std::uint64_t np[6],
								const std::uint64_t lo[6],
								const std::uint64_t hi[6]);
using GridTransformFn=void (*)(const int*gridX,const int*gridZ,
							  const int*chunkX,const int*chunkZ,int count,
							  int regionSize,int*outX,int*outZ);
using AllEq32Fn=bool (*)(const int*data,int count,int value);

struct SimdDispatch{
	Dist6Fn dist6;
	GridTransformFn gridTransform;
	AllEq32Fn allEq32;
	SimdKind kind;
};

const SimdDispatch&getSimdDispatch() noexcept;

std::uint64_t dist6Scalar(const std::uint64_t np[6],const std::uint64_t lo[6],
						  const std::uint64_t hi[6]) noexcept;
std::uint64_t dist6Avx2(const std::uint64_t np[6],const std::uint64_t lo[6],
						const std::uint64_t hi[6]) noexcept;
std::uint64_t dist6Avx512(const std::uint64_t np[6],const std::uint64_t lo[6],
						  const std::uint64_t hi[6]) noexcept;

void transformGridScalar(const int*gridX,const int*gridZ,const int*chunkX,
						 const int*chunkZ,int count,int regionSize,int*outX,
						 int*outZ) noexcept;
void transformGridAvx2(const int*gridX,const int*gridZ,const int*chunkX,
					   const int*chunkZ,int count,int regionSize,int*outX,
					   int*outZ) noexcept;
void transformGridAvx512(const int*gridX,const int*gridZ,const int*chunkX,
						 const int*chunkZ,int count,int regionSize,int*outX,
						 int*outZ) noexcept;
bool allEqScalar(const int*data,int count,int value) noexcept;
bool allEqAvx2(const int*data,int count,int value) noexcept;
bool allEqAvx512(const int*data,int count,int value) noexcept;

} 

#endif
