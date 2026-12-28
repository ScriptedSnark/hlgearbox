// common.c -- misc functions used in client and server

typedef float vec3_t[3];
#include "const.h"
#include "common.h"
#include "cmd.h"
#include "console.h"
#include "custom.h"
#include "cvar.h"
#include "mathlib.h"
#include "protocol.h"
#include "sys.h"
#include "zone.h"
#include "../Gbx/Kernel.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

int		com_ignorecolons = FALSE;  // YWB:  Ignore colons as token separators in COM_Parse

cvar_t	registered = { "registered", "0" };
cvar_t	cmdline = { "cmdline", "0", FCVAR_SERVER };

#define	MAX_NUM_ARGVS	50
#define	NUM_SAFE_ARGVS	7

static char* largv[MAX_NUM_ARGVS + NUM_SAFE_ARGVS + 1];
static char* argvdummy = " ";

static char* safeargvs[NUM_SAFE_ARGVS] =
{
	"-stdvid", "-nolan", "-nosound", "-nocdaudio", "-nojoy", "-nomouse", "-dibonly"
};

#define	CMDLINE_LENGTH	256

char	com_cmdline[CMDLINE_LENGTH];

char	com_token[MAX_COM_TOKEN];
int		com_argc;
char** com_argv;

int		net_protocol = PROTOCOL_VERSION;

int		gfExtendedError;
char	gszDisconnectReason[256];

//============================================================================


// ClearLink is used for new headnodes
void ClearLink( link_t* l )
{
	l->prev = l->next = l;
}

void RemoveLink( link_t* l )
{
	l->next->prev = l->prev;
	l->prev->next = l->next;
}

void InsertLinkBefore( link_t* l, link_t* before )
{
	l->next = before;
	l->prev = before->prev;
	l->prev->next = l;
	l->next->prev = l;
}

void InsertLinkAfter( link_t* l, link_t* after )
{
	l->next = after->next;
	l->prev = after;
	l->prev->next = l;
	l->next->prev = l;
}

/*
============================================================================

					LIBRARY REPLACEMENT FUNCTIONS

============================================================================
*/

/*
============
Q_memset
============
*/
void Q_memset( void* dest, int fill, int count )
{
	int             i;

	if ((((long)dest | count) & 3) == 0)
	{
		count >>= 2;
		fill = fill | (fill << 8) | (fill << 16) | (fill << 24);
		for (i = 0; i < count; i++)
			((int*)dest)[i] = fill;
	}
	else
		for (i = 0; i < count; i++)
			((byte*)dest)[i] = fill;
}

/*
============
Q_memcpy
============
*/
void Q_memcpy( void* dest, const void* src, int count )
{
	int             i;

	if ((((long)dest | (long)src | count) & 3) == 0)
	{
		count >>= 2;
		for (i = 0; i < count; i++)
			((int*)dest)[i] = ((int*)src)[i];
	}
	else
		for (i = 0; i < count; i++)
			((byte*)dest)[i] = ((byte*)src)[i];
}

/*
============
Q_memcmp
============
*/
int Q_memcmp( const void* m1, const void* m2, int count )
{
	while (count)
	{
		count--;
		if (((byte*)m1)[count] != ((byte*)m2)[count])
			return -1;
	}
	return 0;
}

/*
============
Q_strcpy
============
*/
void Q_strcpy( char* dest, const char* src )
{
	while (*src)
	{
		*dest++ = *src++;
	}
	*dest++ = 0;
}

/*
============
Q_strncpy
============
*/
void Q_strncpy( char* dest, const char* src, int count )
{
	while (*src && count--)
	{
		*dest++ = *src++;
	}
	if (count > 0)
		*dest++ = 0;
}

/*
============
Q_strlen
============
*/
int Q_strlen( const char* str )
{
	int             count;

	count = 0;
	while (str[count])
		count++;

	return count;
}

/*
============
Q_strrchr
============
*/
char* Q_strrchr( const char* s, char c )
{
	int len = Q_strlen(s);

	s += len;
	while (len--)
		if (*--s == c) return (char*)s;
	return 0;
}

/*
============
Q_strcat
============
*/
void Q_strcat( char* dest, const char* src )
{
	dest += Q_strlen(dest);
	Q_strcpy(dest, src);
}

/*
============
Q_strcmp
============
*/
int Q_strcmp( const char* s1, const char* s2 )
{
	while (1)
	{
		if (*s1 != *s2)
			return -1;              // strings not equal
		if (!*s1)
			return 0;               // strings are equal
		s1++;
		s2++;
	}

	return -1;
}

/*
============
Q_strncmp
============
*/
int Q_strncmp( const char* s1, const char* s2, int count )
{
	while (1)
	{
		if (!count--)
			return 0;
		if (*s1 != *s2)
			return -1;              // strings not equal
		if (!*s1)
			return 0;               // strings are equal
		s1++;
		s2++;
	}

	return -1;
}

/*
=============
Q_strncasecmp
=============
*/
int Q_strncasecmp( const char* s1, const char* s2, int n )
{
	int             c1, c2;

	while (1)
	{
		c1 = *s1++;
		c2 = *s2++;

		if (!n--)
			return 0;               // strings are equal until end point

		if (c1 != c2)
		{
			if (c1 >= 'a' && c1 <= 'z')
				c1 -= ('a' - 'A');
			if (c2 >= 'a' && c2 <= 'z')
				c2 -= ('a' - 'A');
			if (c1 != c2)
				return -1;              // strings not equal
		}
		if (!c1)
			return 0;               // strings are equal
//              s1++;
//              s2++;
	}

	return -1;
}

