// cl_main.c  -- client main loop

typedef float vec3_t[3];
#include "const.h"
#include "client.h"
#include "cl_input.h"
#include "cl_tent.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "crc.h"
#include "cvar.h"
#include "host.h"
#include "host_cmd.h"
#include "info.h"
#include "mathlib.h"
#include "pmove.h"
#include "render.h"
#include "server.h"
#include "sound.h"
#include "sys.h"
#include "vid.h"
#include "view.h"
#include "zone.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "../Gbx/Jade/Memory.h"

// Only send this many requests before timing out.
#define CL_CONNECTION_RETRIES		4

char* CL_GetCDKeyHash( void );
void CL_SendConnectPacket( int localClient );
void CL_DisconnectServer( int localClient );
void ClientDLL_Init( void );
void ClientDLL_HudInit( int localClient );
void SCR_EndLoadingPlaque( void );
void TextMessageInit( void );

cvar_t	cl_himodels = { "cl_himodels", "0", FCVAR_ARCHIVE };
cvar_t	cl_gaitestimation = { "cl_gaitestimation", "1" };
cvar_t	cl_nolerp = { "cl_nolerp", "0" };

cvar_t	cl_spectator_password = { "cl_spectator_password", "0" };

cvar_t	lookspring = { "lookspring", "0", FCVAR_CONFIG };
cvar_t	lookstrafe = { "lookstrafe", "0", FCVAR_ARCHIVE };
cvar_t	cl_skyname = { "cl_skyname", "desert", FCVAR_ARCHIVE };
cvar_t	cl_skycolor_r = { "cl_skycolor_r", "0" };
cvar_t	cl_skycolor_g = { "cl_skycolor_g", "0" };
cvar_t	cl_skycolor_b = { "cl_skycolor_b", "0" };
cvar_t	cl_skyvec_x = { "cl_skyvec_x", "0" };
cvar_t	cl_skyvec_y = { "cl_skyvec_y", "0" };
cvar_t	cl_skyvec_z = { "cl_skyvec_z", "0" };

cvar_t	cl_pred_link = { "cl_pred_link", "1" };
cvar_t	cl_solid_players = { "cl_solid_players", "1" };
cvar_t	cl_nodelta = { "cl_nodelta", "0" };

cvar_t	rcon_address = { "rcon_address", "" };
cvar_t	rcon_port = { "rcon_port", "0" };

cvar_t	cl_resend = { "cl_resend", "6.0" };

cvar_t	cl_downloadinterval = { "cl_downloadinterval", "1.0" };
cvar_t	cl_slisttimeout = { "cl_slist", "10.0" };
cvar_t	cl_allowdownload = { "cl_allowdownload", "1" };
cvar_t	cl_allowupload = { "cl_allowupload", "1" };
cvar_t	cl_upload_max = { "cl_upload_max", "0" };
cvar_t	cl_download_max = { "cl_download_max", "0" };
cvar_t	cl_download_ingame = { "cl_download_ingame", "1" };

// these two are not intended to be set directly
cvar_t	password = { "password", "", FCVAR_USERINFO };
cvar_t	spectator = { "spectator", "", FCVAR_USERINFO };

cvar_t	rate = { "rate", "2500", FCVAR_ARCHIVE | FCVAR_USERINFO };
cvar_t	team = { "team", "", FCVAR_ARCHIVE | FCVAR_USERINFO };
cvar_t	skin = { "skin", "", FCVAR_ARCHIVE | FCVAR_USERINFO };
cvar_t	topcolor = { "topcolor", "0", FCVAR_ARCHIVE | FCVAR_USERINFO };
cvar_t	bottomcolor = { "bottomcolor", "0", FCVAR_ARCHIVE | FCVAR_USERINFO };

cvar_t	cl_pitchup = { "cl_pitchup", "89" };
cvar_t	cl_pitchdown = { "cl_pitchdown", "89" };

client_static_t	cls[MAX_LOCAL_CLIENTS];
client_state_t	cl[MAX_LOCAL_CLIENTS];

int		cl_update_backup[MAX_LOCAL_CLIENTS] = { 8, 8 };
int		cl_update_mask[MAX_LOCAL_CLIENTS] = { 7, 7 };

unsigned char*	cl_entities[MAX_LOCAL_CLIENTS];
lightstyle_t	cl_lightstyle[MAX_LIGHTSTYLES];
dlight_t		cl_dlights[MAX_DLIGHTS];
dlight_t		cl_elights[MAX_ELIGHTS];

int		r_dlightchanged;	// which ones changed
int		r_dlightactive;		// which ones are active

// this is double buffered so the last frame
// can be scanned for oldorigins of trailing objects
unsigned char*	cl_entity_buffers[MAX_LOCAL_CLIENTS][2];

float	ping_time;
char	cl_lastconnect[MAX_LOCAL_CLIENTS][MAX_SERVERNAME];

int		cl_firstinit = 1;

int		cl_snapshotnum;
qboolean	cl_inmovie;
qboolean	g_bSkipDownload;

/*
=================
CL_UpdateSoundFade

Modulates sound volume on the client.
=================
*/
void CL_UpdateSoundFade( int localClient )
{
	soundfade_t* sf = &cls[localClient].soundfade;
	float	fTotal, fHoldEnd;
	float	fGap;
	float	f;
	// Determine current fade value.

	// Assume no fading remains
	sf->nClientSoundFadePercent = 0;

	fHoldEnd = (float)sf->soundFadeOutTime + sf->soundFadeHoldTime;
	fTotal = fHoldEnd + sf->soundFadeInTime;

	// Clock wrapped or reset (BUG) or we've gone far enough
	if (sf->soundFadeStartTime + fTotal <= realtime)
	{
		return;
	}

	fGap = realtime - sf->soundFadeStartTime;

	// We are in the fade time, so determine amount of fade.
	if (sf->soundFadeOutTime && (fGap < sf->soundFadeOutTime))
	{
		// Ramp up
		f = fGap / sf->soundFadeOutTime;
	}
	else if (fGap < fHoldEnd)
	{
		// Stay
		f = 1.0f;
	}
	else if (sf->soundFadeOutTime)
	{
		// Ramp down
		f = (fGap - fHoldEnd) / sf->soundFadeOutTime;
		// backward interpolated...
		f = 1.0f - f;
	}
	else
	{
		return;
	}

	sf->nClientSoundFadePercent = sf->nStartPercent * f;
}

