// r_studio.c: routines for setting up to draw 3DStudio models

#include <GL/gl.h>
#include "../Gbx/OpenGL.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "cl_tent.h"
#include "common.h"
#include "console.h"
#include "customentity.h"
#include "gl_tex.h"
#include "host.h"
#include "mathlib.h"
#include "protocol.h"
#include "qgl.h"
#include "render.h"
#include "server.h"
#include "sound.h"
#include "studio.h"
#include "sys.h"
#include "view.h"
#include "world.h"
#include "r_studio.h"
#include "r_trans.h"
#include "r_triangle.h"
#include "../Gbx/Jade/Memory.h"

typedef vec_t vec4_t[4];

#define PLANE_ANYZ			5

// Hulls & planes
#define STUDIO_NUM_HULLS	128
#define STUDIO_NUM_PLANES	(STUDIO_NUM_HULLS * 6)

// Pointer to header block for studio model data
studiohdr_t* pstudiohdr;

model_t*		r_model;

vec3_t			r_colormix;
vec3_t			r_blightvec[MAXSTUDIOBONES];	// light vectors in bone reference frames

// Model to world transformation
float			aliastransform[3][4];
float			rotationmatrix[3][4];

// Concatenated bone and light transforms
float			bonetransform[MAXSTUDIOBONES][3][4] __attribute__((aligned(16)));
float			lighttransform[MAXSTUDIOBONES][3][4];

int				cached_numbones;
char			cached_bonename[MAXSTUDIOBONES][32];
float			cached_bonetransform[MAXSTUDIOBONES][3][4];
float			cached_lighttransform[MAXSTUDIOBONES][3][4];

// Vert data, position and lighting
auxvert_t		auxverts[MAXSTUDIOVERTS];
vec4_t			lightvalues[MAXSTUDIOVERTS] __attribute__((aligned(16)));

// Global studio cache data, hulls and planes
int				cache_hull_hitgroup[STUDIO_NUM_HULLS];
hull_t			cache_hull[STUDIO_NUM_HULLS];
mplane_t		cache_planes[STUDIO_NUM_PLANES];
int				nCurrentHull;
int				nCurrentPlane;

// Caching
// Studio cache data
typedef struct
{
	float frame;
	int sequence;

	vec3_t angles;
	vec3_t origin;
	vec3_t size;

	unsigned char controller[4]; // bone controller
	unsigned char blending[2];

	model_t* pModel;	// model instance

	int nStartHull;
	int nStartPlane;

	int numhulls;
} r_studiocache_t;


#define STUDIO_CACHE_SIZE	16
#define STUDIO_CACHEMASK	(STUDIO_CACHE_SIZE - 1)

r_studiocache_t rgStudioCache[STUDIO_CACHE_SIZE];
int				r_cachecurrent;

cvar_t			r_cachestudio = { "r_cachestudio", "1" };

//
// Global studio hull/clipnode/plane data to
// copy the cached ones
int				studio_hull_hitgroup[STUDIO_NUM_HULLS];
hull_t			studio_hull[STUDIO_NUM_HULLS];
dclipnode_t		studio_clipnodes[6];
mplane_t		studio_planes[STUDIO_NUM_PLANES];

typedef struct
{
	char name[MAX_OSPATH];
	char modelname[MAX_OSPATH];
	model_t* model;
} player_model_t;

player_model_t	r_player_models[MAX_CLIENTS];

typedef struct
{
	int		renderframe;	// last frame rendered
	int		gaitsequence;
	float	gaitframe;
	float	gaityaw;
	vec3_t	prevgaitorigin;
} player_gait_t;

player_gait_t	r_playergait[MAX_LOCAL_CLIENTS][MAX_CLIENTS];
player_gait_t* r_playerinfo;
int				r_playerindex;
float			r_gaitmovement;	// The player's gait movement

// Pointers to current body part and submodel
mstudiobodyparts_t* pbodypart;
mstudiomodel_t* psubmodel;
mstudiomesh_t* pmesh;

// Chrome and light data
int				chrome[MAXSTUDIOVERTS][2];		// texture coords for surface normals
int				g_NormalIndex[MAXSTUDIOVERTS];
int				chromeage[MAXSTUDIOBONES];		// last time chrome vectors were updated
vec3_t			r_chromeup[MAXSTUDIOBONES];		// chrome vector "up" in bone reference frames
vec3_t			r_chromeright[MAXSTUDIOBONES];	// chrome vector "right" in bone reference frames
vec3_t			g_ChromeOrigin;
int				g_ForcedFaceFlags;
#define MAXLOCALLIGHTS 3

#ifndef max
#define max(a, b)		(((a) > (b)) ? (a) : (b))
#endif

#ifndef min
#define min(a, b)		(((a) < (b)) ? (a) : (b))
#endif

int				numlights;
dlight_t*		locallight[MAXLOCALLIGHTS];
int				locallinearlight[MAXLOCALLIGHTS][3];
float			locallightR2[MAXLOCALLIGHTS];
float			lightpos[MAXSTUDIOVERTS][3][4];
vec_t			lightbonepos[MAXSTUDIOBONES][3][3];
int				lightage[MAXSTUDIOBONES];					// last time lights were updated

// Skin data
typedef struct
{
	int			keynum;
	int			topcolor;
	int			bottomcolor;
	model_t* model;
	char		name[MAX_OSPATH];
	int			index;
	int			source;
	int			width;
	int			height;
	cache_user_t cache;
	int			gl_index;
} skin_t;

#define MAX_REMAP_SKINS 64

// Palette substition for top and bottom of model
int				r_topcolor;
int				r_bottomcolor;

skin_t			DM_RemapSkin[MAX_REMAP_SKINS];
int				r_remapindex;

skin_t*			pDM_RemapSkin[800];

auxvert_t* pauxverts;
vec4_t* pvlightvalues;

// Software's drawstyle for debugging
// the studio model
int				drawstyle;

int				r_ambientlight;					// ambient world light
float			r_shadelight;					// direct world light
vec3_t			r_plightvec;

int				r_amodels_drawn;
int				r_smodels_total;				// cookie

#define EF_VIEWTARGET0		0x100
#define EF_VIEWTARGET1		0x200

#ifndef GL_CLIP_VOLUME_CLIPPING_HINT_EXT
#define GL_CLIP_VOLUME_CLIPPING_HINT_EXT	0x80F0
#endif


extern cvar_t	sv_clienttrace;
extern cvar_t	cl_skycolor_r, cl_skycolor_g, cl_skycolor_b;
extern cvar_t	cl_skyvec_x, cl_skyvec_y, cl_skyvec_z;
extern cvar_t	cl_gaitestimation;
extern cvar_t	gl_smoothmodels;
extern cvar_t	gl_affinemodels;
extern cvar_t	r_glowshellfreq;

msurface_t* SurfaceAtPoint( model_t* pModel, mnode_t* node, float* start, float* end );

/*
===========
R_StudioRotateBBox
===========
*/
void R_StudioRotateBBox( float* mins, float* maxs )
{
	int			i, j;
	float		v;
	float		matrix[3][4];
	vec3_t		tmp;
	mstudioseqdesc_t* pseqdesc;

	if (currententity->sequence < 0 || currententity->sequence >= pstudiohdr->numseq)
		currententity->sequence = 0;

	pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + currententity->sequence;

	AngleMatrix(currententity->angles, matrix);

	for (i = 0; i < 8; i++)
	{
		tmp[0] = (i & 1) ? pseqdesc->bbmin[0] : pseqdesc->bbmax[0];
		tmp[1] = (i & 2) ? pseqdesc->bbmin[1] : pseqdesc->bbmax[1];
		tmp[2] = (i & 4) ? pseqdesc->bbmin[2] : pseqdesc->bbmax[2];

		for (j = 0; j < 3; j++)
		{
			v = DotProduct(tmp, matrix[j]) + currententity->origin[j];

			if (i == 0 || v < mins[j])
				mins[j] = v;
			if (i == 0 || v > maxs[j])
				maxs[j] = v;
		}
	}
}

/*
====================
SV_InitStudioHull

Initialize studio clipnodes and hulls
====================
*/
void SV_InitStudioHull( void )
{
	int		i;
	int		side;

	if (studio_hull[0].planes) // already initailized
		return;

	for (i = 0; i < 6; i++)
	{
		side = i & 1;
		studio_clipnodes[i].planenum = i;
		studio_clipnodes[i].children[side] = CONTENTS_EMPTY;

		if (i == 5)
			studio_clipnodes[i].children[side ^ 1] = CONTENTS_SOLID;
		else
			studio_clipnodes[i].children[side ^ 1] = i + 1;
	}

	for (i = 0; i < STUDIO_NUM_HULLS; i++)
	{
		studio_hull[i].planes = &studio_planes[i * 6];
		studio_hull[i].clipnodes = &studio_clipnodes[0];
		studio_hull[i].firstclipnode = 0;
		studio_hull[i].lastclipnode = 5;
	}
}

/*
====================
R_CheckStudioCache

Check if a specified studio cache does exist
====================
*/
r_studiocache_t* R_CheckStudioCache( model_t* pModel, float frame, int sequence,
	const vec_t* angles, const vec_t* origin, const vec_t* size, const unsigned char* controller, const unsigned char* blending )
{
	int		i;
	r_studiocache_t* pCached;

	// Check if the cache exists
	for (i = 0; i < STUDIO_CACHE_SIZE; i++)
	{
		pCached = &rgStudioCache[(r_cachecurrent - i) & STUDIO_CACHEMASK];

		// All parameters in cache data must match,
		// so check everything to figure out that there is a cache we are looking for
		if (pCached->pModel != pModel)
			continue;

		if (pCached->frame != frame)
			continue;

		if (pCached->sequence != sequence)
			continue;

		if (!VectorCompare(pCached->angles, angles))
			continue;

		if (!VectorCompare(pCached->origin, origin))
			continue;

		if (!VectorCompare(pCached->size, size))
			continue;

		if (!memcmp(pCached->controller, (void*)controller, sizeof(pCached->controller)) &&
			!memcmp(pCached->blending, (void*)blending, sizeof(pCached->blending)))
		{
			// Found it
			return pCached;
		}
	}

	return NULL;
}

/*
====================
R_AddToStudioCache

Add studio model data to studio cache
====================
*/
void R_AddToStudioCache( float frame, int sequence, const vec_t* angles, const vec_t* origin, const vec_t* size,
	const unsigned char* controller, const unsigned char* pblending, model_t* pModel, hull_t* pHulls, int numhulls )
{
	r_studiocache_t* p;

	if (numhulls + nCurrentHull >= MAXSTUDIOBONES)
	{
		R_FlushStudioCache();
	}

	r_cachecurrent++;
	p = &rgStudioCache[r_cachecurrent & STUDIO_CACHEMASK];
	p->frame = frame;
	p->sequence = sequence;

	VectorCopy(angles, p->angles);
	VectorCopy(origin, p->origin);
	VectorCopy(size, p->size);

	memcpy(p->controller, controller, sizeof(p->controller));
	memcpy(p->blending, pblending, sizeof(p->blending));

	p->pModel = pModel;
	p->nStartHull = nCurrentHull;
	p->nStartPlane = nCurrentPlane;

	memcpy(&cache_hull[nCurrentHull], pHulls, sizeof(hull_t) * numhulls);
	memcpy(&cache_planes[nCurrentPlane], studio_planes, sizeof(mplane_t) * 6 * numhulls);
	memcpy(&cache_hull_hitgroup[nCurrentHull], studio_hull_hitgroup, sizeof(int) * numhulls);

	nCurrentHull += numhulls;
	nCurrentPlane += numhulls * 6;

	p->numhulls = numhulls;
}

/*
===============
AngleQuaternion
===============
*/
void AngleQuaternion( vec_t* angles, vec_t* quaternion )
{
	float		angle;
	float		sr, sp, sy, cr, cp, cy;

	// FIXME: rescale the inputs to 1/2 angle
	angle = angles[2] * 0.5f;
	sy = sinf(angle);
	cy = cosf(angle);
	angle = angles[1] * 0.5f;
	sp = sinf(angle);
	cp = cosf(angle);
	angle = angles[0] * 0.5f;
	sr = sinf(angle);
	cr = cosf(angle);

	quaternion[0] = sr * cp * cy - cr * sp * sy; // X
	quaternion[1] = cr * sp * cy + sr * cp * sy; // Y
	quaternion[2] = cr * cp * sy - sr * sp * cy; // Z
	quaternion[3] = cr * cp * cy + sr * sp * sy; // W
}

float	omega, cosom, sinom, sclp, sclq;
/*
===============
QuaternionSlerp
===============
*/
void QuaternionSlerp( vec_t* p, vec_t* q, float t, vec_t* qt )
{
	int i;

	// decide if one of the quaternions is backwards
	float a = 0;
	float b = 0;

	for (i = 0; i < 4; i++)
	{
		a += (p[i] - q[i]) * (p[i] - q[i]);
		b += (p[i] + q[i]) * (p[i] + q[i]);
	}
	if (a > b)
	{
		for (i = 0; i < 4; i++)
		{
			q[i] = -q[i];
		}
	}

	cosom = p[0] * q[0] + p[1] * q[1] + p[2] * q[2] + p[3] * q[3];

	if ((1.0f + cosom) > 0.000001f)
	{
		if ((1.0f - cosom) > 0.000001f)
		{
			omega = acosf(cosom);
			sinom = sinf(omega);
			sclp = sinf((1.0f - t) * omega) / sinom;
			sclq = sinf(t * omega) / sinom;
		}
		else
		{
			sclp = 1.0f - t;
			sclq = t;
		}
		for (i = 0; i < 4; i++) {
			qt[i] = sclp * p[i] + sclq * q[i];
		}
	}
	else
	{
		qt[0] = -q[1];
		qt[1] = q[0];
		qt[2] = -q[3];
		qt[3] = q[2];
		sclp = sinf((1.0f - t) * (0.5f * (float)M_PI));
		sclq = sinf(t * (0.5f * (float)M_PI));
		for (i = 0; i < 3; i++)
		{
			qt[i] = sclp * p[i] + sclq * qt[i];
		}
	}
}

/*
================
QuaternionMatrix
================
*/
void QuaternionMatrix( vec_t* quaternion, float(*matrix)[4] )
{
	matrix[0][0] = 1.0f - 2.0f * quaternion[1] * quaternion[1] - 2.0f * quaternion[2] * quaternion[2];
	matrix[1][0] = 2.0f * quaternion[0] * quaternion[1] + 2.0f * quaternion[3] * quaternion[2];
	matrix[2][0] = 2.0f * quaternion[0] * quaternion[2] - 2.0f * quaternion[3] * quaternion[1];

	matrix[0][1] = 2.0f * quaternion[0] * quaternion[1] - 2.0f * quaternion[3] * quaternion[2];
	matrix[1][1] = 1.0f - 2.0f * quaternion[0] * quaternion[0] - 2.0f * quaternion[2] * quaternion[2];
	matrix[2][1] = 2.0f * quaternion[1] * quaternion[2] + 2.0f * quaternion[3] * quaternion[0];

	matrix[0][2] = 2.0f * quaternion[0] * quaternion[2] + 2.0f * quaternion[3] * quaternion[1];
	matrix[1][2] = 2.0f * quaternion[1] * quaternion[2] - 2.0f * quaternion[3] * quaternion[0];
	matrix[2][2] = 1.0f - 2.0f * quaternion[0] * quaternion[0] - 2.0f * quaternion[1] * quaternion[1];
}

