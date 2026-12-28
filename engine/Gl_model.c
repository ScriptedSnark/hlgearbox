// gl_model.c -- model loading and caching

// models are the only shared resource between a client and server running
// on the same machine.

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef float vec3_t[3];
#include "const.h"
#include "common.h"
#include "console.h"
#include "gl_tex.h"
#include "host.h"
#include "mathlib.h"
#include "model.h"
#include "r_studio.h"
#include "studio.h"
#include "StreamZip.h"
#include "sys.h"
#include "zone.h"
#include "../Gbx/Jade/Memory.h"

#define IDSPZHEADER			(('Z'<<24)+('A'<<16)+('P'<<8)+'S') // "SPAZ"

#define SPZ_RELOCATED		1
#define SPZ_PALETTE_SIZE	1024

#define STUDIO_PALETTED		2
#define STUDIO_RGBA			5
#define STUDIO_PALETTE_SIZE	1024

// loadgroup
enum
{
	MOD_GLOBAL,
	MOD_GAME,
	MOD_LEVEL
};

model_t* loadmodel;

void Mod_LoadSpriteModel( model_t* mod, void* buffer );
void Mod_LoadStudioModel( model_t* mod, void* buffer );
void Mod_StudioCacheCallback( cache_user_t* cache, int action );
int Mod_ValidSpriteFile( msprite_t* psprite, int length );

model_t* mod_known;
int		mod_numknown;

model_t* mod_global;
model_t* mod_game;
model_t* mod_level;
int		mod_numglobal;
int		mod_numgame;
int		mod_numlevel;

/*
===============
Mod_Init
===============
*/
void Mod_Init( void )
{
	mod_known = (model_t*)malloc(MAX_MODELS * sizeof(model_t));
	memset(mod_known, 0, MAX_MODELS * sizeof(model_t));
	mod_numknown = 0;

	mod_global = mod_known;
	mod_game = NULL;
	mod_level = NULL;
	mod_numglobal = 0;
	mod_numgame = 0;
	mod_numlevel = 0;
}

/*
===============
Mod_InitGame
===============
*/
void Mod_InitGame( void )
{
	mod_game = &mod_global[mod_numglobal];
}

/*
===============
Mod_InitLevel
===============
*/
void Mod_InitLevel( void )
{
	mod_level = &mod_game[mod_numgame];
}

/*
===============
Mod_Extradata

Caches the data if needed
===============
*/
void* Mod_Extradata( model_t* mod )
{
	void* r;

	if (mod->loadgroup != MOD_LEVEL)
		return mod->cache.data;

	r = Cache_Check(&mod->cache);
	if (r)
		return r;

	Mod_LoadModel(mod, TRUE);

	if (!mod->cache.data)
		Sys_Error("Mod_Extradata: caching failed");
	return mod->cache.data;
}

/*
===============
Mod_PointInLeaf
===============
*/
mleaf_t* Mod_PointInLeaf( const vec_t* p, const model_t* model )
{
	mnode_t* node;
	float		d;
	mplane_t* plane;

	if (!model || !model->nodes)
	{
		Sys_Error("Mod_PointInLeaf: bad model");
		return NULL;
	}

	node = model->nodes;
	while (1)
	{
		if (node->contents < 0)
			return (mleaf_t*)node;
		plane = node->plane;
		d = DotProduct(p, plane->normal) - plane->dist;
		if (d > 0)
			node = node->children[0];
		else
			node = node->children[1];
	}

	return NULL;	// never reached
}

/*
===================
Mod_ClearAll
===================
*/
void Mod_ClearAll( void )
{
	int		i, j;
	model_t* mod;
	msprite_t* psprite;

	for (i = 0, mod = mod_level; i < mod_numlevel; i++, mod++)
	{
		if (mod->type == mod_sprite && mod->needload == NL_PRESENT)
		{
			mod->needload = NL_NEEDS_LOADED;

			psprite = (msprite_t*)mod->cache.data;
			if (psprite)
			{
				for (j = 0; j < psprite->numframes; j++)
				{
					GL_FreeTexture(psprite->frames[j].texture);
					psprite->frames[j].texture = 0;
				}
			}
		}

		if (mod->type != mod_alias && mod->needload != (NL_NEEDS_LOADED | NL_UNREFERENCED))
			mod->needload = NL_NEEDS_LOADED;
	}

#if HLGBX_FIXES
	for (i = 0, mod = mod_known; i < mod_numknown; i++, mod++)
	{
		if (mod->type == mod_studio)
			mod->texmodel = NULL;
	}

	R_ClearPlayerModels();
#endif
}

/*
===================
Mod_ClearGameModels
===================
*/
void Mod_ClearGameModels( void )
{
	int		i;
	model_t* mod;

	for (i = 0, mod = mod_level; i < mod_numlevel; i++, mod++)
	{
		if (mod->type == mod_studio && Cache_Check(&mod->cache))
			Cache_Free(&mod->cache);
	}

	if (mod_numgame)
		memset(mod_game, 0, mod_numgame * sizeof(model_t));
	if (mod_numlevel)
		memset(mod_level, 0, mod_numlevel * sizeof(model_t));

	mod_numknown = mod_numglobal;
	mod_numgame = 0;
	mod_numlevel = 0;
	mod_level = NULL;
}

