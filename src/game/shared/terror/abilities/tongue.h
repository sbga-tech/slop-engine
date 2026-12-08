// Tongue.h
// The Smoker ability to grab players with his tongue
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _TONGUE_H_
#define _TONGUE_H_

#ifdef _WIN32
#pragma once
#endif

#include "baseability.h"

// Opaque, since it is mainly visibility.
// Monster, so we don't shoot through people
// Hitbox, so we aren't blocked by the giant packing crate bounding box that people are in
#define TONGUE_TARGETING_MASK ( MASK_OPAQUE | CONTENTS_MONSTER | CONTENTS_HITBOX | CONTENTS_IGNORE_NODRAW_OPAQUE )

// But after we grab, we can relax on the ability of people to block, since the no-progress stuck code will handle them (or let them slide off)
// And we add in Solid, so you will target someone on the other side of the window, but if you grab them and then a window gets in the way, you'll let go.
// This mask is coupled with an ignore-player filter
#define TONGUE_MAINTAINING_MASK ( ( MASK_SOLID | MASK_OPAQUE | CONTENTS_IGNORE_NODRAW_OPAQUE ) & (~CONTENTS_GRATE) )

// Now that the tongue travels, this is what will block its path through the air.  (So with solid out of the targeting mask, this is what prevents going through a window)
// This is MASK_SOLID, not MASK_PLAYERSOLID, (PLAYERCLIP taken out) so we can grab from out of bounds even though they can't then walk to us and will have to choke.
// This mask is coupled with an ignore-player filter too
#define TONGUE_TRAVELING_MASK ( ( MASK_SOLID | CONTENTS_IGNORE_NODRAW_OPAQUE ) & (~CONTENTS_GRATE) )

enum TongueState
{
	STATE_TONGUE_IN_MOUTH = 0,
	STATE_TONGUE_MISFIRE,
	STATE_TONGUE_EXTENDING,
	STATE_TONGUE_ATTACHED_TO_TARGET,
	STATE_TONGUE_DROPPING_TO_GROUND,
	NUM_TONGUE_STATES
};

enum { MAX_TONGUE_BEND_POINTS = 10 };

#ifdef GAME_DLL
#include "abilities/tongueserver.h"
#else
#include "abilities/tongueclient.h"
#endif

#endif // _TONGUE_H_
