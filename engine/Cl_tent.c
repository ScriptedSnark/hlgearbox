// cl_tent.c -- client side temporary entities

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "wrect.h"
#include "cl_tent.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "decal.h"
#include "host.h"
#include "mathlib.h"
#include "pmove.h"
#include "pr_cmds.h"
#include "render.h"
#include "r_part.h"
#include "r_trans.h"
#include "server.h"
#include "sound.h"
#include "sys.h"
#include "usermsg.h"
#include "world.h"

#include "cdll_int.h"
#include "tmessage.h"

#ifndef min
#define min(a, b)	(((a) < (b)) ? (a) : (b))
#endif

#define TENTPRIORITY_LOW	0
#define TENTPRIORITY_HIGH	1


#define SPR_VP_PARALLEL				0
#define SPR_VP_PARALLEL_UPRIGHT		1
#define SPR_ORIENTED				2
#define SPR_VP_PARALLEL_ORIENTED	3
#define SPR_FACING_UPRIGHT			4

TEMPENTITY gTempEnts[MAX_LOCAL_CLIENTS][MAX_TEMP_ENTITIES], * gpTempEntFree[MAX_LOCAL_CLIENTS], * gpTempEntActive[MAX_LOCAL_CLIENTS];
int gNumTempGibs[MAX_LOCAL_CLIENTS];

extern unsigned short* host_basepal;

dlight_t* CL_AllocElight( int key );
mnode_t* PVSNode( mnode_t* node, const float* emins, const float* emaxs, int localClient );

sfx_t* cl_sfx_ric1;
sfx_t* cl_sfx_ric2;
sfx_t* cl_sfx_ric3;
sfx_t* cl_sfx_ric4;
sfx_t* cl_sfx_ric5;
sfx_t* cl_sfx_r_exp1;
sfx_t* cl_sfx_r_exp2;
sfx_t* cl_sfx_r_exp3;
sfx_t* cl_sfx_pl_shell1;
sfx_t* cl_sfx_pl_shell2;
sfx_t* cl_sfx_pl_shell3;

sfx_t* cl_sfx_sshell1;
sfx_t* cl_sfx_sshell2;
sfx_t* cl_sfx_sshell3;

sfx_t* cl_sfx_wood1;
sfx_t* cl_sfx_wood2;
sfx_t* cl_sfx_wood3;

sfx_t* cl_sfx_metal1;
sfx_t* cl_sfx_metal2;
sfx_t* cl_sfx_metal3;

sfx_t* cl_sfx_glass1;
sfx_t* cl_sfx_glass2;
sfx_t* cl_sfx_glass3;

sfx_t* cl_sfx_concrete1;
sfx_t* cl_sfx_concrete2;
sfx_t* cl_sfx_concrete3;

sfx_t* cl_sfx_flesh1;
sfx_t* cl_sfx_flesh2;
sfx_t* cl_sfx_flesh3;
sfx_t* cl_sfx_flesh4;
sfx_t* cl_sfx_flesh5;
sfx_t* cl_sfx_flesh6;

sfx_t* cl_sfx_geiger1;
sfx_t* cl_sfx_geiger2;
sfx_t* cl_sfx_geiger3;
sfx_t* cl_sfx_geiger4;
sfx_t* cl_sfx_geiger5;
sfx_t* cl_sfx_geiger6;


model_t* cl_sprite_white;
model_t* cl_sprite_dot;
model_t* cl_sprite_lightning;
model_t* cl_sprite_glow;

// Muzzle flash sprites
model_t* cl_sprite_muzzleflash[3];
model_t* cl_sprite_ricochet;

model_t* cl_sprite_shell;

// Tracers
cvar_t tracerSpeed = { "tracerspeed", "6000" };
cvar_t tracerOffset = { "traceroffset", "30" };
cvar_t tracerLength = { "tracerlength", "0.8" };
cvar_t tracerRed = { "tracerred", "0.8" };
cvar_t tracerGreen = { "tracergreen", "0.8" };
cvar_t tracerBlue = { "tracerblue", "0.4" };
cvar_t tracerAlpha = { "traceralpha", "0.5" };

cvar_t egon_amplitude = { "egon_amplitude", "0.0" };

/*
=================
CL_TentModel

Force precache of a model used by temporary entities
=================
*/
model_t* CL_TentModel( char* name )
{
	model_t* pModel;

	pModel = Mod_ForName(name, TRUE);

	Mod_MarkClient(pModel);
	return pModel;
}

/*
=================
CL_InitTEnts

Initialize TE system
=================
*/
void CL_InitTEnts( int localClient )
{
	if (localClient != 0)
	{
		CL_TempEntInit(localClient);
		return;
	}

	Cvar_RegisterVariable(&tracerSpeed);
	Cvar_RegisterVariable(&tracerOffset);
	Cvar_RegisterVariable(&tracerLength);
	Cvar_RegisterVariable(&tracerRed);
	Cvar_RegisterVariable(&tracerGreen);
	Cvar_RegisterVariable(&tracerBlue);
	Cvar_RegisterVariable(&tracerAlpha);

	cl_sfx_ric1 = S_PrecacheSound("weapons/ric1.wav");
	cl_sfx_ric2 = S_PrecacheSound("weapons/ric2.wav");
	cl_sfx_ric3 = S_PrecacheSound("weapons/ric3.wav");
	cl_sfx_ric4 = S_PrecacheSound("weapons/ric4.wav");
	cl_sfx_ric5 = S_PrecacheSound("weapons/ric5.wav");

	cl_sfx_r_exp1 = S_PrecacheSound("weapons/explode3.wav");
	cl_sfx_r_exp2 = S_PrecacheSound("weapons/explode4.wav");
	cl_sfx_r_exp3 = S_PrecacheSound("weapons/explode5.wav");

	cl_sfx_pl_shell1 = S_PrecacheSound("player/pl_shell1.wav");
	cl_sfx_pl_shell2 = S_PrecacheSound("player/pl_shell2.wav");
	cl_sfx_pl_shell3 = S_PrecacheSound("player/pl_shell3.wav");

	cl_sfx_sshell1 = S_PrecacheSound("weapons/sshell1.wav");
	cl_sfx_sshell2 = S_PrecacheSound("weapons/sshell2.wav");
	cl_sfx_sshell3 = S_PrecacheSound("weapons/sshell3.wav");

	cl_sfx_wood1 = S_PrecacheSound("debris/wood1.wav");
	cl_sfx_wood2 = S_PrecacheSound("debris/wood2.wav");
	cl_sfx_wood3 = S_PrecacheSound("debris/wood3.wav");

	cl_sfx_metal1 = S_PrecacheSound("debris/metal1.wav");
	cl_sfx_metal2 = S_PrecacheSound("debris/metal2.wav");
	cl_sfx_metal3 = S_PrecacheSound("debris/metal3.wav");

	cl_sfx_glass1 = S_PrecacheSound("debris/glass1.wav");
	cl_sfx_glass2 = S_PrecacheSound("debris/glass2.wav");
	cl_sfx_glass3 = S_PrecacheSound("debris/glass3.wav");

	cl_sfx_concrete1 = S_PrecacheSound("debris/concrete1.wav");
	cl_sfx_concrete2 = S_PrecacheSound("debris/concrete2.wav");
	cl_sfx_concrete3 = S_PrecacheSound("debris/concrete3.wav");

	cl_sfx_flesh1 = S_PrecacheSound("debris/flesh1.wav");
	cl_sfx_flesh2 = S_PrecacheSound("debris/flesh2.wav");
	cl_sfx_flesh3 = S_PrecacheSound("debris/flesh3.wav");
	cl_sfx_flesh4 = S_PrecacheSound("debris/flesh5.wav");
	cl_sfx_flesh5 = S_PrecacheSound("debris/flesh6.wav");
	cl_sfx_flesh6 = S_PrecacheSound("debris/flesh7.wav");

	cl_sfx_geiger1 = S_PrecacheSound("player/geiger1.wav");
	cl_sfx_geiger2 = S_PrecacheSound("player/geiger2.wav");
	cl_sfx_geiger3 = S_PrecacheSound("player/geiger3.wav");
	cl_sfx_geiger4 = S_PrecacheSound("player/geiger4.wav");
	cl_sfx_geiger5 = S_PrecacheSound("player/geiger5.wav");
	cl_sfx_geiger6 = S_PrecacheSound("player/geiger6.wav");

	cl_sprite_dot = CL_TentModel("sprites/dot.spz");
	cl_sprite_lightning = CL_TentModel("sprites/lgtning.spz");
	cl_sprite_white = CL_TentModel("sprites/white.spz");
	cl_sprite_glow = CL_TentModel("sprites/animglow01.spz");

	cl_sprite_muzzleflash[0] = CL_TentModel("sprites/muzzleflash1.spz");
	cl_sprite_muzzleflash[1] = CL_TentModel("sprites/muzzleflash2.spz");
	cl_sprite_muzzleflash[2] = CL_TentModel("sprites/muzzleflash3.spz");

	cl_sprite_ricochet = CL_TentModel("sprites/richo1.spz");

	cl_sprite_shell = CL_TentModel("sprites/shellchr.spz");

	CL_TempEntInit(localClient);
}

/*
=================
R_RicochetSound

Play random ricochet sound
=================
*/
void R_RicochetSound( float* pos, int localClient )
{
	switch (RandomLong(0, 4))
	{
	case 0:
		S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_ric1, pos, VOL_NORM, 1.0f, 0, PITCH_NORM, localClient);
		break;
	case 1:
		S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_ric2, pos, VOL_NORM, 1.0f, 0, PITCH_NORM, localClient);
		break;
	case 2:
		S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_ric3, pos, VOL_NORM, 1.0f, 0, PITCH_NORM, localClient);
		break;
	case 3:
		S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_ric4, pos, VOL_NORM, 1.0f, 0, PITCH_NORM, localClient);
		break;
	case 4:
		S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_ric5, pos, VOL_NORM, 1.0f, 0, PITCH_NORM, localClient);
		break;
	}
}

/*
===============
R_TracerEffect

===============
*/
void R_TracerEffect( float* start, float* end, int localClient )
{
	vec3_t	temp, vel;
	float	len;

	if (tracerSpeed.value <= 0)
		tracerSpeed.value = 3;

	VectorSubtract(end, start, temp);
	len = Length(temp);

	VectorScale(temp, 1.0f / len, temp);
	VectorScale(temp, RandomLong(-10, 9) + tracerOffset.value, vel);
	VectorAdd(start, vel, start);
	VectorScale(temp, tracerSpeed.value, vel);

	R_TracerParticles(start, vel, len / tracerSpeed.value, localClient);
}

/*
===============
R_FizzEffect

Create a fizz effect
===============
*/
void R_FizzEffect( cl_entity_t* pent, int modelIndex, int density, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* model;
	int				i, width, depth, count, frameCount;
	float			maxHeight, speed, xspeed, yspeed, zspeed;
	vec3_t			origin;

	if (!pent->model || !modelIndex)
		return;

	model = cl[localClient].model_precache[modelIndex];
	if (!model)
		return;

	count = density + 1;

	maxHeight = pent->model->maxs[2] - pent->model->mins[2];
	width = pent->model->maxs[0] - pent->model->mins[0];
	depth = pent->model->maxs[1] - pent->model->mins[1];
	speed = (float)pent->rendercolor.r * 256.0f + (float)pent->rendercolor.g;
	if (pent->rendercolor.b)
		speed = -speed;

	xspeed = cosf(pent->angles[YAW] * (float)M_PI / 180) * speed;
	yspeed = sinf(pent->angles[YAW] * (float)M_PI / 180) * speed;

	frameCount = ModelFrameCount(model);

	for (i = 0; i < count; i++)
	{
		origin[0] = pent->model->mins[0] + RandomLong(0, width - 1);
		origin[1] = pent->model->mins[1] + RandomLong(0, depth - 1);
		origin[2] = pent->model->mins[2];
		pTemp = CL_TempEntAlloc(origin, model, localClient);
		if (!pTemp)
			return;

		pTemp->flags |= FTENT_SINEWAVE;

		pTemp->x = origin[0];
		pTemp->y = origin[1];

		zspeed = RandomLong(80, 140);
		ENT_BASELINE(&pTemp->entity)->origin[0] = xspeed;
		ENT_BASELINE(&pTemp->entity)->origin[1] = yspeed;
		ENT_BASELINE(&pTemp->entity)->origin[2] = zspeed;
		pTemp->die = cl[localClient].time + (maxHeight / zspeed) - 0.1f;
		pTemp->entity.frame = RandomLong(0, frameCount - 1);
		// Set sprite scale
		pTemp->entity.scale = 1.0f / RandomFloat(2, 5);
		pTemp->entity.rendermode = kRenderTransAlpha;
		pTemp->entity.renderamt = 255;
	}
}

/*
===============
R_Bubbles

Create bubbles
===============
*/
void R_Bubbles( float* mins, float* maxs, float height, int modelIndex, int count, float speed, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* model;
	int					i, frameCount;
	float				angle;
	vec3_t				origin;

	if (!modelIndex)
		return;

	model = cl[localClient].model_precache[modelIndex];
	if (!model)
		return;

	frameCount = ModelFrameCount(model);

	for (i = 0; i < count; i++)
	{
		origin[0] = RandomLong(mins[0], maxs[0]);
		origin[1] = RandomLong(mins[1], maxs[1]);
		origin[2] = RandomLong(mins[2], maxs[2]);
		pTemp = CL_TempEntAlloc(origin, model, localClient);
		if (!pTemp)
			return;

		pTemp->flags |= FTENT_SINEWAVE;

		pTemp->x = origin[0];
		pTemp->y = origin[1];

		angle = RandomLong(-3, 3);

		ENT_BASELINE(&pTemp->entity)->origin[0] = cosf(angle) * speed;
		ENT_BASELINE(&pTemp->entity)->origin[1] = sinf(angle) * speed;
		ENT_BASELINE(&pTemp->entity)->origin[2] = RandomLong(80, 140);
		pTemp->die = cl[localClient].time + ((height - (origin[2] - mins[2])) / ENT_BASELINE(&pTemp->entity)->origin[2]) - 0.1f;
		pTemp->entity.frame = RandomLong(0, frameCount - 1);

		// Set sprite scale
		pTemp->entity.scale = 1.0f / RandomFloat(2, 5);
		pTemp->entity.rendermode = kRenderTransAlpha;
		pTemp->entity.renderamt = 255;
	}
}

