// AwardPool.h
// The factory for making AwardTemplates for players
// Author: Graham Smallwood, April 2006
// Copyright (c) Turtle Rock Studios, Inc.

#ifndef _AWARD_POOL_H_
#define _AWARD_POOL_H_

#ifdef _WIN32
#pragma once
#endif

#include "terrorshared.h"
#include "award.h"

//-----------------------------------------------------------------------------------------------------------
class CAwardPool
{
public:
	CAwardPool( void );
	~CAwardPool( void );
	void Reset( void );
	bool CreateTemplatesForPlayer( int userid, AwardTemplateList *storageList );
	void DeleteTemplatesForPlayer( int userid, AwardTemplateList *storageList );

private:
};

extern CAwardPool *TheAwardPool;

#endif