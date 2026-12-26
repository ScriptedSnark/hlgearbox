// exefuncs.h
#ifndef EXEFUNCS_H
#define EXEFUNCS_H

struct viddef_s;
struct vrect_s;
struct clientid_s;

// Engine hands this to DLLs for functionality callbacks
typedef struct exefuncs_s
{
	int			fMMX;
	int			iCPUMhz;

	// Functions
	void		(*VID_LockBuffer)( void );
	void		(*VID_UnlockBuffer)( void );
	// Called at shutdown
	void		(*VID_Shutdown)( void );
	// Flushes the given rectangles from the view buffer to the screen
	void		(*VID_Update)( struct vrect_s* rects );
	int			(*VID_ForceLockState)( int lk );
	int			(*VID_ForceUnlockedAndReturnState)( void );
	void		(*VID_SetDefaultMode)( void );
	// Gets the mode driver name in description for console
	char*		(*VID_GetExtModeDescription)( int mode );
	// Get viddef structure
	void		(*VID_GetVID)( struct viddef_s* pvid );

	void		(*D_BeginDirectRect)( int x, int y, unsigned char* pbitmap, int width, int height );
	void		(*D_EndDirectRect)( int x, int y, int width, int height );

	// Let the launcher know when the app is being activated or deactivated
	void		(*AppActivate)( int fActive, int minimize );

	// CD Audio
	void		(*CDAudio_Play)( int track, int looping );
	void		(*CDAudio_Pause)( void );
	void		(*CDAudio_Resume)( void );
	void		(*CDAudio_Update)( void );

	// Initializes launcher commands
	void		(*Launcher_InitCmds)( void );

	// Print/error callbacks
	void        (*ErrorMessage)( int nLevel, const char* pszErrorMessage );

	int			(*D_SurfaceCacheForRes)( int width, int height );

	void        (*Console_Printf)( char* fmt, ... );

	// Retrieves the user's raw cd key
	void		(*Launcher_GetCDKey)( char* pszCDKey, int* nLength, int* bDedicated );
	int			(*Launcher_GetClientID)( struct clientid_s* pID );
	void		(*Launcher_GetUUID)( void* pUUID, int* nLength, int* bDedicated );
	char*		(*Launcher_VerifyMessage)( int nLength, unsigned char* pKey, int nMsgLength, char* pMsg, int nSignLength, unsigned char* pSign );
	// Retrieves the user's raw auth certificate
	int			(*Launcher_GetCertificate)( void* pBuffer, int* nLength );
	int			(*Launcher_RequestNewClientCertificate)( void );
	int			(*Launcher_ValidateClientCertificate)( void* pBuffer, int nLength );
	int			(*Launcher_GetConnectionAuthData)( void* pBuffer, int* nLength );
	int			(*Launcher_unused1)( void );
	int			(*Launcher_unused2)( void );
	int			(*Launcher_ValidGame)( void );
	void		(*Launcher_ChangeGameDirectory)( const char* pszNewDirectory );
	int			(*Launcher_GetVersion)( void );
} exefuncs_t;

#endif // EXEFUNCS_H
