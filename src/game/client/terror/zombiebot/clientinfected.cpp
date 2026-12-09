// ClientInfected.cpp
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "clientinfected.h"
#include "terrorshared.h"
#include "npcevent.h"
#include "eventlist.h"
#include "effect_dispatch_data.h"	//for water ripple / splash effect
#include "clientterrorplayer.h"
#include "model_types.h"
#include "abilities/baseability.h"
#include "shaderapi/ishaderapi.h"
#include "dt_utlvector_recv.h"
#include "animation.h"
#include "activitylist.h"
#include "engine/ivdebugoverlay.h"
#include "fmtstr.h"
#include "infectedragdoll.h"
#include "ragdoll_interface.h"
#include "infectedwoundrenderdata.h"
#include "toolframework/itoolframework.h"
#include "toolframework_client.h"
#include "weapons/meleeweaponinfo.h"
#include "tier1/miniprofiler_hash.h"
#include "tier0/vprof.h"
#include "videocfg/videocfg.h"

#if defined(_X360) && !defined(_CERT)
#include "pix.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// needs to be globally precached
PRECACHE_REGISTER_BEGIN( GLOBAL, PrecacheInfected )
PRECACHE( MATERIAL, "models/infected/common/L4D2/ci_shadowbuild" )
PRECACHE_REGISTER_END()

extern ConVar ZombieAvoidTeammates;
extern ConVar cl_showanimstate;
extern int GetRagdollVersion();
ConVar z_debug_infected_anim( "z_debug_infected_anim", "0" );
ConVar NextBotStop( "nb_stop", "0", FCVAR_CHEAT | FCVAR_REPLICATED, "Stop all NextBots" );
ConVar z_infected_decals( "z_infected_decals", "0" );
ConVar z_mob_simple_shadows( "z_mob_simple_shadows", IsX360() ? "2" : "0", 0, "Control shadow quality on mobs: 0 - full shadows, 1 - blobby, 2 - no shadows" );
ConVar z_infected_shadows( "z_infected_shadows", "1" );
ConVar z_infected_gib_count( "z_infected_gib_count", IsX360() ? "0" : "1" );
ConVar z_infected_gib_min_speed( "z_infected_gib_min_speed", "300" );
ConVar z_infected_gib_max_speed( "z_infected_gib_max_speed", "500" );
ConVar z_atomize_gibbed_limbs_probability("z_atomize_gibbed_limbs_probability", "100");
ConVar z_burn_effect_duration( "z_burn_effect_duration", "10.0f", FCVAR_CHEAT );
ConVar z_burn_effect_strength( "z_burn_effect_strength", "0.6f", FCVAR_CHEAT );
ConVar z_wound_particles( "z_wound_particles", "1", FCVAR_CHEAT );
extern ConVar z_infected_damage_cutouts;


static int s_nHeadGibEffect;

PRECACHE_REGISTER_BEGIN( GLOBAL, C_Infected )
PRECACHE_INDEX( PARTICLE_SYSTEM, "blood_gib_1", s_nHeadGibEffect );
PRECACHE_REGISTER_END()


ConVar z_gibs_per_frame( "z_gibs_per_frame", "2", FCVAR_CHEAT );

ConVar z_wound_offset_enabled( "z_wound_offset_enabled", "0", FCVAR_CHEAT );
Vector g_vCommonInfectedRootBoneOffset( 0.0f, 38.034f, 0.0f );	// If I make this const as it should be I can't extern it in infectedragdoll.cpp

ConVar z_infected_burn_strength( "z_infected_burn_strength", "0.9", FCVAR_CHEAT );

#define L4D_FRUSTUM_FOOTSLIP_DISTANCE2		(512.0f*512.0f)

int C_Infected::s_gibsToCreate;
int C_Infected::s_gibFrame;

//--------------------------------------------------------------------------------------------------------
C_InfectedAnimationLayer::C_InfectedAnimationLayer()
{
	Reset();
}


//--------------------------------------------------------------------------------------------------------
void C_InfectedAnimationLayer::Reset( void )
{
	m_nSequence = 0;
	m_flStartTime = 0.0f;
	m_flReceivedStartTime = 0.0f;
	m_nOrder = C_Infected::MAX_CLIENT_ANIMATED_LAYERS;
	m_bLooping = false;
	m_nLayerIndex = 0;
	m_owner = NULL;
}


//--------------------------------------------------------------------------------------------------------
int C_InfectedAnimationLayer::Debug( C_Infected *infected, CStudioHdr *hdr, C_AnimationLayer *targetLayer, int layerIndex, int line )
{
	if ( cl_showanimstate.GetInt() == infected->entindex() )
	{
		engine->Con_NPrintf( line++, "%s(%d) / seq %d, cycle %f, weight %f, fadeout %f, order %d",
			ActivityList_NameForIndex( m_activity ), m_nSequence, (int)targetLayer->GetSequence(), 
			(float)targetLayer->GetCycle(), (float)targetLayer->GetWeight(), (float)targetLayer->GetFadeout( gpGlobals->curtime ), (int)targetLayer->GetOrder() );
	}

	return line;
}


//--------------------------------------------------------------------------------------------------------
void C_InfectedAnimationLayer::Update( C_Infected *infected, CStudioHdr *hdr, C_AnimationLayer *targetLayer, int layerIndex )
{
	if ( m_nOrder >= C_Infected::MAX_CLIENT_ANIMATED_LAYERS )
	{
		m_bChanged = false;
		targetLayer->Reset();
		targetLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
		return;
	}

	if ( !m_bChanged )
	{
		if ( m_nSequence < 0 || m_nSequence >= hdr->GetNumSeq() )
		{
			m_bChanged = false;
			targetLayer->Reset();
			targetLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
			return;
		}

		float deltaT = gpGlobals->curtime - m_flStartTime;
		float cycleRate = infected->GetSequenceCycleRate( hdr, m_nSequence );
		float cycle = deltaT * cycleRate;
		if ( cycle >= 1.0f )
		{
			if ( !m_bLooping )
			{
				m_bChanged = false;
				targetLayer->Reset();
				targetLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
				m_nOrder = C_BaseAnimatingOverlay::MAX_OVERLAYS;
				return;
			}
			else
			{
				cycle = cycle - (int)cycle;
			}
		}

		targetLayer->SetOrder( layerIndex );
		targetLayer->SetCycle( cycle );

		float fadeoutScale = (targetLayer->m_flLayerFadeOuttime > 0.0f) ? targetLayer->GetFadeout( gpGlobals->curtime ) : 1.0f;
		if ( fadeoutScale <= 0 )
		{
			m_bChanged = false;
			targetLayer->Reset();
			targetLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
			m_nOrder = C_BaseAnimatingOverlay::MAX_OVERLAYS;
			return;
		}

		mstudioseqdesc_t &seqdesc = hdr->pSeqdesc( m_nSequence );
		if ( !(seqdesc.flags & STUDIO_SNAP) )
		{
			float duration = infected->SequenceDuration( hdr, m_nSequence );
			float elapsed = duration * cycle;
			float durationToFade = duration;

			if ( m_bLooping && (gpGlobals->curtime - m_flStartTime) > duration * 0.5f )
			{
				targetLayer->SetWeight( fadeoutScale );
			}
			else if ( elapsed < seqdesc.fadeintime )
			{
				// initial ramp up
				targetLayer->SetWeight( (1.0f - ( seqdesc.fadeintime - elapsed ) / seqdesc.fadeintime) * fadeoutScale );
			}
			else if ( durationToFade - elapsed < seqdesc.fadeouttime )
			{
				// fade out
				targetLayer->SetWeight( (1.0f - ( seqdesc.fadeouttime - durationToFade + elapsed ) / seqdesc.fadeouttime) * fadeoutScale );
			}
			else
			{
				targetLayer->SetWeight( fadeoutScale );
			}
		}
		else
		{
			targetLayer->SetWeight( fadeoutScale );
		}
		return;
	}

	m_bChanged = false;

	m_activity = (Activity)::GetSequenceActivity( hdr, m_nSequence );
	targetLayer->SetSequence( m_nSequence );
	targetLayer->SetPrevCycle( 0.0f );
	targetLayer->SetWeight( 1.0f );
	targetLayer->SetOrder( m_nOrder );
	targetLayer->SetPlaybackRate( 1.0f );
	targetLayer->SetCycle( 0.0f );
	targetLayer->m_flLayerAnimtime = 0.0f;
	targetLayer->m_flLayerFadeOuttime = 0.0f;
}


//--------------------------------------------------------------------------------------------------------
void RecvProxy_InfectedLayerSequence( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_InfectedAnimationLayer *layer = (C_InfectedAnimationLayer *)pStruct;
	if ( pData->m_Value.m_Int == layer->m_nSequence )
		return;

	if ( pData->m_Value.m_Int == 0 )
	{
		C_AnimationLayer *animLayer = layer->m_owner->GetAnimOverlay(layer->m_nLayerIndex);
		if ( layer->m_nOrder < C_Infected::MAX_CLIENT_ANIMATED_LAYERS )
		{
			if ( animLayer && animLayer->m_flLayerFadeOuttime == 0.0f )
			{
				animLayer->m_flLayerAnimtime = gpGlobals->curtime;
				animLayer->m_flLayerFadeOuttime = 0.3f;
			}
		}
	}
	else
	{
		RecvProxy_Int32ToInt32( pData, pStruct, pOut );
		layer->m_bChanged = true;
	}
}


//--------------------------------------------------------------------------------------------------------
void RecvProxy_InfectedLayerStartTime( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_InfectedAnimationLayer *layer = (C_InfectedAnimationLayer *)pStruct;

	// ignore dupes
	if ( layer->m_flReceivedStartTime == pData->m_Value.m_Float )
		return;

	layer->m_bChanged = true;

	// If we haven't been dormant recently, treat the layer as starting *NOW*, not +/- a fraction of a second.
	if ( layer->m_owner->GetLastDormantTime() + 1.0f < gpGlobals->curtime )
	{
		layer->m_flStartTime = gpGlobals->curtime;
	}
	else
	{
		RecvProxy_FloatToFloat( pData, pStruct, pOut );
	}

	layer->m_flReceivedStartTime = pData->m_Value.m_Float;
}


