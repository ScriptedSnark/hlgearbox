#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/cmd.h"
#include "../engine/render.h"
#include "GUI.h"
#include "GUIRuntime.h"
#include "GUIScreen.h"
#include "../Gbx/Jade/String.h"

#define GUI_ACTION_TEXT_LENGTH 200

extern int g_iGUIViewportX, g_iGUIViewportY;
extern int g_iGUIViewportWidth, g_iGUIViewportHeight;

int g_fGUIOriginalWidth;
int g_fGUIOriginalHeight;
int g_fGUIMinimumWidth;
int g_fGUIMinimumHeight;
int g_iGUIOriginalWidth;
int g_iGUIOriginalHeight;
int g_iGUIMinimumWidth;
int g_iGUIMinimumHeight;

class CGUIActionSetFocus : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

class CGUIActionAppString : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

class CGUIActionExit : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

class CGUIActionRefresh : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

class CGUIActionModifyViewport : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );

private:
	void SetViewport( int width, int height );
};

class CGUIActionPrintf : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

class CGUIActionCopyAttribute : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

/*
=========================
CGUIActionSetFocus::Parse
=========================
*/
void CGUIActionSetFocus::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_SET_FOCUS");
}

/*
===========================
CGUIActionSetFocus::Execute
===========================
*/
void CGUIActionSetFocus::Execute( CGUI* pGUI )
{
	char szParameter[GUI_ACTION_TEXT_LENGTH] = "$param0";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameter, -1);

	const char* pszFocus = pParser->GetToken();

	if (pGUI->GetVariableManager()->HasVariable(pszFocus))
	{
		CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(pszFocus);

		if (pVariable->IsType("String"))
			pszFocus = ((CGUIStringVariable*)pVariable)->GetValue();
		else
			pszFocus = NULL;
	}

	pGUI->SetScreen(pszFocus);
}

/*
==========================
CGUIActionAppString::Parse
==========================
*/
void CGUIActionAppString::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_APP_STRING");
}

/*
============================
CGUIActionAppString::Execute
============================
*/
void CGUIActionAppString::Execute( CGUI* pGUI )
{
	CGUIParser* pParser = pGUI->GetParser();
	char szCommand[GUI_ACTION_TEXT_LENGTH];

	szCommand[0] = '\0';

	for (int i = 0; ; i++)
	{
		char szParameter[16];
		char szText[GUI_ACTION_TEXT_LENGTH];

		sprintf(szParameter, "$param%d", i);
		strcpy(szText, szParameter);
		pParser->Open(szText, -1);

		const char* pszToken = pParser->GetToken();

		if (!strcmp(pszToken, szParameter))
			break;

		strcat(szCommand, pszToken);
		strcat(szCommand, " ");
	}

	Cbuf_AddText(szCommand);
	Cbuf_AddText("\n");
}

/*
=====================
CGUIActionExit::Parse
=====================
*/
void CGUIActionExit::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_EXIT");
}

/*
=======================
CGUIActionExit::Execute
=======================
*/
void CGUIActionExit::Execute( CGUI* pGUI )
{
	pGUI->SetExit(1);
}

/*
========================
CGUIActionRefresh::Parse
========================
*/
void CGUIActionRefresh::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_REFRESH");
}

/*
==========================
CGUIActionRefresh::Execute
==========================
*/
void CGUIActionRefresh::Execute( CGUI* pGUI )
{
	pGUI->SetRestart(1);
	pGUI->SetExit(1);
}

/*
===============================
CGUIActionModifyViewport::Parse
===============================
*/
void CGUIActionModifyViewport::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_MODIFY_VIEWPORT");
}

