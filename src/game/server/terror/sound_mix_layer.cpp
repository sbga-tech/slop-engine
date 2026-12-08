//===== Copyright © 1996-2008, Valve Corporation, All rights reserved. ======//
//
//		
//
//
//===========================================================================//

#include "cbase.h"
#include "terror/terrorplayer.h"


class CSoundMixLayer : public CBaseEntity
{
public:
	DECLARE_DATADESC();
	DECLARE_CLASS( CSoundMixLayer, CBaseEntity );

	DECLARE_SERVERCLASS();

	CSoundMixLayer();
	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void Activate( void );
	virtual int UpdateTransmitState( void );
	
	virtual void UpdateOnRemove( void );

	void Think( void );

	// Input handlers
	void InputSetLevel( inputdata_t &inputdata );


	CNetworkVar( string_t, m_iszMixLayerName);
	CNetworkVar( float, m_fMixLayerLevel);

};

IMPLEMENT_SERVERCLASS_ST( CSoundMixLayer, DT_SoundMixLayer )
	SendPropStringT( SENDINFO( m_iszMixLayerName) ),
	SendPropFloat( SENDINFO( m_fMixLayerLevel), 8, 0, 0, 1 ),
END_SEND_TABLE()


LINK_ENTITY_TO_CLASS( sound_mix_layer, CSoundMixLayer );

BEGIN_DATADESC( CSoundMixLayer )
	DEFINE_KEYFIELD( m_iszMixLayerName, FIELD_STRING, "MixLayerName" ),
	DEFINE_KEYFIELD( m_fMixLayerLevel, FIELD_FLOAT, "Level" ),
	DEFINE_FUNCTION( Think ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "Level", InputSetLevel ),
END_DATADESC()



//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------
CSoundMixLayer::CSoundMixLayer()
{
	m_iszMixLayerName = NULL_STRING;
	AddEFlags( EFL_FORCE_CHECK_TRANSMIT );
}

//-----------------------------------------------------------------------------
// Spawn
//-----------------------------------------------------------------------------
void CSoundMixLayer::Spawn( void )
{
	BaseClass::Spawn();

	SetThink( &CSoundMixLayer::Think );
	SetNextThink( gpGlobals->curtime + 0.01f );
	Precache( );

}

void CSoundMixLayer::Precache( void )
{
}

//------------------------------------------------------------------------------
// Purpose:
//------------------------------------------------------------------------------
void CSoundMixLayer::Activate( void )
{
	BaseClass::Activate();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSoundMixLayer::UpdateOnRemove( void )
{
	BaseClass::UpdateOnRemove();
}

//-----------------------------------------------------------------------------
// Should we transmit it to the client?
//-----------------------------------------------------------------------------
int CSoundMixLayer::UpdateTransmitState()
{
	return SetTransmitState( FL_EDICT_ALWAYS );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : &inputdata - 
//-----------------------------------------------------------------------------
void CSoundMixLayer::InputSetLevel( inputdata_t &inputdata )
{
	m_fMixLayerLevel = inputdata.value.Float();

	//DevMsg("INPUT LEVEL: %s = %f\n", STRING( m_iszMixLayerName.Get() ), m_fMixLayerLevel.Get());
}

void CSoundMixLayer::Think( void )
{
	// why is this necessary?
	m_fMixLayerLevel = m_fMixLayerLevel;

}
