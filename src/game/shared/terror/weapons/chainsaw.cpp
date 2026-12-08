//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "weapons/chainsaw.h"
#include "terrorshared.h"
#include "soundenvelope.h"
#include "particle_parse.h"
#include "animation.h"

#include "debugoverlay_shared.h"
#include "rumble_shared.h"

#if defined( CLIENT_DLL )
#include "clientterrorplayer.h"
#include "c_rumble.h"
#else
#include "nextbotmanager.h"
#include "terrorplayer.h"
#include "abilities/tongueserver.h"
#include "director_challenge.h"
#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

extern ConVar TongueBulletRadius;// For chopping tongues with melee weapons

IMPLEMENT_NETWORKCLASS_ALIASED( Chainsaw, DT_WeaponChainsaw )

BEGIN_NETWORK_TABLE( CChainsaw, DT_WeaponChainsaw )
#ifdef GAME_DLL
SendPropInt( SENDINFO( m_iState ) ),
SendPropBool( SENDINFO( m_bHitting ) ),
SendPropArray3( SENDINFO_ARRAY3( m_PoseParameterTargets ), SendPropFloat( SENDINFO_ARRAY( m_PoseParameterTargets ) ) )
#else
RecvPropInt( RECVINFO( m_iState ) ),
RecvPropBool( RECVINFO( m_bHitting ) ),
RecvPropArray3( RECVINFO_ARRAY( m_PoseParameterTargets ), RecvPropFloat( RECVINFO( m_PoseParameterTargets[0] ) ) ),
#endif
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CChainsaw )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_chainsaw, CChainsaw );
PRECACHE_WEAPON_REGISTER( weapon_chainsaw );

acttable_t CChainsaw::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_CHAINSAW,					false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_CHAINSAW,			false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_CHAINSAW,			false },
	{ ACT_WALK,								ACT_WALK_CHAINSAW,					false },
	{ ACT_RUN,								ACT_RUN_CHAINSAW,					false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_CHAINSAW,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_CHAINSAW,			false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_CHAINSAW,			false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CHAINSAW,					false },
	{ ACT_WALK_CALM,						ACT_WALK_CHAINSAW,					false },
	{ ACT_RUN_CALM,							ACT_RUN_CHAINSAW,					false },
	{ ACT_JUMP,								ACT_JUMP_CHAINSAW,					false },
};

IMPLEMENT_ACTTABLE( CChainsaw );

#ifndef CLIENT_DLL
BEGIN_DATADESC( CChainsaw )
END_DATADESC()
#endif

extern ConVar melee_show_swing;

#ifdef GAME_DLL
ConVar chainsaw_attract_distance( "chainsaw_attract_distance", "500.0", FCVAR_CHEAT );
ConVar chainsaw_attack_cone( "chainsaw_attack_cone", "30.0", FCVAR_CHEAT );
ConVar chainsaw_attack_force( "chainsaw_attack_force", "400.0", FCVAR_CHEAT );
ConVar chainsaw_attack_distance( "chainsaw_attack_distance", "50.0", FCVAR_CHEAT );
ConVar chainsaw_hit_interval( "chainsaw_hit_interval", "0.1", FCVAR_CHEAT );
ConVar chainsaw_startup_fadeout_time( "chainsaw_startup_fadeout_time", "0.1", FCVAR_CHEAT );
ConVar chainsaw_damage( "chainsaw_damage", "100.0", FCVAR_CHEAT );
#endif

ConVar chainsaw_debug( "chainsaw_debug", "0", FCVAR_CHEAT | FCVAR_REPLICATED );

#ifdef CLIENT_DLL

static int s_nChainsawSmokeFP;
static int s_nChainsawSmokeTP;
static int s_nChainsawBloodFP;
static int s_nChainsawBloodTP;

PRECACHE_REGISTER_BEGIN( GLOBAL, CChainsaw )
PRECACHE_INDEX( PARTICLE_SYSTEM, "blood_chainsaw_constant_fp", s_nChainsawBloodFP );
PRECACHE_INDEX( PARTICLE_SYSTEM, "blood_chainsaw_constant_tp", s_nChainsawBloodTP );
PRECACHE_INDEX( PARTICLE_SYSTEM, "weapon_chainsaw_smoke_fp", s_nChainsawSmokeFP );
PRECACHE_INDEX( PARTICLE_SYSTEM, "weapon_chainsaw_smoke_tp", s_nChainsawSmokeTP );
PRECACHE_REGISTER_END()

#endif


