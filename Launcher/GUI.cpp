#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/cmd.h"
#include "../engine/gl_tex.h"
#include "../Gbx/Kernel.h"
#include "../engine/vid.h"
#include "GUI.h"
#include "GUIRuntime.h"
#include "GUIScreen.h"
#include "../Gbx/Jade/Memory.h"
#include "../Gbx/Jade/String.h"

#define GUI_MAX_TEXTURES		50
#define GUI_TEXTURE_NAME_LENGTH	100
#define GUI_DEFINE_LENGTH		8192
#define GUI_INCLUDE_NAME_LENGTH	100
#define GUI_CLUT_FORMAT			0x8801
#define GUI_PAL_TEXTURE			2
#define GUI_RGBA_TEXTURE		5

struct GUITexture
{
	char szName[GUI_TEXTURE_NAME_LENGTH];
	GLuint id;
	int width, height;
};

class CGUITextureManager
{
public:
	CGUITextureManager();
	~CGUITextureManager();

	void Initialize( const hlpak_t* pPak );
	GLuint GetTexture( const char* pName );
	int GetWidth( const char* pName );
	int GetHeight( const char* pName );
	void Bind( GLuint id );

private:
	void Load( const char* pName, GLuint* pId, int* pWidth, int* pHeight );

	int m_fInitialized;
	const hlpak_t* m_pPak;
	GUITexture m_Textures[GUI_MAX_TEXTURES];
};

extern "C" int gl_rendering;
extern void GUI_RegisterBuiltinActions( CGUIActionTable* pActions );

int g_fGUIFirstScreen = 1;
int g_fGUIFadeScreen = 1;
int g_iGUIViewportX, g_iGUIViewportY;
int g_iGUIViewportWidth = 512;
int g_iGUIViewportHeight = 448;

/*
======================================
CGUITextureManager::CGUITextureManager
======================================
*/
CGUITextureManager::CGUITextureManager()
{
	m_fInitialized = 0;
}

/*
=======================================
CGUITextureManager::~CGUITextureManager
=======================================
*/
CGUITextureManager::~CGUITextureManager()
{
	m_fInitialized = 0;

	for (int i = 0; i < GUI_MAX_TEXTURES; i++)
	{
		if (m_Textures[i].szName[0])
		{
			GLuint id = m_Textures[i].id;

			glDeleteTextures(1, &id);

		}
	}
}

/*
==============================
CGUITextureManager::Initialize
==============================
*/
void CGUITextureManager::Initialize( const hlpak_t* pPak )
{
	for (int i = 0; i < GUI_MAX_TEXTURES; i++)
	{
		m_Textures[i].szName[0] = 0;
		m_Textures[i].id = 0;
	}

	m_pPak = pPak;
	m_fInitialized = 1;
}

/*
============
CGUI::~CGUI
============
*/
CGUI::~CGUI()
{
	if (!m_fInitialized)
		return;

	if (m_pVariableManager->HasVariable("BrightnessValue"))
	{
		CGUIVariable* pVariable = m_pVariableManager->GetVariable("BrightnessValue");

		if (pVariable->IsType("Float"))
		{
			CGUIFloatVariable* pBrightness = (CGUIFloatVariable*)pVariable;

			if (pBrightness->GetValue() > 0)
			{
				char szCommand[100];

				sprintf(szCommand, "gamma %f\n", pBrightness->GetValue());
				Cbuf_AddText(szCommand);
			}
		}
	}

	m_fInitialized = 0;
	uint64_t iStart = Sys_Milliseconds();

	for (int i = 0; i < m_iScreenCount; i++)
	{
		delete m_ppScreens[i];

		m_ppScreens[i] = NULL;
	}

	delete m_pActionTable;
	m_pActionTable = NULL;
	delete m_pParser;
	m_pParser = NULL;
	delete m_pTextureManager;
	m_pTextureManager = NULL;
	delete m_pVariableManager;
	m_pVariableManager = NULL;
	free(m_ppScreens);
	m_ppScreens = NULL;

	uint64_t iElapsed = Sys_ElapsedMilliseconds(iStart, Sys_Milliseconds());
	Jade_ClearStrings();
}

