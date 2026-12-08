//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "terrorviewmodel.h"

#ifdef CLIENT_DLL
#include "prediction.h"
#include "hud.h"
#include "view_shared.h"
#include "iviewrender.h"
#include "view.h"
#include "ivieweffects.h"
#include "input.h"
#include "model_types.h"
#include "toolframework/itoolframework.h"
#include "toolframework_client.h"
#endif

#include "terroractivities.h"
#ifdef CLIENT_DLL
#include "clientterrorplayer.h"
#else
#include "terrorplayer.h"
#endif
#include "weapons/terrorweapon.h"
#include "weapons/viewmodelactivities.h"
#include "shaderapi/ishaderapi.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
extern ConVar r_drawviewmodel;
ConVar vm_draw_addon( "vm_draw_addon", "1" );
#endif


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( predicted_viewmodel, CTerrorViewModel );
PRECACHE_REGISTER( predicted_viewmodel );

IMPLEMENT_NETWORKCLASS_ALIASED( TerrorViewModel, DT_TerrorViewModel )

BEGIN_NETWORK_TABLE( CTerrorViewModel, DT_TerrorViewModel )
END_NETWORK_TABLE()

#define MOLOTOV_PARTICLE_EFFECT_NAME "weapon_molotov_fp"
#define MOLOTOV2_PARTICLE_EFFECT_NAME "weapon_molotov_fp_wick"
#define PIPE_BOMB_PARTICLE_EFFECT_NAME "weapon_pipebomb_fuse_fp"


//--------------------------------------------------------------------------------------------------------
CTerrorViewModel::CTerrorViewModel()
{
}


//--------------------------------------------------------------------------------------------------------
CTerrorViewModel::~CTerrorViewModel()
{
}


//--------------------------------------------------------------------------------------------------------
void CTerrorViewModel::Precache( void )
{
	PrecacheParticleSystem( MOLOTOV_PARTICLE_EFFECT_NAME );
	PrecacheParticleSystem( MOLOTOV2_PARTICLE_EFFECT_NAME );
	PrecacheParticleSystem( PIPE_BOMB_PARTICLE_EFFECT_NAME );

	BaseClass::Precache();
}


