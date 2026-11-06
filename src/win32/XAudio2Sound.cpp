// XAudio2Sound.cpp: XAudio2 (2.9) sound backend.
//
// XAudio2_9.dll is resolved at run time by the inline XAudio2Create() that
// <xaudio2.h> defines, so the executable has no import dependency on it.  On
// any failure (no DLL, no audio device, no voices) init() returns false and
// systemSoundInit() falls back to DirectSound.
//
// The failures are reported the way the DirectSound backend does it: a call
// that cannot be made reports what is missing, a failing call reports its
// HRESULT.
//
// The emulator hands us one block of soundBufferLen bytes per emulated frame.
// Each block is copied into a round-robin pool of buffers and submitted to a
// source voice; a free slot is waited for exactly where the DirectSound
// backend waited for its play cursor.

#include "stdafx.h"

// xaudio2.h needs a Windows 8 or newer target; stdafx.h sets Windows 10 for
// the whole project.  The DLL itself is still opened by hand below, so the
// import table has nothing from it.
#include <xaudio2.h>

#include "resource.h"
#include "AVIWrite.h"
#include "Sound.h"
#include "WavWriter.h"
#include "VBA.h"

#include "../common/SystemGlobals.h"
#include "../common/nesvideos-piece.h"
#include "../common/vbalua.h"

// Number of blocks the voice may hold at once and, because the emulator waits
// for a free one when this many are queued, the latency this backend adds on
// top of XAudio2's own ten millisecond processing quantum: one block is one
// emulated frame of audio, so four blocks are about 67 ms at 44.1 kHz, where
// the DirectSound backend's ring stands at about 150 ms.  Raise this if a slow
// machine starts reporting dropouts in the sound API menu.
#define XAUDIO2_SOUND_BUFFERS 4

// Counters shared with the DirectSound backend (defined there) that pace the
// emulator against the audio clock.
extern u32 linearFrameCount;
extern u32 linearSoundByteCount;
extern u32 linearSoundFrameCount;

// How the running backend is faring, read by the sound API menu (see
// MainWndOptions.cpp): the blocks it holds, the latency they add and how often
// the voice was left without data.  Zero while no XAudio2 backend is running.
static int			   xaudio2Buffers  = 0;
static int			   xaudio2BufferMs = 0;
static volatile LONG   xaudio2Dropouts = 0;

int xaudio2BufferCount()  { return xaudio2Buffers; }
int xaudio2BufferingMs()  { return xaudio2BufferMs; }
int xaudio2DropoutCount() { return (int)xaudio2Dropouts; }

// True while the emulator paces itself against the audio device.  The same
// conditions gate the wait in write() below and the starvation count in
// OnVoiceProcessingPassStart(): fast forwarding and the unthrottled speeds let
// the voice run dry on purpose and would only add noise to that count.
static bool pacingAgainstDevice()
{
	bool fastForward = speedup || (VBALuaSpeed() >= 0);
	fastForward |= theApp.frameSearchSkipping;

	return !fastForward && synchronize && !(theApp.throttle > 100 && theApp.accuratePitchThrottle)
	       && theApp.throttle >= 6 && theApp.throttle <= 400;
}

class XAudio2Sound : public ISound, public IXAudio2VoiceCallback
{
private:
	IXAudio2 *				 pXAudio2;
	IXAudio2MasteringVoice * pMasteringVoice;
	IXAudio2SourceVoice *	 pSourceVoice;
	WAVEFORMATEX			 wfx;
	float					 curRate;
	u8 *					 buffers[XAUDIO2_SOUND_BUFFERS];
	int						 nextBuffer;
	HANDLE					 bufferFreed;
	bool					 playing;
	bool					 submittedAny;	// a block queued since the last flush
	bool					 starving;		// voice is dry, counted once

public:
	XAudio2Sound();
	virtual ~XAudio2Sound();

	bool init();
	void pause();
	void reset();
	void resume();
	void write();
	void setSpeed(float rate);
	bool isPlaying();
	void clearAudioBuffer();

	// IXAudio2VoiceCallback
	void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32 bytesRequired);
	void STDMETHODCALLTYPE OnVoiceProcessingPassEnd();
	void STDMETHODCALLTYPE OnStreamEnd();
	void STDMETHODCALLTYPE OnBufferStart(void *pBufferContext);
	void STDMETHODCALLTYPE OnBufferEnd(void *pBufferContext);
	void STDMETHODCALLTYPE OnLoopEnd(void *pBufferContext);
	void STDMETHODCALLTYPE OnVoiceError(void *pBufferContext, HRESULT error);
};

