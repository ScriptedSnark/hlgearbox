// info.c

#include "info.h"
#include "common.h"
#include "console.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define	MAX_KV_LEN	63

char	serverinfo[MAX_SERVERINFO_STRING];

/*
===============
Info_Serverinfo
===============
*/
char* Info_Serverinfo( void )
{
	return serverinfo;
}

char	info_value[4][512];	// use two buffers so compares
							// work without stomping on each other
int		info_valueindex;

/*
===============
Info_ValueForKey

Searches the string for the given
key and returns the associated value, or an empty string.
===============
*/
const char* Info_ValueForKey( const char* s, const char* key )
{
	char	pkey[512];
	char* value;
	char* o;
	int		nCount;

	info_valueindex = (info_valueindex + 1) % 4;
	value = info_value[info_valueindex];

	if (!s || !key)
		return "";

	if (*s == '\\')
		s++;
	while (1)
	{
		nCount = 0;
		o = pkey;
		while (*s && *s != '\\' && nCount < sizeof(pkey) - 1)
		{
			*o++ = *s++;
			nCount++;
		}
		*o = 0;

		if (!*s)
			return "";
		s++;

		nCount = 0;
		o = value;
		while (*s && *s != '\\' && nCount < sizeof(info_value[0]) - 1)
		{
			*o++ = *s++;
			nCount++;
		}
		*o = 0;

		if (!Q_strcmp(key, pkey))
			return value;

		if (!*s)
			return "";
		s++;
	}
}

/*
===============
Info_RemoveKey
===============
*/
void Info_RemoveKey( char* s, const char* key )
{
	char* start;
	char	pkey[512];
	char* o;
	int		nCount;

	if (!s || !key)
		return;

	if (strstr(key, "\\"))
	{
		Con_Printf("Can't use a key with a \\\n");
		return;
	}

	while (1)
	{
		start = s;
		if (*s == '\\')
			s++;

		nCount = 0;
		o = pkey;
		while (*s && *s != '\\' && nCount < sizeof(pkey) - 1)
		{
			*o++ = *s++;
			nCount++;
		}
		*o = 0;

		if (!*s)
			return;
		s++;

		while (*s && *s != '\\')
			s++;

		if (!Q_strcmp(key, pkey))
		{
			Q_strcpy(start, s);	// remove this part
			return;
		}

		if (!*s)
			return;
	}
}

/*
===============
Info_RemovePrefixedKeys
===============
*/
void Info_RemovePrefixedKeys( char* start, char prefix )
{
	char* s;
	char	pkey[512];
	char* o;
	int		nCount;

	if (!start)
		return;

	s = start;

	while (1)
	{
		if (*s == '\\')
			s++;

		nCount = 0;
		o = pkey;
		while (*s && *s != '\\' && nCount < sizeof(pkey) - 1)
		{
			*o++ = *s++;
			nCount++;
		}
		*o = 0;

		if (!*s)
			return;
		s++;

		while (*s && *s != '\\')
			s++;

		if (pkey[0] == prefix)
		{
			Info_RemoveKey(start, pkey);
			s = start;
		}

		if (!*s)
			return;
	}
}

/*
===============
Info_IsKeyImportant
===============
*/
int Info_IsKeyImportant( const char* key )
{
	if (key[0] == '*')
		return TRUE;
	if (!Q_strcmp(key, "name"))
		return TRUE;
	if (!Q_strcmp(key, "model"))
		return TRUE;
	if (!Q_strcmp(key, "rate"))
		return TRUE;
	if (!Q_strcmp(key, "topcolor"))
		return TRUE;
	if (!Q_strcmp(key, "bottomcolor"))
		return TRUE;

	return FALSE;
}

char	info_largest_key[256];

