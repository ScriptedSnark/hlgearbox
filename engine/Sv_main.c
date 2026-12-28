// sv_main.c -- server main program

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "eiface.h"
#include "client.h"
#include "cmd.h"
#include "cmodel.h"
#include "console.h"
#include "crc.h"
#include "customentity.h"
#include "cvar.h"
#include "decal.h"
#include "host.h"
#include "host_cmd.h"
#include "info.h"
#include "mathlib.h"
#include "pmove.h"
#include "pr_edict.h"
#include "render.h"
#include "server.h"
#include "sound.h"
#include "sv_log.h"
#include "sv_phys.h"
#include "sys.h"
#include "world.h"
#include "zone.h"
#include "../Gbx/ExtraPrecache.h"
#include "../Gbx/Jade/Memory.h"

typedef struct
{
	int num_entities;
	entity_state_t* entities;
} packet_entities_t;

typedef struct
{
	int num_entities;
	entity_state_t entities[MAX_PACKET_ENTITIES];
} full_packet_entities_t;

// This many players on a Lan with same key, is ok.
#define MAX_IDENTICAL_CDKEYS	5

#define S2A_INFO			'C'	// + Address, hostname, map, gamedir, gamedescription, active players, maxplayers, protocol
#define S2A_INFO_DETAILED	'm'	// New Query protocol, returns dedicated or not, + other performance info.
#define S2A_PLAYER			'D'	// + Playernum, name, frags, /*deaths*/, time on server
#define S2A_RULES			'E'	// + number of rules + string key and string value pairs
#define M2A_CHALLENGE		's'	// + challenge value

#define MAX_ROUTEABLE_PACKET	1400

#define MAX_USERMSGS		256
#define MAX_USER_MSG_DATA	192

#define GAME_COOP			0
#define GAME_DEATHMATCH		1

#define ENTITY_NORMAL		0
#define ENTITY_BEAM			1

// extra playernum flag to determine if we joined as spectator
#define SI_SPECTATOR		0x80

//==============================================

#define U_MOREBITS			(1<<0)
#define U_ORIGIN1			(1<<1)
#define U_ORIGIN2			(1<<2)
#define U_ORIGIN3			(1<<3)
#define U_ANGLE2			(1<<5)
#define U_MOVETYPE			(1<<6)
#define U_FRAME				(1<<7)
#define U_EVENMOREBITS		(1<<8)
#define U_ANGLE1			(1<<9)
#define U_ANGLE3			(1<<10)
#define U_MODELINDEX		(1<<11)
#define U_SEQUENCE			(1<<12)
#define U_CUSTOM			(1<<13)
#define U_EFFECTS			(1<<14)
#define U_LONGENTITY		(1<<15)
#define U_FRAMERATE			(1<<16)
#define U_COLORMAP			(1<<18)
#define U_CONTENTS			(1<<19)
#define U_RENDER			(1<<20)
#define U_MONSTERMOVE		(1<<21)
#define U_BODY				(1<<22)
#define U_YETMOREBITS		(1<<23)
#define U_CONTROLLER1		(1<<24)
#define U_CONTROLLER2		(1<<25)
#define U_CONTROLLER3		(1<<26)
#define U_CONTROLLER4		(1<<27)
#define U_BLENDING1			(1<<28)
#define U_BLENDING2			(1<<29)
#define U_SCALE				(1<<30)
#define U_BBOXBITS			(1U<<31)

#define U_BBOXMINS1			(1<<0)
#define U_BBOXMINS2			(1<<1)
#define U_BBOXMINS3			(1<<2)
#define U_BBOXMAXS1			(1<<3)
#define U_BBOXMAXS2			(1<<4)
#define U_BBOXMAXS3			(1<<5)
#define U_AIMENT			(1<<6)
#define U_WEAPONMODEL		(1<<8)

//==============================================

#define PN_SPECTATOR		(1<<6)

extern	int		gHostSpawnCount;
extern	int		allow_cheats;

extern	cvar_t	developer;
extern	cvar_t	coop;
extern	cvar_t	deathmatch;
extern	cvar_t	host_name;
extern	cvar_t	skill;
extern	cvar_t	sv_crouch_toggle[MAX_LOCAL_CLIENTS];
extern	float	scr_centertime_off[MAX_LOCAL_CLIENTS];

char* CopyString( const char* in );
int build_number( void );
int RandomLong( long lLow, long lHigh );

server_t		sv;
server_static_t	svs;

client_t* host_client;			// current client

unsigned int g_userid = 1;

char	gNullString[1];
globalvars_t gGlobalVariables;
DLL_FUNCTIONS gEntityInterface;

int		current_skill;

modinfo_t	gmodinfo;

char	localinfo[MAX_LOCALINFO_STRING];
char	localmodels[MAX_MODELS][5];			// inline model names for precache

// User messages
UserMsg* sv_gpNewUserMsgs = NULL;
UserMsg* sv_gpUserMsgs = NULL;
int sv_nextusermsg = 64;

cvar_t	sv_minrate = { "sv_minrate", "0", FCVAR_SERVER };
cvar_t	sv_maxrate = { "sv_maxrate", "0", FCVAR_SERVER };

cvar_t	sv_logrelay = { "sv_logrelay", "0" };

cvar_t	sv_language = { "sv_language", "0" };
cvar_t	violence_hblood = { "violence_hblood", "1" };
cvar_t	violence_ablood = { "violence_ablood", "1" };
cvar_t	violence_hgibs = { "violence_hgibs", "1" };
cvar_t	violence_agibs = { "violence_agibs", "1" };

cvar_t	sv_newunit = { "sv_newunit", "0" };

cvar_t	sv_aim = { "sv_aim", "1", FCVAR_SERVER | FCVAR_CONFIG };

cvar_t	showtriggers = { "showtriggers", "0" };
cvar_t	laddermode = { "laddermode", "0" };
cvar_t	sv_clienttrace = { "sv_clienttrace", "1", FCVAR_SERVER };

cvar_t	sv_timeout = { "sv_timeout", "65", FCVAR_SERVER };
cvar_t	sv_challengetime = { "sv_challengetime", "15.0" };

cvar_t	sv_cheats = { "sv_cheats", "1.0", FCVAR_SERVER };

cvar_t	sv_spectator_password = { "sv_spectator_password", "" };	// password for entering as a sepctator
cvar_t	sv_maxspectators = { "sv_maxspectators", "8", FCVAR_SERVER };
cvar_t	sv_spectalk = { "sv_spectalk", "1", FCVAR_SERVER };
cvar_t	sv_password = { "sv_password", "", FCVAR_SERVER | FCVAR_PROTECTED };	// password for entering the game

cvar_t	cheat_slowmo = { "cheat_slowmo", "0", FCVAR_SERVER };
cvar_t	cheat_infammo = { "cheat_infammo", "0", FCVAR_SERVER };
cvar_t	cheat_notarget = { "cheat_notarget", "0", FCVAR_SERVER };
cvar_t	cheat_godmode = { "cheat_godmode", "0", FCVAR_SERVER };
cvar_t	cheat_gravity = { "cheat_gravity", "-1", FCVAR_SERVER };
cvar_t	cheat_slavemode = { "cheat_slavemode", "0", FCVAR_SERVER };

cvar_t	intf_playerdead = { "intf_playerdead", "0", FCVAR_SERVER };

cvar_t	sv_netsize = { "sv_netsize", "0" };

cvar_t	sv_allowdownload = { "sv_allowdownload", "1", FCVAR_SERVER };
cvar_t	sv_allowupload = { "sv_allowupload", "1", FCVAR_SERVER };
cvar_t	sv_upload_maxsize = { "sv_upload_maxsize", "0", FCVAR_SERVER };

cvar_t	sv_showcmd = { "sv_showcmd", "0" };
cvar_t	sv_smartdelta = { "sv_smartdelta", "1" };

cvar_t	expose_problem_entities = { "expose_problem_entities", "0", FCVAR_SERVER };

cvar_t	sv_friction = { "sv_friction", "4", FCVAR_SERVER };
cvar_t	sv_stopspeed = { "sv_stopspeed", "100", FCVAR_SERVER };
cvar_t	sv_gravity = { "sv_gravity", "800", FCVAR_SERVER };
cvar_t	sv_maxvelocity = { "sv_maxvelocity", "2000" };
cvar_t	sv_stepsize = { "sv_stepsize", "18", FCVAR_SERVER };
cvar_t	sv_clipmode = { "sv_clipmode", "0", FCVAR_SERVER };
cvar_t	sv_airmove = { "sv_airmove", "1", FCVAR_SERVER };

cvar_t	sv_cjump_style_1 = { "sv_cjump_style_1", "1", FCVAR_SYSTEM };
cvar_t	sv_cjump_style_2 = { "sv_cjump_style_2", "1", FCVAR_SYSTEM };

cvar_t	sv_spectatormaxspeed = { "sv_spectatormaxspeed", "500", FCVAR_SERVER };
cvar_t	sv_airaccelerate = { "sv_airaccelerate", "10", FCVAR_SERVER };
cvar_t	sv_wateraccelerate = { "sv_wateraccelerate", "10", FCVAR_SERVER };
cvar_t	sv_waterfriction = { "sv_waterfriction", "1", FCVAR_SERVER };
cvar_t	sv_zmax = { "sv_zmax", "4096" };
cvar_t	sv_wateramp = { "sv_wateramp", "0" };
cvar_t	sv_skyname = { "sv_skyname", "desert" };

int sv_playermodel;

//=============================================================================

/*
================
SV_DeallocateDynamicData
================
*/
void SV_DeallocateDynamicData( void )
{
	if (g_moved_edict)
		free(g_moved_edict);
	g_moved_edict = NULL;

	if (g_moved_from)
		free(g_moved_from);
	g_moved_from = NULL;

	if (g_playertouch)
		free(g_playertouch);
	g_playertouch = NULL;
	sv_playertouchbytes = 0;
}

/*
================
SV_ReallocateDynamicData
================
*/
void SV_ReallocateDynamicData( void )
{
	if (!sv.max_edicts)
	{
		Con_DPrintf("SV_ReallocateDynamicData with sv.max_edicts == 0");
		return;
	}

	if (g_moved_edict)
		Con_Printf("Reallocate on moved_edict\n");
	g_moved_edict = (edict_t**)malloc(sizeof(edict_t*) * sv.max_edicts);

	if (g_moved_from)
		Con_Printf("Reallocate on moved_from\n");
	g_moved_from = (vec3_t*)malloc(sizeof(vec3_t) * sv.max_edicts);

	if (g_playertouch)
		Con_Printf("Reallocate on playertouch\n");
	sv_playertouchbytes = (sv.max_edicts + 7) / 8;
	g_playertouch = (byte*)malloc(sv_playertouchbytes);

#if HLGBX_FIXES
	if (!g_moved_edict || !g_moved_from || !g_playertouch)
	{
		Sys_Error("SV_ReallocateDynamicData: out of memory");
		return;
	}
#endif

	memset(g_moved_edict, 0, sizeof(edict_t*) * sv.max_edicts);
	memset(g_moved_from, 0, sizeof(vec3_t) * sv.max_edicts);
	memset(g_playertouch, 0, sv_playertouchbytes);
}

/*
====================
SV_Serverinfo_f

Displays current server info settings, updates server info settings if
provided with a key-value pair, and broadcasts the updated
server info to all clients
====================
*/
void SV_Serverinfo_f( void )
{
	cvar_t* var;

	if (Cmd_Argc() == 1)
	{
		Con_Printf("Server info settings:\n");
		Info_Print(Info_Serverinfo());
		return;
	}

	if (Cmd_Argc() != 3)
	{
		Con_Printf("usage: serverinfo [ <key> <value> ]\n");
		return;
	}

	if (Cmd_Argv(1)[0] == '*')
	{
		Con_Printf("Star variables cannot be changed.\n");
		return;
	}

	Info_SetValueForKey(Info_Serverinfo(), Cmd_Argv(1), Cmd_Argv(2), MAX_SERVERINFO_STRING);

	// find the variable associated with the specified key
	var = Cvar_FindVar(Cmd_Argv(1));
	if (var)
	{
		Z_Free(var->string);
		var->string = CopyString(Cmd_Argv(2));
		var->value = Q_atof(var->string);
	}

	SV_BroadcastCommand("fullserverinfo \"%s\"\n", Info_Serverinfo());
}

/*
====================
SV_Localinfo_f

Displays or modifies local info settings with key-value pairs
====================
*/
void SV_Localinfo_f( void )
{
	if (Cmd_Argc() == 1)
	{
		Con_Printf("Local info settings:\n");
		Info_Print(localinfo);
		return;
	}

	if (Cmd_Argc() != 3)
	{
		Con_Printf("usage: localinfo [ <key> <value> ]\n");
		return;
	}

	if (Cmd_Argv(1)[0] == '*')
	{
		Con_Printf("Star variables cannot be changed.\n");
		return;
	}

	Info_SetValueForKey(localinfo, Cmd_Argv(1), Cmd_Argv(2), MAX_LOCALINFO_STRING);
}

/*
====================
SV_User_f

user <name or userid>

Dump userdata / masterdata for a user
====================
*/
void SV_User_f( void )
{
	int		uid;
	int		i;
	client_t* cl;

	if (!sv.active)
	{
		Con_Printf("Can't 'user', not running a server\n");
		return;
	}

	if (Cmd_Argc() != 2)
	{
		Con_Printf("Usage: user <username / userid>\n");
		return;
	}

	uid = Q_atoi(Cmd_Argv(1));

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if (!cl->active && !cl->spawned && !cl->connected)
			continue;

		if (cl->fakeclient)
			continue;

		if (!cl->name[0])
			continue;

		if ((cl->userid == uid) ||
			!Q_strcmp(cl->name, Cmd_Argv(1)))
		{
			Info_Print(cl->userinfo);
			return;
		}
	}

	Con_Printf("User not in server.\n");
}

/*
====================
SV_Users_f

Dump userids for all current players
====================
*/
void SV_Users_f( void )
{
	int		i;
	int		c;
	client_t* cl;

	if (!sv.active)
	{
		Con_Printf("Can't 'users', not running a server\n");
		return;
	}

	c = 0;
	Con_Printf("userid : uniqueid : name\n");
	Con_Printf("------ : ---------: ----\n");
	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if (!cl->active && !cl->spawned && !cl->connected)
			continue;

		if (cl->fakeclient)
			continue;

		if (cl->name[0])
		{
			Con_Printf("%6i : %u : %s\n", cl->userid, (unsigned int)cl->wonid, cl->name);
			c++;
		}
	}

	Con_Printf("%i users\n", c);
}

/*
====================
SV_LeafDataTrace_f

====================
*/
void SV_LeafDataTrace_f( void )
{
}

/*
==================
void SV_CountPlayers

Counts number of connections.  Clients includes regular connections
==================
*/
void SV_CountPlayers( int* clients, int* spectators )
{
	int			i;
	client_t* cl;

	*clients = 0;

	if (spectators)
		*spectators = 0;

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if (cl->active || cl->spawned || cl->connected)
		{
			(*clients)++;

			if (cl->spectator)
			{
				if (spectators)
					(*spectators)++;
			}
		}
	}
}

/*
===================
SV_FindModelNumbers
===================
*/
void SV_FindModelNumbers( void )
{
	int		i;

	sv_playermodel = -1;

	for (i = 0; i < MAX_MODELS; i++)
	{
		if (!sv.model_precache[i])
			break;
		if (!Q_strcasecmp(sv.model_precache[i], "models/player.dol"))
			sv_playermodel = i;
	}
}

/*
=============================================================================

EVENT MESSAGES

=============================================================================
*/

/*
==================
SV_StartParticle

Make sure the event gets sent to all clients
==================
*/
void SV_StartParticle( const float* org, const float* dir, int color, int count )
{
	int		i, v;

	if (sv.datagram.cursize > MAX_SERVER_DATAGRAM - 16)
		return;
	MSG_WriteByte(&sv.datagram, svc_particle);
	MSG_WriteCoord(&sv.datagram, org[0]);
	MSG_WriteCoord(&sv.datagram, org[1]);
	MSG_WriteCoord(&sv.datagram, org[2]);
	for (i = 0; i < 3; i++)
	{
		v = dir[i] * 16;
		if (v > 127)
			v = 127;
		else if (v < -128)
			v = -128;
		MSG_WriteChar(&sv.datagram, v);
	}
	MSG_WriteByte(&sv.datagram, count);
	MSG_WriteByte(&sv.datagram, color);
}

