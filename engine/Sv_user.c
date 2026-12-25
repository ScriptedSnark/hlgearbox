// sv_user.c -- server code for moving users

#include <math.h>
#include <stdio.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "eiface.h"
#include "client.h"
#include "cmd.h"
#include "console.h"
#include "crc.h"
#include "cvar.h"
#include "host.h"
#include "info.h"
#include "keys.h"
#include "mathlib.h"
#include "pmove.h"
#include "pr_edict.h"
#include "r_studio.h"
#include "server.h"
#include "sv_phys.h"
#include "sys.h"
#include "usermsg.h"
#include "view.h"
#include "world.h"

#define	ON_EPSILON	0.1f

#define COMMAND_STATUS_NORMAL		0
#define COMMAND_STATUS_CLIENT		1
#define COMMAND_STATUS_PRIVILEGED	2

edict_t* sv_player;

usercmd_t	sv_cmd;

cvar_t	sv_idealpitchscale = { "sv_idealpitchscale", "0.8" };
cvar_t	edgefriction = { "edgefriction", "2", FCVAR_SERVER };
cvar_t	sv_maxspeed = { "sv_maxspeed", "320", FCVAR_SERVER };
cvar_t	sv_accelerate = { "sv_accelerate", "10", FCVAR_SERVER };

#define MAX_FORWARD	6

/*
================
SV_SetIdealPitch
================
*/
void SV_SetIdealPitch( void )
{
	float	angleval, sinval, cosval;
	trace_t	tr;
	vec3_t	top, bottom;
	float	z[MAX_FORWARD];
	int		i, j;
	int		step, dir, steps;

	if (!((int)sv_player->v.flags & FL_ONGROUND))
		return;

	angleval = sv_player->v.angles[YAW] * M_PI * 2 / 360;
	sinval = sinf(angleval);
	cosval = cosf(angleval);

	for (i = 0; i < MAX_FORWARD; i++)
	{
		top[0] = sv_player->v.origin[0] + cosval * (i + 3) * 12;
		top[1] = sv_player->v.origin[1] + sinval * (i + 3) * 12;
		top[2] = sv_player->v.origin[2] + sv_player->v.view_ofs[2];

		bottom[0] = top[0];
		bottom[1] = top[1];
		bottom[2] = top[2] - 160;

		tr = SV_Move(top, vec3_origin, vec3_origin, bottom, MOVE_NOMONSTERS, sv_player, FALSE);
		if (tr.allsolid)
			return;	// looking at a wall, leave ideal the way is was

		if (tr.fraction == 1)
			return;	// near a dropoff

		z[i] = top[2] + tr.fraction * (bottom[2] - top[2]);
	}

	dir = 0;
	steps = 0;
	for (j = 1; j < i; j++)
	{
		step = z[j] - z[j - 1];
		if (step > -ON_EPSILON && step < ON_EPSILON)
			continue;

		if (dir && (step - dir > ON_EPSILON || step - dir < -ON_EPSILON))
			return;		// mixed changes

		steps++;
		dir = step;
	}

	if (!dir)
	{
		sv_player->v.idealpitch = 0;
		return;
	}

	if (steps < 2)
		return;
	sv_player->v.idealpitch = -dir * sv_idealpitchscale.value;
}

/*
==============
DropPunchAngle
==============
*/
void DropPunchAngle( float frametime )
{
	float	len;

	len = VectorNormalize(sv_player->v.punchangle);

	len -= (len * 0.5f + 10.0f) * frametime;
	if (len < 0)
		len = 0;
	VectorScale(sv_player->v.punchangle, len, sv_player->v.punchangle);
}

/*
===========
SV_PreRunCmd
===========
Done before running a player command.  Clears the touch array
*/
byte* g_playertouch = NULL;
int sv_playertouchbytes = 0;

/*
============
SV_PreRunCmd
============
*/
void SV_PreRunCmd( void )
{
	if (g_playertouch)
		memset(g_playertouch, 0, sv_playertouchbytes);
}

//============================================================================

vec3_t	pmove_mins, pmove_maxs;

