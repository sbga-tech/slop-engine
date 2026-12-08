//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"

#include "roundedcorner.h"
#include <vgui_controls/controls.h>
#include <vgui/isurface.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


//--------------------------------------------------------------------------------------------------------
RoundedCorner::RoundedCorner( int radius, QuadrantType quadrant, int borderWidth )
{
	m_radius = radius;
	m_quadrant = quadrant;
	m_borderWidth = borderWidth;

	InitTextures();
}


//--------------------------------------------------------------------------------------------------------
void RoundedCorner::SetPixel( int x, int y, byte *image, int alpha )
{
	byte *pixel = GetPixel( x, y, image );

	pixel[0] = 255;
	pixel[1] = 255;
	pixel[2] = 255;
	pixel[3] = alpha;
}


//--------------------------------------------------------------------------------------------------------
byte *RoundedCorner::GetPixel( int x, int y, byte *image )
{
	Assert( x >= 0 && y >= 0 && x < m_radius && y < m_radius );

	int imageWidth = SmallestPowerOfTwoGreaterOrEqual( m_radius );
	int offsetX = 0;
	int offsetY = 0;
	switch ( m_quadrant )
	{
	case NORTH_EAST:
		offsetX = imageWidth - m_radius;
		break;
	case SOUTH_EAST:
		offsetX = imageWidth - m_radius;
		offsetY = imageWidth - m_radius;
		break;
	case SOUTH_WEST:
		offsetY = imageWidth - m_radius;
		break;
	}

	return image + ( (x+offsetX) + (y+offsetY) * imageWidth ) * 4;
}


//--------------------------------------------------------------------------------------------------------
void RoundedCorner::SetData( byte *backgroundImage, byte *borderImage )
{
	int centerX, centerY;
	int actualRadius = m_radius - 1;

	switch( m_quadrant )
	{
	case NORTH_EAST:
		centerX = 0;
		centerY = actualRadius;
		break;

	case SOUTH_EAST:
		centerX = 0;
		centerY = 0;
		break;

	case SOUTH_WEST:
		centerX = actualRadius;
		centerY = 0;
		break;

	case NORTH_WEST:
		centerX = actualRadius;
		centerY = actualRadius;
		break;

	default:
		Assert( false );
		return;
	}

	int innerRadius = actualRadius - m_borderWidth + 1;

	for ( int x=0; x<m_radius; ++x )
	{
		for ( int y=0; y<m_radius; ++y )
		{
			float pixelRadius = sqrtf( Square(x - centerX) + Square(y - centerY) );
			float borderAlpha = 0;
			float backgroundAlpha = 0;

			if ( pixelRadius > actualRadius )
			{
				borderAlpha = 1 - (pixelRadius - actualRadius);
				borderAlpha = clamp( borderAlpha, 0, 1 );
			}
			else if ( pixelRadius < innerRadius )
			{
				borderAlpha = 1 - (innerRadius - pixelRadius);
				borderAlpha = clamp( borderAlpha, 0, 1 );
				backgroundAlpha = 1 - borderAlpha;
			}
			else
			{
				borderAlpha = 1;
			}

			SetPixel( x, y, borderImage, (int)(255 * borderAlpha) );
			SetPixel( x, y, backgroundImage, (int)(255 * backgroundAlpha) );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void RoundedCorner::InitTextures( void )
{
	m_backgroundTextureID = vgui::surface()->CreateNewTextureID( true );
	m_borderTextureID = vgui::surface()->CreateNewTextureID( true );

	int imageWidth = SmallestPowerOfTwoGreaterOrEqual( m_radius );
	int imageSize = imageWidth * imageWidth * 4;
	byte *backgroundImage = (byte*)stackalloc( imageSize );
	byte *borderImage = (byte*)stackalloc( imageSize );

	// Clear out the images
	memset( backgroundImage, 0, imageSize );
	memset( borderImage, 0, imageSize );

	SetData( backgroundImage, borderImage );

	vgui::surface()->DrawSetTextureRGBA( m_backgroundTextureID, backgroundImage, imageWidth, imageWidth );
	vgui::surface()->DrawSetTextureRGBA( m_borderTextureID, borderImage, imageWidth, imageWidth );
}


//--------------------------------------------------------------------------------------------------------
void RoundedCorner::SetRadius( int radius )
{
	if ( m_radius == radius )
		return;

	m_radius = radius;
	InitTextures();
}

//--------------------------------------------------------------------------------------------------------
void RoundedCorner::DrawBackground( int x, int y, Color backgroundColor )
{
	int imageWidth = SmallestPowerOfTwoGreaterOrEqual( m_radius );
	vgui::surface()->DrawSetColor( backgroundColor );
	vgui::surface()->DrawSetTexture( m_backgroundTextureID );
	vgui::surface()->DrawTexturedRect( x, y, x + imageWidth, y + imageWidth );
}


//--------------------------------------------------------------------------------------------------------
void RoundedCorner::DrawBorder( int x, int y, Color borderColor )
{
	int imageWidth = SmallestPowerOfTwoGreaterOrEqual( m_radius );
	vgui::surface()->DrawSetColor( borderColor );
	vgui::surface()->DrawSetTexture( m_borderTextureID );
	vgui::surface()->DrawTexturedRect( x, y, x + imageWidth, y + imageWidth );
}


//--------------------------------------------------------------------------------------------------------
