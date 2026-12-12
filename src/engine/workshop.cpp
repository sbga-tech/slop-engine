//===== Copyright (c) Valve Corporation, All rights reserved. ======//
//
// Purpose: Workshop app system for Source
//
//==================================================================//

#include "appframework/iappsystem.h"
#include "matchmaking/imatchframework.h"
#include "tier2/tier2.h"
#include "fmtstr.h"
#include "cdll_int.h"
#include <time.h>

#if !defined( NO_STEAM )
#include "workshop.h"
#include "filesystem_engine.h"

ConVar workshop_filter_items_by_history( "workshop_filter_items_by_history", "0", FCVAR_CHEAT, "Tells the client if it should filter items using the play history." );

//-----------------------------------------------------------------------------
// Singleton
//-----------------------------------------------------------------------------
static CWorkshop s_Workshop;
IWorkshop *workshop = &s_Workshop;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CWorkshop, IWorkshop, WORKSHOP_INTERFACE_VERSION, s_Workshop );

// ------------------------------------------------------------------------------------------------
//
// Terror specific message callback for Workshop interface
//
// ------------------------------------------------------------------------------------------------

class CTerrorWorkshopManagerCallbackInterface : public CBaseWorkshopManagerCallbackInterface
{
public:

	// File requests
	virtual void OnFileRequestFinished( PublishedFileId_t unFileId ) 
	{
		s_Workshop.OnFileRequestFinished( unFileId );
		Log_Msg( LOG_WORKSHOP, "File request (%llu) finished.", unFileId );
	}

	virtual void OnFileRequestError( PublishedFileId_t unFileId )
	{
		// FIXME: If this occurs, we may want to do real work to try and evict this from our usable set of maps
		Log_Warning( LOG_WORKSHOP, "Failed to download file request (%llu).", unFileId );
	}

	// Published files
	virtual void OnPublishedFileSubscribed( PublishedFileId_t nID )
	{
		// Notify the dialog that something has changed underneath it and it needs to refresh
		KeyValues *pKV = new KeyValues( "PublishedFile_Subscribed" );
		pKV->SetUint64( "publishedFileID", nID );
		g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( pKV );
	}

	virtual void OnPublishedFileUnsubscribed( PublishedFileId_t nID )
	{
		// Notify the dialog that something has changed underneath it and it needs to refresh
		KeyValues *pKV = new KeyValues( "PublishedFile_Unsubscribed" );
		pKV->SetUint64( "publishedFileID", nID );
		g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( pKV );
	}

	virtual void OnPublishedFileDeleted( PublishedFileId_t nID ) 
	{
		// Notify the dialog that something has changed underneath it and it needs to refresh
		KeyValues *pKV = new KeyValues( "PublishedFile_Deleted" );
		pKV->SetUint64( "publishedFileID", nID );
		g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( pKV );
	}
}
g_WorkshopManagerInterface;

// Global instantiation of Workshop manager, with callback interface
CWorkshopManager g_WorkshopManager( &g_WorkshopManagerInterface );

// Singleton accessor
CWorkshopManager &WorkshopManager( void )
{ 
	return g_WorkshopManager; 
}


// ------------------------------------------------------------------------------------------------
//
// Handle file downloads after Workshop information is received
// 
// ------------------------------------------------------------------------------------------------

class CSubscribedFileRequest : public CBasePublishedFileRequest
{
public:
	CSubscribedFileRequest( PublishedFileId_t nFileID, uint32 nSubscribeTime ) :
		CBasePublishedFileRequest( nFileID ), 
		m_unSubscribeTime( nSubscribeTime ) 
		{}