/*
=================
CL_ParseMOTD

Parses MOTD from master server
=================
*/
void CL_ParseMOTD( void )
{
	char line[256];
	master_t* master;

	for (master = gMasterList; master; master = master->next)
	{
		if (NET_CompareAdr(net_from, master->adr))
			break;
	}

	if (!master)
		return;

	Con_Printf("---- MOTD -----\n");
	while (MSG_ReadString(line, sizeof(line)) > 0)
		Con_Printf("%s", line);
	Con_Printf("\n---------------\n");
}

/*
=================
CL_ParseServerList

Parsing M2A_MASTERSERVERS response: byte type + 6 byte IP/Port List
=================
*/
void CL_ParseServerList( void )
{
	char szAddress[128];
	unsigned char cIP[4];
	int i;
	unsigned short iIPPort;
	int nNumAddresses;
	int count = 1;

	MSG_ReadByte();		// Skip \r

	// 4 for the -1 and 1 byte for the 'f' character, and 1 byte skip \r, total 6 bytes
	nNumAddresses = net_message.cursize - 6;

	// Each address is 6 bytes long
	nNumAddresses /= 6;

	while (nNumAddresses-- > 0)
	{
		for (i = 0; i < 4; i++)
			cIP[i] = MSG_ReadByte();

		snprintf(szAddress, sizeof(szAddress), "%i.%i.%i.%i", cIP[0], cIP[1], cIP[2], cIP[3]);

		iIPPort = BigShort((unsigned short)MSG_ReadShort());

		if (count <= 100)
			Con_Printf("%4i:  %s:%i\n", count, szAddress, iIPPort);
		count++;
	}

	Con_Printf("%i total servers\n", count);
}

/*
===================
CL_ParseBatchModList

Parsing M2A_ACTIVEMODS response: modname\r\nusers\r\nservers
===================
*/
void CL_ParseBatchModList( void )
{
	char	szModName[256], szName[256];
	char	szServers[32], szPlayers[32];
	int		nCount = 0;

	MSG_ReadByte();
	szModName[0] = 0;
	szName[0] = 0;

	while (1)
	{
		if (MSG_ReadString(szModName, sizeof(szModName)) <= 0)
		{
			szModName[0] = 0;
			break;
		}

		if (!strcasecmp(szModName, "end-of-list") || !strcasecmp(szModName, "more-in-list"))
			break;

		strcpy(szName, szModName);
		nCount++;

		if (MSG_ReadString(szServers, sizeof(szServers)) >= 0 && MSG_ReadString(szPlayers, sizeof(szPlayers)) >= 0)
			Con_Printf("%3i %5i %s\n", atoi(szServers), atoi(szPlayers), szName);
	}

	Con_Printf("%i servers\n", nCount);

	if (!strcasecmp(szModName, "more-in-list"))
	{
		char szRequest[300];

		snprintf(szRequest, sizeof(szRequest), "%c\r\n%s\r\n", A2M_GETACTIVEMODS, szName);

		Con_DPrintf("Requesting next batch ( >%s ) of mods from %s\n", szName, NET_AdrToString(net_from));

		NET_SendPacket(NS_CLIENT, strlen(szRequest) + 1, szRequest, net_from, NS_SERVER);
	}
	else
	{
		Con_Printf("Done.\n");
	}
}

/*
=================
CL_ParseBatchServerList
=================
*/
void CL_ParseBatchServerList( void )
{
	int i;
	int nNumAddresses;
	int count = 1;
	int unique;
	char packet[5];

	MSG_ReadByte();		// Skip \r

	unique = MSG_ReadLong();

	// Each address is 6 bytes long
	nNumAddresses = (net_message.cursize - 6) / 6;

	while (nNumAddresses-- > 0)
	{
		for (i = 0; i < 6; i++)
			MSG_ReadByte();
		count++;
	}

	Con_Printf("%i servers\n", count);

	if (unique)
	{
		NET_Config(1);

		packet[0] = A2M_GET_SERVERS_BATCH;
		memcpy(&packet[1], &unique, sizeof(unique));

		Con_DPrintf("Requesting next batch ( %i ) server list from %s\n", unique, NET_AdrToString(net_from));
		NET_SendPacket(NS_CLIENT, sizeof(packet), packet, net_from, NS_SERVER);
	}
	else
	{
		Con_Printf("Done.\n");
	}
}

