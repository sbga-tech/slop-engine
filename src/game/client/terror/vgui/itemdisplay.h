//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: Represent survivor item inventory as characters in a symbol font
//
//=============================================================================

#ifndef ITEM_DISPLAY_H
#define ITEM_DISPLAY_H
#ifdef _WIN32
#pragma once
#endif

//-----------------------------------------------------------------------------
class CItemDisplay
{
public:
	const wchar_t *GetItemString( bool bHasFirstAid, bool bHasPainPills, bool bHasPipebomb, bool bHasMolotov );

private:
	wchar_t m_unicodeItemString[16];
};

#endif // ITEM_DISPLAY_H
