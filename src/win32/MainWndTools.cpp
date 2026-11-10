#include "stdafx.h"
#include <cassert>
#include "resource.h"
#include "MainWnd.h"
#include "AVIWrite.h"
#include "MFVideoWriter.h"
#include "Reg.h"
#include "VideoEncoders.h"
#include "WavWriter.h"
#include "WinResUtil.h"
#include "WinMiscUtil.h"
#include "VBA.h"
#include "Dialogs/Disassemble.h"
#include "Dialogs/AccelEditor.h"
#include "Dialogs/FileDlg.h"
#include "Dialogs/GBDisassemble.h"
#include "Dialogs/GBMapView.h"
#include "Dialogs/GBMemoryViewerDlg.h"
#include "Dialogs/GBOamView.h"
#include "Dialogs/GBPaletteView.h"
#include "Dialogs/GBTileView.h"
#include "Dialogs/GDBConnection.h"
#include "Dialogs/GraphicalInput.h"
#include "Dialogs/IOViewer.h"
#include "Dialogs/MapView.h"
#include "Dialogs/MemoryViewerDlg.h"
#include "Dialogs/MovieOpen.h"
#include "Dialogs/MovieCreate.h"
#include "Dialogs/OamView.h"
#include "Dialogs/PaletteView.h"
#include "Dialogs/RecordSettings.h"
#include "Dialogs/TileView.h"
#include "Dialogs/VbmEditor.h"

#include "../gba/GBA.h"
#include "../gba/GBAGlobals.h"
#include "../gb/GB.h"
#include "../common/SystemGlobals.h"
#include "../common/OsdOverlay.h"

extern int32 soundQuality;

extern bool debugger;
extern SOCKET	remoteSocket;

extern void remoteCleanUp();
extern void remoteSetSockets(SOCKET, SOCKET);
extern void toolsLogging();

void MainWnd::OnToolsDisassemble()
{
	if (systemCartridgeType == IMAGE_GBA)
	{
		Disassemble *dlg = new Disassemble();
		dlg->Create(IDD_DISASSEMBLE, this);
		dlg->ShowWindow(SW_SHOW);
	}
	else
	{
		GBDisassemble *dlg = new GBDisassemble();
		dlg->Create(IDD_GB_DISASSEMBLE, this);
		dlg->ShowWindow(SW_SHOW);
	}
}

void MainWnd::OnUpdateToolsDisassemble(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption));
}

void MainWnd::OnToolsLogging()
{
	toolsLogging();
}

void MainWnd::OnUpdateToolsLogging(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption));
}

void MainWnd::OnToolsIoviewer()
{
	IOViewer *dlg = new IOViewer;
	dlg->Create(IDD_IO_VIEWER, this);
	dlg->ShowWindow(SW_SHOW);
}

void MainWnd::OnUpdateToolsIoviewer(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption) && systemCartridgeType == IMAGE_GBA);
}

void MainWnd::OnToolsMapview()
{
	if (systemCartridgeType == IMAGE_GBA)
	{
		MapView *dlg = new MapView;
		dlg->Create(IDD_MAP_VIEW, this);
		dlg->ShowWindow(SW_SHOW);
	}
	else
	{
		GBMapView *dlg = new GBMapView;
		dlg->Create(IDD_GB_MAP_VIEW, this);
		dlg->ShowWindow(SW_SHOW);
	}
}

void MainWnd::OnUpdateToolsMapview(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption));
}

void MainWnd::OnToolsMemoryviewer()
{
	if (systemCartridgeType == IMAGE_GBA)
	{
		MemoryViewerDlg *dlg = new MemoryViewerDlg;
		dlg->Create(IDD_MEM_VIEWER, this);
		dlg->ShowWindow(SW_SHOW);
	}
	else
	{
		GBMemoryViewerDlg *dlg = new GBMemoryViewerDlg;
		dlg->Create(IDD_MEM_VIEWER, this);
		dlg->ShowWindow(SW_SHOW);
	}
}

void MainWnd::OnUpdateToolsMemoryviewer(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption));
}

void MainWnd::OnToolsOamviewer()
{
	if (systemCartridgeType == IMAGE_GBA)
	{
		OamView *dlg = new OamView;
		dlg->Create(IDD_OAM_VIEW, this);
		dlg->ShowWindow(SW_SHOW);
	}
	else
	{
		GBOamView *dlg = new GBOamView;
		dlg->Create(IDD_GB_OAM_VIEW, this);
		dlg->ShowWindow(SW_SHOW);
	}
}

void MainWnd::OnUpdateToolsOamviewer(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption));
}

void MainWnd::OnToolsPaletteview()
{
	if (systemCartridgeType == IMAGE_GBA)
	{
		PaletteView *dlg = new PaletteView;
		dlg->Create(IDD_PALETTE_VIEW, this);
		dlg->ShowWindow(SW_SHOW);
	}
	else
	{
		GBPaletteView *dlg = new GBPaletteView;
		dlg->Create(IDD_GB_PALETTE_VIEW, this);
		dlg->ShowWindow(SW_SHOW);
	}
}

void MainWnd::OnUpdateToolsPaletteview(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption));
}

