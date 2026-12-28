#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "eiface.h"
#include "host.h"
#include "host_cmd.h"
#include "client.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "crc.h"
#include "cvar.h"
#include "decal.h"
#include "info.h"
#include "keys.h"
#include "mathlib.h"
#include "pr_cmds.h"
#include "render.h"
#include "screen.h"
#include "server.h"
#include "sound.h"
#include "sv_log.h"
#include "sys.h"
#include "ui.h"
#include "view.h"
#include "world.h"
#include "zone.h"
#include "../Gbx/CDRead.h"
#include "../Gbx/GameSave.h"
#include "../Gbx/HL1Compress.h"
#include "../Gbx/HLPak.h"
#include "../Gbx/Kernel.h"
#include "../Gbx/MemFileSystem.h"
#include "../Gbx/MethodPointerTable.h"
#include "../Gbx/Pad.h"
#include "../Gbx/PauseMenu.h"
#include "../Gbx/Jade/Memory.h"

#define SAVEFILE_HEADER		(('V'<<24)+('L'<<16)+('A'<<8)+'V')		// little-endian "VALV"
#define SAVEGAME_HEADER		(('V'<<24)+('A'<<16)+('S'<<8)+'J')		// little-endian "JSAV"
#define SAVEGAME_VERSION	0x0071									// Version 0.71

#define SAVEGAME_UNZIP_NAME	"UnzipTmp.sdj"

typedef struct
{
	char	mapName[32];
	char	comment[80];
	int		mapCount;
} GAME_HEADER;

typedef struct
{
	int		saveId;
	int		version;
	int		skillLevel;
	int		entityCount;
	int		connectionCount;
	int		lightStyleCount;
	float	time;
	char	mapName[32];
	char	skyName[32];
	int		skyColor_r;
	int		skyColor_g;
	int		skyColor_b;
	float	skyVec_x;
	float	skyVec_y;
	float	skyVec_z;
} SAVE_HEADER;

typedef struct
{
	int		index;
	char	style[MAX_LIGHTSTYLES];
} SAVELIGHTSTYLE;

// Game Desription
TYPEDESCRIPTION gGameHeaderDescription[] =
{
	DEFINE_FIELD(GAME_HEADER, mapCount, FIELD_INTEGER),
	DEFINE_ARRAY(GAME_HEADER, mapName, FIELD_CHARACTER, 32), // sizeof(.mapName)
	DEFINE_ARRAY(GAME_HEADER, comment, FIELD_CHARACTER, 80), // sizeof(.comment)
};

// The proper way to extend the file format (add a new data chunk) is to add a field here, and use it to determine
// whether your new data chunk is in the file or not.  If the file was not saved with your new field, the chunk
// won't be there either.
// Structure members can be added/deleted without any problems, new structures must be reflected in an existing struct
// and not read unless actually in the file.  New structure members will be zeroed out when reading 'old' files.

// Header Desription
TYPEDESCRIPTION gSaveHeaderDescription[] =
{
	DEFINE_FIELD(SAVE_HEADER, skillLevel, FIELD_INTEGER),
	DEFINE_FIELD(SAVE_HEADER, entityCount, FIELD_INTEGER),
	DEFINE_FIELD(SAVE_HEADER, connectionCount, FIELD_INTEGER),
	DEFINE_FIELD(SAVE_HEADER, lightStyleCount, FIELD_INTEGER),
	DEFINE_FIELD(SAVE_HEADER, time, FIELD_TIME),
	DEFINE_ARRAY(SAVE_HEADER, mapName, FIELD_CHARACTER, 32), // sizeof(.mapName)
	DEFINE_ARRAY(SAVE_HEADER, skyName, FIELD_CHARACTER, 32), // sizeof(.skyName)

	DEFINE_FIELD(SAVE_HEADER, skyColor_r, FIELD_INTEGER),
	DEFINE_FIELD(SAVE_HEADER, skyColor_g, FIELD_INTEGER),
	DEFINE_FIELD(SAVE_HEADER, skyColor_b, FIELD_INTEGER),
	DEFINE_FIELD(SAVE_HEADER, skyVec_x, FIELD_FLOAT),
	DEFINE_FIELD(SAVE_HEADER, skyVec_y, FIELD_FLOAT),
	DEFINE_FIELD(SAVE_HEADER, skyVec_z, FIELD_FLOAT),
};

// Adjacency Data
// Store landmark information
TYPEDESCRIPTION gAdjacencyDescription[] =
{
	DEFINE_ARRAY(LEVELLIST, mapName, FIELD_CHARACTER, 32), // sizeof(.mapName)
	DEFINE_ARRAY(LEVELLIST, landmarkName, FIELD_CHARACTER, 32), // sizeof(.landmarkName)
	DEFINE_FIELD(LEVELLIST, pentLandmark, FIELD_EDICT),
	DEFINE_FIELD(LEVELLIST, vecLandmarkOrigin, FIELD_VECTOR),
};

TYPEDESCRIPTION gEntityTableDescription[] =
{
	DEFINE_FIELD(ENTITYTABLE, id, FIELD_INTEGER),
	DEFINE_FIELD(ENTITYTABLE, location, FIELD_INTEGER),
	DEFINE_FIELD(ENTITYTABLE, size, FIELD_INTEGER),
	DEFINE_FIELD(ENTITYTABLE, flags, FIELD_INTEGER),
	DEFINE_FIELD(ENTITYTABLE, classname, FIELD_STRING),
};

TYPEDESCRIPTION gLightstyleDescription[] =
{
	DEFINE_FIELD(SAVELIGHTSTYLE, index, FIELD_INTEGER),
	DEFINE_ARRAY(SAVELIGHTSTYLE, style, FIELD_CHARACTER, MAX_LIGHTSTYLES),
};

extern cvar_t export_dicts;
extern cvar_t sv_newunit;
extern cvar_t sv_allowdownload, sv_allowupload, sv_upload_maxsize;
extern int g_bIsGameDllInitialized;
extern model_t* mod_known, * mod_global, * mod_game, * mod_level;
extern int mod_numknown, mod_numglobal, mod_numgame, mod_numlevel;

int build_number( void );

int DirectoryCount( const char* pPath );
int DirectoryCopy( const char* pPath, MemFile* pFile );
void DirectoryExtract( MemFile* pFile, int fileCount );
const char* Host_SaveGameDirectory( void );
void SaveExit( SAVERESTOREDATA* save );
SAVERESTOREDATA* SaveGamestate( void );
int EntityPatchWrite( SAVERESTOREDATA* pSaveData, const char* level );
int CL_Save( const char* name );

int		sv_canpause = 1;
int		allow_cheats;
int		r_dointerp = 1;

char	gpszVersionString[32];

extern int	(*Launcher_ValidGame)( void );
extern int	(*Launcher_RequestNewClientCertificate)( void );

SAVERESTOREDATA* g_pSaveBuffer;
int		g_iSaveBufferSize;
int		g_fUsingSaveBuffer;

cvar_t gHostMap = { "HostMap", "C1A0" };

/*
=====================
Sys_InitializeGameDLL
=====================
*/
int Sys_InitializeGameDLL( void )
{
	Cbuf_Execute();
	if (g_bIsGameDllInitialized)
	{
		Con_DPrintf("Sys_InitializeGameDLL called twice, skipping second call\n");
		return 1;
	}

	g_bIsGameDllInitialized = 1;
	if (!LoadEntityDLLs(host_parms.basedir))
	{
		g_bIsGameDllInitialized = 0;
		return 0;
	}
	gEntityInterface.pfnGameInit();
	Cbuf_Execute();
	return 1;
}

/*
====================
SV_InactivateClients

Prepare for level transition, etc.
====================
*/
void SV_InactivateClients( void )
{
	int i;
	client_t* cl;

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		if (!cl->active && !cl->connected && !cl->spawned)
			continue;

		cl->active = FALSE;
		cl->connected = TRUE;
		cl->spawned = FALSE;

		if (!cl->fakeclient)
		{
			SZ_Clear(&cl->netchan.message);
			cl->maxspeed = 0;
		}
	}
}

/*
===============================================================================

Con_Printf redirection

===============================================================================
*/

redirect_t	sv_redirected;
netadr_t	sv_redirectto;

char outputbuf[1400];

/*
==================
Host_FlushRedirect
==================
*/
void Host_FlushRedirect( void )
{
	sizebuf_t	message;
	byte		data[sizeof(outputbuf) + 25];

	if (sv_redirected == RD_PACKET)
	{
		memset(&message, 0, sizeof(message));
		message.data = data;
		message.maxsize = sizeof(data);

		MSG_WriteLong(&message, -1);
		MSG_WriteByte(&message, A2C_PRINT);
		MSG_WriteString(&message, outputbuf);
		MSG_WriteByte(&message, 0);
		NET_SendPacket(NS_SERVER, message.cursize, message.data, sv_redirectto, NS_CLIENT);
	}
	else if (sv_redirected == RD_CLIENT && host_client)
	{
		MSG_WriteByte(&host_client->netchan.message, svc_print);
		MSG_WriteString(&host_client->netchan.message, outputbuf);
	}

	// clear it
	outputbuf[0] = 0;
}

/*
==================
Host_BeginRedirect

Send Con_Printf data to the remote client
instead of the console
==================
*/
void Host_BeginRedirect( redirect_t rd, netadr_t* addr )
{
	sv_redirected = rd;
	sv_redirectto = *addr;
	outputbuf[0] = 0;
}

/*
==================
Host_EndRedirect
==================
*/
void Host_EndRedirect( void )
{
	Host_FlushRedirect();
	sv_redirected = RD_NONE;
}

/*
===============
Rcon_Validate

===============
*/
int Rcon_Validate( void )
{
	if (!strlen(rcon_password.string))
		return 0;

	if (strcmp(Cmd_Argv(1), rcon_password.string))
		return 0;

	return 1;
}

/*
===============
Host_RemoteCommand

A client issued an rcon command.
Shift down the remaining args
Redirect all printfs
===============
*/
void Host_RemoteCommand( netadr_t* net_from )
{
	int		i;
	int		invalid;
	char	remaining[1024];

	// Verify this user has access rights.
	invalid = Rcon_Validate();
	if (!invalid)
	{
		Con_Printf("Bad rcon from %s:\n%s\n", NET_AdrToString(*net_from), net_message.data + 4);
		Log_Printf("Bad Rcon from \"%s\":\"(%s)\"\n", NET_AdrToString(*net_from), net_message.data + 4);
	}
	else
	{
		Con_Printf("Rcon from %s:\n%s\n", NET_AdrToString(*net_from), net_message.data + 4);
		Log_Printf("Rcon from \"%s\":\"(%s)\"\n", NET_AdrToString(*net_from), net_message.data + 4);
	}

	Host_BeginRedirect(RD_PACKET, net_from);

	invalid = Rcon_Validate();
	if (!invalid)
	{
		Con_Printf("Bad rcon_password.\n");
	}
	else
	{
		remaining[0] = 0;

		for (i = 2; i < Cmd_Argc(); i++)
		{
			strncat(remaining, Cmd_Argv(i), sizeof(remaining) - strlen(remaining) - 1);
			strncat(remaining, " ", sizeof(remaining) - strlen(remaining) - 1);
		}

		Cmd_ExecuteString(remaining, src_command);
	}

	Host_EndRedirect();
}

/*
============
Host_Quit_f
============
*/
void Host_Quit_f( void )
{
	int localClient;

	Host_ClearSaveDirectory();
	giActive = DLL_CLOSE;
	for (localClient = 0; localClient < host_numclients && localClient < MAX_LOCAL_CLIENTS; localClient++)
		CL_Disconnect(localClient);
}

/*
==================
Host_Status_PrintClient

Print client info to console
==================
*/
void Host_Status_PrintClient( const char* pszState, qboolean fromcbuf, void (*print)( const char* fmt, ... ), int playernum, client_t* client )
{
	int		seconds, minutes, hours = 0;

	seconds = (int)(realtime - client->netchan.connect_time);
	minutes = seconds / 60;
	if (minutes)
	{
		seconds -= minutes * 60;
		hours = minutes / 60;
		if (hours)
			minutes -= hours * 60;
	}

	print("#%-2u %-12.12s\n", playernum + 1, client->name);
	print("   frags:  %3i\n", (int)client->edict->v.frags);
	if (hours)
		print("   time :  %2i:%02i:%02i\n", hours, minutes, seconds);
	else
		print("   time :  %02i:%02i\n", minutes, seconds);

	print("   frame rate :  %.2f fps\n", client->netchan.frame_rate);
	print("   frame latency :  %.1f frames\n", client->netchan.frame_latency);
	print("   ping :  %4i\n", SV_CalcPing(client));
	print("   drop :  %5.2f %%\n", client->netchan.incoming_sequence ?
		100.0f * client->netchan.drop_count / client->netchan.incoming_sequence : 0.0f);

	if (pszState && *pszState)
		print("   %s\n", pszState);

	if (client->spectator)
		print("  (spectator) %s\n", NET_BaseAdrToString(client->netchan.remote_address));
	else if (client->fakeclient)
		print("  (fake)\n");
	else if (fromcbuf)
		print("   %s\n", NET_BaseAdrToString(client->netchan.remote_address));
	print("\n");
}

/*
==================
Host_Status_f
==================
*/
void Host_Status_f( void )
{
	client_t* client;
	int			j;
	int			players, spectators;

	void		(*print)(const char* fmt, ...);

	if (cmd_source == src_command)
	{
		if (sv.active == FALSE)
		{
			Cmd_ForwardToServer();
			return;
		}
		print = Con_Printf;
	}
	else
		print = SV_ClientPrintf;

	// ============================================================
	// Server status information.
	print("hostname:  %s\n", Cvar_VariableString("hostname"));
	print("version :  %s\n", gpszVersionString);
	print("build   :  %d\n", build_number());
	if (!noip)
		print("tcp/ip  :  %s\n", NET_AdrToString(net_local_adr));
	print(" map     :  %s\n", sv.name);
	print("at: %d x, %d y, %d z\n", (int)r_origin[0], (int)r_origin[1], (int)r_origin[2]);

	SV_CountPlayers(&players, &spectators);

	if (spectators)
		print(" players: %i active (%i spectators) (%i max)\n\n", players, spectators, svs.maxclients);
	else
		print(" players: %i active (%i max)\n\n", players, svs.maxclients);

	if (Cmd_Argc() == 2 && !strcasecmp(Cmd_Argv(1), "short"))
	{
		for (j = 0, client = svs.clients; j < svs.maxclients; j++, client++)
		{
			if (client->active)
				print("#%i - %s\n", j + 1, client->name);
		}
		return;
	}

	for (j = 0, client = svs.clients; j < svs.maxclients; j++, client++)
	{
		if (!client->active)
		{
			if (client->connected)
				Host_Status_PrintClient("CONNECTING", cmd_source == src_command, print, j, client);
			continue;
		}

		Host_Status_PrintClient(NULL, cmd_source == src_command, print, j, client);
	}
}

/*
============
MaxPlayers_f
============
*/
void MaxPlayers_f( void )
{
	int maxplayers;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("\"maxplayers\" is \"%u\"\n", svs.maxclients);
		return;
	}
	if (sv.active)
	{
		Con_Printf("maxplayers cannot be changed while a server is running.\n");
		return;
	}

	maxplayers = Q_atoi(Cmd_Argv(1));
	if (maxplayers < 1)
		maxplayers = 1;
	if (maxplayers > svs.maxclientslimit)
	{
		maxplayers = svs.maxclientslimit;
		Con_Printf("\"maxplayers\" set to \"%u\"\n", maxplayers);
	}
	svs.maxclients = maxplayers;
	Cvar_Set("deathmatch", maxplayers == 1 ? "0" : "1");
}

