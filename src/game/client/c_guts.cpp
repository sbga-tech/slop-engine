//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "c_guts.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS( guts, C_Guts );

void C_Guts::Release()
{
	if ( GetClientHandle() != INVALID_CLIENTENTITY_HANDLE )
	{
		// Remove from the client entity list.
		ClientEntityList().RemoveEntity( GetClientHandle() );
		SetRefEHandle( INVALID_CLIENTENTITY_HANDLE );
	}

	BaseClass::Release();
}


