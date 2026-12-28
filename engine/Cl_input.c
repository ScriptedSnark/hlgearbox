// cl.input.c  -- builds an intended movement command to send to the server

// Quake is a trademark of Id Software, Inc., (c) 1996 Id Software, Inc. All
// rights reserved.

#include <stdio.h>
typedef float vec3_t[3];
#include "const.h"
#include "client.h"
#include "cl_input.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "Progs.h"
#include "eiface.h"
#include "host.h"
#include "keys.h"
#include "mathlib.h"
#include "render.h"
#include "server.h"
#include "view.h"
#include "world.h"
#include "../Gbx/Pad.h"
#include "../Gbx/USBMouse.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/*
===============================================================================

KEY BUTTONS

Continuous button event tracking is complicated by the fact that two different
input sources (say, mouse button 1 and the control key) can both press the
same button, but the button should only be released when both of the
pressing key have been released.

When a key event issues a button command (+forward, +attack, etc), it appends
its key number as a parameter to the command so it can be matched up with
the release.

state bit 0 is the current state of the key
state bit 1 is edge triggered on the up to down transition
state bit 2 is edge triggered on the down to up transition

===============================================================================
*/


kbutton_t	in_mlook[MAX_LOCAL_CLIENTS], in_klook[MAX_LOCAL_CLIENTS], in_jlook[MAX_LOCAL_CLIENTS];
kbutton_t	in_left[MAX_LOCAL_CLIENTS], in_right[MAX_LOCAL_CLIENTS], in_forward[MAX_LOCAL_CLIENTS], in_back[MAX_LOCAL_CLIENTS];
kbutton_t	in_kbforward[MAX_LOCAL_CLIENTS], in_kbback[MAX_LOCAL_CLIENTS];
kbutton_t	in_lookup[MAX_LOCAL_CLIENTS], in_lookdown[MAX_LOCAL_CLIENTS], in_moveleft[MAX_LOCAL_CLIENTS], in_moveright[MAX_LOCAL_CLIENTS];
kbutton_t	in_kbmoveleft[MAX_LOCAL_CLIENTS], in_kbmoveright[MAX_LOCAL_CLIENTS];
kbutton_t	in_strafe[MAX_LOCAL_CLIENTS], in_speed[MAX_LOCAL_CLIENTS], in_use[MAX_LOCAL_CLIENTS], in_jump[MAX_LOCAL_CLIENTS];
kbutton_t	in_attack[MAX_LOCAL_CLIENTS], in_attack2[MAX_LOCAL_CLIENTS];
kbutton_t	in_up[MAX_LOCAL_CLIENTS], in_down[MAX_LOCAL_CLIENTS];
kbutton_t	in_duck[MAX_LOCAL_CLIENTS], in_reload[MAX_LOCAL_CLIENTS];
kbutton_t	in_alt1[MAX_LOCAL_CLIENTS], in_alt2[MAX_LOCAL_CLIENTS];
kbutton_t	in_leftStickXLook[MAX_LOCAL_CLIENTS], in_leftStickYLook[MAX_LOCAL_CLIENTS];
kbutton_t	in_rightStickXLook[MAX_LOCAL_CLIENTS], in_rightStickYLook[MAX_LOCAL_CLIENTS];
kbutton_t	in_leftStickForwardMove[MAX_LOCAL_CLIENTS], in_leftStickSideMove[MAX_LOCAL_CLIENTS];
kbutton_t	in_rightStickForwardMove[MAX_LOCAL_CLIENTS], in_rightStickSideMove[MAX_LOCAL_CLIENTS];

int			iMouseInUse;

int			in_impulse[MAX_LOCAL_CLIENTS];
int			in_cancel[MAX_LOCAL_CLIENTS];
int			in_forwardAnalog[MAX_LOCAL_CLIENTS];
int			in_sideAnalog[MAX_LOCAL_CLIENTS];

cvar_t	sv_crouch_toggle[MAX_LOCAL_CLIENTS] =
{
	{ "sv_crouch_toggle_1", "0", FCVAR_SYSTEM },
	{ "sv_crouch_toggle_2", "0", FCVAR_SYSTEM }
};

#define CAM_DIST_DELTA 1.0f
#define CAM_ANGLE_DELTA 2.5f
#define CAM_ANGLE_SPEED 2.5f
#define CAM_MIN_DIST 30.0f
#define CAM_ANGLE_MOVE 0.5f
#define MAX_ANGLE_DIFF 10.0f
#define PITCH_MAX 90.0f
#define PITCH_MIN 0
#define YAW_MAX  135.0f
#define YAW_MIN	 -135.0f

enum ECAM_Command
{
	CAM_COMMAND_NONE = 0,
	CAM_COMMAND_TOTHIRDPERSON = 1,
	CAM_COMMAND_TOFIRSTPERSON = 2
};

cvar_t	cam_command = { "cam_command", "0" };	 // tells camera to go to thirdperson
cvar_t	cam_snapto = { "cam_snapto", "0" };	 // snap to thirdperson view
cvar_t	cam_idealyaw = { "cam_idealyaw", "90" };	 // thirdperson yaw
cvar_t	cam_idealpitch = { "cam_idealpitch", "0" };	 // thirperson pitch
cvar_t	cam_idealdist = { "cam_idealdist", "64" };	 // thirdperson distance
cvar_t	cam_contain = { "cam_contain", "0" };	// contain camera to world

cvar_t	c_maxpitch = { "c_maxpitch", "90.0" };
cvar_t	c_minpitch = { "c_minpitch", "0.0" };
cvar_t	c_maxyaw = { "c_maxyaw", "135.0" };
cvar_t	c_minyaw = { "c_minyaw", "-135.0" };
cvar_t	c_maxdistance = { "c_maxdistance", "200.0" };
cvar_t	c_mindistance = { "c_mindistance", "30.0" };

// pitch, yaw, dist
vec3_t cam_ofs;


// In third person
int cam_thirdperson;
int cam_mousemove; //true if we are moving the cam with the mouse, False if not
int cam_distancemove;
extern int window_center_x, window_center_y;
int cam_old_mouse_x, cam_old_mouse_y; //holds the last ticks mouse movement
struct
{
	int x, y;
} cam_mouse;

kbutton_t cam_pitchup, cam_pitchdown, cam_yawleft, cam_yawright;
kbutton_t cam_in, cam_out, cam_move;

void CAM_ToThirdPerson( void );
void CAM_ToFirstPerson( void );
void CAM_StartDistance( void );
void CAM_EndDistance( void );

/*
============
MoveToward
============
*/
float MoveToward( float cur, float goal, float maxspeed )
{
	if (cur != goal)
	{
		if (abs((int)(cur - goal)) > 180)
		{
			if (cur < goal)
				cur += 360.0f;
			else
				cur -= 360.0f;
		}

		if (cur < goal)
		{
			if (cur < goal - 1.0f)
				cur += (goal - cur) / 4.0f;
			else
				cur = goal;
		}
		else
		{
			if (cur > goal + 1.0f)
				cur -= (cur - goal) / 4.0f;
			else
				cur = goal;
		}
	}


	// bring cur back into range
	if (cur < 0)
		cur += 360.0f;
	else if (cur >= 360)
		cur -= 360;

	return cur;
}

typedef struct
{
	vec3_t		boxmins, boxmaxs;// enclose the test object along entire move
	float* mins, * maxs;	// size of the moving object
	vec3_t		mins2, maxs2;	// size when clipping against mosnters
	float* start, * end;
	trace_t		trace;
	int			type;
	edict_t* passedict;
	qboolean	monsterclip;
} moveclip_t;

