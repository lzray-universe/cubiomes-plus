// Based on cubiomes (https://github.com/Cubitect/cubiomes)
// Original work Copyright (c) 2020 Cubitect, licensed under MIT
// Modified work Copyright (c) 2025 lzray-universe

#include "generator.h"
#include "layers.h"

#include<array>
#include<cmath>
#include<cstddef>
#include<cstdio>
#include<cstdlib>
#include<cstring>

namespace cubiomes::generator_detail{
constexpr int kNoLayer=-1;
constexpr int kPreviousLayer=-2;

struct LayerSpec{
	int id;
	mapfunc_t*map;
	int8_t zoom;
	int8_t edge;
	uint64_t salt;
	int parent1;
	int parent2;
};

constexpr std::size_t to2DSize(int width,int height){
	return static_cast<std::size_t>(width)*height;
}

constexpr std::size_t to2DIndex(int x,int z,int width){
	return static_cast<std::size_t>(z)*width+x;
}

Layer*resolveLayerReference(Layer*layers,Layer*current,int id){
	if(id==kNoLayer)
		return nullptr;
	if(id==kPreviousLayer)
		return current;
	return layers+id;
}

Layer*appendLayerSpec(Layer*layers,int mc,Layer*current,const LayerSpec&spec){
	Layer*parent1=resolveLayerReference(layers,current,spec.parent1);
	Layer*parent2=resolveLayerReference(layers,current,spec.parent2);
	return setupLayer(layers+spec.id,spec.map,mc,spec.zoom,spec.edge,spec.salt,
					  parent1,parent2);
}

template<std::size_t N>
Layer*appendLayerSpecs(Layer*layers,int mc,Layer*current,
					   const LayerSpec (&specs)[N]){
	Layer*cursor=current;
	for(const LayerSpec&spec : specs)
		cursor=appendLayerSpec(layers,mc,cursor,spec);
	return cursor;
}

int toDeepOceanVariant(int oceanID){
	switch(oceanID){
	case lukewarm_ocean:
		return deep_lukewarm_ocean;
	case ocean:
		return deep_ocean;
	case cold_ocean:
		return deep_cold_ocean;
	case frozen_ocean:
		return deep_frozen_ocean;
	default:
		return oceanID;
	}
}

int mapOceanMixMod(const Layer*l,int*out,int x,int z,int w,int h){
	l->p2->getMap(l->p2,out,x,z,w,h);

	const std::size_t cellCount=to2DSize(w,h);
	auto*oceanCache=static_cast<int*>(std::malloc(cellCount*sizeof(int)));
	std::memcpy(oceanCache,out,cellCount*sizeof(int));

	l->p->getMap(l->p,out,x,z,w,h);

	for(int row=0;row<h;++row){
		for(int col=0;col<w;++col){
			const std::size_t idx=to2DIndex(col,row,w);
			const int landID=out[idx];
			if(!isOceanic(landID))
				continue;

			int oceanID=oceanCache[idx];
			if(landID==deep_ocean)
				oceanID=toDeepOceanVariant(oceanID);

			out[idx]=oceanID;
		}
	}

	std::free(oceanCache);
	return 0;
}

void expandOverworldPlane(int*cache,int sx,int sz,int sy){
	const std::size_t planeSize=to2DSize(sx,sz);
	for(int level=1;level<sy;++level){
		std::memcpy(cache+static_cast<std::size_t>(level)*planeSize,cache,
					planeSize*sizeof(int));
	}
}

bool usesLayerStackPipeline(int mc){ return mc>=MC_B1_8&&mc<=MC_1_17; }

bool usesBiomeNoisePipeline(int mc){ return mc>=MC_1_18; }

void installOceanVariantOverrides(Generator*g,int mc){
	g->ls.entry_16=setupLayer(g->xlayer+2,&mapOceanMixMod,mc,1,0,0,
							  g->ls.entry_16,&g->ls.layers[L_ZOOM_16_OCEAN]);

	g->ls.entry_64=setupLayer(g->xlayer+3,&mapOceanMixMod,mc,1,0,0,
							  g->ls.entry_64,&g->ls.layers[L_ZOOM_64_OCEAN]);

	g->ls.entry_256=setupLayer(g->xlayer+4,&mapOceanMixMod,mc,1,0,0,
							   g->ls.entry_256,&g->ls.layers[L_OCEAN_TEMP_256]);
}

void seedOverworldPipeline(Generator*g,uint64_t seed){
	if(g->mc<=MC_B1_7){
		setBetaBiomeSeed(&g->bnb,seed);
		return;
	}

	if(usesLayerStackPipeline(g->mc)){
		setLayerSeed(g->entry?g->entry:g->ls.entry_1,seed);
		return;
	}

	setBiomeSeed(&g->bn,seed,g->flags&LARGE_BIOMES);
}

uint64_t computeGenerationSha(const Generator*g,int dim,uint64_t seed){
	if(g->mc<MC_1_15)
		return 0;

	if(g->mc<=MC_1_17&&dim==DIM_OVERWORLD&&!g->entry)
		return g->ls.entry_1->startSalt;

	return getVoronoiSHA(seed);
}

size_t betaOceanColumnScratch(int scale,int sx,int sz){
	const int cellWidth=scale>>1;
	const int minSpan=(sx<sz?sx:sz);
	const int columnCount=((minSpan>>(2>>cellWidth))+1)*2+1;
	return static_cast<size_t>(columnCount)*sizeof(SeaLevelColumnNoiseBeta);
}

size_t voronoiSourceScratch(int sx,int sy,int sz){
	const int vx=((sx+3)>>2)+2;
	const int vy=((sy+3)>>2)+2;
	const int vz=((sz+3)>>2)+2;
	return static_cast<size_t>(vx)*vy*vz;
}

int generateLayerOverworld(const Generator*g,int*cache,Range r){
	const Layer*entry=getLayerForScale(g,r.scale);
	if(!entry)
		return -1;

	const int err=genArea(entry,cache,r.x,r.z,r.sx,r.sz);
	if(err)
		return err;

	expandOverworldPlane(cache,r.sx,r.sz,r.sy);
	return 0;
}

int generateBetaOverworld(const Generator*g,int*cache,Range r){
	int err=0;
	if(g->flags&NO_BETA_OCEAN){
		err=genBiomeNoiseBetaScaled(&g->bnb,nullptr,cache,r);
	}else{
		SurfaceNoiseBeta snb;
		initSurfaceNoiseBeta(&snb,g->seed);
		err=genBiomeNoiseBetaScaled(&g->bnb,&snb,cache,r);
	}

	if(err)
		return err;

	expandOverworldPlane(cache,r.sx,r.sz,r.sy);
	return 0;
}

int generateOverworld(const Generator*g,int*cache,Range r){
	if(usesLayerStackPipeline(g->mc))
		return generateLayerOverworld(g,cache,r);

	if(usesBiomeNoisePipeline(g->mc))
		return genBiomeNoiseScaled(&g->bn,cache,r,g->sha);

	return generateBetaOverworld(g,cache,r);
}

const Layer*layerForScale(const Generator*g,int scale){
	if(g->mc>MC_1_17)
		return nullptr;

	switch(scale){
	case 0:
		return g->entry;
	case 1:
		return g->ls.entry_1;
	case 4:
		return g->ls.entry_4;
	case 16:
		return g->ls.entry_16;
	case 64:
		return g->ls.entry_64;
	case 256:
		return g->ls.entry_256;
	default:
		return nullptr;
	}
}

mapfunc_t*selectLandMapper(int mc){
	if(mc==MC_B1_8)
		return mapLandB18;
	if(mc<=MC_1_6)
		return mapLand16;
	return mapLand;
}

Layer*buildInitialClimateLayers(Layer*layers,int mc,mapfunc_t*landMapper){
	if(mc==MC_B1_8){
		const LayerSpec specs[]={
			{L_CONTINENT_4096,mapContinent,1,0,1,kNoLayer,kNoLayer},
			{L_ZOOM_4096,mapZoomFuzzy,2,3,2000,kPreviousLayer,kNoLayer},
			{L_LAND_4096,landMapper,1,2,1,kPreviousLayer,kNoLayer},
			{L_ZOOM_2048,mapZoom,2,3,2001,kPreviousLayer,kNoLayer},
			{L_LAND_2048,landMapper,1,2,2,kPreviousLayer,kNoLayer},
			{L_ZOOM_1024,mapZoom,2,3,2002,kPreviousLayer,kNoLayer},
			{L_LAND_1024_A,landMapper,1,2,3,kPreviousLayer,kNoLayer},
			{L_ZOOM_512,mapZoom,2,3,2003,kPreviousLayer,kNoLayer},
			{L_LAND_512,landMapper,1,2,3,kPreviousLayer,kNoLayer},
			{L_ZOOM_256,mapZoom,2,3,2004,kPreviousLayer,kNoLayer},
			{L_LAND_256,landMapper,1,2,3,kPreviousLayer,kNoLayer},
			{L_BIOME_256,mapBiome,1,0,200,kPreviousLayer,kNoLayer},
			{L_ZOOM_128,mapZoom,2,3,1000,kPreviousLayer,kNoLayer},
			{L_ZOOM_64,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
			{L_NOISE_256,mapNoise,1,0,100,L_LAND_256,kNoLayer},
		};
		return appendLayerSpecs(layers,mc,nullptr,specs);
	}

	if(mc<=MC_1_6){
		const LayerSpec specs[]={
			{L_CONTINENT_4096,mapContinent,1,0,1,kNoLayer,kNoLayer},
			{L_ZOOM_2048,mapZoomFuzzy,2,3,2000,kPreviousLayer,kNoLayer},
			{L_LAND_2048,landMapper,1,2,1,kPreviousLayer,kNoLayer},
			{L_ZOOM_1024,mapZoom,2,3,2001,kPreviousLayer,kNoLayer},
			{L_LAND_1024_A,landMapper,1,2,2,kPreviousLayer,kNoLayer},
			{L_SNOW_1024,mapSnow16,1,2,2,kPreviousLayer,kNoLayer},
			{L_ZOOM_512,mapZoom,2,3,2002,kPreviousLayer,kNoLayer},
			{L_LAND_512,landMapper,1,2,3,kPreviousLayer,kNoLayer},
			{L_ZOOM_256,mapZoom,2,3,2003,kPreviousLayer,kNoLayer},
			{L_LAND_256,landMapper,1,2,4,kPreviousLayer,kNoLayer},
			{L_MUSHROOM_256,mapMushroom,1,2,5,kPreviousLayer,kNoLayer},
			{L_BIOME_256,mapBiome,1,0,200,kPreviousLayer,kNoLayer},
			{L_ZOOM_128,mapZoom,2,3,1000,kPreviousLayer,kNoLayer},
			{L_ZOOM_64,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
			{L_NOISE_256,mapNoise,1,0,100,L_MUSHROOM_256,kNoLayer},
		};
		return appendLayerSpecs(layers,mc,nullptr,specs);
	}

	const LayerSpec modernBase[]={
		{L_CONTINENT_4096,mapContinent,1,0,1,kNoLayer,kNoLayer},
		{L_ZOOM_2048,mapZoomFuzzy,2,3,2000,kPreviousLayer,kNoLayer},
		{L_LAND_2048,landMapper,1,2,1,kPreviousLayer,kNoLayer},
		{L_ZOOM_1024,mapZoom,2,3,2001,kPreviousLayer,kNoLayer},
		{L_LAND_1024_A,landMapper,1,2,2,kPreviousLayer,kNoLayer},
		{L_LAND_1024_B,landMapper,1,2,50,kPreviousLayer,kNoLayer},
		{L_LAND_1024_C,landMapper,1,2,70,kPreviousLayer,kNoLayer},
		{L_ISLAND_1024,mapIsland,1,2,2,kPreviousLayer,kNoLayer},
		{L_SNOW_1024,mapSnow,1,2,2,kPreviousLayer,kNoLayer},
		{L_LAND_1024_D,landMapper,1,2,3,kPreviousLayer,kNoLayer},
		{L_COOL_1024,mapCool,1,2,2,kPreviousLayer,kNoLayer},
		{L_HEAT_1024,mapHeat,1,2,2,kPreviousLayer,kNoLayer},
		{L_SPECIAL_1024,mapSpecial,1,2,3,kPreviousLayer,kNoLayer},
		{L_ZOOM_512,mapZoom,2,3,2002,kPreviousLayer,kNoLayer},
		{L_ZOOM_256,mapZoom,2,3,2003,kPreviousLayer,kNoLayer},
		{L_LAND_256,landMapper,1,2,4,kPreviousLayer,kNoLayer},
		{L_MUSHROOM_256,mapMushroom,1,2,5,kPreviousLayer,kNoLayer},
		{L_DEEP_OCEAN_256,mapDeepOcean,1,2,4,kPreviousLayer,kNoLayer},
		{L_BIOME_256,mapBiome,1,0,200,kPreviousLayer,kNoLayer},
	};

	Layer*cursor=appendLayerSpecs(layers,mc,nullptr,modernBase);
	if(mc>=MC_1_14){
		const LayerSpec bamboo={L_BAMBOO_256,mapBamboo,		1,		0,
								1001,		 kPreviousLayer,kNoLayer};
		cursor=appendLayerSpec(layers,mc,cursor,bamboo);
	}

	const LayerSpec modernTail[]={
		{L_ZOOM_128,mapZoom,2,3,1000,kPreviousLayer,kNoLayer},
		{L_ZOOM_64,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
		{L_BIOME_EDGE_64,mapBiomeEdge,1,2,1000,kPreviousLayer,kNoLayer},
		{L_RIVER_INIT_256,mapNoise,1,0,100,L_DEEP_OCEAN_256,kNoLayer},
	};
	return appendLayerSpecs(layers,mc,cursor,modernTail);
}

Layer*appendHillZoomLayers(Layer*layers,int mc,Layer*cursor){
	if(mc<=MC_1_0)
		return cursor;

	if(mc<=MC_1_12){
		const LayerSpec specs[]={
			{L_ZOOM_128_HILLS,mapZoom,2,3,0,kPreviousLayer,kNoLayer},
			{L_ZOOM_64_HILLS,mapZoom,2,3,0,kPreviousLayer,kNoLayer},
		};
		return appendLayerSpecs(layers,mc,cursor,specs);
	}

	const LayerSpec specs[]={
		{L_ZOOM_128_HILLS,mapZoom,2,3,1000,kPreviousLayer,kNoLayer},
		{L_ZOOM_64_HILLS,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
	};
	return appendLayerSpecs(layers,mc,cursor,specs);
}

Layer*buildScaleAndRiverLayers(Layer*layers,int mc,int largeBiomes,
							   mapfunc_t*landMapper,Layer*cursor){
	if(mc<=MC_1_0){
		const LayerSpec shoreline[]={
			{L_ZOOM_32,mapZoom,2,3,1000,L_ZOOM_64,kNoLayer},
			{L_LAND_32,landMapper,1,2,3,kPreviousLayer,kNoLayer},
			{L_SHORE_16,mapShore,1,2,1000,kPreviousLayer,kNoLayer},
			{L_ZOOM_16,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
			{L_ZOOM_8,mapZoom,2,3,1002,kPreviousLayer,kNoLayer},
			{L_ZOOM_4,mapZoom,2,3,1003,kPreviousLayer,kNoLayer},
			{L_SMOOTH_4,mapSmooth,1,2,1000,kPreviousLayer,kNoLayer},
		};
		cursor=appendLayerSpecs(layers,mc,cursor,shoreline);

		const LayerSpec river[]={
			{L_ZOOM_128_RIVER,mapZoom,2,3,1000,L_NOISE_256,kNoLayer},
			{L_ZOOM_64_RIVER,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
			{L_ZOOM_32_RIVER,mapZoom,2,3,1002,kPreviousLayer,kNoLayer},
			{L_ZOOM_16_RIVER,mapZoom,2,3,1003,kPreviousLayer,kNoLayer},
			{L_ZOOM_8_RIVER,mapZoom,2,3,1004,kPreviousLayer,kNoLayer},
			{L_ZOOM_4_RIVER,mapZoom,2,3,1005,kPreviousLayer,kNoLayer},
			{L_RIVER_4,mapRiver,1,2,1,kPreviousLayer,kNoLayer},
			{L_SMOOTH_4_RIVER,mapSmooth,1,2,1000,kPreviousLayer,kNoLayer},
		};
		return appendLayerSpecs(layers,mc,cursor,river);
	}

	if(mc<=MC_1_6){
		const LayerSpec terrain[]={
			{L_HILLS_64,mapHills,1,2,1000,L_ZOOM_64,L_ZOOM_64_HILLS},
			{L_ZOOM_32,mapZoom,2,3,1000,kPreviousLayer,kNoLayer},
			{L_LAND_32,landMapper,1,2,3,kPreviousLayer,kNoLayer},
			{L_ZOOM_16,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
			{L_SHORE_16,mapShore,1,2,1000,kPreviousLayer,kNoLayer},
			{L_SWAMP_RIVER_16,mapSwampRiver,1,0,1000,kPreviousLayer,kNoLayer},
			{L_ZOOM_8,mapZoom,2,3,1002,kPreviousLayer,kNoLayer},
			{L_ZOOM_4,mapZoom,2,3,1003,kPreviousLayer,kNoLayer},
		};
		cursor=appendLayerSpecs(layers,mc,cursor,terrain);

		if(largeBiomes){
			const LayerSpec largeZoom[]={
				{L_ZOOM_LARGE_A,mapZoom,2,3,1004,kPreviousLayer,kNoLayer},
				{L_ZOOM_LARGE_B,mapZoom,2,3,1005,kPreviousLayer,kNoLayer},
			};
			cursor=appendLayerSpecs(layers,mc,cursor,largeZoom);
		}

		const LayerSpec smoothing={L_SMOOTH_4,mapSmooth,	 1,		 2,
								   1000,	  kPreviousLayer,kNoLayer};
		cursor=appendLayerSpec(layers,mc,cursor,smoothing);

		const LayerSpec river[]={
			{L_ZOOM_128_RIVER,mapZoom,2,3,1000,L_NOISE_256,kNoLayer},
			{L_ZOOM_64_RIVER,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
			{L_ZOOM_32_RIVER,mapZoom,2,3,1002,kPreviousLayer,kNoLayer},
			{L_ZOOM_16_RIVER,mapZoom,2,3,1003,kPreviousLayer,kNoLayer},
			{L_ZOOM_8_RIVER,mapZoom,2,3,1004,kPreviousLayer,kNoLayer},
			{L_ZOOM_4_RIVER,mapZoom,2,3,1005,kPreviousLayer,kNoLayer},
		};
		cursor=appendLayerSpecs(layers,mc,cursor,river);

		if(largeBiomes){
			const LayerSpec riverZoom[]={
				{L_ZOOM_L_RIVER_A,mapZoom,2,3,1006,kPreviousLayer,kNoLayer},
				{L_ZOOM_L_RIVER_B,mapZoom,2,3,1007,kPreviousLayer,kNoLayer},
			};
			cursor=appendLayerSpecs(layers,mc,cursor,riverZoom);
		}

		const LayerSpec riverEnd[]={
			{L_RIVER_4,mapRiver,1,2,1,kPreviousLayer,kNoLayer},
			{L_SMOOTH_4_RIVER,mapSmooth,1,2,1000,kPreviousLayer,kNoLayer},
		};
		return appendLayerSpecs(layers,mc,cursor,riverEnd);
	}

	const LayerSpec terrain[]={
		{L_HILLS_64,mapHills,1,2,1000,L_BIOME_EDGE_64,L_ZOOM_64_HILLS},
		{L_SUNFLOWER_64,mapSunflower,1,0,1001,kPreviousLayer,kNoLayer},
		{L_ZOOM_32,mapZoom,2,3,1000,kPreviousLayer,kNoLayer},
		{L_LAND_32,landMapper,1,2,3,kPreviousLayer,kNoLayer},
		{L_ZOOM_16,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
		{L_SHORE_16,mapShore,1,2,1000,kPreviousLayer,kNoLayer},
		{L_ZOOM_8,mapZoom,2,3,1002,kPreviousLayer,kNoLayer},
		{L_ZOOM_4,mapZoom,2,3,1003,kPreviousLayer,kNoLayer},
	};
	cursor=appendLayerSpecs(layers,mc,cursor,terrain);

	if(largeBiomes){
		const LayerSpec largeZoom[]={
			{L_ZOOM_LARGE_A,mapZoom,2,3,1004,kPreviousLayer,kNoLayer},
			{L_ZOOM_LARGE_B,mapZoom,2,3,1005,kPreviousLayer,kNoLayer},
		};
		cursor=appendLayerSpecs(layers,mc,cursor,largeZoom);
	}

	const LayerSpec smoothing={L_SMOOTH_4,mapSmooth,	 1,		 2,
							   1000,	  kPreviousLayer,kNoLayer};
	cursor=appendLayerSpec(layers,mc,cursor,smoothing);

	const LayerSpec river[]={
		{L_ZOOM_128_RIVER,mapZoom,2,3,1000,L_RIVER_INIT_256,kNoLayer},
		{L_ZOOM_64_RIVER,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
		{L_ZOOM_32_RIVER,mapZoom,2,3,1000,kPreviousLayer,kNoLayer},
		{L_ZOOM_16_RIVER,mapZoom,2,3,1001,kPreviousLayer,kNoLayer},
		{L_ZOOM_8_RIVER,mapZoom,2,3,1002,kPreviousLayer,kNoLayer},
		{L_ZOOM_4_RIVER,mapZoom,2,3,1003,kPreviousLayer,kNoLayer},
	};
	cursor=appendLayerSpecs(layers,mc,cursor,river);

	if(largeBiomes&&mc==MC_1_7){
		const LayerSpec riverZoom[]={
			{L_ZOOM_L_RIVER_A,mapZoom,2,3,1004,kPreviousLayer,kNoLayer},
			{L_ZOOM_L_RIVER_B,mapZoom,2,3,1005,kPreviousLayer,kNoLayer},
		};
		cursor=appendLayerSpecs(layers,mc,cursor,riverZoom);
	}

	const LayerSpec riverEnd[]={
		{L_RIVER_4,mapRiver,1,2,1,kPreviousLayer,kNoLayer},
		{L_SMOOTH_4_RIVER,mapSmooth,1,2,1000,kPreviousLayer,kNoLayer},
	};
	return appendLayerSpecs(layers,mc,cursor,riverEnd);
}

Layer*appendVoronoiAndOceanLayers(LayerStack*stack,int mc,Layer*cursor){
	Layer*layers=stack->layers;
	const LayerSpec riverMix={L_RIVER_MIX_4,mapRiverMix,	1,0,100,
							  L_SMOOTH_4,	L_SMOOTH_4_RIVER};
	cursor=appendLayerSpec(layers,mc,cursor,riverMix);

	if(mc<=MC_1_12){
		const LayerSpec voronoi={L_VORONOI_1,mapVoronoi114, 4,		3,
								 10,		 kPreviousLayer,kNoLayer};
		return appendLayerSpec(layers,mc,cursor,voronoi);
	}

	const LayerSpec oceanTemp={L_OCEAN_TEMP_256,mapOceanTemp,1,0,2,
							   kNoLayer,		kNoLayer};
	cursor=appendLayerSpec(layers,mc,cursor,oceanTemp);
	cursor->noise=&stack->oceanRnd;

	const LayerSpec oceanZoom[]={
		{L_ZOOM_128_OCEAN,mapZoom,2,3,2001,kPreviousLayer,kNoLayer},
		{L_ZOOM_64_OCEAN,mapZoom,2,3,2002,kPreviousLayer,kNoLayer},
		{L_ZOOM_32_OCEAN,mapZoom,2,3,2003,kPreviousLayer,kNoLayer},
		{L_ZOOM_16_OCEAN,mapZoom,2,3,2004,kPreviousLayer,kNoLayer},
		{L_ZOOM_8_OCEAN,mapZoom,2,3,2005,kPreviousLayer,kNoLayer},
		{L_ZOOM_4_OCEAN,mapZoom,2,3,2006,kPreviousLayer,kNoLayer},
	};
	cursor=appendLayerSpecs(layers,mc,cursor,oceanZoom);

	const LayerSpec oceanMix={L_OCEAN_MIX_4,mapOceanMix,  1,17,100,
							  L_RIVER_MIX_4,L_ZOOM_4_OCEAN};
	cursor=appendLayerSpec(layers,mc,cursor,oceanMix);

	if(mc<=MC_1_14){
		const LayerSpec voronoi={L_VORONOI_1,mapVoronoi114, 4,		3,
								 10,		 kPreviousLayer,kNoLayer};
		return appendLayerSpec(layers,mc,cursor,voronoi);
	}

	const LayerSpec voronoi={L_VORONOI_1,	mapVoronoi,	   4,	   3,
							 LAYER_INIT_SHA,kPreviousLayer,kNoLayer};
	return appendLayerSpec(layers,mc,cursor,voronoi);
}

void assignStackEntries(LayerStack*stack,int mc,int largeBiomes){
	Layer*layers=stack->layers;
	stack->entry_4=layers+(mc<=MC_1_12?L_RIVER_MIX_4:L_OCEAN_MIX_4);

	if(largeBiomes){
		stack->entry_16=layers+L_ZOOM_4;
		stack->entry_64=layers+(mc<=MC_1_6?L_SWAMP_RIVER_16:L_SHORE_16);
		stack->entry_256=layers+(mc<=MC_1_6?L_HILLS_64:L_SUNFLOWER_64);
		return;
	}

	if(mc>=MC_1_1){
		stack->entry_16=layers+(mc<=MC_1_6?L_SWAMP_RIVER_16:L_SHORE_16);
		stack->entry_64=layers+(mc<=MC_1_6?L_HILLS_64:L_SUNFLOWER_64);
		stack->entry_256=layers+(mc<=MC_1_14?L_BIOME_256:L_BAMBOO_256);
		return;
	}

	stack->entry_16=layers+L_ZOOM_16;
	stack->entry_64=layers+L_ZOOM_64;
	stack->entry_256=layers+L_BIOME_256;
}

void propagateLayerScale(Layer*layer,int scale){
	if(!layer)
		return;

	layer->scale=scale;
	propagateLayerScale(layer->p,scale*layer->zoom);
	propagateLayerScale(layer->p2,scale*layer->zoom);
}

constexpr float kBiomeKernel[25]={
	3.302044127f,4.104975761f,4.545454545f,4.104975761f,3.302044127f,
	4.104975761f,6.194967155f,8.333333333f,6.194967155f,4.104975761f,
	4.545454545f,8.333333333f,50.00000000f,8.333333333f,4.545454545f,
	4.104975761f,6.194967155f,8.333333333f,6.194967155f,4.104975761f,
	3.302044127f,4.104975761f,4.545454545f,4.104975761f,3.302044127f,
};

int mapDepthFromBiomeNoise(float*y,int*ids,const Generator*g,int x,int z,int w,
						   int h){
	if(g->bn.nptype!=-1&&g->bn.nptype!=NP_DEPTH)
		return 1;

	for(int64_t row=0;row<h;++row){
		for(int64_t col=0;col<w;++col){
			const std::size_t idx=
				to2DIndex(static_cast<int>(col),static_cast<int>(row),w);
			int64_t np[6];
			const int biome=sampleBiomeNoise(&g->bn,np,x+static_cast<int>(col),
											 0,z+static_cast<int>(row),0,0);
			if(ids)
				ids[idx]=biome;
			y[idx]=np[NP_DEPTH]/76.0f;
		}
	}
	return 0;
}

int mapDepthFromBetaNoise(float*y,const Generator*g,int x,int z,int w,int h){
	SurfaceNoiseBeta snb;
	initSurfaceNoiseBeta(&snb,g->seed);

	for(int64_t row=0;row<h;++row){
		for(int64_t col=0;col<w;++col){
			const int sampleX=(x+static_cast<int>(col))*4+2;
			const int sampleZ=(z+static_cast<int>(row))*4+2;
			y[to2DIndex(static_cast<int>(col),static_cast<int>(row),w)]=
				approxSurfaceBeta(&g->bnb,&snb,sampleX,sampleZ);
		}
	}

	return 0;
}

void buildDepthScaleMap(double*depth,double*scale,int*ids,const Generator*g,
						int x,int z,int w,int h){
	const Range r={4,x-2,z-2,w+5,h+5,0,1};
	int*cache=allocCache(g,r);
	genBiomes(g,cache,r);

	for(int64_t row=0;row<h;++row){
		for(int64_t col=0;col<w;++col){
			const int rowInt=static_cast<int>(row);
			const int colInt=static_cast<int>(col);
			const std::size_t idx=to2DIndex(colInt,rowInt,w);
			const int centerBiome=cache[(rowInt+2)*r.sx+(colInt+2)];

			double centerDepth=0;
			double centerScale=0;
			getBiomeDepthAndScale(centerBiome,&centerDepth,&centerScale,0);

			double totalWeight=0;
			double weightedScale=0;
			double weightedDepth=0;
			for(int kz=0;kz<5;++kz){
				for(int kx=0;kx<5;++kx){
					double neighborDepth=0;
					double neighborScale=0;
					const int biome=cache[(rowInt+kz)*r.sx+(colInt+kx)];
					getBiomeDepthAndScale(biome,&neighborDepth,&neighborScale,
										  0);

					float weight=kBiomeKernel[kz*5+kx]/(neighborDepth+2);
					if(neighborDepth>centerDepth)
						weight*=0.5f;

					weightedScale+=neighborScale*weight;
					weightedDepth+=neighborDepth*weight;
					totalWeight+=weight;
				}
			}

			weightedScale/=totalWeight;
			weightedDepth/=totalWeight;
			weightedScale=weightedScale*0.9+0.1;
			weightedDepth=(weightedDepth*4.0-1)/8;
			weightedScale=96/weightedScale;
			weightedDepth=weightedDepth*17./64;

			depth[idx]=weightedDepth;
			scale[idx]=weightedScale;
			if(ids)
				ids[idx]=centerBiome;
		}
	}

	std::free(cache);
}

float estimateSurfaceHeight(const SurfaceNoise*sn,int px,int pz,double depth,
							double scale){
	double offset=sampleOctaveAmp(&sn->octdepth,px*200,10,pz*200,1,0,1);
	offset*=65535./8000;
	if(offset<0)
		offset=-0.3*offset;
	offset=offset*3-2;
	if(offset>1)
		offset=1;
	offset*=17./64;
	if(offset<0)
		offset*=1./28;
	else
		offset*=1./40;

	double vmin=0;
	double vmax=0;
	int ytest=8;
	int ymin=0;
	int ymax=32;
	do{
		double samples[2];
		for(int k=0;k<2;++k){
			const int py=ytest+k;
			double noise=sampleSurfaceNoise(sn,px,py,pz);
			double falloff=1-2*py/32.0+offset-0.46875;
			falloff=scale*(falloff+depth);
			noise+=(falloff>0?4*falloff:falloff);
			samples[k]=noise;

			if(noise>=0&&py>ymin){
				ymin=py;
				vmin=noise;
			}
			if(noise<0&&py<ymax){
				ymax=py;
				vmax=noise;
			}
		}

		double step=samples[0]/(samples[0]-samples[1]);
		step=(step<=0?std::floor(step):std::ceil(step));
		ytest+=static_cast<int>(step);
		if(ytest<=ymin)
			ytest=ymin+1;
		if(ytest>=ymax)
			ytest=ymax-1;
	}while(ymax-ymin>1);

	return static_cast<float>(8*(vmin/(vmin-vmax)+ymin));
}
} 

extern "C"{

void setupGenerator(Generator*g,int mc,uint32_t flags){
	g->mc=mc;
	g->dim=DIM_UNDEF;
	g->flags=flags;
	g->seed=0;
	g->sha=0;

	if(cubiomes::generator_detail::usesLayerStackPipeline(mc)){
		setupLayerStack(&g->ls,mc,flags&LARGE_BIOMES);
		g->entry=nullptr;
		if((flags&FORCE_OCEAN_VARIANTS)&&mc>=MC_1_13)
			cubiomes::generator_detail::installOceanVariantOverrides(g,mc);
	}else if(cubiomes::generator_detail::usesBiomeNoisePipeline(mc)){
		initBiomeNoise(&g->bn,mc);
	}else{
		g->bnb.mc=mc;
	}
}

void applySeed(Generator*g,int dim,uint64_t seed){
	g->dim=dim;
	g->seed=seed;
	g->sha=0;

	if(dim==DIM_OVERWORLD){
		cubiomes::generator_detail::seedOverworldPipeline(g,seed);
	}else if(dim==DIM_NETHER){
		if(g->mc>=MC_1_16_1)
			setNetherSeed(&g->nn,seed);
	}else if(dim==DIM_END){
		if(g->mc>=MC_1_9)
			setEndSeed(&g->en,g->mc,seed);
	}

	g->sha=cubiomes::generator_detail::computeGenerationSha(g,dim,seed);
}

size_t getMinCacheSize(const Generator*g,int scale,int sx,int sy,int sz){
	const int effectiveSy=(sy==0?1:sy);
	size_t len=static_cast<size_t>(sx)*sz*effectiveSy;

	if(g->mc<=MC_B1_7&&scale<=4&&!(g->flags&NO_BETA_OCEAN)){
		len+=cubiomes::generator_detail::betaOceanColumnScratch(scale,sx,sz);
	}else if(cubiomes::generator_detail::usesLayerStackPipeline(g->mc)&&
			 g->dim==DIM_OVERWORLD){
		const Layer*entry=getLayerForScale(g,scale);
		if(!entry){
			std::printf(
				"getMinCacheSize(): failed to determine scaled entry\n");
			return 0;
		}
		const size_t len2d=getMinLayerCacheSize(entry,sx,sz);
		len+=len2d-static_cast<size_t>(sx)*sz;
	}else if((g->mc>=MC_1_18||g->dim!=DIM_OVERWORLD)&&scale<=1){
		len+=
			cubiomes::generator_detail::voronoiSourceScratch(sx,effectiveSy,sz);
	}

	return len;
}

int*allocCache(const Generator*g,Range r){
	size_t len=getMinCacheSize(g,r.scale,r.sx,r.sy,r.sz);
	if(len==0)
		return nullptr;
	return static_cast<int*>(std::calloc(len,sizeof(int)));
}

int genBiomes(const Generator*g,int*cache,Range r){
	if(g->dim==DIM_OVERWORLD)
		return cubiomes::generator_detail::generateOverworld(g,cache,r);

	if(g->dim==DIM_NETHER)
		return genNetherScaled(&g->nn,cache,r,g->mc,g->sha);

	if(g->dim==DIM_END)
		return genEndScaled(&g->en,cache,r,g->mc,g->sha);

	return 1;
}

int getBiomeAt(const Generator*g,int scale,int x,int y,int z){
	const Range r={scale,x,z,1,1,y,1};
	const size_t cacheLen=getMinCacheSize(g,scale,1,1,1);
	if(cacheLen==0)
		return none;

	constexpr size_t kStackCacheInts=1024;
	if(cacheLen<=kStackCacheInts){
		std::array<int,kStackCacheInts> stackCache;
		return genBiomes(g,stackCache.data(),r)==0?stackCache[0]:none;
	}

	int*heapCache=
		static_cast<int*>(std::malloc(cacheLen*sizeof(*heapCache)));
	if(!heapCache)
		return none;

	const int status=genBiomes(g,heapCache,r);
	const int id=status==0?heapCache[0]:none;
	std::free(heapCache);
	return id;
}

const Layer*getLayerForScale(const Generator*g,int scale){
	return cubiomes::generator_detail::layerForScale(g,scale);
}

Layer*setupLayer(Layer*l,mapfunc_t*map,int mc,int8_t zoom,int8_t edge,
				 uint64_t saltbase,Layer*p,Layer*p2){
	
	l->getMap=map;
	l->mc=mc;
	l->zoom=zoom;
	l->edge=edge;
	l->scale=0;
	if(saltbase==0||saltbase==LAYER_INIT_SHA)
		l->layerSalt=saltbase;
	else
		l->layerSalt=getLayerSalt(saltbase);
	l->startSalt=0;
	l->startSeed=0;
	l->noise=nullptr;
	l->data=nullptr;
	l->p=p;
	l->p2=p2;
	return l;
}

void setupLayerStack(LayerStack*g,int mc,int largeBiomes){
	if(mc<MC_1_3)
		largeBiomes=0;

	std::memset(g,0,sizeof(LayerStack));
	Layer*layers=g->layers;
	mapfunc_t*landMapper=cubiomes::generator_detail::selectLandMapper(mc);

	Layer*entry=cubiomes::generator_detail::buildInitialClimateLayers(
		layers,mc,landMapper);
	entry=cubiomes::generator_detail::appendHillZoomLayers(layers,mc,entry);
	entry=cubiomes::generator_detail::buildScaleAndRiverLayers(
		layers,mc,largeBiomes,landMapper,entry);
	entry=cubiomes::generator_detail::appendVoronoiAndOceanLayers(g,mc,entry);

	g->entry_1=entry;
	cubiomes::generator_detail::assignStackEntries(g,mc,largeBiomes);
	cubiomes::generator_detail::propagateLayerScale(g->entry_1,1);
}




static void getMaxArea(const Layer*layer,int areaX,int areaZ,int*maxX,int*maxZ,
					   size_t*siz){
	if(layer==nullptr)
		return;

	areaX+=layer->edge;
	areaZ+=layer->edge;

	
	if(layer->p2||layer->zoom!=1)
		*siz+=areaX*areaZ;

	if(areaX>*maxX)
		*maxX=areaX;
	if(areaZ>*maxZ)
		*maxZ=areaZ;

	if(layer->zoom==2){
		areaX>>=1;
		areaZ>>=1;
	}else if(layer->zoom==4){
		areaX>>=2;
		areaZ>>=2;
	}

	getMaxArea(layer->p,areaX,areaZ,maxX,maxZ,siz);
	if(layer->p2)
		getMaxArea(layer->p2,areaX,areaZ,maxX,maxZ,siz);
}

size_t getMinLayerCacheSize(const Layer*layer,int sizeX,int sizeZ){
	int maxX=sizeX,maxZ=sizeZ;
	size_t bufsiz=0;
	getMaxArea(layer,sizeX,sizeZ,&maxX,&maxZ,&bufsiz);
	return bufsiz+maxX*(size_t)maxZ;
}

int genArea(const Layer*layer,int*out,int areaX,int areaZ,int areaWidth,
			int areaHeight){
	std::memset(out,0,sizeof(*out)*areaWidth*areaHeight);
	return layer->getMap(layer,out,areaX,areaZ,areaWidth,areaHeight);
}

int mapApproxHeight(float*y,int*ids,const Generator*g,const SurfaceNoise*sn,
					int x,int z,int w,int h){
	if(g->dim==DIM_NETHER)
		return 127;

	if(g->dim==DIM_END){
		if(g->mc<=MC_1_8)
			return 1;
		return mapEndSurfaceHeight(y,&g->en,sn,x,z,w,h,4,0);
	}

	if(g->mc>=MC_1_18)
		return cubiomes::generator_detail::mapDepthFromBiomeNoise(y,ids,g,x,z,w,
																  h);

	if(g->mc<=MC_B1_7)
		return cubiomes::generator_detail::mapDepthFromBetaNoise(y,g,x,z,w,h);

	auto*depthBuffer=static_cast<double*>(std::malloc(sizeof(double)*2*w*h));
	double*scaleBuffer=depthBuffer+static_cast<std::size_t>(w)*h;
	cubiomes::generator_detail::buildDepthScaleMap(depthBuffer,scaleBuffer,ids,
												   g,x,z,w,h);

	for(int row=0;row<h;++row){
		for(int col=0;col<w;++col){
			const std::size_t idx=
				cubiomes::generator_detail::to2DIndex(col,row,w);
			y[idx]=cubiomes::generator_detail::estimateSurfaceHeight(
				sn,x+col,z+row,depthBuffer[idx],scaleBuffer[idx]);
		}
	}

	std::free(depthBuffer);
	return 0;
}

} 
