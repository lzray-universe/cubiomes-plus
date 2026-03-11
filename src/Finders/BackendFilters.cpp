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





double
inverf(double x){ 
	double t=x,dt=1;
	while(fabs(dt)>FLT_EPSILON){
		dt=0.5*sqrt(PI)*(erf(t)-x)/exp(-t*t);
		t-=dt;
	}
	return t;
}

void wilson(double n,double p,double z,double*lo,
			double*hi){ 
	double s=z*z/n;
	double t=1/(1+s);
	double w=t*(p+0.5*s);
	double d=t*z*sqrt((p*(1-p)+0.25*s)/n)+FLT_EPSILON;
	*lo=w-d;
	*hi=w+d;
}

int monteCarloBiomes(Generator*g,Range r,uint64_t*rng,double coverage,
					 double confidence,
					 int (*eval)(Generator*g,int scale,int x,int y,int z,void*),
					 void*data){
	if(r.sy==0)
		r.sy=1;

	struct touple{
		int x,y,z;
	}*buf=0;
	size_t n=(size_t)r.sx*r.sy*r.sz;

	
	double zscore=sqrt(2.0)*inverf(confidence);

	
	
	
	
	double wn=zscore*sqrt(n);
	double wlo,whi;
	wilson(wn,coverage,zscore,&wlo,&whi);

	
	
	
	if(n<4*wn&&n<INT_MAX)
		buf=(struct touple*)malloc(n*sizeof(*buf));

	if(buf){
		size_t idx=0;
		int i,k,j;
		for(k=0;k<r.sy;k++){
			for(j=0;j<r.sz;j++){
				for(i=0;i<r.sx;i++){
					buf[idx].x=i;
					buf[idx].y=k;
					buf[idx].z=j;
					idx++;
				}
			}
		}
	}

	size_t i=0;
	double m=0; 
	double x=0; 
	int ret=1;

	
	for(i=0;i<n;i++){
		struct touple t;
		if(buf){
			int j=n-i;
			int k=nextInt(rng,j);
			t=buf[k];
			if(k!=j-1){
				buf[k]=buf[j-1];
				buf[j-1]=t;
			}
		}else{
			t.x=nextInt(rng,r.sx);
			t.y=nextInt(rng,r.sy);
			t.z=nextInt(rng,r.sz);
		}

		int status=eval(g,r.scale,r.x+t.x,r.y+t.y,r.z+t.z,data);
		if(status==-1)
			continue;
		else if(status==0)
			;
		else if(status==1)
			x+=1.0;
		else{
			ret=0;
			break;
		}
		m+=1.0;

		
		double per_m=1.0/m;
		double lo,hi;
		wilson(m,x*per_m,zscore,&lo,&hi);

		if(lo-per_m>coverage){
			ret=1;
			break;
		}
		if(hi+per_m<coverage){
			ret=0;
			break;
		}

		if(hi-lo<whi-wlo){ 
			ret=x*per_m>coverage;
			break;
		}
	}
	if(buf)
		free(buf);
	return ret;
}

void setupBiomeFilter(BiomeFilter*bf,int mc,uint32_t flags,const int*required,
					  int requiredLen,const int*excluded,int excludedLen,
					  const int*matchany,int matchanyLen){
	int i,id;

	memset(bf,0,sizeof(*bf));
	bf->flags=flags;

	
	
	
	for(i=0;i<matchanyLen;i++){
		id=matchany[i];
		if(id<128)
			bf->biomeToPick|=(1ULL<<id);
		else
			bf->biomeToPickM|=(1ULL<<(id-128));

		BiomeFilter ibf;
		setupBiomeFilter(&ibf,mc,0,&id,1,0,0,0,0);
		if(i==0){
			bf->tempsToFind=ibf.tempsToFind;
			bf->otempToFind=ibf.otempToFind;
			bf->majorToFind=ibf.majorToFind;
			bf->edgesToFind=ibf.edgesToFind;
			bf->raresToFind=ibf.raresToFind;
			bf->raresToFindM=ibf.raresToFindM;
			bf->shoreToFind=ibf.shoreToFind;
			bf->shoreToFindM=ibf.shoreToFindM;
			bf->riverToFind=ibf.riverToFind;
			bf->riverToFindM=ibf.riverToFindM;
			bf->oceanToFind=ibf.oceanToFind;
		}else{
			bf->tempsToFind&=ibf.tempsToFind;
			bf->otempToFind&=ibf.otempToFind;
			bf->majorToFind&=ibf.majorToFind;
			bf->edgesToFind&=ibf.edgesToFind;
			bf->raresToFind&=ibf.raresToFind;
			bf->raresToFindM&=ibf.raresToFindM;
			bf->shoreToFind&=ibf.shoreToFind;
			bf->shoreToFindM&=ibf.shoreToFindM;
			bf->riverToFind&=ibf.riverToFind;
			bf->riverToFindM&=ibf.riverToFindM;
			bf->oceanToFind&=ibf.oceanToFind;
		}
	}

	
	
	
	for(i=0;i<excludedLen;i++){
		id=excluded[i];
		if(id&~0xbf) 
		{
			fprintf(stderr,"setupBiomeFilter: biomeID=%d not supported.\n",id);
			exit(-1);
		}
		if(id<128)
			bf->biomeToExcl|=(1ULL<<id);
		else
			bf->biomeToExclM|=(1ULL<<(id-128));
	}
	if(excludedLen&&mc>=MC_1_7){ 
		uint64_t b,m;
		int j;
		for(j=Oceanic;j<=Freezing+Special;j++){
			b=m=0;
			int temp=(j<=Freezing)?j:((j-Special)|0xf00);
			genPotential(&b,&m,L_SPECIAL_1024,mc,flags,temp);
			if((bf->biomeToExcl&b)||(bf->biomeToExclM&m))
				bf->tempsToExcl|=(1ULL<<j);
		}
		for(j=0;j<256;j++){
			if(!isOverworld(mc,j))
				continue;
			if(j<128){
				b=m=0;
				genPotential(&b,&m,L_BIOME_256,mc,flags,j);
				if((~bf->biomeToExcl&b)||(~bf->biomeToExclM&m))
					bf->majorToExcl|=(1ULL<<j);
			}
			b=m=0;
			genPotential(&b,&m,L_BIOME_EDGE_64,mc,flags,j);
			if((~bf->biomeToExcl&b)||(~bf->biomeToExclM&m)){
				if(j<128)
					bf->edgesToExcl|=(1ULL<<j);
				else 
					bf->edgesToExcl|=(1ULL<<(j-128));
			}
			b=m=0;
			genPotential(&b,&m,L_SUNFLOWER_64,mc,flags,j);
			if((~bf->biomeToExcl&b)||(~bf->biomeToExclM&m)){
				if(j<128)
					bf->raresToExcl|=(1ULL<<j);
				else
					bf->raresToExclM|=(1ULL<<(j-128));
			}
			b=m=0;
			genPotential(&b,&m,L_SHORE_16,mc,flags,j);
			if((~bf->biomeToExcl&b)||(~bf->biomeToExclM&m)){
				if(j<128)
					bf->shoreToExcl|=(1ULL<<j);
				else
					bf->shoreToExclM|=(1ULL<<(j-128));
			}
			b=m=0;
			genPotential(&b,&m,L_RIVER_MIX_4,mc,flags,j);
			if((~bf->biomeToExcl&b)||(~bf->biomeToExclM&m)){
				if(j<128)
					bf->riverToExcl|=(1ULL<<j);
				else
					bf->riverToExclM|=(1ULL<<(j-128));
			}
		}
	}

	
	
	
	for(i=0;i<requiredLen;i++){
		id=required[i];
		if(id&~0xbf) 
		{
			fprintf(stderr,"setupBiomeFilter: biomeID=%d not supported.\n",id);
			exit(-1);
		}

		switch(id){
		case mushroom_fields:
			
			bf->raresToFind|=(1ULL<<mushroom_fields);
			
		case mushroom_field_shore:
			bf->tempsToFind|=(1ULL<<Oceanic);
			bf->majorToFind|=(1ULL<<mushroom_fields);
			bf->riverToFind|=(1ULL<<id);
			break;

		case badlands_plateau:
		case wooded_badlands_plateau:
		case badlands:
		case eroded_badlands:
		case modified_badlands_plateau:
		case modified_wooded_badlands_plateau:
			bf->tempsToFind|=(1ULL<<(Warm+Special));
			if(id==badlands_plateau||id==modified_badlands_plateau)
				bf->majorToFind|=(1ULL<<badlands_plateau);
			if(id==wooded_badlands_plateau||
			   id==modified_wooded_badlands_plateau)
				bf->majorToFind|=(1ULL<<wooded_badlands_plateau);
			if(id<128){
				bf->raresToFind|=(1ULL<<id);
				bf->riverToFind|=(1ULL<<id);
			}else{
				bf->raresToFindM|=(1ULL<<(id-128));
				bf->riverToFindM|=(1ULL<<(id-128));
			}
			break;

		case jungle:
		case jungle_edge:
		case jungle_hills:
		case modified_jungle:
		case modified_jungle_edge:
		case bamboo_jungle:
		case bamboo_jungle_hills:
			bf->tempsToFind|=(1ULL<<(Lush+Special));
			bf->majorToFind|=(1ULL<<jungle);
			if(id==bamboo_jungle||id==bamboo_jungle_hills){
				
				bf->edgesToFind|=(1ULL<<(bamboo_jungle&0x3f));
				bf->raresToFindM|=(1ULL<<(id-128));
				bf->riverToFindM|=(1ULL<<(id-128));
			}else if(id==jungle_edge){
				
				bf->riverToFind|=(1ULL<<jungle_edge);
			}else{
				if(id==modified_jungle_edge)
					bf->edgesToFind|=(1ULL<<jungle_edge);
				else
					bf->edgesToFind|=(1ULL<<jungle);
				if(id<128){
					bf->raresToFind|=(1ULL<<id);
					bf->riverToFind|=(1ULL<<id);
				}else{
					bf->raresToFindM|=(1ULL<<(id-128));
					bf->riverToFindM|=(1ULL<<(id-128));
				}
			}
			break;

		case giant_tree_taiga:
		case giant_tree_taiga_hills:
		case giant_spruce_taiga:
		case giant_spruce_taiga_hills:
			bf->tempsToFind|=(1ULL<<(Cold+Special));
			bf->majorToFind|=(1ULL<<giant_tree_taiga);
			bf->edgesToFind|=(1ULL<<giant_tree_taiga);
			if(id<128){
				bf->raresToFind|=(1ULL<<id);
				bf->riverToFind|=(1ULL<<id);
			}else{
				bf->raresToFindM|=(1ULL<<(id-128));
				bf->riverToFindM|=(1ULL<<(id-128));
			}
			break;

		case savanna:
		case savanna_plateau:
		case shattered_savanna:
		case shattered_savanna_plateau:
		case desert_hills:
		case desert_lakes:
			bf->tempsToFind|=(1ULL<<Warm);
			if(id==desert_hills||id==desert_lakes){
				bf->majorToFind|=(1ULL<<desert);
				bf->edgesToFind|=(1ULL<<desert);
			}else{
				bf->majorToFind|=(1ULL<<savanna);
				bf->edgesToFind|=(1ULL<<savanna);
			}
			if(id<128){
				bf->raresToFind|=(1ULL<<id);
				bf->riverToFind|=(1ULL<<id);
			}else{
				bf->raresToFindM|=(1ULL<<(id-128));
				bf->riverToFindM|=(1ULL<<(id-128));
			}
			break;

		case dark_forest:
		case dark_forest_hills:
		case birch_forest:
		case birch_forest_hills:
		case tall_birch_forest:
		case tall_birch_hills:
		case swamp:
		case swamp_hills:
			bf->tempsToFind|=(1ULL<<Lush);
			if(id==dark_forest||id==dark_forest_hills){
				bf->majorToFind|=(1ULL<<dark_forest);
				bf->edgesToFind|=(1ULL<<dark_forest);
			}else if(id==birch_forest||id==birch_forest_hills||
					 id==tall_birch_forest||id==tall_birch_hills){
				bf->majorToFind|=(1ULL<<birch_forest);
				bf->edgesToFind|=(1ULL<<birch_forest);
			}else if(id==swamp||id==swamp_hills){
				bf->majorToFind|=(1ULL<<swamp);
				bf->edgesToFind|=(1ULL<<swamp);
			}
			if(id<128){
				bf->raresToFind|=(1ULL<<id);
				bf->riverToFind|=(1ULL<<id);
			}else{
				bf->raresToFindM|=(1ULL<<(id-128));
				bf->riverToFindM|=(1ULL<<(id-128));
			}
			break;

		case snowy_taiga:
		case snowy_taiga_hills:
		case snowy_taiga_mountains:
		case snowy_tundra:
		case snowy_mountains:
		case ice_spikes:
		case frozen_river:
			bf->tempsToFind|=(1ULL<<Freezing);
			if(id==snowy_taiga||id==snowy_taiga_hills||
			   id==snowy_taiga_mountains)
				bf->edgesToFind|=(1ULL<<snowy_taiga);
			else
				bf->edgesToFind|=(1ULL<<snowy_tundra);
			if(id==frozen_river){
				bf->raresToFind|=(1ULL<<snowy_tundra);
				bf->riverToFind|=(1ULL<<id);
			}else if(id<128){
				bf->raresToFind|=(1ULL<<id);
				bf->riverToFind|=(1ULL<<id);
			}else{
				bf->raresToFindM|=(1ULL<<(id-128));
				bf->riverToFindM|=(1ULL<<(id-128));
			}
			break;

		case sunflower_plains:
			bf->raresToFindM|=(1ULL<<(id-128));
			bf->riverToFindM|=(1ULL<<(id-128));
			break;

		case snowy_beach:
			bf->tempsToFind|=(1ULL<<Freezing);
			
		case beach:
		case stone_shore:
			bf->riverToFind|=(1ULL<<id);
			break;

		case mountains:
			bf->majorToFind|=(1ULL<<mountains);
			
		case wooded_mountains:
			bf->raresToFind|=(1ULL<<id);
			bf->riverToFind|=(1ULL<<id);
			break;
		case gravelly_mountains:
			bf->majorToFind|=(1ULL<<mountains);
			
		case modified_gravelly_mountains:
			bf->raresToFindM|=(1ULL<<(id-128));
			bf->riverToFindM|=(1ULL<<(id-128));
			break;

		case taiga:
		case taiga_hills:
			bf->edgesToFind|=(1ULL<<taiga);
			bf->raresToFind|=(1ULL<<id);
			bf->riverToFind|=(1ULL<<id);
			break;
		case taiga_mountains:
			bf->edgesToFind|=(1ULL<<taiga);
			bf->raresToFindM|=(1ULL<<(id-128));
			bf->riverToFindM|=(1ULL<<(id-128));
			break;

		case plains:
		case forest:
		case wooded_hills:
			bf->raresToFind|=(1ULL<<id);
			bf->riverToFind|=(1ULL<<id);
			break;
		case flower_forest:
			bf->raresToFindM|=(1ULL<<(id-128));
			bf->riverToFindM|=(1ULL<<(id-128));
			break;

		case desert: 
			bf->riverToFind|=(1ULL<<id);
			break;

		default:
			if(isOceanic(id)){
				bf->tempsToFind|=(1ULL<<Oceanic);
				bf->oceanToFind|=(1ULL<<id);
				if(isShallowOcean(id)){
					if(id!=lukewarm_ocean&&id!=cold_ocean)
						bf->otempToFind|=(1ULL<<id);
				}else{
					if(id==deep_warm_ocean)
						bf->otempToFind|=(1ULL<<warm_ocean);
					else if(id==deep_ocean)
						bf->otempToFind|=(1ULL<<ocean);
					else if(id==deep_frozen_ocean)
						bf->otempToFind|=(1ULL<<frozen_ocean);
					if(!(flags&FORCE_OCEAN_VARIANTS)){
						bf->raresToFind|=(1ULL<<deep_ocean);
						bf->riverToFind|=(1ULL<<deep_ocean);
					}
				}
			}else{
				if(id<64)
					bf->riverToFind|=(1ULL<<id);
				else
					bf->riverToFindM|=(1ULL<<(id-128));
			}
			break;
		}
	}

	bf->biomeToFind=bf->riverToFind;
	bf->biomeToFind&=~((1ULL<<ocean)|(1ULL<<deep_ocean));
	bf->biomeToFind|=bf->oceanToFind;
	bf->biomeToFindM=bf->riverToFindM;

	bf->shoreToFind=bf->riverToFind;
	bf->shoreToFind&=~((1ULL<<river)|(1ULL<<frozen_river));
	bf->shoreToFindM=bf->riverToFindM;

	bf->specialCnt=0;
	bf->specialCnt+=!!(bf->tempsToFind&(1ULL<<(Warm+Special)));
	bf->specialCnt+=!!(bf->tempsToFind&(1ULL<<(Lush+Special)));
	bf->specialCnt+=!!(bf->tempsToFind&(1ULL<<(Cold+Special)));
}

