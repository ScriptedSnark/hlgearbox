#ifndef CDREAD_H
#define CDREAD_H

#include <sifrpc.h>

#ifdef __cplusplus
extern "C" {
#endif

extern SifRpcClientData_t g_CDClient;

enum
{
	CD_SWAP_BUSY,
	CD_SWAP_TRAY_OPEN,
	CD_SWAP_WAIT_DISC,
	CD_SWAP_READY,
	CD_SWAP_WRONG_DISC = 5,
	CD_SWAP_INACTIVE
};

int CD_InitRPC( void );
int CD_UsingRPC( void );
void CD_PauseRPC( void );
void CD_ResumeRPC( void );
void CD_StopMusic( void );
void CD_PauseMusic( void );
void CD_ResumeMusic( void );
int CD_SetDirectory( const char *path );
int CD_FindAddon( int *length, int *sector, int *sectors );
int CD_BeginSwap( void );
int CD_PollSwap( void );
void CD_EndSwap( void );

#ifdef __cplusplus
}
#endif

#endif
