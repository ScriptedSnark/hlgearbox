#include "GUI.h"
#include "GUIElementInput.h"
#include "GUIRuntime.h"
#include "GUIScreen.h"
#include "../engine/vid.h"
#include <GL/gl.h>
#include <stdlib.h>
#include <string.h>

#define GUI_SCREEN_ELEMENT_GROWTH	5
#define GUI_SCREEN_Z_PLANES			100
#define GUI_ELEMENT_DEPENDENCIES	4

class CGUIElementGeneric : public CGUIElement
{
public:
	CGUIElementGeneric( CGUIScreen* pScreen );
	virtual ~CGUIElementGeneric();

	virtual int Initialize( void );
	virtual void Draw( void );
	virtual void Activate( void );
	virtual void Deactivate( void );
	virtual void CopyProperty( const char* pName, CGUIElement* pElement );

private:
	int BlendFactor( const char* pName );
	int TextureEnv( const char* pName );
	CGUICommand* ReadCommand( CGUIParser* pParser );
	void UpdateDependencies( void );
	void ApplyProperties( const GUIElementProperties& properties );
	void SetCommand( CGUICommand** ppCommand, int* pOwnCommand, CGUICommand* pCommand );

	float m_flScreenRect[4];
	int m_fTexture;
	unsigned int m_iTexture;
	int m_iBlendSrc;
	int m_iBlendDst;
	int m_iTexEnv;
	float m_flTextureRect[4];
	float m_flTextureWidth;
	float m_flTextureHeight;
	float m_flRed;
	float m_flGreen;
	float m_flBlue;
	CGUIElementCaption* m_pCaption;
	int m_fOwnCaption;
	int m_iDependencyCount;
	CGUIElementDependency* m_pDependencies[GUI_ELEMENT_DEPENDENCIES];
	int m_fOwnWhileFocus;
	int m_fOwnGetFocus;
	int m_fOwnLoseFocus;
	int m_fOwnOnRender;
	CGUICommand* m_pWhileFocus;
	CGUICommand* m_pGetFocus;
	CGUICommand* m_pLoseFocus;
	CGUICommand* m_pOnRender;
};

/*
========================
CGUIElement::CGUIElement
========================
*/
CGUIElement::CGUIElement( CGUIScreen* pScreen )
{
	m_pszName = 0;
	m_fInitialized = 0;
	m_iZPlane = 0;
	m_pScreen = pScreen;
	m_pInput = 0;
	m_fOwnInput = 0;
}

/*
=========================
CGUIElement::~CGUIElement
=========================
*/
CGUIElement::~CGUIElement()
{
	if (m_fOwnInput)
		delete m_pInput;

	free(m_pszName);
}

/*
=====================
CGUIElement::KeyEvent
=====================
*/
void CGUIElement::KeyEvent( int key )
{
	if (m_pInput)
		m_pInput->KeyEvent(key);
}

/*
======================
CGUIElement::GetZPlane
======================
*/
int CGUIElement::GetZPlane( void )
{
	return m_iZPlane;
}

/*
====================
CGUIElement::IsNamed
====================
*/
int CGUIElement::IsNamed( const char* pName )
{
	return m_pszName && pName && !strcmp(pName, m_pszName);
}

/*
====================
CGUIElement::GetName
====================
*/
const char* CGUIElement::GetName( void )
{
	return m_pszName;
}

/*
======================================
CGUIElementGeneric::CGUIElementGeneric
======================================
*/
CGUIElementGeneric::CGUIElementGeneric( CGUIScreen* pScreen ) : CGUIElement( pScreen )
{
	memset(m_flScreenRect, 0, sizeof(m_flScreenRect));
	m_pCaption = 0;
	m_fOwnCaption = 0;
	m_iDependencyCount = 0;
	m_fOwnWhileFocus = 0;
	m_fOwnGetFocus = 0;
	m_fOwnLoseFocus = 0;
	m_fOwnOnRender = 0;
	m_pWhileFocus = 0;
	m_pGetFocus = 0;
	m_pLoseFocus = 0;
	m_pOnRender = 0;
}

/*
=======================================
CGUIElementGeneric::~CGUIElementGeneric
=======================================
*/
CGUIElementGeneric::~CGUIElementGeneric()
{
	if (m_fOwnWhileFocus)
		delete m_pWhileFocus;

	if (m_fOwnGetFocus)
		delete m_pGetFocus;

	if (m_fOwnLoseFocus)
		delete m_pLoseFocus;

	if (m_fOwnOnRender)
		delete m_pOnRender;

	for (int i = 0; i < m_iDependencyCount; i++)
		delete m_pDependencies[i];

	if (m_fOwnCaption)
		delete m_pCaption;
}