//--------------------------------------------------------------------------------------------------------
CChainsaw::CChainsaw()
{
	m_bDeployed = false;
	m_iState = INACTIVE;
	m_bHitting = false;

	m_fAmmoUseAccumulator = 0.0f;
	m_fHitIntervalAccumulator = 0.0f;

	m_bInitializedAudio = false;
	m_pStartSound = NULL;
	m_pIdleSound = NULL;
	m_pAttackSound = NULL;
	m_pDieSound = NULL;
	m_pViewModel = NULL;

	m_CurrentPitch = 100;
	m_PitchDownTimer.Invalidate();

	m_fNextGoreSound = 0.0f;

	for ( int i = 0; i < PP_MAX; i++) 
	{
		m_PoseParameters[i] = 0.0f;
		m_PoseParameterTargets.Set(i, 0.0f);
		m_PoseParameterIndices[i] = -1;
	}

#ifdef CLIENT_DLL
	m_SplatterTimer.Invalidate();
#endif

#if defined( GAME_DLL )
	m_SpeakChainsawLineTimer.Invalidate();
#endif

}

CChainsaw::~CChainsaw()
{
	if ( m_pStartSound )	CSoundEnvelopeController::GetController().SoundDestroy( m_pStartSound );
	if ( m_pAttackSound )	CSoundEnvelopeController::GetController().SoundDestroy( m_pAttackSound );
	if ( m_pDieSound )		CSoundEnvelopeController::GetController().SoundDestroy( m_pDieSound );

	m_pStartSound = NULL;
	m_pAttackSound = NULL;
	m_pDieSound = NULL;

#ifdef CLIENT_DLL
	if ( m_SmokeParticleEffect_FP.IsValid() )
	{
		m_SmokeParticleEffect_FP->StopEmission();
		m_SmokeParticleEffect_FP->SetRemoveFlag();
		m_SmokeParticleEffect_FP = NULL;
	}
	if ( m_SmokeParticleEffect_TP.IsValid() )
	{
		m_SmokeParticleEffect_TP->StopEmission();
		m_SmokeParticleEffect_TP->SetRemoveFlag();
		m_SmokeParticleEffect_TP = NULL;
	}
	if ( m_BloodParticleEffect_FP.IsValid() )
	{
		m_BloodParticleEffect_FP->StopEmission();
		m_BloodParticleEffect_FP->SetRemoveFlag();
		m_BloodParticleEffect_FP = NULL;
	}
	if ( m_BloodParticleEffect_TP.IsValid() )
	{
		m_BloodParticleEffect_TP->StopEmission();
		m_BloodParticleEffect_TP->SetRemoveFlag();
		m_BloodParticleEffect_TP = NULL;
	}
#endif
}


void CChainsaw::StartSound( CSoundPatch **ppSound, const char *pName )
{
	if ( m_pPlayer == NULL )
		return;

	if ( *ppSound != NULL )
	{
		StopSound( ppSound );
	}

	//Msg("[%2.2f] Starting %s\n", gpGlobals->curtime, pName );

	CPASAttenuationFilter filter( m_pPlayer );
	*ppSound = CSoundEnvelopeController::GetController().SoundCreate( filter, entindex(), pName );
	CSoundEnvelopeController::GetController().Play( *ppSound, 1.0f, 100.0f );
}

void CChainsaw::StopSound( CSoundPatch **ppSound, float fFadeOut )
{
	if ( *ppSound == NULL )
		return;


	if ( fFadeOut > 0.0f )
	{
		//Msg("[%2.2f] Stopping %s in %2.2f\n", gpGlobals->curtime, CSoundEnvelopeController::GetController().SoundGetName( *ppSound ), fFadeOut );
		CSoundEnvelopeController::GetController().SoundFadeOut( *ppSound, fFadeOut, true );
	}
	else
	{
		//Msg("[%2.2f] Stopping %s now\n", gpGlobals->curtime, CSoundEnvelopeController::GetController().SoundGetName( *ppSound ), fFadeOut );
		CSoundEnvelopeController::GetController().SoundDestroy( *ppSound );
	}

	*ppSound = NULL;
}

//--------------------------------------------------------------------------------------------------------
void CChainsaw::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "Chainsaw.Start" );
	PrecacheScriptSound( "Chainsaw.FullThrottle" );
	PrecacheScriptSound( "Chainsaw.Stop" );
	PrecacheScriptSound( "Chainsaw.Die" );
	PrecacheScriptSound( "Chainsaw.Gore" );
}


//--------------------------------------------------------------------------------------------------------
void CChainsaw::Spawn( void )
{
	BaseClass::Spawn();
}


