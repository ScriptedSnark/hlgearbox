// r_part.c

#include <math.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "Progs.h"
#include "client.h"
#include "cl_tent.h"
#include "cmd.h"
#include "common.h"
#include "console.h"
#include "customentity.h"
#include "cvar.h"
#include "gl_tex.h"
#include "mathlib.h"
#include "pr_cmds.h"
#include "render.h"
#include "r_part.h"
#include "r_triangle.h"
#include "server.h"
#include "zone.h"
#include <GL/gl.h>
#if !HLGBX_PS2GL
#include "../Gbx/OpenGL.h"
#endif

#define MAX_BEAMS				128		// Max simultaneous beams
#define MAX_PARTICLES			2048	// default max # of particles at one
										//  time
#define ABSOLUTE_MIN_PARTICLES	512		// no fewer than this no matter what's
										//  on the command line

#define MAX_BATCH_VERTS			72

// particle ramps
int		ramp1[8] = { 0x6F, 0x6D, 0x6B, 0x69, 0x67, 0x65, 0x63, 0x61 };
int		ramp2[8] = { 0x6F, 0x6E, 0x6D, 0x6C, 0x6B, 0x6A, 0x68, 0x66 };
int		ramp3[8] = { 0x6D, 0x6B, 6, 5, 4, 3, 0, 0 };

// spark ramps
int		gSparkRamp[9] = { 0xFE, 0xFD, 0xFC, 0x6F, 0x6E, 0x6D, 0x6C, 0x67, 0x60 };

color24 gTracerColors[] =
{
	{ 255, 255, 255 },		// White
	{ 255, 0, 0 },			// Red
	{ 0, 255, 0 },			// Green
	{ 0, 0, 255 },			// Blue
	{ 0, 0, 0 },			// Tracer default, filled in from cvars, etc.
	{ 255, 167, 17 },		// Yellow-orange sparks
	{ 255, 130, 90 },		// Yellowish streaks (garg)
	{ 55, 60, 144 },		// Blue egon streak
	{ 255, 130, 90 },		// More Yellowish streaks (garg)
	{ 255, 140, 90 },		// More Yellowish streaks (garg)
	{ 200, 130, 90 },		// More red streaks (garg)
	{ 255, 120, 70 },		// Darker red streaks (garg)
	{ 1, 0, 0 },			// Black
};

particle_t* active_particles, * free_particles, * gpActiveTracers;

particle_t* particles;
int			r_numparticles;
int			r_drawparticles = 1;

BEAM* gBeams[MAX_LOCAL_CLIENTS], * gpFreeBeams[MAX_LOCAL_CLIENTS], * gpActiveBeams[MAX_LOCAL_CLIENTS];

extern unsigned short* host_basepal;

void VectorMatrix( float* forward, float* right, float* up );
mnode_t* PVSNode( mnode_t* node, const float* emins, const float* emaxs, int localClient );

// Forward declarations
void R_TracerDraw( int localClient );
void R_BeamDraw( BEAM* pbeam, float frametime, int localClient );
void R_BeamDrawList( int localClient );
int R_BeamCull( float* start, float* end, int pvsOnly, int localClient );


/*
============
R_BeamInit
============
*/
void R_BeamInit( void )
{
	int i;

	for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
		gBeams[i] = (BEAM*)Hunk_AllocName(sizeof(BEAM) * MAX_BEAMS, "BeamList");
}

/*
============
R_BeamClear
============
*/
void R_BeamClear( int localClient )
{
	int i;
	BEAM* pbeams;

	pbeams = gBeams[localClient];

	gpFreeBeams[localClient] = &pbeams[0];
	gpActiveBeams[localClient] = NULL;

	memset(pbeams, 0, sizeof(BEAM) * MAX_BEAMS);

	for (i = 0; i < MAX_BEAMS - 1; i++)
	{
		pbeams[i].next = &pbeams[i + 1];
	}

	pbeams[MAX_BEAMS - 1].next = NULL;
}

/*
===============
R_ToggleParticles_f
===============
*/
void R_ToggleParticles_f( void )
{
	r_drawparticles = !r_drawparticles;
	Con_Printf("drawparticles [%s]\n", r_drawparticles ? "ON" : "OFF");
}

/*
===============
R_InitParticles
===============
*/
void R_InitParticles( void )
{
	int		i;

	i = COM_CheckParm("-particles");
	if (i && i + 1 < com_argc)
	{
		r_numparticles = Q_atoi(com_argv[i + 1]);
		if (r_numparticles < ABSOLUTE_MIN_PARTICLES)
			r_numparticles = ABSOLUTE_MIN_PARTICLES;
	}
	else
	{
		r_numparticles = MAX_PARTICLES;
	}

	particles = (particle_t*)Hunk_AllocName(r_numparticles * sizeof(particle_t), "particles");

	R_BeamInit();

	Cmd_AddCommand("drawparticles", R_ToggleParticles_f);
}

/*
====================
R_DarkFieldParticles
====================
*/
void R_DarkFieldParticles( cl_entity_t* ent, int localClient )
{
	int			i, j, k;
	particle_t* p;
	float		vel;
	vec3_t		dir;
	vec3_t		org;

	org[0] = ent->origin[0];
	org[1] = ent->origin[1];
	org[2] = ent->origin[2];
	for (i = -16; i < 16; i += 8)
	{
		for (j = -16; j < 16; j += 8)
		{
			for (k = 0; k < 32; k += 8)
			{
				if (!free_particles)
					return;
				p = free_particles;
				free_particles = p->next;
				p->next = active_particles;
				active_particles = p;

				p->die = cl[localClient].time + RandomFloat(0.2f, 0.34f);
				p->color = RandomLong(150, 155);
				p->packedColor = 0;
				p->type = pt_slowgrav;

				dir[0] = j * 8;
				dir[1] = i * 8;
				dir[2] = k * 8;

				p->org[0] = org[0] + i + RandomLong(0, 3);
				p->org[1] = org[1] + j + RandomLong(0, 3);
				p->org[2] = org[2] + k + RandomLong(0, 3);

				VectorNormalize(dir);
				vel = RandomFloat(50.0f, 113.0f);
				VectorScale(dir, vel, p->vel);
			}
		}
	}
}


/*
===============
R_EntityParticles
===============
*/

#define NUMVERTEXNORMALS	162

float	r_avertexnormals[NUMVERTEXNORMALS][3] =
{
#include "anorms.h"
};
vec3_t	avelocities[NUMVERTEXNORMALS];
float	beamlength = 16;

void R_EntityParticles( cl_entity_t* ent, int localClient )
{
	int			i;
	particle_t* p;
	float		angle;
	float		sp, sy, cp, cy;
	vec3_t		forward;
	float		dist;

	dist = 64;

	if (!avelocities[0][0])
	{
		for (i = 0; i < NUMVERTEXNORMALS * 3; i++)
			avelocities[i / 3][i % 3] = RandomFloat(0, 2.55f);
	}

	for (i = 0; i < NUMVERTEXNORMALS; i++)
	{
		angle = cl[localClient].time * avelocities[i][0];
		sy = sinf(angle);
		cy = cosf(angle);
		angle = cl[localClient].time * avelocities[i][1];
		sp = sinf(angle);
		cp = cosf(angle);

		forward[0] = cp * cy;
		forward[1] = cp * sy;
		forward[2] = -sp;

		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		p->die = cl[localClient].time + 0.01f;
		p->color = 111;
		p->packedColor = 0;
		p->type = pt_explode;

		p->org[0] = ent->origin[0] + r_avertexnormals[i][0] * dist + forward[0] * beamlength;
		p->org[1] = ent->origin[1] + r_avertexnormals[i][1] * dist + forward[1] * beamlength;
		p->org[2] = ent->origin[2] + r_avertexnormals[i][2] * dist + forward[2] * beamlength;
	}
}

/*
===============
R_ClearParticles
===============
*/
void R_ClearParticles( int localClient )
{
	int		i;

	free_particles = &particles[0];
	active_particles = NULL;

	gpActiveTracers = NULL;

	for (i = 0; i < r_numparticles - 1; i++)
		particles[i].next = &particles[i + 1];
	particles[r_numparticles - 1].next = NULL;

	R_BeamClear(localClient);
}

/*
===============
R_FreeDeadParticles

Free dead particles
===============
*/
void R_FreeDeadParticles( particle_t** ppparticles, int localClient )
{
	particle_t* kill;
	particle_t* p;

	// kill all the ones hanging direcly off the base pointer
	for (;;)
	{
		kill = *ppparticles;
		if (kill && kill->die < cl[localClient].time)
		{
			*ppparticles = kill->next;
			kill->next = free_particles;
			free_particles = kill;
			continue;
		}
		break;
	}

	// kill off all the others
	for (p = *ppparticles; p; p = p->next)
	{
		for (;;)
		{
			kill = p->next;
			if (kill && kill->die < cl[localClient].time)
			{
				p->next = kill->next;
				kill->next = free_particles;
				free_particles = kill;
				continue;
			}
			break;
		}
	}
}

/*
===============
R_ReadPointFile_f
===============
*/
void R_ReadPointFile_f( void )
{
}

/*
===============
R_ParseParticleEffect

Parse an effect out of the server message
===============
*/
void R_ParseParticleEffect( int localClient )
{
	vec3_t		org, dir;
	int			i, count, msgcount, color;

	for (i = 0; i < 3; i++)
		org[i] = MSG_ReadCoord();
	for (i = 0; i < 3; i++)
		dir[i] = MSG_ReadChar() * (1.0f / 16);
	msgcount = MSG_ReadByte();
	color = MSG_ReadByte();

	if (msgcount == 255)
		count = 1024;
	else
		count = msgcount;

	R_RunParticleEffect(org, dir, color, count, localClient);
}

/*
===============
R_ParticleExplosion

===============
*/
void R_ParticleExplosion( float* org, int localClient )
{
	int			i, j;
	particle_t* p;

	for (i = 0; i < 1024; i++)
	{
		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		p->die = cl[localClient].time + 5.0f;
		p->color = ramp1[0];
		p->ramp = RandomLong(0, 3);
		p->packedColor = 0;

		if (i & 1)
		{
			p->type = pt_explode;

			while (1)
			{
				for (j = 0; j < 3; j++)
				{
					p->vel[j] = RandomFloat(-512, 512);
				}

				if (DotProduct(p->vel, p->vel) <= 262144.0f)
					break;
			}

			for (j = 0; j < 3; j++)
			{
				p->org[j] = org[j] + p->vel[j] * 0.25f;
			}
		}
		else
		{
			p->type = pt_explode2;

			while (1)
			{
				for (j = 0; j < 3; j++)
				{
					p->vel[j] = RandomFloat(-512, 512);
				}

				if (DotProduct(p->vel, p->vel) <= 262144.0f)
					break;
			}

			for (j = 0; j < 3; j++)
			{
				p->org[j] = org[j] + p->vel[j] * 0.25f;
			}
		}
	}
}

/*
===============
R_ParticleExplosion2

===============
*/
void R_ParticleExplosion2( float* org, int colorStart, int colorLength, int localClient )
{
	int			i, j;
	particle_t* p;
	int			colorMod = 0;

	for (i = 0; i < 512; i++)
	{
		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		p->die = cl[localClient].time + 0.3f;
		p->color = colorStart + (colorMod % colorLength);
		p->packedColor = 0;

		colorMod++;

		p->type = pt_blob;

		for (j = 0; j < 3; j++)
		{
			p->org[j] = org[j] + RandomFloat(-16, 16);
			p->vel[j] = RandomFloat(-256, 256);
		}
	}
}

/*
===============
R_BlobExplosion

===============
*/
void R_BlobExplosion( float* org, int localClient )
{
	int			i, j;
	particle_t* p;

	for (i = 0; i < 1024; i++)
	{
		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		p->die = cl[localClient].time + RandomFloat(1, 1.4f);

		if (i & 1)
		{
			p->type = pt_blob;
			p->color = RandomLong(66, 71);
			p->packedColor = 0;

			for (j = 0; j < 3; j++)
			{
				p->org[j] = org[j] + RandomFloat(-16, 16);
				p->vel[j] = RandomFloat(-256, 256);
			}
		}
		else
		{
			p->type = pt_blob2;
			p->color = RandomLong(150, 155);
			p->packedColor = 0;

			for (j = 0; j < 3; j++)
			{
				p->org[j] = org[j] + RandomFloat(-16, 16);
				p->vel[j] = RandomFloat(-256, 256);
			}
		}
	}
}