/*
===============
R_BubbleTrail

Create bubble trail
===============
*/
void R_BubbleTrail( float* start, float* end, float height, int modelIndex, int count, float speed, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* model;
	int					i, frameCount;
	float				dist, angle, zspeed;
	vec3_t				origin;

	if (!modelIndex)
		return;

	model = cl[localClient].model_precache[modelIndex];
	if (!model)
		return;

	frameCount = ModelFrameCount(model);

	for (i = 0; i < count; i++)
	{
		dist = RandomFloat(0, 1.0f);
		origin[0] = start[0] + dist * (end[0] - start[0]);
		origin[1] = start[1] + dist * (end[1] - start[1]);
		origin[2] = start[2] + dist * (end[2] - start[2]);
		pTemp = CL_TempEntAlloc(origin, model, localClient);
		if (!pTemp)
			return;

		pTemp->flags |= FTENT_SINEWAVE;

		pTemp->x = origin[0];
		pTemp->y = origin[1];
		angle = RandomLong(-3, 3);

		zspeed = RandomLong(80, 140);
		ENT_BASELINE(&pTemp->entity)->origin[0] = speed * cosf(angle);
		ENT_BASELINE(&pTemp->entity)->origin[1] = speed * sinf(angle);
		ENT_BASELINE(&pTemp->entity)->origin[2] = zspeed;
		pTemp->die = cl[localClient].time + ((height - (origin[2] - start[2])) / zspeed) - 0.1f;
		pTemp->entity.frame = RandomLong(0, frameCount - 1);

		// Set sprite scale
		pTemp->entity.scale = 1.0f / RandomFloat(2, 5);
		pTemp->entity.rendermode = kRenderTransAlpha;
		pTemp->entity.renderamt = 255;
	}
}

/*
===============
R_Projectile
===============
*/
void R_Projectile( float* origin, float* velocity, int modelIndex, int life, int owner, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* pModel;
	int				frameCount;
	vec3_t			dir;

	pModel = cl[localClient].model_precache[modelIndex];
	if (!pModel)
		return;

	pTemp = CL_TempEntAllocHigh(origin, pModel, localClient);
	if (!pTemp)
	{
		Con_Printf("Couldn't allocate temp ent in R_Projectile!\n");
		return;
	}

	if (owner < 0 || owner > cl[localClient].maxclients)
	{
		Con_Printf("Bad ent in R_Projectile!\n");
		return;
	}

	VectorCopy(velocity, ENT_BASELINE(&pTemp->entity)->origin);

	if (pModel->type == mod_sprite)
	{
		pTemp->flags |= FTENT_SPRANIMATE;

		frameCount = ModelFrameCount(pModel);
		pTemp->frameMax = frameCount;

		if (frameCount < 10)
		{
			pTemp->flags |= FTENT_SPRANIMATELOOP;
			pTemp->entity.framerate = 10;
		}
		else
		{
			pTemp->entity.framerate = frameCount / life;
		}
	}
	else
	{
		pTemp->frameMax = 0;
		VectorCopy(velocity, dir);
		VectorNormalize(dir);
		VectorAngles(dir, pTemp->entity.angles);
	}

	pTemp->flags |= FTENT_COLLIDEALL | FTENT_PERSIST | FTENT_COLLIDEKILL;
	pTemp->die = cl[localClient].time + life;

	pTemp->entity.rendermode = kRenderNormal;
	pTemp->entity.renderfx = kRenderFxNone;
	pTemp->entity.renderamt = 255;
	ENT_BASELINE(&pTemp->entity)->renderamt = 255;
	pTemp->entity.rendercolor.r = 255;
	pTemp->entity.rendercolor.g = 255;
	pTemp->entity.rendercolor.b = 255;
	pTemp->entity.scale = 1.0f;
	pTemp->entity.frame = 0;
	pTemp->entity.body = 0;

	pTemp->clientIndex = owner;
}

/*
===============
R_Sprite_Trail

Line of moving glow sprites with gravity, fadeout, and collisions
===============
*/
void R_Sprite_Trail( int type, float* start, float* end, int modelIndex, int count, float life, float size, float amplitude, int renderamt, float speed, int localClient )
{
	TEMPENTITY* ptemp;
	model_t* model;
	int				i, frameCount;
	vec3_t			delta, pos, dir;

	model = cl[localClient].model_precache[modelIndex];
	if (!model)
		return;

	frameCount = ModelFrameCount(model);

	VectorSubtract(end, start, delta);
	VectorCopy(delta, dir);
	VectorNormalize(dir);

	amplitude /= 256.0f;

	for (i = 0; i < count; i++)
	{
		// Be careful of divide by 0 when using 'count' here...
		if (i == 0)
		{
			VectorMA(start, 0, delta, pos);
		}
		else
		{
			float scale = (float)i / ((float)count - 1.0f);

			VectorMA(start, scale, delta, pos);
		}

		ptemp = CL_TempEntAlloc(pos, model, localClient);
		if (!ptemp)
			return;

		ptemp->flags |= (FTENT_COLLIDEWORLD | FTENT_SPRCYCLE | FTENT_FADEOUT | FTENT_SLOWGRAVITY);

		VectorScale(dir, speed, ENT_BASELINE(&ptemp->entity)->origin);

		ENT_BASELINE(&ptemp->entity)->origin[0] += RandomLong(-127, 128) * amplitude;
		ENT_BASELINE(&ptemp->entity)->origin[1] += RandomLong(-127, 128) * amplitude;
		ENT_BASELINE(&ptemp->entity)->origin[2] += RandomLong(-127, 128) * amplitude;

		ptemp->entity.rendermode = kRenderTransAdd;
		ptemp->entity.renderfx = kRenderFxNoDissipation;
		ptemp->entity.renderamt = renderamt;
		ENT_BASELINE(&ptemp->entity)->renderamt = renderamt;
		ptemp->entity.scale = size;

		ptemp->entity.frame = RandomLong(0, frameCount - 1);
		ptemp->frameMax = frameCount;
		ptemp->die = cl[localClient].time + life + RandomFloat(0, 4);

		ptemp->entity.rendercolor.r = 255;
		ptemp->entity.rendercolor.g = 255;
		ptemp->entity.rendercolor.b = 255;
	}
}

/*
===============
R_TempSphereModel

Spherical shower of models, picks from set
===============
*/
void R_TempSphereModel( float* pos, float speed, float life, int count, int modelIndex, int localClient )
{
	int					i, frameCount;
	TEMPENTITY* pTemp;
	model_t* model;

	if (!modelIndex)
		return;

	model = cl[localClient].model_precache[modelIndex];
	if (!model)
		return;

	frameCount = ModelFrameCount(model);

	// Create temporary models
	for (i = 0; i < count; i++)
	{
		pTemp = CL_TempEntAlloc(pos, model, localClient);
		if (!pTemp)
			return;

		pTemp->entity.body = RandomLong(0, frameCount - 1);

		if (RandomLong(0, 255) < 10)
			pTemp->flags |= FTENT_SLOWGRAVITY;
		else
			pTemp->flags |= FTENT_GRAVITY;

		if (RandomLong(0, 255) < 220)
		{
			pTemp->flags |= FTENT_ROTATE;
			ENT_BASELINE(&pTemp->entity)->angles[0] = RandomFloat(-256, -255);
			ENT_BASELINE(&pTemp->entity)->angles[1] = RandomFloat(-256, -255);
			ENT_BASELINE(&pTemp->entity)->angles[2] = RandomFloat(-256, -255);
		}

		if (RandomLong(0, 255) < 100)
		{
			pTemp->flags |= FTENT_SMOKETRAIL;
		}

		pTemp->flags |= FTENT_FLICKER | FTENT_COLLIDEWORLD;

		pTemp->entity.effects = i & 0x1F;
		pTemp->entity.rendermode = kRenderNormal;

		ENT_BASELINE(&pTemp->entity)->origin[0] = RandomFloat(-1, 1);
		ENT_BASELINE(&pTemp->entity)->origin[1] = RandomFloat(-1, 1);
		ENT_BASELINE(&pTemp->entity)->origin[2] = RandomFloat(-1, 1);

		VectorNormalize(ENT_BASELINE(&pTemp->entity)->origin);
		VectorScale(ENT_BASELINE(&pTemp->entity)->origin, speed, ENT_BASELINE(&pTemp->entity)->origin);

		pTemp->die = cl[localClient].time + life;
	}
}

#define SHARD_VOLUME 12.0f	// on shard ever n^3 units

/*
===============
R_BreakModel

Create model shattering shards
===============
*/
void R_BreakModel( float* pos, float* size, float* dir, float random, float life, int count, int modelIndex, char flags, int localClient )
{
	int					i, frameCount;
	TEMPENTITY* pTemp;
	model_t* pModel;
	char				type;

	if (!modelIndex)
		return;

	type = flags & BREAK_TYPEMASK;

	pModel = cl[localClient].model_precache[modelIndex];
	if (!pModel)
		return;

	frameCount = ModelFrameCount(pModel);

	if (count == 0)
		// assume surface (not volume)
		count = (size[0] * size[1] + size[1] * size[2] + size[2] * size[0]) / (3 * SHARD_VOLUME * SHARD_VOLUME);

	if (host_numclients >= 2)
	{
		if (count > 10)
			count = 10;
		if (gNumTempGibs[localClient] + count >= 25)
			count = 2;
	}
	else
	{
		if (count > 25)
			count = 25;
		if (gNumTempGibs[localClient] + count >= 50)
			count = 5;
	}

	for (i = 0; i < count; i++)
	{
		vec3_t vecSpot;

		// fill up the box with stuff

		vecSpot[0] = pos[0] + RandomFloat(-0.5f, 0.5f) * size[0];
		vecSpot[1] = pos[1] + RandomFloat(-0.5f, 0.5f) * size[1];
		vecSpot[2] = pos[2] + RandomFloat(-0.5f, 0.5f) * size[2];

		pTemp = CL_TempEntAlloc(vecSpot, pModel, localClient);
		if (!pTemp)
			break;

		// keep track of break_type, so we know how to play sound on collision
		pTemp->hitSound = type;

		if (pModel->type == mod_sprite)
			pTemp->entity.frame = RandomLong(0, frameCount - 1);
		else if (pModel->type == mod_studio)
			pTemp->entity.body = RandomLong(0, frameCount - 1);

		pTemp->flags |= FTENT_COLLIDEWORLD | FTENT_FADEOUT | FTENT_SLOWGRAVITY;

		if (RandomLong(0, 255) < 200)
		{
			pTemp->flags |= FTENT_ROTATE;
			ENT_BASELINE(&pTemp->entity)->angles[0] = RandomFloat(-256, 255);
			ENT_BASELINE(&pTemp->entity)->angles[1] = RandomFloat(-256, 255);
			ENT_BASELINE(&pTemp->entity)->angles[2] = RandomFloat(-256, 255);
		}

		if ((RandomLong(0, 255) < 100) && (flags & BREAK_SMOKE))
			pTemp->flags |= FTENT_SMOKETRAIL;

		if ((type == BREAK_GLASS) || (flags & BREAK_TRANS))
		{
			pTemp->entity.rendermode = kRenderTransTexture;
			pTemp->entity.renderamt = 128;
			ENT_BASELINE(&pTemp->entity)->renderamt = 128;
		}
		else
		{
			pTemp->entity.rendermode = kRenderNormal;
			pTemp->entity.renderamt = 255;
			ENT_BASELINE(&pTemp->entity)->renderamt = 255;		// Set this for fadeout
		}

		ENT_BASELINE(&pTemp->entity)->origin[0] = dir[0] + RandomFloat(-random, random);
		ENT_BASELINE(&pTemp->entity)->origin[1] = dir[1] + RandomFloat(-random, random);
		ENT_BASELINE(&pTemp->entity)->origin[2] = dir[2] + RandomFloat(0, random);

		pTemp->die = cl[localClient].time + life + RandomFloat(0, 1);	// Add an extra 0-1 secs of life

		pTemp->flags |= FTENT_GIB;
		gNumTempGibs[localClient]++;
	}
}

/*
=================
R_TempModel

Create some simple physically simulated models
=================
*/
TEMPENTITY* R_TempModel( float* pos, float* dir, float* angles, float life, int modelIndex, int soundtype, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* model;
	int			frameCount;

	if (!modelIndex)
		return NULL;

	model = cl[localClient].model_precache[modelIndex];
	if (!model)
	{
		Con_Printf("No model %d!\n", modelIndex);
		return NULL;
	}

	frameCount = ModelFrameCount(model);

	pTemp = CL_TempEntAlloc(pos, model, localClient);
	if (!pTemp)
		return NULL;

	VectorCopy(angles, pTemp->entity.angles);

	pTemp->frameMax = frameCount;
	pTemp->flags |= (FTENT_COLLIDEWORLD | FTENT_GRAVITY);

	// keep track of shell type
	switch (soundtype)
	{
	case TE_BOUNCE_NULL:
		pTemp->hitSound = 0;
		break;
	case TE_BOUNCE_SHELL:
		pTemp->hitSound = BOUNCE_SHELL;
		ENT_BASELINE(&pTemp->entity)->angles[0] = RandomFloat(-512, 511);
		ENT_BASELINE(&pTemp->entity)->angles[1] = RandomFloat(-256, 255);
		ENT_BASELINE(&pTemp->entity)->angles[2] = RandomFloat(-256, 255);
		pTemp->flags |= FTENT_ROTATE;
		break;
	case TE_BOUNCE_SHOTSHELL:
		pTemp->hitSound = BOUNCE_SHOTSHELL;
		ENT_BASELINE(&pTemp->entity)->angles[0] = RandomFloat(-512, 511);
		ENT_BASELINE(&pTemp->entity)->angles[1] = RandomFloat(-256, 255);
		ENT_BASELINE(&pTemp->entity)->angles[2] = RandomFloat(-256, 255);
		pTemp->flags |= (FTENT_ROTATE | FTENT_SLOWGRAVITY);
		break;
	}

	VectorCopy(dir, ENT_BASELINE(&pTemp->entity)->origin);

	pTemp->die = cl[localClient].time + life;

	// is the model a sprite?
	if (model->type == mod_sprite)
	{
		pTemp->entity.frame = RandomLong(0, frameCount - 1);
	}
	else
	{
		pTemp->entity.body = RandomLong(0, frameCount - 1);
	}

	return pTemp;
}