/*
=================================
CGUIActionModifyViewport::Execute
=================================
*/
void CGUIActionModifyViewport::Execute( CGUI* pGUI )
{
	char szParameter[GUI_ACTION_TEXT_LENGTH] = "$param0";

	if (!g_fGUIOriginalWidth)
	{
		g_fGUIOriginalWidth = 1;
		g_iGUIOriginalWidth = glwidth;
	}

	if (!g_fGUIOriginalHeight)
	{
		g_fGUIOriginalHeight = 1;
		g_iGUIOriginalHeight = glheight;
	}

	if (!g_fGUIMinimumWidth)
	{
		g_fGUIMinimumWidth = 1;
		g_iGUIMinimumWidth = glwidth / 10;
	}

	if (!g_fGUIMinimumHeight)
	{
		g_fGUIMinimumHeight = 1;
		g_iGUIMinimumHeight = glheight / 10;
	}

	CGUIParser* pParser = pGUI->GetParser();
	pParser->Open(szParameter, -1);

	CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(pParser->GetToken());
	float scale = 1;

	if (pVariable->IsType("Float"))
		scale = ((CGUIFloatVariable*)pVariable)->GetValue();

	if (scale > 0.99f)
	{
		SetViewport(g_iGUIOriginalWidth, g_iGUIOriginalHeight);
	}
	else
	{
		int width = g_iGUIMinimumWidth + (g_iGUIOriginalWidth - g_iGUIMinimumWidth) * scale;
		int height = g_iGUIMinimumHeight + (g_iGUIOriginalHeight - g_iGUIMinimumHeight) * scale;

		SetViewport(width, height);
	}

	if (g_iGUIViewportX < 0 || g_iGUIViewportY < 0)
		SetViewport(g_iGUIOriginalWidth, g_iGUIOriginalHeight);
	else if (g_iGUIViewportX > glwidth / 2 || g_iGUIViewportY > glheight / 2)
		SetViewport(g_iGUIMinimumWidth, g_iGUIMinimumHeight);
}

/*
=====================================
CGUIActionModifyViewport::SetViewport
=====================================
*/
void CGUIActionModifyViewport::SetViewport( int width, int height )
{
	g_iGUIViewportWidth = width;
	g_iGUIViewportHeight = height;
	g_iGUIViewportX = glwidth / 2 - width / 2;
	g_iGUIViewportY = glheight / 2 - height / 2;
}

/*
=======================
CGUIActionPrintf::Parse
=======================
*/
void CGUIActionPrintf::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_PRINTF");
}

/*
=========================
CGUIActionPrintf::Execute
=========================
*/
void CGUIActionPrintf::Execute( CGUI* pGUI )
{
	char szParameter[GUI_ACTION_TEXT_LENGTH] = "$param0";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameter, -1);

	const char* pszText = pParser->GetToken();
}

/*
==============================
CGUIActionCopyAttribute::Parse
==============================
*/
void CGUIActionCopyAttribute::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_COPY_ATTRIBUTE");
}

/*
================================
CGUIActionCopyAttribute::Execute
================================
*/
void CGUIActionCopyAttribute::Execute( CGUI* pGUI )
{
	char szParameters[GUI_ACTION_TEXT_LENGTH] = "$param0 $param1 $param2";
	char szAttribute[GUI_VARIABLE_NAME_LENGTH];
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);

	CGUIElement* pDestination = pGUI->FindElement(pParser->GetToken());
	CGUIElement* pSource = pGUI->FindElement(pParser->GetToken());

	strcpy(szAttribute, pParser->GetToken());
	pDestination->CopyProperty(szAttribute, pSource);
}

/*
========================
GUI_CreateSetFocusAction
========================
*/
CGUIAction* GUI_CreateSetFocusAction( void )
{
	return new CGUIActionSetFocus;
}

/*
=========================
GUI_CreateAppStringAction
=========================
*/
CGUIAction* GUI_CreateAppStringAction( void )
{
	return new CGUIActionAppString;
}

/*
====================
GUI_CreateExitAction
====================
*/
CGUIAction* GUI_CreateExitAction( void )
{
	return new CGUIActionExit;
}

/*
=======================
GUI_CreateRefreshAction
=======================
*/
CGUIAction* GUI_CreateRefreshAction( void )
{
	return new CGUIActionRefresh;
}

/*
==============================
GUI_CreateModifyViewportAction
==============================
*/
CGUIAction* GUI_CreateModifyViewportAction( void )
{
	return new CGUIActionModifyViewport;
}

/*
======================
GUI_CreatePrintfAction
======================
*/
CGUIAction* GUI_CreatePrintfAction( void )
{
	return new CGUIActionPrintf;
}

/*
=============================
GUI_CreateCopyAttributeAction
=============================
*/
CGUIAction* GUI_CreateCopyAttributeAction( void )
{
	return new CGUIActionCopyAttribute;
}