/*
============
Q_strcasecmp
============
*/
int Q_strcasecmp( const char* s1, const char* s2 )
{
	return Q_strncasecmp(s1, s2, 99999);
}

/*
============
Q_atoi
============
*/
int Q_atoi( const char* str )
{
	int		val;
	int		sign;
	int		c;

	if (*str == '-')
	{
		sign = -1;
		str++;
	}
	else
		sign = 1;

	val = 0;

//
// check for hex
//
	if (str[0] == '0' && (str[1] == 'x' || str[1] == 'X'))
	{
		str += 2;
		while (1)
		{
			c = *str++;
			if (c >= '0' && c <= '9')
				val = (val << 4) + c - '0';
			else if (c >= 'a' && c <= 'f')
				val = (val << 4) + c - 'a' + 10;
			else if (c >= 'A' && c <= 'F')
				val = (val << 4) + c - 'A' + 10;
			else
				return val * sign;
		}
	}

//
// check for character
//
	if (str[0] == '\'')
	{
		return sign * str[1];
	}

//
// assume decimal
//
	while (1)
	{
		c = *str++;
		if (c < '0' || c > '9')
			return val * sign;
		val = val * 10 + c - '0';
	}

	return 0;
}


/*
============
Q_atof
============
*/
float Q_atof( const char* str )
{
	float	val;
	int		sign;
	int		c;
	int		decimal, total;

	if (*str == '-')
	{
		sign = -1;
		str++;
	}
	else
		sign = 1;

	val = 0;

//
// check for hex
//
	if (str[0] == '0' && (str[1] == 'x' || str[1] == 'X'))
	{
		str += 2;
		while (1)
		{
			c = *str++;
			if (c >= '0' && c <= '9')
				val = (val * 16) + c - '0';
			else if (c >= 'a' && c <= 'f')
				val = (val * 16) + c - 'a' + 10;
			else if (c >= 'A' && c <= 'F')
				val = (val * 16) + c - 'A' + 10;
			else
				return val * sign;
		}
	}

//
// check for character
//
	if (str[0] == '\'')
	{
		return sign * str[1];
	}

//
// assume decimal
//
	decimal = -1;
	total = 0;
	while (1)
	{
		c = *str++;
		if (c == '.')
		{
			decimal = total;
			continue;
		}
		if (c < '0' || c > '9')
			break;
		val = val * 10 + c - '0';
		total++;
	}

	if (decimal == -1)
		return val * sign;
	while (total > decimal)
	{
		val *= 0.1f;
		total--;
	}

	return val * sign;
}

/*
==============================
Q_FileNameCmp

this is a specific string compare to use for filenames.
 it treats all slashes as the same character. so you can compare
paths.  (Quake uses / internally, while NT uses \ for it's path-seperator thing)
NOTE: this function uses the same return value conventions as strcmp.
so 0 signals a match.
==============================
*/
int Q_FileNameCmp( const char* file1, const char* file2 )
{
	do
	{
		if (*file1 == '/' && *file2 == '\\')
			continue;
		if (tolower(*file1) != tolower(*file2))
			return -1;
		if (!*file1)
			return 0;
	} while (*file1++ && *file2++);
	return 0; // fixed bogus warning
}

/*
==================
COM_Nibble

Returns the 4 bit nibble for a hex character
==================
*/
unsigned char COM_Nibble( char c )
{
	if ((c >= '0') && (c <= '9'))
		return (unsigned char)(c - '0');

	if ((c >= 'A') && (c <= 'F'))
		return (unsigned char)(c - 'A' + 0x0a);

	if ((c >= 'a') && (c <= 'f'))
		return (unsigned char)(c - 'a' + 0x0a);

	return '0';
}

/*
==================
COM_HexConvert

Converts pszInput Hex string to nInputLength/2 binary
==================
*/
void COM_HexConvert( const char* pszInput, int nInputLength, unsigned char* pOutput )
{
	unsigned char* p;
	int i;
	const char* pIn;

	p = pOutput;
	for (i = 0; i < nInputLength; i += 2)
	{
		pIn = &pszInput[i];

		*p = COM_Nibble(pIn[0]) << 4 | COM_Nibble(pIn[1]);

		p++;
	}
}

/*
==============================
COM_BinPrintf

==============================
*/
char* COM_BinPrintf( const unsigned char* buf, int nLen )
{
	static char szReturn[128];
	unsigned char c;
	char szChunk[10];
	int i;

	Q_memset(szReturn, 0, sizeof(szReturn));

	for (i = 0; i < nLen; i++)
	{
		c = (unsigned char)buf[i];

		snprintf(szChunk, sizeof(szChunk), "%02x", c);
		strncat(szReturn, szChunk, sizeof(szReturn) - 1 - strlen(szReturn));
	}

	return szReturn;
}

/*
==============================
COM_ExplainDisconnection

==============================
*/
void COM_ExplainDisconnection( int bPrint, const char* fmt, ... )
{
	va_list		argptr;
	static char string[1024];

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	strncpy(gszDisconnectReason, string, sizeof(gszDisconnectReason) - 1);
	gszDisconnectReason[sizeof(gszDisconnectReason) - 1] = 0;
	gfExtendedError = TRUE;

	if (bPrint)
		Con_Printf("%s", gszDisconnectReason);
}

