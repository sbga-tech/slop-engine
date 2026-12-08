// WitchVision.h
// Witch vision implementation
// Author: Michael Booth, September 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef _WITCH_VISION_H_
#define _WITCH_VISION_H_

#include "terrorplayer.h"
#include "zombiebot/zombiebotvision.h"

class Infected;
class IBody;
extern bool IsInCommentaryMode( void );

//----------------------------------------------------------------------------------------------------------------
/**
 * Witch derives from full-fledged IVision, since her behavior is
 * more complex than the common Infected
 */
class WitchVision : public ZombieBotVision
{
public:
	WitchVision( INextBot *bot ) : ZombieBotVision( bot ) { }
	virtual ~WitchVision() { }

	virtual bool IsIgnored( CBaseEntity *subject ) const;	// return true to ignore this entity

protected:
	virtual float GetNearNoticeRange( void ) const;			// anything closer than this range is always noticed
};

inline float WitchVision::GetNearNoticeRange( void ) const
{
	return 200.0f;
}

inline bool WitchVision::IsIgnored( CBaseEntity *subject ) const
{
	if( IsInCommentaryMode() && subject->IsPlayer() && !((CBasePlayer *)subject)->IsBot() ) //Ignore human controlled survivors in commentary mode
	{
		return true;
	}

	// if we're on fire, we attack ANYTHING
	if ( !GetBot()->GetEntity()->IsOnFire() )
	{
		CBaseCombatCharacter *actor = subject->MyCombatCharacterPointer();
		if ( !actor || !IsASurvivorTeam( actor->GetTeamNumber() ) )
		{
			// ignore anything that is not a survivor
			return true;
		}
	}
	
	// ignore incapacitated survivors	
	CTerrorPlayer *player = ToTerrorPlayer( subject );
	return ( player && player->IsIncapacitated() );
}


#endif // _WITCH_VISION_H_
