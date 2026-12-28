// draw.c -- this is the only file outside the refresh that touches the
// vid buffer

#include <GL/gl.h>
#if HLGBX_PS2GL
#include <GL/ps2gl.h>
#else
#include "../Gbx/Texture.h"
#endif
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct rect_s
{
	int left, right, top, bottom;
} wrect_t;

typedef float vec3_t[3];
#include "../Gbx/HLPak.h"
#include "const.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "gl_draw.h"
#include "gl_tex.h"
#include "qgl.h"
#include "host.h"
#include "render.h"
#include "screen.h"
#include "sys.h"
#include "vid.h"
#include "wad.h"
#include "../Gbx/Jade/Memory.h"

extern int GUI_LoadCaptionFont( void );

#if HLGBX_PS2GL
#define GL_TEXTURE_NAME_LIMIT	PGL_MAX_TEXTURE_NAMES
#else
#define GL_TEXTURE_NAME_LIMIT	MAX_PS2_TEXTURES
#endif

#define PS2_CLUT_FORMAT			0x8801

#define FONT_ATLAS_WIDTH		256
#define FONT_PALETTE_SIZE		(256 * 4)

#define PIC_PALETTE_SIZE		(256 * 4)
#define PIC_INDEXED				2

int		draw_credits_texture;
font_t* draw_creditsfont;
font_t* con_font;

int		con_char_texture;

glpic_t* draw_loading;

typedef struct
{
	int			texnum;
	float		sl, tl, sh, th;
} qpicdata_t;

#if HLGBX_PS2GL
#define GL_NEAREST_MIPMAP_NEAREST_FILTER	GL_NEAREST
#define GL_LINEAR_MIPMAP_NEAREST_FILTER		GL_LINEAR
#define GL_NEAREST_MIPMAP_LINEAR_FILTER		GL_NEAREST
#define GL_LINEAR_MIPMAP_LINEAR_FILTER		GL_LINEAR
#else
#define GL_NEAREST_MIPMAP_NEAREST_FILTER	GL_NEAREST_MIPMAP_NEAREST
#define GL_LINEAR_MIPMAP_NEAREST_FILTER		GL_LINEAR_MIPMAP_NEAREST
#define GL_NEAREST_MIPMAP_LINEAR_FILTER		GL_NEAREST_MIPMAP_LINEAR
#define GL_LINEAR_MIPMAP_LINEAR_FILTER		GL_LINEAR_MIPMAP_LINEAR
#endif

int		gl_filter_min = GL_LINEAR_MIPMAP_LINEAR_FILTER;
int		gl_filter_max = GL_LINEAR;

typedef struct
{
	short		texnum;
	short		servercount;
	short		width, height;
	unsigned char	mipmaps;
	char		identifier[63];
} gltexture_t;

#define	MAX_GLTEXTURES	1200
gltexture_t gltextures[MAX_GLTEXTURES];
int			numgltextures;

int			currenttexture = -1;		// to avoid unnecessary texture sets
int			cnttextures[2] = { -1, -1 };     // cached

int			oldtarget = 0x835E;

int			texture_extension_number = 1;

float		draw_fontInvWidth, draw_fontInvHeight;
float		draw_creditsInvHeight;

float		draw_fontWidthScale = 1;
float		draw_fontHeightScale = 1;

extern int	gHostSpawnCount;

extern byte	texgammatable[256];	// palette is sent through this to convert to screen gamma

/*
===============
GL_TextureUsage_f
===============
*/
void GL_TextureUsage_f( void )
{
	int		i;
	int		world, other, unused;
	gltexture_t* glt;

	world = 0;
	other = 0;
	unused = 0;

	for (i = 0, glt = gltextures; i < numgltextures; i++, glt++)
	{
		if (glt->servercount == -1)
			unused++;
		else if (glt->servercount)
			world++;
		else
			other++;
	}

	Con_Printf("World: %d, Other: %d, Free: %d, Unused: %d\n", world, other, unused, MAX_GLTEXTURES - numgltextures);
}

/*
================
GL_Bind
================
*/
void GL_Bind( int texnum )
{
	if (texnum < 0 || texnum >= GL_TEXTURE_NAME_LIMIT)
		return;
	if (currenttexture == texnum)
		return;
	currenttexture = texnum;
	glBindTexture(GL_TEXTURE_2D, texnum);
}

/*
================
GL_SelectTexture
================
*/
void GL_SelectTexture( int target )
{
	if (!gl_mtexable)
		return;

	qglActiveTextureARB(target);

	if (target == oldtarget)
		return;

	cnttextures[oldtarget - TEXTURE0_SGIS] = currenttexture;
	currenttexture = cnttextures[target - TEXTURE0_SGIS];
	oldtarget = target;
}

