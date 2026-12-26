// host.c -- coordinates spawning and killing of local servers

#include <setjmp.h>
#include <stdarg.h>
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
#include "cl_input.h"
#include "cmd.h"
#include "cmodel.h"
#include "common.h"
#include "console.h"
#include "cvar.h"
#include "decal.h"
#include "gl_draw.h"
#include "keys.h"
#include "mathlib.h"
#include "pmove.h"
#include "render.h"
#include "screen.h"
#include "server.h"
#include "sound.h"
#include "sv_log.h"
#include "sys.h"
#include "vid.h"
#include "view.h"
#include "world.h"
#include "sv_phys.h"
#include "zone.h"
#include "../Gbx/HLPak.h"
#include "../Gbx/Kernel.h"
#include "../Gbx/MemFileSystem.h"
#include "../Gbx/Jade/Memory.h"

#define DEFAULT_SERVER_CLIENTS	6

/*

A server can allways be started, even if the system started out as a client
to a remote system.

A client can NOT be started if the system started as a dedicated server.

Memory is cleared / released when a server or client begins, not when they end.

*/

int			host_initialized;		// true if into command execution

float		host_frametime;
float		host_time;
float		realtime;			// without any filtering or bounding
float		oldrealtime;		// last frame run

int			host_framecount;
int			host_hunklevel;

jmp_buf 	host_abortserver;

unsigned short* host_basepal;

extern int	scr_disabled_for_loading;
extern int	g_bForceReloadOnCA_Active;
extern char	g_szProfileName[64];

extern void	(*VID_Shutdown)( void );
extern void	(*CDAudio_Update)( void );
extern void	(*Launcher_InitCmds)( void );
extern int	(*Launcher_GetCertificate)( void* pBuffer, int* nLength );
extern int	(*Launcher_RequestNewClientCertificate)( void );

extern char	gpszVersionString[32];

// Master server
int			gfNoMasterServer = FALSE;
master_t*	gMasterList;				// Master server addresses

float g_fFrameTime = 0.0f;

cvar_t	fps_single = { "fps_single", "72.0" };

cvar_t	host_framerate = { "host_framerate", "0" };
cvar_t	host_speeds = { "host_speeds", "0" };			// set for running times

cvar_t	allowGame = { "allowGame", "1" };
cvar_t	export_dicts = { "export_dicts", "0" };
cvar_t	rcon_password = { "rcon_password", "" };

cvar_t	developer = { "developer", "0" };

cvar_t	skill = { "skill", "0" };						// 0 - 3
cvar_t	deathmatch = { "deathmatch", "0", FCVAR_SERVER };			// 0, 1, or 2
cvar_t	coop = { "coop", "0", FCVAR_SERVER };

cvar_t	pausable = { "pausable", "1", FCVAR_SERVER };

int build_number( void );
void ClientDLL_Init( void );
void ClientDLL_Shutdown( void );
void ClientDLL_UpdateClientData( int localClient );
void Host_ClearClients( qboolean bFramesOnly );

/*
================
Host_CheckAuthentication
================
*/
void Host_CheckAuthentication( void )
{
	char	szCertificate[2048];
	int		nLength;
	float	fTime;

	if (!Launcher_GetCertificate || !Launcher_RequestNewClientCertificate || noip)
	{
		gfUseLANAuthentication = TRUE;
		return;
	}

	fTime = Sys_FloatTime();

	if (Launcher_GetCertificate(szCertificate, &nLength) != 2)
	{
		Con_Printf("Trying to authenticate with WON servers\n");

		if (!Launcher_RequestNewClientCertificate() ||
			Launcher_GetCertificate(szCertificate, &nLength) != 2)
		{
			gfUseLANAuthentication = TRUE;
			return;
		}

		Con_Printf("WON Authentication successful\n");
	}

	gfUseLANAuthentication = FALSE;
	cls[0].connect_time += Sys_FloatTime() - fTime;
}

/*
================
COM_EntsForPlayerSlots

Returns the appropriate size of the edicts array to allocate
based on the stated # of max players
================
*/
int COM_EntsForPlayerSlots( int nPlayers )
{
	return 15 * (nPlayers - 1) + 800;
}