//--------------------------------------------------------------------------------------------------------
bool CChainsaw::Deploy( void )
{
	UpdateOwnerAndViewmodel();

	if ( m_pPlayer != NULL )
	{
		if ( m_iClip1 > 0 )
		{
			m_fAmmoUseAccumulator = 0.0f;

			SetPoseParameterTarget( PP_IDLE, 1.0f );
			SetPoseParameterTarget( PP_ATTACK, 0.0f );

			m_pPlayer->DoAnimationEvent( PLAYERANIMEVENT_CHAINSAW_STARTUP );

			StartSound( &m_pStartSound, "Chainsaw.Start" );
			m_iState = STARTUP;

			m_bDeployed = true;

#ifdef GAME_DLL
			m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_START, 0, RUMBLE_FLAG_RESTART );
			if ( Q_stricmp( TheDirector->GetGameMode(), "chainsaws" ) != 0 )
			{
				m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_IDLE, 0, RUMBLE_FLAG_LOOP );
			}
#endif // GAME_DLL
		}
		else
		{
			SetPoseParameterTarget( PP_IDLE, 0.0f );
			SetPoseParameterTarget( PP_ATTACK, 0.0f );

			m_iState = INACTIVE; 
		}
	}

	return BaseClass::Deploy();
}

void CChainsaw::UpdateOwnerAndViewmodel()
{
	m_pPlayer = GetPlayerOwner();
	m_pViewModel = NULL;

	if ( m_pPlayer )
	{
		m_pViewModel = m_pPlayer->GetViewModel( m_nViewModelIndex );
	}

	if ( m_pViewModel )
	{
		CStudioHdr *pStudioHdr = m_pViewModel->GetModelPtr();

		if ( m_PoseParameterIndices[PP_IDLE] == -1 )
			m_PoseParameterIndices[PP_IDLE] = m_pViewModel->LookupPoseParameter( pStudioHdr, "engine_on" );

		if ( m_PoseParameterIndices[PP_ATTACK] == -1 )
			m_PoseParameterIndices[PP_ATTACK] = m_pViewModel->LookupPoseParameter( pStudioHdr, "attack" );
	}
}

//--------------------------------------------------------------------------------------------------------
bool CChainsaw::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	if ( m_pPlayer != NULL )
	{
		//SendWeaponAnim( ACT_VM_CANCEL );
		// @TODO: DoAnimationEvent?

		SetPoseParameterTarget( PP_IDLE, 0.0f );
		SetPoseParameterTarget( PP_ATTACK, 0.0f );

		if ( m_iState != INACTIVE )
		{
			StopSound( &m_pStartSound );
			StopSound( &m_pIdleSound );
			StopSound( &m_pAttackSound );

			// Play the die sound as long as we're not just starting up
			if ( m_iState != STARTUP)
			{
				StartSound( &m_pDieSound, "Chainsaw.Stop" );
			}

#ifdef GAME_DLL
			m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_START, 0, RUMBLE_FLAG_STOP );
			m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_IDLE, 0, RUMBLE_FLAG_STOP );
			m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_ACTIVE, 0, RUMBLE_FLAG_STOP );
#endif // GAME_DLL
			m_iState = INACTIVE;
		}

		m_bHitting = false;
		m_bDeployed = false;


#ifdef CLIENT_DLL
		UpdateParticles();
#endif
	}

	return BaseClass::Holster( pSwitchingTo );
}

//--------------------------------------------------------------------------------------------------------
void CChainsaw::Drop( const Vector &vecVelocity )
{
	if ( m_pPlayer != NULL )
	{
		// Turn off all sound effects when dropped
		StopSound( &m_pStartSound );
		StopSound( &m_pIdleSound );
		StopSound( &m_pAttackSound );
		StopSound( &m_pDieSound );

#ifdef GAME_DLL
		m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_IDLE, 0, RUMBLE_FLAG_STOP );
		m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_ACTIVE, 0, RUMBLE_FLAG_STOP );
#endif // GAME_DLL
	}

	BaseClass::Drop( vecVelocity );
}

//--------------------------------------------------------------------------------------------------------
void CChainsaw::PrimaryAttack( void )
{
	if ( !IsWeaponVisible() )
		return;

	if ( m_iState == INACTIVE )
		return;

	UpdateOwnerAndViewmodel();

	if ( m_pPlayer == NULL )
		return;

#ifdef GAME_DLL

	if ( m_iState == IDLE )
	{
		StopSound( &m_pIdleSound );
		StopSound( &m_pAttackSound );
		StartSound( &m_pAttackSound, "Chainsaw.FullThrottle" );

		SetPoseParameterTarget( PP_ATTACK, 1.0f );

		//SendWeaponAnim( ACT_VM_PRIMARYATTACK );

		m_fHitIntervalAccumulator = 0.0f;

		m_iState = ACTIVE;

		m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_IDLE, 0, RUMBLE_FLAG_STOP );
		m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_ACTIVE, 0, RUMBLE_FLAG_LOOP );

		// start a timer to say a line about attacking
		m_SpeakChainsawLineTimer.Start( 2.0 );
	}

#endif
}

//--------------------------------------------------------------------------------------------------------
void CChainsaw::SecondaryAttack( void )
{
	if ( m_pPlayer == NULL )
		return;

#ifdef GAME_DLL
	if ( IsAttackActive() )
	{
		StopAttack();
	}
#endif

	if ( m_pPlayer && m_pPlayer->IsReadyToShove() )
	{
		SendWeaponAnim( ACT_VM_SECONDARYATTACK );
	}

	BaseClass::SecondaryAttack();
}


