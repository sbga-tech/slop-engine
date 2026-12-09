// ClientWitch.cpp
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "clientwitch.h"
#include "clientterrorplayer.h"
#include "terrorshared.h"
#include "iefx.h"
#include "dlight.h"
#include "debugoverlay_shared.h"
#include "model_types.h"
#include "shaderapi/ishaderapi.h"
#include "vprof.h"

#ifndef	NO_STEAM
#include "CegClientWrapper.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar ZombieAvoidTeammates;
ConVar WitchRageSmoothing( "z_witch_rage_smoothing", "0.9" );

ConVar cl_witch_glow_idle_r( "cl_witch_glow_idle_r", "0.2", FCVAR_RELEASE, "Color of idle witch glow" );
ConVar cl_witch_glow_idle_g( "cl_witch_glow_idle_g", "0.4", FCVAR_RELEASE, "Color of idle witch glow" );
ConVar cl_witch_glow_idle_b( "cl_witch_glow_idle_b", "0.2", FCVAR_RELEASE, "Color of idle witch glow" );

ConVar cl_witch_glow_angry_r( "cl_witch_glow_angry_r", "1.0", FCVAR_RELEASE, "Color of angry witch glow" );
ConVar cl_witch_glow_angry_g( "cl_witch_glow_angry_g", "0", FCVAR_RELEASE, "Color of angry witch glow" );
ConVar cl_witch_glow_angry_b( "cl_witch_glow_angry_b", "0", FCVAR_RELEASE, "Color of angry witch glow" );

ConVar cl_witch_glow_range( "cl_witch_glow_range", "1500", FCVAR_RELEASE, "Distance at which the witch stops glowing");

extern ConVar GlowBrightness;

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT( C_Witch, DT_Witch, Witch )

#ifdef INFECTED_CLIENT_SIDE_ANIMATION
	RecvPropFloat( RECVINFO( m_rage ) ),
	RecvPropFloat( RECVINFO( m_wanderRage ) ),
#endif // INFECTED_CLIENT_SIDE_ANIMATION

END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
C_Witch::C_Witch()
{
	m_ragePoseParameter = -1;
	m_rage = m_smoothedRage = 0.0f;
	m_pLight = NULL;

	// We don't want the witch to use the common infected wound cutout system
	EnableWounds( false );
}


//--------------------------------------------------------------------------------------------------------
C_Witch::~C_Witch()
{
#if !defined(NO_STEAM) && defined(USE_CEG)
	Steamworks_TestSecret() ; 
#endif
	RemoveELight();
}


//--------------------------------------------------------------------------------------------------------
/**
 * Witches don't want the avoidance
 */
bool C_Witch::ShouldCollide( int collisionGroup, int contentsMask ) const
{
	return C_NextBotCombatCharacter::ShouldCollide( collisionGroup, contentsMask );
}


//--------------------------------------------------------------------------------------------------------
RagdollType C_Witch::GetRagdollType( void ) const
{
	return RAGDOLL_BOSS;
}


//--------------------------------------------------------------------------------------------------------
bool C_Witch::Simulate( void )
{
	BaseClass::Simulate();

	SimulateELight();
	UpdateFireDlight();
	return true;
}

//--------------------------------------------------------------------------------------------------------
static ConVar cl_witch_light_offset_x( "cl_witch_light_offset_x", "10", FCVAR_CHEAT );
static ConVar cl_witch_light_offset_y( "cl_witch_light_offset_y", "0", FCVAR_CHEAT );
static ConVar cl_witch_light_offset_z( "cl_witch_light_offset_z", "35", FCVAR_CHEAT );
static ConVar cl_witch_light_offset_z_max( "cl_witch_light_offset_z_max", "30", FCVAR_CHEAT );
static ConVar cl_witch_light_brightness( "cl_witch_light_brightness", "5", FCVAR_CHEAT );
static ConVar cl_witch_light_radius( "cl_witch_light_radius", "60", FCVAR_CHEAT );
static ConVar cl_witch_light_debug( "cl_witch_light_debug", "0", FCVAR_CHEAT );
static ConVar cl_witch_light_enable( "cl_witch_light_enable", "1", FCVAR_CHEAT );
static ConVar cl_witch_light_cone( "cl_witch_light_cone", "45", FCVAR_CHEAT );
static ConVar cl_witch_light_color_r( "cl_witch_light_color_r", "255", FCVAR_CHEAT );
static ConVar cl_witch_light_color_g( "cl_witch_light_color_g", "0", FCVAR_CHEAT );
static ConVar cl_witch_light_color_b( "cl_witch_light_color_b", "0", FCVAR_CHEAT );

