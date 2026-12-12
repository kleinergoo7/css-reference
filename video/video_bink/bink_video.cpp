//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================

#include "bink_video.h"
#include "video_macros.h"

#include "filesystem.h"
#include "tier0/icommandline.h"
#include "tier1/strtools.h"
#include "tier1/utllinkedlist.h"
#include "tier1/KeyValues.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "materialsystem/itexture.h"
#include "vtf/vtf.h"
#include "pixelwriter.h"
#include "tier2/tier2.h"
#include "tier0/threadtools.h"
#include "platform.h"


#include "tier0/memdbgon.h"
#include "bink_material.h"

// ===========================================================================
// Singleton to expose Bink video subsystem
// ===========================================================================
static CBinkVideoSubSystem g_BinkSystem;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CBinkVideoSubSystem, IVideoSubSystem, VIDEO_SUBSYSTEM_INTERFACE_VERSION, g_BinkSystem );


// ===========================================================================
// List of file extensions and features supported by this subsystem
// ===========================================================================
VideoFileExtensionInfo_t s_BinkExtensions[] = 
{
	{ ".bik", VideoSystem::BINK,  VideoSystemFeature::PLAY_VIDEO_FILE_FULL_SCREEN | VideoSystemFeature::PLAY_VIDEO_FILE_IN_MATERIAL },
};

const int s_BinkExtensionCount = ARRAYSIZE( s_BinkExtensions );
const VideoSystemFeature_t	CBinkVideoSubSystem::DEFAULT_FEATURE_SET = VideoSystemFeature::PLAY_VIDEO_FILE_FULL_SCREEN | VideoSystemFeature::PLAY_VIDEO_FILE_IN_MATERIAL;

// ===========================================================================
// CBinkVideoSubSystem class
// ===========================================================================
CBinkVideoSubSystem::CBinkVideoSubSystem() :
	m_bBinkInitialized( false ),
	m_LastResult( VideoResult::SUCCESS ),
	m_CurrentStatus( VideoSystemStatus::NOT_INITIALIZED ),
	m_AvailableFeatures( CBinkVideoSubSystem::DEFAULT_FEATURE_SET ),
	m_pCommonServices( nullptr )
{

}

CBinkVideoSubSystem::~CBinkVideoSubSystem()
{
	ShutdownBink();		// Super redundant safety check
}

// ===========================================================================
// IAppSystem methods
// ===========================================================================
bool CBinkVideoSubSystem::Connect( CreateInterfaceFn factory )
{
	if ( !BaseClass::Connect( factory ) )
	{
		return false;
	}

	if ( g_pFullFileSystem == nullptr || materials == nullptr ) 
	{
		Msg( "Bink video subsystem failed to connect to missing a required system\n" );
		return false;
	}
	return true;
}

void CBinkVideoSubSystem::Disconnect()
{
	BaseClass::Disconnect();
}

void* CBinkVideoSubSystem::QueryInterface( const char *pInterfaceName )
{

	if ( IS_NOT_EMPTY( pInterfaceName ) )
	{
		if ( V_strncmp(	pInterfaceName, VIDEO_SUBSYSTEM_INTERFACE_VERSION, Q_strlen( VIDEO_SUBSYSTEM_INTERFACE_VERSION ) + 1) == STRINGS_MATCH )
		{
			return (IVideoSubSystem*) this;
		}
	}

	return nullptr;
}


InitReturnVal_t CBinkVideoSubSystem::Init()
{
	InitReturnVal_t nRetVal = BaseClass::Init();
	if ( nRetVal != INIT_OK )
	{
		return nRetVal;
	}

	return INIT_OK;

}

void CBinkVideoSubSystem::Shutdown()
{
	// Make sure we shut down Bink
	ShutdownBink();

	BaseClass::Shutdown();
}


// ===========================================================================
// IVideoSubSystem identification methods  
// ===========================================================================
VideoSystem_t CBinkVideoSubSystem::GetSystemID()
{
	return VideoSystem::BINK;
}


