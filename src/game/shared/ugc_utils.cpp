//========= Copyright  Valve Corporation, All rights reserved. ============//
//
// Utility helper functions for dealing with UGC files
//
//==========================================================================//

#include <windows.h>
#include "ugc_utils.h"
#include "tier2/tier2.h"
#include "tier0/logging.h"
#include "tier1/strtools.h"
#include <sys/utime.h>

#if !defined( NO_STEAM ) && !defined ( _PS3 )

Color g_WorkshopLogColor( 0, 255, 255, 255 );
BEGIN_DEFINE_LOGGING_CHANNEL( LOG_WORKSHOP, "Workshop", LCF_CONSOLE_ONLY, LS_WARNING, g_WorkshopLogColor );
ADD_LOGGING_CHANNEL_TAG( "UGCOperation" );
ADD_LOGGING_CHANNEL_TAG( "WorkshopOperation" );
END_DEFINE_LOGGING_CHANNEL();

//-----------------------------------------------------------------------------
// Purpose: Helper function for Steam's remote storage interface
//-----------------------------------------------------------------------------
ISteamRemoteStorage *GetISteamRemoteStorage()
{
	return SteamRemoteStorage();
}

bool UGCUtil_TimestampFile( const char *pFileRelativePath, uint32 uTimestamp )
{
	char chFullFilePathForTimestamp[ MAX_PATH ] = {0};
	if ( char const *pchFullPath = g_pFullFileSystem->RelativePathToFullPath( pFileRelativePath, "MOD", chFullFilePathForTimestamp, sizeof( chFullFilePathForTimestamp ) ) )
	{
		struct utimbuf tbuffer;
		tbuffer.modtime = tbuffer.actime = uTimestamp;
		int iResultCode = utime( pchFullPath, &tbuffer );

		// There is an inconsistency between what utime writes and what stat returns due to daylight savings. 
		// Check if what we wrote is being offset, then re-set the time to make it match what steam has recorded for last modify time. 
		uint32 unFileTimeFromStat = (uint32)g_pFullFileSystem->GetFileTime( pFileRelativePath, "MOD" );
		if ( unFileTimeFromStat != uTimestamp )
		{
			int32 nDLSOffset = unFileTimeFromStat - uTimestamp;
			tbuffer.modtime = tbuffer.actime = uTimestamp - nDLSOffset;
			iResultCode = utime( pchFullPath, &tbuffer );
#if defined ( DEBUG )
			unFileTimeFromStat = (uint32)g_pFullFileSystem->GetFileTime( pFileRelativePath, "MOD" );
			Assert( unFileTimeFromStat == uTimestamp );
#endif 
		}
		
		return ( iResultCode == 0 );
	}
	return false;
}

CUGCFileRequest::CUGCFileRequest( void ) :
	m_hCloudID( k_UGCHandleInvalid ),
	m_UGCStatus( UGCFILEREQUEST_READY ),
	m_tFileUpdateTime( 0 ),
	m_flIOStartTime( 0 ),
	m_flDownloadProgress( 0.0f )
{
	// Start with these disabled
	m_szFileName[0] = '\0';
	m_szTargetDirectory[0] = '\0';
	m_szTargetFilename[0] = '\0';
	m_szErrorText[0] = '\0';

}

CUGCFileRequest::~CUGCFileRequest() = default;

bool CUGCFileRequest::FileInSync( const char *directory, const char *filename, uint32 updated )
{
	char path[MAX_PATH];
	V_ComposeFileName( directory, filename, path, sizeof( path ) );
	const long modified = g_pFullFileSystem->GetFileTime( path, "MOD" );
	return modified > 0 && uint32( modified ) >= updated;
}

// Use a sibling temporary file: a failed transfer must never look like a mountable addon.
UGCFileRequestStatus_t CUGCFileRequest::StartDownload( UGCHandle_t handle, const char *dir,
	const char *name, uint32 updated, bool force )
{
	if ( !dir || !name || !*name || V_IsAbsolutePath( dir ) || V_strstr( dir, ".." ) ||
		 V_strchr( dir, ':' ) || V_UnqualifiedFileName( name ) != name || V_strchr( name, ':' ) || V_strstr( name, ".." ) )
		return ThrowError( "Invalid Workshop target\n" );

	m_hCloudID = handle;
	m_tFileUpdateTime = updated;
	V_strcpy_safe( m_szTargetDirectory, dir );
	V_strcpy_safe( m_szTargetFilename, name );
	if ( !force && FileInSync( dir, name, updated ) )
	{
		MarkCompleteAndFree( false );
		return m_UGCStatus;
	}

	char root[MAX_PATH];
	g_pFullFileSystem->GetSearchPath( "MOD", false, root, sizeof( root ) );
	if ( !*root || V_strlen( root ) + V_strlen( dir ) + V_strlen( name ) + 7 >= MAX_PATH )
		return ThrowError( "Invalid Workshop directory\n" );
	g_pFullFileSystem->CreateDirHierarchy( dir, "MOD" );
	V_sprintf_safe( m_DownloadPath, "%s%s/%s.part", root, dir, name );
	V_FixSlashes( m_DownloadPath );
	ISteamRemoteStorage *storage = GetISteamRemoteStorage();
	if ( !storage )
		return ThrowError( "Workshop unavailable\n" );
	SteamAPICall_t call = storage->UGCDownloadToLocation( handle, m_DownloadPath, 0 );
	if ( call == k_uAPICallInvalid )
		return ThrowError( "Could not download %s\n", m_DownloadPath );
	m_callbackUGCDownload.Set( call, this, &CUGCFileRequest::Steam_OnUGCDownload );
	m_UGCStatus = UGCFILEREQUEST_DOWNLOADING;
	return m_UGCStatus;
}

