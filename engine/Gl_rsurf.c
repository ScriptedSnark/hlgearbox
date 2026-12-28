// r_surf.c: surface-related refresh code

#if HLGBX_PS2GL
#include <kernel.h>
#include <GL/ps2gl.h>
#else
#include "../Gbx/OpenGL.h"
#endif
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "cmodel.h"
#include "common.h"
#include "console.h"
#include "decal.h"
#include "gl_tex.h"
#include "qgl.h"
#include "host.h"
#include "mathlib.h"
#include "render.h"
#include "server.h"
#include "sound.h"
#include "sys.h"
#include "zone.h"

#define MAXLIGHTMAPS		4

// 0-2 are axial planes
#define PLANE_X				0
#define PLANE_Y				1
#define PLANE_Z				2

#define MAX_DECALSURFS		500

#define SURF_NOLIGHTMAP		0x200
#define SURF_NODECALS		(SURF_DONTWARP | SURF_DRAWTILED | SURF_DRAWTURB)

int		lightmap_bytes;		// 1, 2, or 4
int		lightmap_used;
int		gl_lightmap_format;

int		lightmap_textures;
#define MAX_BLOCK_LIGHTS	(18 * 18)
colorVec blocklights[MAX_BLOCK_LIGHTS];

#define	BLOCK_WIDTH		128
#define	BLOCK_HEIGHT	128

glpoly_t* lightmap_polys[MAX_LIGHTMAPS];
int			lightmap_modified[MAX_LIGHTMAPS];

#if !HLGBX_PS2GL
glbatch_t	r_decalverts;
#endif

int			allocated[MAX_LIGHTMAPS][BLOCK_WIDTH];

msurface_t* gDecalSurfs[MAX_DECALSURFS];
int gDecalSurfCount;

// the lightmap texture data needs to be kept in
// main memory so texsubimage can update properly
byte*		lightmaps;

byte*		r_surfacedisplaylist;
size_t		r_surfacedisplaybytes;

#if HLGBX_PS2GL
#define LIGHTMAP_CLUT_SIZE		256
#define LIGHTMAP_CLUT_FORMAT	0x8801

GLuint	lightmap_planetextures[MAX_LIGHTMAPS][3];
byte*	lightmap_planes;
unsigned int lightmap_clut[LIGHTMAP_CLUT_SIZE] __attribute__((aligned(64)));
#endif

short	r_visframecount[MAX_LOCAL_CLIENTS];

extern colorVec gWaterColor;
extern int currenttexture;

int		mtexenabled = FALSE;

extern int rtable[TEXTURE_RANDOM_SIZE][TEXTURE_RANDOM_SIZE];

void DrawGLPolyScroll( msurface_t* psurface, cl_entity_t* pEntity );
void DrawGLSolidPoly( glpoly_t* p );
int R_DecalUnProject( decal_t* pdecal, vec_t* position );
float ScrollOffset( msurface_t* psurface, cl_entity_t* pEntity );
void GL_CreateSurfaceLightmap( msurface_t* surf, int localClient );

/*
=====================
GL_SurfaceHasLightmap
=====================
*/
qboolean GL_SurfaceHasLightmap( const msurface_t* surf )
{
	if (surf->flags & (SURF_DRAWSKY | SURF_DRAWTURB | SURF_DONTWARP))
		return FALSE;

	if ((surf->flags & SURF_DRAWTILED) && (surf->flags & SURF_NOLIGHTMAP))
		return FALSE;

	return TRUE;
}

/*
====================
GL_SurfaceVectorSize
====================
*/
int GL_SurfaceVectorSize( int numverts, int size )
{
	return (numverts * size + 3) & ~3;
}

/*
=============
GL_PolyVertex
=============
*/
int GL_PolyVertex( int numverts, int vertex )
{
#if HLGBX_PS2GL
	if (vertex == 0)
		return 0;
	if (vertex <= numverts / 2)
		return 2 * vertex - 1;
	return 2 * (numverts - vertex);
#else
	return vertex;
#endif
}

#if HLGBX_PS2GL
/*
==============
GL_StripVertex
==============
*/
int GL_StripVertex( int numverts, int place )
{
	if (place & 1)
		return (place + 1) >> 1;
	if (place == 0)
		return 0;
	return numverts - (place >> 1);
}
#endif

/*
===============
R_AddDynamicLights
===============
*/
void R_AddDynamicLights( msurface_t* surf )
{
	int			lnum;
	int			sd, td;
	float		dist, rad, minlight;
	vec3_t		impact, local;
	int			s, t;
	int			smax, tmax;

	smax = (surf->extents[0] >> 4) + 1;
	tmax = (surf->extents[1] >> 4) + 1;

	for (lnum = 0; lnum < MAX_DLIGHTS; lnum++)
	{
		if (!(surf->dlightbits & (1 << lnum)))
			continue;		// not lit by this light

		VectorSubtract(cl_dlights[lnum].origin, currententity->origin, impact);

		rad = cl_dlights[lnum].radius;
		dist = DotProduct(impact, surf->plane->normal)
			- surf->plane->dist;
		rad -= fabsf(dist);
		minlight = cl_dlights[lnum].minlight;
		if (rad < minlight)
			continue;
		minlight = rad - minlight;

		local[0] = DotProduct(impact, surf->vecs[0]) + surf->vecs[0][3];
		local[1] = DotProduct(impact, surf->vecs[1]) + surf->vecs[1][3];

		local[0] -= surf->texturemins[0];
		local[1] -= surf->texturemins[1];

		for (t = 0; t < tmax; t++)
		{
			td = local[1] - t * 16;
			if (td < 0)
				td = -td;
			for (s = 0; s < smax; s++)
			{
				sd = local[0] - s * 16;
				if (sd < 0)
					sd = -sd;
				if (sd > td)
					dist = sd + (td >> 1);
				else
					dist = td + (sd >> 1);
				if (dist < minlight)
				{
					unsigned delta;

					delta = (rad - dist) * 256;

					blocklights[t * smax + s].r += (delta * cl_dlights[lnum].color.r) >> 8;
					blocklights[t * smax + s].g += (delta * cl_dlights[lnum].color.g) >> 8;
					blocklights[t * smax + s].b += (delta * cl_dlights[lnum].color.b) >> 8;
				}
			}
		}
	}
}

/*
============
R_LightGamma
============
*/
int R_LightGamma( unsigned int light )
{
	if (light > 1023)
		light = 1023;
	return lightgammatable[light] >> 2;
}

/*
===============
R_BuildLightMap

Build the blocklights array for a given surface and copy to dest
Combine and scale multiple lightmaps into the 8.8 format in blocklights
===============
*/
void R_BuildLightMap( msurface_t* psurf, byte* dest, int stride, int localClient )
{
	int			smax, tmax;
	int			t;
	int			i, j, size;
	int			shift;
	color24*	lightmap;
	colorVec*	bl;
	unsigned	scale;
	int			maps;

	psurf->cached_dlight = (psurf->dlightbits & r_dlightactive);
	psurf->dlightbits &= r_dlightactive;

	shift = 256;
	if (!gl_overbright.value)
		shift = powf(2, 1.0f / v_lightgamma.value) * 256 + 0.5f;

	smax = (psurf->extents[0] >> 4) + 1;
	tmax = (psurf->extents[1] >> 4) + 1;
	size = smax * tmax;
	lightmap = (color24*)psurf->samples;

#if HLGBX_FIXES
	if (size > MAX_BLOCK_LIGHTS)
	{
		Sys_Error("Bad lightmap dimensions");
		return;
	}
#endif

// set to full bright if no light data
	if (r_fullbright.value || !cl[localClient].worldmodel->lightdata)
	{
		for (i = 0; i < size; i++)
		{
			blocklights[i].r = 255 * 256;
			blocklights[i].g = 255 * 256;
			blocklights[i].b = 255 * 256;
		}
		goto store;
	}

// clear to no light
	for (i = 0; i < size; i++)
	{
		blocklights[i].r = 0;
		blocklights[i].g = 0;
		blocklights[i].b = 0;
	}

// add all the lightmaps
	if (lightmap)
	{
		for (maps = 0; maps < MAXLIGHTMAPS && psurf->styles[maps] != 255;
			maps++)
		{
			scale = d_lightstylevalue[psurf->styles[maps]];
			psurf->cached_light[maps] = scale;	// 8.8 fraction
			for (i = 0; i < size; i++)
			{
				blocklights[i].r += lightmap[i].r * scale;
				blocklights[i].g += lightmap[i].g * scale;
				blocklights[i].b += lightmap[i].b * scale;
			}
			lightmap += size;	// skip to next lightmap
		}
	}

// add all the dynamic lights
	if (psurf->dlightframe == r_framecount)
		R_AddDynamicLights(psurf);

// bound, invert, and shift
store:
	switch (gl_lightmap_format)
	{
	case GL_RGBA:
		stride -= (smax << 2);
		bl = blocklights;
		for (i = 0; i < tmax; i++, dest += stride)
		{
			for (j = 0; j < smax; j++)
			{
				dest[0] = R_LightGamma((bl->r * shift) >> 14);
				dest[1] = R_LightGamma((bl->g * shift) >> 14);
				dest[2] = R_LightGamma((bl->b * shift) >> 14);
				dest[3] = 255;

				if (gl_monolights.value)
				{
					t = (76 * dest[0] + 149 * dest[1] + 29 * dest[2]) >> 8;
					dest[0] = dest[1] = dest[2] = 255;
					dest[3] = 255 - t;
				}

				bl++;
				dest += 4;
			}
		}
		break;
	case GL_LUMINANCE:
	case GL_INTENSITY:
		bl = blocklights;
		for (i = 0; i < tmax; i++, dest += stride)
		{
			for (j = 0; j < smax; j++)
			{
				t = bl->r;
				t >>= 8;
				if (t > 255)
					t = 255;
				dest[j] = 255 - t;
				bl++;
			}
		}
		break;
	default:
		Sys_Error("Bad lightmap format");
	}
}

/*
===============
R_TextureAnimation

Returns the proper texture for a given time and base texture
===============
*/
texture_t* R_TextureAnimation( msurface_t* s )
{
	texture_t* base;
	int		reletive;
	int		count;
	int		tu, tv;

	base = s->texture;

	if (currententity->frame)
	{
		if (base->alternate_anims)
			base = base->alternate_anims;
	}

	if (!base->anim_total)
		return base;

	if (base->name[0] == '-')
	{
		tu = (int)((s->texturemins[0] + (base->width << 16)) / base->width) % TEXTURE_RANDOM_SIZE;
		tv = (int)((s->texturemins[1] + (base->height << 16)) / base->height) % TEXTURE_RANDOM_SIZE;
		reletive = rtable[tu][tv] % base->anim_total;
	}
	else
	{
		reletive = (int)(cl[0].time * 10.0f) % base->anim_total;
	}

	count = 0;
	while (base->anim_min > reletive || base->anim_max <= reletive)
	{
		base = base->anim_next;
		if (!base)
			Sys_Error("R_TextureAnimation: broken cycle");
		if (++count > 100)
			Sys_Error("R_TextureAnimation: infinite cycle");
	}

	return base;
}

