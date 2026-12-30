#include "GUI.h"
#include "GUIRuntime.h"
#include "../engine/keys.h"
extern "C" {
#include "../engine/cl_input.h"
}
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "../Gbx/Jade/Memory.h"
#include "../Gbx/Jade/String.h"

#define GUI_BIND_PRESETS		4
#define GUI_BIND_ACTIONS		33
#define GUI_BIND_MATCHES		10
#define GUI_BIND_STICK_AXES		8
#define GUI_BIND_KEY_REP_GROWTH	3

#define GUI_BIND_CONTROLLER1	1
#define GUI_BIND_CONTROLLER2	2
#define GUI_BIND_KEYBOARD		4
#define GUI_BIND_MOUSE			8

struct GUIBindAction
{
	char szCommand[40];
	char szGraphic[50];
	char szNumber[50];
	int keys[GUI_BIND_PRESETS + 1];
};

struct GUIBindDevice
{
	char szName[52];
	int iCount;
	GUIBindAction actions[GUI_BIND_ACTIONS];
	int iFirstKey;
	int iLastKey;
};

struct GUIBindKey
{
	int iKey;
	char* pszGraphic;
	int iDevice;
};

int g_fFirstGUIBindHelper = 1;
int g_iGUIBindKeyCount;
int g_iGUIBindKeyCapacity;
GUIBindKey* g_pGUIBindKeys;
GUIBindDevice g_GUIBindController1;
GUIBindDevice g_GUIBindKeyboard;
GUIBindDevice g_GUIBindMouse;
GUIBindDevice g_GUIBindController2;
GUIBindDevice* g_pGUIBindDevice;
int g_GUIStickPresets[GUI_BIND_PRESETS][GUI_BIND_STICK_AXES];

class CGUIBindHelperAction : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );

private:
	void UnbindCommand( const char* pCommand );
	void SaveSettings( CGUI* pGUI );
	void ApplyPreset( CGUI* pGUI, int iPreset );
	void UpdateBind( CGUI* pGUI, CGUIFloatVariable* pBinding, CGUIFloatVariable* pKey );
	void FindPreset( CGUIFloatVariable* pVariable );
	void UpdateCustomBinds( void );
	void BindThumbsticks( int iPreset );

	int m_iDevice;
};

/*
==============
GUI_AddBindKey
==============
*/
void GUI_AddBindKey( int key, const char* pGraphic, int iDevice )
{
	GUIBindKey entry;

	entry.iKey = key;
	entry.pszGraphic = Jade_CloneString(pGraphic);
	entry.iDevice = iDevice;

	if (g_iGUIBindKeyCount == g_iGUIBindKeyCapacity)
	{
		g_iGUIBindKeyCapacity += GUI_BIND_KEY_REP_GROWTH;
		g_pGUIBindKeys = (GUIBindKey*)realloc(g_pGUIBindKeys, g_iGUIBindKeyCapacity * sizeof(GUIBindKey));
	}

	g_pGUIBindKeys[g_iGUIBindKeyCount++] = entry;
}

GUIBindKey* GUI_FindBindKey( int key );

/*
=====================
GUI_SetBindKeyGraphic
=====================
*/
void GUI_SetBindKeyGraphic( int key, const char* pGraphic, int iDevice )
{
	char szGraphic[100];

	strcpy(szGraphic, pGraphic);

	if (strlen(szGraphic) >= 2)
	{
		for (char* p = szGraphic; *p; p++)
			*p = toupper((unsigned char)*p);
	}

	GUIBindKey* pKey = GUI_FindBindKey(key);

	if (pKey)
	{
		free(pKey->pszGraphic);
		pKey->pszGraphic = Jade_CloneString(szGraphic);
	}
	else
		GUI_AddBindKey(key, szGraphic, iDevice);
}

/*
================
GUI_SetStickAxis
================
*/
void GUI_SetStickAxis( kbutton_t* pButton, int fEnabled )
{
	if (fEnabled == 1)
	{
		pButton->down[0] = -1;
		pButton->state = KB_DOWN | KB_IMPULSE_DOWN;
	}
	else
	{
		pButton->down[1] = 0;
		pButton->down[0] = 0;
		pButton->state = (pButton->state & ~(KB_DOWN | KB_IMPULSE_UP)) | KB_IMPULSE_UP;
	}
}