// Adds an elight to the witch
void C_Witch::SimulateELight()
{
	if( !cl_witch_light_enable.GetBool() )
	{
		RemoveELight();
		return;
	}

	if ( m_pLight == NULL )
	{
		m_pLight = effects->CL_AllocElight( LIGHT_INDEX_PLAYER_BRIGHT + index );
	}
	Assert( m_pLight );
	m_pLight->m_pExclusiveLightReceiver = GetClientRenderable();

	Vector eyePos;
	int iLightAttachment = LookupAttachment( "reye" );
	if( !GetAttachment( iLightAttachment, eyePos ) )
	{
		return;
	}

	Vector origin( GetRenderOrigin() );
	QAngle angles( GetRenderAngles() );

	matrix3x4_t matRenderToWorld;
	Vector eyePosRS;
	AngleMatrix( angles, origin, matRenderToWorld );
	VectorITransform( eyePos, matRenderToWorld, eyePosRS );

	Vector vecForward, vecRight, vecUp;
	AngleVectors( angles, &vecForward, &vecRight, &vecUp );

	// offset light pos from eye height
	eyePosRS.z = MAX( eyePosRS.z, cl_witch_light_offset_z_max.GetFloat() );

	Vector pos = origin + cl_witch_light_offset_x.GetFloat() * vecForward + 
		cl_witch_light_offset_y.GetFloat() * vecRight + 
		( cl_witch_light_offset_z.GetFloat() + eyePosRS.z ) * vecUp;

	m_pLight->origin = pos;
	m_pLight->radius = cl_witch_light_radius.GetFloat();
	m_pLight->decay = 0.0f;

	m_pLight->m_Direction = -vecUp;
	m_pLight->m_OuterAngle = cl_witch_light_cone.GetFloat();
	m_pLight->m_InnerAngle = m_pLight->m_OuterAngle;

	if( cl_witch_light_debug.GetBool() )
	{
		NDebugOverlay::Axis( pos, angles, 10.0f, true, 0.0f );
	}

	// point light
	//m_pLight->m_OuterAngle = 0.0f;

	m_pLight->die = gpGlobals->curtime + 1e6;	// make sure the light never dies

	m_pLight->color.r = cl_witch_light_color_r.GetInt();
	m_pLight->color.g = cl_witch_light_color_g.GetInt();
	m_pLight->color.b = cl_witch_light_color_b.GetInt();
	m_pLight->color.exponent = cl_witch_light_brightness.GetInt();
}


//--------------------------------------------------------------------------------------------------------
void C_Witch::RemoveELight()
{
	if( m_pLight )
	{
		m_pLight->die = gpGlobals->curtime;
	}
	m_pLight = NULL;
}


