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





STRUCT(PieceEnv){
	Piece*list;
	int*n;
	uint64_t*rng;
	int*ship;
	int y;
	int typlast;
	int nmax;
	int ntyp[PIECE_COUNT];
};

typedef int(piecefunc_t)(PieceEnv*env,Piece*current,int depth);

static piecefunc_t genTower;
static piecefunc_t genBridge;
static piecefunc_t genHouseTower;
static piecefunc_t genFatTower;

int getVariant(StructureVariant*r,int structType,int mc,uint64_t seed,int x,
			   int z,int biomeID){
	int t;
	char sx,sy,sz;
	uint64_t rng=chunkGenerateRnd(seed,x>>4,z>>4);

	memset(r,0,sizeof(*r));
	r->start=-1;
	r->biome=-1;
	r->y=320;

	switch(structType){
	case Village:
		if(mc<=MC_1_9)
			return 0;
		if(!isViableFeatureBiome(mc,Village,biomeID))
			return 0;
		if(mc<=MC_1_13){
			skipNextN(&rng,mc==MC_1_13?10:11);
			r->abandoned=nextInt(&rng,50)==0;
			return 1;
		}
		r->biome=biomeID;
		r->rotation=nextInt(&rng,4);
		switch(biomeID){
		case meadow:
			r->biome=plains;
			
		case plains:
			t=nextInt(&rng,204);
			if(t<50){
				r->start=0;
				sx=9;
				sy=4;
				sz=9;
			} 
			else if(t<100){
				r->start=1;
				sx=10;
				sy=7;
				sz=10;
			} 
			else if(t<150){
				r->start=2;
				sx=8;
				sy=5;
				sz=15;
			} 
			else if(t<200){
				r->start=3;
				sx=11;
				sy=9;
				sz=11;
			} 
			else if(t<201){
				r->start=0;
				sx=9;
				sy=4;
				sz=9;
				r->abandoned=1;
			}else if(t<202){
				r->start=1;
				sx=10;
				sy=7;
				sz=10;
				r->abandoned=1;
			}else if(t<203){
				r->start=2;
				sx=8;
				sy=5;
				sz=15;
				r->abandoned=1;
			}else if(t<204){
				r->start=3;
				sx=11;
				sy=9;
				sz=11;
				r->abandoned=1;
			}else
				UNREACHABLE();
			break;
		case desert:
			t=nextInt(&rng,250);
			if(t<98){
				r->start=1;
				sx=17;
				sy=6;
				sz=9;
			} 
			else if(t<196){
				r->start=2;
				sx=12;
				sy=6;
				sz=12;
			} 
			else if(t<245){
				r->start=3;
				sx=15;
				sy=6;
				sz=15;
			} 
			else if(t<247){
				r->start=1;
				sx=17;
				sy=6;
				sz=9;
				r->abandoned=1;
			}else if(t<249){
				r->start=2;
				sx=12;
				sy=6;
				sz=12;
				r->abandoned=1;
			}else if(t<250){
				r->start=3;
				sx=15;
				sy=6;
				sz=15;
				r->abandoned=1;
			}else
				UNREACHABLE();
			break;
		case savanna:
			t=nextInt(&rng,459);
			if(t<100){
				r->start=1;
				sx=14;
				sy=5;
				sz=12;
			} 
			else if(t<150){
				r->start=2;
				sx=11;
				sy=6;
				sz=11;
			} 
			else if(t<300){
				r->start=3;
				sx=9;
				sy=6;
				sz=11;
			} 
			else if(t<450){
				r->start=4;
				sx=9;
				sy=6;
				sz=9;
			} 
			else if(t<452){
				r->start=1;
				sx=14;
				sy=5;
				sz=12;
				r->abandoned=1;
			}else if(t<453){
				r->start=2;
				sx=11;
				sy=6;
				sz=11;
				r->abandoned=1;
			}else if(t<456){
				r->start=3;
				sx=9;
				sy=6;
				sz=11;
				r->abandoned=1;
			}else if(t<459){
				r->start=4;
				sx=9;
				sy=6;
				sz=9;
				r->abandoned=1;
			}else
				UNREACHABLE();
			break;
		case taiga:
			t=nextInt(&rng,100);
			if(t<49){
				r->start=1;
				sx=22;
				sy=3;
				sz=18;
			} 
			else if(t<98){
				r->start=2;
				sx=9;
				sy=7;
				sz=9;
			} 
			else if(t<99){
				r->start=1;
				sx=22;
				sy=3;
				sz=18;
				r->abandoned=1;
			}else if(t<100){
				r->start=2;
				sx=9;
				sy=7;
				sz=9;
				r->abandoned=1;
			}else
				UNREACHABLE();
			break;
		case snowy_tundra:
			t=nextInt(&rng,306);
			if(t<100){
				r->start=1;
				sx=12;
				sy=8;
				sz=8;
			} 
			else if(t<150){
				r->start=2;
				sx=11;
				sy=5;
				sz=9;
			} 
			else if(t<300){
				r->start=3;
				sx=7;
				sy=7;
				sz=7;
			} 
			else if(t<302){
				r->start=1;
				sx=12;
				sy=8;
				sz=8;
				r->abandoned=1;
			}else if(t<303){
				r->start=2;
				sx=11;
				sy=5;
				sz=9;
				r->abandoned=1;
			}else if(t<306){
				r->start=3;
				sx=7;
				sy=7;
				sz=7;
				r->abandoned=1;
			}else
				UNREACHABLE();
			break;
		default:
			sx=sy=sz=0;
			return 0;
		}
		goto L_rotate_village_bastion;

	case Bastion:
		r->rotation=nextInt(&rng,4);
		r->start=nextInt(&rng,4);
		if(mc==MC_1_16_1){ 
			uint8_t tmp=r->start;
			r->start=r->rotation;
			r->rotation=tmp;
		}
		switch(r->start){
		case 0:
			sx=46;
			sy=24;
			sz=46;
			break; 
		case 1:
			sx=30;
			sy=24;
			sz=48;
			break; 
		case 2:
			sx=38;
			sy=48;
			sz=38;
			break; 
		case 3:
			sx=16;
			sy=32;
			sz=32;
			break; 
		}
	L_rotate_village_bastion:
		r->sy=sy;
		if(mc>=MC_1_18){
			switch(r->rotation){ 
			case 0:
				r->x=0;
				r->z=0;
				r->sx=sx;
				r->sz=sz;
				break;
			case 1:
				r->x=1-sz;
				r->z=0;
				r->sx=sz;
				r->sz=sx;
				break;
			case 2:
				r->x=1-sx;
				r->z=1-sz;
				r->sx=sx;
				r->sz=sz;
				break;
			case 3:
				r->x=0;
				r->z=1-sx;
				r->sx=sz;
				r->sz=sx;
				break;
			}
		}else{
			switch(r->rotation){ 
			case 0:
				r->x=0;
				r->z=0;
				r->sx=sx;
				r->sz=sz;
				break;
			case 1:
				r->x=(x<0)-sz;
				r->z=0;
				r->sx=sz;
				r->sz=sx;
				break;
			case 2:
				r->x=(x<0)-sx;
				r->z=(z<0)-sz;
				r->sx=sx;
				r->sz=sz;
				break;
			case 3:
				r->x=0;
				r->z=(z<0)-sx;
				r->sx=sz;
				r->sz=sx;
				break;
			}
		}
		return 1;

	case Ancient_City:
		r->rotation=nextInt(&rng,4);
		r->start=1+nextInt(&rng,3); 
		sx=18;
		sy=31;
		sz=41;
		switch(r->rotation){ 
		case 0:
			x=-(x>0);
			z=-(z>0);
			r->sx=sx;
			r->sz=sz;
			break;
		case 1:
			x=+(x<0)-sz;
			z=-(z>0);
			r->sx=sz;
			r->sz=sx;
			break;
		case 2:
			x=+(x<0)-sx;
			z=+(z<0)-sz;
			r->sx=sx;
			r->sz=sz;
			break;
		case 3:
			x=-(x>0);
			z=+(z<0)-sx;
			r->sx=sz;
			r->sz=sx;
			break;
		}
		
		sx=13;
		sz=20;				 
		switch(r->rotation){ 
		case 0:
			r->x=x-sx;
			r->z=z-sz;
			break; 
		case 1:
			r->x=x+sz;
			r->z=z-sx;
			break; 
		case 2:
			r->x=x+sx;
			r->z=z+sz;
			break; 
		case 3:
			r->x=x-sz;
			r->z=z+sx;
			break; 
		}
		r->y=-27;
		r->sy=sy;
		return 1;

	case Ruined_Portal:
	case Ruined_Portal_N:
		
		
		
		
		
		
		
		
		
		
		{
			int cat=getCategory(mc,biomeID);
			switch(cat){
			case desert:
			case jungle:
			case swamp:
			case ocean:
			case nether_wastes:
				r->biome=cat;
				break;
			}
			if(r->biome==-1){
				switch(biomeID){
				case mangrove_swamp:
					r->biome=swamp;
					break;
				case mountains: 
				case mountain_edge:
				case wooded_mountains:	 
				case gravelly_mountains: 
				case modified_gravelly_mountains:
				case savanna_plateau:
				case shattered_savanna: 
				case shattered_savanna_plateau:
				case badlands:
				case eroded_badlands:
				case wooded_badlands_plateau: 
				case modified_badlands_plateau:
				case modified_wooded_badlands_plateau:
				case snowy_taiga_mountains:
				case taiga_mountains:
				case stony_shore:
				case meadow:
				case frozen_peaks:
				case jagged_peaks:
				case stony_peaks:
				case snowy_slopes:
					r->biome=mountains;
					break;
				}
			}
			if(r->biome==-1)
				r->biome=plains;
			if(r->biome==plains||r->biome==mountains){
				r->underground=nextFloat(&rng)<0.5f;
				if(r->underground)
					r->airpocket=1;
				else
					r->airpocket=nextFloat(&rng)<0.5f;
			}else if(r->biome==jungle){
				r->airpocket=nextFloat(&rng)<0.5f;
			}
		}
		r->giant=nextFloat(&rng)<0.05f;
		if(r->giant){ 
			r->start=1+nextInt(&rng,3);
		}else{ 
			r->start=1+nextInt(&rng,10);
		}
		r->rotation=nextInt(&rng,4);
		r->mirror=nextFloat(&rng)<0.5f;
		return 1;

	case Monument:
		r->x=r->z=-29;
		r->sx=r->sz=58;
		return 1;

	case Igloo:
		if(mc<=MC_1_12){
			setSeed(&rng,getPopulationSeed(mc,seed,(x>>4)-1,(z>>4)-1));
		}
		r->rotation=nextInt(&rng,4);
		r->basement=nextDouble(&rng)<0.5;
		r->size=nextInt(&rng,8)+4;
		sx=7;
		sy=5;
		sz=8;
		r->sy=sy;
		switch(r->rotation){ 
		case 0:
			r->rotation=0;
			r->mirror=0;
			r->sx=sx;
			r->sz=sz;
			break;
		case 1:
			r->rotation=1;
			r->mirror=0;
			r->sx=sz;
			r->sz=sx;
			break;
		case 2:
			r->rotation=0;
			r->mirror=1;
			r->sx=sx;
			r->sz=sz;
			break;
		case 3:
			r->rotation=1;
			r->mirror=1;
			r->sx=sz;
			r->sz=sx;
			break;
		}
		return 1;

	case Desert_Pyramid:
		sx=21;
		sy=15;
		sz=21;
		goto L_rotate_temple;
	case Jungle_Temple:
		sx=12;
		sy=10;
		sz=15;
		goto L_rotate_temple;
	case Swamp_Hut:
		sx=7;
		sy=7;
		sz=9;
	L_rotate_temple:
		r->sy=sy;
		if(mc<=MC_1_19){
			r->sx=sx;
			r->sz=sz;
			return 1;
		}
		switch(
			nextInt(&rng,4)){ 
		case 0:
			r->rotation=0;
			r->mirror=0;
			r->sx=sx;
			r->sz=sz;
			break;
		case 1:
			r->rotation=1;
			r->mirror=0;
			r->sx=sz;
			r->sz=sx;
			break;
		case 2:
			r->rotation=0;
			r->mirror=1;
			r->sx=sx;
			r->sz=sz;
			break;
		case 3:
			r->rotation=1;
			r->mirror=1;
			r->sx=sz;
			r->sz=sx;
			break;
		}
		return 1;

	case Geode:
		if(mc>=MC_1_18){
			StructureConfig sc;
			getStructureConfig(Geode,mc,&sc);
			Xoroshiro xr;
			xSetSeed(&xr,getPopulationSeed(mc,seed,x&~15,z&~15)+sc.salt);
			if(xNextFloat(&xr)>=sc.rarity) 
				return 0;
			r->x=xNextIntJ(&xr,16); 
			r->z=xNextIntJ(&xr,16); 
			r->x-=x&15;				
			r->z-=z&15;
			r->y=xNextIntJ(&xr,1+30+58)-58; 
			r->size=xNextIntJ(&xr,2)+3;		
			xSkipN(&xr,2);
			r->cracked=xNextFloat(&xr)<0.95;
			
			
			r->x+=5;
			r->y+=5;
			r->z+=5;
		}else{
			StructureConfig sc;
			getStructureConfig(Geode,mc,&sc);
			setSeed(&rng,getPopulationSeed(mc,seed,x&~15,z&~15)+sc.salt);
			if(nextFloat(&rng)>=sc.rarity) 
				return 0;
			r->x=nextInt(&rng,16); 
			r->z=nextInt(&rng,16); 
			r->x-=x&15;
			r->z-=z&15;
			r->y=nextInt(&rng,1+46-6)+6; 
			r->size=nextInt(&rng,2)+3;
			skipNextN(&rng,2);
			r->cracked=nextFloat(&rng)<0.95;
			r->x+=5;
			r->y+=5;
			r->z+=5;
		}
		return 1;

	case Trial_Chambers:
		r->y=nextInt(&rng,1+20)+-40; 
		r->rotation=nextInt(&rng,4);
		r->start=nextInt(&rng,2); 
		r->sx=19;
		r->sy=20;
		r->sz=19;
		
		switch(r->rotation){ 
		case 0:
			break;
		case 1:
			r->x=1-r->sz;
			r->z=0;
			break;
		case 2:
			r->x=1-r->sx;
			r->z=1-r->sz;
			break;
		case 3:
			r->x=0;
			r->z=1-r->sx;
			break;
		}
		return 1;

	default:
		return 0;
	}
}

