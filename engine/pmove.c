// pmove.c

#include <math.h>
#include <stdio.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "eiface.h"
#include "client.h"
#include "cl_input.h"
#include "console.h"
#include "cvar.h"
#include "mathlib.h"
#include "model.h"
#include "pmove.h"
#include "pr_cmds.h"
#include "pr_edict.h"
#include "server.h"
#include "sv_phys.h"
#include "sys.h"
#include "world.h"
#include "../Gbx/Pad.h"

#define CONTENTS_ORIGIN		-7
#define CONTENTS_CLIP		-8

movevars_t		movevars;

playermove_t	pmove[MAX_LOCAL_CLIENTS];

int			onground[MAX_LOCAL_CLIENTS];
int			waterlevel[MAX_LOCAL_CLIENTS];
int			watertype[MAX_LOCAL_CLIENTS];

float		frametime;

vec3_t		forward, right, up;

cvar_t	cl_showclip = { "cl_showclip", "0" };
cvar_t	cl_printclip = { "cl_printclip", "0" };

cvar_t	pm_nostudio = { "pm_nostudio", "0" };
cvar_t	pm_nocomplex = { "pm_nocomplex", "0" };
cvar_t	pm_worldonly = { "pm_worldonly", "0" };
cvar_t	pm_pushfix = { "pm_pushfix", "0" };
cvar_t	pm_nostucktouch = { "pm_nostucktouch", "0" };

vec3_t	player_mins[3] = {{-16, -16, -36}, {-16, -16, -18}, {0, 0, 0}};
vec3_t	player_maxs[3] = {{16, 16, 36}, {16, 16, 18}, {0, 0, 0}};

// Expand debugging BBOX particle hulls by this many units.
#define BOX_GAP 0.0f

static int PM_boxpnt[6][4] =
{
	{ 0, 4, 6, 2 }, // +X
	{ 0, 1, 5, 4 }, // +Y
	{ 0, 2, 3, 1 }, // +Z
	{ 7, 5, 1, 3 }, // -X
	{ 7, 3, 2, 6 }, // -Y
	{ 7, 6, 4, 5 }, // -Z
};

void PM_InitBoxHull( void );

void CreateStuckTable( void );

/*
============
Pmove_Init
============
*/
void Pmove_Init( void )
{
	PM_InitBoxHull();

	CreateStuckTable();
}

/*
==================
PM_SplineFraction

Use for ease-in, ease-out style interpolation (accel/decel)
Used by ducking code.
==================
*/
float PM_SplineFraction( float value, float scale )
{
	float valueSquared;

	value = scale * value;
	valueSquared = value * value;

	// Nice little ease-in, ease-out spline-like curve
	return 3 * valueSquared - 2 * valueSquared * value;
}

/*
===============
PM_NameForContents

================
*/
char* PM_NameForContents( int contents )
{
	char* name;

	switch (contents)
	{
	case CONTENTS_EMPTY:
		name = "EMPTY";
		break;
	case CONTENTS_SOLID:
		name = "SOLID";
		break;
	case CONTENTS_WATER:
		name = "WATER";
		break;
	case CONTENTS_SLIME:
		name = "SLIME";
		break;
	case CONTENTS_LAVA:
		name = "LAVA";
		break;
	case CONTENTS_SKY:
		name = "SKY";
		break;
	case CONTENTS_ORIGIN:
		name = "ORIGIN";
		break;
	case CONTENTS_CLIP:
		name = "CLIP";
		break;
	case CONTENTS_CURRENT_0:
		name = "C0";
		break;
	case CONTENTS_CURRENT_90:
		name = "C90";
		break;
	case CONTENTS_CURRENT_180:
		name = "C180";
		break;
	case CONTENTS_CURRENT_270:
		name = "C270";
		break;
	case CONTENTS_CURRENT_UP:
		name = "CUP";
		break;
	case CONTENTS_CURRENT_DOWN:
		name = "CDOWN";
		break;
	case CONTENTS_TRANSLUCENT:
		name = "TRANSLUCENT";
		break;
	default:
		name = "UNKNOWN";
		break;
	}

	return name;
}

/*
===============
PM_PrintPhysEnts

================
*/
void PM_PrintPhysEnts( void )
{
	int i;
	physent_t* pe;

	Con_Printf("===== PMOVE ======\n");
	Con_Printf("Origin: %4.2f %4.2f %4.2f\n", pmove[0].origin[0], pmove[0].origin[1], pmove[0].origin[2]);
	Con_Printf("------------------\n");

	for (i = 0, pe = pmove[0].physents; i < pmove[0].numphysent; i++, pe++)
	{
		Con_Printf("Ent:  %i\n", i);
		Con_Printf("Org:  %4.2f %4.2f %4.2f\n", pe->origin[0], pe->origin[1], pe->origin[2]);
		Con_Printf("Ang:  %4.2f %4.2f %4.2f\n", pe->angles[0], pe->angles[1], pe->angles[2]);
	}

	Con_Printf("\n");
}

/*
===============
PM_ParticleLine( vec_t* start, vec_t* end, int pcolor, float life, float vert )

================
*/
void PM_ParticleLine( vec_t* start, vec_t* end, int pcolor, float life, float vert )
{
	float linestep = 2.0f;
	float curdist;
	float len;
	vec3_t curpos;
	vec3_t diff;
	int i;
	// Determine distance;

	VectorSubtract(end, start, diff);

	len = VectorNormalize(diff);

	curdist = 0;
	while (curdist <= len)
	{
		for (i = 0; i < 3; i++)
			curpos[i] = start[i] + curdist * diff[i];

		CL_Particle(curpos, pcolor, life, 0, vert);
		curdist += linestep;
	}
}

/*
================
PM_DrawRectangle( vec_t* tl, vec_t* br )

================
*/
void PM_DrawRectangle( vec_t* tl, vec_t* bl, vec_t* tr, vec_t* br, int pcolor, float life )
{
	PM_ParticleLine(tl, bl, pcolor, life, 0);
	PM_ParticleLine(bl, br, pcolor, life, 0);
	PM_ParticleLine(br, tr, pcolor, life, 0);
	PM_ParticleLine(tr, tl, pcolor, life, 0);
}

/*
================
PM_DrawPhysEntBBox( int num )

================
*/
void PM_DrawPhysEntBBox( int num, int pcolor, float life )
{
	physent_t* pe;
	vec3_t org;
	int j;
	vec3_t tmp;
	vec3_t		p[8];
	float gap = BOX_GAP;

	if (num >= pmove[0].numphysent || num <= 0)
		return;

	pe = &pmove[0].physents[num];

	if (pe->model)
	{
		VectorCopy(pe->origin, org);

		for (j = 0; j < 8; j++)
		{
			tmp[0] = (j & 1) ? pe->model->mins[0] - gap : pe->model->maxs[0] + gap;
			tmp[1] = (j & 2) ? pe->model->mins[1] - gap : pe->model->maxs[1] + gap;
			tmp[2] = (j & 4) ? pe->model->mins[2] - gap : pe->model->maxs[2] + gap;

			VectorCopy(tmp, p[j]);
		}

		// If the bbox should be rotated, do that
		if (pe->angles[0] || pe->angles[1] || pe->angles[2])
		{
			vec3_t	forward, right, up;

			AngleVectorsTranspose(pe->angles, forward, right, up);
			for (j = 0; j < 8; j++)
			{
				VectorCopy(p[j], tmp);
				p[j][0] = DotProduct(tmp, forward);
				p[j][1] = DotProduct(tmp, right);
				p[j][2] = DotProduct(tmp, up);
			}
		}

		// Offset by entity origin, if any.
		for (j = 0; j < 8; j++)
			VectorAdd(p[j], org, p[j]);

		for (j = 0; j < 6; j++)
		{
			PM_DrawRectangle(
				p[PM_boxpnt[j][1]],
				p[PM_boxpnt[j][0]],
				p[PM_boxpnt[j][2]],
				p[PM_boxpnt[j][3]],
				pcolor, life);
		}
	}
	else
	{
		for (j = 0; j < 8; j++)
		{
			tmp[0] = (j & 1) ? pe->mins[0] : pe->maxs[0];
			tmp[1] = (j & 2) ? pe->mins[1] : pe->maxs[1];
			tmp[2] = (j & 4) ? pe->mins[2] : pe->maxs[2];

			VectorAdd(tmp, pe->origin, tmp);
			VectorCopy(tmp, p[j]);
		}

		for (j = 0; j < 6; j++)
		{
			PM_DrawRectangle(
				p[PM_boxpnt[j][1]],
				p[PM_boxpnt[j][0]],
				p[PM_boxpnt[j][2]],
				p[PM_boxpnt[j][3]],
				pcolor, life);
		}
	}
}

/*
================
PM_DrawBBox( vec_t* mins, vec_t* maxs, vec_t* origin, int pcolor, float life )

================
*/
void PM_DrawBBox( vec_t* mins, vec_t* maxs, vec_t* origin, int pcolor, float life )
{
	int j;

	vec3_t tmp;
	vec3_t		p[8];
	float gap = BOX_GAP;

	for (j = 0; j < 8; j++)
	{
		tmp[0] = (j & 1) ? mins[0] - gap : maxs[0] + gap;
		tmp[1] = (j & 2) ? mins[1] - gap : maxs[1] + gap;
		tmp[2] = (j & 4) ? mins[2] - gap : maxs[2] + gap;

		VectorAdd(tmp, origin, tmp);
		VectorCopy(tmp, p[j]);
	}

	for (j = 0; j < 6; j++)
	{
		PM_DrawRectangle(
			p[PM_boxpnt[j][1]],
			p[PM_boxpnt[j][0]],
			p[PM_boxpnt[j][2]],
			p[PM_boxpnt[j][3]],
			pcolor, life);
	}
}

