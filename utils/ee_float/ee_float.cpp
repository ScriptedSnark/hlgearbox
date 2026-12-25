// EE GCC rounds float constants down

#include "gcc-plugin.h"
#include "plugin-version.h"
#include "tree.h"
#include "real.h"

int plugin_is_GPL_compatible;

static real_format ee_single_format;

/*
================
EE_SetFloatFormat
================
*/
static void EE_SetFloatFormat( void* gcc_data, void* user_data )
{
	ee_single_format = *REAL_MODE_FORMAT(SFmode);
	ee_single_format.round_towards_zero = false;
	REAL_MODE_FORMAT(SFmode) = &ee_single_format;
}

/*
===========
plugin_init
===========
*/
int plugin_init( struct plugin_name_args* info, struct plugin_gcc_version* version )
{
	if (!plugin_default_version_check(version, &gcc_version))
		return 1;

	register_callback(info->base_name, PLUGIN_START_UNIT, EE_SetFloatFormat, NULL);
	return 0;
}