static Piece*addEndCityPiece(PieceEnv*env,Piece*prev,int rot,int px,int py,
							 int pz,int typ){
	static const struct{
		int sx,sy,sz;
		const char*name;
	} info[]={
		{9,3,9,"base_floor"},	   {11,1,11,"base_roof"},
		{4,5,1,"bridge_end"},	   {4,6,7,"bridge_gentle_stairs"},
		{4,5,3,"bridge_piece"},	   {4,6,3,"bridge_steep_stairs"},
		{12,3,12,"fat_tower_base"},{12,7,12,"fat_tower_middle"},
		{16,5,16,"fat_tower_top"}, {11,7,11,"second_floor_1"},
		{11,7,11,"second_floor_2"},{13,1,13,"second_roof"},
		{12,23,28,"ship"},		   {13,7,13,"third_floor_1"},
		{13,7,13,"third_floor_2"}, {15,1,15,"third_roof"},
		{6,6,6,"tower_base"},	   {6,3,6,"tower_floor"}, 
		{6,3,6,"tower_piece"},	   {8,4,8,"tower_top"},
	};

	Piece*p=env->list+*env->n;
	(*env->n)++;
	p->name=info[typ].name;
	p->rot=rot;
	p->depth=0;
	p->type=typ;
	p->next=NULL;

	Pos3 pos={px,py,pz};
	if(prev)
		pos=prev->pos;
	p->bb0=p->bb1=p->pos=pos;
	p->bb1.y+=info[typ].sy;
	switch(rot){
	case 0:
		p->bb1.x+=info[typ].sx;
		p->bb1.z+=info[typ].sz;
		break; 
	case 1:
		p->bb0.x-=info[typ].sz;
		p->bb1.z+=info[typ].sx;
		break; 
	case 2:
		p->bb0.x-=info[typ].sx;
		p->bb0.z-=info[typ].sz;
		break; 
	case 3:
		p->bb1.x+=info[typ].sz;
		p->bb0.z-=info[typ].sx;
		break; 
	default:
		UNREACHABLE();
	}
	if(prev){
		int dx=0,dy=py,dz=0;
		switch(prev->rot){
		case 0:
			dx+=px;
			dz+=pz;
			break; 
		case 1:
			dx-=pz;
			dz+=px;
			break; 
		case 2:
			dx-=px;
			dz-=pz;
			break; 
		case 3:
			dx+=pz;
			dz-=px;
			break; 
		default:
			UNREACHABLE();
		}
		p->pos.x+=dx;
		p->pos.y+=dy;
		p->pos.z+=dz;
		p->bb0.x+=dx;
		p->bb0.y+=dy;
		p->bb0.z+=dz;
		p->bb1.x+=dx;
		p->bb1.y+=dy;
		p->bb1.z+=dz;
	}
	return p;
}

