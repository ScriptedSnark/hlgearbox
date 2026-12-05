#ifndef GUIELEMENTINPUT_H
#define GUIELEMENTINPUT_H

class CGUIScreen;
struct GUIInputCommand;

class CGUIElementInput
{
public:
	CGUIElementInput( CGUIScreen *pScreen );
	CGUIElementInput( const CGUIElementInput &input );
	virtual ~CGUIElementInput();

	virtual int Initialize( void );
	void KeyEvent( int key );

private:
	void AddCommand( int iKeyCount, const int *pKeys );
	int MatchesKey( GUIInputCommand *pCommand, int key );

	int m_fInitialized;
	CGUIScreen *m_pScreen;
	int m_iCount;
	int m_iCapacity;
	GUIInputCommand **m_ppCommands;
};

#endif
