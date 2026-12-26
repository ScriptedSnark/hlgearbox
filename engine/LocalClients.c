// LocalClients.c

#include "cvardef.h"
#include "client.h"
#include "cl_input.h"
#include "host.h"
#include "../Gbx/Jade/String.h"

#include <stdio.h>

cvar_t	name_template = { "NoName", "unnamed", FCVAR_ARCHIVE | FCVAR_USERINFO | FCVAR_PRINTABLEONLY | FCVAR_LOCALCLIENT };
cvar_t	model_template = { "model", "", FCVAR_ARCHIVE | FCVAR_USERINFO | FCVAR_LOCALCLIENT };
cvar_t	m_pitch_template = { "m_pitch", "0.022", FCVAR_CONFIG | FCVAR_LOCALCLIENT };
cvar_t	m_yaw_template = { "m_yaw", "0.022", FCVAR_CONFIG | FCVAR_LOCALCLIENT };
cvar_t	m_forward_template = { "m_forward", "1", FCVAR_CONFIG | FCVAR_LOCALCLIENT };
cvar_t	m_side_template = { "m_side", "0.8", FCVAR_CONFIG | FCVAR_LOCALCLIENT };
cvar_t	sensitivity_template = { "sensitivity", "10", FCVAR_CONFIG };
cvar_t	vibratePlayer_template = { "vibratePlayer", "1", FCVAR_CONFIG };
cvar_t	smallAnalogZone_template = { "smallAnalogZone", "0.85", FCVAR_CONFIG };
cvar_t	joyyawsensitivity_template = { "joyyawsensitivity", "-1.0", FCVAR_CONFIG };
cvar_t	joypitchsensitivity_template = { "joypitchsensitivity", "1.0", FCVAR_CONFIG };

int		host_numclients = 1;

cvar_t	cl_name[MAX_LOCAL_CLIENTS];
cvar_t	m_yaw[MAX_LOCAL_CLIENTS];
cvar_t	joypitchsensitivity[MAX_LOCAL_CLIENTS];
cvar_t	m_forward[MAX_LOCAL_CLIENTS];
cvar_t	smallAnalogZone[MAX_LOCAL_CLIENTS];
cvar_t	m_pitch[MAX_LOCAL_CLIENTS];
cvar_t	cl_model[MAX_LOCAL_CLIENTS];
cvar_t	joyyawsensitivity[MAX_LOCAL_CLIENTS];
cvar_t	vibratePlayer[MAX_LOCAL_CLIENTS];
cvar_t	sensitivity[MAX_LOCAL_CLIENTS];
cvar_t	m_side[MAX_LOCAL_CLIENTS];

/*
=====================
LocalClients_InitCvars
=====================
*/
void LocalClients_InitCvars( void )
{
	int		i;
	char	name[256];

	for (i = 0; i < MAX_LOCAL_CLIENTS; i++)
	{
		m_pitch[i] = m_pitch_template;
		sprintf(name, "m_pitch_%d", i);
		m_pitch[i].name = Jade_CloneString(name);
		m_pitch[i].flags |= i << 16;

		m_yaw[i] = m_yaw_template;
		sprintf(name, "m_yaw_%d", i);
		m_yaw[i].name = Jade_CloneString(name);
		m_yaw[i].flags |= i << 16;

		m_forward[i] = m_forward_template;
		sprintf(name, "m_forward_%d", i);
		m_forward[i].name = Jade_CloneString(name);
		m_forward[i].flags |= i << 16;

		m_side[i] = m_side_template;
		sprintf(name, "m_side_%d", i);
		m_side[i].name = Jade_CloneString(name);
		m_side[i].flags |= i << 16;

		sensitivity[i] = sensitivity_template;
		sprintf(name, "sensitivity_%d", i);
		sensitivity[i].name = Jade_CloneString(name);
		sensitivity[i].flags |= i << 16;

		cl_name[i] = name_template;
		sprintf(name, "name_%d", i);
		cl_name[i].name = Jade_CloneString(name);
		cl_name[i].flags |= i << 16;

		sprintf(name, "%s_%d", model_template.name, i);
		cl_model[i] = model_template;
		cl_model[i].name = Jade_CloneString(name);
		cl_model[i].flags |= i << 16;

		sprintf(name, "%s_%d", vibratePlayer_template.name, i);
		vibratePlayer[i] = vibratePlayer_template;
		vibratePlayer[i].name = Jade_CloneString(name);

		sprintf(name, "%s_%d", smallAnalogZone_template.name, i);
		smallAnalogZone[i] = smallAnalogZone_template;
		smallAnalogZone[i].name = Jade_CloneString(name);

		sprintf(name, "%s_%d", joyyawsensitivity_template.name, i);
		joyyawsensitivity[i] = joyyawsensitivity_template;
		joyyawsensitivity[i].name = Jade_CloneString(name);

		sprintf(name, "%s_%d", joypitchsensitivity_template.name, i);
		joypitchsensitivity[i] = joypitchsensitivity_template;
		joypitchsensitivity[i].name = Jade_CloneString(name);
	}
}
