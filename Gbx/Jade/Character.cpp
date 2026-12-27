#include <ctype.h>
#include "Character.h"

/*
============
Jade_ToLower
============
*/
char Jade_ToLower( char c )
{
	return tolower(c);
}

/*
============
Jade_ToUpper
============
*/
char Jade_ToUpper( char c )
{
	return toupper(c);
}

/*
===================
Jade_IsAlphaNumeric
===================
*/
int Jade_IsAlphaNumeric( char c )
{
	return isalnum(c) != 0;
}

/*
============
Jade_IsAlpha
============
*/
int Jade_IsAlpha( char c )
{
	return isalpha(c) != 0;
}

/*
============
Jade_IsDigit
============
*/
int Jade_IsDigit( char c )
{
	return isdigit(c) != 0;
}

/*
==============
Jade_IsGraphic
==============
*/
int Jade_IsGraphic( char c )
{
	return isgraph(c) != 0;
}

/*
============
Jade_IsSpace
============
*/
int Jade_IsSpace( char c )
{
	return isspace(c) != 0;
}

/*
============
Jade_IsUpper
============
*/
int Jade_IsUpper( char c )
{
	return isupper(c) != 0;
}

/*
============
Jade_IsLower
============
*/
int Jade_IsLower( char c )
{
	return islower(c) != 0;
}

/*
==============
Jade_IsControl
==============
*/
int Jade_IsControl( char c )
{
	return iscntrl(c) != 0;
}