//--------------------------------------------------------------------------------------------------------
CTerrorWeapon *CTerrorViewModel::GetOwningTerrorWeapon( void )
{
	return assert_cast< CTerrorWeapon * >(GetOwningWeapon());
}


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
int CTerrorViewModel::DrawModel( int flags, const RenderableInstance_t &instance )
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

	if ( flags && vm_draw_addon.GetBool() )
	{
		if ( m_viewmodelAddon )
		{
			// Determine blending amount and tell engine
			float blend = (float)( instance.m_nAlpha / 255.0f );

			// Totally gone
			if ( blend <= 0.0f )
				return 0;

			// Tell engine
			render->SetBlend( blend );

			float color[3];
			GetColorModulation( color );
			render->SetColorModulation(	color );

			m_viewmodelAddon->DrawModel( flags | STUDIO_DONOTMODIFYSTENCILSTATE, instance );
		}
	}

	if ( flags )
	{
		flags |= STUDIO_DONOTMODIFYSTENCILSTATE;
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
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
void CTerrorViewModel::OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect )
{
	C_BasePlayer *pPlayer = ToBasePlayer( GetOwner() );
	if ( pPlayer )
	{
		pNewParticleEffect->SetDrawOnlyForSplitScreenUser( pPlayer->GetSplitScreenPlayerSlot() ); 
	}
	if ( FStrEq( pszParticleName, MOLOTOV_PARTICLE_EFFECT_NAME ) )
	{
		m_viewmodelParticleEffect = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, MOLOTOV2_PARTICLE_EFFECT_NAME ) )
	{
		m_viewmodelParticleEffect2 = pNewParticleEffect;
	}
	else if ( FStrEq( pszParticleName, PIPE_BOMB_PARTICLE_EFFECT_NAME ) )
	{
		m_viewmodelParticleEffect = pNewParticleEffect;
	}
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
void CTerrorViewModel::OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect )
{
	BaseClass::OnParticleEffectDeleted( pParticleEffect );

	if ( m_viewmodelParticleEffect == pParticleEffect )
	{
		m_viewmodelParticleEffect = NULL;
	}
	else if ( m_viewmodelParticleEffect2 == pParticleEffect )
	{
		m_viewmodelParticleEffect2 = NULL;
	}
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
void CTerrorViewModel::UpdateParticles( int nSlot )
{
	CTerrorWeapon *weapon = GetOwningTerrorWeapon();
	CSWeaponID weaponID = (weapon) ? weapon->GetWeaponID() : WEAPON_NONE;
	CTerrorPlayer *player = ToTerrorPlayer( GetOwner() );
	if ( !player )
		return;

	bool shouldDrawPlayer = (player->IsInThirdPersonView() || ::input->CAM_IsThirdPerson(nSlot)) && !player->IsIncapacitated() && !player->IsHangingFromLedge();
	bool visible = r_drawviewmodel.GetBool() && player && !shouldDrawPlayer;

	if ( visible && weaponID == WEAPON_MOLOTOV )
	{
		if ( !m_viewmodelParticleEffect.IsValid() )
		{
			DispatchParticleEffect( MOLOTOV_PARTICLE_EFFECT_NAME, PATTACH_POINT_FOLLOW, this, "Wick" );
		}
		if ( !m_viewmodelParticleEffect2.IsValid() )
		{
			DispatchParticleEffect( MOLOTOV2_PARTICLE_EFFECT_NAME, PATTACH_POINT_FOLLOW, this, "Wick" );
		}
	}
	else if ( visible && weaponID == WEAPON_PIPE_BOMB )
	{
		if ( !m_viewmodelParticleEffect.IsValid() )
		{
			DispatchParticleEffect( PIPE_BOMB_PARTICLE_EFFECT_NAME, PATTACH_POINT_FOLLOW, this, "Fuse" );
		}
		if ( m_viewmodelParticleEffect2.IsValid() )
		{
			m_viewmodelParticleEffect2->StopEmission( false, true );
			m_viewmodelParticleEffect2->SetRemoveFlag();
			m_viewmodelParticleEffect2 = NULL;
		}
	}
	else
	{
		if ( m_viewmodelParticleEffect.IsValid() )
		{
			m_viewmodelParticleEffect->StopEmission( false, true );
			m_viewmodelParticleEffect->SetRemoveFlag();
			m_viewmodelParticleEffect = NULL;
		}
		if ( m_viewmodelParticleEffect2.IsValid() )
		{
			m_viewmodelParticleEffect2->StopEmission( false, true );
			m_viewmodelParticleEffect2->SetRemoveFlag();
			m_viewmodelParticleEffect2 = NULL;
		}
	}
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL


bool CTerrorViewModel::Simulate( void )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( C_TerrorPlayer::GetLocalPlayerSpectatingTargetOrTargetIfNone( ToTerrorPlayer( GetOwner() ) ) );
	// ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	UpdateParticles( nSlot );
	BaseClass::Simulate();
	return true;
}
#endif


//--------------------------------------------------------------------------------------------------------
void CTerrorViewModel::CalcViewModelLag( Vector& origin, QAngle& angles, QAngle& original_angles )
{
	BaseClass::CalcViewModelLag( origin, angles, original_angles );
}


//--------------------------------------------------------------------------------------------------------
void CTerrorViewModel::CalcViewModelView( CBasePlayer *owner, const Vector& eyePosition, const QAngle& eyeAngles )
{
#if defined( CLIENT_DLL )
	QAngle vmangoriginal = eyeAngles;
	QAngle vmangles = eyeAngles;
	Vector vmorigin = eyePosition;

	if ( !prediction->InPrediction() )
	{
		CalcPoseParameters( owner );
		UpdateFidget( owner );
	}

	CalcViewModelLag( vmorigin, vmangles, vmangoriginal );

	if ( !prediction->InPrediction() )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( GetOwner() );
		// Let the viewmodel shake at about 10% of the amplitude of the player's view
		GetViewEffects()->ApplyShake( vmorigin, vmangles, 0.1 );	
	}

	SetLocalOrigin( vmorigin );
	SetLocalAngles( vmangles );
#endif
}


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
CStudioHdr *CTerrorViewModel::OnNewModel( void )
{
	CStudioHdr *hdr = BaseClass::OnNewModel();
	LookupPoseParameters( hdr );

	m_iMuzzleFlashAttachment = LookupAttachment( "muzzle_flash" );
	m_iMuzzleFlashAttachment_Right = LookupAttachment( "muzzle_flash_r" );
	m_iMuzzleFlashAttachment_Left = LookupAttachment( "muzzle_flash_l" );
	m_iEjectBrassAttachment_Normal = LookupAttachment( "shell" );
	m_iEjectBrassAttachment_Right = LookupAttachment( "shell_r" );
	m_iEjectBrassAttachment_Left = LookupAttachment( "shell_l" );

	return hdr;
}

