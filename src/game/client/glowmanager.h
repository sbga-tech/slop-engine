//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Maintains a list of glowing props on the client
//
//=============================================================================//

#ifndef GLOW_MANAGER_H
#define GLOW_MANAGER_H
#ifdef _WIN32
#pragma once
#endif

#include "igamesystem.h"

typedef CUtlVector< CGlowProperty* > GlowList_t;

//-----------------------------------------------------------------------------
class CGlowManager : public CAutoGameSystemPerFrame
{
public:

	CGlowManager( const char *pName ) : CAutoGameSystemPerFrame( pName ) {}

	virtual bool Init();
	virtual void LevelShutdown();
	virtual void PreRender ();

	void UpdateGlows( void );
	bool CanUse( C_TerrorPlayer *pPlayer, CGlowProperty *pGlow );

	// Only props in the glow list are considered for glow rendering
	void AddToGlowList( CGlowProperty *pGlow );
	void RemoveFromGlowList( CGlowProperty *pGlow );

	GlowList_t &GetGlowList( void );

private:
	GlowList_t m_glowList;
};

// Global Accessor
CGlowManager *GetGlowManager( void );

#endif // GLOW_MANAGER_H
