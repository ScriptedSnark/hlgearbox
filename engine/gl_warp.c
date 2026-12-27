// gl_warp.c -- sky and water polygons

#if HLGBX_PS2GL
#include <GL/ps2gl.h>
#else
#include <GL/gl.h>
#endif
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "client.h"
#include "common.h"
#include "cvar.h"
#include "gl_tex.h"
#include "mathlib.h"
#include "qgl.h"
#include "render.h"
#include "sys.h"

#define	ON_EPSILON	0.1f			// point on plane side epsilon

#define	SIDE_FRONT	0
#define	SIDE_BACK	1
#define	SIDE_ON		2

#define TURBSCALE	(256.0f / (2 * (float)M_PI))

// *.psi image header
#define SKY_IMAGE_HEADER		32
#define SKY_IMAGE_PALETTE_SIZE	1024
#define SKY_IMAGE_INDEXED		2
#define SKY_IMAGE_RGBA			5
#define SKY_CLUT_FORMAT			0x8801

int		skytexturenum;

colorVec gWaterColor = { 130, 80, 50, 128 };	// a = fog density

// speed up sin calculations - Ed
float	turbsin[256];
float	turbsin2[256];
float	turbwarp[256];			// texture coordinates

/*
=============
R_InitTurb
=============
*/
void R_InitTurb( void )
{
	int		i;
	float	wave;

	for (i = 0; i < 256; i++)
	{
		wave = sinf(i / TURBSCALE);

		turbsin[i] = 8.0f + 8.0f * wave;
		turbsin2[i] = 6.4f + 6.4f * wave;
		turbwarp[i] = wave / 64;
	}
}

/*
=============
D_SetFadeColor

Set the color and fog parameters for a water surface
=============
*/
void D_SetFadeColor( int r, int g, int b, int fog )
{
	gWaterColor.r = r;
	gWaterColor.g = g;
	gWaterColor.b = b;
	gWaterColor.a = fog;
}

//===============================================================

#if HLGBX_PS2GL
GLuint	sky_texture_names[6];
#else
#define SKY_TEX		1001
#endif
int		gSkyTexNumber[6];

// 3dstudio environment map names
char*	suf[6] = { "rt", "bk", "lf", "ft", "up", "dn" };

short fgetLittleShort( const unsigned char* f )
{
	return f[0] + (f[1] << 8);
}

/*
==================
R_LoadSkys
==================
*/
void R_LoadSkys( void )
{
	int			i;
	char		name[64];
	byte*		image;
	byte*		palette;
	int			size, width, height;
	unsigned int	type;

	snprintf(name, sizeof(name), "gfx/env/%s%s.psi", cl_skyname.string, suf[0]);
	if (COM_PackedFileSize(name) <= 0)
		Cvar_Set("cl_skyname", "desert");

#if HLGBX_PS2GL
	if (!sky_texture_names[0])
		glGenTextures(6, sky_texture_names);
#endif

	for (i = 0; i < 6; i++)
	{
		snprintf(name, sizeof(name), "gfx/env/%s%s.psi", cl_skyname.string, suf[i]);

		image = COM_LoadFile(name, 1, &size);
		if (!image || size < SKY_IMAGE_HEADER)
			continue;

		type = CD_ReadWord(image + 20);
		width = image[24] | (image[25] << 8);
		height = image[26] | (image[27] << 8);

#if HLGBX_PS2GL
		gSkyTexNumber[i] = sky_texture_names[i];
#else
		gSkyTexNumber[i] = SKY_TEX + i;
#endif
		GL_Bind(gSkyTexNumber[i]);

		if (type == SKY_IMAGE_INDEXED && size >= SKY_IMAGE_HEADER + SKY_IMAGE_PALETTE_SIZE)
		{
			palette = image + SKY_IMAGE_HEADER;
			glColorTable(GL_TEXTURE_2D, GL_RGBA, 256, SKY_CLUT_FORMAT, GL_UNSIGNED_BYTE, palette);
			glTexImage2D(GL_TEXTURE_2D, 0, 1, width, height, 0, GL_COLOR_INDEX, GL_UNSIGNED_BYTE, palette + SKY_IMAGE_PALETTE_SIZE);
		}
		else if (type == SKY_IMAGE_RGBA)
		{
			glTexImage2D(GL_TEXTURE_2D, 0, 1, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image + SKY_IMAGE_HEADER);
		}

		glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	}
}

