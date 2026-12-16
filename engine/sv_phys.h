// sv_phys.h
#ifndef SV_PHYS_H
#define SV_PHYS_H

#include "cvar.h"

#ifdef __cplusplus
extern "C" {
#endif

extern cvar_t	sv_bounce;

extern edict_t** g_moved_edict;
extern vec3_t* g_moved_from;

void SV_CheckAllEnts( void );
qboolean SV_RunThink( edict_t* ent );
void SV_Impact( edict_t* e1, edict_t* e2, const trace_t* ptrace );
int ClipVelocity( const float* in, const float* normal, float* out, float overbounce );
int SV_FlyMove( edict_t* ent, float time, trace_t* steptrace );
trace_t SV_PushEntity( edict_t* ent, const float* push );
void SV_Physics( void );
trace_t SV_Trace_Toss( edict_t* ent, edict_t* ignore );

#ifdef __cplusplus
}
#endif

#endif // SV_PHYS_H