void MainWnd::OnToolsTileviewer()
{
	if (systemCartridgeType == IMAGE_GBA)
	{
		TileView *dlg = new TileView;
		dlg->Create(IDD_TILE_VIEWER, this);
		dlg->ShowWindow(SW_SHOW);
	}
	else
	{
		GBTileView *dlg = new GBTileView;
		dlg->Create(IDD_GB_TILE_VIEWER, this);
		dlg->ShowWindow(SW_SHOW);
	}
}

void MainWnd::OnUpdateToolsTileviewer(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption));
}

void MainWnd::OnDebugNextframe()
{
	systemSetPause(false);
	theApp.winPauseNextFrame = true;
}

void MainWnd::OnUpdateDebugNextframe(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(emulating);
}

void MainWnd::OnDebugNextframeAccountForLag()
{
	theApp.nextframeAccountForLag = !theApp.nextframeAccountForLag;
}

void MainWnd::OnUpdateDebugNextframeAccountForLag(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(theApp.nextframeAccountForLag);
}

void MainWnd::OnDebugFramesearch()
{
	extern SMovie Movie;
	if (!theApp.frameSearching)
	{
		// starting a new search
		theApp.frameSearching		= true;
		theApp.frameSearchStart		= (Movie.state == MOVIE_STATE_NONE) ? systemCounters.frameCount : Movie.currentFrame;
		theApp.frameSearchLength	= 0;
		theApp.frameSearchLoadValid = false;
		theApp.emulator.emuWriteMemState(&theApp.frameSearchMemory[REWIND_SIZE * 0], REWIND_SIZE); // 0 is start state, 1 is
		                                                                                           // intermediate state (for
		                                                                                           // speedup when going
		                                                                                           // forward),
		                                                                                           // 2 is end state
		theApp.emulator.emuWriteMemState(&theApp.frameSearchMemory[REWIND_SIZE * 1], REWIND_SIZE);
	}
	else
	{
		// advance forward 1 step in the search
		theApp.frameSearchLength++;

		// try it
		theApp.emulator.emuReadMemState(&theApp.frameSearchMemory[REWIND_SIZE * 1], REWIND_SIZE);
	}

	char str [32];
	sprintf(str, "%d frame search", theApp.frameSearchLength);
	systemScreenMessage(str, 0);

	theApp.frameSearchSkipping = true;

	// make sure the display updates at least 1 frame to show the new message
	theApp.frameSearchFirstStep = true;

	if (theApp.paused)
		theApp.paused = false;
}

void MainWnd::OnUpdateDebugFramesearch(CCmdUI *pCmdUI)
{
	extern SMovie Movie;
	pCmdUI->Enable(emulating && Movie.state != MOVIE_STATE_PLAY);
	pCmdUI->SetCheck(theApp.frameSearching);
}

void MainWnd::OnDebugFramesearchPrev()
{
	if (theApp.frameSearching)
	{
		if (theApp.frameSearchLength > 0)
		{
			// rewind 1 step in the search
			theApp.frameSearchLength--;
		}

		// try it
		theApp.emulator.emuReadMemState(&theApp.frameSearchMemory[REWIND_SIZE * 0], REWIND_SIZE);

		char str[32];
		sprintf(str, "%d frame search", theApp.frameSearchLength);
		systemScreenMessage(str, 0);

		theApp.frameSearchSkipping = true;

		// make sure the display updates at least 1 frame to show the new message
		theApp.frameSearchFirstStep = true;

		if (theApp.paused)
			theApp.paused = false;
	}
}

void MainWnd::OnUpdateDebugFramesearchPrev(CCmdUI *pCmdUI)
{
	extern SMovie Movie;
	pCmdUI->Enable(emulating && theApp.frameSearching && Movie.state != MOVIE_STATE_PLAY);
}

void MainWnd::OnDebugFramesearchLoad()
{
	if (theApp.frameSearchLoadValid)
	{
		theApp.emulator.emuReadMemState(&theApp.frameSearchMemory[REWIND_SIZE * 2], REWIND_SIZE);
		theApp.paused = true;

		if (theApp.frameSearching)
			systemScreenMessage("end frame search", 0);
		else
			systemScreenMessage("restore search end", 0);
	}
	theApp.frameSearching	   = false;
	theApp.frameSearchSkipping = false;
}

void MainWnd::OnUpdateDebugFramesearchLoad(CCmdUI *pCmdUI)
{
	extern SMovie Movie;
	pCmdUI->Enable(emulating && Movie.state != MOVIE_STATE_PLAY);
}

void MainWnd::OnToolsFrameCounter()
{
	theApp.frameCounter = !theApp.frameCounter;
	extern void VBAUpdateFrameCountDisplay(); VBAUpdateFrameCountDisplay();
}

void MainWnd::OnUpdateToolsFrameCounter(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(theApp.frameCounter);
}

void MainWnd::OnToolsLagCounter()
{
	theApp.lagCounter = !theApp.lagCounter;
	extern void VBAUpdateFrameCountDisplay(); VBAUpdateFrameCountDisplay();
}

void MainWnd::OnUpdateToolsLagCounter(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(theApp.lagCounter);
}

void MainWnd::OnToolsExtraCounter()
{
	theApp.extraCounter = !theApp.extraCounter;
	extern void VBAUpdateFrameCountDisplay(); VBAUpdateFrameCountDisplay();
}

void MainWnd::OnUpdateToolsExtraCounter(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(theApp.extraCounter);
}

