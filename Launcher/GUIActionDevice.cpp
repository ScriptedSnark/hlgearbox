#include "GUI.h"
#include "GUIRuntime.h"
#include "../Gbx/Pad.h"
#include "../Gbx/USBMouse.h"
#include "../engine/sys.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/String.h"

extern "C" {
extern int g_fKeyboardConnected;
}

class CGUIIsDeviceConnectedAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

class CGUIVibrateAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

/*
==================================
CGUIIsDeviceConnectedAction::Parse
==================================
*/
void CGUIIsDeviceConnectedAction::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_pszName = Jade_CloneString("GUI_ACTION_IS_DEVICE_CONNECTED");
}

/*
====================================
CGUIIsDeviceConnectedAction::Execute
====================================
*/
void CGUIIsDeviceConnectedAction::Execute( CGUI* pGUI )
{
	char szParameters[200] = "$param0 $param1";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);

	CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(pParser->GetToken());

	if (!pVariable)
	{
		Sys_Error("Missing GUI_ACTION_IS_DEVICE_CONNECTED variable");
		return;
	}

	const char* pDevice = pParser->GetToken();
	int connected = 0;

	if (!strcmp(pDevice, "DUALSHOCK1"))
		connected = padReady[0] == 1;
	else if (!strcmp(pDevice, "KEYBOARD"))
		connected = g_fKeyboardConnected == 1;
	else if (!strcmp(pDevice, "MOUSE"))
		connected = g_fMouseConnected == 1;
	else if (!strcmp(pDevice, "DUALSHOCK2"))
		connected = padReady[1] == 1;
	else if (!strcmp(pDevice, "ANY"))
		connected = padReady[0] == 1 || g_fKeyboardConnected == 1 || g_fMouseConnected == 1 || padReady[1] == 1;
	else if (!strcmp(pDevice, "ALL_DEVICE_HASH"))
	{
		if (padReady[0] == 1)
			connected |= 1;

		if (g_fKeyboardConnected == 1)
			connected |= 2;

		if (g_fMouseConnected == 1)
			connected |= 4;

		if (padReady[1] == 1)
			connected |= 8;
	}

	char szValue[16];
	sprintf(szValue, "%d", connected);
	pVariable->SetValue(szValue);
}

/*
========================
CGUIVibrateAction::Parse
========================
*/
void CGUIVibrateAction::Parse( CGUIParser* )
{
	m_pszName = Jade_CloneString("GUI_ACTION_VIBRATE");
	m_fInitialized = 1;
}

/*
==========================
CGUIVibrateAction::Execute
==========================
*/
void CGUIVibrateAction::Execute( CGUI* pGUI )
{
	char szParameters[200] = "$param0 $param1 $param2 $param3";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);

	CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(pParser->GetToken());

	if (!pVariable)
	{
		Sys_Error("Missing GUI_ACTION_VIBRATE variable");
		return;
	}

	int localClient = 0;

	if (pVariable->IsType("Float") == 1)
		localClient = ((CGUIFloatVariable*)pVariable)->GetValue();

	unsigned char small = atoi(pParser->GetToken());
	unsigned char large = atoi(pParser->GetToken());
	float duration = atof(pParser->GetToken());

	Pad_QueueActuators(localClient, small, large, duration);
}

/*
=================================
GUI_CreateIsDeviceConnectedAction
=================================
*/
CGUIAction* GUI_CreateIsDeviceConnectedAction( void )
{
	return new CGUIIsDeviceConnectedAction;
}

/*
=======================
GUI_CreateVibrateAction
=======================
*/
CGUIAction* GUI_CreateVibrateAction( void )
{
	return new CGUIVibrateAction;
}