/*
=================
CL_ConnectionlessPacket

Responses to broadcasts, etc
=================
*/
void CL_ConnectionlessPacket( int localClient )
{
	client_static_t* pcls = &cls[localClient];
	int		c, i;
	char	text[MAX_COM_TOKEN];
	char* s;
	unsigned char	data[6];

	MSG_BeginReading();
	MSG_ReadLong();		// skip the -1

	c = MSG_ReadByte();

	switch (c)
	{
	case S2C_CONNECTION:
		for (i = 0; i < 16; i++)
			MSG_ReadByte();

		// Already connected?
		if (pcls->state == ca_connected)
		{
			Con_DPrintf("Duplicate connect ack. received.  Ignored.\n");
			return;
		}

		// Initiate the network channel
		Netchan_Setup(localClient, &pcls->netchan, net_from);

		// Signon process will commence now that server ok'd connection.
		MSG_WriteByte(&pcls->netchan.message, clc_stringcmd);
		MSG_WriteString(&pcls->netchan.message, "new");

		// Report connection success.
		if (strcasecmp("loopback", NET_AdrToString(net_from)))
			Con_Printf("Connection accepted by %s\n", NET_AdrToString(net_from));
		else
			Con_DPrintf("Connection accepted.\n");

		// Mark client as connected
		pcls->state = ca_connected;

		// Need all the signon messages before playing ( or drawing first frame )
		pcls->signon = 0;

		// Bump connection time to now so we don't resend a connection
		// Request
		pcls->connect_time = realtime;
		break;

	case S2C_CHALLENGE:
		if (pcls->state == ca_disconnected)
			return;

		for (i = 0; i < 16; i++)
			MSG_ReadByte();

		pcls->challenge = LongSwap(MSG_ReadLong());

		pcls->authprotocol = MSG_ReadByte();
		if (pcls->authprotocol == 255)
			pcls->authprotocol = PROTOCOL_HASHEDCDKEY;

		if (pcls->authprotocol == PROTOCOL_AUTHCERTIFICATE)
		{
			Con_Printf("The server requires that you be validated through WON.net.\nCould not obtain WON authentication.\n");
			CL_DisconnectServer(localClient);
			return;
		}

		CL_SendConnectPacket(localClient);
		break;

	case S2C_BADPASSWORD:
		if (pcls->state != ca_connecting)
			return;

		if (MSG_ReadString(text, sizeof(text)) < 0)
			text[0] = 0;

		s = text;
		if (!strncasecmp(s, "BADPASSWORD", 11))
			s += 11;
		Con_Printf("%s", s);
		Con_Printf("Invalid server password.\n");
		CL_Disconnect(localClient);
		break;

	case S2C_CONNREJECT:
		if (pcls->state != ca_connecting)
			return;

		if (MSG_ReadString(text, sizeof(text)) >= 0)
			Con_Printf("%s", text);
		CL_Disconnect(localClient);
		break;

	case A2C_PRINT:
		if (MSG_ReadString(text, sizeof(text)) >= 0)
			Con_Printf("%s", text);
		break;

	// ping from somewhere
	case A2A_PING:
		data[0] = 0xFF;
		data[1] = 0xFF;
		data[2] = 0xFF;
		data[3] = 0xFF;
		data[4] = A2A_ACK;
		data[5] = 0;
		NET_SendPacket(localClient, sizeof(data), data, net_from, NS_SERVER);
		break;

	case A2A_ACK:
		if (ping_time != 0.0f)
		{
			Con_Printf("Ping took %.3f ms.\n", (realtime - ping_time) * 1000.0f);
			ping_time = 0.0f;
		}
		break;

	case M2A_MOTD:
		CL_ParseMOTD();
		break;

	case M2A_SERVERS:
		CL_ParseServerList();
		break;

	case M2A_SERVER_BATCH:
		CL_ParseBatchServerList();
		break;

	case M2A_ACTIVEMODS:
		CL_ParseBatchModList();
		break;

	default:
		Con_Printf("Unknown command:\n%c\n", c);
		break;
	}
}

/*
=============
CL_GetMessage
=============
*/
int CL_GetMessage( int localClient )
{
	return NET_GetPacket(localClient) != 0;
}

/*
=================
CL_ReadFromServer

Updates the local time and reads/handles messages on client net connection.
=================
*/
void CL_ReadFromServer( int localClient )
{
	client_static_t* pcls = &cls[localClient];
	client_state_t* pcl = &cl[localClient];

	pcl->oldtime = pcl->time;
	pcl->time += host_frametime;

	while (CL_GetMessage(localClient))
	{
		if (net_message.cursize >= 4 &&
			net_message.data[0] == 0xFF && net_message.data[1] == 0xFF &&
			net_message.data[2] == 0xFF && net_message.data[3] == 0xFF)
		{
			CL_ConnectionlessPacket(localClient);
			continue;
		}

		if (pcls->state == ca_disconnected ||
			pcls->state == ca_connecting)
			continue;

		if (net_message.cursize < 8)
		{
			Con_Printf("%s: Runt packet\n", NET_AdrToString(net_from));
			continue;
		}

		//
		// packet from server, verify source IP address.
		//
		if (!NET_CompareAdr(net_from, pcls->netchan.remote_address))
		{
			Con_Printf("%s:sequenced packet without connection\n", NET_AdrToString(net_from));
			continue;
		}

		if (Netchan_Process(&pcls->netchan))
		{
			// Parse out the commands.
			CL_ParseServerMessage(localClient);
		}
	}
}

/*
================
CL_PrintCustomizations_f
================
*/
void CL_PrintCustomizations_f( void )
{
	int	i, j;
	customization_t* pCust;
	player_info_t* pPlayer;

	if (cls[0].state != ca_active)
	{
		Con_Printf("Can't cl_print_custom, not connected\n");
		return;
	}

	for (i = 0, pPlayer = cl[0].players; i < MAX_CLIENTS; i++, pPlayer++)
	{
		pCust = pPlayer->customdata.pNext;
		if (pCust)
		{
			j = 1;
			Con_DPrintf("CL Customizations:\nPlayer %i:%s\n", i + 1, pPlayer->name);
			while (pCust)
			{
				if (pCust->bInUse)
				{
					CL_PrintResource(j, &pCust->resource);
					j++;
				}
				pCust = pCust->pNext;
			}
			Con_DPrintf("-----------------\n\n");
		}
	}
}

/*
==========================
CL_CreateCustomizationList
==========================
*/
void CL_CreateCustomizationList( void )
{
	player_info_t* pPlayer;

	pPlayer = &cl[0].players[cl[0].playernum];
	pPlayer->customdata.pNext = NULL;
}

/*
=====================
CL_ClearClientState

=====================
*/
void CL_ClearClientState( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	int i;

	if (pcl->frames)
	{
		for (i = 0; i < cl_update_backup[localClient]; i++)
			CL_FreePacketEntities(&pcl->frames[i].packet_entities);

		free(pcl->frames);
	}

	Q_memset(pcl, 0, sizeof(client_state_t));

	pcl->frames = calloc(cl_update_backup[localClient], sizeof(frame_t));
	if (!pcl->frames)
		Sys_Error("Unable to allocate %i client frames", cl_update_backup[localClient]);

	CL_CreateResourceList();
}

/*
=====================
CL_ClearState

=====================
*/
void CL_ClearState( int bQuiet, int localClient )
{
	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS)
		return;

	if (!sv.active)
		Host_ClearMemory(bQuiet);

	CL_ClearClientState(localClient);

	SZ_Clear(&cls[localClient].netchan.message);

// clear other arrays
	memset(cl_dlights, 0, sizeof(cl_dlights));
	memset(cl_elights, 0, sizeof(cl_elights));
	memset(cl_lightstyle, 0, sizeof(cl_lightstyle));

	CL_TempEntInit(localClient);

//
// allocate the efrags and chain together into a free list
//
	R_ClearEfrags(localClient);
}