void MainWnd::OnToolsExtraCounterReset()
{
	systemCounters.extraCount = systemCounters.frameCount;
}

void MainWnd::OnToolsInputDisplay()
{
	theApp.inputDisplay = !theApp.inputDisplay;
	systemScreenMessage(theApp.inputDisplay ? "Input Display On" : "Input Display Off");
	extern void VBAUpdateButtonPressDisplay(); VBAUpdateButtonPressDisplay();
}

void MainWnd::OnUpdateToolsInputDisplay(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(theApp.inputDisplay);
}

void MainWnd::OnToolsNextInputDisplay()
{
	theApp.nextInputDisplay = !theApp.nextInputDisplay;
	systemScreenMessage(theApp.nextInputDisplay ? "Incoming Input Display On" : "Incoming Input Display Off");
	extern void VBAUpdateButtonPressDisplay(); VBAUpdateButtonPressDisplay();
}

void MainWnd::OnUpdateToolsNextInputDisplay(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(theApp.nextInputDisplay);
}

// The pad drawing lives in the emulator's own frame, so nothing has to be
// re-laid out here: the next frame picks the change up.  The two text displays
// above are independent of it and can be on at the same time.
void MainWnd::OnToolsGraphicalInput()
{
	osdGraphicalInput = !osdGraphicalInput;
	systemScreenMessage(osdGraphicalInput ? "Graphical Input On" : "Graphical Input Off");
}

void MainWnd::OnUpdateToolsGraphicalInput(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(osdGraphicalInput);
}

// Where the pad sits and how it is drawn.  Like the toggle above, the settings
// land in the drawing itself, so the frame after OK already shows them; the
// dialog never has to tell a backend anything.
void MainWnd::OnToolsGraphicalInputSettings()
{
	CGraphicalInputDlg dialog(this);
	dialog.DoModal();
}

void MainWnd::OnToolsDebugGdb()
{
	GDBPortDlg dlg;

	if (dlg.DoModal())
	{
		GDBWaitingDlg wait(dlg.getSocket(), dlg.getPort());
		if (wait.DoModal())
		{
			remoteSetSockets(wait.getListenSocket(), wait.getSocket());
			debugger  = true;
			emulating = 1;
			systemCartridgeType = IMAGE_GBA;
			theApp.gameFilename = "\\gnu_stub";
			rom					= (u8 *)malloc(0x2000000 + 4);
			workRAM				= (u8 *)calloc(1, 0x40000 + 4);
			bios				= (u8 *)calloc(1, 0x4000 + 4);
			internalRAM			= (u8 *)calloc(1, 0x8000 + 4);
			paletteRAM			= (u8 *)calloc(1, 0x400 + 4);
			vram				= (u8 *)calloc(1, 0x20000 + 4);
			oam					= (u8 *)calloc(1, 0x400 + 4);
			pix					= (u8 *)PIX_CALLOC(4 * 241 * 162);
			ioMem				= (u8 *)calloc(1, 0x400 + 4);

			theApp.emulator = GBASystem;

			CPUInit();
			systemLoadBIOS(winAnsiFromWide(theApp.biosFileName), theApp.useBiosFile ? true : false);
			CPUReset();
		}
	}
}

void MainWnd::OnUpdateToolsDebugGdb(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption) && remoteSocket == -1);
}

void MainWnd::OnToolsDebugLoadandwait()
{
	if (winFileOpenSelect(0))
	{
		if (winFileRun())
		{
			if (systemCartridgeType != IMAGE_GBA)
			{
				systemMessage(IDS_ERROR_NOT_GBA_IMAGE, "Error: not a GBA image");
				OnFileClose();
				return;
			}
			GDBPortDlg dlg;

			if (dlg.DoModal())
			{
				GDBWaitingDlg wait(dlg.getSocket(), dlg.getPort());
				if (wait.DoModal())
				{
					remoteSetSockets(wait.getListenSocket(), wait.getSocket());
					debugger  = true;
					emulating = 1;
				}
			}
		}
	}
}

void MainWnd::OnUpdateToolsDebugLoadandwait(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption) && remoteSocket == -1);
}

void MainWnd::OnToolsDebugBreak()
{
	if (armState)
	{
		armNextPC -= 4;
		reg[15].I -= 4;
	}
	else
	{
		armNextPC -= 2;
		reg[15].I -= 2;
	}
	debugger = true;
}

void MainWnd::OnUpdateToolsDebugBreak(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption) && remoteSocket != -1);
}

void MainWnd::OnToolsDebugDisconnect()
{
	remoteCleanUp();
	debugger = false;
}

void MainWnd::OnUpdateToolsDebugDisconnect(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption) && remoteSocket != -1);
}

void MainWnd::OnToolsSoundRecording()
{
	if (!theApp.soundRecording)
		OnToolsSoundStartrecording();
	else
		OnToolsSoundStoprecording();
}

