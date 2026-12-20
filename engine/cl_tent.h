// cl_tent.h
#ifndef CL_TENT_H
#define CL_TENT_H

#define MAX_TEMP_ENTITIES 350

#define FTENT_NONE				0x00000000
#define FTENT_SINEWAVE			0x00000001
#define FTENT_GRAVITY			0x00000002
#define FTENT_ROTATE			0x00000004
#define FTENT_SLOWGRAVITY		0x00000008
#define FTENT_SMOKETRAIL		0x00000010
#define FTENT_COLLIDEWORLD		0x00000020
#define FTENT_FLICKER			0x00000040
#define FTENT_FADEOUT			0x00000080
#define FTENT_SPRANIMATE		0x00000100
#define FTENT_HITSOUND			0x00000200
#define FTENT_SPIRAL			0x00000400
#define FTENT_SPRCYCLE			0x00000800
#define FTENT_COLLIDEALL		0x00001000	// will collide with world and slideboxes
#define FTENT_PERSIST			0x00002000	// tent is not removed when unable to draw
#define FTENT_COLLIDEKILL		0x00004000	// tent is removed upon collision with anything
#define FTENT_PLYRATTACHMENT	0x00008000	// tent is attached to a player (owner)
#define FTENT_SPRANIMATELOOP	0x00010000	// animating sprite doesn't die when last frame is displayed
#define FTENT_GIB				0x00020000

typedef struct tempent_s
{
	int flags;
	float die;
	float frameMax;
	float x, y, z;
	float fadeSpeed;
	float bounceFactor;
	int hitSound;
	struct tempent_s* next;
	int priority;				// 0 = low, 1 = high
	short clientIndex;			// if attached, this is the index of the client to stick to
	float tentOffset[3];		// if attached, client origin + tentOffset = tent origin
	cl_entity_t entity;
} TEMPENTITY;

extern cvar_t egon_amplitude;

#define ENT_BASELINE(ent) ((entity_state_t*)(ent)->baseline)
#define CL_ENTITY(num, localClient) (&((cl_entity_t*)cl_entities[localClient])[num])

struct sfx_s;

#ifdef __cplusplus
extern "C" {
#endif

extern cvar_t tracerSpeed, tracerOffset, tracerLength;
extern cvar_t tracerRed, tracerGreen, tracerBlue, tracerAlpha;
extern model_t* cl_sprite_white, *  cl_sprite_dot, *  cl_sprite_lightning, *  cl_sprite_glow;
extern model_t* cl_sprite_muzzleflash[3], *  cl_sprite_ricochet, *  cl_sprite_shell;

model_t* CL_TentModel( char* name );
void CL_InitTEnts( int localClient );
void CL_TempEntInit( int localClient );
TEMPENTITY* CL_TempEntAlloc( const float* org, model_t* model, int localClient );
TEMPENTITY* CL_TempEntAllocHigh( const float* org, model_t* model, int localClient );
int CL_AddVisibleEntity( cl_entity_t* pEntity, int localClient );
void CL_TempEntUpdate( int localClient );
void CL_ParseTEnt( int localClient );

int CL_FxBlend( cl_entity_t* ent );
void CL_FxTransform( cl_entity_t* ent, float* transform );
void R_GetSpriteAxes( cl_entity_t* pEntity, int type, float* forward, float* right, float* up );
void R_SpriteColor( colorVec* pColor, cl_entity_t* pEntity, int alpha );
float* R_GetAttachmentPoint( int entity, int attachment, int localClient );

void R_RicochetSound( float* pos, int localClient );
void R_RicochetSprite( float* pos, model_t* pmodel, float duration, float scale, int localClient );
void R_RocketFlare( const float* pos, int localClient );
void R_MuzzleFlash( float* pos1, int type, int localClient );
void R_SparkEffect( float* pos, int count, int velocityMin, int velocityMax, int localClient );
TEMPENTITY* R_TempModel( float* pos, float* dir, float* angles, float life, int modelIndex, int soundtype, int localClient );
TEMPENTITY* R_TempSprite( float* pos, float* dir, float scale, int modelIndex, int rendermode, int renderfx, float a, float life, int flags, int localClient );
TEMPENTITY* R_DefaultSprite( float* pos, int spriteIndex, float framerate, int localClient );
void R_AttachTentToPlayer( int client, int modelIndex, float zoffset, float life, int localClient );
void R_KillAttachedTents( int client, int localClient );

#ifdef __cplusplus
}
#endif

#endif // CL_TENT_H
