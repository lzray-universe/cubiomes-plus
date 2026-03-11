// Based on cubiomes (https://github.com/Cubitect/cubiomes)
// Original work Copyright (c) 2020 Cubitect, licensed under MIT
// Modified work Copyright (c) 2025 lzray-universe

#include "simd.h"

#include <cstdint>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace cubiomes::simd_detail{

std::uint64_t dist6Scalar(const std::uint64_t np[6],const std::uint64_t lo[6],
						  const std::uint64_t hi[6]) noexcept{
	std::uint64_t ds=0;
	for(int i=0;i<6;i++){
		const std::uint64_t a=np[i]-hi[i];
		const std::uint64_t b=lo[i]-np[i];
		const std::uint64_t d=(std::int64_t)a>0?a:(std::int64_t)b>0?b:0;
		ds+=d*d;
	}
	return ds;
}

void transformGridScalar(const int*gridX,const int*gridZ,const int*chunkX,
						 const int*chunkZ,int count,int regionSize,int*outX,
						 int*outZ) noexcept{
	for(int i=0;i<count;i++){
		const std::int64_t bx=((std::int64_t)gridX[i]*regionSize+chunkX[i])<<4;
		const std::int64_t bz=((std::int64_t)gridZ[i]*regionSize+chunkZ[i])<<4;
		outX[i]=(int)bx;
		outZ[i]=(int)bz;
	}
}

bool allEqScalar(const int*data,int count,int value) noexcept{
	for(int i=0;i<count;i++){
		if(data[i]!=value)
			return false;
	}
	return true;
}

namespace{

#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
bool hasOsAvxState() noexcept{
	int regs[4]={0,0,0,0};
	__cpuid(regs,1);
	const bool osxsave=(regs[2]&(1<<27))!=0;
	const bool avx=(regs[2]&(1<<28))!=0;
	if(!osxsave||!avx)
		return false;
	const unsigned __int64 xcr0=_xgetbv(0);
	return (xcr0&0x6)==0x6;
}

bool hasOsAvx512State() noexcept{
	const unsigned __int64 xcr0=_xgetbv(0);
	return (xcr0&0xE6)==0xE6;
}
#endif

SimdDispatch makeDispatch() noexcept{
	SimdDispatch dispatch{
		dist6Scalar,transformGridScalar,allEqScalar,SimdKind::Scalar};
#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
	if(!hasOsAvxState())
		return dispatch;

	int regs[4]={0,0,0,0};
	__cpuidex(regs,7,0);
	const bool hasAvx2=(regs[1]&(1<<5))!=0;
	const bool hasAvx512f=(regs[1]&(1<<16))!=0;
	if(hasAvx512f&&hasOsAvx512State()){
		dispatch.dist6=dist6Avx512;
		dispatch.gridTransform=transformGridAvx512;
		dispatch.allEq32=allEqAvx512;
		dispatch.kind=SimdKind::Avx512;
		return dispatch;
	}
	if(hasAvx2){
		dispatch.dist6=dist6Avx2;
		dispatch.gridTransform=transformGridAvx2;
		dispatch.allEq32=allEqAvx2;
		dispatch.kind=SimdKind::Avx2;
	}
#endif
	return dispatch;
}

} 

const SimdDispatch&getSimdDispatch() noexcept{
	static const SimdDispatch dispatch=makeDispatch();
	return dispatch;
}

} 
