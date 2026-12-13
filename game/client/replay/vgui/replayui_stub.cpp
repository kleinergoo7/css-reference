//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: Non-TF stub for the replay VGUI browser/editor UI.
//
// The upstream replay/vgui/*.cpp files are coupled to TF/Dota econ and
// YouTube/GC headers (tf/vgui/tf_controls.h, econ/econ_controls.h,
// confirm_dialog.h, youtubeapi.h) that do not exist in the CS:S tree.
// Retail CS:S ships the replay engine surface (EngineReplay001 /
// EngineClientReplay001) without that TF editor UI, so for the
// REPLAY_ENABLED probe build this TU provides the NULL/no-op symbols
// the non-VGUI replay code references. Every caller null-checks the
// browser/performance-editor pointers. This file is empty unless
// REPLAY_ENABLED is defined, so mainline builds see only the
// usual cbase.h-only empty TU shape (same as the excluded files).

#include "cbase.h"

#if defined( REPLAY_ENABLED )

#include "replay/vgui/replaybrowsermainpanel.h"
#include "replay/vgui/replayconfirmquitdlg.h"
#include "replay/vgui/replayinputpanel.h"
#include "replay/vgui/replayrenderoverlay.h"
#include "replay/vgui/replaymessagepanel.h"
#include "replay/vgui/replayreminderpanel.h"
#include "iclientmode.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Replay duration cvars (definitions mirror replaymessagepanel.cpp)
//-----------------------------------------------------------------------------
ConVar replay_msgduration_startrecord( "replay_msgduration_startrecord", "6", FCVAR_DONTRECORD, "Duration for start record message.", true, 0.0f, true, 10.0f );
ConVar replay_msgduration_stoprecord( "replay_msgduration_stoprecord", "6", FCVAR_DONTRECORD, "Duration for stop record message.", true, 0.0f, true, 10.0f );
ConVar replay_msgduration_replaysavailable( "replay_msgduration_replaysavailable", "6", FCVAR_DONTRECORD, "Duration for replays available message.", true, 0.0f, true, 10.0f );
ConVar replay_msgduration_error( "replay_msgduration_error", "6", FCVAR_DONTRECORD, "Duration for replays available message.", true, 0.0f, true, 10.0f );
ConVar replay_msgduration_misc( "replay_msgduration_misc", "5", FCVAR_DONTRECORD, "Duration for misc replays messages (server errors and such).", true, 0.0f, true, 10.0f );
ConVar replay_msgduration_connectrecording( "replay_msgduration_connectrecording", "8", FCVAR_DONTRECORD, "Duration for the message that pops up when you connect to a server already recording replays.", true, 0.0f, true, 15.0f );

// Render-setting cvars (definitions mirror replayrenderoverlay.cpp /
// replaybrowserrenderdialog.cpp, whose TUs are excluded in this build)
ConVar replay_enablerenderpreview( "replay_enablerenderpreview", "1", FCVAR_CLIENTDLL | FCVAR_DONTRECORD | FCVAR_ARCHIVE, "Enable preview during replay render." );
ConVar replay_rendersetting_renderglow( "replay_rendersetting_renderglow", "0", FCVAR_CLIENTDLL | FCVAR_DONTRECORD | FCVAR_ARCHIVE, "Glow effect enabled/disabled.", true, 0.0f, true, 1.0f );

//-----------------------------------------------------------------------------
// Browser panel entry points (no browser UI in this build)
//-----------------------------------------------------------------------------
CReplayBrowserPanel *ReplayUI_GetBrowserPanel() { return NULL; }
void ReplayUI_ReloadBrowser( ReplayHandle_t, int ) {}
void ReplayUI_CloseReplayBrowser() {}
void CReplayBrowserPanel::OnSaveReplay( ReplayHandle_t ) {}
void CReplayBrowserPanel::OnDeleteReplay( ReplayHandle_t ) {}

//-----------------------------------------------------------------------------
// Confirm-quit / render overlay / input panel entry points
//-----------------------------------------------------------------------------
bool ReplayUI_ShowConfirmQuitDlg() { return false; }
void ReplayUI_OpenReplayRenderOverlay() {}
void ReplayUI_HideRenderOverlay() {}
void ShowReplayInputPanel( ReplayHandle_t ) {}

//-----------------------------------------------------------------------------
// Message dialog (constructed directly by ClientModeShared; stub panel)
//-----------------------------------------------------------------------------
CReplayMessageDlg::CReplayMessageDlg( const char *pText )
:	BaseClass( NULL, "ReplayMessageDlg" ),
	m_pDlg( NULL ),
	m_pMsgLabel( NULL ),
	m_pOKButton( NULL )
{
}
CReplayMessageDlg::~CReplayMessageDlg() {}
void CReplayMessageDlg::ApplySchemeSettings( IScheme *pScheme ) { BaseClass::ApplySchemeSettings( pScheme ); }
void CReplayMessageDlg::PerformLayout() { BaseClass::PerformLayout(); }
void CReplayMessageDlg::OnKeyCodeTyped( KeyCode nCode ) { BaseClass::OnKeyCodeTyped( nCode ); }
void CReplayMessageDlg::OnCommand( const char *pCommand ) { BaseClass::OnCommand( pCommand ); }
void CReplayMessageDlg::Close() {}

//-----------------------------------------------------------------------------
// Message panel (constructed directly by ClientModeShared; stub panel)
//-----------------------------------------------------------------------------
CReplayMessagePanel::CReplayMessagePanel( const char *pLocalizeName, float flDuration, bool bUrgent )
:	EditablePanel( g_pClientMode->GetViewport(), "ReplayMessagePanel" ),
	m_pMessageLabel( NULL ),
	m_pReplayLabel( NULL ),
	m_pIcon( NULL ),
	m_flShowStartTime( 0 ),
	m_flShowDuration( flDuration ),
	m_bUrgent( bUrgent )
{
}
CReplayMessagePanel::~CReplayMessagePanel() {}
void CReplayMessagePanel::Show() { SetVisible( true ); }
void CReplayMessagePanel::OnTick() {}
int CReplayMessagePanel::InstanceCount() { return 0; }
void CReplayMessagePanel::RemoveAll() {}
void CReplayMessagePanel::ApplySchemeSettings( IScheme *pScheme ) { BaseClass::ApplySchemeSettings( pScheme ); }
void CReplayMessagePanel::PerformLayout() { BaseClass::PerformLayout(); }

//-----------------------------------------------------------------------------
// Reminder HUD element (registered so GET_HUDELEMENT finds it)
//-----------------------------------------------------------------------------
DECLARE_HUDELEMENT( CReplayReminderPanel );

CReplayReminderPanel::CReplayReminderPanel( const char *pElementName )
:	EditablePanel( g_pClientMode->GetViewport(), "ReplayReminder" ),
	CHudElement( pElementName ),
	m_flShowTime( 0 ),
	m_bShouldDraw( false )
{
}
void CReplayReminderPanel::Hide() { SetVisible( false ); }
void CReplayReminderPanel::Show() { SetVisible( true ); }
bool CReplayReminderPanel::ShouldDraw() { return m_bShouldDraw; }
void CReplayReminderPanel::OnThink() {}
int CReplayReminderPanel::HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding ) { return 0; }
void CReplayReminderPanel::ApplySchemeSettings( IScheme *pScheme ) { BaseClass::ApplySchemeSettings( pScheme ); }
void CReplayReminderPanel::SetVisible( bool bState ) { EditablePanel::SetVisible( bState ); }
void CReplayReminderPanel::SetupText() {}

#endif // REPLAY_ENABLED