/*
====================
R_StudioCalcBoneAdj

Compute bone adjustments ( bone controllers )
====================
*/
void R_StudioCalcBoneAdj( float dadt, float* adj, const unsigned char* pcontroller1, const unsigned char* pcontroller2, unsigned char mouthopen )
{
	int					i, j;
	float				value;
	mstudiobonecontroller_t* pbonecontroller;

	pbonecontroller = (mstudiobonecontroller_t*)((byte*)pstudiohdr + pstudiohdr->bonecontrollerindex);

	for (j = 0; j < pstudiohdr->numbonecontrollers; j++)
	{
		i = pbonecontroller[j].index;
		if (i <= 3)
		{
			// check for 360% wrapping
			if (pbonecontroller[j].type & STUDIO_RLOOP)
			{
				if (abs(pcontroller1[i] - pcontroller2[i]) > 128)
				{
					int a, b;

					a = (pcontroller1[j] + 128) % 256;
					b = (pcontroller2[j] + 128) % 256;
					value = ((a * dadt) + (b * (1 - dadt)) - 128) * (360.0f / 256.0f) + pbonecontroller[j].start;
				}
				else
				{
					value = (pcontroller1[i] * dadt + (pcontroller2[i]) * (1.0f - dadt)) * (360.0f / 256.0f) + pbonecontroller[j].start;
				}
			}
			else
			{
				value = (pcontroller1[i] * dadt + pcontroller2[i] * (1.0f - dadt)) / 255.0f;
				if (value < 0) value = 0;
				if (value > 1.0f) value = 1.0f;
				value = (1.0f - value) * pbonecontroller[j].start + value * pbonecontroller[j].end;
			}
			//Con_DPrintf("%d %d %f : %f\n", currententity->controller[j], currententity->prevcontroller[j], value, dadt);
		}
		else
		{
			// mouth hardcoded at controller 4
			value = mouthopen / 64.0f;
			if (value > 1.0f) value = 1.0f;
			value = (1.0f - value) * pbonecontroller[j].start + value * pbonecontroller[j].end;
			//Con_DPrintf("%d %f\n", mouthopen, value);
		}
		switch (pbonecontroller[j].type & STUDIO_TYPES)
		{
		case STUDIO_XR:
		case STUDIO_YR:
		case STUDIO_ZR:
			adj[j] = value * ((float)M_PI / 180.0f);
			break;
		case STUDIO_X:
		case STUDIO_Y:
		case STUDIO_Z:
			adj[j] = value;
			break;
		}
	}
}

/*
========================
R_StudioCalcBoneQuaterion
========================
*/
void R_StudioCalcBoneQuaterion( int frame, float s, mstudiobone_t* pbone, mstudioanim_t* panim, float* adj, float* q )
{
	int					j, k;
	vec4_t				q1, q2;
	vec3_t				angle1, angle2;
	mstudioanimvalue_t* panimvalue;

	for (j = 0; j < 3; j++)
	{
		if (panim->offset[j + 3] == 0)
		{
			angle2[j] = angle1[j] = pbone->value[j + 3]; // default;
		}
		else
		{
			panimvalue = (mstudioanimvalue_t*)((byte*)panim + panim->offset[j + 3]);
			k = frame;
			// DEBUG
			if (panimvalue->num.total < panimvalue->num.valid)
				k = 0;
			while (panimvalue->num.total <= k)
			{
				k -= panimvalue->num.total;
				panimvalue += panimvalue->num.valid + 1;
				// DEBUG
				if (panimvalue->num.total < panimvalue->num.valid)
					k = 0;
			}
			// Bah, missing blend!
			if (panimvalue->num.valid > k)
			{
				angle1[j] = panimvalue[k + 1].value;

				if (panimvalue->num.valid > k + 1)
				{
					angle2[j] = panimvalue[k + 2].value;
				}
				else
				{
					if (panimvalue->num.total > k + 1)
						angle2[j] = angle1[j];
					else
						angle2[j] = panimvalue[panimvalue->num.valid + 2].value;
				}
			}
			else
			{
				angle1[j] = panimvalue[panimvalue->num.valid].value;
				if (panimvalue->num.total > k + 1)
				{
					angle2[j] = angle1[j];
				}
				else
				{
					angle2[j] = panimvalue[panimvalue->num.valid + 2].value;
				}
			}
			angle1[j] = pbone->value[j + 3] + angle1[j] * pbone->scale[j + 3];
			angle2[j] = pbone->value[j + 3] + angle2[j] * pbone->scale[j + 3];
		}

		if (pbone->bonecontroller[j + 3] != -1)
		{
			angle1[j] += adj[pbone->bonecontroller[j + 3]];
			angle2[j] += adj[pbone->bonecontroller[j + 3]];
		}
	}

	if (!VectorCompare(angle1, angle2))
	{
		AngleQuaternion(angle1, q1);
		AngleQuaternion(angle2, q2);
		QuaternionSlerp(q1, q2, s, q);
	}
	else
	{
		AngleQuaternion(angle1, q);
	}
}

/*
========================
R_StudioCalcBonePosition
========================
*/
void R_StudioCalcBonePosition( int frame, float s, mstudiobone_t* pbone, mstudioanim_t* panim, float* adj, float* pos )
{
	int					j, k;
	mstudioanimvalue_t* panimvalue;

	for (j = 0; j < 3; j++)
	{
		pos[j] = pbone->value[j]; // default;
		if (panim->offset[j] != 0)
		{
			panimvalue = (mstudioanimvalue_t*)((byte*)panim + panim->offset[j]);
			/*
			if (i == 0 && j == 0)
				Con_DPrintf("%d  %d:%d  %f\n", frame, panimvalue->num.valid, panimvalue->num.total, s);
			*/

			k = frame;
			// DEBUG
			if (panimvalue->num.total < panimvalue->num.valid)
				k = 0;
			// find span of values that includes the frame we want
			while (panimvalue->num.total <= k)
			{
				k -= panimvalue->num.total;
				panimvalue += panimvalue->num.valid + 1;
				// DEBUG
				if (panimvalue->num.total < panimvalue->num.valid)
					k = 0;
			}
			// if we're inside the span
			if (panimvalue->num.valid > k)
			{
				// and there's more data in the span
				if (panimvalue->num.valid > k + 1)
				{
					pos[j] += (panimvalue[k + 1].value * (1.0f - s) + s * panimvalue[k + 2].value) * pbone->scale[j];
				}
				else
				{
					pos[j] += panimvalue[k + 1].value * pbone->scale[j];
				}
			}
			else
			{
				// are we at the end of the repeating values section and there's another section with data?
				if (panimvalue->num.total <= k + 1)
				{
					pos[j] += (panimvalue[panimvalue->num.valid].value * (1.0f - s) + s * panimvalue[panimvalue->num.valid + 2].value) * pbone->scale[j];
				}
				else
				{
					pos[j] += panimvalue[panimvalue->num.valid].value * pbone->scale[j];
				}
			}
		}
		if (pbone->bonecontroller[j] != -1)
		{
			pos[j] += adj[pbone->bonecontroller[j]];
		}
	}
}

/*
====================
R_StudioSlerpBones

====================
*/
void R_StudioSlerpBones( vec4_t* q1, vec3_t* pos1, vec4_t* q2, vec3_t* pos2, float s )
{
	int			i;
	vec4_t		q3;
	float		s1;

	if (s < 0) s = 0;
	else if (s > 1.0f) s = 1.0f;

	s1 = 1.0f - s;

	for (i = 0; i < pstudiohdr->numbones; i++)
	{
		QuaternionSlerp(q1[i], q2[i], s, q3);
		q1[i][0] = q3[0];
		q1[i][1] = q3[1];
		q1[i][2] = q3[2];
		q1[i][3] = q3[3];
		pos1[i][0] = pos1[i][0] * s1 + pos2[i][0] * s;
		pos1[i][1] = pos1[i][1] * s1 + pos2[i][1] * s;
		pos1[i][2] = pos1[i][2] * s1 + pos2[i][2] * s;
	}
}

/*
====================
R_GetAnim

====================
*/
mstudioanim_t* R_GetAnim( model_t* psubmodel, mstudioseqdesc_t* pseqdesc )
{
	mstudioseqgroup_t* pseqgroup;
	cache_user_t* paSequences;

	pseqgroup = (mstudioseqgroup_t*)((byte*)pstudiohdr + pstudiohdr->seqgroupindex) + pseqdesc->seqgroup;

	if (pseqdesc->seqgroup == 0)
	{
		return (mstudioanim_t*)((byte*)pstudiohdr + pseqdesc->animindex + pseqgroup->data);
	}

	paSequences = (cache_user_t*)psubmodel->submodels;

	if (paSequences == NULL)
	{
		paSequences = (cache_user_t*)calloc(MAXSTUDIOGROUPS, sizeof(cache_user_t)); // UNDONE: leak!
		psubmodel->submodels = (dmodel_t*)paSequences;
	}

	if (!Cache_Check(&paSequences[pseqdesc->seqgroup]))
	{
		Con_DPrintf("Loading sequence [%s]\n", pseqgroup->name);
		COM_LoadCacheFile(pseqgroup->name, &paSequences[pseqdesc->seqgroup], NULL);
	}
	return (mstudioanim_t*)((byte*)paSequences[pseqdesc->seqgroup].data + pseqdesc->animindex);
}

/*
====================
SV_StudioSetupBones

Server-side setup of studio bones
====================
*/
void SV_StudioSetupBones( model_t* pModel, float frame, int sequence, const vec_t* angles, const vec_t* origin,
	const unsigned char* pcontroller, const unsigned char* pblending, int iBone )
{
	int					i, j;
	float				f;
	float				s;
	float				adj[MAXSTUDIOCONTROLLERS];
	mstudiobone_t* pbones;
	mstudioseqdesc_t* pseqdesc;
	mstudioanim_t* panim;

	static float		pos[MAXSTUDIOBONES][3];
	float				bonematrix[3][4];
	static vec4_t		q[MAXSTUDIOBONES];

	int					chain[MAXSTUDIOBONES];
	int					chainlength = 0;

	// Bound sequence number
	if (sequence < 0 || sequence >= pstudiohdr->numseq)
	{
		Con_DPrintf("sequence %d out of range for model %s\n", sequence, pstudiohdr->name);
		sequence = 0;
	}

	pbones = (mstudiobone_t*)((byte*)pstudiohdr + pstudiohdr->boneindex);
	pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + sequence;
	panim = R_GetAnim(pModel, pseqdesc);

	if (iBone < -1 || iBone >= pstudiohdr->numbones)
		iBone = 0;

	if (iBone == -1)
	{
		chainlength = pstudiohdr->numbones;
		for (i = 0; i < chainlength; i++)
			chain[(chainlength - i) - 1] = i;
	}
	else
	{
		// only the parent bones
		for (i = iBone; i != -1; i = pbones[i].parent)
			chain[chainlength++] = i;
	}

	if (pseqdesc->numframes > 1)
	{
		f = (float)(pseqdesc->numframes - 1) * frame / 256.0f;
	}
	else
	{
		f = 0.0f;
	}

	s = f - (int)f;
	R_StudioCalcBoneAdj(0.0f, adj, pcontroller, pcontroller, 0);

	for (i = chainlength - 1; i >= 0; i--)
	{
		j = chain[i];
		R_StudioCalcBoneQuaterion(f, s, &pbones[j], &panim[j], adj, q[j]);
		R_StudioCalcBonePosition(f, s, &pbones[j], &panim[j], adj, pos[j]);
	}

	if (pseqdesc->numblends > 1)
	{
		static vec3_t pos2[MAXSTUDIOBONES];
		static vec4_t q2[MAXSTUDIOBONES];
		float b;

		panim = R_GetAnim(pModel, pseqdesc) + pstudiohdr->numbones;

		for (i = chainlength - 1; i >= 0; i--)
		{
			j = chain[i];
			R_StudioCalcBoneQuaterion(f, s, &pbones[j], &panim[j], adj, q2[j]);
			R_StudioCalcBonePosition(f, s, &pbones[j], &panim[j], adj, pos2[j]);
		}

		b = *pblending / 255.0f;
		R_StudioSlerpBones(q, pos, q2, pos2, b);
	}

	AngleMatrix(angles, rotationmatrix);
	rotationmatrix[0][3] = origin[0];
	rotationmatrix[1][3] = origin[1];
	rotationmatrix[2][3] = origin[2];

	for (i = chainlength - 1; i >= 0; i--)
	{
		j = chain[i];
		QuaternionMatrix(q[j], bonematrix);
		bonematrix[0][3] = pos[j][0];
		bonematrix[1][3] = pos[j][1];
		bonematrix[2][3] = pos[j][2];

		if (pbones[j].parent == -1)
			R_ConcatTransforms(rotationmatrix, bonematrix, bonetransform[j]);
		else
			R_ConcatTransforms(bonetransform[pbones[j].parent], bonematrix, bonetransform[j]);
	}
}

void SV_SetStudioHullPlane( mplane_t* pplane, int iBone, int k, float dist );

/*
====================
R_StudioHull

====================
*/
hull_t* R_StudioHull( model_t* pModel, float frame, int sequence, const vec_t* angles, const vec_t* origin, const vec_t* size,
	const byte* pcontroller, const byte* pblending, int* pNumHulls )
{
	int		i, j;
	mstudiobbox_t* pbbox;
	vec3_t	angles2;
	r_studiocache_t* pCached;
	int		numHitBoxes;

	SV_InitStudioHull();

	pCached = R_CheckStudioCache(pModel, frame, sequence, angles, origin, size, pcontroller, pblending);
	if (pCached)
	{
		memcpy(studio_planes, &cache_planes[pCached->nStartPlane], sizeof(mplane_t) * 6 * pCached->numhulls);
		memcpy(studio_hull, &cache_hull[pCached->nStartHull], sizeof(hull_t) * pCached->numhulls);
		memcpy(studio_hull_hitgroup, &cache_hull_hitgroup[pCached->nStartHull], sizeof(int) * pCached->numhulls);
		*pNumHulls = pCached->numhulls;
		return studio_hull;
	}

	pstudiohdr = (studiohdr_t*)Mod_Extradata(pModel);

	VectorCopy(angles, angles2);
	angles2[PITCH] = -angles[PITCH]; // stupid quake bug
	SV_StudioSetupBones(pModel, frame, sequence, angles2, origin, pcontroller, pblending, -1);

	pbbox = (mstudiobbox_t*)((byte*)pstudiohdr + pstudiohdr->hitboxindex);

	numHitBoxes = pstudiohdr->numhitboxes;
	for (i = 0; i < numHitBoxes; i++)
	{
		studio_hull_hitgroup[i] = pbbox[i].group;

		for (j = 0; j < 3; j++)
		{
			mplane_t* p0, * p1;

			p0 = &studio_planes[i * 6 + j * 2 + 0];
			p1 = &studio_planes[i * 6 + j * 2 + 1];

			SV_SetStudioHullPlane(p0, pbbox[i].bone, j, pbbox[i].bbmax[j]);
			SV_SetStudioHullPlane(p1, pbbox[i].bone, j, pbbox[i].bbmin[j]);

			p0->dist += fabsf(p0->normal[0] * size[0]) + fabsf(p0->normal[1] * size[1]) + fabsf(p0->normal[2] * size[2]);
			p1->dist -= fabsf(p1->normal[0] * size[0]) + fabsf(p1->normal[1] * size[1]) + fabsf(p1->normal[2] * size[2]);
		}
	}

	*pNumHulls = pstudiohdr->numhitboxes;

	R_AddToStudioCache(frame, sequence, angles, origin, size, pcontroller, pblending, pModel, studio_hull, *pNumHulls);

	return &studio_hull[0];
}

/*
========================
SV_HitgroupForStudioHull
========================
*/
int SV_HitgroupForStudioHull( int index )
{
	return studio_hull_hitgroup[index];
}

/*
====================
R_InitStudioCache

====================
*/
void R_InitStudioCache( void )
{
	memset(rgStudioCache, 0, sizeof(rgStudioCache));

	r_cachecurrent = 0;
	nCurrentHull = 0;
	nCurrentPlane = 0;
}

/*
======================
R_StudioBodyVariations

Get number of body variations
======================
*/
int R_StudioBodyVariations( model_t* model )
{
	studiohdr_t* pstudiohdr;
	mstudiobodyparts_t* pbodypart;
	int		i, count;

	if (model->type != mod_studio)
		return 0;

	pstudiohdr = (studiohdr_t*)Mod_Extradata(model);
	if (!pstudiohdr)
		return 0;

	count = 1;

	pbodypart = (mstudiobodyparts_t*)((byte*)pstudiohdr + pstudiohdr->bodypartindex);
	for (i = 0; i < pstudiohdr->numbodyparts; i++, pbodypart++)
	{
		count *= pbodypart->nummodels;
	}

	return count;
}

/*
====================
SV_StudioPlayerBlend

====================
*/
void SV_StudioPlayerBlend( mstudioseqdesc_t* pseqdesc, int* pBlend, float* pPitch )
{
	// calc up/down pointing
	*pBlend = (*pPitch * 3);
	if (*pBlend < pseqdesc->blendstart[0])
	{
		*pPitch -= pseqdesc->blendstart[0] / 3.0f;
		*pBlend = 0;
	}
	else if (*pBlend > pseqdesc->blendend[0])
	{
		*pPitch -= pseqdesc->blendend[0] / 3.0f;
		*pBlend = 255;
	}
	else
	{
		if (pseqdesc->blendend[0] - pseqdesc->blendstart[0] < 0.1f) // catch qc error
			*pBlend = 127;
		else
			*pBlend = 255 * (*pBlend - pseqdesc->blendstart[0]) / (pseqdesc->blendend[0] - pseqdesc->blendstart[0]);
		*pPitch = 0;
	}
}

