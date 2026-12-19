// Editor pipe protocol: RS, "VRAD1 ", two decimal digits, space, stage token, LF (or CRLF).
// Only the game can report 100%, after the renderer accepts the sidecar.
#pragma once

#include <string.h>

namespace LightBake
{
constexpr char kPrefix[] = "\036VRAD1 ";

enum Phase
{
	Load, Props, Geometry, Lights, Samples, Sky, Textures, Acceleration, Transport, Reconstruct,
	Denoise, Probes, Filter, Encode, Write, Ready, Count
};
struct Step
{
	unsigned start;
	const char *token;
	const char *label;
};
constexpr Step kSteps[] = {
	{ 1, "load", "Loading map" },
	{ 4, "props", "Loading props" },
	{ 8, "geometry", "Building geometry" },
	{ 14, "lights", "Collecting lights" },
	{ 17, "samples", "Building samples" },
	{ 22, "sky", "Preparing sky and GPU" },
	{ 25, "textures", "Uploading textures" },
	{ 30, "bvh", "Building ray tracing scene" },
	{ 35, "gi", "Tracing global illumination" },
	{ 55, "reconstruct", "Reconstructing lightmaps" },
	{ 65, "denoise", "Denoising lightmaps" },
	{ 70, "probes", "Tracing ambient probes" },
	{ 82, "filter", "Filtering ambient probes" },
	{ 87, "encode", "Encoding lightmaps" },
	{ 92, "write", "Writing preview" },
	{ 99, "ready", "Applying lighting" }
};
static_assert( sizeof( kSteps ) / sizeof( Step ) == Count, "Missing bake phase" );

// One instance per launch. Pipe reads may split any byte, including the version tag and CRLF.
struct Reader
{
	unsigned percent = 0;
	const char *label = "Starting baker";

	template <typename Log>
	void Consume( const char *text, int size, Log log )
	{
		const char *end = text + size;
		while ( text < end )
		{
			if ( !used )
			{
				const char *mark = static_cast<const char *>( memchr( text, kPrefix[0], end - text ) );
				if ( !mark ) { log( text, int( end - text ) ); return; }
				if ( mark != text ) log( text, int( mark - text ) );
				text = mark;
			}
			if ( *text == kPrefix[0] ) used = 0;
			if ( *text == '\n' )
			{
				if ( used && record[used - 1] == '\r' ) --used;
				record[used] = 0;
				Parse();
				used = 0;
			}
			else if ( used < sizeof( record ) - 1 ) record[used++] = *text;
			++text;
		}
	}

private:
	char record[64] = {};
	unsigned used = 0;

	void Parse()
	{
		const unsigned prefix = sizeof( kPrefix ) - 1;
		if ( used < prefix + 4 || memcmp( record, kPrefix, prefix ) ) return;
		const char *p = record + prefix;
		if ( p[0] < '0' || p[0] > '9' || p[1] < '0' || p[1] > '9' || p[2] != ' ' ) return;
		const unsigned value = 10 * ( p[0] - '0' ) + ( p[1] - '0' );
		if ( value <= percent ) return;
		for ( int i = Count - 1; i >= 0; --i )
		{
			if ( value < kSteps[i].start ) continue;
			if ( !strcmp( p + 3, kSteps[i].token ) )
			{
				percent = value;
				label = kSteps[i].label;
			}
			return;
		}
	}
};
}