/*
===============
Font_GetCharacterWidth
===============
*/
int Font_GetCharacterWidth( font_t* font, int num )
{
	return font->glyphs[num].width * draw_fontWidthScale + 1.4f;
}

/*
===============
Font_GetHeight
===============
*/
int Font_GetHeight( font_t* font )
{
	if (!font)
		return 0;

	return font->rowHeight * draw_fontHeightScale + 0.9f;
}

/*
===============
Font_GetStringWidth
===============
*/
int Font_GetStringWidth( font_t* font, const char* psz )
{
	int totalWidth = 0;

	if (!font)
		return 0;

	while (psz && *psz)
	{
		totalWidth += Font_GetCharacterWidth(font, (unsigned char)*psz);
		psz++;
	}
	return totalWidth;
}

int Draw_MapCharacter( int num );

/*
===============
Draw_MessageFontInfo
===============
*/
int Draw_MessageFontInfo( short* pWidth )
{
	int i;

	if (!draw_creditsfont)
		return 0;

	if (pWidth)
	{
		for (i = 0; i < FONT_CHARACTER_COUNT; i++)
			*pWidth++ = draw_creditsfont->glyphs[Draw_MapCharacter(i)].width;
	}

	return draw_creditsfont->rowHeight;
}

/*
===============
Draw_GlyphQuad
===============
*/
void Draw_GlyphQuad( int x, int y, int charwidth, int rowheight, float s1, float t1, float s2, float t2 )
{
	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glTexCoord2f(s1, t1);
	glVertex2f(x, y);
	glTexCoord2f(s2, t1);
	glVertex2f(x + charwidth, y);
	glTexCoord2f(s2, t2);
	glVertex2f(x + charwidth, y + rowheight);
	glTexCoord2f(s1, t2);
	glVertex2f(x, y + rowheight);
	glEnd();
}

/*
===============
Draw_MessageCharacterAdd
===============
*/
int Draw_MessageCharacterAdd( int x, int y, int num, int rr, int gg, int bb )
{
	int				rowheight, charwidth;
	float			frow, fcol, xsize, ysize;
	fontglyph_t* glyph;

	if (!draw_creditsfont)
		return 0;

	num &= 255;

	rowheight = draw_creditsfont->rowHeight;
	if (y <= -rowheight)
		return 0;			// totally off screen

	glyph = &draw_creditsfont->glyphs[Draw_MapCharacter(num)];
	charwidth = glyph->width;

	fcol = (glyph->x + 0.5f) * draw_fontInvWidth;
	frow = (glyph->y + 0.5f) * draw_creditsInvHeight;

	xsize = (charwidth - 1) * draw_fontInvWidth;
	ysize = (rowheight - 1) * draw_creditsInvHeight;

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glEnable(GL_ALPHA_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);
	glColor4f((unsigned char)rr * (1.0f / 255.0f), (unsigned char)gg * (1.0f / 255.0f),
		(unsigned char)bb * (1.0f / 255.0f), 1);
	glEnable(GL_TEXTURE_2D);
	GL_DisableMultitexture();

	GL_Bind(draw_credits_texture);

	Draw_GlyphQuad(x, y, charwidth, rowheight, fcol, frow, fcol + xsize, frow + ysize);

	glDisable(GL_BLEND);

	return charwidth;
}

/*
===============
Draw_StringLen
===============
*/
int Draw_StringLen( const char* psz )
{
	return Font_GetStringWidth(con_font, psz);
}

typedef struct
{
	const char* name;
	int	minimize, maximize;
} quake_mode_t;

quake_mode_t modes[] = {
	{ "GL_NEAREST", GL_NEAREST, GL_NEAREST },
	{ "GL_LINEAR", GL_LINEAR, GL_LINEAR },
	{ "GL_NEAREST_MIPMAP_NEAREST", GL_NEAREST_MIPMAP_NEAREST_FILTER, GL_NEAREST },
	{ "GL_LINEAR_MIPMAP_NEAREST", GL_LINEAR_MIPMAP_NEAREST_FILTER, GL_LINEAR },
	{ "GL_NEAREST_MIPMAP_LINEAR", GL_NEAREST_MIPMAP_LINEAR_FILTER, GL_NEAREST },
	{ "GL_LINEAR_MIPMAP_LINEAR", GL_LINEAR_MIPMAP_LINEAR_FILTER, GL_LINEAR }
};

