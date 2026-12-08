//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef SPITTERBEHAVIOR_H
#define SPITTERBEHAVIOR_H

class Spitter;

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class SpitterBehavior : public Action< Spitter >
{
public:
	SpitterBehavior() : m_timeStuck( 0 ) {}

	virtual Action< Spitter > *InitialContainedAction( Spitter *me );

	virtual ActionResult< Spitter > Update( Spitter *me, float interval );
	virtual EventDesiredResult< Spitter > OnContact( Spitter *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Spitter > OnStuck( Spitter *me );

	virtual const char *GetName( void ) const	{ return "SpitterBehavior"; }
private:
	float m_timeStuck;
};

#endif//SPITTERBEHAVIOR_H