	  virtual void OnLoaded( PublishedFileInfo_t &info )
	  {
		  // An unsubscribe may have arrived while the details query was in flight.
		  if ( !s_Workshop.IsSubscribed( GetTargetID() ) )
			  return;
#if !defined( SWDS )
		  // Ask Steam for more information about this user, since we'll be displaying their persona / avatar later
		  if ( SteamFriends() )
		  {
			  SteamFriends()->RequestUserInformation( info.m_ulSteamIDOwner, false );
		  }
#endif
		  // If we're a script, then download the file into the scripted directory
		  if ( info.HasTag("workshop_item") )
		  {
			  s_Workshop.AddItemFile( info );
		  }
		  else 
		  {
			  s_Workshop.AddAddOnFile( info );
		  }
	  }

	  virtual void OnError( EResult nErrorCode )
	  {
		  s_Workshop.RemoveSubscribedFile( GetTargetID() );
		  Log_Warning( LOG_WORKSHOP, "Error %d on published file (%llu)!\n", nErrorCode, GetTargetID() );
		  // TODO: Unsub?
	  }

	  uint32 m_unSubscribeTime;
};


// ------------------------------------------------------------------------------------------------
//
// Handle item file downloads after Workshop information is received
// 
// ------------------------------------------------------------------------------------------------

class CItemFileRequest : public CBasePublishedFileRequest
{
public:
	CItemFileRequest( PublishedFileId_t nFileID ) : CBasePublishedFileRequest( nFileID ) {}

	bool IsItemFile( const PublishedFileInfo_t &info )
	{
		if ( info.HasTag("workshop_item") )
			return true;

		return false;
	}

	virtual void OnLoaded( PublishedFileInfo_t &info )
	{
		// If we're a script, then download the file into the scripted directory
		if ( IsItemFile( info ) )
		{
#if !defined( SWDS )
			// Ask Steam for more information about this user, since we'll be displaying their persona / avatar later
			if ( SteamFriends() )
			{
				SteamFriends()->RequestUserInformation( info.m_ulSteamIDOwner, false );
			}
#endif
			s_Workshop.AddItemFile( info );
		}
		else 
		{
			// We don't know what this is, reject it!
			Assert( 0 );
		}
	}

	virtual void OnError( EResult nErrorCode )
	{
		Log_Warning( LOG_WORKSHOP, "Error %d on item file (%llu)!\n", nErrorCode, GetTargetID() );
	}
};

