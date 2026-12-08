//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Code for a spitter to find a location to ambush from
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef SPITTERPREPAREAMBUSH_H
#define SPITTERPREPAREAMBUSH_H

#include "../spitter.h"
#include "zombiebot/infected/infected.h"

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class SpitterPrepareAmbush : public Action< Spitter >
{
public:
	SpitterPrepareAmbush();
	virtual ~SpitterPrepareAmbush() { }

	virtual ActionResult< Spitter > OnStart( Spitter *me, Action< Spitter > *priorAction );
	virtual ActionResult< Spitter > Update( Spitter *me, float interval );

	virtual EventDesiredResult< Spitter > OnInjured( Spitter *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Spitter > OnCommandAssault( Spitter *me );
	virtual const char *GetName( void ) const	{ return "SpitterPrepareAmbush"; }

	TerrorNavArea *FindAmbushTargetArea( Spitter *me, float flRange ) const;

private:
	TerrorNavArea	*m_pAmbushTargetArea;
	PathFollower	m_path;
	int				m_nNumPathfindingFailures;
};

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class SpitterWaitInAmbush : public Action< Spitter >
{
public:
	SpitterWaitInAmbush();
	virtual ~SpitterWaitInAmbush() { }

	virtual const char *GetName( void ) const	{ return "SpitterWaitInAmbush"; }
	virtual ActionResult< Spitter > OnStart( Spitter *me, Action< Spitter > *priorAction );
	virtual ActionResult< Spitter > Update( Spitter *me, float interval );
	virtual EventDesiredResult< Spitter > OnInjured( Spitter *me, const CTakeDamageInfo &info );
	virtual EventDesiredResult< Spitter > OnCommandAssault( Spitter *me );

private:
	TerrorNavArea	*m_pAmbushArea;
	CountdownTimer	m_TimerStopWaiting;
};

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class SpitterAttack : public Action< Spitter >
{
public:
	SpitterAttack();
	virtual ~SpitterAttack() { }

	virtual const char *GetName( void ) const	{ return "SpitterAttack"; }
	virtual ActionResult< Spitter > OnStart( Spitter *me, Action< Spitter > *priorAction );
	virtual ActionResult< Spitter > Update( Spitter *me, float interval );
	virtual EventDesiredResult< Spitter > OnCommandAssault( Spitter *me );

private:
	CHandle< CTerrorPlayer >m_hVictim;
	DirectChasePath	m_chasePath;
	bool			m_bIsSpitting;
	CountdownTimer	m_resumeAmbushTimer;
};

#endif//SPITTERPREPAREAMBUSH_H