vec3_t	skyclip[6] = {
	{1,1,0},
	{1,-1,0},
	{0,-1,1},
	{0,1,1},
	{1,0,1},
	{-1,0,1}
};
int	c_sky;

// 1 = s, 2 = t, 3 = 2048
int	st_to_vec[6][3] =
{
	{3,-1,2},
	{-3,1,2},

	{1,3,2},
	{-1,-3,2},

	{-2,-1,3},		// 0 degrees yaw, look straight up
	{2,-1,-3}		// look straight down

//	{-1,2,3},
//	{1,2,-3}
};

// s = [0]/[2], t = [1]/[2]
int	vec_to_st[6][3] =
{
	{-2,3,1},
	{2,3,-1},

	{1,3,2},
	{-1,3,-2},

	{-2,-1,3},
	{-2,1,-3}

//	{-1,2,3},
//	{1,2,-3}
};

float	skymins[2][6], skymaxs[2][6];

/*
==============
DrawSkyPolygon
==============
*/
void DrawSkyPolygon( int nump, vec_t* vecs )
{
	int		i, j;
	vec3_t	v, av;
	float	s, t, dv;
	int		axis;
	float* vp;

	c_sky++;

	// decide which face it maps to
	VectorCopy(vec3_origin, v);
	for (i = 0, vp = vecs; i < nump; i++, vp += 3)
	{
		VectorAdd(vp, v, v);
	}
	av[0] = fabsf(v[0]);
	av[1] = fabsf(v[1]);
	av[2] = fabsf(v[2]);
	if (av[0] > av[1] && av[0] > av[2])
	{
		if (v[0] < 0)
			axis = 1;
		else
			axis = 0;
	}
	else if (av[1] > av[2] && av[1] > av[0])
	{
		if (v[1] < 0)
			axis = 3;
		else
			axis = 2;
	}
	else
	{
		if (v[2] < 0)
			axis = 5;
		else
			axis = 4;
	}

	// project new texture coords
	for (i = 0; i < nump; i++, vecs += 3)
	{
		j = vec_to_st[axis][2];
		if (j > 0)
			dv = vecs[j - 1];
		else
			dv = -vecs[-j - 1];

		j = vec_to_st[axis][0];
		if (j < 0)
			s = -vecs[-j - 1] / dv;
		else
			s = vecs[j - 1] / dv;
		j = vec_to_st[axis][1];
		if (j < 0)
			t = -vecs[-j - 1] / dv;
		else
			t = vecs[j - 1] / dv;

		if (s < skymins[0][axis])
			skymins[0][axis] = s;
		if (t < skymins[1][axis])
			skymins[1][axis] = t;
		if (s > skymaxs[0][axis])
			skymaxs[0][axis] = s;
		if (t > skymaxs[1][axis])
			skymaxs[1][axis] = t;
	}
}