//--------------------------------------------------------------------------------------------------------
//static void GetWitchGlowColor( float *r, float *g, float *b, float flRage )
//{
//	Vector vGlowColor( cl_witch_glow_idle_r.GetFloat(), cl_witch_glow_idle_g.GetFloat(), cl_witch_glow_idle_b.GetFloat() );
//	if ( flRage > 0.f )
//	{
//		// Tweak the glow color based on the witch's rage level
//		Vector vIdleColor( vGlowColor );
//		Vector vAngryColor( cl_witch_glow_angry_r.GetFloat(), cl_witch_glow_angry_g.GetFloat(), cl_witch_glow_angry_b.GetFloat() );
//		vGlowColor = Lerp( flRage, vIdleColor, vAngryColor );
//	}
//
//	*r = vGlowColor[0];
//	*g = vGlowColor[1];
//	*b = vGlowColor[2];
//
//	if ( IsX360() )
//	{
//		*r = SrgbGammaTo360Gamma( *r );
//		*g = SrgbGammaTo360Gamma( *g );
//		*b = SrgbGammaTo360Gamma( *b );
//	}
//
//	*r *= GlowBrightness.GetFloat();
//	*g *= GlowBrightness.GetFloat();
//	*b *= GlowBrightness.GetFloat();
//}


//--------------------------------------------------------------------------------------------------------
void C_Witch::UpdateBody( void )
{
	BaseClass::UpdateBody();

	float flRage = m_rage;
#ifdef INFECTED_CLIENT_SIDE_ANIMATION
	if ( m_ragePoseParameter >= 0 )
	{
		float smoothAmount = WitchRageSmoothing.GetFloat();

		// smoothAmount = 1 when host_timescale is 0, unchanged when host_timescale is 1
		smoothAmount = Lerp( engine->GetTimescale(), 1.0f, smoothAmount );

		m_smoothedRage = m_smoothedRage * smoothAmount + m_rage * ( 1 - smoothAmount );
		SetPoseParameter( m_ragePoseParameter, m_smoothedRage );

		flRage = m_smoothedRage;
	}

	if ( m_wanderRagePoseParameter >= 0 )
	{
		float smoothAmount = WitchRageSmoothing.GetFloat();

		// smoothAmount = 1 when host_timescale is 0, unchanged when host_timescale is 1
		smoothAmount = Lerp( engine->GetTimescale(), 1.0f, smoothAmount );

		m_smoothedWanderRage = m_smoothedWanderRage * smoothAmount + m_wanderRage * ( 1 - smoothAmount );
		SetPoseParameter( m_wanderRagePoseParameter, m_smoothedWanderRage );
	}
#endif // INFECTED_CLIENT_SIDE_ANIMATION

	//float r, g, b;
	//GetWitchGlowColor( &r, &g, &b, flRage );
	//GlowProp()->SetGlowColorOverride( Color( 255 * r, 255 * g, 255 * b ) );
}


//--------------------------------------------------------------------------------------------------------
CStudioHdr *C_Witch::OnNewModel( void )
{
	CStudioHdr *hdr = BaseClass::OnNewModel();

	m_ragePoseParameter = LookupPoseParameter( "rage" );
	m_wanderRagePoseParameter = LookupPoseParameter( "wander_rage" );

	// Let the witch glow for the infected team
	//GlowProp()->SetGlowState( GLOWSTATE_ON );
	//GlowProp()->SetGlowTeam( TEAM_ZOMBIE );
	//GlowProp()->SetGlowRange( cl_witch_glow_range.GetFloat() );

	return hdr;
}


//--------------------------------------------------------------------------------------------------------
const char *C_Witch::GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const
{
	static char s_footstepSound[64];
	V_snprintf( s_footstepSound, sizeof( s_footstepSound ), "Witch.%s", baseSound );
	return s_footstepSound;
}