/*
============
NumClients_f
============
*/
void NumClients_f( void )
{
	if (Cmd_Argc() == 2)
	{
		host_numclients = Q_atoi(Cmd_Argv(1));
		if (host_numclients <= 0)
			host_numclients = 1;
	}
	else
	{
		Con_Printf("\"Num Clients\" is \"%u\"\n", host_numclients);
	}
}

/*
==================
Host_God_f

Sets client to godmode
==================
*/
void Host_God_f( void )
{
	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (gGlobalVariables.deathmatch && !host_client->privileged)
		return;

	if (!allow_cheats)
		return;

	sv_player->v.flags = (int)sv_player->v.flags ^ FL_GODMODE;
	if (!((int)sv_player->v.flags & FL_GODMODE))
		SV_ClientPrintf("godmode OFF\n");
	else
		SV_ClientPrintf("godmode ON\n");
}

/*
===============
Host_Notarget_f
===============
*/
void Host_Notarget_f( void )
{
	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (gGlobalVariables.deathmatch && !host_client->privileged)
		return;

	sv_player->v.flags = (int)sv_player->v.flags ^ FL_NOTARGET;
	if (!((int)sv_player->v.flags & FL_NOTARGET))
		SV_ClientPrintf("notarget OFF\n");
	else
		SV_ClientPrintf("notarget ON\n");
}

/*
==================
FindPassableSpace

Searches along the direction ray in steps of "step" to see if
the entity position is passible
Used for putting the player in valid space when toggling off noclip mode
==================
*/
int FindPassableSpace( edict_t* pEdict, float* direction, float step )
{
	int		i;

	for (i = 0; i < 100; i++)
	{
		VectorMA(pEdict->v.origin, step, direction, pEdict->v.origin);

		if (!SV_TestEntityPosition(pEdict))
		{
			// Store old origin
			VectorCopy(pEdict->v.origin, pEdict->v.oldorigin);
			return TRUE;
		}
	}

	return FALSE;
}

/*
=============
Host_Noclip_f
=============
*/
void Host_Noclip_f( void )
{
	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (gGlobalVariables.deathmatch && !host_client->privileged)
		return;

	if (!allow_cheats)
		return;

	if (sv_player->v.movetype != MOVETYPE_NOCLIP)
	{
		noclip_anglehack = TRUE;
		sv_player->v.movetype = MOVETYPE_NOCLIP;
		SV_ClientPrintf("noclip ON\n");
	}
	else
	{
		noclip_anglehack = FALSE;
		sv_player->v.movetype = MOVETYPE_WALK;
		VectorCopy(sv_player->v.origin, sv_player->v.oldorigin);
		SV_ClientPrintf("noclip OFF\n");

		if (SV_TestEntityPosition(sv_player))
		{
			vec3_t forward, right, up;

			AngleVectors(sv_player->v.v_angle, forward, right, up);

			if (!FindPassableSpace(sv_player, forward, 1.0f)
				&& !FindPassableSpace(sv_player, right, 1.0f)
				&& !FindPassableSpace(sv_player, right, -1.0f)		// left
				&& !FindPassableSpace(sv_player, up, 1.0f)			// up
				&& !FindPassableSpace(sv_player, up, -1.0f)			// down
				&& !FindPassableSpace(sv_player, forward, -1.0f))	// back
			{
				Con_DPrintf("Can't find the world\n");
			}

			VectorCopy(sv_player->v.oldorigin, sv_player->v.origin);
		}
	}
}

/*
==================
Host_Fly_f

Sets client to flymode
==================
*/
void Host_Fly_f( void )
{
	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (gGlobalVariables.deathmatch && !host_client->privileged)
		return;

	if (sv_player->v.movetype != MOVETYPE_FLY)
	{
		sv_player->v.movetype = MOVETYPE_FLY;
		SV_ClientPrintf("flymode ON\n");
	}
	else
	{
		sv_player->v.movetype = MOVETYPE_WALK;
		SV_ClientPrintf("flymode OFF\n");
	}
}

/*
===============================================================================

SERVER TRANSITIONS

===============================================================================
*/

/*
======================
Host_ValidGame

======================
*/
qboolean Host_ValidGame( void )
{
	if (svs.maxclients > 1)
	{
		if (deathmatch.value || coop.value)
			return TRUE;

		Con_DPrintf("Unable to launch game\n");
		return FALSE;
	}

	if (Launcher_ValidGame && !Launcher_ValidGame())
	{
		Con_DPrintf("Unable to launch game\n");
		return FALSE;
	}
	return TRUE;
}

/*
==================
Host_Ping_f

==================
*/
void Host_Ping_f( void )
{
	int		i;
	client_t* client;

	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	SV_ClientPrintf("Client ping times:\n");
	for (i = 0, client = svs.clients; i < svs.maxclients; i++, client++)
	{
		if (!client->active)
			continue;
		SV_ClientPrintf("%4i %s\n", SV_CalcPing(client), client->name);
	}
}

/*
======================
Host_Map
======================
*/
void Host_Map( const char* mapstring, const char* mapName, int loadGame )
{
	int		i, j;

	Pad_ClearActuators();

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
		CL_Disconnect(i);
	Host_ShutdownServer(FALSE);

	key_dest = key_game;			// remove console or menu
	SCR_BeginLoadingPlaque(0);

	if (!loadGame)
	{
		Host_ClearGameState();
		SV_InactivateClients();
		svs.serverflags = 0;			// haven't completed an episode yet
	}

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
	{
		strncpy(cls[i].mapstring, mapstring, sizeof(cls[i].mapstring) - 1);
		cls[i].mapstring[sizeof(cls[i].mapstring) - 1] = 0;
	}

	if (!Host_ValidGame())
		return;
	if (!SV_SpawnServer(mapName, NULL))
		return;

	if (loadGame)
	{
		if (!LoadGamestate(mapName, TRUE))
		{
			SV_LoadEntities();
		}

		PauseMenu_ResetNotices();

		sv.loadgame = TRUE;
		sv_canpause = FALSE;
		sv.paused = TRUE;		// pause until all clients connect
		SV_ActivateServer(FALSE);
	}
	else
	{
		SV_LoadEntities();
		SV_ActivateServer(TRUE);

		if (!sv.active)
			return;

		for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
		{
			if (cls[i].state == ca_dedicated)
				continue;

			cls[i].spawnparms[0] = 0;
			for (j = 2; j < Cmd_Argc(); j++)
			{
				strncat(cls[i].spawnparms, Cmd_Argv(j), sizeof(cls[i].spawnparms) - strlen(cls[i].spawnparms) - 1);
				strncat(cls[i].spawnparms, " ", sizeof(cls[i].spawnparms) - strlen(cls[i].spawnparms) - 1);
			}
		}
	}

	// Link usermsgs
	SV_LinkNewUserMsgs();

	if (cls[0].state != ca_dedicated)
	{
		char connect[] = "connect local";

		Cmd_ExecuteString(connect, src_command);
	}
}

/*
======================
Host_Map_f

handle a
map <servername>
command from the console.  Active clients are kicked off.
======================
*/
void Host_Map_f( void )
{
	int		i, len;
	char	mapstring[MAX_MAPSTRING];
	char	name[MAX_QPATH];

	if (cmd_source != src_command)
		return;

	mapstring[0] = 0;
	for (i = 0; i < Cmd_Argc(); i++)
	{
		strncat(mapstring, Cmd_Argv(i), sizeof(mapstring) - strlen(mapstring) - 1);
		strncat(mapstring, " ", sizeof(mapstring) - strlen(mapstring) - 1);
	}
	strncat(mapstring, "\n", sizeof(mapstring) - strlen(mapstring) - 1);

	strncpy(name, Cmd_Argv(1), sizeof(name) - 1);
	name[sizeof(name) - 1] = 0;

	if (!g_bIsGameDllInitialized)
		Sys_InitializeGameDLL();

	// If there is a .bsp on the end, strip it off!
	len = strlen(name);
	if (len > 4 && !strcasecmp(name + len - 4, ".bs2"))
		name[len - 4] = 0;

	if (!PF_IsMapValid_I(name))
	{
		Con_Printf("map change failed: '");
		Con_Printf("%s", name);
		Con_Printf("' not found on server\n");
		return;
	}

	if (svs.maxclients > 1 && !sv_lan.value)
		Host_CheckAuthentication();

	Cvar_Set("HostMap", name);
	Host_Map(mapstring, name, FALSE);
}

/*
======================
Host_Maps_f

======================
*/
void Host_Maps_f( void )
{
	const char* pszSubString;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("Usage:  maps <substring>\nmaps * for full listing\n");
		return;
	}

	pszSubString = Cmd_Argv(1);
	if (!pszSubString || !pszSubString[0])
		return;

	if (pszSubString[0] == '*')
		pszSubString = NULL;

	// Print all maps
	COM_ListMaps(pszSubString);
}

/*
==================
Host_Changelevel_f

Goes to a new map, taking all clients along
==================
*/
void Host_Changelevel_f( void )
{
	char	level[MAX_QPATH];
	char	_startspot[MAX_QPATH];
	char	*startspot;

	if (Cmd_Argc() < 2 || !Host_ValidGame())
	{
		Con_Printf("changelevel <levelname> : continue game on a new level\n");
		return;
	}

	if (!sv.active)
	{
		Con_Printf("Only the server may changelevel\n");
		return;
	}

	if (!PF_IsMapValid_I((char*)Cmd_Argv(1)))
	{
		Con_Printf("changelevel failed: '");
		Con_Printf("%s", Cmd_Argv(1));
		Con_Printf("' not found on server\n");
		return;
	}

	SCR_BeginLoadingPlaque(0);

	// stop sounds (especially looping!)
	S_StopAllSounds(TRUE, 0);

	strncpy(level, Cmd_Argv(1), sizeof(level) - 1);
	level[sizeof(level) - 1] = 0;
	if (Cmd_Argc() == 2)
		startspot = NULL;
	else
	{
		strncpy(_startspot, Cmd_Argv(2), sizeof(_startspot) - 1);
		_startspot[sizeof(_startspot) - 1] = 0;
		startspot = _startspot;
	}

	SV_InactivateClients();

	if (!SV_SpawnServer(level, startspot))
		return;
	SV_LoadEntities();
	SV_ActivateServer(TRUE);
}

/*
==================
Host_FindRecentSave
==================
*/
char* Host_FindRecentSave( char* pNameBuf )
{
	char	szName[MEMFS_MAX_PATH];
	float	newest = -1, time;
	int		find, found = 0;

	sprintf(pNameBuf, "%s*.sav", Host_SaveGameDirectory());

	find = MemFS_FindFirst(pNameBuf, szName);
	if (find == -1)
		return NULL;

	do
	{
		time = MemFS_Time(szName);
		if (time > 0 && (!found || newest < time))
		{
			newest = time;
			strcpy(pNameBuf, szName);
			found = 1;
		}
	} while (MemFS_FindNext(find, szName));

	MemFS_FindClose(find);

	if (found)
		return pNameBuf;

	return NULL;
}

/*
==================
Host_Restart_f

Restarts the current server for a dead player
==================
*/
void Host_Restart_f( void )
{
	char	name[MAX_QPATH];

	if (!sv.active)
		return;

	if (cmd_source != src_command)
		return;

	CD_StopMusic();
	Host_ClearGameState();
	SV_InactivateClients();

	strcpy(name, sv.name);	// must copy out, because it gets cleared
							// in sv_spawnserver
	if (!SV_SpawnServer(name, NULL))
		return;
	SV_LoadEntities();
	SV_ActivateServer(TRUE);
}

/*
==================
Host_RestartDecay_f
==================
*/
void Host_RestartDecay_f( void )
{
	char	mapstring[MAX_MAPSTRING];
	char	name[MAX_QPATH];

	strcpy(name, sv.name);
	sprintf(mapstring, "map %s", name);
	Host_Map(mapstring, name, FALSE);
}

/*
==================
Host_Reload_f

Restarts the current server for a dead player
==================
*/
void Host_Reload_f( void )
{
	char	*pSaveName;
	char	name[MAX_OSPATH];

	Pad_ClearActuators();

	if (!sv.active)
		return;

	if (cmd_source != src_command)
		return;

	Host_ClearGameState();
	SV_InactivateClients();

	// See if there is a most recently saved game
	// Restart that game if there is
	// Otherwise, restart the starting game map
	pSaveName = Host_FindRecentSave(name);
	if (pSaveName && Host_Load(pSaveName))
		return;

	CD_StopMusic();

	if (!strncmp(gHostMap.string, "c0a0", 4))
		Cvar_Set("HostMap", "c1a0");

	if (!SV_SpawnServer(gHostMap.string, NULL))
		return;
	SV_LoadEntities();
	SV_ActivateServer(TRUE);
}

/*
================
Host_Reconnect_f
================
*/
void Host_Reconnect_f( void )
{
	if (cls[0].state < ca_connected)
		return;
	SCR_BeginLoadingPlaque(0);
	cls[0].state = ca_connected;
	cls[0].signon = 0;
	MSG_WriteByte(&cls[0].netchan.message, clc_stringcmd);
	MSG_WriteString(&cls[0].netchan.message, "new");
}

/*
==============
Host_Connect_f
==============
*/
void Host_Connect_f( void )
{
	int i;

	if (Cmd_Argc() < 2 || !Cmd_Args())
	{
		Con_Printf("Usage:  connect <server>\n");
		return;
	}

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
		CL_Connect_f(i);
}

/*
===============================================================================

LOAD / SAVE GAME

===============================================================================
*/

/*
==================
Host_SaveGameDirectory

Return the save directory
==================
*/
const char* Host_SaveGameDirectory( void )
{
	return GameSave_GetDirectory();
}

/*
===============
Host_SavegameComment
===============
*/
void Host_SavegameComment( char* pszBuffer )
{
}

// Keep the last 1 autosave / quick saves
#define SAVE_AGED_COUNT		1
#define MAX_SAVEGAMES		12

/*
==================
Host_SaveAgeList

==================
*/
void Host_SaveAgeList( const char* pName, int count )
{
	char newName[MAX_OSPATH];
	char oldName[MAX_OSPATH];

	sprintf(newName, "%s%s%02d.sav", Host_SaveGameDirectory(), pName, count);
	COM_FixSlashes(newName);
	MemFS_Remove(newName);

	while (count > 0)
	{
		if (count == 1)
			sprintf(oldName, "%s%s.sav", Host_SaveGameDirectory(), pName);
		else
			sprintf(oldName, "%s%s%02d.sav", Host_SaveGameDirectory(), pName, count - 1);

		COM_FixSlashes(oldName);
		sprintf(newName, "%s%s%02d.sav", Host_SaveGameDirectory(), pName, count);
		COM_FixSlashes(newName);

		// Scroll the name list down (rename quick04.sav to quick05.sav)
		MemFS_Rename(oldName, newName);
		count--;
	}
}

