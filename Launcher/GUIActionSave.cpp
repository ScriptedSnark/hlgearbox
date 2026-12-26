#include "GUI.h"
#include "GUIRuntime.h"
#include "../Gbx/GameSave.h"
#include "../Gbx/MemFileSystem.h"
#include "../Gbx/SystemSaveInitialize.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "../Gbx/Jade/String.h"

/*
=================
GUI_ReadSaveIndex
=================
*/
int GUI_ReadSaveIndex( CGUI* pGUI, CGUIParser* pParser )
{
	const char* pName = pParser->GetToken();
	CGUIFloatVariable* pVariable = (CGUIFloatVariable*)pGUI->GetVariableManager()->GetVariable(pName);

	return (int)pVariable->GetValue();
}

/*
================
GUI_SetSaveState
================
*/
void GUI_SetSaveState( CGUI* pGUI, const char* pName, int iState )
{
	char szState[16];

	sprintf(szState, "%d", iState);
	pGUI->SetVariable(pName, szState);
}

class CGUIActionGameSave : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );

private:
	void SetCheckState( CGUI* pGUI, int iState );
	int m_iCheckState;
};

/*
=========================
CGUIActionGameSave::Parse
=========================
*/
void CGUIActionGameSave::Parse( CGUIParser* )
{
	m_pszName = Jade_CloneString("GUI_ACTION_GAME_SAVE");
	m_fInitialized = 1;
}