/*
===============
Info_FindLargestKey
===============
*/
char* Info_FindLargestKey( const char* s, int maxsize )
{
	char	key[256];
	char* o;
	int		nCount;
	int		size;
	int		largest_size = 0;

	info_largest_key[0] = 0;

	if (!s || maxsize <= 0 || !memchr(s, 0, maxsize))
		return info_largest_key;

	if (*s == '\\')
		s++;
	while (*s)
	{
		size = 0;

		nCount = 0;
		o = key;
		while (*s && *s != '\\')
		{
			if (nCount < sizeof(key) - 1)
				*o++ = *s;
			s++;
			nCount++;
		}
		*o = 0;
		size = nCount;

		if (!*s)
			return info_largest_key;
		s++;

		while (*s && *s != '\\')
		{
			s++;
			size++;
		}

		if (*s)
			s++;

		if (size > largest_size && nCount < sizeof(key) && !Info_IsKeyImportant(key))
		{
			largest_size = size;
			Q_strcpy(info_largest_key, key);
		}
	}

	return info_largest_key;
}

/*
===============
Info_SetValueForStarKey
===============
*/
void Info_SetValueForStarKey( char* s, const char* key, const char* value, int maxsize )
{
	char	newVal[1024], * v;
	char* largekey;
	int		c;

	if (!s || !key || maxsize <= 0 || !memchr(s, 0, maxsize))
		return;

	if (!value)
		value = "";

	if (strstr(key, "\\") || strstr(value, "\\"))
	{
		Con_Printf("Can't use keys or values with a \\\n");
		return;
	}

	if (strstr(key, "\"") || strstr(value, "\""))
	{
		Con_Printf("Can't use keys or values with a \"\n");
		return;
	}

	if (Q_strlen(key) > MAX_KV_LEN || Q_strlen(value) > MAX_KV_LEN)
	{
		Con_Printf("Keys and values must be < 64 characters.\n");
		return;
	}

	newVal[0] = 0;
	if (value[0])
		snprintf(newVal, sizeof(newVal), "\\%s\\%s", key, value);

	Info_RemoveKey(s, key);
	if (!newVal[0])
		return;

	while (Q_strlen(newVal) + Q_strlen(s) >= maxsize)
	{
		// no more room in buffer to add key/value
		largekey = "";

		// keep removing the largest key/values until we have room
		if (Info_IsKeyImportant(key))
		{
			largekey = Info_FindLargestKey(s, maxsize);
			Info_RemoveKey(s, largekey);
		}

		if (!largekey[0])
		{
			// no room to add setting
			Con_Printf("Info string length exceeded\n");
			return;
		}
	}

	// only copy ascii values
	s += Q_strlen(s);
	v = newVal;
	while (*v)
	{
		c = (unsigned char)*v++;
		// client only allows highbits on name
		if (Q_strcasecmp(key, "name") != 0)
		{
			c &= 127;
			if (c < 32 || c > 127)
				continue;
			// auto lowercase team
			if (Q_strcasecmp(key, "team") == 0)
				c = tolower(c);
		}
		if (c > 13)
			*s++ = c;
	}
	*s = 0;
}

/*
===============
Info_SetValueForKey
===============
*/
void Info_SetValueForKey( char* s, const char* key, const char* value, int maxsize )
{
	if (!key)
		return;

	if (key[0] == '*')
	{
		Con_Printf("Can't set * keys\n");
		return;
	}

	Info_SetValueForStarKey(s, key, value, maxsize);
}

/*
===============
Info_Print
===============
*/
void Info_Print( const char* s )
{
	char	key[512];
	char	value[512];
	char* o;
	int		l;
	int		nCount;

	if (!s)
		return;

	if (*s == '\\')
		s++;
	while (*s)
	{
		nCount = 0;
		o = key;
		while (*s && *s != '\\' && nCount < sizeof(key) - 1)
		{
			*o++ = *s++;
			nCount++;
		}

		l = o - key;
		if (l < 20)
		{
			Q_memset(o, ' ', 20 - l);
			key[20] = 0;
		}
		else
			*o = 0;
		Con_Printf("%s", key);

		if (!*s)
		{
			Con_Printf("MISSING VALUE\n");
			return;
		}

		nCount = 0;
		o = value;
		s++;
		while (*s && *s != '\\' && nCount < sizeof(value) - 1)
		{
			*o++ = *s++;
			nCount++;
		}
		*o = 0;

		if (*s)
			s++;
		Con_Printf("%s\n", value);
	}
}
