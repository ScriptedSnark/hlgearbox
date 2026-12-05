#include "GUI.h"
#include "Kernel.h"
#include "cvar.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define GUI_VARIABLES_PER_GROWTH 10

const char *g_pszGUIVariableType = "Variable";
const char *g_pszGUINumericType = "Numeric";
const char *g_pszGUIFloatType = "Float";
const char *g_pszGUIIntegerType = "Integer";
const char *g_pszGUIStringType = "String";

CGUIVariable::CGUIVariable()
{
	m_szName[0] = 0;
}

CGUIVariable::~CGUIVariable()
{
}

const char *CGUIVariable::GetName( void )
{
	return m_szName;
}

int CGUIVariable::IsType( const char *pType )
{
	return !strcasecmp( pType, g_pszGUIVariableType );
}

int CGUIVariable::ReadField( const char *pField, CGUIParser *pParser )
{
	if ( strcmp( pField, "NAME" ) )
		return 0;

	strcpy( m_szName, pParser->GetToken() );
	return 1;
}

CGUINumericVariable::CGUINumericVariable()
{
	m_fWrap = 0;
	m_fRunning = 0;
	m_fLoop = 0;
	m_iLerpTime = 0;
	m_iStartTime = 0;
}

CGUINumericVariable::~CGUINumericVariable()
{
}

int CGUINumericVariable::IsType( const char *pType )
{
	if ( !strcasecmp( pType, g_pszGUINumericType ) )
		return 1;

	return CGUIVariable::IsType( pType );
}

