//========= Copyright � 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwrite_2.h>
#include <wrl/implements.h>
#include "vgui_surfacelib/Win32Font.h"
#include "vgui_surfacelib/fontmanager.h"
#include "language.h"
#include "FontEffects.h"

#include "tier0/memdbgon.h"

using Microsoft::WRL::ComPtr;

static const wchar_t *s_ConsoleFaces[] = { L"Cascadia Code", L"Consolas", L"Courier New", L"Lucida Console", L"Segoe UI" };

static HFONT SelectConsoleFont( HDC dc, int tall, int &firstFallback )
{
	// CreateFont succeeds even for an absent family. Check the actual match before accepting it.
	for ( int i = 0; i < ARRAYSIZE( s_ConsoleFaces ); ++i )
	{
		HFONT font = ::CreateFontW( tall, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
			OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, s_ConsoleFaces[i] );
		if ( !font )
			continue;
		HGDIOBJ old = ::SelectObject( dc, font );
		wchar_t actual[LF_FACESIZE];
		if ( old && ::GetTextFaceW( dc, ARRAYSIZE( actual ), actual ) && !_wcsicmp( actual, s_ConsoleFaces[i] ) )
		{
			firstFallback = i + 1;
			return font;
		}
		if ( old )
			::SelectObject( dc, old );
		::DeleteObject( font );
	}
	return nullptr;
}

