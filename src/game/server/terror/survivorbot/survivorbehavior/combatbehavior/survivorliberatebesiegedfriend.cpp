// SurvivorLiberateBesiegedFriend.cpp	
// Move near and kill all enemies attacking your friend
// Author: Michael Booth, August 2008

#include "cbase.h"

#include "survivorbot/survivorbot.h"
#include "survivorliberatebesiegedfriend.h"
#include "terrorfunctorutils.h"
#include "abilities/baseability.h"

#include "survivorbot/survivorbehavior/survivorcollectobject.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorattack.h"
#include "survivorbot/survivorbehavior/combatbehavior/survivorescapeladderambush.h"

#include "survivorbot/survivorlegs/survivorlegsapproach.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"

#include "zombiebot/infected/infected.h"

#include "weapons/terrorweapon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"




//----------------------------------------------------------------------------------------------
SurvivorLiberateBesiegedFriend::SurvivorLiberateBesiegedFriend( CTerrorPlayer *captive, SurvivorAction *postLiberationAction )
{
	m_captive = captive;
	m_postLiberationAction = postLiberationAction;
}


//----------------------------------------------------------------------------------------------
SurvivorAction *SurvivorLiberateBesiegedFriend::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttack;	
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorLiberateBesiegedFriend::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// tell legs to approach our besieged friend
	me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsApproach( m_captive ) );
	m_isMoving = true;

	return Continue();
}


//----------------------------------------------------------------------------------------------
/**
 * Move near and kill all enemies attacking friend
 */
