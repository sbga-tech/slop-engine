//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef ADDON_MODEL_H
#define ADDON_MODEL_H
#ifdef _WIN32
#pragma once
#endif


#include "c_breakableprop.h"


//--------------------------------------------------------------------------------------------------------
/**
 * Addon models need to be solid and in the spatial partition, because when we tried making them non-solid,
 * we ran into all sorts of edge cases with them not sticking to their players when the players went offscreen etc.
 * So the fix is to keep them solid, but then they try to set up their parents' bones at all sorts of weird
 * times, which can mess up jiggle bone calc etc.
 *
 * To solve both cases, our addon models don't compute their exact positions/angles except when they are
 * actually rendering.  At all other times, they just stay inside their parent players, so they will be
 * rendered at the appropriate time, thus setting up their positions properly.
 */
class C_AddonProp : public C_BreakableProp
{
	typedef C_BaseAnimating BaseClass;
public:

	C_AddonProp();

	virtual const Vector& GetAbsOrigin( void ) const;
	virtual const QAngle& GetAbsAngles( void ) const;
	virtual void GetRenderBounds( Vector& theMins, Vector& theMaxs );
	virtual bool ComputeStencilState( ShaderStencilState_t *pStencilState );
	virtual bool ShouldDraw( void );
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );	// Set up our abs origin and abs angles by dirtying the spatial partition, and then render.

	// Animation
	void SetParent( C_BaseEntity *pParentEntity, int iParentAttachment );
	void SetAnimating( bool animating );
	bool IsAnimating( void );
	void UpdateAnimation( Activity iParentActivity, float flCycle );
	void SetActivity( Activity iActivity );
	Activity TranslateActivity( Activity iActivity );

private:
	bool m_bAnimating;
	Activity m_iCurrentActivity;
	mutable Vector m_vecLastValidAbsOrigin;
	mutable QAngle m_vecLastValidAbsAngles;
};

#endif // ADDON_MODEL_H