#define	MAX_CLIP_VERTS	64
/*
==============
ClipSkyPolygon
==============
*/
void ClipSkyPolygon( int nump, vec_t* vecs, int stage )
{
	float* norm;
	float* v;
	qboolean	front, back;
	float	d, e;
	float	dists[MAX_CLIP_VERTS];
	int		sides[MAX_CLIP_VERTS];
	vec3_t	newv[2][MAX_CLIP_VERTS];
	int		newc[2];
	int		i, j;

	if (nump > MAX_CLIP_VERTS - 2)
	{
		Sys_Error("ClipSkyPolygon: MAX_CLIP_VERTS");
		return;
	}
	if (stage == 6)
	{	// fully clipped, so draw it
		DrawSkyPolygon(nump, vecs);
		return;
	}

	front = back = FALSE;
	norm = skyclip[stage];
	for (i = 0, v = vecs; i < nump; i++, v += 3)
	{
		d = DotProduct(v, norm);
		if (d > ON_EPSILON)
		{
			front = TRUE;
			sides[i] = SIDE_FRONT;
		}
		else if (d < ON_EPSILON)
		{
			back = TRUE;
			sides[i] = SIDE_BACK;
		}
		else
			sides[i] = SIDE_ON;
		dists[i] = d;
	}

	if (!front || !back)
	{	// not clipped
		ClipSkyPolygon(nump, vecs, stage + 1);
		return;
	}

	// clip it
	sides[i] = sides[0];
	dists[i] = dists[0];
	VectorCopy(vecs, (vecs + (i * 3)));
	newc[0] = newc[1] = 0;

	for (i = 0, v = vecs; i < nump; i++, v += 3)
	{
		switch (sides[i])
		{
		case SIDE_FRONT:
			VectorCopy(v, newv[0][newc[0]]);
			newc[0]++;
			break;
		case SIDE_BACK:
			VectorCopy(v, newv[1][newc[1]]);
			newc[1]++;
			break;
		case SIDE_ON:
			VectorCopy(v, newv[0][newc[0]]);
			newc[0]++;
			VectorCopy(v, newv[1][newc[1]]);
			newc[1]++;
			break;
		}

		if (sides[i] == SIDE_ON || sides[i + 1] == SIDE_ON || sides[i + 1] == sides[i])
			continue;

		d = dists[i] / (dists[i] - dists[i + 1]);
		for (j = 0; j < 3; j++)
		{
			e = v[j] + d * (v[j + 3] - v[j]);
			newv[0][newc[0]][j] = e;
			newv[1][newc[1]][j] = e;
		}
		newc[0]++;
		newc[1]++;
	}

	// continue
	ClipSkyPolygon(newc[0], newv[0][0], stage + 1);
	ClipSkyPolygon(newc[1], newv[1][0], stage + 1);
}

/*
=================
R_DrawSkyChain
=================
*/
void R_DrawSkyChain( msurface_t* s )
{
	msurface_t* fa;

	int		i;
	vec3_t	verts[MAX_CLIP_VERTS];
	glpoly_t* p;
	const float* v;

	c_sky = 0;

	// calculate vertex values for sky box

	for (fa = s; fa; fa = SURF_TEXTURECHAIN(fa))
	{
		for (p = fa->drawpolys; p; p = p->next)
		{
			if (p->numverts > MAX_CLIP_VERTS - 2)
			{
				Sys_Error("ClipSkyPolygon: MAX_CLIP_VERTS");
				return;
			}

			for (i = 0; i < p->numverts; i++)
			{
				v = p->verts + 3 * GL_PolyVertex(p->numverts, i);
				VectorSubtract(v, r_origin, verts[i]);
			}

			ClipSkyPolygon(p->numverts, verts[0], 0);
		}
	}

	R_DrawSkyBox();
}


/*
==============
R_ClearSkyBox
==============
*/
void R_ClearSkyBox( void )
{
	int		i;

	for (i = 0; i < 6; i++)
	{
		skymins[0][i] = skymins[1][i] = 9999;
		skymaxs[0][i] = skymaxs[1][i] = -9999;
	}
}


#define SQRT3INV		0.57735002f		// a little less than 1 / sqrt(3)

