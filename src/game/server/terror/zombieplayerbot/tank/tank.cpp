// Tank.cpp
// The Tank boss infected
// Author: Michael Booth, May 2008

#include "cbase.h"
#include "namedpoints.h"
#include "func_break.h"
#include "nav_mesh.h"
#include "team.h"

#include "director.h"
#include "checkpoint.h"
#include "nextbot.h"
#include "tank.h"
#include "tankbehavior/tankbehavior.h"

#include "terror/terrorfunctorutils.h"
#include "in_buttons.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ZombieSpawnHeight;
extern ZombieClassType g_ZombieClass;


LINK_ENTITY_TO_CLASS( tank, Tank );
PRECACHE_REGISTER( tank );

BEGIN_DATADESC( Tank )
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( Tank, DT_Tank )
END_SEND_TABLE()


//-----------------------------------------------------------------------------------------------------
Tank::Tank( void )
{
	m_intention = new TankIntention( this );
	m_locomotor = new TankLocomotion( this );
	m_body = new PlayerBody( this );
	m_vision = new ZombieBotVision( this );

	m_iDamageTypesTaken = 0;
	m_bTankKillMsg = false;
}


//-----------------------------------------------------------------------------------------------------
Tank::~Tank()
{
	if ( m_locomotor )
	{
		delete m_locomotor;
		m_locomotor = NULL;
	}

	if ( m_body )
	{
		delete m_body;
		m_body = NULL;
	}

	if ( m_intention )
	{
		delete m_intention;
		m_intention = NULL;
	}

	if ( m_vision )
	{
		delete m_vision;
		m_vision = NULL;
	}
}


//-----------------------------------------------------------------------------------------------------
/**
 * Allocate a Tank class and bind it to the edict
 */
CBasePlayer *Tank::AllocatePlayerEntity( edict_t *edict, const char *playerName )
{
	CBasePlayer::s_PlayerEdict = edict;
	return static_cast< CBasePlayer * >( CreateEntityByName( "tank" ) );
}


//-----------------------------------------------------------------------------------------------------
void Tank::Spawn( void )
{
	g_ZombieClass = ZOMBIE_TANK;
	
	BaseClass::Spawn();

	GetBodyInterface()->SetArousal( IBody::NEUTRAL );
}


//-----------------------------------------------------------------------------------------------------
void Tank::Precache( void )
{
	VPROF_BUDGET( "Tank::Precache", "ZOMBIE" );

	// extend
	BaseClass::Precache();

	// If our classname is "player", we've already started spawning in once.  Precaching is moot now.
	if ( FClassnameIs( this, "player" ) )
	{
		return;
	}

	PrecacheScriptSound( "HulkZombie.Breathe" );
	PrecacheScriptSound( "HulkZombie.Growl" );
	PrecacheScriptSound( "HulkZombie.Yell" );
	PrecacheScriptSound( "HulkZombie.Attack" );
//	PrecacheScriptSound( "HulkZombie.Attack.Fast" );
	PrecacheScriptSound( "HulkZombie.Punch" );
	PrecacheScriptSound( "HulkZombie.PunchIncap" );
	PrecacheScriptSound( "HulkZombie.Die" );
	PrecacheScriptSound( "HulkZombie.StartLedgeClimb" );
}