/*
================
Host_DeallocateDynamicData
================
*/
void Host_DeallocateDynamicData( void )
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
Host_ReallocateDynamicData
================
*/
void Host_ReallocateDynamicData( void )
{
	if (!sv.max_edicts)
	{
		Con_DPrintf("Host_ReallocateDynamicData with sv.max_edicts == 0");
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

	if (!g_moved_edict || !g_moved_from || !g_playertouch)
	{
		Sys_Error("Host_ReallocateDynamicData: out of memory");
		return;
	}

	memset(g_moved_edict, 0, sizeof(edict_t*) * sv.max_edicts);
	memset(g_moved_from, 0, sizeof(vec3_t) * sv.max_edicts);
	memset(g_playertouch, 0, sv_playertouchbytes);
}

/*
================
Host_EndGame
================
*/
void Host_EndGame( const char* message, ... )
{
	va_list		argptr;
	char		string[1024];

	va_start(argptr, message);
	vsnprintf(string, sizeof(string), message, argptr);
	va_end(argptr);
	Con_DPrintf("Host_EndGame: %s\n", string);
}

/*
================
Host_Error

This shuts down both the client and server
================
*/
void Host_Error( const char* error, ... )
{
	va_list		argptr;
	char		string[1024];
	static	qboolean inerror = FALSE;

	if (inerror)
	{
		Sys_Error("Host_Error: recursively entered");
		return;
	}
	inerror = TRUE;

	SCR_EndLoadingPlaque();		// reenable screen updates

	va_start(argptr, error);
	vsnprintf(string, sizeof(string), error, argptr);
	va_end(argptr);
	Con_Printf("Host_Error: %s\n", string);

	if (sv.active)
		Host_ShutdownServer(FALSE);

	if (cls[0].state == ca_dedicated)
	{
		Sys_Error("Host_Error: %s\n", string);	// dedicated servers exit
		return;
	}

	CL_Disconnect(0);

	inerror = FALSE;

	longjmp(host_abortserver, 1);
}

/*
================
Host_FindMaxClients
================
*/
void Host_FindMaxClients( void )
{
	int		i;
	client_t* cl;

	host_numclients = 1;
	svs.maxclients = 1;

	// Check for command line override
	i = COM_CheckParm("-maxplayers");
	if (i && i < com_argc - 1 && com_argv[i + 1])
	{
		svs.maxclients = Q_atoi(com_argv[i + 1]);
	}
	else if (isDedicated)
	{
		svs.maxclients = DEFAULT_SERVER_CLIENTS;
	}

	for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
	{
		if (isDedicated)
			cls[i].state = ca_dedicated;
		else
			cls[i].state = ca_disconnected;
	}

	if (svs.maxclients < 1)
	{
		svs.maxclients = DEFAULT_SERVER_CLIENTS;
	}
	else if (svs.maxclients > MAX_CLIENTS)
	{
		svs.maxclients = MAX_CLIENTS;
	}

	// Determine absolute limit
	svs.maxclientslimit = 4;

	// If we're a listen server and we're low on memory, reduce maximum player limit
	if (isDedicated || hunk_size > 0x1000000)
	{
		svs.maxclientslimit = MAX_CLIENTS;
	}

	svs.clients = (client_t*)Hunk_AllocName(sizeof(client_t) * svs.maxclientslimit, "clients");
	if (!svs.clients)
		return;

	for (i = 0, cl = svs.clients; i < svs.maxclientslimit; i++, cl++)
	{
		memset(cl, 0, sizeof(client_t));

		cl->resourcesneeded.pPrev = &cl->resourcesneeded;
		cl->resourcesneeded.pNext = &cl->resourcesneeded;
		cl->resourcesonhand.pPrev = &cl->resourcesonhand;
		cl->resourcesonhand.pNext = &cl->resourcesonhand;
	}

	if (svs.maxclients > 1)
		Cvar_SetValue("deathmatch", 1.0f);
	else
		Cvar_SetValue("deathmatch", 0.0f);

	if (svs.maxclients > svs.maxclientslimit)
		svs.maxclients = svs.maxclientslimit;
}

/*
=======================
Host_InitLocal
======================
*/
void Host_InitLocal( void )
{
	Host_InitCommands();

	Cvar_RegisterVariable(&fps_single);
	Cvar_RegisterVariable(&host_framerate);
	Cvar_RegisterVariable(&host_speeds);

	Cvar_RegisterVariable(&mp_logfile);
	Cvar_RegisterVariable(&mp_logecho);
	Cvar_RegisterVariable(&developer);
	Cvar_RegisterVariable(&deathmatch);
	Cvar_RegisterVariable(&coop);
	Cvar_RegisterVariable(&pausable);
	Cvar_RegisterVariable(&skill);
	Cvar_RegisterVariable(&allowGame);

	Host_FindMaxClients();

	host_time = 1.0f;		// so a think at time 0 won't get called
}

/*
===============
Info_WriteVars

Writes info variables to file
===============
*/
void Info_WriteVars( MemFile* fp )
{
	cvar_t* pcvar;

	char* s;
	char	pkey[512];
	static	char value[4][512];	// use two buffers so compares
								// work without stomping on each other
	static	int	valueindex;
	char* o;

	valueindex = (valueindex + 1) % 4;
	s = &cls[0].userinfo[0];

	if (*s == '\\')
		s++;
	while (1)
	{
		o = pkey;
		while (*s != '\\')
		{
			if (!*s)
				return;
			*o++ = *s++;
		}
		*o = 0;
		s++;

		o = value[valueindex];

		while (*s != '\\' && *s)
		{
			if (!*s)
				return;

			*o++ = *s++;
		}
		*o = 0;

		pcvar = Cvar_FindVar(pkey);
		if (!pcvar && pkey[0] != '*')  // Don't store out * keys
		{
			MemFS_Printf(fp, "setinfo 0 \"%s\" \"%s\"\r\n",
				pkey, value[valueindex]);
		}

		if (!*s)
			return;
		s++;
	}
}

/*
=================
SV_ClientPrintf

Sends text across to be displayed
FIXME: make this just a stuffed echo?
=================
*/
void SV_ClientPrintf( const char* fmt, ... )
{
	va_list		argptr;
	char		string[1024];

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	MSG_WriteByte(&host_client->netchan.message, svc_print);
	MSG_WriteString(&host_client->netchan.message, string);
}

/*
=================
SV_BroadcastPrintf

Sends text to all active clients
=================
*/
void SV_BroadcastPrintf( const char* fmt, ... )
{
	va_list		argptr;
	char		string[1024];
	int			i;

	if (!svs.clients)
		return;

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	for (i = 0; i < svs.maxclients; i++)
	{
		if (!svs.clients[i].netchan.message.data)
			continue;

		if ((svs.clients[i].active || svs.clients[i].spawned) && !svs.clients[i].fakeclient)
		{
			MSG_WriteByte(&svs.clients[i].netchan.message, svc_print);
			MSG_WriteString(&svs.clients[i].netchan.message, string);
		}
	}
}

/*
=================
Host_ClientCommands

Send text over to the client to be executed
=================
*/
void Host_ClientCommands( const char* fmt, ... )
{
	va_list		argptr;
	char		string[1024];

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	MSG_WriteByte(&host_client->netchan.message, svc_stufftext);
	MSG_WriteString(&host_client->netchan.message, string);
}

/*
=================
SV_DropClient

Drops client from server, with explanation
if (crash = true), don't bother sending signofs
=================
*/
void SV_DropClient( client_t* cl, int crash )
{
	unsigned char final = svc_disconnect;

	if (!crash)
	{
		// add the disconnect
		if (!cl->fakeclient)
			MSG_WriteByte(&cl->netchan.message, svc_disconnect);

		if (cl->edict && cl->spawned)
		{
			if (cl->spectator)
			{
				if (gEntityInterface.pfnSpectatorDisconnect)
					gEntityInterface.pfnSpectatorDisconnect(cl->edict);
			}
			else if (gEntityInterface.pfnClientDisconnect)
			{
				gEntityInterface.pfnClientDisconnect(cl->edict);
			}
		}

		if (cl->spectator)
			Sys_Printf("Dropped %s (spectator) from server\n", cl->name);
		else
			Sys_Printf("Dropped %s from server\n", cl->name);

		// Send the remaining reliable buffer so the client finds out the server is shutting down.
		if (!cl->fakeclient)
			Netchan_Transmit(&cl->netchan, sizeof(final), &final, cl->netchan.remote_address.socket);
	}

	if (cl->download)
	{
		COM_FreeFile(cl->download);
		cl->download = NULL;
	}
	cl->upload = NULL;

// free the client (the body stays around)
	cl->active = FALSE;
	cl->connected = FALSE;
	cl->fakeclient = FALSE;
	cl->spawned = FALSE;
	cl->name[0] = 0;
	cl->connection_started = realtime;
	cl->maxspeed = 0;
	cl->edict = NULL;

	memset(cl->userinfo, 0, sizeof(cl->userinfo));

// send notification to all other clients
	if (sv.reliable_datagram.data)
		SV_FullClientUpdate(cl, &sv.reliable_datagram);
}

/*
==================
Host_ClearClients

==================
*/
void Host_ClearClients( qboolean bFramesOnly )
{
	int		i;
	client_t* cl;

	if (!svs.clients)
		return;

	host_client = svs.clients;

	for (i = 0; i < svs.maxclients; i++, host_client++)
	{
		if (host_client->netchan.remote_address.type != NA_UNUSED)
		{
			netadr_t save;

			memcpy(&save, &host_client->netchan.remote_address, sizeof(netadr_t));
			memset(&host_client->netchan, 0, sizeof(netchan_t));
			Netchan_Setup(NS_SERVER, &host_client->netchan, save);
		}
	}

	if (!bFramesOnly)
	{
		memset(svs.clients, 0, sizeof(client_t) * svs.maxclientslimit);

		for (i = 0, cl = svs.clients; i < svs.maxclientslimit; i++, cl++)
		{
			cl->resourcesneeded.pPrev = &cl->resourcesneeded;
			cl->resourcesneeded.pNext = &cl->resourcesneeded;
			cl->resourcesonhand.pPrev = &cl->resourcesonhand;
			cl->resourcesonhand.pNext = &cl->resourcesonhand;
		}
	}
}

/*
==================
Host_ShutdownServer

This only happens at the end of a game, not between levels
==================
*/
void Host_ShutdownServer( int crash )
{
	int		i;

	if (!sv.active)
		return;

	sv.active = FALSE;

	if (cls[0].state == ca_connecting
		|| cls[0].state == ca_connected
		|| cls[0].state == ca_uninitialized
		|| cls[0].state == ca_active)
	{
		CL_Disconnect(0);
	}

	for (i = 0, host_client = svs.clients; i < svs.maxclients; i++, host_client++)
	{
		if ((host_client->active || host_client->connected) && !host_client->fakeclient)
		{
			SV_DropClient(host_client, crash);
		}
	}

	// Clear all entities
	SV_ClearEntities();

	memset(&sv, 0, sizeof(server_t));

	//
	// clear structures
	//

	CL_ClearClientState(0);

	SV_ClearClientStates();

	Host_ClearClients(FALSE);
	host_client = NULL;
	sv_player = NULL;

	Master_Shutdown(FALSE);

	Log_Printf("Server shutdown.\n");
	Log_Close();
}

/*
==================
SV_ClearClientStates

==================
*/
void SV_ClearClientStates( void )
{
	int		i;
	client_t* cl;

	for (i = 0, cl = svs.clients; i < svs.maxclients; i++, cl++)
	{
		SV_ClearResourceLists(cl);
	}
}

/*
================
Host_ClearMemory

This clears all the memory used by both the client and server, but does
not reinitialize anything.
================
*/
void Host_ClearMemory( int bQuiet )
{
	int		i;

	CM_FreePAS();
	SV_ClearEntities();

	if (!bQuiet)
		Con_DPrintf("Clearing memory\n");

	Mod_ClearAll();

	if (host_hunklevel)
		Hunk_FreeToLowMark(host_hunklevel);

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
		cls[i].signon = 0;
	memset(&sv, 0, sizeof(server_t));

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
		CL_ClearClientState(i);
	SV_ClearClientStates();
}

//============================================================================

/*
===============
Host_FilterTime

Computes simulation time (FPS value)
===============
*/
int Host_FilterTime( float time )
{
	float	fps;

	realtime += time;

	fps = fps_single.value;
	if (fps < 0.1f)
	{
		fps = 0.1f;
	}
	else if (fps > 72.0f)
	{
		fps = 72.0f;
	}

	if (realtime - oldrealtime < 1.0f / fps)
		return FALSE;		// framerate is too high

	host_frametime = realtime - oldrealtime;
	oldrealtime = realtime;

	if (host_framerate.value > 0.0f)
		host_frametime = host_framerate.value;
	else
	{	// don't allow really long or short frames
		if (host_frametime > 0.1f)
			host_frametime = 0.1f;
		if (host_frametime < 0.001f)
			host_frametime = 0.001f;
	}

	return TRUE;
}

/*
==================
Host_ServerFrame

==================
*/
void Host_ServerFrame( void )
{
// run the world state
	gGlobalVariables.frametime = host_frametime;

// read client messages
	SV_ReadPackets();

// move things around and think
// always pause in single player if in console or menus
	if (!sv.paused && (svs.maxclients > 1 || (key_dest == key_game && (cls[0].state == ca_active || cls[0].state == ca_dedicated))))
		SV_Physics();

	// Send the results of movement and physics to the clients
	SV_QueryMovevarsChanged();
	SV_SendClientMessages();

	SV_RequestMissingResourcesFromClients();
}

//============================================================================

/*
==================
Master_RequestHeartbeat

Sends a heartbeat to the master server
==================
*/
void Master_RequestHeartbeat( master_t* p )
{
	static char	string[2048];    // Buffer for sending heartbeat
	int			active;          // Number of active client connections
	char		szGameDir[MAX_OSPATH];

	if (gfUseLANAuthentication || !p)
		return;

	// Still waiting on challenge response?
	if (p->heartbeatwaiting)
		return;

	// Waited too long
	if ((realtime - p->heartbeatwaitingtime) >= HB_TIMEOUT)
		return;

	Master_Init();

	//
	// count active users
	//
	SV_CountPlayers(&active, NULL);

	p->heartbeatsequence++;

	memset(string, 0, sizeof(string));

	COM_FileBase(com_gamedir, szGameDir);

	// Send to master
	sprintf(string, "%c\n%i\n%i\n%i\n%i\n%s\n", S2M_HEARTBEAT, p->heartbeatchallenge,
		p->heartbeatsequence, active, net_protocol, szGameDir);

	NET_SendPacket(NS_SERVER, strlen(string), string, p->adr, NS_CLIENT);
}

/*
================
Master_Heartbeat

Send a message to the master every few minutes to
let it know we are alive, and log information
================
*/
#define	HEARTBEAT_SECONDS	300
/*
================
Master_Heartbeat
================
*/
void Master_Heartbeat( void )
{
	unsigned char c;    // Buffer for sending heartbeat
	master_t*	p;

	if (gfNoMasterServer ||      // We are ignoring heartbeats
		gfUseLANAuthentication ||
		sv_lan.value ||
		(svs.maxclients <= 1) ||  // not a multiplayer server.
		!sv.active)
		return;

	Master_Init();

	for (p = gMasterList; p; p = p->next)
	{
		// not time to send yet
		if ((realtime - p->last_sent) < HEARTBEAT_SECONDS)
			continue;

		// Should we resend challenge request?
		if (p->heartbeatwaiting &&
			((realtime - p->heartbeatwaitingtime) < HB_TIMEOUT))
			continue;

		p->heartbeatwaiting = TRUE;
		p->heartbeatwaitingtime = realtime;

		p->last_sent = realtime;  // Flag at start so we don't just keep trying for hb's when

		c = A2A_GETCHALLENGE;

		// Send to master asking for a challenge #
		NET_SendPacket(NS_SERVER, 1, &c, p->adr, NS_CLIENT);
	}
}

/*
==================
Master_Shutdown

Server is shutting down, unload master servers list, tell masters that we are closing the server
==================
*/
void Master_Shutdown( qboolean bUnload )
{
	char		string[2048];
	master_t*	p;
	master_t*	next;

	if (gfNoMasterServer ||      // We are ignoring heartbeats
		gfUseLANAuthentication ||
		sv_lan.value ||
		(svs.maxclients <= 1))   // not a multiplayer server.
		return;

	Master_Init();

	sprintf(string, "%c\n", S2M_SHUTDOWN);

	for (p = gMasterList; p; p = p->next)
	{
		if (bUnload)
			Con_DPrintf("Sending shutdown to %s\n", NET_AdrToString(p->adr));

		NET_SendPacket(NS_SERVER, strlen(string), string, p->adr, NS_CLIENT);
	}

	if (!bUnload)
		return;

	for (p = gMasterList; p; p = next)
	{
		next = p->next;
		free(p);
	}
	gMasterList = NULL;
}

/*
==================
Master_AddServer
==================
*/
void Master_AddServer( netadr_t* adr )
{
	master_t* p;

	Master_Init();

	for (p = gMasterList; p; p = p->next)
	{
		if (NET_CompareAdr(p->adr, *adr))
			return;
	}

	p = (master_t*)malloc(sizeof(master_t));
	if (!p)
	{
		Sys_Error("Error allocating %i bytes for master address.", (int)sizeof(master_t));
		return;
	}

	memset(p, 0, sizeof(master_t));
	p->adr = *adr;
	p->last_sent = -99999.0f;
	p->next = gMasterList;
	gMasterList = p;
}

/*
==================
Master_UseDefault

==================
*/
void Master_UseDefault( void )
{
	netadr_t	adr;
	char		szAdr[128];

	sprintf(szAdr, DEFAULT_MASTER_ADDRESS);

	if (NET_StringToAdr(szAdr, &adr))
		Master_AddServer(&adr);
}

/*
==================
Master_RequestMOTD_f

Request for MOTD from Server Master
==================
*/
void Master_RequestMOTD_f( void )
{
	char		string[2048];
	master_t*	p;

	if (gfNoMasterServer)      // We are ignoring heartbeats
		return;

	if (!gMasterList)
		return;

	NET_Config(TRUE);		// allow remote

	sprintf(string, "%c\n", A2M_GET_MOTD);

	Con_DPrintf("Requesting MOTD from master(s)\n");

	for (p = gMasterList; p; p = p->next)
		NET_SendPacket(NS_CLIENT, strlen(string), string, p->adr, NS_SERVER);
}

/*
==================
Master_Init
==================
*/
void Master_Init( void )
{
	static qboolean initialized = FALSE;
	char		szFile[128];
	char		szName[128];
	char		szAdr[128];
	char*		buffer;
	char*		data;
	netadr_t	adr;
	int			i, port;
	int			defaultPort = 0;
	int			count = 0;
	qboolean	bIgnore;

	if (gfNoMasterServer || gfUseLANAuthentication || sv_lan.value)
		return;

	if (svs.maxclients <= 1 || initialized)
		return;

	initialized = TRUE;

	strcpy(szFile, "woncomm.lst");

	// Check for command line override
	i = COM_CheckParm("-comm");
	if (i && i < com_argc - 1)
	{
		strncpy(szFile, com_argv[i + 1], sizeof(szFile) - 1);
		szFile[sizeof(szFile) - 1] = 0;
	}

	buffer = (char*)COM_LoadFile(szFile, 5, NULL);
	if (!buffer)
	{
		Con_Printf("Couldn't load woncomm.lst\nUsing default master\n");
		Master_UseDefault();
		return;
	}

	data = buffer;
	while (1)
	{
		data = COM_Parse(data);
		if (strlen(com_token) <= 0)
			break;

		bIgnore = TRUE;
		if (!strcasecmp(com_token, "Master"))
		{
			bIgnore = FALSE;
			defaultPort = PORT_MASTER;
		}

		// Now parse all addresses between { }
		data = COM_Parse(data);
		if (strlen(com_token) <= 0 || strcasecmp(com_token, "{"))
			break;

		while (1)
		{
			// Now parse all addresses between { }
			data = COM_Parse(data);
			if (strlen(com_token) <= 0)
				break;

			if (!strcasecmp(com_token, "}"))
				break;

			snprintf(szName, sizeof(szName), "%s", com_token);

			data = COM_Parse(data);
			if (strlen(com_token) <= 0 || strcasecmp(com_token, ":"))
				break;

			data = COM_Parse(data);
			if (strlen(com_token) <= 0)
				break;

			port = atoi(com_token);
			if (!port)
				port = defaultPort;

			snprintf(szAdr, sizeof(szAdr), "%s:%i", szName, port);

			// Can we resolve it any better
			if (!NET_StringToAdr(szAdr, &adr))
				bIgnore = TRUE;

			if (!bIgnore)
			{
				count++;
				Con_Printf("Adding master server %s\n", NET_AdrToString(adr));
				Master_AddServer(&adr);
			}
		}
	}

	if (!count)
	{
		Con_Printf("No masters parsed from woncomm.lst\nUsing default master\n");
		Master_UseDefault();
	}

	COM_FreeFile(buffer);
}

/*
==================
Host_PostFrameRate
==================
*/
void Host_PostFrameRate( float frameTime )
{
	g_fFrameTime = frameTime;
}

/*
==================
Host_GetHostInfo
==================
*/
void Host_GetHostInfo( float* fps, int* nActive, int* nSpectators, int* nMaxPlayers, char* pszMap )
{
	int		clients;
	int		spectators;

	*fps = g_fFrameTime;

	spectators = 0;
	clients = 0;

	// Count clients, report
	SV_CountPlayers(&clients, &spectators);
	clients -= spectators;

	*nActive = clients;
	*nSpectators = spectators;

	if (pszMap)
	{
		if (sv.name[0])
			strcpy(pszMap, sv.name);
		else
			*pszMap = '\0';
	}

	*nMaxPlayers = svs.maxclients;
}

/*
==============================
Host_Speeds

==============================
*/
void Host_Speeds( float time1, float time2, float time3, float time4 )
{
	float	pass1, pass2, pass3;
	float	frameTime;
	float	fps;

	pass1 = (time2 - time1) * 1000.0f;
	pass2 = (time3 - time2) * 1000.0f;
	pass3 = (time4 - time3) * 1000.0f;

	frameTime = pass1 + pass2 + pass3;

	if (frameTime >= 1.0f)
		fps = 1000.0f / frameTime;
	else
		fps = 100.0f;

	Host_PostFrameRate(fps);

	if (host_speeds.value)
	{
		int ent_count = 0;
		int i;

		// count used entities
		for (i = 0; i < sv.num_edicts; i++)
		{
			if (!sv.edicts[i].free)
				ent_count++;
		}

		Con_DPrintf("%3i fps -- sv(%3.0f) gfx(%3.0f) snd(%3.0f) ents(%d)\n",
			(int)fps,
			pass1,
			pass2,
			pass3,
			ent_count);
	}
}

/*
==================
Host_Frame

Runs all active servers
==================
*/
void _Host_Frame( float time )
{
	static float	time1 = 0;
	static float	time2 = 0;
	static float	time3 = 0;
	static float	time4 = 0;
	int			i;

// decide the simulation time
	if (!Host_FilterTime(time))
		return;			// don't run too fast, or packets will flood out

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
	{
		if ((cls[i].state == ca_connected || cls[i].state == ca_uninitialized) && cls[i].signon == SIGNONS)
			cls[i].state = ca_active;
	}

// process console commands
	Cbuf_Execute();

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
	{
		if (cls[i].state == ca_active)
			ClientDLL_UpdateClientData(i);
	}

// if running the server locally, make intentions now
	if (sv.active)
	{
		for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
			CL_SendCmd(i);
	}

//-------------------
//
// server operations
//
//-------------------

	if (sv.active)
		Host_ServerFrame();

//-------------------
//
// client operations
//
//-------------------

	// fetch results from server
	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
		CL_ReadFromServer(i);

// if running the server remotely, send intentions now after
// the incoming messages have been read
	if (!sv.active)
	{
		for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
			CL_SendCmd(i);
	}

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
	{
		if (cls[i].state == ca_active)
			CL_PredictMove(i);
	}

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
		CL_EmitEntities(i);

	// Resend connection request if needed.
	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
		CL_CheckForResend(i);

	for (i = 0; i < host_numclients && i < MAX_LOCAL_CLIENTS; i++)
	{
		while (CL_RequestMissingResources(i));
	}

// check timeouts
	SV_CheckTimeouts();

	host_time += host_frametime;

	CAM_Think();

// update video
	time2 = Sys_FloatTime();
	if (!scr_skipupdate)
	{
		// Refresh the screen
		SCR_UpdateScreen();
	}
	time3 = Sys_FloatTime();

	CL_UpdateSoundFade(0);

// update audio
	if (!scr_skipupdate)
	{
		if (cls[0].signon == SIGNONS)
		{
			if (host_numclients == 1)
				S_Update(r_origin, vpn, vright, vup, 0);
			else
				S_UpdateSplit();
			CL_DecayLights();
		}
		else
		{
			S_Update(vec3_origin, vec3_origin, vec3_origin, vec3_origin, 0);
		}
	}

	if (CDAudio_Update)
		CDAudio_Update();

	time1 = time4;
	time4 = Sys_FloatTime();
	Host_Speeds(time1, time2, time3, time4);

	if ((giSubState & ENG_NOLOADCONSOLE) && cls[0].state == ca_disconnected)
	{
		giActive = DLL_PAUSED;
	}

	host_framecount++;
}

/*
==============================
Host_Frame

==============================
*/
int Host_Frame( float time, int iState, int* stateInfo )
{
	if (setjmp(host_abortserver))
		return giActive;			// something bad happened, or the server disconnected

	if (cls[0].state == ca_active && g_bForceReloadOnCA_Active)
	{
		ExecuteProfileSettings(g_szProfileName);
		g_bForceReloadOnCA_Active = FALSE;
		memset(g_szProfileName, 0, sizeof(g_szProfileName));
	}

	giActive = iState;
	*stateInfo = 0;

	_Host_Frame(time);

	if (giStateInfo)
	{
		*stateInfo = giStateInfo;
		giStateInfo = STATE_DORMANT;
		Cbuf_Execute();
	}

	return giActive;
}

/*
====================
CheckGore
====================
*/
void CheckGore( void )
{
	Cvar_SetValue("violence_hblood", 1.0f);
	Cvar_SetValue("violence_hgibs", 1.0f);
	Cvar_SetValue("violence_ablood", 1.0f);
	Cvar_SetValue("violence_agibs", 1.0f);
}

/*
====================
Host_Version

====================
*/
void Host_Version( void )
{
	strcpy(gpszVersionString, "Playstation 2");

	Con_DPrintf("Protocol version: %i\nExe version: %s\n", net_protocol, gpszVersionString);
	Con_DPrintf("Exe build: " __TIME__ " " __DATE__ " (%i)\n", build_number());
}

/*
====================
Host_Init
====================
*/
int Host_Init( quakeparms_t* parms )
{
	int		i;

	host_parms = *parms;

	com_argc = parms->argc;
	com_argv = parms->argv;

	realtime = 0.0f;

	con_loading = !COM_CheckParm("-console") && !COM_CheckParm("-toconsole") && !COM_CheckParm("-dev");

	i = COM_CheckParm("-protocol");
	if (i && i < com_argc - 1 && Q_atoi(com_argv[i + 1]) == 35)
		net_protocol = 35;
	else
		net_protocol = PROTOCOL_VERSION;

	CL_InitUserMessages();

	Protocol_InitBits(net_protocol);

	Memory_Init(parms->membase, parms->memsize);

	// Initialize command system
	Cbuf_Init();
	Cmd_Init();
	Cvar_Init();

	Key_Init();

	Chase_Init();

	COM_Init(parms->basedir);

	Host_InitLocal();

	Con_Init();

	Draw_InitDecals();
	CM_Init();

	NET_Init();
	// Sequenced message stream layer.
	Netchan_Init();

	SV_Init();

	Host_Version();
	Con_DPrintf("%4.1f megabyte heap\n", parms->memsize / (float)0x100000);

	if (cls[0].state != ca_dedicated)
	{
		unsigned char* disk_basepal;

		disk_basepal = COM_LoadHunkFile("gfx/palette.lmp");
		if (!disk_basepal || com_filesize < 256 * 3)
		{
			Sys_Error("Couldn't load gfx/palette.lmp");
			return 0;
		}

		host_basepal = Hunk_AllocName(sizeof(unsigned short) * 4 * 256, "palette.lmp");
		if (!host_basepal)
			return 0;

		for (i = 0; i < 256; i++)
		{
			host_basepal[i * 4 + 0] = disk_basepal[i * 3 + 2];
			host_basepal[i * 4 + 1] = disk_basepal[i * 3 + 1];
			host_basepal[i * 4 + 2] = disk_basepal[i * 3 + 0];
			host_basepal[i * 4 + 3] = 0;
		}

		ClientDLL_Init();

		if (!VID_Init(host_basepal))
			return 0;

		Draw_InitFonts();

		SCR_Init();

		R_Init();

		S_Init(0);

		GlobalPak_Precache();

		for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
			CL_Init(i);

		IN_Init();
		for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
			CL_RegisterInputCvars(i);
		IN_InitMouse();

		Launcher_InitCmds();
	}

	// Execute valve.rc
	Cbuf_InsertText("exec valve.rc\n");

	host_hunklevel = 0;

	// Mark DLL as active
	giActive = DLL_ACTIVE;
	// Enable rendering
	scr_skipupdate = FALSE;

	// Check for special -dev flag
	if (COM_CheckParm("-dev"))
	{
		Cvar_SetValue("sv_cheats", 1.0f);
		Cvar_SetValue("developer", 1.0f);
	}

	CheckGore();

	host_initialized = TRUE;

	return 1;
}

/*
================
Host_SetHunkLevel
================
*/
void Host_SetHunkLevel( void )
{
	Hunk_AllocName(0, "-HOST_HUNKLEVEL-");
	host_hunklevel = Hunk_LowMark();
}

/*
===============
Host_Shutdown

FIXME: this is a callback from Sys_Quit and Sys_Error.  It would be better
to run quit through here before the final handoff to the sys code.
===============
*/
void Host_Shutdown( void )
{
	static qboolean isdown = FALSE;

	if (isdown)
		return;
	isdown = TRUE;

	host_initialized = FALSE;

	if (cls[0].state != ca_dedicated)
		ClientDLL_Shutdown();

	Host_DeallocateDynamicData();

	Master_Shutdown(TRUE);

// keep Con_Printf from trying to update the screen
	scr_disabled_for_loading = TRUE;

	S_Shutdown();
	IN_DeactivateMouse();

	Con_Shutdown();

	if (cls[0].state != ca_dedicated)
		VID_Shutdown();

	ReleaseEntityDlls();

	CL_Shutdown(0);

	CM_FreePAS();

	Log_Printf("Server shutdown.\n");
	Log_Close();

	COM_ShutdownFilesystem();
}