/*
==================
SV_StartSound

Each entity can have eight independant sound sources, like voice,
weapon, feet, etc.

Channel 0 is an auto-allocate channel, the others override anything
allready running on that entity/channel pair.

An attenuation of 0 will play full volume everywhere in the level.
Larger attenuations will drop off.  (max 4 attenuation)

Pitch should be PITCH_NORM (100) for no pitch shift. Values over 100 (up to 255)
shift pitch higher, values lower than 100 lower the pitch.
==================
*/
void SV_StartSound( edict_t* entity, int channel, const char* sample, int volume, float attenuation, int fFlags, int pitch )
{
	int			i;
	vec3_t		origin;

	for (i = 0; i < 3; i++)
		origin[i] = entity->v.origin[i] + (entity->v.mins[i] + entity->v.maxs[i]) * 0.5f;

	if (!SV_BuildSoundMsg(entity, channel, sample, volume, attenuation, fFlags, pitch, origin, &sv.multicast))
		return;

	if (channel == CHAN_STATIC || (fFlags & SND_STOP))
		SV_Multicast(origin, MSG_FL_NONE, !IsSinglePlayerGame());
	else
		SV_Multicast(origin, MSG_FL_PAS, FALSE);
}

/*
==================
SV_BuildSoundMsg
==================
*/
int SV_BuildSoundMsg( edict_t* entity, int channel, const char* sample, int volume, float attenuation,
	int fFlags, int pitch, const float* origin, sizebuf_t* buffer )
{
	int         sound_num;
	int			field_mask;
	int			i;
	int			ent;

	if (volume < 0 || volume > 255)
		Sys_Error("SV_StartSound: volume = %i", volume);

	if (attenuation < 0 || attenuation > 4)
		Sys_Error("SV_StartSound: attenuation = %f", attenuation);

	if (channel < CHAN_AUTO || channel > 7)
		Sys_Error("SV_StartSound: channel = %i", channel);

	if (pitch < 0 || pitch > 255)
		Sys_Error("SV_StartSound: pitch = %i", pitch);

	// if this is a sentence, get sentence number
	if (sample && sample[0] == CHAR_SENTENCE)
	{
		fFlags |= SND_SENTENCE;
		sound_num = Q_atoi(sample + 1);
		if (sound_num >= CVOXFILESENTENCEMAX)
		{
			Con_Printf("invalid sentence number: %s", sample + 1);
			return FALSE;
		}
	}
	else
	{
// find precache number for sound
		sound_num = SV_LookupSoundIndex(sample);
		if (!sound_num || !sv.sound_precache[sound_num])
		{
			Con_Printf("SV_StartSound: %s not precached (%d)\n", sample, sound_num);
			return FALSE;
		}
	}

	ent = NUM_FOR_EDICT(entity);

	field_mask = fFlags;

	if (volume != DEFAULT_SOUND_PACKET_VOLUME)
		field_mask |= SND_VOLUME;
	if (attenuation != DEFAULT_SOUND_PACKET_ATTENUATION)
		field_mask |= SND_ATTENUATION;
	if (pitch != DEFAULT_SOUND_PACKET_PITCH)
		field_mask |= SND_PITCH;
	if (sound_num > 255)
		field_mask |= SND_LARGE_INDEX;

// directed messages go only to the entity the are targeted on
	MSG_WriteByte(buffer, svc_sound);

	MSG_StartBitWriting(buffer);

	MSG_WriteBits(field_mask, 9);
	if (field_mask & SND_VOLUME)
		MSG_WriteBits(volume, 8);
	if (field_mask & SND_ATTENUATION)
		MSG_WriteBits((int)(attenuation * 64) & 255, 8);
	MSG_WriteBits(channel, 3);
	MSG_WriteBits(ent, 10);
	if (sound_num > 255)
		MSG_WriteBits(sound_num, 16);
	else
		MSG_WriteBits(sound_num, 8);
	for (i = 0; i < 3; i++)
		MSG_WriteSignedBits((int)(origin[i] * 8), 16);
	if (field_mask & SND_PITCH)
		MSG_WriteBits(pitch, 8);

	MSG_EndBitWriting(buffer);

	return TRUE;
}

/*
==================
SV_HashString

Generate a hash value for a given string
==================
*/
int SV_HashString( const char* string, int iBounds )
{
	unsigned int hash = 0;
	const char* cc;

	for (cc = string; *cc; cc++)
	{
		hash = tolower(*cc) + hash * 2;
	}
	return hash % iBounds;
}

/*
==================
SV_LookupSoundIndex

Builds the hashed sound lut, looks up the index
of a sound sample in the precache table
==================
*/
int SV_LookupSoundIndex( const char* sample )
{
	int index;
	int starting_index;

	if (!sv.sound_precache_hashed)
	{
		if (sv.state == ss_loading)
		{
			for (index = 1; index < MAX_SERVER_SOUNDS; index++)
			{
				if (!sv.sound_precache[index])
					break;

				if (!Q_strcasecmp(sample, sv.sound_precache[index]))
					return index;
			}

			return 0;
		}

		// Build the lookup table
		SV_BuildHashedSoundLookupTable();
	}

	// Hash the sound string
	starting_index = SV_HashString(sample, ARRAYSIZE(sv.sound_hash));
	index = starting_index;

	// Search through the hashed lookup table for the sample index
	while (sv.sound_hash[index])
	{
		if (!Q_strcasecmp(sample, sv.sound_precache[sv.sound_hash[index]]))
			return sv.sound_hash[index];

		index++;

		if (index >= ARRAYSIZE(sv.sound_hash))
			index = 0;

		if (index == starting_index)
			return 0;
	}

	return 0;
}

/*
==================
SV_BuildHashedSoundLookupTable

==================
*/
void SV_BuildHashedSoundLookupTable( void )
{
	int sound_num;

	Q_memset(sv.sound_hash, 0, sizeof(sv.sound_hash));

	for (sound_num = 0; sound_num < MAX_SERVER_SOUNDS; sound_num++)
	{
		if (!sv.sound_precache[sound_num])
			break;

		SV_AddSampleToHashedLookupTable(sv.sound_precache[sound_num], sound_num);
	}

	sv.sound_precache_hashed = TRUE;
}

/*
==================
SV_AddSampleToHashedLookupTable

==================
*/
void SV_AddSampleToHashedLookupTable( const char* pszSample, int iSampleIndex )
{
	int index;
	int starting_index = SV_HashString(pszSample, ARRAYSIZE(sv.sound_hash));

	index = starting_index;

	while (sv.sound_hash[index])
	{
		index++;

		if (index >= ARRAYSIZE(sv.sound_hash))
			index = 0;

		if (index == starting_index)
		{
			Sys_Error("SV_AddSampleToHashedLookupTable: NO FREE SLOTS IN SOUND LOOKUP TABLE");
		}
	}

	sv.sound_hash[index] = iSampleIndex;
}

/*
=============================================================================

MULTICAST MESSAGE

=============================================================================
*/

/*
==================
IsSinglePlayerGame

==================
*/
int IsSinglePlayerGame( void )
{
	if (sv.active)
		return svs.maxclients == 1;

	return cl[0].maxclients == 1;
}

/*
================
SV_ValidClientMulticast

Checks if a client should receive a multicast message
================
*/
int SV_ValidClientMulticast( client_t* client, int soundLeaf, int to )
{
	unsigned char* mask;
	int bitNumber;

	mask = NULL;

	if (IsSinglePlayerGame())
		return TRUE;

	if (to == MSG_FL_NONE)
	{
	}
	else if (to == MSG_FL_PVS)
	{
		mask = CM_LeafPVS(soundLeaf);
	}
	else if (to == MSG_FL_PAS)
	{
		mask = CM_LeafPAS(soundLeaf);
	}
	else
	{
		Con_Printf("MULTICAST: Error %d!\n", to);
		return FALSE;
	}

	if (!mask)
		return TRUE;

	// Get the leaf number the client is on.
	bitNumber = SV_PointLeafnum(client->edict->v.origin);

	if (mask[(bitNumber - 1) >> 3] & (1 << ((bitNumber - 1) & 7)))
		return TRUE;

	return FALSE;
}

/*
=================
SV_Multicast

Sends the contents of sv.multicast to a subset of the clients,
then clears sv.multicast.
=================
*/
void SV_Multicast( const float* origin, int to, int reliable )
{
	client_t* client;
	int		j;
	sizebuf_t* pBuffer;

	// send the data to all relevent clients
	for (j = 0, client = svs.clients; j < svs.maxclients; j++, client++)
	{
		if (!client->active)
			continue;

		if (reliable)
		{
			pBuffer = &client->netchan.message;
		}
		else
		{
			pBuffer = &client->datagram;
		}

		if (pBuffer->maxsize - pBuffer->cursize > sv.multicast.cursize)
			SZ_Write(pBuffer, sv.multicast.data, sv.multicast.cursize);
	}

	SZ_Clear(&sv.multicast);
}

/*
==============================================================================

CLIENT SPAWNING

==============================================================================
*/

/*
==================
SV_WriteMovevarsToClient

==================
*/
void SV_WriteMovevarsToClient( sizebuf_t* message )
{
	MSG_WriteByte(message, svc_newmovevars);
	MSG_WriteFloat(message, movevars.gravity);
	MSG_WriteFloat(message, movevars.stopspeed);
	MSG_WriteFloat(message, movevars.maxspeed);
	MSG_WriteFloat(message, movevars.spectatormaxspeed);
	MSG_WriteFloat(message, movevars.accelerate);
	MSG_WriteFloat(message, movevars.airaccelerate);
	MSG_WriteFloat(message, movevars.wateraccelerate);
	MSG_WriteFloat(message, movevars.friction);
	MSG_WriteFloat(message, movevars.edgefriction);
	MSG_WriteFloat(message, movevars.waterfriction);
	MSG_WriteFloat(message, movevars.entgravity);
	MSG_WriteFloat(message, movevars.bounce);
	MSG_WriteFloat(message, movevars.stepsize);
	MSG_WriteFloat(message, movevars.maxvelocity);
	MSG_WriteFloat(message, movevars.zmax);
	MSG_WriteFloat(message, movevars.waveHeight);
	MSG_WriteString(message, movevars.skyName);
}

/*
================
SV_SetMoveVars

================
*/
void SV_SetMoveVars( void )
{
	movevars.gravity = sv_gravity.value;
	movevars.stopspeed = sv_stopspeed.value;
	movevars.maxspeed = sv_maxspeed.value;
	movevars.spectatormaxspeed = sv_spectatormaxspeed.value;
	movevars.accelerate = sv_accelerate.value;
	movevars.airaccelerate = sv_airaccelerate.value;
	movevars.wateraccelerate = sv_wateraccelerate.value;
	movevars.friction = sv_friction.value;
	movevars.edgefriction = edgefriction.value;
	movevars.waterfriction = sv_waterfriction.value;
	movevars.bounce = sv_bounce.value;
	movevars.stepsize = sv_stepsize.value;
	movevars.maxvelocity = sv_maxvelocity.value;
	movevars.zmax = sv_zmax.value;
	movevars.entgravity = 1.0f;
	movevars.waveHeight = sv_wateramp.value;
	strncpy(movevars.skyName, sv_skyname.string, sizeof(movevars.skyName) - 1);
	movevars.skyName[sizeof(movevars.skyName) - 1] = 0;
}

/*
==================
SV_QueryMovevarsChanged

Check for changes in movevars and update them if necessary
==================
*/
void SV_QueryMovevarsChanged( void )
{
	int i;
	client_t* cl;

	if (movevars.maxspeed			== sv_maxspeed.value &&
		movevars.gravity			== sv_gravity.value &&
		movevars.stopspeed			== sv_stopspeed.value &&
		sv_spectatormaxspeed.value	== movevars.spectatormaxspeed &&
		movevars.accelerate			== sv_accelerate.value &&
		movevars.airaccelerate		== sv_airaccelerate.value &&
		movevars.wateraccelerate	== sv_wateraccelerate.value &&
		movevars.friction			== sv_friction.value &&
		movevars.edgefriction		== edgefriction.value &&
		movevars.waterfriction		== sv_waterfriction.value &&
		movevars.entgravity			== 1.0f &&
		movevars.bounce				== sv_bounce.value &&
		movevars.stepsize			== sv_stepsize.value &&
		movevars.maxvelocity		== sv_maxvelocity.value &&
		movevars.zmax				== sv_zmax.value &&
		movevars.waveHeight			== sv_wateramp.value &&
		!strncmp(sv_skyname.string, movevars.skyName, sizeof(movevars.skyName) - 1))
		return;

	SV_SetMoveVars();

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if (!cl->active && !cl->spawned && !cl->connected)
			continue;

		if (cl->fakeclient)
			continue;

		SV_WriteMovevarsToClient(&cl->netchan.message);
	}
}

/*
================
SV_SendServerinfo

Sends the first message from the server to a connected client.
This will be sent on the initial connection and upon each server load.
================
*/
void SV_SendServerinfo( client_t* client )
{
	char			message[2048];
	int				playernum;

	// Only send this message to developer console, or multiplayer clients.
	if ((developer.value) || (svs.maxclients > 1))
	{
		MSG_WriteByte(&client->netchan.message, svc_print);
		snprintf(message, sizeof(message), "%c\nBUILD %d SERVER (%i CRC)\nServer # %i\n", 0x2, build_number(), 0, svs.spawncount);
		MSG_WriteString(&client->netchan.message, message);
	}

	MSG_WriteByte(&client->netchan.message, svc_serverinfo);
	MSG_WriteLong(&client->netchan.message, net_protocol);
	MSG_WriteLong(&client->netchan.message, svs.spawncount);
	MSG_WriteLong(&client->netchan.message, sv.worldmapCRC);       // To prevent cheating with hacked maps
	MSG_WriteLong(&client->netchan.message, sv.clientSideDllCRC);  // To prevent cheating with hacked client dlls
	MSG_WriteByte(&client->netchan.message, svs.maxclients);

	playernum = NUM_FOR_EDICT(client->edict) - 1;
	if (client->spectator)
		playernum |= SI_SPECTATOR;
	MSG_WriteByte(&client->netchan.message, playernum);

	if (!coop.value && deathmatch.value)
		MSG_WriteByte(&client->netchan.message, GAME_DEATHMATCH);
	else
		MSG_WriteByte(&client->netchan.message, GAME_COOP);

	COM_FileBase(com_gamedir, message);
	MSG_WriteString(&client->netchan.message, message);

	MSG_WriteString(&client->netchan.message, sv.modelname);

	snprintf(message, sizeof(message), "%s", gGlobalVariables.pStringBase + sv.edicts->v.message);
	MSG_WriteString(&client->netchan.message, message);

	SV_WriteMovevarsToClient(&host_client->netchan.message);

// send music
	MSG_WriteByte(&client->netchan.message, svc_cdtrack);
	MSG_WriteByte(&client->netchan.message, gGlobalVariables.cdAudioTrack);
	MSG_WriteByte(&client->netchan.message, gGlobalVariables.cdAudioTrack);

// set view
	MSG_WriteByte(&client->netchan.message, svc_setview);
	MSG_WriteShort(&client->netchan.message, NUM_FOR_EDICT(client->edict));

// send resource request
	MSG_WriteByte(&client->netchan.message, svc_resourcerequest);
	MSG_WriteLong(&client->netchan.message, svs.spawncount);
	MSG_WriteLong(&client->netchan.message, 0);

	client->spawned = FALSE;
	client->sendsignon = TRUE;
	client->connected = TRUE;
}

