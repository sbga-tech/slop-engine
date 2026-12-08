//========= Copyright © Valve Corporation, All rights reserved. ====
//
//=============================================================================

#if !defined( POINTSCRIPTUSETARGET_H_ )
#define POINTSCRIPTUSETARGET_H_ 

class CTerrorPlayer;

class CPointScriptUseTarget : public CBaseEntity
{
public:
	DECLARE_CLASS( CPointScriptUseTarget, CBaseEntity );
	DECLARE_DATADESC();
	DECLARE_ENT_SCRIPTDESC();
	DECLARE_SERVERCLASS();

	CPointScriptUseTarget();

	// Base entity overrides
	virtual void Spawn( void );
	virtual void Activate( void );
	virtual void UpdateOnRemove( void );
	virtual int UpdateTransmitState();

	void Think( void );
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	float StopUse( void );
	void InputSetUseModel( inputdata_t &inputdata );
	void UpdateUseModelEntity( void );
	const char *GetUseModelName( void );
	void CanShowBuildPanel( bool bEnable );
	
	// Script functions
	void ScriptSetUseString( const char* szText );
	void ScriptSetUseSubString( const char* szText );
	void ScriptSetUseTime( float flDuration );
	void ScriptSetPreviousProgress( float flPreviousProgess );

private:
	template <typename T> bool RunScriptCallback( HSCRIPT script, ScriptVariant_t* ret = NULL, T* arg1 = NULL );
	bool RunScriptCallback( HSCRIPT script, ScriptVariant_t *ret = NULL );
	void OnAdrenalineEnd( void );

	// Display text for progress bar ui 
	CNetworkVar( string_t, m_sUseString);
	CNetworkVar( string_t, m_sUseSubString);
	CNetworkVar( float, m_flPreviousProgressPercent );
	CNetworkVar( bool, m_bCanShowBuildPanel );

	// Time spent using required before being 'finished'
	float m_flDuration;			// how long does this specific use take - always in real seconds (no speed modifiers like adrenaline)
	float m_flPreviousProgress;	// how much time has this already been used - always in real seconds (no speed modifiers)
	float m_flEffectiveDuration;   // how long does this specific use take - includes currently active speed modifiers

	// Entity whom the player is using
	string_t m_sUseModelName;
	EHANDLE	m_hUseModelEntity;
	bool m_bAdrenalineUse;

	// Calls into script
	HSCRIPT m_hOnUseStart;
	HSCRIPT m_hOnUseStop;
	HSCRIPT m_hOnUseFinished;
	bool m_bBlockScriptCalls; //HACK: Guards against recursion from c -> squirrel -> c or vice versa.

	// When used, set to player using this target
	CHandle<CTerrorPlayer> m_hPlayerUsingMe;

	COutputEvent m_OnUseStarted;
	COutputEvent m_OnUseFinished;
	COutputEvent m_OnUseCanceled;
};


#endif