void MainWnd::OnToolsSoundStartrecording()
{

	CString wavName = theApp.gameFilename;

	if (VBAMovieIsActive())
	{
		extern SMovie Movie;
		wavName = Movie.filename;
		int index = wavName.ReverseFind('.');
		if (index != -1)
			wavName = wavName.Left(index);
	}

	LPCTSTR exts[] = { _T(".wav"), NULL };

	CString filter = winResLoadFilter(IDS_FILTER_WAV);
	CString title  = winResLoadString(IDS_SELECT_WAV_NAME);

	wavName = winGetDestFilename(wavName, IDS_WAV_DIR, exts[0]);
	CString wavDir = winGetDestDir(IDS_WAV_DIR);

	FileDlg dlg(this, wavName, filter, 1, _T("WAV"), exts, wavDir, title, true);

	if (dlg.DoModal() == IDCANCEL)
	{
		return;
	}

	theApp.soundRecordName = dlg.GetPathName();
	theApp.soundRecording  = true;
}

void MainWnd::OnToolsSoundStoprecording()
{
	if (theApp.soundRecorder)
	{
		delete theApp.soundRecorder;
		theApp.soundRecorder = NULL;
	}
	theApp.soundRecording = false;
}

void MainWnd::OnUpdateToolsSoundRecording(CCmdUI *pCmdUI)
{
	if (pCmdUI->m_pMenu != NULL)
	{
		if (!theApp.soundRecording)
			pCmdUI->SetText(winResLoadString(IDS_STARTSOUNDRECORDING));
		else
			pCmdUI->SetText(winResLoadString(IDS_STOPSOUNDRECORDING));

		theApp.winAccelMgr.UpdateMenu(pCmdUI->m_pMenu->GetSafeHmenu());
	}

	pCmdUI->Enable(emulating);
}

// Both recording menus name the file after the running game or movie.
static CString recordingBaseName()
{
	CString name = theApp.gameFilename;

	if (VBAMovieIsActive())
	{
		extern SMovie Movie;
		name	   = Movie.filename;
		int index = name.ReverseFind('.');
		if (index != -1)
			name = name.Left(index);
	}

	return name;
}

// The PCM format the sound backend produces, which is what both writers take.
static WAVEFORMATEX recordingSoundFormat()
{
	WAVEFORMATEX wfx;
	memset(&wfx, 0, sizeof(wfx));
	wfx.wFormatTag		= WAVE_FORMAT_PCM;
	wfx.nChannels		= 2;
	wfx.nSamplesPerSec	= 44100 / soundQuality;
	wfx.wBitsPerSample	= 16;
	wfx.nBlockAlign		= (wfx.wBitsPerSample / 8) * wfx.nChannels;
	wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
	wfx.cbSize			= 0;
	return wfx;
}

void MainWnd::OnToolsRecording()
{
	if (theApp.recordingBackend == RECORDING_MF)
		OnToolsStopRecording();
	else if (theApp.recordingBackend == RECORDING_NONE)
		OnToolsStartRecording();
}

void MainWnd::OnToolsStartRecording()
{
	if (theApp.recordingBackend != RECORDING_NONE)
		return;

	CRecordSettings settings(this, theApp.recordParams);
	if (settings.DoModal() != IDOK)
		return;

	const RecordParams params = settings.params();

	const RecordContainer *container =
	    videoEncoders::containerFor(params.videoSubtype, params.audioSubtype);
	if (container == NULL)
		return;

	const bool hasVideo = !videoEncoders::isNullGuid(params.videoSubtype);
	const bool hasAudio = !videoEncoders::isNullGuid(params.audioSubtype);

	LPCTSTR exts[] = { container->extension, NULL };

	CString filter = winResLoadFilter(container->filterId);
	CString title  = winResLoadString(IDS_SELECT_RECORD_NAME);

	CString name = winGetDestFilename(recordingBaseName(), IDS_AVI_DIR, container->extension);
	CString dir	 = winGetDestDir(IDS_AVI_DIR);

	FileDlg dlg(this, name, filter, 1, container->extension, exts, dir, title, true);

	if (dlg.DoModal() == IDCANCEL)
		return;

	int width = 0;
	int height = 0;
	systemGetLCDResolution(width, height);

	// Recording the filtered window contents means the frame is the size the
	// emulator is displayed at, not the raw LCD resolution.
	if (theApp.captureScaled && theApp.surfaceSizeX > 0 && theApp.surfaceSizeY > 0)
	{
		width  = theApp.surfaceSizeX;
		height = theApp.surfaceSizeY;
	}

	MFVideoWriter *writer = new MFVideoWriter(params);

	if (hasVideo)
	{
		BITMAPINFOHEADER bi;
		memset(&bi, 0, sizeof(bi));
		bi.biSize	   = 0x28;
		bi.biPlanes	   = 1;
		bi.biBitCount  = 24;
		bi.biWidth	   = width;
		bi.biHeight	   = height;
		bi.biSizeImage = 3 * width * height;
		writer->SetVideoFormat(&bi);
	}

	if (hasAudio)
	{
		WAVEFORMATEX wfx = recordingSoundFormat();
		writer->SetSoundFormat(&wfx);
	}

	// A sink writer that cannot be built (no encoder for that codec, no
	// write permission) must fail here, before the file looks recorded.
	if (!writer->Open(dlg.GetPathName()))
	{
		delete writer;
		// The sink writer creates the file before it fails, so remove what
		// it left behind rather than leaving an empty .mp4 in the folder.
		DeleteFile(dlg.GetPathName());
		systemMessage(IDS_RECORD_START_FAILED, "Cannot start the recording encoder.");
		return;
	}

	theApp.aviRecorder		= writer;
	theApp.aviRecordName	= dlg.GetPathName();
	theApp.recordParams		= params;
	theApp.aviRecording		= true;
	theApp.recordingBackend = RECORDING_MF;
}

