#ifndef HOST_H
#define HOST_H

#include "cvardef.h"

#define DLL_ACTIVE 1
#define DLL_PAUSED 2
#define ENG_NORMAL (1 << 0)
#define ENG_NOLOADCONSOLE (1 << 2)
#define ENG_ESCAPEEXITS (1 << 4)
#define STATE_DORMANT 0
#define STATE_ENDLOGO 2

typedef struct
{
	char *basedir;
	char *cachedir;
	int argc;
	char **argv;
	void *membase;
	int memsize;
} quakeparms_t;

#ifdef __cplusplus
extern "C" {
#endif

extern quakeparms_t host_parms;
extern int host_numclients;
extern int host_initialized;
extern int isDedicated;
extern int giActive, giSubState, giStateInfo;
extern int host_framecount;
extern int scr_skipupdate;
extern float host_frametime;
extern float host_time;
extern float realtime;
extern float oldrealtime;
extern cvar_t fps_single, host_framerate, host_speeds, allowGame;
extern int g_fPlayerFreeze;
int Host_FilterTime( float time );
int Host_Init( quakeparms_t *parms );
int Host_Frame( float time, int state, int *stateInfo );
void Host_Error( const char *fmt, ... );
void Host_ServerFrame( void );
void Host_ShutdownServer( int crash );
void Host_FindMaxClients( void );
void Host_InitLocal( void );
void Host_Connect_f( void );
void Host_Reconnect_f( void );
void Host_SoundFade_f( void );
void MaxPlayers_f( void );
void NumClients_f( void );

#ifdef __cplusplus
}
#endif

#endif
