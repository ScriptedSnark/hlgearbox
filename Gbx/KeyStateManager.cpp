#include "../engine/keys.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

char *keybindings[MAX_KEYS];

void Key_SetBinding( int key, const char *binding )
{
	if ( key < 0 || key >= MAX_KEYS || !binding )
		return;

	if ( keybindings[key] && !strcmp( keybindings[key], binding ) )
		return;

	char *copy = (char *)malloc( strlen( binding ) + 1 );

	if ( !copy )
		return;

	strcpy( copy, binding );
	free( keybindings[key] );
	keybindings[key] = copy;
}

void Key_ClearBinding( int key )
{
	if ( key < 0 || key >= MAX_KEYS )
		return;

	free( keybindings[key] );
	keybindings[key] = NULL;
}

int Key_FindBindings( const char *binding, int maxKeys, int firstMatch, int *numKeys, int *keys )
{
	*numKeys = 0;
	int match = 0;

	for ( int key = 0; key < MAX_KEYS; key++ )
	{
		if ( !keybindings[key] || strcasecmp( keybindings[key], binding ) )
			continue;

		match++;

		if ( match < firstMatch )
			continue;

		if ( *numKeys == maxKeys )
			return 0;

		keys[(*numKeys)++] = key;
	}

	return 1;
}
