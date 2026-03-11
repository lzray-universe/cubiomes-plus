// Based on cubiomes (https://github.com/Cubitect/cubiomes)
// Original work Copyright (c) 2020 Cubitect, licensed under MIT
// Modified work Copyright (c) 2025 lzray-universe

#include "simd.h"

#include <cstdint>

#if defined(__AVX2__)
#include <immintrin.h>
#endif

namespace cubiomes::simd_detail{

std::uint64_t dist6Avx2(const std::uint64_t np[6],const std::uint64_t lo[6],
						const std::uint64_t hi[6]) noexcept{
#if !defined(__AVX2__)
	return dist6Scalar(np,lo,hi);
#else
	alignas(32) std::int32_t npv[8]={0,0,0,0,0,0,0,0};
	alignas(32) std::int32_t lov[8]={0,0,0,0,0,0,0,0};
	alignas(32) std::int32_t hiv[8]={0,0,0,0,0,0,0,0};
	for(int i=0;i<6;i++){
		npv[i]=static_cast<std::int32_t>(static_cast<std::int64_t>(np[i]));
		lov[i]=static_cast<std::int32_t>(static_cast<std::int64_t>(lo[i]));
		hiv[i]=static_cast<std::int32_t>(static_cast<std::int64_t>(hi[i]));
	}

	const __m256i vnp=_mm256_load_si256(reinterpret_cast<const __m256i*>(npv));
	const __m256i vlo=_mm256_load_si256(reinterpret_cast<const __m256i*>(lov));
	const __m256i vhi=_mm256_load_si256(reinterpret_cast<const __m256i*>(hiv));
	const __m256i va=_mm256_sub_epi32(vnp,vhi);
	const __m256i vb=_mm256_sub_epi32(vlo,vnp);
	const __m256i vd=_mm256_max_epi32(_mm256_max_epi32(va,vb),
									  _mm256_setzero_si256());

	alignas(32) std::int32_t dv[8];
	_mm256_store_si256(reinterpret_cast<__m256i*>(dv),vd);

	std::uint64_t ds=0;
	for(int i=0;i<6;i++){
		const std::uint64_t d=static_cast<std::uint64_t>(dv[i]);
		ds+=d*d;
	}
	return ds;
#endif
}

void transformGridAvx2(const int*gridX,const int*gridZ,const int*chunkX,
					   const int*chunkZ,int count,int regionSize,int*outX,
					   int*outZ) noexcept{
#if !defined(__AVX2__)
	transformGridScalar(gridX,gridZ,chunkX,chunkZ,count,regionSize,outX,outZ);
#else
	const __m256i vrs=_mm256_set1_epi32(regionSize);
	const int lanes=8;
	int i=0;
	for(;i+lanes<=count;i+=lanes){
		const __m256i vrx=
			_mm256_loadu_si256(reinterpret_cast<const __m256i*>(gridX+i));
		const __m256i vrz=
			_mm256_loadu_si256(reinterpret_cast<const __m256i*>(gridZ+i));
		const __m256i vcx=
			_mm256_loadu_si256(reinterpret_cast<const __m256i*>(chunkX+i));
		const __m256i vcz=
			_mm256_loadu_si256(reinterpret_cast<const __m256i*>(chunkZ+i));
		const __m256i vbxc=
			_mm256_add_epi32(_mm256_mullo_epi32(vrx,vrs),vcx);
		const __m256i vbzc=
			_mm256_add_epi32(_mm256_mullo_epi32(vrz,vrs),vcz);
		const __m256i vbx=_mm256_slli_epi32(vbxc,4);
		const __m256i vbz=_mm256_slli_epi32(vbzc,4);
		_mm256_storeu_si256(reinterpret_cast<__m256i*>(outX+i),vbx);
		_mm256_storeu_si256(reinterpret_cast<__m256i*>(outZ+i),vbz);
	}
	if(i<count){
		transformGridScalar(gridX+i,gridZ+i,chunkX+i,chunkZ+i,count-i,
							regionSize,outX+i,outZ+i);
	}
#endif
}

bool allEqAvx2(const int*data,int count,int value) noexcept{
#if !defined(__AVX2__)
	return allEqScalar(data,count,value);
#else
	const __m256i v=_mm256_set1_epi32(value);
	const int lanes=8;
	int i=0;
	for(;i+lanes<=count;i+=lanes){
		const __m256i cur=
			_mm256_loadu_si256(reinterpret_cast<const __m256i*>(data+i));
		const __m256i cmp=_mm256_cmpeq_epi32(cur,v);
		if(_mm256_movemask_epi8(cmp)!=-1)
			return false;
	}
	return allEqScalar(data+i,count-i,value);
#endif
}

} 