/*
================
SV_New_f

Sends the first message from the server to a connected client.
This will be sent on the initial connection and upon each server load.
================
*/
void SV_New_f( void )
{
	int		size1, size2, size3, size4;
	edict_t* ent;
	char	szName[64];
	char	szAddress[64];
	char	szRejectReason[128];

	if (cmd_source == src_command)
		return;

	if (host_client->spawned && !host_client->active)
		return;

	ent = host_client->edict;

	host_client->connected = TRUE;
	host_client->connection_started = realtime;

	SZ_Clear(&host_client->netchan.message);

	SV_SendServerinfo(host_client);

	size1 = host_client->netchan.message.cursize;
	if (sv_netsize.value)
		Con_DPrintf("SINFO=%i\n", size1);

	size2 = host_client->netchan.message.cursize;
	if (sv_netsize.value)
		Con_DPrintf("DECALS=%i\n", size2 - size1);

	// sent userinfo to be sent
	host_client->sendinfo = TRUE;

	// Send user messages
	if (sv_gpUserMsgs)
	{
		UserMsg* pTemp;

		pTemp = sv_gpNewUserMsgs;
		sv_gpNewUserMsgs = sv_gpUserMsgs;
		SV_SendUserReg(&host_client->netchan.message);
		sv_gpNewUserMsgs = pTemp;
	}

	size3 = host_client->netchan.message.cursize;
	if (sv_netsize.value)
		Con_DPrintf("USR=%i\n", size3 - size2);

	if ((host_client->active || host_client->spawned) && ent && !ent->free)
	{
		if (!ent->v.pContainingEntity)
			Con_DPrintf("SV_New_f:Disconnect called with invalid entity\n");
		else if (host_client->spectator)
			gEntityInterface.pfnSpectatorDisconnect(ent);
		else
			gEntityInterface.pfnClientDisconnect(ent);
	}

	if (host_client->spectator)
	{
		SV_SpawnSpectator();

		// call the spawn function
		gGlobalVariables.time = sv.time;
		gEntityInterface.pfnParmsNewLevel();
		gEntityInterface.pfnSpectatorConnect(ent);
	}
	else
	{
		// call the spawn function
		snprintf(szName, sizeof(szName), "%s", host_client->name);
		snprintf(szAddress, sizeof(szAddress), "%s", NET_AdrToString(host_client->netchan.remote_address));
		strcpy(szRejectReason, "Connection rejected by game\n");

		// Allow the game dll to reject this client.
		if (!gEntityInterface.pfnClientConnect(ent, szName, szAddress, szRejectReason))
		{
			// Reject the connection and drop the client.
			MSG_WriteByte(&host_client->netchan.message, svc_stufftext);
			MSG_WriteString(&host_client->netchan.message, va("echo %s\n", szRejectReason));
			SV_DropClient(host_client, FALSE);
			return;
		}
	}

	size4 = host_client->netchan.message.cursize;
	if (sv_netsize.value)
		Con_DPrintf("CLSIZE = %i\n", size4 - size3);

	MSG_WriteByte(&host_client->netchan.message, svc_stufftext);
	MSG_WriteString(&host_client->netchan.message, va("fullserverinfo \"%s\"\n", Info_Serverinfo()));
}

/*
=================
SV_PTrack_f

Change the bandwidth estimate for a client
=================
*/
void SV_PTrack_f( void )
{
	int i;

	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (Cmd_Argc() != 2)
	{
		// turn off tracking
		host_client->spec_track = 0;
		return;
	}

	i = Q_atoi(Cmd_Argv(1));
	if (i < 0 || i >= svs.maxclients || !svs.clients[i].active ||
		svs.clients[i].spectator)
	{
		SV_ClientPrintf("Invalid client to track\n");
		host_client->spec_track = 0;
		return;
	}
	host_client->spec_track = i + 1; // now tracking
}

/*
================
SV_RejectConnection

Rejects connection request and sends back a message
================
*/
void SV_RejectConnection( netadr_t* adr, const char* text )
{
	SZ_Clear(&net_message);
	MSG_WriteLong(&net_message, -1); // -1 -1 -1 -1 signal
	MSG_WriteByte(&net_message, S2C_CONNREJECT);
	MSG_WriteString(&net_message, text);
	NET_SendPacket(NS_SERVER, net_message.cursize, net_message.data, *adr, NS_CLIENT);
	SZ_Clear(&net_message);
}

/*
================
SV_RejectConnectionForPassword

Rejects connection request for having a bad password and sends back a message
================
*/
void SV_RejectConnectionForPassword( netadr_t* adr )
{
	SZ_Clear(&net_message);
	MSG_WriteLong(&net_message, -1); // -1 -1 -1 -1 signal
	MSG_WriteByte(&net_message, S2C_BADPASSWORD);
	MSG_WriteString(&net_message, "BADPASSWORD");
	NET_SendPacket(NS_SERVER, net_message.cursize, net_message.data, *adr, NS_CLIENT);
	SZ_Clear(&net_message);
}

/*
==================
SV_SpawnSpectator
==================
*/
void SV_SpawnSpectator( void )
{
	int		i;
	edict_t* e;

	VectorCopy(vec3_origin, sv_player->v.origin);
	VectorCopy(vec3_origin, sv_player->v.view_ofs);
	sv_player->v.view_ofs[2] = 22;

	// search for an info_playerstart to spawn the spectator at
	for (i = MAX_CLIENTS - 1; i < sv.num_edicts; i++)
	{
		e = EDICT_NUM(i);
		if (!strcmp(gGlobalVariables.pStringBase + e->v.classname, "info_player_start"))
		{
			VectorCopy(e->v.origin, sv_player->v.origin);
			return;
		}
	}
}

#define	MAX_CHALLENGES	16
typedef struct
{
	netadr_t    adr;       // Address where challenge value was sent to.
	int			challenge; // To connect, adr IP address must respond with this #
	int			time;      // # is valid for only a short duration.
} challenge_t;

challenge_t	g_rg_sv_challenges[MAX_CHALLENGES];	// to prevent spoofed IPs from connecting

/*
================
SV_ConnectClient

Initializes a client_t for a new net connection.  This will only be called
once for a player each game, not once for each level change.
================
*/
void SV_ConnectClient( void )
{
	edict_t* ent;
	client_t* client, * cl;
	netadr_t		adr;
	int				edictnum;
	int				i;
	char			userinfo[1024];
	const char* s;
	char			name[128];
	char			szRawCertificate[512];
	int				clients, spectators;
	int				wonid;
	int				nAuthProtocol;
	int				nCDKeyLength;
	int				nHashCount = 0;
	int				version;
	int				challenge;

	adr = net_from;

	version = Q_atoi(Cmd_Argv(1));
	if (version != net_protocol)
	{
		SV_RejectConnection(&adr, "Bad protocol\n");
		return;
	}

	if (Cmd_Argc() < 7)
	{
		SV_RejectConnection(&adr, "Insufficient connection info\n");
		return;
	}

	challenge = Q_atoi(Cmd_Argv(2));

	// see if the challenge is valid
	if (!NET_IsLocalAddress(adr))
	{
		for (i = 0; i < MAX_CHALLENGES; i++)
		{
			if (NET_CompareClassBAdr(net_from, g_rg_sv_challenges[i].adr))
			{
				if (challenge == g_rg_sv_challenges[i].challenge)
					break;		// good
				SV_RejectConnection(&adr, "Bad challenge.\n");
				return;
			}
		}
		if (i == MAX_CHALLENGES)
		{
			SV_RejectConnection(&adr, "No challenge for your address.\n");
			return;
		}
	}

	if ((gfUseLANAuthentication || sv_lan.value) && !NET_IsLocalAddress(net_from) &&
		!NET_CompareClassBAdr(net_from, net_local_adr) && !NET_IsReservedAdr(net_from))
	{
		SV_RejectConnection(&adr, "LAN servers are restricted to local clients (class C).\n");
		return;
	}

	// Client connection has passed challenge response.
	// if there is allready a slot for this ip, drop it
	for (i = 0, client = svs.clients; i < svs.maxclients; i++, client++)
	{
		if (!client->active && !client->spawned && !client->connected)
			continue;

		if (NET_CompareAdr(adr, client->netchan.remote_address))
		{
			Con_Printf("%s:reconnect\n", NET_AdrToString(adr));
			SV_DropClient(client, FALSE);
		}
	}

	s = Cmd_Argv(3);
	if (!s || !s[0])
	{
		SV_RejectConnection(&adr, "Invalid connection.\n");
		return;
	}

	// Check protocol ID
	nAuthProtocol = Q_atoi(s);
	if ((nAuthProtocol <= 0) || (nAuthProtocol > PROTOCOL_HASHEDCDKEY))
	{
		SV_RejectConnection(&adr, "Invalid connection.\n");
		return;
	}

	s = Cmd_Argv(4);
	if (!s || !s[0])
	{
		SV_RejectConnection(&adr, "Invalid connection.\n");
		return;
	}

	wonid = Q_atoi(s);

	s = Cmd_Argv(5);
	if (!s || !s[0])
	{
		SV_RejectConnection(&adr, "Invalid connection.\n");
		return;
	}

	nCDKeyLength = Q_atoi(s);
	if ((nCDKeyLength <= 0) || (nCDKeyLength > 1024))
	{
		SV_RejectConnection(&adr, "Invalid connection.\n");
		return;
	}

	// Now check auth information
	s = Cmd_Argv(6);
	if (!s)
	{
		SV_RejectConnection(&adr, "Invalid connection protocol.\n");
		return;
	}

	memset(szRawCertificate, 0, sizeof(szRawCertificate));
	strncpy(szRawCertificate, s, sizeof(szRawCertificate) - 1);

	/// CLIENT USERINFO
	s = Cmd_Argv(7);
	strncpy(userinfo, s, sizeof(userinfo) - 1);
	userinfo[sizeof(userinfo) - 1] = 0;

	if (!NET_IsLocalAddress(adr))
	{
		if (sv_password.string[0] &&
			Q_strcasecmp(sv_password.string, "none") &&
			strcmp(sv_password.string, Info_ValueForKey(userinfo, "password")))
		{
			Con_Printf("%s:  password failed\n", NET_AdrToString(net_from));
			SV_RejectConnectionForPassword(&net_from);
			return;
		}
	}
	Info_RemoveKey(userinfo, "password"); // remove passwd

	s = Info_ValueForKey(userinfo, "name");
	memset(name, 0, sizeof(name));
	if (s)
	{
		strncpy(name, s, sizeof(name));
		name[sizeof(name) - 1] = 0;
	}
	else
	{
		strcpy(name, "unconnected");
	}

	// count up the clients and spectators
	spectators = 0;
	clients = 0;
	SV_CountPlayers(&clients, &spectators);
	clients -= spectators;

	for (i = 0, client = svs.clients; i < svs.maxclients; i++, client++)
	{
		if (!client->active && !client->spawned && !client->connected)
			break;
	}

	if (i == svs.maxclients)
	{
		SV_RejectConnection(&net_from, "Server is full.");
		return;
	}

	// Store off the potential client number
	edictnum = i + 1;
	ent = EDICT_NUM(edictnum);

	if (nAuthProtocol == PROTOCOL_HASHEDCDKEY)
	{
		if (!gfUseLANAuthentication)
		{
			SV_RejectConnection(&adr, "Invalid authentication message.\n");
			return;
		}

		// HASHED CD KEY VALIDATION
		if (strlen(szRawCertificate) != 32 || nCDKeyLength != 32)
		{
			SV_RejectConnection(&adr, "Invalid CD Key.\n");
			return;
		}

		// Now make sure that this hash isn't "overused"
		for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
		{
			if (!cl->active && !cl->spawned && !cl->connected)
				continue;

			if (Q_strncasecmp(szRawCertificate, cl->hashedcdkey, 32))
				continue;

			nHashCount++;
		}

		if (nHashCount >= MAX_IDENTICAL_CDKEYS)
		{
			SV_RejectConnection(&adr, "CD Key already in use.\n");
			return;
		}
	}
	else if (wonid != -1)
	{
		SV_RejectConnection(&adr, "Invalid authentication userid.\n");
		return;
	}

	host_client = client;

	SV_ClearResourceLists(client);
	memset(client, 0, sizeof(client_t));

	client->resourcesneeded.pPrev = &client->resourcesneeded;
	client->resourcesneeded.pNext = &client->resourcesneeded;
	client->resourcesonhand.pPrev = &client->resourcesonhand;
	client->resourcesonhand.pNext = &client->resourcesonhand;

////////////////////////////////////////////////
// Client can connect
//
	// Set up the network channel.
	Netchan_Setup(NS_SERVER, &client->netchan, adr);

	// Tell client connection worked.
	Netchan_OutOfBandPrint(NS_SERVER, adr, adr.socket, "%c0000000000000000", S2C_CONNECTION);

	// Display debug message.
	if (!Q_strcasecmp(NET_AdrToString(client->netchan.remote_address), "loopback"))
	{
		Con_DPrintf("Local connection.\n");
	}
	else
	{
		Con_DPrintf("Client %s connected\nAdr: %s\n", name, NET_AdrToString(client->netchan.remote_address));
	}

	// Set up client structure.
	if (nAuthProtocol == PROTOCOL_HASHEDCDKEY)
	{
		strncpy(client->hashedcdkey, szRawCertificate, sizeof(client->hashedcdkey) - 1);
		client->hashedcdkey[sizeof(client->hashedcdkey) - 1] = 0;
	}

	client->active = FALSE;
	client->spawned = FALSE;
	client->uploading = FALSE;

	client->edict = ent;
	client->userid = g_userid++;	// so every client gets a unique id
	client->wonid = wonid;
	client->maxspeed = 0;
	client->connected = TRUE;

	Log_Printf("\"%s<%i><WON:%u>\" connected, address \"%s\"\n", name, client->userid, (unsigned int)client->wonid,
		NET_AdrToString(client->netchan.remote_address));

	strncpy(client->userinfo, userinfo, sizeof(client->userinfo) - 1);
	// parse some info from the info strings
	SV_ExtractFromUserinfo(client);

	// spectator mode can ONLY be set at join time
	client->spectator = FALSE;

	client->privileged = FALSE;

	// Set up the datagram buffer for this client.
	client->datagram.allowoverflow = TRUE;
	client->datagram.maxsize = sizeof(client->datagram_buf);
	client->datagram.data = client->datagram_buf;

	if (!sv.loadgame)
		gEntityInterface.pfnParmsNewLevel();

	client->nextsendinfo = 0;
}

/*
==============================================================================

CONNECTIONLESS COMMANDS

==============================================================================
*/

/*
================
SVC_Ping

Just responds with an acknowledgement
================
*/
void SVC_Ping( void )
{
	char	data[6];

	sprintf(data, "%c%c%c%c%c", 255, 255, 255, 255, A2A_ACK);

	NET_SendPacket(NS_SERVER, sizeof(data), data, net_from, NS_CLIENT);
}

/*
================
SVC_Status

================
*/
void SVC_Status( void )
{
}

/*
=================
SVC_GetChallenge

Returns a challenge number that can be used
in a subsequent client_connect command.
We do this to prevent denial of service attacks that
flood the server with invalid connection IPs.  With a
challenge, they must give a valid IP address.
=================
*/
void SVC_GetChallenge( void )
{
	int		i;
	int		oldest;
	int		oldestTime;
	int		challenge;
	byte	data[26];

	oldest = 0;
	oldestTime = 0x7fffffff;

	// see if we already have a challenge for this ip
	for (i = 0; i < MAX_CHALLENGES; i++)
	{
		if (NET_CompareClassBAdr(net_from, g_rg_sv_challenges[i].adr))
			break;
		if (g_rg_sv_challenges[i].time < oldestTime)
		{
			oldestTime = g_rg_sv_challenges[i].time;
			oldest = i;
		}
	}

	if (i == MAX_CHALLENGES)
	{
		// overwrite the oldest
		g_rg_sv_challenges[oldest].challenge = ((unsigned int)RandomLong(0, 0xFFFF) << 16) | RandomLong(0, 0xFFFF);
		g_rg_sv_challenges[oldest].adr = net_from;
		g_rg_sv_challenges[oldest].time = realtime;
		i = oldest;
	}

	// send it back
	sprintf((char*)data, "%c%c%c%c%c0000000000000000", 255, 255, 255, 255, S2C_CHALLENGE);
	challenge = BigLong(g_rg_sv_challenges[i].challenge);
	memcpy(data + 21, &challenge, sizeof(challenge));

	if (sv.active && svs.maxclients > 1 && !sv_lan.value)
		Host_CheckAuthentication();
	else
		gfUseLANAuthentication = TRUE;

	if (gfUseLANAuthentication)
	{
		Con_DPrintf("Server requiring authentication\n");
		data[25] = PROTOCOL_HASHEDCDKEY;
	}
	else
	{
		Con_DPrintf("Server requiring WON authentication\n");
		data[25] = PROTOCOL_AUTHCERTIFICATE;
	}

	NET_SendPacket(NS_SERVER, sizeof(data), data, net_from, net_from.socket);
}

/*
==================
SV_ResetModInfo

==================
*/
void SV_ResetModInfo( void )
{
	memset(&gmodinfo, 0, sizeof(gmodinfo));
	gmodinfo.version = 1;
	gmodinfo.svonly = TRUE;
}

/*
==================
SV_GetModInfo

==================
*/
int SV_GetModInfo( char* pszInfo, char* pszDL, int* version, int* size, int* svonly, int* cldll, char* pszHLVersion )
{
	if (gmodinfo.bIsMod)
	{
		strcpy(pszInfo, gmodinfo.szInfo);
		strcpy(pszDL, gmodinfo.szDL);
		strcpy(pszHLVersion, gmodinfo.szHLVersion);
		*version = gmodinfo.version;
		*size = gmodinfo.size;
		*svonly = gmodinfo.svonly;
		*cldll = gmodinfo.cldll;
	}
	else
	{
		strcpy(pszInfo, "");
		strcpy(pszDL, "");
		strcpy(pszHLVersion, "");
		*version = 1;
		*size = 0;
		*svonly = TRUE;
		*cldll = FALSE;
	}

	return gmodinfo.bIsMod;
}

