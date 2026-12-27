// gl_refrag.c

#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "client.h"
#include "console.h"
#include "mathlib.h"
#include "render.h"
#include "sys.h"

#define MAX_EFRAGS		640

mnode_t* r_pefragtopnode[MAX_LOCAL_CLIENTS];

efrag_t		cl_efrags[MAX_LOCAL_CLIENTS][MAX_EFRAGS];
efrag_t* r_free_efrags[MAX_LOCAL_CLIENTS];

//===========================================================================

/*
===============================================================================

					ENTITY FRAGMENT FUNCTIONS

===============================================================================
*/

efrag_t** lastlink;

vec3_t		r_emins, r_emaxs;

cl_entity_t* r_addent;

/*
================
R_ClearEfrags

Allocate the efrags and chain together into a free list
================
*/
void R_ClearEfrags( int localClient )
{
	int		i;

	memset(cl_efrags[localClient], 0, sizeof(cl_efrags[localClient]));

	r_free_efrags[localClient] = cl_efrags[localClient];
	for (i = 0; i < MAX_EFRAGS - 1; i++)
		r_free_efrags[localClient][i].entnext = &r_free_efrags[localClient][i + 1];
	r_free_efrags[localClient][i].entnext = NULL;
}

/*
================
R_RemoveEfrags

Call when removing an object from the world or moving it to another position
================
*/
void R_RemoveEfrags( cl_entity_t* ent )
{
	efrag_t* ef, * old, * walk, ** prev;

	ef = ent->efrag;

	while (ef)
	{
		prev = &ef->leaf->efrags;
		while (1)
		{
			walk = *prev;
			if (!walk)
				break;
			if (walk == ef)
			{	// remove this fragment
				*prev = ef->leafnext;
				break;
			}
			else
				prev = &walk->leafnext;
		}

		old = ef;
		ef = ef->entnext;

	// put it on the free list
		old->entnext = r_free_efrags[0];
		r_free_efrags[0] = old;
	}

	ent->efrag = NULL;
}

/*
===================
R_SplitEntityOnNode
===================
*/
void R_SplitEntityOnNode( mnode_t* node, int localClient )
{
	efrag_t* ef;
	mplane_t* splitplane;
	mleaf_t* leaf;
	int			sides;

	if (node->contents == CONTENTS_SOLID)
	{
		return;
	}

// add an efrag if the node is a leaf

	if (node->contents < 0)
	{
		if (!r_pefragtopnode[localClient])
			r_pefragtopnode[localClient] = node;

		leaf = (mleaf_t*)node;

// grab an efrag off the free list
		ef = r_free_efrags[localClient];
		if (!ef)
		{
			Con_Printf("Too many efrags!\n");
			return;		// no free fragments...
		}
		r_free_efrags[localClient] = ef->entnext;

		ef->entity = r_addent;

// add the entity link
		*lastlink = ef;
		lastlink = &ef->entnext;
		ef->entnext = NULL;

// set the leaf links
		ef->leaf = leaf;
		ef->leafnext = leaf->efrags;
		leaf->efrags = ef;

		return;
	}

// NODE_MIXED

	splitplane = node->plane;
	sides = BOX_ON_PLANE_SIDE(r_emins, r_emaxs, splitplane);

	if (sides == 3)
	{
	// split on this plane
	// if this is the first splitter of this bmodel, remember it
		if (!r_pefragtopnode[localClient])
			r_pefragtopnode[localClient] = node;
	}

// recurse down the contacted sides
	if (sides & 1)
		R_SplitEntityOnNode(node->children[0], localClient);

	if (sides & 2)
		R_SplitEntityOnNode(node->children[1], localClient);
}

/*
===========
R_AddEfrags
===========
*/
void R_AddEfrags( cl_entity_t* ent, int localClient )
{
	model_t* entmodel;
	int			i;

	if (!ent->model)
		return;

	r_addent = ent;

	lastlink = &ent->efrag;
	r_pefragtopnode[localClient] = NULL;

	entmodel = ent->model;

	for (i = 0; i < 3; i++)
	{
		r_emins[i] = ent->origin[i] + entmodel->mins[i];
		r_emaxs[i] = ent->origin[i] + entmodel->maxs[i];
	}

	R_SplitEntityOnNode(cl[localClient].worldmodel->nodes, localClient);

	ent->topnode = r_pefragtopnode[localClient];
}

/*
================
R_StoreEfrags
================
*/
void R_StoreEfrags( efrag_t** ppefrag, int localClient )
{
	cl_entity_t*	pent;
	efrag_t*		pefrag;

	while ((pefrag = *ppefrag) != NULL)
	{
		pent = pefrag->entity;

		switch (pent->model->type)
		{
		case mod_brush:
		case mod_sprite:
		case mod_alias:
			if (pent->visframe != r_framecount && cl_numvisedicts[localClient] < MAX_VISEDICTS)
			{
				cl_visedicts[localClient][cl_numvisedicts[localClient]++] = *pent;

				// mark that we've recorded this entity for this frame
				pent->visframe = r_framecount;
			}

			ppefrag = &pefrag->leafnext;
			break;

		default:
			Sys_Error("R_StoreEfrags: Bad entity type %d\n", pent->model->type);
			return;
		}
	}
}
