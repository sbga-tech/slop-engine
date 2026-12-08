// SDK 2013 trace declarations, private copy for the vphysics shim: the CBaseTrace, csurface_t,
// Ray_t and CGameTrace the stock binary sees. Only the declarations are copied; the stock's own
// cmodel.h and gametrace.h drag in engine headers the shim does not want.

#ifndef STOCK_STOCK_TRACE_H
#define STOCK_STOCK_TRACE_H
#ifdef _WIN32
#pragma once
#endif

#include "mathlib/vector.h"
#include "mathlib/mathlib.h"

namespace stock
{

// trace.h
class CBaseTrace
{
public:

	// these members are aligned!!
	Vector			startpos;				// start position
	Vector			endpos;					// final position
	cplane_t		plane;					// surface normal at impact

	float			fraction;				// time completed, 1.0 = didn't hit anything

	int				contents;				// contents on other side of surface hit
	unsigned short	dispFlags;				// displacement flags for marking surfaces with data

	bool			allsolid;				// if true, plane is not valid
	bool			startsolid;				// if true, the initial point was in a solid area
};

// cmodel.h
struct csurface_t
{
	const char	*name;
	short		surfaceProps;
	unsigned short	flags;
};

struct Ray_t
{
	VectorAligned  m_Start;	// starting point, centered within the extents
	VectorAligned  m_Delta;	// direction + length of the ray
	VectorAligned  m_StartOffset;	// Add this to m_Start to get the actual ray start
	VectorAligned  m_Extents;	// Describes an axis aligned box extruded along a ray
	bool	m_IsRay;	// are the extents zero?
	bool	m_IsSwept;	// is delta != 0?
};

// gametrace.h
class CBaseEntity;

class CGameTrace : public CBaseTrace
{
public:
	float		fractionleftsolid;		// time we left a solid, only valid if we started in solid
	csurface_t	surface;				// surface hit (impact surface)

	int			hitgroup;				// 0 == generic, non-zero is specific body part
	short		physicsbone;			// physics bone hit by trace in studio

	CBaseEntity *m_pEnt;

	// NOTE: this member is overloaded.
	// If hEnt points at the world entity, then this is the static prop index.
	// Otherwise, this is the hitbox index.
	int			hitbox;					// box hit by trace in studio
};

typedef CGameTrace trace_t;

} // namespace stock

#endif // STOCK_STOCK_TRACE_H
