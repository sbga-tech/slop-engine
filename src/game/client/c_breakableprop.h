//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef C_BREAKABLEPROP_H
#define C_BREAKABLEPROP_H
#ifdef _WIN32
#pragma once
#endif

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class C_BreakableProp : public C_BaseAnimating
{
	typedef C_BaseAnimating BaseClass;
public:
	DECLARE_CLIENTCLASS();

	C_BreakableProp();
	
	// Copy fade from another breakable prop
	void CopyFadeFrom( C_BreakableProp *pSource );
	virtual void OnDataChanged( DataUpdateType_t type );

	virtual unsigned int PhysicsSolidMaskForEntity( void ) const
	{
		if ( m_noGhostCollision )
		{
			return BaseClass::PhysicsSolidMaskForEntity() | CONTENTS_IGNORE_GHOSTS;
		}

		return BaseClass::PhysicsSolidMaskForEntity();
	}

private:
	bool m_noGhostCollision;
	bool m_bClientPhysics;
};

#endif // C_BREAKABLEPROP_H
