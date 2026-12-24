#ifndef HLFILEIO_H
#define HLFILEIO_H

//
// on disk
//
typedef struct dpackfile_s
{
	char    name[56];
	int             filepos, filelen;
} dpackfile_t;

//
// in memory
//

typedef struct
{
	char    filename[MAX_OSPATH];
	int             numfiles;
	dpackfile_t* files;
	int             sector;
} pack_t;

typedef struct searchpath_s
{
	char    filename[MAX_OSPATH];
	char    gamedir[MAX_OSPATH];
	pack_t* pack;          // only one of filename / pack will be used
	int             base;
	struct searchpath_s* next;
} searchpath_t;

extern searchpath_t* com_searchpaths;

extern cache_user_t* loadcache;
extern byte* loadbuf;
extern int             loadsize;

int COM_PackFileNameCompare( const char* path, const char* name );
pack_t* COM_LoadPackFile( const char* packfile );

#endif // HLFILEIO_H