SurvivorActionResult SurvivorLiberateBesiegedFriend::Update( SurvivorBot *me, float interval )
{
	if ( m_captive.Get() == NULL || !m_captive->IsAlive() )
	{
		// we were too late

		if ( m_postLiberationAction )
		{
			delete m_postLiberationAction;
		}

		return Done( "We're too late, they didn't make it" );
	}

	if ( !me->IsReachable( m_captive ) )
	{
		return Done( "They are unreachable" );
	}

	if( TheDirector->IsFinaleVehicleReady() )
	{
		// Bots on their way to help other bots must stop when the humans reach the rescue vehicle. (sjb)
		// The human players are indicating that they want to leave the fallen bots, so we comply.
		if( m_captive->IsBot() && m_captive->IsIncapacitated() )
		{
			NumHumansInRescueVehicleScan humanScan;
			ForEachSurvivor( humanScan );

			if( humanScan.GetCount() > 0 )
			{
				return Done( "Breaking off rescue because humans have entered the rescue vehicle.\n");
			}
		}
	}

	const float veryCloseRange = 50.0f;
	const float veryCloseRangeMelee = 24.0f;
	const float closeRange = 300.0f;

	float flRescueDist = veryCloseRange;

	bool bIsWieldingMeleeWeapon = me->IsWieldingWeaponOfType( WEAPONTYPE_MELEE ) || me->IsWieldingWeaponOfType( WEAPONTYPE_CHAINSAW );

	if( bIsWieldingMeleeWeapon && m_captive->IsDominatedBySpecialInfected() )
	{
		// Get closer if I am using a melee weapon, in case we have to swing it to help the victim.
		flRescueDist = veryCloseRangeMelee;
	}
	else if( m_captive->IsIncapacitated() && !m_captive->IsDominatedBySpecialInfected() && !m_captive->IsHangingFromLedge() )
	{
		// Otherwise if we're moving to revive a person who is incapped but not dominated or hanging and they
		// are situated below us, we must get closer than usual if we are higher than them or the +USE will
		// fail before completing. Usually this happens on staircases (sjb)
		if( me->GetAbsOrigin().z - m_captive->GetAbsOrigin().z >= 12.0f )
		{
			flRescueDist = veryCloseRangeMelee;
		}
	}

	if ( me->IsRangeLessThan( m_captive, flRescueDist ) )
	{
		if ( m_captive->IsTongueVictim() && m_timer.IsElapsed() )
		{
			// periodically try to shove them off the tongue
			static PressAltFireButtonReply shoveReply;
			me->GetBodyInterface()->AimHeadTowards( m_captive, IBody::CRITICAL, 0.5f, &shoveReply, "Shoving friend off tongue" );
			m_timer.Start( RandomFloat( 1.0f, 2.0f ) );
		}
		if ( m_captive->GetTimeSinceAttackedByEnemy() > 1.5f || !m_captive->IsBot() )
		{
			bool bCanSee = false;

			if( m_captive->IsHangingFromLedge() )
			{
				// Move slowly so I don't throw myself over the edge!
				me->PressWalkButton();

				// Try to look for the victim's eyes, not their center, which is often obscured by the ledge
				// from which they are hanging.
				bCanSee = me->GetVisionInterface()->IsAbleToSee( m_captive->EyePosition(), IVision::DISREGARD_FOV );
			}
			else
			{
				bCanSee = me->GetVisionInterface()->IsAbleToSee( m_captive, IVision::DISREGARD_FOV );
			}

			if ( bCanSee )
			{
				// reached our besieged friend
				if ( m_postLiberationAction )
				{
					return ChangeTo( m_postLiberationAction, "Reached our besieged friend" );
				}
				return Done( "Reached our besieged friend, and have no explicit post-liberation action" );
			}
		}
	}
	// if we have moved into position and can see our friend, stop
	else if( m_captive->IsTongueVictim() )
	{
		// This code tries to help the bot to aim at the smoker, in the hopes that the bot will
		// fire at the smoker as they approach. Only run this code if the code above hasn't 
		// already decided to try to bash the victim. 
		CTerrorPlayer *pTheSmoker = m_captive->GetTongueOwner();

		if( fabs( pTheSmoker->GetAbsOrigin().z - m_captive->GetAbsOrigin().z ) > 60.0f )
		{
			const RecognizedActor *pThreatActor = me->GetIntentionInterface()->GetThreat();
			if( pThreatActor != NULL && IsSpecialType( pThreatActor->GetActor()->GetClass() ) && !pThreatActor->GetActor()->IsA( ZOMBIE_SMOKER ) )
			{
				// Continue here, to prevent running the code below which would lock the bot's view on the smoker
				// and cause them to ignore other special infected threats (and possibly 'freeze up')
				return Continue();
			}
			else if( TheDirector->IsTankInPlay() || TheDirector->IsWitchInPlay() )
			{
				// See above
				return Continue();
			}

			// The smoker is higher or lower than our pal. This means we could be shooting at him while
			// we're running to help our buddy.
			if( me->Get2DRangeTo( pTheSmoker ) <= 600.0f && me->IsBeingHeroic() && !bIsWieldingMeleeWeapon )
			{
				// I'm within 50 feet and I can see the smoker. If I'm being heroic, I will
				// attempt to save them by killing the smoker.
				me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsWait );
				m_isMoving = false;

				if( me->GetVisionInterface()->IsAbleToSee( pTheSmoker, IVision::DISREGARD_FOV ) )
				{
					// If yes, shoot the smoker.
					me->GetBodyInterface()->AimHeadTowards( pTheSmoker, IBody::CRITICAL, 0.5f, NULL, "Want to shoot the smoker holding my friend!" );
				}
			}
			else
			{
				me->GetBodyInterface()->AimHeadTowards( pTheSmoker, IBody::CRITICAL, 0.5f, NULL, "Want to shoot the smoker holding my friend!" );
			}
		}
	}
	else if ( me->IsRangeLessThan( m_captive, closeRange ) && me->GetVisionInterface()->IsAbleToSee( m_captive, IVision::DISREGARD_FOV ) )
	{
		// threat in this context is threatening to m_captive (unless we're far away)
		const RecognizedActor *threat = me->GetIntentionInterface()->GetThreat();
		if ( threat && threat->IsVisible() )
		{
			me->GetBodyInterface()->AimHeadTowards( threat->GetActor(), IBody::CRITICAL, 0.5f, NULL, "Trying to face the infected that has my friend" );

			// only stop if we're actually firing at an enemy, so we don't stop when we CANT fire, like near car alarms
			// Do not stop if we're weilding a melee weapon!
			if ( m_isMoving && me->GetTimeSinceLastFiredWeapon() < 1.0f && !me->IsBeingHeroic() && !bIsWieldingMeleeWeapon )
			{
				// hold here and dispatch visible threats
				me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsWait );
				m_isMoving = false;
			}
		}
		else if ( !m_isMoving )
		{
			// we're close, but still can't see the threat to our friend (ie: smoker far away with long tongue), get closer
			me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsApproach( m_captive ) );
			m_isMoving = true;
		}

		if ( !threat || 
			 ( !me->GetIntentionInterface()->IsImmediatelyDangerousTo( m_captive, threat->GetActor() ) && 
			   !me->GetIntentionInterface()->IsImmediatelyDangerousTo( me, threat->GetActor() ) ) )
		{
			if ( m_captive->GetTimeSinceAttackedByEnemy() > 1.5f )
			{
				if ( m_postLiberationAction )
				{
					// no molsters, time is up, we're done - go to next behavior
					return ChangeTo( m_postLiberationAction, "I don't see any enemies attacking my friend" );
				}

				return Done( "I don't see any enemies attacking my friend, and have no explicit post-liberation action" );
			}
		}
	}
	else if ( !m_isMoving )
	{
		// get closer
		me->GetIntentionInterface()->ChangeLegs( new SurvivorLegsApproach( m_captive ) );
		m_isMoving = true;
	}
	else if( m_isMoving )
	{
		const RecognizedActor *threat = me->GetIntentionInterface()->GetThreat();
		if ( threat && threat->IsVisible() )
		{
			me->GetBodyInterface()->AimHeadTowards( threat->GetActor(), IBody::CRITICAL, 0.5f, NULL, "Trying to face the infected that has my friend" );
		}
	}

	return Continue();
}


