//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef SERVERDEMO_H_
#define SERVERDEMO_H_
#ifdef _WIN32
#pragma once
#endif

//------------------------------------------------------------------------------------------------------------------------

#include "toolframework/itoolframework.h"		// todo: get rid of this

//------------------------------------------------------------------------------------------------------------------------

class CCircularBuffer;
struct DemoBufferPacketHeader_t;
struct ServerDemoPacket_BaseEntity;
struct ServerDemoPacket_BaseAnimating;
struct ServerDemoPacket_BaseAnimatingOverlay;

//------------------------------------------------------------------------------------------------------------------------

class CServerDemo
{
public:
	CServerDemo();
	~CServerDemo();

	bool			Init( char const* pMapName, float flStartTime );
	void			PostRecordingMessage( KeyValues* pMsg, float flCurTime );

	uint			GetNextPacketSize() const;

	void			ReadHeader( DemoBufferPacketHeader_t& header );
	void			ReadBaseEntity( ServerDemoPacket_BaseEntity& entity );
	void			ReadBaseAnimating( ServerDemoPacket_BaseAnimating& baseAnimating );
	void			ReadBaseAnimatingOverlay( ServerDemoPacket_BaseAnimatingOverlay& baseAnimatingOverlay );

	void			WriteHeader( DemoBufferPacketHeader_t const& header );
	void			WriteBaseEntity( KeyValues* pMsg );
	void			WriteBaseAnimating( KeyValues* pMsg );
	void			WriteBaseAnimatingOverlay( KeyValues* pMsg );
	void			WriteBaseFlex( KeyValues* pMsg );
	void			WriteCamera( KeyValues* pMsg );
	void			WriteParticleSystemCreated( KeyValues* pMsg );

	char const*		LookupModelName( int iModel ) const;
	int				LookupOrAddModel( char const* pszModelName );

	CCircularBuffer*			m_pBuffer;
	char						m_szMapName[ 256 ];

	CUtlVector< CUtlString >	m_vModels;

	float						m_flStartTime;
};

//------------------------------------------------------------------------------------------------------------------------

#endif // SERVERDEMO_H_