/*
=====================
CL_Disconnect

Sends a disconnect message to the server
This is also called on Host_Error, so it shouldn't cause any errors
=====================
*/
void CL_Disconnect( int localClient )
{
	client_static_t* pcls;

	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS)
		return;

	pcls = &cls[localClient];
	pcls->connect_time = -99999.0f;
	pcls->connect_retry = 0;

	// stop sounds (especially looping!)
	S_StopAllSounds(1, localClient);

	// if running a local server, shut it down
	if (pcls->state == ca_active
		|| pcls->state == ca_connected
		|| pcls->state == ca_uninitialized
		|| pcls->state == ca_connecting)
	{
		if (pcls->netchan.remote_address.type != NA_UNUSED)
		{
			unsigned char	final[20];

			// Send a drop command.
			final[0] = clc_stringcmd;
			strcpy((char*)(final + 1), "dropclient\n");
			Netchan_Transmit(&pcls->netchan, 13, final, NS_SERVER);
			Netchan_Transmit(&pcls->netchan, 13, final, NS_SERVER);
			Netchan_Transmit(&pcls->netchan, 13, final, NS_SERVER);
		}

		pcls->state = ca_disconnected;

		if (sv.active)
			Host_ShutdownServer(FALSE);
	}

	pcls->signon = 0;

	CL_ClearState(TRUE, localClient);

	CL_DeallocateDynamicData(localClient);

	Cam_Reset(localClient);
}

/*
=====================
CL_DisconnectServer
=====================
*/
void CL_DisconnectServer( int localClient )
{
	CL_Disconnect(localClient);
	if (sv.active)
		Host_ShutdownServer(FALSE);
}

/*
=====================
CL_Disconnect_f

Disconnects user from the server
=====================
*/
void CL_Disconnect_f( void )
{
	int localClient = 0;

	if (Cmd_Argc() != 1)
		localClient = atoi(Cmd_Argv(1));

	CL_DisconnectServer(localClient);
}

/*
=====================
CL_Shutdown
=====================
*/
void CL_Shutdown( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	int i;

	if (pcl->frames)
	{
		for (i = 0; i < cl_update_backup[localClient]; i++)
			CL_FreePacketEntities(&pcl->frames[i].packet_entities);

		free(pcl->frames);
	}

	pcl->frames = NULL;
}

// HL1 CD Key
#define GUID_LEN 13

extern void	(*Launcher_GetCDKey)( char* pszCDKey, int* nLength, int* bDedicated );
extern int	(*Launcher_GetConnectionAuthData)( void* pBuffer, int* nLength );
extern int	(*Launcher_GetVersion)( void );

char	szHashedKeyBuffer[256];

/*
=================
CL_GetCDKeyHash

Connections will now use a hashed cd key value
A LAN server will know not to allows more then xxx users with the same CD Key
=================
*/
char* CL_GetCDKeyHash( void )
{
	char szKeyBuffer[256]; // Keys are about 13 chars long.
	int nKeyLength = GUID_LEN;
	int bDedicated = 0;
	MD5Context_t ctx;
	unsigned char digest[16]; // The MD5 Hash

	if (!Launcher_GetCDKey)
		return NULL;

	// Get the cd key.
	Launcher_GetCDKey(szKeyBuffer, &nKeyLength, &bDedicated);

	// A dedicated server
	if (bDedicated)
	{
		Con_Printf("Key has no meaning on dedicated server...\n");
		return NULL;
	}

	if (nKeyLength <= 0 ||
		nKeyLength >= 256)
	{
		Con_Printf("Bogus key length on CD Key...\n");
		return NULL;
	}

	szKeyBuffer[nKeyLength] = 0;

	// Now get the md5 hash of the key
	memset(&ctx, 0, sizeof(ctx));
	memset(digest, 0, sizeof(digest));

	MD5Init(&ctx);
	MD5Update(&ctx, (unsigned char*)szKeyBuffer, nKeyLength);
	MD5Final(digest, &ctx);
	memset(szHashedKeyBuffer, 0, sizeof(szHashedKeyBuffer));
	strcpy(szHashedKeyBuffer, MD5_Print(digest));
	return szHashedKeyBuffer;
}

/*
=================
CL_SendConnectPacket

called by CL_Connect and CL_CheckResend
If we are in ca_connecting state and we have gotten a challenge
  response before the timeout, send another "connect" request.
=================
*/
void CL_SendConnectPacket( int localClient )
{
	client_static_t* pcls = &cls[localClient];
	netadr_t adr;
	char	data[2048];
	char szServerName[MAX_SERVERNAME];
	char	szCRC[32];
	CRC32_t	crc;
	int		nAuthLength;
	int		nVersion = -1;
	char	szAuthData[2048];
	char	szAuth[4096];

	strcpy(szServerName, pcls->servername);

	// Deal with local connection
	if (!strcasecmp(szServerName, "local"))
		strcpy(szServerName, "localhost");

	if (!NET_StringToAdr(szServerName, &adr))
	{
		Con_Printf("Bad server address\n");
		pcls->connect_time = -99999.0f;
		pcls->connect_retry = 0;
		pcls->state = ca_disconnected;
		return;
	}

	if (pcls->authprotocol == PROTOCOL_AUTHCERTIFICATE)
	{
		if (!Launcher_GetConnectionAuthData(szAuthData, &nAuthLength))
		{
			CL_DisconnectServer(localClient);
			Con_Printf("Error retrieving connection auth data\n");
			return;
		}

		nVersion = Launcher_GetVersion();
		strcpy(szAuth, COM_BinPrintf((unsigned char*)szAuthData, nAuthLength));
		nAuthLength *= 2;
	}
	else
	{
		if (pcls->authprotocol != PROTOCOL_HASHEDCDKEY)
			pcls->authprotocol = PROTOCOL_HASHEDCDKEY;

		nAuthLength = strlen(CL_GetCDKeyHash());
		strcpy(szAuth, CL_GetCDKeyHash());
	}

	CRC32_Init(&crc);
	if (!CRC_File(&crc, "models/player/gordon/gordon.dol"))
	{
		CL_DisconnectServer(localClient);
		Con_Printf("could not find models/player/gordon/gordon.dol\n");
		return;
	}

	sprintf(szCRC, "%d", (int)crc);
	Info_SetValueForStarKey(pcls->userinfo, "*modelcrc", szCRC, sizeof(pcls->userinfo));

	snprintf(data, sizeof(data), "%c%c%c%cconnect %i %i %i %i %i \"%s\" \"%s\"\n",
		255, 255, 255, 255,
		net_protocol,
		pcls->challenge,
		pcls->authprotocol,
		nVersion,
		nAuthLength,
		szAuth,
		pcls->userinfo);  // Send protocol and challenge value

	NET_SendPacket(localClient, strlen(data), data, adr, NS_SERVER);
}

