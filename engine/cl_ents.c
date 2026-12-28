// cl_ents.c -- entity parsing and management

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "cl_input.h"
#include "cl_tent.h"
#include "common.h"
#include "console.h"
#include "customentity.h"
#include "cvar.h"
#include "host.h"
#include "mathlib.h"
#include "pmove.h"
#include "r_part.h"
#include "sys.h"
#include "view.h"
#include "../Gbx/Jade/Memory.h"

#define ENTITY_NORMAL	0
#define ENTITY_BEAM		1

#define MAX_PACKET_ENTITIES	256

#define U_MOREBITS		(1U<<0)
#define U_ORIGIN1		(1U<<1)
#define U_ORIGIN2		(1U<<2)
#define U_ORIGIN3		(1U<<3)
#define U_REMOVE		(1U<<4)
#define U_ANGLE2		(1U<<5)
#define U_MOVETYPE		(1U<<6)
#define U_FRAME			(1U<<7)
#define U_EVENMOREBITS	(1U<<8)
#define U_ANGLE1		(1U<<9)
#define U_ANGLE3		(1U<<10)
#define U_MODELINDEX	(1U<<11)
#define U_SEQUENCE		(1U<<12)
#define U_CUSTOM		(1U<<13)
#define U_EFFECTS		(1U<<14)
#define U_LONGENTITY	(1U<<15)
#define U_FRAMERATE		(1U<<16)
#define U_COLORMAP		(1U<<18)
#define U_CONTENTS		(1U<<19)
#define U_RENDER		(1U<<20)
#define U_MONSTERMOVE	(1U<<21)
#define U_BODY			(1U<<22)
#define U_YETMOREBITS	(1U<<23)
#define U_CONTROLLER1	(1U<<24)
#define U_BLENDING1		(1U<<28)
#define U_SCALE			(1U<<30)
#define U_BBOXBITS		(1U<<31)

#define U_BBOXMINS1		(1U<<0)
#define U_BBOXMAXS1		(1U<<3)
#define U_AIMENT		(1U<<6)
#define U_WEAPONMODEL	(1U<<8)

#define PN_SPECTATOR	(1U<<6)

#define EF_ROCKET		1		// leave a trail
#define EF_GRENADE		2		// leave a trail
#define EF_GIB			4		// leave a trail
#define EF_TRACER		16		// green split trail
#define EF_ZOMGIB		32		// small blood trail
#define EF_TRACER2		64		// orange split trail + rotate
#define EF_TRACER3		128		// purple trail

#define ST_RAND			1

#define CAM_FIRSTPERSON	2
#define CAM_TOPDOWN		3

#define MAX_PACKET_FLAGS	166

float RandomFloat( float low, float high );
void Host_EndGame( const char* fmt, ... );
void Cam_GetPredictedFirstPersonOrigin( float* vec, int localClient );
void Cam_GetPredictedTopDownOrigin( float* vec, int localClient );

extern int autocam[MAX_LOCAL_CLIENTS];
extern int spec_track[MAX_LOCAL_CLIENTS];
extern particle_t* free_particles;
extern particle_t* active_particles;

cvar_t cl_pred_maxtime = { "cl_pred_maxtime", "255", FCVAR_ARCHIVE };
cvar_t cl_pred_fraction = { "cl_pred_fraction", "0.5", FCVAR_ARCHIVE };

int cl_playerindex; // player index

int cl_numvisedicts[MAX_LOCAL_CLIENTS], cl_oldnumvisedicts[MAX_LOCAL_CLIENTS], cl_numbeamentities[MAX_LOCAL_CLIENTS];
cl_entity_t* cl_visedicts[MAX_LOCAL_CLIENTS], * cl_oldvisedicts[MAX_LOCAL_CLIENTS];
cl_entity_t* cl_beamentities[MAX_LOCAL_CLIENTS][MAX_BEAMENTS];

int packet_flags[MAX_LOCAL_CLIENTS][MAX_PACKET_FLAGS];

int	playerbitcounts[32];	/// just for protocol profiling

/*
=========================================================================

PACKET ENTITY PARSING / LINKING

=========================================================================
*/

/*
==================
CL_ParseAnimtime
==================
*/
float CL_ParseAnimtime( float time )
{
	float animtime, delta;

	delta = (int)(time * 100.0f) - (byte)(int)(time * 100.0f);
	animtime = (MSG_ReadBits(8) / 100.0f) + (delta / 100.0f);
	while (animtime > time + 0.1f)
		animtime -= 2.56f;

	return animtime;
}

/*
===============
CL_LogUserCmd
===============
*/
void CL_LogUserCmd( const char* pszFile, usercmd_t* cmd )
{
	char	str[128];

	sprintf(str, "t %i", cmd->msec);
	if (cmd->buttons & IN_DUCK)
		strcat(str, " duck");
	strcat(str, "\n");

	COM_Log(pszFile, str);
}

/*
==================
CL_ParseDeltaFlags

==================
*/
int CL_ParseDeltaFlags( unsigned int* flags, unsigned int* bboxflags )
{
	unsigned int	bits, bboxbits;
	int				num;

	bboxbits = 0;

	bits = MSG_ReadBits(8);

	// read in the low order bits
	if (bits & U_MOREBITS)
		bits |= MSG_ReadBits(8) << 8;

	if (bits & U_EVENMOREBITS)
		bits |= MSG_ReadBits(8) << 16;

	if (bits & U_YETMOREBITS)
		bits |= MSG_ReadBits(8) << 24;

	if (bits & U_BBOXBITS)
		bboxbits = MSG_ReadBits(8);

	if (bits & U_LONGENTITY)
		num = MSG_ReadBits(10);
	else
		num = MSG_ReadBits(8);

	*flags = bits;
	*bboxflags = bboxbits;

	return num;
}

/*
==================
CL_ReadEntityCoord

==================
*/
float CL_ReadEntityCoord( void )
{
	return MSG_ReadSignedBits(16) * 0.125f;
}

/*
==================
CL_ReadEntityModel
==================
*/
int CL_ReadEntityModel( void )
{
	return MSG_ReadBits(MSG_ReadBit() ? 10 : 8);
}

int	custombitcounts[32];	/// just for protocol profiling