/*
==============================
CGUITextureManager::GetTexture
==============================
*/
GLuint CGUITextureManager::GetTexture( const char* pName )
{
	int iFree = -1;

	for (int i = 0; i < GUI_MAX_TEXTURES; i++)
	{
		if (!strcmp(m_Textures[i].szName, pName))
			return m_Textures[i].id;

		if (iFree == -1 && !m_Textures[i].szName[0])
			iFree = i;
	}

	if (iFree == -1)
		return -1;

	GUITexture &texture = m_Textures[iFree];
	Load(pName, &texture.id, &texture.width, &texture.height);
	strcpy(texture.szName, pName);

	return texture.id;
}

/*
============================
CGUITextureManager::GetWidth
============================
*/
int CGUITextureManager::GetWidth( const char* pName )
{
	for (int i = 0; i < GUI_MAX_TEXTURES; i++)
	{
		if (!strcmp(m_Textures[i].szName, pName))
			return m_Textures[i].width;
	}

	return -1;
}

/*
=============================
CGUITextureManager::GetHeight
=============================
*/
int CGUITextureManager::GetHeight( const char* pName )
{
	for (int i = 0; i < GUI_MAX_TEXTURES; i++)
	{
		if (!strcmp(m_Textures[i].szName, pName))
			return m_Textures[i].height;
	}

	return -1;
}

/*
========================
CGUITextureManager::Bind
========================
*/
void CGUITextureManager::Bind( GLuint id )
{
	GL_Bind(id);
}