/*
==============
Host_ValidSave
==============
*/
int Host_ValidSave( void )
{
	if (cmd_source != src_command)
		return 0;

	if (!sv.active)
	{
		Con_Printf("Not playing a local game.\n");
		return 0;
	}

	if (cl[0].intermission || cls[0].state != ca_active)
	{
		Con_Printf("Can't save in intermission.\n");
		return 0;
	}

	if (svs.maxclients != 1)
	{
		Con_Printf("Can't save multiplayer games.\n");
		return 0;
	}

	if (svs.clients->active && svs.clients->edict->v.health <= 0.0f)
	{
		Con_Printf("Can't savegame with a dead player\n");
		return 0;
	}

	// Passed all checks, it's ok to save
	return 1;
}

/*
==================
SaveAlloc
==================
*/
SAVERESTOREDATA* SaveAlloc( int size )
{
	SAVERESTOREDATA* pSaveData;

	if (g_pSaveBuffer && g_iSaveBufferSize >= size)
	{
		pSaveData = g_pSaveBuffer;
		g_fUsingSaveBuffer = TRUE;

		pSaveData->pTokens = NULL;
	}
	else
	{
		pSaveData = (SAVERESTOREDATA*)calloc(size, sizeof(char));
		g_fUsingSaveBuffer = FALSE;
	}

	return pSaveData;
}

/*
==================
SaveInit

Initialize Save/Restore Data
==================
*/
SAVERESTOREDATA* SaveInit( int size )
{
	SAVERESTOREDATA* pSaveData;
	int i, total;
	edict_t* pEdict = NULL;

	if (size <= 0)
		size = 0x40000;		// Reserve 512K for now, UNDONE: Shrink this after compressing strings

	if (sv.num_edicts < 0 || size > INT_MAX - (int)sizeof(SAVERESTOREDATA)
		|| sv.num_edicts > (INT_MAX - size - (int)sizeof(SAVERESTOREDATA)) / (int)sizeof(ENTITYTABLE))
		return NULL;

	total = sizeof(SAVERESTOREDATA) + (sizeof(ENTITYTABLE) * sv.num_edicts) + size;

	pSaveData = SaveAlloc(total);
	if (!pSaveData)
		return NULL;

	pSaveData->pTable = (ENTITYTABLE*)(pSaveData + 1); // skip the save structure
	pSaveData->tokenSize = 0;
	pSaveData->tokenCount = 0xfff; // Assume a maximum of 4K-1 symbol table entries(each of some length)
	pSaveData->pTokens = (char**)calloc(pSaveData->tokenCount, sizeof(char*));

	if (!pSaveData->pTokens)
	{
		SaveExit(pSaveData);
		return NULL;
	}

	for (i = 0; i < sv.num_edicts; i++)
	{
		pEdict = &sv.edicts[i];

		pSaveData->pTable[i].id = i;
		pSaveData->pTable[i].pent = pEdict;
		pSaveData->pTable[i].flags = 0;
		pSaveData->pTable[i].location = 0;
		pSaveData->pTable[i].size = 0;
		pSaveData->pTable[i].classname = 0;
	}

	pSaveData->tableCount = sv.num_edicts;
	pSaveData->size = 0;
	pSaveData->time = gGlobalVariables.time; // Use DLL time
	pSaveData->fUseLandmark = FALSE;
	pSaveData->bufferSize = size;
	pSaveData->connectionCount = 0;

	pSaveData->pBaseData = (char*)(pSaveData->pTable + sv.num_edicts); // skip the save structure
	pSaveData->pCurrentData = (char*)(pSaveData->pTable + sv.num_edicts); // reset the pointer

	VectorCopy(vec3_origin, pSaveData->vecLandmarkOffset);

	// share with dlls
	gGlobalVariables.pSaveData = pSaveData;

	return pSaveData;
}

/*
==================
SaveExit

Frees save tokens and save/restore data
==================
*/
void SaveExit( SAVERESTOREDATA* save )
{
	if (save)
	{
		if (save->pTokens)
		{
			free(save->pTokens);
			save->pTokens = NULL;

			save->tokenCount = 0;
		}

		if (g_fUsingSaveBuffer)
			g_fUsingSaveBuffer = FALSE;
		else
			free(save);
	}

	gGlobalVariables.pSaveData = NULL;
}

/*
==================
SaveWriteTokens

Write entity string token table
==================
*/
int SaveWriteTokens( SAVERESTOREDATA* pSaveData )
{
	int		i, length;
	char* pTokenData;
	const char* pszToken;

	pTokenData = pSaveData->pCurrentData;

	// Make sure the token strings pointed to by the pToken hashtable.
	for (i = 0; i < pSaveData->tokenCount; i++)
	{
		pszToken = pSaveData->pTokens[i];
		if (!pszToken)
			pszToken = "";

		length = strlen(pszToken) + 1;
		if (length > pSaveData->bufferSize - (pSaveData->pCurrentData - pSaveData->pBaseData))
		{
			Con_Printf("Token Table Save/Restore overflow!");
			return FALSE;
		}

		memcpy(pSaveData->pCurrentData, pszToken, length);
		pSaveData->pCurrentData += length;
	}

	pSaveData->tokenSize = pSaveData->pCurrentData - pTokenData;
	return TRUE;
}

/*
==================
Host_SaveGame

Do a save game
==================
*/
int Host_SaveGame( const char* pSaveName, const char* pSaveComment )
{
	char			hlPath[MAX_OSPATH], name[MAX_OSPATH];
	char* pTokenData;
	int				tag, version, written;
	MemFile* pFile;
	SAVERESTOREDATA* pSaveData;
	GAME_HEADER		gameHeader;

	if (!gEntityInterface.pfnSaveGlobalState
		|| strlen(Host_SaveGameDirectory()) + strlen(pSaveName) + sizeof(".sav") > MEMFS_MAX_PATH)
		return FALSE;

	pSaveData = SaveGamestate();

	if (!pSaveData)
		return FALSE;

	SaveExit(pSaveData);

	sprintf(name, "%s%s.HL1", Host_SaveGameDirectory(), sv.name);
	COM_FixSlashes(name);
	HL1_Compress(Host_SaveGameDirectory(), sv.name);
	MemFS_Compress(name, 5);

	sprintf(name, "%s%s.HL4", Host_SaveGameDirectory(), sv.name);
	COM_FixSlashes(name);
	if (!MemFS_Exists(name))
		return FALSE;

	pSaveData = SaveInit(0);
	if (!pSaveData)
		return FALSE;

	sprintf(hlPath, "%s*.HL?", Host_SaveGameDirectory());
	COM_FixSlashes(hlPath);

	memset(&gameHeader, 0, sizeof(gameHeader));
	gameHeader.mapCount = DirectoryCount(hlPath);
	strncpy(gameHeader.mapName, sv.name, sizeof(gameHeader.mapName) - 1);
	if (pSaveComment)
		strncpy(gameHeader.comment, pSaveComment, sizeof(gameHeader.comment) - 1);

	gEntityInterface.pfnSaveWriteFields(pSaveData, "GameHeader", &gameHeader, gGameHeaderDescription, ARRAYSIZE(gGameHeaderDescription));
	gEntityInterface.pfnSaveGlobalState(pSaveData);

	// Write entity string token table
	pTokenData = pSaveData->pCurrentData;
	if (!SaveWriteTokens(pSaveData))
	{
		SaveExit(pSaveData);
		return FALSE;
	}

	sprintf(name, "%s%s", Host_SaveGameDirectory(), pSaveName);
	COM_DefaultExtension(name, ".sav");
	COM_FixSlashes(name);
	Con_DPrintf("Saving game to %s...\n", name);
	// Output to disk
	if (!strcasecmp(pSaveName, "quick") || !strcasecmp(pSaveName, "autosave"))
		Host_SaveAgeList(pSaveName, SAVE_AGED_COUNT);

	pFile = MemFS_Open(name, "wb");
	if (!pFile)
	{
		SaveExit(pSaveData);
		return FALSE;
	}

	// Write the header -- THIS SHOULD NEVER CHANGE STRUCTURE, USE SAVE_HEADER FOR NEW HEADER INFORMATION
	// THIS IS ONLY HERE TO IDENTIFY THE FILE AND GET IT'S SIZE.
	tag = SAVEGAME_HEADER;
	version = SAVEGAME_VERSION;

	// Write out the tokens first so we can load them before we load the entities
	written = MemFS_Write(&tag, sizeof(int), 1, pFile) == sizeof(int)
		&& MemFS_Write(&version, sizeof(int), 1, pFile) == sizeof(int)
		&& MemFS_Write(&pSaveData->size, sizeof(int), 1, pFile) == sizeof(int)		// Does not include token table
		&& MemFS_Write(&pSaveData->tokenCount, sizeof(int), 1, pFile) == sizeof(int)
		&& MemFS_Write(&pSaveData->tokenSize, sizeof(int), 1, pFile) == sizeof(int)
		&& MemFS_Write(pTokenData, pSaveData->tokenSize, 1, pFile) == pSaveData->tokenSize
		&& MemFS_Write(pSaveData->pBaseData, pSaveData->size, 1, pFile) == pSaveData->size
		&& DirectoryCopy(hlPath, pFile);

	MemFS_Close(pFile);
	SaveExit(pSaveData);

	if (!written)
	{
		MemFS_Remove(name);
		return FALSE;
	}

	MemFS_Compress(name, 9);

	return MemFS_Exists(name);
}

/*
==================
CL_HudMessage

==================
*/
void CL_HudMessage( const char* pMessage, int localClient )
{
	DispatchDirectUserMsg("HudText", strlen(pMessage), (void*)pMessage, localClient);
}

/*
==================
Host_Savegame_f

Save the game
==================
*/
void Host_Savegame_f( void )
{
	char szTemp[80];

	if (!Host_ValidSave())
		return;

	if (Cmd_Argc() != 2)
	{
		Con_DPrintf("save <savename> : save a game\n");
		return;
	}

	if (strstr(Cmd_Argv(1), ".."))
	{
		Con_DPrintf("Relative pathnames are not allowed.\n");
		return;
	}

	memset(szTemp, 0, sizeof(szTemp));
	Host_SavegameComment(szTemp);
	Host_SaveGame(Cmd_Argv(1), szTemp);

	CL_HudMessage("GAMESAVED", 0);
}

/*
==================
Host_AutoSave_f

==================
*/
void Host_AutoSave_f( void )
{
}

/*
==================
SaveGame

==================
*/
int SaveGame( const char* pszSlot, const char* pszComment )
{
	int qret;
	qboolean q;

	q = scr_skipupdate;
	scr_skipupdate = TRUE;

	qret = Host_SaveGame(pszSlot, pszComment);

	scr_skipupdate = q;

	return qret;
}

/*
==================
SaveReadHeader

==================
*/
int SaveReadHeader( MemFile* pFile, GAME_HEADER* pHeader, int readGlobalState )
{
	int             i, tag, size, tokenCount, tokenSize;
	char* pszTokenList;
	SAVERESTOREDATA* pSaveData;

	MemFS_Read(&tag, sizeof(int), 1, pFile);
	if (tag != SAVEGAME_HEADER)
	{
		MemFS_Close(pFile);
		return 0;
	}

	MemFS_Read(&tag, sizeof(int), 1, pFile);
	if (tag != SAVEGAME_VERSION) // Enforce version for now
	{
		MemFS_Close(pFile);
		return 0;
	}

	MemFS_Read(&size, sizeof(int), 1, pFile);
	MemFS_Read(&tokenCount, sizeof(int), 1, pFile); // These two ints are the token list
	MemFS_Read(&tokenSize, sizeof(int), 1, pFile);

	pSaveData = SaveAlloc(sizeof(SAVERESTOREDATA) + tokenSize + size + 4);
	if (!pSaveData)
	{
		MemFS_Close(pFile);
		return 0;
	}

	pSaveData->tableCount = 0;
	pSaveData->pTable = NULL;
	pSaveData->connectionCount = 0;

	// Parse the symbol table
	pszTokenList = (char*)(pSaveData + 1);

	if (tokenSize > 0)
	{
		pSaveData->tokenCount = tokenCount;
		pSaveData->tokenSize = tokenSize;

		MemFS_Read(pszTokenList, tokenSize, 1, pFile);

		if (!pSaveData->pTokens)
			pSaveData->pTokens = (char**)calloc(tokenCount, sizeof(char*));

		// Make sure the token strings pointed to by the pToken hashtable.
		for (i = 0; i < tokenCount; i++)
		{
			if (*pszTokenList)
				pSaveData->pTokens[i] = pszTokenList;
			else
				pSaveData->pTokens[i] = NULL;

			pszTokenList += strlen(pszTokenList) + 1;
		}
	}

	pSaveData->size = 0;
	pSaveData->bufferSize = size;
	pSaveData->fUseLandmark = FALSE;
	pSaveData->time = 0;

	pszTokenList = (char*)(((unsigned int)pszTokenList + 3) & ~3);
	pSaveData->pCurrentData = pszTokenList;
	pSaveData->pBaseData = pszTokenList;

	MemFS_Read(pSaveData->pBaseData, size, 1, pFile);

	gEntityInterface.pfnSaveReadFields(pSaveData, "GameHeader", pHeader, gGameHeaderDescription, ARRAYSIZE(gGameHeaderDescription));
	if (readGlobalState)
		gEntityInterface.pfnRestoreGlobalState(pSaveData);
	SaveExit(pSaveData);

	return 1;
}

/*
==================
SaveReadComment
==================
*/
void SaveReadComment( MemFile* f, char* name )
{
	GAME_HEADER	gameHeader;

	if (SaveReadHeader(f, &gameHeader, FALSE))
		strcpy(name, gameHeader.comment);
}

/*
==================
Host_Loadgame_f

Load saved game
==================
*/
void Host_Loadgame_f( void )
{
	if (cmd_source != src_command)
		return;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("load <savename> : load a game\n");
		return;
	}

	if (!Host_Load(Cmd_Argv(1)))
	{
		Con_Printf("Error loading saved game\n");
		return;
	}
}

/*
==================
LoadGame

==================
*/
int LoadGame( const char* pName )
{
	int iRet;
	qboolean scr_skip;

	scr_skip = scr_skipupdate;
	scr_skipupdate = TRUE;

	iRet = Host_Load(pName);

	scr_skipupdate = scr_skip;

	return iRet;
}

/*
==================
Host_Load

==================
*/
int Host_Load( const char* pName )
{
	MemFile* pFile;
	GAME_HEADER     gameHeader;
	char			name[256];
	int             c;
	const char* pTempNumber;
	char            szNumber[5] = { 0 };
	int             nSlot;

	CD_StopMusic();

	if (!pName || !pName[0])
		return FALSE;

	// Handle quick-save slots
	if (pName[0] == '_')
	{
		pTempNumber = pName + 1;
		c = 0;

		// Extract up to 5 digits from slot number
		while (*pTempNumber && c < (int)sizeof(szNumber) - 1)
		{
			if (!isdigit(*pTempNumber))
				break;

			szNumber[c++] = *pTempNumber++;
		}
		szNumber[c] = 0;

		nSlot = atoi(szNumber);
		if (nSlot < 1 || nSlot > MAX_SAVEGAMES)
			return FALSE;

		sprintf(name, "%sHalf-Life-%i", Host_SaveGameDirectory(), nSlot);
	}
	else
	{
		sprintf(name, "%s%s", Host_SaveGameDirectory(), COM_SkipPath(pName));
	}

	if (!g_bIsGameDllInitialized)
		Sys_InitializeGameDLL();

	COM_DefaultExtension(name, ".sav");
	COM_FixSlashes(name);
	Con_Printf("Loading game from %s...\n", name);

#if HLGBX_FIXES
	MemFS_Remove(SAVEGAME_UNZIP_NAME);
#endif
	if (MemFS_Decompress(name, SAVEGAME_UNZIP_NAME) != 1)
		return FALSE;

	pFile = MemFS_Open(SAVEGAME_UNZIP_NAME, "rb");
	if (!pFile)
		return FALSE;

	MemFS_TouchFile(name);

	Host_ClearGameState();

	if (!SaveReadHeader(pFile, &gameHeader, TRUE))
	{
#if HLGBX_FIXES
		MemFS_Remove(SAVEGAME_UNZIP_NAME);
#endif
		giStateInfo = STATE_ENDTRAINING;
		Cbuf_AddText("\ndisconnect\n");
		return FALSE;
	}

	SV_InactivateClients();
	SCR_BeginLoadingPlaque(FALSE);

	DirectoryExtract(pFile, gameHeader.mapCount);
	MemFS_Close(pFile);
	MemFS_Remove(SAVEGAME_UNZIP_NAME);

	Cvar_SetValue("deathmatch", 0.0f);
	Cvar_SetValue("coop", 0.0f);

	sprintf(name, "map %s\n", gameHeader.mapName);
	Host_Map(name, gameHeader.mapName, TRUE);

	return TRUE;
}