//--------------------------------------------------------------------------------------------------------
void C_Witch::GetGlowColor( float *r, float *g, float *b, float *a ) const
{
	*r = 0.0f;
	*g = 0.0f;
	*b = 0.0f;
	*a = 0.0f;

	extern ConVar spec_keep_team_glows;
	C_TerrorPlayer *localPlayer = spec_keep_team_glows.GetBool() ? C_TerrorPlayer::GetLocalTerrorPlayer() : C_TerrorPlayer::GetLocalOrInEyeTerrorPlayer();
	if ( !localPlayer || !IsAlive() || const_cast<C_Witch*>(this)->IsDormant() || localPlayer->GetTeamNumber() != TEAM_ZOMBIE )
	{
		return;
	}

	if ( GetMainActivity() == ACT_TERROR_DIE_WHILE_RUNNING	||
		 GetMainActivity() == ACT_TERROR_DIE_FROM_STAND		|| 
		 HasRagdolled() )
	{
		return;
	}


	float cameraDistance = ( localPlayer->EyePosition() - EyePosition() ).Length();

	const float NoGlowAlpha = 0.5f;
	const float NoGlowDistance = 500.0f;
	const float FullGlowDistance = 1500.0f;

	float rangeAlpha = 0.0f;
	if ( cameraDistance <= NoGlowDistance )
	{
		rangeAlpha = NoGlowAlpha;
	}
	else if ( cameraDistance >= FullGlowDistance )
	{
		rangeAlpha = 1.0f;
	}
	else
	{
		rangeAlpha = 1.0f - ( FullGlowDistance - cameraDistance ) / ( FullGlowDistance - NoGlowDistance );	// 0..1
		rangeAlpha = NoGlowAlpha + rangeAlpha * (1.0f - NoGlowAlpha);	// NoGlowAlpha..1
	}

	if ( rangeAlpha > 0 )
	{
		*a = rangeAlpha;

		// lerp from white to red as we get angry
		const float r0 = 0.6f, g0 = 0.8f, b0 = 1.0f;
		const float r1 = 1.0f, g1 = 0.0f, b1 = 0.0f;
		const float t = MAX(m_rage, m_wanderRage); // angrrrry!!

		*r = Lerp( t, r0, r1 );
		*g = Lerp( t, g0, g1 );
		*b = Lerp( t, b0, b1 );

		if ( IsX360() )
		{
			*r = SrgbGammaTo360Gamma( *r );
			*g = SrgbGammaTo360Gamma( *g );
			*b = SrgbGammaTo360Gamma( *b );
		}

		*r *= GlowBrightness.GetFloat();
		*g *= GlowBrightness.GetFloat();
		*b *= GlowBrightness.GetFloat();
	}
}

//--------------------------------------------------------------------------------------------------------
int C_Witch::DrawModel( int flags, const RenderableInstance_t &instance )
{
	if ( ( flags & STUDIO_RENDER ) && ( flags & STUDIO_SHADOWDEPTHTEXTURE ) == 0 )
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		const int slot = GET_ACTIVE_SPLITSCREEN_SLOT();
		m_renderFrame[slot] = gpGlobals->framecount;
	}

	return BaseClass::DrawModel( flags, instance );
}



//--------------------------------------------------------------------------------------------------------
bool C_Witch::ComputeStencilState( ShaderStencilState_t *pStencilState )
{
	float flR, flG, flB, flGlowAlpha;
	GetGlowColor( &flR, &flG, &flB, &flGlowAlpha );
	uint32 nMask = 0;

	if ( flGlowAlpha > 0.0f )
	{
		nMask = 0x2; // Use item and ability target use 0x2
	}

	if ( nMask == 0 )
	{
		return false;
	}

	pStencilState->m_bEnable = true;
	pStencilState->m_nWriteMask = nMask;
	pStencilState->m_nReferenceValue = nMask;
	pStencilState->m_CompareFunc = SHADER_STENCILFUNC_ALWAYS;
	pStencilState->m_PassOp = SHADER_STENCILOP_SET_TO_REFERENCE;
	pStencilState->m_FailOp = SHADER_STENCILOP_KEEP;
	pStencilState->m_ZFailOp = SHADER_STENCILOP_SET_TO_REFERENCE;

	return true;
}

//--------------------------------------------------------------------------------------------------------
bool C_Witch::GetRenderData( void *pData, ModelDataCategory_t nCategory )
{
	if ( nCategory == MODEL_DATA_STENCIL )
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		const int slot = GET_ACTIVE_SPLITSCREEN_SLOT();
		m_renderFrame[ slot ] = gpGlobals->framecount;
	}

	return BaseClass::GetRenderData( pData, nCategory );
}