static int genPiecesRecusively(piecefunc_t gen,PieceEnv*env,Piece*current,
							   int depth){
	if(depth>8)
		return 0;
	int i,j,n_local=0;
	PieceEnv env_local=*env;
	env_local.list=env->list+*env->n;
	env_local.n=&n_local;
	if(!gen(&env_local,current,depth))
		return 0;
	int gendepth=next(env->rng,32);
	for(i=0;i<n_local;i++){
		Piece*p=env_local.list+i;
		p->depth=gendepth;
		for(j=0;j<*env->n;j++){ 
			Piece*q=env->list+j;
			if(q->bb1.x>=p->bb0.x&&q->bb0.x<=p->bb1.x&&q->bb1.z>=p->bb0.z&&
			   q->bb0.z<=p->bb1.z&&q->bb1.y>=p->bb0.y&&q->bb0.y<=p->bb1.y){
				if(current->depth!=q->depth)
					return 0;
				break;
			}
		}
	}
	(*env->n)+=n_local;
	return 1;
}

static int genTower(PieceEnv*env,Piece*current,int depth){
	int rot=current->rot;
	int x=3+nextInt(env->rng,2);
	int z=3+nextInt(env->rng,2);
	Piece*base=current;
	base=addEndCityPiece(env,base,rot,x,-3,z,TOWER_BASE);
	base=addEndCityPiece(env,base,rot,0,7,0,TOWER_PIECE);
	Piece*floor=(nextInt(env->rng,3)==0?base:NULL);
	int floorcnt=1+nextInt(env->rng,3);
	int i;
	for(i=0;i<floorcnt;i++){
		base=addEndCityPiece(env,base,rot,0,4,0,TOWER_PIECE);
		if(i<floorcnt-1&&next(env->rng,1))
			floor=base;
	}
	if(floor){
		static const int binfo[][4]={
			{0,1,-1,0}, 
			{1,6,-1,1}, 
			{3,0,-1,5}, 
			{2,5,-1,6}, 
		};
		for(i=0;i<4;i++){
			if(!next(env->rng,1))
				continue;
			int brot=(rot+binfo[i][0])&3;
			Piece*bridge=addEndCityPiece(env,base,brot,binfo[i][1],binfo[i][2],
										 binfo[i][3],BRIDGE_END);
			genPiecesRecusively(genBridge,env,bridge,depth+1);
		}
	}else if(depth!=7){
		return genPiecesRecusively(genFatTower,env,base,depth+1);
	}

	addEndCityPiece(env,base,rot,-1,4,-1,TOWER_TOP);
	return 1;
}

