#pragma once



#include "finders.h"

#include<math.h>
#include<stdio.h>

#if defined(__cplusplus)
extern "C"{
#endif


static const uint64_t low20QuadIdeal[]={0x43f18,0xc751a,0xf520a,0};

static const uint64_t low20QuadClassic[]={0x43f18,0x79a0a,0xc751a,0xf520a,0};

static const uint64_t low20QuadHutNormal[]={0x43f18,0x65118,0x75618,0x79a0a,
											0x89718,0x9371a,0xa5a08,0xb5e18,
											0xc751a,0xf520a,0};

static const uint64_t low20QuadHutBarely[]={
	0x1272d,0x17908,0x367b9,0x43f18,0x487c9,0x487ce,0x50aa7,0x647b5,
	0x65118,0x75618,0x79a0a,0x89718,0x9371a,0x967ec,0xa3d0a,0xa5918,
	0xa591d,0xa5a08,0xb5e18,0xc6749,0xc6d9a,0xc751a,0xd7108,0xd717a,
	0xe2739,0xe9918,0xee1c4,0xf520a,0};

enum{ CST_NONE,CST_IDEAL,CST_CLASSIC,CST_NORMAL,CST_BARELY };
int getQuadHutCst(uint64_t low20);

static inline float isQuadBase(const StructureConfig sconf,uint64_t seed,
							   int radius);

static inline ATTR(always_inline,const) float isQuadBaseFeature24Classic(
	const StructureConfig sconf,uint64_t seed);

static inline ATTR(always_inline,
				   const) float isQuadBaseFeature24(const StructureConfig sconf,
													uint64_t seed,int ax,int ay,
													int az);

static inline ATTR(always_inline,
				   const) float isQuadBaseFeature(const StructureConfig sconf,
												  uint64_t seed,int ax,int ay,
												  int az,int radius);

static inline ATTR(always_inline,
				   const) float isQuadBaseLarge(const StructureConfig sconf,
												uint64_t seed,int ax,int ay,
												int az,int radius);

int searchAll48(uint64_t**seedbuf,uint64_t*buflen,const char*path,int threads,
				const uint64_t*lowBits,int lowBitN,
				int (*check)(uint64_t s48,void*data),void*data,
				volatile char*stop);

Pos getOptimalAfk(Pos p[4],int ax,int ay,int az,int*spcnt);

int scanForQuads(const StructureConfig sconf,int radius,uint64_t s48,
				 const uint64_t*lowBits,int lowBitN,uint64_t salt,int x,int z,
				 int w,int h,Pos*qplist,int n);


static ATTR(const) float getEnclosingRadius(int x0,int z0,int x1,int z1,int x2,
											int z2,int x3,int z3,int ax,int ay,
											int az,int reg,int gap){

	x0=(x0<<4);
	z0=(z0<<4);
	x1=((reg+x1)<<4)+ax;
	z1=((reg+z1)<<4)+az;
	x2=((reg+x2)<<4)+ax;
	z2=(z2<<4);
	x3=(x3<<4);
	z3=((reg+z3)<<4)+az;

	int sqrad=0x7fffffff;

	int cbx0=(x1>x2?x1:x2)-gap;
	int cbz0=(z1>z3?z1:z3)-gap;
	int cbx1=(x0<x3?x0:x3)+gap;
	int cbz1=(z0<z2?z0:z2)+gap;
	int x,z;

	for(z=cbz0;z<=cbz1;z++){
		for(x=cbx0;x<=cbx1;x++){
			int sq=0;
			int s;
			s=(x-x0)*(x-x0)+(z-z0)*(z-z0);
			if(s>sq)
				sq=s;
			s=(x-x1)*(x-x1)+(z-z1)*(z-z1);
			if(s>sq)
				sq=s;
			s=(x-x2)*(x-x2)+(z-z2)*(z-z2);
			if(s>sq)
				sq=s;
			s=(x-x3)*(x-x3)+(z-z3)*(z-z3);
			if(s>sq)
				sq=s;
			if(sq<sqrad)
				sqrad=sq;
		}
	}

	return sqrad<0x7fffffff?sqrtf(sqrad+ay*ay/4.0f):0xffff;
}

static inline float isQuadBase(const StructureConfig sconf,uint64_t seed,
							   int radius){
	switch(sconf.structType){
	case Swamp_Hut:
		if(radius==128)
			return isQuadBaseFeature24(sconf,seed,7+1,7+1,9+1);
		else
			return isQuadBaseFeature(sconf,seed,7+1,7+1,9+1,radius);
	case Desert_Pyramid:
	case Jungle_Pyramid:
	case Igloo:
	case Village:

		if(radius==128)
			return isQuadBaseFeature24(sconf,seed,0,0,0);
		else
			return isQuadBaseFeature(sconf,seed,0,0,0,radius);

	case Outpost:

		return isQuadBaseFeature(sconf,seed,72,54,72,radius);

	case Monument:
		return isQuadBaseLarge(sconf,seed,58,23,58,radius);

	case Ocean_Ruin:
	case Shipwreck:
	case Ruined_Portal:
		return isQuadBaseFeature(sconf,seed,0,0,0,radius);

	default:
		fprintf(stderr,"isQuadBase: not implemented for structure type %d\n",
				sconf.structType);
		exit(-1);
	}

	return 0;
}

static inline ATTR(always_inline,
				   const) float isQuadBaseFeature24(const StructureConfig sconf,
													uint64_t seed,int ax,int ay,
													int az){
	seed+=sconf.salt;
	uint64_t s00=seed;
	uint64_t s11=341873128712ULL+132897987541ULL+seed;
	const uint64_t K=0x5deece66dULL;

	int x0,z0,x1,z1,x2,z2,x3,z3;
	int x,z;

	s00^=K;
	JAVA_NEXT_INT24(s00,x0);
	if likely(x0<20)
		return 0;
	JAVA_NEXT_INT24(s00,z0);
	if likely(z0<20)
		return 0;

	s11^=K;
	JAVA_NEXT_INT24(s11,x1);
	if likely(x1>x0-20)
		return 0;
	JAVA_NEXT_INT24(s11,z1);
	if likely(z1>z0-20)
		return 0;

	x=x1+32-x0;
	z=z1+32-z0;
	if(x*x+z*z>255)
		return 0;

	uint64_t s01=341873128712ULL+seed;
	uint64_t s10=132897987541ULL+seed;

	s01^=K;
	JAVA_NEXT_INT24(s01,x2);
	if likely(x2>=4)
		return 0;
	JAVA_NEXT_INT24(s01,z2);
	if likely(z2<20)
		return 0;

	s10^=K;
	JAVA_NEXT_INT24(s10,x3);
	if likely(x3<20)
		return 0;
	JAVA_NEXT_INT24(s10,z3);
	if likely(z3>=4)
		return 0;

	x=x2+32-x3;
	z=z3+32-z2;
	if(x*x+z*z>255)
		return 0;

	float sqrad=getEnclosingRadius(x0,z0,x1,z1,x2,z2,x3,z3,ax,ay,az,32,128);
	return sqrad<128?sqrad:0;
}

static inline ATTR(always_inline,const) float isQuadBaseFeature24Classic(
	const StructureConfig sconf,uint64_t seed){
	seed+=sconf.salt;
	uint64_t s00=seed;
	uint64_t s11=341873128712ULL+132897987541ULL+seed;
	const uint64_t K=0x5deece66dULL;
	int p;

	s00^=K;
	JAVA_NEXT_INT24(s00,p);
	if likely(p<22)
		return 0;
	JAVA_NEXT_INT24(s00,p);
	if likely(p<22)
		return 0;

	s11^=K;
	JAVA_NEXT_INT24(s11,p);
	if likely(p>1)
		return 0;
	JAVA_NEXT_INT24(s11,p);
	if likely(p>1)
		return 0;

	uint64_t s01=341873128712ULL+seed;
	uint64_t s10=132897987541ULL+seed;

	s01^=K;
	JAVA_NEXT_INT24(s01,p);
	if likely(p>1)
		return 0;
	JAVA_NEXT_INT24(s01,p);
	if likely(p<22)
		return 0;

	s10^=K;
	JAVA_NEXT_INT24(s10,p);
	if likely(p<22)
		return 0;
	JAVA_NEXT_INT24(s10,p);
	if likely(p>1)
		return 0;

	return 1;
}

static inline ATTR(always_inline,
				   const) float isQuadBaseFeature(const StructureConfig sconf,
												  uint64_t seed,int ax,int ay,
												  int az,int radius){
	seed+=sconf.salt;
	uint64_t s00=seed;
	uint64_t s11=341873128712ULL+132897987541ULL+seed;
	const uint64_t M=(1ULL<<48)-1;
	const uint64_t K=0x5deece66dULL;
	const uint64_t b=0xb;

	int x0,z0,x1,z1,x2,z2,x3,z3;
	int x,z;

	const int R=sconf.regionSize;
	const int C=sconf.chunkRange;
	int cd=radius/8;
	int rm=R-(int)sqrtf(cd*cd-(R-C+1)*(R-C+1));

	uint64_t s;

	s=s00^K;
	s=(s*K+b)&M;
	x0=(int)(s>>17)%C;
	if likely(x0<=rm)
		return 0;
	s=(s*K+b)&M;
	z0=(int)(s>>17)%C;
	if likely(z0<=rm)
		return 0;

	s=s11^K;
	s=(s*K+b)&M;
	x1=(int)(s>>17)%C;
	if likely(x1>=x0-rm)
		return 0;
	s=(s*K+b)&M;
	z1=(int)(s>>17)%C;
	if likely(z1>=z0-rm)
		return 0;

	x=x1+R-x0;
	z=z1+R-z0;
	if likely(x*x+z*z>cd*cd)
		return 0;

	uint64_t s01=341873128712ULL+seed;
	uint64_t s10=132897987541ULL+seed;

	s=s01^K;
	s=(s*K+b)&M;
	x2=(int)(s>>17)%C;
	if likely(x2>=C-rm)
		return 0;
	s=(s*K+b)&M;
	z2=(int)(s>>17)%C;
	if likely(z2<=rm)
		return 0;

	s=s10^K;
	s=(s*K+b)&M;
	x3=(int)(s>>17)%C;
	if likely(x3<=rm)
		return 0;
	s=(s*K+b)&M;
	z3=(int)(s>>17)%C;
	if likely(z3>=C-rm)
		return 0;

	x=x2+R-x3;
	z=z3+R-z2;
	if likely(x*x+z*z>cd*cd)
		return 0;

	float sqrad=getEnclosingRadius(x0,z0,x1,z1,x2,z2,x3,z3,ax,ay,az,
								   sconf.regionSize,radius);
	return sqrad<radius?sqrad:0;
}

static inline ATTR(always_inline,
				   const) float isQuadBaseLarge(const StructureConfig sconf,
												uint64_t seed,int ax,int ay,
												int az,int radius){

	const uint64_t M=(1ULL<<48)-1;
	const uint64_t K=0x5deece66dULL;
	const uint64_t b=0xb;

	seed+=sconf.salt;
	uint64_t s00=seed;
	uint64_t s01=341873128712ULL+seed;
	uint64_t s10=132897987541ULL+seed;
	uint64_t s11=341873128712ULL+132897987541ULL+seed;

	const int R=sconf.regionSize;
	const int C=sconf.chunkRange;
	int rm=(int)(2*R+((ax<az?ax:az)-2*radius+7)/8);

	uint64_t s;
	int p;
	int x0,z0,x1,z1,x2,z2,x3,z3;

	s=s00^K;
	s=(s*K+b)&M;
	p=(int)(s>>17)%C;
	s=(s*K+b)&M;
	p+=(int)(s>>17)%C;
	if likely(p<=rm)
		return 0;
	x0=p;
	s=(s*K+b)&M;
	p=(int)(s>>17)%C;
	s=(s*K+b)&M;
	p+=(int)(s>>17)%C;
	if likely(p<=rm)
		return 0;
	z0=p;

	s=s11^K;
	s=(s*K+b)&M;
	p=(int)(s>>17)%C;
	s=(s*K+b)&M;
	p+=(int)(s>>17)%C;
	if likely(p>x0-rm)
		return 0;
	x1=p;
	s=(s*K+b)&M;
	p=(int)(s>>17)%C;
	s=(s*K+b)&M;
	p+=(int)(s>>17)%C;
	if likely(p>z0-rm)
		return 0;
	z1=p;

	s=((x1-x0)>>1)*((x1-x0)>>1)+((z1-z0)>>1)*((z1-z0)>>1);
	if(s>(uint64_t)4*radius*radius)
		return 0;

	s=s01^K;
	s=(s*K+b)&M;
	p=(int)(s>>17)%C;
	s=(s*K+b)&M;
	p+=(int)(s>>17)%C;
	if likely(p>x0-rm)
		return 0;
	x2=p;
	s=(s*K+b)&M;
	p=(int)(s>>17)%C;
	s=(s*K+b)&M;
	p+=(int)(s>>17)%C;
	if likely(p<=rm)
		return 0;
	z2=p;

	s=s10^K;
	s=(s*K+b)&M;
	p=(int)(s>>17)%C;
	s=(s*K+b)&M;
	p+=(int)(s>>17)%C;
	if likely(p<=rm)
		return 0;
	x3=p;
	s=(s*K+b)&M;
	p=(int)(s>>17)%C;
	s=(s*K+b)&M;
	p+=(int)(s>>17)%C;
	if likely(p>z0-rm)
		return 0;
	z3=p;

	float sqrad=getEnclosingRadius(x0>>1,z0>>1,x1>>1,z1>>1,x2>>1,z2>>1,x3>>1,
								   z3>>1,ax,ay,az,sconf.regionSize,radius);
	return sqrad<radius?sqrad:0;
}

#if defined(__cplusplus)
}
#endif
