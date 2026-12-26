// r_trans.c - transparent objects

#include <GL/gl.h>
#if !HLGBX_PS2GL
#include "../Gbx/OpenGL.h"
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "cl_tent.h"
#include "console.h"
#include "mathlib.h"
#include "pmove.h"
#include "render.h"
#include "r_studio.h"
#include "r_trans.h"
#include "server.h"
#include "sys.h"
#include "../Gbx/Jade/Memory.h"


typedef struct
{
	cl_entity_t* pEnt;
	float distance;
} transObjRef;

int numTransObjs[MAX_LOCAL_CLIENTS];
int maxTransObjs[MAX_LOCAL_CLIENTS];
transObjRef* transObjects[MAX_LOCAL_CLIENTS];

extern cvar_t r_traceglow;


/*
=================
R_AllocObjects
=================
*/
void R_AllocObjects( int nMax, int localClient )
{
	if (transObjects[localClient])
		Con_Printf("Transparent objects reallocate\n");

	transObjects[localClient] = (transObjRef*)malloc(sizeof(transObjRef) * nMax);
	memset(transObjects[localClient], 0, sizeof(transObjRef) * nMax);

	maxTransObjs[localClient] = nMax;
}

/*
=================
R_DestroyObjects

Release all transparent objects
=================
*/
void R_DestroyObjects( int localClient )
{
	if (transObjects[localClient])
	{
		free(transObjects[localClient]);
		transObjects[localClient] = NULL;
	}

	maxTransObjs[localClient] = 0;
}

/*
=================
R_TraceWorldNode
=================
*/
int R_TraceWorldNode( mnode_t* node, float* start, float* end )
{
	mplane_t* plane;
	float	front, back, frac;
	vec3_t	mid;
	int		side, contents;

	if (node->contents < 0)
		return node->contents;

	plane = node->plane;
	if (!plane)
		return CONTENTS_SOLID;

	front = DotProduct(start, plane->normal) - plane->dist;
	back = DotProduct(end, plane->normal) - plane->dist;

	if (front >= -0.1f && back >= -0.1f)
	{
		if (!node->children[0])
			return node->contents;
		return R_TraceWorldNode(node->children[0], start, end);
	}

	if (front < 0.1f && back < 0.1f)
	{
		if (!node->children[1])
			return node->contents;
		return R_TraceWorldNode(node->children[1], start, end);
	}

	// calculate mid point
	side = front < 0;
	frac = front / (front - back);
	mid[0] = start[0] + (end[0] - start[0]) * frac;
	mid[1] = start[1] + (end[1] - start[1]) * frac;
	mid[2] = start[2] + (end[2] - start[2]) * frac;

	// go down front side
	contents = R_TraceWorldNode(node->children[side], start, mid);
	if (contents != CONTENTS_EMPTY)
		return contents;

	// go down back side
	return R_TraceWorldNode(node->children[!side], mid, end);
}

/*
=================
R_TraceWorld
=================
*/
int R_TraceWorld( float* start, float* end )
{
	return R_TraceWorldNode(sv.worldmodel->nodes, start, end);
}

/*
=================
GlowBlend
=================
*/
float GlowBlend( cl_entity_t* pEntity )
{
	vec3_t tmp;
	float dist, brightness;
	pmtrace_t trace;

	VectorSubtract(r_entorigin, r_origin, tmp);
	dist = Length(tmp);

	pmove[0].usehull = 2;

	if (R_TraceWorld(r_origin, r_entorigin) == CONTENTS_SOLID)
		return 0.0f;

	if (r_traceglow.value)
		trace = PM_PlayerMove(r_origin, r_entorigin, PM_GLASS_IGNORE, 0);
	else
		trace = PM_PlayerMove(r_origin, r_entorigin, PM_GLASS_IGNORE | PM_STUDIO_IGNORE, 0);

	if ((1.0f - trace.fraction) * dist > 8.0f)
		return 0.0f;

	if (pEntity->renderfx == kRenderFxNoDissipation || pEntity->renderfx == 21 ||
		pEntity->renderfx == 22)
	{
		return pEntity->renderamt * (1.0f / 255.0f);
	}

	// UNDONE: Tweak these magic numbers (19000 - falloff & 200 - sprite size)
	brightness = 19000.0f / (dist * dist);
	if (brightness < 0.05f)
		brightness = 0.05f;
	if (brightness > 1.0f)
		brightness = 1.0f;

	pEntity->scale = dist * (1.0f / 200.0f);
	return brightness;
}

