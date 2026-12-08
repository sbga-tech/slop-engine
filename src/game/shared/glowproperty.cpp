//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//===========================================================================//

#include "cbase.h"
#include "glowproperty.h"

#ifdef CLIENT_DLL
#include "glowmanager.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
CGlowProperty::CGlowProperty()
{
	Init( NULL );
}

//-----------------------------------------------------------------------------
void CGlowProperty::Init( CBaseEntity *pEntity )
{
	m_pOuter = pEntity;
	m_iGlowType = 0;
	m_nGlowRange = 0;
	m_nGlowRangeMin = 0;
	m_iGlowTeam = TEAM_ANY;
	m_glowColorOverride = Color( 0, 0, 0 );
	m_bGlowing = false;
	m_bFlashing = false;
}

//-----------------------------------------------------------------------------
void CGlowProperty::Reset( void )
{
	Init( NULL );
	RemoveFromGlowList();
}


//-----------------------------------------------------------------------------
// Sets and Gets
//-----------------------------------------------------------------------------
void CGlowProperty::SetGlowState( int iGlowtype )
{
	// Ultimately, let this control what gets added to the glow list
	m_iGlowType = iGlowtype;
	switch( m_iGlowType )
	{
	case GLOWSTATE_OFF:
		RemoveFromGlowList();
		StopGlowing();
		break;

	case GLOWSTATE_USE:
	case GLOWSTATE_LOOKAT:
	case GLOWSTATE_ON:
		AddToGlowList();
		break;
	}
}

//-----------------------------------------------------------------------------
void CGlowProperty::SetGlowRange( int nRange )
{
	m_nGlowRange = nRange;
}

//-----------------------------------------------------------------------------
void CGlowProperty::SetGlowRangeMin( int nRangeMin )
{
	m_nGlowRangeMin = nRangeMin;
}

//-----------------------------------------------------------------------------
void CGlowProperty::SetGlowTeam( int iTeam )
{
	m_iGlowTeam = iTeam;
}

//-----------------------------------------------------------------------------
void CGlowProperty::SetGlowColorOverride( Color color )
{
	m_glowColorOverride = color;
	OnGlowColorChanged();
}

//-----------------------------------------------------------------------------
void CGlowProperty::OnGlowColorChanged( void )
{
	// Cache off the float values of the color, used for rendering
	for ( int i = 0; i < 3; ++i )
	{
		m_fGlowColor[i] = m_glowColorOverride.Get()[i] / 255.f;
	}
}

//-----------------------------------------------------------------------------
int CGlowProperty::GetGlowRange( void ) const
{
	return m_nGlowRange;
}

//-----------------------------------------------------------------------------
int CGlowProperty::GetGlowRangeMin( void ) const
{
	return m_nGlowRangeMin;
}


//-----------------------------------------------------------------------------
int CGlowProperty::GetGlowTeam( void ) const
{
	return m_iGlowTeam;
}

//-----------------------------------------------------------------------------
void CGlowProperty::GetGlowColorOverride( unsigned char *r, unsigned char *g, unsigned char *b ) const
{
	if ( m_glowColorOverride.Get() != Color( 0, 0, 0 ) )
	{
		*r = m_glowColorOverride.Get()[0];
		*g = m_glowColorOverride.Get()[1];
		*b = m_glowColorOverride.Get()[2];
	}

	if ( m_bFlashing.Get() )
	{
		float flFlash = 0.7f + 0.3f * sin( gpGlobals->curtime * 20.0f );
		*r *= flFlash;
		*g *= flFlash;
		*b *= flFlash;
	}
}

//-----------------------------------------------------------------------------
void CGlowProperty::GetGlowColorOverrideNormalized( float *r, float *g, float *b ) const
{
	if ( m_glowColorOverride.Get() != Color( 0, 0, 0 ) )
	{
		*r = m_fGlowColor[0];
		*g = m_fGlowColor[1];
		*b = m_fGlowColor[2];
	}

	if ( m_bFlashing.Get() )
	{
		float flFlash = 0.7f + 0.3f * sin( gpGlobals->curtime * 20.0f );
		*r *= flFlash;
		*g *= flFlash;
		*b *= flFlash;
	}
}

//-----------------------------------------------------------------------------
int CGlowProperty::GetGlowState( void ) const
{
	return m_iGlowType;
}


//-----------------------------------------------------------------------------
// Props in the glow list may or may not glow, depending on glow state
//-----------------------------------------------------------------------------
void CGlowProperty::AddToGlowList( void )
{
#ifdef CLIENT_DLL
		GetGlowManager()->AddToGlowList( this );
#endif
}

//-----------------------------------------------------------------------------
// Props not in the glow list will never glow (players are handled separately)
//-----------------------------------------------------------------------------
void CGlowProperty::RemoveFromGlowList( void )
{
#ifdef CLIENT_DLL
		GetGlowManager()->RemoveFromGlowList( this );
#endif
}

//-----------------------------------------------------------------------------
// Turn on the glow
//-----------------------------------------------------------------------------
void CGlowProperty::StartGlowing( void )
{
	m_bGlowing = true;
}

//-----------------------------------------------------------------------------
// Turn off the glow
//-----------------------------------------------------------------------------
void CGlowProperty::StopGlowing( void )
{
	m_bGlowing = false;
}

//-----------------------------------------------------------------------------
bool CGlowProperty::IsGlowing( void ) const
{
	return m_bGlowing;
}


#ifdef CLIENT_DLL
//-----------------------------------------------------------------------------
static void RecvProxy_GlowTypeChanged( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	CGlowProperty *pGlow = (CGlowProperty*)pStruct;
	pGlow->SetGlowState( pData->m_Value.m_Int );
}

void RecvProxy_GlowColorChanged( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	//Always send/receive as little endian to preserve byte order across network byte swaps
	*((uint32*)pOut) = LittleDWord((uint32)pData->m_Value.m_Int);
	CGlowProperty *pGlow = (CGlowProperty*)pStruct;
	pGlow->OnGlowColorChanged();
}
#endif


//-----------------------------------------------------------------------------
BEGIN_DATADESC_NO_BASE( CGlowProperty )
	DEFINE_FIELD( m_iGlowType, FIELD_INTEGER ),
END_DATADESC()


//-----------------------------------------------------------------------------
// Networking
//-----------------------------------------------------------------------------
BEGIN_NETWORK_TABLE_NOBASE( CGlowProperty, DT_GlowProperty )
#ifdef CLIENT_DLL
RecvPropInt( RECVINFO(m_iGlowType), 0, RecvProxy_GlowTypeChanged ),
RecvPropInt( RECVINFO(m_nGlowRange), 0, 0 ),
RecvPropInt( RECVINFO(m_nGlowRangeMin), 0, 0 ),
RecvPropInt( RECVINFO(m_glowColorOverride), 0, RecvProxy_GlowColorChanged ),
RecvPropBool( RECVINFO(m_bFlashing) ),
#else
SendPropInt( SENDINFO(m_iGlowType), 0, 0 ),
SendPropInt( SENDINFO(m_nGlowRange), 0, 0 ),
SendPropInt( SENDINFO(m_nGlowRangeMin), 0, 0 ),
SendPropInt( SENDINFO(m_glowColorOverride), 0, 0, SendProxy_Color32ToInt32 ),
SendPropBool( SENDINFO(m_bFlashing) ),
#endif
END_NETWORK_TABLE()
