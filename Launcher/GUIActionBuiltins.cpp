#include "GUI.h"
#include <stdlib.h>

CGUIAction* GUI_CreatePlaySoundAction( void );
CGUIAction* GUI_CreateSetFocusAction( void );
CGUIAction* GUI_CreateAppStringAction( void );
CGUIAction* GUI_CreateExitAction( void );
CGUIAction* GUI_CreateRefreshAction( void );
CGUIAction* GUI_CreateSetVariableAction( void );
CGUIAction* GUI_CreateSetVariableVariableAction( void );
CGUIAction* GUI_CreateAddVariableAction( void );
CGUIAction* GUI_CreateSetGameAction( void );
CGUIAction* GUI_CreateModifyViewportAction( void );
CGUIAction* GUI_CreateVCRVariableAction( void );
CGUIAction* GUI_CreateAddOnStateAction( void );
CGUIAction* GUI_CreatePrintfAction( void );
CGUIAction* GUI_CreateCopyAttributeAction( void );
CGUIAction* GUI_CreateSetFrontEndAction( void );
CGUIAction* GUI_CreateSetPauseMenuAction( void );
CGUIAction* GUI_CreateGameSaveAction( void );
CGUIAction* GUI_CreateSystemIdentifyStateAction( void );
CGUIAction* GUI_CreateIsDeviceConnectedAction( void );
CGUIAction* GUI_CreateBindHelperAction( void );
CGUIAction* GUI_CreateSetVolumeAction( void );
CGUIAction* GUI_CreateMemorySaveAction( void );
CGUIAction* GUI_CreateDisplayModeAction( void );
CGUIAction* GUI_CreateVibrateAction( void );
CGUIAction* GUI_CreateSystemSaveManualUseAction( void );

/*
====================
GUI_AddBuiltinAction
====================
*/
void GUI_AddBuiltinAction( CGUIActionTable* pTable, CGUIAction* pAction )
{
	pAction->Parse(NULL);
	pTable->Add(pAction);
}

/*
==========================
GUI_RegisterBuiltinActions
==========================
*/
void GUI_RegisterBuiltinActions( CGUIActionTable* pTable )
{
	GUI_AddBuiltinAction(pTable, GUI_CreatePlaySoundAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateSetFocusAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateAppStringAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateExitAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateRefreshAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateSetVariableAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateSetVariableVariableAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateAddVariableAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateSetGameAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateModifyViewportAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateVCRVariableAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateAddOnStateAction());
	GUI_AddBuiltinAction(pTable, GUI_CreatePrintfAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateCopyAttributeAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateSetFrontEndAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateSetPauseMenuAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateGameSaveAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateSystemIdentifyStateAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateIsDeviceConnectedAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateBindHelperAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateSetVolumeAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateMemorySaveAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateDisplayModeAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateVibrateAction());
	GUI_AddBuiltinAction(pTable, GUI_CreateSystemSaveManualUseAction());
}
