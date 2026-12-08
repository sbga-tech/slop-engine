// GameMaterial.h
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef GAMEMATERIAL_H
#define GAMEMATERIAL_H

//--------------------------------------------------------------------------------------------------------
/**
 * Game Materials are stored in surfacedata_t::surfacegameprops_t::material as a short.
 * They are read in from surfaceproperties.txt by vphysics.dll (physics_material.cpp).
 * VPhysics can read in either a character or an integer via atoi.  Several places in
 * the game treat gamematerials as a char however, so exceeding 127 would be unwise.
 */
enum GameMaterialType
{
	CHAR_TEX_ANTLION		= 'A',
	CHAR_TEX_BLOODYFLESH	= 'B',
	CHAR_TEX_CONCRETE		= 'C',
	CHAR_TEX_DIRT			= 'D',
	CHAR_TEX_FLESH			= 'F',
	CHAR_TEX_GRATE			= 'G',
	CHAR_TEX_ALIENFLESH		= 'H',
	CHAR_TEX_CLIP			= 'I',
	CHAR_TEX_GRASS			= 'J',	// L4D addition
	CHAR_TEX_MUD			= 'K',	// L4D addition
	CHAR_TEX_PLASTIC		= 'L',
	CHAR_TEX_METAL			= 'M',
	CHAR_TEX_SAND			= 'N',
	CHAR_TEX_LEAVES			= 'O',	// L4D: renamed from CHAR_TEX_FOLIAGE
	CHAR_TEX_COMPUTER		= 'P',
	CHAR_TEX_ASPHALT		= 'Q',	// L4D addition
	CHAR_TEX_BRICK			= 'R',	// L4D addition
	CHAR_TEX_SLOSH			= 'S',
	CHAR_TEX_TILE			= 'T',
	CHAR_TEX_CARDBOARD		= 'U',	// L4D addition
	CHAR_TEX_VENT			= 'V',
	CHAR_TEX_WOOD			= 'W',
	CHAR_TEX_FAKE			= 'X',	// Fake material for ladders, wading, skybox, etc
	CHAR_TEX_GLASS			= 'Y',
	CHAR_TEX_WARPSHIELD		= 'Z',	// wierd-looking jello effect for advisor shield.
	CHAR_TEX_CLAY			= 1,	// L4D addition
	CHAR_TEX_PLASTER		= 2,	// L4D addition
	CHAR_TEX_ROCK			= 3,	// L4D addition
	CHAR_TEX_RUBBER			= 4,	// L4D addition
	CHAR_TEX_SHEETROCK		= 5,	// L4D addition
	CHAR_TEX_CLOTH			= 6,	// L4D addition
	CHAR_TEX_CARPET			= 7,	// L4D addition
	CHAR_TEX_PAPER			= 8,	// L4D addition
	CHAR_TEX_UPHOLSTERY		= 9,	// L4D addition
	CHAR_TEX_PUDDLE			= 10,	// L4D addition
};

#endif // GAMEMATERIAL_H