/*
================
PM_ViewEntity

Shows a particle trail from player to entity in crosshair.
Shows particles at that entities bbox

Tries to shoot a ray out by about 128 units.
================
*/
void PM_ViewEntity( void )
{
	vec3_t forward, right, up;
	float raydist = 256.0f;
	vec3_t origin;
	vec3_t end;
	int i;
	pmtrace_t trace;
	int pcolor = 77;
	float fup;

	if (!cl_showclip.value)
		return;

	AngleVectors(pmove[0].angles, forward, right, up);  // Determine movement angles

	VectorCopy(pmove[0].origin, origin);

	fup = 0.5f * (player_mins[pmove[0].usehull][2] + player_maxs[pmove[0].usehull][2]);
	fup += pmove[0].view_ofs[2];
	fup -= 4;

	for (i = 0; i < 3; i++)
	{
		end[i] = origin[i] + raydist * forward[i];
	}

	trace = PM_PlayerMove(origin, end, PM_STUDIO_BOX, 0);

	if (trace.ent > 0)  // Not the world
		pcolor = 111;

	// Draw the hull or bbox.
	if (trace.ent > 0)
	{
		PM_DrawPhysEntBBox(trace.ent, pcolor, 0.3f);
		if (cl_printclip.value)
			CL_PrintEntity((cl_entity_t*)cl_entities[0] + pmove[0].physents[trace.ent].info);
	}
}

/*
================
PM_CheckVelocity

See if the player has a bogus velocity value.
================
*/
void PM_CheckVelocity( int localClient )
{
	int		i;

//
// bound velocity
//
	for (i = 0; i < 3; i++)
	{
		// See if it's bogus.
		if (IS_NAN(pmove[localClient].velocity[i]))
		{
			Con_Printf("PM  Got a NaN velocity %i\n", i);
			pmove[localClient].velocity[i] = 0;
		}
		if (IS_NAN(pmove[localClient].origin[i]))
		{
			Con_Printf("PM  Got a NaN origin on %i\n", i);
			pmove[localClient].origin[i] = 0;
		}

		// Bound it.
		if (pmove[localClient].velocity[i] > movevars.maxvelocity)
		{
			Con_DPrintf("PM  Got a velocity too high on %i\n", i);
			pmove[localClient].velocity[i] = movevars.maxvelocity;
		}
		else if (pmove[localClient].velocity[i] < -movevars.maxvelocity)
		{
			Con_DPrintf("PM  Got a velocity too low on %i\n", i);
			pmove[localClient].velocity[i] = -movevars.maxvelocity;
		}
	}
}

#define	STOP_EPSILON	0.1f

/*
==================
PM_ClipVelocity

Slide off of the impacting object
returns the blocked flags:
0x01 == floor
0x02 == step / wall
==================
*/
int PM_ClipVelocity( const vec_t* in, const vec_t* normal, vec_t* out, float overbounce )
{
	float	backoff;
	float	change;
	float angle;
	int		i, blocked;

	angle = normal[2];

	blocked = 0;
	if (angle > 0)
		blocked |= 1;		// floor
	if (!angle)
		blocked |= 2;		// step

	backoff = DotProduct(in, normal) * overbounce;

	for (i = 0; i < 3; i++)
	{
		change = normal[i] * backoff;
		out[i] = in[i] - change;
		if (out[i] > -STOP_EPSILON && out[i] < STOP_EPSILON)
			out[i] = 0;
	}

	return blocked;
}

/*
====================
PM_AddCorrectGravity
====================
*/
void PM_AddCorrectGravity( int localClient )
{
	float	ent_gravity;

	if (pmove[localClient].gravity)
		ent_gravity = pmove[localClient].gravity;
	else
		ent_gravity = 1.0f;

	pmove[localClient].velocity[2] -= (ent_gravity * movevars.gravity * 0.5f * frametime);
	pmove[localClient].velocity[2] += pmove[localClient].basevelocity[2] * frametime;
	pmove[localClient].basevelocity[2] = 0;

	PM_CheckVelocity(localClient);
}

/*
=======================
PM_FixupGravityVelocity
=======================
*/
void PM_FixupGravityVelocity( int localClient )
{
	float	ent_gravity;

	if (pmove[localClient].gravity)
		ent_gravity = pmove[localClient].gravity;
	else
		ent_gravity = 1.0f;

	// Get the correct velocity for the end of the dt
	pmove[localClient].velocity[2] -= (ent_gravity * movevars.gravity * frametime * 0.5f);

	PM_CheckVelocity(localClient);
}

#define	MAX_CLIP_PLANES	5

/*
============
PM_FlyMove

The basic solid body movement clip that slides along multiple planes
============
*/
int PM_FlyMove( int localClient )
{
	int			bumpcount, numbumps;
	vec3_t		dir;
	float		d;
	int			numplanes;
	vec3_t		planes[MAX_CLIP_PLANES];
	vec3_t		primal_velocity, original_velocity;
	vec3_t      new_velocity;
	int			i, j;
	pmtrace_t	trace;
	vec3_t		end;
	float		time_left, allFraction;
	int			blocked;

	numbumps = 4;

	blocked = 0;
	numplanes = 0;
	VectorCopy(pmove[localClient].velocity, original_velocity);
	VectorCopy(pmove[localClient].velocity, primal_velocity);

	allFraction = 0;
	time_left = frametime;

	for (bumpcount = 0; bumpcount < numbumps; bumpcount++)
	{
		if (!pmove[localClient].velocity[0] && !pmove[localClient].velocity[1] && !pmove[localClient].velocity[2])
			break;

		for (i = 0; i < 3; i++)
			end[i] = pmove[localClient].origin[i] + time_left * pmove[localClient].velocity[i];

		trace = PM_PlayerMove(pmove[localClient].origin, end, PM_NORMAL, localClient);

		allFraction += trace.fraction;
		if (trace.allsolid)
		{	// entity is trapped in another solid
			VectorCopy(vec3_origin, pmove[localClient].velocity);
			//Con_DPrintf("Trapped 4\n");
			return 4;
		}

		if (trace.fraction > 0)
		{	// actually covered some distance
			VectorCopy(trace.endpos, pmove[localClient].origin);
			VectorCopy(pmove[localClient].velocity, original_velocity);
			numplanes = 0;
		}

		if (trace.fraction == 1)
			break;		// moved the entire distance

		//if (!trace.ent)
		//	Sys_Error ("PM_PlayerTrace: !trace.ent");

		// save entity for contact
		PM_AddToTouched(trace, pmove[localClient].velocity, localClient);

		if (trace.plane.normal[2] > 0.7f)
		{
			blocked |= 1;		// floor
		}
		if (!trace.plane.normal[2])
		{
			blocked |= 2;		// step
			//Con_DPrintf("Blocked by %i\n", trace.ent);
		}

		time_left -= time_left * trace.fraction;

	// cliped to another plane
		if (numplanes >= MAX_CLIP_PLANES)
		{	// this shouldn't really happen
			VectorCopy(vec3_origin, pmove[localClient].velocity);
			//Con_DPrintf("Too many planes 4\n");

			break;
		}

		VectorCopy(trace.plane.normal, planes[numplanes]);
		numplanes++;

//
// modify original_velocity so it parallels all of the clip planes
//
		if (pmove[localClient].movetype == MOVETYPE_WALK &&
			((onground[localClient] == -1) || (pmove[localClient].friction != 1)))	// relfect player velocity
		{
			for (i = 0; i < numplanes; i++)
			{
				if (planes[i][2] > 0.7f)
				{// floor or slope
					PM_ClipVelocity(original_velocity, planes[i], new_velocity, 1);
					VectorCopy(new_velocity, original_velocity);
				}
				else
					PM_ClipVelocity(original_velocity, planes[i], new_velocity, 1.0f + movevars.bounce * (1 - pmove[localClient].friction));
			}

			VectorCopy(new_velocity, pmove[localClient].velocity);
			VectorCopy(new_velocity, original_velocity);
		}
		else
		{
			for (i = 0; i < numplanes; i++)
			{
				PM_ClipVelocity(
					original_velocity,
					planes[i],
					pmove[localClient].velocity,
					1);
				for (j = 0; j < numplanes; j++)
					if (j != i)
					{
						if (DotProduct(pmove[localClient].velocity, planes[j]) < 0)
							break;	// not ok
					}
				if (j == numplanes)
					break;
			}

			// Did we go all the way through plane set
			if (i != numplanes)
			{	// go along this plane
			}
			else
			{	// go along the crease
				if (numplanes != 2)
				{
					//Con_Printf ("clip velocity, numplanes == %i\n",numplanes);
					VectorCopy(vec3_origin, pmove[localClient].velocity);
					//Con_DPrintf("Trapped 4\n");

					break;
				}
				CrossProduct(planes[0], planes[1], dir);
				d = DotProduct(dir, pmove[localClient].velocity);
				VectorScale(dir, d, pmove[localClient].velocity);
			}

//
// if original velocity is against the original velocity, stop dead
// to avoid tiny occilations in sloping corners
//
			if (DotProduct(pmove[localClient].velocity, primal_velocity) <= 0)
			{
				//Con_DPrintf("Back\n");
				VectorCopy(vec3_origin, pmove[localClient].velocity);
				break;
			}
		}
	}

	if (allFraction == 0)
	{
		VectorCopy(vec3_origin, pmove[localClient].velocity);
		//Con_DPrintf("Don't stick\n");
	}

	return blocked;
}

