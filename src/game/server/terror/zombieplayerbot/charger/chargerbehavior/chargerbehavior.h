//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef CHARGERBEHAVIOR_H
#define CHARGERBEHAVIOR_H

class Charger;

//----------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------
class ChargerBehavior : public Action< Charger >
{
public:
	ChargerBehavior() : m_timeStuck( 0 ) {}

	virtual Action< Charger > *InitialContainedAction( Charger *me );

	virtual ActionResult< Charger > Update( Charger *me, float interval );
	virtual EventDesiredResult< Charger > OnContact( Charger *me, CBaseEntity *other, CGameTrace *result = NULL );
	virtual EventDesiredResult< Charger > OnStuck( Charger *me );

	virtual const char *GetName( void ) const	{ return "ChargerBehavior"; }
private:
	float m_timeStuck;
};

#endif//CHARGERBEHAVIOR_H