VideoSystemStatus_t CBinkVideoSubSystem::GetSystemStatus()
{
	return m_CurrentStatus;
}


VideoSystemFeature_t CBinkVideoSubSystem::GetSupportedFeatures()
{
	return m_AvailableFeatures;
}


const char* CBinkVideoSubSystem::GetVideoSystemName()
{
	return "BINK";
}


// ===========================================================================
// IVideoSubSystem setup and shutdown services
// ===========================================================================
bool CBinkVideoSubSystem::InitializeVideoSystem( IVideoCommonServices *pCommonServices )
{
	m_AvailableFeatures = DEFAULT_FEATURE_SET;			// Put here because of issue with static const int, binary OR and DEBUG builds

	AssertPtr( pCommonServices );
	m_pCommonServices = pCommonServices;

	return ( m_bBinkInitialized ) ? true : SetupBink();
}


bool CBinkVideoSubSystem::ShutdownVideoSystem()
{
	return (  m_bBinkInitialized ) ? ShutdownBink() : true;
}


VideoResult_t CBinkVideoSubSystem::VideoSoundDeviceCMD( VideoSoundDeviceOperation_t operation, void *pDevice, void *pData )
{
	switch ( operation ) 
	{
		case VideoSoundDeviceOperation::SET_DIRECT_SOUND_DEVICE:
		{
			return SetResult( VideoResult::OPERATION_NOT_SUPPORTED );
		}

		case VideoSoundDeviceOperation::SET_MILES_SOUND_DEVICE:
		case VideoSoundDeviceOperation::HOOK_X_AUDIO:
		{
			return SetResult( VideoResult::OPERATION_NOT_SUPPORTED );
		}

		default:
		{
			return SetResult( VideoResult::UNKNOWN_OPERATION );
		}
	}
}


// ===========================================================================
// IVideoSubSystem supported extensions & features
// ===========================================================================
int CBinkVideoSubSystem::GetSupportedFileExtensionCount()
{
	return s_BinkExtensionCount;
}

 
const char* CBinkVideoSubSystem::GetSupportedFileExtension( int num )
{
	return ( num < 0 || num >= s_BinkExtensionCount ) ? nullptr : s_BinkExtensions[num].m_FileExtension;
}

 
VideoSystemFeature_t CBinkVideoSubSystem::GetSupportedFileExtensionFeatures( int num )
{
	 return ( num < 0 || num >= s_BinkExtensionCount ) ? VideoSystemFeature::NO_FEATURES : s_BinkExtensions[num].m_VideoFeatures;
}