#ifdef GAME_DLL
void CChainsaw::StopAttack()
{
	if ( m_pPlayer == NULL )
		return;

	StopSound( &m_pAttackSound );
	StartSound( &m_pIdleSound, "Chainsaw.Idle" );
	StartSound( &m_pDieSound, "Chainsaw.Stop" );

	SetPoseParameterTarget( PP_ATTACK, 0.0f );

	m_iState = IDLE;
	m_bHitting = false;

	if ( Q_stricmp( TheDirector->GetGameMode(), "chainsaws" ) != 0 )
	{
		m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_IDLE, 0, RUMBLE_FLAG_LOOP );
	}
	m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_ACTIVE, 0, RUMBLE_FLAG_STOP );

	m_SpeakChainsawLineTimer.Invalidate();

}
#endif

//--------------------------------------------------------------------------------------------------
bool CChainsaw::CanExtendHelpingHand( void ) const
{
	return BaseClass::CanExtendHelpingHand();
}


//--------------------------------------------------------------------------------------------------------
/**
* Called when no buttons are pressed
*/
void CChainsaw::WeaponIdle( void )
{
#ifdef GAME_DLL
	if ( IsAttackActive() )
	{
		StopAttack();
	}
#endif
}

//--------------------------------------------------------------------------------------------------------
/**
* Called each frame by the player PostThink
*/
void CChainsaw::ItemPostFrame( void )
{
#ifdef GAME_DLL
	if ( m_pPlayer != NULL )
	{
		if ( m_iClip1 == 0 )
		{
			m_pPlayer->DropWeapon( this, true );
			m_pPlayer->GiveNamedItem( "weapon_pistol" );
		
			m_pPlayer->SwitchToNextBestWeapon( NULL );

			SUB_StartFadeOut( 2.0f, false );
		}

		if ( chainsaw_debug.GetInt() == 1 )
		{
			DebugChainsaw( true );
		}

		UpdatePoseParameters();

		// Every second pulse a new zombie attract when idle or active
		if ( m_iState == IDLE || m_iState == ACTIVE )
		{
			if ( m_AttractInfectedTimer.IsElapsed() )
			{
				TheNextBots().RushVictim( m_pPlayer, chainsaw_attract_distance.GetFloat() );
				m_AttractInfectedTimer.Start( 1.0f );
			}
		}

		switch ( m_iState )
		{
			case STARTUP:
			{
				// When we finish this animation, move on to the 
				CAnimationLayer *pLayer = m_pViewModel->GetAnimOverlay( VIEWMODEL_FIRE_LAYER );
				if ( pLayer->GetCycle() > 0.95f )
				{
					StartSound( &m_pIdleSound, "Chainsaw.Idle" );
					TheNextBots().RushVictim( m_pPlayer, chainsaw_attract_distance.GetFloat() );
					m_iState = IDLE;
				}
				m_bHitting = false;
				break;
			}

			case ACTIVE:
			{
				// If we haven't chopped anything in a little bit, pitch back up to "full speed"
				if ( m_PitchDownTimer.IsElapsed() )
				{
					m_CurrentPitch = 100;
					CSoundEnvelopeController::GetController().SoundChangePitch( m_pAttackSound, m_CurrentPitch, 0.5f );

					m_bHitting = false;
				}

				// Update ammo count
				if ( !TheDirector->GetChallengeMode()->InfiniteFuel() )
				{
					m_fAmmoUseAccumulator += gpGlobals->frametime;
					while ( m_fAmmoUseAccumulator > 1.0f )
					{
						m_fAmmoUseAccumulator -= 1.0f;
						m_iClip1--;
					}
				}

				// If we're out of ammo, it's the same as no longer attacking
				if ( m_iClip1 == 0 )
				{
					StopSound( &m_pIdleSound );
					StopSound( &m_pAttackSound );
					StartSound( &m_pDieSound, "Chainsaw.Die" );

					SetPoseParameterTarget( PP_IDLE, 0.0f );
					SetPoseParameterTarget( PP_ATTACK, 0.0f );

					//SendWeaponAnim( ACT_VM_REV2IDLE );

					m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_IDLE, 0, RUMBLE_FLAG_STOP );
					m_pPlayer->RumbleEffect( RUMBLE_L4D_CHAINSAW_ACTIVE, 0, RUMBLE_FLAG_STOP );

					m_iState = INACTIVE;
					break;
				}

				// Do the actual damage impulses
				m_fHitIntervalAccumulator += gpGlobals->frametime;
				while ( m_fHitIntervalAccumulator > chainsaw_hit_interval.GetFloat() )
				{
					m_fHitIntervalAccumulator -= chainsaw_hit_interval.GetFloat();

					// Only do damage impulses if we're actually deployed
					if ( m_bDeployed )
					{
						Vector forward = GetSwingForward();
						QAngle attackAngles;
						VectorAngles( forward, attackAngles );

						// Pick a random impulse in front of us
						float fHalfCone = chainsaw_attack_cone.GetFloat() / 2.0f;
						attackAngles[YAW] += RandomFloat( -fHalfCone, fHalfCone );

						Vector attackVector;
						AngleVectors( attackAngles, &attackVector );

						CTraceFilterSimpleListNoGhosts traceFilter( COLLISION_GROUP_NONE );
						traceFilter.AddEntityToIgnore( m_pPlayer );

						FOR_EACH_TERROR_PLAYER( pPlayer )
						{
							if ( pPlayer->IsIncapacitated() )
							{
								traceFilter.AddEntityToIgnore( pPlayer );
							}
						}

						int mask = MASK_SOLID|CONTENTS_DEBRIS|CONTENTS_HITBOX;

						Vector start = m_pPlayer->EyePosition();
						Vector end = start + ( attackVector * chainsaw_attack_distance.GetFloat() );

						float hullSize = 4.0f;
						Vector mins( -hullSize, -hullSize, -hullSize );
						Vector maxs(  hullSize,  hullSize,  hullSize );

						trace_t trace;
						UTIL_TraceHull( start, end, mins, maxs, mask, &traceFilter, &trace );

						if ( melee_show_swing.GetBool() )
						{
							Color c = ( trace.DidHit() ) ? Color( 255, 0, 0 ) : Color( 255, 255, 0 );
							NDebugOverlay::SweptBox( start, end, mins, maxs, vec3_angle, c.r(), c.g(), c.b(), 255, 3.0f );
						}

						if ( trace.DidHit() )
						{
							CBaseEntity *pVictim = trace.m_pEnt;
							if ( pVictim )
							{
								Vector vecAttackPosition = m_pPlayer->Weapon_ShootPosition();
								CTakeDamageInfo damageInfo( this, m_pPlayer, this, vec3_origin, vecAttackPosition, chainsaw_damage.GetFloat(), DMG_CHAINSAW );

								damageInfo.SetDamageForce( attackVector * chainsaw_attack_force.GetFloat() );

								ClearMultiDamage();
								pVictim->DispatchTraceAttack( damageInfo, attackVector, &trace ); 
								ApplyMultiDamage();

								if ( ( m_CurrentPitch == 100 ) && !trace.DidHitWorld() )
								{
									SendWeaponAnim( ACT_VM_SWINGHIT );
								}

								m_CurrentPitch -= 10;
								m_CurrentPitch = MAX( m_CurrentPitch, 50 );

								CSoundEnvelopeController::GetController().SoundChangePitch( m_pAttackSound, m_CurrentPitch, 0.2f );
								m_PitchDownTimer.Start( 0.4f );

								if ( pVictim->MyCombatCharacterPointer() )
								{
									if ( gpGlobals->curtime > m_fNextGoreSound )
									{
										pVictim->EmitSound( "Chainsaw.Gore" );
										m_fNextGoreSound = gpGlobals->curtime + RandomFloat( 0.5f, 1.5f );
									}

									m_pPlayer->QueueScreenBloodSplatter( 2, 0, CTerrorPlayer::MELEE_SLASH_SPLATTER );
									m_bHitting = true;
								}
							}
						}

						ClipTraceToTongue tongueTest( start, end );
						ForEachTerrorPlayer( tongueTest );
						if ( ( tongueTest.m_tongue ) && ( tongueTest.m_flTongueDist < TongueBulletRadius.GetFloat() ) )
						{
							tongueTest.m_tongue->OnTongueShot( m_pPlayer, 100.0f, tongueTest.m_tonguePos, end - start );
						}
					}
				}

				if ( m_SpeakChainsawLineTimer.HasStarted() && m_SpeakChainsawLineTimer.IsElapsed() && m_pPlayer )
				{
					m_pPlayer->SpeakIfAllowed( "ChainsawUsed", SPEECH_PRIORITY_NORMAL );
				}

				break;
			}
		}

		// If we've hit with the chainsaw, add a small pulse
		if ( m_bHitting )
		{
			m_pPlayer->RumbleEffect( RUMBLE_L4D_STINGER_MEDIUM, 0, RUMBLE_FLAG_RESTART );
		}
	}