/*
====================
AddLinksToPmove

====================
*/
void AddLinksToPmove( areanode_t* node, int localClient )
{
	link_t* l, * next;
	edict_t* check;
	int			i;
	physent_t* pe;

	// touch linked edicts
	for (l = node->solid_edicts.next; l != &node->solid_edicts; l = next)
	{
		next = l->next;
		check = STRUCT_FROM_LINK(l, edict_t, area);

		if (check->v.owner == sv_player)
			continue;		// player's own missile
		if (check->v.solid == SOLID_BSP
			|| check->v.solid == SOLID_BBOX
			|| check->v.solid == SOLID_SLIDEBOX
			|| check->v.solid == SOLID_NOT)
		{
			if (check->v.solid == SOLID_NOT && (check->v.skin == 0 || check->v.modelindex == 0))
				continue;
			if ((check->v.flags & FL_MONSTERCLIP) && check->v.solid == SOLID_BSP)
				continue;		// ignore monsterclip brushes
			if (check == sv_player)
				continue;

			for (i = 0; i < 3; i++)
				if (check->v.absmin[i] > pmove_maxs[i]
				|| check->v.absmax[i] < pmove_mins[i])
					break;
			if (i != 3)
				continue;

			if (pmove[localClient].numphysent >= MAX_PHYSENTS)
			{
				Con_DPrintf("Too many physents on server playermove link adding...\n");
				return;
			}

			if (check->v.flags & FL_SPECTATOR)
				continue;

			if (check->v.solid == SOLID_NOT && check->v.skin == CONTENTS_LADDER)
			{
				if (pmove[localClient].nummoveent >= MAX_MOVEENTS)
				{
					Con_DPrintf("Too many physents on server playermove link adding...\n");
					return;
				}

				pe = &pmove[localClient].moveents[pmove[localClient].nummoveent];
				pmove[localClient].nummoveent++;
			}
			else
			{
				pe = &pmove[localClient].physents[pmove[localClient].numphysent];
				pmove[localClient].numphysent++;
			}

			VectorCopy(check->v.origin, pe->origin);
			VectorCopy(check->v.angles, pe->angles);
			pe->info = NUM_FOR_EDICT(check);
			pe->rendermode = check->v.rendermode;
			pe->studiomodel = NULL;
			if (check->v.solid == SOLID_BSP)
			{
				pe->model = sv.models[check->v.modelindex];
			}
			else if (check->v.solid != SOLID_NOT)
			{
				pe->model = NULL;

				if (check->v.solid == SOLID_BBOX)
				{
					model_t* pModel;

					if (check->v.modelindex)
						pModel = sv.models[(int)(check->v.modelindex)];
					else
						pModel = NULL;

					if (pModel && (pModel->flags & STUDIO_TRACE_HITBOX))
						pe->studiomodel = pModel;
				}

				VectorCopy(check->v.mins, pe->mins);
				VectorCopy(check->v.maxs, pe->maxs);
			}
			else
			{
				if (check->v.modelindex)
					pe->model = sv.models[(int)(check->v.modelindex)];
				else
					pe->model = NULL;
			}

			pe->solid = check->v.solid;
			pe->skin = check->v.skin;
			pe->frame = check->v.frame;
			pe->sequence = check->v.sequence;
			memcpy(pe->controller, check->v.controller, 4);
			memcpy(pe->blending, check->v.blending, 2);
		}
	}

// recurse down both sides
	if (node->axis == -1)
		return;

	if (pmove_maxs[node->axis] > node->dist)
		AddLinksToPmove(node->children[0], localClient);
	if (pmove_mins[node->axis] < node->dist)
		AddLinksToPmove(node->children[1], localClient);
}

/*
================
SV_PlayerRunThink

Runs the player's thinking code
=============
*/
qboolean SV_PlayerRunThink( edict_t* ent, float frametime, float clienttimebase )
{
	float thinktime;

	if (!(ent->v.flags & FL_KILLME))
	{
		thinktime = ent->v.nextthink;
		if (thinktime <= 0 || thinktime > clienttimebase + frametime)
			return TRUE;

		if (thinktime < clienttimebase)
			thinktime = clienttimebase;

		ent->v.nextthink = 0;
		gGlobalVariables.time = thinktime;
		gEntityInterface.pfnThink(ent);
	}

	if (ent->v.flags & FL_KILLME)
		ED_Free(ent);

	if (ent->free)
		return FALSE;

	return TRUE;
}

