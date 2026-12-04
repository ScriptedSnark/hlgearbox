#ifndef GBX_PAD_H
#define GBX_PAD_H

#include "../engine/cvardef.h"
#include <stdint.h>

#define PAD_PORTS 2
#define PAD_SLOTS 4
#define PAD_ACTUATOR_EFFECTS 10

#ifdef __cplusplus
extern "C" {
#endif

extern cvar_t vibratePlayer[PAD_PORTS];
extern cvar_t smallAnalogZone[PAD_PORTS];
extern cvar_t m_pitch[PAD_PORTS];
extern cvar_t joyyawthreshold, joypitchthreshold;
extern int padReady[PAD_PORTS];
extern int padGameNotice[PAD_PORTS], padFrontendNotice[PAD_PORTS];
extern float padSideMove[PAD_PORTS], padForwardMove[PAD_PORTS];

void Pad_Init( void );
void Pad_Shutdown( void );
void Pad_Open( int port, int slot );
void Pad_Close( int port, int slot );
int Pad_IsOpen( int port, int slot );
void Pad_Update( int inputMode );
void Pad_Move( int localClient );
uint64_t Pad_LastInput( void );
void Pad_ResetIdleTime( void );
int Pad_HasRecentInput( uint64_t milliseconds );
void Pad_ClearActuators( void );
void Pad_PauseActuators( void );
void Pad_ResumeActuators( void );
void Pad_UpdateActuators( void );
void Pad_QueueActuators( int localClient, unsigned char small, unsigned char large, float duration );
int MsgFunc_SetActuator( int localClient, const char *name, int size, void *buffer );

#ifdef __cplusplus
}
#endif

#endif
