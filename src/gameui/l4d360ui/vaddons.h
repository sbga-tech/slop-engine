//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __L4D360UI_ADDONS_H__
#define __L4D360UI_ADDONS_H__

#include "l4d360ui.h"
#include "vgenericpanellist.h"
#include "vgui_controls/cvartogglecheckbutton.h"
#include "gameui_util.h"
#include "filesystem.h"
#include "utldict.h"

namespace L4D360UI {

class AddonGenericPanelList;
class DropDownMenu;

class AddonListItem : public vgui::EditablePanel, IGenericPanelListItem
{
	DECLARE_CLASS_SIMPLE( AddonListItem, vgui::EditablePanel );

public:
	AddonListItem(vgui::Panel *parent, const char *panelName);

	void SetAddonName( const wchar_t *pcName );
	void SetAddonType( const wchar_t* pcType );
	void SetAddonEnabled( bool bEnabled );
	bool GetAddonEnabled( void ) const { return m_BtnEnabled->IsSelected(); }
	void SetAddonInConflict( bool bConflicting );
	bool GetAddonInConflict( void ) const { return m_bInConflict; }
	void SetAddonInfoIndex( const int idx );
	int GetAddonInfoIndex( void ) const;

	// Inherited from IGenericPanelListItem
	virtual bool IsLabel() { return false; }
	void OnMousePressed( vgui::MouseCode code );
	virtual void OnMessage(const KeyValues *params, vgui::VPANEL ifromPanel);
	virtual void Paint();

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

private:
	vgui::Label* m_LblName;
	vgui::Label* m_LblType;
	vgui::IBorder* m_DefaultBorder;
	vgui::IBorder* m_FocusBorder;
	vgui::CheckButton* m_BtnEnabled;
	bool m_bCurrentlySelected;
	bool m_bInConflict;
	vgui::HFont	m_hTextFont;
	bool m_bSendItemCheckedMessagesToParent;
	int m_addonInfoIndex;

	CPanelAnimationVarAliasType( float, m_flDetailsExtraHeight, "DetailsExtraHeight", "0", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_flDetailsRowHeight, "DetailsRowHeight", "0", "proportional_float" );
};

class Addons : public CL4DFrame, public IMatchEventsSink
{
	DECLARE_CLASS_SIMPLE( Addons, CL4DFrame );

public:
	Addons(vgui::Panel *parent, const char *panelName);
	~Addons();
	void Activate();
	void PaintBackground( void );
	void OnCommand(const char *command);
	KeyValues* GetAddonInfo( const char *pcAddonName );
	virtual void OnMessage(const KeyValues *params, vgui::VPANEL ifromPanel);
	virtual void OnEvent( KeyValues *pEvent );

	virtual void OnThink();

	static bool NeedsUpdate( void );

	void PreviewImageLoaded( const FileAsyncRequest_t &asyncRequest, int nNumReadBytes, FSAsyncStatus_t err );

#if !defined( NO_STEAM )
	MESSAGE_FUNC( AddOnLoadComplete, "AddOnLoadComplete" );
#endif // !NO_STEAM

protected:
	void ApplySchemeSettings(vgui::IScheme *pScheme);
	bool LoadAddonListFile( KeyValues *&pAddons );
	bool LoadAddonInfoFile( KeyValues *pAddonInfo, const char *pcAddonDir, bool bIsVPK );
	void SetDetailsUIForSelectedAddon( void );
	void GetAddonImage( const char *pcAddonDir, const char *pcImageFilename, char *pcImagePath, int nImagePathSize, bool bIsVPK );

private:
	void UpdateFooter( void );
	void ClearEnabledStates( void );
	void SaveEnabledStates( void );
	void RestoreEnabledStates( void );

#if !defined( NO_STEAM )
	void UpdateElements( void );
#endif // NO_STEAM

	GenericPanelList* m_GplAddons;
	vgui::Label *m_LblName;
	vgui::Label *m_LblNoAddons;
	vgui::Label *m_LblType;
	vgui::Label *m_LblAuthor;
	vgui::Label *m_LblDescription;
	vgui::ImagePanel *m_ImgAddonIcon;
	vgui::ImagePanel *m_ImgAddonIconOverlay;
	vgui::CvarToggleCheckButton<CGameUIConVarRef> *m_pDoNotAskForAssociation;

