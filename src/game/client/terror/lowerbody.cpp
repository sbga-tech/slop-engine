// LowerBody.cpp
// Lower body class for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "clientterrorplayer.h"

#include "terrorshared.h"
#include "c_fire_smoke.h"
#include "weapons/painpills.h"
#include "abilities/baseability.h"
#include "weapons/terrorgun.h"
#include "shaderapi/ishaderapi.h"
#include "vprof.h"
#include "r_efx.h"
#include "dlight.h"
#include "ieffects.h"
#include "input.h"
#include "datacache/imdlcache.h"
#include "cl_animevent.h"
#include "eventlist.h"
#include "model_types.h"
#include "terrorviewmodel.h"
#include "toolframework/itoolframework.h"
#include "toolframework_client.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern float CalcForwardViewOffset( const QAngle &angles, bool isPounceVictim );


//--------------------------------------------------------------------------------------------------------
ConVar LowerBodyDebug( "lower_body_debug", "0", FCVAR_CHEAT );
ConVar LowerBody( "lower_body", "1" );
ConVar LowerBodyHulkLayers( "lower_body_hulk_layers", "0" );


//--------------------------------------------------------------------------------------------------------
struct PlayerPoseToLowerBodyPose {
	int playerPose;
	int lowerBodyPose;
};


//--------------------------------------------------------------------------------------------------------
/**
 * The LowerBody is a client-side entity that is attached to the local player's origin and
 * has (almost) the same animation state as the local (or in-eye spec target) player.
 */
class C_LowerBody : public C_BaseAnimatingOverlay
{
public:
	DECLARE_CLASS( C_LowerBody, C_BaseAnimatingOverlay );

	C_LowerBody();

	void SetOwner( C_TerrorPlayer *pl )
	{
		m_hOwner = pl;
		OnSplitscreenRenderingChanged();
	}

	virtual ShadowType_t ShadowCastType( void )
	{
		return SHADOWS_NONE;
	}

	// Use the player's render angles
	virtual const QAngle& GetRenderAngles( void )
	{
		if ( !m_hOwner )
		{
			return BaseClass::GetRenderAngles();
		}
		return m_hOwner->GetRenderAngles();
	}

	// Use the player's render origin, with an offset for jumping, since that anim goes up too high
	virtual const Vector& GetRenderOrigin( void )
	{
		C_TerrorPlayer *player = m_hOwner.Get();
		if ( player )
		{
			int nSlot = player->GetSplitScreenPlayerSlot();
			Vector viewOrigin = MainViewOrigin( nSlot );
			m_renderOrigin = viewOrigin - player->GetViewOffset();

			Vector pullBackVec( vec3_origin );
			float idealForwardOffset = fabs( CalcForwardViewOffset( player->EyeAngles(), player->IsPounceVictim() ) );
			float actualForwardOffset = player->GetViewOffset().AsVector2D().Length();
			float pullBackAmount = fabs( actualForwardOffset - idealForwardOffset );

			AngleVectors( player->EyeAngles(), &pullBackVec, NULL, NULL );

			pullBackVec.z = 0;
			pullBackVec.NormalizeInPlace();
			pullBackVec *= pullBackAmount;
			m_renderOrigin -= pullBackVec;

			return m_renderOrigin;
		}

		return BaseClass::GetRenderOrigin();
	}