/*
==============================
CGUIElementGeneric::Initialize
==============================
*/
int CGUIElementGeneric::Initialize( void )
{
	if (m_fInitialized)
		return 0;

	CGUI* pGUI = m_pScreen->GetGUI();
	CGUIParser* pParser = pGUI->GetParser();

	m_fTexture = 0;
	m_iBlendSrc = GL_ONE;
	m_iBlendDst = GL_ONE;
	m_iTexEnv = GL_REPLACE;
	memset(m_flTextureRect, 0, sizeof(m_flTextureRect));
	m_flTextureWidth = 0;
	m_flTextureHeight = 0;
	m_flRed = 1;
	m_flGreen = 1;
	m_flBlue = 1;

	char* pToken;

	while ((pToken = pParser->GetToken()) != 0 && strcmp(pToken, "END"))
	{
		if (!strcmp(pToken, "NAME"))
		{
			pToken = pParser->GetToken();
			m_pszName = strdup(pToken);
		}

		if (!strcmp(pToken, "Z_PLANE"))
		{
			pToken = pParser->GetToken();
			m_iZPlane = atoi(pToken);
		}

		if (!strcmp(pToken, "GUI_CAPTION"))
		{
			m_pCaption = new CGUIElementCaption(m_pScreen);
			m_pCaption->Initialize();
			m_fOwnCaption = 1;
		}

		if (!strcmp(pToken, "COLOR_MODULATE"))
		{
			m_flRed = atof(pParser->GetToken());
			m_flGreen = atof(pParser->GetToken());
			pToken = pParser->GetToken();
			m_flBlue = atof(pToken);
		}

		if (!strcmp(pToken, "WHILE_FOCUS"))
		{
			pToken = pParser->GetToken();
			m_pWhileFocus = ReadCommand(pParser);
			m_fOwnWhileFocus = 1;
		}

		if (!strcmp(pToken, "GET_FOCUS"))
		{
			pToken = pParser->GetToken();
			m_pGetFocus = ReadCommand(pParser);
			m_fOwnGetFocus = 1;
		}

		if (!strcmp(pToken, "LOSE_FOCUS"))
		{
			pToken = pParser->GetToken();
			m_pLoseFocus = ReadCommand(pParser);
			m_fOwnLoseFocus = 1;
		}

		if (!strcmp(pToken, "ON_RENDER"))
		{
			pToken = pParser->GetToken();
			m_pOnRender = ReadCommand(pParser);
			m_fOwnOnRender = 1;
		}

		if (!strcmp(pToken, "SCREEN_RECT"))
			pParser->GetVector(&m_flScreenRect[0], &m_flScreenRect[1], &m_flScreenRect[2], &m_flScreenRect[3]);

		if (!strcmp(pToken, "TEXTURE"))
		{
			pToken = pParser->GetToken();
			m_iTexture = pGUI->GetTexture(pToken);
			m_flTextureWidth = pGUI->GetTextureWidth(pToken);
			m_flTextureHeight = pGUI->GetTextureHeight(pToken);
			m_fTexture = 1;
		}

		if (!strcmp(pToken, "BLEND_FUNC"))
		{
			m_iBlendSrc = BlendFactor(pParser->GetToken());
			pToken = pParser->GetToken();
			m_iBlendDst = BlendFactor(pToken);
		}

		if (!strcmp(pToken, "TEX_ENV"))
		{
			pToken = pParser->GetToken();
			m_iTexEnv = TextureEnv(pToken);
		}

		if (!strcmp(pToken, "TEXTURE_RECT"))
			pParser->GetVector(&m_flTextureRect[0], &m_flTextureRect[1], &m_flTextureRect[2], &m_flTextureRect[3]);

		if (!strcmp(pToken, "GUI_DEPENDENCY"))
		{
			CGUIElementDependency* pDependency = new CGUIElementDependency(m_pScreen);

			pDependency->Initialize();

			if (m_iDependencyCount < GUI_ELEMENT_DEPENDENCIES)
				m_pDependencies[m_iDependencyCount++] = pDependency;
			else
				delete pDependency;
		}

		if (!strcmp(pToken, "GUI_INPUT"))
		{
			m_pInput = new CGUIElementInput(m_pScreen);
			m_pInput->Initialize();
			m_fOwnInput = 1;
		}
	}

	m_fInitialized = 1;
	return 1;
}