/*
============
CAM_Think
============
*/
void CAM_Think( void )
{
	vec3_t ext, pnt, camForward, camRight, camUp;
	moveclip_t	clip;
	float dist;
	vec3_t camAngles;
	int i;
	cl_entity_t* ent = NULL;

	switch ((int)cam_command.value)
	{
		case CAM_COMMAND_TOTHIRDPERSON:
			CAM_ToThirdPerson();
			break;

		case CAM_COMMAND_TOFIRSTPERSON:
			CAM_ToFirstPerson();
			break;

		case CAM_COMMAND_NONE:
		default:
			break;
	}

	if (!cam_thirdperson)
		return;

	if (cam_contain.value)
	{
		if (!sv.active || !cl_entities[0])
			return;

		ext[0] = ext[1] = ext[2] = 0.0f;
		ent = &((cl_entity_t*)cl_entities[0])[cl[0].viewentity];
	}

	camAngles[PITCH] = cam_idealpitch.value;
	camAngles[YAW] = cam_idealyaw.value;
	dist = cam_idealdist.value;
	//
	//movement of the camera with the mouse
	//
	if (cam_mousemove)
	{
		//check for X delta values and adjust accordingly
		//eventually adjust YAW based on amount of movement
	  //don't do any movement of the cam using YAW/PITCH if we are zooming in/out the camera
		if (!cam_distancemove)
		{

			//keep the camera within certain limits around the player (ie avoid certain bad viewing angles)
			if (cam_mouse.x > window_center_x)
			{
				//if ((camAngles[YAW] >= 225.0) || (camAngles[YAW] < 135.0))
				if (camAngles[YAW] < c_maxyaw.value)
				{
					camAngles[YAW] += (CAM_ANGLE_MOVE) * ((cam_mouse.x - window_center_x) / 2);
				}
				if (camAngles[YAW] > c_maxyaw.value)
				{

					camAngles[YAW] = c_maxyaw.value;
				}
			}
			else if (cam_mouse.x < window_center_x)
			{
				//if ((camAngles[YAW] <= 135.0) || (camAngles[YAW] > 225.0))
				if (camAngles[YAW] > c_minyaw.value)
				{
					camAngles[YAW] += (CAM_ANGLE_MOVE) * ((cam_mouse.x - window_center_x) / 2);

				}
				if (camAngles[YAW] < c_minyaw.value)
				{
					camAngles[YAW] = c_minyaw.value;

				}
			}

			//check for y delta values and adjust accordingly
			//eventually adjust PITCH based on amount of movement
			//also make sure camera is within bounds
			if (cam_mouse.y > window_center_y)
			{
				if (camAngles[PITCH] < c_maxpitch.value)
				{
					camAngles[PITCH] += (CAM_ANGLE_MOVE) * ((cam_mouse.y - window_center_y) / 2);
				}
				if (camAngles[PITCH] > c_maxpitch.value)
				{
					camAngles[PITCH] = c_maxpitch.value;
				}
			}
			else if (cam_mouse.y < window_center_y)
			{
				if (camAngles[PITCH] > c_minpitch.value)
				{
					camAngles[PITCH] += (CAM_ANGLE_MOVE) * ((cam_mouse.y - window_center_y) / 2);
				}
				if (camAngles[PITCH] < c_minpitch.value)
				{
					camAngles[PITCH] = c_minpitch.value;
				}
			}

			//set old mouse coordinates to current mouse coordinates
			//since we are done with the mouse

			cam_old_mouse_x = cam_mouse.x * sensitivity[0].value;
			cam_old_mouse_y = cam_mouse.y * sensitivity[0].value;
		}
	}

	//Nathan code here
	if (CL_KeyState(&cam_pitchup))
		camAngles[PITCH] += CAM_ANGLE_DELTA;
	else if (CL_KeyState(&cam_pitchdown))
		camAngles[PITCH] -= CAM_ANGLE_DELTA;

	if (CL_KeyState(&cam_yawleft))
		camAngles[YAW] -= CAM_ANGLE_DELTA;
	else if (CL_KeyState(&cam_yawright))
		camAngles[YAW] += CAM_ANGLE_DELTA;

	if (CL_KeyState(&cam_in))
	{
		dist -= CAM_DIST_DELTA;
		if (dist < CAM_MIN_DIST)
		{
			// If we go back into first person, reset the angle
			camAngles[PITCH] = 0;
			camAngles[YAW] = 0;
			dist = CAM_MIN_DIST;
		}

	}
	else if (CL_KeyState(&cam_out))
		dist += CAM_DIST_DELTA;

	if (cam_distancemove)
	{
		if (cam_mouse.y > window_center_y)
		{
			if (dist < c_maxdistance.value)
			{
				dist += CAM_DIST_DELTA * ((cam_mouse.y - window_center_y) / 2);
			}
			if (dist > c_maxdistance.value)
			{
				dist = c_maxdistance.value;
			}
		}
		else if (cam_mouse.y < window_center_y)
		{
			if (dist > c_mindistance.value)
			{
				dist += (CAM_DIST_DELTA) * ((cam_mouse.y - window_center_y) / 2);
			}
			if (dist < c_mindistance.value)
			{
				dist = c_mindistance.value;
			}
		}
		//set old mouse coordinates to current mouse coordinates
		//since we are done with the mouse
		cam_old_mouse_x = cam_mouse.x * sensitivity[0].value;
		cam_old_mouse_y = cam_mouse.y * sensitivity[0].value;
	}
	if (cam_contain.value)
	{
		// check new ideal
		VectorCopy(ent->origin, pnt);
		AngleVectors(camAngles, camForward, camRight, camUp);
		for (i = 0; i < 3; i++)
			pnt[i] += -dist * camForward[i];

		// check line from r_refdef.vieworg to pnt
		memset(&clip, 0, sizeof(moveclip_t));
		clip.trace = SV_ClipMoveToEntity(sv.edicts, r_refdef.vieworg, ext, ext, pnt);
		if (clip.trace.fraction == 1.0f)
		{
			// update ideal
			cam_idealpitch.value = camAngles[PITCH];
			cam_idealyaw.value = camAngles[YAW];
			cam_idealdist.value = dist;
		}
	}
	else
	{
		// update ideal
		cam_idealpitch.value = camAngles[PITCH];
		cam_idealyaw.value = camAngles[YAW];
		cam_idealdist.value = dist;
	}

	// Move towards ideal
	VectorCopy(cam_ofs, camAngles);

	if (cam_snapto.value)
	{
		camAngles[YAW] = cam_idealyaw.value + cl[0].viewangles[YAW];
		camAngles[PITCH] = cam_idealpitch.value + cl[0].viewangles[PITCH];
		camAngles[2] = cam_idealdist.value;
	}
	else
	{
		if (camAngles[YAW] - cl[0].viewangles[YAW] != cam_idealyaw.value)
			camAngles[YAW] = MoveToward(camAngles[YAW], cam_idealyaw.value + cl[0].viewangles[YAW], CAM_ANGLE_SPEED);

		if (camAngles[PITCH] - cl[0].viewangles[PITCH] != cam_idealpitch.value)
			camAngles[PITCH] = MoveToward(camAngles[PITCH], cam_idealpitch.value + cl[0].viewangles[PITCH], CAM_ANGLE_SPEED);

		if (abs((int)(camAngles[2] - cam_idealdist.value)) < 2)
			camAngles[2] = cam_idealdist.value;
		else
			camAngles[2] += (cam_idealdist.value - camAngles[2]) / 4.0f;
	}
	if (cam_contain.value)
	{
		// Test new position
		dist = camAngles[ROLL];
		camAngles[ROLL] = 0;

		VectorCopy(ent->origin, pnt);
		AngleVectors(camAngles, camForward, camRight, camUp);
		for (i = 0; i < 3; i++)
			pnt[i] += -dist * camForward[i];

		// check line from r_refdef.vieworg to pnt
		memset(&clip, 0, sizeof(clip));
		ext[0] = ext[1] = ext[2] = 0.0f;
		clip.trace = SV_ClipMoveToEntity(sv.edicts, r_refdef.vieworg, ext, ext, pnt);
		if (clip.trace.fraction != 1.0f)
			return;
	}
	cam_ofs[0] = camAngles[0];
	cam_ofs[1] = camAngles[1];
	cam_ofs[2] = dist;
}

