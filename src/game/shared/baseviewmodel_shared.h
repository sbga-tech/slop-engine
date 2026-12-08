//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//===========================================================================//

#ifndef BASEVIEWMODEL_SHARED_H
#define BASEVIEWMODEL_SHARED_H
#ifdef _WIN32
#pragma once
#endif

#include "predictable_entity.h"
#include "utlvector.h"
#include "baseplayer_shared.h"
#include "shared_classnames.h"

#if defined( CLIENT_DLL )
#define CTerrorWeapon C_TerrorWeapon
#endif

class CBaseCombatWeapon;
class CTerrorWeapon;
class CBaseCombatCharacter;
class CVGuiScreen;

#if defined( CLIENT_DLL )
#define CBaseViewModel C_BaseViewModel
#undef CBaseCombatWeapon
#define CBaseCombatWeapon C_BaseCombatWeapon
#endif

#define VIEWMODEL_INDEX_BITS 1

// TERROR:
enum
{
	VIEWMODEL_FIRE_LAYER = 0,
	VIEWMODEL_FIREFADE_LAYER,
	VIEWMODEL_FIDGET_LAYER,
	VIEWMODEL_MELEE_LAYER,
	VIEWMODEL_NUM_LAYERS
};
#define VIEWMODEL_LAYER_BITS 2

#ifdef CLIENT_DLL
class C_ViewmodelWeapon : public C_BaseAnimating
{
public:
	DECLARE_CLASS( C_ViewmodelWeapon, C_BaseAnimating );

	void SetWorldModel( const char *worldModel )
	{
		m_worldModel = worldModel;
	}

	const char *GetWorldModel( void ) const
	{
		return m_worldModel;
	}

	virtual bool ShouldDraw( void );

private:
	const char *m_worldModel;
};
#endif

class CBaseViewModel : public CBaseAnimatingOverlay
{
	DECLARE_CLASS( CBaseViewModel, CBaseAnimatingOverlay );
public:
	typedef CHandle< CBaseCombatWeapon > CBaseCombatWeaponHandle;

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

#if !defined( CLIENT_DLL )
	DECLARE_DATADESC();
#endif

							CBaseViewModel( void );
							~CBaseViewModel( void );


	bool IsViewable(void) { return false; }

	virtual void					UpdateOnRemove( void );

	// Weapon client handling
	virtual void			SendViewModelMatchingSequence( int sequence );
	virtual void			SetWeaponModel( const char *pszModelname, CBaseCombatWeapon *weapon );

	virtual void			CalcViewModelLag( Vector& origin, QAngle& angles, QAngle& original_angles );
	virtual void			CalcViewModelView( CBasePlayer *owner, const Vector& eyePosition, 
								const QAngle& eyeAngles );
	virtual void			AddViewModelBob( CBasePlayer *owner, Vector& eyePosition, QAngle& eyeAngles ) {};

	// Initializes the viewmodel for use							
	void					SetOwner( CBaseEntity *pEntity );
	void					SetIndex( int nIndex );
	// Returns which viewmodel it is
	int						ViewModelIndex( ) const;
	virtual int				ObjectCaps() { return 0; }

	virtual void			Precache( void );

	virtual void			Spawn( void );

	virtual CBaseEntity *GetOwner( void ) { return m_hOwner; };

	virtual void			AddEffects( int nEffects );
	virtual void			RemoveEffects( int nEffects );

	void					SpawnControlPanels();
	void					DestroyControlPanels();
	void					SetControlPanelsActive( bool bState );
	void					ShowControlPanells( bool show );

	virtual CBaseCombatWeapon *GetOwningWeapon( void );

	virtual bool			IsSelfAnimating()
	{
		return true;
	}

	Vector					m_vecLastFacing;

	virtual bool			IsViewModel() const { return true; }

#if !defined( CLIENT_DLL )
	virtual int				UpdateTransmitState( void );
	virtual int				ShouldTransmit( const CCheckTransmitInfo *pInfo );
	virtual void			SetTransmit( CCheckTransmitInfo *pInfo, bool bAlways );
#else

	virtual CStudioHdr *	OnNewModel( void );

	virtual void ProcessMuzzleFlashEvent();

	virtual void			FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );

	virtual void			OnDataChanged( DataUpdateType_t updateType );
	virtual void			PostDataUpdate( DataUpdateType_t updateType );
#ifdef CLIENT_DLL
	virtual C_BasePlayer	*GetPredictionOwner( void );
