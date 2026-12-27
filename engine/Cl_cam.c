/* ZOID
 *
 * Player camera tracking in Spectator mode
 *
 * This takes over player controls for spectator automatic camera.
 * Player moves as a spectator, but the camera tracks and enemy player
 */

typedef float vec3_t[3];
#include "const.h"
#include "client.h"
#include "Progs.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "host.h"
#include "mathlib.h"
#include "pmove.h"
#include "r_studio.h"
#include "sys.h"
#include "world.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define BUTTON_JUMP		2
#define BUTTON_ATTACK	1
#define BUTTON_ATTACK2	2048

#define CAM_NONE			0
#define CAM_TRACK			1
#define CAM_FIRSTPERSON		2
#define CAM_TOPDOWN			3
#define CAM_NUMMODES		4

vec3_t desired_position[MAX_LOCAL_CLIENTS]; // where the camera wants to be
int locked[MAX_LOCAL_CLIENTS];
int oldbuttons[MAX_LOCAL_CLIENTS];

// track high fragger
cvar_t cl_hightrack = { "cl_hightrack", "0" };

//cvar_t cl_camera_maxpitch = { "cl_camera_maxpitch", "10" };
//cvar_t cl_camera_maxyaw = { "cl_camera_maxyaw", "30" };

int cam_forceview[MAX_LOCAL_CLIENTS];
float cam_lastviewtime[MAX_LOCAL_CLIENTS];

int spec_track[MAX_LOCAL_CLIENTS]; // player# of who we are tracking
int autocam[MAX_LOCAL_CLIENTS];

int Cam_IsTracking( int cam );

/*
============
vectoangles

============
*/
static void vectoangles( const vec_t* vec, vec_t* ang )
{
	float	forward;
	float	yaw, pitch;

	if (vec[1] == 0 && vec[0] == 0)
	{
		yaw = 0;
		if (vec[2] > 0)
			pitch = 90;
		else
			pitch = 270;
	}
	else
	{
		yaw = (int)(atan2f(vec[1], vec[0]) * 180 / (float)M_PI);
		if (yaw < 0)
			yaw += 360;

		forward = sqrtf(vec[0] * vec[0] + vec[1] * vec[1]);
		pitch = (int)(atan2f(vec[2], forward) * 180 / (float)M_PI);
		if (pitch < 0)
			pitch += 360;
	}

	ang[0] = pitch;
	ang[1] = yaw;
	ang[2] = 0;
}

