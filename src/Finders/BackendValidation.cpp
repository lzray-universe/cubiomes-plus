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





int isViableFeatureBiome(int mc,int structureType,int biomeID){
	switch(structureType){
	case Desert_Pyramid:
		return biomeID==desert||biomeID==desert_hills;

	case Jungle_Pyramid:
		return (biomeID==jungle||biomeID==jungle_hills||biomeID==bamboo_jungle||
				biomeID==bamboo_jungle_hills);

	case Swamp_Hut:
		return biomeID==swamp;

	case Igloo:
		if(mc<=MC_1_8)
			return 0;
		return biomeID==snowy_tundra||biomeID==snowy_taiga||
			   biomeID==snowy_slopes;

	case Ocean_Ruin:
		if(mc<=MC_1_12)
			return 0;
		return isOceanic(biomeID);

	case Shipwreck:
		if(mc<=MC_1_12)
			return 0;
		return isOceanic(biomeID)||biomeID==beach||biomeID==snowy_beach;

	case Ruined_Portal:
	case Ruined_Portal_N:
		return mc>=MC_1_16_1;

	case Ancient_City:
		if(mc<=MC_1_18)
			return 0;
		return biomeID==deep_dark;

	case Trail_Ruins:
		if(mc<=MC_1_19)
			return 0;
		else{
			switch(biomeID){
			case taiga:
			case snowy_taiga:
			case old_growth_pine_taiga:
			case old_growth_spruce_taiga:
			case old_growth_birch_forest:
			case jungle:
				return 1;
			default:
				return 0;
			}
		}

	case Trial_Chambers:
		if(mc<=MC_1_20)
			return 0;
		return biomeID!=deep_dark&&isOverworld(mc,biomeID);

	case Treasure:
		if(mc<=MC_1_12)
			return 0;
		return biomeID==beach||biomeID==snowy_beach;

	case Mineshaft:
		return isOverworld(mc,biomeID);

	case Desert_Well:
		return biomeID==desert;

	case Monument:
		if(mc<=MC_1_7)
			return 0;
		return isDeepOcean(biomeID);

	case Outpost:
		if(mc<=MC_1_13)
			return 0;
		if(mc>=MC_1_18){
			switch(biomeID){
			case desert:
			case plains:
			case savanna:
			case snowy_plains:
			case taiga:
			case meadow:
			case frozen_peaks:
			case jagged_peaks:
			case stony_peaks:
			case snowy_slopes:
			case grove:
			case cherry_grove:
				return 1;
			default:
				return 0;
			}
		}
		
	case Village:
		if(biomeID==plains||biomeID==desert||biomeID==savanna)
			return 1;
		if(mc>=MC_1_10&&biomeID==taiga)
			return 1;
		if(mc>=MC_1_14&&biomeID==snowy_tundra)
			return 1;
		if(mc>=MC_1_18&&biomeID==meadow)
			return 1;
		return 0;

	case Mansion:
		if(mc<=MC_1_10)
			return 0;
		return biomeID==dark_forest||biomeID==dark_forest_hills;

	case Fortress:
		return (biomeID==nether_wastes||biomeID==soul_sand_valley||
				biomeID==warped_forest||biomeID==crimson_forest||
				biomeID==basalt_deltas);

	case Bastion:
		if(mc<=MC_1_15)
			return 0;
		return (biomeID==nether_wastes||biomeID==soul_sand_valley||
				biomeID==warped_forest||biomeID==crimson_forest);

	case End_City:
		if(mc<=MC_1_8)
			return 0;
		return biomeID==end_midlands||biomeID==end_highlands;

	case End_Gateway:
		if(mc<=MC_1_12)
			return 0;
		return biomeID==end_highlands;

	default:
		fprintf(
			stderr,
			"isViableFeatureBiome: not implemented for structure type %d.\n",
			structureType);
		exit(1);
	}
	return 0;
}

