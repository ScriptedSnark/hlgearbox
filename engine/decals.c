// decals.c

#include "decal.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "gl_tex.h"
#include "sys.h"
#include "../Gbx/HLPak.h"

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"

typedef struct
{
	char		name[64];
	cache_user_t	cache;
	texture_t	texture;
	int			length;
} decalcache_t;

extern hlpak_t game_decal_pak;

char decal_names[MAX_BASE_DECALS][DECAL_NAME_LENGTH];

hlpak_t decal_pak;

decalcache_t* decal_cache;
int decal_cache_count;

decalname_t sv_decalnames[2 * MAX_BASE_DECALS];
int sv_decalnamecount;

int r_drawdecals = TRUE;
int r_drawvls = TRUE;

/*
===============
R_DrawDecals_f
===============
*/
void R_DrawDecals_f( void )
{
	r_drawdecals = !r_drawdecals;
	Con_Printf("drawdecals [%s]\n", r_drawdecals ? "ON" : "OFF");
}

/*
===============
R_DrawVLS_f
===============
*/
void R_DrawVLS_f( void )
{
	r_drawvls = !r_drawvls;
	Con_Printf("drawvls [%s]\n", r_drawvls ? "ON" : "OFF");
}

/*
===============
Draw_ReloadDecals
===============
*/
void Draw_ReloadDecals( void )
{
	hlpak_t		pak;
	decalcache_t* cache;
	int			i;

	HLPak_Init(&pak);
	if (!HLPak_LoadIndex(&pak, "VALVE\\DECALS.PAK;1"))
		return;

	if (pak.numfiles > MAX_BASE_DECALS)
	{
		HLPak_FreeIndex(&pak);
		Sys_Error("Too many decals: %d / %d\n", pak.numfiles, MAX_BASE_DECALS);
		return;
	}

	if (pak.numfiles != decal_cache_count)
	{
		cache = (decalcache_t*)calloc(pak.numfiles, sizeof(decalcache_t));
#if HLGBX_FIXES
		if (pak.numfiles && !cache)
		{
			HLPak_FreeIndex(&pak);
			Sys_Error("Draw_InitDecals: not enough space for decal cache");
			return;
		}
#endif

		for (i = 0; i < decal_cache_count; i++)
		{
			if (decal_cache[i].cache.data)
				Cache_Free(&decal_cache[i].cache);
		}

		free(decal_cache);
		decal_cache = cache;
		decal_cache_count = pak.numfiles;
	}

	HLPak_FreeIndex(&decal_pak);
	decal_pak = pak;
}

/*
===============
Draw_InitDecals
===============
*/
void Draw_InitDecals( void )
{
	int			i;
	decalname_t* decal;

	Draw_ReloadDecals();

	sv_decalnamecount = decal_pak.numfiles;

	for (i = 0; i < decal_pak.numfiles; i++)
	{
		memset(&sv_decalnames[i], 0, sizeof(decalname_t));
		strncpy(sv_decalnames[i].name, decal_pak.files[i].name, sizeof(sv_decalnames[i].name) - 1);
	}

#if HLGBX_FIXES
	if (!Draw_InitGameDecals())
	{
		Sys_Error("Couldn't load VALVE\\GDECALS.PAK;1");
		return;
	}
#else
	Draw_InitGameDecals();
#endif

	sv_decalnamecount += game_decal_pak.numfiles;

	for (i = 0; i < game_decal_pak.numfiles; i++)
	{
		decal = &sv_decalnames[decal_pak.numfiles + i];
		memset(decal, 0, sizeof(decalname_t));
		strncpy(decal->name, game_decal_pak.files[i].name, sizeof(decal->name) - 1);
	}

	Cmd_AddCommand("drawvls", R_DrawVLS_f);
	Cmd_AddCommand("drawdecals", R_DrawDecals_f);
}

/*
===============
Draw_DecalSetName
===============
*/
void Draw_DecalSetName( int decal, char* name )
{
	if (decal < 0)
		return;

	if (decal >= decal_pak.numfiles)
	{
		Draw_GameDecalSetName(decal - decal_pak.numfiles, name);
		return;
	}

	strncpy(decal_names[decal], name, sizeof(decal_names[0]) - 1);
	decal_names[decal][sizeof(decal_names[0]) - 1] = 0;
}

/*
===============
Draw_DecalIndex
===============
*/
int Draw_DecalIndex( int id )
{
	char	tmp[DECAL_NAME_LENGTH + 1];
	char* pName;
	int		i;

	if (id < 0)
		return -1;

	if (id >= decal_pak.numfiles)
	{
		i = Draw_GameDecalIndex(id - decal_pak.numfiles);
		if (i < 0)
			return i;

		return decal_pak.numfiles + i;
	}

	pName = decal_names[id];
	if (!pName[0])
	{
		Sys_Error("Used decal #%d without a name\n", id);
		return -1;
	}

	strcpy(decal_cache[id].name, Draw_DecalBloodName(pName, tmp));
	return id;
}

/*
===============
Draw_DecalCount
===============
*/
int Draw_DecalCount( void )
{
	return sv_decalnamecount;
}

/*
===============
Draw_DecalSize
===============
*/
int Draw_DecalSize( int number )
{
	if (number < 0)
		return 0;

	if (number >= decal_pak.numfiles)
		return Draw_GameDecalSize(number - decal_pak.numfiles);

	return decal_pak.files[number].filelen;
}

/*
===============
Draw_DecalName
===============
*/
const char* Draw_DecalName( int number )
{
	if (number < 0 || number >= sv_decalnamecount)
		return NULL;

	return sv_decalnames[number].name;
}