/*
=================
CL_CheckForResend

Resend a connect message if the last one has timed out
=================
*/
void CL_CheckForResend( int localClient )
{
	client_static_t* pcls = &cls[localClient];
	netadr_t	adr;
	char	data[2048];
	char szServerName[MAX_SERVERNAME];

	if (pcls->state == ca_disconnected && sv.active)
	{
		pcls->state = ca_connecting;
		strcpy(pcls->servername, "localhost");
		pcls->authprotocol = PROTOCOL_HASHEDCDKEY;
		CL_SendConnectPacket(localClient);
		return;
	}

	// resend if we haven't gotten a reply yet
	// We only resend during the connection process.
	if (pcls->state != ca_connecting)
		return;

	if (cl_resend.value < 1.5f)
		Cvar_SetValue("cl_resend", 1.5f);
	else if (cl_resend.value > 20.0f)
		Cvar_SetValue("cl_resend", 20.0f);

	// Wait at least the resend # of seconds.
	if ((realtime - pcls->connect_time) < cl_resend.value)
		return;

	strcpy(szServerName, pcls->servername);

	// Deal with local connection.
	if (!strcasecmp(szServerName, "local"))
		strcpy(szServerName, "localhost");

	if (!NET_StringToAdr(szServerName, &adr))
	{
		Con_Printf("Bad server address\n");
		pcls->state = ca_disconnected;
		return;
	}

	// Only retry so many times before failure.
	if (pcls->connect_retry >= CL_CONNECTION_RETRIES)
	{
		COM_ExplainDisconnection(TRUE, "Connection failed after %i retries.\n", CL_CONNECTION_RETRIES);
		pcls->connect_time = -99999.0f;
		pcls->connect_retry = 0;
		pcls->state = ca_disconnected;
		return;
	}

	// Mark time of this attempt.
	pcls->connect_time = realtime;	// for retransmit requests

	// Display appropriate message
	if (strcasecmp(szServerName, "localhost"))
	{
		if (pcls->connect_retry == 0)
			Con_Printf("Connecting to %s...\n", szServerName);
		else
			Con_Printf("Retrying %s...\n", szServerName);
	}

	pcls->connect_retry++;

	// Request another challenge value.
	sprintf(data, "%c%c%c%cgetchallenge\n", 255, 255, 255, 255);
	NET_SendPacket(localClient, strlen(data), data, adr, NS_SERVER);
}

/*
=====================
CL_Retry_f
=====================
*/
void CL_Retry_f( void )
{
	char	szCommand[MAX_SERVERNAME + 10];

	if (!cl_lastconnect[0][0])
	{
		Con_Printf("Can't retry, no previous connection\n");
		return;
	}

	sprintf(szCommand, "connect %s\n", cl_lastconnect[0]);
	Cbuf_AddText(szCommand);
	Con_Printf("Commencing connection retry to %s\n", cl_lastconnect[0]);
}

/*
=====================
CL_Connect_f

User command to connect to server
=====================
*/
void CL_Connect_f( int localClient )
{
	client_static_t* pcls = &cls[localClient];
	const char* server;
	char	name[MAX_SERVERNAME];

	if (Cmd_Argc() < 2)
	{
		Con_Printf("usage: connect <server>\n");
		return;
	}

	server = Cmd_Args();
	if (!server)
		return;

	// Get new server name
	strncpy(cl_lastconnect[localClient], server, MAX_SERVERNAME - 1);
	cl_lastconnect[localClient][MAX_SERVERNAME - 1] = 0;

	// Disconnect from current server
	// Don't call Host_Disconnect, because we don't want to shutdown the listen server!
	CL_Disconnect(localClient);

	memset(name, 0, sizeof(name));
	strncpy(name, server, sizeof(name) - 1);

	memset(msg_buckets, 0, sizeof(msg_buckets));
	memset(total_data, 0, sizeof(total_data));

	strncpy(pcls->servername, name, sizeof(pcls->servername) - 1);

	// For the check for resend timer to fire a connection / getchallenge request.
	pcls->state = ca_connecting;
	// Force connection request to fire.
	pcls->connect_time = -99999.0f;

	pcls->connect_retry = 0;

	gfExtendedError = FALSE;

	// If it's not a single player connection, initialize networking
	if (strncasecmp(pcls->servername, "local", 5))
	{
		// allow remote
		NET_Config(1);
	}
}

/*
=================
CL_SignonReply

A svc_signonnum has been received, perform a client side setup
=================
*/
void CL_SignonReply( int localClient )
{
	client_static_t* pcls = &cls[localClient];
	char 	str[8192];

	Con_DPrintf("CL_SignonReply: %i\n", pcls->signon);

	switch (pcls->signon)
	{
	case 1:
		MSG_WriteByte(&pcls->netchan.message, clc_stringcmd);
		sprintf(str, "spawn %i %s", cl[localClient].servercount, pcls->spawnparms);
		MSG_WriteString(&pcls->netchan.message, str);
		break;

	case 2:
		MSG_WriteByte(&pcls->netchan.message, clc_stringcmd);
		MSG_WriteString(&pcls->netchan.message, "begin");
		Cache_Report();		// print remaining memory
		break;

	case 3:
		SCR_EndLoadingPlaque();		// allow normal screen updates
		break;
	}
}

/*
====================
CL_PrintEntities_f
====================
*/
void CL_PrintEntities_f( void )
{
	cl_entity_t* ent;
	int		i, localClient;

	localClient = atoi(Cmd_Argv(1));
	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS || !cl_entities[localClient])
		return;

	ent = (cl_entity_t*)cl_entities[localClient];
	for (i = 0; i < cl[localClient].num_entities; i++, ent++)
	{
		Con_Printf("%3i:", i);

		if (!ent->model)
		{
			Con_Printf("EMPTY\n");
			continue;
		}

		Con_Printf("%s:%2i  (%5.1f,%5.1f,%5.1f) [%5.1f %5.1f %5.1f]\n",
			ent->model->name,
			(int)ent->frame,
			ent->origin[0], ent->origin[1], ent->origin[2],
			ent->angles[0], ent->angles[1], ent->angles[2]);
	}
}

