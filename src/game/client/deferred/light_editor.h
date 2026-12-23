#pragma once

#include "map_light.h"
#include "tier1/utlvector.h"
#include "tier1/strtools.h"
#include "tier1/interface.h"

class KeyValues;

class CViewSetup;

namespace LightEditor
{
	bool Active();
	void DrawSceneMarkers( const CViewSetup &view );
	void UpdateBake();
	bool ReloadLighting( CreateInterfaceFn serverFactory, uint32 draftCRC, char *error, int bytes );
	bool Create( const char *classname );
	void OverrideView( CViewSetup &camera, int buttons );
	void Look( float yaw, float pitch );
	int CameraButtons();
	bool RuntimeSource( int id, float &radius, bool &sun );
	bool HasDisabledBeams();
	bool BeamDisabled( const char *classname, int hammerId, const Vector &origin, const Vector &axis );
	bool Visible( const EditorLight_t &light );
	const CUtlVector<EditorLight_t> &Lights();
	int Selected();
	bool Select( int id );
	bool Apply( const EditorLight_t &light );
	bool Save();
	bool Reload();
	void Close();
	bool Dirty();
	bool Pick();
	void RequestPanelClose();
	bool CommitPanelEdits();
	bool MoveToAim();
	bool ReadEntities( CUtlVector<char> &entities );
	bool PanelVisible();
	void ShowPanel( bool show );
	void RefreshPanel();

	// Map admission owns the baked copy. Drafts are consulted only by the editor.
	void SetBakedOverrides( KeyValues *overrides, const char *entities );
}