/*
====================
SV_HullForStudioModel

====================
*/
hull_t* SV_HullForStudioModel( const edict_t* pEdict, const vec_t* mins, const vec_t* maxs, vec_t* offset, int* pNumHulls )
{
	qboolean	useComplexHull;
	vec3_t		size;
	float		factor;
	vec3_t		angles;
	unsigned char	controller[4];
	unsigned char	blending[2];
	int			iBlend;
	mstudioseqdesc_t* pseqdesc;

	useComplexHull = FALSE;
	factor = 0.5f;

	VectorSubtract(maxs, mins, size);
	if (VectorCompare(vec3_origin, size))
	{
		if (!(gGlobalVariables.trace_flags & FTRACE_SIMPLEBOX))
		{
			useComplexHull = TRUE;

			if (pEdict->v.flags & FL_CLIENT)
			{
				if (!sv_clienttrace.value)
				{
					useComplexHull = FALSE;
				}
				else
				{
					factor = sv_clienttrace.value * 0.5f;
					size[0] = 1.0f;
					size[1] = 1.0f;
					size[2] = 1.0f;
				}
			}
		}
	}

	if ((sv.models[pEdict->v.modelindex]->flags & STUDIO_TRACE_HITBOX) || useComplexHull)
	{
		VectorScale(size, factor, size);
		VectorCopy(vec3_origin, offset);

		if (pEdict->v.flags & FL_CLIENT)
		{
			pstudiohdr = (studiohdr_t*)Mod_Extradata(sv.models[pEdict->v.modelindex]);
			pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + pEdict->v.sequence;

			VectorCopy(pEdict->v.angles, angles);
			SV_StudioPlayerBlend(pseqdesc, &iBlend, &angles[PITCH]);

			controller[0] = controller[1] = controller[2] = controller[3] = 127;
			blending[0] = (unsigned char)iBlend;
			blending[1] = 0;

			return R_StudioHull(sv.models[pEdict->v.modelindex], pEdict->v.frame, pEdict->v.sequence, angles, pEdict->v.origin,
				size, controller, blending, pNumHulls);
		}

		return R_StudioHull(sv.models[pEdict->v.modelindex], pEdict->v.frame, pEdict->v.sequence, pEdict->v.angles, pEdict->v.origin,
			size, pEdict->v.controller, pEdict->v.blending, pNumHulls);
	}
	else
	{
		*pNumHulls = 1;
		return SV_HullForEntity((edict_t*)pEdict, mins, maxs, offset);
	}
}

/*
===============
GetBonePosition
===============
*/
void GetBonePosition( const edict_t* pEdict, int iBone, float* rgflOrigin, float* rgflAngles )
{
	pstudiohdr = (studiohdr_t*)Mod_Extradata(sv.models[pEdict->v.modelindex]);

	SV_StudioSetupBones(sv.models[pEdict->v.modelindex], pEdict->v.frame, pEdict->v.sequence, pEdict->v.angles, pEdict->v.origin,
		pEdict->v.controller, pEdict->v.blending, iBone);

	if (rgflOrigin)
	{
		rgflOrigin[0] = bonetransform[iBone][0][3];
		rgflOrigin[1] = bonetransform[iBone][1][3];
		rgflOrigin[2] = bonetransform[iBone][2][3];
	}
}

/*
====================
GetAttachment

Get the attachment origin and angles
====================
*/
void GetAttachment( const edict_t* pEdict, int iAttachment, float* rgflOrigin, float* rgflAngles )
{
	mstudioattachment_t* pattachment;
	vec3_t angles;

	pstudiohdr = (studiohdr_t*)Mod_Extradata(sv.models[pEdict->v.modelindex]);

	VectorCopy(pEdict->v.angles, angles);
	angles[PITCH] = -pEdict->v.angles[PITCH]; // stupid quake bug

	pattachment = (mstudioattachment_t*)((byte*)pstudiohdr + pstudiohdr->attachmentindex) + iAttachment;

	SV_StudioSetupBones(sv.models[pEdict->v.modelindex], pEdict->v.frame, pEdict->v.sequence, angles, pEdict->v.origin,
		pEdict->v.controller, pEdict->v.blending, pattachment->bone);

	if (rgflOrigin)
	{
		VectorTransform(pattachment->org, bonetransform[pattachment->bone], rgflOrigin);
	}
}

/*
===========
R_StudioCheckBBox

Checks if entity's bbox is in the view frustum
===========
*/
qboolean R_StudioCheckBBox( void )
{
	vec3_t		mins, maxs;

	R_StudioRotateBBox(mins, maxs);

	if (currententity->model && !strncmp(&currententity->model->name[7], "barnacle", 8))
		mins[2] -= 1024.0f;

	return !R_CullBox(mins, maxs);
}

/*
=======================
R_StudioTransformVector
=======================
*/
void R_StudioTransformVector( vec_t* in, vec_t* out )
{
	out[0] = DotProduct(in, aliastransform[0]) + aliastransform[0][3];
	out[1] = DotProduct(in, aliastransform[1]) + aliastransform[1][3];
	out[2] = DotProduct(in, aliastransform[2]) + aliastransform[2][3];
}

/*
================
R_StudioSetUpTransform
================
*/
void R_StudioSetUpTransform( int trivial_accept, int localClient )
{
	int				i;
	vec3_t			angles;
	vec3_t			modelpos;

	// tweek model origin
		//for (i = 0; i < 3; i++)
		//	modelpos[i] = currententity->origin[i];

	VectorCopy(currententity->origin, modelpos);

	// TODO: should really be stored with the entity instead of being reconstructed
	// TODO: should use a look-up table
	// TODO: could cache lazily, stored in the entity
	angles[ROLL] = currententity->angles[ROLL];
	angles[PITCH] = currententity->angles[PITCH];
	angles[YAW] = currententity->angles[YAW];

	//Con_DPrintf("Angles %4.2f prev %4.2f for %i\n", angles[PITCH], currententity->index);
	//Con_DPrintf("movetype %d %d\n", currententity->movetype, currententity->aiment);
	if (currententity->movetype == MOVETYPE_STEP)
	{
		float			f = 0;
		float			d;

		// don't do it if the goalstarttime hasn't updated in a while.

		// NOTE:  Because we need to interpolate multiplayer characters, the interpolation time limit
		//  was increased to 1.0 s., which is 2x the max lag we are accounting for.

		if ((cl[localClient].time < currententity->animtime + 1.0f) &&
			(currententity->animtime != currententity->prevanimtime))
		{
			f = (cl[localClient].time - currententity->animtime) / (currententity->animtime - currententity->prevanimtime);
			//Con_DPrintf("%4.2f %.2f %.2f\n", f, currententity->animtime, cl.time);
		}

		if (r_dointerp)
		{
			// ugly hack to interpolate angle, position. current is reached 0.1 seconds after being set
			f = f - 1.0f;
		}
		else
		{
			f = 0;
		}

		for (i = 0; i < 3; i++)
		{
			modelpos[i] += (currententity->origin[i] - currententity->prevorigin[i]) * f;
		}

		// NOTE:  Because multiplayer lag can be relatively large, we don't want to cap
		//  f at 1.5 anymore.
		//if (f > -1.0 && f < 1.5) {}

//			Con_DPrintf("%.0f %.0f\n", currententity->msg_angles[0][YAW], currententity->msg_angles[1][YAW]);
		for (i = 0; i < 3; i++)
		{
			float ang1, ang2;

			ang1 = currententity->angles[i];
			ang2 = currententity->prevangles[i];

			d = ang1 - ang2;
			if (d > 180)
			{
				d -= 360;
			}
			else if (d < -180)
			{
				d += 360;
			}

			angles[i] += d * f;
		}
		//Con_DPrintf("%.3f \n", f);
	}

	if (!pstudiohdr->numattachments)
	{
		if (currententity->effects & EF_VIEWTARGET0)
		{
			VectorCopy(modelpos, cl[0].viewtargetposition);
		}
		if (currententity->effects & EF_VIEWTARGET1)
		{
			VectorCopy(modelpos, cl[1].viewtargetposition);
		}
	}
	//Con_DPrintf("%.0f %0.f %0.f\n", modelpos[0], modelpos[1], modelpos[2]);
	//Con_DPrintf("%.0f %0.f %0.f\n", angles[0], angles[1], angles[2]);

	angles[PITCH] = -angles[PITCH];
	AngleMatrix(angles, rotationmatrix);

	rotationmatrix[0][3] = modelpos[0];
	rotationmatrix[1][3] = modelpos[1];
	rotationmatrix[2][3] = modelpos[2];
}

/*
================
VectorIRotate

rotate by the inverse of the matrix
================
*/
void VectorIRotate( vec_t* in1, float(*in2)[4], vec_t* out )
{
	out[0] = in1[0] * in2[0][0] + in1[1] * in2[1][0] + in1[2] * in2[2][0];
	out[1] = in1[0] * in2[0][1] + in1[1] * in2[1][1] + in1[2] * in2[2][1];
	out[2] = in1[0] * in2[0][2] + in1[1] * in2[1][2] + in1[2] * in2[2][2];
}

/*
====================
CL_StudioEstimateInterpolant

====================
*/
float CL_StudioEstimateInterpolant( int localClient )
{
	float dadt = 1.0f;

	if (r_dointerp && (currententity->animtime >= currententity->prevanimtime + 0.01f))
	{
		dadt = (cl[localClient].time - currententity->animtime) * 10.0f;
		if (dadt > 2.0f)
		{
			dadt = 2.0f;
		}
	}
	return dadt;
}

/*
====================
R_StudioCalcRotations

====================
*/
void R_StudioCalcRotations( vec3_t* pos, vec4_t* q, mstudioseqdesc_t* pseqdesc, mstudioanim_t* panim, float f, int localClient )
{
	int					i;
	int					frame;
	mstudiobone_t* pbone;

	float				s;
	float				adj[MAXSTUDIOCONTROLLERS];
	float				dadt;

	if (f > pseqdesc->numframes - 1)
	{
		f = 0;	// bah, fix this bug with changing sequences too fast
	}

	frame = (int)f;

	dadt = CL_StudioEstimateInterpolant(localClient);
	s = (f - frame);

	// add in programtic controllers
	pbone = (mstudiobone_t*)((byte*)pstudiohdr + pstudiohdr->boneindex);

	R_StudioCalcBoneAdj(dadt, adj, currententity->controller, currententity->prevcontroller, currententity->mouthopen);

	for (i = 0; i < pstudiohdr->numbones; i++, pbone++, panim++)
	{
		R_StudioCalcBoneQuaterion(frame, s, pbone, panim, adj, q[i]);

		R_StudioCalcBonePosition(frame, s, pbone, panim, adj, pos[i]);
		// if (0 && i == 0)
		//	Con_DPrintf("%d %d %d %d\n", currententity->sequence, frame, j, k);
	}
}

/*
====================
R_PrecacheStudioSeqGroup
====================
*/
void R_PrecacheStudioSeqGroup( model_t* model, int group )
{
	studiohdr_t* pstudiohdr;
	mstudioseqgroup_t* pseqgroup;
	cache_user_t* paSequences;

	if (group == 0)
		return;

	pstudiohdr = (studiohdr_t*)Mod_Extradata(model);
	if (group >= pstudiohdr->numseqgroups)
		return;

	pseqgroup = (mstudioseqgroup_t*)((byte*)pstudiohdr + pstudiohdr->seqgroupindex) + group;

	paSequences = (cache_user_t*)model->submodels;

	if (paSequences == NULL)
	{
		paSequences = (cache_user_t*)calloc(MAXSTUDIOGROUPS, sizeof(cache_user_t)); // UNDONE: leak!
		model->submodels = (dmodel_t*)paSequences;
	}

	if (!Cache_Check(&paSequences[group]))
	{
		COM_LoadCacheFile(pseqgroup->name, &paSequences[group], NULL);
	}
}

/*
====================
CL_StudioEstimateFrame

====================
*/
float CL_StudioEstimateFrame( mstudioseqdesc_t* pseqdesc, int localClient )
{
	float				dfdt, f;

	if (r_dointerp)
	{
		dfdt = (cl[localClient].time - currententity->animtime) * currententity->framerate * pseqdesc->fps;
	}
	else
	{
		dfdt = 0;
	}

	if (pseqdesc->numframes <= 1)
	{
		f = 0;
	}
	else
	{
		f = (currententity->frame * (pseqdesc->numframes - 1)) / 256.0f;
	}

	f += dfdt;

	if (pseqdesc->flags & STUDIO_LOOPING)
	{
		if (pseqdesc->numframes > 1)
		{
			f -= (int)(f / (pseqdesc->numframes - 1)) * (pseqdesc->numframes - 1);
		}
		if (f < 0)
		{
			f += (pseqdesc->numframes - 1);
		}
	}
	else
	{
		if (f >= pseqdesc->numframes - 1.001f)
		{
			f = pseqdesc->numframes - 1.001f;
		}
		if (f < 0.0f)
		{
			f = 0.0f;
		}
	}
	return f;
}

/*
====================
R_StudioSetupBones

====================
*/
void R_StudioSetupBones( int localClient )
{
	int					i;
	float				f;
	mstudiobone_t* pbones;
	mstudioseqdesc_t* pseqdesc;
	mstudioanim_t* panim;

	static float		pos[MAXSTUDIOBONES][3];
	static vec4_t		q[MAXSTUDIOBONES];
	float				bonematrix[3][4];

	static float		pos2[MAXSTUDIOBONES][3];
	static vec4_t		q2[MAXSTUDIOBONES];
	static float		pos3[MAXSTUDIOBONES][3];
	static vec4_t		q3[MAXSTUDIOBONES];
	static float		pos4[MAXSTUDIOBONES][3];
	static vec4_t		q4[MAXSTUDIOBONES];

	if (currententity->sequence >= pstudiohdr->numseq)
	{
		currententity->sequence = 0;
	}

	pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + currententity->sequence;

	f = CL_StudioEstimateFrame(pseqdesc, localClient);

	panim = R_GetAnim(r_model, pseqdesc);
	R_StudioCalcRotations(pos, q, pseqdesc, panim, f, localClient);

	if (pseqdesc->numblends > 1)
	{
		float				s;
		float				dadt;

		panim += pstudiohdr->numbones;
		R_StudioCalcRotations(pos2, q2, pseqdesc, panim, f, localClient);

		dadt = CL_StudioEstimateInterpolant(localClient);
		s = (currententity->blending[0] * dadt + currententity->prevblending[0] * (1.0f - dadt)) / 255.0f;

		R_StudioSlerpBones(q, pos, q2, pos2, s);

		if (pseqdesc->numblends == 4)
		{
			panim += pstudiohdr->numbones;
			R_StudioCalcRotations(pos3, q3, pseqdesc, panim, f, localClient);

			panim += pstudiohdr->numbones;
			R_StudioCalcRotations(pos4, q4, pseqdesc, panim, f, localClient);

			s = (currententity->blending[0] * dadt + currententity->prevblending[0] * (1.0f - dadt)) / 255.0f;
			R_StudioSlerpBones(q3, pos3, q4, pos4, s);

			s = (currententity->blending[1] * dadt + currententity->prevblending[1] * (1.0f - dadt)) / 255.0f;
			R_StudioSlerpBones(q, pos, q3, pos3, s);
		}
	}

	if (r_dointerp &&
		currententity->sequencetime &&
		(currententity->sequencetime + 0.2f > cl[localClient].time) &&
		(currententity->prevsequence < pstudiohdr->numseq))
	{
		// blend from last sequence
		static float		pos1b[MAXSTUDIOBONES][3];
		static vec4_t		q1b[MAXSTUDIOBONES];
		float				s;

		pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + currententity->prevsequence;
		panim = R_GetAnim(r_model, pseqdesc);
		// clip prevframe
		R_StudioCalcRotations(pos1b, q1b, pseqdesc, panim, currententity->prevframe, localClient);

		if (pseqdesc->numblends > 1)
		{
			panim += pstudiohdr->numbones;
			R_StudioCalcRotations(pos2, q2, pseqdesc, panim, currententity->prevframe, localClient);

			s = (currententity->prevseqblending[0]) / 255.0f;
			R_StudioSlerpBones(q1b, pos1b, q2, pos2, s);

			if (pseqdesc->numblends == 4)
			{
				panim += pstudiohdr->numbones;
				R_StudioCalcRotations(pos3, q3, pseqdesc, panim, currententity->prevframe, localClient);

				panim += pstudiohdr->numbones;
				R_StudioCalcRotations(pos4, q4, pseqdesc, panim, currententity->prevframe, localClient);

				s = (currententity->prevseqblending[0]) / 255.0f;
				R_StudioSlerpBones(q3, pos3, q4, pos4, s);

				s = (currententity->prevseqblending[1]) / 255.0f;
				R_StudioSlerpBones(q1b, pos1b, q3, pos3, s);
			}
		}

		s = 1.0f - (cl[localClient].time - currententity->sequencetime) * 5.0f;
		R_StudioSlerpBones(q, pos, q1b, pos1b, s);
	}
	else
	{
		//Con_DPrintf("prevframe = %4.2f\n", f);
		currententity->prevframe = f;
	}

	pbones = (mstudiobone_t*)((byte*)pstudiohdr + pstudiohdr->boneindex);

	// bounds checking
	if (r_playerinfo)
	{
		if (r_playerinfo->gaitsequence >= pstudiohdr->numseq)
		{
			r_playerinfo->gaitsequence = 0;
		}
	}

	// calc gait animation
	if (r_playerinfo && r_playerinfo->gaitsequence != 0)
	{
		if (r_playerinfo->gaitsequence >= pstudiohdr->numseq)
		{
			r_playerinfo->gaitsequence = 0;
		}

		pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + r_playerinfo->gaitsequence;

		panim = R_GetAnim(r_model, pseqdesc);
		R_StudioCalcRotations(pos2, q2, pseqdesc, panim, r_playerinfo->gaitframe, localClient);

		for (i = 0; i < pstudiohdr->numbones; i++)
		{
			if (!strcmp(pbones[i].name, "Bip01 Spine"))
			{
				break;
			}

			memcpy(pos[i], pos2[i], sizeof(pos[i]));
			memcpy(q[i], q2[i], sizeof(q[i]));
		}
	}

	for (i = 0; i < pstudiohdr->numbones; i++)
	{
		QuaternionMatrix(q[i], bonematrix);

		bonematrix[0][3] = pos[i][0];
		bonematrix[1][3] = pos[i][1];
		bonematrix[2][3] = pos[i][2];

		if (pbones[i].parent == -1)
		{
			R_ConcatTransforms(rotationmatrix, bonematrix, bonetransform[i]);
			R_ConcatTransforms(rotationmatrix, bonematrix, lighttransform[i]);

			// Apply client-side effects to the transformation matrix
			CL_FxTransform(currententity, bonetransform[i][0]);
		}
		else
		{
			R_ConcatTransforms(bonetransform[pbones[i].parent], bonematrix, bonetransform[i]);
			R_ConcatTransforms(lighttransform[pbones[i].parent], bonematrix, lighttransform[i]);
		}
	}
}