/*
==================
Mod_AllocModel
==================
*/
model_t* Mod_AllocModel( model_t* list, int* count, const char* name, int loadgroup )
{
	model_t* mod;

	if (!list || !name || Q_strlen(name) >= MAX_MODEL_NAME)
		return NULL;

#if HLGBX_FIXES
	if (mod_numknown >= MAX_MODELS)
	{
		Sys_Error("mod_numknown == MAX_MODELS");
		return NULL;
	}
#endif

	mod = &list[*count];
	(*count)++;
	mod_numknown++;

	memset(mod, 0, sizeof(model_t));
	strcpy(mod->name, name);
	mod->loadgroup = loadgroup;

	return mod;
}

#if HLGBX_FIXES
/*
==================
Mod_ReuseModel
==================
*/
model_t* Mod_ReuseModel( const char* name )
{
	int		i;
	model_t* mod;
	model_t* avail;

	if (Q_strlen(name) >= MAX_MODEL_NAME)
		return NULL;

	avail = NULL;

	for (i = 0, mod = mod_level; i < mod_numlevel; i++, mod++)
	{
		if (mod->needload != NL_NEEDS_LOADED)
			continue;

		if (!avail || (avail->type == mod_studio && mod->type != mod_studio))
			avail = mod;
	}

	if (!avail)
		return NULL;

	if (avail->type == mod_studio && Cache_Check(&avail->cache))
		Cache_Free(&avail->cache);

	memset(avail, 0, sizeof(model_t));
	strcpy(avail->name, name);
	avail->loadgroup = MOD_LEVEL;

	return avail;
}
#endif

/*
==================
Mod_FindName

==================
*/
model_t* Mod_FindName( const char* name )
{
	int		i;
	model_t* mod;

	if (!name)
		return NULL;

//
// search the currently loaded models
//
	for (i = 0, mod = mod_known; i < mod_numknown; i++, mod++)
	{
		if (!strcasecmp(mod->name, name))
			break;
	}

	if (i == mod_numknown)
	{
		mod = NULL;
#if HLGBX_FIXES
		if (mod_numknown >= MAX_MODELS)
			mod = Mod_ReuseModel(name);
#endif
		if (!mod)
			mod = Mod_AllocModel(mod_level, &mod_numlevel, name, MOD_LEVEL);
		if (mod)
			mod->needload = NL_NEEDS_LOADED;
	}

	return mod;
}

/*
==================
Mod_LoadModel

Loads a model into the cache
==================
*/
model_t* Mod_LoadModel( model_t* mod, int crash )
{
	void* buf;
	int		length;

	if (!mod)
		return NULL;

	if (strstr(mod->name, ".bs2"))
	{
		if (mod->needload)
		{
			loadmodel = mod;
			Mod_LoadBrushModel(mod);
		}
		return mod;
	}

	if (mod->type == mod_alias || mod->type == mod_studio)
	{
		if (mod->loadgroup != MOD_LEVEL)
			return mod;

		if (Cache_Check(&mod->cache))
		{
			mod->needload = NL_PRESENT;
			return mod;
		}
	}
	else
	{
		if (mod->needload == NL_PRESENT || mod->needload == (NL_NEEDS_LOADED | NL_UNREFERENCED))
			return mod;		// not cached at all
	}

	if (developer.value > 1)
		Con_DPrintf("loading %s\n", mod->name);

//
// fill it in
//

// call the apropriate loader
	mod->needload = NL_PRESENT;

	if (strstr(mod->name, ".dol"))
	{
		buf = COM_LoadCacheFile(mod->name, &mod->cache, Mod_StudioCacheCallback);
		if (buf)
			Mod_LoadStudioModel(mod, buf);

		if (!mod->cache.data)
		{
			mod->needload = NL_NEEDS_LOADED;
#if HLGBX_FIXES
			if (crash)
				Sys_Error("Mod_NumForName: %s not found", mod->name);
#endif
			return NULL;
		}
	}
	else if (strstr(mod->name, ".spz"))
	{
		length = 0;
		buf = COM_LoadFile(mod->name, 1, &length);
		if (!Mod_ValidSpriteFile((msprite_t*)buf, length))
		{
			mod->needload = NL_NEEDS_LOADED;
#if HLGBX_FIXES
			if (crash)
				Sys_Error("Mod_NumForName: %s not found", mod->name);
#endif
			return NULL;
		}

		Mod_LoadSpriteModel(mod, buf);
	}

	return mod;
}

/*
==================
Mod_PreloadModel
==================
*/
void Mod_PreloadModel( model_t* mod, void* buffer )
{
	if (!mod || !buffer)
		return;

	switch (*(unsigned*)buffer)
	{
	case IDSPZHEADER:
		Mod_LoadSpriteModel(mod, buffer);
		break;

	case IDSTUDIOHEADER:
		Mod_LoadStudioModel(mod, buffer);
		break;
	}
}

/*
==================
Mod_AddGlobalModel
==================
*/
void Mod_AddGlobalModel( const char* name, void* data )
{
	Mod_PreloadModel(Mod_AllocModel(mod_global, &mod_numglobal, name, MOD_GLOBAL), data);
}

