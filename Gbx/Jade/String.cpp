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
