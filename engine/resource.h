#ifndef RESOURCE_H
#define RESOURCE_H

#define MAX_QPATH 64    // Must match value in quakedefs.h

typedef enum
{
	t_sound,
	t_skin,
	t_model,
	t_decal,
	t_generic
} resourcetype_t;

#define RES_FATALIFMISSING (1<<0)   // Disconnect if we can't get this file.
#define RES_WASMISSING     (1<<1)   // Do we have the file locally, did we get it ok?
#define RES_CUSTOM         (1<<2)   // Is this resource one that corresponds to another player's customization
								    //  or is it a server startup resource.

typedef struct resource_s
{
	char              szFileName[MAX_QPATH]; // File name to download/precache.
	unsigned char     type;                // t_sound, t_skin, t_model, t_decal
	unsigned char     ucFlags;
	int               nIndex;              // For t_decals

	struct resource_s *pNext;              // Next in chain.
	struct resource_s *pPrev;
} resource_t;

#endif