/*
================
GL_DisableMultitexture
================
*/
void GL_DisableMultitexture( void )
{
	if (mtexenabled)
	{
		glDisable(GL_TEXTURE_2D);
		GL_SelectTexture(TEXTURE0_SGIS);
		mtexenabled = FALSE;
	}
}

/*
================
GL_EnableMultitexture
================
*/
void GL_EnableMultitexture( void )
{
	if (gl_mtexable)
	{
		GL_SelectTexture(TEXTURE1_SGIS);
		glEnable(GL_TEXTURE_2D);
		mtexenabled = TRUE;
	}
}

/*
=============================================================

	BRUSH MODELS

=============================================================
*/

#if HLGBX_PS2GL
#define MAX_POLYCLIP_VERTS	64
#define POLYCLIP_PLANES		5
#define POLYCLIP_NEAR		4.125f

float	r_polyclip[POLYCLIP_PLANES][4];

/*
================
R_SetPolyClip
================
*/
void R_SetPolyClip( void )
{
	int		i;
	float	guard;
	float	m[16];

	glGetFloatv(GL_MODELVIEW_MATRIX, m);

	guard = host_numclients >= 2 ? 1.0f : 2.0f;

	for (i = 0; i < 4; i++)
	{
		r_polyclip[0][i] = -m[i * 4 + 2];
		r_polyclip[1][i] = -m[i * 4 + 2] * r_xfrustum * guard + m[i * 4 + 0];
		r_polyclip[2][i] = -m[i * 4 + 2] * r_xfrustum * guard - m[i * 4 + 0];
		r_polyclip[3][i] = -m[i * 4 + 2] * r_yfrustum * guard + m[i * 4 + 1];
		r_polyclip[4][i] = -m[i * 4 + 2] * r_yfrustum * guard - m[i * 4 + 1];
	}
	r_polyclip[0][3] -= POLYCLIP_NEAR;
}

/*
================
R_ClipPoly
================
*/
int R_ClipPoly( float in[][5], int numverts, float out[][5], const float* plane )
{
	int		i, j, count;
	float	d1, d2, frac;
	float*	v1;
	float*	v2;

	count = 0;
	v1 = in[numverts - 1];
	d1 = DotProduct(v1, plane) + plane[3];

	for (i = 0; i < numverts; i++, v1 = v2, d1 = d2)
	{
		v2 = in[i];
		d2 = DotProduct(v2, plane) + plane[3];

		if (count > MAX_POLYCLIP_VERTS - 2)
			return 0;

		if ((d1 < 0) != (d2 < 0))
		{
			frac = d1 / (d1 - d2);
			for (j = 0; j < 5; j++)
				out[count][j] = v1[j] + (v2[j] - v1[j]) * frac;
			count++;
		}
		if (d2 >= 0)
		{
			memcpy(out[count], v2, sizeof(out[count]));
			count++;
		}
	}

	return count;
}
#endif

#if !HLGBX_PS2GL
/*
================
R_SetPolyArrays
================
*/
void R_SetPolyArrays( glpoly_t* p, const float* st )
{
	gl_vertexpointer = p->verts;
	gl_texcoordpointer = st;
	gl_numverts = p->numverts;
	gl_primitive = GS_PRIM_TRIANGLE_FAN;
}

/*
================
DrawGLPolyArrays
================
*/
void DrawGLPolyArrays( glpoly_t* p )
{
	static float	colors[MAX_GL_VERTS][4] __attribute__((aligned(64)));
	float*	color;
	int		i;

	GL_UploadCurrentTexture();

	c_glpoly_starts++;
	c_glpoly_verts += p->numverts;

	R_SetPolyArrays(p, p->verts + GL_SurfaceVectorSize(p->numverts, 3));
	gl_clientarrays = 1;

	if (r_blend <= 0.99f)
	{
		color = (float*)GL_UNCACHED(colors);
		for (i = 0; i < p->numverts; i++, color += 4)
		{
			color[0] = gl_color[0];
			color[1] = gl_color[1];
			color[2] = gl_color[2];
			color[3] = gl_color[3];
		}

		gl_colorpointer = colors;
		GL_DrawArrays(GL_ARRAYS_PACKED_COLOR);
	}
	else
	{
		GL_DrawArrays(GL_ARRAYS_PACKED);
	}

	gl_clientarrays = 0;
}
#endif

/*
================
R_RenderDynamicLightmaps
================
*/
void R_RenderDynamicLightmaps( msurface_t* fa, int localClient )
{
	int			maps;

	fa->drawpolys->chain = lightmap_polys[fa->lightmaptexturenum];
	lightmap_polys[fa->lightmaptexturenum] = fa->drawpolys;

	// check for lightmap modification
	for (maps = 0; maps < MAXLIGHTMAPS && fa->styles[maps] != 255; maps++)
	{
		if (d_lightstylevalue[fa->styles[maps]] != fa->cached_light[maps])
			goto dynamic;
	}

	if (fa->dlightframe == r_framecount	// dynamic this frame
		|| fa->cached_dlight)			// dynamic previously
	{
	dynamic:
		lightmap_modified[fa->lightmaptexturenum] = TRUE;
		GL_CreateSurfaceLightmap(fa, localClient);
	}
}

void R_DrawPoly( glpoly_t* p, const float* st, float sOffset );

/*
================
DrawGLPoly
================
*/
void DrawGLPoly( glpoly_t* p )
{
	c_glpoly_starts++;
	c_glpoly_verts += p->numverts;

	R_DrawPoly(p, p->verts + GL_SurfaceVectorSize(p->numverts, 3), 0);
}

/*
================
ScrollOffset
================
*/
float ScrollOffset( msurface_t* psurface, cl_entity_t* pEntity )
{
	float speed;
	float sOffset;

	sOffset = (float)(pEntity->rendercolor.b + (pEntity->rendercolor.g << 8)) / 16.0f;
	if (!pEntity->rendercolor.r)
		sOffset = -sOffset;

	speed = (1.0f / psurface->texture->width) * sOffset * cl[0].time;

	if (speed < 0.0f)
		return fmodf(speed, -1);
	else
		return fmodf(speed, 1);
}

/*
================
DrawGLPolyScroll
================
*/
void DrawGLPolyScroll( msurface_t* psurface, cl_entity_t* pEntity )
{
	float sOffset;
	glpoly_t* p;

	p = psurface->drawpolys;
	if (!p)
		return;

	c_glpoly_starts++;
	c_glpoly_verts += p->numverts;

	sOffset = ScrollOffset(psurface, pEntity);
	R_DrawPoly(p, p->verts + GL_SurfaceVectorSize(p->numverts, 3), sOffset);
}

/*
================
DrawGLSolidPoly
================
*/
void DrawGLSolidPoly( glpoly_t* p )
{
	glColor4f(currententity->rendercolor.r / 256.0f,
		currententity->rendercolor.g / 256.0f,
		currententity->rendercolor.b / 256.0f, r_blend);

	DrawGLPoly(p);
}

typedef struct
{
	float		position[3];
	float		s, t;
	int			light;
} vlvertex_t;

/*
==================
GL_DrawLightmapChain
==================
*/
void GL_DrawLightmapChain( glpoly_t* p )
{
	const float* st;

#if !HLGBX_PS2GL
	GL_UploadCurrentTexture();
	gl_clientarrays = 1;
#endif

	for (; p; p = p->chain)
	{
		st = p->verts + GL_SurfaceVectorSize(p->numverts, 3) + GL_SurfaceVectorSize(p->numverts, 2);
#if HLGBX_PS2GL
		R_DrawPoly(p, st, 0);
#else
		R_SetPolyArrays(p, st);
		GL_DrawArrays(GL_ARRAYS_PACKED);
#endif
	}

#if !HLGBX_PS2GL
	gl_clientarrays = 0;
#endif
}

#if HLGBX_PS2GL
/*
===================
GL_BuildLightmapClut
===================
*/
void GL_BuildLightmapClut( void )
{
	int		i, slot, level;

	for (i = 0; i < LIGHTMAP_CLUT_SIZE; i++)
	{
		slot = (i & ~0x18) | ((i & 8) << 1) | ((i & 16) >> 1);

		level = i;
		if (gl_overbright.value)
			level = i * 4 / 3;
		if (level > 255)
			level = 255;

		lightmap_clut[slot] = (unsigned int)(128 - (level * 128 + 127) / 255) << 24;
	}
}

/*
================
GL_SplitLightmap
================
*/
void GL_SplitLightmap( int page )
{
	int		i, j, level;
	byte*	in;
	byte*	out;

	in = lightmaps + page * lightmap_bytes * BLOCK_WIDTH * BLOCK_HEIGHT;
	out = lightmap_planes + page * 3 * BLOCK_WIDTH * BLOCK_HEIGHT;

	for (i = 0; i < BLOCK_WIDTH * BLOCK_HEIGHT; i++, in += lightmap_bytes, out++)
	{
		for (j = 0; j < 3; j++)
		{
			if (lightmap_bytes != 4)
				level = 255 - in[0];
			else if (gl_monolights.value)
				level = 255 - in[3];
			else
				level = in[j];
			out[j * BLOCK_WIDTH * BLOCK_HEIGHT] = level;
		}
	}
}