void MainWnd::OnToolsStopRecording()
{
	if (theApp.recordingBackend != RECORDING_MF)
		return;

	if (theApp.aviRecorder != NULL)
	{
		delete theApp.aviRecorder;
		theApp.aviRecorder = NULL;
	}

	theApp.aviRecording		= false;
	theApp.recordingBackend = RECORDING_NONE;
}

void MainWnd::OnToolsPauseRecording()
{
	if (theApp.recordingBackend == RECORDING_MF && theApp.aviRecorder != NULL)
		theApp.aviRecorder->Pause(!theApp.aviRecorder->IsPaused());
}

void MainWnd::OnUpdateToolsRecording(CCmdUI *pCmdUI)
{
	if (pCmdUI->m_pMenu != NULL)
	{
		if (theApp.recordingBackend != RECORDING_MF)
			pCmdUI->SetText(winResLoadString(IDS_STARTRECORDING));
		else
			pCmdUI->SetText(winResLoadString(IDS_STOPRECORDING));

		theApp.winAccelMgr.UpdateMenu(pCmdUI->m_pMenu->GetSafeHmenu());
	}

	pCmdUI->Enable(emulating && theApp.recordingBackend != RECORDING_VFW);
}

void MainWnd::OnUpdateToolsPauseRecording(CCmdUI *pCmdUI)
{
	if (pCmdUI->m_pMenu != NULL)
	{
		if (theApp.aviRecorder != NULL && theApp.aviRecorder->IsPaused())
			pCmdUI->SetText(winResLoadString(IDS_RESUMERECORDING));
		else
			pCmdUI->SetText(winResLoadString(IDS_PAUSERECORDING));

		theApp.winAccelMgr.UpdateMenu(pCmdUI->m_pMenu->GetSafeHmenu());
	}

	pCmdUI->Enable(emulating && theApp.recordingBackend == RECORDING_MF);
}

// --- Tools > Legacy AVI Recording ------------------------------------------
//
// The VFW writer keeps the flow it always had: save dialog first, then the
// AVISaveOptions codec picker, because that dialog needs a stream that has
// already been created.  That is why it is not part of the encoder list.

void MainWnd::OnToolsLegacyAVIRecording()
{
	if (theApp.recordingBackend == RECORDING_VFW)
	{
		if (theApp.aviRecorder != NULL)
		{
			delete theApp.aviRecorder;
			theApp.aviRecorder = NULL;
		}

		theApp.aviRecording		= false;
		theApp.recordingBackend = RECORDING_NONE;
		return;
	}

	if (theApp.recordingBackend != RECORDING_NONE)
		return;

	LPCTSTR exts[] = { _T(".avi"), NULL };

	CString filter = winResLoadFilter(IDS_FILTER_AVI);
	CString title  = winResLoadString(IDS_SELECT_AVI_NAME);

	CString aviName = winGetDestFilename(recordingBaseName(), IDS_AVI_DIR, exts[0]);
	CString aviDir	= winGetDestDir(IDS_AVI_DIR);

	FileDlg dlg(this, aviName, filter, 1, _T("AVI"), exts, aviDir, title, true);

	if (dlg.DoModal() == IDCANCEL)
		return;

	theApp.aviRecordName = theApp.soundRecordName = dlg.GetPathName();
	theApp.aviRecording	 = true;

	if (theApp.aviRecorder == NULL)
	{
		AVIWrite *writer = new AVIWrite();

		int width, height;
		systemGetLCDResolution(width, height);

		if (theApp.captureScaled && theApp.surfaceSizeX > 0 && theApp.surfaceSizeY > 0)
		{
			width  = theApp.surfaceSizeX;
			height = theApp.surfaceSizeY;
		}

		BITMAPINFOHEADER bi;
		memset(&bi, 0, sizeof(bi));
		bi.biSize	   = 0x28;
		bi.biPlanes	   = 1;
		bi.biBitCount  = 24;
		bi.biWidth	   = width;
		bi.biHeight	   = height;
		bi.biSizeImage = 3 * width * height;
		writer->SetVideoFormat(&bi);

		if (!writer->Open(theApp.aviRecordName))
		{
			delete writer;
			theApp.aviRecording		= false;
			theApp.recordingBackend = RECORDING_NONE;
			return;
		}

		WAVEFORMATEX wfx = recordingSoundFormat();
		writer->SetSoundFormat(&wfx);

		theApp.aviRecorder = writer;
	}

	theApp.recordingBackend = RECORDING_VFW;
}

void MainWnd::OnToolsLegacyPauseAVIRecording()
{
	if (theApp.recordingBackend == RECORDING_VFW && theApp.aviRecorder != NULL)
		theApp.aviRecorder->Pause(!theApp.aviRecorder->IsPaused());
}

void MainWnd::OnUpdateToolsLegacyAVIRecording(CCmdUI *pCmdUI)
{
	if (pCmdUI->m_pMenu != NULL)
	{
		if (theApp.recordingBackend != RECORDING_VFW)
			pCmdUI->SetText(winResLoadString(IDS_STARTAVIRECORDING));
		else
			pCmdUI->SetText(winResLoadString(IDS_STOPAVIRECORDING));

		theApp.winAccelMgr.UpdateMenu(pCmdUI->m_pMenu->GetSafeHmenu());
	}

	pCmdUI->Enable(emulating && theApp.recordingBackend != RECORDING_MF);
}

