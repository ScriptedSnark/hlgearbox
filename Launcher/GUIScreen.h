#ifndef GUISCREEN_H
#define GUISCREEN_H

class CGUI;
class CGUICommand;
class CGUIElementCaption;
class CGUIElementInput;
class CGUIElementState;
class CGUIElement;
class CGUIScreen;

#if HLGBX_DEBUG
void GUI_DrawBuildLabel( CGUIScreen* pScreen, int centerX, int y );
#endif

class CGUIScreen
{
public:
	CGUIScreen( CGUI* pGUI );
	~CGUIScreen();

	int Initialize( void );
	void Draw( void );

	CGUI* GetGUI( void ) { return m_pGUI; }
	const char* GetName( void );
	float GetFadeInTime( void );
	float GetFadeOutTime( void );
	unsigned int GetTexture( void );

	CGUIElement* FindElement( const char* pName );
	CGUIElement* GetActiveElement( void );
	void SetActiveElement( CGUIElement* pElement );
	int IsActiveElement( CGUIElement* pElement );

private:
	void AddElement( CGUIElement* pElement );
	void DrawBackground( void );

	CGUI* m_pGUI;
	int m_fInitialized;
	char* m_pszName;
	int m_fTexture;
	unsigned int m_iTexture;
	float m_flTextureRect[4];
	float m_flTextureWidth;
	float m_flTextureHeight;
	float m_flFadeInTime;
	float m_flFadeOutTime;
	int m_iElementCount;
	int m_iElementCapacity;
	int m_iActiveElement;
	CGUIElement** m_ppElements;
};

class CGUIElement
{
public:
	CGUIElement( CGUIScreen* pScreen );
	virtual ~CGUIElement();

	virtual int Initialize( void ) = 0;
	virtual void Draw( void ) = 0;
	virtual void Activate( void ) = 0;
	virtual void Deactivate( void ) = 0;
	virtual void CopyProperty( const char* pName, CGUIElement* pElement ) = 0;

	void KeyEvent( int key );
	const char* GetName( void );
	int IsNamed( const char* pName );
	int GetZPlane( void );

protected:
	char* m_pszName;
	int m_fInitialized;
	int m_iZPlane;
	CGUIScreen* m_pScreen;
	CGUIElementInput* m_pInput;
	int m_fOwnInput;
};

struct GUIElementProperties
{
	int fZPlane;
	int iZPlane;
	int fScreenRect;
	float flScreenRect[4];
	int fTexture;
	unsigned int iTexture;
	float flTextureWidth;
	float flTextureHeight;
	int fTextureRect;
	float flTextureRect[4];
	int fColor;
	float flColor[3];
	CGUIElementCaption* pCaption;
	CGUIElementInput* pInput;
	CGUICommand* pWhileFocus;
	CGUICommand* pGetFocus;
	CGUICommand* pLoseFocus;
	CGUICommand* pOnRender;
};

class CGUIElementDependency
{
public:
	CGUIElementDependency( CGUIScreen* pScreen );
	~CGUIElementDependency();

	void Initialize( void );
	const GUIElementProperties* GetProperties( void );

private:
	void AddState( CGUIElementState* pState );
	void FindStates( int* pLower, int* pUpper, float* pFraction );
	void Interpolate( const GUIElementProperties& lower, const GUIElementProperties& upper, float fraction );
	void InterpolateVector( int* pSet, float* pResult, int count, int fLower, const float* pLower,
		int fUpper, const float* pUpper, float fraction );
	CGUICommand* InterpolateCommand( CGUICommand* pLower, CGUICommand* pUpper, float fraction );

	CGUIScreen* m_pScreen;
	char* m_pszName;
	int m_fLinear;
	int m_iCount;
	CGUIElementState** m_ppStates;
	GUIElementProperties m_Result;
};

class CGUIElementCaption
{
public:
	CGUIElementCaption( CGUIScreen* pScreen );
	CGUIElementCaption( const CGUIElementCaption& other );
	virtual ~CGUIElementCaption();

	virtual int Initialize( void );
	void Draw( int fFocused, int x, int y );

private:
#if HLGBX_DEBUG
	friend void GUI_DrawBuildLabel( CGUIScreen* pScreen, int centerX, int y );
#endif
	void AddParameter( const char* pName );
	int FormatText( char* pText, int size );
	void DrawText( const char* pText, int x, int y, const float* pColor, float alpha );
	int WrapWord( const char* pText, int x );
	int DrawGlyph( unsigned char ch, int x, int y );

	int m_fInitialized;
	CGUIScreen* m_pScreen;
	int m_fText;
	char* m_pszText;
	int m_iParamCount;
	char** m_ppParams;
	float m_flScaleX;
	float m_flScaleY;
	float m_flWrap;
	float m_flActiveColor[4];
	float m_flInactiveColor[4];
};

#endif
