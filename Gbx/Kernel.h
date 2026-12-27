#ifndef GBX_KERNEL_H
#define GBX_KERNEL_H

#include "../engine/sys.h"

#ifdef __cplusplus
extern "C" {
#endif

void Sys_SetDiscMode( int mode );
int Sys_GetDiscMode( void );
void Sys_LoadIopModule( const char* path );
int Sys_InitIOP( void );
int Sys_Shutdown( void );
void Sys_ExitThread( void );

typedef struct sys_hostfile_s sys_hostfile_t;

sys_hostfile_t* Sys_OpenHostFile( const char* path, const char* mode );
void Sys_CloseHostFile( sys_hostfile_t* file );
int Sys_ReadHostFile( void* buffer, int size, int count, sys_hostfile_t* file );
int Sys_HostFileEOF( sys_hostfile_t* file );
int Sys_SeekHostFile( sys_hostfile_t* file, int offset, int origin );
int Sys_TellHostFile( sys_hostfile_t* file );
int Sys_HostFileLength( sys_hostfile_t* file );
void Sys_InitMilliseconds( void );
uint64_t Sys_ElapsedMilliseconds( uint64_t start, uint64_t end );
void Sys_Delay( uint64_t milliseconds );

void* FS_Open( const char* path, const char* mode );
void FS_Close( void* file );
int FS_Read( void* data, int size, int count, void* file );
int FS_Write( const void* data, int size, int count, void* file );
int FS_Eof( void* file );
int FS_Seek( void* file, int offset, int origin );
int FS_Tell( void* file );
int FS_Flush( void* file );
int FS_FPrintf( void* file, const char* fmt, ... );

#ifdef __cplusplus
}
#endif

#endif
