// view.c -- player eye positioning

typedef float vec3_t[3];
#include "const.h"
#include "client.h"
#include "cl_input.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "host.h"
#include "mathlib.h"
#include "pmove.h"
#include "render.h"
#include "server.h"
#include "shake.h"
#include "vid.h"
#include "view.h"
#include "../Gbx/Pad.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/*

The view is allowed to move slightly from it's true position for bobbing,
but if it exceeds 8 pixels linear distance (spherical, not box), the list of
entities sent from the server may not include everything in the pvs, especially
when crossing a water boudnary.

*/

float	RandomFloat( float low, float high );

extern cvar_t	scr_viewsize;

cvar_t	lcd_x = { "lcd_x", "0" };
cvar_t	lcd_yaw = { "lcd_yaw", "0" };

cvar_t	scr_ofsx = { "scr_ofsx", "0" };
cvar_t	scr_ofsy = { "scr_ofsy", "0" };
cvar_t	scr_ofsz = { "scr_ofsz", "0" };

cvar_t	cl_rollspeed = { "cl_rollspeed", "200" };
cvar_t	cl_rollangle = { "cl_rollangle", "2.0" };

cvar_t	cl_bobcycle = { "cl_bobcycle", "0.8" };
cvar_t	cl_bob = { "cl_bob", "0.01" };
cvar_t	cl_bobup = { "cl_bobup", "0.5" };

cvar_t	cl_waterdist = { "cl_waterdist", "4" };

cvar_t	v_kicktime = { "v_kicktime", "0.5" };
cvar_t	v_kickroll = { "v_kickroll", "0.6" };
cvar_t	v_kickpitch = { "v_kickpitch", "0.6" };
cvar_t	v_iyaw_cycle = { "v_iyaw_cycle", "2", 0, 2 };
cvar_t	v_iroll_cycle = { "v_iroll_cycle", "0.5", 0, 0.5f };
cvar_t	v_ipitch_cycle = { "v_ipitch_cycle", "1", 0, 1 };
cvar_t	v_iyaw_level = { "v_iyaw_level", "0.3", 0, 0.3f };
cvar_t	v_iroll_level = { "v_iroll_level", "0.1", 0, 0.1f };
cvar_t	v_ipitch_level = { "v_ipitch_level", "0.3", 0, 0.3f };

cvar_t	v_dark = { "v_dark", "0" };
cvar_t	crosshair = { "crosshair", "0", FCVAR_CONFIG };

byte		texgammatable[256];	// palette is sent through this to convert to screen gamma
int			lineargammatable[1024];
int			screengammatable[1024];

byte		ramps[3][256];
float		v_blend[4];		// rgba 0.0 - 1.0

float	v_dmg_time, v_dmg_roll, v_dmg_pitch;

screenfade_t	cl_screenfade[MAX_LOCAL_CLIENTS];

int		noclip_anglehack;

extern vec3_t	forward, right, up;

/*
===============
V_CalcRoll
Used by view and sv_user
===============
*/
float V_CalcRoll( const float* angles, const float* velocity, float rollangle, float rollspeed )
{
	float	sign;
	float	side;
	float	value;

	AngleVectors(angles, forward, right, up);
	side = DotProduct(velocity, right);
	sign = side < 0 ? -1 : 1;
	side = fabsf(side);

	value = rollangle;

	if (side < rollspeed)
		side = side * value / rollspeed;
	else
		side = value;

	return side * sign;
}

float	bobtime[MAX_LOCAL_CLIENTS];
float	bob[MAX_LOCAL_CLIENTS];

/*
===============
V_CalcBob

===============
*/
float V_CalcBob( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	float	cycle;

	if (pcl->spectator)
		return 0;

	if (onground[localClient] == -1 ||
		pcl->time == pcl->oldtime || !cl_bobcycle.value)
	{
		// just use old value
		return bob[localClient];
	}

	bobtime[localClient] += host_frametime;
	cycle = bobtime[localClient] - (int)(bobtime[localClient] / cl_bobcycle.value) * cl_bobcycle.value;
	cycle /= cl_bobcycle.value;
	if (cycle < cl_bobup.value)
		cycle = (float)M_PI * cycle / cl_bobup.value;
	else
		cycle = (float)M_PI + (float)M_PI * (cycle - cl_bobup.value) / (1.0f - cl_bobup.value);

// bob is proportional to simulated velocity in the xy plane
// (don't count Z, or jumping messes it up)

	bob[localClient] = sqrtf(pcl->simvel[0] * pcl->simvel[0] + pcl->simvel[1] * pcl->simvel[1]) * cl_bob.value;
	bob[localClient] = bob[localClient] * 0.3f + bob[localClient] * 0.7f * sinf(cycle);
	if (bob[localClient] > 4)
		bob[localClient] = 4;
	else if (bob[localClient] < -7)
		bob[localClient] = -7;
	return bob[localClient];
}


