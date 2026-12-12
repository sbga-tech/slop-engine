//===== Copyright (c) Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//==================================================================//

#ifndef IWORKSHOP_H
#define IWORKSHOP_H
#ifdef _WIN32
#pragma once
#endif

#include "appframework/iappsystem.h"
#include "../game/shared/ugc_workshop_manager.h"
#include "steam/isteamremotestorage.h"

#define NUM_SERVER_WORKSHOP_ITEMS	4	// FIXME: Move

//-----------------------------------------------------------------------------
// Purpose: Applications can implement this to modify behavior in ICvar
//-----------------------------------------------------------------------------
#define WORKSHOP_INTERFACE_VERSION "VWorkshop001"
abstract_class IWorkshop : public IAppSystem
{
public:
	virtual IWorkshopManager			*WorkshopManager( void ) const = 0;
	
	virtual void						RunFrame( void ) = 0;

	// Add-on calls
	virtual unsigned int				GetNumAddOnFiles( void ) const = 0;
	virtual PublishedFileId_t			GetAddOnByIndex( unsigned int index ) const = 0;
	virtual const PublishedFileInfo_t *	GetPublishedFileInfoByID( PublishedFileId_t unFileID ) const = 0;
	virtual void						GetAddOnFiles( CUtlVector<PublishedFileId_t> *pTarget ) = 0;
	virtual bool						AddOnQueryComplete( void ) const = 0;
	virtual UGCHandle_t					GetCurrentUGCDownloadHandle() const = 0;

	// Workshop items for a map session
	virtual bool						QueryForMapItems( void ) = 0;
	virtual bool						WorkshopItemsReady( bool &bError ) const = 0;
	virtual int							GetNumWorkshopItems( void ) const = 0;
	virtual PublishedFileId_t			GetWorkshopItemByIndex( int nIndex ) const = 0;
	virtual void						AddItem( PublishedFileId_t nFileID ) = 0;

	// Resolve a manifest entry without relying on GAME search order.
	virtual bool ResolveAddonPath( const char *pName, char *pPath, int size ) const = 0;
};

#endif // IWORKSHOP_H
