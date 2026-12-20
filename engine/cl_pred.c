#include "client.h"
#include "cvar.h"
#include "mathlib.h"
#include "pmove.h"

#define CAM_FIRSTPERSON		2
#define CAM_TOPDOWN			3

cvar_t	cl_dumpents = { "cl_dumpents", "0" };

extern cvar_t	pm_nostudio;
extern cvar_t	pm_nocomplex;
extern cvar_t	pm_worldonly;
extern cvar_t	pm_nostucktouch;

/*
==============
CL_PredictMove
==============
*/
void CL_PredictMove( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	client_static_t* pcls = &cls[localClient];
	frame_t* from;

	if (pcl->intermission)
		return;

	if (!pcl->validsequence)
		return;

	if (pcls->netchan.outgoing_sequence - pcls->netchan.incoming_sequence >= cl_update_backup[localClient] - 1)
		return;

	VectorCopy(pcl->viewangles, pcl->simangles);

	if (!pcl->frames || pcl->playernum < 0 || pcl->playernum >= MAX_CLIENTS)
		return;

	// this is the last frame received from the server
	from = &pcl->frames[pcls->netchan.incoming_sequence & cl_update_mask[localClient]];

	if (pcl->spectator)
	{
		if (autocam[localClient] == CAM_FIRSTPERSON)
		{
			VectorCopy(from->playerstate[spec_track[localClient]].velocity, pcl->simvel);
			VectorCopy(from->playerstate[spec_track[localClient]].origin, pcl->simorg);
			return;
		}

		if (autocam[localClient] == CAM_TOPDOWN)
		{
			float pos[3];

			Cam_GetTopDownOrigin(from->playerstate[spec_track[localClient]].origin, pos);
			VectorCopy(from->playerstate[spec_track[localClient]].velocity, pcl->simvel);
			VectorCopy(pos, pcl->simorg);
			return;
		}
	}

	VectorCopy(from->playerstate[pcl->playernum].velocity, pcl->simvel);
	VectorCopy(from->playerstate[pcl->playernum].origin, pcl->simorg);
}


/*
==============
CL_InitPrediction
==============
*/
void CL_InitPrediction( void )
{
	Cvar_RegisterVariable(&pm_nostudio);
	Cvar_RegisterVariable(&pm_nocomplex);
	Cvar_RegisterVariable(&pm_worldonly);
	Cvar_RegisterVariable(&pm_nostucktouch);
}
