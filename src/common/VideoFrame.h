#ifndef VBA_VIDEO_FRAME_H
#define VBA_VIDEO_FRAME_H

#pragma once

#include "../Port.h"

// One frame of video, described rather than assumed.
//
// The port used to recompute the picture's geometry from theApp.filterWidth at
// every consumer - the six display backends, the AVI writer, the on screen
// text, Lua and the interpolated frame - which is only correct while the
// renderer draws at the LCD's own size.  A renderer that draws higher has to
// be able to say so, so the geometry travels with the pixels instead.  See
// src/gba/VideoSink.h for the renderer side and documentation/video-sink.md
// for why the two outputs are kept apart.
//
// `data` points at the first visible pixel.  A buffer that keeps the port's
// over-read border - one blank row above the picture and, at 16 and 32 bpp,
// one pixel past the right edge, which the CPU pixel filters read - says so
// with hasBorderPadding.  Nothing may walk past the edges without asking:
// a renderer that does not keep the border will not set the flag.
struct VideoFrame
{
	const void *data;
	int			width;
	int			height;
	int			stride;				// bytes per row
	int			bpp;				// 2, 3 or 4
	bool		bottomUp;			// GL readback and AVI rows are bottom up
	bool		hasBorderPadding;
};

// The 1x picture the rest of the emulator reads: `pix`.  Its size and row
// stride are part of the save format, so they do not move when a renderer
// draws at 2x or more - see documentation/video-sink.md.
VideoFrame systemPixFrame();

// The same picture, in another buffer that has the layout of `pix`: the copy
// the on screen display is painted into, and the interpolated frame.
VideoFrame systemPixFrameIn(const u8 *buffer);

#endif // VBA_VIDEO_FRAME_H
