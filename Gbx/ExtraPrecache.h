#ifndef EXTRAPRECACHE_H
#define EXTRAPRECACHE_H

#ifdef __cplusplus
extern "C" {
#endif

void ExtraPrecache_Init( void );
void ExtraPrecache_PrecacheModels( const char *pszMapName );
void ExtraPrecache_Shutdown( void );

#ifdef __cplusplus
}
#endif

#endif