XAudio2Sound::XAudio2Sound()
{
	pXAudio2		 = NULL;
	pMasteringVoice	 = NULL;
	pSourceVoice	 = NULL;
	curRate			 = 0.0f;
	nextBuffer		 = 0;
	bufferFreed		 = NULL;
	playing			 = false;
	submittedAny	 = false;
	starving		 = false;
	memset(&wfx, 0, sizeof(wfx));

	for (int i = 0; i < XAUDIO2_SOUND_BUFFERS; i++)
		buffers[i] = NULL;
}

XAudio2Sound::~XAudio2Sound()
{
	if (theApp.aviRecorder != NULL)
	{
		delete theApp.aviRecorder;
		theApp.aviRecorder	= NULL;
		theApp.aviRecording = false;
	}

	if (theApp.soundRecording)
	{
		if (theApp.soundRecorder != NULL)
		{
			delete theApp.soundRecorder;
			theApp.soundRecorder = NULL;
		}
		theApp.soundRecording = false;
	}

	if (pSourceVoice != NULL)
	{
		pSourceVoice->Stop(0);
		pSourceVoice->FlushSourceBuffers();
		pSourceVoice->DestroyVoice();
		pSourceVoice = NULL;
	}

	if (pMasteringVoice != NULL)
	{
		pMasteringVoice->DestroyVoice();
		pMasteringVoice = NULL;
	}

	if (pXAudio2 != NULL)
	{
		pXAudio2->Release();
		pXAudio2 = NULL;
	}

	if (bufferFreed != NULL)
	{
		CloseHandle(bufferFreed);
		bufferFreed = NULL;
	}

	for (int i = 0; i < XAUDIO2_SOUND_BUFFERS; i++)
	{
		if (buffers[i] != NULL)
		{
			delete [] buffers[i];
			buffers[i] = NULL;
		}
	}

	// Nothing is left for the sound API menu to describe.
	xaudio2Buffers  = 0;
	xaudio2BufferMs = 0;
	xaudio2Dropouts = 0;
}

bool XAudio2Sound::init()
{
	HRESULT hr;

	// Same format and buffer sizes as the DirectSound backend: the emulation
	// core and the recorders depend on soundBufferLen.
	memset(&wfx, 0, sizeof(WAVEFORMATEX));
	wfx.wFormatTag = WAVE_FORMAT_PCM;
	wfx.nChannels  = 2;
	switch (soundQuality)
	{
	case 2:
		wfx.nSamplesPerSec	= 22050;
		soundBufferLen		= 736 * 2;
		soundBufferTotalLen = 7360 * 2;
		break;
	case 4:
		wfx.nSamplesPerSec	= 11025;
		soundBufferLen		= 368 * 2;
		soundBufferTotalLen = 3680 * 2;
		break;
	default:
		soundQuality		= 1;
		wfx.nSamplesPerSec	= 44100;
		soundBufferLen		= 1470 * 2;
		soundBufferTotalLen = 14700 * 2;
	}
	wfx.wBitsPerSample	= 16;
	wfx.nBlockAlign		= (wfx.wBitsPerSample / 8) * wfx.nChannels;
	wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

	// XAudio2Create comes from <xaudio2.h>.  On a Windows 10 target that header
	// defines it as an inline function which resolves XAudio2_9.dll itself -
	// LoadLibraryEx with LOAD_LIBRARY_SEARCH_SYSTEM32, then the version-aware
	// XAudio2CreateWithVersionInfo export when the system has one - and caches
	// the module for the process.  Nothing is imported statically, so calling it
	// keeps the "the exe still starts on an older Windows" promise, and it also
	// keeps the DLL search out of the directory the user unpacked the emulator
	// into.
	//
	// Do NOT resolve the export by hand and type it with
	// decltype(&XAudio2Create): what that expression names depends on the
	// header branch - the inline wrapper is a plain C++ function, i.e. __cdecl
	// on x86 - while the exported symbol is __stdcall.  Calling the export
	// through the __cdecl pointer made the callee pop its 12 argument bytes and
	// the caller pop them again, which is how the 32-bit build used to die on
	// start-up with run-time check #0 ("the value of ESP was not properly
	// saved").  x64 has one calling convention, so it never showed there.
	hr = XAudio2Create(&pXAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR);
	if (FAILED(hr))
	{
		// ERROR_MOD_NOT_FOUND means the DLL itself is missing - say so, the
		// plain HRESULT means nothing to a user on Windows 7.  The caller
		// switches to DirectSound right after this, so the message says what
		// the emulator did rather than leaving the user to guess.
		if ((unsigned int)hr == (unsigned int)HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND))
			systemMessage(0, "XAudio2_9.dll is not available; "
			                 "the sound has been switched to DirectSound.");
		else
			systemMessage(0, "Cannot create the XAudio2 engine %08x", hr);
		pXAudio2 = NULL;
		return false;
	}

	if (FAILED(hr = pXAudio2->CreateMasteringVoice(&pMasteringVoice)))
	{
		systemMessage(0, "Cannot create XAudio2 mastering voice %08x", hr);
		pMasteringVoice = NULL;
		return false;
	}

	// MaxFrequencyRatio has to cover the fastest speedup the emulator uses.
	if (FAILED(hr = pXAudio2->CreateSourceVoice(&pSourceVoice, &wfx, 0, XAUDIO2_MAX_FREQ_RATIO,
	                                            this, NULL, NULL)))
	{
		systemMessage(0, "Cannot create XAudio2 source voice %08x", hr);
		pSourceVoice = NULL;
		return false;
	}

	bufferFreed = CreateEvent(NULL, FALSE, FALSE, NULL);

	for (int i = 0; i < XAUDIO2_SOUND_BUFFERS; i++)
		buffers[i] = new u8 [soundBufferLen];

	nextBuffer		 = 0;
	curRate			 = 0.0f;
	playing			 = false;
	submittedAny	 = false;
	starving		 = false;

	// The sound API menu shows these, so they have to describe this run: the
	// blocks the voice holds and the frame of audio each of them carries.
	u32 blockFrames = soundBufferLen / (wfx.nChannels * (wfx.wBitsPerSample / 8));
	xaudio2Buffers  = XAUDIO2_SOUND_BUFFERS;
	xaudio2BufferMs = (int)(((u64)blockFrames * XAUDIO2_SOUND_BUFFERS * 1000 + wfx.nSamplesPerSec / 2)
	                        / wfx.nSamplesPerSec);
	xaudio2Dropouts = 0;

	systemSoundOn = true;

	return true;
}

