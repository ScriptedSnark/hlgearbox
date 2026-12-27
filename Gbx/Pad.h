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
float Pad_TrianglePressed( int handle, int refresh );
float Pad_CirclePressed( int handle, int refresh );
float Pad_CrossPressed( int handle, int refresh );
float Pad_SquarePressed( int handle, int refresh );
float Pad_L1Pressed( int handle, int refresh );
float Pad_R1Pressed( int handle, int refresh );
float Pad_L2Pressed( int handle, int refresh );
float Pad_R2Pressed( int handle, int refresh );
float Pad_LeftPressed( int handle, int refresh );
float Pad_RightPressed( int handle, int refresh );
float Pad_DownPressed( int handle, int refresh );
float Pad_UpPressed( int handle, int refresh );
float Pad_L3Pressed( int handle, int refresh );
float Pad_R3Pressed( int handle, int refresh );
float Pad_StartPressed( int handle, int refresh );
float Pad_SelectPressed( int handle, int refresh );
float Pad_Triangle( int handle, int refresh );
float Pad_Circle( int handle, int refresh );
float Pad_Cross( int handle, int refresh );
float Pad_Square( int handle, int refresh );
float Pad_L1( int handle, int refresh );
float Pad_R1( int handle, int refresh );
float Pad_L2( int handle, int refresh );
float Pad_R2( int handle, int refresh );
float Pad_Left( int handle, int refresh );
float Pad_Right( int handle, int refresh );
float Pad_Up( int handle, int refresh );
float Pad_Down( int handle, int refresh );
float Pad_L3( int handle, int refresh );
float Pad_R3( int handle, int refresh );
float Pad_LeftStickX( int handle, int refresh );
float Pad_LeftStickY( int handle, int refresh );
float Pad_RightStickX( int handle, int refresh );
float Pad_RightStickY( int handle, int refresh );
float Pad_Start( int handle, int refresh );
float Pad_Select( int handle, int refresh );
int Pad_ValidHandle( unsigned int handle );
void Pad_ClearActuators( void );
void Pad_PauseActuators( void );
void Pad_ResumeActuators( void );
void Pad_UpdateActuators( void );
void Pad_QueueActuators( int localClient, unsigned char small, unsigned char large, float duration );
int MsgFunc_SetActuator( int localClient, const char* name, int size, void* buffer );

#ifdef __cplusplus
}
#endif

#endif