/*
================
SVC_Info

Responds with short or long info for broadcast scans
================
*/
void SVC_Info( qboolean bDetailed )
{
	int		i, count;
	client_t* client;
	sizebuf_t buf;
	byte	data[MAX_ROUTEABLE_PACKET];
	char	szModURL_Info[512];
	char	szModURL_DL[512];
	char	szHLVersion[32];
	char	szGameDir[MAX_OSPATH];
	int		mod_version;
	int		mod_size;
	int		svonly, cldll;

	memset(&buf, 0, sizeof(buf));
	buf.maxsize = sizeof(data);
	buf.data = data;

	if (!sv.active)            // Must be running a server.
		return;

	if (svs.maxclients <= 1)   // ignore in single player
		return;

	count = 0;
	for (i = 0, client = svs.clients; i < svs.maxclients; i++, client++)
	{
		if (client->active || client->spawned || client->connected)
			count++;
	}

	MSG_WriteLong(&buf, -1);
	if (bDetailed)
		MSG_WriteByte(&buf, S2A_INFO_DETAILED);
	else
		MSG_WriteByte(&buf, S2A_INFO);

	// Send the IP address
	if (noip)
		MSG_WriteString(&buf, "LOOPBACK");
	else
		MSG_WriteString(&buf, NET_AdrToString(net_local_adr));

	MSG_WriteString(&buf, host_name.string);
	MSG_WriteString(&buf, sv.name);

	COM_FileBase(com_gamedir, szGameDir);
	MSG_WriteString(&buf, szGameDir);
	MSG_WriteString(&buf, gEntityInterface.pfnGetGameDescription());

	MSG_WriteByte(&buf, count);
	MSG_WriteByte(&buf, svs.maxclients);
	MSG_WriteByte(&buf, net_protocol);

	if (bDetailed)
	{
		// Additional info....
		if (cls[0].state == ca_dedicated)
			MSG_WriteByte(&buf, 'd');
		else
			MSG_WriteByte(&buf, 'l');

		MSG_WriteByte(&buf, 'l');

		// Password?
		if (strlen(sv_password.string) > 0 && Q_strcasecmp(sv_password.string, "none"))
			MSG_WriteByte(&buf, 1);
		else
			MSG_WriteByte(&buf, 0);

		// Determine if this is a modified game and, if so, send that info, too
		if (SV_GetModInfo(szModURL_Info, szModURL_DL, &mod_version, &mod_size, &svonly, &cldll, szHLVersion))
		{
			MSG_WriteByte(&buf, 1); // Game requires having mod stuff.
			MSG_WriteString(&buf, szModURL_Info);
			MSG_WriteString(&buf, szModURL_DL);
			MSG_WriteString(&buf, szHLVersion);
			MSG_WriteLong(&buf, mod_version);
			MSG_WriteLong(&buf, mod_size);
			MSG_WriteByte(&buf, svonly);
			MSG_WriteByte(&buf, cldll);
		}
		else
		{
			MSG_WriteByte(&buf, 0); // Not a modified game
		}
	}

	NET_SendPacket(NS_SERVER, buf.cursize, buf.data, net_from, NS_CLIENT);
}

/*
=================
SVC_PlayerInfo

Returns info about requested player.
=================
*/
void SVC_PlayerInfo( void )
{
	int		i, count;
	client_t* client;
	sizebuf_t buf;
	byte	data[2048];

	memset(&buf, 0, sizeof(buf));
	buf.maxsize = sizeof(data);
	buf.data = data;

	if (!sv.active)            // Must be running a server.
		return;

	if (svs.maxclients <= 1)   // ignore in single player
		return;

	// Find Player
	MSG_WriteLong(&buf, -1);
	MSG_WriteByte(&buf, S2A_PLAYER);  // All players coming now.

	count = 0;
	for (i = 0, client = svs.clients; i < svs.maxclients; i++, client++)
	{
		if (!client->active)
			continue;

		count++;
	}

	MSG_WriteByte(&buf, count);

	count = 0;
	for (i = 0, client = svs.clients; i < svs.maxclients; i++, client++)
	{
		if (!client->active)
			continue;

		count++;

		MSG_WriteByte(&buf, count);
		MSG_WriteString(&buf, client->name);
		MSG_WriteLong(&buf, (int)client->edict->v.frags);
		MSG_WriteFloat(&buf, realtime - client->netchan.connect_time);
	}

	NET_SendPacket(NS_SERVER, buf.cursize, buf.data, net_from, NS_CLIENT);
}

/*
=================
SVC_RuleInfo

More detailed server information
=================
*/
void SVC_RuleInfo( void )
{
	int		nNumRules;
	cvar_t* var;
	sizebuf_t buf;
	byte	data[2048];

	memset(&buf, 0, sizeof(buf));
	buf.maxsize = sizeof(data);
	buf.data = data;

	if (!sv.active)            // Must be running a server.
		return;

	if (svs.maxclients <= 1)   // ignore in single player
		return;

	nNumRules = 0;
	for (var = cvar_vars; var; var = var->next)
	{
		if (var->flags & FCVAR_SERVER)
			nNumRules++;
	}

	if (nNumRules <= 0)        // No server rules active.
		return;

	// Find Player
	MSG_WriteLong(&buf, -1);
	MSG_WriteByte(&buf, S2A_RULES);  // All players coming now.
	MSG_WriteShort(&buf, nNumRules);

	for (var = cvar_vars; var; var = var->next)
	{
		if (!(var->flags & FCVAR_SERVER))
			continue;

		MSG_WriteString(&buf, var->name);

		// For protected cvars, don't send the string
		if (var->flags & FCVAR_PROTECTED)
		{
			// If it has a value string and the string is not "none"
			if (strlen(var->string) > 0 && Q_strcasecmp(var->string, "none"))
				MSG_WriteString(&buf, "1");
			else
				MSG_WriteString(&buf, "0");
		}
		else
		{
			MSG_WriteString(&buf, var->string);
		}
	}

	NET_SendPacket(NS_SERVER, buf.cursize, buf.data, net_from, NS_CLIENT);
}

/*
================
SVC_Heartbeat
================
*/
void SVC_Heartbeat( void )
{
	master_t* p;

	for (p = gMasterList; p; p = p->next)
	{
		if (NET_CompareAdr(p->adr, net_from))
		{
			p->heartbeatwaiting = FALSE;
			p->heartbeatchallenge = MSG_ReadLong();
			Master_RequestHeartbeat(p);
			return;
		}
	}
}

/*
=================
SV_ConnectionlessPacket

A connectionless packet has four leading 0xff
characters to distinguish it from a game channel.
Clients that are in the game can still send
connectionless packets.
=================
*/
void SV_ConnectionlessPacket( void )
{
	char	s[2048];
	char	text[2048];
	const char* c;
	int		length;
	int		ch;

	MSG_BeginReading();
	MSG_ReadLong();		// skip the -1 marker

	for (length = 0; length < sizeof(s) - 1; length++)
	{
		ch = MSG_ReadChar();
		if (ch == -1 || ch == 0 || ch == '\n')
			break;
		s[length] = ch;
	}
	s[length] = 0;

	Cmd_TokenizeString(s);

	c = Cmd_Argv(0);

	if (!strcmp(c, "ping") ||
		(c[0] == A2A_PING && (c[1] == 0 || c[1] == '\n')))
	{
		SVC_Ping();
		return;
	}
	else if (c[0] == A2C_PRINT && (c[1] == 0 || c[1] == '\n'))
	{
		MSG_BeginReading();
		MSG_ReadLong();
		MSG_ReadByte();
		MSG_ReadString(text, sizeof(text));
		Con_DPrintf("%s", text);
		return;
	}
	else if (c[0] == A2A_ACK && (c[1] == 0 || c[1] == '\n'))
	{
		Con_Printf("A2A_ACK from %s\n", NET_AdrToString(net_from));
		return;
	}
	else if (c[0] == M2A_CHALLENGE && (c[1] == 0 || c[1] == '\n'))
	{
		SVC_Heartbeat();
		return;
	}
	else if (!Q_strcasecmp(c, "log"))
	{
		if (sv_logrelay.value && length > 4)
			Con_Printf("%s\n", s + 4);
		return;
	}
	else if (!strcmp(c, "status"))
	{
		SVC_Status();
		return;
	}
	else if (!strcmp(c, "getchallenge"))
	{
		SVC_GetChallenge();
		return;
	}
	else if (!Q_strcasecmp(c, "info"))
	{
		SVC_Info(FALSE);
		return;
	}
	else if (!Q_strcasecmp(c, "details"))
	{
		SVC_Info(TRUE);
		return;
	}
	else if (!Q_strcasecmp(c, "players"))	// Player info request.
	{
		SVC_PlayerInfo();
		return;
	}
	else if (!Q_strcasecmp(c, "rules"))		// Rule info request.
	{
		SVC_RuleInfo();
		return;
	}
	else if (!strcmp(c, "connect"))  // Must include correct challenge #
	{
		SV_ConnectClient();
		return;
	}
	else if (!strcmp(c, "rcon"))
	{
		Host_RemoteCommand(&net_from);
	}
	else
	{
		// Just ignore it.
		Con_Printf("bad connectionless packet from %s:\n%s\n", NET_AdrToString(net_from), s);
	}
}

//============================================================================

/*
=============
SV_SetClientTimes

=============
*/
void SV_SetClientTimes( void )
{
	int		i;
	client_t* cl;

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if (!cl->active && !cl->spawned && !cl->connected)
			continue;

		cl->svtimebase = sv.time;
	}
}

/*
=================
SV_BoundClientRate
=================
*/
void SV_BoundClientRate( client_t* cl )
{
	if (sv_maxrate.value > 0 && cl->netchan.rate > sv_maxrate.value)
	{
		cl->netchan.rate = sv_maxrate.value;
		if (cl->netchan.rate > 10000)
			cl->netchan.rate = 10000;
	}

	if (sv_minrate.value > 0 && cl->netchan.rate < sv_minrate.value)
	{
		cl->netchan.rate = sv_minrate.value;
		if (cl->netchan.rate < 500)
			cl->netchan.rate = 500;
	}
}

/*
=================
SV_ReadPackets

Read's packets from clients and executes messages as appropriate.
=================
*/
void SV_ReadPackets( void )
{
	int			i;
	client_t* cl;

	SV_SetClientTimes();

	while (NET_GetPacket(NS_SERVER))
	{
		if (net_message.cursize < 4)
			continue;

		// check for connectionless packet (0xffffffff) first
		if (*(int*)net_message.data == -1)
		{
			SV_ConnectionlessPacket();
			continue;
		}

		if (net_message.cursize < 8)
			continue;

		// check for packets from connected clients
		for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
		{
			if (!cl->connected && !cl->active && !cl->spawned)
				continue;
			if (!NET_CompareAdr(net_from, cl->netchan.remote_address))
				continue;

			SV_BoundClientRate(cl);

			if (Netchan_Process(&cl->netchan))
			{	// this is a valid, sequenced packet, so process it
				svs.packets++;
				cl->send_message = TRUE;	// reply at end of frame

				SV_ExecuteClientMessage(cl, net_from.socket);
			}
			break;
		}
	}
}

/*
==================
SV_CheckTimeouts

If a packet has not been received from a client in sv_timeout.GetFloat()
seconds, drop the conneciton.

When a client is normally dropped, the client_t goes into a zombie state
for a few seconds to make sure any final reliable message gets resent
if necessary
==================
*/
void SV_CheckTimeouts( void )
{
	int		    i;
	client_t* cl;
	float	    droptime;

	droptime = realtime - sv_timeout.value;

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if (cl->fakeclient)
			continue;

		if ((cl->connected || cl->active || cl->spawned) &&
			(cl->netchan.last_received < droptime))
		{
			SV_BroadcastPrintf("%s timed out\n", cl->name);
			SV_DropClient(cl, FALSE);
		}
	}
}

/*
===================
SV_CalcPing
===================
*/
int SV_CalcPing( client_t* cl )
{
	return 0;
}

/*
===================
SV_CalcPacketLoss

===================
*/
int SV_CalcPacketLoss( client_t* cl )
{
	return 0;
}

/*
===================
SV_FullClientUpdate

sends all the info about *cl to *sb
===================
*/
void SV_FullClientUpdate( client_t* cl, sizebuf_t* sb )
{
	int		i;
	char	info[MAX_INFO_STRING];

	i = cl - svs.clients;

	strcpy(info, cl->userinfo);
	Info_RemovePrefixedKeys(info, '_');	// server passwords, etc

	MSG_WriteByte(sb, svc_updateuserinfo);
	MSG_WriteByte(sb, i);
	MSG_WriteLong(sb, cl->userid);
	MSG_WriteString(sb, info);

	if (cl->maxspeed)
	{
		MSG_WriteByte(sb, svc_clientmaxspeed);
		MSG_WriteByte(sb, i);
		MSG_WriteFloat(sb, cl->maxspeed);
	}
}

/*
===============================================================================

FRAME UPDATES

===============================================================================
*/

/*
=============================================================================

The PVS must include a small area around the client to allow head bobbing
or other small motion on the client side.  Otherwise, a bob might cause an
entity that should be visible to not show up, especially when the bob
crosses a waterline.

=============================================================================
*/

int		fatbytes;
byte	fatpvs[MAX_MAP_LEAFS / 8];

/*
==============
SV_AddToFatPVS
==============
*/
void SV_AddToFatPVS( const float* org, mnode_t* node )
{
	int		i;
	byte* pvs;
	mplane_t* plane;
	float	d;

	while (1)
	{
	// if this is a leaf, accumulate the pvs bits
		if (node->contents < 0)
		{
			if (node->contents != CONTENTS_SOLID)
			{
				pvs = Mod_LeafPVS((mleaf_t*)node, sv.worldmodel);
				for (i = 0; i < fatbytes; i++)
					fatpvs[i] |= pvs[i];
			}
			return;
		}

		plane = node->plane;
		d = DotProduct(org, plane->normal) - plane->dist;
		if (d > 8)
			node = node->children[0];
		else if (d < -8)
			node = node->children[1];
		else
		{	// go down both
			SV_AddToFatPVS(org, node->children[0]);
			node = node->children[1];
		}
	}
}

/*
=============
SV_FatPVS

Calculates a PVS that is the inclusive or of all leafs within 8 pixels of the
given point.
=============
*/
byte* SV_FatPVS( const float* org )
{
	fatbytes = (sv.worldmodel->numleafs + 31) >> 3;
	if (fatbytes > (int)sizeof(fatpvs))
		fatbytes = sizeof(fatpvs);
	Q_memset(fatpvs, 0, fatbytes);
	SV_AddToFatPVS(org, sv.worldmodel->nodes);
	return fatpvs;
}

//=============================================================================

/*
==================
SV_WriteEntityModel

==================
*/
void SV_WriteEntityModel( int modelindex )
{
	if (modelindex >= 256)
	{
		MSG_WriteBits(1, 1);
		MSG_WriteBits(modelindex, 10);
	}
	else
	{
		MSG_WriteBits(0, 1);
		MSG_WriteBits(modelindex, 8);
	}
}

/*
==================
SV_WriteEntityCoord

==================
*/
void SV_WriteEntityCoord( float f )
{
	MSG_WriteSignedBits((short)(int)(f * 8), 16);
}

