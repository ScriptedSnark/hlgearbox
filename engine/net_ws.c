// net_ws.c

typedef float vec3_t[3];
#include "const.h"
#include "net.h"
#include "cmd.h"
#include "console.h"
#include "cvar.h"
#include "host.h"
#include "host_cmd.h"

#include <stdio.h>
#include <string.h>

cvar_t host_name = { "hostname", "Half-Life" };
cvar_t fakelag = { "fakelag", "0.0" };
cvar_t fakeloss = { "fakeloss", "0.0" };
cvar_t net_scale = { "net_scale", "5" };

int noip = 1;    // Disable IP Support
int noipx;    // Disable IPX Support

netadr_t net_local_adr;

netadr_t	net_from;

byte net_message_buffer[MAX_MSGLEN + PACKET_HEADER + 4];
sizebuf_t	net_message;

#define	MAX_LOOPBACK 4

typedef struct
{
	byte	data[MAX_MSGLEN + PACKET_HEADER + 4];
	int		datalen;
	netsrc_t	source;
} loopmsg_t;

typedef struct
{
	loopmsg_t	msgs[MAX_LOOPBACK];
	unsigned int	get;
	unsigned int	send;
} loopback_t;

loopback_t	loopbacks[NS_SERVER + 1];

/*
====================
NET_CompareAdr

====================
*/
int NET_CompareAdr( netadr_t a, netadr_t b )
{
	if (a.type != b.type)
		return FALSE;

	return a.socket == b.socket;
}

/*
====================
NET_CompareClassBAdr

====================
*/
int NET_CompareClassBAdr( netadr_t a, netadr_t b )
{
	return NET_CompareAdr(a, b);
}

/*
====================
NET_CompareBaseAdr

====================
*/
int NET_CompareBaseAdr( netadr_t a, netadr_t b )
{
	return NET_CompareAdr(a, b);
}

/*
====================
NET_IsReservedAdr

====================
*/
int NET_IsReservedAdr( netadr_t a )
{
	return a.type == NA_LOOPBACK;
}

char net_adr_string[64];

/*
====================
NET_AdrToString

====================
*/
char* NET_AdrToString( netadr_t a )
{
	memset(net_adr_string, 0, sizeof(net_adr_string));

	if (a.type == NA_LOOPBACK)
		sprintf(net_adr_string, "loopback");

	return net_adr_string;
}

char net_base_adr_string[64];

/*
====================
NET_BaseAdrToString

====================
*/
char* NET_BaseAdrToString( netadr_t a )
{
	memset(net_base_adr_string, 0, sizeof(net_base_adr_string));

	if (a.type == NA_LOOPBACK)
		sprintf(net_base_adr_string, "loopback");

	return net_base_adr_string;
}

/*
=============
NET_StringToAdr
=============
*/
int NET_StringToAdr( const char* s, netadr_t* a )
{
	if (!a)
		return FALSE;

	a->type = NA_LOOPBACK;
	a->socket = NS_CLIENT;
	return TRUE;
}

/*
====================
NET_IsLocalAddress

====================
*/
int NET_IsLocalAddress( netadr_t adr )
{
	return adr.type == NA_LOOPBACK;
}

/*
====================
NET_InitMessage

====================
*/
void NET_InitMessage( void )
{
	net_message.data = net_message_buffer;
	net_message.maxsize = MAX_MSGLEN;
}

/*
====================
NET_MessageCapacity

====================
*/
int NET_MessageCapacity( void )
{
	if (net_message.data == net_message_buffer)
		return sizeof(net_message_buffer);

	return net_message.maxsize;
}

/*
=============================================================================

LOOPBACK BUFFERS FOR LOCAL PLAYER

=============================================================================
*/

/*
====================
NET_GetLoopPacket

====================
*/
int NET_GetLoopPacket( netsrc_t sock, netadr_t* in_from, sizebuf_t* msg )
{
	int		i;
	loopback_t* loop;

	if (sock < NS_CLIENT || sock > NS_SERVER)
		return FALSE;

	loop = &loopbacks[sock];

	if (loop->send - loop->get > MAX_LOOPBACK)
		loop->get = loop->send - MAX_LOOPBACK;

	while (loop->get != loop->send)
	{
		i = loop->get & (MAX_LOOPBACK - 1);
		loop->get++;

		if (loop->msgs[i].datalen > NET_MessageCapacity())
			continue;

		memcpy(msg->data, loop->msgs[i].data, loop->msgs[i].datalen);
		msg->cursize = loop->msgs[i].datalen;

		in_from->type = NA_LOOPBACK;
		in_from->socket = loop->msgs[i].source;

		return TRUE;
	}

	return FALSE;
}

/*
====================
NET_SendLoopPacket

====================
*/
void NET_SendLoopPacket( netsrc_t sock, int length, const void* data, netsrc_t dest )
{
	int		i;
	loopback_t* loop;

	if (sock < NS_CLIENT || sock > NS_SERVER || dest < NS_CLIENT || dest > NS_SERVER)
		return;

	if (length < 0 || length > sizeof(loop->msgs[0].data) || (length && !data))
		return;

	loop = &loopbacks[dest];

	i = loop->send & (MAX_LOOPBACK - 1);
	loop->send++;

	if (length)
		memcpy(loop->msgs[i].data, data, length);
	loop->msgs[i].datalen = length;
	loop->msgs[i].source = sock;
}

//=============================================================================

/*
====================
NET_GetPacket

====================
*/
int NET_GetPacket( netsrc_t sock )
{
	if (!net_message.data)
		NET_InitMessage();

	return NET_GetLoopPacket(sock, &net_from, &net_message);
}

/*
====================
NET_SendPacket

====================
*/
void NET_SendPacket( netsrc_t sock, int length, const void* data, netadr_t to, netsrc_t dest )
{
	NET_SendLoopPacket(sock, length, data, dest);
}

//=============================================================================

/*
====================
NET_Config

A single player game will only use the loopback code
====================
*/
int NET_Config( int multiplayer )
{
	noip = 1;
	noipx = 1;

	return 1;
}

/*
====================
NET_Init

====================
*/
void NET_Init( void )
{
	Cmd_AddCommand("maxplayers", MaxPlayers_f);
	Cmd_AddCommand("numclients", NumClients_f);

	//
	// init the message buffer
	//
	NET_InitMessage();

	noip = 1;
	noipx = 1;

	if (COM_CheckParm("-nomaster"))
	{
		Con_Printf("Master server communication disabled.\n");
		gfNoMasterServer = TRUE;
	}

	Con_DPrintf("Base networking initialized.\n");
}
