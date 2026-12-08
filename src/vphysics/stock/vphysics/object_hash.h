// SDK 2013 physics header, private copy for the vphysics shim.
// Everything here is namespace stock; the shim translates to and from it.
//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef STOCK_OBJECT_HASH_H
#define STOCK_OBJECT_HASH_H
#ifdef _WIN32
#pragma once
#endif

namespace stock
{
class IPhysicsObjectPairHash
{
public:
	virtual ~IPhysicsObjectPairHash() {}
	virtual void AddObjectPair( void *pObject0, void *pObject1 ) = 0;
	virtual void RemoveObjectPair( void *pObject0, void *pObject1 ) = 0;
	virtual bool IsObjectPairInHash( void *pObject0, void *pObject1 ) = 0;
	virtual void RemoveAllPairsForObject( void *pObject0 ) = 0;
	virtual bool IsObjectInHash( void *pObject0 ) = 0;

	// Used to iterate over all pairs an object is part of
	virtual int GetPairCountForObject( void *pObject0 ) = 0;
	virtual int GetPairListForObject( void *pObject0, int nMaxCount, void **ppObjectList ) = 0;
};


} // namespace stock
#endif // STOCK_OBJECT_HASH_H
