#include "GUI.h"
#include "GUIRuntime.h"
#include "../engine/cvar.h"
#include "../engine/sys.h"
#include <string.h>
#include <strings.h>

extern const char *g_pszGUINumericType;
extern const char *g_pszGUIStringType;

class CGUISetVariableAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser * );
	virtual void Execute( CGUI *pGUI );
};

class CGUISetVariableVariableAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser * );
	virtual void Execute( CGUI *pGUI );
};

class CGUIAddVariableAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser * );
	virtual void Execute( CGUI *pGUI );
};

class CGUIVCRVariableAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser * );
	virtual void Execute( CGUI *pGUI );
};

void CGUISetVariableAction::Parse( CGUIParser * )
{
	m_fInitialized = 1;
	m_pszName = strdup( "GUI_ACTION_SET_VARIABLE" );
}

void CGUISetVariableAction::Execute( CGUI *pGUI )
{
	CGUIParser *pParser = pGUI->GetParser();

	pParser->Open( "$param0 $param1", -1 );

	const char *pName = pParser->GetToken();
	CGUIVariable *pVariable = pGUI->GetVariableManager()->GetVariable( pName );

	if ( !pVariable )
	{
		Sys_Error( "Unknown GUI variable %s", pName );
		return;
	}

	const char *pValue = pParser->GetToken();
	pVariable->SetValue( !strcasecmp( pValue, "NULL" ) ? "" : pValue );
}

CGUIAction *GUI_CreateSetVariableAction( void )
{
	return new CGUISetVariableAction;
}

void CGUISetVariableVariableAction::Parse( CGUIParser * )
{
	m_fInitialized = 1;
	m_pszName = strdup( "GUI_ACTION_SET_VARIABLE_VARIABLE" );
}

void CGUISetVariableVariableAction::Execute( CGUI *pGUI )
{
	CGUIParser *pParser = pGUI->GetParser();
	CGUIVariableManager *pVariables = pGUI->GetVariableManager();

	pParser->Open( "$param0 $param1", -1 );

	CGUIVariable *pVariable = pVariables->GetVariable( pParser->GetToken() );
	const char *pSource = pParser->GetToken();
	CGUIVariable *pSourceVariable = pVariables->GetVariable( pSource );
	const char *pValue = pSourceVariable ? 0 : Cvar_VariableString( pSource );

	if ( !pSourceVariable && !*pValue )
		return;

	if ( !pVariable )
	{
		Sys_Error( "Missing destination for GUI action %s", m_pszName );
		return;
	}

	if ( pSourceVariable )
		pVariable->SetValue( pSourceVariable );
	else
		pVariable->SetValue( pValue );
}

CGUIAction *GUI_CreateSetVariableVariableAction( void )
{
	return new CGUISetVariableVariableAction;
}

void CGUIAddVariableAction::Parse( CGUIParser * )
{
	m_fInitialized = 1;
	m_pszName = strdup( "GUI_ACTION_ADD_VARIABLE" );
}

void CGUIAddVariableAction::Execute( CGUI *pGUI )
{
	CGUIParser *pParser = pGUI->GetParser();

	pParser->Open( "$param0 $param1", -1 );

	const char *pName = pParser->GetToken();
	CGUIVariable *pVariable = pGUI->GetVariableManager()->GetVariable( pName );

	if ( !pVariable )
	{
		Sys_Error( "Unknown GUI variable %s", pName );
		return;
	}

	const char *pValue = pParser->GetToken();

	if ( pVariable->IsType( g_pszGUINumericType ) == 1 )
		((CGUINumericVariable *)pVariable)->AddValue( pValue );

	if ( pVariable->IsType( g_pszGUIStringType ) == 1 )
		((CGUIStringVariable *)pVariable)->AddValue( pValue );
}

CGUIAction *GUI_CreateAddVariableAction( void )
{
	return new CGUIAddVariableAction;
}

void CGUIVCRVariableAction::Parse( CGUIParser * )
{
	m_fInitialized = 1;
	m_pszName = strdup( "GUI_ACTION_VCR_VARIABLE" );
}

void CGUIVCRVariableAction::Execute( CGUI *pGUI )
{
	CGUIParser *pParser = pGUI->GetParser();

	pParser->Open( "$param0 $param1", -1 );

	const char *pName = pParser->GetToken();
	CGUIVariable *pVariable = pGUI->GetVariableManager()->GetVariable( pName );

	if ( !pVariable )
	{
		Sys_Error( "Unknown GUI variable %s", pName );
		return;
	}

	const char *pCommand = pParser->GetToken();

	if ( pVariable->IsType( g_pszGUINumericType ) == 1 )
	{
		CGUINumericVariable *pNumeric = (CGUINumericVariable *)pVariable;

		if ( !strcmp( pCommand, "PAUSE" ) )
			pNumeric->Stop();
		else if ( !strcmp( pCommand, "PLAY" ) )
			pNumeric->Start();
		else if ( !strcmp( pCommand, "REWIND" ) )
			pNumeric->Restart();
	}
}

CGUIAction *GUI_CreateVCRVariableAction( void )
{
	return new CGUIVCRVariableAction;
}
