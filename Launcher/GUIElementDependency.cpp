#include "GUI.h"
#include "GUIElementInput.h"
#include "GUIRuntime.h"
#include "GUIScreen.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"
#include "../Gbx/Jade/String.h"

class CGUIElementState
{
public:
	CGUIElementState();
	~CGUIElementState();

	void Initialize( CGUIScreen* pScreen );
	float GetValue( void ) { return m_flValue; }
	const GUIElementProperties &GetProperties( void ) { return m_Properties; }

private:
	CGUICommand* ReadCommand( CGUIParser* pParser );

	int m_fInitialized;
	float m_flValue;
	GUIElementProperties m_Properties;
};

/*
==================================
CGUIElementState::CGUIElementState
==================================
*/
CGUIElementState::CGUIElementState()
{
	m_fInitialized = 0;
}

/*
===================================
CGUIElementState::~CGUIElementState
===================================
*/
CGUIElementState::~CGUIElementState()
{
	m_fInitialized = 0;

	delete m_Properties.pCaption;
	m_Properties.pCaption = 0;

	delete m_Properties.pInput;
	m_Properties.pInput = 0;

	delete m_Properties.pWhileFocus;
	m_Properties.pWhileFocus = 0;

	delete m_Properties.pGetFocus;
	m_Properties.pGetFocus = 0;

	delete m_Properties.pLoseFocus;
	m_Properties.pLoseFocus = 0;

#if HLGBX_FIXES
	delete m_Properties.pOnRender;
	m_Properties.pOnRender = 0;
#endif
}

/*
=============================
CGUIElementState::ReadCommand
=============================
*/
CGUICommand* CGUIElementState::ReadCommand( CGUIParser* pParser )
{
	pParser->GetToken();

	CGUICommand* pCommand = new CGUICommand;
	pCommand->Parse(pParser);

	return pCommand;
}

/*
============================================
CGUIElementDependency::CGUIElementDependency
============================================
*/
CGUIElementDependency::CGUIElementDependency( CGUIScreen* pScreen )
{
	m_pScreen = pScreen;
	m_pszName = 0;
	m_fLinear = 0;
	m_iCount = 0;
	m_ppStates = 0;
}

/*
=============================================
CGUIElementDependency::~CGUIElementDependency
=============================================
*/
CGUIElementDependency::~CGUIElementDependency()
{
	for (int i = 0; i < m_iCount; i++)
		delete m_ppStates[i];

	free(m_ppStates);
	free(m_pszName);
}

/*
=================================
CGUIElementDependency::Initialize
=================================
*/
void CGUIElementDependency::Initialize( void )
{
	CGUIParser* pParser = m_pScreen->GetGUI()->GetParser();
	char* pToken;

	while ((pToken = pParser->GetToken()) != 0 && strcmp(pToken, "END"))
	{
		if (!strcmp(pToken, "NAME"))
			m_pszName = Jade_CloneString(pParser->GetToken());
		else if (!strcmp(pToken, "STATE_SELECTION_LINEAR"))
			m_fLinear = !strcmp(pParser->GetToken(), "TRUE");
		else if (!strcmp(pToken, "GUI_ELEMENT_STATE"))
		{
			CGUIElementState* pState = new CGUIElementState;

			pState->Initialize(m_pScreen);
			AddState(pState);
		}
	}
}

