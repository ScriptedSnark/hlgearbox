#ifndef STREAMZIP_H
#define STREAMZIP_H

#define STREAMZIP_HEAP 0
#define STREAMZIP_HUNK 1
#define STREAMZIP_FIXED 2

#ifdef __cplusplus
extern "C" {
#endif

void StreamZip_Init( void );
void *StreamZip_LoadFile( const char *path, int *outLength, int mode, void *buffer );
void *StreamZip_LoadSectors( int sector, int sectors, int mode, int compressedLength, int *outLength, void *buffer );

#ifdef __cplusplus
}
#endif

#endif