#endif

	BaseClass::ItemPostFrame();
}

//--------------------------------------------------------------------------------------------------------
Activity CChainsaw::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
			return ACT_MELEE_SWEEP_CHAINSAW;

	default:
		return ACT_SHOOT_W2E_AXE;
	}
}

//--------------------------------------------------------------------------------------------------------

int CChainsaw::GetLayerForViewmodelActivity( Activity vmActivity ) const
{
	if ( ( vmActivity == ACT_VM_HITLEFT ) || ( vmActivity == ACT_VM_SWINGHIT ) )
	{
		return VIEWMODEL_FIDGET_LAYER;
	}

	return VIEWMODEL_FIRE_LAYER;
}

//--------------------------------------------------------------------------------------------------------
bool CChainsaw::CanFidget( void )
{
	return BaseClass::CanFidget();
}


void CChainsaw::UpdatePoseParameters()
{
	if ( m_pPlayer == NULL )
		return;

	const float InterpPPSpeed[PP_MAX] = 
	{
		1.0f, 8.0f
	};

	// Update our pose parameters
	for ( int i = 0; i < PP_MAX ; i++ )
	{
		if ( m_PoseParameterTargets[i] != m_PoseParameters[i] )
		{
			if ( m_PoseParameterTargets[i] > m_PoseParameters[i] )
			{
				m_PoseParameters[i] = MIN( m_PoseParameterTargets[i], m_PoseParameters[i] + InterpPPSpeed[i] * gpGlobals->frametime );
			}
			else
			{
				m_PoseParameters[i] = MAX( m_PoseParameterTargets[i], m_PoseParameters[i] - InterpPPSpeed[i] * gpGlobals->frametime );
			}
		}

		if ( m_pViewModel )
		{
			m_pViewModel->SetPoseParameter( m_PoseParameterIndices[i], m_PoseParameters[i] );
		}
	}
}