#if HLGBX_PS2SDK_OSS
/*
===================
Mod_ReloadGlobalModels
===================
*/
void Mod_ReloadGlobalModels( void )
{
	int		i;
	model_t* mod;

	for (i = 0, mod = mod_global; i < mod_numglobal; i++, mod++)
	{
		if (mod->type == mod_sprite && mod->cache.data)
			Mod_LoadSpriteModel(mod, mod->cache.data);
	}
}
#endif

/*
==================
Mod_AddGameModel
==================
*/
void Mod_AddGameModel( const char* name, void* data )
{
	Mod_PreloadModel(Mod_AllocModel(mod_game, &mod_numgame, name, MOD_GAME), data);
}

/*
==================
Mod_ForName

Loads in a model for the given name
==================
*/
model_t* Mod_ForName( const char* name, int crash )
{
	model_t* mod;

	mod = Mod_FindName(name);

	return Mod_LoadModel(mod, crash);
}

/*
==================
Mod_MarkClient
==================
*/
void Mod_MarkClient( model_t* pModel )
{
	pModel->needload = (NL_NEEDS_LOADED | NL_UNREFERENCED);
}

/*
==================
ModelFrameCount
==================
*/
int ModelFrameCount( model_t* model )
{
	int count;

	count = 1;

	if (model)
	{
		if (model->type == mod_sprite)
		{
			msprite_t* psprite;

			psprite = (msprite_t*)model->cache.data;
			count = psprite->numframes;
		}
		else if (model->type == mod_studio)
		{
			count = R_StudioBodyVariations(model);
		}

		if (count < 1)
			count = 1;
	}

	return count;
}

/*
===============================================================================

					BRUSHMODEL LOADING

===============================================================================
*/

#define BS2_VERSION		40

// .bs2 lumps
enum
{
	BS2_PLANES,
	BS2_NODES,
	BS2_LEAFS,
	BS2_EDGES,
	BS2_SURFEDGES,
	BS2_VERTEXES,
	BS2_POINTCLIPNODES,
	BS2_CLIPNODES,
	BS2_MODELS,
	BS2_SURFACES,
	BS2_MARKSURFACES,
	BS2_VISIBILITY,
	BS2_LIGHTING,
	BS2_TEXTURES,
	BS2_ENTITIES,
	BS2_POLYS,
	BS2_LUMPS
};

typedef struct
{
	int			version;
	int			offset[BS2_LUMPS];
	int			length[BS2_LUMPS];
	int			count[BS2_LUMPS];
} bs2header_t;

typedef struct
{
	int			contents;
	int			parent;
	int			visframe;
	int			plane;
	float		mins[4], maxs[4];
	int			children[2];
	unsigned short	firstsurface;
	unsigned short	numsurfaces;
	byte		pad[4];
} bs2node_t;

typedef struct
{
	int			contents;
	int			parent;
	int			visframe;
	int			efrags;
	float		mins[4], maxs[4];
	int			compressed_vis;
	int			firstmarksurface;
	int			nummarksurfaces;
	byte		ambient_sound_level[4];
} bs2leaf_t;

typedef struct
{
	float		vecs[2][4];
	unsigned short	side;
	unsigned short	flags;
	int			texture;
	int			samples;
	int			plane;
	int			visframe;
	int			firstedge;
	int			numedges;
	float		mipadjust;
	short		texturemins[2];
	short		extents[2];
	int			drawpolys;
	int			drawdata;
	int			lightmaptexturenum;
	int			light_s, light_t;
	int			dlightframe;
	int			dlightbits;
	byte		styles[4];
	int			cached_light[4];
	int			cached_dlight;
	int			pdecals;
	int			polys;
	byte		pad[12];
} bs2surface_t;

typedef struct
{
	int			pixels;
	int			palette;
	unsigned short	width, height;
	unsigned short	texturewidth, textureheight;
	char		name[16];
	byte		flags[3];
	byte		mipmaps;
	int			gl_texturenum;
	int			texturechain;
	int			anim_total;
	int			anim_min, anim_max;
	int			anim_next;
	int			alternate_anims;
} bs2texture_t;

byte* mod_base;

/*
===============
Mod_ValidBrushData
===============
*/
int Mod_ValidBrushData( const bs2header_t* header, int length )
{
	int		i;

	int		stride[BS2_LUMPS] =
	{
		sizeof(mplane_t), sizeof(bs2node_t), sizeof(bs2leaf_t), sizeof(medge_t),
		sizeof(int), sizeof(mvertex_t), sizeof(dclipnode_t), sizeof(dclipnode_t),
		sizeof(dmodel_t), sizeof(bs2surface_t), sizeof(int),
		0, 0, sizeof(bs2texture_t), 0, 0
	};

	if (length < (int)sizeof(bs2header_t) || header->version != BS2_VERSION)
		return FALSE;

	for (i = 0; i < BS2_LUMPS; i++)
	{
		if (header->offset[i] < (int)sizeof(bs2header_t) || header->offset[i] > length || (header->offset[i] & 3))
			return FALSE;

		if (header->length[i] < 0 || header->length[i] > length - header->offset[i] || header->count[i] < 0)
			return FALSE;

		if (stride[i] && header->count[i] > header->length[i] / stride[i])
			return FALSE;
	}

	if (!header->count[BS2_MODELS] || !header->count[BS2_NODES] || !header->count[BS2_LEAFS])
		return FALSE;

	if (header->count[BS2_NODES] != header->count[BS2_POINTCLIPNODES])
		return FALSE;

	return memchr((const char*)header + header->offset[BS2_ENTITIES], 0, header->length[BS2_ENTITIES]) != NULL;
}