/*
===============
CL_TakeSnapshot_f

Generates a filename and calls the vidwin.c function to write a .bmp file
===============
*/
void CL_TakeSnapshot_f( void )
{
	cl_entity_t* world = (cl_entity_t*)cl_entities[0];
	char	base[MAX_QPATH];
	char	filename[MAX_QPATH];

	if (cl[0].num_entities && world && world->model)
		COM_FileBase(world->model->name, base);
	else
		strcpy(base, "Snapshot");

	snprintf(filename, sizeof(filename), "%s%04d.bmp", base, cl_snapshotnum);
	cl_snapshotnum++;

	VID_TakeSnapshot(filename);
}

/*
===============
CL_StartMovie_f

Sets the engine up to dump frames
===============
*/
void CL_StartMovie_f( void )
{
	if (cmd_source != src_command)
		return;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("startmovie <filename>\n");
		return;
	}

	cl_inmovie = TRUE;
	VID_WriteBuffer(Cmd_Argv(1));
	Con_Printf("Started recording movie...\n");
}

/*
===============
CL_EndMovie_f

Ends frame dumping
===============
*/
void CL_EndMovie_f( void )
{
	if (!cl_inmovie)
	{
		Con_Printf("No movie started.\n");
	}
	else
	{
		cl_inmovie = FALSE;
		Con_Printf("Stopped recording movie...\n");
	}
}

/*
=====================
CL_View_f

Debugging changes the view entity to the specified index
=====================
*/
void CL_View_f( void )
{
	int i;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("cl_view entity#\nCurrent %i\n", cl[0].viewentity);
		return;
	}

	i = atoi(Cmd_Argv(1));
	if (i == 0 || i >= cl[0].num_entities)
		return;

	cl[0].viewentity = i;
	vid.recalc_refdef = TRUE;
	Con_Printf("View entity set to %i\n", i);
}

/*
============
SetPal

Debugging tool, just flashes the screen
============
*/
void SetPal( int i )
{
}

/*
=================
CL_AllocDlight

=================
*/
dlight_t* CL_AllocDlight( int key )
{
	int	i;
	dlight_t* dl;

// first look for an exact key match
	if (key)
	{
		dl = cl_dlights;
		for (i = 0; i < MAX_DLIGHTS; i++, dl++)
		{
			if (dl->key == key)
			{
				memset(dl, 0, sizeof(*dl));
				dl->key = key;
				r_dlightchanged |= (1U << i);
				r_dlightactive |= (1U << i);
				return dl;
			}
		}
	}

// then look for anything else
	dl = cl_dlights;
	for (i = 0; i < MAX_DLIGHTS; i++, dl++)
	{
		if (dl->die < cl[0].time)
		{
			memset(dl, 0, sizeof(*dl));
			dl->key = key;
			r_dlightchanged |= (1U << i);
			r_dlightactive |= (1U << i);
			return dl;
		}
	}

	dl = &cl_dlights[0];
	memset(dl, 0, sizeof(*dl));
	dl->key = key;
	r_dlightchanged |= (1 << 0);
	r_dlightactive |= (1 << 0);
	return dl;
}

/*
=================
CL_AllocElight

=================
*/
dlight_t* CL_AllocElight( int key )
{
	int	i;
	dlight_t* el;

// first look for an exact key match
	if (key)
	{
		el = cl_elights;
		for (i = 0; i < MAX_ELIGHTS; i++, el++)
		{
			if (el->key == key)
			{
				memset(el, 0, sizeof(*el));
				el->key = key;
				return el;
			}
		}
	}

// then look for anything else
	el = cl_elights;
	for (i = 0; i < MAX_ELIGHTS; i++, el++)
	{
		if (el->radius > 0 && el->die == 0)
			continue;

		if (el->die < cl[0].time)
		{
			memset(el, 0, sizeof(*el));
			el->key = key;
			return el;
		}
	}

	el = &cl_elights[0];
	memset(el, 0, sizeof(*el));
	el->key = key;
	return el;
}

/*
===============
CL_DecayLights
===============
*/
void CL_DecayLights( void )
{
	int			i;
	dlight_t* dl;
	float		time;

	r_dlightchanged = 0;
	r_dlightactive = 0;

	time = cl[0].time - cl[0].oldtime;

	dl = cl_dlights;

	for (i = 0; i < MAX_DLIGHTS; i++, dl++)
	{
		if (dl->radius != 0)
		{
			if (dl->die != 0 && dl->die < cl[0].time)
			{
				r_dlightchanged |= (1U << i);
				dl->radius = 0;
			}
			else if (dl->decay)
			{
				r_dlightchanged |= (1U << i);

				dl->radius -= time * dl->decay;
				if (dl->radius < 0)
					dl->radius = 0;
			}
			if (dl->radius != 0)
			{
				r_dlightactive |= (1U << i);
			}
		}
	}

	dl = cl_elights;
	for (i = 0; i < MAX_ELIGHTS; i++, dl++)
	{
		if (!dl->radius)
			continue;
		if (dl->die != 0 && dl->die < cl[0].time)
		{
			dl->radius = 0;
			continue;
		}

		dl->radius -= time * dl->decay;
		if (dl->radius < 0)
			dl->radius = 0;
	}
}

/*
===============
CL_TouchLight

===============
*/
void CL_TouchLight( dlight_t* dl )
{
	int i;

	i = dl - cl_dlights;
	if (i >= 0 && i < MAX_DLIGHTS)
		r_dlightchanged |= 1U << i;
}

/*
===============
CL_LerpPoint

Determines the fraction between the last two messages that the objects
should be put at.
===============
*/
float CL_LerpPoint( int localClient )
{
	client_state_t* pcl = &cl[localClient];
	float	f, frac;

	f = pcl->mtime[0] - pcl->mtime[1];

	if (!f || cl_nolerp.value || (sv.active && !fakelag.value))
	{
		pcl->time = pcl->mtime[0];
		return 1;
	}

	if (f > 0.1f)
	{	// dropped packet, or start of demo
		pcl->mtime[1] = pcl->mtime[0] - 0.1f;
		f = 0.1f;
	}
	frac = (pcl->time - pcl->mtime[1]) / f;
//Con_Printf("frac: %f\n", frac);
	if (frac < 0)
	{
		if (frac < -0.01f)
		{
			SetPal(1);
			pcl->time = pcl->mtime[1];
//				Con_Printf("low frac\n");
		}
		frac = 0;
	}
	else if (frac > 1)
	{
		if (frac > 1.01f)
		{
			SetPal(2);
			pcl->time = pcl->mtime[0];
//				Con_Printf("high frac\n");
		}
		frac = 1;
	}
	else
		SetPal(0);

	return frac;
}