static int mapViableBiome(const Layer*l,int*out,int x,int z,int w,int h){
	int err=mapBiome(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	int styp=((const int*)l->data)[0];
	int i,j;

	for(j=0;j<h;j++){
		for(i=0;i<w;i++){
			int biomeID=out[i+w*j];
			switch(styp){
			case Desert_Pyramid:
			case Desert_Well:
				if(biomeID==desert||isMesa(biomeID))
					return 0;
				break;
			case Jungle_Pyramid:
				if(biomeID==jungle)
					return 0;
				break;
			case Swamp_Hut:
				if(biomeID==swamp)
					return 0;
				break;
			case Igloo:
				if(biomeID==snowy_tundra||biomeID==snowy_taiga)
					return 0;
				break;
			case Treasure:
				if(isOceanic(biomeID))
					return 0;
				break;
			case Ocean_Ruin:
			case Shipwreck:
			case Monument:
				if(isOceanic(biomeID))
					return 0;
				break;
			case Mansion:
				if(biomeID==dark_forest)
					return 0;
				break;
			default:
				return 0;
			}
		}
	}

	return 1; 
}

static int mapViableShore(const Layer*l,int*out,int x,int z,int w,int h){
	int err=mapShore(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	int styp=((const int*)l->data)[0];
	int mc=((const int*)l->data)[1];
	int i,j;

	for(j=0;j<h;j++){
		for(i=0;i<w;i++){
			int biomeID=out[i+w*j];
			switch(styp){
			case Desert_Pyramid:
			case Jungle_Pyramid:
			case Swamp_Hut:
			case Igloo:
			case Ocean_Ruin:
			case Shipwreck:
			case Village:
			case Monument:
			case Mansion:
			case Treasure:
			case Desert_Well:
				if(isViableFeatureBiome(mc,styp,biomeID))
					return 0;
				break;

			default:
				return 0;
			}
		}
	}

	return 1;
}

static const uint64_t g_monument_biomes2=
	(1ULL<<deep_frozen_ocean)|(1ULL<<deep_cold_ocean)|(1ULL<<deep_ocean)|
	(1ULL<<deep_lukewarm_ocean)|(1ULL<<deep_warm_ocean);

static const uint64_t g_monument_biomes1=
	(1ULL<<ocean)|(1ULL<<deep_ocean)|(1ULL<<river)|(1ULL<<frozen_river)|
	(1ULL<<frozen_ocean)|(1ULL<<deep_frozen_ocean)|(1ULL<<cold_ocean)|
	(1ULL<<deep_cold_ocean)|(1ULL<<lukewarm_ocean)|(1ULL<<deep_lukewarm_ocean)|
	(1ULL<<warm_ocean)|(1ULL<<deep_warm_ocean);

int isViableStructurePos(int structureType,Generator*g,int x,int z,
						 uint32_t flags){
	int approx=0; 
	int viable=0;

	int64_t chunkX=x>>4;
	int64_t chunkZ=z>>4;

	
	
	
	int sampleX,sampleZ,sampleY;
	int id;

	if(g->dim==DIM_NETHER){
		if(structureType==Fortress&&g->mc<=MC_1_17)
			return 1;
		if(g->mc<=MC_1_15)
			return 0;
		if(structureType==Ruined_Portal_N)
			return 1;
		if(structureType==Fortress){ 
									 
			StructureConfig sc;
			if(!getStructureConfig(Fortress,g->mc,&sc))
				return 0;
			Pos rp={floordiv(x,sc.regionSize<<4),floordiv(z,sc.regionSize<<4)};
			if(!getStructurePos(Bastion,g->mc,g->seed,rp.x,rp.z,&rp))
				return 1;
			return !isViableStructurePos(Bastion,g,x,z,flags);
		}
		sampleY=0;
		if(g->mc>=MC_1_18&&structureType==Bastion){
			StructureVariant sv;
			getVariant(&sv,Bastion,g->mc,g->seed,x,z,-1);
			sampleX=(chunkX*32+2*sv.x+sv.sx-1)/2>>2;
			sampleZ=(chunkZ*32+2*sv.z+sv.sz-1)/2>>2;
			if(g->mc>=MC_1_19_2)
				sampleY=33>>2; 
		}else{
			sampleX=(chunkX*4)+2;
			sampleZ=(chunkZ*4)+2;
		}
		id=getBiomeAt(g,4,sampleX,sampleY,sampleZ);
		return isViableFeatureBiome(g->mc,structureType,id);
	}else if(g->dim==DIM_END){
		switch(structureType){
		case End_City:
			if(g->mc<=MC_1_8)
				return 0;
			break;
		case End_Gateway:
			if(g->mc<=MC_1_12)
				return 0;
			break;
		default:
			return 0;
		}
		
		
		
		id=getBiomeAt(g,16,chunkX,0,chunkZ);
		return isViableFeatureBiome(g->mc,structureType,id)?id:0;
	}

	

	Layer lbiome,lshore,*entry=0;
	int data[2]={structureType,g->mc};

	if(g->mc<=MC_1_17){
		lbiome=g->ls.layers[L_BIOME_256];
		lshore=g->ls.layers[L_SHORE_16];
		entry=g->entry;

		g->ls.layers[L_BIOME_256].data=(void*)data;
		g->ls.layers[L_BIOME_256].getMap=mapViableBiome;
		g->ls.layers[L_SHORE_16].data=(void*)data;
		g->ls.layers[L_SHORE_16].getMap=mapViableShore;
	}

	switch(structureType){
	case Trail_Ruins:
		if(g->mc<=MC_1_19)
			goto L_not_viable;
		goto L_feature;
	case Ocean_Ruin:
	case Shipwreck:
	case Treasure:
		if(g->mc<=MC_1_12)
			goto L_not_viable;
		goto L_feature;
	case Igloo:
		if(g->mc<=MC_1_8)
			goto L_not_viable;
		goto L_feature;
	case Desert_Pyramid:
	case Jungle_Pyramid:
	case Swamp_Hut:
	L_feature:
		if(g->mc<=MC_1_15){
			g->entry=&g->ls.layers[L_VORONOI_1];
			sampleX=chunkX*16+9;
			sampleZ=chunkZ*16+9;
		}else{
			if(g->mc<=MC_1_17)
				g->entry=&g->ls.layers[L_RIVER_MIX_4];
			sampleX=chunkX*4+2;
			sampleZ=chunkZ*4+2;
		}
		id=getBiomeAt(g,0,sampleX,319>>2,sampleZ);
		if(id<0||!isViableFeatureBiome(g->mc,structureType,id))
			goto L_not_viable;
		goto L_viable;

	case Desert_Well:
		if(g->mc<=MC_1_15){
			g->entry=&g->ls.layers[L_VORONOI_1];
			sampleX=x;
			sampleZ=z;
		}else{
			if(g->mc<=MC_1_17)
				g->entry=&g->ls.layers[L_RIVER_MIX_4];
			sampleX=x>>2;
			sampleZ=z>>2;
		}
		id=getBiomeAt(g,0,sampleX,319>>2,sampleZ);
		if(id<0||!isViableFeatureBiome(g->mc,structureType,id))
			goto L_not_viable;
		goto L_viable;

	case Village:
		if(g->mc<=MC_1_17){
			if(g->mc==MC_1_15){ 
								
				
				g->entry=&g->ls.layers[L_VORONOI_1];
				sampleX=chunkX*16+9;
				sampleZ=chunkZ*16+9;
			}else{
				g->entry=&g->ls.layers[L_RIVER_MIX_4];
				sampleX=chunkX*4+2;
				sampleZ=chunkZ*4+2;
			}
			id=getBiomeAt(g,0,sampleX,0,sampleZ);
			if(id<0||!isViableFeatureBiome(g->mc,structureType,id))
				goto L_not_viable;
			if(flags&&(uint32_t)id!=flags)
				goto L_not_viable;
			if(g->mc<=MC_1_9){ 
							   
				
				
				sampleX=chunkX*16+2;
				sampleZ=chunkZ*16+2;
				id=getBiomeAt(g,1,sampleX,0,sampleZ);
				if(id<0||!isViableFeatureBiome(g->mc,structureType,id))
					goto L_not_viable;
			}
			viable=id; 
			goto L_viable;
		}else{ 
			const int vv[]={plains,desert,savanna,taiga,snowy_tundra};
			size_t i;
			for(i=0;i<sizeof(vv)/sizeof(int);i++){
				if(flags&&flags!=(uint32_t)vv[i])
					continue;
				StructureVariant sv;
				getVariant(&sv,Village,g->mc,g->seed,x,z,vv[i]);
				sampleX=(chunkX*32+2*sv.x+sv.sx-1)/2>>2;
				sampleZ=(chunkZ*32+2*sv.z+sv.sz-1)/2>>2;
				sampleY=319>>2;
				id=getBiomeAt(g,0,sampleX,sampleY,sampleZ);
				if(id==vv[i]||(id==meadow&&vv[i]==plains)){
					viable=vv[i];
					goto L_viable;
				}
			}
			goto L_not_viable;
		}

	case Outpost:{
		if(g->mc<=MC_1_13)
			goto L_not_viable;
		uint64_t rng=g->seed;
		setAttemptSeed(&rng,chunkX,chunkZ);
		if(nextInt(&rng,5)!=0)
			goto L_not_viable;
		
		StructureConfig vilconf;
		if(!getStructureConfig(Village,g->mc,&vilconf))
			goto L_not_viable;
		int cx0=(chunkX-10),cx1=(chunkX+10);
		int cz0=(chunkZ-10),cz1=(chunkZ+10);
		int rx0=floordiv(cx0,vilconf.regionSize);
		int rx1=floordiv(cx1,vilconf.regionSize);
		int rz0=floordiv(cz0,vilconf.regionSize);
		int rz1=floordiv(cz1,vilconf.regionSize);
		int rx,rz;
		for(rz=rz0;rz<=rz1;rz++){
			for(rx=rx0;rx<=rx1;rx++){
				Pos p=getFeaturePos(vilconf,g->seed,rx,rz);
				int cx=p.x>>4,cz=p.z>>4;
				if(cx>=cx0&&cx<=cx1&&cz>=cz0&&cz<=cz1){
					if(g->mc>=MC_1_16_1)
						goto L_not_viable;
					if(isViableStructurePos(Village,g,p.x,p.z,0))
						goto L_not_viable;
				}
			}
		}
		if(g->mc>=MC_1_18){
			rng=chunkGenerateRnd(g->seed,chunkX,chunkZ);
			switch(nextInt(&rng,4)){
			case 0:
				sampleX=+15;
				sampleZ=+15;
				break;
			case 1:
				sampleX=-15;
				sampleZ=+15;
				break;
			case 2:
				sampleX=-15;
				sampleZ=-15;
				break;
			case 3:
				sampleX=+15;
				sampleZ=-15;
				break;
			default:
				return 0; 
			}
			sampleX=(chunkX*32+sampleX)/2>>2;
			sampleZ=(chunkZ*32+sampleZ)/2>>2;
		}else if(g->mc>=MC_1_16_1){
			g->entry=&g->ls.layers[L_RIVER_MIX_4];
			sampleX=chunkX*4+2;
			sampleZ=chunkZ*4+2;
		}else{
			g->entry=&g->ls.layers[L_VORONOI_1];
			sampleX=chunkX*16+9;
			sampleZ=chunkZ*16+9;
		}
		id=getBiomeAt(g,0,sampleX,319>>2,sampleZ);
		if(id<0||!isViableFeatureBiome(g->mc,structureType,id))
			goto L_not_viable;
		goto L_viable;
	}

	case Monument:
		if(g->mc<=MC_1_7)
			goto L_not_viable;
		else if(g->mc==MC_1_8){ 
								
			id=getBiomeAt(g,1,chunkX*16+8,0,chunkZ*16+8);
			if(id<0||!isDeepOcean(id))
				goto L_not_viable;
		}else if(g->mc<=MC_1_17){ 
								  
			
			g->entry=&g->ls.layers[L_SHORE_16];
			id=getBiomeAt(g,0,chunkX,0,chunkZ);
			if(id<0||!isDeepOcean(id))
				goto L_not_viable;
		}
		sampleX=chunkX*16+8;
		sampleZ=chunkZ*16+8;
		if(g->mc>=MC_1_9&&g->mc<=MC_1_17){ 
			if(!areBiomesViable(g,sampleX,63,sampleZ,16,g_monument_biomes2,0,
								approx))
				goto L_not_viable;
		}else if(g->mc>=MC_1_18){ 
								  
			id=getBiomeAt(g,4,sampleX>>2,36>>2,sampleZ>>2);
			if(!isDeepOcean(id))
				goto L_not_viable;
		}
		if(areBiomesViable(g,sampleX,63,sampleZ,29,g_monument_biomes1,0,approx))
			goto L_viable;
		goto L_not_viable;

	case Mansion:
		if(g->mc<=MC_1_10)
			goto L_not_viable;
		if(g->mc<=MC_1_17){
			sampleX=chunkX*16+8;
			sampleZ=chunkZ*16+8;
			uint64_t b=(1ULL<<dark_forest);
			uint64_t m=(1ULL<<(dark_forest_hills-128));
			if(!areBiomesViable(g,sampleX,0,sampleZ,32,b,m,approx))
				goto L_not_viable;
		}else{ 
			   
			
			
			
			
			sampleX=chunkX*16+7;
			sampleZ=chunkZ*16+7;
			id=getBiomeAt(g,4,sampleX>>2,319>>2,sampleZ>>2);
			if(id<0||!isViableFeatureBiome(g->mc,structureType,id))
				goto L_not_viable;
		}
		goto L_viable;

	case Ruined_Portal:
	case Ruined_Portal_N:
		if(g->mc<=MC_1_15)
			goto L_not_viable;
		goto L_viable;

	case Geode:
		if(g->mc<=MC_1_16)
			goto L_not_viable;
		goto L_viable;

	case Ancient_City:
		if(g->mc<=MC_1_18)
			goto L_not_viable;
		goto L_jigsaw;

	case Trial_Chambers:
		if(g->mc<=MC_1_20)
			goto L_not_viable;
	L_jigsaw:{
		StructureVariant sv;
		getVariant(&sv,structureType,g->mc,g->seed,x,z,-1);
		sampleX=(chunkX*32+2*sv.x+sv.sx-1)/2>>2;
		sampleZ=(chunkZ*32+2*sv.z+sv.sz-1)/2>>2;
		sampleY=sv.y>>2;
		id=getBiomeAt(g,4,sampleX,sampleY,sampleZ);
	}
		if(id<0||!isViableFeatureBiome(g->mc,structureType,id))
			goto L_not_viable;
		goto L_viable;

	case Mineshaft:
		goto L_viable;

	default:
		fprintf(stderr,
				"isViableStructurePos: bad structure type %d or dimension %d\n",
				structureType,g->dim);
		goto L_not_viable;
	}

L_viable:
	if(!viable)
		viable=1;
L_not_viable:
	if(g->mc<=MC_1_17){
		g->ls.layers[L_BIOME_256]=lbiome;
		g->ls.layers[L_SHORE_16]=lshore;
		g->entry=entry;
	}
	return viable;
}

int isViableStructureTerrain(int structType,Generator*g,int x,int z){
	int sx,sz;
	if(g->mc<=MC_1_17)
		return 1;
	if(structType==Desert_Pyramid||structType==Jungle_Temple){
		sx=(structType==Desert_Pyramid?21:12);
		sz=(structType==Desert_Pyramid?21:15);
	}else if(structType==Mansion){
		int cx=x>>4,cz=z>>4;
		uint64_t rng=chunkGenerateRnd(g->seed,cx,cz);
		int rot=nextInt(&rng,4);
		sx=5;
		sz=5;
		if(rot==0){
			sx=-5;
		}
		if(rot==1){
			sx=-5;
			sz=-5;
		}
		if(rot==2){
			sz=-5;
		}
		x=cx*16+7;
		z=cz*16+7;
	}else{
		return 1;
	}

	
	double corners[][2]={
		{(x+0)/4.0,(z+0)/4.0},
		{(x+sx)/4.0,(z+sz)/4.0},
		{(x+0)/4.0,(z+sz)/4.0},
		{(x+sx)/4.0,(z+0)/4.0},
	};
	int nptype=g->bn.nptype;
	int i,ret=1;
	g->bn.nptype=NP_DEPTH;
	for(i=0;i<4;i++){
		double depth=sampleClimatePara(&g->bn,0,corners[i][0],corners[i][1]);
		if(depth<0.48){
			ret=0;
			break;
		}
	}
	g->bn.nptype=nptype;
	return ret;
}





int getSurfaceHeight(const double ncol00[],const double ncol01[],
					 const double ncol10[],const double ncol11[],int colymin,
					 int colymax,int blockspercell,double dx,double dz);

void sampleNoiseColumnEnd(double column[],const SurfaceNoise*sn,
						  const EndNoise*en,int x,int z,int colymin,
						  int colymax);

int isViableEndCityTerrain(const Generator*g,const SurfaceNoise*sn,int blockX,
						   int blockZ){
	const EndNoise*en=&g->en;
	int chunkX=blockX>>4;
	int chunkZ=blockZ>>4;
	blockX=chunkX*16+7;
	blockZ=chunkZ*16+7;
	int cellx=(blockX>>3);
	int cellz=(blockZ>>3);

	enum{ y0=15,y1=18,yn=y1-y0+1 };
	double ncol[3][3][yn];

	sampleNoiseColumnEnd(ncol[0][0],sn,en,cellx,cellz,y0,y1);
	sampleNoiseColumnEnd(ncol[0][1],sn,en,cellx,cellz+1,y0,y1);
	sampleNoiseColumnEnd(ncol[1][0],sn,en,cellx+1,cellz,y0,y1);
	sampleNoiseColumnEnd(ncol[1][1],sn,en,cellx+1,cellz+1,y0,y1);

	int h00,h01,h10,h11;
	h00=getSurfaceHeight(ncol[0][0],ncol[0][1],ncol[1][0],ncol[1][1],y0,y1,4,
						 (blockX&7)/8.0,(blockZ&7)/8.0);

	uint64_t cs;
	if(en->mc<=MC_1_18)
		setSeed(&cs,chunkX+chunkZ*10387313ULL);
	else
		cs=chunkGenerateRnd(g->seed,chunkX,chunkZ);

	switch(nextInt(&cs,4)){
	case 0: 
		sampleNoiseColumnEnd(ncol[0][2],sn,en,cellx+0,cellz+2,y0,y1);
		sampleNoiseColumnEnd(ncol[1][2],sn,en,cellx+1,cellz+2,y0,y1);
		sampleNoiseColumnEnd(ncol[2][0],sn,en,cellx+2,cellz+0,y0,y1);
		sampleNoiseColumnEnd(ncol[2][1],sn,en,cellx+2,cellz+1,y0,y1);
		sampleNoiseColumnEnd(ncol[2][2],sn,en,cellx+2,cellz+2,y0,y1);
		h01=getSurfaceHeight(ncol[0][1],ncol[0][2],ncol[1][1],ncol[1][2],y0,y1,
							 4,((blockX)&7)/8.0,((blockZ+5)&7)/8.0);
		h10=getSurfaceHeight(ncol[1][0],ncol[1][1],ncol[2][0],ncol[2][1],y0,y1,
							 4,((blockX+5)&7)/8.0,((blockZ)&7)/8.0);
		h11=getSurfaceHeight(ncol[1][1],ncol[1][2],ncol[2][1],ncol[2][2],y0,y1,
							 4,((blockX+5)&7)/8.0,((blockZ+5)&7)/8.0);
		break;

	case 1: 
		sampleNoiseColumnEnd(ncol[0][2],sn,en,cellx+0,cellz+2,y0,y1);
		sampleNoiseColumnEnd(ncol[1][2],sn,en,cellx+1,cellz+2,y0,y1);
		h01=getSurfaceHeight(ncol[0][1],ncol[0][2],ncol[1][1],ncol[1][2],y0,y1,
							 4,((blockX)&7)/8.0,((blockZ+5)&7)/8.0);
		h10=getSurfaceHeight(ncol[0][0],ncol[0][1],ncol[1][0],ncol[1][1],y0,y1,
							 4,((blockX-5)&7)/8.0,((blockZ)&7)/8.0);
		h11=getSurfaceHeight(ncol[0][1],ncol[0][2],ncol[1][1],ncol[1][2],y0,y1,
							 4,((blockX-5)&7)/8.0,((blockZ+5)&7)/8.0);
		break;

	case 2: 
		h01=getSurfaceHeight(ncol[0][0],ncol[0][1],ncol[1][0],ncol[1][1],y0,y1,
							 4,((blockX)&7)/8.0,((blockZ-5)&7)/8.0);
		h10=getSurfaceHeight(ncol[0][0],ncol[0][1],ncol[1][0],ncol[1][1],y0,y1,
							 4,((blockX-5)&7)/8.0,((blockZ)&7)/8.0);
		h11=getSurfaceHeight(ncol[0][0],ncol[0][1],ncol[1][0],ncol[1][1],y0,y1,
							 4,((blockX-5)&7)/8.0,((blockZ-5)&7)/8.0);
		break;

	case 3: 
		sampleNoiseColumnEnd(ncol[2][0],sn,en,cellx+2,cellz+0,y0,y1);
		sampleNoiseColumnEnd(ncol[2][1],sn,en,cellx+2,cellz+1,y0,y1);
		h01=getSurfaceHeight(ncol[0][0],ncol[0][1],ncol[1][0],ncol[1][1],y0,y1,
							 4,((blockX)&7)/8.0,((blockZ-5)&7)/8.0);
		h10=getSurfaceHeight(ncol[1][0],ncol[1][1],ncol[2][0],ncol[2][1],y0,y1,
							 4,((blockX+5)&7)/8.0,((blockZ)&7)/8.0);
		h11=getSurfaceHeight(ncol[1][0],ncol[1][1],ncol[2][0],ncol[2][1],y0,y1,
							 4,((blockX+5)&7)/8.0,((blockZ-5)&7)/8.0);
		break;

	default:
		return 0; 
	}
	
	if(h01<h00)
		h00=h01;
	if(h10<h00)
		h00=h10;
	if(h11<h00)
		h00=h11;
	return h00>=60?h00:0;
}

#ifdef __cplusplus
}
#endif