static int genBridge(PieceEnv*env,Piece*current,int depth){
	int rot=current->rot;
	int i,y,floorcnt=1+nextInt(env->rng,4);
	Piece*base=current;
	base=addEndCityPiece(env,base,rot,0,0,-4,BRIDGE_PIECE);
	base->depth=-1;
	for(i=y=0;i<floorcnt;i++){
		if(next(env->rng,1)){
			base=addEndCityPiece(env,base,rot,0,y,-4,BRIDGE_PIECE);
			y=0;
			continue;
		}
		if(next(env->rng,1))
			base=addEndCityPiece(env,base,rot,0,y,-4,BRIDGE_STEEP_STAIRS);
		else
			base=addEndCityPiece(env,base,rot,0,y,-8,BRIDGE_GENTLE_STAIRS);
		y=4;
	}
	if(!*env->ship&&nextInt(env->rng,10-depth)==0){
		int x=-8+nextInt(env->rng,8);
		int z=-70+nextInt(env->rng,10);
		base=addEndCityPiece(env,base,rot,x,y,z,END_SHIP);
		*env->ship=1;
	}else{
		env->y=y+1;
		if(!genPiecesRecusively(genHouseTower,env,base,depth+1))
			return 0;
	}
	base=addEndCityPiece(env,base,(rot+2)&3,4,y,0,BRIDGE_END);
	base->depth=-1;
	return 1;
}