/*
=====================
PM_WalkMove

Only used by players.  Moves along the ground when player is a MOVETYPE_WALK.
======================
*/
void PM_WalkMove( int localClient )
{
	int			clip;
	int			oldonground;
	int i;

	vec3_t		wishvel;
	float       spd;
	float		fmove, smove;
	vec3_t		wishdir;
	float		wishspeed;

	vec3_t dest, start;
	vec3_t original, originalvel;
	vec3_t down, downvel;
	float downdist, updist;

	pmtrace_t trace;

	fmove = pmove[localClient].cmd.forwardmove;
	smove = pmove[localClient].cmd.sidemove;

	forward[2] = 0;
	right[2] = 0;

	VectorNormalize(forward);
	VectorNormalize(right);

	for (i = 0; i < 2; i++)
		wishvel[i] = forward[i] * fmove + right[i] * smove;
	wishvel[2] = 0;

	VectorCopy(wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);

//
// clamp to server defined max speed
//
	if (wishspeed > pmove[localClient].maxspeed)
	{
		VectorScale(wishvel, pmove[localClient].maxspeed / wishspeed, wishvel);
		wishspeed = pmove[localClient].maxspeed;
	}

	pmove[localClient].velocity[2] = 0;
	PM_Accelerate(wishdir, wishspeed, movevars.accelerate, localClient);
	pmove[localClient].velocity[2] = 0;

	VectorAdd(pmove[localClient].velocity, pmove[localClient].basevelocity, pmove[localClient].velocity);

	spd = Length(pmove[localClient].velocity);

	if (spd < 1.0f)
	{
		VectorCopy(vec3_origin, pmove[localClient].velocity);
		return;
	}

	//if (!pmove.velocity[0] && !pmove.velocity[1] && !pmove.velocity[2])
	//	return;

	oldonground = onground[localClient];

// first try just moving to the destination
	dest[0] = pmove[localClient].origin[0] + pmove[localClient].velocity[0] * frametime;
	dest[1] = pmove[localClient].origin[1] + pmove[localClient].velocity[1] * frametime;
	dest[2] = pmove[localClient].origin[2];

// first try moving directly to the next spot
	VectorCopy(dest, start);
	trace = PM_PlayerMove(pmove[localClient].origin, dest, PM_NORMAL, localClient);
	if (trace.fraction == 1.0f)
	{
		VectorCopy(trace.endpos, pmove[localClient].origin);
		return;
	}

	if (oldonground == -1 &&
		waterlevel[localClient] == 0)
		return;

	if (pmove[localClient].waterjumptime)
		return;

// try sliding forward both on ground and up 16 pixels
//  take the move that goes farthest
	VectorCopy(pmove[localClient].origin, original);
	VectorCopy(pmove[localClient].velocity, originalvel);

// slide move
	clip = PM_FlyMove(localClient);

	VectorCopy(pmove[localClient].origin, down);
	VectorCopy(pmove[localClient].velocity, downvel);

	VectorCopy(original, pmove[localClient].origin);

	VectorCopy(originalvel, pmove[localClient].velocity);

	VectorCopy(pmove[localClient].origin, dest);
	dest[2] += movevars.stepsize;

	trace = PM_PlayerMove(pmove[localClient].origin, dest, PM_NORMAL, localClient);
	if (!trace.startsolid && !trace.allsolid)
		VectorCopy(trace.endpos, pmove[localClient].origin);

// slide move the rest of the way.
	clip = PM_FlyMove(localClient);

// now try going back down from the end point
//  press down the stepheight
	VectorCopy(pmove[localClient].origin, dest);
	dest[2] -= movevars.stepsize;

	trace = PM_PlayerMove(pmove[localClient].origin, dest, PM_NORMAL, localClient);
	if (trace.plane.normal[2] < 0.7f)
		goto usedown;

	if (!trace.startsolid && !trace.allsolid)
		VectorCopy(trace.endpos, pmove[localClient].origin);

	VectorCopy(pmove[localClient].origin, up);

	// decide which one went farther
	downdist = (down[0] - original[0]) * (down[0] - original[0])
		+ (down[1] - original[1]) * (down[1] - original[1]);
	updist = (up[0] - original[0]) * (up[0] - original[0])
		+ (up[1] - original[1]) * (up[1] - original[1]);

	if (downdist > updist)
	{
usedown:
		VectorCopy(down, pmove[localClient].origin);
		VectorCopy(downvel, pmove[localClient].velocity);
	}
	else // copy z value from slide move
		pmove[localClient].velocity[2] = downvel[2];
}

/*
==================
PM_Friction

Handles both ground friction and water friction
==================
*/
void PM_Friction( int localClient )
{
	float* vel;
	float	speed, newspeed, control;
	float	friction;
	float	drop;
	vec3_t	newvel;

	if (pmove[localClient].waterjumptime)
		return;

	vel = pmove[localClient].velocity;

	speed = sqrtf(vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2]);
	if (speed < 0.1f)
		return;

	drop = 0;

// apply ground friction
	if (onground[localClient] != -1)
	{
		vec3_t start, stop;
		pmtrace_t trace;

		start[0] = stop[0] = pmove[localClient].origin[0] + vel[0] / speed * 16;
		start[1] = stop[1] = pmove[localClient].origin[1] + vel[1] / speed * 16;
		start[2] = pmove[localClient].origin[2] + player_mins[pmove[localClient].usehull][2];
		stop[2] = start[2] - 34;

		trace = PM_PlayerMove(start, stop, PM_NORMAL, localClient);

		if (trace.fraction == 1.0f)
			friction = movevars.friction * movevars.edgefriction;
		else
			friction = movevars.friction;

		friction *= pmove[localClient].friction;  // player friction?

		// Bleed off some speed, but if we have less than the bleed
		//  threshhold, bleed the theshold amount.
		control = (speed <= movevars.stopspeed) ?
			movevars.stopspeed : speed;
		drop += control * friction * frametime;
	}

// apply water friction
//	if (waterlevel)
//		drop += speed * movevars.waterfriction * waterlevel * frametime;

// scale the velocity
	newspeed = speed - drop;
	if (newspeed < 0)
		newspeed = 0;
	newspeed /= speed;

	newvel[0] = vel[0] * newspeed;
	newvel[1] = vel[1] * newspeed;
	newvel[2] = vel[2] * newspeed;

	VectorCopy(newvel, pmove[localClient].velocity);
}

/*
=============
PM_Accelerate
=============
*/
void PM_Accelerate( const vec_t* wishdir, float wishspeed, float accel, int localClient )
{
	int			i;
	float		addspeed, accelspeed, currentspeed;

	if (pmove[localClient].dead)
		return;
	if (pmove[localClient].waterjumptime)
		return;

	currentspeed = DotProduct(pmove[localClient].velocity, wishdir);
	addspeed = wishspeed - currentspeed;
	if (addspeed <= 0)
		return;
	accelspeed = accel * frametime * wishspeed * pmove[localClient].friction;
	if (accelspeed > addspeed)
		accelspeed = addspeed;

	for (i = 0; i < 3; i++)
		pmove[localClient].velocity[i] += accelspeed * wishdir[i];
}

/*
================
PM_AirAccelerate
================
*/
void PM_AirAccelerate( const vec_t* wishdir, float wishspeed, float accel, int localClient )
{
	int			i;
	float		addspeed, accelspeed, currentspeed, wishspd = wishspeed;

	if (pmove[localClient].dead)
		return;
	if (pmove[localClient].waterjumptime)
		return;

	if (wishspeed > 30)
		wishspd = 30;
	currentspeed = DotProduct(pmove[localClient].velocity, wishdir);
	addspeed = wishspd - currentspeed;
	if (addspeed <= 0)
		return;
	accelspeed = accel * wishspeed * frametime * pmove[localClient].friction;
	if (accelspeed > addspeed)
		accelspeed = addspeed;

	for (i = 0; i < 3; i++)
		pmove[localClient].velocity[i] += accelspeed * wishdir[i];
}