/*
====================
MatrixCopy

====================
*/
void MatrixCopy( float(*in)[4], float(*out)[4] )
{
	memcpy(out, in, sizeof(float) * 3 * 4);
}

/*
====================
R_StudioSaveBones

====================
*/
void R_StudioSaveBones( void )
{
	int		i;

	mstudiobone_t* pbones;
	pbones = (mstudiobone_t*)((byte*)pstudiohdr + pstudiohdr->boneindex);

	cached_numbones = pstudiohdr->numbones;

	for (i = 0; i < pstudiohdr->numbones; i++)
	{
		strncpy(cached_bonename[i], pbones[i].name, sizeof(cached_bonename[i]) - 1);
		cached_bonename[i][sizeof(cached_bonename[i]) - 1] = 0;

		MatrixCopy(bonetransform[i], cached_bonetransform[i]);
		MatrixCopy(lighttransform[i], cached_lighttransform[i]);
	}
}

/*
====================
R_StudioMergeBones

Merge bones of a child model with current one
====================
*/
void R_StudioMergeBones( model_t* psubmodel, int localClient )
{
	int					i, j;
	float				f;
	mstudiobone_t* pbones;
	mstudioseqdesc_t* pseqdesc;
	mstudioanim_t* panim;

	static float		pos[MAXSTUDIOBONES][3];
	float				bonematrix[3][4];
	static vec4_t		q[MAXSTUDIOBONES];

	if (currententity->sequence >= pstudiohdr->numseq)
	{
		currententity->sequence = 0;
	}

	pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + currententity->sequence;

	f = CL_StudioEstimateFrame(pseqdesc, localClient);

	panim = R_GetAnim(psubmodel, pseqdesc);
	R_StudioCalcRotations(pos, q, pseqdesc, panim, f, localClient);

	pbones = (mstudiobone_t*)((byte*)pstudiohdr + pstudiohdr->boneindex);

	for (i = 0; i < pstudiohdr->numbones; i++)
	{
		for (j = 0; j < cached_numbones; j++)
		{
			if (Q_strcasecmp(pbones[i].name, cached_bonename[j]) == 0)
			{
				MatrixCopy(cached_bonetransform[j], bonetransform[i]);
				MatrixCopy(cached_lighttransform[j], lighttransform[i]);
				break;
			}
		}
		if (j >= cached_numbones)
		{
			QuaternionMatrix(q[i], bonematrix);

			bonematrix[0][3] = pos[i][0];
			bonematrix[1][3] = pos[i][1];
			bonematrix[2][3] = pos[i][2];

			if (pbones[i].parent == -1)
			{
				R_ConcatTransforms(rotationmatrix, bonematrix, bonetransform[i]);
				R_ConcatTransforms(rotationmatrix, bonematrix, lighttransform[i]);

				// Apply client-side effects to the transformation matrix
				CL_FxTransform(currententity, bonetransform[i][0]);
			}
			else
			{
				R_ConcatTransforms(bonetransform[pbones[i].parent], bonematrix, bonetransform[i]);
				R_ConcatTransforms(lighttransform[pbones[i].parent], bonematrix, lighttransform[i]);
			}
		}
	}
}

/*
=================
AnimationAutomove
=================
*/
void AnimationAutomove( const edict_t* pEdict, float flTime )
{
}

/*
====================
SV_SetStudioHullPlane

Initialize studio hull plane
====================
*/
void SV_SetStudioHullPlane( mplane_t* pplane, int iBone, int k, float dist )
{
	pplane->type = PLANE_ANYZ;

	pplane->normal[0] = bonetransform[iBone][0][k];
	pplane->normal[1] = bonetransform[iBone][1][k];
	pplane->normal[2] = bonetransform[iBone][2][k];

	pplane->dist = pplane->normal[0] * bonetransform[iBone][0][3] +
		pplane->normal[1] * bonetransform[iBone][1][3] +
		pplane->normal[2] * bonetransform[iBone][2][3] +
		dist;
}

/*
====================
R_FlushStudioCache

====================
*/
void R_FlushStudioCache( void )
{
	R_InitStudioCache();
}

int boxpnt[6][4] =
{
	{ 0, 4, 6, 2 }, // +X
	{ 0, 1, 5, 4 }, // +Y
	{ 0, 2, 3, 1 }, // +Z
	{ 7, 5, 1, 3 }, // -X
	{ 7, 3, 2, 6 }, // -Y
	{ 7, 6, 4, 5 }, // -Z
};

vec_t hullcolor[8][3] =
{
	{ 1.0f, 1.0f, 1.0f },
	{ 1.0f, 0.5f, 0.5f },
	{ 0.5f, 1.0f, 0.5f },
	{ 1.0f, 1.0f, 0.5f },
	{ 0.5f, 0.5f, 1.0f },
	{ 1.0f, 0.5f, 1.0f },
	{ 0.5f, 1.0f, 1.0f },
	{ 1.0f, 1.0f, 1.0f }
};

/*
====================
R_StudioDrawHulls

====================
*/
void R_StudioDrawHulls( void )
{
	int			i, j;
	float		lv;
	vec3_t		tmp;
	vec3_t		p[8];
	mstudiobbox_t* pbbox;

	pbbox = (mstudiobbox_t*)((byte*)pstudiohdr + pstudiohdr->hitboxindex);

	R_TriangleSpriteTexture(cl_sprite_white, 0);

	for (i = 0; i < pstudiohdr->numhitboxes; i++)
	{
		for (j = 0; j < 8; j++)
		{
			tmp[0] = (j & 1) ? pbbox[i].bbmin[0] : pbbox[i].bbmax[0];
			tmp[1] = (j & 2) ? pbbox[i].bbmin[1] : pbbox[i].bbmax[1];
			tmp[2] = (j & 4) ? pbbox[i].bbmin[2] : pbbox[i].bbmax[2];

			VectorTransform(tmp, lighttransform[pbbox[i].bone], p[j]);
		}

		j = (pbbox[i].group % (MAXSTUDIOGROUPS / 2));

		tri_Begin(TRI_QUADS);
		tri_Color4f(hullcolor[j][0], hullcolor[j][1], hullcolor[j][2], 1.0f);
		tri_TexCoord2f(0, 0);

		for (j = 0; j < 6; j++)
		{
			tmp[0] = tmp[1] = tmp[2] = 0;
			tmp[j % 3] = (j < 3) ? 1.0f : -1.0f;
			R_StudioLighting(&lv, pbbox[i].bone, 0, tmp);

			tri_Brightness(lv);
			tri_Vertex3fv(p[boxpnt[j][0]]);
			tri_Vertex3fv(p[boxpnt[j][1]]);
			tri_Vertex3fv(p[boxpnt[j][2]]);
			tri_Vertex3fv(p[boxpnt[j][3]]);
			c_model_starts++;
			c_model_verts += 4;
		}

		tri_End();
	}
}

/*
====================
R_StudioAbsBB

====================
*/
void R_StudioAbsBB( void )
{
	int			j;
	float		lv;
	vec3_t		tmp;
	vec3_t		p[8];
	mstudioseqdesc_t* pseqdesc;

	pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + currententity->sequence;

	tri_RenderMode(kRenderTransAdd);

	R_TriangleSpriteTexture(cl_sprite_white, 0);

	for (j = 0; j < 8; j++)
	{
		p[j][0] = (j & 1) ? pseqdesc->bbmin[0] : pseqdesc->bbmax[0];
		p[j][1] = (j & 2) ? pseqdesc->bbmin[1] : pseqdesc->bbmax[1];
		p[j][2] = (j & 4) ? pseqdesc->bbmin[2] : pseqdesc->bbmax[2];

		VectorAdd(p[j], currententity->origin, p[j]);
	}

	tri_Begin(TRI_QUADS);
	tri_Color4f(0.5f, 0.5f, 1, 1);

	for (j = 0; j < 6; j++)
	{
		tmp[0] = tmp[1] = tmp[2] = 0;
		tmp[j % 3] = (j < 3) ? 1.0f : -1.0f;
		R_StudioLighting(&lv, -1, 0, tmp);

		tri_Brightness(lv);
		tri_Vertex3fv(p[boxpnt[j][0]]);
		tri_Vertex3fv(p[boxpnt[j][1]]);
		tri_Vertex3fv(p[boxpnt[j][2]]);
		tri_Vertex3fv(p[boxpnt[j][3]]);
		c_model_starts++;
		c_model_verts += 4;
	}

	tri_End();
	tri_RenderMode(kRenderNormal);
}

/*
====================
R_StudioDrawBones

====================
*/
void R_StudioDrawBones( void )
{
	int			i, j, k;
	float		lv;
	vec3_t		tmp;
	vec3_t		p[8];
	vec3_t		up, right, forward;
	vec3_t		a1;
	mstudiobone_t* pbones;

	pbones = (mstudiobone_t*)((byte*)pstudiohdr + pstudiohdr->boneindex);

	R_TriangleSpriteTexture(cl_sprite_white, 0);

	for (i = 0; i < pstudiohdr->numbones; i++)
	{
		if (pbones[i].parent == -1)
			continue;

		k = pbones[i].parent;

		a1[0] = a1[1] = a1[2] = 1.0f;
		up[0] = lighttransform[i][0][3] - lighttransform[k][0][3];
		up[1] = lighttransform[i][1][3] - lighttransform[k][1][3];
		up[2] = lighttransform[i][2][3] - lighttransform[k][2][3];
		if (up[0] > up[1])
		{
			if (up[0] > up[2])
				a1[0] = 0.0f;
			else
				a1[2] = 0.0f;
		}
		else
		{
			if (up[1] > up[2])
				a1[1] = 0.0f;
			else
				a1[2] = 0.0f;
		}

		CrossProduct(up, a1, right);
		VectorNormalize(right);
		CrossProduct(up, right, forward);
		VectorNormalize(forward);
		VectorScale(right, 2.0f, right);
		VectorScale(forward, 2.0f, forward);

		for (j = 0; j < 8; j++)
		{
			p[j][0] = lighttransform[k][0][3];
			p[j][1] = lighttransform[k][1][3];
			p[j][2] = lighttransform[k][2][3];

			if (j & 1)
			{
				VectorSubtract(p[j], right, p[j]);
			}
			else
			{
				VectorAdd(p[j], right, p[j]);
			}

			if (j & 2)
			{
				VectorSubtract(p[j], forward, p[j]);
			}
			else
			{
				VectorAdd(p[j], forward, p[j]);
			}

			if (j & 4)
			{
			}
			else
			{
				VectorAdd(p[j], up, p[j]);
			}
		}

		VectorNormalize(up);
		VectorNormalize(right);
		VectorNormalize(forward);

		tri_Begin(TRI_QUADS);
		tri_Color4f(1, 1, 1, 1);
		tri_TexCoord2f(0, 0);

		for (j = 0; j < 6; j++)
		{
			switch (j)
			{
			case 0:	VectorCopy(right, tmp); break;
			case 1:	VectorCopy(forward, tmp); break;
			case 2:	VectorCopy(up, tmp); break;
			case 3:	VectorScale(right, -1, tmp); break;
			case 4:	VectorScale(forward, -1, tmp); break;
			case 5:	VectorScale(up, -1, tmp); break;
			}

			R_StudioLighting(&lv, -1, 0, tmp);

			tri_Brightness(lv);
			tri_Vertex3fv(p[boxpnt[j][0]]);
			tri_Vertex3fv(p[boxpnt[j][1]]);
			tri_Vertex3fv(p[boxpnt[j][2]]);
			tri_Vertex3fv(p[boxpnt[j][3]]);
			c_model_starts++;
			c_model_verts += 4;
		}

		tri_End();
	}
}

/*
================
R_StudioTransformAuxVert
================
*/
void R_StudioTransformAuxVert( auxvert_t* av, int bone, vec_t* vert )
{
	av->fv[0] = DotProduct(vert, bonetransform[bone][0]) + bonetransform[bone][0][3];
	av->fv[1] = DotProduct(vert, bonetransform[bone][1]) + bonetransform[bone][1][3];
	av->fv[2] = DotProduct(vert, bonetransform[bone][2]) + bonetransform[bone][2][3];
	av->fv[3] = 1;
}

/*
====================
R_StudioLighting

====================
*/
void R_StudioLighting( float* lv, int bone, int flags, vec_t* normal )
{
	float illum;
	float lightcos;

	illum = r_ambientlight;

	if ((flags & STUDIO_NF_FLATSHADE) && drawstyle != 1)
	{
		illum += r_shadelight * 0.8f;
	}
	else
	{
		float r;

		if (bone == -1)
			lightcos = DotProduct(normal, r_plightvec);
		else
			lightcos = DotProduct(normal, r_blightvec[bone]); // -1 colinear, 1 opposite

		if (lightcos > 1)
			lightcos = 1;

		r = v_lambert.value;

		if (r < 1.0f)
		{
			lightcos = (r - lightcos) / (r + 1.0f);

			if (lightcos > 0.0f)
				illum += r_shadelight * lightcos;
		}
		else
		{
			illum += r_shadelight;
			lightcos = (lightcos + (r - 1.0f)) / r; 		// do modified hemispherical lighting

			if (lightcos > 0.0f)
				illum -= r_shadelight * lightcos;
		}

		if (illum <= 0)
			illum = 0;
	}

	if (illum > 255)
		illum = 255;

	*lv = lightgammatable[(int)(illum * 4.0f)] * (2.0f / (3.0f * 1023.0f));
}

/*
================
R_LightStrength

================
*/
void R_LightStrength( int bone, float* vert, float(*light)[4] )
{
	int	i;

	if (lightage[bone] != r_smodels_total)
	{
		for (i = 0; i < numlights; i++)
		{
			vec3_t lpos;

			lpos[0] = locallight[i]->origin[0] - lighttransform[bone][0][3];
			lpos[1] = locallight[i]->origin[1] - lighttransform[bone][1][3];
			lpos[2] = locallight[i]->origin[2] - lighttransform[bone][2][3];
			VectorIRotate(lpos, lighttransform[bone], lightbonepos[bone][i]);
		}

		lightage[bone] = r_smodels_total;
	}

	for (i = 0; i < numlights; i++)
	{
		VectorSubtract(vert, lightbonepos[bone][i], light[i]);
		light[i][3] = 0.0f;
	}
}