/*
============================
CGUIElementState::Initialize
============================
*/
void CGUIElementState::Initialize( CGUIScreen* pScreen )
{
	if (m_fInitialized)
		return;

	CGUI* pGUI = pScreen->GetGUI();
	CGUIParser* pParser = pGUI->GetParser();
	char* pToken;

	m_Properties.fZPlane = 0;
	m_Properties.fScreenRect = 0;
	m_Properties.fTexture = 0;
	m_Properties.fTextureRect = 0;
	m_Properties.pCaption = 0;
	m_Properties.pInput = 0;
	m_Properties.fColor = 0;
	m_Properties.pWhileFocus = 0;
	m_Properties.pGetFocus = 0;
	m_Properties.pLoseFocus = 0;
	m_Properties.pOnRender = 0;

	while ((pToken = pParser->GetToken()) != 0 && strcmp(pToken, "END"))
	{
		if (!strcmp(pToken, "DEPENDS_VALUE"))
			m_flValue = atof(pParser->GetToken());
		else if (!strcmp(pToken, "Z_PLANE"))
		{
			m_Properties.fZPlane = 1;
			m_Properties.iZPlane = atoi(pParser->GetToken());
		}
		else if (!strcmp(pToken, "SCREEN_RECT"))
		{
			m_Properties.fScreenRect = 1;
			float* pRect = m_Properties.flScreenRect;
			pParser->GetVector(pRect, pRect + 1, pRect + 2, pRect + 3);
		}
		else if (!strcmp(pToken, "TEXTURE"))
		{
			pToken = pParser->GetToken();
			m_Properties.fTexture = 1;
			m_Properties.iTexture = pGUI->GetTexture(pToken);
			m_Properties.flTextureWidth = pGUI->GetTextureWidth(pToken);
			m_Properties.flTextureHeight = pGUI->GetTextureHeight(pToken);
		}
		else if (!strcmp(pToken, "TEXTURE_RECT"))
		{
			m_Properties.fTextureRect = 1;
			float* pRect = m_Properties.flTextureRect;
			pParser->GetVector(pRect, pRect + 1, pRect + 2, pRect + 3);
		}
		else if (!strcmp(pToken, "COLOR_MODULATE"))
		{
			m_Properties.fColor = 1;

			for (int i = 0; i < 3; i++)
				m_Properties.flColor[i] = atof(pParser->GetToken());
		}
		else if (!strcmp(pToken, "GUI_CAPTION"))
		{
			m_Properties.pCaption = new CGUIElementCaption(pScreen);
			m_Properties.pCaption->Initialize();
		}
		else if (!strcmp(pToken, "GUI_INPUT"))
		{
			m_Properties.pInput = new CGUIElementInput(pScreen);
			m_Properties.pInput->Initialize();
		}
		else if (!strcmp(pToken, "WHILE_FOCUS"))
			m_Properties.pWhileFocus = ReadCommand(pParser);
		else if (!strcmp(pToken, "GET_FOCUS"))
			m_Properties.pGetFocus = ReadCommand(pParser);
		else if (!strcmp(pToken, "LOSE_FOCUS"))
			m_Properties.pLoseFocus = ReadCommand(pParser);
		else if (!strcmp(pToken, "ON_RENDER"))
			m_Properties.pOnRender = ReadCommand(pParser);
	}

	m_fInitialized = 1;
}

/*
===============================
CGUIElementDependency::AddState
===============================
*/
void CGUIElementDependency::AddState( CGUIElementState* pState )
{
	m_ppStates = (CGUIElementState**)realloc(m_ppStates, (m_iCount + 1) * sizeof(CGUIElementState*));
	m_ppStates[m_iCount++] = pState;
}

/*
====================================
CGUIElementDependency::GetProperties
====================================
*/
const GUIElementProperties* CGUIElementDependency::GetProperties( void )
{
	if (!m_iCount)
		return 0;

	int lower, upper;
	float fraction;

	FindStates(&lower, &upper, &fraction);
	Interpolate(m_ppStates[lower]->GetProperties(), m_ppStates[upper]->GetProperties(), fraction);

	return &m_Result;
}

