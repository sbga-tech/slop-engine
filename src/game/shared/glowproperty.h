//======== Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Adds a glow effect to props
//
//=============================================================================//

#ifndef GLOWPROPERTY_H
#define GLOWPROPERTY_H
#ifdef _WIN32
#pragma once
#endif

#include "networkvar.h"

// Matches "Glow" base class in Base.fgd
enum
{
	GLOWSTATE_OFF,
	GLOWSTATE_USE,
	GLOWSTATE_LOOKAT,
	GLOWSTATE_ON,
};

//-----------------------------------------------------------------------------
class CGlowProperty
{
	DECLARE_CLASS_NOBASE( CGlowProperty );
	DECLARE_EMBEDDED_NETWORKVAR();
	DECLARE_DATADESC();

public:
	CGlowProperty();

	void Init( CBaseEntity *pEntity );
	void Reset( void );

	void SetGlowState( int iType );
	void SetGlowRange( int nRange );
	void SetGlowRangeMin( int nRangeMin );
	void SetGlowTeam( int iTeam );
	void SetGlowColorOverride( Color color );

	int GetGlowState( void ) const;
	int GetGlowRange( void ) const;
	int GetGlowRangeMin( void ) const;
	int GetGlowTeam( void ) const;
	void GetGlowColorOverride( unsigned char *r, unsigned char *g, unsigned char *b ) const;
	void GetGlowColorOverrideNormalized( float *r, float *g, float *b ) const;
	
	void OnGlowColorChanged( void );

	void StartGlowing( void );
	void StopGlowing( void );
	
	bool IsGlowing( void ) const;

	void SetFlashing( bool bFlash ) { m_bFlashing = bFlash; }
	bool IsFlashing( void ) const { return m_bFlashing.Get(); }

	// Accessors to the property owner
	CBaseEntity *GetOuter( void );
	const CBaseEntity *GetOuter( void ) const;

private:
	void AddToGlowList( void );
	void RemoveFromGlowList( void );

	CNetworkVar( int, m_iGlowType );
	CNetworkVar( int, m_nGlowRange );
	CNetworkVar( int, m_nGlowRangeMin );
	CNetworkVar( Color, m_glowColorOverride );
	CNetworkVar( bool, m_bFlashing );

	Vector m_fGlowColor;

	int m_iGlowTeam;
	bool m_bGlowing;
	CBaseEntity *m_pOuter;
};

//-----------------------------------------------------------------------------
// Accessor to the property owner
//-----------------------------------------------------------------------------
inline CBaseEntity *CGlowProperty::GetOuter()
{
	return m_pOuter;
}

inline const CBaseEntity *CGlowProperty::GetOuter() const
{
	return m_pOuter;
}

//-----------------------------------------------------------------------------
// For networking
//-----------------------------------------------------------------------------
#ifdef CLIENT_DLL
EXTERN_RECV_TABLE( DT_GlowProperty );
#else
EXTERN_SEND_TABLE( DT_GlowProperty );
#endif


#endif // GLOWPROPERTY_H