//--------------------------------------------------------------------------------------------------------
void Tank::Event_Killed( const CTakeDamageInfo &info )
{
	TheDirector->ResetTankTakeover();

	if ( !m_bTankKillMsg )
	{
		// Gate so this is only sent once per tank (seems possible it could be sent twice due to tank suicide code).
		IGameEvent * newEvent = gameeventmanager->CreateEvent( "tank_killed" );
		if ( newEvent )
		{
			CTerrorPlayer *pAttacker = ToTerrorPlayer( info.GetAttacker() );

			newEvent->SetInt( "userid", GetUserID() );
			newEvent->SetInt( "attacker", pAttacker ? pAttacker->GetUserID() : 0 );
			newEvent->SetBool( "solo", m_attackerList.Count() == 1 );

			bool bL4D1SurvivorSoloKill = false;

			// see if it was l4d1 survivors only
			FOR_EACH_VEC( m_attackerList, i )
			{
				CBasePlayer *pPlayer = UTIL_PlayerByUserId( m_attackerList[i] );
				if ( !pPlayer )
					continue;

				int iTeam = pPlayer->GetTeamNumber();

				if ( iTeam == TEAM_SURVIVOR )
				{
					bL4D1SurvivorSoloKill = false;
					break;
				}
				else if ( iTeam == TEAM_L4D1_SURVIVOR )
				{
					bL4D1SurvivorSoloKill = true;	
				}
			}

			newEvent->SetBool( "l4d1_only", bL4D1SurvivorSoloKill );

			bool bMeleeOnly = false;
			if ( m_iDamageTypesTaken > 0 )
			{
				// If we took some kind of damage from players, check to see what types.
				// Mask out damage types that come from melee weapons.
				unsigned int nMask = (unsigned int) DMG_SLASH | DMG_CLUB | DMG_DISMEMBER | DMG_MELEE | DMG_CHAINSAW | DMG_DO_NOT_INTERRUPT | DMG_HEADSHOT | DMG_POISON;
				m_iDamageTypesTaken &= ~nMask;
				bMeleeOnly = pAttacker ? m_iDamageTypesTaken==0 : false; // Any damage types remaining are non-melee.
			}
			newEvent->SetBool( "melee_only", bMeleeOnly );
			gameeventmanager->FireEvent( newEvent );
			m_iDamageTypesTaken = 0;
			m_bTankKillMsg = true;
		}
	}

	BaseClass::Event_Killed( info );
}


//-------------------------------------------------------------------------------------------------------
int	Tank::OnTakeDamage_Alive( const CTakeDamageInfo &info )
{
	int healthPrev = GetHealth();
	int ret = BaseClass::OnTakeDamage_Alive( info );
	int damage = healthPrev - GetHealth();
	CTerrorPlayer *player = ToTerrorPlayer( info.GetAttacker() );
	if ( player )
	{	
		// 47250: Tank takes physics damage from cars he hits
		// and credits himself for the damage. This prevents him
		// from beating the survivors in the stats display screen.
		if ( !IsIncapacitated() && player != this )
		{
			player->IncrementDamageToTank( damage );
		}

		// Add to the list of attackers
		if ( m_attackerList.Find( player->GetUserID() ) < 0 )
		{
			m_attackerList.AddToTail( player->GetUserID() );
		}

		if ( player->IsOnASurvivorTeam() )
		{
			// Accumulate the damage types caused by the Survivors so far.
			const unsigned int nDamageType = info.GetDamageType();
			m_iDamageTypesTaken |= nDamageType;
		}
	}

	return ret;
}


//-----------------------------------------------------------------------------------------------------
bool Tank::IsAbleToBreak( const CBaseEntity *object ) const
{
	// Tanks can break anything that can take damage
	if ( object && object->m_takedamage == DAMAGE_YES )
		return true;

	// Tanks can "break" anything that moves with physics, so we can slug cars around
	if ( object && object->GetMoveType() == MOVETYPE_VPHYSICS )
		return true;

	return false;
}

//-----------------------------------------------------------------------------------------------------
void Tank::EnterStasis( void )
{
	return Named::Tank_EnterStasis.Invoke( [&]() -> void
	{
 	m_takedamage = DAMAGE_NO;
	SetStasis( true );
	}, this );
}

//-----------------------------------------------------------------------------------------------------
void Tank::LeaveStasis( void )
{
	return Named::Tank_LeaveStasis.Invoke( [&]() -> void
	{
 	m_takedamage = DAMAGE_YES;

	// We MUST check if we're in stasis before trying to leave it, 
	// otherwise horrible things could happen.
	if ( IsInStasis() )
	{
		SetStasis( false );
	}
	}, this );
}