/*
===============
R_TracerParticles
===============
*/
particle_t* R_TracerParticles( float* org, float* vel, float life, int localClient )
{
	int		i;
	particle_t* p;

	if (!free_particles)
		return NULL;

	p = free_particles;
	free_particles = p->next;
	p->next = gpActiveTracers;
	gpActiveTracers = p;

	p->type = pt_static;
	p->color = 4;
	p->packedColor = 255;
	p->die = cl[localClient].time + life;

	p->ramp = tracerLength.value;

	for (i = 0; i < 3; i++)
	{
		p->org[i] = org[i];
		p->vel[i] = vel[i];
	}

	return p;
}

/*
===============
R_UserTracerParticle
===============
*/
particle_t* R_UserTracerParticle( float* org, float* vel, float life, int colorIndex, float length, int localClient )
{
	int		i;
	particle_t* p;

	if (colorIndex < 0)
	{
		Con_Printf("UserTracer with color < 0\n");
		return NULL;
	}

	if (colorIndex >= sizeof(gTracerColors) / sizeof(gTracerColors[0]))
	{
		Con_Printf("UserTracer with color > %d\n", (int)(sizeof(gTracerColors) / sizeof(gTracerColors[0])) - 1);
		return NULL;
	}

	if (!free_particles)
		return NULL;

	p = free_particles;
	free_particles = p->next;
	p->next = gpActiveTracers;
	gpActiveTracers = p;

	p->type = pt_static;
	p->color = colorIndex;
	p->packedColor = 255;
	p->die = cl[localClient].time + life;

	p->ramp = length;

	for (i = 0; i < 3; i++)
	{
		p->org[i] = org[i];
		p->vel[i] = vel[i];
	}

	return p;
}

/*
===============
R_BulletImpactParticles

===============
*/
void R_BulletImpactParticles( float* pos, int localClient )
{
	int			i, quantity;
	float		dist;
	particle_t* p;
	vec3_t		dir;

	VectorSubtract(pos, r_origin, dir);

	dist = Length(dir);
	if (dist > 1000.0f)
		dist = 1000.0f;

	quantity = (1000.0f - dist) / 100.0f;
	if (quantity == 0)
		quantity = 1;

	R_SparkStreaks(pos, 2, -200, 200, localClient);

	for (i = 0; i < (quantity * 4); i++)
	{
		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		VectorCopy(pos, p->org);

		p->vel[0] = RandomFloat(-1.0f, 1.0f);
		p->vel[1] = RandomFloat(-1.0f, 1.0f);
		p->vel[2] = RandomFloat(-1.0f, 1.0f);
		VectorScale(p->vel, RandomFloat(50.0f, 100.0f), p->vel);

		p->color = 0;
		p->packedColor = 0;

		p->type = pt_grav;
		p->die = cl[localClient].time + 0.5f;
	}
}

/*
===============
R_RunParticleEffect
===============
*/
void R_RunParticleEffect( float* org, float* dir, int color, int count, int localClient )
{
	int		i, j;
	particle_t* p;

	for (i = 0; i < count; i++)
	{
		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		if (count == 1024)
		{
			// rocket explosion
			p->die = cl[localClient].time + 5.0f;
			p->color = ramp1[0];
			p->packedColor = 0;
			p->ramp = RandomLong(0, 3);

			if (i & 1)
			{
				p->type = pt_explode;
				for (j = 0; j < 3; j++)
				{
					p->org[j] = org[j] + RandomFloat(-16, 16);
					p->vel[j] = RandomFloat(-256, 256);
				}
			}
			else
			{
				p->type = pt_explode2;
				for (j = 0; j < 3; j++)
				{
					p->org[j] = org[j] + RandomFloat(-16, 16);
					p->vel[j] = RandomFloat(-256, 256);
				}
			}
		}
		else
		{
			p->die = cl[localClient].time + RandomFloat(0, 0.4f);
			p->color = (color & ~7) + RandomLong(0, 7);
			p->packedColor = 0;
			p->type = pt_slowgrav;

			for (j = 0; j < 3; j++)
			{
				p->org[j] = org[j] + RandomFloat(-8, 8);
				p->vel[j] = dir[j] * 15;
			}
		}
	}
}

/*
===============
R_FlickerParticles
===============
*/
void R_FlickerParticles( float* org, int localClient )
{
	int		i, j;
	particle_t* p;

	for (i = 0; i < 15; i++)
	{
		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		for (j = 0; j < 3; j++)
		{
			p->org[j] = org[j];
			p->vel[j] = RandomFloat(-32, 32);
		}

		p->vel[2] = RandomFloat(80, 143);

		p->color = 254;
		p->ramp = 0;
		p->packedColor = 0;
		p->die = cl[localClient].time + 2.0f;
		p->type = pt_blob2;
	}
}

/*
===============
R_SparkStreaks
===============
*/
void R_SparkStreaks( float* pos, int count, int velocityMin, int velocityMax, int localClient )
{
	int		i, j;
	particle_t* p;

	for (i = 0; i < count; i++)
	{
		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = gpActiveTracers;
		gpActiveTracers = p;

		p->color = 5;
		p->type = pt_grav;
		p->packedColor = 255;
		p->die = cl[localClient].time + RandomFloat(0.1f, 0.5f);
		p->ramp = 0.5f;

		VectorCopy(pos, p->org);

		for (j = 0; j < 3; j++)
			p->vel[j] = RandomFloat(velocityMin, velocityMax);
	}
}

/*
===============
R_StreakSplash
===============
*/
void R_StreakSplash( float* pos, float* dir, int color, int count, float speed, int velocityMin, int velocityMax, int localClient )
{
	int		i, j;
	particle_t* p;
	vec3_t	initialVelocity;

	VectorScale(dir, speed, initialVelocity);

	for (i = 0; i < count; i++)
	{
		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = gpActiveTracers;
		gpActiveTracers = p;

		p->color = color;
		p->packedColor = 255;
		p->type = pt_grav;
		p->die = cl[localClient].time + RandomFloat(0.1f, 0.5f);
		p->ramp = 1;

		for (j = 0; j < 3; j++)
		{
			p->org[j] = pos[j];
			p->vel[j] = initialVelocity[j] + RandomFloat(velocityMin, velocityMax);
		}
	}
}

/*
===============
R_ParticleBurst
===============
*/
void R_ParticleBurst( float* pos, int size, int color, float life, int localClient )
{
	int			i, j;
	particle_t* p;
	float		dist, vel;
	vec3_t		dir, dest;

	for (i = -16; i < 16; i++)
	{
		for (j = -16; j < 16; j++)
		{
			if (!free_particles)
				return;

			p = free_particles;
			free_particles = p->next;
			p->next = active_particles;
			active_particles = p;

			p->color = color + RandomLong(0, 10);
			p->packedColor = 0;
			p->type = pt_static;

			VectorCopy(pos, p->org);

			dest[0] = pos[0] + RandomFloat(-size, size);
			dest[1] = pos[1] + RandomFloat(-size, size);
			dest[2] = pos[2] + RandomFloat(-size, size);
			VectorSubtract(dest, p->org, dir);

			dist = VectorNormalize(dir);	// save the distance
			vel = dist / life;

			p->die = cl[localClient].time + life + RandomFloat(-0.5f, 0.5f);
			VectorScale(dir, vel, p->vel);
		}
	}
}

/*
===============
R_LavaSplash

===============
*/
void R_LavaSplash( float* org, int localClient )
{
	int			i, j, k;
	particle_t* p;
	float		vel;
	vec3_t		dir;

	for (i = -16; i < 16; i++)
	{
		for (j = -16; j < 16; j++)
		{
			for (k = 0; k < 1; k++)
			{
				if (!free_particles)
					return;

				p = free_particles;
				free_particles = p->next;
				p->next = active_particles;
				active_particles = p;

				p->die = cl[localClient].time + RandomFloat(2, 2.62f);
				p->type = pt_slowgrav;
				p->color = RandomLong(224, 231);
				p->packedColor = 0;

				dir[0] = j * 8 + RandomFloat(0, 7);
				dir[1] = i * 8 + RandomFloat(0, 7);
				dir[2] = 256;

				p->org[0] = org[0] + dir[0];
				p->org[1] = org[1] + dir[1];
				p->org[2] = org[2] + RandomFloat(0, 63);

				VectorNormalize(dir);
				vel = RandomFloat(50, 113);
				VectorScale(dir, vel, p->vel);
			}
		}
	}
}

/*
===============
R_LargeFunnel
===============
*/
void R_LargeFunnel( float* org, int reverse, int localClient )
{
	int			i, j;
	particle_t* p;
	float		vel;
	vec3_t		dir, dest;
	float		flDist;

	for (i = -256; i <= 256; i += 32)
	{
		for (j = -256; j <= 256; j += 32)
		{
			if (!free_particles)
				return;

			p = free_particles;
			free_particles = p->next;
			p->next = active_particles;
			active_particles = p;

			if (reverse)
			{
				VectorCopy(org, p->org);

				dest[0] = org[0] + i;
				dest[1] = org[1] + j;
				dest[2] = org[2] + RandomFloat(100, 800);

				// send particle heading to dest at a random speed
				VectorSubtract(dest, p->org, dir);

				vel = dest[2] / 8.0f;// velocity based on how far particle starts from org
			}
			else
			{
				p->org[0] = org[0] + i;
				p->org[1] = org[1] + j;
				p->org[2] = org[2] + RandomFloat(100, 800);

				// send particle heading to dest at a random speed
				VectorSubtract(org, p->org, dir);

				vel = p->org[2] / 8.0f;// velocity based on how far particle starts from org
			}

			p->type = pt_static;
			p->color = 244;
			p->packedColor = 0;

			flDist = VectorNormalize(dir);	// save the distance

			if (vel < 64)
			{
				vel = 64;
			}

			vel += RandomFloat(64, 128);
			VectorScale(dir, vel, p->vel);

			// die right when you get there
			p->die = cl[localClient].time + (flDist / vel);
		}
	}
}

/*
===============
R_TeleportSplash

Quake1 teleport splash
===============
*/
void R_TeleportSplash( float* org, int localClient )
{
	int			i, j, k;
	particle_t* p;
	float		vel;
	vec3_t		dir;

	for (i = -16; i < 16; i += 4)
	{
		for (j = -16; j < 16; j += 4)
		{
			for (k = -24; k < 32; k += 4)
			{
				if (!free_particles)
					return;

				p = free_particles;
				free_particles = p->next;
				p->next = active_particles;
				active_particles = p;

				p->die = cl[localClient].time + RandomFloat(0.2f, 0.34f);
				p->color = RandomLong(7, 14);
				p->type = pt_slowgrav;
				p->packedColor = 0;

				dir[0] = j * 8;
				dir[1] = i * 8;
				dir[2] = k * 8;

				p->org[0] = org[0] + i + RandomFloat(0, 3);
				p->org[1] = org[1] + j + RandomFloat(0, 3);
				p->org[2] = org[2] + k + RandomFloat(0, 3);

				VectorNormalize(dir);
				vel = RandomFloat(50, 113);
				VectorScale(dir, vel, p->vel);
			}
		}
	}
}

/*
===============
R_ShowLine
===============
*/
void R_ShowLine( float* start, float* end, int localClient )
{
	vec3_t		vec;
	float		len;
	particle_t* p;
	int			dec = 5;

	static int tracercount;

	VectorSubtract(end, start, vec);
	len = VectorNormalize(vec);
	VectorScale(vec, dec, vec);

	while (len > 0)
	{
		len -= dec;

		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		VectorCopy(vec3_origin, p->vel);

		p->die = cl[localClient].time + 30;
		p->type = pt_static;
		p->color = 75;
		p->packedColor = 0;

		VectorCopy(start, p->org);
		VectorAdd(start, vec, start);
	}
}

