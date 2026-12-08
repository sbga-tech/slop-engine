//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "addonmodel.h"
#include "model_types.h"
#include "fmtstr.h"
#include "clientterrorplayer.h"
#include "transitioningplayer.h"
#include "debugoverlay_shared.h"
#include "iviewrender.h"
#include "shaderapi/ishaderapi.h"
#include "cdll_client_int.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
ConVar cl_addon_debug( "cl_addon_debug", "0" );

					  
//--------------------------------------------------------------------------------------------------------
C_AddonProp::C_AddonProp()
{
	SetGlobalFadeScale( 0.0f );
	SetClassname( "addon" );

	m_bAnimating = false;
	m_iCurrentActivity = ACT_IDLE;
}


//--------------------------------------------------------------------------------------------------------
void C_AddonProp::SetAnimating( bool animating )
{
	m_bAnimating = animating;
}


//--------------------------------------------------------------------------------------------------------
bool C_AddonProp::IsAnimating( void )
{
	return m_bAnimating;
}


//--------------------------------------------------------------------------------------------------------
void C_AddonProp::SetParent( C_BaseEntity *pParentEntity, int iParentAttachment )
{
	BaseClass::SetParent( pParentEntity, iParentAttachment );
	if ( m_bAnimating )
	{
		FollowEntity( pParentEntity, true );
		AddEFlags( EF_BONEMERGE_FASTCULL );
	}
}


//--------------------------------------------------------------------------------------------------------
Activity C_AddonProp::TranslateActivity( Activity iActivity )
{
	C_TerrorPlayer *pPlayer = ToTerrorPlayer( GetMoveParent() );
	if ( pPlayer )
	{
		SurvivorCharacterType type = pPlayer->GetCharacter();
		switch( iActivity )
		{
		case ACT_TERROR_PULLED_RUN_RIFLE:
			return ACT_TERROR_DRAGGING_FROM_TONGUE_DEPLOY;

		case ACT_TERROR_DRAGGING_FROM_TONGUE:
			return (type == SURVIVOR_PRODUCER) ? ACT_TERROR_DRAGGING_FROM_TONGUE_FEMALE : ACT_TERROR_DRAGGING_FROM_TONGUE_MALE;

		case ACT_TERROR_CHOKING_TONGUE_GROUND:
			return (type == SURVIVOR_PRODUCER) ? ACT_TERROR_CHOKING_TONGUE_GROUND_FEMALE : ACT_TERROR_CHOKING_TONGUE_GROUND_MALE;

		case ACT_TERROR_HANGING_FROM_TONGUE:
			return (type == SURVIVOR_PRODUCER) ? ACT_TERROR_HANGING_FROM_TONGUE_FEMALE : ACT_TERROR_HANGING_FROM_TONGUE_MALE;
		}
	}

	return ACT_IDLE;
}


//--------------------------------------------------------------------------------------------------------
void C_AddonProp::SetActivity( Activity iActivity )
{
	if ( iActivity == m_iCurrentActivity )
		return;

	m_iCurrentActivity = iActivity;

	int sequence = SelectWeightedSequence( iActivity );
	if ( sequence < 0 )
		return;

	SetSequence( sequence );
	ResetSequenceInfo();
}


//--------------------------------------------------------------------------------------------------------
void C_AddonProp::UpdateAnimation( Activity iParentActivity, float flCycle )
{
	SetActivity( TranslateActivity( iParentActivity ) );
	SetCycle( flCycle );
}


//--------------------------------------------------------------------------------------------------------
const Vector& C_AddonProp::GetAbsOrigin( void ) const
{
	// FIXME: This is necessary because the addon prop is placed into the 
	// spatial partition even if it's marked as not solid
	// and raycasts during prediction call into here, which provokes
	// an error about bone access
	if ( IsBoneAccessAllowed() )
	{
		m_vecLastValidAbsOrigin = BaseClass::GetAbsOrigin();
	}
	return m_vecLastValidAbsOrigin;
}