/*
====================
R_TempSprite

Create sprite TE
====================
*/
TEMPENTITY* R_TempSprite( float* pos, float* dir, float scale, int modelIndex, int rendermode, int renderfx, float a, float life, int flags, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* model;
	int					frameCount;

	if (!modelIndex)
		return NULL;

	model = cl[localClient].model_precache[modelIndex];
	if (!model)
	{
		Con_Printf("No model %d!\n", modelIndex);
		return NULL;
	}

	frameCount = ModelFrameCount(model);

	pTemp = CL_TempEntAlloc(pos, model, localClient);
	if (!pTemp)
		return NULL;

	pTemp->frameMax = frameCount;
	pTemp->entity.framerate = 10;
	pTemp->entity.rendermode = rendermode;
	pTemp->entity.renderfx = renderfx;
	pTemp->entity.scale = scale;
	ENT_BASELINE(&pTemp->entity)->renderamt = a * 255;
	pTemp->entity.rendercolor.r = 255;
	pTemp->entity.rendercolor.g = 255;
	pTemp->entity.rendercolor.b = 255;
	pTemp->entity.renderamt = a * 255;

	pTemp->flags |= flags;

	VectorCopy(dir, ENT_BASELINE(&pTemp->entity)->origin);
	VectorCopy(pos, pTemp->entity.origin);
	if (life)
		pTemp->die = cl[localClient].time + life;
	else
		pTemp->die = cl[localClient].time + (frameCount * 0.1f) + 1;

	pTemp->entity.frame = 0;
	return pTemp;
}

/*
===============
R_Sprite_Spray

Spray sprite
===============
*/
void R_Sprite_Spray( float* pos, float* dir, int modelIndex, int count, int speed, int iRand, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* pModel;
	float				noise;
	float				znoise;
	int					frameCount;
	int					i;

	noise = (float)iRand / 100;

	// more vertical displacement
	znoise = noise * 1.5f;

	if (znoise > 1)
	{
		znoise = 1;
	}

	pModel = cl[localClient].model_precache[modelIndex];
	if (!pModel)
	{
		Con_Printf("No model %d!\n", modelIndex);
		return;
	}

	frameCount = ModelFrameCount(pModel) - 1;

	for (i = 0; i < count; i++)
	{
		pTemp = CL_TempEntAlloc(pos, pModel, localClient);
		if (!pTemp)
			return;

		pTemp->entity.rendermode = kRenderTransAlpha;
		pTemp->entity.renderamt = 255;
		ENT_BASELINE(&pTemp->entity)->renderamt = 255;
		pTemp->entity.renderfx = kRenderFxNoDissipation;
		pTemp->entity.scale = 0.5f;
		pTemp->flags |= FTENT_FADEOUT | FTENT_SLOWGRAVITY;
		pTemp->fadeSpeed = 2.0f;

		// make the spittle fly the direction indicated, but mix in some noise.
		ENT_BASELINE(&pTemp->entity)->origin[0] = dir[0] + RandomFloat(-noise, noise);
		ENT_BASELINE(&pTemp->entity)->origin[1] = dir[1] + RandomFloat(-noise, noise);
		ENT_BASELINE(&pTemp->entity)->origin[2] = dir[2] + RandomFloat(0, znoise);
		VectorScale(ENT_BASELINE(&pTemp->entity)->origin, RandomFloat((speed * 0.8f), (speed * 1.2f)), ENT_BASELINE(&pTemp->entity)->origin);

		VectorCopy(pos, pTemp->entity.origin);

		pTemp->die = cl[localClient].time + 0.35f;

		pTemp->entity.frame = RandomLong(0, frameCount);
	}
}

/*
===============
R_Spray

Throws a shower of sprites or models
===============
*/
void R_Spray( float* pos, float* dir, int modelIndex, int count, int speed, int iRand, int renderMode, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* pModel;
	float				noise;
	float				znoise;
	int					frameCount;
	int					i;

	noise = (float)iRand / 100;

	// more vertical displacement
	znoise = noise * 1.5f;

	if (znoise > 1)
	{
		znoise = 1;
	}

	pModel = cl[localClient].model_precache[modelIndex];
	if (!pModel)
	{
		Con_Printf("No model %d!\n", modelIndex);
		return;
	}

	frameCount = ModelFrameCount(pModel) - 1;

	for (i = 0; i < count; i++)
	{
		pTemp = CL_TempEntAlloc(pos, pModel, localClient);
		if (!pTemp)
			return;

		pTemp->entity.rendermode = renderMode;
		pTemp->entity.renderamt = 255;
		ENT_BASELINE(&pTemp->entity)->renderamt = 255;
		pTemp->entity.renderfx = kRenderFxNoDissipation;
		pTemp->entity.scale = 1.0f;
		pTemp->flags |= FTENT_COLLIDEWORLD | FTENT_SLOWGRAVITY;

		if (frameCount > 1)
		{
			pTemp->flags |= FTENT_SPRANIMATE;
			pTemp->entity.framerate = 10;
			pTemp->die = cl[localClient].time + frameCount * 0.1f;
		}
		else
		{
			pTemp->die = cl[localClient].time + 0.35f;
		}

		// make the spittle fly the direction indicated, but mix in some noise.
		ENT_BASELINE(&pTemp->entity)->origin[0] = dir[0] + RandomFloat(-noise, noise);
		ENT_BASELINE(&pTemp->entity)->origin[1] = dir[1] + RandomFloat(-noise, noise);
		ENT_BASELINE(&pTemp->entity)->origin[2] = dir[2] + RandomFloat(0, znoise);
		VectorScale(ENT_BASELINE(&pTemp->entity)->origin, RandomFloat((speed * 0.8f), (speed * 1.2f)), ENT_BASELINE(&pTemp->entity)->origin);

		VectorCopy(pos, pTemp->entity.origin);

		pTemp->frameMax = frameCount;
		pTemp->entity.frame = 0;
	}
}

/*
===============
R_PlayerSprites

Create a particle smoke around player
===============
*/
void R_PlayerSprites( int client, int modelIndex, int count, int variance, int localClient )
{
	TEMPENTITY* pTemp;
	cl_entity_t* pEnt;
	model_t* pModel;
	float				vel;
	int					i;
	int					frameCount;
	vec3_t				position;
	vec3_t				dir;

	if (client <= 0 || client > cl[localClient].maxclients)
	{
		Con_Printf("Bad ent in R_PlayerSprites!\n");
		return;
	}

	pEnt = CL_ENTITY(client, localClient);

	pModel = cl[localClient].model_precache[modelIndex];
	if (!pModel)
	{
		Con_Printf("No model %d!\n", modelIndex);
		return;
	}

	frameCount = ModelFrameCount(pModel) - 1;

	for (i = 0; i < count; i++)
	{
		position[0] = pEnt->origin[0] + RandomFloat(-10, 10);
		position[1] = pEnt->origin[1] + RandomFloat(-10, 10);
		position[2] = pEnt->origin[2] + RandomFloat(-20, 36);

		pTemp = CL_TempEntAlloc(position, pModel, localClient);
		if (!pTemp)
			return;

		VectorSubtract(pTemp->entity.origin, pEnt->origin, pTemp->tentOffset);

		if (i != 0)
		{
			pTemp->flags |= FTENT_PLYRATTACHMENT;
			pTemp->clientIndex = client;
		}
		else
		{
			VectorSubtract(position, pEnt->origin, dir);
			VectorNormalize(dir);
			VectorScale(dir, 60, dir);
			VectorCopy(dir, ENT_BASELINE(&pTemp->entity)->origin);
			vel = RandomFloat(20, 60);
			ENT_BASELINE(&pTemp->entity)->origin[2] = vel;
		}

		pTemp->entity.rendermode = kRenderNormal;
		pTemp->entity.renderfx = kRenderFxNoDissipation;
		pTemp->entity.renderamt = 255;
		ENT_BASELINE(&pTemp->entity)->renderamt = 255;
		pTemp->entity.scale = RandomFloat(1 - variance * 0.01f, 1);

		if (frameCount > 1)
		{
			pTemp->flags |= FTENT_SPRANIMATE;
			pTemp->entity.framerate = 20;
			pTemp->die = cl[localClient].time + frameCount * 0.05f;
		}
		else
		{
			pTemp->die = cl[localClient].time + 0.35f;
		}

		pTemp->frameMax = frameCount;
		pTemp->entity.frame = 0;
	}
}

/*
===============
R_FireField

Makes a field of fire
===============
*/
void R_FireField( float* org, int radius, int modelIndex, int count, int flags, float life, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* pModel;
	float				time;
	int					i;
	int					frameCount;
	vec3_t				pos;

	pModel = cl[localClient].model_precache[modelIndex];
	if (!pModel)
	{
		Con_Printf("No model %d!\n", modelIndex);
		return;
	}

	frameCount = ModelFrameCount(pModel) - 1;

	for (i = 0; i < count; i++)
	{
		VectorCopy(org, pos);
		pos[0] += RandomFloat(-radius, radius);
		pos[1] += RandomFloat(-radius, radius);

		if (!(flags & TEFIRE_FLAG_PLANAR))
			pos[2] += RandomFloat(-radius, radius);

		pTemp = CL_TempEntAlloc(pos, pModel, localClient);
		if (!pTemp)
			return;

		if (flags & TEFIRE_FLAG_ALPHA)
		{
			pTemp->entity.rendermode = kRenderTransAlpha;
			pTemp->entity.renderamt = 128;
			ENT_BASELINE(&pTemp->entity)->renderamt = 128;
		}
		else
		{
			pTemp->entity.rendermode = kRenderNormal;
			pTemp->entity.renderamt = 255;
			ENT_BASELINE(&pTemp->entity)->renderamt = 255;
		}

		pTemp->entity.renderfx = kRenderFxNoDissipation;
		pTemp->entity.scale = RandomFloat(0.75f, 1.25f);

		time = life + RandomFloat(-0.25f, 0.5f);
		pTemp->die = cl[localClient].time + time;

		if (frameCount > 1)
		{
			pTemp->flags |= FTENT_SPRANIMATE;

			if (flags & TEFIRE_FLAG_LOOP)
			{
				pTemp->entity.framerate = 15;
				pTemp->flags |= FTENT_SPRANIMATELOOP;
			}
			else
			{
				pTemp->entity.framerate = frameCount / time;
			}
		}

		pTemp->frameMax = frameCount;
		pTemp->entity.frame = 0;

		if ((flags & TEFIRE_FLAG_ALLFLOAT) || ((flags & TEFIRE_FLAG_SOMEFLOAT) && !RandomLong(0, 1)))
		{
			// Drift upward
			ENT_BASELINE(&pTemp->entity)->origin[2] = RandomFloat(10, 30);
		}
	}
}

/*
===============
R_AttachTentToPlayer

Attaches entity to player
===============
*/
void R_AttachTentToPlayer( int client, int modelIndex, float zoffset, float life, int localClient )
{
	TEMPENTITY* pTemp;
	model_t* pModel;
	vec3_t				position;
	cl_entity_t* pClient;

	if (client < 0 || client > cl[localClient].maxclients)
	{
		Con_Printf("Bad client in AttachTentToPlayer()!\n");
		return;
	}

	pClient = CL_ENTITY(client, localClient);

	pModel = cl[localClient].model_precache[modelIndex];
	if (!pModel)
	{
		Con_Printf("No model %d!\n", modelIndex);
		return;
	}

	VectorCopy(pClient->origin, position);
	position[2] += zoffset;

	pTemp = CL_TempEntAllocHigh(position, pModel, localClient);
	if (!pTemp)
	{
		Con_Printf("No temp ent.\n");
		return;
	}

	pTemp->entity.rendermode = kRenderNormal;
	pTemp->entity.renderamt = 255;
	ENT_BASELINE(&pTemp->entity)->renderamt = 255;
	pTemp->entity.renderfx = kRenderFxNoDissipation;

	pTemp->clientIndex = client;
	pTemp->tentOffset[0] = 0;
	pTemp->tentOffset[1] = 0;
	pTemp->tentOffset[2] = zoffset;
	pTemp->die = cl[localClient].time + life;
	pTemp->flags |= FTENT_PLYRATTACHMENT | FTENT_PERSIST;
	pTemp->entity.scale = 1.0f;

	// is the model a sprite?
	if (pTemp->entity.model->type == mod_sprite)
	{
		pTemp->frameMax = ModelFrameCount(pModel);
		pTemp->flags |= FTENT_SPRANIMATE | FTENT_SPRANIMATELOOP;
		pTemp->entity.framerate = 10;
	}
	else
	{
		// no animation support for attached clientside studio models.
		pTemp->frameMax = 0;
	}

	pTemp->entity.frame = 0;
}

/*
===============
R_KillAttachedTents

Detach entity from player
===============
*/
void R_KillAttachedTents( int client, int localClient )
{
	TEMPENTITY* pTemp;

	if (client < 0 || client > cl[localClient].maxclients)
	{
		Con_Printf("Bad client in KillAttachedTents()!\n");
		return;
	}

	for (pTemp = gpTempEntActive[localClient]; pTemp; pTemp = pTemp->next)
	{
		if ((pTemp->flags & FTENT_PLYRATTACHMENT) && pTemp->clientIndex == client)
		{
			// kill it.
			pTemp->die = cl[localClient].time;
		}
	}
}

/*
=============
R_SparkEffect
=============
*/
void R_SparkEffect( float* pos, int count, int velocityMin, int velocityMax, int localClient )
{
	R_SparkStreaks(pos, count, velocityMin, velocityMax, localClient);
	R_RicochetSprite(pos, cl_sprite_ricochet, 0.1f, RandomFloat(0.5f, 1.0f), localClient);
}