void MainWnd::OnUpdateToolsLegacyPauseAVIRecording(CCmdUI *pCmdUI)
{
	if (pCmdUI->m_pMenu != NULL)
	{
		if (theApp.aviRecorder != NULL && theApp.aviRecorder->IsPaused())
			pCmdUI->SetText(winResLoadString(IDS_RESUMEAVIRECORDING));
		else
			pCmdUI->SetText(winResLoadString(IDS_PAUSEAVIRECORDING));

		theApp.winAccelMgr.UpdateMenu(pCmdUI->m_pMenu->GetSafeHmenu());
	}

	pCmdUI->Enable(emulating && theApp.recordingBackend == RECORDING_VFW);
}

void MainWnd::OnToolsCaptureScaled()
{
	theApp.captureScaled = !theApp.captureScaled;
}

void MainWnd::OnUpdateToolsCaptureScaled(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(theApp.captureScaled);
	pCmdUI->Enable(emulating);
}

void MainWnd::OnToolsRecordMovie()
{
	MovieCreate dlg;
	dlg.DoModal();
}

void MainWnd::OnUpdateToolsRecordMovie(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(emulating);
}

void MainWnd::OnToolsStopMovie()
{
	VBAMovieStop(false);
}

void MainWnd::OnUpdateToolsStopMovie(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(emulating && VBAMovieIsActive());
}

void MainWnd::OnToolsPlayMovie()
{
	MovieOpen dlg;
	dlg.DoModal();
}

void MainWnd::OnUpdateToolsPlayMovie(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(emulating);
}

void MainWnd::OnToolsPlayReadOnly()
{
	if (!VBAMovieIsActive())
	{
		theApp.movieReadOnly = !theApp.movieReadOnly;
		systemScreenMessage(theApp.movieReadOnly ? "Movie now read-only" : "Movie now editable");
	}
	else
	{
		VBAMovieToggleReadOnly();
	}
}

void MainWnd::OnUpdateToolsPlayReadOnly(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(VBAMovieIsActive()); // TEMP
	pCmdUI->SetCheck(VBAMovieIsActive() ? VBAMovieIsReadOnly() : theApp.movieReadOnly);
}

void MainWnd::OnToolsVbmEditor()
{
	VbmEditor::open(this);
}

void MainWnd::OnUpdateToolsVbmEditor(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(!isFullscreenOption(theApp.videoOption));
}

void MainWnd::OnAsscWithSaveState()
{
	theApp.AsscWithSaveState = !theApp.AsscWithSaveState;
}

void MainWnd::OnUpdateAsscWithSaveState(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(TRUE); // TEMP
	pCmdUI->SetCheck(theApp.AsscWithSaveState);
}

void MainWnd::OnToolsResumeRecord()
{
	// toggle playing/recording
	if (VBAMovieIsRecording())
	{
		if (!VBAMovieSwitchToPlaying())
			systemScreenMessage("Cannot continue playing");
	}
	else if (VBAMovieAllowsRerecording())
	{
		if (!VBAMovieSwitchToRecording())
			systemScreenMessage("Cannot resume recording now");
	}
	else
	{
		VBAMovieToggleReadOnly();
	}
}

void MainWnd::OnUpdateToolsResumeRecord(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(VBAMovieIsRecording());
	pCmdUI->Enable(VBAMovieIsActive());
}

void MainWnd::OnToolsPlayRestart()
{
	VBAMovieRestart();
}

void MainWnd::OnUpdateToolsPlayRestart(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(VBAMovieIsActive());
}

void MainWnd::OnToolsEditModePrev()
{
	VBAMoviePrevEditMode();
}

void MainWnd::OnUpdateToolsEditModePrev(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(VBAMovieIsActive());
}

void MainWnd::OnToolsEditModeNext()
{
	VBAMovieNextEditMode();
}

void MainWnd::OnUpdateToolsEditModeNext(CCmdUI *pCmdUI)
{
}

void MainWnd::OnToolsEditModeDiscard()
{
	VBAMovieSetEditMode(MOVIE_EDIT_MODE_DISCARD);
}

void MainWnd::OnUpdateToolsEditModeDiscard(CCmdUI *pCmdUI)
{
	setRadioCheck(pCmdUI, VBAMovieGetEditMode() == MOVIE_EDIT_MODE_DISCARD);
}

void MainWnd::OnToolsEditModeOverwrite()
{
	VBAMovieSetEditMode(MOVIE_EDIT_MODE_OVERWRITE);
}

void MainWnd::OnUpdateToolsEditModeOverwrite(CCmdUI *pCmdUI)
{
	setRadioCheck(pCmdUI, VBAMovieGetEditMode() == MOVIE_EDIT_MODE_OVERWRITE);
}

void MainWnd::OnToolsEditModeInsert()
{
	VBAMovieSetEditMode(MOVIE_EDIT_MODE_INSERT);
}

void MainWnd::OnUpdateToolsEditModeInsert(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(FALSE); // FIXME : Insert Mode UNIMPLEMENTED
	setRadioCheck(pCmdUI, VBAMovieGetEditMode() == MOVIE_EDIT_MODE_INSERT);
}

