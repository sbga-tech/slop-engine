// TerrorRagdollManager.h
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef TERROR_RAGDOLL_MANAGER_H
#define TERROR_RAGDOLL_MANAGER_H

enum RagdollType
{
	RAGDOLL_GIB = 0,
	RAGDOLL_GENERIC,
	RAGDOLL_SPECIAL,
	RAGDOLL_BOSS,
	RAGDOLL_SURVIVOR,
	RAGDOLL_MAXTYPES
};

#if defined( CLIENT_DLL )
#define CFuncRagdollFader C_FuncRagdollFader
#endif

class CFuncRagdollFader;

//-----------------------------------------------------------------------------
// This hooks the main game systems callbacks to allow the AI system to manage memory
//-----------------------------------------------------------------------------
class CRagdollLRURetirement : public CAutoGameSystemPerFrame
{
public:
	CRagdollLRURetirement( char const *name ) : CAutoGameSystemPerFrame( name )
	{
#ifdef CLIENT_DLL
		m_limitMultiplier = 1.0f;
#endif
		m_iMaxRagdolls = 0;
		m_iRagdollCount = 0;
	}

	// Methods of IGameSystem
	virtual void Update( float frametime );
	virtual void FrameUpdatePostEntityThink( void );

	// Move it to the top of the LRU
	void MoveToTopOfLRU( CBaseAnimating *pRagdoll, RagdollType ragdollType = RAGDOLL_GENERIC );
	void SetMaxRagdollCount( int iMaxCount ){ m_iMaxRagdolls = iMaxCount; }

	virtual void LevelInitPreEntity( void );
	int CountRagdolls( bool bOnlySimulatingRagdolls ) { return bOnlySimulatingRagdolls ? m_iSimulatedRagdollCount : m_iRagdollCount; }

	bool ShouldSuppressRagdollCreation( CBaseAnimating *pRagdoll, RagdollType ragdollType = RAGDOLL_GENERIC );
	bool ShouldCapRemoval();

	void AddFader( CFuncRagdollFader *pEnt );
	void RemoveFader( CFuncRagdollFader *pEnt );

private:
	typedef CHandle<CBaseAnimating> CRagdollHandle;
	typedef CUtlLinkedList<CRagdollHandle> CRagdollList;
	CRagdollList m_LRU[RAGDOLL_MAXTYPES];

	typedef CHandle<CFuncRagdollFader> CFaderHandle;
	CUtlVector<CFaderHandle> m_FaderList;

	void UpdateList( int ragdollListNum, bool bOnlyAsleep = true, bool bUseGlobalLimit = false );

	int m_iMaxRagdolls;
	int m_iSimulatedRagdollCount;
	int m_iRagdollCount;
	int m_iRemovedCount;
#ifdef CLIENT_DLL
	float m_lastRealTime;
	float m_lastFPS;
	float m_limitMultiplier;
	cplane_t m_vecViewPlane[ MAX_SPLITSCREEN_PLAYERS ];
#endif
};

extern CRagdollLRURetirement s_RagdollLRU;



//-----------------------------------------------------------------------------
// Brock H. - TRS - 10/02/2009
// CFuncRagdollFader - func_ragdoll_fader entity
// A volume that can be used to immediately fade ragdolls
// On the server, it acts like a trigger. 
// On the client, it registers with CRagdollLRURetirement and
// that object will check ragdolls against it
//-----------------------------------------------------------------------------
class CFuncRagdollFader : public CBaseEntity
{
public:

	DECLARE_CLASS( CFuncRagdollFader, CBaseEntity );
	DECLARE_NETWORKCLASS();
	DECLARE_DATADESC();

	CFuncRagdollFader();
	virtual ~CFuncRagdollFader();

	virtual void Spawn();
	virtual void UpdateOnRemove();

	void	Enable( void );
	void	Disable( void );

#if defined( GAME_DLL )
	virtual void StartTouch( CBaseEntity *pOther );
	void	InputEnable( inputdata_t &inputdata );
	void	InputDisable( inputdata_t &inputdata );
#endif


#if defined( CLIENT_DLL )
	virtual void PostDataUpdate( DataUpdateType_t updateType );
#endif 

	void CheckRagdoll( CBaseAnimating *pEntity );
	void FadeRagdoll( CBaseEntity *pEntity );

private:

	CNetworkVar( bool, m_bDisabled );
};


#endif // TERROR_RAGDOLL_MANAGER_H