/*
=================
RotatedBBox

Calculate min/max coords of an oriented bounding box
=================
*/
void RotatedBBox( float* mins, float* maxs, float* angles, float* tmins, float* tmaxs )
{
	int     i;
	float   v, max;

	if (!angles[0] && !angles[1] && !angles[2])
	{
		VectorCopy(mins, tmins);
		VectorCopy(maxs, tmaxs);
	}
	else
	{
		max = 0.0f;
		for (i = 0; i < 3; i++)
		{
			v = fabsf(mins[i]);
			if (v > max)
				max = v;
			v = fabsf(maxs[i]);
			if (v > max)
				max = v;
		}
		tmaxs[0] = max;
		tmaxs[1] = tmaxs[0];
		tmaxs[2] = tmaxs[1];
		tmins[0] = -max;
		tmins[1] = tmins[0];
		tmins[2] = tmins[1];
	}
}

/*
=================
AddTEntity

Add a transparent entity to a list of transparent objects
=================
*/
void AddTEntity( cl_entity_t* pEnt, int localClient )
{
	int     i;
	float   dist;
	vec3_t  v;

	if (numTransObjs[localClient] >= maxTransObjs[localClient])
		Sys_Error("AddTentity: Too many objects");

	if (!pEnt->model || pEnt->model->type != mod_brush || pEnt->rendermode != kRenderTransAlpha)
	{
		VectorAdd(pEnt->model->maxs, pEnt->model->mins, v);
		VectorScale(v, 0.5f, v);
		VectorAdd(v, pEnt->origin, v);
		VectorSubtract(r_origin, v, v);

		dist = DotProduct(v, v);
	}
	else
	{
		// max distance
		dist = 1E9F;
	}

	i = numTransObjs[localClient];
	while (i > 0)
	{
		if (transObjects[localClient][i - 1].distance >= dist)
			break;

		transObjects[localClient][i].pEnt = transObjects[localClient][i - 1].pEnt;
		transObjects[localClient][i].distance = transObjects[localClient][i - 1].distance;
		i--;
	}

	transObjects[localClient][i].pEnt = pEnt;
	transObjects[localClient][i].distance = dist;
	numTransObjs[localClient]++;
}

/*
=================
AppendTEntity

Append a transparent entity to a list of transparent objects
=================
*/
void AppendTEntity( cl_entity_t* pEnt, int localClient )
{
	float   dist;
	vec3_t  v;

	if (numTransObjs[localClient] >= maxTransObjs[localClient])
		Sys_Error("AddTentity: Too many objects");

	VectorAdd(pEnt->model->mins, pEnt->model->maxs, v);
	VectorScale(v, 0.5f, v);
	VectorAdd(v, pEnt->origin, v);
	VectorSubtract(r_origin, v, v);

	dist = DotProduct(v, v);

	transObjects[localClient][numTransObjs[localClient]].pEnt = pEnt;
	transObjects[localClient][numTransObjs[localClient]].distance = dist;
	numTransObjs[localClient]++;
}

/*
=============
R_DrawTEntitiesOnList
=============
*/
void R_DrawTEntitiesOnList( int localClient )
{
	int     i;

	if (!r_drawentities.value)
		return;

#if !HLGBX_PS2GL
	if (cl[localClient].waterlevel < 3)
		GL_SetProgram(VU1_DRAWWORLD);
#endif

	// Handle all trans objects in the list
	for (i = 0; i < numTransObjs[localClient]; i++)
	{
		currententity = transObjects[localClient][i].pEnt;

		r_blend = CL_FxBlend(currententity);
		if (r_blend <= 0.0f)
			continue;

		r_blend /= 255.0f;

		// Glow is only for sprite models
		if (currententity->rendermode == kRenderGlow && currententity->model->type != mod_sprite)
			Con_Printf("Non-sprite set to glow!\n");

		if (currententity->model->type == mod_brush)
			R_DrawBrushModel(currententity, localClient);
	}

	r_blend = 1.0f;
}