void XAudio2Sound::pause()
{
	if (pSourceVoice != NULL && playing)
		pSourceVoice->Stop(0);

	playing = false;
}

void XAudio2Sound::resume()
{
	if (pSourceVoice != NULL)
		pSourceVoice->Start(0);

	playing = true;
}

void XAudio2Sound::reset()
{
	if (pSourceVoice != NULL)
	{
		pSourceVoice->Stop(0);
		pSourceVoice->FlushSourceBuffers();
	}

	playing		 = false;
	submittedAny = false;
	starving	 = false;
}

void XAudio2Sound::setSpeed(float rate)
{
	if (pSourceVoice == NULL || wfx.nSamplesPerSec <= 0)
		return;

	if (rate != curRate)
	{
		curRate = rate;

		if (rate > 4.0f)
			rate = 4.0f;
		if (rate < 0.06f)
			rate = 0.06f;

		pSourceVoice->SetFrequencyRatio(rate);
	}
}

bool XAudio2Sound::isPlaying()
{
	return pSourceVoice != NULL && playing;
}

void XAudio2Sound::clearAudioBuffer()
{
	for (int i = 0; i < XAUDIO2_SOUND_BUFFERS; i++)
	{
		if (buffers[i] != NULL)
			memset(buffers[i], 0, soundBufferLen);
	}
}