/*
==================
SV_WriteCustomEntityDeltaToClient

Writes part of a custom entity message.
Can delta from either a baseline or a previous packet_entity
==================
*/
void SV_WriteCustomEntityDeltaToClient( const entity_state_t* from, const entity_state_t* to, sizebuf_t* msg, qboolean force )
{
	int		bits;
	int		i;
	int		rendermode;
	float	miss;

// send an update
	if (to->rendermode == from->rendermode)
		bits = (U_MOREBITS | U_EVENMOREBITS | U_CUSTOM);
	else
		bits = (U_MOREBITS | U_EVENMOREBITS | U_BEAM_TYPE | U_CUSTOM);

	rendermode = (to->rendermode & 15);
	if (rendermode == kRenderNormal || rendermode == kRenderTransColor)
	{
		for (i = 0; i < 3; i++)
		{
			miss = to->origin[i] - from->origin[i];
			if (miss < -0.1f || miss > 0.1f)
				bits |= U_BEAM_STARTX << i;
		}

		if (rendermode == kRenderNormal)
		{
			for (i = 0; i < 3; i++)
			{
				miss = to->angles[i] - from->angles[i];
				if (miss < -0.1f || miss > 0.1f)
					bits |= U_BEAM_ENDX << i;
			}
		}
	}

	if (rendermode <= kRenderTransTexture &&
		(to->sequence != from->sequence || to->skin != from->skin))
		bits |= U_BEAM_ENTS;

	if (from->modelindex != to->modelindex)
		bits |= U_BEAM_MODEL;

	if (from->scale != to->scale)
		bits |= U_BEAM_WIDTH;

	if (from->body != to->body)
		bits |= U_BEAM_NOISE;

	if (to->rendercolor.r != from->rendercolor.r ||
		to->rendercolor.g != from->rendercolor.g ||
		to->rendercolor.b != from->rendercolor.b ||
		to->renderfx != from->renderfx)
	{
		bits |= U_BEAM_RENDER;
	}

	if (from->renderamt != to->renderamt)
		bits |= U_BEAM_BRIGHTNESS;

	if (from->frame != to->frame)
		bits |= U_BEAM_FRAME;

	if ((int)from->animtime != (int)to->animtime)
		bits |= U_BEAM_SCROLL;

	if (to->number > 255)
		bits |= U_LONGENTITY;

	if (bits > 0xFF)
		bits |= U_MOREBITS;
	if (bits > 0xFFFF)
		bits |= U_EVENMOREBITS;
	if (bits > 0xFFFFFF)
		bits |= U_YETMOREBITS;

	//
	// write the message
	//
	if (!to->number)
		Sys_Error("Unset entity number");

	if (!bits && !force)
		return;		// nothing to send!

	MSG_WriteBits(bits & 255, 8);

	if (bits & U_MOREBITS)
		MSG_WriteBits((bits >> 8) & 255, 8);
	if (bits & U_EVENMOREBITS)
		MSG_WriteBits((bits >> 16) & 255, 8);
	if (bits & U_YETMOREBITS)
		MSG_WriteBits((bits >> 24) & 255, 8);

	if (bits & U_LONGENTITY)
		MSG_WriteBits(to->number, 10);
	else
		MSG_WriteBits(to->number, 8);

	if (bits & U_BEAM_STARTX)
		SV_WriteEntityCoord(to->origin[0]);
	if (bits & U_BEAM_STARTY)
		SV_WriteEntityCoord(to->origin[1]);
	if (bits & U_BEAM_STARTZ)
		SV_WriteEntityCoord(to->origin[2]);
	if (bits & U_BEAM_ENDX)
		SV_WriteEntityCoord(to->angles[0]);
	if (bits & U_BEAM_ENDY)
		SV_WriteEntityCoord(to->angles[1]);
	if (bits & U_BEAM_ENDZ)
		SV_WriteEntityCoord(to->angles[2]);

	if (bits & U_BEAM_ENTS)
	{
		MSG_WriteBits(to->sequence, 16);
		MSG_WriteBits(to->skin, 16);
	}

	if (bits & U_BEAM_TYPE)
		MSG_WriteBits(to->rendermode, 8);

	if (bits & U_BEAM_MODEL)
		MSG_WriteBits(to->modelindex, 16);

	if (bits & U_BEAM_WIDTH)
		MSG_WriteBits((int)to->scale, 8);

	if (bits & U_BEAM_NOISE)
		MSG_WriteBits(to->body, 8);

	if (bits & U_BEAM_RENDER)
	{
		MSG_WriteBits(to->rendercolor.r, 8);
		MSG_WriteBits(to->rendercolor.g, 8);
		MSG_WriteBits(to->rendercolor.b, 8);
		MSG_WriteBits(to->renderfx, 8);
	}

	if (bits & U_BEAM_BRIGHTNESS)
		MSG_WriteBits(to->renderamt, 8);

	if (bits & U_BEAM_FRAME)
		MSG_WriteBits((int)to->frame, 8);

	if (bits & U_BEAM_SCROLL)
		MSG_WriteBits((int)to->animtime, 8);
}

/*
==================
SV_WriteDelta

Writes part of a packetentities message.
Can delta from either a baseline or a previous packet_entity
==================
*/
void SV_WriteDelta( const entity_state_t* from, const entity_state_t* to, sizebuf_t* msg, qboolean force )
{
	int     bits, bboxbits;
	int		i;
	float   miss;

	if (to->entityType != ENTITY_NORMAL)
	{
		SV_WriteCustomEntityDeltaToClient(from, to, msg, force);
		return;
	}

// send an update
	bits = 0;
	bboxbits = 0;

	for (i = 0; i < 3; i++)
	{
		miss = to->origin[i] - from->origin[i];
		if (miss < -0.1f || miss > 0.1f)
			bits |= (U_ORIGIN1 << i);
	}

	if (to->angles[0] != from->angles[0])
		bits |= U_ANGLE1;

	if (to->angles[1] != from->angles[1])
		bits |= U_ANGLE2;

	if (to->angles[2] != from->angles[2])
		bits |= U_ANGLE3;

	if (to->movetype != from->movetype)
		bits |= U_MOVETYPE;

	if (to->colormap != from->colormap)
		bits |= U_COLORMAP;

	if (to->skin != from->skin || to->solid != from->solid)
		bits |= U_CONTENTS;

	if (to->frame != from->frame)
		bits |= U_FRAME;

	if (to->scale != from->scale)
		bits |= U_SCALE;

	if (to->effects != from->effects)
		bits |= U_EFFECTS;

	if (to->modelindex != from->modelindex)
		bits |= U_MODELINDEX;

	if (to->animtime != from->animtime || to->sequence != from->sequence)
		bits |= U_SEQUENCE;

	if (to->framerate != from->framerate)
		bits |= U_FRAMERATE;

	if (to->body != from->body)
		bits |= U_BODY;

	if (to->controller[0] != from->controller[0])
		bits |= U_CONTROLLER1;
	if (to->controller[1] != from->controller[1])
		bits |= U_CONTROLLER2;
	if (to->controller[2] != from->controller[2])
		bits |= U_CONTROLLER3;
	if (to->controller[3] != from->controller[3])
		bits |= U_CONTROLLER4;

	if (to->blending[0] != from->blending[0])
		bits |= U_BLENDING1;
	if (to->blending[1] != from->blending[1])
		bits |= U_BLENDING2;

	if (to->rendermode != from->rendermode ||
		to->renderamt != from->renderamt ||
		to->renderfx != from->renderfx ||
		to->rendercolor.r != from->rendercolor.r ||
		to->rendercolor.g != from->rendercolor.g ||
		to->rendercolor.b != from->rendercolor.b)
	{
		bits |= U_RENDER;
	}

	if (to->animtime != 0 && to->velocity[0] == 0 && to->velocity[1] == 0 && to->velocity[2] == 0)
		bits |= U_MONSTERMOVE;

	for (i = 0; i < 3; i++)
	{
		miss = to->mins[i] - from->mins[i];
		if (miss < -0.1f || miss > 0.1f)
			bboxbits |= (U_BBOXMINS1 << i);

		miss = to->maxs[i] - from->maxs[i];
		if (miss < -0.1f || miss > 0.1f)
			bboxbits |= (U_BBOXMAXS1 << i);
	}

	if (to->aiment != from->aiment)
		bboxbits |= U_AIMENT;

	if (to->weaponmodel != from->weaponmodel)
		bboxbits |= U_WEAPONMODEL;

	if (to->movetype == MOVETYPE_FOLLOW && to->aiment)
		bits &= ~(U_ORIGIN1 | U_ORIGIN2 | U_ORIGIN3);
	else if (to->aiment != from->aiment)
		bits |= (U_ORIGIN1 | U_ORIGIN2 | U_ORIGIN3);

	if (to->number > 255)
		bits |= U_LONGENTITY;

	if (bits > 0xFF)
		bits |= U_MOREBITS;
	if (bits > 0xFFFF)
		bits |= U_EVENMOREBITS;
	if (bits > 0xFFFFFF)
		bits |= U_YETMOREBITS;

	if (bboxbits)
		bits |= (U_YETMOREBITS | U_EVENMOREBITS | U_MOREBITS | U_BBOXBITS);

	//
	// write the message
	//
	if (!to->number)
		Sys_Error("Unset entity number");

	if (!bits && !bboxbits && !force)
		return;		// nothing to send!

	MSG_WriteBits(bits & 255, 8);

	if (bits & U_MOREBITS)
		MSG_WriteBits((bits >> 8) & 255, 8);
	if (bits & U_EVENMOREBITS)
		MSG_WriteBits((bits >> 16) & 255, 8);
	if (bits & U_YETMOREBITS)
		MSG_WriteBits((bits >> 24) & 255, 8);

	if (bits & U_BBOXBITS)
		MSG_WriteBits(bboxbits, 8);

	if (bits & U_LONGENTITY)
		MSG_WriteBits(to->number, 10);
	else
		MSG_WriteBits(to->number, 8);

	if (bits & U_MODELINDEX)
		SV_WriteEntityModel(to->modelindex);
	if (bits & U_FRAME)
		MSG_WriteBits((int)to->frame, 8);
	if (bits & U_MOVETYPE)
		MSG_WriteBits(to->movetype, 4);
	if (bits & U_COLORMAP)
		MSG_WriteBits(to->colormap, 16);

	if (bits & U_CONTENTS)
	{
		MSG_WriteBits(to->skin, 10);
		MSG_WriteBits(to->solid, 3);
	}

	if (bits & U_SCALE)
		MSG_WriteBits((int)(to->scale * 256), 16);

	if (bits & U_EFFECTS)
		MSG_WriteBits(to->effects, 10);

	if (bits & U_ORIGIN1)
		SV_WriteEntityCoord(to->origin[0]);
	if (bits & U_ANGLE1)
		MSG_WriteBitAngle(to->angles[0], 11);
	if (bits & U_ORIGIN2)
		SV_WriteEntityCoord(to->origin[1]);
	if (bits & U_ANGLE2)
		MSG_WriteBitAngle(to->angles[1], 13);
	if (bits & U_ORIGIN3)
		SV_WriteEntityCoord(to->origin[2]);
	if (bits & U_ANGLE3)
		MSG_WriteBitAngle(to->angles[2], 11);

	if (bits & U_SEQUENCE)
	{
		MSG_WriteBits(to->sequence, 8);
		MSG_WriteBits((int)(to->animtime * 100), 8);
	}

	if (bits & U_FRAMERATE)
		MSG_WriteSignedBits((signed char)(int)(to->framerate * 16), 8);

	if (bits & U_CONTROLLER1)
		MSG_WriteBits(to->controller[0], 8);
	if (bits & U_CONTROLLER2)
		MSG_WriteBits(to->controller[1], 8);
	if (bits & U_CONTROLLER3)
		MSG_WriteBits(to->controller[2], 8);
	if (bits & U_CONTROLLER4)
		MSG_WriteBits(to->controller[3], 8);

	if (bits & U_BLENDING1)
		MSG_WriteBits(to->blending[0], 8);
	if (bits & U_BLENDING2)
		MSG_WriteBits(to->blending[1], 8);

	if (bits & U_BODY)
		MSG_WriteBits(to->body, 10);

	if (bits & U_RENDER)
	{
		MSG_WriteBits(to->rendermode, 8);
		MSG_WriteBits(to->renderamt, 8);
		MSG_WriteBits(to->rendercolor.r, 8);
		MSG_WriteBits(to->rendercolor.g, 8);
		MSG_WriteBits(to->rendercolor.b, 8);
		MSG_WriteBits(to->renderfx, 8);
	}

	if (bboxbits & U_BBOXMINS1)
		SV_WriteEntityCoord(to->mins[0]);
	if (bboxbits & U_BBOXMINS2)
		SV_WriteEntityCoord(to->mins[1]);
	if (bboxbits & U_BBOXMINS3)
		SV_WriteEntityCoord(to->mins[2]);
	if (bboxbits & U_BBOXMAXS1)
		SV_WriteEntityCoord(to->maxs[0]);
	if (bboxbits & U_BBOXMAXS2)
		SV_WriteEntityCoord(to->maxs[1]);
	if (bboxbits & U_BBOXMAXS3)
		SV_WriteEntityCoord(to->maxs[2]);

	if (bboxbits & U_AIMENT)
		MSG_WriteBits(to->aiment, 10);
	if (bboxbits & U_WEAPONMODEL)
		SV_WriteEntityModel(to->weaponmodel);
}

/*
=============
SV_CreatePacketEntities

Writes a delta update of a packet_entities_t to the message.
=============
*/
void SV_CreatePacketEntities( int type, client_t* client, const packet_entities_t* to, sizebuf_t* msg )
{
	edict_t* ent;
	int         newnum;
	int         newindex;

	MSG_WriteByte(msg, svc_packetentities);
	MSG_WriteShort(msg, to->num_entities);

	MSG_StartBitWriting(msg);

	for (newindex = 0; newindex < to->num_entities; newindex++)
	{
		newnum = to->entities[newindex].number;
		ent = EDICT_NUM(newnum);
//Con_Printf("baseline %i\n", newnum);
		SV_WriteDelta(&ent->baseline, &to->entities[newindex], msg, TRUE);
	}

	MSG_WriteBits(0, 32);	// end of packetentities

	MSG_EndBitWriting(msg);
}

/*
=============
SV_EmitPacketEntities

Writes a delta update of a packet_entities_t to the message.
=============
*/
void SV_EmitPacketEntities( client_t* client, const packet_entities_t* to, sizebuf_t* msg )
{
	SV_CreatePacketEntities(0, client, to, msg);
}

/*
=============
SV_ShouldUpdatePing
=============
*/
qboolean SV_ShouldUpdatePing( int index )
{
	if (svs.maxclientslimit == 1)
		return (host_framecount % 30) == 0;

	return index == host_framecount % svs.maxclientslimit;
}

