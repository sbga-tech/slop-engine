// ClientWitch.h
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#ifndef CLIENT_WITCH_H
#define CLIENT_WITCH_H

#include "clientinfected.h"

//--------------------------------------------------------------------------------------------------------
/**
 * The client-side implementation of the NextBot
 */
class C_Witch : public C_Infected
{
public:
	DECLARE_CLASS( C_Witch, C_Infected );
	DECLARE_CLIENTCLASS();

	C_Witch();
	virtual ~C_Witch();

public:
	virtual CStudioHdr *OnNewModel( void );
	virtual bool ShouldCollide( int collisionGroup, int contentsMask ) const;
	virtual RagdollType GetRagdollType( void ) const;
	virtual bool Simulate( void );
	virtual const char *GetFootstepSound( const char *baseSound, bool rightFoot, float speed, bool jumping ) const;
	virtual float GetFootstepRunThreshold( void ) const { return 0.0f; }	// witch doesn't have walk footstep sounds

	float GetRageLevel( void ) const;				// return 0 (calm) to 1 (furious)

	virtual ZombieClassType GetClass( void ) const;	// what kind of infected is this @todo REMOVE THIS

	virtual bool ComputeStencilState( ShaderStencilState_t *pStencilState );
	virtual bool GetRenderData( void *pData, ModelDataCategory_t nCategory );
	virtual void GetGlowColor( float *r, float *g, float *b, float *a ) const;
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	bool IsRendered( void ) const;

	// Inherited from IClientRenderable
public:
	virtual IMaterial *GetShadowDrawMaterial() { return NULL; }

protected:
	virtual void UpdateBody( void );
	void SimulateELight( void );
	void RemoveELight( void );

private:
	C_Witch( const C_Witch & );				// not defined, not accessible

	int m_ragePoseParameter;				// pose parameter index
	float m_rage;							// pose parameter value from server;
	float m_smoothedRage;					// smoothed rage value (prevents pops)

	int m_wanderRagePoseParameter;
	float m_wanderRage;						// pose parameter value from server
	float m_smoothedWanderRage;

	dlight_t* m_pLight;						// Witch-attached elight for better visibility

	int m_renderFrame[ MAX_SPLITSCREEN_PLAYERS ];
};

inline float C_Witch::GetRageLevel( void ) const
{
	return m_rage;
}

inline ZombieClassType C_Witch::GetClass( void ) const
{
	return ZOMBIE_WITCH;
}

inline bool C_Witch::IsRendered( void ) const
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	const int slot = GET_ACTIVE_SPLITSCREEN_SLOT();
	return m_renderFrame[slot] == gpGlobals->framecount;
}

#endif // CLIENT_WITCH_H
