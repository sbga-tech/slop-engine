// TerrorActivities.cpp
// Private activities used by survivors and infected
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "activitylist.h"
#include "terroractivities.h"
#include "weapons/weaponactivities.h"
#include "weapons/viewmodelactivities.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


// Remember, you can't use Activities declared here in switch statements because they aren't literally declared inside the Activity enum.


//--------------------------------------------------------------------------------------------------------
void RegisterTerrorActivities( void )
{
	RegisterWeaponActivities();
	RegisterViewmodelActivities();
}


//----------------------------------------------------------------------------------------------------
