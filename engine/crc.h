/* crc.h */
#ifndef CRC_H
#define CRC_H

typedef unsigned int CRC32_t;

typedef struct
{
	unsigned int buf[4];
	unsigned int bits[2];
	unsigned char in[64];
} MD5Context_t;

#ifdef __cplusplus
extern "C" {
#endif

void CRC32_Init( CRC32_t* pulCRC );
CRC32_t CRC32_Final( CRC32_t pulCRC );
void CRC32_ProcessBuffer( CRC32_t* pulCRC, const void* p, int len );
void CRC32_ProcessByte( CRC32_t* pulCRC, unsigned char ch );
int CRC_File( CRC32_t* crcvalue, const char* pszFileName );
unsigned char COM_BlockSequenceCRCByte( const unsigned char* base, int length, int sequence );

void MD5Init( MD5Context_t* context );
void MD5Update( MD5Context_t* context, const unsigned char* buf, unsigned int len );
void MD5Final( unsigned char* digest, MD5Context_t* context );
int MD5_Hash_File( unsigned char digest[16], char* pszFileName, int bUsefopen, int bSeed, unsigned int seed[4] );
char* MD5_Print( unsigned char* hash );

int CRC_MapFile( CRC32_t* crcvalue, const char* pszFileName );

#ifdef __cplusplus
}
#endif

#endif // CRC_H
