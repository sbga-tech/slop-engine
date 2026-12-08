//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef AMBIENTMUSIC_H
#define AMBIENTMUSIC_H
#ifdef _WIN32
#pragma once
#endif


class CAmbientMusic : public CPointEntity
{
public:
	DECLARE_CLASS( CAmbientMusic, CPointEntity );

	virtual void Spawn( void );
	virtual void Precache( void );
	virtual void Activate( void );

	// Rules about which entities need to transmit along with me
	virtual void UpdateOnRemove( void );


	// Input handlers
	void InputPlaySound( inputdata_t &inputdata );
	void InputStopSound( inputdata_t &inputdata );
//	void InputFadeIn( inputdata_t &inputdata );
//	void InputFadeOut( inputdata_t &inputdata );

	DECLARE_DATADESC();
	string_t m_iszSound;			// Path/filename of WAV file to play.
};

#endif // AMBIENTMUSIC_H