//--------------------------------------------------------------------------------------------------------
void RecvProxy_InfectedLayerOrder( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_InfectedAnimationLayer *layer = (C_InfectedAnimationLayer *)pStruct;
	if ( layer->m_nOrder ==	 pData->m_Value.m_Int )
		return;

	if ( pData->m_Value.m_Int >= C_Infected::MAX_CLIENT_ANIMATED_LAYERS )
	{
		C_AnimationLayer *animLayer = layer->m_owner->GetAnimOverlay(layer->m_nLayerIndex);
		if ( layer->m_nOrder < C_Infected::MAX_CLIENT_ANIMATED_LAYERS )
		{
			if ( animLayer && animLayer->m_flLayerFadeOuttime == 0.0f )
			{
				animLayer->m_flLayerAnimtime = gpGlobals->curtime;
				animLayer->m_flLayerFadeOuttime = 0.5f;
			}
		}
		else
		{
			RecvProxy_Int32ToInt32( pData, pStruct, pOut );
			layer->m_bChanged = true;
		}
	}
	else
	{
		RecvProxy_Int32ToInt32( pData, pStruct, pOut );
		layer->m_bChanged = true;
	}
}


//--------------------------------------------------------------------------------------------------------
BEGIN_RECV_TABLE_NOBASE( C_InfectedAnimationLayer, DT_InfectedAnimationLayer )
	RecvPropInt(	RECVINFO(m_nSequence), 0, RecvProxy_InfectedLayerSequence ),
	RecvPropFloat(	RECVINFO(m_flStartTime), 0, RecvProxy_InfectedLayerStartTime ),
	RecvPropInt(	RECVINFO(m_nOrder), 0, RecvProxy_InfectedLayerOrder ),
	RecvPropBool( RECVINFO( m_bLooping ) ),
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
void ResizeClientAnimatedOverlaysCallback( void *pStruct, int offsetToUtlVector, int len )
{
	C_Infected *pEnt = (C_Infected*)pStruct;
	CUtlVector < C_InfectedAnimationLayer > *pVec = &pEnt->m_clientAnimatedOverlay;
	Assert( (char*)pVec - (char*)pEnt == offsetToUtlVector );

	int oldLen = pVec->Count();
	pVec->SetSize( len );
	pEnt->SetNumAnimOverlays( len );	// doesn't set up m_iv_AnimOverlay - we're not interpolating the overlays

	for ( int i=0; i<pVec->Count(); ++i )
	{
		if ( i >= oldLen )
		{
			(*pVec)[i].Reset();
		}
		(*pVec)[i].m_owner = pEnt;
		(*pVec)[i].m_nLayerIndex = i;
	}
}


//--------------------------------------------------------------------------------------------------------
void RecvProxy_SequenceStartTime( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	C_Infected *infected = (C_Infected *)pStruct;
	float oldStartTime = infected->GetSequenceStartTime();

	RecvProxy_FloatToFloat( pData, pStruct, pOut );

	if ( oldStartTime != infected->GetSequenceStartTime() )
	{
		infected->OnSequenceStartTimeChanged();
	}
}


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT( C_Infected, DT_Infected, Infected )
#ifdef INFECTED_CLIENT_SIDE_ANIMATION
	RecvPropUtlVector(
		RECVINFO_UTLVECTOR_SIZEFN( m_clientAnimatedOverlay, ResizeClientAnimatedOverlaysCallback ),
		C_Infected::MAX_CLIENT_ANIMATED_LAYERS,
		RecvPropDataTable(NULL, 0, 0, &REFERENCE_RECV_TABLE( DT_InfectedAnimationLayer ) ) ),

	RecvPropInt( RECVINFO( m_fFlags ) ),
	RecvPropInt( RECVINFO( m_nWaterLevel ) ),

	RecvPropFloat( RECVINFO( m_sequenceStartTime ), 0, RecvProxy_SequenceStartTime ),
	RecvPropEHandle( RECVINFO( m_clientLookatTarget ) ),
	RecvPropFloat( RECVINFO( m_clientLeanYaw ) ),
#endif // INFECTED_CLIENT_SIDE_ANIMATION

	RecvPropVectorXY( RECVINFO_NAME( m_vecNetworkOrigin, m_vecOrigin ), 0, C_BaseEntity::RecvProxy_CellOriginXY ),
	RecvPropFloat( RECVINFO_NAME( m_vecNetworkOrigin[2], m_vecOrigin[2] ), 0, C_BaseEntity::RecvProxy_CellOriginZ ),

	RecvPropFloat( RECVINFO_NAME( m_angNetworkAngles[0], m_angRotation[0] ) ),
	RecvPropFloat( RECVINFO_NAME( m_angNetworkAngles[1], m_angRotation[1] ) ),
	RecvPropFloat( RECVINFO_NAME( m_angNetworkAngles[2], m_angRotation[2] ) ),
	RecvPropVector( RECVINFO( m_gibbedLimbForce ) ),
	RecvPropInt( RECVINFO( m_originalBody ) ),
	RecvPropBool( RECVINFO( m_mobRush ) ),
	RecvPropBool( RECVINFO( m_bIsBurning ) ),
	RecvPropInt( RECVINFO( m_iRequestedWound1 ) ),
	RecvPropInt( RECVINFO( m_iRequestedWound2 ) ),
	RecvPropInt( RECVINFO( m_nFallenFlags ) ),

