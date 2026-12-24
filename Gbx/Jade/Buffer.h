#ifndef JADE_BUFFER_H
#define JADE_BUFFER_H

int Jade_CompareBuffer( const void* left, const void* right, unsigned int length );
const void* Jade_FindByte( const void* buffer, int value, unsigned int length );
void* Jade_CloneBuffer( const void* buffer, unsigned int length );
void* Jade_CopyBuffer( void* dest, const void* source, unsigned int length );
void* Jade_MoveBuffer( void* dest, const void* source, unsigned int length );
void* Jade_SetBuffer( void* buffer, char value, unsigned int length );

#endif