/*
==================
SaveGamestate

Saves Game State, when it's called
==================
*/
SAVERESTOREDATA* SaveGamestate( void )
{
	char            name[MAX_OSPATH];
	char* pTableData, * pTokenData;
	MemFile* pFile;
	int             i, id, version, written;
	int			    dataSize, tableSize;
	edict_t* pent;
	SAVE_HEADER     header;
	SAVERESTOREDATA* pSaveData;
	SAVELIGHTSTYLE  light;

	if (!gEntityInterface.pfnParmsChangeLevel || !gEntityInterface.pfnSaveWriteFields || !gEntityInterface.pfnSave)
		return NULL;

	if (strlen(Host_SaveGameDirectory()) + strlen(sv.name) + sizeof(".HL1") > MEMFS_MAX_PATH)
		return NULL;

	pSaveData = SaveInit(0);
	if (!pSaveData)
		return NULL;

	sprintf(name, "%s%s.HL1", Host_SaveGameDirectory(), sv.name);
	COM_FixSlashes(name);

	gEntityInterface.pfnParmsChangeLevel();

	// Write global data
	memset(&header, 0, sizeof(header));
	header.version = build_number();
	header.skillLevel = skill.value;	// This is created from an int even though it's a float
	header.entityCount = pSaveData->tableCount;
	header.connectionCount = pSaveData->connectionCount;
	header.time = sv.time;

	strncpy(header.skyName, sv_skyname.string, sizeof(header.skyName) - 1);
	header.skyColor_r = Cvar_VariableValue("cl_skycolor_r");
	header.skyColor_g = Cvar_VariableValue("cl_skycolor_g");
	header.skyColor_b = Cvar_VariableValue("cl_skycolor_b");
	header.skyVec_x = Cvar_VariableValue("cl_skyvec_x");
	header.skyVec_y = Cvar_VariableValue("cl_skyvec_y");
	header.skyVec_z = Cvar_VariableValue("cl_skyvec_z");

	// prohibits rebase of header.time
	pSaveData->time = 0.0f;

	strncpy(header.mapName, sv.name, sizeof(header.mapName) - 1);
	header.lightStyleCount = 0;
	for (i = 0; i < MAX_LIGHTSTYLES; i++)
	{
		if (sv.lightstyles[i])
			header.lightStyleCount++;
	}

	// Write the main header
	gEntityInterface.pfnSaveWriteFields(pSaveData, "Save Header", &header, gSaveHeaderDescription, ARRAYSIZE(gSaveHeaderDescription));
	pSaveData->time = header.time;

	// Write adjacency list
	for (i = 0; i < pSaveData->connectionCount; i++)
		gEntityInterface.pfnSaveWriteFields(pSaveData, "ADJACENCY", &pSaveData->levelList[i], gAdjacencyDescription, ARRAYSIZE(gAdjacencyDescription));

	// Write the lightstyles
	for (i = 0; i < MAX_LIGHTSTYLES; i++)
	{
		if (sv.lightstyles[i])
		{
			memset(&light, 0, sizeof(light));
			light.index = i;
			strncpy(light.style, sv.lightstyles[i], sizeof(light.style) - 1);
			gEntityInterface.pfnSaveWriteFields(pSaveData, "LIGHTSTYLE", &light, gLightstyleDescription, ARRAYSIZE(gLightstyleDescription));
		}
	}

	for (i = 0; i < sv.num_edicts; i++)
	{
		pent = &sv.edicts[i];
		pSaveData->currentIndex = i;
		pSaveData->pTable[i].location = pSaveData->size;
		pSaveData->pTable[i].size = 0;

		if (pent->free)
			continue;

		gEntityInterface.pfnSave(pent, pSaveData);

		if (i > 0 && i < svs.maxclients + 1)
			pSaveData->pTable[i].flags |= FENTTABLE_PLAYER;
	}

	dataSize = pSaveData->size;
	pTableData = pSaveData->pCurrentData;

	// Write entity table
	for (i = 0; i < sv.num_edicts; i++)
		gEntityInterface.pfnSaveWriteFields(pSaveData, "ETABLE", &pSaveData->pTable[i], gEntityTableDescription, ARRAYSIZE(gEntityTableDescription));

	tableSize = pSaveData->size - dataSize;
	pTokenData = pSaveData->pCurrentData;

	// Write entity string token table
	if (!SaveWriteTokens(pSaveData))
	{
		SaveExit(pSaveData);
		return NULL;
	}

	// Output to disk
	pFile = MemFS_Open(name, "wb");
	if (!pFile)
	{
		Con_Printf("Unable to open save game file %s.", name);
		SaveExit(pSaveData);
		return NULL;
	}

	// Write the header -- THIS SHOULD NEVER CHANGE STRUCTURE, USE SAVE_HEADER FOR NEW HEADER INFORMATION
	// THIS IS ONLY HERE TO IDENTIFY THE FILE AND GET IT'S SIZE.
	id = SAVEFILE_HEADER;
	version = SAVEGAME_VERSION;

	// Write out the tokens first so we can load them before we load the entities
	written = MemFS_Write(&id, sizeof(int), 1, pFile) == sizeof(int)
		&& MemFS_Write(&version, sizeof(int), 1, pFile) == sizeof(int)
		&& MemFS_Write(&pSaveData->size, sizeof(int), 1, pFile) == sizeof(int)			// total size of all data to initialize read buffer
		&& MemFS_Write(&pSaveData->tableCount, sizeof(int), 1, pFile) == sizeof(int)	// entities count to right initialize entity table
		&& MemFS_Write(&pSaveData->tokenCount, sizeof(int), 1, pFile) == sizeof(int)	// num hash tokens to prepare token table
		&& MemFS_Write(&pSaveData->tokenSize, sizeof(int), 1, pFile) == sizeof(int)		// total size of hash tokens
		&& MemFS_Write(pTokenData, pSaveData->tokenSize, 1, pFile) == pSaveData->tokenSize	// write tokens into the file
		&& MemFS_Write(pTableData, tableSize, 1, pFile) == tableSize					// dump ETABLE structures
		&& MemFS_Write(pSaveData->pBaseData, dataSize, 1, pFile) == dataSize;			// and finally store all the other data

	MemFS_Close(pFile);

	if (!written)
	{
		MemFS_Remove(name);
		SaveExit(pSaveData);
		return NULL;
	}

	if (!EntityPatchWrite(pSaveData, sv.name))
	{
		SaveExit(pSaveData);
		return NULL;
	}

	sprintf(name, "%s%s.HL2", Host_SaveGameDirectory(), sv.name);
	COM_FixSlashes(name);
	// Let the client see the server entity to id lookup tables, etc.
	if (!CL_Save(name))
	{
		SaveExit(pSaveData);
		return NULL;
	}

	return pSaveData;
}

/*
==================
Host_SaveLevelState
==================
*/
int Host_SaveLevelState( const char* pszMap )
{
	char			name[MAX_OSPATH];
	SAVERESTOREDATA* pSaveData;

	pSaveData = SaveGamestate();
	if (!pSaveData)
		return FALSE;

	SaveExit(pSaveData);

	sprintf(name, "%s%s.HL1", Host_SaveGameDirectory(), pszMap);
	COM_FixSlashes(name);
	HL1_Compress(Host_SaveGameDirectory(), pszMap);
	MemFS_Compress(name, 5);

	return TRUE;
}

/*
==================
CL_Save

==================
*/
int CL_Save( const char* name )
{
	DECALLIST       decalList[MAX_DECALS];
	int				i, decalCount;
	int             tag, version, written;
	MemFile* pFile;

	decalCount = DecalListCreate(decalList, 0);
	if (decalCount < 0 || decalCount > MAX_DECALS)
		return FALSE;

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);

	pFile = MemFS_Open(name, "wb");
	if (!pFile)
	{
		Jade_PopMemoryHint();
		return FALSE;
	}

	tag = SAVEFILE_HEADER;
	version = SAVEGAME_VERSION;

	written = MemFS_Write(&tag, sizeof(int), 1, pFile) == sizeof(int)
		&& MemFS_Write(&version, sizeof(int), 1, pFile) == sizeof(int)
		&& MemFS_Write(&decalCount, sizeof(int), 1, pFile) == sizeof(int);

	for (i = 0; written && i < decalCount; i++)
	{
		written = MemFS_Write(decalList[i].name, sizeof(char), 16, pFile) == 16
			&& MemFS_Write(&decalList[i].entityIndex, sizeof(short), 1, pFile) == sizeof(short)
			&& MemFS_Write(&decalList[i].depth, sizeof(byte), 1, pFile) == sizeof(byte)
			&& MemFS_Write(&decalList[i].flags, sizeof(byte), 1, pFile) == sizeof(byte)
			&& MemFS_Write(decalList[i].position, sizeof(vec3_t), 1, pFile) == sizeof(vec3_t);
	}

	MemFS_Close(pFile);
	Jade_PopMemoryHint();

	if (written)
		MemFS_MoveFileToLongTerm(name);
	else
		MemFS_Remove(name);

	return written;
}

/*
==================
CL_RestoreDecals
==================
*/
void CL_RestoreDecals( const char* fileName )
{
	int				i, decalCount;
	int				tag, version;
	char			name[17];
	short			entityIndex;
	byte			depth, flags;
	vec3_t			position;
	MemFile* pFile;

	pFile = MemFS_Open(fileName, "rb");
	if (!pFile)
		return;

	tag = 0;
	version = 0;
	decalCount = 0;
	memset(name, 0, sizeof(name));

	MemFS_Read(&tag, sizeof(int), 1, pFile);
	MemFS_Read(&version, sizeof(int), 1, pFile);

	if (tag == SAVEFILE_HEADER)
	{
		MemFS_Read(&decalCount, sizeof(int), 1, pFile);

		for (i = 0; i < decalCount; i++)
		{
			if (MemFS_Read(name, sizeof(char), 16, pFile) != 16)
				break;

			MemFS_Read(&entityIndex, sizeof(short), 1, pFile);
			MemFS_Read(&depth, sizeof(byte), 1, pFile);
			MemFS_Read(&flags, sizeof(byte), 1, pFile);
			MemFS_Read(position, sizeof(vec3_t), 1, pFile);

			if (r_decals.value)
				R_DecalShoot(Draw_DecalIndex(Draw_DecalIndexFromName(name)), entityIndex, 0, position, flags, 0);
		}
	}

	MemFS_Close(pFile);
}

/*
==================
EntityInit

==================
*/
void EntityInit( edict_t* pEdict, int className )
{
	ENTITYINIT pEntityInit;

	if (!className)
		Sys_Error("Bad class!!\n");

	ReleaseEntityDLLFields(pEdict);
	pEdict->v.pContainingEntity = pEdict;
	pEdict->v.classname = className;

	pEntityInit = GetEntityInit(gGlobalVariables.pStringBase + className);
	if (pEntityInit)
		pEntityInit(&pEdict->v);
}

/*
==================
LoadSaveData

Parses save files and loads the data
==================
*/
SAVERESTOREDATA* LoadSaveData( const char* level )
{
	char			name[128];
	char* pszTokenList;
	MemFile* pFile;
	int             i, tag;
	int             size;
	int		        tokenCount, tokenSize;
	int		        tableCount;
	SAVERESTOREDATA* pSaveData;

	sprintf(name, "%s%s.HL1", Host_SaveGameDirectory(), level);
	COM_FixSlashes(name);
	Con_Printf("Loading game from %s...\n", name);

	if (!MemFS_Exists(name))
		HL1_Decompress(Host_SaveGameDirectory(), level);

	pFile = NULL;
	if (MemFS_Exists(name))
	{
#if HLGBX_FIXES
		MemFS_Remove(SAVEGAME_UNZIP_NAME);
#endif
		if (MemFS_Decompress(name, SAVEGAME_UNZIP_NAME) == 1)
			pFile = MemFS_Open(SAVEGAME_UNZIP_NAME, "rb");
	}
	if (!pFile)
	{
		Con_Printf("ERROR: couldn't open.\n");
		return NULL;
	}

	//---------------------------------
	// Read the header
	MemFS_Read(&tag, sizeof(int), 1, pFile);
	// Is this a valid save?
	if (tag != SAVEFILE_HEADER)
	{
		MemFS_Close(pFile);
		MemFS_Remove(SAVEGAME_UNZIP_NAME);
		return NULL;
	}

	MemFS_Read(&tag, sizeof(int), 1, pFile);
	if (tag > SAVEGAME_VERSION)
	{
		MemFS_Close(pFile);
		MemFS_Remove(SAVEGAME_UNZIP_NAME);
		return NULL;
	}

	// Read the sections info and the data
	MemFS_Read(&size, sizeof(int), 1, pFile);		// total size of all data to initialize read buffer
	MemFS_Read(&tableCount, sizeof(int), 1, pFile);	// entities count to right initialize entity table
	MemFS_Read(&tokenCount, sizeof(int), 1, pFile);	// num hash tokens to prepare token table
	MemFS_Read(&tokenSize, sizeof(int), 1, pFile);	// total size of hash tokens

	pSaveData = SaveAlloc(sizeof(SAVERESTOREDATA) + tokenSize + size + (sizeof(ENTITYTABLE) * tableCount) + 4);
	if (!pSaveData)
	{
		MemFS_Close(pFile);
		MemFS_Remove(SAVEGAME_UNZIP_NAME);
		return NULL;
	}

	pSaveData->tableCount = tableCount;
	pSaveData->tokenCount = tokenCount;
	pSaveData->tokenSize = tokenSize;
	strncpy(pSaveData->szCurrentMapName, level, sizeof(pSaveData->szCurrentMapName) - 1);
	pSaveData->szCurrentMapName[sizeof(pSaveData->szCurrentMapName) - 1] = 0;

	//---------------------------------
	// Parse the symbol table
	pszTokenList = (char*)(pSaveData + 1);// Skip past the CSaveRestoreData structure

	if (tokenSize > 0)
	{
		MemFS_Read(pszTokenList, pSaveData->tokenSize, 1, pFile);

		if (!pSaveData->pTokens)
			pSaveData->pTokens = (char**)calloc(tokenCount, sizeof(char*));

		for (i = 0; i < tokenCount; i++)
		{
			if (*pszTokenList)
				pSaveData->pTokens[i] = pszTokenList;
			else
				pSaveData->pTokens[i] = NULL;

			pszTokenList += strlen(pszTokenList) + 1;
		}
	}

	pszTokenList = (char*)(((unsigned int)pszTokenList + 3) & ~3);
	pSaveData->pTable = (ENTITYTABLE*)pszTokenList;
	pSaveData->connectionCount = 0;
	pSaveData->size = 0;

	//---------------------------------
	// Set up the restore basis
	pSaveData->pBaseData = (char*)(pszTokenList + (sizeof(ENTITYTABLE) * pSaveData->tableCount));
	pSaveData->pCurrentData = pSaveData->pBaseData;

	pSaveData->fUseLandmark = TRUE;
	pSaveData->bufferSize = size;
	pSaveData->time = 0.0f;
	VectorCopy(vec3_origin, pSaveData->vecLandmarkOffset);
	gGlobalVariables.pSaveData = pSaveData;

	MemFS_Read(pSaveData->pBaseData, size, 1, pFile);
	MemFS_Close(pFile);
	MemFS_Remove(SAVEGAME_UNZIP_NAME);

	return pSaveData;
}