/*
===================
PM_WaterMove

===================
*/
void PM_WaterMove( int localClient )
{
	int		i;
	vec3_t	wishvel;
	float	wishspeed;
	vec3_t	wishdir;
	vec3_t	start, dest;
	vec3_t  temp;
	pmtrace_t	trace;

	float speed, newspeed, addspeed, accelspeed;

//
// user intentions
//
	for (i = 0; i < 3; i++)
		wishvel[i] = forward[i] * pmove[localClient].cmd.forwardmove + right[i] * pmove[localClient].cmd.sidemove;

	if (!pmove[localClient].cmd.forwardmove && !pmove[localClient].cmd.sidemove && !pmove[localClient].cmd.upmove)
		wishvel[2] -= 60;		// drift towards bottom
	else
		wishvel[2] += pmove[localClient].cmd.upmove;

	VectorCopy(wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);
	if (wishspeed > pmove[localClient].maxspeed)
	{
		VectorScale(wishvel, pmove[localClient].maxspeed / wishspeed, wishvel);
		wishspeed = pmove[localClient].maxspeed;
	}
	wishspeed *= 0.8f;

	VectorAdd(pmove[localClient].velocity, pmove[localClient].basevelocity, pmove[localClient].velocity);
// Water friction
	VectorCopy(pmove[localClient].velocity, temp);
	speed = VectorNormalize(temp);
	if (speed)
	{
		newspeed = (1.0f - frametime * movevars.friction * pmove[localClient].friction) * speed;

		if (newspeed < 0)
			newspeed = 0;
		VectorScale(pmove[localClient].velocity, newspeed / speed, pmove[localClient].velocity);
	}
	else
		newspeed = 0;

//
// water acceleration
//
//	if (pmove.waterjumptime)
//		Con_Printf("wm->%f, %f, %f\n", pmove.velocity[0], pmove.velocity[1], pmove.velocity[2]);

	if (wishspeed < 0.1f)
	{
		return;
	}

	addspeed = wishspeed - newspeed;
	if (addspeed > 0)
	{

		VectorNormalize(wishvel);
		accelspeed = movevars.accelerate * wishspeed * frametime * pmove[localClient].friction;
		if (accelspeed > addspeed)
			accelspeed = addspeed;

		for (i = 0; i < 3; i++)
			pmove[localClient].velocity[i] += accelspeed * wishvel[i];
	}

// assume it is a stair or a slope, so press down from stepheight above
	VectorMA(pmove[localClient].origin, frametime, pmove[localClient].velocity, dest);
	VectorCopy(dest, start);
	start[2] += movevars.stepsize + 1;
	trace = PM_PlayerMove(start, dest, PM_NORMAL, localClient);
	if (!trace.startsolid && !trace.allsolid)	// FIXME: check steep slope?
	{	// walked up the step, so just keep result and exit
		VectorCopy(trace.endpos, pmove[localClient].origin);
		return;
	}

	PM_FlyMove(localClient);
//	if (pmove.waterjumptime)
//		Con_Printf("<-wm%f, %f, %f\n", pmove.velocity[0], pmove.velocity[1], pmove.velocity[2]);
}

/*
===================
PM_AirMove

===================
*/
void PM_AirMove( int localClient )
{
	int			i;
	vec3_t		wishvel;
	float		fmove, smove;
	vec3_t		wishdir;
	float		wishspeed;

	fmove = pmove[localClient].cmd.forwardmove;
	smove = pmove[localClient].cmd.sidemove;

	forward[2] = 0;
	right[2] = 0;
	VectorNormalize(forward);
	VectorNormalize(right);

	for (i = 0; i < 2; i++)
		wishvel[i] = forward[i] * fmove + right[i] * smove;
	wishvel[2] = 0;

	VectorCopy(wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);

//
// clamp to server defined max speed
//
	if (wishspeed > pmove[localClient].maxspeed)
	{
		VectorScale(wishvel, pmove[localClient].maxspeed / wishspeed, wishvel);
		wishspeed = pmove[localClient].maxspeed;
	}

	PM_AirAccelerate(wishdir, wishspeed, movevars.airaccelerate, localClient);

	VectorAdd(pmove[localClient].velocity, pmove[localClient].basevelocity, pmove[localClient].velocity);

	PM_FlyMove(localClient);
}

/*
=============
PM_CatagorizePosition
=============
*/
void PM_CatagorizePosition( int localClient )
{
	vec3_t		point;
	pmtrace_t		tr;

	PM_CheckWater(localClient);

// if the player hull point one unit down is solid, the player
// is on ground

// see if standing on something solid
	point[0] = pmove[localClient].origin[0];
	point[1] = pmove[localClient].origin[1];
	point[2] = pmove[localClient].origin[2] - 2;
	if (pmove[localClient].velocity[2] > 180)
	{
		onground[localClient] = -1;
	}
	else
	{
		tr = PM_PlayerMove(pmove[localClient].origin, point, PM_NORMAL, localClient);
		if (tr.plane.normal[2] < 0.7f)
			onground[localClient] = -1;	// too steep
		else
			onground[localClient] = tr.ent;
		if (onground[localClient] != -1)
		{
			pmove[localClient].waterjumptime = 0;
			if (waterlevel[localClient] < 2 && !tr.startsolid && !tr.allsolid)
				VectorCopy(tr.endpos, pmove[localClient].origin);
		}

		// standing on an entity other than the world
		if (tr.ent > 0)
		{
			PM_AddToTouched(tr, pmove[localClient].velocity, localClient);
		}
	}
}

/*
=============
JumpButton
=============
*/
void JumpButton( int localClient )
{
	if (pmove[localClient].dead)
	{
		pmove[localClient].oldbuttons |= IN_JUMP;	// don't jump again until released
		return;
	}

	if (pmove[localClient].waterjumptime)
	{
		pmove[localClient].waterjumptime -= frametime;
		if (pmove[localClient].waterjumptime < 0)
			pmove[localClient].waterjumptime = 0;
		return;
	}

	if (waterlevel[localClient] >= 2)
	{	// swimming, not jumping
		onground[localClient] = -1;
		if (watertype[localClient] == CONTENTS_WATER)
			pmove[localClient].velocity[2] = 100;
		else if (watertype[localClient] == CONTENTS_SLIME)
			pmove[localClient].velocity[2] = 80;
		else
			pmove[localClient].velocity[2] = 50;
		return;
	}

	if (onground[localClient] == -1)
	{
		pmove[localClient].oldbuttons |= IN_JUMP;	// don't jump again until released
		return;		// in air, so no effect
	}

	if (pmove[localClient].oldbuttons & IN_JUMP)
		return;		// don't pogo stick

	onground[localClient] = -1;

	pmove[localClient].velocity[2] += sqrtf(2 * 800 * 45.0f);

	pmove[localClient].oldbuttons |= IN_JUMP;	// don't jump again until released
}

#define WJ_HEIGHT 8

/*
=============
CheckWaterJump
=============
*/
void CheckWaterJump( int localClient )
{
	vec3_t	spot;
	int		cont;
	vec3_t	flatforward;

	if (pmove[localClient].waterjumptime)
		return;

	// ZOID, don't hop out if we just jumped in
	if (pmove[localClient].velocity[2] < -180)
		return; // only hop out if we are moving up

	// see if near an edge
	flatforward[0] = forward[0];
	flatforward[1] = forward[1];
	flatforward[2] = 0.0f;
	VectorNormalize(flatforward);

	VectorMA(pmove[localClient].origin, 24, flatforward, spot);
	spot[2] += WJ_HEIGHT;
	cont = PM_PointContents(spot, localClient);
	if (cont != CONTENTS_SOLID)
		return;
	spot[2] += 24;
	cont = PM_PointContents(spot, localClient);
	if (cont != CONTENTS_EMPTY)
		return;
	// jump out of water
	VectorScale(forward, 200, pmove[localClient].velocity);
	pmove[localClient].velocity[2] = 225;
	pmove[localClient].waterjumptime = 2;	// safety net
	pmove[localClient].oldbuttons |= IN_JUMP;	// don't jump again until released
}

/*
=============
PM_CheckWater

=============
*/
int PM_CheckWater( int localClient )
{
	vec3_t	point;
	int		cont;
	int		truecont;
	float     height;
	float		heightover2;

	// Pick a spot just above the players feet.
	point[0] = pmove[localClient].origin[0] + (player_mins[pmove[localClient].usehull][0] + player_maxs[pmove[localClient].usehull][0]) * 0.5f;
	point[1] = pmove[localClient].origin[1] + (player_mins[pmove[localClient].usehull][1] + player_maxs[pmove[localClient].usehull][1]) * 0.5f;
	point[2] = pmove[localClient].origin[2] + player_mins[pmove[localClient].usehull][2] + 1;

//
// get waterlevel
//
	waterlevel[localClient] = 0;
	watertype[localClient] = CONTENTS_EMPTY;

	// Grab point contents.
	cont = PM_PointContents(point, localClient);
	// Are we under water? (not solid and not empty?)
	if (cont <= CONTENTS_WATER && cont > CONTENTS_TRANSLUCENT)
	{
		truecont = PM_TruePointContents(point, localClient);

		// Set water type
		watertype[localClient] = cont;

		// We are at least at level one
		waterlevel[localClient] = 1;

		height = (player_mins[pmove[localClient].usehull][2] + player_maxs[pmove[localClient].usehull][2]);
		heightover2 = height * 0.5f;

		// Now check a point that is at the player hull midpoint.
		point[2] = pmove[localClient].origin[2] + heightover2;
		cont = PM_PointContents(point, localClient);
		// If that point is also under water...
		if (cont <= CONTENTS_WATER && cont > CONTENTS_TRANSLUCENT)
		{
			// Set a higher water level.
			waterlevel[localClient] = 2;

			// Now check the eye position.  (view_ofs is relative to the origin)
			point[2] = pmove[localClient].origin[2] + pmove[localClient].view_ofs[2];

			cont = PM_PointContents(point, localClient);
			if (cont <= CONTENTS_WATER && cont > CONTENTS_TRANSLUCENT)
				waterlevel[localClient] = 3;  // In over our eyes
		}

		// Adjust velocity based on water current, if any.
		if ((truecont <= CONTENTS_CURRENT_0) &&
			(truecont >= CONTENTS_CURRENT_DOWN))
		{
			// The deeper we are, the stronger the current.
			static vec3_t current_table[] =
			{
				{1, 0, 0}, {0, 1, 0}, {-1, 0, 0},
				{0, -1, 0}, {0, 0, 1}, {0, 0, -1}
			};

			VectorMA(pmove[localClient].basevelocity, 50.0f * waterlevel[localClient], current_table[CONTENTS_CURRENT_0 - truecont], pmove[localClient].basevelocity);
		}
	}

	return waterlevel[localClient] > 1;
}

