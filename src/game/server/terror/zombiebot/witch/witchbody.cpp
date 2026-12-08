// WitchBody.cpp
// Witch body implementation
// Copyright (c) 2008 Valve Corporation - All Rights Reserved

#include "cbase.h"

#include "witchbody.h"
#include "terrorplayer.h"
#include "nextbot/nextbot.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieVocalizeShotInterval;
extern ConVar ZombieVocalizeBurnMinInterval;
extern ConVar ZombieVocalizeBurnMaxInterval;

//--------------------------------------------------------------------------------------------------------
/**
 * Invoked when bot is injured
 */
void WitchBody::OnInjured( const CTakeDamageInfo &info )
{
	if ( !m_nextBot->m_lifeState == LIFE_ALIVE )
		return;

	// fire damage may catch us on fire
	if ( info.GetDamageType() & DMG_BURN )
	{
		if ( !m_nextBot->IsOnFire() )
		{
			m_nextBot->Ignite( 9999.0f, info.GetAttacker() );
			m_nextBot->EmitSound( "Zombie.IgniteScream" );
			m_vocalizeInjuryTimer.Start( RandomFloat( ZombieVocalizeBurnMinInterval.GetFloat(), ZombieVocalizeBurnMaxInterval.GetFloat() ) );
		}

		// vocalize taking the hit
		if(m_vocalizeInjuryTimer.IsElapsed())
		{
			m_vocalizeInjuryTimer.Start( RandomFloat( ZombieVocalizeBurnMinInterval.GetFloat(), ZombieVocalizeBurnMaxInterval.GetFloat() ) );
			m_nextBot->EmitSound( "WitchZombie.PainFire" );
		}

		const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( info.GetAttacker() );

		if ( attackingPlayer )
		{
			// Send a burning witch event
			IGameEvent *event = gameeventmanager->CreateEvent( "zombie_ignited" );
			if ( event )
			{
				event->SetInt( "userid", attackingPlayer->GetUserID() );
				event->SetInt( "entityid", m_nextBot->entindex() );
				event->SetString( "victimname", "Witch" );
				gameeventmanager->FireEvent( event );
			}
		}
	}
	else if ( info.GetDamageType() & DMG_BULLET )
	{
		m_nextBot->EmitSound( "Zombie.BulletImpact" );

		// vocalize taking the hit
		if(m_vocalizeInjuryTimer.IsElapsed())
		{
			m_vocalizeInjuryTimer.Start(ZombieVocalizeShotInterval.GetFloat());
			m_nextBot->EmitSound( "WitchZombie.Pain" );
		}
	}

	// update survivor
	CTerrorPlayer *pPlayer = ToTerrorPlayer( info.GetAttacker() );
	if ( pPlayer && pPlayer->IsOnASurvivorTeam() )
	{
		Music *pMusic = pPlayer->GetMusic();
		if( pMusic )
		{
			float damage = info.GetDamage();
			pMusic->m_doDamage += damage;
		}
	}

	// fire an event for sharpshooter award
	IGameEvent * event = gameeventmanager->CreateEvent( "infected_hurt" );
	if ( event )
	{
		CBaseEntity * attacker = info.GetAttacker();
		if ( attacker && attacker->IsPlayer() )
		{
			CBasePlayer *player = ToBasePlayer( attacker );
			event->SetInt("attacker", player->GetUserID() );
		}
		else
		{
			event->SetInt("attacker", 0 ); // hurt by "world"
		}

		if ( info.GetDamageType() & DMG_BLAST )
		{
			event->SetInt( "hitgroup", HITGROUP_GENERIC );
		}
		else
		{
			event->SetInt( "hitgroup", m_nextBot->GetLastHitGroup() );
		}

		event->SetInt("entityid", m_nextBot->entindex() );
		event->SetInt("amount", info.GetDamage() );
		event->SetInt("type", info.GetDamageType() );

		gameeventmanager->FireEvent( event );
	}
}