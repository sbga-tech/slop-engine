// Script access to entity fields by name ("NetProps"), as retail L4D2 exposes it: properties resolve through the
// entity's send table first and its datamap second, and are read and written in place.

#ifndef NETPROPMANAGER_H
#define NETPROPMANAGER_H
#ifdef _WIN32
#pragma once
#endif

#include "vscript/ivscript.h"

class CNetPropManager
{
public:
	int GetPropInt( HSCRIPT hEntity, const char *pszProp );
	float GetPropFloat( HSCRIPT hEntity, const char *pszProp );
	const char *GetPropString( HSCRIPT hEntity, const char *pszProp );
	Vector GetPropVector( HSCRIPT hEntity, const char *pszProp );
	HSCRIPT GetPropEntity( HSCRIPT hEntity, const char *pszProp );
	void SetPropInt( HSCRIPT hEntity, const char *pszProp, int nValue );
	void SetPropFloat( HSCRIPT hEntity, const char *pszProp, float flValue );
	void SetPropString( HSCRIPT hEntity, const char *pszProp, const char *pszValue );
	void SetPropVector( HSCRIPT hEntity, const char *pszProp, const Vector &vecValue );
	void SetPropEntity( HSCRIPT hEntity, const char *pszProp, HSCRIPT hValue );

	int GetPropIntArray( HSCRIPT hEntity, const char *pszProp, int nElement );
	float GetPropFloatArray( HSCRIPT hEntity, const char *pszProp, int nElement );
	const char *GetPropStringArray( HSCRIPT hEntity, const char *pszProp, int nElement );
	Vector GetPropVectorArray( HSCRIPT hEntity, const char *pszProp, int nElement );
	HSCRIPT GetPropEntityArray( HSCRIPT hEntity, const char *pszProp, int nElement );
	void SetPropIntArray( HSCRIPT hEntity, const char *pszProp, int nValue, int nElement );
	void SetPropFloatArray( HSCRIPT hEntity, const char *pszProp, float flValue, int nElement );
	void SetPropStringArray( HSCRIPT hEntity, const char *pszProp, const char *pszValue, int nElement );
	void SetPropVectorArray( HSCRIPT hEntity, const char *pszProp, const Vector &vecValue, int nElement );
	void SetPropEntityArray( HSCRIPT hEntity, const char *pszProp, HSCRIPT hValue, int nElement );

	bool HasProp( HSCRIPT hEntity, const char *pszProp );
	const char *GetPropType( HSCRIPT hEntity, const char *pszProp );
	int GetPropArraySize( HSCRIPT hEntity, const char *pszProp );
};

extern CNetPropManager g_NetPropManager;

#endif // NETPROPMANAGER_H