static vec3_t rgv3tStuckTable[54];
static int rgStuckLast[MAX_CLIENTS + 1][2];

/*
================
CreateStuckTable
================
*/
void CreateStuckTable( void )
{
	float x, y, z;
	int idx;
	int i;
	float zi[3];

	memset(rgv3tStuckTable, 0, 54 * sizeof(vec3_t));

	idx = 0;
	// Little Moves.
	x = y = 0;
	// Z moves
	for (z = -0.124f; z <= 0.124f; z += 0.124f)
	{
		rgv3tStuckTable[idx][0] = x;
		rgv3tStuckTable[idx][1] = y;
		rgv3tStuckTable[idx][2] = z;
		idx++;
	}
	x = z = 0;
	// Y moves
	for (y = -0.124f; y <= 0.124f; y += 0.124f)
	{
		rgv3tStuckTable[idx][0] = x;
		rgv3tStuckTable[idx][1] = y;
		rgv3tStuckTable[idx][2] = z;
		idx++;
	}
	y = z = 0;
	// X moves
	for (x = -0.124f; x <= 0.124f; x += 0.124f)
	{
		rgv3tStuckTable[idx][0] = x;
		rgv3tStuckTable[idx][1] = y;
		rgv3tStuckTable[idx][2] = z;
		idx++;
	}

	// Remaining multi axis nudges.
	for (x = -0.124f; x <= 0.124f; x += 0.248f)
	{
		for (y = -0.124f; y <= 0.124f; y += 0.248f)
		{
			for (z = -0.124f; z <= 0.124f; z += 0.248f)
			{
				rgv3tStuckTable[idx][0] = x;
				rgv3tStuckTable[idx][1] = y;
				rgv3tStuckTable[idx][2] = z;
				idx++;
			}
		}
	}

	// Big Moves.
	x = y = 0;
	zi[0] = 0.0f;
	zi[1] = 1.0f;
	zi[2] = 6.0f;

	for (i = 0; i < 3; i++)
	{
		// Z moves
		z = zi[i];
		rgv3tStuckTable[idx][0] = x;
		rgv3tStuckTable[idx][1] = y;
		rgv3tStuckTable[idx][2] = z;
		idx++;
	}

	x = z = 0;

	// Y moves
	for (y = -2.0f; y <= 2.0f; y += 2.0f)
	{
		rgv3tStuckTable[idx][0] = x;
		rgv3tStuckTable[idx][1] = y;
		rgv3tStuckTable[idx][2] = z;
		idx++;
	}
	y = z = 0;
	// X moves
	for (x = -2.0f; x <= 2.0f; x += 2.0f)
	{
		rgv3tStuckTable[idx][0] = x;
		rgv3tStuckTable[idx][1] = y;
		rgv3tStuckTable[idx][2] = z;
		idx++;
	}

	// Remaining multi axis nudges.
	for (i = 0; i < 3; i++)
	{
		z = zi[i];

		for (x = -2.0f; x <= 2.0f; x += 2.0f)
		{
			for (y = -2.0f; y <= 2.0f; y += 2.0f)
			{
				rgv3tStuckTable[idx][0] = x;
				rgv3tStuckTable[idx][1] = y;
				rgv3tStuckTable[idx][2] = z;
				idx++;
			}
		}
	}
}

/*
=================
GetRandomStuckOffsets

When a player is stuck, it's costly to try and unstick them
Grab a test offset for the player based on a passed in index
=================
*/
int GetRandomStuckOffsets( int nIndex, int server, vec_t* offset )
{
 // Last time we did a full
	int idx;
	idx = rgStuckLast[nIndex][server]++;

	VectorCopy(rgv3tStuckTable[idx % 54], offset);

	return (idx % 54);
}

/*
=================
ResetStuckOffsets
=================
*/
void ResetStuckOffsets( int nIndex, int server )
{
	rgStuckLast[nIndex][server] = 0;
}

#define PM_CHECKSTUCK_MINTIME 0.05f  // Don't check again too quickly.

extern pmtrace_t g_Trace;

/*
=================
PM_CheckStuck
=================
*/
int PM_CheckStuck( int localClient )
{
	vec3_t	base;
	vec3_t  offset;
	vec3_t  test;
	int     hitent;
	int		idx;
	float	fTime;
	int i;
	static float rgStuckCheckTime[MAX_CLIENTS + 1][2]; // Last time we did a full
	static float ft[3];

	ft[0] = Sys_FloatTime();
	hitent = PM_TestPlayerPosition(pmove[localClient].origin, localClient);
	ft[1] = Sys_FloatTime();
	if (hitent == -1)
	{
		ResetStuckOffsets(pmove[localClient].player_index, pmove[localClient].server);
		return 0;
	}

	VectorCopy(pmove[localClient].origin, base);

	//
	// Deal with precision error in network.
	//
	if (!pmove[localClient].server)
	{
		// World or BSP model
		if ((hitent == 0) ||
			(pmove[localClient].physents[hitent].model != NULL))
		{
			int nReps = 0;

			ResetStuckOffsets(pmove[localClient].player_index, pmove[localClient].server);
			do
			{
				i = GetRandomStuckOffsets(pmove[localClient].player_index, pmove[localClient].server, offset);

				VectorAdd(base, offset, test);
				if (PM_TestPlayerPosition(test, localClient) == -1)
				{
					ResetStuckOffsets(pmove[localClient].player_index, pmove[localClient].server);

					VectorCopy(test, pmove[localClient].origin);
					return 0;
				}
				nReps++;
			} while (nReps < 54);
		}
	}

	// Only an issue on the client.

	if (pmove[localClient].server)
		idx = 0;
	else
		idx = 1;

	fTime = Sys_FloatTime();
	// Too soon?
	if (rgStuckCheckTime[pmove[localClient].player_index][idx] >=
		(fTime - PM_CHECKSTUCK_MINTIME))
	{
		return 1;
	}
	rgStuckCheckTime[pmove[localClient].player_index][idx] = fTime;

	if (pmove[localClient].server)
	{
		if (!pmove[localClient].spectator && !pm_nostucktouch.value)
		{
			int info;
			edict_t* ent;

			info = pmove[localClient].physents[hitent].info;
			ent = EDICT_NUM(info);
			if (!(ent->v.flags & FL_SPECTATOR) && !(g_playertouch[info / 8] & (1 << (info % 8))))
			{
				vec3_t vel;
				trace_t trace;

				trace.allsolid = g_Trace.allsolid;
				trace.startsolid = g_Trace.startsolid;
				trace.inopen = g_Trace.inopen;
				trace.inwater = g_Trace.inwater;
				trace.fraction = g_Trace.fraction;
				VectorCopy(g_Trace.endpos, trace.endpos);
				VectorCopy(g_Trace.plane.normal, trace.plane.normal);
				trace.plane.dist = g_Trace.plane.dist;
				trace.ent = ent;
				trace.hitgroup = g_Trace.hitgroup;

				// Save velocity
				VectorCopy(sv_player->v.velocity, vel);

				VectorCopy(pmove[localClient].velocity, sv_player->v.velocity);

				SV_SetGlobalTrace(&trace);

				gEntityInterface.pfnTouch(ent, sv_player);

				// Restore it back
				VectorCopy(vel, sv_player->v.velocity);
			}
		}
	}

	i = GetRandomStuckOffsets(pmove[localClient].player_index, pmove[localClient].server, offset);

	VectorAdd(base, offset, test);
	if ((hitent = PM_TestPlayerPosition(test, localClient)) == -1)
	{
		//Con_DPrintf("Nudged\n");

		ResetStuckOffsets(pmove[localClient].player_index, pmove[localClient].server);

		if (i >= 27)
			VectorCopy(test, pmove[localClient].origin);

		return 0;
	}

	ft[2] = Sys_FloatTime();

	//VectorCopy(base, pmove.origin);

	return 1;
}