UGCFileRequestStatus_t CUGCFileRequest::StartUpload( CUtlBuffer &buffer, const char *lpszFilename )
{
	// Start with the assumption of failure
	m_UGCStatus = UGCFILEREQUEST_ERROR;

#ifdef LOG_FILEREQUEST_PROGRESS
	Log_Msg( LOG_WORKSHOP, "[UGC] Saving %s to user cloud. (%f)\n", lpszFilename, Plat_FloatTime() );
#endif // LOG_FILEREQUEST_PROGRESS

	// Write the local copy of the file
	ISteamRemoteStorage *pRemoteStorage = GetISteamRemoteStorage();
	if ( pRemoteStorage == NULL )
		return ThrowError( "[UGC] Failed to write file to cloud\n" );

	UGCFileWriteStreamHandle_t hWriteStream = pRemoteStorage->FileWriteStreamOpen( lpszFilename );
	if ( hWriteStream == k_UGCFileStreamHandleInvalid )
		return ThrowError( "[UGC] Failed to write file to cloud\n" );

	uint32 nBytesWritten = 0;
	uint32 nBytesToWrite = buffer.TellPut();
	while ( nBytesToWrite )
	{
		uint32 nChunkSize = MIN( nBytesToWrite, (100*1024*1024) ); // 100Mb limit
		if ( !pRemoteStorage->FileWriteStreamWriteChunk( hWriteStream, buffer.PeekGet(nBytesWritten), nChunkSize ) )
		{
			// NOTE: This won't be necessary in future updates
			pRemoteStorage->FileWriteStreamCancel( hWriteStream );
			return ThrowError( "[UGC] Failed to write file to cloud\n" );
		}

		// Decrement the amount of bytes remaining
		nBytesToWrite -= nChunkSize;
		nBytesWritten += nChunkSize;
	}

	if ( !pRemoteStorage->FileWriteStreamClose( hWriteStream ) )
	{
		return ThrowError( "[UGC] Failed to write file to cloud\n" );
	}

#ifdef LOG_FILEREQUEST_PROGRESS
	Log_Msg( LOG_WORKSHOP, "[UGC] Sharing %s to user cloud. (%f)\n", lpszFilename, Plat_FloatTime() );
#endif // LOG_FILEREQUEST_PROGRESS

	// Now share the file (uploads it to the cloud)
	SteamAPICall_t hSteamAPICall = pRemoteStorage->FileShare( lpszFilename );
	m_callbackFileShare.Set( hSteamAPICall, this, &CUGCFileRequest::Steam_OnFileShare );

#ifdef FILEREQUEST_IO_STALL
	m_flIOStallStart = Plat_FloatTime();
#endif // FILEREQUEST_IO_STALL

	// Now, hold onto the filename
	V_ExtractFilePath( lpszFilename, m_szTargetDirectory, ARRAYSIZE( m_szTargetDirectory ) );
	V_StripTrailingSlash( m_szTargetDirectory );
	V_FixSlashes( m_szTargetDirectory );
	V_strncpy( m_szTargetFilename, V_UnqualifiedFileName( lpszFilename ), ARRAYSIZE( m_szTargetFilename ) );

	m_UGCStatus = UGCFILEREQUEST_UPLOADING;
	m_flIOStartTime = Plat_FloatTime();

	return m_UGCStatus;
}

//-----------------------------------------------------------------------------
// Purpose: FileShare complete for a file request
//-----------------------------------------------------------------------------
void CUGCFileRequest::Steam_OnFileShare( RemoteStorageFileShareResult_t *pResult, bool bError )
{
	char szFilename[MAX_PATH];
	GetFullPath( szFilename, ARRAYSIZE(szFilename) );
	
	if ( bError )
	{
		ThrowError( "[UGC] Upload of file %s to Steam cloud failed!\n", szFilename );
		return;
	}

#ifdef LOG_FILEREQUEST_PROGRESS
	Log_Msg( LOG_WORKSHOP, "[UGC] File %s shared to user cloud. UGC ID: %llu (%f)\n", szFilename, pResult->m_hFile, Plat_FloatTime() );
#endif // LOG_FILEREQUEST_PROGRESS

	// Save the return handle
	m_hCloudID = pResult->m_hFile;

	MarkCompleteAndFree();
}