static int genHouseTower(PieceEnv*env,Piece*current,int depth){
	if(depth>8)
		return 0;
	int rot=current->rot;
	Piece*base=current;
	base=addEndCityPiece(env,base,rot,-3,env->y,-11,BASE_FLOOR);
	int size=nextInt(env->rng,3);
	if(size==0){
		addEndCityPiece(env,base,rot,-1,4,-1,BASE_ROOF);
		return 1;
	}
	base=addEndCityPiece(env,base,rot,-1,0,-1,SECOND_FLOOR_2);
	if(size==1){
		base=addEndCityPiece(env,base,rot,-1,8,-1,SECOND_ROOF);
	}else{
		base=addEndCityPiece(env,base,rot,-1,4,-1,THIRD_FLOOR_2);
		base=addEndCityPiece(env,base,rot,-1,8,-1,THIRD_ROOF);
	}
	genPiecesRecusively(genTower,env,base,depth+1);
	return 1;
}

static int genFatTower(PieceEnv*env,Piece*current,int depth){
	int rot=current->rot;
	int i,j;
	Piece*base=current;
	base=addEndCityPiece(env,base,rot,-3,4,-3,FAT_TOWER_BASE);
	base=addEndCityPiece(env,base,rot,0,4,0,FAT_TOWER_MIDDLE);
	static const int binfo[][4]={
		{0,4,-1,0},	 
		{1,12,-1,4}, 
		{3,0,-1,8},	 
		{2,8,-1,12}, 
	};
	for(j=0;j<2&&nextInt(env->rng,3)!=0;j++){
		base=addEndCityPiece(env,base,rot,0,8,0,FAT_TOWER_MIDDLE);
		for(i=0;i<4;i++){
			if(!next(env->rng,1))
				continue;
			int brot=(rot+binfo[i][0])&3;
			Piece*bridge=addEndCityPiece(env,base,brot,binfo[i][1],binfo[i][2],
										 binfo[i][3],BRIDGE_END);
			genPiecesRecusively(genBridge,env,bridge,depth+1);
		}
	}
	addEndCityPiece(env,base,rot,-2,8,-2,FAT_TOWER_TOP);
	return 1;
}

int getEndCityPieces(Piece*list,uint64_t seed,int chunkX,int chunkZ){
	uint64_t rng=chunkGenerateRnd(seed,chunkX,chunkZ);
	int rot=nextInt(&rng,4);
	int ship=0,n=0;
	PieceEnv env;
	memset(&env,0,sizeof(env));
	env.list=list;
	env.n=&n;
	env.rng=&rng;
	env.ship=&ship;
	Piece*base=NULL;
	int x=chunkX*16+8,z=chunkZ*16+8;
	base=addEndCityPiece(&env,base,rot,x,0,z,BASE_FLOOR);
	base=addEndCityPiece(&env,base,rot,-1,0,-1,SECOND_FLOOR_1);
	base=addEndCityPiece(&env,base,rot,-1,4,-1,THIRD_FLOOR_1);
	base=addEndCityPiece(&env,base,rot,-1,8,-1,THIRD_ROOF);
	genPiecesRecusively(genTower,&env,base,1);
	return n;
}