/*
================
Mod_Print
================
*/
void Mod_Print( void )
{
	int		i;
	model_t* mod;

	Con_Printf("Cached models:\n");
	for (i = 0, mod = mod_known; i < mod_numknown; i++, mod++)
		Con_Printf("%8p : %s\n", mod->cache.data, mod->name);
}

/*
===============
Mod_ValidLumpPointer
===============
*/
int Mod_ValidLumpPointer( const bs2header_t* header, const void* pointer, int lump )
{
	const byte* start;

	if (!pointer)
		return TRUE;

	switch (lump)
	{
	case BS2_VISIBILITY:
	case BS2_LIGHTING:
	case BS2_POLYS:
		start = (const byte*)header + header->offset[lump];
		return (const byte*)pointer >= start && (const byte*)pointer < start + header->length[lump];

	case BS2_PLANES:
	case BS2_NODES:
	case BS2_LEAFS:
	case BS2_EDGES:
	case BS2_SURFEDGES:
	case BS2_VERTEXES:
	case BS2_POINTCLIPNODES:
	case BS2_CLIPNODES:
	case BS2_MODELS:
	case BS2_SURFACES:
	case BS2_MARKSURFACES:
	case BS2_TEXTURES:
	case BS2_ENTITIES:
		start = (const byte*)header + header->offset[lump];
		if ((const byte*)pointer < start || (const byte*)pointer >= start + header->length[lump])
			return FALSE;

		return (((const byte*)pointer - (const byte*)header) & 3) == 0;
	}

	return FALSE;
}

/*
===============
Mod_BrushArray
===============
*/
void* Mod_BrushArray( const bs2header_t* header, int lump, int size, int stride )
{
	if (size == stride)
		return mod_base + header->offset[lump];

	return Hunk_AllocName(header->count[lump] * size, "brush model");
}

/*
===============
Mod_BrushIndex
===============
*/
int Mod_BrushIndex( const bs2header_t* header, int lump, int offset, int stride )
{
	int		index;

	if (offset < header->offset[lump])
		return -1;

	offset -= header->offset[lump];
	index = offset / stride;
	if (index >= header->count[lump] || offset % stride)
		return -1;

	return index;
}

/*
===============
Mod_BrushData
===============
*/
byte* Mod_BrushData( const bs2header_t* header, int lump, int offset )
{
	if (offset < header->offset[lump] || offset - header->offset[lump] >= header->length[lump])
		return NULL;

	return mod_base + offset;
}

/*
===============
Mod_LoadTextures
===============
*/
int Mod_LoadTextures( const bs2header_t* header, model_t* mod )
{
	int				i, index;
	const bs2texture_t* textures;
	bs2texture_t	in;
	texture_t* out;

	textures = (const bs2texture_t*)(mod_base + header->offset[BS2_TEXTURES]);
	out = mod->textures;

	for (i = 0; i < mod->numtextures; i++, out++)
	{
		memcpy(&in, &textures[i], sizeof(in));

		out->pixels = Mod_BrushData(header, BS2_TEXTURES, in.pixels);
		out->palette = Mod_BrushData(header, BS2_TEXTURES, in.palette);
		if (!out->pixels || !out->palette)
			return FALSE;

		index = Mod_BrushIndex(header, BS2_TEXTURES, in.anim_next, sizeof(bs2texture_t));
		if (index < 0 && in.anim_next != -1)
			return FALSE;
		out->anim_next = index < 0 ? NULL : mod->textures + index;

		index = Mod_BrushIndex(header, BS2_TEXTURES, in.alternate_anims, sizeof(bs2texture_t));
		if (index < 0 && in.alternate_anims != -1)
			return FALSE;
		out->alternate_anims = index < 0 ? NULL : mod->textures + index;

		out->width = in.width;
		out->height = in.height;
		out->texturewidth = in.texturewidth;
		out->textureheight = in.textureheight;
		memcpy(out->name, in.name, sizeof(out->name));
		memcpy(out->flags, in.flags, sizeof(out->flags));
		out->mipmaps = in.mipmaps;
		out->gl_texturenum = in.gl_texturenum;
		out->texturechain = NULL;
		out->anim_total = in.anim_total;
		out->anim_min = in.anim_min;
		out->anim_max = in.anim_max;
	}

	return TRUE;
}

/*
===============
Mod_UploadTextures
===============
*/
void Mod_UploadTextures( model_t* mod )
{
	int			i;
	texture_t* tx;
	char		name[17];

	for (i = 0, tx = mod->textures; i < mod->numtextures; i++, tx++)
	{
		if (!Q_strncmp(tx->name, "sky", 3))
			continue;

		memcpy(name, tx->name, sizeof(tx->name));
		name[sizeof(tx->name)] = 0;

		tx->gl_texturenum = GL_LoadTexture(name, GLT_WORLD, tx->texturewidth, tx->textureheight,
			tx->pixels, tx->palette, tx->mipmaps);
	}
}