// ===========================================================================
// IVideoSubSystem Video Playback and Recording Services
// ===========================================================================
VideoResult_t CBinkVideoSubSystem::PlayVideoFileFullScreen( const char *filename, void *mainWindow, int windowWidth, int windowHeight, int desktopWidth, int desktopHeight, bool windowed, float forcedMinTime, VideoPlaybackFlags_t playbackFlags )
{
	// Unlike the QuickTime subsystem (which renders through a native GWorld
	// port), Bink has no native-window playback path here: we drive the
	// existing CBinkMaterial (procedural texture/material) machinery and
	// draw it as a fullscreen screen-space quad through the material
	// system, presenting with SwapBuffers() -- the same pattern the engine
	// uses for its loading/background screens (sys_getmodes.cpp).
	// mainWindow is therefore unused; desktop* are only a size fallback.
	(void)mainWindow;

	if ( !IS_NOT_EMPTY( filename ) )
	{
		return SetResult( VideoResult::BAD_INPUT_PARAMETERS );
	}
	if ( materials == nullptr || m_pCommonServices == nullptr )
	{
		return SetResult( VideoResult::SYSTEM_NOT_AVAILABLE );
	}
	if ( !m_bBinkInitialized )
	{
		SetupBink();
	}
	if ( m_CurrentStatus != VideoSystemStatus::OK )
	{
		return SetResult( VideoResult::SYSTEM_NOT_AVAILABLE );
	}

	const int displayWidth = ( windowWidth > 0 ) ? windowWidth : desktopWidth;
	const int displayHeight = ( windowHeight > 0 ) ? windowHeight : desktopHeight;
	if ( displayWidth <= 0 || displayHeight <= 0 )
	{
		return SetResult( VideoResult::BAD_INPUT_PARAMETERS );
	}

	const bool bLoopVideo = BITFLAGS_SET( playbackFlags, VideoPlaybackFlags::LOOP_VIDEO );

	// CBinkMaterial::Init() auto-starts playback unless DONT_AUTO_START_VIDEO
	// is set; fullscreen playback wants auto-start, so clear that one flag.
	const VideoPlaybackFlags_t materialFlags = playbackFlags & ~VideoPlaybackFlags::DONT_AUTO_START_VIDEO;

	IVideoMaterial *pVideoMaterial = CreateVideoMaterial( "video_fullscreen", filename, materialFlags );
	if ( pVideoMaterial == nullptr )
	{
		return GetLastResult();
	}
	pVideoMaterial->SetLooping( bLoopVideo );

	// Keyboard/message pumping + forcedMinTime handling (ESC/SPACE/RETURN
	// abort/pause per playbackFlags; forcedMinTime is honoured by the
	// common services when FORCE_MIN_PLAY_TIME is set, exactly as in the
	// QuickTime fullscreen path). On Linux this pumps the SDL launcher
	// message loop, which is where ESC-skip comes from.
	if ( SetResult( m_pCommonServices->InitFullScreenPlaybackInputHandler( playbackFlags, forcedMinTime, windowed ) ) != VideoResult::SUCCESS )
	{
		const VideoResult_t result = GetLastResult();
		DestroyVideoMaterial( pVideoMaterial );
		return result;
	}

	bool bPaused = false;
	bool bAbort = false;
	VideoResult_t result = VideoResult::SUCCESS;

	// Outer loop exists only so LOOP_VIDEO can be honoured by recreating
	// the material: CBinkMaterial itself stops for good at EOF.
	while ( !bAbort )
	{
		IMaterial *pMaterial = pVideoMaterial->GetMaterial();
		int videoWidth = 0, videoHeight = 0;
		pVideoMaterial->GetVideoImageSize( &videoWidth, &videoHeight );
		if ( pMaterial == nullptr || videoWidth <= 0 || videoHeight <= 0 )
		{
			result = VideoResult::VIDEO_ERROR_OCCURED;
			break;
		}

		// The procedural texture may be padded to a power of two; recover
		// its real dimensions from the texcoord range for the quad fixup.
		float flMaxU = 1.0f, flMaxV = 1.0f;
		pVideoMaterial->GetVideoTexCoordRange( &flMaxU, &flMaxV );
		int nTexWidth = ( flMaxU > 0.0f ) ? (int)( videoWidth / flMaxU + 0.5f ) : videoWidth;
		int nTexHeight = ( flMaxV > 0.0f ) ? (int)( videoHeight / flMaxV + 0.5f ) : videoHeight;
		if ( nTexWidth < videoWidth ) nTexWidth = videoWidth;
		if ( nTexHeight < videoHeight ) nTexHeight = videoHeight;

		// Destination rect: common-services sizing honours FILL_WINDOW /
		// LOCK_ASPECT_RATIO / CENTER_VIDEO_IN_WINDOW; fall back to filling
		// the display if it declines (e.g. implausibly small video).
		int nOutWidth = displayWidth, nOutHeight = displayHeight, nXOffset = 0, nYOffset = 0;
		if ( !m_pCommonServices->CalculateVideoDimensions( videoWidth, videoHeight, displayWidth, displayHeight, playbackFlags, &nOutWidth, &nOutHeight, &nXOffset, &nYOffset ) )
		{
			nOutWidth = displayWidth;
			nOutHeight = displayHeight;
			nXOffset = 0;
			nYOffset = 0;
		}

		while ( !bAbort && pVideoMaterial->IsVideoPlaying() && !pVideoMaterial->IsFinishedPlaying() )
		{
			bool bAbortEvent = false, bPauseEvent = false, bQuitEvent = false;
			if ( m_pCommonServices->ProcessFullScreenInput( bAbortEvent, bPauseEvent, bQuitEvent ) )
			{
				if ( bAbortEvent || bQuitEvent )
				{
					bAbort = true;
					break;
				}
				if ( bPauseEvent )
				{
					bPaused = !bPaused;
					pVideoMaterial->SetPaused( bPaused );
				}
			}

			if ( !bPaused && !pVideoMaterial->Update() )
			{
				break;	// EOF: Update() has stopped the material
			}

			{
				if ( getenv( "BINK_DEBUG" ) )
				{
					static int s_nDbg = 0;
					if ( s_nDbg == 0 && pMaterial )
					{
						bool bFound = false;
						IMaterialVar *pVar = pMaterial->FindVar( "$basetexture", &bFound, false );
						ITexture *pTex = ( bFound && pVar ) ? pVar->GetTextureValue() : nullptr;
						fprintf( stderr, "[BINK_DEBUG] basetexture found=%d %s -> %s (%dx%d fmt=%d)\n", (int)bFound,
							pVar ? pVar->GetName() : "(null)", pTex ? pTex->GetName() : "(null)",
							pTex ? pTex->GetActualWidth() : 0, pTex ? pTex->GetActualHeight() : 0,
							pTex ? (int)pTex->GetImageFormat() : -1 );
					}
					if ( ( s_nDbg++ % 48 ) == 0 )
						fprintf( stderr, "[BINK_DEBUG] draw mat=%s rect=%d,%d %dx%d tex=%dx%d disp=%dx%d\n",
							pMaterial ? pMaterial->GetName() : "(null)", nXOffset, nYOffset, nOutWidth, nOutHeight, nTexWidth, nTexHeight, displayWidth, displayHeight );
				}
				CMatRenderContextPtr pRenderContext( materials );
				pRenderContext->Viewport( 0, 0, displayWidth, displayHeight );
				pRenderContext->DepthRange( 0, 1 );
				// Tone mapping scale defaults to 0 before the gamemode is set up;
				// without this the frame is multiplied to black (same reason
				// DrawStartupGraphic sets it explicitly).
				pRenderContext->SetToneMappingScaleLinear( Vector( 1, 1, 1 ) );
				pRenderContext->ClearColor3ub( 0, 0, 0 );
				pRenderContext->ClearBuffers( true, true, true );
				pRenderContext->DrawScreenSpaceRectangle( pMaterial,
					nXOffset, nYOffset, nOutWidth, nOutHeight,
					0.0f, 0.0f, (float)( videoWidth - 1 ), (float)( videoHeight - 1 ),
					nTexWidth, nTexHeight );
				pRenderContext->Flush( true );
				materials->SwapBuffers();
			}

			ThreadSleep( bPaused ? 5 : 1 );
		}

		if ( bAbort || !bLoopVideo )
		{
			break;
		}

		// Loop: destroy and recreate the material and play it again.
		DestroyVideoMaterial( pVideoMaterial );
		pVideoMaterial = CreateVideoMaterial( "video_fullscreen", filename, materialFlags );
		if ( pVideoMaterial == nullptr )
		{
			result = GetLastResult();
			break;
		}
		pVideoMaterial->SetLooping( bLoopVideo );
		bPaused = false;
	}

	m_pCommonServices->TerminateFullScreenPlaybackInputHandler();
	if ( pVideoMaterial != nullptr )
	{
		DestroyVideoMaterial( pVideoMaterial );
	}

	return SetResult( result );
}