/*
==================
ParseSaveTables

==================
*/
void ParseSaveTables( SAVERESTOREDATA* pSaveData, SAVE_HEADER * pHeader, int updateGlobals )
{
	int				i;
	SAVELIGHTSTYLE	light;

	for (i = 0; i < pSaveData->tableCount; i++)
	{
		gEntityInterface.pfnSaveReadFields(pSaveData, "ETABLE", &(pSaveData->pTable[i]), gEntityTableDescription, ARRAYSIZE(gEntityTableDescription));
		pSaveData->pTable[i].pent = NULL;
	}

	pSaveData->pBaseData = pSaveData->pCurrentData;
	pSaveData->size = 0;

	// Process SAVE_HEADER
	gEntityInterface.pfnSaveReadFields(pSaveData, "Save Header", pHeader, gSaveHeaderDescription, ARRAYSIZE(gSaveHeaderDescription));

	pSaveData->connectionCount = pHeader->connectionCount;
	pSaveData->time = pHeader->time;
	pSaveData->fUseLandmark = TRUE;
	VectorCopy(vec3_origin, pSaveData->vecLandmarkOffset);

	// Read adjacency list
	for (i = 0; i < pSaveData->connectionCount; i++)
		gEntityInterface.pfnSaveReadFields(pSaveData, "ADJACENCY", &(pSaveData->levelList[i]), gAdjacencyDescription, ARRAYSIZE(gAdjacencyDescription));

	if (updateGlobals)
	{
		for (i = 0; i < MAX_LIGHTSTYLES; i++)
			sv.lightstyles[i] = NULL;
	}
	for (i = 0; i < pHeader->lightStyleCount; i++)
	{
		gEntityInterface.pfnSaveReadFields(pSaveData, "LIGHTSTYLE", &light, gLightstyleDescription, ARRAYSIZE(gLightstyleDescription));
		if (updateGlobals && light.index >= 0 && light.index < MAX_LIGHTSTYLES)
		{
			char* style = (char*)Hunk_AllocName(strlen(light.style) + 1, "LightStyle");

			strcpy(style, light.style);
			sv.lightstyles[light.index] = style;
		}
	}
}

/*
==================
EntityPatchWrite

Write out the list of entities that are no longer in the save file for this level
(they've been moved to another level)
==================
*/
int EntityPatchWrite( SAVERESTOREDATA* pSaveData, const char* level )
{
	char			name[MAX_OSPATH];
	MemFile* pFile;
	int				i, size, written;

	sprintf(name, "%s%s.HL3", Host_SaveGameDirectory(), level);
	COM_FixSlashes(name);

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);

	pFile = MemFS_Open(name, "wb");
	if (!pFile)
	{
		Jade_PopMemoryHint();
		return FALSE;
	}

	size = 0;
	for (i = 0; i < pSaveData->tableCount; i++)
	{
		if (pSaveData->pTable[i].flags & FENTTABLE_REMOVED)
			size++;
	}
	// Patch count
	written = MemFS_Write(&size, sizeof(int), 1, pFile) == sizeof(int);
	for (i = 0; written && i < pSaveData->tableCount; i++)
	{
		if (pSaveData->pTable[i].flags & FENTTABLE_REMOVED)
			written = MemFS_Write(&i, sizeof(int), 1, pFile) == sizeof(int);
	}
	MemFS_Close(pFile);
	Jade_PopMemoryHint();

	if (written)
		MemFS_MoveFileToLongTerm(name);
	else
		MemFS_Remove(name);

	return written;
}

/*
==================
EntityPatchRead

Read the list of entities that are no longer in the save file for this level (they've been moved to another level)
 and correct the table
==================
*/
void EntityPatchRead( SAVERESTOREDATA* pSaveData, const char* level )
{
	char			name[128];
	MemFile* pFile;
	int				i, size, entityId;

	sprintf(name, "%s%s.HL3", Host_SaveGameDirectory(), level);
	COM_FixSlashes(name);

	pFile = MemFS_Open(name, "rb");
	if (pFile)
	{
		// Patch count
		MemFS_Read(&size, sizeof(int), 1, pFile);
		for (i = 0; i < size; i++)
		{
			MemFS_Read(&entityId, sizeof(int), 1, pFile);
			if (entityId >= 0 && entityId < pSaveData->tableCount)
				pSaveData->pTable[entityId].flags = FENTTABLE_REMOVED;
		}
		MemFS_Close(pFile);
	}
}

/*
==================
LoadGamestate

Loads game state
==================
*/
int LoadGamestate( const char* level, int createPlayers )
{
	int             i;
	SAVE_HEADER		header;
	SAVERESTOREDATA* pSaveData;
	edict_t* pent;

	pSaveData = LoadSaveData(level);
	if (!pSaveData)		// Couldn't load the file
		return 0;

	ParseSaveTables(pSaveData, &header, TRUE);
	EntityPatchRead(pSaveData, level);
	Cvar_SetValue("skill", header.skillLevel);
	strcpy(sv.name, header.mapName);

	Cvar_Set("sv_skyname", header.skyName);
	Cvar_SetValue("cl_skycolor_r", header.skyColor_r);
	Cvar_SetValue("cl_skycolor_g", header.skyColor_g);
	Cvar_SetValue("cl_skycolor_b", header.skyColor_b);
	Cvar_SetValue("cl_skyvec_x", header.skyVec_x);
	Cvar_SetValue("cl_skyvec_y", header.skyVec_y);
	Cvar_SetValue("cl_skyvec_z", header.skyVec_z);

	// Create entity list
	for (i = 0; i < pSaveData->tableCount; i++)
	{
		ENTITYTABLE* table;

		table = &pSaveData->pTable[i];
		pent = NULL;

		if (table->classname && table->size && !(table->flags & FENTTABLE_REMOVED))
		{
			if (table->id)
			{
				if (table->id < svs.maxclients + 1)
				{
					if (!(table->flags & FENTTABLE_PLAYER))
						Sys_Error("ENTITY IS NOT A PLAYER: %d\n", i);

					pent = svs.clients[table->id - 1].edict;
					if (createPlayers && pent)
						EntityInit(pent, table->classname);
					else
						pent = NULL;
				}
				else
				{
					pent = CreateNamedEntity(table->classname);
				}
			}
			else
			{
				pent = sv.edicts;
				EntityInit(pent, table->classname);
			}
		}

		table->pent = pent;
	}

	for (i = 0; i < pSaveData->tableCount; i++)
	{
		ENTITYTABLE* table;

		table = &pSaveData->pTable[i];

		pSaveData->currentIndex = i;
		pSaveData->size = table->location;
		pSaveData->pCurrentData = pSaveData->pBaseData + table->location;

		if (table->pent)
		{
			if (gEntityInterface.pfnRestore(table->pent, pSaveData, FALSE) < 0)
			{
				ED_Free(table->pent);
				table->pent = NULL;
			}
			else
			{
				// force the entity to be relinked
				SV_LinkEdict(table->pent, FALSE);
			}
		}
	}

	SaveExit(pSaveData);
	sv.time = header.time;
	// SUCCESS!
	return 1;
}

/*
==================
EntryInTable

Find all occurances of the map in the adjacency table
==================
*/
int EntryInTable( SAVERESTOREDATA* pSaveData, const char* pMapName, int index )
{
	int i;

	for (i = index + 1; i < pSaveData->connectionCount; i++)
	{
		if (!strcmp(pSaveData->levelList[i].mapName, pMapName))
			return i;
	}

	return -1;
}

/*
==============
LandmarkOrigin
==============
*/
void LandmarkOrigin( SAVERESTOREDATA* pSaveData, float* output, const char* pLandmarkName )
{
	int i;

	for (i = 0; i < pSaveData->connectionCount; i++)
	{
		if (!strcmp(pSaveData->levelList[i].landmarkName, pLandmarkName))
		{
			VectorCopy(pSaveData->levelList[i].vecLandmarkOrigin, output);
			return;
		}
	}

	VectorCopy(vec3_origin, output);
}

/*
==================
EntityInSolid

Some moved edicts on the next level can stuck outside the world, find and remove them
==================
*/
int EntityInSolid( edict_t* pent )
{
	vec3_t point;

	// always go through if we are attached to the client
	if (pent->v.movetype == MOVETYPE_FOLLOW && pent->v.aiment && (pent->v.aiment->v.flags & FL_CLIENT))
		return 0;

	point[0] = (pent->v.absmin[0] + pent->v.absmax[0]) * 0.5f;
	point[1] = (pent->v.absmin[1] + pent->v.absmax[1]) * 0.5f;
	point[2] = (pent->v.absmin[2] + pent->v.absmax[2]) * 0.5f;

	if (SV_PointContents(point) == CONTENTS_SOLID)
		return TRUE;

	return FALSE;
}

/*
==================
CreateEntityList
==================
*/
int CreateEntityList( SAVERESTOREDATA* pSaveData, int levelMask )
{
	int         i;
	int         movedCount = 0;
	int         active;
	edict_t* pent;
	ENTITYTABLE* table;

	for (i = 0; i < pSaveData->tableCount; i++)
	{
		pent = NULL;
		table = &pSaveData->pTable[i];

		if (table->classname && table->size && table->id > 0)
		{
			active = (table->flags & levelMask) != 0;

			if (table->id < svs.maxclients + 1)
			{
				pent = svs.clients[table->id - 1].edict;

				if (active)
				{
					if (!(table->flags & FENTTABLE_PLAYER))
						Sys_Error("ENTITY IS NOT A PLAYER: %d\n", i);

					if (svs.clients[table->id - 1].active && pent)
						EntityInit(pent, table->classname);
					else
						pent = NULL;
				}
			}
			else
			{
				if (active)
					pent = CreateNamedEntity(table->classname);
			}
		}

		table->pent = pent;
	}

	// Now spawn entities
	for (i = 0; i < pSaveData->tableCount; i++)
	{
		table = &pSaveData->pTable[i];

		pSaveData->currentIndex = i;
		pSaveData->size = table->location;
		pSaveData->pCurrentData = pSaveData->pBaseData + table->location;

		if (table->pent)
		{
			active = (table->flags & levelMask) != 0;

			if (active)
			{
				if (table->flags & FENTTABLE_GLOBAL)
				{
					Con_DPrintf("Merging changes for global: %s\n", gGlobalVariables.pStringBase + table->classname);

					// Pass the "global" flag to the DLL to indicate this entity should only override
					// a matching entity, not be spawned
					gEntityInterface.pfnRestore(table->pent, pSaveData, TRUE);
					ED_Free(table->pent);
				}
				else
				{
					Con_DPrintf("Transferring %s (%d)\n", gGlobalVariables.pStringBase + table->classname, NUM_FOR_EDICT(table->pent));

					if (gEntityInterface.pfnRestore(table->pent, pSaveData, FALSE) < 0)
					{
						ED_Free(table->pent);
					}
					else
					{
						SV_LinkEdict(table->pent, FALSE);

						if (!(table->flags & FENTTABLE_PLAYER) && EntityInSolid(table->pent))
						{
							// this can happen during normal processing - PVS is just a guess,
							// some map areas won't exist in the new map
							Con_DPrintf("Suppressing %s\n", gGlobalVariables.pStringBase + table->classname);
							ED_Free(table->pent);
						}
						else
						{
							table->flags = FENTTABLE_REMOVED;
							movedCount++;
						}
					}
				}
			}
		}
	}

	return movedCount;
}

/*
==================
LoadAdjacentEntities

==================
*/
void LoadAdjacentEntities( const char* pOldLevel, const char* pLandmarkName )
{
	SAVERESTOREDATA currentLevelData, *pSaveData;
	int				i, test, flags, index, movedCount = 0;
	SAVE_HEADER		header;
	vec3_t			landmarkOrigin;

	memset(&currentLevelData, 0, sizeof(currentLevelData));
	gGlobalVariables.pSaveData = &currentLevelData;
	gEntityInterface.pfnParmsChangeLevel();

	for (i = 0; i < currentLevelData.connectionCount; i++)
	{
		for (test = 0; test < i; test++)
		{
			// Only do maps once
			if (!strcmp(currentLevelData.levelList[i].mapName, currentLevelData.levelList[test].mapName))
				break;
		}
		// Map was already in the list
		if (test < i)
			continue;

		pSaveData = LoadSaveData(currentLevelData.levelList[i].mapName);

		if (pSaveData)
		{
			ParseSaveTables(pSaveData, &header, FALSE);
			EntityPatchRead(pSaveData, currentLevelData.levelList[i].mapName);
			pSaveData->time = sv.time;// - header.time;
			pSaveData->fUseLandmark = TRUE;
			flags = 0;
			LandmarkOrigin(&currentLevelData, landmarkOrigin, pLandmarkName);
			LandmarkOrigin(pSaveData, pSaveData->vecLandmarkOffset, pLandmarkName);
			VectorSubtract(landmarkOrigin, pSaveData->vecLandmarkOffset, pSaveData->vecLandmarkOffset);
			if (!strcasecmp(currentLevelData.levelList[i].mapName, pOldLevel))
				flags = FENTTABLE_PLAYER;

			index = -1;
			while (1)
			{
				index = EntryInTable(pSaveData, sv.name, index);
				if (index < 0)
					break;
				flags |= (1 << index);
			}

			if (flags)
				movedCount = CreateEntityList(pSaveData, flags);

			// If ents were moved, rewrite entity table to save file
			if (movedCount)
				EntityPatchWrite(pSaveData, currentLevelData.levelList[i].mapName);

			SaveExit(pSaveData);
		}
	}
	gGlobalVariables.pSaveData = NULL;
}

/*
==================
Host_WriteRestore
==================
*/
void Host_WriteRestore( sizebuf_t* message )
{
	SAVERESTOREDATA currentLevelData;
	char			name[MAX_OSPATH];
	int				i;

	memset(&currentLevelData, 0, sizeof(currentLevelData));
	gGlobalVariables.pSaveData = &currentLevelData;
	gEntityInterface.pfnParmsChangeLevel();

	MSG_WriteByte(message, svc_restore);
	sprintf(name, "%s%s.HL2", Host_SaveGameDirectory(), sv.name);
	COM_FixSlashes(name);
	MSG_WriteString(message, name);
	MSG_WriteByte(message, currentLevelData.connectionCount);
	for (i = 0; i < currentLevelData.connectionCount; i++)
		MSG_WriteString(message, currentLevelData.levelList[i].mapName);

	gGlobalVariables.pSaveData = NULL;
}