/*
==============
R_FunnelSprite
==============
*/
void R_FunnelSprite( float* org, int modelIndex, int reverse, int localClient )
{
	TEMPENTITY* pTemp;
	int				i, j;
	float			flDist, vel;
	vec3_t			dir, dest;
	model_t* model;
	int				frameCount;

	if (!modelIndex)
	{
		Con_Printf("No modelindex for funnel!!\n");
		return;
	}

	model = cl[localClient].model_precache[modelIndex];
	if (!model)
	{
		Con_Printf("No model %d!\n", modelIndex);
		return;
	}

	frameCount = ModelFrameCount(model);

	for (i = -256; i <= 256; i += 64)
	{
		for (j = -256; j <= 256; j += 64)
		{
			pTemp = CL_TempEntAlloc(org, model, localClient);
			if (!pTemp)
				return;

			if (reverse)
			{
				VectorCopy(org, pTemp->entity.origin);

				dest[0] = org[0] + i;
				dest[1] = org[1] + j;
				dest[2] = org[2] + RandomFloat(100, 800);

				// send particle heading to dest at a random speed
				VectorSubtract(dest, pTemp->entity.origin, dir);

				vel = dest[2] / 8;// velocity based on how far particle has to travel away from org
			}
			else
			{
				pTemp->entity.origin[0] = org[0] + i;
				pTemp->entity.origin[1] = org[1] + j;
				pTemp->entity.origin[2] = org[2] + RandomFloat(100, 800);

				// send particle heading to org at a random speed
				VectorSubtract(org, pTemp->entity.origin, dir);

				vel = pTemp->entity.origin[2] / 8;// velocity based on how far particle starts from org
			}

			pTemp->entity.framerate = 10;
			pTemp->entity.rendermode = kRenderTransAdd;
			pTemp->entity.renderfx = kRenderFxNoDissipation;
			pTemp->entity.renderamt = 200;
			ENT_BASELINE(&pTemp->entity)->renderamt = 200;

			pTemp->frameMax = frameCount;
			pTemp->entity.scale = RandomFloat(0.1f, 0.4f);
			pTemp->flags = FTENT_ROTATE | FTENT_FADEOUT;

			flDist = VectorNormalize(dir);	// save the distance

			if (vel < 64)
			{
				vel = 64;
			}

			vel += RandomFloat(64, 128);
			VectorScale(dir, vel, ENT_BASELINE(&pTemp->entity)->origin);

			pTemp->fadeSpeed = 2.0f;
			pTemp->die = cl[localClient].time + (flDist / vel) - 0.5f;
		}
	}
}

/*
=================
R_RicochetSprite

Create ricochet sprite
=================
*/
void R_RicochetSprite( float* pos, model_t* pmodel, float duration, float scale, int localClient )
{
	TEMPENTITY* pTemp;

	pTemp = CL_TempEntAlloc(pos, pmodel, localClient);
	if (!pTemp)
		return;

	pTemp->entity.rendermode = kRenderGlow;
	pTemp->entity.renderfx = kRenderFxNoDissipation;
	pTemp->entity.renderamt = 200;
	ENT_BASELINE(&pTemp->entity)->renderamt = 200;
	pTemp->entity.scale = scale;
	pTemp->flags = FTENT_FADEOUT;

	VectorClear(ENT_BASELINE(&pTemp->entity)->origin);

	VectorCopy(pos, pTemp->entity.origin);

	pTemp->fadeSpeed = 8;
	pTemp->die = cl[localClient].time;

	pTemp->entity.frame = 0;
	pTemp->entity.angles[ROLL] = (45 * RandomLong(0, 7));
}

/*
===============
R_RocketFlare

===============
*/
void R_RocketFlare( const float* pos, int localClient )
{
	TEMPENTITY* pTemp;
	int					frameCount;

	if (cl[localClient].time == cl[localClient].oldtime)
		return;

	frameCount = ModelFrameCount(cl_sprite_glow);

	pTemp = CL_TempEntAlloc(pos, cl_sprite_glow, localClient);
	if (!pTemp)
		return;

	pTemp->frameMax = frameCount;
	pTemp->entity.rendermode = kRenderGlow;
	pTemp->entity.renderfx = kRenderFxNoDissipation;
	pTemp->entity.renderamt = 255;
	pTemp->entity.scale = 1.0f;
	pTemp->entity.frame = RandomLong(0, frameCount - 1);
	VectorCopy(pos, pTemp->entity.origin);
	pTemp->die = cl[localClient].time + 0.01f;
}

/*
===============
R_BloodSprite

Create blood sprite
===============
*/
void R_BloodSprite( float* org, int colorindex, int modelIndex, int modelIndex2, float size, int localClient )
{
	int				i, splatter;
	TEMPENTITY* pTemp;
	model_t* model;
	model_t* model2;
	int				frameCount, frameCount2;
	unsigned int	impactindex;
	unsigned int	spatterindex;
	color24			impactcolor;
	color24			splattercolor;

	impactindex = 4 * (colorindex + RandomLong(1, 3));
	spatterindex = impactindex - 4;

	impactcolor.r = host_basepal[impactindex + 2];
	impactcolor.g = host_basepal[impactindex + 1];
	impactcolor.b = host_basepal[impactindex + 0];

	splattercolor.r = host_basepal[spatterindex + 2];
	splattercolor.g = host_basepal[spatterindex + 1];
	splattercolor.b = host_basepal[spatterindex + 0];

	//Validate the model first
	if (modelIndex2 && (model2 = cl[localClient].model_precache[modelIndex2]))
	{
		frameCount2 = ModelFrameCount(model2);

		// Random amount of drips
		splatter = size + RandomLong(1, 8) + RandomLong(1, 8);

		for (i = 0; i < splatter; i++)
		{
			// Make some blood drips
			if ((pTemp = CL_TempEntAlloc(org, model2, localClient)))
			{
				pTemp->entity.rendermode = kRenderNormal;
				pTemp->entity.renderfx = kRenderFxClampMinScale;
				pTemp->entity.scale = RandomFloat(size / 15, size / 25);
				pTemp->flags = FTENT_ROTATE | FTENT_SLOWGRAVITY | FTENT_COLLIDEWORLD;
				pTemp->bounceFactor = 0;

				pTemp->entity.rendercolor.r = splattercolor.r;
				pTemp->entity.rendercolor.g = splattercolor.g;
				pTemp->entity.rendercolor.b = splattercolor.b;
				ENT_BASELINE(&pTemp->entity)->renderamt = 250;
				pTemp->entity.renderamt = 250;

				ENT_BASELINE(&pTemp->entity)->origin[0] = RandomFloat(-96, 95);
				ENT_BASELINE(&pTemp->entity)->origin[1] = RandomFloat(-96, 95);
				ENT_BASELINE(&pTemp->entity)->origin[2] = RandomFloat(-32, 95);

				ENT_BASELINE(&pTemp->entity)->angles[0] = RandomFloat(-256, -255);
				ENT_BASELINE(&pTemp->entity)->angles[1] = RandomFloat(-256, -255);
				ENT_BASELINE(&pTemp->entity)->angles[2] = RandomFloat(-256, -255);

				pTemp->entity.framerate = 0;
				pTemp->die = cl[localClient].time + RandomFloat(1, 2);

				pTemp->entity.frame = RandomLong(1, frameCount2 - 1);
				if (pTemp->entity.frame > 8)
					pTemp->entity.frame = frameCount2 - 1;

				pTemp->entity.angles[ROLL] = RandomLong(0, 360);
			}
		}
	}

	// Impact particle
	if (modelIndex && (model = cl[localClient].model_precache[modelIndex]))
	{
		frameCount = ModelFrameCount(model);

		//Large, single blood sprite is a high-priority tent
		if ((pTemp = CL_TempEntAllocHigh(org, model, localClient)))
		{
			pTemp->entity.rendermode = kRenderNormal;
			pTemp->entity.renderfx = kRenderFxClampMinScale;
			pTemp->entity.scale = RandomFloat(size / 25, size / 35);
			pTemp->flags = FTENT_SPRANIMATE;
			pTemp->bounceFactor = 0;

			pTemp->entity.rendercolor.r = impactcolor.r;
			pTemp->entity.rendercolor.g = impactcolor.g;
			pTemp->entity.rendercolor.b = impactcolor.b;
			ENT_BASELINE(&pTemp->entity)->renderamt = 250;
			pTemp->entity.renderamt = 250;

			VectorClear(ENT_BASELINE(&pTemp->entity)->origin);

			pTemp->entity.framerate = frameCount * 4; // Finish in 0.250 seconds
			pTemp->die = cl[localClient].time + (frameCount / pTemp->entity.framerate); // Play the whole thing Once

			pTemp->entity.frame = 0;
			pTemp->frameMax = frameCount;
			pTemp->entity.angles[ROLL] = RandomLong(0, 360);
		}
	}
}

/*
=================
R_DefaultSprite

Create default sprite TE
=================
*/
TEMPENTITY* R_DefaultSprite( float* pos, int spriteIndex, float framerate, int localClient )
{
	TEMPENTITY* pTemp;
	int				frameCount;
	model_t* pSprite;

	// don't spawn while paused
	if (cl[localClient].time == cl[localClient].oldtime)
		return NULL;

	pSprite = cl[localClient].model_precache[spriteIndex];

	if (!spriteIndex || !pSprite || pSprite->type != mod_sprite)
	{
		Con_DPrintf("No Sprite %d!\n", spriteIndex);
		return NULL;
	}

	frameCount = ModelFrameCount(cl[localClient].model_precache[spriteIndex]);

	pTemp = CL_TempEntAlloc(pos, pSprite, localClient);
	if (!pTemp)
		return NULL;

	pTemp->entity.scale = 1.0f;
	pTemp->frameMax = frameCount;
	pTemp->flags |= FTENT_SPRANIMATE;
	if (framerate == 0)
		framerate = 10;

	VectorCopy(pos, pTemp->entity.origin);

	pTemp->entity.framerate = framerate;
	pTemp->entity.frame = 0;
	pTemp->die = cl[localClient].time + (float)frameCount / framerate;

	return pTemp;
}

/*
===============
R_Sprite_Smoke

Create sprite smoke
===============
*/
void R_Sprite_Smoke( TEMPENTITY* pTemp, float scale )
{
	int iColor;

	if (!pTemp)
		return;

	pTemp->entity.rendermode = kRenderTransAlpha;
	pTemp->entity.renderfx = kRenderFxNone;
	pTemp->entity.renderamt = 255;
	ENT_BASELINE(&pTemp->entity)->origin[2] = 30;
	iColor = RandomLong(20, 35);
	pTemp->entity.rendercolor.r = iColor;
	pTemp->entity.rendercolor.g = iColor;
	pTemp->entity.rendercolor.b = iColor;
	pTemp->entity.origin[2] += 20;
	pTemp->entity.scale = scale;
}

/*
===============
R_Sprite_Explode

Create explosion sprite
===============
*/
void R_Sprite_Explode( TEMPENTITY* pTemp, float scale, int flags )
{
	if (!pTemp)
		return;

	if (flags & TE_EXPLFLAG_NOADDITIVE)
	{
		// solid sprite
		pTemp->entity.rendermode = kRenderNormal;
		pTemp->entity.renderamt = 255;
	}
	else
	{
		// additive sprite
		pTemp->entity.rendermode = kRenderTransAdd;
		pTemp->entity.renderamt = 180;
	}

	pTemp->entity.renderfx = kRenderFxNone;
	pTemp->entity.rendercolor.r = 0;
	pTemp->entity.rendercolor.g = 0;
	pTemp->entity.rendercolor.b = 0;
	pTemp->entity.scale = scale;
	pTemp->entity.origin[2] += 10;

	ENT_BASELINE(&pTemp->entity)->origin[2] = 8.0f;
}

/*
===============
R_Sprite_WallPuff

Create a wallpuff
===============
*/
void R_Sprite_WallPuff( TEMPENTITY* pTemp, float scale, int localClient )
{
	if (!pTemp)
		return;

	pTemp->entity.rendermode = kRenderTransAlpha;
	pTemp->entity.renderamt = 255;
	pTemp->entity.rendercolor.r = 0;
	pTemp->entity.rendercolor.g = 0;
	pTemp->entity.rendercolor.b = 0;
	pTemp->entity.renderfx = kRenderFxNone;
	pTemp->entity.scale = scale;
	pTemp->entity.frame = 0;
	pTemp->entity.angles[ROLL] = RandomLong(0, 359);
	pTemp->die = cl[localClient].time + 0.01f;
}

/*
===============
R_MultiGunshot
===============
*/
void R_MultiGunshot( float* org, float* dir, float* noise, int count, int decalIndex, int localClient )
{
	pmtrace_t	trace;
	int			i;
	float		x, y, z;
	vec3_t		angles;
	vec3_t		right, up;
	vec3_t		vecSpread, end;

	VectorAngles(dir, angles);
	AngleVectors(angles, NULL, right, up);

	for (i = 0; i < count; i++)
	{
		// get circular gaussian spread
		do
		{
			x = RandomFloat(-0.5f, 0.5f) + RandomFloat(-0.5f, 0.5f);
			y = RandomFloat(-0.5f, 0.5f) + RandomFloat(-0.5f, 0.5f);
			z = x * x + y * y;
		} while (z > 1);

		VectorMA(dir, x * noise[0], right, vecSpread);
		VectorMA(vecSpread, y * noise[1], up, vecSpread);
		VectorMA(org, 4096, vecSpread, end);

		pmove[localClient].usehull = 2;
		trace = PM_PlayerMove(org, end, PM_STUDIO_IGNORE, localClient);

		if (trace.fraction != 1.0f)
		{
			if (i & 2)
			{
				R_RicochetSound(trace.endpos, localClient);
			}

			R_BulletImpactParticles(trace.endpos, localClient);

			if (r_decals.value)
			{
				R_DecalShoot(Draw_DecalIndex(decalIndex), pmove[localClient].physents[trace.ent].info, 0, trace.endpos, 0, localClient);
			}
		}
	}
}

/*
===============
R_MuzzleFlash

Play muzzle flash
===============
*/
void R_MuzzleFlash( float* pos1, int type, int localClient )
{
	TEMPENTITY* pTemp;
	int index;
	float scale;
	int			frameCount;

	index = type % 10;
	scale = type * 0.01f;
	if (scale == 0)
		scale = 0.5f;

	if (index < 0 || index > 2)
		index = 0;

	frameCount = ModelFrameCount(cl_sprite_muzzleflash[index]);

	//Con_DPrintf("%d %f\n", index, scale);
	pTemp = CL_TempEntAlloc(pos1, cl_sprite_muzzleflash[index], localClient);
	if (!pTemp)
		return;
	pTemp->entity.rendermode = kRenderTransAdd;
	pTemp->entity.renderamt = 255;
	pTemp->entity.renderfx = kRenderFxNone;
	pTemp->entity.rendercolor.r = 255;
	pTemp->entity.rendercolor.g = 255;
	pTemp->entity.rendercolor.b = 255;
	VectorCopy(pos1, pTemp->entity.origin);
	pTemp->die = cl[localClient].time + 0.01f;
	pTemp->entity.frame = RandomLong(0, frameCount - 1);
	pTemp->frameMax = frameCount;
	VectorCopy(vec3_origin, pTemp->entity.angles);

	pTemp->entity.scale = scale;

	if (index == 0)
	{
		// Rifle flash
		pTemp->entity.angles[ROLL] = RandomLong(0, 20);
	}
	else
	{
		pTemp->entity.angles[ROLL] = RandomLong(0, 359);
	}

	AppendTEntity(&pTemp->entity, localClient);
}

