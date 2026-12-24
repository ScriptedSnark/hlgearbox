#ifndef SYSTEMSAVEINITIALIZE_H
#define SYSTEMSAVEINITIALIZE_H

enum
{
	SYSTEMSAVE_UNAVAILABLE = 1,
	SYSTEMSAVE_UNFORMATTED,
	SYSTEMSAVE_CAN_CREATE,
	SYSTEMSAVE_NO_SPACE,
	SYSTEMSAVE_VALID
};

int SystemSave_RunState( int iState );
int SystemSave_ProbeSlot( int iSlot );
int SystemSave_CheckLoadSlot( int iSlot );
int SystemSave_CheckWriteSlot( int iSlot );
int SystemSave_LoadSettings( int iSlot );
int SystemSave_LoadSlot( int iSlot );
int SystemSave_WriteSnapshot( const char* pszName );
int SystemSave_CreateSlot( int iSlot );
int SystemSave_UpdateSlot( int iSlot );
int SystemSave_FormatSlot( int iSlot );
int SystemSave_VerifyCard( int iSlot );

#endif
