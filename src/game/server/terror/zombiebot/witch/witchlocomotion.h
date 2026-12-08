// WitchLocomotion.h
// Witch locomotion
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_LOCOMOTION_H_
#define _WITCH_LOCOMOTION_H_

#include "zombiebot/zombiebotlocomotion.h"
#include "terrorgamerules.h"

extern ConVar ZombieWitchSpeed;
extern ConVar ZombieWitchSpeedInjured;


//----------------------------------------------------------------------------------------------------------------
/**
 * The interface encapsulating *how* a bot moves through the world (walking? flying? etc)
 */
class WitchLocomotion : public ZombieBotLocomotion
{
public:
	DECLARE_CLASS( WitchLocomotion, ZombieBotLocomotion );

	WitchLocomotion( INextBot *bot );
	virtual ~WitchLocomotion() { }

	virtual bool IsAreaTraversable( const CNavArea *baseArea ) const;	///< return true if given area can be used for navigation
	
	virtual float GetRunSpeed( void ) const;			///< get maximum running speed
	virtual void SetSpeedLimit( float speed );			///< set maximum speed bot can reach, regardless of desired speed
	virtual float GetSpeedLimit( void ) const;			///< get maximum speed bot can reach, regardless of desired speed
	virtual float GetGroundAcceleration( void ) const;
	virtual float GetYawRate( void ) const;

	virtual void SetVelocity( const Vector &vecVelocity );

private:
	float m_speedLimit;
};


inline WitchLocomotion::WitchLocomotion( INextBot *bot ) : ZombieBotLocomotion( bot ) 
{
	m_speedLimit = 1000.0f;
}


inline void WitchLocomotion::SetSpeedLimit( float speed )
{
	m_speedLimit = speed;
}


inline float WitchLocomotion::GetSpeedLimit( void ) const
{
	return m_speedLimit;
}


inline void WitchLocomotion::SetVelocity( const Vector &vecVelocity )
{
	VectorCopy( vecVelocity, m_velocity );
}

inline bool WitchLocomotion::IsAreaTraversable( const CNavArea *baseArea ) const
{
	if ( baseArea->IsBlocked( TEAM_ZOMBIE ) )
	{
		return false;
	}

	TerrorNavArea *myArea = (TerrorNavArea *)GetBot()->GetEntity()->GetLastKnownArea();
	if ( myArea && !myArea->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT | TerrorNavArea::SPAWN_PLAYER_START ) )
	{
		// Witches cannot enter checkpoints (unless they are somehow already in one)
		// This makes them retreat from Survivors shooting at them from inside checkpoints
		TerrorNavArea *area = (TerrorNavArea *)baseArea;
		bool bAllowInCheckpoint = TheDirector->AllowWitchesInCheckpoints();
		if ( !bAllowInCheckpoint && area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT | TerrorNavArea::SPAWN_PLAYER_START ) )
		{
			return false;
		}
	}

	// extend
	return ZombieBotLocomotion::IsAreaTraversable( baseArea );
}


inline float WitchLocomotion::GetRunSpeed( void ) const
{
	return ZombieWitchSpeed.GetFloat();
}

#endif // _WITCH_LOCOMOTION_H_