/*
===============
R_BloodStream

===============
*/
void R_BloodStream( float* org, float* dir, int pcolor, int speed, int localClient )
{
	// Add our particles
	vec3_t	dirCopy;
	float	arc;
	int		count;
	int		count2;
	particle_t* p;
	float	num;
	int		speedCopy = speed;

	VectorNormalize(dir);

	arc = 0.075f;
	for (count = 0; count < (speed / 5); count++)
	{
		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		p->die = cl[localClient].time + 3.0f;
		p->type = pt_vox_slowgrav;
		p->color = pcolor + RandomLong(0, 9);
		p->packedColor = 0;

		VectorCopy(org, p->org);
		VectorCopy(dir, dirCopy);
		dirCopy[2] -= arc;

		arc -= 0.005f;

		num = RandomFloat(0, 1);
		speedCopy = speed * num;
		num *= 1.7f;

		VectorScale(dirCopy, num, dirCopy); // randomize a bit
		VectorScale(dirCopy, speedCopy, p->vel);

		for (count2 = 0; count2 < 2; count2++)
		{
			if (!free_particles)
				return;

			p = free_particles;
			free_particles = p->next;
			p->next = active_particles;
			active_particles = p;

			p->die = cl[localClient].time + 3.0f;
			p->type = pt_vox_slowgrav;
			p->color = pcolor + RandomLong(0, 9);
			p->packedColor = 0;

			p->org[0] = org[0] + RandomFloat(-1, 1);
			p->org[1] = org[1] + RandomFloat(-1, 1);
			p->org[2] = org[2] + RandomFloat(-1, 1);

			VectorCopy(dir, dirCopy);
			dirCopy[2] -= arc;

			VectorScale(dirCopy, num, dirCopy); // randomize a bit
			VectorScale(dirCopy, speedCopy, p->vel);
		}
	}
}

/*
===============
R_Blood

===============
*/
void R_Blood( float* org, float* dir, int pcolor, int speed, int localClient )
{
	vec3_t	dirCopy;
	vec3_t	orgCopy;
	float	arc;
	int		count;
	int		count2;
	particle_t* p;
	int		pspeed;

	VectorNormalize(dir);

	pspeed = speed * 3;

	arc = 0.06f;
	for (count = 0; count < (speed / 2); count++)
	{
		orgCopy[0] = org[0] + RandomFloat(-3, 3);
		orgCopy[1] = org[1] + RandomFloat(-3, 3);
		orgCopy[2] = org[2] + RandomFloat(-3, 3);

		dirCopy[0] = dir[0] + RandomFloat(-arc, arc);
		dirCopy[1] = dir[1] + RandomFloat(-arc, arc);
		dirCopy[2] = dir[2] + RandomFloat(-arc, arc);

		for (count2 = 0; count2 < 8; count2++)
		{
			if (!free_particles)
				return;

			p = free_particles;
			free_particles = p->next;
			p->next = active_particles;
			active_particles = p;

			p->die = cl[localClient].time + 1.5f;
			p->color = pcolor + RandomLong(0, 9);
			p->type = pt_vox_grav;
			p->packedColor = 0;

			p->org[0] = orgCopy[0] + RandomFloat(-1, 1);
			p->org[1] = orgCopy[1] + RandomFloat(-1, 1);
			p->org[2] = orgCopy[2] + RandomFloat(-1, 1);

			VectorScale(dirCopy, pspeed, p->vel);
		}

		pspeed -= speed;
	}
}

/*
===============
R_RocketTrail
===============
*/
void R_RocketTrail( const float* start, const float* end, int type, int localClient )
{
	vec3_t	pos, vec, right, up;
	float	len;
	int		j;
	particle_t* p;
	int		dec;

	static int tracercount;

	VectorCopy(start, pos);
	VectorSubtract(end, start, vec);

	len = VectorNormalize(vec);

	if (type == 7)
	{
		dec = 1;
		VectorMatrix(vec, right, up);
	}
	else if (type < 128)
	{
		dec = 3;
	}
	else
	{
		dec = 1;
		type -= 128;
	}

	VectorScale(vec, dec, vec);

	while (len > 0)
	{
		len -= dec;

		if (!free_particles)
			return;

		p = free_particles;
		free_particles = p->next;
		p->next = active_particles;
		active_particles = p;

		VectorCopy(vec3_origin, p->vel);

		p->die = cl[localClient].time + 2.0f;

		switch (type)
		{
		case 0: // rocket trail
			p->ramp = RandomLong(0, 3);
			p->type = pt_fire;
			p->color = ramp3[(int)p->ramp];
			for (j = 0; j < 3; j++)
				p->org[j] = pos[j] + RandomFloat(-3, 3);
			break;

		case 1:	// smoke
			p->ramp = RandomLong(2, 5);
			p->type = pt_fire;
			p->color = ramp3[(int)p->ramp];
			for (j = 0; j < 3; j++)
				p->org[j] = pos[j] + RandomFloat(-3, 3);
			break;

		case 2:	// blood
			p->type = pt_grav;
			p->color = RandomLong(67, 70);
			for (j = 0; j < 3; j++)
				p->org[j] = pos[j] + RandomFloat(-3, 3);
			break;

		case 3:
		case 5:	// tracer
			p->die = cl[localClient].time + 0.5f;
			p->type = pt_static;

			if (type == 3)
				p->color = 52 + (tracercount & 4) * 2;
			else
				p->color = 230 + (tracercount & 4) * 2;

			VectorCopy(pos, p->org);
			tracercount++;

			if (tracercount & 1)
			{
				p->vel[0] = 30 * vec[1];
				p->vel[1] = 30 * -vec[0];
			}
			else
			{
				p->vel[0] = 30 * -vec[1];
				p->vel[1] = 30 * vec[0];
			}
			break;

		case 4: // slight blood
			p->type = pt_grav;
			p->color = RandomLong(67, 70);
			for (j = 0; j < 3; j++)
				p->org[j] = pos[j] + RandomFloat(-3, 3);
			len -= 3;
			break;

		case 6:	// voor trail
			p->ramp = RandomLong(0, 3);
			p->type = pt_fire;
			p->color = ramp3[(int)p->ramp];
			VectorCopy(pos, p->org);
			break;

		case 7:	// explosion tracer
		{
			float s, c, x, y;

			j = RandomLong(0, 0xFFFF);
			s = sinf(j);
			c = cosf(j);

			j = RandomLong(8, 16);
			y = s * j;
			x = c * j;

			p->org[0] = pos[0] + right[0] * y + up[0] * x;
			p->org[1] = pos[1] + right[1] * y + up[1] * x;
			p->org[2] = pos[2] + right[2] * y + up[2] * x;

			VectorSubtract(pos, p->org, p->vel);
			VectorScale(p->vel, 2.0f, p->vel);
			VectorMA(p->vel, RandomFloat(96, 111), vec, p->vel);

			p->die = cl[localClient].time + 2.0f;
			p->ramp = RandomLong(0, 3);
			p->color = ramp3[(int)p->ramp];
			p->type = pt_explode2;
			break;
		}
		}

		p->packedColor = 0;

		VectorAdd(pos, vec, pos);
	}
}

extern	cvar_t	sv_gravity;

#if !HLGBX_PS2GL
glbatch_t	r_particleverts;
#endif

/*
===============
R_DrawParticles
===============
*/
void R_DrawParticles( int localClient )
{
	particle_t* p;
	float			grav;
	int				i;
	float			time2, time3;
	float			time1;
	float			dvel;
	float			frametime;
	vec3_t			up, right;
	float			scale;
#if HLGBX_PS2GL
	int				numverts;
#else
	vec3_t			color, point;
#endif

	if (!r_drawparticles)
		return;

	glEnable(GL_ALPHA_TEST);
	glEnable(GL_BLEND);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	VectorScale(vup, 1.5f, up);
	VectorScale(vright, 1.5f, right);

	frametime = cl[localClient].time - cl[localClient].oldtime;
	time3 = frametime * 15;
	time2 = frametime * 10; // 15;
	time1 = frametime * 5;
	grav = frametime * sv_gravity.value * 0.05f;
	dvel = 4 * frametime;

	R_FreeDeadParticles(&active_particles, localClient);

#if HLGBX_PS2GL
	numverts = 0;
#else
	GL_Bind(particletexture);
#endif

	for (p = active_particles; p; p = p->next)
	{
		if (p->type != pt_blob)
		{
			unsigned short* pb;

#if HLGBX_PS2GL
			if (numverts == 0)
			{
				GL_Bind(particletexture);
				glBegin(GL_TRIANGLES);
				c_particle_starts++;
			}
			else if (numverts == MAX_BATCH_VERTS)
			{
				glEnd();
				glBegin(GL_TRIANGLES);
				c_particle_starts++;
				numverts = 0;
			}
			numverts += 3;
#endif
			c_particle_verts += 3;

			// hack a scale up to keep particles from disapearing
			scale = (p->org[0] - r_origin[0]) * vpn[0] + (p->org[1] - r_origin[1]) * vpn[1]
				+ (p->org[2] - r_origin[2]) * vpn[2];

			scale = 1 + scale * 0.004f;

			pb = &host_basepal[4 * p->color];
#if HLGBX_PS2GL
			glColor4f(pb[2] * (1.0f / 255.0f), pb[1] * (1.0f / 255.0f), pb[0] * (1.0f / 255.0f), 1);
			glTexCoord2f(0, 0);
			glVertex3fv(p->org);
			glTexCoord2f(1, 0);
			glVertex3f(p->org[0] + up[0] * scale, p->org[1] + up[1] * scale, p->org[2] + up[2] * scale);
			glTexCoord2f(0, 1);
			glVertex3f(p->org[0] + right[0] * scale, p->org[1] + right[1] * scale, p->org[2] + right[2] * scale);
#else
			color[0] = pb[2] * (1.0f / 255.0f);
			color[1] = pb[1] * (1.0f / 255.0f);
			color[2] = pb[0] * (1.0f / 255.0f);

			GL_AddToBatch(&r_particleverts, 3, GS_PRIM_TRIANGLE_FAN, GL_ARRAYS_FLOAT4);
			GL_BatchVertex(&r_particleverts, 0, 0, color, 1, p->org);
			VectorMA(p->org, scale, up, point);
			GL_BatchVertex(&r_particleverts, 1, 0, color, 1, point);
			VectorMA(p->org, scale, right, point);
			GL_BatchVertex(&r_particleverts, 0, 1, color, 1, point);
#endif
		}

		p->org[0] += p->vel[0] * frametime;
		p->org[1] += p->vel[1] * frametime;
		p->org[2] += p->vel[2] * frametime;

		switch (p->type)
		{
		case pt_grav:
			p->vel[2] -= grav * 20;
			break;

		case pt_slowgrav:
			p->vel[2] = grav;
			break;

		case pt_fire:
			p->ramp += time1;

			if (p->ramp >= 6)
			{
				p->die = -1;
			}
			else
			{
				p->color = ramp3[(int)p->ramp];
				p->packedColor = 0;
			}

			p->vel[2] += grav;
			break;

		case pt_explode:
			p->ramp += time2;

			if (p->ramp >= 8)
			{
				p->die = -1;
			}
			else
			{
				p->color = ramp1[(int)p->ramp];
				p->packedColor = 0;
			}

			for (i = 0; i < 3; i++)
				p->vel[i] *= (dvel + 1.0f);

			p->vel[2] -= grav;
			break;

		case pt_explode2:
			p->ramp += time3;

			if (p->ramp >= 8)
			{
				p->die = -1;
			}
			else
			{
				p->color = ramp2[(int)p->ramp];
				p->packedColor = 0;
			}

			for (i = 0; i < 3; i++)
				p->vel[i] *= (1.0f - frametime);

			p->vel[2] -= grav;
			break;

		case pt_blob:
		case pt_blob2:
			p->ramp += time2;

			if (p->ramp >= 9) // bounds check
				p->ramp = 0;

			// set spark color
			p->color = gSparkRamp[(int)p->ramp];
			p->packedColor = 0;

			p->vel[0] *= (1.0f - (frametime * 0.5f));
			p->vel[1] *= (1.0f - (frametime * 0.5f));
			p->vel[2] -= grav * 5.0f;

			if (RandomLong(0, 3))
			{
				p->type = pt_blob;
			}
			else
			{
				p->type = pt_blob2;
			}
			break;

		case pt_vox_slowgrav:
			p->vel[2] -= grav * 4;
			break;

		case pt_vox_grav:
			p->vel[2] -= grav * 8;
			break;
		}
	}

#if HLGBX_PS2GL
	if (numverts)
		glEnd();
#else
	GL_DrawBatch(&r_particleverts);
#endif

	R_TracerDraw(localClient);
	R_BeamDrawList(localClient);

	glDisable(GL_BLEND);
	glDisable(GL_ALPHA_TEST);
}