//=============================================================================


cvar_t	v_centermove = { "v_centermove", "0.15" };
cvar_t	v_centerspeed = { "v_centerspeed", "500" };

pitchdrift_t	cl_pitchdrift[MAX_LOCAL_CLIENTS];

/*
===============
V_StartPitchDrift

===============
*/
void V_StartPitchDrift( int localClient )
{
	pitchdrift_t* pd = &cl_pitchdrift[localClient];

	if (pd->laststop == cl[localClient].time)
	{
		return;		// something else is keeping it from drifting
	}

	if (pd->nodrift || !pd->pitchvel)
	{
		pd->pitchvel = v_centerspeed.value;
		pd->nodrift = 0;
		pd->driftmove = 0;
	}
}

/*
===============
V_StopPitchDrift

===============
*/
void V_StopPitchDrift( int localClient )
{
	pitchdrift_t* pd = &cl_pitchdrift[localClient];

	pd->nodrift = 1;
	pd->pitchvel = 0;
	pd->laststop = cl[localClient].time;
}

/*
===============
V_CenterView_f

===============
*/
void V_CenterView_f( void )
{
	int localClient;

	localClient = atoi(Cmd_Argv(1));
	if (localClient >= 0 && localClient < MAX_LOCAL_CLIENTS)
		V_StartPitchDrift(localClient);
}

/*
===============
V_DriftPitch

Moves the client pitch angle towards idealpitch sent by the server.

If the user is adjusting pitch manually, either with lookup/lookdown,
mlook and mouse, or klook and keyboard, pitch drifting is constantly stopped.
===============
*/
void V_DriftPitch( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	pitchdrift_t* pd = &cl_pitchdrift[localClient];
	float		delta, move;

	if (noclip_anglehack || !pcl->onground || pcl->spectator)
	{
		pd->driftmove = 0;
		pd->pitchvel = 0;
		return;
	}

// don't count small mouse motion
	if (pd->nodrift)
	{
		if (fabsf(pcl->cmd.forwardmove) < cl_forwardspeed.value)
			pd->driftmove = 0;
		else
			pd->driftmove += host_frametime;

		if (pd->driftmove > v_centermove.value)
		{
			V_StartPitchDrift(localClient);
		}
		return;
	}

	delta = pcl->idealpitch - pcl->viewangles[PITCH];

	if (!delta)
	{
		pd->pitchvel = 0;
		return;
	}

	move = host_frametime * pd->pitchvel;
	pd->pitchvel += host_frametime * v_centerspeed.value;

//Con_Printf("move: %f (%f)\n", move, host_frametime);

	if (delta > 0)
	{
		if (move > delta)
		{
			pd->pitchvel = 0;
			move = delta;
		}
		pcl->viewangles[PITCH] += move;
	}
	else if (delta < 0)
	{
		if (move > -delta)
		{
			pd->pitchvel = 0;
			move = -delta;
		}
		pcl->viewangles[PITCH] -= move;
	}
}


/*
==============================================================================

						PALETTE FLASHES

==============================================================================
*/

cvar_t		v_gamma = { "v_gamma", "3.0", FCVAR_SYSTEM };	// monitor gamma
cvar_t		v_brightness = { "v_brightness", "1.0", FCVAR_ARCHIVE };	// low level light adjustment
cvar_t		v_lightgamma = { "v_lightgamma", "2.5" };

cvar_t		v_texgamma = { "v_texgamma", "2.0" };		// source gamma of textures
cvar_t		v_lambert = { "v_lambert", "1.5" };
cvar_t		v_direct = { "v_direct", "0.9" };

int			lightgammatable[1024];

