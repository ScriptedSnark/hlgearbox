// cvar.h -- dynamic variable tracking

#ifndef CVAR_H
#define CVAR_H

#include "cvardef.h"

/*

cvar_t variables are used to hold scalar or string variables that can be changed or displayed at the console or prog code as well as accessed directly
in C code.

it is sufficient to initialize a cvar_t with just the first two fields, or
you can add a, true flag for variables that you want saved to the configuration
file when the game is quit:

cvar_t	r_draworder = { "r_draworder", "1" };
cvar_t	scr_screensize = { "screensize", "1", FCVAR_ARCHIVE };

Cvars must be registered before use, or they will have a 0 value instead of the float interpretation of the string.  Generally, all cvar_t declarations should be registered in the appropriate init function before any console commands are executed:
Cvar_RegisterVariable (&host_framerate);


C code usually just references a cvar in place:
if ( r_draworder.value )

It could optionally ask for the value to be looked up for a string name:
if (Cvar_VariableValue ("r_draworder"))

The user can access cvars from the console in two ways:
r_draworder			prints the current value
r_draworder 0		sets the current value to 0
Cvars are restricted from having the same names as commands to keep this
interface from being ambiguous.
*/

#ifdef __cplusplus
extern "C" {
#endif

void Cvar_RegisterVariable( cvar_t* variable );
// registers a cvar that allready has the name, string, and optionally the
// archive elements set.

void Cvar_RemoveHudCvars( void );
// Removes all cvars with the FCVAR_CLIENTDLL bit set

void Cvar_Set( const char* var_name, const char* value );
// equivelant to "<name> <variable>" typed at the console

void Cvar_SetValue( const char* var_name, float value );
// expands value to a string and calls Cvar_Set

float Cvar_VariableValue( const char* var_name );
// returns 0 if not defined or non numeric

int Cvar_VariableInt( const char* var_name );

const char* Cvar_VariableString( const char* var_name );
// returns an empty string if not defined

const char* Cvar_CompleteVariable( const char* partial );
// attempts to match a partial variable name for command line completion
// returns NULL if nothing fits

int Cvar_Command( void );
// called by Cmd_ExecuteString when Cmd_Argv(0) doesn't match a known
// command.  Returns true if the command was a variable reference that
// was handled. (print or change)

int Cvar_CountServerVariables( void );
// Returns the # of cvars with the server flag set.

void Cvar_Init( void );
void Cvar_UnlinkExternals( void );

cvar_t* Cvar_FindVar( const char* var_name );

extern cvar_t* cvar_vars;

#ifdef __cplusplus
}
#endif

#endif // CVAR_H
