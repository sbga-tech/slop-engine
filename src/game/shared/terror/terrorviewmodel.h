//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef TERRORVIEWMODEL_H
#define TERRORVIEWMODEL_H
#ifdef _WIN32
#pragma once
#endif

#include "predicted_viewmodel.h"
#include "weapons/terrorweapon.h"

#if defined( CLIENT_DLL )
#define CTerrorViewModel C_TerrorViewModel

// High bit available for glows, to mask out glows behind viewmodels
#define VIEWMODEL_GLOW_BIT (0x1 << 7)
#endif

#if defined( CLIENT_DLL )

class C_TerrorViewModel;

//--------------------------------------------------------------------------------------------------------
class C_ViewmodelAttachmentModel : public C_BaseAnimating
{
	DECLARE_CLASS( C_ViewmodelAttachmentModel, C_BaseAnimating );
public:

	bool InitializeAsClientEntity( const char *pszModelName, bool bRenderWithViewModels );

	void SetViewmodel( C_TerrorViewModel *pVM );
	virtual void GetToolRecordingState( KeyValues *msg );
	virtual int InternalDrawModel( int flags, const RenderableInstance_t &instance );

private:
	CHandle< C_TerrorViewModel > m_hViewmodel;
};

#endif // CLIENT_DLL

//--------------------------------------------------------------------------------------------------------
class CTerrorViewModel : public CPredictedViewModel
{
	DECLARE_CLASS( CTerrorViewModel, CPredictedViewModel );
public:

	DECLARE_NETWORKCLASS();

	CTerrorViewModel( void );
	virtual ~CTerrorViewModel( void );
	virtual void Precache( void );

	virtual void CalcViewModelLag( Vector& origin, QAngle& angles, QAngle& original_angles );
	virtual void CalcViewModelView( CBasePlayer *owner, const Vector& eyePosition, const QAngle& eyeAngles );
#ifdef CLIENT_DLL
	virtual int	DrawModel( int flags, const RenderableInstance_t &instance );
	virtual CStudioHdr *OnNewModel( void );
	virtual bool Simulate( void );
	virtual void OnDataChanged( DataUpdateType_t updateType );
	virtual void OnSetDormant( bool bDormant );

	virtual int GetMuzzleAttachment( bool bDualWielding, bool bFiringRightSide );
	int GetShellAttachment( bool bDualWielding, bool bFiringRightSide );
#endif


#ifdef CLIENT_DLL
	virtual void OnNewParticleEffect( const char *pszParticleName, CNewParticleEffect *pNewParticleEffect );
	virtual void OnParticleEffectDeleted( CNewParticleEffect *pParticleEffect );
#endif

	CTerrorWeapon *GetOwningTerrorWeapon( void );
	void UpdateViewmodelAddon( void );

private:

#ifdef CLIENT_DLL
	CTerrorViewModel( const CTerrorViewModel & ); // not defined, not accessible

	void					LookupPoseParameters( CStudioHdr *hdr );
	void					CalcPoseParameters( C_BasePlayer *player );
	void					UpdateFidget( C_BasePlayer *player );
	void					UpdateParticles( int nSlot );
	int						m_moveXPoseParam;
	int						m_verticalAimPoseParam;
	int						m_horizAimPoseParam;
	float					m_previousYaw;			// for calculating m_horizAimPoseParam
	CountdownTimer			m_fidgetTimer;			// Timer for starting fidget anims

	CUtlReference<CNewParticleEffect> m_viewmodelParticleEffect;
	CUtlReference<CNewParticleEffect> m_viewmodelParticleEffect2;
	
	void RemoveViewmodelAddon( void );
	CHandle< C_ViewmodelAttachmentModel > m_viewmodelAddon;
	char m_viewmodelAddonName[64];

	int	m_iMuzzleFlashAttachment;
	int	m_iMuzzleFlashAttachment_Right;
	int	m_iMuzzleFlashAttachment_Left; 
	int	m_iEjectBrassAttachment_Normal;
	int	m_iEjectBrassAttachment_Right;
	int	m_iEjectBrassAttachment_Left;

#endif
};


#endif // TERRORVIEWMODEL_H