// VGUI requests one UTF-16 code unit at a time. Supply that span and the game's locale to
// DirectWrite's system fallback, without constructing a text layout for every missing glyph.
struct CDirectWriteFont final : Microsoft::WRL::RuntimeClass<
	Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IDWriteTextAnalysisSource >
{
	STDMETHOD( GetTextAtPosition )( UINT32 pos, const WCHAR **text, UINT32 *length ) override
	{
		*text = pos == 0 ? &character : nullptr;
		*length = pos == 0 ? 1 : 0;
		return S_OK;
	}

	STDMETHOD( GetTextBeforePosition )( UINT32 pos, const WCHAR **text, UINT32 *length ) override
	{
		*text = pos == 1 ? &character : nullptr;
		*length = pos == 1 ? 1 : 0;
		return S_OK;
	}

	STDMETHOD_( DWRITE_READING_DIRECTION, GetParagraphReadingDirection )() override
	{
		return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT;
	}

	STDMETHOD( GetLocaleName )( UINT32 pos, UINT32 *length, const WCHAR **name ) override
	{
		*name = locale;
		*length = pos == 0 ? 1 : 0;
		return S_OK;
	}

	STDMETHOD( GetNumberSubstitution )( UINT32 pos, UINT32 *length, IDWriteNumberSubstitution **substitution ) override
	{
		*substitution = nullptr;
		*length = pos == 0 ? 1 : 0;
		return S_OK;
	}

	bool Init( HDC dc, const TEXTMETRICW &tm, int flags, int firstFallback )
	{
		ComPtr<IDWriteGdiInterop> interop;
		if ( FAILED( DWriteCreateFactory( DWRITE_FACTORY_TYPE_SHARED, __uuidof( IDWriteFactory2 ),
				reinterpret_cast<IUnknown **>( factory.GetAddressOf() ) ) ) ||
			FAILED( factory->GetGdiInterop( &interop ) ) ||
			FAILED( interop->CreateFontFaceFromHdc( dc, &face ) ) ||
			FAILED( factory->GetSystemFontFallback( &fallback ) ) )
			return false;

		if ( firstFallback < ARRAYSIZE( s_ConsoleFaces ) )
		{
			const DWRITE_UNICODE_RANGE range = { 0, 0xffff };
			ComPtr<IDWriteFontFallbackBuilder> builder;
			ComPtr<IDWriteFontFallback> ordered;
			if ( FAILED( factory->CreateFontFallbackBuilder( &builder ) ) ||
				FAILED( builder->AddMapping( &range, 1, s_ConsoleFaces + firstFallback,
					ARRAYSIZE( s_ConsoleFaces ) - firstFallback ) ) ||
				FAILED( builder->AddMappings( fallback.Get() ) ) ||
				FAILED( builder->CreateFontFallback( &ordered ) ) )
				return false;
			fallback = ordered;
		}

		// CreateFont's positive height includes internal leading. DWrite wants the em size in pixels.
		emSize = tm.tmHeight - tm.tmInternalLeading;
		weight = static_cast<DWRITE_FONT_WEIGHT>( tm.tmWeight );
		style = tm.tmItalic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;
		mode = ( flags & FONTFLAG_ANTIALIAS ) ? DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC : DWRITE_RENDERING_MODE_ALIASED;
		face->GetMetrics( &metrics );
		const char *name = FontManager().GetLanguage();
		// VGUI accepts both spellings, but the Steam language table lists only "koreana".
		const ELanguage language = !V_stricmp( name, "korean" ) ? k_Lang_Korean : PchLanguageToELanguage( name );
		LCIDToLocaleName( GetLanguageCodeID( language ), locale, ARRAYSIZE( locale ), 0 );
		return true;
	}

	// Measurements and the subsequent atlas upload normally request the same glyph. Retain just
	// that analysis on the VGUI thread, not a COM object for every entry in the widths cache.
	bool Analyze( wchar_t ch )
	{
		if ( analysis && character == ch )
			return true;

		analysis.Reset();
		character = ch;
		UINT32 code = ch;
		UINT16 index = 0;
		if ( FAILED( face->GetGlyphIndices( &code, 1, &index ) ) )
			return false;
		if ( !index && ch <= 0xff && face->IsSymbolFont() )
		{
			UINT32 symbol = 0xf000 + ch;
			face->GetGlyphIndices( &symbol, 1, &index );
		}

		IDWriteFontFace *selected = face.Get();
		ComPtr<IDWriteFontFace> alternate;
		float size = static_cast<float>( emSize );
		if ( !index && ch >= L' ' )
		{
			ComPtr<IDWriteFont> font;
			UINT32 mapped;
			float scale;
			if ( SUCCEEDED( fallback->MapCharacters( this, 0, 1, nullptr, nullptr, weight, style,
					DWRITE_FONT_STRETCH_NORMAL, &mapped, &font, &scale ) ) && font &&
				SUCCEEDED( font->CreateFontFace( &alternate ) ) )
			{
				selected = alternate.Get();
				size *= scale;
				if ( FAILED( selected->GetGlyphIndices( &code, 1, &index ) ) )
					return false;
			}
		}

		DWRITE_GLYPH_METRICS glyph;
		if ( FAILED( selected->GetGdiCompatibleGlyphMetrics( size, 1.0f, nullptr, FALSE, &index, 1, &glyph ) ) )
			return false;
		DWRITE_FONT_METRICS selectedMetrics;
		selected->GetMetrics( &selectedMetrics );
		advance = static_cast<int>( glyph.advanceWidth * size / selectedMetrics.designUnitsPerEm + 0.5f );

		// The atlas is tinted and scaled at draw time. Grayscale produces one coverage byte
		// per pixel, not ClearType's three display-dependent color channels.
		DWRITE_GLYPH_RUN run = { selected, size, 1, &index, nullptr, nullptr, FALSE, 0 };
		// Binary coverage needs grid fitting to keep thin strokes intact, even with unhinted grayscale text.
		const bool gridFit = mode == DWRITE_RENDERING_MODE_ALIASED || FontManager().IsFontHintingEnabled();
		return SUCCEEDED( factory->CreateGlyphRunAnalysis( &run, nullptr, mode, DWRITE_MEASURING_MODE_NATURAL,
			gridFit ? DWRITE_GRID_FIT_MODE_ENABLED : DWRITE_GRID_FIT_MODE_DISABLED,
			DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, 0, 0, &analysis ) );
	}

	void DrawRule( unsigned char *rgba, int wide, int tall, int baseline, int position, int thickness ) const
	{
		int y = baseline - MulDiv( position, emSize, metrics.designUnitsPerEm );
		int rows = MAX( 1, MulDiv( thickness, emSize, metrics.designUnitsPerEm ) );
		y = clamp( y, 0, tall - 1 );
		memset( rgba + 4 * wide * y, 255, 4 * wide * MIN( rows, tall - y ) );
	}

	ComPtr<IDWriteFactory2> factory;
	ComPtr<IDWriteFontFace> face;
	ComPtr<IDWriteFontFallback> fallback;
	ComPtr<IDWriteGlyphRunAnalysis> analysis;
	DWRITE_FONT_METRICS metrics;
	DWRITE_FONT_WEIGHT weight;
	DWRITE_FONT_STYLE style;
	DWRITE_RENDERING_MODE mode;
	WCHAR locale[LOCALE_NAME_MAX_LENGTH] = {};
	wchar_t character = 0;
	int emSize;
	int advance;
};

CWin32Font::CWin32Font() : m_ExtendedABCWidthsCache( 256, 0, &ExtendedABCWidthsCacheLessFunc )
{
	m_szName = UTL_INVAL_SYMBOL;
	m_iTall = 0;
	m_iWeight = 0;
	m_iHeight = 0;
	m_iAscent = 0;
	m_iFlags = 0;
	m_iMaxCharWidth = 0;
	m_hFont = nullptr;
	m_pDWrite = nullptr;
	m_bUnderlined = false;
	m_iBlur = 0;
	m_iScanLines = 0;
	m_bRotary = false;
	m_bAdditive = false;
	m_ExtendedABCWidthsCache.EnsureCapacity( 128 );
}