/*
=================
BuildGammaTable
=================
*/
void BuildGammaTable( float g )
{
	int		i, inf;
	float	g1, g3;

	g = 1.0f / g;

	g1 = g * v_texgamma.value;

	if (v_brightness.value <= 0.0f)
	{
		g3 = 0.125f;
	}
	else if (v_brightness.value > 1.0f)
	{
		g3 = 0.05f;
	}
	else
	{
		g3 = 0.125f - (v_brightness.value * v_brightness.value) * 0.075f;
	}

	for (i = 0; i < 256; i++)
	{
		inf = 255 * powf(i / 255.0f, g1);
		if (inf < 0)
			inf = 0;
		if (inf > 255)
			inf = 255;
		texgammatable[i] = inf;
	}

	for (i = 0; i < 1024; i++)
	{
		float f;

		f = powf(i / 1023.0f, v_lightgamma.value);

		// scale up
		if (v_brightness.value > 1.0f)
			f = f * v_brightness.value;

		// shift up
		if (f <= g3)
			f = (f / g3) * 0.125f;
		else
			f = 0.125f + ((f - g3) / (1.0f - g3)) * 0.875f;

		// convert
		inf = 1023 * powf(f, g);

		if (inf < 0)
			inf = 0;
		if (inf > 1023)
			inf = 1023;
		lightgammatable[i] = inf;
	}

	for (i = 0; i < 1024; i++)
	{
		// convert from screen gamma space to linear space
		lineargammatable[i] = 1023 * powf(i / 1023.0f, v_gamma.value);
		// convert from linear gamma space to screen space
		screengammatable[i] = 1023 * powf(i / 1023.0f, 1.0f / v_gamma.value);
	}
}

/*
=================
V_RebuildLightmaps
=================
*/
void V_RebuildLightmaps( void )
{
	int		i;

	if (!sv.worldmodel)
		return;

	for (i = 0; i < sv.worldmodel->numsurfaces; i++)
		sv.worldmodel->surfaces[i].cached_light[0] = -1;
}

/*
=================
V_Brightness_f
=================
*/
void V_Brightness_f( void )
{
	if (Cmd_Argc() == 2)
	{
		Cvar_SetValue("v_brightness", atof(Cmd_Argv(1)));
		BuildGammaTable(v_gamma.value);
		V_RebuildLightmaps();
	}

	Con_Printf("brightness is now %f\n", v_brightness.value);
}

/*
=================
V_Gamma_f
=================
*/
void V_Gamma_f( void )
{
	if (Cmd_Argc() == 2)
	{
		Cvar_SetValue("v_gamma", atof(Cmd_Argv(1)));
		BuildGammaTable(v_gamma.value);
		V_RebuildLightmaps();
	}

	Con_Printf("gamma is now %f\n", v_gamma.value);
}

/*
=================
V_CheckGamma

FIXME:  Define this as a change function to the cvar's below rather than polling it
 every frame.  Note, still need to make sure it gets called very first time through frame loop.
=================
*/
int V_CheckGamma( void )
{
	static float oldgammavalue, oldlightgamma, oldtexgamma, oldbrightness;

	if ((v_gamma.value == oldgammavalue) &&
		(v_lightgamma.value == oldlightgamma) &&
		(v_texgamma.value == oldtexgamma) &&
		(v_brightness.value == oldbrightness))
	{
		return 0;
	}

	BuildGammaTable(v_gamma.value);

	D_FlushCaches();

	oldgammavalue = v_gamma.value;
	oldlightgamma = v_lightgamma.value;
	oldtexgamma = v_texgamma.value;
	oldbrightness = v_brightness.value;

	vid.recalc_refdef = 1;				// force a surface cache flush

	return 1;
}

/*
=============
V_CalcPowerupCshift
=============
*/
void V_CalcPowerupCshift( void )
{
	static float cshift1;
	static float cshift2;
	static float cshift3;
	static float cshift4;

	cshift1 -= host_frametime;
	if (cshift1 <= 0)
		cshift1 = 0;

	cshift2 -= host_frametime;
	if (cshift2 <= 0)
		cshift2 = 0;

	cshift3 -= host_frametime;
	if (cshift3 <= 0)
		cshift3 = 0;

	cshift4 -= host_frametime;
	if (cshift4 <= 0)
		cshift4 = 0;
}

/*
=============
V_CalcBlend
=============
*/
void V_CalcBlend( void )
{
	float	r, g, b, a;

	r = 0;
	g = 0;
	b = 0;
	a = 0;

	v_blend[0] = r / 255.0f;
	v_blend[1] = g / 255.0f;
	v_blend[2] = b / 255.0f;
	v_blend[3] = a;
}

/*
=============
V_UpdatePalette
=============
*/
void V_UpdatePalette( void )
{
	int		i;
	int		newFlag;
	float	r, g, b, a;
	int		ir, ig, ib;
	int		force;

	V_CalcPowerupCshift();

	newFlag = 0;

	force = V_CheckGamma();
	if (!newFlag && !force)
		return;

	V_CalcBlend();

//Con_Printf("b: %4.2f %4.2f %4.2f %4.6f\n", v_blend[0],	v_blend[1],	v_blend[2],	v_blend[3]);

	a = v_blend[3];
	r = 255.0f * v_blend[0] * a;
	g = 255.0f * v_blend[1] * a;
	b = 255.0f * v_blend[2] * a;

	a = 1.0f - a;
	for (i = 0; i < 256; i++)
	{
		ir = r + i * a;
		ig = g + i * a;
		ib = b + i * a;
		if (ir > 255)
			ir = 255;
		if (ig > 255)
			ig = 255;
		if (ib > 255)
			ib = 255;

		ramps[0][i] = texgammatable[ir];
		ramps[1][i] = texgammatable[ig];
		ramps[2][i] = texgammatable[ib];
	}
}