/*
=================
Mod_LoadFaces
=================
*/
int Mod_LoadFaces( const bs2header_t* header, model_t* mod )
{
	int				surfnum, index;
	const bs2surface_t* surfaces;
	bs2surface_t	in;
	msurface_t* out;

	surfaces = (const bs2surface_t*)(mod_base + header->offset[BS2_SURFACES]);
	out = mod->surfaces;

	for (surfnum = 0; surfnum < mod->numsurfaces; surfnum++, out++)
	{
		memcpy(&in, &surfaces[surfnum], sizeof(in));

		if (in.firstedge < 0 || in.firstedge > mod->numsurfedges ||
			in.numedges < 0 || in.numedges > mod->numsurfedges - in.firstedge)
			return FALSE;

		index = Mod_BrushIndex(header, BS2_TEXTURES, in.texture, sizeof(bs2texture_t));
		if (index < 0)
			return FALSE;
		out->texture = mod->textures + index;

		index = Mod_BrushIndex(header, BS2_PLANES, in.plane, sizeof(mplane_t));
		if (index < 0)
			return FALSE;
		out->plane = mod->planes + index;

		out->samples = Mod_BrushData(header, BS2_LIGHTING, in.samples);
		if (!out->samples && in.samples != -1)
			return FALSE;

		out->polys = Mod_BrushData(header, BS2_POLYS, in.polys);
		if (!out->polys && in.polys != -1)
			return FALSE;

		memcpy(out->vecs, in.vecs, sizeof(out->vecs));
		out->side = in.side;
		out->flags = in.flags;
		out->visframe = in.visframe;
		out->firstedge = in.firstedge;
		out->numedges = in.numedges;
		out->mipadjust = in.mipadjust;
		memcpy(out->texturemins, in.texturemins, sizeof(out->texturemins));
		memcpy(out->extents, in.extents, sizeof(out->extents));
		out->drawpolys = NULL;
		out->drawdata = 0;

	// lighting info

		out->lightmaptexturenum = in.lightmaptexturenum;
		out->light_s = in.light_s;
		out->light_t = in.light_t;
		out->dlightframe = in.dlightframe;
		out->dlightbits = in.dlightbits;
		memcpy(out->styles, in.styles, sizeof(out->styles));
		memcpy(out->cached_light, in.cached_light, sizeof(out->cached_light));
		out->cached_dlight = in.cached_dlight;
		out->pdecals = NULL; // the surface has no decals by default
		memcpy(out->pad, in.pad, sizeof(out->pad));
	}

	return TRUE;
}

/*
=================
Mod_BrushChild
=================
*/
mnode_t* Mod_BrushChild( const bs2header_t* header, model_t* mod, int offset )
{
	int		index;

	index = Mod_BrushIndex(header, BS2_NODES, offset, sizeof(bs2node_t));
	if (index >= 0)
		return mod->nodes + index;

	index = Mod_BrushIndex(header, BS2_LEAFS, offset, sizeof(bs2leaf_t));
	if (index >= 0)
		return (mnode_t*)(mod->leafs + index);

	return NULL;
}

/*
=================
Mod_LoadNodes
=================
*/
int Mod_LoadNodes( const bs2header_t* header, model_t* mod )
{
	int			i, j, index;
	const bs2node_t* nodes;
	bs2node_t	in;
	mnode_t* out;

	nodes = (const bs2node_t*)(mod_base + header->offset[BS2_NODES]);
	out = mod->nodes;

	for (i = 0; i < mod->numnodes; i++, out++)
	{
		memcpy(&in, &nodes[i], sizeof(in));

		if (in.firstsurface + in.numsurfaces > mod->numsurfaces)
			return FALSE;

		index = Mod_BrushIndex(header, BS2_PLANES, in.plane, sizeof(mplane_t));
		if (index < 0)
			return FALSE;
		out->plane = mod->planes + index;

		index = Mod_BrushIndex(header, BS2_NODES, in.parent, sizeof(bs2node_t));
		if (index < 0 && in.parent != -1)
			return FALSE;
		out->parent = index < 0 ? NULL : mod->nodes + index;

		for (j = 0; j < 2; j++)
		{
			out->children[j] = Mod_BrushChild(header, mod, in.children[j]);
			if (!out->children[j] && in.children[j] != -1)
				return FALSE;
		}

		out->contents = in.contents;
		out->visframe = in.visframe;
		memcpy(out->mins, in.mins, sizeof(out->mins));
		memcpy(out->maxs, in.maxs, sizeof(out->maxs));
		out->firstsurface = in.firstsurface;
		out->numsurfaces = in.numsurfaces;
		memcpy(out->pad, in.pad, sizeof(out->pad));
	}

	return TRUE;
}