/*
============================================================================

					BYTE ORDER FUNCTIONS

============================================================================
*/

int		bigendien;

short	(*BigShort) (short l);
short	(*LittleShort) (short l);
int		(*BigLong) (int l);
int		(*LittleLong) (int l);
float	(*BigFloat) (float l);
float	(*LittleFloat) (float l);

/*
============
ShortSwap
============
*/
short ShortSwap( short l )
{
	byte    b1, b2;

	b1 = l & 255;
	b2 = (l >> 8) & 255;

	return (b1 << 8) + b2;
}

/*
============
ShortNoSwap
============
*/
short ShortNoSwap( short l )
{
	return l;
}

/*
============
LongSwap
============
*/
int LongSwap( int l )
{
	byte    b1, b2, b3, b4;

	b1 = l & 255;
	b2 = (l >> 8) & 255;
	b3 = (l >> 16) & 255;
	b4 = (l >> 24) & 255;

	return ((int)b1 << 24) + ((int)b2 << 16) + ((int)b3 << 8) + b4;
}

/*
============
LongNoSwap
============
*/
int LongNoSwap( int l )
{
	return l;
}

/*
============
FloatSwap
============
*/
float FloatSwap( float f )
{
	union
	{
		float	f;
		byte	b[4];
	} dat1, dat2;


	dat1.f = f;
	dat2.b[0] = dat1.b[3];
	dat2.b[1] = dat1.b[2];
	dat2.b[2] = dat1.b[1];
	dat2.b[3] = dat1.b[0];
	return dat2.f;
}

/*
============
FloatNoSwap
============
*/
float FloatNoSwap( float f )
{
	return f;
}

/*
==============================================================================

			MESSAGE IO FUNCTIONS

Handles byte ordering and avoids alignment errors
==============================================================================
*/

//
// writing functions
//

/*
=============
MSG_WriteChar
=============
*/
void MSG_WriteChar( sizebuf_t* sb, int c )
{
	byte* buf;

#ifdef PARANOID
	if (c < -128 || c > 127)
		Sys_Error("MSG_WriteChar: range error");
#endif

	buf = SZ_GetSpace(sb, 1);
	if (!buf)
		return;

	buf[0] = c;
}

/*
=============
MSG_WriteByte
=============
*/
void MSG_WriteByte( sizebuf_t* sb, int c )
{
	byte* buf;

#ifdef PARANOID
	if (c < 0 || c > 255)
		Sys_Error("MSG_WriteByte: range error");
#endif

	buf = SZ_GetSpace(sb, 1);
	if (!buf)
		return;

	buf[0] = c;
}

/*
==============
MSG_WriteShort
==============
*/
void MSG_WriteShort( sizebuf_t* sb, int c )
{
	byte* buf;

#ifdef PARANOID
	if (c < ((short)0x8000) || c >(short)0x7fff)
		Sys_Error("MSG_WriteShort: range error");
#endif

	buf = SZ_GetSpace(sb, 2);
	if (!buf)
		return;

	buf[0] = c & 0xff;
	buf[1] = c >> 8;
}

/*
=============
MSG_WriteWord
=============
*/
void MSG_WriteWord( sizebuf_t* sb, int c )
{
	byte* buf;

	buf = SZ_GetSpace(sb, 2);
	if (!buf)
		return;

	buf[0] = c & 0xff;
	buf[1] = (c >> 8) & 0xff;
}

/*
=============
MSG_WriteLong
=============
*/
void MSG_WriteLong( sizebuf_t* sb, int c )
{
	byte* buf;

	buf = (byte*)SZ_GetSpace(sb, 4);
	if (!buf)
		return;

	buf[0] = c & 0xff;
	buf[1] = (c >> 8) & 0xff;
	buf[2] = (c >> 16) & 0xff;
	buf[3] = c >> 24;
}

/*
==============
MSG_WriteFloat
==============
*/
void MSG_WriteFloat( sizebuf_t* sb, float f )
{
	union
	{
		float   f;
		int     l;
	} dat;


	dat.f = f;
	dat.l = LittleLong(dat.l);

	SZ_Write(sb, &dat.l, 4);
}

/*
===============
MSG_WriteString
===============
*/
void MSG_WriteString( sizebuf_t* sb, const char* s )
{
	if (!s)
		SZ_Write(sb, "", 1);
	else
		SZ_Write(sb, s, Q_strlen(s) + 1);
}

/*
============
MSG_WriteBuf
============
*/
void MSG_WriteBuf( sizebuf_t* sb, int iSize, const void* buf )
{
	if (!buf)
		return;

	SZ_Write(sb, buf, iSize);
}

/*
==============
MSG_WriteCoord
==============
*/
void MSG_WriteCoord( sizebuf_t* sb, float f )
{
	MSG_WriteShort(sb, (int)(f * 8.0f));
}

/*
==============
MSG_WriteAngle
==============
*/
void MSG_WriteAngle( sizebuf_t* sb, float f )
{
	MSG_WriteByte(sb, (int)(f * 256 / 360.0f));
}

/*
===================
MSG_WriteHiresAngle
===================
*/
void MSG_WriteHiresAngle( sizebuf_t* sb, float f )
{
	MSG_WriteShort(sb, (int)(f * ANGLE_TO_SHORT) & 65535);
}