/*
===============
CL_ParseTextMessage

===============
*/
void CL_ParseTextMessage( void )
{
	int			channel;
	client_textmessage_t* pNetMessage;

	channel = MSG_ReadByte() % MAX_NETMESSAGE;
	if (channel < 0)
		channel = 0;

	pNetMessage = &gNetworkTextMessage[channel];

	pNetMessage->x = MSG_ReadShort() / 8192.0f;
	pNetMessage->y = MSG_ReadShort() / 8192.0f;
	pNetMessage->effect = MSG_ReadByte();
	pNetMessage->r1 = MSG_ReadByte();
	pNetMessage->g1 = MSG_ReadByte();
	pNetMessage->b1 = MSG_ReadByte();
	pNetMessage->a1 = MSG_ReadByte();
	pNetMessage->r2 = MSG_ReadByte();
	pNetMessage->g2 = MSG_ReadByte();
	pNetMessage->b2 = MSG_ReadByte();
	pNetMessage->a2 = MSG_ReadByte();
	pNetMessage->fadein = MSG_ReadWord() / 256.0f;
	pNetMessage->fadeout = MSG_ReadWord() / 256.0f;
	pNetMessage->holdtime = MSG_ReadWord() / 256.0f;

	if (pNetMessage->effect == 2)
		pNetMessage->fxtime = MSG_ReadWord() / 256.0f;

	pNetMessage->pName = gNetworkMessageNames[channel];
	pNetMessage->pMessage = gNetworkTextMessageBuffer[channel];
	MSG_ReadString(gNetworkTextMessageBuffer[channel], NETMESSAGE_TEXT_LENGTH);

	DispatchDirectUserMsg("HudText", strlen(pNetMessage->pName), (void*)pNetMessage->pName, 0);
}

void R_ExtremeFunnelSprite( float* org, int modelIndex, int reverse, int count, float* angles, int localClient );

/*
=================
CL_ParseTEnt
=================
*/
void CL_ParseTEnt( int localClient )
{
	char	c;
	int		type;
	int		soundtype;
	int		speed;
	int		color;
	int		iRand;
	int		entnumber;
	int		modelindex, modelindex2;
	vec3_t	pos;
	vec3_t	size;
	vec3_t	dir;
	vec3_t	endpos;
	int		colorStart, colorLength;
	dlight_t* dl;
	int		startEnt, endEnt;
	int		startFrame;
	int		count;
	float	life;
	float	scale;
	float	flSpeed;
	float	r, g, b, a;
	float	frameRate;
	int		flags;

	type = MSG_ReadByte();
	switch (type)
	{
	case TE_BEAMPOINTS:
	case TE_BEAMENTPOINT:
	case TE_BEAMENTS:
	{
		float width;
		float amplitude;
		float flSpeed;

		if (type == TE_BEAMENTS)
		{
			startEnt = MSG_ReadShort();
			endEnt = MSG_ReadShort();
		}
		else if (type == TE_BEAMENTPOINT)
		{
			startEnt = MSG_ReadShort();

			endpos[0] = MSG_ReadCoord();
			endpos[1] = MSG_ReadCoord();
			endpos[2] = MSG_ReadCoord();
		}
		else
		{
			pos[0] = MSG_ReadCoord();
			pos[1] = MSG_ReadCoord();
			pos[2] = MSG_ReadCoord();

			endpos[0] = MSG_ReadCoord();
			endpos[1] = MSG_ReadCoord();
			endpos[2] = MSG_ReadCoord();
		}

		modelindex = MSG_ReadShort();

		startFrame = MSG_ReadByte();
		frameRate = MSG_ReadByte() * 0.1f;

		life = MSG_ReadByte() * 0.1f;
		width = MSG_ReadByte() * 0.1f;
		amplitude = MSG_ReadByte() * 0.01f;

		r = MSG_ReadByte() / 255.0f;
		g = MSG_ReadByte() / 255.0f;
		b = MSG_ReadByte() / 255.0f;
		a = MSG_ReadByte() / 255.0f;

		flSpeed = MSG_ReadByte() * 0.1f;

		switch (type)
		{
		case TE_BEAMENTS:
			R_BeamEnts(startEnt, endEnt, modelindex, life, width, amplitude, a, flSpeed, startFrame, frameRate, r, g, b, localClient);
			break;
		case TE_BEAMENTPOINT:
			R_BeamEntPoint(startEnt, endpos, modelindex, life, width, amplitude, a, flSpeed, startFrame, frameRate, r, g, b, localClient);
			break;
		case TE_BEAMPOINTS:
			R_BeamPoints(pos, endpos, modelindex, life, width, amplitude, a, flSpeed, startFrame, frameRate, r, g, b, localClient);
			break;
		}
		break;
	}

	case TE_GUNSHOT:			// bullet hitting wall
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		R_RunParticleEffect(pos, vec3_origin, 0, 20, localClient);

		R_RicochetSound(pos, localClient);
		break;

	case TE_EXPLOSION:			// rocket explosion
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		modelindex = MSG_ReadShort();

		scale = MSG_ReadByte() * 0.1f;
		frameRate = MSG_ReadByte();
		flags = MSG_ReadByte();

		if (scale != 0)
		{
			// sprite
			R_Sprite_Explode(R_DefaultSprite(pos, modelindex, frameRate, localClient), scale, flags);

			if (!(flags & TE_EXPLFLAG_NOPARTICLES))
			{
				R_FlickerParticles(pos, localClient);
			}

			if (!(flags & TE_EXPLFLAG_NODLIGHTS) && host_numclients < 2)
			{
				// big flash
				dl = CL_AllocDlight(0);
				VectorCopy(pos, dl->origin);
				dl->radius = 200;
				dl->color.r = 250;
				dl->color.g = 250;
				dl->color.b = 150;
				dl->die = cl[localClient].time + 0.01f;
				dl->decay = 800;

				// red glow
				dl = CL_AllocDlight(0);
				VectorCopy(pos, dl->origin);
				dl->radius = 150;
				dl->color.r = 255;
				dl->color.g = 190;
				dl->color.b = 40;
				dl->die = cl[localClient].time + 1.0f;
				dl->decay = 200;
			}
		}

		// sound
		if (!(flags & TE_EXPLFLAG_NOSOUND))
		{
			switch (RandomLong(0, 2))
			{
			case 0:
				S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_r_exp1, pos, VOL_NORM, 0.3f, 0, PITCH_NORM, localClient);
				break;
			case 1:
				S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_r_exp2, pos, VOL_NORM, 0.3f, 0, PITCH_NORM, localClient);
				break;
			case 2:
				S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_r_exp3, pos, VOL_NORM, 0.3f, 0, PITCH_NORM, localClient);
				break;
			}
		}
		break;

	case TE_TAREXPLOSION:			// Quake1 "tarbaby" explosion with sound
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		R_BlobExplosion(pos, localClient);
		S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_r_exp1, pos, VOL_NORM, 1.0f, 0, PITCH_NORM, localClient);
		break;

	case TE_SMOKE:		// alphablend sprite, move vertically 30 pps
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		scale = MSG_ReadByte() * 0.1f;
		frameRate = MSG_ReadByte();
		R_Sprite_Smoke(R_DefaultSprite(pos, modelindex, frameRate, localClient), scale);
		break;

	case TE_TRACER:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		endpos[0] = MSG_ReadCoord();
		endpos[1] = MSG_ReadCoord();
		endpos[2] = MSG_ReadCoord();
		R_TracerEffect(pos, endpos, localClient);
		break;

	case TE_LIGHTNING:				// lightning bolts
	{
		float width;
		float amplitude;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		endpos[0] = MSG_ReadCoord();
		endpos[1] = MSG_ReadCoord();
		endpos[2] = MSG_ReadCoord();
		life = MSG_ReadByte() * 0.1f;
		width = MSG_ReadByte() * 0.1f;
		amplitude = MSG_ReadByte() * 0.01f;
		modelindex = MSG_ReadShort();
		R_BeamLightning(pos, endpos, modelindex, life, width, amplitude, 0.6f, 3.5f, localClient);
		break;
	}

	case TE_SPARKS:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		R_SparkEffect(pos, 8, -200, 200, localClient);
		break;

	case TE_LAVASPLASH:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		R_LavaSplash(pos, localClient);
		break;

	case TE_TELEPORT:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		R_TeleportSplash(pos, localClient);
		break;

	case TE_EXPLOSION2:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		colorStart = MSG_ReadByte();
		colorLength = MSG_ReadByte();
		R_ParticleExplosion2(pos, colorStart, colorLength, localClient);

		// spawn some dynamic light
		if (host_numclients < 2)
		{
			dl = CL_AllocDlight(0);
			VectorCopy(pos, dl->origin);
			dl->radius = 350;
			dl->decay = 300;
			dl->die = cl[localClient].time + 0.5f;
		}

		S_StartDynamicSound(-1, CHAN_AUTO, cl_sfx_r_exp1, pos, 1.0f, 0.6f, 0, 100, localClient);
		break;

	case TE_BSPDECAL:
	case TE_DECAL:
	case TE_WORLDDECAL:
	case TE_WORLDDECALHIGH:
	case TE_DECALHIGH:
	{
		int decalTextureIndex;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		if (type == TE_BSPDECAL)
		{
			decalTextureIndex = MSG_ReadShort();

			modelindex = 0; // Never remove it
			flags = FDECAL_PERMANENT;
		}
		else
		{
			decalTextureIndex = MSG_ReadByte();

			modelindex = 0;
			flags = 0;
		}

		if (type == TE_DECAL || type == TE_DECALHIGH || type == TE_BSPDECAL)
		{
			entnumber = MSG_ReadShort();

			if (type == TE_BSPDECAL && entnumber)
			{
				modelindex = MSG_ReadShort();
			}
		}
		else
		{
			entnumber = 0;
		}

		if (type == TE_DECALHIGH || type == TE_WORLDDECALHIGH)
			decalTextureIndex += 256; // texture index is greater than 256

		if (entnumber >= cl[localClient].num_entities)
			Sys_Error("Decal: entity = %i", entnumber);

		if (r_decals.value)
		{
			R_DecalShoot(Draw_DecalIndex(decalTextureIndex), entnumber, modelindex, pos, flags, localClient);
		}
		break;
	}

	case TE_IMPLOSION:
	{
		float radius;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		radius = MSG_ReadByte();
		count = MSG_ReadByte();
		life = MSG_ReadByte() / 10.0f;
		R_Implosion(pos, radius, count, life, localClient);
		break;
	}

	case TE_SPRITETRAIL:
	{
		float amplitude;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		endpos[0] = MSG_ReadCoord();
		endpos[1] = MSG_ReadCoord();
		endpos[2] = MSG_ReadCoord();

		modelindex = MSG_ReadShort();
		count = MSG_ReadByte();

		life = MSG_ReadByte() * 0.1f;

		scale = MSG_ReadByte();
		if (scale == 0.0f)
			scale = 1.0f;
		else
			scale *= 0.1f;

		amplitude = MSG_ReadByte() * 10.0f;
		flSpeed = MSG_ReadByte() * 10.0f;

		R_Sprite_Trail(type, pos, endpos, modelindex, count, life, scale, amplitude, 255, flSpeed, localClient);
		break;
	}

	case TE_SPRITE:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		scale = MSG_ReadByte() * 0.1f;
		a = MSG_ReadByte() / 255.0f;
		R_TempSprite(pos, vec3_origin, scale, modelindex, kRenderTransAdd, kRenderFxNone, a, 0, FTENT_SPRANIMATE, localClient);
		break;

	case TE_BEAMSPRITE:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		endpos[0] = MSG_ReadCoord();
		endpos[1] = MSG_ReadCoord();
		endpos[2] = MSG_ReadCoord();

		modelindex = MSG_ReadShort();	// beam modelindex
		modelindex2 = MSG_ReadShort();	// sprite modelindex

		R_BeamPoints(pos, endpos, modelindex, 0.01f, 0.4f, 0, RandomFloat(0.5f, 0.655f), 5, 0, 0, 1, 0, 0, localClient);
		R_TempSprite(endpos, vec3_origin, 0.1f, modelindex2, kRenderTransAdd, kRenderFxNone, 0.35f, 0.01f, 0, localClient);
		break;

	case TE_BEAMTORUS:
	case TE_BEAMDISK:
	case TE_BEAMCYLINDER:
	{
		float width;
		float amplitude;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		endpos[0] = MSG_ReadCoord();
		endpos[1] = MSG_ReadCoord();
		endpos[2] = MSG_ReadCoord();

		modelindex = MSG_ReadShort();
		startFrame = MSG_ReadByte();
		frameRate = MSG_ReadByte() * 0.1f;
		life = MSG_ReadByte() * 0.1f;
		width = MSG_ReadByte();
		amplitude = MSG_ReadByte() * 0.01f;

		r = MSG_ReadByte() / 255.0f;
		g = MSG_ReadByte() / 255.0f;
		b = MSG_ReadByte() / 255.0f;
		a = MSG_ReadByte() / 255.0f;

		flSpeed = MSG_ReadByte() * 0.1f;

		R_BeamCirclePoints(type, pos, endpos, modelindex, life, width, amplitude, a, flSpeed, startFrame, frameRate, r, g, b, localClient);
		break;
	}

	case TE_BEAMFOLLOW:
	{
		float width;

		startEnt = MSG_ReadShort();
		modelindex = MSG_ReadShort();

		life = MSG_ReadByte() * 0.1f;
		width = MSG_ReadByte();

		r = MSG_ReadByte() / 255.0f;
		g = MSG_ReadByte() / 255.0f;
		b = MSG_ReadByte() / 255.0f;
		a = MSG_ReadByte() / 255.0f;

		R_BeamFollow(startEnt, modelindex, life, width, r, g, b, a, localClient);
		break;
	}

	case TE_GLOWSPRITE:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		modelindex = MSG_ReadShort();
		life = MSG_ReadByte() * 0.1f;
		scale = MSG_ReadByte() * 0.1f;
		a = MSG_ReadByte() / 255.0f;

		R_TempSprite(pos, vec3_origin, scale, modelindex, kRenderGlow, kRenderFxNoDissipation, a, life, FTENT_FADEOUT, localClient);
		break;

	case TE_BEAMRING:
	{
		float width;
		float amplitude;

		startEnt = MSG_ReadShort();
		endEnt = MSG_ReadShort();
		modelindex = MSG_ReadShort();

		startFrame = MSG_ReadByte();
		frameRate = MSG_ReadByte() * 0.1f;
		life = MSG_ReadByte() * 0.1f;
		width = MSG_ReadByte() * 0.1f;
		amplitude = MSG_ReadByte() * 0.01f;

		r = MSG_ReadByte() / 255.0f;
		g = MSG_ReadByte() / 255.0f;
		b = MSG_ReadByte() / 255.0f;
		a = MSG_ReadByte() / 255.0f;

		flSpeed = MSG_ReadByte() * 0.1f;

		R_BeamRing(startEnt, endEnt, modelindex, life, width, amplitude, a, flSpeed, startFrame, frameRate, r, g, b, localClient);
		break;
	}

	case TE_STREAK_SPLASH:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();

		color = MSG_ReadByte();
		count = MSG_ReadShort();
		speed = MSG_ReadShort();
		iRand = MSG_ReadShort();
		R_StreakSplash(pos, dir, color, count, speed, -iRand, iRand, localClient);
		break;

	case TE_DLIGHT:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		dl = CL_AllocDlight(0);
		VectorCopy(pos, dl->origin);
		dl->radius = MSG_ReadByte() * 10.0f;
		dl->color.r = MSG_ReadByte();
		dl->color.g = MSG_ReadByte();
		dl->color.b = MSG_ReadByte();
		dl->die = cl[localClient].time + MSG_ReadByte() * 0.1f;
		dl->decay = MSG_ReadByte() * 10.0f;
		break;

	case TE_ELIGHT:
	{
		float flTime;

		dl = CL_AllocElight(MSG_ReadShort());
		dl->origin[0] = MSG_ReadCoord();
		dl->origin[1] = MSG_ReadCoord();
		dl->origin[2] = MSG_ReadCoord();
		dl->radius = MSG_ReadCoord();
		dl->color.r = MSG_ReadByte();
		dl->color.g = MSG_ReadByte();
		dl->color.b = MSG_ReadByte();

		life = MSG_ReadByte() * 0.1f;
		if (life != 0)
			dl->die = cl[localClient].time + life;
		else
			dl->die = 0;

		flTime = MSG_ReadCoord();
		if (life != 0)
			flTime /= life;

		dl->decay = flTime;
		break;
	}

	case TE_KILLBEAM:
		entnumber = MSG_ReadShort();
		R_BeamKill(entnumber, localClient);
		break;

	case TE_LARGEFUNNEL:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		flags = MSG_ReadShort();
		R_LargeFunnel(pos, flags, localClient);
		R_FunnelSprite(pos, modelindex, flags, localClient);
		break;

	case TE_BLOODSTREAM:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();
		color = MSG_ReadByte();
		speed = MSG_ReadByte();
		R_BloodStream(pos, dir, color, speed, localClient);
		break;

	case TE_SHOWLINE:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		endpos[0] = MSG_ReadCoord();
		endpos[1] = MSG_ReadCoord();
		endpos[2] = MSG_ReadCoord();
		R_ShowLine(pos, endpos, localClient);
		break;

	case TE_BLOOD:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();
		color = MSG_ReadByte();
		speed = MSG_ReadByte();
		R_Blood(pos, dir, color, speed, localClient);
		break;

	case TE_FIZZ:
	{
		int density;

		entnumber = MSG_ReadShort();
		if (entnumber >= cl[localClient].num_entities)
			Sys_Error("Bubble: entity = %i", entnumber);

		modelindex = MSG_ReadShort();
		density = MSG_ReadByte();
		R_FizzEffect(CL_ENTITY(entnumber, localClient), modelindex, density, localClient);
		break;
	}

	case TE_MODEL:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();

		endpos[0] = 0.0f;
		endpos[1] = MSG_ReadAngle();
		endpos[2] = 0.0f;

		modelindex = MSG_ReadShort();
		soundtype = MSG_ReadByte();
		life = MSG_ReadByte() * 0.1f;

		R_TempModel(pos, dir, endpos, life, modelindex, soundtype, localClient);
		break;

	case TE_EXPLODEMODEL:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		flSpeed = MSG_ReadCoord();

		modelindex = MSG_ReadShort();
		count = MSG_ReadShort();
		life = MSG_ReadByte() * 0.1f;

		R_TempSphereModel(pos, flSpeed, life, count, modelindex, localClient);
		break;

	case TE_BREAKMODEL:
	{
		float frandom;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		size[0] = MSG_ReadCoord();
		size[1] = MSG_ReadCoord();
		size[2] = MSG_ReadCoord();

		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();

		frandom = MSG_ReadByte() * 10.0f;
		modelindex = MSG_ReadShort();
		count = MSG_ReadByte();
		life = MSG_ReadByte() * 0.1f;
		c = MSG_ReadByte();
		R_BreakModel(pos, size, dir, frandom, life, count, modelindex, c, localClient);
		break;
	}

	case TE_GUNSHOTDECAL:
	{
		int decalTextureIndex;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		entnumber = MSG_ReadShort();
		decalTextureIndex = MSG_ReadByte();

		R_BulletImpactParticles(pos, localClient);

		iRand = RandomLong(0, 0x7FFF);
		if (iRand < 0x3FFF)
			R_RicochetSound(pos, localClient);

		if (entnumber >= cl[localClient].num_entities)
			Sys_Error("Decal: entity = %i", entnumber);

		if (r_decals.value)
		{
			R_DecalShoot(Draw_DecalIndex(decalTextureIndex), entnumber, 0, pos, 0, localClient);
		}
		break;
	}

	case TE_SPRITE_SPRAY:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		count = MSG_ReadByte();
		speed = MSG_ReadByte();
		iRand = MSG_ReadByte();
		R_Sprite_Spray(pos, dir, modelindex, count, speed * 2, iRand, localClient);
		break;

	case TE_ARMOR_RICOCHET:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		scale = MSG_ReadByte() * 0.1f;
		R_RicochetSprite(pos, cl_sprite_ricochet, 0.1f, scale, localClient);

		R_RicochetSound(pos, localClient);
		break;

	case TE_PLAYERDECAL:
	{
		int decalTextureIndex;

		MSG_ReadByte();

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		entnumber = MSG_ReadShort();
		decalTextureIndex = MSG_ReadByte();

		if (entnumber >= cl[localClient].num_entities)
			Sys_Error("Decal: entity = %i", entnumber);

		if (r_decals.value)
		{
			R_DecalShoot(Draw_DecalIndex(decalTextureIndex), entnumber, 0, pos, FDECAL_CUSTOM, localClient);
		}
		break;
	}

	case TE_BUBBLES:
	{
		float height;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		endpos[0] = MSG_ReadCoord();
		endpos[1] = MSG_ReadCoord();
		endpos[2] = MSG_ReadCoord();

		height = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		count = MSG_ReadByte();
		flSpeed = MSG_ReadCoord();
		R_Bubbles(pos, endpos, height, modelindex, count, flSpeed, localClient);
		break;
	}

	case TE_BUBBLETRAIL:
	{
		float height;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();

		endpos[0] = MSG_ReadCoord();
		endpos[1] = MSG_ReadCoord();
		endpos[2] = MSG_ReadCoord();

		height = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		count = MSG_ReadByte();
		flSpeed = MSG_ReadCoord();
		R_BubbleTrail(pos, endpos, height, modelindex, count, flSpeed, localClient);
		break;
	}

	case TE_BLOODSPRITE:
	{
		float fsize;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		modelindex2 = MSG_ReadShort();
		color = MSG_ReadByte();
		fsize = MSG_ReadByte();
		R_BloodSprite(pos, color, modelindex, modelindex2, fsize, localClient);
		break;
	}

	case TE_TEXTMESSAGE:
		CL_ParseTextMessage();
		break;

	case TE_PROJECTILE:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		life = MSG_ReadByte();
		entnumber = MSG_ReadByte();
		R_Projectile(pos, dir, modelindex, life, entnumber, localClient);
		break;

	case TE_SPRAY:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		count = MSG_ReadByte();
		speed = MSG_ReadByte();
		iRand = MSG_ReadByte();
		flags = MSG_ReadByte();		// rendermode
		R_Spray(pos, dir, modelindex, count, speed, iRand, flags, localClient);
		break;

	case TE_PLAYERSPRITES:
		entnumber = MSG_ReadShort();
		modelindex = MSG_ReadShort();
		count = MSG_ReadByte();
		iRand = MSG_ReadByte();
		R_PlayerSprites(entnumber, modelindex, count, iRand, localClient);
		break;

	case TE_PARTICLEBURST:
	{
		int radius;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		radius = MSG_ReadShort();
		color = MSG_ReadByte();
		life = MSG_ReadByte() * 0.1f;
		R_ParticleBurst(pos, radius, color, life, localClient);
		break;
	}

	case TE_FIREFIELD:
	{
		int radius;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		radius = MSG_ReadShort();
		modelindex = MSG_ReadShort();
		count = MSG_ReadByte();
		flags = MSG_ReadByte();
		life = MSG_ReadByte() * 0.1f;
		R_FireField(pos, radius, modelindex, count, flags, life, localClient);
		break;
	}

	case TE_PLAYERATTACHMENT:
	{
		float zoffset;

		entnumber = MSG_ReadByte();
		zoffset = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		life = MSG_ReadShort() * 0.1f;
		R_AttachTentToPlayer(entnumber, modelindex, zoffset, life, localClient);
		break;
	}

	case TE_KILLPLAYERATTACHMENTS:
		entnumber = MSG_ReadByte();
		R_KillAttachedTents(entnumber, localClient);
		break;

	case TE_MULTIGUNSHOT:
	{
		int decalTextureIndex;

		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		dir[0] = MSG_ReadCoord() * 0.1f;
		dir[1] = MSG_ReadCoord() * 0.1f;
		dir[2] = MSG_ReadCoord() * 0.1f;
		endpos[0] = MSG_ReadCoord() * 0.01f;
		endpos[1] = MSG_ReadCoord() * 0.01f;
		endpos[2] = 0.0f;
		count = MSG_ReadByte();
		decalTextureIndex = MSG_ReadByte();
		R_MultiGunshot(pos, dir, endpos, count, decalTextureIndex, localClient);
		break;
	}

	case TE_USERTRACER:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();
		life = MSG_ReadByte() * 0.1f;
		color = MSG_ReadByte();
		scale = MSG_ReadByte() * 0.1f;
		R_UserTracerParticle(pos, dir, life, color, scale, localClient);
		break;

	case TE_EXTREMEFUNNEL:
		pos[0] = MSG_ReadCoord();
		pos[1] = MSG_ReadCoord();
		pos[2] = MSG_ReadCoord();
		dir[0] = MSG_ReadCoord();
		dir[1] = MSG_ReadCoord();
		dir[2] = MSG_ReadCoord();
		modelindex = MSG_ReadShort();
		flags = MSG_ReadShort();
		count = MSG_ReadShort();
		R_ExtremeFunnel(pos, flags, count, dir, localClient);
		R_ExtremeFunnelSprite(pos, modelindex, flags, count, dir, localClient);
		break;

	default:
		Sys_Error("CL_ParseTEnt: bad type");
		break;
	}
}

