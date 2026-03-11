#pragma once

#include "finders.h"

#ifdef __cplusplus
extern "C"{
#endif

void setAttemptSeed(uint64_t*s,int cx,int cz);
uint64_t getPopulationSeed(int mc,uint64_t ws,int x,int z);
int areBiomesViable(const Generator*g,int x,int y,int z,int rad,uint64_t validB,
					uint64_t validM,int approx);

#ifdef __cplusplus
}
#endif
