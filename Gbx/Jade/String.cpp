#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "String.h"
#include "Memory.h"

struct StringNode
{
	char* pText;
	int iIndex;
	StringNode* pParent;
	StringNode* pGreater;
	StringNode* pLesser;
};

StringNode* gRoot;
int g_iStringIndex;

const char* AddStringToMemoizationTree( const char* text );
void Jade_FreeStringBranch( StringNode* pNode );

/*
=================
Jade_InternString
=================
*/
const char* Jade_InternString( const char* text )
{
	return AddStringToMemoizationTree(text);
}

/*
=================
Jade_ClearStrings
=================
*/
void Jade_ClearStrings( void )
{
	Jade_FreeStringBranch(gRoot);
	gRoot = NULL;
}

/*
=================
Jade_StringsEqual
=================
*/
int Jade_StringsEqual( const char* first, const char* second )
{
	if (first == second)
		return 1;

	if (*first++ != *second++)
		return 0;

	do
	{
		if (*first != *second++)
			return 0;
	} while (*first++);

	return 1;
}

/*
=======================
Jade_StringsEqualNoCase
=======================
*/
int Jade_StringsEqualNoCase( const char* first, const char* second )
{
	if (tolower(*first) != tolower(*second))
		return 0;

	do
	{
		first++;
		second++;

		if (tolower(*first) != tolower(*second))
			return 0;
	} while (*first || *second);

	return 1;
}

/*
===============
Jade_CopyString
===============
*/
char* Jade_CopyString( char* dest, const char* source )
{
	return strcpy(dest, source);
}

/*
=====================
Jade_CopyStringLength
=====================
*/
char* Jade_CopyStringLength( char* dest, const char* source, unsigned int length )
{
	return strncpy(dest, source, length);
}

/*
================
Jade_CloneString
================
*/
char* Jade_CloneString( const char* text )
{
	char* copy = (char*)Jade_MallocTag(strlen(text) + 1, "strdupx");

	strcpy(copy, text);
	return copy;
}

/*
=================
Jade_AppendString
=================
*/
char* Jade_AppendString( char* dest, const char* source )
{
	return strcat(dest, source);
}

/*
=======================
Jade_AppendStringLength
=======================
*/
char* Jade_AppendStringLength( char* dest, const char* source, unsigned int length )
{
	return strncat(dest, source, length);
}

/*
=================
Jade_StringLength
=================
*/
unsigned int Jade_StringLength( const char* text )
{
	return strlen(text);
}

/*
================
Jade_LowerString
================
*/
char* Jade_LowerString( char* text )
{
	return strlwr(text);
}

/*
===================
Jade_CompareStrings
===================
*/
int Jade_CompareStrings( const char* first, const char* second )
{
	return strcmp(first, second);
}

/*
=========================
Jade_CompareStringsLength
=========================
*/
int Jade_CompareStringsLength( const char* first, const char* second, unsigned int length )
{
	return strncmp(first, second, length);
}

/*
===============================
Jade_CompareStringsLengthNoCase
===============================
*/
int Jade_CompareStringsLengthNoCase( const char* first, const char* second, unsigned int length )
{
	return strncasecmp(first, second, length);
}

/*
=========================
Jade_CompareStringsNoCase
=========================
*/
int Jade_CompareStringsNoCase( const char* first, const char* second )
{
	return strcasecmp(first, second);
}

/*
==================
Jade_FindCharacter
==================
*/
const char* Jade_FindCharacter( const char* text, int c )
{
	return strchr(text, c);
}

/*
======================
Jade_FindLastCharacter
======================
*/
const char* Jade_FindLastCharacter( const char* text, int c )
{
	return strrchr(text, c);
}

/*
===============
Jade_FindString
===============
*/
const char* Jade_FindString( const char* text, const char* search )
{
	return strstr(text, search);
}

/*
=================
Jade_FormatString
=================
*/
int Jade_FormatString( char* text, const char* fmt, ... )
{
	va_list argptr;
	int length;

	va_start(argptr, fmt);
	length = vsprintf(text, fmt, argptr);
	va_end(argptr);
	return length;
}

/*
================
Jade_JoinStrings
================
*/
char* Jade_JoinStrings( const char* first, const char* second )
{
	char* text = (char*)Jade_MallocTag(strlen(first) + strlen(second) + 1, "make_concat_string");

	strcpy(text, first);
	strcat(text, second);
	return text;
}

/*
================
Jade_IntToString
================
*/
char* Jade_IntToString( int value, char* text, int base )
{
	char digits[40];
	unsigned int rest = value;
	int negative = 0;
	int count = 0, i = 0;

	if (value < 0 && base == 10)
	{
		rest = -value;
		negative = 1;
	}

	do
	{
		int digit = rest % base;

		digits[count++] = digit < 10 ? digit + '0' : digit - 10 + 'a';
		rest /= base;
	} while (rest);

	if (negative)
		digits[count++] = '-';

	while (count)
		text[i++] = digits[--count];

	text[i] = 0;
	return text;
}

/*
================
Jade_StringToInt
================
*/
int Jade_StringToInt( const char* text )
{
	return atoi(text);
}

/*
==================
Jade_StringToFloat
==================
*/
float Jade_StringToFloat( const char* text )
{
	return atof(text);
}

/*
==========================
AddStringToMemoizationTree
==========================
*/
const char* AddStringToMemoizationTree( const char* text )
{
	StringNode* pParent = NULL;
	StringNode** ppNode = &gRoot;
	const char* pszTag = "AddStringToMemoizationTree (gRoot)";

	while (*ppNode)
	{
		pParent = *ppNode;
		int order = strcmp(pParent->pText, text);

		if (!order)
			return pParent->pText;

		if (order < 0)
		{
			ppNode = &pParent->pGreater;
			pszTag = "AddStringToMemoizationTree (greater)";
		}
		else
		{
			ppNode = &pParent->pLesser;
			pszTag = "AddStringToMemoizationTree (lesser)";
		}
	}

	StringNode* pNode = (StringNode*)Jade_MallocTag(sizeof(StringNode), pszTag);

	pNode->pText = Jade_CloneString(text);
	pNode->iIndex = g_iStringIndex++;
	pNode->pLesser = NULL;
	pNode->pGreater = NULL;
	pNode->pParent = pParent;
	*ppNode = pNode;
	return pNode->pText;
}

/*
=====================
Jade_FreeStringBranch
=====================
*/
void Jade_FreeStringBranch( StringNode* pNode )
{
	if (!pNode)
		return;

	Jade_FreeStringBranch(pNode->pGreater);
	pNode->pGreater = NULL;
	Jade_FreeStringBranch(pNode->pLesser);
	pNode->pLesser = NULL;
	free(pNode->pText);
	free(pNode);
}