// ===========================================================================
// IVideoSubSystem Video Material Services
//   note that the filename is absolute and has already resolved any paths
// ===========================================================================
IVideoMaterial* CBinkVideoSubSystem::CreateVideoMaterial( const char *pMaterialName, const char *pVideoFileName, VideoPlaybackFlags_t flags )
{
	SetResult( VideoResult::BAD_INPUT_PARAMETERS );
	AssertExitN( m_CurrentStatus == VideoSystemStatus::OK && IS_NOT_EMPTY( pMaterialName ) || IS_NOT_EMPTY( pVideoFileName ) );

	CBinkMaterial *pVideoMaterial = new CBinkMaterial();
	if ( pVideoMaterial == nullptr || pVideoMaterial->Init( pMaterialName, pVideoFileName, flags ) == false )
	{
		SAFE_DELETE( pVideoMaterial );
		SetResult( VideoResult::VIDEO_ERROR_OCCURED );
		return nullptr;
	}

	IVideoMaterial	*pInterface = (IVideoMaterial*) pVideoMaterial;
	m_MaterialList.AddToTail( pInterface );

	SetResult( VideoResult::SUCCESS );
	return pInterface;
}


VideoResult_t CBinkVideoSubSystem::DestroyVideoMaterial( IVideoMaterial *pVideoMaterial )
{
	AssertExitV( m_CurrentStatus == VideoSystemStatus::OK, SetResult( VideoResult::SYSTEM_NOT_AVAILABLE ) );
	AssertPtrExitV( pVideoMaterial, SetResult( VideoResult::BAD_INPUT_PARAMETERS ) );

	if ( m_MaterialList.Find( pVideoMaterial ) != -1 )
	{
		CBinkMaterial *pObject = (CBinkMaterial*) pVideoMaterial;
		pObject->Shutdown();
		delete pObject;

		m_MaterialList.FindAndFastRemove( pVideoMaterial );

		return SetResult( VideoResult::SUCCESS );
	}

	return SetResult (VideoResult::MATERIAL_NOT_FOUND );
}