/*
=====================
MSG_WriteDeltaUsercmd
=====================
*/
void MSG_WriteDeltaUsercmd( sizebuf_t* buf, const usercmd_t* cmd, const usercmd_t* from )
{
	int		bits;

//
// send the movement message
//
	bits = 0;
	if (cmd->angles[0] != from->angles[0])
		bits |= CM_ANGLE1;
	if (cmd->angles[1] != from->angles[1])
		bits |= CM_ANGLE2;
	if (cmd->angles[2] != from->angles[2])
		bits |= CM_ANGLE3;
	if (cmd->forwardmove != from->forwardmove)
		bits |= CM_FORWARD;
	if (cmd->sidemove != from->sidemove)
		bits |= CM_SIDE;
	if (cmd->upmove != from->upmove)
		bits |= CM_UP;
	if (cmd->buttons != from->buttons)
		bits |= CM_BUTTONS;
	if (cmd->impulse != from->impulse)
		bits |= CM_IMPULSE;

	MSG_WriteByte(buf, bits);

	if (bits & CM_ANGLE1)
		MSG_WriteHiresAngle(buf, cmd->angles[0]);
	if (bits & CM_ANGLE2)
		MSG_WriteHiresAngle(buf, cmd->angles[1]);
	if (bits & CM_ANGLE3)
		MSG_WriteAngle(buf, cmd->angles[2]);

	if (net_protocol == 35)
	{
		if (bits & CM_FORWARD)
			MSG_WriteFloat(buf, cmd->forwardmove);
		if (bits & CM_SIDE)
			MSG_WriteFloat(buf, cmd->sidemove);
		if (bits & CM_UP)
			MSG_WriteFloat(buf, cmd->upmove);
	}
	else
	{
		if (bits & CM_FORWARD)
			MSG_WriteShort(buf, cmd->forwardmove);
		if (bits & CM_SIDE)
			MSG_WriteShort(buf, cmd->sidemove);
		if (bits & CM_UP)
			MSG_WriteShort(buf, cmd->upmove);
	}

	if (bits & CM_BUTTONS)
		MSG_WriteShort(buf, cmd->buttons);
	if (bits & CM_IMPULSE)
		MSG_WriteByte(buf, cmd->impulse);
	MSG_WriteByte(buf, cmd->lightlevel);
	MSG_WriteByte(buf, cmd->msec);
}

/*
========================
MSG_WriteBitDeltaUsercmd
========================
*/
void MSG_WriteBitDeltaUsercmd( const usercmd_t* cmd, const usercmd_t* from )
{
	int		bits;

//
// send the movement message
//
	bits = 0;
	if (cmd->angles[0] != from->angles[0])
		bits |= CM_ANGLE1;
	if (cmd->angles[1] != from->angles[1])
		bits |= CM_ANGLE2;
	if (cmd->angles[2] != from->angles[2])
		bits |= CM_ANGLE3;
	if (cmd->forwardmove != from->forwardmove)
		bits |= CM_FORWARD;
	if (cmd->sidemove != from->sidemove)
		bits |= CM_SIDE;
	if (cmd->upmove != from->upmove)
		bits |= CM_UP;
	if (cmd->buttons != from->buttons)
		bits |= CM_BUTTONS;
	if (cmd->impulse != from->impulse)
		bits |= CM_IMPULSE;

	MSG_WriteBits(bits, 8);

	if (bits & CM_ANGLE1)
		MSG_WriteBits((int)(cmd->angles[0] * (1024.0f / 360.0f)), 10);
	if (bits & CM_ANGLE2)
		MSG_WriteBits((int)(cmd->angles[1] * (1024.0f / 360.0f)), 10);
	if (bits & CM_ANGLE3)
		MSG_WriteBits((int)(cmd->angles[2] * (64.0f / 360.0f)), 6);

	if (bits & CM_FORWARD)
		MSG_WriteSignedBits((short)(int)(cmd->forwardmove * 0.25f), 8);
	if (bits & CM_SIDE)
		MSG_WriteSignedBits((short)(int)(cmd->sidemove * 0.25f), 8);
	if (bits & CM_UP)
		MSG_WriteSignedBits((short)(int)(cmd->upmove * 0.25f), 8);

	if (bits & CM_BUTTONS)
		MSG_WriteBits(cmd->buttons, 16);
	if (bits & CM_IMPULSE)
		MSG_WriteBits(cmd->impulse, 8);
	MSG_WriteBits(cmd->lightlevel >> 2, 6);
	MSG_WriteBits(cmd->msec, 8);
}

//
// writing functions
//
sizebuf_t* msg_bitwritebuf;
byte* msg_bitwritebyte;
int		msg_bitwritecount;

/*
============
MSG_WriteBit
============
*/
void MSG_WriteBit( int value )
{
	if (msg_bitwritebuf->overflowed)
		return;

	if (!msg_bitwritebyte || msg_bitwritecount == 8)
	{
		msg_bitwritebyte = SZ_GetSpace(msg_bitwritebuf, 1);
		msg_bitwritecount = 0;
		if (!msg_bitwritebyte || msg_bitwritebuf->overflowed)
			return;
		*msg_bitwritebyte = 0;
	}

	if (value)
		*msg_bitwritebyte |= 1U << (7 - msg_bitwritecount);
	msg_bitwritecount++;
}

/*
===================
MSG_StartBitWriting
===================
*/
void MSG_StartBitWriting( sizebuf_t* buf )
{
	msg_bitwritebuf = buf;
	msg_bitwritebyte = NULL;
	msg_bitwritecount = 0;
}

