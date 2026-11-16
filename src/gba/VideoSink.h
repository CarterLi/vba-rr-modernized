#ifndef VBA_VIDEO_SINK_H
#define VBA_VIDEO_SINK_H

#pragma once

#include "../Port.h"
#include "../common/VideoFrame.h"

// Everything the emulator needs to draw a GBA frame, behind one interface.
//
// The point of the interface is that a second renderer - a deferred, GPU backed
// one, say - can be added without touching the CPU cores, the save format or
// the port.  That only holds if the rules below are kept:
//
//   * Called from the emulation thread only.  A sink never starts a thread and
//     the core never waits for one; either would make -hashtrace drift.
//
//   * A sink keeps no state that has to be written to a save state.  After a
//     state is loaded the core only calls reset(), and the sink redraws from
//     core memory.  This keeps the save format out of the renderer's business.
//
//   * drawScanline() may not be called at all (frame skip), and reset() may
//     arrive at any VCOUNT (state load).  Do not build a state machine that
//     needs 160 lines in a row to stay consistent.
//
//   * The 1x buffer handed to attachPix() is the one the rest of the emulator
//     consumes - saves, AVI, Lua, the on screen text, -hashtrace.  Its layout
//     is part of the save format and must not change.
//
//   * Output never feeds back.  What frame() returns is not an input to the
//     next frame.  A sink that accumulates across frames - temporal upscaling,
//     blending with the previous picture - has become renderer state, and then
//     a state load or a replay no longer agrees with the run that recorded it.
class GBAVideoSink
{
public:
	virtual ~GBAVideoSink() {}

	// ---- lifecycle -------------------------------------------------------
	// The name is what the menu and the log call this renderer.
	virtual const char *name() const = 0;
	// Allocate whatever the renderer needs.  False hands the frame back to the
	// software renderer, which is what the port does when a context fails.
	virtual bool activate()		   = 0;
	// Power on, reset, state load, renderer switch.
	virtual void reset()		   = 0;
	// Internal resolution.  False means "this renderer cannot do that", which
	// is what greys the menu item out.
	virtual bool setScale(int scale) = 0;
	virtual int	 scale() const		 = 0;

	// ---- per frame, at the points the core used to draw ------------------
	virtual void drawScanline(int y) = 0;
	virtual void frameEnd()			 = 0;

	// ---- output A: what the display presents (may be scale x) ------------
	virtual const VideoFrame &frame() const = 0;

	// ---- output B: the 1x buffer the rest of the emulator reads ----------
	// The buffer is owned by the core and stays at its current size and
	// layout.  The software renderer draws straight into it, so for it these
	// are free; a deferred renderer fills it on syncPix().
	virtual bool attachPix(u8 *pix) { return false; }
	virtual bool producesPix() const { return true; }
	virtual void syncPix() {}

	// ---- capabilities, cached by the core when the sink is chosen --------
	// True for a renderer that defers drawing and therefore wants to know when
	// video memory changed.
	virtual bool needsMemoryWrites() const { return false; }
	// True for a renderer that can redraw a frame from the state ring, which
	// is what frame interpolation needs.
	virtual bool needsReplay() const { return false; }

	// ---- only called while needsMemoryWrites() is true -------------------
	virtual void onMemoryWrite(u32 address, int size) {}

	// ---- only called while needsReplay() is true -------------------------
	virtual bool replayFrame(u8 *dst, int dstStride, int t) { return false; }

	// ---- something the renderer derives its look from has changed --------
	// DISPCNT, the palette control or the layer enable mask: recompute the
	// cached choice of line renderer.
	virtual void policyChanged() {}
	// A layer was switched on or off; drop what was cached for it when forced.
	virtual void layerBuffersChanged(bool force) {}
};

// The sink the cores draw through.
extern GBAVideoSink *videoSink;

// needsMemoryWrites() cached for the memory write path: the cores test this
// instead of calling into the sink for every store.
extern bool videoSinkNeedsWrites;

// Installs a sink and refreshes the cached capabilities.  The port calls this
// when it picks a renderer; NULL is not accepted.
void gbaSetVideoSink(GBAVideoSink *sink);

#endif // VBA_VIDEO_SINK_H