/*
=================
Mod_LoadLeafs
=================
*/
int Mod_LoadLeafs( const bs2header_t* header, model_t* mod )
{
	int			i, index;
	const bs2leaf_t* leafs;
	bs2leaf_t	in;
	mleaf_t* out;

	leafs = (const bs2leaf_t*)(mod_base + header->offset[BS2_LEAFS]);
	out = mod->leafs;

	for (i = 0; i < mod->numleafs; i++, out++)
	{
		memcpy(&in, &leafs[i], sizeof(in));

		if (in.firstmarksurface < 0 || in.firstmarksurface > mod->nummarksurfaces ||
			in.nummarksurfaces < 0 || in.nummarksurfaces > mod->nummarksurfaces - in.firstmarksurface)
			return FALSE;

		index = Mod_BrushIndex(header, BS2_NODES, in.parent, sizeof(bs2node_t));
		if (index < 0 && in.parent != -1)
			return FALSE;
		out->parent = index < 0 ? NULL : mod->nodes + index;

		out->compressed_vis = Mod_BrushData(header, BS2_VISIBILITY, in.compressed_vis);
		if (!out->compressed_vis && in.compressed_vis != -1)
			return FALSE;

		out->contents = in.contents;
		out->visframe = in.visframe;
		out->efrags = NULL;
		memcpy(out->mins, in.mins, sizeof(out->mins));
		memcpy(out->maxs, in.maxs, sizeof(out->maxs));

		out->firstmarksurface = mod->marksurfaces +
			in.firstmarksurface;
		out->nummarksurfaces = in.nummarksurfaces;
		memcpy(out->ambient_sound_level, in.ambient_sound_level, sizeof(out->ambient_sound_level));
	}

	return TRUE;
}

/*
=================
Mod_LoadClipnodes
=================
*/
void Mod_LoadClipnodes( const bs2header_t* header, model_t* mod )
{
	int			i;
	hull_t* hull;

	hull = &mod->hulls[0];
	hull->clipnodes = (dclipnode_t*)(mod_base + header->offset[BS2_POINTCLIPNODES]);
	hull->firstclipnode = 0;
	hull->lastclipnode = mod->numnodes - 1;
	hull->planes = mod->planes;

	for (i = 1; i < MAX_MAP_HULLS; i++)
	{
		hull = &mod->hulls[i];
		hull->clipnodes = mod->clipnodes;
		hull->firstclipnode = 0;
		hull->lastclipnode = mod->numclipnodes - 1;
		hull->planes = mod->planes;
	}

	hull = &mod->hulls[1];
	hull->clip_mins[0] = -16;
	hull->clip_mins[1] = -16;
	hull->clip_mins[2] = -36;
	hull->clip_maxs[0] = 16;
	hull->clip_maxs[1] = 16;
	hull->clip_maxs[2] = 36;

	hull = &mod->hulls[2];
	hull->clip_mins[0] = -32;
	hull->clip_mins[1] = -32;
	hull->clip_mins[2] = -32;
	hull->clip_maxs[0] = 32;
	hull->clip_maxs[1] = 32;
	hull->clip_maxs[2] = 32;

	hull = &mod->hulls[3];
	hull->clip_mins[0] = -16;
	hull->clip_mins[1] = -16;
	hull->clip_mins[2] = -18;
	hull->clip_maxs[0] = 16;
	hull->clip_maxs[1] = 16;
	hull->clip_maxs[2] = 18;
}

/*
=================
Mod_LoadMarksurfaces
=================
*/
int Mod_LoadMarksurfaces( const bs2header_t* header, model_t* mod )
{
	int		i, j;
	const int* in;

	in = (const int*)(mod_base + header->offset[BS2_MARKSURFACES]);

	for (i = 0; i < mod->nummarksurfaces; i++)
	{
		j = in[i];
		if (j < 0 || j >= mod->numsurfaces)
			return FALSE;
		mod->marksurfaces[i] = mod->surfaces + j;
	}

	return TRUE;
}

/*
=================
RadiusFromBounds
=================
*/
float RadiusFromBounds( const vec_t* mins, const vec_t* maxs )
{
	int		i;
	vec3_t	corner;

	for (i = 0; i < 3; i++)
	{
		corner[i] = fabsf(mins[i]) > fabsf(maxs[i]) ? fabsf(mins[i]) : fabsf(maxs[i]);
	}

	return Length(corner);
}

