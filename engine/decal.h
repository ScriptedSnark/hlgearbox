// decal.h
#ifndef DECAL_H
#define DECAL_H

#include "cvardef.h"
#include "model.h"
#include "wad.h"
#include "zone.h"

#define	MAX_BASE_DECALS			512
#define	DECAL_NAME_LENGTH		16

#define MAX_DECALS				1024		// MAX decals in world

// Decal flags
#define FDECAL_PERMANENT	0x01		// This decal should not be removed in favor of any new decals
#define FDECAL_REFERENCE	0x02		// This is a decal that's been moved from another level
#define FDECAL_CUSTOM		0x04        // This is a custom clan logo and should not be saved/restored
#define FDECAL_HFLIP		0x08		// Flip horizontal (U/S) axis
#define FDECAL_VFLIP		0x10		// Flip vertical (V/T) axis
#define FDECAL_CLIPTEST		0x20		// Decal needs to be clip-tested
#define FDECAL_NOCLIP		0x40		// Decal is not clipped by containing polygon

typedef struct decal_s
{
	struct decal_s* pnext;			// linked list for each surface
	msurface_t* psurface;		// Surface id for persistence / unlinking
	float			dx;				// Offsets into surface texture (in texture coordinates, so we don't need floats)
	float			dy;
	float			scale;			// Pixel scale
	short			texture;		// Decal texture
	unsigned short	flags;			// Decal flags
	short			entityIndex;	// Entity this is attached to
} decal_t;

typedef struct decallist_s
{
	const char* name;
	short			entityIndex;
	unsigned char	depth;
	unsigned char	flags;
	float			position[3];
} DECALLIST;

typedef struct decalname_s
{
	char name[DECAL_NAME_LENGTH];
	unsigned char ucFlags;
} decalname_t;

typedef struct
{
	char			name[64];
	cache_user_t	cache;
} cachepic_t;

typedef struct cachewad_s cachewad_t;

typedef void (*PFNCACHE)(cachewad_t*, byte*);

typedef struct cachewad_s
{
	char*			name;
	cachepic_t*		cache;
	int				cacheCount;
	int				cacheMax;
	lumpinfo_t*		lumps;
	int				lumpCount;
	int				cacheExtra;
	PFNCACHE		pfnCacheBuild;
} cachewad_t;

#ifdef __cplusplus
extern "C" {
#endif

extern decalname_t			sv_decalnames[2 * MAX_BASE_DECALS];
extern int					sv_decalnamecount;

extern char					decal_names[MAX_BASE_DECALS][DECAL_NAME_LENGTH];

extern int					r_drawdecals;
extern int					r_drawvls;
extern cvar_t				r_decals;
extern cvar_t				gl_polyoffset;

void R_DecalInit( void );
void R_DecalShoot( int textureIndex, int entity, int modelIndex, const float* position, int flags, int localClient );
void R_CustomDecalShoot( texture_t* ptexture, int playernum, int entity, int modelIndex, const float* position, int flags, int localClient );
void R_DecalRemoveAll( int textureIndex );
void R_ClearDecalSurfaces( void );
void R_AddDecalSurface( msurface_t* surface );
void R_DrawDecals( void );
int DecalListCreate( DECALLIST* pList, int localClient );

void Draw_InitDecals( void );
void Draw_ReloadDecals( void );
void Draw_DecalSetName( int decal, char* name );
int Draw_DecalIndex( int id );
int Draw_DecalCount( void );
int Draw_DecalSize( int number );
const char* Draw_DecalName( int number );
texture_t* Draw_DecalTexture( int index );
int Draw_CacheByIndex( cachewad_t* wad, int nIndex, int playernum );
int Draw_DecalIndexFromName( const char* name );
texture_t* Draw_CacheGet( int index );
int Draw_CacheIndex( cachewad_t* wad, char* path );
texture_t* Draw_CacheReload( int index, char* clean );

int Draw_InitGameDecals( void );
void Draw_GameDecalSetName( int decal, const char* name );
int Draw_GameDecalIndex( int id );
int Draw_GameDecalSize( int number );
texture_t* Draw_GameDecalTexture( int index );
int Draw_GameDecalIndexFromName( const char* name );

int Draw_UploadDecal( texture_t* tex, const unsigned char* data, int length );
const char* Draw_DecalBloodName( const char* name, char* tmp );

#ifdef __cplusplus
}
#endif

#endif // DECAL_H