void KeyDown( kbutton_t* b );
void KeyUp( kbutton_t* b );

void CAM_PitchUpDown( void ) { KeyDown(&cam_pitchup); }
void CAM_PitchUpUp( void ) { KeyUp(&cam_pitchup); }
void CAM_PitchDownDown( void ) { KeyDown(&cam_pitchdown); }
void CAM_PitchDownUp( void ) { KeyUp(&cam_pitchdown); }
void CAM_YawLeftDown( void ) { KeyDown(&cam_yawleft); }
void CAM_YawLeftUp( void ) { KeyUp(&cam_yawleft); }
void CAM_YawRightDown( void ) { KeyDown(&cam_yawright); }
void CAM_YawRightUp( void ) { KeyUp(&cam_yawright); }
void CAM_InDown( void ) { KeyDown(&cam_in); }
void CAM_InUp( void ) { KeyUp(&cam_in); }
void CAM_OutDown( void ) { KeyDown(&cam_out); }
void CAM_OutUp( void ) { KeyUp(&cam_out); }

/*
=================
CAM_ToThirdPerson
=================
*/
void CAM_ToThirdPerson( void )
{
	if (cl[0].maxclients > 1)
	{
		// no thirdperson in multiplayer.
		return;
	}

	if (!cam_thirdperson)
	{
		cam_thirdperson = 1;

		cam_ofs[YAW] = cl[0].viewangles[YAW];
		cam_ofs[PITCH] = cl[0].viewangles[PITCH];
		cam_ofs[2] = CAM_MIN_DIST;
	}

	Cvar_SetValue("cam_command", 0);
}

/*
=================
CAM_ToFirstPerson
=================
*/
void CAM_ToFirstPerson( void )
{
	cam_thirdperson = 0;

	Cvar_SetValue("cam_command", 0);
}

/*
================
CAM_ToggleSnapto
================
*/
void CAM_ToggleSnapto( void )
{
	cam_snapto.value = !cam_snapto.value;
}

/*
============
CAM_Init
============
*/
void CAM_Init( void )
{
	Cmd_AddCommand("+campitchup", CAM_PitchUpDown);
	Cmd_AddCommand("-campitchup", CAM_PitchUpUp);
	Cmd_AddCommand("+campitchdown", CAM_PitchDownDown);
	Cmd_AddCommand("-campitchdown", CAM_PitchDownUp);
	Cmd_AddCommand("+camyawleft", CAM_YawLeftDown);
	Cmd_AddCommand("-camyawleft", CAM_YawLeftUp);
	Cmd_AddCommand("+camyawright", CAM_YawRightDown);
	Cmd_AddCommand("-camyawright", CAM_YawRightUp);
	Cmd_AddCommand("+camin", CAM_InDown);
	Cmd_AddCommand("-camin", CAM_InUp);
	Cmd_AddCommand("+camout", CAM_OutDown);
	Cmd_AddCommand("-camout", CAM_OutUp);
	Cmd_AddCommand("thirdperson", CAM_ToThirdPerson);
	Cmd_AddCommand("firstperson", CAM_ToFirstPerson);
	Cmd_AddCommand("+cammousemove", CAM_StartMouseMove);
	Cmd_AddCommand("-cammousemove", CAM_EndMouseMove);
	Cmd_AddCommand("+camdistance", CAM_StartDistance);
	Cmd_AddCommand("-camdistance", CAM_EndDistance);
	Cmd_AddCommand("snapto", CAM_ToggleSnapto);

	Cvar_RegisterVariable(&cam_command);
	Cvar_RegisterVariable(&cam_snapto);
	Cvar_RegisterVariable(&cam_idealyaw);
	Cvar_RegisterVariable(&cam_idealpitch);
	Cvar_RegisterVariable(&cam_idealdist);
	Cvar_RegisterVariable(&cam_contain);

	Cvar_RegisterVariable(&c_maxpitch);
	Cvar_RegisterVariable(&c_minpitch);
	Cvar_RegisterVariable(&c_maxyaw);
	Cvar_RegisterVariable(&c_minyaw);
	Cvar_RegisterVariable(&c_maxdistance);
	Cvar_RegisterVariable(&c_mindistance);
}

/*
===============
CAM_ClearStates
===============
*/
void CAM_ClearStates( void )
{
	cam_pitchup.state = 0;
	cam_pitchdown.state = 0;
	cam_yawleft.state = 0;
	cam_yawright.state = 0;
	cam_in.state = 0;
	cam_out.state = 0;

	cam_thirdperson = 0;
	cam_command.value = 0;
	cam_mousemove = 0;

	cam_snapto.value = 0;
	cam_distancemove = 0;

	cam_ofs[0] = 0.0f;
	cam_ofs[1] = 0.0f;
	cam_ofs[2] = CAM_MIN_DIST;

	cam_idealpitch.value = cl[0].viewangles[PITCH];
	cam_idealyaw.value = cl[0].viewangles[YAW];
	cam_idealdist.value = CAM_MIN_DIST;
}

/*
==================
CAM_StartMouseMove
==================
*/
void CAM_StartMouseMove( void )
{
	//only move the cam with mouse if we are in third person.
	if (cam_thirdperson)
	{
		//set appropriate flags and initialize the old mouse position
		//variables for mouse camera movement
		if (!cam_mousemove)
		{
			cam_mousemove = 1;
			iMouseInUse = 1;
			cam_old_mouse_x = cam_mouse.x * sensitivity[0].value;
			cam_old_mouse_y = cam_mouse.y * sensitivity[0].value;
		}
	}
	//we are not in 3rd person view..therefore do not allow camera movement
	else
	{
		cam_mousemove = 0;
		iMouseInUse = 0;
	}
}

/*
================
CAM_EndMouseMove

the key has been released for camera movement
tell the engine that mouse camera movement is off
================
*/
void CAM_EndMouseMove( void )
{
	cam_mousemove = 0;
	iMouseInUse = 0;
}


/*
=================
CAM_StartDistance

routines to start the process of moving the cam in or out
using the mouse
=================
*/
void CAM_StartDistance( void )
{
	//only move the cam with mouse if we are in third person.
	if (cam_thirdperson)
	{
		//set appropriate flags and initialize the old mouse position
		//variables for mouse camera movement
		if (!cam_distancemove)
		{
			cam_distancemove = 1;
			cam_mousemove = 1;
			iMouseInUse = 1;
			cam_old_mouse_x = cam_mouse.x * sensitivity[0].value;
			cam_old_mouse_y = cam_mouse.y * sensitivity[0].value;
		}
	}
	//we are not in 3rd person view..therefore do not allow camera movement
	else
	{
		cam_distancemove = 0;
		cam_mousemove = 0;
		iMouseInUse = 0;
	}
}