/*
=================
Mod_SetBrushData
=================
*/
int Mod_SetBrushData( model_t* mod, bs2header_t* header, int length )
{
	if (!Mod_ValidBrushData(header, length))
		return FALSE;

	mod_base = (byte*)header;

	mod->numsubmodels = header->count[BS2_MODELS];
	mod->submodels = (dmodel_t*)(mod_base + header->offset[BS2_MODELS]);

	mod->numplanes = header->count[BS2_PLANES];
	mod->planes = (mplane_t*)(mod_base + header->offset[BS2_PLANES]);

	mod->numleafs = header->count[BS2_LEAFS];
	mod->leafs = (mleaf_t*)Mod_BrushArray(header, BS2_LEAFS, sizeof(mleaf_t), sizeof(bs2leaf_t));

	mod->numvertexes = header->count[BS2_VERTEXES];
	mod->vertexes = (mvertex_t*)(mod_base + header->offset[BS2_VERTEXES]);

	mod->numedges = header->count[BS2_EDGES];
	mod->edges = (medge_t*)(mod_base + header->offset[BS2_EDGES]);

	mod->numnodes = header->count[BS2_NODES];
	mod->nodes = (mnode_t*)Mod_BrushArray(header, BS2_NODES, sizeof(mnode_t), sizeof(bs2node_t));

	mod->numsurfaces = header->count[BS2_SURFACES];
	mod->surfaces = (msurface_t*)Mod_BrushArray(header, BS2_SURFACES, sizeof(msurface_t), sizeof(bs2surface_t));

	mod->numsurfedges = header->count[BS2_SURFEDGES];
	mod->surfedges = (int*)(mod_base + header->offset[BS2_SURFEDGES]);

	mod->numclipnodes = header->count[BS2_CLIPNODES];
	mod->clipnodes = (dclipnode_t*)(mod_base + header->offset[BS2_CLIPNODES]);

	mod->nummarksurfaces = header->count[BS2_MARKSURFACES];
	mod->marksurfaces = (msurface_t**)Mod_BrushArray(header, BS2_MARKSURFACES, sizeof(msurface_t*), sizeof(int));

	mod->numtextures = header->count[BS2_TEXTURES];
	mod->textures = (texture_t*)Mod_BrushArray(header, BS2_TEXTURES, sizeof(texture_t), sizeof(bs2texture_t));

	mod->visdata = mod_base + header->offset[BS2_VISIBILITY];
	mod->lightdata = mod_base + header->offset[BS2_LIGHTING];
	mod->entities = (char*)mod_base + header->offset[BS2_ENTITIES];

	if (!Mod_LoadNodes(header, mod) || !Mod_LoadLeafs(header, mod))
		return FALSE;

	if (!Mod_LoadMarksurfaces(header, mod) || !Mod_LoadFaces(header, mod))
		return FALSE;

	if (!Mod_LoadTextures(header, mod))
		return FALSE;

	Mod_LoadClipnodes(header, mod);

	mod->type = mod_brush;
	mod->needload = NL_PRESENT;
	mod->numframes = 2;		// regular and alternate animation
	mod->flags = 0;

	return TRUE;
}

/*
=================
Mod_LoadBrushModel
=================
*/
void Mod_LoadBrushModel( model_t* mod )
{
	int			i, j;
	int			length, compressedLength;
	int			sector, sectors;
	int			mark;
	bs2header_t* header;
	dmodel_t* bm;
	model_t		brush;
	model_t* world = mod;

	mark = Hunk_LowMark();

	header = NULL;
	if (COM_FindPackedFile(mod->name, &compressedLength, &sector, &sectors))
		header = (bs2header_t*)StreamZip_LoadSectors(sector, sectors, STREAMZIP_HUNK, compressedLength, &length, NULL);

	if (!header)
	{
		Sys_Error("Could not load file %s to memory", mod->name);
		return;
	}

	brush = *mod;
#if HLGBX_FIXES
	if (!Mod_SetBrushData(&brush, header, length))
	{
		Hunk_FreeToLowMark(mark);
		Sys_Error("Mod_LoadBrushModel: %s has invalid brush data", mod->name);
		return;
	}
#else
	Mod_SetBrushData(&brush, header, length);
#endif
	*mod = brush;
	loadmodel = mod;

//
// set up the submodels (FIXME: this is confusing)
//
	for (i = 0; i < mod->numsubmodels; i++)
	{
		bm = &mod->submodels[i];

		for (j = 0; j < MAX_MAP_HULLS; j++)
		{
			mod->hulls[j].firstclipnode = bm->headnode[j];
		}

		mod->firstmodelsurface = bm->firstface;
		mod->nummodelsurfaces = bm->numfaces;

		VectorCopy(bm->maxs, mod->maxs);
		VectorCopy(bm->mins, mod->mins);

		mod->radius = RadiusFromBounds(mod->mins, mod->maxs);
		mod->numleafs = bm->visleafs;

		if (i < mod->numsubmodels - 1)
		{	// duplicate the basic information
			char	name[16];

			sprintf(name, "*%i", i + 1);
			loadmodel = Mod_FindName(name);
			memcpy(loadmodel, mod, offsetof(model_t, cache));
			strcpy(loadmodel->name, name);
			mod = loadmodel;
		}
	}

	Mod_UploadTextures(world);
}

/*
==============================================================================

STUDIO MODELS

==============================================================================
*/

/*
=================
Mod_LoadStudioModel
=================
*/
void Mod_LoadStudioModel( model_t* mod, void* buffer )
{
	int					i;
	studiohdr_t* phdr;
	mstudiotexture_t* ptexture;
	mspriteframe_t* pimage;
	byte* ppal;
	char				name[256];

	phdr = (studiohdr_t*)buffer;

	mod->type = mod_studio;
	mod->flags = phdr->flags;
	mod->cache.data = buffer;

	if (phdr->textureindex == 0)
		return;

	ptexture = (mstudiotexture_t*)((byte*)phdr + phdr->textureindex);

	for (i = 0; i < phdr->numtextures; i++, ptexture++)
	{
		pimage = (mspriteframe_t*)((byte*)phdr + ptexture->index);
		ppal = (byte*)(pimage + 1);

		strcpy(name, mod->name);
		strcat(name, ptexture->name);

		ptexture->texnum = GL_LoadTexture(name, GLT_STUDIO, pimage->texturewidth, pimage->textureheight,
			ppal + STUDIO_PALETTE_SIZE, ppal, pimage->mipmaps);
	}
}