// ------------------------------------------------------------------------------------------------
//
// Workshop interface system
//
// ------------------------------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CWorkshop::CWorkshop( void )
{
	m_nTotalSubscriptionsLoaded = 0;
	m_bReceivedSubscriptionBaseline = false;
	m_flSubscriptionBaselineRequestTime = 0.0f;
	m_bSubscribedFileEnumerationCompleted = false;
	m_bSubscribedToMatchmakingEvents = false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CWorkshop::Connect( CreateInterfaceFn factory )
{
	IWorkshop *pWorkshop = (IWorkshop*)factory( WORKSHOP_INTERFACE_VERSION, 0 );
	if ( !pWorkshop )
		return false;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
InitReturnVal_t CWorkshop::Init()
{
#if !defined( DEDICATED )
	// Find what files we're subscribed to
	QueryForSubscribedFiles();
#endif // !DEDICATED
		
	return INIT_OK;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CWorkshop::Shutdown( void )
{
	if ( g_pMatchFramework )
	{
		g_pMatchFramework->GetEventsSubscription()->Unsubscribe( this );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void *CWorkshop::QueryInterface( const char *pInterfaceName )
{
	if ( !Q_stricmp( pInterfaceName, WORKSHOP_INTERFACE_VERSION ) )
		return (IWorkshop*)this;
	
	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: Global accessor
//-----------------------------------------------------------------------------
IWorkshopManager *CWorkshop::WorkshopManager( void ) const 
{ 
	return &::WorkshopManager();
}

//-----------------------------------------------------------------------------
// Purpose: Update heartbeat for the Workshop
//-----------------------------------------------------------------------------
void CWorkshop::RunFrame( void ) 
{ 
	if ( m_callbackEnumerateSubscribedMaps.IsActive() &&
		 Plat_FloatTime() - m_flSubscriptionBaselineRequestTime > 15.0 )
	{
		m_callbackEnumerateSubscribedMaps.Cancel();
		Steam_OnEnumerateSubscribedFiles( nullptr, true );
	}
	if ( m_bSubscribedToMatchmakingEvents == false )
	{
		if ( g_pMatchFramework )
		{
			g_pMatchFramework->GetEventsSubscription()->Subscribe( this );
			m_bSubscribedToMatchmakingEvents = true;
		}
	}
	WorkshopManager()->Update();
}

//-----------------------------------------------------------------------------
// Purpose: Add a new subscribed file into the system
//-----------------------------------------------------------------------------
void CWorkshop::AddSubscribedFile( PublishedFileId_t nPublishedFileID, uint32 nSubscribeTime )
{
	if ( m_Subscriptions.HasElement( nPublishedFileID ) )
		return;
	m_Subscriptions.AddToTail( nPublishedFileID );
	// Queue this ID for an information request
	CSubscribedFileRequest *pSubscribedFileRequest = new CSubscribedFileRequest( nPublishedFileID, nSubscribeTime );
	WorkshopManager()->AddFileInfoQuery( pSubscribedFileRequest, true );

	// Retain the notion that we're waiting for word back from Steam on this
	if ( m_PendingAddOnFiles.Find( nPublishedFileID ) == m_PendingAddOnFiles.InvalidIndex() )
	{
		m_PendingAddOnFiles.AddToTail( nPublishedFileID );
	}

	// Notify any listeners of a file addition
	KeyValues *pKV = new KeyValues( "SubscribedFileListener_Added" );
	pKV->SetUint64( "publishedFileID", nPublishedFileID );
	g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( pKV );
}

//-----------------------------------------------------------------------------
// Purpose: Get more information about a potential item file
//-----------------------------------------------------------------------------
void CWorkshop::AddItem( PublishedFileId_t nPublishedFileID )
{
	// We already have this item, don't do anything with it
	if ( m_PendingItemFiles.Find( nPublishedFileID ) != m_PendingItemFiles.InvalidIndex() )
		return;

	// Also, if it's already known, skip it as well
	if ( m_ItemFiles.Find( nPublishedFileID ) != m_ItemFiles.InvalidIndex() )
		return;

	// Queue this ID for an information request
	CItemFileRequest *pItemFileRequest = new CItemFileRequest( nPublishedFileID );
	WorkshopManager()->AddFileInfoQuery( pItemFileRequest, true );

	// Retain the notion that we're waiting for word back from Steam on this
	m_PendingItemFiles.AddToTail( nPublishedFileID );
}

//-----------------------------------------------------------------------------
// Purpose: Callback for completion of enumerating the subscribed add-ons for the user
//-----------------------------------------------------------------------------
void CWorkshop::Steam_OnEnumerateSubscribedFiles( RemoteStorageEnumerateUserSubscribedFilesResult_t *pResult, bool bError )
{
	if ( bError || pResult->m_eResult != k_EResultOK || !SteamUser() || !SteamUser()->BLoggedOn() ||
		 ( !pResult->m_nResultsReturned && m_nTotalSubscriptionsLoaded < pResult->m_nTotalResultCount ) )
	{
		// A failed or cached offline page is not evidence of any unsubscribe.
		Msg( "Workshop: EnumerateUserSubscribedFiles (app=%u, IO=%d, result=%d); keeping installed files.\n",
			 SteamUtils() ? SteamUtils()->GetAppID() : 0, bError, bError ? -1 : int( pResult->m_eResult ) );
		m_bSubscribedFileEnumerationCompleted = true;
		return;
	}

	// Queue up all the known subscribed files to work through over subsequent frames
	const int nNumResults = pResult->m_nResultsReturned;
	for ( int i = 0; i < nNumResults; i++ )
	{
		// This will pull down metadata from the server which will kick off an appropriate file download
		AddSubscribedFile( pResult->m_rgPublishedFileId[i], pResult->m_rgRTimeSubscribed[i] );
	}

	m_nTotalSubscriptionsLoaded += nNumResults;

	// If our queue is bigger than this call could return in one go, call again to receive more
	if ( m_nTotalSubscriptionsLoaded < pResult->m_nTotalResultCount )
	{
		QueryForSubscribedFiles();
	}
	else
	{
		m_bReceivedSubscriptionBaseline = true;
		m_bSubscribedFileEnumerationCompleted = true;
		Log_Msg( LOG_WORKSHOP, "Queue complete.\n" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Request all subscribed files for a user
//-----------------------------------------------------------------------------
void CWorkshop::QueryForSubscribedFiles()
{
	ISteamRemoteStorage *storage = GetISteamRemoteStorage();
	if ( storage && SteamUtils() && SteamUtils()->GetAppID() == 550 )
	{
		m_flSubscriptionBaselineRequestTime = Plat_FloatTime();
		SteamAPICall_t call = storage->EnumerateUserSubscribedFiles( m_nTotalSubscriptionsLoaded );
		Msg( "Workshop: EnumerateUserSubscribedFiles app=%u start=%d call=%llu\n",
			 SteamUtils()->GetAppID(), m_nTotalSubscriptionsLoaded, call );
		if ( call != k_uAPICallInvalid )
		{
			m_callbackEnumerateSubscribedMaps.Set( call, this, &CWorkshop::Steam_OnEnumerateSubscribedFiles );
			return;
		}
	}
	Steam_OnEnumerateSubscribedFiles( nullptr, true );
}

bool CWorkshop::ResolveAddonPath( const char *name, char *path, int size ) const
{
	return FileSystem_ResolveAddonPath( name, path, size );
}

//-----------------------------------------------------------------------------
// Purpose: Given a published file, build a content file request for it
//-----------------------------------------------------------------------------
bool CWorkshop::CreateAddOnFileRequest( const PublishedFileInfo_t &info ) 
{
	if ( FileSystem_RetailWorkshopCurrent( info.m_nPublishedFileId, info.m_rtimeUpdated ) )
		return true;

	bool success = WorkshopManager()->CreateFileDownloadRequest( info.m_hFile, WORKSHOP_ADDON_PATH,
		CFmtStr( "%llu.vpk", info.m_nPublishedFileId ), UGC_PRIORITY_ADDON, info.m_rtimeUpdated );
	if ( success && info.m_hPreviewFile != k_UGCHandleInvalid )
		WorkshopManager()->CreateFileDownloadRequest( info.m_hPreviewFile, WORKSHOP_ADDON_PATH,
			CFmtStr( "%llu.jpg", info.m_nPublishedFileId ), UGC_PRIORITY_ADDON_PREVIEW, info.m_rtimeUpdated );
	return success;
}

//-----------------------------------------------------------------------------
// Purpose: Create a true file request for a scripted file from the Workshop
//-----------------------------------------------------------------------------
bool CWorkshop::AddAddOnFile( const PublishedFileInfo_t &info )
{
	// Make sure we're not doing duplicate work
	if ( m_AddOnFiles.Find( info.m_nPublishedFileId ) != m_AddOnFiles.InvalidIndex() )
		return true;

	// Hold onto this identifier
	m_AddOnFiles.AddToTail( info.m_nPublishedFileId );

	// Now, request the file from the Workshop and put it on disk
	return CreateAddOnFileRequest( info );
}

//-----------------------------------------------------------------------------
// Purpose: Given a published file, build a content file request for it
//-----------------------------------------------------------------------------
bool CWorkshop::CreateItemFileRequest( const PublishedFileInfo_t &info ) 
{
	char szFixedFilename[MAX_PATH];
	V_StrSubst( V_UnqualifiedFileName( info.m_pchFileName ), " ", "_", szFixedFilename, sizeof(szFixedFilename) );

	// Grab the map file
	return WorkshopManager()->CreateFileDownloadRequest( info.m_hFile,
														 CFmtStr( "%s/%llu", WORKSHOP_ITEM_PATH, info.m_hFile ),
														 szFixedFilename,
														 UGC_PRIORITY_ITEM,
														 info.m_rtimeUpdated );	
}

//-----------------------------------------------------------------------------
// Purpose: Create a true file request for a scripted file from the Workshop
//-----------------------------------------------------------------------------
bool CWorkshop::AddItemFile( const PublishedFileInfo_t &info )
{
	// Make sure we're not doing duplicate work
	if ( m_ItemFiles.Find( info.m_nPublishedFileId ) != m_ItemFiles.InvalidIndex() )
		return true;

	// Hold onto this identifier
	m_ItemFiles.AddToTail( info.m_nPublishedFileId );

	// Now, request the file from the Workshop and put it on disk
	return CreateItemFileRequest( info );
}

//-----------------------------------------------------------------------------
// Purpose: Create a true file request for a scripted file from the Workshop
//-----------------------------------------------------------------------------
PublishedFileId_t CWorkshop::GetAddOnByIndex( unsigned int index ) const 
{ 
	if ( m_AddOnFiles.IsValidIndex( index ) == false )
		return 0; // zero is not a valid index for PublishedFileId_t's

	return m_AddOnFiles[index]; 
}

//-----------------------------------------------------------------------------
// Purpose: Create a true file request for a scripted file from the Workshop
//-----------------------------------------------------------------------------
const PublishedFileInfo_t *CWorkshop::GetPublishedFileInfoByID( PublishedFileId_t unFileID ) const
{
	return WorkshopManager()->GetPublishedFileInfoByID( unFileID );
}

//-----------------------------------------------------------------------------
// Purpose: Remove a subscribed file from our list
//-----------------------------------------------------------------------------
void CWorkshop::RemoveSubscribedFile( PublishedFileId_t unFileID )
{
	// Simply strip this file ID from our list of known files
	m_AddOnFiles.FindAndFastRemove( unFileID );
	m_ItemFiles.FindAndFastRemove(  unFileID );
	m_PendingAddOnFiles.FindAndFastRemove( unFileID );
	m_PendingItemFiles.FindAndFastRemove( unFileID );

	// Forget about it internally, it's dead to us
	// FIXME: Would it be better to show this in a broken state?
	WorkshopManager()->RemovePublishedFileInfo( unFileID );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CWorkshop::AddOnQueryComplete( void ) const
{
	// FIXME: This really wants to be specific about the types of files collected, and we're going to cheat a little
	if ( m_bSubscribedFileEnumerationCompleted == false )
		return false;

	// FIXME: We really want to ensure that the union between the pending files and our add-on files is nil -- jdw
	return ( m_PendingAddOnFiles.Count() == 0 );
}

//-----------------------------------------------------------------------------
// Purpose: Mark a file as having been completely downloaded
//-----------------------------------------------------------------------------
void CWorkshop::OnFileRequestFinished( PublishedFileId_t unFileId )
{
	m_PendingAddOnFiles.FindAndFastRemove( unFileId );
	m_PendingItemFiles.FindAndFastRemove( unFileId );
}

//-----------------------------------------------------------------------------
// Purpose: Copy all the known add on file ids into the target vector
//-----------------------------------------------------------------------------
void CWorkshop::GetAddOnFiles( CUtlVector<PublishedFileId_t> *target )
{
	// Only actual transfers belong in the UI's pending download list.
	if ( !target )
		return;
	FOR_EACH_VEC( m_AddOnFiles, i )
	{
		const auto *info = GetPublishedFileInfoByID( m_AddOnFiles[i] );
		if ( info && WorkshopManager()->UGCFileRequestExists( info->m_hFile ) )
			target->AddToTail( m_AddOnFiles[i] );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Query for new items for this map
//-----------------------------------------------------------------------------
bool CWorkshop::QueryForMapItems( void )
{
	return RequestAvailableItems();
}

//-----------------------------------------------------------------------------
// Purpose: Return from our enumeration call for the user's played queue
//-----------------------------------------------------------------------------
void CWorkshop::Steam_OnEnumeratePublishedFilesByUserAction( RemoteStorageEnumeratePublishedFilesByUserActionResult_t *pResult, bool bError )
{
	if ( bError || pResult->m_eResult != k_EResultOK )
	{
		Assert(0);
		Log_Warning( LOG_WORKSHOP, "Failed to enumerate published file actions by user (Error: %d)\n", pResult->m_eResult );
		return;
	}

	// Mark that Steam has returned something to us
	m_bReceivedItemHistoryBaseline = true;
	m_bItemHistoryQueryCompleted = false;

	// Now, add entries for all returned values
	for ( int i = 0; i < pResult->m_nResultsReturned; i++ )
	{
		// Add it to our history if it's not already there
		if ( m_PlayedItems.Find( pResult->m_rgPublishedFileId[i] ) == m_PlayedItems.InvalidIndex() )
		{
			m_PlayedItems.AddToTail( pResult->m_rgPublishedFileId[i] );
		}
	}

	// Update the total number of entries we now have
	m_nTotalItemHistoryEntriesLoaded += pResult->m_nResultsReturned;

	// If we still have history entries on the server, snag them
	if ( m_nTotalItemHistoryEntriesLoaded < pResult->m_nTotalResultCount )
	{
		RequestItemHistory_Internal();
	}
	else
	{
		// At this point, we're done receiving data from Steam
		m_bItemHistoryQueryCompleted = true;
		Log_Msg( LOG_WORKSHOP, "Item history complete.\n" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Poll for queue history. This can be called recursively, so this version is protected from outsiders
//-----------------------------------------------------------------------------
void CWorkshop::RequestItemHistory_Internal( void )
{
#if !defined(_GAMECONSOLE )

	if ( ISteamRemoteStorage *pRemoteStorage = GetISteamRemoteStorage() )
	{
		uint32 nStartIndex = ( m_nTotalItemHistoryEntriesLoaded > 0 ) ? m_nTotalItemHistoryEntriesLoaded : 0;
		SteamAPICall_t hSteamAPICall = pRemoteStorage->EnumeratePublishedFilesByUserAction( k_EWorkshopFileActionPlayed, nStartIndex );
		Assert( hSteamAPICall != k_uAPICallInvalid );
		if ( hSteamAPICall == k_uAPICallInvalid )
		{
			Log_Warning( LOG_WORKSHOP, "Unable to query for user's played maps!\n" );
			return;
		}

		m_callbackEnumeratePublishedFilesByUserAction.Set( hSteamAPICall, this, &CWorkshop::Steam_OnEnumeratePublishedFilesByUserAction );
	}

#endif // !_GAMECONSOLE
}

//-----------------------------------------------------------------------------
// Purpose: Add a new queue history item to the system
//-----------------------------------------------------------------------------
void CWorkshop::RequestItemHistory( void )
{
	// Throw out any previous data
	m_PlayedItems.RemoveAll();

	// Hold the time we made the request
	m_flItemHistoryBaselineRequestTime = Plat_FloatTime();

	// This means that we want to requery the system and we're not doing a recursive call
	m_nTotalItemHistoryEntriesLoaded = 0;

	// FIXME: JDW - Remove to test timeout
	// return;

	// Call our protected version
	RequestItemHistory_Internal();
}

// Defines for Workshop enumeration call
const int sNumDaysToQuery = 7;
const int sNumItemResults = (4*5);	// Four items for five campaign maps

//-----------------------------------------------------------------------------
// Purpose: The base class handles book keeping we'd like all of our requests to do
//-----------------------------------------------------------------------------

void CWorkshop::Steam_OnEnumerateWorkshopFiles( RemoteStorageEnumerateWorkshopFilesResult_t *pResult, bool bError )
{
	// Now we've got results!
	if ( bError || pResult->m_eResult != k_EResultOK )
	{
		Assert(0);
		Log_Warning( LOG_WORKSHOP, "Steam_OnEnumerateWorkshopFiles() call failed!\n" );
		m_bAvailableItemsError = true;
		return;
	}

	// AssertMsg( m_bItemHistoryQueryCompleted, "Item history is NOT ready when getting new items!" );

	m_bReceivedAvailableItemBaseline = true;
	m_bAvailableItemsError = false;

	int32 nNumResults = pResult->m_nResultsReturned;
	int32 nNumTotalResults = pResult->m_nTotalResultCount;

	// Work through all the returned entries we received
	for ( int32 i = 0; i < nNumResults; i++ )
	{
		PublishedFileId_t fileID = pResult->m_rgPublishedFileId[i];

		if ( workshop_filter_items_by_history.GetBool() )
		{
			// Filter out maps that the player has already visited
			if ( m_PlayedItems.Find( fileID ) != m_PlayedItems.InvalidIndex() )
				continue;
		}
		
		// Add this to the list of items available for use by this client
		if ( m_AvailableItems.Find( pResult->m_rgPublishedFileId[i] ) == m_AvailableItems.InvalidIndex() )
		{
			m_AvailableItems.AddToTail( pResult->m_rgPublishedFileId[i] );		
		}
	}

	// See if we need to retrieve more maps
	m_nTotalAvailableItemEntriesLoaded += nNumResults;
	if ( m_nTotalAvailableItemEntriesLoaded < nNumTotalResults && m_AvailableItems.Count() < sNumItemResults )
	{
		// FIXME: Plumb through the enumeration type
		RequestAvailableItems_Internal( k_EWorkshopEnumerationTypeRankedByVote );
	}
	else
	{
		// Done
		m_bAvailableItemsReady = true;

		// Start the items downloading if we have any in the hopper
		if ( m_AvailableItems.Count() )
		{
			FOR_EACH_VEC( m_AvailableItems, itr )
			{
				AddItem( m_AvailableItems[itr] );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: potentially Recursive call for quick play map entries
//-----------------------------------------------------------------------------
bool CWorkshop::RequestAvailableItems_Internal( EWorkshopEnumerationType eEnumerationType )
{
	uint32 nStartIndex = ( m_nTotalAvailableItemEntriesLoaded ) ? m_nTotalAvailableItemEntriesLoaded : 0;

	CUtlVector< const char * >	vecTags;	// Tags for this item file
	vecTags.AddToTail( "workshop_item" );

	SteamParamStringArray_t strArray;
	strArray.m_ppStrings = vecTags.Base();
	strArray.m_nNumStrings = vecTags.Count();

	if ( ISteamRemoteStorage *pRemoteStorage = GetISteamRemoteStorage() )
	{
		SteamAPICall_t hSteamAPICall = pRemoteStorage->EnumeratePublishedWorkshopFiles(  
			eEnumerationType, 
			nStartIndex, 
			sNumItemResults,
			sNumDaysToQuery,
			&strArray,
			NULL );

		if ( hSteamAPICall == k_uAPICallInvalid )
		{
			Assert(0);
			Log_Warning( LOG_WORKSHOP, "RequestAvailableItems() call failed!\n" );
			m_bAvailableItemsError = true;
			return false;
		}

		// Setup our callback
		m_callbackEnumerateWorkshopFiles.Set( hSteamAPICall, this, &CWorkshop::Steam_OnEnumerateWorkshopFiles );
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Queries for a collection of quick play maps that we'd like to play through
//-----------------------------------------------------------------------------
bool CWorkshop::RequestAvailableItems( void )
{
	m_AvailableItems.Purge();
	m_nTotalAvailableItemEntriesLoaded = 0;
	m_bReceivedAvailableItemBaseline = false;
	m_flAvailableItemsBaselineRequestTime = Plat_FloatTime();
	m_bAvailableItemsReady = false;

	return RequestAvailableItems_Internal( k_EWorkshopEnumerationTypeRankedByVote );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
PublishedFileId_t CWorkshop::GetWorkshopItemByIndex( int nIndex ) const
{
	if ( m_ItemFiles.IsValidIndex( nIndex ) == false )
		return 0;

	return m_ItemFiles[nIndex];
}

//-----------------------------------------------------------------------------
// Purpose: Determine if our Workshop items are all downloaded from Steam and ready on disk
//-----------------------------------------------------------------------------
bool CWorkshop::WorkshopItemsReady( bool &bError ) const 
{ 
	// Start with the assumption that we're in a valid state
	bError = false;

	// If we're waiting to get information about our items, we're not done yet
	if ( m_bAvailableItemsReady == false )
		return false;

	int nCompletedFiles = 0;
	FOR_EACH_VEC( m_AvailableItems, itr )
	{
		// Get information for this entry, if it exists
		PublishedFileId_t nFileID = m_AvailableItems[itr];
		const PublishedFileInfo_t *pInfo = GetPublishedFileInfoByID( nFileID );
		if ( pInfo == NULL )
			continue;

		// Check the current state of the file request
		UGCFileRequestStatus_t status = WorkshopManager()->GetUGCFileRequestStatus( pInfo->m_hFile );
		if ( status == UGCFILEREQUEST_FINISHED )
		{
			// Mark it as completed
			nCompletedFiles++;
			continue;
		}
		
		// Check for an error condition
		if ( status == UGCFILEREQUEST_ERROR )
		{
			bError = true;
			return false;
		}		
	}

	// Check to see if we've loaded everything
	return ( nCompletedFiles == m_AvailableItems.Count() );
}

//-----------------------------------------------------------------------------
// Purpose: Listen for matchmaking events
//-----------------------------------------------------------------------------
void CWorkshop::OnEvent( KeyValues *pEvent )
{
	char const *szEvent = pEvent->GetName();

	if ( !V_stricmp( szEvent, "PublishedFile_Subscribed") )
	{
		// Get our current time
		time_t aclock;
		time( &aclock );	

		// Add this file in
		PublishedFileId_t fileID = pEvent->GetUint64( "publishedFileID", 0 );
		AddSubscribedFile( fileID, uint32( aclock ) );
	}
	else if ( !V_stricmp( szEvent, "PublishedFile_Unsubscribed") )
	{
		PublishedFileId_t fileID = pEvent->GetUint64( "publishedFileID", 0 );
		m_Subscriptions.FindAndFastRemove( fileID );
		if ( const auto *info = GetPublishedFileInfoByID( fileID ) )
		{
			WorkshopManager()->DeleteUGCFileRequest( info->m_hFile );
			WorkshopManager()->DeleteUGCFileRequest( info->m_hPreviewFile );
		}
		RemoveSubscribedFile( fileID );
		g_pFullFileSystem->RemoveFile( CFmtStr( WORKSHOP_ADDON_PATH "/%llu.vpk", fileID ), "MOD" );
		g_pFullFileSystem->RemoveFile( CFmtStr( WORKSHOP_ADDON_PATH "/%llu.jpg", fileID ), "MOD" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Get our currently active download file handle
//-----------------------------------------------------------------------------
UGCHandle_t CWorkshop::GetCurrentUGCDownloadHandle() const
{
	return WorkshopManager()->GetCurrentUGCDownloadHandle();
}

#endif // !NO_STEAM