/*
============
MakeSkyVec
============
*/
void MakeSkyVec( float s, float t, int axis )
{
	vec3_t		v, b;
	int			j, k;
	float		width;

	width = movevars.zmax * SQRT3INV;

	if (s < -1)
		s = -1;
	else if (s > 1)
		s = 1;
	if (t < -1)
		t = -1;
	else if (t > 1)
		t = 1;

	b[0] = s * width;
	b[1] = t * width;
	b[2] = width;

	for (j = 0; j < 3; j++)
	{
		k = st_to_vec[axis][j];
		if (k < 0)
			v[j] = -b[-k - 1];
		else
			v[j] = b[k - 1];
		v[j] += r_origin[j];
	}

	// avoid bilerp seam
	s = (s + 1) * 0.5f;
	t = (t + 1) * 0.5f;

	if (s < 1.0f / 512)
		s = 1.0f / 512;
	else if (s > 511.0f / 512)
		s = 511.0f / 512;
	if (t < 1.0f / 512)
		t = 1.0f / 512;
	else if (t > 511.0f / 512)
		t = 511.0f / 512;

	t = 1.0f - t;
	glTexCoord2f(s, t);
	glVertex3fv(v);
}

#if HLGBX_PS2GL
#define SKY_GRID		0.25f

/*
=================
R_DrawSkyFace
=================
*/
void R_DrawSkyFace( int axis )
{
	float	s, t;
	float	s1, s2, t1, t2;

	for (s = -1; s < 1; s += SKY_GRID)
	{
		s1 = s > skymins[0][axis] ? s : skymins[0][axis];
		s2 = s + SKY_GRID < skymaxs[0][axis] ? s + SKY_GRID : skymaxs[0][axis];
		if (s1 >= s2)
			continue;

		for (t = -1; t < 1; t += SKY_GRID)
		{
			t1 = t > skymins[1][axis] ? t : skymins[1][axis];
			t2 = t + SKY_GRID < skymaxs[1][axis] ? t + SKY_GRID : skymaxs[1][axis];
			if (t1 >= t2)
				continue;

			glBegin(GL_QUADS);
			MakeSkyVec(s1, t1, axis);
			MakeSkyVec(s1, t2, axis);
			MakeSkyVec(s2, t2, axis);
			MakeSkyVec(s2, t1, axis);
			glEnd();
		}
	}
}
#endif

/*
=================
R_DrawSkyBox
=================
*/
int skytexorder[6] = { 0, 2, 1, 3, 4, 5 };
static int	gFakePlaneType[6] = { 1, -1, 2, -2, 3, -3 };
/*
============
R_DrawSkyBox
============
*/
void R_DrawSkyBox( void )
{
	int		i;
	vec3_t	normal;

	GL_DisableMultitexture();
	glDepthMask(GL_FALSE);

	for (i = 0; i < 6; i++)
	{
		if (skymins[0][i] >= skymaxs[0][i] || skymins[1][i] >= skymaxs[1][i])
			continue;

		VectorCopy(vec3_origin, normal);
		switch (gFakePlaneType[i])
		{
		case 1:
			normal[0] = 1;
			break;

		case -1:
			normal[0] = -1;
			break;

		case 2:
			normal[1] = 1;
			break;

		case -2:
			normal[1] = -1;
			break;

		case 3:
			normal[2] = 1;
			break;

		case -3:
			normal[2] = -1;
			break;
		}
		// Hack, try to find backfacing surfaces on the inside of the cube to avoid binding their texture
		if (DotProduct(vpn, normal) < (-1 + 0.70710678f))
			continue;

		GL_Bind(gSkyTexNumber[skytexorder[i]]);

		glColor3f(1, 1, 1);

		c_misc_starts++;
		c_misc_verts += 4;

#if HLGBX_PS2GL
		R_DrawSkyFace(i);
#else
		glBegin(GL_QUADS);
		MakeSkyVec(skymins[0][i], skymins[1][i], i);
		MakeSkyVec(skymins[0][i], skymaxs[1][i], i);
		MakeSkyVec(skymaxs[0][i], skymaxs[1][i], i);
		MakeSkyVec(skymaxs[0][i], skymins[1][i], i);
		glEnd();
#endif
	}

	glDepthMask(GL_TRUE);
}