/*
=============
SV_WritePlayersToClient

=============
*/
void SV_WritePlayersToClient( client_t* client, const byte* pvs, sizebuf_t* msg )
{
	int			i, j;
	int			playernum;
	client_t* cl;
	edict_t* ent, * clent;
	int			msec;
	usercmd_t	cmd, nullcmd;
	int			pflags;
	int			flags;
	int			loss;
	qboolean	visible, sendping;

	clent = client->edict;

	for (j = 0, cl = svs.clients; j < svs.maxclients; j++, cl++)
	{
		if (!cl->spawned && !cl->active)
			continue;

		ent = cl->edict;

		visible = TRUE;
		sendping = SV_ShouldUpdatePing(j);

		// ZOID visibility tracking
		if (ent != clent &&
			!(client->spec_track && client->spec_track - 1 == j))
		{
			if (cl->spectator)
			{
				visible = FALSE;
			}
			else if (ent->leafnums)
			{
				// ignore if not touching a PV leaf
				for (i = 0; i < ent->num_leafs; i++)
					if (pvs[ent->leafnums[i] >> 3] & (1 << (ent->leafnums[i] & 7)))
						break;
				if (i == ent->num_leafs)
					visible = FALSE;		// not visible
			}
		}

		if (!visible && !sendping)
			continue;

		pflags = PF_MSEC | PF_COMMAND;

		if (ent->v.modelindex != sv_playermodel)
		{
			if (ent->v.modelindex < 256)
				pflags |= PF_MODEL;
			else
				pflags |= PF_LONGMODEL;
		}
		if (ent->v.velocity[0] || ent->v.velocity[1])
			pflags |= PF_VELOCITYXY;
		if (ent->v.velocity[2])
			pflags |= PF_VELOCITYZ;
		if (ent->v.effects)
			pflags |= PF_EFFECTS;
		if (ent->v.skin)
			pflags |= PF_SKINNUM;
		if (ent->v.health <= 0)
			pflags |= PF_DEAD;

		if (ent->v.weaponmodel)
			pflags |= PF_LONGWEAPON;
		if (ent->v.movetype != MOVETYPE_WALK)
			pflags |= PF_MOVETYPE;
		if (ent->v.sequence || ent->v.animtime)
			pflags |= PF_SEQUENCE;
		if (ent->v.gaitsequence)
			pflags |= PF_GAITSEQUENCE;

		if (ent->v.rendermode ||
			ent->v.renderamt ||
			ent->v.renderfx ||
			ent->v.rendercolor[0] ||
			ent->v.rendercolor[1] ||
			ent->v.rendercolor[2])
		{
			pflags |= PF_RENDER;
		}

		if (ent->v.framerate != 1.0f)
			pflags |= PF_FRAMERATE;

		if (ent->v.body)
			pflags |= PF_BODY;

		for (i = 0; i < 4; i++)
		{
			if (ent->v.controller[i])
				pflags |= PF_CONTROLLER1 << i;
		}

		for (i = 0; i < 2; i++)
		{
			if (ent->v.blending[i])
				pflags |= PF_BLENDING1 << i;
		}

		if (ent->v.clbasevelocity[0] != 0 || ent->v.clbasevelocity[1] != 0 || ent->v.clbasevelocity[2] != 0)
			pflags |= PF_BASEVELOCITY;

		if (ent->v.friction != 1.0f)
			pflags |= PF_FRICTION;

		if (cl->spectator)
		{	// only sent origin and velocity to spectators
			pflags &= PF_VELOCITYXY | PF_VELOCITYZ;
		}

		if (ent == clent)
		{	// don't send a lot of data on personal entity
			pflags &= ~PF_MSEC;

			if (sv.active && cls[0].state == ca_active &&
				client->netchan.remote_address.type == NA_LOOPBACK && !fakelag.value)
				pflags |= PF_VELOCITYXY | PF_VELOCITYZ;
		}

		if (sendping)
		{
			if (visible)
				pflags |= PF_PING;
			else
				pflags = PF_PING;
		}

		flags = 0;
		if (ent->v.flags & FL_ONTRAIN)
			flags |= PFL_ONTRAIN;
		if (ent->v.flags & FL_DUCKING)
			flags |= PFL_DUCKING;
		if (ent->v.flags & FL_FROZEN)
			flags |= PFL_FROZEN;
		if (ent->v.flags & FL_SPECTATOR)
			flags |= PFL_SPECTATOR;
		if (ent->v.flags & FL_WATERJUMP)
			flags |= PFL_WATERJUMP;

		MSG_WriteByte(msg, svc_playerinfo);

		if (pflags > 0xFF)
			pflags |= PF_MOREBITS;
		if (pflags > 0xFFFF)
			pflags |= PF_EVENMOREBITS;
		if (pflags > 0xFFFFFF)
			pflags |= PF_YETMOREBITS;

		MSG_WriteByte(msg, pflags & 255);

		if (pflags & PF_MOREBITS)
			MSG_WriteByte(msg, (pflags >> 8) & 255);
		if (pflags & PF_EVENMOREBITS)
			MSG_WriteByte(msg, (pflags >> 16) & 255);
		if (pflags & PF_YETMOREBITS)
			MSG_WriteByte(msg, (pflags >> 24) & 255);

		MSG_StartBitWriting(msg);

		playernum = j;
		if (cl->spectator)
			playernum |= PN_SPECTATOR;
		MSG_WriteBits(playernum, 6);
		MSG_WriteBits(flags, 5);

		for (i = 0; i < 3; i++)
			MSG_WriteSignedBits((int)(ent->v.origin[i] * 32), 18);

		MSG_WriteBits((int)ent->v.frame, 8);

		if (pflags & PF_COMMAND)
		{
			cmd = cl->lastcmd;

			if (ent->v.health <= 0)
			{	// don't show the corpse looking around...
				cmd.angles[0] = 0;
				cmd.angles[1] = ent->v.angles[1];
				cmd.angles[0] = 0;
			}

			cmd.buttons = 0;	// never send buttons
			cmd.impulse = 0;	// never send impulses

			memset(&nullcmd, 0, sizeof(nullcmd));
			MSG_WriteBitDeltaUsercmd(&cmd, &nullcmd);
		}

		if (pflags & PF_MSEC)
		{
			msec = 1000 * (sv.time - cl->localtime);
			if (msec > 255)
				msec = 255;
			MSG_WriteBits(msec, 8);
		}

		if (pflags & PF_VELOCITYXY)
		{
			MSG_WriteSignedBits((short)(int)(ent->v.velocity[0] * 8), 14);
			MSG_WriteSignedBits((short)(int)(ent->v.velocity[1] * 8), 14);
		}

		if (pflags & PF_VELOCITYZ)
			MSG_WriteSignedBits((short)(int)(ent->v.velocity[2] * 8), 14);

		if (pflags & PF_MODEL)
			MSG_WriteBits(ent->v.modelindex, 8);
		else if (pflags & PF_LONGMODEL)
			MSG_WriteBits(ent->v.modelindex, 10);

		if (pflags & PF_SKINNUM)
			MSG_WriteBits(ent->v.skin, 10);

		if (pflags & PF_EFFECTS)
			MSG_WriteBits(ent->v.effects, 10);

		if (pflags & PF_LONGWEAPON)
			MSG_WriteBits(SV_ModelIndex(gGlobalVariables.pStringBase + ent->v.weaponmodel), 10);
		else if (pflags & PF_WEAPONMODEL)
			MSG_WriteBits(SV_ModelIndex(gGlobalVariables.pStringBase + ent->v.weaponmodel), 8);

		if (pflags & PF_MOVETYPE)
			MSG_WriteBits(ent->v.movetype, 4);

		if (pflags & PF_SEQUENCE)
		{
			MSG_WriteBits(ent->v.sequence, 8);
			MSG_WriteBits((int)(ent->v.animtime * 100), 8);
		}

		if (pflags & PF_RENDER)
		{
			MSG_WriteBits(ent->v.rendermode, 8);
			MSG_WriteBits((int)ent->v.renderamt, 8);
			MSG_WriteBits((int)ent->v.rendercolor[0], 8);
			MSG_WriteBits((int)ent->v.rendercolor[1], 8);
			MSG_WriteBits((int)ent->v.rendercolor[2], 8);
			MSG_WriteBits(ent->v.renderfx, 8);
		}

		if (pflags & PF_FRAMERATE)
			MSG_WriteBits((int)(ent->v.framerate * 16), 8);

		if (pflags & PF_BODY)
			MSG_WriteBits(ent->v.body, 8);

		if (pflags & PF_CONTROLLER1)
			MSG_WriteBits(ent->v.controller[0], 8);
		if (pflags & PF_CONTROLLER2)
			MSG_WriteBits(ent->v.controller[1], 8);
		if (pflags & PF_CONTROLLER3)
			MSG_WriteBits(ent->v.controller[2], 8);
		if (pflags & PF_CONTROLLER4)
			MSG_WriteBits(ent->v.controller[3], 8);

		if (pflags & PF_BLENDING1)
			MSG_WriteBits(ent->v.blending[0], 8);
		if (pflags & PF_BLENDING2)
			MSG_WriteBits(ent->v.blending[1], 8);

		if (pflags & PF_BASEVELOCITY)
		{
			SV_WriteEntityCoord(ent->v.clbasevelocity[0]);
			SV_WriteEntityCoord(ent->v.clbasevelocity[1]);
			SV_WriteEntityCoord(ent->v.clbasevelocity[2]);
		}

		if (pflags & PF_FRICTION)
			SV_WriteEntityCoord(ent->v.friction);

		if (pflags & PF_PING)
		{
			MSG_WriteBits(SV_CalcPing(cl), 12);

			loss = SV_CalcPacketLoss(cl);
			if (loss > 63)
				loss = 63;
			MSG_WriteBits(loss, 6);
		}

		if (pflags & PF_GAITSEQUENCE)
			MSG_WriteBits(ent->v.gaitsequence, 8);

		MSG_EndBitWriting(msg);
	}
}

int sv_packcount;

/*
==================
SV_AddToFullPack

state is the server maintained copy of the state info that is transmitted to the client
e and ent are the entity that is being added to the update
pSet is either the PAS or PVS that we previous set up.  We can use it to ask the engine to filter the entity against the PAS or PVS.
==================
*/
void SV_AddToFullPack( full_packet_entities_t* pack, int first, const byte* pSet )
{
	int					i, e;
	edict_t* ent;
	entity_state_t* state;

	if (!sv_packcount)
		Cvar_RegisterVariable(&expose_problem_entities);
	sv_packcount++;

	for (e = first; e < sv.num_edicts; e++)
	{
		ent = &sv.edicts[e];

		// don't send if flagged for NODRAW
		if (ent->v.effects == EF_NODRAW)
			continue;

		// Ignore ents without valid / visible models
		if (!ent->v.modelindex || !gGlobalVariables.pStringBase[ent->v.model])
			continue;

		// If pSet is NULL, then the test will always succeed and the entity will be added to the update
		if (pSet)
		{
			if (ent->leafnums)
			{
				// ignore if not touching a PV leaf
				for (i = 0; i < ent->num_leafs; i++)
					if (pSet[ent->leafnums[i] >> 3] & (1 << (ent->leafnums[i] & 7)))
						break;
				if (i == ent->num_leafs)
					continue;		// not visible
			}
			else if (expose_problem_entities.value == 1)
			{
				if (!ent->num_leafs || ((sv_packcount / host_numclients) & 1))
					continue;
			}
			else
			{
				if (!CM_HeadnodeVisible(&sv.worldmodel->nodes[ent->firstleaf], pSet))
					continue;
			}
		}

		if (pack->num_entities >= MAX_PACKET_ENTITIES)
		{
			Con_DPrintf("Too many entities in visible packet list.\n");
			continue;
		}
		state = &pack->entities[pack->num_entities];
		pack->num_entities++;

		state->number = e;
		state->flags = 0;
		state->entityType = ENTITY_NORMAL;

		// flag custom entities
		if (ent->v.flags & FL_CUSTOMENTITY)
			state->entityType = ENTITY_BEAM;

		VectorCopy(ent->v.origin, state->origin);
		VectorCopy(ent->v.angles, state->angles);
		VectorCopy(ent->v.mins, state->mins);
		VectorCopy(ent->v.maxs, state->maxs);
		VectorCopy(ent->v.velocity, state->velocity);

		state->modelindex = ent->v.modelindex;
		state->frame = ent->v.frame;
		state->skin = ent->v.skin;
		state->colormap = ent->v.colormap;
		state->solid = ent->v.solid;
		state->effects = ent->v.effects;
		state->scale = ent->v.scale;
		state->movetype = ent->v.movetype;
		state->animtime = ent->v.animtime;
		state->sequence = ent->v.sequence;
		state->framerate = ent->v.framerate;
		state->body = ent->v.body;

		for (i = 0; i < 4; i++)
		{
			state->controller[i] = ent->v.controller[i];
		}

		for (i = 0; i < 2; i++)
		{
			state->blending[i] = ent->v.blending[i];
		}

		state->rendermode = ent->v.rendermode;
		state->renderamt = ent->v.renderamt;
		state->renderfx = ent->v.renderfx;
		state->rendercolor.r = (int)ent->v.rendercolor[0];
		state->rendercolor.g = (int)ent->v.rendercolor[1];
		state->rendercolor.b = (int)ent->v.rendercolor[2];

		if (ent->v.aiment)
			state->aiment = NUM_FOR_EDICT(ent->v.aiment);
		else
			state->aiment = 0;

		if (ent->v.weaponmodel)
			state->weaponmodel = SV_ModelIndex(gGlobalVariables.pStringBase + ent->v.weaponmodel);
		else
			state->weaponmodel = 0;
	}
}

/*
=============
SV_WriteEntitiesToClient

Encodes the current state of the world as
a svc_packetentities messages and
svc_playerinfo messages
=============
*/
void SV_WriteEntitiesToClient( client_t* client, sizebuf_t* msg )
{
	byte* pvs;
	vec3_t	org;
	packet_entities_t pack;
	edict_t* clent;
	full_packet_entities_t fullpack;

	// find the client's PVS
	if (client->pViewEntity)
		clent = client->pViewEntity;
	else
		clent = client->edict;
	VectorAdd(clent->v.origin, clent->v.view_ofs, org);
	pvs = SV_FatPVS(org);

	// send over the players in the PVS
	SV_WritePlayersToClient(client, pvs, msg);

	// put other visible entities into either a packet_entities or a nails message
	fullpack.num_entities = 0;
	SV_AddToFullPack(&fullpack, svs.maxclients + 1, pvs);

	pack.num_entities = fullpack.num_entities;
	pack.entities = fullpack.entities;

	SV_EmitPacketEntities(client, &pack, msg);
}

/*
=============
SV_CleanupEnts

=============
*/
void SV_CleanupEnts( void )
{
	int		e;
	edict_t* ent;

	for (e = 1; e < sv.num_edicts; e++)
	{
		ent = &sv.edicts[e];

		ent->v.effects &= ~EF_MUZZLEFLASH;
		ent->v.effects &= ~EF_NOINTERP;
	}
}

/*
==================
SV_WriteClientdataToMessage

==================
*/
void SV_WriteClientdataToMessage( client_t* client, sizebuf_t* msg )
{
	int		bits;
	int		i;
	edict_t* ent;

	ent = client->edict;

	// send the chokecount for r_netgraph
	if (client->chokecount)
	{
		MSG_WriteByte(msg, svc_choke);
		MSG_WriteByte(msg, client->chokecount);
		client->chokecount = 0;
	}

//
// send the current viewpos offset from the view entity
//
	SV_SetIdealPitch();		// how much to look up / down ideally

// a fixangle might get lost in a dropped packet.  Oh well.
	if (ent->v.fixangle)
	{
		if (ent->v.fixangle == 2)
		{
			MSG_WriteByte(msg, svc_addangle);
			MSG_WriteHiresAngle(msg, ent->v.avelocity[1]);
			ent->v.avelocity[1] = 0;
		}
		else
		{
			MSG_WriteByte(msg, svc_setangle);
			for (i = 0; i < 3; i++)
				MSG_WriteHiresAngle(msg, ent->v.angles[i]);
		}
		ent->v.fixangle = 0;
	}

	bits = 0;

	if (ent->v.view_ofs[2] != DEFAULT_VIEWHEIGHT)
		bits |= SU_VIEWHEIGHT;

	if (ent->v.idealpitch)
		bits |= SU_IDEALPITCH;

	if (ent->v.weapons)
		bits |= SU_WEAPONS;

	if (ent->v.flags & FL_ONGROUND)
		bits |= SU_ONGROUND;

	if (ent->v.waterlevel >= 2)
		bits |= SU_INWATER;

	if (ent->v.waterlevel >= 3)
		bits |= SU_FULLYINWATER;

	if (ent->v.viewmodel)
		bits |= SU_ITEMS;

	for (i = 0; i < 3; i++)
	{
		if (ent->v.punchangle[i])
			bits |= (SU_PUNCH1 << i);
		if (ent->v.velocity[i])
			bits |= (SU_VELOCITY1 << i);
	}

// send the data

	MSG_WriteByte(msg, svc_clientdata);
	MSG_WriteShort(msg, bits);

	if (bits & SU_VIEWHEIGHT)
		MSG_WriteChar(msg, (int)ent->v.view_ofs[2]);

	if (bits & SU_IDEALPITCH)
		MSG_WriteChar(msg, (int)ent->v.idealpitch);

	for (i = 0; i < 3; i++)
	{
		if (bits & (SU_PUNCH1 << i))
			MSG_WriteHiresAngle(msg, ent->v.punchangle[i]);
		if (bits & (SU_VELOCITY1 << i))
			MSG_WriteChar(msg, (int)(ent->v.velocity[i] / 16));
	}

	if (bits & SU_WEAPONS)
		MSG_WriteLong(msg, ent->v.weapons);

	if (bits & SU_ITEMS)
		MSG_WriteShort(msg, SV_ModelIndex(gGlobalVariables.pStringBase + ent->v.viewmodel));

	MSG_WriteShort(msg, (int)ent->v.health);
}

/*
==================
SV_ClearDatagram

==================
*/
void SV_ClearDatagram( void )
{
	SZ_Clear(&sv.datagram);
}

/*
==================
SV_PointLeafnum

==================
*/
int SV_PointLeafnum( const float* p )
{
	mleaf_t* pLeaf;

	pLeaf = Mod_PointInLeaf(p, sv.worldmodel);
	if (pLeaf)
		return pLeaf - sv.worldmodel->leafs;

	return 0;
}

/*
=======================
SV_SendClientDatagram
=======================
*/
qboolean SV_SendClientDatagram( client_t* client )
{
	byte		buf[MAX_SERVER_DATAGRAM];
	sizebuf_t	msg;

	msg.data = buf;
	msg.maxsize = sizeof(buf);
	msg.cursize = 0;
	msg.allowoverflow = TRUE;
	msg.overflowed = FALSE;

	MSG_WriteByte(&msg, svc_time);
	MSG_WriteFloat(&msg, sv.time);

// add the client specific data to the datagram
	SV_WriteClientdataToMessage(client, &msg);

	// send over all the objects that are in the PVS
	// this will include clients, a packetentities, and
	// possibly a nails update
	SV_WriteEntitiesToClient(client, &msg);

	// copy the accumulated multicast datagram
	// for this client out to the message
	if (client->datagram.overflowed)
		Con_Printf("WARNING: datagram overflowed for %s\n", client->name);
	else
		SZ_Write(&msg, client->datagram.data, client->datagram.cursize);
	SZ_Clear(&client->datagram);

	if (msg.overflowed)
	{
		Con_Printf("WARNING: msg overflowed for %s\n", client->name);
		SZ_Clear(&msg);
	}

// send the datagram
	Netchan_Transmit(&client->netchan, msg.cursize, buf, client->netchan.remote_address.socket);

	return TRUE;
}