typedef struct{
	Generator*g;
	int*ids;
	Range r;
	uint32_t flags;
	uint64_t b,m;
	uint64_t breq,mreq;
	uint64_t bexc,mexc;
	uint64_t bany,many;
	volatile char*stop;
} gdt_info_t;

typedef struct{
	int i,x,y,z;
} shuffle_tuple_t;

typedef struct{
	shuffle_tuple_t*buf;
	int cap;
	int sx,sy,sz;
} shuffle_tuple_cache_t;

static int gcd_int(int a,int b){
	while(b!=0){
		int t=a%b;
		a=b;
		b=t;
	}
	return a<0?-a:a;
}

static int get_cycle_step(uint32_t seed,int n){
	if(n<=1)
		return 1;
	int step=(int)(seed%(uint32_t)n);
	step|=1;
	while(step>=n)
		step-=n;
	if(step==0)
		step=1;
	while(gcd_int(step,n)!=1){
		step+=2;
		while(step>=n)
			step-=n;
		if(step==0)
			step=1;
	}
	return step;
}

static shuffle_tuple_t*get_shuffle_tuple_buffer(int sx,int sy,int sz){
	const int n=sx*sy*sz;
	static thread_local shuffle_tuple_cache_t cache={NULL,0,0,0,0};
	if(cache.cap<n){
		shuffle_tuple_t*next=
			(shuffle_tuple_t*)realloc(cache.buf,(size_t)n*sizeof(*next));
		if(next==NULL)
			return NULL;
		cache.buf=next;
		cache.cap=n;
		cache.sx=cache.sy=cache.sz=0;
	}
	if(cache.sx!=sx||cache.sy!=sy||cache.sz!=sz){
		int id=0;
		for(int k=0;k<sy;k++){
			for(int j=0;j<sz;j++){
				for(int i=0;i<sx;i++){
					cache.buf[id].i=id;
					cache.buf[id].x=i;
					cache.buf[id].y=k;
					cache.buf[id].z=j;
					id++;
				}
			}
		}
		cache.sx=sx;
		cache.sy=sy;
		cache.sz=sz;
	}
	return cache.buf;
}

static int f_graddesc_test(void*data,int x,int z,double p){
	(void)p;
	gdt_info_t*info=(gdt_info_t*)data;
	if(info->stop&&*info->stop)
		return 1;
	int idx=(z-info->r.z)*info->r.sx+(x-info->r.x);
	if(info->ids[idx]!=-1)
		return 0;
	int id=getBiomeAt(info->g,info->r.scale,x,info->r.y,z);
	info->ids[idx]=id;
	if(id<128)
		info->b|=(1ULL<<id);
	else
		info->m|=(1ULL<<(id-128));

	
	int match_exc=(info->bexc|info->mexc)==0;
	int match_any=(info->bany|info->many)==0;
	int match_req=(info->breq|info->mreq)==0;
	if(!match_exc&&((info->b&info->bexc)||(info->m&info->mexc)))
		return 1; 
	match_any|=((info->b&info->bany)||(info->m&info->many));
	match_req|=
		((info->b&info->breq)==info->breq&&(info->m&info->mreq)==info->mreq);
	if(match_exc&&match_any&&match_req)
		return 1; 
	return 0;
}

