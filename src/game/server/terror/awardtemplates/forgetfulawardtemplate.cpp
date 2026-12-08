// ForgetfulAwardTemplate.cpp
// An award given for being low on health, having time to heal but not doing so, and then getting knocked out.
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

// cbase must be the first include in a .cpp file!!!
#include "cbase.h"

#include "forgetfulawardtemplate.h"

#include "terrorplayer.h"
#include "weapon_csbase.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar SurvivorLimpHealth;

//-----------------------------------------------------------------------------------------------------------
CForgetfulAwardTemplate::CForgetfulAwardTemplate( int userid ) : CAwardTemplate( userid )
{
	m_hadTimeToHeal = false;
}

//-----------------------------------------------------------------------------------------------------------
CForgetfulAwardTemplate::~CForgetfulAwardTemplate()
{
}

//-----------------------------------------------------------------------------------------------------------
void CForgetfulAwardTemplate::OnCreate()
{
	ListenForGameEvent( "player_hurt" );
	ListenForGameEvent( "weapon_fire" );
	ListenForGameEvent( "player_incapacitated" );
	ListenForGameEvent( "player_death" );
	ListenForGameEvent( "weapon_given" );
	ListenForGameEvent( "item_pickup" );
	ListenForGameEvent( "heal_success" );
	ListenForGameEvent( "revive_success" );
	ListenForGameEvent( "pills_used" );
	ListenForGameEvent( "map_transition" );
}

//-----------------------------------------------------------------------------------------------------------
void CForgetfulAwardTemplate::FireGameEvent( IGameEvent *event )
{
	const char *eventName = event->GetName();
	if ( !eventName )
		return;

	CTerrorPlayer *owner = GetOwner();
	if( (owner == NULL)  ||  (owner->GetTeamNumber() != TEAM_SURVIVOR) )
		return;

	// When we get hurt, we'll set a timer counting if we are "bad off" (under 35, say) and have a health kit.  
	// Each time we fire our weapon or get hurt, we'll restart that timer and check the time against "too long".  
	// When we die or get incapped, if the timer was ever over a threshold, then we totally had time to heal, and didn't.

	if( FStrEq(eventName, "player_hurt") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( victim == owner )
		{
			// Just got hurt, so check if we had time to heal before right now, and start counting again for next time.
			CheckAndResetTimer();
		}
	}
	else if( FStrEq(eventName, "weapon_fire") )
	{
		CTerrorPlayer *shooter = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( shooter == owner )
		{
			// Likewise, if we are busy firing our weapon, check if we are firing after a down time, and start counting again.
			CheckAndResetTimer();
		}
	}
	else if( FStrEq(eventName, "revive_success") )
	{
		CTerrorPlayer *subject = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( subject == owner )
		{
			// When we get revived, we know our health is low, so start the timer just based on if we have a kit or not.
			if( DoesOwnerHaveHealthItem() )
			{
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Forgetful- Starting forgetful timer on revive.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				m_downTimeWithKit.Start();
			}
			else
			{
				m_downTimeWithKit.Invalidate();
				m_hadTimeToHeal = false;
			}
		}
	}
	else if( FStrEq(eventName, "player_incapacitated") || FStrEq(eventName, "player_death") )
	{
		CTerrorPlayer *victim = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( victim == owner )
		{
			// If we get knocked down, do one last check of if we had time to heal before now
			CheckAndResetTimer();

			if( m_hadTimeToHeal )
			{
				AWARD_LOG( 1, UTIL_VarArgs("%s(%d) -Forgetful- SUCCESS.\n", owner->GetPlayerName(), owner->GetUserID() ) );
				OnConditionsMet( AWARD_FORGETFUL );
			}

			m_downTimeWithKit.Invalidate();
			m_hadTimeToHeal = false;
		}
	}
	else if( FStrEq(eventName, "weapon_given") )
	{
		CTerrorPlayer *receiver = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		CTerrorPlayer *giver = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "giver" ) );
		CSWeaponID weaponID = (CSWeaponID)event->GetInt( "weapon" );

		CCSWeaponInfo *pInfo = GetWeaponInfo( weaponID );
		if ( pInfo && pInfo->GetWeaponType() == WEAPONTYPE_HEALING )
		{
			// If we give away or are given a health item, then restart the timer since the conditions have changed.
			if( receiver == owner || giver == owner )
			{
				if( DoesOwnerHaveHealthItem()  &&  ( (receiver->GetHealth() + receiver->GetHealthBuffer()) < SurvivorLimpHealth.GetFloat() ) )
				{
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Forgetful- Starting forgetful timer on being given health item.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_downTimeWithKit.Start();
				}
				else
				{
					m_downTimeWithKit.Invalidate();
					m_hadTimeToHeal = false; // Choose to give it away, we didn't forget to use it
				}
			}
		}
	}
	else if( FStrEq(eventName, "item_pickup") )
	{
		CTerrorPlayer *receiver = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "userid" ) );
		if( FStrEq( event->GetString( "item" ), "first_aid_kit") || FStrEq( event->GetString( "item" ), "pain_pills") )
		{
			// And likewise, when we pick up a health item, restart the timer
			if( receiver == owner )
			{
				if( DoesOwnerHaveHealthItem()  &&  ( (receiver->GetHealth() + receiver->GetHealthBuffer()) < SurvivorLimpHealth.GetFloat() ) )
				{
					AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Forgetful- Starting forgetful timer on picking up health item.\n", owner->GetPlayerName(), owner->GetUserID() ) );
					m_downTimeWithKit.Start();
				}
				else
				{
					m_downTimeWithKit.Invalidate();
				}
			}
		}
	}
	else if( FStrEq(eventName, "heal_success") )
	{
		CTerrorPlayer *healed = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( healed == owner )
		{
			if( m_hadTimeToHeal )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Forgetful- Cleared for healing.\n", owner->GetPlayerName(), owner->GetUserID() ) );

			// If we heal ourselves, then great, everything is fine.
			m_downTimeWithKit.Invalidate();
			m_hadTimeToHeal = false;
		}
	}
	else if( FStrEq(eventName, "pills_used") )
	{
		CTerrorPlayer *healed = (CTerrorPlayer *)UTIL_PlayerByUserId( event->GetInt( "subject" ) );
		if( healed == owner )
		{
			if( m_hadTimeToHeal )
				AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Forgetful- Cleared for healing.\n", owner->GetPlayerName(), owner->GetUserID() ) );

			// If we heal ourselves, then great, everything is fine.
			m_downTimeWithKit.Invalidate();
			m_hadTimeToHeal = false;
		}
	}
	else if( FStrEq(eventName, "map_transition") )
	{
		// Start timer over on transition since time itself restarts.
		if( DoesOwnerHaveHealthItem() &&  ( (owner->GetHealth() + owner->GetHealthBuffer()) < SurvivorLimpHealth.GetFloat() ) )
			m_downTimeWithKit.StartFromTime(0.0f);
		else
			m_downTimeWithKit.Invalidate();
	}
}

