//========= Copyright c 1996-2009, Valve Corporation, All rights reserved. ============//


#ifndef PHYSCOLLIDEADAPTOR_HDR
#define PHYSCOLLIDEADAPTOR_HDR


struct Physics2VCollide_t;
class CPhysCollide;
class IPhysics2Actor;

class IPhysCollideDiscriminator
{
public:
	virtual const Physics2VCollide_t * GetPhysics2VCollide()const = 0;
	virtual IPhysics2Actor * GetActor() const = 0;
};


class CPhysCollideAdaptor: public IPhysCollideDiscriminator
{
protected:
	const Physics2VCollide_t * m_pCollide;
	IPhysics2Actor *m_pActor;
public:
	CPhysCollideAdaptor( Physics2VCollide_t * pCollide )
	{
		m_pCollide = pCollide;
		m_pActor = NULL;
	}
	CPhysCollideAdaptor( IPhysics2Actor * pActor )
	{
		m_pCollide = NULL;
		m_pActor = pActor;
	}
	const Physics2VCollide_t * GetPhysics2VCollide()const { return m_pCollide; }
	IPhysics2Actor * GetActor() const { return m_pActor; }
	
	const CPhysCollide * GetCollide() const { return ( const CPhysCollide* )this; }
};

#endif