/*
=================
CL_SendCmd
=================
*/
void CL_SendCmd( int localClient )
{
	client_static_t* pcls = &cls[localClient];
	client_state_t* pcl = &cl[localClient];
	sizebuf_t	buf;
	unsigned char	data[128];
	int			i, mask, msec;
	usercmd_t* cmd, * oldcmd, nullcmd;
	int			checksumIndex;
	int			seq_hash;

	if (pcls->state == ca_dedicated ||
		pcls->state == ca_disconnected ||
		pcls->state == ca_connecting)
		return;

	if (!pcl->frames)
		return;

	// save this command off for prediction
	mask = cl_update_mask[localClient];
	i = pcls->netchan.outgoing_sequence & mask;
	cmd = &pcl->frames[i].cmd;
	pcl->frames[i].senttime = realtime;
	pcl->frames[i].receivedtime = -1;		// we haven't gotten a reply yet

	memset(cmd, 0, sizeof(*cmd));

//	seq_hash = (cls.netchan.outgoing_sequence & 0xffff) ; // ^ QW_CHECK_HASH;
	seq_hash = pcls->netchan.outgoing_sequence;

	// get basic movement from keyboard
	if (pcls->signon == SIGNONS)
	{
		// get basic movement from keyboard
		CL_BaseMove(cmd, localClient);

		// allow mice or other external controllers to add to the move
		IN_Move(cmd, localClient);
	}

// send this and the previous cmds in the message, so
// if the last packet was dropped, it can be recovered
	memset(&buf, 0, sizeof(buf));
	buf.maxsize = sizeof(data);
	buf.cursize = 0;
	buf.data = data;

	MSG_WriteByte(&buf, clc_move);

	// save the position for a checksum byte
	checksumIndex = buf.cursize;
	MSG_WriteByte(&buf, 0);

	VectorCopy(pcl->viewangles, cmd->angles);

	msec = (int)(host_frametime * 1000.0f);
	if (msec > 250)
		msec = 100;
	cmd->msec = msec;

	cmd->buttons = CL_ButtonBits(1, localClient);
	cmd->impulse = in_impulse[localClient];

	// if we are spectator, try autocam
	if (pcl->spectator)
	{
		Cam_Track(cmd, localClient);
		Cam_FinishMove(cmd, localClient);
	}

	memset(&nullcmd, 0, sizeof(nullcmd));

	i = (pcls->netchan.outgoing_sequence - 2) & mask;
	cmd = &pcl->frames[i].cmd;
	MSG_WriteDeltaUsercmd(&buf, cmd, &nullcmd);
	oldcmd = cmd;

	i = (pcls->netchan.outgoing_sequence - 1) & mask;
	cmd = &pcl->frames[i].cmd;
	MSG_WriteDeltaUsercmd(&buf, cmd, oldcmd);
	oldcmd = cmd;

	i = (pcls->netchan.outgoing_sequence) & mask;
	cmd = &pcl->frames[i].cmd;
	MSG_WriteDeltaUsercmd(&buf, cmd, oldcmd);

	// calculate a checksum over the move commands
	buf.data[checksumIndex] = COM_BlockSequenceCRCByte(
		buf.data + checksumIndex + 1, buf.cursize - checksumIndex - 1,
		seq_hash);

	memcpy(&pcl->cmd, cmd, sizeof(pcl->cmd));

	in_impulse[localClient] = 0;

	// request delta compression of entities
	if (pcls->netchan.outgoing_sequence - pcl->validsequence >= cl_update_backup[localClient] - 1)
		pcl->validsequence = 0;

	if (pcl->validsequence && !cl_nodelta.value && pcls->state == ca_active)
	{
		pcl->frames[pcls->netchan.outgoing_sequence & mask].delta_sequence = pcl->validsequence;
		MSG_WriteByte(&buf, clc_delta);
		MSG_WriteByte(&buf, pcl->validsequence & 255);
	}
	else
		pcl->frames[pcls->netchan.outgoing_sequence & mask].delta_sequence = -1;

//
// deliver the message
//
	Netchan_Transmit(&pcls->netchan, buf.cursize, buf.data, NS_SERVER);
}

/*
=================
CL_SendResourceListBlock

=================
*/
void CL_SendResourceListBlock( void )
{
	int		i;
	int		arg;

	arg = MSG_ReadLong();
	i = MSG_ReadLong();
	if (msg_badread)
		return;

	if (cls[0].state == ca_dedicated || cls[0].state == ca_disconnected)
	{
		Con_Printf("custom resource list not valid -- not connected\n");
		return;
	}

	if (arg != cl[0].servercount)
	{
		Con_Printf("CL_SendResourceListBlock_f from different level\n");
		return;
	}

	if (i)
	{
		Con_Printf("custom resource list request out of range\n");
		return;
	}

	if (!cls[0].netchan.message.data || cls[0].netchan.message.maxsize < 7)
		return;

	MSG_WriteByte(&cls[0].netchan.message, clc_resourcelist);
	MSG_WriteShort(&cls[0].netchan.message, 0);
	MSG_WriteShort(&cls[0].netchan.message, 0);
	MSG_WriteShort(&cls[0].netchan.message, 0);
}

/*
==============
CL_AddResource
==============
*/
resource_t* CL_AddResource( int type, char* name, int size, int bFatalIfMissing, int index )
{
	return NULL;
}

/*
=====================
CL_CreateResourceList
=====================
*/
void CL_CreateResourceList( void )
{
}

/*
====================
CL_SkipDownload_f
====================
*/
void CL_SkipDownload_f( void )
{
	if (!cls[0].download)
		return;

	g_bSkipDownload = TRUE;
}

/*
====================
CL_AllowDownload_f
====================
*/
void CL_AllowDownload_f( void )
{
	cl_allowdownload.value = !cl_allowdownload.value;

	if (!cl_allowdownload.value)
		Con_Printf("Client downloading disabled.\n");
	else
		Con_Printf("Client downloading enabled.\n");
}

