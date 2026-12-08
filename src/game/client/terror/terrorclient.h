// TerrorClient.h
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef TERRORCLIENT_H
#define TERRORCLIENT_H


//--------------------------------------------------------------------------------------------------------
enum HealthRangeType
{
	HEALTH_CRITICAL,
	HEALTH_LOW,
	HEALTH_MEDIUM,
	HEALTH_HIGH,

	NUM_HEALTH_LEVELS
};


//--------------------------------------------------------------------------------------------------------
enum PingRangeType
{
	PING_GOOD = 70,
	PING_MEDIUM = 140,
	PING_BAD = 250,
};


//--------------------------------------------------------------------------------------------------------
HealthRangeType GetHealthRange( bool incapped, bool goingToDie, int health, int maxHealth );
HealthRangeType GetHealthRange( bool incapped, bool goingToDie, int health, int maxHealth, float bufferHealth );

//--------------------------------------------------------------------------------------------------------
Color GetHealthColor( HealthRangeType healthRange );


#endif // TERRORCLIENT_H