/*
===============
CAM_EndDistance

the key has been released for camera movement
tell the engine that mouse camera movement is off
===============
*/
void CAM_EndDistance( void )
{
	cam_distancemove = 0;
	cam_mousemove = 0;
	iMouseInUse = 0;
}

/*
============
KeyDown
============
*/
void KeyDown( kbutton_t* b )
{
	int		k;
	const char* c;

	c = Cmd_Argv(2);
	if (c[0])
		k = atoi(c);
	else
		k = -1;		// typed manually at the console for continuous down

	if (k == b->down[0] || k == b->down[1])
		return;		// repeating key

	if (!b->down[0])
		b->down[0] = k;
	else if (!b->down[1])
		b->down[1] = k;
	else
	{
		Con_DPrintf("Three keys down for a button '%c' '%c' '%c'!\n", b->down[0], b->down[1], c);
		return;
	}

	if (b->state & 1)
		return;		// still down
	b->state |= 1 + 2;	// down + impulse down
}

/*
============
KeyUp
============
*/
void KeyUp( kbutton_t* b )
{
	int		k;
	const char* c;

	c = Cmd_Argv(2);
	if (c[0])
		k = atoi(c);
	else
	{ // typed manually at the console, assume for unsticking, so clear all
		b->down[0] = b->down[1] = 0;
		b->state = 4;	// impulse up
		return;
	}

	if (b->down[0] == k)
		b->down[0] = 0;
	else if (b->down[1] == k)
		b->down[1] = 0;
	else
		return;		// key up without corresponding down (menu pass through)
	if (b->down[0] || b->down[1])
	{
		//Con_Printf("Keys down for button: '%c' '%c' '%c' (%d,%d,%d)!\n", b->down[0], b->down[1], c, b->down[0], b->down[1], c);
		return;		// some other key is still holding it down
	}

	if (!(b->state & 1))
		return;		// still up (this should not happen)

	b->state &= ~1;		// now up
	b->state |= 4; 		// impulse up
}

/*
============
IN_CommandClient
============
*/
int IN_CommandClient( void )
{
	int localClient;

	localClient = atoi(Cmd_Argv(1));
	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS)
		return -1;

	return localClient;
}

/*
============
IN_ButtonDown
============
*/
void IN_ButtonDown( kbutton_t* b )
{
	int localClient = IN_CommandClient();

	if (localClient >= 0)
		KeyDown(&b[localClient]);
}

/*
============
IN_ButtonUp
============
*/
void IN_ButtonUp( kbutton_t* b )
{
	int localClient = IN_CommandClient();

	if (localClient >= 0)
		KeyUp(&b[localClient]);
}

void IN_KLookDown( void ) { IN_ButtonDown(in_klook); }
void IN_KLookUp( void ) { IN_ButtonUp(in_klook); }
void IN_MLookDown( void ) { IN_ButtonDown(in_mlook); }
/*
============
IN_MLookUp
============
*/
void IN_MLookUp( void )
{
	int localClient = IN_CommandClient();

	if (localClient < 0)
		return;

	KeyUp(&in_mlook[localClient]);
	if (!(in_mlook[localClient].state & 1) && lookspring.value)
		V_StartPitchDrift(localClient);
}
void IN_JLookDown( void ) { IN_ButtonDown(in_jlook); }
void IN_JLookUp( void ) { IN_ButtonUp(in_jlook); }
void IN_UpDown( void ) { IN_ButtonDown(in_up); }
void IN_UpUp( void ) { IN_ButtonUp(in_up); }
void IN_DownDown( void ) { IN_ButtonDown(in_down); }
void IN_DownUp( void ) { IN_ButtonUp(in_down); }
void IN_LeftDown( void ) { IN_ButtonDown(in_left); }
void IN_LeftUp( void ) { IN_ButtonUp(in_left); }
void IN_RightDown( void ) { IN_ButtonDown(in_right); }
void IN_RightUp( void ) { IN_ButtonUp(in_right); }
void IN_ForwardDown( void ) { IN_ButtonDown(in_forward); }
void IN_ForwardUp( void ) { IN_ButtonUp(in_forward); }
void IN_BackDown( void ) { IN_ButtonDown(in_back); }
void IN_BackUp( void ) { IN_ButtonUp(in_back); }
void IN_KbForwardDown( void ) { IN_ButtonDown(in_kbforward); }
void IN_KbForwardUp( void ) { IN_ButtonUp(in_kbforward); }
void IN_KbBackDown( void ) { IN_ButtonDown(in_kbback); }
void IN_KbBackUp( void ) { IN_ButtonUp(in_kbback); }
void IN_LookupDown( void ) { IN_ButtonDown(in_lookup); }
void IN_LookupUp( void ) { IN_ButtonUp(in_lookup); }
void IN_LookdownDown( void ) { IN_ButtonDown(in_lookdown); }
void IN_LookdownUp( void ) { IN_ButtonUp(in_lookdown); }
void IN_MoveleftDown( void ) { IN_ButtonDown(in_moveleft); }
void IN_MoveleftUp( void ) { IN_ButtonUp(in_moveleft); }
void IN_MoverightDown( void ) { IN_ButtonDown(in_moveright); }
void IN_MoverightUp( void ) { IN_ButtonUp(in_moveright); }
void IN_KbMoveleftDown( void ) { IN_ButtonDown(in_kbmoveleft); }
void IN_KbMoveleftUp( void ) { IN_ButtonUp(in_kbmoveleft); }
void IN_KbMoverightDown( void ) { IN_ButtonDown(in_kbmoveright); }
void IN_KbMoverightUp( void ) { IN_ButtonUp(in_kbmoveright); }
void IN_SpeedDown( void ) { IN_ButtonDown(in_speed); }
void IN_SpeedUp( void ) { IN_ButtonUp(in_speed); }
/*
==============
IN_ToggleSpeed
==============
*/
void IN_ToggleSpeed( void )
{
	int localClient = IN_CommandClient();

	if (localClient < 0)
		return;

	if (in_speed[localClient].state & 1)
		KeyUp(&in_speed[localClient]);
	else
		KeyDown(&in_speed[localClient]);
}
void IN_StrafeDown( void ) { IN_ButtonDown(in_strafe); }
void IN_StrafeUp( void ) { IN_ButtonUp(in_strafe); }
void IN_AttackDown( void ) { IN_ButtonDown(in_attack); }
/*
============
IN_AttackUp
============
*/
void IN_AttackUp( void )
{
	int localClient = IN_CommandClient();

	if (localClient < 0)
		return;

	KeyUp(&in_attack[localClient]);
	in_cancel[localClient] = 0;
}
void IN_Attack2Down( void ) { IN_ButtonDown(in_attack2); }
void IN_Attack2Up( void ) { IN_ButtonUp(in_attack2); }
void IN_UseDown( void ) { IN_ButtonDown(in_use); }
void IN_UseUp( void ) { IN_ButtonUp(in_use); }
void IN_JumpDown( void ) { IN_ButtonDown(in_jump); }
void IN_JumpUp( void ) { IN_ButtonUp(in_jump); }
/*
============
IN_DuckDown
============
*/
void IN_DuckDown( void )
{
	int localClient = IN_CommandClient();

	if (localClient < 0)
		return;

	if (sv_crouch_toggle[localClient].value > 0 && (in_duck[localClient].state & 1))
		KeyUp(&in_duck[localClient]);
	else
		KeyDown(&in_duck[localClient]);
}
/*
============
IN_DuckUp
============
*/
void IN_DuckUp( void )
{
	int localClient = IN_CommandClient();

	if (localClient < 0)
		return;

	if (sv_crouch_toggle[localClient].value <= 0)
		KeyUp(&in_duck[localClient]);
}
/*
=============
IN_ToggleDuck
=============
*/
void IN_ToggleDuck( void )
{
	int localClient = IN_CommandClient();

	if (localClient < 0)
		return;

	if (in_duck[localClient].state & 1)
		KeyUp(&in_duck[localClient]);
	else
		KeyDown(&in_duck[localClient]);
}
/*
============
IN_Cancel
============
*/
void IN_Cancel( void )
{
	int localClient = IN_CommandClient();

	if (localClient < 0)
		return;

	in_cancel[localClient] = 1;
}
/*
============
IN_Impulse
============
*/
void IN_Impulse( void )
{
	int localClient = IN_CommandClient();

	if (localClient < 0)
		return;

	in_impulse[localClient] = Q_atoi(Cmd_Argv(2));
}
void IN_ReloadDown( void ) { IN_ButtonDown(in_reload); }
void IN_ReloadUp( void ) { IN_ButtonUp(in_reload); }
void IN_Alt1Down( void ) { IN_ButtonDown(in_alt1); }
void IN_Alt1Up( void ) { IN_ButtonUp(in_alt1); }
void IN_Alt2Down( void ) { IN_ButtonDown(in_alt2); }
void IN_Alt2Up( void ) { IN_ButtonUp(in_alt2); }
void IN_LeftStickYLookDown( void ) { IN_ButtonDown(in_leftStickYLook); }
void IN_LeftStickYLookUp( void ) { IN_ButtonUp(in_leftStickYLook); }
void IN_LeftStickXLookDown( void ) { IN_ButtonDown(in_leftStickXLook); }
void IN_LeftStickXLookUp( void ) { IN_ButtonUp(in_leftStickXLook); }
void IN_RightStickYLookDown( void ) { IN_ButtonDown(in_rightStickYLook); }
void IN_RightStickYLookUp( void ) { IN_ButtonUp(in_rightStickYLook); }
void IN_RightStickXLookDown( void ) { IN_ButtonDown(in_rightStickXLook); }
void IN_RightStickXLookUp( void ) { IN_ButtonUp(in_rightStickXLook); }
void IN_LeftStickForwardMoveDown( void ) { IN_ButtonDown(in_leftStickForwardMove); }
void IN_LeftStickForwardMoveUp( void ) { IN_ButtonUp(in_leftStickForwardMove); }
void IN_LeftStickSideMoveDown( void ) { IN_ButtonDown(in_leftStickSideMove); }
void IN_LeftStickSideMoveUp( void ) { IN_ButtonUp(in_leftStickSideMove); }
void IN_RightStickForwardMoveDown( void ) { IN_ButtonDown(in_rightStickForwardMove); }
void IN_RightStickForwardMoveUp( void ) { IN_ButtonUp(in_rightStickForwardMove); }
void IN_RightStickSideMoveDown( void ) { IN_ButtonDown(in_rightStickSideMove); }
void IN_RightStickSideMoveUp( void ) { IN_ButtonUp(in_rightStickSideMove); }