/*
==================
CL_ParseCustomEntity

Can go from either a baseline or a previous packet_entity
==================
*/
void CL_ParseCustomEntity( const entity_state_t* from, entity_state_t* to, unsigned int bits, unsigned int custombits, int number )
{
	int			i;

	(void)custombits;

	// set everything to the state we are delta'ing from
	*to = *from;

	to->entityType = ENTITY_BEAM;
	to->number = number;

	// count the bits for net profiling
	for (i = 0; i < 32; i++)
	{
		if (bits & (1U << i))
			custombitcounts[i]++;
	}

	to->flags = bits;

	for (i = 0; i < 3; i++)
	{
		if (bits & (U_BEAM_STARTX << i))
			to->origin[i] = CL_ReadEntityCoord();
	}

	for (i = 0; i < 3; i++)
	{
		if (bits & (U_BEAM_ENDX << i))
			to->angles[i] = CL_ReadEntityCoord();
	}

	if (bits & U_BEAM_ENTS)
	{
		to->sequence = MSG_ReadBits(16);
		to->skin = MSG_ReadBits(16);
	}

	if (bits & U_BEAM_TYPE)
		to->rendermode = MSG_ReadBits(8);

	if (bits & U_BEAM_MODEL)
	{
		to->modelindex = MSG_ReadBits(16);
		if (to->modelindex >= MAX_MODELS)
			Host_Error("CL_ParseCustomEntity: bad model number");
	}

	if (bits & U_BEAM_WIDTH)
		to->scale = MSG_ReadBits(8) * 0.1f;

	if (bits & U_BEAM_NOISE)
		to->body = MSG_ReadBits(8);

	if (bits & U_BEAM_RENDER)
	{
		to->rendercolor.r = MSG_ReadBits(8);
		to->rendercolor.g = MSG_ReadBits(8);
		to->rendercolor.b = MSG_ReadBits(8);
		to->renderfx = MSG_ReadBits(8);
	}

	if (bits & U_BEAM_BRIGHTNESS)
		to->renderamt = MSG_ReadBits(8);

	if (bits & U_BEAM_FRAME)
		to->frame = MSG_ReadBits(8);

	if (bits & U_BEAM_SCROLL)
		to->animtime = MSG_ReadBits(8) * 0.1f;
}

int	bitcounts[32 + 8];	/// just for protocol profiling

/*
==================
CL_ParseDelta

Can go from either a baseline or a previous packet_entity
==================
*/
void CL_ParseDelta( const entity_state_t* from, entity_state_t* to, unsigned int bits, unsigned int bboxbits, int number )
{
	int			i;

	// set everything to the state we are delta'ing from
	*to = *from;

	to->entityType = ENTITY_NORMAL;
	to->number = number;

	// count the bits for net profiling
	for (i = 0; i < 32; i++)
	{
		if ((1U << i) & bits)
			bitcounts[i]++;
	}

	for (i = 0; i < 8; i++)
	{
		if ((1U << i) & bboxbits)
			bitcounts[32 + i]++;
	}

	to->flags = bits;

	if (bits & U_MODELINDEX)
	{
		to->modelindex = CL_ReadEntityModel();
#if HLGBX_FIXES
		if (to->modelindex >= MAX_MODELS)
			Host_Error("CL_ParseDelta: bad model number");
#endif
	}

	if (bits & U_FRAME)
		to->frame = MSG_ReadBits(8);

	if (bits & U_MOVETYPE)
		to->movetype = MSG_ReadBits(4);

	if (bits & U_COLORMAP)
		to->colormap = MSG_ReadBits(16);

	if (bits & U_CONTENTS)
	{
		to->skin = MSG_ReadBits(10);
		to->solid = MSG_ReadBits(3);
	}

	if (bits & U_SCALE)
		to->scale = MSG_ReadBits(16) / 256.0f;

	if (bits & U_EFFECTS)
		to->effects = MSG_ReadBits(10);

	if (bits & U_ORIGIN1)
		to->origin[0] = CL_ReadEntityCoord();

	if (bits & U_ANGLE1)
		to->angles[0] = MSG_ReadBitAngle(11);

	if (bits & U_ORIGIN2)
		to->origin[1] = CL_ReadEntityCoord();

	if (bits & U_ANGLE2)
		to->angles[1] = MSG_ReadBitAngle(13);

	if (bits & U_ORIGIN3)
		to->origin[2] = CL_ReadEntityCoord();

	if (bits & U_ANGLE3)
		to->angles[2] = MSG_ReadBitAngle(11);

	if (bits & U_SEQUENCE)
	{
		to->sequence = MSG_ReadBits(8);
		to->animtime = CL_ParseAnimtime(cl[0].time);
	}

	if (bits & U_FRAMERATE)
		to->framerate = MSG_ReadSignedBits(8) / 16.0f;

	for (i = 0; i < 4; i++)
	{
		if (bits & (U_CONTROLLER1 << i))
			to->controller[i] = MSG_ReadBits(8);
	}

	for (i = 0; i < 2; i++)
	{
		if (bits & (U_BLENDING1 << i))
			to->blending[i] = MSG_ReadBits(8);
	}

	if (bits & U_BODY)
		to->body = MSG_ReadBits(10);

	if (bits & U_RENDER)
	{
		to->rendermode = MSG_ReadBits(8);
		to->renderamt = MSG_ReadBits(8);
		to->rendercolor.r = MSG_ReadBits(8);
		to->rendercolor.g = MSG_ReadBits(8);
		to->rendercolor.b = MSG_ReadBits(8);
		to->renderfx = MSG_ReadBits(8);
	}

	for (i = 0; i < 3; i++)
	{
		if (bboxbits & (U_BBOXMINS1 << i))
			to->mins[i] = CL_ReadEntityCoord();
	}

	for (i = 0; i < 3; i++)
	{
		if (bboxbits & (U_BBOXMAXS1 << i))
			to->maxs[i] = CL_ReadEntityCoord();
	}

	if (bboxbits & U_AIMENT)
		to->aiment = MSG_ReadBits(10);

	if (bboxbits & U_WEAPONMODEL)
		to->weaponmodel = CL_ReadEntityModel();
}