/*
====================
R_LightLambert

Lambert studio lighting

Designed to prevent the rear of a studio model losing its shape and looking too flat
The Lambert lighting is completely non-physical, it gives a purely percieved visual
enhancement and is an example of a forgiving lighting model
====================
*/
void R_LightLambert( float(*light)[4], float* normal, float* src, float* lambert )
{
	int		i;
	float	adjr, adjg, adjb;
	float	c;
	int		j;

	adjr = 0.0f;
	adjg = 0.0f;
	adjb = 0.0f;

	for (i = 0; i < numlights; i++)
	{
		float r2, r;

		r = -DotProduct(normal, light[i]);
		if (r > 0.0f)
		{
			if (light[i][3] == 0.0f)
			{
				r2 = DotProduct(light[i], light[i]);
				if (r2 > 0.0f)
					light[i][3] = locallightR2[i] / (r2 * sqrtf(r2));
				else
					light[i][3] = 1.0f;
			}

			c = r * light[i][3];
			adjr += locallinearlight[i][0] * c;
			adjg += locallinearlight[i][1] * c;
			adjb += locallinearlight[i][2] * c;
		}
	}

	// No light at all
	if (adjr == 0.0f && adjg == 0.0f && adjb == 0.0f)
	{
		lambert[0] = src[0];
		lambert[1] = src[1];
		lambert[2] = src[2];
		return;
	}

	//
	// Apply light effect
	//
	j = adjr + lineargammatable[(int)(src[0] * 1023.0f)];
	if (j > 1023)
		lambert[0] = 1.0f;
	else
		lambert[0] = screengammatable[j] / 1023.0f;

	j = adjg + lineargammatable[(int)(src[1] * 1023.0f)];
	if (j > 1023)
		lambert[1] = 1.0f;
	else
		lambert[1] = screengammatable[j] / 1023.0f;

	j = adjb + lineargammatable[(int)(src[2] * 1023.0f)];
	if (j > 1023)
		lambert[2] = 1.0f;
	else
		lambert[2] = screengammatable[j] / 1023.0f;
}

/*
================
BuildNormalIndexTable

================
*/
void BuildNormalIndexTable( void )
{
	int		j;
	int		i;
	mstudiomesh_t* pmesh;

	for (j = 0; j < psubmodel->numverts; j++)
	{
		g_NormalIndex[j] = -1;
	}

	for (j = 0; j < psubmodel->nummesh; j++)
	{
		short* ptricmds;

		pmesh = (mstudiomesh_t*)((byte*)pstudiohdr + psubmodel->meshindex) + j;
		ptricmds = (short*)((byte*)pstudiohdr + pmesh->triindex);

		while ((i = *(ptricmds++)) != 0)
		{
			if (i < 0)
			{
				i = -i;
			}

			for (; i > 0; i--, ptricmds += 4)
			{
				if (g_NormalIndex[ptricmds[0]] < 0)
					g_NormalIndex[ptricmds[0]] = ptricmds[1];
			}
		}
	}
}

/*
================
R_StudioChrome

================
*/
void R_StudioChrome( int* pchrome, int bone, vec_t* normal )
{
	float n;

	if (chromeage[bone] != r_smodels_total)
	{
		// calculate vectors from the viewer to the bone. This roughly adjusts for position
		vec3_t chromeupvec;		// chrome t vector in world reference frame
		vec3_t chromerightvec;	// chrome s vector in world reference frame
		vec3_t tmp;				// vector pointing at bone in world reference frame

		VectorScale(g_ChromeOrigin, -1.0f, tmp);

		tmp[0] += lighttransform[bone][0][3];
		tmp[1] += lighttransform[bone][1][3];
		tmp[2] += lighttransform[bone][2][3];

		VectorNormalize(tmp);
		CrossProduct(tmp, vright, chromeupvec);
		VectorNormalize(chromeupvec);
		CrossProduct(chromeupvec, tmp, chromerightvec);
		VectorNormalize(chromerightvec);

		VectorIRotate(chromeupvec, lighttransform[bone], r_chromeup[bone]);
		VectorIRotate(chromerightvec, lighttransform[bone], r_chromeright[bone]);

		chromeage[bone] = r_smodels_total;
	}

	// calc s coord
	n = DotProduct(normal, r_chromeright[bone]);
	pchrome[0] = (n + 1.0f) * (32.0f * 1024.0f);

	// calc t coord
	n = DotProduct(normal, r_chromeup[bone]);
	pchrome[1] = (n + 1.0f) * (32.0f * 1024.0f);
}

/*
================
R_LoadTextures

Load studio model textures
================
*/
studiohdr_t* R_LoadTextures( model_t* psubmodel )
{
	model_t* texmodel;

	if (pstudiohdr->textureindex)
		return pstudiohdr;

	texmodel = psubmodel->texmodel;
	if (!texmodel || !texmodel->cache.data)
	{
		char modelname[128];

		strcpy(modelname, psubmodel->name);
		strcpy(&modelname[strlen(modelname) - 4], "T.dol");

		texmodel = Mod_ForName(modelname, TRUE);
		psubmodel->texmodel = texmodel;

		strcpy(((studiohdr_t*)texmodel->cache.data)->name, modelname);
	}

	return (studiohdr_t*)texmodel->cache.data;
}

/*
====================
PaletteHueReplace

Remap palette
====================
*/
void PaletteHueReplace( byte* palette, int newHue, int start, int end )
{
	int		i;
	float	r, g, b;
	float	maxcol, mincol;
	float	hue, val, sat;

	hue = (float)(newHue * (360.0f / 255.0f));

	for (i = start; i <= end; i++)
	{
		r = palette[i * 3 + 0];
		g = palette[i * 3 + 1];
		b = palette[i * 3 + 2];

		maxcol = max(max(r, g), b) / 255.0f;
		mincol = min(min(r, g), b) / 255.0f;

		val = maxcol;
		sat = (maxcol - mincol) / maxcol;

		mincol = val * (1.0f - sat);

		if (hue <= 120.0f)
		{
			b = mincol;
			if (hue < 60)
			{
				r = val;
				g = mincol + hue * (val - mincol) / (120.0f - hue);
			}
			else
			{
				g = val;
				r = mincol + (120.0f - hue) * (val - mincol) / hue;
			}
		}
		else if (hue <= 240.0f)
		{
			r = mincol;
			if (hue < 180.0f)
			{
				g = val;
				b = mincol + (hue - 120.0f) * (val - mincol) / (240.0f - hue);
			}
			else
			{
				b = val;
				g = mincol + (240.0f - hue) * (val - mincol) / (hue - 120.0f);
			}
		}
		else
		{
			g = mincol;
			if (hue < 300.0f)
			{
				b = val;
				r = mincol + (hue - 240.0f) * (val - mincol) / (360.0f - hue);
			}
			else
			{
				r = val;
				b = mincol + (360.0f - hue) * (val - mincol) / (hue - 240.0f);
			}
		}
		palette[i * 3 + 0] = (byte)(r * 255.0f);
		palette[i * 3 + 1] = (byte)(g * 255.0f);
		palette[i * 3 + 2] = (byte)(b * 255.0f);
	}
}

/*
====================
R_ClearPlayerModels
====================
*/
void R_ClearPlayerModels( void )
{
	int		i;

	for (i = 0; i < MAX_CLIENTS; i++)
	{
		r_player_models[i].name[0] = 0;
		r_player_models[i].modelname[0] = 0;
		r_player_models[i].model = NULL;
	}
}

/*
====================
R_StudioGetSkin
====================
*/
skin_t* R_StudioGetSkin( int keynum )
{
	skin_t* pskin;

	pskin = pDM_RemapSkin[keynum];

	if (pskin && pskin->keynum == keynum)
		return pskin;

	pskin = &DM_RemapSkin[r_remapindex];
	r_remapindex = (r_remapindex + 1) % MAX_REMAP_SKINS;

	pDM_RemapSkin[keynum] = pskin;

	pskin->keynum = keynum;
	pskin->topcolor = -1;
	pskin->bottomcolor = -1;

	if (Cache_Check(&pskin->cache))
		Cache_Free(&pskin->cache);

	return pskin;
}

/*
====================
R_StudioReloadSkin
====================
*/
void R_StudioReloadSkin( model_t* pModel, int index, skin_t* pskin )
{
	mstudiotexture_t* ptexture;
	studiohdr_t* pbase;
	int			size;

	if (Cache_Check(&pskin->cache))
	{
		if (pskin->model == pModel)
			return;

		Cache_Free(&pskin->cache);
	}

	pskin->index = index;

	pbase = (studiohdr_t*)COM_LoadFileForMe(pModel->name, NULL);

	ptexture = (mstudiotexture_t*)((byte*)pbase + pbase->textureindex) + pskin->index;

	pskin->width = ptexture->width;
	pskin->height = ptexture->height;

	size = ptexture->width * ptexture->height + 768;
	Cache_Alloc(&pskin->cache, size, pskin->name);

	memcpy(pskin->cache.data, (byte*)pbase + ptexture->index, size);
	free(pbase);
}

/*
====================
R_StudioSetupSkin

Loads in appropriate texture for model
====================
*/
void R_StudioSetupSkin( studiohdr_t* ptexturehdr, int index )
{
	mstudiotexture_t* ptexture;
	skin_t* pskin;

	if (g_ForcedFaceFlags & STUDIO_NF_CHROME)
		return;

	ptexture = (mstudiotexture_t*)((byte*)ptexturehdr + ptexturehdr->textureindex) + index;

	if (currententity->index > 0 && !Q_strcasecmp(ptexture->name, "DM_Base.bmp"))
	{
		pskin = R_StudioGetSkin(currententity->index);

		if (pskin->model != r_model || pskin->topcolor != r_topcolor || pskin->bottomcolor != r_bottomcolor)
			Con_Printf("If you just died, blame Mike\n");

		if (pskin->gl_index)
		{
			GL_Bind(pskin->gl_index);
			return;
		}
	}

	GL_Bind(ptexture->texnum);
}

/*
===========
R_StudioSetupLighting
Applies lighting effects to model
set some global variables based on entity position
inputs:
outputs:
	r_ambientlight
	r_shadelight
===========
*/
void R_StudioSetupLighting( alight_t* plighting )
{
	int i;

	r_ambientlight = plighting->ambientlight;
	r_shadelight = plighting->shadelight;

	VectorCopy(plighting->plightvec, r_plightvec);

	for (i = 0; i < pstudiohdr->numbones; i++)
	{
		VectorIRotate(r_plightvec, lighttransform[i], r_blightvec[i]);
	}

	r_colormix[0] = plighting->color[0];
	r_colormix[1] = plighting->color[1];
	r_colormix[2] = plighting->color[2];
}

/*
====================
R_StudioSetupModel

Based on the body part, figure out which mesh it should be using
====================
*/
void R_StudioSetupModel( int bodypart )
{
	int index;

	if (bodypart > pstudiohdr->numbodyparts)
	{
		Con_DPrintf("R_StudioSetupModel: no such bodypart %d\n", bodypart);
		bodypart = 0;
	}

	pbodypart = (mstudiobodyparts_t*)((byte*)pstudiohdr + pstudiohdr->bodypartindex) + bodypart;

	index = currententity->body / pbodypart->base;
	index = index % pbodypart->nummodels;

	psubmodel = (mstudiomodel_t*)((byte*)pstudiohdr + pbodypart->modelindex) + index;
}

/*
====================
R_StudioInFrustum
====================
*/
int R_StudioInFrustum( void )
{
	int			i;
	vec3_t		mins, maxs;

	R_StudioRotateBBox(mins, maxs);

	for (i = 0; i < 4; i++)
	{
		if (BoxOnPlaneSide(mins, maxs, &frustum[i]) != 1)
			return FALSE;
	}

	return TRUE;
}

int R_StudioCheckLod( int localClient );

/*
====================
R_StudioDrawModel

====================
*/
int R_StudioDrawModel( int flags, int localClient, int checkbbox )
{
	alight_t lighting;
	vec3_t dir;

	if (currententity->renderfx == kRenderFxDeadPlayer)
	{
		player_state_t deadplayer;

		if (currententity->renderamt <= 0 || currententity->renderamt > cl[localClient].maxclients)
			return 0;

		// get copy of player
		deadplayer = cl[localClient].frames[cl[localClient].parsecount & cl_update_mask[localClient]].playerstate[currententity->renderamt - 1];

		// clear weapon, movement state
		deadplayer.number = currententity->renderamt - 1;
		deadplayer.weaponmodel = 0;
		deadplayer.gaitsequence = 0;

		// draw as though it were a player
		return R_StudioDrawPlayer(flags, &deadplayer, localClient);
	}

	r_model = currententity->model;
	pstudiohdr = (studiohdr_t*)Mod_Extradata(r_model);
	if (!pstudiohdr)
		return 0;

	if (flags & STUDIO_RENDER)
	{
		if (!R_StudioCheckLod(localClient))
			return 0;
	}

	R_StudioSetUpTransform(0, localClient);

	if (flags & STUDIO_RENDER)
	{
		// see if the bounding box lets us trivially reject, also sets
		if (checkbbox && !R_StudioCheckBBox())
			return 0;

		r_amodels_drawn++;
		r_smodels_total++; // render data cache cookie

		if (pstudiohdr->numbodyparts == 0)
			return 1;
	}

	if (currententity->movetype == MOVETYPE_FOLLOW)
	{
		R_StudioMergeBones(r_model, localClient);
	}
	else
	{
		R_StudioSetupBones(localClient);
	}

	R_StudioSaveBones();

	if (flags & STUDIO_EVENTS)
	{
		R_StudioCalcAttachments();
		R_StudioClientEvents(localClient);

		// copy attachments into global entity array
		if (currententity->index > 0)
			memcpy(CL_ENTITY(currententity->index, localClient)->attachment, currententity->attachment, sizeof(vec3_t) * 4);
	}

	if (flags & STUDIO_RENDER)
	{
		if (host_numclients == 1 && strcmp(currententity->model->name, "models/barnacle.dol") && R_StudioInFrustum())
			glHint(GL_CLIP_VOLUME_CLIPPING_HINT_EXT, GL_FASTEST);

		lighting.plightvec = dir;
		R_StudioDynamicLight(currententity, &lighting, localClient);

		R_StudioEntityLight(&lighting, localClient);

		// model and frame independant
		R_StudioSetupLighting(&lighting);

		// get remap colors
		r_topcolor = currententity->colormap & 0xFF;
		r_bottomcolor = (currententity->colormap & 0xFF00) >> 8;

		R_StudioRenderModel();

		glHint(GL_CLIP_VOLUME_CLIPPING_HINT_EXT, GL_NICEST);

		if (currententity->weaponmodel)
		{
			cl_entity_t		saveent;
			model_t* pweaponmodel;

			saveent = *currententity;

			pweaponmodel = cl[localClient].model_precache[currententity->weaponmodel];
			pstudiohdr = pweaponmodel ? (studiohdr_t*)Mod_Extradata(pweaponmodel) : NULL;
			if (pstudiohdr)
			{
				r_model = pweaponmodel;

				R_StudioMergeBones(pweaponmodel, localClient);

				R_StudioSetupLighting(&lighting);

				R_StudioRenderModel();

				R_StudioCalcAttachments();
			}

			*currententity = saveent;
		}
	}

	return 1;
}