int	CChainsaw::ObjectCaps( void )
{
	if ( m_iClip1 == 0)
	{
		return BaseClass::ObjectCaps() & ~FCAP_IMPULSE_USE;
	}
	else
	{
		return BaseClass::ObjectCaps();
	}
}


#ifdef CLIENT_DLL

bool CChainsaw::Simulate( void )
{
	if ( chainsaw_debug.GetInt() == 1 )
	{
		if ( m_pPlayer )
		{
			DebugChainsaw( false );
		}
	}

	UpdateSplatter();
	UpdatePoseParameters();
	UpdateParticles();
	return BaseClass::Simulate();
}

void CChainsaw::UpdateSplatter()
{
	if ( m_pPlayer == NULL || UTIL_IsLowViolence() )
		return;

	if ( m_bHitting && m_SplatterTimer.IsElapsed() )
	{
		trace_t result;
		CTraceFilterNoNPCsOrPlayer filter( NULL, COLLISION_GROUP_NONE );

		Vector randomWay;
		AngleVectors( RandomAngle( 0, 360.0f ), &randomWay );

		UTIL_TraceLine( m_pPlayer->WorldSpaceCenter(), m_pPlayer->WorldSpaceCenter() + 150.0f * randomWay, MASK_SOLID, &filter, &result );
		if ( result.DidHit() )
		{
			UTIL_BloodDecalTrace( &result, BLOOD_COLOR_RED );
		}

		//NDebugOverlay::Line( m_pPlayer->WorldSpaceCenter(), m_pPlayer->WorldSpaceCenter() + 150.0f * randomWay, 255, result.DidHit() ? 0 : 255, 0, false, 10.0f );

		m_SplatterTimer.Start( 0.1f );
	}
}

