#include "GUI.h"
#include "GUIRuntime.h"
#include "../Gbx/HLPak.h"
#include <string.h>
#include "../Gbx/Jade/String.h"

class CGUISetGameAction : public CGUIAction
{
public:
	CGUISetGameAction();
	virtual ~CGUISetGameAction();

	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

/*
====================================
CGUISetGameAction::CGUISetGameAction
====================================
*/
CGUISetGameAction::CGUISetGameAction()
{
}

/*
=====================================
CGUISetGameAction::~CGUISetGameAction
=====================================
*/
CGUISetGameAction::~CGUISetGameAction()
{
}

/*
========================
CGUISetGameAction::Parse
========================
*/
void CGUISetGameAction::Parse( CGUIParser* )
{
	m_pszName = Jade_CloneString("GUI_ACTION_SET_GAME");
	m_fInitialized = 1;
}

/*
==========================
CGUISetGameAction::Execute
==========================
*/
void CGUISetGameAction::Execute( CGUI* pGUI )
{
	char szParameters[200] = "$param0 $param1";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);
	// # $param0 == game pak name.  For example, "halflife" or "decay", not "halflife.pak" or "paks/decay.pak".
	GamePak_SetDirectory(pParser->GetToken());
}

/*
=======================
GUI_CreateSetGameAction
=======================
*/
CGUIAction* GUI_CreateSetGameAction( void )
{
	return new CGUISetGameAction;
}