/*
====================
R_StudioEstimateGait

====================
*/
void R_StudioEstimateGait( player_state_t* pplayer, int localClient )
{
	float dt;
	vec3_t est_velocity;

	dt = (cl[localClient].time - cl[localClient].oldtime);
	if (dt < 0)
		dt = 0;
	else if (dt > 1.0f)
		dt = 1;

	if (dt == 0 || r_playerinfo->renderframe == r_framecount)
	{
		r_gaitmovement = 0;
		return;
	}

	// VectorAdd(pplayer->velocity, pplayer->prediction_error, est_velocity);
	if (cl_gaitestimation.value)
	{
		VectorSubtract(currententity->origin, r_playerinfo->prevgaitorigin, est_velocity);
		VectorCopy(currententity->origin, r_playerinfo->prevgaitorigin);
		r_gaitmovement = Length(est_velocity);
		if (dt <= 0 || r_gaitmovement / dt < 5)
		{
			r_gaitmovement = 0;
			est_velocity[0] = 0;
			est_velocity[1] = 0;
		}
	}
	else
	{
		VectorCopy(pplayer->velocity, est_velocity);
		r_gaitmovement = Length(est_velocity) * dt;
	}

	if (est_velocity[1] == 0 && est_velocity[0] == 0)
	{
		float flYawDiff = currententity->angles[YAW] - r_playerinfo->gaityaw;

		flYawDiff = flYawDiff - (int)(flYawDiff / 360) * 360;
		if (flYawDiff > 180)
			flYawDiff -= 360;
		if (flYawDiff < -180)
			flYawDiff += 360;

		if (dt < 0.25f)
			flYawDiff *= dt * 4;
		else
			flYawDiff *= dt;

		r_playerinfo->gaityaw += flYawDiff;
		r_playerinfo->gaityaw = r_playerinfo->gaityaw - (int)(r_playerinfo->gaityaw / 360) * 360;

		r_gaitmovement = 0;
	}
	else
	{
		r_playerinfo->gaityaw = (atan2f(est_velocity[1], est_velocity[0]) * 180 / (float)M_PI);
		if (r_playerinfo->gaityaw > 180)
			r_playerinfo->gaityaw = 180;
		if (r_playerinfo->gaityaw < -180)
			r_playerinfo->gaityaw = -180;
	}
}

/*
====================
R_StudioProcessGait

====================
*/
void R_StudioProcessGait( player_state_t* pplayer, int localClient )
{
	mstudioseqdesc_t* pseqdesc;
	float dt;
	int iBlend;
	float flYaw;	 // view direction relative to movement

	if (currententity->sequence >= pstudiohdr->numseq)
	{
		currententity->sequence = 0;
	}

	pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + currententity->sequence;

	SV_StudioPlayerBlend(pseqdesc, &iBlend, &currententity->angles[PITCH]);

	currententity->prevangles[PITCH] = currententity->angles[PITCH];
	currententity->blending[0] = iBlend;
	currententity->prevblending[0] = currententity->blending[0];
	currententity->prevseqblending[0] = currententity->blending[0];

	dt = (cl[localClient].time - cl[localClient].oldtime);
	if (dt < 0)
		dt = 0;
	else if (dt > 1.0f)
		dt = 1;

	R_StudioEstimateGait(pplayer, localClient);

	// calc side to side turning
	flYaw = currententity->angles[YAW] - r_playerinfo->gaityaw;
	flYaw = flYaw - (int)(flYaw / 360) * 360;
	if (flYaw < -180)
		flYaw = flYaw + 360;
	if (flYaw > 180)
		flYaw = flYaw - 360;

	if (flYaw > 120)
	{
		r_playerinfo->gaityaw = r_playerinfo->gaityaw - 180;
		r_gaitmovement = -r_gaitmovement;
		flYaw = flYaw - 180;
	}
	else if (flYaw < -120)
	{
		r_playerinfo->gaityaw = r_playerinfo->gaityaw + 180;
		r_gaitmovement = -r_gaitmovement;
		flYaw = flYaw + 180;
	}

	// adjust torso
	currententity->controller[0] = ((flYaw / 4.0f) + 30) / (60.0f / 255.0f);
	currententity->controller[1] = ((flYaw / 4.0f) + 30) / (60.0f / 255.0f);
	currententity->controller[2] = ((flYaw / 4.0f) + 30) / (60.0f / 255.0f);
	currententity->controller[3] = ((flYaw / 4.0f) + 30) / (60.0f / 255.0f);
	currententity->prevcontroller[0] = currententity->controller[0];
	currententity->prevcontroller[1] = currententity->controller[1];
	currententity->prevcontroller[2] = currententity->controller[2];
	currententity->prevcontroller[3] = currententity->controller[3];

	currententity->angles[YAW] = r_playerinfo->gaityaw;
	if (currententity->angles[YAW] < -0)
		currententity->angles[YAW] += 360;
	currententity->prevangles[YAW] = currententity->angles[YAW];

	if (pplayer->gaitsequence >= pstudiohdr->numseq)
	{
		pplayer->gaitsequence = 0;
	}

	pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + pplayer->gaitsequence;

	// calc gait frame
	if (pseqdesc->linearmovement[0] > 0)
	{
		r_playerinfo->gaitframe += (r_gaitmovement / pseqdesc->linearmovement[0]) * pseqdesc->numframes;
	}
	else
	{
		r_playerinfo->gaitframe += pseqdesc->fps * dt;
	}

	// do modulo
	r_playerinfo->gaitframe = r_playerinfo->gaitframe - (int)(r_playerinfo->gaitframe / pseqdesc->numframes) * pseqdesc->numframes;
	if (r_playerinfo->gaitframe < 0)
		r_playerinfo->gaitframe += pseqdesc->numframes;
}

/*
====================
R_StudioFlushSkin
====================
*/
void R_StudioFlushSkin( void )
{
	skin_t* pskin;

	pskin = R_StudioGetSkin(currententity->index);
	pskin->topcolor = -1;
	pskin->bottomcolor = -1;

	if (Cache_Check(&pskin->cache))
		Cache_Free(&pskin->cache);
}

/*
====================
R_StudioDrawPlayer

====================
*/
int R_StudioDrawPlayer( int flags, player_state_t* pplayer, int localClient )
{
	alight_t lighting;
	vec3_t dir;
	player_model_t* state;
	player_info_t* pinfo;

	r_playerindex = pplayer->number;
	if (r_playerindex >= cl[localClient].maxclients || r_playerindex >= MAX_CLIENTS)
		return 0;

	state = &r_player_models[r_playerindex];
	pinfo = &cl[localClient].players[r_playerindex];

	if (!(developer.value == 0 && IsSinglePlayerGame()) && pinfo->model[0])
	{
		if (strcmp(state->name, pinfo->model))
		{
			Q_strncpy(state->name, pinfo->model, sizeof(state->name) - 1);
			state->name[sizeof(state->name) - 1] = 0;

			snprintf(state->modelname, sizeof(state->modelname), "models/player/%s/%s.dol", pinfo->model, pinfo->model);

			state->model = Mod_ForName(state->modelname, FALSE);
			if (!state->model)
				state->model = currententity->model;

			R_StudioFlushSkin();
		}
	}
	else
	{
		state->name[0] = 0;

		if (state->model != currententity->model)
		{
			state->model = currententity->model;
			R_StudioFlushSkin();
		}
	}

	r_model = state->model;

	if (r_model == NULL)
		return 0;

	pstudiohdr = (studiohdr_t*)Mod_Extradata(r_model);
	if (!pstudiohdr)
		return 0;

	if (flags & STUDIO_RENDER)
		R_StudioCheckLod(localClient);

	if (pplayer->gaitsequence)
	{
		vec3_t orig_angles;

		r_playerinfo = &r_playergait[localClient][r_playerindex];

		VectorCopy(currententity->angles, orig_angles);

		R_StudioProcessGait(pplayer, localClient);

		r_playerinfo->gaitsequence = pplayer->gaitsequence;
		r_playerinfo = NULL;

		R_StudioSetUpTransform(0, localClient);
		VectorCopy(orig_angles, currententity->angles);
	}
	else
	{
		currententity->controller[0] = 127;
		currententity->controller[1] = 127;
		currententity->controller[2] = 127;
		currententity->controller[3] = 127;
		currententity->prevcontroller[0] = currententity->controller[0];
		currententity->prevcontroller[1] = currententity->controller[1];
		currententity->prevcontroller[2] = currententity->controller[2];
		currententity->prevcontroller[3] = currententity->controller[3];

		r_playergait[localClient][r_playerindex].gaitsequence = 0;

		R_StudioSetUpTransform(0, localClient);
	}

	if (flags & STUDIO_RENDER)
	{
		// see if the bounding box lets us trivially reject, also sets
		if (!R_StudioCheckBBox())
			return 0;

		r_amodels_drawn++;
		r_smodels_total++; // render data cache cookie

		if (pstudiohdr->numbodyparts == 0)
			return 1;
	}

	r_playerinfo = &r_playergait[localClient][r_playerindex];
	R_StudioSetupBones(localClient);
	R_StudioSaveBones();
	r_playerinfo->renderframe = r_framecount;

	r_playerinfo = NULL;

	if (flags & STUDIO_EVENTS)
	{
		R_StudioCalcAttachments();
		R_StudioClientEvents(localClient);

		// copy attachments into global entity array
		if (currententity->index > 0)
			memcpy(CL_ENTITY(currententity->index, localClient)->attachment, currententity->attachment, sizeof(vec3_t) * 4);
	}

	if (flags & STUDIO_RENDER)
	{
		lighting.plightvec = dir;
		R_StudioDynamicLight(currententity, &lighting, localClient);

		R_StudioEntityLight(&lighting, localClient);

		// model and frame independant
		R_StudioSetupLighting(&lighting);

		// get remap colors
		r_topcolor = pinfo->topcolor;
		if (r_topcolor < 0)
			r_topcolor = 0;
		if (r_topcolor > 360)
			r_topcolor = 360;
		r_bottomcolor = pinfo->bottomcolor;
		if (r_bottomcolor < 0)
			r_bottomcolor = 0;
		if (r_bottomcolor > 360)
			r_bottomcolor = 360;

		R_StudioRenderModel();

		if (pplayer->weaponmodel)
		{
			cl_entity_t		saveent;
			model_t* pweaponmodel;

			saveent = *currententity;

			pweaponmodel = cl[localClient].model_precache[pplayer->weaponmodel];
			pstudiohdr = pweaponmodel ? (studiohdr_t*)Mod_Extradata(pweaponmodel) : NULL;
			if (pstudiohdr)
			{
				r_model = pweaponmodel;

				R_StudioMergeBones(pweaponmodel, localClient);

				R_StudioSetupLighting(&lighting);

				R_StudioRenderModel();

				R_StudioCalcAttachments();
			}

			*currententity = saveent;
		}
	}

	return 1;
}

/*
====================
R_StudioDynamicLight

Apply lighting effects to a model
====================
*/
void R_StudioDynamicLight( cl_entity_t* ent, alight_t* plight, int localClient )
{
	int			lnum;
	vec3_t		dist; // distance between dlight and entity origin
	colorVec	down, sky;
	vec3_t		light, skyvec;
	float		total;
	float		r, add;
	vec3_t		uporigin, upend;
	float		floor;
	vec3_t		color;

	// fullbright mode, set max brightness and go away
	if (r_fullbright.value == 1.0f)
	{
		plight->shadelight = 0;
		plight->ambientlight = 192;
		plight->plightvec[0] = 0.0f;
		plight->plightvec[1] = 0.0f;
		plight->plightvec[2] = -1.0f;
		plight->color[0] = 1.0f;
		plight->color[1] = 1.0f;
		plight->color[2] = 1.0f;
		return;
	}

	//
	// setup ambient lighting
	light[1] = 0.0f;
	light[0] = 0.0f;
	light[2] = 1.0f;

	if (!(ent->effects & EF_INVLIGHT))
		light[2] = -1.0f;

	VectorCopy(ent->origin, uporigin);
	uporigin[2] -= light[2] * 8.0f;

	sky.r = sky.g = sky.b = sky.a = 0;
	skyvec[0] = skyvec[1] = skyvec[2] = 0.0f;

	// check sky color values
	if ((cl_skycolor_r.value + cl_skycolor_g.value + cl_skycolor_b.value) != 0)
	{
		vec3_t end;
		msurface_t* psurf;

		end[0] = ent->origin[0] - cl_skyvec_x.value * 8192.0f;
		end[1] = ent->origin[1] - cl_skyvec_y.value * 8192.0f;
		end[2] = ent->origin[2] - cl_skyvec_z.value * 8192.0f;

		psurf = SurfaceAtPoint(cl[localClient].worldmodel, cl[localClient].worldmodel->nodes, uporigin, end);
		if ((ent->model->flags & STUDIO_FORCE_SKYLIGHT) || (psurf && (psurf->flags & SURF_DRAWSKY)))
		{
			sky.r = cl_skycolor_r.value;
			sky.g = cl_skycolor_g.value;
			sky.b = cl_skycolor_b.value;
			skyvec[0] = cl_skyvec_x.value;
			skyvec[1] = cl_skyvec_y.value;
			skyvec[2] = cl_skyvec_z.value;
		}
	}

	// see if the model is not illuminated by the sky
	VectorScale(light, 8192.0f, upend);
	VectorAdd(upend, uporigin, upend);

	down = R_LightVec(uporigin, upend);

	if ((sky.r + sky.g + sky.b) >= (down.r + down.g + down.b))
	{
		down = sky;
		VectorCopy(skyvec, light);
	}
	else
	{
		colorVec gcolor;
		float grad[4];

		uporigin[0] -= 16.0f;
		uporigin[1] -= 16.0f;
		upend[0] -= 16.0f;
		upend[1] -= 16.0f;
		gcolor = R_LightVec(uporigin, upend);
		grad[0] = (float)(gcolor.r + gcolor.g + gcolor.b) / 768.0f;

		uporigin[0] += 32.0f;
		upend[0] += 32.0f;
		gcolor = R_LightVec(uporigin, upend);
		grad[1] = (float)(gcolor.r + gcolor.g + gcolor.b) / 768.0f;

		uporigin[1] += 32.0f;
		upend[1] += 32.0f;
		gcolor = R_LightVec(uporigin, upend);
		grad[2] = (float)(gcolor.r + gcolor.g + gcolor.b) / 768.0f;

		uporigin[0] -= 32.0f;
		upend[0] -= 32.0f;
		gcolor = R_LightVec(uporigin, upend);
		grad[3] = (float)(gcolor.r + gcolor.g + gcolor.b) / 768.0f;

		// calc light direction
		light[0] = grad[0] - grad[1] - grad[2] + grad[3];
		light[1] = grad[0] + grad[1] - grad[2] - grad[3];
		VectorNormalize(light);
	}

	// Set floor light
	currententity->cvFloorColor[0] = down.r;
	currententity->cvFloorColor[1] = down.g;
	currententity->cvFloorColor[2] = down.b;
	currententity->cvFloorColor[3] = down.a;

	color[0] = down.r;
	color[1] = down.g;
	color[2] = down.b;

	// intentsity
	floor = max(max(color[0], color[1]), color[2]);
	if (floor == 0.0f)
		floor = 1.0f;

	VectorScale(light, floor, light);

	//
	// add dynamic lights

	for (lnum = 0; lnum < MAX_DLIGHTS; lnum++)
	{
		dlight_t* dl;

		dl = &cl_dlights[lnum];

		// it's dead already, so just skip
		if (dl->die < cl[localClient].time)
			continue;

		VectorSubtract(ent->origin, dl->origin, dist);

		r = Length(dist);
		add = (dl->radius - r); // squared radius
		if (add > 0.0f)
		{
			floor += add;

			if (r > 1.0f)
				VectorScale(dist, add / r, dist);
			else
				VectorScale(dist, add, dist);

			VectorAdd(light, dist, light);

			color[0] += dl->color.r * (add / 256.0f);
			color[1] += dl->color.g * (add / 256.0f);
			color[2] += dl->color.b * (add / 256.0f);
		}
	}

	if (ent->model->flags & STUDIO_DYNAMIC_LIGHT)
		total = 0.6f;
	else
		total = v_direct.value;

	VectorScale(light, total, light);

	plight->shadelight = Length(light);
	plight->ambientlight = (floor - plight->shadelight);

	floor = max(max(color[0], color[1]), color[2]);
	if (floor == 0.0f)
	{
		plight->color[0] = 1.0f;
		plight->color[1] = 1.0f;
		plight->color[2] = 1.0f;
	}
	else
	{
		plight->color[0] = color[0] * (1.0f / floor);
		plight->color[1] = color[1] * (1.0f / floor);
		plight->color[2] = color[2] * (1.0f / floor);
	}

	// clamp the lighting, so it doesn't "overbright" too much
	if (plight->ambientlight > 128)
		plight->ambientlight = 128;

	if ((plight->ambientlight + plight->shadelight) > 255)
		plight->shadelight = 255 - plight->ambientlight;

	VectorNormalize(light);
	VectorCopy(light, plight->plightvec);
}

