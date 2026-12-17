//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "cbase.h"
#include "c_cs_player.h"
#include "c_user_message_register.h"
#include "view.h"
#include "iclientvehicle.h"
#include "ivieweffects.h"
#include "input.h"
#include "ieffects.h"
#include "fx.h"
#include "c_basetempentity.h"
#include "hud_macros.h"	//hook_command
#include "engine/ivdebugoverlay.h"
#include "smoke_fog_overlay.h"
#include "bone_setup.h"
#include "in_buttons.h"
#include "r_efx.h"
#include "dlight.h"
#include "shake.h"
#include "cl_animevent.h"
#include "c_physicsprop.h"
#include "props_shared.h"
#include "obstacle_pushaway.h"
#include "death_pose.h"
#include "eventlist.h"
#include "cellcoord.h"

#include "effect_dispatch_data.h"	//for water ripple / splash effect
#include "c_te_effect_dispatch.h"	//ditto
#include "c_te_legacytempents.h"
#include "cs_gamerules.h"
#include "fx_cs_blood.h"
#include "c_cs_playerresource.h"
#include "c_team.h"

#include "history_resource.h"
#include "ragdoll_shared.h"
#include "collisionutils.h"
#include "debugoverlay_shared.h"
#include "datacache/imdlcache.h"

#include "toolframework/itoolframework.h"
#include "toolframework_client.h"

#include "sharedfunctorutils.h"

#include "weapons/meleeweaponinfo.h"

#include "vprof.h"

#if defined( CCSPlayer )
	#undef CCSPlayer
#endif

#include "materialsystem/imesh.h"		//for materials->findmaterial
#include "iviewrender.h"				//for view->

#include "iviewrender_beams.h"			// flashlight beam

// TERROR:
#include "terrorshared.h"
#include "c_entityflame.h"
#include "weapons/painpills.h"
#include "model_types.h"
#include "clientterrorplayer.h"
#include "c_func_elevator.h"
#include "addonmodel.h"
#include "shadowmaps_dx12.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"



#define DEFERRED_SHADOWS


void UTIL_ClipTraceToTransitioningPlayers( const Vector& vecAbsStart, const Vector& vecAbsEnd, unsigned int mask, ITraceFilter *filter, trace_t *tr );

C_EntityFlame *FireEffect( C_BaseAnimating *pTarget, C_BaseEntity *pServerFire, float *flScaleEnd, float *flTimeStart, float *flTimeEnd );


ConVar cl_left_hand_ik( "cl_left_hand_ik", "0", 0, "Attach player's left hand to rifle with IK." );

ConVar cl_ragdoll_physics_enable( "cl_ragdoll_physics_enable", "1", 0, "Enable/disable ragdoll physics." );
ConVar cl_ragdoll_limit( "cl_ragdoll_limit", "20", FCVAR_ARCHIVE, "Maximum number of ragdolls to show (-1 disables limit)" );
extern ConVar g_ragdoll_maxcount;
ConVar cl_ragdoll_force_multiplier("cl_ragdoll_force_multiplier", "8", FCVAR_CLIENTDLL, "Multiplies the damage force applied to new ragdolls");

ConVar bot_mimic( "bot_mimic", "0", FCVAR_CHEAT | FCVAR_REPLICATED );

#ifndef TERROR
ConVar cl_minmodels( "cl_minmodels", "0", 0, "Uses one player model for each team." );
ConVar cl_min_ct( "cl_min_ct", "1", 0, "Controls which CT model is used when cl_minmodels is set.", true, 1, true, 4 );
ConVar cl_min_t( "cl_min_t", "1", 0, "Controls which Terrorist model is used when cl_minmodels is set.", true, 1, true, 4 );
#endif

const float CycleLatchTolerance = 0.15;	// amount we can diverge from the server's cycle before we're corrected

ConVar cl_player_shadow_dist( "cl_player_shadow_dist", "1000" );

ConVar cl_clientMenuScaleFactor("cl_clientmenuscalefactor","0.05", FCVAR_CLIENTDLL, "Multiplier to the mouse's units to get the client menu's units.");
ConVar cl_clientMenuDistanceCap("cl_clientmenudistancecap","10", FCVAR_CLIENTDLL, "Furthest the client menu will think the mouse has gone.");

ConVar cl_cycle_latch_tolerance("cl_cycle_latch_tolerance", "0.125", FCVAR_CLIENTDLL, "How close an incoming Cycle reminder can be for us to ignore the input and trust the value we have.");

ConVar cl_addon_fade_min( "cl_addon_fade_min", "800" );
ConVar cl_addon_fade_max( "cl_addon_fade_max", "1000" );

extern ConVar mp_playerid_delay;
extern ConVar mp_playerid_hold;

ConVar ZombieBoomerGibs( "z_boomer_gibs", "0", FCVAR_CHEAT );

static ConVar cl_fp_self_shadow( "cl_fp_self_shadow", "1", FCVAR_ARCHIVE,
	"Cast the first-person player's body and held weapon onto the world." );

int C_ShadowWeapon::DrawModel( int flags, const RenderableInstance_t &instance )
{
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player || ( !player->ShouldDrawLocalPlayer() &&
		!( ( flags & STUDIO_SHADOWDEPTHTEXTURE ) && ShadowMapsDX12_InFeatureDepthView() ) ) )
		return 0;

	return BaseClass::DrawModel( flags, instance );
}

// -------------------------------------------------------------------------------- //
// Player animation event. Sent to the client when a player fires, jumps, reloads, etc..
// -------------------------------------------------------------------------------- //

class C_TEPlayerAnimEvent : public C_BaseTempEntity
{
public:
	DECLARE_CLASS( C_TEPlayerAnimEvent, C_BaseTempEntity );
	DECLARE_CLIENTCLASS();

	virtual void PostDataUpdate( DataUpdateType_t updateType )
	{
		// Create the effect.
		C_CSPlayer *pPlayer = ToCSPlayer( m_hPlayer.Get() );
		if ( pPlayer && !pPlayer->IsDormant() )
		{
			static ConVarRef cl_predict( "cl_predict" );
			if ( C_BasePlayer::IsLocalPlayer( pPlayer ) && cl_predict.GetBool() )
			{
				switch ( m_iEvent.Get() )
				{
				// these events are only created on the server, so we always need them
				case PLAYERANIMEVENT_HEAL_SELF_START:
				case PLAYERANIMEVENT_HEAL_FRIEND_START:
				case PLAYERANIMEVENT_HEAL_INCAPACITATED_START:
				case PLAYERANIMEVENT_HEAL_END:
				case PLAYERANIMEVENT_REVIVE_START:
				case PLAYERANIMEVENT_REVIVE_CANCEL:
				case PLAYERANIMEVENT_REVIVE_END:
				//case PLAYERANIMEVENT_FLINCH:
				case PLAYERANIMEVENT_PICKUP_ITEM:
				case PLAYERANIMEVENT_REVIVE_FROM_DEATH:
					break;
				default:
					return;
				}
			}

			pPlayer->DoAnimationEvent( (PlayerAnimEvent_t)m_iEvent.Get(), m_nData );
		}	
	}

public:
	CNetworkHandle( CBasePlayer, m_hPlayer );
	CNetworkVar( int, m_iEvent );
	CNetworkVar( int, m_nData );
};

IMPLEMENT_CLIENTCLASS_EVENT( C_TEPlayerAnimEvent, DT_TEPlayerAnimEvent, CTEPlayerAnimEvent );

