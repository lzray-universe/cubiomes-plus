// Based on cubiomes (https://github.com/Cubitect/cubiomes)
// Original work Copyright (c) 2020 Cubitect, licensed under MIT
// Modified work Copyright (c) 2025 lzray-universe

#include "simd.h"

#include <cstdint>

#if defined(__AVX512F__)
#include <immintrin.h>
#endif

namespace cubiomes::simd_detail{

std::uint64_t dist6Avx512(const std::uint64_t np[6],const std::uint64_t lo[6],
						  const std::uint64_t hi[6]) noexcept{
#if !defined(__AVX512F__)
	return dist6Avx2(np,lo,hi);
#else
	alignas(64) std::int32_t npv[16]={0};
	alignas(64) std::int32_t lov[16]={0};
	alignas(64) std::int32_t hiv[16]={0};
	for(int i=0;i<6;i++){
		npv[i]=static_cast<std::int32_t>(static_cast<std::int64_t>(np[i]));
		lov[i]=static_cast<std::int32_t>(static_cast<std::int64_t>(lo[i]));
		hiv[i]=static_cast<std::int32_t>(static_cast<std::int64_t>(hi[i]));
	}

	const __m512i vnp=_mm512_load_si512(npv);
	const __m512i vlo=_mm512_load_si512(lov);
	const __m512i vhi=_mm512_load_si512(hiv);
	const __m512i va=_mm512_sub_epi32(vnp,vhi);
	const __m512i vb=_mm512_sub_epi32(vlo,vnp);
	const __m512i vd=
		_mm512_max_epi32(_mm512_max_epi32(va,vb),_mm512_setzero_si512());

	alignas(64) std::int32_t dv[16];
	_mm512_store_si512(dv,vd);

	std::uint64_t ds=0;
	for(int i=0;i<6;i++){
		const std::uint64_t d=static_cast<std::uint64_t>(dv[i]);
		ds+=d*d;
	}
	return ds;
#endif
}

void transformGridAvx512(const int*gridX,const int*gridZ,const int*chunkX,
						 const int*chunkZ,int count,int regionSize,int*outX,
						 int*outZ) noexcept{
#if !defined(__AVX512F__)
	transformGridAvx2(gridX,gridZ,chunkX,chunkZ,count,regionSize,outX,outZ);
#else
	const __m512i vrs=_mm512_set1_epi32(regionSize);
	const int lanes=16;
	int i=0;
	for(;i+lanes<=count;i+=lanes){
		const __m512i vrx=
			_mm512_loadu_si512(reinterpret_cast<const void*>(gridX+i));
		const __m512i vrz=
			_mm512_loadu_si512(reinterpret_cast<const void*>(gridZ+i));
		const __m512i vcx=
			_mm512_loadu_si512(reinterpret_cast<const void*>(chunkX+i));
		const __m512i vcz=
			_mm512_loadu_si512(reinterpret_cast<const void*>(chunkZ+i));
		const __m512i vbxc=_mm512_add_epi32(_mm512_mullo_epi32(vrx,vrs),vcx);
		const __m512i vbzc=_mm512_add_epi32(_mm512_mullo_epi32(vrz,vrs),vcz);
		const __m512i vbx=_mm512_slli_epi32(vbxc,4);
		const __m512i vbz=_mm512_slli_epi32(vbzc,4);
		_mm512_storeu_si512(reinterpret_cast<void*>(outX+i),vbx);
		_mm512_storeu_si512(reinterpret_cast<void*>(outZ+i),vbz);
	}
	if(i<count){
		transformGridAvx2(gridX+i,gridZ+i,chunkX+i,chunkZ+i,count-i,regionSize,
						  outX+i,outZ+i);
	}
#endif
}

bool allEqAvx512(const int*data,int count,int value) noexcept{
#if !defined(__AVX512F__)
	return allEqAvx2(data,count,value);
#else
	const __m512i v=_mm512_set1_epi32(value);
	const int lanes=16;
	int i=0;
	for(;i+lanes<=count;i+=lanes){
		const __m512i cur=
			_mm512_loadu_si512(reinterpret_cast<const void*>(data+i));
		if(_mm512_cmpeq_epi32_mask(cur,v)!=0xFFFFu)
			return false;
	}
	return allEqAvx2(data+i,count-i,value);
#endif
}

} 