/*
==============================================================================

						VIEW RENDERING

==============================================================================
*/

/*
============
angledelta
============
*/
float angledelta( float a )
{
	a = anglemod(a);
	if (a > 180)
		a -= 360;
	return a;
}


/*
==================
V_CalcGunAngle
==================
*/
void V_CalcGunAngle( int localClient )
{
	client_state_t* pcl = &cl[localClient];

	pcl->viewent.angles[YAW] = r_refdef.viewangles[YAW];
	pcl->viewent.angles[PITCH] = -r_refdef.viewangles[PITCH];
	pcl->viewent.angles[ROLL] -= view_idlescale * sinf(pcl->time * v_iroll_cycle.value) * v_iroll_level.value;

	// don't apply all of the v_ipitch to prevent normally unseen parts of viewmodel from coming into view.
	pcl->viewent.angles[PITCH] -= view_idlescale * sinf(pcl->time * v_ipitch_cycle.value) * v_ipitch_level.value;
	pcl->viewent.angles[YAW] -= view_idlescale * sinf(pcl->time * v_iyaw_cycle.value) * v_iyaw_level.value;
}

/*
==============
V_BoundOffsets
==============
*/
void V_BoundOffsets( int localClient )
{
	client_state_t* pcl = &cl[localClient];

// absolutely bound refresh reletive to entity clipping hull
// so the view can never be inside a solid wall

	if (r_refdef.vieworg[0] < pcl->simorg[0] - 14)
		r_refdef.vieworg[0] = pcl->simorg[0] - 14;
	else if (r_refdef.vieworg[0] > pcl->simorg[0] + 14)
		r_refdef.vieworg[0] = pcl->simorg[0] + 14;
	if (r_refdef.vieworg[1] < pcl->simorg[1] - 14)
		r_refdef.vieworg[1] = pcl->simorg[1] - 14;
	else if (r_refdef.vieworg[1] > pcl->simorg[1] + 14)
		r_refdef.vieworg[1] = pcl->simorg[1] + 14;
	if (r_refdef.vieworg[2] < pcl->simorg[2] - 22)
		r_refdef.vieworg[2] = pcl->simorg[2] - 22;
	else if (r_refdef.vieworg[2] > pcl->simorg[2] + 30)
		r_refdef.vieworg[2] = pcl->simorg[2] + 30;
}

/*
==============
V_AddIdle

Idle swaying
==============
*/
void V_AddIdle( int localClient )
{
	client_state_t* pcl = &cl[localClient];

	r_refdef.viewangles[ROLL] += view_idlescale * sinf(pcl->time * v_iroll_cycle.value) * v_iroll_level.value;
	r_refdef.viewangles[PITCH] += view_idlescale * sinf(pcl->time * v_ipitch_cycle.value) * v_ipitch_level.value;
	r_refdef.viewangles[YAW] += view_idlescale * sinf(pcl->time * v_iyaw_cycle.value) * v_iyaw_level.value;
}


/*
==============
V_CalcViewRoll

Roll is induced by movement and damage
==============
*/
void V_CalcViewRoll( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	cl_entity_t* view;
	float		side;

	if (cl_entities[localClient] && pcl->viewentity >= 0 && pcl->viewentity < pcl->num_entities)
	{
		view = &((cl_entity_t*)cl_entities[localClient])[pcl->viewentity];
		side = V_CalcRoll(view->angles, pcl->simvel, cl_rollangle.value, cl_rollspeed.value);
		r_refdef.viewangles[ROLL] += side;
	}

	if (v_dmg_time > 0)
	{
		r_refdef.viewangles[ROLL] += v_dmg_time / v_kicktime.value * v_dmg_roll;
		r_refdef.viewangles[PITCH] += v_dmg_time / v_kicktime.value * v_dmg_pitch;
		v_dmg_time -= host_frametime;
	}

	if (pcl->stats[STAT_HEALTH] <= 0 && pcl->viewheight != 0)
	{
		r_refdef.viewangles[ROLL] = 80;	// dead view angle
		return;
	}
}


