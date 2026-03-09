#ifndef ZONE_H
#define ZONE_H

typedef struct cache_user_s
{
	void *data;
} cache_user_t;

typedef void (*cache_callback_t)( cache_user_t *cache, int action );

#ifdef __cplusplus
extern "C" {
#endif

extern cache_callback_t cache_alloc_callback;
extern int hunk_size;

void Memory_Init( void *buf, int size );
void *Z_Malloc( int size );
void *Z_TagMalloc( int size, int tag );
void Z_Free( void *ptr );
void *Hunk_Alloc( int size );
void *Hunk_AllocName( int size, const char *name );
void *Hunk_AllocSloppy( int size );
void Hunk_Check( void );
int Hunk_LowMark( void );
void Hunk_FreeToLowMark( int mark );
void *Hunk_HighAllocName( int size, const char *name );
void *Hunk_TempAlloc( int size );
int Hunk_HighMark( void );
void Hunk_FreeToHighMark( int mark );
void *Cache_Check( cache_user_t *cache );
void Cache_Free( cache_user_t *cache );
void *Cache_Alloc( cache_user_t *cache, int size, const char *name );
void Cache_Flush( void );
int Cache_TotalUsed( void );
void Cache_Report( void );

#ifdef __cplusplus
}
#endif

#endif
