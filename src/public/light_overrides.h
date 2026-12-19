// Shared editor/baker wire format. Added lights extend the original BSP ordinals, never live edicts.
#pragma once

#include "bspfile.h"
#include "filesystem.h"
#include "tier1/KeyValues.h"
#include "tier1/checksum_crc.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlmap.h"
#include <stdlib.h>

namespace LightOverrides
{
const int kMaxBytes = 8 * 1024 * 1024;
// Old-style falloff for added local lights; both consumers normalize brightness at 100 units.
const float kAddedQuadraticAttn = 0.01f;

inline void Path( const char *map, char *out, int size )
{
	char base[MAX_PATH];
	V_FileBase( map, base, sizeof( base ) );
	V_snprintf( out, size, "maps/%s_light_overrides.txt", base );
}

inline void Identity( const char *data, int bytes, char (&crc)[9] )
{
	V_snprintf( crc, sizeof( crc ), "%08X", CRC32_ProcessSingleBuffer( data, bytes ) );
}

inline bool ValidCookie( const char *s )
{
	if ( !*s || *s == '/' || V_strlen( s ) >= MAX_PATH || V_strstr( s, ".." ) )
		return false;
	for ( ; *s; ++s )
		if ( *s < ' ' || V_strchr( "\\:\"*?<>|#", *s ) )
			return false;
	return true;
}

inline bool IsBeam( const char *name )
{
	return !V_strcmp( name, "beam_spotlight" ) || !V_strcmp( name, "point_spotlight" );
}

inline bool IsLight( const char *name )
{
	return !V_strcmp( name, "light" ) || !V_strcmp( name, "light_spot" ) ||
		!V_strcmp( name, "light_environment" ) || !V_strcmp( name, "light_directional" ) || IsBeam( name );
}

inline bool IsCreatableLight( const char *name )
{
	return !V_strcmp( name, "light" ) || !V_strcmp( name, "light_spot" ) ||
		!V_strcmp( name, "light_directional" );
}

inline bool IsAdded( KeyValues *row )
{
	return row->GetBool( "_added" );
}

// Call after validating the row schema and unique IDs. The tail can be listed in any order.
inline bool ValidateOrdinals( KeyValues *root, int originalCount, int &total )
{
	total = originalCount;
	int last = originalCount - 1;
	for ( KeyValues *row = root->GetFirstTrueSubKey(); row; row = row->GetNextTrueSubKey() )
	{
		const int id = row->GetInt( "id" );
		if ( !IsAdded( row ) )
		{
			if ( id >= originalCount ) return false;
			continue;
		}
		if ( id < originalCount || id >= MAX_MAP_ENTITIES ) return false;
		++total;
		last = MAX( id, last );
	}
	return total <= MAX_MAP_ENTITIES && last == total - 1;
}

inline bool Numbers( const char *text, int count, double low, double high )
{
	for ( int i = 0; i < count; ++i )
	{
		char *end;
		const double n = strtod( text, &end );
		if ( end == text || !( n >= low && n <= high ) || ( *end && !V_isspace( *end ) ) )
			return false;
		text = end;
	}
	while ( V_isspace( *text ) ) ++text;
	return !*text;
}

inline bool ValidField( const char *key, const char *value, bool spot, bool directional )
{
	if ( !V_strcmp( key, "id" ) )
	{
		char *end;
		const double n = strtod( value, &end );
		return *value && !*end && n > 0 && n < INT_MAX && n == atoi( value );
	}
	if ( !V_strcmp( key, "classname" ) ) return IsLight( value );
	if ( !V_strcmp( key, "_added" ) ) return !V_strcmp( value, "1" );
	if ( !V_strcmp( key, "origin" ) ) return Numbers( value, 3, -32768, 32768 );
	if ( !V_strcmp( key, "angles" ) ) return Numbers( value, 3, -36000, 36000 );
	if ( !V_strcmp( key, "pitch" ) || !V_strcmp( key, "angle" ) ) return Numbers( value, 1, -36000, 36000 );
	if ( !V_strcmp( key, "_light" ) || !V_strcmp( key, "_lightHDR" ) )
	{
		float r, g, b, brightness;
		return Numbers( value, 4, 0, 1e9 ) && sscanf( value, "%f %f %f %f", &r, &g, &b, &brightness ) == 4 &&
			r <= 255 && g <= 255 && b <= 255;
	}
	if ( !V_strcmp( key, "_lightscaleHDR" ) ) return Numbers( value, 1, 0, 1000 );
	if ( !V_strcmp( key, "_volumetric" ) || !V_strcmp( key, "_disabled" ) )
		return !V_strcmp( value, "0" ) || !V_strcmp( value, "1" );
	if ( !V_strcmp( key, "_shadowmap" ) )
		return !V_strcmp( value, "0" ) || !V_strcmp( value, "1" ) || ( !directional && !V_strcmp( value, "2" ) );
	if ( !V_strcmp( key, "_cookie" ) ) return spot && ValidCookie( value );
	if ( !V_strcmp( key, "_inner_cone" ) || !V_strcmp( key, "_cone" ) )
		return spot && Numbers( value, 1, 0, 90 );
	if ( !V_strcmp( key, "_distance" ) || !V_strcmp( key, "_fifty_percent_distance" ) ||
		!V_strcmp( key, "_zero_percent_distance" ) ) return !directional && Numbers( value, 1, 0, 1e6 );
	return false;
}

static inline bool ValidAddedRow( KeyValues *row, bool spot, bool directional )
{
	// Full rows need no inherited angles, color variants, or alternate falloff from a BSP entity.
	const char *const required[] = { "origin", "angles", "_light", "_disabled", "_volumetric", "_shadowmap" };
	for ( const char *field : required )
		if ( !row->FindKey( field ) ) return false;
	if ( row->FindKey( "pitch" ) || row->FindKey( "angle" ) || row->FindKey( "_lightHDR" ) ||
		row->FindKey( "_lightscaleHDR" ) || row->FindKey( "_fifty_percent_distance" ) ||
		row->FindKey( "_zero_percent_distance" ) || ( !directional && !row->FindKey( "_distance" ) ) )
		return false;
	if ( !spot ) return true;
	const float inner = row->GetFloat( "_inner_cone", -1 ), outer = row->GetFloat( "_cone" );
	return inner >= 0 && outer >= inner && outer > 0 && ( !row->FindKey( "_cookie" ) || outer < 90 );
}

inline bool Validate( KeyValues *root, const char *crc )
{
	if ( V_strcmp( root->GetName(), "LightOverrides" ) || root->GetNextKey() ||
		V_strcmp( root->GetString( "version" ), "1" ) || V_stricmp( root->GetString( "entityCRC" ), crc ) )
		return false;
	int headers = 0;
	for ( KeyValues *v = root->GetFirstValue(); v; v = v->GetNextValue() ) ++headers;
	if ( headers != 2 ) return false;
	CUtlMap<int, bool> ids( DefLessFunc( int ) );
	for ( KeyValues *row = root->GetFirstTrueSubKey(); row; row = row->GetNextTrueSubKey() )
	{
		const char *name = row->GetString( "classname" );
		if ( V_strcmp( row->GetName(), "light" ) || !IsLight( name ) || row->GetFirstTrueSubKey() ) return false;
		const bool spot = !V_strcmp( name, "light_spot" );
		const bool beam = IsBeam( name );
		if ( beam && !row->FindKey( "_disabled" ) ) return false;
		const bool directional = !spot && V_strcmp( name, "light" );
		for ( KeyValues *v = row->GetFirstValue(); v; v = v->GetNextValue() )
		{
			if ( beam && V_strcmp( v->GetName(), "id" ) && V_strcmp( v->GetName(), "classname" ) &&
				V_strcmp( v->GetName(), "_disabled" ) ) return false;
			if ( row->FindKey( v->GetName() ) != v || !ValidField( v->GetName(), v->GetString(), spot, directional ) )
				return false;
		}
		const int id = row->GetInt( "id" );
		if ( IsAdded( row ) && ( !IsCreatableLight( name ) || !ValidAddedRow( row, spot, directional ) ) )
			return false;
		if ( id <= 0 || ids.Find( id ) != ids.InvalidIndex() ) return false;
		ids.Insert( id, true );
	}
	return true;
}

inline bool Parse( const char *path, const char *text, const char *crc, KeyValues *root )
{
	// No includes or conditional expansion: a sidecar must be completely self-contained.
	if ( !V_strchr( text, '#' ) && root->LoadFromBuffer( path, text, NULL, NULL, NULL, true ) && Validate( root, crc ) )
		return true;
	Warning( "Invalid light overrides or different BSP entity lump: %s (expected CRC %s)\n", path, crc );
	return false;
}

inline bool Load( IFileSystem *fs, const char *mount, const char *map, const char *entityData, int entityBytes,
	KeyValues *root, CUtlBuffer *sourceText = NULL )
{
	char path[MAX_PATH], crc[9];
	Path( map, path, sizeof( path ) );
	CUtlBuffer storage;
	CUtlBuffer &buf = sourceText ? *sourceText : storage;
	buf.Clear();
	if ( !fs->FileExists( path, mount ) ) return true;
	FileHandle_t file = fs->Open( path, "rb", mount );
	if ( file == FILESYSTEM_INVALID_HANDLE ) return false;
	const unsigned size = fs->Size( file );
	if ( size && size <= kMaxBytes )
	{
		buf.EnsureCapacity( size + 1 );
		const int bytes = fs->Read( buf.Base(), (int)size, file );
		if ( bytes == (int)size )
		{
			buf.SeekPut( CUtlBuffer::SEEK_HEAD, bytes );
			( (char *)buf.Base() )[bytes] = 0;
		}
	}
	fs->Close( file );
	if ( !buf.TellPut() || memchr( buf.Base(), 0, buf.TellPut() ) )
	{
		Warning( "Unreadable or oversized light overrides: %s\n", path );
		return false;
	}
	Identity( entityData, entityBytes, crc );
	return Parse( path, (const char *)buf.Base(), crc, root );
}
}