/*
========================
CGUIElementGeneric::Draw
========================
*/
void CGUIElementGeneric::Draw( void )
{
	CGUI* pGUI = m_pScreen->GetGUI();

	UpdateDependencies();

	if (m_pScreen->IsActiveElement(this) && m_pWhileFocus)
		m_pWhileFocus->Execute(pGUI);

	if (m_pOnRender)
		m_pOnRender->Execute(pGUI);

	UpdateDependencies();
	pGUI->PrepareTexturedDraw(m_flRed, m_flGreen, m_flBlue);

	if (m_fTexture)
	{
		glBlendFunc(m_iBlendSrc, m_iBlendDst);
		glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, m_iTexEnv);
		pGUI->BindTexture(m_iTexture);

		glBegin(GL_TRIANGLE_FAN);
		glTexCoord2f(m_flTextureRect[0] / m_flTextureWidth, m_flTextureRect[1] / m_flTextureHeight);
		glVertex2f(m_flScreenRect[0], m_flScreenRect[1]);
		glTexCoord2f(m_flTextureRect[2] / m_flTextureWidth, m_flTextureRect[1] / m_flTextureHeight);
		glVertex2f(m_flScreenRect[2], m_flScreenRect[1]);
		glTexCoord2f(m_flTextureRect[2] / m_flTextureWidth, m_flTextureRect[3] / m_flTextureHeight);
		glVertex2f(m_flScreenRect[2], m_flScreenRect[3]);
		glTexCoord2f(m_flTextureRect[0] / m_flTextureWidth, m_flTextureRect[3] / m_flTextureHeight);
		glVertex2f(m_flScreenRect[0], m_flScreenRect[3]);
		glEnd();
	}

	if (m_pCaption)
		m_pCaption->Draw(m_pScreen->IsActiveElement(this), m_flScreenRect[0], m_flScreenRect[1]);
}

/*
============================
CGUIElementGeneric::Activate
============================
*/
void CGUIElementGeneric::Activate( void )
{
	UpdateDependencies();

	if (m_pGetFocus)
		m_pGetFocus->Execute(m_pScreen->GetGUI());
}

/*
==============================
CGUIElementGeneric::Deactivate
==============================
*/
void CGUIElementGeneric::Deactivate( void )
{
	UpdateDependencies();

	if (m_pLoseFocus)
		m_pLoseFocus->Execute(m_pScreen->GetGUI());
}

/*
================================
CGUIElementGeneric::CopyProperty
================================
*/
void CGUIElementGeneric::CopyProperty( const char* pName, CGUIElement* pElement )
{
	if (!strcmp(pName, "SCREEN_RECT"))
		memcpy(m_flScreenRect, ((CGUIElementGeneric*)pElement)->m_flScreenRect, sizeof(m_flScreenRect));
}

/*
======================================
CGUIElementGeneric::UpdateDependencies
======================================
*/
void CGUIElementGeneric::UpdateDependencies( void )
{
	for (int i = 0; i < m_iDependencyCount; i++)
	{
		const GUIElementProperties* pProperties = m_pDependencies[i]->GetProperties();

		if (pProperties)
			ApplyProperties(*pProperties);
	}
}

/*
===================================
CGUIElementGeneric::ApplyProperties
===================================
*/
void CGUIElementGeneric::ApplyProperties( const GUIElementProperties& properties )
{
	if (properties.fZPlane)
		m_iZPlane = properties.iZPlane;

	if (properties.fScreenRect)
		memcpy(m_flScreenRect, properties.flScreenRect, sizeof(m_flScreenRect));

	if (properties.fTexture)
	{
		m_fTexture = 1;
		m_iTexture = properties.iTexture;
		m_flTextureWidth = properties.flTextureWidth;
		m_flTextureHeight = properties.flTextureHeight;
	}

	if (properties.fTextureRect)
		memcpy(m_flTextureRect, properties.flTextureRect, sizeof(m_flTextureRect));

	if (properties.fColor)
	{
		m_flRed = properties.flColor[0];
		m_flGreen = properties.flColor[1];
		m_flBlue = properties.flColor[2];
	}

	if (properties.pCaption)
	{
		if (m_fOwnCaption)
			delete m_pCaption;

		m_pCaption = properties.pCaption;
		m_fOwnCaption = 0;
	}

	if (properties.pInput)
	{
		if (m_fOwnInput)
			delete m_pInput;

		m_pInput = properties.pInput;
		m_fOwnInput = 0;
	}

	SetCommand(&m_pWhileFocus, &m_fOwnWhileFocus, properties.pWhileFocus);
	SetCommand(&m_pGetFocus, &m_fOwnGetFocus, properties.pGetFocus);
	SetCommand(&m_pLoseFocus, &m_fOwnLoseFocus, properties.pLoseFocus);
	SetCommand(&m_pOnRender, &m_fOwnOnRender, properties.pOnRender);
}

