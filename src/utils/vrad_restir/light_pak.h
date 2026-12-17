// The .light pak is a classic ZIP relative to the last BSP lump. Stream its two large assets
// into the temporary sidecar; only the directory and a bounded compression buffer stay in memory.
#pragma once

#include "zip_uncompressed.h"
#include "tier1/checksum_crc.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlvector.h"
#include "../../thirdparty/zstd/zstd.h"
#include <stdio.h>
#include <limits.h>

class CLightPakWriter
{
public:
	explicit CLightPakWriter( FILE *file, int offset ) : m_File( file ), m_Start( offset ) {}

	~CLightPakWriter() { ZSTD_freeCCtx( m_Context ); }

	CLightPakWriter( const CLightPakWriter & ) = delete;
	CLightPakWriter &operator=( const CLightPakWriter & ) = delete;

	bool Add( const char *name, const void *data, int bytes, bool compress )
	{
		const size_t length = strlen( name );
		if ( !length || length > USHRT_MAX || bytes <= 0 || m_Count >= USHRT_MAX - 1 )
			return false;
		ZIP_FileHeader entry{};
		entry.signature = PKID( 1, 2 );
		entry.versionMadeBy = entry.versionNeededToExtract = compress ? 63 : 10;
		entry.compressionMethod = compress ? 93 : 0; // APPNOTE 4.4.5: Zstandard or stored
		entry.uncompressedSize = bytes;
		entry.fileNameLength = uint16( length );
		entry.relativeOffsetOfLocalHeader = m_Bytes;
		entry.crc32 = CRC32_ProcessSingleBuffer( data, bytes );

		ZIP_LocalFileHeader local{};
		local.signature = PKID( 3, 4 );
		local.versionNeededToExtract = entry.versionNeededToExtract;
		local.compressionMethod = entry.compressionMethod;
		local.fileNameLength = entry.fileNameLength;
		local.uncompressedSize = entry.uncompressedSize;
		local.crc32 = entry.crc32;
		local.compressedSize = compress ? 0 : bytes;
		if ( !Write( &local, sizeof( local ) ) || !Write( name, length ) )
			return false;
		const int start = m_Bytes;
		if ( compress )
		{
			if ( !WriteFrame( data, bytes ) )
				return false;
			local.compressedSize = m_Bytes - start;
			if ( fseek( m_File, m_Start + entry.relativeOffsetOfLocalHeader, SEEK_SET ) ||
			    fwrite( &local, sizeof( local ), 1, m_File ) != 1 || fseek( m_File, m_Start + m_Bytes, SEEK_SET ) )
				return false;
		}
		else if ( !Write( data, bytes ) )
			return false;
		entry.compressedSize = local.compressedSize;
		m_Directory.Put( &entry, sizeof( entry ) );
		m_Directory.Put( name, int( length ) );
		++m_Count;
		return m_Directory.IsValid();
	}

	bool Finish( int &pakBytes )
	{
		ZIP_EndOfCentralDirRecord end{};
		end.signature = PKID( 5, 6 );
		end.nCentralDirectoryEntries_ThisDisk = end.nCentralDirectoryEntries_Total = m_Count;
		end.centralDirectorySize = m_Directory.TellPut();
		end.startOfCentralDirOffset = m_Bytes;
		if ( !Write( m_Directory.Base(), end.centralDirectorySize ) || !Write( &end, sizeof( end ) ) )
			return false;
		pakBytes = m_Bytes;
		return true;
	}

private:
	bool Write( const void *data, size_t bytes )
	{
		if ( bytes > size_t( INT_MAX - m_Start - m_Bytes ) || fwrite( data, 1, bytes, m_File ) != bytes )
			return false;
		m_Bytes += int( bytes );
		return true;
	}

	bool WriteFrame( const void *data, int bytes )
	{
		if ( !m_Context )
		{
			m_Context = ZSTD_createCCtx();
			if ( !m_Context || ZSTD_isError( ZSTD_CCtx_setParameter( m_Context, ZSTD_c_compressionLevel, 9 ) ) ||
			    ZSTD_isError( ZSTD_CCtx_setParameter( m_Context, ZSTD_c_checksumFlag, 1 ) ) )
				return false;
			m_Buffer.SetCount( int( ZSTD_CStreamOutSize() ) );
		}
		// A single end directive with the entire input pledges the exact uncompressed size.
		ZSTD_inBuffer input{ data, size_t( bytes ), 0 };
		for ( ;; )
		{
			ZSTD_outBuffer output{ m_Buffer.Base(), size_t( m_Buffer.Count() ), 0 };
			const size_t remaining = ZSTD_compressStream2( m_Context, &output, &input, ZSTD_e_end );
			if ( ZSTD_isError( remaining ) || !Write( output.dst, output.pos ) )
				return false;
			if ( !remaining )
				return input.pos == input.size;
		}
	}

	FILE *m_File;
	int m_Start, m_Bytes = 0;
	uint16 m_Count = 0;
	CUtlBuffer m_Directory;
	CUtlVector<uint8> m_Buffer;
	ZSTD_CCtx *m_Context = nullptr;
};