BEGIN_RECV_TABLE_NOBASE( C_TEPlayerAnimEvent, DT_TEPlayerAnimEvent )
	RecvPropEHandle( RECVINFO( m_hPlayer ) ),
	RecvPropInt( RECVINFO( m_iEvent ) ),
	RecvPropInt( RECVINFO( m_nData ) )
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_CSPlayer )
#ifdef CS_SHIELD_ENABLED
	DEFINE_PRED_FIELD( m_bShieldDrawn, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
#endif
	DEFINE_PRED_FIELD_TOL( m_flStamina, FIELD_FLOAT, FTYPEDESC_INSENDTABLE, 0.1f ),
	DEFINE_PRED_FIELD( m_flCycle, FIELD_FLOAT, /*FTYPEDESC_OVERRIDE | */ FTYPEDESC_PRIVATE | FTYPEDESC_NOERRORCHECK ), // NOTE, c_baseanimating doesn't have this, so OVERRIDE not necessary
	DEFINE_PRED_FIELD( m_flPlaybackRate, FIELD_FLOAT, FTYPEDESC_OVERRIDE | FTYPEDESC_PRIVATE | FTYPEDESC_NOERRORCHECK ),
	DEFINE_PRED_FIELD( m_iShotsFired, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_iDirection, FIELD_INTEGER, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_duckUntilOnGround, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()

// ----------------------------------------------------------------------------- //
// Client ragdoll entity.
// ----------------------------------------------------------------------------- //
class C_CSRagdoll : public C_BaseAnimatingOverlay
{
public:
	DECLARE_CLASS( C_CSRagdoll, C_BaseAnimatingOverlay );
	DECLARE_CLIENTCLASS();
	
	C_CSRagdoll();
	~C_CSRagdoll();

	// Inherited from IClientUnknown
public:
	virtual IClientModelRenderable*	GetClientModelRenderable();

	virtual void OnDataChanged( DataUpdateType_t type );

	IRagdoll* GetIRagdoll() const;
	bool IsInitialized() { return m_bInitialized; }

#ifdef TERROR
	ShadowType_t ShadowCastType( void ) 
	{
		return SHADOWS_NONE;
	}

	int DrawModel( int flags, const RenderableInstance_t &instance )
	{
		// TERROR: TODO: flashlight casts a shadow in the default pose unless we force it to not draw here.
		return 0;
	}
#endif

private:
	
	C_CSRagdoll( const C_CSRagdoll & ) {}

	void CreateLowViolenceRagdoll( void );
	void CreateCSRagdoll( void );

	C_BaseAnimating *CreateGib( RagdollType ragdollType, const char *modelName, const Vector &addedVel );
	C_BaseAnimating *CreateGib( RagdollType ragdollType, int modelIndex, const Vector &addedVel );

private:

	EHANDLE	m_hPlayer;
	CNetworkVector( m_vecRagdollVelocity );
	CNetworkVector( m_vecRagdollOrigin );
	CNetworkVar(int, m_iDeathPose );
	CNetworkVar(int, m_iDeathFrame );
	CNetworkVar( bool, m_bOnFire );	// TERROR
	CNetworkVar( bool, m_bInterpOrigin ); // TERROR: don't interp origin if we fall (we'll bounce)
	CNetworkVar( RagdollType, m_ragdollType );
	CNetworkVar( ZombieClassType, m_zombieClass );
	CNetworkVar( SurvivorCharacterType, m_survivorCharacter );
	float m_flRagdollSinkStart;
	int m_realModelIndex;	// model index ignoring cl_minmodels
	int m_minModelIndex;	// model index obeying cl_minmodels
	bool m_bInitialized;

	CHandle< C_BaseAnimating > m_hRagdollEntity;
};


void RecvProxy_Force( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	Vector *newForce = ((Vector*)pData->m_Value.m_Vector);
	*newForce *= cl_ragdoll_force_multiplier.GetFloat();

	RecvProxy_VectorToVector( pData, pStruct, pOut );
}

IMPLEMENT_CLIENTCLASS_DT_NOBASE( C_CSRagdoll, DT_CSRagdoll, CCSRagdoll )
	RecvPropVector( RECVINFO_NAME( m_vecNetworkOrigin, m_vecOrigin ) ),
	RecvPropVector( RECVINFO(m_vecRagdollOrigin) ),
	RecvPropEHandle( RECVINFO( m_hPlayer ) ),
	RecvPropInt( RECVINFO( m_nModelIndex ) ),
	RecvPropInt( RECVINFO(m_nForceBone) ),
	RecvPropVector( RECVINFO(m_vecForce), 0, RecvProxy_Force ),
	RecvPropVector( RECVINFO( m_vecRagdollVelocity ) ),
	RecvPropInt( RECVINFO(m_iDeathPose) ),
	RecvPropInt( RECVINFO(m_iDeathFrame) ),
	RecvPropInt(RECVINFO(m_iTeamNum)),
	RecvPropInt( RECVINFO(m_bClientSideAnimation)),
	RecvPropBool( RECVINFO(m_bOnFire) ),	// TERROR
	RecvPropBool( RECVINFO(m_bInterpOrigin) ),	// TERROR
	RecvPropInt( RECVINFO(m_ragdollType) ),	// TERROR
	RecvPropInt( RECVINFO(m_zombieClass) ),	// TERROR
	RecvPropInt( RECVINFO(m_survivorCharacter) ),	// TERROR
END_RECV_TABLE()


C_CSRagdoll::C_CSRagdoll()
{
	m_bInitialized = false;
	m_ragdollType = RAGDOLL_GENERIC;
}

C_CSRagdoll::~C_CSRagdoll()
{
	PhysCleanupFrictionSounds( this );
}

//-----------------------------------------------------------------------------
// Should we participate in the model fast path?
//-----------------------------------------------------------------------------
IClientModelRenderable*	C_CSRagdoll::GetClientModelRenderable()
{
	// TERROR: TODO: flashlight casts a shadow in the default pose if we let this draw through the fast path.
	return NULL;
}

void C_CSPlayer::GetRagdollInitBoneArrays( matrix3x4a_t *pDeltaBones0, matrix3x4a_t *pDeltaBones1, matrix3x4a_t *pCurrentBones, float boneDt )
{
	// otherwise use the death pose to set up the ragdoll
	if ( IsLocalPlayer( this ) )
	{
		BaseClass::GetRagdollInitBoneArrays( pDeltaBones0, pDeltaBones1, pCurrentBones, boneDt );
		return;
	}

	C_TerrorPlayer *pTerror = ToTerrorPlayer(this);
	if ( pTerror->IsA( ZOMBIE_TANK ) || pTerror->IsA( ZOMBIE_HUNTER ) )
	{
		BaseClass::GetRagdollInitBoneArrays( pDeltaBones0, pDeltaBones1, pCurrentBones, boneDt );
		return;
	}

	ForceSetupBonesAtTime( pDeltaBones0, gpGlobals->curtime - boneDt );
	GetRagdollCurSequenceWithDeathPose( this, pDeltaBones1, gpGlobals->curtime, m_iDeathPose, m_iDeathFrame );
	SetupBones( pCurrentBones, MAXSTUDIOBONES, BONE_USED_BY_ANYTHING, gpGlobals->curtime );
}


/* TODO: need this for base ragdolls?
void C_CSRagdoll::ImpactTrace( trace_t *pTrace, int iDamageType, char *pCustomImpactName )
{
	IPhysicsObject *pPhysicsObject = VPhysicsGetObject();

	if( !pPhysicsObject )
		return;

	Vector dir = pTrace->endpos - pTrace->startpos;

	if ( iDamageType == DMG_BLAST )
	{
		dir *= 4000;  // adjust impact strenght
				
		// apply force at object mass center
		pPhysicsObject->ApplyForceCenter( dir );
	}
	else
	{
		Vector hitpos;  
	
		VectorMA( pTrace->startpos, pTrace->fraction, dir, hitpos );
		VectorNormalize( dir );

		dir *= 4000;  // adjust impact strenght

		// apply force where we hit it
		pPhysicsObject->ApplyForceOffset( dir, hitpos );	

		// Blood spray!
		FX_CS_BloodSpray( hitpos, dir, 10 );
	}

	m_pRagdoll->ResetRagdollSleepAfterTime();
}
*/


void C_CSRagdoll::CreateLowViolenceRagdoll( void )
{
	m_realModelIndex = GetModelIndex();

	// Just play a death animation.
	// Find a death anim to play.
	int iMinDeathAnim = 9999, iMaxDeathAnim = -9999;
	for ( int iAnim=1; iAnim < 100; iAnim++ )
	{
		char str[512];
		Q_snprintf( str, sizeof( str ), "death%d", iAnim );
		if ( LookupSequence( str ) == -1 )
			break;
		
		iMinDeathAnim = MIN( iMinDeathAnim, iAnim );
		iMaxDeathAnim = MAX( iMaxDeathAnim, iAnim );
	}

	if ( iMinDeathAnim == 9999 )
	{
		CreateCSRagdoll();
	}
	else
	{
		int iDeathAnim = RandomInt( iMinDeathAnim, iMaxDeathAnim );
		char str[512];
		Q_snprintf( str, sizeof( str ), "death%d", iDeathAnim );

		SetSequence( LookupSequence( str ) );
		ForceClientSideAnimationOn();

		SetNetworkOrigin( m_vecRagdollOrigin );
		SetAbsOrigin( m_vecRagdollOrigin );
		SetAbsVelocity( m_vecRagdollVelocity );

		C_CSPlayer *pPlayer = ToCSPlayer( m_hPlayer.Get() );
		if ( pPlayer && !pPlayer->IsDormant() )
		{
			// move my current model instance to the ragdoll's so decals are preserved.
			SetModelIndex( pPlayer->GetModelIndex() );
			pPlayer->SnatchModelInstance( this );

			SetAbsAngles( pPlayer->GetRenderAngles() );
			SetNetworkAngles( pPlayer->GetRenderAngles() );
		}

		Interp_Reset( GetVarMapping() );
	}
}


void C_CSRagdoll::CreateCSRagdoll()
{
	// First, initialize all our data. If we have the player's entity on our client,
	// then we can make ourselves start out exactly where the player is.
	C_TerrorPlayer *pPlayer = ToTerrorPlayer( m_hPlayer.Get() );

	if ( pPlayer && !pPlayer->IsDormant() )
	{
		if ( C_BasePlayer::IsLocalPlayer( this ) && m_zombieClass == ZOMBIE_BOOMER )
		{
			m_bInitialized = true; // no local ragdoll for boomer right now - occasional vphysics crashes
		}

		if ( !m_bInitialized )
		{
			pPlayer->SetDeathPose( m_iDeathPose, m_iDeathFrame );

			C_BaseAnimating *pRagdoll = pPlayer->C_BaseAnimating::BecomeRagdollOnClient( m_ragdollType );
			m_hRagdollEntity = pRagdoll;

			C_ClientRagdoll *pClientRagdoll = dynamic_cast< C_ClientRagdoll * >( pRagdoll );
			if ( pClientRagdoll )
			{
				pClientRagdoll->m_burnPercent = pPlayer->GetBurnPercent();
				pClientRagdoll->m_bbqPercent = pPlayer->GetBBQPercent();
				pClientRagdoll->SetRenderAlpha( 255 );	// cancel any fading out
			}

			pPlayer->OnRagdollCreated( pClientRagdoll );

			// Light us on fire if our player was burning
			Assert( !pRagdoll || !pRagdoll->GetEffectEntity() );
			if ( m_bOnFire && pRagdoll )
			{
				pRagdoll->SetEffectEntity( FireEffect( pRagdoll, NULL, NULL, NULL, NULL ) );
			}
			CopySequenceTransitions(pPlayer);

			if ( ZombieBoomerGibs.GetBool() )
			{
				const model_t *model = modelinfo->GetModel( m_nModelIndex );
				if ( model )
				{
					const char *modelName = modelinfo->GetModelName( model );
					if ( modelName && V_stristr( modelName, "boomer" ) )
					{
						// We'll make a bunch of chunks, and attach particle systems to them
						C_BaseAnimating *ragdollBit = NULL;

						CreateGib( RAGDOLL_GIB, "models/infected/limbs/exploded_boomer_head.mdl", Vector( 0, 0, 100 ) );

						ragdollBit = CreateGib( RAGDOLL_GIB, "models/infected/limbs/exploded_boomer_rarm.mdl",
							Vector( RandomInt( -100, 100 ), RandomInt( -100, 100 ), RandomInt( 25, 75 ) ) );
	 					DispatchParticleEffect( "boomer_chunk_smoke", PATTACH_ABSORIGIN_FOLLOW, ragdollBit );

						ragdollBit = CreateGib( RAGDOLL_GIB, "models/infected/limbs/exploded_boomer_steak1.mdl",
							Vector( RandomInt( -100, 100 ), RandomInt( -100, 100 ), RandomInt( 25, 75 ) ) );
 						DispatchParticleEffect( "boomer_chunk_smoke", PATTACH_ABSORIGIN_FOLLOW, ragdollBit );

						ragdollBit = CreateGib( RAGDOLL_GIB, "models/infected/limbs/exploded_boomer_steak2.mdl",
							Vector( RandomInt( -100, 100 ), RandomInt( -100, 100 ), RandomInt( 25, 75 ) ) );
 						DispatchParticleEffect( "boomer_chunk_smoke", PATTACH_ABSORIGIN_FOLLOW, ragdollBit );

						ragdollBit = CreateGib( RAGDOLL_GIB, "models/infected/limbs/exploded_boomer_steak3.mdl",
							Vector( RandomInt( -100, 100 ), RandomInt( -100, 100 ), RandomInt( 25, 75 ) ) );
 						DispatchParticleEffect( "boomer_chunk_smoke", PATTACH_ABSORIGIN_FOLLOW, ragdollBit );

						// And one for the main body
						DispatchParticleEffect( "boomer_leg_smoke", PATTACH_ABSORIGIN_FOLLOW, pRagdoll );
					}
				}
			}
		}
		SetRenderFX( kRenderFxNone );
		SetRenderMode( kRenderNone );
		SetRenderColor( 0, 0, 0 );
		SetRenderAlpha( 0 );
		m_bInitialized = true;
		return;
	}
	else
	{
		if ( !m_bInitialized )
		{
			CreateGib( m_ragdollType, GetModelIndex(), vec3_origin );
		}
		SetRenderFX( kRenderFxNone );
		SetRenderMode( kRenderNone );
		SetRenderColor( 0, 0, 0 );
		SetRenderAlpha( 0 );
		m_bInitialized = true;
		return;
	}
}


//--------------------------------------------------------------------------------------------------------
extern int FindBone( CStudioHdr *hdr, const char *boneName );


//--------------------------------------------------------------------------------------------------------
C_BaseAnimating *C_CSRagdoll::CreateGib( RagdollType ragdollType, const char *modelName, const Vector &addedVel )
{
	int modelIndex = modelinfo->GetModelIndex( modelName );
	return CreateGib( ragdollType, modelIndex, addedVel );
}


//--------------------------------------------------------------------------------------------------------
C_BaseAnimating *C_CSRagdoll::CreateGib( RagdollType ragdollType, int modelIndex, const Vector &addedVel )
{
	C_BaseAnimating *subRagdoll = CreateRagdollCopy( ragdollType );
	if ( !subRagdoll )
		return NULL;

	const float boneDt = 0.1f;
	matrix3x4a_t boneDelta0[MAXSTUDIOBONES];
	matrix3x4a_t boneDelta1[MAXSTUDIOBONES];
	matrix3x4a_t currentBones[MAXSTUDIOBONES];
	GetRagdollInitBoneArrays( boneDelta0, boneDelta1, currentBones, boneDt );

	subRagdoll->SetModelByIndex( modelIndex );

	// Re-organize bone arrays...
	CStudioHdr *subHdr = subRagdoll->GetModelPtr();
	CStudioHdr *mainHdr = GetModelPtr();
	int numSubBones = subHdr->numbones();
	matrix3x4_t subBoneDelta0[MAXSTUDIOBONES];
	matrix3x4_t subBoneDelta1[MAXSTUDIOBONES];
	matrix3x4_t subCurrentBones[MAXSTUDIOBONES];
	memset( subBoneDelta0, 0, sizeof( subBoneDelta0 ) );
	memset( subBoneDelta1, 0, sizeof( subBoneDelta1 ) );
	memset( subCurrentBones, 0, sizeof( subCurrentBones ) );
	for ( int subBoneIndex=0; subBoneIndex<numSubBones; ++subBoneIndex )
	{
		const mstudiobone_t *subBone = subHdr->pBone( subBoneIndex );
		int mainBoneIndex = FindBone( mainHdr, subBone->pszName() );
		if ( mainBoneIndex >= 0 )
		{
			subBoneDelta0[subBoneIndex] = boneDelta0[mainBoneIndex];
			subBoneDelta1[subBoneIndex] = boneDelta1[mainBoneIndex];
			subCurrentBones[subBoneIndex] = currentBones[mainBoneIndex];
		}
	}

	// Now push the root bone away by pulling it's old and new positions.  This will increase
	// the force that bone gets initially.
	Vector forceDir = addedVel;
	forceDir.NormalizeInPlace();
	Vector pos;
	MatrixPosition( subBoneDelta0[0], pos );
	pos -= (forceDir * 500);
	PositionMatrix( pos, subBoneDelta0[0] );

	MatrixPosition( subBoneDelta0[1], pos );
	pos -= (forceDir * 50);
	PositionMatrix( pos, subBoneDelta0[1] );

	m_vecForce = addedVel;
	m_nForceBone = 0;

	subRagdoll->InitAsClientRagdoll( subBoneDelta0, subBoneDelta1, subCurrentBones, boneDt );

	// Light us on fire if our player was burning
	if ( m_bOnFire )
	{
		float scaleEnd[NUM_HITBOX_FIRES];
		float scaleTimeStart[NUM_HITBOX_FIRES];
		float scaleTimeEnd[NUM_HITBOX_FIRES];

		for ( int i = 0; i < NUM_HITBOX_FIRES; i++ )
		{
			scaleEnd[i] = 0.2f;
			scaleTimeStart[i] = 1.0f;
			scaleTimeEnd[i] = 2.0f;
		}
		subRagdoll->SetEffectEntity( FireEffect( subRagdoll, NULL, scaleEnd, scaleTimeStart, scaleTimeEnd ) );
	}

	return subRagdoll;
}


ConVar ragdoll_velocity_multiplier("ragdoll_velocity_multiplier", "0", FCVAR_CHEAT | FCVAR_CLIENTDLL, "Acceleration to last living velocity given to new ragdolls");
void C_CSRagdoll::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	if ( type == DATA_UPDATE_CREATED )
	{
		if ( g_RagdollLVManager.IsLowViolence() )
		{
			CreateLowViolenceRagdoll();
		}
		else
		{
			CreateCSRagdoll();
		}
	}
	else 
	{
		if ( !cl_ragdoll_physics_enable.GetInt() )
		{
			// Don't let it set us back to a ragdoll with data from the server.
			m_bClientSideRagdoll = false;
		}
	}
}

IRagdoll* C_CSRagdoll::GetIRagdoll() const
{
	C_BaseAnimating *ragdollEntity = m_hRagdollEntity.Get();
	if ( ragdollEntity )
	{
		return ragdollEntity->m_pRagdoll;
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: Called when the player toggles nightvision
// Input  : *pData - the int value of the nightvision state
//			*pStruct - the player
//			*pOut - 
//-----------------------------------------------------------------------------
void RecvProxy_NightVision( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_CSPlayer *pPlayerData = (C_CSPlayer *) pStruct;

	bool bNightVisionOn = ( pData->m_Value.m_Int > 0 );
	
	if ( pPlayerData->m_bNightVisionOn != bNightVisionOn )
	{
		if ( bNightVisionOn )
			 pPlayerData->m_flNightVisionAlpha = 1;
	}

	pPlayerData->m_bNightVisionOn = bNightVisionOn;
}

void RecvProxy_FlashTime( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_CSPlayer *pPlayerData = (C_CSPlayer *) pStruct;

	if( !C_BasePlayer::IsLocalPlayer( pPlayerData ) )
		return;
	
	if ( (pPlayerData->m_flFlashDuration != pData->m_Value.m_Float) && pData->m_Value.m_Float > 0 )
	{
		pPlayerData->m_flFlashAlpha = 1;
	}

	pPlayerData->m_flFlashDuration = pData->m_Value.m_Float;
	pPlayerData->m_flFlashBangTime = gpGlobals->curtime + pPlayerData->m_flFlashDuration;
}

void RecvProxy_HasDefuser( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_CSPlayer *pPlayerData = (C_CSPlayer *)pStruct;

	if (pPlayerData == NULL)
	{
		return;
	}

	bool drawIcon = false;

	if (pData->m_Value.m_Int == 0)
	{
		pPlayerData->RemoveDefuser();
	}
	else
	{
		if (pPlayerData->HasDefuser() == false)
		{
			drawIcon = true;
		}
		pPlayerData->GiveDefuser();
	}

	if ( C_BasePlayer::IsLocalPlayer(pPlayerData) && drawIcon)
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( pPlayerData );
		// add to pickup history
		CHudHistoryResource *pHudHR = GET_HUDELEMENT( CHudHistoryResource );

		if ( pHudHR )
		{
			pHudHR->AddToHistory(HISTSLOT_ITEM, "defuser");
		}
	}
}

void C_CSPlayer::RecvProxy_CycleLatch( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	// This receive proxy looks to see if the server's value is close enough to what we think it should
	// be.  We've been running the same code; this is an error correction for changes we didn't simulate
	// while they were out of PVS.
	C_CSPlayer *pPlayer = (C_CSPlayer *)pStruct;
	if( C_BasePlayer::IsLocalPlayer( pPlayer ) )
		return; // Don't need to fixup ourselves.  

	float incomingCycle = (float)(pData->m_Value.m_Int) / 16; // Came in as 4 bit fixed point
	float currentCycle = pPlayer->GetCycle();
	bool closeEnough = fabs(currentCycle - incomingCycle) < CycleLatchTolerance;
	if( fabs(currentCycle - incomingCycle) > (1 - CycleLatchTolerance) )
	{
		closeEnough = true;// Handle wrapping around 1->0
	}

	if( !closeEnough )
	{
		// Server disagrees too greatly.  Correct our value.
		if ( pPlayer && pPlayer->GetTeam() )
		{
			DevMsg( 2, "%s %s(%d): Cycle latch wants to correct %.2f in to %.2f.\n",
				pPlayer->GetTeam()->Get_Name(), pPlayer->GetPlayerName(), pPlayer->entindex(), currentCycle, incomingCycle );
		}
		pPlayer->SetServerIntendedCycle( incomingCycle );
	}
}

void __MsgFunc_ReloadEffect( bf_read &msg )
{
	int iPlayer = msg.ReadShort();
	C_CSPlayer *pPlayer = ToCSPlayer( C_BaseEntity::Instance( iPlayer ) );
	if ( pPlayer )
		pPlayer->PlayReloadEffect( (Activity)msg.ReadShort() );
	
}
USER_MESSAGE_REGISTER( ReloadEffect );

void C_CSPlayer::OnBecomeLocalPlayer( void )
{
	view->SetScreenOverlayMaterial( NULL );
	SetNetworkOrigin( m_highPrecisionNetworkOrigin );
//	Warning( "Restoring RecvProxy_LocalOrigin: %f %f %f\n", m_highPrecisionNetworkOrigin.x, m_highPrecisionNetworkOrigin.y, m_highPrecisionNetworkOrigin.z );
}

void C_CSPlayer::RecvProxy_LocalOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	((float*)pOut)[0] = pData->m_Value.m_Vector[0];
	((float*)pOut)[1] = pData->m_Value.m_Vector[1];

	C_CSPlayer *player = (C_CSPlayer *) pStruct;
	player->m_highPrecisionNetworkOrigin[0] = pData->m_Value.m_Vector[0];
	player->m_highPrecisionNetworkOrigin[1] = pData->m_Value.m_Vector[1];
}

void C_CSPlayer::RecvProxy_LocalOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	*((float*)pOut) = pData->m_Value.m_Float;

	C_CSPlayer *player = (C_CSPlayer *) pStruct;
	player->m_highPrecisionNetworkOrigin[2] = pData->m_Value.m_Float;
}