/*
=====================
GUI_BindFloatVariable
=====================
*/
CGUIFloatVariable* GUI_BindFloatVariable( CGUI* pGUI, const char* pName )
{
	CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(pName);

	if (pVariable && pVariable->IsType("Float") == 1)
		return (CGUIFloatVariable*)pVariable;

	return 0;
}

void GUI_InitBindHelper( void );

/*
===========================
CGUIBindHelperAction::Parse
===========================
*/
void CGUIBindHelperAction::Parse( CGUIParser* )
{
	m_fInitialized = 1;
	m_iDevice = 0;
	m_pszName = Jade_CloneString("GUI_ACTION_BIND_HELPER");

	if (g_fFirstGUIBindHelper == 1)
	{
		g_fFirstGUIBindHelper = 0;
		GUI_InitBindHelper();
	}
}

void GUI_DefineBindPreset( GUIBindDevice* pDevice, const char* pName, const char* pCommand, const int* pKeys );
void GUI_TranslateBindGlyphs( CGUI* pGUI );

/*
=============================
CGUIBindHelperAction::Execute
=============================
*/
void CGUIBindHelperAction::Execute( CGUI* pGUI )
{
	char szParameters[200] = "$param0 $param1 $param2 $param3 $param4 $param5 $param6 $param7 $param8 $param9 $param10";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);

	const char* pOp = pParser->GetToken();

	if (!strcmp(pOp, "KEY_REP"))
	{
		int key = atoi(pParser->GetToken());

		GUI_SetBindKeyGraphic(key, pParser->GetToken(), m_iDevice);
	}

	if (!strcmp(pOp, "PRESET"))
	{
		char szName[100], szCommand[100];

		strcpy(szName, pParser->GetToken());
		strcpy(szCommand, pParser->GetToken());

		int keys[GUI_BIND_PRESETS + 1];

		for (int i = 0; i <= GUI_BIND_PRESETS; i++)
			keys[i] = atoi(pParser->GetToken());

		switch (m_iDevice)
		{
		case GUI_BIND_CONTROLLER1:
			GUI_DefineBindPreset(&g_GUIBindController1, szName, szCommand, keys);
			break;
		case GUI_BIND_CONTROLLER2:
			GUI_DefineBindPreset(&g_GUIBindController2, szName, szCommand, keys);
			break;
		case GUI_BIND_KEYBOARD:
			GUI_DefineBindPreset(&g_GUIBindKeyboard, szName, szCommand, keys);
			break;
		case GUI_BIND_MOUSE:
			GUI_DefineBindPreset(&g_GUIBindMouse, szName, szCommand, keys);
			break;
		}
	}

	if (!strcmp(pOp, "CONTROLLER1_MODE"))
	{
		m_iDevice = GUI_BIND_CONTROLLER1;
		g_pGUIBindDevice = &g_GUIBindController1;
	}

	if (!strcmp(pOp, "CONTROLLER2_MODE"))
	{
		m_iDevice = GUI_BIND_CONTROLLER2;
		g_pGUIBindDevice = &g_GUIBindController2;
	}

	if (!strcmp(pOp, "KEYBOARD_MODE"))
	{
		m_iDevice = GUI_BIND_KEYBOARD;
		g_pGUIBindDevice = &g_GUIBindKeyboard;
	}

	if (!strcmp(pOp, "MOUSE_MODE"))
	{
		m_iDevice = GUI_BIND_MOUSE;
		g_pGUIBindDevice = &g_GUIBindMouse;
	}

	if (!strcmp(pOp, "UPDATE_BIND"))
	{
		// #$param0 is the Number variable string to set the to IN_KEY_NUMBER
		CGUIFloatVariable* pBinding = GUI_BindFloatVariable(pGUI, pParser->GetToken());
		CGUIFloatVariable* pKey = GUI_BindFloatVariable(pGUI, pParser->GetToken());

		if (g_pGUIBindDevice && pBinding && pKey)
			UpdateBind(pGUI, pBinding, pKey);
	}

	if (!strcmp(pOp, "UNBIND_ACTION"))
	{
		// # $param0 == the Number variable string corresponding to the action which will be unbound
		CGUIVariable* pVariable = pGUI->GetVariableManager()->GetVariable(pParser->GetToken());

		if (pVariable)
		{
			if (g_pGUIBindDevice)
			{
				for (int i = 0; i < g_pGUIBindDevice->iCount; i++)
				{
					GUIBindAction* pAction = &g_pGUIBindDevice->actions[i];

					if (!strcmp(pAction->szNumber, pVariable->GetName()))
					{
						UnbindCommand(pAction->szCommand);
						pAction->keys[GUI_BIND_PRESETS] = 0;
						break;
					}
				}
			}

			pVariable->SetValue("0");
		}
	}

	if (!strcmp(pOp, "BIND_TITS"))
	{
		CGUIFloatVariable* pVariable = GUI_BindFloatVariable(pGUI, pParser->GetToken());

		if ((m_iDevice & (GUI_BIND_CONTROLLER1 | GUI_BIND_CONTROLLER2)) && pVariable)
			BindThumbsticks(pVariable->GetValue());
	}

	if (!strcmp(pOp, "FIND_PRESET"))
	{
		CGUIFloatVariable* pVariable = GUI_BindFloatVariable(pGUI, pParser->GetToken());

		if (g_pGUIBindDevice && pVariable)
			FindPreset(pVariable);
	}

	if (!strcmp(pOp, "IN_KEY_RANGE_VALID"))
	{
		CGUIFloatVariable* pVariable = GUI_BindFloatVariable(pGUI, pParser->GetToken());
		CGUIFloatVariable* pNumber = GUI_BindFloatVariable(pGUI, "IN_KEY_NUMBER");

		if (pVariable && pNumber)
		{
			pVariable->SetValue(0.0f);
			GUIBindKey* pKey = GUI_FindBindKey(pNumber->GetValue());

			if (pKey && (pKey->iDevice & m_iDevice))
				pVariable->SetValue(1.0f);
		}
	}

	if (!strcmp(pOp, "TRANSLATE_GLYPHS"))
	{
		if (g_pGUIBindDevice)
			GUI_TranslateBindGlyphs(pGUI);
	}

	if (!strcmp(pOp, "APPLY_PRESET"))
	{
		CGUIFloatVariable* pVariable = GUI_BindFloatVariable(pGUI, pParser->GetToken());
		int iPreset = pVariable ? pVariable->GetValue() : 0;

		if (g_pGUIBindDevice && iPreset >= 0 && iPreset <= GUI_BIND_PRESETS)
			ApplyPreset(pGUI, iPreset);
	}

	if (!strcmp(pOp, "UPDATE_CUSTOM_BINDS"))
	{
		if (g_pGUIBindDevice)
			UpdateCustomBinds();
	}

	if (!strcmp(pOp, "SAVE_SETTINGS"))
	{
		if (g_pGUIBindDevice)
			SaveSettings(pGUI);
	}
}

