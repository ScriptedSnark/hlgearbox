#include <stdlib.h>
#include "Zutil.h"

voidpf GbxZAlloc( voidpf opaque, uInt items, uInt size )
{
	return calloc( items, size );
}

void GbxZFree( voidpf opaque, voidpf address )
{
	free( address );
}
