// comndef.h  -- general definitions

#ifndef COMMON_H
#define COMMON_H

#include "zone.h"

#ifndef _DEF_BYTE_
#define _DEF_BYTE_
typedef unsigned char byte;
#endif

#ifndef TRUE
#define FALSE 0
#define TRUE 1
#endif

#define MAX_COM_TOKEN	1024
#define CD_SECTOR_SIZE	2048
#define MAX_OSPATH		260

struct usercmd_s;
struct link_s;
struct customization_s;

#ifdef __cplusplus
extern "C" {
#endif

//============================================================================

typedef struct sizebuf_s
{
	int		allowoverflow;	// if false, do a Sys_Error
	int		overflowed;		// set to true if the buffer size failed
	byte* data;
	int		maxsize;
	int		cursize;
} sizebuf_t;

void SZ_Alloc( sizebuf_t* buf, int startsize );
void SZ_Clear( sizebuf_t* buf );
void* SZ_GetSpace( sizebuf_t* buf, int length );
void SZ_Write( sizebuf_t* buf, const void* data, int length );
void SZ_Print( sizebuf_t* buf, const char* data );

//============================================================================

extern int bigendien;

extern	short	(*BigShort) (short l);
extern	short	(*LittleShort) (short l);
extern	int		(*BigLong) (int l);
extern	int		(*LittleLong) (int l);
extern	float	(*BigFloat) (float l);
extern	float	(*LittleFloat) (float l);

int LongSwap( int l );

//============================================================================

void MSG_WriteChar( sizebuf_t* sb, int c );
void MSG_WriteByte( sizebuf_t* sb, int c );
void MSG_WriteShort( sizebuf_t* sb, int c );
void MSG_WriteWord( sizebuf_t* sb, int c );
void MSG_WriteLong( sizebuf_t* sb, int c );
void MSG_WriteFloat( sizebuf_t* sb, float f );
void MSG_WriteString( sizebuf_t* sb, const char* s );
void MSG_WriteBuf( sizebuf_t* sb, int iSize, const void* buf );
void MSG_WriteCoord( sizebuf_t* sb, float f );
void MSG_WriteAngle( sizebuf_t* sb, float f );
void MSG_WriteHiresAngle( sizebuf_t* sb, float f );
void MSG_WriteDeltaUsercmd( sizebuf_t* buf, const struct usercmd_s* cmd, const struct usercmd_s* from );

// Streaming bitwise IO
void MSG_StartBitWriting( sizebuf_t* buf );
void MSG_EndBitWriting( sizebuf_t* buf );
void MSG_WriteBit( int value );
void MSG_WriteBits( unsigned int data, int numbits );
void MSG_WriteSignedBits( int data, int numbits );
void MSG_WriteBitAngle( float fAngle, int numbits );
void MSG_WriteBitDeltaUsercmd( const struct usercmd_s* cmd, const struct usercmd_s* from );

extern sizebuf_t net_message;
extern int net_protocol;

extern int msg_readcount;
extern int msg_badread;		// set if a read goes beyond end of message

void MSG_BeginReading( void );
int MSG_ReadChar( void );
int MSG_ReadByte( void );
int MSG_ReadShort( void );
int MSG_ReadWord( void );
int MSG_ReadLong( void );
float MSG_ReadFloat( void );
int MSG_ReadBuf( int iSize, void* pbuf );
int MSG_ReadString( char* string, int size );
char* MSG_ReadStringLine( void );
float MSG_ReadCoord( void );
float MSG_ReadAngle( void );
float MSG_ReadHiresAngle( void );
int MSG_ReadDeltaUsercmd( struct usercmd_s* move, const struct usercmd_s* from );

void MSG_StartBitReading( void );
void MSG_EndBitReading( void );
int MSG_ReadBit( void );
unsigned int MSG_ReadBits( int numbits );
unsigned int MSG_PeekBits( int numbits );
int MSG_ReadSignedBits( int numbits );
float MSG_ReadBitAngle( int numbits );
void MSG_ReadBitDeltaUsercmd( struct usercmd_s* move, const struct usercmd_s* from );

//============================================================================

void Q_memset( void* dest, int fill, int count );
void Q_memcpy( void* dest, const void* src, int count );
int Q_memcmp( const void* m1, const void* m2, int count );
void Q_strcpy( char* dest, const char* src );
void Q_strncpy( char* dest, const char* src, int count );
int Q_strlen( const char* str );
char* Q_strrchr( const char* s, char c );
void Q_strcat( char* dest, const char* src );
int Q_strcmp( const char* s1, const char* s2 );
int Q_strncmp( const char* s1, const char* s2, int count );
int Q_strcasecmp( const char* s1, const char* s2 );
int Q_strncasecmp( const char* s1, const char* s2, int n );
int Q_atoi( const char* str );
float Q_atof( const char* str );
int Q_FileNameCmp( const char* file1, const char* file2 );

//============================================================================

extern int gfExtendedError;
extern char gszDisconnectReason[256];

unsigned char COM_Nibble( char c );
void COM_HexConvert( const char* pszInput, int nInputLength, unsigned char* pOutput );
char* COM_BinPrintf( const unsigned char* buf, int nLen );
void COM_ExplainDisconnection( int bPrint, const char* fmt, ... );

//============================================================================

extern char com_token[MAX_COM_TOKEN];
extern int com_ignorecolons;

char* COM_Parse( char* data );


extern int com_argc;
extern char** com_argv;
extern char com_cmdline[];

int COM_CheckParm( const char* parm );
void COM_InitArgv( int argc, char** argv );
void COM_Init( const char* basedir );

const char* COM_SkipPath( const char* pathname );
void COM_StripExtension( const char* in, char* out );
const char* COM_FileExtension( const char* in );
void COM_FileBase( const char* in, char* out );
void COM_DefaultExtension( char* path, const char* extension );

// does a varargs printf into a temp buffer
char* va( const char* format, ... );
// prints a vector into a temp buffer
char* vstr( float* v );

void COM_Log( const char* pszFile, const char* fmt, ... );
char* MakeProfileName( char* pName );


//============================================================================

extern int com_filesize;

extern char com_gamedir[MAX_OSPATH];
extern char com_cachedir[MAX_OSPATH];

void COM_InitFilesystem( void );
void COM_ShutdownFilesystem( void );
void COM_SetGameDirectory( const char* dir );
void COM_ResetGameDirectory( void );
void COM_Path_f( void );
void COM_FixSlashes( char* pname );
int COM_FindPackedFile( const char* path, int* length, int* sector, int* sectors );
int COM_PackedFileSize( const char* path );

void COM_FreeFile( void* buffer );
byte* COM_LoadFile( const char* path, int usehunk, int* pLength );
byte* COM_LoadStackFile( const char* path, void* buffer, int bufsize );
byte* COM_LoadTempFile( const char* path, int* pLength );
byte* COM_LoadHunkFile( const char* path );
byte* COM_LoadCacheFile( const char* path, cache_user_t* cu, cache_callback_t callback );
byte* COM_LoadFileForMe( const char* path, int* pLength );

void COM_ListMaps( const char* pszSubString );
void ClearLink( struct link_s* l );
void RemoveLink( struct link_s* l );
void InsertLinkBefore( struct link_s* l, struct link_s* before );
void InsertLinkAfter( struct link_s* l, struct link_s* after );
int memsearch( byte* start, int count, int search );
void COM_ClearCustomizationList( struct customization_s* pHead, int bCleanDecals );
int COM_CompareFileTime( char* filename1, char* filename2, int* iCompare );
void COM_GetGameDir( char* szGameDir );

int CD_Init( void );
int CD_FindFile( const char* path, int* length, int* sector, int* sectors );
int CD_TryReadSectors( int sector, int sectors, void* buffer );
void CD_ReadSectors( int sector, int sectors, void* buffer );
unsigned int CD_ReadWord( const unsigned char* p );
int CD_ByteSectors( int length );

#ifdef __cplusplus
}
#endif

#endif // COMMON_H
