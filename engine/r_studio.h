// r_studio.h
#ifndef R_STUDIO_H
#define R_STUDIO_H

#include "model.h"

struct edict_s;
struct cl_entity_s;
struct player_state_s;

// Additional studio flags for client-side models
#define STUDIO_DYNAMIC_LIGHT		0x100	// force to use ambient shading
#define STUDIO_TRACE_HITBOX			0x0200	// always use hitbox trace instead of bbox
#define STUDIO_FORCE_SKYLIGHT		0x400	// always grab lightvalues from the sky settings (even if sky is invisible)

#define STUDIO_RENDER 1
#define STUDIO_EVENTS 2

typedef struct auxvert_s
{
	float fv[4] __attribute__((aligned(16)));	// x, y, z, w
} auxvert_t;

typedef struct alight_s
{
	int			ambientlight;	// clip at 128
	int			shadelight;		// clip at 192 - ambientlight
	float		color[3];
	float* plightvec;
} alight_t;

#ifdef __cplusplus
extern "C" {
#endif

extern int r_dointerp;
extern int r_amodels_drawn;

void	AnimationAutomove( const struct edict_s* pEdict, float flTime );
void	GetBonePosition( const struct edict_s* pEdict, int iBone, float* rgflOrigin, float* rgflAngles );
void	GetAttachment( const struct edict_s* pEdict, int iAttachment, float* rgflOrigin, float* rgflAngles );

void	R_InitStudioCache( void );
void	R_FlushStudioCache( void );
hull_t* R_StudioHull( model_t* pModel, float frame, int sequence, const float* angles, const float* origin, const float* size, const unsigned char* pcontroller, const unsigned char* pblending, int* pNumHulls );
hull_t* SV_HullForStudioModel( const struct edict_s* pEdict, const float* mins, const float* maxs, float* offset, int* pNumHulls );
int		SV_HitgroupForStudioHull( int index );
void	SV_StudioSetupBones( model_t* pModel, float frame, int sequence, const float* angles, const float* origin, const unsigned char* pcontroller, const unsigned char* pblending, int iBone );

int		R_StudioBodyVariations( model_t* model );

int		R_StudioDrawModel( int flags, int localClient, int checkbbox );
int		R_StudioDrawPlayer( int flags, struct player_state_s* pplayer, int localClient );
void	R_StudioDynamicLight( struct cl_entity_s* ent, alight_t* plight, int localClient );
void	R_StudioEntityLight( alight_t* plight, int localClient );
void	R_StudioCalcAttachments( void );
void	R_StudioClientEvents( int localClient );
void	R_StudioRenderModel( void );
void	R_StudioRenderFinal( void );
void	R_StudioDrawPoints( void );
void	R_StudioLighting( float* lv, int bone, int flags, float* normal );

#ifdef __cplusplus
}
#endif

#endif // R_STUDIO_H