/*
=================
CL_TempEntInit

Initialize temp entities
=================
*/
void CL_TempEntInit( int localClient )
{
	int i;
	TEMPENTITY* pTempEnts;

	pTempEnts = gTempEnts[localClient];

	memset(pTempEnts, 0, sizeof(gTempEnts[localClient]));

	for (i = 0; i < MAX_TEMP_ENTITIES - 1; i++)
	{
		pTempEnts[i].next = &pTempEnts[i + 1];
	}
	pTempEnts[MAX_TEMP_ENTITIES - 1].next = NULL;
	gpTempEntFree[localClient] = pTempEnts;
	gpTempEntActive[localClient] = NULL;
	gNumTempGibs[localClient] = 0;
}

/*
=================
CL_TempEntPrepare
=================
*/
void CL_TempEntPrepare( TEMPENTITY* pTemp, model_t* model, int localClient )
{
	memset(&pTemp->entity, 0, sizeof(pTemp->entity));

	// Use these to set per-frame and termination conditions / actions
	pTemp->flags = FTENT_NONE;
	pTemp->entity.colormap = 0;
	pTemp->die = cl[localClient].time + 0.75f;
	pTemp->entity.model = model;
	pTemp->entity.rendermode = kRenderNormal;
	pTemp->entity.renderfx = kRenderFxNone;
	pTemp->fadeSpeed = 0.5f;
	pTemp->bounceFactor = 1;
	pTemp->hitSound = 0;
	pTemp->clientIndex = -1;
}

/*
=================
CL_TempEntAlloc

Allocate temp entity
=================
*/
TEMPENTITY* CL_TempEntAlloc( const float* org, model_t* model, int localClient )
{
	TEMPENTITY* pTemp;

	if (!gpTempEntFree[localClient] || !model)
	{
		Con_DPrintf("Client [%d], Overflow %d temporary ents!\n", localClient, MAX_TEMP_ENTITIES);
		return NULL;
	}

	pTemp = gpTempEntFree[localClient];
	gpTempEntFree[localClient] = pTemp->next;

	CL_TempEntPrepare(pTemp, model, localClient);
	pTemp->priority = TENTPRIORITY_LOW;

	VectorCopy(org, pTemp->entity.origin);

	pTemp->next = gpTempEntActive[localClient];
	gpTempEntActive[localClient] = pTemp;

	return pTemp;
}

/*
=================
CL_TempEntAllocHigh
=================
*/
TEMPENTITY* CL_TempEntAllocHigh( const float* org, model_t* model, int localClient )
{
	TEMPENTITY* pTemp;

	if (!model)
	{
		Con_DPrintf("temporary ent model invalid\n");
		return NULL;
	}

	if (gpTempEntFree[localClient])
	{
		// Move out of the free list and into the active list.
		pTemp = gpTempEntFree[localClient];
		gpTempEntFree[localClient] = pTemp->next;

		pTemp->next = gpTempEntActive[localClient];
		gpTempEntActive[localClient] = pTemp;
	}
	else
	{
		for (pTemp = gpTempEntActive[localClient]; pTemp; pTemp = pTemp->next)
		{
			if (pTemp->priority == TENTPRIORITY_LOW)
				break;
		}

		if (!pTemp)
		{
			// didn't find anything? The tent list is either full of high-priority tents
			// or all tents in the list are still due to live for > 10 seconds.
			Con_DPrintf("Couldn't alloc a high priority TENT!\n");
			return NULL;
		}
	}

	CL_TempEntPrepare(pTemp, model, localClient);
	pTemp->priority = TENTPRIORITY_HIGH;

	VectorCopy(org, pTemp->entity.origin);

	return pTemp;
}