//--------------------------------------------------------------------------------------------------------
int CTerrorViewModel::GetMuzzleAttachment( bool bDualWielding, bool bFiringRightSide )
{
	if ( bDualWielding )
	{
		if ( bFiringRightSide )
		{
			return m_iMuzzleFlashAttachment_Right;
		}
		else
		{
			return m_iMuzzleFlashAttachment_Left;	
		}
	}

	return m_iMuzzleFlashAttachment;
}


//--------------------------------------------------------------------------------------------------------
int CTerrorViewModel::GetShellAttachment( bool bDualWielding, bool bFiringRightSide )
{
	if ( bDualWielding )
	{
		if ( bFiringRightSide )
		{
			return m_iEjectBrassAttachment_Right;
		}
		else
		{
			return m_iEjectBrassAttachment_Left;	
		}
	}

	return m_iEjectBrassAttachment_Normal;
}

#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
void CTerrorViewModel::LookupPoseParameters( CStudioHdr *hdr )
{
	m_moveXPoseParam = LookupPoseParameter( hdr, "move_x" );
	m_verticalAimPoseParam = LookupPoseParameter( hdr, "ver_aims" );
	m_horizAimPoseParam = LookupPoseParameter( hdr, "hor_aims" );
	m_previousYaw = GetLocalAngles()[YAW];

	// Set the body_pitch pose param based on our eye pitch
	int bodyPitchPoseParam = LookupPoseParameter( hdr, "body_pitch" );
	if ( bodyPitchPoseParam >= 0 )
	{
		SetPoseParameter( bodyPitchPoseParam, 0.0f );
	}

	// Set the body_pitch pose param based on our eye pitch
	int bodyYawPoseParam = LookupPoseParameter( hdr, "body_yaw" );
	if ( bodyYawPoseParam >= 0 )
	{
		SetPoseParameter( bodyYawPoseParam, 0.0f );
	}
}
#endif


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
void CTerrorViewModel::UpdateFidget( C_BasePlayer *player )
{
	// Need a 2nd overlay for fidgets
	if ( GetNumAnimOverlays() < VIEWMODEL_NUM_LAYERS )
		return;

	C_AnimationLayer *mainLayer = GetAnimOverlay( VIEWMODEL_FIRE_LAYER );
	if ( mainLayer->GetWeight() > 0 )
	{
		m_fidgetTimer.Invalidate();
		return;
	}

	C_AnimationLayer *fidgetLayer = GetAnimOverlay( VIEWMODEL_FIDGET_LAYER );
	if ( fidgetLayer->GetOrder() != C_BaseAnimatingOverlay::MAX_OVERLAYS )
	{
		m_fidgetTimer.Invalidate();
		return;
	}

	if ( !m_fidgetTimer.HasStarted() )
	{
		const float minFidgetTime = 1.0f;
		const float maxFidgetTime = 3.0f;
		m_fidgetTimer.Start( RandomFloat( minFidgetTime, maxFidgetTime ) );
		return;
	}

	if ( m_fidgetTimer.IsElapsed() )
	{
		// start a new fidget layer
		m_fidgetTimer.Invalidate();

		CTerrorWeapon *weapon = GetOwningTerrorWeapon();
		if ( !weapon )
			return;

		int nSequence = SelectWeightedSequence( weapon->TranslateViewmodelActivity( ACT_VM_FIDGET_LAYER ) );
		fidgetLayer->SetSequence( nSequence );
		if ( nSequence < 0 )
		{
			fidgetLayer->SetSequence( 0 );
			fidgetLayer->SetOrder( C_BaseAnimatingOverlay::MAX_OVERLAYS );
			fidgetLayer->SetWeight( 0.0f );
			return; // no fidgets for this viewmodel
		}

		fidgetLayer->SetWeight( 1.0f );
		fidgetLayer->SetOrder( 1 );
		fidgetLayer->SetPrevCycle( 0.0f );
		fidgetLayer->SetCycle( 0.0f );
		fidgetLayer->m_flLayerAnimtime = gpGlobals->curtime;
	}
}
#endif


