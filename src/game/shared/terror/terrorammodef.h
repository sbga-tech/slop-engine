//--------------------------------------------------------------------------------------------------------
// TerrorAmmoDef.h
// Copyright (c) 2008 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef TERROR_AMMODEF_H
#define TERROR_AMMODEF_H

#ifdef _WIN32
#pragma once
#endif

// L4D doesn't need any ammo customization
#include "ammodef.h"

enum TerrorAmmoFlags_t
{
	AMMO_ONE_SHOT_COMMON_EXCEPT_REALISM = (AMMO_FLAG_MAX << 1),	
	AMMO_ONE_SHOT_COMMON_ALWAYS = (AMMO_FLAG_MAX << 2)
};

// These are the names of the ammo types that go in the CAmmoDefs and that the 
// weapon script files reference.
#define AMMO_TYPE_PISTOL		"AMMO_TYPE_PISTOL"
#define AMMO_TYPE_PISTOL_MAGNUM		"AMMO_TYPE_PISTOL_MAGNUM"
#define AMMO_TYPE_ASSAULTRIFLE	"AMMO_TYPE_ASSAULTRIFLE"
#define AMMO_TYPE_MINIGUN	"AMMO_TYPE_MINIGUN"
#define AMMO_TYPE_SMG		"AMMO_TYPE_SMG"
#define AMMO_TYPE_SHOTGUN		"AMMO_TYPE_SHOTGUN"
#define AMMO_TYPE_AUTOSHOTGUN	"AMMO_TYPE_AUTOSHOTGUN"
#define AMMO_TYPE_HUNTINGRIFLE	"AMMO_TYPE_HUNTINGRIFLE"
#define AMMO_TYPE_SNIPERRIFLE	"AMMO_TYPE_SNIPERRIFLE"
#define AMMO_TYPE_TURRET		"AMMO_TYPE_TURRET"
#define AMMO_TYPE_PIPEBOMB		"AMMO_TYPE_PIPEBOMB"
#define AMMO_TYPE_MOLOTOV		"AMMO_TYPE_MOLOTOV"
#define AMMO_TYPE_VOMITJAR		"AMMO_TYPE_VOMITJAR"
#define AMMO_TYPE_PAINPILLS		"AMMO_TYPE_PAINPILLS"
#define AMMO_TYPE_FIRSTAID		"AMMO_TYPE_FIRSTAID"
#define AMMO_TYPE_GRENADELAUNCHER		"AMMO_TYPE_GRENADELAUNCHER"
#define AMMO_TYPE_ADRENALINE	"AMMO_TYPE_ADRENALINE"
#define AMMO_TYPE_CHAINSAW		"AMMO_TYPE_CHAINSAW"
#define AMMO_CARRIED_ITEM		"AMMO_CARRIED_ITEM"
#define AMMO_TYPE_M60			"AMMO_TYPE_M60"

#endif // TERROR_AMMODEF_H
 