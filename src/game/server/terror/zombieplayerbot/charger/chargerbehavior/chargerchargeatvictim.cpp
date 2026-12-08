//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "../charger.h"
#include "chargerchargeatvictim.h"
#include "abilities/baseability.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//----------------------------------------------------------------------------------------
ChargerChargeAtVictim::ChargerChargeAtVictim( CTerrorPlayer *victim )
{
	m_victim = victim;
}


//----------------------------------------------------------------------------------------
ActionResult< Charger > ChargerChargeAtVictim::OnStart( Charger *me, Action< Charger > *priorAction )
{
	if ( m_victim.Get() == NULL )
	{
		return Done( "No victim" );
	}

	// reaction time can be super-human, because PZ's can see through walls and anticipate
	switch ( GetDifficulty() )
	{
	case DIFFICULTY_EASY:
		m_chargeTimer.Start( RandomFloat( 0.2f, 0.66f ) );
		break;

	case DIFFICULTY_NORMAL:
		m_chargeTimer.Start( RandomFloat( 0.1f, 0.33f ) );
		break;

	case DIFFICULTY_HARD:
	case DIFFICULTY_IMPOSSIBLE:
		m_chargeTimer.Start( 0.1f );
		break;
	}

	m_didCharge = false;

	return Continue();
}


//----------------------------------------------------------------------------------------
ActionResult< Charger > ChargerChargeAtVictim::Update( Charger *me, float interval )
{
	if ( m_victim.Get() == NULL )
	{
		return Done( "Lost our victim" );
	}

	CBaseAbility *ability = me->GetCustomAbility();
	if ( ability == NULL )
	{
		return Done( "No ability exists!" );
	}

	// Figure out how to figure out that we're done charging.
	if( m_didCharge && !(me->GetFlags() & FL_FROZEN) )
	{
		return Done("Finished Charge");
	}

	if( UTIL_IsFacingWithinTolerance( me, m_victim, 0.6f ) )
	{
		// If my enemy is not behind me, turn to look at them.
		me->GetBodyInterface()->AimHeadTowards( m_victim );
	}

	if ( m_chargeTimer.IsElapsed() && !me->IsCustomAbilityActive() )
	{
		if ( !m_didCharge && ability->IsAbilityReadyToFire() )
		{
			// time to charge!!!
			me->PressFireButton();
			m_didCharge = true;
			m_chargeTimer.Invalidate();
			return Continue();
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerChargeAtVictim::OnContact( Charger *me, CBaseEntity *other, CGameTrace *result )
{
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerChargeAtVictim::OnInjured( Charger *me, const CTakeDamageInfo &info )
{
	return TryToSustain( RESULT_CRITICAL );
}


//----------------------------------------------------------------------------------------------
EventDesiredResult< Charger > ChargerChargeAtVictim::OnShoved( Charger *me, CBaseEntity *pusher )
{
	return TryDone( RESULT_CRITICAL );
}

