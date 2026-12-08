//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef SURVIVOR_POSITION_H
#define SURVIVOR_POSITION_H

#ifdef GAME_DLL
#include "baseentity.h"
#else
#include "c_baseentity.h"
#endif

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------------
class CSurvivorPosition : public CBaseEntity
{
public:
	DECLARE_CLASS( CSurvivorPosition, CBaseEntity );
	DECLARE_SERVERCLASS();

	CSurvivorPosition( void );
	~CSurvivorPosition();

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual int UpdateTransmitState( void );

	void SetPlayer( CBasePlayer *player );
	void InputSetViewControl( inputdata_t &inputdata );
	const char *GetSurvivorName( void );
	const char *GetSurvivorIntroSequence( void );
	const char *GetSurvivorConcept( void );
	const char *GetGameMode( void );
	bool ShouldHideWeapons( void );

	DECLARE_DATADESC();

	int GetOrderNumber( void );

private:
	CNetworkVar( int, m_order );

	EHANDLE		m_hPlayer;
	string_t	m_iszSurvivorName;
	string_t    m_iszSurvivorIntroSequence;
	string_t	m_iszSurvivorConcept;
	string_t	m_iszGameMode;
	bool		m_bHideWeapons;
};

inline int CSurvivorPosition::GetOrderNumber( void )
{
	return m_order;
}

inline void CSurvivorPosition::SetPlayer( CBasePlayer *player )
{
	m_hPlayer = player;
}

#else


//--------------------------------------------------------------------------------------------------------
class C_SurvivorPosition : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_SurvivorPosition, C_BaseEntity );
	DECLARE_CLIENTCLASS();

	// Uncomment for good debugging on these ents.
 	virtual void Spawn( void );
 	virtual void ClientThink();

private:
	int m_order;
};


#endif

#endif // SURVIVOR_POSITION_H