/*
===============
Draw_TextureMode_f
===============
*/
void Draw_TextureMode_f( void )
{
	int		i;
	gltexture_t* glt;

	if (Cmd_Argc() == 1)
	{
		for (i = 0; i < 6; i++)
		{
			if (gl_filter_min == modes[i].minimize)
			{
				Con_Printf("%s\n", modes[i].name);
				return;
			}
		}
		Con_Printf("current filter is unknown???\n");
		return;
	}

	for (i = 0; i < 6; i++)
	{
		if (!Q_strcasecmp(modes[i].name, Cmd_Argv(1)))
			break;
	}
	if (i == 6)
	{
		Con_Printf("bad filter name\n");
		return;
	}

	gl_filter_min = modes[i].minimize;
	gl_filter_max = modes[i].maximize;

	// change all the existing mipmap texture objects
	for (i = 0, glt = gltextures; i < numgltextures; i++, glt++)
	{
		if (glt->mipmaps)
		{
			GL_Bind(glt->texnum);
			glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_filter_min);
			glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter_max);
		}
	}
}

/*
===============
GL_TextureDump_f
===============
*/
void GL_TextureDump_f( void )
{
}

/*
===============
Draw_InitLoading
===============
*/
void Draw_InitLoading( void )
{
	void* pFile = NULL;
	int		length = 0;
	glpic_t	pic;
	glpic_t* pPic;
	unsigned char* pPal;
	char	name[] = "sys_loading";

	SystemPak_GetFile("images/loading.psi", &pFile, &length);
	if (!pFile || length < (int)sizeof(pic) + PIC_PALETTE_SIZE)
		return;

	memcpy(&pic, pFile, sizeof(pic));
	if (pic.type != PIC_INDEXED || pic.width * pic.height > length - (int)sizeof(pic) - PIC_PALETTE_SIZE)
		return;

	pPic = (glpic_t*)pFile;
	if ((uintptr_t)pFile & 15)
	{
		pPic = (glpic_t*)memalign(64, length);
		if (!pPic)
			return;
		memcpy(pPic, pFile, length);
	}

	pPal = (unsigned char*)(pPic + 1);

	pPic->texnum = GL_LoadTexture(name, GLT_SPRITE, pPic->width, pPic->height, pPal + PIC_PALETTE_SIZE, pPal, 0);
	if (!pPic->texnum)
	{
		if (pPic != pFile)
			Jade_AlignedFree(pPic);
		return;
	}

	draw_loading = pPic;
}

/*
===============
Draw_InitFonts
===============
*/
void Draw_InitFonts( void )
{
	int		i;
	void* pFile = NULL;
	int		length = 0;
	font_t	font;
	font_t* pFont;
	unsigned char* pPix, * pPal;
	char	name[] = "creditsfont";
	int		texnum;

	if (draw_creditsfont)
		return;

	Cmd_AddCommand("gl_texturemode", Draw_TextureMode_f);
	Cmd_AddCommand("texture_usage", GL_TextureUsage_f);
	Cmd_AddCommand("texture_dump", GL_TextureDump_f);

	for (i = 0; i < 256; i++)
		texgammatable[i] = i;

	Draw_InitLoading();

	SystemPak_GetFile("fonts/creditsfont.psf", &pFile, &length);
	if (!pFile || length < (int)sizeof(font) + FONT_PALETTE_SIZE)
		return;

	memcpy(&font, pFile, sizeof(font));
	if (font.height <= 0 || font.height > (length - (int)sizeof(font) - FONT_PALETTE_SIZE) / FONT_ATLAS_WIDTH)
		return;

	pFont = (font_t*)pFile;
	if ((uintptr_t)pFile & 15)
	{
		pFont = (font_t*)memalign(64, length);
		if (!pFont)
			return;
		memcpy(pFont, pFile, length);
	}

	pPix = (unsigned char*)(pFont + 1);
	pPal = pPix + FONT_ATLAS_WIDTH * pFont->height;

	texnum = GL_LoadTexture(name, GLT_SPRITE, FONT_ATLAS_WIDTH, pFont->height, pPix, pPal, 0);
	if (!texnum)
	{
		if (pFont != pFile)
			Jade_AlignedFree(pFont);
		return;
	}

	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	draw_creditsfont = pFont;
	draw_credits_texture = texnum;

	con_font = draw_creditsfont;
	con_char_texture = draw_credits_texture;

	draw_fontInvWidth = 1.0f / FONT_ATLAS_WIDTH;
	draw_fontInvHeight = 1.0f / con_font->height;
	draw_creditsInvHeight = 1.0f / draw_creditsfont->height;

	GUI_LoadCaptionFont();
}

