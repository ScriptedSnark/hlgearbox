#include "GUI.h"
#include "GUIRuntime.h"
#include <string.h>

#include "../engine/vid.h"
#include "../Gbx/Jade/String.h"

class CGUIActionDisplayMode : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

/*
============================
CGUIActionDisplayMode::Parse
============================
*/
void CGUIActionDisplayMode::Parse( CGUIParser* pParser )
{
	m_pszName = Jade_CloneString("GUI_ACTION_DISPLAY_MODE");
	m_fInitialized = 1;
}

/*
==============================
CGUIActionDisplayMode::Execute
==============================
*/
void CGUIActionDisplayMode::Execute( CGUI* pGUI )
{
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open("$param0", -1);

	char* pMode = pParser->GetToken();

	if (!pMode)
		return;

	if (!strcmp(pMode, "NTSC"))
		GL_SetDisplayMode(0);

	if (!strcmp(pMode, "PAL"))
		GL_SetDisplayMode(1);
}

/*
===========================
GUI_CreateDisplayModeAction
===========================
*/
CGUIAction* GUI_CreateDisplayModeAction()
{
	return new CGUIActionDisplayMode;
}
