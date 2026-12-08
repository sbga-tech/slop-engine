//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Code for a spitter to find a location to ambush from
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef SPITTERASSAULT_H
#define SPITTERASSAULT_H

#include "../spitter.h"
#include "zombiebot/infected/infected.h"

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class SpitterAssault : public Action< Spitter >
{
public:
	SpitterAssault();
	virtual ~SpitterAssault() { }

	virtual const char *GetName( void ) const	{ return "SpitterAssault"; }
	virtual ActionResult< Spitter > OnStart( Spitter *me, Action< Spitter > *priorAction );
	virtual ActionResult< Spitter > Update( Spitter *me, float interval );

private:
	CHandle< CTerrorPlayer >m_hVictim;
	DirectChasePath	m_chasePath;
	bool			m_bIsSpitting;
	CountdownTimer	m_resumeAssaultTimer;
};

#endif//SPITTERASSAULT_H