/*
==================
V_CalcIntermissionRefdef

==================
*/
void V_CalcIntermissionRefdef( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	cl_entity_t* view;
	float		old;

// view is the weapon model
	view = &pcl->viewent;

	VectorCopy(pcl->simorg, r_refdef.vieworg);
	VectorCopy(pcl->simangles, r_refdef.viewangles);
	view->model = NULL;

// allways idle in intermission
	old = view_idlescale;
	view_idlescale = 1;
	V_AddIdle(localClient);
	view_idlescale = old;
}

float	oldz[MAX_LOCAL_CLIENTS];

/*
==================
V_CalcRefdef

==================
*/
void V_CalcRefdef( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	int				i;
	float			angles[3], camAngles[3];
	float			forward[3], right[3], up[3];
	float			bob;
	float			waterOffset;

	V_DriftPitch(localClient);

	bob = V_CalcBob(localClient);

// refresh position from simulated origin
	VectorCopy(pcl->simorg, r_refdef.vieworg);
	r_refdef.vieworg[2] += bob + pcl->viewheight;

	VectorCopy(pcl->viewangles, r_refdef.viewangles);

	V_CalcShake(localClient);
	V_ApplyShake(r_refdef.vieworg, r_refdef.viewangles, 1.0f, localClient);

	// never let view origin sit exactly on a node line, because a water plane can
	// dissapear when viewed with the eye exactly on it.
	// FIXME, we send origin at 1/128 now, change this?
	// the server protocol only specifies to 1/16 pixel, so add 1/32 in each axis

	r_refdef.vieworg[0] += 1.0f / 32;
	r_refdef.vieworg[1] += 1.0f / 32;
	r_refdef.vieworg[2] += 1.0f / 32;

	// Check for problems around water, move the viewer artificially if necessary
	// -- this prevents drawing errors in GL due to waves

	waterOffset = 0;
	if (pcl->waterlevel >= 2)
	{
		int		contents, waterDist, waterEntity;
		float	point[3];
		cl_entity_t* ent;

		waterDist = cl_waterdist.value;

		waterEntity = PM_WaterEntity(pcl->simorg, localClient);
		if (cl_entities[localClient] && waterEntity >= 0 && waterEntity < pcl->num_entities)
		{
			ent = &((cl_entity_t*)cl_entities[localClient])[waterEntity];
			if (ent->model)
				waterDist += (ent->scale * 16);	// Add in wave height
		}

		VectorCopy(r_refdef.vieworg, point);

		// eyes are above water, make sure we're above the waves
		if (pcl->waterlevel == 2)
		{
			point[2] -= waterDist;
			for (i = 0; i < waterDist; i++)
			{
				contents = PM_PointContents(point, localClient);
				if (contents > CONTENTS_WATER)
					break;
				point[2] += 1;
			}
			waterOffset = (point[2] + waterDist) - r_refdef.vieworg[2];
		}
		else
		{
			// eyes are under water.  Make sure we're far enough under
			point[2] += waterDist;

			for (i = 0; i < waterDist; i++)
			{
				contents = PM_PointContents(point, localClient);
				if (contents <= CONTENTS_WATER)
					break;
				point[2] -= 1;
			}
			waterOffset = (point[2] - waterDist) - r_refdef.vieworg[2];
		}
	}

	r_refdef.vieworg[2] += waterOffset;

	V_CalcViewRoll(localClient);
	V_AddIdle(localClient);

	// offsets
	VectorCopy(pcl->viewangles, angles);
	angles[ROLL] = pcl->simangles[ROLL];

	AngleVectors(angles, forward, right, up);

	for (i = 0; i < 3; i++)
		r_refdef.vieworg[i] += scr_ofsx.value * forward[i]
		+ scr_ofsy.value * right[i]
		+ scr_ofsz.value * up[i];

	if (cam_thirdperson)
	{
		float camForward[3], camRight[3], camUp[3];

		camAngles[0] = cam_ofs[0];
		camAngles[1] = cam_ofs[1];
		camAngles[ROLL] = 0;

		AngleVectors(camAngles, camForward, camRight, camUp);

		for (i = 0; i < 3; i++)
		{
			r_refdef.vieworg[i] += -cam_ofs[2] * camForward[i];
		}
	}

	// Give gun our viewangles
	VectorCopy(pcl->viewangles, pcl->viewent.angles);

	// set up gun position
	V_CalcGunAngle(localClient);

	// Use predicted origin as view origin.
	VectorCopy(pcl->simorg, pcl->viewent.origin);
	pcl->viewent.origin[2] += pcl->viewheight + waterOffset;

	// Let the viewmodel shake at about 10% of the amplitude
	V_ApplyShake(pcl->viewent.origin, pcl->viewent.angles, 0.9f, localClient);

	for (i = 0; i < 3; i++)
	{
		pcl->viewent.origin[i] += bob * 0.4f * forward[i];
	}
	pcl->viewent.origin[2] += bob;

	// throw in a little tilt.
	pcl->viewent.angles[YAW] -= bob * 0.5f;
	pcl->viewent.angles[ROLL] -= bob * 1;
	pcl->viewent.angles[PITCH] -= bob * 0.3f;

	// pushing the view origin down off of the same X/Z plane as the ent's origin will give the
	// gun a very nice 'shifting' effect when the player looks up/down. If there is a problem
	// with view model distortion, this may be a cause. (SJB).
	pcl->viewent.origin[2] -= 1;

	// fudge position around to keep amount of weapon visible
	// roughly equal with different FOV
	if (scr_viewsize.value == 110)
	{
		pcl->viewent.origin[2] += 1;
	}
	else if (scr_viewsize.value == 100)
	{
		pcl->viewent.origin[2] += 2;
	}
	else if (scr_viewsize.value == 90)
	{
		pcl->viewent.origin[2] += 1;
	}
	else if (scr_viewsize.value == 80)
	{
		pcl->viewent.origin[2] += 0.5f;
	}

	if (pcl->stats[STAT_WEAPON] >= 0 && pcl->stats[STAT_WEAPON] < MAX_MODELS)
		pcl->viewent.model = pcl->model_precache[pcl->stats[STAT_WEAPON]];
	else
		pcl->viewent.model = NULL;
	pcl->viewent.frame = 0;
	pcl->viewent.colormap = 0;
	pcl->viewent.index = pcl->playernum + 1;

// set up the refresh position
	VectorAdd(r_refdef.viewangles, pcl->punchangle, r_refdef.viewangles);

// smooth out stair step ups
	if (pcl->onground && (pcl->simorg[2] - oldz[localClient]) > 0)
	{
		float steptime;

		steptime = pcl->time - pcl->oldtime;
		if (steptime < 0)
//FIXME		I_Error ("steptime < 0");
			steptime = 0;

		oldz[localClient] += steptime * 80;
		if (oldz[localClient] > pcl->simorg[2])
			oldz[localClient] = pcl->simorg[2];
		if (pcl->simorg[2] - oldz[localClient] > 12)
			oldz[localClient] = pcl->simorg[2] - 12;
		r_refdef.vieworg[2] += oldz[localClient] - pcl->simorg[2];
		pcl->viewent.origin[2] += oldz[localClient] - pcl->simorg[2];
	}
	else
		oldz[localClient] = pcl->simorg[2];

	if (cam_thirdperson)
	{
		VectorCopy(camAngles, r_refdef.viewangles);
	}

	if (chase_active.value)
		Chase_Update();

	// override all previous settings if the viewent isn't the client
	if (cl_entities[localClient] && pcl->viewentity > pcl->maxclients &&
		pcl->viewentity < pcl->num_entities)
	{
		cl_entity_t* viewentity;

		viewentity = &((cl_entity_t*)cl_entities[localClient])[pcl->viewentity];
		VectorCopy(viewentity->origin, r_refdef.vieworg);
		VectorCopy(viewentity->angles, r_refdef.viewangles);
	}
}

