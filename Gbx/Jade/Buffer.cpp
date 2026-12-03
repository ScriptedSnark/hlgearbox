#include <stdlib.h>
#include <string.h>
#include "Buffer.h"

int Jade_CompareBuffer( const void *left, const void *right, unsigned int length )
{
	return memcmp( left, right, length );
}

const void *Jade_FindByte( const void *buffer, int value, unsigned int length )
{
	return memchr( buffer, value, length );
}

void *Jade_CloneBuffer( const void *buffer, unsigned int length )
{
	return Jade_CopyBuffer( malloc(length), buffer, length );
}

void *Jade_CopyBuffer( void *dest, const void *source, unsigned int length )
{
	return memcpy( dest, source, length );
}

void *Jade_MoveBuffer( void *dest, const void *source, unsigned int length )
{
	return memmove( dest, source, length );
}

void *Jade_SetBuffer( void *buffer, char value, unsigned int length )
{
	return memset( buffer, value, length );
}
