#ifndef GUIRUNTIME_H
#define GUIRUNTIME_H

#include "../Gbx/HLPak.h"

class CGUIActionTable;
class CGUIElement;
class CGUIParser;
class CGUIScreen;
class CGUITextureManager;
class CGUIVariableManager;

class CGUI
{
public:
	CGUI();
	~CGUI();

	void Initialize( const hlpak_t* pPak, const char* pDefinition, int fBorrow );
	void DrawBegin( void );
	void DrawEnd( void );
	void PrepareTexturedDraw( float r = 1, float g = 1, float b = 1 );
	void Update( void );
	void KeyEvent( int key );

	float GetAlpha( void );
	void SetExit( int fExit );
	void SetRestart( int fRestart );
	int GetExit( void );
	int GetRestart( void );
	void SetScreen( const char* pElementName );
	CGUIElement* FindElement( const char* pName );

	CGUIActionTable* GetActionTable( void );
	CGUIParser* GetParser( void );
	CGUITextureManager* GetTextureManager( void );
	CGUIVariableManager* GetVariableManager( void );
	void SetVariable( const char* pName, const char* pValue );

	unsigned int GetTexture( const char* pName );
	int GetTextureWidth( const char* pName );
	int GetTextureHeight( const char* pName );
	void BindTexture( unsigned int texture );
	void CopyFile( const char* pName, char* pText );
	int GetFileSize( const char* pName );
	void GetFile( const char* pName, char** ppText, int fBorrow );
	void FreeFile( char** ppText, int fBorrow );

private:
	void ExpandIncludes( char** ppText );
	void ExpandDefines( char** ppText );
#if HLGBX_DEBUG
	void WriteExpanded( const char* pName, const char* pText );
#endif
	void Parse( void );
	void UpdateFade( void );
	void AddScreen( CGUIScreen* pScreen );
	void SetKeyVariable( int key );
	void SetFocusVariable( void );

	int m_fInitialized;
	int m_fExit;
	int m_fRestart;
	int m_iScreen;
	int m_iScreenCapacity;
	int m_iScreenCount;
	CGUIScreen** m_ppScreens;
	unsigned int m_iStartTime;
	unsigned int m_iFadeInStart;
	float m_flFadeOutTime;
	unsigned int m_iFadeOutStart;
	int m_fFadingOut;
	int m_iNextScreen;
	float m_flAlpha;
	CGUIActionTable* m_pActionTable;
	CGUIParser* m_pParser;
	CGUITextureManager* m_pTextureManager;
	CGUIVariableManager* m_pVariableManager;
	hlpak_t m_Pak;
};

#endif
