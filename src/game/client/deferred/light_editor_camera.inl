// The editor owns a camera, never the player's view angles or move type. Only a local host can pause simulation.
#include "inetchannelinfo.h"
#include "in_buttons.h"
#include "toolframework/ienginetool.h"
#include "view_shared.h"
#include "ienginevgui.h"

namespace LightEditor
{
// Client thread. Reloading a draft must not reset the view or steal a pre-existing pause.
static Vector s_Eye;
static QAngle s_ViewAngles;
static double s_LastMove;
static bool s_PausedBeforeEntry;
static bool s_IgnoredEscape;

static ConVarRef &IgnoreEscape()
{
	static ConVarRef key( "ignore_ui_activate_key" );
	return key;
}
static IEngineTool *s_Tools;

static void PauseHost()
{
	// SetGamePaused calls the local server synchronously. Don't leave pausing enabled for other clients.
	static ConVarRef pausable( "sv_pausable" );
	const bool enabled = pausable.GetBool();
	if ( !enabled ) pausable.SetValue( 1 );
	s_Tools->SetGamePaused( true );
	if ( !enabled ) pausable.SetValue( 0 );
}

static bool BeginCamera()
{
	INetChannelInfo *channel = engine->GetNetChannelInfo();
	if ( !channel || !channel->IsLoopback() || engine->IsPlayingDemo() || engine->IsLevelMainMenuBackground() )
	{
		Warning( "Light editor requires a locally hosted map.\n" );
		return false;
	}
	CreateInterfaceFn factory = Sys_GetFactory( "engine" );
	s_Tools = static_cast<IEngineTool *>( factory( VENGINETOOL_INTERFACE_VERSION, nullptr ) );
	if ( !s_Tools )
	{
		Warning( "Light editor: engine pause interface unavailable.\n" );
		return false;
	}
	s_Eye = MainViewOrigin( 0 );
	s_ViewAngles = MainViewAngles( 0 );
	s_LastMove = Plat_FloatTime();
	s_PausedBeforeEntry = engine->IsPaused() && !enginevgui->IsGameUIVisible();
	s_IgnoredEscape = IgnoreEscape().GetBool();
	IgnoreEscape().SetValue( 1 );
	if ( !engine->IsPaused() ) PauseHost();
	return true;
}

static void EndCamera()
{
	IgnoreEscape().SetValue( s_IgnoredEscape ? 1 : 0 );
	if ( !s_PausedBeforeEntry && !enginevgui->IsGameUIVisible() ) s_Tools->SetGamePaused( false );
	s_Tools = nullptr;
}

void Look( float yaw, float pitch )
{
	s_ViewAngles.y = AngleNormalize( s_ViewAngles.y + yaw );
	s_ViewAngles.x = clamp( AngleNormalize( s_ViewAngles.x + pitch ), -89.9f, 89.9f );
	s_ViewAngles.z = 0;
}

void OverrideView( CViewSetup &camera, int buttons )
{
	const double now = Plat_FloatTime();
	const float dt = clamp( (float)( now - s_LastMove ), 0.0f, 0.1f );
	s_LastMove = now;
	if ( engine->IsActiveApp() && !engine->Con_IsVisible() && !enginevgui->IsGameUIVisible() )
	{
		if ( PanelVisible() ) buttons = CameraButtons();
		const int turn = !!( buttons & IN_LEFT ) - !!( buttons & IN_RIGHT );
		if ( turn ) Look( turn * dt * 100.0f, 0 );
		Vector forward, right;
		AngleVectors( s_ViewAngles, &forward, &right, nullptr );
		Vector motion = forward * ( !!( buttons & IN_FORWARD ) - !!( buttons & IN_BACK ) ) +
			right * ( !!( buttons & IN_MOVERIGHT ) - !!( buttons & IN_MOVELEFT ) );
		motion.z += !!( buttons & IN_JUMP ) - !!( buttons & IN_DUCK );
		if ( VectorNormalize( motion ) > 0 )
			s_Eye += motion * dt * ( buttons & ( IN_SPEED | IN_WALK ) ? 1200.0f : 320.0f );
	}
	camera.m_bOrtho = false;
	camera.origin = s_Eye;
	camera.angles = s_ViewAngles;
}
}

CON_COMMAND_F( light_editor_status, "Print editor camera, pause state and simulation tick", FCVAR_CHEAT )
{
	const Vector &eye = MainViewOrigin( 0 );
	const QAngle &angles = MainViewAngles( 0 );
	Msg( "Light editor: active=%d paused=%d tick=%d eye=%.2f %.2f %.2f angles=%.2f %.2f %.2f selected=%d panel=%d\n",
		LightEditor::Active(), engine->IsPaused(), engine->GetServerTick(), eye.x, eye.y, eye.z,
		angles.x, angles.y, angles.z, LightEditor::Selected(), LightEditor::PanelVisible() );
}