//----------------------------------------------------------------------------------------------
void SurvivorLiberateBesiegedFriend::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	me->GetIntentionInterface()->PopLegsStack();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLiberateBesiegedFriend::OnInjured( SurvivorBot *me, const CTakeDamageInfo &info )
{
	// keep trying to save our friend unless we're hurt
	if ( me->GetHealth() + me->GetHealthBuffer() < 50.0f )
	{
		return TryDone( RESULT_IMPORTANT, "Ouch! I have to defend myself!" );
	}

	// if we're attacked on a ladder - get off!
	if ( me->GetLocomotionInterface()->IsUsingLadder() )
	{
		return TrySuspendFor( new SurvivorEscapeLadderAmbush, RESULT_CRITICAL, "I'm being attacked while helpless on a ladder!" );
	}

	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLiberateBesiegedFriend::OnContact( SurvivorBot *me, CBaseEntity *other, CGameTrace *result /*= NULL */ )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLiberateBesiegedFriend::OnShoved( SurvivorBot *me, CBaseEntity *pusher )
{
	return TryContinue();
}


//----------------------------------------------------------------------------------------------
SurvivorEventDesiredResult SurvivorLiberateBesiegedFriend::OnThreatChanged( SurvivorBot *me, CBaseEntity *threat )
{
	// stay on target
	return TryToSustain();
}


//----------------------------------------------------------------------------------------------
QueryResultType	SurvivorLiberateBesiegedFriend::ShouldHurry( const INextBot *me ) const
{
	return ANSWER_YES;
}


//----------------------------------------------------------------------------------------------
/**
 * Return true if we should wait for 'blocker' that is across our path somewhere up ahead.
 */
QueryResultType SurvivorLiberateBesiegedFriend::IsHindrance( const INextBot *me, CBaseEntity *blocker ) const
{
	return ANSWER_NO;
}


//----------------------------------------------------------------------------------------------
/**
 * Override threat selection to focus on captive's molesters
 */
CBaseCombatCharacter *SurvivorLiberateBesiegedFriend::SelectMoreDangerousThreat( const INextBot *me, 
																				  const CBaseCombatCharacter *subject,
																				  CBaseCombatCharacter *threat1, 
																				  CBaseCombatCharacter *threat2 ) const
{
	if ( me->IsSelf( subject ) )
	{
		const float closeRange = 300.0f;
		if ( !me->IsRangeLessThan( m_captive, closeRange ) || !me->GetVisionInterface()->IsAbleToSee( m_captive, IVision::DISREGARD_FOV ) )
		{
			// we're not in position to destroy our friend's threats yet, use our own so we can clear our path
			return NULL;
		}

		SurvivorBot *bot = static_cast< SurvivorBot * >( me->GetEntity() );

		return bot->GetIntentionInterface()->SelectMoreDangerousThreat( me, m_captive, threat1, threat2 );
	}

	return NULL;
}


//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorDispatchEnemy::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// Get the job done or give up.
	m_giveUpTimer.Start( 8.0f ); 
	m_bReleaseFireButton = false;
	m_bWeaponIsReady = false;
	return Continue();
}

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorDispatchEnemy::UpdateWeaponNotReady( SurvivorBot *me, float interval )
{
	// First see if the weapon we have out is suitable.
	CTerrorWeapon *pCurrentWeapon = ToTerrorWeapon( me->GetActiveWeapon() );

	if( pCurrentWeapon )
	{
		// First, see if we're holding our primary weapon.
		if( me->Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) == pCurrentWeapon )
		{
			if( pCurrentWeapon->GetWeaponID() == WEAPON_GRENADE_LAUNCHER )
			{
				// If it's a grenade launcher, use my pistols or melee
				if( me->Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) )
				{
					me->Weapon_Switch( me->Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) );
				}
				else
				{
					return Done("No suitable weapon");
				}
			}

			// we are switching to something valid.
			m_bWeaponIsReady = true;
		}
		else if( me->Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) == pCurrentWeapon ) 
		{
			// Anything we can wield in the secondary slot is fine.
			m_bWeaponIsReady = true;
		}
		else
		{
			// Try to switch to our primary or secondary weapon
			CTerrorWeapon *pPrimary = ToTerrorWeapon( me->Weapon_GetSlot( WEAPON_SLOT_PRIMARY ) );
			if ( pPrimary && pPrimary->GetWeaponID() != WEAPON_GRENADE_LAUNCHER )
			{
				me->Weapon_Switch( pPrimary );
			}
			else
			{
				CTerrorWeapon *pSecondary = ToTerrorWeapon( me->Weapon_GetSlot( WEAPON_SLOT_SECONDARY ) );
				if ( pSecondary )
				{
					me->Weapon_Switch( pSecondary );
				}
				else
				{
					// no valid primary, no valid secondary - this should never happen
					Assert( 0 );
					return Done( "We have no weapons with which to dispatch an enemy." );
				}
			}
		}
	}

	return Continue();
}

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorDispatchEnemy::UpdateWeaponReady( SurvivorBot *me, float interval )
{
	if ( m_giveUpTimer.IsElapsed() )
	{
		// Give up
		return Done( "Timeout" );
	}

	if( m_hVictim.Get() == NULL || !m_hVictim->IsAlive() )
	{
		return Done( "Target is dispatched");
	}

	if ( !me->IsAlive() || me->IsIT() || me->IsDominatedBySpecialInfected() )
	{
		return Done( "I am dead, dying, or at the mercy of the infected" );
	}

	if ( me->IsActionBeingPerformedOnMe() && !me->IsPerformingActionOnSelf() )
	{
		return Done( "Someone is healing me or giving me ammo" );
	}

	me->GetBodyInterface()->AimHeadTowards( m_hVictim, IBody::CRITICAL, 1.5f, NULL, "Dispatching an enemy" );

	// Push and release the fire button repeatedly, changing state each update. 
	// This is nice because it works for all guns and weapons.
	if( m_bReleaseFireButton )
	{
		me->ReleaseFireButton();
		m_bReleaseFireButton = false;
	}
	else
	{
		me->PressFireButton();
		m_bReleaseFireButton = true;
	}

	return Continue();
}

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorDispatchEnemy::Update( SurvivorBot *me, float interval )
{
	if( m_bWeaponIsReady )
	{
		return UpdateWeaponReady( me, interval );
	}

	return UpdateWeaponNotReady( me, interval );
}