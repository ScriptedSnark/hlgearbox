#ifndef NET_H
#define NET_H

#include "common.h"

#define MAX_MSGLEN 14100
#define MAX_DATAGRAM (MAX_MSGLEN + 8)
#define MAX_LOOPBACK_PACKET (MAX_DATAGRAM + 4)
#define MAX_LATENT 32
#define MAX_RATE_HISTORY 64

typedef enum netsrc_s
{
	NS_CLIENT,
	NS_CLIENT2,
	NS_SERVER
} netsrc_t;

typedef enum
{
	NA_UNUSED,
	NA_LOOPBACK
} netadrtype_t;

typedef struct netadr_s
{
	netadrtype_t type;
	int socket;
} netadr_t;

typedef struct
{
	int size;
	float time;
} flowstats_t;

typedef struct
{
	flowstats_t stats[MAX_LATENT];
	int current;
	float nextcompute;
	float kbytespersec;
	float avgkbytespersec;
} flow_t;

typedef struct
{
	int latency;
	float frame_rate;
} netchan_history_t;

typedef struct netchan_s
{
	netadr_t remote_address;
	netsrc_t sock;
	int fatal_error;
	float last_received;
	float connect_time;
	float frame_latency;
	float frame_rate;
	int drop_count;
	int good_count;
	int skippedupdates;
	float cleartime;
	float rate;
	int incoming_sequence;
	int incoming_acknowledged;
	int incoming_reliable_acknowledged;
	int incoming_reliable_sequence;
	int outgoing_sequence;
	int reliable_sequence;
	int last_reliable_sequence;
	sizebuf_t message;
	unsigned char message_buf[MAX_MSGLEN];
	int reliable_length;
	unsigned char reliable_buf[MAX_MSGLEN];
	int outgoing_size[MAX_LATENT];
	float outgoing_time[MAX_LATENT];
	netchan_history_t history[MAX_RATE_HISTORY];
	flow_t flow[2];
} netchan_t;

#ifdef __cplusplus
extern "C" {
#endif

extern netadr_t net_from;
extern int net_drop;

void NET_Init( void );
int NET_MessageCapacity( void );
int NET_GetPacket( netsrc_t sock );
void NET_SendPacket( netsrc_t sock, int length, const void *data, netadr_t to, netsrc_t dest );
int NET_CompareAdr( netadr_t a, netadr_t b );
int NET_CompareBaseAdr( netadr_t a, netadr_t b );
int NET_CompareClassBAdr( netadr_t a, netadr_t b );
int NET_IsReservedAdr( netadr_t adr );
int NET_IsLocalAddress( netadr_t adr );
char *NET_AdrToString( netadr_t adr );
char *NET_BaseAdrToString( netadr_t adr );
int NET_StringToAdr( const char *text, netadr_t *adr );

void Netchan_Init( void );
void Netchan_Setup( netsrc_t sock, netchan_t *chan, netadr_t addr );
void Netchan_OutOfBand( netsrc_t sock, netadr_t addr, int length, const void *data, netsrc_t destination );
void Netchan_OutOfBandPrint( netsrc_t sock, netadr_t addr, netsrc_t destination, const char *fmt, ... );
void Netchan_Transmit( netchan_t *chan, int length, unsigned char *data, int destination );
int Netchan_Process( netchan_t *chan );

#ifdef __cplusplus
}
#endif

#endif
