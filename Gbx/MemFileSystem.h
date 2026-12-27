#ifndef GBX_MEMFILESYSTEM_H
#define GBX_MEMFILESYSTEM_H

#define MEMFS_MAX_PATH 256

typedef struct MemFile MemFile;

#ifdef __cplusplus
extern "C" {
#endif

void MemFS_Init( void );
void MemFS_Shutdown( void );
void MemFS_ImportDisc( const char* path, const char* name );
void MemFS_Create( const char* name, int capacity );
void MemFS_AddFile( const char* name, void* data, int length );
MemFile* MemFS_Open( const char* name, const char* mode );
int MemFS_Close( MemFile* file );
void MemFS_Remove( const char* name );
void MemFS_Rename( const char* name, const char* newName );
int MemFS_Exists( const char* name );
int MemFS_FindFirst( const char* pattern, char* name );
int MemFS_FindNext( int handle, char* name );
void MemFS_FindClose( int handle );
float MemFS_Time( const char* name );
void MemFS_TouchFile( const char* name );
void MemFS_SaveToHost( const char* name, const char* path );
int MemFS_SaveToCard( const char* name, const char* path, int slot );
int MemFS_ReadFromCard( MemFile* file, int cardFile, int bytes );
void MemFS_MoveMatchesToLongTerm( const char* pattern );
void MemFS_MoveFileToLongTerm( const char* name );
int MemFS_Compare( const char* left, const char* right );
int MemFS_Printf( MemFile* file, const char* format, ... );
int MemFS_Read( void* data, int size, int count, MemFile* file );
int MemFS_Write( const void* data, int size, int count, MemFile* file );
int MemFS_Seek( MemFile* file, int offset, int origin );
int MemFS_Tell( MemFile* file );
int MemFS_Size( MemFile* file );
void* MemFS_Buffer( MemFile* file );
int MemFS_AddWrittenBytes( MemFile* file, int bytes );
int MemFS_Advance( MemFile* file, int bytes );
int MemFS_Copy( MemFile* source, MemFile* dest, int bytes );

void MemFS_Compress( const char* name, int level );
void MemFS_Decompress( const char* source, const char* dest );

#ifdef __cplusplus
}

int MemFS_Size( const char* name );
#endif

#endif
