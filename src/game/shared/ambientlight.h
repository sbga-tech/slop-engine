// AmbientLight.h
// Copyright (c) 2007 Turtle Rock Studios, Inc.

#ifndef AMBIENT_LIGHT_H
#define AMBIENT_LIGHT_H

#ifdef _WIN32
#pragma once
#endif

bool GetTerrainAmbientLightAtPoint( const Vector &pos, Vector *color, CBaseAnimating *entity = NULL );


#endif // AMBIENT_LIGHT_H
