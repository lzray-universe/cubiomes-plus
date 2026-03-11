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





static int id_matches(int id,uint64_t b,uint64_t m){
	return id<128?!!(b&(1ULL<<id)):!!(m&(1ULL<<(id-128)));
}

Pos locateBiome(const Generator*g,int x,int y,int z,int radius,uint64_t validB,
				uint64_t validM,uint64_t*rng,int*passes){
	Pos out={x,z};
	int i,j,found;
	found=0;

	if(g->mc>=MC_1_18){
		x>>=2;
		z>>=2;
		radius>>=2;
		uint64_t dat=0;

		for(j=-radius;j<=radius;j++){
			for(i=-radius;i<=radius;i++){
				
				
				int id=sampleBiomeNoise(&g->bn,NULL,x+i,y,z+j,&dat,0);
				if(!id_matches(id,validB,validM))
					continue;

				if(found==0||nextInt(rng,found+1)==0){
					out.x=(x+i)*4;
					out.z=(z+j)*4;
				}
				found++;
			}
		}
	}else{
		int x1=(x-radius)>>2;
		int z1=(z-radius)>>2;
		int x2=(x+radius)>>2;
		int z2=(z+radius)>>2;
		int width=x2-x1+1;
		int height=z2-z1+1;

		Range r={4,x1,z1,width,height,y,1};
		int*ids=allocCache(g,r);
		genBiomes(g,ids,r);

		if(g->mc>=MC_1_13){
			for(i=0,j=2;i<width*height;i++){
				if(!id_matches(ids[i],validB,validM))
					continue;
				if(found==0||nextInt(rng,j++)==0){
					out.x=(x1+i%width)*4;
					out.z=(z1+i/width)*4;
					found=1;
				}
			}
			found=j-2;
		}else{
			for(i=0;i<width*height;i++){
				if(!id_matches(ids[i],validB,validM))
					continue;
				if(found==0||nextInt(rng,found+1)==0){
					out.x=(x1+i%width)*4;
					out.z=(z1+i/width)*4;
					++found;
				}
			}
		}

		free(ids);
	}

	if(passes!=NULL){
		*passes=found;
	}

	return out;
}

int areBiomesViable(const Generator*g,int x,int y,int z,int rad,uint64_t validB,
					uint64_t validM,int approx){
	int x1=(x-rad)>>2,x2=(x+rad)>>2,sx=x2-x1+1;
	int z1=(z-rad)>>2,z2=(z+rad)>>2,sz=z2-z1+1;
	int i,j,id,viable=1;
	int*ids=NULL;

	
	
	
	y=(y-rad)>>2;

	
	Pos corners[4]={{x1,z1},{x2,z2},{x1,z2},{x2,z1}};
	for(i=0;i<4;i++){
		id=getBiomeAt(g,4,corners[i].x,y,corners[i].z);
		if(id<0||!id_matches(id,validB,validM))
			goto L_no;
	}
	if(approx>=1)
		goto L_yes;

	if(g->mc>=MC_1_18){
		for(i=0;i<sx;i++){
			uint64_t dat=0;
			for(j=0;j<sz;j++){
				if(g->mc>=MC_1_18)
					id=sampleBiomeNoise(&g->bn,NULL,x1+i,y,z1+j,&dat,0);
				else
					id=getBiomeAt(g,4,x1+i,y,z1+j);
				if(id<0||!id_matches(id,validB,validM))
					goto L_no;
			}
		}
	}else{
		Range r={4,x1,z1,sx,sz,y,1};
		ids=allocCache(g,r);
		if(genBiomes(g,ids,r))
			goto L_no;
		for(i=0;i<sx*sz;i++){
			if(id<0||!id_matches(ids[i],validB,validM))
				goto L_no;
		}
	}

	if(0)
	L_yes:
		viable=1;
	if(0)
	L_no:
		viable=0;
	if(ids)
		free(ids);
	return viable;
}





int isStrongholdBiome(int mc,int id){
	if(!isOverworld(mc,id))
		return 0;
	if(isOceanic(id))
		return 0;
	switch(id){
	case plains:
	case mushroom_fields:
	case taiga_hills:
		return mc>=MC_1_7;
	case swamp:
		return mc<=MC_1_6;
	case river:
	case frozen_river:
	case beach:
	case snowy_beach:
	case swamp_hills:
		return 0;
	case mushroom_field_shore:
		return mc>=MC_1_13;
	case stone_shore:
		return mc<=MC_1_17;
	case bamboo_jungle:
	case bamboo_jungle_hills:
		
		return mc<=MC_1_15||mc>=MC_1_18;
	case mangrove_swamp:
	case deep_dark:
		return 0;
	default:
		return 1;
	}
}