/*
=================
CL_FlushEntityPacket
=================
*/
void CL_FlushEntityPacket( qboolean startreading, int localClient )
{
	client_state_t* client = &cl[localClient];
	int				num;
	entity_state_t	olde, newe;
	unsigned int	flags = 0, bboxflags = 0;

	memset(&olde, 0, sizeof(olde));

	client->validsequence = 0;		// can't render a frame
	client->frames[cls[localClient].netchan.incoming_sequence & cl_update_mask[localClient]].invalid = TRUE;

	if (startreading)
		MSG_StartBitReading();

	// read it all, but ignore it
	while (1)
	{
		if (MSG_PeekBits(32))
			num = CL_ParseDeltaFlags(&flags, &bboxflags);
		else
			num = MSG_ReadBits(32);

		if (msg_badread)
		{	// something didn't parse right...
			Host_EndGame("msg_badread in packetentities\n");
			break;
		}

		if (!num)
			break;	// done

		if (flags & U_REMOVE)
			continue;

		if (flags & U_CUSTOM)
		{
			CL_ParseCustomEntity(&olde, &newe, flags, bboxflags, num);
		}
		else
		{
			CL_ParseDelta(&olde, &newe, flags, bboxflags, num);
		}
	}

	if (startreading)
		MSG_EndBitReading();
}

/*
==================
CL_FreePacketEntities

==================
*/
void CL_FreePacketEntities( frame_entities_t* pack )
{
	if (pack->entities)
		free(pack->entities);

	pack->num_entities = 0;
	pack->entities = NULL;
}

/*
==================
CL_ParsePacketEntities

An svc_packetentities has just been parsed, deal with the
rest of the data stream.
==================
*/
void CL_ParsePacketEntities( int delta, int localClient )
{
	client_state_t* client = &cl[localClient];
	client_static_t* connection = &cls[localClient];
	int			oldpacket, newpacket;
	frame_entities_t* oldp, * newp, dummy;
	entity_state_t* oldents, * newents, * baseline;
	int			oldindex, newindex;
	int			num, newnum, oldnum;
	unsigned int flags = 0, bboxflags = 0;
	qboolean	full;
	byte		from;
	int			newp_number; // # of entities in new packet.

	if (connection->signon == 2)
	{
		// We are done with signon sequence.
		connection->signon = SIGNONS;

		// Clear loading plaque.
		CL_SignonReply(localClient);
	}

	if (!client->frames)
	{
		msg_badread = TRUE;
		return;
	}

	// Frame # of packet we are deltaing to
	newpacket = connection->netchan.incoming_sequence & cl_update_mask[localClient];

	// Packed entities for current frame
	newp = &client->frames[newpacket].packet_entities;
	client->frames[newpacket].invalid = FALSE;

	// Retrieve size of packet.
	newp_number = MSG_ReadShort();
	if (msg_badread || newp_number < 0 || newp_number > MAX_PACKET_ENTITIES)
	{
		msg_badread = TRUE;
		return;
	}
	if (!newp_number)
		newp_number = 1;

	CL_FreePacketEntities(newp);

	newents = (entity_state_t*)malloc(sizeof(entity_state_t) * newp_number);
	if (!newents)
	{
		Sys_Error("CL_ParsePacketEntities:  Failed to allocate space for %i entities.\n", newp_number);
		return;
	}

	memset(newents, 0, sizeof(entity_state_t) * newp_number);
	newp->entities = (struct entity_state_s*)newents;

	if (delta)
	{
		from = MSG_ReadByte();

		oldpacket = client->frames[newpacket].delta_sequence;

		if ((from & cl_update_mask[localClient]) != (oldpacket & cl_update_mask[localClient]))
			Con_DPrintf("WARNING: from mismatch\n");
	}
	else
	{
		oldpacket = -1;
	}

	full = FALSE;
	if (oldpacket != -1)
	{
		if (connection->netchan.outgoing_sequence - oldpacket >= cl_update_backup[localClient] - 1)
		{	// we can't use this, it is too old
			CL_FlushEntityPacket(TRUE, localClient);
			CL_FreePacketEntities(newp);
			return;
		}
		client->validsequence = connection->netchan.incoming_sequence;
		oldp = &client->frames[oldpacket & cl_update_mask[localClient]].packet_entities;
	}
	else
	{
		// Use a dummy packet entity as default. If the old packet is valid,
		// it will be overwritten
		oldp = &dummy;
		dummy.num_entities = 0;
		dummy.entities = NULL;
		client->validsequence = connection->netchan.incoming_sequence;
		full = TRUE;
	}
	oldents = (entity_state_t*)oldp->entities;

	oldindex = 0;
	newindex = 0;

	MSG_StartBitReading();

	while (1)
	{
		if (MSG_PeekBits(32))
			num = CL_ParseDeltaFlags(&flags, &bboxflags);
		else
			num = MSG_ReadBits(32);

		if (msg_badread)
		{	// something didn't parse right...
			Host_EndGame("msg_badread in packetentities\n");
			break;
		}

		if (!num)
		{
			while (oldindex < oldp->num_entities)
			{	// copy all the rest of the entities from the old packet
				if (newindex >= newp_number)
				{
					Host_EndGame("CL_ParsePacketEntities: newindex == MAX_PACKET_ENTITIES");
					msg_badread = TRUE;
					break;
				}
				newents[newindex] = oldents[oldindex];
				newindex++;
				oldindex++;
			}
			break;
		}
		newnum = num;
		oldnum = oldindex >= oldp->num_entities ? 9999 : oldents[oldindex].number;

		while (newnum > oldnum)
		{
			if (full)
			{
				Con_Printf("WARNING: oldcopy on full update");
				CL_FlushEntityPacket(FALSE, localClient);
				MSG_EndBitReading();
				CL_FreePacketEntities(newp);
				return;
			}

			// copy one of the old entities over to the new packet unchanged
			if (newindex >= newp_number)
				break;
			newents[newindex] = oldents[oldindex];
			newindex++;
			oldindex++;
			oldnum = oldindex >= oldp->num_entities ? 9999 : oldents[oldindex].number;
		}

		if ((flags & U_REMOVE) && newnum < oldnum)
		{
			if (full)
			{
				client->validsequence = 0;
				Con_Printf("WARNING: U_REMOVE on full update\n");
				CL_FlushEntityPacket(FALSE, localClient);
				MSG_EndBitReading();
				CL_FreePacketEntities(newp);
				return;
			}
			continue;
		}

		if ((flags & U_REMOVE) && newnum == oldnum)
		{
			oldindex++;
			R_KillDeadBeams(oldnum, localClient);
			continue;
		}

		if (newindex >= newp_number)
		{
			Host_EndGame("CL_ParsePacketEntities: newindex == MAX_PACKET_ENTITIES");
			msg_badread = TRUE;
			break;
		}

		if (newnum < oldnum)
		{	// new from baseline
			baseline = (entity_state_t*)CL_EntityNum(newnum, localClient)->baseline;

			if (flags & U_CUSTOM)
			{
				CL_ParseCustomEntity(baseline, &newents[newindex], flags, bboxflags, newnum);
			}
			else
			{
				CL_ParseDelta(baseline, &newents[newindex], flags, bboxflags, newnum);
			}
			newindex++;
			continue;
		}

		if (newnum == oldnum)
		{	// delta from previous
			if (full)
			{
				client->validsequence = 0;
				Con_Printf("WARNING: delta on full update");
			}
			if (flags & U_CUSTOM)
			{
				CL_ParseCustomEntity(&oldents[oldindex], &newents[newindex], flags, bboxflags, newnum);
			}
			else
			{
				CL_ParseDelta(&oldents[oldindex], &newents[newindex], flags, bboxflags, newnum);
			}
			newindex++;
			oldindex++;
		}
	}

	newp->num_entities = newindex;

	MSG_EndBitReading();
}