END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
void C_Infected::OnSetDormant( bool bDormant )
{
	BaseClass::OnSetDormant( bDormant );
	if ( bDormant )
	{
		m_lastDormantTime = gpGlobals->curtime;

		for ( int i = 0 ; i < 2; i++)
		{
			if ( m_pGuts[i] )
			{
				m_pGuts[i]->AddEffects( EF_NODRAW );
			}
		}

		if ( m_pVisor )
		{
			m_pVisor->AddEffects( EF_NODRAW );
		}

		for ( int i=0; i < MAX_FALLEN_ITEMS; i++ )
		{
			if ( m_pFallenAttachments[i] )
			{
				m_pFallenAttachments[i]->AddEffects( EF_NODRAW );
			}

			if ( m_pFallenAttachmentPockets[i] )
			{
				m_pFallenAttachmentPockets[i]->AddEffects( EF_NODRAW );
			}
		}
	}
	else
	{
		for ( int i = 0 ; i < 2; i++)
		{
			if ( m_pGuts[i] )
			{
				m_pGuts[i]->RemoveEffects( EF_NODRAW );
			}
		}

		if ( m_pVisor )
		{
			m_pVisor->RemoveEffects( EF_NODRAW );
		}

		for ( int i=0; i < MAX_FALLEN_ITEMS; i++ )
		{
			if ( m_pFallenAttachments[i] )
			{
				m_pFallenAttachments[i]->RemoveEffects( EF_NODRAW );
			}

			if ( m_pFallenAttachmentPockets[i] )
			{
				m_pFallenAttachmentPockets[i]->RemoveEffects( EF_NODRAW );
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void C_Infected::PostDataUpdate( DataUpdateType_t updateType )
{
	BaseClass::PostDataUpdate( updateType );
	if ( UTIL_IsLowViolence() )
	{
		SetBody( m_originalBody );
	}
}

//--------------------------------------------------------------------------------------------------------
C_ClientRagdoll *C_Infected::CreateClientRagdoll( bool bRestoring )
{
	return static_cast<C_ClientRagdoll*>(new C_InfectedRagdoll( bRestoring ));
}

//--------------------------------------------------------------------------------------------------------
// NOTE: Use this convar to toggle whether we update our animation in UpdateClientSideAnimation or in 
//       Simulate.  It defaults to UpdateClientSideAnimation so we can avoid an extra call to
//       OnLatchInterpolatedVariables.  Once we determine this to be safe, we will delete the call in
//       Simulate.
//       
static ConVar cl_infected_animinsim( "cl_infected_animinsim", "0" );

//--------------------------------------------------------------------------------------------------------
void C_Infected::UpdateClientSideAnimation( void )
{
	if ( IsDormant() )
	{
		return;
	}

	if ( NextBotStop.GetBool() || (GetFlags() & FL_FROZEN) != 0 )
	{
		return;
	}

	// client-driven anim overlays don't seem to interpolate correctly, so we're not interpolating them, which
	// means they need to be set here.
	CStudioHdr *hdr = GetModelPtr();
	for ( int i=0; i<GetNumAnimOverlays() && i<m_clientAnimatedOverlay.Count(); ++i )
	{
		C_AnimationLayer *layer = GetAnimOverlay( i );
		m_clientAnimatedOverlay[i].Update( this, hdr, layer, i );
	}

	if ( cl_infected_animinsim.GetInt() == 0 )
	{
		bool bInFrustum = true;
		if ( TheClientNextBots().SetupInFrustumData() )
		{
			if ( !IsInFrustum() )
			{
				bInFrustum = false;
			}
		}

		HandleClientSideInfectedAnimations( false /*don't latch interpolated variables*/, bInFrustum );
	}

	BaseClass::UpdateClientSideAnimation();
}


//--------------------------------------------------------------------------------------------------------
bool C_Infected::Simulate( void )
{
	// Check to see if we are in the view frustum.  If not, don't simulate.
	Assert( !m_pRagdoll || ( m_iActiveWound1 == m_pRagdoll->GetActiveWound(0) && m_iActiveWound2 == m_pRagdoll->GetActiveWound(1) ) );

	// Check if we're in a new frame, and if so reset the global counter on gibs that can be created
	if ( s_gibFrame != gpGlobals->framecount )
	{
		bool bPerfCritical = m_mobRush && ( IsX360() || ( GetCPULevel() == CPU_LEVEL_LOW ) );

		s_gibsToCreate = bPerfCritical ? 1 : z_gibs_per_frame.GetInt();
		s_gibFrame = gpGlobals->framecount;
	}

	if ( m_bRemoveDecals )
	{
		modelrender->RemoveAllDecals( GetModelInstance() );
		m_bRemoveDecals = false;
	}

	bool bInFrustum = true;
	if ( TheClientNextBots().SetupInFrustumData() )
	{
		if ( !IsInFrustum() )
		{
			bInFrustum = false;
		}
	}

	// skipping this causes footstep sounds to be missed in favor of perf.  We shipped this way on x360, but fix on PC.
	if ( IsPC() || bInFrustum )
	{
		BaseClass::Simulate();
	}

	if ( m_nFallenFlags != FALLEN_FLAGS_NONE )
	{
		int iNumItems;
		sFallenAttachment *pAttachInfo;
		switch( GetGender() )
		{
		case GENDER_CEDA:
			iNumItems = MAX_CEDAGUY_ITEMS;
			pAttachInfo = gCEDAGuyAttachmentInfo;
			break;
		case GENDER_RIOT_CONTROL:
			iNumItems = MAX_RIOT_CONTROL_ITEMS;
			pAttachInfo = gRiotControlAttachmentInfo;
			break;
		case GENDER_FALLEN:
			iNumItems = MAX_FALLEN_ITEMS;
			pAttachInfo = gFallenAttachmentInfo;
			break;
		default:
			iNumItems = 0;
			pAttachInfo = NULL;
			break;
		}

		// Look for any items that our flags indicate we should have, but we don't.  Create them if so.
		for ( int i = 0; i < iNumItems; i++ )
		{
			if ( ( m_nFallenFlags & ( 1 << i ) ) && m_pFallenAttachments[i] == NULL && !m_bHasRagdolled )
			{
				int attachmentIndex = LookupAttachment( pAttachInfo[i].attachmentPoint );

				// Create the fallen object and attach it
				m_pFallenAttachments[i] = new C_BaseAnimating;
				m_pFallenAttachments[i]->InitializeAsClientEntity( pAttachInfo[i].modelName, false );
				m_pFallenAttachments[i]->SetParent( this, attachmentIndex );
				m_pFallenAttachments[i]->SetMoveType( MOVETYPE_NONE );
				m_pFallenAttachments[i]->AddSolidFlags( FSOLID_NOT_SOLID );
				m_pFallenAttachments[i]->SetLocalOrigin( vec3_origin );
				m_pFallenAttachments[i]->SetLocalAngles( vec3_angle );
				if ( IsDormant() )
				{
					m_pFallenAttachments[i]->AddEffects( EF_NODRAW );
				}

				// If it has a corresponding pocket, create and attach that too
				if ( pAttachInfo[i].pocketName[0] != 0 )
				{
					m_pFallenAttachmentPockets[i] = new C_BaseAnimating;
					m_pFallenAttachmentPockets[i]->InitializeAsClientEntity( pAttachInfo[i].pocketName, false );
					m_pFallenAttachmentPockets[i]->SetParent( this, attachmentIndex );
					m_pFallenAttachmentPockets[i]->SetMoveType( MOVETYPE_NONE );
					m_pFallenAttachmentPockets[i]->AddSolidFlags( FSOLID_NOT_SOLID );
					m_pFallenAttachmentPockets[i]->SetLocalOrigin( vec3_origin );
					m_pFallenAttachmentPockets[i]->SetLocalAngles( vec3_angle );
					if ( IsDormant() )
					{
						m_pFallenAttachmentPockets[i]->AddEffects( EF_NODRAW );
					}
				}
			}

			if ( m_pFallenAttachments[i] && !m_pFallenAttachments[i]->IsFollowingEntity() )
			{
				int attachmentIndex = LookupAttachment( gFallenAttachmentInfo[i].attachmentPoint );				
				m_pFallenAttachments[i]->SetParent( this, attachmentIndex );
				m_pFallenAttachments[i]->SetLocalOrigin( vec3_origin );
				m_pFallenAttachments[i]->SetLocalAngles( vec3_angle );
			}

			if ( m_pFallenAttachmentPockets[i] && !m_pFallenAttachmentPockets[i]->IsFollowingEntity() )
			{
				int attachmentIndex = LookupAttachment( gFallenAttachmentInfo[i].attachmentPoint );				
				m_pFallenAttachmentPockets[i]->SetParent( this, attachmentIndex );
				m_pFallenAttachmentPockets[i]->SetLocalOrigin( vec3_origin );
				m_pFallenAttachmentPockets[i]->SetLocalAngles( vec3_angle );
			}
		}
	}

	if ( IsEffectActive( EF_NODRAW ) )
	{
		if ( m_pGuts[0] ) m_pGuts[0]->AddEffects( EF_NODRAW );
		if ( m_pGuts[1] ) m_pGuts[1]->AddEffects( EF_NODRAW );
	}
	else
	{
		if ( m_pGuts[0] ) m_pGuts[0]->RemoveEffects( EF_NODRAW );
		if ( m_pGuts[1] ) m_pGuts[1]->RemoveEffects( EF_NODRAW );
	
	}

	if ( ( m_pVisor == NULL) && ( GetGender() == GENDER_CEDA || GetGender() == GENDER_RIOT_CONTROL ) && !m_bHasRagdolled )
	{
		m_pVisor = new C_BaseAnimating;

		switch( GetGender() )
		{
		case GENDER_CEDA:
			m_pVisor->InitializeAsClientEntity( "models/infected/cim_faceplate.mdl", false );
			break;

		case GENDER_RIOT_CONTROL:
			m_pVisor->InitializeAsClientEntity( "models/infected/cim_riot_faceplate.mdl", false );
			break;
		}
	}

	if ( m_pVisor && !m_pVisor->IsFollowingEntity() )
	{
		m_pVisor->FollowEntity( this );
	}


#ifdef INFECTED_CLIENT_SIDE_ANIMATION

	if ( NextBotStop.GetBool() || (GetFlags() & FL_FROZEN) != 0 )
	{
		return true;
	}

	if ( bInFrustum )
	{
		UpdateEyes();
	}

	// NOTE: Remove this if we find that we never need to set cl_infected_animinsim to 1
	if ( cl_infected_animinsim.GetInt() != 0 )
	{
		HandleClientSideInfectedAnimations( true /*latch interpolated values*/, bInFrustum );
	}

	EmitGibs( this, !m_bHasRagdolled );

	if ( m_bIsBurning && !m_burningTimer.HasStarted() && !UTIL_IsLowViolence() )
	{
		m_burningTimer.Start();
	}

#endif // INFECTED_CLIENT_SIDE_ANIMATION
	return true;
}


class CInfectedShadowMaterial : public CAutoGameSystem
{
public:
	virtual bool Init()
	{
		m_CIShadowBuildMaterial.Init( "models/infected/common/L4D2/ci_shadowbuild", TEXTURE_GROUP_OTHER );
		return true;
	}

	virtual void Shutdown()
	{
		m_CIShadowBuildMaterial.Shutdown();
	}

	IMaterial *GetMaterial() { return m_CIShadowBuildMaterial; }

protected:
	CMaterialReference m_CIShadowBuildMaterial;
};

static CInfectedShadowMaterial s_InfectedShadowMaterial;



//--------------------------------------------------------------------------------------------------------
C_Infected::C_Infected() : m_iv_clientLeanYaw("C_Infected:m_iv_clientLeanYaw")
{
	AddVar( &m_clientLeanYaw , &m_iv_clientLeanYaw, LATCH_SIMULATION_VAR );

	m_nNextPendingGibIndex = 0;
	m_gibbedLimbForce.Init();
	SetClassname( "infected" );
	m_mobRush = false;
	m_bIsBurning = false;
	m_burningTimer.Invalidate();
	m_sequenceStartTimeChanged = false;
	m_lastDormantTime = 0.0f;

	m_nSkinTint = RandomInt( 0, 7 );
	m_nColorTint = RandomInt( 8, 15 );
	m_nSheetIndex = RandomInt( 0, 3 );

	m_iRequestedWound1 = -1;
	m_iRequestedWound2 = -1;
	m_iActiveWound1 = -1;
	m_iActiveWound2 = -1;

	m_nFallenFlags = FALLEN_FLAGS_NONE;
	for ( int i = 0; i < MAX_FALLEN_ITEMS; i++ )
	{
		m_pFallenAttachments[i] = NULL;
		m_pFallenAttachmentPockets[i] = NULL;
	}

	m_bRemoveDecals = false;

	m_eyeAttachmentIndex = -1;
	m_moveXPoseParameter = -1;
	m_moveYPoseParameter = -1;
	m_bodyYawPoseParameter = -1;
	m_bodyPitchPoseParameter = -1;
	m_leanYawPoseParameter = -1;
	m_leanPitchPoseParameter = -1;

	if ( !z_infected_shadows.GetBool() )
	{
		ForceShadowCastType( true, SHADOWS_NONE );
	}

	m_pGuts[0] = NULL;
	m_pGuts[1] = NULL;
	for ( int i = 0; i < MAX_DAMAGE_CUTOUTS; i++ )
	{
		m_DamageCutoutData[i].bActive = false;
	}
	m_bWoundsEnabled = true;

	m_pVisor = NULL;

	m_bHasRagdolled = false;
}


//----------------------------------------------------------------------------
C_Infected::~C_Infected()
{
}

void C_Infected::Release()
{
	CEG_PROTECT_VIRTUAL( C_Infected_Release );

	for ( int i = 0 ; i < 2; i++)
	{
		if ( m_pGuts[i] )
		{
			UTIL_Remove( m_pGuts[i] );
			m_pGuts[i] = NULL;
		}
	}

	if ( m_pVisor )
	{
		UTIL_Remove( m_pVisor );
		m_pVisor = NULL;
	}

	for ( int i=0; i < MAX_FALLEN_ITEMS; i++ )
	{
		if ( m_pFallenAttachments[i] )
		{
			UTIL_Remove( m_pFallenAttachments[i] );
			m_pFallenAttachments[i] = NULL;
		}

		if ( m_pFallenAttachmentPockets[i] )
		{
			UTIL_Remove( m_pFallenAttachmentPockets[i] );
			m_pFallenAttachmentPockets[i] = NULL;
		}
	}

	BaseClass::Release();
}

IClientModelRenderable*	C_Infected::GetClientModelRenderable()
{ 
	// Cannot participate if it has a render clip plane
	Assert( GetRenderClipPlane() == NULL );
	return BaseClass::GetClientModelRenderable(); 
}

//--------------------------------------------------------------------------------------------------------

ConVar ZombieGibLimbDistance( "z_gib_limb_distance", "400", FCVAR_CHEAT, "Rifles and sniper rifles can dismember at this range" );
ConVar ZombieGibLimbDistanceZoomed( "z_gib_limb_distance_zoomed", "800", FCVAR_CHEAT, "Sniper rifles can dismember at this range when zoomed" );
ConVar ZombieWoundClientDisabled( "z_wound_client_disabled", "0", FCVAR_ARCHIVE | FCVAR_ARCHIVE_GAMECONSOLE );

void C_Infected::CheckForRequestedWound()
{
	if ( UTIL_IsLowViolence() || m_bWoundsEnabled == false || ZombieWoundClientDisabled.GetBool() )
	{
		return;
	}

	CUtlVector<sDamageCutoutInfo> &damageInfoArray = GetDamageCutoutInfoArray( GetGender() );

	// Don't allow slash wounds when we're in splitscreen mode
	if ( engine->IsSplitScreenActive() && ( GetRequestedWound(0) != -1 ) && ( damageInfoArray[ GetRequestedWound(0) ].m_Type & WOUND_SLASH ) )
	{
		return;
	}

	// If we have a new wound that's in-range, activate the cutout(s) and spawn and attach the guts
	if ( ( GetRequestedWound( 0 ) != GetActiveWound( 0 ) ) && ( GetRequestedWound( 0 ) >= 0 ) && ( GetRequestedWound( 0 ) < damageInfoArray.Count() ) )
	{
		// If we already had a wound, remove it
		if ( GetActiveWound( 0 ) != -1 )
		{
			ClearWound( 0 );
			ClearWound( 1 );
			SetSkin( GetSkin() - 1 );  // back to no-cutout skin
		}

		SetActiveWound( 0, GetRequestedWound( 0 ) );

		if ( GetRequestedWound( 0 ) != -1 )
		{
			for ( int iCutoutIndex = 0; iCutoutIndex < damageInfoArray[GetActiveWound( 0 )].m_nCutouts; iCutoutIndex++ )
			{
				// If it's a slash wound, use the slash cutout
				Vector4D vUvScaleBias;
				Vector2D vUvBiasPreClamp;
				if ( damageInfoArray[GetActiveWound( 0 )].m_Type & WOUND_SLASH )
				{
					vUvScaleBias = Vector4D( 0.5f, 1.0f, 0.5f, 0.0f );
					vUvBiasPreClamp = Vector2D( 0.75f, 0.5f );
				}
				else
				{
					vUvScaleBias = Vector4D( 0.5f, 1.0f, 0.0f, 0.0f );
					vUvBiasPreClamp = Vector2D( 0.5f, 0.5f );
				}

				SetDamageCutout( iCutoutIndex, 
					damageInfoArray[GetActiveWound( 0 )].m_MatData[iCutoutIndex].m_vCenter, 
					damageInfoArray[GetActiveWound( 0 )].m_MatData[iCutoutIndex].m_vLookat, 
					damageInfoArray[GetActiveWound( 0 )].m_MatData[iCutoutIndex].m_vUp, 
					damageInfoArray[GetActiveWound( 0 )].m_MatData[iCutoutIndex].m_vScale,
					vUvScaleBias, vUvBiasPreClamp );
			}

			//Msg("[%d] CLIENT activating wound %d\n", entindex(), GetRequestedWound( 0 ) );

			SetSkin( GetSkin() + 1 );  // skin with cutout is always base skin + 1

			C_Guts *pNewGuts = new C_Guts();
			pNewGuts->AddEffects( EF_NORECEIVESHADOW | EF_NOSHADOW );
			pNewGuts->InitializeAsClientEntity( damageInfoArray[ GetActiveWound( 0 ) ].m_pszModelname, false );
			pNewGuts->FollowEntity( this );
			SetGuts( 0, pNewGuts );

			bool bInFrustum = TheClientNextBots().SetupInFrustumData() && IsInFrustum();
			if ( bInFrustum )
			{
				RequestGib( GetActiveWound( 0 ) );
			}
		}
	}

	// Don't do secondary wounds during mob rushes if you're on the 360 or your CPU level is low
	if ( m_mobRush && ( IsX360() || ( GetCPULevel() == CPU_LEVEL_LOW ) ) )
		return;

	// Don't do secondary wounds when we're in splitscreen mode
	if ( engine->IsSplitScreenActive() )
		return;

	if ( GetRequestedWound( 1 ) != GetActiveWound( 1 ) && ( GetRequestedWound( 1 ) >= 0 ) && ( GetRequestedWound( 1 ) < damageInfoArray.Count() ) )
	{
		// If we already had a wound, remove it
		if ( GetActiveWound( 1 ) != -1 )
		{
			ClearWound( 1 );
		}

		SetActiveWound( 1, GetRequestedWound( 1 ) );

		if ( GetRequestedWound( 1 ) != -1 ) 
		{
			// If it's a slash wound, use the slash cutout
			Vector4D vUvScaleBias;
			Vector2D vUvBiasPreClamp;
			if ( damageInfoArray[GetActiveWound( 1 )].m_Type & WOUND_SLASH )
			{
				vUvScaleBias = Vector4D( 0.5f, 1.0f, 0.5f, 0.0f );
				vUvBiasPreClamp = Vector2D( 0.75f, 0.5f );
			}
			else
			{
				vUvScaleBias = Vector4D( 0.5f, 1.0f, 0.0f, 0.0f );
				vUvBiasPreClamp = Vector2D( 0.5f, 0.5f );
			}

			// Second wounds necessarily have only a single cutout
			SetDamageCutout( 1, 
				damageInfoArray[GetActiveWound( 1 )].m_MatData[0].m_vCenter, 
				damageInfoArray[GetActiveWound( 1 )].m_MatData[0].m_vLookat, 
				damageInfoArray[GetActiveWound( 1 )].m_MatData[0].m_vUp, 
				damageInfoArray[GetActiveWound( 1 )].m_MatData[0].m_vScale,
				vUvScaleBias, vUvBiasPreClamp );

			//Msg("[%d] CLIENT activating wound %d\n", GetRequestedWound( 1 ) );

			C_Guts *pNewGuts = new C_Guts();
			pNewGuts->AddEffects( EF_NOSHADOW | EF_NORECEIVESHADOW );
			pNewGuts->InitializeAsClientEntity( damageInfoArray[ GetActiveWound( 1 ) ].m_pszModelname, false );
			pNewGuts->FollowEntity( this );
			SetGuts( 1, pNewGuts );

			bool bInFrustum = TheClientNextBots().SetupInFrustumData() && IsInFrustum();
			if ( bInFrustum )
			{
				RequestGib( GetActiveWound( 1 ) );
			}
		}
	}
}

void C_Infected::SetActiveWound( int iWoundSlot, int iWoundIndex )
{
	if ( iWoundSlot == 0 )
		m_iActiveWound1 = iWoundIndex;
	else
		m_iActiveWound2 = iWoundIndex;

	m_bRemoveDecals = true;
}

void C_Infected::ClearWound( int iWoundSlot )
{
	if ( iWoundSlot == 0 )
	{
		for ( int i = 0; i < GetDamageCutoutInfoArray( GetGender() )[m_iActiveWound1].m_nCutouts; i++ )
		{
			m_DamageCutoutData[i].bActive = false;
		}	
		m_iActiveWound1 = -1;
	}
	else
	{
		m_DamageCutoutData[1].bActive = false;
		m_iActiveWound2 = -1;
	}

	if ( m_pGuts[iWoundSlot] )
	{
		UTIL_Remove( m_pGuts[iWoundSlot] );
		m_pGuts[iWoundSlot] = NULL;
	}
}

void C_Infected::SetDamageCutout( int iCutoutIndex, const Vector &vCenter, const Vector &vLookat, const Vector &vUp, const Vector &vScale, const Vector4D &vUvScaleBias,
								  const Vector2D &vUvBiasPreClamp )
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );

	m_DamageCutoutData[ iCutoutIndex ].bActive = true;
	m_DamageCutoutData[ iCutoutIndex ].vCenter = vCenter;
	m_DamageCutoutData[ iCutoutIndex ].vLookat = vLookat;
	m_DamageCutoutData[ iCutoutIndex ].vUp = vUp;
	m_DamageCutoutData[ iCutoutIndex ].vScale = vScale;
	m_DamageCutoutData[ iCutoutIndex ].vUvScaleBias = vUvScaleBias;
	m_DamageCutoutData[ iCutoutIndex ].vUvBiasPreClamp = vUvBiasPreClamp;
}

bool C_Infected::IsDamageCutoutActive( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );
	return m_DamageCutoutData[ iCutoutIndex ].bActive;
}

const Vector &C_Infected::GetDamageCutoutCenter( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );

	return m_DamageCutoutData[ iCutoutIndex ].vCenter;
}