BEGIN_RECV_TABLE_NOBASE( C_CSPlayer, DT_CSLocalPlayerExclusive )
	RecvPropFloat( RECVINFO(m_flStamina) ),
	RecvPropInt( RECVINFO( m_iDirection ) ),
	RecvPropInt( RECVINFO( m_iShotsFired ) ),
	RecvPropFloat( RECVINFO( m_flVelocityModifier ) ),
	RecvPropBool( RECVINFO( m_duckUntilOnGround ) ),

	RecvPropVectorXY( RECVINFO_NAME( m_vecNetworkOrigin, m_vecOrigin ), 0, C_CSPlayer::RecvProxy_LocalOriginXY ),
	RecvPropFloat( RECVINFO_NAME( m_vecNetworkOrigin[2], m_vecOrigin[2] ), 0, C_CSPlayer::RecvProxy_LocalOriginZ ),

	RecvPropFloat		( RECVINFO(m_vecViewOffset[0]) ),
	RecvPropFloat		( RECVINFO(m_vecViewOffset[1]) ),
	RecvPropFloat		( RECVINFO(m_vecViewOffset[2]) ),

END_RECV_TABLE()


void C_CSPlayer::RecvProxy_NonLocalOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	((float*)pOut)[0] = pData->m_Value.m_Vector[0];
	((float*)pOut)[1] = pData->m_Value.m_Vector[1];
}

void C_CSPlayer::RecvProxy_NonLocalOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	*((float*)pOut) = pData->m_Value.m_Float;
}

void C_CSPlayer::RecvProxy_NonLocalCellOriginXY( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_CSPlayer *player = (C_CSPlayer *) pStruct;

	player->m_vecCellOrigin.x = pData->m_Value.m_Vector[0];
	player->m_vecCellOrigin.y = pData->m_Value.m_Vector[1];

	register int const cellwidth = player->m_cellwidth; // Load it into a register
	((float*)pOut)[0] = CoordFromCell( cellwidth, player->m_cellX, pData->m_Value.m_Vector[0] );
	((float*)pOut)[1] = CoordFromCell( cellwidth, player->m_cellY, pData->m_Value.m_Vector[1] );
}

void C_CSPlayer::RecvProxy_NonLocalCellOriginZ( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_CSPlayer *player = (C_CSPlayer *) pStruct;

	player->m_vecCellOrigin.z = pData->m_Value.m_Float;

	register int const cellwidth = player->m_cellwidth; // Load it into a register
	*((float*)pOut) = CoordFromCell( cellwidth, player->m_cellZ, pData->m_Value.m_Float );
}

BEGIN_RECV_TABLE_NOBASE( C_CSPlayer, DT_CSNonLocalPlayerExclusive )
	RecvPropVectorXY( RECVINFO_NAME( m_vecNetworkOrigin, m_vecOrigin ), 0, C_CSPlayer::RecvProxy_NonLocalCellOriginXY ),
	RecvPropFloat( RECVINFO_NAME( m_vecNetworkOrigin[2], m_vecOrigin[2] ), 0, C_CSPlayer::RecvProxy_NonLocalCellOriginZ ),

	RecvPropFloat		( RECVINFO(m_vecViewOffset[0]) ),
	RecvPropFloat		( RECVINFO(m_vecViewOffset[1]) ),
	RecvPropFloat		( RECVINFO(m_vecViewOffset[2]) ),

END_RECV_TABLE()


IMPLEMENT_CLIENTCLASS_DT( C_CSPlayer, DT_CSPlayer, CCSPlayer )
	RecvPropDataTable( "cslocaldata", 0, 0, &REFERENCE_RECV_TABLE(DT_CSLocalPlayerExclusive) ),
	RecvPropDataTable( "csnonlocaldata", 0, 0, &REFERENCE_RECV_TABLE(DT_CSNonLocalPlayerExclusive) ),
	RecvPropInt( RECVINFO( m_iAddonBits ) ),
	RecvPropArray3( RECVINFO_ARRAY(m_AddonModelWeaponIDs), RecvPropInt( RECVINFO(m_AddonModelWeaponIDs[0]))),	// High bit indicates slot holds a melee weapon index
	RecvPropInt( RECVINFO( m_iThrowGrenadeCounter ) ),
	RecvPropInt( RECVINFO( m_iPlayerState ) ),
	RecvPropInt( RECVINFO( m_iAccount ) ),
	RecvPropInt( RECVINFO( m_bInBombZone ) ),
	RecvPropInt( RECVINFO( m_bInBuyZone ) ),
	RecvPropInt( RECVINFO( m_iClass ) ),
	RecvPropInt( RECVINFO( m_ArmorValue ) ),
	RecvPropFloat( RECVINFO( m_angEyeAngles[0] ) ),
	RecvPropFloat( RECVINFO( m_angEyeAngles[1] ) ),
	RecvPropFloat( RECVINFO( m_flStamina ) ),
	RecvPropInt( RECVINFO( m_bHasDefuser ), 0, RecvProxy_HasDefuser ),
	RecvPropInt( RECVINFO( m_bNightVisionOn), 0, RecvProxy_NightVision ),
	RecvPropBool( RECVINFO( m_bHasNightVision ) ),
	RecvPropInt( RECVINFO( m_iNightVisionScale ) ),
	RecvPropBool( RECVINFO( m_bInHostageRescueZone ) ),
	RecvPropInt( RECVINFO( m_ArmorValue ) ),
	RecvPropBool( RECVINFO( m_bIsDefusing ) ),
#ifdef CS_SHIELD_ENABLED
	RecvPropBool( RECVINFO( m_bHasShield ) ),
	RecvPropBool( RECVINFO( m_bShieldDrawn ) ),
#endif
	RecvPropInt( RECVINFO( m_bHasHelmet ) ),
	RecvPropVector( RECVINFO( m_vecRagdollVelocity ) ),
	RecvPropFloat( RECVINFO( m_flFlashDuration ), 0, RecvProxy_FlashTime ),
	RecvPropFloat( RECVINFO( m_flFlashMaxAlpha)),
	RecvPropFloat( RECVINFO( m_flProgressBarDuration ) ),
	RecvPropFloat( RECVINFO( m_flProgressBarStartTime ) ),
	RecvPropEHandle( RECVINFO( m_hRagdoll ) ),
	RecvPropInt( RECVINFO( m_cycleLatch ), 0, &C_CSPlayer::RecvProxy_CycleLatch ),
	RecvPropVector( RECVINFO( m_lastLadderNormal ) ),

END_RECV_TABLE()



C_CSPlayer::C_CSPlayer() : 
	m_iv_angEyeAngles( "C_CSPlayer::m_iv_angEyeAngles" )
{
#ifndef TERROR
	m_PlayerAnimState = CreatePlayerAnimState( this, this, LEGANIM_9WAY, true );
#endif

	m_angEyeAngles.Init();

	// The hitbox-based render bounds computation makes this an issue
	DisableCachedRenderBounds( true );

	AddVar( &m_angEyeAngles, &m_iv_angEyeAngles, LATCH_SIMULATION_VAR );
	m_iAddonBits = 0;
	m_flProgressBarDuration = 0.0f;
	m_flProgressBarStartTime = 0.0f;
	m_ArmorValue = 0;
	m_bHasHelmet = false;
	m_iIDEntIndex = 0;
	m_delayTargetIDTimer.Reset();
	m_iOldIDEntIndex = 0;
	m_holdTargetIDTimer.Reset();
	m_iDirection = 0;

	m_Activity = ACT_IDLE;

	m_pFlashlightBeam = NULL;
	m_fNextThinkPushAway = 0.0f;
	m_pFlashlightEffect[MAX_SPLITSCREEN_PLAYERS] = NULL;

	m_serverIntendedCycle = -1.0f;

	m_queuedJumpStartEffect = false;
	m_queuedJumpLandingEffect = false;

	for ( int i = 0 ; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		m_simpleShadow[ i ] = false;
	}
	m_shadowTimer.Start( RandomFloat( 0.0f, 0.5f ) );
}


C_CSPlayer::~C_CSPlayer()
{
	MDLCACHE_CRITICAL_SECTION();

	RemoveAddonModels();

	for ( int hh = 0 ; hh < MAX_SPLITSCREEN_PLAYERS; ++hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		ReleaseFlashlight();
	}

	m_PlayerAnimState->Release();
}

void C_CSPlayer::Spawn()
{
	BaseClass::Spawn();
}

bool C_CSPlayer::HasDefuser() const
{
	return m_bHasDefuser;
}

void C_CSPlayer::GiveDefuser()
{
	m_bHasDefuser = true;
}

void C_CSPlayer::RemoveDefuser()
{
	m_bHasDefuser = false;
}

bool C_CSPlayer::HasNightVision() const
{
	return m_bHasNightVision;
}

bool C_CSPlayer::IsVIP() const
{
#ifdef TERROR
	return false;
#else
	C_CS_PlayerResource *pCSPR = (C_CS_PlayerResource*)GameResources();

	if ( !pCSPR )
		return false;

	return pCSPR->IsVIP( entindex() );
#endif
}

