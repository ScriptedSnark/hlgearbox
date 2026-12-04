#ifndef GUI_H
#define GUI_H

#include <stdint.h>

#define GUI_VARIABLE_NAME_LENGTH 100
#define GUI_VARIABLE_STRING_LENGTH 256

struct GUISubstitutions;
struct GUICompressedText;

class CGUIParser
{
public:
	CGUIParser();

	~CGUIParser();

	void Open( const char *pData, int size );
	void Close( void );
	char *GetToken( const char *pDelimiters = 0, int fRaw = 0 );
	void GetVector( float *x, float *y, float *z, float *w );
	void PushSubstitutions( void );
	void PopSubstitutions( void );
	void AddSubstitution( const char *pName, const char *pValue );

private:
	int m_fInitialized;
	GUISubstitutions *m_pSubstitutions;
	const char *m_pText;
	int m_iPosition;
	GUICompressedText *m_pCompressed;

	char Peek( void );
	void Advance( void );
	void ApplySubstitutions( char *pText );
	void Substitute( char *pText, const char *pName, const char *pValue );
};

class CGUIVariable
{
public:
	CGUIVariable();
	virtual ~CGUIVariable();

	const char *GetName( void );
	virtual int IsType( const char *pType );
	virtual int ReadField( const char *pField, CGUIParser *pParser );
	virtual void SetValue( const char *pValue ) = 0;
	virtual void SetValue( CGUIVariable *pVariable ) = 0;
	virtual void Initialize( void ) = 0;

protected:
	char m_szName[GUI_VARIABLE_NAME_LENGTH];
};

class CGUINumericVariable : public CGUIVariable
{
public:
	CGUINumericVariable();
	virtual ~CGUINumericVariable();

	virtual int IsType( const char *pType );
	virtual int ReadField( const char *pField, CGUIParser *pParser );
	virtual void Initialize( void );
	virtual void Reset( void ) = 0;
	virtual void AddValue( const char *pValue ) = 0;

	void SetStartTime( void );
	void Restart( void );
	void Stop( void );
	void Start( void );

protected:
	virtual void InitializeLerp( void ) = 0;
	virtual void InitializeValue( void ) = 0;

	int m_fWrap;
	int m_fRunning;
	int m_fLoop;
	unsigned int m_iLerpTime;
	uint64_t m_iStartTime;
};

class CGUIFloatVariable : public CGUINumericVariable
{
public:
	CGUIFloatVariable();
	virtual ~CGUIFloatVariable();

	virtual int IsType( const char *pType );
	virtual int ReadField( const char *pField, CGUIParser *pParser );
	virtual void SetValue( const char *pValue );
	virtual void SetValue( CGUIVariable *pVariable );
	virtual void Reset( void );
	virtual void AddValue( const char *pValue );

	float GetValue( void );
	void SetValue( float value );

protected:
	virtual void InitializeLerp( void );
	virtual void InitializeValue( void );

private:
	float m_flInitialValue;
	float m_flValue;
	float m_flMaxValue;
	float m_flMinValue;
	int m_fCvar;

	void SetCvar( void );
	void GetCvar( void );
};

class CGUIIntegerVariable : public CGUINumericVariable
{
public:
	CGUIIntegerVariable();
	virtual ~CGUIIntegerVariable();

	virtual int IsType( const char *pType );
	virtual int ReadField( const char *pField, CGUIParser *pParser );
	virtual void SetValue( const char *pValue );
	virtual void SetValue( CGUIVariable *pVariable );
	virtual void Reset( void );
	virtual void AddValue( const char *pValue );

	int GetValue( void );
	void SetValue( int value );

protected:
	virtual void InitializeLerp( void );
	virtual void InitializeValue( void );

private:
	int m_iInitialValue;
	int m_iValue;
	int m_iMaxValue;
	int m_iMinValue;

	void SetCvar( void );
	void GetCvar( void );
};

class CGUIStringVariable : public CGUIVariable
{
public:
	CGUIStringVariable();
	virtual ~CGUIStringVariable();

	virtual int IsType( const char *pType );
	virtual int ReadField( const char *pField, CGUIParser *pParser );
	virtual void SetValue( const char *pValue );
	virtual void SetValue( CGUIVariable *pVariable );
	virtual void Initialize( void );
	virtual void AddValue( const char *pValue );

	const char *GetValue( void );

private:
	char m_szValue[GUI_VARIABLE_STRING_LENGTH];
};

class CGUIVariableManager
{
public:
	CGUIVariableManager();
	~CGUIVariableManager();

	int Initialize( void );
	void Parse( const char *pType, CGUIParser *pParser );
	void Add( CGUIVariable *pVariable );
	CGUIVariable *GetVariable( const char *pName );
	int HasVariable( const char *pName );

private:
	uint32_t m_iShutdownTime;
	int m_fInitialized;
	int m_iCapacity;
	int m_iCount;
	CGUIVariable **m_pVariables;

	CGUIVariable *Find( const char *pName );
	void Grow( void );
};

class CGUI;

enum GUIComparison
{
	GUI_COMPARE_NONE,
	GUI_COMPARE_EQUALS,
	GUI_COMPARE_NOTEQUALS,
	GUI_COMPARE_GREATERTHAN,
	GUI_COMPARE_LESSTHAN
};

class CGUICommand
{
public:
	CGUICommand();
	CGUICommand( const CGUICommand &command );
	~CGUICommand();

	void Parse( CGUIParser *pParser );
	void Execute( CGUI *pGUI );
	const char *GetArgument( int index );

	int m_fInitialized;
	const char *m_pszAction;
	const char *m_pszLeft;
	const char *m_pszRight;
	GUIComparison m_iComparison;
	int m_iArgumentCount;
	int m_iArgumentCapacity;
	const char **m_ppArguments;
	int m_iFlags;

private:
	int EvaluateOperand( CGUI *pGUI, const char *pOperand, float *pValue );
};

class CGUIAction
{
public:
	CGUIAction();
	virtual ~CGUIAction();

	virtual void Parse( CGUIParser *pParser ) = 0;
	virtual void Execute( CGUI *pGUI ) = 0;

	int IsNamed( const char *pName );
	int IsNamed( CGUIAction *pAction );

protected:
	char *m_pszName;
	int m_fInitialized;
};

class CGUIActionTable
{
public:
	CGUIActionTable();
	~CGUIActionTable();

	void Initialize( CGUI *pGUI );
	void Add( CGUIAction *pAction );
	CGUIAction *GetAction( const char *pName );
	CGUI *GetGUI( void );
	int HasAction( CGUIAction *pAction );

private:
	int m_fInitialized;
	int m_iCapacity;
	int m_iCount;
	CGUIAction **m_ppActions;
	CGUI *m_pGUI;
};

class CGUIUserDefinedAction : public CGUIAction
{
public:
	CGUIUserDefinedAction();
	virtual ~CGUIUserDefinedAction();

	virtual void Parse( CGUIParser *pParser );
	virtual void Execute( CGUI *pGUI );

private:
	void AddCommand( const char *pCommand );

	int m_iCapacity;
	int m_iCount;
	char **m_ppCommands;
};

const char *GUI_InternString( const char *pText );
void GUI_ClearStrings( void );

#endif