/*
===============
CL_KeyState

Returns 0.25 if a key was pressed and released during the frame,
0.5 if it was pressed and held
0 if held then released, and
1.0 if held for the entire time
===============
*/
float CL_KeyState( kbutton_t* key )
{
	float		val;
	int			impulsedown, impulseup, down;

	impulsedown = key->state & 2;
	impulseup = key->state & 4;
	down = key->state & 1;
	val = 0;

	if (impulsedown && !impulseup)
	{
		// pressed and held this frame?
		val = down ? 0.5f : 0.0f;
	}

	if (impulseup && !impulsedown)
	{
		// released this frame?
		val = down ? 0.0f : 0.0f;
	}

	if (!impulsedown && !impulseup)
	{
		// held the entire frame?
		val = down ? 1.0f : 0.0f;
	}

	if (impulsedown && impulseup)
	{
		if (down)
		{
			// released and re-pressed this frame
			val = 0.75f;
		}
		else
		{
			// pressed and released this frame
			val = 0.25f;
		}
	}

	// clear impulses
	key->state &= 1;
	return val;
}


//==========================================================================

cvar_t	cl_upspeed = { "cl_upspeed", "320" };
cvar_t	cl_forwardspeed = { "cl_forwardspeed", "400", FCVAR_CONFIG };
cvar_t	cl_backspeed = { "cl_backspeed", "400", FCVAR_CONFIG };
cvar_t	cl_sidespeed = { "cl_sidespeed", "400" };

cvar_t	cl_movespeedkey = { "cl_movespeedkey", "0.3" };

cvar_t	cl_yawspeed = { "cl_yawspeed", "210" };
cvar_t	cl_pitchspeed = { "cl_pitchspeed", "225" };

cvar_t	cl_anglespeedkey = { "cl_anglespeedkey", "0.67" };


/*
================
CL_AdjustAngles

Moves the local angle positions
================
*/
void CL_AdjustAngles( int localClient )
{
	float	speed;
	float	up, down;
	float* viewangles = cl[localClient].viewangles;

	if (in_speed[localClient].state & 1)
		speed = host_frametime * cl_anglespeedkey.value;
	else
		speed = host_frametime;

	if (!(in_strafe[localClient].state & 1))
	{
		viewangles[YAW] -= speed * cl_yawspeed.value * CL_KeyState(&in_right[localClient]);
		viewangles[YAW] += speed * cl_yawspeed.value * CL_KeyState(&in_left[localClient]);
		viewangles[YAW] = anglemod(viewangles[YAW]);
	}
	if (in_klook[localClient].state & 1)
	{
		V_StopPitchDrift(localClient);
		viewangles[PITCH] -= speed * cl_pitchspeed.value * CL_KeyState(&in_forward[localClient]);
		viewangles[PITCH] += speed * cl_pitchspeed.value * CL_KeyState(&in_back[localClient]);
	}

	up = CL_KeyState(&in_lookup[localClient]);
	down = CL_KeyState(&in_lookdown[localClient]);

	viewangles[PITCH] -= speed * cl_pitchspeed.value * up;
	viewangles[PITCH] += speed * cl_pitchspeed.value * down;

	if (up || down)
		V_StopPitchDrift(localClient);

	if (viewangles[PITCH] > cl_pitchdown.value)
		viewangles[PITCH] = cl_pitchdown.value;
	if (viewangles[PITCH] < -cl_pitchup.value)
		viewangles[PITCH] = -cl_pitchup.value;

	if (viewangles[ROLL] > 50)
		viewangles[ROLL] = 50;
	if (viewangles[ROLL] < -50)
		viewangles[ROLL] = -50;
}

/*
================
CL_AnalogMove
================
*/
float CL_AnalogMove( kbutton_t* kbbutton, kbutton_t* padbutton, float speed, float scale, int* analog )
{
	float	key, pad;

	key = CL_KeyState(kbbutton);
	pad = CL_KeyState(padbutton);

	if (pad)
	{
		*analog = 1;
		return (speed * pad) * scale;
	}

	*analog = 0;
	return speed * key;
}

