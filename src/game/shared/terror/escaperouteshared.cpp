/**
 * EscapeRouteShared.cpp
 * Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved
 */

#include "cbase.h"
#include "escaperoute.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
CEscapeRoute *g_spawnPath = NULL;
CEscapeRoute *TheEscapeRoute( void )
{
	return g_spawnPath;
}


//--------------------------------------------------------------------------------------------------------
CEscapeRoute::~CEscapeRoute()
{
	if ( g_spawnPath == this )
	{
		g_spawnPath = NULL;
	}
}


//--------------------------------------------------------------------------------------------------------
void CEscapeRoute::GetPositionOnPath( float percent, Vector *position ) const
{
	if ( percent <= 0 )
	{
		*position = GetPosition( m_posCount - 1 );
		return;
	}

	if ( percent >= 1 )
	{
		*position = GetPosition( 0 );
		return;
	}

	float targetDistance = GetPathLength() * percent;

	for ( int i=m_posCount-1; i>0; --i )
	{
		Vector start( GetPosition( i ) );
		Vector end( GetPosition( i - 1 ) );

		float distance = start.DistTo( end );
		if ( distance > targetDistance )
		{
			// This is it!
			Vector dir = end - start;
			*position = start + targetDistance/distance * dir;
			return;
		}

		targetDistance -= distance;
	}

	*position = vec3_origin;
	return;
}


//--------------------------------------------------------------------------------------------------------