const Vector &C_Infected::GetDamageCutoutLookat( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );

	return m_DamageCutoutData[ iCutoutIndex ].vLookat;
}

const Vector &C_Infected::GetDamageCutoutUp( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );

	return m_DamageCutoutData[ iCutoutIndex ].vUp;
}

const Vector &C_Infected::GetDamageCutoutScale( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );

	return m_DamageCutoutData[ iCutoutIndex ].vScale;
}

const Vector4D &C_Infected::GetDamageCutoutUvScaleBias( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );

	return m_DamageCutoutData[ iCutoutIndex ].vUvScaleBias;
}

const Vector2D &C_Infected::GetDamageCutoutUvBiasPreClamp( int iCutoutIndex ) const
{
	AssertMsg1( iCutoutIndex >= 0 && iCutoutIndex < MAX_DAMAGE_CUTOUTS, "Attempt to access out-of-bounds Damage Cutout index: ", iCutoutIndex );

	return m_DamageCutoutData[ iCutoutIndex ].vUvBiasPreClamp;
}

//--------------------------------------------------------------------------------------------------------
bool C_Infected::ShouldCollide( int collisionGroup, int contentsMask ) const
{
	if ( ( collisionGroup == COLLISION_GROUP_PLAYER_MOVEMENT ) && ZombieAvoidTeammates.GetBool() )
	{
		if ( !( contentsMask & CONTENTS_SURVIVOR ) )
		{
			return false;
		}
	}

	return BaseClass::ShouldCollide( collisionGroup, contentsMask );
}


