#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "GUI.h"
#include "../Gbx/Zutil.h"
#include "../Gbx/Jade/Memory.h"

#define GUI_TOKEN_SIZE			10240
#define GUI_SUBSTITUTION_DEPTH	10
#define GUI_SUBSTITUTION_COUNT	11
#define GUI_SUBSTITUTION_LENGTH	100
#define GUI_DECOMPRESS_SIZE		2048

struct GUISubstitution
{
	char szName[GUI_SUBSTITUTION_LENGTH];
	char szValue[GUI_SUBSTITUTION_LENGTH];
};

struct GUISubstitutionFrame
{
	int count;
	GUISubstitution entries[GUI_SUBSTITUTION_COUNT];
};

struct GUISubstitutions
{
	int depth;
	GUISubstitutionFrame frames[GUI_SUBSTITUTION_DEPTH];
};

struct GUICompressedText
{
	z_stream stream;
	int position;
	unsigned char text[GUI_DECOMPRESS_SIZE];
};

char g_szGUIToken[GUI_TOKEN_SIZE];

/*
======================
CGUIParser::CGUIParser
======================
*/
CGUIParser::CGUIParser()
{
	m_pSubstitutions = (GUISubstitutions*)malloc(sizeof(GUISubstitutions));
	m_fInitialized = 1;
	m_iPosition = 0;
	m_pText = 0;
	m_pCompressed = 0;

	m_pSubstitutions->depth = 0;

	for (int i = 0; i < GUI_SUBSTITUTION_DEPTH; i++)
	{
		GUISubstitutionFrame &frame = m_pSubstitutions->frames[i];

		frame.count = 0;

		for (int j = 0; j < GUI_SUBSTITUTION_COUNT; j++)
		{
			frame.entries[j].szName[0] = 0;
			frame.entries[j].szValue[0] = 0;
		}
	}
}

/*
=======================
CGUIParser::~CGUIParser
=======================
*/
CGUIParser::~CGUIParser()
{
	m_fInitialized = 0;
	free(m_pSubstitutions);
	m_pSubstitutions = 0;
	Close();
}

/*
================
CGUIParser::Open
================
*/
void CGUIParser::Open( const char* pData, int size )
{
	if (strncmp(pData, "COMPRESSED", sizeof("COMPRESSED") - 1))
	{
		m_pText = pData;
		m_iPosition = 0;
		m_pCompressed = 0;
		return;
	}

	if (m_pCompressed)
		inflateEnd(&m_pCompressed->stream);
	else
		m_pCompressed = (GUICompressedText*)malloc(sizeof(GUICompressedText));

	m_iPosition = 0;
	m_pText = 0;
	z_stream &stream = m_pCompressed->stream;
	stream.avail_in = size - (sizeof("COMPRESSED") - 1);
	stream.next_in = (Bytef*)(pData + sizeof("COMPRESSED") - 1);
	stream.zalloc = GbxZAlloc;
	stream.zfree = GbxZFree;
	stream.opaque = 0;
	stream.avail_out = GUI_DECOMPRESS_SIZE;
	stream.next_out = m_pCompressed->text;
	inflateInit(&stream);
	inflate(&stream, Z_SYNC_FLUSH);
	m_pCompressed->position = 0;
}

/*
=================
CGUIParser::Close
=================
*/
void CGUIParser::Close( void )
{
	if (m_pCompressed)
	{
		inflateEnd(&m_pCompressed->stream);
		free(m_pCompressed);
		m_pCompressed = 0;
	}
	else if (m_pText)
	{
		m_iPosition = 0;
		m_pText = 0;
	}
}

