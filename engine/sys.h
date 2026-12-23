// sys.h -- non-portable functions
#ifndef SYS_H
#define SYS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void Sys_InitFloatTime( void );
uint64_t Sys_Milliseconds( void );
float Sys_FloatTime( void );
void Sys_Error( const char* fmt, ... );
int Sys_InitializeGameDLL( void );
extern void (*Launcher_GetCDKey)( char* key, int* length, int* dedicated );
extern int (*pfnLauncherValidGame)( void );
extern int (*pfnLauncherAuthenticate)( void );
extern void (*Launcher_Frame)( void );

#ifdef __cplusplus
}
#endif

#endif // SYS_H
