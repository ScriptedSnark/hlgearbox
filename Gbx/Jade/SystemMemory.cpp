#include "Memory.h"

#undef malloc
#undef memalign
#undef calloc
#undef realloc
#undef free

unsigned char g_fSystemMemoryInitialized;

/*
=====================
Jade_InitSystemMemory
=====================
*/
void Jade_InitSystemMemory( void )
{
	if (g_fSystemMemoryInitialized)
		Jade_ShutdownSystemMemory();

	g_fSystemMemoryInitialized = 1;
}

/*
=========================
Jade_ShutdownSystemMemory
=========================
*/
void Jade_ShutdownSystemMemory( void )
{
	if (g_fSystemMemoryInitialized)
		g_fSystemMemoryInitialized = 0;
}

/*
=================
Jade_SystemMalloc
=================
*/
void* Jade_SystemMalloc( int size )
{
	if (!g_fSystemMemoryInitialized)
		Jade_InitSystemMemory();

	return malloc(size);
}

/*
===============
Jade_SystemFree
===============
*/
void Jade_SystemFree( void* buffer )
{
	if (g_fSystemMemoryInitialized)
		free(buffer);
}