/*
================
GL_DrawLightmaps
================
*/
void GL_DrawLightmaps( void )
{
	int			i, j;
	qboolean	modified;

	modified = FALSE;
	for (i = 0; i < MAX_LIGHTMAPS; i++)
	{
		if (!lightmap_polys[i] || !lightmap_modified[i])
			continue;

		lightmap_modified[i] = FALSE;
		GL_SplitLightmap(i);
		for (j = 0; j < 3; j++)
			pglFreeTexture(lightmap_planetextures[i][j]);
		modified = TRUE;
	}

	if (modified)
	{
		currenttexture = -1;
		FlushCache(WRITEBACK_DCACHE);
	}

	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(1, 1, 1, 1);

	for (j = 0; j < 3; j++)
	{
		glColorMask(j == 0, j == 1, j == 2, GL_FALSE);

		for (i = 0; i < MAX_LIGHTMAPS; i++)
		{
			if (!lightmap_polys[i])
				continue;
			GL_Bind(lightmap_planetextures[i][j]);
			GL_DrawLightmapChain(lightmap_polys[i]);
		}
	}

	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
}
#else
/*
================
GL_DrawLightmaps
================
*/
void GL_DrawLightmaps( void )
{
	int			i;
	glpoly_t*	p;

	for (i = 0; i < MAX_LIGHTMAPS; i++)
	{
		p = lightmap_polys[i];
		if (!p)
			continue;
		GL_Bind(lightmap_textures + i);

		if (lightmap_modified[i])
		{
			lightmap_modified[i] = FALSE;
			glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
				BLOCK_WIDTH, BLOCK_HEIGHT, gl_lightmap_format, GL_UNSIGNED_BYTE,
				lightmaps + i * BLOCK_WIDTH * BLOCK_HEIGHT * lightmap_bytes);
		}
		GL_DrawLightmapChain(p);
	}
}
#endif

/*
================
R_BlendLightmaps
================
*/
void R_BlendLightmaps( void )
{
	if (r_fullbright.value)
		return;

	glDepthMask(0);		// don't bother writing Z

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
#if !HLGBX_PS2GL
	if (gl_overbright.value)
	{
		glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
		glColor4f(170 / 255.0f, 170 / 255.0f, 170 / 255.0f, 1);
	}
	else
	{
		glBlendFunc(GL_ZERO, GL_SRC_COLOR);
	}
#endif

	glEnable(GL_BLEND);

	GL_DrawLightmaps();

	glDisable(GL_BLEND);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glColor4f(1, 1, 1, 1);

	glDepthMask(1);		// back to normal Z buffering
}

void R_DrawVL( msurface_t* fa );

/*
================
R_RenderBrushPoly
================
*/
void R_RenderBrushPoly( msurface_t* fa, int localClient )
{
	texture_t*	t;
	int			maps;

	if (fa->flags & SURF_VERTEXLIT)
	{
		R_DrawVL(fa);
		return;
	}

	if ((fa->flags & (SURF_DRAWSKY | SURF_DONTWARP)) || !fa->drawpolys)
	{
		return;
	}

	t = R_TextureAnimation(fa);
	GL_Bind(t->gl_texturenum);

#if !HLGBX_PS2GL
	gl_texturescale = fa->mipadjust;
#endif

	if (currententity->rendermode == kRenderTransColor)
	{
		glDisable(GL_TEXTURE_2D);
		DrawGLSolidPoly(fa->drawpolys);
		glEnable(GL_TEXTURE_2D);
	}
	else if (fa->flags & SURF_DRAWTILED)
	{
		DrawGLPolyScroll(fa, currententity);
	}
	else
	{
#if HLGBX_PS2GL
		DrawGLPoly(fa->drawpolys);
#else
		DrawGLPolyArrays(fa->drawpolys);
#endif
	}

#if !HLGBX_PS2GL
	gl_texturescale = 0;
#endif

	if (fa->pdecals)
		R_AddDecalSurface(fa);

	if (!GL_SurfaceHasLightmap(fa))
		return;

	// add the poly to the proper lightmap chain

	fa->drawpolys->chain = lightmap_polys[fa->lightmaptexturenum];
	lightmap_polys[fa->lightmaptexturenum] = fa->drawpolys;

	// check for lightmap modification
	for (maps = 0; maps < MAXLIGHTMAPS && fa->styles[maps] != 255;
		 maps++)
	{
		if (d_lightstylevalue[fa->styles[maps]] != fa->cached_light[maps])
			goto dynamic;
	}

	if (fa->dlightframe == r_framecount	// dynamic this frame
		|| fa->cached_dlight)			// dynamic previously
	{
	dynamic:
		if (r_dynamic.value)
		{
			lightmap_modified[fa->lightmaptexturenum] = TRUE;
			GL_CreateSurfaceLightmap(fa, localClient);
		}
	}
}

/*
=================
R_SetRenderMode
=================
*/
void R_SetRenderMode( cl_entity_t* pEntity )
{
	switch (pEntity->rendermode)
	{
	case kRenderNormal:
		glColor4f(1, 1, 1, 1);
		break;
	case kRenderTransColor:
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		glEnable(GL_BLEND);
		break;
	case kRenderTransAlpha:
		glEnable(GL_ALPHA_TEST);
		glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		glColor4f(1, 1, 1, 1);
		glDisable(GL_BLEND);
		glAlphaFunc(GL_GREATER, gl_alphamin.value);
		break;
	case kRenderTransAdd:
		glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		glBlendFunc(GL_ONE, GL_ONE);
		glColor4f(r_blend, r_blend, r_blend, 1);
		glDepthMask(GL_FALSE);
		glEnable(GL_BLEND);
		break;
	default:
		glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glColor4f(1, 1, 1, r_blend);
		glDepthMask(GL_FALSE);
		glEnable(GL_BLEND);
		break;
	}
}

/*
=================
R_DrawBrushModel
=================
*/
void R_DrawBrushModel( cl_entity_t* e, int localClient )
{
	int			i;
	int			k;
	vec3_t		mins, maxs;
	msurface_t* psurf;
	float		dot;
	mplane_t*	pplane;
	model_t*	clmodel;
	qboolean	rotated;

	currententity = e;
	currenttexture = -1;

	clmodel = e->model;

	if (e->angles[0] || e->angles[1] || e->angles[2])
	{
		rotated = TRUE;
		for (i = 0; i < 3; i++)
		{
			mins[i] = e->origin[i] - clmodel->radius;
			maxs[i] = e->origin[i] + clmodel->radius;
		}
	}
	else
	{
		rotated = FALSE;
		VectorAdd(e->origin, clmodel->mins, mins);
		VectorAdd(e->origin, clmodel->maxs, maxs);
	}

	if (R_CullBox(mins, maxs))
		return;

	glColor3f(1, 1, 1);
	memset(lightmap_polys, 0, sizeof(lightmap_polys));

	VectorSubtract(r_refdef.vieworg, e->origin, modelorg);
	if (rotated)
	{
		vec3_t	temp;
		vec3_t	forward, right, up;

		VectorCopy(modelorg, temp);
		AngleVectors(e->angles, forward, right, up);
		modelorg[0] = DotProduct(temp, forward);
		modelorg[1] = -DotProduct(temp, right);
		modelorg[2] = DotProduct(temp, up);
	}

	psurf = &clmodel->surfaces[clmodel->firstmodelsurface];

// calculate dynamic lighting for bmodel if it's not an
// instanced model
	if (clmodel->firstmodelsurface != 0 && !gl_flashblend.value)
	{
		for (k = 0; k < MAX_DLIGHTS; k++)
		{
			vec3_t saveOrigin;

			if ((cl_dlights[k].die < cl[localClient].time) ||
				(!cl_dlights[k].radius))
				continue;

			VectorCopy(cl_dlights[k].origin, saveOrigin);
			VectorSubtract(cl_dlights[k].origin, e->origin, cl_dlights[k].origin);

			R_MarkLights(&cl_dlights[k], 1 << k,
				clmodel->nodes + clmodel->hulls[0].firstclipnode);

			VectorCopy(saveOrigin, cl_dlights[k].origin);
		}
	}

	glPushMatrix();

	R_RotateForEntity(e);
#if HLGBX_PS2GL
	R_SetPolyClip();
#endif
	R_SetRenderMode(e);

	//
	// draw texture
	//
	for (i = 0; i < clmodel->nummodelsurfaces; i++, psurf++)
	{
		// find which side of the node we are on
		pplane = psurf->plane;

		if (psurf->flags & SURF_DRAWTURB)
		{
			if (pplane->type != PLANE_Z)
				continue;
			if (psurf->flags & SURF_PLANEBACK)
				continue;
			if ((mins[2] + 1.0f) >= pplane->dist)
				continue;

			R_RenderBrushPoly(psurf, localClient);
			continue;
		}

		dot = DotProduct(modelorg, pplane->normal) - pplane->dist;

		// draw the polygon
		if (((psurf->flags & SURF_PLANEBACK) && (dot < -BACKFACE_EPSILON)) ||
			(!(psurf->flags & SURF_PLANEBACK) && (dot > BACKFACE_EPSILON)))
		{
			R_RenderBrushPoly(psurf, localClient);
		}
	}

	if (currententity->rendermode != kRenderNormal)
	{
		glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
		glDisable(GL_BLEND);
	}

	if (currententity->rendermode == kRenderTransAlpha)
	{
		glDisable(GL_ALPHA_TEST);
		R_BlendLightmaps();
	}
	else
	{
		R_DrawDecals();

		if (currententity->rendermode == kRenderNormal)
		{
			R_BlendLightmaps();
		}
	}

	glPopMatrix();
#if HLGBX_PS2GL
	R_SetPolyClip();
#endif

	glDepthMask(GL_TRUE);
	glDisable(GL_ALPHA_TEST);
	glAlphaFunc(GL_NOTEQUAL, 0);
	glDisable(GL_BLEND);
}

/*
=============================================================

	WORLD MODEL

=============================================================
*/

/*
================
R_RecursiveWorldNode
================
*/
void R_RecursiveWorldNode( mnode_t* node, int localClient )
{
	int			c, side;
	mplane_t* plane;
	msurface_t* surf, ** mark;
	mleaf_t* pleaf;
	float		dot;

	if (node->contents == CONTENTS_SOLID)
		return;		// solid

	if (NODE_VISFRAME(node, localClient) != r_visframecount[localClient])
		return;
	if (R_CullBox(node->mins, node->maxs))
		return;

	// if a leaf node, draw stuff
	if (node->contents < 0)
	{
		pleaf = (mleaf_t*)node;

		mark = pleaf->firstmarksurface;
		c = pleaf->nummarksurfaces;

		if (c)
		{
			do
			{
				(*mark)->visframe = r_framecount;
				mark++;
			} while (--c);
		}

		// deal with model fragments in this leaf
		if (pleaf->efrags)
			R_StoreEfrags(&pleaf->efrags, localClient);

		return;
	}

// node is just a decision point, so go down the apropriate sides

// find which side of the node we are on
	plane = node->plane;

	switch (plane->type)
	{
	case PLANE_X:
		dot = modelorg[0] - plane->dist;
		break;
	case PLANE_Y:
		dot = modelorg[1] - plane->dist;
		break;
	case PLANE_Z:
		dot = modelorg[2] - plane->dist;
		break;
	default:
		dot = DotProduct(modelorg, plane->normal) - plane->dist;
		break;
	}

	if (dot >= 0)
		side = 0;
	else
		side = 1;

// recurse down the children, front side first
	R_RecursiveWorldNode(node->children[side], localClient);

// draw stuff
	c = node->numsurfaces;

	if (c)
	{
		surf = cl[localClient].worldmodel->surfaces + node->firstsurface;

		if (dot < 0 - BACKFACE_EPSILON)
			side = SURF_PLANEBACK;
		else if (dot > BACKFACE_EPSILON)
			side = 0;
		{
			for (; c; c--, surf++)
			{
				if (surf->visframe != r_framecount)
					continue;

				if (surf->flags & SURF_DONTWARP)
					continue;

				// don't backface underwater surfaces, because they warp
				if (!(surf->flags & SURF_UNDERWATER) && ((dot < 0) ^ !!(surf->flags & SURF_PLANEBACK)))
					continue;		// wrong side

				// if sorting by texture, just store it out
				SURF_TEXTURECHAIN(surf) = surf->texture->texturechain;
				surf->texture->texturechain = surf;
			}
		}

	}

// recurse down the back side
	R_RecursiveWorldNode(node->children[!side], localClient);
}

