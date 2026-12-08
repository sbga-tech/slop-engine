//========= Copyright (c) 1996-2010, Valve Corporation, All rights reserved. ============//
//
// Purpose: throw an item to the ground
//
// $NoKeywords: $
//=====================================================================================//

#include "cbase.h"
#include "weapons/terrorweapon.h"
#include "director_itemmanager.h"
#include "director_challenge.h"

#include "survivorbot/survivorbot.h"
#include "survivorbot/survivorbehavior/survivorgiveitem.h"
#include "survivorbot/survivorlegs/survivorlegswait.h"
#include "survivorbot/survivorlegs/survivorlegsapproach.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar survivor_give_attract_timeout( "survivor_give_attract_timeout", "12", FCVAR_CHEAT, "How long to try and attract a recipient for an item give before giving up" );

#define ITEM_GIVE_RANGE_SHORT_SQ	450*450
#define ITEM_GIVE_RANGE_MEDIUM_SQ	800*800

//----------------------------------------------------------------------------------------------
class ItemRecipientScan
{
public:
	ItemRecipientScan( const Vector &spot )
	{
		m_spot = spot;
		m_pBestPlayer = NULL;
		m_closeRangeSq = FLT_MAX;
		m_flBestDot = -1.0f;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			if ( player->IsIncapacitated() || player->IsDominatedBySpecialInfected() )
			{
				return true;
			}

			Vector to = player->WorldSpaceCenter() - m_spot;
			float rangeSq = to.LengthSqr();

			// ignore if they are not at least in 'medium' range
			if ( rangeSq > ITEM_GIVE_RANGE_MEDIUM_SQ )
				return true;

			// ignore if they are outside of 'short' range and we already have someone inside 'short' range
			if ( rangeSq > ITEM_GIVE_RANGE_SHORT_SQ && m_flBestDot > -1.0 )
				return true;

			if ( rangeSq < m_closeRangeSq )
			{
				trace_t result;
				NextBotTraceFilterIgnoreActors filter( NULL, COLLISION_GROUP_NONE );
				UTIL_TraceLine( m_spot, player->WorldSpaceCenter(), MASK_L4D_VISION, &filter, &result );
				if ( result.fraction >= 1.0f && !result.startsolid )
				{
					// all players inside 'short' range are then compared on how closely they are looking at the spot
					if ( rangeSq < ITEM_GIVE_RANGE_SHORT_SQ )
					{
						Vector toBot = m_spot - player->WorldSpaceCenter();
						toBot.NormalizeInPlace();
						Vector eyeForward;
						AngleVectors( player->EyeAngles(), &eyeForward );

						float flDot = DotProduct( toBot, eyeForward );

						if ( flDot < m_flBestDot )
							return true;

						// set the best dot
						m_flBestDot = flDot;
					}

					m_closeRangeSq = rangeSq;
					m_pBestPlayer = player;
				}
			}
		}
		return true;
	}

	CTerrorPlayer *GetPlayer( void ) const
	{
		return m_pBestPlayer;
	}

	bool IsCloserThan( float range )
	{
		return ( m_closeRangeSq < (range * range) );
	}

	bool IsFartherThan( float range )
	{
		return ( m_closeRangeSq > (range * range) );
	}

	float GetDot( void ) const
	{
		return m_flBestDot;
	}

	Vector m_spot;
	CTerrorPlayer *m_pBestPlayer;
	float m_closeRangeSq;
	float m_flBestDot;
};

class SurvivorItemStateScan
{
public:
	SurvivorItemStateScan()
	{
		m_iNumHealthKits = 0;
		m_iNumDefibs = 0;
		m_iNumAlive = 0;
		m_iNumWithLowHealth = 0;
	}

	bool operator() ( CTerrorPlayer *player )
	{
		if ( !player->IsAlive() )
			return true;

		m_iNumAlive++;

		if ( player->GetCSWeapon( WEAPON_FIRST_AID_KIT ) )
		{
			m_iNumHealthKits++;
		}

		if ( player->GetCSWeapon( WEAPON_DEFIBRILLATOR ) )
		{
			m_iNumDefibs++;
		}

		if ( player->GetHealth() < 50 )
		{
			m_iNumWithLowHealth++;
		}

		return true;
	}

	int m_iNumHealthKits;
	int m_iNumDefibs;
	int m_iNumAlive;
	int m_iNumWithLowHealth;
};


//-----------------------------------------------------------------------------------------------------------------
SurvivorAttractForItemGive::SurvivorAttractForItemGive()
{
}

//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorAttractForItemGive::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	m_giveUpTimer.Start( survivor_give_attract_timeout.GetFloat() );	// throw the item anyway after this time

	m_shoutTimer.Start( 0.1f );	// start shouting asap

	return Continue();
}