/*
=================
MSG_EndBitWriting
=================
*/
void MSG_EndBitWriting( sizebuf_t* buf )
{
	if (!msg_bitwritebyte && !buf->overflowed)
		MSG_WriteByte(buf, 0);

	msg_bitwritebuf = NULL;
	msg_bitwritebyte = NULL;
	msg_bitwritecount = 0;
}

/*
==================
MSG_ReadSignedBits
==================
*/
int MSG_ReadSignedBits( int numbits )
{
	int		negative, value;

	negative = MSG_ReadBit();
	value = MSG_ReadBits(numbits - 1);

	return negative ? -value : value;
}

/*
=============
MSG_WriteBits
=============
*/
void MSG_WriteBits( unsigned int data, int numbits )
{
	while (numbits > 0)
		MSG_WriteBit(data & (1U << --numbits));
}

/*
===================
MSG_WriteSignedBits
===================
*/
void MSG_WriteSignedBits( int data, int numbits )
{
	MSG_WriteBit(data < 0);
	MSG_WriteBits(data < 0 ? 0U - (unsigned int)data : (unsigned int)data, numbits - 1);
}

/*
=================
MSG_WriteBitAngle
=================
*/
void MSG_WriteBitAngle( float fAngle, int numbits )
{
	int		d;
	unsigned int	mask;
	unsigned int	shift;

	shift = 1U << numbits;
	mask = shift - 1;

	d = (int)(fAngle * (float)shift) / 360;
	d &= mask;

	MSG_WriteBits(d, numbits);
}

//
// reading functions
//
int				msg_readcount;
int				msg_badread;

/*
================
MSG_BeginReading
================
*/
void MSG_BeginReading( void )
{
	msg_readcount = 0;
	msg_badread = FALSE;
}

/*
============
MSG_ReadChar

returns -1 and sets msg_badread if no more characters are available
============
*/
int MSG_ReadChar( void )
{
	int     c;

	if (msg_readcount + 1 > net_message.cursize)
	{
		msg_badread = TRUE;
		return -1;
	}

	c = (signed char)net_message.data[msg_readcount];
	msg_readcount++;

	return c;
}

/*
============
MSG_ReadByte
============
*/
int MSG_ReadByte( void )
{
	int     c;

	if (msg_readcount + 1 > net_message.cursize)
	{
		msg_badread = TRUE;
		return -1;
	}

	c = (unsigned char)net_message.data[msg_readcount];
	msg_readcount++;

	return c;
}

/*
=============
MSG_ReadShort
=============
*/
int MSG_ReadShort( void )
{
	int     c;

	if (msg_readcount + 2 > net_message.cursize)
	{
		msg_badread = TRUE;
		return -1;
	}

	c = (short)(net_message.data[msg_readcount]
	+ (net_message.data[msg_readcount + 1] << 8));

	msg_readcount += 2;

	return c;
}

/*
============
MSG_ReadWord
============
*/
int MSG_ReadWord( void )
{
	int     c;

	if (msg_readcount + 2 > net_message.cursize)
	{
		msg_badread = TRUE;
		return -1;
	}

	c = net_message.data[msg_readcount]
	+ (net_message.data[msg_readcount + 1] << 8);

	msg_readcount += 2;

	return c;
}

/*
============
MSG_ReadLong
============
*/
int MSG_ReadLong( void )
{
	int     c;

	if (msg_readcount + 4 > net_message.cursize)
	{
		msg_badread = TRUE;
		return -1;
	}

	c = net_message.data[msg_readcount]
	+ (net_message.data[msg_readcount + 1] << 8)
	+ (net_message.data[msg_readcount + 2] << 16)
	+ (net_message.data[msg_readcount + 3] << 24);

	msg_readcount += 4;

	return c;
}

/*
=============
MSG_ReadFloat
=============
*/
float MSG_ReadFloat( void )
{
	union
	{
		float	f;
		int		l;
	} dat;

	dat.l = MSG_ReadLong();

	return dat.f;
}

/*
============
MSG_ReadBuf
============
*/
int MSG_ReadBuf( int iSize, void* pbuf )
{
	if (iSize < 0 || iSize > net_message.cursize - msg_readcount)
	{
		msg_badread = TRUE;
		return -1;
	}

	if (iSize)
		memcpy(pbuf, &net_message.data[msg_readcount], iSize);
	msg_readcount += iSize;

	return 1;
}

/*
==============
MSG_ReadString
==============
*/
int MSG_ReadString( char* string, int size )
{
	int             l, c;

	for (l = 0; l < size; l++)
	{
		c = MSG_ReadByte();
		if (msg_badread)
			return -1;
		string[l] = c;
		if (c == 0)
			return l;
	}

	msg_badread = TRUE;
	return -1;
}

/*
==============
MSG_ReadStringLine
==============
*/
char* MSG_ReadStringLine( void )
{
	static char     string[2048];
	int             l, c;

	l = 0;
	do
	{
		c = MSG_ReadChar();
		if (c == -1 || c == 0 || c == '\n')
			break;
		string[l] = c;
		l++;
	} while (l < sizeof(string) - 1);

	string[l] = 0;

	return string;
}

/*
=============
MSG_ReadCoord
=============
*/
float MSG_ReadCoord( void )
{
	return MSG_ReadShort() * (1.0f / 8);
}

/*
=============
MSG_ReadAngle
=============
*/
float MSG_ReadAngle( void )
{
	return MSG_ReadChar() * (360.0f / 256);
}

/*
==================
MSG_ReadHiresAngle
==================
*/
float MSG_ReadHiresAngle( void )
{
	return MSG_ReadShort() * (360.0f / 65536);
}