void DrawTextureChains( int localClient );

/*
=============
R_DrawWorld
=============
*/
void R_DrawWorld( int localClient )
{
	cl_entity_t ent;

	r_blend = 1.0f;

	memset(&ent, 0, sizeof(ent));
	ent.model = cl[localClient].worldmodel;

	VectorCopy(r_refdef.vieworg, modelorg);

	ent.rendercolor.r = gWaterColor.r;
	ent.rendercolor.g = gWaterColor.g;
	ent.rendercolor.b = gWaterColor.b;

	currententity = &ent;
	currenttexture = -1;

	glColor3f(1, 1, 1);
	memset(lightmap_polys, 0, sizeof(lightmap_polys));

#if HLGBX_PS2GL
	R_SetPolyClip();
#endif

	R_ClearSkyBox();

	R_RecursiveWorldNode(cl[localClient].worldmodel->nodes, localClient);
	gDecalSurfCount = 0;

	DrawTextureChains(localClient);

	S_ExtraUpdate(localClient);

	R_DrawDecals();

	R_BlendLightmaps();
}

/*
===============
R_MarkLeaves
===============
*/
void R_MarkLeaves( int localClient )
{
	byte* vis;
	mnode_t* node;
	int		i;
	byte	solid[4096];

	if (r_oldviewleaf[localClient] == r_viewleaf[localClient] && !r_novis.value)
		return;

	if (mirror)
		return;

	r_visframecount[localClient]++;
	r_oldviewleaf[localClient] = r_viewleaf[localClient];

	if (r_novis.value)
	{
		vis = solid;
		memset(solid, 0xff, (cl[localClient].worldmodel->numleafs + 7) >> 3);
	}
	else
		vis = Mod_LeafPVS(r_viewleaf[localClient], cl[localClient].worldmodel);

	for (i = 0; i < cl[localClient].worldmodel->numleafs; i++)
	{
		if (vis[i >> 3] & (1 << (i & 7)))
		{
			node = (mnode_t*)&cl[localClient].worldmodel->leafs[i + 1];
			do
			{
				if (NODE_VISFRAME(node, localClient) == r_visframecount[localClient])
					break;
				NODE_VISFRAME(node, localClient) = r_visframecount[localClient];
				node = node->parent;
			} while (node);
		}
	}
}

/*
=============================================================================

  LIGHTMAP ALLOCATION

=============================================================================
*/

/*
============
AllocBlock

returns a texture number and the position inside it
============
*/
int AllocBlock( int w, int h, int* x, int* y )
{
	int		i, j;
	int		best, best2;
	int		texnum;

	for (texnum = 0; texnum < MAX_LIGHTMAPS; texnum++)
	{
		best = BLOCK_HEIGHT;

		for (i = 0; i < BLOCK_WIDTH - w; i++)
		{
			best2 = 0;

			for (j = 0; j < w; j++)
			{
				if (allocated[texnum][i + j] >= best)
					break;
				if (allocated[texnum][i + j] > best2)
					best2 = allocated[texnum][i + j];
			}
			if (j == w)
			{	// this is a valid spot
				*x = i;
				*y = best = best2;
			}
		}

		if (best + h > BLOCK_HEIGHT)
			continue;

		for (i = 0; i < w; i++)
			allocated[texnum][*x + i] = best + h;

		return texnum;
	}

	Sys_Error("AllocBlock: full");
	return 0;
}

mvertex_t* r_pcurrentvertbase;
model_t* currentmodel;

/*
========================
GL_SurfaceDisplayListSize
========================
*/
int GL_SurfaceDisplayListSize( int numverts )
{
	return offsetof(glpoly_t, verts) + sizeof(float) *
		(GL_SurfaceVectorSize(numverts, 3) + 2 * GL_SurfaceVectorSize(numverts, 2));
}

/*
================
BuildSurfaceDisplayList
================
*/
void BuildSurfaceDisplayList( msurface_t* fa, glpoly_t* poly )
{
	int			i, j, lindex, lnumverts;
	medge_t*	pedges, * r_pedge;
	float*		vec;
	float*		verts;
	float*		st;
	float*		lightst;
	float		s, t;

// reconstruct the polygon
	pedges = currentmodel->edges;
	lnumverts = fa->numedges;

	for (i = 0; i < 2; i++)
	{
		j = i ? fa->texture->height : fa->texture->width;
		lindex = fa->texturemins[i];
		fa->texturemins[i] = lindex % j;
		fa->vecs[i][3] -= lindex - fa->texturemins[i];
	}

	//
	// draw texture
	//
	poly->next = fa->drawpolys;
	poly->flags = fa->flags;
	fa->drawpolys = poly;
	poly->numverts = lnumverts;

	verts = poly->verts;
	st = verts + GL_SurfaceVectorSize(lnumverts, 3);
	lightst = st + GL_SurfaceVectorSize(lnumverts, 2);

	for (i = 0; i < lnumverts; i++)
	{
		lindex = currentmodel->surfedges[fa->firstedge + i];

		if (lindex > 0)
		{
			r_pedge = &pedges[lindex];
			vec = r_pcurrentvertbase[r_pedge->v[0]].position;
		}
		else
		{
			r_pedge = &pedges[-lindex];
			vec = r_pcurrentvertbase[r_pedge->v[1]].position;
		}

		j = GL_PolyVertex(lnumverts, i);

		s = DotProduct(vec, fa->vecs[0]) + fa->vecs[0][3];
		t = DotProduct(vec, fa->vecs[1]) + fa->vecs[1][3];

		VectorCopy(vec, verts + j * 3);
		st[j * 2] = s / fa->texture->width;
		st[j * 2 + 1] = t / fa->texture->height;

		//
		// lightmap texture coordinates
		//
		s -= fa->texturemins[0];
		s += fa->light_s * 16;
		s += 8;
		s /= BLOCK_WIDTH * 16;

		t -= fa->texturemins[1];
		t += fa->light_t * 16;
		t += 8;
		t /= BLOCK_HEIGHT * 16;

		lightst[j * 2] = s;
		lightst[j * 2 + 1] = t;
	}
}

/*
========================
GL_AllocSurfaceDisplayLists
========================
*/
void GL_AllocSurfaceDisplayLists( int size )
{
	r_surfacedisplaybytes = size;
	r_surfacedisplaylist = Hunk_AllocName(size, "SurfaceDisplayList");
}

/*
========================
GL_CreateSurfaceLightmap
========================
*/
void GL_CreateSurfaceLightmap( msurface_t* surf, int localClient )
{
	byte* base;

	if (!GL_SurfaceHasLightmap(surf))
		return;

	base = lightmaps + surf->lightmaptexturenum * lightmap_bytes * BLOCK_WIDTH * BLOCK_HEIGHT;
	base += (surf->light_t * BLOCK_WIDTH + surf->light_s) * lightmap_bytes;
	R_BuildLightMap(surf, base, BLOCK_WIDTH * lightmap_bytes, localClient);
}

/*
========================
GL_ClearLightmapBlocks
========================
*/
void GL_ClearLightmapBlocks( void )
{
	memset(allocated, 0, sizeof(allocated));
}

/*
========================
GL_AllocSurfaceLightmap
========================
*/
void GL_AllocSurfaceLightmap( msurface_t* surf )
{
	int		smax, tmax;

	if (!GL_SurfaceHasLightmap(surf))
		return;

	smax = (surf->extents[0] >> 4) + 1;
	tmax = (surf->extents[1] >> 4) + 1;

	surf->lightmaptexturenum = AllocBlock(smax, tmax, &surf->light_s, &surf->light_t);
}

/*
========================
GL_AllocLightmaps
========================
*/
void GL_AllocLightmaps( void )
{
	int		count;

	gl_lightmap_format = GL_RGBA;

	if (COM_CheckParm("-lm_1"))
		gl_lightmap_format = GL_LUMINANCE;
	if (COM_CheckParm("-lm_a"))
		gl_lightmap_format = GL_ALPHA;
	if (COM_CheckParm("-lm_i"))
		gl_lightmap_format = GL_INTENSITY;
	if (COM_CheckParm("-lm_2"))
		gl_lightmap_format = GL_RGBA4;
	if (COM_CheckParm("-lm_4"))
		gl_lightmap_format = GL_RGBA;

	switch (gl_lightmap_format)
	{
	case GL_RGBA:
		lightmap_bytes = 4;
		lightmap_used = gl_monolights.value ? 4 : 3;
		break;
	case GL_RGBA4:
		lightmap_bytes = 2;
		lightmap_used = 2;
		break;
	case GL_LUMINANCE:
	case GL_INTENSITY:
	case GL_ALPHA:
		lightmap_bytes = 1;
		lightmap_used = 1;
		break;
	}

	for (count = 0; count < MAX_LIGHTMAPS; count++)
	{
		if (!allocated[count][0])
			break;		// no more used
	}

	lightmaps = Hunk_AllocName(count * BLOCK_WIDTH * BLOCK_HEIGHT * lightmap_bytes, "Lightmaps");
#if HLGBX_PS2GL
	lightmap_planes = Hunk_AllocName(count * 3 * BLOCK_WIDTH * BLOCK_HEIGHT, "LightmapPlanes");
#endif
}