//--------------------------------------------------------------------------------------------------------
// set some pose parameters for movement and aim
#ifdef CLIENT_DLL
void CTerrorViewModel::CalcPoseParameters( C_BasePlayer *player )
{
	CStudioHdr *hdr = GetModelPtr();
	if ( !hdr )
		return;

	C_TerrorPlayer *terrorPlayer = C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
	if ( !terrorPlayer )
		return;

	C_TerrorPlayer *owner = ToTerrorPlayer( GetOwner() );
	if ( !owner )
		return;

	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( !localPlayer )
		return;

	if ( !r_drawviewmodel.GetBool() )
		return;

	static const int WeaponBodyGroup = 0;
	SetBodygroup( WeaponBodyGroup, 0 );

	static const int ArmBodyGroup = 1;
	SetBodygroup( ArmBodyGroup, owner->GetCharacter() );

	float deltaT = gpGlobals->frametime;

	// Set the move_x pose parameter
	if ( m_moveXPoseParam >= 0 )
	{
		Vector vel;
		vel = localPlayer->GetLocalVelocity();
		vel.z = 0.0f;
		float speed = vel.Length2D();
		Vector forward;
		QAngle eyeAngles = terrorPlayer->EyeAngles();
		eyeAngles[PITCH] = 0.0f;
		eyeAngles[ROLL] = 0.0f;
		AngleVectors( eyeAngles, &forward );
		vel.NormalizeInPlace();
		forward.NormalizeInPlace();
		bool backingUp = false;
		if ( vel.Dot( forward ) < -0.1f )
		{
			backingUp = true;
		}

		float runSpeed = owner->GetRunTopSpeed();
		float walkSpeed = owner->GetWalkTopSpeed();

		float minVal, maxVal, val;
		GetPoseParameterRange( m_moveXPoseParam, minVal, maxVal );

		float standVal = minVal + (maxVal - minVal) * 0.5f;
		float walkVal = standVal + (maxVal - standVal) * 0.5f;

		float standFrac = 0.75f;	// slower than this uses the stand speed
		if ( walkSpeed == runSpeed )
		{
			if ( speed < walkSpeed * standFrac )
			{
				val = standVal;
			}
			else
			{
				val = standVal + speed/walkSpeed*(maxVal-standVal)*0.5f;
			}
		}
		else
		{
			if ( speed < walkSpeed * standFrac )
			{
				val = standVal;
			}
			else if ( speed < walkSpeed )
			{
				val = standVal + speed/walkSpeed*(maxVal-standVal)*0.5f;
			}
			else
			{
				val = walkVal + (speed-walkSpeed)/(runSpeed-walkSpeed)*(maxVal-walkVal);
			}
		}

		if ( backingUp )
		{
			val = -val;
		}

		// smoothly interpolate to the target
		float currentFraction = GetPoseParameter( m_moveXPoseParam );
		float currentVal = minVal + currentFraction * ( maxVal - minVal );

		float scale = 1.0f;
		if ( fabs( currentVal ) > fabs( val ) )
		{
			scale = 2.0f;
		}

		if ( currentVal < val )
		{
			currentVal += deltaT*scale;
			currentVal = clamp( currentVal, currentVal, val );
			currentVal = MIN( currentVal, val );
		}
		else if ( currentVal > val )
		{
			currentVal -= deltaT*scale;
			currentVal = MAX( currentVal, val );
		}

		SetPoseParameter( hdr, m_moveXPoseParam, currentVal );
	}

	// Set the ver_aims pose param based on our eye pitch
	if ( m_verticalAimPoseParam >= 0 )
	{
		float minVal, maxVal, val;
		GetPoseParameterRange( m_verticalAimPoseParam, minVal, maxVal );
		float standingPitch = AngleNormalize( terrorPlayer->EyeAngles()[ PITCH ] );
		float crouchedPitch = -fabs( standingPitch );

		float viewHeightPercent = (owner->GetViewOffset().z - VEC_DUCK_VIEW.z) / (VEC_VIEW.z - VEC_DUCK_VIEW.z);

		CTerrorWeapon *pWeapon = GetOwningTerrorWeapon();
		if ( pWeapon && pWeapon->GetWeaponID() == WEAPON_MOLOTOV )
		{
			viewHeightPercent = 1.0f;
		}

		float pitch = standingPitch * viewHeightPercent + crouchedPitch * ( 1.0f - viewHeightPercent );

		float scaledPitch = (pitch + 90.0f) / 180.0f;
		val = minVal + scaledPitch * (maxVal - minVal);

		// smoothly interpolate to the target
		float currentFraction = GetPoseParameter( m_verticalAimPoseParam );
		float currentVal = minVal + currentFraction * ( maxVal - minVal );

		if ( currentVal < val )
		{
			currentVal += deltaT*10.0f;
			currentVal = MIN( currentVal, val );
		}
		else if ( currentVal > val )
		{
			currentVal -= deltaT*10.0f;
			currentVal = MAX( currentVal, val );
		}

		SetPoseParameter( hdr, m_verticalAimPoseParam, currentVal );
	}

	// Set the hor_aims pose param based on our eye pitch
	if ( m_horizAimPoseParam >= 0 )
	{
		float currentYaw = terrorPlayer->EyeAngles()[YAW];

		const float magnitude = 90.0f;
		float yawDelta = AngleNormalize(currentYaw - m_previousYaw) / magnitude;

		float newYaw = m_previousYaw + 0.15f * yawDelta * magnitude;
		if ( m_previousYaw < currentYaw )
		{
			newYaw = MAX( newYaw, currentYaw );
		}
		else if ( m_previousYaw > currentYaw )
		{
			newYaw = MIN( newYaw, currentYaw );
		}
		m_previousYaw = AngleNormalize( newYaw );
		SetPoseParameter( hdr, m_horizAimPoseParam, yawDelta );
	}
	OnLatchInterpolatedVariables( LATCH_ANIMATION_VAR );

	if ( !localPlayer->IsAlive() )
	{
		ResetPoseParameterInterpolation();
	}
}