/*
====================
MSG_ReadDeltaUsercmd
====================
*/
int MSG_ReadDeltaUsercmd( usercmd_t* move, const usercmd_t* from )
{
	int bits;
	usercmd_t cmd;

	memcpy(&cmd, from, sizeof(usercmd_t));

	bits = MSG_ReadByte();
	if (msg_badread)
		return FALSE;

// read current angles
	if (bits & CM_ANGLE1)
		cmd.angles[0] = MSG_ReadHiresAngle();
	if (bits & CM_ANGLE2)
		cmd.angles[1] = MSG_ReadHiresAngle();
	if (bits & CM_ANGLE3)
		cmd.angles[2] = MSG_ReadAngle();

// read movement
	if (bits & CM_FORWARD)
		cmd.forwardmove = net_protocol == 35 ? MSG_ReadFloat() : MSG_ReadShort();
	if (bits & CM_SIDE)
		cmd.sidemove = net_protocol == 35 ? MSG_ReadFloat() : MSG_ReadShort();
	if (bits & CM_UP)
		cmd.upmove = net_protocol == 35 ? MSG_ReadFloat() : MSG_ReadShort();

// read buttons
	if (bits & CM_BUTTONS)
		cmd.buttons = MSG_ReadShort();

	if (bits & CM_IMPULSE)
		cmd.impulse = MSG_ReadByte();

// read lightlevel
	cmd.lightlevel = MSG_ReadByte();

// read time to run command
	cmd.msec = MSG_ReadByte();

	if (!isfinite(cmd.forwardmove) || !isfinite(cmd.sidemove) || !isfinite(cmd.upmove))
		msg_badread = TRUE;

	if (msg_badread)
		return FALSE;

	memcpy(move, &cmd, sizeof(usercmd_t));
	return TRUE;
}

//
// reading functions
//
int		msg_bitreadvalue;
int		msg_bitreadcount;
int		msg_bitreadstart;

/*
===================
MSG_StartBitReading
===================
*/
void MSG_StartBitReading( void )
{
	msg_bitreadvalue = 0;
	msg_bitreadcount = 0;
	msg_bitreadstart = msg_readcount;
}

/*
=================
MSG_EndBitReading
=================
*/
void MSG_EndBitReading( void )
{
	if (msg_readcount == msg_bitreadstart)
		MSG_ReadByte();

	msg_bitreadcount = 0;
}

/*
============
MSG_ReadBit

Returns 0 or 1.
============
*/
int MSG_ReadBit( void )
{
	if (msg_badread)
		return 1;

	if (!msg_bitreadcount)
	{
		msg_bitreadvalue = MSG_ReadByte();
		if (msg_badread)
			return 1;
		msg_bitreadcount = 8;
	}

	msg_bitreadcount--;
	return (msg_bitreadvalue >> msg_bitreadcount) & 1;
}

/*
============
MSG_ReadBits
============
*/
unsigned int MSG_ReadBits( int numbits )
{
	unsigned int	result;

	result = 0;
	while (numbits > 0)
	{
		numbits--;
		if (MSG_ReadBit())
			result |= 1U << numbits;
	}

	return result;
}

/*
============
MSG_PeekBits
============
*/
unsigned int MSG_PeekBits( int numbits )
{
	unsigned int	result;
	int		value, count, readcount;

	value = msg_bitreadvalue;
	count = msg_bitreadcount;
	readcount = msg_readcount;

	result = MSG_ReadBits(numbits);

	msg_bitreadvalue = value;
	msg_bitreadcount = count;
	msg_readcount = readcount;

	return result;
}

/*
================
MSG_ReadBitAngle
================
*/
float MSG_ReadBitAngle( int numbits )
{
	return MSG_ReadBits(numbits) * (360.0f / (1U << numbits));
}

/*
=======================
MSG_ReadBitDeltaUsercmd
=======================
*/
void MSG_ReadBitDeltaUsercmd( usercmd_t* move, const usercmd_t* from )
{
	int		i;
	int		bits;

	memcpy(move, from, sizeof(usercmd_t));

	bits = MSG_ReadBits(8);

// read current angles
	if (bits & CM_ANGLE1)
		move->angles[0] = MSG_ReadBitAngle(10);
	if (bits & CM_ANGLE2)
		move->angles[1] = MSG_ReadBitAngle(10);
	if (bits & CM_ANGLE3)
		move->angles[2] = MSG_ReadBitAngle(6);

	for (i = 0; i < 3; i++)
	{
		if (move->angles[i] > 180.0f)
			move->angles[i] -= 360.0f;
		if (move->angles[i] < -180.0f)
			move->angles[i] += 360.0f;
	}

// read movement
	if (bits & CM_FORWARD)
		move->forwardmove = MSG_ReadSignedBits(8) * 4.0f;
	if (bits & CM_SIDE)
		move->sidemove = MSG_ReadSignedBits(8) * 4.0f;
	if (bits & CM_UP)
		move->upmove = MSG_ReadSignedBits(8) * 4.0f;

// read buttons
	if (bits & CM_BUTTONS)
		move->buttons = MSG_ReadBits(16);

	if (bits & CM_IMPULSE)
		move->impulse = MSG_ReadBits(8);

// read lightlevel
	move->lightlevel = MSG_ReadBits(6) << 2;

// read time to run command
	move->msec = MSG_ReadBits(8);
}


//===========================================================================