/*
=================
Mod_StudioCacheCallback
=================
*/
void Mod_StudioCacheCallback( cache_user_t* cache, int action )
{
	int					i;
	int					size;
	studiohdr_t* phdr;
	mstudiotexture_t* ptextures;
	mstudiotexture_t* ptexture;
	mspriteframe_t* pimage;
	byte* ppal;
	byte* pdata;

	if (!cache || (action != 1 && action != 2))
		return;

	phdr = (studiohdr_t*)cache->data;
	if (phdr->textureindex == 0)
		return;

	ptextures = (mstudiotexture_t*)((byte*)phdr + phdr->textureindex);

	for (i = 0, ptexture = ptextures; i < phdr->numtextures; i++, ptexture++)
	{
		if (action == 2)
		{
			GL_FreeTexture(ptexture->texnum);
			ptexture->texnum = 0;
			continue;
		}

		pimage = (mspriteframe_t*)((byte*)phdr + ptexture->index);
		ppal = (byte*)(pimage + 1);
		pdata = ppal + STUDIO_PALETTE_SIZE;
		size = pimage->texturewidth * pimage->textureheight;

		switch (CD_ReadWord(pimage->reserved))
		{
		case STUDIO_PALETTED:
			size += STUDIO_PALETTE_SIZE;
			break;

		case STUDIO_RGBA:
			size *= 4;
			ppal = NULL;
			break;

		default:
			GL_Bind(ptexture->texnum);
			continue;
		}

		GL_UploadTexture(ptexture->texnum, pimage->texturewidth, pimage->textureheight,
			pdata, ppal, (byte*)ptextures + size, pimage->mipmaps);
	}
}

//=============================================================================

/*
===============
Mod_ValidSpriteFile
===============
*/
int Mod_ValidSpriteFile( msprite_t* psprite, int length )
{
	int					i, j;
	size_t				header, framedata;
	size_t				offset, remaining;
	size_t				width, height, size;
	mspriteframe_t* pframe;

	if (!psprite || length < 8 || psprite->ident != IDSPZHEADER || !psprite->numframes)
		return FALSE;

	framedata = sizeof(mspriteframe_t) + SPZ_PALETTE_SIZE;
	header = 8 + psprite->numframes * sizeof(mspriteframedesc_t);
	if ((size_t)length < header + framedata)
		return FALSE;

	for (i = 0; i < psprite->numframes; i++)
	{
		offset = (size_t)psprite->frames[i].frame;
		if (psprite->flags & SPZ_RELOCATED)
			offset -= (size_t)psprite;

		if (offset < header || (offset & 1) || offset > (size_t)length - framedata)
			return FALSE;

		pframe = (mspriteframe_t*)((byte*)psprite + offset);
		remaining = length - offset - framedata;
		width = pframe->texturewidth;
		height = pframe->textureheight;

		for (j = 0; j <= pframe->mipmaps; j++)
		{
			size = width * height;
			if (size > remaining)
				return FALSE;

			remaining -= size;
			width >>= 1;
			height >>= 1;
		}
	}

	return TRUE;
}

/*
===============
Mod_LoadSpriteFrame
===============
*/
void Mod_LoadSpriteFrame( model_t* mod, msprite_t* psprite, int framenum )
{
	mspriteframedesc_t* pframedesc;
	mspriteframe_t* pspriteframe;
	byte* pdata, * ppal;
	char				name[256];

	pframedesc = &psprite->frames[framenum];

	if (!(psprite->flags & SPZ_RELOCATED))
		pframedesc->frame = (mspriteframe_t*)((byte*)psprite + (size_t)pframedesc->frame);

	pspriteframe = pframedesc->frame;

	sprintf(name, "%s_%i", mod->name, framenum);
	ppal = (byte*)(pspriteframe + 1);
	pdata = ppal + SPZ_PALETTE_SIZE;

	pframedesc->texture = GL_LoadTexture(name, GLT_SPRITE, pspriteframe->texturewidth, pspriteframe->textureheight,
		pdata, ppal, pspriteframe->mipmaps);
}

/*
===============
Mod_UnloadSpriteTextures
===============
*/
void Mod_UnloadSpriteTextures( model_t* mod )
{
	int			i;
	msprite_t* psprite;

	if (mod->type != mod_sprite)
		return;

	mod->needload = NL_NEEDS_LOADED;

	psprite = (msprite_t*)mod->cache.data;
	if (!psprite)
		return;

	for (i = 0; i < psprite->numframes; i++)
	{
		GL_FreeTexture(psprite->frames[i].texture);
		psprite->frames[i].texture = 0;
	}
}

/*
===============
Mod_LoadSpriteModel
===============
*/
void Mod_LoadSpriteModel( model_t* mod, void* buffer )
{
	int					i;
	msprite_t* psprite;
	mspriteframe_t* pspriteframe;

	psprite = (msprite_t*)buffer;
	if (!psprite->numframes)
		return;

	mod->cache.data = psprite;

//
// load the frames
//
	for (i = 0; i < psprite->numframes; i++)
	{
		Mod_LoadSpriteFrame(mod, psprite, i);
	}

	psprite->flags |= SPZ_RELOCATED;

	pspriteframe = psprite->frames[0].frame;

	mod->mins[0] = mod->mins[1] = -((int)pspriteframe->width / 2);
	mod->maxs[0] = mod->maxs[1] = pspriteframe->width / 2;
	mod->mins[2] = -((int)pspriteframe->height / 2);
	mod->maxs[2] = pspriteframe->height / 2;

	mod->synctype = 0;

	mod->type = mod_sprite;
}
