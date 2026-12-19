// host_cmd.h
#ifndef HOST_CMD_H
#define HOST_CMD_H

#include "net.h"

typedef struct master_s
{
	int			heartbeatwaiting;		// Challenge request sent to master
	float		heartbeatwaitingtime;	// Challenge request send time
	int			heartbeatchallenge;
	int			heartbeatsequence;
	float		last_sent;				// Time we sent last heartbeat
	netadr_t	adr;					// Master server address
	struct master_s* next;
} master_t;

extern int			gfNoMasterServer;
extern master_t*	gMasterList;

extern struct saverestore_s* g_pSaveBuffer;
extern int			g_iSaveBufferSize;

void		Master_RequestHeartbeat( master_t* p );
void		Master_Heartbeat( void );
void		Master_AddServer( netadr_t* adr );
void		Master_UseDefault( void );
void		Master_Shutdown( qboolean bUnload );
void		Master_RequestMOTD_f( void );
void		Master_Init( void );

#endif // HOST_CMD_H
