// TerrorClient.cpp
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrorclient.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar cl_colorblind;

// mapped to HealthRangeType
static Color g_HealthColors[NUM_HEALTH_LEVELS] =
{
	Color( 161,	25,		25,		255 ),	
	Color( 161,	25,		25,		255 ),
	Color( 216,	146,	12,		255 ),
	Color( 10,	177,	50,		255 )
};

static Color g_HealthColors_ColorBlind[NUM_HEALTH_LEVELS] =
{
	Color( 12,	206,	206,	255 ),	
	Color( 12,	206,	206,	255 ),
	Color( 177,	146,	25,		255 ),
	Color( 12,	177,	100,	255 )
};

//--------------------------------------------------------------------------------------------------------
Color GetHealthColor( HealthRangeType healthRange )
{
	Assert( healthRange >= 0 && healthRange < NUM_HEALTH_LEVELS );

	if ( cl_colorblind.GetInt() == 2 )
	{
		return g_HealthColors_ColorBlind[(int)healthRange];
	}
	else
	{
		return g_HealthColors[(int)healthRange];
	}
}


//--------------------------------------------------------------------------------------------------------
HealthRangeType GetHealthRange( bool incapped, bool goingToDie, int health, int maxHealth )
{
	extern ConVar SurvivorLimpHealth;

	const float LowHealth = 0.25f;		// health threshold for tank punch
	const float MidRangeHealth = SurvivorLimpHealth.GetFloat() / 100.0f; // health threshold for limping movement

	float healthPercent = clamp( (float)health / (float)maxHealth, 0.0f, 1.0f );

	if ( incapped || (goingToDie && health <=1) )
	{
		return HEALTH_CRITICAL;
	}
	else if ( healthPercent < LowHealth )
	{
		return HEALTH_LOW;
	}
	else if ( healthPercent < MidRangeHealth )
	{
		return HEALTH_MEDIUM;
	}
	else
	{
		return HEALTH_HIGH;
	}
}

//--------------------------------------------------------------------------------------------------------
HealthRangeType GetHealthRange( bool incapped, bool goingToDie, int health, int maxHealth, float bufferHealth )
{
	const int totalHealth = health+bufferHealth;

	return GetHealthRange( incapped, goingToDie, totalHealth, maxHealth );
}


//--------------------------------------------------------------------------------------------------------
