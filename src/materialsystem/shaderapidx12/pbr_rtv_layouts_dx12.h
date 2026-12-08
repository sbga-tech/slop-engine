// Shared naming contract for baked PBR pixel output signatures.
#pragma once

#include <string_view>

namespace shaderapidx12
{
inline const char *PbrRtvSuffix( unsigned int mask )
{
	switch ( mask )
	{
	case 0x00:
		return "_rtv00";
	case 0x01:
		return "_rtv01";
	case 0xbf:
		return "_rtvbf";
	default:
		return nullptr;
	}
}

// A top-level source opts into signatures without changing any material combo indices.
// The primary logical keeps the source's default signature; aliases share its combo table.
// Colour layouts: depth only (00), scene colour alone (01: forward draws) and the deferred G-buffer (bf, also the
// primary: slot 6 is unbound, so no handover variant exists). See native_src/pbr_outputs.hlsli.
template <class Visitor>
void VisitPbrRtvLayouts( std::string_view source, Visitor &&emit )
{
	if ( source.find( "// PBR_RTV_VARIANTS: color" ) != std::string_view::npos )
	{
		emit( 0xbf, "" );
		constexpr int masks[] = { 0x00, 0x01, 0xbf };
		for ( int mask : masks )
			emit( mask, PbrRtvSuffix( mask ) );
	}
	else if ( source.find( "// PBR_RTV_VARIANTS: depth" ) != std::string_view::npos )
	{
		emit( 0x01, "" );
		emit( 0x00, PbrRtvSuffix( 0x00 ) );
	}
	else
		emit( -1, "" );
}
} // namespace shaderapidx12
