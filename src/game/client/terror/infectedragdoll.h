//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//

#ifndef INFECTEDRAGOLL_H
#define INFECTEDRAGOLL_H

struct InfectedWoundRenderData_t;

class C_Guts;

#ifdef _WIN32
#pragma once
#endif


class C_InfectedRagdoll : public C_ClientRagdoll2
{
public:
	DECLARE_CLASS( C_InfectedRagdoll, C_ClientRagdoll2 );

	C_InfectedRagdoll( bool bRestoring = true , bool fullInit = true);

	virtual void GetToolRecordingState( KeyValues *msg );

	virtual void Release();	
	virtual C_InfectedRagdoll *MyInfectedRagdollPointer( void ) { return this; }

	virtual bool Simulate();	

	virtual void SUB_Remove();

	// Overridden to encode skin tint, color tint, and sheet index.
	virtual void GetColorModulation( float *pColor );

	void	SetGuts( int iWoundSlot, C_Guts *pGuts )	{ m_pGuts[iWoundSlot] = pGuts; }
	C_Guts* GetGuts( int iWoundSlot) const				{ return m_pGuts[iWoundSlot]; }

	void SetDamageCutout( int iCutoutIndex, const Vector &vCenter, const Vector &vLookat, const Vector &vUp, const Vector &vScale, const Vector4D &vUvScaleBias,
		const Vector2D &vUvBiasPreClamp );
	bool IsDamageCutoutActive( int iCutoutIndex ) const;

	void SetActiveWound( int iWoundSlot, int iWound )	{ Assert(iWoundSlot < 2); m_iWound[iWoundSlot] = iWound; }
	int  GetActiveWound( int iWoundSlot )				{ Assert(iWoundSlot < 2); return m_iWound[iWoundSlot]; }

	const Vector &GetDamageCutoutCenter( int index ) const;
	const Vector &GetDamageCutoutLookat( int index ) const;
	const Vector &GetDamageCutoutUp( int index ) const;
	const Vector &GetDamageCutoutScale( int index ) const;
	const Vector4D &GetDamageCutoutUvScaleBias( int index ) const;
	const Vector2D &GetDamageCutoutUvBiasPreClamp( int iCutoutIndex ) const;

	void SetSkinTint( int tint )		{ m_nSkinTint = tint; }
	void SetColorTint( int tint )		{ m_nColorTint = tint; }
	void SetSheetIndex( int index )		{ m_nSheetIndex = index; }

	int GetSkinTint() const				{ return m_nSkinTint; }
	int GetColorTint() const			{ return m_nColorTint; }
	int GetSheetIndex() const			{ return m_nSheetIndex; }

	void SetVisor( C_BaseAnimating *pVisor )  { m_pVisor = pVisor; }

	void SetShadowDrawMaterial( IMaterial *pMat ) { m_pShadowDrawMaterial = pMat; }

	void SetBurningTimer( float time );

	// Inherited from IClientModelRenderable
public:
	virtual bool GetRenderData( void *pData, ModelDataCategory_t nCategory );

	// Inherited from IClientRenderable
public:
	virtual IMaterial *GetShadowDrawMaterial();

private:
	bool ComputeWoundRenderData( InfectedWoundRenderData_t *pData );

	IntervalTimer m_burningTimer;

	struct sDamageCutoutRagdollData
	{
		bool		bActive;
		Vector		vCenter;
		Vector		vLookat;
		Vector		vUp;
		Vector		vScale;
		Vector4D	vUvScaleBias;
		Vector2D	vUvBiasPreClamp;
	};

	int m_iWound[2];

	sDamageCutoutRagdollData m_DamageCutoutRagdollData[MAX_DAMAGE_CUTOUTS];
	C_Guts *m_pGuts[2];

	C_BaseAnimating *m_pVisor;

	int m_nSkinTint;
	int m_nColorTint;
	int m_nSheetIndex;
	IMaterial *m_pShadowDrawMaterial;

	CountdownTimer m_RefireParticleTimer;
};




#endif  // INFECTEDRAGOLL_H