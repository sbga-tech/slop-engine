// ZombiePlayerBotClient.h
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef ZOMBIE_PLAYER_BOT_CLIENT_H
#define ZOMBIE_PLAYER_BOT_CLIENT_H

#include "clientterrorplayer.h"


//--------------------------------------------------------------------------------------------------------
/**
 * The client-side implementation of the Tank
 */
class C_Tank : public C_TerrorPlayer
{
public:
	DECLARE_CLASS( C_Tank, C_TerrorPlayer );
	DECLARE_NETWORKCLASS();
};

//--------------------------------------------------------------------------------------------------------
/**
 * The client-side implementation of the Boomer
 */
class C_Boomer : public C_TerrorPlayer
{
public:
	DECLARE_CLASS( C_Boomer, C_TerrorPlayer );
	DECLARE_NETWORKCLASS();
};

//--------------------------------------------------------------------------------------------------------
/**
 * The client-side implementation of the Smoker
 */
class C_Smoker : public C_TerrorPlayer
{
public:
	DECLARE_CLASS( C_Smoker, C_TerrorPlayer );
	DECLARE_NETWORKCLASS();
};

//--------------------------------------------------------------------------------------------------------
/**
 * The client-side implementation of the Hunter
 */
class C_Hunter : public C_TerrorPlayer
{
public:
	DECLARE_CLASS( C_Hunter, C_TerrorPlayer );
	DECLARE_NETWORKCLASS();
};

//--------------------------------------------------------------------------------------------------------
/**
* The client-side implementation of the Spitter
*/
class C_Spitter : public C_TerrorPlayer
{
public:
	DECLARE_CLASS( C_Spitter, C_TerrorPlayer );
	DECLARE_NETWORKCLASS();
};
//--------------------------------------------------------------------------------------------------------
/**
* The client-side implementation of the Charger
*/
class C_Charger : public C_TerrorPlayer
{
public:
	DECLARE_CLASS( C_Charger, C_TerrorPlayer );
	DECLARE_NETWORKCLASS();
};

//--------------------------------------------------------------------------------------------------------
/**
* The client-side implementation of the Jockey
*/
class C_Jockey : public C_TerrorPlayer
{
public:
	DECLARE_CLASS( C_Jockey, C_TerrorPlayer );
	DECLARE_NETWORKCLASS();
};


#endif // ZOMBIE_PLAYER_BOT_CLIENT_H
