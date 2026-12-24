#include <stdlib.h>
#include "Zutil.h"

/*
============
GbxZAlloc
============
*/
voidpf GbxZAlloc( voidpf opaque, uInt items, uInt size )
{
	return calloc(items, size);
}

/*
============
GbxZFree
============
*/
void GbxZFree( voidpf opaque, voidpf address )
{
	free(address);
}