static const struct{
	Pos3 offset,size;
	int skip,repeatable,weight,max;
	const char*name;
} fortress_info[]={
	{{0,0,0},{18,9,18},0,0,0,0,"NeStart"},	
	{{-1,-3,0},{4,9,18},0,1,30,0,"NeBS"},	
	{{-8,-3,0},{18,9,18},0,0,10,4,"NeBCr"}, 
	{{-2,0,0},{6,8,6},0,0,10,4,"NeRC"},		
	{{-2,0,0},{6,10,6},0,0,10,3,"NeSR"},	
	{{-2,0,0},{6,7,8},0,0,5,2,"NeMT"},		
	{{-5,-3,0},{12,13,12},0,0,5,1,"NeCE"},	
	{{-1,0,0},{4,6,4},0,1,25,0,"NeSC"},		
	{{-1,0,0},{4,6,4},0,0,15,5,"NeSCSC"},	
	{{-1,0,0},{4,6,4},1,0,5,10,"NeSCRT"},	
	{{-1,0,0},{4,6,4},1,0,5,10,"NeSCLT"},	
	{{-1,-7,0},{4,13,9},0,1,10,3,"NeCCS"},	
	{{-3,0,0},{8,6,8},0,0,7,2,"NeCTB"},		
	{{-5,-3,0},{12,13,12},0,0,5,2,"NeCSR"}, 
	{{-1,-3,0},{4,9,7},1,0,0,0,"NeBEF"},	
};

static Piece*addFortressPiece(PieceEnv*env,int typ,int x,int y,int z,int depth,
							  int facing,int pending){
	Pos3 pos={x,y,z};
	Pos3 b0=pos,b1=pos;
	Pos3 d0=fortress_info[typ].offset,d1=fortress_info[typ].size;
	b0.y+=d0.y;
	b1.y+=d0.y+d1.y;
	switch(facing){
	case 0: 
		b0.x+=d0.x;
		b0.z+=d0.z-d1.z;
		b1.x+=d0.x+d1.x;
		b1.z+=d0.z;
		break;
	case 1: 
		b0.x+=d0.z;
		b0.z+=d0.x;
		b1.x+=d0.z+d1.z;
		b1.z+=d0.x+d1.x;
		break;
	case 2: 
		b0.x+=d0.x;
		b0.z+=d0.z;
		b1.x+=d0.x+d1.x;
		b1.z+=d0.z+d1.z;
		break;
	case 3: 
		b0.x+=d0.z-d1.z;
		b0.z+=d0.x;
		b1.x+=d0.z;
		b1.z+=d0.x+d1.x;
		break;
	}
	Piece*p=env->list+*env->n;
	p->name=fortress_info[typ].name;
	p->pos=pos;
	p->bb0=b0;
	p->bb1=b1;
	p->rot=facing;
	p->depth=depth;
	p->type=typ;
	p->next=NULL;

	int i,n=*env->n;
	for(i=0;i<n;i++){
		Piece*q=env->list+i;
		if(q->bb1.x>=p->bb0.x&&q->bb0.x<=p->bb1.x&&q->bb1.z>=p->bb0.z&&
		   q->bb0.z<=p->bb1.z&&q->bb1.y>=p->bb0.y&&q->bb0.y<=p->bb1.y){
			return NULL; 
		}
	}
	
	skipNextN(env->rng,fortress_info[typ].skip);
	
	if(pending){
		(*env->n)++;
		env->ntyp[typ]++;
		if(typ!=FORTRESS_END)
			env->typlast=typ;
		Piece*q=env->list;
		while(q->next){
			q=q->next; 
		}
		q->next=p;
	}
	
	
	
	
	return p;
}

static void extendFortress(PieceEnv*env,Piece*p,int offh,int offv,int turn,
						   int corridor){
	int x,y,z,t,i;
	int depth=p->depth+1;
	int facing=p->rot;
	int typ0=corridor?CORRIDOR_STRAIGHT:BRIDGE_STRAIGHT;
	int typ1=typ0+(corridor?7:6);
	int valid=-1;
	int weight_tot=0;

	y=p->bb0.y+offv;

	if(turn==0){ 
		switch(facing){
		case 0:
			x=p->bb0.x+offh;
			z=p->bb0.z-1;
			break;
		case 1:
			x=p->bb1.x+1;
			z=p->bb0.z+offh;
			break;
		case 2:
			x=p->bb0.x+offh;
			z=p->bb1.z+1;
			break;
		case 3:
			x=p->bb0.x-1;
			z=p->bb0.z+offh;
			break;
		default:
			UNREACHABLE();
		}
	}else if(turn==-1){ 
		if(facing&1){
			x=p->bb0.x+offh;
			z=p->bb0.z-1;
			facing=0;
		}else{
			x=p->bb0.x-1;
			z=p->bb0.z+offh;
			facing=3;
		}
	}else if(turn==+1){ 
		if(facing&1){
			x=p->bb0.x+offh,z=p->bb1.z+1;
			facing=2;
		}else{
			x=p->bb1.x+1;
			z=p->bb0.z+offh;
			facing=1;
		}
	}else
		UNREACHABLE();

	if(IABS(x-env->list->bb0.x)>112||IABS(z-env->list->bb0.z)>112)
		goto L_end;

	for(valid=0,t=typ0;t<typ1;t++){
		int max=fortress_info[t].max;
		if(max>0&&env->ntyp[t]>=max)
			continue;
		if(max>0)
			valid=1;
		weight_tot+=fortress_info[t].weight;
	}

	if(valid==0||weight_tot<=0||depth>30)
		goto L_end;

	for(i=0;i<5;i++){
		int n=nextInt(env->rng,weight_tot);
		for(t=typ0;t<typ1;t++){
			int max=fortress_info[t].max;
			if(max>0&&env->ntyp[t]>=max)
				continue;
			n-=fortress_info[t].weight;
			if(n>=0)
				continue;
			if(env->typlast==t&&!fortress_info[t].repeatable)
				break;
			if(addFortressPiece(env,t,x,y,z,depth,facing,1)!=NULL)
				return;
		}
	}

L_end:
	addFortressPiece(env,FORTRESS_END,x,y,z,depth,facing,valid>=0);
}

