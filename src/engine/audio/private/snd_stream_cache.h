// Lazy WAV cache. The loader validates records, the mixer contributes the first samples
// of a played sound, and playback can read them before validation.
#pragma once

#include "../../../filesystem/fileidentity.h"
#include "tier1/utldict.h"
#include "tier1/checksum_crc.h"

class CStreamingSoundCache
{
public:
	void Init( const char *language )
	{
#ifndef DEDICATED
		m_Identity = static_cast<IFileIdentity *>( g_pFullFileSystem->QueryInterface( FILE_IDENTITY_INTERFACE_VERSION ) );
		if ( m_Identity )
		{
			if ( !language || !*language )
				language = "english";
			if ( V_strlen( language ) > 32 || strpbrk( language, "\\/:" ) || !COM_IsValidPath( language ) )
			{
				m_Identity = NULL;
				return;
			}
			V_sprintf_safe( m_Name, "_stream_%s.cache", language );
		}
#endif
	}

	void Shutdown()
	{
		if ( m_Loaded )
		{
			Save();
			DevMsg( 1, "Streaming WAV cache: %d hits, %d rebuilt, %u entries\n", m_Hits, m_Rebuilt, m_Index.Count() );
		}
		m_Index.Purge();
		m_Data.Purge();
		m_Loaded = m_Dirty = false;
		m_Identity = NULL;
		m_Hits = m_Rebuilt = 0;
	}

	bool Enabled() const { return m_Identity != NULL; }

	void Prime()
	{
		if ( !m_Loaded )
		{
			if ( !Load() )
			{
				Warning( "Ignoring invalid streaming sound cache '%s'; rebuilding on demand.\n", m_Name );
				m_Data.Purge();
				m_Index.Purge();
				m_Dirty = true;
			}
			m_Loaded = 1;
		}
	}

	struct Startup_t
	{
		CAudioSourceCachedInfo info;
		FileIdentity_t identity;
		CAudioSourceCachedInfo *pending;
	};

	Startup_t *Start( const char *name, CAudioSourceCachedInfo *pending )
	{
		if ( !m_Loaded )
			return NULL;
		AUTO_LOCK( m_Mutex );
		int i = m_Index.Find( name );
		if ( i == m_Index.InvalidIndex() || !m_Index[i].prefix )
			return NULL;
		Startup_t *start = new Startup_t;
		start->pending = pending;
		start->identity = m_Index[i].identity;
		if ( Decode( m_Index[i], &start->info ) && start->info.CachedDataSize() )
			return start;
		delete start;
		return NULL;
	}

	bool Matches( const char *name, const FileIdentity_t &id )
	{
		AUTO_LOCK( m_Mutex );
		int i = m_Index.Find( name );
		return i != m_Index.InvalidIndex() && !memcmp( &m_Index[i].identity, &id, sizeof( id ) );
	}

	// Keep the first eighth of a second, not the sample payload. Capture converted PCM
	// on first mix, never when a script merely precaches a name.
	void Remember( const char *name, CAudioSourceCachedInfo *info, const void *samples )
	{
		if ( !m_Loaded || !info || info->CachedDataSize() || info->Format() != WAVE_FORMAT_PCM )
			return;
		const int bytes = MIN( info->SampleCount(), info->SampleRate() / 8 ) * info->SampleSize();
		if ( bytes <= 0 || bytes >= 65535 || bytes > info->DataSize() )
			return;
		AUTO_LOCK( m_Mutex );
		int i = m_Index.Find( name );
		if ( i == m_Index.InvalidIndex() || m_Index[i].prefix || m_Data.TellPut() + bytes > kMaxBytes / 2 )
			return;
		byte *prefix = new byte[bytes];
		memcpy( prefix, samples, bytes );
		info->SetCachedDataSize( bytes );
		info->SetCachedData( prefix );
		Entry_t &entry = m_Index[i];
		entry.offset = m_Data.TellPut();
		info->Save( m_Data );
		entry.length = m_Data.TellPut() - entry.offset;
		entry.prefix = true;
		m_Dirty = true;
	}