refdef_t	oldrefdef[MAX_LOCAL_CLIENTS];

/*
==================
V_RenderView

The player's clipping box goes from (-16 -16 -24) to (16 16 32) from
the entity origin, so any view position inside that will be valid
==================
*/
void V_RenderView( int localClient )
{
	client_state_t* pcl = &cl[localClient];

	if (con_forcedup)
		return;

	if (cls[localClient].state != ca_active)
		return;

// don't allow cheats in multiplayer
	if (pcl->maxclients > 1)
	{
		Cvar_Set("scr_ofsx", "0");
		Cvar_Set("scr_ofsy", "0");
		Cvar_Set("scr_ofsz", "0");
	}

	if (pcl->intermission)
	{
		V_CalcIntermissionRefdef(localClient);
	}
	else if (!pcl->paused /* && (sv.maxclients > 1 || key_dest == key_game) */)
	{
		V_CalcRefdef(localClient);
		oldrefdef[localClient] = r_refdef;
	}
	else
	{
		r_refdef = oldrefdef[localClient];
	}

	R_PushDlights();

	if (lcd_x.value)
	{
		//
		// render two interleaved views
		//
		int		i;

		vid.rowbytes <<= 1;
		vid.aspect *= 0.5f;

		r_refdef.viewangles[YAW] -= lcd_yaw.value;
		for (i = 0; i < 3; i++)
			r_refdef.vieworg[i] -= right[i] * lcd_x.value;
		R_RenderView(localClient);

		vid.buffer += vid.rowbytes >> 1;

		R_PushDlights();

		r_refdef.viewangles[YAW] += lcd_yaw.value * 2;
		for (i = 0; i < 3; i++)
			r_refdef.vieworg[i] += 2 * right[i] * lcd_x.value;
		R_RenderView(localClient);

		vid.buffer -= vid.rowbytes >> 1;

		r_refdef.vrect.height <<= 1;

		vid.rowbytes >>= 1;
		vid.aspect *= 2;
	}
	else
	{
		R_RenderView(localClient);
	}
}