float	gTracerSize[10] = { 1.5f, 0.5f, 1, 1, 1, 1, 1, 1, 1, 1 };

/*
===============
R_TracerDraw

Draw tracer effects, like sparks, gun tracers etc
===============
*/
void R_TracerDraw( int localClient )
{
	float		scale;
	float		attenuation;
	float		frametime;
	float		clipDist;
	float		gravity;
	float		size;
	vec3_t		up, right;
	vec3_t		start, end;
	particle_t* p;
	vec3_t		screenLast, screen;
	vec3_t		tmp, normal;
//	int			clip;

	qboolean	draw = TRUE;

	if (!gpActiveTracers)
		return; // no tracers to draw

	gTracerColors[4].r = tracerRed.value * tracerAlpha.value * 255;
	gTracerColors[4].g = tracerGreen.value * tracerAlpha.value * 255;
	gTracerColors[4].b = tracerBlue.value * tracerAlpha.value * 255;

	frametime = cl[localClient].time - cl[localClient].oldtime;

	R_FreeDeadParticles(&gpActiveTracers, localClient);

	VectorScale(vup, 1.5f, up);
	VectorScale(vright, 1.5f, right);

	if (R_TriangleSpriteTexture(cl_sprite_dot, 0))
	{
		gravity = sv_gravity.value * frametime;
		size = DotProduct(r_origin, vpn);

		scale = 1.0f - frametime * 0.9f;
		if (scale < 0.0f)
			scale = 0.0f;

		tri_RenderMode(kRenderTransAdd);
		tri_CullFace(TRI_NONE);

		for (p = gpActiveTracers; p; p = p->next)
		{
			color24* pColor;

			pColor = &gTracerColors[p->color];

			attenuation = (p->die - cl[localClient].time);
			if (attenuation > 0.1f)
				attenuation = 0.1f;

			VectorScale(p->vel, (p->ramp * attenuation), end);
			VectorAdd(p->org, end, end);
			VectorCopy(p->org, start);

			draw = TRUE;

			if (ScreenTransform(start, screen) || ScreenTransform(end, screenLast))
			{
				float fraction;
				float dist1, dist2;

				dist1 = DotProduct(vpn, start) - size;
				dist2 = DotProduct(vpn, end) - size;

				if (dist1 <= 0.0f && dist2 <= 0.0f)
					draw = FALSE;

				if (draw == TRUE)
				{
					clipDist = dist2 - dist1;
					if (clipDist < 0.01f)
						draw = FALSE;
				}

				if (draw == TRUE)
				{
					fraction = dist1 / clipDist;

					if (dist1 > 0)
					{
						end[0] = start[0] + (end[0] - start[0]) * fraction;
						end[1] = start[1] + (end[1] - start[1]) * fraction;
						end[2] = start[2] + (end[2] - start[2]) * fraction;
					}
					else
					{
						start[0] = start[0] + (end[0] - start[0]) * fraction;
						start[1] = start[1] + (end[1] - start[1]) * fraction;
						start[2] = start[2] + (end[2] - start[2]) * fraction;
					}

					// Transform point into screen space
					ScreenTransform(start, screen);
					ScreenTransform(end, screenLast);
				}
			}

			if (draw == TRUE)
			{
				// Transform point into screen space
				ScreenTransform(start, screen);
				ScreenTransform(end, screenLast);

				// Build world-space normal to screen-space direction vector
				VectorSubtract(screenLast, screen, tmp);

				// We don't need Z, we're in screen space
				tmp[2] = 0;

				VectorNormalize(tmp);

				// build point along noraml line (normal is -y, x)
				VectorScale(vup, tmp[0] * gTracerSize[p->type], normal);
				VectorMA(normal, -tmp[1] * gTracerSize[p->type], vright, normal);

				tri_Begin(TRI_QUADS);
				c_particle_starts++;
				c_particle_verts += 4;

				tri_Color4ub(pColor->r, pColor->g, pColor->b, p->packedColor);

				tri_Brightness(0);
				tri_TexCoord2f(0, 0);
				tri_Vertex3f(start[0] + normal[0], start[1] + normal[1], start[2] + normal[2]);

				tri_Brightness(1);
				tri_TexCoord2f(0, 1);
				tri_Vertex3f(end[0] + normal[0], end[1] + normal[1], end[2] + normal[2]);

				tri_Brightness(1);
				tri_TexCoord2f(1, 1);
				tri_Vertex3f(end[0] - normal[0], end[1] - normal[1], end[2] - normal[2]);

				tri_Brightness(0);
				tri_TexCoord2f(1, 0);
				tri_Vertex3f(start[0] - normal[0], start[1] - normal[1], start[2] - normal[2]);

				tri_End();
			}

			p->org[0] = frametime * p->vel[0] + p->org[0];
			p->org[1] = frametime * p->vel[1] + p->org[1];
			p->org[2] = frametime * p->vel[2] + p->org[2];

			if (p->type == pt_grav)
			{
				p->vel[0] *= scale;
				p->vel[1] *= scale;
				p->vel[2] -= gravity;

				p->packedColor = 255 * (p->die - cl[localClient].time) * 2;
				if (p->packedColor > 255)
					p->packedColor = 255;
			}
			else if (p->type == pt_slowgrav)
			{
				p->vel[2] = gravity * 0.05f;
			}
		}

		tri_CullFace(TRI_FRONT);
		tri_RenderMode(kRenderNormal);
	}
}

//-----------------------------------------------------------------------------
//
// Beams
//
//-----------------------------------------------------------------------------

/*
============
R_BeamAlloc
============
*/
BEAM* R_BeamAlloc( int localClient )
{
	BEAM* pbeam;

	if (!gpFreeBeams[localClient])
		return NULL;

	pbeam = gpFreeBeams[localClient];
	gpFreeBeams[localClient] = pbeam->next;
	pbeam->next = gpActiveBeams[localClient];
	gpActiveBeams[localClient] = pbeam;

	return pbeam;
}

/*
===============
R_BeamLightning
===============
*/
BEAM* R_BeamLightning( float* start, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int localClient )
{
	BEAM* pbeam;

	pbeam = R_BeamAlloc(localClient);
	if (!pbeam)
		return NULL;

	pbeam->die = cl[localClient].time;

	if (modelIndex < 0)
		return NULL;

	R_BeamSetup(pbeam, start, end, modelIndex, life, width, amplitude, brightness, speed, localClient);

	return pbeam;
}

/*
============
R_BeamSetup
============
*/
void R_BeamSetup( BEAM* pbeam, float* start, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int localClient )
{
	model_t* sprite;

	sprite = cl[localClient].model_precache[modelIndex];
	if (!sprite)
		return;

	pbeam->type = TE_BEAMPOINTS;
	pbeam->modelIndex = modelIndex;
	pbeam->frame = 0;
	pbeam->frameRate = 0;
	pbeam->frameCount = ModelFrameCount(sprite);

	VectorCopy(start, pbeam->source);
	VectorCopy(end, pbeam->target);
	VectorSubtract(end, start, pbeam->delta);

	pbeam->freq = cl[localClient].time * speed;
	pbeam->die = cl[localClient].time + life;
	pbeam->width = width;
	pbeam->amplitude = amplitude;
	pbeam->brightness = brightness;
	pbeam->speed = speed;

	if (amplitude >= 0.5f)
		pbeam->segments = Length(pbeam->delta) * 0.25f + 3;	// once per 4 pixels
	else
		pbeam->segments = Length(pbeam->delta) * 0.075f + 3; // once per 16 pixels

	pbeam->pFollowModel = NULL;
	pbeam->flags = 0;
}

/*
=================
SetBeamAttributes
=================
*/
void SetBeamAttributes( BEAM* pbeam, float r, float g, float b, float framerate, int startFrame )
{
	pbeam->frameRate = framerate;
	pbeam->frame = startFrame;

	pbeam->r = r;
	pbeam->g = g;
	pbeam->b = b;
}

/*
=================
R_DrawBeamEntList

Initialize beam from server entity
=================
*/
void R_DrawBeamEntList( float frametime, int localClient )
{
	BEAM	beam;
	int		i;
	int		beamType;

	cl_entity_t* ent;

	for (i = 0; i < cl_numbeamentities[localClient]; i++)
	{
		ent = cl_beamentities[localClient][i];

		// Set up the beam
		beamType = ent->rendermode & 0xF;

		R_BeamSetup(&beam, ent->origin, ent->angles, ent->movetype, 0.0f, ent->scale, ent->body * 0.01f,
			CL_FxBlend(ent) / 255.0f, ent->animtime, localClient);

		SetBeamAttributes(&beam,
			ent->rendercolor.r / 255.0f,
			ent->rendercolor.g / 255.0f,
			ent->rendercolor.b / 255.0f,
			0.0f,
			ent->frame);

		// Handle code from relinking.
		switch (beamType)
		{
		case BEAM_ENTPOINT:
			beam.type = TE_BEAMPOINTS;
			beam.flags = FBEAM_ENDENTITY;
			beam.startEntity = 0;
			beam.endEntity = ent->skin;
			break;

		case BEAM_ENTS:
			beam.type = TE_BEAMPOINTS;
			beam.flags = (FBEAM_STARTENTITY | FBEAM_ENDENTITY);
			beam.startEntity = ent->sequence;
			beam.endEntity = ent->skin;
			break;

		case BEAM_POINTS:
			// Already set up
			break;
		}

		if (ent->rendermode & BEAM_FSINE)
			beam.flags |= FBEAM_SINENOISE;
		if (ent->rendermode & BEAM_FSOLID)
			beam.flags |= FBEAM_SOLID;
		if (ent->rendermode & BEAM_FSHADEIN)
			beam.flags |= FBEAM_SHADEIN;
		if (ent->rendermode & BEAM_FSHADEOUT)
			beam.flags |= FBEAM_SHADEOUT;

		beam.pFollowModel = NULL;

		// Draw it
		R_BeamDraw(&beam, frametime, localClient);
	}
}

/*
============
R_BeamEnts
============
*/
BEAM* R_BeamEnts( int startEnt, int endEnt, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient )
{
	BEAM* pbeam;
	cl_entity_t* start, * end;

	if (life != 0.0f)
	{
		start = CL_ENTITY(BEAMENT_ENTITY(startEnt), localClient);
		if (!start->model)
			return NULL;

		end = CL_ENTITY(BEAMENT_ENTITY(endEnt), localClient);
		if (!end->model)
			return NULL;
	}

	pbeam = R_BeamLightning(vec3_origin, vec3_origin, modelIndex, life, width, amplitude, brightness, speed, localClient);
	if (!pbeam)
		return NULL;

	pbeam->type = TE_BEAMPOINTS;
	pbeam->flags = (FBEAM_STARTENTITY | FBEAM_ENDENTITY);

	if (life == 0.0f)
	{
		pbeam->flags |= FBEAM_FOREVER;
	}

	pbeam->startEntity = startEnt;
	pbeam->endEntity = endEnt;

	SetBeamAttributes(pbeam, r, g, b, framerate, startFrame);

	return pbeam;
}

/*
==============
R_BeamEntPoint

Creates a beam between an entity and a point
==============
*/
BEAM* R_BeamEntPoint( int startEnt, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient )
{
	BEAM* pbeam;
	cl_entity_t* start;

	if (life != 0.0f)
	{
		start = CL_ENTITY(BEAMENT_ENTITY(startEnt), localClient);
		if (!start->model)
			return NULL;
	}

	pbeam = R_BeamLightning(vec3_origin, end, modelIndex, life, width, amplitude, brightness, speed, localClient);
	if (!pbeam)
		return NULL;

	pbeam->type = TE_BEAMPOINTS;
	pbeam->flags = FBEAM_STARTENTITY;

	if (life == 0.0f)
	{
		pbeam->flags |= FBEAM_FOREVER;
	}

	pbeam->startEntity = startEnt;
	pbeam->endEntity = 0;

	SetBeamAttributes(pbeam, r, g, b, framerate, startFrame);

	return pbeam;
}

/*
============
R_BeamPoints
============
*/
BEAM* R_BeamPoints( float* start, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient )
{
	BEAM* pbeam;

	// don't start temporary beams out of the PVS
	if (life != 0.0f && !R_BeamCull(start, end, TRUE, localClient))
		return NULL;

	pbeam = R_BeamLightning(start, end, modelIndex, life, width, amplitude, brightness, speed, localClient);
	if (!pbeam)
		return NULL;

	if (life == 0.0f)
	{
		pbeam->flags |= FBEAM_FOREVER;
	}

	SetBeamAttributes(pbeam, r, g, b, framerate, startFrame);

	return pbeam;
}