void XAudio2Sound::write()
{
	u32 len		   = soundBufferLen;
	double frameRate = systemGetFrameRate();
	do
	{
		if (theApp.soundRecording)
		{
			if (theApp.soundRecorder == NULL)
			{
				theApp.soundRecorder = new WavWriter;

				if (theApp.soundRecorder->Open(theApp.soundRecordName))
					theApp.soundRecorder->SetFormat(&wfx);
			}

			if (theApp.soundRecorder)
			{
				theApp.soundRecorder->AddSound((u8 *)soundFinalWave, len);
			}
		}

		if (theApp.nvAudioLog)
		{
			NESVideoLoggingAudio((u8 *)soundFinalWave, wfx.nSamplesPerSec, wfx.wBitsPerSample, wfx.nChannels, len /
			                     (wfx.nChannels * (wfx.wBitsPerSample / 8)));
		}

		// alternate avi record routine has been added in VBA.cpp
		if (!theApp.altAviRecordMethod && theApp.aviRecording)
		{
			if (theApp.aviRecorder && !theApp.aviRecorder->IsPaused())
			{
				if (!theApp.aviRecorder->IsSoundAdded())
					theApp.aviRecorder->SetSoundFormat(&wfx);

				theApp.aviRecorder->AddSound((u8 *)soundFinalWave, len);
			}
		}

		linearSoundByteCount += len;
		linearSoundFrameCount = u32(frameRate * double(linearSoundByteCount) / double(wfx.nAvgBytesPerSec));
	}
	while (linearSoundFrameCount <= linearFrameCount);

	// arbitrarily wrap counters at systemGetFrameRateDividend() frames to avoid mismatching wrap-around freeze
	u32 wrap = systemGetFrameRateDividend();
	if (linearSoundFrameCount >= wrap && linearFrameCount >= wrap)
	{
		linearFrameCount	  -= wrap;
		linearSoundByteCount  -= wfx.nAvgBytesPerSec * systemGetFrameRateDivisor();
		linearSoundFrameCount -= wrap;
	}

	if (pSourceVoice == NULL)
		return;

	// Number of blocks the voice still has to play.  NOSAMPLESPLAYED keeps the
	// query from computing the sample position, which is the expensive part.
	XAUDIO2_VOICE_STATE state;
	memset(&state, 0, sizeof(state));
	pSourceVoice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);

	// Waits for the device to have played a block, the role the DirectSound
	// play cursor had.  Skipped while fast forwarding or while the voice is
	// stopped, in which case nothing would ever be played and this would block
	// forever.  pacingAgainstDevice() holds those conditions for the starvation
	// count as well.
	if (pacingAgainstDevice())
	{
		if (playing)
		{
			if (!soundPaused)
			{
				while (state.BuffersQueued >= XAUDIO2_SOUND_BUFFERS)
				{
					if (bufferFreed != NULL)
						WaitForSingleObject(bufferFreed, 50);
					else
						Sleep(10);

					pSourceVoice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
				}
			}
		}
		else
		{
			soundPaused = 1;
		}
	}

	// Without the wait above the oldest block may still be queued; dropping
	// this one is better than overwriting audio that has not been played.
	if (state.BuffersQueued >= XAUDIO2_SOUND_BUFFERS)
		return;

	int slot  = nextBuffer;
	nextBuffer = (nextBuffer + 1) % XAUDIO2_SOUND_BUFFERS;

	// note: with the old frame timing, this can be entered after theApp.winPauseNextFrame was set to false...
	if (theApp.muteFrameAdvance && theApp.winPauseNextFrame || theApp.winMuteForNow)
		memset(buffers[slot], 0, len);
	else
		memcpy(buffers[slot], soundFinalWave, len);

	XAUDIO2_BUFFER buffer;
	memset(&buffer, 0, sizeof(buffer));
	buffer.AudioBytes = len;
	buffer.pAudioData = buffers[slot];
	buffer.pContext	  = buffers[slot];

	pSourceVoice->SubmitSourceBuffer(&buffer);

	// From here on a processing pass with nothing queued is this backend's
	// failure to keep up, not a voice that has not been fed yet.
	submittedAny = true;

	soundNextPosition += soundBufferLen;
	soundNextPosition %= soundBufferTotalLen;
}

// Called on an XAudio2 thread once per processing pass, just before the voice
// reads from its queue.  A non-zero byte count means it needed data right away
// to avoid a gap in the output, that is, the emulator did not keep up with the
// device.  Counting those shows whether the block count above is large enough
// for this machine.
void STDMETHODCALLTYPE XAudio2Sound::OnVoiceProcessingPassStart(UINT32 bytesRequired)
{
	if (bytesRequired == 0)
	{
		starving = false;
		return;
	}

	// One count per starvation rather than one per pass spent starving, and
	// none for a starvation that fast forwarding or an unthrottled speed
	// started on purpose.
	if (!starving && submittedAny && playing && !soundPaused && pacingAgainstDevice())
	{
		starving = true;
		InterlockedIncrement(&xaudio2Dropouts);
	}
}

void STDMETHODCALLTYPE XAudio2Sound::OnVoiceProcessingPassEnd()
{
}

void STDMETHODCALLTYPE XAudio2Sound::OnStreamEnd()
{
}

void STDMETHODCALLTYPE XAudio2Sound::OnBufferStart(void *pBufferContext)
{
}

// Called on an XAudio2 thread once a submitted block has been played.
void STDMETHODCALLTYPE XAudio2Sound::OnBufferEnd(void *pBufferContext)
{
	if (bufferFreed != NULL)
		SetEvent(bufferFreed);
}

void STDMETHODCALLTYPE XAudio2Sound::OnLoopEnd(void *pBufferContext)
{
}

void STDMETHODCALLTYPE XAudio2Sound::OnVoiceError(void *pBufferContext, HRESULT error)
{
}

ISound *newXAudio2()
{
	return new XAudio2Sound();
}
