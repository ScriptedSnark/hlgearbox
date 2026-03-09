#ifndef COMMON_H
#define COMMON_H

#include "zone.h"

#define MAX_COM_TOKEN 1024
#define CD_SECTOR_SIZE 2048
#define MAX_OSPATH 260

struct usercmd_s;

typedef struct sizebuf_s
{
	int allowoverflow;
	int overflowed;
	unsigned char *data;
	int maxsize;
	int cursize;
} sizebuf_t;

#ifdef __cplusplus
extern "C" {
#endif

extern int com_argc;
extern char **com_argv;
extern char com_token[MAX_COM_TOKEN];
extern int com_ignorecolons;
extern int com_filesize;
extern char com_gamedir[MAX_OSPATH];
extern char com_cachedir[MAX_OSPATH];
extern sizebuf_t net_message;
extern int msg_readcount;
extern int msg_badread;
extern int net_protocol;

int Q_atoi( const char *str );
int COM_CheckParm( const char *parm );
void COM_Init( const char *basedir );
int LongSwap( int value );
char *COM_Parse( char *data );
unsigned char *COM_LoadFile( const char *path, int usehunk, int *length );
unsigned char *COM_LoadHunkFile( const char *path );
unsigned char *COM_LoadTempFile( const char *path, int *length );
unsigned char *COM_LoadCacheFile( const char *path, cache_user_t *cache, cache_callback_t callback );
unsigned char *COM_LoadStackFile( const char *path, void *buffer, int size );
unsigned char *COM_LoadFileForMe( const char *path, int *length );
void COM_FreeFile( void *buffer );

void COM_InitFilesystem( void );
void COM_ShutdownFilesystem( void );
void COM_SetGameDirectory( const char *dir );
void COM_ResetGameDirectory( void );
void COM_Path_f( void );
int COM_FindPackedFile( const char *path, int *length, int *sector, int *sectors );
int COM_PackedFileSize( const char *path );

int CD_Init( void );
int CD_FindFile( const char *path, int *length, int *sector, int *sectors );
int CD_TryReadSectors( int sector, int sectors, void *buffer );
void CD_ReadSectors( int sector, int sectors, void *buffer );
unsigned int CD_ReadWord( const unsigned char *p );
int CD_ByteSectors( int length );

void MSG_BeginReading( void );
int MSG_ReadByte( void );
int MSG_ReadChar( void );
int MSG_ReadShort( void );
float MSG_ReadHiresAngle( void );
int MSG_ReadLong( void );
float MSG_ReadFloat( void );
int MSG_ReadString( char *dest, int size );
int MSG_ReadBuf( int size, void *dest );
int MSG_ReadDeltaUsercmd( struct usercmd_s *to, const struct usercmd_s *from );
void MSG_WriteString( sizebuf_t *buf, const char *text );
void MSG_WriteByte( sizebuf_t *buf, int value );
void MSG_WriteShort( sizebuf_t *buf, int value );
void MSG_WriteLong( sizebuf_t *buf, int value );
void MSG_WriteFloat( sizebuf_t *buf, float value );
void MSG_WriteDeltaUsercmd( sizebuf_t *buf, const struct usercmd_s *cmd, const struct usercmd_s *from );
void MSG_StartBitWriting( sizebuf_t *buf );
void MSG_EndBitWriting( sizebuf_t *buf );
void MSG_WriteBits( unsigned int value, int bits );
void MSG_WriteSignedBits( int value, int bits );
void MSG_WriteBitAngle( float value, int bits );
void MSG_WriteBitDeltaUsercmd( const struct usercmd_s *cmd, const struct usercmd_s *from );

void SZ_Alloc( sizebuf_t *buf, int startsize );
void SZ_Clear( sizebuf_t *buf );
void *SZ_GetSpace( sizebuf_t *buf, int length );
void SZ_Write( sizebuf_t *buf, const void *data, int length );

#ifdef __cplusplus
}
#endif

#endif