//--------------------------------------------------------------------------------------------------------
unsigned int C_Infected::PhysicsSolidMaskForEntity( void ) const
{
	return MASK_SOLID | CONTENTS_IGNORE_GHOSTS;
}


//--------------------------------------------------------------------------------------------------------
int FindBone( CStudioHdr *hdr, const char *boneName )
{
	for ( int i=0; i<hdr->numbones(); ++i )
	{
		const mstudiobone_t *bone = hdr->pBone( i );
		if ( FStrEq( boneName, bone->pszName() ) )
		{
			return i;
		}
	}

	return -1;
}


IMaterial *C_Infected::GetShadowDrawMaterial()
{
	bool bWounded = IsDamageCutoutActive( 0 ) || IsDamageCutoutActive( 1 );
	return bWounded ? s_InfectedShadowMaterial.GetMaterial() : NULL;
}

//----------------------------------------------------------------------------
// Computes stencil settings
//----------------------------------------------------------------------------
bool C_Infected::ComputeStencilState( ShaderStencilState_t *pStencilState )
{
	return false;
}

//----------------------------------------------------------------------------
// Computes wound render data for the model fast path
//----------------------------------------------------------------------------
bool C_Infected::ComputeWoundRenderData( InfectedWoundRenderData_t *pData )
{
	if ( UTIL_IsLowViolence() || !z_infected_damage_cutouts.GetBool() )
	{
		return false;
	}

	CheckForRequestedWound();

	if ( !IsDamageCutoutActive( 0 ) && !IsDamageCutoutActive( 1 ) )
	{
		// no wound
		return false;
	}

	Vector offset = z_wound_offset_enabled.GetBool() ? g_vCommonInfectedRootBoneOffset : Vector(0,0,0);

	// If we have a cutout active, always update the material parameters
	for ( int iCutoutIndex = 0; iCutoutIndex < MAX_DAMAGE_CUTOUTS; iCutoutIndex++ )
	{
		if ( IsDamageCutoutActive( iCutoutIndex ) )
		{
			pData->m_ellipsoidCenter[ iCutoutIndex ] = GetDamageCutoutCenter( iCutoutIndex ) - offset;
			pData->m_ellipsoidLookAt[ iCutoutIndex ] = GetDamageCutoutLookat( iCutoutIndex );
			pData->m_ellipsoidUp[ iCutoutIndex ] = GetDamageCutoutUp( iCutoutIndex );
			pData->m_ellipsoidScale[ iCutoutIndex ] = GetDamageCutoutScale( iCutoutIndex );
			pData->m_ellipsoidUvScaleBias[ iCutoutIndex ] = GetDamageCutoutUvScaleBias( iCutoutIndex );
			pData->m_ellipsoidUvBiasPreClamp[ iCutoutIndex ] = GetDamageCutoutUvBiasPreClamp( iCutoutIndex );

			if ( iCutoutIndex == 1 )
			{
				if ( GetActiveWound( 1 ) != -1 )
				{
					// we have a real 2nd wound with a ragged edge
					pData->m_bEllipsoid2IsCleanCull = false;
				}
				else
				{
					// this cutout is the secondary clean cull ellipsoid for the first wound
					pData->m_bEllipsoid2IsCleanCull = true;
				}
			}
		}
		else
		{
			// If the cutout isn't active, just copy the values from the 1st one.
			pData->m_ellipsoidCenter[ iCutoutIndex ] = GetDamageCutoutCenter( 0 ) - offset;
			pData->m_ellipsoidLookAt[ iCutoutIndex ] = GetDamageCutoutLookat( 0 );
			pData->m_ellipsoidUp[ iCutoutIndex ] = GetDamageCutoutUp( 0 );
			pData->m_ellipsoidScale[ iCutoutIndex ] = GetDamageCutoutScale( 0 );
			pData->m_ellipsoidUvScaleBias[ iCutoutIndex ] = GetDamageCutoutUvScaleBias( 0 );
			pData->m_ellipsoidUvBiasPreClamp[ iCutoutIndex ] = GetDamageCutoutUvBiasPreClamp( 0 );

			// Make sure we set the cutout type a ragged texture cutout for disabled 2nd ellipsoids
			if ( iCutoutIndex == 1 )
			{
				pData->m_bEllipsoid2IsCleanCull = false;
			}
		}
	}
	return true;
}

//----------------------------------------------------------------------------
// Handles randomly setting m_flCycle for client-side infected animation so
// the melee attacks don't look like synchronized swimming.
//----------------------------------------------------------------------------
void C_Infected::HandleClientSideInfectedAnimations( bool bLatchInterpolatedVariables, bool bInFrustum )
{
	if ( bInFrustum )
	{
		UpdateBody();
	}
	else
	{
		// Slam to something reasonable instead of tracking velocity and adjusting constantly while out of the frustum
		SetPlaybackRate( 1.0f );
	}

	CStudioHdr *hdr = GetModelPtr();

	if ( bInFrustum )
	{
		int line = 30;
		if ( hdr && cl_showanimstate.GetInt() == entindex() )
		{
			// pose params
			for ( int i=0; i<hdr->GetNumPoseParameters(); ++i )
			{
				const mstudioposeparamdesc_t &pose = hdr->pPoseParameter( i );
				float minValue = pose.start;
				float maxValue = pose.end;
				const char *poseName = pose.pszName();
				float currentValue = GetPoseParameter( i );
				currentValue = maxValue * currentValue + minValue * ( 1 - currentValue );

				engine->Con_NPrintf( line++, "%s: %f", poseName, currentValue );
			}

			// main sequence
			engine->Con_NPrintf( line++, "%s(%d) cycle %f", ActivityList_NameForIndex( m_mainActivity ), GetSequence(), GetCycle() );

			// anim layers
			for ( int i=0; i<GetNumAnimOverlays() && i<m_clientAnimatedOverlay.Count(); ++i )
			{
				C_AnimationLayer *layer = GetAnimOverlay( i );
				line = m_clientAnimatedOverlay[i].Debug( this, hdr, layer, i, line );
			}
		}

		if ( z_debug_infected_anim.GetBool() )
		{
			// Debugging aid - if you've got one infected in the map, z_debug_infected_anim sets up server hitboxes and client debugging info
			static ConVarRef sv_showhitboxes( "sv_showhitboxes" );
			cl_showanimstate.SetValue( entindex() );

			static ConVarRef z_debug_infected_server_anim( "z_debug_infected_server_anim" );
			z_debug_infected_server_anim.SetValue( entindex() );

			static ConVarRef ZombieDebug( "z_debug" );
			if ( !ZombieDebug.GetBool() )
			{
				ZombieDebug.SetValue( 1 );
			}

			if ( z_debug_infected_anim.GetInt() > 1 )
			{
				sv_showhitboxes.SetValue( entindex() );
			}
		}
	}

	// manual loop for main sequence - should always loop even if sequence isn't marked as looping.
	if ( !m_sequenceStartTimeChanged && IsSequenceFinished() && !SequenceLoops())
	{
		m_sequenceStartTimeChanged = true;
		m_sequenceStartTime = gpGlobals->curtime;
		ResetSequenceInfo();
	}

	if ( m_sequenceStartTimeChanged )
	{
		m_sequenceStartTimeChanged = false;
		float deltaT = gpGlobals->curtime - m_sequenceStartTime;
		deltaT = MAX( 0, deltaT );
		if ( m_lastDormantTime + 1.0f < gpGlobals->curtime && m_sequenceStartTime + 1.0f > gpGlobals->curtime )
		{
			deltaT = 0.0f;
		}

		if ( hdr )
		{
			int sequence = GetSequence();
			if ( sequence >= 0 )
			{
				m_mainActivity = GetSequenceActivity( sequence );

				switch( m_mainActivity )
				{
					case ACT_TERROR_ATTACK_CONTINUOUSLY:
					case ACT_TERROR_ATTACK_LOW_CONTINUOUSLY:
					case ACT_TERROR_ATTACK_DOOR_CONTINUOUSLY:
					case ACT_TERROR_REACH_THROUGH_DOOR:
						// start the long melee attack animations at a random point to keep them out of sync
						{
							float flNewStart = RandomFloat( 0.0f, 0.3f );
							SetCycle( flNewStart );
						}
						break;
					default:
						{
							float cycleRate = GetSequenceCycleRate( hdr, sequence );
							float cycle = deltaT * cycleRate;
							cycle = cycle - (int)cycle;
							SetCycle( cycle );
						}
						break;
				}
			}
			else
			{
				m_mainActivity = ACT_INVALID;
			}
		}
	}

	if ( bLatchInterpolatedVariables )
	{
		OnLatchInterpolatedVariables( LATCH_ANIMATION_VAR );
	}
}

void C_Infected::GetToolRecordingState( KeyValues *msg )
{
	if ( !ToolsEnabled() )
		return;

	BaseClass::GetToolRecordingState( msg );

	static InfectedWoundRenderData_t data;
	ComputeWoundRenderData( &data );
	msg->SetPtr( "infectedWoundData", &data );
}