/*
==================
DirectoryCopy

==================
*/
int DirectoryCopy( const char* pPath, MemFile* pFile )
{
	int				findfn;
	int				fileSize, written;
	MemFile* pCopy;
	char			szName[MAX_OSPATH], fileName[MAX_OSPATH];

	memset(fileName, 0, sizeof(fileName));
	findfn = MemFS_FindFirst(pPath, fileName);
	if (findfn == -1)
		return TRUE;

	written = TRUE;
	do
	{
		if (!strstr(fileName, ".HL1"))
		{
			strcpy(szName, fileName);
			COM_FixSlashes(szName);
			pCopy = MemFS_Open(szName, "rb");
			if (!pCopy)
			{
				written = FALSE;
				break;
			}

			fileSize = MemFS_Size(pCopy);
			written = MemFS_Write(fileName, sizeof(char), MAX_OSPATH, pFile) == MAX_OSPATH		// Filename can only be as long as a map name + extension
				&& MemFS_Write(&fileSize, sizeof(int), 1, pFile) == sizeof(int)
				&& MemFS_Write(MemFS_Buffer(pCopy), fileSize, 1, pFile) == fileSize;
			MemFS_Close(pCopy);

			if (!written)
				break;
		}

		memset(fileName, 0, sizeof(fileName));

		// Any more save files?
	} while (MemFS_FindNext(findfn, fileName));

	MemFS_FindClose(findfn);

	return written;
}

/*
==================
DirectoryExtract

==================
*/
void DirectoryExtract( MemFile* pFile, int fileCount )
{
	int				i, fileSize;
	MemFile* pCopy;
	char			szName[MAX_OSPATH], fileName[MAX_OSPATH];

	for (i = 0; i < fileCount; i++)
	{
		MemFS_Read(fileName, sizeof(char), MAX_OSPATH, pFile);		// Filename can only be as long as a map name + extension
		MemFS_Read(&fileSize, sizeof(int), 1, pFile);
		fileName[sizeof(fileName) - 1] = 0;
		strcpy(szName, fileName);
		COM_FixSlashes(szName);

		Jade_PushMemoryHint();
		Jade_SetMemoryHint(MEMORY_LONG_LIVED);

		MemFS_Create(szName, fileSize);
		pCopy = MemFS_Open(szName, "wb");
		if (pCopy)
		{
			MemFS_Copy(pFile, pCopy, fileSize);
			MemFS_Close(pCopy);
		}

		Jade_PopMemoryHint();

		if (!pCopy)
			MemFS_Seek(pFile, fileSize, SEEK_CUR);
	}
}

/*
==================
DirectoryCount

==================
*/
int DirectoryCount( const char* pPath )
{
	int count;
	int				findfn;
	char			szName[MAX_OSPATH];

	count = 0;
	findfn = MemFS_FindFirst(pPath, szName);
	if (findfn == -1)
		return count;

	do
	{
		if (!strstr(szName, ".HL1"))
			count++;
		// Any more save files
	} while (MemFS_FindNext(findfn, szName));
	MemFS_FindClose(findfn);

	return count;
}

/*
==================
DirectoryClear

==================
*/
void DirectoryClear( const char* pPath )
{
	char			szName[MAX_OSPATH];
	int				findfn;

	findfn = MemFS_FindFirst(pPath, szName);
	if (findfn == -1)
		return;

	do
	{
		// Delete the temporary save file
		MemFS_Remove(szName);

		// Any more save files
	} while (MemFS_FindNext(findfn, szName));
	MemFS_FindClose(findfn);
}

/*
==================
Host_ClearSaveDirectory

==================
*/
void Host_ClearSaveDirectory( void )
{
	char			szName[MAX_OSPATH];

	sprintf(szName, "%s*.HL?", Host_SaveGameDirectory());
	COM_FixSlashes(szName);
	DirectoryClear(szName);

	MemFS_MoveMatchesToLongTerm("*.sav");
}

/*
======================
Host_ClearGameState
======================
*/
void Host_ClearGameState( void )
{
	S_StopAllSounds(TRUE, 0);
	Host_ClearSaveDirectory();
	gEntityInterface.pfnResetGlobalState();
}

/*
==================
Host_Changelevel2_f

Changing levels within a unit, uses save/restore
==================
*/
void Host_Changelevel2_f( void )
{
	char	level[MAX_QPATH];
	char	oldlevel[MAX_QPATH];
	char	_startspot[MAX_QPATH];
	char	*startspot;
	qboolean newUnit;

	giActive = DLL_TRANS;

	newUnit = FALSE;

	if (Cmd_Argc() < 2)
	{
		Con_Printf("changelevel2 <levelname> : continue game on a new level in the unit\n");
		return;
	}

	if (!sv.active || sv.paused)
	{
		Con_Printf("Only the server may changelevel\n");
		return;
	}

	SCR_BeginLoadingPlaque(0);

	// stop sounds (especially looping!)
	S_StopAllSounds(TRUE, 0);
	Pad_ClearActuators();

	strncpy(level, Cmd_Argv(1), sizeof(level) - 1);
	level[sizeof(level) - 1] = 0;
	if (Cmd_Argc() == 2)
	{
		startspot = NULL;
	}
	else
	{
		strncpy(_startspot, Cmd_Argv(2), sizeof(_startspot) - 1);
		_startspot[sizeof(_startspot) - 1] = 0;
		if (_startspot[0] == '\0')
			startspot = NULL;
		else
			startspot = _startspot;
	}

	strcpy(oldlevel, sv.name);

	// save the current level's state
	Host_SaveLevelState(oldlevel);

	if (!SV_SpawnServer(level, startspot))
	{
		Sys_Error("Couldn't load map %s\n", level);
		return;
	}

	// try to restore the new level
	if (!LoadGamestate(level, FALSE))
	{
		newUnit = TRUE;
		SV_LoadEntities();
	}

	LoadAdjacentEntities(oldlevel, startspot);

	PauseMenu_ResetNotices();

	sv_canpause = FALSE;
	sv.loadgame = TRUE;
	sv.paused = TRUE;		// pause until all clients connect
	gGlobalVariables.time = sv.time;

	if (newUnit && sv_newunit.value)
		Host_ClearSaveDirectory();

	SV_ActivateServer(FALSE);
}

/*
==============
Host_Version_f
==============
*/
void Host_Version_f( void )
{
	Con_Printf("Protocol version %i\nExe version %s\n", net_protocol, gpszVersionString);
	Con_Printf("Exe build: " __TIME__ " " __DATE__ " (%i)\n", build_number());
}

/*
==================
Host_FullInfo_f

Allow clients to change userinfo
==================
*/
void Host_FullInfo_f( void )
{
	char	key[512];
	char	value[512];
	char* o;
	const char* s;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("fullinfo <complete info string>\n");
		return;
	}

	s = Cmd_Argv(1);
	if (*s == '\\')
		s++;
	while (*s)
	{
		o = key;
		while (*s && *s != '\\' && o < key + sizeof(key) - 1)
			*o++ = *s++;
		*o = 0;

		if (!*s)
		{
			Con_Printf("MISSING VALUE\n");
			return;
		}

		o = value;
		s++;
		while (*s && *s != '\\' && o < value + sizeof(value) - 1)
			*o++ = *s++;
		*o = 0;

		if (*s)
			s++;

		if (cmd_source == src_command)
		{
			Info_SetValueForKey(cls[0].userinfo, key, value, sizeof(cls[0].userinfo));
			Cmd_ForwardToServer();
			return;
		}

		Info_SetValueForKey(host_client->userinfo, key, value, sizeof(host_client->userinfo));
		host_client->sendinfo = TRUE;
	}
}

/*
==================
Host_SetInfo_f

Allow clients to change userinfo
==================
*/
void Host_SetInfo_f( void )
{
	int		id;

	id = atoi(Cmd_Argv(1));
	if (Cmd_Argc() == 2)
	{
		if (id >= 0 && id < MAX_LOCAL_CLIENTS)
			Info_Print(cls[id].userinfo);
		return;
	}

	if (Cmd_Argc() != 4)
	{
		Con_Printf("usage: setinfo [ <client id> <key> <value> ]\n");
		return;
	}

	if (cmd_source == src_command)
	{
		if (id < 0 || id >= MAX_LOCAL_CLIENTS)
			return;

		Info_SetValueForKey(cls[id].userinfo, Cmd_Argv(2), Cmd_Argv(3), sizeof(cls[id].userinfo));
		if (id == 0)
			Cmd_ForwardToServer();
		else if (id == 1)
			Cmd_ForwardToServer2();
		return;
	}

	Info_SetValueForKey(host_client->userinfo, Cmd_Argv(2), Cmd_Argv(3), sizeof(host_client->userinfo));
	host_client->sendinfo = TRUE;
}

/*
============
Host_Say
============
*/
void Host_Say( qboolean teamonly )
{
	client_t* client;
	client_t* save;
	int		j;
	char* p;
	char	text[128];

	(void)teamonly;
	if (cls[0].state != ca_dedicated)
	{
		if (cmd_source == src_command)
			Cmd_ForwardToServer();  // this will only happen if the game engine handles the say command instead of the entity dll;  that shouldn't happen

		return;
	}

	if (Cmd_Argc() < 2)
		return;

	p = (char*)Cmd_Args();
	if (!p)
		return;

	save = host_client;

// remove quotes if present
	if (*p == '"')
	{
		p++;
		p[Q_strlen(p) - 1] = 0;
	}

	snprintf(text, sizeof(text) - 1, "%c<%s> ", 1, Cvar_VariableString("hostname"));

	if (strlen(p) >= 64)
		p[63] = 0;

	j = sizeof(text) - 2 - Q_strlen(text);  // -2 for /n and null terminator
	if ((int)strlen(p) > j)
		p[j] = 0;

	strcat(text, p);
	strcat(text, "\n");

	for (j = 0, client = svs.clients; j < svs.maxclients; j++, client++)
	{
		if (!client || !client->active || !client->spawned || client->fakeclient)
			continue;

		host_client = client;
		PF_MessageBegin_I(MSG_ONE, PF_RegUserMsg("SayText", -1), NULL, &sv.edicts[j + 1]);
		PF_WriteByte_I(0);
		PF_WriteString_I(text);
		PF_MessageEnd_I();
	}
	host_client = save;

	Sys_Printf("%s", &text[1]);
}

/*
============
Host_Say_f
============
*/
void Host_Say_f( void )
{
	Host_Say(FALSE);
}

/*
===============
Host_Say_Team_f
===============
*/
void Host_Say_Team_f( void )
{
	Host_Say(TRUE);
}

/*
============
Host_Tell_f
============
*/
void Host_Tell_f( void )
{
	client_t* client;
	client_t* save;
	int		j;
	char* p;
	char	text[64];

	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (Cmd_Argc() < 3)
		return;

	Q_strcpy(text, host_client->name);
	Q_strcat(text, ": ");

	p = (char*)Cmd_Args();
	if (!p)
		return;

// remove quotes if present
	if (*p == '"')
	{
		p++;
		p[Q_strlen(p) - 1] = 0;
	}

// check length & truncate if necessary
	j = sizeof(text) - 2 - Q_strlen(text);  // -2 for /n and null terminator
	if ((int)strlen(p) > j)
		p[j] = 0;

	strcat(text, p);
	strcat(text, "\n");

	save = host_client;
	for (j = 0, client = svs.clients; j < svs.maxclients; j++, client++)
	{
		if (!client->active || !client->spawned || client->fakeclient)
			continue;
		if (Q_strcasecmp(client->name, Cmd_Argv(1)))
			continue;
		host_client = client;
		SV_ClientPrintf("%s", text);
		break;
	}
	host_client = save;
}

/*
==================
Host_Kill_f
==================
*/
void Host_Kill_f( void )
{
	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (sv_player->v.health <= 0)
	{
		SV_ClientPrintf("Can't suicide -- already dead!\n");
		return;
	}

	gGlobalVariables.time = sv.time;
	gEntityInterface.pfnClientKill(sv_player);
}

/*
============
Host_Pause_f
============
*/
void Host_Pause_f( void )
{
	int localClient = atoi(Cmd_Argv(1));

	if (cmd_source == src_command)
	{
		if (sv_canpause == 1 && sv.paused)
		{
			key_dest = key_game;
			if ((unsigned int)localClient < PAD_PORTS)
				padFrontendNotice[localClient] = 1;
			PauseMenu_Close();
			CD_ResumeMusic();
		}
		if (localClient == 0)
			Cmd_ForwardToServer();
		else if (localClient == 1)
			Cmd_ForwardToServer2();
		return;
	}

	if (!pausable.value)
	{
		if (host_client && !host_client->fakeclient)
		{
			MSG_WriteByte(&host_client->netchan.message, svc_print);
			MSG_WriteString(&host_client->netchan.message, "Pause not allowed.\n");
		}
		return;
	}
	if (sv_canpause != 1)
		return;

	sv.paused ^= 1;
	if (sv.paused)
	{
		PauseMenu_Open(localClient);
		Pad_PauseActuators();
		CD_PauseMusic();
		key_dest = key_frontend2;
	}
	else
	{
		key_dest = key_game;
		Pad_ResumeActuators();
	}
	MSG_WriteByte(&sv.reliable_datagram, svc_setpause);
	MSG_WriteByte(&sv.reliable_datagram, sv.paused);
}

//============================================================================

/*
==================
Host_PreSpawn_f
==================
*/
void Host_PreSpawn_f( void )
{
	int i;
	char text[64];

	if (cmd_source == src_command)
	{
		Con_Printf("prespawn is not valid from the console\n");
		return;
	}

	if (host_client->spawned)
	{
		Con_Printf("prespawn not valid -- already spawned\n");
		return;
	}

	// handle the case of a level changing while a client was connecting
	if (atoi(Cmd_Argv(1)) != svs.spawncount)
	{
		Con_Printf("SV_PreSpawn_f from different level\n");
		SV_New_f();
		return;
	}

	i = atoi(Cmd_Argv(2));
	if (i < 0 || i >= sv.num_signon_buffers)
		i = 0;

	SZ_Write(&host_client->netchan.message, sv.signon_buffers[i], sv.signon_sizes[i]);
	i++;

	if (i == sv.num_signon_buffers)
	{
		MSG_WriteByte(&host_client->netchan.message, svc_signonnum);
		MSG_WriteByte(&host_client->netchan.message, 1);
		host_client->sendsignon = TRUE;
	}
	else
	{
		MSG_WriteByte(&host_client->netchan.message, svc_stufftext);
		snprintf(text, sizeof(text), host_client - svs.clients == 1 ? "cmd2 prespawn %i %i\n" : "cmd prespawn %i %i\n",
			svs.spawncount, i);
		MSG_WriteString(&host_client->netchan.message, text);
	}
}

