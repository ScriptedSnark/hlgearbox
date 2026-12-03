#ifndef GBX_KEYSTATEMANAGER_H
#define GBX_KEYSTATEMANAGER_H

class CKeyStateManager
{
public:
	CKeyStateManager();

	int Initialize( int count );
	void Shutdown( void );
	void SetKey( int index, int key );
	void Press( int index );
	void Release( int index );
	void Dispatch( void );
	void DispatchTransitions( void );
	void ReleaseAll( void );
	int IsAnyPressed( void );

private:
	struct KeyState
	{
		int state;
		int key;
	};

	KeyState *m_pKeys;
	int m_iCount;
	unsigned char m_fInitialized;
};

#endif
