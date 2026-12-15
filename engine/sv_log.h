// sv_log.h
#ifndef SV_LOG_H
#define SV_LOG_H

#include "cvardef.h"

#ifdef __cplusplus
extern "C" {
#endif

extern cvar_t mp_logfile;
extern cvar_t mp_logecho;

void Log_Printf( const char* fmt, ... );
void Log_Close( void );
void Log_Open( void );
void Log_PrintServerVars( void );
void SV_SetLogAddress_f( void );
void SV_ServerLog_f( void );

#ifdef __cplusplus
}
#endif

#endif // SV_LOG_H