Pos initFirstStronghold(StrongholdIter*sh,int mc,uint64_t s48){
	double dist,angle;
	uint64_t rnds;
	Pos p;

	setSeed(&rnds,s48);

	angle=2.0*PI*nextDouble(&rnds);
	if(mc>=MC_1_9)
		dist=(4.0*32.0)+(nextDouble(&rnds)-0.5)*32*2.5;
	else
		dist=(1.25+nextDouble(&rnds))*32.0;

	p.x=((int)round(cos(angle)*dist)*16)+8;
	p.z=((int)round(sin(angle)*dist)*16)+8;

	if(sh){
		sh->pos.x=sh->pos.z=0;
		sh->nextapprox=p;
		sh->index=0;
		sh->ringnum=0;
		sh->ringmax=3;
		sh->ringidx=0;
		sh->angle=angle;
		sh->dist=dist;
		sh->rnds=rnds;
		sh->mc=mc;
	}

	return p;
}

int nextStronghold(StrongholdIter*sh,const Generator*g){
	uint64_t validB=0,validM=0;
	int i;
	for(i=0;i<64;i++){
		if(isStrongholdBiome(sh->mc,i))
			validB|=(1ULL<<i);
		if(isStrongholdBiome(sh->mc,i+128))
			validM|=(1ULL<<i);
	}

	if(sh->mc>MC_1_19_2){
		if(g){
			uint64_t lbr=sh->rnds;
			setSeed(&lbr,nextLong(&sh->rnds));
			sh->pos=locateBiome(g,sh->nextapprox.x,0,sh->nextapprox.z,112,
								validB,validM,&lbr,NULL);
		}else{
			nextLong(&sh->rnds);
			sh->pos=sh->nextapprox;
		}
	}else if(sh->mc>=MC_B1_8){
		sh->pos=locateBiome(g,sh->nextapprox.x,0,sh->nextapprox.z,112,validB,
							validM,&sh->rnds,NULL);
	}else{
		return 0;
	}
	
	sh->pos.x=(sh->pos.x&~15)+4;
	sh->pos.z=(sh->pos.z&~15)+4;

	sh->ringidx++;
	sh->angle+=2*PI/sh->ringmax;

	if(sh->ringidx==sh->ringmax){
		sh->ringnum++;
		sh->ringidx=0;
		sh->ringmax=sh->ringmax+2*sh->ringmax/(sh->ringnum+1);
		if(sh->ringmax>128-sh->index)
			sh->ringmax=128-sh->index;
		sh->angle+=nextDouble(&sh->rnds)*PI*2.0;
	}

	if(sh->mc>=MC_1_9){
		sh->dist=(4.0*32.0)+(6.0*sh->ringnum*32.0)+
				 (nextDouble(&sh->rnds)-0.5)*32*2.5;
	}else{
		sh->dist=(1.25+nextDouble(&sh->rnds))*32.0;
	}

	sh->nextapprox.x=((int)round(cos(sh->angle)*sh->dist)*16)+8;
	sh->nextapprox.z=((int)round(sin(sh->angle)*sh->dist)*16)+8;
	sh->index++;

	return (sh->mc>=MC_1_9?128:3)-(sh->index-1);
}

static uint64_t calcFitness(const Generator*g,int x,int z){
	int64_t np[6];
	uint32_t flags=SAMPLE_NO_DEPTH|SAMPLE_NO_BIOME;
	sampleBiomeNoise(&g->bn,np,x>>2,0,z>>2,NULL,flags);
	const int64_t spawn_np[][2]={
		{-10000,10000},{-10000,10000},{-1100,10000},{-10000,10000},
		{0,0},		   {-10000,-1600},{1600,10000} 
												   
	};
	uint64_t ds=0,ds1=0,ds2=0;
	uint64_t a,b,q,i;
	for(i=0;i<5;i++){
		a=+np[i]-(uint64_t)spawn_np[i][1];
		b=-np[i]+(uint64_t)spawn_np[i][0];
		q=(int64_t)a>0?a:(int64_t)b>0?b:0;
		ds+=q*q;
	}
	a=+np[5]-(uint64_t)spawn_np[5][1];
	b=-np[5]+(uint64_t)spawn_np[5][0];
	q=(int64_t)a>0?a:(int64_t)b>0?b:0;
	ds1=ds+q*q;
	a=+np[5]-(uint64_t)spawn_np[6][1];
	b=-np[5]+(uint64_t)spawn_np[6][0];
	q=(int64_t)a>0?a:(int64_t)b>0?b:0;
	ds2=ds+q*q;
	ds=ds1<=ds2?ds1:ds2;
	
	a=(int64_t)x*x;
	b=(int64_t)z*z;
	if(g->mc<=MC_1_21_1){
		double s=(double)(a+b)/(2500*2500);
		q=(uint64_t)(s*s*1e8)+ds;
	}else{
		q=ds*(2048LL*2048LL)+a+b;
	}
	return q;
}