/*
===========
SV_RunCmd
===========
*/
void SV_RunCmd( usercmd_t* ucmd, int localClient )
{
	edict_t* ent;
	trace_t		trace;
	pmtrace_t* touch;
	int			i, n;
	float		oldmsec;
	float		frametime;
	float		length;
	cvar_t* rollangle, * rollspeed;

	sv_cmd = *ucmd;

	// chop up very long commands
	if (sv_cmd.msec > 50)
	{
		oldmsec = ucmd->msec;
		sv_cmd.msec = oldmsec / 2;
		SV_RunCmd(&sv_cmd, localClient);
		sv_cmd.msec = oldmsec / 2;
		sv_cmd.impulse = 0;
		SV_RunCmd(&sv_cmd, localClient);
		return;
	}

	frametime = ucmd->msec * 0.001f;

	DropPunchAngle(frametime);

	VectorCopy(vec3_origin, sv_player->v.clbasevelocity);

	if (sv_player->v.fixangle == 0)
		VectorCopy(ucmd->angles, sv_player->v.v_angle);

	sv_player->v.button = ucmd->buttons;
	if (ucmd->impulse)
		sv_player->v.impulse = ucmd->impulse;

	// Checks if an entity is standing on a moving entity to adjust the velocity
	if (sv_player->v.flags & FL_ONGROUND)
	{
		edict_t* groundentity;

		groundentity = sv_player->v.groundentity;
		if (groundentity)
		{
			if (groundentity->v.flags & FL_CONVEYOR)
			{
				if (sv_player->v.flags & FL_BASEVELOCITY)
				{
					VectorMA(sv_player->v.basevelocity, groundentity->v.speed, groundentity->v.movedir, sv_player->v.basevelocity);
				}
				else
				{
					VectorScale(groundentity->v.movedir, groundentity->v.speed, sv_player->v.basevelocity);
				}
				sv_player->v.flags |= FL_BASEVELOCITY;
			}
		}
	}

	if (!(sv_player->v.flags & FL_BASEVELOCITY))
	{
		// Apply momentum (add in half of the previous frame of velocity first)
		VectorMA(sv_player->v.velocity, 1.0f + (frametime * 0.5f), sv_player->v.basevelocity, sv_player->v.velocity);
		VectorCopy(vec3_origin, sv_player->v.basevelocity);
	}

	sv_player->v.flags &= ~FL_BASEVELOCITY;

	if (!host_client->spectator)
	{
		gGlobalVariables.time = host_client->svtimebase;
		gEntityInterface.pfnPlayerPreThink(sv_player);

		SV_PlayerRunThink(sv_player, frametime, host_client->svtimebase);
	}

	host_client->svtimebase += frametime;

	pmove[localClient].usehull = 0;

	if (host_client->maxspeed)
	{
		float maxspeed;

		maxspeed = host_client->maxspeed;
		if (maxspeed >= sv_maxspeed.value)
			maxspeed = sv_maxspeed.value;
		pmove[localClient].maxspeed = maxspeed;
	}
	else
	{
		pmove[localClient].maxspeed = sv_maxspeed.value;
	}

	length = sqrtf(sv_cmd.forwardmove * sv_cmd.forwardmove + sv_cmd.sidemove * sv_cmd.sidemove + sv_cmd.upmove * sv_cmd.upmove);
	if (length > pmove[localClient].maxspeed)
	{
		sv_cmd.forwardmove *= pmove[localClient].maxspeed / length;
		sv_cmd.sidemove *= pmove[localClient].maxspeed / length;
		sv_cmd.upmove *= pmove[localClient].maxspeed / length;
	}

	if (sv_player->v.flags & FL_DUCKING)
	{
		sv_cmd.forwardmove *= PLAYER_DUCKING_MULTIPLIER;
		sv_cmd.sidemove *= PLAYER_DUCKING_MULTIPLIER;
		sv_cmd.upmove *= PLAYER_DUCKING_MULTIPLIER;
		pmove[localClient].usehull = 1;
	}

	if ((sv_player->v.flags & (FL_FROZEN | FL_ONTRAIN)) || g_fPlayerFreeze)
	{
		sv_cmd.forwardmove = 0;
		sv_cmd.sidemove = 0;
		sv_cmd.upmove = 0;
	}

	if (sv_player->v.basevelocity[0] || sv_player->v.basevelocity[1] || sv_player->v.basevelocity[2])
		VectorCopy(sv_player->v.basevelocity, sv_player->v.clbasevelocity);

	VectorAdd(sv_player->v.v_angle, sv_player->v.punchangle, sv_player->v.v_angle);
	if (sv_player->v.health > 0)
	{
		rollangle = Cvar_FindVar("sv_rollangle");
		rollspeed = Cvar_FindVar("sv_rollspeed");
		sv_player->v.angles[ROLL] = V_CalcRoll(sv_player->v.angles, sv_player->v.velocity,
			rollangle ? rollangle->value : 2.0f, rollspeed ? rollspeed->value : 200.0f) * 4;
		if (sv_player->v.fixangle == 0)
		{
			if (host_numclients == 1)
				sv_player->v.angles[PITCH] = -sv_player->v.v_angle[PITCH] * (1.0f / 3.0f);
			else
				sv_player->v.angles[PITCH] = -sv_player->v.v_angle[PITCH] * (1.0f / 6.0f);
			sv_player->v.angles[YAW] = sv_player->v.v_angle[YAW];
		}
	}

	for (i = 0; i < 3; i++)
		pmove[localClient].origin[i] = sv_player->v.origin[i] + (sv_player->v.mins[i] - player_mins[pmove[localClient].usehull][i]);
	VectorCopy(sv_player->v.velocity, pmove[localClient].velocity);
	VectorCopy(sv_player->v.movedir, pmove[localClient].movedir);
	VectorCopy(sv_player->v.v_angle, pmove[localClient].angles);
	VectorCopy(sv_player->v.basevelocity, pmove[localClient].basevelocity);
	VectorCopy(sv_player->v.view_ofs, pmove[localClient].view_ofs);

	pmove[localClient].server = TRUE;
	pmove[localClient].time = sv.time * 1000.0f;
	pmove[localClient].flDuckTime = host_client->flDuckTime;
	pmove[localClient].bInDuck = host_client->bInDuck;

	pmove[localClient].gravity = sv_player->v.gravity;
	pmove[localClient].friction = sv_player->v.friction;
	pmove[localClient].spectator = host_client->spectator;
	pmove[localClient].waterjumptime = sv_player->v.teleport_time;
	pmove[localClient].cmd = sv_cmd;
	pmove[localClient].dead = sv_player->v.health <= 0;
	pmove[localClient].oldbuttons = host_client->oldbuttons;
	pmove[localClient].movetype = sv_player->v.movetype;
	pmove[localClient].flags = sv_player->v.flags;

	for (i = 0; i < 3; i++)
	{
		pmove_mins[i] = pmove[localClient].origin[i] - 256;
		pmove_maxs[i] = pmove[localClient].origin[i] + 256;
	}

	pmove[localClient].numphysent = 1;
	pmove[localClient].nummoveent = 0;
	pmove[localClient].physents[0].model = sv.worldmodel;
	pmove[localClient].numtouch = 0;

	AddLinksToPmove(sv_areanodes, localClient);

	if (pm_pushfix.value)
		SV_LinkEdict(sv_player, TRUE);

	pmove[localClient].player_index = NUM_FOR_EDICT(sv_player);

	PlayerMove(TRUE, localClient);

	if (pmove[localClient].movetype == MOVETYPE_WALK)
		pmove[localClient].friction = 1.0f;

	host_client->flDuckTime = pmove[localClient].flDuckTime;
	host_client->bInDuck = pmove[localClient].bInDuck;
	host_client->oldbuttons = pmove[localClient].oldbuttons;
	sv_player->v.teleport_time = pmove[localClient].waterjumptime;
	sv_player->v.waterlevel = waterlevel[localClient];
	sv_player->v.watertype = watertype[localClient];
	sv_player->v.flags = pmove[localClient].flags;
	sv_player->v.friction = pmove[localClient].friction;
	if (!pmove[localClient].dead)
		sv_player->v.movetype = pmove[localClient].movetype;

	if (onground[localClient] != -1)
	{
		sv_player->v.flags = (int)sv_player->v.flags | FL_ONGROUND;
		sv_player->v.groundentity = EDICT_NUM(pmove[localClient].physents[onground[localClient]].info);
	}
	else
		sv_player->v.flags = (int)sv_player->v.flags & ~FL_ONGROUND;

	onground[localClient] = onground[localClient] != -1;

	VectorCopy(pmove[localClient].view_ofs, sv_player->v.view_ofs);

	for (i = 0; i < 3; i++)
		sv_player->v.origin[i] = pmove[localClient].origin[i] - (sv_player->v.mins[i] - player_mins[pmove[localClient].usehull][i]);

	if (!pm_pushfix.value)
		VectorCopy(pmove[localClient].velocity, sv_player->v.velocity);

	VectorCopy(pmove[localClient].basevelocity, sv_player->v.basevelocity);

	if (!pm_pushfix.value)
	{
		if (!host_client->spectator)
		{
			vec3_t save_velocity;

			// link into place and touch triggers
			SV_LinkEdict(sv_player, TRUE);

			VectorCopy(sv_player->v.velocity, save_velocity);

			// touch other objects
			for (i = 0; i < pmove[localClient].numtouch; i++)
			{
				touch = &pmove[localClient].touchindex[i];
				n = pmove[localClient].physents[touch->ent].info;
				ent = EDICT_NUM(n);
				if ((g_playertouch[n / 8] & (1 << (n % 8))) || (ent->v.flags & FL_SPECTATOR))
					continue;

				trace.allsolid = touch->allsolid;
				trace.startsolid = touch->startsolid;
				trace.inopen = touch->inopen;
				trace.inwater = touch->inwater;
				trace.fraction = touch->fraction;
				VectorCopy(touch->endpos, trace.endpos);
				VectorCopy(touch->plane.normal, trace.plane.normal);
				trace.plane.dist = touch->plane.dist;
				trace.ent = ent;
				trace.hitgroup = touch->hitgroup;

				VectorCopy(touch->deltavelocity, sv_player->v.velocity);
				SV_Impact(ent, sv_player, &trace);
			}

			VectorCopy(save_velocity, sv_player->v.velocity);
		}
	}
	else
	{
		if (!host_client->spectator)
		{
			vec3_t velocity;

			VectorCopy(vec3_origin, velocity);

			// touch other objects
			for (i = 0; i < pmove[localClient].numtouch; i++)
			{
				touch = &pmove[localClient].touchindex[i];
				VectorAdd(velocity, touch->deltavelocity, velocity);
			}

			PM_CheckVelocity(localClient);

			VectorAdd(pmove[localClient].velocity, velocity, sv_player->v.velocity);
			SV_LinkEdict(sv_player, TRUE);
		}
	}

	SV_PostRunCmd();
}

