//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef CHARGERINTENTION_H
#define CHARGERINTENTION_H

#include "nextbotintentioninterface.h"
#include "nextbotbehavior.h"

class Charger;

//----------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------
class ChargerIntention : public IIntention
{
public:
	DECLARE_CLASS( ChargerIntention, IIntention );

	ChargerIntention( INextBot *bot );
	virtual ~ChargerIntention();

	virtual void Reset( void );								
	virtual void Update( void );							

	virtual INextBotEventResponder *FirstContainedResponder( void ) const;

protected:
	Charger *m_charger;
	Behavior< Charger > *m_behavior;
};

inline INextBotEventResponder *ChargerIntention::FirstContainedResponder( void ) const
{
	return m_behavior;
}


#endif//CHARGERINTENTION_H