C_CSPlayer* C_CSPlayer::GetLocalCSPlayer()
{
	return (C_CSPlayer*)C_BasePlayer::GetLocalPlayer();
}


CSPlayerState C_CSPlayer::State_Get() const
{
	return m_iPlayerState;
}


float C_CSPlayer::GetMinFOV() const
{
	// Min FOV for AWP.
	return 10;
}


int C_CSPlayer::GetAccount() const
{
	return m_iAccount;
}


int C_CSPlayer::PlayerClass() const
{
	return m_iClass;
}

bool C_CSPlayer::IsInBuyZone()
{
	return m_bInBuyZone;
}

bool C_CSPlayer::CanShowTeamMenu() const
{
	return true;
}


int C_CSPlayer::ArmorValue() const
{
	return m_ArmorValue;
}

bool C_CSPlayer::HasHelmet() const
{
	return m_bHasHelmet;
}


bool C_CSPlayer::ComputeRenderableSpaceHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs )
{
	// Note that this currently should not be called during position recomputation because of IK.
	// The code below recomputes bones so as to get at the hitboxes,
	// which causes IK to trigger, which causes raycasts against the other entities to occur,
	// which is illegal to do while in the computeabsposition phase.

	CStudioHdr *pStudioHdr = GetModelPtr();
	if (!pStudioHdr)
		return false;

	mstudiohitboxset_t *set = pStudioHdr->pHitboxSet( m_nHitboxSet );
	if ( !set || !set->numhitboxes )
		return false;

	matrix3x4_t *hitboxbones[MAXSTUDIOBONES];
	HitboxToWorldTransforms( hitboxbones );

	// Compute a box in world space that surrounds this entity
	pVecWorldMins->Init( FLT_MAX, FLT_MAX, FLT_MAX );
	pVecWorldMaxs->Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );

	matrix3x4_t entityToWorld, worldToEntity, boneToEntity;
	AngleMatrix( GetRenderAngles(), GetAbsOrigin(), entityToWorld );
	MatrixInvert( entityToWorld, worldToEntity );

	Vector position = GetAbsOrigin();
	QAngle angles = GetRenderAngles();

	Vector vecBoxAbsMins, vecBoxAbsMaxs;
	for ( int i = 0; i < set->numhitboxes; i++ )
	{
		mstudiobbox_t *pbox = set->pHitbox(i);

		ConcatTransforms( worldToEntity, *hitboxbones[pbox->bone], boneToEntity );
		TransformAABB( boneToEntity, pbox->bbmin, pbox->bbmax, vecBoxAbsMins, vecBoxAbsMaxs );
		VectorMin( *pVecWorldMins, vecBoxAbsMins, *pVecWorldMins );
		VectorMax( *pVecWorldMaxs, vecBoxAbsMaxs, *pVecWorldMaxs );
	}
	return true;
}

const QAngle& C_CSPlayer::GetRenderAngles()
{
	if ( IsRagdoll() )
	{
		return vec3_angle;
	}
	else
	{
		return m_PlayerAnimState->GetRenderAngles();
	}
}

void C_CSPlayer::GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType )
{
	if ( shadowType == SHADOWS_SIMPLE )
	{
		// Don't let the render bounds change when we're using blobby shadows, or else the shadow
		// will pop and stretch.
		mins = CollisionProp()->OBBMins();
		maxs = CollisionProp()->OBBMaxs();
	}
	else
	{
		GetRenderBounds( mins, maxs );
	}
}

void C_CSPlayer::GetRenderBounds( Vector& theMins, Vector& theMaxs )
{
	// TODO POSTSHIP - this hack/fix goes hand-in-hand with a fix in CalcSequenceBoundingBoxes in utils/studiomdl/simplify.cpp.
	// When we enable the fix in CalcSequenceBoundingBoxes, we can get rid of this.
	//
	// What we're doing right here is making sure it only uses the bbox for our lower-body sequences since,
	// with the current animations and the bug in CalcSequenceBoundingBoxes, are WAY bigger than they need to be.
	C_BaseAnimating::GetRenderBounds( theMins, theMaxs );

	// If we're ducking, we should reduce the render height by the difference in standing and ducking heights.
	// This prevents shadows from drawing above ducking players etc.
	if ( GetFlags() & FL_DUCKING )
	{
		theMaxs.z -= 18.5f;
	}
}


bool C_CSPlayer::GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const
{ 
	if ( shadowType == SHADOWS_SIMPLE )
	{
		// Blobby shadows should sit directly underneath us.
		pDirection->Init( 0, 0, -1 );
		return true;
	}
	else
	{
		return BaseClass::GetShadowCastDirection( pDirection, shadowType );
	}
}


void C_CSPlayer::VPhysicsUpdate( IPhysicsObject *pPhysics )
{
	BaseClass::VPhysicsUpdate( pPhysics );
}


int C_CSPlayer::GetIDTarget() const
{
	if ( !m_delayTargetIDTimer.IsElapsed() )
		return 0;

	if ( m_iIDEntIndex )
	{
		return m_iIDEntIndex;
	}

	if ( m_iOldIDEntIndex && !m_holdTargetIDTimer.IsElapsed() )
	{
		return m_iOldIDEntIndex;
	}

	return 0;
}


void InitializeAddonModelFromWeapon( CWeaponCSBase *weapon, C_BreakableProp *addon )
{
	if ( !weapon )
	{
		return;
	}

	const CCSWeaponInfo& weaponInfo = weapon->GetCSWpnData();
	if ( weaponInfo.m_szAddonModel[0] == 0 )
	{
		addon->InitializeAsClientEntity( weaponInfo.szWorldModel, false );
	}
	else
	{
		addon->InitializeAsClientEntity( weaponInfo.m_szAddonModel, false );
	}
}

class CAddonInfo
{
public:
	bool m_bCustomAddon;
	const char *m_pAttachmentName;
	const char *m_pModelName;		// If this is present, will use this model instead of looking up the weapon 
	bool m_bAnimate;				// The addon is animated
};

// **************** THESE MUST FOLLOW THE ADDON_* ORDERING IN TerrorShared.h ****************
CAddonInfo g_AddonInfo[] = 
{
	{ false, NULL, NULL, false },	// first 5 are weapon slots, info derived from weapon script
	{ false, NULL, NULL, false },
	{ false, NULL, NULL, false },
	{ false, NULL, NULL, false },
	{ false, NULL, NULL, false },
	{ true, "spine",	"models/infected/smoker_tongue_attach.mdl", true },
	{ true, "medkit",	"models/w_models/weapons/w_eq_defibrillator_no_paddles.mdl", false },
	{ true, "medkit",	"models/props_junk/dieselcan.mdl", false },
};

void C_CSPlayer::CreateAddonModel( int iSlot )
{
	if ( !IsASurvivorTeam( GetTeamNumber() ) )
		return;

	COMPILE_TIME_ASSERT( (sizeof( g_AddonInfo ) / sizeof( g_AddonInfo[0] )) == NUM_TERROR_ADDONS );

	const char *pszModel = NULL;
	int iAttachment = 0;
	bool bShouldAnimate = false;
	int iSlotContents = 0;

	if ( iSlot < 0 || iSlot >= NUM_TERROR_ADDONS )
		return;

	CAddonInfo *pAddonInfo = &g_AddonInfo[iSlot];

	if ( !pAddonInfo )
		return;

	Vector vecOffset = vec3_origin;
	QAngle vecAngles = vec3_angle;

	if ( pAddonInfo->m_bCustomAddon )
	{
		pszModel = pAddonInfo->m_pModelName;
		iAttachment = LookupAttachment( pAddonInfo->m_pAttachmentName );
		bShouldAnimate = pAddonInfo->m_bAnimate;
		iSlotContents = 1;	// for custom addons, either something is in there or not

		// hacks! copy the defib orientation from the defib weapon script
		if ( iSlot == TERROR_ADDON_HALF_DEFIBRILLATOR )
		{
			CTerrorWeaponInfo *pInfo = CTerrorWeaponInfo::GetWeaponInfo( WEAPON_DEFIBRILLATOR );
			if ( pInfo )
			{
				vecOffset = pInfo->GetAddonOffset();
				vecAngles = pInfo->GetAddonAngles();
			}
		}

// 		if ( iAttachment <= 0 )
// 		{
// 			Warning( "C_CSPlayer::CreateAddonModel: invalid attachment specified for addon ( model: '%s' attachment: '%s' )\n", GetModelName(), pAddonInfo->m_pAttachmentName );
// 		}
	}
	else
	{
		int weaponID = m_AddonModelWeaponIDs[iSlot];
		MELEE_WEAPON_INFO_HANDLE hMeleeWeapon = g_MeleeWeaponInfoStore.GetInvalidHandle();

		if ( weaponID & ADDON_MODEL_MELEE_FLAG )
		{
			hMeleeWeapon = weaponID & ~ADDON_MODEL_MELEE_FLAG;
			weaponID = WEAPON_MELEE;
		}

		CTerrorWeaponInfo *pInfo = CTerrorWeaponInfo::GetWeaponInfo( (CSWeaponID)weaponID );
		if ( pInfo )
		{
			if ( pInfo->m_iTeam == TEAM_ZOMBIE )
			{
				// zombies don't show addon models
				return;
			}

			if ( hMeleeWeapon != g_MeleeWeaponInfoStore.GetInvalidHandle() )
			{
				CMeleeWeaponInfo *pMeleeInfo = g_MeleeWeaponInfoStore.GetMeleeWeaponInfo( hMeleeWeapon );
				if ( pMeleeInfo )
				{
					pszModel = pMeleeInfo->m_szWorldModel;
					iAttachment = LookupAttachment( pMeleeInfo->m_szAddonAttachment );

					vecOffset = pMeleeInfo->m_vecAddonOffset;
					vecAngles = pMeleeInfo->m_vecAddonAngles;
				}		

				iSlotContents = hMeleeWeapon | ADDON_MODEL_MELEE_FLAG;
			}
			else
			{
				if ( pInfo->m_szAddonModel[0] == 0 )
					pszModel = pInfo->szWorldModel;
				else
					pszModel = pInfo->m_szAddonModel;

				iAttachment = LookupAttachment( pInfo->m_szAddonAttachment );

				iSlotContents = weaponID;

				vecOffset = pInfo->GetAddonOffset();
				vecAngles = pInfo->GetAddonAngles();
			}

// 			if ( iAttachment <= 0 )
// 			{
// 				Warning( "C_CSPlayer::CreateAddonModel: invalid attachment specified for addon ( model: '%s' weapon: '%s' attachment: '%s'\n", GetModelName(), pInfo->GetDisplayName(), pInfo->m_szAddonAttachment );
// 			}
		}
	}
	
	if ( iAttachment <= 0 )
	{
		return;
	}

	if ( !pszModel )
	{
		//Warning( "C_CSPlayer::CreateAddonModel: Unable to get model for addon\n" );
		return;
	}

	// Create the model entity.
	C_AddonProp *pEnt = new C_AddonProp;

	pEnt->InitializeAsClientEntity( pszModel, false );

	pEnt->SetDistanceFade( cl_addon_fade_min.GetInt(), cl_addon_fade_max.GetInt() ); 

	// Create the addon.
	CAddonModel *pAddon = &m_AddonModels[m_AddonModels.AddToTail()];
	pAddon->m_iSlotContents = iSlotContents;	
	pAddon->m_iSlot = iSlot;
	pAddon->m_hEnt = pEnt;
	pAddon->m_iAttachmentPoint = iAttachment;
	pEnt->SetAnimating( bShouldAnimate );
	pEnt->SetParent( this, pAddon->m_iAttachmentPoint );
	pEnt->SetLocalOrigin( vecOffset );
	pEnt->SetLocalAngles( vecAngles );

	if ( IsLocalPlayer( this ) )
	{
		pEnt->SetSolid( SOLID_NONE );
		pEnt->RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );
	}
}

void C_CSPlayer::UpdateAddonModels()
{
	MDLCACHE_CRITICAL_SECTION();

	// Sync addon sequences to their owner's current sequence
	if ( m_AddonModels.Count() )
	{
		Activity iPlayerActivity = GetSequenceActivity( GetSequence() );
		float flCycle = GetCycle();

		FOR_EACH_LL( m_AddonModels, j )
		{
			CAddonModel *pModel = &m_AddonModels[j];
			if ( pModel->m_hEnt && pModel->m_hEnt->IsAnimating() )
			{
				pModel->m_hEnt->UpdateAnimation( iPlayerActivity, flCycle );
			}
		}
	}

	// Find out if there are any changes to the addons that we should be showing
	int iCurAddonBits = m_iAddonBits;

	// Don't put addon models on the local player unless it's being viewed third person.
	bool bIsRenderedThirdPerson = false;
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( nSlot )
	{
		if ( GetPlayerRenderMode( nSlot ) == PLAYER_RENDER_THIRDPERSON )
		{
			bIsRenderedThirdPerson = true;
			break;
		}
	}

	if ( !bIsRenderedThirdPerson )
	{
		iCurAddonBits = 0;
	}

	// Get rid of any old models.
	int i,iNext;
	for ( i=m_AddonModels.Head(); i != m_AddonModels.InvalidIndex(); i = iNext )
	{
		iNext = m_AddonModels.Next( i );
		CAddonModel *pModel = &m_AddonModels[i];

		int iSlot = pModel->m_iSlot;

		bool bRemoveModel = false;

		if ( !( iCurAddonBits & (1<<iSlot) ) )
		{
			// nothing in the bits, clear the slot
			bRemoveModel = true;
		}
		else if ( iSlot < NUM_TERROR_WEAPON_ADDON_SLOTS )
		{
			// weapon slot, could be a different weapon in here
			if ( m_AddonModelWeaponIDs[iSlot] != pModel->m_iSlotContents )
			{
				bRemoveModel = true;
			}
		}
	
		if ( bRemoveModel )
		{
			UTIL_Remove( pModel->m_hEnt.Get() );
			m_AddonModels.Remove( i );
		}
	}

	// Figure out which models we have now.
	int curModelBits = 0;
	FOR_EACH_LL( m_AddonModels, j )
	{
		curModelBits |= (1<<m_AddonModels[j].m_iSlot);
	}

	// Add any new models.
	for ( i=0; i<NUM_TERROR_ADDONS; i++ )
	{
		if ( (iCurAddonBits & (1<<i)) && !( curModelBits & (1<<i) ) )
		{
			// Ok, we're supposed to have this one.
			CreateAddonModel( i );
		}
	}
}