/*
=================
CL_TempEntPlaySound

Play sound when temp ent collides with something
=================
*/
void CL_TempEntPlaySound( TEMPENTITY* pTemp, float damp, int localClient )
{
	sfx_t* rgsfx[6];
	int i;
	float fvol;
	int fShell = FALSE;
	int zvel;

	Q_memset(rgsfx, 0, sizeof(rgsfx));

	switch (pTemp->hitSound)
	{
	default:
		return;	// null sound

	case BOUNCE_GLASS:
		i = 3;
		fvol = 0.8f;
		rgsfx[0] = cl_sfx_glass1;
		rgsfx[1] = cl_sfx_glass2;
		rgsfx[2] = cl_sfx_glass3;
		break;

	case BOUNCE_METAL:
		i = 3;
		fvol = 0.8f;
		rgsfx[0] = cl_sfx_metal1;
		rgsfx[1] = cl_sfx_metal2;
		rgsfx[2] = cl_sfx_metal3;
		break;

	case BOUNCE_FLESH:
		i = 6;
		fvol = 0.8f;
		rgsfx[0] = cl_sfx_flesh1;
		rgsfx[1] = cl_sfx_flesh2;
		rgsfx[2] = cl_sfx_flesh3;
		rgsfx[3] = cl_sfx_flesh4;
		rgsfx[4] = cl_sfx_flesh5;
		rgsfx[5] = cl_sfx_flesh6;
		break;

	case BOUNCE_WOOD:
		i = 3;
		fvol = 0.8f;
		rgsfx[0] = cl_sfx_wood1;
		rgsfx[1] = cl_sfx_wood2;
		rgsfx[2] = cl_sfx_wood3;
		break;

	case BOUNCE_SHRAP:
		i = 5;
		fvol = 0.8f;
		rgsfx[0] = cl_sfx_ric1;
		rgsfx[1] = cl_sfx_ric2;
		rgsfx[2] = cl_sfx_ric3;
		rgsfx[3] = cl_sfx_ric4;
		rgsfx[4] = cl_sfx_ric5;
		break;

	case BOUNCE_SHELL:
		i = 3;
		fvol = 0.8f;
		rgsfx[0] = cl_sfx_pl_shell1;
		rgsfx[1] = cl_sfx_pl_shell2;
		rgsfx[2] = cl_sfx_pl_shell3;
		fShell = TRUE; // shell casings have different playback parameters
		break;

	case BOUNCE_CONCRETE:
		i = 3;
		fvol = 0.8f;
		rgsfx[0] = cl_sfx_concrete1;
		rgsfx[1] = cl_sfx_concrete2;
		rgsfx[2] = cl_sfx_concrete3;
		break;

	case BOUNCE_SHOTSHELL:
		i = 3;
		fvol = 0.5f;
		rgsfx[0] = cl_sfx_sshell1;
		rgsfx[1] = cl_sfx_sshell2;
		rgsfx[2] = cl_sfx_sshell3;
		fShell = TRUE; // shell casings have different playback parameters
		break;
	}

	zvel = abs(ENT_BASELINE(&pTemp->entity)->origin[2]);

	// only play one out of every n

	if (fShell)
	{
		// play first bounce, then 1 out of 3
		if (zvel < 200 && RandomLong(0, 3))
			return;
	}
	else
	{
		if (RandomLong(0, 5))
			return;
	}

	if (damp > 0)
	{
		int pitch;

		if (fShell)
		{
			fvol *= min(1.0f, ((float)zvel) / 350.0f);
		}
		else
		{
			fvol *= min(1.0f, ((float)zvel) / 450.0f);
		}

		if (!RandomLong(0, 3) && !fShell)
		{
			pitch = RandomLong(90, 124);
		}
		else
		{
			pitch = PITCH_NORM;
		}

		S_StartDynamicSound(-1, CHAN_AUTO, rgsfx[RandomLong(0, i - 1)], pTemp->entity.origin,
			fvol, 1.0f, 0, pitch, localClient);
	}
}

/*
=============
CL_AddVisibleEntity

Adds a client entity to the list of visible entities if it's within the PVS
=============
*/
int CL_AddVisibleEntity( cl_entity_t* pEntity, int localClient )
{
	int i;
	vec3_t mins, maxs;

	if (!pEntity->model)
		return 0;

	if (cl_numvisedicts[localClient] >= MAX_VISEDICTS)
		return 0; // object list is full

	for (i = 0; i < 3; i++)
	{
		mins[i] = pEntity->origin[i] + pEntity->model->mins[i];
		maxs[i] = pEntity->origin[i] + pEntity->model->maxs[i];
	}

	// does the box intersect a visible leaf?
	if (PVSNode(cl[localClient].worldmodel->nodes, mins, maxs, localClient))
	{
		pEntity->index = -1;

		memcpy(&cl_visedicts[localClient][cl_numvisedicts[localClient]], pEntity, sizeof(cl_entity_t));
		cl_numvisedicts[localClient]++;

		return TRUE;
	}

	return FALSE;
}

/*
=============
CL_UpdateTEnts

Simulation and cleanup of temporary entities
=============
*/
void CL_TempEntUpdate( int localClient )
{
	static int gTempEntFrame = 0;
	int			i;
	TEMPENTITY* pTemp, * pnext, * pprev;
	float		freq, gravity, gravitySlow, life, fastFreq;
	float		frametime;

	// Nothing to simulate
	if (!gpTempEntActive[localClient])
		return;

	// Don't simulate while loading
	if (!cl[localClient].worldmodel)
		return;

	// !!!BUGBUG	-- This needs to be time based
	gTempEntFrame = (gTempEntFrame + 1) & 31;

	frametime = cl[localClient].time - cl[localClient].oldtime;

	pTemp = gpTempEntActive[localClient];

	// !!! Don't simulate while paused....  This is sort of a hack, revisit.
	if (frametime == 0)
	{
		while (pTemp)
		{
			CL_AddVisibleEntity(&pTemp->entity, localClient);
			pTemp = pTemp->next;
		}

		return;
	}

	pprev = NULL;
	freq = cl[localClient].time * 0.01f;
	fastFreq = cl[localClient].time * 5.5f;
	gravity = -frametime * sv_gravity.value;
	gravitySlow = gravity * 0.5f;

	while (pTemp)
	{
		int active;

		active = 1;

		life = pTemp->die - cl[localClient].time;
		pnext = pTemp->next;

		if (life < 0)
		{
			if (pTemp->flags & FTENT_FADEOUT)
			{
				if (pTemp->entity.rendermode == kRenderNormal)
					pTemp->entity.rendermode = kRenderTransTexture;
				pTemp->entity.renderamt = ENT_BASELINE(&pTemp->entity)->renderamt * (1 + life * pTemp->fadeSpeed);
				if (pTemp->entity.renderamt <= 0)
					active = 0;

			}
			else
				active = 0;
		}
		if (!active)		// Kill it
		{
			if (pTemp->flags & FTENT_GIB)
				gNumTempGibs[localClient]--;

			pTemp->next = gpTempEntFree[localClient];
			gpTempEntFree[localClient] = pTemp;
			if (!pprev)	// Deleting at head of list
				gpTempEntActive[localClient] = pnext;
			else
				pprev->next = pnext;
		}
		else
		{
			pprev = pTemp;

			VectorCopy(pTemp->entity.origin, pTemp->entity.prevorigin);

			if (pTemp->flags & FTENT_PLYRATTACHMENT)
			{
				cl_entity_t* pClient;

				pClient = CL_ENTITY(pTemp->clientIndex, localClient);

				VectorAdd(pClient->origin, pTemp->tentOffset, pTemp->entity.origin);
			}
			else if (pTemp->flags & FTENT_SINEWAVE)
			{
				pTemp->x += ENT_BASELINE(&pTemp->entity)->origin[0] * frametime;
				pTemp->y += ENT_BASELINE(&pTemp->entity)->origin[1] * frametime;

				pTemp->entity.origin[0] = pTemp->x + sinf(ENT_BASELINE(&pTemp->entity)->origin[2] + cl[localClient].time * pTemp->entity.prevframe) * (10 * pTemp->entity.scale);
				pTemp->entity.origin[1] = pTemp->y + sinf(ENT_BASELINE(&pTemp->entity)->origin[2] + fastFreq + 0.7f) * (8 * pTemp->entity.scale);
				pTemp->entity.origin[2] += ENT_BASELINE(&pTemp->entity)->origin[2] * frametime;
			}
			else if (pTemp->flags & FTENT_SPIRAL)
			{
				float s, c;

				s = sinf(ENT_BASELINE(&pTemp->entity)->origin[2] + fastFreq);
				c = cosf(ENT_BASELINE(&pTemp->entity)->origin[2] + fastFreq);

				pTemp->entity.origin[0] += ENT_BASELINE(&pTemp->entity)->origin[0] * frametime + 8 * sinf(cl[localClient].time * 20 + (int)pTemp);
				pTemp->entity.origin[1] += ENT_BASELINE(&pTemp->entity)->origin[1] * frametime + 4 * sinf(cl[localClient].time * 30 + (int)pTemp);
				pTemp->entity.origin[2] += ENT_BASELINE(&pTemp->entity)->origin[2] * frametime;
			}
			else
			{
				for (i = 0; i < 3; i++)
					pTemp->entity.origin[i] += ENT_BASELINE(&pTemp->entity)->origin[i] * frametime;
			}

			if (pTemp->flags & FTENT_SPRANIMATE)
			{
				pTemp->entity.frame += frametime * pTemp->entity.framerate;
				if (pTemp->entity.frame >= pTemp->frameMax)
				{
					pTemp->entity.frame = pTemp->entity.frame - (int)(pTemp->entity.frame);

					if (!(pTemp->flags & FTENT_SPRANIMATELOOP))
					{
						// this animating sprite isn't set to loop, so destroy it.
						pTemp->die = cl[localClient].time;
						pTemp = pnext;
						continue;
					}
				}
			}
			else if (pTemp->flags & FTENT_SPRCYCLE)
			{
				pTemp->entity.frame += frametime * 10;
				if (pTemp->entity.frame >= pTemp->frameMax)
				{
					pTemp->entity.frame = pTemp->entity.frame - (int)(pTemp->entity.frame);
				}
			}

// Experiment
#if 0
			if (pTemp->flags & FTENT_SCALE)
				pTemp->entity.scale += 20.0f * (frametime / pTemp->entity.scale);
#endif

			if (pTemp->flags & FTENT_ROTATE)
			{
				pTemp->entity.angles[0] += ENT_BASELINE(&pTemp->entity)->angles[0] * frametime;
				pTemp->entity.angles[1] += ENT_BASELINE(&pTemp->entity)->angles[1] * frametime;
				pTemp->entity.angles[2] += ENT_BASELINE(&pTemp->entity)->angles[2] * frametime;
			}

			if (pTemp->flags & (FTENT_COLLIDEALL | FTENT_COLLIDEWORLD))
			{
				vec3_t	traceNormal;
				float	traceFraction = 1;

				if (pTemp->flags & FTENT_COLLIDEALL)
				{
					pmtrace_t pmtrace;

					pmove[localClient].usehull = 2;
					pmtrace = PM_PlayerMove(pTemp->entity.prevorigin, pTemp->entity.origin, PM_STUDIO_BOX, localClient);

					// Make sure it didn't bump into itself... (?!?)
					if (pmtrace.fraction != 1 && (pmtrace.ent == 0 ||
						pmove[localClient].physents[pmtrace.ent].info != pTemp->clientIndex))
					{
						traceFraction = pmtrace.fraction;
						VectorCopy(pmtrace.plane.normal, traceNormal);
					}
				}
				else if (pTemp->flags & FTENT_COLLIDEWORLD)
				{
					trace_t trace;

					memset(&trace, 0, sizeof(trace));
					trace.fraction = 1.0f;
					trace.allsolid = TRUE;
					SV_RecursiveHullCheck(cl[localClient].worldmodel->hulls, cl[localClient].worldmodel->hulls[0].firstclipnode, 0.0f, 1.0f,
						pTemp->entity.prevorigin, pTemp->entity.origin, &trace);

					if (trace.fraction != 1)
					{
						traceFraction = trace.fraction;
						VectorCopy(trace.plane.normal, traceNormal);
					}
				}

				if (traceFraction != 1)	// Decent collision now, and damping works
				{
					float damp, proj;

					// Place at contact point
					VectorMA(pTemp->entity.prevorigin, traceFraction * frametime, ENT_BASELINE(&pTemp->entity)->origin, pTemp->entity.origin);
					// Damp velocity
					damp = pTemp->bounceFactor;
					if (pTemp->flags & (FTENT_GRAVITY | FTENT_SLOWGRAVITY))
					{
						damp *= 0.5f;
						if (traceNormal[2] > 0.9f)		// Hit floor?
						{
							if (ENT_BASELINE(&pTemp->entity)->origin[2] <= 0 && ENT_BASELINE(&pTemp->entity)->origin[2] >= gravity * 3)
							{
								damp = 0;
								pTemp->flags &= ~(FTENT_ROTATE | FTENT_GRAVITY | FTENT_SLOWGRAVITY | FTENT_COLLIDEWORLD | FTENT_SMOKETRAIL);
								pTemp->entity.angles[0] = 0;
								pTemp->entity.angles[2] = 0;
							}
						}
					}

					if (pTemp->hitSound)
					{
						CL_TempEntPlaySound(pTemp, damp, localClient);
					}

					if (pTemp->flags & FTENT_COLLIDEKILL)
					{
						// die on impact
						pTemp->flags &= ~FTENT_FADEOUT;
						pTemp->die = cl[localClient].time;
					}
					else
					{
						// Reflect velocity
						if (damp != 0)
						{
							proj = DotProduct(ENT_BASELINE(&pTemp->entity)->origin, traceNormal);
							VectorMA(ENT_BASELINE(&pTemp->entity)->origin, -proj * 2, traceNormal, ENT_BASELINE(&pTemp->entity)->origin);
							// Reflect rotation (fake)

							pTemp->entity.angles[1] = -pTemp->entity.angles[1];
						}

						if (damp != 1)
						{
							VectorScale(ENT_BASELINE(&pTemp->entity)->origin, damp, ENT_BASELINE(&pTemp->entity)->origin);
							VectorScale(pTemp->entity.angles, 0.9f, pTemp->entity.angles);
						}
					}
				}
			}

			if (pTemp->flags & FTENT_FLICKER && gTempEntFrame == pTemp->entity.effects)
			{
				dlight_t* dl = CL_AllocDlight(0);

				VectorCopy(pTemp->entity.origin, dl->origin);
				dl->radius = 60;
				dl->color.r = 255;
				dl->color.g = 120;
				dl->color.b = 0;
				// die on next frame
				dl->die = cl[localClient].time + 0.01f;
			}

			if (pTemp->flags & FTENT_SMOKETRAIL)
			{
				R_RocketTrail(pTemp->entity.prevorigin, pTemp->entity.origin, 1, localClient);
			}

			if (pTemp->flags & FTENT_GRAVITY)
				ENT_BASELINE(&pTemp->entity)->origin[2] += gravity;
			else if (pTemp->flags & FTENT_SLOWGRAVITY)
				ENT_BASELINE(&pTemp->entity)->origin[2] += gravitySlow;

			// Cull to PVS (not frustum cull, just PVS)
			if (!CL_AddVisibleEntity(&pTemp->entity, localClient))
			{
				if (!(pTemp->flags & FTENT_PERSIST))
				{
					pTemp->die = cl[localClient].time; // If we can't draw it this frame, just dump it.
					pTemp->flags &= ~FTENT_FADEOUT; // Don't fade out, just die
				}
			}
		}
		pTemp = pnext;
	}
}

