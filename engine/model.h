// model.h
#ifndef MODEL_H
#define MODEL_H

#include "zone.h"

/*

*/

#define MAX_MODELS			512
#define MAX_MODEL_NAME		64
#define MAX_MAP_HULLS		4

#define CONTENTS_CURRENT_0		(-9)
#define CONTENTS_CURRENT_90		(-10)
#define CONTENTS_CURRENT_180	(-11)
#define CONTENTS_CURRENT_270	(-12)
#define CONTENTS_CURRENT_UP		(-13)
#define CONTENTS_CURRENT_DOWN	(-14)
#define CONTENTS_TRANSLUCENT	(-15)

/*
==============================================================================

BRUSH MODELS

==============================================================================
*/

//
// in memory representation
//
typedef struct mvertex_s
{
	float		position[4];
} mvertex_t;

// plane_t structure
typedef struct mplane_s
{
	float	normal[3];		// surface normal
	float	dist;			// closest appoach to origin
	unsigned char	type;		// for texture axis selection and fast side tests
	unsigned char	signbits;	// signx + signy<<1 + signz<<1
	unsigned char	pad[2];
} mplane_t;

struct msurface_s;
struct decal_s;

typedef struct texture_s
{
	unsigned char*	pixels;
	unsigned char*	palette;
	unsigned short	width, height;
	unsigned short	texturewidth, textureheight;	// size of the image
	char		name[16];
	unsigned char	flags[3];
	unsigned char	mipmaps;
	int			gl_texturenum;
	struct msurface_s*	texturechain;	// for gl_texsort drawing
	int			anim_total;				// total tenths in sequence ( 0 = no)
	int			anim_min, anim_max;		// time for this frame min <=time< max
	struct texture_s*	anim_next;		// in the animation sequence
	struct texture_s*	alternate_anims;	// bmodels in frame 1 use these
} texture_t;

#define SURF_PLANEBACK			2
#define SURF_DRAWSKY			4
#define SURF_DRAWTURB			0x10
#define SURF_DRAWTILED			0x20
#define SURF_DRAWBACKGROUND		0x40
#define SURF_UNDERWATER			0x80

typedef struct medge_s
{
	unsigned short	v[2];
} medge_t;

struct glpoly_s
{
	struct glpoly_s*	next;
	struct glpoly_s*	chain;
	int			numverts;
	int			flags;			// for SURF_UNDERWATER
	float		verts[];		// variable sized
};

typedef struct msurface_s
{
	float		vecs[2][4];		// [s/t] unit vectors in world space.
								// [i][3] is the s/t offset relative to the origin.
								// s or t = dot(3Dpoint,vecs[i])+vecs[i][3]
	unsigned short	side;
	unsigned short	flags;		// see SURF_ #defines
	texture_t*	texture;
	unsigned char*	samples;	// [numstyles*surfsize]
	mplane_t*	plane;			// pointer to shared plane
	int			visframe;		// should be drawn when node is crossed

	int			firstedge;	// look up in model->surfedges[], negative numbers
	int			numedges;	// are backwards edges

	float		mipadjust;		// ?? mipmap limits for very small surfaces

	short		texturemins[2]; // smallest s/t position on the surface.
	short		extents[2];		// ?? s/t texture size, 1..256 for all non-sky surfaces

	struct glpoly_s*	drawpolys;	// multiple if warped
	int			drawdata;

// lighting info
	int			lightmaptexturenum;
	int			light_s, light_t;	// gl lightmap coordinates

	int			dlightframe;	// last frame the surface was checked by an animated light
	int			dlightbits;		// dynamically generated. Indicates if the surface illumination
								// is modified by an animated light.

	unsigned char	styles[4];	// index into d_lightstylevalue[] for animated lights
								// no one surface can be effected by more than 4
								// animated lights.
	int			cached_light[4];	// values currently used in lightmap
	int			cached_dlight;		// true if dynamic light in cache
	struct decal_s*	pdecals;
	void*		polys;
	unsigned char	pad[12];
} msurface_t;

typedef struct mnode_s
{
// common with leaf
	int			contents;		// 0, to differentiate from leafs
	struct mnode_s*	parent;
	int			visframe;		// node needs to be traversed if current

// node specific
	mplane_t*	plane;

	float		mins[4];		// for bounding box culling
	float		maxs[4];

	struct mnode_s*	children[2];

	unsigned short		firstsurface;
	unsigned short		numsurfaces;
	unsigned char		pad[4];
} mnode_t;

