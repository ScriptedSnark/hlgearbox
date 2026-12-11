// protocol.c

#include "protocol.h"

int		PF_COMMAND;
int		PF_MODEL;
int		PF_SEQUENCE;
int		PF_GAITSEQUENCE;
int		PF_MSEC;
int		PF_VELOCITYXY;
int		PF_WEAPONMODEL;
int		PF_MOREBITS;
int		PF_LONGMODEL;
int		PF_LONGWEAPON;
int		PF_VELOCITYZ;
int		PF_PING;
int		PF_EFFECTS;
int		PF_FRAMERATE;
int		PF_BASEVELOCITY;
int		PF_EVENMOREBITS;
int		PF_CONTROLLER1;
int		PF_CONTROLLER2;
int		PF_CONTROLLER3;
int		PF_CONTROLLER4;
int		PF_BLENDING1;
int		PF_BLENDING2;
int		PF_BODY;
int		PF_YETMOREBITS;
int		PF_SKINNUM;
int		PF_FRICTION;
int		PF_RENDER;
int		PF_DEAD;
int		PF_MOVETYPE;
int		PF_VELOCITY1;
int		PF_VELOCITY2;
int		PF_GIB;
int		PF_NOGRAV;

int		PFL_ONTRAIN;
int		PFL_DUCKING;
int		PFL_FROZEN;
int		PFL_SPECTATOR;
int		PFL_WATERJUMP;

/*
==================
Protocol_InitBits

==================
*/
void Protocol_InitBits( int version )
{
	if (version == 35)
	{
		PF_MSEC				= (1 << 0);
		PF_COMMAND			= (1 << 1);
		PF_VELOCITY1		= (1 << 2);
		PF_VELOCITY2		= (1 << 3);
		PF_VELOCITYZ		= (1 << 4);
		PF_MODEL			= (1 << 5);
		PF_SKINNUM			= (1 << 6);
		PF_EFFECTS			= (1 << 7);
		PF_WEAPONMODEL		= (1 << 8);
		PF_DEAD				= (1 << 9);
		PF_GIB				= (1 << 10);
		PF_NOGRAV			= (1 << 11);
		PF_MOVETYPE			= (1 << 12);
		PF_SEQUENCE			= (1 << 13);
		PF_RENDER			= (1 << 14);
		PF_FRAMERATE		= (1 << 15);
		PF_BODY				= (1 << 16);
		PF_CONTROLLER1		= (1 << 17);
		PF_CONTROLLER2		= (1 << 18);
		PF_CONTROLLER3		= (1 << 19);
		PF_CONTROLLER4		= (1 << 20);
		PF_BLENDING1		= (1 << 21);
		PF_BLENDING2		= (1 << 22);
		PF_BASEVELOCITY		= (1 << 23);
		PF_FRICTION			= (1 << 24);
		PF_PING				= (1 << 25);
		PF_GAITSEQUENCE		= (1 << 26);
	}
	else
	{
		PF_COMMAND			= (1 << 0);
		PF_MODEL			= (1 << 1);
		PF_SEQUENCE			= (1 << 2);
		PF_GAITSEQUENCE		= (1 << 3);
		PF_MSEC				= (1 << 4);
		PF_VELOCITYXY		= (1 << 5);
		PF_WEAPONMODEL		= (1 << 6);
		PF_MOREBITS			= (1 << 7);
		PF_LONGMODEL		= (1 << 8);
		PF_LONGWEAPON		= (1 << 9);
		PF_VELOCITYZ		= (1 << 10);
		PF_PING				= (1 << 11);
		PF_EFFECTS			= (1 << 12);
		PF_FRAMERATE		= (1 << 13);
		PF_BASEVELOCITY		= (1 << 14);
		PF_EVENMOREBITS		= (1 << 15);
		PF_CONTROLLER1		= (1 << 16);
		PF_CONTROLLER2		= (1 << 17);
		PF_CONTROLLER3		= (1 << 18);
		PF_CONTROLLER4		= (1 << 19);
		PF_BLENDING1		= (1 << 20);
		PF_BLENDING2		= (1 << 21);
		PF_BODY				= (1 << 22);
		PF_YETMOREBITS		= (1 << 23);
		PF_SKINNUM			= (1 << 24);
		PF_FRICTION			= (1 << 25);
		PF_RENDER			= (1 << 26);
		PF_DEAD				= (1 << 27);
		PF_MOVETYPE			= (1 << 28);

		PFL_ONTRAIN			= (1 << 0);
		PFL_DUCKING			= (1 << 1);
		PFL_FROZEN			= (1 << 2);
		PFL_SPECTATOR		= (1 << 3);
		PFL_WATERJUMP		= (1 << 4);
	}
}
