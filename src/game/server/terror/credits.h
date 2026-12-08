// Credits.h
// Copyright 2006 Turtle Rock Studios, Inc.

#ifndef CREDITS_H
#define CREDITS_H

class CTerrorPlayer;

//--------------------------------------------------------------------------------------------------------
class CEnvCredits : public CPointEntity
{
public:
	DECLARE_CLASS( CEnvCredits, CPointEntity );
	DECLARE_DATADESC();

	virtual void Spawn( void );

	void InputStart( inputdata_t &inputdata );
	void CreditsThink( void );
	void ShowCreditLine( CTerrorPlayer *player );

private:
	CUtlVector< string_t > m_credits;
};


#endif // CREDITS_H