/*
===============
SpectatorMove
===============
*/
void SpectatorMove( int localClient )
{
	float	speed, drop, friction, control, newspeed;
	//float   accel;
	float	currentspeed, addspeed, accelspeed;
	int			i;
	vec3_t		wishvel;
	float		fmove, smove;
	vec3_t		wishdir;
	float		wishspeed;

	speed = Length(pmove[localClient].velocity);
	if (speed < 1)
	{
		VectorCopy(vec3_origin, pmove[localClient].velocity);
	}
	else
	{
		drop = 0;

		friction = movevars.friction * 1.5f;	// extra friction
		control = speed <= movevars.stopspeed ? movevars.stopspeed : speed;
		drop += control * friction * frametime;

		// scale the velocity
		newspeed = speed - drop;
		if (newspeed < 0)
			newspeed = 0;

		newspeed /= speed;
		VectorScale(pmove[localClient].velocity, newspeed, pmove[localClient].velocity);
	}

	// accelerate
	fmove = pmove[localClient].cmd.forwardmove;
	smove = pmove[localClient].cmd.sidemove;

	VectorNormalize(forward);
	VectorNormalize(right);

	for (i = 0; i < 3; i++)
	{
		wishvel[i] = forward[i] * fmove + right[i] * smove;
	}
	wishvel[2] += pmove[localClient].cmd.upmove;

	VectorCopy(wishvel, wishdir);
	wishspeed = VectorNormalize(wishdir);

	//
	// clamp to server defined max speed
	//
	if (wishspeed > movevars.spectatormaxspeed)
	{
		VectorScale(wishvel, movevars.spectatormaxspeed / wishspeed, wishvel);
		wishspeed = movevars.spectatormaxspeed;
	}

	currentspeed = DotProduct(pmove[localClient].velocity, wishdir);
	addspeed = wishspeed - currentspeed;
	if (addspeed <= 0)
		return;

	accelspeed = movevars.accelerate * frametime * wishspeed;
	if (accelspeed > addspeed)
		accelspeed = addspeed;

	for (i = 0; i < 3; i++)
		pmove[localClient].velocity[i] += accelspeed * wishdir[i];

	// move
	VectorMA(pmove[localClient].origin, frametime, pmove[localClient].velocity, pmove[localClient].origin);
}

/*
====================
PM_NoClip

====================
*/
void PM_NoClip( int localClient )
{
	int			i;
	vec3_t		wishvel;
	float		fmove, smove;
//	float		currentspeed, addspeed, accelspeed;

	// Copy movement amounts
	fmove = pmove[localClient].cmd.forwardmove;
	smove = pmove[localClient].cmd.sidemove;

	VectorNormalize(forward);
	VectorNormalize(right);

	for (i = 0; i < 3; i++)       // Determine x and y parts of velocity
	{
		wishvel[i] = forward[i] * fmove + right[i] * smove;
	}
	wishvel[2] += pmove[localClient].cmd.upmove;

	VectorMA(pmove[localClient].origin, frametime, wishvel, pmove[localClient].origin);

	// Zero out the velocity so that we don't accumulate a huge downward velocity from
	//  gravity, etc.
	VectorCopy(vec3_origin, pmove[localClient].velocity);
}

/*
============
PM_WaterJump
============
*/
void PM_WaterJump( int localClient )
{
	if (pmove[localClient].waterjumptime > 2)
	{
		pmove[localClient].waterjumptime = 2;
	}

	if (!pmove[localClient].waterjumptime)
		return;

	pmove[localClient].waterjumptime -= frametime;
	if (pmove[localClient].waterjumptime <= 0 ||
		!waterlevel[localClient])
	{
		pmove[localClient].waterjumptime = 0;
		pmove[localClient].flags &= ~FL_WATERJUMP;
	}

	pmove[localClient].velocity[0] = pmove[localClient].movedir[0];
	pmove[localClient].velocity[1] = pmove[localClient].movedir[1];
}

/*
============
PM_AddGravity

============
*/
void PM_AddGravity( int localClient )
{
	float	ent_gravity;

	if (pmove[localClient].gravity)
		ent_gravity = pmove[localClient].gravity;
	else
		ent_gravity = 1.0f;

	// Add gravity incorrectly
	pmove[localClient].velocity[2] -= (ent_gravity * movevars.gravity * frametime);
	pmove[localClient].velocity[2] += pmove[localClient].basevelocity[2] * frametime;
	pmove[localClient].basevelocity[2] = 0;
	PM_CheckVelocity(localClient);
}

/*
============
PM_PushEntity

Does not change the entities velocity at all
============
*/
pmtrace_t PM_PushEntity( const vec_t* push, int localClient )
{
	pmtrace_t	trace;
	vec3_t	end;

	VectorAdd(pmove[localClient].origin, push, end);

	trace = PM_PlayerMove(pmove[localClient].origin, end, PM_NORMAL, localClient);

	VectorCopy(trace.endpos, pmove[localClient].origin);

	// So we can run impact function afterwards.
	if (trace.fraction < 1.0f &&
		!trace.allsolid)
	{
		PM_AddToTouched(trace, pmove[localClient].velocity, localClient);
	}

	return trace;
}

/*
============
PM_Physics_Toss( void )

Dead player flying through air., e.g.
============
*/
void PM_Physics_Toss( int localClient )
{
	pmtrace_t trace;
	vec3_t	move;
	float	backoff;

	PM_CheckWater(localClient);

	if (pmove[localClient].velocity[2] > 0)
		onground[localClient] = -1;

// if on ground and not moving, return.
	if (onground[localClient] != -1)
	{
		if (VectorCompare(pmove[localClient].basevelocity, vec3_origin) &&
			VectorCompare(pmove[localClient].velocity, vec3_origin))
			return;
	}

	PM_CheckVelocity(localClient);

// add gravity
	if (pmove[localClient].movetype != MOVETYPE_FLY &&
		pmove[localClient].movetype != MOVETYPE_BOUNCEMISSILE &&
		pmove[localClient].movetype != MOVETYPE_FLYMISSILE)
		PM_AddGravity(localClient);

// move origin
	// Base velocity is not properly accounted for since this entity will move again after the bounce without
	// taking it into account
	VectorAdd(pmove[localClient].velocity, pmove[localClient].basevelocity, pmove[localClient].velocity);

	PM_CheckVelocity(localClient);
	VectorScale(pmove[localClient].velocity, frametime, move);
	VectorSubtract(pmove[localClient].velocity, pmove[localClient].basevelocity, pmove[localClient].velocity);

	trace = PM_PushEntity(move, localClient);

	PM_CheckVelocity(localClient);

	if (trace.allsolid)
	{
		// entity is trapped in another solid
		onground[localClient] = trace.ent;
		VectorCopy(vec3_origin, pmove[localClient].velocity);
		return;
	}

	if (trace.fraction == 1)
	{
		PM_CheckWater(localClient);
		return;
	}


	if (pmove[localClient].movetype == MOVETYPE_BOUNCE)
		backoff = 2.0f - pmove[localClient].friction;
	else if (pmove[localClient].movetype == MOVETYPE_BOUNCEMISSILE)
		backoff = 2.0f;
	else
		backoff = 1;

	PM_ClipVelocity(pmove[localClient].velocity, trace.plane.normal, pmove[localClient].velocity, backoff);

	// stop if on ground
	if (trace.plane.normal[2] > 0.7f)
	{
		float vel;
		vec3_t base;

		VectorCopy(vec3_origin, base);
		if (pmove[localClient].velocity[2] < movevars.gravity * frametime)
		{
			// we're rolling on the ground, add static friction.
			onground[localClient] = trace.ent;
			pmove[localClient].velocity[2] = 0;
		}

		vel = DotProduct(pmove[localClient].velocity, pmove[localClient].velocity);

		// Con_DPrintf("%f %f: %.0f %.0f %.0f\n", vel, trace.fraction, ent->velocity[0], ent->velocity[1], ent->velocity[2]);

		if (vel < (30 * 30) || (pmove[localClient].movetype != MOVETYPE_BOUNCE && pmove[localClient].movetype != MOVETYPE_BOUNCEMISSILE))
		{
			onground[localClient] = trace.ent;
			VectorCopy(vec3_origin, pmove[localClient].velocity);
		}
		else
		{
			VectorScale(pmove[localClient].velocity, (1.0f - trace.fraction) * frametime * 0.9f, move);
			trace = PM_PushEntity(move, localClient);
		}
		VectorSubtract(pmove[localClient].velocity, base, pmove[localClient].velocity);
	}

// check for in water
	PM_CheckWater(localClient);
}

/*
=============
PM_Ladder
=============
*/
physent_t* PM_Ladder( int localClient )
{
	int			i;
	physent_t* pe;
	hull_t* hull;
	int			num;
	vec3_t		test;

	for (i = 0; i < pmove[localClient].nummoveent; i++)
	{
		pe = &pmove[localClient].moveents[i];

		if (pe->model && pe->model->type == mod_brush && pe->skin == CONTENTS_LADDER)
		{
			hull = PM_HullForBsp(pe, test, localClient);
			num = hull->firstclipnode;

			// Offset the test point appropriately for this hull.
			VectorSubtract(pmove[localClient].origin, test, test);

			// Test the player's hull for intersection with this model
			if (PM_HullPointContents(hull, num, test) == CONTENTS_EMPTY)
				continue;

			return pe;
		}
	}

	return NULL;
}

/*
=================
PM_TraceModel

Trace a model, perform collision detection
=================
*/
float PM_TraceModel( physent_t* pEnt, const vec_t* start, const vec_t* end, trace_t* trace, int localClient )
{
	hull_t* pHull;
	int		saveHull;
	vec3_t	start_l, end_l, offset;

	saveHull = pmove[localClient].usehull;
	pmove[localClient].usehull = 2;

	pHull = PM_HullForBsp(pEnt, offset, localClient);
	pmove[localClient].usehull = saveHull;

	VectorSubtract(start, offset, start_l);
	VectorSubtract(end, offset, end_l);

	SV_RecursiveHullCheck(pHull, pHull->firstclipnode, 0, 1, start_l, end_l, trace);

	trace->ent = NULL;
	return trace->fraction;
}