CWin32Font::~CWin32Font()
{
	if ( m_pDWrite )
		m_pDWrite->Release();
	if ( m_hFont )
		::DeleteObject( m_hFont );
}

void CWin32Font::ClearGlyphCache()
{
	if ( m_pDWrite )
	{
		m_pDWrite->analysis.Reset();
		m_ExtendedABCWidthsCache.RemoveAll();
	}
}

bool CWin32Font::Create( const char *windowsFontName, int tall, int weight, int blur, int scanlines, int flags )
{
	// Keep Windows font matching for process-private .vfonts and the native tool surface.
	// The game only needs the DC long enough to obtain the selected face and line metrics.
	HDC dc = ::CreateCompatibleDC( nullptr );
	if ( !dc )
		return false;
	int firstFallback = ARRAYSIZE( s_ConsoleFaces );
	if ( !V_stricmp( windowsFontName, kConsoleFontFamily ) )
	{
		m_hFont = SelectConsoleFont( dc, tall, firstFallback );
	}
	else
	{
		m_hFont = ::CreateFontA( tall, 0, 0, 0, weight, flags & FONTFLAG_ITALIC, flags & FONTFLAG_UNDERLINE,
			flags & FONTFLAG_STRIKEOUT, ( flags & FONTFLAG_SYMBOL ) ? SYMBOL_CHARSET : ANSI_CHARSET,
			OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, windowsFontName );
		if ( m_hFont && !::SelectObject( dc, m_hFont ) )
		{
			::DeleteObject( m_hFont );
			m_hFont = nullptr;
		}
	}
	auto font = Microsoft::WRL::Make<CDirectWriteFont>();
	TEXTMETRICW tm = {};
	bool ok = m_hFont && font && ::GetTextMetricsW( dc, &tm ) && font->Init( dc, tm, flags, firstFallback );
	::DeleteDC( dc );
	if ( !ok )
		return false;

	m_pDWrite = font.Detach();
	m_szName = windowsFontName;
	m_iTall = tall;
	m_iWeight = weight;
	m_iFlags = flags;
	m_bUnderlined = ( flags & FONTFLAG_UNDERLINE ) != 0;
	m_iDropShadowOffset = ( flags & FONTFLAG_DROPSHADOW ) != 0;
	m_iOutlineSize = ( flags & FONTFLAG_OUTLINE ) != 0;
	m_iBlur = blur;
	m_iScanLines = scanlines;
	m_bRotary = ( flags & FONTFLAG_ROTARY ) != 0;
	m_bAdditive = ( flags & FONTFLAG_ADDITIVE ) != 0;
	m_iHeight = tm.tmHeight + m_iDropShadowOffset + 2 * m_iOutlineSize;
	m_iMaxCharWidth = tm.tmMaxCharWidth;
	m_iAscent = tm.tmAscent;
	return true;
}

void CWin32Font::GetCharRGBA( wchar_t ch, int rgbaWide, int rgbaTall, unsigned char *rgba )
{
	if ( ch == L'\t' || rgbaWide <= 0 || rgbaTall <= 0 || !m_pDWrite->Analyze( ch ) )
		return;

	int a, b, c;
	GetCharABCWidths( ch, a, b, c );
	const int baseline = m_iAscent + m_iOutlineSize;
	RECT rect = { a, -baseline, a + rgbaWide, rgbaTall - baseline };
	const int pixels = rgbaWide * rgbaTall;
	// Use the caller's texture as scratch, then expand backwards without overwriting unread coverage.
	if ( FAILED( m_pDWrite->analysis->CreateAlphaTexture( DWRITE_TEXTURE_ALIASED_1x1, &rect, rgba, pixels ) ) )
		return;
	for ( int i = pixels - 1; i >= 0; --i )
	{
		unsigned char coverage = rgba[i];
		unsigned char *dst = rgba + 4 * i;
		dst[0] = dst[1] = dst[2] = coverage ? 255 : 0;
		dst[3] = coverage;
	}

	const DWRITE_FONT_METRICS &metrics = m_pDWrite->metrics;
	if ( m_bUnderlined )
		m_pDWrite->DrawRule( rgba, rgbaWide, rgbaTall, baseline, metrics.underlinePosition, metrics.underlineThickness );
	if ( m_iFlags & FONTFLAG_STRIKEOUT )
		m_pDWrite->DrawRule( rgba, rgbaWide, rgbaTall, baseline, metrics.strikethroughPosition,
			metrics.strikethroughThickness );

	// apply requested effects in specified order
	ApplyDropShadowToTexture( rgbaWide, rgbaTall, rgba, m_iDropShadowOffset );
	ApplyOutlineToTexture( rgbaWide, rgbaTall, rgba, m_iOutlineSize );
	ApplyGaussianBlurToTexture( rgbaWide, rgbaTall, rgba, m_iBlur );
	ApplyScanlineEffectToTexture( rgbaWide, rgbaTall, rgba, m_iScanLines );
	ApplyRotaryEffectToTexture( rgbaWide, rgbaTall, rgba, m_bRotary );
}