//-----------------------------------------------------------------------------------------------------------
void CForgetfulAwardTemplate::CheckAndResetTimer()
{
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return;

	int remainingHealth = owner->GetHealth() + owner->GetHealthBuffer();
	if( owner->IsIncapacitated() )
		remainingHealth = 0;

	const float FORGETFUL_TIME = 10.0f;
	if( m_downTimeWithKit.HasStarted() 
		&& m_downTimeWithKit.GetElapsedTime() >= FORGETFUL_TIME 
		&& remainingHealth < SurvivorLimpHealth.GetFloat()
		&& DoesOwnerHaveHealthItem()
		)
	{
		AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Forgetful- Had time (%.0f) to heal.\n", owner->GetPlayerName(), owner->GetUserID(), m_downTimeWithKit.GetElapsedTime() ) );
		m_hadTimeToHeal = true;
	}

	if( DoesOwnerHaveHealthItem() && remainingHealth < SurvivorLimpHealth.GetFloat() )
	{
		if( !m_hadTimeToHeal )// No need to spam if we are already set to trigger.
			AWARD_LOG( 2, UTIL_VarArgs("%s(%d) -Forgetful- Starting forgetful timer on damage or firing.\n", owner->GetPlayerName(), owner->GetUserID() ) );
		m_downTimeWithKit.Start();
	}
	else
	{
		m_downTimeWithKit.Invalidate();
	}
}

//-----------------------------------------------------------------------------------------------------------
bool CForgetfulAwardTemplate::DoesOwnerHaveHealthItem()
{
	CTerrorPlayer *owner = GetOwner();
	if( owner == NULL )
		return false;

	if ( owner->OwnsWeaponOfType( WEAPONTYPE_HEALING ) )
		return true;

	return false;
}