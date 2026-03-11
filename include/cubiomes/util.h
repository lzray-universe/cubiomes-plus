#pragma once



#include<stdint.h>

#if defined(__cplusplus)
extern "C"{
#endif


uint64_t*loadSavedSeeds(const char*fnam,uint64_t*scnt);

const char*mc2str(int mc);
int str2mc(const char*s);

const char*biome2str(int mc,int id);

const char*struct2str(int stype);

void initBiomeColors(unsigned char biomeColors[256][3]);
void initBiomeTypeColors(unsigned char biomeColors[256][3]);

int parseBiomeColors(unsigned char biomeColors[256][3],const char*buf);

int biomesToImage(unsigned char*pixels,unsigned char biomeColors[256][3],
				  const int*biomes,const unsigned int sx,const unsigned int sy,
				  const unsigned int pixscale,const int flip);

int savePPM(const char*path,const unsigned char*pixels,const unsigned int sx,
			const unsigned int sy);

#if defined(__cplusplus)
}
#endif