/*
===================================
CGUIBindHelperAction::UnbindCommand
===================================
*/
void CGUIBindHelperAction::UnbindCommand( const char* pCommand )
{
	int keys[GUI_BIND_MATCHES], iCount;

	Key_FindBindings(pCommand, GUI_BIND_MATCHES, 0, &iCount, keys);

	for (int i = 0; i < iCount; i++)
	{
		GUIBindKey* pKey = GUI_FindBindKey(keys[i]);

		if (pKey && (pKey->iDevice & m_iDevice))
			Key_SetBinding(keys[i], "");
	}
}

void GUI_ApplyStickPreset( int localClient, int iPreset );
int GUI_BindKeyForDevice( int iDevice, int key );

/*
==================================
CGUIBindHelperAction::SaveSettings
==================================
*/
void CGUIBindHelperAction::SaveSettings( CGUI* pGUI )
{
	for (int i = 0; i < g_pGUIBindDevice->iCount; i++)
	{
		GUIBindAction* pAction = &g_pGUIBindDevice->actions[i];
		CGUIFloatVariable* pVariable = GUI_BindFloatVariable(pGUI, pAction->szNumber);

		if (!pVariable)
			continue;

		if (!strcmp(pAction->szNumber, "TitsConfigNumber"))
			GUI_ApplyStickPreset((m_iDevice & GUI_BIND_CONTROLLER2) != 0, pVariable->GetValue());
		else
		{
			UnbindCommand(pAction->szCommand);
			int key = pVariable->GetValue();

			if (key > 0)
				Key_SetBinding(GUI_BindKeyForDevice(m_iDevice, key), pAction->szCommand);
			else
				Key_SetBinding(key, "");
		}
	}
}