/*
================
Draw_Character

Draws a single character
================
*/
int Draw_Character( int x, int y, int num )
{
	int				rowheight, charwidth;
	float			frow, fcol, xsize, ysize;
	fontglyph_t* glyph;

	if (!con_font)
		return 0;

	num &= 255;

	rowheight = con_font->rowHeight;
	if (y <= -rowheight)
		return 0;			// totally off screen

	glyph = &con_font->glyphs[Draw_MapCharacter(num)];
	charwidth = glyph->width;
	if (y < 0 || num == 32)
		return charwidth;		// space

	fcol = glyph->x * draw_fontInvWidth;
	frow = glyph->y * draw_fontInvHeight;

	xsize = charwidth * draw_fontInvWidth;
	ysize = rowheight * draw_fontInvHeight;

	glEnable(GL_BLEND);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glEnable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glBlendFunc(GL_ONE, GL_ONE);
	glColor4f(1, 1, 1, 1);
	glEnable(GL_TEXTURE_2D);
	GL_DisableMultitexture();

	GL_Bind(con_char_texture);

	Draw_GlyphQuad(x, y, charwidth, rowheight, fcol, frow, fcol + xsize, frow + ysize);

	glDisable(GL_ALPHA_TEST);

	return charwidth;
}

/*
================
Draw_String
================
*/
int Draw_String( int x, int y, char* str )
{
	while (*str)
	{
		x += Draw_Character(x, y, (signed char)*str);
		str++;
	}
	return x;
}

/*
====================
Draw_ScaledCharacter
====================
*/
int Draw_ScaledCharacter( int x, int y, int num, float xscale, float yscale )
{
	int				rowheight, charwidth;
	float			frow, fcol, xsize, ysize;
	fontglyph_t* glyph;

	num &= 255;

	rowheight = con_font->rowHeight;
	if (y <= -rowheight)
		return 0;			// totally off screen

	glyph = &con_font->glyphs[Draw_MapCharacter(num)];
	charwidth = glyph->width;
	if (y < 0 || num == 32)
		return charwidth;		// space

	fcol = glyph->x * draw_fontInvWidth;
	frow = glyph->y * draw_fontInvHeight;

	xsize = charwidth * draw_fontInvWidth;
	ysize = rowheight * draw_fontInvHeight;

	glEnable(GL_BLEND);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glEnable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glBlendFunc(GL_ONE, GL_ONE);
	glColor4f(1, 1, 1, 1);
	GL_DisableMultitexture();

	GL_Bind(con_char_texture);

	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glTexCoord2f(fcol, frow);
	glVertex2f(x, y);
	glTexCoord2f(fcol + xsize, frow);
	glVertex2f(x + charwidth * xscale, y);
	glTexCoord2f(fcol + xsize, frow + ysize);
	glVertex2f(x + charwidth * xscale, y + rowheight * yscale);
	glTexCoord2f(fcol, frow + ysize);
	glVertex2f(x, y + rowheight * yscale);
	glEnd();

	glDisable(GL_ALPHA_TEST);

	return charwidth * xscale;
}

/*
================
Draw_Pic
================
*/
void Draw_Pic( int x, int y, qpic_t* pic )
{
	qpicdata_t* gl;

	if (!pic)
		return;

	glEnable(GL_TEXTURE_2D);
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_ALPHA_TEST);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);

	gl = (qpicdata_t*)pic->data;
	glColor4f(1, 1, 1, 1);
	GL_Bind(gl->texnum);
	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glTexCoord2f(gl->sl, gl->tl);
	glVertex2f(x, y);
	glTexCoord2f(gl->sh, gl->tl);
	glVertex2f(x + pic->width, y);
	glTexCoord2f(gl->sh, gl->th);
	glVertex2f(x + pic->width, y + pic->height);
	glTexCoord2f(gl->sl, gl->th);
	glVertex2f(x, y + pic->height);
	glEnd();
}

/*
================
Draw_Pic
================
*/
void Draw_Pic( int x, int y, glpic_t* pic )
{
	if (!pic)
		return;

	glEnable(GL_TEXTURE_2D);
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_ALPHA_TEST);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glColor4f(1, 1, 1, 1);

	GL_Bind(pic->texnum);

	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glTexCoord2f(0, 0);
	glVertex2f(x, y);
	glTexCoord2f(1, 0);
	glVertex2f(x + pic->width, y);
	glTexCoord2f(1, 1);
	glVertex2f(x + pic->width, y + pic->height);
	glTexCoord2f(0, 1);
	glVertex2f(x, y + pic->height);
	glEnd();
}

