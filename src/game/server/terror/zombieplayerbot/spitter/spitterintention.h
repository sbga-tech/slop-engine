//========= Copyright © 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose: Misc utility code.
//
// $NoKeywords: $
//=============================================================================//
#pragma once
#ifndef SPITTERINTENTION_H
#define SPITTERINTENTION_H

#include "nextbotintentioninterface.h"
#include "nextbotbehavior.h"

class Spitter;

//----------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------
class SpitterIntention : public IIntention
{
public:
	DECLARE_CLASS( SpitterIntention, IIntention );

	SpitterIntention( INextBot *bot );
	virtual ~SpitterIntention();

	virtual void Reset( void );								
	virtual void Update( void );							

	virtual INextBotEventResponder *FirstContainedResponder( void ) const;

protected:
	Spitter				*m_pSpitter;
	Behavior< Spitter > *m_pBehavior;
};

inline INextBotEventResponder *SpitterIntention::FirstContainedResponder( void ) const
{
	return m_pBehavior;
}


#endif//SPITTERINTENTION_H