/*
============
SZ_Alloc
============
*/
void SZ_Alloc( sizebuf_t* buf, int startsize )
{
	if (startsize < 256)
		startsize = 256;
	buf->data = Hunk_AllocName(startsize, "sizebuf");
	buf->maxsize = startsize;
	buf->cursize = 0;
}

/*
============
SZ_Clear
============
*/
void SZ_Clear( sizebuf_t* buf )
{
	buf->overflowed = FALSE;
	buf->cursize = 0;
}

/*
============
SZ_GetSpace
============
*/
void* SZ_GetSpace( sizebuf_t* buf, int length )
{
	void* data;

#if HLGBX_FIXES
	if (length < 0)
	{
		Sys_Error("SZ_GetSpace: negative length");
		return NULL;
	}
#endif

	if (length > buf->maxsize - buf->cursize)
	{
		if (!buf->allowoverflow)
		{
			if (!buf->maxsize)
				Sys_Error("SZ_GetSpace:  Tried to write to an uninitialized sizebuf_t");
			else
				Sys_Error("SZ_GetSpace: overflow without allowoverflow set");
			return NULL;
		}

		if (length > buf->maxsize)
		{
			Sys_Error("SZ_GetSpace: %i is > full buffer size", length);
			return NULL;
		}

		Con_Printf("SZ_GetSpace: overflow\n");

		SZ_Clear(buf);
		buf->overflowed = TRUE;
	}

	data = buf->data + buf->cursize;
	buf->cursize += length;

	return data;
}

/*
============
SZ_Write
============
*/
void SZ_Write( sizebuf_t* buf, const void* data, int length )
{
	void* dest;

	dest = SZ_GetSpace(buf, length);
	if (dest)
		Q_memcpy(dest, data, length);
}

/*
============
SZ_Print
============
*/
void SZ_Print( sizebuf_t* buf, const char* data )
{
	int             len;

	len = Q_strlen(data) + 1;

	if (buf->cursize && !buf->data[buf->cursize - 1])
		buf->cursize--;		// write over trailing 0

	SZ_Write(buf, data, len);
}


//============================================================================


/*
============
COM_SkipPath
============
*/
const char* COM_SkipPath( const char* pathname )
{
	const char* last;

	last = pathname;
	while (*pathname)
	{
		if (*pathname == '/' || *pathname == '\\')
			last = pathname + 1;
		pathname++;
	}
	return last;
}

/*
============
COM_StripExtension
============
*/
void COM_StripExtension( const char* in, char* out )
{
	while (*in && *in != '.')
		*out++ = *in++;
	*out = 0;
}

/*
============
COM_FileExtension
============
*/
const char* COM_FileExtension( const char* in )
{
	static char exten[8];
	int		i;

	while (*in && *in != '.')
		in++;
	if (!*in)
		return "";
	in++;
	for (i = 0; i < 7 && *in; i++, in++)
		exten[i] = *in;
	exten[i] = 0;
	return exten;
}

/*
============
COM_FileBase

Extracts the base name of a file (no path, no extension, assumes '/' or '\' as path separator)
============
*/
void COM_FileBase( const char* in, char* out )
{
	int len, start, end;

	len = strlen(in);

	// scan backward for '.'
	end = len - 1;
	while (end > 0 && in[end] != '.' && in[end] != '/' && in[end] != '\\')
		end--;

	if (end < 0 || in[end] != '.')		// no '.', copy to end
		end = len - 1;
	else
		end--;					// Found ',', copy to left of '.'


	// Scan backward for '/'
	start = len - 1;
	while (start >= 0 && in[start] != '/' && in[start] != '\\')
		start--;

	start++;

	// Length of new sting
	len = end - start + 1;

	// Copy partial string
	strncpy(out, &in[start], len);
	out[len] = '\0';
}

/*
==================
COM_DefaultExtension
==================
*/
void COM_DefaultExtension( char* path, const char* extension )
{
	char* src;
//
// if path doesn't have a .EXT, append extension
// (extension should include the .)
//
	src = path + strlen(path);

	while (src > path)
	{
		src--;
		if (*src == '/' || *src == '\\')
			break;
		if (*src == '.')
			return;			// it has an extension
	}

	strcat(path, extension);
}


/*
==============
COM_Parse

Parse a token out of a string
==============
*/
char* COM_Parse( char* data )
{
	int             c;
	int             len;

	len = 0;
	com_token[0] = 0;

	if (!data)
		return NULL;

	// skip whitespace
skipwhite:
	while ((c = *data) <= ' ')
	{
		if (c == 0)
			return NULL;                    // end of file;
		data++;
	}

	// skip // comments
	if (c == '/' && data[1] == '/')
	{
		while (*data && *data != '\n')
			data++;
		goto skipwhite;
	}


	// handle quoted strings specially
	if (c == '\"')
	{
		data++;
		while (1)
		{
			c = *data;
			if (c)
				data++;
			if (c == '\"' || !c)
			{
				com_token[len] = 0;
				return data;
			}
			if (len < MAX_COM_TOKEN - 1)
			{
				com_token[len] = c;
				len++;
			}
		}
	}

	// parse single characters
	if (c == '{' || c == '}' || c == ')' || c == '(' || c == '\'' || (!com_ignorecolons && c == ':'))
	{
		com_token[len] = c;
		len++;
		com_token[len] = 0;
		return data + 1;
	}

	// parse a regular word
	do
	{
		if (len < MAX_COM_TOKEN - 1)
		{
			com_token[len] = c;
			len++;
		}
		data++;
		c = *data;
		if (c == '{' || c == '}' || c == ')' || c == '(' || c == '\'' || (!com_ignorecolons && c == ':'))
			break;
	} while (c > 32);

	com_token[len] = 0;
	return data;
}


