// Copyright (c) 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "functionproxy.h"
#include "clientterrorplayer.h"
#include "c_baseviewmodel.h"

#include "imaterialproxydict.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
class CProxyIT : public CResultProxy
{
public:
	bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind( void *pC_BaseEntity );
};


//--------------------------------------------------------------------------------------------------------
bool CProxyIT::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
void CProxyIT::OnBind( void *pC_BaseEntity )
{
	if (!pC_BaseEntity)
		return;

	Assert( m_pResult );

	C_BaseEntity *pEntity = BindArgToEntity( pC_BaseEntity );
	C_TerrorPlayer *player = ToTerrorPlayer( pEntity );
	if ( player )
	{
		SetFloatResult( player->GetITPercent() );
	}
	else
	{
		C_ClientRagdoll *pRagdoll = dynamic_cast< C_ClientRagdoll * >( pEntity );
		if ( pRagdoll )
		{
			SetFloatResult( pRagdoll->m_itPercent );
		}
		else
		{
			CBaseViewModel *viewmodel = ToBaseViewModel( pEntity );
			if ( viewmodel )
			{
				player = ToTerrorPlayer( viewmodel->GetOwner() );
			}

			if ( player )
			{
				SetFloatResult( player->GetITPercent() );
			}
			else
			{
				SetFloatResult( 0.0f );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
EXPOSE_MATERIAL_PROXY( CProxyIT, IT );