/*
================
CL_BaseMove

Send the intended movement message to the server
================
*/
void CL_BaseMove( usercmd_t* cmd, int localClient )
{
	client_state_t* pcl = &cl[localClient];

	if (cls[localClient].signon != SIGNONS)
		return;

	CL_AdjustAngles(localClient);

	Q_memset(cmd, 0, sizeof(*cmd));

	if (in_strafe[localClient].state & 1)
	{
		cmd->sidemove += cl_sidespeed.value * CL_KeyState(&in_right[localClient]);
		cmd->sidemove -= cl_sidespeed.value * CL_KeyState(&in_left[localClient]);
	}

	cmd->sidemove += CL_AnalogMove(&in_kbmoveright[localClient], &in_moveright[localClient],
		cl_sidespeed.value, padSideMove[localClient], &in_sideAnalog[localClient]);
	cmd->sidemove -= CL_AnalogMove(&in_kbmoveleft[localClient], &in_moveleft[localClient],
		cl_sidespeed.value, padSideMove[localClient], &in_sideAnalog[localClient]);

	cmd->upmove += cl_upspeed.value * CL_KeyState(&in_up[localClient]);
	cmd->upmove -= cl_upspeed.value * CL_KeyState(&in_down[localClient]);

	if (!(in_klook[localClient].state & 1))
	{
		cmd->forwardmove += CL_AnalogMove(&in_kbforward[localClient], &in_forward[localClient],
			cl_forwardspeed.value, padForwardMove[localClient], &in_forwardAnalog[localClient]);
		cmd->forwardmove -= CL_AnalogMove(&in_kbback[localClient], &in_back[localClient],
			cl_forwardspeed.value, padForwardMove[localClient], &in_forwardAnalog[localClient]);
	}

//
// adjust for speed key
//
	if (in_speed[localClient].state & 1)
	{
		cmd->forwardmove *= cl_movespeedkey.value;
		cmd->sidemove *= cl_movespeedkey.value;
		cmd->upmove *= cl_movespeedkey.value;
	}

	// clip to maxspeed
	if (pcl->maxspeed != 0.0f)
	{
		// scale the 3 speeds so that the total velocity is not > cl.maxspeed
		float fmov = sqrtf((cmd->forwardmove * cmd->forwardmove) + (cmd->sidemove * cmd->sidemove) + (cmd->upmove * cmd->upmove));

		if (fmov > pcl->maxspeed)
		{
			float fratio = pcl->maxspeed / fmov;

			cmd->forwardmove *= fratio;
			cmd->sidemove *= fratio;
			cmd->upmove *= fratio;
		}
	}

	cmd->lightlevel = pcl->light_level;
}

/*
============
CL_ButtonBits

Returns appropriate button info for keyboard and mouse state
Set bResetState to 1 to clear old state info
============
*/
int CL_ButtonBits( int bResetState, int localClient )
{
	int bits = 0;

	if (in_attack[localClient].state & 3)
	{
		bits |= IN_ATTACK;
	}

	if (in_duck[localClient].state & 3)
	{
		bits |= IN_DUCK;
	}

	if (in_jump[localClient].state & 3)
	{
		bits |= IN_JUMP;
	}

	if ((in_forward[localClient].state | in_kbforward[localClient].state) & 3)
	{
		bits |= IN_FORWARD;
	}

	if ((in_back[localClient].state | in_kbback[localClient].state) & 3)
	{
		bits |= IN_BACK;
	}

	if (in_use[localClient].state & 3)
	{
		bits |= IN_USE;
	}

	if (in_cancel[localClient])
	{
		bits |= IN_CANCEL;
	}

	if (in_left[localClient].state & 3)
	{
		bits |= IN_LEFT;
	}

	if (in_right[localClient].state & 3)
	{
		bits |= IN_RIGHT;
	}

	if ((in_moveleft[localClient].state | in_kbmoveleft[localClient].state) & 3)
	{
		bits |= IN_MOVELEFT;
	}

	if ((in_moveright[localClient].state | in_kbmoveright[localClient].state) & 3)
	{
		bits |= IN_MOVERIGHT;
	}

	if (in_attack2[localClient].state & 3)
	{
		bits |= IN_ATTACK2;
	}

	if (in_reload[localClient].state & 3)
	{
		bits |= IN_RELOAD;
	}

	if (in_alt1[localClient].state & 3)
	{
		bits |= IN_ALT1;
	}

	if (in_alt2[localClient].state & 3)
	{
		bits |= IN_ALT2;
	}

	if (bResetState)
	{
		in_attack[localClient].state &= ~2;
		in_duck[localClient].state &= ~2;
		in_jump[localClient].state &= ~2;
		in_forward[localClient].state &= ~2;
		in_back[localClient].state &= ~2;
		in_use[localClient].state &= ~2;
		in_left[localClient].state &= ~2;
		in_right[localClient].state &= ~2;
		in_moveleft[localClient].state &= ~2;
		in_moveright[localClient].state &= ~2;
		in_attack2[localClient].state &= ~2;
		in_reload[localClient].state &= ~2;
		in_alt1[localClient].state &= ~2;
		in_alt2[localClient].state &= ~2;
	}

	return bits;
}

/*
============
CL_ResetButtonBits

============
*/
void CL_ResetButtonBits( int bits, int localClient )
{
	int bitsNew = CL_ButtonBits(0, localClient) ^ bits;

	// Has the attack button been changed
	if (bitsNew & IN_ATTACK)
	{
		// Was it pressed? or let go?
		if (bits & IN_ATTACK)
		{
			KeyDown(&in_attack[localClient]);
		}
		else
		{
			// totally clear state
			in_attack[localClient].state &= ~7;
		}
	}
}