/*
=======================
SV_UpdateToReliableMessages
=======================
*/
void SV_UpdateToReliableMessages( void )
{
	int			i, j;
	client_t* client;

// check for changes to be sent over the reliable streams to all clients
	for (i = 0, host_client = svs.clients; i < svs.maxclients; i++, host_client++)
	{
		if (!host_client->edict)
			continue;

		if (host_client->sendinfo && host_client->nextsendinfo <= realtime)
		{
			host_client->sendinfo = FALSE;
			host_client->nextsendinfo = realtime + 1.0f;
			SV_ExtractFromUserinfo(host_client);
			SV_FullClientUpdate(host_client, &sv.reliable_datagram);
		}

		if (!host_client->fakeclient && (host_client->active || host_client->connected) && sv_gpNewUserMsgs)
			SV_SendUserReg(&host_client->netchan.message);
	}

	// Link new user messages to the global messages chain
	SV_LinkNewUserMsgs();

	if (sv.datagram.overflowed)
	{
		Con_DPrintf("sv.datagram overflowed!\n");
		SZ_Clear(&sv.datagram);
	}

	// append the broadcast messages to each client messages
	for (j = 0, client = svs.clients; j < svs.maxclients; j++, client++)
	{
		if (!client->active || client->fakeclient)
			continue;

		SZ_Write(&client->netchan.message, sv.reliable_datagram.data, sv.reliable_datagram.cursize);
		SZ_Write(&client->datagram, sv.datagram.data, sv.datagram.cursize);
	}

	SZ_Clear(&sv.reliable_datagram);
	SZ_Clear(&sv.datagram);
}

/*
=======================
SV_SendClientMessages
=======================
*/
void SV_SendClientMessages( void )
{
	int			i;

// update frags, names, etc
	SV_UpdateToReliableMessages();

// build individual updates
	for (i = 0, host_client = svs.clients; i < svs.maxclients; i++, host_client++)
	{
		if (!host_client->active && !host_client->connected && !host_client->spawned)
			continue;

		if (host_client->fakeclient)
			continue;

		// only send messages if the client has sent one
		if (!host_client->send_message)
			continue;

		host_client->send_message = FALSE;

		if (host_client->active)
			SV_SendClientDatagram(host_client);
		else
			Netchan_Transmit(&host_client->netchan, 0, NULL, host_client->netchan.remote_address.socket);
	}

// clear muzzle flashes
	SV_CleanupEnts();
}

/*
=================
SV_ExtractFromUserinfo

Pull specific info from a newly changed userinfo string
into a more C friendly form.
=================
*/
void SV_ExtractFromUserinfo( client_t* cl )
{
	const char* val;
	char* p, * q;
	int		i;
	char	newname[80];

	// give entity dll a chance to look at the new userinfo
	gEntityInterface.pfnClientUserInfoChanged(cl->edict, cl->userinfo);

	// name for C code
	val = Info_ValueForKey(cl->userinfo, "name");

	// trim user name
	strncpy(newname, val, sizeof(newname) - 1);
	newname[sizeof(newname) - 1] = 0;

	for (p = newname; *p == ' '; p++)
		;

	if (p != newname && *p)
	{
		for (q = newname; *p; *q++ = *p++)
			;
		*q = 0;
	}
	for (p = newname + strlen(newname) - 1; p > newname && *p == ' '; p--)
		;
	p[1] = 0;

	if (strcmp(val, newname))
	{
		Info_SetValueForKey(cl->userinfo, "name", newname, MAX_INFO_STRING);
		val = Info_ValueForKey(cl->userinfo, "name");
	}

	if (!val[0] || !Q_strcasecmp(val, "console"))
	{
		Info_SetValueForKey(cl->userinfo, "name", "unnamed", MAX_INFO_STRING);
		val = Info_ValueForKey(cl->userinfo, "name");
	}

	strncpy(cl->name, val, sizeof(cl->name) - 1);
	cl->name[sizeof(cl->name) - 1] = 0;

	// rate command
	val = Info_ValueForKey(cl->userinfo, "rate");
	if (strlen(val))
	{
		i = Q_atoi(val);
		if (i < 500)
			i = 500;
		else if (i > 10000)
			i = 10000;
		cl->netchan.rate = i;
	}

	val = Info_ValueForKey(cl->userinfo, "topcolor");
	if (strlen(val))
		cl->topcolor = Q_atoi(val);

	val = Info_ValueForKey(cl->userinfo, "bottomcolor");
	if (strlen(val))
		cl->bottomcolor = Q_atoi(val);
}

/*
==============================================================================

SERVER SPAWNING

==============================================================================
*/

/*
================
SV_ModelIndex

================
*/
int SV_ModelIndex( const char* name )
{
	int		i;

	if (!name || !name[0])
		return 0;

	for (i = 0; i < MAX_MODELS && sv.model_precache[i]; i++)
		if (!Q_strcasecmp(sv.model_precache[i], name))
			return i;
	if (i == MAX_MODELS || !sv.model_precache[i])
		Sys_Error("SV_ModelIndex: model %s not precached", name);
	return i;
}

/*
================
SV_CheckSignonBuffer

Moves to the next signon buffer if needed
================
*/
void SV_CheckSignonBuffer( void )
{
	if (sv.signon.cursize < sv.signon.maxsize - 100)
		return;

	if (sv.num_signon_buffers == MAX_SIGNON_BUFFERS - 1)
		Sys_Error("sv.num_signon_buffers == MAX_SIGNON_BUFFERS-1");

	sv.signon_sizes[sv.num_signon_buffers - 1] = sv.signon.cursize;
	sv.signon.data = sv.signon_buffers[sv.num_signon_buffers];
	sv.num_signon_buffers++;
	sv.signon.cursize = 0;
}

/*
================
SV_SendResourceListBlock_f

================
*/
void SV_SendResourceListBlock_f( void )
{
	int		n;
	int		savepos;

	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (!host_client->connected)
	{
		Con_Printf("resourcelist not valid -- already spawned\n");
		return;
	}

	// handle the case of a level changing while a client was connecting
	if (Q_atoi(Cmd_Argv(1)) != svs.spawncount)
	{
		Con_Printf("SV_SendResourceListBlock_f from different level\n");
		SV_New_f();
		return;
	}

	n = Q_atoi(Cmd_Argv(2));

	MSG_WriteByte(&host_client->netchan.message, svc_resourcelist);
	MSG_WriteShort(&host_client->netchan.message, sv.num_resources);
	MSG_WriteShort(&host_client->netchan.message, n);

	savepos = host_client->netchan.message.cursize;
	MSG_WriteShort(&host_client->netchan.message, 0);

	for (; n < sv.num_resources; n++)
	{
		if (host_client->netchan.message.cursize >= host_client->netchan.message.maxsize - 512)
			break;

		MSG_WriteByte(&host_client->netchan.message, sv.resources[n].type);
		MSG_WriteString(&host_client->netchan.message, sv.resources[n].szFileName);
		MSG_WriteShort(&host_client->netchan.message, sv.resources[n].nIndex);
		MSG_WriteByte(&host_client->netchan.message, sv.resources[n].ucFlags);
	}

	host_client->netchan.message.data[savepos] = n & 255;
	host_client->netchan.message.data[savepos + 1] = n >> 8;

	if (sv.num_resources > n)
	{
		MSG_WriteByte(&host_client->netchan.message, svc_stufftext);
		MSG_WriteString(&host_client->netchan.message, va("cmd resourcelist %i %i\n", svs.spawncount, n));
	}
}

/*
================
SV_AddResource

Adds a new resource to the server resource list
================
*/
void SV_AddResource( resourcetype_t type, const char* name, int size, byte flags, int index )
{
	resource_t*	r;

	r = &sv.resources[sv.num_resources];
	if (sv.num_resources >= MAX_RESOURCES)
		Sys_Error("Too many resources on server.");
	sv.num_resources++;

	r->type = type;
	strncpy(r->szFileName, name, sizeof(r->szFileName) - 1);
	r->szFileName[sizeof(r->szFileName) - 1] = 0;
	if (flags)
		r->ucFlags |= RES_FATALIFMISSING;
	r->nIndex = index;
}

/*
================
SV_CreateResourceList

Creates a common list of all server resources
================
*/
void SV_CreateResourceList( void )
{
	const char** s;
	int		ffirstsent = 0;
	int		i;

	sv.num_resources = 0;

	// Add sound files to svc_resourcelist
	i = 1;
	s = &sv.sound_precache[i];
	while (*s)
	{
		if (**s == CHAR_SENTENCE)
		{
			if (!ffirstsent)
			{
				ffirstsent = 1;
				SV_AddResource(t_sound, "!", 0, RES_FATALIFMISSING, i);
			}
		}
		else
		{
			SV_AddResource(t_sound, *s, 0, 0, i);
		}

		i++;
		s++;
	}

	// Add model files to svc_resourcelist
	i = 1;
	s = &sv.model_precache[i];
	while (*s)
	{
		SV_AddResource(t_model, *s, 0, RES_FATALIFMISSING, i);

		i++;
		s++;
	}

	// Add decals to svc_resourcelist
	for (i = 0; i < sv_decalnamecount; i++)
	{
		SV_AddResource(t_decal, sv_decalnames[i].name, Draw_DecalSize(i), 0, i);
	}

	// Add generic files to svc_resourcelist
	i = 1;
	s = &sv.generic_precache[i];
	while (*s)
	{
		SV_AddResource(t_generic, *s, 0, RES_FATALIFMISSING, i);

		i++;
		s++;
	}
}

/*
================
SV_CreateBaseline

================
*/
void SV_CreateBaseline( void )
{
	int			i;
	edict_t* svent;
	int			entnum;

	for (entnum = 0; entnum < sv.num_edicts; entnum++)
	{
	// get the current server version
		svent = &sv.edicts[entnum];
		if (svent->free)
			continue;
		if (entnum > svs.maxclients && !svent->v.modelindex)
			continue;

		svent->baseline.entityType = ENTITY_NORMAL;
		if (svent->v.flags & FL_CUSTOMENTITY)
			svent->baseline.entityType = ENTITY_BEAM;

	//
	// create entity baseline
	//
		VectorCopy(svent->v.origin, svent->baseline.origin);
		VectorCopy(svent->v.angles, svent->baseline.angles);
		VectorCopy(svent->v.mins, svent->baseline.mins);
		VectorCopy(svent->v.maxs, svent->baseline.maxs);
		svent->baseline.frame = svent->v.frame;
		svent->baseline.skin = svent->v.skin;
		svent->baseline.scale = svent->v.scale;
		svent->baseline.solid = svent->v.solid;
		if (entnum > 0 && entnum <= svs.maxclients)
		{
			svent->baseline.colormap = entnum;
		}
		else
		{
			svent->baseline.colormap = 0;
			svent->baseline.modelindex =
				SV_ModelIndex(gGlobalVariables.pStringBase + svent->v.model);
		}

		svent->baseline.rendermode = svent->v.rendermode;
		svent->baseline.renderamt = svent->v.renderamt;
		svent->baseline.rendercolor.r = svent->v.rendercolor[0];
		svent->baseline.rendercolor.g = svent->v.rendercolor[1];
		svent->baseline.rendercolor.b = svent->v.rendercolor[2];
		svent->baseline.renderfx = svent->v.renderfx;

		SV_CheckSignonBuffer();

	//
	// add to the message
	//
		MSG_WriteByte(&sv.signon, svc_spawnbaseline);
		MSG_WriteShort(&sv.signon, entnum);

		MSG_WriteByte(&sv.signon, svent->baseline.entityType);
		MSG_WriteShort(&sv.signon, svent->baseline.modelindex);
		MSG_WriteByte(&sv.signon, svent->baseline.sequence);
		MSG_WriteByte(&sv.signon, svent->baseline.frame);

		if (svent->baseline.entityType == ENTITY_NORMAL)
			MSG_WriteWord(&sv.signon, svent->baseline.scale * 256);
		else
			MSG_WriteByte(&sv.signon, svent->baseline.scale);

		MSG_WriteWord(&sv.signon, svent->baseline.colormap);
		MSG_WriteShort(&sv.signon, svent->baseline.skin);
		MSG_WriteByte(&sv.signon, svent->baseline.solid);

		for (i = 0; i < 3; i++)
		{
			MSG_WriteCoord(&sv.signon, svent->baseline.origin[i]);
			MSG_WriteFloat(&sv.signon, svent->baseline.angles[i]);
			MSG_WriteCoord(&sv.signon, svent->baseline.mins[i]);
			MSG_WriteCoord(&sv.signon, svent->baseline.maxs[i]);
		}

		MSG_WriteByte(&sv.signon, svent->v.rendermode);
		MSG_WriteByte(&sv.signon, svent->v.renderamt);
		MSG_WriteByte(&sv.signon, svent->v.rendercolor[0]);
		MSG_WriteByte(&sv.signon, svent->v.rendercolor[1]);
		MSG_WriteByte(&sv.signon, svent->v.rendercolor[2]);
		MSG_WriteByte(&sv.signon, svent->v.renderfx);

		svent->baseline.sequence = (byte)svent->baseline.sequence;
		svent->baseline.frame = (byte)(int)svent->baseline.frame;
		svent->baseline.solid = (byte)svent->baseline.solid;
	}
}

/*
=================
SV_Customization

=================
*/
void SV_Customization( client_t* pPlayer, resource_t* pResource, int bSkipPlayer )
{
}

/*
=================
SV_PropagateCustomizations

=================
*/
void SV_PropagateCustomizations( void )
{
}

/*
=================
SV_BroadcastCommand

Sends text to all active clients
=================
*/
void SV_BroadcastCommand( const char* fmt, ... )
{
	va_list		argptr;
	char		string[1024];
	byte		data[128];
	sizebuf_t	msg;
	int			i;
	client_t* cl;

	msg.data = data;
	msg.maxsize = sizeof(data);
	msg.cursize = 0;
	msg.allowoverflow = FALSE;
	msg.overflowed = FALSE;

	if (!sv.active)
		return;

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	if (strlen(string) > sizeof(data) - 2)
		return;

	MSG_WriteByte(&msg, svc_stufftext);
	MSG_WriteString(&msg, string);

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if ((!cl->active && !cl->connected && !cl->spawned) || cl->fakeclient)
			continue;

		SZ_Write(&cl->netchan.message, msg.data, msg.cursize);
	}
}

/*
================
SV_SendReconnect

Tell all the clients that the server is changing levels
================
*/
void SV_SendReconnect( void )
{
	SV_BroadcastCommand("reconnect\n");
}

/*
=================
SV_SaveSpawnparms

Grabs the current state of each client for saving across the
transition to another level
=================
*/
void SV_SaveSpawnparms( SAVERESTOREDATA* pSaveData )
{
	int		i;

	svs.serverflags = gGlobalVariables.serverflags;

	gEntityInterface.pfnParmsChangeLevel();

	for (i = 0, host_client = svs.clients; i < svs.maxclients; i++, host_client++)
	{
		if (!host_client->active && !host_client->connected)
			continue;

	// call the progs to get default spawn parms for the new client
		host_client->saveSize = pSaveData->size;
		pSaveData->currentIndex = NUM_FOR_EDICT(host_client->edict);
		gEntityInterface.pfnSave(host_client->edict, pSaveData);
	}
}

/*
================
SV_DisconnectPlayers
================
*/
void SV_DisconnectPlayers( void )
{
	client_t* client;
	int			i;

	for (i = 0, client = svs.clients; i < svs.maxclients; i++, client++)
	{
		if (!client->active && !client->spawned && !client->connected)
			continue;
		if (!client->edict || client->edict->free)
			continue;
		if (!client->edict->pvPrivateData)
		{
			Con_Printf("Skipping reconnect on %s, no pvPrivateData\n", client->name);
			continue;
		}

		if (client->spectator)
			gEntityInterface.pfnSpectatorDisconnect(client->edict);
		else
			gEntityInterface.pfnClientDisconnect(client->edict);
	}
}

