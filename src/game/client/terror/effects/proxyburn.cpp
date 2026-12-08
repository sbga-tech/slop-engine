// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "functionproxy.h"
#include "clientterrorplayer.h"

#include "imaterialproxydict.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
class CProxyBurn : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyBurn::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyBurn::OnBind( void *pC_BaseEntity )
{
	if (!pC_BaseEntity)
		return;

	Assert( m_pResult );

	C_BaseEntity *pEntity = BindArgToEntity( pC_BaseEntity );
	C_TerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( player )
	{
		float burnPercent = player->GetBurnPercent();
		SetFloatResult( burnPercent );
	}
	else
	{
		C_ClientRagdoll *pRagdoll = dynamic_cast< C_ClientRagdoll * >( pEntity );
		if ( pRagdoll )
		{
			SetFloatResult( pRagdoll->m_burnPercent );
		}
		else
		{
			SetFloatResult( 0.0f );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyBurn, BurnLevel );


//--------------------------------------------------------------------------------------------------------
class CProxyScreenSpaceBurn : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyScreenSpaceBurn::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyScreenSpaceBurn::OnBind( void *pC_BaseEntity )
{
	if (!pC_BaseEntity)
		return;

	Assert( m_pResult );

	C_BaseEntity *pEntity = BindArgToEntity( pC_BaseEntity );
	C_TerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( player )
	{
		float burnPercent = MIN( 1, player->GetBurnPercent() * 10 );
		SetFloatResult( burnPercent );
	}
	else
	{
		SetFloatResult( 0.0f );
	}
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyScreenSpaceBurn, ScreenSpaceBurnLevel );


//--------------------------------------------------------------------------------------------------------
class CProxyBBQ : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyBBQ::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyBBQ::OnBind( void *pC_BaseEntity )
{
	if (!pC_BaseEntity)
		return;

	Assert( m_pResult );

	C_BaseEntity *pEntity = BindArgToEntity( pC_BaseEntity );
	C_TerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( player )
	{
		float bbqPercent = player->GetBBQPercent();
		SetFloatResult( bbqPercent );
	}
	else
	{
		C_ClientRagdoll *pRagdoll = dynamic_cast< C_ClientRagdoll * >( pEntity );
		if ( pRagdoll )
		{
			SetFloatResult( pRagdoll->m_bbqPercent );
		}
		else
		{
			SetFloatResult( 1.0f );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyBBQ, BBQLevel );


