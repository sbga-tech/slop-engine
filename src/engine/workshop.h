//========= Copyright © Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//==========================================================================//

#if !defined( WORKSHOP_H )
#define WORKSHOP_H
#ifdef _WIN32
#pragma once
#endif

#include "iworkshop.h"

// Relative priorities of UGX downloads. The bigger the number, the less important it is
enum UGCPriority_t
{
	UGC_PRIORITY_ADDON = 0,
	UGC_PRIORITY_ADDON_PREVIEW,
	UGC_PRIORITY_ITEM
};

#define WORKSHOP_ADDON_PATH "addons/workshop"
#define WORKSHOP_ITEM_PATH "items/workshop"

class CSubscribedFileRequest;
class CItemFileRequest;

//
// Workshop interface system
//

class CWorkshop : public CBaseAppSystem< IWorkshop >, public IMatchEventsSink
{
public:

	CWorkshop( void );

	// Base app system calls
	virtual bool Connect( CreateInterfaceFn factory );
	virtual InitReturnVal_t Init();
	virtual void Shutdown();
	virtual void *QueryInterface( const char *pInterfaceName );

	// Global accessor
	virtual IWorkshopManager *WorkshopManager( void ) const;

	// Update heartbeat for the Workshop
	virtual void RunFrame( void );
	virtual void OnEvent( KeyValues *pEvent );

	// Workshop add-on specific calls
	virtual unsigned int GetNumAddOnFiles( void ) const { return m_AddOnFiles.Count(); }
	virtual PublishedFileId_t GetAddOnByIndex( unsigned int index ) const;
	virtual const PublishedFileInfo_t *GetPublishedFileInfoByID( PublishedFileId_t unFileID ) const;
	virtual UGCHandle_t GetCurrentUGCDownloadHandle() const;
	virtual bool AddOnQueryComplete( void ) const;
	virtual void GetAddOnFiles( CUtlVector<PublishedFileId_t> *pTarget );

	bool ResolveAddonPath( const char *pName, char *pPath, int size ) const override;
	bool HasSubscriptionBaseline() const { return m_bReceivedSubscriptionBaseline; }
	bool IsSubscribed( PublishedFileId_t id ) const { return m_Subscriptions.HasElement( id ); }
	void				OnFileRequestFinished( PublishedFileId_t unFileId );
	
	bool				QueryForMapItems( void );	
	bool				WorkshopItemsReady( bool &bError ) const;
	int					GetNumWorkshopItems( void ) const { return m_ItemFiles.Count(); }
	PublishedFileId_t	GetWorkshopItemByIndex( int nIndex ) const;

protected:
		
	bool	AddAddOnFile( const PublishedFileInfo_t &info );
	void	AddItem( PublishedFileId_t nPublishedFileID );
	bool	AddItemFile( const PublishedFileInfo_t &info );
	void	RemoveSubscribedFile( PublishedFileId_t unFileID );

private:

	// Enumeration of subscribed files by this user
	CCallResult<CWorkshop, RemoteStorageEnumerateUserSubscribedFilesResult_t> m_callbackEnumerateSubscribedMaps;
	void Steam_OnEnumerateSubscribedFiles( RemoteStorageEnumerateUserSubscribedFilesResult_t *pResult, bool bError );

	// Enumerate user actions on 
	CCallResult<CWorkshop, RemoteStorageEnumeratePublishedFilesByUserActionResult_t> m_callbackEnumeratePublishedFilesByUserAction;
	void Steam_OnEnumeratePublishedFilesByUserAction( RemoteStorageEnumeratePublishedFilesByUserActionResult_t *pResult, bool bError );

	CCallResult<CWorkshop, RemoteStorageEnumerateWorkshopFilesResult_t> m_callbackEnumerateWorkshopFiles;
	void Steam_OnEnumerateWorkshopFiles( RemoteStorageEnumerateWorkshopFilesResult_t*pResult, bool bError );

	void	QueryForSubscribedFiles( void );
	void	AddSubscribedFile( PublishedFileId_t nMapID, uint32 nSubscribeTime );
	bool	CreateAddOnFileRequest( const PublishedFileInfo_t &info );
	bool	CreateItemFileRequest( const PublishedFileInfo_t &info );

	bool	m_bSubscribedToMatchmakingEvents;

	//
	// Subscriptions
	// 

	CUtlVector< PublishedFileId_t > m_Subscriptions;
	int		m_nTotalSubscriptionsLoaded;				// Number of subscriptions we've received from the Steam server. This may not be the total number available, meaning we need to requery.
	bool	m_bReceivedSubscriptionBaseline;			// Whether or not we've heard back successfully from Steam on our subscription status
	float	m_flSubscriptionBaselineRequestTime;		// Time that the baseline was requested from Steam
	bool	m_bSubscribedFileEnumerationCompleted;		// Whether all subscribed files IDs have been pulled down from Steam

	//
	// Items
	// 
	
	void	RequestItemHistory( void );
	void	RequestItemHistory_Internal( void );

	bool	RequestAvailableItems( void );
	bool	RequestAvailableItems_Internal( EWorkshopEnumerationType eEnumerationType );

	// Item history
	int		m_nTotalItemHistoryEntriesLoaded;			// 
	bool	m_bReceivedItemHistoryBaseline;			// 
	float	m_flItemHistoryBaselineRequestTime;		// 
	bool	m_bItemHistoryQueryCompleted;				// 
	CUtlVector< PublishedFileId_t >	m_PlayedItems;	// List of items we've used in the past
	
	// New items
	int		m_nTotalAvailableItemEntriesLoaded;
	bool	m_bAvailableItemsReady;
	bool	m_bAvailableItemsError;
	bool	m_bReceivedAvailableItemBaseline;
	float	m_flAvailableItemsBaselineRequestTime;
	CUtlVector< PublishedFileId_t >	m_AvailableItems;	// List of items we'd like to use now

	CUtlVector< PublishedFileId_t > m_PendingAddOnFiles;	// Add-on file requests that are pending
	CUtlVector< PublishedFileId_t > m_PendingItemFiles;		// Item file requests that are pending
	CUtlVector< PublishedFileId_t >	m_AddOnFiles;			// Only add-on files
	CUtlVector< PublishedFileId_t >	m_ItemFiles;			// Only item files	

	friend class CSubscribedFileRequest;
	friend class CItemFileRequest;
};

#endif // WORKSHOP_H