	vgui::EditablePanel *m_pSupportRequiredPanel;
	vgui::EditablePanel *m_pInstallingSupportPanel;

#if !defined( NO_STEAM )
	vgui::EditablePanel *m_pVisitWorkshopPanel;
	vgui::ImagePanel *m_pGlobalAddonSpinner;
#endif // NO_STEAM

	struct AddonInfo
	{
		char szDirectory[MAX_PATH];

		wchar_t szName[MAX_PATH];
		wchar_t szAuthor[120];
		wchar_t szDescription[1024];
		wchar_t szVersion[32];
		bool	bEnabled;
		wchar_t szTypes[256];
		char	szImageName[MAX_PATH];
		int		iTagBits;
		bool	bInConflict;
		bool	bCampaign;
		bool	bIsVPK;

// Clearly this makes any cross-definitions of this struct incompatible -- jdw
#if !defined( NO_STEAM )
		PublishedFileId_t	nWorkshopId;	// If non-zero, this is a Workshop addon
		uint64				nAuthorId;		// If non-zero, this is the author's Steam ID
#endif // NO_STEAM 
	};

	void BuildTagString( AddonInfo &info );

#if !defined( NO_STEAM )
	const AddonInfo *GetCurrentlySelectedAddonInfo( void ) const;
	bool			LoadWorkshopAddOn( const char *lpszAddonName, PublishedFileId_t nFileID, AddonInfo &info );
	void			BrowseWorkshop( void );
#endif // NO_STEAM

public:

	enum ConversionErrorType
	{
		CE_SUCCESS,
		CE_MEMORY_ERROR,
		CE_CANT_OPEN_SOURCE_FILE,
		CE_ERROR_PARSING_SOURCE,
		CE_SOURCE_FILE_FORMAT_NOT_SUPPORTED,
		CE_ERROR_WRITING_OUTPUT_FILE,
		CE_ERROR_LOADING_DLL,
		CE_SOURCE_FILE_SIZE_NOT_SUPPORTED
	};

	enum
	{
		TAG_BIT_NONE			= 0x0001,
		TAG_BIT_CAMPAIGNS		= 0x0002,
		TAG_BIT_MISCELLANEOUS	= 0x0004,
		TAG_BIT_SKINS			= 0x0008,
		TAG_BIT_WEAPONS			= 0x0010,
		TAG_BIT_MUTATIONS		= 0x0020,
		TAG_BIT_INFECTED		= 0x0040,
		TAG_BIT_SURVIVORS		= 0x0080,
		TAG_BIT_SOUNDS			= 0x0100,
		TAG_BIT_SCRIPTS			= 0x0200,
		TAG_BIT_UI				= 0x0400,
		TAG_BIT_ITEMS			= 0x0800,
		TAG_BIT_ALL				= 0xFFFF,
	};

private:
	static bool m_bDirty;
	bool		m_bWarnedOfCollision;
	bool		m_bAddonItemsPopulated;

	KeyValues *m_pAddonList;
	CUtlVector<Addons::AddonInfo> m_addonInfoList;

	void ValidateInstalledVPKs( bool bShowWarning );
	void PopulateAddonListPanel( void );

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
	DropDownMenu*		m_drpFilterTags;
	char				m_szFilterTag[32];

	CUtlDict< bool, int >	m_EnabledStates;

#if !defined( NO_STEAM )
	
	PublishedFileId_t	m_PendingPreviewImageID;
	bool StartAsyncWorkshopPreviewImageLoad( PublishedFileId_t unFileID );

	// New enumeration APIs
	// For knowing when a persona state has changed
	STEAM_CALLBACK_MANUAL( Addons, Steam_OnPersonaUpdated, PersonaStateChange_t, m_CallbackPersonaStateChanged );
	void GetPersonaNameForSteamID( wchar_t *pDest, size_t nDestSize, uint64 unSteamID );	
#endif

};

};

#endif // __L4D360UI_ACHIEVEMENTS_H__