/*
============
IN_Init
============
*/
void IN_Init( void )
{
	Cmd_AddCommand("+moveup", IN_UpDown);
	Cmd_AddCommand("-moveup", IN_UpUp);
	Cmd_AddCommand("+movedown", IN_DownDown);
	Cmd_AddCommand("-movedown", IN_DownUp);
	Cmd_AddCommand("+left", IN_LeftDown);
	Cmd_AddCommand("-left", IN_LeftUp);
	Cmd_AddCommand("+right", IN_RightDown);
	Cmd_AddCommand("-right", IN_RightUp);
	Cmd_AddCommand("+forward", IN_ForwardDown);
	Cmd_AddCommand("-forward", IN_ForwardUp);
	Cmd_AddCommand("+back", IN_BackDown);
	Cmd_AddCommand("-back", IN_BackUp);
	Cmd_AddCommand("+kbforward", IN_KbForwardDown);
	Cmd_AddCommand("-kbforward", IN_KbForwardUp);
	Cmd_AddCommand("+kbback", IN_KbBackDown);
	Cmd_AddCommand("-kbback", IN_KbBackUp);
	Cmd_AddCommand("+lookup", IN_LookupDown);
	Cmd_AddCommand("-lookup", IN_LookupUp);
	Cmd_AddCommand("+lookdown", IN_LookdownDown);
	Cmd_AddCommand("-lookdown", IN_LookdownUp);
	Cmd_AddCommand("+strafe", IN_StrafeDown);
	Cmd_AddCommand("-strafe", IN_StrafeUp);
	Cmd_AddCommand("+moveleft", IN_MoveleftDown);
	Cmd_AddCommand("-moveleft", IN_MoveleftUp);
	Cmd_AddCommand("+moveright", IN_MoverightDown);
	Cmd_AddCommand("-moveright", IN_MoverightUp);
	Cmd_AddCommand("+kbmoveleft", IN_KbMoveleftDown);
	Cmd_AddCommand("-kbmoveleft", IN_KbMoveleftUp);
	Cmd_AddCommand("+kbmoveright", IN_KbMoverightDown);
	Cmd_AddCommand("-kbmoveright", IN_KbMoverightUp);
	Cmd_AddCommand("+speed", IN_SpeedDown);
	Cmd_AddCommand("-speed", IN_SpeedUp);
	Cmd_AddCommand("tspeed", IN_ToggleSpeed);
	Cmd_AddCommand("+attack", IN_AttackDown);
	Cmd_AddCommand("-attack", IN_AttackUp);
	Cmd_AddCommand("+attack2", IN_Attack2Down);
	Cmd_AddCommand("-attack2", IN_Attack2Up);
	Cmd_AddCommand("+use", IN_UseDown);
	Cmd_AddCommand("-use", IN_UseUp);
	Cmd_AddCommand("+jump", IN_JumpDown);
	Cmd_AddCommand("-jump", IN_JumpUp);
	Cmd_AddCommand("impulse", IN_Impulse);
	Cmd_AddCommand("+klook", IN_KLookDown);
	Cmd_AddCommand("-klook", IN_KLookUp);
	Cmd_AddCommand("+mlook", IN_MLookDown);
	Cmd_AddCommand("-mlook", IN_MLookUp);
	Cmd_AddCommand("+jlook", IN_JLookDown);
	Cmd_AddCommand("-jlook", IN_JLookUp);
	Cmd_AddCommand("+duck", IN_DuckDown);
	Cmd_AddCommand("-duck", IN_DuckUp);
	Cmd_AddCommand("tduck", IN_ToggleDuck);
	Cmd_AddCommand("+reload", IN_ReloadDown);
	Cmd_AddCommand("-reload", IN_ReloadUp);
	Cmd_AddCommand("+alt1", IN_Alt1Down);
	Cmd_AddCommand("-alt1", IN_Alt1Up);
	Cmd_AddCommand("+alt2", IN_Alt2Down);
	Cmd_AddCommand("-alt2", IN_Alt2Up);
	Cmd_AddCommand("+leftStickYLook", IN_LeftStickYLookDown);
	Cmd_AddCommand("-leftStickYLook", IN_LeftStickYLookUp);
	Cmd_AddCommand("+leftStickXLook", IN_LeftStickXLookDown);
	Cmd_AddCommand("-leftStickXLook", IN_LeftStickXLookUp);
	Cmd_AddCommand("+rightStickYLook", IN_RightStickYLookDown);
	Cmd_AddCommand("-rightStickYLook", IN_RightStickYLookUp);
	Cmd_AddCommand("+rightStickXLook", IN_RightStickXLookDown);
	Cmd_AddCommand("-rightStickXLook", IN_RightStickXLookUp);
	Cmd_AddCommand("+leftStickForwardMove", IN_LeftStickForwardMoveDown);
	Cmd_AddCommand("-leftStickForwardMove", IN_LeftStickForwardMoveUp);
	Cmd_AddCommand("+leftStickSideMove", IN_LeftStickSideMoveDown);
	Cmd_AddCommand("-leftStickSideMove", IN_LeftStickSideMoveUp);
	Cmd_AddCommand("+rightStickForwardMove", IN_RightStickForwardMoveDown);
	Cmd_AddCommand("-rightStickForwardMove", IN_RightStickForwardMoveUp);
	Cmd_AddCommand("+rightStickSideMove", IN_RightStickSideMoveDown);
	Cmd_AddCommand("-rightStickSideMove", IN_RightStickSideMoveUp);

	memset(in_leftStickYLook, 0, sizeof(in_leftStickYLook));
	memset(in_leftStickXLook, 0, sizeof(in_leftStickXLook));
	memset(in_rightStickYLook, 0, sizeof(in_rightStickYLook));
	memset(in_rightStickXLook, 0, sizeof(in_rightStickXLook));
	memset(in_leftStickForwardMove, 0, sizeof(in_leftStickForwardMove));
	memset(in_leftStickSideMove, 0, sizeof(in_leftStickSideMove));
	memset(in_rightStickForwardMove, 0, sizeof(in_rightStickForwardMove));
	memset(in_rightStickSideMove, 0, sizeof(in_rightStickSideMove));
	memset(in_mlook, 0, sizeof(in_mlook));
	memset(in_klook, 0, sizeof(in_klook));
	memset(in_jlook, 0, sizeof(in_jlook));
	memset(in_left, 0, sizeof(in_left));
	memset(in_right, 0, sizeof(in_right));
	memset(in_forward, 0, sizeof(in_forward));
	memset(in_back, 0, sizeof(in_back));
	memset(in_kbmoveleft, 0, sizeof(in_kbmoveleft));
	memset(in_kbmoveright, 0, sizeof(in_kbmoveright));
	memset(in_kbforward, 0, sizeof(in_kbforward));
	memset(in_kbback, 0, sizeof(in_kbback));
	memset(in_lookup, 0, sizeof(in_lookup));
	memset(in_lookdown, 0, sizeof(in_lookdown));
	memset(in_moveleft, 0, sizeof(in_moveleft));
	memset(in_moveright, 0, sizeof(in_moveright));
	memset(in_strafe, 0, sizeof(in_strafe));
	memset(in_speed, 0, sizeof(in_speed));
	memset(in_use, 0, sizeof(in_use));
	memset(in_jump, 0, sizeof(in_jump));
	memset(in_attack, 0, sizeof(in_attack));
	memset(in_attack2, 0, sizeof(in_attack2));
	memset(in_up, 0, sizeof(in_up));
	memset(in_down, 0, sizeof(in_down));
	memset(in_alt1, 0, sizeof(in_alt1));
	memset(in_alt2, 0, sizeof(in_alt2));
	memset(in_duck, 0, sizeof(in_duck));
	memset(in_reload, 0, sizeof(in_reload));
	memset(in_impulse, 0, sizeof(in_impulse));
	memset(in_cancel, 0, sizeof(in_cancel));

	CAM_Init();
}

/*
============
CL_RegisterInputCvars
============
*/
void CL_RegisterInputCvars( int localClient )
{
	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS)
		return;

	if (localClient == 0)
	{
		Cvar_RegisterVariable(&cl_upspeed);
		Cvar_RegisterVariable(&cl_forwardspeed);
		Cvar_RegisterVariable(&cl_sidespeed);
		Cvar_RegisterVariable(&cl_movespeedkey);
		Cvar_RegisterVariable(&cl_yawspeed);
		Cvar_RegisterVariable(&cl_pitchspeed);
		Cvar_RegisterVariable(&cl_anglespeedkey);
		Cvar_RegisterVariable(&lookspring);
		Cvar_RegisterVariable(&lookstrafe);
		Cvar_RegisterVariable(&cl_pitchup);
		Cvar_RegisterVariable(&cl_pitchdown);
		Cvar_RegisterVariable(&cl_nodelta);
	}

	Cvar_RegisterVariable(&m_pitch[localClient]);
	Cvar_RegisterVariable(&m_yaw[localClient]);
	Cvar_RegisterVariable(&m_forward[localClient]);
	Cvar_RegisterVariable(&m_side[localClient]);
	Cvar_RegisterVariable(&sensitivity[localClient]);
	Cvar_RegisterVariable(&vibratePlayer[localClient]);
	Cvar_RegisterVariable(&smallAnalogZone[localClient]);
}

/*
===============================================================================

MOUSE

===============================================================================
*/

// mouse variables
cvar_t	m_filter = { "m_filter", "0", FCVAR_CONFIG };

int			mouse_buttons;
int			mouse_oldbuttonstate;
int			mouse_x, mouse_y, old_mouse_x, old_mouse_y, mx_accum, my_accum;

int			mouseactive;
int			mouseinitialized;
int			mouseactivatetoggle;

