// qgl.c

#include "qgl.h"

#if HLGBX_PS2GL
#include <GL/gl.h>
#else
#include "../Gbx/OpenGL.h"
#endif
#include <string.h>

void (*qglActiveTextureARB)( unsigned int texture );
void (*qglColorTableEXT)( unsigned int target, unsigned int internalFormat, int width, unsigned int format, unsigned int type, const void* table );
void (*qglMultiTexCoord2fARB)( unsigned int texture, float s, float t );

/*
=================
qwglGetProcAddress
=================
*/
void* qwglGetProcAddress( const char* name )
{
	if (!strcmp(name, "glColorTableEXT"))
		return (void*)glColorTable;

	return NULL;
}
