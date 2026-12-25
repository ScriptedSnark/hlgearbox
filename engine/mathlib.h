// mathlib.h
#ifndef MATHLIB_H
#define MATHLIB_H

#include "model.h"

typedef float vec_t;

typedef int fixed16_t;

#ifndef M_PI
#define M_PI		3.14159265358979323846	// matches value in gcc v2 math.h
#endif

#define ROLL	2
#define PITCH	0
#define YAW		1

#ifndef DotProduct
#define DotProduct(x,y) ((x)[0]*(y)[0]+(x)[1]*(y)[1]+(x)[2]*(y)[2])
#endif

#define VectorSubtract(a,b,c) {(c)[0]=(a)[0]-(b)[0];(c)[1]=(a)[1]-(b)[1];(c)[2]=(a)[2]-(b)[2];}
#define VectorAdd(a,b,c) {(c)[0]=(a)[0]+(b)[0];(c)[1]=(a)[1]+(b)[1];(c)[2]=(a)[2]+(b)[2];}
#define VectorCopy(a,b) {(b)[0]=(a)[0];(b)[1]=(a)[1];(b)[2]=(a)[2];}
#define VectorClear(a) {(a)[0]=0;(a)[1]=0;(a)[2]=0;}

#ifdef __cplusplus
extern "C" {
#endif

extern float vec3_origin[3];
extern int nanmask;

#define	IS_NAN(x) (((*(int*)&x)&nanmask)==nanmask)

vec_t _DotProduct( vec_t* v1, vec_t* v2 );
void _VectorSubtract( vec_t* veca, vec_t* vecb, vec_t* out );
void _VectorAdd( vec_t* veca, vec_t* vecb, vec_t* out );
void _VectorCopy( vec_t* in, vec_t* out );

void VectorMA( const vec_t* veca, float scale, const vec_t* vecb, vec_t* vecc );

int VectorCompare( const vec_t* v1, const vec_t* v2 );
float Length( const vec_t* v );
void CrossProduct( const vec_t* v1, const vec_t* v2, vec_t* cross );
float VectorNormalize( vec_t* v );		// returns vector length
void VectorInverse( vec_t* v );
void VectorScale( const vec_t* in, vec_t scale, vec_t* out );
int Q_log2( int val );

void AngleVectors( const vec_t* angles, vec_t* forward, vec_t* right, vec_t* up );
void AngleVectorsTranspose( const vec_t* angles, vec_t* forward, vec_t* right, vec_t* up );
void AngleMatrix( const vec_t* angles, float(*matrix)[4] );
void AngleIMatrix( const vec_t* angles, float(*matrix)[4] );
void R_ConcatTransforms( float in1[3][4], float in2[3][4], float out[3][4] );

void VectorTransform( const vec_t* in1, float in2[3][4], vec_t* out );

void VectorMatrix( vec_t* forward, vec_t* right, vec_t* up );
void VectorAngles( const vec_t* forward, vec_t* angles );

void FloorDivMod( float numer, float denom, int* quotient,
		int* rem );
fixed16_t Invert24To16( fixed16_t val );
int GreatestCommonDivisor( int i1, int i2 );

void BOPS_Error( void );
int BoxOnPlaneSide( const vec_t* emins, const vec_t* emaxs, const mplane_t* p );

// 65536 / 360 rounded up
#define ANGLE_TO_SHORT	182.04445f

float	anglemod( float a );

#ifdef __cplusplus
}
#endif

#define BOX_ON_PLANE_SIDE(emins, emaxs, p)	\
	(((p)->type < 3)?						\
	(										\
		((p)->dist <= (emins)[(p)->type])?	\
			1								\
		:									\
		(									\
			((p)->dist >= (emaxs)[(p)->type])?\
				2							\
			:								\
				3							\
		)									\
	)										\
	:										\
		BoxOnPlaneSide( (emins), (emaxs), (p)))

#endif // MATHLIB_H
