// SurvivorCollectObject.cpp	
// Move to an object and pick it up
// Author: Michael Booth, January 2007
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorbehavior/survivorcollectobject.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------------------------------------------
SurvivorAction *SurvivorCollectObject::InitialContainedAction( SurvivorBot *me )
{
	// fire at threats while we move to collect our item
	return new SurvivorAttack;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorCollectObject::SurvivorCollectObject( CBaseEntity *object ) : SurvivorUseObject( object )
{
}


//-----------------------------------------------------------------------------------------------------------------
bool SurvivorCollectObject::ShouldGiveUp( SurvivorBot *me ) const
{
	const SurvivorTeamSituation &team = me->GetTeamSituation();
	if ( team.AreAnyFriendsDominated() || team.m_down || TheDirector->IsTankInPlay() || me->GetTimeSinceAttackedByEnemy() < 2.0f )
	{
		// friends are in trouble, or otherwise not a great time to scavenge.
		return true;
	}

	return BaseClass::ShouldGiveUp( me );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorCollectObject::OnMoveToFailure( SurvivorBot *me, const Path *path, MoveToFailureType reason )
{
	CBaseEntity *object = m_object.Get();
	if ( object == NULL )
	{
		return TryDone( RESULT_CRITICAL, "Stuck trying to collect NULL item" );
	}

	object->Use( me, me, USE_ON, 0.0f );
	me->OnUseEntity( object, USE_TOGGLE );

	if ( me->IsDebugging( NEXTBOT_BEHAVIOR ) )
	{
		ConColorMsg( Color( 255, 100, 0, 255 ), "%3.2f: WARNING: %s collected %s because path to it failed!\n", gpGlobals->curtime, me->GetPlayerName(), object->GetClassname() );
	}

	return TryDone( RESULT_CRITICAL, "Stuck trying to collect an item" );
}



//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
SurvivorAction *SurvivorRescueBarricadedFriend::InitialContainedAction( SurvivorBot *me )
{
	// fire at threats while we move to rescue our friend
	return new SurvivorAttack;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorRescueBarricadedFriend::SurvivorRescueBarricadedFriend( CBaseEntity *object ) : SurvivorUseObject( object )
{
}

//-----------------------------------------------------------------------------------------------------------------
float SurvivorRescueBarricadedFriend::GetUseRange( SurvivorBot *me, CBaseEntity *object ) const
{
	// We want the bots to move directly to the rescue entity, as the side-effect of
	// opening doors on the way is what actually triggers the rescue. Once the rescue 
	// is triggered, they'll give up trying to move to the rescue entity.
	return 0.f;
}

//-----------------------------------------------------------------------------------------------------------------
bool SurvivorRescueBarricadedFriend::ShouldGiveUp( SurvivorBot *me ) const
{
	// give up if someone already rescued our friend
	CSurvivorRescue *rescue = (CSurvivorRescue *)m_object.Get();
	if ( rescue == NULL || !rescue->IsCallingForHelp() )
	{
		return true;
	}
	
	return BaseClass::ShouldGiveUp( me );
}


//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
SurvivorDislodgeVictim::SurvivorDislodgeVictim( CBaseEntity *object, bool bIsBashAllowed ) : SurvivorUseObject( object )
{
	m_isBashAllowed = bIsBashAllowed;
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * Attack threats while we approach our friend
 */
SurvivorAction *SurvivorDislodgeVictim::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorDislodgeVictim::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// stand up and get moving!
	me->ReleaseCrouchButton();

	return BaseClass::OnStart( me, priorAction );
}


//-----------------------------------------------------------------------------------------------------------------
bool SurvivorDislodgeVictim::ShouldGiveUp( SurvivorBot *me ) const
{
	// give up if friend has somehow become dislodged
	CTerrorPlayer *victim = (CTerrorPlayer *)m_object.Get();

	if ( victim == NULL || ( !victim->IsTongueVictim() && !victim->IsPounceVictim() && !victim->IsJockeyVictim() ) || IsUseStarted( me ) )	// should be IsDominatedBySpecialInfected ?
	{
		return true;
	}

	// ignore threats - save our friend!
	return false;
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * When we start using the object
 */
void SurvivorDislodgeVictim::OnStartUse( SurvivorBot *me )
{
	// shove 'em off!
	if( m_isBashAllowed )
	{
		me->GetBodyInterface()->AimHeadTowards( m_object, IBody::MANDATORY, 1.0f, &g_SurvivorBotMeleeOnReply, "Dislodging enemy from my friend!" );
		me->OnFavorGiven( (CTerrorPlayer *)m_object.Get() );
	}
	else
	{
		me->GetBodyInterface()->AimHeadTowards( m_object, IBody::MANDATORY, 1.0f, &g_SurvivorBotAttackOnReply, "Trying to dislodge by attacking" );
	}

	return BaseClass::OnStartUse( me );
}


//----------------------------------------------------------------------------------------------
/**
 * Return position on object where we can use it
 */
const Vector &SurvivorDislodgeVictim::GetUsePoint( SurvivorBot *me, CBaseEntity *object ) const
{
	// aim at the center of our friend's body
	return object->WorldSpaceCenter();
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * Always hustle to save a choking friend
 */
QueryResultType SurvivorDislodgeVictim::ShouldHurry( const INextBot *me ) const
{
	return ANSWER_YES;
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * Should we wait for blocker in our path?
 */
QueryResultType SurvivorDislodgeVictim::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	// wait for nothing - get to our friend!
	return ANSWER_NO;
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorDislodgeVictim::OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result )
{
	// if we bump into a zombie, shove them out of the way
	if ( other && other->GetTeamNumber() == TEAM_ZOMBIE )
	{
		if( m_isBashAllowed )
		{
			me->GetBodyInterface()->AimHeadTowards( other, IBody::IMPORTANT, 1.0f, &g_SurvivorBotMeleeOnReply, "Shoving enemy out of my way" );
		}
		else
		{
			me->GetBodyInterface()->AimHeadTowards( other, IBody::IMPORTANT, 1.0f, &g_SurvivorBotAttackOnReply, "Trying to kill friend's attacker" );
		}
	}

	return BaseClass::OnContact( me, other, result );
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorDislodgeVictim::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	// don't give up!
	return TryToSustain();
}



#ifdef NOT_READY_YET
//-----------------------------------------------------------------------------------------------------------------
/**
 * Return the more dangerous of the two threats, or NULL if we have no opinion.
 */
CBaseCombatCharacter *SurvivorDislodgeVictim::SelectMoreDangerousThreat( const INextBot *me, CBaseCombatCharacter *threat1, CBaseCombatCharacter *threat2 ) const
{
	// Unless a threat is right in my face, the Smoker/Hunter that has our friend is most dangerous right now
	CTerrorPlayer *victim = (CTerrorPlayer *)m_object.Get();
	if ( victim )
	{

	}
}
#endif // _DEBUG


//-----------------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------------
SurvivorAmbushBoomer::SurvivorAmbushBoomer( CBaseEntity *object ) : SurvivorUseObject( object )
{
	m_didAmbush = false;
}


//-----------------------------------------------------------------------------------------------------------------
bool SurvivorAmbushBoomer::ShouldGiveUp( SurvivorBot *me ) const
{
	if ( m_didAmbush )
	{
		// already whacked him - retreat
		return true;
	}

// dont give up if boomer is still really close - kill him
// 	if ( me->IsIT() )
// 	{
// 		// too late - he got me
// 		return true;
// 	}

	CTerrorPlayer *boomer = (CTerrorPlayer *)m_object.Get();
	if ( boomer == NULL )
	{
		return true;
	}

	if ( boomer->IsNextShoveLethal() )
	{
		// we'll make him explode if we shove him - don't!
		return true;
	}

	if ( boomer->IsStunned() )
	{
		// someone already stumbled him
		return true;
	}

	return false;

	// don't chain, since the basic Use logic gives up because the Boomer is a threat
	//return BaseClass::ShouldGiveUp( me );
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * When we start using the object
 */
void SurvivorAmbushBoomer::OnStartUse( SurvivorBot *me )
{
	// smack that Boomer
	me->PressMeleeButton();
	m_didAmbush = true;

	return BaseClass::OnStartUse( me );
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * Hurry before he vomits on us
 */
QueryResultType SurvivorAmbushBoomer::ShouldHurry( const INextBot *me ) const
{
	return ANSWER_YES;
}


//-----------------------------------------------------------------------------------------------------------------
/**
 * Dont wait - he's going to vomit any second
 */
QueryResultType SurvivorAmbushBoomer::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	return ANSWER_NO;
}