/*
=================================
CGUIBindHelperAction::ApplyPreset
=================================
*/
void CGUIBindHelperAction::ApplyPreset( CGUI* pGUI, int iPreset )
{
	for (int i = 0; i < g_pGUIBindDevice->iCount; i++)
	{
		GUIBindAction* pAction = &g_pGUIBindDevice->actions[i];
		CGUIFloatVariable* pVariable = GUI_BindFloatVariable(pGUI, pAction->szNumber);

		if (pVariable)
			pVariable->SetValue((float)pAction->keys[iPreset]);
	}
}

/*
================================
CGUIBindHelperAction::UpdateBind
================================
*/
void CGUIBindHelperAction::UpdateBind( CGUI* pGUI, CGUIFloatVariable* pBinding, CGUIFloatVariable* pKey )
{
	int key = GUI_BindKeyForDevice(m_iDevice, pKey->GetValue());
	int oldKey = pBinding->GetValue();

	for (int i = 0; i < g_pGUIBindDevice->iCount; i++)
	{
		GUIBindAction* pAction = &g_pGUIBindDevice->actions[i];

		if (strcmp(pAction->szNumber, pBinding->GetName()))
		{
			CGUIFloatVariable* pVariable = GUI_BindFloatVariable(pGUI, pAction->szNumber);

			if (!pVariable)
				continue;

			int currentKey = pVariable->GetValue();

			if (toupper((unsigned char)currentKey) == toupper((unsigned char)key))
			{
				pAction->keys[GUI_BIND_PRESETS] = oldKey;
				pVariable->SetValue((float)oldKey);
			}
		}
	}

	for (int i = 0; i < g_pGUIBindDevice->iCount; i++)
	{
		GUIBindAction* pAction = &g_pGUIBindDevice->actions[i];

		if (!strcmp(pAction->szNumber, pBinding->GetName()))
			pAction->keys[GUI_BIND_PRESETS] = key;
	}

	pBinding->SetValue((float)key);
}

int GUI_FindStickPreset( int localClient );

/*
================================
CGUIBindHelperAction::FindPreset
================================
*/
void CGUIBindHelperAction::FindPreset( CGUIFloatVariable* pVariable )
{
	int iPreset;

	for (iPreset = 0; iPreset < GUI_BIND_PRESETS; iPreset++)
	{
		int fMatches = 1;

		for (int i = 0; i < g_pGUIBindDevice->iCount; i++)
		{
			GUIBindAction* pAction = &g_pGUIBindDevice->actions[i];
			int key = pAction->keys[iPreset];

			if (!strcmp(pAction->szNumber, "TitsConfigNumber"))
				fMatches = key == GUI_FindStickPreset((m_iDevice & GUI_BIND_CONTROLLER2) != 0);
			else
			{
				int keys[GUI_BIND_MATCHES], iCount;

				Key_FindBindings(pAction->szCommand, GUI_BIND_MATCHES, 0, &iCount, keys);

				int fHasKey = 0;

				for (int j = 0; j < iCount; j++)
				{
					GUIBindKey* pKey = GUI_FindBindKey(keys[j]);

					if (pKey && (pKey->iDevice & m_iDevice) &&
						 (key == keys[j] || toupper((unsigned char)key) == toupper((unsigned char)keys[j])))
						fHasKey = 1;
				}

				fMatches = fHasKey || key == 0;
			}

			if (!fMatches)
				break;
		}

		if (fMatches)
			break;
	}

	pVariable->SetValue((float)iPreset);
}

/*
=======================================
CGUIBindHelperAction::UpdateCustomBinds
=======================================
*/
void CGUIBindHelperAction::UpdateCustomBinds( void )
{
	for (int i = 0; i < g_pGUIBindDevice->iCount; i++)
	{
		GUIBindAction* pAction = &g_pGUIBindDevice->actions[i];

		if (!strcmp(pAction->szNumber, "TitsConfigNumber"))
			pAction->keys[GUI_BIND_PRESETS] = GUI_FindStickPreset((m_iDevice & GUI_BIND_CONTROLLER2) != 0);
		else
		{
			int keys[GUI_BIND_MATCHES], iCount;

			Key_FindBindings(pAction->szCommand, GUI_BIND_MATCHES, 0, &iCount, keys);

			pAction->keys[GUI_BIND_PRESETS] = -1;

			for (int j = 0; j < iCount; j++)
			{
				GUIBindKey* pKey = GUI_FindBindKey(keys[j]);

				if (pKey && (pKey->iDevice & m_iDevice))
				{
					pAction->keys[GUI_BIND_PRESETS] = keys[j];
					break;
				}
			}
		}
	}
}