/*
===========
SV_PostRunCmd
===========
Done after running a player command.
*/
void SV_PostRunCmd( void )
{
	// run post-think

	if (host_client->spectator)
	{
		gGlobalVariables.time = sv.time;
		gEntityInterface.pfnSpectatorThink(sv_player);
	}
	else
	{
		gGlobalVariables.time = sv.time;
		gEntityInterface.pfnPlayerPostThink(sv_player);
	}
}

/*
=================
PF_RunPlayerMove_I
=================
*/
void PF_RunPlayerMove_I( edict_t* fakeclient, const float* viewangles, float forwardmove, float sidemove, float upmove, unsigned short buttons, byte impulse, byte msec )
{
	usercmd_t cmd;
	edict_t* oldclient;
	client_t* oldhostclient;
	int			i;

	i = NUM_FOR_EDICT(fakeclient) - 1;
	if (i < 0 || i >= svs.maxclients)
		return;

	memset(&cmd, 0, sizeof(cmd));
	VectorCopy(viewangles, cmd.angles);

	oldclient = sv_player;
	oldhostclient = host_client;
	sv_player = fakeclient;
	host_client = &svs.clients[i];

	cmd.forwardmove = forwardmove;
	cmd.sidemove = sidemove;
	cmd.buttons = buttons;
	cmd.upmove = upmove;
	cmd.impulse = impulse;
	cmd.msec = msec;
	cmd.lightlevel = 0;

	VectorCopy(cmd.angles, fakeclient->v.v_angle);
	SV_PreRunCmd();
	SV_RunCmd(&cmd, 0);
	host_client->lastcmd = cmd;
	sv_player = oldclient;
	host_client = oldhostclient;
}