/*
==================
R_BeamCirclePoints
==================
*/
BEAM* R_BeamCirclePoints( int type, float* start, float* end, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient )
{
	BEAM* pbeam;

	pbeam = R_BeamLightning(start, end, modelIndex, life, width, amplitude, brightness, speed, localClient);
	if (!pbeam)
		return NULL;

	pbeam->type = type;

	if (life == 0.0f)
	{
		pbeam->flags |= FBEAM_FOREVER;
	}

	SetBeamAttributes(pbeam, r, g, b, framerate, startFrame);

	return pbeam;
}

/*
============
R_BeamFollow
============
*/
BEAM* R_BeamFollow( int startEnt, int modelIndex, float life, float width, float r, float g, float b, float brightness, int localClient )
{
	BEAM* pbeam;

	pbeam = R_BeamLightning(vec3_origin, vec3_origin, modelIndex, life, width, life, brightness, 1.0f, localClient);
	if (!pbeam)
		return NULL;

	pbeam->type = TE_BEAMFOLLOW;
	pbeam->flags = FBEAM_STARTENTITY;

	pbeam->startEntity = startEnt;

	SetBeamAttributes(pbeam, r, g, b, 1.0f, 0);

	return pbeam;
}

/*
============
R_BeamRing

Create a beam ring between two entities
============
*/
BEAM* R_BeamRing( int startEnt, int endEnt, int modelIndex, float life, float width, float amplitude, float brightness, float speed, int startFrame, float framerate, float r, float g, float b, int localClient )
{
	BEAM* pbeam;
	cl_entity_t* start, * end;

	if (life != 0.0f)
	{
		start = CL_ENTITY(startEnt, localClient);
		if (!start->model)
			return NULL;

		end = CL_ENTITY(endEnt, localClient);
		if (!end->model)
			return NULL;
	}

	pbeam = R_BeamLightning(vec3_origin, vec3_origin, modelIndex, life, width, amplitude, brightness, speed, localClient);
	if (!pbeam)
		return NULL;

	pbeam->type = TE_BEAMRING;
	pbeam->flags = (FBEAM_STARTENTITY | FBEAM_ENDENTITY);

	if (life == 0.0f)
	{
		pbeam->flags |= FBEAM_FOREVER;
	}

	pbeam->startEntity = startEnt;
	pbeam->endEntity = endEnt;

	SetBeamAttributes(pbeam, r, g, b, framerate, startFrame);

	return pbeam;
}

/*
===============
R_KillDeadBeams

Iterates through active list and kills beams associated with deadEntity
===============
*/
void R_KillDeadBeams( int deadEntity, int localClient )
{
	BEAM* pbeam;
	BEAM* pnewlist;
	BEAM* pnext;
	particle_t* pHead;

	pbeam = gpActiveBeams[localClient];  // Old list.
	pnewlist = NULL;		// New list.

	while (pbeam)
	{
		pnext = pbeam->next;
		if (pbeam->startEntity != deadEntity)   // Link into new list.
		{
			pbeam->next = pnewlist;
			pnewlist = pbeam;

			pbeam = pnext;
			continue;
		}

		pbeam->flags &= ~(FBEAM_STARTENTITY | FBEAM_ENDENTITY);
		if (pbeam->type != TE_BEAMFOLLOW)
		{
			// Die Die Die!
			pbeam->die = cl[localClient].time - 0.1f;

			// Kill off particles
			pHead = pbeam->particles;
			while (pHead)
			{
				pHead->die = cl[localClient].time - 0.1f;
				pHead = pHead->next;
			}

			// Free particles that have died off.
			R_FreeDeadParticles(&pbeam->particles, localClient);

			// Clear us out
			memset(pbeam, 0, sizeof(*pbeam));

			// Now link into free list;
			pbeam->next = gpFreeBeams[localClient];
			gpFreeBeams[localClient] = pbeam;
		}
		else
		{
			// Stay active
			pbeam->next = pnewlist;
			pnewlist = pbeam;
		}
		pbeam = pnext;
	}

	// We now have a new list with the bogus stuff released.
	gpActiveBeams[localClient] = pnewlist;
}

/*
============
R_BeamKill
============
*/
void R_BeamKill( int deadEntity, int localClient )
{
	BEAM* pbeam;

	pbeam = gpActiveBeams[localClient];
	while (pbeam)
	{
		if ((pbeam->flags & FBEAM_STARTENTITY) && pbeam->startEntity == deadEntity)
		{
			pbeam->flags &= ~(FBEAM_STARTENTITY | FBEAM_FOREVER);

			if (pbeam->type != TE_BEAMFOLLOW)
				pbeam->die = cl[localClient].time;
		}

		if ((pbeam->flags & FBEAM_ENDENTITY) && pbeam->endEntity == deadEntity)
		{
			pbeam->flags &= ~(FBEAM_ENDENTITY | FBEAM_FOREVER);
			pbeam->die = cl[localClient].time;
		}

		pbeam = pbeam->next;
	}
}

/*
===============
R_Implosion
===============
*/
void R_Implosion( float* end, float radius, int count, float life, int localClient )
{
	int		i;
	vec3_t	start, temp;
	vec3_t	vel;

	for (i = 0; i < count; i++)
	{
		temp[0] = (radius / 100) * RandomFloat(-100, 100);
		temp[1] = (radius / 100) * RandomFloat(-100, 100);
		temp[2] = (radius / 100) * RandomFloat(0, 100);

		VectorAdd(temp, end, start);
		VectorScale(temp, -1.0f / life, vel);

		R_TracerParticles(start, vel, life, localClient);
	}
}

#define NOISE_DIVISIONS		128
float	gNoise[NOISE_DIVISIONS + 1];

/*
============
Noise

freq2 += step * 0.1;
Fractal noise generator, power of 2 wavelength
============
*/
void Noise( float* noise, int divs )
{
	int div2;

	div2 = divs >> 1;

	if (divs < 2)
		return;

	// noise is normalized to +/- scale
	noise[div2] = (noise[0] + noise[divs]) * 0.5f + divs * RandomFloat(-0.125f, 0.125f);
	if (div2 > 1)
	{
		Noise(&noise[div2], div2);
		Noise(noise, div2);
	}
}

/*
============
SineNoise
============
*/
void SineNoise( float* noise, int divs )
{
	int i;
	float freq, freq2;
	float step = (float)M_PI / (float)divs;

	freq = 0;
	freq2 = 0;
	for (i = 0; i < divs; i++)
	{
		noise[i] = sinf(freq);
		freq += step;
	}
}

/*
============
R_DrawSegs

Draw segmented beams
============
*/
void R_DrawSegs( float* source, float* delta, float width, float scale, float freq, float speed, int segments, int flags )
{
	int				i, noiseIndex, noiseStep, count;
	float			div, length, fraction, factor, vLast, vStep, brightness;
	vec3_t			last1, last2, point, screen, screenLast, tmp, normal;

	if (segments < 2)
		return;

	if (segments > NOISE_DIVISIONS)		// UNDONE: Allow more segments?
	{
		segments = NOISE_DIVISIONS;
	}

	length = Length(delta) * 0.01f;

	// Don't lose all of the noise/texture on short beams
	if (length < 0.5f)
		length = 0.5f;

	div = 1.0f / (segments - 1);

	vStep = length * div;	// Texture length texels per space pixel

	vLast = fmodf(freq * speed, 1);	// Scroll speed 3.5 -- initial texture position, scrolls 3.5/sec (1.0 is entire texture)

	if (flags & FBEAM_SINENOISE)
	{
		if (segments < 16)
			segments = 16;

		scale *= 100;
		length = segments * (1.0f / 10);
	}
	else
	{
		scale *= length;
	}

	ScreenTransform(source, screenLast);
	VectorMA(source, div, delta, point);
	ScreenTransform(point, screen);

	// build world-space normal to screen-space direction vector
	VectorSubtract(screen, screenLast, tmp);
	// we don't need Z, we're in screen space
	tmp[2] = 0;
	VectorNormalize(tmp);
	VectorScale(vup, tmp[0], normal);	// Build start along noraml line (normal is -y, x)
	VectorMA(normal, -tmp[1], vright, normal);

	// Make a wide line
	VectorMA(source, width, normal, last1);
	VectorMA(source, -width, normal, last2);

	// Iterator to resample noise waveform (it needs to be generated in powers of 2)
	noiseStep = (int)((float)NOISE_DIVISIONS * div * 65536.0f);
	noiseIndex = noiseStep;

	// Sine noise beams have different length calculations
	if (flags & FBEAM_SINENOISE)
	{
		noiseIndex = 0;
	}

	brightness = 1.0f;
	if (flags & FBEAM_SHADEIN)
		brightness = 0.0f;

	tri_Begin(TRI_TRIANGLE_STRIP);
	c_particle_starts++;
	c_particle_verts += 2;
	count = 2;

	tri_Brightness(brightness);
	tri_TexCoord2f(0, vLast);
	tri_Vertex3fv(last1);
	tri_TexCoord2f(1, vLast);
	tri_Vertex3fv(last2);

	for (i = 1; i < segments; i++)
	{
		fraction = i * div;

		if (flags & FBEAM_SHADEIN)
		{
			brightness = fraction;
		}
		else if (flags & FBEAM_SHADEOUT)
		{
			brightness = 1.0f - fraction;
		}

		VectorMA(source, fraction, delta, point);

		// Distort using noise
		if (scale != 0)
		{
			factor = gNoise[noiseIndex >> 16] * scale;

			if (flags & FBEAM_SINENOISE)
			{
				VectorMA(point, factor * sinf(fraction * (float)M_PI * length + freq), vup, point);
				// rotate the noise along the perpendicluar axis a bit to keep the bolt from looking diagonal
				VectorMA(point, factor * cosf(fraction * (float)M_PI * length + freq), vright, point);
			}
			else
			{
				VectorMA(point, factor, vup, point);
				VectorMA(point, factor * cosf(fraction * (float)M_PI * 3.0f + freq), vright, point);
			}
		}

		ScreenTransform(point, screen);

		// build world-space normal to screen-space direction vector
		VectorSubtract(screen, screenLast, tmp);

		// we don't need Z, we're in screen space
		tmp[2] = 0;

		VectorNormalize(tmp);
		VectorScale(vup, tmp[0], normal);	// Build start along noraml line (normal is -y, x)
		VectorMA(normal, -tmp[1], vright, normal);

		// Make a wide line
		VectorMA(point, width, normal, last1);
		VectorMA(point, -width, normal, last2);

		vLast += vStep; // advance texture scroll (v axis only)
		tri_Brightness(brightness);
		tri_TexCoord2f(0, vLast);
		tri_Vertex3fv(last1);
		tri_TexCoord2f(1, vLast);
		tri_Vertex3fv(last2);

		if (count < MAX_BATCH_VERTS)
		{
			count += 2;
			c_particle_verts += 2;
		}
		else
		{
			tri_End();
			tri_Begin(TRI_TRIANGLE_STRIP);
			c_particle_starts++;
			c_particle_verts += 2;
			count = 2;

			vLast = fmodf(vLast, 1.0f);
			tri_TexCoord2f(0, vLast);
			tri_Vertex3fv(last1);
			tri_TexCoord2f(1, vLast);
			tri_Vertex3fv(last2);
		}

		VectorCopy(screen, screenLast);

		noiseIndex += noiseStep;
	}

	tri_End();
}

