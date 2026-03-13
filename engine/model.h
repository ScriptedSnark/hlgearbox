#ifndef MODEL_H
#define MODEL_H

#include "zone.h"

#define MAX_MODELS 512
#define MAX_MAP_HULLS 4
#define CONTENTS_CURRENT_0 (-9)
#define CONTENTS_CURRENT_90 (-10)
#define CONTENTS_CURRENT_180 (-11)
#define CONTENTS_CURRENT_270 (-12)
#define CONTENTS_CURRENT_UP (-13)
#define CONTENTS_CURRENT_DOWN (-14)
#define CONTENTS_TRANSLUCENT (-15)

typedef enum
{
	mod_brush,
	mod_sprite,
	mod_alias,
	mod_studio
} modtype_t;

typedef struct mplane_s
{
	float normal[3];
	float dist;
	unsigned char type;
	unsigned char signbits;
	unsigned char pad[2];
} mplane_t;

typedef struct dclipnode_s
{
	int planenum;
	short children[2];
} dclipnode_t;

typedef struct hull_s
{
	dclipnode_t *clipnodes;
	mplane_t *planes;
	int firstclipnode;
	int lastclipnode;
	float clip_mins[3];
	float clip_maxs[3];
} hull_t;

typedef struct mnode_s
{
	int contents;
	struct mnode_s *parent;
	int visframe;
	mplane_t *plane;
	float mins[4];
	float maxs[4];
	struct mnode_s *children[2];
	unsigned short firstsurface;
	unsigned short numsurfaces;
	unsigned char pad[4];
} mnode_t;

typedef struct mleaf_s
{
	int contents;
	mnode_t *parent;
	int visframe;
	struct efrag_s *efrags;
	float mins[4];
	float maxs[4];
	unsigned char *compressed_vis;
	struct msurface_s **firstmarksurface;
	int nummarksurfaces;
	unsigned char ambient_sound_level[4];
} mleaf_t;

typedef struct model_s
{
	char name[64];
	int needload;
	modtype_t type;
	int numframes;
	int synctype;
	float mins[4];
	float maxs[4];
	unsigned char brushdata[16];
	int flags;
	unsigned char submodeldata[24];
	int numleafs;
	mleaf_t *leafs;
	unsigned char vertexdata[16];
	int numnodes;
	mnode_t *nodes;
	unsigned char surfacedata[32];
	hull_t hulls[MAX_MAP_HULLS];
	unsigned char texturedata[24];
	cache_user_t cache;
	int loadgroup;
} model_t;

typedef struct mspriteframe_s
{
	unsigned char header[19];
	unsigned char mipmaps;
	unsigned char reserved[4];
	unsigned short texturewidth;
	unsigned short textureheight;
	unsigned short width;
	unsigned short height;
} mspriteframe_t;

typedef struct mspriteframedesc_s
{
	unsigned int texture;
	mspriteframe_t *frame;
} mspriteframedesc_t;

typedef struct msprite_s
{
	unsigned int ident;
	unsigned char type;
	unsigned char reserved;
	unsigned char flags;
	unsigned char numframes;
	mspriteframedesc_t frames[1];
} msprite_t;

#ifdef __cplusplus
extern "C" {
#endif

void Mod_Init( void );
void Mod_InitGame( void );
void Mod_InitLevel( void );
void Mod_AddGlobalModel( const char *name, void *data );
void Mod_AddGameModel( const char *name, void *data );
void Mod_ClearAll( void );
void Mod_ClearGameModels( void );
void Mod_MarkClient( model_t *model );
model_t *Mod_FindName( const char *name );
model_t *Mod_LoadModel( model_t *model, int crash );
model_t *Mod_ForName( const char *name, int crash );
void *Mod_Extradata( model_t *model );
int ModelFrameCount( model_t *model );
mspriteframedesc_t *R_GetSpriteFrame( msprite_t *sprite, int frame );

#ifdef __cplusplus
}
#endif

#endif
