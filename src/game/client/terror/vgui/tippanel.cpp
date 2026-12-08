//===== Copyright © 1996-2008, Valve Corporation, All rights reserved. ======//
//
// Purpose: Tip display during loads, lobby, etc.
//
//===========================================================================//

#include "cbase.h"

#include "tippanel.h"
#include "filesystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
CTipPanel::CTipPanel( Panel *pParent ) : EditablePanel( pParent, "tippanel" )
{
	m_iTipMode = TIP_MODE_SURVIVOR;
	m_iCurrentSurvivorTip = 0;
	m_iCurrentInfectedTip = 0;
	m_pTipIcon = NULL;

	SetupTips();
}

//--------------------------------------------------------------------------------------------------------
CTipPanel::~CTipPanel()
{
}

//--------------------------------------------------------------------------------------------------------
void CTipPanel::ApplySchemeSettings( IScheme *pScheme )
{
	ReloadScheme();
	
	BaseClass::ApplySchemeSettings( pScheme );
}

//--------------------------------------------------------------------------------------------------------
void CTipPanel::ReloadScheme( void )
{
	LoadControlSettings( "Resource/UI/TipPanel.res" );

	m_pTipIcon = dynamic_cast< CIconPanel* >( FindChildByName( "TipIcon" ) );

	NextTip();
}

//--------------------------------------------------------------------------------------------------------
void CTipPanel::ReadTips( KeyValues *pKeys, CUtlVector< sTipInfo > &tips )
{
	if ( !pKeys )
		return;

	for ( KeyValues *pKey = pKeys->GetFirstSubKey(); pKey != NULL; pKey = pKey->GetNextKey() )
	{
		sTipInfo info;
		V_strncpy( info.szTipString, pKey->GetName(), MAX_TIP_LENGTH );
		V_strncpy( info.szTipImage, pKey->GetString(), MAX_TIP_LENGTH );
		tips.AddToTail( info );
	}
}

//--------------------------------------------------------------------------------------------------------
void CTipPanel::SetupTips( void )
{
	MEM_ALLOC_CREDIT();
	KeyValues *pKV = new KeyValues( "Tips" );
	if ( !pKV->LoadFromFile( filesystem, "scripts/tips.txt", "GAME" ) )
	{
		pKV->deleteThis();
		AssertMsg( false, "failed to load transition tips!" );
		return;
	}

	ReadTips( pKV->FindKey( "SurvivorTips" ), m_survivorTips );
	ReadTips( pKV->FindKey( "InfectedTips" ), m_infectedTips );

	pKV->deleteThis();
}

//--------------------------------------------------------------------------------------------------------
void CTipPanel::SetTipMode( int iMode )
{
	Assert( iMode >= 0 && iMode < TIP_MODE_COUNT );
	m_iTipMode = iMode;
}

//--------------------------------------------------------------------------------------------------------
void CTipPanel::NextTip( void )
{
	if ( !m_survivorTips.Count() || !m_infectedTips.Count() )
		return;

	sTipInfo info;

	if( m_iTipMode == TIP_MODE_SURVIVOR )
	{
		m_iCurrentSurvivorTip = ( m_iCurrentSurvivorTip + 1 ) % m_survivorTips.Count();
		info = m_survivorTips[m_iCurrentSurvivorTip];
	}
	else if ( m_iTipMode == TIP_MODE_INFECTED )
	{
		m_iCurrentInfectedTip = ( m_iCurrentInfectedTip + 1 ) % m_infectedTips.Count();
		info = m_infectedTips[m_iCurrentInfectedTip];
	}
	else
	{
		AssertMsg( false, "Invalid tip type" );
		return;
	}

	if ( m_pTipIcon )
	{
		m_pTipIcon->SetIcon( info.szTipImage );
	}
	UTIL_SetControlStringWithKeybindings( this, "TipText", info.szTipString );
}