/*
===============
CL_PrintEntity

===============
*/
void CL_PrintEntity( const cl_entity_t* ent )
{
	Con_DPrintf("----------------------------\n");
	Con_DPrintf("T %.2f", cl[0].time);
	Con_DPrintf(":Gap %.2f\n", cl[0].time - ent->animtime);
	Con_DPrintf("#%i", ent->index);

	if (ent->model)
		Con_DPrintf(":%s\n", ent->model->name);
	else
		Con_DPrintf(":?\n");

	Con_DPrintf("AT %4.2f ST %4.2f S %i F %4.1f\n", ent->animtime, ent->sequencetime, ent->sequence, ent->frame);
	Con_DPrintf("PA %4.2f PS %i FR %.1f\n", ent->prevanimtime, ent->prevsequence, ent->framerate);
	Con_DPrintf("C0 %i:%i BL %i:%i\n", ent->controller[0], ent->prevcontroller[0], ent->blending[0], ent->prevblending[0]);
	Con_DPrintf("O : %.0f %.0f %.0f\n", ent->origin[0], ent->origin[1], ent->origin[2]);
	Con_DPrintf("PO: %.0f %.0f %.0f\n", ent->prevorigin[0], ent->prevorigin[1], ent->prevorigin[2]);
	Con_DPrintf("RM:  %i RA: %i RX: %i PF %4.2f\n", ent->rendermode, ent->renderamt, ent->renderfx, ent->prevframe);
	Con_DPrintf("MT: %i:", ent->movetype);

	if (ent->effects & EF_NOINTERP)
		Con_DPrintf("NoInterp ");
	if (ent->effects & EF_NODRAW)
		Con_DPrintf("NoDraw ");
	if (ent->effects & EF_LIGHT)
		Con_DPrintf("Light ");
	if (ent->effects & EF_MUZZLEFLASH)
		Con_DPrintf("MUZ ");
	if (ent->effects & EF_BRIGHTLIGHT)
		Con_DPrintf("BLT ");
	if (ent->effects & EF_DIMLIGHT)
		Con_DPrintf("Dim ");
	if (ent->effects & EF_INVLIGHT)
		Con_DPrintf("Inv ");

	if (ent->resetlatched)
		Con_DPrintf("F ");

	Con_DPrintf("\n");
}

/*
==================
CL_ProcessEntityUpdate

Update entity data after new frame
==================
*/
void CL_ProcessEntityUpdate( cl_entity_t* ent, const entity_state_t* state, qboolean sync )
{
	ent->index = state->number;

	ent->model = cl[0].model_precache[state->modelindex];
	if (ent->model && sync)
	{
		if (ent->model->synctype == ST_RAND)
			ent->syncbase = RandomFloat(0.0f, 1.0f);
		else
			ent->syncbase = 0.0f;
	}

	ent->colormap = state->colormap;
	ent->scoreboard = NULL;
	ent->effects = state->effects;
	ent->skin = state->skin;

	ent->frame = state->frame;
	ent->framerate = state->framerate;

	ent->rendermode = state->rendermode;
	ent->renderamt = state->renderamt;
	ent->rendercolor.r = state->rendercolor.r;
	ent->rendercolor.g = state->rendercolor.g;
	ent->rendercolor.b = state->rendercolor.b;
	ent->renderfx = state->renderfx;

	memcpy(ent->controller, state->controller, 4);
	memcpy(ent->blending, state->blending, 2);

	VectorCopy(state->origin, ent->origin);
	VectorCopy(state->angles, ent->angles);

	ent->scale = state->scale;
	ent->sequence = state->sequence;
	ent->animtime = state->animtime;
	ent->movetype = state->movetype;
	ent->body = state->body;
	ent->aiment = state->aiment;
}

/*
==================
CL_Particle
==================
*/
void CL_Particle( vec_t* origin, int color, float life, int zpos, int zvel )
{
	particle_t* p;

	if (!free_particles)
		return;

	p = free_particles;
	free_particles = p->next;
	p->next = active_particles;
	active_particles = p;

	p->die = cl[0].time + life;
	p->color = color;
	p->packedColor = 0;
	p->type = pt_static;

	VectorCopy(vec3_origin, p->vel);
	p->vel[2] += zvel;

	VectorCopy(origin, p->org);
	p->org[2] += zpos;
}

#define FLASHLIGHT_DISTANCE		2000

