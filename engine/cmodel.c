// cmodel.c -- model loading

#include <stdlib.h>
#include <string.h>

typedef float vec3_t[3];
#include "const.h"
#include "cmodel.h"
#include "console.h"
#include "server.h"
#include "sys.h"
#include "../Gbx/Jade/Memory.h"

byte* gPAS;
byte* gPVS;
int gPVSRowBytes;

byte mod_novis[MAX_MAP_LEAFS / 8];

/*
===============================================================================

PVS / PAS

===============================================================================
*/


/*
============
CM_Init
============
*/
void CM_Init( void )
{
	memset(mod_novis, 255, sizeof(mod_novis));
}


/*
===================
Mod_DecompressVis
===================
*/
byte* Mod_DecompressVis( const byte* in, const model_t* model )
{
	static byte decompressed[MAX_MAP_LEAFS / 8];
	int		row;

	row = (model->numleafs + 7) / 8;

	if (!in)
	{
		return mod_novis;
	}

	CM_DecompressPVS(in, decompressed, row);

	return decompressed;
}

/*
============
Mod_LeafPVS
============
*/
byte* Mod_LeafPVS( const mleaf_t* leaf, const model_t* model )
{
	if (leaf == model->leafs)
		return mod_novis;

	if (gPVS)
	{
		int leafnum = leaf - model->leafs;

		return CM_LeafPVS(leafnum);
	}

	return Mod_DecompressVis(leaf->compressed_vis, model);
}

/*
================
CM_DecompressPVS
================
*/
void CM_DecompressPVS( const byte* in, byte* decompressed, int byteCount )
{
	int		c;
	byte*	out;

	if (!in)
	{
		// no vis info, so make all visible
		memcpy(decompressed, mod_novis, byteCount);
		return;
	}

	out = decompressed;
	while (out < decompressed + byteCount)
	{
		if (*in)
		{
			*out++ = *in++;
			continue;
		}

		c = in[1];
		in += 2;
		if (c > decompressed + byteCount - out)
			c = decompressed + byteCount - out;
		if (c)
		{
			memset(out, 0, c);
			out += c;
		}
	}
}


/*
============
CM_LeafPVS
============
*/
byte* CM_LeafPVS( int leafnum )
{
	if (!gPVS)
		return mod_novis;

	return gPVS + gPVSRowBytes * leafnum;
}


/*
============
CM_LeafPAS
============
*/
byte* CM_LeafPAS( int leafnum )
{
	if (!gPAS)
		return mod_novis;

	return gPAS + gPVSRowBytes * leafnum;
}


/*
============
CM_FreePAS
============
*/
void CM_FreePAS( void )
{
	if (gPAS)
		free(gPAS);

	if (gPVS)
		free(gPVS);

	gPAS = NULL;
	gPVS = NULL;
}

/*
===================
CM_CalcPAS

Build a potential audible set.
===================
*/
void CM_CalcPAS( const model_t* pModel )
{
	int		rowwords;
	int		actualRowBytes;
	int		i, j, k, l;
	int		index;
	int		num;
	int		bitbyte;
	unsigned int* dest, * src;
	byte* scan;
	int		count, vcount, acount;

	Con_DPrintf("Building PAS...\n");

	CM_FreePAS();

	// Calculate memory: matrix of each to each leaf visibility
	num = (pModel->numleafs + 7) / 8;
	count = pModel->numleafs + 1;
	actualRowBytes = (num + 3) & 0xFFFFFFFC;	// 4-byte align
	rowwords = actualRowBytes / 4;
	gPVSRowBytes = actualRowBytes;

	// Alloc PVS
	gPVS = (byte*)calloc(count * gPVSRowBytes + 4, 1);
	gPAS = (byte*)calloc(count * gPVSRowBytes + 4, 1);
#if HLGBX_FIXES
	if (!gPVS || !gPAS)
	{
		CM_FreePAS();
		Sys_Error("CM_CalcPAS: failed to allocate visibility sets");
		return;
	}
#endif

	// Decompress visibility data
	scan = gPVS;
	vcount = 0;
	for (i = 0; i < count; i++, scan += gPVSRowBytes)
	{
		CM_DecompressPVS(pModel->leafs[i].compressed_vis, scan, num);

		if (i == 0)
			continue;

		for (j = 0; j < count; j++)
		{
			if (scan[j >> 3] & (1 << (j & 7)))
			{
				vcount++;
			}
		}
	}

	// Build PAS
	acount = 0;
	scan = gPVS;
	dest = (unsigned int*)gPAS;
	for (i = 0; i < count; i++, scan += gPVSRowBytes, dest += rowwords)
	{
		memcpy(dest, scan, gPVSRowBytes);

		for (j = 0; j < gPVSRowBytes; j++)	// bytes
		{
			bitbyte = scan[j];
			if (bitbyte == 0)
				continue;

			for (k = 0; k < 8; k++)			// bits
			{
				if (!(bitbyte & (1 << k)))
					continue;

				index = j * 8 + k + 1;		// bit index
				if (index <= 0 || index >= count)
					continue;

				src = (unsigned int*)&gPVS[index * gPVSRowBytes];
				for (l = 0; l < rowwords; l++)
				{
					dest[l] |= src[l];
				}
			}
		}

		if (i == 0)
			continue;

		for (j = 0; j < count; j++)
		{
			if (((byte*)dest)[j >> 3] & (1 << (j & 7)))
				acount++;
		}
	}

	Con_DPrintf("Average leaves visible / audible / total: %i / %i / %i\n", vcount / count, acount / count, count);
}

/*
=============
CM_HeadnodeVisible

Returns true if any leaf under headnode has a cluster that
is potentially visible
=============
*/
int CM_HeadnodeVisible( const mnode_t* node, const byte* visbits )
{
	int leafnum;
	const mleaf_t* leaf;

	if (!node || node->contents == CONTENTS_SOLID)
		return FALSE;

	// add an efrag if the node is a leaf
	if (node->contents < 0)
	{
		leaf = (const mleaf_t*)node;
		leafnum = (leaf - sv.worldmodel->leafs) - 1;

		if ((visbits[leafnum >> 3] & (1 << (leafnum & 7))) == 0)
			return FALSE;

		return TRUE;
	}

	if (CM_HeadnodeVisible(node->children[0], visbits))
		return TRUE;

	if (CM_HeadnodeVisible(node->children[1], visbits))
		return TRUE;

	return FALSE;
}