/*
==============================
CGUIElementGeneric::SetCommand
==============================
*/
void CGUIElementGeneric::SetCommand( CGUICommand** ppCommand, int* pOwnCommand, CGUICommand* pCommand )
{
	if (pCommand)
	{
		if (*pOwnCommand)
			delete *ppCommand;

		*ppCommand = pCommand;
		*pOwnCommand = 0;
	}
}

/*
===============================
CGUIElementGeneric::BlendFactor
===============================
*/
int CGUIElementGeneric::BlendFactor( const char* pName )
{
	if (!strcmp(pName, "GL_ONE"))
		return GL_ONE;

	if (!strcmp(pName, "GL_SRC_ALPHA"))
		return GL_SRC_ALPHA;

	if (!strcmp(pName, "GL_ONE_MINUS_SRC_ALPHA"))
		return GL_ONE_MINUS_SRC_ALPHA;

	if (!strcmp(pName, "GL_DST_COLOR"))
		return GL_DST_COLOR;

	if (!strcmp(pName, "GL_SRC_COLOR"))
		return GL_SRC_COLOR;

	if (!strcmp(pName, "GL_ZERO"))
		return GL_ZERO;

	return -1;
}

/*
==============================
CGUIElementGeneric::TextureEnv
==============================
*/
int CGUIElementGeneric::TextureEnv( const char* pName )
{
	if (!strcmp(pName, "GL_MODULATE"))
		return GL_MODULATE;

	if (!strcmp(pName, "GL_REPLACE"))
		return GL_REPLACE;

	if (!strcmp(pName, "GL_ALPHA"))
		return GL_ONE_MINUS_SRC_ALPHA;

	return -1;
}

/*
===============================
CGUIElementGeneric::ReadCommand
===============================
*/
CGUICommand* CGUIElementGeneric::ReadCommand( CGUIParser* pParser )
{
	CGUICommand* pCommand = new CGUICommand;

	pCommand->Parse(pParser);

	return pCommand;
}

/*
======================
CGUIScreen::CGUIScreen
======================
*/
CGUIScreen::CGUIScreen( CGUI* pGUI )
{
	m_pGUI = pGUI;
	m_fInitialized = 0;
	m_pszName = 0;
	m_fTexture = 0;
	m_iTexture = 0;
	memset(m_flTextureRect, 0, sizeof(m_flTextureRect));
	m_iElementCount = 0;
	m_ppElements = 0;
}

/*
=======================
CGUIScreen::~CGUIScreen
=======================
*/
CGUIScreen::~CGUIScreen()
{
	m_fInitialized = 0;

	for (int i = 0; i < m_iElementCount; i++)
		delete m_ppElements[i];

	free(m_ppElements);
	free(m_pszName);
}

/*
======================
CGUIScreen::Initialize
======================
*/
int CGUIScreen::Initialize( void )
{
	if (m_fInitialized)
		return 0;

	m_iActiveElement = 0;
	m_iElementCapacity = 0;
	m_flFadeInTime = 0;
	m_flFadeOutTime = 0;

	CGUIParser* pParser = m_pGUI->GetParser();
	char* pToken;

	while ((pToken = pParser->GetToken()) != 0 && strcmp(pToken, "END"))
	{
		if (!strcmp(pToken, "NAME"))
		{
			pToken = pParser->GetToken();
			m_pszName = strdup(pToken);
		}

		if (!strcmp(pToken, "FADE_IN_TIME"))
		{
			pToken = pParser->GetToken();
			m_flFadeInTime = atof(pToken);
			m_flFadeInTime *= 1000;
		}

		if (!strcmp(pToken, "FADE_OUT_TIME"))
		{
			pToken = pParser->GetToken();
			m_flFadeOutTime = atof(pToken);
			m_flFadeOutTime *= 1000;
		}

		if (!strcmp(pToken, "TEXTURE"))
		{
			pToken = pParser->GetToken();
			m_iTexture = m_pGUI->GetTexture(pToken);
			m_flTextureWidth = m_pGUI->GetTextureWidth(pToken);
			m_flTextureHeight = m_pGUI->GetTextureWidth(pToken);
			m_fTexture = 1;
		}

		if (!strcmp(pToken, "TEXTURE_RECT"))
			pParser->GetVector(&m_flTextureRect[0], &m_flTextureRect[1], &m_flTextureRect[2], &m_flTextureRect[3]);

		if (!strcmp(pToken, "GUI_GENERIC"))
		{
			CGUIElement* pElement = new CGUIElementGeneric(this);

			pElement->Initialize();
			AddElement(pElement);
		}
	}

	m_fInitialized = 1;
	return 1;
}