/*
================
SV_ActivateServer

================
*/
void SV_ActivateServer( int runPhysics )
{
	int i;

	Cvar_Set("sv_newunit", "0");

	// Activate the DLL server code
	gEntityInterface.pfnServerActivate(sv.edicts, sv.num_edicts, svs.maxclients);

	// all setup is completed, any further precache statements are errors
	sv.state = ss_active;
	sv.active = TRUE;

	if (runPhysics)
	{
		host_frametime = 0.1f;
		SV_Physics();
	}
	else
	{
		host_frametime = 0.001f;
	}

	SV_Physics();

// create a baseline for more efficient communications
	SV_CreateBaseline();

	// update signon buffer size
	sv.signon_sizes[sv.num_signon_buffers - 1] = sv.signon.cursize;

	SV_CreateResourceList();

// send serverinfo to all connected clients
	for (i = 0, host_client = svs.clients; i < svs.maxclients; i++, host_client++)
	{
		if (host_client->active || host_client->connected)
		{
			if (svs.maxclients < 2)
				SV_SendServerinfo(host_client);

			// Send usermsgs
			if (sv_gpUserMsgs && !host_client->fakeclient)
			{
				UserMsg* pTemp = sv_gpNewUserMsgs;

				sv_gpNewUserMsgs = sv_gpUserMsgs;
				SV_SendUserReg(&host_client->netchan.message);
				sv_gpNewUserMsgs = pTemp;
			}
		}
	}

	// Tell what kind of server has been started.
	if (svs.maxclients > 1)
	{
		Con_DPrintf("%i player server started\n", svs.maxclients);
	}
	else
	{
		Con_DPrintf("Game started\n");
	}
}

/*
================
SV_SpawnServer

This is called at the start of each level
================
*/
int SV_SpawnServer( const char* server, const char* startspot )
{
	edict_t* ent;
	char		szDllName[MAX_QPATH];
	model_t* m;
	int			i, j, size;

//
// tell all connected clients that we are going to a new level
//
	if (sv.active && svs.maxclients > 1)
	{
		SV_SendReconnect();
		SV_DisconnectPlayers();
	}

	Log_Open();
	Log_Printf("Spawning server \"%s\"\n", server);
	Log_PrintServerVars();

	// init network stuff
	NET_Config(svs.maxclients > 1 ? TRUE : FALSE);

	// let's not have any servers with no name
	if (!host_name.string[0])
		Cvar_Set("hostname", "Half-Life");

	for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
		scr_centertime_off[i] = 0;

	if (startspot)
		Con_DPrintf("Spawn Server %s: [%s]\n", server, startspot);
	else
		Con_DPrintf("Spawn Server %s\n", server);

	// Any partially connected client will be restarted if the spawncount is not matched.
	// in "spawn" command
	gHostSpawnCount = ++svs.spawncount;

//
// make cvars consistant
//
	if (coop.value)
		Cvar_SetValue("deathmatch", 0);
	current_skill = (int)(skill.value + 0.5f);
	if (current_skill < 0)
		current_skill = 0;
	if (current_skill > 3)
		current_skill = 3;

	Cvar_SetValue("skill", (float)current_skill);

//
// set up the new server
//
	Host_ClearMemory(FALSE);

	memset(&sv, 0, sizeof(sv));

	strncpy(sv.name, server, sizeof(sv.name) - 1);
	if (startspot)
		strncpy(sv.startspot, startspot, sizeof(sv.startspot) - 1);

// load progs to get entity field count
	gGlobalVariables.pStringBase = gNullString;

	// Force normal player collisions for single player
	if (svs.maxclients == 1)
		Cvar_SetValue("sv_clienttrace", 1);

// allocate server memory
	sv.max_edicts = COM_EntsForPlayerSlots(svs.maxclients);

	SV_DeallocateDynamicData();
	SV_ReallocateDynamicData();

	// Assume no entities beyond world and client slots
	gGlobalVariables.maxEntities = sv.max_edicts;

	sv.edicts = (edict_t*)Hunk_AllocName(sizeof(edict_t) * sv.max_edicts, "edicts");

	sv.datagram.maxsize = sizeof(sv.datagram_buf);
	sv.datagram.cursize = 0;
	sv.datagram.data = sv.datagram_buf;

	sv.reliable_datagram.maxsize = sizeof(sv.reliable_datagram_buf);
	sv.reliable_datagram.cursize = 0;
	sv.reliable_datagram.data = sv.reliable_datagram_buf;

	sv.signon.maxsize = sizeof(sv.signon_buffers[0]);
	sv.signon.cursize = 0;
	sv.signon.data = sv.signon_buffers[0];
	sv.num_signon_buffers = 1;

	sv.multicast.maxsize = sizeof(sv.multicast_buf);
	sv.multicast.data = sv.multicast_buf;

// leave slots at start for clients only
	sv.num_edicts = svs.maxclients + 1;
	for (i = 0; i < svs.maxclients; i++)
	{
		ent = &sv.edicts[i + 1];
		svs.clients[i].edict = ent;
	}

	gGlobalVariables.maxClients = svs.maxclients;

	sv.state = ss_loading;
	sv.paused = FALSE;
	sv_canpause = TRUE;

	// Set initial time values.
	sv.time = 1.0;
	gGlobalVariables.time = 1.0;

	snprintf(sv.modelname, sizeof(sv.modelname), "maps/%s.bs2", server);
	sv.worldmodel = Mod_ForName(sv.modelname, FALSE);
	R_DecalInit();
	if (!sv.worldmodel)
	{
		Con_Printf("Couldn't spawn server %s\n", sv.modelname);
		sv.active = FALSE;
		return FALSE;
	}

	if (svs.maxclients > 1)
	{
		// Server map CRC check.
		CRC32_Init(&sv.worldmapCRC);
		if (!CRC_MapFile(&sv.worldmapCRC, sv.modelname))
		{
			Con_Printf("Couldn't CRC server map:  %s\n", sv.modelname);
			sv.active = FALSE;
			return FALSE;
		}

		// DLL CRC check.
		strcpy(szDllName, "cl_dlls/client.dll");
		CRC32_Init(&sv.clientSideDllCRC);
		if (!CRC_File(&sv.clientSideDllCRC, szDllName))
		{
			Con_Printf("Couldn't CRC client side dll:  %s\n", szDllName);
			sv.active = FALSE;
			return FALSE;
		}
	}
	else
	{
		sv.worldmapCRC = 0;
		sv.clientSideDllCRC = 0;
	}

	sv.models[1] = sv.worldmodel;

//
// clear world interaction links
//
	SV_ClearWorld();

	sv.sound_precache[0] = gGlobalVariables.pStringBase;
	sv.generic_precache[0] = gGlobalVariables.pStringBase;

	sv.model_precache[0] = gGlobalVariables.pStringBase;
	sv.model_precache[1] = sv.modelname;
	for (i = 1; i < sv.worldmodel->numsubmodels; i++)
	{
		sv.model_precache[1 + i] = localmodels[i];
		sv.models[i + 1] = Mod_ForName(localmodels[i], FALSE);
	}

	size = 0;
	GL_ClearLightmapBlocks();
	for (j = 1; j < MAX_MODELS; j++)
	{
		m = sv.models[j];
		if (!m)
			break;
		if (m->name[0] == '*')
			continue;
		for (i = 0; i < m->numsurfaces; i++)
		{
			GL_AllocSurfaceLightmap(m->surfaces + i);
			if (!(m->surfaces[i].flags & (SURF_DRAWTURB | SURF_DONTWARP)))
				size += GL_SurfaceDisplayListSize(m->surfaces[i].numedges);
		}
	}
	GL_AllocLightmaps();
	GL_AllocSurfaceDisplayLists(size);

	ExtraPrecache_PrecacheModels(server);

//
// load the rest of the entities
//
	ent = sv.edicts;
	memset(&ent->v, 0, sizeof(entvars_t));
	ent->free = FALSE;
	ent->v.model = sv.worldmodel->name - gGlobalVariables.pStringBase;
	ent->v.modelindex = 1;		// world model
	ent->v.solid = SOLID_BSP;
	ent->v.movetype = MOVETYPE_PUSH;

	gGlobalVariables.coop = 0;
	gGlobalVariables.deathmatch = 0;
	if (coop.value)
		gGlobalVariables.coop = coop.value;
	else
		gGlobalVariables.deathmatch = deathmatch.value;

	gGlobalVariables.mapname = sv.name - gGlobalVariables.pStringBase;
	gGlobalVariables.startspot = sv.startspot - gGlobalVariables.pStringBase;

// serverflags are for cross level information (sigils)
	gGlobalVariables.serverflags = svs.serverflags;

	allow_cheats = sv_cheats.value;

	SV_SetMoveVars();

	return TRUE;
}

/*
===============
SV_LoadEntities
===============
*/
void SV_LoadEntities( void )
{
	ED_LoadFromFile(sv.worldmodel->entities);
}

/*
================
SV_ClearEntities

Clears all entities
================
*/
void SV_ClearEntities( void )
{
	int i;

	for (i = 0; i < sv.num_edicts; i++)
	{
		edict_t* pEdict = &sv.edicts[i];

		if (pEdict->free)
			continue;

		ReleaseEntityDLLFields(pEdict);
	}
}

/*
=================
PF_RegUserMsg

Registers a user message
=================
*/
int PF_RegUserMsg( const char* pszName, int iSize )
{
	UserMsg* pUserMsgs;
	UserMsg* pNewMsg;
	int iFound = 0;

	if (sv_nextusermsg >= MAX_USERMSGS)
		return 0;
	if (!pszName)
		return 0;
	if (strlen(pszName) > MAX_USER_MSG_NAME - 1)
		return 0;
	if (iSize > MAX_USER_MSG_DATA)
		return 0;

	pUserMsgs = sv_gpUserMsgs;
	while (pUserMsgs)
	{
		if (!strcmp(pszName, pUserMsgs->szName))
		{
			iFound = 1;
			break;
		}
		pUserMsgs = pUserMsgs->next;
	}

	if (!iFound)
	{
		pUserMsgs = sv_gpNewUserMsgs;
		while (pUserMsgs)
		{
			if (!strcmp(pszName, pUserMsgs->szName))
			{
				iFound = 1;
				break;
			}
			pUserMsgs = pUserMsgs->next;
		}
	}

	if (iFound)
		return pUserMsgs->iMsg;

	pNewMsg = (UserMsg*)malloc(sizeof(UserMsg));
	if (!pNewMsg)
		return 0;

	pNewMsg->iSize = iSize;
	pNewMsg->iMsg = sv_nextusermsg;
	sv_nextusermsg++;

	strcpy(pNewMsg->szName, pszName);

	pNewMsg->next = sv_gpNewUserMsgs;
	sv_gpNewUserMsgs = pNewMsg;
	return pNewMsg->iMsg;
}

/*
==================
SV_SendUserReg

==================
*/
void SV_SendUserReg( sizebuf_t* sb )
{
	UserMsg* pMsg;

	pMsg = sv_gpNewUserMsgs;
	while (pMsg)
	{
		MSG_WriteByte(sb, svc_newusermsg);
		MSG_WriteByte(sb, pMsg->iMsg);
		MSG_WriteByte(sb, pMsg->iSize);
		MSG_WriteLong(sb, *(int*)(pMsg->szName + 0));
		MSG_WriteLong(sb, *(int*)(pMsg->szName + 4));
		MSG_WriteLong(sb, *(int*)(pMsg->szName + 8));
		MSG_WriteLong(sb, (int)pMsg->next);
		pMsg = pMsg->next;
	}
}

/*
==================
SV_LinkNewUserMsgs

Link new user messages to the global messages chain
==================
*/
void SV_LinkNewUserMsgs( void )
{
	if (sv_gpNewUserMsgs)
	{
		if (sv_gpUserMsgs)
		{
			UserMsg* pMsg = sv_gpUserMsgs;

			while (pMsg->next)
			{
				pMsg = pMsg->next;
			}
			pMsg->next = sv_gpNewUserMsgs;
		}
		else
		{
			sv_gpUserMsgs = sv_gpNewUserMsgs;
		}
		sv_gpNewUserMsgs = NULL;
	}
}

/*
==================
SV_Logos_f

==================
*/
void SV_Logos_f( void )
{
	Con_Printf("Server Rep. of Player Logos ===\n");
	Con_Printf("==========================\n");
}

/*
===============
SV_Init
===============
*/
void SV_Init( void )
{
	int i;
	client_t* client;

	Cmd_AddCommand("logaddress", SV_SetLogAddress_f);
	Cmd_AddCommand("log", SV_ServerLog_f);
	Cmd_AddCommand("serverinfo", SV_Serverinfo_f);
	Cmd_AddCommand("localinfo", SV_Localinfo_f);
	Cmd_AddCommand("leafdatatrace", SV_LeafDataTrace_f);
	Cmd_AddCommand("showinfo", SV_ShowServerinfo_f);
	Cmd_AddCommand("user", SV_User_f);
	Cmd_AddCommand("users", SV_Users_f);

	Cvar_RegisterVariable(&sv_logrelay);
	Cvar_RegisterVariable(&sv_smartdelta);
	Cvar_RegisterVariable(&sv_lan);
	Cvar_RegisterVariable(&sv_password);
	Cvar_RegisterVariable(&sv_idealpitchscale);
	Cvar_RegisterVariable(&sv_aim);
	Cvar_RegisterVariable(&sv_language);
	Cvar_RegisterVariable(&violence_hblood);
	Cvar_RegisterVariable(&violence_ablood);
	Cvar_RegisterVariable(&violence_hgibs);
	Cvar_RegisterVariable(&violence_agibs);
	Cvar_RegisterVariable(&sv_newunit);
	Cvar_RegisterVariable(&sv_gravity);
	Cvar_RegisterVariable(&sv_friction);
	Cvar_RegisterVariable(&edgefriction);
	Cvar_RegisterVariable(&sv_stopspeed);
	Cvar_RegisterVariable(&sv_maxspeed);
	Cvar_RegisterVariable(&sv_accelerate);
	Cvar_RegisterVariable(&sv_stepsize);
	Cvar_RegisterVariable(&sv_clipmode);
	Cvar_RegisterVariable(&sv_bounce);
	Cvar_RegisterVariable(&sv_airmove);
	Cvar_RegisterVariable(&sv_airaccelerate);
	Cvar_RegisterVariable(&sv_wateraccelerate);
	Cvar_RegisterVariable(&sv_waterfriction);
	Cvar_RegisterVariable(&sv_cjump_style_1);
	Cvar_RegisterVariable(&sv_cjump_style_2);
	Cvar_RegisterVariable(&sv_crouch_toggle[0]);
	Cvar_RegisterVariable(&sv_crouch_toggle[1]);
	Cvar_RegisterVariable(&sv_challengetime);
	Cvar_RegisterVariable(&sv_timeout);
	Cvar_RegisterVariable(&sv_clienttrace);
	Cvar_RegisterVariable(&sv_zmax);
	Cvar_RegisterVariable(&sv_wateramp);
	Cvar_RegisterVariable(&sv_skyname);
	Cvar_RegisterVariable(&sv_maxvelocity);
	Cvar_RegisterVariable(&showtriggers);
	Cvar_RegisterVariable(&sv_cheats);
	Cvar_RegisterVariable(&sv_spectator_password);
	Cvar_RegisterVariable(&sv_maxspectators);
	Cvar_RegisterVariable(&sv_spectalk);
	Cvar_RegisterVariable(&sv_spectatormaxspeed);
	Cvar_RegisterVariable(&sv_netsize);
	Cvar_RegisterVariable(&sv_showcmd);
	Cvar_RegisterVariable(&pm_pushfix);
	Cvar_RegisterVariable(&sv_upload_maxsize);
	Cvar_RegisterVariable(&sv_allowdownload);
	Cvar_RegisterVariable(&sv_allowupload);
	Cvar_RegisterVariable(&sv_minrate);
	Cvar_RegisterVariable(&sv_maxrate);
	Cvar_RegisterVariable(&cheat_slowmo);
	Cvar_RegisterVariable(&cheat_infammo);
	Cvar_RegisterVariable(&cheat_notarget);
	Cvar_RegisterVariable(&cheat_godmode);
	Cvar_RegisterVariable(&cheat_gravity);
	Cvar_RegisterVariable(&cheat_slavemode);
	Cvar_RegisterVariable(&intf_playerdead);

	Pmove_Init();

	for (i = 0; i < MAX_MODELS; i++)
	{
		sprintf(localmodels[i], "*%i", i);
	}

	for (i = 0; i < svs.maxclientslimit; i++)
	{
		client = &svs.clients[i];
		memset(client, 0, sizeof(client_t));

		client->resourcesonhand.pPrev = &client->resourcesonhand;
		client->resourcesonhand.pNext = &client->resourcesonhand;
		client->resourcesneeded.pPrev = &client->resourcesneeded;
		client->resourcesneeded.pNext = &client->resourcesneeded;
	}
}