/*
==================
Host_Spawn_f
==================
*/
void Host_Spawn_f( void )
{
	int		i;
	client_t	*client;
	edict_t	*ent;

	if (cmd_source == src_command)
	{
		Con_Printf("spawn is not valid from the console\n");
		return;
	}

	if (!host_client->connected)
	{
		Con_Printf("Spawn not valid -- already spawned\n");
		return;
	}

	if (atoi(Cmd_Argv(1)) != svs.spawncount)
	{
		Con_Printf("SV_Spawn_f from different level\n");
		SV_New_f();
		return;
	}

// run the entrance script
	if (sv.loadgame)
	{	// loaded games are fully inited already
		// if this is the last client to be connected, unpause
		sv.paused = FALSE;
		sv_canpause = TRUE;
	}
	else
	{
		// set up the edict
		ent = host_client->edict;

		// we're spawning
		sv.state = ss_loading;

		ReleaseEntityDLLFields(ent);
		memset(&ent->v, 0, sizeof(ent->v));
		ent->v.pContainingEntity = ent;
		ent->v.colormap = NUM_FOR_EDICT(ent);
		ent->v.netname = host_client->name - gGlobalVariables.pStringBase;

		// make sure the time is set
		gGlobalVariables.time = sv.time;

		// call the spawn function
		gEntityInterface.pfnClientPutInServer(sv_player);

		// all setup is completed, any further precache statements are errors
		sv.state = ss_active;
	}

// send all current names, colors, and frag counts
	SZ_Clear(&host_client->netchan.message);

// send time of update
	MSG_WriteByte(&host_client->netchan.message, svc_time);
	MSG_WriteFloat(&host_client->netchan.message, sv.time);

	for (i = 0, client = svs.clients; i < svs.maxclients; i++, client++)
		SV_FullClientUpdate(client, &host_client->netchan.message);

// send all current light styles
	for (i = 0; i < MAX_LIGHTSTYLES; i++)
	{
		MSG_WriteByte(&host_client->netchan.message, svc_lightstyle);
		MSG_WriteByte(&host_client->netchan.message, (char)i);
		MSG_WriteString(&host_client->netchan.message, sv.lightstyles[i] ? sv.lightstyles[i] : "");
	}

//
// send a fixangle
// Never send a roll angle, because savegames can catch the server
// in a state where it is expecting the client to correct the angle
// and it won't happen if the game was just loaded, so you wind up
// with a permanent head tilt
	ent = &sv.edicts[1 + (host_client - svs.clients)];
	MSG_WriteByte(&host_client->netchan.message, svc_setangle);
	for (i = 0; i < 2; i++)
		MSG_WriteHiresAngle(&host_client->netchan.message, ent->v.v_angle[i]);
	MSG_WriteHiresAngle(&host_client->netchan.message, 0);

	SV_WriteClientdataToMessage(host_client, &host_client->netchan.message);

	MSG_WriteByte(&host_client->netchan.message, svc_signonnum);
	MSG_WriteByte(&host_client->netchan.message, 2);
	host_client->sendsignon = TRUE;

	if (sv.loadgame)
	{
		Host_WriteRestore(&host_client->netchan.message);

		// Reset
		sv.loadgame = FALSE;
	}
}

/*
==================
Host_Begin_f
==================
*/
void Host_Begin_f( void )
{
	if (cmd_source == src_command)
	{
		Con_Printf("begin is not valid from the console\n");
		return;
	}

	host_client->active = TRUE;
	host_client->connected = FALSE;
	host_client->netchan.frame_latency = 0.0f;
	host_client->netchan.frame_rate = 0.0f;
	host_client->netchan.drop_count = 0;
	host_client->netchan.good_count = 0;
	host_client->spawned = TRUE;
	memset(host_client->netchan.history, 0, sizeof(host_client->netchan.history));
}

//============================================================================

/*
==================
Host_Kick_f

Kicks a user off of the server
==================
*/
void Host_Kick_f( void )
{
	const char* who;
	const char* id;
	char* message = NULL;
	client_t* save;
	int		i, userid;
	qboolean	byNumber = FALSE;

	if (Cmd_Argc() < 2)
	{
		Con_Printf("usage:  kick < name > | < # userid >\n");
		return;
	}

	if (cmd_source == src_command)
	{
		if (!sv.active)
		{
			Cmd_ForwardToServer();
			return;
		}
	}
	else if (host_client->netchan.remote_address.type != NA_LOOPBACK)
	{
		SV_ClientPrintf("You can't 'kick' because you are not a server operator\n");
		return;
	}

	save = host_client;

	id = Cmd_Argv(1);
	if (id && id[0] == '#')
	{
		userid = Q_atoi(Cmd_Argc() > 2 ? Cmd_Argv(2) : id + 1);
		for (i = 0, host_client = svs.clients; i < svs.maxclients; i++, host_client++)
		{
			if (!host_client->active && !host_client->connected)
				continue;
			if (host_client->userid == userid)
				break;
		}
		byNumber = TRUE;
	}
	else
	{
		for (i = 0, host_client = svs.clients; i < svs.maxclients; i++, host_client++)
		{
			if (!host_client->active && !host_client->connected)
				continue;
			if (Q_strcasecmp(host_client->name, Cmd_Argv(1)) == 0)
				break;
		}
	}

	if (i < svs.maxclients)
	{
		if (cmd_source == src_command)
		{
			if (cls[0].state == ca_dedicated)
				who = "Console";
			else
				who = Info_ValueForKey(cls[0].userinfo, "name");
		}
		else
			who = save->name;

		// can't kick yourself!
		if (host_client->netchan.remote_address.type == NA_LOOPBACK)
		{
			Con_Printf("The local player cannot be kicked!\n");
			host_client = save;
			return;
		}

		if (Cmd_Argc() > 2)
		{
			message = COM_Parse((char*)Cmd_Args());
			if (message && byNumber)
			{
				if (*message)
					message++;						// skip the #
				while (*message == ' ')				// skip white space
					message++;
				if (strlen(message) >= strlen(Cmd_Argv(2)))
					message += Q_strlen(Cmd_Argv(2));	// skip the number
			}
			while (message && *message == ' ')
				message++;
		}
		if (message)
			SV_ClientPrintf("Kicked by %s: %s\n", who, message);
		else
			SV_ClientPrintf("Kicked by %s\n", who);
		SV_DropClient(host_client, FALSE);
	}

	host_client = save;
}

/*
===============================================================================

DEBUGGING TOOLS

===============================================================================
*/

/*
==================
FindViewthing

==================
*/
edict_t* FindViewthing( void )
{
	int		i;
	edict_t* e;

	for (i = 0; i < sv.num_edicts; i++)
	{
		e = &sv.edicts[i];
		if (!strcmp(gGlobalVariables.pStringBase + e->v.classname, "viewthing"))
			return e;
	}
	Con_Printf("No viewthing on map\n");
	return NULL;
}

/*
==================
Host_Viewmodel_f
==================
*/
void Host_Viewmodel_f( void )
{
	edict_t* e;
	model_t* m;

	e = FindViewthing();
	if (!e)
		return;

	m = Mod_ForName(Cmd_Argv(1), FALSE);
	if (!m)
	{
		Con_Printf("Can't load %s\n", Cmd_Argv(1));
		return;
	}

	e->v.frame = 0;
	cl[0].model_precache[(int)e->v.modelindex] = m;
}

/*
==================
Host_Viewframe_f
==================
*/
void Host_Viewframe_f( void )
{
	edict_t* e;
	int		f;
	model_t* m;

	e = FindViewthing();
	if (!e)
		return;
	m = cl[0].model_precache[(int)e->v.modelindex];
	if (!m)
		return;

	f = atoi(Cmd_Argv(1));
	if (f >= m->numframes)
		f = m->numframes - 1;

	e->v.frame = f;
}

void PrintFrameName( model_t* m, int frame )
{
}

/*
==================
Host_Viewnext_f
==================
*/
void Host_Viewnext_f( void )
{
	edict_t* e;
	model_t* m;

	e = FindViewthing();
	if (!e)
		return;
	m = cl[0].model_precache[(int)e->v.modelindex];
	if (!m)
		return;

	e->v.frame = e->v.frame + 1;
	if (e->v.frame >= m->numframes)
		e->v.frame = m->numframes - 1;

	PrintFrameName(m, e->v.frame);
}

/*
==================
Host_Viewprev_f
==================
*/
void Host_Viewprev_f( void )
{
	edict_t* e;
	model_t* m;

	e = FindViewthing();
	if (!e)
		return;
	m = cl[0].model_precache[(int)e->v.modelindex];
	if (!m)
		return;

	e->v.frame = e->v.frame - 1;
	if (e->v.frame < 0)
		e->v.frame = 0;

	PrintFrameName(m, e->v.frame);
}

/*
==================
Host_Interp_f

Enable frame interpolation
==================
*/
void Host_Interp_f( void )
{
	r_dointerp ^= 1;

	if (!r_dointerp)
		Con_Printf("Frame Interpolation OFF\n");
	else
		Con_Printf("Frame Interpolation ON\n");
}

/*
==================
SV_NextDownload_f
==================
*/
void SV_NextDownload_f( void )
{
	int		r;
	int		blocksize;
	int		block;
	int		size;

	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (!host_client->download)
		return;

	blocksize = 1024;
	if (host_client->customdownload)
		blocksize = host_client->downloadblocksize;

	r = host_client->downloadsize - host_client->downloadcount;
	if (r > blocksize)
		r = blocksize;
	block = host_client->downloadcount / blocksize;

	CRC32_ProcessBuffer(&host_client->downloadCRC, host_client->download + host_client->downloadcount, r);

	MSG_WriteByte(&host_client->netchan.message, svc_download);
	MSG_WriteShort(&host_client->netchan.message, r);
	MSG_WriteShort(&host_client->netchan.message, block);
	MSG_WriteLong(&host_client->netchan.message, host_client->downloadCRC);

	host_client->downloadcount += r;
	size = host_client->downloadsize;
	if (!size)
		size = 1;
	MSG_WriteByte(&host_client->netchan.message, host_client->downloadcount * 100 / size);
	SZ_Write(&host_client->netchan.message, host_client->download + host_client->downloadcount - r, r);

	if (host_client->downloadcount != host_client->downloadsize)
		return;

	COM_FreeFile(host_client->download);
	host_client->download = NULL;
	host_client->downloadblocksize = 1024;
	host_client->customdownload = FALSE;
}

/*
==================
SV_SetupResume
==================
*/
int SV_SetupResume( int block, CRC32_t crc )
{
	CRC32_t	crcFile;
	int		size;

	if (block < 0 || block > INT_MAX / 1024)
		return FALSE;

	if (host_client->customdownload)
		return FALSE;

	size = block * 1024;
	if (host_client->downloadsize < size)
		return FALSE;

	CRC32_Init(&crcFile);
	CRC32_ProcessBuffer(&crcFile, host_client->download, size);
	crcFile = CRC32_Final(crcFile);
	if (crcFile != crc)
		return FALSE;

	host_client->downloadCRC = crcFile;
	host_client->downloadresume = TRUE;
	host_client->downloadcount = size;
	return TRUE;
}

//============================================================================

/*
==================
Master_SetMaster_f

==================
*/
void Master_SetMaster_f( void )
{
	char	szAddress[128];
	const char* cmd, *name, *portname;
	master_t* master, **link;
	netadr_t adr;
	int		i, port = PORT_MASTER;

	if (Cmd_Argc() < 2 || Cmd_Argc() > 4)
	{
		Con_Printf("Usage:\nSetmaster <add | remove | enable | disable> <IP:port>\n");
		if (!gMasterList)
		{
			Con_Printf("Current:  None\n");
			return;
		}
		Con_Printf("Current:\n");
		for (i = 1, master = gMasterList; master; i++, master = master->next)
			Con_Printf("  %i:  %s\n", i, NET_AdrToString(master->adr));
		return;
	}

	cmd = Cmd_Argv(1);
	if (!cmd || !cmd[0])
		return;

	if (!strcasecmp(cmd, "disable"))
	{
		gfNoMasterServer = TRUE;
		return;
	}
	if (!strcasecmp(cmd, "enable"))
	{
		gfNoMasterServer = FALSE;
		return;
	}
	if (strcasecmp(cmd, "add") && strcasecmp(cmd, "remove"))
	{
		Con_Printf("Setmaster:  Unknown command %s\n", cmd);
		return;
	}

	name = Cmd_Argv(2);
	if (Cmd_Argc() == 4)
	{
		portname = Cmd_Argv(3);
		if (portname && portname[0] && atoi(portname))
			port = atoi(portname);
	}
	snprintf(szAddress, sizeof(szAddress), "%s:%i", name, port);

	if (!NET_StringToAdr(szAddress, &adr))
	{
		Con_Printf(" Invalid address \"%s\", setmaster command ignored\n", szAddress);
		return;
	}

	Master_Init();
	if (!strcasecmp(cmd, "add"))
	{
		Master_AddServer(&adr);
		gfNoMasterServer = FALSE;
		Con_Printf("Adding master at %s\n", NET_AdrToString(adr));
		return;
	}

	if (!gMasterList)
	{
		Con_Printf("Can't remove master, list is empty\n");
		return;
	}

	for (link = &gMasterList; *link; link = &(*link)->next)
	{
		if (NET_CompareAdr((*link)->adr, adr))
		{
			master = *link;
			*link = master->next;
			free(master);
			return;
		}
	}
	Con_Printf("Can't remove master %s, not in list\n", NET_AdrToString(adr));
}

/*
==================
Master_Heartbeat_f
==================
*/
void Master_Heartbeat_f( void )
{
	master_t* master;

	for (master = gMasterList; master; master = master->next)
		master->last_sent = -9999.0f;
}

/*
=========================
Host_EnsureStatusToggle_f
=========================
*/
void Host_EnsureStatusToggle_f( void )
{
	Jade_ToggleMemoryCheck();
}

/*
===============
Host_MemFSDir_f
===============
*/
void Host_MemFSDir_f( void )
{
}

/*
===============
Host_PrintTOC_f
===============
*/
void Host_PrintTOC_f( void )
{
}

/*
=================
Host_PingServer_f
=================
*/
void Host_PingServer_f( void )
{
}

/*
=============
Host_Notify_f
=============
*/
void Host_Notify_f( void )
{
	UI_Activate();
}

/*
==================
SV_RequestResourceList_f
==================
*/
void SV_RequestResourceList_f( void )
{
	int		index;

	if (Cmd_Argc() != 3)
	{
		Con_Printf("Invalid resource request\n");
		return;
	}
	if (atoi(Cmd_Argv(1)) != svs.spawncount)
	{
		Con_Printf("Resource request with mismatched servercount\n");
		return;
	}
	index = atoi(Cmd_Argv(2));
	if (index < 0)
	{
		Con_Printf("Resource request with bogus starting index %i\n", index);
		return;
	}
	if (!host_client)
		return;

	MSG_WriteByte(&host_client->netchan.message, svc_resourcerequest);
	MSG_WriteLong(&host_client->netchan.message, svs.spawncount);
	MSG_WriteLong(&host_client->netchan.message, index);
}

/*
==================
SV_AllowDownload_f

==================
*/
void SV_AllowDownload_f( void )
{
	sv_allowdownload.value = sv_allowdownload.value ? 0 : 1;
	if (sv_allowdownload.value)
		Con_Printf("Server downloading enabled.\n");
	else
		Con_Printf("Server downloading disabled.\n");
}

/*
================
SV_AllowUpload_f
================
*/
void SV_AllowUpload_f( void )
{
	sv_allowupload.value = sv_allowupload.value ? 0 : 1;
	if (sv_allowupload.value)
		Con_Printf("Server uploading enabled.\nMax. upload size is %i", (int)sv_upload_maxsize.value);
	else
		Con_Printf("Server uploading disabled.\n");
}

