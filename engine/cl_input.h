// cl_input.h
#ifndef CL_INPUT_H
#define CL_INPUT_H

#include "cvardef.h"
#include "protocol.h"
#include "usermsg.h"

#define KB_DOWN		1
#define KB_IMPULSE_DOWN	2
#define KB_IMPULSE_UP	4

typedef struct
{
	int down[2];
	int state;
} kbutton_t;

#ifndef PITCH
#define ROLL	2
#define PITCH	0
#define YAW		1
#endif

extern kbutton_t in_mlook[MAX_LOCAL_CLIENTS], in_strafe[MAX_LOCAL_CLIENTS];
extern kbutton_t in_leftStickXLook[MAX_LOCAL_CLIENTS], in_leftStickYLook[MAX_LOCAL_CLIENTS];
extern kbutton_t in_rightStickXLook[MAX_LOCAL_CLIENTS], in_rightStickYLook[MAX_LOCAL_CLIENTS];
extern kbutton_t in_leftStickForwardMove[MAX_LOCAL_CLIENTS], in_leftStickSideMove[MAX_LOCAL_CLIENTS];
extern kbutton_t in_rightStickForwardMove[MAX_LOCAL_CLIENTS], in_rightStickSideMove[MAX_LOCAL_CLIENTS];
extern int in_impulse[MAX_LOCAL_CLIENTS];
extern int in_cancel[MAX_LOCAL_CLIENTS];
extern int in_forwardAnalog[MAX_LOCAL_CLIENTS];
extern int in_sideAnalog[MAX_LOCAL_CLIENTS];
extern cvar_t cl_yawspeed, cl_pitchspeed, cl_pitchup, cl_pitchdown, lookspring;
extern cvar_t cl_forwardspeed;
extern cvar_t cl_nodelta;
extern cvar_t sensitivity[MAX_LOCAL_CLIENTS];
extern cvar_t joyyawsensitivity[MAX_LOCAL_CLIENTS], joypitchsensitivity[MAX_LOCAL_CLIENTS];
extern cvar_t lookstrafe, m_filter;
extern cvar_t m_yaw[MAX_LOCAL_CLIENTS], m_forward[MAX_LOCAL_CLIENTS], m_side[MAX_LOCAL_CLIENTS];
extern int iMouseInUse;

extern int cam_thirdperson;
extern float cam_ofs[3];

#ifdef __cplusplus
extern "C" {
#endif

void CAM_StartMouseMove( void );
void CAM_EndMouseMove( void );
void IN_Init( void );
void IN_InitMouse( void );
void IN_Shutdown( void );
void IN_ShowMouse( void );
void IN_ActivateMouse( void );
void IN_DeactivateMouse( void );
void IN_MouseEvent( int state );
void IN_Accumulate( void );
void IN_ClearStates( void );
void IN_Move( usercmd_t* cmd, int localClient );
void CL_RegisterInputCvars( int localClient );
float CL_KeyState( kbutton_t* key );
void CL_BaseMove( usercmd_t* cmd, int localClient );
int CL_ButtonBits( int resetState, int localClient );
void CL_ResetButtonBits( int bits, int localClient );

void CAM_Init( void );
void CAM_Think( void );
void CAM_ClearStates( void );

#ifdef __cplusplus
}
#endif

#endif
