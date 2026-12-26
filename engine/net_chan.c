// net_chan.c

#include "net.h"
#include "client.h"
#include "cmd.h"
#include "console.h"
#include "cvar.h"
#include "host.h"
#include "server.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*

packet header
-------------
31	sequence
1	does this message contain a reliable payload
31	acknowledge sequence
1	acknowledge receipt of even/odd message

The remote connection never knows if it missed a reliable message, the
local side detects that it has been dropped by seeing a sequence acknowledge
higher thatn the last reliable sequence, but without the correct evon/odd
bit for the reliable set.

If the sender notices that a reliable message has been dropped, it will be
retransmitted.  It will not be retransmitted again until a message after
the retransmit has been acknowledged and the reliable still failed to get there.

if the sequence number is -1, the packet should be handled without a netcon

The reliable message can be added to at any time by doing
MSG_Write* (&netchan->message, <data>).

If the message buffer is overflowed, either by a single message, or by
multiple frames worth piling up while the last reliable transmit goes
unacknowledged, the netchan signals a fatal error.

Reliable messages are allways placed first in a packet, then the unreliable
message is included if there is sufficient room.

To the receiver, there is no distinction between the reliable and unreliable
parts of the message, they are just processed out as a single larger message.

Illogical packet sequence numbers cause the packet to be dropped, but do
not kill the connection.  This, combined with the tight window of valid
reliable acknowledgement numbers provides protection against malicious
address spoofing.

*/

int		net_drop;
float	net_rate;
cvar_t	showpackets = { "showpackets", "0" };
cvar_t	showdrop = { "showdrop", "0" };
cvar_t	r_netgraph = { "r_netgraph", "0" };
cvar_t	net_chokeloopback = { "netchokeloop", "0" };
cvar_t	sv_lan = { "sv_lan", "0" };

#define	FLOW_OUTGOING	0
#define	FLOW_INCOMING	1

#define	UDP_HEADER		28

/*
===============
Netchan_UpdateFlow
================
*/
void Netchan_UpdateFlow( netchan_t* chan )
{
	int			i, j, last;
	int			bytes;
	float		seconds;
	flow_t* flow;
	flowstats_t* stat, * prev;

	bytes = 0;
	seconds = 0.0f;

	for (i = 0; i < 2; i++)
	{
		flow = &chan->flow[i];

		if (realtime - flow->nextcompute < 0.1f)
			continue;

		flow->nextcompute = realtime + 0.1f;

		last = flow->current - 1;
		stat = &flow->stats[last & (MAX_LATENT - 1)];

		for (j = 1; j < MAX_LATENT; j++)
		{
			prev = &flow->stats[(last - j) & (MAX_LATENT - 1)];
			seconds += stat->time - prev->time;
			bytes += prev->size;
			stat = prev;
		}

		if (seconds)
			flow->kbytespersec = ((float)bytes / seconds) * (1.0f / 1024.0f);
		else
			flow->kbytespersec = 0.0f;

		flow->avgkbytespersec = flow->avgkbytespersec * (2.0f / 3.0f) + flow->kbytespersec * (1.0f / 3.0f);
	}
}

/*
===============
Net_Rate_f

Calculates the amount of bytes per second max that the server can send you data
===============
*/
void Net_Rate_f( void )
{
	float	fNewRate;

	if (Cmd_Argc() != 2)
	{
		Con_Printf("Usage:  rate <num>\nTransmission rate (bytes/sec)\nCurrent:  %.5f\n", net_rate);
		return;
	}

	fNewRate = atof(Cmd_Argv(1));
	if (fNewRate == 0.0f)
	{
		fNewRate = DEFAULT_RATE;
	}

	if (fNewRate < MIN_RATE || fNewRate > MAX_RATE)
	{
		Con_Printf("Rate:  Maximum %f, Minimum %f\n", MAX_RATE, MIN_RATE);
		return;
	}

	net_rate = fNewRate;
	cls[0].netchan.rate = fNewRate;
}

/*
===============
Netchan_OutOfBand

Sends an out-of-band datagram
================
*/
void Netchan_OutOfBand( netsrc_t sock, netadr_t adr, int length, const void* data, netsrc_t dest )
{
	sizebuf_t	send;
	byte		send_buf[MAX_MSGLEN + PACKET_HEADER];

	if (length < 0 || length > MAX_MSGLEN + PACKET_HEADER - 4 || (length && !data))
		return;

// write the packet header
	memset(&send, 0, sizeof(send));
	send.data = send_buf;
	send.maxsize = sizeof(send_buf);

	MSG_WriteLong(&send, -1);	// -1 sequence means out of band
	if (length)
		SZ_Write(&send, data, length);

// send the datagram
	NET_SendPacket(sock, send.cursize, send.data, adr, dest);
}

