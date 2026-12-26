#include "GUI.h"
#include "Kernel.h"
#include "cvar.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "../Gbx/Jade/Memory.h"

#define GUI_VARIABLES_PER_GROWTH 10

const char* g_pszGUIVariableType = "Variable";
const char* g_pszGUINumericType = "Numeric";
const char* g_pszGUIFloatType = "Float";
const char* g_pszGUIIntegerType = "Integer";
const char* g_pszGUIStringType = "String";

/*
==========================
CGUIVariable::CGUIVariable
==========================
*/
CGUIVariable::CGUIVariable()
{
	m_szName[0] = 0;
}

/*
===========================
CGUIVariable::~CGUIVariable
===========================
*/
CGUIVariable::~CGUIVariable()
{
}

/*
=====================
CGUIVariable::GetName
=====================
*/
const char* CGUIVariable::GetName( void )
{
	return m_szName;
}

/*
====================
CGUIVariable::IsType
====================
*/
int CGUIVariable::IsType( const char* pType )
{
	return !strcasecmp(pType, g_pszGUIVariableType);
}

/*
=======================
CGUIVariable::ReadField
=======================
*/
int CGUIVariable::ReadField( const char* pField, CGUIParser* pParser )
{
	if (strcmp(pField, "NAME"))
		return 0;

	strcpy(m_szName, pParser->GetToken());
	return 1;
}

/*
========================================
CGUINumericVariable::CGUINumericVariable
========================================
*/
CGUINumericVariable::CGUINumericVariable()
{
	m_fWrap = 0;
	m_fRunning = 0;
	m_fLoop = 0;
	m_iLerpTime = 0;
	m_iStartTime = 0;
}

/*
=========================================
CGUINumericVariable::~CGUINumericVariable
=========================================
*/
CGUINumericVariable::~CGUINumericVariable()
{
}

/*
===============================
CGUINumericVariable::Initialize
===============================
*/
void CGUINumericVariable::Initialize( void )
{
	if (m_iLerpTime)
		InitializeLerp();
	else
		InitializeValue();
}

/*
=================================
CGUINumericVariable::SetStartTime
=================================
*/
void CGUINumericVariable::SetStartTime( void )
{
	m_iStartTime = Sys_Milliseconds();
}

/*
============================
CGUINumericVariable::Restart
============================
*/
void CGUINumericVariable::Restart( void )
{
	m_iStartTime = Sys_Milliseconds();
	Reset();
}

/*
===========================
CGUINumericVariable::IsType
===========================
*/
int CGUINumericVariable::IsType( const char* pType )
{
	if (!strcasecmp(pType, g_pszGUINumericType))
		return 1;

	return CGUIVariable::IsType(pType);
}