/*
==================
GL_UploadLightmaps

Upload all lightmaps that were filled
==================
*/
void GL_UploadLightmaps( int count )
{
	int		i;
#if HLGBX_PS2GL
	int		j;

	for (i = 0; i < count; i++)
	{
		lightmap_modified[i] = FALSE;
		GL_SplitLightmap(i);
		if (!lightmap_planetextures[i][0])
			glGenTextures(3, lightmap_planetextures[i]);

		for (j = 0; j < 3; j++)
		{
			GL_Bind(lightmap_planetextures[i][j]);
			glColorTable(GL_TEXTURE_2D, GL_RGBA, LIGHTMAP_CLUT_SIZE, LIGHTMAP_CLUT_FORMAT, GL_UNSIGNED_BYTE, lightmap_clut);
			glTexImage2D(GL_TEXTURE_2D, 0, 1,
				BLOCK_WIDTH, BLOCK_HEIGHT, 0,
				GL_COLOR_INDEX, GL_UNSIGNED_BYTE, lightmap_planes + (i * 3 + j) * BLOCK_WIDTH * BLOCK_HEIGHT);
			glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
		}
	}

	FlushCache(WRITEBACK_DCACHE);
#else
	for (i = 0; i < count; i++)
	{
		lightmap_modified[i] = FALSE;
		GL_Bind(lightmap_textures + i);
		glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameterf(GL_TEXTURE_2D, GL_PS2_SEPARATE_RGB, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, lightmap_used,
			BLOCK_WIDTH, BLOCK_HEIGHT, 0,
			gl_lightmap_format, GL_UNSIGNED_BYTE, lightmaps + i * BLOCK_WIDTH * BLOCK_HEIGHT * lightmap_bytes);
	}
#endif
}

/*
==================
GL_BuildLightmaps

Builds the lightmap texture
with all the surfaces from all brush models
==================
*/
void GL_BuildLightmaps( int localClient )
{
	int		i, j, count;
	model_t* m;
	msurface_t* surf;
	byte*	drawlist;

	r_framecount = 1;		// no dlightcache

#if HLGBX_PS2GL
	GL_BuildLightmapClut();
#else
	if (!lightmap_textures)
	{
		lightmap_textures = texture_extension_number;
		texture_extension_number += MAX_LIGHTMAPS;
	}
#endif

	for (count = 0; count < MAX_LIGHTMAPS; count++)
	{
		if (!allocated[count][0])
			break;		// no more used
	}

	drawlist = r_surfacedisplaylist;
	for (j = 1; j < MAX_MODELS; j++)
	{
		m = cl[localClient].model_precache[j];
		if (!m)
			break;
		if (m->name[0] == '*')
			continue;
		r_pcurrentvertbase = m->vertexes;
		currentmodel = m;
		for (i = 0; i < m->numsurfaces; i++)
		{
			surf = m->surfaces + i;
			GL_CreateSurfaceLightmap(surf, localClient);
			if (surf->flags & (SURF_DRAWTURB | SURF_DONTWARP))
				continue;

			surf->drawpolys = NULL;
			BuildSurfaceDisplayList(surf, (glpoly_t*)drawlist);
			drawlist += GL_SurfaceDisplayListSize(surf->numedges);
		}
	}

	GL_UploadLightmaps(count);
}

//-----------------------------------------------------------------------------
//
// Decal system
//
//-----------------------------------------------------------------------------

#define DECAL_VERTEX_CACHE		256
#define VERTEXSIZE				7

typedef struct
{
	int			index;
	float		verts[4][VERTEXSIZE];
} decalvertcache_t;

decal_t			gDecalPool[MAX_DECALS];
int				gDecalCount;					// Pool index
int				gDecalOverlapLimit = MAX_DECALS;
vec3_t			gDecalPos;

model_t*		gDecalModel = NULL;
texture_t*		gDecalTexture = NULL;
int				gDecalSize, gDecalIndex;
int				gDecalFlags, gDecalEntity;

decalvertcache_t gDecalVertexCache[DECAL_VERTEX_CACHE];

void R_DecalCreate( msurface_t* psurface, int textureIndex, float scale, float x, float y );

#define DECAL_DISTANCE			4

// Empirically determined constants for minimizing overalpping decals
#define MAX_OVERLAP_DECALS		4
#define DECAL_OVERLAP_DIST		8


/*
============
R_DecalInit

Init the decal pool
============
*/
void R_DecalInit( void )
{
	int i;

	memset(gDecalPool, 0, sizeof(gDecalPool));
	gDecalCount = 0;

	for (i = 0; i < DECAL_VERTEX_CACHE; i++)
		gDecalVertexCache[i].index = -1;
}


/*
=================
R_DecalCacheClear
=================
*/
void R_DecalCacheClear( decal_t* pdecal )
{
	int index;
	decalvertcache_t* cache;

	index = pdecal - gDecalPool;
	cache = &gDecalVertexCache[index & (DECAL_VERTEX_CACHE - 1)];

	if (cache->index == index)
		cache->index = -1;
}


/*
=============
R_DecalUnlink

Unlink pdecal from any surface it's attached to
=============
*/
void R_DecalUnlink( decal_t* pdecal )
{
	decal_t* tmp;

	R_DecalCacheClear(pdecal);

	if (pdecal->psurface)
	{
		if (pdecal->psurface->pdecals == pdecal)
		{
			pdecal->psurface->pdecals = pdecal->pnext;
		}
		else
		{
			tmp = pdecal->psurface->pdecals;
			if (!tmp)
			{
				Sys_Error("Bad decal list");
				return;
			}

			while (tmp->pnext)
			{
				if (tmp->pnext == pdecal)
				{
					tmp->pnext = pdecal->pnext;
					break;
				}

				tmp = tmp->pnext;
			}
		}
	}

	pdecal->psurface = NULL;
}


/*
============
R_DecalAlloc

Just reuse next decal in list
A decal that spans multiple surfaces will use multiple decal_t pool entries, as each surface needs
it's own.
============
*/
decal_t* R_DecalAlloc( decal_t* pdecal )
{
	int limit;

	limit = MAX_DECALS;
	if (r_decals.value < limit)
		limit = r_decals.value;
	if (limit <= 0)
		return NULL;

	if (!pdecal)
	{
		int count;

		count = 0;		// Check for the odd possiblity of infinte loop
		do
		{
			gDecalCount++;
			if (gDecalCount >= limit)
				gDecalCount = 0;
			pdecal = gDecalPool + gDecalCount;	// reuse next decal
			count++;
		} while ((pdecal->flags & FDECAL_PERMANENT) && count < limit);
	}

	// If decal is already linked to a surface, unlink it.
	R_DecalUnlink(pdecal);

	return pdecal;
}


/*
================
R_DecalRemoveAll

remove all decals
================
*/
void R_DecalRemoveAll( int textureIndex )
{
	int i;
	decal_t* pDecal;

	for (i = 0; i < MAX_DECALS; i++)
	{
		pDecal = &gDecalPool[i];

		if (pDecal->texture == textureIndex)
		{
			R_DecalUnlink(pDecal);
			memset(pDecal, 0, sizeof(decal_t));
		}
	}
}

/*
==================
R_DecalOrientation
==================
*/
void R_DecalOrientation( msurface_t* psurf )
{
	vec3_t normal, cross;
	float dot;

	VectorCopy(psurf->plane->normal, normal);
	if (psurf->flags & SURF_PLANEBACK)
		VectorSubtract(vec3_origin, normal, normal);

	CrossProduct(psurf->vecs[0], normal, cross);
	if (DotProduct(cross, psurf->vecs[1]) < 0)
		gDecalFlags |= FDECAL_HFLIP;
	else
		gDecalFlags &= ~FDECAL_HFLIP;

	CrossProduct(psurf->vecs[1], normal, cross);
	dot = DotProduct(cross, psurf->vecs[0]);
	if (gDecalFlags & FDECAL_HFLIP)
		dot = -dot;
	if (dot > 0)
		gDecalFlags |= FDECAL_VFLIP;
	else
		gDecalFlags &= ~FDECAL_VFLIP;
}

/*
============
R_DecalNode

iterate over all surfaces on a node, looking for surfaces to decal
============
*/
void R_DecalNode( mnode_t* node )
{
	mplane_t* splitplane;
	float		dist;

	if (!node)
		return;

	if (node->contents < 0)
		return;

	splitplane = node->plane;
	dist = DotProduct(gDecalPos, splitplane->normal) - splitplane->dist;

	// This is arbitrarily set to 10 right now.  In an ideal world we'd have the
	// exact surface but we don't so, this tells me which planes are "sort of
	// close" to the gunshot -- the gunshot is actually 4 units in front of the
	// wall (see dlls\weapons.cpp). We also need to check to see if the decal
	// actually intersects the texture space of the surface, as this method tags
	// parallel surfaces in the same node always.
	// JAY: This still tags faces that aren't correct at edges because we don't
	// have a surface normal

	if (dist > gDecalSize)
	{
		R_DecalNode(node->children[0]);
	}
	else if (dist < -gDecalSize)
	{
		R_DecalNode(node->children[1]);
	}
	else
	{
		if (dist < DECAL_DISTANCE && dist > -DECAL_DISTANCE)
		{
			int			w, h;
			float		s, t, scale;
			msurface_t* surf;
			int			i;

			surf = gDecalModel->surfaces + node->firstsurface;

			// iterate over all surfaces in the node
			for (i = 0; i < node->numsurfaces; i++, surf++)
			{
				if (surf->flags & SURF_NODECALS)
					continue;

				if (!surf->texture || !surf->texture->width || !surf->texture->height)
					continue;

				scale = Length(surf->vecs[0]);
				if (scale == 0)
					continue;

				// project decal center into the texture space of the surface
				s = DotProduct(gDecalPos, surf->vecs[0]) + surf->vecs[0][3] - surf->texturemins[0];
				t = DotProduct(gDecalPos, surf->vecs[1]) + surf->vecs[1][3] - surf->texturemins[1];

				w = gDecalTexture->width * scale;
				h = gDecalTexture->height * scale;

				// move s,t to upper left corner
				s -= (w * 0.5f);
				t -= (h * 0.5f);

				if (s <= -w || t <= -h ||
					s > (surf->extents[0] + w) || t > (surf->extents[1] + h))
				{
					continue; // nope
				}

				scale = 1.0f / scale;
				s = (surf->texturemins[0] + s) / (float)surf->texture->width;
				t = (surf->texturemins[1] + t) / (float)surf->texture->height;

				if ((gDecalFlags & FDECAL_CUSTOM) && surf->plane)
					R_DecalOrientation(surf);

				// stamp it
				R_DecalCreate(surf, gDecalIndex, scale, s, t);
			}
		}

		R_DecalNode(node->children[0]);
		R_DecalNode(node->children[1]);
	}
}