char net_oob_text[8192];

/*
===============
Netchan_OutOfBandPrint

Sends a text message in an out-of-band datagram
================
*/
void Netchan_OutOfBandPrint( netsrc_t sock, netadr_t adr, netsrc_t dest, const char* format, ... )
{
	va_list		argptr;
	int			len;

	va_start(argptr, format);
	len = vsnprintf(net_oob_text, sizeof(net_oob_text), format, argptr);
	va_end(argptr);

	if (len >= 0 && len < sizeof(net_oob_text))
		Netchan_OutOfBand(sock, adr, len + 1, net_oob_text, dest);
}


/*
==============
Netchan_Setup

called to open a channel to a remote system
==============
*/
void Netchan_Setup( netsrc_t socketnumber, netchan_t* chan, netadr_t adr )
{
	memset(chan, 0, sizeof(*chan));

	chan->sock = socketnumber;
	chan->remote_address = adr;
	chan->last_received = realtime;
	chan->connect_time = realtime;
	chan->rate = net_rate;

	chan->message.data = chan->message_buf;
	chan->message.allowoverflow = TRUE;
	chan->message.maxsize = MAX_MSGLEN;
}



/*
===============
Netchan_Transmit

tries to send an unreliable message to a connection, and handles the
transmition / retransmition of the reliable messages.

A 0 length will still generate a packet and deal with the reliable messages.
================
*/
void Netchan_Transmit( netchan_t* chan, int length, byte* data, int dest )
{
	sizebuf_t	send;
	byte		send_buf[MAX_MSGLEN + PACKET_HEADER];
	int			send_reliable;
	unsigned	w1, w2;
	int			i;
	float		rate;
	flow_t* flow;

// check for message overflow
	if (chan->message.overflowed)
	{
		chan->fatal_error = TRUE;
		Con_Printf("%s:Outgoing message overflow\n",
			NET_AdrToString(chan->remote_address));
		return;
	}

	if (length < 0 || (length && !data))
		return;

// if the remote side dropped the last reliable message, resend it
	send_reliable = FALSE;

	if (chan->incoming_acknowledged > chan->last_reliable_sequence
		&& chan->incoming_reliable_acknowledged != chan->reliable_sequence)
		send_reliable = TRUE;

// if the reliable transmit buffer is empty, copy the current message out
	if (!chan->reliable_length && chan->message.cursize)
	{
		memcpy(chan->reliable_buf, chan->message_buf, chan->message.cursize);
		chan->reliable_length = chan->message.cursize;
		chan->message.cursize = 0;
		chan->reliable_sequence ^= 1;
		send_reliable = TRUE;
	}

// write the packet header
	memset(&send, 0, sizeof(send));
	send.data = send_buf;
	send.maxsize = sizeof(send_buf);

	w1 = chan->outgoing_sequence | (send_reliable << 31);
	w2 = chan->incoming_sequence | (chan->incoming_reliable_sequence << 31);

	chan->outgoing_sequence++;

	MSG_WriteLong(&send, w1);
	MSG_WriteLong(&send, w2);

// copy the reliable message to the packet first
	if (send_reliable)
	{
		SZ_Write(&send, chan->reliable_buf, chan->reliable_length);
		chan->last_reliable_sequence = chan->outgoing_sequence;
	}

	// Is there room for the unreliable payload?
	if (send.maxsize - send.cursize >= length)
	{
		if (length)
			SZ_Write(&send, data, length);
	}
	else
	{
		Con_DPrintf("Netchan_Transmit:  Unreliable would overfow, ignoring\n");
	}

// Deal with packets that are too small for some networks
	if (send.cursize < 16)
	{
		for (i = 0; i < 16; i++)
			MSG_WriteByte(&send, clc_nop);
	}

// send the datagram
	i = chan->outgoing_sequence & (MAX_LATENT - 1);
	chan->outgoing_size[i] = send.cursize;
	chan->outgoing_time[i] = realtime;

	flow = &chan->flow[FLOW_OUTGOING];
	i = flow->current & (MAX_LATENT - 1);
	flow->stats[i].size = send.cursize + UDP_HEADER;
	flow->stats[i].time = realtime;
	flow->current++;
	Netchan_UpdateFlow(chan);

	NET_SendPacket(chan->sock, send.cursize, send.data, chan->remote_address, dest);

	if (sv.active && sv_lan.value)
		rate = 1.0f / DEFAULT_RATE;
	else
		rate = 1.0f / chan->rate;

	if (chan->cleartime < realtime)
		chan->cleartime = realtime + send.cursize * rate;
	else
		chan->cleartime += send.cursize * rate;

	if (showpackets.value)
		Con_Printf("--> s=%i(%i) a=%i(%i) %i ",
			w1 & ~(1 << 31),
			send_reliable,
			chan->incoming_sequence,
			chan->incoming_reliable_sequence,
			send.cursize);

	if (showpackets.value)
		Con_Printf("\n");
}