static void extendFortressPiece(PieceEnv*env,Piece*p){
	if(p->type==BRIDGE_STRAIGHT){
		extendFortress(env,p,1,3,0,0);
	}else if(p->type==BRIDGE_CROSSING||p->type==FORTRESS_START){
		extendFortress(env,p,8,3,0,0);
		extendFortress(env,p,8,3,-1,0);
		extendFortress(env,p,8,3,1,0);
	}else if(p->type==BRIDGE_FORTIFIED_CROSSING){
		extendFortress(env,p,2,0,0,0);
		extendFortress(env,p,2,0,-1,0);
		extendFortress(env,p,2,0,1,0);
	}else if(p->type==BRIDGE_STAIRS){
		extendFortress(env,p,2,6,1,0);
	}else if(p->type==BRIDGE_CORRIDOR_ENTRANCE){
		extendFortress(env,p,5,3,0,1);
	}else if(p->type==CORRIDOR_STRAIGHT){
		extendFortress(env,p,1,0,0,1);
	}else if(p->type==CORRIDOR_CROSSING){
		extendFortress(env,p,1,0,0,1);
		extendFortress(env,p,1,0,-1,1);
		extendFortress(env,p,1,0,1,1);
	}else if(p->type==CORRIDOR_TURN_RIGHT){
		extendFortress(env,p,1,0,1,1);
	}else if(p->type==CORRIDOR_TURN_LEFT){
		extendFortress(env,p,1,0,-1,1);
	}else if(p->type==CORRIDOR_STAIRS){
		extendFortress(env,p,1,0,0,1);
	}else if(p->type==CORRIDOR_T_CROSSING){
		int h=(p->rot==0||p->rot==3)?5:1;
		extendFortress(env,p,h,0,-1,nextInt(env->rng,8)!=0);
		extendFortress(env,p,h,0,1,nextInt(env->rng,8)!=0);
	}else if(p->type==CORRIDOR_NETHER_WART){
		extendFortress(env,p,5,3,0,1);
		extendFortress(env,p,5,11,0,1);
	}
}

int getFortressPieces(Piece*list,int n,int mc,uint64_t seed,int chunkX,
					  int chunkZ){
	uint64_t rng=seed;
	if(mc<=MC_1_15){
		setAttemptSeed(&rng,chunkX,chunkZ);
		nextInt(&rng,3);
		nextInt(&rng,8);
		nextInt(&rng,8);
	}else{
		rng=chunkGenerateRnd(seed,chunkX,chunkZ);
	}

	int count=1;
	PieceEnv env;
	memset(&env,0,sizeof(env));
	env.list=list;
	env.n=&count;
	env.rng=&rng;
	env.ntyp[0]=1;
	env.typlast=0;
	env.nmax=n;
	Piece*p=list;
	Pos3 pos={chunkX*16+2,64,chunkZ*16+2};
	p->name=fortress_info[0].name;
	p->bb0=p->bb1=p->pos=pos;
	p->bb1.x+=fortress_info[0].size.x;
	p->bb1.y+=fortress_info[0].size.y;
	p->bb1.z+=fortress_info[0].size.z;
	p->rot=nextInt(&rng,4);
	p->depth=0;
	p->type=0;
	p->next=NULL;
	extendFortressPiece(&env,p);
	while(list->next){
		Piece*q=list;
		int len=0;
		while(q->next){
			q=q->next;
			len++;
		}
		int i=nextInt(&rng,len);
		for(p=list,q=list->next;i-->0;p=q,q=q->next)
			;
		p->next=q->next;
		q->next=NULL;
		extendFortressPiece(&env,q);
	}
	return count;
}