// Screen shake variables
typedef struct
{
	float time;
	float duration;
	float amplitude;
	float frequency;
	float nextShake;
	float offset[3];
	float angle;
	float appliedOffset[3];
	float appliedAngle;
} screenshake_t;

screenshake_t gVShake[MAX_LOCAL_CLIENTS];

/*
=================
V_CalcShake

Apply noise to the eye position.
UNDONE: Feedback a bit of this into the view model position.  It shakes too much
=================
*/
void V_CalcShake( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	screenshake_t* shake = &gVShake[localClient];
	float	frametime;
	int		i;
	float	fraction, freq;
	float	magnitude;

	if ((pcl->time > shake->time) ||
		shake->duration <= 0 ||
		shake->amplitude <= 0 ||
		shake->frequency <= 0)
	{
		if (shake->time != 0)
		{
			shake->time = 0;
			VectorClear(shake->appliedOffset);
			shake->appliedAngle = 0;
		}
		return;
	}

	frametime = pcl->time - pcl->oldtime;

	if (pcl->time > shake->nextShake)
	{
		// Higher frequency means we recalc the extents more often and perturb the display again
		shake->nextShake = pcl->time + (shake->duration / shake->frequency);

		// Compute random shake extents (the shake will settle down from this)
		for (i = 0; i < 3; i++)
		{
			shake->offset[i] = RandomFloat(-shake->amplitude, shake->amplitude);
		}

		shake->angle = RandomFloat(-shake->amplitude * 0.25f, shake->amplitude * 0.25f);

		magnitude = 0;
		for (i = 0; i < 3; i++)
		{
			magnitude += fabsf(shake->offset[i]);
		}

		magnitude = magnitude / (shake->amplitude * 3.0f) * 128.0f;
		Pad_QueueActuators(localClient, 0, (unsigned char)(int)magnitude, 0.05f);
	}

	// Ramp down amplitude over duration (fraction goes from 1 to 0 linearly with slope 1/duration)
	fraction = (pcl->time - shake->time) / shake->duration;

	// Ramp up frequency over duration
	if (fraction)
	{
		freq = (shake->frequency / fraction) * shake->frequency;
	}
	else
	{
		freq = 0;
	}

	// square fraction to approach zero more quickly
	fraction *= fraction;

	// Sine wave that slowly settles to zero
	fraction = fraction * sinf(pcl->time * freq);

	// Add to view origin
	for (i = 0; i < 3; i++)
	{
		shake->appliedOffset[i] = shake->offset[i] * fraction;
	}

	// Add to roll
	shake->appliedAngle = shake->angle * fraction;

	// Drop amplitude a bit, less for higher frequency shakes
	shake->amplitude -= shake->amplitude * (frametime / (shake->duration * shake->frequency));
}

/*
=================
V_ApplyShake

Apply the current screen shake to this origin/angles.  Factor is the amount to apply
This is so you can blend in part of the shake
=================
*/
void V_ApplyShake( float* origin, float* angles, float factor, int localClient )
{
	screenshake_t* shake = &gVShake[localClient];

	if (origin)
		VectorMA(origin, factor, shake->appliedOffset, origin);

	if (angles)
		angles[ROLL] += shake->appliedAngle * factor;
}

/*
=================
V_ScreenShake

Message hook to parse ScreenShake messages
=================
*/
int V_ScreenShake( int localClient, const char* pszName, int iSize, void* pbuf )
{
	ScreenShake message;
	screenshake_t* shake;
	float amplitude;

	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS || !pbuf || iSize != sizeof(message))
		return 0;

	memcpy(&message, pbuf, sizeof(message));

	shake = &gVShake[localClient];
	shake->duration = message.duration * (1.0f / 4096.0f);
	shake->time = shake->duration + cl[localClient].time;

	amplitude = message.amplitude * (1.0f / 4096.0f);

	// Don't overwrite larger existing shake unless we are told to
	if (shake->amplitude < amplitude)
		shake->amplitude = amplitude;

	shake->nextShake = 0; // apply immediately
	shake->frequency = message.frequency * (1.0f / 256.0f);

	return 1;
}

