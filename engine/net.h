// net.h -- Half-Life's interface to the networking layer
#ifndef NET_H
#define NET_H

#include "common.h"

#define	MAX_MSGLEN		14100	// max length of a reliable message

// bytes per second
#define	MIN_RATE		500.0f
#define DEFAULT_RATE	9999.0f // Default data rate
#define	MAX_RATE		10000.0f

#define	PACKET_HEADER	8

typedef enum netsrc_s
{
	NS_CLIENT,
	NS_CLIENT2,
	NS_SERVER
} netsrc_t;

typedef enum
{
	NA_UNUSED,
	NA_LOOPBACK,
	NA_BROADCAST,
	NA_IP
} netadrtype_t;

typedef struct netadr_s
{
	netadrtype_t	type;
	int				socket;
} netadr_t;

#ifdef __cplusplus
extern "C" {
#endif

extern	netadr_t	net_local_adr;
extern	netadr_t	net_from;		// address of who sent the packet

// Start up networking
void		NET_Init( void );
// Retrieve packets from network layer
int			NET_GetPacket( netsrc_t sock );
int			NET_MessageCapacity( void );
// Send packet over network layer
void		NET_SendPacket( netsrc_t sock, int length, const void* data, netadr_t to, netsrc_t dest );
// Start up/shut down sockets layer
int			NET_Config( int multiplayer );

// Compare addresses
int			NET_CompareAdr( netadr_t a, netadr_t b );
int			NET_CompareClassBAdr( netadr_t a, netadr_t b );
int			NET_CompareBaseAdr( netadr_t a, netadr_t b );
int			NET_IsReservedAdr( netadr_t a );
// Address conversion
char* NET_AdrToString( netadr_t a );
char* NET_BaseAdrToString( netadr_t a );
int			NET_StringToAdr( const char* s, netadr_t* a );
int			NET_IsLocalAddress( netadr_t adr );

//============================================================================

#define	MAX_LATENT	32

#define	MAX_RATE_HISTORY	64

typedef struct
{
	int			size;
	float		time;
} flowstats_t;

typedef struct
{
	flowstats_t	stats[MAX_LATENT];
	int			current;
	float		nextcompute;
	float		kbytespersec;
	float		avgkbytespersec;
} flow_t;

typedef struct
{
	int			latency;
	float		frame_rate;
} netchan_history_t;

typedef struct netchan_s
{
	// Address this channel is talking to.
	netadr_t	remote_address;

	// NS_SERVER, NS_CLIENT or NS_MULTICAST, depending on channel.
	netsrc_t	sock;

	int			fatal_error;

	float		last_received;		// for timeouts

	// Time when channel was connected.
	float		connect_time;

// the statistics are cleared at each client begin, because
// the server connecting process gives a bogus picture of the data
	float		frame_latency;		// rolling average
	float		frame_rate;

	int			drop_count;			// dropped packets, cleared each level
	int			good_count;			// cleared each level
	int			skippedupdates;

// bandwidth estimator
	float		cleartime;			// if realtime > nc->cleartime, free to go
	float		rate;				// seconds / byte

// sequencing variables
	int			incoming_sequence;
	int			incoming_acknowledged;
	int			incoming_reliable_acknowledged;	// single bit

	int			incoming_reliable_sequence;		// single bit, maintained local

	int			outgoing_sequence;
	int			reliable_sequence;			// single bit
	int			last_reliable_sequence;		// sequence number of last send

// reliable staging and holding areas
	sizebuf_t	message;		// writing buffer to send to server
	byte		message_buf[MAX_MSGLEN];

	int			reliable_length;
	byte		reliable_buf[MAX_MSGLEN];	// unacked reliable message

// time and size data to calculate bandwidth
	int			outgoing_size[MAX_LATENT];
	float		outgoing_time[MAX_LATENT];

	netchan_history_t	history[MAX_RATE_HISTORY];
	flow_t		flow[2];
} netchan_t;

extern	int	net_drop;		// packets dropped before this one

extern	int	noip;    // Disable IP Support
extern	int	noipx;    // Disable IPX Support

// Initialize subsystem
void	Netchan_Init( void );
void	Netchan_Transmit( netchan_t* chan, int length, byte* data, int dest );
void	Netchan_OutOfBand( netsrc_t sock, netadr_t adr, int length, const void* data, netsrc_t dest );
void	Netchan_OutOfBandPrint( netsrc_t sock, netadr_t adr, netsrc_t dest, const char* format, ... );
int		Netchan_Process( netchan_t* chan );
void	Netchan_Setup( netsrc_t socketnumber, netchan_t* chan, netadr_t adr );

#ifdef __cplusplus
}
#endif

#endif // NET_H