void CChainsaw::UpdateParticles()
{
	UpdateOwnerAndViewmodel();

	if ( m_pPlayer == NULL )
	{
		// If we don't have a player make sure we turn off the first-person effects
		if ( m_SmokeParticleEffect_FP && m_SmokeParticleEffect_FP->IsEmitting() )
			m_SmokeParticleEffect_FP->SetDormant( true );
		if ( m_BloodParticleEffect_FP && m_BloodParticleEffect_FP->IsEmitting() )
			m_BloodParticleEffect_FP->SetDormant( true );

		return;
	}

	// If we don't have the particle effects yet, create them
	if ( m_pViewModel )
	{
		if ( m_SmokeParticleEffect_FP() == NULL )
		{
			m_SmokeParticleEffect_FP = m_pViewModel->ParticleProp()->CreatePrecached( s_nChainsawSmokeFP, PATTACH_POINT_FOLLOW, m_pViewModel->LookupAttachment( "attach_smoke" ) );
			m_SmokeParticleEffect_FP->SetDormant( true );
		}
		if ( m_BloodParticleEffect_FP() == NULL )
		{
			m_BloodParticleEffect_FP = m_pViewModel->ParticleProp()->CreatePrecached( s_nChainsawBloodFP, PATTACH_POINT_FOLLOW, m_pViewModel->LookupAttachment( "attach_blood" ) );
			m_BloodParticleEffect_FP->SetDormant( true );
		}
	}

	if ( m_SmokeParticleEffect_TP() == NULL )
	{
		m_SmokeParticleEffect_TP = ParticleProp()->CreatePrecached( s_nChainsawSmokeTP, PATTACH_POINT_FOLLOW, LookupAttachment( "attach_smoke" ) );
		m_SmokeParticleEffect_TP->SetDormant( true );
	}
	if ( m_BloodParticleEffect_TP() == NULL )
	{
		m_BloodParticleEffect_TP = ParticleProp()->CreatePrecached( s_nChainsawBloodTP, PATTACH_POINT_FOLLOW, LookupAttachment( "attach_blood" ) );
		m_BloodParticleEffect_TP->SetDormant( true );
	}

	bool bActive = ( m_pPlayer->GetActiveWeapon() == this ) && ( m_iState != INACTIVE );
	bool bFirstPerson = false;
	bool bThirdPerson = false;

	FOR_EACH_VALID_SPLITSCREEN_PLAYER( nSlot )
	{
		if ( m_pPlayer->GetPlayerRenderMode( nSlot ) == PLAYER_RENDER_FIRSTPERSON ) 
			bFirstPerson = true;

		if ( m_pPlayer->GetPlayerRenderMode( nSlot ) == PLAYER_RENDER_THIRDPERSON ) 
			bThirdPerson = true;
	}

	if ( bThirdPerson )
	{
		if ( bActive && !m_SmokeParticleEffect_TP->IsEmitting() )
			m_SmokeParticleEffect_TP->SetDormant( false );
		else if ( !bActive && m_SmokeParticleEffect_TP->IsEmitting() )
			m_SmokeParticleEffect_TP->SetDormant( true );

		if ( bActive && m_bHitting && !m_BloodParticleEffect_TP->IsEmitting() && !UTIL_IsLowViolence() )
			m_BloodParticleEffect_TP->SetDormant( false );
		else if ( ( !bActive || !m_bHitting ) && m_BloodParticleEffect_TP->IsEmitting() )
			m_BloodParticleEffect_TP->SetDormant( true );
	}
	else
	{
		// Ensure that all third-person effects are stopped
		if ( m_SmokeParticleEffect_TP )
			m_SmokeParticleEffect_TP->SetDormant( true );
		if ( m_BloodParticleEffect_TP )
			m_BloodParticleEffect_TP->SetDormant( true );
	}

	if ( bFirstPerson )
	{
		if ( m_SmokeParticleEffect_FP )
		{
			if ( bActive && !m_SmokeParticleEffect_FP->IsEmitting() )
				m_SmokeParticleEffect_FP->SetDormant( false );
			else if ( !bActive && m_SmokeParticleEffect_FP->IsEmitting() )
				m_SmokeParticleEffect_FP->SetDormant( true );
		}

		if ( m_BloodParticleEffect_FP )
		{
			if ( bActive && m_bHitting && !m_BloodParticleEffect_FP->IsEmitting() && !UTIL_IsLowViolence() )
				m_BloodParticleEffect_FP->SetDormant( false );
			else if ( ( !bActive || !m_bHitting ) && m_BloodParticleEffect_FP->IsEmitting() )
				m_BloodParticleEffect_FP->SetDormant( true );
		}
	}
	else
	{
		// Ensure that all first-person effects are stopped
		if ( m_SmokeParticleEffect_FP )
			m_SmokeParticleEffect_FP->SetDormant( true );
		if ( m_BloodParticleEffect_FP )
			m_BloodParticleEffect_FP->SetDormant( true );
	}
}

void CChainsaw::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	if ( m_SmokeParticleEffect_FP() == pParticleEffect )
		m_SmokeParticleEffect_FP = NULL;

	if ( m_SmokeParticleEffect_TP() == pParticleEffect )
		m_SmokeParticleEffect_TP = NULL;

	if ( m_BloodParticleEffect_FP() == pParticleEffect )
		m_BloodParticleEffect_FP = NULL;

	if ( m_BloodParticleEffect_TP() == pParticleEffect )
		m_BloodParticleEffect_TP = NULL;
}

#endif