void C_CSPlayer::RemoveAddonModels()
{
	m_iAddonBits = 0;
	UpdateAddonModels();

	// Get rid of any old models.
	int i,iNext;
	for ( i=m_AddonModels.Head(); i != m_AddonModels.InvalidIndex(); i = iNext )
	{
		Assert( false );
		iNext = m_AddonModels.Next( i );
		CAddonModel *pModel = &m_AddonModels[i];

		UTIL_Remove( pModel->m_hEnt.Get() );
		m_AddonModels.Remove( i );
	}
}


void C_CSPlayer::SetAddonAlpha( int alpha ) // TERROR
{
	for ( int i=m_AddonModels.Head(); i != m_AddonModels.InvalidIndex(); i = m_AddonModels.Next( i ) )
	{
		C_BaseAnimating *addonModel = m_AddonModels[i].m_hEnt;
		if ( !addonModel )
			continue;

		if ( alpha < 255 )
		{
			addonModel->SetRenderMode( kRenderTransColor );
		}
		else
		{
			addonModel->SetRenderMode( kRenderNormal );
		}

		addonModel->SetRenderAlpha( alpha );
	}
}


void C_CSPlayer::NotifyShouldTransmit( ShouldTransmitState_t state )
{
	// Remove all addon models if we go out of the PVS.
	if ( state == SHOULDTRANSMIT_END )
	{
		RemoveAddonModels();

		if( m_pFlashlightBeam != NULL )
		{
			FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
			{
				ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
				ReleaseFlashlight();
			}
		}
	}

	BaseClass::NotifyShouldTransmit( state );
}


void C_CSPlayer::UpdateSoundEvents()
{
	int iNext;
	for ( int i=m_SoundEvents.Head(); i != m_SoundEvents.InvalidIndex(); i = iNext )
	{
		iNext = m_SoundEvents.Next( i );

		CCSSoundEvent *pEvent = &m_SoundEvents[i];
		if ( gpGlobals->curtime >= pEvent->m_flEventTime )
		{
			CLocalPlayerFilter filter;
			EmitSound( filter, GetSoundSourceIndex(), STRING( pEvent->m_SoundName ) );

			m_SoundEvents.Remove( i );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void C_ShadowWeapon::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
{
	if ( FStrEq( pszParticleName, "weapon_molotov_held" ) || FStrEq( pszParticleName, "weapon_pipebomb_fuse" ) )
	{
		m_particleEffect = pNewParticleEffect;
	}
}



//--------------------------------------------------------------------------------------------------------
bool C_ShadowWeapon::Simulate( void )
{
	// In first person the viewmodel already supplies the flame or fuse.
	C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !player || !player->ShouldDrawLocalPlayer() )
	{
		if ( m_particleEffect.IsValid() )
		{
			m_particleEffect->StopEmission();
			m_particleEffect = NULL;
		}
	}
	else if ( m_weaponID == WEAPON_MOLOTOV )
	{
		if ( !m_particleEffect.IsValid() )
		{
			DispatchParticleEffect( "weapon_molotov_held", PATTACH_POINT_FOLLOW, this, "Wick" );
		}
		else
		{
			m_particleEffect->SetSortOrigin( GetAbsOrigin() );
			m_particleEffect->SetNeedsBBoxUpdate( true );
		}
	}
	else if ( m_weaponID == WEAPON_PIPE_BOMB )
	{
		if ( !m_particleEffect.IsValid() )
		{
			DispatchParticleEffect( "weapon_pipebomb_fuse", PATTACH_POINT_FOLLOW, this, "fuse" );
		}
		else
		{
			m_particleEffect->SetSortOrigin( GetAbsOrigin() );
			m_particleEffect->SetNeedsBBoxUpdate( true );
		}
	}

	BaseClass::Simulate();
	return true;
}

//-----------------------------------------------------------------------------
void C_CSPlayer::UpdateShadowWeapon( void )
{
	if ( IsLocalPlayer( this ) )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( this );

		if ( !ShouldDrawLocalPlayer() &&
			( !cl_fp_self_shadow.GetBool() || !ShadowMapsDX12_ShadowsEnabled() || !IsAlive() || IsGhost() ) )
		{
			UTIL_Remove( m_shadowWeaponModel.Get() );
			return;
		}

		C_WeaponCSBase *activeWeapon = GetActiveCSWeapon();
		if ( !activeWeapon || !activeWeapon->IsWeaponVisible() )
		{
			// No world model without an active weapon...
			UTIL_Remove( m_shadowWeaponModel.Get() );
			return;
		}

		if ( GetPlayerAnimState()->ShouldHideWeapon() )
		{
			// No world model while the anim state says no...
			UTIL_Remove( m_shadowWeaponModel.Get() );
			return;
		}

		if ( GetPlayerAnimState()->IsThrowingGrenade() )
		{
			// No world model while the anim state says no...
			UTIL_Remove( m_shadowWeaponModel.Get() );
			return;
		}

		C_ShadowWeapon *pWeaponModel = m_shadowWeaponModel.Get();
		if ( !pWeaponModel )
		{
			if ( activeWeapon->m_iWorldModelIndex == 0 )
			{
				return;
			}

			//TERROR
			if( GetTeamNumber() == TEAM_ZOMBIE )
			{
				return;	// Don't draw zombie weapons
			}

			pWeaponModel = new C_ShadowWeapon;
			pWeaponModel->InitializeAsClientEntity( activeWeapon->GetPlayerModel(), false );
			pWeaponModel->FollowEntity( this );
			pWeaponModel->SetWorldModel( activeWeapon->GetPlayerModel(), activeWeapon->GetWeaponID() );
			pWeaponModel->SetSkin( activeWeapon->GetSkin() );
			pWeaponModel->CreateShadow();
			pWeaponModel->SetSolid( SOLID_NONE );
			pWeaponModel->RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );

			m_shadowWeaponModel = pWeaponModel;
		}
		else
		{
			if ( Q_stricmp( pWeaponModel->GetWorldModel(), activeWeapon->GetPlayerModel() ) )
			{
				UTIL_Remove( pWeaponModel );	// different weapon, so remove the shadow weapon and it'll get recreated
			}
		}
	}
	else
	{
		UTIL_Remove( m_shadowWeaponModel.Get() );
	}
}


//-----------------------------------------------------------------------------
void C_CSPlayer::UpdateMinModels( void )
{
#ifndef TERROR
	int modelIndex = m_nModelIndex;
	if ( !IsVIP() && cl_minmodels.GetBool() && !IsLocalPlayer( this ) )
	{
		if ( GetTeamNumber() == TEAM_CT )
		{
			int index = cl_min_ct.GetInt() - 1;
			if ( index >= 0 && index < CTPlayerModels.Count() )
			{
				modelIndex = modelinfo->GetModelIndex( CTPlayerModels[index] );
			}
		}
		else if ( GetTeamNumber() == TEAM_TERRORIST )
		{
			int index = cl_min_t.GetInt() - 1;
			if ( index >= 0 && index < TerroristPlayerModels.Count() )
			{
				modelIndex = modelinfo->GetModelIndex( TerroristPlayerModels[index] );
			}
		}
	}

	SetModelByIndex( modelIndex );
#endif
}


//-----------------------------------------------------------------------------
void C_CSPlayer::UpdateCollisionBounds( void )
{
	if ( GetFlags() & FL_DUCKING )
	{
		SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
	}
	else
	{
		SetCollisionBounds( VEC_HULL_MIN, VEC_HULL_MAX );
	}
}


//-----------------------------------------------------------------------------
void C_CSPlayer::ClientThink()
{
	// set collision bounds the same way the server does, so we can skip transmitting them
	if ( IsAlive() )
	{
		UpdateCollisionBounds();
	}

	BaseClass::ClientThink();

	UpdateSoundEvents();

	UpdateAddonModels();

	UpdateShadowWeapon();

	UpdateIDTarget();

	if ( gpGlobals->curtime >= m_fNextThinkPushAway )
	{
		PerformObstaclePushaway( this );
		m_fNextThinkPushAway =  gpGlobals->curtime + PUSHAWAY_THINK_INTERVAL;
	}

	if ( m_queuedJumpStartEffect || m_queuedJumpLandingEffect )
	{
		bool bKneesInWater, bFeetInWater;
		switch( GetWaterLevel() )
		{
		case WL_NotInWater:	default:	bFeetInWater = bKneesInWater = false; break;
		case WL_Feet:					bFeetInWater = true; bKneesInWater = false; break;
		case WL_Waist: case WL_Eyes:	bFeetInWater = bKneesInWater = true; break;			
		}

		if ( m_queuedJumpStartEffect )
		{
			PlayJumpStartSound();

			if ( bFeetInWater )
			{
				PlayFootstepSound( GetAbsOrigin(), true, bFeetInWater, bKneesInWater, true );
			}
		}
		else
		{
			PlayFootstepSound( GetAbsOrigin(), true, bFeetInWater, bKneesInWater, true );
		}

		if ( bFeetInWater )
		{
			CreateSplashes( true, true, true );
			CreateSplashes( true, false, true );
		}

		m_queuedJumpStartEffect = false;
		m_queuedJumpLandingEffect = false;
	}
}


void C_CSPlayer::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	if ( type == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( CLIENT_THINK_ALWAYS );

#ifndef TERROR
		if ( IsLocalPlayer( this ) )
		{
			if ( CSGameRules() && CSGameRules()->IsBlackMarket() )
			{
				CSGameRules()->m_pPrices = NULL;
				CSGameRules()->m_StringTableBlackMarket = NULL;
				CSGameRules()->GetBlackMarketPriceList();

				CSGameRules()->SetBlackMarketPrices( false );
			}
		}
#endif
	}

	UpdateVisibility();
}


void C_CSPlayer::ValidateModelIndex( void )
{
#ifdef TERROR
	BaseClass::ValidateModelIndex();
#else
	UpdateMinModels();
#endif
}


void C_CSPlayer::PostDataUpdate( DataUpdateType_t updateType )
{
	// C_BaseEntity assumes we're networking the entity's angles, so pretend that it
	// networked the same value we already have.
	SetNetworkAngles( GetLocalAngles() );

	BaseClass::PostDataUpdate( updateType );

	C_BaseCombatWeapon *weapon = GetActiveWeapon();
	if ( weapon )
	{
		weapon->UpdateVisibility();
	}

	int i,iNext;
	for ( i=m_AddonModels.Head(); i != m_AddonModels.InvalidIndex(); i = iNext )
	{
		iNext = m_AddonModels.Next( i );
		CAddonModel *pModel = &m_AddonModels[i];

		C_BaseAnimating *pEnt = pModel->m_hEnt.Get();
		if ( pEnt )
		{
			pEnt->UpdateVisibility();
		}
	}
}


