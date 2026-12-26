#include "GUI.h"
#include "GUIRuntime.h"
#include "HalfLife.h"
#include "../Gbx/PauseMenu.h"
#include <string.h>
#include <strings.h>
#include "../Gbx/Jade/String.h"

class CGUISetFrontEndAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

class CGUISetPauseMenuAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

/*
============================
CGUISetFrontEndAction::Parse
============================
*/
void CGUISetFrontEndAction::Parse( CGUIParser* pParser )
{
	m_pszName = Jade_CloneString("GUI_ACTION_SET_FRONT_END");
	m_fInitialized = 1;
}

/*
==============================
CGUISetFrontEndAction::Execute
==============================
*/
void CGUISetFrontEndAction::Execute( CGUI* pGUI )
{
	char szParams[200] = "$param0 $param1 $param2";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParams, -1);
	HalfLife_SetFrontendPack(pParser->GetToken());
	HalfLife_SetFrontendDefinition(pParser->GetToken());

	char* pScreen = pParser->GetToken();
	HalfLife_SetFrontendScreen(strcasecmp(pScreen, "$param2") ? pScreen : NULL);
}

/*
=============================
CGUISetPauseMenuAction::Parse
=============================
*/
void CGUISetPauseMenuAction::Parse( CGUIParser* pParser )
{
	m_pszName = Jade_CloneString("GUI_ACTION_SET_PAUSE_MENU");
	m_fInitialized = 1;
}

/*
===============================
CGUISetPauseMenuAction::Execute
===============================
*/
void CGUISetPauseMenuAction::Execute( CGUI* pGUI )
{
	char szParams[200] = "$param0 $param1 $param2";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParams, -1);
	PauseMenu_SetPack(pParser->GetToken());
	PauseMenu_SetDefinition(pParser->GetToken());

	char* pScreen = pParser->GetToken();
	PauseMenu_SetScreen(strcasecmp(pScreen, "$param2") ? pScreen : NULL);
}

/*
===========================
GUI_CreateSetFrontEndAction
===========================
*/
CGUIAction* GUI_CreateSetFrontEndAction( void )
{
	return new CGUISetFrontEndAction;
}

/*
============================
GUI_CreateSetPauseMenuAction
============================
*/
CGUIAction* GUI_CreateSetPauseMenuAction( void )
{
	return new CGUISetPauseMenuAction;
}