/*
============
DecalListAdd
============
*/
int DecalListAdd( DECALLIST* pList, int count )
{
	int			i;
	vec3_t		tmp;
	DECALLIST* pdecal;

	pdecal = pList + count;
	for (i = 0; i < count; i++)
	{
		if (pdecal->name == pList[i].name &&
			pdecal->entityIndex == pList[i].entityIndex)
		{
			VectorSubtract(pdecal->position, pList[i].position, tmp);	// Merge
			if (Length(tmp) < 2)	// UNDONE: Tune this '2' constant
				return count;
		}
	}

	// This is a new decal
	return count + 1;
}


typedef int (*qsortFunc_t)( const void *, const void * );

/*
=================
DecalDepthCompare
=================
*/
int DecalDepthCompare( const DECALLIST* elem1, const DECALLIST* elem2 )
{
	if (elem1->depth > elem2->depth)
		return -1;
	if (elem1->depth < elem2->depth)
		return 1;

	return 0;
}

/*
===============
DecalListCreate
===============
*/
int DecalListCreate( DECALLIST* pList, int localClient )
{
	int total = 0;
	int i, depth;

	if ((unsigned int)localClient >= MAX_LOCAL_CLIENTS || !cl[localClient].worldmodel)
		return 0;

	for (i = 0; i < MAX_DECALS; i++)
	{
		decal_t* decal = &gDecalPool[i];
		decal_t* pdecals;
		texture_t* ptexture;

		// Decal is in use and is not a custom decal
		if (!decal->psurface || (decal->flags & FDECAL_CUSTOM))
			continue;

		// compute depth
		pdecals = decal->psurface->pdecals;
		depth = 0;
		while (pdecals && pdecals != decal)
		{
			depth++;
			pdecals = pdecals->pnext;
		}
		pList[total].depth = depth;
		pList[total].flags = decal->flags;

		pList[total].entityIndex = R_DecalUnProject(decal, pList[total].position);
		if (pList[total].entityIndex < 0)
			continue;

		ptexture = Draw_DecalTexture(decal->texture);
		if (!ptexture)
			continue;
		pList[total].name = ptexture->name;

		// Check to see if the decal should be addedo
		total = DecalListAdd(pList, total);
	}

	// Sort the decals lowest depth first, so they can be re-applied in order
	qsort(pList, total, sizeof(DECALLIST), (qsortFunc_t)DecalDepthCompare);

	return total;
}
// ---------------------------------------------------------

/*
==================
R_DecalServerModel
==================
*/
model_t* R_DecalServerModel( int entity )
{
	int index;

	if (!sv.edicts || entity < 0 || entity >= sv.num_edicts)
		return NULL;

	index = sv.edicts[entity].v.modelindex;
	if (index <= 0 || index >= MAX_MODELS)
		return NULL;

	return sv.models[index];
}

/*
================
R_DecalUnProject
================
*/
int R_DecalUnProject( decal_t* pdecal, vec_t* position )
{
	float s, t;
	float scale;
	float inverseScale;
	msurface_t* psurf;
	texture_t* ptexture;
	int entityIndex = 0;

	if (!pdecal || !pdecal->psurface)
		return -1;

	psurf = pdecal->psurface;
	ptexture = Draw_DecalTexture(pdecal->texture);
	if (!ptexture || !psurf->texture || !psurf->plane)
		return -1;

	s = (float)psurf->texture->width * pdecal->dx - (float)psurf->texturemins[0];
	t = (float)psurf->texture->height * pdecal->dy - (float)psurf->texturemins[1];

	scale = Length(psurf->vecs[0]) * 0.5f;

	s = (float)ptexture->width * scale + s + (float)psurf->texturemins[0] - psurf->vecs[0][3];
	t = (float)ptexture->height * scale + t + (float)psurf->texturemins[1] - psurf->vecs[1][3];

	inverseScale = fabsf(Length(psurf->vecs[0]));

	if (inverseScale != 0.0f)
		inverseScale = (1.0f / inverseScale) * (1.0f / inverseScale);

	VectorScale(psurf->vecs[0], s * inverseScale, position);

	VectorMA(position, t * inverseScale, psurf->vecs[1], position);
	VectorMA(position, psurf->plane->dist, psurf->plane->normal, position);

	entityIndex = pdecal->entityIndex;

	if (pdecal->entityIndex)
	{
		hull_t* phull;
		vec3_t temp;
		edict_t* pEdict;
		model_t* pModel = NULL;

		pEdict = &sv.edicts[entityIndex];
		pModel = R_DecalServerModel(entityIndex);

		// Make sure it's a brush model
		if (!pModel || pModel->type != mod_brush)
			return 0;

		if (pEdict->v.angles[0] || pEdict->v.angles[1] || pEdict->v.angles[2])
		{
			vec3_t forward, right, up;

			AngleVectorsTranspose(pEdict->v.angles, forward, right, up);

			VectorCopy(position, temp);
			position[0] = DotProduct(temp, forward);
			position[1] = DotProduct(temp, right);
			position[2] = DotProduct(temp, up);
		}

		if (pModel->firstmodelsurface)
		{
			phull = &pModel->hulls[0]; // always use #0 hull
			VectorAdd(pEdict->v.origin, phull->clip_mins, temp);
			VectorAdd(temp, position, position);
		}
	}

	return entityIndex;
}


/*
=============
R_DecalShoot_

Shoots a decal onto the surface of the BSP.  position is the center of the decal in world coords
=============
*/
void R_DecalShoot_( texture_t* ptexture, int index, int entity, int modelIndex, const vec_t* position, int flags, int localClient )
{
	mnode_t* pnodes;
	cl_entity_t* pent;

	if ((unsigned int)localClient >= MAX_LOCAL_CLIENTS || entity < 0 || entity >= cl[localClient].num_entities)
		return;

	VectorCopy(position, gDecalPos);	// Pass position in global

	pent = NULL;
	if (cl_entities[localClient])
		pent = (cl_entity_t*)cl_entities[localClient] + entity;

	// Try all ways to get the model
	if (pent)
	{
		gDecalModel = pent->model;
		if (!gDecalModel)
		{
			if (modelIndex > 0 && modelIndex < MAX_MODELS)
				gDecalModel = cl[localClient].model_precache[modelIndex];

			if (!gDecalModel)
			{
				if (sv.active)
					gDecalModel = R_DecalServerModel(entity);
			}
		}
	}
	else
	{
		gDecalModel = NULL;
	}

	if (!pent || !gDecalModel || gDecalModel->type != mod_brush || !ptexture)
	{
		Con_DPrintf("Decals must hit mod_brush!\n");
		return;
	}

	if (!gDecalModel->nodes || !gDecalModel->surfaces)
		return;

	pnodes = gDecalModel->nodes;

	if (entity)
	{
		hull_t* phull;
		vec3_t temp;

		if (gDecalModel->firstmodelsurface)
		{
			phull = &gDecalModel->hulls[0]; // always use #0 hull

			VectorSubtract(position, phull->clip_mins, temp);
			VectorSubtract(temp, pent->origin, gDecalPos);

			if (phull->firstclipnode < 0 || phull->firstclipnode >= gDecalModel->numnodes)
				return;
			pnodes = pnodes + phull->firstclipnode;
		}

		if (pent->angles[0] || pent->angles[1] || pent->angles[2])
		{
			vec3_t forward, right, up;

			AngleVectors(pent->angles, forward, right, up);
			VectorCopy(gDecalPos, temp);

			gDecalPos[0] = DotProduct(temp, forward);
			gDecalPos[1] = -DotProduct(temp, right);
			gDecalPos[2] = DotProduct(temp, up);
		}
	}

	if (!(flags & FDECAL_CUSTOM))
		flags |= FDECAL_CLIPTEST;

	// More state used by R_DecalNode()
	gDecalEntity = entity;
	gDecalTexture = ptexture;
	gDecalIndex = index;
	gDecalFlags = flags;
	gDecalSize = ptexture->width >> 1;

	if (gDecalSize < (int)(ptexture->height >> 1))
		gDecalSize = ptexture->height >> 1;

	R_DecalNode(pnodes);
}

/*
============
R_DecalShoot

Shoots a decal onto the surface of the BSP.  position is the center of the decal in world coords
This is called from cl_parse.c, cl_tent.c
============
*/
void R_DecalShoot( int textureIndex, int entity, int modelIndex, const vec_t* position, int flags, int localClient )
{
	texture_t* ptexture;

	ptexture = Draw_DecalTexture(textureIndex);
	R_DecalShoot_(ptexture, textureIndex, entity, modelIndex, position, flags, localClient);
}

/*
==================
R_CustomDecalShoot
==================
*/
void R_CustomDecalShoot( texture_t* ptexture, int playernum, int entity, int modelIndex, const vec_t* position, int flags, int localClient )
{
	R_DecalShoot_(ptexture, ~playernum, entity, modelIndex, position, flags, localClient);
}

/*
================
R_DecalIntersect

Check for intersecting decals on this surface
================
*/
decal_t* R_DecalIntersect( msurface_t* psurf, int* pcount, float x, float y )
{
	decal_t* plist;
	decal_t* plast;
	int			dist;
	int			lastDist;
	int			dx, dy;
	texture_t* ptexture;
	float		w, h;
	float		maxWidth;
	qboolean	bPermanent;
	int			seen;

	plast = NULL;

	lastDist = 0xFFFF;
	*pcount = 0;

	seen = 0;
	if (gDecalOverlapLimit > r_decals.value)
		gDecalOverlapLimit = r_decals.value;

	maxWidth = (float)(gDecalTexture->width) * 1.5f;

	plist = psurf->pdecals;
	while (plist && seen <= gDecalOverlapLimit)
	{
		ptexture = Draw_DecalTexture(plist->texture);
		seen++;

		// Don't steal bigger decals and replace them with smaller decals
		// Don't steal permanent decals
		bPermanent = (plist->flags & FDECAL_PERMANENT);
		if (ptexture && !bPermanent)
		{
			if (maxWidth >= (float)ptexture->width)
			{
				w = abs((int)((gDecalTexture->width >> 1) + psurf->texture->width * x
					- (psurf->texture->width * plist->dx + (ptexture->width >> 1))));
				h = abs((int)((gDecalTexture->height >> 1) + psurf->texture->height * y
					- (psurf->texture->height * plist->dy + (ptexture->height >> 1))));

				// Now figure out the part of the projection that intersects plist's
				// clip box [0,0,1,1].
				if (h <= w)
				{
					dx = w;
					dy = h;
				}
				else
				{
					dx = h;
					dy = w;
				}

				// Figure out how much of this intersects the (0,0) - (1,1) bbox
				dist = (float)dx + (float)dy * 0.5f;
				if ((dist * plist->scale) < 8)
				{
					*pcount += 1;

					if (!plast || dist <= lastDist)
					{
						lastDist = dist;
						plast = plist;
					}
				}
			}
		}

		if (plist == plist->pnext)
			break;
		plist = plist->pnext;
	}

	return plast;
}