//--------------------------------------------------------------------------------------------------------
void CChainsaw::DebugChainsaw( bool bServer)
{
	int iLine = bServer ? 5 : 20;

#ifdef GAME_DLL

	engine->Con_NPrintf( iLine++, "-------------- SERVER (%d)frame %d --------------", entindex(), gpGlobals->framecount );
	switch ( m_iState )
	{
		case INACTIVE:	engine->Con_NPrintf( iLine++, "State: %s", "INACTIVE" ); break;
		case STARTUP:	engine->Con_NPrintf( iLine++, "State: %s", "STARTUP" ); break;
		case IDLE:		engine->Con_NPrintf( iLine++, "State: %s", "IDLE" ); break;
		case ACTIVE:	engine->Con_NPrintf( iLine++, "State: %s", "ACTIVE" ); break;
	}

	if ( m_pPlayer )
		engine->Con_NPrintf( iLine++, "Owner: %s (%d)", m_pPlayer->GetDebugName(), m_pPlayer->entindex() );
	else
		engine->Con_NPrintf( iLine++, "Owner: NONE" );

	engine->Con_NPrintf( iLine++, "PP_IDLE: %2.2f\n", m_PoseParameters[PP_IDLE] );
	engine->Con_NPrintf( iLine++, "PP_ATTACK: %2.2f\n", m_PoseParameters[PP_ATTACK] );
	engine->Con_NPrintf( iLine++, "Deployed: %s", m_bDeployed ? "YES" : "NO" );
	engine->Con_NPrintf( iLine++, "Visible: %s", IsWeaponVisible() ? "YES" : "NO" );
	engine->Con_NPrintf( iLine++, "Hitting: %s", m_bHitting ? "YES" : "NO" );
	engine->Con_NPrintf( iLine++, "AmmoUseAccum: %2.2f", m_fAmmoUseAccumulator );
	engine->Con_NPrintf( iLine++, "HitIntervalAccum: %2.2f", m_fHitIntervalAccumulator );
	engine->Con_NPrintf( iLine++, "Pitch: %d%%", m_CurrentPitch );
	engine->Con_NPrintf( iLine++, "PitchDownTimer: %2.2f\n", m_PitchDownTimer.GetRemainingTime() );

	if ( m_pViewModel )
	{
		CStudioHdr *pStudioHdr = m_pViewModel->GetModelPtr();

		CAnimationLayer *pLayer = m_pViewModel->GetAnimOverlay( VIEWMODEL_FIRE_LAYER );
		int nSeq = pLayer->GetSequence();
		engine->Con_NPrintf( iLine++, "FIRE_LAYER: %s %c(c%2.2f, w%2.2f)", ::GetSequenceName( pStudioHdr, nSeq ), pLayer->GetCycle(), pLayer->GetWeight() );

		pLayer = m_pViewModel->GetAnimOverlay( VIEWMODEL_FIDGET_LAYER );
		nSeq = pLayer->GetSequence();
		engine->Con_NPrintf( iLine++, "FIDGET_LAYER: %s %c(c%2.2f, w%2.2f)", ::GetSequenceName( pStudioHdr, nSeq ), pLayer->GetCycle(), pLayer->GetWeight() );
	}

#else

	engine->Con_NPrintf( iLine++, "-------------- CLIENT (%d)frame %d --------------", entindex(), gpGlobals->framecount );
	switch ( m_iState )
	{
		case INACTIVE:	engine->Con_NPrintf( iLine++, "State: %s", "INACTIVE" ); break;
		case STARTUP:	engine->Con_NPrintf( iLine++, "State: %s", "STARTUP" ); break;
		case IDLE:		engine->Con_NPrintf( iLine++, "State: %s", "IDLE" ); break;
		case ACTIVE:	engine->Con_NPrintf( iLine++, "State: %s", "ACTIVE" ); break;
	}
	engine->Con_NPrintf( iLine++, "PP_IDLE: %2.2f\n", m_PoseParameters[PP_IDLE] );
	engine->Con_NPrintf( iLine++, "PP_ATTACK: %2.2f\n", m_PoseParameters[PP_ATTACK] );
	engine->Con_NPrintf( iLine++, "Hitting: %s", m_bHitting ? "YES" : "NO" );

	if ( m_pPlayer )
		engine->Con_NPrintf( iLine++, "Owner: %s (%d)", m_pPlayer->GetDebugName(), m_pPlayer->entindex() );
	else
		engine->Con_NPrintf( iLine++, "Owner: NONE" );

	if ( m_pViewModel )
	{
		CStudioHdr *pStudioHdr = m_pViewModel->GetModelPtr();

		CAnimationLayer *pLayer = m_pViewModel->GetAnimOverlay( VIEWMODEL_FIRE_LAYER );
		int nSeq = pLayer->GetSequence();
		if ( pLayer->GetWeight() > 0.0f )
		{
			engine->Con_NPrintf( iLine++, "FIRE_LAYER: %s (c%2.2f, w%2.2f)", ::GetSequenceName( pStudioHdr, nSeq ), pLayer->GetCycle(), pLayer->GetWeight() );
		}
		else
		{
			engine->Con_NPrintf( iLine++, "FIRE_LAYER: --" );
		}

		pLayer = m_pViewModel->GetAnimOverlay( VIEWMODEL_FIDGET_LAYER );
		nSeq = pLayer->GetSequence();
		if ( pLayer->GetWeight() > 0.0f )
		{
			engine->Con_NPrintf( iLine++, "FIDGET_LAYER: %s (c%2.2f, w%2.2f)", ::GetSequenceName( pStudioHdr, nSeq ), pLayer->GetCycle(), pLayer->GetWeight() );
		}
		else
		{
			engine->Con_NPrintf( iLine++, "FIDGET_LAYER: --" );

		}
	}

#endif
}