/*
================
COM_CheckParm

Returns the position (1 to argc-1) in the program's argument list
where the given parameter apears, or 0 if not present
================
*/
int COM_CheckParm( const char* parm )
{
	int             i;

	for (i = 1; i < com_argc; i++)
	{
		if (!com_argv[i])
			continue;               // NEXTSTEP sometimes clears appkit vars.
		if (!Q_strcmp(parm, com_argv[i]))
			return i;
	}

	return 0;
}

/*
===================
COM_CheckRegistered
===================
*/
void COM_CheckRegistered( void )
{
}

/*
================
COM_InitArgv
================
*/
void COM_InitArgv( int argc, char** argv )
{
	int             safe;
	int             i, j, n;

// reconstitute the command line for the cmdline externally visible cvar
	n = 0;

	for (j = 0; (j < MAX_NUM_ARGVS) && (j < argc); j++)
	{
		i = 0;

		while ((n < (CMDLINE_LENGTH - 1)) && argv[j][i])
			com_cmdline[n++] = argv[j][i++];

		if (n < (CMDLINE_LENGTH - 1))
			com_cmdline[n++] = ' ';
		else
			break;
	}

	com_cmdline[n] = 0;

	safe = FALSE;

	for (com_argc = 0; (com_argc < MAX_NUM_ARGVS) && (com_argc < argc); com_argc++)
	{
		largv[com_argc] = argv[com_argc];
		if (!Q_strcmp("-safe", argv[com_argc]))
			safe = TRUE;
	}

	if (safe)
	{
	// force all the safe-mode switches. Note that we reserved extra space in
	// case we need to add these, so we don't need an overflow check
		for (i = 0; i < NUM_SAFE_ARGVS; i++)
		{
			largv[com_argc] = safeargvs[i];
			com_argc++;
		}
	}

	largv[com_argc] = argvdummy;
	com_argv = largv;
}

/*
================
COM_Init
================
*/
void COM_Init( const char* basedir )
{
// set the byte swapping variables in a portable manner
	bigendien = FALSE;
	BigShort = ShortSwap;
	LittleShort = ShortNoSwap;
	BigLong = LongSwap;
	LittleLong = LongNoSwap;
	BigFloat = FloatSwap;
	LittleFloat = FloatNoSwap;

	Cvar_RegisterVariable(&registered);
	COM_CheckRegistered();
	Cvar_RegisterVariable(&cmdline);
	Cmd_AddCommand("path", COM_Path_f);

	COM_InitFilesystem();
}


/*
============
va

does a varargs printf into a temp buffer, so I don't need to have
varargs versions of all text functions.
============
*/
char* va( const char* format, ... )
{
	va_list         argptr;
	static char            string[1024];

	va_start(argptr, format);
	vsnprintf(string, sizeof(string), format, argptr);
	va_end(argptr);

	return string;
}

/*
============
vstr

prints a vector into a temporary string
bufffer.
============
*/
char* vstr( float* v )
{
	static char string[1024];

	sprintf(string, "%.2f %.2f %.2f", v[0], v[1], v[2]);
	return string;
}

/// just for debugging
int memsearch( byte* start, int count, int search )
{
	int		i;

	for (i = 0; i < count; i++)
		if (start[i] == search)
			return i;
	return -1;
}

/*
==========================
COM_ClearCustomizationList
==========================
*/
void COM_ClearCustomizationList( customization_t* pHead, int bCleanDecals )
{
}

/*
=======================
COM_CreateCustomization
=======================
*/
int COM_CreateCustomization( customization_t* pListHead, resource_t* pResource, int playernumber, int flags, customization_t** pCustomization, int* nLumps )
{
	return TRUE;
}

/*
====================
COM_Log

Log debug messages to file ( appends )
====================
*/
void COM_Log( const char* pszFile, const char* fmt, ... )
{
	va_list		argptr;
	char		string[1024];
	void* fp;
	const char* pfilename;

	if (!pszFile)
	{
		pfilename = "c:\\hllog.txt";
	}
	else
	{
		pfilename = pszFile;
	}
	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	fp = FS_Open(pfilename, "a+t");
	if (fp)
	{
		FS_FPrintf(fp, "%s", string);
		FS_Close(fp);
	}
}

/*
============
COM_CompareFileTime
============
*/
int COM_CompareFileTime( char* filename1, char* filename2, int* iCompare )
{
	return FALSE;
}

/*
============
COM_GetGameDir

============
*/
void COM_GetGameDir( char* szGameDir )
{
	if (!szGameDir)
		return;

	strcpy(szGameDir, com_gamedir);
}

/*
============
MakeProfileName
============
*/
char* MakeProfileName( char* pName )
{
	static char szShortName[9];
	char* pDest;
	int	len;

	memset(szShortName, 0, sizeof(szShortName));

	if (strlen(pName) == 0)
		return "Noname";

	pDest = szShortName;
	len = 0;

	// Copy only letters and numbers, no more than 8 characters
	while (*pName && len < 8)
	{
		if (isalnum(*pName))
		{
			*pDest++ = *pName;
			len++;
		}
		pName++;
	}
	*pDest = 0;

	if (strlen(szShortName) == 0)
		return "Noname";

	return szShortName;
}
