//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ========//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"
#include "engine/ienginesound.h"

class C_SoundMixLayer : public C_BaseEntity
{
	DECLARE_CLASS( C_SoundMixLayer, C_BaseEntity );
	
	DECLARE_CLIENTCLASS();
	
public:
	C_SoundMixLayer();
	virtual void PostDataUpdate( DataUpdateType_t updateType );
	virtual void ClientThink( void );
	
protected:
	char	m_iszMixLayerName[MAX_PATH];
	float m_fMixLayerLevel;
	
};


IMPLEMENT_CLIENTCLASS_DT( C_SoundMixLayer, DT_SoundMixLayer, CSoundMixLayer )
	RecvPropString( RECVINFO( m_iszMixLayerName )),
	RecvPropFloat( RECVINFO( m_fMixLayerLevel )),
END_RECV_TABLE();

C_SoundMixLayer::C_SoundMixLayer()
{
	m_iszMixLayerName[0] = '\0';
}

void C_SoundMixLayer::PostDataUpdate(DataUpdateType_t updateType )
{
	
	BaseClass::PostDataUpdate( updateType );

	if ( updateType == DATA_UPDATE_CREATED )
	{

	}
	
	//DevMsg("CLIENTUPDATE: %s = %f\n", STRING( m_iszMixLayerName ), m_fMixLayerLevel);

	int m_iMixLayerIndex = engine->GetMixLayerIndex( STRING( m_iszMixLayerName ));
	if( m_iMixLayerIndex < 0 )
	{
		DevWarning( "MIXLAYER: Unable to find mixlayer index %s\n", STRING( m_iszMixLayerName ));
	}
	else
	{
		engine->SetMixLayerLevel( m_iMixLayerIndex, m_fMixLayerLevel);
	}


}

void C_SoundMixLayer::ClientThink( void )
{
	BaseClass::ClientThink();

	//DevMsg("CLIENTUPDATE2: %s = %f\n", STRING( m_iszMixLayerName ), m_fMixLayerLevel);
	if ( IsDormant() )
		return;
	
//	SetNextClientThink( gpGlobals->curtime + 0.01f );
	
}






	