/*
=====================================
CGUIBindHelperAction::BindThumbsticks
=====================================
*/
void CGUIBindHelperAction::BindThumbsticks( int iPreset )
{
	for (int i = 0; i < g_pGUIBindDevice->iCount; i++)
	{
		GUIBindAction* pAction = &g_pGUIBindDevice->actions[i];

		if (!strcmp(pAction->szNumber, "TitsConfigNumber"))
		{
			pAction->keys[GUI_BIND_PRESETS] = iPreset;
			break;
		}
	}
}

/*
====================
GUI_DefineBindPreset
====================
*/
void GUI_DefineBindPreset( GUIBindDevice* pDevice, const char* pName, const char* pCommand, const int* pKeys )
{
	char szGraphic[64], szNumber[64];

	strcpy(szGraphic, pName);
	strcat(szGraphic, "Graphic");
	strcpy(szNumber, pName);
	strcat(szNumber, "Number");

	for (int i = 0; i < pDevice->iCount; i++)
	{
		GUIBindAction* pAction = &pDevice->actions[i];

		if (!strcmp(pAction->szGraphic, szGraphic) && !strcmp(pAction->szNumber, szNumber) &&
			 !strcmp(pAction->szCommand, pCommand))
		{
			memcpy(pAction->keys, pKeys, sizeof(pAction->keys));
			return;
		}
	}

	if (pDevice->iCount == GUI_BIND_ACTIONS)
		return;

	GUIBindAction* pAction = &pDevice->actions[pDevice->iCount++];
	strcpy(pAction->szCommand, pCommand);
	strcpy(pAction->szGraphic, szGraphic);
	strcpy(pAction->szNumber, szNumber);
	memcpy(pAction->keys, pKeys, sizeof(pAction->keys));
}

/*
==================
GUI_InitBindHelper
==================
*/
void GUI_InitBindHelper( void )
{
	int presets[GUI_BIND_PRESETS][GUI_BIND_STICK_AXES] =
	{
		{ 1, 1, 0, 0, 0, 0, 1, 1 },
		{ 0, 0, 1, 1, 1, 1, 0, 0 },
		{ 1, 0, 0, 1, 0, 1, 1, 0 },
		{ 0, 1, 1, 0, 1, 0, 0, 1 }
	};

	memcpy(g_GUIStickPresets, presets, sizeof(presets));

	g_GUIBindController1.iCount = 0;
	g_GUIBindKeyboard.iCount = 0;
	g_GUIBindMouse.iCount = 0;
	g_GUIBindController2.iCount = 0;

	strcpy(g_GUIBindController1.szName, "Dualshock 1");
	strcpy(g_GUIBindKeyboard.szName, "Keyboard");
	strcpy(g_GUIBindMouse.szName, "Mouse");
	strcpy(g_GUIBindController2.szName, "Dualshock 2");

	g_GUIBindController1.iFirstKey = 210;
	g_GUIBindController1.iLastKey = 225;
	g_GUIBindKeyboard.iFirstKey = 9;
	g_GUIBindKeyboard.iLastKey = 152;
	g_GUIBindMouse.iFirstKey = 200;
	g_GUIBindMouse.iLastKey = 202;
	g_GUIBindController2.iFirstKey = 310;
	g_GUIBindController2.iLastKey = 325;
}

/*
===============
GUI_FindBindKey
===============
*/
GUIBindKey* GUI_FindBindKey( int key )
{
	for (int i = 0; i < g_iGUIBindKeyCount; i++)
	{
		if (g_pGUIBindKeys[i].iKey == key)
			return &g_pGUIBindKeys[i];
	}

	return 0;
}

/*
=======================
GUI_TranslateBindGlyphs
=======================
*/
void GUI_TranslateBindGlyphs( CGUI* pGUI )
{
	for (int i = 0; i < g_pGUIBindDevice->iCount; i++)
	{
		GUIBindAction* pAction = &g_pGUIBindDevice->actions[i];
		CGUIVariable* pNumber = pGUI->GetVariableManager()->GetVariable(pAction->szNumber);

		if (!pNumber)
			continue;

		int key = 0;

		if (pNumber->IsType("Float") == 1)
			key = ((CGUIFloatVariable*)pNumber)->GetValue();

		CGUIVariable* pGraphic = pGUI->GetVariableManager()->GetVariable(pAction->szGraphic);

		if (pGraphic)
		{
			char szGraphic[256] = "= ";
			GUIBindKey* pKey = GUI_FindBindKey(key);

			if (pKey)
				strcat(szGraphic, pKey->pszGraphic);

			pGraphic->SetValue(szGraphic);
		}
	}
}

