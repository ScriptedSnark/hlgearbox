#include "render.h"

refdef_t r_refdef;
cvar_t r_norefresh = { "r_norefresh", "0", 0, 0, 0 };
cvar_t gl_widescreen = { "gl_widescreen", "0", 0x400, 0, 0 };
cvar_t gl_flipmatrix = { "gl_flipmatrix", "0", 0, 0, 0 };
int r_widescreen;
int r_framecount;
float r_origin[3], vpn[3], vright[3], vup[3];