/*
============
R_DrawTorus

Draw torus beams
============
*/
void R_DrawTorus( float* source, float* delta, float width, float scale, float freq, float speed, int segments )
{
	int				i, noiseIndex, noiseStep, count;
	float			div, length, fraction, factor, vLast, vStep;
	vec3_t			last1, last2, point, screen, screenLast, tmp, normal;

	if (segments < 2)
		return;

	if (segments > NOISE_DIVISIONS)		// UNDONE: Allow more segments?
	{
		segments = NOISE_DIVISIONS;
	}

	length = Length(delta) * 0.01f;

	// Don't lose all of the noise/texture on short beams
	if (length < 0.5f)
		length = 0.5f;

	div = 1.0f / (segments - 1);

	vStep = length * div; // Texture length texels per space pixel

	// Scroll speed 3.5 -- initial texture position, scrolls 3.5/sec (1.0 is entire texture)
	vLast = fmodf(freq * speed, 1.0f);
	scale *= length;

	// Iterator to resample noise waveform (it needs to be generated in powers of 2)
	noiseStep = (int)((float)NOISE_DIVISIONS * div * 65536.0f);
	noiseIndex = 0;

	tri_Begin(TRI_TRIANGLE_STRIP);
	c_particle_starts++;
	count = 2;

	for (i = 0; i <= segments; i++)
	{
		fraction = i * div;

		point[0] = source[0] + sinf(fraction * 2 * (float)M_PI) * freq * delta[2];
		point[1] = source[1] + cosf(fraction * 2 * (float)M_PI) * freq * delta[2];
		point[2] = source[2];

		// Distort using noise
		factor = gNoise[noiseIndex >> 16] * scale;
		VectorMA(point, factor, vup, point);

		// Rotate the noise along the perpendicluar axis a bit to keep the bolt from looking diagonal
		factor = gNoise[noiseIndex >> 16] * scale * cosf(fraction * (float)M_PI * 3 + freq);
		VectorMA(point, factor, vright, point);

		// Transform start into screen space
		ScreenTransform(point, screen);

		if (i != 0)
		{
			// build world-space normal to screen-space direction vector
			VectorSubtract(screen, screenLast, tmp);
			// we don't need Z, we're in screen space
			tmp[2] = 0;

			VectorNormalize(tmp);
			VectorScale(vup, tmp[0], normal);	// Build start along noraml line (normal is -y, x)
			VectorMA(normal, -tmp[1], vright, normal);

			// Make a wide line
			VectorMA(point, width, normal, last1);
			VectorMA(point, -width, normal, last2);

			vLast += vStep; // advance texture scroll (v axis only)
			tri_TexCoord2f(1, vLast);
			tri_Vertex3fv(last2);
			tri_TexCoord2f(0, vLast);
			tri_Vertex3fv(last1);
			c_particle_verts += 2;
		}

		if (count < MAX_BATCH_VERTS)
		{
			count += 2;
		}
		else
		{
			tri_End();
			tri_Begin(TRI_TRIANGLE_STRIP);
			c_particle_starts++;
			c_particle_verts += 2;
			count = 2;

			tri_TexCoord2f(1, vLast);
			tri_Vertex3fv(last2);
			tri_TexCoord2f(0, vLast);
			tri_Vertex3fv(last1);
		}

		VectorCopy(screen, screenLast);

		vLast = fmodf(vLast, 1.0f);
		noiseIndex += noiseStep;
	}

	tri_End();
}

/*
============
R_DrawDisk

Draw disk beams
============
*/
void R_DrawDisk( float* source, float* delta, float width, float scale, float freq, float speed, int segments )
{
	int				i, count;
	float			div, length, fraction, vLast, vStep;
	vec3_t			center, point;
	float			w;

	if (segments < 2)
		return;

	if (segments > NOISE_DIVISIONS)		// UNDONE: Allow more segments?
	{
		segments = NOISE_DIVISIONS;
	}

	length = Length(delta) * 0.01f;
	if (length < 0.5f)	// Don't lose all of the noise/texture on short beams
		length = 0.5f;

	div = 1.0f / (segments - 1);

	vStep = length * div;		// Texture length texels per space pixel

	// Scroll speed 3.5 -- initial texture position, scrolls 3.5/sec (1.0 is entire texture)
	vLast = fmodf(freq * speed, 1.0f);

	// Beam width
	w = freq * delta[2];

	tri_Brightness(1);
	tri_Begin(TRI_TRIANGLE_STRIP);
	c_particle_starts++;
	count = 2;

	for (i = 0; i < segments; i++)
	{
		VectorCopy(source, center);

		fraction = i * div;

		tri_TexCoord2f(1, vLast);
		tri_Vertex3fv(center);

		point[0] = source[0] + sinf(fraction * 2 * (float)M_PI) * w;
		point[1] = source[1] + cosf(fraction * 2 * (float)M_PI) * w;
		point[2] = source[2];

		tri_TexCoord2f(0, vLast);
		tri_Vertex3fv(point);
		c_particle_verts += 2;

		if (count < MAX_BATCH_VERTS)
		{
			count += 2;
		}
		else
		{
			tri_End();
			tri_Begin(TRI_TRIANGLE_STRIP);
			c_particle_starts++;
			c_particle_verts += 2;
			count = 2;

			vLast = fmodf(vLast, 1.0f);
			tri_TexCoord2f(1, vLast);
			tri_Vertex3fv(center);
			tri_TexCoord2f(0, vLast);
			tri_Vertex3fv(point);
		}

		vLast += vStep; // advance texture scroll (v axis only)
	}

	tri_End();
}

/*
==============
R_DrawCylinder

Draw cylinder beams (like apache explosion effect)
==============
*/
void R_DrawCylinder( float* source, float* delta, float width, float scale, float freq, float speed, int segments )
{
	int				i, count;
	float			div, length, fraction, vLast, vStep;
	vec3_t			top, bottom;

	if (segments < 2)
		return;

	if (segments > NOISE_DIVISIONS)		// UNDONE: Allow more segments?
	{
		segments = NOISE_DIVISIONS;
	}

	length = Length(delta) * 0.01f;

	// Don't lose all of the noise/texture on short beams
	if (length < 0.5f)
		length = 0.5f;

	div = 1.0f / (segments - 1);

	vStep = length * div;		// Texture length texels per space pixel

	vLast = fmodf(freq * speed, 1.0f);	// Scroll speed 3.5 -- initial texture position, scrolls 3.5/sec (1.0 is entire texture)

	tri_Begin(TRI_TRIANGLE_STRIP);
	c_particle_starts++;
	count = 2;

	for (i = 0; i < segments; i++)
	{
		fraction = i * div;

		top[0] = source[0] + sinf(fraction * 2 * (float)M_PI) * freq * delta[2];
		top[1] = source[1] + cosf(fraction * 2 * (float)M_PI) * freq * delta[2];
		top[2] = source[2] + width;

		bottom[0] = source[0] + sinf(fraction * 2 * (float)M_PI) * freq * (delta[2] + width);
		bottom[1] = source[1] + cosf(fraction * 2 * (float)M_PI) * freq * (delta[2] + width);
		bottom[2] = source[2] - width;

		tri_Brightness(0);
		tri_TexCoord2f(1, vLast);
		tri_Vertex3fv(top);
		tri_Brightness(1);
		tri_TexCoord2f(0, vLast);
		tri_Vertex3fv(bottom);
		c_particle_verts += 2;

		if (count < MAX_BATCH_VERTS)
		{
			count += 2;
			c_particle_verts += 2;
		}
		else
		{
			tri_End();
			tri_Begin(TRI_TRIANGLE_STRIP);
			c_particle_starts++;
			c_particle_verts += 2;
			count = 2;

			vLast = fmodf(vLast, 1.0f);
			tri_Brightness(0);
			tri_TexCoord2f(1, vLast);
			tri_Vertex3fv(top);
			tri_Brightness(1);
			tri_TexCoord2f(0, vLast);
			tri_Vertex3fv(bottom);
		}

		vLast += vStep; // advance texture scroll (v axis only)
	}

	tri_End();
}

/*
================
R_DrawBeamFollow

Draw beam that follows some entity
================
*/
void R_DrawBeamFollow( BEAM* pbeam, int localClient )
{
	particle_t* pNew = NULL;
	particle_t* pHead;

	vec3_t			delta;
	float			fraction;
	float			div;
	int				count;
	vec3_t			last1, last2, screen, screenLast, tmp, normal;

	R_FreeDeadParticles(&pbeam->particles, localClient);

	pHead = pbeam->particles;

	div = 0;
	if (pbeam->flags & FBEAM_STARTENTITY)
	{
		if (pHead)
		{
			VectorSubtract(pHead->org, pbeam->source, delta);
			div = Length(delta);
			if (div >= 32 && free_particles)
			{
				pNew = free_particles;
				free_particles = pNew->next;
			}
		}
		else if (free_particles)
		{
			pNew = free_particles;
			free_particles = pNew->next;
		}
	}

	if (pNew)
	{
		VectorCopy(pbeam->source, pNew->org);
		pNew->die = cl[localClient].time + pbeam->amplitude;
		VectorCopy(vec3_origin, pNew->vel);

		pbeam->die = cl[localClient].time + pbeam->amplitude;
		pNew->next = pHead;
		pbeam->particles = pNew;
		pHead = pNew;
	}

	if (!pHead)
	{
		return;
	}
	if (!pNew && div != 0)
	{
		VectorCopy(pbeam->source, delta);
		ScreenTransform(pbeam->source, screenLast);
		ScreenTransform(pHead->org, screen);
	}
	else if (pHead && pHead->next)
	{
		VectorCopy(pHead->org, delta);
		ScreenTransform(pHead->org, screenLast);
		ScreenTransform(pHead->next->org, screen);
		pHead = pHead->next;
	}
	else
	{
		return;
	}

	// Build world-space normal to screen-space direction vector
	VectorSubtract(screen, screenLast, tmp);
	// we don't need Z, we're in screen space
	tmp[2] = 0;
	VectorNormalize(tmp);
	VectorScale(vup, tmp[0], normal);	// Build point along noraml line (normal is -y, x)
	VectorMA(normal, -tmp[1], vright, normal);

	// Make a wide line
	VectorMA(delta, pbeam->width, normal, last1);
	VectorMA(delta, -pbeam->width, normal, last2);

	div = 1.0f / pbeam->amplitude;
	fraction = (pbeam->die - cl[localClient].time) * div;

	tri_Begin(TRI_TRIANGLE_STRIP);
	c_particle_starts++;
	c_particle_verts += 2;
	count = 2;

	tri_Brightness(fraction);
	tri_TexCoord2f(0, 0);
	tri_Vertex3fv(last1);
	tri_TexCoord2f(1, 0);
	tri_Vertex3fv(last2);

	for (; pHead; pHead = pHead->next)
	{
		// Transform start into screen space
		ScreenTransform(pHead->org, screen);
		// Build world-space normal to screen-space direction vector
		VectorSubtract(screen, screenLast, tmp);
		// we don't need Z, we're in screen space
		tmp[2] = 0;
		VectorNormalize(tmp);
		VectorScale(vup, tmp[0], normal);	// Build point along noraml line (normal is -y, x)
		VectorMA(normal, -tmp[1], vright, normal);

		// Make a wide line
		VectorMA(pHead->org, pbeam->width, normal, last1);
		VectorMA(pHead->org, -pbeam->width, normal, last2);

		if (pHead->next != NULL)
		{
			fraction = (pHead->die - cl[localClient].time) * div;
		}
		else
		{
			fraction = 0.0f;
		}

		tri_Brightness(fraction);
		tri_TexCoord2f(0, 1);
		tri_Vertex3fv(last1);
		tri_TexCoord2f(1, 1);
		tri_Vertex3fv(last2);

		if (count < MAX_BATCH_VERTS)
		{
			count += 2;
			c_particle_verts += 2;
		}
		else
		{
			tri_End();
			tri_Begin(TRI_TRIANGLE_STRIP);
			c_particle_starts++;
			c_particle_verts += 2;
			count = 2;

			tri_TexCoord2f(0, 1);
			tri_Vertex3fv(last1);
			tri_TexCoord2f(1, 1);
			tri_Vertex3fv(last2);
		}

		VectorCopy(screen, screenLast);
	}

	tri_End();

	// Drift popcorn trail if there is a velocity
	pHead = pbeam->particles;
	while (pHead)
	{
		VectorMA(pHead->org, cl[localClient].time - cl[localClient].oldtime, pHead->vel, pHead->org);
		pHead = pHead->next;
	}
}