//----------------------------------------------------------------------------
// Overridden to encode skin tint, color tint, and sheet index.
//----------------------------------------------------------------------------
void C_Infected::GetColorModulation( float *pColor )
{
	pColor[0] = m_nSkinTint;
	pColor[1] = m_nColorTint;
	
	// Encode two params into one float
	float flBurnStrength = z_burn_effect_strength.GetFloat() * ( m_burningTimer.HasStarted() ? ( MIN( 1.0f, m_burningTimer.GetElapsedTime() / z_burn_effect_duration.GetFloat() ) ) : 0.0f );
	uint32 nBurnStrength = uint32( flBurnStrength * 65535.0f );
	uint32 nTemp = ( m_nSheetIndex << 16 ) + nBurnStrength;
	pColor[2] = nTemp;
}

//----------------------------------------------------------------------------
// Hooks into the fast path render system
//----------------------------------------------------------------------------
bool C_Infected::GetRenderData( void *pData, ModelDataCategory_t nCategory )
{
	switch ( nCategory )
	{
	case MODEL_DATA_STENCIL:
		return false;

	case MODEL_DATA_INFECTED_WOUNDS:
		return ComputeWoundRenderData( (InfectedWoundRenderData_t*)pData );

	default:
		return BaseClass::GetRenderData( pData, nCategory );
	}
}

void C_Infected::RequestGib( int iWound )
{
	m_PendingGibList.AddToTail( iWound );
}

void C_Infected::EmitWoundParticles( C_BaseAnimating *pEntity, int iWound, const Vector &force )
{
	if ( z_wound_particles.GetInt() == 0 )
		return;

	CUtlVector<sDamageCutoutInfo> &damageInfoArray = GetDamageCutoutInfoArray( pEntity->GetGender() );

	if ( damageInfoArray[ iWound ].m_nParticleEffects == 0 )
		return;

	int nSelectedEffect = -1;

	int nCurChance = RandomInt( 0, damageInfoArray[ iWound ].m_ParticleEffectTotalChance );
	for ( int i = 0; i < damageInfoArray[ iWound ].m_nParticleEffects; i++ )
	{
		nCurChance -= damageInfoArray[ iWound ].m_ParticleEffectChance[ i ];
		if ( nCurChance < 0 )
		{
			nSelectedEffect = i;
			break;
		}
	}

	if ( nSelectedEffect != -1 )
	{
		if ( damageInfoArray[ iWound ].m_ParticleAttach[0] ) // check for non-empty string (empty string has null terminator at first char)
		{
			// Custom orient headshot wound particles
			if ( damageInfoArray[ iWound ].m_Type & WOUND_HEADSHOT )
			{
				int attachmentIndex = pEntity->LookupAttachment( damageInfoArray[ iWound ].m_ParticleAttach );

				matrix3x4_t matNeck;
				pEntity->GetAttachment( attachmentIndex, matNeck );

				Vector loc( matNeck[0][3], matNeck[1][3], matNeck[2][3] );
				QAngle rot;
				VectorAngles( -force, rot );

				DispatchParticleEffect( damageInfoArray[ iWound ].m_ParticleEffect[ nSelectedEffect ], loc, rot, PATTACH_POINT );
			}
			else
			{
				int attachmentIndex = pEntity->LookupAttachment( damageInfoArray[ iWound ].m_ParticleAttach );
				if ( attachmentIndex != -1 )
				{
					DispatchParticleEffect( damageInfoArray[ iWound ].m_ParticleEffect[ nSelectedEffect ], PATTACH_POINT_FOLLOW, pEntity, attachmentIndex );
				}	
			}
		}
		else if ( damageInfoArray[ iWound ].m_ParticleAttachHitbox != -1 )
		{
			DispatchParticleEffect( damageInfoArray[ iWound ].m_ParticleEffect[ nSelectedEffect ], vec3_origin, Vector( damageInfoArray[ iWound ].m_ParticleAttachHitbox, 0.0f, 0.0f ), vec3_angle, pEntity );
		}
		else
		{
			DispatchParticleEffect( damageInfoArray[ iWound ].m_ParticleEffect[ nSelectedEffect ], PATTACH_ABSORIGIN_FOLLOW, pEntity );
		}
	}
}

#define GIB_PROFILE(NAME) 
ConVar z_gib_spread_force( "z_gib_spread_force", "10000" );
ConVar z_gib_spread_torque( "z_gib_spread_torque", "150" );
ConVar z_gib_spread_randomize( "z_gib_spread_randomize", "0.1" );

void C_Infected::EmitGibs( C_BaseAnimating *pEntity, bool bDoParticles )
{
	VPROF_BUDGET( "C_Infected::EmitGibs", "Client GIBSimulation" );
#if defined(_X360) && !defined(_CERT)
	//PIXBeginNamedEvent(0xFF8888FF,"EmitGibs");
#endif
	while ( ( m_PendingGibList.Count() > 0 ) && ( s_gibsToCreate > 0 ) )
	{
		int nPendingWound = m_PendingGibList[0];
		
		CUtlVector<sDamageCutoutInfo> &damageInfoArray = GetDamageCutoutInfoArray( GetGender() );
		Vector forceDir = m_gibbedLimbForce;
		forceDir.NormalizeInPlace();

		if ( bDoParticles && m_nNextPendingGibIndex == 0 )
		{
			GIB_PROFILE( "EG:EmitWoundParticles" );
			EmitWoundParticles( pEntity, nPendingWound, m_gibbedLimbForce );
		}
		
		int nPendingWoundGibCount = damageInfoArray[ nPendingWound ].m_nGibs;

		while( true )
		{
			// this is the index of sub-gib in the wound that we are about to create
			int nGibIndex = m_nNextPendingGibIndex;
			
			if( nGibIndex >= nPendingWoundGibCount )
			{
				m_nNextPendingGibIndex = 0; // go to the next pending wound next time
				m_PendingGibList.Remove( 0 );
				break;    // we'll handle next wound in the outer loop
			}
			GIB_PROFILE( "EG" );
			
			if( s_gibsToCreate <= 0 )
			{
				break; // stagger the gib creation till the next frame; we've 
			}
			
			C_BaseAnimating *subRagdoll;
			{
				GIB_PROFILE("EG:CreateRagdollCopy");
				subRagdoll = pEntity->CreateRagdollCopy( RAGDOLL_GIB, false );
			}
			if ( !subRagdoll )
				return;

			subRagdoll->AddEffects( EF_NOSHADOW | EF_NORECEIVESHADOW );

			const float boneDt = 0.1f;
			
			matrix3x4a_t prevBones[MAXSTUDIOBONES];
			matrix3x4a_t currentBones[MAXSTUDIOBONES];
			{
				GIB_PROFILE("EG:GetRagdollInitBoneArrays");
				GetRagdollInitBoneArrays( prevBones, currentBones, boneDt );
			}

			subRagdoll->SetModelByIndex( modelinfo->GetModelIndex( damageInfoArray[ nPendingWound ].m_GibModels[nGibIndex] ) );

			// Re-organize bone arrays...
			CStudioHdr *subHdr = subRagdoll->GetModelPtr();
			CStudioHdr *mainHdr = GetModelPtr();
			if ( subHdr && mainHdr )
			{
				int numSubBones = subHdr->numbones();
				matrix3x4_t subPrevBones[MAXSTUDIOBONES];
				matrix3x4_t subCurrentBones[MAXSTUDIOBONES];
				Plat_FastMemset( subPrevBones, 0, sizeof( subPrevBones ) );
				Plat_FastMemset( subCurrentBones, 0, sizeof( subCurrentBones ) );
				for ( int subBoneIndex=0; subBoneIndex < numSubBones; ++subBoneIndex )
				{
					GIB_PROFILE("EG:FindBone");
					const mstudiobone_t *subBone = subHdr->pBone( subBoneIndex );
					int mainBoneIndex = FindBone( mainHdr, subBone->pszName() );
					if ( mainBoneIndex >= 0 )
					{
						subPrevBones[subBoneIndex] = prevBones[mainBoneIndex];
						subCurrentBones[subBoneIndex] = currentBones[mainBoneIndex];
					}
					else
					{
						Warning( "Attempting to align ragdoll bone '%s' in model '%s' with nonexistent bone in parent model!\n", subBone->pszName(), damageInfoArray[ nPendingWound ].m_GibModels[nGibIndex] );
					}
				}

				{
					GIB_PROFILE("EG:Init");
					subRagdoll->InitAsClientRagdoll( subPrevBones, subCurrentBones, boneDt );
					subRagdoll->SetModelScale( GetModelScale() );

					subRagdoll->SetMoveType( MOVETYPE_VPHYSICS );

					// have gib inherit shadow type
					ShadowType_t forcedShadowType;
					if ( GetForcedShadowCastType( &forcedShadowType ) )
					{
						static_cast<C_ClientRagdoll*>( subRagdoll )->ForceShadowCastType( true, forcedShadowType );
					}
				}

				IPhysicsObject *ppPhysObjs[ VPHYSICS_MAX_OBJECT_LIST_COUNT ];

				Vector vecInitialSpawnForce = m_gibbedLimbForce, vecSpawnForce = vecInitialSpawnForce ;

				int nNumPhysObjs = subRagdoll->VPhysicsGetObjectList( ppPhysObjs, VPHYSICS_MAX_OBJECT_LIST_COUNT );

				// special case for headshots with a lot (5+) of non-jointed gibs: try to spread the force out
				if( nPendingWoundGibCount >= 5 && numSubBones > 0 && nNumPhysObjs >= 1 )
				{
					Vector vecComLocal = ppPhysObjs[ 0 ]->GetMassCenterLocalSpace(), vecComWorld;
					VectorRotate( vecComLocal, subCurrentBones[numSubBones-1], vecComWorld );
					
					Vector vecHeadCenter;
					MatrixPosition( subCurrentBones[numSubBones-1], vecHeadCenter );
					//debugoverlay->AddLineOverlay( vecHeadCenter, vecHeadCenter + vecComWorld, 255,255,0, true, 1.0f );
					
					VectorNormalizeFast( vecComWorld );
					vecSpawnForce = vecInitialSpawnForce + (vecComWorld + RandomVector( -z_gib_spread_randomize.GetFloat(), z_gib_spread_randomize.GetFloat() ) ) * z_gib_spread_force.GetFloat();
					for ( int i = 0; i < nNumPhysObjs; i++ )
					{
						GIB_PROFILE("EG:ApplyForceCenter");

						ppPhysObjs[ i ]->ApplyTorqueCenter( RandomVector( -1, 1 ) * z_gib_spread_torque.GetFloat() );
					}
				}
				
				for ( int i = 0; i < nNumPhysObjs; i++ )
				{
					GIB_PROFILE("EG:ApplyForceCenter");
					
					ppPhysObjs[ i ]->ApplyForceCenter( vecSpawnForce );
				}
				// @TODO: generalize this so it isn't so hacky
				if ( damageInfoArray[ nPendingWound ].m_Type & WOUND_DECAPITATE )
				{
					GIB_PROFILE("EG:Particle");
					subRagdoll->ParticleProp()->CreatePrecached( s_nHeadGibEffect, PATTACH_ABSORIGIN_FOLLOW );
					
				}
							
				// Reset render color because CreateRagdollCopy() copies the color from the base ragdoll,
				// but we hijacked the color for infected and their ragdolls to drive shader params for infected variations.
				subRagdoll->SetRenderColor( 255, 255, 255 );
			}

			m_nNextPendingGibIndex = nGibIndex + 1; // go to the next pending gib next time
			s_gibsToCreate--; // we've made one more gib, account for it
		}
	}
#if defined(_X360) && !defined(_CERT)
	//PIXEndNamedEvent(); 
#endif
}