/*
========================
CGUITextureManager::Load
========================
*/
void CGUITextureManager::Load( const char* pName, GLuint* pId, int* pWidth, int* pHeight )
{
	const hlpakfile_t &file = m_pPak->files[HLPak_FindFile(m_pPak, pName)];
	const unsigned char* pImage = m_pPak->data + file.filepos;
	const unsigned char* pPixels = pImage;
	const unsigned char* pPalette = NULL;
	unsigned int type = pImage[20] | (pImage[21] << 8) | (pImage[22] << 16) | ((unsigned int)pImage[23] << 24);

	*pWidth = pImage[24] | (pImage[25] << 8);
	*pHeight = pImage[26] | (pImage[27] << 8);

	if (type == GUI_PAL_TEXTURE)
	{
		pPalette = pImage + 32;
		pPixels = pImage + 1056;
	}
	else if (type == GUI_RGBA_TEXTURE)
	{
		pPixels = pImage + 32;
	}

	glGenTextures(1, pId);
	Bind(*pId);

	if (pPalette)
	{
		glColorTable(GL_TEXTURE_2D, GL_RGBA, 256, GUI_CLUT_FORMAT, GL_UNSIGNED_BYTE, pPalette);
		glTexImage2D(GL_TEXTURE_2D, 0, 1, *pWidth, *pHeight, 0, GL_COLOR_INDEX, GL_UNSIGNED_BYTE, pPixels);
	}
	else
	{
		glTexImage2D(GL_TEXTURE_2D, 0, 1, *pWidth, *pHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, pPixels);
	}

	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

/*
============
CGUI::CGUI
============
*/
CGUI::CGUI()
{
	m_fInitialized = 0;
}

char* GUI_FindWord( int fIgnoreBefore, char* pText, const char* pWord );

/*
================
CGUI::Initialize
================
*/
void CGUI::Initialize( const hlpak_t* pPak, const char* pDefinition, int fBorrow )
{
	if (m_fInitialized)
		return;

	m_pActionTable = NULL;
	m_fInitialized = 1;
	m_pParser = NULL;
	m_pTextureManager = NULL;
	m_pVariableManager = NULL;
	m_fExit = 0;
	m_fRestart = 0;
	m_flAlpha = 0;
	m_iScreenCapacity = 0;
	m_iScreenCount = 0;
	m_ppScreens = NULL;
	m_fFadingOut = 0;
	m_iScreen = 0;
	m_iStartTime = 0;
	m_Pak = *pPak;

	char* pText = NULL;
	uint64_t iStart = Sys_Milliseconds();

	GetFile(pDefinition, &pText, fBorrow);
	uint64_t iLoadTime = Sys_ElapsedMilliseconds(iStart, Sys_Milliseconds());

	if (fBorrow == 1 && (strstr(pText, "!include") || GUI_FindWord(1, pText, "!define")))
	{
		GetFile(pDefinition, &pText, 0);
		fBorrow = 0;
	}

	iStart = Sys_Milliseconds();
	ExpandIncludes(&pText);
	uint64_t iIncludeTime = Sys_ElapsedMilliseconds(iStart, Sys_Milliseconds());

	iStart = Sys_Milliseconds();
	ExpandDefines(&pText);
	uint64_t iDefineTime = Sys_ElapsedMilliseconds(iStart, Sys_Milliseconds());

#if HLGBX_DEBUG
	WriteExpanded(pDefinition, pText);
#endif

	m_pActionTable = new CGUIActionTable;
	m_pParser = new CGUIParser;
	m_pTextureManager = new CGUITextureManager;
	m_pVariableManager = new CGUIVariableManager;
	m_pActionTable->Initialize(this);
	m_pParser->Open(pText, -1);
	m_pTextureManager->Initialize(&m_Pak);
	m_pVariableManager->Initialize();
	GUI_RegisterBuiltinActions(m_pActionTable);

	iStart = Sys_Milliseconds();
	Parse();
	uint64_t iParseTime = Sys_ElapsedMilliseconds(iStart, Sys_Milliseconds());

	CGUIElement* pElement = m_ppScreens[m_iScreen]->GetActiveElement();

	if (pElement)
		pElement->Activate();

	FreeFile(&pText, fBorrow);
	m_iFadeInStart = m_iStartTime;
}

/*
===============
CGUI::DrawBegin
===============
*/
void CGUI::DrawBegin( void )
{
	int x, y, width, height;

	glClearColor(0, 0, 0, 1);

	if (!GL_BeginRendering(&x, &y, &width, &height))
		return;

#if !HLGBX_PS2GL
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
#endif
	glViewport(x, y, width, height);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(g_iGUIViewportX, g_iGUIViewportX + g_iGUIViewportWidth,
		g_iGUIViewportY + g_iGUIViewportHeight, g_iGUIViewportY, -99999, 99999);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	PrepareTexturedDraw(1, 1, 1);
}

/*
=============
CGUI::DrawEnd
=============
*/
void CGUI::DrawEnd( void )
{
	if (!gl_rendering)
		return;

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glEnable(GL_DEPTH_TEST);
	GL_EndRendering();
}

/*
=========================
CGUI::PrepareTexturedDraw
=========================
*/
void CGUI::PrepareTexturedDraw( float r, float g, float b )
{
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(r * m_flAlpha, g * m_flAlpha, b * m_flAlpha, 1);
}

/*
============
CGUI::Update
============
*/
void CGUI::Update( void )
{
	if (m_fInitialized)
	{
		UpdateFade();
		SetFocusVariable();
		m_ppScreens[m_iScreen]->Draw();
	}
}

/*
==============
CGUI::KeyEvent
==============
*/
void CGUI::KeyEvent( int key )
{
	if (m_fInitialized)
	{
		SetKeyVariable(key);

		CGUIElement* pElement = m_ppScreens[m_iScreen]->GetActiveElement();

		if (pElement)
			pElement->KeyEvent(key);
	}
}

/*
==============
CGUI::GetAlpha
==============
*/
float CGUI::GetAlpha( void )
{
	return m_flAlpha;
}

/*
=============
CGUI::SetExit
=============
*/
void CGUI::SetExit( int fExit )
{
	m_fExit = fExit;
}

/*
================
CGUI::SetRestart
================
*/
void CGUI::SetRestart( int fRestart )
{
	m_fRestart = fRestart;
}

/*
=============
CGUI::GetExit
=============
*/
int CGUI::GetExit( void )
{
	return m_fExit;
}

/*
================
CGUI::GetRestart
================
*/
int CGUI::GetRestart( void )
{
	return m_fRestart;
}

/*
===============
CGUI::SetScreen
===============
*/
void CGUI::SetScreen( const char* pElementName )
{
	CGUIElement* pActive = m_ppScreens[m_iScreen]->GetActiveElement();

	if (pActive && pActive->IsNamed(pElementName))
		return;

	for (int i = 0; i < m_iScreenCount; i++)
	{
		CGUIElement* pElement = m_ppScreens[i]->FindElement(pElementName);

		if (!pElement)
			continue;

		pActive = m_ppScreens[m_iScreen]->GetActiveElement();
		if (pActive)
			pActive->Deactivate();

		if (m_iScreen != i && !m_fFadingOut)
		{
			if (m_ppScreens[i]->GetTexture() == m_ppScreens[m_iScreen]->GetTexture() || !g_fGUIFadeScreen)
			{
				m_iScreen = i;
			}
			else
			{
				g_fGUIFadeScreen = 0;
				m_fFadingOut = 1;
				m_iFadeOutStart = Sys_Milliseconds();
				m_flFadeOutTime = m_ppScreens[m_iScreen]->GetFadeOutTime();
				m_iNextScreen = i;
			}
		}

		m_ppScreens[m_iScreen]->SetActiveElement(pElement);
		pElement->Activate();
		break;
	}
}

/*
=================
CGUI::FindElement
=================
*/
CGUIElement* CGUI::FindElement( const char* pName )
{
	for (int i = 0; i < m_iScreenCount; i++)
	{
		CGUIElement* pElement = m_ppScreens[i]->FindElement(pName);

		if (pElement)
			return pElement;
	}

	return NULL;
}

/*
====================
CGUI::GetActionTable
====================
*/
CGUIActionTable* CGUI::GetActionTable( void )
{
	return m_pActionTable;
}

/*
===============
CGUI::GetParser
===============
*/
CGUIParser* CGUI::GetParser( void )
{
	return m_pParser;
}

/*
=======================
CGUI::GetTextureManager
=======================
*/
CGUITextureManager* CGUI::GetTextureManager( void )
{
	return m_pTextureManager;
}

/*
========================
CGUI::GetVariableManager
========================
*/
CGUIVariableManager* CGUI::GetVariableManager( void )
{
	return m_pVariableManager;
}

/*
=================
CGUI::SetVariable
=================
*/
void CGUI::SetVariable( const char* pName, const char* pValue )
{
	m_pVariableManager->GetVariable(pName)->SetValue(pValue);
}

/*
================
CGUI::GetTexture
================
*/
unsigned int CGUI::GetTexture( const char* pName )
{
	return m_pTextureManager->GetTexture(pName);
}

/*
=====================
CGUI::GetTextureWidth
=====================
*/
int CGUI::GetTextureWidth( const char* pName )
{
	return m_pTextureManager->GetWidth(pName);
}

/*
======================
CGUI::GetTextureHeight
======================
*/
int CGUI::GetTextureHeight( const char* pName )
{
	return m_pTextureManager->GetHeight(pName);
}

/*
=================
CGUI::BindTexture
=================
*/
void CGUI::BindTexture( unsigned int texture )
{
	m_pTextureManager->Bind(texture);
}

/*
==============
CGUI::CopyFile
==============
*/
void CGUI::CopyFile( const char* pName, char* pText )
{
	const hlpakfile_t &file = m_Pak.files[HLPak_FindFile(&m_Pak, pName)];

	memcpy(pText, m_Pak.data + file.filepos, file.filelen);
	pText[file.filelen] = '\0';
}

/*
=================
CGUI::GetFileSize
=================
*/
int CGUI::GetFileSize( const char* pName )
{
	return m_Pak.files[HLPak_FindFile(&m_Pak, pName)].filelen;
}

/*
=============
CGUI::GetFile
=============
*/
void CGUI::GetFile( const char* pName, char** ppText, int fBorrow )
{
	const hlpakfile_t &file = m_Pak.files[HLPak_FindFile(&m_Pak, pName)];

	if (fBorrow == 1)
	{
		*ppText = (char*)m_Pak.data + file.filepos;
	}
	else
	{
		*ppText = (char*)malloc(file.filelen + 1);
		memcpy(*ppText, m_Pak.data + file.filepos, file.filelen);
		(*ppText)[file.filelen] = '\0';
	}
}

/*
==============
CGUI::FreeFile
==============
*/
void CGUI::FreeFile( char** ppText, int fBorrow )
{
	if (fBorrow != 1)
		free(*ppText);

	*ppText = NULL;
}

/*
====================
CGUI::ExpandIncludes
====================
*/
void CGUI::ExpandIncludes( char** ppText )
{
	CGUIParser parser;
	char* pInclude = strstr(*ppText, "!include");

	while (pInclude)
	{
		char szName[GUI_INCLUDE_NAME_LENGTH];

		parser.Open(pInclude, -1);
		parser.GetToken();
		strcpy(szName, parser.GetToken());

		int length = strlen(*ppText);
		int includeLength = GetFileSize(szName);
		char* pEnd = pInclude;

		while (*pEnd && *pEnd != '\r' && *pEnd != '\n')
			pEnd++;

		char* pExpanded = (char*)malloc(length + includeLength - (pEnd - pInclude) + 1);
		memcpy(pExpanded, *ppText, pInclude - *ppText);
		char* pInsert = pExpanded + (pInclude - *ppText);
		CopyFile(szName, pInsert);
		strcpy(pInsert + includeLength, pEnd);

		free(*ppText);
		*ppText = pExpanded;
		pInclude = strstr(pExpanded, "!include");
	}
}

#if HLGBX_DEBUG
/*
===================
CGUI::WriteExpanded
===================
*/
void CGUI::WriteExpanded( const char* pName, const char* pText )
{
	char szPath[256] = "guidata/";

	strcat(szPath, pName);
	strcat(szPath, ".expanded");

	int length = strlen(pText);
	void* pFile = FS_Open(szPath, "w");

	FS_Write(pText, 1, length, pFile);
	FS_Close(pFile);
}
#endif

/*
===================
CGUI::ExpandDefines
===================
*/
void CGUI::ExpandDefines( char** ppText )
{
	CGUIParser parser;
	char* pDefine = GUI_FindWord(1, *ppText, "!define");

	while (pDefine)
	{
		char szName[GUI_DEFINE_LENGTH];
		char szValue[GUI_DEFINE_LENGTH];
		int lines = 1;
		char* pEnd = pDefine;

		memset(szName, 0, sizeof(szName));
		memset(szValue, 0, sizeof(szValue));

		while (*pEnd && lines > 0)
		{
			if (*pEnd == '\r' || *pEnd == '\n')
			{
				lines--;
				*pEnd = ' ';
			}
			else if (*pEnd == '\\')
			{
				char* pLine = pEnd + 1;

				while (*pLine == ' ' || *pLine == '\t')
					pLine++;

				if (*pLine == '\r' || *pLine == '\n')
				{
					lines += 2;
					*pEnd = ' ';
				}
			}

			pEnd++;
		}

		if (lines == 0)
			pEnd--;

		parser.Open(pDefine, -1);
		parser.GetToken();
		strcpy(szName, parser.GetToken());
		int nameLength = strlen(szName);
		char* pValue = strstr(pDefine, szName) + nameLength;

		pValue = strstr(pValue, parser.GetToken());
		int valueLength = pEnd - pValue;
		memcpy(szValue, pValue, valueLength);

		int count = 0;
		char* pMatch = GUI_FindWord(0, pEnd, szName);

		while (pMatch)
		{
			count++;
			pMatch = GUI_FindWord(0, pMatch + 1, szName);
		}

		int length = strlen(*ppText);
		char* pExpanded = (char*)malloc(length - (pEnd - pDefine) + valueLength * count + 2);

		memcpy(pExpanded, *ppText, pDefine - *ppText);
		char* pStart = pExpanded + (pDefine - *ppText);
		char* pInsert = pStart;
		char* pTail = pEnd;

		for (pMatch = GUI_FindWord(0, pTail, szName); pMatch; pMatch = GUI_FindWord(0, pTail, szName))
		{
			memcpy(pInsert, pTail, pMatch - pTail);
			pInsert += pMatch - pTail;
			memcpy(pInsert, szValue, valueLength);
			pInsert += valueLength;
			pTail = pMatch + nameLength;
		}

		strcpy(pInsert, pTail);

		free(*ppText);
		*ppText = pExpanded;
		pDefine = GUI_FindWord(pStart == pExpanded, pStart, "!define");
	}
}

/*
============
CGUI::Parse
============
*/
void CGUI::Parse( void )
{
	char* pToken;

	while ((pToken = m_pParser->GetToken()) != NULL && strcmp(pToken, "END"))
	{
		if (!strcmp(pToken, "GUI_SCREEN"))
		{
			CGUIScreen* pScreen = new CGUIScreen(this);

			pScreen->Initialize();
			g_fGUIFirstScreen = 0;
			AddScreen(pScreen);
		}

		if (!strcmp(pToken, "GUI_ACTION"))
		{
			CGUIUserDefinedAction* pAction = new CGUIUserDefinedAction;

			pAction->Parse(m_pParser);
			m_pActionTable->Add(pAction);
		}

		m_pVariableManager->Parse(pToken, m_pParser);
	}
}

/*
================
CGUI::UpdateFade
================
*/
void CGUI::UpdateFade( void )
{
	if (m_fFadingOut)
	{
		unsigned int elapsed = Sys_ElapsedMilliseconds(m_iFadeOutStart, (unsigned int)Sys_Milliseconds());

		if (m_flFadeOutTime < elapsed)
		{
			m_flAlpha = 0;
			m_fFadingOut = 0;
			m_iFadeInStart = Sys_Milliseconds();
			m_iScreen = m_iNextScreen;

			CGUIElement* pElement = m_ppScreens[m_iScreen]->GetActiveElement();

			if (pElement)
				pElement->Activate();
		}
		else
		{
			m_flAlpha = 1 - elapsed / m_flFadeOutTime;
		}
	}
	else if (m_ppScreens[m_iScreen]->GetFadeInTime() == 0)
	{
		m_flAlpha = 1;
	}
	else
	{
		unsigned int elapsed = Sys_ElapsedMilliseconds(m_iFadeInStart, (unsigned int)Sys_Milliseconds());

		if (m_ppScreens[m_iScreen]->GetFadeInTime() < elapsed)
			m_flAlpha = 1;
		else
			m_flAlpha = elapsed / m_ppScreens[m_iScreen]->GetFadeInTime();
	}
}

/*
===============
CGUI::AddScreen
===============
*/
void CGUI::AddScreen( CGUIScreen* pScreen )
{
	if (m_iScreenCount == m_iScreenCapacity)
	{
		m_iScreenCapacity += 5;
		m_ppScreens = (CGUIScreen**)realloc(m_ppScreens, m_iScreenCapacity * sizeof(*m_ppScreens));
	}

	m_ppScreens[m_iScreenCount] = pScreen;
	m_iScreenCount++;
}

/*
====================
CGUI::SetKeyVariable
====================
*/
void CGUI::SetKeyVariable( int key )
{
	if (m_pVariableManager->HasVariable("IN_KEY_NUMBER"))
	{
		CGUIVariable* pVariable = m_pVariableManager->GetVariable("IN_KEY_NUMBER");
		char szKey[16];

		sprintf(szKey, "%d", key);
		pVariable->SetValue(szKey);
	}
}

/*
======================
CGUI::SetFocusVariable
======================
*/
void CGUI::SetFocusVariable( void )
{
	if (m_pVariableManager->HasVariable("CURRENT_GENERIC_FOCUS"))
	{
		CGUIVariable* pVariable = m_pVariableManager->GetVariable("CURRENT_GENERIC_FOCUS");

		pVariable->SetValue(m_ppScreens[m_iScreen]->GetActiveElement()->GetName());
	}
}

/*
============
GUI_FindWord
============
*/
char* GUI_FindWord( int fIgnoreBefore, char* pText, const char* pWord )
{
	const char* pDelimiters = " \\\"\t\n\r";
	int length = strlen(pWord);
	char* pMatch = strstr(pText, pWord);

	while (pMatch)
	{
		if ((fIgnoreBefore || strchr(pDelimiters, pMatch[-1])) &&
			strchr(pDelimiters, pMatch[length]))
			return pMatch;

		pMatch = strstr(pMatch + 1, pWord);
	}

	return NULL;
}