/*
============
R_DrawRing

Draw beam ring
============
*/
void R_DrawRing( float* source, float* delta, float width, float amplitude, float freq, float speed, int segments, int localClient )
{
	int				i, j, noiseIndex, noiseStep, count;
	float			div, length, fraction, factor, vLast, vStep;
	vec3_t			last1, last2, point, screen, screenLast, tmp, normal;
	vec3_t			center, xaxis, yaxis, zaxis;
	float			radius, x, y, scale;

	if (segments < 2)
		return;

	VectorClear(screenLast);
	segments = segments * (float)M_PI;

	if (segments > NOISE_DIVISIONS * 8)		// UNDONE: Allow more segments?
	{
		segments = NOISE_DIVISIONS * 8;
	}

	length = Length(delta) * 0.01f * (float)M_PI;
	if (length < 0.5f)	// Don't lose all of the noise/texture on short beams
		length = 0.5f;

	div = 1.0f / (segments - 1);

	vStep = length * div / 8.0f;	// Texture length texels per space pixel

	vLast = fmodf(freq * speed, 1);	// Scroll speed 3.5 -- initial texture position, scrolls 3.5/sec (1.0 is entire texture)
	scale = amplitude * length / 8.0f;

	// Iterator to resample noise waveform (it needs to be generated in powers of 2)
	noiseStep = (int)(NOISE_DIVISIONS * div * 65536.0f) * 8;
	noiseIndex = 0;

	VectorScale(delta, 0.5f, delta);
	VectorAdd(source, delta, center);
	zaxis[0] = 0; zaxis[1] = 0; zaxis[2] = 1;

	VectorCopy(delta, xaxis);
	radius = Length(xaxis);

	// cull beamring
	// --------------------------------
	// Compute box center +/- radius
	last1[0] = radius;
	last1[1] = radius;
	last1[2] = scale;
	VectorAdd(center, last1, tmp);		// maxs
	VectorSubtract(center, last1, screen);	// mins

	if (!cl[localClient].worldmodel)
		return;

	// Is that box in PVS && frustum?
	if (!PVSNode(cl[localClient].worldmodel->nodes, screen, tmp, localClient) || R_CullBox(screen, tmp))
	{
		return;
	}

	yaxis[0] = xaxis[1]; yaxis[1] = -xaxis[0]; yaxis[2] = 0;
	VectorNormalize(yaxis);
	VectorScale(yaxis, radius, yaxis);

	j = segments / 8;

	tri_Begin(TRI_TRIANGLE_STRIP);
	c_particle_starts++;
	count = 2;

	for (i = 0; i < segments + 1; i++)
	{
		c_particle_verts += 2;

		fraction = i * div;
		x = sinf(fraction * 2 * (float)M_PI);
		y = cosf(fraction * 2 * (float)M_PI);

		point[0] = center[0] + xaxis[0] * x + yaxis[0] * y;
		point[1] = center[1] + xaxis[1] * x + yaxis[1] * y;
		point[2] = center[2] + xaxis[2] * x + yaxis[2] * y;

		// distort using noise
		factor = gNoise[(noiseIndex >> 16) & (NOISE_DIVISIONS - 1)] * scale;
		VectorMA(point, factor, vup, point);

		// Rotate the noise along the perpendicluar axis a bit to keep the bolt from looking diagonal
		factor = gNoise[(noiseIndex >> 16) & (NOISE_DIVISIONS - 1)] * scale;
		factor *= cosf(fraction * (float)M_PI * 24 + freq);
		VectorMA(point, factor, vright, point);

		// Transform start into screen space
		ScreenTransform(point, screen);

		if (i != 0)
		{
			// build world-space normal to screen-space direction vector
			VectorSubtract(screen, screenLast, tmp);
			// we don't need Z, we're in screen space
			tmp[2] = 0;
			VectorNormalize(tmp);
			VectorScale(vup, tmp[0], normal);	// Build point along noraml line (normal is -y, x)
			VectorMA(normal, -tmp[1], vright, normal);

			// Make a wide line
			VectorMA(point, width, normal, last1);
			VectorMA(point, -width, normal, last2);

			vLast += vStep;	// Advance texture scroll (v axis only)
			tri_TexCoord2f(1, vLast);
			tri_Vertex3fv(last2);
			tri_TexCoord2f(0, vLast);
			tri_Vertex3fv(last1);
		}

		if (count < MAX_BATCH_VERTS)
		{
			count += 2;
		}
		else
		{
			tri_End();
			tri_Begin(TRI_TRIANGLE_STRIP);
			c_particle_starts++;
			c_particle_verts += 2;
			count = 2;

			vLast = fmodf(vLast, 1.0f);
			tri_TexCoord2f(1, vLast);
			tri_Vertex3fv(last2);
			tri_TexCoord2f(0, vLast);
			tri_Vertex3fv(last1);
		}

		VectorCopy(screen, screenLast);

		noiseIndex += noiseStep;

		j--;
		if (j == 0 && amplitude != 0)
		{
			j = segments / 8;
			Noise(gNoise, NOISE_DIVISIONS);
		}
	}

	tri_End();
}

/*
============
ParticleLine
============
*/
void ParticleLine( float x1, float y1, float z1, float x2, float y2, float z2, int localClient )
{
	vec3_t	start, end;

	start[0] = x1;
	start[1] = y1;
	start[2] = z1;
	end[0] = x2;
	end[1] = y2;
	end[2] = z2;
	R_ShowLine(start, end, localClient);
}

/*
============
ParticleBox
============
*/
void ParticleBox( float* mins, float* maxs, int localClient )
{
	ParticleLine(mins[0], mins[1], mins[2], mins[0], maxs[1], mins[2], localClient);
	ParticleLine(maxs[0], mins[1], mins[2], maxs[0], maxs[1], mins[2], localClient);
	ParticleLine(mins[0], mins[1], mins[2], maxs[0], mins[1], mins[2], localClient);
	ParticleLine(mins[0], maxs[1], mins[2], maxs[0], maxs[1], mins[2], localClient);
	ParticleLine(mins[0], mins[1], maxs[2], mins[0], maxs[1], maxs[2], localClient);
	ParticleLine(maxs[0], mins[1], maxs[2], maxs[0], maxs[1], maxs[2], localClient);
	ParticleLine(mins[0], mins[1], maxs[2], maxs[0], mins[1], maxs[2], localClient);
	ParticleLine(mins[0], maxs[1], maxs[2], maxs[0], maxs[1], maxs[2], localClient);
	ParticleLine(mins[0], mins[1], mins[2], mins[0], mins[1], maxs[2], localClient);
	ParticleLine(mins[0], maxs[1], mins[2], mins[0], maxs[1], maxs[2], localClient);
	ParticleLine(maxs[0], maxs[1], mins[2], maxs[0], maxs[1], maxs[2], localClient);
	ParticleLine(maxs[0], mins[1], mins[2], maxs[0], mins[1], maxs[2], localClient);
}


/*
============
R_BeamCull

Cull beam by bbox
============
*/
int R_BeamCull( float* start, float* end, int pvsOnly, int localClient )
{
	vec3_t mins, maxs;
	int i;

	if (!cl[localClient].worldmodel)
		return 0;

	for (i = 0; i < 3; i++)
	{
		if (start[i] < end[i])
		{
			mins[i] = start[i];
			maxs[i] = end[i];
		}
		else
		{
			mins[i] = end[i];
			maxs[i] = start[i];
		}

		// Don't let it be zero sized
		if (mins[i] == maxs[i])
		{
			maxs[i] += 1;
		}
	}

	// Check bbox
	if (PVSNode(cl[localClient].worldmodel->nodes, mins, maxs, localClient))
	{
		if (pvsOnly || !R_CullBox(mins, maxs))
		{
			// Beam is visible
			return 1;
		}
	}

	// Beam is not visible
	return 0;
}

/*
============
R_BeamDraw

Draw all beam entities
============
*/
void R_BeamDraw( BEAM* pbeam, float frametime, int localClient )
{
	model_t* sprite;
	vec3_t	difference;

	if (pbeam->modelIndex < 0)
	{
		pbeam->die = cl[localClient].time;
		return;
	}

	sprite = cl[localClient].model_precache[pbeam->modelIndex];
	if (!sprite)
		return;

	if (pbeam->flags & FBEAM_SOLID)
		tri_RenderMode(kRenderNormal);
	else
		tri_RenderMode(kRenderTransAdd);

	// Update frequency
	pbeam->freq += frametime;

	// UNDONE: Do this differentially somehow?
	// Generate fractal noise
	gNoise[0] = 0;
	gNoise[NOISE_DIVISIONS] = 0;
	if (pbeam->amplitude != 0)
	{
		if (pbeam->flags & FBEAM_SINENOISE)
		{
			SineNoise(gNoise, NOISE_DIVISIONS);
		}
		else
		{
			Noise(gNoise, NOISE_DIVISIONS);
		}
	}

	// update end points
	if (pbeam->flags & (FBEAM_STARTENTITY | FBEAM_ENDENTITY))
	{
		if (pbeam->flags & FBEAM_STARTENTITY)
		{
			cl_entity_t* start;

			start = CL_ENTITY(BEAMENT_ENTITY(pbeam->startEntity), localClient);
			if (start->model && (!pbeam->pFollowModel || pbeam->pFollowModel == start->model))
			{
				float* attachmentPoint;

				attachmentPoint = R_GetAttachmentPoint(BEAMENT_ENTITY(pbeam->startEntity), BEAMENT_ATTACHMENT(pbeam->startEntity), localClient);
				VectorCopy(attachmentPoint, pbeam->source);

				pbeam->flags |= FBEAM_STARTVISIBLE;

				if (!pbeam->pFollowModel)
					pbeam->pFollowModel = start->model;
			}
			else
			{
				if (!(pbeam->flags & FBEAM_FOREVER))
					pbeam->flags &= ~FBEAM_STARTENTITY;
			}
		}

		if (pbeam->flags & FBEAM_ENDENTITY)
		{
			cl_entity_t* end;

			end = CL_ENTITY(BEAMENT_ENTITY(pbeam->endEntity), localClient);
			if (end->model)
			{
				float* attachmentPoint;

				attachmentPoint = R_GetAttachmentPoint(BEAMENT_ENTITY(pbeam->endEntity), BEAMENT_ATTACHMENT(pbeam->endEntity), localClient);
				VectorCopy(attachmentPoint, pbeam->target);

				pbeam->flags |= FBEAM_ENDVISIBLE;

				// If we've never seen the end entity, don't display
				if (!(pbeam->flags & FBEAM_ENDVISIBLE))
					return;
			}
			else
			{
				if (!(pbeam->flags & FBEAM_FOREVER))
				{
					pbeam->flags &= ~FBEAM_ENDENTITY;
					pbeam->die = cl[localClient].time;
				}
				return;
			}
		}

		if ((pbeam->flags & FBEAM_STARTENTITY) && (!(pbeam->flags & FBEAM_STARTVISIBLE)))
			return;

		// Compute segments from the new endpoints
		VectorSubtract(pbeam->target, pbeam->source, difference);
		VectorCopy(difference, pbeam->delta);

		if (pbeam->amplitude >= 0.50f)
			pbeam->segments = Length(pbeam->delta) * 0.25f + 3; // one per 4 pixels
		else
			pbeam->segments = Length(pbeam->delta) * 0.075f + 3; // one per 16 pixels
	}

	if ((pbeam->type != TE_BEAMPOINTS || R_BeamCull(pbeam->source, pbeam->target, FALSE, localClient))
		&& R_TriangleSpriteTexture(sprite, (int)(pbeam->frameRate * cl[localClient].time + pbeam->frame) % pbeam->frameCount))
	{
		if ((pbeam->flags & FBEAM_SINENOISE) && egon_amplitude.value > 0)
		{
			particle_t* p;
			vec3_t org, speed;
			float length;

			VectorMA(pbeam->target, sinf(pbeam->freq * 10.0f) * egon_amplitude.value * pbeam->amplitude, vup, org);
			VectorMA(org, cosf(pbeam->freq * 10.0f) * egon_amplitude.value * pbeam->amplitude, vright, org);

			VectorSubtract(pbeam->source, org, speed);
			length = Length(speed);
			if (length != 0)
				VectorScale(speed, 1000.0f / length, speed);

			p = R_TracerParticles(org, speed, length * 0.001f, localClient);
			if (p)
				p->color = 7;
		}

		// update life cycle
		pbeam->t = pbeam->freq + (pbeam->die - cl[localClient].time);
		if (pbeam->t != 0)
			pbeam->t = 1.0f - (pbeam->freq / pbeam->t);

		if (pbeam->flags & FBEAM_FADEIN)
			tri_Color4f(pbeam->r, pbeam->g, pbeam->b, pbeam->t * pbeam->brightness);
		else if (pbeam->flags & FBEAM_FADEOUT)
			tri_Color4f(pbeam->r, pbeam->g, pbeam->b, (1.0f - pbeam->t) * pbeam->brightness);
		else
			tri_Color4f(pbeam->r, pbeam->g, pbeam->b, pbeam->brightness);

		// Now draw the beam by type
		switch (pbeam->type)
		{
		// Beam between 2 selected points
		case TE_BEAMPOINTS:
			R_DrawSegs(pbeam->source, pbeam->delta, pbeam->width, pbeam->amplitude, pbeam->freq, pbeam->speed, pbeam->segments, pbeam->flags);
			break;

		// Screen-aligned beam ring, expands to max radius over lifetime
		case TE_BEAMTORUS:
			R_DrawTorus(pbeam->source, pbeam->delta, pbeam->width, pbeam->amplitude, pbeam->freq, pbeam->speed, pbeam->segments);
			break;

		// Disk that expands to max radius over lifetime
		case TE_BEAMDISK:
			R_DrawDisk(pbeam->source, pbeam->delta, pbeam->width, pbeam->amplitude, pbeam->freq, pbeam->speed, pbeam->segments);
			break;

		// Cylinder that expands to max radius over lifetime
		// Houndeye shockwave effect uses this to create blast circles
		case TE_BEAMCYLINDER:
			R_DrawCylinder(pbeam->source, pbeam->delta, pbeam->width, pbeam->amplitude, pbeam->freq, pbeam->speed, pbeam->segments);
			break;

		// Create a line of decaying beam segments until entity stops moving
		case TE_BEAMFOLLOW:
			R_DrawBeamFollow(pbeam, localClient);
			break;

		// Connect a beam ring to two entities
		case TE_BEAMRING:
			R_DrawRing(pbeam->source, pbeam->delta, pbeam->width, pbeam->amplitude, pbeam->freq, pbeam->speed, pbeam->segments, localClient);
			break;
		}
	}
}