/*
===============
Draw_DecalTexture
===============
*/
texture_t* Draw_DecalTexture( int index )
{
	if (index < 0)
		return NULL;

	if (index >= decal_pak.numfiles)
		return Draw_GameDecalTexture(index - decal_pak.numfiles);

	return Draw_CacheGet(index);
}

/*
===============
Draw_CacheByIndex
===============
*/
int Draw_CacheByIndex( cachewad_t* wad, int nIndex, int playernum )
{
	int			i;
	cachepic_t* pic;
	char		szPicName[32];

	sprintf(szPicName, "%03i%02i", playernum, nIndex);

	for (i = 0, pic = wad->cache; i < wad->cacheCount; i++, pic++)
	{
		if (!strcmp(szPicName, pic->name))
			break;
	}

	if (i == wad->cacheCount)
	{
		if (i == wad->cacheMax)
			Sys_Error("Cache wad (%s) out of %d entries", wad->name, i);

		wad->cacheCount++;
		sprintf(pic->name, "%s", szPicName);
	}

	return i;
}

/*
=======================
Draw_DecalIndexFromName

called from cl_parse.c
find the server side decal id given it's name.
used for save/restore
=======================
*/
int Draw_DecalIndexFromName( const char* name )
{
	char	tmpName[DECAL_NAME_LENGTH];
	int		i;

	strncpy(tmpName, name, sizeof(tmpName) - 1);
	tmpName[sizeof(tmpName) - 1] = 0;

	if (tmpName[0] == '}')
		tmpName[0] = '{';

	i = Draw_GameDecalIndexFromName(tmpName);
	if (i >= 0)
		return decal_pak.numfiles + i;

	for (i = 0; i < MAX_BASE_DECALS; i++)
	{
		if (decal_names[i][0] && !strcmp(tmpName, decal_names[i]))
			return i;
	}

	return 0;
}

/*
===============
Decal_Shutdown
===============
*/
void Decal_Shutdown( void )
{
}

/*
===============
Draw_CacheGet
===============
*/
texture_t* Draw_CacheGet( int index )
{
	decalcache_t* pic;
	texture_t* tex;
	char		name[16];
	char		clean[17];

	pic = &decal_cache[index];
	if (!pic->name[0])
		return NULL;

	if (Cache_Check(&pic->cache))
	{
		if (!pic->texture.gl_texturenum)
			return NULL;

		return &pic->texture;
	}

	COM_FileBase(pic->name, name);
	W_CleanupName(name, clean);
	clean[16] = 0;

	tex = Draw_CacheReload(index, clean);
	if (!tex)
		Sys_Error("Draw_CacheGet: failed to load %s", pic->name);

	return tex;
}

/*
===============
Draw_CacheIndex
===============
*/
int Draw_CacheIndex( cachewad_t* wad, char* path )
{
	int			i;
	cachepic_t* pic;

	for (i = 0, pic = wad->cache; i < wad->cacheCount; i++, pic++)
	{
		if (!strcmp(path, pic->name))
			break;
	}

	if (i == wad->cacheCount)
	{
		if (i == wad->cacheMax)
			Sys_Error("Cache wad (%s) out of %d entries", wad->name, i);

		wad->cacheCount++;
		strcpy(pic->name, path);
	}

	return i;
}

/*
===============
Draw_DecalCacheData
===============
*/
byte* Draw_DecalCacheData( cache_user_t* cache )
{
	return (byte*)(((uintptr_t)cache->data + 15) & ~(uintptr_t)15);
}

/*
===============
Draw_DecalCacheCallback
===============
*/
void Draw_DecalCacheCallback( cache_user_t* cache, int action )
{
	decalcache_t* pic;

	pic = (decalcache_t*)((byte*)cache - offsetof(decalcache_t, cache));

	if (action == 1 && Draw_UploadDecal(&pic->texture, Draw_DecalCacheData(cache), pic->length))
		return;

	if (action && pic->texture.gl_texturenum)
	{
		GL_FreeTexture(pic->texture.gl_texturenum);
		memset(&pic->texture, 0, sizeof(pic->texture));
	}
}

/*
===============
Draw_CacheReload
===============
*/
texture_t* Draw_CacheReload( int index, char* clean )
{
	decalcache_t* pic;
	hlpakfile_t* pLump;
	int			sector, sectors;

	pic = &decal_cache[index];

	if (pic->texture.gl_texturenum)
		Draw_DecalCacheCallback(&pic->cache, 2);

	pLump = &decal_pak.files[index];
	if (pLump->filepos < 0 || pLump->filepos % CD_SECTOR_SIZE || pLump->filelen <= 0
		|| pLump->filepos > decal_pak.length || pLump->filelen > decal_pak.length - pLump->filepos)
		return NULL;

	sector = pLump->filepos / CD_SECTOR_SIZE;
	sectors = CD_ByteSectors(pLump->filelen);
	if (sector > decal_pak.sectors || sectors > decal_pak.sectors - sector
		|| sectors > (INT_MAX - 17) / CD_SECTOR_SIZE)
		return NULL;

	cache_alloc_callback = Draw_DecalCacheCallback;
	Cache_Alloc(&pic->cache, sectors * CD_SECTOR_SIZE + 17, clean);
	cache_alloc_callback = NULL;
	if (!pic->cache.data)
	{
		Sys_Error("Draw_CacheGet: not enough space for %s", clean);
		return NULL;
	}

	pic->length = pLump->filelen;
	if (!CD_TryReadSectors(decal_pak.sector + sector, sectors, Draw_DecalCacheData(&pic->cache))
		|| !Draw_UploadDecal(&pic->texture, Draw_DecalCacheData(&pic->cache), pic->length))
	{
		Cache_Free(&pic->cache);
		return NULL;
	}

	return &pic->texture;
}