//-----------------------------------------------------------------------------
CStudioHdr *C_CSPlayer::OnNewModel( void )
{
	CStudioHdr *hdr = BaseClass::OnNewModel();
	if ( m_PlayerAnimState )
	{
		m_PlayerAnimState->OnNewModel();
	}

	if ( m_shadowWeaponModel.IsValid() && m_shadowWeaponModel.Get() != NULL )
	{
		m_shadowWeaponModel.Get()->Remove();
	}

	// Get rid of any old models.
	int i,iNext;
	for ( i=m_AddonModels.Head(); i != m_AddonModels.InvalidIndex(); i = iNext )
	{
		iNext = m_AddonModels.Next( i );
		CAddonModel *pModel = &m_AddonModels[i];

		UTIL_Remove( pModel->m_hEnt.Get() );

		m_AddonModels.Remove( i );
	}

	m_iLastAddonBits = 0;

	return hdr;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool C_CSPlayer::Interpolate( float currentTime )
{
	if ( !BaseClass::Interpolate( currentTime ) )
		return false;

#ifndef TERROR
	if ( CSGameRules()->IsFreezePeriod() )
	{
		// don't interpolate players position during freeze periode
		SetAbsOrigin( GetNetworkOrigin() );
	}
#endif

	return true;
}

int	C_CSPlayer::GetMaxHealth() const
{
	return 100;
}

//-----------------------------------------------------------------------------
// Purpose: Return the local player, or the player being spectated in-eye
//-----------------------------------------------------------------------------
C_CSPlayer* GetLocalOrInEyeCSPlayer( void )
{
	C_CSPlayer *player = C_CSPlayer::GetLocalCSPlayer();

	if( player && player->GetObserverMode() == OBS_MODE_IN_EYE )
	{
		C_BaseEntity *target = player->GetObserverTarget();

		if( target && target->IsPlayer() )
		{
			return ToCSPlayer( target );
		}
	}
	return player;
}

#define MAX_FLASHBANG_OPACITY 75.0f

//-----------------------------------------------------------------------------
// Purpose: Update this client's targetid entity
//-----------------------------------------------------------------------------
void C_CSPlayer::UpdateIDTarget()
{
	if ( !IsLocalPlayer( this ) )
		return;

	ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( this );
	int nSlot = GetSplitScreenPlayerSlot();

	// Clear old target and find a new one
	m_iIDEntIndex = 0;

	// don't show IDs if mp_playerid == 2
	if ( mp_playerid.GetInt() == 2 )
		return;

	// don't show IDs if mp_fadetoblack is on
	if ( mp_fadetoblack.GetBool() && !IsAlive() )
		return;

	// don't show IDs in chase spec mode
	if ( GetObserverMode() == OBS_MODE_CHASE || 
		 GetObserverMode() == OBS_MODE_DEATHCAM )
		 return;

	//Check how much of a screen fade we have.
	//if it's more than 75 then we can't see what's going on so we don't display the id.
	byte color[4];
	bool blend;
	GetViewEffects()->GetFadeParams( &color[0], &color[1], &color[2], &color[3], &blend );

	if ( color[3] > MAX_FLASHBANG_OPACITY && ( IsAlive() || GetObserverMode() == OBS_MODE_IN_EYE ) )
		 return;


	Vector vecStart, vecEnd;
	VectorMA( MainViewOrigin(nSlot), 2500, MainViewForward(nSlot), vecEnd );
	VectorMA( MainViewOrigin(nSlot), 0,    MainViewForward(nSlot), vecStart );
	Vector vecDelta;
	VectorSubtract( vecEnd, vecStart, vecDelta ); 

	// For each player in my team, determine if they are in PVS and within a view cone. 
	// If so, then try a trace to determine if there is any intervening geometry or smoke.
	bool bBotherWithTrace = false;
	C_Team * RESTRICT pTeam = GetTeam();
	if (!pTeam) return;
	for (int ii = pTeam->GetNumPlayers() - 1; ii >= 0 ; --ii )
	{
		C_BasePlayer *pPlayer = pTeam->GetPlayer(ii);
		// are you in my PVS?
		if ( !pPlayer || pPlayer->IsDormant() || pPlayer == this )
			continue;
		// are you under the reticle?
		BoxTraceInfo_t dummyTrace;
		Vector mins, maxs;
		pPlayer->CollisionProp()->WorldSpaceAABB( &mins, &maxs );
		if ( !IntersectRayWithBox( vecStart, vecDelta, mins, maxs, 6.0f, &dummyTrace ) )
		{
			continue;
		}
		
		// if we're here then it's worth doing a UTIL_TraceLine, because at least one player
		// is under the reticle.
		bBotherWithTrace = true;
		break;
	}

	if (!bBotherWithTrace)
	{	// if no players are even near the reticle, don't bother.
		return;
	}

	trace_t tr; 
	CTraceFilterSimpleList filter( COLLISION_GROUP_NONE );
	filter.AddEntityToIgnore( GetLocalOrInEyeCSPlayer() );
	IgnoreGhosts ignoreGhosts( &filter );
	ForEachPlayer( ignoreGhosts );

	UTIL_TraceLine( vecStart, vecEnd, MASK_L4D_VISION, &filter, &tr );
	if ( !tr.startsolid )
	{
		// Check for player hitboxes extending outside their collision bounds
		const float rayExtension = 40.0f;
		UTIL_ClipTraceToPlayers(vecStart, vecEnd + MainViewForward(nSlot) * rayExtension, MASK_SOLID|CONTENTS_HITBOX, &filter, &tr );

		UTIL_ClipTraceToTransitioningPlayers(vecStart, vecEnd + MainViewForward(nSlot) * rayExtension, MASK_SOLID|CONTENTS_HITBOX, &filter, &tr );
	}

	if ( !tr.startsolid && tr.DidHitNonWorldEntity() )
	{
		C_BaseEntity *pEntity = tr.m_pEnt;

		if ( pEntity && (pEntity != this) )
		{
			if ( mp_playerid.GetInt() == 1 ) // only show team names
			{
				if ( pEntity->IsPlayer() && pEntity->GetTeamNumber() != GetTeamNumber() )
				{
					return;
				}
			}

			//Adrian: If there's a smoke cloud in my way, don't display the name
			//We check this AFTER we found a player, just so we don't go thru this for nothing.
			for ( int i = 0; i < m_SmokeGrenades.Count(); i++ )
			{
				C_BaseParticleEntity *pSmokeGrenade = (C_BaseParticleEntity*)m_SmokeGrenades.Element( i );

				if ( pSmokeGrenade )
				{
					float flHit1, flHit2;

					float flRadius = ( SMOKEGRENADE_PARTICLERADIUS * NUM_PARTICLES_PER_DIMENSION + 1 ) * 0.5f;

					Vector vPos = pSmokeGrenade->GetAbsOrigin();

					/*debugoverlay->AddBoxOverlay( pSmokeGrenade->GetAbsOrigin(), Vector( flRadius, flRadius, flRadius ),
					 Vector( -flRadius, -flRadius, -flRadius ), QAngle( 0, 0, 0 ), 255, 0, 0, 255, 0.2 );*/

					Vector vectorToEntity = pEntity->GetAbsOrigin() - GetAbsOrigin();
					float distanceToEntity = vectorToEntity.Length();

					// Return is for any intersection, Hit1 is the far distance, and Hit2 is the near
					bool intersects = IntersectInfiniteRayWithSphere( MainViewOrigin(nSlot), MainViewForward(nSlot), vPos, flRadius, &flHit1, &flHit2 );
					if( flHit1 < 0 )
						intersects = false;// and this is testing a line, not a ray, so check if the cloud is behind us
				
					if( intersects  &&  ( flHit2 < distanceToEntity )  &&  (flHit1 - flHit2 > flRadius * 0.2f) )
					{
						// Intersects, and entity is in or behind smoke, and they are behind a lot of smoke, give no ID.
						 return;
					}
				}
			}

			if ( !GetIDTarget() && ( !m_iOldIDEntIndex || m_holdTargetIDTimer.IsElapsed() ) )
			{
				// track when we first mouse over the target
				m_delayTargetIDTimer.Start( mp_playerid_delay.GetFloat() );
			}
			m_iIDEntIndex = pEntity->entindex();

			m_iOldIDEntIndex = m_iIDEntIndex;
			m_holdTargetIDTimer.Start( mp_playerid_hold.GetFloat() );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Input handling
//-----------------------------------------------------------------------------
bool C_CSPlayer::CreateMove( float flInputSampleTime, CUserCmd *pCmd )
{
	// Bleh... we will wind up needing to access bones for attachments in here.
	C_BaseAnimating::AutoAllowBoneAccess boneaccess( true, true );

	return BaseClass::CreateMove( flInputSampleTime, pCmd );
}

//-----------------------------------------------------------------------------
// Purpose: Flash this entity on the radar
//-----------------------------------------------------------------------------
bool C_CSPlayer::IsInHostageRescueZone()
{
	return 	m_bInHostageRescueZone;
}

CWeaponCSBase* C_CSPlayer::GetActiveCSWeapon() const
{
	return assert_cast< CWeaponCSBase* >( GetActiveWeapon() );
}

CWeaponCSBase* C_CSPlayer::GetCSWeapon( CSWeaponID id ) const
{
	for (int i=0;i<MAX_WEAPONS;i++) 
	{
		CBaseCombatWeapon *weapon = GetWeapon( i );
		if ( weapon )
		{
			CWeaponCSBase *csWeapon = assert_cast< CWeaponCSBase * >( weapon );
			if ( csWeapon )
			{
				if ( id == csWeapon->GetWeaponID() )
				{
					return csWeapon;
				}
			}
		}
	}

	return NULL;
}

//REMOVEME
/*
void C_CSPlayer::SetFireAnimation( PLAYER_ANIM playerAnim )
{
	Activity idealActivity = ACT_WALK;

	// Figure out stuff about the current state.
	float speed = GetAbsVelocity().Length2D();
	bool isMoving = ( speed != 0.0f ) ? true : false;
	bool isDucked = ( GetFlags() & FL_DUCKING ) ? true : false;
	bool isStillJumping = false; //!( GetFlags() & FL_ONGROUND );
	bool isRunning = false;

	if ( speed > ARBITRARY_RUN_SPEED )
	{
		isRunning = true;
	}

	// Now figure out what to do based on the current state and the new state.
	switch ( playerAnim )
	{
	default:
	case PLAYER_RELOAD:
	case PLAYER_ATTACK1:
	case PLAYER_IDLE:
	case PLAYER_WALK:
		// Are we still jumping?
		// If so, keep playing the jump animation.
		if ( !isStillJumping )
		{
			idealActivity = ACT_WALK;

			if ( isDucked )
			{
				idealActivity = !isMoving ? ACT_CROUCHIDLE : ACT_RUN_CROUCH;
			}
			else
			{
				if ( isRunning )
				{
					idealActivity = ACT_RUN;
				}
				else
				{
					idealActivity = isMoving ? ACT_WALK : ACT_IDLE;
				}
			}

			// Allow body yaw to override for standing and turning in place
			idealActivity = m_PlayerAnimState.BodyYawTranslateActivity( idealActivity );
		}
		break;

	case PLAYER_JUMP:
		idealActivity = ACT_HOP;
		break;

	case PLAYER_DIE:
		// Uses Ragdoll now???
		idealActivity = ACT_DIESIMPLE;
		break;

	// FIXME:  Use overlays for reload, start/leave aiming, attacking
	case PLAYER_START_AIMING:
	case PLAYER_LEAVE_AIMING:
		idealActivity = ACT_WALK;
		break;
	}
	
	CWeaponCSBase *pWeapon = GetActiveCSWeapon();
				
	if ( pWeapon )
	{
		Activity aWeaponActivity = idealActivity;

		if ( playerAnim == PLAYER_ATTACK1 )
		{
			switch ( idealActivity )
			{
				case ACT_WALK:
				default:
					aWeaponActivity = ACT_PLAYER_WALK_FIRE;
					break;
				case ACT_RUN:
					aWeaponActivity = ACT_PLAYER_RUN_FIRE;
					break;
				case ACT_IDLE:
					aWeaponActivity = ACT_PLAYER_IDLE_FIRE;
					break;
				case ACT_CROUCHIDLE:
					aWeaponActivity = ACT_PLAYER_CROUCH_FIRE;
					break;
				case ACT_RUN_CROUCH:
					aWeaponActivity = ACT_PLAYER_CROUCH_WALK_FIRE;
					break;
			}
		}

		m_PlayerAnimState.SetWeaponLayerSequence( pWeapon->GetCSWpnData().m_szAnimExtension, aWeaponActivity );
	}
}
*/

void C_CSPlayer::UpdateShadowLOD( void )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	bool wasSimpleShadow = m_simpleShadow[ nSlot ];
	m_simpleShadow[ nSlot ] = true;

	if ( GetLocalPlayer() )
	{
		Vector delta = GetAbsOrigin() - GetLocalPlayer()->GetAbsOrigin();
		if ( !delta.IsLengthGreaterThan( cl_player_shadow_dist.GetFloat() ) )
		{
			m_simpleShadow[ nSlot ] = false;
		}
	}

	if ( wasSimpleShadow != m_simpleShadow[ nSlot ] )
	{
		DestroyShadow();
	}
}

ShadowType_t C_CSPlayer::ShadowCastType( void ) 
{
	if ( !IsVisible() || IsGhost() == true )
		 return SHADOWS_NONE;

	if ( ( GetLocalOrInEyeCSPlayer() == this ) && ( GetViewEntity() == NULL ) )
	{
		return SHADOWS_NONE;
	}

	if ( GetLocalPlayer() != this && m_shadowTimer.IsElapsed() )
	{
		m_shadowTimer.Start( 0.15f );
		UpdateShadowLOD();
	}

	return (m_simpleShadow[ GET_ACTIVE_SPLITSCREEN_SLOT() ]) ? SHADOWS_SIMPLE : SHADOWS_RENDER_TO_TEXTURE_DYNAMIC;
}

bool C_CSPlayer::ShouldReceiveProjectedTextures( int flags )
{
	return C_BaseEntity::ShouldReceiveProjectedTextures( flags );
}

//-----------------------------------------------------------------------------
// Purpose: Returns whether or not we can switch to the given weapon.
// Input  : pWeapon - 
//-----------------------------------------------------------------------------
bool C_CSPlayer::Weapon_CanSwitchTo( CBaseCombatWeapon *pWeapon )
{
	if ( !pWeapon->CanDeploy() )
		return false;
	
	if ( GetActiveWeapon() )
	{
		if ( !GetActiveWeapon()->CanHolster() )
			return false;
	}

	return true;
}


void C_CSPlayer::UpdateClientSideAnimation()
{
	VPROF( "C_CSPlayer::UpdateClientSideAnimation" );

	// We do this in a different order than the base class.
	// We need our cycle to be valid for when we call the playeranimstate update code, 
	// or else it'll synchronize the upper body anims with the wrong cycle.
	if ( GetSequence() != -1 )
	{
		// move frame forward
		FrameAdvance( 0.0f ); // 0 means to use the time we last advanced instead of a constant
	}

	// Update the animation data. It does the local check here so this works when using
	// a third-person camera (and we don't have valid player angles).
	if ( C_BasePlayer::IsLocalPlayer( this ) )
		m_PlayerAnimState->Update( EyeAngles()[YAW], m_angEyeAngles[PITCH] );
	else
		m_PlayerAnimState->Update( m_angEyeAngles[YAW], m_angEyeAngles[PITCH] );

	if ( GetSequence() != -1 )
	{
		// latch old values
		OnLatchInterpolatedVariables( LATCH_ANIMATION_VAR );
	}
}


float g_flMuzzleFlashScale=1.0f;

void C_CSPlayer::ProcessMuzzleFlashEvent()
{
	bool bInToolRecordingMode = ToolsEnabled() && clienttools->IsInRecordingMode();

	CWeaponCSBase *pWeapon = GetActiveCSWeapon();
	if ( !pWeapon )
		return;

	int nRenderFlags = 0;
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( nSlot )
	{
		if ( GetPlayerRenderMode( nSlot ) == PLAYER_RENDER_THIRDPERSON )
		{
			nRenderFlags |= 1 << nSlot;
		}
	}

	if ( nRenderFlags == 0 )
		return;

	pWeapon->EjectBrass( );

	Vector origin;
	QAngle angles;
	
	int iMuzzleAttachment = pWeapon->GetMuzzleAttachment();
	if ( iMuzzleAttachment >= 0 )
	{
		// If we have an attachment, then stick a light on it.
		if ( pWeapon->GetAttachment( iMuzzleAttachment, origin, angles ) )
		{
			dlight_t *el = effects->CL_AllocElight( LIGHT_INDEX_MUZZLEFLASH + index );
			el->origin = origin;
			el->radius = 105; 
			el->radius *=  g_flMuzzleFlashScale;
			el->decay = el->radius / 0.05f;
			el->die = gpGlobals->curtime + 0.075f;
			el->color.r = 255;
			el->color.g = 192;
			el->color.b = 64;
			el->color.exponent = 5;

			if ( bInToolRecordingMode )
			{
				Color clr( el->color.r, el->color.g, el->color.b );

				KeyValues *msg = new KeyValues( "TempEntity" );

				msg->SetInt( "te", TE_DYNAMIC_LIGHT );
				msg->SetString( "name", "TE_DynamicLight" );
				msg->SetFloat( "time", gpGlobals->curtime );
				msg->SetFloat( "duration", el->die );
				msg->SetFloat( "originx", el->origin.x );
				msg->SetFloat( "originy", el->origin.y );
				msg->SetFloat( "originz", el->origin.z );
				msg->SetFloat( "radius", el->radius );
				msg->SetFloat( "decay", el->decay );
				msg->SetColor( "color", clr );
				msg->SetInt( "exponent", el->color.exponent );
				msg->SetInt( "lightindex", LIGHT_INDEX_MUZZLEFLASH + index );

				ToolFramework_PostToolMessage( HTOOLHANDLE_INVALID, msg );
				msg->deleteThis();
			}

			const char *pszMuzzleFlashEffect = pWeapon->GetCSWpnData().GetMuzzleFlashEffectName_3rdPerson();
			if ( pszMuzzleFlashEffect )
			{
				// NOTE: DispatchParticleEffect is used since it knows how to do effect aggregation
				int nSplitScreenSlot = ( nRenderFlags == 3 ) ? -1 : nRenderFlags - 1;
				DispatchParticleEffect( pszMuzzleFlashEffect, origin, origin, angles, NULL, false, nSplitScreenSlot );
			}
		}
	}	
}

const QAngle& C_CSPlayer::EyeAngles()
{
	if ( IsLocalPlayer( this ) && !g_nKillCamMode )
	{
		return BaseClass::EyeAngles();
	}
	else
	{
		return m_angEyeAngles;
	}
}

int C_CSPlayer::DrawModel( int flags, const RenderableInstance_t &instance )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	bool bIsLocal = GetLocalPlayer() == this;
	if ( bIsLocal && !input->CAM_IsThirdPerson() && !IsInThirdPersonView() )
	{
		if ( !flags )
		{
			return IsAlive();
		}

		if ( ( flags & STUDIO_SHADOWDEPTHTEXTURE ) && ShadowMapsDX12_InFeatureDepthView() &&
			cl_fp_self_shadow.GetBool() && IsAlive() && !IsGhost() )
			return BaseClass::DrawModel( flags, instance );

		// TERROR: allow dead players to draw for survivor rescue
		if ( !IsAlive() && (ToTerrorPlayer(this))->GetSurvivorRescue() )
		{
			return BaseClass::DrawModel( flags, instance );
		}

		if ( (ToTerrorPlayer(this))->IsHangingFromLedge() )
		{
			return BaseClass::DrawModel( flags, instance );
		}

		return 0;
	}

	return BaseClass::DrawModel( flags, instance );
}

bool C_CSPlayer::ShouldDraw( void )
{
	// If we're dead, our ragdoll will be drawn for us instead.
	if ( !IsAlive() )
	{
		if ( (ToTerrorPlayer(this))->GetSurvivorRescue() )
			return true;
		return false;
	}

	if( GetTeamNumber() == TEAM_SPECTATOR )
		return false;

	return true;
}


bool FindWeaponAttachmentBone( C_BaseCombatWeapon *pWeapon, int &iWeaponBone )
{
	if ( !pWeapon )
		return false;

	CStudioHdr *pHdr = pWeapon->GetModelPtr();
	if ( !pHdr )
		return false;

	for ( iWeaponBone=0; iWeaponBone < pHdr->numbones(); iWeaponBone++ )
	{
		if ( stricmp( pHdr->pBone( iWeaponBone )->pszName(), "L_Hand_Attach" ) == 0 )
			break;
	}

	return iWeaponBone != pHdr->numbones();
}


bool FindMyAttachmentBone( C_BaseAnimating *pModel, int &iBone, CStudioHdr *pHdr )
{
	if ( !pHdr )
		return false;

	for ( iBone=0; iBone < pHdr->numbones(); iBone++ )
	{
		if ( stricmp( pHdr->pBone( iBone )->pszName(), "Valvebiped.Bip01_L_Hand" ) == 0 )
			break;
	}

	return iBone != pHdr->numbones();
}


inline bool IsBoneChildOf( CStudioHdr *pHdr, int iBone, int iParent )
{
	if ( iBone == iParent )
		return false;

	while ( iBone != -1 )
	{
		if ( iBone == iParent )
			return true;
	
		iBone = pHdr->pBone( iBone )->parent;
	}
	return false;
}

void ApplyDifferenceTransformToChildren( 
	C_BaseAnimating *pModel,
	const matrix3x4_t &mSource,
	const matrix3x4_t &mDest,
	int iParentBone )
{
	CStudioHdr *pHdr = pModel->GetModelPtr();
	if ( !pHdr )
		return;

	// Build a matrix to go from mOriginalHand to mHand.
	// ( mDest * Inverse( mSource ) ) * mSource = mDest
	matrix3x4_t mSourceInverse, mToDest;
	MatrixInvert( mSource, mSourceInverse );
	ConcatTransforms( mDest, mSourceInverse, mToDest );

	// Now multiply iMyBone and all its children by mToWeaponBone.
	for ( int i=0; i < pHdr->numbones(); i++ )
	{
		if ( IsBoneChildOf( pHdr, i, iParentBone ) )
		{
			matrix3x4_t &mCur = pModel->GetBoneForWrite( i );
			matrix3x4_t mNew;
			ConcatTransforms( mToDest, mCur, mNew );
			mCur = mNew;
		}
	}
}


void GetCorrectionMatrices(
	const matrix3x4_t &mShoulder,
	const matrix3x4_t &mElbow,
	const matrix3x4_t &mHand,
	matrix3x4_t &mShoulderCorrection,
	matrix3x4_t &mElbowCorrection
	)
{
	extern void Studio_AlignIKMatrix( matrix3x4a_t &mMat, const Vector &vAlignTo );

	// Get the positions of each node so we can get the direction vectors.
	Vector vShoulder, vElbow, vHand;
	MatrixPosition( mShoulder, vShoulder );
	MatrixPosition( mElbow, vElbow );
	MatrixPosition( mHand, vHand );

	// Get rid of the translation.
	matrix3x4_t mOriginalShoulder = mShoulder;
	matrix3x4_t mOriginalElbow = mElbow;
	MatrixSetColumn( Vector( 0, 0, 0 ), 3, mOriginalShoulder );
	MatrixSetColumn( Vector( 0, 0, 0 ), 3, mOriginalElbow );

	// Let the IK code align them like it would if we did IK on the joint.
	matrix3x4a_t mAlignedShoulder = mOriginalShoulder;
	matrix3x4a_t mAlignedElbow = mOriginalElbow;
	Studio_AlignIKMatrix( mAlignedShoulder, vElbow-vShoulder );
	Studio_AlignIKMatrix( mAlignedElbow, vHand-vElbow );

	// Figure out the transformation from the aligned bones to the original ones.
	matrix3x4_t mInvAlignedShoulder, mInvAlignedElbow;
	MatrixInvert( mAlignedShoulder, mInvAlignedShoulder );
	MatrixInvert( mAlignedElbow, mInvAlignedElbow );

	ConcatTransforms( mInvAlignedShoulder, mOriginalShoulder, mShoulderCorrection );
	ConcatTransforms( mInvAlignedElbow, mOriginalElbow, mElbowCorrection );
}


C_BaseAnimating * C_CSPlayer::BecomeRagdollOnClient( RagdollType ragdollType )
{
	return NULL;
}


IRagdoll* C_CSPlayer::GetRepresentativeRagdoll() const
{
	if ( m_hRagdoll.Get() )
	{
		C_CSRagdoll *pRagdoll = (C_CSRagdoll*)m_hRagdoll.Get();
		return pRagdoll->GetIRagdoll();
	}

	return NULL;
}


void C_CSPlayer::PlayReloadEffect( Activity vmActivity )
{
	// Only play the effect for other players.
	if ( this == C_CSPlayer::GetLocalCSPlayer() )
	{
		Assert( false ); // We shouldn't have been sent this message.
		return;
	}
	
	// Get the view model for our current gun.
	CTerrorWeapon *pWeapon = assert_cast<CTerrorWeapon *>(GetActiveCSWeapon());
	if ( !pWeapon )
		return;

	// The weapon needs two models, world and view, but can only cache one. Synthesize the other.
	const CTerrorWeaponInfo &info = pWeapon->GetTerrorWeaponData();
	C_TerrorPlayer *player = static_cast< C_TerrorPlayer * >(this);
	const char *vmName = info.GetViewModelName( SurvivorCharacterName(player->GetCharacter()), pWeapon->IsDualWielding() );
	const model_t *pModel = modelinfo->GetModel( modelinfo->GetModelIndex( vmName ) );
	if ( !pModel )
		return;

	CStudioHdr studioHdr( modelinfo->GetStudiomodel( pModel ), mdlcache );
	if ( !studioHdr.IsValid() )
		return;

	Activity vmLayerActivity = pWeapon->TranslateViewmodelActivity( vmActivity );

	// Find the reload animation.
	for ( int iSeq=0; iSeq < studioHdr.GetNumSeq(); iSeq++ )
	{
		mstudioseqdesc_t *pSeq = &studioHdr.pSeqdesc( iSeq );
		
		if ( pSeq->activity == vmLayerActivity )
		{
			float poseParameters[MAXSTUDIOPOSEPARAM];
			memset( poseParameters, 0, sizeof( poseParameters ) );
			float cyclesPerSecond = Studio_CPS( &studioHdr, *pSeq, iSeq, poseParameters );

			// Now read out all the sound events with their timing
			for ( int iEvent=0; iEvent < pSeq->numevents; iEvent++ )
			{
				mstudioevent_t *pEvent = pSeq->pEvent( iEvent );
				
				if ( pEvent->event == CL_EVENT_SOUND )
				{
					CCSSoundEvent event;
					event.m_SoundName = pEvent->options;
					event.m_flEventTime = gpGlobals->curtime + pEvent->cycle / cyclesPerSecond;
					m_SoundEvents.AddToTail( event );
				}
			}

			break;
		}
	}	
}

void C_CSPlayer::DoAnimationEvent( PlayerAnimEvent_t event, int nData )
{
	if ( event == PLAYERANIMEVENT_ATTACK_GRENADE )
	{
		// Let the server handle this event. It will update m_iThrowGrenadeCounter and the client will
		// pick up the event in CCSPlayerAnimState.
	}
	else
	{
		m_PlayerAnimState->DoAnimationEvent( event, nData );
	}
}

void C_CSPlayer::CreateSplashes( bool running, bool leftFoot, bool placeOnGround, Vector *footOrigin, bool *footInWater, bool *kneeInWater )
{
	bool kneesInWater, feetInWater;
	switch( GetWaterLevel() )
	{
	case WL_NotInWater:	default:	feetInWater = kneesInWater = false; break;
	case WL_Feet:					feetInWater = true; kneesInWater = false; break;
	case WL_Waist: case WL_Eyes:	feetInWater = kneesInWater = true; break;			
	}

	// If we're not on the ground, don't draw splashes for footsteps
	if ( !(GetFlags() & FL_ONGROUND) && !placeOnGround )	
	{
		kneesInWater = feetInWater = 0;
	}

	if ( footInWater )
	{
		*footInWater = feetInWater;
	}

	if ( kneeInWater )
	{
		*kneeInWater = kneesInWater;
	}

	if ( !feetInWater && !kneesInWater )
	{
		if ( footOrigin )
		{
			*footOrigin = GetAbsOrigin();
		}
		return;
	}
	Vector origin;
	QAngle footAngles;
	int footAttachmentIndex = leftFoot ? m_leftFootAttachment : m_rightFootAttachment;
	GetAttachment( footAttachmentIndex, origin, footAngles );
	origin.z = GetAbsOrigin().z;

	// jumping treats the feet as if they're on the ground, since the event can happen after we leave the ground.
	if ( placeOnGround )
	{
		trace_t tr;
		UTIL_TraceLine( origin, origin + Vector( 0, 0, -64 ), PlayerSolidMask(), this, COLLISION_GROUP_PLAYER, &tr );
		if ( tr.DidHitWorld() )
		{
			origin.z = tr.endpos.z;
		}
	}

	if( feetInWater )
	{
		CEffectData data;

		//trace up from foot position to the water surface
		trace_t tr;
		Vector vecTrace(0,0,1024);
		UTIL_TraceLine( origin, origin + vecTrace, MASK_WATER, NULL, COLLISION_GROUP_NONE, &tr );
		if ( tr.fractionleftsolid )
		{
			data.m_vOrigin = origin + (vecTrace * tr.fractionleftsolid);
		}
		else
		{
			data.m_vOrigin = origin;
		}

		data.m_vNormal = Vector( 0,0,1 );

#ifndef TERROR
		if ( running )
		{
			//run splash
			data.m_flScale = random->RandomFloat( 4.0f, 5.0f );
			DispatchEffect( "watersplashquiet", data );
		}
		else
		{
			//walk ripple
			data.m_flScale = random->RandomFloat( 4.0f, 7.0f );
			DispatchEffect( "waterripple", data );
		}
#endif
	}

	if ( footOrigin )
	{
		*footOrigin = origin;
	}
}

void C_CSPlayer::FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	switch ( event )
	{
	case AE_FOOTSTEP_LEFT:
	case AE_FOOTSTEP_RIGHT:
	case 7001:	// old-style
	case 7002:	// old-style
		{
			if ( !( GetFlags() & FL_ONGROUND ) )
			{
				return;
			}

			bool isLeftFoot = (event == AE_FOOTSTEP_LEFT);
			if ( ( event == 7001 || event == 7002 ) && (options && *options == 'l') )
			{
				isLeftFoot = true;
			}

			Vector vel = GetAbsVelocity();
			vel.z = 0;	// we only care about the XY movement - Z vel is free
			float speed = VectorLength( vel );
			bool isRunning = speed > GetWalkTopSpeed() + 10.0f;

			Vector footOrigin;
			bool footInWater;
			bool kneeInWater;
			CreateSplashes( isRunning, isLeftFoot, false, &footOrigin, &footInWater, &kneeInWater );

			PlayFootstepSound( footOrigin, isLeftFoot, footInWater, kneeInWater );
		}
		break;

	default:
		BaseClass::FireEvent( origin, angles, event, options );
	}
}


void C_CSPlayer::SetActivity( Activity eActivity )
{
	m_Activity = eActivity;
}


Activity C_CSPlayer::GetActivity() const
{
	return m_Activity;
}


const Vector& C_CSPlayer::GetRenderOrigin( void )
{
	if ( m_hRagdoll.Get() )
	{
		C_CSRagdoll *pRagdoll = (C_CSRagdoll*)m_hRagdoll.Get();
		if ( pRagdoll->IsInitialized() )
			return pRagdoll->GetRenderOrigin();
	}

	return BaseClass::GetRenderOrigin();
}


bool C_CSPlayer::Simulate( void )
{
#ifndef TERROR
	if( this != C_BasePlayer::GetLocalPlayer() )
	{
		// If we're in-eye spectating this player, we should use the fancy flashlight
		if ( GetLocalOrInEyeCSPlayer() == this )
		{
			if ( m_pFlashlightBeam )
			{
				ReleaseFlashlight();
			}

			UpdateFlashlight();
		}
		else if ( IsEffectActive( EF_DIMLIGHT ) && r_draw_flashlight_3rd_person.GetBool() && IsASurvivorTeam( GetTeamNumber() ) )
		{
			TurnOffFlashlight();	// turn off fancy flashlight

			// No flashlight for hidden survivors
			if ( GetRenderMode() == kRenderTransColor && GetRenderColor().a < 255 )
			{
				if ( m_pFlashlightBeam || m_pFlashlightEffect )
				{
					ReleaseFlashlight();
				}
				return;
			}

			if ( r_flashlight_use_particle_beam.GetInt() )
			{
				CWeaponCSBase *pWeapon = GetActiveCSWeapon();

				if ( !pWeapon )
					return;

				int iAttachment = pWeapon->LookupAttachment( "flashlight" );

				if ( iAttachment < 0 )
					return;

				Vector vecOrigin;
				QAngle dummy;
				pWeapon->GetAttachment( iAttachment, vecOrigin, dummy );

				Vector vForward;
				Vector vRight;
				Vector vUp;
				AngleVectors( dummy, &vForward, &vRight, &vUp );

				trace_t tr;
				UTIL_TraceLine( vecOrigin, vecOrigin + (vUp * 200), MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

				if ( !m_pFlashlightEffect )
				{
					m_pFlashlightEffect = ParticleProp()->Create( "flashlight_thirdperson", PATTACH_POINT_FOLLOW, iAttachment );
					ParticleProp()->AddControlPoint( m_pFlashlightEffect, 1, this, PATTACH_CUSTOMORIGIN );
					ParticleProp()->AddControlPoint( m_pFlashlightEffect, 2, this, PATTACH_CUSTOMORIGIN );
					m_pFlashlightEffect->SetControlPoint( 1, tr.startpos );
					m_pFlashlightEffect->SetControlPoint( 2, tr.endpos );
					m_pFlashlightEffect->SetControlPointForwardVector ( 1, vUp );
				}
				if ( m_pFlashlightEffect )
				{
					m_pFlashlightEffect->SetControlPoint( 1, tr.startpos );
					m_pFlashlightEffect->SetControlPoint( 2, tr.endpos );
					m_pFlashlightEffect->SetControlPointForwardVector ( 1, vUp );

					// Remove other type if it exists
					if ( m_pFlashlightBeam )
					{
						m_pFlashlightBeam->flags = 0;
						m_pFlashlightBeam->die = gpGlobals->curtime - 1;

						m_pFlashlightBeam = NULL;
					}
				}

			}
			else
			{

				QAngle eyeAngles = EyeAngles();
				Vector vForward;
				AngleVectors( eyeAngles, &vForward );

				int iAttachment = LookupAttachment( "muzzle_flash" );

				if ( iAttachment < 0 )
					return;

				Vector vecOrigin;
				QAngle dummy;
				GetAttachment( iAttachment, vecOrigin, dummy );

				trace_t tr;
				UTIL_TraceLine( vecOrigin, vecOrigin + (vForward * 200), MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

				if( !m_pFlashlightBeam )
				{

					BeamInfo_t beamInfo;
					beamInfo.m_nType = TE_BEAMPOINTS;
					beamInfo.m_vecStart = tr.startpos;
					beamInfo.m_vecEnd = tr.endpos;
					beamInfo.m_pszModelName = "particle/beam_smoke_01.vmt";
					beamInfo.m_pszHaloName = "sprites/glow01.vmt";
					beamInfo.m_flHaloScale = 3.0;
					beamInfo.m_flWidth = 4.0f;
					beamInfo.m_flEndWidth = 35.0f;
					beamInfo.m_flFadeLength = 300.0f;
					beamInfo.m_flAmplitude = 0;
					beamInfo.m_flBrightness = 40.0; 
					beamInfo.m_flSpeed = 0.0f;
					beamInfo.m_nStartFrame = 0.0;
					beamInfo.m_flFrameRate = 0.0;
					beamInfo.m_flRed = 255.0;
					beamInfo.m_flGreen = 255.0;
					beamInfo.m_flBlue = 255.0;
					beamInfo.m_nSegments = 8;
					beamInfo.m_bRenderable = true;
					beamInfo.m_flLife = 0.5;
					beamInfo.m_nFlags = FBEAM_FOREVER | FBEAM_ONLYNOISEONCE | FBEAM_HALOBEAM | FBEAM_SHADEOUT; //| FBEAM_NOTILE 

					m_pFlashlightBeam = beams->CreateBeamPoints( beamInfo );
				}

				if( m_pFlashlightBeam )
				{
					BeamInfo_t beamInfo;
					beamInfo.m_vecStart = tr.startpos;
					beamInfo.m_vecEnd = tr.endpos;
					beamInfo.m_flRed = 255.0;
					beamInfo.m_flGreen = 255.0;
					beamInfo.m_flBlue = 255.0;


					if ( m_pFlashlightEffect )
					{
						ParticleProp()->StopEmissionAndDestroyImmediately( m_pFlashlightEffect );
						m_pFlashlightEffect = NULL;
					}

					beams->UpdateBeamInfo( m_pFlashlightBeam, beamInfo );
					/* TERROR: turning off dlights on 3rd person flashlights for the demo
					dlight_t *el = effects->CL_AllocDlight( index );
					el->origin = tr.endpos;

					// TERROR: local player has a dlight on his viewmodel when the flashlight is on.
					// Don't draw one here if we're close to the main view origin to prevent conflicts.
					if ( tr.endpos.DistToSqr( MainViewOrigin() ) < 50.0f * 50.0f )
					{
					el->radius = 1; // needs to have a radius > 0 to cancel properly
					el->color.r = 0;
					el->color.g = 0;
					el->color.b = 0;
					}
					else
					{
					el->radius = 50; 
					el->color.r = 200;
					el->color.g = 200;
					el->color.b = 200;
					}
					el->die = gpGlobals->curtime + 0.1;
					*/
				}
			}
		}
		else
		{
			TurnOffFlashlight();	// turn off fancy flashlight
			ReleaseFlashlight();
		}
	}
#endif

	// Nightvision goggles help us see ultra-dark stuff in a small radius
#ifndef TERROR
	if ( this == GetLocalOrInEyeCSPlayer() )
	{
		if ( IsAlive() && m_flNightVisionAlpha > 1 )
		{
			dlight_t *el = effects->CL_AllocDlight( index );
			el->origin = EyePosition();
			el->radius = m_iNightVisionScale * 2; 
			el->color.r = 2;
			el->color.g = 2;
			el->color.b = 2;
			el->die = gpGlobals->curtime + 0.1;
		}
	}
#endif
		
	BaseClass::Simulate();
	return true;
}

void C_CSPlayer::ReleaseFlashlight( void )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

#ifndef TERROR
	if( m_pFlashlightBeam )
	{
		m_pFlashlightBeam->flags = 0;
		m_pFlashlightBeam->die = gpGlobals->curtime - 1;

		m_pFlashlightBeam = NULL;
	}
#endif

	if ( m_pFlashlightEffect[nSlot] )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_pFlashlightEffect[nSlot] );
		m_pFlashlightEffect[nSlot] = NULL;
	}
	if ( m_pFlashlightEffectFP[nSlot] )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_pFlashlightEffectFP[nSlot] );
		m_pFlashlightEffectFP[nSlot] = NULL;
	}
}