/*
===========================
CGUIActionGameSave::Execute
===========================
*/
void CGUIActionGameSave::Execute( CGUI* pGUI )
{
	char szParameters[] = "$param0 $param1 $param2";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);
	const char* pCommand = pParser->GetToken();

	if (!strcasecmp(pCommand, "Initialize"))
		GameSave_Initialize();

	if (!strcasecmp(pCommand, "Shutdown"))
		GameSave_Shutdown();

	if (!strcmp(pCommand, "ScanSave"))
	{
		int iState;

		switch (GameSave_ScanSave(GUI_ReadSaveIndex(pGUI, pParser)))
		{
		case 1:	iState = 4; break;
		case 2:	iState = 5; break;
		case 3:	iState = 3; break;
		case 5:	iState = 8; break;
		default:	iState = 6; break;
		}

		GUI_SetSaveState(pGUI, "ScanSlotState", iState);
	}

	if (!strcmp(pCommand, "ScanLoad"))
	{
		int iState;

		switch (GameSave_ScanLoad(GUI_ReadSaveIndex(pGUI, pParser)))
		{
		case 1:	iState = 4; break;
		case 2:	iState = 5; break;
		case 3:	iState = 3; break;
		case 4:	iState = 7; break;
		default:	iState = 6; break;
		}

		GUI_SetSaveState(pGUI, "ScanSlotState", iState);
	}

	if (!strcasecmp(pCommand, "SaveToMemFS"))
		GameSave_SaveToMemFS();

	if (!strcasecmp(pCommand, "DeleteMemFSSave"))
		GameSave_DeleteMemFSSave();

	if (!strcasecmp(pCommand, "UpdateCardAvailability"))
		GameSave_UpdateCardAvailability();

	if (!strcasecmp(pCommand, "UpdateListing"))
	{
		int iStart = GUI_ReadSaveIndex(pGUI, pParser);
		int iCount = GUI_ReadSaveIndex(pGUI, pParser);

		GameSave_UpdateListing(iStart, iCount);
	}

	if (!strcasecmp(pCommand, "VerifySpace"))
	{
		int fEnough = GameSave_VerifySpace(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("IsEnoughSpace", fEnough == 1 ? "1" : "0");
	}

	if (!strcasecmp(pCommand, "CreateSave"))
	{
		int fSaved = GameSave_CreateSave(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("CreateSaveState", fSaved == 1 ? "1.0" : "2.0");
	}

	if (!strcasecmp(pCommand, "LoadSave"))
	{
		int fLoaded = GameSave_LoadSave(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("LoadSaveState", fLoaded == 1 ? "1.0" : "2.0");
	}

	if (!strcasecmp(pCommand, "DeleteSave"))
	{
		int fDeleted = GameSave_DeleteSave(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("DeleteSaveState", fDeleted == 1 ? "3.0" : "4.0");
	}

	if (!strcasecmp(pCommand, "FormatCard"))
	{
		int fFormatted = GameSave_FormatCard(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("FormatCardState", fFormatted == 1 ? "3.0" : "4.0");
	}

	if (!strcasecmp(pCommand, "IsOverwrite"))
	{
		int fOverwrite = GameSave_IsOverwrite(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("IsOverwrite", fOverwrite == 1 ? "1" : "0");
	}

	if (!strcasecmp(pCommand, "InitializeCheck"))
		SetCheckState(pGUI, 1);

	if (!strcasecmp(pCommand, "RunCheck"))
		SetCheckState(pGUI, GameSave_RunCheck(m_iCheckState));

	if (!strcasecmp(pCommand, "SetGameName"))
		GameSave_SetGameName(pParser->GetToken());

	if (!strcasecmp(pCommand, "VerifyCardPresence"))
	{
		const char* pVariable = pParser->GetToken();

		pGUI->SetVariable(pVariable, GameSave_VerifyCardPresence() == 1 ? "1" : "0");
	}
}

/*
=================================
CGUIActionGameSave::SetCheckState
=================================
*/
void CGUIActionGameSave::SetCheckState( CGUI* pGUI, int iState )
{
	m_iCheckState = iState;
	GUI_SetSaveState(pGUI, "GameSaveCheckState", iState);
}

class CGUIActionSystemIdentifyState : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );

private:
	void SetState( CGUI* pGUI, int iState );
	int m_iState;
};

/*
====================================
CGUIActionSystemIdentifyState::Parse
====================================
*/
void CGUIActionSystemIdentifyState::Parse( CGUIParser* )
{
	m_iState = 0;
	m_pszName = Jade_CloneString("GUI_ACTION_SYSTEM_IDENTIFY_STATE");
	m_fInitialized = 1;
}

/*
======================================
CGUIActionSystemIdentifyState::Execute
======================================
*/
void CGUIActionSystemIdentifyState::Execute( CGUI* pGUI )
{
	char szParameters[] = "$param0 $param1";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);
	const char* pCommand = pParser->GetToken();

	if (!strcmp(pCommand, "Initialize"))
		SetState(pGUI, 1);
	else if (!strcmp(pCommand, "Run"))
		SetState(pGUI, SystemSave_RunState(m_iState));
	else if (!strcmp(pCommand, "Set"))
	{
		const char* pState = pParser->GetToken();

		if (pState)
			SetState(pGUI, atoi(pState));
	}
}

/*
=======================================
CGUIActionSystemIdentifyState::SetState
=======================================
*/
void CGUIActionSystemIdentifyState::SetState( CGUI* pGUI, int iState )
{
	m_iState = iState;
	GUI_SetSaveState(pGUI, "SystemSaveInitializeState", iState);
}

class CGUIActionSystemSaveManualUse : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

/*
====================================
CGUIActionSystemSaveManualUse::Parse
====================================
*/
void CGUIActionSystemSaveManualUse::Parse( CGUIParser* )
{
	m_pszName = Jade_CloneString("GUI_ACTION_SYSTEM_SAVE_MANUAL_USE");
	m_fInitialized = 1;
}

/*
======================================
CGUIActionSystemSaveManualUse::Execute
======================================
*/
void CGUIActionSystemSaveManualUse::Execute( CGUI* pGUI )
{
	char szParameters[] = "$param0 $param1 $param2";
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);
	const char* pCommand = pParser->GetToken();

	if (!strcmp(pCommand, "MarkStartingSettings"))
		SystemSave_WriteSnapshot("MarkedSettings.cfg");

	if (!strcmp(pCommand, "HaveSettingsChanged"))
	{
		int fWritten = SystemSave_WriteSnapshot("EndingSettings.cfg");
		int fUnchanged = fWritten && MemFS_Compare("MarkedSettings.cfg", "EndingSettings.cfg") == 1;

		pGUI->SetVariable("Options_HaveSettingsChanged", fUnchanged ? "0" : "1");

		MemFS_Remove("MarkedSettings.cfg");
		MemFS_Remove("EndingSettings.cfg");
	}

	if (!strcmp(pCommand, "Scan"))
	{
		int iState;

		switch (SystemSave_CheckLoadSlot(GUI_ReadSaveIndex(pGUI, pParser)))
		{
		case 1:	iState = 4; break;
		case 2:	iState = 5; break;
		case 3:	iState = 3; break;
		case 4:	iState = 7; break;
		default:	iState = 6; break;
		}

		GUI_SetSaveState(pGUI, "LoadSettings_ScanSlotState", iState);
	}

	if (!strcasecmp(pCommand, "Load"))
	{
		int fLoaded = SystemSave_LoadSlot(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("LoadSettings_LoadState", fLoaded == 1 ? "1.0" : "2.0");
	}

	if (!strcasecmp(pCommand, "Format"))
	{
		int fFormatted = SystemSave_FormatSlot(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("SaveSettings_FormatState", fFormatted == 1 ? "10.0" : "11.0");
	}

	if (!strcmp(pCommand, "SaveScan"))
	{
		int iState;

		switch (SystemSave_CheckWriteSlot(GUI_ReadSaveIndex(pGUI, pParser)))
		{
		case 1:	iState = 10; break;
		case 2:	iState = 11; break;
		case 3:	iState = 12; break;
		case 4:	iState = 13; break;
		case 5:	iState = 14; break;
		default:	iState = 3; break;
		}

		GUI_SetSaveState(pGUI, "SaveSettings_ScanSlotState", iState);
	}

	if (!strcasecmp(pCommand, "CreateSave"))
	{
		int fCreated = SystemSave_CreateSlot(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("SaveSettings_CreateSaveState", fCreated == 1 ? "10.0" : "11.0");
	}

	if (!strcasecmp(pCommand, "UpdateSave"))
	{
		int fUpdated = SystemSave_UpdateSlot(GUI_ReadSaveIndex(pGUI, pParser));

		pGUI->SetVariable("SaveSettings_UpdateSaveState", fUpdated == 1 ? "10.0" : "11.0");
	}

	if (!strcasecmp(pCommand, "VerifyCardPresence"))
	{
		int iSlot = GUI_ReadSaveIndex(pGUI, pParser);
		const char* pVariable = pParser->GetToken();

		pGUI->SetVariable(pVariable, SystemSave_VerifyCard(iSlot) == 1 ? "1" : "0");
	}
}

class CGUIActionMemorySave : public CGUIAction
{
public:
	virtual void Parse( CGUIParser* pParser );
	virtual void Execute( CGUI* pGUI );
};

/*
===========================
CGUIActionMemorySave::Parse
===========================
*/
void CGUIActionMemorySave::Parse( CGUIParser* )
{
	m_pszName = Jade_CloneString("GUI_ACTION_MEMORY_SAVE");
	m_fInitialized = 1;
}

/*
=============================
CGUIActionMemorySave::Execute
=============================
*/
void CGUIActionMemorySave::Execute( CGUI* pGUI )
{
	char szParameters[] = "$param0 $param1";
	char szPath[256];
	CGUIParser* pParser = pGUI->GetParser();

	pParser->Open(szParameters, -1);
	const char* pCommand = pParser->GetToken();

	if (!strcasecmp("CreateMemorySave", pCommand))
	{
		pCommand = pParser->GetToken();
		sprintf(szPath, "%s%s", GameSave_GetDirectory(), pCommand);

		char szComment[80] = "";
		Host_SavegameComment(szComment);
		Host_SaveGame(pCommand, szComment);
	}

	if (!strcasecmp("DoesMemorySaveExist", pCommand))
	{
		const char* pSave = pParser->GetToken();

		sprintf(szPath, "%s%s", GameSave_GetDirectory(), pSave);
		pGUI->SetVariable("MemorySaveExists", MemFS_Exists(szPath) == 1 ? "1.0" : "0.0");
	}
}

/*
========================
GUI_CreateGameSaveAction
========================
*/
CGUIAction* GUI_CreateGameSaveAction( void )
{
	return new CGUIActionGameSave;
}

/*
===================================
GUI_CreateSystemIdentifyStateAction
===================================
*/
CGUIAction* GUI_CreateSystemIdentifyStateAction( void )
{
	return new CGUIActionSystemIdentifyState;
}

/*
===================================
GUI_CreateSystemSaveManualUseAction
===================================
*/
CGUIAction* GUI_CreateSystemSaveManualUseAction( void )
{
	return new CGUIActionSystemSaveManualUse;
}

/*
==========================
GUI_CreateMemorySaveAction
==========================
*/
CGUIAction* GUI_CreateMemorySaveAction( void )
{
	return new CGUIActionMemorySave;
}