/*
====================
CGUIParser::GetToken
====================
*/
char* CGUIParser::GetToken( const char* pDelimiters, int fRaw )
{
	if (!pDelimiters)
		pDelimiters = " \t\n\r";

	int length = 0;
	int fStarted = 0;

	if (fRaw == 1)
	{
		char c;

		while ((c = Peek()) != 0)
		{
			if (strchr(pDelimiters, c))
			{
				if (fStarted)
					break;
			}
			else
			{
				fStarted = 1;
				g_szGUIToken[length++] = c;
			}

			Advance();
		}
	}
	else
	{
		int fComment = 0;
		int fQuoted = 0;
		char c;

		while ((c = Peek()) != 0)
		{
			if (c == '#')
			{
				fComment = 1;

				if (fStarted)
					break;
			}
			else if (c == '"')
				fQuoted = !fQuoted;

			const char* pDelimiter = strchr(pDelimiters, c);

			if (fComment)
			{
				if (pDelimiter && (c == '\n' || c == '\r'))
					fComment = 0;
			}
			else if ((pDelimiter && !fQuoted) || c == '"')
			{
				if (!fQuoted && c != '"' && fStarted)
					break;
			}
			else
			{
				fStarted = 1;
				g_szGUIToken[length++] = c;
			}

			Advance();
		}
	}

	g_szGUIToken[length] = 0;

	if (Peek() == '"')
		Advance();

	char* pToken = g_szGUIToken[0] ? g_szGUIToken : 0;
	ApplySubstitutions(g_szGUIToken);
	return pToken;
}

/*
=====================
CGUIParser::GetVector
=====================
*/
void CGUIParser::GetVector( float* x, float* y, float* z, float* w )
{
	*x = atof(GetToken());
	*y = atof(GetToken());
	*z = atof(GetToken());
	*w = atof(GetToken());
}

/*
=============================
CGUIParser::PushSubstitutions
=============================
*/
void CGUIParser::PushSubstitutions( void )
{
	m_pSubstitutions->depth++;
	m_pSubstitutions->frames[m_pSubstitutions->depth].count = 0;
}

/*
============================
CGUIParser::PopSubstitutions
============================
*/
void CGUIParser::PopSubstitutions( void )
{
	m_pSubstitutions->depth--;
}

/*
===========================
CGUIParser::AddSubstitution
===========================
*/
void CGUIParser::AddSubstitution( const char* pName, const char* pValue )
{
	GUISubstitutionFrame &frame = m_pSubstitutions->frames[m_pSubstitutions->depth];

	strcpy(frame.entries[frame.count].szName, pName);
	strcpy(frame.entries[frame.count].szValue, pValue);
	frame.count++;
}

/*
==============================
CGUIParser::ApplySubstitutions
==============================
*/
void CGUIParser::ApplySubstitutions( char* pText )
{
	GUISubstitutionFrame &frame = m_pSubstitutions->frames[m_pSubstitutions->depth];

	for (int i = 0; i < frame.count; i++)
		Substitute(pText, frame.entries[i].szName, frame.entries[i].szValue);
}

/*
================
CGUIParser::Peek
================
*/
char CGUIParser::Peek( void )
{
	if (m_pCompressed)
		return m_pCompressed->text[m_pCompressed->position];

	return m_pText[m_iPosition];
}

/*
===================
CGUIParser::Advance
===================
*/
void CGUIParser::Advance( void )
{
	if (m_pCompressed)
	{
		m_pCompressed->position++;

		if (m_pCompressed->position == GUI_DECOMPRESS_SIZE)
		{
			z_stream &stream = m_pCompressed->stream;

			stream.avail_out = GUI_DECOMPRESS_SIZE;
			m_pCompressed->position = 0;
			stream.next_out = m_pCompressed->text;

			if (inflate(&stream, Z_SYNC_FLUSH) == Z_STREAM_END)
				inflateEnd(&stream);
		}
	}
	else
		m_iPosition++;
}

/*
======================
CGUIParser::Substitute
======================
*/
void CGUIParser::Substitute( char* pText, const char* pName, const char* pValue )
{
	char* pMatch;

	while ((pMatch = strstr(pText, pName)) != 0)
	{
		char szText[GUI_SUBSTITUTION_LENGTH * 2];

		strncpy(szText, pText, pMatch - pText);
		szText[pMatch - pText] = 0;
		strcat(szText, pValue);
		strcat(szText, pMatch + strlen(pName));
		strcpy(pText, szText);
	}
}
