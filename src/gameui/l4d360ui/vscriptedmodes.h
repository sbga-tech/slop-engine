//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_SCRIPTEDMODES_H__
#define __L4D360UI_SCRIPTEDMODES_H__

#include "l4d360ui.h"
#include "vgenericpanellist.h"
#include "vaddons.h"

namespace L4D360UI {

class ScriptedModeGenericPanelList;
class L4D360HybridButton;
class DropDownMenu;

class ScriptedModeListItem : public vgui::EditablePanel, IGenericPanelListItem
{
	DECLARE_CLASS_SIMPLE( ScriptedModeListItem, vgui::EditablePanel );

public:
	ScriptedModeListItem(vgui::Panel *parent, const char *panelName);

	void SetDisplayName( const wchar_t *pDisplayName );
	const wchar_t *GetDisplayName( void ) const;

	// Inherited from IGenericPanelListItem
	virtual bool IsLabel() { return false; }
	void OnMousePressed( vgui::MouseCode code );
	virtual void OnMessage(const KeyValues *params, vgui::VPANEL ifromPanel);
	virtual void Paint();

	void SetModeName( char const *szCampaignContext );
	char const *GetModeName() const;
	void SetNumMissions( const int numMissions );
	int GetNumMissions( void ) const;
	void SetModeInfoIndex( const int idx );
	int GetModeInfoIndex( void ) const ;

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

private:
	bool m_bCurrentlySelected;
	vgui::Label	*m_LblName;
	char m_szModeName[256];
	wchar_t m_wszDisplayName[256];
	vgui::HFont	m_hTextFont;
	int m_numMissions;
	int m_modeInfoIndex;
	Color m_fgColorDisabled;
};

class ScriptedModes : public CL4DFrame
{
	DECLARE_CLASS_SIMPLE( ScriptedModes, CL4DFrame );

public:
	ScriptedModes(vgui::Panel *parent, const char *panelName);
	~ScriptedModes();
	void Activate();
	void PaintBackground( void );
	void OnCommand(const char *command);
	virtual void OnMessage(const KeyValues *params, vgui::VPANEL ifromPanel);
	virtual void OnThink();
	virtual void SetDataSettings( KeyValues *pSettings ) {};

	void PreviewImageLoaded( const FileAsyncRequest_t &asyncRequest, int nNumReadBytes, FSAsyncStatus_t err );

protected:
	void ApplySchemeSettings(vgui::IScheme *pScheme);
	void Select();
	bool LoadAddonInfoFile( KeyValues *&pAddonInfo, const char *pcAddonDir, bool bIsVPK );
	void SetDetailsUIForSelectedAddon( void );
	void GetAddonImage( const char *pcAddonDir, const char *pcImageFilename, char *pcImagePath, int nImagePathSize, bool bIsVPK );

private:
	// Preview image loading	
	bool StartAsyncPreviewImageLoad( const char *lpszPreviewImageFilename );
	void LoadPreviewImageFromDisk( const char *lpszPreviewImageFilename );
	void AddonPreviewImageLoaded( const FileAsyncRequest_t &asyncRequest, int numReadBytes, FSAsyncStatus_t err );
	void DrawPreviewImage( void );
	void ClearPreviewImage( void );

	bool				m_bSquarePreviewImage;
	float				m_flTransitionStartTime;
	int					m_nPreviewImageId;
	int					m_nBrokenImageId;
	FSAsyncControl_t	m_hAsyncControl;
	vgui::ImagePanel	*m_pPreviewSpinner;

	void UpdateElements( void );

	struct ModeInfo
	{
		wchar_t szDisplayName[128];
		wchar_t szAuthor[120];
		wchar_t szDescription[1024];
		char	szModeName[64];
		char	szImageName[MAX_PATH];
		int		nPlayers;
		int		nMissions;
		int		nModeType;
		bool	bSingleChapter;

		// Clearly this makes any cross-definitions of this struct incompatible -- jdw
#if !defined( NO_STEAM )
		PublishedFileId_t	nWorkshopId;	// If non-zero, this is a Workshop addon
		uint64				nAuthorId;		// If non-zero, this is the author's Steam ID
#endif // NO_STEAM 
	};

	CUtlVector<ModeInfo> m_modeInfoList;

	const ModeInfo *GetCurrentlySelectedAddonInfo( void ) const;

	void			LoadModeInfo( KeyValues *pMode, ModeInfo &modeInfo );
	void			PopulateModeListPanel( void );

#if !defined( NO_STEAM )

	PublishedFileId_t	m_PendingPreviewImageID;
	bool StartAsyncWorkshopPreviewImageLoad( PublishedFileId_t unFileID );

	// New enumeration APIs
	void GetPersonaNameForSteamID( wchar_t *pDest, size_t nDestSize, uint64 unSteamID );	
#endif

	GenericPanelList* m_GplScriptedModes;

	DropDownMenu* m_drpFilterPlayers;
	DropDownMenu* m_drpFilterModeType;

	vgui::Label *m_lblNoModes;
	vgui::Label *m_lblAuthor;
	vgui::Label *m_lblDescription;
	vgui::Label *m_lblName;
	vgui::Label *m_lblPlayers;
	vgui::Label *m_lblMissions;
	vgui::ImagePanel *m_ImgAddonIcon;
	L4D360HybridButton *m_btnSelect;
};

};

#endif // __L4D360UI_SCRIPTEDMODES_H__