//-----------------------------------------------------------------------------
// Purpose: returns true if the font is equivalent to that specified
//-----------------------------------------------------------------------------
bool CWin32Font::IsEqualTo(const char *windowsFontName, int tall, int weight, int blur, int scanlines, int flags)
{
	if ( !stricmp(windowsFontName, m_szName.String() ) 
		&& m_iTall == tall
		&& m_iWeight == weight
		&& m_iBlur == blur
		&& m_iScanLines == scanlines
		&& m_iFlags == flags)
		return true;

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: returns true only if this font is valid for use
//-----------------------------------------------------------------------------
bool CWin32Font::IsValid()
{
	if ( m_szName.IsValid() && m_szName.String()[0] )
		return true;

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: set the font to be the one to currently draw with in the gdi
//-----------------------------------------------------------------------------
void CWin32Font::SetAsActiveFont(HDC hdc)
{
	Assert( IsValid() );
	::SelectObject( hdc, m_hFont );
}

//-----------------------------------------------------------------------------
// Purpose: gets the abc widths for a character
//-----------------------------------------------------------------------------
void CWin32Font::GetCharABCWidths(int ch, int &a, int &b, int &c)
{
	Assert( IsValid() );

	// look for it in the cache
	abc_cache_t finder = { (wchar_t)ch };

	unsigned short i = m_ExtendedABCWidthsCache.Find(finder);
	if (m_ExtendedABCWidthsCache.IsValidIndex(i))
	{
		a = m_ExtendedABCWidthsCache[i].abc.a;
		b = m_ExtendedABCWidthsCache[i].abc.b;
		c = m_ExtendedABCWidthsCache[i].abc.c;
		return;
	}

	// Use actual ink bounds (including overhangs) for the texture, but keep the integer
	// pen advance independent of hinting, outlines, shadows and blur padding.
	RECT ink;
	a = c = 0;
	b = m_iMaxCharWidth;
	if ( m_pDWrite->Analyze( finder.wch ) &&
		SUCCEEDED( m_pDWrite->analysis->GetAlphaTextureBounds( DWRITE_TEXTURE_ALIASED_1x1, &ink ) ) )
	{
		if ( m_bUnderlined )
		{
			// The underline spans the full advance, including spaces.
			b = m_pDWrite->advance;
		}
		else
		{
			const int padding = m_iBlur + m_iOutlineSize;
			a = ink.left - padding;
			b = ink.right - ink.left + 2 * padding + m_iDropShadowOffset;
			c = m_pDWrite->advance - a - b;
		}
	}
	finder.abc.a = a;
	finder.abc.b = b;
	finder.abc.c = c;
	m_ExtendedABCWidthsCache.Insert(finder);
}

//-----------------------------------------------------------------------------
// Purpose: returns the height of the font, in pixels
//-----------------------------------------------------------------------------
int CWin32Font::GetHeight()
{
	Assert( IsValid() );
	return m_iHeight;
}

//-----------------------------------------------------------------------------
// Purpose: returns the ascent of the font, in pixels (ascent=units above the base line)
//-----------------------------------------------------------------------------
int CWin32Font::GetAscent()
{
	Assert( IsValid() );
	return m_iAscent;
}

//-----------------------------------------------------------------------------
// Purpose: returns the maximum width of a character, in pixels
//-----------------------------------------------------------------------------
int CWin32Font::GetMaxCharWidth()
{
	Assert( IsValid() );
	return m_iMaxCharWidth;
}

//-----------------------------------------------------------------------------
// Purpose: returns the flags used to make this font, used by the dynamic resizing code
//-----------------------------------------------------------------------------
int CWin32Font::GetFlags()
{
	return m_iFlags;
}

//-----------------------------------------------------------------------------
// Purpose: Comparison function for abc widths storage
//-----------------------------------------------------------------------------
bool CWin32Font::ExtendedABCWidthsCacheLessFunc(const abc_cache_t &lhs, const abc_cache_t &rhs)
{
	return lhs.wch < rhs.wch;
}

//-----------------------------------------------------------------------------
// Purpose: Get the kerned size of a char, for win32 just pass thru for now
//-----------------------------------------------------------------------------
void CWin32Font::GetKernedCharWidth( wchar_t ch, wchar_t chBefore, wchar_t chAfter, float &wide, float &abcA, float &abcC )
{
	int a,b,c;
	GetCharABCWidths(ch, a, b, c );
	wide = ( a + b + c);
	abcA = a;
	abcC = c;
}


