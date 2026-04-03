#include "client.h"
#include "render.h"

int d_lightstylevalue[256];

void R_AnimateLight( void )
{
	int frame = (int)(cl[0].time * 10.0f);
	int i;

	for ( i = 0; i < MAX_LIGHTSTYLES; i++ )
	{
		lightstyle_t *style = &cl_lightstyle[i];
		if ( !style->length )
			d_lightstylevalue[i] = 256;
		else
			d_lightstylevalue[i] = (style->map[frame % style->length] - 'a') * 22;
	}
}
