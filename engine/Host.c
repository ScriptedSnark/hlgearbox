#include "host.h"

int host_numclients = 1;
int host_initialized;
int isDedicated;
float host_frametime;
float realtime;
float oldrealtime;

cvar_t fps_single = { "fps_single", "72.0" };
cvar_t host_framerate = { "host_framerate", "0" };

int Host_FilterTime( float time )
{
	float fps = fps_single.value;
	float frametime;

	realtime += time;
	if ( fps >= 0.1f )
	{
		if ( fps > 72.0f )
			fps = 72.0f;
	}
	else
		fps = 0.1f;
	frametime = realtime - oldrealtime;
	if ( frametime < 1.0f / fps )
		return 0;

	oldrealtime = realtime;
	host_frametime = frametime;
	if ( host_framerate.value > 0.0f )
		host_frametime = host_framerate.value;
	else
	{
		if ( host_frametime > 0.1f )
			host_frametime = 0.1f;
		if ( host_frametime < 0.001f )
			host_frametime = 0.001f;
	}
	return 1;
}