uint64_t getHouseList(int*out,uint64_t seed,int chunkX,int chunkZ){
	uint64_t rng=chunkGenerateRnd(seed,chunkX,chunkZ);
	skipNextN(&rng,1);

	out[HouseSmall]=nextInt(&rng,4-2+1)+2;
	out[Church]=nextInt(&rng,1-0+1)+0;
	out[Library]=nextInt(&rng,2-0+1)+0;
	out[WoodHut]=nextInt(&rng,5-2+1)+2;
	out[Butcher]=nextInt(&rng,2-0+1)+0;
	out[FarmLarge]=nextInt(&rng,4-1+1)+1;
	out[FarmSmall]=nextInt(&rng,4-2+1)+2;
	out[Blacksmith]=nextInt(&rng,1-0+1)+0;
	out[HouseLarge]=nextInt(&rng,3-0+1)+0;

	return rng;
}

void getFixedEndGateways(int mc,uint64_t seed,Pos src[20]){
	(void)mc;
	static const Pos fixed[20]={
		{96,0},	 {91,29},  {77,56},	 {56,77},  {29,91},
		{-1,96}, {-30,91}, {-57,77}, {-78,56}, {-92,29},
		{-96,-1},{-92,-30},{-78,-57},{-57,-78},{-30,-92},
		{0,-96}, {29,-92}, {56,-78}, {77,-57}, {91,-30},
	};

	uint8_t order[]={19,18,17,16,15,14,13,12,11,10,
					 9, 8, 7, 6, 5, 4, 3, 2, 1, 0};

	int i;
	uint64_t rng=0;
	setSeed(&rng,seed);

	for(i=0;i<20;i++){
		uint8_t j=19-nextInt(&rng,20-i);
		uint8_t tmp=order[i];
		order[i]=order[j];
		order[j]=tmp;
	}

	for(i=0;i<20;i++)
		src[i]=fixed[order[i]];
}

Pos getLinkedGatewayChunk(const EndNoise*en,const SurfaceNoise*sn,uint64_t seed,
						  Pos src,Pos*dst){
	double invr=1.0/sqrt(src.x*src.x+src.z*src.z);
	double dx=src.x*invr;
	double dz=src.z*invr;
	double px=dx*1024;
	double pz=dz*1024;
	dx*=16;
	dz*=16;

	int i;
	Pos c;
	c.x=(int)floor(px)>>4;
	c.z=(int)floor(pz)>>4;

	if(isEndChunkEmpty(en,sn,seed,c.x,
					   c.z)){ 
		for(i=0;i<15;i++){
			int qx=(int)floor(px+=dx)>>4;
			int qz=(int)floor(pz+=dz)>>4;
			if(qx==c.x&&qz==c.z)
				continue;
			c.x=qx;
			c.z=qz;
			if(!isEndChunkEmpty(en,sn,seed,c.x,c.z))
				break;
		}
	}else{ 
		for(i=0;i<15;i++){
			int qx=(int)floor(px-=dx)>>4;
			int qz=(int)floor(pz-=dz)>>4;
			if(isEndChunkEmpty(en,sn,seed,qx,qz))
				break;
			c.x=qx;
			c.z=qz;
		}
	}
	if(dst){
		dst->x=(int)floor(px);
		dst->z=(int)floor(pz);
	}
	return c;
}

Pos getLinkedGatewayPos(const EndNoise*en,const SurfaceNoise*sn,uint64_t seed,
						Pos src){
	float y[33*33]; 
	int ymin=0;
	int i,j;

	Pos dst;
	Pos c=getLinkedGatewayChunk(en,sn,seed,src,&dst);

	if(en->mc>MC_1_16){
		
		
		
		
		dst.x=c.x*16+15;
		dst.z=c.z*16+15;
	}else{
		mapEndSurfaceHeight(y,en,sn,c.x*16,c.z*16,16,16,1,30);
		mapEndIslandHeight(y,en,seed,c.x*16,c.z*16,16,16,1);

		uint64_t d=0;
		for(j=0;j<16;j++){
			for(i=0;i<16;i++){
				int v=(int)y[j*16+i];
				if(v<30)
					continue;
				uint64_t dx=16*c.x+i;
				uint64_t dz=16*c.z+j;
				uint64_t dr=dx*dx+dz*dz+v*v;
				if(dr>d){
					d=dr;
					dst.x=dx;
					dst.z=dz;
				}
			}
		}
		
		
		for(i=0;i<16*16;i++)
			if(y[i]>ymin)
				ymin=(int)floor(y[i]);
	}

	Pos sp={dst.x-16,dst.z-16};
	
	
	memset(y,0,sizeof(float)*33*33);
	mapEndIslandHeight(y,en,seed,sp.x,sp.z,33,33,1);
	for(i=0;i<33*33;i++)
		if(y[i]>ymin)
			ymin=(int)floor(y[i]);

	mapEndSurfaceHeight(y,en,sn,sp.x,sp.z,33,33,1,ymin);
	mapEndIslandHeight(y,en,seed,sp.x,sp.z,33,33,1);

	float v=-1;
	for(i=0;i<33;i++){
		for(j=0;j<33;j++){
			if(y[j*33+i]<=v)
				continue;
			v=y[j*33+i];
			dst.x=sp.x+i;
			dst.z=sp.z+j;
		}
	}

	return dst;
}

#ifdef __cplusplus
}
#endif