/*
=================================
CGUIElementDependency::FindStates
=================================
*/
void CGUIElementDependency::FindStates( int* pLower, int* pUpper, float* pFraction )
{
	*pLower = 0;
	*pUpper = 0;
	*pFraction = 0;

	float value = 0;
	CGUIVariable* pVariable = m_pszName ? m_pScreen->GetGUI()->GetVariableManager()->GetVariable(m_pszName) : 0;

	if (pVariable && pVariable->IsType("Float"))
		value = ((CGUIFloatVariable*)pVariable)->GetValue();

	if (m_iCount > 1)
	{
		int fLower = 0;
		int fUpper = 0;
		float flLower = 0;
		float flUpper = 0;

		for (int i = 0; i < m_iCount; i++)
		{
			float distance = m_ppStates[i]->GetValue() - value;

			if (distance <= 0 && (!fLower || distance > flLower))
			{
				*pLower = i;
				flLower = distance;
				fLower = 1;
			}

			if (distance > 0 && (!fUpper || distance < flUpper))
			{
				*pUpper = i;
				flUpper = distance;
				fUpper = 1;
			}
		}
	}

	if (m_fLinear)
	{
		float lower = fabsf(m_ppStates[*pLower]->GetValue() - value);
		float upper = fabsf(m_ppStates[*pUpper]->GetValue() - value);

		*pFraction = lower / (lower + upper);
	}
}

/*
==================================
CGUIElementDependency::Interpolate
==================================
*/
void CGUIElementDependency::Interpolate( const GUIElementProperties& lower, const GUIElementProperties& upper, float fraction )
{
	m_Result.fZPlane = lower.fZPlane || upper.fZPlane;

	if (lower.fZPlane && upper.fZPlane)
		m_Result.iZPlane = lower.iZPlane + (upper.iZPlane - lower.iZPlane) * fraction;
	else if (lower.fZPlane)
		m_Result.iZPlane = lower.iZPlane;
	else if (upper.fZPlane)
		m_Result.iZPlane = upper.iZPlane;

	InterpolateVector(&m_Result.fScreenRect, m_Result.flScreenRect, 4, lower.fScreenRect, lower.flScreenRect,
		upper.fScreenRect, upper.flScreenRect, fraction);

	m_Result.fTexture = lower.fTexture || upper.fTexture;
	if (m_Result.fTexture)
	{
		const GUIElementProperties &texture = lower.fTexture ? lower : upper;

		m_Result.iTexture = texture.iTexture;
		m_Result.flTextureWidth = texture.flTextureWidth;
		m_Result.flTextureHeight = texture.flTextureHeight;
	}

	InterpolateVector(&m_Result.fTextureRect, m_Result.flTextureRect, 4, lower.fTextureRect, lower.flTextureRect,
		upper.fTextureRect, upper.flTextureRect, fraction);
	InterpolateVector(&m_Result.fColor, m_Result.flColor, 3, lower.fColor, lower.flColor,
		upper.fColor, upper.flColor, fraction);

	m_Result.pCaption = lower.pCaption ? lower.pCaption : upper.pCaption;
	m_Result.pInput = lower.pInput ? lower.pInput : upper.pInput;
	m_Result.pWhileFocus = InterpolateCommand(lower.pWhileFocus, upper.pWhileFocus, fraction);
	m_Result.pGetFocus = InterpolateCommand(lower.pGetFocus, upper.pGetFocus, fraction);
	m_Result.pLoseFocus = InterpolateCommand(lower.pLoseFocus, upper.pLoseFocus, fraction);
	m_Result.pOnRender = InterpolateCommand(lower.pOnRender, upper.pOnRender, fraction);
}

/*
========================================
CGUIElementDependency::InterpolateVector
========================================
*/
void CGUIElementDependency::InterpolateVector( int* pSet, float* pResult, int count, int fLower, const float* pLower,
	int fUpper, const float* pUpper, float fraction )
{
	*pSet = fLower || fUpper;

	if (fLower && fUpper)
	{
		for (int i = 0; i < count; i++)
			pResult[i] = pLower[i] + (pUpper[i] - pLower[i]) * fraction;
	}
	else if (*pSet)
		memcpy(pResult, fLower ? pLower : pUpper, count * sizeof(float));
}

/*
=========================================
CGUIElementDependency::InterpolateCommand
=========================================
*/
CGUICommand* CGUIElementDependency::InterpolateCommand( CGUICommand* pLower, CGUICommand* pUpper, float fraction )
{
	if (pLower && fraction < 0.01f)
		return pLower;

	if (!pLower && fraction > 0.99f)
		return pUpper;

	return 0;
}