/*
===============
CL_PlayerFlashlight
===============
*/
void CL_PlayerFlashlight( int playernum, int localClient )
{
	client_state_t* client = &cl[localClient];
	cl_entity_t* entities = (cl_entity_t*)cl_entities[localClient];
	cl_entity_t* ent;
	player_state_t* state;
	dlight_t* dl;

	ent = &entities[playernum + 1];
	state = &client->frames[client->parsecount & cl_update_mask[localClient]].playerstate[playernum];

	if (ent->effects & (EF_BRIGHTLIGHT | EF_DIMLIGHT) && client->worldmodel)
	{
		if (client->pLight[playernum] && client->pLight[playernum]->key == playernum + 1)
			dl = client->pLight[playernum];
		else
			dl = CL_AllocDlight(playernum + 1);

		if (ent->effects & EF_BRIGHTLIGHT)
		{
			dl->color.r = dl->color.g = dl->color.b = 250;
			dl->radius = 400;
			VectorCopy(ent->origin, dl->origin);
			dl->origin[2] += 16;
		}
		else
		{
			pmtrace_t trace;
			vec3_t forward, end;
			float falloff;

			VectorCopy(ent->origin, dl->origin);
			dl->origin[2] += client->viewheight;
			AngleVectors(state->viewangles, forward, NULL, NULL);
			VectorMA(dl->origin, FLASHLIGHT_DISTANCE, forward, end);

			// Trace a line outward, use studio box to avoid expensive studio hull calcs
			pmove[localClient].usehull = 2;
			Pmove_Init();
			trace = PM_PlayerMove(dl->origin, end, PM_STUDIO_BOX, localClient);

			if (trace.ent > 0)
			{
				// If we hit a studio model, light it at it's origin so it lights properly (no falloff)
				if (pmove[localClient].physents[trace.ent].studiomodel)
				{
					VectorCopy(pmove[localClient].physents[trace.ent].origin, trace.endpos);
				}
			}

			VectorCopy(trace.endpos, dl->origin);
			falloff = trace.fraction * FLASHLIGHT_DISTANCE;

			if (falloff < 500)
				falloff = 1.0f;
			else
				falloff = 500.0f / (falloff);

			falloff *= falloff;
			dl->radius = 80;
			dl->color.r = dl->color.g = dl->color.b = 255 * falloff;
		}

		client->pLight[playernum] = dl;
		dl->die = client->time + 0.2f;
		CL_TouchLight(dl);
	}
	else
	{
		if (client->pLight[playernum] && client->pLight[playernum]->key == playernum + 1)
			client->pLight[playernum]->die = client->time;

		client->pLight[playernum] = NULL;
	}

	// Add a muzzle flash to the weapon model if the player is flashing
	if (entities[client->viewentity].effects & EF_MUZZLEFLASH)
	{
		client->viewent.effects |= EF_MUZZLEFLASH;
	}
}

/*
===============
CL_LinkPacketEntities

===============
*/
void CL_LinkPacketEntities( int localClient )
{
	client_state_t* client = &cl[localClient];
	cl_entity_t* entities = (cl_entity_t*)cl_entities[localClient];
	cl_entity_t* ent, * ent2, nullent;
	frame_entities_t* pack;
	entity_state_t* s1;
	model_t* model;
	vec3_t				old_origin;
	int					pnum;
	int					flags;
	dlight_t* dl;

	pack = &client->frames[cls[localClient].netchan.incoming_sequence & cl_update_mask[localClient]].packet_entities;

	for (pnum = 0; pnum < pack->num_entities; pnum++)
	{
		s1 = (entity_state_t*)pack->entities + pnum;

		// if set to invisible, skip
		if (!s1->modelindex)
			continue;

		// create a new entity
		if (cl_numvisedicts[localClient] >= MAX_VISEDICTS)
			break;		// object list is full

		if (s1->effects & EF_NODRAW)
			continue;

		ent = &cl_visedicts[localClient][cl_numvisedicts[localClient]];
		cl_numvisedicts[localClient]++;

		ent2 = &entities[s1->number];

		memcpy(ent, ent2, sizeof(cl_entity_t));
		memcpy(&nullent, ent2, sizeof(cl_entity_t));
		VectorCopy(nullent.origin, old_origin);

		flags = packet_flags[localClient][ent->index >> 3] & (1 << (ent->index & 7));

		CL_ProcessEntityUpdate(ent, s1, TRUE);

		model = ent->model;

		if (s1->entityType != ENTITY_NORMAL)
		{
			ent->movetype = s1->modelindex;
			if (model && model->type != mod_sprite)
				Sys_Error("Bad model on beam");

			ent->prevsequence = ent->sequence;

			VectorCopy(ent->origin, ent->prevorigin);
			VectorCopy(ent->angles, ent->prevangles);

			memcpy(&entities[ent->index], ent, sizeof(cl_entity_t));
			cl_numvisedicts[localClient]--;

			if (cl_numbeamentities[localClient] >= MAX_BEAMENTS)
			{
				Con_DPrintf("Overflow beam entity list!\n");
				continue;
			}

			cl_beamentities[localClient][cl_numbeamentities[localClient]] = &entities[ent->index];
			cl_numbeamentities[localClient]++;
			continue;
		}

		if (ent->animtime != nullent.animtime)
		{
			if (ent->sequence != nullent.sequence)
			{
				ent->sequencetime = ent->animtime;
				ent->prevsequence = nullent.sequence;
				memcpy(ent->prevseqblending, nullent.blending, 2);
			}

			ent->prevanimtime = nullent.animtime;
			memcpy(ent->prevcontroller, nullent.controller, 4);
			memcpy(ent->prevblending, nullent.blending, 2);
			VectorCopy(nullent.origin, ent->prevorigin);
			VectorCopy(nullent.angles, ent->prevangles);
		}
		else
		{
			if (!VectorCompare(ent->origin, nullent.origin))
			{
				ent->lastmove = client->time + 0.2f;
				VectorCopy(ent->origin, ent->prevorigin);
				VectorCopy(ent->angles, ent->prevangles);
			}
		}

		if ((s1->flags & U_MONSTERMOVE) && ent->lastmove < client->time)
		{
			ent->movetype = MOVETYPE_STEP;
		}
		else
		{
			ent->movetype = MOVETYPE_NONE;
		}

		if (ent->aiment)
			ent->movetype = MOVETYPE_FOLLOW;

		if (!flags || (ent->effects & EF_NOINTERP))
		{
			if (!flags)
				ent->resetlatched = TRUE;

			ent->prevsequence = ent->sequence;
			ent->animtime = client->time;
			ent->prevanimtime = client->time;
			VectorCopy(ent->origin, ent->prevorigin);
			VectorCopy(ent->angles, ent->prevangles);
		}

		if (ent->index != 1)
		{
			if (ent->effects & EF_BRIGHTLIGHT)
			{
				dl = CL_AllocDlight(ent->index);
				VectorCopy(ent->origin, dl->origin);
				dl->origin[2] += 16;
				dl->color.r = dl->color.g = dl->color.b = 250;
				dl->radius = RandomFloat(400, 431);
				dl->die = client->time + 0.001f;
			}

			if (ent->effects & EF_DIMLIGHT)
			{
				dl = CL_AllocDlight(ent->index);
				VectorCopy(ent->origin, dl->origin);
				dl->color.r = dl->color.g = dl->color.b = 100;
				dl->radius = RandomFloat(200, 231);
				dl->die = client->time + 0.001f;
			}
		}

		if (ent->effects & EF_LIGHT)
		{
			R_RocketFlare(ent->origin, localClient);

			if (host_numclients < 2)
			{
				dl = CL_AllocDlight(ent->index);
				VectorCopy(ent->origin, dl->origin);
				dl->color.r = dl->color.g = dl->color.b = 100;
				dl->radius = 200;
				dl->die = client->time + 0.001f;
			}
		}

		if (model)
		{
			if (model->flags & EF_GIB)
				R_RocketTrail(old_origin, ent->origin, 2, localClient);
			else if (model->flags & EF_ZOMGIB)
				R_RocketTrail(old_origin, ent->origin, 4, localClient);
			else if (model->flags & EF_TRACER)
				R_RocketTrail(old_origin, ent->origin, 3, localClient);
			else if (model->flags & EF_TRACER2)
				R_RocketTrail(old_origin, ent->origin, 5, localClient);
			else if (model->flags & EF_ROCKET)
			{
				R_RocketTrail(old_origin, ent->origin, 0, localClient);

				dl = CL_AllocDlight(ent->index);
				VectorCopy(ent->origin, dl->origin);
				dl->color.r = dl->color.g = dl->color.b = 200;
				dl->radius = 200;
				dl->die = client->time + 0.01f;
			}
			else if (model->flags & EF_GRENADE)
				R_RocketTrail(old_origin, ent->origin, 1, localClient);
			else if (model->flags & EF_TRACER3)
				R_RocketTrail(old_origin, ent->origin, 6, localClient);
		}

		ent->weaponmodel = s1->weaponmodel;

		memcpy(&entities[ent->index], ent, sizeof(cl_entity_t));
	}
}

