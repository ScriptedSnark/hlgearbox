#ifndef GBX_ZUTIL_H
#define GBX_ZUTIL_H

#include <zlib.h>

#ifdef __cplusplus
extern "C" {
#endif

voidpf GbxZAlloc( voidpf opaque, uInt items, uInt size );
void GbxZFree( voidpf opaque, voidpf address );

#ifdef __cplusplus
}
#endif

#endif
