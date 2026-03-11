#include "BackendInternal.h"
#include "biomes.h"
#include "finders.h"

#include<float.h>
#include<limits.h>
#include<math.h>
#include<stdio.h>
#include<stdlib.h>
#include<string.h>

#define PI 3.14159265358979323846

#ifdef __cplusplus
extern "C"{
#endif





void setAttemptSeed(uint64_t*s,int cx,int cz){
	*s^=(uint64_t)(cx>>4)^((uint64_t)(cz>>4)<<4);
	setSeed(s,*s);
	next(s,31);
}

uint64_t getPopulationSeed(int mc,uint64_t ws,int x,int z){
	Xoroshiro xr;
	uint64_t s;
	uint64_t a,b;

	if(mc>=MC_1_18){
		xSetSeed(&xr,ws);
		a=xNextLongJ(&xr);
		b=xNextLongJ(&xr);
	}else{
		setSeed(&s,ws);
		a=nextLong(&s);
		b=nextLong(&s);
	}
	if(mc>=MC_1_13){
		a|=1;
		b|=1;
	}else{
		a=(int64_t)a/2*2+1;
		b=(int64_t)b/2*2+1;
	}
	return (x*a+z*b)^ws;
}

int getStructureConfig(int structureType,int mc,StructureConfig*sconf){
	static const StructureConfig
		
		
			s_feature={14357617,32,24,Feature,0,0},
			s_igloo_112={14357617,32,24,Igloo,0,0},
			s_swamp_hut_112={14357617,32,24,Swamp_Hut,0,0},
			s_desert_pyramid_112={14357617,32,24,Desert_Pyramid,0,0},
			s_jungle_temple_112={14357617,32,24,Jungle_Pyramid,0,0},
			
		s_ocean_ruin_115={14357621,16,8,Ocean_Ruin,0,0},
			s_shipwreck_115={165745295,16,8,Shipwreck,0,0},
			
		s_desert_pyramid={14357617,32,24,Desert_Pyramid,0,0},
			s_igloo={14357618,32,24,Igloo,0,0},
			s_jungle_temple={14357619,32,24,Jungle_Pyramid,0,0},
			s_swamp_hut={14357620,32,24,Swamp_Hut,0,0},
			s_outpost={165745296,32,24,Outpost,0,0},
			s_village_117={10387312,32,24,Village,0,0},
			s_village={10387312,34,26,Village,0,0},
			s_ocean_ruin={14357621,20,12,Ocean_Ruin,0,0},
			s_shipwreck={165745295,24,20,Shipwreck,0,0},
			s_monument={10387313,32,27,Monument,0,0},
			s_mansion={10387319,80,60,Mansion,0,0},
			s_ruined_portal={34222645,40,25,Ruined_Portal,0,0},
			s_ruined_portal_n={34222645,40,25,Ruined_Portal,DIM_NETHER,0},
			s_ruined_portal_n_117={34222645,	   25,		  15,
								   Ruined_Portal_N,DIM_NETHER,0},
			s_ancient_city={20083232,24,16,Ancient_City,0,0},
			s_trail_ruins={83469867,34,26,Trail_Ruins,0,0},
			s_trial_chambers={94251327,34,22,Trial_Chambers,0,0},
			s_treasure={10387320,1,1,Treasure,0,0},
			s_mineshaft={0,1,1,Mineshaft,0,0},
			s_desert_well_115={30010,1,1,Desert_Well,0,1.f/1000},
			s_desert_well_117={40013,1,1,Desert_Well,0,1.f/1000},
			s_desert_well={40002,1,1,Desert_Well,0,1.f/1000},
			s_geode_117={20000,1,1,Geode,0,1.f/24},
			s_geode={20002,1,1,Geode,0,1.f/24},
			
		s_fortress_115={0,16,8,Fortress,DIM_NETHER,0},
			s_fortress={30084232,27,23,Fortress,DIM_NETHER,0},
			s_bastion={30084232,27,23,Bastion,DIM_NETHER,0},
			s_end_city={10387313,20,9,End_City,DIM_END,0},
			
		s_end_gateway_115={30000,1,1,End_Gateway,DIM_END,700},
			s_end_gateway_116={40013,1,1,End_Gateway,DIM_END,700},
			s_end_gateway_117={40013,1,1,End_Gateway,DIM_END,1.f/700},
			s_end_gateway={40000,1,1,End_Gateway,DIM_END,1.f/700},
			s_end_island_116={0,1,1,End_Island,DIM_END,14},
			s_end_island={0,1,1,End_Island,DIM_END,1.f/14};

	switch(structureType){
	case Feature:
		*sconf=s_feature;
		return mc<=MC_1_12;
	case Desert_Pyramid:
		*sconf=mc<=MC_1_12?s_desert_pyramid_112:s_desert_pyramid;
		return mc>=MC_1_3;
	case Jungle_Pyramid:
		*sconf=mc<=MC_1_12?s_jungle_temple_112:s_jungle_temple;
		return mc>=MC_1_3;
	case Swamp_Hut:
		*sconf=mc<=MC_1_12?s_swamp_hut_112:s_swamp_hut;
		return mc>=MC_1_4;
	case Igloo:
		*sconf=mc<=MC_1_12?s_igloo_112:s_igloo;
		return mc>=MC_1_9;
	case Village:
		*sconf=mc<=MC_1_17?s_village_117:s_village;
		return mc>=MC_B1_8;
	case Ocean_Ruin:
		*sconf=mc<=MC_1_15?s_ocean_ruin_115:s_ocean_ruin;
		return mc>=MC_1_13;
	case Shipwreck:
		*sconf=mc<=MC_1_15?s_shipwreck_115:s_shipwreck;
		return mc>=MC_1_13;
	case Ruined_Portal:
		*sconf=s_ruined_portal;
		return mc>=MC_1_16_1;
	case Ruined_Portal_N:
		*sconf=mc<=MC_1_17?s_ruined_portal_n_117:s_ruined_portal_n;
		return mc>=MC_1_16_1;
	case Monument:
		*sconf=s_monument;
		return mc>=MC_1_8;
	case End_City:
		*sconf=s_end_city;
		return mc>=MC_1_9;
	case Mansion:
		*sconf=s_mansion;
		return mc>=MC_1_11;
	case Outpost:
		*sconf=s_outpost;
		return mc>=MC_1_14;
	case Ancient_City:
		*sconf=s_ancient_city;
		return mc>=MC_1_19_2;
	case Treasure:
		*sconf=s_treasure;
		return mc>=MC_1_13;
	case Mineshaft:
		*sconf=s_mineshaft;
		return mc>=MC_B1_8;
	case Fortress:
		*sconf=mc<=MC_1_15?s_fortress_115:s_fortress;
		return mc>=MC_1_0;
	case Bastion:
		*sconf=s_bastion;
		return mc>=MC_1_16_1;
	case End_Gateway:
		if(mc<=MC_1_15)
			*sconf=s_end_gateway_115;
		else if(mc<=MC_1_16)
			*sconf=s_end_gateway_116;
		else if(mc<=MC_1_17)
			*sconf=s_end_gateway_117;
		else
			*sconf=s_end_gateway;
		
		
		return mc>=MC_1_13;
	case End_Island:
		if(mc<=MC_1_16)
			*sconf=s_end_island_116;
		else
			*sconf=s_end_island;
		return mc>=MC_1_13; 
	case Desert_Well:
		if(mc<=MC_1_15)
			*sconf=s_desert_well_115;
		else if(mc<=MC_1_17)
			*sconf=s_desert_well_117;
		else
			*sconf=s_desert_well;
		
		
		return mc>=MC_1_13;
	case Geode:
		*sconf=mc<=MC_1_17?s_geode_117:s_geode;
		return mc>=MC_1_17;
	case Trail_Ruins:
		*sconf=s_trail_ruins;
		return mc>=MC_1_20;
	case Trial_Chambers:
		*sconf=s_trial_chambers;
		return mc>=MC_1_21_1;
	default:
		memset(sconf,0,sizeof(StructureConfig));
		return 0;
	}
}


static inline void getRegPos(Pos*p,uint64_t*s,int rx,int rz,StructureConfig sc){
	setSeed(s,rx*341873128712ULL+rz*132897987541ULL+*s+sc.salt);
	p->x=((uint64_t)rx*sc.regionSize+nextInt(s,sc.chunkRange))<<4;
	p->z=((uint64_t)rz*sc.regionSize+nextInt(s,sc.chunkRange))<<4;
}

int getStructurePos(int structureType,int mc,uint64_t seed,int regX,int regZ,
					Pos*pos){
	StructureConfig sconf;
#if STRUCT_CONFIG_OVERRIDE
	if(!getStructureConfig_override(structureType,mc,&sconf))
#else
	if(!getStructureConfig(structureType,mc,&sconf))
#endif
	{
		return 0;
	}

	switch(structureType){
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
	case Trial_Chambers:
		*pos=getFeaturePos(sconf,seed,regX,regZ);
		return 1;

	case Monument:
	case Mansion:
		*pos=getLargeStructurePos(sconf,seed,regX,regZ);
		return 1;

	case End_City:
		*pos=getLargeStructurePos(sconf,seed,regX,regZ);
		return (pos->x*(int64_t)pos->x+pos->z*(int64_t)pos->z)>=1008*1008LL;

	case Outpost:
		*pos=getFeaturePos(sconf,seed,regX,regZ);
		setAttemptSeed(&seed,(pos->x)>>4,(pos->z)>>4);
		return nextInt(&seed,5)==0;

	case Treasure:
		pos->x=regX*16+9;
		pos->z=regZ*16+9;
		seed=regX*341873128712ULL+regZ*132897987541ULL+seed+sconf.salt;
		setSeed(&seed,seed);
		return nextFloat(&seed)<0.01;

	case Mineshaft:
		return getMineshafts(mc,seed,regX,regZ,regX,regZ,pos,1);

	case Fortress:
		if(mc>=MC_1_18){
			*pos=getFeaturePos(sconf,seed,regX,regZ);
			return 1; 
		}else if(mc>=MC_1_16_1){
			getRegPos(pos,&seed,regX,regZ,sconf);
			return nextInt(&seed,5)<2;
		}else{
			setAttemptSeed(&seed,regX*16,regZ*16);
			int valid=nextInt(&seed,3)==0;
			pos->x=(regX*16+nextInt(&seed,8)+4)*16;
			pos->z=(regZ*16+nextInt(&seed,8)+4)*16;
			return valid;
		}

	case Bastion:
		if(mc>=MC_1_18){
			*pos=getFeaturePos(sconf,seed,regX,regZ);
			seed=chunkGenerateRnd(seed,pos->x>>4,pos->z>>4);
			return nextInt(&seed,5)>=2;
		}else{
			getRegPos(pos,&seed,regX,regZ,sconf);
			return nextInt(&seed,5)>=2;
		}

	case End_Gateway:
	case End_Island:
	case Desert_Well:
	case Geode:
		
		pos->x=regX*16;
		pos->z=regZ*16;
		seed=getPopulationSeed(mc,seed,pos->x,pos->z);
		if(mc>=MC_1_18){
			Xoroshiro xr;
			xSetSeed(&xr,seed+sconf.salt);
			if(xNextFloat(&xr)>=sconf.rarity)
				return 0;
			pos->x+=xNextIntJ(&xr,16);
			pos->z+=xNextIntJ(&xr,16);
		}else{
			setSeed(&seed,seed+sconf.salt);
			if(sconf.rarity<1.0){
				if(nextFloat(&seed)>=sconf.rarity)
					return 0;
			}else{
				if(nextInt(&seed,(int)sconf.rarity)!=0)
					return 0;
			}
			pos->x+=nextInt(&seed,16);
			pos->z+=nextInt(&seed,16);
		}
		return 1;

	default:
		fprintf(stderr,"ERR getStructurePos: unsupported structure type %d\n",
				structureType);
		exit(-1);
	}
	return 0;
}

int getMineshafts(int mc,uint64_t seed,int cx0,int cz0,int cx1,int cz1,Pos*out,
				  int nout){
	uint64_t s;
	setSeed(&s,seed);
	uint64_t a=nextLong(&s);
	uint64_t b=nextLong(&s);
	int i,j;
	int n=0;

	for(i=cx0;i<=cx1;i++){
		uint64_t aix=i*a^seed;

		for(j=cz0;j<=cz1;j++){
			setSeed(&s,aix^j*b);

			if(mc>=MC_1_13){
				if unlikely(nextDouble(&s)<0.004){
					if(out&&n<nout){
						out[n].x=i*16;
						out[n].z=j*16;
					}
					n++;
				}
			}else{
				skipNextN(&s,1);
				if unlikely(nextDouble(&s)<0.004){
					int d=i;
					if(-i>d)
						d=-i;
					if(+j>d)
						d=+j;
					if(-j>d)
						d=-j;
					if(d>=80||nextInt(&s,80)<d){
						if(out&&n<nout){
							out[n].x=i*16;
							out[n].z=j*16;
						}
						n++;
					}
				}
			}
		}
	}

	return n;
}

int getEndIslands(EndIsland islands[2],int mc,uint64_t seed,int chunkX,
				  int chunkZ){
	StructureConfig sconf;
	if(!getStructureConfig(End_Island,mc,&sconf))
		return 0;

	int x=chunkX*16;
	int z=chunkZ*16;
	uint64_t rng=getPopulationSeed(mc,seed,x,z);
	Xoroshiro xr;
	float r;

	if(mc<=MC_1_16){
		setSeed(&rng,rng+sconf.salt);
		if(nextInt(&rng,(int)sconf.rarity)!=0)
			return 0;
		islands[0].x=nextInt(&rng,16)+x;
		islands[0].y=nextInt(&rng,16)+55;
		islands[0].z=nextInt(&rng,16)+z;
		if(nextInt(&rng,4)!=0){
			islands[0].r=nextInt(&rng,3)+4;
			return 1;
		}
		islands[1].x=nextInt(&rng,16)+x;
		islands[1].y=nextInt(&rng,16)+55;
		islands[1].z=nextInt(&rng,16)+z;
		islands[0].r=nextInt(&rng,3)+4;
		for(r=islands[0].r;r>0.5;r-=nextInt(&rng,2)+0.5)
			;
		islands[1].r=nextInt(&rng,3)+4;
		return 2;
	}else if(mc<=MC_1_17){
		setSeed(&rng,rng+sconf.salt);
		if(nextFloat(&rng)>=sconf.rarity)
			return 0;
		int second=nextInt(&rng,4)==0;
		islands[0].x=nextInt(&rng,16)+x;
		islands[0].z=nextInt(&rng,16)+z;
		islands[0].y=nextInt(&rng,16)+55;
		islands[0].r=nextInt(&rng,3)+4;
		for(r=islands[0].r;r>0.5;r-=nextInt(&rng,2)+0.5)
			;
		if(!second)
			return 1;
		islands[1].x=nextInt(&rng,16)+x;
		islands[1].z=nextInt(&rng,16)+z;
		islands[1].y=nextInt(&rng,16)+55;
		islands[1].r=nextInt(&rng,3)+4;
		return 2;
	}else{
		xSetSeed(&xr,rng+sconf.salt);
		if(xNextFloat(&xr)>=sconf.rarity)
			return 0;
		int second=(xNextIntJ(&xr,4)==3);
		islands[0].x=xNextIntJ(&xr,16)+x;
		islands[0].z=xNextIntJ(&xr,16)+z;
		islands[0].y=xNextIntJ(&xr,16)+55;
		islands[0].r=xNextIntJ(&xr,3)+4;
		if(!second)
			return 1;
		for(r=islands[0].r;r>0.5;r-=xNextIntJ(&xr,2)+0.5)
			;
		islands[1].x=xNextIntJ(&xr,16)+x;
		islands[1].z=xNextIntJ(&xr,16)+z;
		islands[1].y=xNextIntJ(&xr,16)+55;
		islands[1].r=xNextIntJ(&xr,3)+4;
		return 2;
	}
}

static void applyEndIslandHeight(float*y,const EndIsland*island,int x,int z,
								 int w,int h,int scale){
	int r=island->r;
	int r2=(r+1)*(r+1);
	int x0=floordiv(island->x-r,scale);
	int z0=floordiv(island->z-r,scale);
	int x1=floordiv(island->x+r,scale);
	int z1=floordiv(island->z+r,scale);
	int ds=0;
	int i,j;
	for(j=z0;j<=z1;j++){
		if(j<z||j>=z+h)
			continue;
		int dz=j*scale-island->z+ds;
		for(i=x0;i<=x1;i++){
			if(i<x||i>=x+w)
				continue;
			int dx=i*scale-island->x+ds;
			if(dx*dx+dz*dz>r2)
				continue;
			int idx=(j-z)*w+(i-x);
			if(y[idx]<island->y)
				y[idx]=island->y;
		}
	}
}

int mapEndIslandHeight(float*y,const EndNoise*en,uint64_t seed,int x,int z,
					   int w,int h,int scale){
	int rmax=(6+scale-1)/scale;
	int cx=floordiv(x-rmax,16/scale);
	int cz=floordiv(z-rmax,16/scale);
	int cw=floordiv(x+w+rmax,16/scale)-cx+1;
	int ch=floordiv(z+h+rmax,16/scale)-cz+1;
	int ci,cj;

	int*ids=(int*)malloc(sizeof(int)*cw*ch);
	mapEndBiome(en,ids,cx,cz,cw,ch);

	for(cj=0;cj<ch;cj++){
		for(ci=0;ci<cw;ci++){
			if(ids[cj*cw+ci]!=small_end_islands)
				continue;
			EndIsland islands[2];
			int n=getEndIslands(islands,en->mc,seed,cx+ci,cz+cj);
			while(n-->0)
				applyEndIslandHeight(y,islands+n,x,z,w,h,scale);
		}
	}

	free(ids);
	return 0;
}

float getEndHeightNoise(const EndNoise*en,int x,int z,int range);

int isEndChunkEmpty(const EndNoise*en,const SurfaceNoise*sn,uint64_t seed,
					int chunkX,int chunkZ){
	int i,j,k;
	int x=chunkX*2;
	int z=chunkZ*2;
	double depth[3][3];
	float y[256];

	
	for(j=-1;j<=+1;j++){
		for(i=-1;i<=+1;i++){
			EndIsland is[2];
			int n=getEndIslands(is,en->mc,seed,chunkX+i,chunkZ+j);
			while(n-->0){
				if(is[n].x+is[n].r<=chunkX*16)
					continue;
				if(is[n].z+is[n].r<=chunkZ*16)
					continue;
				if(is[n].x-is[n].r>chunkX*16+15)
					continue;
				if(is[n].z-is[n].r>chunkZ*16+15)
					continue;
				int id;
				mapEndBiome(en,&id,is[n].x>>4,is[n].z>>4,1,1);
				if(id==small_end_islands)
					return 0;
			}
		}
	}

	
	static const double upper_drop[]={
		1.0,   1.0,	  1.0,	 1.0,	1.0,   1.0,	  1.0,	 1.0,	 
		1.0,   1.0,	  1.0,	 1.0,	1.0,   1.0,	  1.0,	 63./64, 
		62./64,61./64,60./64,59./64,58./64,57./64,56./64,55./64, 
		54./64,53./64,52./64,51./64,50./64,49./64,48./64,47./64, 
		46./64													 
	};
	
	static const double lower_drop[]={
		0.0,0.0,1./7,2./7,3./7,4./7,5./7,6./7, 
		1.0,1.0,1.0, 1.0, 1.0, 1.0, 1.0, 1.0,  
		1.0,1.0,1.0, 1.0, 1.0, 1.0, 1.0, 1.0,  
		1.0,1.0,1.0, 1.0, 1.0, 1.0, 1.0, 1.0,  
		1.0,								   
	};
	
	static const double inverse_drop[]={
		1e9,	 1e9,	  180.0,   75.0, 40.0,22.5,12.0,5.0, 
		0.0,	 0.0,	  0.0,	   0.0,	 0.0, 0.0, 0.0,		 
		1000./21,3000./31,9000./61,200.0,					 
	};
	const double eps=0.001;

	
	for(i=0;i<2;i++){
		for(j=0;j<2;j++){
			depth[i][j]=getEndHeightNoise(en,x+i,z+j,0)-8.0f;
			for(k=8;k<=14;k++){
				double u=upper_drop[k];
				double l=lower_drop[k];
				double noise=depth[i][j];
				double pivot=inverse_drop[k]-noise;
				noise+=
					sampleSurfaceNoiseBetween(sn,x+i,k,z+j,pivot-eps,pivot+eps);
				noise=cubiomesLerp(u,-3000,noise);
				noise=cubiomesLerp(l,-30,noise);
				if(noise>0)
					return 0;
			}
		}
	}

	
	for(i=0;i<3;i++)
		depth[i][2]=getEndHeightNoise(en,x+i,z+2,0)-8.0f;
	for(j=0;j<2;j++)
		depth[2][j]=getEndHeightNoise(en,x+2,z+j,0)-8.0f;

	
	for(i=0;i<3;i++){
		for(j=0;j<3;j++){
			for(k=2;k<18;k++){
				double u=upper_drop[k];
				double l=lower_drop[k];
				double noise=depth[i][j];
				double pivot=inverse_drop[k]-noise;
				noise+=
					sampleSurfaceNoiseBetween(sn,x+i,k,z+j,pivot-eps,pivot+eps);
				noise=cubiomesLerp(u,-3000,noise);
				noise=cubiomesLerp(l,-30,noise);
				if(noise>0)
					goto L_check_full;
			}
		}
	}
	return 1;

L_check_full:
	mapEndSurfaceHeight(y,en,sn,chunkX*16,chunkZ*16,16,16,1,0);
	for(k=0;k<256;k++)
		if(y[k]!=0)
			return 0;
	return 1;
}

#ifdef __cplusplus
}
#endif