//========================================

/*
===================
CL_DumpPlayerHistory
===================
*/
void CL_DumpPlayerHistory( player_state_t* state, int num, int localClient )
{
	client_state_t* client = &cl[localClient];
	player_state_t* old;
	int		i;

	for (i = 0; i < cl_update_backup[localClient] - 1; i++)
	{
		old = &client->frames[(client->parsecountmod - i) & cl_update_mask[localClient]].playerstate[num];

		if (old == state)
			Con_Printf("*");

		Con_Printf("%s", vstr(old->origin));
		Con_Printf(" pred %s\n", vstr(old->prevorigin));
	}
}

/*
===================
CL_ParsePlayerinfo
===================
*/
void CL_ParsePlayerinfo( int localClient )
{
	client_state_t* client = &cl[localClient];
	unsigned int	flags, physbits;
	player_info_t* info;
	player_state_t* state;
	int				num;
	int				i;
	cl_entity_t* ent;
	qboolean		spectator = FALSE;
	vec3_t			prevorigin, prevangles;

	flags = MSG_ReadByte();
	if (flags & PF_MOREBITS)
		flags |= (unsigned int)MSG_ReadByte() << 8;
	if (flags & PF_EVENMOREBITS)
		flags |= (unsigned int)MSG_ReadByte() << 16;
	if (flags & PF_YETMOREBITS)
		flags |= (unsigned int)MSG_ReadByte() << 24;

	MSG_StartBitReading();

	num = MSG_ReadBits(6);
	if (num & PN_SPECTATOR)
	{
		spectator = TRUE;
		num &= ~PN_SPECTATOR;
	}

	if (num > MAX_CLIENTS)
		Sys_Error("CL_ParsePlayerinfo: bad num");

	if (msg_badread || num >= MAX_CLIENTS || !client->frames || !cl_entities[localClient])
	{
		msg_badread = TRUE;
		return;
	}

	info = &client->players[num];
	info->spectator = spectator;

	state = &client->frames[client->parsecountmod].playerstate[num];

	state->received_time = realtime;
	state->number = num;
	state->flags = flags;
	state->messagenum = client->parsecount;

	physbits = MSG_ReadBits(5);
	state->physflags = FL_CLIENT;
	if (physbits & PFL_ONTRAIN)
		state->physflags |= FL_ONTRAIN;
	if (physbits & PFL_DUCKING)
		state->physflags |= FL_DUCKING;
	if (physbits & PFL_FROZEN)
		state->physflags |= FL_FROZEN;
	if (physbits & PFL_SPECTATOR)
		state->physflags |= FL_SPECTATOR;
	if (physbits & PFL_WATERJUMP)
		state->physflags |= FL_WATERJUMP;

	for (i = 0; i < 3; i++)
		state->origin[i] = MSG_ReadSignedBits(18) / 32.0f;

	VectorSubtract(state->origin, state->prevorigin, state->predorigin);

	state->frame = MSG_ReadBits(8);

	// Count player bits
	for (i = 0; i < 32; i++)
	{
		if (flags & (1U << i))
			playerbitcounts[i]++;
	}

	if (flags & PF_COMMAND)
	{
		usercmd_t nullcmd;

		memset(&nullcmd, 0, sizeof(nullcmd));
		MSG_ReadBitDeltaUsercmd(&state->command, &nullcmd);
		VectorCopy(state->command.angles, state->viewangles);
	}
	else
	{
		VectorCopy(vec3_origin, state->viewangles);
	}

	// the other player's last move was likely some time
	// before the packet was sent out, so accurately track
	// the exact time it was valid at
	if (flags & PF_MSEC)
		state->state_time = client->parsecounttime - MSG_ReadBits(8) * 0.001f;
	else
		state->state_time = client->parsecounttime;

	if (flags & PF_VELOCITYXY)
	{
		state->velocity[0] = MSG_ReadSignedBits(14) * 0.125f;
		state->velocity[1] = MSG_ReadSignedBits(14) * 0.125f;
	}
	else
	{
		state->velocity[0] = 0.0f;
		state->velocity[1] = 0.0f;
	}

	if (flags & PF_VELOCITYZ)
		state->velocity[2] = MSG_ReadSignedBits(14) * 0.125f;
	else
		state->velocity[2] = 0.0f;

	if (flags & PF_LONGMODEL)
		state->modelindex = MSG_ReadBits(10);
	else if (flags & PF_MODEL)
		state->modelindex = MSG_ReadBits(8);
	else
		state->modelindex = cl_playerindex;

	if (state->modelindex >= MAX_MODELS)
	{
		msg_badread = TRUE;
		return;
	}

	if (flags & PF_SKINNUM)
		state->skinnum = MSG_ReadBits(10);
	else
		state->skinnum = 0;

	if (flags & PF_EFFECTS)
		state->effects = MSG_ReadBits(10);
	else
		state->effects = 0;

	if (flags & PF_LONGWEAPON)
		state->weaponmodel = MSG_ReadBits(10);
	else if (flags & PF_WEAPONMODEL)
		state->weaponmodel = MSG_ReadBits(8);
	else
		state->weaponmodel = 0;

	if (flags & PF_MOVETYPE)
		state->movetype = MSG_ReadBits(4);
	else
		state->movetype = MOVETYPE_WALK;

	if (flags & PF_SEQUENCE)
	{
		state->sequence = MSG_ReadBits(8);
		state->animtime = CL_ParseAnimtime(client->time);
	}

	if (flags & PF_RENDER)
	{
		state->rendermode = MSG_ReadBits(8);
		state->renderamt = MSG_ReadBits(8);
		state->rendercolor.r = MSG_ReadBits(8);
		state->rendercolor.g = MSG_ReadBits(8);
		state->rendercolor.b = MSG_ReadBits(8);
		state->renderfx = MSG_ReadBits(8);
	}
	else
	{
		state->rendermode = 0;
		state->renderamt = 0;
		state->rendercolor.r = 0;
		state->rendercolor.g = 0;
		state->rendercolor.b = 0;
		state->renderfx = 0;
	}

	if (flags & PF_FRAMERATE)
		state->framerate = MSG_ReadBits(8) / 16.0f;
	else
		state->framerate = 1;

	if (flags & PF_BODY)
		state->body = MSG_ReadBits(8);
	else
		state->body = 0;

	for (i = 0; i < 4; i++)
	{
		if (flags & (PF_CONTROLLER1 << i))
			state->controller[i] = MSG_ReadBits(8);
		else
			state->controller[i] = 0;
	}

	for (i = 0; i < 2; i++)
	{
		if (flags & (PF_BLENDING1 << i))
			state->blending[i] = MSG_ReadBits(8);
		else
			state->blending[i] = 0;
	}

	if (flags & PF_BASEVELOCITY)
	{
		state->basevelocity[0] = MSG_ReadSignedBits(16) * 0.125f;
		state->basevelocity[1] = MSG_ReadSignedBits(16) * 0.125f;
		state->basevelocity[2] = MSG_ReadSignedBits(16) * 0.125f;
	}
	else
	{
		VectorCopy(vec3_origin, state->basevelocity);
	}

	if (flags & PF_FRICTION)
	{
		state->friction = MSG_ReadSignedBits(16) * 0.125f;
	}
	else
	{
		state->friction = 1.0f;
	}

	if (flags & PF_PING)
	{
		info->ping = MSG_ReadBits(12);
		info->packet_loss = MSG_ReadBits(6);
		if (info->packet_loss > 100)
			info->packet_loss = 100;
	}

	if (flags & PF_GAITSEQUENCE)
		state->gaitsequence = MSG_ReadBits(8);
	else
		state->gaitsequence = 0;

	MSG_EndBitReading();

	ent = (cl_entity_t*)cl_entities[localClient] + num + 1;

	VectorCopy(ent->origin, prevorigin);
	VectorCopy(ent->angles, prevangles);

	VectorCopy(state->origin, ent->origin);
	VectorCopy(state->viewangles, ent->angles);
	// Player pitch is inverted
	if (host_numclients == 1)
		ent->angles[PITCH] /= -3.0f;
	else
		ent->angles[PITCH] /= -6.0f;

	ent->frame = state->frame;
	ent->movetype = state->movetype;
	ent->effects = state->effects;
	ent->model = client->model_precache[state->modelindex];
	ent->skin = state->skinnum;
	ent->body = state->body;

	if (ent->animtime != state->animtime)
	{
		if (ent->sequence != state->sequence)
		{
			ent->sequencetime = state->animtime;
			ent->prevsequence = ent->sequence;
			memcpy(ent->prevseqblending, ent->blending, 2);
			ent->sequence = state->sequence;
		}

		ent->prevanimtime = ent->animtime;
		memcpy(ent->prevcontroller, ent->controller, 4);
		memcpy(ent->prevblending, ent->blending, 2);
		VectorCopy(prevorigin, ent->prevorigin);
		VectorCopy(prevangles, ent->prevangles);

		ent->animtime = state->animtime;
	}

	ent->rendermode = state->rendermode;
	ent->renderamt = state->renderamt;
	ent->rendercolor.r = state->rendercolor.r;
	ent->rendercolor.g = state->rendercolor.g;
	ent->rendercolor.b = state->rendercolor.b;
	ent->renderfx = state->renderfx;

	ent->framerate = state->framerate;

	memcpy(ent->controller, state->controller, 4);
	memcpy(ent->blending, state->blending, 2);
}

