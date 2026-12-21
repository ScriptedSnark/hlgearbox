// r_trans.h
#ifndef R_TRANS_H
#define R_TRANS_H

#ifdef __cplusplus
extern "C" {
#endif

extern int numTransObjs[MAX_LOCAL_CLIENTS];

void R_AllocObjects( int nMax, int localClient );
void R_DestroyObjects( int localClient );
float GlowBlend( cl_entity_t* pEntity );
void RotatedBBox( float* mins, float* maxs, float* angles, float* tmins, float* tmaxs );

void AddTEntity( cl_entity_t* pEnt, int localClient );
void AppendTEntity( cl_entity_t* pEnt, int localClient );
void R_DrawTEntitiesOnList( int localClient );
void R_DrawTSpritesOnList( int localClient );
void R_DrawTStudioOnList( int localClient );

#ifdef __cplusplus
}
#endif

#endif // R_TRANS_H
