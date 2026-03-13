#ifndef PROTOCOL_H
#define PROTOCOL_H

#define MAX_CLIENTS 3

#define PROTOCOL_VERSION 40

#define S2C_CHALLENGE 'A'
#define S2C_CONNECTION 'B'
#define S2C_CONNREJECT '9'
#define PROTOCOL_AUTHCERTIFICATE 1
#define PROTOCOL_HASHEDCDKEY 2
#define A2A_PING 'i'
#define A2A_ACK 'j'
#define A2C_PRINT 'l'

#define clc_nop 1
#define clc_move 3
#define clc_stringcmd 4
#define clc_delta 5
#define clc_upload 7
#define clc_resourcelist 8

#define svc_nop 1
#define svc_disconnect 2
#define svc_updatestat 3
#define svc_setview 5
#define svc_time 7
#define svc_print 8
#define svc_stufftext 9
#define svc_setangle 10
#define svc_serverinfo 11
#define svc_lightstyle 12
#define svc_updateuserinfo 13
#define svc_clientdata 15
#define svc_damage 19
#define svc_setpause 24
#define svc_signonnum 25
#define svc_centerprint 26
#define svc_killedmonster 27
#define svc_foundsecret 28
#define svc_intermission 30
#define svc_finale 31
#define svc_cdtrack 32
#define svc_cutscene 34
#define svc_addangle 38
#define svc_newusermsg 39
#define svc_packetentities 41
#define svc_deltapacketentities 42
#define svc_playerinfo 43
#define svc_resourcelist 45
#define svc_newmovevars 46
#define svc_nextupload 47
#define svc_resourcerequest 48
#define svc_crosshairangle 50
#define svc_soundfade 51
#define svc_clientmaxspeed 52
#define svc_skippedupdate 53

#define SU_VIEWHEIGHT	(1<<0)
#define SU_IDEALPITCH	(1<<1)
#define SU_PUNCH1	(1<<2)
#define SU_VELOCITY1	(1<<5)
#define SU_WEAPONS	(1<<8)
#define SU_ITEMS	(1<<9)
#define SU_ONGROUND	(1<<10)
#define SU_INWATER	(1<<11)
#define SU_FULLYINWATER	(1<<15)

#define DEFAULT_VIEWHEIGHT 22
#define MAX_CL_STATS 32
#define STAT_HEALTH 0
#define STAT_WEAPON 2

#define CM_ANGLE1	(1<<0)
#define CM_ANGLE2	(1<<1)
#define CM_ANGLE3	(1<<2)
#define CM_FORWARD	(1<<3)
#define CM_SIDE		(1<<4)
#define CM_UP		(1<<5)
#define CM_BUTTONS	(1<<6)
#define CM_IMPULSE	(1<<7)

typedef struct usercmd_s
{
	unsigned char msec;
	float angles[3];
	float forwardmove;
	float sidemove;
	float upmove;
	unsigned char lightlevel;
	unsigned short buttons;
	unsigned char impulse;
} usercmd_t;

#endif