//--------------------------------------------------------------------------------------------------------  
bool C_ViewmodelAttachmentModel::InitializeAsClientEntity( const char *pszModelName, bool bRenderWithViewModels )
{
	if ( !BaseClass::InitializeAsClientEntity( pszModelName, bRenderWithViewModels ) )
		return false;

	AddEffects( EF_BONEMERGE );
	AddEffects( EF_BONEMERGE_FASTCULL );
	AddEffects( EF_NODRAW );
	return true;
}

void C_ViewmodelAttachmentModel::SetViewmodel( C_TerrorViewModel *pVM )
{
	m_hViewmodel = pVM;
}

void C_ViewmodelAttachmentModel::GetToolRecordingState( KeyValues *msg )
{
	if ( !ToolsEnabled() )
		return;

	BaseClass::GetToolRecordingState( msg );

	msg->SetInt( "viewmodel", 1 );

	static HKeySymbol baseEntitySym = KeyValuesSystem()->GetSymbolForString( "baseentity" );
	BaseEntityRecordingState_t *pBaseEntity = (BaseEntityRecordingState_t*)msg->GetPtr( baseEntitySym );
	if ( C_TerrorPlayer *pPlayer = C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer() )
	{
		if ( C_BaseViewModel *pViewModel = pPlayer->GetViewModel() )
		{
			pBaseEntity->m_nOwner = pViewModel->entindex();
			pBaseEntity->m_bVisible = pViewModel->IsVisible();
		}
		else
		{
			pBaseEntity->m_nOwner = pPlayer->entindex();
		}
	}
}