//--------------------------------------------------------------------------------------------------------
const QAngle& C_AddonProp::GetAbsAngles( void ) const
{
	// FIXME: This is necessary because the addon prop is placed into the 
	// spatial partition even if it's marked as not solid
	// and raycasts during prediction call into here, which provokes
	// an error about bone access
	if ( IsBoneAccessAllowed() )
	{
		m_vecLastValidAbsAngles = BaseClass::GetAbsAngles();
	}
	return m_vecLastValidAbsAngles;
}


//--------------------------------------------------------------------------------------------------------
void C_AddonProp::GetRenderBounds( Vector& theMins, Vector& theMaxs )
{
	BaseClass::GetRenderBounds( theMins, theMaxs );

	const float bloat = 16.0f; // since we don't report an exact render origin, we need to bload the render bounds some to ensure the addon draws
	theMins -= Vector( bloat, bloat, bloat );
	theMaxs += Vector( bloat, bloat, bloat );
}


//----------------------------------------------------------------------------
// Sets stencil for both fast- and slow- path rendering
//----------------------------------------------------------------------------
bool C_AddonProp::ComputeStencilState( ShaderStencilState_t *pStencilState )
{
	C_BaseEntity *pMoveParent = GetMoveParent();
	if ( pMoveParent && ( pMoveParent->IsPlayer() || !pMoveParent->IsDormant() ) )
	{
		if ( ComputeGlowStencilState( ToBasePlayer( pMoveParent ), pStencilState ) )
			return true;
	}
	return BaseClass::ComputeStencilState( pStencilState );
}


//--------------------------------------------------------------------------------------------------------
bool C_AddonProp::ShouldDraw( void )
{
	C_BaseEntity *moveParent = GetMoveParent();
	if ( moveParent == NULL || moveParent->IsDormant() )
		return false;

	C_BasePlayer *pPlayer = ToBasePlayer( moveParent );
	if ( !pPlayer )
		return true;

	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	return ( pPlayer->GetPlayerRenderMode( nSlot ) == PLAYER_RENDER_THIRDPERSON );
}


//--------------------------------------------------------------------------------------------------------
/**
 * Set up our abs origin and abs angles by dirtying the spatial partition, and then render.
 */
int C_AddonProp::DrawModel( int flags, const RenderableInstance_t &instance )
{
	if ( !ShouldDraw() )	// If we've got a dormant parent, we'll still get DrawModel calls
		return 0;

	if ( cl_addon_debug.GetBool() )
	{
		C_BaseEntity *moveParent = GetMoveParent();
		if ( !moveParent )
		{
			NDebugOverlay::Sphere( GetRenderOrigin(), GetRenderAngles(), 3.0f, 255, 0, 0, 255, false, 0.1f );
		}
		else
		{
			NDebugOverlay::Line( GetRenderOrigin(), moveParent->WorldSpaceCenter(), 0, 255, 0, true, 0.1f );

			CFmtStr text( "?" );
			C_TerrorPlayer *player = ToTerrorPlayer( moveParent );
			if ( player )
			{
				text.sprintf( "%d: %s%s", player->entindex(), player->GetPlayerName(), (player->IsDormant() ? " (dormant)" : "") );
			}
			else
			{
				C_TransitioningPlayer *player = dynamic_cast< C_TransitioningPlayer * >( moveParent );
				if ( player )
				{
					text.sprintf( "[TRANSITIONING] %d: %s%s", player->entindex(), player->GetPlayerName(), (player->IsDormant() ? " (dormant)" : "") );
				}
				else if ( moveParent )
				{
					text.sprintf( "%d: %s%s", moveParent->entindex(), moveParent->GetClassname(), ( moveParent->IsDormant() ? " (dormant)" : "") );
				}
			}
			NDebugOverlay::Text( GetRenderOrigin(), text.Access(), false, 0.1f );
		}
	}

	int ret = BaseClass::DrawModel( flags, instance );
	return ret;
}

