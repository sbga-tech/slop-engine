//--------------------------------------------------------------------------------------------------------
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef FUNC_SIMPLELADDER_H
#define FUNC_SIMPLELADDER_H
#ifdef _WIN32
#pragma once
#endif

#if defined( CLIENT_DLL )
#define CFuncSimpleLadder C_FuncSimpleLadder
#endif


//--------------------------------------------------------------------------------------------------------
/**
 * A simple ladder class that gets CS:S and derivatives (Terror) more info from their ladder
 * brushes.
 */
class CFuncSimpleLadder : public CBaseEntity
{
public:

	DECLARE_CLASS( CFuncSimpleLadder, CBaseEntity );
	DECLARE_NETWORKCLASS();
	DECLARE_DATADESC();

	CFuncSimpleLadder();
	~CFuncSimpleLadder();

	virtual void Spawn( void );
	virtual void Activate( void );
#ifdef GAME_DLL
	virtual bool KeyValue( const char *szKeyName, const char *szValue );
#else
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
#endif

	virtual void DrawDebugGeometryOverlays( void );
	virtual int  DrawDebugTextOverlays( void );

	const Vector &GetClimbableNormal( void ) const;

private:
	CNetworkVector( m_climbableNormal );
};


//--------------------------------------------------------------------------------------------------------
inline const Vector &CFuncSimpleLadder::GetClimbableNormal( void ) const
{
	return m_climbableNormal.Get();
}


#endif // FUNC_SIMPLELADDER_H