//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorAttractForItemGive::Update( SurvivorBot *me, float interval )
{
	if ( m_giveUpTimer.IsElapsed() )
	{
		return ChangeTo( new SurvivorGiveItem( NULL ), "No-one came to get the item, throwing it anyway" );
	}

	// get the best survivor ( in short or medium range )
	Vector vec( me->EyePosition() );
	ItemRecipientScan scan( vec );
	ForEachSurvivor( scan );

	CTerrorPlayer *pBestRecipient = scan.GetPlayer();

	// no-one in range, don't yell
	if ( !pBestRecipient )
		return Continue();

	// someone is short or medium, look at them
	me->GetBodyInterface()->AimHeadTowards( pBestRecipient, IBody::INTERESTING, 1.0f, NULL, "Looking at who I might give an item to" );

	if ( scan.IsCloserThan( ITEM_GIVE_RANGE_SHORT_SQ ) && scan.GetDot() > 0.9f )
	{
		return ChangeTo( new SurvivorGiveItem( pBestRecipient ), "Someone is close enough and looking at me." );
	}

	// if they've been in short for long enough, just give it

	// if it's not time to yell again
	if ( m_shoutTimer.IsElapsed() )
	{
		// a survivor is in medium range, or in short range but not looking up at me
		CFmtStr modifiers( "GiveTarget:%s", SurvivorCharacterName( pBestRecipient->GetCharacter() ) );
		me->SpeakIfAllowed( "SurvivorBotAttractPlayerForThrow", SPEECH_PRIORITY_NORMAL, modifiers );

		// reset the yell timer
		m_shoutTimer.Start( RandomFloat( 3.0f, 5.0f ) );
	}

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorGiveItem::SurvivorGiveItem( CTerrorPlayer *pRecipient )
{
	m_hRecipient = pRecipient;
	m_hItem = NULL;
}

//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorGiveItem::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// select the item and add it to our inventory
	m_weaponID = SelectItemTypeToGive();

	Assert( !me->GetCSWeapon( m_weaponID ) );	// bot already has this item?

	CTerrorWeapon *pItem = ToTerrorWeapon( me->GiveNamedItem( WeaponIDToClassname( m_weaponID ) ) );

	if ( !pItem )
		return Done( "Unable to give myself the item to give" );

	m_hItem = pItem;

	if ( me->GetActiveWeapon() != pItem && !me->Weapon_Switch( pItem ) )
		return Done( "Unable to switch to the item we're trying to give.");

	Assert( me->GetActiveWeapon() == pItem );

	if ( m_hRecipient )
	{
		me->GetBodyInterface()->AimHeadTowards( m_hRecipient, IBody::IMPORTANT, 1.0f, NULL, "Looking at who I might give an item to" );
		CFmtStr modifiers( "GiveTarget:%s", SurvivorCharacterName( m_hRecipient->GetCharacter() ) );
		me->SpeakIfAllowed( "SurvivorBotTakeThisItem", SPEECH_PRIORITY_NORMAL, modifiers );
	}
	else
	{
		me->SpeakIfAllowed( "SurvivorBotTakeThisItem", SPEECH_PRIORITY_NORMAL );
	}

	m_throwItemTimer.Start( 2.0f );

	return Continue();
}

//-----------------------------------------------------------------------------------------------------------------
void SurvivorGiveItem::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	// if we did not throw the item for some reason, destroy it
	if ( m_hItem.Get() )
	{
		me->Weapon_Detach( m_hItem );
		UTIL_Remove( m_hItem );
	}
}

//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorGiveItem::Update( SurvivorBot *me, float interval )
{
	if ( m_throwItemTimer.IsElapsed() )
	{
		ThrowItem( me );
		return Done();
	}

	return Continue();
}