/*
============
vlen

============
*/
static float vlen( const vec_t* v )
{
	return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

/*
================
Cam_ResetClients
================
*/
void Cam_ResetClients( int numClients )
{
	int		i;

	for (i = 0; i < numClients; i++)
	{
		locked[i] = 0;
		autocam[i] = CAM_NONE;
		spec_track[i] = 0;
	}
}

/*
============
Cam_Unlock

============
*/
void Cam_Unlock( int localClient )
{
	if (Cam_IsTracking(autocam[localClient]))
	{
		MSG_WriteByte(&cls[localClient].netchan.message, clc_stringcmd);
		MSG_WriteString(&cls[localClient].netchan.message, "ptrack");
		locked[localClient] = 0;
	}
}

/*
============
Cam_Lock

============
*/
void Cam_Lock( int playernum, int localClient )
{
	char st[40];

	sprintf(st, "ptrack %i", playernum);
	MSG_WriteByte(&cls[localClient].netchan.message, clc_stringcmd);
	MSG_WriteString(&cls[localClient].netchan.message, st);
	spec_track[localClient] = playernum;
	cam_forceview[localClient] = 1;
	locked[localClient] = 0;
}

/*
============
Cam_DoTrace
============
*/
pmtrace_t Cam_DoTrace( const vec_t* vec1, const vec_t* vec2 )
{
#if 0
	memset(&pmove, 0, sizeof(pmove));

	pmove.numphysent = 1;
	VectorCopy(vec3_origin, pmove.physents[0].origin);
	pmove.physents[0].model = cl.worldmodel;
#endif

	VectorCopy(vec1, pmove[0].origin);
	return PM_PlayerMove(pmove[0].origin, vec2, 0, 0);
}

/*
============
Cam_TryFlyby

Returns distance or 9999 if invalid for some reason
============
*/
float Cam_TryFlyby( player_state_t* self, player_state_t* player, vec_t* vec, int checkvis, int localClient )
{
	vec3_t v;
	pmtrace_t trace;
	float len, scale;

	if (autocam[localClient] == CAM_FIRSTPERSON)
		scale = 32;
	else
		scale = 800;

	vectoangles(vec, v);
//	v[0] = -v[0];
	VectorCopy(v, pmove[0].angles);
	VectorNormalize(vec);
	VectorMA(player->origin, scale, vec, v);
	// v is endpos
	// fake a player move
	trace = Cam_DoTrace(player->origin, v);
	if (/*trace.inopen ||*/ trace.inwater)
		return 9999;
	VectorCopy(trace.endpos, vec);
	VectorSubtract(trace.endpos, player->origin, v);
	len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
	if (len < 8 || len > scale)
		return 9999;
	if (checkvis)
	{
		VectorSubtract(trace.endpos, self->origin, v);
		len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

		trace = Cam_DoTrace(self->origin, vec);
		if (trace.fraction != 1 || trace.inwater)
			return 9999;
	}
	return len;
}

/*
=============
Cam_IsVisible

Is player visible?
=============
*/
int Cam_IsVisible( player_state_t* player, const vec_t* vec )
{
	pmtrace_t trace;
	vec3_t v;
	float d;

	trace = Cam_DoTrace(player->origin, vec);
	if (trace.fraction != 1 || /*trace.inopen ||*/ trace.inwater)
		return 0;
	// check distance, don't let the player get too far away or too close
	VectorSubtract(player->origin, vec, v);
	d = vlen(v);
	if (d < 8)
		return 0;
	return 1;
}

/*
=============
Cam_InitFlyby

=============
*/
int Cam_InitFlyby( player_state_t* self, player_state_t* player, int checkvis, int localClient )
{
	float f, max;
	vec3_t vec, vec2;
	vec3_t forward, right, up;

	VectorCopy(player->viewangles, vec);
	vec[0] = 0;
	AngleVectors(vec, forward, right, up);
//	for (i = 0; i < 3; i++)
//		forward[i] *= 3;

	max = 1000;

	if (autocam[localClient] != CAM_FIRSTPERSON && autocam[localClient] != CAM_TOPDOWN)
	{
		VectorAdd(forward, up, vec2);
		VectorAdd(vec2, right, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		VectorAdd(forward, up, vec2);
		VectorSubtract(vec2, right, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		VectorAdd(forward, right, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		VectorSubtract(forward, right, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		VectorAdd(forward, up, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		VectorSubtract(forward, up, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		VectorAdd(up, right, vec2);
		VectorSubtract(vec2, forward, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		VectorSubtract(up, right, vec2);
		VectorSubtract(vec2, forward, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		// invert
		VectorSubtract(vec3_origin, forward, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		VectorCopy(forward, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		// invert
		VectorSubtract(vec3_origin, right, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
		VectorCopy(right, vec2);
		if ((f = Cam_TryFlyby(self, player, vec2, checkvis, localClient)) < max)
		{
			max = f;
			VectorCopy(vec2, vec);
		}
	}

	// ack, can't find him
	if (max >= 1000)
	{
		Cam_Unlock(localClient);
		return 0;
	}
	locked[localClient] = 1;
	VectorCopy(vec, desired_position[localClient]);
	return 1;
}

/*
===============
Cam_ValidTarget
===============
*/
int Cam_ValidTarget( int playernum, int localClient )
{
	player_info_t* s;

	s = &cl[localClient].players[playernum];
	return s->name[0] && !s->spectator;
}

/*
===================
Cam_CheckHighTarget

===================
*/
void Cam_CheckHighTarget( int localClient )
{
	int i, j;

	j = -1;
	for (i = 0; i < MAX_CLIENTS; i++)
	{
		if (Cam_ValidTarget(i, localClient))
		{
			j = i;
		}
	}
	if (j >= 0)
	{
		if (!locked[localClient])
			Cam_Lock(j, localClient);
	}
	else
		Cam_Unlock(localClient);
}

/*
========================
Cam_GetPredictedTopDownOrigin

========================
*/
void Cam_GetPredictedTopDownOrigin( vec_t* v, int localClient )
{
	float height;
	vec3_t vec;

	height = vec3_origin[2] + 800;

	vec[0] = 0;
	vec[1] = 0;
	vec[2] = vec3_origin[2] - height;
	vectoangles(vec, v);
	v[0] = -v[0];
}

/*
====================
Cam_GetTopDownOrigin

====================
*/
void Cam_GetTopDownOrigin( const vec_t* source, vec_t* dest )
{
	vec3_t v;
	pmtrace_t trace;
	float len;

	VectorCopy(source, v);
	v[2] += 800;
	// v is endpos
	// fake a player move
	trace = Cam_DoTrace(source, v);
	if (trace.fraction < 1.0f)
		trace.endpos[2] -= 1;

	VectorSubtract(trace.endpos, source, v);
	VectorScale(v, 0.5f, v);
	VectorAdd(source, v, dest);
	len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
	if (len < 32)
	{
		VectorCopy(source, dest);
		dest[2] += 32;
	}
}

/*
========================
Cam_GetPredictedFirstPersonOrigin

========================
*/
void Cam_GetPredictedFirstPersonOrigin( vec_t* v, int localClient )
{
	int		i;
	float	f, ft, lerp;
	float	angleDelta, originDelta;
	vec3_t	curAngles, oldAngles, newAngles;
	frame_t* frame, * prevframe;
	player_state_t* state, * prevstate;

	if (!cl[localClient].frames)
	{
		VectorClear(v);
		return;
	}

	frame = &cl[localClient].frames[cls[localClient].netchan.incoming_sequence & cl_update_mask[localClient]];
	prevframe = &cl[localClient].frames[(cls[localClient].netchan.incoming_sequence - 1) & cl_update_mask[localClient]];

	state = &frame->playerstate[spec_track[localClient]];
	prevstate = &prevframe->playerstate[spec_track[localClient]];

	ft = state->received_time - prevstate->received_time;
	if (ft == 0 || prevframe->receivedtime == -1 || frame->receivedtime == -1)
	{
		// can't interpolate
		VectorCopy(state->viewangles, v);
		return;
	}

	// calculate interpolation
	f = realtime - state->received_time;
	if (f < 0)
		f = 0;
	lerp = f / ft;
	if (lerp > 1)
		lerp = 1;

	VectorCopy(state->viewangles, curAngles);
	VectorCopy(prevstate->viewangles, oldAngles);

	// interpolate view angles and origin
	for (i = 0; i < 3; i++)
	{
		if (curAngles[i] < 0)
			curAngles[i] += 360;
		if (oldAngles[i] < 0)
			oldAngles[i] += 360;

		angleDelta = curAngles[i] - oldAngles[i];
		while (angleDelta > 180)
			angleDelta -= 360;
		while (angleDelta <= -180)
			angleDelta += 360;
		newAngles[i] = curAngles[i] + angleDelta * lerp;

		originDelta = state->origin[i] - prevstate->origin[i];
		cl[localClient].simorg[i] = state->origin[i] + originDelta * lerp;
	}

	VectorCopy(newAngles, v);
}

/*
================
Cam_CurrentFrame
================
*/
frame_t* Cam_CurrentFrame( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	int i;

	i = cls[localClient].netchan.incoming_sequence & cl_update_mask[localClient];
	if (!pcl->frames || i >= cl_update_backup[localClient])
		return NULL;

	if (pcl->playernum < 0 || pcl->playernum >= MAX_CLIENTS)
		return NULL;

	return &pcl->frames[i];
}

/*
====================
Cam_TrackFirstPerson

====================
*/
void Cam_TrackFirstPerson( usercmd_t* cmd, int localClient )
{
	player_state_t* player, * self;
	frame_t* frame;

	if (!Cam_IsTracking(autocam[localClient]) || cls[localClient].state != ca_active)
		return;

	if (!Cam_ValidTarget(spec_track[localClient], localClient))
	{
		locked[localClient] = 0;
		if (cl_hightrack.value)
			Cam_CheckHighTarget(localClient);
		else
			Cam_Unlock(localClient);
		return;
	}

	frame = Cam_CurrentFrame(localClient);
	if (!frame)
		return;

	player = frame->playerstate + spec_track[localClient];
	self = frame->playerstate + cl[localClient].playernum;

	VectorCopy(player->origin, desired_position[localClient]);

	// move there locally immediately
	VectorCopy(desired_position[localClient], self->origin);

	MSG_WriteByte(&cls[localClient].netchan.message, clc_tmove);
	MSG_WriteCoord(&cls[localClient].netchan.message, desired_position[localClient][0]);
	MSG_WriteCoord(&cls[localClient].netchan.message, desired_position[localClient][1]);
	MSG_WriteCoord(&cls[localClient].netchan.message, desired_position[localClient][2]);
}

/*
================
Cam_TrackTopDown

================
*/
void Cam_TrackTopDown( usercmd_t* cmd, int localClient )
{
	player_state_t* player, * self;
	frame_t* frame;
	vec3_t v;

	if (!Cam_IsTracking(autocam[localClient]) || cls[localClient].state != ca_active)
		return;

	if (!Cam_ValidTarget(spec_track[localClient], localClient))
	{
		locked[localClient] = 0;
		if (cl_hightrack.value)
			Cam_CheckHighTarget(localClient);
		else
			Cam_Unlock(localClient);
		return;
	}

	frame = Cam_CurrentFrame(localClient);
	if (!frame)
		return;

	player = frame->playerstate + spec_track[localClient];
	self = frame->playerstate + cl[localClient].playernum;

	VectorCopy(player->origin, v);
	Cam_GetTopDownOrigin(v, desired_position[localClient]);

	// move there locally immediately
	VectorCopy(desired_position[localClient], self->origin);

	MSG_WriteByte(&cls[localClient].netchan.message, clc_tmove);
	MSG_WriteCoord(&cls[localClient].netchan.message, desired_position[localClient][0]);
	MSG_WriteCoord(&cls[localClient].netchan.message, desired_position[localClient][1]);
	MSG_WriteCoord(&cls[localClient].netchan.message, desired_position[localClient][2]);
}

/*
============
Cam_Track

ZOID

Take over the user controls and track a player.
We find a nice position to watch the player and move there
============
*/
void Cam_Track( usercmd_t* cmd, int localClient )
{
	player_state_t* player, * self;
	frame_t* frame;
	vec3_t vec;
	float len;

	if (!cl[localClient].spectator)
		return;

	if (autocam[localClient] == CAM_FIRSTPERSON)
	{
		Cam_TrackFirstPerson(cmd, localClient);
		return;
	}

	if (autocam[localClient] == CAM_TOPDOWN)
	{
		Cam_TrackTopDown(cmd, localClient);
		return;
	}

	if (cl_hightrack.value && !locked[localClient])
		Cam_CheckHighTarget(localClient);

	if (!Cam_IsTracking(autocam[localClient]) || cls[localClient].state != ca_active)
		return;

	if (!Cam_ValidTarget(spec_track[localClient], localClient))
	{
		locked[localClient] = 0;
		if (cl_hightrack.value)
			Cam_CheckHighTarget(localClient);
		else
			Cam_Unlock(localClient);
		return;
	}

	frame = Cam_CurrentFrame(localClient);
	if (!frame)
		return;

	player = frame->playerstate + spec_track[localClient];
	self = frame->playerstate + cl[localClient].playernum;

	if (!locked[localClient] || !Cam_IsVisible(player, desired_position[localClient]))
	{
		if (!locked[localClient] || realtime - cam_lastviewtime[localClient] > 0.1f)
		{
			if (!Cam_InitFlyby(self, player, 1, localClient))
				Cam_InitFlyby(self, player, 0, localClient);
			cam_lastviewtime[localClient] = realtime;
		}
	}
	else
		cam_lastviewtime[localClient] = realtime;

	// couldn't track for some reason
	if (!locked[localClient] || !Cam_IsTracking(autocam[localClient]))
		return;

	// Ok, move to our desired position and set our angles to view
	// the player
	VectorSubtract(desired_position[localClient], self->origin, vec);
	len = vlen(vec);
	cmd->forwardmove = cmd->sidemove = cmd->upmove = 0;
	if (len > 16)
	{ // close enough?
		MSG_WriteByte(&cls[localClient].netchan.message, clc_tmove);
		MSG_WriteCoord(&cls[localClient].netchan.message, desired_position[localClient][0]);
		MSG_WriteCoord(&cls[localClient].netchan.message, desired_position[localClient][1]);
		MSG_WriteCoord(&cls[localClient].netchan.message, desired_position[localClient][2]);
	}

	// move there locally immediately
	VectorCopy(desired_position[localClient], self->origin);

	VectorSubtract(player->origin, desired_position[localClient], vec);
	vectoangles(vec, cl[localClient].viewangles);
	cl[localClient].viewangles[0] = -cl[localClient].viewangles[0];
	VectorCopy(cl[localClient].viewangles, cl[localClient].simangles);
}

/*
==============
Cam_IsTracking

==============
*/
int Cam_IsTracking( int cam )
{
	switch (cam)
	{
	case CAM_NONE:
		return 0;
	case CAM_TRACK:
		return 1;
	case CAM_FIRSTPERSON:
		return 1;
	case CAM_TOPDOWN:
		return 1;
	}

	return 0;
}

/*
======================
Cam_GetModeDescription

======================
*/
char* Cam_GetModeDescription( int cam )
{
	switch (cam)
	{
	case CAM_NONE:
		return "No camera";
	case CAM_TRACK:
		return "Tracking";
	case CAM_FIRSTPERSON:
		return "1st Person";
	case CAM_TOPDOWN:
		return "Top Down";
	}

	return "Unknown";
}

/*
==============
Cam_FinishMove

==============
*/
void Cam_FinishMove( usercmd_t* cmd, int localClient )
{
	int i;
	int end;

	if (cls[localClient].state != ca_active)
		return;

	if (!cl[localClient].spectator) // only in spectator mode
		return;

	if (cmd->buttons & BUTTON_ATTACK)
	{
		if (!(oldbuttons[localClient] & BUTTON_ATTACK))
		{
			oldbuttons[localClient] |= BUTTON_ATTACK;
			autocam[localClient] = (autocam[localClient] + 1) % CAM_NUMMODES;

			Con_Printf("Specator mode set to %s\n", Cam_GetModeDescription(autocam[localClient]));
			if (!Cam_IsTracking(autocam[localClient]))
			{
				Cam_Unlock(localClient);
				VectorCopy(cl[localClient].viewangles, cmd->angles);
				return;
			}
		}
		else
			return;
	}
	else
	{
		oldbuttons[localClient] &= ~BUTTON_ATTACK;
		if (!Cam_IsTracking(autocam[localClient]))
			return;
	}

	if (cmd->buttons & BUTTON_ATTACK2)
	{
		if (!(oldbuttons[localClient] & BUTTON_ATTACK2))
		{
			oldbuttons[localClient] |= BUTTON_ATTACK2;
			autocam[localClient] = (autocam[localClient] - 1) % CAM_NUMMODES;

			Con_Printf("Specator mode set to %s\n", Cam_GetModeDescription(autocam[localClient]));
			if (!Cam_IsTracking(autocam[localClient]))
			{
				Cam_Unlock(localClient);
				VectorCopy(cl[localClient].viewangles, cmd->angles);
				return;
			}
		}
		else
			return;
	}
	else
	{
		oldbuttons[localClient] &= ~BUTTON_ATTACK2;
		if (!Cam_IsTracking(autocam[localClient]))
			return;
	}

	if (Cam_IsTracking(autocam[localClient]) && cl_hightrack.value)
	{
		Cam_CheckHighTarget(localClient);
		return;
	}

	if (locked[localClient])
	{
		if ((cmd->buttons & BUTTON_JUMP) && (oldbuttons[localClient] & BUTTON_JUMP))
			return;		// don't pogo stick

		if (!(cmd->buttons & BUTTON_JUMP))
		{
			oldbuttons[localClient] &= ~BUTTON_JUMP;
			return;
		}
		oldbuttons[localClient] |= BUTTON_JUMP;	// don't jump again until released
	}

//	Con_Printf("Selecting track target...\n");

	if (locked[localClient] && Cam_IsTracking(autocam[localClient]))
		end = (spec_track[localClient] + 1) % MAX_CLIENTS;
	else
		end = spec_track[localClient];
	i = end;
	do
	{
		if (Cam_ValidTarget(i, localClient))
		{
			Cam_Lock(i, localClient);
			return;
		}
		i = (i + 1) % MAX_CLIENTS;
	} while (i != end);
	// stay on same guy?
	i = spec_track[localClient];
	if (Cam_ValidTarget(i, localClient))
	{
		Cam_Lock(i, localClient);
		return;
	}
	Con_Printf("No target found ...\n");
	autocam[localClient] = locked[localClient] = 0;
}

/*
============
Cam_Reset

============
*/
void Cam_Reset( int localClient )
{
	autocam[localClient] = CAM_NONE;
	spec_track[localClient] = 0;
}

/*
============
CL_InitCam

============
*/
void CL_InitCam( void )
{
	Cvar_RegisterVariable(&cl_hightrack);
//	Cvar_RegisterVariable(&cl_camera_maxpitch);
//	Cvar_RegisterVariable(&cl_camera_maxyaw);
}
