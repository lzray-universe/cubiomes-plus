// Based on cubiomes (https://github.com/Cubitect/cubiomes)
// Original work Copyright (c) 2020 Cubitect, licensed under MIT
// Modified work Copyright (c) 2025 lzray-universe

#include "noise.h"

#include<array>
#include<cmath>
#include<cstdint>
#include<cstdio>
#include<cstdlib>
#include<utility>

namespace cubiomes::noise_detail{
constexpr int kMask=0xff;
constexpr int kPermutationSize=256;

[[nodiscard]] inline double fade(double value) noexcept{
	return value*value*value*(value*(value*6.0-15.0)+10.0);
}

[[nodiscard]] inline double gradientDot(std::uint8_t idx,double a,double b,
										double c) noexcept{
	switch(idx&0x0f){
	case 0:
		return a+b;
	case 1:
		return -a+b;
	case 2:
		return a-b;
	case 3:
		return -a-b;
	case 4:
		return a+c;
	case 5:
		return -a+c;
	case 6:
		return a-c;
	case 7:
		return -a-c;
	case 8:
		return b+c;
	case 9:
		return -b+c;
	case 10:
		return b-c;
	case 11:
		return -b-c;
	case 12:
		return a+b;
	case 13:
		return -b+c;
	case 14:
		return -a+b;
	case 15:
		return -b-c;
	}
	UNREACHABLE();
	return 0.0;
}

template<typename NextDoubleFn,typename NextIntFn>
void initPerlinCommon(PerlinNoise*noise,NextDoubleFn&&nextDoubleFn,
					  NextIntFn&&nextIntFn){
	noise->a=nextDoubleFn()*256.0;
	noise->b=nextDoubleFn()*256.0;
	noise->c=nextDoubleFn()*256.0;
	noise->amplitude=1.0;
	noise->lacunarity=1.0;

	auto*permutation=noise->d;
	for(int i=0;i<kPermutationSize;++i){
		permutation[i]=static_cast<std::uint8_t>(i);
	}
	for(int i=0;i<kPermutationSize;++i){
		const int j=nextIntFn(kPermutationSize-i)+i;
		std::swap(permutation[i],permutation[j]);
	}
	permutation[kPermutationSize]=permutation[0];

	const double yBase=std::floor(noise->b);
	const double yFraction=noise->b-yBase;
	noise->h2=static_cast<std::uint8_t>(static_cast<int>(yBase));
	noise->d2=yFraction;
	noise->t2=fade(yFraction);
}

[[nodiscard]] inline double simplexGradient(int idx,double x,double y,double z,
											double radius){
	double attenuation=radius-x*x-y*y-z*z;
	if(attenuation<0.0){
		return 0.0;
	}
	attenuation*=attenuation;
	return attenuation*attenuation*
		   gradientDot(static_cast<std::uint8_t>(idx),x,y,z);
}

void samplePerlinBeta17TerrainCore(const PerlinNoise*noise,double*values,
								   double x,double z,double yLacAmp){
	int activeYHash=-1;
	double xLerpY0Z0=0.0;
	double xLerpY1Z0=0.0;
	double xLerpY0Z1=0.0;
	double xLerpY1Z1=0.0;

	x+=noise->a;
	z+=noise->c;

	const auto*permutation=noise->d;
	int xCell=static_cast<int>(std::floor(x));
	int zCell=static_cast<int>(std::floor(z));
	x-=xCell;
	z-=zCell;
	const double xFade=fade(x);
	const double zFade=fade(z);
	xCell&=kMask;
	zCell&=kMask;

	int startY=0;
	int previousYHash=0;
	for(int yi=0;yi<=7;++yi){
		const double y=yi*noise->lacunarity*yLacAmp+noise->b;
		const int yHash=static_cast<int>(std::floor(y))&kMask;
		if(yi==0||yHash!=activeYHash){
			startY=yi;
			previousYHash=activeYHash;
			activeYHash=yHash;
		}
	}
	activeYHash=previousYHash;

	for(int yi=startY;yi<=8;++yi){
		double y=yi*noise->lacunarity*yLacAmp+noise->b;
		const int yCell=static_cast<int>(std::floor(y));
		y-=yCell;
		const double yFade=fade(y);
		const int yHash=yCell&kMask;

		if(yi==0||yHash!=activeYHash){
			activeYHash=yHash;

			const auto xHash0=
				static_cast<std::uint8_t>(permutation[xCell]+yHash);
			const auto xHash1=
				static_cast<std::uint8_t>(permutation[xCell+1]+yHash);

			const auto yzHash00=
				static_cast<std::uint8_t>(permutation[xHash0]+zCell);
			const auto yzHash01=static_cast<std::uint8_t>(
				permutation[static_cast<int>(xHash0)+1]+zCell);
			const auto yzHash10=
				static_cast<std::uint8_t>(permutation[xHash1]+zCell);
			const auto yzHash11=static_cast<std::uint8_t>(
				permutation[static_cast<int>(xHash1)+1]+zCell);

			const double g000=gradientDot(permutation[yzHash00],x,y,z);
			const double g100=gradientDot(permutation[yzHash10],x-1.0,y,z);
			const double g010=gradientDot(permutation[yzHash01],x,y-1.0,z);
			const double g110=gradientDot(permutation[yzHash11],x-1.0,y-1.0,z);
			const double g001=gradientDot(
				permutation[static_cast<int>(yzHash00)+1],x,y,z-1.0);
			const double g101=gradientDot(
				permutation[static_cast<int>(yzHash10)+1],x-1.0,y,z-1.0);
			const double g011=gradientDot(
				permutation[static_cast<int>(yzHash01)+1],x,y-1.0,z-1.0);
			const double g111=gradientDot(
				permutation[static_cast<int>(yzHash11)+1],x-1.0,y-1.0,z-1.0);

			xLerpY0Z0=cubiomesLerp(xFade,g000,g100);
			xLerpY1Z0=cubiomesLerp(xFade,g010,g110);
			xLerpY0Z1=cubiomesLerp(xFade,g001,g101);
			xLerpY1Z1=cubiomesLerp(xFade,g011,g111);
		}

		if(yi>=7){
			const double yz0=cubiomesLerp(yFade,xLerpY0Z0,xLerpY1Z0);
			const double yz1=cubiomesLerp(yFade,xLerpY0Z1,xLerpY1Z1);
			values[yi-7]+=cubiomesLerp(zFade,yz0,yz1)*noise->amplitude;
		}
	}
}

} 