	bool Restore( const char *name, FileHandle_t file, FileIdentity_t &id, CAudioSourceCachedInfo *info )
	{
		if ( !m_Identity )
			return false;
		Prime();
		bool valid = m_Identity->GetIdentity( file, id );
		AUTO_LOCK( m_Mutex );

		int i = m_Index.Find( name );
		if ( !valid )
		{
			// Missing and BSP-local sounds must never inherit an older loose or VPK entry.
			id.size = 0;
			if ( i != m_Index.InvalidIndex() )
			{
				m_Index.RemoveAt( i );
				m_Dirty = true;
			}
			return false;
		}
		if ( i == m_Index.InvalidIndex() )
			return false;

		const Entry_t &entry = m_Index[i];
		if ( !memcmp( &entry.identity, &id, sizeof( id ) ) )
		{
			if ( Decode( entry, info ) )
			{
				++m_Hits;
				return true;
			}
			info->Clear();
			info->SetType( CAudioSource::AUDIO_SOURCE_WAV );
		}
		m_Index.RemoveAt( i );
		m_Dirty = true;
		return false;
	}

	void Store( const char *name, const FileIdentity_t &id, CAudioSourceCachedInfo *info )
	{
		if ( !id.size || !ValidWave( info, id.size ) )
			return;

		AUTO_LOCK( m_Mutex );
		Entry_t entry = { id, m_Data.TellPut(), 0, false };
		info->Save( m_Data );
		entry.length = m_Data.TellPut() - entry.offset;
		m_Index.Insert( name, entry );
		++m_Rebuilt;
		m_Dirty = true;
	}

	void Save()
	{
		AUTO_LOCK( m_Mutex );
		if ( !m_Dirty )
			return;

		char path[MAX_PATH];
		if ( !GetLocalSoundCachePath( m_Name, path ) )
			return;

		// Copy unchanged records verbatim. Never re-open sounds or serialize live mixer objects here.
		CUtlBuffer out;
		out.PutInt( kMagic );
		out.PutInt( kVersion );
		out.PutInt( 0 );
		FOR_EACH_DICT( m_Index, i )
		{
			const Entry_t &entry = m_Index[i];
			out.PutString( m_Index.GetElementName( i ) );
			out.Put( &entry.identity, sizeof( entry.identity ) );
			out.PutInt( entry.length );
			out.Put( (const byte *)m_Data.Base() + entry.offset, entry.length );
		}
		if ( out.TellPut() > kMaxBytes )
			return;
		CRC32_t crc = Checksum( out );
		memcpy( (byte *)out.Base() + 8, &crc, sizeof( crc ) );
		if ( Publish( path, out ) )
		{
			m_Dirty = false;
			DevMsg( 1, "Saved streaming WAV cache '%s' (%d bytes)\n", m_Name, out.TellPut() );
		}
		else
		{
			Warning( "Could not save streaming sound cache '%s'\n", path );
		}
	}

private:
	static constexpr int kMagic = MAKEID( 'S', 'W', 'A', 'V' );
	static constexpr int kVersion = 1;
	static constexpr int kHeaderBytes = 12;
	static constexpr int kMaxBytes = 32 * 1024 * 1024;

	struct Entry_t
	{
		FileIdentity_t identity;
		int offset;
		int length;
		bool prefix;
	};

	bool Decode( const Entry_t &entry, CAudioSourceCachedInfo *info )
	{
		CUtlBuffer record( (const byte *)m_Data.Base() + entry.offset, entry.length, CUtlBuffer::READ_ONLY );
		info->Restore( record );
		return record.IsValid() && !record.GetBytesRemaining() && ValidWave( info, entry.identity.size ) &&
			info->CachedDataSize() <= info->DataSize();
	}

	static bool ValidWave( CAudioSourceCachedInfo *info, uint32 size )
	{
		return info->Type() == CAudioSource::AUDIO_SOURCE_WAV && !info->HasErrorLoading() && info->Format() &&
			info->SampleRate() > 0 && info->SampleCount() > 0 && info->DataStart() > 0 && info->DataSize() > 0 &&
			(uint64)info->DataStart() + info->DataSize() <= size;
	}

