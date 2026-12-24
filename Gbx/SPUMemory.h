#ifndef SPUMEMORY_H
#define SPUMEMORY_H

struct SPUMemoryTrack;

struct SPUMemoryAddress
{
	unsigned int iAddress;
	SPUMemoryTrack* pTrack;
};

void SPUMemory_Init( void );
SPUMemoryAddress SPUMemory_Alloc( unsigned int iSize );
void SPUMemory_Free( SPUMemoryAddress* pAddress );

#endif