/*
================
Draw_AlphaSubPic
================
*/
void Draw_AlphaSubPic( int xDest, int yDest, int xSrc, int ySrc, int iWidth, int iHeight, qpic_t* pPic, colorVec* pc, int iAlpha )
{
	qpicdata_t* gl;
	float flX, flY, flHeight, flWidth, alpha;

	if (!pPic)
		return;

	glBlendFunc(GL_ONE, GL_ONE);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glEnable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);

	flWidth = (float)iWidth / (float)pPic->width;
	flHeight = (float)iHeight / (float)pPic->height;

	flX = (float)xSrc / (float)pPic->width;
	flY = (float)ySrc / (float)pPic->height;

	alpha = iAlpha / 255.0f;

	gl = (qpicdata_t*)pPic->data;
	glColor4f((pc->r * alpha) / 256.0f, (pc->g * alpha) / 256.0f, (pc->b * alpha) / 256.0f, 1);
	GL_Bind(gl->texnum);
	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glTexCoord2f(flX, flY);
	glVertex2f(xDest, yDest);
	glTexCoord2f(flX + flWidth, flY);
	glVertex2f(iWidth + xDest, yDest);
	glTexCoord2f(flX + flWidth, flY + flHeight);
	glVertex2f(iWidth + xDest, yDest + iHeight);
	glTexCoord2f(flX, flY + flHeight);
	glVertex2f(xDest, yDest + iHeight);
	glEnd();

	glDisable(GL_BLEND);
}

/*
================
Draw_AlphaPic
================
*/
void Draw_AlphaPic( int x, int y, qpic_t* pic, colorVec* pc, int iAlpha )
{
	qpicdata_t* gl;
	float alpha;

	if (!pic)
		return;

	glBlendFunc(GL_ONE, GL_ONE);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glEnable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);

	alpha = iAlpha / 255.0f;
	if (pc)
	{
		glColor3f((pc->r * alpha) / 256.0f, (pc->g * alpha) / 256.0f, (pc->b * alpha) / 256.0f);
	}
	else
	{
		glColor3f(alpha, alpha, alpha);
	}

	gl = (qpicdata_t*)pic->data;
	GL_Bind(gl->texnum);
	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glTexCoord2f(gl->sl, gl->tl);
	glVertex2f(x, y);
	glTexCoord2f(gl->sh, gl->tl);
	glVertex2f(x + pic->width, y);
	glTexCoord2f(gl->sh, gl->th);
	glVertex2f(x + pic->width, y + pic->height);
	glTexCoord2f(gl->sl, gl->th);
	glVertex2f(x, y + pic->height);
	glEnd();

	glDisable(GL_BLEND);
}

/*
================
Draw_AlphaAddPic
================
*/
void Draw_AlphaAddPic( int x, int y, qpic_t* pic, colorVec* pc, int iAlpha )
{
	qpicdata_t* gl;

	if (!pic)
		return;

	glEnable(GL_TEXTURE_2D);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glEnable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	if (pc)
	{
		glColor4f(pc->r / 255.0f, pc->g / 255.0f, pc->b / 255.0f, iAlpha / 255.0f);
	}
	else
	{
		glColor4f(1, 1, 1, iAlpha / 255.0f);
	}

	gl = (qpicdata_t*)pic->data;
	GL_Bind(gl->texnum);
	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glTexCoord2f(gl->sl, gl->tl);
	glVertex2f(x, y);
	glTexCoord2f(gl->sh, gl->tl);
	glVertex2f(x + pic->width, y);
	glTexCoord2f(gl->sh, gl->th);
	glVertex2f(x + pic->width, y + pic->height);
	glTexCoord2f(gl->sl, gl->th);
	glVertex2f(x, y + pic->height);
	glEnd();

	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter_max);
}

/*
================
Draw_Pic2
================
*/
void Draw_Pic2( int x, int y, int w, int h, qpic_t* pic )
{
	qpicdata_t* gl;

	if (!pic)
		return;

	glEnable(GL_TEXTURE_2D);
	glDisable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter_max);

	gl = (qpicdata_t*)pic->data;
	GL_Bind(gl->texnum);
	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glTexCoord2f(gl->sl, gl->tl);
	glVertex2f(x, y);
	glTexCoord2f(gl->sh, gl->tl);
	glVertex2f(x + w, y);
	glTexCoord2f(gl->sh, gl->th);
	glVertex2f(x + w, h - 1 + y);
	glTexCoord2f(gl->sl, gl->th);
	glVertex2f(x, h - 1 + y);
	glEnd();
}

int scissor_x = 0, scissor_y = 0, scissor_width = 0, scissor_height = 0;
int giScissorTest = 0;