/*
=============
R_DecalCreate

Allocate and initialize a decal from the pool, on surface with offsets x, y
=============
*/
void R_DecalCreate( msurface_t* psurface, int textureIndex, float scale, float x, float y )
{
	decal_t* pdecal;
	decal_t* pold;
	int				count;

	pold = R_DecalIntersect(psurface, &count, x, y);

	if (count < MAX_OVERLAP_DECALS)
		pold = NULL;

	pdecal = R_DecalAlloc(pold);
	if (!pdecal)
		return;

	pdecal->texture = textureIndex;
	pdecal->flags = gDecalFlags;
	pdecal->dx = x;
	pdecal->dy = y;
	pdecal->pnext = NULL;

	if (psurface->pdecals)
	{
		pold = psurface->pdecals;

		while (pold->pnext)
			pold = pold->pnext;

		pold->pnext = pdecal;
	}
	else
	{
		psurface->pdecals = pdecal;
	}

	// Tag surface
	pdecal->psurface = psurface;

	// Set scaling
	pdecal->scale = scale;
	pdecal->entityIndex = gDecalEntity;
}

// clip edges
#define LEFT_EDGE			0
#define RIGHT_EDGE			1
#define TOP_EDGE			2
#define BOTTOM_EDGE			3

/*
============
Inside

Quick and dirty sutherland Hodgman clipper
Clip polygon to decal in texture space
JAY: This code is lame, change it later.  It does way too much work per frame
It can be made to recursively call the clipping code and only copy the vertex list once
============
*/
int Inside( const float* vert, int edge )
{
	switch (edge)
	{
		case LEFT_EDGE:
			if (vert[3] > 0.0f)
				return 1;
			return 0;

		case RIGHT_EDGE:
			if (vert[3] < 1.0f)
				return 1;
			return 0;

		case TOP_EDGE:
			if (vert[4] > 0.0f)
				return 1;
			return 0;

		case BOTTOM_EDGE:
			if (vert[4] < 1.0f)
				return 1;
			return 0;
	}

	return 0;
}

/*
============
Intersect
============
*/
void Intersect( const float* one, const float* two, int edge, float* out )
{
	float t;

	// t is the parameter of the line between one and two clipped to the edge
	// or the fraction of the clipped point between one & two
	// vert[3] is u
	// vert[4] is v
	// vert[5] is lightmap u
	// vert[6] is lightmap v
	// vert[0], vert[1], vert[2] is X, Y, Z


	if (edge < TOP_EDGE)
	{
		if (edge == LEFT_EDGE)
		{
			// left
			t = ((one[3] - 0) / (one[3] - two[3]));
			out[3] = 0;
		}
		else
		{
			// right
			t = ((one[3] - 1) / (one[3] - two[3]));
			out[3] = 1;
		}

		out[4] = one[4] + (two[4] - one[4]) * t;
	}
	else
	{
		if (edge == TOP_EDGE)
		{
			// top
			t = ((one[4] - 0) / (one[4] - two[4]));
			out[4] = 0;
		}
		else
		{
			// bottom
			t = ((one[4] - 1) / (one[4] - two[4]));
			out[4] = 1;
		}

		out[3] = one[3] + (two[3] - one[3]) * t;
	}

	out[0] = one[0] + (two[0] - one[0]) * t;
	out[1] = one[1] + (two[1] - one[1]) * t;
	out[2] = one[2] + (two[2] - one[2]) * t;
}

#define MAX_DECALCLIPVERT		32

float gDecalVerts[MAX_DECALCLIPVERT][VERTEXSIZE];
float gDecalClipVerts[MAX_DECALCLIPVERT][VERTEXSIZE];

/*
============
SHClip
============
*/
int SHClip( float* vert, int vertCount, float* out, int edge )
{
	int j, outCount;
	float* s, * p;

	if (vertCount <= 0)
		return 0;

	outCount = 0;

	s = &vert[(vertCount - 1) * VERTEXSIZE];
	for (j = 0; j < vertCount; j++)
	{
		p = &vert[j * VERTEXSIZE];
		if (outCount > MAX_DECALCLIPVERT - 2)
			return 0;

		if (Inside(p, edge))
		{
			if (Inside(s, edge))
			{
				memcpy(out, p, sizeof(*out) * VERTEXSIZE);
				outCount++;
				out += VERTEXSIZE;
			}
			else
			{
				Intersect(s, p, edge, out);
				out += VERTEXSIZE;
				outCount++;
				memcpy(out, p, sizeof(*out) * VERTEXSIZE);
				outCount++;
				out += VERTEXSIZE;
			}
		}
		else
		{
			if (Inside(s, edge))
			{
				Intersect(p, s, edge, out);
				out += VERTEXSIZE;
				outCount++;
			}
		}
		s = p;
	}

	return outCount;
}

/*
================
R_DecalVertsClip
================
*/
int R_DecalVertsClip( decal_t* plist, msurface_t* psurf, texture_t* ptexture )
{
	int i, j, outCount;
	float scalex, scaley;
	float* v;
	float* st;
	glpoly_t* p;

	p = psurf->drawpolys;
	if (!p || p->numverts < 3 || p->numverts > MAX_DECALCLIPVERT)
		return 0;
	if (!psurf->texture || !ptexture->width || !ptexture->height)
		return 0;

	scalex = (psurf->texture->width * plist->scale) / (float)ptexture->width;
	scaley = (psurf->texture->height * plist->scale) / (float)ptexture->height;

	for (j = 0; j < p->numverts; j++)
	{
		i = GL_PolyVertex(p->numverts, j);
		v = p->verts + i * 3;
		st = p->verts + GL_SurfaceVectorSize(p->numverts, 3) + i * 2;

		VectorCopy(v, gDecalVerts[j]);
		gDecalVerts[j][3] = (st[0] - plist->dx) * scalex;
		gDecalVerts[j][4] = (st[1] - plist->dy) * scaley;

		if (plist->flags & FDECAL_HFLIP)
			gDecalVerts[j][3] = 1 - gDecalVerts[j][3];
		if (plist->flags & FDECAL_VFLIP)
			gDecalVerts[j][4] = 1 - gDecalVerts[j][4];
	}

	// Clip the polygon to the decal texture space
	outCount = SHClip(gDecalVerts[0], p->numverts, gDecalClipVerts[0], LEFT_EDGE);
	outCount = SHClip(gDecalClipVerts[0], outCount, gDecalVerts[0], RIGHT_EDGE);
	outCount = SHClip(gDecalVerts[0], outCount, gDecalClipVerts[0], TOP_EDGE);
	outCount = SHClip(gDecalClipVerts[0], outCount, gDecalVerts[0], BOTTOM_EDGE);

	if (outCount && (plist->flags & FDECAL_CLIPTEST))
	{
		plist->flags &= ~FDECAL_CLIPTEST;
		if (outCount == 4)
		{
			for (j = 0; j < outCount; j++)
			{
				v = gDecalVerts[j];
				if ((v[3] != 0 && v[3] != 1) || (v[4] != 0 && v[4] != 1))
					break;
			}
			if (j == outCount)
				plist->flags |= FDECAL_NOCLIP;
		}
	}

	return outCount;
}

/*
==================
R_DecalVertsNoclip
==================
*/
float* R_DecalVertsNoclip( decal_t* plist, msurface_t* psurf, texture_t* ptexture, int* pcount )
{
	int index;
	decalvertcache_t* cache;

	index = plist - gDecalPool;
	cache = &gDecalVertexCache[index & (DECAL_VERTEX_CACHE - 1)];

	if (cache->index == index)
	{
		*pcount = 4;
		return cache->verts[0];
	}

	*pcount = R_DecalVertsClip(plist, psurf, ptexture);
	if (*pcount == 4)
	{
		cache->index = index;
		memcpy(cache->verts, gDecalVerts, sizeof(cache->verts));
		return cache->verts[0];
	}

	return gDecalVerts[0];
}

/*
====================
R_ClearDecalSurfaces
====================
*/
void R_ClearDecalSurfaces( void )
{
	gDecalSurfCount = 0;
}

/*
=================
R_AddDecalSurface
=================
*/
void R_AddDecalSurface( msurface_t* psurf )
{
	if (!psurf->pdecals)
		return;

	if (gDecalSurfCount == MAX_DECALSURFS)
	{
		Sys_Error("Too many decal surfaces!\n");
		return;
	}

	gDecalSurfs[gDecalSurfCount] = psurf;
	gDecalSurfCount++;
}

/*
============
R_DrawDecals

Renders all decals
============
*/
void R_DrawDecals( void )
{
	decal_t* plist; // decal list
	int	i, k, outCount;
#if HLGBX_PS2GL
	int	j;
#endif
	texture_t* ptexture;
	msurface_t* psurf;
	float* v;
	float* vlist;

	if (!r_drawdecals)
		return;

	if (gDecalSurfCount == 0)
		return;

	glEnable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glDepthMask(GL_FALSE);

	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(1.0f, gl_polyoffset.value);

	for (i = 0; i < gDecalSurfCount; i++)
	{
		psurf = gDecalSurfs[i];

		// Draw all decals
		for (plist = psurf->pdecals; plist; plist = plist->pnext)
		{
			ptexture = Draw_DecalTexture(plist->texture);
			if (!ptexture)
				continue;

			vlist = gDecalVerts[0];
			outCount = 0;

			if (!(plist->flags & FDECAL_NOCLIP))
				outCount = R_DecalVertsClip(plist, psurf, ptexture);
			if (plist->flags & FDECAL_NOCLIP)
				vlist = R_DecalVertsNoclip(plist, psurf, ptexture, &outCount);

			if (outCount)
			{
#if HLGBX_PS2GL
				GL_Bind(ptexture->gl_texturenum);

				glBegin(GL_TRIANGLE_STRIP);
				for (k = 0; k < outCount; k++)
				{
					j = GL_StripVertex(outCount, k);
					v = vlist + j * VERTEXSIZE;
					glTexCoord2f(v[3], v[4]);
					glVertex3fv(v);
				}
				glEnd();
#else
				if (currenttexture != ptexture->gl_texturenum)
				{
					GL_DrawBatch(&r_decalverts);
					GL_Bind(ptexture->gl_texturenum);
				}

				GL_AddToBatch(&r_decalverts, outCount, GS_PRIM_TRIANGLE_FAN, GL_ARRAYS_WHITE);
				for (k = 0, v = vlist; k < outCount; k++, v += VERTEXSIZE)
					GL_BatchVertex(&r_decalverts, v[3], v[4], gl_color, 1, v);
#endif
			}
		}
	}

#if !HLGBX_PS2GL
	GL_DrawBatch(&r_decalverts);
#endif

	glDisable(GL_POLYGON_OFFSET_FILL);

	glDisable(GL_ALPHA_TEST);
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);

	gDecalSurfCount = 0;
}