/*
=================
V_ScreenFade

Message hook to parse ScreenFade messages
=================
*/
int V_ScreenFade( int localClient, const char* pszName, int iSize, void* pbuf )
{
	ScreenFade message;
	screenfade_t* sf;

	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS || !pbuf || iSize != sizeof(message))
		return 0;

	memcpy(&message, pbuf, sizeof(message));

	sf = &cl_screenfade[localClient];
	sf->fadeEnd = message.duration * (1.0f / 4096.0f);
	sf->fadeReset = message.holdTime * (1.0f / 4096.0f);

	sf->fader = message.r;
	sf->fadeg = message.g;
	sf->fadeb = message.b;
	sf->fadealpha = message.a;

	sf->fadeFlags = message.fadeFlags;
	sf->fadeSpeed = 0;

	// Calc fade speed
	if (message.duration)
	{
		// Fade out (reversed fade in)
		if (message.fadeFlags & FFADE_OUT)
		{
			if (sf->fadeEnd)
			{
				sf->fadeSpeed = -(sf->fadealpha / sf->fadeEnd);
			}

			sf->fadeEnd += cl[localClient].time;
			sf->fadeReset += sf->fadeEnd;
		}
		else
		{
			if (sf->fadeEnd)
			{
				sf->fadeSpeed = sf->fadealpha / sf->fadeEnd;
			}

			sf->fadeReset += cl[localClient].time;
			sf->fadeEnd += sf->fadeReset;
		}
	}

	return 1;
}

/*
=============
V_FadeAlpha

Compute the overall color & alpha of the fades
=============
*/
int V_FadeAlpha( int localClient )
{
	screenfade_t* sf = &cl_screenfade[localClient];
	float time = cl[localClient].time;
	float alpha;

	if (sf->fadeFlags & FFADE_STAYOUT)
		sf->fadeEnd = time + 0.1f;

	if (sf->fadeReset < time && sf->fadeEnd < time)
		return 0;

	alpha = (sf->fadeEnd - time) * sf->fadeSpeed;

	if (sf->fadeFlags & FFADE_OUT)
		alpha += sf->fadealpha;

	// clamp it
	if (alpha > sf->fadealpha)
		alpha = sf->fadealpha;
	else if (alpha < 0)
		alpha = 0;

	return (int)alpha;
}

//============================================================================

/*
=============
V_Init
=============
*/
void V_Init( void )
{
	Cmd_AddCommand("centerview", V_CenterView_f);
	Cmd_AddCommand("brightness", V_Brightness_f);
	Cmd_AddCommand("gamma", V_Gamma_f);

	Cvar_RegisterVariable(&lcd_x);
	Cvar_RegisterVariable(&lcd_yaw);

	Cvar_RegisterVariable(&v_centermove);
	Cvar_RegisterVariable(&v_centerspeed);

	Cvar_RegisterVariable(&v_dark);
	Cvar_RegisterVariable(&crosshair);
	Cvar_RegisterVariable(&scr_ofsx);
	Cvar_RegisterVariable(&scr_ofsy);
	Cvar_RegisterVariable(&scr_ofsz);
	Cvar_RegisterVariable(&cl_rollspeed);
	Cvar_RegisterVariable(&cl_rollangle);

	Cvar_RegisterVariable(&cl_bob);
	Cvar_RegisterVariable(&cl_bobcycle);
	Cvar_RegisterVariable(&cl_bobup);
	Cvar_RegisterVariable(&cl_waterdist);

	Cvar_RegisterVariable(&v_kicktime);
	Cvar_RegisterVariable(&v_kickroll);
	Cvar_RegisterVariable(&v_kickpitch);

	BuildGammaTable(2.5f);

	Cvar_RegisterVariable(&v_gamma);
	Cvar_RegisterVariable(&v_brightness);
	Cvar_RegisterVariable(&v_lightgamma);
	Cvar_RegisterVariable(&v_texgamma);
	Cvar_RegisterVariable(&v_lambert);
	Cvar_RegisterVariable(&v_direct);
}

/*
=================
V_InitLevel

Initialize sceen fade/shake data
=================
*/
void V_InitLevel( int localClient )
{
	screenfade_t* sf = &cl_screenfade[localClient];

	memset(&gVShake[localClient], 0, sizeof(gVShake[localClient]));
	memset(sf, 0, sizeof(*sf));

	if (v_dark.value)
	{
		sf->fadealpha = 255;
		sf->fadeSpeed = 51.0f;
		sf->fadeReset = cl[localClient].time + 5.0f;
		sf->fadeEnd = sf->fadeReset + 5.0f;

		if (host_numclients < 2 || localClient == 1)
			v_dark.value = 0;
	}
}