/*
===============
EnableScissorTest

Set the scissor
 the coordinate system for gl is upsidedown (inverted-y) as compared to software, so the
 specified clipping rect must be flipped
===============
*/
void EnableScissorTest( int x, int y, int width, int height )
{
	int		vidWidth, vidHeight;

	// Added casts to int because these warnings are so annoying
	vidWidth = (int)vid.width;
	vidHeight = (int)vid.height;

	if (x < 0)
		x = 0;
	else if (x > vidWidth)
		x = vidWidth;

	if (y < 0)
		y = 0;
	else if (y > vidHeight)
		y = vidHeight;

	if (width < 0)
		width = 0;
	else if (width > vidWidth - x)
		width = vidWidth - x;

	if (height < 0)
		height = 0;
	else if (height > vidHeight - y)
		height = vidHeight - y;

	scissor_x = x;
	scissor_y = vidHeight - y - height;
	scissor_width = width;
	scissor_height = height;

	giScissorTest = 1;
}

/*
===============
DisableScissorTest
===============
*/
void DisableScissorTest( void )
{
	scissor_x = 0;
	scissor_y = 0;
	scissor_width = 0;
	scissor_height = 0;

	giScissorTest = 0;
}

/*
===============
ValidateWRect

Verify that this is a valid, properly ordered rectangle.
===============
*/
int ValidateWRect( const wrect_t* prc )
{
	if (!prc)
		return 0;

	if ((prc->left >= prc->right) || (prc->top >= prc->bottom))
	{
		//!!!UNDONE Dev only warning msg
		return 0;
	}

	return 1;
}

/*
===============
IntersectWRect

classic interview question
===============
*/
int IntersectWRect( const wrect_t* prc1, const wrect_t* prc2, wrect_t* prc )
{
	wrect_t rc;

	if (!prc)
		prc = &rc;

	prc->left = prc1->left > prc2->left ? prc1->left : prc2->left;
	prc->right = prc1->right < prc2->right ? prc1->right : prc2->right;

	if (prc->left < prc->right)
	{
		prc->top = prc1->top > prc2->top ? prc1->top : prc2->top;
		prc->bottom = prc1->bottom < prc2->bottom ? prc1->bottom : prc2->bottom;

		if (prc->top < prc->bottom)
			return 1;
	}

	return 0;
}

/*
===============
AdjustSubRect
===============
*/
void AdjustSubRect( mspriteframe_t* pFrame, float* pfLeft, float* pfRight, float* pfTop, float* pfBottom, int* pw, int* ph, const wrect_t* prcSubRect )
{
	wrect_t rc;
	float	f;

	if (!ValidateWRect(prcSubRect))
		return;

	// clip sub rect to sprite

	rc.top = rc.left = 0;
	rc.right = *pw;
	rc.bottom = *ph;

	if (!IntersectWRect(prcSubRect, &rc, &rc))
		return;

	*pw = rc.right - rc.left;
	*ph = rc.bottom - rc.top;

	f = 1.0f / pFrame->width;
	*pfLeft = (rc.left + 0.5f) * f;
	*pfRight = (rc.right - 0.5f) * f;

	f = 1.0f / pFrame->height;
	*pfTop = (rc.top + 0.5f) * f;
	*pfBottom = (rc.bottom - 0.5f) * f;
}

/*
===============
Draw_Frame
===============
*/
void Draw_Frame( mspriteframedesc_t* pFrame, int x, int y, const wrect_t* prcSubRect )
{
	float	fLeft = 0;
	float	fRight = 1;
	float	fTop = 0;
	float	fBottom = 1;
	int		iWidth;
	int		iHeight;

	iWidth = pFrame->frame->width;
	iHeight = pFrame->frame->height;

	if (giScissorTest)
		Con_Printf("ERROR: Scissoring Enabled\n");

	if (prcSubRect)
	{
		AdjustSubRect(pFrame->frame, &fLeft, &fRight, &fTop, &fBottom, &iWidth, &iHeight, prcSubRect);
	}

	glDepthMask(GL_FALSE);

	GL_Bind(pFrame->texture);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glBegin(GL_QUADS);
	c_misc_verts += 4;
	c_misc_starts++;
	glTexCoord2f(fLeft, fTop);
	glVertex2f(x, y);
	glTexCoord2f(fRight, fTop);
	glVertex2f(x + iWidth, y);
	glTexCoord2f(fRight, fBottom);
	glVertex2f(x + iWidth, y + iHeight);
	glTexCoord2f(fLeft, fBottom);
	glVertex2f(x, y + iHeight);
	glEnd();

	glDepthMask(GL_TRUE);
	glDisable(GL_SCISSOR_TEST);
}

/*
===============
Draw_SpriteFrame
===============
*/
void Draw_SpriteFrame( mspriteframedesc_t* pFrame, int x, int y, const wrect_t* prcSubRect )
{
	Draw_Frame(pFrame, x, y, prcSubRect);
}