extern "C"{

void perlinInit(PerlinNoise*noise,uint64_t*seed){
	cubiomes::noise_detail::initPerlinCommon(
		noise,[&](){ return nextDouble(seed); },
		[&](int n){ return nextInt(seed,n); });
}

void xPerlinInit(PerlinNoise*noise,Xoroshiro*xr){
	cubiomes::noise_detail::initPerlinCommon(
		noise,[&](){ return xNextDouble(xr); },
		[&](int n){ return xNextInt(xr,static_cast<uint32_t>(n)); });
}

double samplePerlin(const PerlinNoise*noise,double x,double y,double z,
					double yamp,double ymin){
	std::uint8_t xHash;
	std::uint8_t yHash;
	std::uint8_t zHash;
	double xFade;
	double yFade;
	double zFade;

	if(y==0.0){
		y=noise->d2;
		yHash=noise->h2;
		yFade=noise->t2;
	}else{
		y+=noise->b;
		const double yBase=std::floor(y);
		y-=yBase;
		yHash=static_cast<std::uint8_t>(static_cast<int>(yBase));
		yFade=cubiomes::noise_detail::fade(y);
	}

	x+=noise->a;
	z+=noise->c;

	const double xBase=std::floor(x);
	const double zBase=std::floor(z);
	x-=xBase;
	z-=zBase;

	xHash=static_cast<std::uint8_t>(static_cast<int>(xBase));
	zHash=static_cast<std::uint8_t>(static_cast<int>(zBase));
	xFade=cubiomes::noise_detail::fade(x);
	zFade=cubiomes::noise_detail::fade(z);

	if(yamp!=0.0){
		const double yClamp=(ymin<y)?ymin:y;
		y-=std::floor(yClamp/yamp)*yamp;
	}

	const auto*permutation=noise->d;

	const auto xOffset0=static_cast<std::uint8_t>(permutation[xHash]+yHash);
	const auto xOffset1=
		static_cast<std::uint8_t>(permutation[static_cast<int>(xHash)+1]+yHash);

	const auto yzOffset00=
		static_cast<std::uint8_t>(permutation[xOffset0]+zHash);
	const auto yzOffset10=
		static_cast<std::uint8_t>(permutation[xOffset1]+zHash);
	const auto yzOffset01=static_cast<std::uint8_t>(
		permutation[static_cast<int>(xOffset0)+1]+zHash);
	const auto yzOffset11=static_cast<std::uint8_t>(
		permutation[static_cast<int>(xOffset1)+1]+zHash);

	double v000=
		cubiomes::noise_detail::gradientDot(permutation[yzOffset00],x,y,z);
	double v100=
		cubiomes::noise_detail::gradientDot(permutation[yzOffset10],x-1.0,y,z);
	double v010=
		cubiomes::noise_detail::gradientDot(permutation[yzOffset01],x,y-1.0,z);
	double v110=cubiomes::noise_detail::gradientDot(permutation[yzOffset11],
													x-1.0,y-1.0,z);
	double v001=cubiomes::noise_detail::gradientDot(
		permutation[static_cast<int>(yzOffset00)+1],x,y,z-1.0);
	double v101=cubiomes::noise_detail::gradientDot(
		permutation[static_cast<int>(yzOffset10)+1],x-1.0,y,z-1.0);
	double v011=cubiomes::noise_detail::gradientDot(
		permutation[static_cast<int>(yzOffset01)+1],x,y-1.0,z-1.0);
	double v111=cubiomes::noise_detail::gradientDot(
		permutation[static_cast<int>(yzOffset11)+1],x-1.0,y-1.0,z-1.0);

	v000=cubiomesLerp(xFade,v000,v100);
	v010=cubiomesLerp(xFade,v010,v110);
	v001=cubiomesLerp(xFade,v001,v101);
	v011=cubiomesLerp(xFade,v011,v111);

	v000=cubiomesLerp(yFade,v000,v010);
	v001=cubiomesLerp(yFade,v001,v011);

	return cubiomesLerp(zFade,v000,v001);
}

double sampleSimplex2D(const PerlinNoise*noise,double x,double y){
	const double skew=0.5*(std::sqrt(3.0)-1.0);
	const double unskew=(3.0-std::sqrt(3.0))/6.0;

	const double skewed=(x+y)*skew;
	const int i=static_cast<int>(std::floor(x+skewed));
	const int j=static_cast<int>(std::floor(y+skewed));
	const double unskewed=(i+j)*unskew;

	const double x0=x-(i-unskewed);
	const double y0=y-(j-unskewed);
	const int stepX=(x0>y0);
	const int stepY=!stepX;

	const double x1=x0-stepX+unskew;
	const double y1=y0-stepY+unskew;
	const double x2=x0-1.0+2.0*unskew;
	const double y2=y0-1.0+2.0*unskew;

	int gi0=noise->d[cubiomes::noise_detail::kMask&j];
	int gi1=noise->d[cubiomes::noise_detail::kMask&(j+stepY)];
	int gi2=noise->d[cubiomes::noise_detail::kMask&(j+1)];

	gi0=noise->d[cubiomes::noise_detail::kMask&(gi0+i)];
	gi1=noise->d[cubiomes::noise_detail::kMask&(gi1+i+stepX)];
	gi2=noise->d[cubiomes::noise_detail::kMask&(gi2+i+1)];

	double result=0.0;
	result+=cubiomes::noise_detail::simplexGradient(gi0%12,x0,y0,0.0,0.5);
	result+=cubiomes::noise_detail::simplexGradient(gi1%12,x1,y1,0.0,0.5);
	result+=cubiomes::noise_detail::simplexGradient(gi2%12,x2,y2,0.0,0.5);
	return result*70.0;
}

void octaveInit(OctaveNoise*noise,uint64_t*seed,PerlinNoise*octaves,int omin,
				int len){
	const int end=omin+len-1;
	double persistence=1.0/((1LL<<len)-1.0);
	double lacunarity=std::pow(2.0,end);

	if(len<1||end>0){
		std::printf("octavePerlinInit(): unsupported octave range\n");
		return;
	}

	int index=0;
	if(end==0){
		perlinInit(&octaves[0],seed);
		octaves[0].amplitude=persistence;
		octaves[0].lacunarity=lacunarity;
		persistence*=2.0;
		lacunarity*=0.5;
		index=1;
	}else{
		skipNextN(seed,static_cast<uint64_t>(-end*262));
	}

	for(;index<len;++index){
		perlinInit(&octaves[index],seed);
		octaves[index].amplitude=persistence;
		octaves[index].lacunarity=lacunarity;
		persistence*=2.0;
		lacunarity*=0.5;
	}

	noise->octaves=octaves;
	noise->octcnt=len;
}

void octaveInitBeta(OctaveNoise*noise,uint64_t*seed,PerlinNoise*octaves,
					int octcnt,double lac,double lacMul,double persist,
					double persistMul){
	for(int i=0;i<octcnt;++i){
		perlinInit(&octaves[i],seed);
		octaves[i].amplitude=persist;
		octaves[i].lacunarity=lac;
		persist*=persistMul;
		lac*=lacMul;
	}
	noise->octaves=octaves;
	noise->octcnt=octcnt;
}

int xOctaveInit(OctaveNoise*noise,Xoroshiro*xr,PerlinNoise*octaves,
				const double*amplitudes,int omin,int len,int nmax){
	static constexpr std::array<std::array<uint64_t,2>,13> kMd5OctaveN={{
		{{0xb198de63a8012672ULL,0x7b84cad43ef7b5a8ULL}}, 
		{{0x0fd787bfbc403ec3ULL,0x74a4a31ca21b48b8ULL}}, 
		{{0x36d326eed40efeb2ULL,0x5be9ce18223c636aULL}}, 
		{{0x082fe255f8be6631ULL,0x4e96119e22dedc81ULL}}, 
		{{0x0ef68ec68504005eULL,0x48b6bf93a2789640ULL}}, 
		{{0xf11268128982754fULL,0x257a1d670430b0aaULL}}, 
		{{0xe51c98ce7d1de664ULL,0x5f9478a733040c45ULL}}, 
		{{0x6d7b49e7e429850aULL,0x2e3063c622a24777ULL}}, 
		{{0xbd90d5377ba1b762ULL,0xc07317d419a7548dULL}}, 
		{{0x53d39c6752dac858ULL,0xbcd1c5a80ab65b3eULL}}, 
		{{0xb4a24d7a84e7677bULL,0x023ff9668e89b5c4ULL}}, 
		{{0xdffa22b534c5f608ULL,0xb9b67517d3665ca9ULL}}, 
		{{0xd50708086cef4d7cULL,0x6e1651ecc7f43309ULL}}, 
	}};
	static constexpr std::array<double,13> kLacunarityInit={
		1.0,	   0.5,		  0.25,		 1.0/8.0,  1.0/16.0,
		1.0/32.0,  1.0/64.0,  1.0/128.0, 1.0/256.0,1.0/512.0,
		1.0/1024.0,1.0/2048.0,1.0/4096.0,
	};
	static constexpr std::array<double,10> kPersistenceInit={
		0.0,	  1.0,		2.0/3.0,   4.0/7.0,	   8.0/15.0,
		16.0/31.0,32.0/63.0,64.0/127.0,128.0/255.0,256.0/511.0,
	};

#if DEBUG
	if(-omin<0||-omin>=static_cast<int>(kLacunarityInit.size())||len<0||
	   len>=static_cast<int>(kPersistenceInit.size())){
		std::printf("Fatal: octave initialization out of range\n");
		std::exit(1);
	}
#endif

	double lacunarity=kLacunarityInit[-omin];
	double persistence=kPersistenceInit[len];
	const uint64_t xLow=xNextLong(xr);
	const uint64_t xHigh=xNextLong(xr);
	int count=0;

	for(int i=0;i<len&&count!=nmax;++i,lacunarity*=2.0,persistence*=0.5){
		if(amplitudes[i]==0.0){
			continue;
		}

		Xoroshiro octaveRng{};
		octaveRng.lo=xLow^kMd5OctaveN[12+omin+i][0];
		octaveRng.hi=xHigh^kMd5OctaveN[12+omin+i][1];
		xPerlinInit(&octaves[count],&octaveRng);
		octaves[count].amplitude=amplitudes[i]*persistence;
		octaves[count].lacunarity=lacunarity;
		++count;
	}

	noise->octaves=octaves;
	noise->octcnt=count;
	return count;
}

double sampleOctaveAmp(const OctaveNoise*noise,double x,double y,double z,
					   double yamp,double ymin,int ydefault){
	double value=0.0;
	for(int i=0;i<noise->octcnt;++i){
		PerlinNoise*octave=noise->octaves+i;
		const double frequency=octave->lacunarity;
		const double sx=maintainPrecision(x*frequency);
		const double sy=ydefault?-octave->b:maintainPrecision(y*frequency);
		const double sz=maintainPrecision(z*frequency);
		const double sample=
			samplePerlin(octave,sx,sy,sz,yamp*frequency,ymin*frequency);
		value+=octave->amplitude*sample;
	}
	return value;
}

double sampleOctave(const OctaveNoise*noise,double x,double y,double z){
	double value=0.0;
	for(int i=0;i<noise->octcnt;++i){
		PerlinNoise*octave=noise->octaves+i;
		const double frequency=octave->lacunarity;
		const double sx=maintainPrecision(x*frequency);
		const double sy=maintainPrecision(y*frequency);
		const double sz=maintainPrecision(z*frequency);
		const double sample=samplePerlin(octave,sx,sy,sz,0.0,0.0);
		value+=octave->amplitude*sample;
	}
	return value;
}

double sampleOctaveBeta17Biome(const OctaveNoise*noise,double x,double z){
	double value=0.0;
	for(int i=0;i<noise->octcnt;++i){
		PerlinNoise*octave=noise->octaves+i;
		const double frequency=octave->lacunarity;
		const double sx=maintainPrecision(x*frequency)+octave->a;
		const double sz=maintainPrecision(z*frequency)+octave->b;
		const double sample=sampleSimplex2D(octave,sx,sz);
		value+=octave->amplitude*sample;
	}
	return value;
}

void sampleOctaveBeta17Terrain(const OctaveNoise*noise,double*values,double x,
							   double z,int yLacFlag,double lacmin){
	values[0]=0.0;
	values[1]=0.0;

	for(int i=0;i<noise->octcnt;++i){
		PerlinNoise*octave=noise->octaves+i;
		const double frequency=octave->lacunarity;
		if(lacmin!=0.0&&frequency>lacmin){
			continue;
		}
		const double sx=maintainPrecision(x*frequency);
		const double sz=maintainPrecision(z*frequency);
		cubiomes::noise_detail::samplePerlinBeta17TerrainCore(
			octave,values,sx,sz,yLacFlag?0.5:1.0);
	}
}

void doublePerlinInit(DoublePerlinNoise*noise,uint64_t*seed,
					  PerlinNoise*octavesA,PerlinNoise*octavesB,int omin,
					  int len){
	noise->amplitude=(10.0/6.0)*len/(len+1);
	octaveInit(&noise->octA,seed,octavesA,omin,len);
	octaveInit(&noise->octB,seed,octavesB,omin,len);
}

int xDoublePerlinInit(DoublePerlinNoise*noise,Xoroshiro*xr,PerlinNoise*octaves,
					  const double*amplitudes,int omin,int len,int nmax){
	int totalOctaves=0;
	int maxA=-1;
	int maxB=-1;
	if(nmax>0){
		maxA=(nmax+1)>>1;
		maxB=nmax-maxA;
	}
	totalOctaves+=xOctaveInit(&noise->octA,xr,octaves+totalOctaves,amplitudes,
							  omin,len,maxA);
	totalOctaves+=xOctaveInit(&noise->octB,xr,octaves+totalOctaves,amplitudes,
							  omin,len,maxB);

	for(int i=len-1;i>=0&&amplitudes[i]==0.0;--i){
		--len;
	}
	for(int i=0;amplitudes[i]==0.0;++i){
		--len;
	}

	static constexpr std::array<double,10> kAmplitudeInit={
		0.0,	  5.0/6.0,	10.0/9.0, 15.0/12.0,20.0/15.0,
		25.0/18.0,30.0/21.0,35.0/24.0,40.0/27.0,45.0/30.0,
	};
	noise->amplitude=kAmplitudeInit[len];
	return totalOctaves;
}

double sampleDoublePerlin(const DoublePerlinNoise*noise,double x,double y,
						  double z){
	constexpr double kStretch=337.0/331.0;
	double value=sampleOctave(&noise->octA,x,y,z);
	value+=sampleOctave(&noise->octB,x*kStretch,y*kStretch,z*kStretch);
	return value*noise->amplitude;
}

} 