void DrawTextureChain( msurface_t* s, int localClient );

/*
================
DrawTextureChains
================
*/
void DrawTextureChains( int localClient )
{
	int		i;
	int		count;
	msurface_t* s;
	texture_t* t;

	currententity = (cl_entity_t*)cl_entities[localClient];
	count = 100;

	for (i = 0; i < cl[localClient].worldmodel->numtextures; i++)
	{
		t = &cl[localClient].worldmodel->textures[i];
		s = t->texturechain;
		if (!s)
			continue;
		if (i == skytexturenum)
		{
#if !HLGBX_PS2GL
			if (r_fogging)
			{
				glDisable(GL_FOG);
				GL_SetProgram(VU1_DRAWWORLD);
			}
#endif
			R_DrawSkyChain(s);
#if !HLGBX_PS2GL
			if (r_fogging)
			{
				glEnable(GL_FOG);
				GL_SetProgram(VU1_DRAWFOG);
			}
#endif
		}
		else
		{
			if ((s->flags & SURF_DRAWTURB) && r_wateralpha.value != 1.0f)
				continue;	// draw translucent water later
			DrawTextureChain(s, localClient);
		}

		t->texturechain = NULL;

		// don't let sound get messed up if going slow
		count--;
		if (!count)
		{
			count = 100;
			S_ExtraUpdate(localClient);
		}
	}
}

/*
================
R_DrawPoly
================
*/
void R_DrawPoly( glpoly_t* p, const float* st, float sOffset )
{
	int		i;
#if HLGBX_PS2GL
	static float	verts[2][MAX_POLYCLIP_VERTS][5];
	int		j, k, count, clipped, current;
	const float*	v;

	clipped = 0;
	for (i = 0; i < POLYCLIP_PLANES; i++)
	{
		count = 0;
		for (j = 0, v = p->verts; j < p->numverts; j++, v += 3)
		{
			if (DotProduct(v, r_polyclip[i]) + r_polyclip[i][3] < 0)
				count++;
		}

		if (count == p->numverts)
			return;
		if (count)
			clipped |= 1 << i;
	}

	if (!clipped && !sOffset)
	{
		glEnableClientState(GL_VERTEX_ARRAY);
		glEnableClientState(GL_TEXTURE_COORD_ARRAY);
		glVertexPointer(3, GL_FLOAT, 0, p->verts);
		glTexCoordPointer(2, GL_FLOAT, 0, st);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, p->numverts);
		glDisableClientState(GL_TEXTURE_COORD_ARRAY);
		glDisableClientState(GL_VERTEX_ARRAY);
		return;
	}

	count = p->numverts;
	if (count > MAX_POLYCLIP_VERTS)
		return;

	for (i = 0; i < count; i++)
	{
		j = GL_PolyVertex(count, i);
		VectorCopy(p->verts + j * 3, verts[0][i]);
		verts[0][i][3] = st[j * 2] + sOffset;
		verts[0][i][4] = st[j * 2 + 1];
	}

	current = 0;
	for (i = 0; i < POLYCLIP_PLANES; i++)
	{
		if (!(clipped & (1 << i)))
			continue;

		count = R_ClipPoly(verts[current], count, verts[current ^ 1], r_polyclip[i]);
		if (count < 3)
			return;
		current ^= 1;
	}

	glBegin(GL_TRIANGLE_STRIP);
	for (i = 0; i < count; i++)
	{
		k = GL_StripVertex(count, i);
		glTexCoord2f(verts[current][k][3], verts[current][k][4]);
		glVertex3fv(verts[current][k]);
	}
	glEnd();
#else
	glBegin(GL_POLYGON);
	for (i = 0; i < p->numverts; i++)
	{
		glTexCoord2f(st[i * 2] + sOffset, st[i * 2 + 1]);
		glVertex3fv(p->verts + i * 3);
	}
	glEnd();
#endif
}

/*
================
DrawTextureChain
================
*/
void DrawTextureChain( msurface_t* s, int localClient )
{
	msurface_t*	next;
	msurface_t*	second;
#if !HLGBX_PS2GL
	texture_t*	t;
	texture_t*	lasttexture;
	float		lastmipadjust;

	lasttexture = NULL;
	lastmipadjust = 0;
#endif

	second = NULL;

	for (; s; s = next)
	{
		next = SURF_TEXTURECHAIN(s);

		if (s->flags & (SURF_DRAWSKY | SURF_DONTWARP))
			continue;

		if (s->flags & (SURF_VERTEXLIT | SURF_DRAWTILED))
		{
			SURF_TEXTURECHAIN(s) = second;
			second = s;
		}
		else if (s->drawpolys)
		{
#if HLGBX_PS2GL
			GL_Bind(R_TextureAnimation(s)->gl_texturenum);
			DrawGLPoly(s->drawpolys);
#else
			t = R_TextureAnimation(s);
			if (t != lasttexture || s->mipadjust != lastmipadjust)
			{
				GL_FlushBatch();
				lasttexture = t;
				lastmipadjust = s->mipadjust;
				GL_Bind(t->gl_texturenum);
				GL_UploadCurrentTexture();
			}

			c_glpoly_starts++;
			c_glpoly_verts += s->drawpolys->numverts;

			gl_texturescale = s->mipadjust;
			gl_clientarrays = 1;
			R_SetPolyArrays(s->drawpolys, s->drawpolys->verts + GL_SurfaceVectorSize(s->drawpolys->numverts, 3));
			GL_BatchArrays(GL_ARRAYS_PACKED);
			gl_clientarrays = 0;
			gl_texturescale = 0;
#endif
		}

		if ((s->flags & SURF_VERTEXLIT) || !s->drawpolys)
			continue;

		if (GL_SurfaceHasLightmap(s))
			R_RenderDynamicLightmaps(s, localClient);

		if (s->pdecals)
			R_AddDecalSurface(s);
	}

#if !HLGBX_PS2GL
	GL_FlushBatch();
#endif

	for (s = second; s; s = SURF_TEXTURECHAIN(s))
	{
		if (s->flags & SURF_VERTEXLIT)
		{
			R_DrawVL(s);
		}
		else
		{
			GL_Bind(R_TextureAnimation(s)->gl_texturenum);
#if !HLGBX_PS2GL
			gl_texturescale = s->mipadjust;
#endif
			DrawGLPolyScroll(s, currententity);
#if !HLGBX_PS2GL
			gl_texturescale = 0;
#endif
		}
	}
}

/*
================
R_DrawVL
================
*/
void R_DrawVL( msurface_t* fa )
{
	int			i, j, k, maps;
	int			numverts, numstrips, count;
	int			smax, size, scale;
	unsigned	light[3];
	float		color[3], alpha, colorscale;
	float		s, t, x, y, z;
	byte*		lightmap;
	byte*		pSourcePalette;
	vlvertex_t*	verts;
	vlvertex_t*	v;
	unsigned short* strip;

	if (!r_drawvls || !fa->polys)
		return;

	switch (currententity->rendermode)
	{
	case kRenderTransColor:
	case kRenderTransTexture:
	case kRenderTransAlpha:
		alpha = r_blend;
		break;
	default:
		alpha = 1;
		break;
	}

	colorscale = 0.75f / 1023;

	smax = (fa->extents[0] >> 4) + 1;
	size = smax * ((fa->extents[1] >> 4) + 1) * 3;

	GL_Bind(R_TextureAnimation(fa)->gl_texturenum);
	GL_DisableMultitexture();
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glShadeModel(GL_SMOOTH);

	numverts = ((int*)fa->polys)[1];
	verts = (vlvertex_t*)((int*)fa->polys + 2);
	numstrips = *(int*)(verts + numverts);
	strip = (unsigned short*)((int*)(verts + numverts) + 1);

	if (fa->flags & SURF_DRAWTURB)
	{
		pSourcePalette = fa->texture->palette;
		if (pSourcePalette)
			D_SetFadeColor(pSourcePalette[12], pSourcePalette[13], pSourcePalette[14], pSourcePalette[16]);
	}

	for (i = 0; i < numstrips; i++)
	{
		count = *strip++;

		glBegin(GL_TRIANGLE_STRIP);
		for (j = 0; j < count; j++)
		{
			v = &verts[*strip++];

			light[0] = light[1] = light[2] = 255 * 256;
			if (fa->samples)
			{
				lightmap = fa->samples + 3 * (((v->light >> 8) & 0xFF) * smax + (v->light & 0xFF));

				light[0] = light[1] = light[2] = 0;
				for (maps = 0; maps < MAXLIGHTMAPS; maps++, lightmap += size)
				{
					if (maps && fa->styles[maps] == 255)
						continue;

					scale = maps ? d_lightstylevalue[fa->styles[maps]] : 264;
					for (k = 0; k < 3; k++)
						light[k] += lightmap[k] * scale;
				}
			}

			for (k = 0; k < 3; k++)
			{
				light[k] >>= 6;
				if (light[k] > 1023)
					light[k] = 1023;
				color[k] = lightgammatable[light[k]] * colorscale;
			}
			glColor4f(color[0], color[1], color[2], alpha);

			x = v->position[0];
			y = v->position[1];
			z = v->position[2];
			s = v->s;
			t = v->t;

			if (fa->flags & SURF_DRAWTURB)
			{
				s += turbwarp[(int)(x + cl[0].time * 40.743664f) & 255];
				t += turbwarp[(int)(y + cl[0].time * 52.998592f) & 255];
				z += (turbsin[(int)(cl[0].time * 160.0f + x + y) & 255]
					+ turbsin2[(int)(cl[0].time * 171.0f + x * 5.0f - y) & 255]) * currententity->scale;
			}

			glTexCoord2f(s, t);
			glVertex3f(x, y, z);
		}
		glEnd();

		if (!(count & 1))
			strip++;
	}

	glShadeModel(GL_FLAT);
	glColor4f(1, 1, 1, 1);
}
