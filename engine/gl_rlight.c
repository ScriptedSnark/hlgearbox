// gl_rlight.c

#include <math.h>
#include <stddef.h>

typedef float vec3_t[3];
#include "const.h"
#include "client.h"
#include "mathlib.h"
#include "render.h"

#define MAXLIGHTMAPS	4

int	r_dlightframecount;


/*
==================
R_AnimateLight
==================
*/
void R_AnimateLight( void )
{
	int			i, j, k;

//
// light animations
// 'm' is normal light, 'a' is no light, 'z' is double bright
	i = (int)(cl[0].time * 10.0f);
	for (j = 0; j < MAX_LIGHTSTYLES; j++)
	{
		if (!cl_lightstyle[j].length)
		{
			d_lightstylevalue[j] = 256;
			continue;
		}
		k = i % cl_lightstyle[j].length;
		k = cl_lightstyle[j].map[k] - 'a';
		k = k * 22;
		d_lightstylevalue[j] = k;
	}
}

/*
=============================================================================

DYNAMIC LIGHTS

=============================================================================
*/

/*
===============
R_RenderDlights
===============
*/
void R_RenderDlights( void )
{
}

/*
=============
R_MarkLights
=============
*/
void R_MarkLights( dlight_t* light, int bit, mnode_t* node )
{
	mplane_t*	splitplane;
	float		dist;
	msurface_t* surf;
	int			i;

	if (node->contents < 0)
		return;

	splitplane = node->plane;
	dist = DotProduct(light->origin, splitplane->normal) - splitplane->dist;

	if (dist > light->radius)
	{
		R_MarkLights(light, bit, node->children[0]);
		return;
	}
	if (dist < -light->radius)
	{
		R_MarkLights(light, bit, node->children[1]);
		return;
	}

// mark the polygons
	surf = cl[0].worldmodel->surfaces + node->firstsurface;
	for (i = 0; i < node->numsurfaces; i++, surf++)
	{
		float rad;
		int minlight;
		int s, t;
		int smax, tmax;

		rad = light->radius - fabsf(dist);
		if (light->minlight > rad)
			continue;

		minlight = rad - light->minlight;

		// Project light center into texture coordinates
		s = DotProduct(light->origin, surf->vecs[0])
			+ surf->vecs[0][3] - surf->texturemins[0];
		t = DotProduct(light->origin, surf->vecs[1])
			+ surf->vecs[1][3] - surf->texturemins[1];

		smax = surf->extents[0];
		tmax = surf->extents[1];

		if (s <= -minlight || t <= -minlight || s > minlight + smax || t > minlight + tmax)
		{
			continue;
		}

		if (surf->dlightframe != r_dlightframecount)
		{
			surf->dlightframe = r_dlightframecount;
		}
		surf->dlightbits |= bit;
	}

	R_MarkLights(light, bit, node->children[0]);
	R_MarkLights(light, bit, node->children[1]);
}

/*
=============
R_PushDlights
=============
*/
void R_PushDlights( void )
{
	int		i;
	dlight_t* l;

	r_dlightframecount = r_framecount + 1;	// because the count hasn't
											//  advanced yet for this frame
	l = cl_dlights;

	for (i = 0; i < MAX_DLIGHTS; i++, l++)
	{
		if (l->die < cl[0].time || !l->radius)
			continue;
		R_MarkLights(l, 1 << i, cl[0].worldmodel->nodes);
	}
}


/*
=============================================================================

LIGHT SAMPLING

=============================================================================
*/

mplane_t* lightplane;
vec3_t			lightspot;

/*
===================
RecursiveLightPoint
===================
*/
colorVec RecursiveLightPoint( mnode_t* node, const vec_t* start, const vec_t* end )
{
	colorVec	c;
	float		front, back, frac;
	int			side;
	mplane_t* plane;
	vec3_t		mid;
	msurface_t* surf;
	int			s, t, ds, dt;
	int			i;
	color24* lightmap;
	unsigned	scale;
	int			maps;

	if (node->contents < 0)		// didn't hit anything
	{
	// clear to no light
		c.r = c.g = c.b = c.a = 0;
		return c;
	}

// calculate mid point

// FIXME: optimize for axial
	plane = node->plane;
	front = DotProduct(start, plane->normal) - plane->dist;
	back = DotProduct(end, plane->normal) - plane->dist;
	side = front < 0;

	if ((back < 0) == side)
		return RecursiveLightPoint(node->children[side], start, end);

	frac = front / (front - back);
	mid[0] = start[0] + (end[0] - start[0]) * frac;
	mid[1] = start[1] + (end[1] - start[1]) * frac;
	mid[2] = start[2] + (end[2] - start[2]) * frac;

// go down front side
	c = RecursiveLightPoint(node->children[side], start, mid);
	if (c.r != 0 || c.g != 0 || c.b != 0)
		return c;		// hit something

// check for impact on this node
	VectorCopy(mid, lightspot);
	lightplane = plane;

	surf = cl[0].worldmodel->surfaces + node->firstsurface;
	for (i = 0; i < node->numsurfaces; i++, surf++)
	{
		if (surf->flags & SURF_DRAWTILED)
			continue;	// no lightmaps

		if (!surf->samples)
			continue;

		s = DotProduct(mid, surf->vecs[0]) + surf->vecs[0][3];
		t = DotProduct(mid, surf->vecs[1]) + surf->vecs[1][3];

		if (s < surf->texturemins[0] ||
			t < surf->texturemins[1])
			continue;

		ds = s - surf->texturemins[0];
		dt = t - surf->texturemins[1];

		if (ds > surf->extents[0] || dt > surf->extents[1])
			continue;

		ds >>= 4;
		dt >>= 4;

		lightmap = (color24*)surf->samples;

	// clear to no light
		c.r = c.g = c.b = c.a = 0;

	// add all the lightmaps
		lightmap += dt * ((surf->extents[0] >> 4) + 1) + ds;

		for (maps = 0; maps < MAXLIGHTMAPS && surf->styles[maps] != 255;
			maps++)
		{
			scale = d_lightstylevalue[surf->styles[maps]];
			c.r += lightmap->r * scale;	// 8.8 fraction
			c.g += lightmap->g * scale;
			c.b += lightmap->b * scale;
			lightmap += ((surf->extents[0] >> 4) + 1) *
				((surf->extents[1] >> 4) + 1);	// skip to next lightmap
		}

		c.r >>= 8;
		c.g >>= 8;
		c.b >>= 8;

		if (c.r != 0 || c.g != 0 || c.b != 0)
			return c;
	}

// go down back side
	return RecursiveLightPoint(node->children[!side], mid, end);
}

/*
============
R_LightVec
============
*/
colorVec R_LightVec( const vec_t* start, const vec_t* end )
{
	colorVec	c;

	if (!cl[0].worldmodel->lightdata)
	{
		c.r = c.g = c.b = 255;
		c.a = 0;
		return c;
	}

	c = RecursiveLightPoint(cl[0].worldmodel->nodes, start, end);

	c.r += r_refdef.ambientlight.r;
	c.g += r_refdef.ambientlight.g;
	c.b += r_refdef.ambientlight.b;

	if (c.r > 255)
		c.r = 255;
	if (c.g > 255)
		c.g = 255;
	if (c.b > 255)
		c.b = 255;

	return c;
}

/*
============
R_LightPoint
============
*/
colorVec R_LightPoint( const vec_t* p )
{
	vec3_t		end;

	end[0] = p[0];
	end[1] = p[1];
	end[2] = p[2] - 8192;

	return R_LightVec(p, end);
}