#define MAX_CLIMB_SPEED		200.0f
#define MAX_CLIMB_SIDESPEED	50.0f

/*
=============
PM_LadderMove
=============
*/
void PM_LadderMove( physent_t* pLadder, int localClient )
{
	vec3_t		ladderCenter;
	trace_t		trace;
	qboolean	onFloor;
	vec3_t		floor;

	if (pmove[localClient].movetype == MOVETYPE_NOCLIP)
		return;

	VectorAdd(pLadder->model->mins, pLadder->model->maxs, ladderCenter);
	VectorScale(ladderCenter, 0.5f, ladderCenter);

	pmove[localClient].movetype = MOVETYPE_FLY;

	// On ladder, convert movement to be relative to the ladder

	VectorCopy(pmove[localClient].origin, floor);
	floor[2] += player_mins[pmove[localClient].usehull][2] - 1;

	if (PM_PointContents(floor, localClient) == CONTENTS_SOLID)
		onFloor = TRUE;
	else
		onFloor = FALSE;

	pmove[localClient].gravity = 0;
	PM_TraceModel(pLadder, pmove[localClient].origin, ladderCenter, &trace, localClient);
	if (trace.fraction != 1.0f)
	{
		float forward = 0, right = 0;
		vec3_t vpn, v_right;

		AngleVectors(pmove[localClient].angles, vpn, v_right, NULL);

		if (pmove[localClient].cmd.buttons & IN_BACK)
		{
			forward -= in_forwardAnalog[localClient] == 1 ? padForwardMove[localClient] * MAX_CLIMB_SPEED : MAX_CLIMB_SPEED;
		}
		if (pmove[localClient].cmd.buttons & IN_FORWARD)
		{
			forward += in_forwardAnalog[localClient] == 1 ? padForwardMove[localClient] * MAX_CLIMB_SPEED : MAX_CLIMB_SPEED;
		}
		if (pmove[localClient].cmd.buttons & IN_MOVELEFT)
		{
			right -= in_sideAnalog[localClient] == 1 ? padSideMove[localClient] * MAX_CLIMB_SIDESPEED : MAX_CLIMB_SIDESPEED;
		}
		if (pmove[localClient].cmd.buttons & IN_MOVERIGHT)
		{
			right += in_sideAnalog[localClient] == 1 ? padSideMove[localClient] * MAX_CLIMB_SIDESPEED : MAX_CLIMB_SIDESPEED;
		}

		if (pmove[localClient].cmd.buttons & IN_JUMP)
		{
			pmove[localClient].movetype = MOVETYPE_WALK;
			VectorScale(trace.plane.normal, 270, pmove[localClient].velocity);
		}
		else
		{
			if (forward != 0 || right != 0)
			{
				vec3_t velocity, perp, cross, lateral, tmp;
				float normal;

				//ALERT(at_console, "pev %.2f %.2f %.2f - ",
				//	pev->velocity.x, pev->velocity.y, pev->velocity.z);
				// Calculate player's intended velocity
				//Vector velocity = (forward * gpGlobals->v_forward) + (right * gpGlobals->v_right);
				VectorScale(vpn, forward, velocity);
				VectorMA(velocity, right, v_right, velocity);

				// Perpendicular in the ladder plane
				//	Vector perp = CrossProduct( Vector(0,0,1), trace.vecPlaneNormal );
				//	perp = perp.Normalize();
				VectorClear(tmp);
				tmp[2] = 1;
				CrossProduct(tmp, trace.plane.normal, perp);
				VectorNormalize(perp);

				// decompose velocity into ladder plane
				normal = DotProduct(velocity, trace.plane.normal);
				// This is the velocity into the face of the ladder
				VectorScale(trace.plane.normal, normal, cross);

				// This is the player's additional velocity
				VectorSubtract(velocity, cross, lateral);

				// This turns the velocity into the face of the ladder into velocity that
				// is roughly vertically perpendicular to the face of the ladder.
				// NOTE: It IS possible to face up and move down or face down and move up
				// because the velocity is a sum of the directional velocity and the converted
				// velocity through the face of the ladder -- by design.
				CrossProduct(trace.plane.normal, perp, tmp);
				VectorMA(lateral, -normal, tmp, pmove[localClient].velocity);
				if (onFloor && normal > 0)	// On ground moving away from the ladder
				{
					VectorMA(pmove[localClient].velocity, MAX_CLIMB_SPEED, trace.plane.normal, pmove[localClient].velocity);
				}
				//pev->velocity = lateral - (CrossProduct( trace.vecPlaneNormal, perp ) * normal);
			}
			else
			{
				VectorClear(pmove[localClient].velocity);
			}
		}
	}
}

#define TIME_TO_DUCK		0.4f
#define VEC_DUCK_HULL_MIN	-18
#define VEC_DUCK_VIEW		12
#define VEC_HULL_MIN		-36
#define VEC_VIEW			28

/*
=============
PM_FixPlayerCrouchStuck
=============
*/
void PM_FixPlayerCrouchStuck( int localClient )
{
	int		hitent;
	int		i;
	vec3_t test;

	hitent = PM_TestPlayerPosition(pmove[localClient].origin, localClient);
	if (hitent == -1)
		return;

	VectorCopy(pmove[localClient].origin, test);

	for (i = 0; i < 18; i++)
	{
		pmove[localClient].origin[2] += 1;
		hitent = PM_TestPlayerPosition(pmove[localClient].origin, localClient);
		if (hitent == -1)
		{
			Con_Printf(" fix %i", i);
			return;
		}
	}

	Con_Printf(" stuck");

	VectorCopy(test, pmove[localClient].origin); // Failed
}

/*
=============
PM_Duck
=============
*/
void PM_Duck( int localClient )
{
	int		i;
	float	time;
	float	duckFraction;
	int		buttonsChanged = (pmove[localClient].oldbuttons ^ pmove[localClient].cmd.buttons);	// These buttons have changed this frame
	int		nButtonPressed = buttonsChanged & pmove[localClient].cmd.buttons;		// The changed ones still down are "pressed"

	Con_Printf("btn %i bInDuck %i FL_DUCKING %i ofs %.2f h %i ch %i pr %i",
		(pmove[localClient].cmd.buttons & IN_DUCK) ? 1 : 0, pmove[localClient].bInDuck ? 1 : 0,
		(pmove[localClient].flags & FL_DUCKING) ? 1 : 0, pmove[localClient].view_ofs[2], pmove[localClient].usehull,
		(buttonsChanged & IN_DUCK) ? 1 : 0, (nButtonPressed & IN_DUCK) ? 1 : 0);

	if ((pmove[localClient].cmd.buttons & IN_DUCK) || pmove[localClient].bInDuck || (pmove[localClient].flags & FL_DUCKING))
	{
		if (pmove[localClient].cmd.buttons & IN_DUCK)
		{
			pmove[localClient].cmd.forwardmove *= PLAYER_DUCKING_MULTIPLIER;
			pmove[localClient].cmd.sidemove *= PLAYER_DUCKING_MULTIPLIER;
			pmove[localClient].cmd.upmove *= PLAYER_DUCKING_MULTIPLIER;

			if ((nButtonPressed & IN_DUCK) && !(pmove[localClient].flags & FL_DUCKING))
			{
				pmove[localClient].flDuckTime = pmove[localClient].time;
				pmove[localClient].bInDuck = TRUE;
				Con_Printf("(new)");
			}

			time = (pmove[localClient].time - pmove[localClient].flDuckTime) * 0.001f;
			Con_Printf("e %.2f", time);

			if (pmove[localClient].bInDuck)
			{
				// Finish ducking immediately if duck time is over or not on ground
				if (time >= TIME_TO_DUCK || onground[localClient] == -1)
				{
					// HACKHACK - Fudge for collision bug - no time to fix this properly
					if (onground[localClient] != -1)
					{
						for (i = 0; i < 3; i++)
							pmove[localClient].origin[i] -= (player_mins[1][i] - player_mins[0][i]);

						// See if we are stuck?
						PM_FixPlayerCrouchStuck(localClient);
					}

					pmove[localClient].usehull = 1;
					pmove[localClient].view_ofs[2] = VEC_DUCK_VIEW;
					pmove[localClient].flags |= FL_DUCKING;
					pmove[localClient].bInDuck = FALSE;
				}
				else
				{
					float	fMore = pmove[localClient].server ? (VEC_DUCK_HULL_MIN - VEC_HULL_MIN) : 0;

					// Calc parametric time
					duckFraction = PM_SplineFraction(time, (1.0f / TIME_TO_DUCK));
					pmove[localClient].view_ofs[2] = ((VEC_DUCK_VIEW - fMore) * duckFraction) + (VEC_VIEW * (1 - duckFraction));
				}
			}
		}
		else
		{
			// Try to unduck
			vec3_t		newOrigin;
			pmtrace_t	trace;

			VectorCopy(pmove[localClient].origin, newOrigin);

			if (onground[localClient] != -1)
			{
				for (i = 0; i < 3; i++)
					newOrigin[i] += (player_mins[1][i] - player_mins[0][i]);
			}

			trace = PM_PlayerMove(newOrigin, newOrigin, PM_NORMAL, localClient);

			if (trace.startsolid)
			{
				Con_Printf("Stuck on up\n");
			}
			else
			{
				pmove[localClient].flags &= ~FL_DUCKING;
				pmove[localClient].bInDuck = FALSE;
				pmove[localClient].view_ofs[2] = VEC_VIEW;
				pmove[localClient].usehull = 0;
				VectorCopy(newOrigin, pmove[localClient].origin);
			}
		}
	}

	Con_Printf("\n");
}

