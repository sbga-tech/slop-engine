//--------------------------------------------------------------------------------------------------------
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#if !defined( C_BASETOGGLE_H )
#define C_BASETOGGLE_H

#ifdef _WIN32
#pragma once
#endif

#include "c_baseentity.h"

//--------------------------------------------------------------------------------------------------------
class C_BaseToggle: public C_BaseEntity
{
public:
	DECLARE_CLASS( C_BaseToggle, C_BaseEntity );
	DECLARE_CLIENTCLASS();

	virtual void GetGroundVelocityToApply( Vector &vecGroundVel );
};


//--------------------------------------------------------------------------------------------------------
class C_BaseButton: public C_BaseToggle
{
public:
	DECLARE_CLASS( C_BaseButton, C_BaseToggle );
	DECLARE_CLIENTCLASS();

	C_BaseButton()
	{
	}

	virtual unsigned int PhysicsSolidMaskForEntity( void ) const
	{
		return BaseClass::PhysicsSolidMaskForEntity() | CONTENTS_IGNORE_GHOSTS;
	}

	virtual bool IsPotentiallyUsable( void );
	virtual int ObjectCaps( void );
	virtual C_BaseEntity *GetGlowEntity( void );

private:
	EHANDLE m_glowEntity;
	bool m_usable;
};

//--------------------------------------------------------------------------------------------------------
//
//	CScriptBaseButton - script_func_button
//
//--------------------------------------------------------------------------------------------------------
class C_ScriptBaseButton: public C_BaseButton
{
public:
	DECLARE_CLASS( C_ScriptBaseButton, C_BaseButton );
	DECLARE_CLIENTCLASS();
};


//--------------------------------------------------------------------------------------------------------
//
//	CButtonTimed - func_button_timed
//
//--------------------------------------------------------------------------------------------------------
class C_ButtonTimed: public C_BaseButton
{
public:
	DECLARE_CLASS( C_BaseButton, C_BaseButton );
	DECLARE_CLIENTCLASS();
	
	C_ButtonTimed();

	const char * GetUseString( void ) const
	{
		return m_sUseString;
	}

	const char * GetUseSubString( void ) const
	{
		return m_sUseSubString;
	}

private:
	char m_sUseString[64];
	char m_sUseSubString[64];
};



#endif // C_BASETOGGLE_H