int CGUINumericVariable::ReadField( const char *pField, CGUIParser *pParser )
{
	int fHandled = 0;

	if ( !strcmp( pField, "WRAP" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_fWrap = !strcasecmp( pField, "TRUE" );
	}

	if ( !strcmp( pField, "LERP_TIME" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		float time = atof( pField );
		m_iLerpTime = time * 1000;
	}

	if ( !strcmp( pField, "LOOP" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_fLoop = !strcasecmp( pField, "TRUE" );
	}

	if ( !strcmp( pField, "RUNNING" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_fRunning = !strcasecmp( pField, "TRUE" );
	}

	if ( !fHandled )
		return CGUIVariable::ReadField( pField, pParser );

	return fHandled;
}

void CGUINumericVariable::Initialize( void )
{
	if ( m_iLerpTime )
		InitializeLerp();
	else
		InitializeValue();
}

void CGUINumericVariable::SetStartTime( void )
{
	m_iStartTime = Sys_Milliseconds();
}

void CGUINumericVariable::Restart( void )
{
	m_iStartTime = Sys_Milliseconds();
	Reset();
}

void CGUINumericVariable::Stop( void )
{
	m_fRunning = 0;
}

void CGUINumericVariable::Start( void )
{
	m_fRunning = 1;
}

CGUIFloatVariable::CGUIFloatVariable()
{
	m_fCvar = 1;
	m_flMaxValue = 0;
	m_flMinValue = 0;
	m_flInitialValue = 0;
}

CGUIFloatVariable::~CGUIFloatVariable()
{
}

float CGUIFloatVariable::GetValue( void )
{
	if ( m_fRunning == 1 )
	{
		uint64_t time = Sys_Milliseconds();
		uint64_t elapsed = Sys_ElapsedMilliseconds( m_iStartTime, time );

		if ( elapsed > m_iLerpTime )
		{
			if ( m_fLoop == 1 )
				m_iStartTime = time;
			else
			{
				m_fRunning = 0;
				elapsed = m_iLerpTime;
			}
		}

		float fraction = (float)elapsed / m_iLerpTime;
		SetValue( m_flMinValue + (m_flMaxValue - m_flMinValue) * fraction );
	}

	GetCvar();
	return m_flValue;
}

int CGUIFloatVariable::IsType( const char *pType )
{
	if ( !strcasecmp( pType, g_pszGUIFloatType ) )
		return 1;

	return CGUINumericVariable::IsType( pType );
}

int CGUIFloatVariable::ReadField( const char *pField, CGUIParser *pParser )
{
	int fHandled = 0;

	if ( !strcmp( pField, "INITIAL_VALUE" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_flInitialValue = atof( pField );
	}

	if ( !strcmp( pField, "MAX_VALUE" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_flMaxValue = atof( pField );
	}

	if ( !strcmp( pField, "MIN_VALUE" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_flMinValue = atof( pField );
	}

	if ( !fHandled )
		return CGUINumericVariable::ReadField( pField, pParser );

	return fHandled;
}

void CGUIFloatVariable::SetValue( const char *pValue )
{
	SetValue( (float)atof( pValue ) );
}

void CGUIFloatVariable::SetValue( CGUIVariable *pVariable )
{
	if ( pVariable->IsType( g_pszGUIFloatType ) == 1 )
		SetValue( ((CGUIFloatVariable *)pVariable)->GetValue() );
}

void CGUIFloatVariable::Reset( void )
{
	SetValue( m_flMinValue );
}

void CGUIFloatVariable::AddValue( const char *pValue )
{
	float value = GetValue();

	SetValue( value + (float)atof( pValue ) );
}

void CGUIFloatVariable::SetValue( float value )
{
	m_flValue = value;

	if ( value < m_flMinValue )
		m_flValue = m_fWrap == 1 ? m_flMaxValue : m_flMinValue;
	else if ( m_flMaxValue < value )
		m_flValue = m_fWrap == 1 ? m_flMinValue : m_flMaxValue;

	SetCvar();
}

void CGUIFloatVariable::SetCvar( void )
{
	if ( m_fCvar == 1 )
	{
		if ( Cvar_FindVar( m_szName ) )
			Cvar_SetValue( m_szName, m_flValue );
		else
			m_fCvar = 0;
	}
}

void CGUIFloatVariable::GetCvar( void )
{
	if ( m_fCvar == 1 )
	{
		cvar_t *pCvar = Cvar_FindVar( m_szName );

		if ( pCvar )
			m_flValue = pCvar->value;
		else
			m_fCvar = 0;
	}
}

void CGUIFloatVariable::InitializeLerp( void )
{
	m_flValue = m_flMinValue;
	m_flInitialValue = m_flMinValue;
}

void CGUIFloatVariable::InitializeValue( void )
{
	m_flValue = m_flInitialValue;
}

CGUIIntegerVariable::CGUIIntegerVariable()
{
	m_iMaxValue = 0;
	m_iMinValue = 0;
	m_iInitialValue = 0;
}

CGUIIntegerVariable::~CGUIIntegerVariable()
{
}

int CGUIIntegerVariable::GetValue( void )
{
	if ( m_fRunning == 1 )
	{
		unsigned int time = Sys_Milliseconds();
		unsigned int elapsed = Sys_ElapsedMilliseconds( m_iStartTime, time );

		if ( elapsed > m_iLerpTime )
		{
			if ( m_fLoop == 1 )
				m_iStartTime = time;
			else
			{
				m_fRunning = 0;
				elapsed = m_iLerpTime;
			}
		}

		float fraction = (float)elapsed / m_iLerpTime;
		SetValue( (int)(m_iMinValue + (m_iMaxValue - m_iMinValue) * fraction) );
	}

	GetCvar();
	return m_iValue;
}

int CGUIIntegerVariable::IsType( const char *pType )
{
	if ( !strcasecmp( pType, g_pszGUIIntegerType ) )
		return 1;

	return CGUINumericVariable::IsType( pType );
}

int CGUIIntegerVariable::ReadField( const char *pField, CGUIParser *pParser )
{
	int fHandled = 0;

	if ( !strcmp( pField, "INITIAL_VALUE" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_iInitialValue = atoi( pField );
	}

	if ( !strcmp( pField, "MAX_VALUE" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_iMaxValue = atoi( pField );
	}

	if ( !strcmp( pField, "MIN_VALUE" ) )
	{
		fHandled = 1;
		pField = pParser->GetToken();
		m_iMinValue = atoi( pField );
	}

	if ( !fHandled )
		return CGUINumericVariable::ReadField( pField, pParser );

	return fHandled;
}

void CGUIIntegerVariable::SetValue( const char *pValue )
{
	SetValue( atoi( pValue ) );
}

void CGUIIntegerVariable::SetValue( CGUIVariable *pVariable )
{
	if ( pVariable->IsType( g_pszGUIIntegerType ) == 1 )
		SetValue( ((CGUIIntegerVariable *)pVariable)->GetValue() );
}

void CGUIIntegerVariable::Reset( void )
{
	SetValue( m_iMinValue );
}

void CGUIIntegerVariable::AddValue( const char *pValue )
{
	int value = GetValue();

	SetValue( value + atoi( pValue ) );
}

void CGUIIntegerVariable::SetValue( int value )
{
	m_iValue = value;

	if ( value < m_iMinValue )
		m_iValue = m_iMinValue;
	else if ( m_iMaxValue < value )
		m_iValue = m_iMaxValue;

	SetCvar();
}

void CGUIIntegerVariable::SetCvar( void )
{
	if ( Cvar_FindVar( m_szName ) )
		Cvar_SetValue( m_szName, m_iValue );
}

void CGUIIntegerVariable::GetCvar( void )
{
	cvar_t *pCvar = Cvar_FindVar( m_szName );

	if ( pCvar )
		m_iValue = pCvar->value;
}

void CGUIIntegerVariable::InitializeLerp( void )
{
	m_iValue = m_iMinValue;
	m_iInitialValue = m_iMinValue;
}

void CGUIIntegerVariable::InitializeValue( void )
{
	m_iValue = m_iInitialValue;
}

CGUIStringVariable::CGUIStringVariable()
{
	m_szValue[0] = 0;
}

CGUIStringVariable::~CGUIStringVariable()
{
}

const char *CGUIStringVariable::GetValue( void )
{
	return m_szValue;
}

int CGUIStringVariable::IsType( const char *pType )
{
	if ( !strcasecmp( pType, g_pszGUIStringType ) )
		return 1;

	return CGUIVariable::IsType( pType );
}

int CGUIStringVariable::ReadField( const char *pField, CGUIParser *pParser )
{
	if ( !strcmp( pField, "VALUE" ) )
	{
		SetValue( pParser->GetToken() );
		return 1;
	}

	return CGUIVariable::ReadField( pField, pParser );
}

void CGUIStringVariable::SetValue( const char *pValue )
{
	strcpy( m_szValue, pValue );
}

void CGUIStringVariable::SetValue( CGUIVariable *pVariable )
{
	if ( pVariable->IsType( g_pszGUIStringType ) == 1 )
		SetValue( ((CGUIStringVariable *)pVariable)->GetValue() );
}

void CGUIStringVariable::Initialize( void )
{
}

void CGUIStringVariable::AddValue( const char *pValue )
{
	strcat( m_szValue, pValue );
}

CGUIVariableManager::CGUIVariableManager()
{
	m_fInitialized = 0;
}

CGUIVariableManager::~CGUIVariableManager()
{
	m_fInitialized = 0;

	if ( m_pVariables )
	{
		for ( int i = 0; i < m_iCount; i++ )
			delete m_pVariables[i];

		free( m_pVariables );
	}

	m_iShutdownTime = Sys_Milliseconds();
	m_pVariables = 0;
}

int CGUIVariableManager::Initialize( void )
{
	m_iCapacity = 0;
	m_fInitialized = 1;
	m_iCount = 0;
	m_pVariables = 0;
	return 1;
}

void CGUIVariableManager::Parse( const char *pType, CGUIParser *pParser )
{
	CGUIVariable *pVariable = 0;

	if ( !strcmp( pType, "GUI_VARIABLE_FLOAT" ) )
		pVariable = new CGUIFloatVariable;

	if ( !strcmp( pType, "GUI_VARIABLE_STRING" ) )
		pVariable = new CGUIStringVariable;

	if ( pVariable )
	{
		char *pField;

		while ( (pField = pParser->GetToken()) != 0 && strcmp( pField, "END" ) )
			pVariable->ReadField( pField, pParser );

		Add( pVariable );
	}
}

void CGUIVariableManager::Add( CGUIVariable *pVariable )
{
	if ( !Find( pVariable->GetName() ) )
	{
		if ( m_iCount == m_iCapacity )
			Grow();

		if ( pVariable->IsType( g_pszGUINumericType ) == 1 )
			((CGUINumericVariable *)pVariable)->SetStartTime();

		pVariable->Initialize();
		m_pVariables[m_iCount++] = pVariable;
	}
}

CGUIVariable *CGUIVariableManager::GetVariable( const char *pName )
{
	return Find( pName );
}

int CGUIVariableManager::HasVariable( const char *pName )
{
	return Find( pName ) != 0;
}

CGUIVariable *CGUIVariableManager::Find( const char *pName )
{
	for ( int i = 0; i < m_iCount; i++ )
	{
		if ( !strcmp( m_pVariables[i]->GetName(), pName ) )
			return m_pVariables[i];
	}

	return 0;
}

void CGUIVariableManager::Grow( void )
{
	m_iCapacity += GUI_VARIABLES_PER_GROWTH;
	m_pVariables = (CGUIVariable **)realloc( m_pVariables, m_iCapacity * sizeof( CGUIVariable * ) );
}