// ===========================================================================
// IVideoSubSystem Video Recorder Services
// ===========================================================================
IVideoRecorder* CBinkVideoSubSystem::CreateVideoRecorder()
{
	SetResult( VideoResult::FEATURE_NOT_AVAILABLE );
	return nullptr;
}


VideoResult_t CBinkVideoSubSystem::DestroyVideoRecorder( IVideoRecorder *pRecorder )
{
	return SetResult( VideoResult::FEATURE_NOT_AVAILABLE );
}

VideoResult_t CBinkVideoSubSystem::CheckCodecAvailability( VideoEncodeCodec_t codec )
{
	AssertExitV( m_CurrentStatus == VideoSystemStatus::OK, SetResult( VideoResult::SYSTEM_NOT_AVAILABLE ) );
	AssertExitV( codec >= VideoEncodeCodec::DEFAULT_CODEC && codec < VideoEncodeCodec::CODEC_COUNT, SetResult( VideoResult::BAD_INPUT_PARAMETERS ) );

	return SetResult( VideoResult::FEATURE_NOT_AVAILABLE );
}


// ===========================================================================
// Status support
// ===========================================================================
VideoResult_t CBinkVideoSubSystem::GetLastResult()
{
	return m_LastResult;
}


VideoResult_t CBinkVideoSubSystem::SetResult( VideoResult_t status )
{
	m_LastResult = status;
	return status;
}


// ===========================================================================
// Bink Initialization & Shutdown
// ===========================================================================
bool CBinkVideoSubSystem::SetupBink()
{
	SetResult( VideoResult::INITIALIZATION_ERROR_OCCURED);
	AssertExitF( m_bBinkInitialized == false );

	// This is set early to indicate we have already been through here, even if we error out for some reason
	m_bBinkInitialized = true;
	m_CurrentStatus = VideoSystemStatus::OK;
	m_AvailableFeatures = DEFAULT_FEATURE_SET;
	// $$INIT CODE HERE$$


	// Note that we are now open for business....	
	m_bBinkInitialized = true;
	SetResult( VideoResult::SUCCESS );

	return true;
}


bool CBinkVideoSubSystem::ShutdownBink()
{
	if ( m_bBinkInitialized && m_CurrentStatus == VideoSystemStatus::OK )
	{

	}

	m_bBinkInitialized = false;
	m_CurrentStatus = VideoSystemStatus::NOT_INITIALIZED;
	m_AvailableFeatures = VideoSystemFeature::NO_FEATURES;
	SetResult( VideoResult::SUCCESS );

	return true;
}