void MainWnd::OnToolsEditModeXor()
{
	VBAMovieSetEditMode(MOVIE_EDIT_MODE_XOR);
}

void MainWnd::OnUpdateToolsEditModeXor(CCmdUI *pCmdUI)
{
	setRadioCheck(pCmdUI, VBAMovieGetEditMode() == MOVIE_EDIT_MODE_XOR);
}

// MFC's CCmdUI::SetRadio() does not ask Windows for a radio mark: it calls
// SetMenuItemBitmaps() with a check-mark bitmap of its own and never sets
// MFT_RADIOCHECK.  That bitmap ignores the menu theme, so it lands left of the
// theme's check column and, in dark mode, drags a white square behind the dot.
// Setting the flag directly lets the theme draw the mark like every other
// menu does (a plain dot on Windows 11, a boxed dot on Windows 8.1).
//
// Every "pick one of these" item in the menu goes through here.  Each item
// carries its own flag, so a group needs no first/last range: the four
// ON_UPDATE_COMMAND_UI handlers of a group already pass through the whole set
// on every popup, and the unselected ones take their flag off again.
void MainWnd::setRadioCheck(CCmdUI *pCmdUI, bool on)
{
	pCmdUI->SetCheck(on);

	if (pCmdUI->m_pMenu == NULL)
		return;

	HMENU hmenu = pCmdUI->m_pMenu->m_hMenu;

	MENUITEMINFOW item;
	ZeroMemory(&item, sizeof(item));
	item.cbSize = sizeof(item);
	item.fMask  = MIIM_FTYPE;

	if (!GetMenuItemInfoW(hmenu, pCmdUI->m_nIndex, TRUE, &item))
		return;

	UINT type = on ? (item.fType | MFT_RADIOCHECK)
	               : (item.fType & ~MFT_RADIOCHECK);
	if (type == item.fType)
		return;

	item.fType = type;
	SetMenuItemInfoW(hmenu, pCmdUI->m_nIndex, TRUE, &item);
}

void MainWnd::OnToolsOnMovieEndPause()
{
	theApp.movieOnEndPause = !theApp.movieOnEndPause;
}

void MainWnd::OnUpdateToolsOnMovieEndPause(CCmdUI *pCmdUI)
{
	pCmdUI->SetCheck(theApp.movieOnEndPause);
}

void MainWnd::OnToolsOnMovieEndStop()
{
	theApp.movieOnEndBehavior = 0;
}

void MainWnd::OnUpdateToolsOnMovieEndStop(CCmdUI *pCmdUI)
{
	setRadioCheck(pCmdUI, theApp.movieOnEndBehavior == 0);
}

void MainWnd::OnToolsOnMovieEndRestart()
{
	theApp.movieOnEndBehavior = 1;
}

void MainWnd::OnUpdateToolsOnMovieEndRestart(CCmdUI *pCmdUI)
{
	setRadioCheck(pCmdUI, theApp.movieOnEndBehavior == 1);
}

void MainWnd::OnToolsOnMovieEndAppend()
{
	theApp.movieOnEndBehavior = 2;
}

void MainWnd::OnUpdateToolsOnMovieEndAppend(CCmdUI *pCmdUI)
{
	setRadioCheck(pCmdUI, theApp.movieOnEndBehavior == 2);
}

void MainWnd::OnToolsOnMovieEndKeep()
{
	theApp.movieOnEndBehavior = 3;
}

void MainWnd::OnUpdateToolsOnMovieEndKeep(CCmdUI *pCmdUI)
{
	setRadioCheck(pCmdUI, theApp.movieOnEndBehavior == 3);
}

/////////////////////////////////

void MainWnd::OnToolsMovieSetPauseAt()
{
	// TODO
	VBAMovieSetPauseAt(-1);
}

void MainWnd::OnUpdateToolsSetMoviePauseAt(CCmdUI *pCmdUI)
{
	// TODO
	pCmdUI->SetCheck(VBAMovieGetPauseAt() >= 0);
	pCmdUI->Enable(FALSE && VBAMovieIsActive());
}

void MainWnd::OnToolsMovieConvertCurrent()
{
	// temporary
	int result = VBAMovieConvertCurrent(false);
	switch (result)
	{
	case MOVIE_SUCCESS:
		systemScreenMessage("Movie converted");
		break;
	case MOVIE_WRONG_VERSION:
		systemMessage(0, "Cannot convert from VBM revision %u", VBAMovieGetMinorVersion());
	case MOVIE_SAME_VERSION:
	{
		int answer = MessageBox(NULL, _T("VBA"), MB_YESNO | MB_ICONQUESTION);
		if (answer == IDYES)
			VBAMovieConvertCurrent(true);
		break;
	}
	default:
		systemScreenMessage("Nothing to convert");
		break;
	}
}

void MainWnd::OnUpdateToolsMovieConvertCurrent(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(VBAMovieIsActive());
}