/*
=============
R_DrawTSpritesOnList
=============
*/
void R_DrawTSpritesOnList( int localClient )
{
	int     i;

	for (i = 0; i < numTransObjs[localClient]; i++)
	{
		currententity = transObjects[localClient][i].pEnt;

		if (currententity->model->type != mod_sprite)
			continue;

		r_blend = CL_FxBlend(currententity);
		if (r_blend <= 0.0f)
			continue;

		r_blend /= 255.0f;

		if (currententity->body)
		{
			float* pAttachment;

			pAttachment = R_GetAttachmentPoint(currententity->skin, currententity->body, localClient);
			VectorCopy(pAttachment, r_entorigin);
		}
		else
		{
			VectorCopy(currententity->origin, r_entorigin);
		}

		// Glow sprite
		if (currententity->rendermode == kRenderGlow)
		{
			r_blend *= GlowBlend(currententity);
		}

		if (r_blend != 0.0f)
		{
			R_DrawSpriteModel(currententity, localClient);
		}
	}

	r_blend = 1.0f;
}

/*
=============
R_DrawTStudioOnList
=============
*/
void R_DrawTStudioOnList( int localClient )
{
	int     i, j;

	if (!r_drawentities.value)
		return;

#if !HLGBX_PS2GL
	GL_SetProgram(VU1_DRAWBATCH);
#endif

	R_DrawTSpritesOnList(localClient);

	for (i = 0; i < numTransObjs[localClient]; i++)
	{
		currententity = transObjects[localClient][i].pEnt;

		r_blend = CL_FxBlend(currententity);
		if (r_blend <= 0.0f)
			continue;

		r_blend /= 255.0f;

		// Glow is only for sprite models
		if (currententity->rendermode == kRenderGlow && currententity->model->type != mod_sprite)
			Con_Printf("Non-sprite set to glow!\n");

		if (currententity->model->type != mod_studio)
			continue;

		if (currententity->renderfx == kRenderFxHologram || currententity->renderfx == 23)
		{
			glEnable(GL_CULL_FACE);
#if !HLGBX_PS2GL
			GL_SetProgram(VU1_DRAWCULLED);
#endif
		}

		if (currententity->index > 0 && currententity->index <= cl[localClient].maxclients)
		{
			R_StudioDrawPlayer(STUDIO_RENDER | STUDIO_EVENTS,
				&cl[localClient].frames[cl[localClient].parsecount & cl_update_mask[localClient]].playerstate[currententity->index - 1], localClient);
		}
		else if (currententity->movetype == MOVETYPE_FOLLOW)
		{
			for (j = 0; j < numTransObjs[localClient]; j++)
			{
				if (transObjects[localClient][j].pEnt->index == currententity->aiment)
				{
					currententity = transObjects[localClient][j].pEnt;

					if (currententity->index > 0 && currententity->index <= cl[localClient].maxclients)
					{
						R_StudioDrawPlayer(0,
							&cl[localClient].frames[cl[localClient].parsecount & cl_update_mask[localClient]].playerstate[currententity->index - 1], localClient);
					}
					else
					{
						R_StudioDrawModel(0, localClient, TRUE);
					}

					currententity = transObjects[localClient][i].pEnt;
					R_StudioDrawModel(STUDIO_RENDER | STUDIO_EVENTS, localClient, TRUE);
					break;
				}
			}
		}
		else
		{
			R_StudioDrawModel(STUDIO_RENDER | STUDIO_EVENTS, localClient, TRUE);
		}

		if (currententity->renderfx == kRenderFxHologram || currententity->renderfx == 23)
		{
			glDisable(GL_CULL_FACE);
#if !HLGBX_PS2GL
			GL_SetProgram(VU1_DRAWBATCH);
#endif
		}
	}

	numTransObjs[localClient] = 0;
	r_blend = 1.0f;
}
