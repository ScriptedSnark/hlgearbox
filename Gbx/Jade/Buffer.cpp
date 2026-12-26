#include <stdlib.h>
#include <string.h>
#include "Buffer.h"
#include "Memory.h"

/*
==================
Jade_CompareBuffer
==================
*/
int Jade_CompareBuffer( const void* left, const void* right, unsigned int length )
{
	return memcmp(left, right, length);
}

/*
=============
Jade_FindByte
=============
*/
const void* Jade_FindByte( const void* buffer, int value, unsigned int length )
{
	return memchr(buffer, value, length);
}

/*
================
Jade_CloneBuffer
================
*/
void* Jade_CloneBuffer( const void* buffer, unsigned int length )
{
	return Jade_CopyBuffer(malloc(length), buffer, length);
}

/*
===============
Jade_CopyBuffer
===============
*/
void* Jade_CopyBuffer( void* dest, const void* source, unsigned int length )
{
	return memcpy(dest, source, length);
}

/*
===============
Jade_MoveBuffer
===============
*/
void* Jade_MoveBuffer( void* dest, const void* source, unsigned int length )
{
	return memmove(dest, source, length);
}

/*
==============
Jade_SetBuffer
==============
*/
void* Jade_SetBuffer( void* buffer, char value, unsigned int length )
{
	return memset(buffer, value, length);
}