/*
===================
SV_ExecuteClientMessage

The current net_message is parsed for the given client
===================
*/
void SV_ExecuteClientMessage( client_t* cl, int localClient )
{
	int		c;
	char	s[2048];
	usercmd_t	oldest, oldcmd, newcmd;
	vec3_t o;
	qboolean	move_issued = FALSE; //only allow one move command
	int		checksumIndex;
	byte	checksum, calculatedChecksum;
	int		seq_hash;
	int		commandstatus;
	usercmd_t nullcmd;

	// make sure the reply sequence number matches the incoming
	// sequence number
	if (cl->netchan.incoming_sequence >= cl->netchan.outgoing_sequence)
	{
		cl->netchan.skippedupdates += cl->netchan.incoming_sequence - cl->netchan.outgoing_sequence;
		while (cl->netchan.skippedupdates > 0 && cl->netchan.message.maxsize - cl->netchan.message.cursize >= 2)
		{
			cl->netchan.skippedupdates--;
			MSG_WriteByte(&cl->netchan.message, svc_skippedupdate);
			MSG_WriteByte(&cl->netchan.message, (cl->netchan.outgoing_sequence + cl->netchan.skippedupdates) & 255);
		}
		cl->netchan.skippedupdates = 0;

		cl->netchan.outgoing_sequence = cl->netchan.incoming_sequence;
	}
	else
		cl->send_message = FALSE;	// don't reply, sequences have slipped

	host_client = cl;
	sv_player = cl->edict;

//	seq_hash = (cl->netchan.incoming_sequence & 0xffff) ; // ^ QW_CHECK_HASH;
	seq_hash = cl->netchan.incoming_sequence;

	// mark time so clients will know how much to predict
	// other players
	cl->localtime = sv.time;
	cl->delta_sequence = -1;	// no delta unless requested
	while (1)
	{
		if (msg_badread)
		{
			Con_Printf("SV_ReadClientMessage: badread\n");
			SV_DropClient(cl, FALSE);
			return;
		}

		c = MSG_ReadByte();
		if (c == -1)
			return;

		switch (c)
		{
		default:
			Con_Printf("SV_ReadClientMessage: unknown command char\n");
			SV_DropClient(cl, FALSE);
			return;

		case clc_nop:
			break;

		case clc_move:
			if (move_issued)
				return;		// someone is trying to cheat...

			move_issued = TRUE;

			memset(&nullcmd, 0, sizeof(nullcmd));

			checksumIndex = msg_readcount;
			checksum = (byte)MSG_ReadByte();

			MSG_ReadDeltaUsercmd(&oldest, &nullcmd);
			MSG_ReadDeltaUsercmd(&oldcmd, &oldest);
			MSG_ReadDeltaUsercmd(&newcmd, &oldcmd);

			if ((!cl->active && !cl->spawned) || !sv.active)
				continue;

			// if the checksum fails, ignore the rest of the packet
			calculatedChecksum = COM_BlockSequenceCRCByte(
				net_message.data + checksumIndex + 1,
				msg_readcount - checksumIndex - 1,
				seq_hash);

			if (calculatedChecksum != checksum)
			{
				Con_DPrintf("Failed command checksum for %s (%d != %d)/%d\n",
					cl->name, calculatedChecksum, checksum, cl->netchan.incoming_sequence);
				return;
			}

			if (sv_showcmd.value)
			{
				Con_Printf("MSEC %i IMP %i Buttons:  %i:%i:%i FWD %i\n", newcmd.msec, newcmd.impulse,
					(newcmd.buttons & IN_ATTACK) != 0, (newcmd.buttons & IN_ATTACK2) != 0, (newcmd.buttons & IN_DUCK) != 0, (int)newcmd.forwardmove);
			}

			if (sv_paused || (svs.maxclients <= 1 && key_dest != key_game) || (sv_player->v.flags & FL_FROZEN) != 0)
			{
				newcmd.buttons = 0;
				newcmd.msec = 0;
				newcmd.forwardmove = 0;
				newcmd.sidemove = 0;
				newcmd.upmove = 0;

				if ((sv_player->v.flags & FL_FROZEN) != 0)
					newcmd.impulse = 0;

				memcpy(&oldest, &newcmd, sizeof(oldest));
				memcpy(&oldcmd, &newcmd, sizeof(oldcmd));
				if ((sv_player->v.flags & FL_FROZEN) == 0)
					VectorCopy(host_client->edict->v.v_angle, newcmd.angles);
			}
			else
			{
				VectorCopy(newcmd.angles, host_client->edict->v.v_angle);
			}

			host_client->edict->v.button = newcmd.buttons;

			if (newcmd.impulse)
				host_client->edict->v.impulse = newcmd.impulse;

			host_client->edict->v.light_level = newcmd.lightlevel;

			SV_PreRunCmd();

			if (net_drop < 16)
			{
				while (net_drop > 2)
				{
					SV_RunCmd(&cl->lastcmd, localClient);
					net_drop--;
				}
				if (net_drop > 1)
					SV_RunCmd(&oldest, localClient);
				if (net_drop > 0)
					SV_RunCmd(&oldcmd, localClient);
			}
			SV_RunCmd(&newcmd, localClient);

			cl->lastcmd = newcmd;
			break;

		case clc_stringcmd:
			MSG_ReadString(s, sizeof(s));
			if (host_client->privileged)
				commandstatus = COMMAND_STATUS_PRIVILEGED;
			else
				commandstatus = COMMAND_STATUS_NORMAL;

			if (!Q_strncasecmp(s, "status", 6) ||
				!Q_strncasecmp(s, "god", 3) ||
				!Q_strncasecmp(s, "customrsrclist", 14) ||
				!Q_strncasecmp(s, "notarget", 8) ||
				!Q_strncasecmp(s, "fly", 3) ||
				!Q_strncasecmp(s, "name", 4) ||
				!Q_strncasecmp(s, "noclip", 6) ||
				!Q_strncasecmp(s, "tell", 4) ||
				!Q_strncasecmp(s, "color", 5) ||
				(!Q_strncasecmp(s, "kill", 4) && Q_strncasecmp(s, "killserver", 10)) ||
				!Q_strncasecmp(s, "pause", 5) ||
				!Q_strncasecmp(s, "spawn", 5) ||
				!Q_strncasecmp(s, "new", 3) ||
				!Q_strncasecmp(s, "dropclient", 10) ||
				!Q_strncasecmp(s, "begin", 5) ||
				!Q_strncasecmp(s, "prespawn", 8) ||
				!Q_strncasecmp(s, "kick", 4) ||
				!Q_strncasecmp(s, "ping", 4) ||
				!Q_strncasecmp(s, "download", 8) ||
				!Q_strncasecmp(s, "resourcelist", 11) ||
				!Q_strncasecmp(s, "nextdl", 6) ||
				!Q_strncasecmp(s, "sv_print_custom", 15) ||
				!Q_strncasecmp(s, "ban", 3) ||
				!Q_strncasecmp(s, "ptrack", 6) ||
				!Q_strncasecmp(s, "setinfo", 7) ||
				!Q_strncasecmp(s, "showinfo", 8))
			{
				commandstatus = COMMAND_STATUS_CLIENT;
			}

			if (commandstatus == COMMAND_STATUS_PRIVILEGED)
			{
				Cbuf_InsertText(s);
			}
			else if (commandstatus == COMMAND_STATUS_CLIENT)
			{
				Cmd_ExecuteString(s, src_client);
			}
			else
			{
				Cmd_TokenizeString(s);
				gEntityInterface.pfnClientCommand(host_client->edict);
			}
			break;

		case clc_delta:
			cl->delta_sequence = MSG_ReadByte();
			break;

		case clc_tmove:
			o[0] = MSG_ReadCoord();
			o[1] = MSG_ReadCoord();
			o[2] = MSG_ReadCoord();
			// only allowed by spectators
			if (host_client->spectator)
			{
				VectorCopy(o, sv_player->v.origin);
				SV_LinkEdict(sv_player, FALSE);
			}
			break;

		case clc_upload:
			break;

		case clc_resourcelist:
			SV_ParseResourceList();
			break;
		}
	}
}

/*
=================
SV_Drop_f

The client is going to disconnect, so remove the connection immediately
=================
*/
void SV_Drop_f( void )
{
	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	Host_EndRedirect();

	if (!host_client->spectator)
		SV_BroadcastPrintf("%s dropped\n", host_client->name);
	SV_DropClient(host_client, FALSE);
}

/*
==================
SV_SetPlayer

Sets host_client and sv_player to the player with idnum Cmd_Argv(1)
==================
*/
int SV_SetPlayer( int idnum )
{
	client_t* cl;
	int i;

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if (!cl->spawned || !cl->active || !cl->connected)
			continue;

		if (cl->userid == idnum)
		{
			host_client = cl;
			sv_player = host_client->edict;
			return TRUE;
		}
	}
	Con_Printf("Userid %i is not on the server\n", idnum);
	return FALSE;
}

/*
==================
SV_ShowServerinfo_f

Dumps the serverinfo info string
==================
*/
void SV_ShowServerinfo_f( void )
{
	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	Info_Print(Info_Serverinfo());
}