typedef struct mleaf_s
{
// common with node
	int			contents;		// wil be a negative contents number
	struct mnode_s*	parent;
	int			visframe;		// node needs to be traversed if current

// leaf specific
	struct efrag_s*	efrags;

	float		mins[4];		// for bounding box culling
	float		maxs[4];

	unsigned char*	compressed_vis;

	struct msurface_s**	firstmarksurface;
	int			nummarksurfaces;
	unsigned char	ambient_sound_level[4];
} mleaf_t;

typedef struct dclipnode_s
{
	int			planenum;
	short		children[2];	// negative numbers are contents
} dclipnode_t;

typedef struct hull_s
{
	dclipnode_t*	clipnodes;
	mplane_t*		planes;
	int				firstclipnode;
	int				lastclipnode;
	float			clip_mins[3];
	float			clip_maxs[3];
} hull_t;

typedef struct dmodel_s
{
	float		mins[4], maxs[4];
	float		origin[4];
	int			headnode[MAX_MAP_HULLS];
	int			visleafs;		// not including the solid leaf 0
	int			firstface, numfaces;
	int			pad;
} dmodel_t;

/*
==============================================================================

SPRITE MODELS

==============================================================================
*/

typedef struct mspriteframe_s
{
	unsigned char	header[19];
	unsigned char	mipmaps;
	unsigned char	reserved[4];
	unsigned short	texturewidth;		// size of the image
	unsigned short	textureheight;
	unsigned short	width;
	unsigned short	height;
} mspriteframe_t;

typedef struct mspriteframedesc_s
{
	unsigned int	texture;
	mspriteframe_t*	frame;
} mspriteframedesc_t;

typedef struct msprite_s
{
	unsigned int	ident;
	unsigned char	type;
	unsigned char	reserved;
	unsigned char	flags;
	unsigned char	numframes;
	mspriteframedesc_t	frames[1];
} msprite_t;

//===================================================================

//
// Whole model
//

typedef enum
{
	mod_brush,
	mod_sprite,
	mod_alias,
	mod_studio
} modtype_t;

// values for model_t's needload
#define NL_PRESENT		0
#define NL_NEEDS_LOADED	1
#define NL_UNREFERENCED	2

typedef struct model_s
{
	char		name[MAX_MODEL_NAME];
	int			needload;		// bmodels and sprites don't cache normally

	modtype_t	type;
	int			numframes;
	int			synctype;

//
// volume occupied by the model
//
	float		mins[4], maxs[4];
	float		radius;
	unsigned char	brushdata[12];

	int			flags;

//
// brush model
//
	int			firstmodelsurface, nummodelsurfaces;

	int			numsubmodels;
	dmodel_t*	submodels;

	int			numplanes;
	mplane_t*	planes;

	int			numleafs;		// number of visible leafs, not counting 0
	mleaf_t*	leafs;

	int			numvertexes;
	mvertex_t*	vertexes;

	int			numedges;
	medge_t*	edges;

	int			numnodes;
	mnode_t*	nodes;

	int			numsurfaces;
	msurface_t*	surfaces;

	int			numsurfedges;
	int*		surfedges;

	int			numclipnodes;
	dclipnode_t*	clipnodes;

	int			nummarksurfaces;
	msurface_t**	marksurfaces;

	hull_t		hulls[MAX_MAP_HULLS];

	int			numtextures;
	texture_t*	textures;

	unsigned char*	visdata;
	unsigned char*	lightdata;
	char*		entities;
	struct model_s*	texmodel;

//
// additional model data
//
	cache_user_t	cache;		// only access through Mod_Extradata

	int			loadgroup;
} model_t;

//============================================================================

#ifdef __cplusplus
extern "C" {
#endif

void	Mod_Init( void );
void	Mod_InitGame( void );
void	Mod_InitLevel( void );
void	Mod_AddGlobalModel( const char* name, void* data );
void	Mod_AddGameModel( const char* name, void* data );
#if HLGBX_PS2SDK_OSS
void	Mod_ReloadGlobalModels( void );
#endif
void	Mod_ClearGameModels( void );

void	Mod_ClearAll( void );
model_t* Mod_ForName( const char* name, int crash );
model_t* Mod_FindName( const char* name );
void*	Mod_Extradata( model_t* mod );	// handles caching
void	Mod_MarkClient( model_t* pModel );
void	Mod_UnloadSpriteTextures( model_t* mod );

mleaf_t* Mod_PointInLeaf( const float* p, const model_t* model );

model_t* Mod_LoadModel( model_t* mod, int crash );
void	Mod_LoadBrushModel( model_t* mod );

int		ModelFrameCount( model_t* model );

void	R_ClearPlayerModels( void );
void	R_PrecacheStudioSeqGroup( model_t* model, int group );
mspriteframedesc_t* R_GetSpriteFrame( msprite_t* sprite, int frame );

#ifdef __cplusplus
}
#endif

#endif // MODEL_H
