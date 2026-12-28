// DecalsWad.c

#include "decal.h"
#include "client.h"
#include "common.h"
#include "gl_tex.h"
#include "server.h"
#include "sys.h"
#include "../Gbx/HLPak.h"

#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"

#define	DECAL_TEXTURE_HEADER	64
#define	DECAL_IMAGE_HEADER		32
#define	DECAL_PALETTE_SIZE		(256 * 4)

#define	DECAL_INDEXED_IMAGE		2

extern cvar_t violence_hblood;

char game_decal_names[MAX_BASE_DECALS][DECAL_NAME_LENGTH];

hlpak_t game_decal_pak;

texture_t* game_decal_textures;

/*
===============
Draw_UploadDecal
===============
*/
int Draw_UploadDecal( texture_t* tex, const byte* data, int length )
{
	const byte* image;
	byte* pPal, * pixels;
	int			header;
	int			width, height;
	int			texnum;
	char		name[DECAL_NAME_LENGTH];

	header = DECAL_TEXTURE_HEADER + DECAL_IMAGE_HEADER + DECAL_PALETTE_SIZE;
	if (!data || length < header)
		return FALSE;

	image = data + DECAL_TEXTURE_HEADER;
	if (CD_ReadWord(image + 20) != DECAL_INDEXED_IMAGE)
		return FALSE;

	width = image[24] | (image[25] << 8);
	height = image[26] | (image[27] << 8);
	if (width <= 0 || height <= 0 || width > (length - header) / height)
		return FALSE;

	pPal = (byte*)image + DECAL_IMAGE_HEADER;
	pixels = pPal + DECAL_PALETTE_SIZE;

	memcpy(name, image, sizeof(name) - 1);
	name[sizeof(name) - 1] = 0;

	texnum = GL_LoadTexture(name, GLT_SPRITE, width, height, pixels, pPal, image[19]);
	if (!texnum)
		return FALSE;

	tex->gl_texturenum = texnum;
	tex->pixels = pixels;
	tex->palette = pPal;
	tex->mipmaps = image[19];
	tex->texturewidth = width;
	tex->textureheight = height;
	tex->width = image[28] | (image[29] << 8);
	tex->height = image[30] | (image[31] << 8);

	memcpy(tex->name, image, sizeof(tex->name) - 1);
	tex->name[sizeof(tex->name) - 1] = 0;

	return TRUE;
}

/*
===============
Draw_DecalBloodName
===============
*/
const char* Draw_DecalBloodName( const char* name, char* tmp )
{
	if (!sv.active && !violence_hblood.value && !strncmp(name, "{blood", 6))
	{
		strcpy(tmp, "{yblood");
		strcat(tmp, name + 6);
		return tmp;
	}

	return name;
}

/*
===============
Draw_InitGameDecals
===============
*/
int Draw_InitGameDecals( void )
{
	int			i;
	hlpak_t		pak;
	texture_t* textures;

	HLPak_Init(&pak);
	pak.mode = HLPAK_HEAP;
	if (!HLPak_Load(&pak, "VALVE\\GDECALS.PAK;1"))
		return FALSE;

	if (pak.numfiles > MAX_BASE_DECALS)
	{
		HLPak_Close(&pak);
		return FALSE;
	}

	textures = (texture_t*)calloc(pak.numfiles, sizeof(texture_t));
	if (pak.numfiles && !textures)
	{
		HLPak_Close(&pak);
		return FALSE;
	}

	for (i = 0; i < game_decal_pak.numfiles; i++)
	{
		if (game_decal_textures[i].gl_texturenum)
			GL_FreeTexture(game_decal_textures[i].gl_texturenum);
	}

	free(game_decal_textures);
	HLPak_Close(&game_decal_pak);

	game_decal_pak = pak;
	game_decal_textures = textures;
	memset(game_decal_names, 0, sizeof(game_decal_names));

	return TRUE;
}

/*
===============
Draw_GameDecalSetName
===============
*/
void Draw_GameDecalSetName( int decal, const char* name )
{
	if (decal < 0 || decal >= MAX_BASE_DECALS)
		return;

	strncpy(game_decal_names[decal], name, sizeof(game_decal_names[0]) - 1);
	game_decal_names[decal][sizeof(game_decal_names[0]) - 1] = 0;
}

/*
===============
Draw_GameDecalIndex
===============
*/
int Draw_GameDecalIndex( int id )
{
	char	tmp[DECAL_NAME_LENGTH + 1];
	const char* pName;
	int		i;

	if (id < 0 || id >= MAX_BASE_DECALS)
		return -1;

	pName = game_decal_names[id];
	if (!pName[0])
	{
		Sys_Error("Used decal #%d without a name\n", id);
		return -1;
	}

	pName = Draw_DecalBloodName(pName, tmp);

	for (i = 0; i < game_decal_pak.numfiles; i++)
	{
		if (!strcmp(pName, game_decal_pak.files[i].name))
			break;
	}

	return i;
}

/*
===============
Draw_GameDecalSize
===============
*/
int Draw_GameDecalSize( int number )
{
	if (number < 0 || number >= game_decal_pak.numfiles)
		return 0;

	return game_decal_pak.files[number].filelen;
}

/*
===============
Draw_GameDecalTexture
===============
*/
texture_t* Draw_GameDecalTexture( int index )
{
	hlpakfile_t* pLump;
	texture_t* tex;

	if (index < 0 || index >= game_decal_pak.numfiles)
		return NULL;

	pLump = &game_decal_pak.files[index];
	tex = &game_decal_textures[index];

#if HLGBX_FIXES
	if (!tex->gl_texturenum
		&& !Draw_UploadDecal(tex, game_decal_pak.data + pLump->filepos, pLump->filelen))
	{
		Sys_Error("Draw_DecalTexture: failed to load %s", pLump->name);
		return NULL;
	}
#else
	if (!tex->gl_texturenum)
		Draw_UploadDecal(tex, game_decal_pak.data + pLump->filepos, pLump->filelen);
#endif

	return tex;
}

/*
===============
Draw_GameDecalIndexFromName
===============
*/
int Draw_GameDecalIndexFromName( const char* name )
{
	int		i;

	for (i = 0; i < MAX_BASE_DECALS; i++)
	{
		if (game_decal_names[i][0] && !strcmp(name, game_decal_names[i]))
			return i;
	}

	return -1;
}