/*
=============
PlayerMove

Returns with origin, angles, and velocity modified in place.

Numtouch and touchindex[] will be set if any of the physents
were contacted during the move.
=============
*/
void PlayerMove( int server, int localClient )
{
	static vec3_t lasts;
	static vec3_t lastc;
	physent_t* pLadder = NULL;

	// Are we running server code?
	pmove[localClient].server = server;

	// Assume we don't touch anything
	pmove[localClient].numtouch = 0;

	// # of msec to apply movement
	frametime = pmove[localClient].cmd.msec * 0.001f;

	// Convert view angles to vectors
	AngleVectors(pmove[localClient].angles, forward, right, up);

	if (!server && cl_dumpents.value)
	{
		Cvar_SetValue("cl_dumpents", 0.0f);
		PM_PrintPhysEnts();
	}

	if (pmove[localClient].spectator)
	{
		SpectatorMove(localClient);
		return;
	}

	// Always try and unstick us unless we are in NOCLIP mode
	if (pmove[localClient].movetype != MOVETYPE_NOCLIP)
	{
		if (PM_CheckStuck(localClient))
		{
			return;  // Can't move, we're stuck
		}
	}

	// Now that we are "unstuck", see where we are ( waterlevel and type, pmove->onground ).
	PM_CatagorizePosition(localClient);

	if (pmove[localClient].server)
	{
		VectorCopy(pmove[localClient].origin, lasts);
	}
	else
	{
		VectorCopy(pmove[localClient].origin, lastc);
	}

	if (!pmove[localClient].dead && !(pmove[localClient].flags & FL_ONTRAIN))
	{
		pLadder = PM_Ladder(localClient);
		if (pLadder)
		{
			PM_LadderMove(pLadder, localClient);
		}
		else if (pmove[localClient].movetype != MOVETYPE_WALK && pmove[localClient].movetype != MOVETYPE_NOCLIP)
		{
			// Clear ladder stuff unless player is noclipping
			pmove[localClient].movetype = MOVETYPE_WALK;
		}
	}

	// Slow down, I'm pulling it! (a box maybe) but only when I'm standing on ground
	if (onground[localClient] != -1 && (pmove[localClient].cmd.buttons & IN_USE))
	{
		VectorScale(pmove[localClient].velocity, 0.3f, pmove[localClient].velocity);
	}

	// Handle movement
	switch (pmove[localClient].movetype)
	{
	default:
		Con_DPrintf("Bogus pmove[clientId] player movetype %i on (%i) 0=cl 1=sv\n", pmove[localClient].movetype, pmove[localClient].server);
		break;

	case MOVETYPE_NONE:
		break;

	case MOVETYPE_NOCLIP:
		PM_NoClip(localClient);
		break;

	case MOVETYPE_TOSS:
	case MOVETYPE_BOUNCE:
		PM_Physics_Toss(localClient);
		break;

	case MOVETYPE_FLY:
		PM_CheckWater(localClient);

		// Was jump button pressed?
		// If so, set velocity to 270 away from ladder.  This is currently wrong.
		// Also, set MOVE_TYPE to walk, too.
		if (pmove[localClient].cmd.buttons & IN_JUMP)
		{
			if (!pLadder)
			{
				JumpButton(localClient);
			}
		}
		else
		{
			pmove[localClient].oldbuttons &= ~IN_JUMP;
		}

		// Perform the move accounting for any base velocity.
		VectorAdd(pmove[localClient].velocity, pmove[localClient].basevelocity, pmove[localClient].velocity);
		PM_FlyMove(localClient);
		VectorSubtract(pmove[localClient].velocity, pmove[localClient].basevelocity, pmove[localClient].velocity);
		break;

	case MOVETYPE_WALK:
		if (!PM_CheckWater(localClient) && !pmove[localClient].waterjumptime)
		{
			PM_AddCorrectGravity(localClient);
		}

		PM_CheckVelocity(localClient);

		PM_CatagorizePosition(localClient);

		// If we are leaping out of the water, just update the counters.
		if (pmove[localClient].waterjumptime)
		{
			PM_WaterJump(localClient);
			PM_FlyMove(localClient);
			return;
		}

		// If we are swimming in the water, see if we are nudging against a place we can jump up out
		//  of, and, if so, start out jump.  Otherwise, if we are not moving up, then reset jump timer to 0
		if (waterlevel[localClient] >= 2)
		{
			if (waterlevel[localClient] == 2 && !pmove[localClient].waterjumptime)
			{
				CheckWaterJump(localClient);
			}

			// If we are falling again, then we must not trying to jump out of water any more.
			if (pmove[localClient].velocity[2] < 0 && pmove[localClient].waterjumptime)
			{
				pmove[localClient].waterjumptime = 0;
			}

			// Was jump button pressed?
			if (pmove[localClient].cmd.buttons & IN_JUMP)
			{
				JumpButton(localClient);
			}
			else
			{
				pmove[localClient].oldbuttons &= ~IN_JUMP;
			}

			// Perform regular water movement
			PM_WaterMove(localClient);

			VectorSubtract(pmove[localClient].velocity, pmove[localClient].basevelocity, pmove[localClient].velocity);
		}
		else
		// Not underwater
		{
			// Fricion is handled before we add in any base velocity. That way, if we are on a conveyor,
			//  we don't slow when standing still, relative to the conveyor.
			if (onground[localClient] != -1)
			{
				pmove[localClient].velocity[2] = 0.0f;
				PM_Friction(localClient);
			}

			// Was jump button pressed?
			if (pmove[localClient].cmd.buttons & IN_JUMP)
			{
				if (!pLadder)
				{
					JumpButton(localClient);
				}
			}
			else
			{
				pmove[localClient].oldbuttons &= ~IN_JUMP;
			}

			// Make sure velocity is valid.
			PM_CheckVelocity(localClient);

			// Set final flags.
			PM_CatagorizePosition(localClient);

			// Are we on ground now
			if (onground[localClient] != -1)
			{
				PM_WalkMove(localClient);
			}
			else
			{
				PM_AirMove(localClient);  // Take into account movement when in air.
			}

			// Now pull the base velocity back out.
			// Base velocity is set if you are on a moving object, like
			//  a conveyor (or maybe another monster?)
			VectorSubtract(pmove[localClient].velocity, pmove[localClient].basevelocity, pmove[localClient].velocity);

			// Make sure velocity is valid.
			PM_CheckVelocity(localClient);

			// Add any remaining gravitational component.
			if (!PM_CheckWater(localClient) && !pmove[localClient].waterjumptime)
			{
				PM_FixupGravityVelocity(localClient);
			}

			PM_CatagorizePosition(localClient);

			// If we are on ground, no downward velocity.
			if (onground[localClient] != -1)
			{
				pmove[localClient].velocity[2] = 0;
			}
		}
		break;
	}
}

/*
================
PM_AddToTouched

Add's the trace result to touch list, if contact is not already in list.
================
*/
int PM_AddToTouched( pmtrace_t tr, const float* impactvelocity, int localClient )
{
	int i;

	for (i = 0; i < pmove[localClient].numtouch; i++)
	{
		if (pmove[localClient].touchindex[i].ent == tr.ent)
			break;
	}
	if (i != pmove[localClient].numtouch)  // Already in list.
		return FALSE;

	if (pm_pushfix.value)
	{
		if (pmove[localClient].server)
		{
			vec3_t vel;
			trace_t trace;

			trace.allsolid = tr.allsolid;
			trace.startsolid = tr.startsolid;
			trace.inopen = tr.inopen;
			trace.inwater = tr.inwater;
			trace.fraction = tr.fraction;
			VectorCopy(tr.endpos, trace.endpos);
			VectorCopy(tr.plane.normal, trace.plane.normal);
			trace.plane.dist = tr.plane.dist;
			trace.ent = EDICT_NUM(pmove[localClient].physents[tr.ent].info);
			trace.hitgroup = tr.hitgroup;

			// Save velocity
			VectorCopy(pmove[localClient].velocity, vel);

			VectorCopy(impactvelocity, sv_player->v.velocity);

			if (!(trace.ent->v.flags & FL_SPECTATOR) && !pmove[localClient].spectator)
			{
				// Run the impact function
				SV_Impact(trace.ent, sv_player, &trace);
			}

			VectorSubtract(sv_player->v.velocity, vel, tr.deltavelocity);

			// Restore it back
			VectorCopy(vel, pmove[localClient].velocity);
		}
		else
		{
			VectorCopy(vec3_origin, tr.deltavelocity);
		}
	}
	else
	{
		VectorCopy(impactvelocity, tr.deltavelocity);
	}

	if (pmove[localClient].numtouch >= MAX_PHYSENTS)
	{
		Con_DPrintf("Too many entities were touched!\n");
		return FALSE;
	}

	pmove[localClient].touchindex[pmove[localClient].numtouch++] = tr;
	return TRUE;
}
