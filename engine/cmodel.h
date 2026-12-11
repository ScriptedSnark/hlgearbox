// cmodel.h
#ifndef CMODEL_H
#define CMODEL_H

#include "model.h"

#define MAX_MAP_LEAFS 8192

#ifdef __cplusplus
extern "C" {
#endif

extern unsigned char* gPAS;
extern unsigned char* gPVS;

extern int gPVSRowBytes;
extern unsigned char mod_novis[MAX_MAP_LEAFS / 8];

void	CM_Init( void );
unsigned char*	Mod_DecompressVis( const unsigned char* in, const model_t* model );
unsigned char*	Mod_LeafPVS( const mleaf_t* leaf, const model_t* model );

void	CM_DecompressPVS( const unsigned char* in, unsigned char* decompressed, int byteCount );

unsigned char*	CM_LeafPVS( int leafnum );
unsigned char*	CM_LeafPAS( int leafnum );
void	CM_FreePAS( void );
void	CM_CalcPAS( const model_t* pModel );

int		CM_HeadnodeVisible( const mnode_t* node, const unsigned char* visbits );

#ifdef __cplusplus
}
#endif

#endif // CMODEL_H
