#ifndef MEMORYCARD_H
#define MEMORYCARD_H

enum
{
	MEMORYCARD_TYPE_PS2,
	MEMORYCARD_TYPE_PS1,
	MEMORYCARD_TYPE_POCKET,
	MEMORYCARD_TYPE_NONE
};

enum
{
	MEMORYCARD_FORMATTED,
	MEMORYCARD_UNFORMATTED,
	MEMORYCARD_FORMAT_UNKNOWN
};

enum
{
	MEMORYCARD_READ,
	MEMORYCARD_WRITE,
	MEMORYCARD_READWRITE
};

enum
{
	MEMORYCARD_SUCCESS,
	MEMORYCARD_NO_CARD,
	MEMORYCARD_NOT_FORMATTED,
	MEMORYCARD_CANNOT_FORMAT,
	MEMORYCARD_CANNOT_UNFORMAT,
	MEMORYCARD_CHANGED,
	MEMORYCARD_NO_SPACE,
	MEMORYCARD_NOT_FOUND,
	MEMORYCARD_DENIED = 9,
	MEMORYCARD_TOO_MANY_FILES,
	MEMORYCARD_CANNOT_CLOSE,
	MEMORYCARD_OPEN_DENIED,
	MEMORYCARD_DIRECTORY_DENIED,
	MEMORYCARD_DIRECTORY_NOT_EMPTY,
	MEMORYCARD_IO_DENIED,
	MEMORYCARD_INVALID_FILE,
	MEMORYCARD_CANNOT_REPLACE,
	MEMORYCARD_NO_SEARCH,
	MEMORYCARD_ERROR
};

extern char g_szMemoryCardDirectory[16];
extern int g_fMemoryCardInitialized;

void MemoryCard_Init( const char* pszExecutable );
void MemoryCard_Update( void );
void MemoryCard_UpdateSlot( int iSlot );
int MemoryCard_HasCard( int iSlot );
int MemoryCard_CardChanged( int iSlot );
int MemoryCard_GetType( int iSlot );
int MemoryCard_GetFormat( int iSlot );
int MemoryCard_FreeSpace( int iSlot );
int MemoryCard_AllocatedFileBytes( int iLength );
int MemoryCard_IsPS2Card( int iSlot );
int MemoryCard_Format( int iSlot );
int MemoryCard_Unformat( int iSlot );
int MemoryCard_MakeDirectory( int iSlot, const char* pszPath );
int MemoryCard_Delete( int iSlot, const char* pszPath );
int MemoryCard_Rename( int iSlot, const char* pszPath, const char* pszName );
int MemoryCard_Open( int iSlot, const char* pszPath, int fCreate, int iAccess, int* pFile );
int MemoryCard_Close( int iFile );
int MemoryCard_Read( int iFile, void* pBuffer, int iLength, int* pRead );
int MemoryCard_Write( int iFile, const void* pBuffer, int iLength, int* pWritten );
int MemoryCard_FindFirst( int iSlot, const char* pszPath, int* pSearch, char* pszName );
int MemoryCard_FindNext( int iSearch, int* pFound, char* pszName );
void MemoryCard_FindClose( int iSearch );
int MemoryCard_GetFileSize( int iSlot, const char* pszPath, int* pLength );
int MemoryCard_FileExists( int iSlot, const char* pszPath );
int MemoryCard_ReadFile( int iSlot, const char* pszPath, int iLength, void* pBuffer );
int MemoryCard_WriteFile( int iSlot, const char* pszPath, int iLength, const void* pBuffer );

#endif