int checkForBiomes(Generator*g,int*cache,Range r,int dim,uint64_t seed,
				   const BiomeFilter*filter,volatile char*stop){
	if(stop&&*stop)
		return 0;
	int i,j,k,ret;
	if(r.sy==0)
		r.sy=1;

	if(g->mc<=MC_B1_7){ 
		int*ids;
		if(cache)
			ids=cache;
		else
			ids=allocCache(g,r);

		if(g->dim!=dim||g->seed!=seed)
			applySeed(g,dim,seed);

		genBiomes(g,ids,r);
		uint64_t b=0;
		for(i=0;i<r.sx*r.sz;i++)
			b|=(1ULL<<ids[i]);

		if(ids!=cache)
			free(ids);

		int match_exc=(filter->biomeToExcl)==0;
		int match_any=(filter->biomeToPick)==0;
		int match_req=(filter->biomeToFind)==0;
		match_exc|=(b&filter->biomeToExcl)==0;
		match_any|=(b&filter->biomeToPick)!=0;
		match_req|=(b&filter->biomeToFind)==filter->biomeToFind;
		return match_exc&&match_any&&match_req;
	}
	if(g->mc<=MC_1_17&&dim==DIM_OVERWORLD){
		Layer*entry=(Layer*)getLayerForScale(g,r.scale);
		ret=checkForBiomesAtLayer(&g->ls,entry,cache,seed,r.x,r.z,r.sx,r.sz,
								  filter);
		if(ret==0&&r.sy>1&&cache){
			for(i=0;i<r.sy;
				i++){ 
				for(j=0;j<r.sx*r.sz;j++)
					cache[i*r.sx*r.sz+j]=cache[j];
			}
		}
		return ret;
	}

	int*ids,id;
	if(cache)
		ids=cache;
	else
		ids=allocCache(g,r);

	if(g->dim!=dim||g->seed!=seed){
		applySeed(g,dim,seed);
	}

	gdt_info_t info[1];
	info->g=g;
	info->ids=ids;
	info->r=r;
	info->flags=filter->flags;
	info->b=info->m=0;
	info->breq=filter->biomeToFind;
	info->mreq=filter->biomeToFindM;
	info->bexc=filter->biomeToExcl;
	info->mexc=filter->biomeToExclM;
	info->bany=filter->biomeToPick;
	info->many=filter->biomeToPickM;
	info->stop=stop;

	ret=0;
	memset(ids,-1,r.sx*r.sz*sizeof(int));

	int n=r.sx*r.sy*r.sz;
	int trials=n;
	shuffle_tuple_t*buf=get_shuffle_tuple_buffer(r.sx,r.sy,r.sz);
	uint32_t orderSeed;
	int cursor;
	int step;
	if(buf==NULL)
		goto L_end;

	if(r.scale==4&&r.sx*r.sz>64&&dim==DIM_OVERWORLD){
		
		
		
		double tmin,tmax;
		int err=0;
		do{
			err=getParaRange(&g->bn.climate[NP_TEMPERATURE],&tmin,&tmax,r.x,r.z,
							 r.sx,r.sz,info,f_graddesc_test);
			if(err)
				break;
			err=getParaRange(&g->bn.climate[NP_HUMIDITY],&tmin,&tmax,r.x,r.z,
							 r.sx,r.sz,info,f_graddesc_test);
			if(err)
				break;
			err=getParaRange(&g->bn.climate[NP_EROSION],&tmin,&tmax,r.x,r.z,
							 r.sx,r.sz,info,f_graddesc_test);
			if(err)
				break;
			
			
			
			
			
			
			
		}while(0);
		if(err||(stop&&*stop)||(filter->flags&BF_APPROX))
			goto L_end;
	}

	if(filter->flags&BF_APPROX){
		int t=400+(int)sqrt(n);
		if(trials>t)
			trials=t;
	}

	orderSeed=(uint32_t)seed^(uint32_t)(seed>>32);
	orderSeed^=(uint32_t)r.x*0x9e3779b9u;
	orderSeed^=(uint32_t)r.y*0x85ebca6bu;
	orderSeed^=(uint32_t)r.z*0xc2b2ae35u;
	cursor=(int)(orderSeed%(uint32_t)n);
	step=get_cycle_step(orderSeed*1664525u+1013904223u,n);

	for(i=0;i<trials;i++){
		const shuffle_tuple_t t=buf[cursor];
		cursor+=step;
		if(cursor>=n)
			cursor-=n;

		if(stop&&*stop)
			break;
		if(t.y==0&&info->ids[t.i]!=-1)
			continue;
		id=getBiomeAt(g,r.scale,r.x+t.x,r.y+t.y,r.z+t.z);
		info->ids[t.i]=id;
		if(id<128)
			info->b|=(1ULL<<id);
		else
			info->m|=(1ULL<<(id-128));

		
		int match_exc=(info->bexc|info->mexc)==0;
		int match_any=(info->bany|info->many)==0;
		int match_req=(info->breq|info->mreq)==0;
		if(!match_exc&&((info->b&info->bexc)||(info->m&info->mexc)))
			break; 
		match_any|=((info->b&info->bany)||(info->m&info->many));
		match_req|=((info->b&info->breq)==info->breq&&
					(info->m&info->mreq)==info->mreq);
		if(match_exc&&match_any&&match_req)
			break; 
	}

L_end:
	if(stop&&*stop){
		ret=0;
	}else{ 
		int match_exc=(info->bexc|info->mexc)==0;
		int match_any=(info->bany|info->many)==0;
		int match_req=(info->breq|info->mreq)==0;
		match_exc|=((info->b&info->bexc)||(info->m&info->mexc))==0;
		match_any|=((info->b&info->bany)||(info->m&info->many));
		match_req|=((info->b&info->breq)==info->breq&&
					(info->m&info->mreq)==info->mreq);
		ret=(match_exc&&match_any&&match_req);
	}

	if(ids!=cache)
		free(ids);
	return ret;
}

STRUCT(filter_data_t){
	const BiomeFilter*bf;
	int (*map)(const Layer*,int*,int,int,int,int);
};

enum{ M_STOP=1,M_DONE=2 };

