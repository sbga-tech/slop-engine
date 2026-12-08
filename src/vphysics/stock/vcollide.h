// SDK 2013 physics header, private copy for the vphysics shim.
// Everything here is namespace stock; the shim translates to and from it.
//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef STOCK_VCOLLIDE_H
#define STOCK_VCOLLIDE_H
#ifdef _WIN32
#pragma once
#endif

namespace stock
{
class CPhysCollide;

struct vcollide_t
{
	unsigned short solidCount : 15;
	unsigned short isPacked : 1;
	unsigned short descSize;
	// VPhysicsSolids
	CPhysCollide	**solids;
	char			*pKeyValues;
};

} // namespace stock
#endif // STOCK_VCOLLIDE_H