//-----------------------------------------------------------------------------------------------------------------
CSWeaponID SurvivorGiveItem::SelectItemTypeToGive( void )
{
	SurvivorItemStateScan scan;
	ForEachSurvivor( scan );

	/*
	if ( scan.m_iNumAlive < NUM_SURVIVOR_CHARACTERS && scan.m_iNumDefibs <= 0 && TheDirector->GetItemManager()->L4D1SurvivorCanGiveItem( WEAPON_DEFIBRILLATOR ) )
	{
		TheDirector->GetItemManager()->L4D1SurvivorMarkWeaponAsGiven( WEAPON_DEFIBRILLATOR );
		return WEAPON_DEFIBRILLATOR;
	}*/	

	if ( scan.m_iNumWithLowHealth > scan.m_iNumHealthKits )
	{
		return TheDirector->GetChallengeMode()->TempHealthOnly() ? WEAPON_PAIN_PILLS : WEAPON_FIRST_AID_KIT;
	}

	if ( TheDirector->GetItemManager()->L4D1SurvivorCanGiveItem( WEAPON_CHAINSAW ) )	// super weapons are linked
	{
		int iSuperWeapon = RandomInt(0,100);
		if ( iSuperWeapon < 2 )
		{
			TheDirector->GetItemManager()->L4D1SurvivorMarkWeaponAsGiven( WEAPON_CHAINSAW );
			return WEAPON_CHAINSAW;
		}
		else if ( iSuperWeapon < 4 )
		{
			TheDirector->GetItemManager()->L4D1SurvivorMarkWeaponAsGiven( WEAPON_RIFLE_M60 );
			return WEAPON_RIFLE_M60;
		}
	}

	CSWeaponID weapon = WEAPON_PAIN_PILLS;

	switch( RandomInt( 0, 4 ) )
	{
	case 0:
		weapon = WEAPON_MOLOTOV;
		break;
	case 1:
		weapon = WEAPON_VOMITJAR;
		break;
	case 2:
		weapon = WEAPON_PIPE_BOMB;
		break;
	case 3:
		weapon = WEAPON_PAIN_PILLS;
		break;
	case 4:
		weapon = WEAPON_ADRENALINE;
		break;

	default:
		break;
	}

	return weapon;
}

#define THROW_TARGET_NAME		"throw_item_target"

//-----------------------------------------------------------------------------------------------------------------
void SurvivorGiveItem::ThrowItem( SurvivorBot *me )
{
	// if our target is far away, or dead, just throw it to their last good position
	if ( !m_hItem.Get() )
		return;

	Assert( m_hItem->GetOwner() == me );

	Vector vecToRecipient;

	if ( m_hRecipient )
	{
		vecToRecipient = m_hRecipient->GetAbsOrigin() - me->GetAbsOrigin();
		vecToRecipient.z = 0;	
		vecToRecipient.NormalizeInPlace();
	}
	else
	{
		// try to throw forward
		AngleVectors( me->EyeAngles(), &vecToRecipient );
	}

	// find the best info_target to throw the item at
	CBaseEntity *pBestTarget = NULL;
	float flBestDot = -1;
	CBaseEntity *pTarget = gEntList.FindEntityByName( NULL, THROW_TARGET_NAME );
	while ( pTarget )
	{
		trace_t result;
		NextBotTraceFilterIgnoreActors filter( NULL, COLLISION_GROUP_NONE );
		UTIL_TraceLine( me->EyePosition(), pTarget->GetAbsOrigin(), MASK_L4D_VISION, &filter, &result );
		if ( result.fraction >= 1.0f && !result.startsolid )
		{
			Vector vecToTarget = result.endpos - result.startpos;		
			vecToTarget.z = 0;
			vecToTarget.NormalizeInPlace();

			float flDot = DotProduct( vecToRecipient, vecToTarget );
			if ( flDot > flBestDot )
			{
				pBestTarget = pTarget;
				flBestDot = flDot;
			}
		}
		pTarget = gEntList.FindEntityByName( pTarget, THROW_TARGET_NAME );
	}

	if ( pBestTarget )
	{
		Vector vecThrowTarget = pBestTarget->GetAbsOrigin();
		me->DropWeapon( m_hItem, true, &vecThrowTarget );
	}
	else
	{
		// just throw in our eye direction
		me->DropWeapon( m_hItem, true );
	}

	m_hItem->OnDropped( me, NULL );

	m_hItem = NULL;
}

//-----------------------------------------------------------------------------------------------------------------
// Umbrella action for attracting and then giving an item to the players. Controls legs
SurvivorAttractAndGiveItem::SurvivorAttractAndGiveItem()
{
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorAction *SurvivorAttractAndGiveItem::InitialContainedAction( SurvivorBot *me )
{
	return new SurvivorAttractForItemGive;
}


//----------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorAttractAndGiveItem::OnStart( SurvivorBot *me, SurvivorAction *priorAction )
{
	// stop
	me->GetIntentionInterface()->PushLegsStack( new SurvivorLegsWait );

	return Continue();
}


//-----------------------------------------------------------------------------------------------------------------
void SurvivorAttractAndGiveItem::OnEnd( SurvivorBot *me, SurvivorAction *nextAction )
{
	// return legs to their original behavior and delete wait
	me->GetIntentionInterface()->PopLegsStack();
}


//-----------------------------------------------------------------------------------------------------------------
SurvivorActionResult SurvivorAttractAndGiveItem::Update( SurvivorBot *me, float interval )
{
	// If our child actions ever complete, we're done
	if ( !GetActiveChildAction() )
		return Done( "Child actions completed" );

	return Continue();
}