// joystick variables
cvar_t	in_joystick = { "joystick", "0", FCVAR_ARCHIVE };
cvar_t	joy_name = { "joyname", "joystick" };
cvar_t	joy_advanced = { "joyadvanced", "0" };
cvar_t	joy_advaxisx = { "joyadvaxisx", "0" };
cvar_t	joy_advaxisy = { "joyadvaxisy", "0" };
cvar_t	joy_advaxisz = { "joyadvaxisz", "0" };
cvar_t	joy_advaxisr = { "joyadvaxisr", "0" };
cvar_t	joy_advaxisu = { "joyadvaxisu", "0" };
cvar_t	joy_advaxisv = { "joyadvaxisv", "0" };
cvar_t	joy_forwardthreshold = { "joyforwardthreshold", "0.15" };
cvar_t	joy_sidethreshold = { "joysidethreshold", "0.15" };
cvar_t	joy_forwardsensitivity = { "joyforwardsensitivity", "-1.0" };
cvar_t	joy_sidesensitivity = { "joysidesensitivity", "-1.0" };
cvar_t	joy_wwhack1 = { "joywwhack1", "0.0" };
cvar_t	joy_wwhack2 = { "joywwhack2", "0.0" };
extern float	mouse_sensitivity;

/*
===========
Force_CenterView_f
===========
*/
void Force_CenterView_f( void )
{
	int localClient;

	if (!iMouseInUse)
	{
		localClient = IN_CommandClient();
		if (localClient >= 0)
			cl[localClient].viewangles[PITCH] = 0;
	}
}


/*
============
IN_ShowMouse
============
*/
void IN_ShowMouse( void )
{
}


/*
===========
IN_ActivateMouse
===========
*/
void IN_ActivateMouse( void )
{
	mouseactivatetoggle = 1;

	if (mouseinitialized)
	{
		mouseactive = 1;
	}
}


/*
=====================
IN_SetQuakeMouseState
=====================
*/
void IN_SetQuakeMouseState( void )
{
}


/*
===========
IN_DeactivateMouse
===========
*/
void IN_DeactivateMouse( void )
{
	mouseactivatetoggle = 0;

	if (mouseinitialized)
	{
		mouseactive = 0;
	}
}


/*
============================
IN_RestoreOriginalMouseState
============================
*/
void IN_RestoreOriginalMouseState( void )
{
}


/*
===========
IN_StartupMouse
===========
*/
void IN_StartupMouse( void )
{
	if (COM_CheckParm("-nomouse"))
		return;

	if (!USBMouse_Init())
		return;

	mouseinitialized = 1;

	mouse_buttons = 3;
}


/*
===========
IN_InitMouse
===========
*/
void IN_InitMouse( void )
{
	// mouse variables
	Cvar_RegisterVariable(&m_filter);

	// joystick variables
	Cvar_RegisterVariable(&joypitchthreshold);
	Cvar_RegisterVariable(&joyyawthreshold);
	Cvar_RegisterVariable(&joypitchsensitivity[0]);
	Cvar_RegisterVariable(&joyyawsensitivity[0]);
	Cvar_RegisterVariable(&joypitchsensitivity[1]);
	Cvar_RegisterVariable(&joyyawsensitivity[1]);

	Cmd_AddCommand("force_centerview", Force_CenterView_f);

	IN_StartupMouse();
}


/*
============
IN_Shutdown
============
*/
void IN_Shutdown( void )
{
	IN_DeactivateMouse();
	IN_ShowMouse();
}


/*
===========
IN_MouseEvent
===========
*/
void IN_MouseEvent( int mstate )
{
	int	i;

	if (mouseactive)
	{
	// perform button actions
		for (i = 0; i < mouse_buttons; i++)
		{
			if ((mstate & (1 << i)) &&
				!(mouse_oldbuttonstate & (1 << i)))
			{
				Key_Event(200 + i, 1);
			}

			if (!(mstate & (1 << i)) &&
				(mouse_oldbuttonstate & (1 << i)))
			{
				Key_Event(200 + i, 0);
			}
		}

		mouse_oldbuttonstate = mstate;
	}
}

/*
==========================
IN_WhateverGearboxPutThere
==========================
*/
void IN_WhateverGearboxPutThere( void )
{
    // like really
}


/*
===========
IN_MouseMove
===========
*/
void IN_MouseMove( usercmd_t* cmd, int localClient )
{
	signed char			dx, dy;
	int					mx, my;
	float* viewangles = cl[localClient].viewangles;

	if (iMouseInUse || key_dest == key_frontend)
		return;

	USBMouse_Update(0);
	USBMouse_GetMovement(&dx, &dy);
	mx = dx + mx_accum;
	my = dy + my_accum;
	mx_accum = 0;
	my_accum = 0;

//	if (mx || my)
//		Con_DPrintf("mx=%d, my=%d\n", mx, my);

	if (m_filter.value)
	{
		mouse_x = (mx + old_mouse_x) * 0.5f;
		mouse_y = (my + old_mouse_y) * 0.5f;
	}
	else
	{
		mouse_x = mx;
		mouse_y = my;
	}

	old_mouse_x = mx;
	old_mouse_y = my;

	mouse_x *= mouse_sensitivity;
	mouse_y *= mouse_sensitivity;

// add mouse X/Y movement to cmd
	if ((in_strafe[localClient].state & 1) || (lookstrafe.value && (in_mlook[localClient].state & 1)))
		cmd->sidemove += m_side[localClient].value * mouse_x;
	else
		viewangles[YAW] -= m_yaw[localClient].value * mouse_x;

	if (in_mlook[localClient].state & 1)
		V_StopPitchDrift(localClient);

	if ((in_mlook[localClient].state & 1) && !(in_strafe[localClient].state & 1))
	{
		viewangles[PITCH] += m_pitch[localClient].value * mouse_y;
		if (viewangles[PITCH] > cl_pitchdown.value)
			viewangles[PITCH] = cl_pitchdown.value;
		if (viewangles[PITCH] < -cl_pitchup.value)
			viewangles[PITCH] = -cl_pitchup.value;
	}
	else
	{
		if ((in_strafe[localClient].state & 1) && noclip_anglehack)
			cmd->upmove -= m_forward[localClient].value * mouse_y;
		else
			cmd->forwardmove -= m_forward[localClient].value * mouse_y;
	}
}


/*
===========
IN_Move
===========
*/
void IN_Move( usercmd_t* cmd, int localClient )
{
	client_state_t* pcl = &cl[localClient];

	if (!iMouseInUse && mouseactive)
	{
		IN_MouseMove(cmd, localClient);
	}

	Pad_Move(localClient);

	if (pcl->viewtarget > 0 && pcl->viewtarget < sv.num_edicts && gEntityInterface.pfnLocalClientViewChanged)
		gEntityInterface.pfnLocalClientViewChanged(localClient + 1, pcl->viewangles, pcl->viewtargetposition);
}


/*
===========
IN_Accumulate
===========
*/
void IN_Accumulate( void )
{
	signed char		dx, dy;

	//only accumulate mouse if we are not moving the camera with the mouse
	if (!iMouseInUse && key_dest != key_frontend)
	{
		if (mouseactive)
		{
			USBMouse_Update(0);
			USBMouse_GetMovement(&dx, &dy);

			mx_accum += dx;
			my_accum += dy;
		}
	}
}


/*
===================
IN_ClearStates
===================
*/
void IN_ClearStates( void )
{
	if (mouseactive)
	{
		mx_accum = 0;
		my_accum = 0;
		mouse_oldbuttonstate = 0;
	}
}