/*
================
CL_FxBlend

================
*/
int CL_FxBlend( cl_entity_t* ent )
{
	int blend = 0;
	float offset;

	offset = ent->index * 363.0f;	// Use ent index to de-sync these fx

	switch (ent->renderfx)
	{
	case kRenderFxPulseSlow:
		blend = ent->renderamt + sinf(cl[0].time * 2.0f + offset) * 16.0f;
		break;
	case kRenderFxPulseFast:
		blend = ent->renderamt + sinf(cl[0].time * 8.0f + offset) * 16.0f;
		break;
	case kRenderFxPulseSlowWide:
		blend = ent->renderamt + sinf(cl[0].time * 2.0f + offset) * 64.0f;
		break;
	case kRenderFxPulseFastWide:
		blend = ent->renderamt + sinf(cl[0].time * 8.0f + offset) * 64.0f;
		break;
	case kRenderFxFadeSlow:
		if (ent->renderamt > 0)
			ent->renderamt -= 1;
		else
			ent->renderamt = 0;

		blend = ent->renderamt;
		break;
	case kRenderFxFadeFast:
		if (ent->renderamt > 3)
			ent->renderamt -= 4;
		else
			ent->renderamt = 0;

		blend = ent->renderamt;
		break;
	case kRenderFxSolidSlow:
		if (ent->renderamt < 255)
			ent->renderamt += 1;
		else
			ent->renderamt = 255;

		blend = ent->renderamt;
		break;
	case kRenderFxSolidFast:
		if (ent->renderamt < 252)
			ent->renderamt += 4;
		else
			ent->renderamt = 255;

		blend = ent->renderamt;
		break;
	case kRenderFxStrobeSlow:
		blend = (int)sinf(cl[0].time * 4.0f + offset) * 20;
		if (blend < 0)
			blend = 0;
		else
			blend = ent->renderamt;
		break;
	case kRenderFxStrobeFast:
		blend = (int)sinf(cl[0].time * 16.0f + offset) * 20;
		if (blend < 0)
			blend = 0;
		else
			blend = ent->renderamt;
		break;

	case kRenderFxStrobeFaster:
		blend = (int)sinf(cl[0].time * 36.0f + offset) * 20;
		if (blend < 0)
			blend = 0;
		else
			blend = ent->renderamt;
		break;

	case kRenderFxFlickerSlow:
		blend = (int)(sinf(cl[0].time * 17.0f + offset) + sinf(cl[0].time * 2.0f)) * 20;
		if (blend < 0)
			blend = 0;
		else
			blend = ent->renderamt;
		break;

	case kRenderFxFlickerFast:
		blend = (int)(sinf(cl[0].time * 23.0f + offset) + sinf(cl[0].time * 16.0f)) * 20;
		if (blend < 0)
			blend = 0;
		else
			blend = ent->renderamt;
		break;
	case kRenderFxDistort:
	case kRenderFxHologram:
		{
			vec3_t tmp;
			float dist;

			VectorSubtract(ent->origin, r_origin, tmp);

			dist = DotProduct(vpn, tmp);
			if (ent->renderfx == kRenderFxDistort)
				dist = 1.0f;

			if (dist > 0.0f)
			{
				ent->renderamt = 180;

				if (dist > 100)
				{
					blend = RandomLong(-32, 31) + (1 - (dist - 100) * 0.0025f) * 180;
				}
				else
				{
					blend = RandomLong(-32, 31) + 180;
				}
			}
			else
			{
				blend = 0;
			}
		}
		break;
	default:
		blend = ent->renderamt;
		break;
	}

	// clamp it
	if (blend > 255)
		blend = 255;
	else if (blend < 0)
		blend = 0;

	return blend;
}

/*
====================
CL_FxTransform

====================
*/
void CL_FxTransform( cl_entity_t* ent, float* transform )
{
	switch (ent->renderfx)
	{
		case kRenderFxDistort:
		case kRenderFxHologram:
			if (RandomLong(0, 49) == 0)
			{
				int axis = RandomLong(0, 1);

				if (axis == 1) // Choose between x & z
					axis = 2;
				VectorScale(&transform[axis * 4], RandomFloat(1, 1.484f), &transform[axis * 4]);
			}
			else if (RandomLong(0, 49) == 0)
			{
				float offset;
				int axis = RandomLong(0, 1);

				if (axis == 1) // Choose between x & z
					axis = 2;
				offset = RandomFloat(-10, 10);
				transform[(RandomLong(0, 2) * 4) + 3] += offset;
			}
			break;

		case kRenderFxExplode:
			{
				float scale;

				scale = 1.0f + (cl[0].time - ent->animtime) * 10.0f;
				if (scale > 2)	// Don't blow up more than 200%
					scale = 2;

				transform[1] *= scale;
				transform[5] *= scale;
				transform[9] *= scale;
			}
			break;
	}
}

/*
============
CL_FxFades
============
*/
int CL_FxFades( int renderfx )
{
	return renderfx >= kRenderFxFadeSlow && renderfx <= kRenderFxSolidFast;
}

/*
=============================================================

  SPRITE MODELS

=============================================================
*/

/*
=================
R_GetSpriteAxes

Determine sprite orientation axes
=================
*/
void R_GetSpriteAxes( cl_entity_t* pEntity, int type, float* forward, float* right, float* up )
{
	int i;
	float dot;
	float angle;
	float sr, cr;
	vec3_t tvec;

	// Automatically roll parallel sprites if requested
	if (pEntity->angles[2] != 0 && type == SPR_VP_PARALLEL)
	{
		type = SPR_VP_PARALLEL_ORIENTED;
	}

	switch (type)
	{
		case SPR_FACING_UPRIGHT:
		{
			// generate the sprite's axes, with r_vup straight up in worldspace.
			// This will not work if the view direction is very close to straight up or
			// down, because the cross product will be between two nearly parallel
			// vectors and starts to approach an undefined state, so we don't draw if
			// the two vectors are less than 1 degree apart
			tvec[0] = -modelorg[0];
			tvec[1] = -modelorg[1];
			tvec[2] = -modelorg[2];
			VectorNormalize(tvec);
			dot = tvec[2];
			if (dot > 0.999848f || dot < -0.999848f)	// cos(1 degree) = 0.999848
				return;
			up[0] = 0;
			up[1] = 0;
			up[2] = 1;
			right[0] = tvec[1];
			right[1] = -tvec[0];
			right[2] = 0;
			VectorNormalize(right);
			forward[0] = -right[1];
			forward[1] = right[0];
			forward[2] = 0;
		}
		break;

		case SPR_VP_PARALLEL:
		{
			// generate the sprite's axes, completely parallel to the viewplane. There
			// are no problem situations, because the sprite is always in the same
			// position relative to the viewer
			for (i = 0; i < 3; i++)
			{
				up[i] = vup[i];
				right[i] = vright[i];
				forward[i] = vpn[i];
			}
		}
		break;

		case SPR_VP_PARALLEL_UPRIGHT:
		{
			// generate the sprite's axes, with vup straight up in worldspace.
			// This will not work if the view direction is very close to straight up or
			// down, because the cross product will be between two nearly parallel
			// vectors and starts to approach an undefined state, so we don't draw if
			// the two vectors are less than 1 degree apart
			dot = vpn[2];
			if (dot > 0.999848f || dot < -0.999848f)
				return;
			up[0] = 0;
			up[1] = 0;
			up[2] = 1;
			right[0] = vpn[1];
			right[1] = -vpn[0];
			right[2] = 0;
			VectorNormalize(right);
			forward[0] = -right[1];
			forward[1] = right[0];
			forward[2] = 0;
		}
		break;

		case SPR_ORIENTED:
		{
			// generate the sprite's axes, according to the sprite's world orientation
			AngleVectors(pEntity->angles, forward, right, up);
		}
		break;

		case SPR_VP_PARALLEL_ORIENTED:
		{
			// generate the sprite's axes, parallel to the viewplane, but rotated in
			// that plane around the center according to the sprite entity's roll
			// angle. So vpn stays the same, but vright and vup rotate
			angle = currententity->angles[ROLL] * ((float)M_PI * 2 / 360.0f);
			sr = sinf(angle);
			cr = cosf(angle);

			for (i = 0; i < 3; i++)
			{
				forward[i] = vpn[i];
				right[i] = vright[i] * cr + vup[i] * sr;
				up[i] = vright[i] * -sr + vup[i] * cr;
			}
		}
		break;

		default:
			Sys_Error("R_DrawSprite: Bad sprite type %d", type);
			break;
	}
}

/*
=================
R_SpriteColor

=================
*/
void R_SpriteColor( colorVec* pColor, cl_entity_t* pEntity, int alpha )
{
	int a;

	if ((pEntity->rendermode == kRenderTransAdd) || (pEntity->rendermode == kRenderGlow))
	{
		a = alpha;
	}
	else
	{
		a = 256;
	}

	if ((pEntity->rendercolor.r == 0) && (pEntity->rendercolor.g == 0) && (pEntity->rendercolor.b == 0))
	{
		pColor->r = pColor->g = pColor->b = (255 * a) / 256;
	}
	else
	{
		pColor->r = (pEntity->rendercolor.r * a) / 256;
		pColor->g = (pEntity->rendercolor.g * a) / 256;
		pColor->b = (pEntity->rendercolor.b * a) / 256;
	}
}

/*
=================
R_GetAttachmentPoint

=================
*/
float* R_GetAttachmentPoint( int entity, int attachment, int localClient )
{
	cl_entity_t* pEntity;

	pEntity = CL_ENTITY(entity, localClient);

	if (attachment)
		return pEntity->attachment[attachment - 1];

	return pEntity->origin;
}

/*
===============
R_ExtremeFunnelSprite
===============
*/
void R_ExtremeFunnelSprite( float* org, int modelIndex, int reverse, int count, float* angles, int localClient )
{
	TEMPENTITY* pTemp;
	int				i, j, k;
	int				step, extent;
	float			flDist, vel;
	vec3_t			dir, dest;
	vec3_t			forward, right, up;
	float			scale;
	model_t* model;
	int				frameCount;

	if (!modelIndex)
	{
		Con_Printf("No modelindex for funnel!!\n");
		return;
	}

	model = cl[localClient].model_precache[modelIndex];
	if (!model)
	{
		Con_Printf("No model %d!\n", modelIndex);
		return;
	}

	frameCount = ModelFrameCount(model);

	AngleVectors(angles, forward, right, up);

	if (count == 255)
		step = 127;
	else if (count <= 0)
		step = 1;
	else
		step = count * 4;

	extent = count * 2;
	if (count == 1)
		step = extent * 10;

	for (i = -extent; i <= extent; i += step)
	{
		for (j = -extent; j <= extent; j += step)
		{
			pTemp = CL_TempEntAlloc(org, model, localClient);
			if (!pTemp)
				return;

			if (reverse)
			{
				VectorCopy(org, pTemp->entity.origin);

				for (k = 0; k < 3; k++)
					dest[k] = org[k] + RandomFloat(-60, 60);

				VectorMA(dest, RandomFloat(0, 500), forward, dest);
				scale = RandomFloat(-500, 500);
				VectorMA(dest, scale, right, dest);
				scale = RandomFloat(-500, 500);
				VectorMA(dest, scale, up, dest);

				// send particle heading to dest at a random speed
				VectorSubtract(dest, pTemp->entity.origin, dir);

				vel = dest[2] / 8;// velocity based on how far particle has to travel away from org
			}
			else
			{
				pTemp->entity.origin[0] = org[0] + i;
				pTemp->entity.origin[1] = org[1] + j;
				pTemp->entity.origin[2] = org[2] + RandomFloat(-400, 400);

				// send particle heading to org at a random speed
				VectorSubtract(org, pTemp->entity.origin, dir);

				vel = pTemp->entity.origin[2] / 8;// velocity based on how far particle starts from org
			}

			pTemp->entity.rendermode = kRenderTransAdd;
			pTemp->entity.renderfx = kRenderFxNoDissipation;
			pTemp->entity.renderamt = 200;
			ENT_BASELINE(&pTemp->entity)->renderamt = 200;

			pTemp->frameMax = frameCount;
			pTemp->entity.framerate = RandomFloat(0.1f, 0.4f);
			pTemp->flags = FTENT_ROTATE | FTENT_FADEOUT;

			flDist = VectorNormalize(dir);	// save the distance

			if (vel < 64)
			{
				vel = 64;
			}

			vel += RandomFloat(64, 178);
			VectorScale(dir, vel, ENT_BASELINE(&pTemp->entity)->origin);

			pTemp->fadeSpeed = 2.0f;
			pTemp->die = cl[localClient].time + (flDist / vel) - 0.5f;
		}
	}
}