/*
====================
R_StudioEntityLight

Apply entity lighting
====================
*/
void R_StudioEntityLight( alight_t* plight, int localClient )
{
	int		i, j, k;
	dlight_t* el;
	vec3_t	mid, pos;
	float	dist2, f;
	float	radius;
	float	lstrength[MAXLOCALLIGHTS];
	float	minstrength;

	VectorCopy(currententity->origin, pos);

	lstrength[0] = 0.0f;
	lstrength[1] = 0.0f;
	lstrength[2] = 0.0f;

	minstrength = 1000000.0f;

	j = 0;
	numlights = 0; // clear previous elights

	for (i = 0; i < MAX_ELIGHTS; i++)
	{
		el = &cl_elights[i];

		if ((el->die != 0.0f && el->die <= cl[localClient].time) || el->radius <= 0.0f)
			continue;

		// Beam entities
		if (BEAMENT_ENTITY(el->key) == currententity->index)
		{
			if (BEAMENT_ATTACHMENT(el->key) >= 1 && BEAMENT_ATTACHMENT(el->key) <= 4)
			{
				VectorCopy(currententity->attachment[BEAMENT_ATTACHMENT(el->key) - 1], el->origin);
			}
			else
			{
				VectorCopy(currententity->origin, el->origin);
			}
		}

		VectorSubtract(pos, el->origin, mid);

		f = DotProduct(mid, mid);
		radius = el->radius * el->radius; // squared radius

		if (f > radius)
			dist2 = (radius / f);
		else
			dist2 = 1.0f;

		if (dist2 > 0.004f)
		{
			int att;

			if (j < 3)
			{
				att = j;
			}
			else
			{
				att = -1;
				for (k = 0; k < j; k++)
				{
					if (lstrength[k] < minstrength && lstrength[k] < dist2)
					{
						att = k;
						minstrength = lstrength[k];
					}
				}
			}

			if (att != -1)
			{
				numlights = j;
				lstrength[att] = dist2;
				locallight[att] = el;
				locallightR2[att] = radius;

				locallinearlight[att][0] = lineargammatable[el->color.r * 4];
				locallinearlight[att][1] = lineargammatable[el->color.g * 4];
				locallinearlight[att][2] = lineargammatable[el->color.b * 4];

				if (j <= att)
					j = att + 1;
			}
		}
	}

	numlights = j;
}

/*
====================
CL_LookupSound

====================
*/
sfx_t* CL_LookupSound( const char* pName, int localClient )
{
	int i;
	sfx_t* pSound;

	for (i = 0; i < MAX_SOUNDS; i++)
	{
		pSound = cl[localClient].sound_precache[i];

		if (pSound && !strcmp(pName, pSound->name))
			return pSound;
	}

	return NULL;
}

/*
=========================
R_StudioCalcAttachments

=========================
*/
void R_StudioCalcAttachments( void )
{
	int i;
	mstudioattachment_t* pattachment;

	if (pstudiohdr->numattachments > 4)
	{
		Sys_Error("Too many attachments on %s\n", currententity->model->name);
		return;
	}

	// calculate attachment points
	pattachment = (mstudioattachment_t*)((byte*)pstudiohdr + pstudiohdr->attachmentindex);
	for (i = 0; i < pstudiohdr->numattachments; i++)
	{
		VectorTransform(pattachment[i].org, lighttransform[pattachment[i].bone], currententity->attachment[i]);
	}

	if (i > 0)
	{
		if (currententity->effects & EF_VIEWTARGET0)
		{
			VectorCopy(currententity->attachment[i - 1], cl[0].viewtargetposition);
		}
		if (currententity->effects & EF_VIEWTARGET1)
		{
			VectorCopy(currententity->attachment[i - 1], cl[1].viewtargetposition);
		}
	}
}

/*
=========================
R_StudioClientEvents

The entity's studio model description indicated an event was
fired during this frame, handle the event by it's tag ( e.g., muzzleflash, sound )
=========================
*/
void R_StudioClientEvents( int localClient )
{
	int				i;
	mstudioevent_t* pevent;
	mstudioseqdesc_t* pseqdesc;
	float			flStart, flEnd;
	static float	flCurTime[MAX_LOCAL_CLIENTS], flLastTime[MAX_LOCAL_CLIENTS];

	pseqdesc = (mstudioseqdesc_t*)((byte*)pstudiohdr + pstudiohdr->seqindex) + currententity->sequence;

	if (cl[localClient].time == cl[localClient].oldtime)
		return;

	if (flCurTime[localClient] != cl[localClient].time)
	{
		flLastTime[localClient] = flCurTime[localClient];
		flCurTime[localClient] = cl[localClient].time;
	}

	// EF_MUZZLEFLASH - do simple small light effect on attachment 0
	if (currententity->effects & EF_MUZZLEFLASH)
	{
		dlight_t* el;

		el = CL_AllocElight(0);
		VectorCopy(currententity->attachment[0], el->origin);
		el->radius = 16;
		el->decay = 320;
		el->color.r = 255;
		el->color.g = 192;
		el->color.b = 64;
		el->die = cl[localClient].time + 0.05f; // die in a couple of frames

		currententity->effects &= ~EF_MUZZLEFLASH;
	}

	if (pseqdesc->numevents)
	{
		pevent = (mstudioevent_t*)((byte*)pstudiohdr + pseqdesc->eventindex);

		flEnd = CL_StudioEstimateFrame(pseqdesc, localClient);
		flStart = flEnd - (flCurTime[localClient] - flLastTime[localClient]) * pseqdesc->fps * currententity->framerate;

		if (currententity->sequencetime == currententity->animtime)
		{
			if (!(pseqdesc->flags & STUDIO_LOOPING))
				flStart = -0.01f;
		}

		// Fire events
		for (i = 0; i < pseqdesc->numevents; i++, pevent++)
		{
			// client event numbers start at 5000 (e.g. 5001 is R_MuzzleFlash on entity attachment 0)
			if (pevent->event < 5000)
				continue;
			if (pevent->frame <= flStart || pevent->frame > flEnd)
				continue;

			switch (pevent->event)
			{
			case 5001:
				R_MuzzleFlash(currententity->attachment[0], atoi(pevent->options), localClient);
				break;
			case 5011:
				R_MuzzleFlash(currententity->attachment[1], atoi(pevent->options), localClient);
				break;
			case 5021:
				R_MuzzleFlash(currententity->attachment[2], atoi(pevent->options), localClient);
				break;
			case 5031:
				R_MuzzleFlash(currententity->attachment[3], atoi(pevent->options), localClient);
				break;
			case 5002:
				R_SparkEffect(currententity->attachment[0], atoi(pevent->options), -100, 100, localClient);
				break;
			// Client side sound
			case 5004:
			{
				sfx_t* sfx;

				sfx = CL_LookupSound(pevent->options, localClient);
				if (sfx)
					S_StartDynamicSound(cl[localClient].viewentity, 0, sfx, currententity->attachment[0], VOL_NORM, 1.0f, 0, PITCH_NORM, localClient);
				break;
			}
			default:
				break;
			}
		}
	}
}

/*
====================
R_StudioRenderModel

====================
*/
void R_StudioRenderModel( void )
{
	VectorCopy(r_origin, g_ChromeOrigin);
	g_ForcedFaceFlags = 0;

	if (currententity->renderfx == kRenderFxGlowShell)
	{
		currententity->renderfx = kRenderFxNone;
		R_StudioRenderFinal();

		g_ForcedFaceFlags = STUDIO_NF_CHROME;
		R_TriangleSpriteTexture(cl_sprite_shell, 0);
		currententity->renderfx = kRenderFxGlowShell;

		R_StudioRenderFinal();

		g_ForcedFaceFlags = 0;
	}
	else
	{
		R_StudioRenderFinal();
	}
}

/*
================
R_StudioRenderFinal

Finilize studio model rendering
================
*/
void R_StudioRenderFinal( void )
{
	int		i;
	int		rendermode;

	if (r_drawingviewmodel && host_numclients != 1 && r_drawviewmodel.value <= 1.5f)
	{
		if (currententity->model->name[12] != 'w' && currententity->model->name[10] != 'l')
			return;
	}

	pauxverts = auxverts;
	pvlightvalues = lightvalues;

	GL_DisableMultitexture();
	glPushMatrix();

	if (gl_smoothmodels.value)
		glShadeModel(GL_SMOOTH);

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	if (gl_affinemodels.value)
		glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_FASTEST);

	if (g_ForcedFaceFlags)
		rendermode = kRenderTransAdd;
	else
		rendermode = currententity->rendermode;

	if (r_drawentities.value == 2)
	{
		R_StudioDrawBones();
	}
	else if (r_drawentities.value == 3)
	{
		R_StudioDrawHulls();
	}
	else if (r_drawentities.value == 4)
	{
		tri_RenderMode(kRenderTransAdd);
		R_StudioDrawHulls();
		tri_RenderMode(kRenderNormal);
	}
	else
	{
		for (i = 0; i < pstudiohdr->numbodyparts; i++)
		{
			R_StudioSetupModel(i);

			if (rendermode != kRenderNormal)
			{
				if (rendermode == kRenderTransColor)
				{
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
				}
				else
				{
					glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

					if (rendermode == kRenderTransAdd)
					{
						glBlendFunc(GL_ONE, GL_ONE);
						glColor4f(r_blend, r_blend, r_blend, 1);
						glDepthMask(GL_FALSE);
					}
					else
					{
						glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
						glColor4f(1, 1, 1, r_blend);
						glDepthMask(GL_TRUE);
					}
				}

				glEnable(GL_BLEND);
			}

			R_StudioDrawPoints();

			glDepthMask(GL_TRUE);
		}
	}

	if (rendermode != kRenderNormal)
		glDisable(GL_BLEND);

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glShadeModel(GL_FLAT);

	if (gl_affinemodels.value)
		glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);

	glPopMatrix();
}

void BuildGlowShellVerts( vec3_t* pstudioverts, auxvert_t* pauxverts );

/*
================
GLR_StudioDrawPoints

================
*/
void GLR_StudioDrawPoints( void )
{
	int					i, j;
	byte* pvertbone;
	byte* pnormbone;
	vec3_t* pstudioverts;
	vec3_t* pstudionorms;
	mstudiotexture_t* ptexture;
	auxvert_t* av;
	float* lv;
	vec3_t				fl;
	float				lv_tmp;
	studiohdr_t* ptexturehdr;
	short* pskinref;
	int					flags;

	pvertbone = ((byte*)pstudiohdr + psubmodel->vertinfoindex);
	pnormbone = ((byte*)pstudiohdr + psubmodel->norminfoindex);
	ptexturehdr = R_LoadTextures(r_model);
	ptexture = (mstudiotexture_t*)((byte*)ptexturehdr + ptexturehdr->textureindex);

	pmesh = (mstudiomesh_t*)((byte*)pstudiohdr + psubmodel->meshindex);

	pstudioverts = (vec3_t*)((byte*)pstudiohdr + psubmodel->vertindex);
	pstudionorms = (vec3_t*)((byte*)pstudiohdr + psubmodel->normindex);

	pskinref = (short*)((byte*)ptexturehdr + ptexturehdr->skinindex);
	if (currententity->skin != 0 && currententity->skin < ptexturehdr->numskinfamilies)
		pskinref += (currententity->skin * ptexturehdr->numskinref);

	// we are rendering glowshell
	if (currententity->renderfx == kRenderFxGlowShell)
	{
		BuildGlowShellVerts(pstudioverts, pauxverts);
	}
	else // normal rendering
	{
		for (i = 0; i < psubmodel->numverts; i++)
		{
			av = &pauxverts[i];
			R_StudioTransformAuxVert(av, pvertbone[i], pstudioverts[i]);
		}
	}

	for (i = 0; i < psubmodel->numverts; i++)
	{
		R_LightStrength(pvertbone[i], pstudioverts[i], lightpos[i]);
	}

//
// clip and draw all triangles
//
	lv = (float*)pvlightvalues;
	for (j = 0; j < psubmodel->nummesh; j++)
	{
		int k;

		flags = ptexture[pskinref[pmesh[j].skinref]].flags | g_ForcedFaceFlags;
		if (r_fullbright.value >= 2)
			flags &= ~(STUDIO_NF_FLATSHADE | STUDIO_NF_CHROME);

		if (currententity->rendermode == kRenderTransAdd)
		{
			for (k = 0; k < pmesh[j].numnorms; k++, lv += 4)
			{
				lv[0] = r_blend;
				lv[1] = r_blend;
				lv[2] = r_blend;
				lv[3] = r_blend;

				if (flags & STUDIO_NF_CHROME)
					R_StudioChrome(chrome[k], *pnormbone, (float*)pstudionorms);
			}
		}
		else
		{
			for (k = 0; k < pmesh[j].numnorms; k++, lv += 4, pstudionorms++, pnormbone++)
			{
				R_StudioLighting(&lv_tmp, *pnormbone, flags, (float*)pstudionorms);

				if (flags & STUDIO_NF_CHROME)
					R_StudioChrome(chrome[k], *pnormbone, (float*)pstudionorms);

				lv[0] = lv_tmp * r_colormix[0];
				lv[1] = lv_tmp * r_colormix[1];
				lv[2] = lv_tmp * r_colormix[2];
				lv[3] = r_blend;
			}
		}
	}

	pstudionorms = (vec3_t*)((byte*)pstudiohdr + psubmodel->normindex);
	for (j = 0; j < psubmodel->nummesh; j++)
	{
		float s, t;
		short* ptricmds;

		pmesh = (mstudiomesh_t*)((byte*)pstudiohdr + psubmodel->meshindex) + j;
		ptricmds = (short*)((byte*)pstudiohdr + pmesh->triindex);
		c_model_tris += pmesh->numtris;

		flags = ptexture[pskinref[pmesh->skinref]].flags | g_ForcedFaceFlags;
		if (r_fullbright.value >= 2)
			flags &= ~(STUDIO_NF_FLATSHADE | STUDIO_NF_CHROME);

		if (r_fullbright.value < 2)
		{
			s = 1.0f / ptexture[pskinref[pmesh->skinref]].width;
			t = 1.0f / ptexture[pskinref[pmesh->skinref]].height;

			R_StudioSetupSkin(ptexturehdr, pskinref[pmesh->skinref]);
		}
		else
		{
			R_TriangleSpriteTexture(cl_sprite_white, 0);

			s = 1.0f / 256;
			t = 1.0f / 256;
		}

		if (flags & STUDIO_NF_CHROME)
		{
			s *= 1.0f / 1024;
			t *= 1.0f / 1024;

			if (g_ForcedFaceFlags & STUDIO_NF_CHROME)
			{
				while ((i = *(ptricmds++)) != 0)
				{
					if (i < 0)
					{
						glBegin(GL_TRIANGLE_FAN);
						i = -i;
					}
					else
					{
						glBegin(GL_TRIANGLE_STRIP);
					}

					c_model_starts++;
					c_model_verts += i;
					for (; i > 0; i--, ptricmds += 4)
					{
						glTexCoord2f(chrome[g_NormalIndex[ptricmds[0]]][0] * s, chrome[g_NormalIndex[ptricmds[0]]][1] * t);

						av = &pauxverts[ptricmds[0]];
						glVertex3f(av->fv[0], av->fv[1], av->fv[2]);
					}

					glEnd();
				}
			}
			else
			{
				while ((i = *(ptricmds++)) != 0)
				{
					if (i < 0)
					{
						glBegin(GL_TRIANGLE_FAN);
						i = -i;
					}
					else
					{
						glBegin(GL_TRIANGLE_STRIP);
					}

					c_model_starts++;
					c_model_verts += i;
					for (; i > 0; i--, ptricmds += 4)
					{
						glTexCoord2f(chrome[ptricmds[1]][0] * s, chrome[ptricmds[1]][1] * t);

						R_LightLambert(lightpos[ptricmds[0]], pstudionorms[ptricmds[1]], pvlightvalues[ptricmds[1]], fl);
						glColor4f(fl[0], fl[1], fl[2], r_blend);

						av = &pauxverts[ptricmds[0]];
						glVertex3f(av->fv[0], av->fv[1], av->fv[2]);
					}

					glEnd();
				}
			}
		}
		else
		{
			while ((i = *(ptricmds++)) != 0)
			{
				if (i < 0)
				{
					glBegin(GL_TRIANGLE_FAN);
					i = -i;
				}
				else
				{
					glBegin(GL_TRIANGLE_STRIP);
				}

				c_model_starts++;
				c_model_verts += i;
				for (; i > 0; i--, ptricmds += 4)
				{
					glTexCoord2f(ptricmds[2] * s, ptricmds[3] * t);

					R_LightLambert(lightpos[ptricmds[0]], pstudionorms[ptricmds[1]], pvlightvalues[ptricmds[1]], fl);
					glColor4f(fl[0], fl[1], fl[2], r_blend);

					av = &pauxverts[ptricmds[0]];
					glVertex3f(av->fv[0], av->fv[1], av->fv[2]);
				}

				glEnd();
			}
		}
	}
}

