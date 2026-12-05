#include "GUI.h"
#include "GUIRuntime.h"
#include "HalfLife.h"
#include "../Gbx/PauseMenu.h"
#include <string.h>
#include <strings.h>

class CGUISetFrontEndAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser *pParser );
	virtual void Execute( CGUI *pGUI );
};

class CGUISetPauseMenuAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser *pParser );
	virtual void Execute( CGUI *pGUI );
};

void CGUISetFrontEndAction::Parse( CGUIParser *pParser )
{
	m_pszName = strdup( "GUI_ACTION_SET_FRONT_END" );
	m_fInitialized = 1;
}

void CGUISetFrontEndAction::Execute( CGUI *pGUI )
{
	char szParams[200] = "$param0 $param1 $param2";
	CGUIParser *pParser = pGUI->GetParser();

	pParser->Open( szParams, -1 );
	HalfLife_SetFrontendPack( pParser->GetToken() );
	HalfLife_SetFrontendDefinition( pParser->GetToken() );

	char *pScreen = pParser->GetToken();
	HalfLife_SetFrontendScreen( strcasecmp( pScreen, "$param2" ) ? pScreen : NULL );
}

void CGUISetPauseMenuAction::Parse( CGUIParser *pParser )
{
	m_pszName = strdup( "GUI_ACTION_SET_PAUSE_MENU" );
	m_fInitialized = 1;
}

void CGUISetPauseMenuAction::Execute( CGUI *pGUI )
{
	char szParams[200] = "$param0 $param1 $param2";
	CGUIParser *pParser = pGUI->GetParser();

	pParser->Open( szParams, -1 );
	PauseMenu_SetPack( pParser->GetToken() );
	PauseMenu_SetDefinition( pParser->GetToken() );

	char *pScreen = pParser->GetToken();
	PauseMenu_SetScreen( strcasecmp( pScreen, "$param2" ) ? pScreen : NULL );
}

CGUIAction *GUI_CreateSetFrontEndAction( void )
{
	return new CGUISetFrontEndAction;
}

CGUIAction *GUI_CreateSetPauseMenuAction( void )
{
	return new CGUISetPauseMenuAction;
}