/*
===============
Draw_SpriteFrameHoles
===============
*/
void Draw_SpriteFrameHoles( mspriteframedesc_t* pFrame, int x, int y, const wrect_t* prcSubRect )
{
	glEnable(GL_ALPHA_TEST);

	if (gl_spriteblend.value)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glEnable(GL_BLEND);
	}

	Draw_Frame(pFrame, x, y, prcSubRect);

	glDisable(GL_ALPHA_TEST);
	glDisable(GL_BLEND);
}

/*
===============
Draw_SpriteFrameAdditive
===============
*/
void Draw_SpriteFrameAdditive( mspriteframedesc_t* pFrame, int x, int y, const wrect_t* prcSubRect )
{
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);

	Draw_Frame(pFrame, x, y, prcSubRect);

	glDisable(GL_BLEND);
}

/*
================
Draw_ConsoleBackground
================
*/
void Draw_ConsoleBackground( int lines )
{
	int		x, y;
	char	ver[80];

	y = lines - glheight;

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0, glwidth, glheight, 0, -99999, 99999);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	GL_Bind(con_char_texture);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(0, 0, 0, 1);

	glBegin(GL_POLYGON);
	glVertex2f(0, y);
	glVertex2f(glwidth, y);
	glVertex2f(glwidth, y + glheight + 1);
	glVertex2f(0, y + glheight + 1);
	glEnd();

	glDisable(GL_BLEND);
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_ALPHA_TEST);

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	if (con_loading && lines == (int)vid.height)
		Draw_Loading();

	// lambda
	sprintf(ver, "H\x7fLF-LIFE -- PS2");
	x = vid.conwidth - Draw_StringLen(ver);

	if (!con_loading && !(giSubState & ENG_NOLOADCONSOLE))
		Draw_String(x, 24, ver);
}

/*
===============
Draw_FillRGBA

Fills the given rectangle with a given color
===============
*/
void Draw_FillRGBA( int x, int y, int w, int h, int r, int g, int b, int a )
{
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);

	glColor4f(r * (1.0f / 255.0f), g * (1.0f / 255.0f), b * (1.0f / 255.0f), a * (1.0f / 255.0f));

	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glVertex2f(x, y);
	glVertex2f(x + w, y);
	glVertex2f(x + w, y + h);
	glVertex2f(x, y + h);
	glEnd();

	glColor3f(1, 1, 1);

	glEnable(GL_TEXTURE_2D);
	glDisable(GL_BLEND);
}

/*
=============
Draw_Fill

Fills a box of pixels with a single color
=============
*/
void Draw_Fill( int x, int y, int w, int h, int c )
{
	Draw_FillRGBA(x, y, w, h, host_basepal[c * 4], host_basepal[c * 4 + 1], host_basepal[c * 4 + 2], 255);
}

/*
================
Draw_FadeScreen
================
*/
void Draw_FadeScreen( void )
{
	glEnable(GL_BLEND);
	glDisable(GL_TEXTURE_2D);
	glColor4f(0, 0, 0, 0.8f);

	glBegin(GL_QUADS);
	c_misc_starts++;
	c_misc_verts += 4;
	glVertex2f(0, 0);
	glVertex2f(glwidth, 0);
	glVertex2f(glwidth, glheight);
	glVertex2f(0, glheight);
	glEnd();

	glColor4f(1, 1, 1, 1);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_BLEND);
}

/*
================
Draw_Loading
================
*/
void Draw_Loading( void )
{
	if (draw_loading)
		Draw_CenterPic(draw_loading);
}

//====================================================================

/*
================
GL_UploadTexture
================
*/
void GL_UploadTexture( int texnum, int width, int height, const unsigned char* data, const unsigned char* pPal, const unsigned char* mipdata, int mipmap )
{
	int		i;

	if (texnum < 0 || texnum >= GL_TEXTURE_NAME_LIMIT)
		return;

	GL_Bind(texnum);

	if (pPal)
	{
		glColorTable(GL_TEXTURE_2D, GL_RGBA, 256, PS2_CLUT_FORMAT, GL_UNSIGNED_BYTE, pPal);
	}

	glTexImage2D(GL_TEXTURE_2D, 0, 1, width, height, 0, pPal ? GL_COLOR_INDEX : GL_RGBA, GL_UNSIGNED_BYTE, data);

	for (i = 1; i <= mipmap; i++)
	{
		width >>= 1;
		height >>= 1;
		glTexImage2D(GL_TEXTURE_2D, i, 1, width, height, 0, GL_COLOR_INDEX, GL_UNSIGNED_BYTE, mipdata);
		mipdata += width * height;
	}
}

/*
================
GL_DeleteTexture
================
*/
void GL_DeleteTexture( gltexture_t* glt )
{
	GLuint texnum;

	texnum = glt->texnum;
	glDeleteTextures(1, &texnum);

	memset(glt, 0, sizeof(gltexture_t));
	glt->servercount = -1;
	glt->texnum = texnum;
}