	static CRC32_t Checksum( CUtlBuffer &data )
	{
		return CRC32_ProcessSingleBuffer( (const byte *)data.Base() + kHeaderBytes, data.TellPut() - kHeaderBytes );
	}

	bool Load()
	{
		char path[MAX_PATH];
		if ( !GetLocalSoundCachePath( m_Name, path ) )
			return true;
		FileHandle_t file = g_pFullFileSystem->Open( path, "rb", "MOD" );
		if ( !file )
			return true;
		const unsigned int bytes = g_pFullFileSystem->Size( file );
		bool read = bytes >= kHeaderBytes && bytes <= kMaxBytes && g_pFullFileSystem->ReadToBuffer( file, m_Data );
		g_pFullFileSystem->Close( file );
		if ( !read || (unsigned int)m_Data.TellPut() != bytes || m_Data.GetInt() != kMagic ||
			 m_Data.GetInt() != kVersion || (CRC32_t)m_Data.GetInt() != Checksum( m_Data ) )
			return false;

		while ( m_Data.GetBytesRemaining() > 0 )
		{
			const char *name = (const char *)m_Data.PeekGet();
			const char *end = (const char *)memchr( name, 0, MIN( MAX_PATH, m_Data.GetBytesRemaining() ) );
			if ( !end || end == name )
				return false;
			m_Data.SeekGet( CUtlBuffer::SEEK_CURRENT, (int)( end - name ) + 1 );
			Entry_t entry;
			m_Data.Get( &entry.identity, sizeof( entry.identity ) );
			entry.length = m_Data.GetInt();
			entry.offset = m_Data.TellGet();
			if ( !m_Data.IsValid() || entry.length < 21 || entry.length > m_Data.GetBytesRemaining() )
				return false;
			// The fixed record header starts with infolong, then the serialized flags byte.
			entry.prefix = ( *(const byte *)m_Data.PeekGet( sizeof( int ) ) & 2 ) != 0;
			// Old caches could contain repeated paths. Each retained record still needs a matching file identity.
			if ( m_Index.HasElement( name ) )
				m_Dirty = true;
			else
				m_Index.Insert( name, entry );
			m_Data.SeekGet( CUtlBuffer::SEEK_CURRENT, entry.length );
		}
		return m_Data.IsValid();
	}

	static bool Publish( const char *path, CUtlBuffer &out )
	{
		char directory[MAX_PATH], temp[MAX_PATH];
		V_strcpy_safe( directory, path );
		V_StripFilename( directory );
		g_pFullFileSystem->CreateDirHierarchy( directory, "MOD" );
		if ( V_snprintf( temp, sizeof( temp ), "%s.%lu.tmp", path, GetCurrentProcessId() ) >= MAX_PATH - 1 )
			return false;
		HANDLE file = CreateFileA( temp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( file == INVALID_HANDLE_VALUE )
			return false;
		DWORD written = 0;
		bool ok = WriteFile( file, out.Base(), out.TellPut(), &written, NULL ) && written == (DWORD)out.TellPut();
		CloseHandle( file );
		if ( ok && MoveFileExA( temp, path, MOVEFILE_REPLACE_EXISTING ) )
			return true;
		DeleteFileA( temp );
		return false;
	}

	IFileIdentity *m_Identity = NULL;
	char m_Name[64] = {};
	// Published after the worker has indexed the file; subsequent index and buffer access uses m_Mutex.
	CInterlockedInt m_Loaded;
	CThreadFastMutex m_Mutex;
	bool m_Dirty = false;
	int m_Hits = 0;
	int m_Rebuilt = 0;
	// SFX filenames already have canonical separators. The slash-folding comparator orders both
	// "rage\..." < "rageat\..." and "rageat\..." < "rage\...", which breaks tree lookup.
	CUtlDict<Entry_t> m_Index;
	CUtlBuffer m_Data;
};
