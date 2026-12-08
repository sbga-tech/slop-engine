//--------------------------------------------------------------------------------------------------------
// Copyright 2007 Turtle Rock Studios, Inc.

#ifndef ROUNDED_CORNER_H
#define ROUNDED_CORNER_H

//--------------------------------------------------------------------------------------------------------
class RoundedCorner
{
public:
	enum QuadrantType
	{
		NORTH_EAST,
		SOUTH_EAST,
		SOUTH_WEST,
		NORTH_WEST,
		NUM_QUADRANTS
	};

	RoundedCorner( int radius, QuadrantType quadrant, int borderWidth );

	void DrawBackground( int x, int y, Color backgroundColor );
	void DrawBorder( int x, int y, Color borderColor );

	int GetBorderWidth( void ) const
	{
		return m_borderWidth;
	}

	int GetRadius( void ) const
	{
		return m_radius;
	}

	void SetRadius( int radius );

private:
	void InitTextures( void );
	void SetData( byte *backgroundImage, byte *borderImage );
	void SetPixel( int x, int y, byte *image, int alpha );
	byte *GetPixel( int x, int y, byte *image );

	int m_borderWidth;
	int m_radius;
	QuadrantType m_quadrant;

	int m_backgroundTextureID;
	int m_borderTextureID;
};

#endif // ROUNDED_CORNER_H

//--------------------------------------------------------------------------------------------------------
