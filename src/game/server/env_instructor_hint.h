//========= Copyright © 1996-2005, Valve LLC, All rights reserved. ============
//
//=============================================================================
#ifndef ENV_INSTRUCTOR_HINT_H
#define ENV_INSTRUCTOR_HINT_H
#pragma once

//-----------------------------------------------------------------------------
class CEnvInstructorHint : public CPointEntity
{
public:
	DECLARE_CLASS( CEnvInstructorHint, CPointEntity );
	DECLARE_DATADESC();

	CEnvInstructorHint();
	~CEnvInstructorHint();

private:
	virtual void Spawn( void );
	static bool EnvInstructorHintVisibilityMonitorCallback( CBaseEntity *pVisibleEntity, CBasePlayer *pViewingPlayer );

	void InputShowHint( inputdata_t &inputdata );
	void InputEndHint( inputdata_t &inputdata );

	string_t	m_iszName;
	string_t	m_iszReplace_Key;
	string_t	m_iszHintTargetEntity;
	int			m_iTimeout;
	int			m_iDisplayLimit;
	string_t	m_iszIcon_Onscreen;
	string_t	m_iszIcon_Offscreen;
	string_t	m_iszCaption;
	color32		m_Color;
	float		m_fIconOffset;
	float		m_fRange;
	uint8		m_iPulseOption;
	uint8		m_iAlphaOption;
	uint8		m_iShakeOption;
	bool		m_bStatic;
	bool		m_bNoOffscreen;
	bool		m_bForceCaption;
	int			m_iInstanceType;
	bool		m_bSuppressRest;
	string_t	m_iszBinding;
	bool		m_bAllowNoDrawTarget;
	bool		m_bAutoStart;
};

#endif // ENV_INSTRUCTOR_HINT_H