//--------------------------------------------------------------------------------------------------------
void TE_PhysicsProp( IRecipientFilter& filter, float delay, int modelindex, int skin, const Vector& pos, const QAngle &angles, const Vector& vel, int flags, int effects, int r, int g, int b );

//--------------------------------------------------------------------------------------------------------
C_BaseAnimating *C_Infected::BecomeRagdollOnClient( RagdollType ragdollType )
{
	StopParticleEffects( this );

	// @TODO: support LIMB_ALL
	if ( ((rand()%100) < z_atomize_gibbed_limbs_probability.GetInt()) && false )
	{
		// We've been atomized by an explosion, so draw the puff of blood...
		if ( !SuppressingParticleEffects() && !IsEffectActive( EF_NODRAW ) )
		{
			Vector explosionOrigin = m_gibbedLimbForce;
			CNewParticleEffect *pEffect = CNewParticleEffect::Create( NULL, "blood_atomized" );
			if ( pEffect )
			{
				pEffect->SetSortOrigin( explosionOrigin );
				pEffect->SetControlPoint( 0, explosionOrigin );
				pEffect->SetControlPointEntity( 1, this );
			}

			CLocalPlayerFilter filter;
			int skin = 0;
			const int RandomizeBodygroupFlag = 2;
			const Vector &pos = WorldSpaceCenter();
			QAngle angles = RandomAngle( 0, 360 );
			Vector vel( pos - explosionOrigin );
			vel.z *= 2.5f; // arbitrary multiplier to make gibs go higher
			int modelIndex = modelinfo->GetModelIndex( "models/infected/gibs/gibs.mdl" );
			for ( int i=0; i<z_infected_gib_count.GetInt(); ++i )
			{
				vel.NormalizeInPlace();
				vel *= RandomInt( z_infected_gib_min_speed.GetInt(), z_infected_gib_max_speed.GetInt() );
				color24 color = GetRenderColor();
				TE_PhysicsProp( filter, 0.0f, modelIndex, skin, pos, angles, vel, RandomizeBodygroupFlag, 0, color.r, color.g, color.b );
			}
		}

		AddEffects( EF_NODRAW );	// ... and don't draw again.
		return NULL;
	}

	if ( UTIL_IsLowViolence() )
	{
		SetBody( m_originalBody );
	}

	//DevMsg("[%d] Ragdolling with wounds %d/%d\n", entindex(), m_iRequestedWound1, m_iRequestedWound2 );

	CheckForRequestedWound();

	// First make our body ragdoll
	C_BaseAnimating *mainRagdoll = BaseClass::BecomeRagdollOnClient( ragdollType );
	if ( !mainRagdoll )
		return NULL;

	// Emit any last-minute gibs, but don't do particles because we're going to re-fire all of those after the ragdoll is ready
	EmitGibs( mainRagdoll, false );

	// Update the ragdoll with all our data and move the guts attachment over to it
	// Move the guts attachment over to the ragdoll
	C_InfectedRagdoll *pInfectedRagdoll = mainRagdoll->MyInfectedRagdollPointer();
	if ( pInfectedRagdoll )
	{
		if  ( GetActiveWound( 0 ) != -1 )
		{
			for ( int i = 0; i < MAX_DAMAGE_CUTOUTS; i++ )
			{
				//Msg("[%d] CLIENT Setting wound %d on ragdoll.\n", entindex(), GetActiveWound( i ) );

				pInfectedRagdoll->SetActiveWound(i, GetActiveWound( i ) );
				if ( IsDamageCutoutActive( i ) )
				{
					pInfectedRagdoll->SetDamageCutout( i, GetDamageCutoutCenter( i ), GetDamageCutoutLookat( i ), GetDamageCutoutUp( i ), GetDamageCutoutScale( i ), 
						GetDamageCutoutUvScaleBias( i ), GetDamageCutoutUvBiasPreClamp( i ) );
				}
			}

			for ( int i = 0; i < 2; i++ )
			{
				if ( m_pGuts[i] )
				{
					pInfectedRagdoll->SetGuts( i, m_pGuts[i] );
					m_pGuts[i]->FollowEntity( pInfectedRagdoll );
					m_pGuts[i] = NULL;
				}
			}
		}

		if ( m_pVisor != NULL )
		{
			pInfectedRagdoll->SetVisor( m_pVisor );
			m_pVisor->StopFollowingEntity();
			m_pVisor->FollowEntity( pInfectedRagdoll );
			m_pVisor = NULL;
		}

		for ( int i = 0; i < MAX_FALLEN_ITEMS; i++ )
		{
			UTIL_Remove( m_pFallenAttachments[i] );
			m_pFallenAttachments[i] = NULL;
			UTIL_Remove( m_pFallenAttachmentPockets[i] );
			m_pFallenAttachmentPockets[i] = NULL;
		}

		m_bHasRagdolled = true;

		pInfectedRagdoll->SetSkinTint( m_nSkinTint );
		pInfectedRagdoll->SetColorTint( m_nColorTint );
		pInfectedRagdoll->SetSkin( GetSkin() );
		pInfectedRagdoll->SetSheetIndex( m_nSheetIndex );
		pInfectedRagdoll->SetBurningTimer( m_burningTimer.HasStarted() ? m_burningTimer.GetElapsedTime() : -1.0f );
		pInfectedRagdoll->SetShadowDrawMaterial( GetShadowDrawMaterial() );
	}

	//DevMsg( "(C_InfectedRagdoll*)%p has %scutout; wound %d\n", pInfectedRagdoll, pInfectedRagdoll->IsDamageCutoutActive(0) ? "" : "NO " , GetActiveWound());

	// have ragdoll inherit shadow type
	ShadowType_t forcedShadowType;
	if ( GetForcedShadowCastType( &forcedShadowType ) )
	{
		static_cast<C_ClientRagdoll*>( mainRagdoll )->ForceShadowCastType( true, forcedShadowType );
	}

	return mainRagdoll;
}


//--------------------------------------------------------------------------------------------------------
void C_Infected::FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	switch ( event )
	{
	case AE_FOOTSTEP_LEFT:
	case AE_FOOTSTEP_RIGHT:
		{
			bool isLeftFoot = (event == AE_FOOTSTEP_LEFT);

			bool kneesInWater, feetInWater;
			switch( GetWaterLevel() )
			{
			case WL_NotInWater:	default:	feetInWater = kneesInWater = false; break;
			case WL_Feet:					feetInWater = true; kneesInWater = false; break;
			case WL_Waist: case WL_Eyes:	feetInWater = kneesInWater = true; break;			
			}

			PlayFootstepSound( origin, isLeftFoot, feetInWater, kneesInWater, false );

			if( !isLeftFoot && GetGender() == GENDER_CLOWN && !feetInWater && !kneesInWater )
			{
				EmitSound( "Clown.Default.RunRight" );
			}
		}
		break;

	case AE_CL_PLAYSOUND:
		{
			CLocalPlayerFilter filter;
			if ( IsPlayer() )
			{
				// Local player might be playing a sound, but he's not visible.  Skip in favor of the viewmodel.
				filter.RemoveRecipientsByInEyeState( ToBasePlayer( this ) );
			}

			Vector vecOrigin = WorldSpaceCenter();
			EmitSound( filter, GetSoundSourceIndex(), options, &vecOrigin );
		}
		break;

	default:
		BaseClass::FireEvent( origin, angles, event, options );
	}
}


//--------------------------------------------------------------------------------------------------------
const char *C_Infected::GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const
{
	static char s_footstepSound[64];
	V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Infected.%s", baseSound );
	return s_footstepSound;
}

//--------------------------------------------------------------------------------------------------------
char const * C_Infected::DamageDecal( int bitsDamageType, int gameMaterial )
{
	if ( UTIL_IsLowViolence() || !z_infected_decals.GetBool() || IsX360() || ( GetActiveWound( 0 ) != -1 ) )
		return "";

	return BaseClass::DamageDecal( bitsDamageType, gameMaterial );
}

//--------------------------------------------------------------------------------------------------------
void C_Infected::AddDecal( const Vector& rayStart, const Vector& rayEnd,
						   const Vector& decalCenter, int hitbox, int decalIndex, bool doTrace, trace_t& tr, int maxLODToDecal )
{
	// prevents any infected model decals on 360
	if ( !UTIL_IsLowViolence() && z_infected_decals.GetBool() && !IsX360() && ( GetActiveWound( 0 ) == -1 ) )
	{
		BaseClass::AddDecal( rayStart, rayEnd, decalCenter, hitbox, decalIndex, doTrace, tr, maxLODToDecal );
	}
}

