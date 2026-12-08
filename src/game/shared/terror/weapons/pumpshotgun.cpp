// PumpShotgun.cpp
// PumpShotgun for Terror
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/pumpshotgun.h"
#include "terrorgamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( PumpShotgun, DT_PumpShotgun )

BEGIN_NETWORK_TABLE( CPumpShotgun, DT_PumpShotgun )
END_NETWORK_TABLE()

#ifdef CLIENT_DLL
BEGIN_PREDICTION_DATA( CPumpShotgun )
END_PREDICTION_DATA()
#else
BEGIN_DATADESC( CPumpShotgun )
END_DATADESC()
#endif

LINK_ENTITY_TO_CLASS( weapon_pumpshotgun, CPumpShotgun );
PRECACHE_WEAPON_REGISTER_CONDITIONAL( weapon_pumpshotgun );