//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef INFECTEDWOUNDRENDERDATA_H
#define INFECTEDWOUNDRENDERDATA_H
#if defined( COMPILER_MSVC )
#pragma once
#endif

#include "mathlib/vector.h"

struct InfectedWoundRenderData_t
{
	Vector m_ellipsoidCenter[2];
	Vector m_ellipsoidLookAt[2];
	Vector m_ellipsoidUp[2];
	Vector m_ellipsoidScale[2];
	Vector4D m_ellipsoidUvScaleBias[2];
	Vector2D m_ellipsoidUvBiasPreClamp[2];
	bool m_bEllipsoid2IsCleanCull;
};


#endif  // INFECTEDWOUNDRENDERDATA_H