void C_CSPlayer::ImpactTrace( trace_t *pTrace, int iDamageType, char *pCustomImpactName )
{
	static ConVar *violence_hblood = cvar->FindVar( "violence_hblood" );
	if ( violence_hblood && !violence_hblood->GetBool() )
		return;

	BaseClass::ImpactTrace( pTrace, iDamageType, pCustomImpactName );
}


//-----------------------------------------------------------------------------
void C_CSPlayer::CalcObserverView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov )
{
	/**
	 * TODO: Fix this!
	// CS:S standing eyeheight is above the collision volume, so we need to pull it
	// down when we go into close quarters.
	float maxEyeHeightAboveBounds = VEC_VIEW.z - VEC_HULL_MAX.z;
	if ( GetObserverMode() == OBS_MODE_IN_EYE &&
		maxEyeHeightAboveBounds > 0.0f &&
		GetObserverTarget() &&
		GetObserverTarget()->IsPlayer() )
	{
		const float eyeClearance = 12.0f; // eye pos must be this far below the ceiling

		C_CSPlayer *target = ToCSPlayer( GetObserverTarget() );

		Vector offset = eyeOrigin - GetAbsOrigin();

		Vector vHullMin = VEC_HULL_MIN;
		vHullMin.z = 0.0f;
		Vector vHullMax = VEC_HULL_MAX;

		Vector start = GetAbsOrigin();
		start.z += vHullMax.z;
		Vector end = start;
		end.z += eyeClearance + VEC_VIEW.z - vHullMax.z;

		vHullMax.z = 0.0f;

		Vector fudge( 1, 1, 0 );
		vHullMin += fudge;
		vHullMax -= fudge;

		trace_t trace;
		Ray_t ray;
		ray.Init( start, end, vHullMin, vHullMax );
		UTIL_TraceRay( ray, MASK_PLAYERSOLID, target, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );

		if ( trace.fraction < 1.0f )
		{
			float est = start.z + trace.fraction * (end.z - start.z) - GetAbsOrigin().z - eyeClearance;
			if ( ( target->GetFlags() & FL_DUCKING ) == 0 && !target->GetFallVelocity() && !target->IsDucked() )
			{
				offset.z = est;
			}
			else
			{
				offset.z = min( est, offset.z );
			}
			eyeOrigin.z = GetAbsOrigin().z + offset.z;
		}
	}
	*/

	BaseClass::CalcObserverView( eyeOrigin, eyeAngles, fov );
}

//-------------------------------------------------------------------------------------------------
/**
* Someone wants to know if we have a progress bar running right now.
*/
bool C_CSPlayer::IsProgressBarActive( void ) const
{
	if( m_flProgressBarDuration <= 0 )
		return false;//the old check

	return true;
}

void C_CSPlayer::PreThink()
{
	BaseClass::PreThink();

	ResetMaxSpeed();
}