/*
====================
CL_AllowUpload_f
====================
*/
void CL_AllowUpload_f( void )
{
	cl_allowupload.value = !cl_allowupload.value;

	if (!cl_allowupload.value)
		Con_Printf("Client uploading disabled.\n");
	else
		Con_Printf("Client uploading enabled.\nMax. upload size is %i", (int)cl_upload_max.value);
}

/*
=============
CL_PrintLogos
=============
*/
void CL_PrintLogos( void )
{
}

/*
=====================
CL_FullServerinfo_f

=====================
*/
void CL_FullServerinfo_f( void )
{
	if (Cmd_Argc() != 2)
	{
		Con_Printf("usage: fullserverinfo <complete info string>\n");
		return;
	}

	if (strlen(Cmd_Argv(1)) < sizeof(cl[0].serverinfo))
		strcpy(cl[0].serverinfo, Cmd_Argv(1));
}

/*
=================
CL_Init
=================
*/
void CL_Init( int localClient )
{
	client_state_t* pcl;
	unsigned char* entities;
	char	szName[16];
	char* userinfo;

	if (localClient < 0 || localClient >= MAX_LOCAL_CLIENTS || cl_entity_buffers[localClient][0])
		return;

	Jade_PushMemoryHint();
	Jade_SetMemoryHint(MEMORY_SHORT_LIVED);
	entities = calloc(2 * CL_ENTITY_BACKUP, CL_ENTITY_SIZE);
	Jade_PopMemoryHint();
#if HLGBX_FIXES
	if (!entities)
	{
		Sys_Error("Unable to allocate client entities");
		return;
	}
#endif

	cl_entity_buffers[localClient][0] = entities;
	cl_entity_buffers[localClient][1] = entities + CL_ENTITY_BACKUP * CL_ENTITY_SIZE;

	if (localClient == 1)
	{
		g_pSaveBuffer = (struct saverestore_s*)entities;
		g_iSaveBufferSize = 2 * CL_ENTITY_BACKUP * CL_ENTITY_SIZE;
	}

	userinfo = cls[localClient].userinfo;
	sprintf(szName, "name_%d", localClient);
	Info_SetValueForKey(userinfo, "name", szName, sizeof(cls[localClient].userinfo));
	Info_SetValueForKey(userinfo, "topcolor", "0", sizeof(cls[localClient].userinfo));
	Info_SetValueForKey(userinfo, "bottomcolor", "0", sizeof(cls[localClient].userinfo));
	Info_SetValueForKey(userinfo, "rate", "2500", sizeof(cls[localClient].userinfo));

	CL_InitTEnts(localClient);

	if (cl_firstinit)
	{
		V_Init();
		TextMessageInit();
		ClientDLL_Init();
	}

	ClientDLL_HudInit(localClient);

//
// register our commands
//
	if (cl_firstinit)
	{
		Cvar_RegisterVariable(&password);
		Cvar_RegisterVariable(&spectator);
		Cvar_RegisterVariable(&team);
		Cvar_RegisterVariable(&skin);
		Cvar_RegisterVariable(&topcolor);
		Cvar_RegisterVariable(&bottomcolor);
		Cvar_RegisterVariable(&rate);
		Cvar_RegisterVariable(&cl_himodels);
		Cvar_RegisterVariable(&cl_backspeed);
		Cvar_RegisterVariable(&cl_nolerp);
		Cvar_RegisterVariable(&cl_resend);
		Cvar_RegisterVariable(&rcon_address);
		Cvar_RegisterVariable(&rcon_port);
		Cvar_RegisterVariable(&cl_spectator_password);
		Cvar_RegisterVariable(&cl_pred_link);
		Cvar_RegisterVariable(&cl_solid_players);
		Cvar_RegisterVariable(&cl_slisttimeout);
		Cvar_RegisterVariable(&cl_downloadinterval);
		Cvar_RegisterVariable(&cl_upload_max);
		Cvar_RegisterVariable(&cl_download_max);
		Cvar_RegisterVariable(&cl_download_ingame);
		Cvar_RegisterVariable(&cl_allowdownload);
		Cvar_RegisterVariable(&cl_allowupload);
		Cvar_RegisterVariable(&cl_pred_maxtime);
		Cvar_RegisterVariable(&cl_pred_fraction);

		Cmd_AddCommand("fullserverinfo", CL_FullServerinfo_f);
		Cmd_AddCommand("retry", CL_Retry_f);
		Cmd_AddCommand("disconnect", CL_Disconnect_f);
		Cmd_AddCommand("snapshot", CL_TakeSnapshot_f);
		Cmd_AddCommand("startmovie", CL_StartMovie_f);
		Cmd_AddCommand("endmovie", CL_EndMovie_f);
		Cmd_AddCommand("entities", CL_PrintEntities_f);
		Cmd_AddCommand("cl_view", CL_View_f);
		Cmd_AddCommand("cl_messages", CL_DumpMessageLoad_f);
		Cmd_AddCommand("cl_bitcounts", CL_BitCounts_f);
		Cmd_AddCommand("cl_usr", CL_UserMsgs_f);
		Cmd_AddCommand("cl_allow_upload", CL_AllowUpload_f);
		Cmd_AddCommand("cl_allow_download", CL_AllowDownload_f);
		Cmd_AddCommand("allowupload", CL_AllowUpload_f);
		Cmd_AddCommand("skipdl", CL_SkipDownload_f);
		Cmd_AddCommand("cl_print_custom", CL_PrintCustomizations_f);

		memset(bitcounts, 0, sizeof(bitcounts));
		memset(playerbitcounts, 0, sizeof(playerbitcounts));
		memset(custombitcounts, 0, sizeof(custombitcounts));
	}

	Cvar_RegisterVariable(&cl_name[localClient]);
	Cvar_RegisterVariable(&cl_model[localClient]);

	if (cl_firstinit)
	{
		CL_InitPrediction();

		CL_InitCam();
		Pmove_Init();
	}

	pcl = &cl[localClient];
	memset(pcl, 0, sizeof(client_state_t));

	pcl->frames = calloc(cl_update_backup[localClient], sizeof(frame_t));
	if (!pcl->frames)
	{
		Sys_Error("Unable to allocate %i client frames", cl_update_backup[localClient]);
		return;
	}

	cl_firstinit = 0;
}
