// protocol.h -- communications protocols
#ifndef PROTOCOL_H
#define PROTOCOL_H

#define	PROTOCOL_VERSION	40

#define DEFAULT_MASTER_ADDRESS "half-life.east.won.net:27010"

#define	PORT_MASTER		27010       // Default master port

#define HB_TIMEOUT 15

//=========================================

// out of band message id bytes

// M = master, S = server, C = client, A = any
// the second character will allways be \n if the message isn't a single
// byte long (?? not true anymore?)

// Server is sending heartbeat to Server Master
#define	S2M_HEARTBEAT			'a'	// + challeange + sequence + active + #channels + channels
// Server is ending current game
#define	S2M_SHUTDOWN			'b' // no params

// Generic Ping Request
#define A2A_PING				'i'	// respond with an A2A_ACK

// Generic Ack
#define A2A_ACK					'j'	// general acknowledgement without info

// Print to client console.
#define	A2C_PRINT				'l'	// print a message on client

// Another user is requesting a challenge value from this machine
#define A2A_GETCHALLENGE		'q'	// Request challenge # from another machine

// Client connection is initiated by requesting a challenge value
//  the server sends this value back
#define S2C_CHALLENGE			'A'	// + challenge value

// Send a userid, client remote address, is this server secure and engine build number
#define S2C_CONNECTION			'B'

// Special protocol for rejected connections.
#define S2C_CONNREJECT			'9'	// + reason

// Special protocol for bad passwords.
#define S2C_BADPASSWORD			'8'	// + reason

#define A2M_GET_SERVERS			'c'
#define A2M_GET_SERVERS_BATCH	'e'		// + in532 uniqueID (-1 for first batch)
#define A2M_GET_MOTD			'g'		// no params
#define A2M_GETACTIVEMODS		'x'		// + string Request to master to provide mod statistics.  "1" for first mod.
#define M2A_SERVERS				'd'		// HLMaster response with full server list
#define M2A_SERVER_BATCH		'f'		// + int32 next uniqueID( -1 for last batch ) + 6 byte IP/Port list.
#define M2A_MOTD				'h'		// MOTD response HLMaster
#define M2A_ACTIVEMODS			'y'		// response:  modname\r\nusers\r\nservers

#define PROTOCOL_AUTHCERTIFICATE 0x01   // Connection from client is using a WON authenticated certificate
#define PROTOCOL_HASHEDCDKEY     0x02    // Connection from client is using hashed CD key because WON comm. channel was unreachable

//==================
// note that there are some defs.qc that mirror to these numbers
// also related to svc_strings[] in cl_parse
//==================

//
// server to client
//
#define	svc_nop					1
#define	svc_disconnect			2
#define svc_updatestat			3		// [byte] [long]
#define	svc_version				4		// [long] server version
#define	svc_setview				5		// [short] entity number
#define svc_sound				6		// <see code>
#define	svc_time				7		// [float] server time
#define	svc_print				8		// [string] null terminated string
#define	svc_stufftext			9		// [string] stuffed into client's console buffer
											// the string should be \n terminated
#define	svc_setangle			10		// [angle3] set the view angle to this absolute value
#define	svc_serverinfo			11		// [long] version
											// [string] signon string
											// [string]..[0]model cache
											// [string]...[0]sounds cache
#define	svc_lightstyle			12		// [byte] [string]
#define svc_updateuserinfo		13		// [byte] slot [long] uid [string] userinfo
#define	svc_clientdata			15		// <shortbits + data>
#define svc_stopsound			16		// <see code>
#define	svc_particle			18		// [vec3] <variable>
#define	svc_damage				19
#define svc_spawnstatic			20
#define svc_spawnbaseline		22
#define svc_temp_entity			23
#define svc_setpause			24
#define svc_signonnum			25		// [byte]  used for the signon sequence
#define svc_centerprint			26		// [string] to put in center of the screen
#define svc_killedmonster		27
#define svc_foundsecret			28
#define svc_spawnstaticsound	29		// [coord3] [byte] samp [byte] vol [byte] aten
#define svc_intermission		30		// [string] music
#define svc_finale				31		// [string] music [string] text
#define	svc_cdtrack				32		// [byte] track [byte] looptrack
#define svc_restore				33
#define svc_cutscene			34
#define svc_weaponanim			35		// [byte]iAnim [byte]body
#define svc_decalname			36		// [byte] index [string] name
#define svc_roomtype			37		// [byte] roomtype (dsp effect)
#define svc_addangle			38		// [angle3] set the view angle to this absolute value
#define svc_newusermsg			39
#define svc_download			40
#define	svc_packetentities		41		// [...]  Non-delta compressed entities
#define	svc_deltapacketentities	42		// [...]  Delta compressed entities
#define svc_playerinfo			43
#define	svc_choke				44		// # of packets held back on channel because too much data was flowing.
#define svc_resourcelist		45
#define svc_newmovevars			46
#define svc_nextupload			47
#define svc_resourcerequest		48
#define svc_customization		49
#define svc_crosshairangle		50		// [char] pitch * 5 [char] yaw * 5
#define svc_soundfade			51      // char percent, char holdtime, char fadeouttime, char fadeintime
#define svc_clientmaxspeed		52
#define svc_skippedupdate		53
#define svc_lastmsg				53