/*
=============
CL_LinkPlayers

Create visible entities in the correct position
for all current players
=============
*/
void CL_LinkPlayers( int localClient )
{
	client_state_t* client = &cl[localClient];
	cl_entity_t* entities = (cl_entity_t*)cl_entities[localClient];
	int				i, j;
	player_state_t* state;
	cl_entity_t* ent;
	frame_t* frame;
	int				flags;
	float			frac;

	frac = client->frame_lerp;

//
// interpolate player info
//
	for (i = 0; i < 3; i++)
		client->velocity[i] = client->mvelocity[1][i] +
		frac * (client->mvelocity[0][i] - client->mvelocity[1][i]);

	frame = &client->frames[client->parsecount & cl_update_mask[localClient]];

	for (j = 0, state = frame->playerstate; j < MAX_CLIENTS; j++, state++)
	{
		if (state->messagenum != client->parsecount)
			continue;	// not present this frame

		// grab an entity to fill in
		if (cl_numvisedicts[localClient] >= MAX_VISEDICTS)
			break;		// object list is full
		ent = &cl_visedicts[localClient][cl_numvisedicts[localClient]];

		memcpy(ent, &entities[j + 1], sizeof(cl_entity_t));
		ent->index = j + 1;

		if (ent->effects & (EF_BRIGHTLIGHT | EF_DIMLIGHT))
			CL_PlayerFlashlight(j, localClient);

		// the player object never gets added
		if (!cam_thirdperson && client->viewentity == j + 1 && !chase_active.value)
			continue;

		if (!state->modelindex)
			continue;

		if (state->effects & EF_NODRAW)
			continue;

		if (client->spectator && autocam[localClient] == CAM_FIRSTPERSON && spec_track[localClient] == j)
			continue;

		cl_numvisedicts[localClient]++;

		flags = packet_flags[localClient][ent->index >> 3] & (1 << (ent->index & 7));

		if (cl_pred_fraction.value < 0.0f)
			Cvar_Set("cl_pred_fraction", "0.0");
		else if (cl_pred_fraction.value > 10.0f)
			Cvar_Set("cl_pred_fraction", "10.0");

		VectorCopy(state->origin, ent->origin);
		VectorCopy(ent->origin, ent->prevorigin);

		if (!flags || (ent->effects & EF_NOINTERP))
		{
			ent->prevsequence = ent->sequence;
			ent->animtime = client->time;
			ent->prevanimtime = client->time;
			VectorCopy(ent->origin, ent->prevorigin);
			VectorCopy(ent->angles, ent->prevangles);
		}
	}
}

