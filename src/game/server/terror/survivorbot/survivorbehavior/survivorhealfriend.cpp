// SurvivorHealFriend.cpp	
// Author: Michael Booth, July, 2008

#include "cbase.h"
#include "weapons/terrorweapon.h"

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorbehavior/survivorhealfriend.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------------------------------------------
SurvivorHealFriend::SurvivorHealFriend( CTerrorPlayer *teammate )
{
	m_patient = teammate;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorHealFriend::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// tell legs to approach our patient
	me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsApproach( m_patient ) );
	m_isMoving = true;

	CFmtStr modifiers( "Subject:%s", DescribeSubject( m_patient ) );
	me->SpeakIfAllowed( "SurvivorBotMovingToHealFriend", SPEECH_PRIORITY_NORMAL, modifiers );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorHealFriend::Update( SurvivorBot *me, float interval )
{
	IBody *body = me->GetBodyInterface();
		
	if ( m_patient.Get() == NULL )
	{
		return Done( "Patient is NULL" );
	}

	if ( !m_patient->IsAlive() || 
		 m_patient->IsIncapacitated() || 
		 m_patient->IsPounceVictim() || 
		 m_patient->IsTongueVictim() || 
		 m_patient->IsIT() ||
		 m_patient->GetTimeSinceAttackedByEnemy() < 3.0f )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_patient ) );
		me->SpeakIfAllowed( "SurvivorBotGiveUpHealingFriendInTrouble", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "My patient is dead, dying, or at the mercy of the infected" );
	}

	// ignore temporary health since it goes away when healed by a kit
	if ( m_patient->GetHealth() > 70 )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_patient ) );
		me->SpeakIfAllowed( "SurvivorBotGiveUpHealingFriendWhoIsHealthy", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "My patient has been healed" );
	}

	if ( m_patient->IsActionBeingPerformedOnMe( USE_ACTION_HEALING ) && !me->IsPerformingActionOnSomeoneElse( USE_ACTION_HEALING ) )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_patient ) );
		me->SpeakIfAllowed( "SurvivorBotGiveUpHealingFriendWhoSomeoneElseIsHealing", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "My patient is being healed by someone else" );
	}

	if ( !m_patient->IsActionBeingPerformedOnMe( USE_ACTION_HEALING ) && me->IsPerformingActionOnSomeoneElse( USE_ACTION_HEALING ) )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_patient ) );
		me->SpeakIfAllowed( "SurvivorBotGiveUpHealingWrongFriend", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "I started healing the wrong friend!" );
	}

	if ( m_patient->IsActionBeingPerformedOnMe() && !me->IsPerformingActionOnSomeoneElse() )
	{
		return Done( "My patient is involved in a use action with someone else" );
	}

	CTerrorWeapon *pKit = me->GetTerrorWeapon( WEAPON_FIRST_AID_KIT );

	if ( pKit == NULL )
	{
		CFmtStr modifiers( "Subject:%s", DescribeSubject( m_patient ) );
		me->SpeakIfAllowed( "SurvivorBotHealedFriend", SPEECH_PRIORITY_NORMAL, modifiers );

		return Done( "First Aid Kit has been consumed" );
	}

	CTerrorWeapon *theirWeapon = (CTerrorWeapon *)m_patient->GetActiveWeapon();
	if ( theirWeapon && theirWeapon->GetCSWpnData().GetWeaponType() == WEAPONTYPE_HEALING )
	{
		return Done( "My patient is holding a healing item, presumably to use on themselves" );
	}

	// equip the item so we can use it
	me->Weapon_Switch( pKit );

	// if our legs have brought us close enough, heal our patient
	if ( me->IsDistanceBetweenLessThan( m_patient, 0.8f * PLAYER_USE_RADIUS ) && IsLineOfSightClearToPatient( me ) )
	{
		// stop moving (or the heal will break off)
		if ( m_isMoving )
		{
			me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsWait );
			m_isMoving = false;
		}

		// look at our friend while we heal him
		body->AimHeadTowards( m_patient->EyePosition(), IBody::CRITICAL, 0.3f, NULL, "Looking at friend we are healing" );
		me->GetLocomotionInterface()->ClearStuckStatus( "Standing still to heal friend" );

		if ( me->GetVisionInterface()->IsLookingAt( m_patient->EyePosition(), 0.9f ) )
		{
			// heal them
			me->PressMeleeButton();
		}
	}
	else if ( !m_isMoving )
	{
		// they moved away, chase them down again
		me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsApproach( m_patient ) );
		m_isMoving = true;
	}

	return Continue();
}

//-----------------------------------------------------------------------------------------------------------------
// Custom vision function to ensure that we're actually looking at the right player
bool SurvivorHealFriend::IsLineOfSightClearToPatient( SurvivorBot *me )
{
	trace_t result;
	CTraceFilterSimple filter( me->GetEntity(), COLLISION_GROUP_NONE );

	UTIL_TraceLine( me->GetBodyInterface()->GetEyePosition(), m_patient->EyePosition(), MASK_L4D_VISION | m_patient->PlayerSolidMask(), &filter, &result );

	return ( result.fraction < 1.0 && result.m_pEnt == m_patient );
}

//-----------------------------------------------------------------------------------------------------------------
void SurvivorHealFriend::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	// return legs to their original behavior and delete approach behavior
	me->GetIntentionInterface()->PopLegsStack();

	// take our weapon out again (in case we didn't use our kit)
	me->EquipWeapon();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorHealFriend::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	if ( info.GetAttacker() && info.GetAttacker()->GetTeamNumber() == TEAM_ZOMBIE )
	{
		// an infected hurt me
		if ( me->GetProgressBarPercent() < 0.5f )
		{
			// just started healing - give up to deal with the attacker
			CFmtStr modifiers( "Subject:%s", DescribeSubject( m_patient ) );
			me->SpeakIfAllowed( "SurvivorBotAttackedWhileHealingFriend", SPEECH_PRIORITY_NORMAL, modifiers );

			return TryDone( RESULT_IMPORTANT, "Attacked while healing friend" );
		}
	}

	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorHealFriend::OnStuck( SurvivorBot *me )
{
	return TryDone( RESULT_CRITICAL, "Giving up because I'm stuck" );
}


//-----------------------------------------------------------------------------------------------------------------
QueryResultType SurvivorHealFriend::ShouldHurry( const INextBot *me ) const
{
	// hustle over and heal
	return ANSWER_YES;
}