//
// client to server
//
#define clc_nop					1		// used to pad messages, ignored by the server entirely
#define	clc_move				3		// [[usercmd_t]
#define	clc_stringcmd			4		// [string] message
#define	clc_delta				5		// [byte] sequence number, requests delta compression of message
#define clc_tmove				6		// teleport request, spectator only
#define clc_upload				7		// teleport request, spectator only
#define clc_resourcelist		8

//==============================================


#define	SU_VIEWHEIGHT	(1<<0)
#define	SU_IDEALPITCH	(1<<1)
#define	SU_PUNCH1		(1<<2)
#define	SU_VELOCITY1	(1<<5)
#define	SU_WEAPONS		(1<<8)
#define	SU_ITEMS		(1<<9)
#define	SU_ONGROUND		(1<<10)		// no data follows, the bit is it
#define	SU_INWATER		(1<<11)		// no data follows, the bit is it
#define	SU_FULLYINWATER	(1<<15)

// defaults for clientinfo messages
#define	DEFAULT_VIEWHEIGHT	22

#define	MAX_CL_STATS	32
#define	STAT_HEALTH		0
#define	STAT_WEAPON		2

//==============================================

// if the high bit of the client to server byte is set, the low bits are
// client move cmd bits
// ms and angle2 are allways sent, the others are optional
#define	CM_ANGLE1 	(1<<0)
#define	CM_ANGLE2 	(1<<1)
#define	CM_ANGLE3 	(1<<2)
#define	CM_FORWARD	(1<<3)
#define	CM_SIDE		(1<<4)
#define	CM_UP		(1<<5)
#define	CM_BUTTONS	(1<<6)
#define	CM_IMPULSE	(1<<7)

//==============================================

// sound flags
#define	SND_VOLUME			(1<<0)		// send volume
#define	SND_ATTENUATION		(1<<1)		// send attenuation
#define SND_LARGE_INDEX		(1<<2)		// send sound number as short instead of byte
#define SND_PITCH			(1<<3)		// send pitch
#define SND_SENTENCE		(1<<4)		// set if sound num is actually a sentence num
#define SND_STOP			(1<<5)		// duplicated in dlls/util.h stop sound
#define SND_CHANGE_VOL		(1<<6)		// duplicated in dlls/util.h change sound vol
#define SND_CHANGE_PITCH	(1<<7)		// duplicated in dlls/util.h change sound pitch
#define SND_SPAWNING		(1<<8)		// duplicated in dlls/util.h we're spawing, used in some cases for ambients

#define DEFAULT_SOUND_PACKET_VOLUME			255
#define DEFAULT_SOUND_PACKET_ATTENUATION	1.0f
#define DEFAULT_SOUND_PACKET_PITCH			100

//==============================================

// Message send destination flags
#define MSG_FL_NONE				0		// No flags
#define MSG_FL_PVS				(1<<0)	// Send to PVS
#define MSG_FL_PAS				(1<<1)	// Send to PAS

/*
==========================================================

ELEMENTS COMMUNICATED ACROSS THE NET

==========================================================
*/

#define	MAX_CLIENTS		3

#define	MAX_LIGHTSTYLES	64

typedef struct usercmd_s
{
	unsigned char	msec;	// Duration in ms of command

	float	angles[3];		// Command view angles.

// intended velocities
	float	forwardmove;    // Forward velocity.
	float	sidemove;       // Sideways velocity.
	float	upmove;         // Upward velocity.
	unsigned char	lightlevel;	// Light level at spot where we are standing.
	unsigned short	buttons;	// Attack buttons
	unsigned char	impulse;	// Impulse command issued.
} usercmd_t;

#ifdef __cplusplus
extern "C" {
#endif

extern int PF_COMMAND;
extern int PF_MODEL;
extern int PF_SEQUENCE;
extern int PF_GAITSEQUENCE;
extern int PF_MSEC;
extern int PF_VELOCITYXY;
extern int PF_WEAPONMODEL;
extern int PF_MOREBITS;
extern int PF_LONGMODEL;
extern int PF_LONGWEAPON;
extern int PF_VELOCITYZ;
extern int PF_PING;
extern int PF_EFFECTS;
extern int PF_FRAMERATE;
extern int PF_BASEVELOCITY;
extern int PF_EVENMOREBITS;
extern int PF_CONTROLLER1;
extern int PF_CONTROLLER2;
extern int PF_CONTROLLER3;
extern int PF_CONTROLLER4;
extern int PF_BLENDING1;
extern int PF_BLENDING2;
extern int PF_BODY;
extern int PF_YETMOREBITS;
extern int PF_SKINNUM;
extern int PF_FRICTION;
extern int PF_RENDER;
extern int PF_DEAD;
extern int PF_MOVETYPE;
extern int PF_VELOCITY1;
extern int PF_VELOCITY2;
extern int PF_GIB;
extern int PF_NOGRAV;

extern int PFL_ONTRAIN;
extern int PFL_DUCKING;
extern int PFL_FROZEN;
extern int PFL_SPECTATOR;
extern int PFL_WATERJUMP;

void Protocol_InitBits( int version );

#ifdef __cplusplus
}
#endif

#endif // PROTOCOL_H