#endif

	virtual bool			Interpolate( float currentTime );

	bool					ShouldFlipViewModel();
	void					UpdateAnimationParity( void );

	virtual void			ApplyBoneMatrixTransform( matrix3x4_t& transform );

	virtual bool			ShouldDraw();
	virtual int				DrawModel( int flags, const RenderableInstance_t &instance );
	int						DrawOverriddenViewmodel( int flags, const RenderableInstance_t &instance );
	virtual uint8			OverrideAlphaModulation( uint8 nAlpha );
	RenderableTranslucencyType_t ComputeTranslucencyType( void );
	float					ComputeElapsedTime( C_BasePlayer *pPlayer, float flGameTime, float flBaseTime );

	// Should this object cast shadows?
	virtual ShadowType_t	ShadowCastType() { return SHADOWS_NONE; }

	// Should this object receive shadows?
	virtual bool			ShouldReceiveProjectedTextures( int flags )
	{
		return false;
	}

	virtual void			GetBoneControllers(float controllers[MAXSTUDIOBONECTRLS]);

	// See C_StudioModel's definition of this.
	virtual void			UncorrectViewModelAttachment( Vector &vOrigin );

	// (inherited from C_BaseAnimating)
	virtual void			FormatViewModelAttachment( int nAttachment, matrix3x4_t &attachmentToWorld );

	CBaseCombatWeapon		*GetWeapon() const { return m_hWeapon.Get(); }

	int						GetLayerSequence( void ) const { return m_nLayerSequence; }

	virtual bool			ShouldResetSequenceOnNewModel( void ) { return false; }

	// Attachments
	virtual int				LookupAttachment( const char *pAttachmentName );
	virtual bool			GetAttachment( int number, matrix3x4_t &matrix );
	virtual bool			GetAttachment( int number, Vector &origin );
	virtual	bool			GetAttachment( int number, Vector &origin, QAngle &angles );
	virtual bool			GetAttachmentVelocity( int number, Vector &originVel, Quaternion &angleVel );
	void					OnLayerStartTimeReceived( float newTime );

#ifdef CLIENT_DLL
	virtual void			ModifyPlayerView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );

	// Turn this into a generic query for attachment points we've previously looked up by name
	virtual int				GetMuzzleAttachment( bool bDualWielding, bool bFiringRightSide ) { return 0; }
#endif


private:
	CBaseViewModel( const CBaseViewModel & ); // not defined, not accessible

#endif

private:
// FTYPEDESC_INSENDTABLE STUFF
	CNetworkVar( int, m_nViewModelIndex );		// Which viewmodel is it?
	// Used to force restart on client, only needs a few bits
	CNetworkVar( int, m_nAnimationParity );
	CNetworkVar( int, m_nLayerSequence );
	CNetworkVar( int, m_nLayer );
	CNetworkVar( float, m_flLayerStartTime );		// For when we cycle spectators
	CNetworkVar( CBaseCombatWeaponHandle, m_hWeapon );
// FTYPEDESC_INSENDTABLE STUFF (end)

	CNetworkHandle( CBaseEntity, m_hOwner );				// Player or AI carrying this weapon

	// soonest time Update will call WeaponIdle
	float					m_flTimeWeaponIdle;							

	Activity				m_Activity;

	// Weapon art
	string_t				m_sVMName;			// View model of this weapon
	string_t				m_sAnimationPrefix;		// Prefix of the animations that should be used by the player carrying this weapon

#if defined( CLIENT_DLL )
	int						m_nOldAnimationParity;

	float					m_previousElapsedTime;	// original cycle interp couldn't handle pose params affecting cycle rate
	float					m_previousCycle;		// original cycle interp couldn't handle pose params affecting cycle rate
	bool					m_checkForLayerRestart;	// PostDataUpdate should check if m_flLayerStartTime can start a new layer, for when we cycle spectators

	int						m_oldLayerSequence;
	int						m_oldLayer;
	float					m_oldLayerStartTime;
#endif


#ifdef CLIENT_DLL
	CHandle< C_ViewmodelWeapon > m_hWeaponModel;
	int	m_iCameraAttachment;
	QAngle m_vecLastCameraAngles;
#endif

	// Control panel
	typedef CHandle<CVGuiScreen>	ScreenHandle_t;
	CUtlVector<ScreenHandle_t>	m_hScreens;
};

inline CBaseViewModel *ToBaseViewModel( CBaseAnimating *pAnim )
{
	if ( pAnim && pAnim->IsViewModel() )
		return assert_cast<CBaseViewModel *>(pAnim);
	return NULL;
}

inline CBaseViewModel *ToBaseViewModel( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return NULL;
	return ToBaseViewModel(pEntity->GetBaseAnimating());
}

#endif // BASEVIEWMODEL_SHARED_H