int C_ViewmodelAttachmentModel::InternalDrawModel( int flags, const RenderableInstance_t &instance )
{
	CMatRenderContextPtr pRenderContext( materials );

	C_BaseViewModel *pViewmodel = m_hViewmodel;

	if ( pViewmodel && pViewmodel->ShouldFlipViewModel() )
		pRenderContext->CullMode( MATERIAL_CULLMODE_CW );

	int ret = BaseClass::InternalDrawModel( flags, instance );

	pRenderContext->CullMode( MATERIAL_CULLMODE_CCW );

	return ret;
}



//--------------------------------------------------------------------------------------------------------
void C_TerrorViewModel::OnSetDormant( bool bDormant )
{
	if ( bDormant )
	{
		RemoveViewmodelAddon();
	}
}

//--------------------------------------------------------------------------------------------------------
void C_TerrorViewModel::OnDataChanged( DataUpdateType_t updateType )
{
	// TODO: only update viewmodel addon here
	BaseClass::OnDataChanged( updateType );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorViewModel::UpdateViewmodelAddon( void )
{
	C_TerrorPlayer *owner = ToTerrorPlayer( GetOwner() );
	if ( !owner || owner->GetTeamNumber() != TEAM_SURVIVOR )
	{
		RemoveViewmodelAddon();
		return;
	}

	CTerrorWeapon *weapon = GetOwningTerrorWeapon();
	if ( !weapon )
	{
		RemoveViewmodelAddon();
		return;
	}

	const CTerrorWeaponInfo &weaponInfo = weapon->GetTerrorWeaponData();
	const char *addonName = weaponInfo.GetViewModelAddonName( SurvivorCharacterName( owner->GetCharacter() ), weapon->IsDualWielding() );
	if ( !addonName || !*addonName )
	{
		RemoveViewmodelAddon();
		return;
	}

	C_ViewmodelAttachmentModel *pEnt = m_viewmodelAddon.Get();

	if ( pEnt && FStrEq( m_viewmodelAddonName, addonName ) )
	{
		return;	// already have the correct addon
	}

	RemoveViewmodelAddon();

	pEnt = new class C_ViewmodelAttachmentModel;
	if ( !pEnt )
		return;

	if ( pEnt->InitializeAsClientEntity( addonName, true ) == false )
		return;

	m_viewmodelAddon = pEnt;
	V_strncpy( m_viewmodelAddonName, addonName, sizeof( m_viewmodelAddonName ) );
	pEnt->SetSkin( GetSkin() );
	pEnt->SetParent( this );
	pEnt->SetLocalOrigin( vec3_origin );
	pEnt->UpdatePartitionListEntry();
	pEnt->CollisionProp()->MarkPartitionHandleDirty();
	pEnt->UpdateVisibility();
	pEnt->SetViewmodel( this );
}


//--------------------------------------------------------------------------------------------------------
void C_TerrorViewModel::RemoveViewmodelAddon( void )
{
	C_BaseAnimating *pEnt = m_viewmodelAddon.Get();
	if ( pEnt )
	{
		pEnt->Remove();
	}
}


#endif


//--------------------------------------------------------------------------------------------------------