void MainWnd::OnToolsMovieAutoConvert()
{
	extern bool autoConvertMovieWhenPlaying;    // from movie.cpp
	autoConvertMovieWhenPlaying = !autoConvertMovieWhenPlaying;
	if (autoConvertMovieWhenPlaying)
	{
		int result = VBAMovieConvertCurrent(false);
		switch (result)
		{
		case MOVIE_SUCCESS:
			systemScreenMessage("Movie converted");
			break;
		case MOVIE_WRONG_VERSION:
			systemMessage(0, "Cannot convert from VBM revision %u", VBAMovieGetMinorVersion());
			break;
		default:
			systemScreenMessage("Auto movie conversion enabled");
			break;
		}
	}
}

void MainWnd::OnUpdateToolsMovieAutoConvert(CCmdUI *pCmdUI)
{
	extern bool autoConvertMovieWhenPlaying;    // from movie.cpp
	pCmdUI->SetCheck(autoConvertMovieWhenPlaying);
}

void MainWnd::OnToolsMovieFixHeader()
{
	VBAMovieFixHeader();
}

void MainWnd::OnUpdateToolsMovieFixHeader(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(VBAMovieIsActive());
}

void MainWnd::OnToolsMovieInsertOneFrame()
{
	if (VBAMovieIsReadOnly())
		systemScreenMessage("Cannot operate on this mode");
	else if (VBAMovieInsertFrames(1) == MOVIE_WRONG_VERSION)
		systemMessage(0, "Cannot convert from VBM revision %u", VBAMovieGetMinorVersion());
}

void MainWnd::OnUpdateToolsMovieInsertOneFrame(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(VBAMovieIsActive());
}

void MainWnd::OnToolsMovieDeleteOneFrame()
{
	if (VBAMovieIsReadOnly())
		systemScreenMessage("Cannot operate on this mode");
	else if (VBAMovieDeleteFrames(1) == MOVIE_WRONG_VERSION)
		systemMessage(0, "Cannot convert from VBM revision %u", VBAMovieGetMinorVersion());
}

void MainWnd::OnUpdateToolsMovieDeleteOneFrame(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(VBAMovieIsActive());
}

void MainWnd::OnToolsMovieInsertFrames()
{
	// FIXME
}

void MainWnd::OnUpdateToolsMovieInsertFrames(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(FALSE);
}

void MainWnd::OnToolsMovieDeleteFrames()
{
	// FIXME
}

void MainWnd::OnUpdateToolsMovieDeleteFrames(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(FALSE);
}

void MainWnd::OnToolsMovieTruncateAtCurrent()
{
	if (VBAMovieIsReadOnly())
		systemScreenMessage("Cannot truncate movie on this mode");
	else
		VBAMovieTuncateAtCurrentFrame();
}

void MainWnd::OnUpdateToolsMovieTruncateAtCurrent(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(VBAMovieIsActive());
}

// TODO
void MainWnd::OnToolsMovieExtractFromSavegame()
{
	// Currently, snapshots taken from a movie don't contain the initial SRAM or savestate of the movie,
	// even if the movie was recorded from either of them. If a snapshot was taken at the first frame
	// i.e. Frame 0, it can be safely assumed that the snapshot reflects the initial state of such a movie.
	// However, if it was taken after the first frame, the SRAM contained might either be still the same
	// as the original (usually true if no write operations on the SRAM occured) or have been modified,
	// while the exact original state could hardly, if not impossibly, be safely worked out.

	// TODO
}

void MainWnd::OnUpdateToolsMovieExtractFromSavegame(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(FALSE);
}

///////////////////////////////////////////////////////////

void MainWnd::OnToolsRewind()
{
	assert(theApp.rewindTimer > 0 && theApp.rewindSlots > 0);
	if (emulating && theApp.emulator.emuReadMemState && theApp.rewindMemory && theApp.rewindCount)
	{
		assert(theApp.rewindPos >= 0 && theApp.rewindPos < theApp.rewindSlots);
		theApp.rewindPos = (--theApp.rewindPos + theApp.rewindSlots) % theApp.rewindSlots;
		assert(theApp.rewindPos >= 0 && theApp.rewindPos < theApp.rewindSlots);
		theApp.emulator.emuReadMemState(&theApp.rewindMemory[REWIND_SIZE * theApp.rewindPos], REWIND_SIZE);
		theApp.rewindCount--;
		if (theApp.rewindCount > 0)
			theApp.rewindCounter = 0;
		else
		{
			theApp.rewindCounter	= theApp.rewindTimer;
			theApp.rewindSaveNeeded = true;

			// immediately save state to avoid eroding away the earliest you can rewind to
			theApp.saveRewindStateIfNecessary();

			theApp.rewindSaveNeeded = false;
		}
	}
}

void MainWnd::OnUpdateToolsRewind(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(theApp.rewindMemory != NULL && emulating && theApp.rewindCount);
}

void MainWnd::OnToolsCustomize()
{
	theApp.recreateMenuBar();

	AccelEditor dlg(this, &theApp.m_menu, &theApp.winAccelMgr);
	dlg.DoModal();
	if (dlg.IsModified())
	{
		theApp.winAccelMgr = dlg.GetResultMangager();
		theApp.winAccelMgr.UpdateWndTable();
		theApp.winAccelMgr.Write();
	}

	theApp.winAccelMgr.UpdateMenu(theApp.menu); // we should always do this since the menu has been reloaded
}

void MainWnd::OnUpdateToolsCustomize(CCmdUI *pCmdUI)
{
	pCmdUI->Enable(theApp.videoOption != VIDEO_320x240);
}