/*
================
GL_UnloadTextures

Unload all loaded textures
We do this every time we load the map
================
*/
void GL_UnloadTextures( void )
{
	int i, count;
	gltexture_t* glt;

	GL_Bind(con_char_texture);

	count = 0;
	for (i = 0, glt = gltextures; i < numgltextures; i++, glt++)
	{
		if (glt->servercount > 0 && glt->servercount != gHostSpawnCount)
		{
			GL_DeleteTexture(glt);
			count++;
		}
	}

	Con_DPrintf("GL_UnloadTextures: Unloaded %d textures\n", count);
}

/*
================
GL_UnloadTexture
================
*/
void GL_UnloadTexture( const char* identifier )
{
	int i;
	gltexture_t* glt;

	GL_Bind(con_char_texture);

	for (i = 0, glt = gltextures; i < numgltextures; i++, glt++)
	{
		if (!strcmp(identifier, glt->identifier))
		{
			if (glt->servercount >= 0)
				GL_DeleteTexture(glt);
			return;
		}
	}

	Con_Printf("WARNING: Texture not found [%s]\n", identifier);
}

/*
================
GL_FreeTexture
================
*/
void GL_FreeTexture( int texnum )
{
	int i;
	gltexture_t* glt;

	GL_Bind(con_char_texture);

	for (i = 0, glt = gltextures; i < numgltextures; i++, glt++)
	{
		if (glt->texnum == texnum)
		{
			if (glt->servercount >= 0)
				GL_DeleteTexture(glt);
			return;
		}
	}

	Con_Printf("WARNING: Texture not found [%d]\n", texnum);
}

/*
================
GL_LoadTexture
================
*/
int GL_LoadTexture( char* identifier, int textureType, int width, int height, unsigned char* data, unsigned char* pPal, int mipmap )
{
	int			i;
	gltexture_t* glt, * slot;
#if HLGBX_PS2GL
	GLuint		texnum;
#endif

	if (!identifier || strlen(identifier) >= sizeof(glt->identifier))
		return 0;

	if (textureType != GLT_SPRITE && textureType != GLT_STUDIO && textureType != GLT_WORLD)
		return 0;

	if (width <= 0 || height <= 0 || width > 32767 || height > 32767)
		return 0;

	if (!data || !pPal || (((size_t)data | (size_t)pPal) & 15))
		return 0;

	glt = NULL;

tryagain:
	// see if the texture is allready present
	if (identifier[0])
	{
		for (i = 0; i < numgltextures; i++)
		{
			slot = &gltextures[i];
			if (slot->servercount < 0)
			{
				if (!glt)
				{
					glt = slot;
				}
				continue;
			}

			if (!strcmp(identifier, slot->identifier))
			{
				if ((slot->width == width) && (slot->height == height))
				{
					glt = slot;
					break;
				}

				if (strlen(identifier) < 4)
					return 0;

				identifier[3]++;
				goto tryagain;	// check again
			}
		}
	}
	else
	{
		Con_DPrintf("NULL Texture\n");
	}

	if (!glt)
	{
		if (numgltextures >= MAX_GLTEXTURES)
		{
			GL_TextureDump_f();
			Sys_Error("Texture Overflow: MAX_GLTEXTURES");
			return 0;
		}

#if HLGBX_PS2GL
		texnum = 0;
		glGenTextures(1, &texnum);
		if (!texnum || texnum >= GL_TEXTURE_NAME_LIMIT)
		{
			Sys_Error("Texture Overflow: MAX_GLTEXTURES");
			return 0;
		}
#endif

		glt = &gltextures[numgltextures];
		numgltextures++;

#if HLGBX_PS2GL
		glt->texnum = texnum;
#else
		glt->texnum = texture_extension_number;
		texture_extension_number++;
#endif
	}

	strcpy(glt->identifier, identifier);
	glt->width = width;
	glt->height = height;
	glt->mipmaps = mipmap;

	if (textureType == GLT_WORLD)
		glt->servercount = gHostSpawnCount;
	else
		glt->servercount = 0;

	if (textureType != GLT_SPRITE)
		GL_UploadTexture(glt->texnum, width, height, data, pPal, data + width * height, mipmap);
	else
		GL_UploadTexture(glt->texnum, width, height, data, pPal, NULL, 0);

	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_filter_min);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter_max);

	return glt->texnum;
}

/*
===============
Draw_MapCharacter
===============
*/
int Draw_MapCharacter( int num )
{
	if (num >= 191)
		return num - 63;
	if (num == 161)
		return 193;
	return num;
}