/*
==================
SV_DownloadBlockSize

==================
*/
int SV_DownloadBlockSize( client_t* cl )
{
	if (!cl)
		return 64;
	if (!cl->active)
		return 128;
	if (cl->netchan.rate == 0.0f)
		return 64;
	if (cl->netchan.rate > 9900.0f)
		return 256;
	if (cl->netchan.rate > 4900.0f)
		return 192;
	if (cl->netchan.rate > 3400.0f)
		return 128;
	return 64;
}

void SV_FailDownload( int reason );

/*
==================
SV_BeginDownload_f

==================
*/
void SV_BeginDownload_f( void )
{
	const char* name;

	if (cmd_source == src_command)
		return;

	if (Cmd_Argc() < 2)
		return;

	name = Cmd_Argv(1);
	if (!name || !name[0])
		return;

	if (strstr(name, "..") || !sv_allowdownload.value)
	{
		SV_FailDownload(-1);
		return;
	}

	if (host_client->download)
	{
		COM_FreeFile(host_client->download);
		host_client->download = NULL;
	}

	if (strlen(name) == 36 && !strncasecmp(name, "!MD5", 4))
	{
		host_client->customdownload = TRUE;
		host_client->downloadblocksize = SV_DownloadBlockSize(host_client);
	}
	else
	{
		host_client->downloadsize = COM_PackedFileSize(name);
		if (host_client->downloadsize != -1)
			host_client->download = COM_LoadFile(name, 5, NULL);
		host_client->downloadblocksize = 1024;
		host_client->customdownload = FALSE;
	}

	host_client->downloadcount = 0;
	if (host_client->downloadsize == -1 || !host_client->download)
	{
		SV_FailDownload(-2);
		return;
	}

	host_client->downloadresume = FALSE;
	CRC32_Init(&host_client->downloadCRC);

	if (Cmd_Argc() == 4)
		SV_SetupResume(atoi(Cmd_Argv(2)), strtoul(Cmd_Argv(3), NULL, 10));

	SV_NextDownload_f();
	Con_DPrintf("Downloading %s to %s\n", name, host_client->name);
}

/*
============
SV_Info_f
============
*/
void SV_Info_f( void )
{
	if (Cmd_Argc() != 2)
	{
		Con_Printf("Usage: info <userid>\n");
		return;
	}
	if (SV_SetPlayer(atoi(Cmd_Argv(1))))
		Info_Print(host_client->userinfo);
}

/*
============
SV_Keys_f
============
*/
void SV_Keys_f( void )
{
	client_t* client;
	int		i;

	if (!sv.active)
	{
		Con_Printf("Not running a server\n");
		return;
	}

	Con_Printf("CD Keys =================\n");
	for (i = 0, client = svs.clients; i < svs.maxclients; i++, client++)
	{
		if (!client->active && !client->connected && !client->spawned)
			continue;
		if (client->fakeclient)
			continue;
		Con_Printf("%3i %s : %s\n", i + 1, client->name, client->hashedcdkey);
	}
	Con_Printf("==========================\n");
}

/*
==============================
Host_EndSection

Signals the engine that a section has ended
Possible values:
	_oem_end_training
	_oem_end_logo
	_oem_end_demo
	_end_decay
	_end_deathmatch
==============================
*/
void Host_EndSection( const char* pszSection )
{
	giActive = DLL_CLOSE;
	giSubState = ENG_NORMAL;
	giStateInfo = STATE_ENDTRAINING;

	if (!pszSection || !pszSection[0])
		Con_Printf(" endsection with no arguments\n");
	else
	{
		if (!strcasecmp(pszSection, "_oem_end_training"))
			giStateInfo = STATE_ENDTRAINING;
		else if (!strcasecmp(pszSection, "_oem_end_logo"))
			giStateInfo = STATE_ENDLOGO;
		else if (!strcasecmp(pszSection, "_oem_end_demo"))
			giStateInfo = STATE_ENDDEMO;
		else if (!strcasecmp(pszSection, "_end_decay"))
			giStateInfo = STATE_ENDDECAY;
		else if (!strcasecmp(pszSection, "_end_deathmatch"))
			giStateInfo = STATE_ENDDEATHMATCH;
		else
			Con_DPrintf(" endsection with unknown Section keyvalue\n");
	}

	if (host_numclients == 2)
		Cbuf_AddText("\ndisconnect 0;disconnect 1\n");
	else
		Cbuf_AddText("\ndisconnect 0\n");
}

/*
============
Host_WC_f
============
*/
void Host_WC_f( void )
{
	Con_DPrintf("'WC' is only available under the Windows OS\n");
}

/*
==================
Host_KillServer_f

==================
*/
void Host_KillServer_f( void )
{
	if (cmd_source == src_command)
	{
		Cmd_ForwardToServer();
		return;
	}

	if (cls[0].state != ca_dedicated)
	{
		CL_Disconnect(0);
		if (sv.active)
			Host_ShutdownServer(FALSE);
		return;
	}

	if (sv.active)
		Host_ShutdownServer(FALSE);

	if (cls[0].state != ca_dedicated)
		NET_Config(FALSE);
}

/*
============
Host_CRC_f
============
*/
void Host_CRC_f( void )
{
	char	szMap[256];
	const char* name;
	CRC32_t crc;

	name = Cmd_Argv(1);
	if (!name)
		return;

	snprintf(szMap, sizeof(szMap), "maps\\%s.bs2", name);
	CRC32_Init(&crc);
	if (!CRC_MapFile(&crc, szMap))
	{
		Con_Printf("Couldn't CRC %s\n", szMap);
		return;
	}
	Con_Printf("CRC of %s = %i\n", szMap, crc);
}

/*
==================
Host_Logos_f

==================
*/
void Host_Logos_f( void )
{
	if (sv.active)
	{
		SV_Logos_f();
	}

	if (cls[0].state != ca_dedicated && cls[0].state != ca_disconnected)
		CL_PrintLogos();
}

/*
==================
Host_Protocol_f
==================
*/
void Host_Protocol_f( void )
{
	int		version;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("protocol is %i\n", net_protocol);
		return;
	}
	if (sv.active)
	{
		Con_Printf("protocol cannot be changed while a server is running.\n");
		return;
	}
	if (cls[0].state > ca_disconnected)
	{
		Con_Printf("protocol cannot be changed while in a game.\n");
		return;
	}

	version = Q_atoi(Cmd_Argv(1));
	if (version < 35 || version > PROTOCOL_VERSION)
	{
		Con_Printf("invalid protocol, valid protocols are 35 through %i\n", PROTOCOL_VERSION);
		return;
	}
	net_protocol = version;
	Protocol_InitBits(net_protocol);
	Con_Printf("protocol set to %i\n", net_protocol);
}

/*
==================
Host_GetServers_f

==================
*/
void Host_GetServers_f( void )
{
	char	packet = A2M_GET_SERVERS;
	master_t* master;

	NET_Config(TRUE);		// allow remote

	if (gfNoMasterServer)
		return;

	for (master = gMasterList; master; master = master->next)
	{
		Con_Printf("Requesting server list from %s\n", NET_AdrToString(master->adr));
		NET_SendPacket(NS_CLIENT, sizeof(packet), &packet, master->adr, NS_SERVER);
	}
}

/*
======================
Host_GetServersBatch_f
======================
*/
void Host_GetServersBatch_f( void )
{
	char	packet[5];
	master_t* master;

	NET_Config(TRUE);		// allow remote

	if (gfNoMasterServer)
		return;

	memset(packet, 0, sizeof(packet));
	packet[0] = A2M_GET_SERVERS_BATCH;
	for (master = gMasterList; master; master = master->next)
	{
		Con_Printf("Requesting batch server list from %s\n", NET_AdrToString(master->adr));
		NET_SendPacket(NS_CLIENT, sizeof(packet), packet, master->adr, NS_SERVER);
	}
}

/*
========================
Host_GetModStatusBatch_f
========================
*/
void Host_GetModStatusBatch_f( void )
{
	char	szPacket[64];
	master_t* master;

	NET_Config(TRUE);		// allow remote

	if (gfNoMasterServer)
		return;

	sprintf(szPacket, "%c\r\nstart-of-list\r\n", A2M_GETACTIVEMODS);
	for (master = gMasterList; master; master = master->next)
	{
		Con_Printf("Requesting batch mod status from %s\n", NET_AdrToString(master->adr));
		NET_SendPacket(NS_CLIENT, strlen(szPacket) + 1, szPacket, master->adr, NS_SERVER);
	}
}

/*
=====================
Host_GetCertificate_f
=====================
*/
void Host_GetCertificate_f( void )
{
	Con_Printf("Trying to authenticate with WON servers\n");
	if (Launcher_RequestNewClientCertificate())
		Con_Printf("WON Authentication successful\n");
	else
		Con_Printf("Failed to authenticate\n");
}

//============================================================================

/*
==================
SV_FailDownload

==================
*/
void SV_FailDownload( int reason )
{
	MSG_WriteByte(&host_client->netchan.message, svc_download);
	MSG_WriteShort(&host_client->netchan.message, -1);
	MSG_WriteShort(&host_client->netchan.message, -1);
	MSG_WriteLong(&host_client->netchan.message, reason);
	MSG_WriteByte(&host_client->netchan.message, 0);
}

void Host_ModelReport_f( void );
void Mod_Print( void );

/*
==================
Host_InitCommands

==================
*/
void Host_InitCommands( void )
{
	GamePak_InitCommands();

	Cmd_AddCommand("ensureStatusToggle", Host_EnsureStatusToggle_f);
	Cmd_AddCommand("modelreport", Host_ModelReport_f);
	Cmd_AddCommand("memfsdir", Host_MemFSDir_f);
	CD_InitCommands();
	Cmd_AddCommand("printtoc", Host_PrintTOC_f);
	Cmd_AddCommand("cdcachereport", CD_PauseRPC);
	Cmd_AddCommand("iopmemreport", CD_IOPMemoryReport_f);
	Cmd_AddCommand("getcertificate", Host_GetCertificate_f);
	Cmd_AddCommand("notify", Host_Notify_f);
	Cmd_AddCommand("getsv", Host_GetServers_f);
	Cmd_AddCommand("bgetsv", Host_GetServersBatch_f);
	Cmd_AddCommand("bgetmod", Host_GetModStatusBatch_f);
	Cmd_AddCommand("pingsv", Host_PingServer_f);
	Cmd_AddCommand("protocol", Host_Protocol_f);
	Cmd_AddCommand("logos", Host_Logos_f);
	Cmd_AddCommand("crc", Host_CRC_f);
	Cmd_AddCommand("killserver", Host_KillServer_f);
	Cmd_AddCommand("soundfade", Host_SoundFade_f);
	Cmd_AddCommand("wc", Host_WC_f);
	Cmd_AddCommand("status", Host_Status_f);
	Cmd_AddCommand("quit", Host_Quit_f);
	Cmd_AddCommand("exit", Host_Quit_f);
	Cmd_AddCommand("map", Host_Map_f);
	Cmd_AddCommand("maps", Host_Maps_f);
	Cmd_AddCommand("restartdecay", Host_RestartDecay_f);
	Cmd_AddCommand("restart", Host_Restart_f);
	Cmd_AddCommand("reload", Host_Reload_f);
	Cmd_AddCommand("changelevel", Host_Changelevel_f);
	Cmd_AddCommand("changelevel2", Host_Changelevel2_f);
	Cmd_AddCommand("connect", Host_Connect_f);
	Cmd_AddCommand("reconnect", Host_Reconnect_f);
	Cmd_AddCommand("version", Host_Version_f);
	Cmd_AddCommand("say", Host_Say_f);
	Cmd_AddCommand("say_team", Host_Say_Team_f);
	Cmd_AddCommand("tell", Host_Tell_f);
	Cmd_AddCommand("kill", Host_Kill_f);
	Cmd_AddCommand("pause", Host_Pause_f);
	Cmd_AddCommand("spawn", Host_Spawn_f);
	Cmd_AddCommand("begin", Host_Begin_f);
	Cmd_AddCommand("prespawn", Host_PreSpawn_f);
	Cmd_AddCommand("kick", Host_Kick_f);
	Cmd_AddCommand("ping", Host_Ping_f);
	Cmd_AddCommand("load", Host_Loadgame_f);
	Cmd_AddCommand("save", Host_Savegame_f);
	Cmd_AddCommand("autosave", Host_AutoSave_f);

	Cmd_AddCommand("setinfo", Host_SetInfo_f);
	Cmd_AddCommand("fullinfo", Host_FullInfo_f);
	Cmd_AddCommand("ptrack", SV_PTrack_f);
	Cmd_AddCommand("customrsrclist", SV_RequestResourceList_f);
	Cmd_AddCommand("god", Host_God_f);
	Cmd_AddCommand("notarget", Host_Notarget_f);
	Cmd_AddCommand("fly", Host_Fly_f);
	Cmd_AddCommand("noclip", Host_Noclip_f);

	Cmd_AddCommand("viewmodel", Host_Viewmodel_f);
	Cmd_AddCommand("viewframe", Host_Viewframe_f);
	Cmd_AddCommand("viewnext", Host_Viewnext_f);
	Cmd_AddCommand("viewprev", Host_Viewprev_f);

	Cmd_AddCommand("mcache", Mod_Print);

	Cmd_AddCommand("interp", Host_Interp_f);
	Cmd_AddCommand("setmaster", Master_SetMaster_f);
	Cmd_AddCommand("heartbeat", Master_Heartbeat_f);
	Cmd_AddCommand("motd", Master_RequestMOTD_f);
	Cmd_AddCommand("sv_print_custom", SV_PrintCusomizations_f);
	Cmd_AddCommand("download", SV_BeginDownload_f);
	Cmd_AddCommand("nextdl", SV_NextDownload_f);
	Cmd_AddCommand("sv_allow_download", SV_AllowDownload_f);
	Cmd_AddCommand("sv_allow_upload", SV_AllowUpload_f);
	Cmd_AddCommand("resourcelist", SV_SendResourceListBlock_f);

	Cvar_RegisterVariable(&rcon_password);
	Cvar_RegisterVariable(&export_dicts);

	Cmd_AddCommand("new", SV_New_f);
	Cmd_AddCommand("dropclient", SV_Drop_f);
	Cmd_AddCommand("info", SV_Info_f);

	Cvar_RegisterVariable(&gHostMap);

	Cmd_AddCommand("keys", SV_Keys_f);

	Host_ClearSaveDirectory();
}

/*
================
Host_ModelReport_f
================
*/
void Host_ModelReport_f( void )
{
	void* file;
	int		i;

	file = FS_Open("Model Report.txt", "w");
	if (!file)
		return;

	FS_FPrintf(file, "Models Loaded: [%d]\r\n", mod_numknown);
	FS_FPrintf(file, "       Global: [%d]\r\n", mod_numglobal);
	FS_FPrintf(file, "         Game: [%d]\r\n", mod_numgame);
	FS_FPrintf(file, "        Level: [%d]\r\n", mod_numlevel);

	FS_FPrintf(file, "\r\n\tGlobal Models\r\n");
	for (i = 0; i < mod_numglobal; i++)
		FS_FPrintf(file, "[%s]\r\n", mod_global[i].name);

	FS_FPrintf(file, "\r\n\tGame Models\r\n");
	for (i = 0; i < mod_numgame; i++)
		FS_FPrintf(file, "[%s]\r\n", mod_game[i].name);

	FS_FPrintf(file, "\r\n\tLevel Models\r\n");
	for (i = 0; i < mod_numlevel; i++)
		FS_FPrintf(file, "[%s]\r\n", mod_level[i].name);

	FS_Close(file);
}