/*
================
CGUIScreen::Draw
================
*/
void CGUIScreen::Draw( void )
{
	int previousTextureRGB = GL_SetFrontendTextureRGB(1);

	DrawBackground();

	for (int z = 0; z < GUI_SCREEN_Z_PLANES; z++)
	{
		for (int i = 0; i < m_iElementCount; i++)
		{
			if (m_ppElements[i]->GetZPlane() == z)
				m_ppElements[i]->Draw();
		}
	}

#if HLGBX_DEBUG
	extern int g_iGUIViewportX, g_iGUIViewportY, g_iGUIViewportWidth;
	GUI_DrawBuildLabel(this, g_iGUIViewportX + g_iGUIViewportWidth / 2, g_iGUIViewportY + 3);
#endif
	GL_SetFrontendTextureRGB(previousTextureRGB);
}

/*
===================
CGUIScreen::GetName
===================
*/
const char* CGUIScreen::GetName( void )
{
	return m_pszName;
}

/*
=========================
CGUIScreen::GetFadeInTime
=========================
*/
float CGUIScreen::GetFadeInTime( void )
{
	return m_flFadeInTime;
}

/*
==========================
CGUIScreen::GetFadeOutTime
==========================
*/
float CGUIScreen::GetFadeOutTime( void )
{
	return m_flFadeOutTime;
}

/*
======================
CGUIScreen::GetTexture
======================
*/
unsigned int CGUIScreen::GetTexture( void )
{
	return m_iTexture;
}

/*
=======================
CGUIScreen::FindElement
=======================
*/
CGUIElement* CGUIScreen::FindElement( const char* pName )
{
	for (int i = 0; i < m_iElementCount; i++)
	{
		if (m_ppElements[i]->IsNamed(pName))
			return m_ppElements[i];
	}

	return 0;
}

/*
============================
CGUIScreen::GetActiveElement
============================
*/
CGUIElement* CGUIScreen::GetActiveElement( void )
{
	if (m_iActiveElement >= 0 && m_iActiveElement < m_iElementCount)
		return m_ppElements[m_iActiveElement];

	return 0;
}

/*
============================
CGUIScreen::SetActiveElement
============================
*/
void CGUIScreen::SetActiveElement( CGUIElement* pElement )
{
	for (int i = 0; i < m_iElementCount; i++)
	{
		if (m_ppElements[i] == pElement)
		{
			m_iActiveElement = i;
			return;
		}
	}
}

/*
===========================
CGUIScreen::IsActiveElement
===========================
*/
int CGUIScreen::IsActiveElement( CGUIElement* pElement )
{
	return m_ppElements[m_iActiveElement] == pElement;
}

/*
======================
CGUIScreen::AddElement
======================
*/
void CGUIScreen::AddElement( CGUIElement* pElement )
{
	if (m_iElementCount == m_iElementCapacity)
	{
		m_iElementCapacity += GUI_SCREEN_ELEMENT_GROWTH;
		m_ppElements = (CGUIElement**)realloc(m_ppElements, m_iElementCapacity * sizeof(CGUIElement*));
	}

	m_ppElements[m_iElementCount++] = pElement;
}

/*
==========================
CGUIScreen::DrawBackground
==========================
*/
void CGUIScreen::DrawBackground( void )
{
	if (!m_fTexture)
		return;

	m_pGUI->PrepareTexturedDraw();
	m_pGUI->BindTexture(m_iTexture);

	glBegin(GL_POLYGON);
	glTexCoord2f(m_flTextureRect[0] / m_flTextureWidth, m_flTextureRect[1] / m_flTextureHeight);
	glVertex2f(0, -1);
	glTexCoord2f(m_flTextureRect[2] / m_flTextureWidth, m_flTextureRect[1] / m_flTextureHeight);
	glVertex2f(512, -1);
	glTexCoord2f(m_flTextureRect[2] / m_flTextureWidth, m_flTextureRect[3] / m_flTextureHeight);
	glVertex2f(512, 448);
	glTexCoord2f(m_flTextureRect[0] / m_flTextureWidth, m_flTextureRect[3] / m_flTextureHeight);
	glVertex2f(0, 448);
	glEnd();
}