/*
===============
Netchan_UpdateLatency
================
*/
void Netchan_UpdateLatency( netchan_t* chan, int latency, float frame_rate )
{
	int			i;
	float		totallatency, totalrate;

	i = chan->good_count & (MAX_RATE_HISTORY - 1);
	chan->history[i].latency = latency;
	chan->history[i].frame_rate = frame_rate;

	chan->frame_latency = 0.0f;
	chan->frame_rate = 0.0f;

	if (chan->good_count < MAX_RATE_HISTORY)
		return;

	totallatency = 0.0f;
	totalrate = 0.0f;

	for (i = 0; i < MAX_RATE_HISTORY; i++)
	{
		totallatency += chan->history[i].latency;
		totalrate += chan->history[i].frame_rate;
	}

	chan->frame_latency = totallatency * (1.0f / MAX_RATE_HISTORY);
	chan->frame_rate = totalrate * (1.0f / MAX_RATE_HISTORY);
}

/*
=================
Netchan_Process

called when the current net_message is from remote_address
modifies net_message so that it points to the packet payload
=================
*/
int Netchan_Process( netchan_t* chan )
{
	unsigned		sequence, sequence_ack;
	unsigned		reliable_ack, reliable_message;
	int				i;
	float			frametime;
	flow_t* flow;

	if (!NET_CompareAdr(net_from, chan->remote_address))
		return FALSE;

	if (!net_message.data || net_message.cursize < PACKET_HEADER
		|| net_message.cursize > NET_MessageCapacity())
		return FALSE;

// get sequence numbers
	MSG_BeginReading();
	sequence = MSG_ReadLong();
	sequence_ack = MSG_ReadLong();

	if (msg_badread)
		return FALSE;

	reliable_message = sequence >> 31;
	reliable_ack = sequence_ack >> 31;

	sequence &= ~(1 << 31);
	sequence_ack &= ~(1 << 31);

	if (showpackets.value)
		Con_Printf("<-- s=%i(%i) a=%i(%i) %i ",
			sequence,
			reliable_message,
			sequence_ack,
			reliable_ack,
			net_message.cursize);

	if (showpackets.value)
		Con_Printf("\n");

//
// discard stale or duplicated packets
//
	if (sequence <= (unsigned)chan->incoming_sequence)
	{
		if (showdrop.value)
			Con_Printf("%s:Out of order packet %i at %i\n",
				NET_AdrToString(chan->remote_address),
				sequence,
				chan->incoming_sequence);
		return FALSE;
	}

//
// dropped packets don't keep the message from being used
//
	net_drop = sequence - (chan->incoming_sequence + 1);
	if (net_drop > 0)
	{
		chan->drop_count += 1;

		if (showdrop.value)
			Con_Printf("%s:Dropped %i packets at %i\n",
				NET_AdrToString(chan->remote_address),
				net_drop,
				sequence);
	}

//
// if the current outgoing reliable message has been acknowledged
// clear the buffer to make way for the next
//
	if (reliable_ack == (unsigned)chan->reliable_sequence)
		chan->reliable_length = 0;	// it has been received

//
// if this message contains a reliable message, bump incoming_reliable_sequence
//
	chan->incoming_sequence = sequence;
	chan->incoming_acknowledged = sequence_ack;
	chan->incoming_reliable_acknowledged = reliable_ack;
	if (reliable_message)
		chan->incoming_reliable_sequence ^= 1;

//
// the message can now be read from the current message pointer
// update statistics counters
//
	frametime = realtime - chan->last_received;
	if (frametime < 0.001f)
		frametime = 0.001f;
	if (frametime > 0.5f)
		frametime = 0.5f;

	Netchan_UpdateLatency(chan, chan->outgoing_sequence - sequence_ack, 1.0f / frametime);
	chan->good_count += 1;

	chan->last_received = realtime;

	flow = &chan->flow[FLOW_INCOMING];
	i = flow->current & (MAX_LATENT - 1);
	flow->stats[i].size = net_message.cursize + UDP_HEADER;
	flow->stats[i].time = realtime;
	flow->current++;
	Netchan_UpdateFlow(chan);

	return TRUE;
}

/*
===============
Netchan_Init

===============
*/
void Netchan_Init( void )
{
	Cvar_RegisterVariable(&showpackets);
	Cvar_RegisterVariable(&showdrop);
	Cvar_RegisterVariable(&r_netgraph);
	Cvar_RegisterVariable(&net_chokeloopback);

	Cmd_AddCommand("uprate", Net_Rate_f);

	net_rate = DEFAULT_RATE;
}
