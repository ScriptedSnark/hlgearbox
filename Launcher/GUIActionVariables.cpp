#include "GUI.h"
#include "GUIRuntime.h"
#include "../engine/cvar.h"
#include "../engine/sys.h"
#include <string.h>
#include <strings.h>
#include "../Gbx/Jade/String.h"

extern const char* g_pszGUINumericType;
extern const char* g_pszGUIStringType;

class CGUISetVariableAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* );
	virtual void Execute( CGUI* pGUI );
};

class CGUISetVariableVariableAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* );
	virtual void Execute( CGUI* pGUI );
};

class CGUIAddVariableAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* );
	virtual void Execute( CGUI* pGUI );
};

class CGUIVCRVariableAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* );
	virtual void Execute( CGUI* pGUI );
};

/*
============================
CGUISetVariableAction::Parse
============================
*/
void CGUISetVariableAction::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_SET_VARIABLE");
}

/*
==============================
CGUISetVariableAction::Execute
==============================
*/
void CGUISetVariableAction::Execute( CGUI* pGUI )
{
	char szParameters[200] = "$param0 $param1";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);

	char szName[100];
	strcpy(szName, pParser->GetToken());

	CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(szName);
	const char* pValue = pParser->GetToken();

	if (!strcasecmp(pValue, "NULL"))
		pVariable->SetValue("");
	else
		pVariable->SetValue(pValue);
}

/*
===========================
GUI_CreateSetVariableAction
===========================
*/
CGUIAction* GUI_CreateSetVariableAction( void )
{
	return new CGUISetVariableAction;
}

/*
====================================
CGUISetVariableVariableAction::Parse
====================================
*/
void CGUISetVariableVariableAction::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_SET_VARIABLE_VARIABLE");
}

/*
======================================
CGUISetVariableVariableAction::Execute
======================================
*/
void CGUISetVariableVariableAction::Execute( CGUI* pGUI )
{
	char szParameters[200] = "$param0 $param1";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);

	CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(pParser->GetToken());
	const char* pSource = pParser->GetToken();

	if (pGUI->GetVariableManager()->HasVariable(pSource) == 1)
		pVariable->SetValue(pGUI->GetVariableManager()->GetVariable(pSource));
	else
	{
		const char* pValue = Cvar_VariableString(pSource);

		if (*pValue)
			pVariable->SetValue(pValue);
	}
}

/*
===================================
GUI_CreateSetVariableVariableAction
===================================
*/
CGUIAction* GUI_CreateSetVariableVariableAction( void )
{
	return new CGUISetVariableVariableAction;
}

/*
============================
CGUIAddVariableAction::Parse
============================
*/
void CGUIAddVariableAction::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_ADD_VARIABLE");
}

/*
==============================
CGUIAddVariableAction::Execute
==============================
*/
void CGUIAddVariableAction::Execute( CGUI* pGUI )
{
	char szParameters[200] = "$param0 $param1";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);

	char szName[100];
	strcpy(szName, pParser->GetToken());

	const char* pValue = pParser->GetToken();
	CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(szName);

	if (pVariable->IsType(g_pszGUINumericType) == 1)
		((CGUINumericVariable*)pVariable)->AddValue(pValue);

	if (pVariable->IsType(g_pszGUIStringType) == 1)
		((CGUIStringVariable*)pVariable)->AddValue(pValue);
}

/*
===========================
GUI_CreateAddVariableAction
===========================
*/
CGUIAction* GUI_CreateAddVariableAction( void )
{
	return new CGUIAddVariableAction;
}

/*
============================
CGUIVCRVariableAction::Parse
============================
*/
void CGUIVCRVariableAction::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_VCR_VARIABLE");
}

/*
==============================
CGUIVCRVariableAction::Execute
==============================
*/
void CGUIVCRVariableAction::Execute( CGUI* pGUI )
{
	char szParameters[200] = "$param0 $param1";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);

	char szName[100], szCommand[100];

	strcpy(szName, pParser->GetToken());
	strcpy(szCommand, pParser->GetToken());

	CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(szName);

	if (pVariable->IsType(g_pszGUINumericType) == 1)
	{
		CGUINumericVariable* pNumeric = (CGUINumericVariable*)pVariable;

		if (!strcmp(szCommand, "PAUSE"))
			pNumeric->Stop();
		else if (!strcmp(szCommand, "PLAY"))
			pNumeric->Start();
		else if (!strcmp(szCommand, "REWIND"))
			pNumeric->Restart();
	}
}

/*
===========================
GUI_CreateVCRVariableAction
===========================
*/
CGUIAction* GUI_CreateVCRVariableAction( void )
{
	return new CGUIVCRVariableAction;
}
