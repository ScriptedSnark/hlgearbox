#ifndef JADE_MEMORY_H
#define JADE_MEMORY_H

#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#define MEMORY_OK					0x81030001
#define MEMORY_ERROR_PARAMETER		0x41030003
#define MEMORY_ERROR_INITIALIZED	0x41030005
#define MEMORY_ERROR_STATE			0x4103000f
#define MEMORY_ERROR_UNAVAILABLE	0x41030010

#define MEMORY_DONT_CARE			0
#define MEMORY_LONG_LIVED			1
#define MEMORY_SHORT_LIVED			2

#define MISC_MEMORY_SIZE			0x10000

#ifdef __cplusplus
extern "C" {
#endif

unsigned int Jade_InitMemory( int size );
unsigned int Jade_ShutdownMemory( void );
void* Jade_Malloc( int size );
void* Jade_MallocTag( int size, const char* tag );
void* Jade_MallocFile( int size, const char* file, int line );
void* Jade_AlignedMalloc( int size, int align );
void* Jade_AlignedMallocTag( int size, int align, const char* tag );
void* Jade_AlignedMallocFile( int size, int align, const char* file, int line );
void Jade_AlignedFree( void* buffer );
void* Jade_Calloc( int count, int size );
void* Jade_CallocTag( int count, int size, const char* tag );
void* Jade_CallocFile( int count, int size, const char* file, int line );
void* Jade_Realloc( void* buffer, int size );
void* Jade_ReallocTag( void* buffer, int size, const char* tag );
void* Jade_ReallocFile( void* buffer, int size, const char* file, int line );
void Jade_Free( void* buffer );
unsigned int Jade_GetAllocatedMemory( int* allocated );
void Jade_SetMemoryHint( int hint );
void Jade_PushMemoryHint( void );
void Jade_PopMemoryHint( void );
void Jade_CheckMemory( void );
void Jade_SetMemoryCheck( int check );
void Jade_ToggleMemoryCheck( void );
unsigned int Jade_ReportMemory( const char* name );
int Jade_GetMemoryTrackSize( void );
unsigned int Jade_OpenOutOfMemoryReport( const char* name );
unsigned int Jade_GetMemorySize( void* buffer, int* size );
int Jade_IsMemoryValid( void* buffer );

unsigned int Jade_InitMiscMemory( int size );
unsigned int Jade_ShutdownMiscMemory( void );
void* Jade_MiscMalloc( int size );
void* Jade_MiscMallocTag( int size, const char* tag );
void* Jade_MiscMallocFile( int size, const char* file, int line );
void* Jade_MiscAlignedMalloc( int size, int align );
void* Jade_MiscAlignedMallocTag( int size, int align, const char* tag );
void* Jade_MiscAlignedMallocFile( int size, int align, const char* file, int line );
void Jade_MiscAlignedFree( void* buffer );
void* Jade_MiscCalloc( int count, int size );
void* Jade_MiscCallocTag( int count, int size, const char* tag );
void* Jade_MiscCallocFile( int count, int size, const char* file, int line );
void* Jade_MiscRealloc( void* buffer, int size );
void* Jade_MiscReallocTag( void* buffer, int size, const char* tag );
void* Jade_MiscReallocFile( void* buffer, int size, const char* file, int line );
void Jade_MiscFree( void* buffer );
unsigned int Jade_GetAllocatedMiscMemory( int* allocated );
void Jade_SetMiscMemoryHint( int hint );
void Jade_PushMiscMemoryHint( void );
void Jade_PopMiscMemoryHint( void );
void Jade_ToggleMiscMemoryCheck( void );
unsigned int Jade_ReportMiscMemory( const char* name );
unsigned int Jade_GetMiscMemorySize( void* buffer, int* size );
int Jade_IsMiscMemoryValid( void* buffer );

void Jade_InitSystemMemory( void );
void Jade_ShutdownSystemMemory( void );
void* Jade_SystemMalloc( int size );
void Jade_SystemFree( void* buffer );

#ifdef __cplusplus
}
#endif

#if !HLGBX_PS2GL
#define malloc( size )			Jade_MallocFile(size, __FILE__, __LINE__)
#define memalign( align, size )	Jade_AlignedMallocFile(size, align, __FILE__, __LINE__)
#define calloc( count, size )	Jade_CallocFile(count, size, __FILE__, __LINE__)
#define realloc( buffer, size )	Jade_ReallocFile(buffer, size, __FILE__, __LINE__)
#define free( buffer )			Jade_Free(buffer)
#else
#define Jade_AlignedFree( buffer )	free(buffer)
#define Jade_MiscCalloc( count, size )	calloc(count, size)
#define Jade_MiscFree( buffer )	free(buffer)
#define Jade_MallocTag( size, tag )	malloc(size)
#define Jade_InitMemory( size )
#define Jade_InitMiscMemory( size )
#define Jade_OpenOutOfMemoryReport( name )
#define Jade_ReportMemory( name )
#define Jade_ReportMiscMemory( name )
#define Jade_SetMemoryHint( hint )
#define Jade_PushMemoryHint( )
#define Jade_PopMemoryHint( )
#define Jade_SetMemoryCheck( check )
#define Jade_CheckMemory( )
#define Jade_ToggleMemoryCheck( )
#endif

#endif