/*
====================
GUI_BindKeyForDevice
====================
*/
int GUI_BindKeyForDevice( int iDevice, int key )
{
	if (iDevice & GUI_BIND_CONTROLLER1)
	{
		if (key >= 310 && key < 336)
			key -= 100;
	}
	else if (iDevice & GUI_BIND_CONTROLLER2)
	{
		if (key >= 210 && key < 236)
			key += 100;
	}
	else if (iDevice & GUI_BIND_KEYBOARD)
	{
		if (key >= 'A' && key <= 'Z')
			key += 'a' - 'A';
	}

	return key;
}

/*
===================
GUI_FindStickPreset
===================
*/
int GUI_FindStickPreset( int localClient )
{
	int axes[GUI_BIND_STICK_AXES];

	axes[0] = in_leftStickSideMove[localClient].state & KB_DOWN;
	axes[1] = in_leftStickForwardMove[localClient].state & KB_DOWN;
	axes[2] = in_rightStickForwardMove[localClient].state & KB_DOWN;
	axes[3] = in_rightStickSideMove[localClient].state & KB_DOWN;
	axes[4] = in_leftStickYLook[localClient].state & KB_DOWN;
	axes[5] = in_leftStickXLook[localClient].state & KB_DOWN;
	axes[6] = in_rightStickYLook[localClient].state & KB_DOWN;
	axes[7] = in_rightStickXLook[localClient].state & KB_DOWN;

	for (int i = 0; i < GUI_BIND_PRESETS; i++)
	{
		if (!memcmp(g_GUIStickPresets[i], axes, sizeof(axes)))
			return i;
	}

	return -1;
}

/*
====================
GUI_ApplyStickPreset
====================
*/
void GUI_ApplyStickPreset( int localClient, int iPreset )
{
	if (iPreset < 0 || iPreset >= GUI_BIND_PRESETS)
		return;

	int* pAxes = g_GUIStickPresets[iPreset];
	GUI_SetStickAxis(&in_leftStickSideMove[localClient], pAxes[0]);
	GUI_SetStickAxis(&in_leftStickForwardMove[localClient], pAxes[1]);
	GUI_SetStickAxis(&in_rightStickForwardMove[localClient], pAxes[2]);
	GUI_SetStickAxis(&in_rightStickSideMove[localClient], pAxes[3]);
	GUI_SetStickAxis(&in_leftStickYLook[localClient], pAxes[4]);
	GUI_SetStickAxis(&in_leftStickXLook[localClient], pAxes[5]);
	GUI_SetStickAxis(&in_rightStickYLook[localClient], pAxes[6]);
	GUI_SetStickAxis(&in_rightStickXLook[localClient], pAxes[7]);

	int iFirstKey = localClient ? 326 : 226;
	int iForward = iFirstKey;
	int iSide = iFirstKey;

	if (iPreset & 1)
		iForward += 4;

	if (iPreset == 1 || iPreset == 2)
		iSide += 4;

	if (localClient)
	{
		Key_SetBinding(iForward, "+forward 1");
		Key_SetBinding(iForward + 1, "+back 1");
		Key_SetBinding(iSide + 2, "+moveleft 1");
		Key_SetBinding(iSide + 3, "+moveright 1");
	}
	else
	{
		Key_SetBinding(iForward, "+forward 0");
		Key_SetBinding(iForward + 1, "+back 0");
		Key_SetBinding(iSide + 2, "+moveleft 0");
		Key_SetBinding(iSide + 3, "+moveright 0");
	}

	int iClearForward = iFirstKey + 4 - (iForward - iFirstKey);
	int iClearSide = iFirstKey + 4 - (iSide - iFirstKey);

	Key_ClearBinding(iClearForward);
	Key_ClearBinding(iClearForward + 1);
	Key_ClearBinding(iClearSide + 2);
	Key_ClearBinding(iClearSide + 3);
}

/*
==========================
GUI_CreateBindHelperAction
==========================
*/
CGUIAction* GUI_CreateBindHelperAction( void )
{
	return new CGUIBindHelperAction;
}