static int mapFilterSpecial(const Layer*l,int*out,int x,int z,int w,int h){
	const filter_data_t*f=(const filter_data_t*)l->data;
	int i,j;
	uint64_t temps;

	
	int specialcnt=f->bf->specialCnt;
	if(specialcnt>0){
		uint64_t ss=l->startSeed;
		uint64_t cs;

		for(j=0;j<h;j++){
			for(i=0;i<w;i++){
				cs=getChunkSeed(ss,x+i,z+j);
				if(mcFirstIsZero(cs,13))
					specialcnt--;
			}
		}
		if(specialcnt>0)
			return M_STOP;
	}

	int err=f->map(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	temps=0;

	for(j=0;j<h;j++){
		for(i=0;i<w;i++){
			int id=out[i+w*j];
			int isspecial=id&0xf00;
			id&=~0xf00;
			if(isspecial&&id!=Freezing)
				temps|=(1ULL<<(id+Special));
			else
				temps|=(1ULL<<id);
		}
	}
	if((temps&f->bf->tempsToFind)^f->bf->tempsToFind)
		return M_STOP;
	return 0;
}

static int mapFilterMushroom(const Layer*l,int*out,int x,int z,int w,int h){
	const filter_data_t*f=(const filter_data_t*)l->data;
	int i,j;
	int err;

	if(w*h<100&&(f->bf->majorToFind&(1ULL<<mushroom_fields))){
		uint64_t ss=l->startSeed;
		uint64_t cs;

		for(j=0;j<h;j++){
			for(i=0;i<w;i++){
				cs=getChunkSeed(ss,i+x,j+z);
				if(mcFirstIsZero(cs,100))
					goto L_generate;
			}
		}
		return M_STOP;
	}

L_generate:
	err=f->map(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	if(f->bf->majorToFind&(1ULL<<mushroom_fields)){
		for(i=0;i<w*h;i++)
			if(out[i]==mushroom_fields)
				return 0;
		return M_STOP;
	}
	return 0;
}

static int mapFilterBiome(const Layer*l,int*out,int x,int z,int w,int h){
	const filter_data_t*f=(const filter_data_t*)l->data;
	int i,j;
	uint64_t b;

	int err=f->map(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	b=0;
	for(j=0;j<h;j++){
		for(i=0;i<w;i++){
			int id=out[i+w*j];
			b|=(1ULL<<id);
		}
	}
	if((b&f->bf->majorToFind)^f->bf->majorToFind)
		return M_STOP;
	return 0;
}

static int mapFilterOceanTemp(const Layer*l,int*out,int x,int z,int w,int h){
	const filter_data_t*f=(const filter_data_t*)l->data;
	int i,j;
	uint64_t b;

	int err=f->map(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	b=0;
	for(j=0;j<h;j++){
		for(i=0;i<w;i++){
			int id=out[i+w*j];
			b|=(1ULL<<id);
		}
	}
	if((b&f->bf->otempToFind)^f->bf->otempToFind)
		return M_STOP;
	return 0;
}

static int mapFilterBiomeEdge(const Layer*l,int*out,int x,int z,int w,int h){
	const filter_data_t*f=(const filter_data_t*)l->data;
	uint64_t b;
	int i;
	int err;

	err=f->map(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	b=0;
	for(i=0;i<w*h;i++)
		b|=(1ULL<<(out[i]&0x3f));
	if((b&f->bf->edgesToFind)^f->bf->edgesToFind)
		return M_STOP;
	return 0;
}

static int mapFilterRareBiome(const Layer*l,int*out,int x,int z,int w,int h){
	const filter_data_t*f=(const filter_data_t*)l->data;
	uint64_t b,bm;
	int i;
	int err;

	err=f->map(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	b=0;
	bm=0;
	for(i=0;i<w*h;i++){
		int id=out[i];
		if(id<128)
			b|=(1ULL<<id);
		else
			bm|=(1ULL<<(id-128));
	}
	if((b&f->bf->raresToFind)^f->bf->raresToFind)
		return M_STOP;
	if((bm&f->bf->raresToFindM)^f->bf->raresToFindM)
		return M_STOP;
	return 0;
}

static int mapFilterShore(const Layer*l,int*out,int x,int z,int w,int h){
	const filter_data_t*f=(const filter_data_t*)l->data;
	uint64_t b,bm;
	int i;

	int err=f->map(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	b=0;
	bm=0;
	for(i=0;i<w*h;i++){
		int id=out[i];
		if(id<128)
			b|=(1ULL<<id);
		else
			bm|=(1ULL<<(id-128));
	}
	if((b&f->bf->shoreToFind)^f->bf->shoreToFind)
		return M_STOP;
	if((bm&f->bf->shoreToFindM)^f->bf->shoreToFindM)
		return M_STOP;
	return 0;
}

static int mapFilterRiverMix(const Layer*l,int*out,int x,int z,int w,int h){
	const filter_data_t*f=(const filter_data_t*)l->data;
	uint64_t b,bm;
	int i;

	int err=f->map(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	b=0;
	bm=0;
	for(i=0;i<w*h;i++){
		int id=out[i];
		if(id<128)
			b|=(1ULL<<id);
		else
			bm|=(1ULL<<(id-128));
	}
	if((b&f->bf->riverToFind)^f->bf->riverToFind)
		return M_STOP;
	if((bm&f->bf->riverToFindM)^f->bf->riverToFindM)
		return M_STOP;
	return 0;
}

static int mapFilterOceanMix(const Layer*l,int*out,int x,int z,int w,int h){
	const filter_data_t*f=(const filter_data_t*)l->data;
	uint64_t b;
	int i;
	int err;

	if(f->bf->riverToFind){
		err=l->p->getMap(l->p,out,x,z,w,h); 
		if(err)
			return err;
	}

	err=f->map(l,out,x,z,w,h);
	if unlikely(err!=0)
		return err;

	b=0;
	for(i=0;i<w*h;i++){
		int id=out[i];
		if(id<128)
			b|=(1ULL<<id);
	}

	if((b&f->bf->oceanToFind)^f->bf->oceanToFind)
		return M_STOP;
	return 0;
}

static void swapMap(filter_data_t*fd,const BiomeFilter*bf,Layer*l,
					int (*map)(const Layer*,int*,int,int,int,int)){
	fd->bf=bf;
	fd->map=l->getMap;
	l->data=(void*)fd;
	l->getMap=map;
}

static void restoreMap(filter_data_t*fd,Layer*l){
	l->getMap=fd->map;
	l->data=NULL;
}

static int testExclusion(Layer*layer,int*cache,int x,int z,
						 const BiomeFilter*bf){
	int err=layer->getMap(layer,cache,x,z,1,1);
	if(err)
		return 0; 
	int id=cache[0];
	if(id<128)
		return (bf->biomeToExcl&(1ULL<<id))!=0;
	return (bf->biomeToExclM&(1ULL<<(id-128)))!=0;
}

int checkForBiomesAtLayer(LayerStack*g,Layer*entry,int*cache,uint64_t seed,
						  int x,int z,unsigned int w,unsigned int h,
						  const BiomeFilter*filter){
	Layer*l;
	int*ids;
	int ret,err;
	int memsiz,mem1x1;

	if(filter->flags&BF_APPROX) 
	{
		l=entry;

		int i,j;
		int bx=x*l->scale;
		int bz=z*l->scale;
		int bw=w*l->scale;
		int bh=h*l->scale;
		int x0,z0,x1,z1;
		uint64_t ss,cs;
		uint64_t potential,required;

		int specialcnt=filter->specialCnt;
		if(specialcnt>0){
			l=&g->layers[L_SPECIAL_1024];
			x0=(bx)/l->scale;
			if(x<0)
				x0--;
			z0=(bz)/l->scale;
			if(z<0)
				z0--;
			x1=(bx+bw)/l->scale;
			if(x+(int)w>=0)
				x1++;
			z1=(bz+bh)/l->scale;
			if(z+(int)h>=0)
				z1++;
			ss=getStartSeed(seed,l->layerSalt);

			for(j=z0;j<=z1;j++){
				for(i=x0;i<=x1;i++){
					cs=getChunkSeed(ss,i,j);
					if(mcFirstIsZero(cs,13))
						specialcnt--;
				}
			}
			if(specialcnt>0)
				return 0;
		}

		l=&g->layers[L_BIOME_256];
		x0=bx/l->scale;
		if(x<0)
			x0--;
		z0=bz/l->scale;
		if(z<0)
			z0--;
		x1=(bx+bw)/l->scale;
		if(x+(int)w>=0)
			x1++;
		z1=(bz+bh)/l->scale;
		if(z+(int)h>=0)
			z1++;

		if(filter->majorToFind&(1ULL<<mushroom_fields)){
			ss=getStartSeed(seed,g->layers[L_MUSHROOM_256].layerSalt);

			for(j=z0;j<=z1;j++){
				for(i=x0;i<=x1;i++){
					cs=getChunkSeed(ss,i,j);
					if(mcFirstIsZero(cs,100))
						goto L_has_proto_mushroom;
				}
			}
			return 0;
		}
	L_has_proto_mushroom:

		potential=0;
		required=filter->majorToFind&
				 ((1ULL<<badlands_plateau)|(1ULL<<wooded_badlands_plateau)|
				  (1ULL<<desert)|(1ULL<<savanna)|(1ULL<<plains)|(1ULL<<forest)|
				  (1ULL<<dark_forest)|(1ULL<<mountains)|(1ULL<<birch_forest)|
				  (1ULL<<swamp));

		ss=getStartSeed(seed,l->layerSalt);

		for(j=z0;j<=z1;j++){
			for(i=x0;i<=x1;i++){
				cs=getChunkSeed(ss,i,j);
				int cs6=mcFirstInt(cs,6);
				int cs3=mcFirstInt(cs,3);
				int cs4=mcFirstInt(cs,4);

				if(cs3)
					potential|=(1ULL<<badlands_plateau);
				else
					potential|=(1ULL<<wooded_badlands_plateau);

				switch(cs6){
				case 0:
					potential|=(1ULL<<desert)|(1ULL<<forest);
					break;
				case 1:
					potential|=(1ULL<<desert)|(1ULL<<dark_forest);
					break;
				case 2:
					potential|=(1ULL<<desert)|(1ULL<<mountains);
					break;
				case 3:
					potential|=(1ULL<<savanna)|(1ULL<<plains);
					break;
				case 4:
					potential|=(1ULL<<savanna)|(1ULL<<birch_forest);
					break;
				case 5:
					potential|=(1ULL<<plains)|(1ULL<<swamp);
					break;
				}

				if(cs4==3)
					potential|=(1ULL<<snowy_taiga);
				else
					potential|=(1ULL<<snowy_tundra);
			}
		}

		if((potential&required)^required)
			return 0;
	}

	l=g->layers;
	if(cache){
		memsiz=0;
		ids=cache;
	}else{
		memsiz=getMinLayerCacheSize(entry,w,h);
		ids=(int*)calloc(memsiz,sizeof(int));
	}

	if((filter->biomeToExcl|filter->biomeToExclM)&&w*h>1){
		err=0;
		if(memsiz==0)
			memsiz=getMinLayerCacheSize(entry,w,h);
		mem1x1=getMinLayerCacheSize(entry,1,1);
		if(mem1x1*2<memsiz){
			setLayerSeed(entry,seed);
			err=testExclusion(entry,ids,x+w/2,z+h/2,filter);
		}
		if(mem1x1*5<memsiz){
			if(!err)
				err=testExclusion(entry,ids,x,z,filter);
			if(!err)
				err=testExclusion(entry,ids,x+w-1,z+h-1,filter);
			if(!err)
				err=testExclusion(entry,ids,x,z+h-1,filter);
			if(!err)
				err=testExclusion(entry,ids,x+w-1,z,filter);
		}
		if(err){
			if(cache==NULL)
				free(ids);
			return 0;
		}
	}

	filter_data_t fd[9];
	swapMap(fd+0,filter,l+L_OCEAN_MIX_4,mapFilterOceanMix);
	swapMap(fd+1,filter,l+L_RIVER_MIX_4,mapFilterRiverMix);
	swapMap(fd+2,filter,l+L_SHORE_16,mapFilterShore);
	swapMap(fd+3,filter,l+L_SUNFLOWER_64,mapFilterRareBiome);
	swapMap(fd+4,filter,l+L_BIOME_EDGE_64,mapFilterBiomeEdge);
	swapMap(fd+5,filter,l+L_OCEAN_TEMP_256,mapFilterOceanTemp);
	swapMap(fd+6,filter,l+L_BIOME_256,mapFilterBiome);
	swapMap(fd+7,filter,l+L_MUSHROOM_256,mapFilterMushroom);
	swapMap(fd+8,filter,l+L_SPECIAL_1024,mapFilterSpecial);

	ret=0;
	setLayerSeed(entry,seed);
	err=entry->getMap(entry,ids,x,z,w,h);
	if(err==0){
		uint64_t b=0,m=0;
		unsigned int i;
		for(i=0;i<w*h;i++){
			int id=ids[i];
			if(id<128)
				b|=(1ULL<<id);
			else
				m|=(1ULL<<(id-128));
		}

		int match_exc=(filter->biomeToExcl|filter->biomeToExclM)==0;
		int match_any=(filter->biomeToPick|filter->biomeToPickM)==0;
		int match_req=(filter->biomeToFind|filter->biomeToFindM)==0;
		match_exc|=((b&filter->biomeToExcl)||(m&filter->biomeToExclM))==0;
		match_any|=((b&filter->biomeToPick)||(m&filter->biomeToPickM));
		match_req|=((b&filter->biomeToFind)==filter->biomeToFind&&
					(m&filter->biomeToFindM)==filter->biomeToFindM);
		if(match_exc&&match_any&&match_req)
			ret=1;
	}else if(err==M_STOP){ 
		ret=0;
	}else if(err==M_DONE){ 
		ret=2;
	}

	restoreMap(fd+8,l+L_SPECIAL_1024);
	restoreMap(fd+7,l+L_MUSHROOM_256);
	restoreMap(fd+6,l+L_BIOME_256);
	restoreMap(fd+5,l+L_OCEAN_TEMP_256);
	restoreMap(fd+4,l+L_BIOME_EDGE_64);
	restoreMap(fd+3,l+L_SUNFLOWER_64);
	restoreMap(fd+2,l+L_SHORE_16);
	restoreMap(fd+1,l+L_RIVER_MIX_4);
	restoreMap(fd+0,l+L_OCEAN_MIX_4);

	if(cache==NULL)
		free(ids);

	return ret;
}

int checkForTemps(LayerStack*g,uint64_t seed,int x,int z,int w,int h,
				  const int tc[9]){
	uint64_t ls=getLayerSalt(3); 
	uint64_t ss=getStartSeed(seed,ls);

	int i,j;
	int scnt=0;

	if(tc[Special+Warm]>0)
		scnt+=tc[Special+Warm];
	if(tc[Special+Lush]>0)
		scnt+=tc[Special+Lush];
	if(tc[Special+Cold]>0)
		scnt+=tc[Special+Cold];

	if(scnt>0){
		for(j=0;j<h;j++){
			for(i=0;i<w;i++){
				if(mcFirstIsZero(getChunkSeed(ss,x+i,z+j),13))
					scnt--;
			}
		}
		if(scnt>0)
			return 0;
	}

	Layer*l=&g->layers[L_SPECIAL_1024];
	int ccnt[9]={0};
	int*area=(int*)calloc(getMinLayerCacheSize(l,w,h),sizeof(int));
	int ret=1;

	setLayerSeed(l,seed);
	genArea(l,area,x,z,w,h);

	for(i=0;i<w*h;i++){
		int id=area[i];
		int t=id&0xff;
		if(id!=t&&t!=Freezing)
			t+=Special;
		ccnt[t]++;
	}
	for(i=0;i<9;i++){
		if(ccnt[i]<tc[i]||(ccnt[i]&&tc[i]<0)){
			ret=0;
			break;
		}
	}

	free(area);
	return ret;
}

struct locate_info_t{
	Generator*g;
	int*ids;
	Range r;
	int match,tol;
	volatile char*stop;
};

static int floodFillGen(struct locate_info_t*info,int i,int j,Pos*p){
	typedef struct{
		int i,j,d;
	} entry_t;
	entry_t*queue=(entry_t*)malloc(info->r.sx*info->r.sz*sizeof(*queue));
	int qn=1;
	queue->i=i;
	queue->j=j;
	queue->d=0;
	int64_t sumx=0;
	int64_t sumz=0;
	int n=0;
	while(--qn>=0){
		if(info->stop&&*info->stop){
			free(queue);
			return 0;
		}
		int d=queue[qn].d;
		i=queue[qn].i;
		j=queue[qn].j;
		int k=j*info->r.sx+i;
		int id=info->ids[k];
		if(id==INT_MAX)
			continue;
		info->ids[k]=INT_MAX;
		int x=info->r.x+i;
		int z=info->r.z+j;
		if(info->g->mc>=MC_1_18)
			id=getBiomeAt(info->g,info->r.scale,x,info->r.y,z);
		if(id==info->match){
			sumx+=x;
			sumz+=z;
			n++;
			d=0;
		}else{
			if(++d>=info->tol)
				continue;
		}
		entry_t next[]={{i,j-1,d},{i,j+1,d},{i-1,j,d},{i+1,j,d}};
		for(k=0;k<4;k++){
			i=next[k].i;
			j=next[k].j;
			if(i<0||i>=info->r.sx||j<0||j>=info->r.sz)
				continue;
			if(info->ids[j*info->r.sx+i]==INT_MAX)
				continue;
			queue[qn++]=next[k];
		}
	}
	free(queue);
	if(n){
		p->x=(int)round((sumx/(double)n+0.5)*info->r.scale);
		p->z=(int)round((sumz/(double)n+0.5)*info->r.scale);
	}
	return n;
}

int getBiomeCenters(Pos*pos,int*siz,int nmax,Generator*g,Range r,int match,
					int minsiz,int tol,volatile char*stop){
	if(minsiz<=0)
		minsiz=1;
	int i,j,k,n=0;
	int*ids=(int*)malloc(r.sx*r.sz*sizeof(int));
	memset(ids,-1,r.sx*r.sz*sizeof(int));
	if(tol<=0)
		tol=1;
	int step=tol;
	struct locate_info_t info;
	info.g=g;
	info.ids=ids;
	info.r=r;
	info.stop=stop;
	info.match=match;
	info.tol=tol;

	if(g->mc>=MC_1_18){
		const int*lim=getBiomeParaLimits(g->mc,match);

		int para[]={
			NP_TEMPERATURE,	   NP_HUMIDITY, NP_EROSION,
			NP_CONTINENTALNESS,NP_WEIRDNESS,
		};
		int npara=sizeof(para)/sizeof(para[0]);
		if(tol==1)
			step=1+floor(sqrt(minsiz)*0.5);

		for(j=0;j<r.sz;j+=step){
			for(i=0;i<r.sx;i+=step){
				if(stop&&*stop)
					break;
				for(k=0;k<npara;k++){
					const int*plim=lim+2*para[k];
					if(plim[0]==INT_MIN&&plim[1]==INT_MAX)
						continue;
					DoublePerlinNoise*dpn=&g->bn.climate[para[k]];
					double px=(r.x+i)*r.scale/4.0;
					double pz=(r.z+j)*r.scale/4.0;
					int p=10000*sampleDoublePerlin(dpn,px,0,pz);
					if(p<plim[0]||p>plim[1]){
						ids[j*r.sx+i]=-2;
						break;
					}
				}
			}
		}
		match=-1; 
	}else		  
	{
		int ts=32/r.scale;
		if(r.sx+r.sz<32)
			ts=8;

		int tx=(int)floor(r.x/(double)ts);
		int tz=(int)floor(r.z/(double)ts);
		int tw=(int)ceil((r.x+r.sx)/(double)ts)-tx;
		int th=(int)ceil((r.z+r.sz)/(double)ts)-tz;
		int ti,tj;

		BiomeFilter bf;
		setupBiomeFilter(&bf,g->mc,0,&match,1,0,0,0,0);
		

		Range tr={r.scale,0,0,ts,ts,0,1};
		int*cache=allocCache(g,r);

		for(tj=0;tj<th;tj++){
			for(ti=0;ti<tw;ti++){
				if(stop&&*stop)
					break;
				tr.x=(tx+ti)*ts;
				tr.z=(tz+tj)*ts;
				if(checkForBiomes(g,cache,tr,DIM_OVERWORLD,g->seed,&bf,stop)!=
				   1){
					continue;
				}
				for(j=0;j<ts;j++){
					int jj=tr.z+j-r.z;
					if(jj<0||jj>=r.sz)
						continue;
					for(i=0;i<ts;i++){
						int ii=tr.x+i-r.x;
						if(ii<0||ii>=r.sx)
							continue;
						ids[jj*r.sx+ii]=cache[j*tr.sx+i];
					}
				}
			}
		}
		free(cache);
	}

	applySeed(g,DIM_OVERWORLD,g->seed);
	for(j=0;j<r.sz;j+=step){
		for(i=0;i<r.sx;i+=step){
			if(stop&&*stop)
				break;
			if(ids[j*r.sx+i]!=match)
				continue;
			Pos center;
			int area=floodFillGen(&info,i,j,&center);
			if(area>=minsiz){
				pos[n]=center;
				if(siz)
					siz[n]=area;
				if(++n>=nmax)
					goto L_end;
			}
		}
	}

L_end:
	free(ids);

	return n;
}

int canBiomeGenerate(int layerId,int mc,uint32_t flags,int id){
	int dofilter=0;

	if(mc>=MC_1_13){
		if(layerId==L_OCEAN_TEMP_256)
			return isShallowOcean(id);
		if((flags&FORCE_OCEAN_VARIANTS)&&isOceanic(id))
			return id!=deep_warm_ocean;
	}

	if(dofilter||layerId==L_BIOME_256){
		dofilter=1;
		if(id>=64)
			return 0;
	}
	if(dofilter||(layerId==L_BAMBOO_256&&mc>=MC_1_14)){
		dofilter=1;
		switch(id){
		case jungle_edge:
		case wooded_mountains:
		case badlands:
			return 0;
		}
	}
	if(dofilter||(layerId==L_BIOME_EDGE_64&&mc>=MC_1_7)){
		dofilter=1;
		if(id>=64&&id!=bamboo_jungle)
			return 0;
		switch(id){
		case snowy_mountains:
		case desert_hills:
		case wooded_hills:
		case taiga_hills:
		case jungle_hills:
		case birch_forest_hills:
		case snowy_taiga_hills:
		case giant_tree_taiga_hills:
		case savanna_plateau:
			return 0;
		}
	}
	if(dofilter||(layerId==L_ZOOM_64&&mc<=MC_1_0)){
		dofilter=1;
		if(id==mushroom_field_shore)
			return 0;
	}
	if(dofilter||layerId==L_HILLS_64){
		dofilter=1;
		if(id==frozen_ocean)
			return 0;
		
	}
	if(dofilter||(layerId==L_ZOOM_16&&mc<=MC_1_6)){
		dofilter=1;
		if(id==mountain_edge)
			return 0;
	}
	if(dofilter||(layerId==L_SUNFLOWER_64&&mc>=MC_1_7)){
		dofilter=1;
		switch(id){
		case beach:
		case stone_shore:
		case snowy_beach:
			return 0;
		case mushroom_field_shore:
			if(mc!=MC_1_0)
				return 0;
			break;
		}
	}
	if(dofilter||layerId==L_SHORE_16){
		dofilter=1;
		if(id==river)
			return 0;
	}
	if(dofilter||(layerId==L_SWAMP_RIVER_16&&mc<=MC_1_6)){
		dofilter=1;
		if(id==frozen_river)
			return 0;
	}
	if(dofilter||layerId==L_RIVER_MIX_4){
		dofilter=1;
		if(isDeepOcean(id)&&id!=deep_ocean)
			return 0;
		if(isShallowOcean(id)&&id!=ocean){
			if(mc>=MC_1_7||id!=frozen_ocean)
				return 0;
		}
	}
	if(dofilter||(layerId==L_OCEAN_MIX_4&&mc>=MC_1_13)){
		dofilter=1;
	}

	if(!dofilter&&layerId!=L_VORONOI_1){
		printf("canBiomeGenerate(): unsupported layer (%d) or version (%d)\n",
			   layerId,mc);
		return 0;
	}
	return isOverworld(mc,id);
}

void getAvailableBiomes(uint64_t*mL,uint64_t*mM,int layerId,int mc,
						uint32_t flags){
	*mL=*mM=0;
	int i;
	if(mc<=MC_B1_7||mc>=MC_1_18){
		for(i=0;i<64;i++){
			if(isOverworld(mc,i))
				*mL|=(1ULL<<i);
			if(isOverworld(mc,i+128))
				*mM|=(1ULL<<i);
		}
	}else if(mc>=MC_1_13&&layerId==L_OCEAN_TEMP_256){
		*mL=(1ULL<<ocean)|(1ULL<<frozen_ocean)|(1ULL<<warm_ocean)|
			(1ULL<<lukewarm_ocean)|(1ULL<<cold_ocean);
	}else{
		for(i=0;i<64;i++){
			if(canBiomeGenerate(layerId,mc,i,flags))
				*mL|=(1ULL<<i);
			if(canBiomeGenerate(layerId,mc,i+128,flags))
				*mM|=(1ULL<<i);
		}
	}
}

struct _gp_args{
	uint64_t*mL,*mM;
	int mc;
	uint32_t flags;
};

static void _genPotential(struct _gp_args*a,int layer,int id){
	int mc=a->mc;
	
	if(layer>=L_BIOME_256&&!canBiomeGenerate(layer,mc,a->flags,id))
		return;

	switch(layer){
	case L_SPECIAL_1024: 
		if(mc<=MC_1_6)
			goto L_bad_layer;
		if(id==Oceanic)
			_genPotential(a,L_MUSHROOM_256,mushroom_fields);
		if((id&~0xf00)>=Oceanic&&(id&~0xf00)<=Freezing)
			_genPotential(a,L_MUSHROOM_256,id);
		break;

	case L_MUSHROOM_256: 
		if(mc>=MC_1_7){
			if(id==Oceanic)
				_genPotential(a,L_DEEP_OCEAN_256,deep_ocean);
			if(id==mushroom_fields)
				_genPotential(a,L_DEEP_OCEAN_256,id);
			if((id&~0xf00)>=Oceanic&&(id&~0xf00)<=Freezing)
				_genPotential(a,L_DEEP_OCEAN_256,id);
		}else{ 
			if(id==ocean||id==mushroom_fields){
				_genPotential(a,L_BIOME_256,id);
			}else{
				_genPotential(a,L_BIOME_256,desert);
				_genPotential(a,L_BIOME_256,forest);
				_genPotential(a,L_BIOME_256,mountains);
				_genPotential(a,L_BIOME_256,swamp);
				_genPotential(a,L_BIOME_256,plains);
				_genPotential(a,L_BIOME_256,taiga);
				if(mc>=MC_1_2)
					_genPotential(a,L_BIOME_256,jungle);
				if(id!=plains)
					_genPotential(a,L_BIOME_256,snowy_tundra);
			}
		}
		break;

	case L_DEEP_OCEAN_256: 
		if(mc<=MC_1_6)
			goto L_bad_layer;
		switch(id&~0xf00){
		case Warm:
			if(id&0xf00){
				_genPotential(a,L_BIOME_256,badlands_plateau);
				_genPotential(a,L_BIOME_256,wooded_badlands_plateau);
			}else{
				_genPotential(a,L_BIOME_256,desert);
				_genPotential(a,L_BIOME_256,savanna);
				_genPotential(a,L_BIOME_256,plains);
			}
			break;
		case Lush:
			if(id&0xf00){
				_genPotential(a,L_BIOME_256,jungle);
			}else{
				_genPotential(a,L_BIOME_256,forest);
				_genPotential(a,L_BIOME_256,dark_forest);
				_genPotential(a,L_BIOME_256,mountains);
				_genPotential(a,L_BIOME_256,plains);
				_genPotential(a,L_BIOME_256,birch_forest);
				_genPotential(a,L_BIOME_256,swamp);
			}
			break;
		case Cold:
			if(id&0xf00){
				_genPotential(a,L_BIOME_256,giant_tree_taiga);
			}else{
				_genPotential(a,L_BIOME_256,forest);
				_genPotential(a,L_BIOME_256,mountains);
				_genPotential(a,L_BIOME_256,taiga);
				_genPotential(a,L_BIOME_256,plains);
			}
			break;
		case Freezing:
			_genPotential(a,L_BIOME_256,snowy_tundra);
			_genPotential(a,L_BIOME_256,snowy_taiga);
			break;
		default:
			id&=~0xf00;
			_genPotential(a,L_BIOME_256,id);
		}
		break;

	case L_BIOME_256: 
	case L_BAMBOO_256:
	case L_ZOOM_64:
		if(mc<=MC_1_13&&layer==L_BAMBOO_256)
			goto L_bad_layer;
		if(mc>=MC_1_7){
			if(mc>=MC_1_14&&id==jungle)
				_genPotential(a,L_BIOME_EDGE_64,bamboo_jungle);
			if(id==wooded_badlands_plateau||id==badlands_plateau)
				_genPotential(a,L_BIOME_EDGE_64,badlands);
			else if(id==giant_tree_taiga)
				_genPotential(a,L_BIOME_EDGE_64,taiga);
			else if(id==desert)
				_genPotential(a,L_BIOME_EDGE_64,wooded_mountains);
			else if(id==swamp){
				_genPotential(a,L_BIOME_EDGE_64,jungle_edge);
				_genPotential(a,L_BIOME_EDGE_64,plains);
			}
			_genPotential(a,L_BIOME_EDGE_64,id);
			break;
		}
		
		

	case L_BIOME_EDGE_64: 
		if(mc<=MC_1_6&&layer==L_BIOME_EDGE_64)
			goto L_bad_layer;
		if(!isShallowOcean(id)&&getMutated(mc,id)>0)
			_genPotential(a,L_HILLS_64,getMutated(mc,id));
		switch(id){
		case desert:
			_genPotential(a,L_HILLS_64,desert_hills);
			break;
		case forest:
			_genPotential(a,L_HILLS_64,wooded_hills);
			break;
		case birch_forest:
			_genPotential(a,L_HILLS_64,birch_forest_hills);
			_genPotential(a,L_HILLS_64,getMutated(mc,birch_forest_hills));
			break;
		case dark_forest:
			_genPotential(a,L_HILLS_64,plains);
			_genPotential(a,L_HILLS_64,getMutated(mc,plains));
			break;
		case taiga:
			_genPotential(a,L_HILLS_64,taiga_hills);
			break;
		case giant_tree_taiga:
			_genPotential(a,L_HILLS_64,giant_tree_taiga_hills);
			_genPotential(a,L_HILLS_64,getMutated(mc,giant_tree_taiga_hills));
			break;
		case snowy_taiga:
			_genPotential(a,L_HILLS_64,snowy_taiga_hills);
			break;
		case plains:
			if(mc>=MC_1_7)
				_genPotential(a,L_HILLS_64,wooded_hills);
			_genPotential(a,L_HILLS_64,forest);
			_genPotential(a,L_HILLS_64,getMutated(mc,forest));
			break;
		case snowy_tundra:
			_genPotential(a,L_HILLS_64,snowy_mountains);
			break;
		case jungle:
			_genPotential(a,L_HILLS_64,jungle_hills);
			break;
		case bamboo_jungle:
			_genPotential(a,L_HILLS_64,bamboo_jungle_hills);
			break;
		case ocean:
			if(mc>=MC_1_7)
				_genPotential(a,L_HILLS_64,deep_ocean);
			break;
		case mountains:
			if(mc>=MC_1_7){
				_genPotential(a,L_HILLS_64,wooded_mountains);
				_genPotential(a,L_HILLS_64,getMutated(mc,wooded_mountains));
			}
			break;
		case savanna:
			_genPotential(a,L_HILLS_64,savanna_plateau);
			_genPotential(a,L_HILLS_64,getMutated(mc,savanna_plateau));
			break;
		default:
			if(areSimilar(mc,id,wooded_badlands_plateau)){
				_genPotential(a,L_HILLS_64,badlands);
				_genPotential(a,L_HILLS_64,getMutated(mc,badlands));
			}else if(isDeepOcean(id)){
				_genPotential(a,L_HILLS_64,plains);
				_genPotential(a,L_HILLS_64,forest);
				_genPotential(a,L_HILLS_64,getMutated(mc,plains));
				_genPotential(a,L_HILLS_64,getMutated(mc,forest));
			}
		}
		_genPotential(a,L_HILLS_64,id);
		break;

	case L_HILLS_64:	
		if(mc<=MC_1_6){ 
			if(id==mushroom_fields)
				_genPotential(a,L_SHORE_16,mushroom_field_shore);
			else if(id==mountains)
				_genPotential(a,L_SHORE_16,mountain_edge);
			else if(id!=ocean&&id!=river&&id!=swamp)
				_genPotential(a,L_SHORE_16,beach);
			_genPotential(a,L_SHORE_16,id);
		}else{
			if(id==plains)
				_genPotential(a,L_SUNFLOWER_64,sunflower_plains);
			_genPotential(a,L_SUNFLOWER_64,id);
		}
		break;

	case L_SUNFLOWER_64: 
		if(mc<=MC_1_6)
			goto L_bad_layer;
		
	case L_ZOOM_16:
		if(mc<=MC_1_0&&layer==L_ZOOM_16){
			_genPotential(a,L_SHORE_16,id);
			break;
		}
		if(id==mushroom_fields)
			_genPotential(a,L_SHORE_16,mushroom_field_shore);
		else if(getCategory(mc,id)==jungle){
			_genPotential(a,L_SHORE_16,beach);
			_genPotential(a,L_SHORE_16,jungle_edge);
		}else if(id==mountains||id==wooded_mountains||id==mountain_edge)
			_genPotential(a,L_SHORE_16,stone_shore);
		else if(isSnowy(id))
			_genPotential(a,L_SHORE_16,snowy_beach);
		else if(id==badlands||id==wooded_badlands_plateau)
			_genPotential(a,L_SHORE_16,desert);
		else if(id!=ocean&&id!=deep_ocean&&id!=river&&id!=swamp)
			_genPotential(a,L_SHORE_16,beach);
		_genPotential(a,L_SHORE_16,id);
		break;

	case L_SHORE_16: 
	case L_SWAMP_RIVER_16:
	case L_ZOOM_4:
		if(id==snowy_tundra)
			_genPotential(a,L_RIVER_MIX_4,frozen_river);
		else if(id==mushroom_fields||id==mushroom_field_shore)
			_genPotential(a,L_RIVER_MIX_4,mushroom_field_shore);
		else if(id!=ocean&&(mc<=MC_1_6||!isOceanic(id)))
			_genPotential(a,L_RIVER_MIX_4,river);
		_genPotential(a,L_RIVER_MIX_4,id);
		break;

	case L_RIVER_MIX_4: 
		if(mc>=MC_1_13&&isOceanic(id)){
			if(id==ocean){
				_genPotential(a,L_VORONOI_1,ocean);
				_genPotential(a,L_VORONOI_1,warm_ocean);
				_genPotential(a,L_VORONOI_1,lukewarm_ocean);
				_genPotential(a,L_VORONOI_1,cold_ocean);
				_genPotential(a,L_VORONOI_1,frozen_ocean);
			}else if(id==deep_ocean){
				_genPotential(a,L_VORONOI_1,deep_ocean);
				_genPotential(a,L_VORONOI_1,deep_lukewarm_ocean);
				_genPotential(a,L_VORONOI_1,deep_cold_ocean);
				_genPotential(a,L_VORONOI_1,deep_frozen_ocean);
			}else
				break;
		}
		_genPotential(a,L_VORONOI_1,id);
		break;

	case L_OCEAN_MIX_4:
		if(mc<=MC_1_12)
			goto L_bad_layer;
		

	case L_VORONOI_1:
		if(id<128)
			*a->mL|=1ULL<<id;
		else
			*a->mM|=1ULL<<(id-128);
		break;

	default:
		printf("genPotential() not implemented for layer %d\n",layer);
	}
	if(0){
	L_bad_layer:
		printf("genPotential() bad layer %d for version\n",layer);
	}
}

void genPotential(uint64_t*mL,uint64_t*mM,int layerId,int mc,uint32_t flags,
				  int id){
	struct _gp_args args={mL,mM,mc,flags};
	_genPotential(&args,layerId,id);
}

double getParaDescent(const DoublePerlinNoise*para,double factor,int x,int z,
					  int w,int h,int i0,int j0,int maxrad,int maxiter,
					  double alpha,void*data,int (*func)(void*,int,int,double)){
	
	
	
	
	
	
	
	
	
	
	
	
	
	
	
	

	int dirx=0,dirz=0,dira;
	int k,i,j;
	double v,vd,va;
	v=factor*sampleDoublePerlin(para,x+i0,0,z+j0);
	if(func){
		if(func(data,x+i0,z+j0,factor<0?-v:v))
			return nan("");
	}

	i=i0;
	j=j0;
	for(k=0;k<maxiter;k++){
		if(dirx==0)
			dirx=+1;
		if(i+dirx>=0&&i+dirx<w)
			vd=factor*sampleDoublePerlin(para,x+i+dirx,0,z+j);
		else
			vd=v;
		if(vd>=v){
			dirx*=-1;
			if(i+dirx>=0&&i+dirx<w)
				vd=factor*sampleDoublePerlin(para,x+i+dirx,0,z+j);
			else
				vd=v;
			if(vd>=v)
				dirx=0;
		}
		if(dirx){
			dira=(int)(dirx*alpha*(v-vd));
			if(abs(dira)>2&&i+dira>=0&&i+dira<w){ 
				va=factor*sampleDoublePerlin(para,x+i+dira,0,z+j);
				if(va<vd){
					i+=dira;
					v=va;
					goto L_x_end;
				}
			}
			v=vd;
			i+=dirx;
		L_x_end:
			if(func){
				if(func(data,x+i,z+j,factor<0?-v:v))
					return nan("");
			}
		}

		if(dirz==0)
			dirz=+1;
		if(j+dirz>=0&&j+dirz<h)
			vd=factor*sampleDoublePerlin(para,x+i,0,z+j+dirz);
		else
			vd=v;
		if(vd>=v){
			dirz*=-1;
			if(j+dirz>=0&&j+dirz<h)
				vd=factor*sampleDoublePerlin(para,x+i,0,z+j+dirz);
			else
				vd=v;
			if(vd>=v)
				dirz=0;
		}
		if(dirz){
			dira=(int)(dirz*alpha*(v-vd));
			if(abs(dira)>2&&j+dira>=0&&j+dira<h){ 
				va=factor*sampleDoublePerlin(para,x+i,0,z+j+dira);
				if(va<vd){
					j+=dira;
					v=va;
					goto L_z_end;
				}
			}
			j+=dirz;
			v=vd;
		L_z_end:
			if(func){
				if(func(data,x+i,z+j,factor<0?-v:v))
					return nan("");
			}
		}
		if(dirx==0&&dirz==0){ 
			
			int c;
			for(c=0;c<4;c++){
				dirx=(c&1)?-1:+1;
				dirz=(c&2)?-1:+1;
				if(i+dirx<0||i+dirx>=w||j+dirz<0||j+dirz>=h)
					continue;
				vd=factor*sampleDoublePerlin(para,x+i+dirx,0,z+j+dirz);
				if(vd<v){
					v=vd;
					i+=dirx;
					j+=dirz;
					break;
				}
			}
			if(c>=4)
				break;
		}
		if(abs(i-i0)>maxrad||abs(j-j0)>maxrad)
			break; 
	}

	return v;
}

int getParaRange(const DoublePerlinNoise*para,double*pmin,double*pmax,int x,
				 int z,int w,int h,void*data,int (*func)(void*,int,int,double)){
	const double beta=1.5;
	const double factor=10000;
	const double perlin_grad=2.0*1.875; 
	double v,lmin,lmax,dr,vdif,small_regime;
	char*skip=NULL;
	int i,j,step,ii,jj,ww,hh,skipsiz;
	int maxrad,maxiter;
	int err=1;

	if(pmin)
		*pmin=DBL_MAX;
	if(pmax)
		*pmax=-DBL_MAX;

	lmin=DBL_MAX,lmax=0;
	for(i=0;i<para->octA.octcnt;i++){
		double lac=para->octA.octaves[i].lacunarity;
		if(lac<lmin)
			lmin=lac;
		if(lac>lmax)
			lmax=lac;
	}

	
	
	small_regime=1e3*sqrt(lmax);
	if(w*h<small_regime){
		for(j=0;j<h;j++){
			for(i=0;i<w;i++){
				v=factor*sampleDoublePerlin(para,x+i,0,z+j);
				if(func){
					err=func(data,x+i,z+j,v);
					if(err)
						return err;
				}
				if(pmin&&v<*pmin)
					*pmin=v;
				if(pmax&&v>*pmax)
					*pmax=v;
			}
		}
		return 0;
	}

	
	step=(int)(0.5/lmin-FLT_EPSILON)+1;

	dr=lmax/lmin*beta;
	for(j=0;j<h;j+=step){
		for(i=0;i<w;i+=step){
			if(pmin){
				v=getParaDescent(para,+factor,x,z,w,h,i,j,step,step,dr,data,
								 func);
				if(v!=v)
					goto L_end;
				if(v<*pmin)
					*pmin=v;
			}
			if(pmax){
				v=-getParaDescent(para,-factor,x,z,w,h,i,j,step,step,dr,data,
								  func);
				if(v!=v)
					goto L_end;
				if(v>*pmax)
					*pmax=v;
			}
		}
	}

	

	step=(int)(1.0/(perlin_grad*lmax+FLT_EPSILON))+1;

	
	
	
	vdif=0;
	for(i=0;i<para->octA.octcnt;i++){
		const PerlinNoise*p=para->octA.octaves+i;
		double contrib=step*p->lacunarity*1.0;
		if(contrib>1.0)
			contrib=1;
		vdif+=contrib*p->amplitude;
	}
	for(i=0;i<para->octB.octcnt;i++){
		const double lac_factB=337.0/331.0;
		const PerlinNoise*p=para->octB.octaves+i;
		double contrib=step*p->lacunarity*lac_factB;
		if(contrib>1.0)
			contrib=1;
		vdif+=contrib*p->amplitude;
	}
	vdif=fabs(factor*vdif*para->amplitude);
	
	
	

	maxrad=step;
	maxiter=step*2;
	ww=(w+step-1)/step;
	hh=(h+step-1)/step;
	skipsiz=(ww+1)*(hh+1)*sizeof(*skip);
	skip=(char*)malloc(skipsiz);

	if(pmin){ 
		memset(skip,0,skipsiz);

		for(jj=0;jj<=hh;jj++){
			j=jj*step;
			if(j>=h)
				j=h-1;
			for(ii=0;ii<=ww;ii++){
				i=ii*step;
				if(i>=w)
					i=w-1;
				if(skip[jj*ww+ii])
					continue;

				v=factor*sampleDoublePerlin(para,x+i,0,z+j);
				if(func){
					int e=func(data,x+i,z+j,v);
					if(e){
						err=e;
						goto L_end;
					}
				}
				
				if(pmax&&v>*pmax)
					*pmax=v;

				dr=beta*(v-*pmin)/vdif;
				if(dr>1.0){ 
							
					int a,b,r=(int)dr;
					for(b=0;b<r;b++){
						if(b+jj<0||b+jj>=hh)
							continue;
						for(a=-r+1;a<r;a++){
							if(a+ii<0||a+ii>=ww)
								continue;
							skip[(b+jj)*ww+(a+ii)]=1;
						}
					}
					continue;
				}
				v=getParaDescent(para,+factor,x,z,w,h,i,j,maxrad,maxiter,dr,
								 data,func);
				if(v!=v)
					goto L_end;
				if(v<*pmin)
					*pmin=v;
			}
		}
	}

	if(pmax){ 
		memset(skip,0,skipsiz);

		for(jj=0;jj<=hh;jj++){
			j=jj*step;
			if(j>=h)
				j=h-1;
			for(ii=0;ii<=ww;ii++){
				i=ii*step;
				if(i>=w)
					i=w-1;
				if(skip[jj*ww+ii])
					continue;

				v=-factor*sampleDoublePerlin(para,x+i,0,z+j);
				if(func){
					int e=func(data,x+i,z+j,-v);
					if(e){
						err=e;
						goto L_end;
					}
				}

				dr=beta*(v+*pmax)/vdif;
				if(dr>
				   1.0){ 
					int a,b,r=(int)dr;
					for(b=0;b<r;b++){
						if(b+jj<0||b+jj>=hh)
							continue;
						for(a=-r+1;a<r;a++){
							if(a+ii<0||a+ii>=ww)
								continue;
							skip[(b+jj)*ww+(a+ii)]=1;
						}
					}
					continue;
				}
				v=-getParaDescent(para,-factor,x,z,w,h,i,j,maxrad,maxiter,dr,
								  data,func);
				if(v!=v)
					goto L_end;
				if(v>*pmax)
					*pmax=v;
			}
		}
	}

	err=0;
L_end:
	if(skip)
		free(skip);
	return err;
}

#define IMIN INT_MIN
#define IMAX INT_MAX
static const int g_biome_para_range_18[][13]={
	
	
	{ocean,-1500,2000,IMIN,IMAX,-4550,-1900,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX},
	{plains,-4500,5500,IMIN,1000,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX},
	{desert,5500,IMAX,IMIN,IMAX,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX},
	{windswept_hills,IMIN,2000,IMIN,1000,-1899,IMAX,4500,5500,IMIN,IMAX,IMIN,
	 IMAX},
	{forest,-4500,5500,-1000,3000,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX},
	{taiga,IMIN,-1500,1000,IMAX,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX},
	{swamp,-4500,IMAX,IMIN,IMAX,-1100,IMAX,5500,IMAX,IMIN,IMAX,IMIN,IMAX},
	{river,-4500,IMAX,IMIN,IMAX,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,-500,500},
	{frozen_ocean,IMIN,-4501,IMIN,IMAX,-4550,-1900,IMIN,IMAX,IMIN,IMAX,IMIN,
	 IMAX},
	{frozen_river,IMIN,-4501,IMIN,IMAX,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,-500,500},
	{snowy_plains,IMIN,-4500,IMIN,1000,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,
	 IMAX},
	{mushroom_fields,IMIN,IMAX,IMIN,IMAX,IMIN,-10500,IMIN,IMAX,IMIN,IMAX,IMIN,
	 IMAX},
	{beach,-4500,5500,IMIN,IMAX,-1900,-1100,-2225,IMAX,IMIN,IMAX,IMIN,2666},
	{jungle,2000,5500,1000,IMAX,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX},
	{sparse_jungle,2000,5500,1000,3000,-1899,IMAX,IMIN,IMAX,IMIN,IMAX,-500,
	 IMAX},
	{deep_ocean,-1500,2000,IMIN,IMAX,-10500,-4551,IMIN,IMAX,IMIN,IMAX,IMIN,
	 IMAX},
	{stony_shore,IMIN,IMAX,IMIN,IMAX,-1900,-1100,IMIN,-2225,IMIN,IMAX,IMIN,
	 IMAX},
	{snowy_beach,IMIN,-4500,IMIN,IMAX,-1900,-1100,-2225,IMAX,IMIN,IMAX,IMIN,
	 2666},
	{birch_forest,-1500,2000,1000,3000,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,
	 IMAX},
	{dark_forest,-1500,2000,3000,IMAX,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX},
	{snowy_taiga,IMIN,-4500,-1000,IMAX,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,
	 IMAX},
	{old_growth_pine_taiga,-4500,-1500,3000,IMAX,-1899,IMAX,IMIN,IMAX,IMIN,IMAX,
	 -500,IMAX},
	{windswept_forest,IMIN,2000,1000,IMAX,-1899,IMAX,4500,5500,IMIN,IMAX,IMIN,
	 IMAX},
	{savanna,2000,5500,IMIN,-1000,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX},
	{savanna_plateau,2000,5500,IMIN,-1000,-1100,IMAX,IMIN,500,IMIN,IMAX,IMIN,
	 IMAX},
	{badlands,5500,IMAX,IMIN,1000,-1899,IMAX,IMIN,500,IMIN,IMAX,IMIN,IMAX},
	{wooded_badlands,5500,IMAX,1000,IMAX,-1899,IMAX,IMIN,500,IMIN,IMAX,IMIN,
	 IMAX},
	{warm_ocean,5500,IMAX,IMIN,IMAX,-10500,-1900,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX},
	{lukewarm_ocean,2001,5500,IMIN,IMAX,-4550,-1900,IMIN,IMAX,IMIN,IMAX,IMIN,
	 IMAX},
	{cold_ocean,-4500,-1501,IMIN,IMAX,-4550,-1900,IMIN,IMAX,IMIN,IMAX,IMIN,
	 IMAX},
	{deep_lukewarm_ocean,2001,5500,IMIN,IMAX,-10500,-4551,IMIN,IMAX,IMIN,IMAX,
	 IMIN,IMAX},
	{deep_cold_ocean,-4500,-1501,IMIN,IMAX,-10500,-4551,IMIN,IMAX,IMIN,IMAX,
	 IMIN,IMAX},
	{deep_frozen_ocean,IMIN,-4501,IMIN,IMAX,-10500,-4551,IMIN,IMAX,IMIN,IMAX,
	 IMIN,IMAX},
	{sunflower_plains,-1500,2000,IMIN,-3500,-1899,IMAX,IMIN,IMAX,IMIN,IMAX,-500,
	 IMAX},
	{windswept_gravelly_hills,IMIN,-1500,IMIN,-1000,-1899,IMAX,4500,5500,IMIN,
	 IMAX,IMIN,IMAX},
	{flower_forest,-1500,2000,IMIN,-3500,-1900,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,
	 -500},
	{ice_spikes,IMIN,-4500,IMIN,-3500,-1899,IMAX,IMIN,IMAX,IMIN,IMAX,-500,IMAX},
	{old_growth_birch_forest,-1500,2000,1000,3000,-1899,IMAX,IMIN,IMAX,IMIN,
	 IMAX,-500,IMAX},
	{old_growth_spruce_taiga,-4500,-1500,3000,IMAX,-1900,IMAX,IMIN,IMAX,IMIN,
	 IMAX,IMIN,-500},
	{windswept_savanna,-1500,IMAX,IMIN,3000,-1899,300,4500,5500,IMIN,IMAX,501,
	 IMAX},
	{eroded_badlands,5500,IMAX,IMIN,-1000,-1899,IMAX,IMIN,500,IMIN,IMAX,IMIN,
	 IMAX},
	{bamboo_jungle,2000,5500,3000,IMAX,-1899,IMAX,IMIN,IMAX,IMIN,IMAX,-500,
	 IMAX},
	{dripstone_caves,IMIN,IMAX,IMIN,6999,3001,IMAX,IMIN,IMAX,1000,9500,IMIN,
	 IMAX},
	{lush_caves,IMIN,IMAX,2001,IMAX,IMIN,IMAX,IMIN,IMAX,1000,9500,IMIN,IMAX},
	{meadow,-4500,2000,IMIN,3000,300,IMAX,-7799,500,IMIN,IMAX,IMIN,IMAX},
	{grove,IMIN,2000,-1000,IMAX,-1899,IMAX,IMIN,-3750,IMIN,IMAX,IMIN,IMAX},
	{snowy_slopes,IMIN,2000,IMIN,-1000,-1899,IMAX,IMIN,-3750,IMIN,IMAX,IMIN,
	 IMAX},
	{jagged_peaks,IMIN,2000,IMIN,IMAX,-1899,IMAX,IMIN,-3750,IMIN,IMAX,-9333,
	 -4001},
	{frozen_peaks,IMIN,2000,IMIN,IMAX,-1899,IMAX,IMIN,-3750,IMIN,IMAX,4000,
	 9333},
	{stony_peaks,2000,5500,IMIN,IMAX,-1899,IMAX,IMIN,-3750,IMIN,IMAX,-9333,
	 9333},
	{-1,0,0,0,0,0,0,0,0,0,0,0,0}};

static const int g_biome_para_range_19_diff[][13]={
	{eroded_badlands,5500,IMAX,IMIN,-1000,-1899,IMAX,IMIN,500,IMIN,IMAX,-500,
	 IMAX},
	{grove,IMIN,2000,-1000,IMAX,-1899,IMAX,IMIN,-3750,IMIN,10499,IMIN,IMAX},
	{snowy_slopes,IMIN,2000,IMIN,-1000,-1899,IMAX,IMIN,-3750,IMIN,10499,IMIN,
	 IMAX},
	{jagged_peaks,IMIN,2000,IMIN,IMAX,-1899,IMAX,IMIN,-3750,IMIN,10499,-9333,
	 -4001},
	{deep_dark,IMIN,IMAX,IMIN,IMAX,IMIN,IMAX,IMIN,1818,10500,IMAX,IMIN,IMAX},
	{mangrove_swamp,2000,IMAX,IMIN,IMAX,-1100,IMAX,5500,IMAX,IMIN,IMAX,IMIN,
	 IMAX},
	{-1,0,0,0,0,0,0,0,0,0,0,0,0}};

static const int g_biome_para_range_20_diff[][13]={
	{swamp,-4500,2000,IMIN,IMAX,-1100,IMAX,5500,IMAX,IMIN,IMAX,IMIN,IMAX},
	{grove,IMIN,2000,-1000,IMAX,-1899,IMAX,IMIN,-3750,IMIN,10500,IMIN,IMAX},
	{snowy_slopes,IMIN,2000,IMIN,-1000,-1899,IMAX,IMIN,-3750,IMIN,10500,IMIN,
	 IMAX},
	{jagged_peaks,IMIN,2000,IMIN,IMAX,-1899,IMAX,IMIN,-3750,IMIN,10500,-9333,
	 -4000},
	{frozen_peaks,IMIN,2000,IMIN,IMAX,-1899,IMAX,IMIN,-3750,IMIN,10500,4000,
	 9333},
	{stony_peaks,2000,5500,IMIN,IMAX,-1899,IMAX,IMIN,-3750,IMIN,10500,-9333,
	 9333},
	{cherry_grove,-4500,2000,IMIN,-1000,300,IMAX,-7799,500,IMIN,IMAX,2666,IMAX},
	{-1,0,0,0,0,0,0,0,0,0,0,0,0}};

static const int g_biome_para_range_21wd_diff[][13]={
	{pale_garden,-1500,2000,3000,IMAX,300,IMAX,-7799,500,IMIN,IMAX,2666,IMAX},
	{-1,0,0,0,0,0,0,0,0,0,0,0,0}};




const int*getBiomeParaExtremes(int mc){
	if(mc<=MC_B1_7){
		static const int extremes_beta[]={
			0,10000,0,10000,0,0,0,0,0,0,0,0,
		};
		return extremes_beta;
	}
	if(mc<=MC_1_17)
		return NULL;
	static const int extremes[]={
		-4501,5500, -3500,6999,-10500,
		300,  -7799,5500, 1000,10500, 
		-9333,9333,
	};
	return extremes;
}






const int*getBiomeParaLimits(int mc,int id){
	if(mc<=MC_1_17)
		return NULL;
	int i;
	if(mc>MC_1_21_3){
		for(i=0;g_biome_para_range_21wd_diff[i][0]!=-1;i++){
			if(g_biome_para_range_21wd_diff[i][0]==id)
				return &g_biome_para_range_21wd_diff[i][1];
		}
	}
	if(mc>MC_1_19){
		for(i=0;g_biome_para_range_20_diff[i][0]!=-1;i++){
			if(g_biome_para_range_20_diff[i][0]==id)
				return &g_biome_para_range_20_diff[i][1];
		}
	}
	if(mc>MC_1_18){
		for(i=0;g_biome_para_range_19_diff[i][0]!=-1;i++){
			if(g_biome_para_range_19_diff[i][0]==id)
				return &g_biome_para_range_19_diff[i][1];
		}
	}
	for(i=0;g_biome_para_range_18[i][0]!=-1;i++){
		if(g_biome_para_range_18[i][0]==id)
			return &g_biome_para_range_18[i][1];
	}
	return NULL;
}





void getPossibleBiomesForLimits(char ids[256],int mc,int limits[6][2]){
	int i,j;
	memset(ids,0,256*sizeof(char));

	for(i=0;i<256;i++){
		if(!isOverworld(mc,i))
			continue;
		const int*bp=getBiomeParaLimits(mc,i);
		if(!bp)
			continue;

		for(j=0;j<6;j++){
			if(limits[j][0]>bp[2*j+1]||limits[j][1]<bp[2*j+0])
				break;
		}
		if(j>=6)
			ids[bp[-1]]=1;
	}
}

int getLargestRec(int match,const int*ids,int sx,int sz,Pos*p0,Pos*p1){
	typedef struct{
		int n,j,w;
	} entry_t;
	entry_t*meta=(entry_t*)calloc(sx>sz?sx:sz,sizeof(*meta));
	int i,j,w,m,ret;
	ret=m=0;

	for(i=sx-1;i>=0;i--){
		for(j=0;j<sz;j++){
			if(ids[j*sx+i]==match)
				meta[j].n++;
			else
				meta[j].n=0;
		}
		for(w=j=0;j<sz;j++){
			int n=meta[j].n;
			if(n>w){
				meta[m].j=j;
				meta[m].w=w;
				m++;
				w=n;
			}
			if(n==w)
				continue;
			do{
				entry_t e=meta[--m];
				int area=w*(j-e.j);
				if(area>ret){
					p0->x=i;
					p0->z=e.j;
					p1->x=i+w-1;
					p1->z=j-1;
					ret=area;
				}
				w=e.w;
			}while(n<w);
			if((w=n))
				m++;
		}
	}
	free(meta);
	return ret;
}

#ifdef __cplusplus
}
#endif