/*
==============================
CGUINumericVariable::ReadField
==============================
*/
int CGUINumericVariable::ReadField( const char* pField, CGUIParser* pParser )
{
	int fHandled = 0;

	if (!strcmp(pField, "WRAP"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_fWrap = !strcasecmp(pField, "TRUE");
	}

	if (!strcmp(pField, "LERP_TIME"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		float time = atof(pField);
		m_iLerpTime = time * 1000;
	}

	if (!strcmp(pField, "LOOP"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_fLoop = !strcasecmp(pField, "TRUE");
	}

	if (!strcmp(pField, "RUNNING"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_fRunning = !strcasecmp(pField, "TRUE");
	}

	if (!fHandled)
		return CGUIVariable::ReadField(pField, pParser);

	return fHandled;
}

/*
====================================
CGUIFloatVariable::CGUIFloatVariable
====================================
*/
CGUIFloatVariable::CGUIFloatVariable()
{
	m_fCvar = 1;
	m_flMaxValue = 0;
	m_flMinValue = 0;
	m_flInitialValue = 0;
}

/*
=========================
CGUINumericVariable::Stop
=========================
*/
void CGUINumericVariable::Stop( void )
{
	m_fRunning = 0;
}

/*
==========================
CGUINumericVariable::Start
==========================
*/
void CGUINumericVariable::Start( void )
{
	m_fRunning = 1;
}

/*
=====================================
CGUIFloatVariable::~CGUIFloatVariable
=====================================
*/
CGUIFloatVariable::~CGUIFloatVariable()
{
}

/*
===========================
CGUIFloatVariable::GetValue
===========================
*/
float CGUIFloatVariable::GetValue( void )
{
	if (m_fRunning == 1)
	{
		uint64_t time = Sys_Milliseconds();
		uint64_t elapsed = Sys_ElapsedMilliseconds(m_iStartTime, time);

		if (elapsed > m_iLerpTime)
		{
			if (m_fLoop == 1)
				m_iStartTime = time;
			else
			{
				m_fRunning = 0;
				elapsed = m_iLerpTime;
			}
		}

		float fraction = (float)elapsed / m_iLerpTime;
		SetValue(m_flMinValue + (m_flMaxValue - m_flMinValue) * fraction);
	}

	GetCvar();
	return m_flValue;
}

/*
=========================
CGUIFloatVariable::IsType
=========================
*/
int CGUIFloatVariable::IsType( const char* pType )
{
	if (!strcasecmp(pType, g_pszGUIFloatType))
		return 1;

	return CGUINumericVariable::IsType(pType);
}

/*
============================
CGUIFloatVariable::ReadField
============================
*/
int CGUIFloatVariable::ReadField( const char* pField, CGUIParser* pParser )
{
	int fHandled = 0;

	if (!strcmp(pField, "INITIAL_VALUE"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_flInitialValue = atof(pField);
	}

	if (!strcmp(pField, "MAX_VALUE"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_flMaxValue = atof(pField);
	}

	if (!strcmp(pField, "MIN_VALUE"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_flMinValue = atof(pField);
	}

	if (!fHandled)
		return CGUINumericVariable::ReadField(pField, pParser);

	return fHandled;
}

/*
===========================
CGUIFloatVariable::SetValue
===========================
*/
void CGUIFloatVariable::SetValue( const char* pValue )
{
	SetValue((float)atof(pValue));
}

/*
===========================
CGUIFloatVariable::SetValue
===========================
*/
void CGUIFloatVariable::SetValue( CGUIVariable* pVariable )
{
	if (pVariable->IsType(g_pszGUIFloatType) == 1)
		SetValue(((CGUIFloatVariable*)pVariable)->GetValue());
}

/*
========================
CGUIFloatVariable::Reset
========================
*/
void CGUIFloatVariable::Reset( void )
{
	SetValue(m_flMinValue);
}

/*
===========================
CGUIFloatVariable::AddValue
===========================
*/
void CGUIFloatVariable::AddValue( const char* pValue )
{
	float value = GetValue();

	SetValue(value + (float)atof(pValue));
}

/*
===========================
CGUIFloatVariable::SetValue
===========================
*/
void CGUIFloatVariable::SetValue( float value )
{
	m_flValue = value;

	if (value < m_flMinValue)
		m_flValue = m_fWrap == 1 ? m_flMaxValue : m_flMinValue;
	else if (m_flMaxValue < value)
		m_flValue = m_fWrap == 1 ? m_flMinValue : m_flMaxValue;

	SetCvar();
}

/*
==========================
CGUIFloatVariable::SetCvar
==========================
*/
void CGUIFloatVariable::SetCvar( void )
{
	if (m_fCvar == 1)
	{
		if (Cvar_FindVar(m_szName))
			Cvar_SetValue(m_szName, m_flValue);
		else
			m_fCvar = 0;
	}
}

/*
==========================
CGUIFloatVariable::GetCvar
==========================
*/
void CGUIFloatVariable::GetCvar( void )
{
	if (m_fCvar == 1)
	{
		cvar_t* pCvar = Cvar_FindVar(m_szName);

		if (pCvar)
			m_flValue = pCvar->value;
		else
			m_fCvar = 0;
	}
}

/*
========================================
CGUIIntegerVariable::CGUIIntegerVariable
========================================
*/
CGUIIntegerVariable::CGUIIntegerVariable()
{
	m_iMaxValue = 0;
	m_iMinValue = 0;
	m_iInitialValue = 0;
}

/*
=================================
CGUIFloatVariable::InitializeLerp
=================================
*/
void CGUIFloatVariable::InitializeLerp( void )
{
	m_flValue = m_flMinValue;
	m_flInitialValue = m_flMinValue;
}

/*
==================================
CGUIFloatVariable::InitializeValue
==================================
*/
void CGUIFloatVariable::InitializeValue( void )
{
	m_flValue = m_flInitialValue;
}

/*
=========================================
CGUIIntegerVariable::~CGUIIntegerVariable
=========================================
*/
CGUIIntegerVariable::~CGUIIntegerVariable()
{
}

/*
=============================
CGUIIntegerVariable::GetValue
=============================
*/
int CGUIIntegerVariable::GetValue( void )
{
	if (m_fRunning == 1)
	{
		unsigned int time = Sys_Milliseconds();
		unsigned int elapsed = Sys_ElapsedMilliseconds(m_iStartTime, time);

		if (elapsed > m_iLerpTime)
		{
			if (m_fLoop == 1)
				m_iStartTime = time;
			else
			{
				m_fRunning = 0;
				elapsed = m_iLerpTime;
			}
		}

		float fraction = (float)elapsed / m_iLerpTime;
		SetValue((int)(m_iMinValue + (m_iMaxValue - m_iMinValue) * fraction));
	}

	GetCvar();
	return m_iValue;
}

/*
===========================
CGUIIntegerVariable::IsType
===========================
*/
int CGUIIntegerVariable::IsType( const char* pType )
{
	if (!strcasecmp(pType, g_pszGUIIntegerType))
		return 1;

	return CGUINumericVariable::IsType(pType);
}

/*
==============================
CGUIIntegerVariable::ReadField
==============================
*/
int CGUIIntegerVariable::ReadField( const char* pField, CGUIParser* pParser )
{
	int fHandled = 0;

	if (!strcmp(pField, "INITIAL_VALUE"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_iInitialValue = atoi(pField);
	}

	if (!strcmp(pField, "MAX_VALUE"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_iMaxValue = atoi(pField);
	}

	if (!strcmp(pField, "MIN_VALUE"))
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_iMinValue = atoi(pField);
	}

	if (!fHandled)
		return CGUINumericVariable::ReadField(pField, pParser);

	return fHandled;
}

/*
=============================
CGUIIntegerVariable::SetValue
=============================
*/
void CGUIIntegerVariable::SetValue( const char* pValue )
{
	SetValue(atoi(pValue));
}

/*
=============================
CGUIIntegerVariable::SetValue
=============================
*/
void CGUIIntegerVariable::SetValue( CGUIVariable* pVariable )
{
	if (pVariable->IsType(g_pszGUIIntegerType) == 1)
		SetValue(((CGUIIntegerVariable*)pVariable)->GetValue());
}

/*
==========================
CGUIIntegerVariable::Reset
==========================
*/
void CGUIIntegerVariable::Reset( void )
{
	SetValue(m_iMinValue);
}

/*
=============================
CGUIIntegerVariable::AddValue
=============================
*/
void CGUIIntegerVariable::AddValue( const char* pValue )
{
	int value = GetValue();

	SetValue(value + atoi(pValue));
}

/*
=============================
CGUIIntegerVariable::SetValue
=============================
*/
void CGUIIntegerVariable::SetValue( int value )
{
	m_iValue = value;

	if (value < m_iMinValue)
		m_iValue = m_iMinValue;
	else if (m_iMaxValue < value)
		m_iValue = m_iMaxValue;

	SetCvar();
}

/*
============================
CGUIIntegerVariable::SetCvar
============================
*/
void CGUIIntegerVariable::SetCvar( void )
{
	if (Cvar_FindVar(m_szName))
		Cvar_SetValue(m_szName, m_iValue);
}

/*
============================
CGUIIntegerVariable::GetCvar
============================
*/
void CGUIIntegerVariable::GetCvar( void )
{
	cvar_t* pCvar = Cvar_FindVar(m_szName);

	if (pCvar)
		m_iValue = pCvar->value;
}

/*
===================================
CGUIIntegerVariable::InitializeLerp
===================================
*/
void CGUIIntegerVariable::InitializeLerp( void )
{
	m_iValue = m_iMinValue;
	m_iInitialValue = m_iMinValue;
}

/*
====================================
CGUIIntegerVariable::InitializeValue
====================================
*/
void CGUIIntegerVariable::InitializeValue( void )
{
	m_iValue = m_iInitialValue;
}

/*
======================================
CGUIStringVariable::CGUIStringVariable
======================================
*/
CGUIStringVariable::CGUIStringVariable()
{
	m_szValue[0] = 0;
}

/*
=======================================
CGUIStringVariable::~CGUIStringVariable
=======================================
*/
CGUIStringVariable::~CGUIStringVariable()
{
}

/*
============================
CGUIStringVariable::GetValue
============================
*/
const char* CGUIStringVariable::GetValue( void )
{
	return m_szValue;
}

/*
==========================
CGUIStringVariable::IsType
==========================
*/
int CGUIStringVariable::IsType( const char* pType )
{
	if (!strcasecmp(pType, g_pszGUIStringType))
		return 1;

	return CGUIVariable::IsType(pType);
}

/*
=============================
CGUIStringVariable::ReadField
=============================
*/
int CGUIStringVariable::ReadField( const char* pField, CGUIParser* pParser )
{
	if (!strcmp(pField, "VALUE"))
	{
		SetValue(pParser->GetToken());
		return 1;
	}

	return CGUIVariable::ReadField(pField, pParser);
}

/*
========================================
CGUIVariableManager::CGUIVariableManager
========================================
*/
CGUIVariableManager::CGUIVariableManager()
{
	m_fInitialized = 0;
}

/*
============================
CGUIStringVariable::SetValue
============================
*/
void CGUIStringVariable::SetValue( const char* pValue )
{
	strcpy(m_szValue, pValue);
}

/*
============================
CGUIStringVariable::SetValue
============================
*/
void CGUIStringVariable::SetValue( CGUIVariable* pVariable )
{
	if (pVariable->IsType(g_pszGUIStringType) == 1)
		SetValue(((CGUIStringVariable*)pVariable)->GetValue());
}

/*
==============================
CGUIStringVariable::Initialize
==============================
*/
void CGUIStringVariable::Initialize( void )
{
}

/*
============================
CGUIStringVariable::AddValue
============================
*/
void CGUIStringVariable::AddValue( const char* pValue )
{
	strcat(m_szValue, pValue);
}

/*
=========================================
CGUIVariableManager::~CGUIVariableManager
=========================================
*/
CGUIVariableManager::~CGUIVariableManager()
{
	m_fInitialized = 0;

	if (m_pVariables)
	{
		for (int i = 0; i < m_iCount; i++)
			delete m_pVariables[i];

		free(m_pVariables);
	}

	m_iShutdownTime = Sys_Milliseconds();
	m_pVariables = 0;
}

/*
===============================
CGUIVariableManager::Initialize
===============================
*/
int CGUIVariableManager::Initialize( void )
{
	m_iCapacity = 0;
	m_fInitialized = 1;
	m_iCount = 0;
	m_pVariables = 0;
	return 1;
}

/*
==========================
CGUIVariableManager::Parse
==========================
*/
void CGUIVariableManager::Parse( const char* pType, CGUIParser* pParser )
{
	CGUIVariable* pVariable = 0;

	if (!strcmp(pType, "GUI_VARIABLE_FLOAT"))
		pVariable = new CGUIFloatVariable;

	if (!strcmp(pType, "GUI_VARIABLE_STRING"))
		pVariable = new CGUIStringVariable;

	if (pVariable)
	{
		char* pField;

		while ((pField = pParser->GetToken()) != 0 && strcmp(pField, "END"))
			pVariable->ReadField(pField, pParser);

		Add(pVariable);
	}
}

/*
========================
CGUIVariableManager::Add
========================
*/
void CGUIVariableManager::Add( CGUIVariable* pVariable )
{
	if (!Find(pVariable->GetName()))
	{
		if (m_iCount == m_iCapacity)
			Grow();

		if (pVariable->IsType(g_pszGUINumericType) == 1)
			((CGUINumericVariable*)pVariable)->SetStartTime();

		pVariable->Initialize();
		m_pVariables[m_iCount++] = pVariable;
	}
}

/*
================================
CGUIVariableManager::GetVariable
================================
*/
CGUIVariable* CGUIVariableManager::GetVariable( const char* pName )
{
	return Find(pName);
}

/*
================================
CGUIVariableManager::HasVariable
================================
*/
int CGUIVariableManager::HasVariable( const char* pName )
{
	return Find(pName) != 0;
}

/*
=========================
CGUIVariableManager::Find
=========================
*/
CGUIVariable* CGUIVariableManager::Find( const char* pName )
{
	for (int i = 0; i < m_iCount; i++)
	{
		if (!strcmp(m_pVariables[i]->GetName(), pName))
			return m_pVariables[i];
	}

	return 0;
}

/*
=========================
CGUIVariableManager::Grow
=========================
*/
void CGUIVariableManager::Grow( void )
{
	m_iCapacity += GUI_VARIABLES_PER_GROWTH;
	m_pVariables = (CGUIVariable**)realloc(m_pVariables, m_iCapacity * sizeof(CGUIVariable*));
}