//======================================================================

/*
===============
CL_SetSolid

Builds all the pmove physents for the current frame
===============
*/
void CL_SetSolidEntities( int localClient )
{
	client_state_t* client = &cl[localClient];
	playermove_t* pm = &pmove[localClient];
	int				i;
	frame_entities_t* pak;
	entity_state_t* state;
	physent_t* pe;
	model_t* model;

	pm->physents[0].model = client->worldmodel;
	VectorCopy(vec3_origin, pm->physents[0].origin);
	pm->physents[0].info = 0;
	pm->numphysent = 1;
	pm->nummoveent = 0;

	if (!client->frames)
		return;

	pak = &client->frames[client->parsecountmod].packet_entities;

	for (i = 0; i < pak->num_entities; i++)
	{
		state = (entity_state_t*)pak->entities + i;

		if (!state->modelindex)
			continue;

		model = client->model_precache[state->modelindex];
		if (!model)
			continue;

		if (state->solid == SOLID_TRIGGER)
			continue;
		if (state->solid == SOLID_NOT && state->skin >= CONTENTS_EMPTY)
			continue;

		if (model->hulls[1].firstclipnode || model->type == mod_studio)
		{
			if (state->skin == CONTENTS_LADDER)
			{
				if (pm->nummoveent >= MAX_MOVEENTS)
					continue;
				pe = &pm->moveents[pm->nummoveent];
				pm->nummoveent++;
			}
			else
			{
				if (pm->numphysent >= MAX_PHYSENTS)
					continue;
				pe = &pm->physents[pm->numphysent];
				pm->numphysent++;
			}

			if (model->type == mod_studio)
			{
				pe->model = NULL;
				pe->studiomodel = model;
			}
			else
			{
				pe->studiomodel = NULL;
				pe->model = model;
			}

			pe->info = state->number;

			VectorCopy(state->origin, pe->origin);
			VectorCopy(state->angles, pe->angles);

			VectorCopy(state->mins, pe->mins);
			VectorCopy(state->maxs, pe->maxs);

			pe->solid = state->solid;
			pe->skin = state->skin;
			pe->rendermode = state->rendermode;

			pe->frame = state->frame;
			pe->sequence = state->sequence;
			memcpy(pe->controller, state->controller, 4);
			memcpy(pe->blending, state->blending, 2);
		}
	}
}

/*
===============
CL_MoveAiments
===============
*/
void CL_MoveAiments( int localClient )
{
	cl_entity_t* entities = (cl_entity_t*)cl_entities[localClient];
	cl_entity_t* ent;
	int			i;

	for (i = 0, ent = cl_visedicts[localClient]; i < cl_numvisedicts[localClient]; i++, ent++)
	{
		if (ent->aiment && ent->movetype == MOVETYPE_FOLLOW)
		{
			VectorCopy(entities[ent->aiment].origin, ent->origin);
		}
	}
}

/*
===============
CL_EmitEntities

Builds the visedicts array for cl.time

Made up of: clients, packet_entities, nails, and tents
===============
*/
void CL_EmitEntities( int localClient )
{
	client_state_t* client = &cl[localClient];
	cl_entity_t* entities = (cl_entity_t*)cl_entities[localClient];
	int				i, j;
	int				sequence;
	cl_entity_t* ent, * slot;
	vec3_t			pos;

	if (cls[localClient].state != ca_active)
	{
		cl_oldnumvisedicts[localClient] = 0;
		cl_numvisedicts[localClient] = 0;
		cl_numbeamentities[localClient] = 0;
		memset(packet_flags, 0, sizeof(packet_flags));
		return;
	}

	if (!client->validsequence)
		return;

	sequence = cls[localClient].netchan.incoming_sequence;

	cl_oldnumvisedicts[localClient] = cl_numvisedicts[localClient];
	slot = (cl_entity_t*)cl_entity_buffers[localClient][(sequence - 1) & 1];
	cl_oldvisedicts[localClient] = slot;

	memset(packet_flags[localClient], 0, sizeof(packet_flags[localClient]));

	for (i = 0; i < cl_oldnumvisedicts[localClient]; i++, slot++)
	{
		if (slot->index <= 0)
			continue;

		ent = &entities[slot->index];

		packet_flags[localClient][slot->index >> 3] |= 1 << (slot->index & 7);

		ent->prevframe = slot->prevframe;

		if (slot->index > client->maxclients)
			ent->frame = slot->frame;

		for (j = 0; j < 4; j++)
		{
			VectorCopy(slot->origin, ent->attachment[j]);
		}
	}

	cl_numvisedicts[localClient] = 0;
	cl_numbeamentities[localClient] = 0;
	cl_visedicts[localClient] = (cl_entity_t*)cl_entity_buffers[localClient][sequence & 1];

	// Compute last interpolation amount
	client->frame_lerp = CL_LerpPoint(localClient);

	CL_LinkPlayers(localClient);
	CL_LinkPacketEntities(localClient);
	CL_MoveAiments(localClient);

	CL_TempEntUpdate(localClient);

	if (client->spectator)
	{
		if (autocam[localClient] == CAM_FIRSTPERSON)
		{
			Cam_GetPredictedFirstPersonOrigin(pos, localClient);
			VectorCopy(pos, client->viewangles);
			VectorCopy(pos, client->simangles);
		}

		if (autocam[localClient] == CAM_TOPDOWN)
		{
			Cam_GetPredictedTopDownOrigin(pos, localClient);
			VectorCopy(pos, client->viewangles);
			VectorCopy(pos, client->simangles);
		}
	}
}