	//--------------------------------------------------------------------------------------------------------
	void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options )
	{
		C_TerrorPlayer *player = m_hOwner.Get();
		if ( player && player->IsGhost() )
			return;

		BaseClass::FireEvent( origin, angles, event, options );
	}

	virtual int DrawModel( int flags, const RenderableInstance_t &instance );

	// Deal with fast path
	virtual IClientModelRenderable *GetClientModelRenderable()
	{
		int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
		if ( !ShouldDrawForSplitScreenUser( nSlot ) )
			return NULL;
		return BaseClass::GetClientModelRenderable();
	}

	virtual bool ShouldDrawForSplitScreenUser( int nSlot )
	{
		C_TerrorPlayer *owner = m_hOwner.Get();
		if ( !C_BasePlayer::IsLocalPlayer( owner ) )
			return false;

		C_TerrorPlayer *player = C_TerrorPlayer::GetLocalTerrorPlayer( nSlot );
		if ( !player )
			return false;

		// If not in observer, then only draw if we're owned by the local player
		if ( OBS_MODE_NONE == player->GetObserverMode()  )
			return ( owner == player );

		// If local player is in-eye, only draw if the owner == the target
		if ( OBS_MODE_IN_EYE == player->GetObserverMode() )
			return ( player->GetObserverTarget() == owner );

		return false;
	}

	virtual void GetToolRecordingState( KeyValues *msg )
	{
		if ( !ToolsEnabled() )
			return;

		BaseClass::GetToolRecordingState( msg );

		msg->SetInt( "viewmodel", 1 );

		static HKeySymbol baseEntitySym = KeyValuesSystem()->GetSymbolForString( "baseentity" );
		BaseEntityRecordingState_t *pBaseEntity = (BaseEntityRecordingState_t*)msg->GetPtr( baseEntitySym );
		pBaseEntity->m_nOwner = m_hOwner ? m_hOwner->entindex() : -1;
	}

	void UpdatePoseParameters( C_TerrorPlayer *owner );
	CUtlVector< PlayerPoseToLowerBodyPose > m_poseMap;
	int m_bodyCrouch;
	int m_bodyTurn;
	int m_bodyYaw;

private:
	Vector m_renderOrigin;
	CHandle< C_TerrorPlayer >	m_hOwner;
};


//--------------------------------------------------------------------------------------------------------
C_LowerBody::C_LowerBody()
{
	// Since GetRenderOrigin/GetRenderAngles are overridden and the computation
	// is based on stuff that is likely to change every frame, just make the
	// lower body always recompute bounds
	DisableCachedRenderBounds( true );
}


int C_LowerBody::DrawModel( int flags, const RenderableInstance_t &instance )
{
	unsigned int mask = 0;

	if ( flags & STUDIO_RENDER )
	{
		mask = VIEWMODEL_GLOW_BIT;
	}

	if ( mask != 0 )
	{
		CMatRenderContextPtr pRenderContext( materials );
		ShaderStencilState_t state;
		state.m_bEnable = true;
		state.m_nWriteMask = mask;
		state.m_nReferenceValue = mask;
		state.m_CompareFunc = SHADER_STENCILFUNC_ALWAYS;
		state.m_PassOp = SHADER_STENCILOP_SET_TO_REFERENCE;
		state.m_FailOp = SHADER_STENCILOP_KEEP;
		state.m_ZFailOp = SHADER_STENCILOP_KEEP;
		pRenderContext->SetStencilState( state );

	}

	int ret = BaseClass::DrawModel( flags, instance );

	if ( mask != 0 )
	{
		CMatRenderContextPtr pRenderContext( materials );
		ShaderStencilState_t state;
		state.m_bEnable = false;
		pRenderContext->SetStencilState( state );
	}

	return ret;
}

//--------------------------------------------------------------------------------------------------------
void C_LowerBody::UpdatePoseParameters( C_TerrorPlayer *owner )
{
	CStudioHdr *playerStudioHdr = owner->GetModelPtr();
	CStudioHdr *lowerBodyStudioHdr = GetModelPtr();
	m_poseMap.RemoveAll();

	if ( playerStudioHdr && lowerBodyStudioHdr )
	{
		for( int i=0; i < playerStudioHdr->GetNumPoseParameters(); ++i )
		{
			const mstudioposeparamdesc_t &playerPose = playerStudioHdr->pPoseParameter( i );
			int lowerBodyParam = LookupPoseParameter( playerPose.pszName() );
			if ( lowerBodyParam >= 0 )
			{
				PlayerPoseToLowerBodyPose mapping;
				mapping.playerPose = i;
				mapping.lowerBodyPose = lowerBodyParam;
				m_poseMap.AddToTail( mapping );
			}
		}

		m_bodyCrouch = LookupPoseParameter( "body_crouch" );
		m_bodyTurn = LookupPoseParameter( "body_turn" );
		m_bodyYaw = LookupPoseParameter( "body_yaw" );
	}
}

//--------------------------------------------------------------------------------------------------------