/*
==============
R_BeamDrawList

Update beams created by temp entity system
==============
*/
void R_BeamDrawList( int localClient )
{
	float	frametime;
	BEAM* pbeam, * pkill;

	if (!gpActiveBeams[localClient] && cl_numbeamentities[localClient] == 0)
		return;

	frametime = cl[localClient].time - cl[localClient].oldtime;
	glDisable(GL_ALPHA_TEST);
	glDepthMask(GL_FALSE);
	tri_CullFace(TRI_NONE);

	for (;;)
	{
		pkill = gpActiveBeams[localClient];
		if (pkill && pkill->die < cl[localClient].time && !(pkill->flags & FBEAM_FOREVER))
		{
			gpActiveBeams[localClient] = pkill->next;
			pkill->next = gpFreeBeams[localClient];
			gpFreeBeams[localClient] = pkill;
			continue;
		}
		break;
	}

	for (pbeam = gpActiveBeams[localClient]; pbeam; pbeam = pbeam->next)
	{
		for (;;)
		{
			pkill = pbeam->next;
			if (pkill && pkill->die <= cl[localClient].time && !(pkill->flags & FBEAM_FOREVER))
			{
				pbeam->next = pkill->next;
				pkill->next = gpFreeBeams[localClient];
				gpFreeBeams[localClient] = pkill;
				continue;
			}
			break;
		}

		R_BeamDraw(pbeam, frametime, localClient);
	}

	R_DrawBeamEntList(frametime, localClient);

	glDepthMask(GL_TRUE);
	tri_CullFace(TRI_FRONT);
	tri_RenderMode(kRenderNormal);
}

/*
===============
R_ExtremeFunnel
===============
*/
void R_ExtremeFunnel( float* org, int reverse, int count, float* angles, int localClient )
{
	int			i, j, k;
	int			step, extent;
	particle_t* p;
	float		vel, scale;
	vec3_t		dir, dest;
	vec3_t		forward, right, up;
	float		flDist;

	AngleVectors(angles, forward, right, up);

	if (count == 255)
		step = 318;
	else if (count <= 0)
		step = 1;
	else
		step = count * 2;

	if (count == 1)
		extent = 2;
	else
		extent = count * 3;

	for (i = -extent; i <= extent; i += step)
	{
		for (j = -extent; j <= extent; j += step)
		{
			if (!free_particles)
				return;

			p = free_particles;
			free_particles = p->next;
			p->next = active_particles;
			active_particles = p;

			if (reverse)
			{
				for (k = 0; k < 3; k++)
					p->org[k] = org[k] + RandomFloat(-60, 60);

				dest[0] = p->org[0] + i + RandomFloat(-500, 500);
				dest[1] = p->org[1] + j + RandomFloat(-500, 500);
				dest[2] = p->org[2] + RandomFloat(-500, 0);

				scale = RandomFloat(0, 500);
				VectorMA(p->org, scale, forward, dest);
				scale = RandomFloat(-500, 500);
				VectorMA(dest, scale, right, dest);
				scale = RandomFloat(-500, 500);
				VectorMA(dest, scale, up, dest);

				// send particle heading to dest at a random speed
				VectorSubtract(dest, p->org, dir);

				vel = dest[2] / 8.0f;// velocity based on how far particle starts from org
			}
			else
			{
				p->org[0] = org[0] + i;
				p->org[1] = org[1] + j;
				p->org[2] = org[2] + RandomFloat(-800, 800);

				// send particle heading to dest at a random speed
				VectorSubtract(org, p->org, dir);

				vel = p->org[2] / 8.0f;// velocity based on how far particle starts from org
			}

			p->type = pt_static;
			p->color = 244;
			p->packedColor = 0;

			flDist = VectorNormalize(dir);	// save the distance

			if (vel < 64)
			{
				vel = 64;
			}

			vel += RandomFloat(64, 178);
			VectorScale(dir, vel, p->vel);

			// die right when you get there
			p->die = cl[localClient].time + (flDist / vel);
		}
	}
}

#if !HLGBX_PS2GL
glbatch_t	r_beamverts;
vec3_t		r_beamcolor;

/*
================
R_BeginBeamStrip
================
*/
static inline void R_BeginBeamStrip( void )
{
	gl_clientarrays = 1;
	gl_primitive = GS_PRIM_TRIANGLE_STRIP;
	gl_vertexpointer = r_beamverts.positions[r_beamverts.buffer];
	gl_colorpointer = r_beamverts.colors[r_beamverts.buffer];
	gl_texcoordpointer = r_beamverts.texcoords[r_beamverts.buffer];

	r_beamverts.position = (float*)GL_UNCACHED(gl_vertexpointer);
	r_beamverts.color = (float*)GL_UNCACHED(gl_colorpointer);
	r_beamverts.texcoord = (float*)GL_UNCACHED(gl_texcoordpointer);
	r_beamverts.numverts = 2;

	c_particle_starts++;
	c_particle_verts += 2;
}

/*
================
R_DrawBeamSeg
================
*/
void R_DrawBeamSeg( float* vLast, float* point, float* screenLast, float brightness, float width, float vStep )
{
	vec3_t			last1, last2, screen, tmp, normal, color;

	ScreenTransform(point, screen);

	// build world-space normal to screen-space direction vector
	VectorSubtract(screen, screenLast, tmp);

	// we don't need Z, we're in screen space
	tmp[2] = 0;

	VectorNormalize(tmp);
	VectorScale(vup, tmp[0], normal);	// Build start along noraml line (normal is -y, x)
	VectorMA(normal, -tmp[1], vright, normal);

	*vLast += vStep;	// advance texture scroll (v axis only)

	// Make a wide line
	VectorMA(point, width, normal, last1);
	VectorMA(point, -width, normal, last2);

	VectorScale(r_beamcolor, brightness, color);

	GL_BatchVertex(&r_beamverts, 0, *vLast, color, 1, last1);
	GL_BatchVertex(&r_beamverts, 1, *vLast, color, 1, last2);

	if (r_beamverts.numverts < MAX_BATCH_VERTS)
	{
		r_beamverts.numverts += 2;
		c_particle_verts += 2;
	}
	else
	{
		gl_numverts = r_beamverts.numverts;
		GL_DrawArrays(GL_ARRAYS_FLOAT4);
		r_beamverts.buffer = !r_beamverts.buffer;

		R_BeginBeamStrip();

		*vLast = fmodf(*vLast, 1.0f);
		GL_BatchVertex(&r_beamverts, 0, *vLast, color, 1, last1);
		GL_BatchVertex(&r_beamverts, 1, *vLast, color, 1, last2);
	}

	VectorCopy(screen, screenLast);
}

/*
================
R_DrawBeamSegs
================
*/
void R_DrawBeamSegs( float* source, float* delta, float width, float scale, float freq, float speed, int segments, int flags )
{
	int				i, noiseIndex, noiseStep;
	float			div, length, fraction, factor, vLast, vStep, brightness;
	vec3_t			last1, last2, point, screen, screenLast, tmp, normal, color;

	if (segments < 2)
		return;

	r_beamcolor[0] = gGlR * gGlW;
	r_beamcolor[1] = gGlG * gGlW;
	r_beamcolor[2] = gGlB * gGlW;

	GL_UploadCurrentTexture();

	if (segments > NOISE_DIVISIONS)		// UNDONE: Allow more segments?
	{
		segments = NOISE_DIVISIONS;
	}

	length = Length(delta) * 0.01f;

	// Don't lose all of the noise/texture on short beams
	if (length < 0.5f)
		length = 0.5f;

	div = 1.0f / (segments - 1);

	vStep = length * div;	// Texture length texels per space pixel

	vLast = fmodf(freq * speed, 1);	// Scroll speed 3.5 -- initial texture position, scrolls 3.5/sec (1.0 is entire texture)

	if (flags & FBEAM_SINENOISE)
	{
		if (segments < 16)
			segments = 16;

		scale *= 100;
		length = segments * (1.0f / 10);
	}
	else
	{
		scale *= length;
	}

	ScreenTransform(source, screenLast);
	VectorMA(source, div, delta, point);
	ScreenTransform(point, screen);

	// build world-space normal to screen-space direction vector
	VectorSubtract(screen, screenLast, tmp);
	// we don't need Z, we're in screen space
	tmp[2] = 0;
	VectorNormalize(tmp);
	VectorScale(vup, tmp[0], normal);	// Build start along noraml line (normal is -y, x)
	VectorMA(normal, -tmp[1], vright, normal);

	// Make a wide line
	VectorMA(source, width, normal, last1);
	VectorMA(source, -width, normal, last2);

	// Iterator to resample noise waveform (it needs to be generated in powers of 2)
	noiseStep = (int)((float)NOISE_DIVISIONS * div * 65536.0f);
	noiseIndex = noiseStep;

	// Sine noise beams have different length calculations
	if (flags & FBEAM_SINENOISE)
	{
		noiseIndex = 0;
	}

	brightness = 1.0f;
	if (flags & FBEAM_SHADEIN)
		brightness = 0.0f;

	R_BeginBeamStrip();

	VectorScale(r_beamcolor, brightness, color);
	GL_BatchVertex(&r_beamverts, 0, vLast, color, 1, last1);
	GL_BatchVertex(&r_beamverts, 1, vLast, color, 1, last2);

	for (i = 1; i < segments; i++)
	{
		fraction = i * div;

		if (flags & FBEAM_SHADEIN)
			brightness = fraction;
		else
			brightness = 1.0f - fraction;

		VectorMA(source, fraction, delta, point);

		// Distort using noise
		if (scale != 0)
		{
			factor = gNoise[noiseIndex >> 16] * scale;

			if (flags & FBEAM_SINENOISE)
			{
				VectorMA(point, factor * sinf(fraction * (float)M_PI * length + freq), vup, point);
				// rotate the noise along the perpendicluar axis a bit to keep the bolt from looking diagonal
				VectorMA(point, factor * cosf(fraction * (float)M_PI * length + freq), vright, point);
			}
			else
			{
				VectorMA(point, factor, vup, point);
				VectorMA(point, factor * cosf(fraction * (float)M_PI * 3.0f + freq), vright, point);
			}

			noiseIndex += noiseStep;
		}

		R_DrawBeamSeg(&vLast, point, screenLast, brightness, width, vStep);
	}

	gl_numverts = r_beamverts.numverts;
	if (gl_numverts > 2)
	{
		GL_DrawArrays(GL_ARRAYS_FLOAT4);
		r_beamverts.buffer = !r_beamverts.buffer;
	}

	gl_clientarrays = 0;
}
#endif