void CUGCFileRequest::Steam_OnUGCDownload( RemoteStorageDownloadUGCResult_t *result, bool error )
{
	char path[MAX_PATH];
	GetFullPath( path, sizeof( path ) );
	char target[MAX_PATH];
	V_StripExtension( m_DownloadPath, target, sizeof( target ) );
	if ( error || result->m_eResult != k_EResultOK || result->m_hFile != m_hCloudID ||
		 !MoveFileExA( m_DownloadPath, target, MOVEFILE_REPLACE_EXISTING ) )
	{
		g_pFullFileSystem->RemoveFile( m_DownloadPath );
		ThrowError( "Workshop download failed: %s\n", path );
		return;
	}
	MarkCompleteAndFree();
}

UGCFileRequestStatus_t CUGCFileRequest::Update()
{
	if ( m_UGCStatus == UGCFILEREQUEST_DOWNLOADING )
	{
		int32 downloaded, total;
		ISteamRemoteStorage *storage = GetISteamRemoteStorage();
		if ( storage && storage->GetUGCDownloadProgress( m_hCloudID, &downloaded, &total ) && total > 0 )
			m_flDownloadProgress = float( downloaded ) / total;
	}
	return m_UGCStatus;
}

//-----------------------------------------------------------------------------
// Purpose: Get the local file name on disk, accounting for target directories and filenames
//-----------------------------------------------------------------------------
void CUGCFileRequest::GetFullPath( char *pDest, size_t strSize ) const
{
	V_SafeComposeFilename( GetDirectory(), GetFilename(), pDest, strSize );
}

//-----------------------------------------------------------------------------
// Purpose: Name on disk if not the same as in the cloud
//-----------------------------------------------------------------------------
const char *CUGCFileRequest::GetFilename( void ) const 
{ 
	return ( m_szTargetFilename[0] == '\0' ) ? m_szFileName : m_szTargetFilename; 
}

//-----------------------------------------------------------------------------
// Purpose: Get the local directory on disk, accounting for target directories
//-----------------------------------------------------------------------------
const char *CUGCFileRequest::GetDirectory( void ) const
{
	return ( m_szTargetDirectory[0] == '\0' ) ? NULL : m_szTargetDirectory;
}

//
// Marks the file request as complete and frees its internal buffers
//

void CUGCFileRequest::MarkCompleteAndFree( bool bUpdated /*= true*/ ) 
{ 
	m_bufContents.Purge();
	m_UGCStatus = UGCFILEREQUEST_FINISHED;
	m_flDownloadProgress = 1.0f;
	if ( bUpdated && m_tFileUpdateTime )
	{
		char path[MAX_PATH];
		GetFullPath( path, sizeof( path ) );
		UGCUtil_TimestampFile( path, m_tFileUpdateTime );
	}
}

UGCFileRequestStatus_t CUGCFileRequest::ThrowError( const char *lpszFormat, ... )
{
	va_list marker;
	va_start( marker, lpszFormat );
	Q_vsnprintf( m_szErrorText, sizeof( m_szErrorText ), lpszFormat, marker );
	va_end( marker );	

#ifdef LOG_FILEREQUEST_PROGRESS
	Log_Warning( LOG_WORKSHOP, "%s", m_szErrorText );
#endif // LOG_FILEREQUEST_PROGRESS

	m_UGCStatus = UGCFILEREQUEST_ERROR;

	return m_UGCStatus;
}

#endif // !NO_STEAM

//-----------------------------------------------------------------------------
// Purpose: Same as V_ComposeFilename but can deal with NULL pointers for the directory (meaning non-existant)
//-----------------------------------------------------------------------------
void V_SafeComposeFilename( const char *pPathIn, const char *pFilenameIn, char *pDest, size_t nDestSize )
{
	// If we've passed in a directory, then start with it
	if ( pPathIn != NULL )
	{
		V_strncpy( pDest, pPathIn, int( nDestSize ) );
		V_FixSlashes( pDest );
		V_AppendSlash( pDest, int( nDestSize ) );
	}
	else
	{
		// Make sure we're clear
		pDest[0] = '\0';
	}

	if ( pFilenameIn != NULL )
	{
		// Tack on the filename and fix slashes
		V_strncat( pDest, pFilenameIn, int( nDestSize ), COPY_ALL_CHARACTERS );
		V_FixSlashes( pDest );
	}
}