//--------------------------------------------------------------------------------------------------------
int C_Infected::DrawModel( int flags, const RenderableInstance_t &instance )
{
	ShaderStencilState_t state;
	bool bSetStencilState = false;
	if ( ( flags & STUDIO_RENDER ) != 0 )
	{
		bSetStencilState = ComputeStencilState( &state );
	}

	CMatRenderContextPtr pRenderContext( materials );
	if ( bSetStencilState )
	{
		pRenderContext->SetStencilState( state );
	}

	int ret = BaseClass::DrawModel( flags, instance );

	if ( bSetStencilState )
	{
		ShaderStencilState_t state;
		state.m_bEnable = false;
#if defined( _X360 )
		// Deferred shadow rendering: Disable Hi-Stencil
		state.m_bHiStencilEnable = false;
		state.m_bHiStencilWriteEnable = false;
#endif
		pRenderContext->SetStencilState( state );
	}

	return ret;
}


//--------------------------------------------------------------------------------------------------------
CStudioHdr *C_Infected::OnNewModel( void )
{
	CEG_PROTECT_VIRTUAL( C_Infected_OnNewModel );

	CStudioHdr *hdr = BaseClass::OnNewModel();

	m_eyeAttachmentIndex = LookupAttachment( "forward" );
	m_moveXPoseParameter = LookupPoseParameter( "move_x" );
	m_moveYPoseParameter = LookupPoseParameter( "move_y" );
	m_bodyYawPoseParameter = LookupPoseParameter( "body_yaw" );
	m_bodyPitchPoseParameter = LookupPoseParameter( "body_pitch" );
	m_leanYawPoseParameter = LookupPoseParameter( "lean_yaw" );
	m_leanPitchPoseParameter = LookupPoseParameter( "lean_pitch" );

	return hdr;
}


//--------------------------------------------------------------------------------------------------------
void C_Infected::OnNewSequence( void )
{
	BaseClass::OnNewSequence();

	CStudioHdr *hdr = GetModelPtr();

	if (hdr && m_moveXPoseParameter >= 0 && m_moveYPoseParameter >= 0)
	{
		// save current pose
		float x = GetPoseParameterFull( hdr, m_moveXPoseParameter );
		float y = GetPoseParameterFull( hdr, m_moveYPoseParameter );

		// forward
		SetPoseParameter( hdr, m_moveXPoseParameter, 1.0f );
		SetPoseParameter( hdr, m_moveYPoseParameter, 0.0f );
		m_flForwardSpeed = GetSequenceGroundSpeed( hdr, GetSequence() );

		// reset old pose
		SetPoseParameter( hdr, m_moveXPoseParameter, x );
		SetPoseParameter( hdr, m_moveYPoseParameter, y );
	}
}


//--------------------------------------------------------------------------------------------------------
ShadowType_t C_Infected::ShadowCastType( void ) 
{
	if ( m_mobRush && z_mob_simple_shadows.GetBool() && z_infected_shadows.GetBool() )
	{
		if ( z_mob_simple_shadows.GetInt() == 1 )
		{
			// blobby shadows for infected that are part of a mob rush
			ForceShadowCastType( true, SHADOWS_SIMPLE );
		}
		else if ( z_mob_simple_shadows.GetInt() == 2 )
		{
			// no shadows for infected that are part of a mob rush
			ForceShadowCastType( true, SHADOWS_NONE );
		}
	}

	return BaseClass::ShadowCastType();
}


//--------------------------------------------------------------------------------------------------------
bool C_Infected::GetShadowCastDistance( float* pDist, ShadowType_t shadowType )
{
	if ( shadowType == SHADOWS_SIMPLE )
	{
		*pDist *= 0.5f;
		return true;
	}
	return false;
}


//--------------------------------------------------------------------------------------------------------
/**
 * Update body state
 */
void C_Infected::UpdateEyes()
{
#ifdef INFECTED_CLIENT_SIDE_ANIMATION
	// Update eye position - lazy update per frame load balancing
	if ( m_eyeAttachmentIndex && m_eyePollTimer.IsElapsed() )
	{
		static int s_nLastFrameCount = -1;
		static int s_nAttachmentsComputed = 0;

		// Only allow so many computations per frame
		if ( s_nLastFrameCount != gpGlobals->framecount )
		{
			s_nAttachmentsComputed = 0;
			s_nLastFrameCount = gpGlobals->framecount;
		}

		if ( ++s_nAttachmentsComputed <= 3 )
		{
			Vector eyeOffset;
			GetAttachment( m_eyeAttachmentIndex, eyeOffset );
			eyeOffset -= GetAbsOrigin();
			SetViewOffset( eyeOffset );

			// See Infected GetEyeOffsetUpdateInterval on server.
			float EyeOffsetUpdateInterval = RandomFloat( 1.0f, 2.0f );
			m_eyePollTimer.Start( EyeOffsetUpdateInterval );
		}
	}
#endif
}

void C_Infected::UpdateBody( void )
{
#ifdef INFECTED_CLIENT_SIDE_ANIMATION
	Vector vel;
	EstimateAbsVelocity( vel );

	CStudioHdr *pStudioHdr = GetModelPtr();

	// Update the pose parameters
	Vector forward, right, up;
	GetVectors( &forward, &right, &up );

	// aim head toward current target
	if ( m_bodyYawPoseParameter >= 0 )
	{
		Vector lookAtPos;
		C_BaseEntity *lookatTarget = GetClientLookatTarget();
		if ( lookatTarget && lookatTarget->IsAlive() )
		{
			lookAtPos = lookatTarget->EyePosition();
			//debugoverlay->AddLineOverlay( EyePosition(), lookAtPos, 0, 255, 0, true, 0.1f );
		}
		else
		{
			lookAtPos = EyePosition() + forward * 100;
			//debugoverlay->AddLineOverlay( EyePosition(), lookAtPos, 0, 0, 255, true, 0.1f );
		}

		Vector viewVector = lookAtPos - EyePosition();
		viewVector.NormalizeInPlace();

		QAngle angles;
		VectorAngles( viewVector, angles );

		const QAngle myAngles = GetLocalAngles();

		float deltaYaw = UTIL_AngleDiff( angles.y, myAngles.y );	
		SetPoseParameter( pStudioHdr, m_bodyYawPoseParameter, deltaYaw );

		float deltaPitch = UTIL_AngleDiff( angles.x, myAngles.x );	
		SetPoseParameter( pStudioHdr, m_bodyPitchPoseParameter, deltaPitch );
	}

	// stop foot slip depending on distance and number of active bots
	// move_x == 1.0 at full forward motion and -1.0 in full reverse
	Vector vecLocalVelocity = Vector( DotProduct( vel, forward ), -DotProduct( vel, right ), 0.0 );
	if ( m_moveXPoseParameter >= 0 && m_moveYPoseParameter >= 0 && TheClientNextBots().GetActiveCount() < 20 )
	{
		if ( GetInFrustumDistanceSqr() < L4D_FRUSTUM_FOOTSLIP_DISTANCE2 )
		{
			// get actual local movement
			SetMovementPoseParams( vecLocalVelocity, m_moveXPoseParameter, m_moveYPoseParameter, 1, -1 );
		}
		else
		{
			// get rough actual local movement
			SetMovementPoseParams( vecLocalVelocity, m_moveXPoseParameter, m_moveYPoseParameter, 1, -1, false );
		}
	}
	else
	{
		if (GetForwardSpeed() > 0.0f && m_moveXPoseParameter >= 0 && m_moveYPoseParameter >= 0)
		{
			SetPoseParameter( pStudioHdr, m_moveXPoseParameter, vecLocalVelocity.x / GetForwardSpeed() );
			SetPoseParameter( pStudioHdr, m_moveYPoseParameter, vecLocalVelocity.y / GetForwardSpeed() );
		}
		else
		{
			if ( m_moveXPoseParameter >= 0 )
			{
				SetPoseParameter( pStudioHdr, m_moveXPoseParameter, vecLocalVelocity.x / GetRunSpeed() );
			}

			if ( m_moveYPoseParameter >= 0 )
			{
				SetPoseParameter( pStudioHdr, m_moveYPoseParameter, vecLocalVelocity.y / GetRunSpeed() );
			}
		}
	}

	if ( m_leanYawPoseParameter >= 0 )
	{
		SetPoseParameter( pStudioHdr, m_leanYawPoseParameter, GetClientLeanYaw() );
	}

	if ( m_leanPitchPoseParameter >= 0 )
	{
		float minValue, maxValue;
		GetPoseParameterRange( m_leanPitchPoseParameter, minValue, maxValue );
		SetPoseParameter( pStudioHdr, m_leanPitchPoseParameter, (minValue + maxValue) * 0.5f );
	}

	//
	// Match animation to movement rate to avoid feet-slippage	
	// apparently the ground speed changes during the sequence, so we have to recompute it
	//
	float speed = vel.Length();
	float animSpeed = GetGroundSpeed();

	if ( HasActivityType( IBodyClient::ENTINDEX_PLAYBACK_RATE ) )
	{
		// Hash by a multiple of entindex() so adjacent entindices get divergent rates, based on the assumption that
		// there's a high likelyhood that adjacent wanderers will have been populated at similar times and have similar
		// entindices.
		float hashVal = FastCos( (float)entindex() );
		float rate = RemapVal( hashVal, -1, 1, 0.9, 1.1 );
		SetPlaybackRate( rate );
	}
	else if ( HasActivityType( IBodyClient::MOTION_CONTROLLED_XY ) || speed <= animSpeed || animSpeed <= 0.0f || !(GetFlags() & FL_ONGROUND) )
	{
		// foot sync is handled by the move_x and move_y pose parameters
		SetPlaybackRate( 1.0f );
	}
	else
	{
		// Clamp playback rate to match sendtable crop.  Anything faster would look silly, anyway.
		float playbackRate = clamp( speed / animSpeed, -4, 4 );
		SetPlaybackRate( playbackRate );
	}
#endif // INFECTED_CLIENT_SIDE_ANIMATION
}


//--------------------------------------------------------------------------------------------------------

