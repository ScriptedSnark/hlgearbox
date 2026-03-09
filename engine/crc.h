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

void CRC32_Init( CRC32_t *crc );
CRC32_t CRC32_Final( CRC32_t crc );
void CRC32_ProcessBuffer( CRC32_t *crc, const void *buffer, int length );
int CRC_File( CRC32_t *crc, const char *filename );
unsigned char COM_BlockSequenceCRCByte( const unsigned char *data, int length, int sequence );
void MD5Init( MD5Context_t *context );
void MD5Update( MD5Context_t *context, const unsigned char *data, unsigned int length );
void MD5Final( unsigned char *digest, MD5Context_t *context );
char *MD5_Print( unsigned char *digest );

#ifdef __cplusplus
}
#endif

#endif