/*
====================
R_StudioBodyModel
====================
*/
int R_StudioBodyModel( int bodypart )
{
	mstudiobodyparts_t* part;

	if (bodypart >= pstudiohdr->numbodyparts)
		return 0;

	part = (mstudiobodyparts_t*)((byte*)pstudiohdr + pstudiohdr->bodypartindex) + bodypart;
	if (part->nummodels < 2)
		return 0;

	return (currententity->body / part->base) % part->nummodels;
}

/*
====================
R_StudioPrimaryModel
====================
*/
int R_StudioPrimaryModel( int bodypart )
{
	int		i, model, count;
	mstudiolod_t* plod;

	plod = (mstudiolod_t*)((byte*)pstudiohdr + pstudiohdr->lodindex) + bodypart * pstudiohdr->lodstride;
	model = R_StudioBodyModel(bodypart);

	count = 0;
	for (i = 0; i < pstudiohdr->numlodmodels; i++)
	{
		count += 1 + plod[i].numlods;
		if (model < count)
			break;
	}

	return i;
}

/*
====================
R_StudioSetLod
====================
*/
void R_StudioSetLod( int bodypart, int primary, int lod )
{
	int		i, model;
	mstudiolod_t* plod;
	mstudiobodyparts_t* part;

	if (bodypart >= pstudiohdr->numbodyparts)
		return;

	plod = (mstudiolod_t*)((byte*)pstudiohdr + pstudiohdr->lodindex) + bodypart * pstudiohdr->lodstride;

	model = lod;
	for (i = 0; i < pstudiohdr->numlodmodels && i < primary; i++)
	{
		model += 1 + plod[i].numlods;
	}

	part = (mstudiobodyparts_t*)((byte*)pstudiohdr + pstudiohdr->bodypartindex) + bodypart;
	if (primary >= part->nummodels)
		return;

	currententity->body += (model - (currententity->body / part->base) % part->nummodels) * part->base;
}

/*
====================
R_StudioCheckLod
====================
*/
int R_StudioCheckLod( int localClient )
{
	int		i, j;
	int		lod, primary;
	float	dist, fov, frac, range;
	vec3_t	tmp;
	mstudiolod_t* plod;

	VectorSubtract(currententity->origin, r_refdef.vieworg, tmp);

	fov = scr_fov_value[localClient] * 1.7f;
	if (fov < 90.0f)
		fov = 90.0f;
	dist = Length(tmp) * (fov / 90.0f);

	if (currententity->rendermode != kRenderNormal)
	{
		if (currententity->renderamt <= 0)
			return FALSE;
	}
	else if (pstudiohdr->fadestart && dist > pstudiohdr->fadestart)
	{
		range = pstudiohdr->fadeend - pstudiohdr->fadestart;
		frac = 1.0f;
		if (range > dist - pstudiohdr->fadestart && range != 0.0f)
			frac = (dist - pstudiohdr->fadestart) / range;

		currententity->rendermode = kRenderTransAlpha;
		currententity->renderamt = (int)((1.0f - frac) * 255.0f);
		if (currententity->renderamt < 5)
			currententity->renderamt = 0;

		AddTEntity(currententity, localClient);
		return FALSE;
	}

	if (!pstudiohdr->lodstride)
		return TRUE;

	lod = 0;
	for (i = 0; i < pstudiohdr->lodstride; i++)
	{
		plod = (mstudiolod_t*)((byte*)pstudiohdr + pstudiohdr->lodindex) + i * pstudiohdr->lodstride;
		if (!plod->numlods)
			break;

		primary = R_StudioPrimaryModel(i);
		plod += primary;

		j = 0;
		if (host_numclients >= 2 && plod->distance[0])
		{
			lod = 0;
			j = 1;
		}

		for (; j < 4 && plod->distance[j]; j++)
		{
			range = plod->distance[j];
			if (host_numclients >= 2)
				range *= 0.6f;

			lod = j;
			if (dist < range)
				break;
			lod = j + 1;
		}

		R_StudioSetLod(i, primary, lod);
	}

	return TRUE;
}

glbatch_t	r_studioverts;

/*
================
R_StudioBind
================
*/
void R_StudioBind( int texnum )
{
	extern int currenttexture;

	if (currenttexture != texnum)
		GL_DrawBatch(&r_studioverts);
	GL_Bind(texnum);
}

/*
================
R_StudioBeginStrip
================
*/
int R_StudioBeginStrip( int numverts )
{
	if (numverts < 0)
	{
		numverts = -numverts;
		GL_AddToBatch(&r_studioverts, numverts, GS_PRIM_TRIANGLE_FAN, GL_ARRAYS_FLOAT4);
	}
	else
	{
		GL_AddToBatch(&r_studioverts, numverts, GS_PRIM_TRIANGLE_STRIP, GL_ARRAYS_FLOAT4);
	}
	return numverts;
}

/*
================
R_StudioTransformVertex
================
*/
static inline void R_StudioTransformVertex( auxvert_t* av, int bone, const float* vert )
{
	vec4_t point __attribute__((aligned(16))) = { vert[0], vert[1], vert[2], 1 };

	__asm__ __volatile__(
		"vmulx.xyzw	$vf1, $vf0, $vf0x\n"
		"vadd.xyzw	$vf1, $vf1, $vf0\n"
		"lqc2		$vf4, 0(%0)\n"
		"lqc2		$vf5, 0(%1)\n"
		"vmul.xyzw	$vf5, $vf4, $vf5\n"
		"vaddy.x	$vf5, $vf5, $vf5y\n"
		"vaddz.x	$vf5, $vf5, $vf5z\n"
		"vaddw.x	$vf5, $vf5, $vf5w\n"
		"vaddx.x	$vf1, $vf0, $vf5x\n"
		"lqc2		$vf5, 16(%1)\n"
		"vmul.xyzw	$vf5, $vf4, $vf5\n"
		"vaddy.x	$vf5, $vf5, $vf5y\n"
		"vaddz.x	$vf5, $vf5, $vf5z\n"
		"vaddw.x	$vf5, $vf5, $vf5w\n"
		"vaddx.y	$vf1, $vf0, $vf5x\n"
		"lqc2		$vf5, 32(%1)\n"
		"vmul.xyzw	$vf5, $vf4, $vf5\n"
		"vaddy.x	$vf5, $vf5, $vf5y\n"
		"vaddz.x	$vf5, $vf5, $vf5z\n"
		"vaddw.x	$vf5, $vf5, $vf5w\n"
		"vaddx.z	$vf1, $vf0, $vf5x\n"
		"sqc2		$vf1, 0(%2)\n"
		: : "r" (point), "r" (bonetransform[bone]), "r" (av->fv) : "memory");
}

/*
================
R_StudioVertex
================
*/
static inline __attribute__((always_inline)) void R_StudioVertex( float s, float t, const float* scale, const float* color, const float* position )
{
	vec4_t st __attribute__((aligned(16))) = { s, t, 1, 0 };

	__asm__ __volatile__(
		"lq			$8, 0(%0)\n"
		"sq			$8, 0(%1)\n"
		"lq			$8, 0(%2)\n"
		"sq			$8, 0(%3)\n"
		"lqc2		$vf4, 0(%4)\n"
		"lqc2		$vf5, 0(%5)\n"
		"vmul.xyzw	$vf5, $vf4, $vf5\n"
		"sqc2		$vf5, 0(%6)\n"
		: : "r" (position), "r" (r_studioverts.position),
			"r" (color), "r" (r_studioverts.color),
			"r" (st), "r" (scale), "r" (r_studioverts.texcoord)
		: "$8", "memory");

	r_studioverts.position += 4;
	r_studioverts.color += 4;
	r_studioverts.texcoord += 4;
}

/*
================
R_StudioDrawPoints

================
*/
void R_StudioDrawPoints( void )
{
	int					i, j;
	byte* pvertbone;
	byte* pnormbone;
	vec3_t* pstudioverts;
	vec3_t* pstudionorms;
	mstudiotexture_t* ptexture;
	auxvert_t* av;
	float* lv;
	vec4_t fl __attribute__((aligned(16)));
	float				lv_tmp;
	studiohdr_t* ptexturehdr;
	short* pskinref;
	int					flags;

	pvertbone = ((byte*)pstudiohdr + psubmodel->vertinfoindex);
	pnormbone = ((byte*)pstudiohdr + psubmodel->norminfoindex);
	ptexturehdr = R_LoadTextures(r_model);
	if (!ptexturehdr)
		return;
	ptexture = (mstudiotexture_t*)((byte*)ptexturehdr + ptexturehdr->textureindex);

	pmesh = (mstudiomesh_t*)((byte*)pstudiohdr + psubmodel->meshindex);

	pstudioverts = (vec3_t*)((byte*)pstudiohdr + psubmodel->vertindex);
	pstudionorms = (vec3_t*)((byte*)pstudiohdr + psubmodel->normindex);

	pskinref = (short*)((byte*)ptexturehdr + ptexturehdr->skinindex);
	if (currententity->skin != 0 && currententity->skin < ptexturehdr->numskinfamilies)
		pskinref += (currententity->skin * ptexturehdr->numskinref);

	// we are rendering glowshell
	if (currententity->renderfx == kRenderFxGlowShell)
	{
		BuildNormalIndexTable();
		BuildGlowShellVerts(pstudioverts, pauxverts);
	}
	else // normal rendering
	{
		for (i = 0; i < psubmodel->numverts; i++)
		{
			av = &pauxverts[i];
			R_StudioTransformVertex(av, pvertbone[i], pstudioverts[i]);
		}
	}

	if (host_numclients == 1)
	{
		pstudioverts = (vec3_t*)((byte*)pstudiohdr + psubmodel->vertindex);
		pvertbone = ((byte*)pstudiohdr + psubmodel->vertinfoindex);
		for (i = 0; i < psubmodel->numverts; i++)
		{
			R_LightStrength(pvertbone[i], pstudioverts[i], lightpos[i]);
		}
	}

//
// clip and draw all triangles
//
	lv = (float*)pvlightvalues;
	for (j = 0; j < psubmodel->nummesh; j++)
	{
		int k;

		flags = ptexture[pskinref[pmesh[j].skinref]].flags | g_ForcedFaceFlags;
		if (r_fullbright.value >= 2)
			flags &= ~(STUDIO_NF_FLATSHADE | STUDIO_NF_CHROME);

		if (currententity->rendermode == kRenderTransAdd)
		{
			for (k = 0; k < pmesh[j].numnorms; k++, lv += 4)
			{
				// ScriptedSnark: in PC engine there was 2.0f/3.0f, but I get always get here wrong value, and it's tough to match, so let this mega magic float stay where it stays
				lv[0] = lv[1] = lv[2] = lv[3] = r_blend * 0.6666665f;

				if (flags & STUDIO_NF_CHROME)
					R_StudioChrome(chrome[k], *pnormbone, (float*)pstudionorms);
			}
		}
		else
		{
			for (k = 0; k < pmesh[j].numnorms; k++, lv += 4, pstudionorms++, pnormbone++)
			{
				R_StudioLighting(&lv_tmp, *pnormbone, flags, (float*)pstudionorms);

				if (flags & STUDIO_NF_CHROME)
					R_StudioChrome(chrome[((byte*)lv - (byte*)pvlightvalues) / sizeof(vec4_t)], *pnormbone, (float*)pstudionorms);

				lv[0] = lv_tmp * r_colormix[0];
				lv[1] = lv_tmp * r_colormix[1];
				lv[2] = lv_tmp * r_colormix[2];
				lv[3] = r_blend;
			}
		}
	}

	pstudionorms = (vec3_t*)((byte*)pstudiohdr + psubmodel->normindex);
	for (j = 0; j < psubmodel->nummesh; j++)
	{
		vec4_t scale __attribute__((aligned(16))) = { 1, 1, 1, 1 };
		short* ptricmds;

		pmesh = (mstudiomesh_t*)((byte*)pstudiohdr + psubmodel->meshindex) + j;
		ptricmds = (short*)((byte*)pstudiohdr + pmesh->triindex);
		c_model_tris += pmesh->numtris;

		flags = ptexture[pskinref[pmesh->skinref]].flags | g_ForcedFaceFlags;
		if (r_fullbright.value >= 2)
		{
			flags &= ~(STUDIO_NF_FLATSHADE | STUDIO_NF_CHROME);

			R_TriangleSpriteTexture(cl_sprite_white, 0);

			scale[0] = 1.0f / 256;
			scale[1] = 1.0f / 256;
		}
		else
		{
			scale[0] = 1.0f / ptexture[pskinref[pmesh->skinref]].width;
			scale[1] = 1.0f / ptexture[pskinref[pmesh->skinref]].height;

			// Forced chrome
			if (!(g_ForcedFaceFlags & STUDIO_NF_CHROME))
				R_StudioBind(ptexture[pskinref[pmesh->skinref]].texnum);
		}

		if (g_ForcedFaceFlags & STUDIO_NF_CHROME)
		{
			scale[0] *= 1.0f / 1024;
			scale[1] *= 1.0f / 1024;

			while ((i = *(ptricmds++)) != 0)
			{
				i = R_StudioBeginStrip(i);

				c_model_starts++;
				c_model_verts += i;
				for (; i > 0; i--, ptricmds += 4)
				{
					av = &pauxverts[ptricmds[0]];
					R_StudioVertex(chrome[g_NormalIndex[ptricmds[0]]][0], chrome[g_NormalIndex[ptricmds[0]]][1], scale, gl_color, av->fv);
				}
			}
		}
		else if (flags & STUDIO_NF_CHROME)
		{
			scale[0] *= 1.0f / 1024;
			scale[1] *= 1.0f / 1024;

			while ((i = *(ptricmds++)) != 0)
			{
				i = R_StudioBeginStrip(i);

				c_model_starts++;
				c_model_verts += i;
				for (; i > 0; i--, ptricmds += 4)
				{
					lv = pvlightvalues[ptricmds[1]];
					av = &pauxverts[ptricmds[0]];
					R_StudioVertex(chrome[ptricmds[1]][0], chrome[ptricmds[1]][1], scale, lv, av->fv);
				}
			}
		}
		else if (numlights > 0 && host_numclients == 1)
		{
			while ((i = *(ptricmds++)) != 0)
			{
				i = R_StudioBeginStrip(i);

				c_model_starts++;
				c_model_verts += i;
				for (; i > 0; i--, ptricmds += 4)
				{
					lv = pvlightvalues[ptricmds[1]];
					fl[3] = r_blend;
					R_LightLambert(lightpos[ptricmds[0]], pstudionorms[ptricmds[1]], lv, fl);
					av = &pauxverts[ptricmds[0]];
					R_StudioVertex(ptricmds[2], ptricmds[3], scale, fl, av->fv);
				}
			}
		}
		else
		{
			while ((i = *(ptricmds++)) != 0)
			{
				i = R_StudioBeginStrip(i);

				c_model_starts++;
				c_model_verts += i;
				for (; i > 0; i--, ptricmds += 4)
				{
					lv = pvlightvalues[ptricmds[1]];
					av = &pauxverts[ptricmds[0]];
					R_StudioVertex(ptricmds[2], ptricmds[3], scale, lv, av->fv);
				}
			}
		}
	}

	GL_DrawBatch(&r_studioverts);
}

/*
================
BuildGlowShellVerts

================
*/
void BuildGlowShellVerts( vec3_t* pstudioverts, auxvert_t* pauxverts )
{
	int	i;
	byte* pvertbone;
	vec3_t* pstudionorms;
	auxvert_t* av;
	float	vscale = currententity->renderamt * 0.05f;

	pvertbone = ((byte*)pstudiohdr + psubmodel->vertinfoindex);
	pstudionorms = (vec3_t*)((byte*)pstudiohdr + psubmodel->normindex);

	for (i = 0; i < pstudiohdr->numbones; i++)
	{
		chromeage[i] = 0;
	}

	for (i = 0; i < psubmodel->numverts; i++)
	{
		vec3_t vert;

		VectorMA(pstudioverts[i], vscale, pstudionorms[g_NormalIndex[i]], vert);
		av = &pauxverts[i];
		R_StudioTransformAuxVert(av, pvertbone[i], vert);
	}

	g_ChromeOrigin[0] = cosf(r_glowshellfreq.value * cl[0].time) * 4000.0f;
	g_ChromeOrigin[1] = sinf(r_glowshellfreq.value * cl[0].time) * 4000.0f;
	g_ChromeOrigin[2] = cosf(r_glowshellfreq.value * cl[0].time * 0.33f) * 4000.0f;

	tri_Color4ub(currententity->rendercolor.r, currententity->rendercolor.g, currententity->rendercolor.b, 255);
}
