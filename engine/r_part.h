// r_part.h
#ifndef R_PART_H
#define R_PART_H

#include "beamdef.h"

typedef enum {
	pt_static,
	pt_grav,
	pt_slowgrav,
	pt_fire,
	pt_explode,
	pt_explode2,
	pt_blob,
	pt_blob2,
	pt_vox_slowgrav,
	pt_vox_grav
} ptype_t;

// !!! if this is changed, it must be changed in d_ifacea.h too !!!
typedef struct particle_s
{
// driver-usable fields
	float		org[3];
	short		color;
	short		packedColor;
// drivers never touch the following fields
	struct particle_s	*next;
	float		vel[3];
	float		ramp;
	float		die;
	ptype_t		type;
} particle_t;

#ifdef __cplusplus
extern "C" {
#endif

void R_ToggleParticles_f( void );
void R_ReadPointFile_f( void );
void R_DarkFieldParticles( cl_entity_t* ent, int localClient );
void R_EntityParticles( cl_entity_t* ent, int localClient );
void R_ParseParticleEffect( int localClient );
void R_ParticleExplosion( float* org, int localClient );
void R_ParticleExplosion2( float* org, int colorStart, int colorLength, int localClient );
void R_BlobExplosion( float* org, int localClient );
particle_t* R_TracerParticles( float* org, float* vel, float life, int localClient );
particle_t* R_UserTracerParticle( float* org, float* vel, float life, int colorIndex, float length, int localClient );
void R_BulletImpactParticles( float* pos, int localClient );
void R_RunParticleEffect( float* org, float* dir, int color, int count, int localClient );
void R_FlickerParticles( float* org, int localClient );
void R_SparkStreaks( float* pos, int count, int velocityMin, int velocityMax, int localClient );
void R_StreakSplash( float* pos, float* dir, int color, int count, float speed, int velocityMin, int velocityMax, int localClient );
void R_ParticleBurst( float* pos, int size, int color, float life, int localClient );
void R_LavaSplash( float* org, int localClient );
void R_LargeFunnel( float* org, int reverse, int localClient );
void R_ExtremeFunnel( float* org, int reverse, int count, float* angles, int localClient );
void R_TeleportSplash( float* org, int localClient );
void R_ShowLine( float* start, float* end, int localClient );
void R_BloodStream( float* org, float* dir, int pcolor, int speed, int localClient );
void R_Blood( float* org, float* dir, int pcolor, int speed, int localClient );
void R_RocketTrail( const float* start, const float* end, int type, int localClient );
void R_DrawParticles( int localClient );
void R_BeamSetup( BEAM* pbeam, float* start, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int localClient );
BEAM* R_BeamLightning( float* start, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int localClient );
BEAM* R_BeamEnts( int startEnt, int endEnt, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient );
BEAM* R_BeamEntPoint( int startEnt, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient );
BEAM* R_BeamPoints( float* start, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient );
BEAM* R_BeamCirclePoints( int type, float* start, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient );
BEAM* R_BeamFollow( int startEnt, int modelIndex, float life, float width, float r, float g, float b, float brightness, int localClient );
BEAM* R_BeamRing( int startEnt, int endEnt, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient );
void R_KillDeadBeams( int deadEntity, int localClient );
void R_BeamKill( int deadEntity, int localClient );
void R_Implosion( float* end, float radius, int count, float life, int localClient );
void ParticleBox( float* mins, float* maxs, int localClient );
void R_BeamDrawList( int localClient );

#ifdef __cplusplus
}
#endif

#endif // R_PART_H