static void findFittest(const Generator*g,Pos*pos,uint64_t*fitness,
						double maxrad,double step){
	double rad,ang;
	Pos p=*pos;
	for(rad=step;rad<=maxrad;rad+=step){
		for(ang=0;ang<=PI*2;ang+=step/rad){
			int x=p.x+(int)(sin(ang)*rad);
			int z=p.z+(int)(cos(ang)*rad);
			uint64_t fit=calcFitness(g,x,z);
			
			if(fit<*fitness){
				pos->x=x;
				pos->z=z;
				*fitness=fit;
			}
		}
	}
}

static Pos findFittestPos(const Generator*g){
	Pos spawn={0,0};
	uint64_t fitness=calcFitness(g,0,0);
	findFittest(g,&spawn,&fitness,2048.0,512.0);
	findFittest(g,&spawn,&fitness,512.0,32.0);
	
	spawn.x=(spawn.x&~15)+8;
	spawn.z=(spawn.z&~15)+8;
	return spawn;
}


static const uint64_t g_spawn_biomes_17=
	(1ULL<<forest)|(1ULL<<plains)|(1ULL<<taiga)|(1ULL<<taiga_hills)|
	(1ULL<<wooded_hills)|(1ULL<<jungle)|(1ULL<<jungle_hills);

Pos estimateSpawn(const Generator*g,uint64_t*rng){
	Pos spawn={0,0};

	if(g->mc<=MC_B1_7){
		
		return spawn;
	}else if(g->mc<=MC_1_17){
		int found;
		uint64_t spawn_biomes=g_spawn_biomes_17;
		if(g->mc<=MC_1_0)
			spawn_biomes=(1ULL<<forest)|(1ULL<<swamp)|(1ULL<<taiga);
		uint64_t s;
		setSeed(&s,g->seed);
		spawn=locateBiome(g,0,63,0,256,spawn_biomes,0,&s,&found);
		if(!found)
			spawn.x=spawn.z=8;
		if(rng)
			*rng=s;
	}else{
		spawn=findFittestPos(g);
	}

	return spawn;
}

Pos getSpawn(const Generator*g){
	uint64_t rng;
	Pos spawn=estimateSpawn(g,&rng);
	int i,j,k,u,v,cx0,cz0;
	uint32_t ii,jj;

	if(g->mc<=MC_B1_7)
		return spawn;

	SurfaceNoise sn;
	initSurfaceNoise(&sn,DIM_OVERWORLD,g->seed);

	if(g->mc<=MC_1_12){
		for(i=0;i<1000;i++){
			float y;
			int id,grass=0;
			mapApproxHeight(&y,&id,g,&sn,spawn.x>>2,spawn.z>>2,1,1);
			getBiomeDepthAndScale(id,0,0,&grass);
			if(grass>0&&y>=grass)
				break;
			spawn.x+=nextInt(&rng,64)-nextInt(&rng,64);
			spawn.z+=nextInt(&rng,64)-nextInt(&rng,64);
		}
	}else if(g->mc<=MC_1_17){
		j=k=u=0;
		v=-1;
		for(i=0;i<1024;i++){
			if(j>-16&&j<=16&&k>-16&&k<=16){
				
				float y[16];
				int ids[16];
				cx0=(spawn.x&~15)+j*16; 
				cz0=(spawn.z&~15)+k*16;
				mapApproxHeight(y,ids,g,&sn,cx0>>2,cz0>>2,4,4);
				for(ii=0;ii<4;ii++){
					for(jj=0;jj<4;jj++){
						int grass=0;
						getBiomeDepthAndScale(ids[jj*4+ii],0,0,&grass);
						if(grass<=0||y[jj*4+ii]<grass)
							continue;
						spawn.x=cx0+ii*4;
						spawn.z=cz0+jj*4;
						return spawn;
					}
				}
			}
			if(j==k||(j<0&&j==-k)||(j>0&&j==1-k)){
				int tmp=u;
				u=-v;
				v=tmp;
			}
			j+=u;
			k+=v;
		}
		
		spawn.x=(spawn.x&~15)+8;
		spawn.z=(spawn.z&~15)+8;
	}else{
		j=k=u=0;
		v=-1;
		for(i=0;i<121;i++){
			if(j>=-5&&j<=5&&k>=-5&&k<=5){
				
				cx0=(spawn.x&~15)+j*16;
				cz0=(spawn.z&~15)+k*16;
				for(ii=0;ii<4;ii++){
					for(jj=0;jj<4;jj++){
						float y;
						int id;
						int x=cx0+ii*4;
						int z=cz0+jj*4;
						mapApproxHeight(&y,&id,g,&sn,x>>2,z>>2,1,1);
						if(y>63||id==frozen_ocean||id==deep_frozen_ocean||
						   id==frozen_river){
							spawn.x=x;
							spawn.z=z;
							return spawn;
						}
					}
				}
			}
			if(j==k||(j<0&&j==-k)||(j>0&&j==1-k)){
				int tmp=u;
				u=-v;
				v=tmp;
			}
			j+=u;
			k+=v;
		}
		
		spawn.x=(spawn.x&~15)+8;
		spawn.z=(spawn.z&~15)+8;
	}

	return spawn;
}

#ifdef __cplusplus
}
#endif
